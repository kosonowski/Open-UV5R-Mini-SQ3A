// Text for the flasher page. Numbered slots preserve the HTML's links, controls and their attributes.
import { RECOVER, RESULT_TEXT } from './flasher.js';

const page = {
  docTitle: "Instalator Open UV-5R Mini",
  pageTitle: "Kompilacja i instalacja",
  navAbout: "O projekcie",
  navBuild: "Kompilacja i instalacja",
  navFlash: "Instalacja",
  navRemoteLong: "Zdalne sterowanie",
  navRemote: "Sterowanie",
  phoneApps: "Aplikacje",
  navTools: "Narzędzia",
  siteBuild: "strona {0}",
  statusRadio: "Radio",
  initialRadio: "nie wybrano",
  statusStock: "Plik fabryczny",
  initialStock: "nie wczytano",
  statusPatch: "Łatka programu aktualizacji",
  initialPatch: "nie wczytano",
  statusVersion: "Wersja",
  initialVersion: "wczytywanie",
  statusFirmware: "Firmware",
  initialFirmware: "brak kompilacji",
  statusChecks: "Kontrola",
  intro: "Wybierz radiotelefon, aplikacje i funkcje, skompiluj firmware i zainstaluj go przez przewód K1. Kompilacja odbywa się w przeglądarce, a fabryczny plik pozostaje na Twoim komputerze. Informacje dla nowych użytkowników są na stronie {0}.",
  introLink: "O projekcie",
  oldVersion: "{0} Pierwsza aktualizacja z takiej wersji wymaga pełnej instalacji przez przewód. Kolejne znów można wykonywać ze strony Aplikacje.",
  oldVersionTitle: "Aktualizujesz z wersji 1.0.22 lub starszej?",
  phoneNote: "Do instalacji przez przewód potrzebny jest komputer z Chrome lub Edge. Na tym urządzeniu możesz skompilować i pobrać plik. Strony {0} i {1} działają przez Bluetooth na telefonie z Androidem.",
  phoneRemote: "Sterowanie",
  headingRisk: "Przed rozpoczęciem",
  riskFirst: "{0} Oprogramowanie jest w trakcie rozwoju i było sprawdzane na pojedynczych radiach.",
  riskFirstStrong: "Żadna kompilacja nie ma potwierdzonego bezpieczeństwa instalacji.",
  riskRecovery: "Kombinację PTT-A + {0} przy włączaniu rozpoznaje aplikacja radia. Awaria przed uruchomieniem trybu aktualizacji może uniemożliwić ponowną instalację przez przewód. Odzyskanie radia wymaga otwarcia obudowy, dostępu do trybu ROM przez pola G, M i P, układu ESP32 wysyłającego klucze i uprzednio wykonanej pełnej kopii pamięci flash. Procedurę opisuje {1}.",
  riskTx: "Nadawanie jest ograniczone do pasm amatorskich, chyba że zmienisz TX LOCK. Nadawaj wyłącznie w zakresie swojego pozwolenia.",
  headingRadio: "{0} Radiotelefon",
  readRadio: "Wyłącz radio, przytrzymaj {0} i włącz je ponownie. Wariant pojawi się na ekranie na sekundę.",
  readVersion: "Sprawdź też {0}, gdzie jest podana fabryczna wersja firmware. W NRFB będzie to V0.04 lub V0.05. Radio V0.05 nie uruchomi się po zapisaniu pliku V0.04. Ten projekt pokazuje V0.04 dla obu wariantów. Zapisz wersję przed pierwszą instalacją.",
  nrfStock: "fabryczne V0.27 · sprzęt V1.7",
  nrfbStock: "fabryczne V0.04 · sprzęt V1.7",
  nrfb05Stock: "fabryczne V0.05 · sprzęt V1.7 · niesprawdzone",
  hardwareInfo: "{0} Firmware przygotowano dla wersji V1.7.",
  hardwareQuestion: "Co wyświetla pole Hardware w MENU › Radio Info?",
  hwOk: "obsługiwane",
  otherHw: "V1.0 lub inna",
  ownRisk: "na własne ryzyko",
  noHwLine: "BRAK POLA",
  hwOurs: "działa już Open UV-5R Mini",
  fileIntro: "Firmware trafia do fabrycznego pliku aktualizacyjnego radia. Przeglądarka pobiera ten plik ze źródła wskazanego w {0}. Łatka pochodzi z tej strony (kopia oryginału, {1}). Oba pliki są sprawdzane względem zapisanych sum SHA-256.",
  patchLicense: "licencja MM9PDY",
  fileStockLine: "{0} – {1}",
  fileStockName: "Plik fabryczny",
  filePatchLine: "{0} z projektu Codeplug Studio autorstwa MM9PDY. Dodaje do pliku fabrycznego program aktualizacji zapisujący firmware w pamięci flash.",
  filePatchName: "Łatka programu aktualizacji",
  fetchButton: "Pobierz ponownie oba pliki",
  manualFiles: "Możesz też wskazać własne kopie.",
  labelStock: "Plik fabryczny {0}",
  labelPatch: "Łatka programu aktualizacji {0}",
  headingFeatures: "{0} Wersja, aplikacje i funkcje",
  labelVersion: "Wersja",
  labelRef: "Inny commit",
  loadVersion: "Wczytaj",
  appsHeading: "Aplikacje",
  appsButtons: "Wybierz aplikacje do tej kompilacji. {0}, {1} lub {2}.",
  appsAll: "Wszystkie",
  appsNone: "żadna",
  appsDefault: "domyślne",
  featuresTitle: "Funkcje",
  featuresInfo: "Przełączniki z pliku {0} wybranej wersji. Zaznaczenie włącza funkcję w kompilacji. {1}.",
  featuresReset: "Przywróć ustawienia domyślne",
  experimentalInfo: "Funkcje oznaczone jako {0}, w tym SUB-GHZ i APRS, wymagają dalszych testów na radiu. Zaznacz je, jeśli chcesz je wypróbować.",
  experimental: "eksperymentalne",
  makePc: "Polecenie do tej samej kompilacji na komputerze {0}",
  headingBuild: "{0} Kompilacja",
  buildFirst: "Pierwsza kompilacja pobiera kompilator (21 MB), który przeglądarka przechowuje lokalnie. Kolejne kompilacje trwają kilka sekund.",
  buildButton: "Skompiluj firmware",
  downloadBin: "Pobierz firmware.bin",
  downloadUfw: "Pobierz .ufw",
  buildLog: "Dziennik kompilacji",
  headingFlash: "{0} Instalacja",
  flashBuild: "KOMPILACJA",
  flashBuildDetail: "oprogramowanie z kroku 3",
  flashFile: "MÓJ PLIK",
  flashFileDetail: "własny .ufw lub firmware.bin",
  flashStock: "FABRYCZNE",
  flashStockDetail: "przywróć oprogramowanie Baofeng",
  flashOwnLabel: "Twój plik {0}",
  flashStep1: "Podłącz przewód K1 do radia i komputera.",
  flashStep2: "Wyłącz radio. Przytrzymaj {0} oraz {1}, włącz radio i zwolnij przyciski po komunikacie {2}.",
  flashStep3: "Kliknij {0} i wybierz port przewodu.",
  flashStepButton: "Instaluj",
  ackRescue: "{0} Potrafię otworzyć obudowę i odzyskać radio w trybie ratunkowym ROM. Mam pełną kopię jego pamięci flash.",
  nrfbRisk: "{0} Brak testu na V0.05. Jeżeli firmware lub tryb aktualizacji nie uruchomi się na Twoim radiu, przewód do programowania nie pozwoli odzyskać urządzenia.",
  nrfbRiskBold: "NRFB sprawdzało niewiele osób i wyłącznie z fabrycznym V0.04.",
  ackNrfb: "{0} Moje radio wyświetla {1}. Akceptuję ograniczony zakres testów.",
  ackUse: "{0} Znam opisane ryzyko. Ta kompilacja nie była przetestowana i instaluję ją na własne ryzyko.",
  flashButton: "Instaluj",
  cancelButton: "Anuluj",
  traceButton: "Pobierz zapis transmisji",
  headingTools: "{0} Narzędzia radia",
  toolsIntro: "Te funkcje służą radiom z Open UV-5R Mini. Włącz radio bez przytrzymywania klawiszy, pozostaw ekran główny i podłącz przewód. Komunikacja działa tak jak w CHIRP, z prędkością 115200 bodów.",
  pictureTitle: "Obraz startowy",
  pictureInfo: "Wgraj obraz lub przywróć zapisany plik .bin o wymiarach 128 × 128. W SQ3A Edition wybierz w radiu SYSTEM → EKRAN STARTOWY → OBRAZ, aby wyświetlać go podczas uruchamiania. Domyślny ekran pokazuje nazwę radia i napięcie baterii. Zapis obrazu wymaga kompilacji z włączonym zapisem.",
  pictureLabel: "Obraz {0}",
  pictureFit: "{0} Pokaż cały obraz (z czarnymi pasami).",
  pictureUpload: "Zapisz w radiu",
  pictureRead: "Odczytaj z radia",
  pictureRemove: "Usuń obraz",
  pictureDownload: "Pobierz .bin",
  toolsRemote: "Aplikacje i zdalne sterowanie",
  toolsRemoteInfo: "Dodawaj, aktualizuj i usuwaj aplikacje na stronie {0}. Z funkcji {1} podejrzysz ekran i użyjesz klawiszy przez przewód lub Bluetooth.",
  toolsAppsLink: "Aplikacje",
  toolsRemoteLink: "zdalnego sterowania",
  footer: "Open UV-5R Mini to niezależny projekt. Baofeng go nie tworzy ani nie wspiera. Kompilator {0} (Apache-2.0 z wyjątkami LLVM) działa jako WebAssembly. FM i Bluetooth korzystają z bibliotek publicznego SDK JieLi ({1}). Kod źródłowy {2}.",
};
const attributes = {
  "Pages": "Strony",
  "Progress": "Postęp",
  "Radio kind": "Wariant radiotelefonu",
  "Hardware version": "Wersja sprzętu",
  "What to flash": "Co zainstalować",
  "Picture preview": "Podgląd obrazu",
  "hash, branch or tag": "hash, gałąź lub tag",
};
const key = 'sq3a-flasher-language';
let stored;
try { stored = localStorage.getItem(key); } catch { /* storage disabled */ }
const requested = new URLSearchParams(location.search).get('lang');
const preferred = /^pl(?:-|$)/i.test(navigator.language) ? 'pl' : 'en';
export const language = [requested, stored, preferred].find(value => value === 'pl' || value === 'en');
export const number = new Intl.NumberFormat(language);

const messages = {
  nrfa: "NRF (V0.27). Wariant, na którym uruchomiono ten firmware.",
  nrfb: "NRFB (V0.04). Firmware uruchomiło kilka osób. Pliku V0.04 używaj tylko z radiem fabrycznie wyposażonym w V0.04. Na V0.05 radio się nie uruchomi.",
  nrfb05: "NRFB (V0.05). Brak potwierdzonego uruchomienia tego firmware na V0.05.",
  stockMirror: " (nieoficjalna kopia w MEGA).",
  stockOwn: " (wczytaj własną kopię poniżej).",
  downloadMega: "Pobieranie z MEGA…",
  download: "Pobieranie…",
  invalidPatch: "to nie jest łatka baofeng-uv5rmini-firmware",
  releases: "Wydania",
  branches: "Gałęzie",
  commits: "Ostatnie commity",
  fromGitHub: "Z GitHuba",
  loading: "wczytywanie",
  release: "Wydanie ",
  branchLatest: "Najnowszy na ",
  commit: "Commit",
  gitHubFetched: " (pobrano z GitHuba)",
  appsReplace: ". Aplikacje można później zmieniać bez pełnej instalacji.",
  noFeatures: ". Ta wersja używa ustawień z pliku Makefile.",
  other: "Inne",
  experimental: "eksperymentalne",
  included: "W kompilacji",
  builtin: "w systemie",
  needVersion: "nie wczytano wersji",
  needRadio: "najpierw wybierz wariant radia w kroku 1",
  unavailableNrfb: "ta wersja nie obsługuje NRFB. Wybierz nowszą",
  kindChanged: "wariant radia zmienił się podczas kompilacji. Skompiluj ponownie",
  versionChanged: "wersja zmieniła się podczas kompilacji. Skompiluj ponownie",
  buildFailed: "BŁĄD: ",
  provideOwn: "Wczytaj swój plik powyżej.",
  invalidImage: "Instalacja niemożliwa: ",
  pickImage: "Wybierz plik .ufw lub .bin.",
  bigImage: "Plik jest za duży jak na firmware.bin. Pełnego zrzutu flash nie można zainstalować z tej strony.",
  fail: "BŁĄD",
  notFinished: "NIE UKOŃCZONO: ",
  stopped: "Przerwano: ",
  portBusy: "Z portu może korzystać CHIRP, monitor portu, inny instalator lub druga karta. Zamknij ten program lub kartę i ponów instalację.",
  noSerialTool: "Ta przeglądarka nie obsługuje Web Serial. Użyj Chrome lub Edge na komputerze.",
  notPicture: "Plik obrazu jest nieprawidłowy: ",
  uploading: "Zapisywanie",
  picDone: "Zapis obrazu potwierdzony odczytem.",
  picRawSize: "Plik .bin obrazu startowego musi mieć dokładnie 32 768 bajtów.",
  removingPic: "Usuwanie obrazu",
  confirmRemove: "Usunąć obraz startowy z radia? Aby zachować jego kopię, najpierw użyj przycisku Odczytaj z radia.",
  picRemoved: "Usunięto zapisany obraz.",
  picReading: "Odczyt",
  picNone: "Radio nie ma zapisanego obrazu.",
  picRead: "Odczytano obraz z radia.",
  noSerial: "Instalacja wymaga Chrome lub Edge na komputerze z obsługą Web Serial. Nadal możesz skompilować i pobrać plik .ufw.",
  missingBuild: "Przycisk Instaluj stanie się dostępny po połączeniu kompilacji z plikami z kroku 1.",
  missingImage: "Przycisk Instaluj stanie się dostępny po wczytaniu plików z kroku 1 oraz pliku do instalacji i zaliczeniu wszystkich kontroli.",
  failedImage: "Kontrola wykryła błąd. Instalacja tego obrazu jest zablokowana.",
  notChosen: "nie wybrano",
  notLoaded: "nie wczytano",
  checked: ", zweryfikowano",
  noneVersion: "brak",
  building: "kompilacja…",
  notBuilt: "brak kompilacji",
  loadingRef: "Wczytywanie {0}…",
  backStock: "przywróć fabryczne oprogramowanie Baofeng {0}",
  stockUpdate: "Plik aktualizacji Baofeng {0}",
  loadStock: "Wczytaj poniżej własny plik {0}.",
  downloadMegaPct: "Pobieranie z MEGA… {0}%",
  fetchError: "Pobieranie nie powiodło się. Wczytaj plik ręcznie poniżej. Szczegóły: {0}",
  stockOk: "OK: {0} (suma SHA-256 zgodna)",
  stockWrongRadio: "Plik jest dla {0} {1}. Wybrano {2} {3}.",
  wrongStock: "To nie jest {0} (SHA-256 {1}…). Użyj niezmienionego pliku fabrycznego.",
  patchWrongRadio: "ta łatka pasuje do {0}, a wybrano {1}",
  patchWrongStock: "łatka nie została przygotowana z pliku {0}",
  patchOk: "OK: {0} (dodaje program aktualizacji do {1})",
  appSize: "zajmuje {0} KB",
  appsFixed: "Wybrane aplikacje: {0}. W tej wersji późniejsza zmiana aplikacji wymaga ponownej instalacji.",
  appsRoom: "Wybrane aplikacje: {0}, zajmują {1} z {2} KB. Dodatkowe aplikacje możesz później zapisać w pamięci zewnętrznej ze strony Aplikacje.",
  featureNeeds: "Wymagane funkcje: {0}.",
  checksFailed: "Nieudane: {0}",
  checksPassed: "Zaliczone: {0}",
  hwOther: "Możesz zainstalować firmware na własne ryzyko po wybraniu powyżej wariantu NRF lub NRFB. Brakuje fabrycznego pliku do przywrócenia. W sprzęcie V1.0 przyciski PTT-A i PTT-B są zamienione.",
  hwSwapOn: "W ustawieniach kompilacji włączono zamianę PTT-A i PTT-B. Tryb aktualizacji uruchamia kombinacja PTT-B + =.",
  hwSwapMissing: "Ta wersja nie obsługuje zamiany przycisków. Wybierz nowszą. Tryb aktualizacji uruchamia kombinacja PTT-B + =.",
  hwMoved: "Wybrano najnowszą wersję, ponieważ {0} nie obsługuje zamiany przycisków.",
  variantMoved: "Poprzednia wersja nie obsługuje tego radia. Poniżej wybrano najnowszą wersję.",
  rescue: "UWAGA: trybu aktualizacji przez przewód dla tego obrazu nie potwierdzono na radiu. Jeżeli tryb zawiedzie, ponowna instalacja przez ten przewód będzie niemożliwa. Odzyskanie radia wymaga otwarcia obudowy, przylutowania przewodów do pól G, M i P, użycia trybu ratunkowego USB w ROM, nadajnika kluczy (ESP32 z tools/jl_usbkey) oraz wcześniej wykonanej pełnej kopii pamięci flash radia (docs/TESTING.md, plan 1.8). Kontynuuj wyłącznie, jeśli masz te środki.",
};

export function tr(id, english, ...args) {
  const text = (language === 'pl' ? messages[id] : undefined) ?? english;
  return text.replace(/\{(\d+)\}/g, (_, i) => String(args[Number(i)]));
}

const options = {
  sectionNames: {
    "Transmit": "Nadawanie",
    "Programming and memory": "Programowanie i pamięć",
    "Receive": "Odbiór",
    "Remote and Bluetooth": "Sterowanie i Bluetooth",
    "Hardware and debugging": "Sprzęt i diagnostyka",
    "Other": "Inne",
    "Tools": "Narzędzia",
    "Listen": "Odbiór",
    "Digital": "Cyfrowe",
    "Games": "Gry",
    "Bluetooth": "Bluetooth",
  },
  features: {
    "ENABLE_TX": "Nadawanie",
    "ENABLE_REGIONS": "Regionalne tryby nadawania",
    "REGION": "Region",
    "ENABLE_TX_UNLOCK": "Tryb nadawania UNLOCKED",
    "ENABLE_CHIRP": "CHIRP przez przewód",
    "ENABLE_SAVE": "Zapis kanałów i ustawień",
    "ENABLE_SCREEN_TEST": "Test przewodu przy starcie",
    "ENABLE_APP_SPECTRUM": "Widmo",
    "ENABLE_APP_METER": "Miernik sygnału",
    "ENABLE_APP_CHANNELS": "Lista kanałów",
    "ENABLE_APP_SYSINFO": "Informacje o systemie",
    "ENABLE_APP_HEARD": "Ostatnio odebrane",
    "ENABLE_APP_WEATHER": "Kanały pogodowe",
    "ENABLE_APP_APRS": "APRS",
    "ENABLE_APP_SUBGHZ": "Odbiór w paśmie Sub-GHz (315/433 MHz)",
    "ENABLE_APP_FM": "Radio FM",
    "ENABLE_APP_SNAKE": "Wąż",
    "ENABLE_APP_FMTX": "Nadawanie FM",
    "ENABLE_REMOTE": "Zdalne sterowanie i aktualizacje",
    "ENABLE_RX_PRIORITY": "Priorytet odbioru przed aplikacjami",
    "ENABLE_CW_DECODE": "Morse na ekranie głównym",
    "ENABLE_FAST_SCAN": "Szybkie skanowanie",
    "ENABLE_BT_LE": "Bluetooth LE",
    "ENABLE_BT_PAIRED_ONLY": "Tylko sparowane urządzenia",
    "ENABLE_APP_BTSCAN": "Skanowanie BLE",
    "ENABLE_APP_BTINFO": "Informacje Bluetooth",
    "ENABLE_APP_BTBEACON": "Nadajnik Bluetooth",
    "ENABLE_APP_FINDHUB": "Lokalizator Find Hub",
    "ENABLE_APP_TEXT": "Wiadomości tekstowe",
    "ENABLE_APP_BTSERIAL": "Terminal szeregowy Bluetooth",
    "ENABLE_APP_BTCHIRP": "CHIRP przez Bluetooth",
    "ENABLE_SWAP_PTT": "Zamień PTT-A i PTT-B",
    "ENABLE_LCD_SPI": "Szybki ekran i pamięć flash (SPI1)",
    "ENABLE_KEYTEST": "Test przycisków",
    "ENABLE_DEBUGGING": "Dziennik diagnostyczny",
    "ENABLE_INPUT": "Obsługa wejść aplikacji",
  },
  featureHints: {
    "ENABLE_TX": "Włącza nadawanie w radiu.",
    "ENABLE_REGIONS": "Udostępnia ustawienia REGION i powiązane tryby TX LOCK.",
    "REGION": "Wybiera region dla kompilacji. Przy wyborze z menu ustawienie REGION można zmienić w radiu.",
    "ENABLE_TX_UNLOCK": "Udostępnia tryb UNLOCKED w ustawieniu TX LOCK.",
    "ENABLE_CHIRP": "Umożliwia programowanie z CHIRP przez przewód w zwykłym trybie pracy.",
    "ENABLE_SAVE": "Zapisuje kanały, VFO i ustawienia w zewnętrznej pamięci flash.",
    "ENABLE_SCREEN_TEST": "Włącza test przewodu CHIRP podczas uruchamiania. Trwa około 7 sekund.",
    "ENABLE_RX_PRIORITY": "Gdy aplikacja korzysta z odbiornika, radio okresowo sprawdza wybraną stronę i odtwarza wykryty sygnał.",
    "ENABLE_FAST_SCAN": "Przy skanowaniu sprawdza poziom sygnału przed próbą jego odbioru.",
    "ENABLE_CW_DECODE": "Wyświetla rozpoznany kod Morse’a na dolnej linii ekranu głównego.",
    "ENABLE_REMOTE": "Udostępnia zdalny ekran, klawisze i aktualizacje przez przewód lub Bluetooth.",
    "ENABLE_BT_LE": "Włącza funkcje Bluetooth Low Energy obsługiwane przez kontroler JieLi.",
    "ENABLE_BT_PAIRED_ONLY": "Dopuszcza do połączeń szeregowych Bluetooth tylko sparowane urządzenia.",
    "ENABLE_SWAP_PTT": "Zamienia przypisanie PTT-A i PTT-B dla sprzętu z odwróconym okablowaniem.",
    "ENABLE_LCD_SPI": "Używa sprzętowego SPI1 i DMA do obsługi wyświetlacza i pamięci flash.",
    "ENABLE_KEYTEST": "Dodaje test klawiszy w menu i przy uruchamianiu radia.",
    "ENABLE_DEBUGGING": "Dodaje informacje diagnostyczne odczytywane przez przewód.",
    "ENABLE_APP_FMTX": "Dodaje do aplikacji FM nadawanie nośnej, tonu lub identyfikatora Morse’a.",
    "ENABLE_INPUT": "Aplikacje mogą odczytywać klawiaturę i oba PTT oraz obsługiwać przejęte przyciski.",
  },
  appNotes: {
    "ENABLE_APP_SYSINFO": "Akumulator, kalibracja, pamięć flash, kanały i czas pracy. W menu O radiu otwórz klawiszem 1.",
    "ENABLE_APP_HEARD": "Ostatnie odebrane sygnały, czas i długość odbioru. Wybierz wpis, aby przestroić radio.",
    "ENABLE_APP_WEATHER": "Kanały pogodowe NOAA i Kanady. Aplikacja wyszukuje najsilniejszy kanał.",
    "ENABLE_APP_FM": "Odbiornik 64–108 MHz z pamięcią stacji i RDS. Wymaga kompilacji z włączonym FM.",
    "ENABLE_APP_APRS": "Odbiór i podgląd pakietów APRS.",
  },
};

export function label(group, id, fallback) {
  return language === 'pl' ? options[group][id] ?? fallback : fallback;
}

const results = {
  0x00: 'Zakończono. Radio uruchomi się ponownie. Sprawdź ekran startowy.',
  0x01: 'Nic nie zapisano. Obraz nie pasuje do klucza radia. Wyłącz i włącz radio.',
  0x83: 'Radio odrzuciło plik przeznaczony dla innego firmware.',
  0x86: 'Radio ma już ten firmware lub obraz nie może go zastąpić. Pamięć nie została wymazana.',
  0x87: 'Nic nie zapisano. Radio uruchomi zainstalowane oprogramowanie.',
  0x88: 'Program aktualizacji przerwał zapis (0x88).',
  0x8A: 'Nic nie zapisano. Obraz jest przeznaczony dla innej wersji fabrycznej.',
  0x8F: 'Radio odrzuciło obraz z powodu innego układu pamięci flash. Nic nie zainstalowano. Wyłącz i włącz radio. Jeśli ekran pozostanie ciemny, program aktualizacji czeka na właściwy plik. Włącz radio z klawiszem 8 i sprawdź wariant 5RMINI NRF lub NRFB. Jeśli wariant się zgadza, sprawdź wersję fabryczną.',
  0x90: 'Obraz wykracza poza obszar dozwolony do instalacji. Pamięć nie została wymazana.',
};

export function flashResult(text) {
  if (language === 'en') return text;
  const resume = text.endsWith(' ' + RECOVER);
  const detail = resume ? text.slice(0, -RECOVER.length - 1) : text;
  const known = Object.keys(RESULT_TEXT).find(code => RESULT_TEXT[code] === detail);
  const translated = results[known] ?? ({
    'No radio in update mode answered. Nothing was sent that the radio acted on.':
      'Radio nie odpowiedziało w trybie aktualizacji. Nie przesłano danych, które radio mogłoby zapisać.',
    'The radio stopped talking.': 'Radio przestało odpowiadać.',
  })[detail] ?? detail;
  return resume
    ? translated + ' Aktualizacja nie została ukończona. Pozostaw przewód podłączony. Wyłącz radio i włącz je bez naciskania klawiszy. Ekran pozostanie ciemny. Kliknij ponownie Instaluj, używając tych samych plików, aby wznowić zapis.'
    : translated;
}

export function initFlashLocale() {
  const selector = document.getElementById('flash-locale');
  selector.value = language;
  selector.addEventListener('change', () => {
    const url = new URL(location.href);
    url.searchParams.set('lang', selector.value);
    try { localStorage.setItem(key, selector.value); } catch { /* URL carries the selection */ }
    location.assign(url);
  });
  document.documentElement.lang = language;
  if (language === 'en') return;
  for (const element of document.querySelectorAll('[data-i18n]')) {
    const children = [...element.children];
    const parts = page[element.dataset.i18n].split(/\{(\d+)\}/);
    element.replaceChildren(...parts.map((part, i) => i % 2 ? children[Number(part)] : part));
  }
  for (const attr of ['aria-label', 'placeholder']) {
    for (const element of document.querySelectorAll(`[${attr}]`)) {
      const translation = attributes[element.getAttribute(attr)];
      if (translation) element.setAttribute(attr, translation);
    }
  }
}
