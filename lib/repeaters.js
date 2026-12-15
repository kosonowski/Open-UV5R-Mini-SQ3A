import { channelList, ctcssFromHz, firstFreeSlot, freqText, newChannel } from './cps.js';

export const SOURCE_URL = 'https://przemienniki.eu/eksport-danych/';
export const EXPORT_URL = 'https://przemienniki.eu/api/export/json?band=2m%2C70cm&mode=fm&status=working%2Ctesting&sort=callsign';

function amateurBand(freq) {
  if (freq >= 14400000 && freq < 14600000) return '2m';
  if (freq >= 43000000 && freq < 44000000) return '70cm';
  return '';
}

function tone(hz) {
  return Number.isFinite(hz) ? ctcssFromHz(hz) : 0;
}

// Frequencies and tones in this export are named from the repeater's perspective.
export function repeatersFromExport(rows) {
  if (!Array.isArray(rows) || rows.length > 10000) throw new Error('Invalid repeater export');
  const found = new Map();
  for (const row of rows) {
    if (!Array.isArray(row?.modes) || !row.modes.includes('fm') || !['working', 'testing'].includes(row.status)) continue;
    const name = typeof row.callsign === 'string' ? row.callsign.trim().toUpperCase() : '';
    if (!/^[A-Z0-9][A-Z0-9/-]{1,11}$/.test(name) || !Number.isFinite(row.tx_frequency)) continue;
    const rx = Math.round(row.tx_frequency * 100000), band = amateurBand(rx);
    if (!band) continue;
    const input = Number.isFinite(row.rx_frequency) ? Math.round(row.rx_frequency * 100000) : 0;
    const tx = amateurBand(input) ? input : 0;
    const txTone = tx ? tone(row.rx_ctcss) : 0;
    const key = `${name}/${rx}/${tx}/${txTone}`;
    const clean = value => typeof value === 'string' ? value.trim().slice(0, 100) : '';
    if (!found.has(key)) found.set(key, {
      name, rx, tx, txTone, band, qth: clean(row.qth), locator: clean(row.locator),
      testing: row.status === 'testing', toneBurst: tx > 0 && row.rx_1750 === true,
    });
  }
  return [...found.values()].sort((a, b) => a.name.localeCompare(b.name) || a.rx - b.rx || a.tx - b.tx);
}

const fold = value => value.toLowerCase().normalize('NFD').replace(/\p{Diacritic}/gu, '').replaceAll('ł', 'l');

export function findRepeaters(rows, query, band) {
  const terms = fold(query.trim()).replace(/(\d),(\d)/g, '$1.$2').split(/\s+/).filter(Boolean);
  return rows.filter(r => (band === 'all' || r.band === band) && terms.every(term =>
    fold(`${r.name} ${r.qth} ${r.locator} ${freqText(r.rx)} ${freqText(r.tx)}`).includes(term)));
}

const channelKey = ch => `${ch.name.trim().toUpperCase()}/${ch.rx}/${ch.tx}/${ch.txTone}`;

// Use only empty records. Refuse the whole addition if the remaining space cannot hold the selection.
export function planRepeaterImport(cp, rows, receiveOnly) {
  const keys = new Set(channelList(cp).map(({ ch }) => channelKey(ch)));
  const additions = [];
  let duplicate = 0, from = 0;
  for (const row of rows) {
    const tx = receiveOnly ? 0 : row.tx;
    const ch = newChannel({ name: row.name, rx: row.rx, tx, txTone: tx ? row.txTone : 0, lowPower: true, hasExt: true, mod: 1 });
    const key = channelKey(ch);
    if (keys.has(key)) { duplicate++; continue; }
    keys.add(key);
    const slot = firstFreeSlot(cp, from);
    if (slot < 0) return { full: true, additions: [], duplicate };
    additions.push({ slot, ch });
    from = slot + 1;
  }
  return { full: false, additions, duplicate };
}
