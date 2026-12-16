import { initLocale, language } from './lib/locale.js';
import './lib/screenshot-preview.js?v=lcd-capture';
import page from './lib/home-page-pl.js';

const oldLinks = new Map([
  ['#android', 'android.html'],
  ['#changes', 'changelog.html'],
  ['#report', 'report.html'],
]);

function redirectOldLink() {
  const path = oldLinks.get(location.hash);
  if (!path) return false;
  const destination = new URL(path, location.href);
  destination.search = location.search;
  location.replace(destination);
  return true;
}

if (!redirectOldLink()) {
  window.addEventListener('hashchange', redirectOldLink);
  initLocale(page, {
    Pages: 'Strony',
    'Green Baofeng UV-5R Mini': 'Zielony Baofeng UV-5R Mini',
    'Radio screen with Multiwatch, SR3PO and SR3XX': 'Ekran radia z Multiwatch i kanałami SR3PO oraz SR3XX',
    'SR3PO on VFO-A and simplex 145.550 MHz on VFO-B': 'SR3PO na VFO-A i 145,550 MHz w simpleksie na VFO-B',
    'Battery history graph': 'Wykres historii akumulatora',
    'Repeater directory with call signs and frequencies': 'Lista przemienników ze znakami i częstotliwościami',
  });
  if (language === 'pl') {
    for (const screen of document.querySelectorAll('[data-screen-pl]')) {
      screen.src = screen.dataset.screenPl;
      screen.closest('a').href = screen.src;
    }
  }
}
document.dispatchEvent(new Event('sq3a-ready'));
