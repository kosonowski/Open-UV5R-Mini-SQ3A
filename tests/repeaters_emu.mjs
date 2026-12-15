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
const source = JSON.parse(readFileSync(site + '/apps/index.json')).apps.find(row => row.manifest.name === 'REPEATERS');
const catalog = JSON.parse(readFileSync('web/data/repeaters.json')).repeaters;
const chosen = catalog.find(row => row.name === 'SR3PO');
const district = catalog.filter(row => row.name.startsWith('SR3'));
assert(chosen && district.length >= 2);

mkdirSync(tmp, { recursive: true });
const code = codeOf(source);
const module = await buildCode(code, site);
writeFileSync(tmp + '/Repeaters.app.txt', code);
writeFileSync(tmp + '/Repeaters.bin', module.data);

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
const flash = extImage([module], tmp + '/initial.bin', ext);
const saved = tmp + '/saved.bin';

class Radio extends LineLink {
  constructor(file) {
    super();
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', dir,
      '--serve', '--lcd', '--pins', '--calib', '--ext', file], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.proc.stdout }).on('line', line => {
      assert(!line.startsWith('EXT WRITE OUTSIDE'), line);
      if (line.startsWith('#tuned ')) this.tuned = Number(line.slice(7));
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
  cmd(text) { return super.cmd(text, 30000); }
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
  await radio.option('= PRESS', 'REPEATERS');
  const original = await radio.frequency();
  await radio.open();

  await radio.key('VM');
  assert.match(await radio.screen(), /CALLSIGN DISTRICT/);
  await radio.key('3');
  assert.match(await radio.screen(), new RegExp(district[0].name));
  assert.doesNotMatch(await radio.screen(), /SR0CK/);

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
  await radio.key('1');
  assert.equal(await radio.frequency(), catalog[0].rx);
  await radio.init();
  assert.equal(radio.settings.get('A/B').value, 'A');
  await radio.control('EXT ' + saved);
} finally {
  radio.stop();
}

radio = new Radio(saved);
try {
  await radio.init();
  assert.equal(await radio.frequency(), catalog[0].rx, 'VFO A survives a restart');
  await radio.key('AB');
  assert.equal(await radio.frequency(), chosen.rx, 'VFO B survives a restart');
  assert.match(await radio.state(), /screen MAIN.*VFO/);
  await radio.option('LANGUAGE', 'POLSKI');
  await radio.open();
  await radio.key('VM');
  await radio.key('3');
  await radio.control('LCD');
  if (radio.pixels) writeFileSync(tmp + '/screen.hex', radio.pixels);
  console.log('Repeaters: filter, live search, squelched preview, restore, free memory and both saved VFOs verified.');
} finally {
  radio.stop();
}
