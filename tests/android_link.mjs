import assert from 'node:assert/strict';
import { MessageChannel } from 'node:worker_threads';
import { AndroidRadioLink } from '../web/lib/android-link.js';
import { HELLO_TEXT, end, getChannel, readCodeplug, scramble, setChannel, writeChanges, changedBlocks } from '../web/lib/cps.js';
import { putSetting, readConf } from '../web/lib/settings.js';

const { port1, port2 } = new MessageChannel();
const link = new AndroidRadioLink(port1, true);
const memory = new Uint8Array(0x10000).fill(0xff);
const send = (type, id, data = '') => port2.postMessage(JSON.stringify({ type, id, data }));
const received = bytes => send('data', 0, Buffer.from(bytes).toString('base64'));
let disconnected = false;
port2.onmessage = event => {
  const { type, id, data } = JSON.parse(event.data);
  if (type === 'disconnect') { disconnected = true; return; }
  assert.equal(type, 'write');
  const bytes = Buffer.from(data, 'base64');
  const command = bytes.toString('ascii');
  send('ok', id);
  if (command === HELLO_TEXT) received([0x06]);
  else if (command === '!set\r\n') received(Buffer.from('@conf save=1\r\n@sec 1 1 RADIO\r\n@ok\r\n'));
  else if (command === '!set put 11 3\r\n') received(Buffer.from('@set 11 num 0 9 SQUELCH|3\r\n@ok\r\n'));
  else if (command === '!pic s 1\r\n') {
    received(Buffer.from('~0t 001\r\n@stream 1\r\n@ok\r\n'));
  } else if (bytes[0] === 0x52) {
    const addr = bytes.readUInt16BE(1);
    received(Buffer.concat([bytes, scramble(memory.subarray(addr, addr + bytes[3]))]));
  } else if (bytes[0] === 0x57) {
    memory.set(scramble(bytes.subarray(4)), bytes.readUInt16BE(1));
    received([0x06]);
  } else assert.deepEqual([...bytes], [0x45]);
};

try {
  const tiles = [];
  link.onPic = frame => tiles.push(frame);
  assert.deepEqual(await link.cmd('pic s 1'), ['stream 1']);
  assert.deepEqual(tiles, ['0t 001']);
  assert.equal((await readConf(link)).save, true);
  assert.equal((await putSetting(link, 11, 3)).value, '3');

  const raw = link.lend();
  await assert.rejects(link.cmd('set'), /CPS has the link/);
  const before = await readCodeplug(raw), edits = await readCodeplug(raw);
  setChannel(edits, 0, { name: 'TEST', rx: 14550000, tx: 0, scan: true });
  const blocks = changedBlocks(before, edits);
  assert.equal(blocks.length, 1);
  await writeChanges(raw, blocks);
  assert.equal(getChannel(await readCodeplug(raw), 0).name, 'TEST');
  await end(raw);
  raw.release();
  assert.equal((await readConf(link)).save, true);
  link.close();
  await new Promise(resolve => setTimeout(resolve, 10));
  assert.equal(disconnected, true);
  console.log('Android bridge: LCD, settings and CPS read/write/readback OK');
} finally {
  port1.close();
  port2.close();
}
