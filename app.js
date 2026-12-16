// The page: pick the radio and files, the switches, build, check, flash. See docs/WEB-FLASHER.md.
import { KINDS, sha256, prepareImage, needsRescueWarning, RESCUE_WARNING, ufwcheck, applyPatch, checkImage } from './lib/ufw.js';
import { PROG_BAUD, PIC_BYTES, writePicture, readPicture, pictureFrom, drawRgb565, BLANK_PICTURE } from './lib/radio.js';
import { buildFirmware } from './lib/build.js?v=1.43';
import { fetchStock, fetchPatch, SOURCES } from './lib/fetchstock.js';
import { loadIndex, loadVersion, latestSq3a, buildName, versionLabel, isSq3aRelease, recentVersionOptions, releaseOption, formatBuildStamp } from './lib/versions.js';
import { cfgCode } from './lib/cfg.js';
import { remember } from './lib/buildcache.js';
import { roomOfVersion, appBySwitch, modulesOfVersion } from './lib/appinfo.js';
import { flashRadio, WebSerialLink, APP_BAUD } from './lib/flasher.js';

import { cableProgress, flashResult, initFlashLocale, label, language, number, tr } from './lib/flash-locale.js?v=serial-diagnosis';
import { preparationProgress, TransferMessage, transferProblem } from './lib/transfer-locale.js';
import { transferScreen } from './lib/transfer-screen.js?v=0217';

initFlashLocale();
const $ = id => document.getElementById(id);
const BASE = new URL('.', import.meta.url).href;
const state = { pictureBusy: false, variant: null, stock: null, patch: null, bin: null, img: null, checks: null, building: false,
  flashing: false, trace: [], source: 'build', own: null, ownName: '', appCheck: null, imageError: '' };
let meta, index, version = null, feats = [];   // feats: this version's switches (features.mk)
const transfer = transferScreen(language);

function msg(el, text, kind = '') { el.textContent = text; el.className = 'msg ' + kind; }
function logTo(el) { return s => { el.textContent += s + '\n'; el.scrollTop = el.scrollHeight; }; }
function download(bytes, name, type = 'application/octet-stream') {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([bytes], { type }));
  a.download = name; a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}

// --- 1. radio and files
// Browsers put back ticks from the last visit without telling the page. The radio kind and the risk ticks must be
// chosen on each visit (never NRF by accident, AGENTS rule 4), so clear them all.
for (const e of document.querySelectorAll('input[name=variant], input[name=hw], #ack, #ack-nrfb, #confirm')) e.checked = false;
// The flasher can't read a radio's hardware version, so the person says it before Flash turns on. A radio that is not
// V1.7 may be flashed, after being told there is no way back and that the PTT buttons may be swapped (issue 62).
const hwOk = () => !!document.querySelector('input[name=hw]:checked');
document.querySelectorAll('input[name=hw]').forEach(r => r.addEventListener('change', async () => {
  // a version from before the switch cannot swap the buttons: take the newest one, as for NRFB below
  const newest = index && latestSq3a(index)?.sha;
  if (r.value === 'other' && version && !feats.some(f => f.name === SWAP) && newest && newest !== version.sha) {
    movedFrom = versionLabel(index.releases.find(x => x.sha === version.sha) || version);
    await pickVersion(newest);
  }
  applyHw();
  refresh();
}));
const SWAP = 'ENABLE_SWAP_PTT';
let movedFrom = '';   // the version left for one that has the switch
// V1.0 turns the PTT swap on and V1.7 turns it off. A radio already on ours keeps the person's own setting.
function applyHw() {
  const hw = document.querySelector('input[name=hw]:checked')?.value, box = $('ft-' + SWAP);
  if (box && (hw === '17' || hw === 'other') && box.checked !== (hw === 'other')) {
    box.checked = hw === 'other';
    saveFeatures(); state.bin = null; state.img = null; state.checks = null; showChecks(); featureHints();
  }
  const warning = tr('hwOther', 'You can still flash this radio at your own risk if you select its kind above, NRF or NRFB. There is no stock file to revert to. Hardware V1.0 uses reversed PTT-A and PTT-B.');
  const detail = box
    ? tr('hwSwapOn', 'The new build swaps PTT-A and PTT-B. The button for entering update mode depends on the firmware already on the radio.')
    : tr('hwSwapMissing', 'This version cannot swap the PTT buttons. Pick a newer one.');
  const moved = movedFrom ? ' ' + tr('hwMoved', 'The newest version is picked because {0} cannot swap them.', movedFrom) : '';
  msg($('hw-msg'), hw !== 'other' ? '' : warning + ' ' + detail + moved, 'warn');
}
document.querySelectorAll('input[name=variant]').forEach(r => r.addEventListener('change', () => {
  // nothing of one kind may be left over for the other: files, build and ticks all start again
  if (state.variant !== r.value) {
    Object.assign(state, { variant: r.value, stock: null, patch: null, bin: null, img: null, checks: null, own: null, ownName: '', appCheck: null });
    for (const id of ['f-stock', 'f-patch', 'f-own']) $(id).value = '';
    for (const id of ['m-stock', 'm-patch', 'm-own', 'src-msg']) msg($(id), '');
    $('ack').checked = $('confirm').checked = $('ack-nrfb').checked = false;
  }
  const k = kind();
  msg($('variant-msg'), { nrf: tr('nrfa', 'NRF (V0.27): the kind our firmware runs on.'),
    nrfb: tr('nrfb', 'NRFB (V0.04): our firmware has been run on this kind by a few people. Only for a radio that shipped with V0.04: a V0.05 radio would not start.'),
    nrfb05: tr('nrfb05', 'NRFB (V0.05). Operation verified on one V1.7 radio with factory firmware V0.05.') }[r.value],
    r.value === 'nrf' ? 'good' : 'warn');
  $('files').hidden = false;
  $('nrfb-risk').hidden = k.label === 'NRF';
  $('stock-text').textContent = tr('stockUpdate', "Baofeng's {0} update file", k.stockName) + (SOURCES[r.value].stock ? tr('stockMirror', ' (an unofficial copy on MEGA).') : tr('stockOwn', ' (your own copy: load it below).'));
  $('n-stock').textContent = k.stockFile;
  $('n-patch').textContent = SOURCES[r.value].patch;
  $('stock-sub').textContent = tr('backStock', "back to Baofeng's {0}", k.stockName);
  fetchBoth();
  if (version && !buildsKind(version)) {       // and back again for the other kind
    state.before = version.sha;
    msg($('variant-msg'), $('variant-msg').textContent + ' ' + tr('variantMoved', 'The previous version does not build for this radio. The newest one is selected below.'), 'warn');
    const newest = latestSq3a(index)?.sha;
    if (newest && newest !== version.sha) pickVersion(newest);
  } else if (state.before && r.value === 'nrf') { pickVersion(state.before); state.before = null; }
  showChecks(); refresh();
}));
const kind = () => KINDS[state.variant];
const buildsKind = v => kind()?.goal !== 'nrfb' || /^nrfb:/m.test(v.files.Makefile);   // the Makefile's nrfb target

// both outside files, fetched by this browser from where the README links them, then checked like loaded ones
async function fetchBoth() {
  const v = state.variant, still = () => state.variant === v;   // the other kind may be picked meanwhile
  $('b-fetch').disabled = true;
  const jobs = [];
  if (!state.stock && !SOURCES[v].stock) msg($('m-stock'), tr('loadStock', 'Load your own {0} below.', KINDS[v].stockFile), 'warn');
  else if (!state.stock) jobs.push((async () => {
    msg($('m-stock'), tr('downloadMega', 'Downloading from MEGA...'));
    try {
      const b = await fetchStock(v, (g, t) => still() && msg($('m-stock'), tr('downloadMegaPct', 'Downloading from MEGA… {0} %', Math.floor(100 * g / (t || g)))));
      if (still()) await setStock(b);
    } catch (e) { if (still()) fetchFailed($('m-stock'), e); }
  })());
  if (!state.patch) jobs.push((async () => {
    msg($('m-patch'), tr('download', 'Downloading...'));
    try { const p = await fetchPatch(v, BASE); if (still()) setPatch(p); } catch (e) { if (still()) fetchFailed($('m-patch'), e); }
  })());
  await Promise.all(jobs);
  $('b-fetch').disabled = false;
  await combine(); refresh();
}
function fetchFailed(el, error) {
  const detail = transferProblem(error, 'Could not download the file. Check your connection and try again.');
  msg(el, tr('fetchError', '{0} Load the file by hand below.', detail), 'bad');
}
$('b-fetch').addEventListener('click', () => { state.stock = null; state.patch = null; state.img = null; fetchBoth(); });

$('f-stock').addEventListener('change', async e => {
  state.stock = null; state.img = null;
  const f = e.target.files[0]; if (!f) return refresh();
  await setStock(new Uint8Array(await f.arrayBuffer()));
  await combine(); refresh();
});
async function setStock(b) {
  const s = await sha256(b);
  const k = kind(), o = Object.values(KINDS).find(x => x !== k && x.stockSha === s);
  if (s === k.stockSha) { state.stock = b; msg($('m-stock'), tr('stockOk', 'ok: {0} (SHA-256 matches)', k.stockFile), 'good'); }
  else if (o) msg($('m-stock'), tr('stockWrongRadio', 'This file is for {0} {1}. You picked {2} {3}.', o.label, o.stockName, k.label, k.stockName), 'bad');
  else msg($('m-stock'), tr('wrongStock', 'Not {0} (SHA-256 {1}…). Use the unchanged stock file.', k.stockFile, s.slice(0, 16)), 'bad');
}

$('f-patch').addEventListener('change', async e => {
  state.patch = null; state.img = null;
  const f = e.target.files[0]; if (!f) return refresh();
  try { setPatch(JSON.parse(await f.text())); } catch (err) { msg($('m-patch'), transferProblem(err, 'Could not read the file. Check its format and try again.'), 'bad'); }
  await combine(); refresh();
});
function setPatch(p) {
  try {
    if (p.name !== 'baofeng-uv5rmini-firmware' || p.format !== 1) throw new TransferMessage(tr('invalidPatch', 'not a baofeng-uv5rmini-firmware patch'));
    const k = kind();
    if (p.base !== k.base) throw new TransferMessage(tr('patchWrongRadio', 'this patch is for {0}, not {1}', p.base, k.base));
    if (p.stock?.['.ufw']?.sha256 !== k.stockSha) throw new TransferMessage(tr('patchWrongStock', 'this patch is not made from {0}', k.stockFile));
    state.patch = p;
    msg($("m-patch"), tr("patchOk", "ok: {0} (adds the loader to {1})", p.build?.name || p.version || "patch", k.base), "good");
  } catch (err) {
    msg($('m-patch'), transferProblem(err, 'Could not read the file. Check its format and try again.'), 'bad');
  }
}

// --- 2. version and features
function renderVersions(selected) {
  const sel = $('ver');
  const toggle = $('ver-archive'), expanded = toggle.getAttribute('aria-expanded') === 'true';
  const releases = index.releases.filter(isSq3aRelease).map(r => releaseOption(r, language));
  const rows = expanded ? releases : recentVersionOptions(releases, selected);
  const placeholder = new Option(tr('chooseRelease', 'Select a release'), '');
  placeholder.disabled = true;
  sel.replaceChildren(placeholder, ...rows.map(([value, name]) => new Option(name, value)));
  sel.value = rows.some(([value]) => value === selected) ? selected : '';
  toggle.hidden = releases.length <= 5;
  toggle.textContent = expanded ? tr('showRecentVersions', 'Show the latest 5 versions') : tr('showAllVersions', 'Show all versions');
}
async function pickVersion(ref) {
  msg($('ver-msg'), tr('loadingRef', 'Loading {0}…', ref.slice(0, 40)));
  $('st-ver').textContent = tr('loading', 'loading'); $('st-ver').className = 'v';
  try {
    const v = await loadVersion(BASE, index, ref, s => msg($('ver-msg'), preparationProgress(s)));
    version = v; feats = v.features;
    const keyDefaults = v.files['src/app/app.c'] || '';
    $('startup-keys').hidden = !/\[K_VM\]\s*=\s*KA_SIGNAL\b/.test(keyDefaults);
    $('same-layout-notice').hidden = !/^#define MAP_LAYOUT[ \t]+4u?\b/m.test(v.files['src/module/map.h'] || '');
    const rel = index.releases.find(r => r.sha === v.sha && isSq3aRelease(r));
    if (rel) {
      try { localStorage.setItem('uv5r-version', latestSq3a(index).sha + ' ' + v.sha); } catch { /* private window */ }
    }
    renderVersions(v.sha);
    msg($('ver-msg'), rel ? '' : `${tr('linkedBuild', 'Build from a direct link')} · ${versionLabel(v)}`);
  } catch (e) {
    msg($('ver-msg'), transferProblem(e, 'The firmware version could not be loaded. Check the version and your connection.'), 'bad');
    if (version) renderVersions(version.sha);
  }
  state.bin = null; state.img = null; state.checks = null;
  renderFeatures(); applyHw(); showChecks(); refresh();
}
$('ver').addEventListener('change', e => pickVersion(e.target.value));
$('ver-archive').addEventListener('click', e => {
  const toggle = e.currentTarget;
  toggle.setAttribute('aria-expanded', toggle.getAttribute('aria-expanded') !== 'true');
  renderVersions(version?.sha);
});

const DEPS = {     // shown as hints; the Makefile's own overrides apply in the build (make.js)
  ENABLE_SCREEN_TEST: [['ENABLE_CHIRP', 1]],
  ENABLE_BT_LE: [['ENABLE_APP_FM', 1]],
  ENABLE_APP_BTCHIRP: [['ENABLE_CHIRP', 1], ['ENABLE_BT_LE', 1]],
  ENABLE_APP_STD_BTINFO: [['ENABLE_BT_LE', 1], ['ENABLE_APP_FM', 1]],
  ENABLE_APP_STD_BTCPS: [['ENABLE_CHIRP', 1], ['ENABLE_BT_LE', 1], ['ENABLE_APP_FM', 1]],
  ENABLE_BT_PAIRED_ONLY: [['ENABLE_BT_LE', 1]],
  REGION: [['ENABLE_REGIONS', 1]],
};
// Off on this page unless ticked, and marked experimental (not yet working reliably on a radio), whatever
// features.mk says; the build then passes them as =0, as the shown make command does.
const EXPERIMENTAL = new Set(['ENABLE_APP_BTSCAN', 'ENABLE_APP_BTINFO',
  'ENABLE_APP_BTBEACON', 'ENABLE_APP_FINDHUB', 'ENABLE_APP_BTSERIAL', 'ENABLE_APP_BTCHIRP', 'ENABLE_APP_SUBGHZ', 'ENABLE_APP_APRS',
  'ENABLE_APP_TEXT']);
const pageDefault = f => (EXPERIMENTAL.has(f.name) ? 0 : f.default);
const STARTUP_LANGUAGE = 'DEFAULT_LANGUAGE', STARTUP_SCREEN = 'DEFAULT_BOOT_SCREEN';
const STARTUP_LAYOUT = ['DEFAULT_WATCH_MODE', 'DEFAULT_S_METER', 'DEFAULT_VFO_ICONS'];
const startupSettings = $('startup-options');
const startupLayout = $('startup-layout');
const startupPickers = Array.from(startupSettings.querySelectorAll('input[name=startup-screen]'));

function updateStartupPreviews() {
  const locale = $('ft-' + STARTUP_LANGUAGE).value === '1' ? 'pl' : 'en';
  for (const img of startupSettings.querySelectorAll('[data-startup-preview]'))
    img.src = 'img/startup-' + img.dataset.startupPreview + '-' + locale + '.png';
  if (startupLayout.hidden) return;
  const [watch, meter, icons] = STARTUP_LAYOUT.map(name => $('ft-' + name));
  // Both atlases use the radio renderer and the same order as the firmware enums.
  const mode = +watch.value || 2;
  // Older firmware draws the Classic strip in Single VFO even with the Off setting.
  const legacySingleOff = mode === 1 && icons.value === '2' &&
    version?.files['src/ui/screen_main.c']?.includes('!v->single && v->channel_tags == SQ3A_TAGS_OFF');
  const row = +meter.value * 3 + (legacySingleOff ? 0 : +icons.value);
  const preview = $('startup-vfo-preview');
  preview.style.backgroundImage = `url("img/installer-layouts-${locale}.png")`;
  preview.style.backgroundPosition = `${(mode - 1) * 100 / 3}% ${row * 100 / 11}%`;
  $('startup-icon-note').hidden = !legacySingleOff;
  $('startup-preview-caption').textContent = (+watch.value ? watch.selectedOptions[0].textContent :
    tr('startupExample', 'Example with two VFOs')) + ' · ' + (meter.value === '0' ?
    tr('startupNoMeter', 'S-meter off') : meter.selectedOptions[0].textContent);
}

function renderStartupSettings(saved, byName) {
  startupSettings.hidden = !byName[STARTUP_LANGUAGE] || !byName[STARTUP_SCREEN];
  if (startupSettings.hidden) return;
  $('ft-' + STARTUP_LANGUAGE).value = String(saved[STARTUP_LANGUAGE] ?? (language === 'pl' ? 1 : 0));
  const mode = String(saved[STARTUP_SCREEN] ?? byName[STARTUP_SCREEN].default);
  (startupPickers.find(input => input.value === mode) ?? startupPickers[0]).checked = true;
  const supportsLayout = STARTUP_LAYOUT.every(name => byName[name]?.values);
  if (startupLayout.hidden === supportsLayout || !supportsLayout)
    $('startup-welcome').open = !supportsLayout;
  startupLayout.hidden = !supportsLayout;
  for (const name of STARTUP_LAYOUT) {
    if (byName[name]) {
      const control = $('ft-' + name);
      const value = saved[name];
      control.value = String(Object.hasOwn(byName[name].values, value) ? value : byName[name].default);
    }
  }
  updateStartupPreviews();
}

startupSettings.addEventListener('change', () => {
  saveFeatures();
  Object.assign(state, { bin: null, img: null, checks: null, appCheck: null });
  updateStartupPreviews();
  showChecks();
  refresh();
});
const STORE = 'uv5r-features-3';   // new key: defaults changed (Bluetooth and paired-only are on), so older saved settings are not reused
// Plain names and groups for the switches; anything new in features.mk lands in "Other" with its own name.
const NAMES = {
  ENABLE_TX: 'Transmit', ENABLE_REGIONS: 'Region transmit modes', REGION: 'Region', ENABLE_TX_UNLOCK: 'UNLOCKED transmit mode',
  ENABLE_CHIRP: 'CHIRP over the cable', ENABLE_SAVE: 'Save channels and settings', ENABLE_SCREEN_TEST: 'Cable set-up test at start-up',
  ENABLE_APP_SPECTRUM: 'Spectrum', ENABLE_APP_METER: 'Signal meter', ENABLE_APP_CHANNELS: 'Channel book',
  ENABLE_APP_SYSINFO: 'System info', ENABLE_APP_APRS: 'APRS', ENABLE_APP_SUBGHZ: 'Sub-GHz receive (315/433 MHz)',
  ENABLE_APP_FM: 'FM broadcast radio', ENABLE_APP_SNAKE: 'Snake', ENABLE_APP_FMTX: 'FM broadcast transmit',
  ENABLE_REMOTE: 'Remote control and updates', ENABLE_RX_PRIORITY: 'Calls come before apps', ENABLE_CW_DECODE: 'Morse on the main screen',
  ENABLE_FAST_SCAN: 'Fast scanning',
  ENABLE_BT_LE: 'Bluetooth LE', ENABLE_BT_PAIRED_ONLY: 'Paired devices only', ENABLE_APP_BTSCAN: 'BLE scan',
  ENABLE_APP_BTINFO: 'BT info', ENABLE_APP_BTBEACON: 'BT beacon', ENABLE_APP_FINDHUB: 'Find Hub tracker', ENABLE_APP_TEXT: 'Text messages', ENABLE_APP_BTSERIAL: 'BT serial terminal',
  ENABLE_APP_BTCHIRP: 'CHIRP over Bluetooth',
  ENABLE_SWAP_PTT: 'Swap PTT-A and PTT-B', ENABLE_LCD_SPI: 'Fast screen and flash (SPI1 hardware)', ENABLE_KEYTEST: 'Key test', ENABLE_DEBUGGING: 'Debug output',
};
const GROUPS = [
  ['Transmit', ['ENABLE_TX', 'ENABLE_REGIONS', 'REGION', 'ENABLE_TX_UNLOCK']],
  ['Programming and memory', ['ENABLE_CHIRP', 'ENABLE_SAVE', 'ENABLE_SCREEN_TEST']],
  ['Receive', ['ENABLE_RX_PRIORITY', 'ENABLE_FAST_SCAN', 'ENABLE_CW_DECODE']],
  ['Remote and Bluetooth', ['ENABLE_REMOTE', 'ENABLE_BT_LE', 'ENABLE_BT_PAIRED_ONLY']],
  ['Hardware and debugging', ['ENABLE_SWAP_PTT', 'ENABLE_LCD_SPI', 'ENABLE_KEYTEST', 'ENABLE_DEBUGGING']],
];
// one line of help: drop a leading "Name: " and the source file references, keep the first sentence
function firstSentence(t) {
  t = t.replace(/^[A-Za-z][\w -]{0,24}: /, '').replace(/\s*\((src|tools)\/[^)]*\)/g, '');
  const m = t.match(/^.*?\.(\s|$)/);
  const one = (m ? m[0] : t).trim();
  return one.charAt(0).toUpperCase() + one.slice(1);
}
function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }
function features() {
  const out = {};
  for (const f of feats) {
    if (f.name === STARTUP_SCREEN) out[f.name] = Number(startupPickers.find(input => input.checked).value);
    else {
      const e = $('ft-' + f.name);
      out[f.name] = f.values ? +e.value : (e.checked ? 1 : 0);
    }
  }
  return out;
}
// kept across versions: a switch keeps its setting in every version that has it
function saveFeatures() { try { localStorage.setItem(STORE, JSON.stringify({ ...savedFeatures(), ...features() })); } catch { /* private window */ } }
function savedFeatures() { try { return JSON.parse(localStorage.getItem(STORE) || '{}'); } catch { return {}; } }
function renderFeatures() {
  const saved = savedFeatures();
  const byName = Object.fromEntries(feats.map(f => [f.name, f]));
  renderStartupSettings(saved, byName);
  renderApps(saved);
  const known = new Set([STARTUP_LANGUAGE, STARTUP_SCREEN, ...STARTUP_LAYOUT, ...GROUPS.flatMap(g => g[1]), ...feats.filter(isApp).map(f => f.name)]);
  const groups = [...GROUPS, ['Other', feats.map(f => f.name).filter(n => !known.has(n))]];
  const box = $('features'); box.textContent = '';
  for (const [title, names] of groups) {
    const items = names.filter(n => byName[n]);
    if (!items.length) continue;
    const g = el('div', 'group'); g.append(el('h3', null, label('sectionNames', title, title)));
    for (const n of items) {
      const f = byName[n];
      const v = n in saved ? saved[n] : pageDefault(f);
      const row = el('div', 'feat' + (f.values ? ' select' : '')); row.id = 'fd-' + n;
      const lab = el('label'); lab.htmlFor = 'ft-' + n;
      lab.append(el('span', 'name', label('features', n, NAMES[n] || n)), el('span', 'sw', n));
      if (EXPERIMENTAL.has(n)) lab.append(el('span', 'exp', tr('experimental', 'experimental')));
      if (f.values) {
        const sel = el('select'); sel.id = 'ft-' + n;
        for (const [k, t] of Object.entries(f.values)) sel.add(new Option(t, k));
        sel.value = String(v);
        const ctl = el('div', 'ctl'); ctl.append(lab, document.createTextNode(' '), sel);
        row.append(ctl);
      } else {
        const c = el('input', 'toggle'); c.type = 'checkbox'; c.id = 'ft-' + n; c.checked = !!+v;
        const ctl = el('div', 'ctl'); ctl.append(c);
        row.append(ctl, lab);
      }
      const helpText = label('featureHints', n, f.help);
      const help = el('div', 'help', firstSentence(helpText)); help.title = helpText;
      row.append(help, el('div', 'needs'));
      g.append(row);
    }
    box.append(g);
  }
}
const isApp = f => /^ENABLE_APP_/.test(f.name) && f.name !== 'ENABLE_APP_FMTX' && !f.values;
function renderApps(saved) {
  const box = $('app-picker');
  const previous = new Map(Array.from(box.querySelectorAll('details'), group => [group.dataset.category, group.open]));
  box.replaceChildren();
  const mods = version ? modulesOfVersion(version.files) : {};
  const list = feats.filter(isApp).map(f => ({ f, a: appBySwitch(f.name) || { title: NAMES[f.name] || f.name, cat: 'Other' } }));
  for (const cat of ['Tools', 'Listen', 'Digital', 'Games', 'Bluetooth', 'Other']) {
    const rows = list.filter(x => x.a.cat === cat);
    if (!rows.length) continue;
    const group = el('details', 'build-app-group');
    group.dataset.category = cat;
    group.open = previous.get(cat) ?? (cat === 'Tools');
    const options = el('ul', 'build-app-list');
    options.setAttribute('role', 'list');
    for (const { f, a } of rows) {
      const row = el('li');
      row.id = 'fd-' + f.name;
      const option = el('label', 'build-app-option');
      const checkbox = el('input');
      checkbox.type = 'checkbox';
      checkbox.id = 'ft-' + f.name;
      checkbox.checked = !!+(f.name in saved ? saved[f.name] : pageDefault(f));
      option.append(checkbox, el('span', null, label('features', f.name, a.title)));
      if (EXPERIMENTAL.has(f.name)) option.append(el('span', 'exp', tr('experimental', 'experimental')));
      const mod = mods[f.name];
      if (mod) option.append(el('span', 'app-meta', tr('appSize', 'takes {0} KB', mod.kb)));
      else if (a.builtin) option.append(el('span', 'app-meta', tr('builtin', 'in the system')));
      row.append(option);
      if (a.warn) row.append(el('p', 'app-warn', a.warn));
      row.append(el('div', 'needs'));
      options.append(row);
    }
    group.append(el('summary', null, label('sectionNames', cat, cat)), options);
    box.append(group);
  }
  $('apps-h').hidden = !list.length;
}
function appRoom() {
  const f = features(), mods = version ? modulesOfVersion(version.files) : {};
  const on = feats.filter(x => isApp(x) && f[x.name]);
  const n = on.reduce((t, x) => t + (mods[x.name]?.kb || 0), 0);
  $('app-room').textContent = !Object.keys(mods).length ? tr('appsFixed', 'Selected apps: {0}. In this version apps cannot be changed after flashing.', on.length)
    : tr('appsRoom', 'Selected apps: {0}, {1} of {2} KB. More apps can go into external flash later, from the Apps page.', on.length, n, roomOfVersion(version.files));
}
$('app-picker').addEventListener('change', e => {
  const sw = e.target.id.replace(/^ft-/, ''), a = appBySwitch(sw);
  if (a?.bt && e.target.checked) {
    for (const [n, value] of DEPS[sw] || [['ENABLE_BT_LE', 1], ['ENABLE_APP_FM', 1]])
      if ($('ft-' + n)) $('ft-' + n).checked = !!value;
  }
  saveFeatures(); state.bin = null; state.img = null; state.checks = null; showChecks(); refresh();
});
for (const [id, pick] of [['b-apps-all', () => 1], ['b-apps-none', () => 0], ['b-apps-def', f => pageDefault(f)]]) $(id).addEventListener('click', () => {
  for (const f of feats.filter(isApp)) $('ft-' + f.name).checked = !!pick(f);
  if (id === 'b-apps-all' && $('ft-ENABLE_BT_LE')) $('ft-ENABLE_BT_LE').checked = true;
  saveFeatures(); state.bin = null; state.img = null; state.checks = null; showChecks(); refresh();
});
$('features').addEventListener('change', () => { saveFeatures(); state.bin = null; state.img = null; state.checks = null; showChecks(); refresh(); });
// the switches set away from this version's defaults (what `make X=...` gets)
function changed() {
  const f = features();
  return Object.fromEntries(feats.filter(x => f[x.name] !== x.default).map(x => [x.name, f[x.name]]));
}
function featureHints() {
  const f = features();
  for (const x of feats) {
    const blocked = (DEPS[x.name] || []).filter(([dep, want]) => dep in f && f[dep] !== want)
      .map(([dep]) => label('features', dep, NAMES[dep] || dep));
    const needs = document.querySelector('#fd-' + x.name + ' .needs');
    if (needs) needs.textContent = blocked.length && f[x.name] ? tr('featureNeeds', 'Has no effect without {0}.', new Intl.ListFormat(language).format(blocked)) : '';
  }
  appRoom();
  $('make-cmd').textContent = (version ? `git checkout ${version.sha.slice(0, 7)} && ` : '') +
    [`make ${state.variant === 'nrfb05' ? 'ufw-nrfb05' : kind()?.goal === 'nrfb' ? 'ufw-nrfb' : 'ufw'} TOOLCHAIN=…`, ...Object.entries(changed()).map(([k, v]) => `${k}=${v}`)].join(' ');
}
$('b-defaults').addEventListener('click', () => {
  const saved = savedFeatures();
  for (const f of feats) delete saved[f.name];
  try { localStorage.setItem(STORE, JSON.stringify(saved)); } catch { /* */ }
  renderFeatures(); applyHw(); state.bin = null; state.img = null; state.checks = null; showChecks(); refresh();
});

// --- 3. build and combine
$('b-build').addEventListener('click', async () => {
  const log = logTo($('build-log'));
  $('build-log').textContent = '';
  $('build-details').open = true;
  state.building = true; state.bin = null; state.img = null; showChecks(); refresh();
  try {
    if (!version) throw new TransferMessage(tr('needVersion', 'no version loaded'));
    if (!state.variant) throw new TransferMessage(tr('needRadio', 'pick your radio in step 1 first: the two kinds get different builds'));
    const v = version, k = kind();
    if (!buildsKind(v)) throw new TransferMessage(tr('unavailableNrfb', 'this version cannot be built for NRFB radios; pick a newer one'));
    log(tr('buildVersion', 'Version {0} ({1}): {2}', v.sha.slice(0, 10), v.date, v.subject));
    const switches = changed();
    const r = await buildFirmware(BASE, v, switches, buildName(index, v, cfgCode(feats, switches)), s => log(preparationProgress(s)), k.goal);
    if (k !== kind()) throw new TransferMessage(tr('kindChanged', 'the radio kind changed during the build; build again'));
    if (v !== version) throw new TransferMessage(tr('versionChanged', 'the version changed during the build; build again'));
    state.bin = r.bin; state.build = r.build; state.stamp = r.stamp;
    remember(r.bin, switches, v.sha);               // a later update then sends only what changed (remote.html)
    await combine(log);
  } catch (e) {
    log(tr('buildFailed', 'FAILED: ') + transferProblem(e, 'Build details are available in the browser console.'));
  }
  state.building = false; refresh();
});

// What step 4 flashes (state.source): the page's build, the user's own .ufw or firmware.bin, or stock V0.27 with
// the loader added (the to-stock patch alone). Each gets the same checks; every one needs the user's stock file,
// which is what proves the radio kind and that only the app window differs.
async function combine(log = logTo($('build-log'))) {
  state.img = null; state.checks = null; state.appCheck = null; state.imageError = '';
  const srcLog = s => { log(s); msg($('src-msg'), s); };
  if (!state.stock || !state.patch) { showChecks(); return; }
  try {
    if (state.source === 'build') {
      if (!state.bin) { showChecks(); return; }
      const { img, crcs, checks, slot } = await prepareImage(state.stock, state.patch, state.bin, state.variant);
      state.img = img; state.checks = checks; state.crcs = crcs; state.slot = slot; state.appCheck = state.bin;
      log(tr('combinedImage', 'Combined with your stock file and loader: {0} bytes, every CRC checked.', number.format(img.length)));
      msg($('src-msg'), '');
    } else if (state.source === 'stock') {
      const img = await applyPatch(state.patch, state.stock);
      state.img = img; state.crcs = ufwcheck(img); state.checks = await checkImage(img, state.stock, state.variant);
      state.build = `stock-${kind().base}-with-loader`;
      srcLog(`Stock ${kind().stockName} with the update loader added: ${img.length} bytes. It puts Baofeng's firmware back; ` +
        'your channels, settings and calibration stay as they are.');
    } else if (state.own) {
      const b = state.own;
      if (/\.bin$/i.test(state.ownName)) {
        const { img, crcs, checks, slot } = await prepareImage(state.stock, state.patch, b, state.variant);
        state.img = img; state.checks = checks; state.crcs = crcs; state.slot = slot; state.appCheck = b;
        state.build = state.ownName.replace(/\.bin$/i, '');
        srcLog(`${state.ownName}: ${b.length} bytes, combined with your stock file and loader.`);
      } else {
        state.crcs = ufwcheck(b); state.checks = await checkImage(b, state.stock, state.variant); state.img = b;
        state.build = state.ownName.replace(/\.ufw$/i, '');
        srcLog(`${state.ownName}: ${b.length} bytes, checked against your stock file.`);
      }
    } else {
      msg($('src-msg'), tr('provideOwn', 'Load your file above.'));
    }
  } catch (e) {
    state.img = null; state.checks = null;
    const message = tr('invalidImage', 'Not flashable: ') + transferProblem(e, 'Could not read the file. Check its format and try again.');
    state.imageError = message;
    srcLog(message);
    if (state.source !== 'build') msg($('src-msg'), message, 'bad');
  }
  showChecks();
}

document.querySelectorAll('input[name=source]').forEach(r => r.addEventListener('change', async () => {
  state.source = r.value;
  $('own').hidden = r.value !== 'file';
  await combine(); refresh();
}));
$('f-own').addEventListener('change', async e => {
  state.own = null; state.ownName = '';
  const f = e.target.files[0];
  if (f) {
    const b = new Uint8Array(await f.arrayBuffer());
    if (!/\.(ufw|bin)$/i.test(f.name)) msg($('m-own'), tr('pickImage', 'Pick a .ufw or a .bin file.'), 'bad');
    else if (/\.bin$/i.test(f.name) && b.length > 0x80000) msg($('m-own'), tr('bigImage', 'Too big for a firmware.bin: is this a whole flash dump? Those are not flashed from here.'), 'bad');
    else { state.own = b; state.ownName = f.name; msg($('m-own'), tr('imageBytes', '{0}: {1} bytes', f.name, number.format(b.length)), 'good'); }
  }
  await combine(); refresh();
});

function showChecks() {
  $('checks').textContent = ''; $('src-checks').textContent = '';
  const t = state.source === 'build' ? $('checks') : $('src-checks');
  $('slot').hidden = !state.bin;
  if (state.bin) {
    const slot = state.slot, n = state.bin.length;
    $('slot-fill').style.width = slot ? (100 * n / slot).toFixed(1) + '%' : '0';
    $('slot-text').textContent = slot
      ? tr('binUsage', 'firmware.bin uses {0} B of {1} B ({2} %).', number.format(n), number.format(slot), number.format(Math.round(100 * n / slot)))
      : tr('binNoStock', 'firmware.bin is {0} B. Load your stock file to check the available space.', number.format(n));
  }
  if (!state.checks) { $('rescue').hidden = true; return; }
  const rows = [...state.crcs.res.map(([w, ok]) => [w, ok, '']), ...state.checks];
  for (const [what, ok, detail] of rows) {
    const li = el('li');
    li.append(el('span', 'r ' + (ok ? 'ok' : 'bad'), ok ? 'OK' : tr('fail', 'FAIL')));
    const d = el('span', null, what);
    if (detail) d.append(el('span', 'd', ' · ' + detail));
    li.append(d);
    t.append(li);
  }
  $('rescue').hidden = !needsRescueWarning(state.checks);
  $('rescue-text').textContent = tr('rescue', RESCUE_WARNING);
}

const suffix = () => (kind()?.goal === 'nrfb' ? '-nrfb' : '');
$('b-dl-bin').addEventListener('click', () => download(state.bin, `firmware${suffix()}.bin`));
$('b-dl-ufw').addEventListener('click', () => download(state.img, `open-uv5r-mini${suffix()}-${state.build}.ufw`));

// --- 4. flash
function flashBlocker() {
  const policy = document.permissionsPolicy ?? document.featurePolicy;
  if (policy?.allowsFeature('serial') === false) return window === window.top
    ? { text: tr('serialPolicyBlocked', 'This page is blocked from using the serial port by browser policy.'), kind: 'bad' }
    : { text: tr('serialFrameBlocked', 'Open the cable installer in its own tab to use the serial port.'), standalone: true };
  if (!navigator.serial) return { text: tr('noSerial', 'Flashing needs Chrome or Edge on a computer with Web Serial support.'), kind: 'bad' };
  if (state.flashing) return { text: tr('flashWorking', 'Installation is in progress.') };
  if (!state.variant) return { text: tr('flashNeedVariant', 'Select your radio variant in step 1.') };
  if (!hwOk()) return { text: tr('flashNeedHardware', 'Select the hardware version in step 1.') };
  if (state.building) return { text: tr('flashBuilding', 'Wait for the build and image checks to finish.') };
  if (!state.stock) return { text: tr('flashNeedStock', 'Load the matching factory firmware file in step 1.') };
  if (!state.patch) return { text: tr('flashNeedPatch', 'Load the matching loader patch in step 1.') };
  if (state.imageError && (state.source !== 'build' || state.bin)) return { text: state.imageError, kind: 'bad' };
  if (!state.img || !state.checks) return { text: state.source === 'file'
    ? tr('flashNeedImage', 'Load the file to install and wait for it to pass the image checks.')
    : tr('flashNeedBuild', 'Prepare an installation image. For a browser build, click Build in step 3.') };
  if (!state.checks.every(c => c[1]) || !state.crcs?.ok || !ufwcheck(state.img, state.appCheck).ok) {
    return { text: tr('failedImage', 'A check failed: this image will not be flashed.'), kind: 'bad' };
  }
  if (needsRescueWarning(state.checks) && !$('confirm').checked) {
    return { text: tr('flashNeedRescue', 'Confirm the full flash backup and ROM recovery requirements above.') };
  }
  if (state.variant !== 'nrf' && !$('ack-nrfb').checked) {
    return { text: tr('flashNeedNrfb', 'Confirm the NRFB notice above.') };
  }
  if (!$('ack').checked) return { text: tr('flashNeedRisk', 'Read the risks and tick the installation acknowledgement above.') };
  return null;
}
$('ack-nrfb').addEventListener('change', refresh);
$('ack').addEventListener('change', refresh);
$('confirm').addEventListener('change', refresh);

$('b-flash').addEventListener('click', async () => {
  if (flashBlocker()) return;
  const log = logTo($('flash-log'));
  $('flash-log').textContent = '';
  state.trace = []; state.flashing = true; $('progress').value = 0; refresh();
  let link;
  let stage = 'select';
  let failure;
  transfer.start(true);
  transfer.stage(language === 'pl' ? 'Wybierz przewód programujący…' : 'Choose the programming cable…');
  try {
    const port = await navigator.serial.requestPort();
    stage = 'open';
    link = new WebSerialLink(port);
    transfer.stage(tr('openingCablePort', 'Opening the programming cable port…'));
    await link.open(APP_BAUD);
    stage = 'transfer';
    transfer.stage(tr('sendingFirmware', 'Sending firmware to the radio…'));
    const [ok, text] = await flashRadio(link, state.img, {
      log: s => log(cableProgress(s)),
      progress: p => { $('progress').value = p; transfer.progress(p); },
      trace: l => state.trace.push(l),
    });
    log((ok ? 'OK: ' : tr('notFinished', 'NOT DONE: ')) + flashResult(text));
  } catch (e) {
    const portError = e?.name === 'NetworkError' || e?.name === 'InvalidStateError';
    if (stage === 'open') {
      failure = tr('portOpenFailed', 'Could not open the selected cable port. This attempt stopped before sending any firmware.');
      log(failure);
      if (portError) log(tr('portBusy', 'If the programmer is connected by cable, click Disconnect in its tab. Close CHIRP, a serial monitor or any other installer using this port, then try again.'));
      else log(transferProblem(e));
    } else {
      failure = portError && stage === 'transfer'
        ? tr('portTransferFailed', 'Communication stopped after the cable port was opened. Leave the radio powered on and download the transmission log.')
        : tr('stopped', 'Stopped: ') + transferProblem(e);
      log(failure);
    }
    if (stage !== 'select') state.trace.push(`error stage=${stage} ${e?.name ?? 'Error'}: ${e?.message ?? String(e)}`);
  } finally {
    try { await link?.close(); } catch { /* The cable may have been disconnected. */ }
    transfer.end();
    state.flashing = false; refresh();
    if (failure) msg($('serial-msg'), failure, 'bad');
  }
});
$('b-dl-trace').addEventListener('click', () => download(state.trace.join('\n') + '\n', 'flash-log.txt', 'text/plain'));

// --- 5. radio tools: the power-on picture (lib/radio.js, program.c "P"/"Q")
let pic = null;
let picPreview = 0;
async function withProgLink(job) {
  if (!('serial' in navigator)) throw new TransferMessage(tr('noSerialTool', 'This browser has no Web Serial (use Chrome or Edge on a computer).'));
  const port = await navigator.serial.requestPort();
  const link = new WebSerialLink(port);
  await link.open(PROG_BAUD);
  try { return await job(link); } finally { await link.close(); }
}
async function showPic() {
  const preview = ++picPreview;
  const f = $('f-pic').files[0];
  const fit = $('pic-fit').checked;
  pic = null;
  $('b-pic-up').disabled = $('b-pic-dl').disabled = true;
  const canvas = $('pic');
  canvas.getContext('2d').clearRect(0, 0, canvas.width, canvas.height);
  msg($('pic-msg'), '');
  if (!f) return;
  try {
    const raw = /\.bin$/i.test(f.name);
    if (raw && f.size !== PIC_BYTES)
      throw new TransferMessage(tr('picRawSize', 'A boot picture .bin must contain exactly 32,768 bytes.'));
    const next = raw ? new Uint8Array(await f.arrayBuffer()) : await pictureFrom(f, fit ? 'contain' : 'cover');
    if (preview !== picPreview) return;
    pic = next;
    drawRgb565(canvas, pic);
    $('b-pic-up').disabled = $('b-pic-dl').disabled = false;
  } catch (e) {
    if (preview === picPreview)
      msg($('pic-msg'), tr('notPicture', 'Not a picture: ') + transferProblem(e, 'Could not read the file. Check its format and try again.'), 'bad');
  }
}
$('f-pic').addEventListener('change', showPic);
$('pic-fit').addEventListener('change', showPic);
async function picJob(what, job) {
  ++picPreview;
  state.pictureBusy = true; refresh();
  const controls = ['f-pic', 'pic-fit', 'b-pic-up', 'b-pic-read', 'b-pic-off'];
  for (const id of controls) $(id).disabled = true;
  msg($('pic-msg'), what + '...');
  try { await withProgLink(job); }
  catch (e) { msg($('pic-msg'), transferProblem(e, 'The radio did not respond. Check its power and connection.'), 'bad'); }
  state.pictureBusy = false; refresh();
  for (const id of controls) $(id).disabled = false;
  $('b-pic-up').disabled = !pic;
}
const picProgress = p => { $('pic-progress').value = p; };
$('b-pic-up').addEventListener('click', () => picJob(tr('uploading', 'Uploading'), async link => {
  await writePicture(link, pic, { progress: picProgress });
  msg($('pic-msg'), tr('picDone', 'The picture was saved and verified.'), 'good');
}));
$('b-pic-off').addEventListener('click', () => picJob(tr('removingPic', 'Removing the picture'), async link => {
  if (!confirm(tr('confirmRemove', 'Remove the power-on picture from the radio? Its own boot picture is gone after this unless you have a copy (Read from radio first).'))) return;
  await writePicture(link, BLANK_PICTURE(), { progress: picProgress });
  msg($('pic-msg'), tr('picRemoved', 'The stored picture was removed.'), 'good');
}));
$('b-pic-read').addEventListener('click', () => picJob(tr('picReading', 'Reading'), async link => {
  pic = await readPicture(link, { progress: picProgress });
  drawRgb565($('pic'), pic);
  $('b-pic-dl').disabled = false;
  msg($('pic-msg'), pic.every(x => x === 0xFF) ? tr('picNone', 'The radio has no picture.') : tr('picRead', 'Read the picture from the radio.'), 'good');
}));
$('b-pic-dl').addEventListener('click', () => download(pic, 'power-on-picture-128x128-rgb565.bin'));

function refresh() {
  $('flash-locale').disabled = state.building || state.flashing || state.pictureBusy;
  if (!meta) return;
  featureHints();
  $('b-build').disabled = state.building || !version || !state.variant;
  for (const e of document.querySelectorAll('input[name=variant], input[name=hw]')) e.disabled = state.building || state.flashing;
  $('ver').disabled = state.building;
  startupSettings.disabled = state.building || state.flashing;
  $('b-dl-bin').disabled = !state.bin;
  $('b-dl-ufw').disabled = !state.img || state.source !== 'build';
  const blocker = flashBlocker();
  $('b-flash').disabled = !!blocker;
  $('b-dl-trace').disabled = !state.trace.length;
  msg($('serial-msg'), blocker?.text ?? tr('flashReady', 'Ready. Select the programming cable after clicking Install.'), blocker?.kind ?? (blocker ? 'warn' : 'good'));
  status();
}

// the strip at the top: where each step stands
function status() {
  const set = (id, text, kind = '') => { $(id).textContent = text; $(id).className = 'v ' + kind; };
  set('st-radio', state.variant ? `${kind().label} ${kind().stockName}` : tr('notChosen', 'not chosen'), state.variant ? 'ok' : '');
  set('st-stock', state.stock ? kind().stockName + tr('checked', ', checked') : tr('notLoaded', 'not loaded'), state.stock ? 'ok' : '');
  set('st-patch', state.patch ? kind().loaderText : tr('notLoaded', 'not loaded'), state.patch ? 'ok' : '');
  const rel = version && index.releases.find(r => r.sha === version.sha);
  const display = version ? versionLabel(rel || version) : tr('noneVersion', 'none');
  set('st-ver', display, version ? 'ok' : 'bad');
  $('build-stamp').textContent = state.bin && state.stamp ? tr('buildStamp', '{0} · Built {1} UTC', display, state.stamp) : '';
  $('build-stamp').hidden = !state.bin || !state.stamp;
  const time = state.bin && formatBuildStamp(state.stamp, language);
  $('version-time').textContent = time ? tr('compiledAt', 'This file was built on {0}', time) : '';
  $('version-time').hidden = !time;
  set('st-fw', state.building ? tr('building', 'building...') : state.bin ? number.format(state.bin.length) + ' B' : tr('notBuilt', 'not built'),
    state.bin ? 'ok' : '');
  if (!state.checks) set('st-checks', '–');
  else {
    const all = [...state.crcs.res, ...state.checks], bad = all.filter(c => !c[1]).length;
    set('st-checks', bad ? tr('checksFailed', 'Failed: {0}', bad) : tr('checksPassed', 'Passed: {0}', all.length), bad ? 'bad' : 'ok');
  }
}

(async () => {
  meta = await fetch(BASE + 'meta.json').then(r => r.json());
  $('build-id').textContent = meta.build;
  index = await loadIndex(BASE);
  const siteRelease = index.releases.find(r => r.tag === meta.build);
  if (siteRelease) $('build-id').textContent = versionLabel(siteRelease);
  const newest = latestSq3a(index)?.sha;
  let start = newest;
  // the version chosen last time, unless a newer release came out since: then the newest
  try {
    const [savedHead, s] = (localStorage.getItem('uv5r-version') || '').split(' ');
    if (savedHead === newest && index.releases.some(r => r.sha === s && isSq3aRelease(r))) start = s;
  } catch { /* */ }
  const asked = new URLSearchParams(location.search).get('version');   // ?version=<hash, branch or tag>
  renderVersions(start);
  if (asked || start) await pickVersion(asked || start);
  if (!version && newest && (asked || start) !== newest) await pickVersion(newest);
})();

$('phone-note').hidden = !!navigator.serial;
$('flash-standalone-entry').hidden = !flashBlocker()?.standalone;
$('flash-standalone').href = location.href;
document.dispatchEvent(new Event('sq3a-ready'));
