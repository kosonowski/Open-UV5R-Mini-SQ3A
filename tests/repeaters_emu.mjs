import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { crc16, decodeChannel, encodeChannel, encodeVfo, newChannel } from '../web/lib/cps.js';
import { codeOf } from '../web/lib/ours.js';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readOptions, readSection, putSetting } from '../web/lib/settings.js';
import { buildCode, extImage } from './userbuild.mjs';

const site = process.env.SQ3A_SITE_DIR || 'build/repeater-site';
const dir = process.env.SQ3A_FW_DIR || 'build/fw';
const tmp = process.env.SQ3A_REPEATER_QA || 'build/tmp/repeaters';
const bundled = process.argv.includes('--bundled');
const catalog = JSON.parse(readFileSync('web/data/repeaters.json')).repeaters;
const chosen = catalog.find(row => row.name === 'SR3PO');
const district = catalog.filter(row => row.name.startsWith('SR3'));
assert(chosen && district.length >= 7);

mkdirSync(tmp, { recursive: true });
const ext = Buffer.alloc(0x200000, 0xFF);
ext.set(encodeChannel(newChannel({ name: 'KEEP', rx: 14555000, tx: 14555000 })), 0);
ext[32] = 0xAA;        // An occupied record that cannot be decoded must not be overwritten.
const settings = Buffer.alloc(0x60);
settings[0] = 3;
ext.set(settings, 0x9010);
ext.writeUInt16LE(crc16(settings), 0x9070);
for (let i = 0; i < 2; ++i) {
  const vfo = encodeVfo(new Uint8Array(32), { freq: 14550000 + i * 10000, txTone: 0, rxTone: 0, step: 4, squelch: 3 });
  ext.set(vfo, 0x8010 + i * 32);
}
ext.writeUInt16LE(crc16(ext.subarray(0x8010, 0x8050)), 0x8050);
const flash = tmp + '/initial.bin';
if (bundled) {
  writeFileSync(flash, ext);
} else {
  const source = JSON.parse(readFileSync(site + '/apps/index.json')).apps.find(row => row.manifest.name === 'REPEATERS');
  const code = codeOf(source);
  const module = await buildCode(code, site);
  writeFileSync(tmp + '/Repeaters.app.txt', code);
  writeFileSync(tmp + '/Repeaters.bin', module.data);
  extImage([module], flash, ext, true);
}
const saved = tmp + '/saved.bin';

class Radio extends LineLink {
  constructor(file) {
    super();
    this.tx = [];
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', dir,
      '--serve', '--lcd', '--pins', '--calib', '--ble-link', '--ext', file], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.proc.stdout }).on('line', line => {
      assert(!line.startsWith('EXT WRITE OUTSIDE'), line);
      if (line.startsWith('stopped at pc ')) console.error(line);
      if (line.startsWith('#tuned ')) this.tuned = Number(line.slice(7));
      else if (line.startsWith('#ptt-tx ')) this.tx.push(Number(line.slice(8)));
      else if (line.startsWith('#lcd ')) {
        const pixels = line.split(' ')[2];
        if (pixels !== 'same') this.pixels = pixels;
      }
      else if (line.startsWith('#pb ')) this.rx = (parseInt(line.slice(4), 16) & 0x0200) !== 0;
      else if (line.startsWith('@')) this.gotText(line + '\n');
    });
    this.proc.on('exit', code => { if (code && !this.stopping) process.exitCode = code; });
  }

  async write(bytes) { this.proc.stdin.write(new TextDecoder().decode(bytes).replace(/\r\n/g, '\n') + '\n\n'); }
  async cmd(text) {
    try { return await super.cmd(text, 30000); }
    catch (error) { throw new Error(`Radio command: ${text}`, { cause: error }); }
  }
  async state() { return (await this.cmd('state'))[0]; }
  async time() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async wait(ms) {
    const start = await this.time();
    while (await this.time() - start < ms) { /* polling advances the emulator */ }
  }

  async key(k, wait = 190) { await this.cmd('key ' + k + ' 60'); await this.wait(wait); }
  async control(c) { this.proc.stdin.write(c + '\n'); await this.cmd('ping'); }
  async frequency() { await this.control('TUNED'); return this.tuned; }
  async screen() { return (await this.cmd('screen')).join('\n'); }
  async init() {
    this.settings = new Map();
    for (const section of (await readConf(this)).sections) {
      for (const row of await readSection(this, section.id)) this.settings.set(row.name, row);
    }
  }

  async option(name, value) {
    const row = this.settings.get(name);
    const index = (await readOptions(this, row)).indexOf(value);
    assert(index >= 0, name + ' ' + value);
    await putSetting(this, row.id, index);
  }

  async open() {
    await this.key('EQ', 400);   // The default double-press action defers a single press.
    assert.match(await this.state(), /app REPEATERS/);
  }

  stop() { this.stopping = true; this.proc.kill(); }
}

let radio = new Radio(flash);
try {
  await radio.init();
  await radio.option('WATCH MODE', 'SINGLE WATCH');
  const shortcuts = await readOptions(radio, radio.settings.get('= PRESS'));
  assert.equal(shortcuts.filter(name => name === 'REPEATERS').length, 1, 'one repeater entry even with a shelf copy');
  if (bundled)
    for (const name of ['BATTERY', 'SIGNAL METER', 'BT INFO', 'BT CPS'])
      assert(shortcuts.includes(name), name + ' is available without an installed add-on');
  await radio.option('= PRESS', 'REPEATERS');
  const original = await radio.frequency();
  await radio.open();

  await radio.key('MENU');
  assert.match(await radio.screen(), /ACTIONS/);
  await radio.key('DOWN');
  await radio.key('MENU');
  assert.match(await radio.screen(), /SEARCH CALLSIGN/);
  await radio.key('EXIT');
  assert.match(await radio.screen(), /ACTIONS/, 'EXIT returns to the command menu');
  await radio.key('4');
  assert.match(await radio.screen(), /CALLSIGN DISTRICT/);
  await radio.key('3');
  const list = await radio.screen();
  assert.match(list, new RegExp(district[0].name));
  assert.match(list, new RegExp(district[6].name), 'seven repeaters fit above the icon bar');
  assert.doesNotMatch(list, /SR0CK/);

  await radio.key('EQ');
  assert.equal(await radio.frequency(), district[0].rx);
  await radio.control('RX ' + district[0].rx);
  await radio.wait(180);
  assert.equal(radio.rx, true, 'carrier opens the preview squelch');
  await radio.key('DOWN');
  assert.equal(await radio.frequency(), district[1].rx);
  if (district[0].rx !== district[1].rx) assert.equal(radio.rx, false, 'quiet channel remains muted');
  await radio.control('RX 0');
  await radio.key('EXIT');
  assert.equal(await radio.frequency(), original, 'exit restores the previous physical tune');
  assert.equal(radio.rx, false);

  await radio.open();
  await radio.key('VM');
  await radio.key('3');
  await radio.key('1');
  assert.match(await radio.screen(), /SEARCH CALLSIGN/);
  await radio.key('#');
  await radio.key('3');
  await radio.key('#');
  await radio.key('7', 125); // P
  await radio.key('6', 125);
  await radio.key('6', 125);
  await radio.key('6', 125); // O
  assert.match(await radio.screen(), /SR3PO/, 'finds the repeater while typing');
  await radio.key('MENU');
  await radio.key('MENU');
  await radio.key('6');
  await radio.key('3');
  assert.match(await radio.screen(), /SAVED IN CH 3/);
  await radio.control('EXT ' + saved);
  const bytes = readFileSync(saved);
  assert.deepEqual(bytes.subarray(0, 64), ext.subarray(0, 64), 'preserves existing channels and nonempty damaged slots');
  const added = decodeChannel(bytes.subarray(64, 96));
  assert.equal(added.name, chosen.name);
  assert.equal(added.rx, chosen.rx);
  assert.equal(added.tx, chosen.tx);
  assert.equal(added.txTone, chosen.txTone);

  await radio.key('MENU');
  await radio.key('6');
  await radio.key('2');
  assert.match(await radio.state(), /screen MAIN.*VFO/);
  assert.equal(await radio.frequency(), chosen.rx);
  await radio.init();
  assert.equal(radio.settings.get('A/B').value, 'B');
  assert.equal(radio.settings.get('SHIFT').value, '-');
  assert.equal(radio.settings.get('OFFSET').value, '7.6 MHZ');
  await radio.key('AB');
  assert.equal(await radio.frequency(), original);

  await radio.open();
  await radio.key('MENU');
  await radio.key('6');
  await radio.key('1');
  assert.equal(await radio.frequency(), district[0].rx);
  await radio.init();
  assert.equal(radio.settings.get('A/B').value, 'A');
  await radio.control('EXT ' + saved);
} finally {
  radio.stop();
}

radio = new Radio(saved);
try {
  await radio.init();
  assert.equal(await radio.frequency(), district[0].rx, 'VFO A survives a restart');
  await radio.key('AB');
  assert.equal(await radio.frequency(), chosen.rx, 'VFO B survives a restart');
  assert.match(await radio.state(), /screen MAIN.*VFO/);
  await radio.option('LANGUAGE', 'ENGLISH');
  await radio.key('AB');
  const original = await radio.frequency();
  await radio.open();

  async function configureRegions(toggle, delayChanges) {
    await radio.key('MENU');
    await radio.key('3');
    assert.match(await radio.screen(), /SCAN SETTINGS/);
    await radio.key('MENU');
    for (const key of toggle) await radio.key(key);
    await radio.key('MENU');
    await radio.key('DOWN');
    for (let i = 0; i < delayChanges; i++) await radio.key('VM');
    await radio.key('DOWN');
    if (delayChanges) await radio.key('MENU'); // turn on smart scan
    await radio.key('DOWN');
    await radio.key('MENU');
  }

  async function detect() {
    await radio.control('RX ' + chosen.rx);
    await radio.key('2');
    for (let i = 0; i < 80 && !radio.rx; i++) await radio.wait(100);
    assert.equal(radio.rx, true, 'scan stops on a carrier within its regions');
    assert.equal(await radio.frequency(), chosen.rx);
    assert.match(await radio.screen(), /RECEIVING/);
  }

  const other = catalog.find(r => r.rx === chosen.rx && r.txTone !== chosen.txTone);
  assert(other);
  await configureRegions(['*', '*', other.name[2], chosen.name[2]], 2);
  await detect();
  await radio.control('RX 0');
  await radio.wait(150);
  await radio.control('PTT b 12');
  await radio.wait(220);
  assert.match(await radio.screen(), /AMBIGUOUS TX/);
  assert.deepEqual(radio.tx, [], 'PTT is refused for ambiguous TX parameters');
  await radio.key('EXIT');

  await configureRegions([other.name[2], '5'], 0);
  await detect();
  await radio.key('MENU');
  assert.match(await radio.screen(), /STOP SCAN/);
  assert.equal(await radio.frequency(), chosen.rx, 'opening the menu keeps the found repeater tuned');
  await radio.key('EXIT');
  assert.match(await radio.screen(), /RECEIVING/, 'closing the menu continues the same scan');
  await radio.control('PTT a 12');
  await radio.wait(250);
  assert.deepEqual(radio.tx, [], 'PTT must not key while receiving');
  await radio.control('RX 0');
  await radio.wait(120);
  assert.match(await radio.screen(), /RESUME IN [78] S/);
  await radio.control('PTT b');
  await radio.wait(160);
  assert.deepEqual(radio.tx, [chosen.tx], 'reply goes to repeater input, not output or saved VFO');
  assert.equal(await radio.frequency(), chosen.tx, 'the radio is tuned to the input while PTT is held');
  await radio.control('PTT -');
  await radio.wait(160);
  assert.equal(await radio.frequency(), chosen.rx, 'releasing PTT restores repeater output');
  await radio.control('RX ' + chosen.rx);
  await radio.wait(160);
  assert.match(await radio.screen(), /RECEIVING/, 'new carrier interrupts the countdown');
  await radio.control('RX 0');
  await radio.wait(160);
  await radio.control('ELAPSE 9000');
  await radio.wait(160);
  assert.match(await radio.screen(), /SCANNING/);
  await radio.control('PTT b 12');
  await radio.wait(160);
  assert.deepEqual(radio.tx, [chosen.tx], 'PTT never keys a channel that is still being scanned');
  await radio.key('EXIT');
  assert.equal(await radio.frequency(), original, 'stopping scan restores the VFO');

  await radio.key('EXIT');
  await radio.open();
  await radio.key('3');
  const persisted = await radio.screen();
  assert.match(persisted, /RESUME DELAY 8 S/);
  assert.match(persisted, /SMART ON/);
  await radio.key('EXIT');
  await radio.key('VM');
  await radio.key('3');
  await radio.control('LCD');
  if (radio.pixels) writeFileSync(tmp + '/screen-en.hex', radio.pixels);
  await radio.key('EXIT');

  await radio.option('LANGUAGE', 'POLSKI');
  await radio.open();
  await radio.key('VM');
  await radio.key('3');
  await radio.control('LCD');
  if (radio.pixels) writeFileSync(tmp + '/screen.hex', radio.pixels);
  console.log('Repeaters: selection, region scan, adjustable hold, PTT gating and frequency, saved scan settings and both VFOs verified.');
} finally {
  radio.stop();
}
