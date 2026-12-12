module.exports = function (localStorage, messageKeys) {
function payloadValue(payload, name) {
  if (payload[name] !== undefined) return payload[name];
  var key = messageKeys[name];
  if (key !== undefined && payload[key] !== undefined) return payload[key];
  if (key !== undefined && payload[String(key)] !== undefined) {
    return payload[String(key)];
  }
  return undefined;
}

// Returns the getme base URL with a trailing slash, which API paths are
// appended to. A pasted page URL like .../index.php resolves to its folder.
function normalizeGetmeUrl(url) {
  if (typeof url !== 'string') return '';
  url = url.replace(/^\s+|\s+$/g, '').replace(/[?#].*$/, '');
  // Reject embedded credentials, ambiguous separators and invalid ports.
  if (/[\s\x00-\x1f\x7f-\x9f\\<>"']/.test(url)) return '';
  var match = /^(https?:\/\/(?:\[[0-9a-f:.]+\]|[^\/:@%\[\]]+)(?::(\d{1,5}))?)(\/.*)?$/i.exec(url);
  if (!match || (match[2] && (+match[2] < 1 || +match[2] > 65535))) return '';
  var path = match[3] || '/';
  path = path.replace(/\/[^\/]+\.(php|html?)$/i, '/');
  if (!/\/$/.test(path)) path += '/';
  return match[1] + path;
}

function claySettings() {
  try {
    return JSON.parse(localStorage.getItem('clay-settings') || '{}') || {};
  } catch (e) {
    return {};
  }
}

// The API token from settings. A pasted "Bearer " prefix is tolerated.
function getToken() {
  return String(claySettings().getmeToken || '').replace(/^\s+|\s+$/g, '')
    .replace(/^Bearer\s+/i, '');
}

function getConfiguredUrl() {
  // Clay is the settings source of truth. The separate URL is a legacy cache
  // and must not override a newly saved (or deliberately cleared) setting.
  try {
    var claySettings = JSON.parse(localStorage.getItem('clay-settings') || '{}');
    if (claySettings &&
        Object.prototype.hasOwnProperty.call(claySettings, 'getmeUrl')) {
      return normalizeGetmeUrl(claySettings.getmeUrl);
    }
  } catch (e) {}
  return normalizeGetmeUrl(localStorage.getItem('getmeUrl') || '');
}

// Watch display settings as the bitfield the watch reads from
// KEY_WATCH_SETTINGS. Keep the flags in sync with src/c/settings.h.
var WATCH_FLAGS = [
  { name: 'quickLaunchVoice', flag: 1, fallback: false },
  { name: 'wrapAround', flag: 2, fallback: true },
  { name: 'largerFont', flag: 4, fallback: false }
];

function getWatchFlags() {
  var claySettings = {};
  try {
    claySettings = JSON.parse(localStorage.getItem('clay-settings') || '{}') || {};
  } catch (e) {}
  var flags = 0;
  WATCH_FLAGS.forEach(function (setting) {
    var value = claySettings[setting.name];
    var enabled = value === undefined || value === null ? setting.fallback :
      value === true || value === 1 || value === 'true';
    if (enabled) flags |= setting.flag;
  });
  return flags;
}

return { url: getConfiguredUrl, token: getToken, watchFlags: getWatchFlags,
  value: payloadValue };
};
