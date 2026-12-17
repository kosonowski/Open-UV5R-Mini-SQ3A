// SQ3A_FW_DIR=build/fw node tests/standby_lights_emu.mjs
// Add --screen to verify the LCD panel and its backlight independently.
// Add --lamp to verify the flashlight key and the timing on its own pin.
// Add --wake-keys to check that a physical press only wakes the timed-out screen.
// Add --backlight to verify the extended timeout, including after a restart.
// Add --transfer [--ble] [--pl] to verify LCD wake, progress and locale during radio transfers.
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { askRadio, bye } from '../web/lib/updater.js';

const transferTest = process.argv.includes('--transfer');
const ble = transferTest && process.argv.includes('--ble');
const polish = transferTest && process.argv.includes('--pl');
const wakeKeys = process.argv.includes('--wake-keys');
const screenTest = transferTest || wakeKeys || process.argv.includes('--screen');
const lampTest = process.argv.includes('--lamp');
const backlightTest = process.argv.includes('--backlight');
const fixture = transferTest ? 'transfer' : backlightTest ? 'backlight' : lampTest ? 'lamp' : wakeKeys ? 'wake-keys' : screenTest ? 'screen' : 'lights';
const file = `build/tmp/standby-${fixture}-${process.pid}.bin`;
const saved = `build/tmp/standby-lights-saved-${process.pid}.bin`;
const image = Buffer.alloc(0x200000, 255);
const settings = Buffer.alloc(0x60);
settings[0] = 4;
settings[3] = 1;       // five-second backlight timeout
settings[0x40] = 0xA5;
settings[0x4E] = 0x41; // old awake-LED bit set, automatic sleep off
let crc = 0;
for (const value of settings.subarray(0, 0x5E)) {
  crc ^= value << 8;
  for (let bit = 0; bit < 8; bit++) crc = ((crc << 1) ^ (crc & 0x8000 ? 0x1021 : 0)) & 0xFFFF;
}
settings.writeUInt16LE(crc, 0x5E);
image.set(settings, 0x9010);
image.write('SQL1', 0xA920); // saved preferences from before the low-battery alert
image.fill(0, 0xA924, 0xA940);
image[0xF000] = 0;
image.set([138, 153, 164, 174, 184, 205], 0xF200); // synthetic calibration
mkdirSync('build/tmp', { recursive: true });
writeFileSync(file, image);

class Radio extends LineLink {
  constructor(flash) {
    super();
    this.level = { red: false, green: false, speaker: false, lamp: false, backlight: false, panel: false };
    this.events = [];
    this.panelPower = [];
    this.texts = [];
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir',
      process.env.SQ3A_FW_DIR || 'build/fw', '--serve', '--pins', '--calib', '--boot-adc', '690', '--ext', flash,
      ...(screenTest ? ['--lcd'] : []), ...(transferTest ? ['--texts'] : []), ...(ble ? ['--ble-link'] : [])],
    { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.proc.stdout }).on('line', line => {
      assert(!line.startsWith('EXT WRITE OUTSIDE'), line);
      // The unframed CPS ACK can share a line with the first LCD command trace.
      const lcdPower = line.match(/#lcd-power ([0-9a-f]{2}) (\d+) (\d+)$/);
      if (line.startsWith('#pb ')) {
        const pins = parseInt(line.slice(4), 16);
        this.pin('green', !!(pins & 0x0200));
        this.pin('speaker', !!(pins & 0x0100));
        this.pin('backlight', !!(pins & 0x0080));
        this.pin('lamp', !!(pins & 0x0040));
      } else if (line.startsWith('#pr ')) this.pin('red', !!(parseInt(line.slice(4), 16) & 1));
      else if (line.startsWith('#panel ')) this.pin('panel', line === '#panel 1');
      else if (lcdPower) {
        const [, command, time, frames] = lcdPower;
        this.panelPower.push({ command, time: Number(time), frames: Number(frames), backlight: this.level.backlight });
      } else if (line.startsWith('#lcdstate ')) this.lcdFrames = Number(line.slice(10));
      else if (line.startsWith('#text ')) this.texts.push(line.replace(/^#text \d+ \d+ /, '').trimEnd());
      else if (line.startsWith('#lcd ')) {
        const pixels = line.split(' ')[2];
        if (pixels !== 'same') this.pixels = pixels;
      }
      else if (line.startsWith('@')) this.gotText(line + '\n');
    });
  }
  pin(name, on) {
    if (this.level[name] !== on) this.events.push({ name, on, time: this.now, panel: this.level.panel });
    this.level[name] = on;
  }
  async write(bytes) { this.proc.stdin.write(new TextDecoder().decode(bytes).replace(/\r\n/g, '\n') + '\n\n'); }
  cmd(text) { return super.cmd(text, 120000); }
  async time() {
    return this.now = Number(/up_ms (\d+)/.exec((await this.cmd('state'))[0])[1]);
  }
  async wait(ms) {
    const start = await this.time();
    while (await this.time() - start < ms) { /* polling also advances the emulator */ }
  }
  async control(line) {
    this.proc.stdin.write(line + '\n');
    await this.cmd('ping');
  }
  raw(line) { this.proc.stdin.write(line + '\n'); }
  async settings() {
    const conf = await readConf(this);
    this.rows = [];
    for (const section of conf.sections) this.rows.push(...await readSection(this, section.id));
  }
  row(name) { return this.rows.find(row => row.name === name); }
  async set(name, value) { return (await putSetting(this, this.row(name).id, value)).value; }
  rises(name) { return this.events.filter(event => event.name === name && event.on); }
  stop() { this.proc.kill(); }
}

if (wakeKeys) {
  const radio = new Radio(file);
  const state = async () => (await radio.cmd('state'))[0];
  const darken = async () => {
    await radio.control('ELAPSE 5500');
    await radio.wait(360);
    assert(!radio.level.panel && !radio.level.backlight, 'the display is fully asleep');
  };
  const physical = async (code, polls = 20) => {
    await radio.control('KEY ' + code + ' ' + polls);
    await radio.wait(polls * 5 + 230);
  };
  try {
    await radio.settings();
    await radio.set('SLEEP', 0);
    await radio.set('BAT SAVE', 0);
    await radio.set('AWAKE LED', 0);

    await darken();
    await physical(5);                   // MENU
    assert(radio.level.panel && radio.level.backlight && (await state()).includes('screen MAIN'), 'first MENU wakes without opening the menu');
    await physical(5);
    assert((await state()).includes('screen MENU'), 'second MENU opens the menu');
    await darken();
    await physical(8);                   // EXIT
    assert(radio.level.backlight && (await state()).includes('screen MENU'), 'first EXIT wakes without leaving the menu');
    await physical(8);
    assert((await state()).includes('screen MAIN'), 'second EXIT leaves the menu');

    await darken();
    await physical(2, 170);              // hold V/M
    assert(radio.level.backlight && (await state()).includes('screen MAIN'), 'holding the wake key does not open its shortcut');
    await physical(2, 170);
    assert((await state()).includes('app SIGNAL_METER'), 'a fresh hold opens the signal meter');
    await physical(8);

    await darken();
    const before = (await state()).match(/freq (\S+)/)?.[1];
    await physical(6, 170);              // hold UP past auto-repeat
    assert((await state()).includes('freq ' + before + ' '), 'waking with UP never repeats or changes frequency');
    await physical(6);
    assert(!(await state()).includes('freq ' + before + ' '), 'a fresh UP changes frequency');

    await darken();
    radio.events.length = 0;
    await physical(0, 170);              // hold =
    assert(radio.level.backlight && radio.rises('speaker').length === 0, 'waking with = does not open the monitor');

    await darken();
    await radio.cmd('key MENU 80');
    await radio.wait(260);
    assert(radio.level.backlight && (await state()).includes('screen MENU'), 'a command from the programmer still acts on the first press');
    await physical(8);

    await radio.set('WATCH MODE', 1);
    await radio.set('FREQUENCY', '145.500');
    await darken();
    radio.events.length = 0;
    await radio.control('PTT a 150');    // the monitor link responds after the simulated press
    await radio.wait(300);
    assert(radio.rises('red').length === 1 && radio.level.backlight, 'PTT-A still transmits and wakes on the first press');
    console.log('Wake-only physical presses, holds, repeat, remote keys and immediate PTT verified.');
  } finally { radio.stop(); }
  process.exit();
}

if (backlightTest) {
  const savedBacklight = 'build/tmp/standby-backlight-saved.bin';
  const radio = new Radio(file);
  try {
    await radio.settings();
    const row = radio.row('BACKLIGHT');
    const choices = await readOptions(radio, row);
    assert.deepEqual(choices, ['ALWAYS', '5S', '10S', '15S', '20S', '30S', '1 MIN', '2 MIN', '3 MIN']);
    assert.equal(row.value, '5S', 'a pre-existing 5 s setting still has the same value');
    await radio.set('BAT SAVE', 0);
    await radio.set('SLEEP', 0);
    await radio.set('AWAKE LED', 0);
    assert.equal(await radio.set('BACKLIGHT', choices.indexOf('3 MIN')), '3 MIN');
    await radio.wait(200);
    await radio.control(`EXT ${savedBacklight}`);
  } finally { radio.stop(); }

  const reboot = new Radio(savedBacklight);
  try {
    await reboot.settings();
    assert.equal(reboot.row('BACKLIGHT').value, '3 MIN', 'the longer timeout survives a restart');
    await reboot.cmd('key EXIT 70');
    await reboot.wait(220);
    await reboot.control('ELAPSE 179000');
    await reboot.wait(120);
    assert(reboot.level.backlight, 'the screen remains lit just before three minutes');
    await reboot.control('ELAPSE 1200');
    await reboot.wait(120);
    assert(!reboot.level.backlight, 'the screen goes dark after three minutes');
    await reboot.cmd('key EXIT 70');
    await reboot.wait(220);
    assert(reboot.level.backlight, 'a key wakes the screen and restarts the timer');
    await reboot.control('ELAPSE 30000');
    await reboot.wait(120);
    assert(reboot.level.backlight, 'the restarted timer lasts past 20 seconds');
    assert.equal(await reboot.set('BACKLIGHT', 1), '5S');
    await reboot.wait(5200);
    assert(!reboot.level.backlight, 'selecting an old timeout restores its duration');
    assert.equal(await reboot.set('BACKLIGHT', 0), 'ALWAYS');
    await reboot.control('ELAPSE 185000');
    await reboot.wait(120);
    assert(reboot.level.backlight, 'always-on still keeps the screen lit');
    console.log('Backlight: old values, 3-minute timeout, restart, wake, and always-on verified.');
  } finally { reboot.stop(); }
  process.exit();
}

if (lampTest) {
  const radio = new Radio(file);
  try {
    if (screenTest) {
      await radio.settings();
      await radio.set('LANGUAGE', 1);
    }
    await radio.time();
    assert(!radio.level.lamp, 'the flashlight is off at boot');
    await radio.cmd('key LAMP 70');
    await radio.wait(1100);
    assert(radio.level.lamp && radio.rises('lamp').length === 1, 'the first press turns on steady light');
    for (const period of [5000, 3000, 1000]) {
      radio.events.length = 0;
      await radio.cmd('key LAMP 70');
      if (screenTest) {
        await radio.wait(300);
        const screen = (await radio.cmd('screen')).join('\n');
        assert(screen.includes(`LATARKA CO ${period / 1000} S`), 'the main screen identifies the selected interval');
      }
      await radio.wait(2 * period + 500);
      const edges = radio.events.filter(event => event.name === 'lamp');
      const rises = radio.rises('lamp');
      assert(rises.length >= 2, `the flashlight repeats at ${period} ms`);
      for (const [i, rise] of rises.entries()) {
        if (i) assert(Math.abs(rise.time - rises[i - 1].time - period) < 70, `flash interval is ${period} ms`);
        const fall = edges.find(edge => !edge.on && edge.time > rise.time);
        assert(fall && Math.abs(fall.time - rise.time - 200) < 70, 'each flash is about 200 ms long');
      }
    }
    radio.events.length = 0;
    await radio.cmd('key LAMP 70');
    await radio.wait(2200);
    assert(!radio.level.lamp && !radio.rises('lamp').length, 'the last press stops the pulses');
    await radio.cmd('key LAMP 900');
    await radio.wait(1100);
    assert((await radio.cmd('state'))[0].includes('screen HELP') && !radio.level.lamp, 'holding the key opens help');
    console.log('Flashlight: steady light, 5 s, 3 s, 1 s, off, and long-press help verified.');
  } finally { radio.stop(); }
  process.exit();
}

if (transferTest) {
  const radio = new Radio(file);
  async function darken() {
    await radio.control('ELAPSE 5500');
    await radio.wait(360);
    assert(!radio.level.panel && !radio.level.backlight, 'LCD and backlight are off before the transfer');
    assert.equal(radio.panelPower.at(-1)?.command, '10', 'the panel actually entered Sleep In');
    radio.panelPower.length = 0;
    radio.texts.length = 0;
  }
  function verifyWake(message) {
    assert(radio.level.panel && radio.level.backlight, message);
    const [wake, restored] = radio.panelPower;
    assert.equal(wake.command, '11');
    assert.equal(restored.command, '29');
    assert(restored.time - wake.time >= 120);
    assert(!restored.backlight && restored.frames > wake.frames, 'the transfer frame goes to the panel before the lamp lights');
  }
  try {
    await radio.settings();
    await radio.set('AWAKE LED', 0);
    await radio.set('BAT SAVE', 0);
    if (ble) assert.equal(await radio.set('BLUETOOTH', 1), 'ON');
    if (polish) await radio.set('LANGUAGE', 1);
    await darken();
    radio.raw('PROGRAMCOLORPROU');
    // Keep the session open with reads. Simulated SYSTEM_Ms advances with clock queries, and each block is 64 B.
    for (let i = 0; i < 180; i++) radio.raw('R$$@');
    const waitForReads = Date.now() + 45_000;
    while ((!radio.level.backlight || !radio.texts.some(t => /^\d{3,} B$/.test(t))) && Date.now() < waitForReads)
      await new Promise(resolve => setTimeout(resolve, 50));
    verifyWake('a running CPS read wakes the display');
    const programming = (polish ? 'PROGRAMOWANIE' : 'PROGRAMMING') + (ble ? ' BT' : '');
    assert(radio.texts.includes(programming) && radio.texts.includes(polish ? 'ODCZYT DANYCH' : 'READING DATA'));
    assert(radio.texts.some(t => /^\d{3,} B$/.test(t)), 'the radio counts the bytes read before the session ends');
    for (let i = 0; i < 80; i++) radio.raw('W$$!' + 'U'.repeat(33));
    const waitForWrites = Date.now() + 45_000;
    const writing = polish ? 'ZAPIS DANYCH' : 'WRITING DATA';
    while (!radio.texts.includes(writing) && Date.now() < waitForWrites)
      await new Promise(resolve => setTimeout(resolve, 50));
    assert(radio.texts.includes(writing) && radio.level.backlight, 'the display stays lit and identifies the write phase');
    radio.raw('E');
    if (ble) radio.raw('\n'.repeat(12)); // let the emulator's BLE service finish its wait
    await radio.cmd('ping');
    await darken();

    await radio.cmd('boot w 0 AAAA');
    await radio.wait(380);
    verifyWake('a startup image upload wakes the display');
    assert(radio.texts.includes(polish ? 'OBRAZ STARTOWY' : 'STARTUP IMAGE') && radio.texts.includes('3 / 32768 B'));
    await radio.cmd('boot end');
    await darken();

    await radio.cmd('font w 1 0 AAAA');
    await radio.wait(380);
    verifyWake('a font upload wakes the display');
    assert(radio.texts.includes(polish ? 'PRZESY\x83ANIE CZCIONKI' : 'FONT TRANSFER') && radio.texts.includes('3 / 2048 B'));
    // Let an incomplete upload time out and the screen go dark again.
    await radio.control('ELAPSE 6000');
    await radio.wait(200);
    await darken();

    await askRadio(radio, false, 1, 'TEST UPDATE');
    await radio.wait(420);
    verifyWake('the update confirmation wakes the display');
    assert(radio.texts.includes(polish ? 'JEST AKTUALIZACJA' : 'UPDATE AVAILABLE'));
    await bye(radio);
    console.log(`ok: ${polish ? 'Polish' : 'English'} CPS counter, picture, font and updater wake the sleeping display over ${ble ? 'BLE' : 'the cable'}`);
  } finally { radio.stop(); }
  process.exit(0);
}

if (screenTest) {
  const radio = new Radio(file);
  try {
    await radio.settings();
    await radio.set('WATCH MODE', 1);
    await radio.set('FREQUENCY', '145.500');
    await radio.set('BAT SAVE', 0);
    await radio.set('LED INTERVAL', 0);
    await radio.set('AWAKE LED', 3);
    await radio.set('DAYLIGHT DISPLAY', 1);
    await radio.cmd('key EXIT 80');
    await radio.wait(250);
    assert(radio.level.panel && radio.level.backlight, 'the radio starts with the screen visible');
    await radio.control('LCD');
    assert(radio.pixels.includes('ffffffff'), 'daylight display starts with a white background');
    const powerAt = radio.panelPower.length;
    await radio.wait(5200);
    await radio.control('LCDSTATE');
    const blackFrames = radio.lcdFrames;
    assert.equal(radio.panelPower.length, powerAt, 'the LCD stays in display mode when a pulse may be needed');
    radio.events.length = 0;
    await radio.wait(2350);
    const flashes = radio.rises('backlight');
    assert(flashes.length >= 2 && radio.rises('green').length >= 2, 'both standby lights still flash');
    assert(flashes.every(event => event.panel), 'every flash lights a driven panel');
    await radio.control('LCDSTATE');
    assert.equal(radio.lcdFrames, blackFrames, 'repeated pulses use the same black frame');

    const start = await radio.time();
    while (!radio.level.backlight && await radio.time() - start < 1200) { /* wait for the next flash */ }
    assert(radio.level.backlight && radio.level.panel, 'the key can wake the radio during a black flash');
    await radio.control('LCD');
    assert.match(radio.pixels, /^0{65536}$/, 'every physical pixel is RGB565 black during a flash');
    await radio.control('KEY 5 20');
    await radio.wait(250);
    assert(radio.level.panel && radio.level.backlight, 'pressing a key restores the display and backlight');
    assert((await radio.cmd('state'))[0].includes('screen MAIN'), 'the key that wakes the black display does not open the menu');
    const show = radio.panelPower.at(-1);
    assert.equal(show.command, '29');
    assert.equal(radio.panelPower.length, powerAt + 1, 'waking from black needs no SLPOUT delay');
    assert(!show.backlight, 'the lamp turns off before the new image is drawn');
    assert(show.frames > blackFrames, 'a fresh frame is sent before the backlight returns');
    await radio.control('LCD');
    assert(radio.pixels.includes('ffffffff'), 'the selected light background comes back');
    await radio.control('KEY 5 20');
    await radio.wait(260);
    assert((await radio.cmd('state'))[0].includes('screen MENU'), 'a new press opens the menu after waking');

    await radio.cmd('key EXIT 80');
    await radio.set('AWAKE LED', 0);
    await radio.wait(5450);
    const quiet = radio.panelPower.at(-1);
    assert.equal(quiet.command, '10', 'the LCD sleeps even with the standby pulses disabled');
    assert(!radio.level.panel && !radio.level.backlight);
    assert((await radio.cmd('pic')).includes('more'), 'remote viewing starts with the physical panel asleep');
    const picture = await radio.cmd('pic');
    assert(picture.some(line => line.startsWith('t ')), 'the monitor still receives LCD tiles');
    await radio.cmd('pic 0');
    await radio.control('LCDSTATE');
    assert.equal(radio.lcdFrames, quiet.frames, 'the remote picture does not send pixels to the physical LCD');
    assert.equal(radio.panelPower.at(-1), quiet);

    radio.events.length = 0;
    await radio.control('RX 14550000 180');
    await radio.wait(550);
    assert(radio.level.panel && radio.level.backlight && radio.level.green, 'reception restores the display and lights the RX indicator');
    assert(radio.rises('green').some(event => !event.panel), 'reception opens before the LCD finishes waking');
    const [wake, restored] = radio.panelPower.slice(-2);
    assert.equal(wake.command, '11');
    assert.equal(restored.command, '29');
    assert(!wake.backlight && !restored.backlight);
    assert(restored.time - wake.time >= 120, 'a sleeping panel settles before display-on');
    assert(restored.frames > wake.frames);

    await radio.control('RX 0');
    await radio.set('SLEEP', 1);
    await radio.cmd('key EXIT 80');
    await radio.wait(49_000);
    assert(!radio.level.panel && !radio.level.backlight, 'the LCD first goes to sleep with no standby flash configured');
    const warningAt = await radio.time();
    while (!radio.level.backlight && await radio.time() - warningAt < 4000) { /* wait for the warning pulse */ }
    assert(radio.level.backlight && radio.level.panel, 'the sleep countdown wakes the LCD before lighting it');
    await radio.control('LCD');
    assert.match(radio.pixels, /^0{65536}$/, 'the sleep warning also lights a black panel');
    await radio.wait(11_000);
    assert(!radio.level.panel && !radio.level.backlight, 'automatic sleep turns both the LCD and the lamp off');
    console.log('ok: black frame on both kinds of pulse, deep sleep, remote picture and wake by key or reception');
  } finally { radio.stop(); }
  process.exit(0);
}

let radio = new Radio(file);
try {
  await radio.settings();
  assert.equal(radio.row('AWAKE LED').value, 'LED', 'migrates the original green-LED setting');
  assert.equal(radio.row('BATTERY ALERT').value, 'OFF', 'keeps the existing disabled alarm');
  assert.deepEqual(await readOptions(radio, radio.row('BATTERY ALERT')), ['OFF', 'LED', 'LED+SOUND', 'SOUND']);
  await radio.set('WATCH MODE', 1);
  await radio.set('FREQUENCY', '145.500');
  await radio.set('BAT SAVE', 0);
  await radio.set('LED INTERVAL', 0);
  await radio.wait(5200);
  for (const [mode, label, green, light] of [
    [0, 'OFF', false, false], [1, 'LED', true, false],
    [2, 'BACKLIGHT', false, true], [3, 'LED+BACKLIGHT', true, true],
  ]) {
    assert.equal(await radio.set('AWAKE LED', mode), label);
    await radio.wait(480);
    radio.events.length = 0;
    await radio.wait(2400);
    assert.equal(radio.rises('green').length > 0, green, label + ': green');
    assert.equal(radio.rises('backlight').length > 0, light, label + ': backlight');
    assert.equal(radio.rises('red').length, 0, label + ': red');
  }
  console.log('ok: legacy LED setting and all four pulse modes');

  await radio.set('BACKLIGHT', 0); // keep ADC load stable during charger detection
  await radio.set('AWAKE LED', 0);
  assert.equal(await radio.set('BATTERY ALERT', 1), 'LED');
  await radio.control('BATT 570');
  await radio.wait(7200);
  radio.events.length = 0;
  await radio.wait(20500);
  const alert = radio.rises('red').map(edge => edge.time);
  assert.equal(alert.length, 6, 'LED mode shows two bursts of three red flashes');
  assert(Math.abs(alert[3] - alert[0] - 10000) < 70, 'red bursts start 10 seconds apart');
  for (const i of [1, 2, 4, 5])
    assert(Math.abs(alert[i] - alert[i - 1] - 100) < 70, 'three fast and separate flashes per burst');
  await radio.control('ELAPSE 60000');
  await radio.wait(450);
  assert.equal(radio.rises('speaker').length, 0, 'LED mode is quiet even after a minute');

  assert.equal(await radio.set('BATTERY ALERT', 3), 'SOUND');
  radio.events.length = 0;
  await radio.control('ELAPSE 60000');
  await radio.wait(500);
  assert.equal(radio.rises('speaker').length, 1, 'sound mode gives one local tone');
  await radio.control('ELAPSE 57500');
  await radio.wait(650);
  assert.equal(radio.rises('speaker').length, 1, 'there is no second tone before the minute');
  await radio.control('ELAPSE 1500');
  await radio.wait(500);
  assert.equal(radio.rises('speaker').length, 2, 'the tone repeats once the minute has elapsed');
  assert.equal(radio.rises('red').length, 0, 'sound mode leaves the LED alone');

  assert.equal(await radio.set('BATTERY ALERT', 2), 'LED+SOUND');
  radio.events.length = 0;
  await radio.control('ELAPSE 8700');
  await radio.wait(1200);
  assert(radio.rises('red').length >= 1, 'combined mode still flashes red');
  await radio.control('ELAPSE 60000');
  await radio.wait(500);
  assert.equal(radio.rises('speaker').length, 1, 'combined mode also plays the tone');

  // Test charging before PTT, which intentionally suspends voltage-edge detection for 30 s.
  await radio.control('BATT 583'); // simulated charger raises voltage but stays below the low threshold
  await radio.wait(5900);
  radio.events.length = 0;
  await radio.control('ELAPSE 60000');
  await radio.wait(2600);
  assert.equal(radio.rises('red').length, 0, 'charging suppresses the red warning below the low threshold');
  assert.equal(radio.rises('speaker').length, 0, 'charging also suppresses the sound');
  await radio.control('BATT 570');
  await radio.wait(6300);
  radio.events.length = 0;
  await radio.wait(10500);
  assert(radio.rises('red').length > 0, 'the low-battery alert resumes after unplugging');

  await radio.control('RX 1');
  await radio.wait(550);
  assert(radio.level.green, 'the RX indicator owns green during reception');
  radio.events.length = 0;
  await radio.wait(1400);
  assert(radio.level.green && !radio.rises('red').length, 'RX stays lit and suppresses standby alerts');
  await radio.control('RX 0');
  radio.events.length = 0;
  await radio.control('PTT a 150'); // the emulator releases PTT before the radio resumes the monitor link
  await radio.wait(300);
  assert.deepEqual(radio.events.filter(event => event.name === 'red').map(event => event.on), [true, false],
    'one continuous red indication for the entire transmission');
  console.log('ok: all alarm modes, TX/RX indicators and the charging mute');

  await radio.set('AWAKE LED', 3);
  await radio.control('EXT ' + saved);
} finally {
  radio.stop();
}

radio = new Radio(saved);
try {
  await radio.settings();
  assert.equal(radio.row('AWAKE LED').value, 'LED+BACKLIGHT');
  assert.equal(radio.row('BATTERY ALERT').value, 'LED+SOUND');
  console.log('ok: mode and battery-alert preference survive restart');
} finally {
  radio.stop();
}
