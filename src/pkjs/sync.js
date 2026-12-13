// Watch owns the durable outbox. Phone owns immutable HTTP envelopes and the
// revision chain produced by its own writes (never revisions read from others).
module.exports = function (storage, getUrl, http, watch) {
  var PREFETCH_TTL_MS = 5000;
  var queue = [];
  var active = false;
  var blocked = false;
  var cachedUrl = null;
  var cachedState = null;
  var inflightPrefetch = null;
  var client = storage.getItem('sync-client');
  if (!client) {
    client = 'pebble-' + Date.now().toString(36) + '-' + Math.random().toString(36).slice(2);
    storage.setItem('sync-client', client);
  }
  function load(url) {
    if (cachedUrl === url && cachedState !== null) return cachedState;
    cachedState = JSON.parse(storage.getItem('sync:' + url) || '{"pending":{},"chain":null}');
    cachedUrl = url;
    return cachedState;
  }
  function save(url, state) {
    cachedUrl = url;
    cachedState = state;
    storage.setItem('sync:' + url, JSON.stringify(state));
  }
  function clearPrefetch() {
    inflightPrefetch = null;
  }
  function startPrefetch() {
    var url = getUrl();
    if (!url) return;
    var entry = { url: url, startedAt: Date.now(), done: false, error: null, data: null, waiter: null };
    inflightPrefetch = entry;
    http(url, { version: 1, action: 'read' }, function (error, data) {
      entry.done = true;
      entry.error = error;
      entry.data = data;
      if (entry.waiter) {
        var cb = entry.waiter;
        entry.waiter = null;
        cb(error, data);
      }
    });
  }
  function process() {
    if (active || !queue.length || blocked) return;
    active = true;
    var request = queue.shift();
    var url = request.url;
    var state;
    function deliverResult(error, data) {
      function finish() { active = false; process(); }
      if (url !== getUrl()) return finish();
      if (error) {
        if (error.retryable) { blocked = true; queue = []; }
        return watch.error(request.seq, error, function () {
          if (!error.retryable && url) {
            // Reconcile after a definitive rejection; never auto-replay it.
            return http(url, { version: 1, action: 'read' }, function (readError, latest) {
              if (readError) return finish();
              watch.snapshot(request.seq, latest, finish);
            });
          }
          finish();
        });
      }
      var isUnchanged = data && (data.unchanged ||
        (request.type === 'read' && request.cacheValid && request.revision > 0 &&
         data.revision === request.revision));
      var sendFn = isUnchanged && watch.unchanged
        ? function (cb) { watch.unchanged(request.seq, data.revision, cb); }
        : function (cb) { watch.snapshot(request.seq, data, cb); };
      sendFn(function (transferError) {
        if (!transferError) return finish();
        transferError.retryable = true;
        blocked = true;
        queue = [];
        watch.error(request.seq, transferError, finish);
      });
    }
    if (url !== getUrl()) { active = false; process(); return; }
    if (!url) {
      var configError = new Error('Set GetMe URL');
      configError.retryable = true;
      return deliverResult(configError);
    }
    if (request.error) return deliverResult(request.error);
    if (request.type === 'read') {
      var pf = inflightPrefetch;
      inflightPrefetch = null;
      if (pf && pf.url === url && (Date.now() - pf.startedAt) <= PREFETCH_TTL_MS) {
        if (pf.done) {
          if (!pf.error) return deliverResult(null, pf.data);
          // Prefetch failed; fall through to a fresh read.
        } else {
          pf.waiter = function (pfError, pfData) {
            if (!pfError) return deliverResult(null, pfData);
            var readBody = { version: 1, action: 'read' };
            if (request.cacheValid && request.revision > 0) readBody.ifRevision = request.revision;
            http(url, readBody, deliverResult);
          };
          return;
        }
      }
      var readBody = { version: 1, action: 'read' };
      if (request.cacheValid && request.revision > 0) readBody.ifRevision = request.revision;
      return http(url, readBody, deliverResult);
    }
    // Discard any startup prefetch before executing a mutation (TLS stays warm).
    clearPrefetch();
    try { state = load(url); }
    catch (error) { return deliverResult(new Error('Invalid pending operation storage')); }
    var body = state.pending[request.seq];
    if (!body) {
      var op = { id: client + ':' + request.seq, type: request.type };
      if (request.type === 'add') op.name = request.name;
      if (request.type === 'set_checked') { op.item_id = request.item_id; op.checked = request.checked; }
      if (request.type === 'delete_items') op.item_ids = request.item_ids;
      var revision = request.revision;
      if (state.chain && revision >= state.chain.start && revision <= state.chain.end) revision = state.chain.end;
      body = { version: 1, action: 'apply', revision: revision, operations: [op] };
      state.pending[request.seq] = body;
      try { save(url, state); }
      catch (error) { return deliverResult(new Error('Cannot store pending operation')); }
    }
    http(url, body, function (error, data) {
      if (error) {
        if (!error.retryable) {
          delete state.pending[request.seq];
          state.chain = null;
          save(url, state);
        }
        return deliverResult(error);
      }
      // Duplicate responses can include intervening remote writes. Only extend
      // the local chain across exactly one revision; otherwise force a conflict.
      if (data.revision === body.revision + 1) {
        var start = state.chain && state.chain.end === body.revision ? state.chain.start : body.revision;
        state.chain = { start: start, end: data.revision };
      } else state.chain = null;
      // Keep envelope until explicit watch acknowledgment, including across restarts.
      try { save(url, state); }
      catch (error) { error.retryable = true; return deliverResult(error); }
      deliverResult(null, data);
    });
  }
  return {
    ack: function (seq) {
      var url = getUrl();
      if (!url || !seq) return;
      var state = load(url);
      var changed = false;
      Object.keys(state.pending).forEach(function (key) {
        if (Number(key) <= seq) {
          delete state.pending[key];
          changed = true;
        }
      });
      if (changed) save(url, state);
    },
    prefetch: startPrefetch,
    clearPrefetch: clearPrefetch,
    enqueue: function (request) {
      blocked = false;
      request.url = getUrl();
      queue.push(request);
      process();
    }
  };
};
