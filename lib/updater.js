// Updates a running radio: single apps or the system (docs/PATCH-UPDATE.md). The same steps as tools/radio_update.py.
// link: lib/remote.js's SerialRemote or BleRemote (cmd, exclusive, send, onReply).
import { crc32, layoutOf, systemOf, headOf, modulesOf, sectorSum, makePatch, roomOf } from './patch.js';
import { validStamp, versionLabel, radioVersionLabel, latestSq3a } from './versions.js';

const CHUNK = 96;                        // bytes of data a line
const hex = v => (v >>> 0).toString(16).toUpperCase();
const b64 = b => btoa(String.fromCharCode(...b));

const fill = (text, ...values) => text.replace(/\{(\d+)\}/g, (key, i) => values[i] ?? key);
export class Refused extends Error {
  constructor(key, ...values) {
    super(fill(key, ...values));
    this.key = key;
    this.values = values;
  }
}

// Builds before this flash layout wrote apps 4 KB too low: what they were told to put in or take out went wrong.
export const GOOD_LAYOUT = 3;

async function cmd(link, line, ms = 5000) {
  for (let n = 0; ; n++) try { return await link.cmd('up ' + line, ms); } catch (e) {
    // the line itself was damaged on the way ("err ? ...", nothing said why): again
    if (n < 3 && !link.closed && !e.lines?.length && e.message.startsWith('err ?')) { await new Promise(r => setTimeout(r, 200)); continue; }
    // Bluetooth: the link stopped (nothing came back at all): a new one, and the line again; the radio keeps what it has for 20 s
    if (n < 2 && link.revive && !link.closed && !e.lines?.length && /no reply/.test(e.message)) { await link.revive(); continue; }
    throw new Refused(e.lines?.length && e.lines[e.lines.length - 1].startsWith('up ') ? e.lines[e.lines.length - 1].slice(3) : e.message);
  }
}

export async function radioInfo(link) {
  const d = { mods: [], ext: [], shelf: null };   // mods: in the main flash; ext: in the external one, if the system has a shelf there
  for (const l of await cmd(link, 'info', 8000)) {
    const w = l.split(' ');
    if (w[0] === 'sys') for (const kv of w.slice(1)) {
      const i = kv.indexOf('='), k = kv.slice(0, i), v = kv.slice(i + 1);
      d[k] = k === 'build' ? v : parseInt(v, k === 'batt' ? 10 : 16);
    } else if (w[0] === 'sq3a' && /^(?:SQ3A-|S\.)[\w.]+$/.test(w[1]) && validStamp(w.slice(2).join(' '))) {
      d.version = w[1];
      d.stamp = w.slice(2).join(' ');
    } else if (w[0] === 'locale' && ['pl', 'en'].includes(w[1])) {
      d.locale = w[1];
    } else if (w[0] === 'mod') {
      d.mods.push({ at: parseInt(w[1], 16), id: parseInt(w[2], 16), size: parseInt(w[3], 16), crc: parseInt(w[4], 16), name: w.slice(5).join(' '), ver: 0 });
    } else if (w[0] === 'shelf') {
      d.shelf = Object.fromEntries(w.slice(1).map(kv => { const [k, v] = kv.split('='); return [k, parseInt(v, 16)]; }));
    } else if (w[0] === 'xapp') {
      d.ext.push({ ext: true, id: parseInt(w[1], 16), ver: parseInt(w[2], 16), size: parseInt(w[3], 16), crc: parseInt(w[4], 16), sectors: parseInt(w[5], 16), name: w.slice(6).join(' ') });
    } else if (w[0] === 'ver' && d.mods.length) d.mods[d.mods.length - 1].ver = parseInt(w[2], 16);
  }
  if (!('sum' in d)) throw new Refused('this firmware has no patch updates');
  link.ahead = Math.min(d.ahead || 1, 4);   // how many lines the radio's Bluetooth side has room for; older builds: one
  d.all = [...d.mods, ...d.ext];
  return d;
}

// notes: lines of what is new, shown under the question (a radio with an older build shows the question alone)
const lcdText = text => String(text ?? '').replace(/[łŁ]/g, c => c === 'ł' ? 'l' : 'L')
  .normalize('NFD').replace(/\p{Diacritic}/gu, '').replace(/[–—−→]/g, '-').replace(/[^\x20-\x7e]/g, ' ');
export async function askRadio(link, system, apps, label, notes = []) {
  await cmd(link, `ask ${system ? 1 : 0} ${hex(apps)} ${lcdText(label)}`);
  try { for (const n of notes.slice(0, 6)) await cmd(link, 'note ' + lcdText(n).slice(0, 80)); } catch { /* */ }
}
// an app of the main flash where the ones of the external flash run
// the run slot of either layout: neither one's lies where the other has apps
export const inSlot = m => !m.ext && [layoutOf(3), layoutOf(4)].some(L => m.at < L.runEnd && L.run < m.at + roomOf(m.size));
export const radioState = async link => ((await cmd(link, 'state')).pop() || '').replace(/^up /, '');
export const bye = link => cmd(link, 'bye').catch(() => {});

// Waits for MENU on the radio. alive(): false stops the wait. -> 'go' | 'no' | 'gone'
export async function waitMenu(link, alive = () => true, ms = 120000) {
  const end = performance.now() + ms;
  while (alive() && performance.now() < end) {
    const s = await radioState(link);
    if (s === 'go' || s === 'no') return s;
    if (s === 'idle') return 'gone';
    await new Promise(r => setTimeout(r, 500));
  }
  return 'gone';
}

// Lines ahead of their answers; after a lost or damaged one, again from where the radio says.
function sendData(link, data, progress) {
  return link.exclusive(async () => {
    const q = []; let wake = null, off = 0, acked = 0, pending = [], quiet = 0;
    link.onReply = l => { q.push(l); if (wake) { wake(); wake = null; } };
    const recv = async ms => {
      if (!q.length) await new Promise(res => { const t = setTimeout(res, ms); wake = () => { clearTimeout(t); res(); }; });
      return q.shift();
    };
    const window = link.ble && link.ahead || 1;   // by cable one line at a time: the radio's driver can lose a byte that comes while it answers
    const revive = async () => {                  // Bluetooth: a new link; the radio keeps what it has for 20 s (src/app/updater.c)
      await link.revive();
      q.length = 0; off = acked; pending = [];
      await link.send('ping').catch(() => {});    // ends a line that was cut off
      while (await recv(700) !== undefined);
    };
    let lost = false, revived = 0, at = -1;
    link.hold = true;
    try {
      while (acked < data.length) {
        if (lost || link.revive && quiet === 2) {
          lost = false;
          if (acked === at) { if (++revived > 2) throw new Refused('the radio stopped answering'); } else { at = acked; revived = 0; }
          quiet = 0;
          await revive();
        }
        while (!lost && off < data.length && pending.length < window) {
          const piece = data.subarray(off, off + CHUNK);
          // behind '=': a check of the line, which a radio with an older build doesn't look at
          try { await link.send(`up d ${hex(off)} ${b64(piece).replace(/=+$/, '')}=${hex(crc32(piece) & 0xFFFF).padStart(4, '0')}`); } catch (e) {
            if (!link.revive) throw e;
            lost = true;
            break;
          }
          off += piece.length; pending.push(off);
        }
        if (lost) continue;
        const l = await recv(3000);
        if (l === 'ok') { if (pending.length) acked = pending.shift(); quiet = 0; progress(acked, data.length); }
        else if (l?.startsWith('up want ')) {
          while (await recv(300) !== undefined);   // the answers to what was sent after it
          off = acked = parseInt(l.slice(8), 16); pending = [];
        } else if (l?.startsWith('err')) { off = acked; pending = []; }
        else if (l?.startsWith('up ')) throw new Refused(l.slice(3));
        else if (l === undefined) {
          if (++quiet > 5) throw new Refused('the radio stopped answering');
          off = acked; pending = [];
        }
      }
    } finally { link.hold = false; link.onReply = () => {}; }
  });
}

// damaged on the way: once more, up to three times
async function again(fn, report, reason) {
  for (let n = 1; ; n++) {
    try { return await fn(); } catch (e) {
      if (n === 3 || !['crc', 'not all there', 'no reply', 'the radio stopped answering'].includes(e.message)) throw e;
      report('Damaged on the way ({0}), sending it again', reason(e));
    }
  }
}

async function putModule(link, m, progress, stage) {
  stage('app', m.name);
  await cmd(link, m.ext ? `xmod ${hex(m.size)} ${hex(m.crc)}` : `mod ${hex(m.at)} ${hex(m.size)} ${hex(m.crc)}`);
  await sendData(link, m.data, progress);
  stage('check-app', m.name);
  await cmd(link, 'end', 15000);
}

async function putSystem(link, p, progress, stage) {
  stage('system');
  await cmd(link, 'sys ' + [p.data.length, p.crc, p.old, p.new, p.steps, p.kind, p.layout].map(hex).join(' '), 30000);
  await sendData(link, p.data, progress);
  stage('check-system');
  await cmd(link, 'end', 60000);
}

// What differs between the radio (radioInfo) and an image.
export function compare(have, image) {
  const sys = systemOf(image);
  if (!sys) throw new Refused('this version is from before updates in parts');
  const h = headOf(sys);
  if (h.kind !== have.kind) throw new Refused('this build is for the other kind of radio (NRF or NRFB)');
  if (h.layout !== have.layout) throw new Refused('this version needs one full cable update');
  const mods = modulesOf(image);
  return { sys, head: h, system: sectorSum(sys) !== have.sum, mods,
    changed: mods.filter(m => have.mods.some(x => x.id === m.id && (x.crc !== m.crc || x.at !== m.at))),
    absent: mods.filter(m => !have.mods.some(x => x.id === m.id)) };
}

// Apps of the radio that must go before these can be put in: the same app at another place, or one in the way.
export function inTheWay(have, mods, removes = []) {
  const gone = new Set(removes.map(m => m.at));
  return have.mods.filter(x => !gone.has(x.at) && mods.some(m => !m.ext && (m.id === x.id ? m.at !== x.at
    : m.at < x.at + roomOf(x.size) && x.at < m.at + (m.room || roomOf(m.size)))));
}

// After MENU: the system (a patch against old's bytes if they are what the radio runs) and these modules, then a restart.
export async function install(link, have, c, o) {
  try { return await put(link, have, c, o); } catch (e) {
    if (/^flash/.test(e.message)) try {                  // what the flash says of itself, for the log
      for (const l of await cmd(link, 'look', 8000)) o.log?.((o.text || fill)('Flash details: {0}', l));
    } catch { /* an older radio */ }
    throw e;
  }
}

async function put(link, have, c, { system, mods, removes = [], old = null, log = () => {}, progress = () => {},
  text = fill, reason = e => e.message, stage = () => {}, finalize }) {
  const report = (key, ...values) => log(text(key, ...values));
  if (have.layout < GOOD_LAYOUT) throw new Refused('this radio needs one full cable flash first');
  const api = system ? c.head.api : have.api;
  for (const m of mods)
    if (m.api >>> 16 !== api >>> 16 || (m.api & 0xFFFF) > (api & 0xFFFF))
      throw new Refused('{0} needs the newer system: update everything', m.name);
  const way = inTheWay(have, mods, removes), other = way.find(x => !mods.some(m => !m.ext && m.id === x.id));
  if (other) throw new Refused('{0} is in the way: delete it first, or update all apps', other.name);
  for (const m of way) await cmd(link, 'rm ' + hex(m.at));      // it comes back at its new place
  for (const m of removes) {
    report('Deleting {0}', m.name);
    await cmd(link, m.ext ? 'xrm ' + hex(m.id) : 'rm ' + hex(m.at));
  }
  if (system) {
    const base = old && old.length === c.sys.length && sectorSum(old) === have.sum ? old : null;
    if (!base) console.info('[update] no copy of the radio\'s system here (sum ' + have.sum.toString(16) +
      (old ? ', and the one offered is not it' : '') + '): the whole system goes, which may not fit the stage');
    const p = makePatch(base, c.sys, !base, have.sum);
    report(base ? 'Sending the system: {0} bytes (only what changed)' : 'Sending the system: {0} bytes', p.data.length);
    await again(() => putSystem(link, p, progress, stage), report, reason);
  }
  const removedAt = new Set([...way, ...removes.filter(m => !m.ext)].map(m => m.at));
  for (const m of mods) {
    report('Sending {0}: {1} bytes', m.name, m.size);
    try { await again(() => putModule(link, m, progress, stage), report, reason); } catch (e) {
      if (!system || e.message !== 'not for this system') throw e;
      report('{0} goes in after the restart', m.name);   // a radio from before it could take the two together
      continue;
    }
    // A move to separate flash can leave the old copy usable until the new one is verified.
    for (const old of m.gone ?? []) if (!removedAt.has(old.at)) {
      report('Deleting {0}', old.name);
      await cmd(link, 'rm ' + hex(old.at));
      removedAt.add(old.at);
    }
  }
  if (finalize) await finalize(() => link.cmd('up done', 3500, false));  // a lost reply may mean the radio is already restarting
  else await cmd(link, 'done');
}

// The commit a radio's build name is from ("v1.1.0", "v1.0.1-15-gce74105-dirty", "ce74105-web",
// "v1.0.21-web-4f2a9c1d", "v1.0.21-web-4f2a9c1d-c5a01"), by the site's index.
export function commitOf(index, build) {
  const b = build.replace(/-c[0-9a-f]+$/, '')       // the settings code (cfg.js)
    .replace(/-web(-[0-9a-f]{6,16})?$/, '').replace(/-(web|dirty)$/g, '').replace(/-(web|dirty)$/g, '');
  const rel = index.releases.find(r => r.tag === b);
  const m = /(?:^|-g)([0-9a-f]{7,40})$/.exec(b);
  const sha = rel ? rel.sha : m && m[1];
  return sha ? index.commits.find(c => c.sha.startsWith(sha)) || null : null;
}

// Only the newest stable SQ3A tag is eligible. The installer may point at an untagged commit.
// Do not compare timestamps: rebuilding the same tag is not an update.
export function firmwareUpgrade(index, radio) {
  if (!index?.releases?.length || !radio?.build || radio.build.includes('-dirty')) return null;
  const commit = commitOf(index, radio.build);
  const from = index.releases.find(r => r.sha === commit?.sha && r.edition === 'SQ3A');
  const to = latestSq3a(index);
  if (!from || !to || (radio.version && radioVersionLabel(radio.version, from) !== versionLabel(from))) return null;
  const parts = r => /^v(\d+)\.(\d+)\.(\d+)$/.exec(r.tag)?.slice(1).map(Number);
  const a = parts(from), b = parts(to);
  if (!a || !b) return null;
  const diff = a.findIndex((v, i) => v !== b[i]);
  if (diff < 0 || a[diff] > b[diff]) return null;
  const target = index.commits.find(c => c.sha === to.sha);
  if (!target || !commit || (target.fw && target.fw === commit.fw)) return null;
  return { from, to };
}
