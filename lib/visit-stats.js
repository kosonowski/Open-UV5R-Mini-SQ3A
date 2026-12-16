// Optional, first-party page statistics for the public website.
const ENDPOINT = 'https://stats.sq3a.pl/api/v1/collect';
const CHOICE = 'sq3a.uv5r.stats.opt-in.v1';
const VISITOR = 'sq3a.stats.visitor.uv5r';
const SESSION = 'sq3a.stats.session.uv5r';
const TABS = new Set(['remote', 'diagnostics', 'updates', 'apps', 'tools', 'make']);

const copy = {
  pl: {
    title: 'Statystyki odwiedzin',
    summary: 'Opcjonalny pomiar odsłon pomaga rozwijać UV‑5R Mini. Po włączeniu SQ3A Statistics otrzymuje nazwę odwiedzanej sekcji oraz losowe identyfikatory wizyty i przeglądarki. Usługa zapisuje też zaszyfrowany adres IP. Możesz wycofać zgodę w każdej chwili.',
    on: 'Pomiar jest włączony.',
    off: 'Pomiar jest wyłączony.',
    blocked: 'Pomiar jest wyłączony przez ustawienie prywatności przeglądarki.',
    allow: 'Włącz pomiar', deny: 'Wyłącz pomiar', close: 'Zamknij',
    dashboard: 'Zobacz statystyki SQ3A', privacy: 'Prywatność w SQ3A Statistics',
  },
  en: {
    title: 'Visit statistics',
    summary: 'Optional page view statistics help us develop UV‑5R Mini. If enabled, SQ3A Statistics receives the section visited and random visit and browser IDs. The service also stores the IP address in encrypted form. You can turn off measurement here at any time.',
    on: 'Measurement is on.',
    off: 'Measurement is off.',
    blocked: 'Your browser’s privacy setting has disabled measurement.',
    allow: 'Enable measurement', deny: 'Disable measurement', close: 'Close',
    dashboard: 'View SQ3A statistics', privacy: 'SQ3A Statistics privacy',
  },
};

function read(storage, key) {
  try { return window[storage].getItem(key); } catch { return null; }
}

function write(storage, key, value) {
  try {
    if (value === null) window[storage].removeItem(key);
    else window[storage].setItem(key, value);
  } catch { /* the choice applies to the current page if storage is unavailable */ }
}

function randomId(storage, key) {
  const saved = read(storage, key);
  if (/^[A-Za-z0-9_-]{20,128}$/.test(saved ?? '')) return saved;
  const id = crypto.randomUUID?.() ?? Array.from(crypto.getRandomValues(new Uint8Array(16)),
    value => value.toString(16).padStart(2, '0')).join('');
  write(storage, key, id);
  return id;
}

function blocked() {
  return navigator.globalPrivacyControl === true || navigator.doNotTrack === '1' || window.doNotTrack === '1';
}

export function mountVisitStats(trigger, language, page, views) {
  const text = copy[language] ?? copy.en;
  const dialog = document.createElement('dialog');
  dialog.className = 'cps-dialog';
  dialog.setAttribute('aria-labelledby', 'visit-stats-title');
  dialog.innerHTML = (
    '<h2 id="visit-stats-title">' + text.title + '</h2>' +
    '<p>' + text.summary + '</p><p role="status"></p>' +
    '<p><a href="https://stats.sq3a.pl/">' + text.dashboard + '</a> · ' +
    '<a href="https://stats.sq3a.pl/privacy">' + text.privacy + '</a></p>' +
    '<div class="actions"><button type="button" class="primary" data-allow>' + text.allow + '</button>' +
    '<button type="button" data-deny>' + text.deny + '</button>' +
    '<form method="dialog"><button>' + text.close + '</button></form></div>'
  );
  document.body.append(dialog);

  let choice = read('localStorage', CHOICE);
  let visitor, session, previousPath;
  let pending = new AbortController();
  const allow = dialog.querySelector('[data-allow]');
  const deny = dialog.querySelector('[data-deny]');
  const status = dialog.querySelector('[role=status]');

  function updateStatus() {
    const permitted = !blocked();
    status.textContent = !permitted ? text.blocked : choice === 'yes' ? text.on : text.off;
    allow.disabled = !permitted || choice === 'yes';
    deny.disabled = choice === 'no';
  }

  function record() {
    if (choice !== 'yes' || blocked()) return;
    const tab = page === 'remote' ? location.hash.slice(1) : page;
    const path = Object.hasOwn(views, tab) ? (tab === 'home' ? '/' : '/' + views[tab][0])
      : TABS.has(tab) ? '/programmer/' + tab : '/remote.html';
    if (previousPath === path) return;
    previousPath = path;
    visitor ??= randomId('localStorage', VISITOR);
    session ??= randomId('sessionStorage', SESSION);
    fetch(ENDPOINT, {
      method: 'POST',
      credentials: 'omit',
      referrerPolicy: 'no-referrer',
      signal: pending.signal,
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ site_id: 'uv5r', visitor_id: visitor, session_id: session, path }),
    }).catch(() => { /* browsing and radio operations work without statistics */ });
  }

  function setChoice(value, persist) {
    choice = value;
    if (persist) write('localStorage', CHOICE, choice);
    if (choice === 'yes' && !blocked()) {
      if (pending.signal.aborted) pending = new AbortController();
      record();
    } else {
      pending.abort();
      write('localStorage', VISITOR, null);
      write('sessionStorage', SESSION, null);
      visitor = session = previousPath = undefined;
    }
    updateStatus();
  }

  trigger.addEventListener('click', event => {
    event.preventDefault();
    updateStatus();
    dialog.showModal();
  });
  dialog.addEventListener('close', () => {
    (trigger.getClientRects().length ? trigger : document.getElementById('menu-trigger'))?.focus();
  });
  allow.addEventListener('click', () => setChoice('yes', true));
  deny.addEventListener('click', () => setChoice('no', true));
  window.addEventListener('storage', event => {
    if (event.key === CHOICE || event.key === null) setChoice(read('localStorage', CHOICE), false);
  });
  if (page === 'remote') window.addEventListener('hashchange', record);
  record();
}
