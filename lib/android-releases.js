// Android app versions, newest first. These entries are independent of firmware releases.
export default [
  {
    version: '0.2.19',
    pl: { topic: 'Programator offline z v2.1.5', changes: [
      'Pakiet zawiera aktualny katalog dodatków i firmware v2.1.5.',
      'Diagnostyka APRS działa podczas pomiaru RX, a narzędzia obejmują kopię i przywracanie danych radia.',
    ] },
    en: { topic: 'Offline programmer with v2.1.5', changes: [
      'The bundle includes the current add-on catalog and firmware v2.1.5.',
      'APRS diagnostics can run during RX capture, and Tools includes radio backup and restore.',
    ] },
  },
  {
    version: '0.2.18',
    pl: { topic: 'Aktualizacja programatora offline', changes: [
      'Pakiet offline zawiera firmware S.1.2.2 i Miernik S 2.0 z wykresem.',
      'Programator pokazuje podgląd nowego miernika i możliwość zastąpienia starszej kopii.',
    ] },
    en: { topic: 'Offline programmer update', changes: [
      'The offline package includes firmware S.1.2.2 and Signal Meter 2.0 with a history graph.',
      'The programmer previews the new meter and can replace an older installed copy.',
    ] },
  },
  {
    version: '0.2.17',
    pl: { topic: 'Wspólny programator i praca offline', changes: [
      'Programator WWW otwiera się od razu. Kanały, strefy, kopie i dołączony katalog działają także bez internetu.',
      'Usługa Androida utrzymuje połączenie z radiem w tle i ponawia je po utracie zasięgu. Aktualizacja firmware ma pełnoekranowy postęp.',
    ] },
    en: { topic: 'Shared programmer and offline use', changes: [
      'The web programmer opens directly. Channels, zones, backups and the bundled catalogue also work offline.',
      'An Android service keeps the radio session in the background and retries after a connection loss. Firmware updates use a full-screen progress view.',
    ] },
  },
  {
    version: '0.2.16',
    pl: { topic: 'Diagnostyka radia i aktualizacje dodatków', changes: [
      'Zakładka Diagnostyka pokazuje na żywo pomiary APRS i dziennik komunikacji z radiem.',
      'Połączenie i transfery działają przy przełączaniu widoków. Dodatki można aktualizować w zakładce Aktualizacje.',
    ] },
    en: { topic: 'Radio diagnostics and add-on updates', changes: [
      'Diagnostics shows live APRS measurements and a radio communication log.',
      'Connections and transfers continue between views. The Updates tab can install add-on updates.',
    ] },
  },
  {
    version: '0.2.15',
    pl: { topic: 'Lista dodatków i edycja kanałów', changes: [
      'Dodatki mają widok listy i pozwalają odświeżyć stan instalacji z radia.',
      'Programator udostępnia pływający pasek zaznaczenia kanałów i ustawienie Oznaczenie VFO w firmware S.1.45.',
    ] },
    en: { topic: 'Add-on list and channel editing', changes: [
      'Add-ons have a list view and can refresh installed status from the radio.',
      'The programmer has a floating channel selection bar and supports VFO Highlight in firmware S.1.45.',
    ] },
  },
  {
    version: '0.2.14',
    pl: { topic: 'Wygląd i katalog dodatków', changes: [
      'Programator używa nazwy Wygląd dla sekcji ustawień ekranu.',
      'Katalog prezentuje aplikację Przemienniki.',
    ] },
    en: { topic: 'Appearance and add-ons', changes: [
      'The programmer uses Appearance for the screen settings section.',
      'The catalogue features the Repeaters app.',
    ] },
  },
  {
    version: '0.2.13',
    pl: {
      topic: 'Nowy adres serwisu i ekran startowy',
      changes: [
        'Aplikacja pobiera aktualizacje i katalog dodatków z uv5r.sq3a.pl.',
        'Ustawienia ekranu startowego obsługują logo projektu i przejście od razu do VFO.',
      ],
    },
    en: {
      topic: 'New project address and startup screen',
      changes: [
        'The app loads updates and the add-on catalogue from uv5r.sq3a.pl.',
        'Startup settings include the project logo and direct VFO startup.',
      ],
    },
  },
  {
    version: '0.2.12',
    pl: {
      topic: 'Ustawienia wyświetlania i dźwięku TOT',
      changes: [
        'Programator obsługuje podział na Wyświetlanie i System w firmware S.1.42.',
        'Uzupełniono polską nazwę Styl ikon VFO oraz opis przełącznika Dźwięk TOT.',
      ],
    },
    en: {
      topic: 'Display settings and TOT sound',
      changes: [
        'The programmer supports the Display and System sections in firmware S.1.42.',
        'The TOT sound switch has a label and help text in both languages.',
      ],
    },
  },
  {
    version: '0.2.11',
    pl: {
      topic: 'Instalacja i usuwanie dodatków',
      changes: [
        'Katalog pokazuje dostępne operacje po sprawdzeniu zgodności z radiem.',
        'Instalacja i usuwanie pokazują instrukcję potwierdzenia na radiu. Pasek postępu pozostaje widoczny przy przewijaniu.',
        'Dodatek Przemienniki ma powiększany zrzut ekranu po polsku i angielsku.',
      ],
    },
    en: {
      topic: 'Installing and removing add-ons',
      changes: [
        'The catalogue shows the available actions after checking compatibility with the radio.',
        'Installing and removing add-ons show how to confirm on the radio. Transfer progress remains visible while scrolling.',
        'The Repeaters add-on has an enlargeable screenshot in Polish and English.',
      ],
    },
  },
  {
    version: '0.2.10',
    pl: {
      topic: 'Korekta głośności RX i widok na telefonie',
      changes: [
        'Programator pozwala ustawić korektę głośności RX od −7 do +7 dla poszczególnych kanałów w firmware S.1.40.',
        'Przyciski edycji kanałów mieszczą się na wąskim ekranie. Podczas importu danych widać etap i procent pobierania.',
        'Katalog porządkuje dodatki według zastosowania. Uzupełniono polskie etykiety ustawień radia.',
      ],
    },
    en: {
      topic: 'RX volume correction and mobile layout',
      changes: [
        'The programmer can set a per-channel RX volume correction from −7 to +7 with firmware S.1.40.',
        'Channel editing controls fit narrow screens. Data import shows the current step and percentage.',
        'The add-on catalogue groups tools by purpose. More radio settings are available in Polish.',
      ],
    },
  },
  {
    version: '0.2.9',
    pl: {
      topic: 'Programator radia i aktualizacje',
      changes: [
        'W oknie Bluetooth pojawiły się przyciski Sparuj i Anuluj. Podgląd ekranu radia odświeża się niezależnie od klawiatury.',
        'Programator kanałów, stref i ustawień korzysta z połączenia aplikacji przez USB lub Bluetooth LE. Udostępnia też katalog dodatków.',
        'Aplikacja sprawdza aktualizacje APK, a programator po połączeniu sprawdza wersję firmware radia.',
      ],
    },
    en: {
      topic: 'Radio programmer and updates',
      changes: [
        'The Bluetooth dialog adds Pair and Cancel buttons. The radio display refreshes independently of the keypad.',
        'The channel, zone and settings programmer uses the app’s USB or Bluetooth LE connection. It also provides the add-on catalogue.',
        'The app checks for APK updates, and the programmer checks radio firmware after connecting.',
      ],
    },
  },
  {
    version: '0.2.8',
    pl: { topic: 'Polska etykieta Multiwatch', changes: ['Dodano polską nazwę ustawienia czasu pomijania kanału w Multiwatch.'] },
    en: { topic: 'Polish Multiwatch label', changes: ['Added the Polish label for the Multiwatch channel skip time setting.'] },
  },
  {
    version: '0.2.7',
    pl: {
      topic: 'Wykrywanie Bluetooth i ikona aplikacji',
      changes: [
        'Poprawiono wyszukiwanie radia przez Bluetooth LE i uzupełniono komunikaty o błędach połączenia oraz parowania.',
        'Aplikacja dostała pikselową ikonę radiotelefonu w miętowej i ciemnozielonej palecie.',
      ],
    },
    en: {
      topic: 'Bluetooth discovery and app icon',
      changes: [
        'Improved Bluetooth LE radio discovery and added more detail to connection and pairing errors.',
        'The app has a pixel-art radio icon in mint and dark green.',
      ],
    },
  },
  {
    version: '0.2.6',
    pl: {
      topic: 'Baofeng UV5R i poprawki parowania',
      changes: [
        'Zmieniono nazwę aplikacji na Baofeng UV5R i poprawiono uruchamianie oraz wybór polskich napisów przy angielskim języku systemu.',
        'Aplikacja czeka na wynik parowania w systemie Android przed otwarciem połączenia do sterowania radiem.',
      ],
    },
    en: {
      topic: 'Baofeng UV5R and pairing fixes',
      changes: [
        'Renamed the app to Baofeng UV5R and fixed startup and Polish labels on phones set to English.',
        'The app waits for Android to finish pairing before opening the radio control connection.',
      ],
    },
  },
  {
    version: '0.2.5',
    pl: {
      topic: 'Komunikaty radia po polsku',
      changes: ['Aplikacja tłumaczy komunikaty odmowy wykonania poleceń. Podgląd LCD używa języka ustawionego w radiu.'],
    },
    en: {
      topic: 'Polish radio messages',
      changes: ['The app translates radio command refusals into Polish. The LCD preview follows the language selected on the radio.'],
    },
  },
  {
    version: '0.2.4',
    pl: { topic: 'Motyw systemowy', changes: ['Interfejs aplikacji dopasowuje jasny lub ciemny motyw do ustawień Androida.'] },
    en: { topic: 'System theme', changes: ['The app follows the light or dark theme selected in Android.'] },
  },
  {
    version: '0.2.3',
    pl: { topic: 'Ustawienia wyglądu', changes: ['Dodano w aplikacji wybór motywu oraz pięć gotowych palet SQ3A.'] },
    en: { topic: 'Appearance settings', changes: ['Added an app theme picker and five SQ3A colour presets.'] },
  },
  {
    version: '0.2.2',
    pl: {
      topic: 'Polskie ustawienia i skrót do skanowania',
      changes: [
        'Uzupełniono tłumaczenia ustawień i odpowiedzi radia. Polskie pola częstotliwości przyjmują przecinek dziesiętny.',
        'W widoku klawiatury opisano skrót # / F, a następnie MENU do otwarcia listy skanowania.',
      ],
    },
    en: {
      topic: 'Polish settings and scan list shortcut',
      changes: [
        'Added translations for radio settings and replies. Polish frequency fields accept a decimal comma.',
        'The keypad view explains how to open the scan list with # / F followed by MENU.',
      ],
    },
  },
  {
    version: '0.2.1',
    pl: {
      topic: 'Parowanie PIN i wybór języka',
      changes: ['Dodano instrukcję parowania PIN, szczegółowe komunikaty Bluetooth oraz wybór języka z polskim jako domyślnym.'],
    },
    en: {
      topic: 'PIN pairing and language selection',
      changes: ['Added a PIN pairing guide, more detailed Bluetooth messages and a language selector with Polish as the default.'],
    },
  },
  {
    version: '0.2.0',
    pl: {
      topic: 'Monitor odebranych pakietów APRS',
      changes: [
        'Dodano podgląd ostatniej poprawnej ramki APRS odebranej przez zgodne firmware.',
        'W wersji rozwojowej dodano kodek KISS i sprawdzono oba kierunki transportu z symulowanym TNC.',
      ],
    },
    en: {
      topic: 'APRS packet monitor',
      changes: [
        'Added a view of the last valid APRS frame received by compatible firmware.',
        'This development build added a KISS codec and tested both transport directions with a simulated TNC.',
      ],
    },
  },
  {
    version: '0.1.0',
    pl: {
      topic: 'Pierwsza wersja rozwojowa',
      changes: ['Pierwsze SQ3A Radio obsługiwało Bluetooth LE i USB, podgląd ekranu, klawiaturę, ustawienia oraz przekazywanie pozycji GPS telefonu do radia na potrzeby APRS.'],
    },
    en: {
      topic: 'First development build',
      changes: ['The first SQ3A Radio app supported Bluetooth LE and USB, radio display and keypad access, settings, and sending the phone’s GPS position to the radio for APRS.'],
    },
  },
];
