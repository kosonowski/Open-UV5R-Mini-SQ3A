// WATCH MODE in the built image in the emulator: SINGLE VFO draws one side, A/B switches it, dual watch brings both
// back, and the choice is kept over power-off. The screens are written to build/ui/watch_*.hex.
//   node tests/watch_emu.mjs            all watch tests
//   node tests/watch_emu.mjs --scan-display   scan and display timing only
//   node tests/watch_emu.mjs --mw-auto-resume automatic return after a manual pause
//   node tests/watch_emu.mjs --mw-switch      Multiwatch A/B, pause and PTT targets
//   node tests/watch_emu.mjs --mw-back        A/B interrupts B reception for the resume delay
//   node tests/watch_emu.mjs --mw-reload      pause hint and fresh scan after a CPS channel write
//   node tests/watch_emu.mjs --reverse-badge  compact Reverse indicator on the main screen
//   node tests/watch_emu.mjs --key-notes      localized, queued keypad confirmations
//   node tests/watch_emu.mjs --mw-return      Multiwatch return channel and preference persistence
//   node tests/watch_emu.mjs --mw-ptt-b       listen on the repeater output after PTT-B
//   node tests/watch_emu.mjs --ptt-matrix     A/B receive and PTT across watch modes
//   node tests/watch_emu.mjs --mw-tags        stable channel tags during Multiwatch scanning
//   node tests/watch_emu.mjs --mw-a-label     B scan label and status-bar RX timer
//   node tests/watch_emu.mjs --dw-rx-timer    one receive timer on the top bar in both layouts
//   node tests/watch_emu.mjs --fm-priority    show VFO-A/B during an FM interruption and return to FM
//   node tests/watch_emu.mjs --mw-audio       uninterrupted Multiwatch receive and priority after B goes quiet
//   node tests/watch_emu.mjs --rx-volume      channel volume on manual RX, Dual Watch and Multiwatch
//   node tests/watch_emu.mjs --mw-meter       signal view follows the heard Multiwatch channel
//   node tests/watch_emu.mjs --signal-meter-app  the built-in meter, even with the legacy add-on installed
//   node tests/watch_emu.mjs --mw-fast        quiet channels, full reception, priority and the saved setting
//   node tests/watch_emu.mjs --mw-exclude-a   skip B memories on A's current receive frequency
//   node tests/watch_emu.mjs --tx-display     repeater input on the transmitting side
//   node tests/watch_emu.mjs --zone-freq      zone, RX and TX labels while Multiwatch scans B
//   node tests/watch_emu.mjs --zone-buttons   V/M, star and scan with and without zones
//   node tests/watch_emu.mjs --vfo-highlight selected background, full-bright panels and persistence
//   node tests/watch_emu.mjs --about          About pages and build information
//   node tests/watch_emu.mjs --system-menu    System navigation and battery calibration
//   node tests/watch_emu.mjs --single-history Single VFO layout, activity and graph
//   node tests/watch_emu.mjs --focus         VFO Focus during Dual Watch and Multiwatch
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { radioInfo } from '../web/lib/updater.js';
import { radioVersionLabel } from '../web/lib/versions.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { blankCodeplug, changedBlocks, clearChannel, cloneCodeplug, encodeChannel, encodeZones, end, newChannel, setChannel, writeChanges } from '../web/lib/cps.js';
import { planRepeaterImport } from '../web/lib/repeaters.js';
import { buildExtra, extImage } from './userbuild.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const systemMenuOnly = process.argv.includes('--system-menu');
const FILE = systemMenuOnly ? 'build/tmp/watch_system_menu.bin' : 'build/tmp/watch_ext.bin';
mkdirSync('build/tmp', { recursive: true });
mkdirSync('build/ui', { recursive: true });

class Emu extends LineLink {
  constructor(ext, calib = false, traceText = false, tracePins = false, uartHex = false) {
    super();
    this.uartHex = uartHex;
    this.p = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', process.env.SQ3A_FW_DIR || 'build/fw', '--serve', '--lcd',
      ...(ext ? ['--ext', ext] : []), ...(calib ? ['--calib'] : []), ...(traceText ? ['--texts'] : []),
      ...(tracePins ? ['--pins'] : []), ...(uartHex ? ['--uart-hex'] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
    this.pttTx = [];
    this.pttTrace = [];
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('EXT WRITE OUTSIDE')) check(false, l);
      else if (l.startsWith('#lcd ')) { const x = l.split(' ')[2]; if (x !== 'same') this.lcd = x; }
      else if (l.startsWith('#uart-out ')) this.onBytes(Buffer.from(l.slice(10), 'hex'));
      else if (l.startsWith('#ptt-tx ')) this.pttTx.push(Number(l.split(' ')[1]));
      else if (l.startsWith('#ptt-step ')) this.pttTrace.push(l.slice(10));
      else if (l.startsWith('#pr ')) this.pttTrace.push(parseInt(l.slice(4), 16) & 1 ? 'tx on' : 'tx off');
      else if (l.startsWith('#pb ')) {
        const pins = parseInt(l.slice(4), 16);
        this.rxOpen = (pins & 0x0200) !== 0;
        const speaker = (pins & 0x0100) !== 0;
        if (speaker !== this.speaker) this.speakerChanges?.push(speaker);
        this.speaker = speaker;
      }
      else if (l.startsWith('#text ')) {
        if (l.includes('MW: A TRANSMIT') || /^#text \d+ 0 TOT \d+:\d\d VFO-A$/.test(l))
          this.sawTxA = true;
        this.displayEvents?.push(l);
      }
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) {
    if (this.uartHex) {
      // The binary hello may leave a partial line in the monitor parser.
      const bytes = this.lent ? Buffer.from(b) : Buffer.concat([Buffer.from('\n'), b]);
      this.p.stdin.write('UART ' + bytes.toString('hex') + '\n');
    } else {
      this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n');
    }
  }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async idle(n) { for (let i = 0; i < n; i++) await this.cmd('ping'); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) await this.idle(10); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 300); }
  async row(name = 'WATCH MODE') {
    for (const s of (await readConf(this)).sections) for (const x of await readSection(this, s.id)) if (x.name === name) return x;
  }
  async mode(k) { return (await putSetting(this, (await this.row()).id, k)).value; }
  async setting(name, value) { return (await putSetting(this, (await this.row(name)).id, value)).value; }
  async control(line) { this.p.stdin.write(line + '\n'); await this.idle(1); }
  async samples(ms) {
    const t = await this.up(), rows = [];
    while (await this.up() - t < ms) rows.push(await this.state());
    return rows;
  }
  // the panels' rows only: the status bar and the bottom line change by themselves
  async shot(name) {
    await this.wait(600);
    this.lcd = undefined;
    this.p.stdin.write('LCD\n');
    await this.idle(3);
    if (this.lcd) { this.last = this.lcd; }
    writeFileSync(`build/ui/watch_${name}.hex`, this.last);
    return this.last.slice(13 * 128 * 4, 112 * 128 * 4);
  }
  async save(f) { await this.wait(8000); this.p.stdin.write(`EXT ${f}\n`); await this.idle(5); }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}


const freqs = rows => rows.map(x => /freq (\S+)/.exec(x)[1]).filter((f, i, all) => i === 0 || f !== all[i - 1]);

if (process.argv.includes('--fm-priority')) {
  const file = `build/tmp/watch_fm_priority_${process.pid}.bin`;
  const flash = Buffer.alloc(0x200000, 0xff);
  flash.set(encodeChannel(newChannel({ name: 'FMONA', rx: 14552500 })));
  flash.set(encodeChannel(newChannel({ name: 'FMONB', rx: 43352500 })), 32);
  writeFileSync(file, flash);
  const r = new Emu(file, true, true, true);
  r.displayEvents = [];
  try {
    await r.setting('BAT SAVE', 0);
    await r.setting('BACKLIGHT', 0);
    await r.setting('LANGUAGE', 0);
    await r.mode(1);
    await r.setting('A/B', 0);
    await r.key('VM');
    await r.setting('A/B', 1);
    await r.key('VM');
    for (const digit of '002') await r.key(digit);
    await r.setting('A/B', 0);
    await r.mode(2);
    for (const [side, frequency] of [['A', 14552500], ['B', 43352500]]) {
      await r.key('#');
      await r.key('0');
      await r.wait(1500);
      check((await r.state()).includes('app FM_RADIO'), 'FM app opens for VFO-' + side);
      r.displayEvents.length = 0;
      await r.control('RX ' + frequency + ' 180');
      await r.wait(1500);
      const during = await r.state();
      check(during.includes('app FM_RADIO') && r.rxOpen && r.speaker, 'VFO-' + side + ' has audio: ' + during);
      check(r.displayEvents.some(line => line.includes('FMON' + side)), 'the main screen draws the VFO-' + side + ' channel');
      r.displayEvents.length = 0;
      await r.control('RX 0');
      await r.wait(7500);
      const resumed = await r.state();
      check(resumed.includes('app FM_RADIO') && !r.rxOpen, 'FM resumes after the VFO-' + side + ' call: ' + resumed);
      check(r.displayEvents.some(line => line.includes('FM RADIO')), 'the FM screen returns after the VFO-' + side + ' call');
      await r.key('EXIT');
      check(!(await r.state()).includes('app FM_RADIO'), 'EXIT closes the resumed FM app');
    }
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--vfo-highlight')) {
  const file = `build/tmp/watch_vfo_highlight_${process.pid}.bin`, saved = file.replace('.bin', '_saved.bin');
  const flash = Buffer.alloc(0x200000, 0xff);
  flash.set(encodeChannel(newChannel({ name: 'SR3PO', rx: 43920000, tx: 43160000 })));
  flash.set(encodeChannel(newChannel({ name: 'DIRECT', rx: 14555000 })), 32);
  writeFileSync(file, flash);
  let r = new Emu(file, true, false, true);
  const getFrame = async name => {
    await r.shot('vfo_highlight_' + name + '_' + process.pid);
    return Buffer.from(r.last, 'hex');
  };
  const pixel = (frame, x, y) => frame.readUInt16BE((128 * y + x) * 2);
  const colorIn = (frame, y, color) => {
    for (let dy = 0; dy < 16; dy++)
      for (let x = 10; x < 82; x++)
        if (pixel(frame, x, y + dy) === color) return true;
    return false;
  };
  const panels = (frame, a, b) => pixel(frame, 1, 45) === a && pixel(frame, 1, 97) === b;
  const navy = 0x118e, daylightBlue = 0xe77e;

  try {
    await r.setting('BAT SAVE', 0);
    await r.setting('BACKLIGHT', 0);
    await r.mode(1);
    await r.setting('A/B', 0);
    await r.key('VM');
    await r.setting('A/B', 1);
    await r.key('VM');
    for (const digit of '002') await r.key(digit);
    await r.setting('A/B', 0);
    check((await r.row('VFO HIGHLIGHT')).value === 'DIM', 'older settings default to dimming the secondary VFO');
    const classic = await getFrame('classic');
    check(panels(classic, 0, 0) && !colorIn(classic, 86, 0xffff), 'the dimming option keeps the classic two-VFO appearance');

    check(await r.setting('VFO HIGHLIGHT', 1) === 'BACKGROUND', 'the appearance setting offers Background');
    const dark = await getFrame('dark');
    check(panels(dark, navy, 0) && colorIn(dark, 34, 0xffff) && colorIn(dark, 86, 0xffff),
      'A uses navy and both names retain full white text');

    await r.mode(2);
    await r.control('RX 14555000 174');
    await r.wait(1000);
    const receiving = await getFrame('dual_rx');
    check(r.speaker && panels(receiving, navy, 0) && colorIn(receiving, 86, 0x06ea),
      'B can receive in green while A keeps its selected background');
    await r.control('RX 0');
    await r.mode(1);
    await r.key('AB');
    check(panels(await getFrame('switched'), 0, navy), 'A/B moves the tint and repaints the previous panel');

    await r.setting('DAYLIGHT DISPLAY', 1);
    await r.setting('CHANNEL TAGS', 2);
    const day = await getFrame('day');
    check(panels(day, 0xffff, daylightBlue) && colorIn(day, 38, 0x10a4) && colorIn(day, 88, 0x10a4),
      'Daylight keeps both names dark and highlights B with pale blue with its tags off');
    await r.mode(0);
    check(panels(await getFrame('single'), 0xffff, 0xffff), 'Single VFO uses the normal background');
    await r.mode(1);
    await r.setting('S-METER', 0);
    await r.save(saved);
  } finally { r.end(); }
  r = new Emu(saved, true);
  try {
    check((await r.row('VFO HIGHLIGHT')).value === 'BACKGROUND' && (await r.row('S-METER')).value === 'OFF',
      'Background and the disabled S-meter both survive a reboot');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--mw-reload')) {
  const file = `build/tmp/watch_mw_reload_${process.pid}.bin`;
  const flash = Buffer.alloc(0x200000, 0xFF);
  const old = blankCodeplug();
  setChannel(old, 0, newChannel({ name: 'OLD B', rx: 14535000 }));
  flash.set(old.channels);
  writeFileSync(file, flash);
  const r = new Emu(file, true, true, true, true);
  const screen = async () => (await r.cmd('screen')).join('\n');
  const upload = async (before, after) => {
    const link = r.lend();
    try {
      return await writeChanges(link, changedBlocks(before, after));
    } finally {
      await end(link);
      link.release();
    }
  };

  try {
    await r.setting('LANGUAGE', 0);
    await r.setting('BAT SAVE', 0);
    await r.setting('A/B', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('MW RESUME', 30);
    await r.mode(3);
    await r.wait(4100);
    await r.control('RX 14535000 174');
    await r.wait(900);
    check(r.speaker && (await screen()).includes('MW: RX ON VFO-B'), 'Multiwatch receives the old B memory');
    await r.key('AB');
    check((await screen()).includes('MW: RESUME IN'), 'a long countdown is still running before the channel write');
    await r.control('RX 0');

    const updated = cloneCodeplug(old);
    clearChannel(updated, 0);
    setChannel(updated, 1, newChannel({ name: 'NEW B', rx: 14542500 }));
    check(await upload(old, updated) === 1, 'the CPS writes and verifies the new channel block');

    await r.control('RX 14542500 174');
    const after = freqs(await r.samples(1400));
    check(after.includes('145.425') && !after.includes('145.350'), 'upload cancels the old countdown and immediately probes the new memory');
    check(r.speaker && (await screen()).includes('NEW B'), 'Multiwatch displays and receives the new memory without a manual refresh');

    await r.setting('LANGUAGE', 1);
    r.displayEvents = [];
    await r.key('EXIT');
    await r.shot('mw_pause_' + process.pid);
    const pausePixels = r.last.slice(118 * 128 * 4, 126 * 128 * 4).match(/.{4}/g);
    check(r.displayEvents.some(line => line.startsWith('#text 118 0 MW WSTRZYMANE')) && pausePixels.includes('f945'),
      'the Polish pause status is red on the LCD');
    check(r.displayEvents.some(line => line.trimEnd() === '#text 118 104 EXIT'), 'the resume hint is aligned to the right edge');

    await r.wait(2200); // Save the language choice before reloading the codeplug again.
    const final = cloneCodeplug(updated);
    setChannel(final, 1, newChannel({ name: 'NEWER B', rx: 14547500 }));
    await upload(updated, final);
    await r.control('RX 14547500 174');
    check((await screen()).includes('MW WSTRZYMANE') && !r.speaker, 'upload preserves a manual pause');
    await r.key('EXIT');
    await r.wait(900);
    check(r.speaker && (await screen()).includes('NEWER B'), 'EXIT resumes Multiwatch on the newly uploaded channel');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--mw-back')) {
  const file = 'build/tmp/watch_mw_back.bin';
  const flash = Buffer.alloc(0x200000, 0xFF);
  flash.set(encodeChannel(newChannel({ name: 'ACTIVE B', rx: 14535000, tx: 14475000 })));
  writeFileSync(file, flash);
  const r = new Emu(file, true, true, true);
  const screen = async () => (await r.cmd('screen')).join('\n');

  try {
    await r.setting('LANGUAGE', 0);
    await r.setting('BAT SAVE', 0);
    await r.setting('A/B', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('MW RESUME', 3);
    await r.mode(3);
    await r.wait(4100); // let the startup notice clear before checking the status line
    await r.control('RX 14535000 174');
    await r.wait(1500);
    const onB = await screen();
    const heldB = r.speaker && onB.includes('MW: RX ON VFO-B');
    check(heldB, 'Multiwatch has locked on the B carrier');
    if (!heldB) console.log(await r.state(), onB, 'speaker:', r.speaker);
    await r.key('AB');
    const onA = await screen();
    const returnedA = !r.speaker && onA.includes('MW: RESUME IN');
    check(returnedA, 'A/B releases B and shows the resume countdown');
    if (!returnedA) console.log(await r.state(), onA, 'speaker:', r.speaker);
    check(freqs(await r.samples(1400)).join() === '145.200', 'the receiver stays on A through the configured pause');
    await r.wait(2100);
    check(r.speaker && (await r.state()).includes('freq 145.350 RX'), 'B reception resumes after the pause');
    check((await r.row('A/B')).value === 'A', 'the configured side remains A');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--reverse-badge')) {
  const file = 'build/tmp/watch_reverse_badge.bin';
  const flash = Buffer.alloc(0x200000, 0xFF);
  flash.set(encodeChannel(newChannel({ name: 'REPEATER', rx: 43920000, tx: 43160000 })));
  writeFileSync(file, flash);
  const r = new Emu(file, true, true);
  const toggle = async () => { await r.key('#'); await r.key('AB'); };

  try {
    await r.setting('BAT SAVE', 0);
    await r.mode(1);
    await r.setting('CHANNEL TAGS', 2);
    if ((await r.state()).includes(' VFO ')) await r.key('VM');
    for (const digit of '001') await r.key(digit);
    const original = await r.shot('reverse_off');
    await toggle();
    check((await r.state()).includes('freq 431.600'), 'Reverse tunes the repeater input');
    const on = await r.shot('reverse_on');
    const badge = (frame) => Array.from({ length: 8 }, (_, row) => {
      const start = ((row + 1) * 128 + 80) * 4;
      return frame.slice(start, start + 24);
    }).join('');
    check(badge(on) !== badge(original), 'Reverse draws a badge in the upper label');
    await toggle();
    check((await r.state()).includes('freq 439.200'), 'the second toggle restores the original frequency');
    check(badge(await r.shot('reverse_restored')) === badge(original), 'the badge disappears when Reverse is off');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--key-notes')) {
  const r = new Emu(null, true, true);
  const notices = () => r.displayEvents
    .filter(line => line.startsWith('#text 118 0 '))
    .map(line => line.slice(12).trimEnd());
  const shortcut = async key => { await r.key('#'); await r.key(key); };
  r.displayEvents = [];
  try {
    await r.cmd('ping');
    await r.mode(1);
    await r.setting('BAT SAVE', 0);
    await r.control('BATT 696');
    await r.setting('TX TIMEOUT', 1);
    await r.setting('FREQUENCY', '439.200');
    await r.setting('OFFSET', '7.6');
    await r.setting('SHIFT', 2);
    await r.wait(5000);

    const messages = [
      ['REVERSE', 'REVERSE OFF', 'MONITOR ON', 'MONITOR OFF'],
      ['ZAMIANA RX/TX', 'POWR\x85T RX/TX', 'MONITOR W\x83.', 'MONITOR WY\x83.'],
    ];
    for (const [language, expected] of messages.entries()) {
      await r.setting('LANGUAGE', language);
      await r.setting('SQUELCH', 3);
      r.displayEvents.length = 0;
      await shortcut('AB');
      await shortcut('AB');
      check(notices().at(-1) === expected[0],
        `Reverse stays visible when the next shortcut is pressed (language ${language})`);
      await shortcut('9');
      await shortcut('9');
      await r.wait(9500);
      const drawn = [...new Set(notices().filter(text => expected.includes(text)))];
      check(drawn.join('|') === expected.join('|'),
        `four confirmations appear in order (language ${language}): ${drawn.join(' / ')}`);
      check(!expected.includes(notices().at(-1)), 'the last confirmation expires');
      for (const value of [4, 5]) {
        await shortcut('UP');
        check(notices().at(-1) === (language ? 'BRAMKA  ' : 'SQUELCH ') + value,
          `squelch immediately shows the latest value ${value} (language ${language})`);
      }
      await r.wait(2600);
    }

    r.displayEvents.length = 0;
    await shortcut('AB');
    await shortcut('AB');
    await r.control('PTT a 100');
    await r.wait(5400);
    const drawn = notices();
    const tot = drawn.findIndex(text => text.startsWith('TOT '));
    check(tot >= 0 && drawn.lastIndexOf(messages[1][1]) > tot,
      'TX timeout has priority, and waiting confirmations continue after PTT release');

    await r.setting('LANGUAGE', 0);
    r.displayEvents.length = 0;
    await shortcut('AB');
    for (const mode of ['ON', ': 5S', ': 3S', ': 1S', 'OFF']) {
      const expected = 'FLASHLIGHT' + (mode.startsWith(':') ? mode : ' ' + mode);
      await r.key('LAMP');
      check(notices().at(-1) === expected, `flashlight immediately shows ${expected}`);
    }

    await r.control('PTT a 100');
    await r.wait(6500);
    const afterLamp = notices();
    const tx = afterLamp.findIndex(text => text.startsWith('TOT '));
    const lamp = afterLamp.lastIndexOf('FLASHLIGHT OFF');
    check(tx >= 0 && lamp > tx, 'the current flashlight message returns after TOT');
    check(afterLamp.lastIndexOf('REVERSE') > lamp, 'the earlier Reverse message returns when the flashlight message expires');
    check(afterLamp.slice(tx).filter(text => text.startsWith('FLASHLIGHT')).every(text => text === 'FLASHLIGHT OFF'),
      'no old flashlight mode appears after the interruption');

    await r.setting('LANGUAGE', 1);
    await r.mode(2);
    await shortcut('8');
    check(notices().at(-1) === 'MULTIWATCH', 'the watch shortcut shows only MULTIWATCH at the bottom');
    await r.wait(2500);
    await r.mode(2);
    await r.key('AB', 900);
    await r.key('DOWN');
    await r.key('MENU');
    check(notices().at(-1) === 'MULTIWATCH', 'the watch picker shows only MULTIWATCH at the bottom');
    check((await r.row()).value === 'MULTIWATCH VFO-B', 'the watch mode keeps its full name in settings');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--focus')) {
  const file = 'build/tmp/watch_focus.bin';
  const image = Buffer.alloc(0x200000, 0xFF);
  image.set(encodeChannel(newChannel({ name: 'FOCUS B', rx: 14535000, tx: 14475000, squelch: 3 })));
  writeFileSync(file, image);
  const r = new Emu(file, true, true, true);
  const screen = async () => (await r.cmd('screen')).join('\n');
  const toggle = async () => { await r.key('#'); await r.key('AB', 700); };
  try {
    await r.cmd('ping');
    await r.setting('LANGUAGE', 0);
    await r.setting('BAT SAVE', 0);
    await r.setting('SINGLE VFO VIEW', 0);
    await r.setting('CHANNEL TAGS', 2);
    await r.setting('A/B', 1);
    await r.setting('FREQUENCY', '145.350');
    await r.setting('A/B', 0);
    await r.setting('FREQUENCY', '145.200');
    for (const [mode, title] of [[2, 'DUAL WATCH'], [3, 'MULTIWATCH VFO-B']]) {
      await r.mode(mode);
      const start = await r.up();
      await r.control('RX 14535000 174');
      while (!(await r.state()).includes('freq 145.350 RX') || !r.speaker) {
        if (await r.up() - start > 5000) throw new Error(title + ' did not acquire the B signal');
        await r.wait(100);
      }
      r.speakerChanges = [];
      await toggle();
      const focus = await screen();
      const expected = mode === 2 ? '145.35' : 'FOCUSB';
      check(focus.includes('LAST RX') && focus.replace(/\s/g, '').includes(expected),
        title + ' shows the enlarged receiving VFO-B');
      if (!focus.includes('LAST RX') || !focus.replace(/\s/g, '').includes(expected)) console.log(focus);
      await r.shot('focus_tags_off_' + mode);
      const rowSize = 128 * 4;
      check(/^0+$/.test(r.last.slice(69 * rowSize, 78 * rowSize)),
        title + ' keeps the tag strip hidden in VFO Focus');
      await toggle();
      check(!(await screen()).includes('LAST TX'), title + ' returns to the two-VFO view');
      check(r.speaker && !r.speakerChanges.includes(false), title + ' keeps the audible B signal through both toggles');
      r.speakerChanges = undefined;
      check((await r.row()).value === title && (await r.row('A/B')).value === 'A', title + ' and A/B selection are preserved');
      await r.control('RX 0 0');
      await r.mode(1);
    }
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--single-history')) {
  const image = Buffer.alloc(0x200000, 0xFF);
  image.set(encodeChannel(newChannel({ name: 'ABCDEFGHIJKL', rx: 14520000, tx: 14520000 })));
  image.set(encodeChannel(newChannel({ name: 'SECOND', rx: 14532500, tx: 14532500 })), 32);
  const file = 'build/tmp/watch_single_history.bin';
  writeFileSync(file, image);
  const r = new Emu(file, true, true);
  r.displayEvents = [];
  const screen = async () => (await r.cmd('screen')).join('\n');
  const historyValue = (x, y) => r.displayEvents.findLast(l => l.startsWith(`#text ${y} ${x} `))?.split(' ').at(3);
  try {
    await r.cmd('ping');
    await r.control('BATT 696');
    await r.setting('BAT SAVE', 0);
    await r.mode(0);
    await r.setting('SINGLE VFO VIEW', 0);
    await r.setting('CHANNEL TAGS', 0);
    if ((await r.state()).includes(' VFO ')) await r.key('VM');
    for (const digit of '001') await r.key(digit);
    check(r.displayEvents.some(l => l === '#text 36 10 ABCDEFGHIJKL'),
      'the full 12-character memory fits on one tall row');
    await r.setting('CHANNEL TAGS', 2);
    await r.wait(480);
    check(r.displayEvents.some(l => l === '#text 40 10 ABCDEFGHIJKL'),
      'Single VFO lowers the name by four pixels with the tag strip hidden');
    check((await screen()).includes('LAST TX'), 'single VFO shows both history fields');
    await r.control('RX 14520000 180');
    await r.wait(1550);
    check(historyValue(6, 93) === '-', 'the current call is kept out of completed history');
    await r.control('RX 0');
    await r.wait(550);
    check(/^\d+S$/.test(historyValue(6, 93)), 'the completed RX activity gets an elapsed time');
    await r.control('PTT a 300');
    await r.wait(700);
    check(/^\d+S$/.test(historyValue(70, 93)), 'the completed transmission gets an elapsed time');
    await r.key('VM', 900);
    await r.key('EQ');
    const details = await screen();
    check(details.includes('RX DURATION') && details.includes('TX DURATION') && details.includes('RX PEAK') &&
          /-70 DBM/i.test(details), 'the V/M details show both durations and the RX peak');
    await r.key('EQ');
    check(/SIGNAL METER/.test(await screen()), 'the equals key returns to the signal view');
    await r.key('EXIT');
    await r.setting('SINGLE VFO VIEW', 2);
    check((await screen()).includes('-120'), 'the optional graph shows a dBm scale');
    r.displayEvents = [];
    for (const digit of '002') await r.key(digit);
    check(historyValue(20, 81) === '-' && historyValue(94, 81) === '-', 'changing memory selects its own history');
    await r.setting('SINGLE VFO VIEW', 1);
    check(!(await screen()).includes('LAST TX'), 'classic single VFO hides the history');
    await r.setting('SINGLE VFO VIEW', 2);
    await r.save(file);
  } finally { r.end(); }
  const reboot = new Emu(file, true);
  try {
    check((await reboot.row('SINGLE VFO VIEW')).value === 'HISTORY + GRAPH', 'the selected view survives a restart');
  } finally { reboot.end(); }
  process.exit(bad ? 1 : 0);
}

async function checkRxVolume() {
  const flash = Buffer.alloc(0x200000, 0xFF);
  const a = 14520000, b = 14535000, legacy = 14560000;
  [
    { name: 'LOUDER', rx: a, rxCorrection: 3 },
    { name: 'QUIETER', rx: b, rxCorrection: -5 },
    { name: 'LEGACY', rx: legacy },
  ].forEach((ch, n) => flash.set(encodeChannel(newChannel({ ...ch, tx: ch.rx })), n * 32));
  const file = 'build/tmp/watch_rx_volume.bin';
  writeFileSync(file, flash);
  const r = new Emu(file, true, false, true);
  const memory = async n => {
    if ((await r.state()).includes(' VFO ')) await r.key('VM');
    for (const key of String(n).padStart(3, '0')) await r.key(key);
  };
  const volume = async () => parseInt((await r.cmd('bk 48'))[0].split('=').at(-1), 16);
  const checkVolume = async (rx, level, what) => {
    const reg = 0xB00F | ((level ? 4 * level + 3 : 0) << 4);
    await r.control('RX 0');
    await r.wait(350);
    await r.control(`RX ${rx} 180`);
    const at = await r.up(), freq = `freq ${(rx / 1e5).toFixed(3)} `;
    let state, actual;
    do {
      state = await r.state();
      if (r.rxOpen && state.includes(freq)) {
        actual = await volume();
        if (actual === reg) break;
      }
    } while (await r.up() - at < 3000);
    check(actual === reg, `${what} (level ${level}, register ${actual?.toString(16)}, ${state})`);
  };
  try {
    await r.cmd('ping');
    await r.mode(1);
    await r.setting('BAT SAVE', 0);
    await r.setting('A/B', 0);
    await r.setting('VOLUME', 10);
    await memory(1);
    await checkVolume(a, 13, 'manual RX adds the memory correction');
    await r.setting('VOLUME', 15);
    await checkVolume(a, 15, 'positive correction clips at the top');
    await r.setting('VOLUME', 10);
    await r.setting('SQUELCH', 3);
    await checkVolume(a, 13, 'editing squelch on the radio keeps the memory correction');
    await memory(3);
    await checkVolume(legacy, 10, 'an older channel uses the standard volume');
    await memory(1);
    await r.setting('A/B', 1);
    await memory(2);
    await r.setting('A/B', 0);
    await r.mode(2);
    await checkVolume(b, 5, 'Dual Watch uses the correction of the B channel being heard');
    await r.mode(3);
    await checkVolume(b, 5, 'Multiwatch uses the correction of the B memory being scanned');
    await checkVolume(a, 13, 'Multiwatch restores the A memory correction for an A call');
    await r.mode(1);
    await r.setting('A/B', 1);
    await r.setting('VOLUME', 2);
    await checkVolume(b, 0, 'negative correction clips at the bottom');
    check(Number((await r.row('VOLUME')).value) === 2, 'the setting still holds the uncorrected volume');
  } finally { r.end(); }
}
if (process.argv.includes('--rx-volume')) {
  await checkRxVolume();
  process.exit(bad ? 1 : 0);
}

async function checkScanDisplay() {
  const flash = Buffer.alloc(0x200000, 0xFF);
  const channelCount = 7;                // not a multiple of the four fast probes per tick
  for (let i = 0; i < channelCount; i++) {
    flash.set(encodeChannel(newChannel({
      name: 'VIS' + (i + 1), rx: 14530000 + 10000 * i, squelch: i === 3 || i === 4 ? 0 : 1, hasExt: true,
    })), i * 32);
  }
  const file = 'build/tmp/watch_scan_view.bin';
  writeFileSync(file, flash);
  const r = new Emu(file, false, true);
  const focused = async () => (await r.cmd('screen')).join('\n');
  const topPixel = x => r.last.slice((128 + x) * 4, (129 + x) * 4);
  const scanIcon = () => topPixel(59) !== topPixel(58);

  async function observe(regex, duration = 3450) {
    const start = await r.up(), changes = [], radio = [];
    let last = '';
    for (let now = start; now - start < duration; now = await r.up()) {
      radio.push(await r.state());
      const label = (await focused()).match(regex)?.[1];
      if (label && label !== last) {
        changes.push([label, now]);
        last = label;
      }
    }
    const gaps = changes.slice(2).map(([_label, at], i) => at - changes[i + 1][1]);
    return { changes, gaps, hops: freqs(radio) };
  }

  try {
    await r.cmd('ping');
    await r.setting('BAT SAVE', 0);
    await r.setting('S-METER', 1);
    await r.mode(1);
    await r.key('VM');
    await r.key('#', 900);
    await r.shot('ordinary_scan_badge');
    check(scanIcon(), 'ordinary scanning shows the magnifier');
    const ordinary = await observe(/\bSCAN (\d{3})\b/);
    check(new Set(ordinary.hops).size === channelCount && ordinary.hops.length > 30,
      'ordinary scan checks all channels quickly (' + ordinary.hops.length + ' frequency changes)');
    check(ordinary.gaps.length > 0 && ordinary.gaps.every(ms => ms >= 930 && ms <= 1140),
      'ordinary scan displays the next memory roughly every second (' + ordinary.gaps.join(', ') + ' ms)');
    check(ordinary.changes.slice(1).every(([ch], i) => Number(ch) === Number(ordinary.changes[i][0]) % channelCount + 1),
      'the ordinary preview keeps the channel list order (' + ordinary.changes.map(([ch]) => ch).join(', ') + ')');

    // Pick a different memory from the one already shown. Carrier detection should replace the preview promptly.
    const shown = Number((await focused()).match(/\bSCAN (\d{3})\b/)?.[1]);
    const hit = shown === 4 ? 5 : 4;
    const rx = 14530000 + 10000 * (hit - 1);
    const foundAt = await r.up();
    await r.control('RX ' + rx + ' 180');
    let detected = false, currentScreen;
    while (await r.up() - foundAt < 800) {
      const screen = currentScreen = await focused();
      if (screen.includes('SCAN 00' + hit) && screen.replace(/\s/g, '').includes('VIS' + hit) && /-\d{2,3} DBM/.test(screen)) {
        detected = true;
        break;
      }
    }
    check(detected, 'on a carrier, ordinary scan shows the actual matching channel without waiting for the preview tick' +
      (detected ? '' : ' (expected VIS' + hit + ', ' + await r.state() + ', ' + currentScreen.replaceAll('\n', ' ') + ')'));
    await r.control('RX 0');
    await r.key('EXIT');
    check(await r.setting('SHOW SCAN CH', 0) === 'OFF', 'the dedicated scan labels can be switched off');
    await r.key('#', 900);
    const normal = await observe(/\bSCAN (\d{3})\b/);
    check(!normal.changes.length && new Set(normal.hops).size === channelCount &&
      Math.abs(normal.hops.length - ordinary.hops.length) <= ordinary.hops.length * 0.15,
      'the receiver scans at the same pace with scan labels off (' + normal.hops.length + ' frequency changes)');
    await r.key('EXIT');

    // Set B to memory and let A keep its original VFO, then start Multiwatch.
    await r.key('VM');
    await r.setting('FREQUENCY', '145.200');
    await r.key('AB');
    await r.key('VM');
    await r.key('AB');
    await r.setting('MW RESUME', 5);
    await r.setting('MW RETURN CH', 0);
    await r.wait(9000); // Let the notices from setting up both VFOs finish first.
    await r.mode(3);
    await r.shot('mw_badge_scanning');
    check(!scanIcon() && topPixel(13) === '7e5f', 'Multiwatch scans with a blue badge and no magnifier');
    check((await focused()).includes('MULTIWATCH ACTIVE'), 'starting Multiwatch shows a short status');
    const multiwatch = await observe(/\b(\d{3}) VIS[1-7]\b/, 8300);
    check(multiwatch.hops.includes('145.200') && new Set(multiwatch.hops.filter(f => f !== '145.200')).size === channelCount,
      'Multiwatch keeps cycling through B and checking priority A (' + multiwatch.hops.slice(0, 20).join(', ') + ')');
    check(multiwatch.gaps.length > 0 && multiwatch.gaps.every(ms => ms >= 930 && ms <= 1260),
      'the Multiwatch preview also updates roughly every second (' + multiwatch.gaps.join(', ') + ' ms)');
    check(multiwatch.changes.length > channelCount && multiwatch.changes.slice(1).every(([ch], i) => Number(ch) === Number(multiwatch.changes[i][0]) % channelCount + 1),
      'the Multiwatch preview follows memory order (' + multiwatch.changes.map(([ch]) => ch).join(', ') + ')');
    check(!(await focused()).includes('MULTIWATCH ACTIVE'), 'the active status clears while the classic preview keeps scanning');
    await r.control('RX 14560000 180');
    const started = await r.up();
    let received = false;
    let lastScreen;
    while (await r.up() - started < 4600) {
      const screen = lastScreen = await focused();
      if (/\b004 VIS4\b/.test(screen) && screen.includes('MW: RX ON VFO-B')) {
        received = true;
        break;
      }
    }
    check(received, 'Multiwatch still shows the actual B channel when reception interrupts the ordered preview' +
      (received ? '' : ' (' + await r.state() + ', ' + lastScreen?.replaceAll('\n', ' ') + ')'));
    await r.shot('mw_badge_receiving');
    check(!scanIcon() && topPixel(13) === '06ea', 'the MW badge is green while B is receiving');
    await r.control('RX 0');
    await r.shot('mw_badge_waiting');
    check(!scanIcon() && topPixel(13) === 'fe40', 'the MW badge is amber while waiting to resume');
    await r.key('EXIT');
    await r.shot('mw_badge_paused');
    check(!scanIcon() && topPixel(13) === '2987', 'the MW badge is grey while manually paused');

    check(await r.setting('DUAL VFO LAYOUT', 1) === 'LARGE NAMES', 'Large Names is selected');
    await r.key('EXIT');
    check((await focused()).includes('MULTIWATCH ACTIVE'), 'resuming Multiwatch shows the short status again');
    r.displayEvents = [];
    const quiet = freqs(await r.samples(3400));
    const writesToB = r.displayEvents.filter(line => {
      const y = Number(line.split(' ')[1]);
      return y >= 63 && y < 116; // lower panel between the separator and the footer
    });
    const still = await focused();
    check(quiet.includes('145.200') && new Set(quiet.filter(f => f !== '145.200')).size === channelCount,
      'Large Names still scans the same list and checks priority A');
    check(!writesToB.length && !/>00[1-7]/.test(still),
      'quiet scanning in Large Names never redraws B or shows a transient candidate (' + writesToB.length + ' text writes)');
    check(!still.includes('MULTIWATCH ACTIVE'), 'the active status also clears in Large Names');
    await r.shot('mw_large_scanning');
    check(!scanIcon() && topPixel(13) === '7e5f', 'the blue MW badge remains after the footer clears');

    await r.control('RX 14550000 180');
    const largeStarted = await r.up();
    let largeRx;
    do {
      largeRx = await focused();
    } while (!largeRx.includes('MW: RX ON VFO-B') && await r.up() - largeStarted < 3600);
    check(largeRx.includes('MW: RX ON VFO-B') && largeRx.replace(/\s/g, '').includes('VIS3'),
      'a real B reception still updates the large name and footer');
  } finally { r.end(); }
}
if (process.argv.includes('--scan-display')) {
  await checkScanDisplay();
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchTags() {
  const image = Buffer.alloc(0x200000, 0xFF);
  const memories = [
    { name: 'ASSIGNED', rx: 14535000, tx: 14475000, narrow: true, lowPower: true, squelch: 2, txTone: 885 },
    { name: 'LASTONE', rx: 14540000, tx: 14540000, squelch: 0, txTone: 1230 },
    { name: 'HOP3', rx: 14545000, tx: 0, squelch: 7 },
    { name: 'HOP4', rx: 14550000, tx: 0, narrow: true, squelch: 9 },
    { name: 'HOP5', rx: 14555000, tx: 0, lowPower: true, squelch: 8 },
    { name: 'HOP6', rx: 14560000, tx: 0, squelch: 7 },
    { name: 'HOP7', rx: 14565000, tx: 0, narrow: true, squelch: 9 },
  ];
  memories.forEach((ch, index) => image.set(encodeChannel(newChannel({ ...ch, hasExt: true })), index * 32));
  const file = 'build/tmp/watch_mw_tags.bin';
  writeFileSync(file, image);
  const r = new Emu(file);
  const screen = async () => (await r.cmd('screen')).join('\n');
  const tags = text => [...text.matchAll(/^(?:6[0-9a-f]|70)\|([^|]+)/gmi)].map(row => row[1].replace(/\s/g, '')).join('');

  async function checkHops(name, expected) {
    const start = await r.up(), observed = new Set(), wrong = new Set();
    while (await r.up() - start < 3600 && observed.size < 2) {
      const text = await screen();
      const probe = text.match(/\b00[1-7] (ASSIGNED|LASTONE|HOP[3-7])\b/)?.[1];
      if (!probe || probe === name) continue;
      observed.add(probe);
      if (!text.replace(/\s/g, '').includes(name) || !expected.test(tags(text))) wrong.add(`${probe}: ${tags(text)}`);
    }
    check(observed.size > 1 && !wrong.size, `B keeps the name and tags for ${name} while the header shows other scan entries` +
      (wrong.size ? ` (${[...wrong].join(', ')})` : ''));
  }

  try {
    await r.cmd('ping');
    await r.setting('BAT SAVE', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('SHOW B AS', 0);
    await r.key('AB');
    await r.key('VM');
    for (const digit of '001') await r.key(digit);
    await r.key('AB');
    await r.setting('MW RESUME', 1);
    await r.mode(3);
    await checkHops('ASSIGNED', /^FMNL-CT88\.5SQ2$/);

    const received = /^LASTRXWHCT123\.0(?:SQ)?0$/;
    await r.control('RX 14540000 180');
    const start = await r.up();
    let held = await screen();
    while (!held.includes('LAST RX') && await r.up() - start < 3600) held = await screen();
    check(held.includes('LAST RX') && received.test(tags(held)), `a qualified B reception switches to its own tags (${tags(held)})`);
    await r.control('RX 0');
    await r.wait(1400);
    await checkHops('LASTONE', received);
    await r.key('EXIT');
    check(received.test(tags(await screen())), 'pausing Multiwatch keeps the tags of the last received memory');
  } finally { r.end(); }
}
if (process.argv.includes('--mw-tags')) {
  await checkMultiwatchTags();
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--dw-rx-timer')) {
  const r = new Emu(null, true, true);
  r.displayEvents = [];
  const top = () => r.displayEvents.findLast(line => line.startsWith('#text 2 28 '))?.slice(11).trim();
  const screen = async () => (await r.cmd('screen')).join('\n');
  try {
    await r.cmd('ping');
    await r.setting('LANGUAGE', 0);
    await r.setting('BAT SAVE', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.key('AB');
    await r.setting('FREQUENCY', '145.350');
    await r.key('AB');
    await r.mode(2);
    await r.setting('DW RESUME', 0);

    for (const [layout, name] of [[0, 'Classic'], [1, 'Large Names']]) {
      await r.setting('DUAL VFO LAYOUT', layout);
      for (const [vfo, freq] of [['A', 14520000], ['B', 14535000]]) {
        r.displayEvents = [];
        await r.control('RX ' + freq);
        await r.wait(2900);
        const state = await r.state();
        check(state.includes(`freq ${(freq / 100000).toFixed(3)} RX`) && state.includes(' carrier ') &&
              /^00:0[1-9]$/.test(top() ?? ''),
          `${name} DW shows the RX time on top while receiving VFO-${vfo} (${top() ?? 'no timer'})`);
        check(!/\bRX \d+:\d{2}\b/.test(await screen()),
          `${name} DW has no second RX time below VFO-${vfo}`);
        await r.control('RX 0');
        await r.wait(450);
        check(top() === '', `${name} DW clears the RX time at the end of VFO-${vfo} reception`);
      }
    }

    await r.setting('DW RESUME', 5);
    await r.key('AB');
    await r.control('RX 14535000');
    await r.wait(1450);
    check(/^00:0[1-9]$/.test(top() ?? '') && !/\bRX \d+:\d{2}\b/.test(await screen()),
      'RX time takes the top slot while Dual Watch waits on the selected VFO');
    await r.control('RX 0');
    await r.wait(450);
    check(r.displayEvents.findLast(line => line.startsWith('#text 2 14 '))?.match(/DW [1-5]S$/),
      'the Dual Watch resume countdown reappears after reception');
    await r.setting('DW RESUME', 0);
    await r.setting('TX TIMEOUT', 1);
    r.displayEvents = [];
    await r.control('PTT b 1200');
    await r.wait(1450);
    check(r.displayEvents.some(line => /^#text 118 0 TOT \d+:\d{2} VFO-B$/.test(line)),
      'the transmit timeout still appears on the bottom line');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--mw-a-label')) {
  const memories = [
    { name: 'BASE B', rx: 43350000 },
    { name: 'SCAN TWO', rx: 14540000 },
    { name: 'SCAN THREE', rx: 14545000 },
  ];
  const flash = Buffer.alloc(0x200000, 0xff);
  memories.forEach((ch, n) => flash.set(encodeChannel(newChannel({ ...ch, squelch: 2, hasExt: true })), n * 32));
  const file = `build/tmp/watch_mw_a_label_${process.pid}.bin`;
  writeFileSync(file, flash);
  const r = new Emu(file, true, true);
  r.displayEvents = [];
  const statusText = x => r.displayEvents.findLast(line => line.startsWith('#text 2 ' + x + ' '));
  const screen = async () => (await r.cmd('screen')).join('\n');
  const label = text => text.match(/^44\|([^|]+)/m)?.[1].slice(2, 14).trim() || '';
  const large = text => text.match(/^58\|([^|]+)/m)?.[1].replace(/\s/g, '') || '';
  const otherScanLabel = /^(?:002 SCAN TWO|003 SCAN THR)$/;
  const rxA = text => text.includes('MW: RX ON VFO-A');
  async function until(matches) {
    const start = await r.up();
    let text;
    do {
      text = await screen();
      if (matches(text)) break;
    } while (await r.up() - start < 3600);
    return text;
  }

  try {
    await r.cmd('ping');
    await r.setting('BAT SAVE', 0);
    await r.setting('S-METER', 1);
    await r.setting('SHOW B AS', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.key('AB');
    await r.key('VM');
    for (const key of '001') await r.key(key);
    await r.key('AB');
    await r.setting('MW RESUME', 1);

    await r.control('RX 14520000 180');
    await r.mode(3);
    let displayed = await until(rxA);
    check(rxA(displayed) && label(displayed) === 'SCAN PAUSED', 'B shows a pause when A receives before the first scan (' + label(displayed) + ')');
    check(large(displayed) === 'BASEB', 'the assigned B name stays visible during the first A call (' + large(displayed) + ')');

    await r.control('RX 0');
    displayed = await until(text => otherScanLabel.test(label(text)));
    check(otherScanLabel.test(label(displayed)), 'the B scan resumes and advances past the assigned channel (' + label(displayed) + ')');
    await r.control('RX 14520000 180');
    displayed = await until(rxA);
    const frozen = label(displayed);
    check(rxA(displayed) && otherScanLabel.test(frozen),
      'B keeps a scanned channel name when A takes the receiver (' + frozen + ')');
    await r.wait(1300);
    displayed = await screen();
    check(label(displayed) === frozen && large(displayed) === 'BASEB', 'B holds its scan label and assigned name for the duration of the A call');
    check(statusText(14)?.endsWith(' MW') && /^#text 2 28 00:0[1-9]$/.test(statusText(28) || ''),
      'the top bar shows MW and counts an A call while the bottom line identifies A');
    if (process.argv.includes('--capture')) await r.shot('mw_a_scan_label');

    await r.control('RX 14540000 180');
    displayed = await until(text => text.includes('LAST RX'));
    check(label(displayed) === '002 SCAN TWO' && large(displayed) === 'SCANTWO', 'an actual B call updates both the scan label and the last received name');
    await r.wait(1300);
    check(/^#text 2 28 00:0[1-9]$/.test(statusText(28) || '') && (await screen()).includes('MW: RX ON VFO-B'),
      'the top bar counts a B call while the bottom line identifies B');
    await r.control('RX 14520000 180');
    displayed = await until(rxA);
    check(rxA(displayed) && label(displayed) === '002 SCAN TWO' && large(displayed) === 'SCANTWO',
      'A takes over and B still shows its last received name and frozen scan label (' + label(displayed) + ')');

    await r.mode(1);
    await r.wait(300);
    await r.setting('LANGUAGE', 1);
    await r.mode(3);
    const rxPolish = text => text.includes('MW: ODBIOR NA VFO-A');
    displayed = await until(rxPolish);
    check(rxPolish(displayed) && label(displayed) === 'SKAN CZEKA', 'the waiting label is localized for Polish');
    await r.control('RX 0');
    await r.wait(500);
    check(statusText(28)?.trimEnd() === '#text 2 28' && statusText(14)?.endsWith(' MW'),
      'the RX time clears after the call and MW remains on the bar');
    await r.setting('DW RESUME', 0);
    await r.key('AB');
    await r.wait(500);
    check(statusText(14)?.endsWith(' DW'), 'selecting B replaces the MW tag with DW');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchSwitch() {
  const repeater = JSON.parse(readFileSync('web/data/repeaters.json')).repeaters.find(r => r.name === 'SR3XX');
  const b = planRepeaterImport(blankCodeplug(), [repeater], false).additions[0].ch;
  const image = Buffer.alloc(0x200000, 0xFF);
  image.set(encodeChannel(newChannel({ name: 'SCAN RX', rx: 14535000, tx: 14475000 })));
  image.set(encodeChannel({ ...b, scan: false }), 32);
  image.set(encodeChannel(newChannel({ name: 'MANUAL', rx: 14555000, tx: 14495000 })), 64);
  const path = 'build/tmp/watch_mw_switch_' + process.pid + '.bin';
  writeFileSync(path, image);
  const r = new Emu(path, true);
  async function mwBadge(shot) {
    await r.shot(shot);
    // At B's top left, SIDE_MULTI paints its frame and SIDE_B leaves the corner blank.
    const row = 65 * 128 * 4;
    return r.last.slice(row, row + 4) !== r.last.slice(row + 8, row + 12);
  }
  try {
    await r.cmd('ping');
    await r.setting('FREQUENCY', '145.200');
    await r.setting('DW RESUME', 0);
    await r.setting('MW RESUME', 0);
    await r.setting('CHANNEL TAGS', 0);
    await r.key('AB');
    await r.key('VM');
    for (const digit of '002') await r.key(digit);
    await r.mode(3);
    const start = freqs(await r.samples(1250));
    check(start.includes('145.350') && !start.includes((b.rx / 100000).toFixed(3)), 'on A, Multiwatch skips the assigned B channel marked SCAN ADD off');
    check(await mwBadge('mw_switch_a'), 'B has the Multiwatch badge while A is selected');
    check(!(await crossedTx(r, 'mw_switch_tx')), 'the assigned B channel still has TX while it is excluded from scanning');
    await pressB(r);
    check(r.pttTx.join() === String(b.tx), 'PTT-B uses the assigned B repeater input, not a transient scan hop');

    await r.key('EXIT');
    check(freqs(await r.samples(700)).join() === '145.200', 'EXIT pauses Multiwatch on A');
    await r.key('AB');
    const dw = freqs(await r.samples(1400));
    check(dw.includes('145.200') && dw.includes((b.rx / 100000).toFixed(3)) && !dw.includes('145.350'),
      'B uses ordinary Dual Watch on the two selected frequencies');
    check(!(await mwBadge('mw_switch_b')), 'B displays the normal B badge');
    check(!(await r.cmd('screen')).join('\n').includes('MULTIWATCH'), 'B hides Multiwatch status');
    await r.key('EXIT');
    check((await r.row('A/B')).value === 'B', 'EXIT on B keeps the selected side');
    const power = await r.row('TX POWER');
    await r.setting('TX POWER', power.value === 'HIGH' ? 1 : 0);
    await r.key('AB');
    await r.wait(4100); // let the save confirmation clear from the bottom line
    const afterSwitch = freqs(await r.samples(1200));
    check(afterSwitch.join() === '145.200', 'returning to A restores the intentional pause');
    check(!(await crossedTx(r, 'mw_switch_power')), 'working B power changes do not incorrectly block TX on the saved repeater');
    await pressB(r);
    check(r.pttTx.join() === [b.tx, b.tx].join(), 'PTT-B can reply from the paused display after editing power on B');
    await r.key('EXIT');
    await r.wait(1500);
    check(freqs(await r.samples(1300)).includes('145.350'), 'another EXIT resumes scanning on A');

    await openScanList(r);
    await r.key('*');
    await r.key('MENU'); // only SCAN RX belongs to the custom list
    await r.key('#');
    await r.key('MENU');
    const custom = freqs(await r.samples(1250));
    check(custom.includes('145.350') && !custom.includes('145.550'), 'the custom list excludes the third memory');
    await r.control('RX 14535000');
    await r.wait(1900);
    check((await r.cmd('screen')).join('\n').includes('LAST RX'), 'the scan has a previous reply target');
    await r.control('RX 0');
    await r.setting('MW RETURN CH', 1);
    await r.key('AB');
    for (const digit of '003') await r.key(digit);
    check(!(await crossedTx(r, 'mw_manual_b')), 'B permits TX on a manually selected memory outside the custom list');
    await r.key('AB');
    check(!(await crossedTx(r, 'mw_manual_a')), 'returning to A keeps TX available for the new B memory');
    await pressB(r);
    check(r.pttTx.at(-1) === 14495000, 'PTT-B uses the manually selected memory in place of the previous reception');

    await r.control('RX 14535000');
    await r.wait(2600);
    check((await r.cmd('screen')).join('\n').includes('LAST RX'), 'the scanner receives the listed memory again');
    await r.key('DOWN');
    check(freqs(await r.samples(850)).join() === '145.200', 'DOWN keeps the receiver on A after removing the only scannable memory');
    await r.control('RX 0');
    await r.key('AB');
    for (const digit of '001') await r.key(digit);
    await r.key('AB');
    check(!(await crossedTx(r, 'mw_manual_skipped')), 'an explicitly selected B memory still has TX after a temporary scan exclusion');
    check(freqs(await r.samples(1250)).join() === '145.200', 'selecting an excluded memory for TX does not add it back to the scan');
    await pressB(r);
    check(r.pttTx.at(-1) === 14475000, 'PTT-B uses the selected memory even though its frequency remains skipped');
  } finally { r.end(); }
}
if (process.argv.includes('--mw-switch')) {
  await checkMultiwatchSwitch();
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchAutoResume() {
  const image = Buffer.alloc(0x200000, 0xFF);
  image.set(encodeChannel(newChannel({ name: 'SCAN RX', rx: 14535000 })));
  const file = 'build/tmp/watch_mw_auto.bin';
  const saved = 'build/tmp/watch_mw_auto_saved.bin';
  writeFileSync(file, image);
  const r = new Emu(file);
  try {
    await r.cmd('ping');
    await r.setting('BAT SAVE', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('MW RESUME', 0);
    await r.mode(3);
    check((await r.row('MW AUTO RESUME')).value === 'OFF', 'older settings leave manual pause indefinite');
    check(await r.setting('MW AUTO RESUME', 3) === '3S', 'automatic return delay can be set independently');
    await r.key('EXIT');
    check(freqs(await r.samples(1400)).join() === '145.200', 'scanning stays paused before the selected delay');
    check(freqs(await r.samples(2650)).includes('145.350'), 'the selected delay restarts scanning without pressing EXIT');
    await r.key('EXIT');
    await r.key('MENU');
    await r.wait(3200);
    check((await r.state()).includes('screen MENU'), 'the automatic return does not close an open menu');
    await r.key('EXIT');
    check(freqs(await r.samples(1200)).includes('145.350'), 'an overdue resume takes effect on the main screen');
    check(await r.setting('MW AUTO RESUME', 30) === '30S', '30-second delay is selectable');
    await r.save(saved);
  } finally { r.end(); }
  const restart = new Emu(saved);
  try {
    await restart.cmd('ping');
    check((await restart.row('MW AUTO RESUME')).value === '30S', 'auto resume setting survives power-off');
  } finally { restart.end(); }
}
if (process.argv.includes('--mw-auto-resume')) {
  await checkMultiwatchAutoResume();
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchSkips() {
  const file = 'build/tmp/watch_mw_skips.bin';
  const flash = Buffer.alloc(0x200000, 0xFF);
  for (const [i, name, rx] of [[0, 'TIMED', 14535000], [1, 'ALIAS', 14535000], [2, 'PERMANENT', 14545000]])
    flash.set(encodeChannel(newChannel({ name, rx, tx: rx })), i * 32);
  writeFileSync(file, flash);
  const r = new Emu(file, true);
  try {
    check((await r.row('MW SKIP TIME')).value === '3MIN', 'old settings default to a three-minute skip');
    await r.setting('FREQUENCY', '145.200');
    await r.setting('MW SMART', 1);
    await r.mode(3);
    await r.control('RX 14535000');
    await r.wait(1700);
    check((await r.cmd('screen')).join('\n').includes('LAST RX'), 'B receives a memory before UP skips it');
    const start = await r.up();
    await r.key('UP');
    check((await r.cmd('screen')).join('\n').includes('MW: TIMED SKIP'), 'UP announces the timed skip');
    await r.control('RX 14545000');
    await r.wait(1900);
    check(/freq 145\.4500* RX/.test(await r.state()) && (await r.cmd('screen')).join('\n').includes('LAST RX'),
      'another frequency is still received');
    await r.key('DOWN');
    await r.control('RX 0');
    await r.control(`ELAPSE ${start + 177000 - await r.up()}`);
    check(freqs(await r.samples(1400)).join() === '145.200', 'both aliases and the permanent skip are absent before expiry');
    await r.control('ELAPSE 4500');
    const after = freqs(await r.samples(1500));
    check(after.includes('145.350') && !after.includes('145.450'), 'the scan wakes up automatically and restores only the timed frequency');
    check(await r.setting('MW SKIP TIME', 5) === '6MIN', 'the duration can be set over the radio settings protocol');
    await r.save(file);
  } finally { r.end(); }

  const reboot = new Emu(file, true);
  try {
    check((await reboot.row('MW SKIP TIME')).value === '6MIN', 'the duration survives a restart');
    const after = freqs(await reboot.samples(1700));
    check(after.includes('145.350') && after.includes('145.450'), 'restarting clears both kinds of skip');
  } finally { reboot.end(); }
}
if (process.argv.includes('--mw-skips')) {
  await checkMultiwatchSkips();
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchReturn() {
  const image = Buffer.alloc(0x200000, 0xFF);
  for (const [index, [name, rx, tx]] of [
    ['REGULAR', 14535000, 14475000], ['ASSIGNED', 14545000, 14485000], ['HEARD', 14555000, 14495000],
  ].entries()) image.set(encodeChannel(newChannel({ name, rx, tx })), index * 32);
  const file = 'build/tmp/watch_mw_return.bin';
  writeFileSync(file, image);
  const r = new Emu(file, true);
  const screen = async () => (await r.cmd('screen')).join('\n');
  const firstB = async () => freqs(await r.samples(1400)).find(f => f !== '145.200');
  async function hear() {
    await r.control('RX 14555000');
    await r.wait(1500);
    check((await screen()).includes('LAST RX'), 'a qualified reception becomes the last heard channel');
  }
  async function fromB() {
    await r.key('AB');
    check((await r.row('A/B')).value === 'B' && !(await screen()).includes('LAST RX'), 'ordinary B still shows its assigned channel');
    await r.key('AB');
  }

  try {
    await r.cmd('ping');
    check((await r.row('MW RETURN CH')).value === 'LAST HEARD', 'last heard is the default for an old or blank preference');
    await r.setting('FREQUENCY', '145.200');
    await r.setting('MW RESUME', 1);
    await r.key('AB');
    await r.key('VM');
    for (const digit of '002') await r.key(digit);
    await r.mode(3);
    await hear();
    await r.control('RX 0');
    await r.wait(1500);
    check((await screen()).includes('LAST RX'), 'automatic resume keeps the last heard channel with LAST HEARD');
    await fromB();
    check((await screen()).includes('LAST RX'), 'last heard stays on the B panel after returning to A');
    await pressB(r);
    check(r.pttTx.at(-1) === 14495000, `PTT-B uses the last heard channel (${r.pttTx.join(',')})`);

    await r.key('EXIT');
    await r.cmd('key EXIT 70');
    check(await firstB() === '145.550', 'manual resume checks the last heard channel first');
    await r.key('EXIT');
    await r.setting('MW RETURN CH', 1);
    await r.cmd('key EXIT 70');
    check(await firstB() === '145.450', 'manual resume checks the assigned B channel first with the other preference');
    check(!(await screen()).includes('LAST RX'), 'manual resume restores the assigned B panel');

    await hear();
    await r.control('RX 0');
    await r.wait(150);
    check((await screen()).includes('LAST RX'), 'assigned mode still shows the heard channel during the quiet delay');
    await pressB(r);
    check(r.pttTx.at(-1) === 14495000 && (await r.state()).includes('freq 145.550 RX'),
      'PTT-B uses the heard repeater during the delay and listens on its output');
    await r.wait(1450);
    check(!(await screen()).includes('LAST RX'), 'automatic resume after PTT-B shows the assigned B channel');
    await pressB(r);
    check(r.pttTx.at(-1) === 14485000, 'PTT-B follows the assigned B panel after automatic resume');
    await r.wait(1450);

    await hear();
    await r.control('RX 0');
    await r.wait(1450);
    check(!(await screen()).includes('LAST RX'), 'automatically resuming from reception also shows the assigned B channel');
    await r.setting('MW RETURN CH', 0);
    check((await screen()).includes('LAST RX'), 'changing the return target back can still select the last received memory');
    await r.setting('MW RETURN CH', 1);
    await fromB();
    check(!(await screen()).includes('LAST RX'), 'returning to A restores the assigned B panel');
    await pressB(r);
    check(r.pttTx.at(-1) === 14485000, `PTT-B uses the assigned B channel after the return (${r.pttTx.join(',')})`);
    await r.save(file);
  } finally { r.end(); }

  const reboot = new Emu(file);
  try {
    check((await reboot.row('MW RETURN CH')).value === 'ASSIGNED VFO-B', 'the return preference survives a restart');
    check(!(await reboot.cmd('screen')).join('\n').includes('LAST RX'), 'startup uses the saved B assignment');
    await reboot.setting('LANGUAGE', 1);
    await reboot.key('MENU');
    await reboot.key('3');    // Scanning
    await reboot.key('UP');   // MW SKIP TIME
    await reboot.key('UP');   // MW RETURN CH
    check((await reboot.cmd('screen')).join('\n').includes('CEL POWROTU MW'), 'the scan menu displays the new setting in Polish');
  } finally { reboot.end(); }
}
if (process.argv.includes('--mw-return')) {
  await checkMultiwatchReturn();
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchPttB() {
  const image = Buffer.alloc(0x200000, 0xFF);
  image.set(encodeChannel(newChannel({ name: 'MANUAL B', rx: 43902500, tx: 43142500, scan: false })));
  image.set(encodeChannel(newChannel({ name: 'SCAN B', rx: 14535000, tx: 14475000 })), 32);
  image.set(encodeChannel(newChannel({ name: 'RX ONLY', rx: 14565000, tx: 0 })), 64);
  image.fill(0, 0xA920, 0xA940);
  image.write('SQL1', 0xA920);
  image[0xA928] = 2;  // PTT-B REPLY was explicitly OFF before upgrading.
  const file = 'build/tmp/watch_mw_ptt_b.bin';
  writeFileSync(file, image);
  const r = new Emu(file, true);
  const receiveB = state => /freq 439\.0250* RX/.test(state);
  const ptt = async side => { await r.control(`PTT ${side} 100`); await r.wait(150); };
  try {
    await r.cmd('ping');
    check(!(await r.row('PTT-B REPLY')), 'the former PTT-B switch is absent after upgrading');
    await r.setting('FREQUENCY', '145.200');
    await r.setting('BAT SAVE', 0);
    await r.setting('A/B', 1);
    await r.key('VM');
    for (const digit of '001') await r.key(digit);
    await r.setting('MW RESUME', 1);
    await r.mode(3);
    await r.wait(1500); // Clear the settings confirmation before checking the bottom line.

    await ptt('b');
    check(r.pttTx.join() === '43142500' && receiveB(await r.state()),
      'PTT-B transmits on the repeater input and immediately listens on its output');
    const quiet = (await r.cmd('screen')).join('\n');
    check(quiet.includes('MW: RESUME IN'), 'the return timer shows while B is quiet' +
      (quiet.includes('MW: RESUME IN') ? '' : ` (${quiet.replaceAll('\n', ' ')})`));
    await r.control('RX 43902500');
    const reply = await r.samples(1400);
    check(reply.length > 0 && reply.every(receiveB) && reply.some(s => s.includes(' carrier ')),
      'a reply on B keeps the receiver there beyond the one-second timeout');
    check((await r.cmd('screen')).join('\n').includes('MW: RX ON VFO-B'), 'the bottom line identifies VFO-B during the reply');
    await r.control('RX 0');
    const silence = await r.samples(650);
    check(silence.length > 0 && silence.every(receiveB), 'the quiet delay starts after the B carrier drops');
    const resumed = freqs(await r.samples(1450));
    check(resumed.includes('145.200') && resumed.includes('145.350') && (await r.row('A/B')).value === 'A',
      'the receiver resumes scanning with A still selected');

    await ptt('b');
    await ptt('a');
    check(r.pttTx.join() === '43142500,43142500,14520000' && (await r.state()).includes('freq 145.200 RX'),
      'PTT-A interrupts the B reply window and restores the A receive frequency');

    await r.key('EXIT');
    await r.setting('MW RESUME', 0);
    await ptt('b');
    check(receiveB(await r.state()), 'a paused Multiwatch listens briefly on B even with MW RESUME off');
    await r.wait(650);
    check((await r.state()).includes('freq 145.200 RX') && (await r.cmd('screen')).join('\n').includes('MULTIWATCH PAUSED'),
      'the short reply window ends on A without resuming the paused scan');

    await r.setting('MW RESUME', 1);
    await r.key('EXIT');
    await r.control('RX 14535000');
    await r.wait(1500);
    check((await r.cmd('screen')).join('\n').includes('LAST RX'), 'the scanned B memory becomes the last received channel');
    await r.control('RX 0');
    await ptt('b');
    check(r.pttTx.at(-1) === 14475000 && (await r.state()).includes('freq 145.350 RX'),
      'replying to the last received station also returns to its output, not the assigned B memory');

    await r.wait(1450);
    await r.setting('MW RETURN CH', 1);
    await r.control('RX 14565000');
    await r.wait(1600);
    check((await r.cmd('screen')).join('\n').includes('LAST RX'), 'the receive-only memory becomes the displayed B target');
    await r.control('RX 0');
    const sent = r.pttTx.length;
    await r.control('PTT b 350');
    await r.wait(250);
    const held = (await r.cmd('screen')).join('\n');
    check(held.includes('LAST RX') && held.includes('MW: B RX ONLY') && r.pttTx.length === sent,
      `PTT-B on a receive-only memory refuses TX without ending the quiet hold (${held.split('\n').at(-1)})`);
    await r.wait(1750);
    check(!(await r.cmd('screen')).join('\n').includes('LAST RX') && r.pttTx.length === sent,
      'a blocked PTT-B does not key the assigned memory when the countdown ends');
    await r.control('PTT -');
    await r.wait(250);
    await ptt('b');
    check(r.pttTx.length === sent + 1 && r.pttTx.at(-1) === 43142500, 'a new PTT-B press uses the now-visible assigned memory');
  } finally { r.end(); }
}
if (process.argv.includes('--mw-ptt-b')) {
  await checkMultiwatchPttB();
  process.exit(bad ? 1 : 0);
}

async function checkPttMatrix() {
  const image = Buffer.alloc(0x200000, 0xFF);
  const a = { key: 'a', id: 0, rx: 14520000, tx: 14460000 };
  const b = { key: 'b', id: 1, rx: 43902500, tx: 43142500 };
  image.set(encodeChannel(newChannel({ name: 'SCAN B', rx: b.rx, tx: b.tx })));
  const file = 'build/tmp/watch_ptt_matrix.bin';
  writeFileSync(file, image);
  const r = new Emu(file, true, false, true);
  const listening = async side => (await r.state()).includes(`freq ${(side.rx / 100000).toFixed(3)} RX`);
  const receiving = async side => await listening(side) && r.rxOpen;
  const signal = async (side, ms = 750) => {
    await r.control(`RX ${side?.rx ?? 0}`);
    await r.wait(ms);
  };
  const ptt = async side => {
    const start = r.pttTx.length;
    await r.control(`PTT ${side.key} 100`);
    await r.wait(150);
    return r.pttTx.slice(start).join();
  };
  const select = side => r.setting('A/B', side.id);
  const name = side => side.key.toUpperCase();
  const overlap = async (first, second, mode) => {
    r.pttTrace.length = 0;
    const start = r.pttTx.length;
    await r.control(`PTTSEQ ${first.key} 100 ab 30 ${second.key} 200`);
    await r.wait(2100);
    const trace = r.pttTrace;
    const ended = trace.lastIndexOf('tx off');
    check(r.pttTx.slice(start).join() === String(first.tx) && trace.lastIndexOf('ab') < ended && ended < trace.lastIndexOf('-'),
      `${mode}: TX on ${name(first)} ends before the overlapping ${name(second)} is released (${trace.join(', ')})`);
  };
  try {
    await r.cmd('ping');
    await r.setting('BAT SAVE', 0);
    await r.setting('AWAKE LED', 0);
    await r.setting('BUSY LOCK', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('OFFSET', '0.6');
    await r.setting('SHIFT', 2);
    await select(b);
    await r.setting('FREQUENCY', '439.025');
    await r.setting('OFFSET', '7.6');
    await r.setting('SHIFT', 2);

    for (const [mode, label] of [[0, 'Single VFO'], [1, 'Single Watch']]) {
      await r.mode(mode);
      for (const [selected, other] of [[a, b], [b, a]]) {
        await select(selected);
        await signal(other);
        check(await listening(selected) && !r.rxOpen, `${label} ${name(selected)} ignores a call on ${name(other)}`);
        await signal(selected);
        check(await receiving(selected), `${label} ${name(selected)} receives the selected side`);
        check(await ptt(selected) === String(selected.tx) && await receiving(selected),
          `${label} ${name(selected)} transmits on its own input and returns to its output`);
        check(await ptt(other) === String(other.tx) && await receiving(selected),
          `${label} ${name(selected)} can transmit on ${name(other)} and resumes its selected side`);
      }
    }

    await r.mode(2);
    await r.setting('DW RESUME', 0);
    for (const [selected, other] of [[a, b], [b, a]]) {
      await select(selected);
      await signal(other);
      check(await receiving(other), `Dual Watch with ${name(selected)} selected opens audio on ${name(other)}`);
      check(await ptt(other) === String(other.tx) && await receiving(other),
        `with busy lock off, PTT-${name(other)} uses its input and returns to its live output`);
      await r.setting('BUSY LOCK', 1);
      await r.wait(800);
      check(await receiving(other) && await ptt(other) === '', `with busy lock on, PTT-${name(other)} refuses the VFO already being heard`);
      await signal(selected, 3500);
      check(await receiving(selected) && await ptt(selected) === '',
        `with busy lock on, PTT-${name(selected)} also refuses the selected VFO while it is busy`);
      await signal(null, 2200);
      check(await ptt(selected) === String(selected.tx), `PTT-${name(selected)} can transmit after its carrier ends`);
      await r.setting('BUSY LOCK', 0);

      await overlap(selected, other, 'Dual Watch');

      await r.setting('DW RESUME', 5);
      await select(other);
      await select(selected); // Start a real manual A/B delay.
      await signal(other, 250);
      check(await listening(selected) && !r.rxOpen, `the manual Dual Watch delay keeps ${name(selected)} selected`);
      check(await ptt(other) === String(other.tx) && await receiving(other) && (await r.row('A/B')).value === name(selected),
        `PTT-${name(other)} can open a reply window during the manual Dual Watch delay`);
      await signal(null, 2400);
      check(await listening(selected), `the manual Dual Watch delay continues on ${name(selected)} after the reply`);
      await r.setting('DW RESUME', 0);
    }

    await select(a);
    await r.control('RX 1');
    await r.wait(850);
    check(await receiving(a), 'Dual Watch keeps A when carriers are present on both sides');
    const both = r.pttTx.length;
    await r.control('PTT ab 100');
    await r.wait(650);
    check(r.pttTx.slice(both).join() === String(a.tx) && await receiving(a),
      'pressing both PTTs from idle keys A only and returns to A');

    await signal(null);
    await select(b);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('OFFSET', '0.6');
    await select(a);
    await r.setting('BUSY LOCK', 1);
    await signal(a);
    check(await receiving(a) && await ptt(b) === '', 'busy lock also covers two VFOs sharing the same receive frequency');
    await signal(null);
    await r.setting('BUSY LOCK', 0);
    await select(b);
    await r.setting('FREQUENCY', '439.025');
    await r.setting('OFFSET', '7.6');

    await r.key('VM');
    for (const digit of '001') await r.key(digit);
    await r.setting('MW RESUME', 1);
    await r.mode(3);
    await signal(a);
    check(await receiving(a), 'Multiwatch receives A while B remains available for PTT');
    check(await ptt(b) === String(b.tx) && await listening(b),
      'PTT-B goes to the B repeater while somebody is transmitting on A');
    await signal(b);
    check(await receiving(b), 'Multiwatch opens B audio after PTT-B');
    check(await ptt(a) === String(a.tx) && await listening(a),
      'PTT-A leaves a live B reply and returns to A after transmitting');
    await signal(a);
    check(await receiving(a), 'Multiwatch opens A audio after PTT-A');
    await signal(null);
    await overlap(a, b, 'Multiwatch');
    await overlap(b, a, 'Multiwatch');
    const handoff = r.pttTx.length;
    await r.control('PTTSEQ b 100 - 25 a 100');
    await r.wait(950);
    check(r.pttTx.slice(handoff).join() === [b.tx, a.tx].join(), 'a separate PTT-A can take over during the B transmit tail');

    await r.setting('DW RESUME', 5);
    await select(b);
    await signal(a, 250);
    check(await listening(b) && !r.rxOpen, 'selecting B in Multiwatch starts its ordinary Dual Watch delay');
    check(await ptt(a) === String(a.tx) && await receiving(a) && (await r.row('A/B')).value === 'B',
      'with B selected in Multiwatch, PTT-A can still receive a reply during the Dual Watch delay');
  } finally { r.end(); }
}
if (process.argv.includes('--ptt-matrix')) {
  await checkPttMatrix();
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchAudio() {
  const flash = Buffer.alloc(0x200000, 0xff);
  flash.set(encodeChannel(newChannel({ name: 'SCAN RX', rx: 14535000, tx: 14475000, squelch: 2, hasExt: true })));
  const file = 'build/tmp/watch_mw_audio.bin';
  writeFileSync(file, flash);
  const r = new Emu(file, true);
  try {
    await r.cmd('ping');
    await r.setting('BAT SAVE', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('MW RESUME', 3);
    await r.mode(3);
    await r.control('RX 14535000');
    await r.wait(690);
    const reception = await r.samples(3600);
    const heardB = reception.filter(row => /freq 145\.350 RX .* carrier /.test(row));
    check(heardB.length === reception.length && heardB.length > 10,
      'qualified B audio stays open through several A priority periods (tuned: ' + freqs(reception).join(',') + ')');
    check((await r.row('A/B')).value === 'A', 'continuous B reception keeps A selected');
    await r.control('RX 14520000 180 120');
    await r.wait(1500);
    check((await r.state()).includes('freq 145.200 RX') && (await r.cmd('screen')).join('\n').includes('MW: RX ON VFO-A'),
      'A can take over during the B hold once the B signal ends');
    await r.setting('LANGUAGE', 1);
    await r.wait(1450);
    check((await r.cmd('screen')).join('\n').includes('MW: ODBIOR NA VFO-A'), 'the Polish bottom line names VFO-A in full');
    await r.control('RX 14535000');
    await r.wait(2900);
    check((await r.cmd('screen')).join('\n').includes('MW: ODBIOR NA VFO-B'), 'the Polish bottom line names VFO-B in full');
  } finally { r.end(); }
}
if (process.argv.includes('--mw-audio')) {
  await checkMultiwatchAudio();
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--mw-meter')) {
  const flash = Buffer.alloc(0x200000, 0xff);
  flash.set(encodeChannel(newChannel({ name: 'SCAN RX', rx: 14535000, tx: 14475000, squelch: 2, hasExt: true })));
  const file = `build/tmp/watch_mw_meter_${process.pid}.bin`;
  writeFileSync(file, flash);
  const r = new Emu(file, true, true, true);
  const tuned = (row, freq) => row.includes('freq ' + freq + ' RX');
  const meterOn = (side, freq) => r.displayEvents.some(line => line.replace(/ +/g, ' ').includes('VFO ' + side + ' ' + freq));
  async function checkReceive(freq, open, what) {
    const state = await r.state();
    check(tuned(state, freq) && r.speaker === open, what + ' (' + state + ')');
  }
  try {
    await r.cmd('ping');
    await r.setting('BAT SAVE', 0);
    await r.setting('A/B', 1);
    await r.setting('FREQUENCY', '433.500');
    await r.setting('A/B', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('MW RESUME', 1);
    const shortcut = await r.row('= HOLD');
    await putSetting(r, shortcut.id, (await readOptions(r, shortcut)).indexOf('SIGNAL LEVEL'));
    await r.mode(3);

    await r.control('RX 14535000 174');
    await r.wait(690);
    await checkReceive('145.350', true, 'playing the scanned B channel before opening the meter');
    r.displayEvents = [];
    r.speakerChanges = [];
    await r.key('VM', 900);
    await checkReceive('145.350', true, 'long V/M keeps the receiver and audio on the scanned B channel');
    check(meterOn('B', '145.350'), 'the meter header identifies the scanned frequency as VFO B');
    check((await r.row('A/B')).value === 'A', 'opening the meter does not change A/B selection');
    check((await r.row('FREQUENCY')).value === '145.2 MHZ', 'the program reads A settings during the B measurement');
    await r.key('UP');
    await checkReceive('145.350', true, 'zoom keeps listening to B');
    check(!r.speakerChanges.includes(false), 'opening, reading settings and zooming keep the speaker on throughout');
    r.speakerChanges = undefined;
    await r.control('RX 14520000 180 120');
    await r.wait(1400);
    await checkReceive('145.350', false, 'the open meter stays on the measured channel after its carrier ends');
    await r.key('EXIT');
    await r.wait(1650);
    await checkReceive('145.200', true, 'EXIT resumes Multiwatch and A can pick up a call');

    r.displayEvents = [];
    await r.key('VM', 900);
    check(meterOn('A', '145.200') && r.speaker, 'during an A call the meter opens on A');
    await r.key('EXIT');
    await r.control('RX 14535000 174');
    await r.wait(2700);
    await checkReceive('145.350', true, 'playing B again before opening with the alternate shortcut');
    r.displayEvents = [];
    await r.key('EQ', 900);
    check(meterOn('B', '145.350'), 'a meter shortcut assigned to holding = identifies the scanned B channel');
    await checkReceive('145.350', true, 'holding = keeps the same B call');
    await r.key('EXIT');
    await checkReceive('145.350', true, 'EXIT keeps a B call that is still in progress');
    check(r.rxOpen, 'the receive indicator stays lit after EXIT while the carrier is still audible');
    r.displayEvents = [];
    await r.key('4', 900);
    check(meterOn('B', '145.350'), 'long 4 also opens the meter on the currently heard channel');
    await checkReceive('145.350', true, 'long 4 keeps the B call audible');
    await r.control('PTT b 100');
    await r.wait(300);
    check(r.pttTx.join() === '14475000', 'PTT-B from the meter uses the measured repeater input');
    await checkReceive('145.350', true, 'after PTT-B the receiver listens on that repeater output');
    await r.key('EXIT');
    await r.setting('A/B', 1);
    check((await r.row('FREQUENCY')).value === '433.5 MHZ', 'the original assigned B frequency is still saved');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--signal-meter-app')) {
  const flash = Buffer.alloc(0x200000, 0xff);
  flash.set(encodeChannel(newChannel({ name: 'SCAN RX', rx: 14535000, tx: 14475000, squelch: 2, hasExt: true })));
  const oldMeter = await buildExtra('meter', process.env.SQ3A_SITE);
  const file = extImage([oldMeter], 'build/tmp/watch_meter_app_' + process.pid + '.bin', flash);
  const r = new Emu(file, true, true, true);
  try {
    await r.cmd('ping');
    await r.setting('BAT SAVE', 0);
    await r.setting('S-METER RATE', 0); // exercise changing the rate from live
    await r.setting('A/B', 1);
    await r.setting('FREQUENCY', '433.500');
    await r.setting('A/B', 0);
    await r.setting('FREQUENCY', '145.200');
    await r.setting('MW RESUME', 1);
    const shortcut = await r.row('V/M HOLD');
    const choices = await readOptions(r, shortcut);
    const which = choices.indexOf('SIGNAL LEVEL');
    check(which >= 0 && !choices.includes('SIGNAL METER'), 'V/M offers one meter shortcut with the older add-on installed');
    check((await radioInfo(r)).ext.some(app => app.id === 4), 'the installed add-on is still detectable for removal');
    await putSetting(r, shortcut.id, which);
    await r.mode(0);
    await r.control('RX 0');
    await r.key('VM', 900);
    const weak = await r.shot('signal_meter_quiet');
    const pixel = (frame, x, y) => frame.slice(((y - 13) * 128 + x) * 4, ((y - 13) * 128 + x + 1) * 4);
    check(pixel(weak, 4, 108) !== pixel(weak, 123, 108), 'quiet RF readings draw a visible trace at the left of the graph');
    await r.key('UP');
    await r.key('DOWN');
    const restored = await r.shot('signal_meter_quiet_after_zoom');
    check(pixel(restored, 4, 108) === pixel(weak, 4, 108), 'leaving zoom restores weak samples in the history graph');
    await r.key('EXIT');
    for (const [mode, raw, freq, title] of [
      [3, 14535000, '145.350', '145.350'],
      [2, 43350000, '433.500', '433.500'],
      [0, 14520000, '145.200', '145.200'],
    ]) {
      await r.mode(mode);
      await r.control('RX ' + raw + ' 180');
      await r.wait(1150);
      check((await r.state()).includes('freq ' + freq + ' RX') && r.speaker, 'receiving ' + freq + ' before opening the app');
      r.displayEvents = [];
      r.speakerChanges = [];
      await r.key('VM', 900);
      const state = await r.state();
      check(state.includes('app SIGNAL_METER') && state.includes('freq ' + freq + ' RX') && r.speaker,
        'the bundled meter keeps the audible ' + freq + ' (' + state + ')');
      check(r.displayEvents.some(line => line.includes(title)), 'the meter title shows the measured source ' + title);
      if (mode === 3) {
        const baseline = await r.shot('signal_meter_first');
        for (const rawLevel of [156, 162, 175, 164, 170, 193, 205, 176, 192]) {
          await r.control('RX ' + raw + ' ' + rawLevel);
          await r.wait(510);
        }
        const graph = frame => frame.slice((77 - 13) * 128 * 4, (109 - 13) * 128 * 4);
        const running = await r.shot('signal_meter_en');
        check(graph(running) !== graph(baseline) && /[^0]/.test(graph(running)),
          'the signal graph draws a new history for changing RSSI');
      }
      await r.control('RX ' + raw + ' 216');
      await r.wait(500);
      await r.key('#');
      const screen = (await r.cmd('screen')).join(' ').replace(/\s/g, '');
      check(/-52[.,]0/.test(screen) && /(?:DBM|\x89B\x8a)/i.test(screen) && screen.includes('S9+40'), 'the meter updates dBm and S-units during continuing reception: ' + screen);
      check(screen.includes('AVERAGING'), '# opens the averaging picker without leaving the measured VFO');
      if (mode === 3) {
        for (let i = 0; i < 3; i++) await r.key('UP');
        await r.key('MENU');
        check((await r.row('S-METER RATE')).value === '300 MS', 'the meter saves the shared averaging setting');
        await r.key('#');
        await r.key('UP');
      }
      await r.key('EXIT');
      check((await r.row('S-METER RATE')).value === '300 MS', 'EXIT leaves an unconfirmed averaging change unsaved');
      check(!r.speakerChanges.includes(false), 'opening and refreshing the app does not mute the call');
      if (mode === 2 || mode === 3) {
        check((await r.row('A/B')).value === 'A', 'the meter leaves A selected');
        r.pttTx.length = 0;
        await r.control('PTT b 100');
        await r.wait(700);
        const tx = mode === 3 ? 14475000 : 43350000;
        check(r.pttTx.join() === String(tx), 'PTT-B goes to the measured side with its TX frequency');
        check((await r.state()).includes('freq ' + freq + ' RX') && r.speaker, 'reception resumes on the measured VFO after PTT-B');
      }
      await r.key('EXIT');
      await r.key('4', 900);
      check((await r.state()).includes('app SIGNAL_METER'), 'holding 4 opens the built-in meter with the old add-on installed');
      await r.key('EXIT');
      await r.control('RX 0');
    }
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchFast() {
  const image = Buffer.alloc(0x200000, 0xFF);
  const target = 14555000;
  for (let i = 0; i < 6; i++)
    image.set(encodeChannel(newChannel({
      name: 'FAST ' + (i + 1), rx: 14530000 + 5000 * i, squelch: 3, hasExt: true,
    })), i * 32);
  const file = 'build/tmp/watch_mw_fast.bin';
  writeFileSync(file, image);

  async function findB(fast) {
    const r = new Emu(file, true);
    try {
      await r.setting('FREQUENCY', '145.200');
      await r.setting('MW A PRIORITY', 2);
      check((await r.row('MW FAST')).value === 'OFF', 'older settings use standard Multiwatch by default');
      if (fast) check(await r.setting('MW FAST', 1) === 'ON', 'fast Multiwatch can be enabled in the programmer');
      await r.control(`RX ${target}`);
      const start = await r.up();
      await r.mode(3);
      let found, elapsed;
      do {
        const row = await r.state();
        elapsed = Number(/up_ms (\d+)/.exec(row)[1]) - start;
        found = row.includes('freq 145.550 RX');
      } while (!found && elapsed < 3000);
      check(found, 'the scan opens audio on B after the quiet channels');
      if (fast) {
        check((await r.samples(800)).every(row => row.includes('freq 145.550 RX')), 'fast Multiwatch stays on the received signal');
        await r.control('RX 14520000');
        await r.wait(1500);
        check((await r.state()).includes('freq 145.200 RX'), 'A still takes priority when the B carrier goes away');
        await r.save(file);
      }
      return elapsed;
    } finally { r.end(); }
  }
  const standard = await findB(false);
  const fast = await findB(true);
  check(fast < standard * 0.7, `fast Multiwatch reaches B sooner (${fast} ms vs ${standard} ms, emulated)`);

  const reboot = new Emu(file, true);
  try {
    check((await reboot.row('MW FAST')).value === 'ON', 'the fast setting survives restart');
    await reboot.setting('LANGUAGE', 1);
    await reboot.key('MENU');
    await reboot.key('3');    // Scanning
    for (let i = 0; i < 4; i++) await reboot.key('UP'); // wrap to MW FAST
    await reboot.key('MENU');
    const help = (await reboot.cmd('screen')).join('\n');
    check(help.includes('SZYBKIE MW') && help.includes('CICHE KANALY'), 'Polish menu shows the fast scan setting and help');
    await reboot.shot('mw_fast_pl');
  } finally { reboot.end(); }
}
if (process.argv.includes('--mw-fast')) {
  await checkMultiwatchFast();
  process.exit(bad ? 1 : 0);
}

async function checkMultiwatchExcludeA() {
  const sharedRx = 14535000;
  const flash = Buffer.alloc(0x200000, 0xff);
  flash.set(encodeChannel(newChannel({ name: 'SAME RX', rx: sharedRx, tx: 14475000 })));
  flash.set(encodeChannel(newChannel({ name: 'ALIAS', rx: sharedRx, tx: 14535000 })), 32);
  const file = 'build/tmp/watch_mw_exclude_a.bin';
  writeFileSync(file, flash);
  const r = new Emu(file, true);
  const screen = async () => (await r.cmd('screen')).join('\n');

  try {
    await r.cmd('ping');
    await r.setting('LANGUAGE', 0);
    await r.setting('BAT SAVE', 0);
    await r.setting('FREQUENCY', '145.350');
    await r.setting('MW RESUME', 0);
    await r.mode(3);
    await r.wait(4100); // Keep the startup notice out of the bottom-line assertions.
    check((await screen()).includes('MW: NO CHANNELS'), 'both aliases on A are excluded from the B scan');

    await r.control('RX ' + sharedRx);
    await r.wait(750);
    const vfoReception = await screen();
    check(vfoReception.includes('MW: RX ON VFO-A') && !vfoReception.includes('LAST RX'),
      "with A in VFO mode, a signal on A does not become B's LAST RX");
    await r.control('RX 0');
    await r.key('UP');
    const restored = freqs(await r.samples(1500));
    check(restored.includes('145.350') && new Set(restored).size > 1,
      'retuning A rebuilds an empty B scan and restores the former frequency');

    await r.control('RX ' + sharedRx);
    await r.wait(1800);
    check((await screen()).includes('LAST RX'), 'B can receive and remember the restored frequency');
    await r.control('RX 0');
    await r.key('VM');
    await r.wait(4100); // Let the V/M notice clear before reading the scan status.
    const onMemory = await screen();
    check(onMemory.includes('MW: NO CHANNELS') && !onMemory.includes('LAST RX'),
      'selecting the frequency on A in memory mode invalidates its previous B reception');
    await r.control('RX ' + sharedRx);
    await r.wait(750);
    const memoryReception = await screen();
    check(memoryReception.includes('MW: RX ON VFO-A') && !memoryReception.includes('LAST RX'),
      'a signal on the shared memory is received on A only');
    await r.control('RX 0');
    await openScanList(r);
    const available = await screen();
    check(!available.includes('SAME RX') && !available.includes('ALIAS'), 'the active scan list hides both aliases');
    await r.setting('FREQUENCY', '145.200');
    const refreshed = await screen();
    check(refreshed.includes('SAME RX') && refreshed.includes('ALIAS'), 'retuning A remotely refreshes the open scan list');
    await r.setting('FREQUENCY', '145.350');
    await r.key('*');
    const editor = await screen();
    check(editor.includes('SAME RX') && editor.includes('ALIAS'), 'the saved selection can still include either alias');
  } finally { r.end(); }
}
if (process.argv.includes('--mw-exclude-a')) {
  await checkMultiwatchExcludeA();
  process.exit(bad ? 1 : 0);
}

async function checkTxDisplay() {
  const image = Buffer.alloc(0x200000, 0xFF);
  image.set(encodeChannel(newChannel({ name: 'SR3PO', rx: 43920000, tx: 43160000 })));
  image.set(encodeChannel(newChannel({ name: 'SR3XX', rx: 43902500, tx: 43142500, scan: false })), 32);
  const path = `build/tmp/watch_tx_display_${process.pid}.bin`;
  writeFileSync(path, image);
  const r = new Emu(path, true, true);
  const screen = async () => (await r.cmd('screen')).join('\n').replace(/[ \t]/g, '');
  const transmit = async (side, ticks = 100) => {
    // The cable cannot read the screen during TX. Listen for LCD writes until the timed PTT release.
    r.displayEvents = [];
    await r.control(`PTT ${side} ${ticks}`);
    await r.wait(650);
    return r.displayEvents.join('\n');
  };
  try {
    await r.cmd('ping');
    await r.control('BATT 696');
    await r.mode(1);
    await r.setting('TX TIMEOUT', 1);
    await r.setting('FREQUENCY', '439.200');
    await r.setting('OFFSET', '7.6');
    await r.setting('SHIFT', 2);
    await r.wait(1100); // Keep both PTT switches released through the startup interlock.
    check(/439\.200(?!\d)/.test(await screen()), 'A VFO shows the repeater output in receive with 00 hidden');
    let lines = await transmit('a');
    check(/^#text \d+ \d+ 431\.600$/m.test(lines), 'A VFO shows the repeater input during PTT-A with 00 hidden');
    check(lines.includes('TOT 0:15 VFO-A'), 'PTT-A counts down from the start of transmission');
    check(/^#text (?:14|15) 104 MIC/m.test(lines), 'PTT-A puts the mic meter in the A panel');
    check(/439\.200(?!\d)/.test(await screen()), 'A VFO restores the repeater output after PTT-A');

    await r.setting('SHOW A AS', 0);
    await r.key('VM');
    for (const digit of '001') await r.key(digit);
    lines = await screen();
    check(lines.includes('SR3PO') && lines.includes('001439.200'), 'the named A memory shows its receive frequency');
    lines = await transmit('a');
    check(lines.includes('SR3PO') && lines.includes('TX 431.60000'), 'the named A memory preserves the name and shows its TX frequency');
    check((await screen()).includes('001439.200'), 'the named A memory restores its receive label');

    await r.setting('A/B', 1);
    await r.setting('SHOW B AS', 2);
    await r.key('VM');
    for (const digit of '002') await r.key(digit);
    await r.mode(3);
    lines = await transmit('b');
    check(/#text (?:6\d|7\d) 14 TX 431\.42500/.test(lines) && !lines.includes('TX 431.60000'),
      'replying on B in Multiwatch draws the B input on the B panel');
    check(lines.includes('TOT 0:15 VFO-B'), 'Multiwatch PTT-B shows the countdown for B');
    check(/^#text 66 104 MIC/m.test(lines) && !/^#text (?:14|15) 104 MIC/m.test(lines),
      'replying on B puts the mic meter only in the B panel');
    check(!(await screen()).includes('TX431.42500'), 'Multiwatch B discards its temporary TX label on return');
    check(r.pttTx.join() === '43160000,43160000,43142500', `the displayed frequencies match the programmed RF transmit frequencies (${r.pttTx.join(', ')})`);
    await r.setting('LANGUAGE', 1);
    check(/^#text 66 104 MIKR/m.test(await transmit('b')), 'the radio uses the Polish mic label when Polish is selected');
    await r.setting('MIC METER', 0);
    check(!/^#text 66 104 MIKR/m.test(await transmit('b')), 'turning off MIC METER hides the meter during PTT-B');
    for (const side of ['a', 'b']) {
      lines = await transmit(side, 300);
      check(/^#text 2 28 00:00$/m.test(lines) && /^#text 2 28 00:01$/m.test(lines),
        `Multiwatch counts transmission on ${side.toUpperCase()} from 00:00`);
      const lastTimer = lines.split('\n').findLast(line => line.startsWith('#text 2 28 '));
      check(lastTimer?.trimEnd() === '#text 2 28',
        `the transmit timer clears after PTT-${side.toUpperCase()}`);
    }
    await r.setting('TX TIMEOUT', 0);
    check(!(await transmit('a')).includes('TOT '), 'turning TOT off hides the countdown');
  } finally { r.end(); }
}
if (process.argv.includes('--tx-display')) {
  await checkTxDisplay();
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--zone-freq')) {
  const a = 19; // Channel 020, as in the two-panel view.
  const image = Buffer.alloc(0x200000, 0xFF);
  image.set(encodeChannel(newChannel({ name: 'SR3PO', rx: 43920000, tx: 43160000 })), a * 32);
  image.set(encodeChannel(newChannel({ name: 'SCAN B', rx: 14542500, tx: 14542500 })));
  image.set(encodeZones([{ name: 'MULTIWATCH-A', members: [a] }]), 0xC000);
  image.set([1, 0, 'Z'.charCodeAt(0)], 0xA900 + 14); // Saved zone for A only.
  const path = `build/tmp/watch_zone_freq_${process.pid}.bin`;
  writeFileSync(path, image);
  const r = new Emu(path, true, true);
  const screen = async () => (await r.cmd('screen')).join('\n').replace(/[ \t]/g, '');

  try {
    await r.setting('BAT SAVE', 0);
    await r.setting('SHOW A AS', 0);
    await r.setting('MEMORY', 1);
    for (const digit of '020') await r.key(digit);
    await r.mode(3);
    check(freqs(await r.samples(1000)).includes('145.425'), 'Multiwatch actively probes the B list');
    for (const [layout, name] of [[0, 'Classic'], [1, 'Large Names']]) {
      await r.setting('DUAL VFO LAYOUT', layout);
      const frames = [];
      for (let i = 0; i < 9; i++) {
        frames.push(await screen());
        await r.wait(450);
      }
      check(frames.some(text => text.includes('SR3PO') && text.includes('439.200')) &&
            frames.some(text => text.includes('SR3PO') && text.includes('MULTIWATCH-A') && !text.includes('ZMULTIWATCH-A')),
        `${name} alternates the receive frequency and the full zone name without a prefix`);
    }
    await r.setting('DUAL VFO LAYOUT', 0);
    await r.control('RX 43920000 174');
    await r.wait(500);
    check((await screen()).includes('020439.200'), 'a carrier on A keeps its receive frequency visible');
    await r.control('RX 0');
    await r.wait(250);
    r.displayEvents = [];
    await r.control('PTT a 100');
    await r.wait(650);
    check(r.displayEvents.some(line => /^#text (?:14|15) 14 TX 431\.60000/.test(line)) && r.pttTx.join() === '43160000',
      'the A header matches the repeater input used during transmission');
    const restored = await screen();
    check(!restored.includes('431.600') && (restored.includes('020439.200') || restored.includes('MULTIWATCH-A')),
      'the named A memory restores a receive or zone label after PTT');
  } finally { r.end(); }
  process.exit(bad ? 1 : 0);
}

if (process.argv.includes('--zone-buttons')) {
  const fixtures = [
    { name: 'FIRST A', rx: 14520000 }, { name: 'UNZONED', rx: 14530000 },
    { name: 'FIRST B', rx: 14540000 }, { name: 'SECOND B', rx: 14550000 },
  ];
  for (const zoned of [true, false]) {
    const image = Buffer.alloc(0x200000, 0xFF);
    fixtures.forEach((ch, i) => image.set(encodeChannel(newChannel(ch)), i * 32));
    if (zoned) {
      image.set(encodeZones([{ name: 'ALFA', members: [0] }, { name: 'EMPTY', members: [] },
        { name: 'MULTIWATCH', members: [2, 3] }]), 0xC000);
      // Older codeplugs can have a zero-filled area with no star assignment marker.
      image.fill(0, 0xAAA0, 0xAAA3);
    }
    const path = `build/tmp/watch_zone_buttons_${zoned}_${process.pid}.bin`;
    writeFileSync(path, image);
    const r = new Emu(path, true, true);
    const at = async f => (await r.state()).includes(`freq ${f} RX`);
    const modeNote = expected => check(
      r.displayEvents.findLast(line => line.startsWith('#text 118 0 '))?.slice(12).trimEnd() === expected,
      `V/M shows ${expected} on the bottom line`);
    r.displayEvents = [];
    try {
      await r.setting('LANGUAGE', 0);
      await r.mode(1);
      await r.setting('BAT SAVE', 0);
      await r.setting('FREQUENCY', '146.350');
      await r.wait(4400);
      await r.key('VM');
      check(await at('145.200'), 'V/M opens all saved channels from VFO');
      modeNote('MEMORY MODE');
      await r.key('UP');
      check(await at('145.300'), 'all channels include memories outside zones');
      await r.key('VM');
      if (!zoned) {
        check(await at('146.350'), 'with no zones V/M returns straight to the saved VFO frequency');
        modeNote('FREQUENCY MODE');
        continue;
      }
      check(await at('145.200'), 'the third V/M position opens the first populated zone');
      modeNote('ZONE MODE');
      check((await r.row('* PRESS')).value === 'NEXT ZONE', 'star defaults to the next zone');
      await r.key('UP');
      check(await at('145.200'), 'UP stays inside the selected zone');
      const actions = await readOptions(r, await r.row('A/B HOLD'));
      check(await r.setting('A/B HOLD', actions.indexOf('NEXT ZONE')) === 'NEXT ZONE',
        'Next Zone can be assigned in Button Map');
      const other = await readOptions(r, await r.row('V/M HOLD'));
      await r.setting('V/M HOLD', other.indexOf('REVERSE'));
      await r.key('AB', 700);
      check(await at('145.400'), 'the assigned long press skips an empty zone and selects the next populated one');
      check(r.displayEvents.findLast(line => line.startsWith('#text 118 0 '))?.slice(12).trimEnd() === 'MULTIWATCH',
        'the zone confirmation shows the bare name MULTIWATCH at the bottom');
      await r.key('UP');
      check(await at('145.500'), 'UP can select the other channel in the current zone');
      await r.control('RX 14540000 180');
      await r.key('#', 900);
      await r.wait(750);
      const inside = await r.state();
      check(inside.includes('freq 145.400 RX') && inside.includes(' carrier '),
        `ordinary scan finds a carrier in the selected zone: ${inside}`);
      await r.control('RX 14530000 180');
      const scan = freqs(await r.samples(3200));
      check(scan.length && scan.every(f => f === '145.400' || f === '145.500'),
        `ordinary scan excludes a carrier outside the zone: ${scan.join(', ')}`);
      await r.key('*');
      await r.wait(850);
      const all = await r.state();
      check(all.includes('freq 145.300 RX') && all.includes(' carrier '),
        `star switches to all channels and continues scanning: ${all}`);
      await r.control('RX 14520000 180');
      await r.key('AB', 700);
      await r.wait(850);
      const changed = await r.state();
      check(changed.includes('freq 145.200 RX') && changed.includes(' carrier '),
        `the custom shortcut switches zones while the scan is active: ${changed}`);
      await r.control('RX 0');
      await r.key('EXIT');
      await r.key('VM');
      check(await at('146.350'), 'V/M returns from zone mode to the saved VFO frequency');
      modeNote('FREQUENCY MODE');

      await r.setting('LANGUAGE', 1);
      await r.key('VM');
      modeNote('TRYB PAMI\x82CI');
      await r.key('VM');
      modeNote('TRYB STREF');
      await r.key('VM');
      modeNote('TRYB CZ\x82STOTLIWO\x86CI');
      await r.key('VM');
      await r.key('VM');
      const starOptions = await readOptions(r, await r.row('* PRESS'));
      check(await r.setting('* PRESS', starOptions.indexOf('W/N')) === 'W/N', 'the short star press is editable');
      const initialBandwidth = (await r.row('BANDWIDTH')).value;
      await r.key('*');
      const bandwidth = (await r.row('BANDWIDTH')).value;
      check(bandwidth !== initialBandwidth && await at('145.200'), 'a short star press changes bandwidth on the current channel');
      await r.key('*', 1300);
      await r.key('*');
      check((await r.row('BANDWIDTH')).value === bandwidth, 'holding star still locks the reassigned short press');
      await r.key('*', 1300);

      const saved = `build/tmp/watch_zone_keys_saved_${process.pid}.bin`;
      await r.save(saved);
      const reboot = new Emu(saved, true);
      try {
        check((await reboot.row('* PRESS')).value === 'W/N' && (await reboot.row('A/B HOLD')).value === 'NEXT ZONE' &&
              (await reboot.row('V/M HOLD')).value === 'REVERSE', 'the star assignment and existing shortcuts survive a reboot');
        await reboot.setting('* PRESS', starOptions.indexOf('NEXT ZONE'));
        await reboot.key('*');
        check((await reboot.state()).includes('freq 145.400 RX'), 'the star key can be restored to switching zones');
      } finally { reboot.end(); }
    } finally { r.end(); }
  }
  process.exit(bad ? 1 : 0);
}

async function checkAbout() {
  for (const [language, radioTitle, softwareTitle, stampLabel, baseLabel] of [
    [0, 'ABOUT', 'SOFTWARE', 'BUILT UTC', 'UPSTREAM BASE'],
    [1, 'O RADIU', 'OPROGRAMOWANIE', 'KOMPILACJA UTC', 'BAZA PROJEKTU'],
  ]) {
    const r = new Emu(null, true);
    const screen = async () => (await r.cmd('screen')).join('\n');
    const locale = language ? 'pl' : 'en';
    const expect = (ok, message) => check(ok, message + ' (' + locale + ')');
    try {
      await r.cmd('ping');
      const info = await radioInfo(r);
      await r.setting('LANGUAGE', language);
      if (language) await r.setting('DAYLIGHT DISPLAY', 1);
      await r.key('MENU');
      await r.key('UP');
      await r.key('MENU');
      await r.key('UP', 700);   // even a held UP at the first page stays in ABOUT
      const lines = await r.cmd('screen');
      const text = lines.join('\n');
      expect(text.includes(radioTitle) && text.includes('1/4') && /\bNRFB?\b/.test(text),
        'ABOUT starts at the radio page');
      expect(info.version?.startsWith('SQ3A-') && text.includes(radioVersionLabel(info.version).toUpperCase()) &&
        text.includes(stampLabel) && text.includes(info.stamp), 'ABOUT shows the short version and the exact UTC stamp');
      expect(lines.map(s => s.split('|')[1]?.trim()).join('').includes(info.build.toUpperCase()),
        'ABOUT shows the entire build key');
      await r.shot('about_' + locale);

      await r.key('DOWN');
      const software = await screen();
      expect(software.includes(softwareTitle) && software.includes('2/4') && software.includes('SQ3A EDITION'),
        'DOWN shows the software page');
      expect(software.includes('ARTUR KOSONOWSKI') && software.includes('SQ3A.PL') &&
        software.includes('ARTUR@KOSONOWSKI.PL'), 'software shows the full SQ3A contact');
      expect(software.includes(baseLabel) && software.includes('OPEN-UV5R-MINI') &&
        software.includes('MEGATHELEGEND') && software.includes('V1.0.25'), 'software credits the upstream base release');
      await r.shot('about_software_' + locale);

      await r.key('LAMP', 700);
      expect((await r.state()).includes('screen HELP'), 'the second page opens contextual help');
      await r.key('EXIT');
      expect((await screen()).includes('2/4'), 'closing help restores SOFTWARE');
      await r.key('1');
      expect((await r.state()).includes('app SYSTEM_INFO'), '1 still opens SYSTEM INFO from SOFTWARE');
      expect((await screen()).includes(radioVersionLabel(info.version).toUpperCase()), 'SYSTEM INFO uses the same release label as ABOUT');
      await r.key('EXIT');
      expect((await screen()).includes('2/4'), 'SYSTEM INFO returns to the previous page');
      await r.key('DOWN');
      let links = await screen();
      expect(links.includes('3/4') && links.includes(language ? 'POSTAW KAW' : 'BUY A COFFEE') &&
        links.includes(language ? 'WESPRZYJ PROJEKT' : 'SUPPORT THE PROJECT'),
        'the third page shows the coffee code and its purpose');
      const coffee = await r.shot('about_qr_coffee_' + locale);
      await r.key('DOWN');
      await r.key('DOWN', 700);   // holding DOWN at the end stays on the website code
      links = await screen();
      expect(links.includes('4/4') && links.includes(language ? 'STRONA WWW' : 'WEBSITE') &&
        links.includes(language ? 'FIRMWARE I NARZ' : 'FIRMWARE AND TOOLS'),
        'DOWN shows the website code and its purpose');
      const website = await r.shot('about_qr_website_' + locale);
      expect(website !== coffee, 'the two codes draw different pixel patterns');
      await r.key('LAMP', 700);
      expect((await r.state()).includes('screen HELP'), 'the QR page opens contextual help');
      await r.key('EXIT');
      expect((await screen()).includes(language ? 'STRONA WWW' : 'WEBSITE'), 'help keeps the selected code');
      await r.key('UP');
      expect((await r.state()).includes('screen ABOUT') && (await r.shot('about_qr_return_' + locale)) === coffee,
        'UP restores the coffee QR page');
      await r.key('UP');
      expect((await screen()).includes('2/4'), 'UP returns from QR to software');
      await r.key('UP');
      expect((await screen()).includes('1/4'), 'UP returns to the radio page');
      await r.key('EXIT');
      expect((await r.state()).includes('screen MENU'), 'EXIT returns to the menu');
      await r.key('MENU');
      expect((await screen()).includes('1/4'), 'reopening ABOUT starts at the radio page');
    } finally { r.end(); }
  }
}
if (process.argv.includes('--about')) {
  await checkAbout();
  process.exit(bad ? 1 : 0);
}

const r = new Emu();
await r.cmd('ping');
await r.key('#');
await r.key('MENU');
check((await r.state()).includes('screen SCAN LIST'), 'the scan list is also reachable in ordinary VFO mode');
await r.key('MENU');
const sweep = await r.samples(600);
check(new Set(sweep.map(x => /freq (\S+)/.exec(x)[1])).size > 1, 'MENU on the list starts ordinary VFO scanning');
await r.key('EXIT');
await r.key('MENU');
await r.key('3');                        // Scanning
for (let i = 0; i < 4; i++) await r.key('DOWN');    // Scan List
await r.key('MENU');
check((await r.state()).includes('screen SCAN LIST'), 'SCAN menu has a direct Scan List entry');
await r.key('EXIT');
check(await r.mode(1) === 'SINGLE WATCH', 'SINGLE WATCH');
const both = await r.shot('both');
check(await r.mode(0) === 'SINGLE VFO', 'SINGLE VFO');
const oneA = await r.shot('one_a');
check(oneA !== both, 'one side is drawn differently');
await r.key('AB');
const oneB = await r.shot('one_b');
check(oneB !== oneA, 'A/B shows the other side');
await r.key('AB');
check(await r.shot('one_a2') === oneA, 'A/B back: the first side again');
check(await r.mode(2) === 'DUAL WATCH', 'DUAL WATCH');
check(await r.shot('dual') === both, 'dual watch shows both sides');
check(await r.mode(0) === 'SINGLE VFO', 'SINGLE VFO again');
await r.setting('BATTERY', 1);
await r.setting('BAT SAVE', 0);
await r.control('BATT 752');
await r.wait(9000);
check(/\b9\d%/.test((await r.cmd('screen')).join('\n')), 'the uncalibrated battery reads below 100%');
await r.key('MENU');
await r.key('8'); // SYSTEM
for (let i = 0; i < 5; i++) await r.key('DOWN'); // BATTERY CAL starts the power controls
const batteryMenu = (await r.cmd('screen')).join('\n');
const batteryNumber = batteryMenu.match(/\b(\d{2,3})\/\d{2,3}\b/)?.[1];
check(batteryNumber && batteryMenu.includes('BATTERY CAL'), 'the relocated battery calibration shows its item number');
if (batteryNumber) {
  await r.key('UP');
  for (const digit of batteryNumber) await r.key(digit);
}
await r.key('MENU');
await r.key('MENU');
await r.key('EXIT');
await r.key('EXIT');
check((await r.cmd('screen')).join('\n').includes('100%'), 'BATTERY CAL saves the current charge as a display reference');
await r.save(FILE);
r.end();

const t = new Emu(FILE);
await t.cmd('ping');
check((await t.row()).value === 'SINGLE VFO', 'kept over power-off');
check(await t.shot('restart') === oneA, 'and the screen shows one side');
await t.control('BATT 752');
await t.wait(9000);
check((await t.cmd('screen')).join('\n').includes('100%'), 'battery display calibration survives power-off');
if (systemMenuOnly) {
  if (!batteryNumber) {
    t.end();
    process.exit(1);
  }
  async function batteryMenu(radio) {
    await radio.key('MENU');
    await radio.key('8');              // select SYSTEM before entering the item number
    for (const digit of batteryNumber) await radio.key(digit);
    await radio.key('MENU');
  }
  async function enterManual(radio) {
    await batteryMenu(radio);
    await radio.key('UP');
    await radio.key('MENU');
  }
  async function shownPercent(radio) {
    return /\b(\d{1,3})%/.exec((await radio.cmd('screen')).join('\n'))?.[1];
  }

  await t.control('BATT 712');
  await t.wait(12000);
  const before = await shownPercent(t);
  check(Number(before) > 0 && Number(before) < 100 && before !== '65', `the manual test starts at a partial charge (${before}%)`);
  await enterManual(t);
  for (const digit of '105') await t.key(digit);
  await t.key('MENU');
  const error = (await t.cmd('screen')).join('\n').replaceAll(' ', '');
  check(error.includes('MAX100%'), 'typed values above 100 are rejected');
  for (let i = 0; i < 3; i++) await t.key('*');
  for (const digit of '65') await t.key(digit);
  await t.key('MENU');
  await t.key('EXIT');
  await t.key('EXIT');
  check(await shownPercent(t) === '65', 'typing a percentage calibrates the display at the current charge');

  await t.save(FILE);
  t.end();
  const saved = readFileSync(FILE);
  check(saved[0xA920 + 7] >= 80 && saved[0xA920 + 7] < 100 && saved[0xA920 + 24] > 0 && saved[0xA920 + 25] === 65,
    'the manual point and the previous 100% point are both saved');

  const manual = new Emu(FILE);
  try {
    await manual.cmd('ping');
    await manual.control('BATT 712');
    await manual.wait(12000);
    check(await shownPercent(manual) === '65', 'the manual percentage survives power-off');
    await enterManual(manual);
    for (const digit of '55') await manual.key(digit);
    await manual.key('EXIT');
    await manual.key('EXIT');
    await manual.key('EXIT');
    check(await shownPercent(manual) === '65', 'EXIT discards a draft percentage');
    await batteryMenu(manual);
    await manual.key('DOWN');
    await manual.key('MENU');
    await manual.key('EXIT');
    await manual.key('EXIT');
    check(await shownPercent(manual) !== '65', 'reset restores the factory reading');
    await manual.save(FILE);
    const reset = readFileSync(FILE);
    check(reset[0xA920 + 7] === 100 && reset[0xA920 + 24] === 0, 'reset removes both user references');
  } finally { manual.end(); }
  process.exit(bad ? 1 : 0);
}
check(await t.mode(3) === 'MULTIWATCH VFO-B', 'Remote Tools lists and sets Multiwatch VFO-B');
const empty = await t.samples(850);
check(new Set(empty.map(x => /freq (\S+)/.exec(x)[1])).size === 1, 'with an empty scan list the receiver stays on A');
await t.shot('active_empty');
t.end();

const fixture = Buffer.alloc(0x200000, 0xFF);
const insert = (slot, fields) => fixture.set(encodeChannel(newChannel(fields)), slot * 32);
insert(0, { name: 'SCAN FIRST', rx: 14535000, tx: 14475000 });
insert(1, { name: 'NO SCAN ADD', rx: 14545000, scan: false });
insert(2, { name: 'SCAN SECOND', rx: 14555000, tx: 0 });
insert(3, { name: 'OUTSIDE ZONE', rx: 14565000 });
insert(4, { name: 'DIGITAL APP', rx: 14575000, mode: 6, hasExt: true });
fixture.set(encodeZones([{ name: 'TEST B', members: [0, 1, 2, 4, 5] }]), 0xC000);
fixture.set([0, 1, 'Z'.charCodeAt(0)], 0xA900 + 14);  // MODE_REC: A uses all channels, B uses its saved zone
fixture.set(Buffer.from('SQL1\0\0\0'), 0xA920);     // a language record from before these radio preferences
const activeFile = 'build/tmp/watch_scan.bin';
writeFileSync(activeFile, fixture);
const a = new Emu(activeFile, true);
await a.cmd('ping');
check((await a.row('DTMF RX')).value === 'ON' && (await a.row('DW RESUME')).value === '5S',
  'an older language record keeps DTMF enabled and defaults to 5 s');
await a.control('BATT 696');
await a.setting('FREQUENCY', '145.2');
await a.setting('OFFSET', '0.6');
check(await a.setting('SHIFT', 2) === '-', 'A has a negative 600 kHz repeater shift');
await a.setting('A/B', 1);
await a.setting('FREQUENCY', '146.1');
await a.setting('A/B', 0);
await a.control('RX 14610000');
for (const [mode, label] of [[0, 'SINGLE VFO'], [1, 'SINGLE WATCH']]) {
  await a.mode(mode);
  check(freqs(await a.samples(900)).join(',') === '145.200', `${label}: a signal on unselected B does not retune A`);
}
await a.control('RX 1');  // the emulator's DTMF input uses the generic receive signal
await a.wait(350);
await a.control('DTMF 12');
await a.wait(450);
check((await a.cmd('screen')).join('\n').includes('DTMF 12'), 'DTMF is decoded with the option enabled');
check(await a.setting('DTMF RX', 0) === 'OFF', 'DTMF receive switched off');
await a.control('DTMF 34');
await a.wait(450);
check(!(await a.cmd('screen')).join('\n').includes('DTMF'), 'DTMF off clears the old display and ignores new tones during reception');

await a.control('RX 14520000');
await a.mode(2);
await a.key('AB');
const startTimer = (await a.cmd('screen')).find(line => line.startsWith('04|')) || '';
check(startTimer.includes('5S'), 'the initial 5-second countdown is drawn in the top bar');
await a.wait(850);  // the existing save confirmation temporarily takes the bottom line
check((await a.cmd('screen')).join('\n').includes('DW: MANUAL PAUSE'), 'manual A/B shows the Dual Watch pause');
check(freqs(await a.samples(3250)).join(',') === '146.100', 'listens only on B before the 5 s manual delay expires');
check(freqs(await a.samples(1500)).slice(-1)[0] === '145.200', 'returns to the still-active conversation on A after the pause');
check((await a.row('A/B')).value === 'B', 'listening on A leaves B selected');
check(await a.setting('DW RESUME', 7) === '7S', 'Dual Watch delay is configurable');
await a.control('RX 0');
await a.setting('A/B', 1);
check(await a.mode(3) === 'MULTIWATCH VFO-B', 'Multiwatch started while B was selected');
check((await a.row('MW RESUME')).value === '5S', 'Multiwatch resumes after 5 s by default');
await a.setting('MW RESUME', 3);
await a.key('#', 850);
check(freqs(await a.samples(700)).join(',') === '145.200', 'hold # pauses Active Scan on A without changing WATCH MODE');
check((await a.cmd('screen')).join('\n').includes('MULTIWATCH PAUSED'), 'the bottom line shows the paused state');
await a.key('#');
await a.key('MENU');
check((await a.state()).includes('screen SCAN LIST'), 'F then MENU opens the scan list');
let screen = (await a.cmd('screen')).join('\n');
check(screen.includes('SCAN FIRST') && screen.includes('SCAN SECOND') &&
  !/NO SCAN ADD|OUTSIDE ZONE|DIGITAL APP/.test(screen), 'list shows only the eligible channels in B zone');
await a.key('MENU');
check((await a.state()).includes('screen MAIN'), 'MENU closes the list and resumes Active Scan');
const quiet = freqs(await a.samples(1800));
check(quiet.join(',').includes('145.200,145.350,145.200,145.550,145.200') &&
  quiet.every(f => ['145.200', '145.350', '145.550'].includes(f)), 'A alternates with B1 and B2, respecting both SCAN ADD and B zone');
await a.control('PTT b 90');
await a.wait(900);
check(a.pttTx.length === 0, 'PTT-B never transmits on a transient scan hop before any B station is received');
await a.setting('BAT SAVE', 3);
await a.wait(11000);
check(freqs(await a.samples(1300)).includes('145.350'), 'Multiwatch keeps scanning with battery save enabled while awake');
await a.control('RX 14535000');
await a.wait(650);
await a.shot('active_receive');
const held = await a.samples(2400);
check(held.length > 0 && held.every(row => /freq 145\.350 RX .* carrier /.test(row)),
  'B reception keeps its audio and frequency through successive priority intervals');
await a.control('RX 14520000');
await a.wait(1450);
check(freqs(await a.samples(550)).join(',') === '145.200', 'an A signal takes over after B falls quiet');
const last = (await a.cmd('screen')).join('\n');
check(last.includes('FIRST') && last.includes('LAST RX'), 'the last B station stays shown while A is received');
await a.control('RX 14535000');
await a.wait(2450);
let beforePtt = await a.state();
const t0 = await a.up();
while (!beforePtt.includes('freq 145.350') && await a.up() - t0 < 1400)
  beforePtt = await a.state();
check(beforePtt.includes('freq 145.350'), 'PTT-A will interrupt an active B reception');
await a.control('PTT a 90');
await a.wait(600);
check(a.pttTx.join(',') === '14460000', `PTT-A keys once on the A repeater input (${a.pttTx.join(',') || 'no TX'})`);
await a.control('RX 0');
check((await a.cmd('screen')).join('\n').includes('MW: RESUME IN'), 'the resume countdown appears under the VFOs');
check(freqs(await a.samples(1150)).join(',') === '145.200', 'PTT release holds the scan on A before the new delay elapses');
await a.control('PTT b 90');
await a.wait(600);
check(a.pttTx.join(',') === '14460000,14475000', `PTT-B uses the last station’s programmed TX (${a.pttTx.join(',')})`);
await a.key('#', 850);
await a.control('PTT b 90');
await a.wait(600);
check(a.pttTx.join(',') === '14460000,14475000,14475000', 'PTT-B also works from the displayed last channel with Multiwatch paused');
await a.key('#', 850);
await a.wait(3100);
await a.control('RX 14535000');
await a.wait(1100);
await a.control('RX 0');
check(!freqs(await a.samples(2000)).includes('145.550'), 'a short gap on the B channel keeps the scan from advancing');
await a.wait(1600);
await a.control('RX 14555000');
await a.wait(2800);
await a.control('PTT b 90');
await a.wait(600);
check(a.pttTx.length === 3, 'PTT-B refuses an RX-only last station and does not fall back to the older target');
await a.control('RX 0');
await a.key('AB');
check((await a.row('FREQUENCY')).value === '146.1 MHZ', 'the saved B VFO survives all scan retunes');
await a.setting('FREQUENCY', '150.1');
await a.control('PTT b 90');
await a.wait(600);
check(a.pttTx.length === 3, 'manually selecting B still observes the regional transmit limit');
await a.setting('FREQUENCY', '145.9');
await a.control('PTT b 90');
await a.wait(600);
check(a.pttTx.at(-1) === 14590000 && a.pttTx.length === 4,
  `PTT-B works on the manually selected B VFO (${a.pttTx.join(',')})`);
const button = await a.row('= DOUBLE');
check((await putSetting(a, button.id, (await readOptions(a, button)).indexOf('SCAN LIST'))).value === 'SCAN LIST', 'scan list is assignable in BUTTON MAP');
check(await a.setting('LANGUAGE', 1) === 'POLSKI', 'radio language changed while settings protocol stays English');
await a.cmd('key EQ 70');
await a.wait(120);
await a.key('EQ');
check((await a.state()).includes('screen SCAN LIST'), 'the assigned double press opens the scan list');
await a.shot('list_pl');
screen = (await a.cmd('screen')).join('\n');
check(screen.includes('LISTA SKANU'), 'list title fits the LCD and is rendered in Polish');
await a.key('EXIT');
const activeRestart = 'build/tmp/watch_scan_restart.bin';
await a.save(activeRestart);
a.end();
const reboot = new Emu(activeRestart);
check((await reboot.row()).value === 'MULTIWATCH VFO-B' && (await reboot.row('A/B')).value === 'A', 'Multiwatch is retained and starts on A');
check((await reboot.row('MW RESUME')).value === '3S', 'Multiwatch resume delay survives restart');
check((await reboot.row('LANGUAGE')).value === 'POLSKI', 'Polish kept over power-off');
check((await reboot.row('DTMF RX')).value === 'OFF' && (await reboot.row('DW RESUME')).value === '7S',
  'DTMF off and the configured delay are kept over power-off');
await reboot.key('MENU');
await reboot.key('3');     // Scanning
for (let i = 0; i < 7; i++) await reboot.key('UP'); // wrap from Scan to DW Resume
check((await reboot.cmd('screen')).join('\n').includes('POWROT DUAL WATCH'), 'the Polish scan menu exposes the delay');
await reboot.key('MENU');
await reboot.key('UP');
await reboot.key('EXIT');
check((await reboot.row('DW RESUME')).value === '7S', 'EXIT discards a change to the A/B delay');
await reboot.key('MENU');
await reboot.key('UP');
await reboot.key('MENU');
check((await reboot.row('DW RESUME')).value === '8S', 'MENU confirms the new A/B delay');
reboot.end();

const startFixture = Buffer.from(fixture);
startFixture.set(encodeChannel(newChannel({ name: 'START B', rx: 14585000 })), 5 * 32);
const startFile = 'build/tmp/watch_start_b.bin';
writeFileSync(startFile, startFixture);
const seed = new Emu(startFile);
await seed.cmd('ping');
await seed.setting('FREQUENCY', '145.2');
await seed.setting('A/B', 1);
await seed.key('VM');
for (const digit of '006') await seed.key(digit);
check((await seed.row('FREQUENCY')).value === '145.85 MHZ', 'the operator assigned channel 006 to B');
await seed.mode(3);
const firstWindows = freqs(await seed.samples(1000)).filter(f => f !== '145.200');
check(firstWindows[0] === '145.850' && firstWindows.includes('145.350'),
  `Multiwatch checks the saved B channel before the other entries (${firstWindows.join(',')})`);
const startBName = /^58\|\s*S T A R T {3}B/m;   // the large channel name below the S-meter
screen = (await seed.cmd('screen')).join('\n');
check(startBName.test(screen) && !screen.includes('LAST RX'), 'B shows the saved channel until a reception is confirmed');
await seed.control('RX 14585000');
await seed.wait(1300);
check((await seed.cmd('screen')).join('\n').includes('LAST RX'), 'the scan confirms a real reception on the assigned channel');
await seed.control('RX 0');
await seed.key('AB');
await seed.key('MENU');
await seed.key('MENU');   // CHANNEL
for (let i = 0; i < 3; i++) await seed.key('UP');   // wrap from FREQUENCY to SCAN ADD
await seed.key('MENU');   // open the Menu v2 editor
await seed.key('UP');
await seed.key('MENU');
await seed.key('EXIT');
await seed.key('EXIT');
check((await seed.row('SCAN ADD')).value === 'OFF', 'the radio menu disables scanning on the selected channel');
await seed.key('AB');
check(!freqs(await seed.samples(1450)).includes('145.850'), 'the saved B channel is skipped when SCAN ADD is off');
screen = (await seed.cmd('screen')).join('\n');
check(startBName.test(screen) && !screen.includes('LAST RX'), 'the removed channel stays assigned without being the last reply target');
await seed.key('#');
await seed.key('MENU');
check(!(await seed.cmd('screen')).join('\n').includes('START B'), 'the removed channel is absent from the Multiwatch list');
seed.end();

// SR3XX as imported by the programmer. The large name is the assigned B memory, not the small scan preview.
const sr = JSON.parse(readFileSync('web/data/repeaters.json')).repeaters.find(r => r.name === 'SR3XX');
const srFlash = Buffer.from(fixture);
const srMemory = planRepeaterImport(blankCodeplug(), [sr], false).additions[0].ch;
srFlash.set(encodeChannel(srMemory), 5 * 32);
const srFile = 'build/tmp/watch_sr3xx.bin';
writeFileSync(srFile, srFlash);
const srRadio = new Emu(srFile, true);
await srRadio.cmd('ping');
await srRadio.setting('FREQUENCY', '145.2');
await srRadio.setting('A/B', 1);
await srRadio.key('VM');
for (const digit of '006') await srRadio.key(digit);
await srRadio.setting('MW RESUME', 1);
await srRadio.mode(3);
async function crossedTx(radio, name) {
  await radio.shot(name);
  // The upper row of ICON_NOTX_CROSS next to the B name, below the S-meter.
  const i = (87 * 128 + 113) * 4;
  const row = radio.last.slice(i, i + 13 * 4);
  return row.slice(0, 4) === row.slice(-4) && row.slice(0, 4) !== row.slice(4, 8);
}
async function pressB(radio) {
  await radio.control('PTT b 100');
  await radio.wait(650);
}
check(!(await crossedTx(srRadio, 'sr3xx_start')), 'assigned SR3XX has no crossed TX before reception');
const srStart = (await srRadio.cmd('screen')).join('\n');
check(srStart.includes('S R 3 X X') && !srStart.includes('LAST RX'), 'the selected B memory is not marked as a reception');
await pressB(srRadio);
check(srRadio.pttTx.join() === String(sr.tx) && (await srRadio.state()).includes(`freq ${(sr.rx / 100000).toFixed(3)} RX`),
  'PTT-B before the first reception uses the imported SR3XX input and listens on its output');
await srRadio.key('EXIT');
await pressB(srRadio);
check(srRadio.pttTx.join() === [sr.tx, sr.tx].join(), 'the same B target works with Multiwatch paused');
const srRestart = 'build/tmp/watch_sr3xx_restart.bin';
await srRadio.save(srRestart);
srRadio.end();

const srBoot = new Emu(srRestart, true);
await srBoot.cmd('ping');
await srBoot.wait(1200);
await pressB(srBoot);
check(srBoot.pttTx.join() === String(sr.tx), 'restart restores the assigned B target before any reception');
await srBoot.control('RX 14535000');
await srBoot.wait(2600);
await pressB(srBoot);
check(srBoot.pttTx.join() === [sr.tx, 14475000].join(), 'a different LAST RX takes priority over SR3XX');
await srBoot.control('RX 14555000');
await srBoot.wait(2600);
await srBoot.setting('LANGUAGE', 1);
await pressB(srBoot);
check(srBoot.pttTx.length === 2 && (await srBoot.cmd('screen')).join('\n').includes('TYLKO ODBIOR'),
  'RX-only LAST RX reports the reason in Polish and never falls back to SR3XX');
srBoot.end();

const srNoScan = readFileSync(srRestart);
srNoScan.set(encodeChannel({ ...srMemory, scan: false }), 5 * 32);
const noScanFile = 'build/tmp/watch_sr3xx_no_scan.bin';
writeFileSync(noScanFile, srNoScan);
const excludedB = new Emu(noScanFile, true);
await excludedB.cmd('ping');
await excludedB.wait(1200);  // PTT_ARM_MS requires both switches released for one second after boot
check(!(await crossedTx(excludedB, 'sr3xx_excluded')), 'SCAN ADD off keeps the assigned B memory available for PTT');
await pressB(excludedB);
check(excludedB.pttTx.join() === String(sr.tx), 'an excluded B memory uses its own transmit frequency');
excludedB.end();

const visible = new Emu(activeFile);
await visible.cmd('ping');
await visible.mode(1);
await visible.key('VM');
await visible.key('#', 850);
const shown = [];
const start = await visible.up();
while (await visible.up() - start < 3800) {
  const display = (await visible.cmd('screen')).join('\n');
  const number = /SCAN (\d{3})/.exec(display)?.[1];
  if (number && number !== shown.at(-1)) shown.push(number);
  await visible.idle(5);
}
check(shown.join(',').includes('001,003,004,005') && !shown.includes('002'),
  `visible memory scanning shows channels in order and skips unmarked slots: ${shown}`);
await visible.key('EXIT');
visible.end();

const groupFlash = Buffer.alloc(0x200000, 0xFF);
const groupFrequencies = [14530000, 14540000, 14550000, 14560000, 14570000, 14580000, 14550000];
groupFrequencies.forEach((rx, slot) => groupFlash.set(encodeChannel(newChannel({ name: `GROUP ${slot + 1}`, rx })), slot * 32));
const groupFile = 'build/tmp/watch_groups.bin';
writeFileSync(groupFile, groupFlash);
const group = new Emu(groupFile);
await group.cmd('ping');
await group.setting('FREQUENCY', '145.2');
check((await group.row('KEY SOUND')).value === 'CLICK', 'the key sound defaults to the quiet click');
check(await group.setting('KEY SOUND', 1) === 'TONE', 'the old tone is selectable');
check(await group.setting('MW A PRIORITY', 2) === '3', 'A can be checked after three B channels');
await group.setting('MW RESUME', 1);
await group.mode(3);
const triplets = freqs(await group.samples(2200)).join(',');
check(triplets.includes('145.200,145.300,145.400,145.500,145.200,145.600,145.700,145.800,145.200'),
  `A stays on its own frequency between B triplets (${triplets})`);

await group.setting('MW SMART', 1);
await group.control('RX 14540000');
await group.wait(1900);
check((await group.cmd('screen')).join('\n').includes('LAST RX'), 'the active channel has been detected');
await group.control('RX 0');
await group.wait(1550);
const intelligent = freqs(await group.samples(4600));
check(intelligent.filter(f => f === '145.400').length > intelligent.filter(f => f === '145.700').length &&
  ['145.300', '145.500', '145.600', '145.700', '145.800'].every(f => intelligent.includes(f)),
  `the learned channel is revisited while the whole list is still checked (${intelligent.join(',')})`);

await group.control('RX 14550000');
async function waitForGroupReception() {
  const started = await group.up();
  while (await group.up() - started < 3500) {
    const state = await group.state();
    const screen = (await group.cmd('screen')).join('\n');
    if (/freq 145\.500[0-9]*\b/.test(state) && /GROUP (3|7)\b/.test(screen) && screen.includes('LAST RX')) return true;
  }
  return false;
}
check(await waitForGroupReception(), 'the interference is received on B');
await group.key('UP');
const nextScreen = (await group.cmd('screen')).join('\n');
check(nextScreen.includes('MW: TIMED SKIP'), `UP shows the timed-skip notice (${nextScreen.replace(/.*\n/g, '')})`);
const afterUp = freqs(await group.samples(900));
check(afterUp.includes('145.200') && afterUp.some(f => f !== '145.200') && !afterUp.includes('145.500'),
  `UP resumes the scan with A still on its original frequency (${afterUp})`);
await group.control('ELAPSE 181000');
check(await waitForGroupReception(), 'the frequency is eligible again when the timed skip expires');
await group.key('DOWN');
const ignoredScreen = (await group.cmd('screen')).join('\n');
check(ignoredScreen.includes('MW: FREQ SKIPPED'), `DOWN shows the frequency exclusion notice (${ignoredScreen.replace(/.*\n/g, '')})`);
await group.control('RX 0');
const excluded = freqs(await group.samples(3600));
check(!excluded.includes('145.500') && excluded.includes('145.700'), 'both memories using the ignored frequency are skipped');
await group.key('#');
await group.key('MENU');
const groupList = (await group.cmd('screen')).join('\n');
check(!groupList.includes('GROUP 3') && !groupList.includes('GROUP 7') && groupList.includes('GROUP 1'),
  'both excluded memories are filtered out of the scan list');
await group.key('EXIT');
const groupSaved = 'build/tmp/watch_groups_restart.bin';
await group.save(groupSaved);
group.end();
const groupRestart = new Emu(groupSaved);
await groupRestart.cmd('ping');
check((await groupRestart.row('MW A PRIORITY')).value === '3' && (await groupRestart.row('MW SMART')).value === 'ON' &&
  (await groupRestart.row('KEY SOUND')).value === 'TONE', 'the new preferences survive restart');
check(freqs(await groupRestart.samples(2400)).includes('145.500'), 'a temporary frequency exclusion clears on restart');
groupRestart.end();

const priority = new Emu(activeFile, true, true);
await priority.cmd('ping');
await priority.control('BATT 696');
await priority.setting('FREQUENCY', '145.2');
await priority.setting('OFFSET', '0.6');
await priority.setting('SHIFT', 2);
await priority.key('AB');
await priority.setting('FREQUENCY', '146.1');
await priority.key('AB');
await priority.setting('MW RESUME', 1);
await priority.setting('MW A PRIORITY', 4);
await priority.mode(3);
await priority.setting('MW RESUME', 5);
await priority.control('RX 14535000');
await priority.wait(820);
check((await priority.state()).includes('freq 145.350'), 'the receiver is on B when a signal arrives on A');
await priority.control('RX 14520000 180 120');
await priority.wait(1500);
check((await priority.state()).includes('freq 145.200') && (await priority.cmd('screen')).join('\n').includes('MW: RX ON VFO-A'),
  'A is received during the B hold even when its receiver needs 120 ms after retuning');
await priority.control('RX 0');
await priority.setting('MW RESUME', 1);
await priority.wait(2400);
await priority.control('RX 14535000');
await priority.wait(1000);
check((await priority.cmd('screen')).join('\n').includes('MW: RX ON VFO-B'), 'B receives a signal before PTT-A interrupts it');
await priority.control('PTT a 100');
await priority.control('RX 14520000');
await priority.wait(1600);
check(priority.sawTxA && priority.pttTx.join(',') === '14460000',
  'PTT-A suspends the B scan while transmitting on the A repeater input');
const returned = await priority.samples(600);
check(returned.length > 0 && returned.every(x => x.includes('freq 145.200') && / RX .* carrier /.test(x)),
  'after PTT-A the receiver stays on the A carrier after the nominal one-second delay');
check((await priority.cmd('screen')).join('\n').includes('MW: RX ON VFO-A'), 'Multiwatch shows that it is receiving on A');
await priority.control('RX 0');
check(freqs(await priority.samples(650)).join(',') === '145.200', 'the quiet delay starts again after the carrier on A ends');
check((await priority.cmd('screen')).join('\n').includes('MW: RESUME IN'), 'the return timer is displayed once A is quiet');
check(freqs(await priority.samples(1400)).includes('145.350'), 'the B scan resumes after the configured quiet time on A');

const beforeHandoff = priority.pttTx.length;
await priority.control('PTTSEQ b 100 - 25 a 100');
await priority.wait(1900);
check(priority.pttTx.slice(beforeHandoff).join(',') === '14475000,14460000',
  `PTT-A starts on A when PTT-B has been released and its tail is active (${priority.pttTx.slice(beforeHandoff)})`);
const beforeOverlap = priority.pttTx.length;
await priority.control('PTTSEQ b 100 ab 30 a 100');
await priority.wait(1900);
check(priority.pttTx.slice(beforeOverlap).join(',') === '14475000', 'overlapping PTT switches do not transmit on a different frequency');

await priority.setting('MW RESUME', 0);
await priority.setting('DW RESUME', 0);
await priority.key('AB');
check((await priority.row('A/B')).value === 'B' && freqs(await priority.samples(600)).includes('146.100'),
  'B is manually selected before keying PTT-A');
const beforeManual = priority.pttTx.length;
await priority.control('PTT a 150');
await priority.control('RX 14520000');
await priority.wait(900);
check(priority.pttTx.slice(beforeManual).join(',') === '14460000' && (await priority.state()).includes('freq 145.200 RX') &&
  (await priority.row('A/B')).value === 'B' && !(await priority.cmd('screen')).join('\n').includes('MW:'),
  'when B is selected, PTT-A receives the reply on A in ordinary Dual Watch and keeps B selected');
await priority.control('RX 0');
await priority.key('AB');
await priority.key('EXIT');
check(freqs(await priority.samples(1200)).join(',') === '145.200' && (await priority.cmd('screen')).join('\n').includes('MULTIWATCH PAUSED'),
  'short EXIT pauses the B scan and leaves the receiver on A');
await priority.key('EXIT');
check(freqs(await priority.samples(1000)).includes('145.350'), 'another EXIT resumes Multiwatch');
await priority.key('#');
await priority.key('EXIT');
check((await priority.row()).value === 'SINGLE WATCH' && freqs(await priority.samples(800)).join(',') === '145.200',
  'F then EXIT shows the ordinary A/B view and listens on A');
await priority.mode(3);
await priority.key('AB');
await priority.key('#');
await priority.key('8');
check((await priority.row()).value === 'SINGLE VFO' && (await priority.state()).includes('freq 145.200'),
  'F then 8 leaves Multiwatch for a single A VFO even if B was selected');
priority.end();

const zonesFlash = Buffer.alloc(0x200000, 0xFF);
const zoneMemories = ['ZONE A ONLY', 'OVERLAP', 'ZONE B ONLY', 'LOOSE', 'SCAN OFF', 'OUTSIDE'];
zoneMemories.forEach((name, slot) => zonesFlash.set(encodeChannel(newChannel({ name,
  rx: 14531000 + slot * 10000, tx: 14531000 + slot * 10000, scan: slot !== 4 })), slot * 32));
zonesFlash.set(encodeZones([
  { name: 'ALFA', members: [0, 1, 4] }, { name: 'BRAVO', members: [1, 2] }, { name: 'CHARLIE', members: [5] },
]), 0xC000);
const zonesFile = 'build/tmp/watch_mw_zones.bin';
writeFileSync(zonesFile, zonesFlash);
const mixed = new Emu(zonesFile, true);
await mixed.cmd('ping');
await mixed.setting('FREQUENCY', '145.2');
await mixed.mode(3);

async function openScanList(radio) {
  await radio.key('#');
  await radio.key('MENU');
}

async function showsAutoZone(radio) {
  return (await radio.cmd('screen')).some(line => /MW AUTO B|M W\s+A U T O\s+B/.test(line));
}

await openScanList(mixed);
check(await showsAutoZone(mixed), 'a radio without a saved selection starts in automatic B-zone mode');
await mixed.key('*');
const choices = (await mixed.cmd('screen')).join('\n');
check(/ALFA[^]*BRAVO[^]*CHARLIE[^]*ZONE A ONLY[^]*OVERLAP[^]*ZONE B ONLY[^]*LOOSE/.test(choices),
  'the Multiwatch selector shows all zones first and channels next');
await mixed.key('MENU'); // ALFA
await mixed.key('DOWN');
await mixed.key('MENU'); // BRAVO
for (let i = 0; i < 5; i++) await mixed.key('DOWN');
await mixed.key('MENU'); // LOOSE, in no zone
await mixed.key('#');
const mixedList = (await mixed.cmd('screen')).join('\n');
check(/ALFA[^]*BRAVO[^]*ZONE A ONLY[^]*OVERLAP[^]*ZONE B ONLY[^]*LOOSE/.test(mixedList) &&
  mixedList.split('OVERLAP').length === 2 && !/CHARLIE|SCAN OFF|OUTSIDE/.test(mixedList),
  'the saved list combines both zones and the individual channel once, respecting SCAN ADD');
await mixed.key('MENU');
const mixedSamples = freqs(await mixed.samples(3500)).filter(f => f !== '145.200');
const scanOrder = ['145.310', '145.410', '145.510', '145.610'];
const firstMixed = scanOrder.indexOf(mixedSamples[0]);
check(mixedSamples.length >= 5 && firstMixed >= 0 && mixedSamples.every((f, i) => f === scanOrder[(firstMixed + i) % scanOrder.length]),
  `scanning follows that same set (${mixedSamples})`);

await mixed.control('RX 14551000');
await mixed.wait(2800);
const zoneReception = (await mixed.cmd('screen')).join('\n');
check(zoneReception.includes('LAST RX'), `a received channel from a selected zone becomes the last reply target (${zoneReception.replace(/\n/g, ' ')})`);
await mixed.control('RX 0');
await openScanList(mixed);
await mixed.key('*');
await mixed.key('DOWN');
await mixed.key('MENU'); // remove BRAVO, the only selected source for ZONE B ONLY
await mixed.key('#');
await mixed.key('MENU');
check(!(await mixed.cmd('screen')).join('\n').includes('LAST RX'), 'removing the zone also clears its obsolete reply target');
await openScanList(mixed);
await mixed.key('*');
await mixed.key('DOWN');
await mixed.key('MENU'); // restore BRAVO before checking persistence
await mixed.key('#');
await mixed.key('MENU');

const mixedSaved = 'build/tmp/watch_mw_zones_restart.bin';
await mixed.save(mixedSaved);
mixed.end();
const mixedRestart = new Emu(mixedSaved, true);
await mixedRestart.cmd('ping');
await openScanList(mixedRestart);
check(/ALFA[^]*BRAVO[^]*LOOSE/.test((await mixedRestart.cmd('screen')).join('\n')), 'the independent channel and zone list survives power-off');
await mixedRestart.key('*');
await mixedRestart.key('MENU'); // leave without saving a change to ALFA
await mixedRestart.key('EXIT');
check((await mixedRestart.cmd('screen')).join('\n').includes('ALFA'), 'EXIT cancels an unsaved change to the list');
await mixedRestart.key('*');
await mixedRestart.key('0');
await mixedRestart.key('#');
check(await showsAutoZone(mixedRestart), '0 then # restores automatic B-zone mode');
await mixedRestart.key('MENU');
check(freqs(await mixedRestart.samples(4600)).includes('145.810'), 'automatic mode again scans the available channels on B');
await mixedRestart.setting('LANGUAGE', 1);
await openScanList(mixedRestart);
check((await mixedRestart.cmd('screen')).join('\n').includes('EDYTUJ'), 'the Polish scan list shows the edit shortcut');
await mixedRestart.key('*');
const polishEditor = (await mixedRestart.cmd('screen')).join('\n');
check(polishEditor.includes('AD MW') && polishEditor.includes('ZAPISZ') && /ALFA[^]*BRAVO[^]*ZONE A ONLY/.test(polishEditor),
  'the Polish editor title and save shortcut fit with the zones and channels');
mixedRestart.end();

// Deliberately empty ordinary zone. An explicit B pick must not turn SCAN ADD on.
const manualFile = 'build/tmp/watch_manual.bin';
const manualFlash = Buffer.from(fixture);
manualFlash.set(encodeChannel(newChannel({ name: 'MANUAL', rx: 14535000, tx: 14475000, scan: false })), 0);
manualFlash.set(encodeChannel(newChannel({ name: 'LISTEN', rx: 14545000, tx: 0, scan: false })), 32);
manualFlash.set(encodeZones([{ name: 'EMPTY', members: [0, 1] }]), 0xC000);
writeFileSync(manualFile, manualFlash);
const manual = new Emu(manualFile, true);
await manual.cmd('ping');
await manual.setting('FREQUENCY', '145.2');
await manual.setting('A/B', 1);
await manual.key('VM');
await manual.setting('MW RESUME', 1);
await manual.mode(3);
check(freqs(await manual.samples(1200)).join() === '145.200', 'automatic B excludes all SCAN ADD off entries');
await openScanList(manual);
await manual.key('*');
const editor = (await manual.cmd('screen')).join('\n');
check(/MANUAL.*001 -/.test(editor) && /LISTEN.*002 -/.test(editor), 'skipped memories are visible and unchecked in the editor');
await manual.key('MENU'); // EMPTY
await manual.key('DOWN');
await manual.key('MENU'); // MANUAL
await manual.key('#');
const selected = (await manual.cmd('screen')).join('\n');
check(selected.includes('MANUAL') && !selected.includes('LISTEN'), 'only the individual pick overrides the zone default');
await manual.key('MENU');
check(freqs(await manual.samples(1700)).includes('145.350'), 'the receiver visits the selected channel');
await pressB(manual);
check(manual.pttTx.join() === '14475000', 'the assigned B pick has its own TX before first RX');
await manual.save(manualFile);
manual.end();
check(readFileSync(manualFile).subarray(0, 0x7ce0).equals(manualFlash.subarray(0, 0x7ce0)), 'editing Multiwatch keeps every channel record intact');

const again = new Emu(manualFile, true);
await again.cmd('ping');
await again.wait(1200);
await pressB(again);
check(again.pttTx.join() === '14475000', 'the explicit pick and assigned B reply survive a restart');
await again.key('AB');
check((await again.row('SCAN ADD')).value === 'OFF', 'the picked memory still has SCAN ADD off');
await again.setting('SCAN ADD', 1);
await again.setting('SCAN ADD', 0);
await again.key('AB');
await openScanList(again);
check((await again.cmd('screen')).join('\n').includes('MANUAL'), 'changing the ordinary flag keeps the individual pick');
await again.key('*');
await again.key('DOWN');
await again.key('MENU'); // remove MANUAL
await again.key('DOWN');
await again.key('MENU'); // add LISTEN
await again.key('#');
await again.key('MENU');
await again.control('RX 14545000');
await again.wait(2200);
check((await again.cmd('screen')).join('\n').includes('LAST RX'), 'the manual receive-only channel can be heard');
await pressB(again);
check(again.pttTx.length === 1, 'a manual pick cannot enable TX on a receive-only memory');
await again.control('RX 0');
await again.mode(1);
await again.setting('A/B', 1);
await openScanList(again);
const ordinary = (await again.cmd('screen')).join('\n');
check(!/MANUAL|LISTEN/.test(ordinary) && /NO CHANNELS/.test(ordinary), 'an ordinary zone with no scan entries stays empty');
await again.key('MENU');
check((await again.state()).includes('screen SCAN LIST') && (await again.cmd('screen')).join('\n').includes('EXIT: BACK'),
  'an empty MR list offers EXIT instead of starting a scan');
await again.key('EXIT');
await again.key('#', 900);
check((await again.cmd('screen')).join('\n').includes('NO CHANNELS'), 'the scan shortcut also refuses an empty zone');
await again.setting('SCAN ADD', 1);
await again.key('UP'); // skipped LISTEN, with a carrier already present
await again.control('RX 14545000');
await openScanList(again);
await again.key('MENU');
check(freqs(await again.samples(1200)).join() === '145.350', 'ordinary scan skips the starting carrier and only visits the enabled channel');
again.end();

await checkAbout();
await checkScanDisplay();
await checkMultiwatchSwitch();
await checkMultiwatchAutoResume();
await checkMultiwatchReturn();
await checkMultiwatchPttB();
await checkPttMatrix();
await checkMultiwatchExcludeA();
await checkMultiwatchTags();
await checkMultiwatchFast();
await checkTxDisplay();

console.log(bad ? `watch_emu: ${bad} failed` : 'watch_emu: all passed');
process.exit(bad ? 1 : 0);
