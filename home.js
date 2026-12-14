import { initLocale, language } from './lib/locale.js';
import page from './lib/home-page-pl.js';

initLocale(page, {
  Pages: 'Strony',
  'Radio screen showing channels on VFO A and B': 'Ekran radia pokazujący kanały na VFO A i B',
});

if (language === 'pl') {
  document.querySelector('meta[name=description]').content =
    'SQ3A Edition dla Baofenga UV-5R Mini. Polski instalator, aplikacje radia, edytor kanałów i katalog przemienników FM.';
}
