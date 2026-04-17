var HTML = [
  '<!doctype html>',
  '<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">',
  '<title>Lightdash Settings</title>',
  '<style>',
  'body{font:16px -apple-system,system-ui,sans-serif;margin:0;padding:16px;background:#f5f5f7;color:#111;max-width:520px;margin:0 auto}',
  'h1{font-size:20px;margin:0 0 4px}',
  'p.sub{margin:0 0 16px;color:#666;font-size:13px}',
  'label{display:block;margin:14px 0 4px;font-weight:600;font-size:14px}',
  'input,textarea{width:100%;padding:10px;border:1px solid #ccc;border-radius:8px;font:inherit;box-sizing:border-box;background:#fff}',
  'textarea{min-height:120px;font-family:ui-monospace,monospace;font-size:13px}',
  '.row{display:flex;gap:12px;align-items:center}',
  '.row input[type=number]{width:80px}',
  '.row label{margin:0;font-weight:400}',
  'button{margin-top:20px;width:100%;padding:14px;font:inherit;font-weight:600;background:#7d3aed;color:#fff;border:0;border-radius:10px}',
  'button.cancel{background:#e5e5e7;color:#111;margin-top:8px}',
  '.hint{color:#666;font-size:12px;margin-top:4px}',
  '</style></head><body>',
  '<h1>Lightdash</h1>',
  '<p class="sub">Glance at your saved charts from your wrist. UP/DOWN to switch tiles, SELECT to refresh.</p>',
  '<form id="f" onsubmit="return submitForm(event)">',
  '<label for="siteUrl">Lightdash URL</label>',
  '<input id="siteUrl" type="url" placeholder="https://app.lightdash.cloud" required>',
  '<label for="pat">Personal Access Token</label>',
  '<input id="pat" type="password" placeholder="Settings &rarr; Personal access tokens" required>',
  '<label for="chartUrls">Chart URLs (one per line)</label>',
  '<textarea id="chartUrls" placeholder="https://app.lightdash.cloud/projects/.../saved/.../view" required></textarea>',
  '<div class="hint">Paste from your browser address bar.</div>',
  '<button type="submit">Save</button>',
  '<button type="button" class="cancel" onclick="cancel()">Cancel</button>',
  '</form>',
  '<script>',
  'function load(){try{var c=window.__current||{};',
  'document.getElementById("siteUrl").value=c.siteUrl||"";',
  'document.getElementById("pat").value=c.pat||"";',
  'document.getElementById("chartUrls").value=(c.chartUrls||[]).join("\\n");}catch(e){}}',
  'function submitForm(e){e.preventDefault();var c={',
  'siteUrl:document.getElementById("siteUrl").value.replace(/\\/$/, ""),',
  'pat:document.getElementById("pat").value,',
  'chartUrls:document.getElementById("chartUrls").value.split("\\n").map(function(s){return s.trim();}).filter(Boolean)};',
  'document.location="pebblejs://close#"+encodeURIComponent(JSON.stringify(c));return false;}',
  'function cancel(){document.location="pebblejs://close";}',
  'load();',
  '</script></body></html>'
].join('');

function buildUrl(currentJson) {
  var safe = currentJson.replace(/</g, '\\u003c');
  var html = HTML.replace('</head>',
    '<script>window.__current=' + safe + ';</script></head>');
  return 'data:text/html;charset=utf-8,' + encodeURIComponent(html);
}

module.exports = { buildUrl: buildUrl };
