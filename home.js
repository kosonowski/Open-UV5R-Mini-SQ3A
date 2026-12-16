import { initLocale, language } from './lib/locale.js';
import './lib/screenshot-preview.js?v=lcd-capture';
import page from './lib/home-page-pl.js?v=mini5';
import { initRadioGallery } from './lib/radio-gallery.js?v=2';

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
    'Dark Baofeng MINI-5 showing the SQ3A Edition display': 'Ciemny Baofeng MINI-5 z podglądem ekranu SQ3A Edition',
    'Radio screen with Multiwatch, SR3PO and SR3XX': 'Ekran radia z Multiwatch i kanałami SR3PO oraz SR3XX',
    'Radio screen categories': 'Kategorie widoków radia',
    'Previous slide': 'Poprzednie widoki',
    'Next slide': 'Następne widoki',
  });
  if (language === 'pl') {
    for (const screen of document.querySelectorAll('[data-screen-pl]')) {
      screen.src = screen.dataset.screenPl;
      screen.closest('a').href = screen.src;
    }
  }
  initRadioGallery(document.querySelector('.radio-gallery'), {
    pause: language === 'pl' ? page['gallery-pause'] : 'Pause',
    play: language === 'pl' ? page['gallery-play'] : 'Resume',
    enlarge: title => language === 'pl' ? `Powiększ ekran „${title}”` : `Enlarge the “${title}” screen`,
    page: (title, pageNumber, total) => language === 'pl'
      ? `${title}, strona ${pageNumber} z ${total}`
      : `${title}, page ${pageNumber} of ${total}`,
  });
}
document.dispatchEvent(new Event('sq3a-ready'));
