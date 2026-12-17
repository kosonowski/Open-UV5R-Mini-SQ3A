// node tests/boot_screen_emu.mjs (after building the NRF firmware)
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { PIC_BYTES } from '../web/lib/radio.js';
import { crc16 } from '../web/lib/cps.js';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, putSetting } from '../web/lib/settings.js';
import { radioVersionLabel } from '../web/lib/versions.js';

const nameAddr = 0xA800;
const prefsAddr = 0xA920;
const modeAddr = prefsAddr - 32;
const pictureAddr = 0x0C0000;
const pictureEnd = pictureAddr + PIC_BYTES;
const dir = 'build/tmp/boot-screen';
mkdirSync(dir, { recursive: true });

class BootRadio extends LineLink {
  constructor(flash, adc, watch) {
    super();
    this.text = [];
    this.outsideWrites = [];
    this.proc = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa',
      '--dir', process.env.SQ3A_FW_DIR || 'build/fw', '--serve',
      '--boot-lcd', '--texts', '--boot-adc', String(adc), '--ext', flash, ...(watch ? ['--boot-watch', String(watch)] : [])],
    { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.proc.stdout }).on('line', line => {
      if (line.startsWith('#boot-lcd ')) {
        this.frame = Buffer.from(line.slice('#boot-lcd '.length), 'hex');
      } else if (line.startsWith('#text ') && !this.frame) {
        this.text.push(line.replace(/^#text \d+ \d+ /, ''));
      } else if (line.startsWith('EXT WRITE OUTSIDE')) {
        this.outsideWrites.push(line);
      } else if (line !== '.' && !line.startsWith('#')) {
        this.gotText(line + '\n');
      }
    });
  }

  cmd(line) {
    return super.cmd(line, 180000);
  }

  async write(bytes) {
    this.proc.stdin.write(new TextDecoder().decode(bytes).replace(/\r\n/, '\n') + '\n\n');
  }

  async dump(path) {
    this.proc.stdin.write(`EXT ${path}\n`);
    await this.cmd('ping');
  }
}

async function boot(path, adc, test, watch) {
  const radio = new BootRadio(path, adc, watch);
  try {
    await radio.cmd('ping');
    assert.equal(radio.frame?.length, PIC_BYTES, 'the emulator captures the startup frame');
    await test(radio);
    assert.deepEqual(radio.outsideWrites, [], 'no writes outside the firmware slots');
  } finally {
    radio.proc.kill();
  }
}

function writeFixture(path, flash) {
  writeFileSync(path, flash);
  return path;
}

const stock = Buffer.alloc(0x200000, 0xFF);
const name = Buffer.alloc(32);
name.write('SQ3A R5');
name[12] = (0x5A + name.subarray(0, 12).reduce((sum, b) => sum + b, 0)) & 0xFF;
name.copy(stock, nameAddr);
stock.fill(0, prefsAddr, prefsAddr + 32);
stock.write('SQL1', prefsAddr);
stock[prefsAddr + 4] = 1; // existing Polish settings, no boot picture selected
stock.fill(Buffer.from([0x1F, 0x00]), pictureAddr + 2048, pictureEnd);
const initial = writeFixture(`${dir}/initial.bin`, stock);
const pictureSelected = `${dir}/picture.bin`;
const textSelected = `${dir}/text.bin`;
let bootSetting;

if (process.argv.includes('--sq3a-defaults')) {
  const values = {
    'BACKLIGHT': '30S', 'CHANNEL TAGS': 'OFF', 'S-METER': 'S ONLY', 'SINGLE VFO VIEW': 'HISTORY + GRAPH',
    'AWAKE LED': 'LED', 'LED INTERVAL': '5S', 'BATTERY ALERT': 'LED', 'MENU EXIT': '30S',
    'S-METER RATE': '500 MS', 'DTMF RX': 'OFF',
  };
  const choices = {
    'BACKLIGHT': [3, '15S'], 'CHANNEL TAGS': [1, 'SUBTLE'], 'S-METER': [1, 'S + DBM'],
    'SINGLE VFO VIEW': [0, 'RX/TX HISTORY'], 'AWAKE LED': [0, 'OFF'], 'LED INTERVAL': [8, '9S'],
    'BATTERY ALERT': [0, 'OFF'], 'MENU EXIT': [1, '10S'],
    'S-METER RATE': [0, 'LIVE'], 'DTMF RX': [1, 'ON'],
  };
  const rows = async radio => {
    const { sections } = await readConf(radio);
    const groups = await Promise.all(['SYSTEM', 'APPEARANCE'].map(name =>
      readSection(radio, sections.find(section => section.name === name).id)));
    return Object.fromEntries(groups.flat().filter(row => Object.hasOwn(values, row.name)).map(row => [row.name, row]));
  };
  const check = (entries, expected) =>
    assert.deepEqual(Object.fromEntries(Object.entries(entries).map(([name, row]) => [name, row.value])), expected);
  const empty = Buffer.from(stock);
  empty.fill(0xFF, prefsAddr, prefsAddr + 32);
  await boot(writeFixture(dir + '/defaults-empty.bin', empty), 752, async radio => {
    const current = await rows(radio);
    check(current, values);
    const state = async () => (await radio.cmd('state'))[0];
    const uptime = async () => Number(/up_ms (\d+)/.exec(await state())[1]);
    const wait = async ms => {
      const first = await uptime();
      while (await uptime() - first < ms) await radio.cmd('ping');
    };
    for (const key of ['MENU', '9']) {
      await radio.cmd(`key ${key} 70`);
      await wait(250);
    }
    const screen = (await radio.cmd('screen')).join('\n');
    assert.match(screen, /\bSYSTEM\b/, '9 opens the System section');
    assert.match(screen, /\b01\s+BEEP\b/, 'the System section starts at 01');
    await wait(28_500);
    assert.match(await state(), /screen MENU/);
    await wait(2_000);
    assert.match(await state(), /screen MAIN/, 'the menu closes after 30 seconds');

    const dtmf = current['DTMF RX'];
    const heard = async digits => {
      radio.proc.stdin.write('RX 1 190\n');
      await wait(350);
      radio.proc.stdin.write('DTMF ' + digits + '\n');
      await wait(450);
      return (await radio.cmd('screen')).join('\n');
    };
    assert.doesNotMatch(await heard('12'), /\bDTMF\b/, 'a fresh installation ignores received DTMF');
    radio.proc.stdin.write('DTMF \nRX 0\n'); // End the injected tone sequence and carrier.
    await wait(350);
    assert.equal((await putSetting(radio, dtmf.id, 1)).value, 'ON');
    assert.match(await heard('34'), /\bDTMF\s+34\b/, 'enabling DTMF displays received digits');
    assert.equal((await putSetting(radio, dtmf.id, 0)).value, 'OFF');
    assert.doesNotMatch(await heard('56'), /\bDTMF\b/, 'turning DTMF off clears the display and ignores new tones');
  });

  const config = Buffer.alloc(0x60);
  config[3] = 3;     // factory firmware's backlight
  config[0x21] = 1;  // factory firmware's 10-second menu timeout
  config.writeUInt16LE(crc16(config.subarray(0, 0x5E)), 0x5E);
  const fresh = Buffer.from(empty);
  config.copy(fresh, 0x9010);
  const saved = dir + '/defaults-saved.bin';
  await boot(writeFixture(dir + '/defaults-factory.bin', fresh), 752, async radio => {
    check(await rows(radio), values);
    await radio.dump(saved);
  });
  const result = readFileSync(saved);
  assert.equal(result.toString('ascii', prefsAddr, prefsAddr + 4), 'SQL1');
  assert.equal(result[prefsAddr + 5], 1, 'first installation saves DTMF RX as off');
  assert.equal(result[prefsAddr + 8] & 2, 2, 'per-section numbering is saved');
  assert.equal(result[0x9010 + 0x60 + 0x21], 5, 'first installation saves the 30-second stock menu timer');
  await boot(saved, 752, async radio => {
    const current = await rows(radio);
    check(current, values);
    for (const [name, [choice, expected]] of Object.entries(choices))
      assert.equal((await putSetting(radio, current[name].id, choice)).value, expected, name);
    await radio.dump(saved);
  });
  await boot(saved, 752, async radio =>
    check(await rows(radio), Object.fromEntries(Object.entries(choices).map(([name, [, value]]) => [name, value]))));

  const legacy = Buffer.from(fresh);
  config[0x40] = 0xA5;  // an old Open settings log, with the original standby LED bit turned off
  config.writeUInt16LE(crc16(config.subarray(0, 0x5E)), 0x5E);
  config.copy(legacy, 0x9010);
  await boot(writeFixture(dir + '/defaults-legacy.bin', legacy), 752, async radio => {
    const current = await rows(radio);
    assert.deepEqual(['BACKLIGHT', 'MENU EXIT', 'AWAKE LED'].map(name => current[name].value), ['15S', '10S', 'OFF']);
  });
  console.log('The new profile applies to erased and factory settings. Saved SQ3A and older Open preferences persist.');
  process.exit(0);
}

if (process.argv.includes('--installer-layout-defaults')) {
  const clean = Buffer.from(stock);
  clean.fill(0xFF, prefsAddr, prefsAddr + 32);
  const initialLayout = writeFixture(dir + '/layout-empty.bin', clean);
  const saved = dir + '/layout-saved.bin';
  const layout = async radio => {
    const config = await readConf(radio);
    const scan = await readSection(radio, config.sections.find(s => s.name === 'SCAN').id);
    const appearance = await readSection(radio, config.sections.find(s => s.name === 'APPEARANCE').id);
    return [scan.find(row => row.name === 'WATCH MODE'), ...['S-METER', 'CHANNEL TAGS'].map(name =>
      appearance.find(row => row.name === name))];
  };
  const values = rows => rows.map(row => row.value);
  await boot(initialLayout, 752, async radio => {
    assert.deepEqual(values(await layout(radio)), ['MULTIWATCH VFO-B', 'OFF', 'OFF']);
    await radio.dump(saved);
  });
  assert.equal(readFileSync(saved)[prefsAddr + 8] >> 4, 0, 'successful saves consume the pending watch mode');
  await boot(saved, 752, async radio => {
    const rows = await layout(radio);
    assert.deepEqual(values(rows), ['MULTIWATCH VFO-B', 'OFF', 'OFF']);
    await putSetting(radio, rows[0].id, 1);
    await putSetting(radio, rows[1].id, 2);
    await putSetting(radio, rows[2].id, 1);
    await radio.dump(saved);
  });
  await boot(saved, 752, async radio => {
    assert.deepEqual(values(await layout(radio)), ['SINGLE WATCH', 'S ONLY', 'SUBTLE']);
  });
  const legacy = readFileSync(saved);
  legacy.fill(0xFF, prefsAddr, prefsAddr + 32);
  legacy[modeAddr + 25] = 1;
  legacy[modeAddr + 26] = 'V'.charCodeAt(0);
  await boot(writeFixture(dir + '/layout-old-watch.bin', legacy), 752, async radio => {
    assert.deepEqual(values(await layout(radio)), ['SINGLE VFO', 'OFF', 'OFF']);
  });
  // Preferences may have been written before a power loss without the corresponding mode record.
  const pending = Buffer.from(stock);
  pending[prefsAddr + 8] = 4 << 4;
  await boot(writeFixture(dir + '/layout-pending.bin', pending), 752, async radio => {
    assert.equal(values(await layout(radio))[0], 'MULTIWATCH VFO-B');
  });
  console.log('Installer layout settings persist, preserve an existing mode, and resume an interrupted first save.');
  process.exit(0);
}

if (process.argv.includes('--watch-keys')) {
  const fixture = Buffer.from(stock);
  fixture[prefsAddr + 4] = 0;
  const source = writeFixture(dir + '/watch-initial.bin', fixture);
  const saved = dir + '/watch-saved.bin';
  const mode = async radio => {
    const scan = (await readConf(radio)).sections.find(s => s.name === 'SCAN');
    return (await readSection(radio, scan.id)).find(row => row.name === 'WATCH MODE')?.value;
  };
  for (const [digit, expected] of [[4, 'MULTIWATCH VFO-B'], [3, 'DUAL WATCH'], [1, 'SINGLE VFO'], [2, 'SINGLE WATCH']]) {
    await boot(digit === 4 ? source : saved, 752, async radio => {
      assert.equal(await mode(radio), expected);
      const state = (await radio.cmd('state'))[0];
      assert.match(state, /screen MAIN/);
      assert.doesNotMatch((await radio.cmd('screen')).join('\n'), /[1-4]--\.---/);
      await radio.dump(saved);
    }, digit);
    await boot(saved, 752, async radio => assert.equal(await mode(radio), expected));
    console.log(`Power-on ${digit} selects and saves ${expected} without entering digits.`);
  }
  process.exit(0);
}

if (process.argv.includes('--previews')) {
  for (const [mode, value] of [['text', 0], ['logo', 2]]) {
    for (const [locale, language] of [['en', 0], ['pl', 1]]) {
      const fixture = Buffer.from(stock);
      fixture[prefsAddr + 4] = language;
      fixture[prefsAddr + 10] = value;
      const path = dir + '/' + mode + '-' + locale;
      await boot(writeFixture(path + '.bin', fixture), 752, radio => {
        assert.ok(radio.text.includes(mode === 'logo' ? 'UV-5R MINI' : 'SQ3A R5'));
        assert.ok(radio.text.includes(language ? '93% / 8,17 V' : '93% / 8.17 V'));
        writeFileSync(path + '.rgb565be', radio.frame);
      });
    }
  }
  console.log('Captured both startup screens in Polish and English.');
  process.exit(0);
}

if (process.argv.includes('--installer-defaults')) {
  const clean = Buffer.from(stock);
  clean.fill(0xff, prefsAddr, prefsAddr + 32);
  const empty = writeFixture(dir + '/installer-empty.bin', clean);
  const saved = dir + '/installer-saved.bin';
  await boot(empty, 752, async radio => {
    assert.ok(radio.text.includes('UV-5R MINI'));
    assert.ok(radio.text.includes('93% / 8,17 V'));
    await radio.dump(saved);
    const prefs = readFileSync(saved).subarray(prefsAddr, prefsAddr + 32);
    assert.equal(prefs.toString('ascii', 0, 4), 'SQL1');
    assert.equal(prefs[4], 1);
    assert.equal(prefs[10], 2);
  });
  const old = Buffer.from(stock);
  old[prefsAddr + 4] = 0;
  await boot(writeFixture(dir + '/installer-existing.bin', old), 752, radio => {
    assert.ok(radio.text.includes('SQ3A R5'));
    assert.ok(radio.text.includes('93% / 8.17 V'));
    assert.ok(!radio.text.includes('UV-5R MINI'));
  });
  console.log('Build defaults initialise an empty record; previous firmware settings take precedence.');
  process.exit(0);
}

await boot(initial, 752, async radio => {
  assert.equal(radio.frame.readUInt16BE(0), 0x0000);
  const nameRows = radio.frame.subarray(33 * 256, 49 * 256);
  const batteryRows = radio.frame.subarray(70 * 256, 78 * 256);
  const gray = Buffer.from([0xC6, 0x18]);
  assert.ok(nameRows.includes(Buffer.from([0x07, 0xE0])), 'the name is drawn in green');
  assert.ok(batteryRows.includes(gray), 'the battery status is drawn in gray');
  assert.ok(!radio.frame.subarray(78 * 256).includes(gray), 'the battery status fits in an eight-pixel line');
  assert.ok(radio.text.includes('SQ3A R5'));
  assert.ok(radio.text.includes('93% / 8,17 V'));
  const buildLine = (await radio.cmd('up info')).find(line => line.startsWith('sq3a '));
  const [, version, utcMinute] = /^sq3a (\S+) (\d{4}-\d{2}-\d{2} \d{2}:\d{2}):\d{2}$/.exec(buildLine);
  for (const [label, y] of [['SQ3A.PL', 9], [radioVersionLabel(version), 94], [utcMinute + ' UTC', 108]]) {
    assert.ok(radio.text.includes(label), `boot label: ${label}`);
    const rows = radio.frame.subarray(y * 256, (y + 8) * 256);
    assert.ok(rows.includes(Buffer.from([0x94, 0xB2])), 'the build information is drawn in muted gray');
  }
  writeFileSync(`${dir}/identity.rgb565be`, radio.frame);
  const conf = await readConf(radio);
  const display = conf.sections.find(s => s.name === 'APPEARANCE');
  assert.ok(display);
  const rows = await readSection(radio, display.id);
  const nameSetting = rows.find(row => row.name === 'RADIO NAME');
  bootSetting = rows.find(row => row.name === 'BOOT SCREEN');
  assert.equal(bootSetting.value, 'TEXT');
  assert.equal((await putSetting(radio, nameSetting.id, 'ALT UNIT 007')).value, 'ALT UNIT 007');
  assert.equal((await putSetting(radio, bootSetting.id, 1)).value, 'PICTURE');
  await radio.dump(pictureSelected);
});
console.log('Text is the default. The name, battery, version, UTC timestamp and SQ3A.PL fit on the startup screen.');

await boot(pictureSelected, 752, async radio => {
  assert.equal(radio.frame.readUInt16BE(0), 0xFFFF);
  assert.equal(radio.frame.readUInt16BE(2048), 0x001F);
  assert.equal(radio.frame.readUInt16BE(PIC_BYTES - 2), 0x001F);
  assert.ok(!radio.text.includes('93% / 8,17 V'));
  assert.ok(!radio.text.includes('SQ3A.PL'), 'the selected picture has no caption');
  assert.equal((await putSetting(radio, bootSetting.id, 0)).value, 'TEXT');
  await radio.dump(textSelected);
});
console.log('The stored picture survives restart and draws past its white upper rows.');

await boot(textSelected, 0, radio => {
  assert.equal(radio.frame.readUInt16BE(0), 0);
  assert.ok(radio.text.includes('ALT'));
  assert.ok(radio.text.includes('UNIT 007'));
  for (const y of [24, 44]) assert.ok(radio.frame.subarray(y * 256, (y + 16) * 256).includes(Buffer.from([0x07, 0xE0])));
  assert.ok(radio.text.includes('--% / -- V'));
  assert.deepEqual(readFileSync(textSelected).subarray(pictureAddr, pictureEnd),
    stock.subarray(pictureAddr, pictureEnd));
  writeFileSync(`${dir}/long-identity.rgb565be`, radio.frame);
});
console.log('Returning to text keeps the picture and displays the saved name with an unavailable reading.');

const cleared = readFileSync(pictureSelected);
cleared.fill(0xFF, pictureAddr, pictureEnd);
cleared[prefsAddr + 4] = 0; // English
cleared[prefsAddr + 7] = 93; // calibrated display scale
await boot(writeFixture(`${dir}/no-picture.bin`, cleared), 752, radio => {
  assert.equal(radio.frame.readUInt16BE(0), 0);
  assert.ok(radio.text.includes('UNIT 007'));
  assert.ok(radio.text.includes('100% / 8.17 V'));
  assert.ok(radio.text.includes('SQ3A.PL'), 'the picture fallback includes the text footer');
});
console.log('An empty picture slot falls back to text and shows the calibrated percent and English voltage.');

const main = Buffer.from(stock);
main[prefsAddr + 10] = 3;
await boot(writeFixture(dir + '/main.bin', main), 752, async radio => {
  assert.ok(!radio.text.includes('SQ3A.PL'), 'Direct startup skips the welcome screen');
  assert.match((await radio.cmd('state'))[0], /screen MAIN/);
  const conf = await readConf(radio);
  const rows = await readSection(radio, conf.sections.find(s => s.name === 'APPEARANCE').id);
  assert.equal(rows.find(row => row.name === 'BOOT SCREEN').value, 'MAIN SCREEN');
});
console.log('Main screen starts directly, with no welcome screen.');
