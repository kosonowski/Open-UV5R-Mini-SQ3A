import { initLocale, language } from './lib/locale.js';
import './lib/screenshot-preview.js';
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
    'Green Baofeng UV-5R Mini with Multiwatch active': 'Zielony Baofeng UV-5R Mini z aktywnym Multiwatch',
    'Enlarge the photographed LCD': 'Powiększ ekran radia ze zdjęcia',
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
