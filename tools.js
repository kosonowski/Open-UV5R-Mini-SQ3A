// The Tools tab of remote.html: the connected radio's settings and its power-on picture. The rows come from the radio
// (lib/settings.js); the texts here only explain the ones we know. remote.js owns the link and calls connected(),
// disconnected() and shown().
import { readConf, readSection, readOptions, putSetting, readBoot, writeBoot, readFonts, writeFont, useFont, readFontSlot, NoSettings } from './lib/settings.js';
import { PIC_BYTES, pictureFrom, drawRgb565, BLANK_PICTURE } from './lib/radio.js';
import { packFont, parseFont, bpcOf } from './lib/fontpack.js';
import { fontToGlyphs, drawPreview, drawMenuPreview, CELL_MIN, CELL_MAX, WIDTH_MIN, WIDTH_MAX, SHIFT_MAX,
         MENU_W_MIN, MENU_W_MAX, MENU_H_MIN, MENU_H_MAX } from './lib/fontconv.js';
import { updating, hasApp } from './apps.js';
import { t } from './lib/remote-locale.js';
import { language, number } from './lib/locale.js';
import { radioGroups, radioSetting } from './lib/radio-settings-guide.js?v=rxdiag';
import { transferProblem } from './lib/transfer-locale.js';
import { downloadFile } from './lib/android-link.js?v=0217';
import radioLabels from './lib/radio-labels-pl.js';

const $ = id => document.getElementById(id);
let link = null, conf = null, visible = false, loading = null, pic = null, job = false;
let backgroundSettings = null;
let openBeforeSearch = null;
let ftData = null, ftFont = null, ftTimer = 0;   // the font file's bytes, and what came of drawing it
const opts = new Map();                  // a list's choices, by its name and how many there are

function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }
function msg(t, kind = '') { $('smsg').textContent = t; $('smsg').className = 'msg ' + kind; }
function pmsg(t, kind = '') { $('bmsg').textContent = t; $('bmsg').className = 'msg ' + kind; }
function fontMsg(t, kind = '') { $('ftmsg').textContent = t; $('ftmsg').className = 'msg ' + kind; }

const ABBR = /^(A\/B|TX|RX|VOX|DTMF|PTT|ID|CH|FM|APRS|SSID|SQL|MHZ|BT|BLE|A|B|CTCSS|DCS|VFO|FM|AM|USB|LED|PTT-B|DBM)$/;
function radioLabel(text) {
  return language === 'pl' && Object.hasOwn(radioLabels, text) ? radioLabels[text] : text;
}

function pretty(name) {
  const title = radioLabel(name).split(' ').map(word =>
    word.split('/').map(part => ABBR.test(part) ? (part === 'DBM' ? 'dBm' : part) : part.toLocaleLowerCase(language)).join('/')
  ).join(' ').replace(/\bmultiwatch\b/g, 'Multiwatch').replace(/\bdual watch\b/g, 'Dual Watch');
  return title.charAt(0).toLocaleUpperCase(language) + title.slice(1);
}

const searchText = text => text.toLocaleLowerCase(language).normalize('NFD').replace(/\p{Diacritic}/gu, '').replace(/ł/g, 'l');
const optionKey = row => row.name + ':' + row.a;
const isToggle = row => row.kind === 'list' && row.a === 2 && row.value === (row.b ? 'ON' : 'OFF');
const local = (pl, en) => language === 'pl' ? pl : en;

function fillSelect(select, r, choices) {
  const entries = choices.map((name, i) => new Option(radioLabel(name), i));
  if (r.b < 0) entries.unshift(new Option(radioLabel(r.value), -1));
  select.replaceChildren(...entries);
  select.value = String(r.b);
  select.disabled = !choices.length;
}

function rowEl(sec, r, help) {
  const id = 'set-' + r.id;
  const title = pretty(r.name);
  const description = help || t("This option is provided by the connected firmware.");
  const d = el('div', 'set');
  d.dataset.search = searchText([r.name, title, description].join(' '));
  const copy = el('div', 'set-copy');
  const label = el('label', 'set-name', title);
  label.htmlFor = id;
  const details = el('p', 'set-help', description);
  details.id = id + '-help';
  copy.append(label, details);
  const control = el('div', 'set-ctl');
  const explain = node => node.setAttribute('aria-describedby', details.id);
  if (isToggle(r)) {
    const checkbox = el('input', 'toggle');
    checkbox.type = 'checkbox'; checkbox.id = id; checkbox.checked = !!r.b;
    explain(checkbox);
    checkbox.addEventListener('change', () => put(sec, r, checkbox.checked ? 1 : 0));
    control.append(checkbox);
  } else if (r.kind === 'list') {
    const select = el('select');
    select.id = id;
    const known = opts.get(optionKey(r));
    if (known) fillSelect(select, r, known);
    else { select.append(new Option(radioLabel(r.value), r.b)); select.disabled = true; }
    explain(select);
    select.addEventListener('change', () => +select.value >= 0 && put(sec, r, select.value));
    control.append(select);
  } else if (r.kind === 'step') {
    const button = (text, value, action) => {
      const b = el('button', '', text);
      b.type = 'button'; b.id = id + value;
      b.setAttribute('aria-label', action + ' ' + title);
      explain(b);
      b.addEventListener('click', () => put(sec, r, value));
      return b;
    };
    const value = el('output', 'set-val', radioLabel(r.value)); value.id = id;
    control.append(button('−', '-', t("Previous")), value, button('+', '+', t("Next")));
  } else {
    const input = el('input'), unit = r.kind === 'text' ? '' : r.value.replace(/^-?[\d.]*\s*/, '');
    input.type = 'text'; input.id = id; input.autocomplete = 'off'; input.spellcheck = false;
    input.value = r.kind === 'text' ? r.value : r.value.replace(/\s.*$/, '');
    explain(input);
    if (r.kind === 'text') {
      input.maxLength = r.a;
      input.autocapitalize = 'characters';
    } else {
      input.inputMode = r.a < 0 ? 'text' : r.kind === 'num' ? 'numeric' : 'decimal';
      input.title = t("{0} to {1}", r.a, r.b);
    }
    const original = input.value;
    input.addEventListener('change', () => {
      if (input.value.trim() === original) return;
      const value = r.kind === 'text' && r.name !== 'APRS FREQUENCY' ? input.value : input.value.trim().replace(',', '.');
      put(sec, r, value);
    });
    input.addEventListener('keydown', e => { if (e.key === 'Enter' && !e.isComposing) input.blur(); });
    control.append(input);
    if (unit) control.append(el('span', 'set-unit', radioLabel(unit)));
  }
  d.append(copy, control);
  return d;
}

function renderSettings() {
  const panel = $('s-rows');
  const focus = document.activeElement?.id;
  const current = new Map([...panel.querySelectorAll('.set-group')].map(card => [card.dataset.group, card]));
  const rows = new Map(radioGroups.map(([key]) => [key, []]));
  for (const section of conf.sections) {
    for (const row of section.rows) {
      const { group, help } = radioSetting(row.name, section.name, language);
      rows.get(group).push(rowEl(section, row, help));
    }
  }
  const hasSettings = [...rows.values()].some(list => list.length);
  $('s-find').hidden = !hasSettings;
  $('s-empty').hidden = hasSettings;
  for (const [key, pl, en, infoPl, infoEn] of radioGroups) {
    const list = rows.get(key);
    let card = current.get(key);
    if (!list.length && !card) continue;
    if (!card) {
      card = el('details', 'set-group');
      card.dataset.group = key;
      const summary = el('summary', 'set-group-summary');
      const heading = el('span', 'set-group-label');
      const title = local(pl, en), info = local(infoPl, infoEn);
      card.dataset.search = searchText(title);
      heading.append(el('strong', '', title), el('small', '', info));
      summary.append(heading, el('span', 'set-group-count'));
      card.append(summary, el('div', 'set-group-rows'));
      const column = $('s-' + (['channel', 'receive', 'watch', 'transmit'].includes(key) ? 'operation' : 'device'));
      const next = radioGroups.slice(radioGroups.findIndex(group => group[0] === key) + 1)
        .map(([k]) => current.get(k)).find(candidate => candidate?.parentElement === column);
      column.insertBefore(card, next || null);
    }
    card.lastElementChild.replaceChildren(...list);
  }
  filterSettings();
  const previous = focus?.startsWith('set-') ? $(focus) : null;
  if (previous?.getClientRects().length) previous.focus({ preventScroll: true });
}

function filterSettings() {
  const words = searchText($('s-search').value.trim()).split(/\s+/).filter(Boolean);
  const cards = [...$('s-rows').querySelectorAll('.set-group')];
  if (words.length && !openBeforeSearch) {
    openBeforeSearch = new Set(cards.filter(card => card.open).map(card => card.dataset.group));
  }
  let matches = 0;
  for (const card of cards) {
    let count = 0;
    for (const row of card.lastElementChild.children) {
      const text = card.dataset.search + ' ' + row.dataset.search;
      row.hidden = !words.every(word => text.includes(word));
      if (!row.hidden) count++;
    }
    card.hidden = !count;
    if (words.length) card.open = !!count;
    else if (openBeforeSearch) card.open = openBeforeSearch.has(card.dataset.group);
    card.querySelector('.set-group-count').textContent = number.format(count);
    matches += count;
  }
  if (!words.length) openBeforeSearch = null;
  $('s-results').textContent = words.length ? t("Matching settings: {0}", number.format(matches)) : '';
  $('s-no-match').hidden = !words.length || !!matches;
}
$('s-search').addEventListener('input', filterSettings);

async function fillOptions(l) {
  for (const sec of conf?.sections || []) {
    for (const row of sec.rows) {
      const key = optionKey(row);
      if (row.kind !== 'list' || isToggle(row) || opts.has(key)) continue;
      const choices = await readOptions(l, row);
      if (link !== l || !conf) return;
      opts.set(key, choices);
      const select = $('set-' + row.id);
      if (select?.tagName === 'SELECT') fillSelect(select, row, choices);
    }
  }
}

async function load() {
  if (!link || link.lent || loading === link || !visible) return;
  if (updating()) return msg(t("Wait for the update."));
  const l = link;
  loading = l;
  $('s-off').hidden = true;
  $('s-controls').hidden = false;
  $('s-again').disabled = true;
  msg(t("Reading the settings…"));
  try {
    const c = await readConf(l);
    for (const section of c.sections) {
      if (link !== l) return;
      section.rows = await readSection(l, section.id);
    }
    if (link !== l) return;
    conf = c;
    renderSettings();
    $('s-nosave').hidden = c.save;
    $('boot').hidden = !c.boot;
    $('fonts').hidden = !(c.font > 0);
    if (c.font > 0) readSlots();
    $('s-old').hidden = true;
    $('s-off').hidden = true;
    await fillOptions(l);
    if (link === l) msg('');
  } catch (e) {
    if (link === l) {
      $('s-old').hidden = !(e instanceof NoSettings);
      msg(e instanceof NoSettings ? '' : t("Not read: ") + transferProblem(e, 'The radio settings could not be read.'), 'bad');
    }
  } finally {
    if (loading === l) loading = null;
    if (link === l) {
      $('fh').hidden = !hasApp(27);
      $('s-again').disabled = false;
      buttons();
    }
  }
}

function scheduleSettings() {
  if (loading === link && backgroundSettings) return backgroundSettings;
  const task = load().finally(() => { if (backgroundSettings === task) backgroundSettings = null; });
  return backgroundSettings = task;
}

export async function settingsIdle() { await backgroundSettings; }
export function resumeSettings() { if (!conf) scheduleSettings(); }

async function reread(l, sections) {
  const next = await readConf(l);
  for (const sec of sections) {
    if (link !== l) return;
    sec.rows = next.sections.some(x => x.id === sec.id) ? await readSection(l, sec.id) : [];
    if (link !== l) return;
  }
  renderSettings();
  await fillOptions(l);
}

async function put(sec, r, value) {
  const l = link;
  if (!l || !conf) return;
  if (updating() || job || loading === l) { renderSettings(); return msg(t("Wait for the transfer."), 'bad'); }
  try {
    const now = await putSetting(l, r.id, value);
    if (link !== l || !conf) return;
    msg([pretty(r.name), radioLabel(now?.value ?? t('changed'))].join(' · '), 'good');
    // A/B and receiver changes can affect other values reported for the selected channel.
    await reread(l, ['CHANNEL', 'SCAN'].includes(sec.name)
      ? conf.sections.filter(section => ['CHANNEL', 'SCAN'].includes(section.name)) : [sec]);
  } catch (e) {
    if (link !== l || !conf) return;
    msg(t("{0} not changed: {1}", pretty(r.name), transferProblem(e, 'Check the radio connection and try again.')), 'bad');
    renderSettings();
  }
}

// --- the power-on picture
function buttons() {
  const ok = !!link && !!conf?.boot && !job;
  $('bt-up').disabled = !ok || !pic;
  $('bt-read').disabled = $('bt-off').disabled = !ok;
  $('bt-dl').disabled = !pic;
  const f = !!link && !!conf?.font && !job;
  $('ft-up').disabled = $('ft-use').disabled = !f || !ftFont;
  $('ft-builtin').disabled = $('ft-clear').disabled = $('ft-pull').disabled = !f;
  $('ft-dl').disabled = !ftFont;
}
async function choose() {
  const f = $('bt-file').files[0];
  if (!f) return;
  pic = f.size === PIC_BYTES && /\.bin$/i.test(f.name) ? new Uint8Array(await f.arrayBuffer())
    : await pictureFrom(f, $('bt-fit').checked ? 'contain' : 'cover');
  drawRgb565($('bt-pic'), pic);
  pmsg('');
  buttons();
}
$('bt-file').addEventListener('change', () => choose().catch(() => pmsg(t("That is not a picture this browser can open."), 'bad')));
$('bt-fit').addEventListener('change', () => choose().catch(() => {}));
async function picJob(what, fn) {
  if (!link || job) return;
  if (updating()) return pmsg(t("Wait for the update."), 'bad');
  job = true; buttons();
  pmsg(what + '…'); $('bt-bar').hidden = false; $('bt-bar').value = 0;
  try { await fn(link); } catch (e) { pmsg(e.message, 'bad'); }
  job = false; $('bt-bar').hidden = true; buttons();
}
const progress = p => { $('bt-bar').value = p; };
$('bt-up').addEventListener('click', () => picJob(t("Uploading"), async l => {
  await writeBoot(l, pic, { progress });
  pmsg(t("Picture saved."), 'good');
}));
$('bt-read').addEventListener('click', () => picJob(t("Reading"), async l => {
  pic = await readBoot(l, { progress });
  drawRgb565($('bt-pic'), pic);
  pmsg(pic.every(x => x === 0xFF) ? t("The radio has no picture.") : t("The radio's picture. Download it to keep it."), 'good');
}));
$('bt-off').addEventListener('click', () => {
  if (!confirm(t("Remove the power-on picture? Download it first to keep a copy."))) return;
  picJob(t("Removing the picture"), async l => {
    await writeBoot(l, BLANK_PICTURE(), { progress });
    pmsg(t("The stored picture was removed."), 'good');
  });
});
$('bt-dl').addEventListener('click', () => {
  downloadFile('boot-picture.bin', new Blob([pic])).catch(error => pmsg(t(error.message), 'bad'));
});

// --- the fonts (src/ui/userfont.h; packed by lib/fontpack.js, drawn by lib/fontconv.js). One slot can draw the channel
// name, the menus and settings, or both; a menu font has to fit the radio's 6 x 8 cell.
const FT_MAX = 5 * 1024 * 1024;
const wantsMenu = () => $('ft-for').value !== 'name';
const menuFits = s => !!s && s.width > 0 && s.width <= MENU_W_MAX && s.height <= MENU_H_MAX;

// the cell choices: the radio's whole range for a name, 6 x 8 at most for the menus
function fillLimits() {
  const sys = wantsMenu(), hmin = sys ? MENU_H_MIN : CELL_MIN, hmax = sys ? MENU_H_MAX : CELL_MAX;
  const wmin = sys ? MENU_W_MIN : WIDTH_MIN, wmax = sys ? MENU_W_MAX : WIDTH_MAX;
  const hl = $('ft-h'), wl = $('ft-w'), h0 = +hl.value || 12, w0 = wl.value;
  hl.textContent = '';
  for (let h = hmin; h <= hmax; h++) hl.append(new Option(h === CELL_MAX ? h + t(" (the big line)") : h + t(" pixels"), h));
  hl.value = Math.max(hmin, Math.min(hmax, h0));
  wl.textContent = '';
  if (!sys) wl.append(new Option(t("Auto"), 'auto'));
  for (let w = wmin; w <= wmax; w++) wl.append(new Option(w + t(" columns"), w));
  wl.value = w0 !== 'auto' ? String(Math.max(wmin, Math.min(wmax, +w0 || wmin))) : sys ? String(wmax) : 'auto';
  const why = $('ft-why');
  why.hidden = !sys;
  why.textContent = sys ? t("Menus and settings use the radio's 6 x 8 cell, so the font is {0} to {1} columns and {2} to {3} pixels high.", wmin, wmax, hmin, hmax) : '';
}
for (let s = -SHIFT_MAX; s <= SHIFT_MAX; s++) $('ft-s').append(new Option(s > 0 ? '+' + s : String(s), s));
$('ft-s').value = 0;
fillLimits();

const fontOpts = () => ({ height: +$('ft-h').value, width: $('ft-w').value === 'auto' ? 'auto' : +$('ft-w').value,
  threshold: +$('ft-t').value, bold: $('ft-b').checked, baselineShift: +$('ft-s').value });

async function convert() {
  if (!ftData) return;
  try {
    ftFont = await fontToGlyphs(ftData, fontOpts());
    drawPreview($('ft-pic'), ftFont);
    $('ft-menu-pic').hidden = !wantsMenu();
    if (wantsMenu()) drawMenuPreview($('ft-menu-pic'), ftFont);
    fontMsg(ftFont.preview.smear ? t("This font has no bold face: the letters are one pixel thicker.") : '');
  } catch (e) {
    ftFont = null;
    $('ft-pic').getContext('2d').clearRect(0, 0, $('ft-pic').width, $('ft-pic').height);
    $('ft-menu-pic').hidden = true;
    fontMsg(t("Not drawn: ") + e.message, 'bad');
  }
  buttons();
}
const reconvert = () => { clearTimeout(ftTimer); ftTimer = setTimeout(convert, 150); };
$('ft-for').addEventListener('change', () => { fillLimits(); reconvert(); });
for (const id of ['ft-h', 'ft-w', 'ft-t', 'ft-b', 'ft-s']) {
  $(id).addEventListener('change', reconvert);
  $(id).addEventListener('input', reconvert);
}
$('ft-file').addEventListener('change', async () => {
  const f = $('ft-file').files[0];
  if (!f) return;
  if (/\.fnt$/i.test(f.name) || f.size === 2048) {          // a font saved from a slot
    const p = parseFont(new Uint8Array(await f.arrayBuffer()));
    if (!p.ok) return fontMsg(t("That is not a saved font: ") + p.why, 'bad');
    return showSlotFont(p, t("Opened ") + f.name + '.');
  }
  if (f.size > FT_MAX) {
    ftData = ftFont = null; buttons();
    return fontMsg(t("That file is {0} MB. A font for the radio is 5 MB at most: try a lighter one.", (f.size / 1048576).toFixed(1)), 'bad');
  }
  ftData = await f.arrayBuffer();
  const base = f.name.replace(/\.[^.]+$/, '').replace(/[^\x20-\x7e]/g, ' ').trim().replace(/\s+/g, ' ').slice(0, 15);
  if (base) $('ft-name').value = base.toUpperCase();
  fontMsg(t("Drawing the font…"));
  await convert();
});

async function fontJob(what, fn) {
  if (!link || job) return;
  if (updating()) return fontMsg(t("Wait for the update."), 'bad');
  job = true; buttons();
  fontMsg(what + '…'); $('ft-bar').hidden = false; $('ft-bar').value = 0;
  try { await fn(link); } catch (e) { fontMsg(e.message, 'bad'); }
  job = false; $('ft-bar').hidden = true; buttons();
  if (link) readSlots();
}
const fprogress = p => { $('ft-bar').value = p; };
// A system from before the menu font answers 'font get' with two fields: no 'Menus and settings' then.
function setSysChoice(ok) {
  for (const o of $('ft-for').options)
    if (o.value !== 'name') {
      o.disabled = !ok;
      o.hidden = !ok;
    }
  if (!ok && wantsMenu()) {
    $('ft-for').value = 'name';
    fillLimits();
    reconvert();
  }
}

async function readSlots() {
  if (!link || !conf?.font || job) return;
  const l = link;
  try {
    const f = await readFonts(l);
    if (link !== l) return;
    setSysChoice(f.sys !== null);
    const name = n => f.slots[n - 1]?.name || 'empty';
    const at = n => (n ? t("slot {0} {1}", n, name(n)) : t("built-in"));
    const one = (s, i) => s
      ? t("Slot {0}: {1}{2}, {3}", i + 1, s.name, s.width ? ` ${s.width}x${s.height}` : '', menuFits(s) ? t("menus yes") : t("menus no"))
      : t("Slot {0}: empty", i + 1);
    $('ft-slots').textContent = [
      t("Name font: {0}", at(f.active)),
      f.sys === null ? t("Menu font: needs a newer system") : t("Menu font: {0}", at(f.sys)),
      ...f.slots.map(one),
    ].join(' · ');
  } catch (e) {
    if (link === l) $('ft-slots').textContent = t("The slots were not read: ") + e.message;
  }
}

// 'name', 'sys' or both, in that order. The record's two writes are a second apart, so 'both' waits for the gap.
const wait = ms => new Promise(r => setTimeout(r, ms));
async function applyFont(l, slot) {
  const target = $('ft-for').value;
  const all = target === 'both' ? ['name', 'sys'] : [target];
  for (const t of all) {
    if (t === 'sys' && all.length > 1) await wait(1100);
    await useFont(l, slot, t);
  }
  return target;
}
// A font that came from a slot or a .fnt file: its glyphs as they are, with a pixel editor. The file controls above
// do not apply to it until a font file is chosen again.
let edChar = 0;
function showSlotFont(p, text) {
  ftData = null;
  ftFont = { width: p.width, height: p.height, glyphs: p.glyphs.map(g => Uint8Array.from(g)) };
  $('ft-name').value = p.name;
  drawPreview($('ft-pic'), ftFont);
  $('ft-menu-pic').hidden = !wantsMenu() || p.width > 6 || p.height > 8;
  if (!$('ft-menu-pic').hidden) drawMenuPreview($('ft-menu-pic'), ftFont);
  const sel = $('ft-char');
  if (!sel.options.length)
    for (let i = 0; i < 64; i++) sel.append(new Option(String.fromCharCode(0x20 + i) === ' ' ? t("space") : String.fromCharCode(0x20 + i), i));
  $('ft-editor').hidden = false;
  drawEditor();
  fontMsg(text + t(" Edit it below, or upload it to a slot."), 'good');
  buttons();
}
const CELL = 16;
function drawEditor() {
  const c = $('ft-edit'), { width: w, height: h, glyphs } = ftFont, g = glyphs[edChar], bpc = bpcOf(h);
  c.width = w * CELL; c.height = h * CELL;
  const x = c.getContext('2d');
  x.fillStyle = '#000'; x.fillRect(0, 0, c.width, c.height);
  for (let col = 0; col < w; col++)
    for (let row = 0; row < h; row++) {
      x.fillStyle = (g[col * bpc + (row >> 3)] >> (row & 7)) & 1 ? '#fff' : '#161616';
      x.fillRect(col * CELL + 1, row * CELL + 1, CELL - 2, CELL - 2);
    }
}
function paint(ev, on) {
  const c = $('ft-edit'), r = c.getBoundingClientRect();
  const col = Math.floor((ev.clientX - r.left) / r.width * ftFont.width), row = Math.floor((ev.clientY - r.top) / r.height * ftFont.height);
  if (col < 0 || row < 0 || col >= ftFont.width || row >= ftFont.height) return;
  const bpc = bpcOf(ftFont.height), i = col * bpc + (row >> 3), bit = 1 << (row & 7), g = ftFont.glyphs[edChar];
  const was = g[i];
  g[i] = on ? g[i] | bit : g[i] & ~bit;
  if (g[i] !== was) { drawEditor(); drawPreview($('ft-pic'), ftFont); }
}
let painting = null;
$('ft-edit').addEventListener('pointerdown', ev => { painting = !ev.shiftKey; $('ft-edit').setPointerCapture(ev.pointerId); paint(ev, painting); });
$('ft-edit').addEventListener('pointermove', ev => { if (painting !== null) paint(ev, painting); });
$('ft-edit').addEventListener('pointerup', () => { painting = null; });
$('ft-char').addEventListener('change', () => { edChar = +$('ft-char').value; drawEditor(); });
$('ft-pull').addEventListener('click', () => fontJob(t("Reading the slot"), async l => {
  const n = +$('ft-slot').value, p = parseFont(await readFontSlot(l, n));
  if (!p.ok) throw new Error(t("Slot {0} has no font ({1}).", n, p.why));
  showSlotFont(p, t("Read slot {0}.", n));
}));
$('ft-dl').addEventListener('click', () => {
  if (!ftFont) return;
  let bytes;
  try { bytes = pack(); } catch (e) { return fontMsg(e.message, 'bad'); }
  const name = ($('ft-name').value.trim().replace(/[^A-Za-z0-9_-]+/g, '_') || 'font') + '.fnt';
  downloadFile(name, new Blob([bytes])).catch(error => fontMsg(t(error.message), 'bad'));
});
const pack = () => packFont({ width: ftFont.width, height: ftFont.height, name: $('ft-name').value, glyphs: ftFont.glyphs });
$('ft-up').addEventListener('click', () => fontJob(t("Uploading"), async l => {
  await writeFont(l, +$('ft-slot').value, pack(), { progress: fprogress });
  fontMsg(t("Saved in slot {0}. Pick it in THEME on the radio, or press Upload and use.", $('ft-slot').value), 'good');
}));
$('ft-use').addEventListener('click', () => fontJob(t("Uploading"), async l => {
  const slot = +$('ft-slot').value;
  await writeFont(l, slot, pack(), { progress: p => fprogress(p * 0.8) });
  const target = await applyFont(l, slot);
  fprogress(1);
  fontMsg(target === 'name' ? t("Saved and in use: the main screen draws the channel name in it.")
    : target === 'sys' ? t("Saved and in use: every screen draws its text in it.")
    : t("Saved and in use: the channel name and every screen draw it."), 'good');
}));
$('ft-builtin').addEventListener('click', () => fontJob(t("Choosing the built-in font"), async l => {
  const target = await applyFont(l, 0);
  fontMsg(target === 'name' ? t("The built-in font is back on the main screen.")
    : target === 'sys' ? t("The built-in font is back on every screen.")
    : t("The built-in font is back everywhere."), 'good');
}));
$('ft-clear').addEventListener('click', () => {
  const slot = +$('ft-slot').value;
  if (!confirm(t("Remove the font in slot {0}?", slot))) return;
  fontJob(t("Removing the font"), async l => {
    await l.cmd('font x ' + slot, 10000);
    fontMsg(t("Slot {0} is empty.", slot), 'good');
  });
});

// --- FIND HUB's key (src/app/findhub.c takes it while it is open)
function fmsg(t, kind = '') { $('fmsg').textContent = t; $('fmsg').className = 'msg ' + kind; }
$('fh-form').addEventListener('submit', async e => {
  e.preventDefault();
  const k = $('fh-key').value.replace(/[\s:]/g, ''), l = link;
  if (!l || job) return;
  if (!/^[0-9a-f]{40}$/i.test(k)) return fmsg(t("A key is 40 digits, 0-9 and A-F (this is {0}).", k.length), 'bad');
  try {
    if (!/\bapp FIND_HUB\b/.test((await l.cmd('state')).join(' '))) return fmsg(t("Open FIND HUB on the radio first."), 'bad');
    await l.cmd('app key ' + k);
    $('fh-key').value = '';
    fmsg(t("The radio has the key."), 'good');
  } catch (err) { fmsg(t("The radio did not take it: ") + err.message, 'bad'); }
});

$('s-again').addEventListener('click', scheduleSettings);

// --- remote.js
export const busy = () => job;
export function connected(l) { link = l; conf = null; scheduleSettings(); }
export function disconnected() {
  link = conf = null;
  opts.clear();
  $('s-operation').replaceChildren();
  $('s-device').replaceChildren();
  $('s-search').value = '';
  $('s-controls').hidden = $('s-find').hidden = $('s-empty').hidden = $('s-no-match').hidden = true;
  $('s-results').textContent = '';
  openBeforeSearch = null;
  $('boot').hidden = $('fonts').hidden = $('fh').hidden = $('s-old').hidden = $('s-nosave').hidden = true;
  ftData = ftFont = null;
  $('ft-editor').hidden = true;
  $('ft-file').value = '';
  $('ftmsg').textContent = '';
  $('ft-slots').textContent = '';
  $('ft-for').value = 'name';
  $('ft-menu-pic').hidden = true;
  fillLimits();
  $('s-off').hidden = false;
  $('s-again').disabled = true;
  msg('');
  fmsg('');
  $('fh-key').value = '';
  buttons();
}
export function shown(on) {
  visible = on;
  $('fh').hidden = !link || !hasApp(27);
  if (on && link && !conf) scheduleSettings();
}
