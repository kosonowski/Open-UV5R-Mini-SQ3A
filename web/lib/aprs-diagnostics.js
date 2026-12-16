import { downloadFile } from './android-link.js';
import { language } from './locale.js';
import { t } from './remote-locale.js';

const fields = ['syncs', 'words', 'frames', 'bad'];
const maxEntries = 300;
const number = new Intl.NumberFormat(language);
const frequency = new Intl.NumberFormat(language, { minimumFractionDigits: 3, maximumFractionDigits: 5 });
const time = new Intl.DateTimeFormat(language, { timeStyle: 'medium' });

function readModem(lines) {
  const reply = lines.find(line => line.startsWith('fsk '));
  const m = reply?.match(/^fsk chip=([\dA-F]{4}) active=([01]) mode=([01]) syncs=(\d{1,5}) words=(\d{1,5}) frames=(\d{1,5}) bad=(\d{1,5})(?: |$)/i);
  if (!m) return null;
  const counters = m.slice(4, 8).map(Number);
  if (counters.some(value => value > 65535)) return null;
  return {
    chip: m[1].toUpperCase(), active: m[2] === '1', mode: Number(m[3]),
    ...Object.fromEntries(fields.map((key, index) => [key, counters[index]])),
  };
}

function readState(lines) {
  const line = lines.find(text => text.startsWith('screen ')) ?? '';
  const receiver = line.match(/\bfreq (\d{1,4}(?:\.\d{1,5})?) (RX|TX) rssi (-?\d{1,3}) (carrier|quiet)\b/);
  const uptime = line.match(/\bup_ms (-?\d+)\b/);
  return {
    app: /^screen APP app APRS(?: |$)/.test(line) ? 'APRS' : null,
    frequencyMHz: receiver ? Number(receiver[1]) : null,
    direction: receiver?.[2] ?? null,
    rssiDbm: receiver ? Number(receiver[3]) : null,
    carrier: receiver ? receiver[4] === 'carrier' : null,
    uptimeMs: uptime ? Number(uptime[1]) >>> 0 : null,
  };
}

export function aprsDiagnostics({ getLink, poll }) {
  const view = id => document.getElementById('aprs-diag-' + id);
  const dialog = view('dialog');
  let capture = null, entries = [], dropped = 0, previous = null;
  let totals, next = 0, heard = 0, stateKey = '';

  function status(key) {
    if (stateKey === key) return;
    stateKey = key;
    view('status').textContent = t(key);
  }

  function controls() {
    view('start').disabled = !!capture || !getLink();
    view('stop').disabled = !capture;
    view('mark').disabled = !capture;
    view('save').disabled = entries.length === 0;
  }

  function stop(reason) {
    capture = null;
    controls();
    status(reason);
  }

  function record(data) {
    entries.push(data);
    if (entries.length > maxEntries) {
      entries.shift();
      dropped++;
    }
    controls();
  }

  function render(sample) {
    const { chip, mode, active, radio } = sample;
    view('chip').textContent = '0x' + chip;
    view('mode').textContent = ['M0 · 1200/1800 Hz', 'M1 · 1200/2400 Hz'][mode];
    view('modem').textContent = t(active ? 'Listening' : 'Inactive');
    view('freq').textContent = radio.frequencyMHz === null ? '—' : frequency.format(radio.frequencyMHz) + ' MHz';
    const rssi = radio.rssiDbm === null || radio.direction === 'TX' ? '—' : number.format(radio.rssiDbm) + ' dBm';
    view('signal').textContent = !radio.direction ? rssi : t(radio.direction === 'TX'
      ? 'Transmitting' : radio.carrier ? 'Carrier · {0}' : 'Quiet · {0}', rssi);
    view('time').textContent = time.format(new Date(sample.at));
    for (const key of fields) view(key).textContent = number.format(totals[key]);
  }

  async function sample(link) {
    const run = capture;
    if (!run || performance.now() < next) return;
    next = performance.now() + 1000;
    try {
      const modem = readModem(await link.cmd('fsk', 1600, false));
      if (capture !== run) return;
      if (!modem) return stop('This firmware does not report APRS modem data.');
      const radio = readState(await link.cmd('state', 1600, false));
      if (capture !== run) return;
      const reset = previous && radio.uptimeMs !== null && previous.radio.uptimeMs !== null
        && radio.uptimeMs < previous.radio.uptimeMs;
      if (previous && !reset) {
        for (const key of fields) totals[key] += (modem[key] - previous[key] + 65536) % 65536;
      }
      if (reset) record({ type: 'restart', at: new Date().toISOString() });
      previous = { type: 'sample', at: new Date().toISOString(), ...modem, radio, sinceStart: { ...totals } };
      record(previous);
      render(previous);
      const hint = !modem.active ? 'The modem is inactive. Open APRS on the radio or check its receive mode.'
        : totals.frames ? 'The AX.25 decoder has accepted a frame.'
          : totals.bad ? 'The decoder has detected frames with an invalid FCS.'
            : totals.words ? 'The modem has supplied data to the AX.25 decoder.'
              : totals.syncs ? 'The modem has detected synchronization.'
                : 'Waiting for modem synchronization. Mark a packet if you hear one.';
      status(hint);
    } catch (error) {
      if (capture !== run) return;
      if (error.message.startsWith('err')) return stop('This firmware does not report APRS modem data.');
      record({ type: 'error', at: new Date().toISOString() });
      status('No new sample. Check the radio connection.');
    }
  }

  view('open').onclick = () => {
    dialog.showModal();
    controls();
    if (!capture && !entries.length) status(getLink() ? 'Ready to start.' : 'Connect a radio to start.');
  };
  view('start').onclick = () => {
    const link = getLink();
    if (!link || capture) return;
    capture = {};
    entries = [];
    dropped = next = heard = 0;
    previous = null;
    totals = Object.fromEntries(fields.map(key => [key, 0]));
    for (const key of ['chip', 'mode', 'modem', 'freq', 'signal', 'time', 'marks', ...fields]) view(key).textContent = '—';
    record({ type: 'start', at: new Date().toISOString(), transport: link.ble ? 'ble' : 'cable' });
    status('Reading APRS diagnostics…');
    poll();
  };
  view('stop').onclick = () => { stop('Capture stopped. You can save the report.'); poll(); };
  view('mark').onclick = () => {
    if (!capture) return;
    record({ type: 'heard', at: new Date().toISOString(), latestSampleAt: previous?.at ?? null });
    view('marks').textContent = number.format(++heard);
  };
  view('save').onclick = async () => {
    const json = JSON.stringify({ format: 'sq3a-aprs-rx-1', dropped, entries }, null, 2);
    try {
      await downloadFile('diagnostyka-aprs.json', new Blob([json], { type: 'application/json' }));
    } catch {
      status('Could not save the diagnostics report.');
    }
  };
  dialog.addEventListener('close', () => {
    if (capture) stop('Capture stopped. You can save the report.');
    poll();
  });

  return {
    running: () => !!capture,
    sample,
    connected: () => {
      controls();
      if (dialog.open && !entries.length) status('Ready to start.');
    },
    disconnected: () => stop('The radio disconnected. Reconnect to start a new capture.'),
    leaving: () => { if (dialog.open) dialog.close(); },
    updateStarting: () => { if (capture) stop('Capture stopped for the firmware or add-on update.'); },
  };
}
