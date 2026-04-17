var CHART_URL_RE = /\/projects\/([0-9a-f-]{36})\/saved\/([0-9a-f-]{36})/i;

function parseChartUrl(url) {
  var m = CHART_URL_RE.exec(url);
  return m ? { projectUuid: m[1], chartUuid: m[2] } : null;
}

function authHeaders(pat) {
  return {
    'Authorization': 'ApiKey ' + pat,
    'Content-Type':  'application/json'
  };
}

function request(method, url, headers, body) {
  return new Promise(function (resolve, reject) {
    var xhr = new XMLHttpRequest();
    xhr.open(method, url, true);
    Object.keys(headers).forEach(function (k) { xhr.setRequestHeader(k, headers[k]); });
    xhr.timeout = 15000;
    xhr.onload = function () {
      if (xhr.status >= 200 && xhr.status < 300) {
        try { resolve(JSON.parse(xhr.responseText)); }
        catch (e) { reject(new Error('bad JSON')); }
      } else {
        reject(new Error(method + ' ' + xhr.status));
      }
    };
    xhr.onerror   = function () { reject(new Error('network')); };
    xhr.ontimeout = function () { reject(new Error('timeout')); };
    xhr.send(body || null);
  });
}

function fetchConfig(siteUrl, pat, chartUuid) {
  return request('GET', siteUrl + '/api/v1/saved/' + chartUuid, authHeaders(pat))
    .then(function (j) { return j.results; });
}

function fetchResults(siteUrl, pat, chartUuid) {
  return request('POST',
    siteUrl + '/api/v1/saved/' + chartUuid + '/results',
    authHeaders(pat),
    JSON.stringify({ invalidateCache: false }))
    .then(function (j) { return j.results; });
}

module.exports = {
  parseChartUrl: parseChartUrl,
  fetchConfig:   fetchConfig,
  fetchResults:  fetchResults
};
