// SQ3A_SITE_DIR=build/site SQ3A_FW_DIR=build/fw node tests/skins_emu.mjs
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { readFileSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { codeOf } from '../web/lib/ours.js';
import { buildCode, extImage } from './userbuild.mjs';

const palettes = JSON.parse(readFileSync('apps/sq3a/skins/palettes.json', 'utf8'));
const site = process.env.SQ3A_SITE_DIR || 'build/site';
const app = JSON.parse(readFileSync(`${site}/apps/index.json`, 'utf8')).apps.find(a => a.manifest.name === 'SKINS');
const flash = process.argv[2] || extImage([await buildCode(codeOf(app), site)], 'build/tmp/skins_ext.bin', null, true);
const saved = flash + '.saved';
const roles = ['bg', 'bar', 'text', 'dim', 'faint', 'accent', 'info', 'rx', 'tx', 'warn'];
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
  async screen() { return (await this.cmd('screen')).join('\n'); }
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
  for (const skin of palettes) {
    await radio.open();
    await radio.key('DOWN');
    await radio.key('3');
    assert((await radio.screen()).includes(skin.en.toUpperCase()));
    await radio.key('MENU');
    assert(!(await radio.cmd('state'))[0].includes('app SKINS'), 'apply succeeds and closes the app');
    await radio.save();
    const record = readFileSync(saved);
    assert.deepEqual(roles.map((_, i) => record.readUInt16LE(0xB006 + 2 * i)), roles.map(role => rgb565(skin.colors[role])));
    await radio.wait(1100);
    console.log('ok: saved', skin.en);
  }
} finally {
  radio.stop();
}

async function createSkin(radio, keys, rejectEmpty = false) {
  await radio.open();
  await radio.key('3');
  await radio.key('0');
  assert((await radio.screen()).includes('EDIT SKIN'));
  await radio.key('MENU');
  await radio.key('2');
  assert((await radio.screen()).includes(`R ${rejectEmpty ? 8 : 9}/31`), 'the coarse key increases the RGB component by eight');
  await radio.key('8');         // coarse adjustments are reversible
  await radio.key('UP');        // raise the red component of the background by one RGB565 step
  await radio.key('MENU');
  await radio.key('0');
  assert((await radio.screen()).includes('SAVE SKIN'));
  await radio.key('MENU');
  if (rejectEmpty) {
    await radio.key('MENU');
    assert((await radio.screen()).includes('ENTER A NAME'));
  }
  for (const key of keys) await radio.key(key);
  await radio.key('MENU');
  assert((await radio.screen()).includes('SKIN SAVED'));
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

  await createSkin(radio, ['2', '#', '3'], true); // A3
  await radio.save();
  assert.equal(readFileSync(saved).readUInt16LE(0xB006), 0, 'saving a custom skin does not apply its colors');
  await radio.key('MENU');
  await radio.save();
  assert.equal(readFileSync(saved).readUInt16LE(0xB006), 0x0800, 'applying A3 changes the background');
  await radio.wait(6000); // storage rate limits belong to this installed app, even after it closes
  await createSkin(radio, ['5', '#', '2']); // J2, one more red step
  await radio.key('EXIT');
  await radio.save();
  console.log('ok: created two named skins independently of the active palette');
} finally {
  radio.stop();
}

radio = new Radio(saved);
try {
  await radio.open();
  assert((await radio.screen()).includes('A3'), 'the active custom skin is named A3 after restart');
  await radio.key('DOWN'); // A3 is applied, J2 is next on the list
  assert((await radio.screen()).includes('J2'), 'the next saved name is J2 after restart');
  await radio.key('MENU');
  await radio.save();
  assert.equal(readFileSync(saved).readUInt16LE(0xB006), 0x1000, 'the second saved skin is applied after restart');

  await radio.open();
  await radio.key('*');     // edit the selected J2
  await radio.key('MENU');
  await radio.key('UP');
  await radio.key('MENU');
  await radio.key('EXIT');  // discard the draft
  await radio.key('UP');
  await radio.key('MENU');
  await radio.save();
  assert.equal(readFileSync(saved).readUInt16LE(0xB006), 0x0800, 'the first skin is still separate from the second');
  await radio.wait(1100);
  await radio.open();
  await radio.key('DOWN');
  await radio.key('MENU');
  await radio.save();
  assert.equal(readFileSync(saved).readUInt16LE(0xB006), 0x1000, 'leaving the editor without saving preserves the old colors');
  console.log('ok: two skins survive reboot, can be reapplied and keep their colors when an edit is discarded');
} finally {
  radio.stop();
}
