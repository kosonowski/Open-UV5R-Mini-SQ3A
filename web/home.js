import { initLocale, language } from './lib/locale.js';
import page from './lib/home-page-pl.js';

initLocale(page, {
  Pages: 'Strony',
  'The main screen with channel names: SIMPLEX on A, RPT 70CM on B, each with its number and frequency above':
    'Ekran główny z kanałami SIMPLEX na A i RPT 70CM na B oraz ich numerami i częstotliwościami',
  'The main screen in VFO mode: A on 146.520 MHz, B on a PMR446 channel':
    'Ekran VFO z częstotliwością 146,520 MHz na A i kanałem PMR446 na B',
  'Receiving on the SIMPLEX channel; B shows a longer name, FAMILY CH 1, on two lines':
    'Odbiór na SIMPLEX, strona B pokazuje nazwę FAMILY CH 1 w dwóch wierszach',
  'Receiving on A, with DTMF heard': 'Odbiór na stronie A z odczytem DTMF',
  'Morse read live on the bottom line': 'Odczyt alfabetu Morse’a w dolnym wierszu',
  'The menu in sections': 'Menu podzielone na sekcje',
  'Spectrum around 145.520 MHz': 'Widmo wokół 145,520 MHz',
  'Signal meter for fox hunting': 'Miernik sygnału do radiopelengacji',
  'FM broadcast radio with RDS': 'Radio FM z RDS',
  'The MORSE app reading a CQ': 'Aplikacja MORSE odczytuje CQ',
  'FREQ COPY after catching a radio on 146.520': 'FREQ COPY po wykryciu radia na 146,520 MHz',
  'The channel book': 'Lista kanałów',
  'Breakout game': 'Gra Breakout',
  'CW BEACON, waiting to send its Morse ID again': 'Radiolatarnia CW oczekuje na kolejne nadanie identyfikatora',
  'Waterfall with a steady carrier and two stations that come and go': 'Wodospad z ciągłą nośną i dwiema stacjami pojawiającymi się okresowo',
  'Marine channel 16': 'Kanał morski 16',
  'Antenna lengths for 146.520 MHz': 'Długości anteny dla 146,520 MHz',
  'Dodge game': 'Gra Uniki',
  'Snake game': 'Gra Wąż',
});

if (language === 'pl') {
  document.querySelector('meta[name=description]').content =
    'SQ3A Edition dla Baofenga UV-5R Mini. Polskie menu, aplikacje oraz instalator w przeglądarce.';
}
