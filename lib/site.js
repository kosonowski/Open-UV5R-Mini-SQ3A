// Shared by the landing page, cable installer and the connected workspace.
const icons = {
  logo: 'M12 12v10m0-16a3 3 0 1 1 0 6 3 3 0 1 1 0-6M6.5 3.5a8 8 0 0 0 0 11M17.5 3.5a8 8 0 0 1 0 11M3 1a12 12 0 0 0 0 16M21 1a12 12 0 0 1 0 16',
  home: 'm3 10 9-8 9 8v11H3Zm6 11V12h6v9',
  flash: 'M4 16v5h16v-5M12 3v13m-5-5 5 5 5-5',
  remote: 'M12 12v9m0-15a3 3 0 1 0 .1 0ZM6 3a9 9 0 0 0 0 13M18 3a9 9 0 0 1 0 13',
  apps: 'M3 3h7v7H3Zm11 0h7v7h-7ZM3 14h7v7H3Zm11 0h7v7h-7Z',
  tools: 'M3 6h5m4 0h9M3 17h10m4 0h4M8 3h4v6H8Zm5 11h4v6h-4Z',
  make: 'm7 6-6 6 6 6m10-12 6 6-6 6M14 3l-4 18',
  changes: 'M4 5h16M4 12h16M4 19h11',
  wiki: 'M12 6Q6 3 2 5v14q4-2 10 1 6-3 10-1V5q-5-2-10 1v14',
  source: 'M14 3h7v7m0-7L10 14M10 5H3v16h16v-7',
  coffee: 'M3 9h14v5a4 4 0 0 1-4 4H7a4 4 0 0 1-4-4zM17 10h2a2 2 0 0 1 0 4h-2M3 21h16M8 3v3m5-3v3',
  menu: 'M3 6h18M3 12h18M3 18h18',
  theme: 'M3 12a9 9 0 1 1 18 0 9 9 0 1 1-18 0M12 3v18',
};
const icon = key => `<svg aria-hidden="true" width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor"
  stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="${icons[key]}"/></svg>`;

export function mountSite(language) {
  const top = document.querySelector('header[data-site]');
  if (!top) return;
  const page = top.dataset.site;
  const tr = (pl, en) => language === 'pl' ? pl : en;
  const workspace = page === 'remote';
  const sections = [
    ['home', 'index.html', 'Start', 'Home'],
    ['flash', 'flash.html', 'Instalacja', 'Installer'],
    ['remote', 'remote.html#remote', 'Sterowanie', 'Remote control'],
    ['apps', 'remote.html#apps', 'Aplikacje', 'Apps'],
    ['tools', 'remote.html#tools', 'Narzędzia', 'Tools'],
    ['make', 'remote.html#make', 'Twórz aplikacje', 'App builder'],
    ['changes', page === 'home' ? '#changes' : 'index.html#changes', 'Historia zmian', 'Changelog'],
    ['wiki', 'wiki/index.html', 'Instrukcja', 'User guide'],
    ['source', 'https://github.com/kosonowski/Open-UV5R-Mini-SQ3A', 'GitHub', 'GitHub'],
    ['coffee', 'https://buycoffee.to/kosonowski', 'Postaw kawę', 'Buy me a coffee'],
  ];
  const brand = '<strong>UV-5R Mini</strong><span>SQ3A Edition</span>';
  const nav = document.createElement('nav');
  nav.id = 'sections';
  nav.className = 'site-nav';
  nav.setAttribute('aria-label', tr('Menu główne', 'Main menu'));
  const items = sections.map(([id, url, pl, en]) => {
    const href = workspace && url.startsWith('remote.html#') ? url.slice('remote.html'.length) : url;
    return (id === 'changes' ? `<span class="nav-label">${tr('Informacje', 'Information')}</span>` : '') +
      `<a id="n-${id}" href="${href}"${id === 'wiki' ? ' data-wiki-link' : ''}>${icon(id)}${tr(pl, en)}</a>`;
  });
  nav.innerHTML = `<div class="wordmark">${icon('logo')}<div class="brand-name">${brand}</div></div>${items.join('')}`;
  top.before(nav);
  const mark = () => {
    if (workspace) return;
    const active = page === 'home' && location.hash === '#changes' ? 'changes' : page;
    nav.querySelector('[aria-current]')?.removeAttribute('aria-current');
    document.getElementById('n-' + active).setAttribute('aria-current', 'page');
  };
  mark();
  window.addEventListener('hashchange', mark);
  const connection = top.querySelector('.conn-bar');
  top.innerHTML = `<button id="menu-trigger" type="button" aria-controls="sections" aria-expanded="false" aria-label="${tr('Menu główne', 'Main menu')}">${icon('menu')}</button>
    <div class="mini-brand brand-name">${brand}</div>
    <div class="site-options">
      <label class="theme-pick">${icon('theme')}
        <select id="theme" aria-label="${tr('Motyw', 'Theme')}">
          <option value="auto">${tr('Według systemu', 'Follow system')}</option>
          <option value="light">${tr('Jasny', 'Light')}</option>
          <option value="dark">${tr('Ciemny OLED', 'Dark OLED')}</option>
        </select>
      </label>
      <select id="flash-locale" data-site-language aria-label="${tr('Język', 'Language')}">
        <option value="pl" lang="pl">PL</option><option value="en" lang="en">EN</option>
      </select>
    </div>`;
  if (connection) top.insertBefore(connection, top.querySelector('.site-options'));
  const theme = document.getElementById('theme');
  const appearance = globalThis.SQ3A_THEME;
  theme.value = document.documentElement.dataset.theme || 'auto';
  theme.addEventListener('change', () => appearance?.apply(theme.value));
  // Move the existing controls into the same drawer as the links on small screens.
  const options = top.querySelector('.site-options');
  const menu = document.getElementById('menu-trigger');
  const narrow = matchMedia('(max-width: 62rem)');
  function toggle(open) {
    nav.classList.toggle('is-open', open);
    menu.setAttribute('aria-expanded', String(open));
    if (open) (nav.querySelector('[aria-current]') || nav.querySelector('a')).focus();
  }
  function resize() {
    toggle(false);
    if (narrow.matches) nav.append(options);
    else top.append(options);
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
