// Move interactive Pages visits to the project domain. Native API routes do not execute this script.
(() => {
  const prefix = '/Open-UV5R-Mini-SQ3A/';
  if (location.hostname !== 'kosonowski.github.io' || !location.pathname.startsWith(prefix)) return;
  const target = new URL('https://uv5r.sq3a.pl/');
  target.pathname = '/' + location.pathname.slice(prefix.length);
  target.search = location.search;
  target.hash = location.hash;
  if (target.searchParams.get('legacy') === '1') return;
  if (!target.searchParams.has('lang')) {
    try {
      const language = localStorage.getItem('sq3a-flasher-language');
      if (language === 'pl' || language === 'en') target.searchParams.set('lang', language);
    } catch { /* private browsing can restrict storage */ }
  }
  // Keep the old site usable while DNS propagates or the new host is down.
  const check = new AbortController();
  const timeout = setTimeout(() => check.abort(), 2000);
  fetch(new URL('/healthz', target), { cache: 'no-store', signal: check.signal })
    .then(response => { if (response.ok) location.replace(target.href); })
    .catch(() => {})
    .finally(() => clearTimeout(timeout));
})();
