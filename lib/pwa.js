// The pages as an app on the phone: the offline worker, and the offer to install it.
import { t } from './remote-locale.js';
import { androidProgrammer } from './android-link.js';
const $ = id => document.getElementById(id);
const get = k => { try { return localStorage.getItem(k); } catch { return null; } };
const set = (k, v) => { try { localStorage.setItem(k, v); } catch { /* private window */ } };

export const ios = /iPad|iPhone|iPod/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
export const asApp = () => androidProgrammer || matchMedia('(display-mode: standalone)').matches || navigator.standalone === true;
export const phone = matchMedia('(pointer: coarse) and (max-width: 60rem)').matches;

if (!androidProgrammer && 'serviceWorker' in navigator && window.isSecureContext)
  navigator.serviceWorker.register('sw.js').catch(() => { /* the page works without it */ });

let ask = null;
let homeInstall = null;

function offer() {
  const installed = asApp();
  const canPrompt = !!ask && !installed;
  if (homeInstall) homeInstall.hidden = !canPrompt;
  const box = $('install');
  if (!box) return;
  box.hidden = installed || !!get('install-no') || !(canPrompt || (ios && phone));
  $('i-text').textContent = canPrompt ? t('Install: full screen, remote control first, works offline.')
    : t('Tap Share, then “Add to Home Screen”. Safari cannot reach the radio over Bluetooth.');
  $('i-yes').hidden = !canPrompt;
}

async function install() {
  if (!ask || asApp()) return;
  const prompt = ask;
  ask = null;
  offer();
  try { await prompt.prompt(); } catch { /* a new offer needs a fresh browser event */ }
}

export function mountPwaInstall(root) {
  const button = root.querySelector('[data-pwa-install]');
  if (!button || button === homeInstall) return;
  homeInstall = button;
  homeInstall.addEventListener('click', install);
  offer();
}

const apply = () => {
  document.documentElement.classList.toggle('as-app', asApp());
  offer();
};
apply();
matchMedia('(display-mode: standalone)').addEventListener?.('change', apply);
window.addEventListener('beforeinstallprompt', e => { e.preventDefault(); ask = e; offer(); });
window.addEventListener('appinstalled', () => { ask = null; offer(); });
$('i-yes')?.addEventListener('click', install);
$('i-no')?.addEventListener('click', () => { set('install-no', '1'); offer(); });
