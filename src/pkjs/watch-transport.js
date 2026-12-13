module.exports = function (Pebble, keys) {
var messageKeys = keys;
var MAX_CHECKLIST_ITEMS = 52;
var MAX_NAME_BYTES = 160;
// Leaves >240 bytes of headroom inside the watch's 2048-byte AppMessage inbox
// for dictionary headers plus KEY_SYNC_BEGIN / KEY_SYNC_DONE metadata.
var MAX_BATCH_BYTES = 1800;

// The watch's name buffer is measured in UTF-8 bytes, not JS characters.
function watchText(name, limit) {
  // Older lists may contain controls. Never send embedded NULs to C.
  name = name.replace(/[\x00-\x1f\x7f-\x9f]/g, ' ');
  var bytes = 0;
  var end = 0;
  while (end < name.length) {
    var code = name.charCodeAt(end);
    var units = 1;
    var size = code < 0x80 ? 1 : code < 0x800 ? 2 : 3;
    if (code >= 0xD800 && code <= 0xDBFF && end + 1 < name.length &&
        name.charCodeAt(end + 1) >= 0xDC00 &&
        name.charCodeAt(end + 1) <= 0xDFFF) {
      units = 2;
      size = 4;
    }
    if (bytes + size > limit) break;
    if (units === 1 && code >= 0xD800 && code <= 0xDFFF) {
      name = name.substring(0, end) + '\uFFFD' + name.substring(end + 1);
    }
    bytes += size;
    end += units;
  }
  return name.substring(0, end);
}

function utf8Bytes(str) {
  var bytes = [];
  for (var i = 0; i < str.length; i++) {
    var code = str.charCodeAt(i);
    if (code >= 0xD800 && code <= 0xDBFF && i + 1 < str.length) {
      var low = str.charCodeAt(i + 1);
      if (low >= 0xDC00 && low <= 0xDFFF) {
        code = ((code - 0xD800) << 10) + (low - 0xDC00) + 0x10000;
        i++;
      }
    }
    if (code < 0x80) {
      bytes.push(code);
    } else if (code < 0x800) {
      bytes.push(0xC0 | (code >> 6), 0x80 | (code & 0x3F));
    } else if (code < 0x10000) {
      bytes.push(0xE0 | (code >> 12), 0x80 | ((code >> 6) & 0x3F), 0x80 | (code & 0x3F));
    } else {
      bytes.push(
        0xF0 | (code >> 18),
        0x80 | ((code >> 12) & 0x3F),
        0x80 | ((code >> 6) & 0x3F),
        0x80 | (code & 0x3F)
      );
    }
  }
  return bytes;
}

// Packs items as [id:u32le][checked:u8][nameLen:u8][utf8 name] chunks.
function packBatches(items) {
  var batches = [];
  var current = [];
  for (var i = 0; i < items.length; i++) {
    var item = items[i];
    var nameBytes = utf8Bytes(watchText(item.name, MAX_NAME_BYTES));
    var recordLen = 6 + nameBytes.length;
    if (current.length > 0 && current.length + recordLen > MAX_BATCH_BYTES) {
      batches.push(current);
      current = [];
    }
    var id = item.id;
    current.push(
      id & 0xff,
      (id >>> 8) & 0xff,
      (id >>> 16) & 0xff,
      (id >>> 24) & 0xff,
      Number(item.checked) === 1 ? 1 : 0,
      nameBytes.length
    );
    for (var j = 0; j < nameBytes.length; j++) {
      current.push(nameBytes[j]);
    }
  }
  if (current.length > 0) batches.push(current);
  return batches;
}

var KEY_REQUEST_SEQ = messageKeys.KEY_REQUEST_SEQ;
var KEY_SYNC_BEGIN = messageKeys.KEY_SYNC_BEGIN;
var KEY_SYNC_BATCH = messageKeys.KEY_SYNC_BATCH;
var KEY_SYNC_DONE = messageKeys.KEY_SYNC_DONE;
var KEY_SYNC_UNCHANGED = messageKeys.KEY_SYNC_UNCHANGED;
var KEY_SYNC_ERROR = messageKeys.KEY_SYNC_ERROR;

function sendMessage(dict, callback) {
  Pebble.sendAppMessage(dict, function () {
    if (callback) callback(null);
  }, function () {
    console.log('Failed to send AppMessage');
    if (callback) callback(new Error('Phone transfer failed'));
  });
}

// `extra` carries watch-side settings along with the ready notification.
function notifyWatch(key, attemptsRemaining, extra) {
  var dict = {};
  dict[key] = 2;
  if (extra) {
    for (var name in extra) {
      if (Object.prototype.hasOwnProperty.call(extra, name)) dict[name] = extra[name];
    }
  }
  sendMessage(dict, function (err) {
    if (err && attemptsRemaining > 1) {
      setTimeout(function () {
        notifyWatch(key, attemptsRemaining - 1, extra);
      }, 500);
    }
  });
}

function sendError(seq, error, callback) {
  var message = error && error.message ? error.message :
    String(error || 'Sync failed');
  var dict = {};
  dict[KEY_REQUEST_SEQ] = seq;
  dict[KEY_SYNC_ERROR] = watchText(message, 60);
  dict[messageKeys.KEY_RETRYABLE] = error && error.retryable ? 1 : 0;
  sendMessage(dict, callback);
}

function sendUnchanged(seq, revision, callback) {
  var dict = {};
  dict[KEY_REQUEST_SEQ] = seq;
  dict[messageKeys.KEY_PROTOCOL_VERSION] = 2;
  dict[messageKeys.KEY_REVISION] = revision;
  dict[KEY_SYNC_UNCHANGED] = 1;
  sendMessage(dict, callback);
}

function sendItems(seq, snapshot, callback) {
  var items = snapshot.items;
  var total = items.length;
  items = items.slice(0, MAX_CHECKLIST_ITEMS);
  var batches = packBatches(items);

  if (batches.length === 0) {
    var empty = {};
    empty[KEY_REQUEST_SEQ] = seq;
    empty[KEY_SYNC_BEGIN] = 0;
    empty[messageKeys.KEY_PROTOCOL_VERSION] = 2;
    empty[messageKeys.KEY_TOTAL_ITEMS] = total;
    empty[messageKeys.KEY_REVISION] = snapshot.revision;
    empty[KEY_SYNC_DONE] = 1;
    sendMessage(empty, callback);
    return;
  }

  var batchIndex = 0;
  function sendNextBatch() {
    var dict = {};
    dict[KEY_REQUEST_SEQ] = seq;
    if (batchIndex === 0) {
      dict[KEY_SYNC_BEGIN] = items.length;
      dict[messageKeys.KEY_PROTOCOL_VERSION] = 2;
      dict[messageKeys.KEY_TOTAL_ITEMS] = total;
      dict[messageKeys.KEY_REVISION] = snapshot.revision;
    }
    dict[KEY_SYNC_BATCH] = batches[batchIndex];
    var isLast = batchIndex === batches.length - 1;
    if (isLast) {
      dict[KEY_SYNC_DONE] = 1;
    }
    batchIndex++;
    sendMessage(dict, function (batchError) {
      if (batchError || isLast) return callback(batchError);
      sendNextBatch();
    });
  }

  sendNextBatch();
}

return { notify: notifyWatch, error: sendError, snapshot: sendItems, unchanged: sendUnchanged };
};
