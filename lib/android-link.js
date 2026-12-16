import { LineLink } from './remote.js';

const appOrigin = 'https://appassets.androidplatform.net';
export const androidProgrammer = globalThis.location?.origin === appOrigin;
let host, nativeLink, next = 0;
const requests = new Map();

export function androidAction(type) { host?.postMessage(JSON.stringify({ type })); }

function request(type, fields, timeout) {
  if (!host) return Promise.reject(new Error('the link was closed'));
  const id = ++next;
  return new Promise((ok, bad) => {
    const timer = setTimeout(() => { requests.delete(id); bad(new Error('no reply')); }, timeout);
    requests.set(id, { ok, bad, timer });
    host.postMessage(JSON.stringify({ type, id, ...fields }));
  });
}

const bytesFrom = text => Uint8Array.from(atob(text), c => c.charCodeAt(0));
function base64(bytes) {
  const parts = [];
  for (let at = 0; at < bytes.length; at += 8192) parts.push(String.fromCharCode(...bytes.subarray(at, at + 8192)));
  return btoa(parts.join(''));
}

export class AndroidRadioLink extends LineLink {
  constructor(ble) {
    super();
    this.ble = ble;
    this.ahead = 1;
    this.name = ble ? 'Bluetooth' : 'USB';
  }

  write(bytes) {
    if (this.closed) return Promise.reject(new Error('the link was closed'));
    return request('write', { data: base64(bytes) }, 10000);
  }

  close(lost = false) {
    this.closed = true;
    if (!lost) androidAction('disconnect');
    const waiting = this.waiting;
    if (waiting) { this.waiting = null; clearTimeout(waiting.t); waiting.rej(new Error('the link was closed')); }
  }
}

export function attachAndroidRadio({ attach, state, gps }) {
  if (!androidProgrammer) return;
  const receive = event => {
    if (!event.ports?.length || event.data !== 'sq3a-host') return;
    globalThis.removeEventListener('message', receive);
    host = event.ports[0];
    host.onmessage = event => {
      const { type, id, data } = JSON.parse(event.data);
      if (type === 'data') return nativeLink?.onBytes(bytesFrom(data));
      if (type === 'gps') return gps(data);
      if (type === 'connection') {
        state(data);
        if (data === 'ble' || data === 'usb') {
          if (!nativeLink || nativeLink.closed) {
            nativeLink = new AndroidRadioLink(data === 'ble');
            attach(nativeLink);
          }
        } else {
          nativeLink?.close(true);
          nativeLink = null;
        }
        return;
      }
      const pending = requests.get(id);
      if (!pending) return;
      requests.delete(id);
      clearTimeout(pending.timer);
      if (type === 'ok') pending.ok();
      else pending.bad(new Error(data === 'save' ? 'Could not save the file' : data === 'print' ? 'Could not open printing' : 'the link was closed'));
    };
    androidAction('ready');
  };
  globalThis.addEventListener('message', receive);
}

async function saveAndroidFile(name, blob) {
  if (blob.size > 4 * 1024 * 1024) throw new Error('The file is too large');
  const data = base64(new Uint8Array(await blob.arrayBuffer()));
  return request('save', { name, mime: blob.type || 'application/octet-stream', data }, 300000);
}

export async function downloadFile(name, blob) {
  if (androidProgrammer) return saveAndroidFile(name, blob);
  const link = document.createElement('a');
  link.href = URL.createObjectURL(blob);
  link.download = name;
  document.body.append(link);
  link.click();
  link.remove();
  setTimeout(() => URL.revokeObjectURL(link.href), 4000);
}

export function printAndroidPage(name) { return request('print', { name }, 5000); }
