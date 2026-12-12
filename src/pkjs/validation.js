// AppMessage IDs are signed 32-bit, revisions and sequences unsigned.
function uint(value, max) {
  return typeof value === 'number' && value >= 0 && value <= max && Math.floor(value) === value;
}

function itemId(value) {
  return uint(value, 0x7fffffff) && value > 0;
}

function snapshot(data) {
  if (!data || !uint(data.revision, 0xffffffff) || !Array.isArray(data.items)) return false;
  var seen = {};
  for (var i = 0; i < data.items.length; i++) {
    var item = data.items[i];
    if (!item || !itemId(item.id) || seen[item.id] ||
        typeof item.name !== 'string' || !item.name ||
        (typeof item.checked !== 'boolean' && item.checked !== 0 && item.checked !== 1)) return false;
    seen[item.id] = true;
  }
  return true;
}

function confirmed(data, body) {
  if (!snapshot(data)) return false;
  if (body.action === 'read') return true;
  return Array.isArray(data.results) && data.results.length === body.operations.length &&
    body.operations.every(function (op, i) {
      var result = data.results[i];
      return result && result.id === op.id && result.status === 'applied';
    });
}

module.exports = { uint: uint, itemId: itemId, confirmed: confirmed };
