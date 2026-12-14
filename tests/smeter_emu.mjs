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
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--serve', '--lcd', '--ext', flash],
      { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.proc.stdout }).on('line', line => {
      if (line.startsWith('@')) this.gotText(line + '\n');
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

  async readouts(expected) {
    let result;
    for (let i = 0; i < 80; i++) {
      const screen = await this.cmd('screen');
      result = screen.filter(row => row.includes(' DBM')).map(row => row.replace(/\s+/g, ' '));
      if (result.length === expected.length && result.every((line, n) => line === expected[n])) break;
    }
    assert.deepEqual(result, expected);
  }
}

const flash = Buffer.alloc(0x200000, 0xFF);
flash.set(encodeChannel(newChannel({ rx: 43350000, name: 'SCAN B' })));
mkdirSync('build/tmp', { recursive: true });
const filename = 'build/tmp/smeter.bin';
writeFileSync(filename, flash);

const radio = new Radio(filename);
try {
  const conf = await readConf(radio);
  const rows = [];
  for (const section of conf.sections.filter(s => ['CHANNEL', 'SCAN'].includes(s.name)))
    rows.push(...await readSection(radio, section.id));
  const set = (name, value) => putSetting(radio, rows.find(row => row.name === name).id, value);

  await set('WATCH MODE', 1);          // both panels, only the selected side receives
  await set('A/B', 0);
  await set('FREQUENCY', '145.520');
  await set('A/B', 1);
  await set('FREQUENCY', '433.500');
  await set('A/B', 0);
  await radio.signal(14552000, 154);   // -83 dBm = S9+10
  await radio.readouts(['18| S9+10 -83 DBM|']);
  await radio.signal(14552000, 134);   // -93 dBm = S9
  await radio.readouts(['18| S9 -93 DBM|']);
  await radio.signal(0);
  await radio.readouts([]);
  console.log('The main screen shows the level on A, updates it, and clears it when the signal ends.');

  await set('WATCH MODE', 2);          // Dual Watch, the signal is only on B
  await radio.signal(43350000, 110);   // -105 dBm = S7
  await radio.readouts(['4C| S7 -105 DBM|']);
  console.log('Dual Watch places the level only on the receiving side B.');

  await set('WATCH MODE', 3);          // Multiwatch VFO-B, the signal is in the B scan list
  await radio.signal(43350000, 174);   // a new level on the scanned channel
  await radio.readouts(['4C| S9+20 -73 DBM|']);
  console.log('Multiwatch also places the scanned channel reading on B.');

  await set('WATCH MODE', 0);          // Single VFO, 29 MHz uses the HF reference
  await set('FREQUENCY', '29.600');
  await radio.signal(2960000, 174);    // -73 dBm = S9 on HF
  await radio.readouts(['20| S9 -73 DBM|']);
  console.log('Single VFO shows the reading using the HF S9 reference.');
} finally {
  radio.proc.kill();
}
