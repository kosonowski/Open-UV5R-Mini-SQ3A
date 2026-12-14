// SQ3A_FW_DIR=build/fw node tests/update_locale_emu.mjs
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, putSetting } from '../web/lib/settings.js';
import { askRadio, bye, radioInfo, Refused } from '../web/lib/updater.js';
import { cableProgress, flashResult } from '../web/lib/flash-locale.js';
import { SYSTEM_NEWS } from '../web/lib/news.js';
import { textIn } from '../web/lib/remote-locale.js';
import { transferProblem } from '../web/lib/transfer-locale.js';

for (const { text } of SYSTEM_NEWS) assert.notEqual(textIn('pl', text), text, text);
assert.match(cableProgress('Listening 2 s for a loader that is part-way through an update...'), /Przez 2 s/);
assert.match(flashResult('Result 0x99.'), /Kod wyniku.*0x99/);
assert.match(transferProblem(new Refused('{0} needs the newer system: update everything', 'SKINS')), /SKINS wymaga nowszego/);
const original = 'UPDATE AVAILABLE';
assert.equal(textIn('en', original), original);

const link = new LineLink();
const sent = [];
const older = { cmd: async line => { sent.push(line); return ['sys sum=9 layout=4']; } };
assert.equal((await radioInfo(older)).locale, undefined);
await askRadio(older, false, 1, 'Skórka', ['Zażółć gęślą jaźń']);
assert.deepEqual(sent.slice(1), ['up ask 0 1 Skorka', 'up note Zazolc gesla jazn']);

const emu = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir',
  process.env.SQ3A_FW_DIR || 'build/fw', '--serve', '--lcd'], { stdio: ['pipe', 'pipe', 'inherit'] });
createInterface({ input: emu.stdout }).on('line', line => {
  if (line !== '.' && !line.startsWith('#')) link.gotText(line + '\n');
});
link.write = async bytes => { emu.stdin.write(new TextDecoder().decode(bytes).replace(/\r\n/g, '\n') + '\n\n'); };
const command = link.cmd.bind(link);
link.cmd = (line, timeout) => command(line, Math.max(timeout || 0, 300000));
const time = async () => Number(/up_ms (\d+)/.exec((await link.cmd('state'))[0])[1]);
const screen = async () => {
  const start = await time();
  while (await time() - start < 300) await link.cmd('ping');
  return (await link.cmd('screen')).join('\n');
};

try {
  await link.cmd('ping');
  const rows = [];
  for (const section of (await readConf(link)).sections) rows.push(...await readSection(link, section.id));
  const language = rows.find(row => row.name === 'LANGUAGE');
  assert(language, rows.map(row => row.name).join(', '));
  await putSetting(link, language.id, 0);
  assert.equal((await radioInfo(link)).locale, 'en');
  await askRadio(link, true, 1, 'SQ3A-1.0.31', ['New release']);
  const en = await screen();
  assert.match(en, /UPDATE AVAILABLE/);
  assert.match(en, /MENU INSTALL/);
  assert.match(en, /NEW RELEASE/);
  await bye(link);
  await screen();

  await putSetting(link, language.id, 1);
  assert.equal((await radioInfo(link)).locale, 'pl');
  await askRadio(link, true, 1, 'SQ3A-1.0.31', ['Własne ustawienia']);
  const pl = await screen();
  assert.match(pl, /JEST AKTUALIZACJA/);
  assert.match(pl, /MENU INSTALUJ/);
  assert.match(pl, /WLASNE USTAWIENIA/);
  assert.doesNotMatch(pl, /UPDATE AVAILABLE|MENU INSTALL/);
  await bye(link);
  await screen();
  await askRadio(link, false, 2, 'DELETE APPS');
  assert.match(await screen(), /APLIKACJE/);
  console.log('Update locale: release notes, protocol and confirmation screen in Polish and English');
} finally {
  emu.kill();
}
