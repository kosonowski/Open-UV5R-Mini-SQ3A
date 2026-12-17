import { initLocale, language } from './locale.js';
import page from './remote-page-pl.js?v=diagnostics-layout';
import messages from './remote-messages-pl.js?v=aprs-capture';
import systemNotes from './system-news-pl.js?v=1.43';

const attributes = {
  'Write options': 'Opcje zapisu',
  'Radio and file operations': 'Operacje na plikach i radiu',
  'Release notes': 'Lista zmian',
  'For example Multiwatch or DTMF': 'Np. Multiwatch lub DTMF',
  Pages: 'Strony',
  'Search apps': 'Szukaj aplikacji',
  'App category': 'Kategoria aplikacji',
  'Catalogue view': 'Widok katalogu',
  Show: 'Filtr aplikacji',
  'Link of a GitHub repository': 'Link do repozytorium GitHub',
  'What the radio hears (AUDIO LINK, needs the receive-audio wire for analog)': 'Dźwięk odbierany przez radio. W trybie analogowym AUDIO LINK wymaga przewodu audio odbiornika.',
  "The radio's screen": 'Ekran radia',
  Command: 'Polecenie',
  Tools: 'Narzędzia',
  'Radio import progress': 'Postęp importu danych z radia',
  'Picture preview': 'Podgląd obrazu',
  'Font preview': 'Podgląd czcionki',
  'Menu preview': 'Podgląd menu',
  FONT: 'CZCIONKA',
  'Glyph editor': 'Edytor znaków',
  'Advertisement key': 'Klucz rozgłoszeniowy',
  '40 digits, 0-9 and A-F': '40 znaków, 0–9 i A–F',
  'Open an app': 'Otwórz aplikację',
  "The app's files": 'Pliki aplikacji',
  'The code of the file. Escape, then Tab, leaves the editor.': 'Kod pliku. Naciśnij Escape, a następnie Tab, aby opuścić edytor.',
  'Leave full screen': 'Opuść pełny ekran',
};

// The English source message identifies the translation. Values, such as a channel name,
// are inserted after lookup so they never become translation keys.
export function t(source, ...args) {
  return textIn(language, source, ...args);
}

export function textIn(locale, source, ...args) {
  if (typeof source !== 'string') return source;
  const text = locale !== 'pl' ? source : Object.hasOwn(messages, source) ? messages[source]
    : Object.hasOwn(systemNotes, source) ? systemNotes[source] : source;
  return args.length ? text.replace(/\{(\d+)\}/g, (key, i) => args[i] ?? key) : text;
}

export function cpsWriteConfirmation(summary, channelCount, locale = language) {
  const { added, changed, removed, zones, settings, vfo, dtmf, blocks } = summary;
  const format = new Intl.NumberFormat(locale);
  const tr = (message, value) => textIn(locale, message, format.format(value));
  const details = [
    tr('Added channels · {0}', added),
    tr('Changed channels · {0}', changed),
    tr('Removed channels · {0}', removed),
  ];
  if (zones) details.push(tr('Changed zones · {0}', zones));
  if (settings) details.push(tr('Changed settings bytes · {0}', settings));
  if (vfo) details.push(textIn(locale, 'VFO settings have changed.'));
  if (dtmf) details.push(textIn(locale, 'DTMF or ANI settings have changed.'));
  details.push(tr('Blocks to write · {0}', blocks));
  return [
    textIn(locale, 'Write changes to the radio?'),
    details.join('\n'),
    tr('Channels currently stored in the radio · {0}', channelCount) + '\n' +
      textIn(locale, 'Only the blocks that differ are sent, the zone table as a whole, and each one is read back.'),
  ].join('\n\n');
}

export function initRemoteLocale() {
  initLocale(page, attributes);
}
