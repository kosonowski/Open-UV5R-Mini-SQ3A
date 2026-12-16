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
  });
  if (language === 'pl') {
    const screenshot = document.getElementById('radio-screenshot');
    screenshot.href = 'wiki/img/pl/main-names.png';
  }
}
