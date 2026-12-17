// Radio keypad, localized Menu v2 and SQ3A preference persistence in the built system.
// SQ3A_FW_DIR=build/fw node tests/menu_v2_emu.mjs
import { spawn } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import assert from 'node:assert/strict';
import { LineLink } from '../web/lib/remote.js';
import { decodeChannel, encodeChannel, newChannel } from '../web/lib/cps.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';

const tagStyle = process.argv.includes('--tag-style');
const allMenu = process.argv.includes('--all-menu');
const numbering = process.argv.includes('--numbering');
const dir = `build/tmp/menu-v2-${process.pid}`;
const legacy = dir + '/legacy.bin', cancelled = dir + '/cancelled.bin', classic = dir + '/classic.bin';
const sq3aOffset = 0xA800 + 9 * 32;
mkdirSync(dir, { recursive: true });

class Radio extends LineLink {
  constructor(ext) {
    super();
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa',
      '--dir', process.env.SQ3A_FW_DIR || 'build/fw', '--ext', ext, '--serve', '--lcd',
      ...(tagStyle ? ['--calib'] : [])],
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
  async wait(ms) {
    const start = await this.time();
    while (await this.time() - start < ms) await this.cmd('ping');
  }
  async keys(...keys) {
    for (const key of keys) {
      await this.cmd(`key ${key} 70`);
      await this.wait(230);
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
  async frame() {
    this.proc.stdin.write('LCD\n');
    await this.cmd('ping');
    return this.pixels;
  }
  async background() {
    const frame = await this.frame();
    let white = 0, black = 0;
    for (let i = 0; i < frame.length; i += 2) {
      const color = frame.readUInt16BE(i);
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
const oldNumbering = dir + '/old-numbering.bin';
image[sq3aOffset + 8] = 1;   // an old PTT-B preference is unrelated to numbering
writeFileSync(oldNumbering, image);
image[sq3aOffset + 8] = 2;   // keep the category layout for the existing Menu v2 workflows
writeFileSync(legacy, image);
const english = dir + '/power-en.bin';
const englishImage = Buffer.from(image);
englishImage[sq3aOffset + 4] = 0;
writeFileSync(english, englishImage);

if (process.argv.includes('--layout')) {
  const radio = new Radio(legacy);
  const capture = async name => {
    const frame = await radio.frame();
    if (process.argv.includes('--capture')) {
      mkdirSync('build/ui', { recursive: true });
      writeFileSync('build/ui/menu-layout-' + name + '.hex', frame.toString('hex'));
    }
    return frame;
  };
  try {
    await radio.keys('MENU');
    const root = await radio.screen('[-] POMOC', '1 APLIKACJE', '2 KANA', '3 SKANOWANIE', '4 MULTIWATCH',
      '5 NADAWANIE', '6 ODBI', '7 WYGLAD', '8 BLUETOOTH', '9 SYSTEM');
    assert.match(root, /[SV][.\d][.\w]+/i, 'firmware version in the header');
    assert(!root.includes('MENUOTWORZ'), 'the root uses the list in place of a value footer');
    await radio.keys('DOWN', 'DOWN', 'DOWN', 'DOWN');
    const frame = await capture('root');
    const pixel = (x, y) => frame.readUInt16BE((128 * y + x) * 2);
    assert.equal(pixel(0, 60), pixel(127, 60), 'the selection fills the entire row');
    assert.notEqual(pixel(0, 60), pixel(0, 48), 'the selected row has a different background');

    await radio.keys('7');
    const standard = await radio.screen('WYGLAD', 'WYGLAD VFO', '08 STYL IKON VFO', 'KLASYCZNY');
    assert(!standard.includes('MENU>'), 'a submenu header shows just its own name');
    await capture('appearance');
    await radio.keys('LAMP');
    await radio.screen('OPCJE', 'SZUKAJ W MENU', 'NUMERACJA MENU', 'ROZMIAR TEKSTU', 'POMOC KLAWISZY');
    await capture('options');
    await radio.keys('MENU');
    await radio.screen('SZUKAJ', 'WPISZ NAZWE');
    await radio.keys('EXIT', '6', 'MENU');
    assert.match((await radio.cmd('state'))[0], /screen HELP/);
    await radio.keys('EXIT', 'LAMP');
    await radio.screen('WYGLAD', 'KLASYCZNY');

    await radio.keys('AB', 'LAMP', '3', 'MENU', 'UP', 'MENU');
    const { sections } = await readConf(radio);
    const appearance = sections.find(s => s.name === 'APPEARANCE');
    const textSize = (await readSection(radio, appearance.id)).find(row => row.name === 'MENU TEXT');
    assert.equal(textSize.value, 'LARGE', 'menu options edit the actual menu preference');
    await radio.keys('EXIT');
    await radio.screen('CALE M.');
    await radio.keys('AB', 'EXIT', '7');
    await radio.screen('WYGLAD', 'WIDOK B', 'KLASYCZNY');
    await capture('larger');
    await radio.keys('EXIT', '9', '1', '6', 'MENU');
    await radio.screen('MAPA KLAWISZY', 'KROTKO', 'MENU PRZYTRZY');
    await radio.configure({ 'DAYLIGHT DISPLAY': 1 });
    await radio.keys('EXIT', 'EXIT');
    await radio.screen('[-] POMOC', '9 SYSTEM');
    assert.equal(await radio.background(), 0xffff, 'the same root layout respects the daylight theme');
    console.log('ok: nine-row root in both themes, firmware version, compact submenu footer and title, flashlight settings, search and help');
  } finally { radio.stop(); }
  process.exit(0);
}

if (process.argv.includes('--search')) {
  const radio = new Radio(legacy);
  try {
    await radio.keys('MENU', '1', '1');
    await radio.screen('SZUKAJ', 'ABC', 'WPISZ NAZWE');
    await radio.keys('#', '2');
    await radio.screen('123', '2_');
    await radio.keys('*', '#');
    await radio.screen('ABC', 'WPISZ NAZWE');
    await radio.keys('6', '6', '6', '3', '2', '2', '4', '4', '4', '6', '6', '6', '7', '7', '7');
    await radio.screen('ODBIOR_', 'ODBIOR');
    await radio.keys('DOWN', 'UP', 'MENU');
    await radio.screen('ODBIOR', 'BLOKADA SZUM');
    await radio.keys('*', '5', '3', '3', '9', '9', '9', '9');
    await radio.wait(1050);
    await radio.keys('9', '9', '9', '5', '5');
    await radio.screen('JEZYK_', 'JEZYK');
    await radio.keys('MENU');
    await radio.screen('SYSTEM', 'JEZYK');
    await radio.keys('MENU');
    await radio.screen('JEZYK', 'POLSKI');
    await radio.keys('EXIT', '*', '9', '9', '9', '9', '8', '8', '8', '9', '9', '9', '9');
    await radio.screen('ZVZ_', 'BRAK WYNIKOW');
    await radio.keys('MENU');
    await radio.screen('SZUKAJ', 'BRAK WYNIKOW');
    await radio.keys('*');
    await radio.screen('ZV_');
    await radio.keys('EXIT');
    await radio.screen('SYSTEM', 'JEZYK');
    console.log('ok: menu search from the first page and a subsection folds Polish letters, opens the result and handles no matches');
  } finally { radio.stop(); }
  process.exit(0);
}

if (process.argv.includes('--large-text')) {
  const saved = dir + '/large-text.bin';
  let radio = new Radio(legacy);
  const setting = async () => {
    const { sections } = await readConf(radio);
    const display = sections.find(s => s.name === 'APPEARANCE');
    return (await readSection(radio, display.id)).find(row => row.name === 'MENU TEXT');
  };
  try {
    assert.equal((await setting()).value, 'STANDARD');
    await radio.keys('MENU', '7', '1', '7', 'MENU');
    await radio.screen('ROZMIAR TEKSTU', 'STANDARDOWY');
    await radio.keys('UP', 'MENU');
    assert.equal((await setting()).value, 'LARGE');
    await radio.save(saved);
    assert.equal(readFileSync(saved)[sq3aOffset + 8], 10);
  } finally { radio.stop(); }

  radio = new Radio(saved);
  try {
    assert.equal((await setting()).value, 'LARGE');
    await radio.keys('MENU', '7', '1', '0');  // S-meter refresh exceeds the new label width.
    const first = await radio.frame();
    await radio.wait(780);
    const scrolled = await radio.frame();
    const listStart = 13 * 128 * 2, rowStart = (13 + 5 * 14) * 128 * 2, listEnd = 98 * 128 * 2;
    assert.notDeepEqual(first.subarray(rowStart, listEnd), scrolled.subarray(rowStart, listEnd));
    assert.deepEqual(first.subarray(listStart, rowStart), scrolled.subarray(listStart, rowStart));
    if (process.argv.includes('--capture')) {
      mkdirSync('build/ui', { recursive: true });
      writeFileSync('build/ui/menu_large.hex', first.toString('hex'));
      writeFileSync('build/ui/menu_large_scrolled.hex', scrolled.toString('hex'));
    }
    console.log('ok: larger menu text persists and only the highlighted label scrolls');
  } finally { radio.stop(); }
  process.exit(0);
}

if (process.argv.includes('--save-notice')) {
  const radio = new Radio(legacy);
  const icon = async () => (await radio.frame()).readUInt16BE((128 * 118 + 118) * 2);
  try {
    await radio.configure({ 'BAT SAVE': 0, 'WATCH MODE': 1 });
    await radio.wait(7000); // Let the startup and configuration messages leave the footer.
    const background = await icon();
    await radio.keys('#', 'UP');
    const change = await radio.screen();
    assert.match(change, /BRAMKA\d/);
    assert.notEqual(await icon(), background, 'a successful write shows the disk icon');
    await radio.wait(1700);
    assert.equal(await icon(), background, 'the disk icon expires');
    assert.match(await radio.screen(), /BRAMKA\d/, 'the action message remains visible');
    await radio.keys('MENU', 'EXIT');
    assert.equal(await icon(), background, 'visiting the menu without changes does not show the disk icon');
    console.log('ok: a successful write confirms with a disk icon while the action message stays visible');
  } finally { radio.stop(); }
  process.exit(0);
}

if (numbering) {
  const local = dir + '/local-numbering.bin';
  let radio = new Radio(oldNumbering);
  try {
    await radio.keys('MENU');
    await radio.screen('1 APLIKACJE', '2 KANA', '3 SKANOWANIE', '4 MULTIWATCH', '5 NADAWANIE', '6 ODBI', '7 WYGLAD', '8 BLUETOOTH', '9 SYSTEM');
    await radio.keys('UP');
    await radio.screen('8 BLUETOOTH', '9 SYSTEM', '10 O RADIU', '11 SZUKAJ W MENU');
    await radio.keys('4');
    await radio.screen('MULTIWATCH', 'AUTO POWR');
    await radio.keys('EXIT', '3');
    const scanStart = (await radio.screen('SKANOWANIE')).match(/(\d{2,3})SKAN/)[1];
    await radio.keys('EXIT', '2');
    await radio.screen('STOTLIWO');
    await radio.keys(...scanStart);
    await radio.screen('SKANOWANIE');
    await radio.keys('AB', '8', '8');
    assert.match(await radio.screen('CALE M.'), /0?88\/\d{2,3}/);
    await radio.keys('AB');
    for (let i = 0; i < 4 && !(await radio.cmd('state'))[0].includes('screen MAIN'); i++) await radio.keys('EXIT');
    assert.match((await radio.cmd('state'))[0], /screen MAIN/);
    await radio.keys('MENU', '9');
    await radio.screen('SYSTEM', 'DZWIEK TOT');
    const systemStart = Number((await radio.screen()).match(/(\d{2,3})\/\d{2,3}/)[1]);
    await radio.keys(...String(systemStart + 19).padStart(3, '0'), 'MENU');
    await radio.screen('NUMERACJA MENU', 'GLOBALNA');
    await radio.keys('UP', 'EXIT', 'MENU');
    await radio.screen('NUMERACJA MENU', 'GLOBALNA');
    await radio.keys('UP', 'MENU', 'EXIT', 'EXIT', 'MENU', '9');
    assert.match(await radio.screen('SYSTEM'), /01\/\d{2}/);
    await radio.keys('9');
    assert.match(await radio.screen(), /09\/\d{2}/);
    await radio.keys('2');
    await radio.screen('2_');
    await radio.wait(900);
    assert.match(await radio.screen(), /02\/\d{2}/);
    await radio.configure({ 'TOT SOUND': 0 });
    await radio.save(local);
    assert.equal(readFileSync(local)[sq3aOffset + 8], 6);
  } finally { radio.stop(); }

  radio = new Radio(local);
  try {
    const sections = (await readConf(radio)).sections;
    const system = await readSection(radio, sections.find(s => s.name === 'SYSTEM').id);
    assert.equal(system.find(row => row.name === 'TOT SOUND').value, 'OFF');
    await radio.keys('MENU', '9', '2', '0', 'MENU');
    await radio.screen('NUMERACJA MENU', 'WG DZIALOW');
    await radio.keys('UP', 'MENU', 'EXIT', 'EXIT', 'MENU');
    await radio.screen('7 WYGLAD');
    await radio.save(local);
    assert.equal(readFileSync(local)[sq3aOffset + 8], 4);
    console.log('ok: categories open by default, global lookup crosses categories, and local numbers and TOT sound persist independently');
  } finally { radio.stop(); }
  process.exit(0);
}

if (process.argv.includes('--receive')) {
  const saved = dir + '/receive.bin';
  let radio = new Radio(legacy);
  const settings = async () => {
    const { sections } = await readConf(radio);
    const section = sections.find(s => s.name === 'RECEIVE');
    return await readSection(radio, section.id);
  };
  try {
    await radio.keys('MENU', '6');
    await radio.screen('ODBIOR', 'BLOKADA SZUM', 'ZAAWANSOWANE RX', 'GLOSNOSC');
    await radio.keys('6', 'MENU');
    await radio.screen('ZAAWANSOWANE RX', 'RSSI');
    await radio.keys('EXIT');
    await radio.screen('ODBIOR', 'ZAAWANSOWANE RX');
    await radio.keys('EXIT', 'EXIT');
    assert.equal((await settings()).find(row => row.name === 'SQL PROFILE').value, 'STANDARD');
    await radio.configure({ 'CTCSS MUTE': 1, 'RX AUDIO RETURN': 3 });
    assert.equal((await settings()).find(row => row.name === 'SQL PROFILE').value, 'CUSTOM');
    await radio.save(saved);
  } finally { radio.stop(); }
  radio = new Radio(saved);
  try {
    const rows = await settings();
    assert.equal(rows.find(row => row.name === 'CTCSS MUTE').value, '20MS');
    assert.equal(rows.find(row => row.name === 'SQL PROFILE').value, 'CUSTOM');
    assert.deepEqual(await radio.cmd('rxdiag start'), ['rxdiag 1']);
    assert((await radio.cmd('rxdiag read')).includes('rxdiag 1'));
    assert.deepEqual(await radio.cmd('rxdiag stop'), ['rxdiag 1']);
    await radio.keys('MENU', '6', '6', 'MENU', '8', 'MENU', 'MENU');
    assert.equal((await settings()).find(row => row.name === 'CTCSS MUTE').value, '50MS');
    assert.equal((await settings()).find(row => row.name === 'SQL PROFILE').value, 'STANDARD');
    console.log('ok: RX menu, custom profile, persistence, restore and live diagnostic command');
  } finally { radio.stop(); }
  process.exit(0);
}

if (allMenu) {
  const radio = new Radio(legacy);
  try {
    await radio.keys('MENU', '9');
    await radio.screen('SYSTEM', '01/', 'DZWIEK KLAW');
    await radio.keys('AB');
    await radio.screen('CALE M.', 'DZWIEK KLAW');
    await radio.keys('AB');
    await radio.screen('SYSTEM', '01/', 'DZWIEK KLAW');
    await radio.keys('AB', '8', '8');
    const flat = await radio.screen('CALE M.');
    assert.match(flat, /0?88\/\d{2,3}/);
    await radio.keys('MENU');
    const edit = await radio.screen();
    assert.notEqual(edit, flat, 'MENU opens the selected item');
    if (edit.includes('MENUV2')) {
      await radio.keys('AB');
      assert.equal(await radio.screen(), edit, 'A/B keeps a pending edit open');
      await radio.keys('EXIT');
      assert.equal(await radio.screen('CALE M.'), flat, 'EXIT restores the same global position');
    }
    console.log('ok: A/B switches between category and global numbering; 88 selects the global row');
  } finally { radio.stop(); }
  process.exit(0);
}

if (tagStyle) {
  const saved = dir + '/subtle.bin';
  const fixture = Buffer.from(image);
  fixture.set(encodeChannel(newChannel({
    name: 'SR3PO', rx: 43920000, tx: 43160000, txTone: 1230, squelch: 3, hasExt: true,
  })));
  fixture[sq3aOffset + 28] = 0xff;    // an older record with no saved tag style
  writeFileSync(legacy, fixture);
  let radio = new Radio(legacy);
  const tagRow = async () => {
    const { sections } = await readConf(radio);
    return (await readSection(radio, sections.find(s => s.name === 'APPEARANCE').id))
      .find(row => row.name === 'CHANNEL TAGS');
  };
  const pixel = (frame, x, y) => frame.readUInt16BE((128 * y + x) * 2);
  const labelY = 72;
  const darkInk = 0x7e5f;
  const lightInk = 0x1a6f;
  function hasInk(frame, ink) {
    for (let y = labelY + 1; y < labelY + 9; y++)
      for (let x = 4; x < 16; x++)
        if (pixel(frame, x, y) === ink) return true;
    return false;
  }
  function capture(name, frame) {
    if (!process.argv.includes('--capture')) return;
    mkdirSync('build/ui', { recursive: true });
    writeFileSync(`build/ui/channel_tags_${name}.hex`, frame.toString('hex'));
  }
  async function snapshot() {
    if (process.argv.includes('--capture')) await radio.wait(1300);
    return radio.frame();
  }
  try {
    radio.proc.stdin.write('BATT 712\n');
    await radio.configure({ 'BAT SAVE': 0, 'WATCH MODE': 0, 'SHOW A AS': 0, 'S-METER': 1, BATTERY: 1 });
    await radio.keys('VM', '0', '0', '1');
    const style = await tagRow();
    assert.equal(style.value, 'CLASSIC');
    assert.deepEqual(await readOptions(radio, style), ['CLASSIC', 'SUBTLE', 'OFF']);
    const darkClassic = await snapshot();
    assert.equal(pixel(darkClassic, 3, labelY), darkInk);
    capture('dark_classic', darkClassic);
    await radio.keys('MENU', '7', '0', '8', 'MENU');
    await radio.screen('STYL IKON VFO', 'KLASYCZNY');
    await radio.keys('UP');
    await radio.screen('DELIKATNY', 'STONOWANE TLO');
    await radio.keys('MENU', 'EXIT', 'EXIT');
    const darkSubtle = await snapshot();
    assert.equal((await tagRow()).value, 'SUBTLE');
    assert.notEqual(pixel(darkSubtle, 3, labelY), darkInk);
    assert(hasInk(darkSubtle, darkInk), 'light blue is used for text in the default skin');
    capture('dark_subtle', darkSubtle);
    console.log('ok: a legacy record uses Classic and the Polish radio menu switches to Subtle');

    await radio.configure({ 'DAYLIGHT DISPLAY': 1 });
    const lightSubtle = await snapshot();
    assert.equal(await radio.background(), 0xffff);
    assert(hasInk(lightSubtle, lightInk), 'Daylight uses dark blue for text');
    capture('light_subtle', lightSubtle);
    assert.equal((await putSetting(radio, style.id, 0)).value, 'CLASSIC');
    const lightClassic = await snapshot();
    assert.equal(pixel(lightClassic, 3, labelY), lightInk);
    capture('light_classic', lightClassic);

    await radio.configure({ 'WATCH MODE': 2 });
    const dualClassic = await radio.frame();
    await putSetting(radio, style.id, 1);
    const dualSubtle = await radio.frame();
    for (const y of [50, 102]) assert.notEqual(pixel(dualClassic, 3, y), pixel(dualSubtle, 3, y));
    assert.equal((await putSetting(radio, style.id, 2)).value, 'OFF');
    const dualOff = await radio.frame();
    for (const y of [50, 102]) assert.equal(pixel(dualOff, 3, y), 0xffff, 'Off clears the tag area on both VFOs');
    capture('light_off', dualOff);

    await radio.configure({ 'WATCH MODE': 0 });
    const singleOff = await snapshot();
    assert.equal((await tagRow()).value, 'OFF');
    for (let y = labelY; y < labelY + 9; y++)
      for (let x = 0; x < 128; x++)
        assert.equal(pixel(singleOff, x, y), 0xffff, 'Single VFO leaves the tag row empty');
    capture('light_single_off', singleOff);
    await radio.save(saved);
    assert.equal(readFileSync(saved)[sq3aOffset + 28], 2, 'the selected style is stored in SQL1');
    console.log('ok: Off stays in effect when switching from Dual Watch to Single VFO in Daylight');
  } finally { radio.stop(); }
  radio = new Radio(saved);
  try {
    assert.equal((await tagRow()).value, 'OFF');
    assert.equal(await radio.background(), 0xffff);
    console.log('ok: Off and the daylight palette survive a restart');
  } finally { radio.stop(); }
  process.exit(0);
}

let radio = new Radio(legacy);
try {
  await radio.keys('MENU', '2', '0', '1', 'MENU');
  await radio.screen('MENU V2', 'STOTLIWO', 'ODBIORU W MHZ', 'MENU OK');
  await radio.keys('EXIT');
  assert(!(await radio.screen('STOTLIWO')).includes('MENU V2'.replace(/\s/g, '')));
  console.log('ok: legacy flash starts in Polish Menu v2, EXIT returns to the list');

  await radio.keys('EXIT', '3', '0', '9', 'MENU');
  const first = await radio.screen('MENU V2', 'TRYB ODS', 'MENU OK');
  await radio.keys('UP');
  const second = await radio.screen('MENU V2', 'TRYB ODS', 'MENU OK');
  const help = text => text.match(/NAASKANUJE|SPRAWDZANAPRZEMIENNIE|POKAZUJEOBA|POKAZUJEINAS/)?.[0];
  assert(help(first) && help(second) && help(first) !== help(second), 'the description follows the watch mode');
  await radio.keys('EXIT', 'EXIT', 'EXIT', 'VM', 'MENU', '2', '1', '3', 'MENU');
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

  await radio.keys('EXIT', '7', '1', '6', 'MENU');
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
  await radio.keys('MENU', '7', '0', '3', 'MENU');
  await radio.screen('DAYLIGHT DISPLAY', 'WHITE BACKGROUND', 'BUTTON MAP');
  await radio.keys('UP', 'MENU', 'EXIT', '9', '1', '6', 'MENU', 'MENU');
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
  await radio.wait(4100);               // let the startup notice clear before checking a new notification
  await radio.keys('EQ');
  await radio.wait(400);                // the single press is resolved after the double-press window
  await radio.screen('DAYLIGHT OFF');
  assert.equal(await radio.background(), 0, 'shortcut restores the default skin');
  await radio.keys('EQ');
  await radio.wait(2300);               // the second notification follows the first one
  await radio.screen('DAYLIGHT ON');
  assert.equal(await radio.background(), 0xffff, 'the same shortcut restores daylight');
} finally {
  radio.stop();
}
console.log('ok: Daylight Display changes the LCD palette, persists and toggles from the assigned button');

radio = new Radio(legacy);
try {
  await radio.keys('MENU');
  await radio.screen('[-] POMOC', '7 WYGLAD', '9 SYSTEM');
  await radio.keys('9');
  const system = await radio.screen('01/', 'DZWIEK KLAW');
  const systemTotal = Number(/01\/(\d{2})/.exec(system)[1]);
  assert(systemTotal === 21, 'System counter includes only its visible rows');
  await radio.keys('0');
  await radio.screen('0_');
  await radio.keys('3');
  await radio.screen('03/' + systemTotal, 'DZWIEK TOT');
  await radio.keys('0', '0');
  await radio.screen('03/' + systemTotal, 'DZWIEK TOT');
  await radio.keys('1', '6', 'MENU');
  await radio.screen('MAPA KLAWISZY', '= KR');
  await radio.keys('EXIT');
  await radio.screen('16/' + systemTotal, 'MAPA KLAW');
  await radio.keys('EXIT', '3');
  await radio.screen('01/10');
  await radio.keys('0', '7');
  await radio.screen('07/10');
  await radio.keys('EXIT', '2');
  await radio.screen('01/15');
  await radio.keys('0', '9');
  await radio.screen('09/15', 'P TX/RX');
  await radio.keys('1', 'MENU');
  await radio.screen('01/15');
  await radio.keys('EXIT', '1', '0');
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
    await radio.keys('MENU', '9', '0', '8', 'MENU'); // System → Battery save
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
  await radio.keys('MENU', '2', '0', '1', 'MENU');
  const editor = await radio.screen('STOTLIWO');
  assert(!editor.includes('MENUV2') && !editor.includes('ODBIORUWMHZ'));
  console.log('ok: after power-on, Classic is restored');
  await radio.keys('EXIT', 'EXIT', '7', '1', '6', 'MENU', 'UP', 'MENU', 'EXIT', '9');
  await radio.keys('1', '8', 'MENU', 'UP');
  await radio.screen('MENU V2', 'LANGUAGE', 'ENGLISH', 'SELECTS THE LANGUAGE');
  console.log('ok: V2 is selectable in Classic and the help changes to English with the radio language');
} finally {
  radio.stop();
}
