// The site's ready-built apps (market/, made by web/tools/mkmarket.mjs): index.json lists the versions, newest first,
// and each version's apps; market/<sha>/<id>.bin is an app as it goes into the radio. One set does for both kinds.
import { crc32 } from './patch.js';
import { appById, retiredSignalMeter } from './appinfo.js?v=meter-v2';
import { inSlot } from './updater.js';

export async function loadMarket(base, signal) {
  const r = await fetch(base + 'market/index.json', { cache: 'no-cache', signal });
  if (!r.ok) throw new Error('this copy of the site has no apps');
  return r.json();
}

export async function fetchApp(base, sha, app, signal) {
  const r = await fetch(`${base}market/${sha}/${app.id}.bin`, { signal });
  if (!r.ok) throw new Error(`${app.name}: ${r.status}`);
  const data = new Uint8Array(await r.arrayBuffer());
  if (data.length !== app.size || crc32(data) !== app.crc) throw new Error(app.name + ': damaged download, try again');
  return { ...app, data };
}

// Every app of the market and of the radio (have: lib/updater.js radioInfo, or null without a radio).
// Both with a version number: the higher one is the newer. Without (apps from before 1.0): another build is an update.
// state: 'available' | 'installed' | 'update' | 'old' (needs a newer system) | 'builtin' | 'unknown' (only in the radio)
// sameBuild: the radio's system is this version or a newer one, so an app without a version number came with it and
// only differs by the compiler it was made with (other: true; not an update)
export function shelf(version, have, sameBuild = false) {
  const out = [];
  for (const a of version ? version.apps : []) {
    if (retiredSignalMeter(a.name, a.ver)) continue;
    const info = appById(a.id) || { id: a.id, title: a.name, cat: 'Other', text: '', img: null };
    const mod = have?.mods.find(m => m.id === a.id) || null;
    const fits = !have || (a.api >>> 16 === have.api >>> 16 && (a.api & 0xFFFF) <= (have.api & 0xFFFF));
    const equal = !!mod && mod.crc === a.crc && mod.at === a.at;
    const moves = !!have?.shelf && !!mod && inSlot(mod) && mod.at !== a.at;   // it is where the external flash's apps run now
    const same = !moves && (equal || (!!mod && (mod.ver && a.ver ? mod.ver >= a.ver : sameBuild)));
    const state = !have && info.builtin ? 'builtin'
      : same ? (info.moved ? 'installed' : 'builtin') : !fits ? 'old' : mod ? 'update' : 'available';
    out.push({ ...info, name: a.name, app: a, mod, moves, other: same && !equal && fits, state });
  }
  for (const m of have?.all || []) {
    if (out.some(x => x.mod === m)) continue;
    if (retiredSignalMeter(m.name, m.ver)) {
      out.push({ id: m.ext ? 'x:' + m.id : m.id, name: 'LEGACY SIGNAL METER', title: 'Legacy signal meter',
        cat: 'Tools', text: 'This installed copy can be removed. The radio also includes a signal meter in its firmware.',
        app: { id: m.id, size: m.size, ver: m.ver }, mod: m, state: 'installed' });
      continue;
    }
    const info = appById(m.id) || { id: m.id, title: m.name, cat: 'Other', text: '', img: null };
    out.push({ ...info, id: m.ext ? 'x:' + m.id : m.id, name: m.name, title: m.ext ? m.name : info.title, app: { id: m.id, size: m.size }, mod: m, state: 'unknown' });
  }
  // FM RADIO was part of the system until 1.0.21: those versions show it as such; from 1.0.22 it is an app module (id 0)
  if (version && !version.apps.some(a => a.id === 0)) out.push({ ...appById(0), app: { id: 0, size: 0 }, mod: null, state: 'builtin' });
  const signalMeter = version?.signalMeter ?? version?.apps.some(a => a.id === 43 && retiredSignalMeter(a.name, a.ver));
  if (signalMeter && !out.some(a => a.name === 'SIGNAL METER'))
    out.push({ ...appById(46), id: 'builtin:signal', name: 'SIGNAL LEVEL', app: { id: 43, size: 0 }, mod: null, state: 'builtin' });
  return out;
}
