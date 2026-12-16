// BUTTON MAP in the built image in the emulator: the flashlight key's press and the holds of A/B, V/M and MENU, apps and
// actions, kept over power-off; what older builds saved; the page itself.
//   node tests/keys_emu.mjs [--first-boot]
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { buildExtra, extImage } from './userbuild.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const dir = process.env.SQ3A_KEYS_TMP || 'build/tmp';
const FILE = `${dir}/keys_ext.bin`;
const STOCK = `${dir}/keys_stock.bin`;
const crc = b => { let c = 0; for (const x of b) { c ^= x << 8; for (let i = 0; i < 8; i++) c = (c & 0x8000 ? c << 1 ^ 0x1021 : c << 1) & 0xFFFF; } return c; };
mkdirSync(dir, { recursive: true });

class Emu extends LineLink {
  constructor(ext, lcd = false) {
    super();
    this.p = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', process.env.SQ3A_FW_DIR || 'build/fw',
      '--serve', ...(lcd ? ['--lcd'] : []), ...(ext ? ['--ext', ext] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('EXT WRITE OUTSIDE')) check(false, l);
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async screen() {
    await this.cmd('screen');           // enable the text shadow before reading the redrawn screen
    await this.idle(2);
    return (await this.cmd('screen')).join('\n');
  }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async idle(n) { for (let i = 0; i < n; i++) await this.cmd('ping'); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) await this.idle(30); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 150); }
  async home() { for (let i = 0; i < 5 && !(await this.state()).includes('screen MAIN'); i++) await this.key('EXIT'); }
  async rows(section = 'BUTTON MAP') {
    const s = (await readConf(this)).sections.find(x => x.name === section);
    return s ? readSection(this, s.id) : [];
  }
  async set(n, what, section) {
    const r = (await this.rows(section)).find(x => x.name === n), o = await readOptions(this, r);
    const got = await putSetting(this, r.id, o.indexOf(what));
    check(got.value === what, `${n}: ${got.value}`);
  }
  async save(f) { await this.wait(8000); this.p.stdin.write(`EXT ${f}\n`); await this.idle(5); }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}
const at = async (r, what, why) => { const s = await r.state(); check(s.includes(what), `${why}: ${s}`); };
const values = rows => rows.map(x => x.value).join(', ');

const defaults = 'NONE, SCAN LIST, MONITOR, LAMP, WATCH MODE MENU, SIGNAL LEVEL, QUICK MENU, NEXT ZONE';
let r = new Emu(null);
await r.cmd('ping');
check(values(await r.rows()) === defaults, 'defaults with an empty settings log');
r.end();

const stock = Buffer.alloc(0x200000, 255);
const factory = stock.subarray(0x9010, 0x9010 + 0x60);
factory.fill(0);
factory[0x00] = 4;
factory[0x03] = 1;
factory[0x04] = 1;
factory.writeUInt16LE(crc(factory.subarray(0, 0x5E)), 0x5E);
writeFileSync(STOCK, stock);
r = new Emu(STOCK, true);
await r.cmd('ping');
let rows = await r.rows();
check(rows.map(x => x.name).join(', ') === '= PRESS, = DOUBLE, = HOLD, LAMP PRESS, A/B HOLD, V/M HOLD, MENU HOLD, * PRESS', 'the page: ' + rows.map(x => x.name).join(', '));
check(values(rows) === defaults, 'a stock settings record gets the button defaults: ' + values(rows));
const display = await r.rows('APPEARANCE');
check(display.find(x => x.name === 'BACKLIGHT').value === '5S', 'stock backlight is imported');
await r.key('AB', 900);
await at(r, 'screen WATCH MODE', 'long A/B opens the watch mode picker on first boot');
await r.key('EXIT');
await r.key('VM', 900);
await at(r, 'app SIGNAL_LEVEL', 'long V/M opens the built-in signal view on first boot');
const quietMeter = await r.screen();
check(quietMeter.toLowerCase().includes('dbm'), 'the signal view draws a dBm reading');
r.p.stdin.write('RX 1 200\n');
await r.wait(500);
await at(r, 'app SIGNAL_LEVEL', 'receiving a signal keeps the meter open');
check((await r.screen()) !== quietMeter, 'the meter display follows the injected RSSI');
await r.key('UP');
check(/ZOOM 12 DB/i.test(await r.screen()), 'UP enables the 12 dB zoom');
await r.key('UP');
check(/ZOOM 6 DB/i.test(await r.screen()), 'UP narrows the zoom to 6 dB');
r.p.stdin.write('RX 1 199\n');
await r.wait(500);
check(/-0[.,]5 +DB/i.test(await r.screen()), 'the zoom reads a half-dB fall from the original reference');
await r.key('MENU');
check(/0[.,]0 +DB/i.test(await r.screen()), 'MENU sets the current reading as the reference');
await r.key('DOWN');
check(/ZOOM 12 DB/i.test(await r.screen()), 'DOWN widens the zoom');
await r.key('DOWN');
check(!/ZOOM (6|12) DB/i.test(await r.screen()), 'DOWN hides the zoom at the widest setting');
r.p.stdin.write('RX 0\n');
await r.key('EXIT');
await r.key('4', 900);
await at(r, 'app SIGNAL_LEVEL', 'holding 4 opens the signal meter without an optional add-on');
await r.key('EXIT');
await r.cmd('key EQ 70');
const firstTap = await r.up();
while (await r.up() - firstTap < 120) await r.idle(1);
await r.key('EQ');
await at(r, 'screen SCAN LIST', 'double = opens the scan list on first boot');
await r.key('EXIT');
await r.key('LAMP');
await at(r, 'screen MAIN', 'the flashlight');
await r.key('MENU', 900);
await at(r, 'screen QUICK MENU', 'MENU held: the quick menu');
const quick = await r.screen();
check(['1 SCAN LIST', '6 BACKLIGHT', '7 S-METER', '8 BATTERY', '0 EMPTY'].every(x => quick.includes(x)), 'quick menu shows first and last slots');
await r.key('1');
await at(r, 'screen SCAN LIST', 'digit 1 opens the scan list directly');
if (process.argv.includes('--first-boot')) {
  await r.home();
  await r.set('A/B HOLD', 'NONE');
  await r.set('V/M HOLD', 'WATCH MODE MENU');
  const saved = `${dir}/first_boot_keys_saved.bin`;
  await r.save(saved);
  r.end();
  r = new Emu(saved);
  const savedRows = await r.rows();
  check(savedRows.find(row => row.name === 'A/B HOLD')?.value === 'NONE', 'explicitly disabled A/B stays disabled after restart');
  check(savedRows.find(row => row.name === 'V/M HOLD')?.value === 'WATCH MODE MENU', 'the custom V/M shortcut survives a restart');
  r.end();
  process.exit(bad ? 1 : 0);
}
await r.home();
await r.key('MENU', 900);
await r.key('9');
check((await r.screen()).includes('SET SHORTCUT'), 'an empty slot opens the picker');
await r.key('DOWN');
await r.key('DOWN');
await r.key('MENU');                     // TRANSMIT
await r.key('MENU');                     // first row, TX TIMEOUT
await at(r, 'screen QUICK MENU', 'selecting a setting returns to the quick menu');
check((await r.screen()).includes('9 TX TIMEOUT'), 'the selected setting is on digit 9');
await r.key('9');
await at(r, 'screen MENU', 'digit 9 opens the setting');
check((await r.screen()).includes('TX TIMEOUT'), 'digit 9 reaches the chosen setting');
await r.home();
await r.key('MENU', 900);
await r.key('UP');                       // 1 wraps to 0
await r.key('#');
for (let i = 0; i < 3; i++) await r.key('DOWN');
await r.key('MENU');                     // APPS
await r.key('MENU');                     // first installed app
const appShortcut = /^\w{2}\|\s*0 (.+?)\s*\|$/m.exec(await r.screen())?.[1];
check(appShortcut && appShortcut !== 'EMPTY', `installed app on digit 0: ${appShortcut}`);
const appName = appShortcut?.replaceAll(' ', '_');
await r.key('0');
await at(r, `app ${appName}`, 'digit 0 launches the assigned app');
await r.key('EXIT');
await at(r, 'screen QUICK MENU', 'EXIT from the app returns to the shortcuts');
await r.key('DOWN');                     // 0 wraps to 1
await r.key('*');
check((await r.screen()).includes('1 EMPTY'), 'short * clears the highlighted slot');
const QUICK_FILE = `${dir}/keys_quick.bin`;
await r.save(QUICK_FILE);
r.end();

r = new Emu(QUICK_FILE, true);
await r.cmd('ping');
await r.key('MENU', 900);
const savedQuick = await r.screen();
check(savedQuick.includes('1 EMPTY') && savedQuick.includes('9 TX TIMEOUT') && savedQuick.includes(`0 ${appShortcut}`),
  'custom setting, app and cleared default survive a reboot');
await r.key('0');
await at(r, `app ${appName}`, 'the saved app ID still launches the app');
await r.home();
await r.set('LANGUAGE', 'POLSKI', 'APPEARANCE');
await r.set('DAYLIGHT DISPLAY', 'ON', 'APPEARANCE');
await r.key('MENU', 900);
const polishQuick = await r.screen();
check(polishQuick.includes('SZYBKIE MENU') && polishQuick.includes('1 WOLNE'), 'Polish Quick Menu in daylight mode');
await r.key('1');
check((await r.screen()).includes('PRZYPISZ SKR'), 'the Polish picker title fits the display');
await r.home();
await r.set('DAYLIGHT DISPLAY', 'OFF', 'APPEARANCE');
await r.set('LANGUAGE', 'ENGLISH', 'APPEARANCE');
await r.set('MENU HOLD', 'NONE');
await r.set('A/B HOLD', 'NONE');
await r.set('V/M HOLD', 'NONE');
await r.save(QUICK_FILE);
r.end();

r = new Emu(QUICK_FILE);
await r.cmd('ping');
check((await r.rows()).slice(4, 7).every(row => row.value === 'NONE'), 'explicitly disabling the three holds survives a reboot');
await r.key('MENU', 900);
await at(r, 'screen MENU', 'disabled long MENU still permits opening the ordinary menu');
await r.home();
await r.set('LAMP PRESS', 'WEATHER');
await r.set('A/B HOLD', 'HEARD');
await r.set('V/M HOLD', 'KEY LOCK');
await r.set('MENU HOLD', 'WEATHER');
await r.set('= HOLD', 'HEARD');
await r.key('LAMP');
await at(r, 'app WEATHER', 'the flashlight key opens it');
await r.key('LAMP');
await at(r, 'app WEATHER', 'in an app it is the flashlight');
await r.home();
await r.key('AB', 900);
await at(r, 'app HEARD', 'A/B held');
await r.home();
await r.key('MENU', 900);
await at(r, 'app WEATHER', 'MENU held');
await r.home();
await r.key('MENU');
await at(r, 'screen MENU', 'MENU tapped');
await r.home();
await r.key('EQ', 900);
await at(r, 'app HEARD', '= held');
await r.home();
const s0 = await r.state();
await r.key('AB');
console.log('      A/B tapped: ' + s0 + ' -> ' + await r.state());
check(!/ app /.test(await r.state()), 'A/B tapped: no app');
await r.key('AB');
await r.save(FILE);
r.end();

r = new Emu(FILE);
await r.cmd('ping');
rows = await r.rows();
check(values(rows) === 'NONE, SCAN LIST, HEARD, WEATHER, HEARD, KEY LOCK, WEATHER', 'kept over power-off: ' + values(rows));
await r.key('VM', 900);                  // KEY LOCK
await r.key('LAMP');
await at(r, 'screen MAIN', 'V/M held locked the keys: the flashlight key opens nothing');
// the holds: * is the key lock (printed on the key), # is scan
await r.key('*', 1500);
await r.key('MENU');
await at(r, 'screen MENU', '* held unlocked the keys');
await r.key('*', 1500);
await r.key('EXIT');
await at(r, 'screen MENU', '* held in the menu locked them: EXIT does nothing');
await r.key('*', 1500);
await r.home();
const freq = async () => /freq (\S+)/.exec(await r.state())[1];
const f0 = await freq();
await r.key('#', 900);
await r.wait(1500);
const f1 = await freq();
check(f1 !== f0, `# held scans: ${f0} -> ${f1}`);
await r.key('EXIT');
r.end();

// what an older build saved: = keys with numbers of their own (10 SPECTRUM, 17 WEATHER, 1 MONITOR), a debug byte, B on AM (SPECTRUM is not installed here since 1.0.18: NO SUCH APP)
const ext = readFileSync(FILE);
let slot = 0;
while (slot < 41 && !(ext[0x9000 + (slot >> 3)] >> (slot & 7) & 1)) slot++;
const s = ext.subarray(0x9010 + slot * 0x60, 0x9010 + slot * 0x60 + 0x60), E = 0x40;
check(crc(s.subarray(0, 0x5E)) === (s[0x5E] | s[0x5F] << 8), 'the saved slot: ' + slot);
s.set([0, 1], E + 6);
s.set([11, 18, 2], E + 11);
s[E + 19] = 2;
const c = crc(s.subarray(0, 0x5E));
s.set([c & 255, c >> 8], 0x5E);
writeFileSync(FILE, ext);
r = new Emu(FILE);
await r.cmd('ping');
rows = await r.rows();
check(values(rows) === 'NO SUCH APP, WEATHER, MONITOR, LAMP, WATCH MODE MENU, SIGNAL LEVEL, QUICK MENU', 'an older build\'s settings: ' + values(rows));

// the page: MENU, SYSTEM, BUTTON MAP; EXIT goes back to its row
await r.key('MENU');
for (let i = 0; i < 5; i++) await r.key('DOWN');
await r.key('MENU');                     // SYSTEM
for (let i = 0; i < 17; i++) await r.key('DOWN');   // BUTTON MAP follows AUTO LOCK and LOCK PTT
await r.key('MENU');                     // BUTTON MAP
for (let i = 0; i < 3; i++) await r.key('DOWN');
await r.key('MENU');                     // LAMP PRESS: LAMP, one on
await r.key('UP');
await r.key('MENU');
rows = await r.rows();
check(values(rows) === 'NO SUCH APP, WEATHER, MONITOR, NEXT WATCH MODE, WATCH MODE MENU, SIGNAL LEVEL, QUICK MENU' || rows[3].value === 'POWER', 'changed on the radio: ' + values(rows));
await r.key('EXIT');
await at(r, 'screen MENU', 'EXIT: SYSTEM');
await r.key('MENU');                     // on BUTTON MAP's row: in again, at its first row
await r.key('MENU');
await r.key('UP');
await r.key('MENU');
rows = await r.rows();
check(rows[0].value !== 'SPECTRUM' && rows[0].value !== 'NO SUCH APP' && rows[3].value !== 'LAMP', 'EXIT had gone back to its row: ' + values(rows));
for (let i = 0; i < 3; i++) { await at(r, 'screen MENU', 'EXIT ' + i); await r.key('EXIT'); }
await at(r, 'screen MAIN', 'three EXITs: the main screen');
r.end();

// an app numbered over 39 on a key (1.0.18): the settings have 6 bits for it, the whole byte is in MODE_REC
{
  const b = await buildExtra('calc');
  b.data[32] = 70;
  const HI = `${dir}/keys_hi.bin`;
  r = new Emu(extImage([{ ...b, id: 0 }], HI));
  await r.cmd('ping');
  await r.home();
  await r.set('LAMP PRESS', 'CALC');
  await r.key('LAMP');
  await at(r, 'app CALC', 'CALC (number 70) on the flashlight key');
  await r.home();
  await r.save(HI);
  r.end();
  r = new Emu(HI);
  await r.cmd('ping');
  rows = await r.rows();
  check(rows[3].value === 'CALC', 'kept over power-off: ' + values(rows));
  await r.home();
  await r.key('LAMP');
  await at(r, 'app CALC', 'and it opens it');
  r.end();
}

// The watch shortcuts share the radio's four watch modes and persist like any Button Map action.
{
  const saved = `${dir}/keys_watch.bin`;
  const modes = ['SINGLE VFO', 'SINGLE WATCH', 'DUAL WATCH', 'MULTIWATCH VFO-B'];
  const readScan = async (name = 'WATCH MODE') => (await r.rows('SCAN')).find(x => x.name === name).value;
  r = new Emu(null, true);
  await r.cmd('ping');
  await r.set('A/B HOLD', 'WATCH MODE MENU');
  await r.set('V/M HOLD', 'NEXT WATCH MODE');
  await r.set('WATCH MODE', modes[0], 'SCAN');
  const first = await readScan('A/B');
  await r.key('AB');
  check(await readScan('A/B') !== first && (await r.state()).includes('screen MAIN'), 'a short A/B still switches sides');
  await r.key('AB');
  await r.key('AB', 900);
  await at(r, 'screen WATCH MODE', 'long A/B opens the watch mode picker');
  const picker = await r.screen();
  check(modes.every(mode => picker.includes(mode)) && /SINGLE VFO[^\r\n]*\*/.test(picker), 'the picker lists all modes and marks the active one');
  await r.key('DOWN');
  check(await readScan() === modes[0], 'highlighting a mode leaves the current mode active');
  await r.key('EXIT');
  check(await readScan() === modes[0] && (await r.state()).includes('screen MAIN'), 'EXIT cancels the selection');
  await r.key('AB', 900);
  await r.key('UP');
  await r.key('MENU');
  check(await readScan() === modes[3] && (await r.state()).includes('screen MAIN'), 'UP from the first row wraps to Multiwatch and MENU applies it');
  for (const mode of modes) {
    await r.key('VM', 900);
    check(await readScan() === mode && (await r.state()).includes('screen MAIN'), `long V/M selects ${mode} directly`);
  }
  await r.set('LANGUAGE', 'POLSKI', 'APPEARANCE');
  await r.save(saved);
  r.end();

  r = new Emu(saved, true);
  await r.cmd('ping');
  check(await readScan() === modes[3], 'the selected mode survives a power cycle');
  await r.key('AB', 900);
  const polish = await r.screen();
  check(polish.includes('MENU TRYBU VFO') && polish.includes('JEDNO VFO'), 'the saved picker opens in Polish');
  await r.key('EXIT');
  await r.key('VM', 900);
  check(await readScan() === modes[0], 'the saved cycle shortcut wraps after a power cycle');
  r.end();
}
console.log(bad ? bad + ' FAILED' : 'keys_emu: all passed');
process.exit(bad ? 1 : 0);
