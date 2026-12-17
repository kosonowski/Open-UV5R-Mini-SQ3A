// The pages without a network: always the newest from the server, and the last seen ones when there is none. Only the
// pages themselves: what builds firmware (versions, market, toolchain, sdk) is never answered from here.
const KEEP = 'pages-61';
const SHELL = ['index.html', 'home.js', 'lib/home-content.js', 'lib/home-page-pl.js', 'lib/radio-gallery.js', 'startup.css', 'startup.js', 'remote.html', 'remote.js', 'apps.js', 'style.css', 'site.css', 'theme.js', 'lib/site.js', 'lib/versions.js', 'app.webmanifest', 'cps.js', 'lib/cps.js', 'lib/repeaters.js',
  'lib/remote-locale.js', 'lib/remote-page-pl.js', 'lib/remote-messages-pl.js', 'lib/aprs-diagnostics.js', 'lib/radio-diagnostics.js', 'lib/rx-diagnostics.js', 'lib/android-link.js', 'lib/ours.js', 'lib/appinfo.js', 'lib/catalog-pl.js',
  'tools.js', 'lib/radio-settings-guide.js', 'lib/radio-menu.js', 'lib/radio-backup.js', 'lib/radio-presence.js', 'data/repeaters.json', 'img/app-192.png',
  'img/app_skins_pl.png', 'img/app_skins_en.png', 'img/app_taskman_pl.png', 'img/app_taskman_en.png', 'img/app_repeaters_pl.png', 'img/app_repeaters_en.png',
  'img/app_signal_pl.png', 'img/app_signal_en.png', 'img/app_battery_pl.png', 'img/app_battery_en.png', 'img/main_sr3po_direct.png', 'img/radio-lcd-multiwatch.png',
  'img/uv5r-radio-cutout.png', 'img/baofeng-mini5-sq3a.png', 'img/installer-layouts-pl.png', 'img/installer-layouts-en.png',
  'img/app_btinfo_pl.png', 'img/app_btinfo_en.png', 'img/app_bt_cps_pl.png', 'img/app_bt_cps_en.png',
  'img/app_minisiege.png', 'img/app_rns_tnc.png', 'lib/transfer-screen.js'];

self.addEventListener('install', e => {
  self.skipWaiting();
  e.waitUntil(caches.open(KEEP).then(c => c.addAll(SHELL.map(path => new Request(path, { cache: 'reload' })))).catch(() => {}));
});
self.addEventListener('activate', e => e.waitUntil((async () => {
  for (const k of await caches.keys()) if (k.startsWith('pages-') && k !== KEEP) await caches.delete(k);
  await self.clients.claim();
})()));
self.addEventListener('fetch', e => {
  const u = new URL(e.request.url), path = u.pathname.slice(new URL(self.registration.scope).pathname.length);
  if (e.request.method !== 'GET' || u.origin !== location.origin || e.request.headers.has('range')) return;
  // An open page may still be running a client that fetches this index with the default cache mode.
  if (path === 'versions/index.json') {
    e.respondWith(fetch(e.request, { cache: 'no-cache' }));
    return;
  }
  if (!['changelog.json', 'data/repeaters.json', 'wiki/img/pl/main-names.png'].includes(path) && !/^([\w-]+\.(html|js|css|webmanifest))?$|^(lib|img)\/[\w./-]+\.(js|png|webp)$/.test(path)) return;
  e.respondWith((async () => {
    const c = await caches.open(KEEP);
    try {
      const r = await fetch(e.request, { cache: 'no-cache' });
      if (r.ok && r.type === 'basic') e.waitUntil(c.put(u.origin + u.pathname, r.clone()));
      return r;
    } catch (err) {
      const r = await c.match(u.origin + u.pathname);
      if (r) return r;
      throw err;
    }
  })());
});
