# Bluetooth i parowanie

Sterowanie radiem z aplikacji Android i programatora WWW korzysta z Bluetooth LE (BLE). Standardowa konfiguracja wymaga sparowania z telefonem lub komputerem. Nazwę używaną podczas wykrywania ustawisz w **SYSTEM → NAZWA RADIA**.

![Ustawienie Bluetooth w menu radia](img/pl/bluetooth.png)

## Menedżer Bluetooth {#the-bluetooth-section}

| Pozycja | Przeznaczenie |
| --- | --- |
| `BLUETOOTH` | Włącza łącze BLE i przywraca je przy rozruchu, jeśli zapis ustawień jest aktywny. |
| **PAROWANIE BT** | Pokazuje nazwę radia. Wyszukiwanie trwa do dwóch minut. Kiedy urządzenie rozpocznie parowanie, radio pokazuje sześciocyfrowy PIN aktywnej próby. **MENU** ponawia zakończoną próbę, a **EXIT** zamyka ekran. |
| **AKTYWNE ŁĄCZA** | Pokazuje stan bieżącego połączenia, jego adres BLE, szyfrowanie i identyfikator pary. |
| **SPAROWANE URZ.** | Pokazuje do ośmiu par zapisanych w radiu. Znak > wskazuje parę używaną w bieżącym połączeniu. |
| **ZGODNOŚĆ BLE** | Przy włączonym Bluetooth rozgłasza nazwę i stały adres, aby Windows mógł ponownie odnaleźć sparowane radio po zamknięciu okna parowania. Ustawienie jest domyślnie wyłączone. |
| `BLE SCAN` | Ustawia urządzenia według siły sygnału. {{MENU}} pokazuje szczegóły, {{1}} zmienia tryb skanowania, {{0}} czyści widok. |
| `BT BEACON` | Rozgłasza nazwę, iBeacon lub adres. {{MENU}} przełącza rozgłaszanie, strzałki ustawiają odstęp. |
| `BT SERIAL` | Terminal szeregowy BLE. {{MENU}} pozwala wpisać wiersz tekstu. |
| `BT CPS` | Programowanie kanałów przez CPS lub CHIRP bez przewodu. |
| `BT INFO` | Adres Bluetooth i możliwości układu. |
| `FIND HUB` | Eksperymentalna sygnalizacja lokalizatora dla pobliskich telefonów z Androidem. Domyślnie wyłączona. |

Pełna lista jest w [katalogu Bluetooth](apps-bluetooth.md).

## Parowanie {#pairing}

1. Wybierz w radiu **MENU → BLUETOOTH → PAROWANIE BT**. W starszym firmware okno otwiera ponowne włączenie Bluetooth.
2. Przy aktywnym połączeniu radio pyta o rozłączenie. **MENU** potwierdza i rozpoczyna wyszukiwanie, gdy łącze zostanie zamknięte. **EXIT** pozostawia aktywne połączenie. Telefon i komputer zachowują zapisane pary. Radio obsługuje jedną aktywną sesję sterowania naraz.
3. Wybierz nazwę radia w Chrome, Edge albo w aplikacji **Baofeng UV5R**. W systemowym oknie wpisz sześciocyfrowy kod z ekranu radia. Jeżeli system zakończy próbę, naciśnij **MENU** na radiu i wpisz PIN z nowej próby.

Jeżeli radio znika z listy Chrome po zakończeniu parowania, włącz **MENU → BLUETOOTH → ZGODNOŚĆ BLE**. Przy kolejnych połączeniach zostaw Bluetooth włączony i wybierz radio w programatorze. W tym trybie nazwa i stały adres są widoczne dla pobliskich urządzeń, a sterowanie nadal wymaga zapisanej pary.

Gdy radio odrzuca połączenie, rozłącz inne urządzenie sterujące i zamknij na nim aplikację lub kartę, która automatycznie wznawia połączenie. W razie błędu zapisanej pary usuń ją w systemowych ustawieniach Bluetooth, otwórz okno parowania ponownie i wpisz bieżący kod. Ekran **Dane Bluetooth** służy do diagnostyki.

Radio wpisuje parę na listę po zakończeniu parowania albo po pierwszym szyfrowanym połączeniu po aktualizacji. Identyfikator pary pozostaje ten sam, kiedy telefon zmienia prywatny adres BLE. Ponowne parowanie może utworzyć kolejny identyfikator. Usunięcie pary w telefonie nie usuwa wpisu z historii radia. Strzałki przełączają aktywne łącze, zapisane pary i diagnostykę.

## Łącze podczas nadawania {#while-transmitting}

Bez aktywnego połączenia radio ogranicza rozgłaszanie BLE podczas nadawania. Aktywne połączenie pozostaje dostępne. W niektórych warunkach krótkie impulsy mogą być słyszalne w torze audio.

## Zastosowania Bluetooth {#what-bluetooth-is-for}

| Zadanie | Jak rozpocząć |
| --- | --- |
| Programowanie kanałów z przeglądarki | Włącz Bluetooth albo `BT CPS`, następnie wejdź w **Narzędzia**. |
| Programowanie przez CHIRP | Otwórz `BT CPS`, na komputerze użyj `tools/ble_serial.py`. |
| Sterowanie i podgląd ekranu | Włącz połączenie i otwórz **Sterowanie**. W razie potrzeby użyj `BT SERIAL`. |
| Instalowanie i aktualizacja modułów | Połącz się i wejdź w **Aplikacje**. |
| Bitchat | Uruchom aplikację Bitchat z aktywnym Bluetooth. |

Projekt bazowy sprawdził zdalne sterowanie oraz aktualizacje modułów na komputerze połączonym z radiem. Część scenariuszy CHIRP zweryfikowano na komputerze i w emulatorze. Zachowanie zależy od sterownika i systemu telefonu.
