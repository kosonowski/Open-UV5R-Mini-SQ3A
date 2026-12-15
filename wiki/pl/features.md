# Funkcje i stan testów

Oznaczenia z projektu bazowego odnoszą się do zakresu testów poszczególnych funkcji. Próba jednej sztuki radia nie obejmuje wszystkich wariantów ani wszystkich ustawień.

| Znacznik | Znaczenie |
| --- | --- |
| [[have]] | Próba na fizycznym egzemplarzu w projekcie bazowym. |
| [[pc]] | Sprawdzenie na komputerze lub w emulatorze. |
| [[exp]] | Funkcja eksperymentalna. |
| [[todo]] | Plan lub częściowa implementacja. |

## Praca radia {#everyday-radio}

| Funkcja | Stan projektu bazowego | Zakres |
| --- | --- | --- |
| Odbiór, blokada szumów, miernik, audio | [[have]] | Osobne ustawienia A i B. |
| Nadawanie i blokada pasm | [[have]] | Osobne PTT-A i PTT-B, profile w [menu ukrytym](hidden.md). |
| Pamięć kanałów, CTCSS i DCS | [[pc]] | 999 rekordów, nazwy, tony i skan tonów. |
| DTMF | [[pc]] | Wysyłka, odbiór i identyfikator PTT. |
| Skanowanie i strefy | [[pc]] | Zakres VFO, oznaczone kanały, wznowienie `TIME`, `CARRIER`, `SEARCH`. |
| Miernik mikrofonu, Dual Watch, zielona dioda czuwania | [[have]] | Pokazuje poziom nadawania, sprawdza drugą stronę, sygnalizuje czuwanie. |
| Radiofonia FM w VFO i aplikacji | [[have]] | Odbiór FM i RDS, pamięć stacji w aplikacji. |
| Odbiór AM i USB | [[pc]] | AM FIX i dokładniejszy krok strojenia USB. |
| Oszczędzanie energii i ochrona po awarii | [[pc]] | Uśpienie, reakcja na rozładowanie, watchdog i awaryjny rozruch bez modułów. |

## Moduły i tryby odbioru {#apps-and-modes}

| Funkcja | Stan projektu bazowego | Zakres |
| --- | --- | --- |
| Odbiór rozmowy podczas pracy aplikacji | [[have]] | Priorytet odbioru i powrót do aplikacji po rozmowie. |
| Bateria | [[pc]] | Napięcie i procent, kalibracja, wykres poziomu, czas TX/RX/czuwania i prognoza na podstawie trendu od włączenia. |
| Bitchat w tle | [[have]] | Powiadomienia z symbolem koperty. |
| FREQ COPY, widmo, miernik, lista kanałów, Wąż | [[have]] | Próby w projekcie bazowym, częściowo sprzed przeniesienia aplikacji do zewnętrznej flash. |
| Aplikacje do 48 KB i MODULATION | [[pc]] | Moduły zewnętrzne oraz tryby oferowane w menu modulacji. |
| APRS SQ3A | [[pc]] | Emulator potwierdził listę stacji, odbiór wiadomości, kontrolę FCS i binarny odbiór TNC. Odbiór w eterze wymaga dalszych prób. |

## Bluetooth {#bluetooth}

| Funkcja | Stan projektu bazowego |
| --- | --- |
| Skaner, beacon, adres, parowanie i port szeregowy | [[have]] |
| Sterowanie i aktualizacje z komputera po BLE | [[have]] |
| CHIRP przez adapter BLE | [[pc]] |
| FIND HUB | [[exp]] |

## Komputer i aktualizacje {#cable-computer-and-updates}

| Funkcja | Stan projektu bazowego |
| --- | --- |
| Tryb aktualizacji przewodowej, podstawowy instalator przeglądarkowy | [[have]] |
| Wymiana aplikacji i systemu w działającym radiu | [[have]] |
| CPS i podgląd ekranu przez przewód lub BLE | [[have]] |
| CHIRP przewodem, zmiana ekranu startowego i kompilator modułów w przeglądarce | [[pc]] |

W SQ3A sprawdzono w przeglądarce przenoszenie kanałów, cofanie zmian i dodawanie przemienników. Testy programatora obejmują kopię roboczą i symulowaną komunikację. Zapis tych zmian na fizycznym urządzeniu pozostaje do sprawdzenia.

## Funkcje SQ3A w przygotowaniu {#not-there-yet}

[[todo]] Plan obejmuje nasłuch APRS na osobnej częstotliwości w przerwach pracy VFO oraz dwukierunkową integrację TNC KISS. Aktualny interfejs monitora odczytuje ramki. Przełączanie jednego odbiornika między kanałami może powodować utratę ramek zaczynających się podczas pobytu na innej częstotliwości. [Projekt TNC KISS i APRS](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/KISS-APRS-SQ3A.md) opisuje etapy i pomiary. [Historia zmian](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/CHANGELOG.md) zawiera aktualny stan Multiwatch, baterii, polskich etykiet i programatora.
