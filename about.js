import { initLocale } from './lib/locale.js';
import page from './lib/about-page-pl.js?v=released-features';

initLocale(page);

document.dispatchEvent(new Event('sq3a-ready'));
