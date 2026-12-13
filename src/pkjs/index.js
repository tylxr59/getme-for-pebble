var Clay = require('@rebble/clay');
var keys = require('message_keys');
var valid = require('./validation');
var clay = new Clay(require('./config'), null, { autoHandleEvents: false });
var settings = require('./settings')(localStorage, keys);
var watch = require('./watch-transport')(Pebble, keys);
var sync = require('./sync')(localStorage, settings.url,
  require('./http-client')(XMLHttpRequest, settings.token), watch);

function watchSettings() {
  var dict = {};
  dict[keys.KEY_WATCH_SETTINGS] = settings.watchFlags();
  return dict;
}
Pebble.addEventListener('ready', function () {
  var url = settings.url();
  var previous = localStorage.getItem('last-server');
  localStorage.setItem('last-server', url);
  watch.notify(previous !== null && previous !== url ? keys.KEY_CONFIG_CHANGED : keys.KEY_PHONE_READY, 3, watchSettings());
  sync.prefetch();
});
Pebble.addEventListener('showConfiguration', function () {
  Pebble.openURL(clay.generateUrl());
});
Pebble.addEventListener('webviewclosed', function (event) {
  if (!event || !event.response) return;
  var previous = settings.url();
  try { clay.getSettings(event.response, false); }
  catch (e) { return; }
  sync.clearPrefetch();
  localStorage.setItem('last-server', settings.url());
  watch.notify(previous !== settings.url() ? keys.KEY_CONFIG_CHANGED : keys.KEY_PHONE_READY, 2, watchSettings());
});
Pebble.addEventListener('appmessage', function (event) {
  var payload = event.payload || {};
  function value(name) { return settings.value(payload, name); }
  var seq = value('KEY_REQUEST_SEQ');
  if (!valid.uint(seq, 0xffffffff) || !seq) return;
  var request = { seq: seq, type: 'read', revision: value('KEY_REVISION') };
  function reject(message) {
    request.error = new Error(message);
    request.error.retryable = true;
    sync.enqueue(request);
  }
  if (value('KEY_PROTOCOL_VERSION') !== 2) return reject('Update the watch app');
  var ack = value('KEY_ACK_SEQ');
  var cacheValid = value('KEY_CACHE_VALID');
  var actions = ['KEY_ADD_REQUEST', 'KEY_TOGGLE_REQUEST', 'KEY_CLEAR_CHECKED_REQUEST', 'KEY_FETCH_REQUEST'];
  if (!valid.uint(request.revision, 0xffffffff) ||
      (ack !== undefined && !valid.uint(ack, seq - 1)) ||
      (cacheValid !== undefined && !valid.uint(cacheValid, 1)) ||
      actions.filter(function (key) { return value(key) !== undefined; }).length !== 1) {
    return reject('Invalid watch request');
  }
  if (cacheValid === 1) request.cacheValid = true;
  if (value('KEY_ADD_REQUEST') !== undefined) {
    request.type = 'add';
    var name = value('KEY_ADD_REQUEST');
    if (typeof name !== 'string') return reject('Invalid item name');
    request.name = name.replace(/^\s+|\s+$/g, '').replace(/\.$/, '').replace(/\s+$/g, '');
    if (!request.name) request.error = new Error('Item name is empty');
  } else if (value('KEY_TOGGLE_REQUEST') !== undefined) {
    request.type = 'set_checked';
    request.item_id = value('KEY_ITEM_ID');
    request.checked = value('KEY_ITEM_CHECKED');
    if (!valid.itemId(request.item_id) || !valid.uint(request.checked, 1)) return reject('Invalid toggle');
  } else if (value('KEY_CLEAR_CHECKED_REQUEST') !== undefined) {
    request.type = 'delete_items';
    var bytes = value('KEY_TARGET_IDS');
    if (!bytes || !valid.uint(bytes.length, 52 * 4) || !bytes.length || bytes.length % 4 !== 0) {
      return reject('Invalid clear request');
    }
    request.item_ids = [];
    for (var i = 0; i < bytes.length; i += 4) {
      for (var j = i; j < i + 4; j++) {
        if (!valid.uint(bytes[j], 255)) return reject('Invalid clear request');
      }
      var id = bytes[i] | (bytes[i + 1] << 8) | (bytes[i + 2] << 16) | (bytes[i + 3] << 24);
      if (!valid.itemId(id)) return reject('Invalid clear request');
      request.item_ids.push(id);
    }
  }
  sync.ack(ack || 0);
  sync.enqueue(request);
});
