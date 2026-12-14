// SQ3A_FW_DIR=build/fw node tests/skins_emu.mjs build/skins-check/ext.bin
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { readFileSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import '../web/skins.js';

const flash = process.argv[2];
const saved = flash + '.saved';
const roles = ['paper', 'surface', 'ink', 'muted', 'rule', 'radio', 'accent', 'ok', 'bad', 'warn'];
const rgb565 = hex => {
  const [r, g, b] = [1, 3, 5].map(i => parseInt(hex.slice(i, i + 2), 16));
  return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
};

class Radio extends LineLink {
  constructor(ext) {
    super();
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir',
      process.env.SQ3A_FW_DIR || 'build/fw', '--ext', ext, '--serve', '--lcd'], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.proc.stdout }).on('line', line => {
      assert(!line.startsWith('EXT WRITE OUTSIDE'), line);
      if (line !== '.' && !line.startsWith('#')) this.gotText(line + '\n');
    });
  }
  async write(bytes) { this.proc.stdin.write(new TextDecoder().decode(bytes).replace(/\r\n/g, '\n') + '\n\n'); }
  cmd(text) { return super.cmd(text, 300000); }
  async time() { return Number(/up_ms (\d+)/.exec((await this.cmd('state'))[0])[1]); }
  async wait(ms) { const start = await this.time(); while (await this.time() - start < ms) await this.cmd('ping'); }
  async key(key) { await this.cmd('key ' + key + ' 70'); await this.wait(260); }
  async save() { this.proc.stdin.write('EXT ' + saved + '\n'); await this.cmd('ping'); }
  async open() {
    for (let i = 0; i < 4 && !(await this.cmd('state'))[0].includes('screen MAIN'); ++i) await this.key('EXIT');
    await this.key('EQ');
    assert((await this.cmd('state'))[0].includes('app SKINS'), 'opens the radio app');
  }
  stop() { this.proc.kill(); }
}

let radio = new Radio(flash);
try {
  const map = (await readConf(radio)).sections.find(section => section.name === 'BUTTON MAP');
  const key = (await readSection(radio, map.id)).find(row => row.name === '= PRESS');
  await putSetting(radio, key.id, (await readOptions(radio, key)).indexOf('SKINS'));
  for (const skin of globalThis.SQ3A_SKINS) {
    await radio.open();
    await radio.key('DOWN');
    await radio.key('3');
    assert((await radio.cmd('screen')).join('\n').includes(skin.en.toUpperCase()));
    await radio.key('MENU');
    assert(!(await radio.cmd('state'))[0].includes('app SKINS'), 'apply succeeds and closes the app');
    await radio.save();
    const record = readFileSync(saved);
    assert.deepEqual(roles.map((_, i) => record.readUInt16LE(0xB006 + 2 * i)), roles.map(role => rgb565(skin[role])));
    await radio.wait(1100);
    console.log('ok: saved', skin.en);
  }
} finally {
  radio.stop();
}

radio = new Radio(saved);
try {
  await radio.open();
  await radio.key('DOWN');    // restored last applied palette, followed by factory colors
  await radio.key('MENU');
  assert(!(await radio.cmd('state'))[0].includes('app SKINS'), 'factory switch succeeds');
  await radio.save();
  const record = readFileSync(saved);
  assert.equal(record.readUInt16LE(0xB006), 0);
  console.log('ok: palette survives restart and factory colors can be restored');
} finally {
  radio.stop();
}
