import { language } from './locale.js';
import { t } from './remote-locale.js';

const clock = new Intl.DateTimeFormat(language, { hour: '2-digit', minute: '2-digit', second: '2-digit' });
const number = new Intl.NumberFormat(language);
const maxRows = 300;

export function diagnosticsTimeline(list, empty) {
  let follow = 0;
  return {
    add(text, at = new Date().toISOString()) {
      const pin = list.hidden || list.scrollHeight - list.scrollTop - list.clientHeight < 24;
      const item = document.createElement('li');
      const time = document.createElement('time');
      time.dateTime = at;
      time.textContent = clock.format(new Date(at));
      const message = document.createElement('span');
      message.textContent = text;
      item.append(time, message);
      list.append(item);
      if (list.childElementCount > maxRows) list.firstElementChild.remove();
      empty.hidden = true;
      list.hidden = false;
      if (pin && !follow) follow = requestAnimationFrame(() => { follow = 0; list.scrollTop = list.scrollHeight; });
    },
    latest() { list.scrollTop = list.scrollHeight; },
    clear() {
      if (follow) cancelAnimationFrame(follow);
      follow = 0;
      list.replaceChildren();
      list.hidden = true;
      empty.hidden = false;
    },
  };
}

export function radioDiagnostics() {
  const view = id => document.getElementById('radio-trace-' + id);
  const timeline = diagnosticsTimeline(view('log'), view('empty'));
  const traffic = view('transfer');
  let trafficFrame = 0, totals = null, update = null;

  function add(text) {
    timeline.add(text);
    view('clear').disabled = false;
  }

  function showTraffic() {
    trafficFrame = 0;
    traffic.hidden = !(totals || update);
    if (totals) traffic.textContent = t('Programming · sent {0} B · received {1} B',
      number.format(totals.out), number.format(totals.in));
    else if (update) traffic.textContent = updateSummary();
  }

  const updateSummary = () => t('Update traffic · sent {0} B · radio responses {1}',
    number.format(update.out), number.format(update.replies));
  function finishUpdateTraffic() {
    if (update) add(updateSummary());
    update = null;
    showTraffic();
  }

  view('clear').onclick = () => {
    timeline.clear();
    view('empty').textContent = t('The log is empty. New activity will appear here.');
    view('clear').disabled = true;
  };

  return {
    connected: kind => add(t(kind === 'ble' ? 'Bluetooth connected' : 'Cable connected')),
    shown: () => timeline.latest(),
    disconnected: () => {
      if (update) finishUpdateTraffic();
      add(t('Radio disconnected'));
      totals = null;
      showTraffic();
    },
    failed: kind => add(t(kind === 'ble' ? 'Bluetooth connection failed' : 'Cable connection failed')),
    trace(event) {
      switch (event.type) {
        case 'command':
          if (update) finishUpdateTraffic();
          add(t(event.retry ? 'Computer → radio · retry {0}' : 'Computer → radio · {0}', event.op));
          break;
        case 'reply': {
          const key = { ok: 'Radio → computer · {0} · OK',
            timeout: 'No radio response · {0}', rejected: 'Radio rejected the command · {0}',
            error: 'Communication error · {0}' }[event.result];
          add(t(key, event.op) + (event.ms === undefined ? '' : ' · ' + number.format(event.ms) + ' ms'));
          break;
        }
        case 'update-data':
        case 'update-reply':
          update ??= { out: 0, replies: 0 };
          if (event.type === 'update-data') update.out += event.bytes;
          else update.replies++;
          if (!trafficFrame) trafficFrame = requestAnimationFrame(showTraffic);
          break;
        case 'program-start':
          totals = { in: 0, out: 0 };
          add(t('Channel programming link opened'));
          showTraffic();
          break;
        case 'program-data':
          if (!totals) return;
          totals[event.direction] += event.bytes;
          if (!trafficFrame) trafficFrame = requestAnimationFrame(showTraffic);
          break;
        case 'program-end':
          if (totals) add(t('Channel programming link closed · sent {0} B · received {1} B',
            number.format(totals.out), number.format(totals.in)));
          totals = null;
          showTraffic();
          break;
      }
    },
  };
}
