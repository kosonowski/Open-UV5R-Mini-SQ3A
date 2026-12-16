// The key help in the built image in the emulator: the flashlight key held shows the table, DOWN and UP scroll it,
// EXIT goes back. The screens are written to build/ui/help_*.hex.
//   node tests/help_emu.mjs
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync, writeFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const pictures = process.env.SQ3A_HELP_SHOTS || 'build/ui';
mkdirSync(pictures, { recursive: true });

class Emu extends LineLink {
  constructor(ext) {
    super();
    this.p = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', process.env.SQ3A_FW_DIR || 'build/fw',
      '--serve', '--lcd', ...(ext ? ['--ext', ext] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('#lcd ')) { const x = l.split(' ')[2]; if (x !== 'same') this.lcd = x; }
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async screen() { return (await this.cmd('screen')).join('\n'); }
  async save(path) {
    await this.wait(500);
    this.p.stdin.write(`EXT ${path}\n`);
    await this.idle(5);
  }
  async row(name, section = 'BUTTON MAP') {
    const s = (await readConf(this)).sections.find(x => x.name === section);
    return (await readSection(this, s.id)).find(x => x.name === name);
  }
  async setting(name, what, section) {
    const row = await this.row(name, section);
    return (await putSetting(this, row.id, (await readOptions(this, row)).indexOf(what))).value;
  }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async idle(n) { for (let i = 0; i < n; i++) await this.cmd('ping'); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) await this.idle(10); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 300); }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
  async shot(name) {
    await this.wait(600);
    this.p.stdin.write('LCD\n');
    await this.idle(3);
    writeFileSync(`${pictures}/help_${name}.hex`, this.lcd);
    return this.lcd.slice(12 * 128 * 4, 117 * 128 * 4);      // the table's rows
  }
}

const r = new Emu();
await r.cmd('ping');
await r.key('LAMP', 900);
check((await r.state()).includes('screen HELP'), 'the flashlight key held opens the help');
const first = await r.shot('first');
const firstText = await r.screen();
const pages = Number(/1\/(\d+)[^0-9]/.exec(firstText)?.[1]);
assert(pages > 2 && pages < 12, 'help shows a page counter');
check(firstText.includes('YOUR BUTTONS:') && /1 =[^|]*NONE/.test(firstText) && firstText.includes('7 MENU') &&
      firstText.includes('8 *'), 'the first page includes all eight configurable shortcuts');
await r.key('8');
check((await r.state()).includes('screen MENU') && (await r.screen()).includes('* PRESS'),
  'digit 8 opens the star assignment editor');
await r.key('EXIT');

await r.key('1');
check((await r.state()).includes('screen MENU') && (await r.screen()).includes('= PRESS'),
  'digit 1 opens the corresponding assignment editor');
await r.key('UP');
const pending = (await r.screen()).replace(/\s/g, '');
const savedBeforeMenu = (await r.row('= PRESS')).value;
check(pending.includes('MONITOR') && savedBeforeMenu === 'NONE',
  `the draft shows MONITOR and the saved action is ${savedBeforeMenu}`);
await r.key('EXIT');
check((await r.state()).includes('screen HELP') && (await r.row('= PRESS')).value === 'NONE',
  'EXIT discards the draft and returns to help');
await r.key('1');
await r.key('UP');
await r.key('MENU');
check((await r.state()).includes('screen HELP') && (await r.row('= PRESS')).value === 'MONITOR',
  'MENU applies the assignment and returns to the same help page');
const saved = `${pictures}/help_keys.bin`;
await r.save(saved);
const reboot = new Emu(saved);
check((await reboot.row('= PRESS')).value === 'MONITOR', 'the edited shortcut stays set after boot');
reboot.end();
const updated = await r.shot('edited');
check(updated !== first && (await r.screen()).includes(`1/${pages}`), 'the edited shortcut is shown on page one');

await r.key('UP');
check(await r.shot('top') === updated, 'UP at the first page stays');
await r.key('DOWN');
const second = await r.shot('second');
check(second !== updated && (await r.screen()).includes(`2/${pages}`), 'DOWN advances by a page in one press');
await r.key('MENU');
check((await r.state()).includes('screen MENU'), 'MENU opens the full button map from the reference pages');
await r.key('EXIT');
check((await r.state()).includes('screen HELP') && await r.shot('return') === second,
  'EXIT from the button map returns to the original page');
await r.key('UP');
check(await r.shot('back') === updated, 'UP returns to the previous page');
for (let page = 1; page < pages; page++) await r.key('DOWN');
const end = await r.shot('end');
check((await r.screen()).includes(`${pages}/${pages}`), 'the last page is reachable');
await r.key('DOWN');
check(end !== updated && await r.shot('past') === end, 'DOWN at the end stays');
await r.key('EXIT');
check((await r.state()).includes('screen MAIN'), 'EXIT goes back');

check(await r.setting('MENU HOLD', 'SCAN') === 'SCAN', 'another button can still be set remotely');
check(await r.setting('= PRESS', 'WEATHER') === 'WEATHER', '= remains assignable to an installed app');
await r.key('LAMP', 900);
check(await r.shot('buttons') !== updated, "the main screen's help lists the changed buttons");
await r.key('EXIT');
await r.key('EQ'); await r.wait(800);
check((await r.state()).includes('app WEATHER'), '= opens WEATHER');
await r.key('LAMP', 900);
await r.shot('app');
await r.key('MENU');
check((await r.state()).includes('screen HELP'), 'app help remains a reference page');
await r.key('EXIT');
check((await r.state()).includes('app WEATHER'), 'app help returns to the app');
await r.key('EXIT');
check(await r.setting('LANGUAGE', 'POLSKI', 'APPEARANCE') === 'POLSKI', 'Polish help selected');
for (const key of ['MENU', '6', 'UP', 'UP', 'UP', 'MENU']) await r.key(key);
check((await r.screen()).includes('WERSJA MENU'), 'the selected Appearance row is Menu Version');
await r.key('DOWN');
await r.key('MENU');
check((await r.screen()).replace(/\s/g, '').includes('V1KLASYCZNE'), 'Classic editor selected');
await r.key('EXIT');
await r.key('EXIT');
await r.key('LAMP', 900);
await r.shot('pl');
check((await r.screen()).includes('TWOJE SKR'), 'the numbered shortcut page is translated');
await r.key('8');
const classic = await r.screen();
check((await r.state()).includes('screen MENU') && classic.includes('08/08') && classic.includes('* KR'),
  'digit 8 opens the Polish Classic editor for the star press');
await r.key('UP');
await r.key('EXIT');
check((await r.state()).includes('screen HELP') && (await r.row('* PRESS')).value === 'NEXT ZONE',
  'Classic also discards a cancelled draft');
r.end();
console.log(bad ? `help_emu: ${bad} failed` : 'help_emu: all passed');
process.exit(bad ? 1 : 0);
