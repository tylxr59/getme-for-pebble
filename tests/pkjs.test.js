'use strict';

var assert = require('node:assert/strict');
var fs = require('node:fs');
var path = require('node:path');
var vm = require('node:vm');
var test = require('node:test');
var keys = require('../package.json').pebble.messageKeys;
var clayPath = path.join(path.dirname(require.resolve('@rebble/clay')), 'src/js/index.js');

function bridge(saved, respond) {
  var storage = Object.assign({}, saved);
  var listeners = {};
  var messages = [];
  var requests = [];
  var context = vm.createContext({
    console: console,
    setTimeout: setTimeout,
    clearTimeout: clearTimeout,
    localStorage: {
      getItem: function (key) { return storage[key] || null; },
      setItem: function (key, value) { storage[key] = String(value); },
      removeItem: function (key) { delete storage[key]; }
    },
    Pebble: {
      addEventListener: function (event, callback) { listeners[event] = callback; },
      sendAppMessage: function (message, success) { messages.push(message); success(); }
    },
    XMLHttpRequest: function () {
      this.headers = {};
      this.open = function (method, url) { this.method = method; this.url = url; };
      this.setRequestHeader = function (name, value) { this.headers[name] = value; };
      this.send = function (body) {
        var request = { method: this.method, url: this.url, headers: this.headers,
          body: body ? JSON.parse(body) : null };
        requests.push(request);
        if (respond) return respond(this, request);
        // An HTTP-to-HTTPS redirect returns the web page instead of JSON.
        this.status = 200;
        this.responseText = /^https:\/\//.test(this.url) ?
          '{"name":"Groceries","revision":1,"items":[]}' : '<!DOCTYPE html><html></html>';
        this.onload();
      };
    }
  });
  // Exercise Clay's real settings decoding and storage behavior.
  var clayModule = { exports: {} };
  vm.runInContext('(function(require, module, exports) {' +
    fs.readFileSync(clayPath, 'utf8') + '\n})', context)(function (name) {
    if (name === 'message_keys') return keys;
    throw new Error('Unexpected Clay module: ' + name);
  }, clayModule, clayModule.exports);
  context.require = function (name) {
    if (name === '@rebble/clay') return clayModule.exports;
    if (name === 'message_keys') return keys;
    if (name === './config') return require('../src/pkjs/config');
    if (name === './http-client') return function (XHR, token) { return require('../src/pkjs/http-client')(context.XMLHttpRequest, token); };
    if (name.indexOf('./') === 0) return require('../src/pkjs/' + name.slice(2));
    throw new Error('Unexpected module: ' + name);
  };
  vm.runInContext(fs.readFileSync(path.join(__dirname, '../src/pkjs/index.js'), 'utf8'), context);
  return { context: context, storage: storage, listeners: listeners,
    messages: messages, requests: requests };
}

var url = 'https://www.westfall.cc/getme/';

function fetchList(app, seq) {
  app.listeners.appmessage({ payload: { KEY_FETCH_REQUEST: 1, KEY_REQUEST_SEQ: seq,
    KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 0, KEY_ACK_SEQ: 0 } });
}
test('HTML redirects preserve pending actions as a retryable failure', function () {
  var app = bridge({ getmeUrl: 'http://example/getme/' });
  fetchList(app, 1);
  assert.ok(app.messages.some(function (m) { return m[keys.KEY_RETRYABLE] === 1; }));
});
test('Clay saves the URL and token, and a read syncs from the getme 3 API', function () {
  var app = bridge({ getmeUrl: 'http://old/getme/' });
  app.listeners.webviewclosed({ response: encodeURIComponent(JSON.stringify({
    getmeUrl: { value: url }, getmeToken: { value: ' Bearer getme_abc ' } })) });
  fetchList(app, 1);
  assert.equal(app.requests[0].method, 'GET');
  assert.equal(app.requests[0].url, url + 'api/list');
  assert.equal(app.requests[0].headers.Authorization, 'Bearer getme_abc');
  assert.equal(app.requests[0].body, null);
  assert.ok(app.messages.some(function (m) { return m[keys.KEY_SYNC_DONE] === 1; }));
});
test('an open list sends no Authorization header', function () {
  var app = bridge({ getmeUrl: url });
  fetchList(app, 1);
  assert.equal(app.requests[0].headers.Authorization, undefined);
});
test('a rejected token keeps the pending edit for retry', function () {
  var app = bridge({ getmeUrl: url }, function (xhr) {
    xhr.status = 401;
    xhr.responseText = '{"error":{"code":"unauthorized","message":"Invalid API token"}}';
    xhr.onload();
  });
  app.listeners.appmessage({ payload: { KEY_ADD_REQUEST: 'Milk', KEY_REQUEST_SEQ: 1,
    KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 0 } });
  assert.ok(app.messages.some(function (m) {
    return m[keys.KEY_SYNC_ERROR] === 'Set API token' && m[keys.KEY_RETRYABLE] === 1;
  }));
  assert.ok(app.storage['sync:' + url].indexOf('Milk') !== -1);
});
test('a getme 2 server is reported as needing an upgrade', function () {
  var app = bridge({ getmeUrl: url }, function (xhr) {
    xhr.status = 404;
    xhr.responseText = '<!DOCTYPE html><title>Not Found</title>';
    xhr.onload();
  });
  fetchList(app, 1);
  assert.ok(app.messages.some(function (m) { return m[keys.KEY_SYNC_ERROR] === 'Needs getme 3 server'; }));
});
test('server validation errors show their message and are definitive', function () {
  var app = bridge({ getmeUrl: url }, function (xhr, request) {
    xhr.status = request.method === 'GET' ? 200 : 422;
    xhr.responseText = request.method === 'GET' ? '{"revision":3,"items":[]}' :
      '{"error":{"code":"validation","message":"Item name must fit in 160 bytes"}}';
    xhr.onload();
  });
  app.listeners.appmessage({ payload: { KEY_ADD_REQUEST: 'x', KEY_REQUEST_SEQ: 1,
    KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 0 } });
  assert.ok(app.messages.some(function (m) {
    return m[keys.KEY_SYNC_ERROR] === 'Item name must fit in 160 bytes' && m[keys.KEY_RETRYABLE] !== 1;
  }));
  // Reconciles with a fresh read rather than replaying the rejected add.
  assert.deepEqual(app.requests.map(function (r) { return r.method; }), ['POST', 'GET']);
});
test('an edit saved by an older version is sent to the operations endpoint unchanged', function () {
  var saved = {};
  saved.getmeUrl = url;
  saved['sync:' + url] = JSON.stringify({ chain: null, pending: { 7: { version: 1, action: 'apply', revision: 4,
    operations: [{ id: 'pebble-x:7', type: 'add', name: 'Eggs' }] } } });
  var app = bridge(saved);
  app.listeners.appmessage({ payload: { KEY_ADD_REQUEST: 'Eggs', KEY_REQUEST_SEQ: 7,
    KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 4 } });
  assert.equal(app.requests[0].method, 'POST');
  assert.equal(app.requests[0].url, url + 'api/list/operations');
  assert.deepEqual(app.requests[0].body, { revision: 4, operations: [{ id: 'pebble-x:7', type: 'add', name: 'Eggs' }] });
});
test('incompatible watch protocol is rejected before network activity', function () {
  var app = bridge({ getmeUrl: url });
  app.listeners.appmessage({ payload: { KEY_FETCH_REQUEST: 1, KEY_REQUEST_SEQ: 1 } });
  assert.equal(app.requests.length, 0);
  assert.ok(app.messages.some(function (m) { return m[keys.KEY_SYNC_ERROR] === 'Update the watch app'; }));
});
test('ready handshake detects a server changed while the watch was closed', function () {
  var app = bridge({ getmeUrl: url, 'last-server': 'https://old/getme/' });
  app.listeners.ready();
  assert.ok(app.messages.some(function (m) { return m[keys.KEY_CONFIG_CHANGED] === 2; }));
});
test('watch settings reach the watch as a bitfield with each ready handshake', function () {
  var app = bridge({ getmeUrl: url });
  app.listeners.ready();
  // Defaults: wrap-around on, Quick Launch voice and larger text off.
  assert.equal(app.messages[0][keys.KEY_WATCH_SETTINGS], 2);
  app.listeners.webviewclosed({ response: encodeURIComponent(JSON.stringify({
    getmeUrl: { value: url }, quickLaunchVoice: { value: true },
    wrapAround: { value: false }, largerFont: { value: true } })) });
  assert.equal(app.messages[1][keys.KEY_PHONE_READY], 2);
  assert.equal(app.messages[1][keys.KEY_WATCH_SETTINGS], 5);
  app.listeners.ready();
  assert.equal(app.messages[2][keys.KEY_WATCH_SETTINGS], 5);
});
test('dictation strips trailing sentence punctuation before submitting an operation', function () {
  var app = bridge({ getmeUrl: url });
  app.listeners.appmessage({ payload: { KEY_ADD_REQUEST: ' Milk. ', KEY_REQUEST_SEQ: 1,
    KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 0 } });
  assert.equal(app.requests[0].body.operations[0].name, 'Milk');
});

test('malformed snapshots never begin a transfer or confirm an edit', function () {
  var good = { id: 1, name: 'Tea', checked: false };
  [{ revision: 1, items: { length: 1 } }, { revision: -1, items: [] },
    { revision: 0x100000000, items: [] }, { revision: 1, items: [good, null] },
    { revision: 1, items: [good, good] },
    { revision: 1, items: [{ id: '3x', name: 'Tea', checked: 1 }] },
    { revision: 1, items: [{ id: 0x80000000, name: 'Tea', checked: 0 }] },
    { revision: 1, items: [{ id: 2, name: 'Tea', checked: 'false' }] },
    { revision: 1, items: [{ id: 2, name: {}, checked: true }] }
  ].forEach(function (data) {
    var app = bridge({ getmeUrl: url }, function (xhr) {
      xhr.status = 200;
      xhr.responseText = JSON.stringify(data);
      xhr.onload();
    });
    fetchList(app, 1);
    assert.equal(app.messages.length, 1);
    assert.equal(app.messages[0][keys.KEY_RETRYABLE], 1);
  });
});

test('a successful write needs matching results before confirming the watch edit', function () {
  var app = bridge({ getmeUrl: url }, function (xhr, request) {
    xhr.status = 200;
    xhr.responseText = JSON.stringify({ revision: 1, items: [],
      results: [{ id: 'other', status: 'applied' }] });
    xhr.onload();
  });
  app.listeners.appmessage({ payload: { KEY_ADD_REQUEST: 'Tea', KEY_REQUEST_SEQ: 1,
    KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 0 } });
  assert.equal(app.messages[0][keys.KEY_RETRYABLE], 1);
  assert.ok(JSON.parse(app.storage['sync:' + url]).pending[1]);
  assert.equal(JSON.parse(app.storage['sync:' + url]).chain, null);
});

test('watch mutations require a revision, valid fields and a bounded acknowledgement', function () {
  [{ KEY_ADD_REQUEST: 'Tea', KEY_REVISION: undefined },
    { KEY_ADD_REQUEST: 'Tea', KEY_ACK_SEQ: 9 },
    { KEY_TOGGLE_REQUEST: 1, KEY_ITEM_ID: 2, KEY_ITEM_CHECKED: 2 },
    { KEY_CLEAR_CHECKED_REQUEST: 1, KEY_TARGET_IDS: [1, 0, 0] },
    { KEY_CLEAR_CHECKED_REQUEST: 1, KEY_TARGET_IDS: [257, 0, 0, 0] },
    { KEY_CLEAR_CHECKED_REQUEST: 1, KEY_TARGET_IDS: [1, 0, 0, 0], KEY_ADD_REQUEST: 'Tea' }
  ].forEach(function (payload) {
    var app = bridge({ getmeUrl: url });
    app.listeners.appmessage({ payload: Object.assign({ KEY_REQUEST_SEQ: 2,
      KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 0 }, payload) });
    assert.equal(app.requests.length, 0);
    assert.equal(app.messages[0][keys.KEY_RETRYABLE], 1);
  });
});

test('valid visible target IDs and a matching result confirm the save', function () {
  var app = bridge({ getmeUrl: url }, function (xhr, request) {
    var op = request.body.operations[0];
    assert.deepEqual(op.item_ids, [7, 513]);
    xhr.status = 200;
    xhr.responseText = JSON.stringify({ revision: 1, items: [],
      results: [{ id: op.id, status: 'applied' }] });
    xhr.onload();
  });
  app.listeners.appmessage({ payload: { KEY_REQUEST_SEQ: 1, KEY_PROTOCOL_VERSION: 2,
    KEY_REVISION: 0, KEY_CLEAR_CHECKED_REQUEST: 1, KEY_TARGET_IDS: [7, 0, 0, 0, 1, 2, 0, 0] } });
  assert.equal(app.messages.length, 1);
  assert.equal(app.messages[0][keys.KEY_SYNC_BEGIN], 0);
  assert.equal(app.messages[0][keys.KEY_SYNC_DONE], 1);
});

test('unsafe settings do not reach XMLHttpRequest', function () {
  [{ getmeUrl: 'https://user@example.com/' }, { getmeUrl: 'https://example.com:70000/' },
    { getmeUrl: 'https://example.com\\other/' }, { getmeUrl: 'https://example.com/a b/' },
    { getmeUrl: url, getmeToken: 'getme_abc\r\nbad' }
  ].forEach(function (settings) {
    var app = bridge({ 'clay-settings': JSON.stringify(settings) });
    fetchList(app, 1);
    assert.equal(app.requests.length, 0);
    assert.equal(app.messages[0][keys.KEY_RETRYABLE], 1);
  });
});

test('legacy controls and partial characters are safe for the watch display', function () {
  var app = bridge({ getmeUrl: url }, function (xhr) {
    xhr.status = 200;
    xhr.responseText = JSON.stringify({ revision: 1, items: [
      { id: 3, name: 'a\0b\nc\ud800', checked: true },
      { id: 4, name: 'x'.repeat(159) + '🥑', checked: false }
    ] });
    xhr.onload();
  });
  fetchList(app, 1);
  assert.equal(app.messages.length, 1);
  var buf = Buffer.from(app.messages[0][keys.KEY_SYNC_BATCH]);
  var items = [];
  for (var offset = 0; offset < buf.length; ) {
    var id = buf.readUInt32LE(offset);
    var checked = buf[offset + 4];
    var len = buf[offset + 5];
    offset += 6;
    items.push({ id: id, checked: checked, name: buf.slice(offset, offset + len).toString('utf8') });
    offset += len;
  }
  assert.deepEqual(items, [
    { id: 3, checked: 1, name: 'a b c\ufffd' },
    { id: 4, checked: 0, name: 'x'.repeat(159) }
  ]);
});

test('unchanged cached revision uses conditional GET and sends a single unchanged reply', function () {
  var app = bridge({ getmeUrl: url }, function (xhr, request) {
    if (request.headers['If-None-Match'] === '"rev-7"') {
      xhr.status = 304;
      xhr.responseText = '';
      xhr.onload();
      return;
    }
    xhr.status = 200;
    xhr.responseText = JSON.stringify({ revision: 7, items: [{ id: 1, name: 'Milk', checked: false }] });
    xhr.onload();
  });
  app.listeners.appmessage({ payload: { KEY_FETCH_REQUEST: 1, KEY_REQUEST_SEQ: 1,
    KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 7, KEY_ACK_SEQ: 0, KEY_CACHE_VALID: 1 } });
  assert.equal(app.requests[0].headers['If-None-Match'], '"rev-7"');
  assert.equal(app.messages.length, 1);
  assert.equal(app.messages[0][keys.KEY_SYNC_UNCHANGED], 1);
  assert.equal(app.messages[0][keys.KEY_REVISION], 7);

  // Without KEY_CACHE_VALID, a full snapshot is always sent even if revision matches.
  app.listeners.appmessage({ payload: { KEY_FETCH_REQUEST: 1, KEY_REQUEST_SEQ: 2,
    KEY_PROTOCOL_VERSION: 2, KEY_REVISION: 7, KEY_ACK_SEQ: 1 } });
  assert.equal(app.requests[1].headers['If-None-Match'], undefined);
  assert.equal(app.messages[1][keys.KEY_SYNC_BEGIN], 1);
  assert.equal(app.messages[1][keys.KEY_SYNC_DONE], 1);
});

test('ready prefetches once for initial fetch and never reuses for later refreshes or writes', function () {
  var app = bridge({ getmeUrl: url }, function (xhr) {
    xhr.status = 200;
    xhr.responseText = JSON.stringify({ revision: 5, items: [{ id: 1, name: 'Milk', checked: false }] });
    xhr.onload();
  });
  app.listeners.ready();
  assert.equal(app.requests.length, 1);
  // First read reuses the startup prefetch without issuing a second HTTP call.
  fetchList(app, 1);
  assert.equal(app.requests.length, 1);
  assert.equal(app.messages[1][keys.KEY_SYNC_DONE], 1);
  // Second read always hits the server fresh.
  fetchList(app, 2);
  assert.equal(app.requests.length, 2);
});
