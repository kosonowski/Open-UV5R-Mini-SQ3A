# Bluetooth i parowanie

Układ radia obsługuje Bluetooth LE. W standardowej konfiguracji SQ3A radio wymaga sparowania z telefonem lub komputerem. Nazwę używaną podczas wykrywania ustawisz w **SYSTEM → NAZWA RADIA**.

![Ustawienie Bluetooth w menu radia](img/pl/bluetooth.png)

## Menedżer Bluetooth {#the-bluetooth-section}

| Pozycja | Przeznaczenie |
| --- | --- |
| `BLUETOOTH` | Włącza łącze BLE i przywraca je przy rozruchu, jeśli zapis ustawień jest aktywny. |
| `BLE SCAN` | Ustawia urządzenia według siły sygnału. {{MENU}} pokazuje szczegóły, {{1}} zmienia tryb skanowania, {{0}} czyści widok. |
| `BT BEACON` | Rozgłasza nazwę, iBeacon lub adres. {{MENU}} przełącza rozgłaszanie, strzałki ustawiają odstęp. |
| `BT SERIAL` | Terminal szeregowy BLE. {{MENU}} pozwala wpisać wiersz tekstu. |
| `BT CPS` | Programowanie kanałów przez CPS lub CHIRP bez przewodu. |
| `BT INFO` | Adres Bluetooth i możliwości układu. |
| `FIND HUB` | Eksperymentalna sygnalizacja lokalizatora dla pobliskich telefonów z Androidem. Domyślnie wyłączona. |

Pełna lista jest w [katalogu Bluetooth](apps-bluetooth.md).

## Parowanie {#pairing}

1. Włącz **BLUETOOTH → BLUETOOTH**. Jeśli było już włączone, wyłącz je i włącz ponownie. Standardowe okno parowania trwa dwie minuty.
2. Wybierz radio w przeglądarce lub w SQ3A Radio na Androidzie. W systemowym oknie wpisz sześciocyfrowy kod pokazany przez radio.
3. W `BT SERIAL` lub `BT CPS` możesz otworzyć krótsze okno parowania klawiszem {{5}}. Wcześniej sparowane urządzenie zwykle łączy się bez ponownego wpisywania kodu.

Gdy radio odrzuca połączenie, rozłącz inne urządzenie sterujące. W razie błędu zapisanej pary usuń ją w systemowych ustawieniach Bluetooth, otwórz okno parowania ponownie i wpisz bieżący kod.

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
