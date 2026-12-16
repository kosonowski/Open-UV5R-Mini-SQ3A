# Programator i sterowanie

| Widok | Przeznaczenie |
| --- | --- |
| [Instalator](../flash.html?lang=pl) | Buduje wybraną wersję systemu i przygotowuje instalację przewodem K1. |
| [Aplikacje](../remote.html?lang=pl#apps) | Przeglądanie, dodawanie, aktualizowanie i usuwanie modułów. |
| [Narzędzia](../remote.html?lang=pl#tools) | Kanały, strefy, przemienniki, VFO, DTMF, ustawienia i obraz startowy. |
| [Sterowanie](../remote.html?lang=pl#remote) | Ekran radia, klawiatura i odczyt stanu. |
| [Kreator](../remote.html?lang=pl#make) | Edytor i kompilator modułów w C. |

## Instalacja firmware {#flashing}

[Instalacja firmware](install.md) opisuje dobór wariantu oraz kopię zapasową. Instalator sprawdza typ fabrycznego pliku i obecność przewodowego trybu aktualizacji w przygotowanym obrazie.

## Katalog aplikacji {#the-apps-page}

Połącz radio przez przewód lub BLE. Katalog pokazuje moduły obecne, dostępne i wymagające aktualizacji. Wybierz pozycje i użyj **Wyślij zmiany do radia**. Szczegóły opisuje [Aktualizacja systemu i aplikacji](updates.md).

## Programator kanałów i stref {#the-cps-channels-and-zones}

Przycisk **Odczytaj z radia** pobiera zawartość pamięci radia do roboczej listy. Możesz też otworzyć lokalną kopię lub wczytać plik CSV zgodny z CHIRP. **Zapisz w radiu** pokazuje planowane zmiany, przesyła zmienione bloki i odczytuje je do porównania. Dane kalibracji są poza obszarem zapisu CPS.

Odczyt lub zapis automatycznie wybudza ekran radia i pokazuje kierunek transferu oraz liczbę przesłanych bajtów. Wgrywanie obrazu startowego i czcionki pokazuje również pasek postępu.

Po połączeniu przez przewód lub Bluetooth strona domyślnie pyta o pobranie kanałów, stref, ustawień, DTMF i VFO. Zaznacz **Następnym razem importuj automatycznie**, aby odczyt uruchamiał się bez pytania. W **Narzędzia → Po połączeniu z radiem** możesz wrócić do pytania albo wybrać odczyt ręczny. Wybór jest zapisywany w przeglądarce. Odczyt po połączeniu zachowuje lokalne zmiany w kopii roboczej.

W trakcie pobierania karta przy dolnej krawędzi pokazuje etap i procent odczytu. Widać ją także podczas przewijania. Potwierdzenie pojawia się po przygotowaniu danych w edytorze i znika po chwili. Komunikat o błędzie lub rozłączeniu możesz zamknąć samodzielnie.

- **Przesunięcie.** Wybierz w tabeli −7,6, −0,6, 0, +0,6 lub +7,6 MHz. Opcja **Własne…** przyjmuje kropkę lub przecinek. Wpisz wartość ze znakiem i zatwierdź przez Enter. Dla SR3PO przy RX 439,200 MHz wybór −7,6 daje TX 431,600 MHz. Wiersz tylko do odbioru ma oznaczenie RX.
- **Kolejność.** Przeciągnij uchwyt z sześcioma kropkami. Pozioma linia pokazuje miejsce wstawienia. Zaznacz kilka kanałów i przeciągnij jeden z nich, aby przenieść całą grupę. Esc anuluje ruch, a **Cofnij** odwraca ostatnią zmianę.
- **Kanały.** Kliknięcie uchwytu otwiera wybór numeru. Przyciski **Przenieś w górę** i **Przenieś w dół** zmieniają pozycję o jeden numer. **Przenieś na pozycję** zamienia pojedynczy kanał z zajętym miejscem docelowym lub wstawia zaznaczoną grupę jako blok. Ustawienia i strefy podążają za kanałem. Indywidualne wybory Multiwatch są przypisane do numerów pamięci. Operacje można cofać.
- **Przemienniki.** Filtruj bazę FM po znaku, miejscowości, lokatorze, częstotliwości i paśmie. Zaznacz wpisy i dodaj je do roboczej listy. Edytor używa wolnych miejsc i pomija duplikaty. **Tylko odbiór** przygotowuje wpis bez częstotliwości nadawania. Źródło i data kopii są widoczne w katalogu.
- **Strefy i kopie.** Dodawaj kanały do stref, eksportuj listę do CSV lub zapisz własną kopię CPS przed zmianą pamięci.

## CHIRP {#chirp}

Sterownik UV-5R Mini może programować radio przewodem z prędkością 115200 b/s lub przez `BT CPS` i lokalny adapter portu szeregowego BLE. Kanały, nazwy i tony mają układ zgodny z pamięcią fabryczną. Używaj jednego programu na danym porcie.

## Zdalne sterowanie {#remote-control}

Zakładka **Sterowanie** odczytuje stan, pokazuje ekran i udostępnia klawisze z komputera lub telefonu. Przewodowy monitor przyjmuje także polecenia tekstowe:

```text
python tools/radiomon.py serve --port COM7
python tools/radiomon.py send "state"
python tools/radiomon.py send "screen"
python tools/radiomon.py send "key MENU"
```

`tools/radio_mcp.py` udostępnia monitor przez MCP. `tools/ble_serial.py` udostępnia lokalny port TCP nad łączem szeregowym BLE, a `tools/cable_bridge.py` łączy się z przewodem podpiętym do innego komputera. Zamknij monitor przed użyciem CHIRP lub instalatora na tym samym porcie.

## Ustawienia i kompilacje diagnostyczne {#settings-from-the-page}

W **Narzędzia → Radiotelefon** zmienisz ustawienia menu i obraz startowy. Zmiany zapisują te same pola co menu radia. Kompilacje z `ENABLE_DEBUGGING=1` dodają odczyt przyczyn awarii, ślad pracy odbiornika FM oraz operacje diagnostyczne pamięci i rejestrów. Wersja zwykła udostępnia stan, klawisze, ustawienia i obraz.
