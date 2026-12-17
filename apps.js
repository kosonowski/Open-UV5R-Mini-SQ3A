// The Apps tab of remote.html: every app there is, with or without a radio; what is in the connected radio, what has an
// update, adding and removing, and the system's own update. remote.js owns the link and calls connected() and
// disconnected(). See docs/PATCH-UPDATE.md.
import { buildFirmware } from './lib/build.js?v=1.43';
import { loadIndex, loadVersion, buildName, versionLabel, radioVersionLabel, isSq3aRelease, latestSq3a, recentVersionOptions, releaseOption, formatBuildStamp } from './lib/versions.js';
import { cfgCode, cfgSwitches } from './lib/cfg.js';
import { remember, recall } from './lib/buildcache.js';
import { loadMarket, fetchApp, shelf } from './lib/market.js?v=meter-v2';
import { roomOf, verText, systemOf, sectorSum, headOf } from './lib/patch.js';
import { loadOurs, newerOurs, ourRows, fetchOurs, shelfVersion, marketFits, repeaterCatalogueUpdate, CATS, HW, RF_WARN } from './lib/ours.js?v=meter-v2';
import { buildOwn, withApp } from './lib/ownbuild.js';
import { systemNews, appNews } from './lib/news.js?v=1.43';
import { appRoomOf, appPicture, appAuthor, appTile } from './lib/appinfo.js?v=meter-v2';
import { KINDS } from './lib/ufw.js';
import { GOOD_LAYOUT, radioInfo, askRadio, waitMenu, inSlot, bye, compare, install, commitOf, firmwareUpgrade } from './lib/updater.js';
import { t, textIn } from './lib/remote-locale.js';
import { androidProgrammer } from './lib/android-link.js?v=0217';
import { preparationProgress, TransferMessage, transferProblem } from './lib/transfer-locale.js';
import { language, number } from './lib/locale.js';
import { catalogue, updates, warnings } from './lib/catalog-pl.js?v=meter-v2';
import './lib/screenshot-preview.js';
import { transferScreen } from './lib/transfer-screen.js?v=addon-fullscreen';

const $ = id => document.getElementById(id);
const BASE = new URL('.', import.meta.url).href;
const transfer = transferScreen(language);
let link = null, have = null, index = null, market = null, version = null, busy = false, own = null, ours = [];
let after = () => {};                    // what to do when the radio restarts (remote.js)
let restart = null, addonOfferSession = null;
let connectionSetup = false, infoError = false, selectedApps = '';
let catalogueVisible = false, catalogueCheck = null, lastAddonRead = 0;
let stageTimer;
let otherOperation = () => false;
const params = new URLSearchParams(location.search);
let show = 'all', search = params.get('search') || '', categoryFilter = '';
let catalogueView = 'cards';
try { if (localStorage.getItem('sq3a-addon-view') === 'list') catalogueView = 'list'; } catch { /* private window */ }
const SHOW_MODS = params.has('mods');   // apps needing a hardware change, not tried with it yet (ours.js HW)
const picked = new Map();                // app id -> 'add' | 'remove': changes waiting to be sent in one go
export const updating = () => busy;
export const transferLocked = () => transfer.active;
export function useRadioBusy(check) { otherOperation = check; }
export const awaitingRestart = session => restart?.session === session;
const actionsLocked = () => busy || !!restart || otherOperation() || connectionSetup || !!catalogueCheck || infoError;
function feedbackIn(hostId) {
  const host = $(hostId), panel = $('a-feedback');
  if (panel.parentElement === host || busy || restart) return;
  host.append(panel);
  hideStage();
  $('a-transfer-details').hidden = true;
  msg('');
}
export const radioApps = () => have?.all || null;
export const radioHave = () => have;
export const ourNames = () => ours.map(a => a.name);
export const marketVersion = () => {       // the newest of the site's that the connected radio can run apps of
  return market?.versions.find(v => marketFits(v, have))?.sha || null;
};
// An app needs a newer system: the newest of the site's is chosen at the top, if this radio can go to it. -> its name, or ''
// fits: async sha -> has that version what the app needs?
export async function chooseNewer(fits) {
  const newest = index && latestSq3a(index);
  const v = newest && market?.versions.find(v => v.sha === newest.sha);
  if (actionsLocked() || own || !v || !have || !(await fits(v.sha))) return '';
  if (!systemTarget(v.sha).system) return '';          // it has that one, or the site doesn't know the radio's
  renderSystemVersions(v.sha);
  render();
  location.hash = 'updates';
  const name = displayVersion(v);
  feedbackIn('a-system-feedback');
  msg(t('Version {0} selected. Use “{1}” to install it.', name, $('a-sys').textContent));
  return name;
}
export const hasApp = id => !!have?.all.some(m => m.id === id);   // in the connected radio

function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }
function msg(t, kind = '') { for (const id of ['amsg', 'upmsg']) { $(id).textContent = t; $(id).className = 'msg ' + kind; } }
function log(t) { const l = $('alog'); $('a-transfer-details').hidden = false; l.textContent += t + '\n'; l.scrollTop = l.scrollHeight; }
const buildLog = message => log(preparationProgress(message));
const percent = new Intl.NumberFormat(language, { style: 'percent' });
const readTime = new Intl.DateTimeFormat(language, { hour: '2-digit', minute: '2-digit' });
function hideStage() {
  clearTimeout(stageTimer);
  const box = $('a-activity');
  if (box.contains(document.activeElement)) {
    const update = $('a-sys');
    const target = box.dataset.operation === 'firmware' && !$('p-updates').hidden && !update.disabled ? update : $('b-one');
    target.focus({ preventScroll: true });
  }
  box.hidden = true;
}

$('a-activity-close').addEventListener('click', hideStage);

function stage(text, state = 'active', detail = '') {
  const active = state === 'active' || state === 'confirm';
  if (active) transfer.stage(text, detail);
  else transfer.end();
  const box = $('a-activity'), label = $('a-stage');
  if (!box.hidden && label.textContent === text && box.dataset.state === state) return;
  clearTimeout(stageTimer);
  box.hidden = false;
  $('a-activity-close').hidden = active;
  const instruction = $('a-activity-instruction');
  instruction.textContent = detail;
  instruction.hidden = !detail;
  box.dataset.state = state;
  label.textContent = text;
  $('a-percent').textContent = '';
  $('abar').removeAttribute('value');
  $('abar').hidden = !active;
  if (state === 'good') stageTimer = setTimeout(hideStage, 4500);
}
function bar(done, total) {
  if (!(total > 0)) return;
  const fraction = Math.min(1, done / total);
  transfer.progress(fraction);
  $('abar').value = fraction;
  $('a-percent').textContent = percent.format(Math.floor(fraction * 100) / 100);
}
const buildStages = {
  download: 'Downloading the compiler…', start: 'Starting the compiler…',
  compile: 'Compiling firmware…', link: 'Linking firmware…',
};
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
function apps(appVersion = version) {
  const h = here(), v = appVersion && commit(appVersion.sha);
  const std = shelf(appVersion, have, !!(h && v && h.time >= v.time));
  // some of ours are a part of older versions: those count while the radio has no room for apps in the external flash
  const here_ = have ? !!have.shelf : !!shelfVersion(market, null), mine = ourRows(ours, market, have)
    .filter(o => o.name !== 'NEAR RPTRS' && (!o.hidden || o.mod || SHOW_MODS))
    .filter(o => o.mod?.ext || !std.some(a => a.bundled && (!have || a.mod) && a.name === o.name && a.app.ver >= o.ver));
  const replaces = (o, x) => o.name === x.name || (x.mod && o.mod === x.mod) ||
    (x.id === 'builtin:signal' && o.name === 'SIGNAL METER' && o.state !== 'old');
  return here_ ? [...std.filter(x => !mine.some(o => replaces(o, x))), ...mine]
    : [...std.filter(x => !(x.state === 'unknown' && mine.some(o => replaces(o, x)))), ...mine.filter(o => !std.some(x => replaces(o, x) && x.state !== 'unknown'))];
}
// the chosen ones as they go to the radio, in order; gone: what is deleted first
async function getApps(list, gone, appVersion) {
  let now = { ...have, mods: have.mods.filter(m => !gone.includes(m)), ext: have.ext.filter(m => !gone.includes(m)), all: have.all.filter(m => !gone.includes(m)) };
  if (now.shelf) now.shelf = { ...now.shelf, free: now.shelf.of - now.ext.reduce((a, m) => a + m.sectors, 0) };
  const out = [];
  for (const x of list) {
    if (!x.ours) { out.push(await fetchApp(BASE, appVersion.sha, x.app)); continue; }
    const v = shelfVersion(market, have);
    let m = await fetchOurs(BASE, v, x, now);
    if (!m) {
      stage(t('Preparing add-on {0}…', x.name));
      msg(t("Building {0}, which is newer than this page. The first time downloads the compiler (21 MB).", x.name));
      m = await buildOwn(x.code, v.sha, now, buildLog, () => {}, []);
    }
    now = withApp(now, m);
    out.push(m);
  }
  return out;
}
function systemTarget(sha = $('a-sysver').value) {
  const h = here(), then = commit(sha);
  const system = !own && !!(h && then && h.sha !== then.sha && h.time < then.time && !(h.fw && h.fw === then.fw) && market?.versions.some(v => v.sha === sha && split2(v) && v.layout === have?.layout));
  return { system, h, then };
}
const split2 = v => v.apps.length > 0;
const catalogueTitles = { APRS: 'APRS', SKINS: 'Themes' };
function displayApp(x, locale = language) {
  const translation = locale === 'pl' && Object.hasOwn(catalogue, x.name) ? catalogue[x.name] : null;
  if (!translation) return Object.hasOwn(catalogueTitles, x.name) ? { ...x, title: catalogueTitles[x.name] } : x;
  const [title, text] = translation;
  const news = Object.fromEntries(Object.entries(x.news || {}).map(([ver, text]) => [ver, updates[x.name]?.[ver] ?? text]));
  const warn = x.warn && [
    warnings[x.name] ?? x.warn.replace(RF_WARN, '').trim(),
    x.rf && textIn(locale, RF_WARN),
  ].filter(Boolean).join(' ');
  return { ...x, title, text, warn, news };
}
const newsLines = (x, locale = language) => {
  const n = appNews(displayApp(x, locale), x.mod?.ver || 0, x.app.ver || 0x100);
  return n.length || !x.move ? n : [textIn(locale, 'goes to the external flash')];
};
function systemNewsOf(p, locale = language) {
  return p.system && p.h && p.then ? systemNews(p.h.time, p.then.time).map(s => textIn(locale, s)) : [];
}
function newsOf(p, locale = language) {
  const tr = source => textIn(locale, source);
  const n = systemNewsOf(p, locale);
  for (const x of p.ups) for (const line of newsLines(x, locale)) n.push(`${displayApp(x, locale).title}: ${line}`);
  const quiet = p.ups.filter(x => !newsLines(x, locale).length);
  if (quiet.length) n.push(tr(quiet.length === p.ups.length ? 'Apps: ' : 'Also: ') +
    quiet.map(x => displayApp(x, locale).title).join(', '));
  if (p.system && !n.length) n.push(tr('Fixes and small changes'));
  return n;
}
const selectedRelease = () => own ? null : releaseRef($('a-sysver').value);
function showNews(target) {
  const n = systemNewsOf(target);
  $('a-news').replaceChildren(...n.map(line => el('li', null, line)));
  $('a-news').hidden = !n.length;
  $('a-release-open').hidden = !selectedRelease();
  $('a-newsbox').hidden = $('a-release-open').hidden && !n.length;
}

async function showReleaseNotes(container, release) {
  const status = el('p', 'small', t('Loading release notes…'));
  status.setAttribute('role', 'status');
  container.replaceChildren(status);
  container.scrollTop = 0;
  try {
    const response = await fetch(BASE + 'changelog.json', { cache: 'no-cache' });
    if (!response.ok) throw new Error('changelog: ' + response.status);
    const releases = await response.json();
    const notes = releases.find(row => row.tag === release.tag)?.notes?.[language];
    if (notes?.body?.trim()) {
      // The site build renders this HTML from the repository's changelog.
      if (status.parentElement === container) container.innerHTML = notes.body;
    } else {
      status.textContent = t('No change list is available for this release.');
    }
  } catch {
    status.textContent = t('Could not load the release notes. Try again.');
  }
}
$('a-release-open').addEventListener('click', () => {
  const release = selectedRelease();
  if (!release) return;
  $('a-release-title').textContent = t('Changes in {0}', versionLabel(release));
  $('a-release-dialog').showModal();
  void showReleaseNotes($('a-release-notes'), release);
});
const kindOf = () => Object.keys(KINDS).find(k => KINDS[k].kind === have?.kind);

// --- the shelf
const BADGE = { installed: t("Installed"), update: t("Update"), available: t("Not installed"), old: t("Needs newer system"), builtin: t("Part of the system"), unknown: t("Installed") };
const hasAddonUpdate = x => x.state === 'update' ||
  (x.state === 'old' && x.mod && (!x.mod.ver || !x.app.ver || x.app.ver > x.mod.ver));

const catalogueSections = new Map([
  ['amateur-radio', 'Amateur radio tools'],
  ['other-tools', 'Other tools'],
  ['Games', 'Games'],
  [HW, 'Experimental add-ons requiring hardware changes'],
]);

const amateurRadioApps = new Set([
  'ANTENNA', 'APRS', 'CHANNELS', 'CW BEACON', 'ENH SPECTRUM', 'FREQ COPY', 'FREQ LIST',
  'GLASS', 'HAM REF', 'HEARD', 'LEVEL', 'MDC ID', 'MORSE', 'SAT', 'SIGNAL LEVEL', 'SIGNAL METER', 'LEGACY SIGNAL METER',
  'REPEATERS', 'SPECTRUM', 'TEXT', 'TONECALL', 'WATERFALL', 'ZONES',
]);

function catalogueSection(app) {
  if (app.cat === HW || app.cat === 'Games') return app.cat;
  return amateurRadioApps.has(app.name) ? 'amateur-radio' : 'other-tools';
}

function wanted(x) {
  const section = catalogueSection(x);
  if (categoryFilter && (catalogueSections.has(categoryFilter) ? section : x.cat) !== categoryFilter) return false;
  const normalize = text => text.toLocaleLowerCase(language).normalize('NFD').replace(/\p{Diacritic}/gu, '').replace(/ł/g, 'l');
  const view = displayApp(x);
  const find = normalize(search.trim());
  if (find && !normalize(`${view.title} ${x.title} ${x.name} ${category(x.cat)} ${t(catalogueSections.get(section))} ${view.text}`).includes(find)) return false;
  return show === 'all' || (show === 'in' && x.mod) || (show === 'up' && hasAddonUpdate(x)) || (show === 'out' && !x.mod && x.state !== 'builtin');
}

function cardPicture(app) {
  const picture = appPicture({ ...app, pic: app.pic || ours.find(other => other.name === app.name)?.pic });
  if (picture.tagName !== 'IMG') return picture;
  const url = new URL(picture.src);
  if (!['http:', 'https:'].includes(url.protocol)) return picture;

  const preview = el('a', 'screenshot-link app-preview');
  preview.href = url.href;
  preview.dataset.screenshotPreview = t("Radio screen for {0}", app.title);
  preview.setAttribute('aria-label', t("Enlarge the radio screen for {0}", app.title));
  if (globalThis.HTMLDialogElement?.prototype.showModal) preview.setAttribute('aria-haspopup', 'dialog');
  preview.append(picture, el('span', null, t("Enlarge")));
  picture.addEventListener('error', () => preview.replaceWith(appTile(app.title)), { once: true });
  return preview;
}

function card(app) {
  const x = displayApp(app);
  const c = el('article', 'app-card' + (picked.has(x.id) ? ' picked' : '')), b = el('div', 'app-body');
  const head = el('div', 'app-head');
  head.append(el('h3', null, x.title));
  const badge = x.state === 'available' && !have ? '' : x.move && x.mod.ver >= x.app.ver ? t("Can move")
    : x.moves ? t("Must move") : BADGE[x.state];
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
    e.type = 'button'; e.disabled = actionsLocked() || !have;
    if (!have) e.title = t("Connect a radio first");
    e.setAttribute('aria-label', (on ? t("Undo: ") : '') + text + ' ' + x.title);
    e.onclick = () => { on ? picked.delete(x.id) : picked.set(x.id, what); render(); };
    acts.append(e);
  };
  if (x.state === 'available') btn(t("Install"), 'add', true);
  if (x.state === 'old' && have && version) {
    const upgrade = el('a', 'button', t('Open firmware updates'));
    upgrade.href = '#updates';
    acts.append(upgrade);
  }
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
  if (acts.childNodes.length) c.append(acts);
  return c;
}

function category(name) {
  return name === 'Listen' && language === 'pl' ? 'Odbiór' : t(name);
}

const newerInstalledAddons = appVersion => apps(appVersion).filter(x =>
  x.mod && hasAddonUpdate(x) && (!x.mod.ver || !x.app.ver || x.app.ver > x.mod.ver));

function addonUpdateRows(updates) {
  return updates.map(x => {
    const line = el('li');
    const installed = verText(x.mod?.ver), next = verText(x.app.ver);
    const version = installed && next ? `${installed} → ${next}` : next || '';
    line.append(el('strong', null, displayApp(x).title));
    if (version) line.append(el('span', 'addon-update-version', version));
    if (x.state === 'old') line.append(el('span', 'badge old', t("Needs newer system")));
    return line;
  });
}

function showAddonUpdates(locked) {
  const appVersion = defaultApps(), updates = newerInstalledAddons(appVersion);
  const list = $('a-available-list'), status = $('a-available-status'), install = $('a-install-app-updates');
  const count = updates.filter(x => x.state === 'update').length;
  list.replaceChildren(...addonUpdateRows(updates));
  list.hidden = !updates.length;
  $('a-view-app-updates').hidden = !updates.length;
  install.hidden = !count;
  install.disabled = locked;
  if (count) install.textContent = t('Update add-ons ({0})', count);
  status.hidden = !!updates.length && !infoError;
  status.textContent = connectionSetup || restart ? t('Reading installed add-ons…')
    : infoError ? t('The radio is connected, but its add-on list could not be read.')
    : !have ? t('Connect the radio to check for add-on updates.')
    : !appVersion ? t('The app catalogue is unavailable.') : t('No newer versions of installed add-ons.');
}

function renderCatalogue(box, rows) {
  const filters = JSON.stringify([categoryFilter, search.trim(), show]);
  const previous = box.querySelector('.app-hardware');
  const hardwareOpen = previous?.dataset.filters === filters ? previous.open
    : !!(categoryFilter || search.trim() || show !== 'all');
  box.replaceChildren();

  for (const [section, title] of catalogueSections) {
    const entries = rows.filter(app => catalogueSection(app) === section).sort((a, b) => Number(!!b.pinned) - Number(!!a.pinned)
      || displayApp(a).title.localeCompare(displayApp(b).title, language));
    if (!entries.length) continue;

    const heading = el('h3', 'sub-h', t(title));
    const grid = el('div', 'app-grid');
    grid.append(...entries.map(card));
    if (section === HW) {
      const panel = el('details', 'app-hardware');
      panel.dataset.filters = filters;
      panel.open = hardwareOpen;
      const summary = el('summary');
      heading.append(` (${number.format(entries.length)})`);
      summary.append(heading);
      panel.append(summary, grid);
      box.append(panel);
    } else {
      box.append(heading, grid);
    }
  }
}

function render() {
  // Listen (remote.js) only with the AUDIO LINK app in the radio
  document.getElementById('b-listen').hidden = !have?.all.some(m => m.name === 'AUDIO LINK');
  const list = apps(), box = $('a-cards');
  box.classList.toggle('app-list-view', catalogueView === 'list');
  box.setAttribute('aria-busy', Boolean(connectionSetup || catalogueCheck));
  for (const view of ['cards', 'list'])
    $('a-view-' + view).setAttribute('aria-pressed', catalogueView === view);
  for (const id of [...picked.keys()]) if (!list.some(x => x.id === id && (picked.get(id) === 'remove' ? x.mod : x.state === 'available' || x.state === 'update' || x.other))) picked.delete(id);
  const target = systemTarget(), updates = list.filter(hasAddonUpdate), installable = list.filter(x => x.state === 'update');
  const free = list.filter(x => x.state === 'available');
  box.classList.toggle('no-radio', !have);
  const rows = list.filter(wanted);
  renderCatalogue(box, rows);
  if (!rows.length) box.append(el('p', 'small', !version && !have ? '' : show === 'up' ? t("Nothing to update.") : t("Nothing here.")));
  for (const [id, label, n] of [['all', t("All"), list.length], ['in', t("Installed"), list.filter(x => x.mod).length], ['up', t("Updates"), updates.length], ['out', t("Not installed"), list.filter(x => !x.mod && x.state !== 'builtin').length]]) {
    const b = $('f-' + id);
    b.textContent = have || id === 'all' ? `${label} (${n})` : label;
    b.setAttribute('aria-pressed', show === id);
    b.disabled = !have && id !== 'all';
  }
  // the radio
  $('a-off').hidden = !!have;
  $('a-off').textContent = t(connectionSetup ? 'Checking which add-ons the radio supports…'
    : infoError ? 'The radio is connected, but its add-on list could not be read.' : 'Connect the radio');
  $('a-sysnow').hidden = $('a-on').hidden = $('a-build').hidden = $('a-build-details').hidden = !have;
  if (have) {
    const room = appRoomOf(have.layout, !!have.shelf);
    const currentBuild = here()?.sha;
    const built = market?.versions.find(v => v.sha === currentBuild)?.apps ?? [];
    const mainKiB = mod => (built.find(a => a.id === mod.id && a.at === mod.at)?.room || roomOf(mod.size)) / 1024;
    const countsTowardMain = m => !have.shelf || !inSlot(m);
    let after = have.mods.filter(countsTowardMain).reduce((a, m) => a + mainKiB(m), 0);
    const taken = m => m.sectors || Math.ceil((m.size + 256) / 4096);
    let ext = have.ext.reduce((a, m) => a + taken(m), 0);
    for (const x of list) if (picked.has(x.id)) {
      const gone = picked.get(x.id) === 'remove';
      if (x.mod) x.mod.ext ? ext -= taken(x.mod) : after -= countsTowardMain(x.mod) ? mainKiB(x.mod) : 0;
      if (!gone) x.ours ? ext += taken(x.app) : after += (x.app.room || roomOf(x.app.size)) / 1024;
    }
    $('a-fill').style.width = Math.min(100, 100 * after / room) + '%';
    $('a-space').textContent = t("Main flash: {0} apps, {1} of {2} KB.", have.mods.length, after, room) + (have.shelf?.cache ? t(" The rest holds copies of installed apps, so they open at once.") : '');
    $('a-ext').hidden = !have.shelf;
    if (have.shelf) {
      $('a-xfill').style.width = Math.min(100, 100 * ext / have.shelf.of) + '%';
      $('a-xspace').textContent = t("External flash: {0} apps, {1} of {2} KB.", have.ext.length, ext * 4, have.shelf.of * 4);
    }
    const installedRelease = releaseRef(target.h?.sha);
    const installed = have.version ? radioVersionLabel(have.version, installedRelease) : installedRelease ? versionLabel(installedRelease) : have.build;
    $('a-sysnow').textContent = [installed, kindOf()?.toUpperCase(), have.batt >= 0 ? t("Battery {0}", percent.format(have.batt / 100)) : ''].filter(Boolean).join(' · ');
    $('a-build').textContent = have.stamp ? `${have.build} · ${have.stamp} UTC` : have.build;
  }
  const locked = actionsLocked();
  const status = $('a-catalogue-status');
  const message = connectionSetup ? (have ? 'Waiting for the radio data import…' : 'Checking which add-ons the radio supports…')
    : catalogueCheck ? 'Reading installed add-ons…'
    : infoError ? (have ? 'Could not refresh the add-ons. Showing the last successful read.' : 'The radio is connected, but its add-on list could not be read.')
    : !have ? 'Connect a radio to install or delete add-ons.'
    : !version ? 'The app catalogue is unavailable. Try refreshing the page.'
    : lastAddonRead ? 'Add-on list read at {0}.' : '';
  const statusText = message ? t(message, readTime.format(lastAddonRead)) : '';
  if (status.textContent !== statusText) status.textContent = statusText;
  status.hidden = !message;
  $('a-read-again').hidden = !link;
  $('a-read-again').disabled = !!(busy || restart || connectionSetup || catalogueCheck);
  $('a-all').disabled = locked;
  $('a-all').textContent = t('Select updates ({0})', installable.length);
  $('a-all').hidden = !have || !installable.length;
  $('a-every').hidden = !have || free.length < 2;
  $('a-every').disabled = locked;
  $('a-every').textContent = t("Install others ({0})", free.length);
  showNews(target);
  showAddonUpdates(locked);
  // what waits
  const n = picked.size, adds = [...picked.values()].filter(v => v === 'add').length;
  $('a-cart').hidden = !n || !have || locked;
  $('a-cart-text').textContent = [adds && t("{0} to install or update", adds), n - adds && t("{0} to delete", n - adds)].filter(Boolean).join(', ');
  $('a-apply').disabled = $('a-clear').disabled = locked;
  for (const id of ['a-sys', 'a-version', 'a-file', 'a-sysver', 'a-sys-archive', 'a-app-archive'])
    $(id).disabled = locked || (id === 'a-sys' && !have);
  systemLine();
}

function systemLine() {
  $('a-target-label').textContent = own ? t('Version from the catalogue') : t('Version to install');
  if (!have) { $('a-sysline').textContent = ''; return; }
  const h = here(), then = commit($('a-sysver').value);
  $('a-sysline').textContent = own ? t("Your own firmware.bin is chosen.") : !then ? '' : h?.sha === then.sha ? t("The radio has this version.")
    : h && h.time < then.time ? t("This version is newer than the radio's.") : h ? t("This version is older than the radio's.")
      : t("This site does not know that build.");
}

// --- doing things: one at a time, buttons off, the page's other polling stopped
async function run(hostId, fn, { full = true } = {}) {
  if (actionsLocked() || !link || !have) return;
  const session = link, radio = have;
  feedbackIn(hostId);
  document.dispatchEvent(new Event('radio-update-start'));
  busy = true; render();
  const operation = hostId === 'a-system-feedback' ? 'firmware' : 'add-ons';
  transfer.start(full, operation);
  $('alog').textContent = '';
  $('a-transfer-details').hidden = true;
  msg('');
  $('a-activity').dataset.operation = operation;
  stage(t('Preparing the update…'));
  let awake = null;                      // a phone's screen going off would stop the transfer
  try { awake = await navigator.wakeLock?.request('screen'); } catch { /* not allowed now */ }
  try { await fn(session, radio); } catch (e) {
    const message = t("Not done: ") + transferProblem(e);
    stage(t('Update stopped'), 'bad', message);
    msg(message, 'bad');
    log(message);
  }
  try { await awake?.release(); } catch { /* */ }
  if (!restart) transfer.end();
  busy = false; render();
  showAddonOffer();
}

async function menu(session, system, n, label, notes = []) {
  if (session !== link) throw new TransferMessage(t('the radio went away'));
  stage(t('Preparing the transfer…'));
  await askRadio(session, system, n, label, notes);
  if (session !== link) throw new TransferMessage(t('the radio went away'));
  stage(t('Waiting for confirmation on the radio…'), 'confirm', t('Press MENU on the radio to continue or EXIT to cancel.'));
  msg(t("Press MENU on the radio to go ahead."));
  const r = await waitMenu(session, () => link === session);
  if (session !== link) throw new TransferMessage(t('the radio went away'));
  if (r !== 'go') { await bye(session); throw new TransferMessage(r === 'no' ? t("Later was chosen on the radio. Nothing changed.") : t("Nobody pressed MENU on the radio. Nothing changed.")); }
  stage(t('Preparing the transfer…'));
  msg('');
}

function finalizeUpdate(session, { sum, mods = [], removed = [], cataloguePending = false }) {
  const reconnect = after;
  const system = sum !== undefined;
  return async finish => {
    const pending = { session, sum, mods, removed, cataloguePending };
    restart = pending;
    try { await finish(); } catch (e) {
      if (e.lines || (!session.closed && e.message !== 'no reply')) {
        restart = null;
        throw e;
      }
      log(t('The restart reply was lost. Checking the radio after reconnecting.'));
    }
    if (restart !== pending) return;
    stage(t('Waiting for the radio to restart…'));
    msg(t('Keep the radio on until it restarts.'));
    pending.timeout = setTimeout(() => {
      if (restart !== pending) return;
      restart = null;
      stage(t('Restart could not be confirmed'), 'bad', t('Reconnect the radio once its main screen is visible.'));
      msg(t('Reconnect the radio once its main screen is visible.'), 'warn');
      render();
    }, system ? 125000 : 45000);
    setTimeout(() => {
      if (restart === pending) Promise.resolve(reconnect(session, system)).catch(e => log(transferProblem(e)));
    }, 1500);
  };
}

export function cancelRestart() {
  if (!restart) return;
  clearTimeout(restart.timeout);
  restart = null;
  stage(t('Automatic reconnection cancelled'), 'warn');
  render();
}

function addonsMatch(radio, { mods, removed }) {
  const installed = target => radio.all.find(app => app.id === target.id && !!app.ext === !!target.ext);
  return mods.every(mod => {
    const app = installed(mod);
    return app && (mod.ext ? app.size === mod.size && app.ver === mod.ver : app.at === mod.at && app.crc === mod.crc);
  }) && [...removed, ...mods.flatMap(mod => mod.gone ?? [])].every(mod => !installed(mod));
}

// Both views use the same path for preparation, radio confirmation and verification after restart.
async function installAppChanges(session, radio, appVersion, add, gone = []) {
  const count = add.length + gone.length;
  if (!count) return;
  stage(t("Getting the apps…"));
  const mods = await getApps(add, gone, appVersion);
  let label = 'DELETE APPS';
  if (count === 1) label = add.length ? add[0].name : 'DELETE ' + gone[0].name;
  else if (mods.length) label = appVersion ? displayVersion(appVersion) : 'UPDATE APPS';
  const notes = mods.length ? newsOf({ system: false, ups: add }, radioLocale()) : gone.length > 1 ? gone.map(m => m.name) : [];
  await menu(session, false, count, label, notes);
  stage(mods.length ? t('Preparing the transfer…') : t('Removing apps…'));
  msg(mods.length ? t("Sending. Keep the radio on.") : t("Deleting."));
  await install(session, radio, null, { ...transferOptions, system: false, mods, removes: gone, progress: bar,
    finalize: finalizeUpdate(session, { mods, removed: gone }) });
}

const apply = () => run('a-app-feedback', (session, radio) => {
  const list = apps().filter(x => picked.has(x.id));
  const gone = list.filter(x => picked.get(x.id) === 'remove').map(x => x.mod);
  const add = list.filter(x => picked.get(x.id) === 'add');
  return installAppChanges(session, radio, version, add, gone);
});

function installAddonUpdates() {
  const appVersion = defaultApps();
  const add = newerInstalledAddons(appVersion).filter(x => x.state === 'update');
  if (add.length) return run('a-addon-update-feedback', (session, radio) =>
    installAppChanges(session, radio, appVersion, add));
}

// apps of people's own (make.js, sources.js): built for this radio already
const ownRun = async fn => {
  if (!link || !have) throw new TransferMessage(t("connect a radio first"));
  if (actionsLocked()) throw new TransferMessage(t("something else is being sent"));
  let failed = null;
  await run('a-app-feedback', async (session, radio) => { try { await fn(session, radio); } catch (e) { failed = e; throw e; } }, { full: false });
  if (failed) throw failed;
};
export const installOwn = (mods, say, progress) => ownRun(async (session, radio) => {
  const one = mods.length === 1, same = radio.all.some(x => x.id === mods[0].id);
  const tr = (key, ...args) => textIn(radioLocale(), key, ...args);
  await menu(session, false, mods.length, one ? mods[0].name : tr('{0} OWN APPS', mods.length),
    [...(one ? [tr(same ? 'YOUR OWN APP AGAIN' : 'YOUR OWN APP')] : mods.slice(0, 4).map(m => m.name)), tr('NOT CHECKED BY US')]);
  say(t("Sending. Keep the radio on."));
  await install(session, radio, null, { ...transferOptions, system: false, mods,
    progress: (done, total) => { bar(done, total); progress?.(done, total); },
    finalize: finalizeUpdate(session, { mods }) });
  say(t("{0}: sent. Look in MENU, APPS after the restart.", mods.map(m => m.name).join(', ')), 'good');
});
export const removeOwn = (mod, say) => ownRun(async (session, radio) => {
  await menu(session, false, 1, 'DELETE ' + mod.name, []);
  const removed = [mod];
  await install(session, radio, null, { ...transferOptions, system: false, mods: [], removes: removed,
    finalize: finalizeUpdate(session, { removed }) });
  say(t("{0} is out. The radio is restarting.", mod.name), 'good');
});

async function buildSystem(sha) {
  if (own) return own;
  stage(t('Loading firmware sources…'));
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
  const time = formatBuildStamp(r.stamp, language);
  if (time) log(t('This file was built on {0}', time));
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

const updateSystem = sha => run('a-system-feedback', async (session, radio) => {
  const image = await buildSystem(sha), c = compare(radio, image), target = systemTarget(sha);
  if (!c.system) { stage(t("The radio has exactly this already."), 'good'); return; }
  if (link !== session) throw new TransferMessage(t('the radio went away'));
  const old = await runningSystem();
  const next = index && releaseRef(commitOf(index, c.head.build)?.sha);
  const release = own ? null : market?.versions.find(v => v.sha === target.then?.sha);
  const catalogue = repeaterCatalogueUpdate(ours, release, radio);
  const mods = [];
  let cataloguePending = false;
  if (catalogue) {
    try {
      mods.push(await fetchOurs(BASE, release, catalogue, radio));
    } catch (e) {
      cataloguePending = true;
      log(transferProblem(e));
    }
  }
  const notes = own ? [] : newsOf({ ...target, ups: [] }, radioLocale());
  if (mods.length) notes.unshift(textIn(radioLocale(), 'UPDATE REPEATER CATALOG'));
  await menu(session, true, mods.length, next ? versionLabel(next) : c.head.build.slice(0, 20), notes);
  msg(t('Keep the radio on until it restarts.'));
  await install(session, radio, c, { ...transferOptions, system: true, mods, old, progress: bar,
    finalize: finalizeUpdate(session, { sum: sectorSum(c.sys), mods, cataloguePending }) });
});

const CABLE = t("Needs one full cable update: PTT-A and = at power-on, then Build and flash.");

function renderVersionOptions(id, toggleId, releases, selected) {
  const sel = $(id), toggle = $(toggleId), expanded = toggle.getAttribute('aria-expanded') === 'true';
  const rows = expanded ? releases : recentVersionOptions(releases, selected);
  sel.replaceChildren(...rows.map(([value, name]) => new Option(name, value)));
  sel.value = selected || '';
  toggle.hidden = releases.length <= 5;
  toggle.textContent = t(expanded ? 'Show the latest 5 versions' : 'Show all versions');
}
function renderAppVersions(selected) {
  const releases = (index?.releases || []).filter(r => isSq3aRelease(r) && market?.versions.some(v => v.sha === r.sha));
  renderVersionOptions('a-version', 'a-app-archive', releases.map(r => releaseOption(r, language)), selected);
  $('a-verrow').hidden = releases.length < 2;
}
function renderSystemVersions(selected) {
  const releases = (index?.releases || []).filter(isSq3aRelease);
  renderVersionOptions('a-sysver', 'a-sys-archive', releases.map(r => releaseOption(r, language)), selected);
}

for (const [id, toggleId, refresh] of [['a-version', 'a-app-archive', renderAppVersions], ['a-sysver', 'a-sys-archive', renderSystemVersions]]) {
  $(toggleId).addEventListener('click', e => {
    const toggle = e.currentTarget;
    toggle.setAttribute('aria-expanded', toggle.getAttribute('aria-expanded') !== 'true');
    refresh($(id).value);
  });
}

// --- start, link up, link down
const defaultSystem = catalogue => catalogue && latestSq3a(catalogue)?.sha;
const defaultApps = () => {
  const versions = market?.versions || [];
  const releases = (index?.releases || []).filter(isSq3aRelease)
    .map(r => versions.find(v => v.sha === r.sha)).filter(Boolean);
  return releases.find(v => marketFits(v, have)) || releases[0] || null;
};

function showCatalogue(appSha, systemSha) {
  const chosen = isSq3aRelease(releaseRef(appSha) || {}) ? market?.versions.find(v => v.sha === appSha) : null;
  selectedApps = chosen?.sha || '';
  version = chosen || defaultApps();
  renderAppVersions(version?.sha);
  renderSystemVersions(isSq3aRelease(releaseRef(systemSha) || {}) ? systemSha : defaultSystem(index));
  render();
}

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
  showCatalogue(selectedApps);
})();

let checkingReleases = false;
const catalogueInUse = () => busy || !!restart || connectionSetup || own || picked.size;
async function refreshReleases() {
  await ready;
  if (checkingReleases || catalogueInUse()) return;
  checkingReleases = true;
  try {
    const next = await loadIndex(BASE);
    const target = defaultSystem(next);
    if (index && next.head === index.head && target === defaultSystem(index)
        && latestSq3a(next)?.tag === latestSq3a(index)?.tag
        && market?.versions.some(v => v.sha === target)) return;

    const nextMarket = await loadMarket(BASE);
    nextMarket.versions = nextMarket.versions.filter(v => v.layout >= GOOD_LAYOUT);
    // Keep the current catalogue if the two published indexes are out of step or a transfer began while checking.
    if (catalogueInUse() || !nextMarket.versions.some(v => v.sha === target)) return;
    const appSha = selectedApps;
    const selected = $('a-sysver').value;
    const systemSha = selected !== defaultSystem(index) ? selected : null;
    index = next;
    market = nextMarket;
    showCatalogue(appSha, systemSha);
  } catch { /* Leave the last successful list visible while offline. */ }
  finally { checkingReleases = false; }
}

window.addEventListener('hashchange', () => {
  if (location.hash === '#updates' || location.hash === '#apps') refreshReleases();
});
window.addEventListener('pageshow', event => { if (event.persisted) refreshReleases(); });
document.addEventListener('visibilitychange', () => { if (!document.hidden) refreshReleases(); });
window.addEventListener('online', refreshReleases);

// Offer known upgrades. The update flow asks for confirmation on the radio before writing.
const notice = $('fw-notice'), addonOffer = $('a-after-system');
function showAddonOffer() {
  if (!addonOfferSession || addonOfferSession !== link || actionsLocked() || !have) return false;
  addonOfferSession = null;
  const updates = newerInstalledAddons(defaultApps()).filter(x => x.state === 'update');
  if (!updates.length) return false;
  $('a-after-system-list').replaceChildren(...addonUpdateRows(updates));
  $('a-after-system-install').textContent = t('Update add-ons ({0})', updates.length);
  addonOffer.showModal();
  return true;
}
$('a-install-app-updates').addEventListener('click', installAddonUpdates);
$('a-after-system-install').addEventListener('click', () => {
  addonOffer.close();
  installAddonUpdates();
});

function showUpgrade() {
  if (androidProgrammer && location.hash === '#updates') return false;
  const update = firmwareUpgrade(index, have);
  if (!update || busy || own) return false;
  const { from, to } = update;
  const compatible = market?.versions.some(v => v.sha === to.sha && split2(v) && v.layout === have.layout);
  $('fw-current').textContent = t('Your firmware version: {0}', versionLabel(from));
  $('fw-latest').textContent = t('Newer release: {0}', versionLabel(to));
  $('fw-action').textContent = compatible ? t('Press MENU on the radio when asked to confirm the update.')
    : t('Use the cable installer for this update.');
  const changes = $('fw-changes-toggle'), notes = $('fw-notice-notes');
  notes.replaceChildren();
  notes.hidden = true;
  changes.textContent = t('View changes');
  changes.setAttribute('aria-expanded', 'false');
  changes.onclick = () => {
    notes.hidden = !notes.hidden;
    changes.textContent = t(notes.hidden ? 'View changes' : 'Hide changes');
    changes.setAttribute('aria-expanded', !notes.hidden);
    if (!notes.hidden) void showReleaseNotes(notes, to);
  };
  const button = $('fw-review');
  button.textContent = t(compatible ? 'Install update' : 'Open cable installer');
  button.onclick = () => {
    if (compatible && (!link || actionsLocked() || own)) return;
    notice.close();
    if (!compatible) {
      const installer = 'flash.html?lang=' + language;
      if (androidProgrammer) location.assign(new URL(installer, 'https://uv5r.sq3a.pl/'));
      else window.open(installer, '_blank', 'noopener');
      return;
    }
    renderSystemVersions(to.sha);
    location.hash = 'updates';
    updateSystem(to.sha);
  };
  notice.showModal();
  return true;
}
$('fw-later').addEventListener('click', () => notice.close());

async function installedOn(session) {
  const info = await radioInfo(session);
  if (!(info.layout >= GOOD_LAYOUT)) throw new TransferMessage(t("This build writes apps to the wrong place. Flash the newest build by cable once."));
  return info;
}

function useInventory(info) {
  have = info;
  infoError = false;
  lastAddonRead = Date.now();
  if (!selectedApps) {
    version = defaultApps();
    renderAppVersions(version?.sha);
  }
}

export async function refreshVisibleAddons() {
  if (!catalogueVisible || !link || link.lent || document.body.classList.contains('cps-link') ||
      busy || restart || connectionSetup || catalogueCheck) return;
  const session = link;
  catalogueCheck = session;
  render();
  try {
    const info = await installedOn(session);
    if (link !== session || catalogueCheck !== session) return;
    if (infoError) msg('');
    useInventory(info);
  } catch (e) {
    if (link !== session || catalogueCheck !== session) return;
    infoError = true;
    feedbackIn('a-app-feedback');
    msg(transferProblem(e, 'The radio is connected, but its add-on list could not be read.'), 'bad');
  } finally {
    if (catalogueCheck === session) {
      catalogueCheck = null;
      render();
      document.dispatchEvent(new Event('radio-addons'));
    }
  }
}

export function addonsShown(on) {
  if (catalogueVisible === on) return;
  catalogueVisible = on;
  if (on) void refreshVisibleAddons();
}

export async function connected(l, restarted, importData = null) {
  if (link === l && (have || connectionSetup)) return;
  notice.close();
  addonOffer.close();
  let systemConfirmed = false;
  link = l; after = restarted; have = null; picked.clear();
  catalogueCheck = null;
  lastAddonRead = 0;
  connectionSetup = true;
  if (infoError) msg('');
  infoError = false;
  render();
  try {
    const info = await installedOn(l);
    if (link !== l) return;
    useInventory(info);
  } catch (e) {
    if (link !== l) return;
    infoError = true;
    feedbackIn(location.hash === '#updates' ? 'a-system-feedback' : 'a-app-feedback');
    msg(transferProblem(e, 'The radio is connected, but its add-on list could not be read.'), 'bad');
  }
  if (have && restart) {
    const pending = restart;
    clearTimeout(pending.timeout);
    restart = null;
    msg('');
    if (pending.sum === undefined) {
      if (addonsMatch(have, pending)) stage(t('Add-on changes confirmed'), 'good');
      else stage(t('The radio reconnected, but the add-on changes could not be confirmed'), 'bad');
    } else if (have.sum !== pending.sum) stage(t('The radio is running a different firmware build'), 'bad');
    else {
      systemConfirmed = true;
      if (pending.cataloguePending || !addonsMatch(have, pending)) {
        stage(t('Firmware update confirmed'), 'good');
        msg(t('The repeater catalogue update is still available.'), 'warn');
      } else stage(t(pending.mods.length ? 'Firmware and repeater catalogue updated' : 'Firmware update confirmed'), 'good');
    }
  }
  render();
  try { await importData?.(); }
  finally {
    if (link === l) {
      connectionSetup = false;
      render();
    }
  }
  await ready;
  if (link !== l || !have) return;
  if (systemConfirmed) {
    addonOfferSession = l;
    if (showAddonOffer() || addonOfferSession) return;
  }
  if (!showUpgrade() && market?.versions.some(v => v.layout > have.layout)) {
    feedbackIn('a-system-feedback');
    msg(CABLE, 'warn');
  }
}

export function disconnected() {
  notice.close();
  addonOffer.close();
  addonOfferSession = null;
  link = have = null;
  catalogueCheck = null;
  lastAddonRead = 0;
  connectionSetup = infoError = false;
  picked.clear();
  if (!restart && !busy) hideStage();
  msg('');
  render();
}

for (const id of ['all', 'in', 'up', 'out']) $('f-' + id).addEventListener('click', () => { show = id; render(); });
for (const view of ['cards', 'list']) $('a-view-' + view).addEventListener('click', () => {
  catalogueView = view;
  try { localStorage.setItem('sq3a-addon-view', view); } catch { /* private window */ }
  render();
});
$('a-search').value = search;
$('a-search').addEventListener('input', e => { search = e.target.value; render(); });
const sectionOptions = el('optgroup'), typeOptions = el('optgroup');
sectionOptions.label = t('Catalogue sections');
typeOptions.label = t('Add-on types');
sectionOptions.append(...Array.from(catalogueSections, ([id, title]) => new Option(t(title), id)));
typeOptions.append(...CATS.filter(cat => !catalogueSections.has(cat)).map(cat => new Option(category(cat), cat)));
$('a-category').append(new Option(t("All categories"), ''), sectionOptions, typeOptions);
$('a-category').addEventListener('change', e => { categoryFilter = e.target.value; render(); });
$('a-apply').addEventListener('click', apply);
$('a-clear').addEventListener('click', () => { picked.clear(); render(); });
$('a-view-app-updates').addEventListener('click', () => {
  show = 'up';
  search = $('a-search').value = '';
  categoryFilter = $('a-category').value = '';
  render();
});
$('a-all').addEventListener('click', () => {
  for (const x of apps()) if (x.state === 'update') picked.set(x.id, 'add');
  render();
});
$('a-every').addEventListener('click', () => { for (const x of apps()) if (x.state === 'available') picked.set(x.id, 'add'); render(); });
$('a-version').addEventListener('change', e => {
  selectedApps = e.target.value;
  version = market.versions.find(v => v.sha === selectedApps);
  picked.clear();
  render();
});
$('a-read-again').addEventListener('click', refreshVisibleAddons);
$('a-sysver').addEventListener('change', () => { own = null; $('a-file').value = ''; render(); });
$('a-sys').addEventListener('click', () => updateSystem($('a-sysver').value));
$('a-file').addEventListener('change', async e => {
  const f = e.target.files[0];
  own = null;
  if (!f) { render(); return; }
  const img = new Uint8Array(await f.arrayBuffer()), sys = systemOf(img);
  if (have && sys && sectorSum(sys) === have.sum) {      // the image the radio runs: a base, not an install
    await remember(img, {}, null);
    feedbackIn('a-system-feedback');
    say(t("base: the firmware.bin the user chose is the system the radio runs"), hx(have.sum));
    msg(t("That is the firmware.bin the radio runs: the update sends only what changed."), 'good');
    render();
    return;
  }
  own = img;
  render();
});
