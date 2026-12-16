// Our apps that aren't part of a build: github.com/MegaTheLEGEND/UV-5R-Mini-Apps. The site has a copy of them (apps/index.json, by
// mksite.py) and each one built for the external flash (market/, by mkmarket.mjs). What changed in the repository since then is read
// from GitHub and built on the page. Used by apps.js and, in Node, mkmarket.mjs and tests/userapp_host.mjs.
import { nameOf, versionOf, authorOf, warnOf, rfOf, word, forShelf, idOf } from './userapp.js';
import { aboutOf, applyManifest, fetchRepo } from './repos.js';
import { joinFiles } from './appfiles.js';
import { crc32 } from './patch.js';
import { appById, retiredSignalMeter } from './appinfo.js?v=meter-v2';

export const OURS = { owner: 'MegaTheLEGEND', name: 'UV-5R-Mini-Apps', ref: '', path: '' };
const STORE = 'uv5r-ours', EVERY = 10 * 60e3;
export const CATS = ['Tools', 'Listen', 'Digital', 'Games', 'Bluetooth', 'Other', 'Hardware mod'];
// An app that needs a change to the radio itself (APP_MOD: what change) has a section of its own, and its card says so first, and
// whether it has been tried with the change on a radio (APP_MOD_TRIED: by whom, when). (Hidden until tried before 1.0.11.)
export const HW = 'Hardware mod';
export const RF_WARN = 'RF: it can transmit; the core checks the band, power and every other refusal.';

export const sumOf = code => crc32(new TextEncoder().encode(code));

// one source file -> what its card needs
export function entry(code, path, pictures = []) {
  const parts = path.split('/');
  const pic = [parts.at(-2) && parts.at(-2) + '.png', parts.at(-1).replace(/\.(c|cpp)$/, '.png')].find(p => pictures.includes(p));
  const name = nameOf(code), cat = word(code, 'CATEGORY'), news = word(code, 'NEWS'), hw = word(code, 'MOD', 400), tried = word(code, 'MOD_TRIED', 120), rf = rfOf(code);
  if (!name) throw new Error(path + ': no USER_APP line');
  const ver = versionOf(code);
  return { name, ver, author: authorOf(code), path, code, sum: sumOf(code), title: word(code, 'TITLE') || name, cat: hw ? HW : CATS.includes(cat) && cat !== HW ? cat : 'Other', text: aboutOf(code, name).replace(/^./, c => c.toUpperCase()), rf: !!rf,
    warn: [hw && 'Hardware mod: it needs ' + hw.replace(/[.]$/, '') + '.' + (tried ? '' : ' Not yet tried with the change on a radio.'), rf && RF_WARN, warnOf(code)].filter(Boolean).join(' '), hidden: false, news: news ? { [`${ver >> 8}.${ver & 255}`]: news } : {}, pic: pic ? 'apps/pictures/' + pic : null };
}

// of the site's copy: its code, with its manifest (mksite.py: code, or files: [{name, text}])
export const codeOf = a => applyManifest(a.files ? joinFiles(a.files) : a.code, a.manifest);

// the site's copy
export async function loadOurs(base, get = u => fetch(u, { cache: 'no-cache' })) {
  const r = await get(base + 'apps/index.json');
  if (!r.ok) throw new Error('our apps: ' + r.status);
  const d = await r.json();
  return { sha: d.sha, time: d.time || 0, pictures: d.pictures, apps: d.apps.map(a => ({
    ...entry(codeOf(a), a.path, d.pictures), pinned: !!a.pinned,
  })).filter(a => !retiredSignalMeter(a.name, a.ver)) };
}

// What the repository has now, looked at once in ten minutes; null: nothing newer, or GitHub can't be asked
export async function newerOurs(site, now = Date.now(), get = (u, o) => fetch(u, o)) {
  const open = kept => {
    if (kept.sha === site.sha || !kept.apps) return null;
    const pinned = site.apps.filter(a => a.pinned);
    const names = new Set(pinned.map(a => a.name));
    const updated = kept.apps.map(a => {
      const app = entry(a.code, a.path, site.pictures);
      if (!app.pic && a.picture?.startsWith(`https://raw.githubusercontent.com/${OURS.owner}/${OURS.name}/`))
        app.pic = a.picture;
      return app;
    }).filter(a => !names.has(a.name) && !retiredSignalMeter(a.name, a.ver));
    return { sha: kept.sha, pictures: site.pictures, apps: [...updated, ...pinned] };
  };
  let kept = null;
  try { kept = JSON.parse(localStorage.getItem(STORE) || 'null'); } catch { /* private window */ }
  if (kept?.pictureVersion !== 1) kept = null;
  if (kept && kept.at > now - EVERY && kept.from === site.sha) return open(kept);
  try {
    const r = await fetchRepo(OURS, get, kept?.apps ? [site.sha, kept.sha] : [site.sha]);
    const older = !r.same && r.time < (site.time || 0);      // GitHub answers with an older commit for a while after a push
    kept = { at: now, from: site.sha, sha: r.sha, pictureVersion: 1,
      apps: older ? null : r.same ? (r.sha === site.sha ? null : kept.apps) : r.apps.map(({ path, code, picture }) => ({ path, code, picture })) };
    try { localStorage.setItem(STORE, JSON.stringify(kept)); } catch { /* full, or a private window */ }
    return open(kept);
  } catch { return null; }
}

// the version of the market to take one from: the newest whose apps the radio's system runs
export const marketFits = (version, radio) => !radio ||
  (version.layout === radio.layout && version.api >>> 16 === radio.api >>> 16 &&
    (version.api & 0xFFFF) <= (radio.api & 0xFFFF));
export const shelfVersion = (market, have) => market?.versions.find(v => v.extra && marketFits(v, have)) || null;
export const builtOf = (version, app) => version?.extra?.find(x => x.name === app.name && x.sum === app.sum) || null;

export function repeaterCatalogueUpdate(apps, version, radio) {
  const app = apps.find(row => row.pinned && row.name === 'REPEATERS');
  const installed = radio.ext?.find(row => row.name === 'REPEATERS');
  if (!app || !installed || !radio.shelf || app.ver <= installed.ver) return null;
  return builtOf(version, app) ? app : null;
}

// The site's built one, for this radio; null: there is none of this source
export async function fetchOurs(base, version, app, have, get = u => fetch(u)) {
  const x = builtOf(version, app);
  if (!x) return null;
  const r = await get(`${base}market/${version.sha}/${x.file}`);
  if (!r.ok) throw new Error(`${app.name}: ${r.status}`);
  const bin = new Uint8Array(await r.arrayBuffer());
  if (bin.length !== x.size || crc32(bin) !== x.crc) throw new Error(app.name + ': damaged download, try again');
  return forShelf(bin, have, app.name, app.code);
}

// Their rows for the list. have: lib/updater.js radioInfo, or null. state as in market.js; 'old': this radio's system can't have it yet
export function ourRows(apps, market, have) {
  const v = shelfVersion(market, have);
  return apps.map(a => {
    const matches = have?.all.filter(m => m.name === a.name) || [];
    const ext = matches.find(m => m.ext);
    const internal = matches.find(m => !m.ext);
    const mod = a.name === 'SIGNAL METER' && internal && internal.ver >= (ext?.ver || a.ver) ? internal : ext || internal || null;
    const built = builtOf(v, a);
    const missing = !built && v?.extra?.every(x => x.name !== a.name) && !a.fresh;     // this version can't have it (APP_NEEDS)
    const id = idOf(a.code);
    const supportedId = !have || !id || id >= (have.shelf?.minid ?? 3);
    const can = !!v && !missing && supportedId && (!have || !!have.shelf);
    const move = can && !!have?.mods.some(m => m.name === a.name && !appById(m.id)?.bundled);
    return { ...a, id: 'o:' + a.name, ours: true, img: null, mod, move, app: { id: mod?.id || 0, ver: a.ver, size: built?.size || mod?.size || 0, crc: a.sum },
      state: !have ? 'available' : mod ? (can && (move || mod.ver < a.ver) ? 'update' : 'installed') : can ? 'available' : 'old' };
  });
}
