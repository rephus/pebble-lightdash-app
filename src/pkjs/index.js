var lightdash = require('./lightdash');
var adapter   = require('./adapt');
var settings  = require('./settings');

var KIND = adapter.KIND;
var REFRESH_MS = 60 * 1000;

var tiles = [{
  kind:    'error',
  title:   'Lightdash',
  message: 'Open settings on phone'
}];
var configCache = {}; // chartUuid -> savedChart (config)
var refreshing  = false;
var refreshTimer = null;

function loadConfig() {
  try { return JSON.parse(localStorage.getItem('config') || '{}'); }
  catch (e) { return {}; }
}
function saveConfig(cfg) {
  localStorage.setItem('config', JSON.stringify(cfg));
}

function encodeBars(rows) {
  return rows.map(function (r) {
    return r.label + '\x1f' + r.value + '\x1f' + r.pct;
  }).join('\x1e');
}
function encodeGrid(cells) {
  return cells.map(function (c) {
    return c.label + '\x1f' + c.value;
  }).join('\x1e');
}

function encodeSections(sections) {
  return (sections || []).map(function (s) {
    return s.maxPct + ':' + s.color;
  }).join('|');
}

function buildDict(tile, index, total) {
  var dict = {
    TILE_INDEX: index,
    TILE_COUNT: total,
    TILE_KIND:  KIND[tile.kind] != null ? KIND[tile.kind] : KIND.error,
    TILE_TITLE: tile.title || '',
    TILE_VALUE: '',
    TILE_SUBTITLE: '',
    TILE_SERIES: '',
    TILE_BARS:    '',
    TILE_GRID:    '',
    TILE_ERROR:   '',
    TILE_COLOR:   '',
    TILE_SECTIONS:'',
    TILE_LEGEND:  ''
  };
  if (tile.kind === 'big_number') {
    dict.TILE_VALUE    = tile.value || '';
    dict.TILE_SUBTITLE = tile.subtitle || '';
  } else if (tile.kind === 'sparkline') {
    dict.TILE_VALUE    = tile.value || '';
    var seriesArrays = tile.series || [];
    // Backward compat: if it's a flat array of numbers, wrap as one series.
    if (seriesArrays.length && typeof seriesArrays[0] === 'number') {
      seriesArrays = [seriesArrays];
    }
    dict.TILE_SERIES   = seriesArrays.map(function (a) { return a.join(','); }).join(';');
    if (tile.colors && tile.colors.length > 1) {
      dict.TILE_COLOR  = tile.colors.join('|');
    } else {
      dict.TILE_COLOR  = (tile.colors && tile.colors[0]) || tile.color || '';
    }
    if (tile.legend && tile.legend.length) {
      dict.TILE_LEGEND = tile.legend.join('|');
    }
  } else if (tile.kind === 'bar_list') {
    dict.TILE_BARS     = encodeBars(tile.rows || []);
    dict.TILE_COLOR    = tile.color || '';
  } else if (tile.kind === 'table') {
    dict.TILE_BARS     = encodeBars(tile.rows || []);
    dict.TILE_SUBTITLE = tile.subtitle || '';
  } else if (tile.kind === 'gauge') {
    dict.TILE_VALUE    = tile.value || '';
    dict.TILE_SUBTITLE = (tile.minLabel || '') + '\x1f' + (tile.maxLabel || '');
    dict.TILE_BARS     = '\x1f\x1f' + (tile.pct || 0);
    dict.TILE_SECTIONS = encodeSections(tile.sections);
  } else if (tile.kind === 'kpi_grid') {
    dict.TILE_GRID     = encodeGrid(tile.cells || []);
  } else {
    dict.TILE_ERROR    = tile.message || 'Error';
  }
  return dict;
}

function sendTile(tile, index, total) {
  var dict = buildDict(tile, index, total);
  Pebble.sendAppMessage(dict,
    function () {},
    function (e) { console.log('sendAppMessage failed: ' + JSON.stringify(e)); }
  );
}

function makeStatusTile(msg) {
  return { kind: 'error', title: 'Lightdash', message: msg };
}

function refreshAllTiles() {
  if (refreshing) return Promise.resolve();
  var cfg = loadConfig();
  if (!cfg.pat || !cfg.siteUrl || !cfg.chartUrls || !cfg.chartUrls.length) {
    tiles = [makeStatusTile('Open settings on phone')];
    return Promise.resolve();
  }
  refreshing = true;
  var siteUrl = cfg.siteUrl.replace(/\/$/, '');
  var promises = cfg.chartUrls.map(function (url) {
    var parsed = lightdash.parseChartUrl(url);
    if (!parsed) {
      return Promise.resolve({ kind: 'error', title: 'Bad URL', message: url.slice(0, 60) });
    }
    var cfgPromise = configCache[parsed.chartUuid]
      ? Promise.resolve(configCache[parsed.chartUuid])
      : lightdash.fetchConfig(siteUrl, cfg.pat, parsed.chartUuid).then(function (sc) {
          configCache[parsed.chartUuid] = sc;
          return sc;
        });
    return Promise.all([
      cfgPromise,
      lightdash.fetchResults(siteUrl, cfg.pat, parsed.chartUuid)
    ]).then(function (arr) {
      return adapter.adapt(arr[0], arr[1]);
    }).catch(function (e) {
      return { kind: 'error', title: 'Fetch failed', message: String(e.message || e) };
    });
  });
  return Promise.all(promises).then(function (next) {
    tiles = next.length ? next : [makeStatusTile('No charts configured')];
  }).then(function () { refreshing = false; },
    function (e)        { refreshing = false; throw e; });
}

function scheduleRefresh() {
  if (refreshTimer) clearInterval(refreshTimer);
  refreshTimer = setInterval(refreshAllTiles, REFRESH_MS);
}

Pebble.addEventListener('ready', function () {
  refreshAllTiles().then(function () {
    sendTile(tiles[0], 0, tiles.length);
  });
  scheduleRefresh();
});

function refreshOne(index) {
  var cfg = loadConfig();
  if (!cfg.pat || !cfg.siteUrl || !cfg.chartUrls) return Promise.resolve();
  var url = cfg.chartUrls[index];
  if (!url) return Promise.resolve();
  var parsed = lightdash.parseChartUrl(url);
  if (!parsed) return Promise.resolve();
  var siteUrl = cfg.siteUrl.replace(/\/$/, '');
  delete configCache[parsed.chartUuid];
  return Promise.all([
    lightdash.fetchConfig(siteUrl, cfg.pat, parsed.chartUuid).then(function (sc) {
      configCache[parsed.chartUuid] = sc; return sc;
    }),
    lightdash.fetchResults(siteUrl, cfg.pat, parsed.chartUuid)
  ]).then(function (arr) {
    tiles[index] = adapter.adapt(arr[0], arr[1]);
    sendTile(tiles[index], index, tiles.length);
  }).catch(function (e) {
    var t = { kind: 'error', title: 'Refresh failed', message: String(e.message || e) };
    tiles[index] = t;
    sendTile(t, index, tiles.length);
  });
}

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload.REFRESH_TILE != null) {
    refreshOne(e.payload.REFRESH_TILE);
    return;
  }
  var idx = e.payload.TILE_INDEX != null ? e.payload.TILE_INDEX : 0;
  if (tiles.length === 0) {
    sendTile(makeStatusTile('Loading...'), 0, 1);
    return;
  }
  var i = ((idx % tiles.length) + tiles.length) % tiles.length;
  sendTile(tiles[i], i, tiles.length);
});

Pebble.addEventListener('showConfiguration', function () {
  var current = localStorage.getItem('config') || '{}';
  Pebble.openURL(settings.buildUrl(current));
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e.response) return;
  var cfg;
  try { cfg = JSON.parse(decodeURIComponent(e.response)); }
  catch (err) { console.log('bad config payload: ' + err); return; }
  saveConfig(cfg);
  configCache = {};
  refreshAllTiles().then(function () {
    sendTile(tiles[0], 0, tiles.length);
  });
});
