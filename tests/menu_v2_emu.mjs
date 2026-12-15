// Radio keypad, localized Menu v2 and SQ3A preference persistence in the built system.
// SQ3A_FW_DIR=build/fw node tests/menu_v2_emu.mjs
import { spawn } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import assert from 'node:assert/strict';
import { LineLink } from '../web/lib/remote.js';
import { decodeChannel, encodeChannel, newChannel } from '../web/lib/cps.js';
import { readConf, readSection, putSetting } from '../web/lib/settings.js';

const dir = 'build/tmp/menu-v2';
const legacy = dir + '/legacy.bin', cancelled = dir + '/cancelled.bin', classic = dir + '/classic.bin';
const sq3aOffset = 0xA800 + 9 * 32;
mkdirSync(dir, { recursive: true });

class Radio extends LineLink {
  constructor(ext) {
    super();
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa',
      '--dir', process.env.SQ3A_FW_DIR || 'build/fw', '--ext', ext, '--serve', '--lcd'],
    { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.proc.stdout }).on('line', l => {
      assert(!l.startsWith('EXT WRITE OUTSIDE'), l);
      if (l.startsWith('#lcd ')) {
        const pixels = l.split(' ')[2];
        if (pixels !== 'same') this.pixels = Buffer.from(pixels, 'hex');
      }
      if (l !== '.' && !l.startsWith('#')) this.gotText(l + '\n');
    });
  }
  async write(bytes) { this.proc.stdin.write(new TextDecoder().decode(bytes).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(text) { return super.cmd(text, 300000); }
  async time() { return Number(/up_ms (\d+)/.exec((await this.cmd('state'))[0])[1]); }
  async keys(...keys) {
    for (const key of keys) {
      await this.cmd(`key ${key} 70`);
      const start = await this.time();
      while (await this.time() - start < 230) await this.cmd('ping');
    }
  }
  async screen(...wanted) {
    const text = (await this.cmd('screen')).map(line => line.split('|')[1]).join('\n');
    const compact = text.replace(/\s/g, '');
    for (const term of wanted) assert(compact.includes(term.replace(/\s/g, '')), `missing "${term}" on\n${text}`);
    return compact;
  }
  async save(path) {
    this.proc.stdin.write(`EXT ${path}\n`);
    for (let i = 0; i < 5; i++) await this.cmd('ping');
  }
  async background() {
    this.proc.stdin.write('LCD\n');
    await this.cmd('ping');
    let white = 0, black = 0;
    for (let i = 0; i < this.pixels.length; i += 2) {
      const color = this.pixels.readUInt16BE(i);
      if (color === 0xffff) white++;
      else if (color === 0) black++;
    }
    assert(Math.max(white, black) > this.pixels.length / 4, 'background covers most of the LCD');
    return white > black ? 0xffff : 0;
  }
  async configure(values) {
    for (const section of (await readConf(this)).sections)
      for (const row of await readSection(this, section.id))
        if (Object.hasOwn(values, row.name)) await putSetting(this, row.id, values[row.name]);
  }
  stop() { this.proc.kill(); }
}

const image = Buffer.alloc(0x200000, 255);
image.set(encodeChannel(newChannel({ name: 'TEST', rx: 43920000, tx: 43160000, scan: false, hasExt: true })));
image.fill(0, sq3aOffset, sq3aOffset + 32);
image.write('SQL1', sq3aOffset);
image[sq3aOffset + 4] = 1;   // Polish from an older version, with no menu preference
writeFileSync(legacy, image);
const english = dir + '/power-en.bin';
const englishImage = Buffer.from(image);
englishImage[sq3aOffset + 4] = 0;
writeFileSync(english, englishImage);

let radio = new Radio(legacy);
try {
  await radio.keys('MENU', '0', '1', 'MENU');
  await radio.screen('MENU V2', 'STOTLIWO', 'ODBIORU W MHZ', 'MENU OK');
  await radio.keys('EXIT');
  assert(!(await radio.screen('STOTLIWO')).includes('MENU V2'.replace(/\s/g, '')));
  console.log('ok: legacy flash starts in Polish Menu v2, EXIT returns to the list');

  await radio.keys('EXIT', '2', '0', '3', 'MENU');
  const first = await radio.screen('MENU V2', 'TRYB ODS', 'MENU OK');
  await radio.keys('UP');
  const second = await radio.screen('MENU V2', 'TRYB ODS', 'MENU OK');
  const help = text => text.match(/NAASKANUJE|SPRAWDZANAPRZEMIENNIE|POKAZUJEOBA|POKAZUJEINAS/)?.[0];
  assert(help(first) && help(second) && help(first) !== help(second), 'the description follows the watch mode');
  await radio.keys('EXIT', 'EXIT', 'EXIT', 'VM', 'MENU', '1', '1', '2', 'MENU');
  await radio.screen('MENU V2', 'DO ZWYK', 'SKANOWANIA');
  const before = await radio.screen();
  await radio.keys('UP');
  assert.notEqual(await radio.screen(), before, 'Scan Add displays the pending change');
  await radio.keys('EXIT');
  assert(!(await radio.screen()).includes('MENUV2'));
  await radio.save(cancelled);
  assert.equal(decodeChannel(readFileSync(cancelled).subarray(0, 32)).scan, false);
  await radio.keys('MENU', 'UP', 'MENU');
  console.log('ok: Watch Mode changes the help and Scan Add can be cancelled or saved');

  await radio.keys('EXIT', 'UP', 'UP', 'MENU', 'UP', 'UP', 'UP', 'UP', 'UP', 'MENU');
  await radio.screen('MENU V2', 'WERSJA MENU', 'V2 Z OPISEM');
  await radio.keys('DOWN');
  await radio.screen('MENU V2', 'WERSJA MENU', 'V1 KLASYCZNE');
  await radio.keys('EXIT', 'MENU');
  await radio.screen('MENU V2', 'WERSJA MENU', 'V2 Z OPISEM');
  await radio.keys('DOWN', 'MENU');
  await radio.screen('WERSJA MENU', 'V1 KLASYCZNE');
  await radio.save(classic);
  const saved = readFileSync(classic);
  assert.equal(saved[sq3aOffset + 18], 1, 'classic choice stored in flash');
  assert.equal(decodeChannel(saved.subarray(0, 32)).scan, true, 'Scan Add stored in the channel');
  console.log('ok: EXIT cancels the draft and MENU saves the classic preference');
} finally {
  radio.stop();
}

const daylight = dir + '/daylight.bin';
radio = new Radio(english);
try {
  await radio.keys('MENU', 'UP', 'UP', 'MENU', ...Array(11).fill('DOWN'), 'MENU');
  await radio.screen('DAYLIGHT DISPLAY', 'WHITE BACKGROUND', 'BUTTON MAP');
  await radio.keys('UP', 'MENU', ...Array(12).fill('DOWN'), 'MENU', 'MENU');
  await radio.screen('= PRESS', 'NONE');
  await radio.keys(...Array(15).fill('UP'));
  await radio.screen('= PRESS', 'DAYLIGHT DISPLAY');
  await radio.keys('MENU', 'EXIT', 'EXIT', 'EXIT');
  assert.equal(await radio.background(), 0xffff, 'daylight paints the main screen white');
  await radio.save(daylight);
  assert.equal(readFileSync(daylight)[sq3aOffset + 22], 1, 'daylight is stored in SQL1');
} finally {
  radio.stop();
}

radio = new Radio(daylight);
try {
  await radio.cmd('ping');
  assert.equal(await radio.background(), 0xffff, 'daylight is restored at startup');
  await radio.keys('EQ');
  await radio.screen('DAYLIGHT OFF');
  assert.equal(await radio.background(), 0, 'shortcut restores the default skin');
  await radio.keys('EQ');
  await radio.screen('DAYLIGHT ON');
  assert.equal(await radio.background(), 0xffff, 'the same shortcut restores daylight');
} finally {
  radio.stop();
}
console.log('ok: Daylight Display changes the LCD palette, persists and toggles from the assigned button');

radio = new Radio(legacy);
try {
  await radio.keys('MENU');
  await radio.screen('01/07', '06 SYSTEM', '07 O RADIU');
  await radio.keys('6');
  const system = await radio.screen('01/', 'WZMOCN. MIKR.');
  const systemTotal = Number(/01\/(\d{2})/.exec(system)[1]);
  assert(systemTotal >= 31 && systemTotal < 35, 'System counter includes only its visible rows');
  await radio.keys('0');
  await radio.screen('0_');
  await radio.keys('7');
  await radio.screen('07/' + systemTotal, 'POD');
  await radio.keys('9', '9');
  await radio.screen('07/' + systemTotal, 'POD');
  await radio.keys('2', '4', 'MENU');
  await radio.screen('01/07', '= KR');
  await radio.keys('EXIT');
  await radio.screen('24/' + systemTotal, 'MAPA KLAW');
  await radio.keys('EXIT', '2');
  await radio.screen('01/18');
  await radio.keys('0', '7');
  await radio.screen('07/18');
  await radio.keys('EXIT', '1');
  await radio.screen('01/14');
  await radio.keys('0', '6');
  await radio.screen('06/14', 'P TX/RX');
  await radio.keys('1', 'MENU');
  await radio.screen('01/14');
  await radio.keys('EXIT', '7');
  assert.match((await radio.cmd('state'))[0], /screen ABOUT/);
  console.log('ok: category shortcuts, per-section numbers, local lookup, invalid input and nested return');
} finally {
  radio.stop();
}

for (const [file, name, pause, continuous, wake] of [
  [legacy, 'OSZCZ', 'PRZERWA', 'W CZUWANIU', 'KLAWISZ, PTT LUB'],
  [english, 'BAT SAVE', 'PAUSE', 'CONTINUOUS LISTENING', 'A KEY, PTT OR A'],
]) {
  radio = new Radio(file);
  try {
    await radio.configure({ 'BAT SAVE': 3, SLEEP: 1 });
    await radio.keys('MENU', 'UP', 'UP', 'MENU', ...Array(14).fill('DOWN'), 'MENU'); // System → Battery save
    for (const ms of [400, 200, 100]) {
      await radio.screen('MENU V2', name, `${pause} ${ms} MS`, '100 MS');
      await radio.keys('DOWN');
    }
    await radio.screen('MENU V2', name, continuous);
    await radio.keys('EXIT', 'DOWN', 'MENU');
    await radio.screen('MENU V2', '1 MIN', 'RX 200 MS', '3 S', wake);
  } finally { radio.stop(); }
}
console.log('ok: Polish and English descriptions follow the selected battery-save ratio and show the sleep cycle');

radio = new Radio(classic);
try {
  await radio.keys('MENU', '0', '1', 'MENU');
  const editor = await radio.screen('STOTLIWO');
  assert(!editor.includes('MENUV2') && !editor.includes('ODBIORUWMHZ'));
  console.log('ok: after power-on, Classic is restored');
  await radio.keys('EXIT', 'EXIT', 'UP', 'UP', 'MENU', 'UP', 'UP', 'UP', 'UP', 'UP', 'MENU', 'UP', 'MENU');
  await radio.keys('DOWN', 'MENU', 'UP');
  await radio.screen('MENU V2', 'LANGUAGE', 'ENGLISH', 'SELECTS THE LANGUAGE');
  console.log('ok: V2 is selectable in Classic and the help changes to English with the radio language');
} finally {
  radio.stop();
}
