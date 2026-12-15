import { language } from './locale.js';
import { textIn } from './remote-locale.js';
import radioLabels from './radio-labels-pl.js';

// Messages created for this user have already been translated. Raw transport and
// browser errors stay available in the console.
export class TransferMessage extends Error {}

const browserMessages = {
  NetworkError: 'The connection was interrupted. Reconnect the radio and try again.',
  SecurityError: 'The browser did not allow access to the device.',
  NotAllowedError: 'The browser did not allow access to the device.',
  NotFoundError: 'No device was selected.',
  AbortError: 'No device was selected.',
  InvalidStateError: 'The selected port could not be opened.',
};

const preparationSteps = [
  [/^Fetching ([\da-f]+) from GitHub\.\.\.$/, 'Pobieram $1 z GitHuba…'],
  [/^(\s+\d+\/\d+) files$/, '$1 plików'],
  [/^Downloading the compiler(.*?) \(once; the browser keeps it\)\.\.\.$/, 'Pobieram kompilator$1. Przeglądarka zachowa go do kolejnych kompilacji…'],
  [/^Starting the compiler\.\.\.$/, 'Uruchamiam kompilator…'],
  [/^Compiling (\d+) files with (\d+) workers\.\.\.$/, 'Kompiluję pliki ($1). Liczba procesów roboczych: $2.'],
  [/^Linking \(with JieLi's libraries, link-time optimised\)\.\.\.$/, 'Łączę pliki z bibliotekami JieLi i optymalizuję wynik…'],
  [/^Built firmware\.bin: (\d+) bytes in ([\d.]+) s \(build (.+)\)\.$/, 'Utworzono firmware.bin ($1 bajtów) w $2 s. Kompilacja $3.'],
];

export function preparationProgress(message) {
  if (language === 'pl') {
    const step = preparationSteps.find(([pattern]) => pattern.test(message));
    if (step) return message.replace(...step);
  }
  return message;
}

export function transferProblem(error, fallback = 'Update failed. Check the radio connection and try again.') {
  const message = error?.message || String(error);
  if (language !== 'pl' || error instanceof TransferMessage) return message;
  const key = error?.key || message;
  const label = Object.hasOwn(radioLabels, key) && radioLabels[key];
  if (label) return label;
  const translated = textIn('pl', key);
  if (translated !== key) return textIn('pl', key, ...(error?.values || []));
  if (Object.hasOwn(browserMessages, error?.name)) return textIn('pl', browserMessages[error.name]);
  if (message === 'cancelled') return textIn('pl', 'The request was cancelled.');
  if (message.startsWith('The radio did not answer.')) return textIn('pl', 'The radio did not respond. Check its power and connection.');
  if (message.startsWith('flash ')) return textIn('pl', 'Flash details: {0}', message);
  console.warn('[SQ3A]', error);
  return textIn('pl', fallback);
}
