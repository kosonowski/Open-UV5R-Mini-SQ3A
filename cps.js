// The CPS in remote.html's Tools tab: the radio's channels, its zone table, its setting bytes, DTMF and ANI, the VFOs,
// its own tools and files. The data and the cable session are lib/cps.js; this file is the page. There is one connection,
// the page's at the top: remote.js lends the CPS the cable's raw bytes while it reads or writes (usePort below).
//
// Writing is guarded: the codeplug and the portable profile use explicit record ranges from lib/cps.js.
// Only records that differ are sent after the page shows what will change and the user agrees. Every written
// block is read back and compared. Calibration (0xF000) is never in reach. The zone table at 0xC000 is the one area
// whose first block empties a whole sector on the radio, so lib/cps.js sends its blocks as a whole and last.

import * as Cps from './lib/cps.js';
import { androidProgrammer, downloadFile, printAndroidPage } from './lib/android-link.js?v=0217';
import { cpsWriteConfirmation, t } from './lib/remote-locale.js';
import { SOURCE_URL, findRepeaters, planRepeaterImport } from './lib/repeaters.js';
import { language, number } from './lib/locale.js';
import { transferProblem } from './lib/transfer-locale.js';
import {
  PORTABLE_FORMAT, MAX_BACKUP_SIZE, inspectRadio, readExtendedSettings, planExtendedSettings, writeExtendedSettings,
  readPortableRecords, portableChanges, readBackupMedia, restoreBackupMedia, backupAddons, packRadioBackup,
  unpackRadioBackup, planBackupAddons, restoreBackupAddons, verifyBackupAddons,
} from './lib/radio-backup.js';

const $ = id => document.getElementById(id);
const BACKUP_BASE = new URL('.', import.meta.url).href;
let portableFile = null;
let needsTargetRead = false;
const WORK = 'cps.work';
const EMPTY = Cps.blankCodeplug();
const PANES = ['channels', 'repeaters', 'zones', 'settings', 'dtmf', 'vfo', 'radio', 'file'];
const ROW_LIMIT = 400;
const VIRTUAL_MIN_ROWS = 80;
const desktopChannels = matchMedia('(min-width: 75rem)');

const state = {
  cp: null,            // the working codeplug
  base: null,          // what the radio had, or the file that was opened
  ready: false,        // there is something to write: read this visit, opened, imported or restored
  fromRadio: false,
  busy: false,
  pane: 'channels',
  sel: new Set(),
  anchor: -1,          // the last row clicked, for Shift click
  cur: -1,
  editorOpen: false,
  shown: [],           // the channel rows the last filter kept
  zidx: new Map(),     // slot -> its zones, for the Zones column
  zoneNames: [],
  undo: [], redo: [],
  q: '', used: 'used', band: 'all', scan: 'all', zone: 'all',
  zoneSel: -1, zq: '',
  visible: false,
  restoredAt: 0,
  restoredDraft: false,
};

/* ------------------------------------------------------------------------------------------------- helpers */

function el(tag, cls, text) {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (text != null) e.textContent = text;
  return e;
}
function esc(s) {
  return String(s ?? '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
}
function msg(t, kind = '') {
  const m = $('cps-msg');
  if (!m) return;
  m.textContent = t;
  m.className = 'msg ' + kind;
}
function paneMsg(t, kind = '', id = 'cps-pane-msg') {
  const m = $(id);
  if (!m) return;
  m.textContent = t;
  m.className = 'msg ' + kind;
}
function now() { return Date.now(); }

function download(name, text, type = 'application/json') {
  downloadFile(name, new Blob([text], { type })).catch(error => msg(t(error.message), 'bad'));
}

function stamp() {
  const d = new Date();
  const p = n => String(n).padStart(2, '0');
  return `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())}-${p(d.getHours())}${p(d.getMinutes())}`;
}

function bandOf(f) {
  if (f >= 14400000 && f <= 14800000) return '2m';
  if (f >= 42000000 && f <= 45000000) return '70cm';
  if (f >= 10800000 && f < 13700000) return 'air';
  return 'other';
}

/* ----------------------------------------------------------------------------------------------- the working copy */

function saveWork() {
  if (!state.cp) return;
  try {
    localStorage.setItem(WORK, JSON.stringify({ at: now(), draft: dirty(), fromRadio: state.fromRadio,
      backup: Cps.toBackup(state.cp, 'unsaved'), needsTargetRead,
      baseline: state.fromRadio && state.base && dirty() ? Cps.toBackup(state.base, 'radio') : undefined }));
  } catch { /* a private window, or full */ }
}

function restoreWork() {
  let raw = null;
  try { raw = localStorage.getItem(WORK); } catch { return false; }
  if (!raw) return false;
  try {
    const o = JSON.parse(raw);
    state.cp = Cps.fromBackup(o.backup);
    state.restoredAt = o.at || 0;
    state.restoredDraft = o.draft === true;
    state.fromRadio = o.fromRadio === true;
    needsTargetRead = o.needsTargetRead === true;
    if (o.draft === false) state.base = Cps.cloneCodeplug(state.cp);
    else if (state.fromRadio && o.baseline) state.base = Cps.fromBackup(o.baseline);
    // not ready to write: a draft counts once this visit read a radio again or a file was opened (CPS_SPEC.md)
    state.ready = false;
    return true;
  } catch { return false; }
}

// Changes worth warning about: a copy read or opened and since edited, or a draft this browser kept from before.
function dirty() {
  if (!state.cp) return false;
  if (state.base) return !Cps.sameCodeplug(state.cp, state.base);
  return state.restoredDraft || !Cps.sameCodeplug(state.cp, EMPTY);
}

function workState() {
  return { cp: Cps.cloneCodeplug(state.cp), sel: new Set(state.sel), cur: state.cur, anchor: state.anchor };
}

function snapshot() {
  state.undo.push(workState());
  if (state.undo.length > 30) state.undo.shift();
  state.redo.length = 0;
}

function edit(fn) {
  snapshot();
  fn();
  changed();
}

function changed() {
  saveWork();
  render();
}

function undo() {
  if (!state.undo.length) return;
  state.redo.push(workState());
  Object.assign(state, state.undo.pop(), { editorOpen: false });
  changed();
}

function redo() {
  if (!state.redo.length) return;
  state.undo.push(workState());
  Object.assign(state, state.redo.pop(), { editorOpen: false });
  changed();
}

function selectedSlots() {
  return [...state.sel].filter(s => Cps.getChannel(state.cp, s)).sort((a, b) => a - b);
}

function currentSlot() {
  const s = selectedSlots();
  return s.length === 1 ? s[0] : -1;
}

/* ----------------------------------------------------------------------------------------------------- build */

let built = false;

function build() {
  if (!document.getElementById('p-tools') || built) return;
  built = true;

  buildChannelsPane();
  buildRepeatersPane();
  buildZonesPane();
  buildDtmfPane();
  buildVfoPane();
  buildFilePane();
  buildSettingsPane();
  wireBar();

  for (const p of PANES) {
    $('ct-' + p).addEventListener('click', () => showPane(p));
  }
  $('cps-tabs').addEventListener('keydown', e => {
    const at = PANES.findIndex(p => e.target === $('ct-' + p));
    if (at < 0 || !['ArrowLeft', 'ArrowRight', 'Home', 'End'].includes(e.key)) return;
    e.preventDefault();
    const next = e.key === 'Home' ? 0 : e.key === 'End' ? PANES.length - 1
      : (at + (e.key === 'ArrowRight' ? 1 : -1) + PANES.length) % PANES.length;
    showPane(PANES[next]);
    $('ct-' + PANES[next]).focus();
  });
  showPane(new URLSearchParams(location.search).get('cps') || 'channels');
  render();
}

function showPane(name, pickingRepeater = false) {
  if (!PANES.includes(name)) name = 'channels';
  if (name !== 'channels') $('cps-bulk-dialog').close();
  repeaters.fromChannels = name === 'repeaters' && pickingRepeater;
  $('rpt-cancel').hidden = !repeaters.fromChannels;
  state.pane = name;
  $('p-tools').dataset.cpsPane = name;
  for (const p of PANES) {
    const on = p === name;
    $('cps-' + p).hidden = !on;
    $('ct-' + p).setAttribute('aria-selected', on ? 'true' : 'false');
    $('ct-' + p).tabIndex = on ? 0 : -1;
  }
  if (state.visible) render();
}

function buildChannelsPane() {
  $('cps-channels').innerHTML = `
    <div class="channel-search">
      <input id="cps-q" type="search" placeholder="${esc(t("Search channels"))}…" aria-label="${esc(t("Search channels"))}">
      <button id="cps-filter" type="button" aria-expanded="false" aria-controls="cps-filters">${esc(t("Filters"))}</button>
      <div class="channel-add-actions">
        <button id="cps-add" class="primary" type="button">${esc(t("Add channel"))}</button>
        <button id="cps-add-repeater" type="button">${esc(t("Add repeater"))}</button>
      </div>
    </div>
    <div class="cps-toolbar" role="group" aria-label="${esc(t("Channels"))}">
      <div id="selection-actions" hidden>
      <button id="cps-edit" class="cps-btn" type="button" disabled>${esc(t("Edit channel"))}</button>
      <button id="cps-up" class="cps-btn" type="button" disabled>${esc(t("Move up"))}</button>
      <button id="cps-down" class="cps-btn" type="button" disabled>${esc(t("Move down"))}</button>
      <button id="cps-move" class="cps-btn" type="button" disabled>${esc(t("Move to number"))}</button>
      </div>
      <button id="cps-undo" class="cps-btn" type="button" disabled>${esc(t("Undo"))}</button>
      <label class="ack cps-allbox"><input type="checkbox" id="cps-all"> ${esc(t("All shown"))}</label>
      <span id="cps-count" class="small" aria-live="polite"></span>
      <details class="cps-menu" id="cps-menu">
        <summary class="cps-btn">${esc(t("More"))}</summary>
        <div class="cps-menu-box">
          <button id="cps-show-help" type="button" aria-haspopup="dialog">${esc(t("Help"))}</button>
          <button id="cps-dup" type="button" disabled>${esc(t("Duplicate"))}</button>
          <button id="cps-del" type="button" disabled>${esc(t("Delete"))}</button>
          <button id="cps-gaps" type="button">${esc(t("Fill gaps"))}</button>
          <button id="cps-redo" type="button" disabled>${esc(t("Redo"))}</button>
          <div class="cps-preset">
            <label>${esc(t("Insert"))} <select id="cps-preset" aria-label="${esc(t("Presets"))}"></select></label>
            <label class="ack"><input type="checkbox" id="cps-rxonly"> ${esc(t("Receive only"))}</label>
            <button id="cps-insert" type="button">${esc(t("Insert"))}</button>
          </div>
          <p id="cps-preset-note" class="small"></p>
        </div>
      </details>
    </div>
    <dialog id="cps-move-dialog" class="cps-dialog" aria-labelledby="cps-move-title">
      <form id="cps-move-form">
        <h3 id="cps-move-title">${esc(t("Move to number"))}</h3>
        <p id="cps-move-help" class="small"></p>
        <label class="cps-field">${esc(t("Destination channel number"))}
          <input id="cps-move-number" type="number" min="1" step="1" required autofocus aria-describedby="cps-move-help">
        </label>
        <div class="actions">
          <button class="primary" type="submit">${esc(t("Move"))}</button>
          <button id="cps-move-cancel" type="button">${esc(t("Cancel"))}</button>
        </div>
      </form>
    </dialog>
    <div class="cps-findrow" id="cps-filters" hidden>
      <select id="cps-used" aria-label="${esc(t("Which channels"))}">
        <option value="used">${esc(t("Used"))}</option><option value="all">${esc(t("All"))}</option><option value="empty">${esc(t("Empty"))}</option>
      </select>
      <select id="cps-band" aria-label="${esc(t("Band"))}">
        <option value="all">${esc(t("All bands"))}</option><option value="2m">2 m</option><option value="70cm">70 cm</option>
        <option value="air">${esc(t("Airband"))}</option><option value="other">${esc(t("Other"))}</option>
      </select>
      <select id="cps-scan" aria-label="${esc(t("Scan"))}">
        <option value="all">${esc(t("Scan or not"))}</option><option value="on">${esc(t("In the scan"))}</option><option value="off">${esc(t("Not in the scan"))}</option>
      </select>
      <select id="cps-zone" aria-label="${esc(t("Zone"))}">
        <option value="all">${esc(t("All zones"))}</option>
      </select>
    </div>
    <div class="cps-main">
      <div class="cps-listbox">
        <div class="cps-tablebox" id="cps-tablebox">
          <table class="cps-table" id="cps-table">
            <thead><tr>
              <th class="c-grip" scope="col" aria-label="${esc(t("Reorder"))}"></th>
              <th class="c-select" scope="col" aria-label="${esc(t("Selection"))}"></th>
              <th class="c-num">${esc(t("No."))}</th><th class="c-nm">${esc(t("Name"))}</th><th class="c-rx">RX · MHz</th>
              <th class="c-off" scope="col" title="${esc(t("Offset (MHz)"))}">${esc(t("Offset"))}</th>
              <th class="c-rv" scope="col" title="${esc(t("RX volume correction"))}">${esc(t("RX volume"))}</th>
              <th class="c-tx">TX · MHz</th><th class="c-rt">${esc(t("RX tone"))}</th><th class="c-tt">${esc(t("TX tone"))}</th>
              <th class="c-pw">${esc(t("Pwr"))}</th><th class="c-bw">${esc(t("Width"))}</th><th class="c-sc">${esc(t("Scan"))}</th>
              <th class="c-zn">${esc(t("Zones"))}</th>
            </tr></thead>
            <tbody id="cps-rows"></tbody>
          </table>
          <div class="empty-list" id="cps-empty" hidden>
            <strong id="empty-title"></strong>
            <p id="empty-description"></p>
            <button type="button" id="empty-action"></button>
          </div>
        </div>
      </div>
      <aside class="cps-inspector" aria-label="${esc(t("Channel parameters"))}">
        <div id="cps-editor" class="cps-editor" hidden></div>
        <div id="cps-inspector-empty" class="cps-inspector-empty">
          <h3>${esc(t("Channel parameters"))}</h3>
          <p>${esc(t("Select a channel to see its parameters."))}</p>
        </div>
      </aside>
      <div id="cps-backdrop" hidden></div>
    </div>
    <div id="cps-bulk" class="cps-bulk" hidden>
      <strong id="cps-bulk-count" role="status"></strong>
      <button id="cb-open" class="primary" type="button" aria-haspopup="dialog">${esc(t("Bulk edit"))}</button>
      <button id="cb-clear" type="button">${esc(t("Deselect all"))}</button>
    </div>
    <dialog id="cps-bulk-dialog" class="cps-dialog" aria-labelledby="cps-bulk-title" aria-describedby="cb-count"></dialog>
    <p id="cps-pane-msg" class="msg" aria-live="polite"></p>`;

  $('cps-filter').addEventListener('click', () => {
    const field = $('cps-filters');
    field.hidden = !field.hidden;
    $('cps-filter').setAttribute('aria-expanded', String(!field.hidden));
  });
  $('empty-action').addEventListener('click', () => {
    if (!Cps.channelList(state.cp).length) { showPane('repeaters'); return; }
    clearChannelFilters();
  });
  const preset = $('cps-preset');
  for (const p of Cps.PRESETS) preset.append(new Option(t(p.name), p.id));
  preset.addEventListener('change', presetChanged);
  presetChanged();
  $('cps-q').addEventListener('input', () => { state.q = $('cps-q').value; renderFilteredChannels(); });
  for (const k of ['used', 'band', 'scan']) {
    $('cps-' + k).addEventListener('change', () => { state[k] = $('cps-' + k).value; renderFilteredChannels(); });
  }
  $('cps-zone').addEventListener('change', () => { state.zone = $('cps-zone').value; renderFilteredChannels(); });
  $('cps-all').addEventListener('change', () => {
    for (const r of state.shown) if (r.ch) {
      if ($('cps-all').checked) state.sel.add(r.slot); else state.sel.delete(r.slot);
    }
    if (!desktopChannels.matches) closeEditor();
    paintSelection();
    syncToolbar();
  });

  bindChannelDrag();
  $('cps-rows').addEventListener('click', e => {
    if (e.target.closest('.c-select, .c-off, .c-rv, .c-grip')) return;
    const tr = e.target.closest('tr.cps-tr');
    if (tr) selectRow(+tr.dataset.slot, e);
  });
  $('cps-rows').addEventListener('change', e => {
    if (e.target.matches('select.cps-rx-correction')) {
      commitCell(+e.target.closest('tr').dataset.slot, 'rv', e.target.value);
      return;
    }
    if (e.target.matches('select.cps-offset')) {
      const row = e.target.closest('tr');
      if (!state.busy && e.target.value === 'custom') startCellEdit(row, 'off');
      else commitCell(+row.dataset.slot, 'off', e.target.value);
      return;
    }
    if (!(e.target instanceof HTMLInputElement) || e.target.type !== 'checkbox') return;
    const slot = +e.target.closest('tr').dataset.slot;
    selectRow(slot, { ctrlKey: true }, false);
  });
  $('cps-rows').addEventListener('dblclick', e => {
    if (e.target.closest('.c-select, .c-off, .c-rv, .c-grip')) return;
    const tr = e.target.closest('tr.cps-tr');
    if (!tr) return;
    const k = e.target.closest('td')?.dataset.k;
    if ((k === 'nm' || k === 'rx' || k === 'tx') && Cps.getChannel(state.cp, +tr.dataset.slot)) startCellEdit(tr, k);
    else openEditor(+tr.dataset.slot);
  });
  $('cps-rows').addEventListener('keydown', e => {
    if (e.target !== e.target.closest('tr')) return;
    const tr = e.target.closest('tr.cps-tr');
    if (!tr) return;
    const slot = +tr.dataset.slot;
    if (e.key === 'Enter') { e.preventDefault(); openEditor(slot); }
    else if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
      e.preventDefault();
      const at = state.shown.findIndex(r => r.slot === slot);
      const next = state.shown[at + (e.key === 'ArrowDown' ? 1 : -1)];
      if (next) moveCursor(next.slot, e);
    } else if (e.key === ' ') { e.preventDefault(); selectRow(slot, e); }
  });
  const tablebox = $('cps-tablebox');
  let scrollAt = 0;
  const refreshVisibleRows = () => {
    if (editing || scrollAt || !state.visible || state.pane !== 'channels') return;
    scrollAt = requestAnimationFrame(() => {
      scrollAt = 0;
      if (!editing && state.visible && state.pane === 'channels') paintRows(false);
    });
  };
  tablebox.addEventListener('scroll', refreshVisibleRows, { passive: true });
  window.addEventListener('scroll', () => { if (!desktopChannels.matches) refreshVisibleRows(); }, { passive: true });
  new ResizeObserver(refreshVisibleRows).observe(tablebox);
  $('cps-backdrop').addEventListener('click', closeEditor);
  $('cb-open').addEventListener('click', () => $('cps-bulk-dialog').showModal());
  $('cb-clear').addEventListener('click', () => {
    state.sel.clear();
    render();
    $('cps-all').focus({ preventScroll: true });
  });
  const menu = $('cps-menu'), help = $('cps-help');
  menu.addEventListener('click', e => { if (e.target.closest('button')) menu.open = false; });
  let helpOpener;
  for (const [action, opener] of [[$('cps-show-help'), menu.querySelector('summary')], [$('cps-help-other'), $('cps-help-other')]]) {
    action.addEventListener('click', () => { helpOpener = opener; help.showModal(); });
  }
  help.addEventListener('close', () => helpOpener?.focus({ preventScroll: true }));
  desktopChannels.addEventListener('change', () => {
    const extra = $('cps-editor').querySelector('.cps-more');
    if (extra) extra.open = desktopChannels.matches;
    if (state.visible && state.pane === 'channels') renderChannels();
  });
  const bulk = $('cps-bulk'), channels = $('cps-channels'), main = channels.querySelector('.cps-main');
  let layoutFrame = 0;
  function measureChannelPanels() {
    if (channels.hidden || !state.visible || layoutFrame) return;
    layoutFrame = requestAnimationFrame(() => {
      layoutFrame = 0;
      channels.style.setProperty('--cps-bulk-height', bulk.offsetHeight + 'px');
      if (desktopChannels.matches)
        channels.style.setProperty('--cps-workspace-top', Math.ceil(main.getBoundingClientRect().top) + 'px');
    });
  }
  const panels = new ResizeObserver(measureChannelPanels);
  panels.observe(channels.querySelector('.channel-search'));
  panels.observe(channels.querySelector('.cps-toolbar'));
  panels.observe($('cps-filters'));
  panels.observe(bulk);
  window.addEventListener('resize', measureChannelPanels, { passive: true });
  window.addEventListener('scroll', () => {
    if (desktopChannels.matches) measureChannelPanels();
  }, { passive: true });

  $('cps-add').addEventListener('click', () => {
    const at = Cps.firstFreeSlot(state.cp);
    if (at < 0) return paneMsg(t("All 999 places are taken."), 'bad');
    edit(() => Cps.setChannel(state.cp, at, Cps.newChannel({ rx: 14550000, tx: 14550000, name: 'NEW', scan: true })));
    state.cur = at;
    state.sel.clear();
    render();
    openEditor(at);
  });
  $('cps-add-repeater').addEventListener('click', () => {
    repeaters.picked.clear();
    $('rpt-q').value = '';
    $('rpt-band').value = 'all';
    $('rpt-channels').hidden = true;
    paneMsg('', '', 'rpt-msg');
    showPane('repeaters', true);
    renderRepeaterList();
    $('rpt-q').focus();
  });
  $('cps-dup').addEventListener('click', () => duplicateChannel(currentSlot()));
  $('cps-del').addEventListener('click', deleteSelected);
  $('cps-edit').addEventListener('click', () => openEditor(currentSlot()));
  $('cps-up').addEventListener('click', () => moveSelected({ direction: -1 }));
  $('cps-down').addEventListener('click', () => moveSelected({ direction: 1 }));
  $('cps-move').addEventListener('click', () => {
    if (state.busy) return;
    const slots = selectedSlots(), field = $('cps-move-number');
    if (!slots.length) return;
    field.max = Cps.CHANNEL_COUNT + 1 - slots.length;
    field.value = Math.min(slots[0] + 1, +field.max);
    $('cps-move-help').textContent = slots.length === 1
      ? t("An occupied destination swaps places with this channel.")
      : t("Insert {0} channels as a block starting at this number. Other channels keep their relative order.", slots.length);
    $('cps-move-dialog').showModal();
    field.select();
  });
  $('cps-move-cancel').addEventListener('click', () => $('cps-move-dialog').close());
  $('cps-move-form').addEventListener('submit', e => {
    e.preventDefault();
    $('cps-move-dialog').close();
    moveSelected({ start: $('cps-move-number').valueAsNumber - 1 });
  });
  $('cps-gaps').addEventListener('click', () => {
    const n = Cps.channelList(state.cp).length;
    edit(() => Cps.compact(state.cp));
    state.sel.clear();
    state.cur = -1;
    changed();
    paneMsg(t("{0} channel(s) moved to the first places.", n), 'good');
  });
  $('cps-undo').addEventListener('click', undo);
  $('cps-redo').addEventListener('click', redo);
  $('cps-insert').addEventListener('click', () => {
    const p = Cps.PRESETS.find(x => x.id === $('cps-preset').value) || Cps.PRESETS[0];
    const rxOnly = $('cps-rxonly').checked;
    let n = 0;
    edit(() => { n = Cps.insertPreset(state.cp, p, rxOnly); });
    paneMsg(t("{0}: {1} channel(s) inserted.", t(p.name), n), n ? 'good' : 'bad');
  });
}

function presetChanged() {
  const p = Cps.PRESETS.find(x => x.id === $('cps-preset').value) || Cps.PRESETS[0];
  $('cps-rxonly').checked = p.rxOnly;
  $('cps-rxonly').disabled = p.id === 'noaa' || p.id === 'marine';
  $('cps-preset-note').textContent = t(p.note);
}

/* --------------------------------------------------------------------------------------- repeater directory */

const repeaters = { rows: null, picked: new Set(), shown: [], loading: false, fromChannels: false, sort: 'name', direction: 1 };
const bandNames = { '2m': '2 m', '70cm': '70 cm' };
const rptShift = row => row.tx ? row.tx - row.rx : null;
const rptColumns = [
  ['name', 'Call sign', row => row.name],
  ['qth', 'Town', row => row.qth || null],
  ['locator', 'Locator', row => row.locator || null],
  ['band', 'Band', row => row.band, row => bandNames[row.band]],
  ['rx', 'RX · MHz', row => row.rx, row => Cps.freqText(row.rx)],
  ['tx', 'TX · MHz', row => row.tx || null, row => row.tx ? Cps.freqText(row.tx) : '–'],
  ['shift', 'Shift · MHz', rptShift, row => {
    const shift = rptShift(row);
    return shift == null ? '–' : (shift < 0 ? '−' : shift > 0 ? '+' : '') + (shift ? Cps.freqText(Math.abs(shift)) : '0.000');
  }],
  ['txTone', 'Transmit tone', row => row.txTone || null, row => row.txTone ? Cps.toneText(row.txTone) : '–'],
  ['toneBurst', '1750 Hz', row => +row.toneBurst, row => row.toneBurst ? t("Yes") : t("No")],
  ['status', 'Station status', row => +row.testing, row => t(row.testing ? "Testing" : "Operational")],
];

function setRepeaterSort(key, direction = key === repeaters.sort ? -repeaters.direction : 1) {
  repeaters.sort = key;
  repeaters.direction = direction;
  renderRepeaterList();
}

function buildRepeatersPane() {
  $('cps-repeaters').innerHTML = `
    <div class="cps-findrow">
      <label class="cps-field cps-rpt-search">${esc(t("Search repeaters"))}
        <input id="rpt-q" type="search" placeholder="${esc(t("Call sign, town, locator or frequency"))}">
      </label>
      <label class="cps-field">${esc(t("Band"))}
        <select id="rpt-band"><option value="all">${esc(t("All bands"))}</option><option value="2m">2 m</option><option value="70cm">70 cm</option></select>
      </label>
      <label id="rpt-mobile-sort" class="cps-field">${esc(t("Sort by"))}
        <select id="rpt-sort">${rptColumns.map(([key, label]) => [1, -1].map(direction =>
          '<option value="' + key + ':' + direction + '">' + esc(t(direction === 1 ? "{0} ↑" : "{0} ↓", t(label))) + '</option>'
        ).join('')).join('')}</select>
      </label>
      <button id="rpt-cancel" type="button" hidden>${esc(t("Back to channels"))}</button>
    </div>
    <p class="small"><a id="rpt-source">Przemienniki.eu</a> <span id="rpt-date"></span></p>
    <p id="rpt-status" class="msg" role="status"></p>
    <button id="rpt-retry" type="button" hidden>${esc(t("Try again"))}</button>
    <div id="rpt-actions" class="cps-toolbar" hidden>
      <label class="ack cps-allbox"><input type="checkbox" id="rpt-all"> ${esc(t("All shown"))}</label>
      <label class="ack cps-allbox"><input type="checkbox" id="rpt-rx"> ${esc(t("Receive only"))}</label>
      <button id="rpt-add" class="cps-btn primary" type="button" disabled>${esc(t("Add selected to channels"))}</button>
      <button id="rpt-channels" class="cps-btn" type="button" hidden>${esc(t("Open channels"))}</button>
    </div>
    <div class="cps-rpt-list" role="region" aria-label="${esc(t("Search results"))}" tabindex="0">
      <table id="rpt-table" class="cps-rpt-table" aria-label="${esc(t("Search results"))}" hidden>
        <thead><tr>
          <th scope="col" aria-label="${esc(t("Selection"))}"></th>
          ${rptColumns.map(([key, label]) => '<th scope="col"><button type="button" class="rpt-sort-button" data-sort="' + key
            + '">' + esc(t(label)) + '<span aria-hidden="true"></span></button></th>').join('')}
        </tr></thead><tbody id="rpt-list"></tbody>
      </table>
    </div>
    <p id="rpt-msg" class="msg" aria-live="polite"></p>`;
  $('rpt-source').href = SOURCE_URL;
  $('rpt-q').addEventListener('input', renderRepeaterList);
  $('rpt-band').addEventListener('change', renderRepeaterList);
  $('rpt-sort').addEventListener('change', e => {
    const [key, direction] = e.target.value.split(':');
    setRepeaterSort(key, +direction);
  });
  for (const button of $('rpt-table').querySelectorAll('[data-sort]')) {
    button.addEventListener('click', () => setRepeaterSort(button.dataset.sort));
  }
  $('rpt-retry').addEventListener('click', loadRepeaters);
  $('rpt-cancel').addEventListener('click', () => {
    repeaters.picked.clear();
    renderRepeaterList();
    showPane('channels');
    $('cps-add-repeater').focus();
  });
  $('rpt-channels').addEventListener('click', () => { showPane('channels'); $('ct-channels').focus(); });
  $('rpt-all').addEventListener('change', () => {
    for (const row of repeaters.shown) {
      if ($('rpt-all').checked) repeaters.picked.add(row); else repeaters.picked.delete(row);
    }
    for (const [i, cb] of [...$('rpt-list').querySelectorAll('input')].entries()) cb.checked = repeaters.picked.has(repeaters.shown[i]);
    showRepeaterSelection();
  });
  $('rpt-list').addEventListener('change', e => {
    if (!(e.target instanceof HTMLInputElement)) return;
    const row = repeaters.shown[+e.target.value];
    if (e.target.checked) repeaters.picked.add(row); else repeaters.picked.delete(row);
    showRepeaterSelection();
  });
  $('rpt-add').addEventListener('click', () => {
    if (state.busy) return;
    const rows = repeaters.rows.filter(row => repeaters.picked.has(row));
    const { full, additions, duplicate } = planRepeaterImport(state.cp, rows, $('rpt-rx').checked);
    if (full) return paneMsg(t("Too few free channel slots. Select fewer repeaters."), 'bad', 'rpt-msg');
    if (additions.length) edit(() => {
      for (const { slot, ch } of additions) Cps.setChannel(state.cp, slot, ch);
      state.sel = new Set(additions.map(({ slot }) => slot));
      state.cur = state.anchor = additions[0].slot;
      state.editorOpen = false;
    });
    repeaters.picked.clear();
    renderRepeaterList();
    const result = t("Added to the draft: {0}. Already present: {1}.", number.format(additions.length), number.format(duplicate));
    if (additions.length && repeaters.fromChannels) {
      showPane('channels');
      const visible = new Set(state.shown.map(row => row.slot));
      if (additions.some(({ slot }) => !visible.has(slot))) clearChannelFilters();
      revealChannel(state.cur);
      $('cps-rows').querySelector(`tr[data-slot="${state.cur}"]`)?.focus();
      paneMsg(result, 'good');
      return;
    }
    if (additions.length) $('rpt-channels').hidden = false;
    paneMsg(result, additions.length ? 'good' : '', 'rpt-msg');
  });
}

function showRepeaterSelection() {
  const count = repeaters.picked.size;
  const shown = repeaters.shown.filter(row => repeaters.picked.has(row)).length;
  const all = $('rpt-all');
  all.checked = shown > 0 && shown === repeaters.shown.length;
  all.indeterminate = shown > 0 && !all.checked;
  all.disabled = !repeaters.shown.length;
  $('rpt-add').disabled = !count || state.busy;
  $('rpt-status').textContent = repeaters.shown.length
    ? t("Results: {0}. Selected: {1}.", number.format(repeaters.shown.length), number.format(count))
    : t("No repeaters match the search.");
}

function renderRepeaterList() {
  if (!repeaters.rows) return;
  const collator = new Intl.Collator(language, { numeric: true, sensitivity: 'base' });
  const [, , sortValue] = rptColumns.find(([key]) => key === repeaters.sort);
  repeaters.shown = findRepeaters(repeaters.rows, $('rpt-q').value, $('rpt-band').value).sort((a, b) => {
    const av = sortValue(a), bv = sortValue(b);
    if (av == null) return bv == null ? 0 : 1;
    if (bv == null) return -1;
    return repeaters.direction * (typeof av === 'number' ? av - bv : collator.compare(av, bv));
  });
  $('rpt-sort').value = repeaters.sort + ':' + repeaters.direction;
  $('rpt-table').hidden = !repeaters.shown.length;
  for (const button of $('rpt-table').querySelectorAll('[data-sort]')) {
    const heading = button.parentElement;
    const active = repeaters.sort === button.dataset.sort;
    if (active) heading.setAttribute('aria-sort', repeaters.direction === 1 ? 'ascending' : 'descending');
    else heading.removeAttribute('aria-sort');
    button.lastElementChild.textContent = active ? (repeaters.direction === 1 ? '↑' : '↓') : '↕';
  }
  $('rpt-list').replaceChildren(...repeaters.shown.map((row, i) => {
    const tr = el('tr'), pick = el('td', 'rpt-pick'), check = el('input', 'cps-cb');
    check.type = 'checkbox';
    check.value = i;
    check.checked = repeaters.picked.has(row);
    check.setAttribute('aria-label', [row.name, row.qth, Cps.freqText(row.rx)].filter(Boolean).join(' · '));
    pick.append(check);
    tr.append(pick);
    for (const [key, label, value, display = value] of rptColumns) {
      const cell = el('td', 'rpt-' + key);
      cell.append(el('span', 'rpt-field-name', t(label)), el('span', 'rpt-field-value', display(row) ?? '–'));
      cell.firstElementChild.setAttribute('aria-hidden', 'true');
      tr.append(cell);
    }
    return tr;
  }));
  showRepeaterSelection();
}

async function loadRepeaters() {
  if (repeaters.rows || repeaters.loading) return;
  repeaters.loading = true;
  $('rpt-retry').hidden = true;
  $('rpt-status').textContent = t("Loading repeaters…");
  try {
    const response = await fetch(new URL('./data/repeaters.json', import.meta.url), { signal: AbortSignal.timeout(10000) });
    if (!response.ok) throw new Error(String(response.status));
    const data = await response.json();
    if (!Array.isArray(data.repeaters) || !data.repeaters.length || !/^\d{4}-\d{2}-\d{2}$/.test(data.date)) throw new Error('Invalid directory');
    repeaters.rows = data.repeaters;
    const date = new Intl.DateTimeFormat(language, { dateStyle: 'medium', timeZone: 'UTC' }).format(new Date(data.date));
    $('rpt-date').textContent = '· ' + t("Data from {0}", date);
    $('rpt-actions').hidden = false;
    renderRepeaterList();
  } catch {
    $('rpt-status').textContent = t("The repeater directory could not be loaded.");
    $('rpt-retry').hidden = false;
  } finally {
    repeaters.loading = false;
  }
}

/* -------------------------------------------------------------------------------------- the channel table */

// Large lists keep only nearby rows in the DOM. Ordinary channel lists stay intact while scrolling.
let rowH = 0, paintedRows, firstPainted, lastPainted, paintedHeight;
let editing = null, editorSource = '';

function openEditor(slot) {
  if (!Cps.getChannel(state.cp, slot)) return;
  state.cur = slot;
  state.editorOpen = true;
  state.sel.clear();
  state.sel.add(slot);
  state.anchor = slot;
  renderChannels();
  $('ce-name')?.focus();
}

function closeEditor() {
  if (desktopChannels.matches) return;
  state.editorOpen = false;
  hideEditor();
}

function selectRow(slot, e, focus = true) {
  if (!Cps.getChannel(state.cp, slot)) return;
  const s = state.sel;
  if (e.shiftKey && state.anchor >= 0) {
    if (!(e.ctrlKey || e.metaKey)) s.clear();
    const from = Math.min(state.anchor, slot), to = Math.max(state.anchor, slot);
    for (const row of state.shown) if (row.ch && row.slot >= from && row.slot <= to) s.add(row.slot);
  } else if (e.ctrlKey || e.metaKey) {
    if (s.has(slot)) s.delete(slot); else s.add(slot);
    state.anchor = slot;
  } else {
    s.clear(); s.add(slot); state.anchor = slot;
  }
  state.cur = slot;
  if (!desktopChannels.matches && state.editorOpen) closeEditor();
  paintSelection();
  syncToolbar();
  if (focus) $('cps-rows')?.querySelector(`tr[data-slot="${slot}"]`)?.focus({ preventScroll: true });
}

function revealChannel(slot) {
  const at = state.shown.findIndex(r => r.slot === slot);
  if (at < 0 || !rowH) return;
  const box = $('cps-tablebox');
  const head = $('cps-table').tHead.getBoundingClientRect().height;
  if (desktopChannels.matches) {
    const top = at * rowH, bottom = top + rowH + head;
    if (top < box.scrollTop) box.scrollTop = top;
    else if (bottom > box.scrollTop + box.clientHeight) box.scrollTop = bottom - box.clientHeight;
  } else {
    const top = box.getBoundingClientRect().top + head + at * rowH;
    const visibleTop = document.querySelector('.top').getBoundingClientRect().bottom + head;
    const visibleBottom = $('cps-bulk').hidden ? innerHeight : $('cps-bulk').getBoundingClientRect().top;
    if (top < visibleTop) window.scrollBy(0, top - visibleTop);
    else if (top + rowH > visibleBottom) window.scrollBy(0, top + rowH - visibleBottom);
  }
  paintRows(false);
}

function moveCursor(slot, e) {
  revealChannel(slot);
  selectRow(slot, e);
}

const offsets = [-760000, -60000, 0, 60000, 760000];
const freqNumber = new Intl.NumberFormat(language, { minimumFractionDigits: 3, maximumFractionDigits: 5 });
const offsetNumber = new Intl.NumberFormat(language, { minimumFractionDigits: 3, maximumFractionDigits: 5, signDisplay: 'exceptZero' });
const stepNumber = new Intl.NumberFormat(language, { signDisplay: 'exceptZero' });

function rxCorrectionOptions(control, selected) {
  for (let n = Cps.RX_CORRECTION_MIN; n <= Cps.RX_CORRECTION_MAX; n++)
    control.add(new Option(stepNumber.format(n), n, false, n === selected));
}

function offsetSelect(ch, slot) {
  const control = el('select', 'cps-offset');
  control.setAttribute('aria-label', t("Offset for channel {0} (MHz)", slot + 1));
  const delta = ch.tx - ch.rx;
  for (const units of new Set([...offsets, delta])) {
    const label = offsetNumber.format(units / 1e5);
    control.add(new Option(label, String(units / 1e5), false, units === delta));
  }
  control.title = offsetNumber.format(delta / 1e5) + ' MHz';
  control.add(new Option(t("Custom offset…"), 'custom'));
  return control;
}

function channelRow({ slot, ch }) {
  const tr = el('tr', 'cps-tr' + (ch ? '' : ' empty') + (state.sel.has(slot) ? ' sel' : '') + (state.cur === slot ? ' cur' : ''));
  tr.dataset.slot = slot;
  tr.tabIndex = -1;
  const grip = el('td', 'c-grip');
  if (ch) {
    const button = el('button', 'cps-grip');
    button.type = 'button';
    button.title = t("Drag channel {0} or choose a number", slot + 1);
    button.setAttribute('aria-label', button.title);
    grip.append(button);
  }
  tr.append(grip);
  const pick = el('td', 'c-select');
  if (ch) {
    const label = el('label', 'cps-cbwrap'), cb = el('input', 'cps-cb');
    cb.type = 'checkbox';
    cb.checked = state.sel.has(slot);
    cb.setAttribute('aria-label', t("Select channel {0}", slot + 1));
    label.append(cb);
    pick.append(label);
  }
  tr.append(pick);
  const zones = ch ? (state.zidx.get(slot) || []).map(i => state.zoneNames[i] || t("Zone {0}", i + 1)).join(', ') : '';
  const cells = [
    ['num', String(slot + 1)], ['nm', ch ? (ch.name || t("(no name)")) : ''],
    ['rx', ch ? freqNumber.format(ch.rx / 1e5) : ''], ['off', ch && !ch.tx ? 'RX' : ''], ['rv', ''],
    ['tx', ch?.tx ? freqNumber.format(ch.tx / 1e5) : ''],
    ['rt', ch && ch.rxTone ? Cps.toneText(ch.rxTone) : ''], ['tt', ch && ch.txTone ? Cps.toneText(ch.txTone) : ''],
    ['pw', ch ? (ch.lowPower ? 'L' : 'H') : ''], ['bw', ch ? (ch.narrow ? 'N' : 'W') : ''],
    ['sc', ch ? (ch.scan ? t("Yes") : t("Skip")) : ''], ['zn', zones],
  ];
  for (const [k, text] of cells) {
    const td = el('td', 'c-' + k, text);
    if (k === 'off' && ch?.tx) td.append(offsetSelect(ch, slot));
    if (k === 'rv' && ch) {
      const control = el('select', 'cps-rx-correction');
      control.setAttribute('aria-label', t("RX volume correction for channel {0}", slot + 1));
      rxCorrectionOptions(control, ch.rxCorrection);
      td.append(control);
    }
    if (k === 'sc' && ch && !ch.scan) td.title = t("Skip in ordinary scan");
    td.dataset.k = k;
    tr.append(td);
  }
  return tr;
}

function padRow(height) {
  const tr = el('tr', 'cps-pad');
  tr.setAttribute('aria-hidden', 'true');
  tr.style.height = height + 'px';
  const td = el('td');
  td.colSpan = $('cps-table').tHead.rows[0].cells.length;
  tr.append(td);
  return tr;
}

function paintRows(force = true) {
  const tb = $('cps-rows'), box = $('cps-tablebox');
  if (!tb || !box) return;
  const rows = state.shown;
  const measured = tb.querySelector('tr.cps-tr')?.getBoundingClientRect().height;
  const h = rowH = measured || rowH || 58;
  let first = 0, last = rows.length;
  if (rows.length >= VIRTUAL_MIN_ROWS) {
    const head = $('cps-table').tHead.getBoundingClientRect().height;
    const rect = box.getBoundingClientRect();
    const headerBottom = document.querySelector('.top').getBoundingClientRect().bottom;
    const height = desktopChannels.matches ? box.clientHeight || 400
      : Math.max(h * 6, Math.min(rect.bottom, innerHeight) - Math.max(rect.top, headerBottom));
    const offset = desktopChannels.matches ? box.scrollTop : Math.max(0, headerBottom - rect.top);
    const top = Math.min(offset, Math.max(0, head + rows.length * h - height));
    first = Math.max(0, Math.floor(top / h) - 4);
    last = Math.min(rows.length, Math.ceil((top + height) / h) + 4);
  }
  if (!force && paintedRows === rows && first === firstPainted && last === lastPainted && h === paintedHeight) {
    box.toggleAttribute('data-scroll-y', box.scrollHeight > box.clientHeight + 1);
    return;
  }
  const frag = document.createDocumentFragment();
  if (first) frag.append(padRow(first * h));
  for (let i = first; i < last; i++) frag.append(channelRow(rows[i]));
  if (last < rows.length) frag.append(padRow((rows.length - last) * h));
  const focusedSlot = document.activeElement?.matches('#cps-rows .cps-tr') ? document.activeElement.dataset.slot : null;
  tb.replaceChildren(frag);
  if (focusedSlot !== null) tb.querySelector(`tr[data-slot="${focusedSlot}"]`)?.focus({ preventScroll: true });
  paintedRows = rows; firstPainted = first; lastPainted = last; paintedHeight = h;
  box.toggleAttribute('data-scroll-y', box.scrollHeight > box.clientHeight + 1);
}

function paintSelection() {
  const tb = $('cps-rows');
  if (!tb) return;
  for (const tr of tb.querySelectorAll('tr.cps-tr')) {
    const slot = +tr.dataset.slot;
    tr.classList.toggle('sel', state.sel.has(slot));
    tr.classList.toggle('cur', state.cur === slot);
    const cb = tr.querySelector('input');
    if (cb) cb.checked = state.sel.has(slot);
  }
}

// A double click on the name, receive or transmit cell edits it there.
function startCellEdit(tr, key) {
  const slot = +tr.dataset.slot, ch = Cps.getChannel(state.cp, slot);
  const td = tr.querySelector(`td[data-k="${key}"]`);
  if (!ch || !td || editing) return;
  const input = el('input', 'cps-cellinput');
  input.type = 'text';
  input.size = 1;   // the cell sets the width, including while editing a single visible row
  if (key === 'rx' || key === 'tx') input.inputMode = 'decimal';
  input.spellcheck = false;
  input.autocomplete = 'off';
  input.setAttribute('aria-label', key === 'off' ? t("Offset for channel {0} (MHz)", slot + 1)
    : key === 'nm' ? t("Name") : key === 'rx' ? t("Receive frequency") : t("Transmit frequency"));
  if (key === 'nm') input.maxLength = 12;
  const initial = key === 'off' ? offsetNumber.format((ch.tx - ch.rx) / 1e5)
    : key === 'nm' ? ch.name : Cps.freqText(key === 'rx' ? ch.rx : ch.tx);
  input.value = initial;
  td.textContent = '';
  td.append(input);
  editing = { input };
  input.focus();
  input.select();
  let done = false;
  const finish = save => {
    if (done) return;
    done = true;
    editing = null;
    const text = input.value;
    if (save && text !== initial) commitCell(slot, key, text); else paintRows();
  };
  input.addEventListener('keydown', e => {
    if (e.key === 'Enter') { e.preventDefault(); finish(true); }
    else if (e.key === 'Escape') { e.preventDefault(); finish(false); }
  });
  input.addEventListener('blur', () => finish(true));
}

function commitCell(slot, key, text) {
  if (state.busy) { paintRows(); return; }
  const old = Cps.getChannel(state.cp, slot);
  if (!old) return;
  let ch = { ...old };
  let problem = '';
  if (key === 'nm') ch.name = text.trim().slice(0, 12);
  else if (key === 'rv') {
    ch.rxCorrection = Number(text);
    if (!/^(?:-[1-7]|[0-7])$/.test(text)) problem = t("RX volume correction must be a whole number from −7 to +7.");
    else if (ch.rxCorrection === old.rxCorrection) return;
  }
  else if (key === 'off') {
    ch = Cps.withOffset(old, text);
    if (!ch || Cps.validateChannel(ch, txLock).errors.length) problem = t("Check the offset and transmit frequency.");
  }
  else {
    const f = Cps.parseFreq(text);
    if (f <= 0) problem = t("Give a frequency, as MHz with a dot: 145.500.");
    else {
      problem = Cps.freqProblem(f) || '';
      if (!problem) {
        if (key === 'rx') {
          ch = Cps.retuneChannel(old, f);
          if (old.tx && ch.tx <= 0) problem = t("Check the offset and transmit frequency.");
        } else ch.tx = f;
        const v = Cps.validateChannel(ch, txLock);
        if (!problem && v.errors.length) problem = v.errors.join(' ');
      }
    }
  }
  if (problem) { paneMsg(problem, 'bad'); paintRows(); return; }
  edit(() => Cps.setChannel(state.cp, slot, ch));
  paneMsg(t("Saved."), 'good');
  if (key === 'off' || key === 'rv')
    $('cps-rows').querySelector(`tr[data-slot="${slot}"] .c-${key} select`)?.focus({ preventScroll: true });
}

function buildSettingsPane() {
  $('f-draft-settings').innerHTML = `
    <p class="small hint">${esc(t("These are the setting bytes this page can confirm from the firmware. Every other byte of the radio's setting block stays exactly as it is."))}</p>
    <form id="cps-set" class="cps-form"></form>
    <p id="cps-pane-msg-set" class="msg" aria-live="polite"></p>`;
  const form = $('cps-set');
  for (const def of Cps.SETTINGS) {
    const l = el('label', 'cps-field');
    l.append(el('span', '', t(def.name)));
    if (def.kind === 'number') {
      const i = el('input');
      i.type = 'number'; i.min = def.min; i.max = def.max; i.dataset.off = def.off;
      i.addEventListener('change', () => putSetting(def, +i.value));
      l.append(i);
    } else {
      const s = el('select');
      s.dataset.off = def.off;
      def.options.forEach((label, i) => s.append(new Option(t(label), i)));
      s.addEventListener('change', () => putSetting(def, +s.value));
      l.append(s);
    }
    form.append(l);
  }
  form.addEventListener('submit', e => e.preventDefault());
}

function putSetting(def, value) {
  if (!Number.isFinite(value)) return;
  edit(() => Cps.setSetting(state.cp, def, value));
  paneMsg(`${t(def.name)}: ${t(Cps.settingText(def, state.cp.settings[def.off]))}`, 'good', 'cps-pane-msg-set');
}

function buildDtmfPane() {
  $('cps-dtmf').innerHTML = `
    <p class="small hint">${esc(t("The codes the radio sends as its own ID (PTT ID), the times between them, and the two code lists. The block's byte 5 is not traced, so it is left as it is."))}</p>
    <form id="cps-ani" class="cps-form">
      <label class="cps-field"><span>${esc(t("Your ID (up to 5 codes)"))}</span><input id="dt-id" maxlength="5" spellcheck="false"></label>
      <label class="cps-check"><input id="dt-pttup" type="checkbox"> ${esc(t("Send the up code at the start"))}</label>
      <label class="cps-check"><input id="dt-pttdown" type="checkbox"> ${esc(t("Send the down code at the end"))}</label>
      <label class="cps-field"><span>${esc(t("Code time"))}</span><select id="dt-code"></select></label>
      <label class="cps-field"><span>${esc(t("Gap time"))}</span><select id="dt-gap"></select></label>
      <label class="cps-field"><span>${esc(t("Separator"))}</span><select id="dt-sep"></select></label>
      <label class="cps-field"><span>${esc(t("Group call"))}</span><select id="dt-group"></select></label>
      <label class="cps-field"><span>${esc(t("Up code (up to 16)"))}</span><input id="dt-up" maxlength="16" spellcheck="false"></label>
      <label class="cps-field"><span>${esc(t("Down code (up to 16)"))}</span><input id="dt-down" maxlength="16" spellcheck="false"></label>
      <div class="actions"><button class="primary" type="submit">${esc(t("Save"))}</button></div>
    </form>
    <p id="cps-pane-msg-dtmf" class="msg" aria-live="polite"></p>`;
  const code = $('dt-code'), gap = $('dt-gap');
  Cps.DTMF_TIMES.forEach((t, i) => { code.append(new Option(t, i)); gap.append(new Option(t, i)); });
  Cps.SEPARATORS.forEach((t, i) => $('dt-sep').append(new Option(t, i)));
  Cps.GROUP_CODES.forEach((label, i) => $('dt-group').append(new Option(t(label), i)));
  $('cps-ani').addEventListener('submit', e => {
    e.preventDefault();
    const allowed = /^[0-9A-D*#]*$/;
    const id = $('dt-id').value.trim().toUpperCase();
    const up = $('dt-up').value.trim().toUpperCase();
    const down = $('dt-down').value.trim().toUpperCase();
    for (const [what, s] of [['ID', id], [t("up code"), up], [t("down code"), down]]) {
      if (!allowed.test(s)) return paneMsg(t("The {0} uses 0-9, A-D, * and # only.", what), 'bad', 'cps-pane-msg-dtmf');
    }
    edit(() => {
      const ani = { ...Cps.decodeAni(state.cp.dtmf), id, up, down, pttUp: $('dt-pttup').checked,
        pttDown: $('dt-pttdown').checked, codeTime: +code.value, gapTime: +gap.value,
        separator: +$('dt-sep').value, group: +$('dt-group').value };
      state.cp.dtmf.set(Cps.encodeAni(ani, state.cp.dtmf));
    });
    paneMsg(t("Saved."), 'good', 'cps-pane-msg-dtmf');
  });
}

function buildVfoPane() {
  const group = (title, fields) => '<fieldset class="cps-vfo-group"><legend>' + esc(t(title)) + '</legend>'
    + '<div class="cps-vfo-fields">' + fields + '</div></fieldset>';
  const fields = side => `
    <section class="cps-vfo-card" aria-labelledby="vfo-${side}-title">
      <header class="cps-vfo-head">
        <h3 id="vfo-${side}-title">VFO ${side}</h3>
        <div class="cps-vfo-readouts">
          <div><span>RX</span><output id="vfo-${side}-rx-preview" for="vfo-${side}-freq"></output></div>
          <div><span>TX</span><output id="vfo-${side}-tx-preview" for="vfo-${side}-freq vfo-${side}-shift vfo-${side}-off"></output></div>
        </div>
      </header>
      ${group("Reception", `
        <label class="cps-field"><span>${esc(t("Frequency (MHz)"))}</span><input id="vfo-${side}-freq" inputmode="decimal"></label>
        <label class="cps-field"><span>${esc(t("Receive tone"))}</span><select id="vfo-${side}-rt"></select></label>
        <label class="cps-field"><span>${esc(t("Squelch"))}</span><select id="vfo-${side}-sql"></select></label>`)}
      ${group("Transmission", `
        <label class="cps-field"><span>${esc(t("Shift"))}</span><select id="vfo-${side}-shift">
          <option value="0">${esc(t("Simplex"))}</option><option value="1">+</option><option value="-1">−</option></select></label>
        <label class="cps-field"><span>${esc(t("Offset (MHz)"))}</span><input id="vfo-${side}-off" inputmode="decimal"></label>
        <label class="cps-field"><span>${esc(t("Transmit tone"))}</span><select id="vfo-${side}-tt"></select></label>
        <label class="cps-field"><span>${esc(t("Power"))}</span><select id="vfo-${side}-power">
          <option value="0">${esc(t("High"))}</option><option value="1">${esc(t("Low"))}</option></select></label>`)}
      ${group("Tuning", `
        <label class="cps-field"><span>${esc(t("Bandwidth"))}</span><select id="vfo-${side}-bw">
          <option value="0">${esc(t("Wide"))}</option><option value="1">${esc(t("Narrow"))}</option></select></label>
        <label class="cps-field"><span>${esc(t("Step"))}</span><select id="vfo-${side}-step"></select></label>`)}
    </section>`;
  $('cps-vfo').innerHTML = `
    <h2 class="tools-pane-title">${esc(t("VFO settings"))}</h2>
    <p class="small hint">${esc(t("Save these changes to your working copy. Use Write to radio to send them to the radio."))}</p>
    <form id="cps-vfos">
      <div class="cps-vfo-grid">${fields('A')}${fields('B')}</div>
      <div class="actions"><button class="primary" type="submit">${esc(t("Apply to working copy"))}</button></div>
    </form>
    <p id="cps-pane-msg-vfo" class="msg" aria-live="polite"></p>`;
  for (const side of ['A', 'B']) {
    const rt = $(`vfo-${side}-rt`), tt = $(`vfo-${side}-tt`);
    for (const o of Cps.toneOptions()) { rt.append(new Option(t(o.label), o.value)); tt.append(new Option(t(o.label), o.value)); }
    Cps.STEPS.forEach((s, i) => $(`vfo-${side}-step`).append(new Option((s / 100).toFixed(2) + ' kHz', i)));
    for (let i = 0; i <= 9; i++) $(`vfo-${side}-sql`).append(new Option(String(i), i));
    $(`vfo-${side}-sql`).append(new Option(t("Not set"), 0xFF));
    for (const field of ['freq', 'shift', 'off']) {
      $(`vfo-${side}-${field}`).addEventListener('input', () => updateVfoPreview(side));
    }
  }
  $('cps-vfos').addEventListener('submit', e => {
    e.preventDefault();
    const v = {};
    for (const side of ['A', 'B']) {
      const freq = Cps.parseFreq($(`vfo-${side}-freq`).value);
      if (freq <= 0) return paneMsg(t("VFO {0}: give a frequency.", side), 'bad', 'cps-pane-msg-vfo');
      const p = Cps.freqProblem(freq);
      if (p) return paneMsg(t("VFO {0}: {1}.", side, p), 'bad', 'cps-pane-msg-vfo');
      v[side] = {
        freq,
        offset: Math.max(0, Cps.parseFreq($(`vfo-${side}-off`).value) || 0),
        shift: +$(`vfo-${side}-shift`).value,
        rxTone: +$(`vfo-${side}-rt`).value,
        txTone: +$(`vfo-${side}-tt`).value,
        power: +$(`vfo-${side}-power`).value,
        narrow: $(`vfo-${side}-bw`).value === '1',
        step: +$(`vfo-${side}-step`).value,
        squelch: +$(`vfo-${side}-sql`).value,
      };
    }
    edit(() => {
      state.cp.vfo.set(Cps.encodeVfo(state.cp.vfo.subarray(0, 32), v.A), 0);
      state.cp.vfo.set(Cps.encodeVfo(state.cp.vfo.subarray(32, 64), v.B), 32);
    });
    paneMsg(t("Saved."), 'good', 'cps-pane-msg-vfo');
  });
}

function updateVfoPreview(side) {
  const receive = Cps.parseFreq($(`vfo-${side}-freq`).value);
  const direction = +$(`vfo-${side}-shift`).value;
  const offset = $(`vfo-${side}-off`);
  const magnitude = Cps.parseFreq(offset.value);
  const transmit = direction ? receive + direction * magnitude : receive;
  const display = freq => freq > 0 && !Cps.freqProblem(freq) ? Cps.freqText(freq) + ' MHz' : '–';
  offset.disabled = !direction;
  $(`vfo-${side}-rx-preview`).value = display(receive);
  $(`vfo-${side}-tx-preview`).value = receive > 0 && (!direction || magnitude >= 0) ? display(transmit) : '–';
}

function buildFilePane() {
  $('cps-file').innerHTML = `
    <h2 class="tools-pane-title">${esc(t("Backup and restore"))}</h2>
    <div class="cps-file-grid">
      <section class="cps-file-card">
        <h3>${esc(t("Radio backups"))}</h3>
        <p class="small" id="f-backup-help">${esc(t("Save channels, zones, VFOs, settings, the startup picture, fonts and available add-ons in one file."))}</p>
        <div class="actions">
          <button id="f-backup-radio" class="primary" type="button" aria-describedby="f-backup-help" disabled>${esc(t("Back up the radio"))}</button>
          <button id="f-open" type="button">${esc(t("Open backup"))}</button>
        </div>
      </section>
      <section class="cps-file-card">
        <h3>${esc(t("Channel list"))}</h3>
        <p class="small">${esc(t("Exchange the channel list as a CSV file or print it."))}</p>
        <div class="actions">
          <button id="f-csv-in" type="button">${esc(t("Import CSV"))}</button>
          <button id="f-csv-out" type="button">${esc(t("Export CSV"))}</button>
          <button id="f-print" type="button">${esc(t("Print"))}</button>
        </div>
      </section>
      <section class="cps-file-card">
        <h3>${esc(t("Working copy"))}</h3>
        <p class="small" id="f-where"></p>
        <div class="actions">
          <button id="f-save" type="button">${esc(t("Save working copy"))}</button>
          <button id="f-revert" type="button">${esc(t("Discard changes"))}</button>
        </div>
      </section>
    </div>
    <section id="f-restore-card" class="cps-file-card cps-draft-settings" aria-labelledby="f-restore-title" hidden>
      <h3 id="f-restore-title">${esc(t("Restore to the connected radio"))}</h3>
      <p class="small" id="f-restore-summary"></p>
      <p class="small" id="f-restore-missing"></p>
      <label class="ack"><input type="checkbox" id="f-restore-addons" checked> ${esc(t("Restore supported add-ons"))}</label>
      <label class="ack"><input type="checkbox" id="f-restore-safety" checked> ${esc(t("Back up the target radio before restoring"))}</label>
      <div class="actions">
        <button id="f-restore" type="button" class="primary" disabled>${esc(t("Restore backup"))}</button>
        <button id="f-close-restore" type="button">${esc(t("Close backup"))}</button>
      </div>
    </section>
    <p class="small cps-backup-scope">${esc(t("The radio keeps its firmware, calibration and pairings. Custom colour palettes and private add-on data require separate export from the add-on if it offers one."))}</p>
    <details class="cps-file-card cps-draft-settings">
      <summary>${esc(t("Basic settings in the working copy"))}</summary>
      <div id="f-draft-settings"></div>
    </details>
    <input id="f-csv-file" type="file" accept=".csv,text/csv" hidden>
    <input id="f-json-file" type="file" accept=".json,.uv5r-backup,application/json" hidden>
    <p id="cps-pane-msg-file" class="msg" aria-live="polite"></p>`;
  $('f-backup-radio').addEventListener('click', backupRadio);
  $('f-restore').addEventListener('click', restoreRadio);
  $('f-close-restore').addEventListener('click', () => showPortableFile(null));
  $('f-csv-in').addEventListener('click', () => $('f-csv-file').click());
  $('f-json-file').addEventListener('change', async () => {
    const f = $('f-json-file').files[0];
    if (!f || state.busy) return;
    try {
      if (f.size > MAX_BACKUP_SIZE) throw new Error(t("The backup file is too large."));
      const data = JSON.parse(await f.text());
      if (data.format === PORTABLE_FORMAT) {
        const archive = unpackRadioBackup(data);
        showPane('file');
        showPortableFile({ archive, name: f.name });
        paneMsg(t("Opened {0}.", f.name), 'good', 'cps-pane-msg-file');
      } else {
        const cp = Cps.fromBackup(data);
        openCodeplug(cp, f.name);
        showPortableFile(null);
        paneMsg(t("Opened {0}.", f.name), 'good', 'cps-pane-msg-file');
      }
    } catch (e) {
      msg(t("That file was not opened: ") + t(e.message), 'bad');
    }
    $('f-json-file').value = '';
  });
  $('f-open').addEventListener('click', () => $('f-json-file').click());
  $('f-csv-file').addEventListener('change', async () => {
    const f = $('f-csv-file').files[0];
    if (!f) return;
    try {
      const rows = Cps.channelsFromCsv(await f.text());
      if (!rows.length) throw new Error(t("no channel rows in it"));
      let placed = 0, moved = 0;
      snapshot();
      ({ placed, moved } = Cps.applyCsv(state.cp, rows));
      state.ready = true;
      changed();
      msg(t("{0} channel(s) imported{1}.", placed, moved ? ', ' + moved + t(" to the first free places") : ''), 'good');
    } catch (e) {
      msg(t("That file was not imported: ") + e.message, 'bad');
    }
    $('f-csv-file').value = '';
  });
  $('f-csv-out').addEventListener('click', () => {
    download(`uv5r-mini-${stamp()}.csv`, Cps.csvFromCodeplug(state.cp), 'text/csv');
    paneMsg(t("Saved a CSV of the used channels."), 'good', 'cps-pane-msg-file');
  });
  $('f-save').addEventListener('click', () => {
    download(`uv5r-mini-${stamp()}.json`, JSON.stringify(Cps.toBackup(state.cp, dirty() ? 'unsaved' : 'radio'), null, 1));
    paneMsg(t("Saved a backup of all five areas."), 'good', 'cps-pane-msg-file');
  });
  $('f-print').addEventListener('click', printList);
  $('f-revert').addEventListener('click', () => {
    if (!state.base) return paneMsg(t("There is nothing to go back to yet: read the radio or open a file."), 'bad', 'cps-pane-msg-file');
    if (!confirm(t("Throw away your changes and go back to what the radio had?"))) return;
    state.cp = Cps.cloneCodeplug(state.base);
    state.sel.clear();
    state.cur = -1;
    changed();
    paneMsg(t("Back to what was read."), 'good', 'cps-pane-msg-file');
  });
}

function wireBar() {
  const has = androidProgrammer || !!(navigator.serial || navigator.bluetooth);
  $('cps-noserial').hidden = has;
  $('cps-open').title = t("Open file");
  $('cps-read').title = t("Read from radio");
  const writeOptions = $('cps-write-options');
  document.addEventListener('click', e => { if (!writeOptions.contains(e.target)) writeOptions.open = false; });
  writeOptions.addEventListener('keydown', e => {
    if (e.key !== 'Escape' || !writeOptions.open) return;
    writeOptions.open = false;
    writeOptions.querySelector('summary').focus();
  });
  $('cps-open').addEventListener('click', () => $('cps-open-dialog').showModal());
  $('cps-open-backup').addEventListener('click', () => $('f-open').click());
  $('cps-open-csv').addEventListener('click', () => $('f-csv-in').click());
  $('cps-read').addEventListener('click', () => readRadio());
  $('cps-write').addEventListener('click', writeRadio);
  if (!has) $('cps-read').hidden = $('cps-write').hidden = $('cps-write-options').hidden = true;
}

/* ---------------------------------------------------------------------------------------------------- render */

function visibleRows() {
  if (!state.cp) return [];
  const q = state.q.trim().toLowerCase().replace(',', '.');
  let inZone = null;
  if (state.zone !== 'all') {
    const index = Cps.zoneIndex(state.cp);
    inZone = state.zone === 'none' ? s => !index.has(s) : s => (index.get(s) || []).includes(+state.zone);
  }
  const out = [];
  for (let i = 0; i < Cps.CHANNEL_COUNT; i++) {
    const ch = Cps.getChannel(state.cp, i);
    if (inZone && !(ch && inZone(i))) continue;
    if (state.used === 'used' && !ch) continue;
    if (state.used === 'empty' && ch) continue;
    if (ch) {
      if (q && !(ch.name.toLowerCase().includes(q) || Cps.freqText(ch.rx).includes(q) || String(i + 1) === q)) continue;
      if (state.band !== 'all' && bandOf(ch.rx) !== state.band) continue;
      if (state.scan !== 'all' && (state.scan === 'on') !== ch.scan) continue;
    } else if (q) continue;
    out.push({ slot: i, ch });
  }
  return out;
}

function render() {
  if (!state.cp) {
    state.cp = Cps.blankCodeplug();
  }
  renderBar();
  $('cps-memory').textContent = t("{0} of {1} memories", Cps.channelList(state.cp).length, Cps.CHANNEL_COUNT);
  if (state.pane === 'channels') renderChannels();
  else if (state.pane === 'repeaters') loadRepeaters();
  else if (state.pane === 'zones') renderZones();
  else if (state.pane === 'dtmf') renderDtmf();
  else if (state.pane === 'vfo') renderVfo();
  else if (state.pane === 'file') { renderFile(); renderSettings(); }
}

function renderBar() {
  if (!$('cps-write')) return;
  const cable = linkState() !== 'none';
  $('cps-open').disabled = state.busy;
  $('cps-read').disabled = !cable || state.busy;
  const backup = $('f-backup-radio');
  if (backup) backup.disabled = !cable || state.busy;
  const restore = $('f-restore');
  if ($('f-open')) $('f-open').disabled = $('f-close-restore').disabled = state.busy;
  if (restore) restore.disabled = !cable || state.busy || !portableFile;
  $('cps-write').disabled = !cable || state.busy || !state.cp || !state.ready || needsTargetRead;
  $('cps-write-options').hidden = !cable;
  if (!cable) $('cps-write-options').open = false;
  $('cps-write').title = needsTargetRead ? t("Read the newly connected radio or open a file to write.") : !state.ready ? t("Read the radio or open a file first")
    : !cable ? t("Connect the cable at the top first") : t("Write to radio");
  const note = $('cps-link');
  if (!note) return;
  note.textContent = state.busy ? t("The cable is busy.")
    : linkState() === 'none' ? t("Connect at the top.")
    : linkState() === 'bluetooth' ? t("Bluetooth link. Slower than a cable.")
    : t("Cable link.");
  note.className = 'msg';
  note.hidden = !state.busy && linkState() === 'none';   // the top bar says so
}

// The list's zone filter: one entry a zone, and whether a channel is in none.
function refreshZoneFilter() {
  const sel = $('cps-zone');
  if (!sel) return;
  const zones = Cps.zonesOf(state.cp);
  const sig = zones.map(z => z.name).join('|');
  if (sel.dataset.sig !== sig) {
    sel.dataset.sig = sig;
    sel.textContent = '';
    sel.append(new Option(t("All zones"), 'all'));
    zones.forEach((z, i) => sel.append(new Option(z.name || t("Zone {0}", i + 1), String(i))));
    sel.append(new Option(t("Not in a zone"), 'none'));
  }
  if (![...sel.options].some(o => o.value === state.zone)) state.zone = 'all';
  sel.value = state.zone;
}

function renderFilteredChannels() {
  $('cps-tablebox').scrollTop = 0;
  render();
}

function clearChannelFilters() {
  $('cps-q').value = state.q = '';
  for (const k of ['used', 'band', 'scan', 'zone']) $('cps-' + k).value = state[k] = k === 'used' ? 'used' : 'all';
  renderFilteredChannels();
}

function renderChannels() {
  if (!$('cps-rows')) return;
  refreshZoneFilter();
  state.zidx = Cps.zoneIndex(state.cp);
  state.zoneNames = Cps.zonesOf(state.cp).map(z => z.name);
  state.shown = visibleRows();
  if (!Cps.getChannel(state.cp, state.cur))
    state.cur = desktopChannels.matches ? state.shown.find(row => row.ch)?.slot ?? -1 : -1;
  paintRows();
  syncToolbar();
}

function syncToolbar() {
  if (!$('cps-count')) return;
  const rows = state.shown;
  const total = Cps.channelList(state.cp).length;
  const shown = rows.filter(r => r.ch).length;
  const slots = selectedSlots();
  $('selection-actions').hidden = !slots.length;
  $('cps-empty').hidden = !!rows.length;
  if (!rows.length) {
    $('empty-title').textContent = total ? t("No matching channels") : t("Your channel list is empty");
    $('empty-description').textContent = total ? t("Try another name or clear the filters.")
      : t("Read the radio, open a backup or add repeaters from the directory.");
    $('empty-action').textContent = total ? t("Clear filters") : t("Browse repeaters");
  }
  $('cps-filter').classList.toggle('filtered', state.used !== 'used' || [state.band, state.zone, state.scan].some(k => k !== 'all'));
  $('cps-count').textContent = t("{0} shown of {1} used", shown, total);
  const shownSelected = rows.filter(r => r.ch && state.sel.has(r.slot)).length;
  $('cps-all').checked = shown > 0 && shownSelected === shown;
  $('cps-all').indeterminate = shownSelected > 0 && shownSelected < shown;

  const cur = currentSlot();
  $('cps-edit').disabled = cur < 0;
  $('cps-dup').disabled = cur < 0;
  $('cps-del').disabled = !slots.length;
  $('cps-up').disabled = !slots.length || slots[0] === 0;
  $('cps-down').disabled = !slots.length || slots.at(-1) === Cps.CHANNEL_COUNT - 1;
  $('cps-move').disabled = !slots.length;
  $('cps-undo').disabled = !state.undo.length;
  $('cps-redo').disabled = !state.redo.length;
  renderBulk(slots.length);
  if (state.cur >= 0 && (desktopChannels.matches || state.editorOpen)) renderEditor();
  else hideEditor();
}

function hideEditor() {
  const box = $('cps-editor');
  if (box) { box.hidden = true; box.dataset.slot = ''; }
  $('cps-inspector-empty').hidden = false;
  const backdrop = $('cps-backdrop');
  if (backdrop) backdrop.hidden = true;
  editorSource = '';
}

function editorSnapshot(slot, ch, zones) {
  return JSON.stringify([slot, [...ch.raw], zones.map(z => [z.name, z.members.includes(slot)])]);
}

function editorFrequencies(ch) {
  $('ce-rx').value = Cps.freqText(ch.rx);
  $('ce-tx').value = Cps.freqText(ch.tx);
  $('ce-shift').value = !ch.tx ? 'off' : ch.tx === ch.rx ? '0' : ch.tx > ch.rx ? '1' : '-1';
  $('ce-off').value = ch.tx ? Cps.freqText(Math.abs(ch.tx - ch.rx)) : '';
  for (const id of ['ce-rx', 'ce-tx', 'ce-shift', 'ce-off']) $(id).removeAttribute('aria-invalid');
}

function renderEditor() {
  const box = $('cps-editor');
  if (!box) return;
  const slot = state.cur;
  const ch = Cps.getChannel(state.cp, slot);
  if (!ch) { hideEditor(); return; }
  box.hidden = false;
  $('cps-inspector-empty').hidden = true;
  const backdrop = $('cps-backdrop');
  backdrop.hidden = desktopChannels.matches;
  const zones = Cps.zonesOf(state.cp);
  const source = editorSnapshot(slot, ch, zones);
  // Filters and selection-only redraws leave unfinished edits in the inspector.
  if (source === editorSource) return;
  editorSource = source;
  if (box.dataset.slot !== String(slot)) {
    box.dataset.slot = String(slot);
    box.innerHTML = `
      <div class="cps-edit-head">
        <h3>${esc(t("Channel {0}", slot + 1))}</h3>
        <button id="ce-close" type="button">${esc(t("Close"))}</button>
      </div>
      <div class="cps-editor-tabs" role="group" aria-label="${esc(t("Channel details"))}">
        <button type="button" data-editor-section="channel">${esc(t("Channel"))}</button>
        <button type="button" data-editor-section="tones">${esc(t("Tones"))}</button>
        <button type="button" data-editor-section="options">${esc(t("Options"))}</button>
        <button type="button" data-editor-section="advanced">${esc(t("More"))}</button>
      </div>
      <div class="cps-grid">
        <div class="cps-editor-section" data-editor-section="channel">
        <label class="cps-field"><span>${esc(t("Name (12)"))}</span><input id="ce-name" maxlength="12" spellcheck="false"></label>
        <label class="cps-field"><span>${esc(t("Receive (MHz)"))}</span><input id="ce-rx" inputmode="decimal" autocomplete="off"></label>
        <label class="cps-field"><span>${esc(t("Transmit (MHz)"))}</span><input id="ce-tx" inputmode="decimal" autocomplete="off"></label>
        <label class="cps-field"><span>${esc(t("Shift"))}</span><select id="ce-shift">
          <option value="0">${esc(t("Simplex"))}</option><option value="1">+</option><option value="-1">-</option>
          <option value="off">${esc(t("Receive only"))}</option></select></label>
        <label class="cps-field"><span>${esc(t("Offset (MHz)"))}</span><input id="ce-off" inputmode="decimal" autocomplete="off"></label>
        </div>
        <div class="cps-editor-section" data-editor-section="tones">
        <label class="cps-field"><span>${esc(t("Receive tone"))}</span><select id="ce-rt"></select></label>
        <label class="cps-field"><span>${esc(t("RX volume correction"))}</span><select id="ce-rv" aria-describedby="ce-rv-help"></select>
          <small id="ce-rv-help">${esc(t("Added to the radio's receive volume in steps. At 0, the channel uses the standard volume."))}</small></label>
        <label class="cps-field"><span>${esc(t("Transmit tone"))}</span><select id="ce-tt"></select></label>
        </div>
        <div class="cps-editor-section" data-editor-section="options">
        <label class="cps-field"><span>${esc(t("Power"))}</span><select id="ce-power">
          <option value="0">${esc(t("High"))}</option><option value="1">${esc(t("Low"))}</option></select></label>
        <label class="cps-field"><span>${esc(t("Bandwidth"))}</span><select id="ce-bw">
          <option value="0">${esc(t("Wide"))}</option><option value="1">${esc(t("Narrow"))}</option></select></label>
        <label class="cps-field"><span>PTT ID</span><select id="ce-ptt"></select></label>
        <label class="cps-check"><input id="ce-scan" type="checkbox"> ${esc(t("Skip in ordinary scan"))}</label>
        <fieldset id="ce-zones" class="cps-zpick" hidden><legend>${esc(t("Zones"))}</legend></fieldset>
        </div>
        <div class="cps-editor-section" data-editor-section="advanced">
        <details class="cps-more"><summary>${esc(t("More of the channel record"))}</summary>
          <label class="cps-field"><span>${esc(t("Modulation"))}</span><select id="ce-mod"></select></label>
          <label class="cps-field"><span>${esc(t("Step"))}</span><select id="ce-step"></select></label>
          <label class="cps-field"><span>${esc(t("Squelch"))}</span><select id="ce-sql" aria-describedby="ce-sql-help"></select></label>
          <p class="small" id="ce-sql-help">${esc(t("Use VFO keeps the side's current squelch. At 0, the speaker stays open even without a signal."))}</p>
        </details>
        </div>
      </div>
      <p id="ce-msg" class="msg" aria-live="polite"></p>
      <div class="actions">
        <button id="ce-copy" type="button">${esc(t("Copy as CSV"))}</button>
        <button id="ce-dup" type="button">${esc(t("Duplicate"))}</button>
        <button id="ce-del" type="button">${esc(t("Delete"))}</button>
      </div>`;
    const editorTabs = [...box.querySelectorAll('.cps-editor-tabs button')];
    const editorSections = [...box.querySelectorAll('.cps-editor-section')];
    function selectSection(section) {
      box.dataset.section = section;
      for (const tab of editorTabs) tab.setAttribute('aria-pressed', String(tab.dataset.editorSection === section));
      for (const group of editorSections) group.toggleAttribute('data-current', group.dataset.editorSection === section);
      box.querySelector('.cps-grid').scrollTop = 0;
    }
    for (const tab of editorTabs) tab.addEventListener('click', () => selectSection(tab.dataset.editorSection));
    selectSection(box.dataset.section || 'channel');
    box.querySelector('.cps-more').open = desktopChannels.matches;
    const rt = $('ce-rt'), tt = $('ce-tt');
    for (const o of Cps.toneOptions()) { rt.append(new Option(t(o.label), o.value)); tt.append(new Option(t(o.label), o.value)); }
    Cps.MODULATION.forEach((m, i) => $('ce-mod').append(new Option(m, i)));
    $('ce-step').append(new Option(t("Use VFO"), Cps.CHANNEL_USE_VFO));
    Cps.STEPS.forEach((s, i) => $('ce-step').append(new Option((s / 100).toFixed(2) + ' kHz', i)));
    $('ce-sql').append(new Option(t("Use VFO"), Cps.CHANNEL_USE_VFO), new Option(t("0 · Squelch off"), 0));
    for (let i = 1; i <= 9; i++) $('ce-sql').append(new Option(String(i), i));
    rxCorrectionOptions($('ce-rv'), 0);
    Cps.PTT_ID.forEach((label, i) => $('ce-ptt').append(new Option(t(label), i)));

    $('ce-close').addEventListener('click', closeEditor);
    $('ce-copy').addEventListener('click', () => copyChannel(state.cur));
    $('ce-dup').addEventListener('click', () => duplicateChannel(state.cur));
    $('ce-del').addEventListener('click', () => deleteChannels([state.cur]));
    let nameEdit = {};
    $('ce-name').addEventListener('focus', () => { nameEdit = {}; });
    $('ce-name').addEventListener('input', e => {
      if (!e.isComposing) applyEditorChange(slot, e.target, nameEdit);
    });
    box.onchange = e => applyEditorChange(slot, e.target);
    box.onkeydown = e => {
      if (e.key !== 'Enter' || e.isComposing || !e.target.matches('input:not([type="checkbox"])')) return;
      e.preventDefault();
      applyEditorChange(slot, e.target);
    };
  }
  // the values, from the working copy
  $('ce-name').value = ch.name;
  $('ce-name').removeAttribute('aria-invalid');
  editorFrequencies(ch);
  $('ce-rt').value = ch.rxTone;
  $('ce-tt').value = ch.txTone;
  $('ce-power').value = ch.lowPower ? '1' : '0';
  $('ce-bw').value = ch.narrow ? '1' : '0';
  $('ce-scan').checked = !ch.scan;
  $('ce-ptt').value = ch.pttId;
  $('ce-mod').value = ch.mod;
  $('ce-step').value = ch.step;
  $('ce-sql').value = ch.squelch;
  $('ce-rv').value = ch.rxCorrection;
  const sig = JSON.stringify(zones.map(z => z.name));
  const zbox = $('ce-zones');
  zbox.hidden = !zones.length;
  if (zbox.dataset.sig !== sig) {
    zbox.dataset.sig = sig;
    zbox.textContent = '';
    zbox.append(el('legend', '', t("Zones")));
    zones.forEach((z, i) => {
      const l = el('label', 'cps-check');
      const cb = el('input');
      cb.type = 'checkbox';
      cb.dataset.zone = i;
      l.append(cb, document.createTextNode(z.name));
      zbox.append(l);
    });
  }
  for (const cb of zbox.querySelectorAll('input[data-zone]')) {
    const z = zones[+cb.dataset.zone];
    cb.checked = !!z && z.members.includes(slot);
  }
  paneMsg(t("Changes apply to the working copy."), '', 'ce-msg');
}

function editFromInspector(slot, apply, group) {
  const update = () => {
    apply();
    // Keep focus and any unfinished values in the other fields during a table refresh.
    editorSource = editorSnapshot(slot, Cps.getChannel(state.cp, slot), Cps.zonesOf(state.cp));
  };
  if (group?.undo && group.undo === state.undo.at(-1)) {
    update();
    changed();
  } else {
    edit(update);
    if (group) group.undo = state.undo.at(-1);
  }
}

const editorFields = {
  'ce-rt': 'rxTone', 'ce-tt': 'txTone', 'ce-ptt': 'pttId', 'ce-rv': 'rxCorrection',
  'ce-mod': 'mod', 'ce-step': 'step', 'ce-sql': 'squelch', 'ce-power': 'lowPower', 'ce-bw': 'narrow',
};

function editorError(field, text) {
  field.setAttribute('aria-invalid', 'true');
  paneMsg(text, 'bad', 'ce-msg');
}

function applyEditorChange(slot, field, group) {
  const box = $('cps-editor');
  // Removing a focused field while switching channels can still dispatch its change event.
  if (slot !== state.cur || box.dataset.slot !== String(slot) || !box.contains(field)) return;
  const old = Cps.getChannel(state.cp, slot);
  if (!old) return;
  if (state.busy) {
    editorSource = '';
    renderEditor();
    return paneMsg(t("The radio link is busy. Try again when the transfer finishes."), 'bad', 'ce-msg');
  }
  if (field.hasAttribute('data-zone')) {
    const zone = Number(field.dataset.zone);
    if (Cps.zonesOf(state.cp)[zone]?.members.includes(slot) === field.checked) return;
    editFromInspector(slot, () => Cps.setZoneMember(state.cp, zone, slot, field.checked));
    return paneMsg(t("Updated in the working copy."), 'good', 'ce-msg');
  }
  const id = field.id;
  const frequency = ['ce-rx', 'ce-tx', 'ce-shift', 'ce-off'].includes(id);
  let ch = { ...old };
  if (id === 'ce-name') ch.name = field.value.trim().slice(0, 12);
  else if (id === 'ce-scan') ch.scan = !field.checked;
  else if (Object.hasOwn(editorFields, id)) {
    const key = editorFields[id];
    ch[key] = id === 'ce-power' || id === 'ce-bw' ? field.value === '1' : Number(field.value);
    if (ch[key] !== old[key] && ['mod', 'step', 'squelch'].includes(key)) ch.hasExt = true;
  } else if (frequency) {
    if (id === 'ce-rx') {
      const rx = Cps.parseFreq(field.value);
      if (Cps.freqProblem(rx)) return editorError(field, t("Enter a valid receive frequency in MHz."));
      ch = Cps.retuneChannel(old, rx);
      if (old.tx && Cps.freqProblem(ch.tx)) return editorError(field, t("Check the offset and transmit frequency."));
    } else if (id === 'ce-tx') {
      const tx = Cps.parseFreq(field.value);
      if ((old.tx || tx !== 0) && Cps.freqProblem(tx)) return editorError(field, t("Enter a valid transmit frequency in MHz."));
      ch.tx = tx;
    } else {
      const shift = $('ce-shift').value;
      const offset = Cps.parseFreq($('ce-off').value);
      if (id === 'ce-off' && offset !== 0 && (shift === 'off' || shift === '0'))
        return editorError(field, t("Choose a positive or negative shift for this offset."));
      if (shift === 'off') ch.tx = 0;
      else if (shift === '0') ch.tx = old.rx;
      else {
        if (offset < 0 || !$('ce-off').value.trim()) return editorError($('ce-off'), t("Enter an offset in MHz."));
        ch.tx = old.rx + Number(shift) * offset;
        if (Cps.freqProblem(ch.tx)) return editorError(field, t("Check the offset and transmit frequency."));
      }
    }
  } else return;

  const v = Cps.validateChannel(ch, txLock);
  if (v.errors.length) return editorError(field, v.errors.map(error => t(error)).join(' '));
  field.removeAttribute('aria-invalid');
  if (frequency) editorFrequencies(ch);
  if (id === 'ce-name' && !group) field.value = ch.name;
  if (Object.keys(ch).some(key => ch[key] !== old[key]))
    editFromInspector(slot, () => Cps.setChannel(state.cp, slot, ch), group);
  const feedback = v.warnings.length ? v.warnings.join(' ') : t("Updated in the working copy.");
  if (!group || $('ce-msg').textContent !== feedback)
    paneMsg(feedback, v.warnings.length ? 'warn' : 'good', 'ce-msg');
}

async function copyChannel(slot) {
  const ch = Cps.getChannel(state.cp, slot);
  if (!ch) return;
  try {
    await navigator.clipboard.writeText(Cps.csvFromCodeplug(state.cp, [slot]));
    if (state.cur === slot) paneMsg(t("Channel copied as CSV."), 'good', 'ce-msg');
  } catch {
    if (state.cur === slot) paneMsg(t("Could not copy the channel to the clipboard."), 'bad', 'ce-msg');
  }
}

function duplicateChannel(slot) {
  if (slot < 0) return paneMsg(t("Pick one channel first."), 'bad');
  const ch = Cps.getChannel(state.cp, slot);
  const at = Cps.firstFreeSlot(state.cp);
  if (!ch) return paneMsg(t("That place is empty."), 'bad');
  if (at < 0) return paneMsg(t("All 999 places are taken."), 'bad');
  edit(() => Cps.setChannel(state.cp, at, { ...ch, name: (ch.name + ' 2').slice(0, 12) }));
  paneMsg(t("Copied to {0}.", at + 1), 'good');
  openEditor(at);
}

function deleteSelected() { deleteChannels(selectedSlots()); }

function deleteChannels(slots) {
  if (!slots.length) return paneMsg(t("Pick a channel first."), 'bad');
  if (!confirm(t("Delete {0} channel(s)?", slots.length))) return;
  edit(() => {
    for (const slot of slots) {
      Cps.clearChannel(state.cp, slot);
      state.sel.delete(slot);
    }
    if (slots.includes(state.anchor)) state.anchor = -1;
    if (slots.includes(state.cur)) {
      state.cur = -1;
      state.editorOpen = false;
    }
  });
  paneMsg(t("{0} channel(s) deleted.", slots.length), 'good');
}

// Capture on the viewport, since virtual rows are replaced while scrolling.
function bindChannelDrag() {
  const box = $('cps-tablebox');
  let drag = null, frame = 0;
  function clearMark() {
    box.querySelector('.drop-above, .drop-below')?.classList.remove('drop-above', 'drop-below');
  }
  function mark() {
    clearMark();
    const row = document.elementFromPoint(drag.x, drag.y)?.closest('tr.cps-tr');
    drag.before = null;
    if (!row || !box.contains(row)) return;
    const rect = row.getBoundingClientRect();
    const below = drag.y >= rect.top + rect.height / 2;
    row.classList.add(below ? 'drop-below' : 'drop-above');
    drag.before = Number(row.dataset.slot) + Number(below);
  }
  function scroll() {
    const rect = box.getBoundingClientRect();
    const y = drag.y;
    if (y >= rect.top && y <= rect.bottom && drag.x >= rect.left && drag.x <= rect.right) {
      const header = desktopChannels.matches ? rect.top : Math.max(rect.top, document.querySelector('.top').getBoundingClientRect().bottom);
      const top = header + $('cps-table').tHead.offsetHeight;
      const bottom = desktopChannels.matches ? rect.bottom : Math.min(rect.bottom, innerHeight);
      const speed = y < top + 28 ? -8 : y > bottom - 28 ? 8 : 0;
      if (speed && desktopChannels.matches) box.scrollTop += speed;
      else if (speed) window.scrollBy(0, speed);
    }
    mark();
    frame = requestAnimationFrame(scroll);
  }
  function stop() {
    cancelAnimationFrame(frame);
    clearMark();
    box.classList.remove('dragging');
    drag = null;
  }
  function choose(slot) {
    if (!state.sel.has(slot)) selectRow(slot, {}, false);
  }
  box.addEventListener('pointerdown', e => {
    const grip = e.target.closest('.cps-grip');
    if (!grip || state.busy || drag || !e.isPrimary || e.button !== 0) return;
    drag = { id: e.pointerId, slot: +grip.closest('tr').dataset.slot, x: e.clientX, y: e.clientY };
    box.setPointerCapture(e.pointerId);
  });
  box.addEventListener('pointermove', e => {
    if (e.pointerId !== drag?.id) return;
    if (!drag.active) {
      if (Math.hypot(e.clientX - drag.x, e.clientY - drag.y) < 5) return;
      drag.active = true;
      box.classList.add('dragging');
      frame = requestAnimationFrame(scroll);
    }
    drag.x = e.clientX;
    drag.y = e.clientY;
  });
  box.addEventListener('pointerup', e => {
    if (e.pointerId !== drag?.id) return;
    drag.x = e.clientX;
    drag.y = e.clientY;
    mark();
    const { slot, active, before } = drag;
    stop();
    if (state.busy || !state.visible) return;
    if (active && before !== null) { choose(slot); moveSelected({ before }); }
    else if (!active && before !== null) { choose(slot); $('cps-move').click(); }
  });
  box.addEventListener('click', e => {
    if (e.detail !== 0 || !e.target.closest('.cps-grip') || state.busy) return;
    choose(+e.target.closest('tr').dataset.slot);
    $('cps-move').click();
  });
  box.addEventListener('lostpointercapture', e => { if (e.pointerId === drag?.id) stop(); });
  window.addEventListener('blur', stop);
  document.addEventListener('keydown', e => {
    if (drag && e.key === 'Escape') { e.preventDefault(); stop(); }
  });
}

function moveSelected(options) {
  if (state.busy) return;
  const next = Cps.cloneCodeplug(state.cp);
  const to = Cps.reorderChannels(next, selectedSlots(), options);
  if (!to) return;
  edit(() => {
    state.cp = next;
    state.sel = new Set(to);
    state.cur = state.anchor = to[0];
    state.editorOpen = false;
  });
  revealChannel(to[0]);
  paneMsg(t("First selected channel is now at {0}.", to[0] + 1), 'good');
}

/* ---------------------------------------------------------------------------------------------------- zones */

// One edit of the zone table: the list is read, changed and written back, so the CRC is always the table's own.
function zonesEdit(fn) {
  snapshot();
  const list = Cps.zonesOf(state.cp);
  fn(list);
  Cps.setZones(state.cp, list);
  changed();
}

function buildZonesPane() {
  $('cps-zones').innerHTML = `
    <p id="z-damaged" class="note" hidden>${esc(t("The zone table in this copy does not check out, so the radio would ignore it. Any change here writes a new table."))}</p>
    <div id="z-overview">
      <div class="zone-toolbar">
        <p id="z-count" class="small"></p>
        <button id="z-add" class="primary" type="button">${esc(t("Add zone"))}</button>
      </div>
      <p id="cps-pane-msg-zone" class="msg" aria-live="polite"></p>
      <ul id="z-list" class="cps-zlist"></ul>
      <details class="zone-compatibility">
        <summary>${esc(t("Zone compatibility"))}</summary>
        <p class="small">${esc(t("Zones require firmware with zone support. Update the radio on the Updates page if needed. The zone table uses the same layout as MM9PDY's firmware."))}</p>
      </details>
    </div>
    <section id="z-editor" aria-labelledby="z-head" hidden></section>`;
  $('z-add').addEventListener('click', addZone);
  $('z-list').addEventListener('click', e => {
    const b = e.target.closest('button');
    if (!b || b.disabled) return;
    const i = +b.dataset.z;
    if (b.dataset.a === 'open') {
      state.zoneSel = i;
      render();
      $('z-head').focus();
    }
    else if (b.dataset.a === 'up') moveZone(i, -1);
    else if (b.dataset.a === 'down') moveZone(i, 1);
    else if (b.dataset.a === 'del') deleteZone(i);
  });
}

function addZone() {
  const zones = Cps.zonesOf(state.cp);
  if (zones.length >= Cps.ZONE_MAX) {
    return paneMsg(t("The table holds {0} zones.", Cps.ZONE_MAX), 'bad', 'cps-pane-msg-zone');
  }
  let n = zones.length + 1, name = t("ZONE {0}", n);
  while (zones.some(z => z.name === name)) { n++; name = t("ZONE {0}", n); }
  zonesEdit(list => { list.push({ name, members: [] }); state.zoneSel = list.length - 1; });
  $('z-name').focus();
  $('z-name').select();
  paneMsg(t("Added {0}. Tick the channels it holds.", name), 'good', 'z-msg');
}

function moveZone(i, dir) {
  const zones = Cps.zonesOf(state.cp), to = i + dir;
  if (to < 0 || to >= zones.length) return;
  zonesEdit(list => { [list[i], list[to]] = [list[to], list[i]]; });
  const action = $('z-list').querySelector(`[data-z="${to}"][data-a="${dir < 0 ? 'up' : 'down'}"]`);
  if (action && !action.disabled) action.focus();
  else focusZone(to);
}

function focusZone(i) {
  ($('z-list').querySelector(`.z-open[data-z="${i}"]`) || $('z-add')).focus();
}

function deleteZone(i) {
  const z = Cps.zonesOf(state.cp)[i];
  if (!z) return;
  if (!confirm(t("Delete the zone {0}? The channels stay where they are.", z.name))) return;
  zonesEdit(list => { list.splice(i, 1); state.zoneSel = -1; });
  paneMsg(t("Deleted {0}.", z.name), 'good', 'cps-pane-msg-zone');
  focusZone(Math.min(i, Cps.zonesOf(state.cp).length - 1));
}

function renameZone() {
  const i = state.zoneSel, input = $('z-name'), name = input.value.trim();
  const problem = Cps.zoneNameProblem(name);
  if (problem) {
    input.setAttribute('aria-invalid', 'true');
    input.focus();
    return paneMsg(t("That name will not do: ") + t(problem) + '.', 'bad', 'z-msg');
  }
  input.value = name;
  input.removeAttribute('aria-invalid');
  const z = Cps.zonesOf(state.cp)[i];
  if (!z) return;
  if (z.name === name) return paneMsg(t("The name is already that."), '', 'z-msg');
  zonesEdit(list => { list[i].name = name; });
  paneMsg(t("Renamed."), 'good', 'z-msg');
}

// The filled channels the zone editor lists, after its search box.
function zoneChannelRows() {
  const q = state.zq.trim().toLowerCase();
  const out = [];
  for (let s = 0; s < Cps.CHANNEL_COUNT && out.length < ROW_LIMIT; s++) {
    const ch = Cps.getChannel(state.cp, s);
    if (!ch) continue;
    if (q && !(ch.name.toLowerCase().includes(q) || Cps.freqText(ch.rx).includes(q) || String(s + 1) === q)) continue;
    out.push({ slot: s, ch });
  }
  return out;
}

function toggleZoneMember(slot) {
  const i = state.zoneSel;
  const z = Cps.zonesOf(state.cp)[i];
  if (!z) return;
  const on = !z.members.includes(slot);
  edit(() => Cps.setZoneMember(state.cp, i, slot, on));
}

// Add or remove every channel the search box shows, in one write of the table.
function zoneShown(on) {
  const i = state.zoneSel;
  if (!Cps.zonesOf(state.cp)[i]) return;
  const slots = zoneChannelRows().map(r => r.slot);
  if (!slots.length) return paneMsg(t("No channel is shown."), 'bad', 'z-channel-msg');
  edit(() => {
    const list = Cps.zonesOf(state.cp), members = new Set(list[i].members);
    for (const s of slots) { if (on) members.add(s); else members.delete(s); }
    list[i] = { ...list[i], members: [...members] };
    Cps.setZones(state.cp, list);
  });
  paneMsg(t(on ? "Channels added: {0}." : "Channels removed: {0}.", number.format(slots.length)), 'good', 'z-channel-msg');
}

function renderZones() {
  if (!$('z-list')) return;
  const { zones, damaged } = Cps.decodeZones(state.cp.zones);
  $('z-count').textContent = t("{0} of {1} zones", zones.length, Cps.ZONE_MAX);
  $('z-add').disabled = zones.length >= Cps.ZONE_MAX;
  $('z-damaged').hidden = !damaged;
  if (state.zoneSel >= zones.length) state.zoneSel = -1;
  $('z-overview').hidden = state.zoneSel >= 0;
  renderZoneEditor(zones);
  if (state.zoneSel >= 0) return;
  const list = $('z-list');
  list.textContent = '';
  if (!zones.length) list.append(el('li', 'small', t("No zones in this copy.")));
  zones.forEach((z, i) => {
    const li = el('li', 'cps-zrow');
    const open = el('button', 'z-open');
    open.type = 'button';
    open.dataset.a = 'open';
    open.dataset.z = i;
    open.setAttribute('aria-controls', 'z-editor');
    open.append(el('span', 'z-name', z.name));
    open.append(el('span', 'z-n', z.members.length ? t("Channels: {0}", number.format(z.members.length))
      : t("No channels: the radio does not offer a zone with none.")));
    const acts = el('div', 'z-acts');
    const mk = (a, text, off) => {
      const b = el('button', '', text);
      b.type = 'button';
      b.dataset.a = a;
      b.dataset.z = i;
      b.disabled = off;
      b.setAttribute('aria-label', t("{0} the zone {1}", text, z.name));
      return b;
    };
    acts.append(mk('up', t("Up"), i === 0), mk('down', t("Down"), i === zones.length - 1), mk('del', t("Delete"), false));
    li.append(open, acts);
    list.append(li);
  });
}

function renderZoneEditor(zones) {
  const box = $('z-editor');
  if (!box) return;
  const i = state.zoneSel, z = zones[i];
  if (!z) { box.hidden = true; box.dataset.z = ''; return; }
  box.hidden = false;
  if (box.dataset.z !== String(i)) {
    box.dataset.z = String(i);
    box.innerHTML = `
      <button id="z-close" class="zone-back" type="button">${esc(t("Back to zones"))}</button>
      <h2 id="z-head" tabindex="-1"></h2>
      <form class="zone-name-form">
        <label class="cps-field"><span>${esc(t("Name (12)"))}</span><input id="z-name" maxlength="12" spellcheck="false" aria-describedby="z-msg"></label>
        <button type="submit">${esc(t("Rename"))}</button>
      </form>
      <p id="z-msg" class="msg" aria-live="polite"></p>
      <div class="zone-channel-header">
        <h3>${esc(t("Channels"))}</h3>
        <p id="z-in" class="small" aria-live="polite"></p>
      </div>
      <div class="zone-toolbar zone-search">
        <label class="cps-field"><span>${esc(t("Find a channel"))}</span>
          <input id="z-q" type="search" placeholder="${esc(t("Name, number or frequency"))}"></label>
        <div class="zone-actions">
          <button id="z-addall" type="button">${esc(t("Add shown"))}</button>
          <button id="z-remall" type="button">${esc(t("Remove shown"))}</button>
        </div>
      </div>
      <p id="z-channel-msg" class="msg" aria-live="polite"></p>
      <ul id="z-channels" class="cps-zch"></ul>`;
    $('z-close').addEventListener('click', () => {
      const previous = state.zoneSel;
      state.zoneSel = -1;
      render();
      focusZone(previous);
    });
    box.querySelector('form').addEventListener('submit', e => {
      e.preventDefault();
      renameZone();
    });
    $('z-name').addEventListener('input', e => {
      e.target.removeAttribute('aria-invalid');
      paneMsg('', '', 'z-msg');
    });
    $('z-q').addEventListener('input', () => { state.zq = $('z-q').value; renderZoneChannels(Cps.zonesOf(state.cp)[state.zoneSel]); });
    $('z-addall').addEventListener('click', () => zoneShown(true));
    $('z-remall').addEventListener('click', () => zoneShown(false));
    $('z-channels').addEventListener('change', e => {
      const cb = e.target.closest('input.cps-cb');
      if (cb) toggleZoneMember(+cb.dataset.slot);
    });
    $('z-q').value = state.zq;
  }
  $('z-head').textContent = z.name || t("Zone {0}", i + 1);
  const name = $('z-name');
  if (name.value === name.defaultValue) name.value = z.name;
  name.defaultValue = z.name;
  renderZoneChannels(z);
}

function renderZoneChannels(z) {
  const rows = zoneChannelRows(), inz = new Set(z.members), ul = $('z-channels');
  const focused = ul.contains(document.activeElement) ? document.activeElement.dataset.slot : undefined;
  const contents = document.createDocumentFragment();
  for (const { slot, ch } of rows) {
    const li = el('li', 'zone-channel');
    const wrap = el('label', 'zone-channel-row');
    const cb = el('input', 'cps-cb');
    cb.type = 'checkbox';
    cb.dataset.slot = slot;
    cb.checked = inz.has(slot);
    wrap.append(cb, el('span', 'cps-n', String(slot + 1)), el('span', 'zone-channel-name', ch.name || t("(no name)")),
      el('span', 'cps-fq', Cps.freqText(ch.rx)));
    li.append(wrap);
    contents.append(li);
  }
  if (!rows.length) contents.append(el('li', 'small', t("No channel matches.")));
  ul.replaceChildren(contents);
  $('z-addall').disabled = $('z-remall').disabled = !rows.length;
  $('z-in').textContent = t("{0} channel(s) in this zone.", number.format(z.members.length))
    + (rows.length >= ROW_LIMIT ? t(" Only the first {0} are listed: narrow the search.", ROW_LIMIT) : '');
  if (focused !== undefined) ul.querySelector(`[data-slot="${focused}"]`)?.focus({ preventScroll: true });
}

// Add or remove the selection in a zone, from the channel list's bulk bar.
function zoneSelection(on) {
  const z = +$('cb-zone').value;
  const zones = Cps.zonesOf(state.cp);
  if (!zones[z]) return paneMsg(t("Add a zone first, on the Zones tab."), 'bad', 'cb-msg');
  const slots = selectedSlots().filter(s => Cps.getChannel(state.cp, s));
  if (!slots.length) return paneMsg(t("Pick a channel that is there."), 'bad', 'cb-msg');
  edit(() => {
    const list = Cps.zonesOf(state.cp), members = new Set(list[z].members);
    for (const s of slots) { if (on) members.add(s); else members.delete(s); }
    list[z] = { ...list[z], members: [...members] };
    Cps.setZones(state.cp, list);
  });
  paneMsg(t("{0} channel(s) {1} {2}.", slots.length, on ? t("added to") : t("removed from"), zones[z].name), 'good', 'cb-msg');
}

function renderBulk(count) {
  const box = $('cps-bulk');
  const dialog = $('cps-bulk-dialog'), counter = $('cps-bulk-count');
  box.hidden = !count;
  const label = count ? t("{0} selected", number.format(count)) : '';
  if (counter.textContent !== label) counter.textContent = label;
  if (!count) {
    const wasOpen = dialog.open;
    dialog.close();
    dialog.replaceChildren();
    if (wasOpen) $('cps-all').focus({ preventScroll: true });
    return;
  }
  if (!dialog.firstElementChild) {
    dialog.innerHTML = `
      <div class="cps-edit-head">
        <h3 id="cps-bulk-title">${esc(t("Bulk edit"))}</h3>
        <button id="cb-close" type="button" autofocus>${esc(t("Close"))}</button>
      </div>
      <p id="cb-count" class="small"></p>
      <div class="cps-grid">
        <label class="cps-field"><span>${esc(t("Power"))}</span><select id="cb-power">
          <option value="">${esc(t("Keep"))}</option><option value="0">${esc(t("High"))}</option><option value="1">${esc(t("Low"))}</option></select></label>
        <label class="cps-field"><span>${esc(t("Bandwidth"))}</span><select id="cb-bw">
          <option value="">${esc(t("Keep"))}</option><option value="0">${esc(t("Wide"))}</option><option value="1">${esc(t("Narrow"))}</option></select></label>
        <label class="cps-field"><span>${esc(t("Receive tone"))}</span><select id="cb-rt"></select></label>
        <label class="cps-field"><span>${esc(t("Transmit tone"))}</span><select id="cb-tt"></select></label>
        <label class="cps-field"><span>${esc(t("Scan"))}</span><select id="cb-scan">
          <option value="">${esc(t("Keep"))}</option><option value="1">${esc(t("In the scan"))}</option><option value="0">${esc(t("Not in the scan"))}</option></select></label>
        <label class="cps-field"><span>${esc(t("Step"))}</span><select id="cb-step"></select></label>
        <label class="cps-field"><span>${esc(t("RX volume correction"))}</span><select id="cb-rv"><option value="">${esc(t("Keep"))}</option></select></label>
        <label class="cps-field"><span>${esc(t("Zone"))}</span><select id="cb-zone"></select></label>
      </div>
      <div class="actions">
        <button id="cb-apply" type="button" class="primary">${esc(t("Apply"))}</button>
        <button id="cb-zadd" type="button">${esc(t("Add to zone"))}</button>
        <button id="cb-zrem" type="button">${esc(t("Remove from zone"))}</button>
        <button id="cb-sortf" type="button">${esc(t("Sort frequency"))}</button>
        <button id="cb-sortn" type="button">${esc(t("Sort name"))}</button>
        <button id="cb-del" type="button">${esc(t("Delete"))}</button>
      </div>
      <p id="cb-msg" class="msg" aria-live="polite"></p>`;
    $('cb-close').addEventListener('click', () => dialog.close());
    for (const sel of ['cb-rt', 'cb-tt', 'cb-step']) $(sel).append(new Option(t("Keep"), ''));
    for (const o of Cps.toneOptions()) { $('cb-rt').append(new Option(t(o.label), o.value)); $('cb-tt').append(new Option(t(o.label), o.value)); }
    Cps.STEPS.forEach((s, i) => $('cb-step').append(new Option((s / 100).toFixed(2) + ' kHz', i)));
    rxCorrectionOptions($('cb-rv'));
    $('cb-apply').addEventListener('click', () => {
      const power = $('cb-power').value, bw = $('cb-bw').value, rt = $('cb-rt').value, tt = $('cb-tt').value;
      const scan = $('cb-scan').value, step = $('cb-step').value, correction = $('cb-rv').value;
      const list = selectedSlots();
      edit(() => {
        for (const slot of list) {
          const ch = Cps.getChannel(state.cp, slot);
          if (!ch) continue;
          if (power !== '') ch.lowPower = power === '1';
          if (bw !== '') ch.narrow = bw === '1';
          if (rt !== '') ch.rxTone = +rt;
          if (tt !== '') ch.txTone = +tt;
          if (scan !== '') ch.scan = scan === '1';
          if (step !== '') { ch.step = +step; ch.hasExt = true; }
          if (correction !== '') ch.rxCorrection = +correction;
          Cps.setChannel(state.cp, slot, ch);
        }
      });
      paneMsg(t("{0} channel(s) changed.", list.length), 'good', 'cb-msg');
    });
    $('cb-sortf').addEventListener('click', () => {
      const list = selectedSlots();
      edit(() => Cps.sortSlots(state.cp, list, 'freq'));
      paneMsg(t("Sorted by frequency."), 'good', 'cb-msg');
    });
    $('cb-sortn').addEventListener('click', () => {
      const list = selectedSlots();
      edit(() => Cps.sortSlots(state.cp, list, 'name'));
      paneMsg(t("Sorted by name."), 'good', 'cb-msg');
    });
    $('cb-zadd').addEventListener('click', () => zoneSelection(true));
    $('cb-zrem').addEventListener('click', () => zoneSelection(false));
    $('cb-del').addEventListener('click', deleteSelected);
  }
  const zsel = $('cb-zone');
  if (zsel) {
    const zones = Cps.zonesOf(state.cp), keep = zsel.value;
    zsel.textContent = '';
    if (!zones.length) zsel.append(new Option(t("No zones"), ''));
    zones.forEach((z, i) => zsel.append(new Option(z.name || t("Zone {0}", i + 1), String(i))));
    if ([...zsel.options].some(o => o.value === keep)) zsel.value = keep;
    $('cb-zadd').disabled = $('cb-zrem').disabled = !zones.length;
  }
  $('cb-count').textContent = label;
}

function renderSettings() {
  const form = $('cps-set');
  if (!form) return;
  for (const def of Cps.SETTINGS) {
    const ctl = form.querySelector(`[data-off="${def.off}"]`);
    if (!ctl) continue;
    if (def.kind === 'number') ctl.value = state.cp.settings[def.off];
    else {
      const v = state.cp.settings[def.off];
      if (v < def.options.length) {
        ctl.value = v;
        ctl.querySelector('option[value="keep"]')?.remove();
      } else {
        if (!ctl.querySelector('option[value="keep"]')) ctl.prepend(new Option(t("Unknown ({0})", v), 'keep'));
        ctl.value = 'keep';
      }
    }
  }
}

function renderDtmf() {
  if (!$('dt-id')) return;
  const a = Cps.decodeAni(state.cp.dtmf);
  $('dt-id').value = a.id;
  $('dt-pttup').checked = a.pttUp;
  $('dt-pttdown').checked = a.pttDown;
  $('dt-code').value = a.codeTime;
  $('dt-gap').value = a.gapTime;
  $('dt-sep').value = a.separator;
  $('dt-group').value = a.group;
  $('dt-up').value = a.up;
  $('dt-down').value = a.down;
}

function renderVfo() {
  if (!$('vfo-A-freq')) return;
  for (const [side, off] of [['A', 0], ['B', 32]]) {
    const v = Cps.decodeVfo(state.cp.vfo.subarray(off, off + 32));
    $(`vfo-${side}-freq`).value = v ? Cps.freqText(v.freq) : '';
    $(`vfo-${side}-shift`).value = String(v ? v.shift : 0);
    $(`vfo-${side}-off`).value = v && v.offset ? Cps.freqText(v.offset) : '';
    $(`vfo-${side}-rt`).value = v ? v.rxTone : 0;
    $(`vfo-${side}-tt`).value = v ? v.txTone : 0;
    $(`vfo-${side}-power`).value = String(v ? v.power : 0);
    $(`vfo-${side}-bw`).value = v && v.narrow ? '1' : '0';
    $(`vfo-${side}-step`).value = String(v ? v.step : 4);
    $(`vfo-${side}-sql`).value = String(v ? v.squelch : 0xFF);
    updateVfoPreview(side);
  }
}

function renderFile() {
  if (!$('f-where')) return;
  const where = state.fromRadio ? t("This copy was read from a radio")
    : state.base ? t("This copy came from a file") : t("This copy is a draft this browser kept");
  const n = Cps.channelList(state.cp).length;
  $('f-where').textContent = t("{0}, {1} channel(s).", where, n) +
    (dirty() ? t(" It has changes the radio or the file does not.") : '') +
    (state.restoredAt ? t(" Kept from {0}.", new Date(state.restoredAt).toLocaleString()) : '');
}

/* ------------------------------------------------------------------------------------------------ the cable */

// The page owns the one connection (remote.js). The CPS borrows the cable's raw bytes for a read or a write, and
// remote.js takes them back after it, also after an error or a cancel. No port is opened or closed here.
let port = null;

export function usePort(p) { port = p; renderBar(); }
export function linkChanged() { renderBar(); }
export function requireTargetRead() {
  needsTargetRead = true;
  txLock = null;
  try { localStorage.removeItem(LOCK_KEY); } catch { /* private window */ }
  saveWork();
  renderBar();
}

// The radio's TX lock and region, read with the codeplug. The last one read is kept, so that files edited with no
// radio attached are checked against it too.
const LOCK_KEY = 'cps-txlock';
let txLock = null;
try { txLock = JSON.parse(localStorage.getItem(LOCK_KEY)); } catch { /* */ }

async function readLock(raw) {
  txLock = await Cps.readTxLock(raw);
  try { localStorage.setItem(LOCK_KEY, JSON.stringify(txLock)); } catch { /* */ }
}

function linkState() { return port ? port.state() : 'none'; }
function flash(t) { msg(t); }

async function readFresh(link, onProgress, operation = 'read') {
  if (onProgress) return Cps.readCodeplug(link, { progress: onProgress });
  flash(t("Reading…"));
  const progress = $('cps-prog');
  progress.value = 0;
  progress.hidden = false;
  return Cps.readCodeplug(link, { progress: p => {
    progress.value = p;
    port.progress(operation, 'reading', t('Reading radio data…'), p);
  } });
}

function resetSession() {
  state.sel.clear();
  state.anchor = -1;
  state.cur = -1;
  state.editorOpen = false;
  state.zoneSel = -1;
  state.zq = '';
  hideEditor();
}

function mergeRadioChanges(fresh) {
  if (!state.fromRadio || !state.base) return state.cp;
  return Cps.rebaseDraft(state.base, state.cp, fresh);
}

function rebaseHistory(fresh) {
  if (!state.fromRadio || !state.base) return;
  for (const entry of [...state.undo, ...state.redo]) entry.cp = Cps.rebaseDraft(state.base, entry.cp, fresh);
}

async function readRadio({ keepDraft = false, onStatus, onProgress } = {}) {
  const report = (text, kind) => {
    msg(text, kind);
    if (onStatus) onStatus(text, kind);
    else port?.progress('read', kind === 'good' ? 'good' : 'bad', text);
  };
  if (state.busy) return report(t("The radio link is busy. Try again when the transfer finishes."), 'bad');
  if (linkState() === 'none') return report(t("Connect at the top."), 'bad');
  state.busy = true;
  renderBar();
  let raw = null;
  if (!onProgress) port.progress('read', 'reading');
  try {
    raw = await port.borrow();
    const fresh = await readFresh(raw, onProgress);
    await readLock(raw);
    const draft = dirty() && !Cps.sameCodeplug(state.cp, fresh);
    const activeFile = state.ready && state.base && !state.fromRadio;
    const keep = keepDraft ? draft || activeFile || state.editorOpen
      : draft && !confirm(t("Replace your local changes with the data from the radio?"));
    if (needsTargetRead && keep) return report(t("The working copy was kept. Read the new radio or open a file before writing."), 'warn');
    needsTargetRead = false;
    if (keep) {
      const merged = mergeRadioChanges(fresh);
      rebaseHistory(fresh);
      state.cp = merged;
    }
    state.base = Cps.cloneCodeplug(fresh);
    state.ready = true;
    state.fromRadio = !keep || !activeFile;
    state.restoredDraft = false;
    if (keep) {
      changed();
      report(t("Radio data read. Your local working copy was kept."), 'good');
      return;
    }
    state.cp = fresh;
    resetSession();
    state.undo.length = state.redo.length = 0;
    changed();
    report(t("Read {0} channel(s). Nothing was written.", Cps.channelList(fresh).length), 'good');
  } catch (e) {
    report(transferProblem(e, 'Could not read the radio data. Check the connection and try again.'), 'bad');
  } finally {
    if (raw) { try { await Cps.end(raw); } catch { /* */ } }
    await port?.release();
    state.busy = false;
    $('cps-prog').hidden = true;
    renderBar();
  }
}

export const readOnConnect = (onStatus, onProgress) => readRadio({ keepDraft: true, onStatus, onProgress });

function showPortableFile(file) {
  portableFile = file;
  $('f-restore-card').hidden = !file;
  if (file) {
    const { archive, name } = file;
    const available = archive.apps.filter(app => app.data);
    const missing = archive.apps.filter(app => !app.data);
    $('f-restore-summary').textContent = t(
      "{0} · {1} channels · {2} fonts · startup picture {3} · {4}/{5} add-on files",
      name, number.format(Cps.channelList(archive.cp).length), number.format(archive.fonts?.slots.filter(Boolean).length || 0),
      t(archive.picture ? "included" : "unavailable"), number.format(available.length), number.format(archive.apps.length));
    $('f-restore-missing').textContent = missing.length ? t("Add-ons listed without a matching file · {0}", missing.map(app => app.name).join(', ')) : '';
    $('f-restore-addons').checked = true;
    $('f-restore-addons').disabled = !available.length;
  }
  renderBar();
}

async function portableAction(operation, action) {
  if (state.busy || linkState() === 'none') return;
  let writing = false;
  state.busy = true;
  renderBar();
  const report = (stage, progress = 0) => {
    port.progress(operation, 'reading', t(stage), progress);
    paneMsg(t(stage), '', 'cps-pane-msg-file');
  };
  paneMsg('', '', 'cps-pane-msg-file');
  report('Preparing the radio backup…');
  try {
    const result = await port.portable((link, rawSession) => action(link, rawSession, report, () => { writing = true; }));
    if (!result) { port.progress(operation, 'idle'); paneMsg('', '', 'cps-pane-msg-file'); return; }
    port.progress(operation, result.kind === 'warn' ? 'idle' : 'good', result.text);
    paneMsg(result.text, result.kind || 'good', 'cps-pane-msg-file');
    msg(result.text, result.kind || 'good');
  } catch (e) {
    const prefix = writing ? "Restore stopped. Some data may already have changed."
      : operation === 'write' ? "Restore could not start." : "The backup could not be saved.";
    const text = t(prefix)
      + ' ' + transferProblem(e, 'Check the radio connection and try again.');
    port.progress(operation, 'bad', text);
    paneMsg(text, 'bad', 'cps-pane-msg-file');
    msg(text, 'bad');
  } finally {
    state.busy = false;
    renderBar();
  }
}

async function snapshotRadio(link, rawSession, report, { info, conf }) {
  const { settings } = await readExtendedSettings(link, conf);
  const memory = await rawSession(async raw => {
    try {
      const cp = await Cps.readCodeplug(raw, { progress: p => report('Reading radio data…', p) });
      return { cp, records: await readPortableRecords(raw) };
    } finally { await Cps.end(raw); }
  });
  const media = await readBackupMedia(link, conf, report);
  report('Checking add-on files…');
  const apps = await backupAddons(BACKUP_BASE, info);
  return { info, ...memory, ...media, settings, apps };
}

async function savePortable(snapshot, prefix = 'uv5r-mini') {
  const archive = packRadioBackup(snapshot);
  unpackRadioBackup(archive);
  const filename = `${prefix}-${stamp()}.uv5r-backup`;
  await downloadFile(filename, new Blob([JSON.stringify(archive)], { type: 'application/json' }));
  return filename;
}

function backupRadio() {
  return portableAction('read', async (link, rawSession, report) => {
    const radio = await inspectRadio(link);
    const snapshot = await snapshotRadio(link, rawSession, report, radio);
    const filename = await savePortable(snapshot);
    const missing = snapshot.apps.filter(app => !app.data);
    return { text: t("Radio backup is ready. File {0}.", filename) + (missing.length
      ? ' ' + t("Add-ons listed without a matching file · {0}", missing.map(app => app.name).join(', ')) : '') };
  });
}

function restoreRadio() {
  const source = portableFile?.archive;
  if (!source) return;
  const keepBackup = $('f-restore-safety').checked, includeApps = $('f-restore-addons').checked;
  return portableAction('write', async (link, rawSession, report, beginWrite) => {
    const target = await inspectRadio(link);
    if (!target.conf.save) throw new Error(t("This firmware does not save settings."));
    const appPlan = planBackupAddons(source, target.info, includeApps);
    const currentSettings = await readExtendedSettings(link, target.conf);
    const settingPlan = await planExtendedSettings(link, source.settings, currentSettings);
    const skipped = [...appPlan.skipped, ...settingPlan.skipped];
    if (source.picture && !target.conf.boot) skipped.push(t("Startup picture"));
    if (source.fonts && !target.conf.font) skipped.push(t("Fonts"));
    const question = [
      t("Replace channels, zones and user settings in the connected radio with this backup?"),
      t("Target · {0}. Add-ons to install · {1}.", target.info.kind === 1 ? 'NRF' : 'NRFB', number.format(appPlan.mods.length)),
      skipped.length ? t("Items that cannot be restored · {0}", skipped.join(', ')) : '',
    ].filter(Boolean).join('\n\n');
    if (!confirm(question)) return null;
    const before = keepBackup ? await snapshotRadio(link, rawSession, report, target) : await readBackupMedia(link, target.conf, report);
    if (keepBackup) await savePortable(before, 'uv5r-mini-before-restore');
    await port.verifyTarget(link);
    beginWrite();
    await writeExtendedSettings(link, settingPlan.put, () => report('Restoring user settings…'));
    report('Restoring channels and radio preferences…');
    await rawSession(async raw => {
      try {
        const fresh = await Cps.readCodeplug(raw, { progress: p => report('Checking the target radio…', p) });
        const records = await readPortableRecords(raw);
        const plan = portableChanges(fresh, source.cp, records, source.records);
        if (plan.length) await Cps.writeChanges(raw, plan, { progress: p => report('Restoring channels and radio preferences…', p) });
      } finally { await Cps.end(raw); }
    });
    await restoreBackupMedia(link, source, before, report);
    state.cp = Cps.cloneCodeplug(source.cp);
    state.base = Cps.cloneCodeplug(state.cp);
    needsTargetRead = false;
    state.ready = state.fromRadio = true;
    state.restoredDraft = false;
    resetSession();
    state.undo.length = state.redo.length = 0;
    changed();
    if (appPlan.mods.length) {
      const sent = await restoreBackupAddons(link, target.info, appPlan.mods, (step, fraction) => report(step || 'Restoring add-ons…', fraction));
      if (!sent) skipped.push(...appPlan.mods.map(app => app.name));
      else {
        report('Waiting for the radio to restart…');
        const restored = await port.restart(link);
        const unverified = await verifyBackupAddons(restored, appPlan.mods);
        skipped.push(...unverified);
        if (!unverified.length) return {
          kind: skipped.length ? 'warn' : 'good',
          text: skipped.length ? t("Restored data and verified the installed add-ons. Review · {0}", skipped.join(', '))
            : t("Restored data and verified the installed add-ons."),
        };
      }
    }
    const result = t("Radio data restored. Restart the radio to load the restored preferences.");
    return { kind: skipped.length ? 'warn' : 'good',
      text: result + (skipped.length ? ' ' + t("Items skipped or unverified · {0}", skipped.join(', ')) : '') };
  });
}

async function writeRadio() {
  if (state.busy) return;
  if (needsTargetRead) return msg(t("Read the newly connected radio or open a file to write."), 'bad');
  if (!state.ready) return msg(t("Read the radio or open a file first."), 'bad');
  if (linkState() === 'none') return msg(t("Connect at the top."), 'bad');
  state.busy = true;
  renderBar();
  let raw = null;
  try {
    port.progress('write', 'reading', t('Reading radio data…'));
    raw = await port.borrow();
    // Safety rule 1: a read taken here, then what would change, then the question.
    const fresh = await readFresh(raw, null, 'write');
    const draft = mergeRadioChanges(fresh);
    const changes = Cps.changedBlocks(fresh, draft);
    const summary = Cps.changeSummary(fresh, draft);
    await readLock(raw);
    rebaseHistory(fresh);
    state.cp = draft;
    state.base = Cps.cloneCodeplug(fresh);
    changed();
    if (!changes.length) {
      flash(t("The radio already has this. Nothing written."), 'good');
      port.progress('write', 'good', t("The radio already has this. Nothing written."));
      return;
    }
    if (!confirm(cpsWriteConfirmation(summary, Cps.channelList(fresh).length))) {
      flash(t("Nothing written. The read above is the copy to compare with."), '');
      port.progress('write', 'idle');
      return;
    }
    if ($('cps-backup').checked) {
      download(`uv5r-mini-before-${stamp()}.json`, JSON.stringify(Cps.toBackup(fresh, t("before the CPS wrote")), null, 1));
    }
    flash(t("Writing…"));
    port.progress('write', 'reading', t('Keeping the radio connected during the write…'));
    $('cps-prog').hidden = false;
    await Cps.writeChanges(raw, changes, {
      beforeWrite: async current => {
        raw = await port.recheckWrite(current);
        return raw;
      },
      progress: p => { $('cps-prog').value = p; port.progress('write', 'reading', '', p); },
      log: t => flash(t),
    });
    $('cps-prog').hidden = true;
    state.base = Cps.cloneCodeplug(state.cp);
    state.fromRadio = true;
    saveWork();
    render();
    const result = t("Written: {0} block(s), each read back the same.", changes.length);
    flash(result, 'good');
    port.progress('write', 'good', result);
  } catch (e) {
    const message = transferProblem(e, 'Could not write the radio data. Check the connection and try again.');
    flash(message, 'bad');
    port.progress('write', 'bad', message);
  } finally {
    if (raw) { try { await Cps.end(raw); } catch { /* */ } }
    await port?.release();
    state.busy = false;
    $('cps-prog').hidden = true;
    renderBar();
  }
}

/* ---------------------------------------------------------------------------------------------------- files */

function openCodeplug(cp, name) {
  needsTargetRead = false;
  state.cp = cp;
  state.base = Cps.cloneCodeplug(cp);
  state.ready = true;
  state.fromRadio = false;
  state.restoredAt = 0;
  resetSession();
  state.undo.length = state.redo.length = 0;
  changed();
  flash(t("Opened {0}: {1} channel(s).", name, Cps.channelList(cp).length));
}

function printList() {
  let box = $('cps-print');
  if (!box) {
    box = el('div');
    box.id = 'cps-print';
    document.body.append(box);
  }
  const rows = Cps.channelList(state.cp).map(({ slot, ch }) => `<tr><td>${slot + 1}</td><td>${esc(ch.name)}</td>` +
    `<td>${Cps.freqText(ch.rx)}</td><td>${ch.tx ? Cps.freqText(ch.tx) : t("RX only")}</td>` +
    `<td>${ch.rxTone ? esc(Cps.toneText(ch.rxTone)) : ''}</td>` +
    `<td>${ch.txTone ? esc(Cps.toneText(ch.txTone)) : ''}</td>` +
    `<td>${ch.narrow ? 'N' : 'W'}</td><td>${ch.lowPower ? 'L' : 'H'}</td><td>${ch.scan ? '' : 'no'}</td></tr>`);
  box.innerHTML = `<h1>${esc(t("Channels"))}</h1><p>${rows.length} channel(s).</p>
    <table><thead><tr><th>#</th><th>${esc(t("Name"))}</th><th>${esc(t("Receive"))}</th><th>${esc(t("Transmit"))}</th><th>${esc(t("RX tone"))}</th><th>${esc(t("TX tone"))}</th>
    <th>BW</th><th>${esc(t("Pwr"))}</th><th>${esc(t("Scan"))}</th></tr></thead><tbody>${rows.join('')}</tbody></table>`;
  if (androidProgrammer) printAndroidPage(t('Channels')).catch(error => msg(t(error.message), 'bad'));
  else window.print();
}

/* --------------------------------------------------------------------------------------------- the outside */

export function shown(on) {
  if (!on) { state.visible = false; $('cps-bulk-dialog')?.close(); return; }
  state.visible = true;
  render();
}

export function busy() { return state.busy; }

// keyboard: undo and redo on a desktop, and Escape closes the channel editor
document.addEventListener('keydown', e => {
  if (!$('p-tools') || $('p-tools').hidden) return;
  const t = e.target;
  const typing = t && /^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName);
  if (e.key === 'Escape' && !desktopChannels.matches && state.editorOpen && !typing &&
      !$('cps-move-dialog')?.open && !$('cps-bulk-dialog')?.open) {
    closeEditor();
    return;
  }
  if (typing) return;
  if ((e.ctrlKey || e.metaKey) && !e.altKey && e.key.toLowerCase() === 'z') {
    e.preventDefault();
    if (e.shiftKey) redo(); else undo();
  } else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'y') {
    e.preventDefault();
    redo();
  }
});

window.addEventListener('beforeunload', e => {
  if (state.cp && state.base && dirty()) {
    e.preventDefault();
    e.returnValue = t("You have channel changes that are not written to the radio.");
    return e.returnValue;
  }
});

// Build the tool picker after the labels in remote.html have been translated.
export function start() {
  if (!document.getElementById('p-tools')) return;
  const restored = restoreWork();
  build();
  if (restored && state.restoredAt) {
    flash(t("Kept the changes from {0}. Read the radio or open a file to compare them.", new Date(state.restoredAt).toLocaleString()));
  }
  render();
}
