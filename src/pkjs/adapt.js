var KIND = {
  big_number: 0,
  kpi_grid:   1,
  sparkline:  2,
  bar_list:   3,
  error:      4,
  table:      5,
  gauge:      6
};

var TIME_TYPES = { date: 1, timestamp: 1, datetime: 1, time: 1 };

// Pebble system fonts only have ASCII glyphs — strip everything else.
function stripEmoji(s) {
  if (!s) return s;
  return String(s)
    .replace(/[^\x20-\x7E]/g, '')
    .replace(/\s+/g, ' ')
    .trim();
}

function truncate(s, n) {
  if (!s) return '';
  s = stripEmoji(s);
  // ASCII '..' (not U+2026) — multibyte ellipsis can be chopped by the
  // C-side per-field byte caps and break UTF-8 rendering.
  return s.length > n ? s.slice(0, n - 2) + '..' : s;
}

function cellRaw(row, fieldId) {
  return row && row[fieldId] && row[fieldId].value ? row[fieldId].value.raw : undefined;
}
function cellFmt(row, fieldId) {
  return row && row[fieldId] && row[fieldId].value ? row[fieldId].value.formatted : undefined;
}
function fieldType(fields, id) {
  return fields && fields[id] && fields[id].type;
}
function fieldLabel(fields, id) {
  return (fields && fields[id] && fields[id].label) || id;
}

function adaptBigNumber(chartCfg, results) {
  var cfg    = chartCfg.config || {};
  var rows   = results.rows || [];
  var fields = results.fields || {};
  var fieldId = cfg.selectedField || Object.keys(fields)[0];
  var value   = cellFmt(rows[0], fieldId);
  if (value == null) value = String(cellRaw(rows[0], fieldId) || '—');
  var title = cfg.label || fieldLabel(fields, fieldId);
  var sub;
  if (cfg.showComparison && cfg.comparisonField) {
    var c = cellFmt(rows[0], cfg.comparisonField);
    if (c != null) sub = 'vs ' + c;
  }
  return {
    kind:     'big_number',
    title:    truncate(title, 24),
    value:    truncate(value, 12),
    subtitle: sub ? truncate(sub, 24) : ''
  };
}

function normHex(s) {
  if (!s) return '';
  return String(s).replace(/^#/, '').slice(0, 6).toUpperCase();
}

function seriesColor(chartCfg, idx) {
  var ec = chartCfg && chartCfg.config && chartCfg.config.eChartsConfig;
  if (!ec || !ec.series || !ec.series[idx || 0]) return '';
  return normHex(ec.series[idx || 0].color);
}

function seriesColorByYField(chartCfg, fieldId) {
  var ec = chartCfg && chartCfg.config && chartCfg.config.eChartsConfig;
  if (!ec || !ec.series) return '';
  for (var i = 0; i < ec.series.length; i++) {
    var s = ec.series[i];
    if (s && s.encode && s.encode.yRef && s.encode.yRef.field === fieldId) {
      return normHex(s.color);
    }
  }
  return '';
}

function adaptCartesian(chartCfg, results, savedChart) {
  var cfg    = chartCfg.config || {};
  var layout = cfg.layout || {};
  var rows   = results.rows || [];
  var fields = results.fields || {};
  var xField = layout.xField;
  var yFields = layout.yField || [];
  if (!xField || !yFields.length) {
    return errorTile('Cartesian missing x/y', savedChart);
  }
  var xType = fieldType(fields, xField);
  var isTime = TIME_TYPES[xType] === 1;
  var firstY = yFields[0];
  var title  = truncate(savedChart && savedChart.name || fieldLabel(fields, firstY), 24);

  if (isTime) {
    var sorted = rows.slice().sort(function (a, b) {
      var ax = cellRaw(a, xField), bx = cellRaw(b, xField);
      return ax < bx ? -1 : ax > bx ? 1 : 0;
    }).slice(-30);
    if (sorted.length === 0) return errorTile('No data', savedChart);

    // Collect raw values per series, then normalize all together to a common scale.
    var picked = yFields.slice(0, 3);
    var allVals = picked.map(function (yf) {
      return sorted.map(function (r) { return Number(cellRaw(r, yf)) || 0; });
    });
    var flat = [];
    allVals.forEach(function (arr) { arr.forEach(function (v) { flat.push(v); }); });
    var ymin = Math.min.apply(null, flat);
    var ymax = Math.max.apply(null, flat);
    var range = ymax - ymin || 1;
    var seriesArrays = allVals.map(function (arr) {
      return arr.map(function (y) { return Math.round(((y - ymin) / range) * 63); });
    });
    var colors = picked.map(function (yf) { return seriesColorByYField(chartCfg, yf) || seriesColor(chartCfg, 0); });
    var labels = picked.map(function (yf) { return truncate(fieldLabel(fields, yf), 8); });
    var lastFmt = cellFmt(sorted[sorted.length - 1], firstY);
    if (lastFmt == null) lastFmt = String(allVals[0][allVals[0].length - 1]);
    return {
      kind:    'sparkline',
      title:   title,
      value:   truncate(lastFmt, 12),
      series:  seriesArrays,
      colors:  colors,
      legend:  picked.length > 1 ? labels : []
    };
  }

  return adaptCategorical(rows, fields, xField, firstY, title, seriesColor(chartCfg, 0));
}

function adaptCategorical(rows, fields, labelField, valueField, title, color) {
  var ranked = rows.slice().sort(function (a, b) {
    return (Number(cellRaw(b, valueField)) || 0) - (Number(cellRaw(a, valueField)) || 0);
  }).slice(0, 5);
  if (ranked.length === 0) return { kind: 'error', title: title, message: 'No data' };
  var max = Number(cellRaw(ranked[0], valueField)) || 1;
  var bars = ranked.map(function (r) {
    var raw = Number(cellRaw(r, valueField)) || 0;
    var label = cellFmt(r, labelField) || String(cellRaw(r, labelField) || '');
    var value = cellFmt(r, valueField) || String(raw);
    return {
      label: truncate(label, 14),
      value: truncate(value, 10),
      pct:   Math.max(0, Math.min(100, Math.round((raw / max) * 100)))
    };
  });
  return { kind: 'bar_list', title: title, rows: bars, color: color || '' };
}

function rowsToTable(rows, fields, dimId, metId, title, subtitle) {
  var ranked = rows.slice().sort(function (a, b) {
    return (Number(cellRaw(b, metId)) || 0) - (Number(cellRaw(a, metId)) || 0);
  }).slice(0, 5);
  var tableRows = ranked.map(function (r) {
    var label = cellFmt(r, dimId) || String(cellRaw(r, dimId) || '');
    var value = cellFmt(r, metId) || String(cellRaw(r, metId) || '');
    return { label: truncate(label, 14), value: truncate(value, 10), pct: 0 };
  });
  return { kind: 'table', title: title, subtitle: subtitle || '', rows: tableRows };
}

function adaptTable(chartCfg, results, savedChart) {
  var rows   = results.rows || [];
  var fields = results.fields || {};
  if (rows.length === 0) return errorTile('No rows', savedChart);

  var order = (savedChart && savedChart.tableConfig && savedChart.tableConfig.columnOrder) || Object.keys(fields);
  var visible = order.filter(function (id) { return fields[id]; });
  var title = truncate(savedChart && savedChart.name || 'Table', 24);

  // Always pick the first 2 visible columns. If the second is a metric,
  // sort rows by it (leaderboard style); otherwise preserve order.
  var leftId  = visible[0];
  var rightId = visible[1] || visible[0];
  if (!leftId) return errorTile('No fields', savedChart);

  var ranked = rows.slice();
  if (rightId !== leftId && fields[rightId].fieldType === 'metric') {
    ranked.sort(function (a, b) {
      return (Number(cellRaw(b, rightId)) || 0) - (Number(cellRaw(a, rightId)) || 0);
    });
  }
  ranked = ranked.slice(0, 5);

  var tableRows = ranked.map(function (r) {
    var label = cellFmt(r, leftId)  || String(cellRaw(r, leftId)  || '');
    var value = cellFmt(r, rightId) || String(cellRaw(r, rightId) || '');
    return { label: truncate(label, 14), value: truncate(value, 10), pct: 0 };
  });
  return { kind: 'table', title: title, subtitle: '', rows: tableRows };
}

function adaptUnsupported(chartCfg, results, savedChart) {
  var rows   = results.rows || [];
  var fields = results.fields || {};
  var typeName = (chartCfg && chartCfg.type) || 'unknown';
  var title = truncate((savedChart && savedChart.name) || 'Chart', 24);
  var subtitle = '! ' + typeName + ' not supported';

  if (rows.length === 0) {
    return { kind: 'error', title: title, message: subtitle };
  }
  var ids  = Object.keys(fields);
  var dims = ids.filter(function (id) { return fields[id].fieldType === 'dimension'; });
  var mets = ids.filter(function (id) { return fields[id].fieldType === 'metric'; });
  if (dims.length >= 1 && mets.length >= 1) {
    return rowsToTable(rows, fields, dims[0], mets[0], title, subtitle);
  }
  // Fallback: KPI grid of first row, first 4 cols.
  var pickIds = ids.slice(0, 4);
  var cells = pickIds.map(function (id) {
    var v = cellFmt(rows[0], id);
    if (v == null) v = String(cellRaw(rows[0], id) || '');
    return { label: truncate(fieldLabel(fields, id), 12), value: truncate(v, 10) };
  });
  return { kind: 'kpi_grid', title: title, cells: cells };
}

function adaptPieFunnelTreemap(chartCfg, results, savedChart) {
  var rows   = results.rows || [];
  var fields = results.fields || {};
  var ids    = Object.keys(fields);
  var labelField = ids[0];
  var valueField = ids[1] || ids[0];
  var title = truncate(savedChart && savedChart.name || 'Breakdown', 24);
  return adaptCategorical(rows, fields, labelField, valueField, title);
}

function adaptGauge(chartCfg, results, savedChart) {
  var cfg     = chartCfg.config || {};
  var rows    = results.rows    || [];
  var fields  = results.fields  || {};
  var fieldId = cfg.selectedField || Object.keys(fields)[0];
  var raw     = Number(cellRaw(rows[0], fieldId)) || 0;
  var value   = cellFmt(rows[0], fieldId);
  if (value == null) value = String(raw);
  var min = cfg.min != null ? Number(cfg.min) : 0;
  var max = cfg.max != null ? Number(cfg.max) : 100;
  var range = max - min || 1;
  var pct = Math.max(0, Math.min(100, Math.round(((raw - min) / range) * 100)));
  // Convert each section's max to a percentage of the gauge range.
  var sections = [];
  if (cfg.sections && cfg.sections.length) {
    sections = cfg.sections.slice(0, 4).map(function (sec) {
      var sMax = sec.max != null ? Number(sec.max) : max;
      var maxPct = Math.max(0, Math.min(100, Math.round(((sMax - min) / range) * 100)));
      return { maxPct: maxPct, color: normHex(sec.color) };
    });
  }
  return {
    kind:     'gauge',
    title:    truncate(savedChart && savedChart.name || fieldLabel(fields, fieldId), 24),
    value:    truncate(value, 12),
    minLabel: String(min),
    maxLabel: String(max),
    pct:      pct,
    sections: sections
  };
}

function errorTile(msg, savedChart) {
  return {
    kind:    'error',
    title:   truncate(savedChart && savedChart.name || 'Error', 24),
    message: truncate(msg, 60)
  };
}

function adapt(savedChart, results) {
  if (!savedChart || !savedChart.chartConfig) {
    return errorTile('No chart config', savedChart);
  }
  var chartCfg = savedChart.chartConfig;
  switch (chartCfg.type) {
    case 'big_number': return adaptBigNumber(chartCfg, results);
    case 'cartesian':  return adaptCartesian(chartCfg, results, savedChart);
    case 'table':      return adaptTable    (chartCfg, results, savedChart);
    case 'pie':
    case 'funnel':
    case 'treemap':    return adaptPieFunnelTreemap(chartCfg, results, savedChart);
    case 'gauge':      return adaptGauge    (chartCfg, results, savedChart);
    case 'map':
    case 'sankey':
    case 'custom':     return adaptUnsupported(chartCfg, results, savedChart);
    default:           return adaptUnsupported(chartCfg, results, savedChart);
  }
}

module.exports = { adapt: adapt, KIND: KIND };
