// APRS SQ3A as served by the site, in the NRF emulator. All frequencies and flash records here are synthetic.
import { spawn } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { codeOf } from '../web/lib/ours.js';
import { crc32 } from '../web/lib/patch.js';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { radioInfo, askRadio, waitMenu, install } from '../web/lib/updater.js';
import { forShelf } from '../web/lib/userapp.js';
import { buildCode, buildExtra, extImage } from './userbuild.mjs';
import assert from 'node:assert/strict';

class Emu extends LineLink {
  constructor(ext) {
    super();
    this.p = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--serve', '--lcd', '--ext', ext,
      '--dir', process.env.SQ3A_FW_DIR || 'build/fw']);
    createInterface({ input: this.p.stdout }).on('line', l => {
      assert(!l.startsWith('EXT WRITE OUTSIDE'), l);
      if (l.startsWith('#tuned ')) this.tuned = Number(l.split(' ')[1]);
      if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
    this.p.stderr.pipe(process.stderr);
  }
  async write(bytes) {
    const text = new TextDecoder().decode(bytes).replace(/\r\n/g, '\n');
    this.p.stdin.write(text + '\n\n' + (text.startsWith('!up state') ? 'KEY 5\n' + '\n'.repeat(30) : ''));
  }
  cmd(text) { return super.cmd(text, 300000); }
  async row(name) {
    for (const section of (await readConf(this)).sections) {
      const row = (await readSection(this, section.id)).find(r => r.name === name);
      if (row) return row;
    }
    throw new Error('Missing setting ' + name);
  }
  async put(name, value) { return (await putSetting(this, (await this.row(name)).id, value)).value; }
  async select(name, value) {
    const row = await this.row(name), options = await readOptions(this, row);
    const index = options.indexOf(value);
    assert(index >= 0, name + ': ' + options.join(', '));
    return (await putSetting(this, row.id, index)).value;
  }
  async key(name) {
    await this.cmd(`key ${name} 70`);
    for (let i = 0; i < 55; i++) await this.cmd('ping');
  }
  async state() { return (await this.cmd('state'))[0]; }
  async synthesizer() { this.p.stdin.write('TUNED\n'); await this.cmd('ping'); return this.tuned; }
  async injectFsk(fifo) {
    this.p.stdin.write(`FSK ${fifo.toString('hex')}\n`);
    for (let i = 0; i < 30; i++) await this.cmd('ping');
  }
  async rx(mhz, app = false) {
    const state = await this.state();
    assert(state.includes(`freq ${mhz} RX`) && state.includes(app ? 'app APRS' : 'screen MAIN'), state);
  }
  async dump(file) { this.p.stdin.write(`EXT ${file}\n`); await this.cmd('ping'); }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

// NRZI levels after the hardware's two sync flags. The BK4819 FIFO reads 16-bit words.
function encodeFifo(packet, badFcs = false) {
  let fcs = 0xffff;
  for (const byte of packet) {
    fcs ^= byte;
    for (let i = 0; i < 8; i++) fcs = (fcs >>> 1) ^ ((fcs & 1) ? 0x8408 : 0);
  }
  fcs ^= badFcs ? 0xfffe : 0xffff;
  let level = 1, ones = 0;
  const bits = [];
  const bit = value => { if (!value) level ^= 1; bits.push(level); };
  for (const byte of [...packet, fcs & 0xff, fcs >>> 8]) {
    for (let i = 0; i < 8; i++) {
      const b = (byte >>> i) & 1;
      bit(b);
      ones = b ? ones + 1 : 0;
      if (ones === 5) { bit(0); ones = 0; }
    }
  }
  for (let i = 0; i < 8; i++) bit((0x7e >>> i) & 1);
  const fifo = Buffer.alloc(Math.ceil(bits.length / 16) * 2);
  bits.forEach((value, i) => { fifo[(i >>> 3) ^ 1] |= value << (7 - (i & 7)); });
  return fifo;
}

const address = (call, ssidByte) => [...Array.from(call.padEnd(6), c => c.charCodeAt(0) << 1), ssidByte];
const packet = info => Buffer.from([...address('APRS', 0x60), ...address('SQ3TST', 0x61), 3, 0xf0, ...Buffer.from(info)]);
async function tncPacket(radio, expected) {
  const [header, ...chunks] = await radio.cmd('tnc rx 0000');
  const [, cursor, length] = /^tnc rx ([0-9A-F]{4}) ([0-9A-F]{2})$/.exec(header) || [];
  assert.equal(parseInt(length, 16), expected.length, header);
  const data = [];
  for (const chunk of chunks) {
    const [, offset, hex] = /^d ([0-9A-F]{2}) ([0-9A-F]+)$/.exec(chunk) || [];
    assert.equal(parseInt(offset, 16), data.length, chunk);
    data.push(...Buffer.from(hex, 'hex'));
  }
  assert.deepEqual(Buffer.from(data), expected);
  assert.deepEqual(await radio.cmd(`tnc rx ${cursor}`), ['tnc none']);
}

const site = process.env.UV5R_TEST_SITE || 'build/site';
const catalog = JSON.parse(readFileSync(process.env.UV5R_TEST_APP_CATALOG || site + '/apps/index.json', 'utf8'));
const entry = catalog.apps.find(item => item.path === 'aprs/aprs.c');
const manifest = JSON.parse(readFileSync('apps/sq3a/aprs/manifest.json', 'utf8'));
assert(entry?.pinned && entry.manifest.version === manifest.version, 'the site catalog contains the current SQ3A APRS');
const [major, minor] = manifest.version.split('.').map(Number);
const appVersion = major * 256 + minor;
const code = codeOf(entry), sq3a = await buildCode(code, site);
assert(sq3a.name === 'APRS' && sq3a.ver === appVersion);
console.log(`APRS SQ3A ${manifest.version} built from the site's sources (${sq3a.size} bytes)`);

let r = new Emu(extImage([sq3a], 'build/tmp/aprs_sq3a_empty.bin', null, true));
try {
  assert.equal((await r.row('APRS FREQUENCY')).value, 'PL/EU');
  assert.match((await r.cmd('fsk'))[0], /^fsk chip=[0-9A-F]{4} active=0 mode=0 syncs=0 words=0 frames=0 bad=0$/);
  assert.deepEqual(await r.cmd('tnc caps'), ['tnc caps 1 rx max=254']);
  assert.deepEqual(await r.cmd('tnc rx 0000'), ['tnc none']);
  await assert.rejects(() => r.cmd('tnc tx'), /tnc caps, tnc rx/);
  await assert.rejects(() => r.put('APRS POSITION', '12.5,-45.5'), /set the call sign first/i);
  await r.put('APRS CALL SIGN', 'N0CALL');
  assert.equal(await r.put('APRS POSITION', '12.5,-45.5'), '12.5,-45.5');
  await assert.rejects(() => r.put('APRS POSITION', '18.25,-185'), /decimal degrees/i);
  assert.equal((await r.row('APRS POSITION')).value, '12.5,-45.5');
  await r.select('WATCH MODE', 'SINGLE WATCH');
  assert.equal(await r.put('FREQUENCY', '145.525'), '145.525 MHZ');
  await r.select('LAMP PRESS', 'APRS');
  await r.select('LANGUAGE', 'POLSKI');
  await r.rx('145.525');
  await r.key('LAMP');
  await r.rx('144.800', true);
  assert.match((await r.cmd('screen')).join('\n'), /NASLUCH/);
  await r.key('*');
  assert.match((await r.cmd('screen')).join('\n'), /SYMBOL/);
  await r.key('EXIT');
  assert.match((await r.cmd('fsk'))[0], / active=1 mode=0 /);
  assert.deepEqual(await r.cmd('tnc rx'), ['tnc none']);
  const status = packet('>SQ3A TEST STATUS WITH A LONG TEXT FOR TNC FRAGMENTS');
  await r.injectFsk(encodeFifo(status, true));
  assert.deepEqual(await r.cmd('tnc rx 0000'), ['tnc none']);
  assert.match((await r.cmd('fsk'))[0], / frames=0 bad=[1-9]/);
  await r.injectFsk(encodeFifo(status));
  assert.match((await r.cmd('screen')).join('\n'), /SQ3TST/);
  await tncPacket(r, status);
  const [m0] = await r.cmd('fsk');
  await r.key('0');
  await r.rx('144.800', true);
  const [m1] = await r.cmd('fsk');
  assert.equal(m1, m0.replace(' mode=0 ', ' mode=1 '), 'changing the modem mode keeps frequency and counters');
  await r.injectFsk(encodeFifo(status, true));
  assert.deepEqual(await r.cmd('tnc rx 0000'), ['tnc none']);
  const rejected = Number(/ bad=(\d+)$/.exec(m1)[1]);
  assert.equal(Number(/ bad=(\d+)$/.exec((await r.cmd('fsk'))[0])[1]), rejected + 1);
  await r.injectFsk(encodeFifo(status));
  await tncPacket(r, status);
  await r.key('0');
  assert.match((await r.cmd('fsk'))[0], / active=1 mode=0 /);
  console.log('APRS M0 and M1 on 144.800 MHz pass the synthetic FIFO and FCS checks in one session');
  const message = packet(`:${'N0CALL'.padEnd(9)}:TEST WIADOMOSC`);
  await r.injectFsk(encodeFifo(message));
  assert.match((await r.cmd('screen')).join('\n'), /TEST WIADOMOSC/);
  await tncPacket(r, message);
  await assert.rejects(() => r.put('APRS POSITION', '12,45'), /an app is open/i);
  await r.key('EXIT');
  await r.key('EXIT');
  await r.key('EXIT');
  await r.rx('145.525');
  assert.equal(await r.put('APRS FREQUENCY', 'AUTO'), 'AUTO');
  await r.key('LAMP');
  await r.rx('144.390', true);          // fresh firmware's transmit-region setting is US
  await r.key('EXIT');
  await assert.rejects(() => r.put('APRS FREQUENCY', '700'), /130 to 520 MHz/);
  assert.equal(await r.put('APRS FREQUENCY', '145.82524'), '145.82524');
  await r.key('LAMP');
  await r.rx('145.825', true);
  assert.equal(await r.synthesizer(), 14582524);
  await r.key('EXIT');
  await r.rx('145.525');
  assert.equal(await r.select('WATCH MODE', 'MULTIWATCH VFO-B'), 'MULTIWATCH VFO-B');
  assert.equal(await r.select('MODULATION', 'APRS'), 'APRS');
  for (let i = 0; i < 50; i++) await r.cmd('ping');
  await r.rx('145.525');
  assert.match(await r.state(), / mode APRS /);
  await r.injectFsk(encodeFifo(status));
  await tncPacket(r, status);
  await r.dump('build/tmp/aprs_sq3a_restart.bin');
} finally {
  r.end();
}
r = new Emu('build/tmp/aprs_sq3a_restart.bin');
try {
  assert.equal((await r.row('APRS FREQUENCY')).value, '145.82524');
  assert.equal((await r.row('APRS POSITION')).value, '12.5,-45.5');
  await r.key('LAMP');
  await r.rx('145.825', true);
} finally {
  r.end();
}
console.log('APRS app and VFO received AX.25, including a message, with checked FCS and binary TNC snapshots');
console.log('PL/EU default, US AUTO, manual value, restart, original VFO and APRS modulation passed');

const legacy = await buildExtra('aprs', site);
const legacyFile = extImage([legacy], 'build/tmp/aprs_legacy.bin', null, true);
const flash = readFileSync(legacyFile), app = 0x101000;
const record = app + (flash[app + 14] - 2) * 0x1000;
const value = Buffer.alloc(4);
value.writeUInt32LE(14481200);
flash.write('ADA1', record);
flash.writeUInt32LE(1, record + 4);
flash.writeUInt32LE(0x46525031, record + 8);  // v1.5 FREQ_KEY
flash.writeUInt32LE(crc32(value), record + 12);
flash.writeUInt16LE(value.length, record + 16);
value.copy(flash, record + 20);
writeFileSync(legacyFile, flash);

r = new Emu(legacyFile);
try {
  const have = await radioInfo(r);
  assert.equal(have.ext.find(m => m.name === 'APRS').ver, 0x0105);
  const update = forShelf(sq3a.data, have, sq3a.name, code);
  await askRadio(r, false, 1, 'TEST', []);
  assert.equal(await waitMenu(r), 'go');
  const cmd = r.cmd.bind(r);
  r.cmd = (c) => c === 'up done' ? [] : cmd(c);
  await install(r, have, null, { system: false, mods: [update] });
  r.cmd = cmd;
  await r.dump('build/tmp/aprs_migration.bin');
} finally {
  r.end();
}
r = new Emu('build/tmp/aprs_migration.bin');
try {
  assert.equal((await radioInfo(r)).ext.find(m => m.name === 'APRS').ver, appVersion);
  await r.select('LAMP PRESS', 'APRS');
  await r.key('LAMP');
  await r.rx('144.812', true);
  await r.key('EXIT');
  assert.equal((await r.row('APRS FREQUENCY')).value, '144.812');
} finally {
  r.end();
}
console.log('Upgrade from APRS 1.5 preserves and migrates its manual frequency');
