// Squelch, step and power follow the channel, not the side (app.c channel_keep), in the built image in the emulator: two channels
// saved with SAVE CH, the squelch changed on the first in channel mode; the second keeps its own, the first its new one, the
// VFO its own. Also check the MR repeater shift against the stored channel across a reboot.
//   make ufw ...; node tests/chset_emu.mjs
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { channelsFromCsv, crc16, decodeChannel, encodeChannel, encodeVfo, newChannel } from '../web/lib/cps.js';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, putSetting } from '../web/lib/settings.js';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); return ok; };
class Emu extends LineLink {
  constructor(ext, lcd = false) {
    super();
    this.p = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', process.env.SQ3A_FW_DIR || 'build/fw', '--serve', '--calib',
      ...(ext ? ['--ext', ext] : []), ...(lcd ? ['--lcd'] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (/OUTSIDE/.test(l)) check(false, l);
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) for (let i = 0; i < 20; i++) await this.cmd('ping'); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 150); }
  async row(n) { for (const s of (await readConf(this)).sections) { const r = (await readSection(this, s.id)).find(x => x.name === n); if (r) return r; } return null; }
  async sql() { return (await this.row('SQUELCH')).value; }
  async setSql(v) { await putSetting(this, (await this.row('SQUELCH')).id, v); }
  async set(n, v) { await putSetting(this, (await this.row(n)).id, v); }
  async keys(...keys) { for (const k of keys) await this.key(k); }
  async dump(file) {
    this.p.stdin.write('EXT ' + file + '\n');
    await this.cmd('ping');
    return readFileSync(file);
  }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

const r = new Emu();
await r.state();
await r.wait(3000);
for (let i = 0; i < 4 && !(await r.state()).includes('screen MAIN'); i++) await r.key('EXIT');
await putSetting(r, (await r.row('WATCH MODE')).id, 1);   // else the state shows the side being listened to
const save = async () => {                  // MENU, CHANNEL, SAVE CH (13th), the first free one, saved
  await r.key('MENU');
  await r.key('MENU');
  for (let i = 0; i < 12; i++) await r.key('DOWN');
  await r.key('MENU');
  await r.key('MENU');
  for (let i = 0; i < 4 && !(await r.state()).includes('screen MAIN'); i++) await r.key('EXIT');
};
const tune = async f => { for (const c of f) await r.key(c); await r.wait(1700); };
await tune('146000');
await r.setSql(2);
await save();
await tune('147000');
await save();
await r.setSql(3);                          // the VFO's own
await r.key('VM');
let s = await r.state();
check(/ MR \d/.test(s), 'channel mode: ' + s);
const first = /freq ([\d.]+)/.exec(s)[1];
check((await r.sql()) === '2', 'the channel has the squelch it was saved with: ' + await r.sql());
await r.setSql(6);                          // changed on this channel
await r.key('UP');
s = await r.state();
check(/freq ([\d.]+)/.exec(s)[1] !== first, 'the other channel: ' + s);
check((await r.sql()) === '2', 'it keeps its own squelch, not the one just set: ' + await r.sql());
await r.key('DOWN');
check(/freq ([\d.]+)/.exec(await r.state())[1] === first && (await r.sql()) === '6', 'back: the first channel kept its new squelch: ' + await r.sql());
await r.key('VM');
check((await r.state()).includes(' VFO ') && (await r.sql()) === '3', 'the VFO has its own: ' + await r.sql());
// POWER OFF (receive only) on the second channel is that channel's too (Sean, 2026-12-03)
await r.key('VM');
await r.key('UP');
const pw = async () => (await r.row('TX POWER')).value;
await putSetting(r, (await r.row('TX POWER')).id, 2);
check((await pw()) === 'OFF', 'POWER OFF set: ' + await pw());
await r.key('DOWN');
check((await pw()) !== 'OFF', 'the first channel still transmits: ' + await pw());
await r.key('UP');
check((await pw()) === 'OFF', 'back on the second: still OFF: ' + await pw());
await putSetting(r, (await r.row('TX POWER')).id, 1);
await r.key('DOWN');
await r.key('UP');
check((await pw()) === 'LOW', 'LOW kept too: ' + await pw());
r.end();

// Model a previously misconfigured memory, with a different offset in the VFO log.
mkdirSync('build/tmp', { recursive: true });
const initial = 'build/tmp/shift_initial.bin', saved = 'build/tmp/shift_saved.bin';
const sr = JSON.parse(readFileSync('web/data/repeaters.json')).repeaters.find(s => s.name === 'SR3PO');
const img = Buffer.alloc(0x200000, 255);
const oldTx = sr.rx - 500000;
img.set(encodeChannel(newChannel({ ...sr, tx: oldTx, hasExt: true, mod: 1, squelch: 2 })), 0);
img.set(encodeChannel(newChannel({ name: 'OTHER', rx: 14560000, tx: 14500000 })), 32);
img[12] = 0x37;
img[31] = 0xff;
for (let n = 0; n < 2; n++)
  img.set(encodeVfo(new Uint8Array(32), { freq: 14520000 + n * 10000, shift: -1, offset: 60000, squelch: 3, step: 4 }), 0x8010 + n * 32);
img.writeUInt16LE(crc16(img.subarray(0x8010, 0x8050)), 0x8050);
writeFileSync(initial, img);
const tx = flash => decodeChannel(flash.subarray(0, 32)).tx;
const mr = new Emu(initial);
await mr.cmd('ping');
await mr.set('WATCH MODE', 1);
await mr.set('A/B', 0);
check((await mr.state()).includes('freq 439.200') && (await mr.row('OFFSET')).value === '5.0 MHZ', 'SR3PO starts at -5 MHz');
await mr.keys('MENU', 'MENU', 'DOWN', 'DOWN', 'DOWN', 'DOWN', 'DOWN', 'MENU', '7', '6', '0', '0');
check(tx(await mr.dump(saved)) === oldTx, 'typing digits does not write the channel');
await mr.keys('EXIT', 'EXIT', 'EXIT');
check((await mr.row('OFFSET')).value === '5.0 MHZ' && tx(await mr.dump(saved)) === oldTx, 'EXIT cancels the MR edit');
await mr.keys('MENU', '1', '0', '6', 'MENU', '7', '6', '0', '0', 'MENU', 'EXIT', 'EXIT');
const flash = await mr.dump(saved);
check(tx(flash) === 43160000 && sr.tx === 43160000, 'MENU saves the SR3PO input, 431.600 MHz');
check(img.subarray(0, 4).equals(flash.subarray(0, 4)) && img.subarray(8, 4096).equals(flash.subarray(8, 4096)),
  'only TX changed in the sector, including the other channel and unknown bytes');
await mr.keys('UP', 'DOWN');
check((await mr.row('OFFSET')).value === '7.6 MHZ', 'MR keeps the new offset after changing channels');
mr.end();

const boot = new Emu(saved);
await boot.cmd('ping');
check((await boot.row('SHIFT')).value === '-' && (await boot.row('OFFSET')).value === '7.6 MHZ', 'MR keeps -7.6 MHz after reboot');
await boot.set('SHIFT', 0);
check(tx(await boot.dump(saved)) === sr.rx, 'remote SHIFT OFF stores simplex');
await boot.set('OFFSET', '5.0');
await boot.set('SHIFT', 2);
check(tx(await boot.dump(saved)) === oldTx, 'remote SHIFT minus applies the selected offset');
await boot.set('OFFSET', '7.6');
check(tx(await boot.dump(saved)) === sr.tx, 'remote OFFSET updates the channel');
await boot.keys('MENU', '1', '0', '5', 'MENU', 'UP', 'MENU', 'EXIT', 'EXIT');
check(tx(await boot.dump(saved)) === sr.rx, 'keypad SHIFT OFF stores simplex');
await boot.keys('MENU', '1', '0', '6', 'MENU', '7', '6', '0', '0', 'MENU', 'UP', 'MENU', 'DOWN', 'MENU', 'EXIT', 'EXIT');
check(tx(await boot.dump(saved)) === sr.tx, 'keypad OFFSET then SHIFT minus restores the programmed input');
await boot.key('VM');
check((await boot.state()).includes(' VFO ') && (await boot.row('OFFSET')).value === '0.6 MHZ', 'the VFO kept its separate offset');
boot.end();

// A 286.800 MHz split must never become the pending offset of another memory.
img.set(encodeChannel(newChannel({ name: 'SPLIT', rx: 14480000, tx: 43160000 })), 0);
img.set(encodeChannel(newChannel({ name: 'SIMPLEX', rx: 43920000, tx: 43920000 })), 32);
img.set(encodeChannel(newChannel({ name: 'SECOND', rx: 14555000, tx: 14555000 })), 64);
img.set(encodeChannel(newChannel({ ...sr, tx: 15240000 })), 96);
writeFileSync(initial, img);
const split = new Emu(initial, true);
await split.cmd('ping');
await split.set('WATCH MODE', 1);
await split.set('A/B', 0);
check((await split.row('OFFSET')).value === '286.8 MHZ' && tx(await split.dump(saved)) === 43160000,
  'an existing split can still be inspected without rewriting it');
await split.keys('MENU', '1', '0', '5', 'MENU', 'UP', 'MENU');
check((await split.cmd('screen')).join('\n').includes('SET OFFSET FIRST') && tx(await split.dump(saved)) === 43160000,
  'reversing a split above the editor range asks for a smaller offset and leaves the record intact');
await split.keys('EXIT', 'EXIT', 'EXIT');
await split.set('SHIFT', 0);
await split.key('UP');
check((await split.row('OFFSET')).value === '0.0 MHZ', 'the next simplex memory starts without a borrowed offset');
await split.set('SHIFT', 2);
check(decodeChannel((await split.dump(saved)).subarray(32, 64)).tx === 43420000, 'minus starts with the normal UHF default');
await split.set('SHIFT', 0);
await split.set('OFFSET', '7.6');
await split.key('UP');
check((await split.row('OFFSET')).value === '0.0 MHZ', 'a pending 7.6 MHz offset also stays with its own memory');
await split.set('FREQUENCY', '432.35');
check((await split.row('SHIFT')).value === 'OFF' && (await split.row('OFFSET')).value === '0.0 MHZ',
  'retuning a simplex memory by 286.8 MHz leaves it simplex');
await split.key('UP');
check((await split.row('OFFSET')).value === '286.8 MHZ', 'SR3PO with an incorrect stored TX reports the actual difference');
await split.keys('MENU', '1', '0', '6', 'MENU', '7', '6', '0', '0', 'MENU', 'EXIT', 'EXIT');
check(decodeChannel((await split.dump(saved)).subarray(96, 128)).tx === sr.tx, 'the keypad can repair an existing -286.8 MHz split');
await split.key('VM');
await split.set('SHIFT', 0);
await split.set('OFFSET', '7.6');
await split.set('A/B', 1);
check((await split.row('OFFSET')).value !== '7.6 MHZ', 'the pending A offset is not used on B');
await split.set('A/B', 0);
check((await split.row('OFFSET')).value === '7.6 MHZ', 'A retains its own pending VFO offset');
split.end();

// A CHIRP tuning step and an explicit open squelch both use an extended record.
const [{ ch: imported }] = channelsFromCsv('Location,Name,Frequency,Mode,TStep\n1,IMPORT,145.5,FM,5.00\n');
img.fill(255, 0, 128);
img.set(encodeChannel(imported), 0);
img.set(encodeChannel(newChannel({ name: 'OPEN', rx: 14560000, hasExt: true, squelch: 0 })), 32);
img.set(encodeChannel(newChannel({ name: 'LEGACY', rx: 14570000 })), 64);
writeFileSync(initial, img);
const sql = new Emu(initial);
try {
  await sql.cmd('ping');
  await sql.set('WATCH MODE', 1);
  await sql.set('A/B', 0);
  check((await sql.state()).includes('freq 145.500') && (await sql.sql()) === '3',
    'CHIRP channel with its own step retains the VFO squelch');
  await sql.key('UP');
  check((await sql.state()).includes('freq 145.600') && (await sql.sql()) === '0',
    'a channel with explicit SQL 0 opens the squelch');
  await sql.key('UP');
  check((await sql.state()).includes('freq 145.700') && (await sql.sql()) === '0',
    'a legacy channel retains the current side value');
} finally {
  sql.end();
}
console.log(bad ? bad + ' FAILED' : 'chset_emu: all passed');
process.exit(bad ? 1 : 0);
