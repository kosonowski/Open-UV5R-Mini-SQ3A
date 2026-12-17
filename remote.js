// remote.html: the link to the radio, the Apps tab (apps.js) and the remote control. lib/remote.js does the protocol.
import { SerialRemote, BleRemote, parseScreen, Picture } from './lib/remote.js';
import { androidProgrammer, attachAndroidRadio, AndroidRadioLink, androidAction } from './lib/android-link.js?v=0217';
import { Player } from './lib/audio.js';
// The other workspace modules share this exact URL and its radio session.
import { addonsShown, awaitingRestart, cancelRestart, connected, disconnected, refreshVisibleAddons, transferLocked, updating, useRadioBusy } from './apps.js';
import * as tools from './tools.js?v=multiwatch';
import * as cps from './cps.js?v=cable-presence';
import * as make from './make.js?v=shared-updates';
import * as sources from './sources.js?v=shared-updates';
import { asApp, phone } from './lib/pwa.js';
import { language } from './lib/locale.js';
import { initRemoteLocale, t } from './lib/remote-locale.js?v=aprs-capture';
import { TransferMessage, transferProblem } from './lib/transfer-locale.js';
import { aprsDiagnostics } from './lib/aprs-diagnostics.js?v=aprs-capture';
import { radioDiagnostics } from './lib/radio-diagnostics.js?v=rxdiag';
import { rxDiagnostics } from './lib/rx-diagnostics.js?v=diagnostics-layout';
import { projectViews } from './lib/site.js';
import { readConf, readSection, putSetting } from './lib/settings.js';
import { probeCable, cableIdentity } from './lib/radio-presence.js';

initRemoteLocale();
cps.start();

const $ = id => document.getElementById(id);
const get = k => { try { return localStorage.getItem(k); } catch { return null; } };
const set = (k, v) => { try { localStorage.setItem(k, v); } catch { /* private window */ } };
const importModeKey = 'cps.connect-import';
const importMode = $('cps-connect-mode');
const importDialog = $('cps-connect-dialog');
const cableDialog = $('cable-verify');
// Leave a gap longer than the radio's five-second serial activity window.
const CABLE_PROBE_INTERVAL = 6500;
let cableProbeAt = 0;
let cableCandidate = null;
let lastCable = null;

const importNotice = $('cps-connect-state');
const importProgress = $('cps-connect-progress');
const importTitle = $('cps-import-title');
const importDetails = $('cps-connect-msg');
const importPercent = $('cps-import-percent');
const importClose = $('cps-import-close');
const importLive = $('cps-import-live');
const percent = new Intl.NumberFormat(language, { style: 'percent' });
const importStages = {
  channels: 'Reading channels…',
  vfo: 'Reading VFO frequencies…',
  settings: 'Reading radio settings…',
  dtmf: 'Reading DTMF settings…',
  zones: 'Reading zones…',
};
let importHideTimer;
const savedImportMode = get(importModeKey);
importMode.value = ['auto', 'manual'].includes(savedImportMode) ? savedImportMode : 'ask';
importMode.addEventListener('change', () => set(importModeKey, importMode.value));
let link = null, timer = null, polling = false, connecting = false;
const aprs = aprsDiagnostics({ getLink: () => link, poll });
const radioTrace = radioDiagnostics();
const rxTrace = rxDiagnostics({ getLink: () => link, poll });
let want = null;
let nativeConnecting = false, writingPosition = false;
let pic = null, noPic = false, stateAt = 0, stream = false, streamAt = 0, seq = -1, dirty = false, noStream = false;   // noPic: the radio's firmware only knows the text screen

function connectionChoices(open) {
  const row = $('link-row');
  const returnFocus = !open && document.body.classList.contains('choosing') && row.contains(document.activeElement);
  document.body.classList.toggle('choosing', open);
  $('b-one').setAttribute('aria-expanded', String(open));
  if (open) row.querySelector('button:not([hidden]):not(:disabled)')?.focus({ preventScroll: true });
  else if (returnFocus) $('b-one').focus({ preventScroll: true });
}

// the compact top bar: the state of the link and one button, Connect or Disconnect
function connBar() {
  $('conn').textContent = link ? t(link.ble ? "Connected via Bluetooth" : "Radio connected by cable")
    : t(cableDialog.open ? "Confirm the radio" : want?.kind === 'cable' ? "No connection to the radio"
      : want || nativeConnecting ? "Reconnecting…" : "Not connected");
  $('conn').classList.toggle('on', !!link);
  $('b-one').textContent = t(link ? "Disconnect" : want || nativeConnecting ? "Cancel" : "Connect");
  $('a-off').textContent = t(link ? "Waiting for version details…" : "Connect the radio");
  $('b-one').classList.toggle('primary', !link && !want);
  if (link || want || nativeConnecting) connectionChoices(false);
}
function msg(t, kind = '') { $('rmsg').textContent = t; $('rmsg').className = 'msg ' + kind; connBar(); }
function log(t) { const l = $('rlog'); l.textContent += t + '\n'; if (l.textContent.length > 20000) l.textContent = l.textContent.slice(-15000); l.scrollTop = l.scrollHeight; }

// the screen: the radio's text shadow (21 columns of 6 px, rows by pixel), drawn at 2x like its 5x7 font
function draw(rows) {
  const c = $('lcd'), g = c.getContext('2d');
  if (c.width !== 256) c.width = c.height = 256;
  const css = getComputedStyle(document.documentElement);
  g.fillStyle = '#05080a'; g.fillRect(0, 0, c.width, c.height);
  g.fillStyle = css.getPropertyValue('--lcd-ink').trim() || '#c8e0bb';
  g.font = 'bold 15px ' + (css.getPropertyValue('--f-mono').trim() || 'monospace');
  g.textBaseline = 'top';
  for (const r of rows) for (let i = 0; i < r.text.length; i++) if (r.text[i] !== ' ') g.fillText(r.text[i], i * 12 + 1, r.y * 2);
}

// the radio sends what changed by itself (!pic s), which costs it far less than answering the whole time; older builds
// only answer (!pic)
function gotPic(l) {
  if (!pic) return;
  const n = parseInt(l[0], 16);
  if (seq >= 0 && n !== (seq + 1 & 15)) streamAt = -1e9;   // one went missing: all of it again
  seq = n;
  if (!pic.feed([l.slice(1)]) || dirty) return;
  dirty = true;
  requestAnimationFrame(() => { dirty = false; if (pic) pic.draw($('lcd')); });
}
async function keepStream() {
  const now = performance.now();
  if (stream && now - streamAt < 2000) return true;
  const again = !stream || streamAt < 0;
  if (!pic) pic = new Picture();
  seq = -1;
  const l = await link.cmd(again ? 'pic s 1' : 'pic s');
  if (!l.some(x => x.startsWith('stream'))) { noStream = true; pic = null; return false; }
  stream = true; streamAt = now;
  return true;
}
async function stopStream() {
  if (!stream) return;
  stream = false; pic = null;
  try { await link?.cmd('pic 0'); } catch { /* it stops by itself */ }
}

async function poll() {
  if (!link || polling || updating() || transferLocked() || radioBusy()) return active || Promise.resolve();
  polling = true;
  active = pollBody().finally(() => { polling = false; active = null; });
  return active;
}
async function checkCable(radio) {
  const current = await probeCable(radio, { retry: true });
  if (radio.radioId !== current.id) throw new TransferMessage(t("The radio on this cable has changed."));
}

async function verifyCableTarget(radio) {
  if (link !== radio) throw new TransferMessage(t("the radio went away"));
  if (!(radio instanceof SerialRemote)) return;
  try { await checkCable(radio); }
  catch (error) {
    setTimeout(() => cableLost(radio), 0);
    throw error;
  }
  if (link !== radio) throw new TransferMessage(t("the radio went away"));
}

function cableLost(radio) {
  if (link !== radio || want || awaitingRestart(radio)) return;
  void recover('cable', radio.port, t("The cable is connected to the computer. Waiting for the radio…"),
    { resume: true, expected: radio.radioId });
}

async function pollBody() {
  if (!document.hidden && link instanceof SerialRemote && performance.now() - cableProbeAt >= CABLE_PROBE_INTERVAL) {
    const radio = link;
    cableProbeAt = performance.now();
    try { await checkCable(radio); }
    catch {
      cableLost(radio);
      return;
    }
  }
  if (!link || document.hidden) { await stopStream(); return; }
  if (!$('p-diagnostics').hidden) {
    await stopStream();
    const l = link;
    const available = () => link === l && !updating() && !transferLocked() && !radioBusy();
    if (l && available() && rxTrace.running()) await rxTrace.sample();
    if (l && available() && aprs.running()) await aprs.sample(l, available);
    return;
  }
  if ($('p-remote').hidden) { await stopStream(); return; }
  try {
    if (!$('live').checked) await stopStream();
    if ($('live').checked && !noStream && await keepStream()) { /* it comes by itself */ }
    else if ($('live').checked && !noPic) {
      try {
        for (let i = 0, more = true; more && link && !updating() && i < 60; i++) {
          const l = await link.cmd(pic ? 'pic' : 'pic 1');
          more = l[l.length - 1] === 'more';
          if (!pic && l.length > 1) pic = new Picture();     // the first answer only starts it
          if (pic && pic.feed(l)) pic.draw($('lcd'));
        }
      } catch (e) {
        if (!e.message.startsWith('err')) throw e;
        noPic = true;
        log('# this firmware sends the screen as text only');
      }
    } else if ($('live').checked) draw(parseScreen(await link.cmd('screen')));
    else pic = null;
    if (link && performance.now() - stateAt > 1000) {
      stateAt = performance.now();
      $('state').textContent = (await link.cmd('state')).join(' ');
    }
  } catch (e) { pic = null; stream = false; if (link) msg(t("No reply. Check the radio is on its main screen."), 'bad'); }
}

// The CPS (cps.js, Tools) works on the page's one connection: it borrows the cable's raw bytes while it reads or writes
// the radio's memory (src/app/program.c). While it has the cable nothing else sends: no polling, no Listen, and the
// keys and the apps' buttons are held off (body.cps-link in style.css). release() puts all of that back, after an error
// or a cancel too.
let cpsRaw = null, cpsHeard = false, active = null;
const radioBusy = () => writingPosition || cps.busy() || !!cpsRaw || tools.busy();
useRadioBusy(radioBusy);
function preventReload(event) { event.preventDefault(); event.returnValue = ''; }
async function pauseCps() {
  if (!link) throw new TransferMessage(t("Connect at the top to read or write the radio."));
  if (cpsRaw) throw new TransferMessage(t("The CPS already has the cable."));
  if (updating() || transferLocked() || tools.busy()) throw new TransferMessage(t("Wait for the app or system update to finish."));
  const l = link;
  document.body.classList.add('cps-link');
  window.addEventListener('beforeunload', preventReload);
  clearInterval(timer); timer = null;
  await active;                                // a poll that was already on its way
  await tools.settingsIdle();                  // the settings catalogue uses several consecutive commands
  await l.busy;                                // and a settings or app command
  await stopStream();
  await verifyCableTarget(l);
  cpsHeard = !!player;
  if (cpsHeard) { listenOff(); try { await l.cmd('audio 0'); } catch { /* it stops by itself */ } }
  if (link !== l) throw new TransferMessage(t("the radio went away"));
  return l;
}
async function lendCps(l) {
  if (l !== link) throw new TransferMessage(t("the radio went away"));
  const raw = l.lend();
  cpsRaw = raw;
  await new Promise(r => setTimeout(r, 60));   // what was still on its way from the line protocol
  await raw.read(0);
  return raw;
}
async function cpsBorrow() { return lendCps(await pauseCps()); }

async function recheckCpsTarget(raw) {
  const radio = raw.link;
  if (!(radio instanceof SerialRemote)) return raw;
  raw.release();
  cpsRaw = null;
  await verifyCableTarget(radio);
  return lendCps(radio);
}

async function portableSession(run) {
  let awake;
  try {
    const radio = await pauseCps();
    try { awake = await navigator.wakeLock?.request('screen'); } catch { /* not available */ }
    const rawSession = async fn => {
      const raw = await lendCps(radio);
      try { return await fn(raw); }
      finally {
        await new Promise(resolve => setTimeout(resolve, 300));
        raw.release();
        if (cpsRaw === raw) cpsRaw = null;
      }
    };
    return await run(radio, rawSession);
  } finally {
    try { await awake?.release(); } catch { /* released by the browser */ }
    await cpsRelease();
  }
}

async function cpsRelease() {
  window.removeEventListener('beforeunload', preventReload);
  if (cpsRaw) { try { cpsRaw.release(); } catch { /* */ } cpsRaw = null; }
  document.body.classList.remove('cps-link');
  if (cpsHeard) { cpsHeard = false; if (link) $('b-listen').click(); }
  tools.resumeSettings();
  void refreshVisibleAddons();
  if (link && !timer) { timer = setInterval(poll, link.ble ? 1000 : 200); poll(); }
}
// what cps.js asks of the page; it has no link of its own
cps.usePort({
  state: () => (!link ? 'none' : link.ble ? 'bluetooth' : 'cable'), borrow: cpsBorrow, release: cpsRelease, portable: portableSession,
  restart: async radio => {
    await restarted(radio, false);
    return link?.changedCableTarget && !link.confirmedRestart ? null : link;
  },
  verifyTarget: verifyCableTarget, recheckWrite: recheckCpsTarget,
  progress: cpsProgress,
});

function hideImport() {
  clearTimeout(importHideTimer);
  if (importNotice.contains(document.activeElement)) $('b-one').focus({ preventScroll: true });
  importNotice.hidden = true;
  importLive.textContent = '';
}

function showImport(phase, title, detail) {
  clearTimeout(importHideTimer);
  const reading = phase === 'reading';
  importTitle.textContent = title;
  importDetails.textContent = detail;
  importPercent.hidden = importProgress.hidden = !reading;
  importClose.hidden = reading;
  importNotice.dataset.phase = phase;
  importNotice.hidden = false;
  importLive.textContent = `${title}. ${detail}`;
  if (phase === 'good') importHideTimer = setTimeout(hideImport, 3500);
}

function cpsProgress(operation, phase, detail = '', fraction = 0) {
  const write = operation === 'write';
  const title = phase === 'reading' ? (write ? t('Writing radio data') : t('Downloading radio data'))
    : phase === 'good' ? (write ? t('Radio data saved') : t('Download complete'))
      : (write ? t('Radio write failed') : t('Download failed'));
  if (phase === 'idle') { hideImport(); return; }
  importProgress.value = fraction;
  importPercent.textContent = percent.format(Math.floor(fraction * 100) / 100);
  const text = detail || t(write ? 'Keeping the radio connected during the write…' : 'Preparing the data transfer…');
  if (importNotice.hidden || importNotice.dataset.phase !== phase || importTitle.textContent !== title)
    showImport(phase, title, text);
  else if (importDetails.textContent !== text) {
    importDetails.textContent = text;
    importLive.textContent = text;
  }
}

importClose.addEventListener('click', hideImport);
document.addEventListener('radio-update-start', hideImport);
document.addEventListener('radio-update-start', aprs.updateStarting);
document.addEventListener('radio-update-start', rxTrace.updateStarting);

async function importOnConnect(l) {
  if (androidProgrammer && location.hash === '#updates') return;
  if (importMode.value === 'manual') return;
  if (importMode.value === 'ask') {
    const always = $('cps-connect-always');
    always.checked = false;
    importDialog.returnValue = '';
    await new Promise(resolve => {
      importDialog.addEventListener('close', resolve, { once: true });
      importDialog.showModal();
    });
    if (link !== l || importDialog.returnValue !== 'read') return;
    if (always.checked) {
      importMode.value = 'auto';
      set(importModeKey, importMode.value);
    }
  }
  importProgress.value = 0;
  importPercent.textContent = percent.format(0);
  showImport('reading', t("Downloading radio data"), t("Preparing the data transfer…"));
  let result;
  try {
    await cps.readOnConnect((text, kind) => { result = { text, kind }; }, (p, area) => {
      if (link !== l) return;
      importProgress.value = p;
      importPercent.textContent = percent.format(Math.floor(p * 100) / 100);
      const detail = t(p === 1 ? "Preparing the downloaded data…" : importStages[area]);
      if (detail && detail !== importDetails.textContent) {
        importDetails.textContent = detail;
        importLive.textContent = detail;
      }
    });
  } catch (e) {
    result = { text: transferProblem(e, 'Could not read the radio data. Check the connection and try again.'), kind: 'bad' };
  }
  if (link !== l) return;
  const success = result?.kind === 'good';
  if (importDialog.open) importDialog.close();
  showImport(success ? 'good' : 'bad', t(success ? "Download complete" : "Download failed"),
    result?.text ?? t("Could not read the radio data. Check the connection and try again."));
}

async function finishConnection(l, afterUpdate = false) {
  try { await connected(l, restarted, afterUpdate ? null : () => importOnConnect(l)); }
  finally {
    if (link === l) {
      aprs.connected();
      rxTrace.connected();
      if (!timer) timer = setInterval(poll, l.ble ? 1000 : 200);
      poll();
      make.linkChanged();
      sources.render();
      tools.connected(l);
    }
  }
}

async function confirmCableTarget(identity, afterUpdate) {
  const different = identity === 'different';
  $('cable-verify-title').textContent = t(different ? "Another radio was detected" : "Confirm the radio on the cable");
  $('cable-verify-text').textContent = t(different
    ? "This radio has a different identifier. Connect to it? Read its data before writing the previous radio’s working copy."
    : afterUpdate ? "Is the cable still connected to the radio that just restarted? Confirm to read the result."
      : "The firmware does not provide an identifier that can confirm this is the same radio. Connect to the device on the cable?");
  $('cable-verify-cancel').textContent = t("Cancel");
  $('cable-verify-connect').textContent = t("Connect");
  cableDialog.returnValue = '';
  const closed = new Promise(resolve => cableDialog.addEventListener('close', resolve, { once: true }));
  cableDialog.showModal();
  connBar();
  await closed;
  return cableDialog.returnValue === 'connect';
}

async function connect(kind, port = null, recovery = null) {   // a remembered cable port or Bluetooth device skips the picker
  if (connecting) return false;               // a second click while the first still waits for the radio
  connecting = true;
  $('b-cable').disabled = $('b-ble').disabled = true;
  let l = null;
  let chosen = port;
  let confirmed = false;
  try {
    if (kind === 'ble' && !navigator.bluetooth) throw new TransferMessage(t("this browser has no Web Bluetooth"));
    if (kind === 'cable' && !navigator.serial) throw new TransferMessage(t("this browser has no Web Serial"));
    if (kind === 'ble' && !port) {
      msg(t("Choose the radio. For a first connection, open BT Pairing on the radio."));
      chosen = await BleRemote.choose();
    }
    if (link || (want && !port)) await disconnect();
    l = kind === 'ble' ? new BleRemote() : new SerialRemote();
    l.onTrace = radioTrace.trace;
    if (kind === 'ble') {
      if (!port) msg(t("Connecting to the radio via Bluetooth…"));
      await l.open(chosen, () => { if (!port) msg(t("If Windows or your phone asks for a PIN, enter the code shown on the radio.")); }, !!port);
    } else {
      await l.open(port);
      cableCandidate = l;
    }
    let pong;
    if (kind === 'cable') {
      let found = await probeCable(l, { timeout: 1250, retry: true });
      const reconnect = recovery?.kind === 'cable' || lastCable;
      const expected = recovery ? recovery.expected : lastCable?.id;
      const currentAttempt = () => cableCandidate === l && (!recovery || want === recovery);
      if (reconnect && cableIdentity(expected, found.id) !== 'same') {
        while (currentAttempt()) {
          confirmed = await confirmCableTarget(cableIdentity(expected, found.id), recovery?.afterUpdate);
          if (!currentAttempt()) break;
          if (!confirmed) {
            if (recovery && want === recovery) want = null;
            if (recovery?.afterUpdate) cancelRestart();
            set('last', '');
            await l.close();
            msg(t("Not connected"));
            return false;
          }
          const checked = await probeCable(l, { timeout: 1250, retry: true });
          if (checked.id === found.id) { found = checked; break; }
          found = checked;
        }
      }
      if (!currentAttempt() || (recovery && !confirmed && performance.now() >= recovery.until)) {
        await l.close();
        return false;
      }
      if (confirmed) {
        l.changedCableTarget = true;
        // A confirmed legacy connection can read back the result. A different radio cannot verify it.
        l.confirmedRestart = recovery?.afterUpdate && cableIdentity(expected, found.id) !== 'different';
        if (!l.confirmedRestart) cancelRestart();
        cps.requireTargetRead();
      }
      l.radioId = found.id;
      lastCable = { id: found.id };
      cableProbeAt = performance.now();
      pong = found.pong;
    } else {
      const lines = await l.cmd('ping', port ? 3000 : 10000);
      pong = lines[0] || 'radio';
    }
    if (recovery && (want !== recovery || !confirmed && performance.now() >= recovery.until)) {
      await l.close();
      return false;
    }
    link = l;
    radioTrace.connected(kind);
    if (kind === 'ble') {
      l.onClosed = () => { if (link === l && !awaitingRestart(l)) lost(l.dev); };
      keepAwake();
    }
    set('last', JSON.stringify(kind === 'ble' ? { kind, id: l.dev.id } : { kind, id: l.radioId, usb: l.port.getInfo?.() }));
    const status = l.changedCableTarget ? t("Radio connected. Read its data before writing from the working copy.")
      : recovery?.resume ? t("Reconnected to the same radio.") : t("Connected: ") + pong;
    msg(status, l.changedCableTarget || recovery?.resume ? 'good' : 'good radio-greeting');
    log('> ping  ' + pong);
    $('b-off').disabled = false;
    $('b-listen').disabled = false;
    document.body.classList.add('linked');
    document.documentElement.classList.add('linked-app');
    pic = null; noPic = noStream = stream = false; stateAt = 0;
    cps.linkChanged();
    if (kind === 'cable' && !timer) timer = setInterval(poll, 200);
    finishConnection(l, recovery?.afterUpdate || recovery?.resume || l.changedCableTarget).catch(e => {
      if (link === l) msg(transferProblem(e, 'Could not read the radio data. Check the connection and try again.'), 'bad');
    });
  } catch (e) {
    if (l) { await l.close(); radioTrace.failed(kind); }
    if (!port) {
      const bleProblems = {
        link: 'Could not open the Bluetooth link. Disconnect the other phone or computer and try again.',
        service: 'This device does not offer the radio control service.',
        pairing: 'Bluetooth security setup failed. Open Bluetooth pairing on the radio and enter its PIN if asked.',
        radio: 'Bluetooth connected but the radio did not respond. Close any Bluetooth app open on the radio and try again.',
      };
      const problem = kind === 'ble' && l ? t(bleProblems[l.stage]) : e.message === 'no reply'
        ? t("no answer. Turn the radio on and check the cable.")
        : transferProblem(e, 'Could not connect to the radio. Check its connection and try again.');
      if (kind === 'ble' && l) console.warn('[SQ3A] Bluetooth', l.stage, e);
      msg(t("Not connected: ") + problem, 'bad');
    }
  } finally {
    if (cableCandidate === l) cableCandidate = null;
    connecting = false;
    $('b-cable').disabled = $('b-ble').disabled = false;
  }
  return !!link;
}
// Reuse the device the page already opened, then wait for its monitor to respond.
async function recover(kind, device, why, { afterUpdate = false, resume = false, expected = null, timeout = Infinity } = {}) {
  if (want) return;
  const recovery = { kind, device, afterUpdate, resume, expected, until: performance.now() + timeout, wake: null };
  want = recovery;
  try {
    await disconnect(true);
    if (want !== recovery) return;
    msg(why);
    for (let wait = 500; want === recovery && performance.now() < recovery.until; wait = Math.min(wait * 2, 5000)) {
      await new Promise(resolve => {
        const timer = setTimeout(() => recovery.wake(), Math.min(wait, recovery.until - performance.now()));
        recovery.wake = () => { clearTimeout(timer); recovery.wake = null; resolve(); };
      });
      if (want !== recovery || link || performance.now() >= recovery.until || kind === 'cable' && device.connected === false) break;
      if (!connecting && await connect(kind, device, recovery)) break;
    }
  } finally {
    if (want === recovery) {
      want = null;
      if (!link && afterUpdate) msg(t("No answer. Connect again when it shows its main screen."));
      else connBar();
    }
  }
}
const lost = (device, why = t("The radio is out of reach. Looking for it…")) => recover('ble', device, why);
document.addEventListener('visibilitychange', () => {
  if (document.hidden) return;
  want?.wake?.();
  cableProbeAt = -CABLE_PROBE_INTERVAL;
  keepAwake();
  void poll();
});

// the phone's own screen stays on while the remote control is open, if asked for; a lock keeps the page from being put to sleep
let screenLock = null, held = false;
async function keepAwake() {
  if (link && !held && navigator.locks) {
    held = true;
    navigator.locks.request('radio-link-' + Math.random(), () => new Promise(r => {
      const t = setInterval(() => { if (!link && !want) { clearInterval(t); r(); } }, 2000);
    })).catch(() => {}).finally(() => { held = false; });
  }
  try {
    if (!$('awake').checked || !link) { await screenLock?.release(); screenLock = null; }
    else if (!document.hidden) screenLock = await navigator.wakeLock.request('screen');
  } catch { /* not now */ }
}
$('awake-row').hidden = !navigator.wakeLock;
$('awake').checked = get('awake') === '1';
$('awake').addEventListener('change', () => { set('awake', $('awake').checked ? '1' : '0'); keepAwake(); });
// the state, log and command box are the side column on a computer; on a phone they are a sheet that starts closed
const narrow = matchMedia('(max-width: 44rem)'), adv = $('adv');
const setAdv = () => { adv.open = !narrow.matches; };
setAdv();
narrow.addEventListener?.('change', setAdv);

// the radio restarts after a change: by cable, the same port again once it answers
async function restarted(old, system) {
  if (link && link !== old) return;
  if (old instanceof AndroidRadioLink) {
    clearInterval(timer); timer = null;
    await active;
    msg(t("Waiting for the radio…"));
    for (const end = performance.now() + (system ? 120000 : 30000); link === old && performance.now() < end;) {
      await new Promise(resolve => setTimeout(resolve, 3000));
      if (link !== old) return;
      try { await old.cmd('ping', 1500); } catch { continue; }
      disconnected();
      await finishConnection(old, true);
      return;
    }
    if (link === old) msg(t("No answer. Connect again when it shows its main screen."));
    return;
  }
  await recover(old.ble ? 'ble' : 'cable', old.ble ? old.dev : old.port, t("The radio is restarting…"), {
    afterUpdate: true, expected: old.radioId, timeout: system ? 120000 : 40000,
  });
}
async function disconnect(gone) {
  if (gone !== true) {
    const recovery = want;
    want = null;
    recovery?.wake?.();
    cancelRestart();
  }
  clearInterval(timer); timer = null;
  if (cableDialog.open) cableDialog.close('cancel');
  window.removeEventListener('beforeunload', preventReload);
  if (cpsRaw) { try { cpsRaw.release(); } catch { /* */ } cpsRaw = null; }
  cpsHeard = false;
  document.body.classList.remove('cps-link');
  const l = link; link = null;
  if (l) radioTrace.disconnected();
  aprs.disconnected();
  rxTrace.disconnected();
  importDialog.close();
  if (!importNotice.hidden && importNotice.dataset.phase === 'reading') {
    showImport('bad', t("Download interrupted"), t("The radio disconnected before the download finished."));
  } else hideImport();
  disconnected();
  make.linkChanged();
  sources.render();
  tools.disconnected();
  cps.linkChanged();
  if (l) await l.close(gone === true);
  keepAwake();
  $('b-off').disabled = true;
  listenOff();
  $('b-listen').disabled = true;
  document.body.classList.remove('linked');
  document.documentElement.classList.remove('linked-app');
  msg(t("Disconnected."));
}
// Listen: the radio sends what it hears (app/audiolink.h), the page plays it
let player = null;
function listenOff() {
  player?.stop(); player = null;
  if (link) link.onAudio = null;
  $('b-listen').textContent = t("Listen");
}
$('b-listen').addEventListener('click', async () => {
  if (!link || cpsRaw || updating() || transferLocked()) return;
  if (player) { listenOff(); link.cmd('audio 0').catch(() => {}); return; }
  player = new Player();
  player.start();
  const p = player;
  link.onAudio = l => p.feed(l);
  $('b-listen').textContent = t("Stop");
  try {
    const r = await link.cmd('audio 1');
    if (!/1/.test(r.join(' '))) throw new TransferMessage(t("no AUDIO LINK in this build"));
  } catch (e) { listenOff(); msg(t("Listen: ") + transferProblem(e, 'The radio did not respond. Check its power and connection.'), 'bad'); }
});
$('b-cable').addEventListener('click', () => { connectionChoices(false); if (androidProgrammer) androidAction('usb'); else connect('cable'); });
$('b-ble').addEventListener('click', () => { connectionChoices(false); if (androidProgrammer) androidAction('ble'); else connect('ble'); });
// The connection menu also controls how the programmer reads the radio after connecting.
$('b-one').addEventListener('click', () => {
  if (nativeConnecting && !transferLocked() && !updating()) { androidAction('disconnect'); return; }
  if (want && !link) {
    set('last', '');
    disconnect();
    return;
  }
  if (connecting || updating() || transferLocked() || radioBusy()) return;
  if (link) { set('last', ''); disconnect(); return; }
  if ($('link-row').hidden) return;
  if (document.body.classList.contains('choosing')) { connectionChoices(false); return; }
  connectionChoices(true);
});
for (const id of ['b-off', 'b-off2']) $(id).addEventListener('click', () => {
  if (radioBusy() || updating() || transferLocked()) return;
  set('last', ''); disconnect();
});

// keypad: the radio's keys, named as the monitor's !key takes them
const KEYS = [['MENU', 'MENU'], ['UP', '▲'], ['DOWN', '▼'], ['EXIT', 'EXIT'],
  ['1', '1'], ['2', '2'], ['3', '3'], ['VM', 'V/M'], ['4', '4'], ['5', '5'], ['6', '6'], ['AB', 'A/B'],
  ['7', '7'], ['8', '8'], ['9', '9'], ['EQ', '='], ['*', '*'], ['0', '0'], ['#', '#'], ['LAMP', 'LAMP']];
const LETTERS = { 1: '. , ?', 2: 'ABC', 3: 'DEF', 4: 'GHI', 5: 'JKL', 6: 'MNO', 7: 'PQRS', 8: 'TUV', 9: 'WXYZ', 0: t("space") };   // src/ui/textentry.c
for (const [k, label] of KEYS) {
  const b = document.createElement('button');
  b.type = 'button'; b.textContent = label;
  if (LETTERS[k]) { const s = document.createElement('small'); s.textContent = LETTERS[k]; b.append(s); }
  let down = 0;
  const press = ms => {
    if (!link) return msg(t("Connect first."), 'bad');
    if (radioBusy() || updating() || transferLocked()) return;
    link.cmd(`key ${k} ${ms}`).then(() => stream || setTimeout(poll, ms + 150))
      .catch(e => msg(transferProblem(e, 'The radio did not respond. Check its power and connection.'), 'bad'));
  };
  b.addEventListener('pointerdown', () => { down = performance.now(); });
  b.addEventListener('pointerup', () => { if (down) press(performance.now() - down > 500 ? 800 : 70); down = 0; });
  b.addEventListener('pointerleave', () => { down = 0; });
  b.addEventListener('contextmenu', e => { e.preventDefault(); if (e.pointerType !== 'touch') press(800); });   // a finger's hold ends in pointerup
  $('keypad').append(b);
}

$('cmd-form').addEventListener('submit', async e => {
  e.preventDefault();
  const c = $('cmd').value.trim().replace(/^!/, '');
  if (!c || !link || radioBusy() || updating() || transferLocked()) return;
  log('> ' + c);
  try { (await link.cmd(c, 5000)).forEach(l => log('  ' + l)); log('  ok'); }
  catch (err) { log('  ' + err.message); }
});
draw([]);

// only what this browser can do
$('b-cable').hidden = !navigator.serial && !!navigator.bluetooth;
$('b-ble').hidden = !navigator.bluetooth && !!navigator.serial;
if (androidProgrammer) {
  $('b-cable').hidden = $('b-ble').hidden = false;
  const actions = $('android-actions');
  actions.hidden = false;
  for (const [action, pl, en] of [
    ['gps', 'Przekaż pozycję GPS do radia', 'Send GPS position to the radio'],
    ['apk-update', 'Sprawdź aktualizację APK', 'Check for Android updates'],
    ['pairing-help', 'Pomoc przy parowaniu', 'Pairing help'],
  ]) {
    const button = document.createElement('button');
    button.type = 'button';
    button.textContent = language === 'pl' ? pl : en;
    button.addEventListener('click', () => {
      if (radioBusy() || updating() || transferLocked()) return;
      if (action === 'gps' && !link) { msg(t('Connect first.'), 'bad'); return; }
      androidAction(action);
    });
    actions.append(button);
  }
} else if (!navigator.serial && !navigator.bluetooth) {
  $('link-row').hidden = true;
  $('b-one').disabled = true;
  msg(t("This browser cannot talk to a radio. Use Chrome or Edge on a computer, or Chrome on an Android phone."));
}
if (!navigator.serial || phone) {       // a phone: Bluetooth first
  $('b-ble').classList.add('primary');
  $('b-cable').classList.remove('primary');
  $('b-ble').after($('b-cable'));
}

// The URL selects a workspace view; all views use the same radio connection.
const FIRST = asApp() || phone ? 'remote' : 'apps';   // a phone is for the remote control
const TABS = { updates: t("Updates"), apps: t("Add-ons"), remote: t("Remote control"), diagnostics: t("Diagnostics"), tools: t("Tools"), make: t("Make an app") };
const frame = $('project-frame');
const projectUrl = file => new URL(file, new URL('.', location.href));
const projectByPath = new Map(Object.entries(projectViews).map(([id, [file]]) => [projectUrl(file).pathname, id]));
projectByPath.set(projectUrl('wiki/en/index.html').pathname, 'wiki');
const installerUrl = projectUrl(projectViews.flash[0]);
installerUrl.searchParams.set('lang', language);
const requestedRelease = new URLSearchParams(location.search).get('version');
if (requestedRelease) installerUrl.searchParams.set('version', requestedRelease);
$('project-install-link').href = installerUrl.href;
$('theme').addEventListener('change', syncFrameTheme);
function syncFrameTheme() {
  if (frame.contentDocument) frame.contentWindow.SQ3A_THEME?.apply(document.documentElement.dataset.theme, false);
}

frame.addEventListener('load', () => {
  const doc = frame.contentDocument;
  if (!doc) return;
  doc.documentElement.classList.add('workspace-frame');
  syncFrameTheme();
  doc.addEventListener('click', navigateProjectLink);
});

function navigateProjectLink(event) {
  const a = event.target.closest('a[href]');
  if (event.defaultPrevented || event.button || event.shiftKey || event.ctrlKey || event.altKey || event.metaKey ||
      !a || a.target || a.hasAttribute('download') || a.hasAttribute('data-screenshot-preview')) return;
  const url = new URL(a.href);
  if (url.origin !== location.origin) {
    if (['https:', 'http:'].includes(url.protocol)) { a.target = '_blank'; a.rel = 'noopener'; }
    return;
  }
  if (event.currentTarget.nodeType === Node.DOCUMENT_NODE && url.pathname === event.currentTarget.location.pathname && url.hash) return;
  const route = url.pathname === location.pathname ? url.hash.slice(1) || 'remote' : projectByPath.get(url.pathname);
  if (!Object.hasOwn(TABS, route) && !Object.hasOwn(projectViews, route)) return;
  if (androidProgrammer && Object.hasOwn(projectViews, route) && route !== 'home') {
    event.preventDefault();
    location.assign(new URL(url.pathname + url.search + url.hash, 'https://uv5r.sq3a.pl/'));
    return;
  }
  event.preventDefault();
  location.hash = route;
  if (route === 'tools' && url.searchParams.has('cps'))
    $('ct-' + url.searchParams.get('cps'))?.click();
}

const homePanel = $('p-home');
let homeLoad;
homePanel.addEventListener('click', navigateProjectLink);
function showHomeContent() {
  if (homeLoad) return;
  const url = projectUrl(projectViews.home[0]);
  url.searchParams.set('lang', language);
  const status = document.createElement('p');
  status.className = 'note';
  status.setAttribute('role', 'status');
  status.textContent = t("Loading the home page…");
  homePanel.replaceChildren(status);
  homeLoad = Promise.all([fetch(url), import('./lib/home-content.js')]).then(async ([response, { initHomeContent }]) => {
    if (!response.ok) throw new Error('Home page unavailable');
    const template = new DOMParser().parseFromString(await response.text(), 'text/html').querySelector('main');
    if (!template?.querySelector('#sq3a-title')) throw new Error('Home page content missing');
    for (const link of template.querySelectorAll('a[href]')) {
      const href = new URL(link.getAttribute('href'), url);
      if (link.hasAttribute('data-wiki-link')) href.pathname = projectUrl(language === 'pl' ? 'wiki/index.html' : 'wiki/en/index.html').pathname;
      if (href.origin === url.origin && href.pathname.endsWith('.html')) href.searchParams.set('lang', language);
      link.href = href.href;
    }
    homePanel.replaceChildren(...template.children);
    initHomeContent(homePanel);
  }).catch(() => {
    homeLoad = null;
    status.textContent = t("Could not load the home page.");
    const fallback = document.createElement('a');
    fallback.href = url.href;
    fallback.target = '_blank';
    fallback.rel = 'noopener';
    fallback.textContent = t("Open the home page in a new tab");
    status.append(' ', fallback);
    homePanel.replaceChildren(status);
  });
}

function tab() {
  const hash = location.hash.slice(1);
  const project = (!androidProgrammer || hash === 'home') && Object.hasOwn(projectViews, hash) ? projectViews[hash] : null;
  const now = project || Object.hasOwn(TABS, hash) ? hash : FIRST;
  for (const id in TABS) {
    $('p-' + id).hidden = id !== now;
    id === now ? $('n-' + id).setAttribute('aria-current', 'page') : $('n-' + id).removeAttribute('aria-current');
  }
  for (const id of Object.keys(projectViews))
    id === now ? $('n-' + id).setAttribute('aria-current', 'page') : $('n-' + id).removeAttribute('aria-current');
  const showInstaller = now === 'flash';
  const showHome = !androidProgrammer && now === 'home';
  $('p-flash').hidden = !showInstaller;
  homePanel.hidden = !showHome;
  if (showHome) showHomeContent();
  $('p-project').hidden = !project || showInstaller || showHome;
  if (project && !showInstaller && !showHome && frame.dataset.view !== now) {
    const url = projectUrl(now === 'wiki' && language === 'en' ? 'wiki/en/index.html' : project[0]);
    url.searchParams.set('lang', language);
    frame.title = project[language === 'pl' ? 1 : 2];
    frame.dataset.view = now;
    frame.src = url.href;
  }
  document.body.classList.toggle('view-remote', now === 'remote');   // a phone: the remote control fills the window
  window.scrollTo(0, 0);
  $('page-h').textContent = TABS[now] ?? '';
  $('page-h').hidden = now === 'tools' || !!project;
  document.querySelector('main')?.classList.toggle('wide', now === 'tools');   // the CPS needs the width
  addonsShown(now === 'apps');
  tools.shown(now === 'tools');
  cps.shown(now === 'tools');
  make.shown(now === 'make');
  aprs.shown(now === 'diagnostics');
  rxTrace.shown(now === 'diagnostics');
  if (now === 'diagnostics') radioTrace.shown();
  if (now === 'remote' || now === 'diagnostics') poll();
}
window.addEventListener('hashchange', tab);
tab();
connBar();
document.dispatchEvent(new Event('sq3a-ready'));

// The advanced controls of the remote still use a bottom sheet on phones.
const back = $('sheet-back');
const showBack = () => { back.hidden = !(adv.open && narrow.matches); };
function closeSheet() {
  if (narrow.matches) adv.open = false;
  connectionChoices(false);
  showBack();
}
back.addEventListener('click', closeSheet);
adv.addEventListener('toggle', showBack);
document.addEventListener('keydown', e => { if (e.key === 'Escape') closeSheet(); });
window.addEventListener('hashchange', closeSheet);

// Full screen: the radio's screen and keys alone. The browser's own full screen where there is one, else the page's.
const leaveFocus = () => {
  document.body.classList.remove('focus');
  if (document.fullscreenElement) document.exitFullscreen?.().catch(() => {});
};
$('focus-btn').addEventListener('click', async () => {
  document.body.classList.add('focus');
  closeSheet();
  try { await document.documentElement.requestFullscreen?.({ navigationUI: 'hide' }); } catch { /* the page's own full screen stays */ }
});
$('focus-exit').addEventListener('click', leaveFocus);
document.addEventListener('fullscreenchange', () => { if (!document.fullscreenElement) document.body.classList.remove('focus'); });
window.addEventListener('hashchange', leaveFocus);
// After a refresh: the radio from last time again, without asking, unless Disconnect was pressed. Cables are remembered by every
// browser that has them; Bluetooth radios only by some.
async function cableAgain(last) {
  const ports = (await navigator.serial.getPorts()).filter(port => {
    const info = port.getInfo?.() || {};
    return info.usbVendorId === last.usb?.usbVendorId && info.usbProductId === last.usb?.usbProductId;
  });
  if (ports.length > 1) {
    msg(t("Choose the cable. More than one matching USB adapter is available."));
    return;
  }
  if (!ports.length || link || connecting || want) return;
  await recover('cable', ports[0], t("Looking for the radio from last time…"), { expected: last.id });
}
async function again() {
  let last = null;
  try { last = JSON.parse(get('last') ?? (get('radio') ? JSON.stringify({ kind: 'ble', id: get('radio') }) : 'null')); } catch { /* '' */ }
  if (!last || link || connecting || want) return;
  if (last.kind === 'cable' && navigator.serial) {
    await cableAgain(last);
  } else if (last.kind === 'ble' && navigator.bluetooth) {
    const d = await BleRemote.known(last.id);
    if (d && !link && !connecting) lost(d, t("Looking for the radio from last time…"));
    else if (!d) msg(t("Press Connect to get your radio back. This browser does not let a page do that by itself after a refresh."));
  }
}
// The header shortcut opens the transport choice once. A later refresh can reconnect as usual.
const entry = new URL(location.href);
if (entry.searchParams.get('connect') === '1') {
  entry.searchParams.delete('connect');
  history.replaceState(history.state, '', entry);
  if (!$('link-row').hidden) connectionChoices(true);
} else if (!androidProgrammer) {
  again().catch(() => {});
}
let nativeConnectedOnce = false;
attachAndroidRadio({
  state(state) {
    nativeConnecting = state === 'connecting' || state === 'reconnecting';
    if (link instanceof AndroidRadioLink && (state === 'offline' || nativeConnecting)) disconnect(true);
    else connBar();
  },
  async gps(position) {
    const radio = link;
    if (!radio || updating() || transferLocked() || radioBusy() || !/^-?\d{1,2}\.\d{5},-?\d{1,3}\.\d{5}$/.test(position)) return;
    const pl = language === 'pl';
    writingPosition = true;
    try {
      const conf = await readConf(radio);
      for (const section of conf.sections) {
        const row = (await readSection(radio, section.id)).find(row => row.name === 'APRS POSITION' && row.kind === 'text');
        if (!row) continue;
        if (radio !== link || updating() || transferLocked()) return;
        const saved = await putSetting(radio, row.id, position);
        if (saved?.id !== row.id) throw new Error('Position confirmation missing');
        msg(pl ? 'Pozycja APRS zapisana w radiu.' : 'APRS position saved in the radio.', 'good');
        return;
      }
      msg(pl ? 'Firmware radia nie obsługuje zapisu pozycji APRS.' : 'The firmware does not support saving an APRS position.', 'bad');
    } catch (e) {
      msg(transferProblem(e, 'Could not read the radio data. Check the connection and try again.'), 'bad');
    } finally {
      writingPosition = false;
    }
  },
  attach(l) {
    link = l;
    l.onTrace = radioTrace.trace;
    radioTrace.connected(l.ble ? 'ble' : 'cable');
    l.onEvent = e => log('# ' + e);
    l.onPic = gotPic;
    document.body.classList.add('linked');
    $('link-row').hidden = false;
    $('b-one').disabled = false;
    $('b-listen').disabled = false;
    connBar();
    cps.linkChanged();
    const returned = nativeConnectedOnce;
    nativeConnectedOnce = true;
    finishConnection(l, returned).catch(e => msg(transferProblem(e, 'Could not read the radio data. Check the connection and try again.'), 'bad'));
  },
});
navigator.serial?.addEventListener('disconnect', async event => {
  const port = event.port || event.target;
  if (port === cableCandidate?.port) {
    cableCandidate = null;
    if (cableDialog.open) cableDialog.close('cancel');
  }
  if (link instanceof SerialRemote && port === link.port && !awaitingRestart(link)) {
    await disconnect(true);
    msg(t("The cable is gone. Plug it in again."));
  }
});
navigator.serial?.addEventListener('connect', () => {
  if (want?.kind === 'cable' && want.device.connected === false) {
    const recovery = want;
    want = null;
    recovery.wake?.();
  }
  if (!link && !connecting && /"cable"/.test(get('last') || '')) again().catch(() => {});
});
