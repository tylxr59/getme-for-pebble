var valid = require('./validation');

// Sends sync envelopes to the getme 3 API. Envelopes keep the shape the
// phone persists ({action: 'read'} or {action: 'apply', revision,
// operations}) so edits saved before an upgrade still go out unchanged.
module.exports = function (XHR, getToken) {
  return function (baseUrl, body, callback) {
    var req = new XHR();
    var finished = false;
    function finish(error, data) {
      if (finished) return;
      finished = true;
      clearTimeout(timer);
      callback(error, data);
    }
    function failure(message, retryable, code) {
      var error = new Error(message);
      error.retryable = retryable;
      error.code = code;
      return error;
    }
    var timer = setTimeout(function () {
      finish(failure('Network timeout; still pending', true));
      try { req.abort(); } catch (e) {}
    }, 15000);

    var read = body.action === 'read';
    var token = getToken ? getToken() : '';
    if (token && !/^getme_[A-Za-z0-9_-]+$/.test(token)) {
      return finish(failure('Check API token', true));
    }
    try {
      req.open(read ? 'GET' : 'POST', baseUrl + (read ? 'api/list' : 'api/list/operations'), true);
      if (token) req.setRequestHeader('Authorization', 'Bearer ' + token);
      if (read && body.ifRevision !== undefined && body.ifRevision > 0) {
        req.setRequestHeader('If-None-Match', '"rev-' + body.ifRevision + '"');
      }
      if (!read) req.setRequestHeader('Content-Type', 'application/json');
    } catch (e) {
      return finish(failure('Check GetMe URL and token', true));
    }

    req.onload = function () {
      if (read && req.status === 304 && body.ifRevision !== undefined && body.ifRevision > 0) {
        return finish(null, { unchanged: true, revision: body.ifRevision });
      }
      var data;
      try { data = JSON.parse(req.responseText); } catch (e) {}
      var apiError = data && data.error && typeof data.error === 'object' ? data.error : null;
      if (req.status < 200 || req.status >= 300) {
        // Credential and server-version problems keep pending edits: they
        // go through once the token or server is fixed.
        if (req.status === 401) {
          return finish(failure(token ? 'Check API token' : 'Set API token', true, 'unauthorized'));
        }
        if (!apiError || typeof apiError.message !== 'string' || typeof apiError.code !== 'string') {
          return finish(failure(req.status === 404 || req.status === 405 ?
            'Needs getme 3 server' : 'HTTP ' + req.status, true));
        }
        return finish(failure(apiError.message || 'HTTP ' + req.status,
          req.status >= 500 || req.status === 429, apiError.code));
      }
      // A redirect may return a list without confirming the write. Validate
      // before advancing the revision chain or acknowledging a pending edit.
      if (!valid.confirmed(data, body)) {
        return finish(failure('Bad server response', true));
      }
      finish(null, data);
    };
    req.onerror = function () { finish(failure('Network error; still pending', true)); };
    try { req.send(read ? null : JSON.stringify({ revision: body.revision, operations: body.operations })); }
    catch (e) { finish(failure('Network error; still pending', true)); }
  };
};
