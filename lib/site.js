// Shared by the landing page, cable installer and the connected workspace.
const icons = {
  logo: 'M12 12v10m0-16a3 3 0 1 1 0 6 3 3 0 1 1 0-6M6.5 3.5a8 8 0 0 0 0 11M17.5 3.5a8 8 0 0 1 0 11M3 1a12 12 0 0 0 0 16M21 1a12 12 0 0 1 0 16',
  home: 'm3 10 9-8 9 8v11H3Zm6 11V12h6v9',
  flash: 'M4 16v5h16v-5M12 3v13m-5-5 5 5 5-5',
  remote: 'M12 12v9m0-15a3 3 0 1 0 .1 0ZM6 3a9 9 0 0 0 0 13M18 3a9 9 0 0 1 0 13',
  diagnostics: 'M3 12h4l3-7 4 14 3-7h4',
  updates: 'M20 5v5h-5M4 19v-5h5m-4-4a7 7 0 0 1 11-4l4 4M4 14l4 4a7 7 0 0 0 11-4',
  apps: 'M3 3h7v7H3Zm11 0h7v7h-7ZM3 14h7v7H3Zm11 0h7v7h-7Z',
  tools: 'M3 6h5m4 0h9M3 17h10m4 0h4M8 3h4v6H8Zm5 11h4v6h-4Z',
  android: 'M6 3h12v18H6Zm5 15h2',
  make: 'm7 6-6 6 6 6m10-12 6 6-6 6M14 3l-4 18',
  about: 'M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18m0 8v5m0-8h.01',
  changes: 'M4 5h16M4 12h16M4 19h11',
  report: 'M3 5h18v12H9l-6 4Zm4 4h10M7 13h7',
  stats: 'M4 20h16M6 17v-5m6 5V8m6 9V4',
  wiki: 'M12 6Q6 3 2 5v14q4-2 10 1 6-3 10-1V5q-5-2-10 1v14',
  source: 'M14 3h7v7m0-7L10 14M10 5H3v16h16v-7',
  coffee: 'M10 2v2m4-2v2M6 2v2m12 4h1a3 3 0 1 1 0 6h-1M3 8h15v9a4 4 0 0 1-4 4H7a4 4 0 0 1-4-4V8Z',
  menu: 'M3 6h18M3 12h18M3 18h18',
  sun: 'M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8Zm0-6v2m0 16v2M2 12h2m16 0h2M4.9 4.9l1.4 1.4m11.4 11.4 1.4 1.4m0-14.2-1.4 1.4M6.3 17.7l-1.4 1.4',
  moon: 'M20.9 14.3A9 9 0 0 1 9.7 3.1a9 9 0 1 0 11.2 11.2Z',
  system: 'M3 4h18v13H3Zm9 13v3m-4 0h8',
};
const icon = key => `<svg aria-hidden="true" width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor"
  stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="${icons[key]}"/></svg>`;

export const projectViews = {
  home: ['index.html', 'Start', 'Home'],
  flash: ['flash.html', 'Instalacja', 'Installer'],
  about: ['about.html', 'O projekcie', 'About the project'],
  android: ['android.html', 'Android', 'Android'],
  changes: ['changelog.html', 'Historia zmian', 'Changelog'],
  report: ['report.html', 'Zgłoś błąd', 'Report a bug'],
  wiki: ['wiki/index.html', 'Instrukcja', 'User guide'],
};

export function mountSite(language) {
  const top = document.querySelector('header[data-site]');
  if (!top) return;
  const page = top.dataset.site;
  const tr = (pl, en) => language === 'pl' ? pl : en;
  const workspace = page === 'remote';
  const embedded = location.hostname === 'appassets.androidplatform.net';
  const showStats = location.origin === 'https://uv5r.sq3a.pl' && window === window.top;
  const sections = [
    ['home', ...projectViews.home],
    ['flash', ...projectViews.flash],
    ['remote', 'remote.html#remote', 'Sterowanie', 'Remote control'],
    ['diagnostics', 'remote.html#diagnostics', 'Diagnostyka', 'Diagnostics'],
    ['updates', 'remote.html#updates', 'Aktualizacje', 'Updates'],
    ['apps', 'remote.html#apps', 'Dodatki', 'Add-ons'],
    ['tools', 'remote.html#tools', 'Narzędzia', 'Tools'],
    ['make', 'remote.html#make', 'Twórz aplikacje', 'App builder'],
    ...['about', 'android', 'changes', 'report', 'wiki'].map(id => [id, ...projectViews[id]]),
    ['source', 'https://github.com/kosonowski/Open-UV5R-Mini-SQ3A', 'GitHub', 'GitHub'],
  ];
  const brand = '<strong>UV-5R Mini</strong><span>SQ3A Edition</span>';
  const nav = document.createElement('nav');
  nav.id = 'sections';
  nav.className = 'site-nav';
  nav.setAttribute('aria-label', tr('Menu główne', 'Main menu'));
  const items = sections.map(([id, url, pl, en]) => {
    let href = workspace && (!embedded || id === 'home') && Object.hasOwn(projectViews, id) ? '#' + id
      : workspace && url.startsWith('remote.html#') ? url.slice('remote.html'.length)
        : id === 'wiki' && embedded && language === 'en' ? 'wiki/en/index.html' : url;
    if (id === 'flash' && !embedded && !workspace && page !== 'flash') href = 'remote.html#flash';
    if (embedded && !href.startsWith('#') && !href.startsWith('https://')) {
      const publicUrl = new URL(href, 'https://uv5r.sq3a.pl/');
      if (['flash', 'android', 'about', 'changes', 'report'].includes(id)) publicUrl.searchParams.set('lang', language);
      href = publicUrl.href;
    }
    const newTab = workspace && id === 'source';
    return (id === 'about' ? `<span class="nav-label">${tr('Informacje', 'Information')}</span>` : '') +
      `<a id="n-${id}" href="${href}"${id === 'wiki' && !embedded && !workspace ? ' data-wiki-link' : ''}${newTab ? ' target="_blank" rel="noopener"' : ''}>${icon(id)}${tr(pl, en)}</a>`;
  });
  const support = `<a id="n-coffee" class="site-support" href="https://buycoffee.to/kosonowski" target="_blank" rel="noopener noreferrer"
    aria-label="${tr('Postaw kawę (otwiera się w nowej karcie)', 'Buy me a coffee (opens in a new tab)')}">
    <span class="site-support-icon">${icon('coffee')}</span><span class="site-support-label">${tr('Postaw kawę', 'Buy me a coffee')}</span>
  </a>`;
  const statsLink = showStats ? `<a id="n-stats" href="https://stats.sq3a.pl/">${icon('stats')}${tr('Statystyki odwiedzin', 'Visit statistics')}</a>` : '';
  nav.innerHTML = `<div class="wordmark">${icon('logo')}<div class="brand-name">${brand}</div></div>${items.join('')}${statsLink}
    <div class="site-nav-footer">
      <p class="site-support-copy">${tr('Podoba Ci się projekt? Pomóż mi go rozwijać.', 'Enjoying the project? Help me keep it going.')}</p>
      ${support}
    </div>`;
  top.before(nav);
  if (showStats)
    import('./visit-stats.js').then(({ mountVisitStats }) => {
      mountVisitStats(nav.querySelector('#n-stats'), language, page, projectViews);
    }).catch(() => { /* the link still opens the public dashboard */ });
  if (!workspace) nav.querySelector('#n-' + page)?.setAttribute('aria-current', 'page');
  const connection = top.querySelector('.conn-bar');
  top.innerHTML = `<button id="menu-trigger" type="button" aria-controls="sections" aria-expanded="false" aria-label="${tr('Menu główne', 'Main menu')}">${icon('menu')}</button>
    <div class="mini-brand brand-name">${brand}</div>
    <div class="site-options">
      <button id="theme" type="button"></button>
      <select id="flash-locale" data-site-language aria-label="${tr('Język', 'Language')}">
        <option value="pl" lang="pl">PL</option><option value="en" lang="en">EN</option>
      </select>
    </div>
    ${workspace ? '' : `<a class="button primary site-connect" href="remote.html?connect=1#remote"
      aria-label="${tr('Połącz z radiem w programatorze', 'Connect to the radio in the programmer')}">${tr('Połącz', 'Connect')}</a>`}`;
  if (connection) top.insertBefore(connection, top.querySelector('.site-options'));
  const theme = document.getElementById('theme');
  const appearance = globalThis.SQ3A_THEME;
  const modes = [
    { mode: 'light', glyph: 'sun', label: tr('jasny', 'light') },
    { mode: 'dark', glyph: 'moon', label: tr('ciemny OLED', 'dark OLED') },
    { mode: 'auto', glyph: 'system', label: tr('według systemu', 'follow system') },
  ];
  const currentMode = () => Math.max(0, modes.findIndex(({ mode }) => mode === document.documentElement.dataset.theme));
  const nextMode = () => modes[(currentMode() + 1) % modes.length];
  function showTheme() {
    const current = modes[currentMode()], next = nextMode();
    const label = tr(`Ustaw motyw ${next.label} (obecnie ${current.label})`, `Switch theme to ${next.label} (currently ${current.label})`);
    theme.innerHTML = icon(current.glyph);
    theme.title = label;
    theme.setAttribute('aria-label', label);
  }
  showTheme();
  theme.addEventListener('click', () => {
    appearance?.apply(nextMode().mode);
    showTheme();
    theme.dispatchEvent(new Event('change'));
  });
  // Language stays in the navigation drawer on a phone; theme is directly accessible.
  const options = top.querySelector('.site-options');
  const footer = nav.querySelector('.site-nav-footer');
  const menu = document.getElementById('menu-trigger');
  const narrow = matchMedia('(max-width: 62rem)');
  function toggle(open) {
    nav.classList.toggle('is-open', open);
    menu.setAttribute('aria-expanded', String(open));
    if (open) (nav.querySelector('[aria-current]') || nav.querySelector('a')).focus();
  }
  function resize() {
    toggle(false);
    if (narrow.matches) {
      top.insertBefore(theme, options);
      nav.insertBefore(options, footer);
    } else {
      options.prepend(theme);
      top.append(options);
    }
  }
  resize();
  narrow.addEventListener('change', resize);
  menu.addEventListener('click', () => toggle(!nav.classList.contains('is-open')));
  document.addEventListener('click', e => {
    if (!menu.contains(e.target) && (!nav.contains(e.target) || e.target.closest('a'))) toggle(false);
  });
  document.addEventListener('focusin', e => { if (!nav.contains(e.target) && !menu.contains(e.target)) toggle(false); });
  document.addEventListener('keydown', e => {
    if (e.key === 'Escape' && nav.classList.contains('is-open')) { toggle(false); menu.focus(); }
  });
}
