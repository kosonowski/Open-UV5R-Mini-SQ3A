import { language } from './locale.js';
import { t } from './remote-locale.js';
import { diagnosticsTimeline } from './radio-diagnostics.js?v=rxdiag';

const number = new Intl.NumberFormat(language);
const frequency = new Intl.NumberFormat(language, { minimumFractionDigits: 3, maximumFractionDigits: 5 });
const edges = [
  [1, 'Squelch opened', 'Squelch closed'],
  [2, 'RX tone detected', 'RX tone lost'],
  [8, 'Noise above threshold', 'Noise below threshold'],
  [16, 'RSSI drop detected', 'RSSI drop cleared'],
  [32, 'Audio open', 'Audio muted'],
  [64, 'Early mute active', 'Early mute ended'],
  [128, 'RX held', 'RX ended'],
];

export function parseRxEvent(line) {
  const values = /^rxevent ([0-9a-f]{4}) ([0-9]{1,10}) ([0-9]{1,9}) ([0-9a-f]{2}) ([0-9]{1,3}) ([0-9]{1,3})$/i.exec(line);
  if (!values) return null;
  const [, seq, ms, freq, flags, rssi, noise] = values;
  if (Number(rssi) > 511 || Number(noise) > 127) return null;
  return { seq: parseInt(seq, 16), ms: Number(ms), freq: Number(freq), flags: parseInt(flags, 16), rssi: Number(rssi), noise: Number(noise) };
}

export function rxDiagnostics({ getLink, poll }) {
  const view = id => document.getElementById('rx-diag-' + id);
  const timeline = diagnosticsTimeline(view('log'), view('empty'));
  let run = null, supported = true, ready = false;

  function status(message, tone = 'idle') {
    const node = view('status'), text = t(message);
    if (node.textContent !== text) node.textContent = text;
    node.dataset.state = tone;
    view('start').disabled = !!run || !ready || !supported;
    view('stop').disabled = !run;
  }

  function record(event, capture) {
    const at = new Date(capture.started + event.ms).toISOString();
    const stamp = '+' + number.format(event.ms) + ' ms';
    const missing = (event.seq - capture.seq - 1 + 65536) % 65536;
    if (missing) timeline.add(t('RX log skipped {0} event(s).', number.format(missing)), at, stamp);
    const previous = capture.previous ?? 0;
    const descriptions = edges.filter(([bit]) => (previous ^ event.flags) & bit)
      .map(([bit, on, off]) => t(event.flags & bit ? on : off));
    const signal = event.rssi ? ' · ' + number.format(event.rssi / 2 - 160) + ' dBm' : '';
    timeline.add(frequency.format(event.freq / 100000) + ' MHz' + signal + ' · ' +
      (descriptions.length ? descriptions.join(' · ') : t('Receiver state changed')), at, stamp);
    capture.seq = event.seq;
    capture.previous = event.flags;
  }

  async function sample() {
    const capture = run;
    if (!capture || performance.now() < capture.next) return;
    capture.next = performance.now() + (capture.link.ble ? 900 : 450);
    try {
      const lines = await capture.link.cmd(capture.arm ? 'rxdiag start' : 'rxdiag read', 1800, capture.arm);
      if (run !== capture) return;
      if (lines.includes('rxdiag idle')) { stop('RX capture expired. Start a new capture.', { tone: 'warn' }); return; }
      if (!lines.includes('rxdiag 1')) { unsupported(); return; }
      capture.arm = false;
      status('Listening for RX events…', 'active');
      for (const line of lines) {
        const event = parseRxEvent(line);
        if (event) record(event, capture);
      }
    } catch (error) {
      if (run !== capture) return;
      if (error.message.startsWith('err') && capture.arm) unsupported();
      else stop('No RX diagnostics response. Check the connection and restart the capture.', { tone: 'warn' });
    }
  }

  function unsupported() {
    supported = false;
    stop('This firmware does not support RX diagnostics.', { tone: 'warn' });
  }

  function stop(message, { notify = false, tone = 'idle' } = {}) {
    const capture = run;
    run = null;
    status(message, tone);
    if (notify && capture && getLink() === capture.link)
      capture.link.cmd('rxdiag stop', 1000, false).catch(() => {});
  }

  view('start').onclick = () => {
    const link = getLink();
    if (!ready || !supported || !link || run) return;
    timeline.clear();
    run = { link, started: Date.now(), next: 0, arm: true, seq: 0, previous: null };
    status('Starting RX capture…', 'active');
    poll();
  };
  view('stop').onclick = () => stop('RX capture stopped.', { notify: true });
  status('Connect a radio to start.');
  return {
    running: () => !!run,
    sample,
    connected() { ready = supported = true; status('Ready to start RX capture.'); },
    disconnected() { ready = false; stop('Connect a radio to start.'); },
    shown(value) { if (!value && run) stop('RX capture stopped.', { notify: true }); },
    updateStarting() { if (run) stop('RX capture paused for the update.'); },
  };
}
