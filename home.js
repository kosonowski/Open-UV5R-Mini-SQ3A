import { initLocale } from './lib/locale.js';
import './lib/screenshot-preview.js?v=lcd-capture';
import { initHomeContent } from './lib/home-content.js';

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
  initLocale();
  initHomeContent(document);
}
document.dispatchEvent(new Event('sq3a-ready'));
