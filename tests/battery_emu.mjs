// Installs the Battery add-on through the programmer and opens it on an emulated radio.
// SQ3A_FW_DIR=build/fw SQ3A_SITE=build/site node tests/battery_emu.mjs
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { askRadio, install, radioInfo, waitMenu } from '../web/lib/updater.js';
import { readConf, readOptions, readSection, putSetting } from '../web/lib/settings.js';
import { codeOf } from '../web/lib/ours.js';
import { forShelf, hasNeeds } from '../web/lib/userapp.js';
import { buildCode } from './userbuild.mjs';

const site = process.env.SQ3A_SITE || 'build/site';
const dir = process.env.SQ3A_FW_DIR || 'build/fw';
const kind = process.env.SQ3A_KIND || 'nrf';
const app = 'apps/sq3a/battery';
const manifest = JSON.parse(readFileSync(app + '/manifest.json', 'utf8'));
const code = codeOf({ manifest, code: readFileSync(app + '/battery.c', 'utf8') });
const bin = await buildCode(code, site);
assert.equal(bin.name, 'BATTERY');
const older = { 'src/module/api.S': '.globl BATTERY_Millivolts\n' };
assert(!hasNeeds(older, code), 'the old firmware is ineligible');
console.log(`Battery add-on compiled with the programmer toolchain (${bin.size} bytes)`);

class Emu extends LineLink {
  constructor(ext) {
    super();
    this.process = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', dir,
      '--serve', '--calib', '--lcd', '--texts', '--boot-adc', '718', ...(ext ? ['--ext', ext] : [])],
    { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.process.stdout }).on('line', line => {
      if (line.startsWith('EXT WRITE OUTSIDE')) assert.fail(line);
      if (line.startsWith('#lcd ')) this.lcd = line.split(' ')[2];
      if (line !== '.' && line[0] !== '#') this.gotText(line + '\n');
    });
  }
  async write(bytes) {
    const text = new TextDecoder().decode(bytes).replace(/\r\n/g, '\n');
    this.process.stdin.write(text + '\n\n' + (text.startsWith('!up state') ? 'KEY 5\n' + '\n'.repeat(30) : ''));
  }
  cmd(text) { return super.cmd(text, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async screen() { return (await this.cmd('screen')).join('\n'); }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async wait(ms) {
    const from = await this.up();
    while (await this.up() - from < ms)
      for (let i = 0; i < 10; i++) await this.cmd('ping');
  }
  async control(line) { this.process.stdin.write(line + '\n'); await this.cmd('ping'); }
  async key(name) { await this.cmd(`key ${name} 80`); await this.wait(260); }
  async setting(name, value) {
    for (const section of (await readConf(this)).sections) {
      const row = (await readSection(this, section.id)).find(x => x.name === name);
      if (row) return putSetting(this, row.id, typeof value === 'string' && row.kind === 'list'
        ? (await readOptions(this, row)).indexOf(value) : value);
    }
    assert.fail('Missing setting ' + name);
  }
  async shot(name) {
    await this.control('LCD');
    assert.equal(this.lcd.length, 128 * 128 * 4);
    mkdirSync('build/ui', { recursive: true });
    writeFileSync(`build/ui/battery_${kind}_${name}.hex`, this.lcd);
  }
  end() {
    this.process.stdin.end('QUIT\n');
    this.process.kill();
  }
}

let r = new Emu();
try {
  const have = await radioInfo(r);
  await askRadio(r, false, 1, 'BATTERY', []);
  assert.equal(await waitMenu(r), 'go');
  const cmd = r.cmd.bind(r);
  r.cmd = async line => line === 'up done' ? [] : cmd(line);
  await install(r, have, null, { system: false, mods: [forShelf(bin.data, have, bin.name, code)] });
  r.cmd = cmd;
  mkdirSync('build/tmp', { recursive: true });
  const ext = `build/tmp/battery_${kind}_ext.bin`;
  await r.control(`EXT ${ext}`);
  r.end();
  r = new Emu(ext);
  assert((await radioInfo(r)).ext.some(x => x.name === 'BATTERY'), 'Battery is on the shelf after restart');
  await r.setting('BACKLIGHT', 'ALWAYS');
  await r.setting('SLEEP', 0);
  await r.setting('BAT SAVE', 0);
  await r.setting('FREQUENCY', '145.520');
  await r.setting('LAMP PRESS', 'BATTERY');
  await r.key('LAMP');
  assert((await r.state()).includes('app BATTERY'), 'the add-on can be opened from a regular shortcut');
  assert.match(await r.screen(), /NO DISCHARGE TREND/);
  await r.key('EXIT');

  for (let i = 0; i < 7; i++) {
    await r.control(`BATT ${718 - 6 * i}`);
    await r.wait(5000);
    await r.control('ELAPSE 300000');
  }
  await r.control('RX 14552000');
  await r.wait(2600);
  await r.control('RX 0');
  await r.control('PTT a 500');
  await r.wait(600);
  await r.setting('LANGUAGE', 0);
  await r.key('LAMP');
  await r.key('DOWN');
  assert.match(await r.screen(), /HISTORY \(%\)/);
  await r.shot('history_en');
  await r.key('EXIT');
  await r.setting('LANGUAGE', 1);
  await r.key('LAMP');
  assert.match(await r.screen(), /SZAC\. CZAS PRACY[^\n]*\n[^|]+\|\d+(?: H \d+)? MIN/);
  await r.shot('status_pl');
  await r.key('DOWN');
  assert.match(await r.screen(), /HISTORIA \(%\)/);
  await r.shot('history_pl');
  await r.key('DOWN');
  const usage = await r.screen();
  assert.match(usage, /NAD\.\s+0:00:0[1-9]/);
  assert.match(usage, /ODB\.\s+0:00:0[2-9]/);
  assert.match(usage, /CZUWANIE\s+0:(?:00:[1-5]\d|0[1-9]:\d\d)/);
  await r.shot('usage_pl');
  await r.key('DOWN');
  assert.match(await r.screen(), /KALIBRACJA[\s\S]*BAZOWY[\s\S]*WSKAZANIE/);
  await r.shot('calibration_pl');
  console.log('Voltage, estimate after closed-app history, RX/TX/standby time and calibration pages verified');
} finally {
  r.end();
}
