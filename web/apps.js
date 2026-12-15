// The Apps tab of remote.html: every app there is, with or without a radio; what is in the connected radio, what has an
// update, adding and removing, and the system's own update. remote.js owns the link and calls connected() and
// disconnected(). See docs/PATCH-UPDATE.md.
import { buildFirmware } from './lib/build.js';
import { loadIndex, loadVersion, buildName, versionLabel, radioVersionLabel, isSq3aRelease, recentVersionOptions } from './lib/versions.js';
import { cfgCode, cfgSwitches } from './lib/cfg.js';
import { remember, recall } from './lib/buildcache.js';
import { loadMarket, fetchApp, shelf } from './lib/market.js';
import { roomOf, verText, systemOf, sectorSum, headOf } from './lib/patch.js';
import { loadOurs, newerOurs, ourRows, fetchOurs, shelfVersion, CATS } from './lib/ours.js';
import { buildOwn, withApp } from './lib/ownbuild.js';
import { systemNews, appNews } from './lib/news.js';
import { APP_ROOM, RUN_KB, appPicture, appAuthor } from './lib/appinfo.js';
import { KINDS } from './lib/ufw.js';
import { GOOD_LAYOUT, radioInfo, askRadio, waitMenu, radioState, inSlot, bye, compare, install, commitOf, firmwareUpgrade } from './lib/updater.js';
import { t, textIn } from './lib/remote-locale.js';
import { preparationProgress, TransferMessage, transferProblem } from './lib/transfer-locale.js';
import { language, number } from './lib/locale.js';
import { catalogue, updates, warnings } from './lib/catalog-pl.js';
import './lib/screenshot-preview.js';

const $ = id => document.getElementById(id);
const BASE = new URL('.', import.meta.url).href;
const DAY = 24 * 3600 * 1000;
let link = null, have = null, index = null, market = null, version = null, busy = false, own = null, ours = [];
let after = () => {};                    // what to do when the radio restarts (remote.js)
let restart = null;
const params = new URLSearchParams(location.search);
let show = 'all', search = params.get('search') || '', categoryFilter = '';
const SHOW_MODS = params.has('mods');   // apps needing a hardware change, not tried with it yet (ours.js HW)
const picked = new Map();                // app id -> 'add' | 'remove': changes waiting to be sent in one go
export const updating = () => busy;
export const radioApps = () => have?.all || null;
export const radioHave = () => have;
export const ourNames = () => ours.map(a => a.name);
export const marketVersion = () => {       // the newest of the site's that the connected radio can run apps of
  const fits = v => !have || (v.api >>> 16 === have.api >>> 16 && (v.api & 0xFFFF) <= (have.api & 0xFFFF));
  return market?.versions.find(fits)?.sha || null;
};
// An app needs a newer system: the newest of the site's is chosen at the top, if this radio can go to it. -> its name, or ''
// fits: async sha -> has that version what the app needs?
export async function chooseNewer(fits) {
  const v = market?.versions[0];
  if (busy || restart || own || !v || !have || !(await fits(v.sha))) return '';
  const was = [version, $('a-sysver').value];
  const set = (ver, sys) => {
    version = ver;
    renderAppVersions(ver?.sha);
    renderSystemVersions(sys);
    render();
  };
  set(v, v.sha);
  if (!pending().system) { set(...was); return ''; }     // it has that one, or the site doesn't know the radio's
  const button = $('a-all').hidden ? $('a-sys') : $('a-all');
  const name = displayVersion(v);
  msg(t('Version {0} selected. Use “{1}” to install it.', name, button.textContent));
  button.scrollIntoView({ block: 'center' });
  return name + (v.release ? '' : t(", which is not released yet"));
}
export const hasApp = id => !!have?.all.some(m => m.id === id);   // in the connected radio

function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }
function msg(t, kind = '') { for (const id of ['amsg', 'upmsg']) { $(id).textContent = t; $(id).className = 'msg ' + kind; } }
function log(t) { const l = $('alog'); l.textContent += t + '\n'; l.scrollTop = l.scrollHeight; }
const buildLog = message => log(preparationProgress(message));
const percent = new Intl.NumberFormat(language, { style: 'percent' });
function stage(text, state = 'active') {
  const box = $('a-activity'), label = $('a-stage');
  box.hidden = false;
  if (label.textContent === text && box.dataset.state === state) return;
  box.dataset.state = state;
  label.textContent = text;
  $('a-percent').textContent = '';
  $('abar').removeAttribute('value');
  $('abar').hidden = state !== 'active';
}
function bar(done, total) {
  if (!(total > 0)) return;
  const fraction = Math.min(1, done / total);
  $('abar').value = fraction;
  $('a-percent').textContent = percent.format(Math.floor(fraction * 100) / 100);
}
const buildStages = { download: 'Downloading the compiler…', compile: 'Compiling firmware…', link: 'Linking firmware…' };
function buildProgress(step, done, total) {
  stage(t(buildStages[step]));
  bar(done, total);
}
const transferStages = { system: 'Sending firmware to the radio…', app: 'Sending app {0}…',
  'check-system': 'Verifying the firmware transfer…', 'check-app': 'Verifying app {0}…' };
const kb = n => number.format(Math.round(n / 102.4) / 10) + ' KB';
const split = v => 'src/module/map.h' in v.files;
// the radio's build and the site's newest, as commits of the site's index
const here = () => (index && have && commitOf(index, have.build)) || null;
const radioLocale = () => have?.locale || language;
const transferOptions = { log, text: t, reason: transferProblem, stage: (step, name) => stage(t(transferStages[step], name)) };
const commit = sha => index?.commits.find(c => c.sha === sha) || null;
const releaseRef = sha => index?.releases.find(r => r.sha === sha) || null;
const displayVersion = v => {
  const ref = releaseRef(v.sha) || commit(v.sha);
  return ref ? versionLabel(ref) : v.name || versionLabel(v);
};
function apps() {
  const h = here(), v = version && commit(version.sha);
  const std = shelf(version, have, !!(h && v && h.time >= v.time));
  // some of ours are a part of older versions: those count while the radio has no room for apps in the external flash
  const here_ = have ? !!have.shelf : !!shelfVersion(market, null), mine = ourRows(ours, market, have).filter(o => !o.hidden || o.mod || SHOW_MODS);
  return here_ ? [...std.filter(x => !mine.some(o => o.name === x.name)), ...mine]
    : [...std.filter(x => !(x.state === 'unknown' && mine.some(o => o.name === x.name))), ...mine.filter(o => !std.some(x => x.name === o.name && x.state !== 'unknown'))];
}
// the chosen ones as they go to the radio, in order; gone: what is deleted first
async function getApps(list, gone = []) {
  let now = { ...have, mods: have.mods.filter(m => !gone.includes(m)), ext: have.ext.filter(m => !gone.includes(m)), all: have.all.filter(m => !gone.includes(m)) };
  if (now.shelf) now.shelf = { ...now.shelf, free: now.shelf.of - now.ext.reduce((a, m) => a + m.sectors, 0) };
  const out = [];
  for (const x of list) {
    if (!x.ours) { out.push(await fetchApp(BASE, version.sha, x.app)); continue; }
    const v = shelfVersion(market, have);
    let m = await fetchOurs(BASE, v, x, now);
    if (!m) {
      msg(t("Building {0}, which is newer than this page. The first time downloads the compiler (21 MB).", x.name));
      m = await buildOwn(x.code, v.sha, now, buildLog, () => {}, []);
    }
    now = withApp(now, m);
    out.push(m);
  }
  return out;
}
const sentKey = x => `${x.app.id}:${x.app.crc}`;
const sentBefore = () => { try { return JSON.parse(localStorage.getItem('uv5r-sent') || '[]'); } catch { return []; } };
function remember1(list) { try { localStorage.setItem('uv5r-sent', JSON.stringify([...new Set([...sentBefore(), ...list.map(sentKey)])].slice(-100))); } catch { /* */ } }
// what there is to update: a newer system, apps (market ones). Apps that need the newer system count when it comes along.
function pending() {
  const sha = $('a-sysver').value, h = here(), then = commit(sha);
  const system = !own && !!(h && then && h.sha !== then.sha && h.time < then.time && !(h.fw && h.fw === then.fw) && market?.versions.some(v => v.sha === sha && split2(v) && v.layout === have?.layout));
  const ups = apps().filter(x => x.state === 'update' || (system && version?.sha === sha && x.state === 'old' && x.mod && !x.ours));
  const target = market?.versions.find(v => v.sha === (system ? sha : version?.sha));
  return { system, ups, sha, h, then, name: target ? displayVersion(target) : '' };
}
const split2 = v => v.apps.length > 0;
const catalogueTitles = { APRS: 'APRS', SKINS: 'Radio skins' };
function displayApp(x, locale = language) {
  const translation = locale === 'pl' ? catalogue[x.name] : null;
  if (!translation) return Object.hasOwn(catalogueTitles, x.name) ? { ...x, title: catalogueTitles[x.name] } : x;
  const [title, text] = translation;
  const news = Object.fromEntries(Object.entries(x.news || {}).map(([ver, text]) => [ver, updates[x.name]?.[ver] ?? text]));
  const warn = x.warn && [warnings[x.name], x.rf && textIn(locale, 'RF: it can transmit; the core checks the band, power and every other refusal.')].filter(Boolean).join(' ');
  return { ...x, title, text, warn: warn || x.warn, news };
}
const newsLines = (x, locale = language) => {
  const n = appNews(displayApp(x, locale), x.mod?.ver || 0, x.app.ver || 0x100);
  return n.length || !x.move ? n : [textIn(locale, 'goes to the external flash')];
};
function newsOf(p, locale = language) {
  const tr = source => textIn(locale, source);
  const n = p.system && p.h && p.then ? systemNews(p.h.time, p.then.time).map(s => tr(s)) : [];
  for (const x of p.ups) for (const line of newsLines(x, locale)) n.push(`${displayApp(x, locale).title}: ${line}`);
  const quiet = p.ups.filter(x => !newsLines(x, locale).length);
  if (quiet.length) n.push(tr(quiet.length === p.ups.length ? 'Apps: ' : 'Also: ') +
    quiet.map(x => displayApp(x, locale).title).join(', '));
  if (p.system && !n.length) n.push(tr('Fixes and small changes'));
  return n;
}
function showNews(n) {
  $('a-news').textContent = '';
  $('a-news').append(...n.map(t => el('li', null, t)));
  $('a-newsbox').hidden = !n.length;
}
const kindOf = () => Object.keys(KINDS).find(k => KINDS[k].kind === have?.kind);

// --- the shelf
const BADGE = { installed: t("Installed"), update: t("Update"), available: '', old: t("Needs newer system"), builtin: t("Part of the system"), unknown: t("Installed") };

function wanted(x) {
  if (categoryFilter && x.cat !== categoryFilter) return false;
  const normalize = text => text.toLocaleLowerCase(language).normalize('NFD').replace(/\p{Diacritic}/gu, '').replace(/ł/g, 'l');
  const view = displayApp(x);
  const find = normalize(search.trim());
  if (find && !normalize(`${view.title} ${x.title} ${x.name} ${category(x.cat)} ${view.text}`).includes(find)) return false;
  return show === 'all' || (show === 'in' && x.mod) || (show === 'up' && (x.state === 'update' || (x.state === 'old' && x.mod && !x.ours))) || (show === 'out' && !x.mod && x.state !== 'builtin');
}

function cardPicture(app) {
  const picture = appPicture(app);
  if (picture.tagName !== 'IMG') return picture;
  const url = new URL(picture.src);
  if (!['http:', 'https:'].includes(url.protocol)) return picture;

  const preview = el('a', 'screenshot-link app-preview');
  preview.href = url.href;
  preview.dataset.screenshotPreview = t("Radio screen for {0}", app.title);
  preview.setAttribute('aria-label', t("Enlarge the radio screen for {0}", app.title));
  if (globalThis.HTMLDialogElement?.prototype.showModal) preview.setAttribute('aria-haspopup', 'dialog');
  preview.append(picture, el('span', null, t("Enlarge")));
  return preview;
}

function card(app) {
  const x = displayApp(app);
  const c = el('article', 'app-card' + (picked.has(x.id) ? ' picked' : '')), b = el('div', 'app-body');
  const head = el('div', 'app-head');
  head.append(el('h3', null, x.title));
  const badge = x.move && x.mod.ver >= x.app.ver ? t("Can move") : x.moves ? t("Must move") : x.ours && x.state === 'old' ? t("Needs newer system") : BADGE[x.state];
  if (badge) head.append(el('span', 'badge ' + x.state, badge));
  if (x.exp) head.append(el('span', 'exp', t("experimental")));
  b.append(head, el('p', 'app-text', x.text));
  const bits = [category(x.cat)], now = verText(x.mod?.ver), then = verText(x.app.ver);
  if (x.state === 'update' && then && x.app.ver > (x.mod?.ver || 0)) bits.push(now ? `${now} → ${then}` : t("new version ") + then);
  else if (now || then) bits.push(t("version ") + (now || then));
  if (x.app.size) bits.push(kb(x.app.size));
  if (have?.shelf && x.mod) bits.push(x.mod.ext ? t("in the external flash") : t("in the main flash"));
  if (x.state === 'unknown') bits.push(x.app.id >= 30 ? t("not one of ours") : t("not in this version"));
  if (x.move) bits.push(t("moving it makes room in the main flash"));
  if (x.moves) bits.push(t("the apps of the external flash run in its place"));
  if (x.other) bits.push(t("built a little differently from the site's"));
  if (x.bt) bits.push(t("needs a system built with Bluetooth"));
  const meta = el('p', 'app-meta', bits.join(' · '));
  meta.append(...appAuthor(x.author));
  b.append(meta);
  const acts = el('div', 'app-acts');
  const btn = (text, what, primary) => {
    const on = picked.get(x.id) === what, e = el('button', primary && !on ? 'primary' : '', on ? t("Undo") : text);
    e.type = 'button'; e.disabled = busy || !have;
    if (!have) e.title = t("Connect a radio first");
    e.setAttribute('aria-label', (on ? t("Undo: ") : '') + text + ' ' + x.title);
    e.onclick = () => { on ? picked.delete(x.id) : picked.set(x.id, what); render(); };
    acts.append(e);
  };
  if (x.state === 'available') btn(t("Install"), 'add', true);
  if (x.state === 'old' && !x.mod && !x.ours && canSystem()) btn(t("Install"), 'add', true);
  if (x.state === 'update') btn(x.moves || (x.move && x.mod.ver >= x.app.ver) ? t("Move") : t("Update"), 'add', true);
  if (x.mod) btn(t("Delete"), 'remove');
  if (x.other) btn(t("Reinstall"), 'add', false);
  if (x.state === 'update') {
    const n = x.move ? [] : newsLines(app);
    if (n.length) head.after(el('p', 'app-new', t("New: ") + n.join('. ')));
  }
  c.append(cardPicture(x), b);
  if (x.warn) {
    const warning = el('p', 'app-warn');
    const filename = 'RX-WIRE.md', start = x.warn.indexOf(filename);
    if (start < 0) warning.textContent = x.warn;
    else {
      const doc = el('a', null, filename);
      doc.href = 'https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/RX-WIRE.md';
      warning.append(x.warn.slice(0, start), doc, x.warn.slice(start + filename.length));
    }
    c.append(warning);
  }
  if (acts.childNodes.length) (x.warn ? c : b).append(acts);
  return c;
}

function category(name) {
  return name === 'Listen' && language === 'pl' ? 'Odbiór' : t(name);
}

function render() {
  // Listen (remote.js) only with the AUDIO LINK app in the radio
  document.getElementById('b-listen').hidden = !have?.all.some(m => m.name === 'AUDIO LINK');
  const list = apps(), box = $('a-cards');
  for (const id of [...picked.keys()]) if (!list.some(x => x.id === id && (picked.get(id) === 'remove' ? x.mod : x.state === 'available' || x.state === 'update' || x.state === 'old' || x.other))) picked.delete(id);
  const p = have ? pending() : { system: false, ups: [] }, ups = p.ups, free = list.filter(x => x.state === 'available');
  box.textContent = '';
  box.classList.toggle('no-radio', !have);
  const rows = list.filter(wanted);
  for (const cat of CATS) {
    const r = rows.filter(x => x.cat === cat).sort((a, b) => Number(!!b.pinned) - Number(!!a.pinned)
      || displayApp(a).title.localeCompare(displayApp(b).title, language));
    if (!r.length) continue;
    box.append(el('h3', 'sub-h', category(cat)));
    const g = el('div', 'app-grid');
    g.append(...r.map(card));
    box.append(g);
  }
  if (!rows.length) box.append(el('p', 'small', !version && !have ? '' : show === 'up' ? t("Nothing to update.") : t("Nothing here.")));
  for (const [id, label, n] of [['all', t("All"), list.length], ['in', t("Installed"), list.filter(x => x.mod).length], ['up', t("Updates"), ups.length], ['out', t("Not installed"), list.filter(x => !x.mod && x.state !== 'builtin').length]]) {
    const b = $('f-' + id);
    b.textContent = have || id === 'all' ? `${label} (${n})` : label;
    b.setAttribute('aria-pressed', show === id);
    b.disabled = !have && id !== 'all';
  }
  // the radio
  $('a-off').hidden = !!have;
  $('a-sysnow').hidden = $('a-on').hidden = $('a-build').hidden = !have;
  if (have) {
    const room = APP_ROOM - (have.shelf ? RUN_KB : 0), used = have.mods.filter(m => !have.shelf || !inSlot(m)).reduce((a, m) => a + roomOf(m.size) / 1024, 0);
    const taken = m => m.sectors || Math.ceil((m.size + 256) / 4096), ext0 = have.ext.reduce((a, m) => a + taken(m), 0);
    let after = used, ext = ext0;
    for (const x of list) if (picked.has(x.id)) {
      const gone = picked.get(x.id) === 'remove';
      if (x.mod) x.mod.ext ? ext -= taken(x.mod) : after -= have.shelf && inSlot(x.mod) ? 0 : roomOf(x.mod.size) / 1024;
      if (!gone) x.ours ? ext += taken(x.app) : after += roomOf(x.app.size) / 1024;
    }
    $('a-fill').style.width = Math.min(100, 100 * after / room) + '%';
    $('a-space').textContent = t("Main flash: {0} apps, {1} of {2} KB.", have.mods.length, after, room) + (have.shelf?.cache ? t(" The rest holds copies of installed apps, so they open at once.") : '');
    $('a-ext').hidden = !have.shelf;
    if (have.shelf) {
      $('a-xfill').style.width = Math.min(100, 100 * ext / have.shelf.of) + '%';
      $('a-xspace').textContent = t("External flash: {0} apps, {1} of {2} KB.", have.ext.length, ext * 4, have.shelf.of * 4);
    }
    const installedRelease = releaseRef(p.h?.sha);
    const installed = have.version ? radioVersionLabel(have.version) : installedRelease ? versionLabel(installedRelease) : have.build;
    $('a-sysnow').textContent = [installed, kindOf()?.toUpperCase(), have.batt >= 0 ? t("Battery {0}", percent.format(have.batt / 100)) : ''].filter(Boolean).join(' · ');
    $('a-build').textContent = have.stamp ? `${have.build} · ${have.stamp} UTC` : have.build;
  }
  const locked = busy || !!restart;
  $('a-all').disabled = locked;
  $('a-all').textContent = t(p.system ? 'Update firmware and apps ({0})' : 'Update apps ({0})', ups.length);
  $('a-all').hidden = !have || !ups.length;
  $('a-every').hidden = !have || free.length < 2;
  $('a-every').disabled = locked;
  $('a-every').textContent = t("Install others ({0})", free.length);
  showNews(have ? newsOf(p) : []);
  // what waits
  const n = picked.size, adds = [...picked.values()].filter(v => v === 'add').length;
  $('a-cart').hidden = !n || !have;
  $('a-cart-text').textContent = [adds && t("{0} to install or update", adds), n - adds && t("{0} to delete", n - adds)].filter(Boolean).join(', ');
  $('a-apply').disabled = $('a-clear').disabled = locked;
  for (const id of ['a-sys', 'a-version', 'a-file', 'a-sysver', 'a-sys-archive', 'a-app-archive'])
    $(id).disabled = locked || (id === 'a-sys' && !have);
  systemLine();
}

const canSystem = () => !!(have && version && commit(version.sha));
function systemLine() {
  $('a-target-label').textContent = own ? t('Version from the catalogue') : t('Version to install');
  if (!have) { $('a-sysline').textContent = ''; return; }
  const h = here(), then = commit($('a-sysver').value);
  $('a-sysline').textContent = own ? t("Your own firmware.bin is chosen.") : !then ? '' : h?.sha === then.sha ? t("The radio has this version.")
    : h && h.time < then.time ? t("This version is newer than the radio's.") : h ? t("This version is older than the radio's.")
      : t("This site does not know that build.");
}

// --- doing things: one at a time, buttons off, the page's other polling stopped
async function run(fn) {
  if (busy || restart || !link) return;
  busy = true; render();
  $('alog').textContent = '';
  msg('');
  stage(t('Preparing the update…'));
  let awake = null;                      // a phone's screen going off would stop the transfer
  try { awake = await navigator.wakeLock?.request('screen'); } catch { /* not allowed now */ }
  try { await fn(); } catch (e) {
    const message = t("Not done: ") + transferProblem(e);
    stage(t('Update stopped'), 'bad');
    msg(message, 'bad');
    log(message);
  }
  try { await awake?.release(); } catch { /* */ }
  busy = false; render();
}

async function menu(system, n, label, notes = []) {
  await askRadio(link, system, n, label, notes);
  stage(t('Waiting for confirmation on the radio…'));
  msg(t("Press MENU on the radio to go ahead."));
  const r = await waitMenu(link, () => !!link);
  if (r !== 'go') { await bye(link); throw new TransferMessage(r === 'no' ? t("Later was chosen on the radio. Nothing changed.") : t("Nobody pressed MENU on the radio. Nothing changed.")); }
  stage(t('Preparing the transfer…'));
  msg('');
}

function sent(system, expectedSum) {
  stage(t('Waiting for the radio to restart…'));
  msg(t('Transfer finished. Keep the radio on until it restarts.'));
  picked.clear();
  const l = link;
  restart = { expectedSum, timeout: setTimeout(() => {
    restart = null;
    stage(t('Restart could not be confirmed'), 'bad');
    msg(t('Reconnect the radio once its main screen is visible.'), 'warn');
    render();
  }, system ? 125000 : 35000) };
  setTimeout(() => {
    if (link === l && l) Promise.resolve(after(system)).catch(e => log(transferProblem(e)));
  }, 1500);
}

// the picked changes: deletes first, then the rest, one restart
const apply = () => run(async () => {
  const list = apps().filter(x => picked.has(x.id));
  const gone = list.filter(x => picked.get(x.id) === 'remove').map(x => x.mod), add = list.filter(x => picked.get(x.id) === 'add');
  msg(t("Getting the apps…"));
  const mods = await getApps(add, gone);
  if (add.some(x => x.state === 'old')) {              // they need the newer system: it comes along
    const p = pending(), ups = p.ups.filter(x => picked.get(x.id) !== 'remove' && !add.includes(x));
    const more = await getApps(ups, gone);
    await menu(true, mods.length + more.length, displayVersion(version), newsOf({ ...p, ups: [...add, ...ups] }, radioLocale()));
    await holding(async () => sendSystem(await buildSystem(version.sha), [...mods, ...more], gone), [...add, ...ups]);
    return;
  }
  await menu(false, list.length, list.length === 1 ? (gone.length ? 'DELETE ' : '') + list[0].name : mods.length ? displayVersion(version) : 'DELETE APPS', mods.length ? newsOf({ system: false, ups: add }, radioLocale()) : gone.length > 1 ? gone.map(m => m.name) : []);
  stage(mods.length ? t('Preparing the transfer…') : t('Removing apps…'));
  msg(mods.length ? t("Sending. Keep the radio on.") : t("Deleting."));
  await install(link, have, null, { ...transferOptions, system: false, mods, removes: gone, progress: bar });
  remember1(add);
  sent(false);
});

// apps of people's own (make.js, sources.js): built for this radio already
const ownRun = async fn => {
  if (!link || !have) throw new TransferMessage(t("connect a radio first"));
  if (busy || restart) throw new TransferMessage(t("something else is being sent"));
  let failed = null;
  await run(async () => { try { await fn(); } catch (e) { failed = e; throw e; } });
  if (failed) throw failed;
};
const ownMenu = async (n, label, notes) => {
  await askRadio(link, false, n, label, notes);
  stage(t('Waiting for confirmation on the radio…'));
  const r = await waitMenu(link, () => !!link);
  if (r !== 'go') { await bye(link); throw new TransferMessage(r === 'no' ? t("Later was chosen on the radio. Nothing changed.") : t("Nobody pressed MENU on the radio. Nothing changed.")); }
  stage(t('Preparing the transfer…'));
};
export const installOwn = (mods, say, progress) => ownRun(async () => {
  const one = mods.length === 1, same = have.all.some(x => x.id === mods[0].id);
  const tr = (key, ...args) => textIn(radioLocale(), key, ...args);
  await ownMenu(mods.length, one ? mods[0].name : tr('{0} OWN APPS', mods.length),
    [...(one ? [tr(same ? 'YOUR OWN APP AGAIN' : 'YOUR OWN APP')] : mods.slice(0, 4).map(m => m.name)), tr('NOT CHECKED BY US')]);
  say(t("Sending. Keep the radio on."));
  await install(link, have, null, { ...transferOptions, system: false, mods, progress });
  say(t("{0}: sent. Look in MENU, APPS after the restart.", mods.map(m => m.name).join(', ')), 'good');
  sent(false);
});
export const removeOwn = (mod, say) => ownRun(async () => {
  await ownMenu(1, 'DELETE ' + mod.name, []);
  await install(link, have, null, { ...transferOptions, system: false, mods: [], removes: [mod] });
  say(t("{0} is out. The radio is restarting.", mod.name), 'good');
  sent(false);
});

// work that takes a while after MENU: the radio's screen stays open meanwhile
async function holding(fn, list) {
  const l = link, alive = setInterval(() => radioState(l).catch(() => {}), 10000);
  try { await fn(); remember1(list); } finally { clearInterval(alive); }
}

async function buildSystem(sha = $('a-sysver').value) {
  if (own) return own;
  const v = await loadVersion(BASE, index, sha, buildLog);
  if (!split(v)) throw new TransferMessage(t("that version is from before updates in parts: it needs a full cable update"));
  const old = await recall(have.sum);      // the switches this radio's system was built with, if this browser built it
  const sw = { ...(old?.switches || {}) };
  for (const k of Object.keys(sw)) if (!v.features.some(f => f.name === k)) delete sw[k];
  const kind = kindOf();
  if (!kind) throw new TransferMessage(t("unknown kind of radio"));
  const name = buildName(index, v, cfgCode(v.features, sw));
  msg(t("Building ") + displayVersion(v) + t(". The first time downloads the compiler (21 MB)."));
  const r = await buildFirmware(BASE, v, sw, name, buildLog, KINDS[kind].goal, '', name === have.build ? have.stamp : undefined, buildProgress);
  await remember(r.bin, sw, v.sha);
  return r.bin;
}

// The system the radio runs, to patch against: this browser's own build of it if kept, else rebuilt here from the
// version its build name names. A rebuild has the same sources and compiler as the build it stands for, so a radio
// flashed somewhere else still takes a few KB of changes instead of the whole system (more than the stage holds).
const hx = n => (n >>> 0).toString(16).padStart(8, '0');
const say = (...a) => console.info('[update]', ...a);
async function runningSystem() {
  const kept = await recall(have.sum);
  if (kept) {
    say(t("base: this browser built the system the radio runs"), hx(have.sum));
    return kept.sys;
  }
  const h = here(), kind = kindOf();
  say(t("no build of the radio's system in this browser:"), {
    build: have.build, sum: hx(have.sum), layout: have.layout, kind: have.kind, api: have.api, siteVersion: h ? h.sha : null });
  if (!h || !kind) {
    say(t("the site cannot name that build (its name is not one of its versions): the whole system would have to go"));
    return null;                     // a build the site cannot name: the whole system, as before
  }
  try {
    const v = await loadVersion(BASE, index, h.sha, buildLog);
    if (!split(v)) {
      say(t("that version has no system of its own (from before updates in parts): no base"));
      return null;                   // from before updates in parts
    }
    // which compiler and which switches built the image on the radio: its name ends -web-<id>-c<code> (versions.js
    // buildName; the code is web/lib/cfg.js)
    const tc = (/-web-([0-9a-f]{6,16})(?:-c[0-9a-f]+)?$/.exec(have.build || '') || [])[1] || '';
    if (tc && tc !== (index.toolchain || '') && !(index.toolchains || []).includes(tc)) {
      say(t("the radio's build says compiler {0}; this site has {1} only", tc, index.toolchain || t("another one")));
      log(t("The radio was built by compiler {0}, which this site does not carry (it has {1}), so it cannot rebuild that image. Flash the newest build once with the cable, or give this page the firmware.bin the radio runs.", tc, index.toolchain || t("another one")));
      return null;
    }
    // The name is in the image's system header (src/app/version.c: .syshead.build), so the rebuild has to carry the
    // radio's own name, not today's: a radio flashed before names carried the compiler (`v1.0.21-web`) built with
    // `v1.0.21-web-9269a36c` would differ in that one string and never match.
    const cfg = (/-c([0-9a-f]+)$/.exec(have.build || '') || [])[1] || '';
    const sw = cfg ? cfgSwitches(v.features, cfg) : null;
    if (cfg && !sw) say(t("the build settings code is not one this version makes:"), cfg);
    const rb = have.build || buildName(index, v, cfgCode(v.features, sw || {}));
    say(t("rebuilding it:"), { version: v.sha, name: rb, compiler: tc || t("the site's"), from: v.from || 'site',
      switches: sw || t("the version's own features.mk") });
    msg(t("Rebuilding the system this radio runs, to send only what changed."));
    // Reproduce the exact previous system, including the UTC time in ABOUT.
    stage(t('Preparing the current firmware for comparison…'));
    const r = await buildFirmware(BASE, v, sw || {}, rb, buildLog, KINDS[kind].goal, tc, have.stamp, buildProgress);
    const sys = systemOf(r.bin), sum = sys && sectorSum(sys);
    say(t("rebuilt:"), { system: sys ? sys.length : 0, sum: sum ? hx(sum) : null, radio: hx(have.sum),
      same: sum === have.sum, nameInImage: sys ? headOf(sys).build : null, layoutInImage: sys ? headOf(sys).layout : null });
    if (!sum || sum !== have.sum) {       // other switches, or not our build: no base
      say(t("the rebuild is not the system the radio runs (the sums differ): the whole system would have to go"));
      log(t("The rebuild of {0} has system {1} but the radio runs {2}: sending the whole system instead.", rb, sum ? hx(sum) : t("(none)"), hx(have.sum)));
      return null;
    }
    await remember(r.bin, {}, v.sha);
    return sys;
  } catch (e) {
    say(t("rebuilding it failed:"), e);
    log(t("Could not rebuild the system this radio runs ({0}): sending the whole system instead.", transferProblem(e, 'Build details are available in the browser console.')));
    return null;
  }
}

// mods: the site's own builds of the apps to send (null: what differs in the image)
async function sendSystem(image, mods = null, removes = []) {
  const c = compare(have, image), old = c.system ? await runningSystem() : null;
  stage(t('Preparing the transfer…'));
  msg(t('Keep the radio on until it restarts.'));
  await install(link, have, c, { ...transferOptions, system: c.system, mods: mods || c.changed, removes, old, progress: bar });
  sent(c.system, c.system ? sectorSum(c.sys) : undefined);
}

const updateSystem = () => run(async () => {
  const image = await buildSystem(), c = compare(have, image), p = pending();
  const site = !own && version?.sha === p.sha;          // the apps come as the site has them, so nothing is left to update after
  const ups = site ? apps().filter(x => x.mod && (x.state === 'update' || (x.state === 'old' && !x.ours))) : [];
  const n = site ? ups.length : c.changed.length;
  if (!c.system && !n) { stage(t("The radio has exactly this already."), 'good'); return; }
  const mods = site ? await getApps(ups) : null;
  const next = index && releaseRef(commitOf(index, c.head.build)?.sha);
  await menu(c.system, n, next ? versionLabel(next) : c.head.build.slice(0, 20), own ? [] : newsOf({ ...p, system: c.system, ups }, radioLocale()));
  await sendSystem(image, mods);
  remember1(ups);
});

// the newest system and every app update in one go: one MENU press, one restart
async function installAll(p) {
  const mods = await getApps(p.ups);
  if (p.system) {
    await holding(async () => sendSystem(await buildSystem(p.sha), mods), p.ups);
    return;
  }
  msg(t("Sending. Keep the radio on."));
  await install(link, have, null, { ...transferOptions, system: false, mods, progress: bar });
  remember1(p.ups);
  sent(false);
}
const updateAll = () => run(async () => {
  const p = pending();
  await menu(p.system, p.ups.length, p.name, newsOf(p, radioLocale()));
  await installAll(p);
});

// --- the radio's own UPDATE AVAILABLE screen, when it connects and the site has something newer
// A radio of an older flash layout than the newest version's: only the cable takes it across.
const CABLE = t("Needs one full cable update: PTT-A and = at power-on, then Build and flash.");
async function offer() {
  if (!index || !market) return;
  if (have && market.versions.some(v => v.layout > have.layout)) { msg(CABLE, 'warn'); return; }
  const p = pending(), { system: newer, ups, name } = p;
  if (!newer && !ups.length) { msg(p.h ? t("The radio has the newest version.") : t("Connected."), 'good'); return; }
  const before = sentBefore(), stuck = ups.filter(x => before.includes(sentKey(x)));
  if (!newer && stuck.length === ups.length) {         // sent already, and the radio still has the old one: don't nag
    msg(t("{0}: sent before, the radio still has the old one. Try again.", stuck.map(x => x.title).join(', ')), 'bad');
    return;
  }
  let later = {};
  try { later = JSON.parse(localStorage.getItem('uv5r-later') || '{}'); } catch { /* */ }
  const what = [newer && t("Version {0} is out", name), ups.length && t("Apps with an update: {0}", ups.length)].filter(Boolean).join(', ');
  if (later[name] && Date.now() - later[name] < DAY) { msg(t("{0}. You chose later on the radio today.", what)); return; }
  msg(t("{0}. Press MENU on the radio to install.", what));
  await askRadio(link, newer, ups.length, name, newsOf(p, radioLocale()));
  const l = link, r = await waitMenu(l, () => link === l && !busy, 90000);
  if (r === 'no') { try { localStorage.setItem('uv5r-later', JSON.stringify({ [name]: Date.now() })); } catch { /* */ } msg(t("Later was chosen on the radio.")); }
  if (link !== l || busy) return;
  if (r !== 'go') { await bye(l); return; }
  await run(() => installAll(p));
}

function renderVersionOptions(id, toggleId, releases, all, selected) {
  const sel = $(id), toggle = $(toggleId), expanded = toggle.getAttribute('aria-expanded') === 'true';
  const recent = releases.length ? releases : all;
  const rows = expanded ? all : recentVersionOptions(recent, selected, all);
  sel.replaceChildren(...rows.map(([value, name]) => new Option(name, value)));
  sel.value = selected || '';
  toggle.hidden = all.length <= rows.length && !expanded;
  toggle.textContent = t(expanded ? 'Hide older versions' : 'Show older versions');
}
function renderAppVersions(selected) {
  const list = market?.versions || [];
  const option = v => [v.sha, `${displayVersion(v)} (${v.date})${v.release ? '' : t(", newest, not released")}`];
  const releases = list.filter(v => {
    const ref = releaseRef(v.sha);
    return ref && isSq3aRelease(ref);
  });
  renderVersionOptions('a-version', 'a-app-archive', releases.map(option), list.map(option), selected);
}
function renderSystemVersions(selected) {
  const option = r => [r.sha, `${versionLabel(r)} (${r.date})`];
  const commits = index?.commits || [], releases = index?.releases || [];
  const all = commits.map(c => {
    const rel = releaseRef(c.sha);
    return rel ? option(rel) : [c.sha, `${versionLabel(c)} (${c.date}) ${t(c.subject).slice(0, 50)}`];
  });
  renderVersionOptions('a-sysver', 'a-sys-archive', releases.filter(isSq3aRelease).map(option), all, selected);
}

for (const [id, toggleId, refresh] of [['a-version', 'a-app-archive', renderAppVersions], ['a-sysver', 'a-sys-archive', renderSystemVersions]]) {
  $(toggleId).addEventListener('click', e => {
    const toggle = e.currentTarget;
    toggle.setAttribute('aria-expanded', toggle.getAttribute('aria-expanded') !== 'true');
    refresh($(id).value);
  });
}

// --- start, link up, link down
const ready = (async () => {
  try { index = await loadIndex(BASE); } catch { /* a bare copy of the site */ }
  try { market = await loadMarket(BASE); market.versions = market.versions.filter(v => v.layout >= GOOD_LAYOUT); } catch (e) {
    msg(transferProblem(e, 'The app catalogue could not be loaded. Try refreshing the page.'));
  }
  try {
    const site = await loadOurs(BASE);
    ours = site.apps;
    newerOurs(site).then(n => {          // the repository has newer ones: a moment later
      if (!n) return;
      const was = new Map(site.apps.map(a => [a.name, a.sum]));
      ours = n.apps.map(a => ({ ...a, fresh: was.get(a.name) !== a.sum }));
      render();
      document.dispatchEvent(new Event('our-apps'));
    });
    document.dispatchEvent(new Event('our-apps'));
  } catch { /* a bare copy of the site */ }
  const pick = market?.versions.find(v => v.sha === index?.installer) || market?.versions.find(v => v.release) || market?.versions[0] || null;
  version = pick;
  renderAppVersions(version?.sha);
  $('a-verrow').hidden = (market?.versions.length || 0) < 2;
  renderSystemVersions(version?.sha || index?.head);
  render();
})();

// Only show the browser prompt for a known upgrade. Don't open a simultaneous
// request on the radio or start writing when the user asks to see its details.
const notice = $('fw-notice');
function showUpgrade() {
  const update = firmwareUpgrade(index, have);
  if (!update || busy || own) return false;
  const { from, to } = update;
  const compatible = market?.versions.some(v => v.sha === to.sha && split2(v) && v.layout === have.layout);
  const summary = t("Your radio runs {0}. The latest release is {1}.", versionLabel(from), versionLabel(to));
  $('fw-summary').textContent = summary;
  $('fw-action').textContent = compatible ? t("Review the changes before deciding whether to install.")
    : t("Use the cable installer for this update.");
  msg(summary);
  $('fw-review').onclick = () => {
    notice.close();
    if (!compatible) {
      window.open('flash.html?lang=' + language, '_blank', 'noopener');
      return;
    }
    renderSystemVersions(to.sha);
    render();
    location.hash = 'apps';
    requestAnimationFrame(() => {
      const area = $('a-system');
      area.scrollIntoView({ block: 'start' });
      area.tabIndex = -1;
      area.focus({ preventScroll: true });
    });
  };
  notice.showModal();
  return true;
}
$('fw-later').addEventListener('click', () => notice.close());

export async function connected(l, restarted) {
  if (link === l && have) return;
  notice.close();
  link = l; after = restarted; have = null; picked.clear();
  await ready;
  if (link !== l) return;
  let info;
  try { info = await radioInfo(l); } catch {
    if (link !== l) return;
    msg(t("This build cannot change apps yet. Flash a current build by cable once."));
    render();
    return;
  }
  if (link !== l) return;
  have = info;
  if (have.layout < GOOD_LAYOUT) {
    have = null;
    msg(t("This build writes apps to the wrong place. Flash the newest build by cable once."), 'bad');
    render();
    return;
  }
  if (restart) {
    const { expectedSum, timeout } = restart;
    clearTimeout(timeout);
    restart = null;
    msg('');
    if (expectedSum === undefined) stage(t('Radio reconnected'), 'good');
    else if (have.sum === expectedSum) stage(t('Firmware update confirmed'), 'good');
    else stage(t('The radio is running a different firmware build'), 'bad');
  }
  render();
  if (!showUpgrade()) offer().catch(e => { if (link === l) msg(transferProblem(e)); });
}

export function disconnected() {
  notice.close();
  link = have = null;
  picked.clear();
  if (!restart && !busy) $('a-activity').hidden = true;
  msg('');
  render();
}

for (const id of ['all', 'in', 'up', 'out']) $('f-' + id).addEventListener('click', () => { show = id; render(); });
$('a-search').value = search;
$('a-search').addEventListener('input', e => { search = e.target.value; render(); });
$('a-category').append(new Option(t("All categories"), ''), ...CATS.map(cat => new Option(category(cat), cat)));
$('a-category').addEventListener('change', e => { categoryFilter = e.target.value; render(); });
$('a-apply').addEventListener('click', apply);
$('a-clear').addEventListener('click', () => { picked.clear(); render(); });
$('a-all').addEventListener('click', updateAll);
$('a-every').addEventListener('click', () => { for (const x of apps()) if (x.state === 'available') picked.set(x.id, 'add'); render(); });
$('a-version').addEventListener('change', e => { version = market.versions.find(v => v.sha === e.target.value); picked.clear(); render(); });
$('a-sysver').addEventListener('change', () => { own = null; $('a-file').value = ''; render(); });
$('a-sys').addEventListener('click', updateSystem);
$('a-file').addEventListener('change', async e => {
  const f = e.target.files[0];
  own = null;
  if (!f) { render(); return; }
  const img = new Uint8Array(await f.arrayBuffer()), sys = systemOf(img);
  if (have && sys && sectorSum(sys) === have.sum) {      // the image the radio runs: a base, not an install
    await remember(img, {}, null);
    say(t("base: the firmware.bin the user chose is the system the radio runs"), hx(have.sum));
    msg(t("That is the firmware.bin the radio runs: the update sends only what changed."), 'good');
    render();
    return;
  }
  own = img;
  render();
});
