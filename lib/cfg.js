// The build-settings code: which switch values an image was made with, short enough to sit in its build name
// (docs/PATCH-UPDATE.md). One bit per toggle and two or more per choice, in features.mk order, as hex.
// The Makefile computes the same code for a build made with make (CFG_HEX; tests/web_make_host.py checks the two
// agree), so a page can rebuild a radio's exact system in any browser, not only the one that flashed it.

// Legacy choices keep their two bits even when some values are unassigned.
const width = f => f.values ? Math.max(2, Math.max(...Object.keys(f.values)).toString(2).length) : 1;

export function cfgBits(features) { return features.reduce((n, f) => n + width(f), 0); }

// features: a version's switches; switches: {name: value}, a missing one at the version's default -> hex, no leading 0
export function cfgCode(features, switches = {}) {
  if (!features.length) return '';
  let bits = '';
  for (const f of features) {
    const v = +(switches[f.name] ?? f.default);
    const n = width(f);
    bits += n === 1 ? (v ? '1' : '0') : (v & ((1 << n) - 1)).toString(2).padStart(n, '0');
  }
  return BigInt('0b' + bits).toString(16);
}

// hex -> {name: value} with all of the version's switches; null when the code is not one this version's switches make
export function cfgSwitches(features, code) {
  const bits = cfgBits(features);
  if (!features.length || !/^[0-9a-f]{1,16}$/.test(code || '')) return null;
  if (BigInt('0x' + code) >= (1n << BigInt(bits))) return null;
  const all = BigInt('0x' + code).toString(2).padStart(bits, '0'), out = {};
  let at = 0;
  for (const f of features) {
    const n = width(f);
    out[f.name] = Number.parseInt(all.slice(at, at + n), 2);
    at += n;
  }
  return out;
}
