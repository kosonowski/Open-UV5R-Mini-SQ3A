// Receiver and speaker during writes in the compiled system. --ble uses the modelled BLE input.
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { askRadio, bye, radioInfo } from '../web/lib/updater.js';

const ble = process.argv.includes('--ble');
const fw = process.env.SQ3A_FW_DIR || 'build/fw';
const emu = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--dir', fw,
  '--serve', '--pins', ...(ble ? ['--ble-link'] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
const link = new LineLink();
let amp = false;
createInterface({ input: emu.stdout }).on('line', line => {
  if (line.startsWith('#pb ')) amp = (parseInt(line.slice(4), 16) & 0x100) !== 0;
  else if (line !== '.' && !line.startsWith('#')) link.gotText(line + '\n');
});
link.write = async bytes => { emu.stdin.write(new TextDecoder().decode(bytes).replace(/\r\n/g, '\n') + '\n\n'); };
const command = link.cmd.bind(link);
link.cmd = (line, timeout) => command(line, Math.max(timeout || 0, 300000));
const control = line => emu.stdin.write(line + '\n');
const state = async () => (await link.cmd('state'))[0];
const time = async () => Number(/up_ms (\d+)/.exec(await state())[1]);
async function wait(ms) {
  const start = await time();
  while (await time() - start < ms) await link.cmd('ping');
}
const listen = async message => {
  await wait(350);
  assert.match(await state(), /\bcarrier\b/, message);
  assert.equal(amp, true, message);
};
const quiet = async message => {
  await wait(150);
  assert.match(await state(), /\bquiet\b/, message);
  assert.equal(amp, false, message);
};
async function accept(system, count) {
  await askRadio(link, system, count, 'TEST RX');
  await wait(150);
  assert.deepEqual(await link.cmd('up state'), ['up ask']);
  await listen('the carrier is still audible before confirming');
  control('KEY 5');
  await wait(400);
  assert.deepEqual(await link.cmd('up state'), ['up go']);
  await quiet('receiver quiet after accepting the update');
}

try {
  const have = await radioInfo(link);
  const startSystem = async () => {
    await link.cmd(`up sys 100 0 ${have.sum.toString(16)} 0 0 ${have.kind.toString(16)} ${have.layout.toString(16)}`);
    assert.deepEqual(await link.cmd('up state'), ['up busy']);
  };
  control('RX 1 200');
  await listen('the carrier is audible before the transfer');

  await accept(false, 2);
  await link.cmd('up xmod 100 0');
  assert.deepEqual(await link.cmd('up state'), ['up busy']);
  await quiet('receiver quiet while an add-on is arriving');
  await bye(link);
  await listen('receiver returns after cancelling the add-on');
  console.log('ok: accepted add-on stays quiet; cancelling restores receive');

  await accept(true, 0);
  await startSystem();
  await quiet('receiver quiet during a system transfer');
  control('ELAPSE 21000');
  await listen('receiver returns when no update data arrives');
  assert.deepEqual(await link.cmd('up state'), ['up go']);
  await startSystem();
  await quiet('the retry reuses acceptance and quiets the receiver again');
  await bye(link);
  await listen('receiver returns after cancelling the retried transfer');
  console.log('ok: a lost connection restores receive; a retry uses the same approval');

  await link.cmd('boot r 0');
  await listen('reading the picture leaves receive enabled');
  await link.cmd('boot w 0 AAAA');
  await quiet('uploading the picture stops receive');
  await link.cmd('boot end');
  await listen('ending the picture upload restores receive');
  await link.cmd('font w 1 0 AAAA');
  await quiet('uploading a font stops receive');
  control('ELAPSE 6000');
  await listen('an unfinished font upload times out');
  console.log('ok: picture and font writes mute receive; reading is audible');
} finally {
  emu.kill();
}
