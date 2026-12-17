import { language, translate } from './locale.js';
import page from './home-page-pl.js?v=mini5';
import { initRadioGallery } from './radio-gallery.js?v=2';
import { mountPwaInstall } from './pwa.js';

export function initHomeContent(root) {
  translate(root, page, {
    Pages: 'Strony',
    'Enlarge radio screen': 'Powiększ ekran radia',
    'Green Baofeng UV-5R Mini': 'Zielony Baofeng UV-5R Mini',
    'Dark Baofeng MINI-5 showing the SQ3A Edition display': 'Ciemny Baofeng MINI-5 z podglądem ekranu SQ3A Edition',
    'Radio screen with Multiwatch, SR3PO and SR3XX': 'Ekran radia z Multiwatch i kanałami SR3PO oraz SR3XX',
    'Radio screen categories': 'Kategorie widoków radia',
    'Previous slide': 'Poprzednie widoki',
    'Next slide': 'Następne widoki',
  });
  if (language === 'pl') {
    for (const screen of root.querySelectorAll('[data-screen-pl]')) {
      screen.src = screen.dataset.screenPl;
      screen.closest('a').href = screen.src;
    }
  }
  for (const link of root.querySelectorAll('[data-screenshot-preview]')) link.setAttribute('aria-haspopup', 'dialog');
  mountPwaInstall(root);
  initRadioGallery(root.querySelector('.radio-gallery'), {
    pause: language === 'pl' ? page['gallery-pause'] : 'Pause',
    play: language === 'pl' ? page['gallery-play'] : 'Resume',
    enlarge: title => language === 'pl' ? `Powiększ ekran „${title}”` : `Enlarge the “${title}” screen`,
    page: (title, pageNumber, total) => language === 'pl'
      ? `${title}, strona ${pageNumber} z ${total}`
      : `${title}, page ${pageNumber} of ${total}`,
  });
}
