import { LineLink } from './remote.js';

const appOrigin = 'https://appassets.androidplatform.net';
export const androidProgrammer = globalThis.location?.origin === appOrigin;
let nativeLink;

const bytesFrom = text => Uint8Array.from(atob(text), c => c.charCodeAt(0));
function base64(bytes) {
  const parts = [];
  for (let at = 0; at < bytes.length; at += 8192) parts.push(String.fromCharCode(...bytes.subarray(at, at + 8192)));
  return btoa(parts.join(''));
}

export class AndroidRadioLink extends LineLink {
  constructor(port, ble) {
    super();
    this.port = port;
    this.ble = ble;
    this.ahead = 1;
    this.name = ble ? 'Bluetooth' : 'USB';
    this.next = 0;
    this.requests = new Map();
    port.onmessage = event => {
      const { type, id, data } = JSON.parse(event.data);
      if (type === 'data') return this.onBytes(bytesFrom(data));
      const pending = this.requests.get(id);
      if (!pending) return;
      this.requests.delete(id);
      clearTimeout(pending.timer);
      if (type === 'ok') pending.ok();
      else pending.bad(new Error(data === 'save' ? 'Could not save the file' : data === 'print' ? 'Could not open printing' : 'the link was closed'));
    };
  }
  request(type, fields, timeout) {
    if (this.closed) return Promise.reject(new Error('the link was closed'));
    const id = ++this.next;
    return new Promise((ok, bad) => {
      const timer = setTimeout(() => { this.requests.delete(id); bad(new Error('no reply')); }, timeout);
      this.requests.set(id, { ok, bad, timer });
      this.port.postMessage(JSON.stringify({ type, id, ...fields }));
    });
  }
  write(bytes) { return this.request('write', { data: base64(bytes) }, 10000); }
  close() {
    if (this.closed) return;
    this.closed = true;
    this.port.postMessage(JSON.stringify({ type: 'disconnect' }));
    for (const { bad, timer } of this.requests.values()) {
      clearTimeout(timer);
      bad(new Error('the link was closed'));
    }
    this.requests.clear();
  }
}

export function attachAndroidRadio(attach) {
  if (!androidProgrammer) return;
  const receive = event => {
    if (!event.ports?.length || !['sq3a-ble', 'sq3a-usb'].includes(event.data)) return;
    globalThis.removeEventListener('message', receive);
    nativeLink = new AndroidRadioLink(event.ports[0], event.data === 'sq3a-ble');
    attach(nativeLink);
  };
  globalThis.addEventListener('message', receive);
}

async function saveAndroidFile(name, blob) {
  if (!nativeLink) throw new Error('the link was closed');
  if (blob.size > 4 * 1024 * 1024) throw new Error('The file is too large');
  const data = base64(new Uint8Array(await blob.arrayBuffer()));
  return nativeLink.request('save', { name, mime: blob.type || 'application/octet-stream', data }, 300000);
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

export function printAndroidPage(name) { return nativeLink.request('print', { name }, 5000); }
