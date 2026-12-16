// node tests/smeter_emu.mjs (after building the NRF firmware)
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { encodeChannel, newChannel } from '../web/lib/cps.js';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, putSetting } from '../web/lib/settings.js';

class Radio extends LineLink {
  constructor(flash) {
    super();
    this.green = false;
    this.pulses = 0;
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', process.env.SQ3A_FW_DIR || 'build/fw', '--serve', '--lcd', '--pins', '--ext', flash],
      { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.proc.stdout }).on('line', line => {
      if (line.startsWith('@')) this.gotText(line + '\n');
      if (line.startsWith('#pb ')) {
        const green = Boolean(Number.parseInt(line.slice(4), 16) & (1 << 9));
        if (green && !this.green) this.pulses++;
        this.green = green;
      }
    });
  }

  cmd(line) {
    return super.cmd(line, 120000);
  }

  async write(bytes) {
    this.proc.stdin.write(new TextDecoder().decode(bytes).replace(/\r\n/, '\n') + '\n\n');
  }

  async signal(freq, raw = 180) {
    this.proc.stdin.write(`RX ${freq} ${raw}\n`);
    await this.cmd('ping');
  }

  async saveFlash(path) {
    this.proc.stdin.write(`EXT ${path}\n`);
    await this.cmd('ping');
  }

  async section(name) {
    const conf = await readConf(this);
    return readSection(this, conf.sections.find(s => s.name === name).id);
  }

  async pulseGap() {
    const observed = [];
    let seen = this.pulses, start;
    while (observed.length < 2) {
      const [row] = await this.cmd('state');
      const now = Number(/up_ms (\d+)/.exec(row)[1]);
      start ??= now;
      if (now - start > 5500) break;
      if (this.pulses !== seen) {
        observed.push(now);
        seen = this.pulses;
      }
    }
    assert.equal(observed.length, 2, 'two green LED pulses');
    return observed[1] - observed[0];
  }

  async readouts(expected) {
    let result;
    for (let i = 0; i < 180; i++) {
      const screen = await this.cmd('screen');
      result = screen.flatMap(row => {
        const level = row.match(/(?:-?\d+ DBM|\bS\d(?:\+\d{2})?)\s*\|$/);
        return level ? [row.slice(0, 2) + ' ' + level[0].slice(0, -1).trimEnd()] : [];
      });
      if (result.length === expected.length && result.every((line, n) => line === expected[n])) break;
    }
    assert.deepEqual(result, expected);
  }
}

function reading(panel, dbm, units) {
  const [header, scale] = { A: ['10', '18'], B: ['44', '4C'], single: ['10', '18'] }[panel];
  return [...(units ? [header + ' ' + units] : []), ...(dbm != null ? [scale + ' ' + dbm + ' DBM'] : [])];
}

const flash = Buffer.alloc(0x200000, 0xFF);
flash.set(encodeChannel(newChannel({ rx: 43350000, name: 'SCAN B' })));
flash.fill(0, 0xA920, 0xA940);
flash.write('SQL1', 0xA920); // settings saved by a version without the S-meter switch
mkdirSync('build/tmp', { recursive: true });
const filename = 'build/tmp/smeter.bin';
writeFileSync(filename, flash);

let radio = new Radio(filename);
try {
  const rows = [];
  for (const section of ['CHANNEL', 'SCAN', 'SYSTEM', 'APPEARANCE'])
    rows.push(...await radio.section(section));
  const set = (name, value) => putSetting(radio, rows.find(row => row.name === name).id, value);
  assert.equal(rows.find(row => row.name === 'S-METER').value, 'S + DBM');
  assert.equal(rows.find(row => row.name === 'S-METER STYLE').value, 'AUTOMATIC');
  assert.equal(rows.find(row => row.name === 'S-METER RATE').value, 'LIVE');

  await set('WATCH MODE', 1);          // both panels, only the selected side receives
  await set('A/B', 0);
  await set('FREQUENCY', '145.520');
  await set('A/B', 1);
  await set('FREQUENCY', '433.500');
  await set('A/B', 0);
  await radio.signal(14552000, 154);   // -83 dBm = S9+10
  await radio.readouts(reading('A', -83, 'S9+10'));
  await radio.signal(14552000, 150);   // -85 dBm, a 2 dB step
  await radio.readouts(reading('A', -85, 'S9'));
  for (const raw of [148, 150, 148, 150, 148, 150]) {
    await radio.signal(14552000, raw);
    const [state] = await radio.cmd('state');
    assert.match(state, raw === 148 ? /rssi -86 carrier/ : /rssi -85 carrier/);
    const screen = await radio.cmd('screen');
    assert.ok(screen.some(row => /^18\|\s*-85 DBM\s*\|/.test(row)),
      'The short 1 dB change should be invisible: ' + state);
  }
  await radio.signal(14552000, 148);
  await radio.readouts(reading('A', -86, 'S9'));
  console.log('The main screen holds -85 for alternating RSSI and shows -86 once steady.');
  await radio.signal(14552000, 134);   // -93 dBm = S9
  await radio.readouts(reading('A', -93, 'S9'));
  await radio.signal(0);
  await radio.readouts([]);
  console.log('The main screen shows the level on A, updates it, and clears it when the signal ends.');

  await set('WATCH MODE', 2);          // Dual Watch, the signal is only on B
  await radio.signal(43350000, 110);   // -105 dBm = S7
  await radio.readouts(reading('B', -105, 'S7'));
  console.log('Dual Watch places the level only on the receiving side B.');

  await set('WATCH MODE', 3);          // Multiwatch VFO-B, the signal is in the B scan list
  await radio.signal(43350000, 174);   // a new level on the scanned channel
  await radio.readouts(reading('B', -73, 'S9+20'));
  // Sample the first frame of each poll. Waiting for the expected value would hide short dropouts.
  const uptime = row => Number(/up_ms (\d+)/.exec(row)[1]);
  const start = uptime((await radio.cmd('state'))[0]);
  for (;;) {
    const [state] = await radio.cmd('state');
    assert.ok(state.includes('freq 433.500'), 'The receiver stays tuned to B while its squelch is open');
    const screen = await radio.cmd('screen');
    assert.ok(screen.some(row => /^4C\|\s*-73 DBM\s*\|/.test(row)), 'B level disappeared during reception: ' + state);
    if (uptime(state) - start > 1500) break;
  }
  await radio.signal(0);
  await radio.readouts([]);
  await radio.signal(43350000, 134);
  await radio.readouts(reading('B', -93, 'S9'));
  await radio.signal(14552000, 154);
  await radio.readouts(reading('A', -83, 'S9+10'));
  console.log('Multiwatch holds B while it receives, clears on signal loss and follows A on takeover.');

  await set('WATCH MODE', 0);          // Single VFO, 29 MHz uses the HF reference
  await set('FREQUENCY', '29.600');
  await radio.signal(2960000, 174);    // -73 dBm = S9 on HF
  await radio.readouts(reading('single', -73, 'S9'));
  console.log('Single VFO shows the reading using the HF S9 reference.');

  assert.equal((await set('S-METER', 0)).value, 'OFF');
  await radio.readouts([]);
  const saved = 'build/tmp/smeter-off.bin';
  await radio.saveFlash(saved);
  radio.proc.kill();

  radio = new Radio(saved);
  const smeter = (await radio.section('APPEARANCE')).find(row => row.name === 'S-METER');
  assert.equal(smeter.value, 'OFF');
  await set('WATCH MODE', 1);
  await set('FREQUENCY', '145.520');
  await radio.signal(14552000, 154);
  await radio.readouts([]);
  assert.equal((await set('S-METER', 1)).value, 'S + DBM');
  await radio.readouts(reading('A', -83, 'S9+10'));
  assert.equal((await set('S-METER STYLE', 1)).value, 'THIN');
  await radio.readouts(reading('A', -83, 'S9+10'));
  assert.equal((await set('S-METER STYLE', 2)).value, 'THICK');
  await radio.readouts(reading('A', -83, 'S9+10'));
  assert.equal((await set('S-METER', 2)).value, 'S ONLY');
  await radio.readouts(reading('A', null, 'S9+10'));
  assert.equal((await set('S-METER', 3)).value, 'DBM ONLY');
  await radio.readouts(reading('A', -83, null));
  assert.equal((await set('S-METER RATE', 10)).value, '1000 MS');
  await radio.signal(0);
  await radio.readouts([]);
  await radio.signal(14552000, 154);
  await radio.readouts(reading('A', -83, null));
  await radio.signal(14552000, 114);
  const soon = await radio.cmd('screen');
  assert.ok(soon.some(row => /^18\|\s*-83 DBM\s*\|/.test(row)), '1000 ms window holds the previous reading');
  await radio.readouts(reading('A', -103, null));
  assert.equal((await set('S-METER RATE', 3)).value, '300 MS');
  const led = rows.find(row => row.name === 'LED INTERVAL');
  assert.equal(led.value, '5S');
  assert.equal((await set('LED INTERVAL', 11)).value, '12S');
  const enabled = 'build/tmp/smeter-on.bin';
  await radio.saveFlash(enabled);
  radio.proc.kill();

  radio = new Radio(enabled);
  const display = await radio.section('APPEARANCE');
  assert.equal(display.find(row => row.name === 'S-METER').value, 'DBM ONLY');
  assert.equal(display.find(row => row.name === 'S-METER RATE').value, '300 MS');
  assert.equal(display.find(row => row.name === 'S-METER STYLE').value, 'THICK');
  assert.equal((await radio.section('SYSTEM')).find(row => row.name === 'LED INTERVAL').value, '12S');
  console.log('All four readout modes work. The selected display, S-meter rate and LED interval survive restart.');
  await set('BAT SAVE', 0);
  await set('LED INTERVAL', 1);
  await set('AWAKE LED', 1);
  const gap = await radio.pulseGap();
  assert.ok(Math.abs(gap - 2000) <= 100, `the green indicator repeats at 2 s (${gap} ms)`);
  console.log(`The green status LED pulses at the configured interval (${gap} ms by emulator sampling).`);
} finally {
  radio.proc.kill();
}
