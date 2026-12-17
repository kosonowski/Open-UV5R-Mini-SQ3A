// Portable user data, kept separate from the legacy codeplug and from hardware recovery dumps.
import { PORTABLE_RECORDS, toBackup, fromBackup, readBlock, changedBlocks } from './cps.js';
import { crc32, moduleAt, layoutOf, roomOf } from './patch.js';
import { loadMarket, fetchApp } from './market.js';
import { radioInfo, askRadio, waitMenu, bye, install } from './updater.js';
import { readConf, readSection, readOptions, putSetting, readBoot, writeBoot, readFonts, readFontSlot, writeFont, useFont } from './settings.js';
import { parseFont } from './fontpack.js';

export const PORTABLE_FORMAT = 'open-uv5r-mini-portable';
export const MAX_BACKUP_SIZE = 2_500_000;
const REQUIRED_LAYOUT = 4;
const SLOT_SIZE = 2048;
const enc = bytes => {
  let binary = '';
  for (const byte of bytes) binary += String.fromCharCode(byte);
  return btoa(binary);
};
const checksum = value => crc32(new TextEncoder().encode(JSON.stringify(value)));
const sameBytes = (a, b) => a.length === b.length && a.every((byte, i) => byte === b[i]);
const blank = record => record.every(byte => byte === 0xff);
const starts = (bytes, text) => [...text].every((letter, i) => bytes[i] === letter.charCodeAt(0));
const finiteInt = (value, min, max) => Number.isInteger(value) && value >= min && value <= max;

function decode(value, n) {
  if (typeof value !== 'string' || value.length !== 4 * Math.ceil(n / 3)) throw new Error('Invalid radio backup');
  const bytes = Uint8Array.from(atob(value), ch => ch.charCodeAt(0));
  if (bytes.length !== n) throw new Error('Invalid radio backup');
  return bytes;
}

// These settings are kept in the extended settings log, outside CHIRP's 64-byte settings reply.
const EXT_SETTINGS = new Set([
  'VOLUME', 'AM FIX', 'BATTERY', 'BAT SAVE', 'SLEEP', 'CHG SLEEP', 'LOCK PTT', 'MIC GAIN', 'MIC METER',
  'FM RADIO STATION', 'FM RADIO VOLUME', 'APRS FREQUENCY', 'APRS CALL SIGN', 'APRS SSID', 'APRS ICON',
  'APRS BEACON', 'APRS POSITION', 'MW AUTO RESUME',
]);

export function validateRadioProfile(info) {
  if (!finiteInt(info.kind, 1, 2) || info.layout !== REQUIRED_LAYOUT) throw new Error('This radio needs a compatible SQ3A firmware for a portable backup.');
}

export async function inspectRadio(link) {
  const info = await radioInfo(link);
  validateRadioProfile(info);
  const conf = await readConf(link);
  return { info, conf };
}

export async function readExtendedSettings(link, conf) {
  const settings = new Map(), rows = new Map();
  for (const section of conf.sections) {
    if (!['RECEIVE', 'APPEARANCE', 'SYSTEM', 'APPS', 'TRANSMIT', 'MULTIWATCH'].includes(section.name)) continue;
    for (const row of await readSection(link, section.id)) {
      if (!EXT_SETTINGS.has(row.name) || !['list', 'text', 'num', 'dec'].includes(row.kind)) continue;
      const value = row.kind === 'num' || row.kind === 'dec' ? row.value.split(/\s/)[0] : row.value;
      if (row.kind === 'list' && row.b < 0) continue;
      rows.set(row.name, row);
      settings.set(row.name, { name: row.name, kind: row.kind, value });
    }
  }
  return { settings: [...settings.values()], rows };
}

export async function planExtendedSettings(link, stored, target, progress = () => {}) {
  const put = [], skipped = [];
  for (const { name, kind, value } of stored) {
    progress(name);
    const row = target.rows.get(name);
    if (!row || row.kind !== kind) { skipped.push(name); continue; }
    if (target.settings.find(setting => setting.name === name).value === value) continue;
    let input = value;
    if (kind === 'list') {
      input = (await readOptions(link, row)).indexOf(value);
      if (input < 0) { skipped.push(name); continue; }
    }
    put.push({ name, id: row.id, value, input, kind });
  }
  return { put, skipped };
}

export async function writeExtendedSettings(link, changes, progress = () => {}) {
  for (const change of changes) {
    progress(change.name);
    const reply = await putSetting(link, change.id, change.input);
    const number = change.kind === 'num' || change.kind === 'dec';
    const value = number ? reply?.value.split(/\s/)[0] : reply?.value;
    if (reply?.name !== change.name || (number ? Number(value) !== Number(change.value) : value !== change.value))
      throw new Error('The radio did not confirm the change. ' + change.name);
  }
  // The programming session reloads the settings log, so let pending monitor writes reach it first.
  if (changes.length) await new Promise(resolve => setTimeout(resolve, 200));
}

function opaqueSq3aRecords(records) {
  const result = records.map(record => record.slice());
  // Battery calibration is per unit. It shares the editable preferences record.
  for (const i of [7, 24, 25]) result[2][i] = 0xff;
  return result;
}

export async function readPortableRecords(raw) {
  const records = [];
  for (const { addr, len } of PORTABLE_RECORDS) records.push(await readBlock(raw, addr, len));
  return records;
}

export function portableChanges(fresh, source, before, records) {
  const base = changedBlocks(fresh, source), updates = [];
  for (const [i, { addr }] of PORTABLE_RECORDS.entries()) {
    const data = records[i].slice();
    if (i === 2) {
      // Preserve the target's calibration even when the source has never saved a preference record.
      if (blank(data)) {
        if (starts(before[i], 'SQL1')) continue;
      } else {
        for (const j of [7, 24, 25]) data[j] = before[i][j];
        data[8] &= 0x0f;                 // the pending first-start mode belongs to the target firmware
      }
    }
    if (!sameBytes(data, before[i])) updates.push({ addr, data });
  }
  return [...base, ...updates].sort((a, b) => a.addr - b.addr);
}

export async function readBackupMedia(link, conf, report) {
  let picture = null, fonts = null;
  if (conf.boot) {
    report('Reading the startup picture…', 0);
    picture = await readBoot(link, { progress: p => report('Reading the startup picture…', p) });
  }
  if (conf.font) {
    report('Reading the radio fonts…', 0);
    const state = await readFonts(link), slots = [];
    for (const slot of [1, 2]) {
      const bytes = await readFontSlot(link, slot);
      slots.push(parseFont(bytes).ok ? bytes : null);
    }
    fonts = { channel: state.active, menu: state.sys, slots };
  }
  return { picture, fonts };
}

export async function restoreBackupMedia(link, source, target, report) {
  if (source.picture && target.picture && !sameBytes(source.picture, target.picture)) {
    report('Restoring the startup picture…', 0);
    await writeBoot(link, source.picture, { progress: p => report('Restoring the startup picture…', p) });
  }
  if (!source.fonts || !target.fonts) return;
  const { fonts } = source;
  report('Restoring the fonts…', 0);
  for (const [i, data] of fonts.slots.entries()) {
    const current = target.fonts.slots[i];
    if (data && (!current || !sameBytes(data, current))) {
      await writeFont(link, i + 1, data, { progress: p => report('Restoring the fonts…', (i + p) / 2) });
    } else if (!data && current) {
      await link.cmd('font x ' + (i + 1), 10000);
      if (!blank(await readFontSlot(link, i + 1))) throw new Error('The radio did not confirm the change.');
    }
  }
  const active = await readFonts(link);
  for (const [kind, before, after] of [['name', active.active, fonts.channel], ['sys', active.sys, fonts.menu]]) {
    if (after === null || before === null || before === after) continue;
    await new Promise(resolve => setTimeout(resolve, 1100));
    await useFont(link, after, kind);
  }
  const checked = await readFonts(link);
  if (checked.active !== fonts.channel || (fonts.menu !== null && checked.sys !== null && checked.sys !== fonts.menu))
    throw new Error('The radio did not confirm the change.');
  report('Restoring the fonts…', 1);
}

const appEntry = ({ at, id, ext, name, size, crc, ver }) => ({ at: ext ? 0 : at, id, ext: !!ext, name, size, crc, ver });
const keyOf = app => (app.ext ? 'external:' : 'internal:') + app.id;
function matchingModule(available, app) {
  return available.find(candidate => keyOf(candidate) === keyOf(app)
    && candidate.crc === app.crc && candidate.size === app.size && (!app.ext ? candidate.at === app.at : true));
}

export async function backupAddons(base, info, progress = () => {}) {
  let market;
  try { market = await loadMarket(base, AbortSignal.timeout(12000)); } catch { /* the inventory can still be saved offline */ }
  const apps = [];
  for (const addon of info.all) {
    const app = appEntry(addon);
    progress(app.name);
    let bytes = null;
    for (const version of market?.versions || []) {
      if (version.layout !== info.layout) continue;
      try {
        if (!app.ext) {
          const entry = matchingModule(version.apps, app);
          if (!entry || !/^[a-f0-9]{40}$/.test(version.sha)) continue;
          bytes = (await fetchApp(base, version.sha, entry, AbortSignal.timeout(12000))).data;
        } else {
          for (const entry of (version.extra || []).filter(entry => entry.name === app.name && entry.size === app.size)) {
            if (!/^x-[a-z0-9_-]+\.bin$/.test(entry.file) || !/^[a-f0-9]{40}$/.test(version.sha)) continue;
            const response = await fetch(`${base}market/${version.sha}/${entry.file}`, { signal: AbortSignal.timeout(12000) });
            if (!response.ok) continue;
            const data = new Uint8Array(await response.arrayBuffer());
            if (data.length !== entry.size || crc32(data) !== entry.crc) continue;
            data[32] = app.id;            // installed shelf copies put their own ID in the header
            if (crc32(data) === app.crc) { bytes = data; break; }
          }
        }
      } catch { /* look for the exact binary in the next catalogue version */ }
      if (bytes) break;
    }
    apps.push({ ...app, data: bytes });
  }
  return apps;
}

export function packRadioBackup({ info, cp, records, settings, picture, fonts, apps }) {
  const payload = {
    radio: { kind: info.kind, layout: info.layout, build: info.build },
    codeplug: toBackup(cp, 'radio'),
    prefs: opaqueSq3aRecords(records).map(enc),
    settings,
    picture: picture && enc(picture),
    fonts: fonts && { ...fonts, slots: fonts.slots.map(slot => slot && enc(slot)) },
    apps: apps.map(app => ({ ...app, data: app.data && enc(app.data) })),
  };
  return { format: PORTABLE_FORMAT, version: 1, saved: payload.codeplug.saved, payload, checksum: checksum(payload) };
}

function unpackApps(apps, layout) {
  if (!Array.isArray(apps) || apps.length > 128) throw new Error('Invalid radio backup');
  const keys = new Set(), map = layoutOf(layout);
  return apps.map(app => {
    if (typeof app.ext !== 'boolean' || !finiteInt(app.id, 0, 255) || !finiteInt(app.size, 64, 65535)
      || !finiteInt(app.crc, 0, 0xffffffff) || !finiteInt(app.ver, 0, 65535)
      || typeof app.name !== 'string' || !/^[ -~]{1,24}$/.test(app.name) || keys.has(keyOf(app)))
      throw new Error('Invalid radio backup');
    keys.add(keyOf(app));
    if (app.data === null) return { ...appEntry(app), data: null };
    if (!app.ext && (!finiteInt(app.at, map.mods, map.modsEnd - roomOf(app.size)) || app.at % 2048))
      throw new Error('Invalid radio backup');
    const data = decode(app.data, app.size);
    const header = new DataView(data.buffer);
    const definition = header.getUint32(8, true);
    const at = app.ext ? (definition >= map.big ? map.big : map.run) : app.at;
    const module = moduleAt(data, at, at);
    if (header.getUint32(36, true) !== layout || definition < at || definition >= at + app.size || !module || module.size !== data.length || module.id !== app.id || module.crc !== app.crc || module.name !== app.name)
      throw new Error('Invalid radio backup');
    return { ...module, ext: app.ext };
  });
}

export function unpackRadioBackup(file) {
  if (file?.format !== PORTABLE_FORMAT || file.version !== 1 || !file.payload || checksum(file.payload) !== file.checksum)
    throw new Error('Invalid radio backup');
  const { radio, codeplug, prefs, settings, picture, fonts, apps } = file.payload;
  validateRadioProfile(radio ?? {});
  if (!Array.isArray(prefs) || prefs.length !== PORTABLE_RECORDS.length || !Array.isArray(settings)
      || settings.length > EXT_SETTINGS.size) throw new Error('Invalid radio backup');
  const records = prefs.map((record, i) => decode(record, PORTABLE_RECORDS[i].len));
  if (!blank(records[2]) && (!starts(records[2], 'SQL1') || [7, 24, 25].some(i => records[2][i] !== 0xff)))
    throw new Error('Invalid radio backup');
  const settingNames = new Set();
  for (const { name, kind, value } of settings) {
    if (!EXT_SETTINGS.has(name) || settingNames.has(name) || !['list', 'text', 'num', 'dec'].includes(kind)
        || typeof value !== 'string' || !/^[ -~]{0,80}$/.test(value)) throw new Error('Invalid radio backup');
    settingNames.add(name);
  }
  let fontData = null;
  if (fonts !== null) {
    if (!finiteInt(fonts.channel, 0, 2) || (fonts.menu !== null && !finiteInt(fonts.menu, 0, 2))
        || !Array.isArray(fonts.slots) || fonts.slots.length !== 2) throw new Error('Invalid radio backup');
    const slots = fonts.slots.map(bytes => bytes === null ? null : decode(bytes, SLOT_SIZE));
    const headers = slots.map(bytes => bytes && parseFont(bytes));
    const menu = headers[fonts.menu - 1];
    if (headers.some(header => header && !header.ok) || (fonts.channel && !headers[fonts.channel - 1])
        || (fonts.menu && !(menu?.width <= 6 && menu?.height <= 8)))
      throw new Error('Invalid radio backup');
    fontData = { channel: fonts.channel, menu: fonts.menu, slots };
  }
  return { radio, saved: codeplug.saved, cp: fromBackup(codeplug), records, settings, fonts: fontData,
    picture: picture === null ? null : decode(picture, 128 * 128 * 2), apps: unpackApps(apps, radio.layout) };
}

export function planBackupAddons(source, target, enabled) {
  if (!enabled) return { mods: [], skipped: source.apps.map(app => app.name) };
  const skipped = [], mods = [];
  let free = target.shelf?.free || 0, count = target.ext.length;
  const layout = layoutOf(target.layout);
  for (const app of source.apps) {
    if (matchingModule(target.all, app)) continue;
    const existing = target.all.find(other => other.id === app.id || other.name === app.name);
    const sectors = Math.ceil((app.size + 256) / 4096) + 2;
    const apiFits = app.api >>> 16 === target.api >>> 16 && (app.api & 65535) <= (target.api & 65535);
    const blocked = !app.data || !apiFits || source.radio.kind !== target.kind || source.radio.layout !== target.layout
      || (existing && (existing.name !== app.name || existing.id !== app.id || existing.ext !== app.ext))
      || (app.ext ? !target.shelf || (app.at === layout.big ? app.size > target.shelf.blen : app.size > target.shelf.len)
        || sectors > free || !existing && count >= target.shelf.max
        : target.mods.some(other => other.id !== app.id && other.at < app.at + roomOf(app.size) && app.at < other.at + roomOf(other.size)));
    if (blocked) { skipped.push(app.name); continue; }
    mods.push(app);
    if (app.ext) { free += (existing?.sectors || 0) - sectors; if (!existing) count++; }
  }
  return { mods, skipped };
}

export async function restoreBackupAddons(link, target, mods, report) {
  let sent = false;
  try {
    await askRadio(link, false, mods.length, 'RESTORE APPS', mods.slice(0, 5).map(app => app.name));
    report('Press MENU on the radio to continue or EXIT to cancel.', 0);
    if (await waitMenu(link, () => !link.closed) !== 'go') return false;
    const total = mods.reduce((sum, app) => sum + app.size, 0);
    let complete = 0, currentSize = 0;
    await install(link, target, null, { mods, system: false, stage: (step, name) => {
      if (step === 'app') {
        complete += currentSize;
        currentSize = mods.find(app => app.name === name)?.size || 0;
        report(name, complete / total);
      }
    }, progress: done => report('', (complete + done) / total),
    finalize: async finish => {
      try { await finish(); } catch (error) {
        if (!link.closed && error.message !== 'no reply') throw error;
      }
      sent = true;
    } });
    return sent;
  } finally {
    if (!sent && !link.closed) await bye(link);
  }
}

export async function verifyBackupAddons(link, mods) {
  if (!link || link.closed) return mods.map(app => app.name);
  const current = await radioInfo(link);
  return mods.filter(app => !matchingModule(current.all, app)).map(app => app.name);
}
