import { downloadFile } from './android-link.js?v=0217';
import { language } from './locale.js';
import { t } from './remote-locale.js?v=aprs-capture';
import { diagnosticsTimeline } from './radio-diagnostics.js';

const fields = ['syncs', 'words', 'frames', 'bad'];
const maxEntries = 300;
const sampleErrors = {
  unsupported: 'This firmware does not report APRS modem data.',
  malformed: 'The radio returned an unreadable APRS modem response.',
  modem: 'No usable response to the APRS modem query.',
  state: 'No usable response to the radio status query.',
};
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
  const timeline = diagnosticsTimeline(view('log'), view('empty'));
  let open = false, ready = false, automatic = true, supported = true;
  let capture = null, entries = [], dropped = 0, previous = null;
  let totals, next = 0, heard = 0, stateKey = '', lastError = '';

  function status(key, tone = 'idle') {
    if (stateKey !== key) {
      stateKey = key;
      view('status').textContent = t(key);
    }
    view('status').dataset.state = tone;
  }

  function controls() {
    view('controls').hidden = !supported && ready;
    view('start').disabled = !!capture || !ready || !supported;
    view('stop').disabled = !capture;
    view('mark').disabled = !capture;
    view('save').hidden = view('save').disabled = !entries.some(entry => entry.type === 'sample' || entry.type === 'error');
    view('results').hidden = !entries.length || (entries.length === 1 && entries[0].type === 'start');
  }

  function stop(reason, tone) {
    capture = null;
    controls();
    status(reason, tone);
  }

  function sampleSignal(radio) {
    const rssi = radio.rssiDbm === null || radio.direction === 'TX' ? '—' : number.format(radio.rssiDbm) + ' dBm';
    return !radio.direction ? rssi : t(radio.direction === 'TX'
      ? 'Transmitting' : radio.carrier ? 'Carrier · {0}' : 'Quiet · {0}', rssi);
  }

  function record(data) {
    entries.push(data);
    if (entries.length > maxEntries) {
      entries.shift();
      dropped++;
    }
    const summaries = {
      start: () => t('APRS capture started'),
      stop: () => t('APRS capture stopped'),
      pause: () => t('APRS capture paused while diagnostics is closed.'),
      resume: () => t('APRS capture resumed'),
      heard: () => t('Heard packet marked'),
      restart: () => t('The radio restarted during the capture'),
      error: () => t(sampleErrors[data.reason]),
      sample: () => {
        const { radio, active, mode, sinceStart: counts } = data;
        const freq = radio.frequencyMHz === null ? '—' : frequency.format(radio.frequencyMHz) + ' MHz';
        return t('{0} · {1} · {2} · sync {3} · FIFO {4} · AX.25 {5} · FCS errors {6}',
          freq + ' · M' + mode, sampleSignal(radio), t(active ? 'Listening' : 'Inactive'),
          ...fields.map(key => number.format(counts[key])));
      },
    };
    timeline.add(summaries[data.type](), data.at);
    controls();
  }

  function render(sample) {
    const { chip, mode, active, radio } = sample;
    view('chip').textContent = '0x' + chip;
    view('mode').textContent = 'M' + mode;
    view('modem').textContent = t(active ? 'Listening' : 'Inactive');
    view('freq').textContent = radio.frequencyMHz === null ? '—' : frequency.format(radio.frequencyMHz) + ' MHz';
    view('signal').textContent = sampleSignal(radio);
    view('time').textContent = time.format(new Date(sample.at));
    for (const key of fields) view(key).textContent = number.format(totals[key]);
    view('metrics').hidden = false;
  }

  function sampleError(reason) {
    if (lastError !== reason) {
      lastError = reason;
      record({ type: 'error', at: new Date().toISOString(), reason });
    }
    if (reason === 'unsupported') {
      supported = false;
      stop(sampleErrors[reason], 'warn');
    } else {
      status(sampleErrors[reason], 'warn');
    }
  }

  async function sample(link, canContinue) {
    const run = capture;
    if (!run || performance.now() < next) return;
    next = performance.now() + 1000;
    let stage = 'modem';
    try {
      const modem = readModem(await link.cmd('fsk', 1600, false));
      if (capture !== run) return;
      if (!modem) return sampleError('malformed');
      if (!canContinue()) return;
      stage = 'state';
      const radio = readState(await link.cmd('state', 1600, false));
      if (capture !== run) return;
      lastError = '';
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
      status(hint, modem.active ? 'active' : 'warn');
    } catch (error) {
      if (capture !== run) return;
      sampleError(stage === 'modem' && /^err (?:\?|unsupported)$/i.test(error.message) ? 'unsupported' : stage);
    }
  }

  function start(reset = true) {
    const link = getLink();
    if (!open || !ready || !supported || !link || capture) return;
    automatic = true;
    capture = {};
    next = 0;
    lastError = '';
    previous = null;
    if (reset) {
      entries = [];
      timeline.clear();
      dropped = heard = 0;
      totals = Object.fromEntries(fields.map(key => [key, 0]));
      view('metrics').hidden = true;
      view('marks').textContent = number.format(heard);
      record({ type: 'start', at: new Date().toISOString(), transport: link.ble ? 'ble' : 'cable' });
    } else record({ type: 'resume', at: new Date().toISOString() });
    controls();
    status('Reading APRS diagnostics…', 'active');
    poll();
  }
  view('start').onclick = () => start();
  view('stop').onclick = () => {
    automatic = false;
    record({ type: 'stop', at: new Date().toISOString() });
    stop('APRS capture stopped');
  };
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
  controls();
  status('Connect a radio to start.');
  return {
    running: () => !!capture,
    sample,
    connected: () => {
      ready = supported = true;
      if (open && automatic) start();
      else status('Ready to start APRS capture.');
      controls();
    },
    disconnected: () => {
      ready = false;
      stop('The radio disconnected. Reconnect to start a new capture.');
    },
    shown: on => {
      open = on;
      if (on && automatic && supported) start(!entries.length);
      else if (!on && capture) {
        record({ type: 'pause', at: new Date().toISOString() });
        stop('APRS capture paused while diagnostics is closed.');
      }
    },
    updateStarting: () => {
      if (capture) {
        stop('Capture stopped for the firmware or add-on update.');
        automatic = false;
      }
    },
  };
}
