# Instalacja firmware

Oprogramowanie korzysta z istniejącego zapisu kanałów, ustawień i kalibracji. Przed przygotowaniem obrazu dopasuj wariant sprzętu i wykonaj kopię zapasową.

## Rozpoznanie radia {#which-of-the-two-radios-you-have}

W **MENU → O radiu** sprawdź wersję sprzętu i fabrycznego firmware. Przytrzymaj {{8}} podczas włączania radia, aby zobaczyć `5RMINI NRF` lub `5RMINI NRFB`. Oznaczenie `Hardware:V1.7` występuje w obu wariantach. Różnią się układem pamięci.

| Oznaczenie | Fabryczny firmware | Prace projektu bazowego |
| --- | --- | --- |
| `5RMINI NRF` | V0.27 | Używany na fizycznym radiu. |
| `5RMINI NRFB` | V0.04 | Sprawdzono rozruch jednej sztuki. |
| `5RMINI NRFB` | V0.05 | SQ3A potwierdził działanie na jednym egzemplarzu V1.7. |

Używaj wariantu obrazu zgodnego z radiem. NRFB V0.04 i V0.05 korzystają z tych samych źródeł SQ3A, lecz mają różne fabryczne pliki instalacyjne. Podanie V0.04 radiu fabrycznie pracującemu na V0.05 może uniemożliwić rozruch. Sprzęt oznaczony V1.0 wymaga osobnego sprawdzenia wariantu. W [zgłoszeniu projektu bazowego](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/issues/62) odnotowano zamienione klawisze PTT i trudność z uzyskaniem fabrycznego obrazu do powrotu.

## Kopia zapasowa {#back-up-the-radio-first}

Zachowaj pełny zrzut pamięci, w tym kalibrację swojego egzemplarza. Kalibracja jest przypisana do konkretnego radia. [Instrukcja zrzutu pamięci](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/docs/DUMP.md) opisuje zawartość kopii. Oddzielnie możesz zachować kopię kanałów z [programatora CPS](computer.md#the-cps-channels-and-zones).

## Dwie drogi instalacji {#two-ways-to-install}

- **Instalator w przeglądarce.** Otwórz [Instalator](../flash.html?lang=pl) w Chrome lub Edge na komputerze. Wybierz wariant i wersję, wczytaj pliki właściwe dla radia, a potem wybierz funkcje lub własny obraz BIN. Instalator weryfikuje zestaw plików i kompiluje lokalnie w przeglądarce.
- **Własna kompilacja.** [Dokumentacja kompilacji](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/BUILDING.md) opisuje narzędzia oraz `make ufw` z właściwym fabrycznym plikiem. Obraz BIN SQ3A można również udostępnić instalatorowi przez opcję **Mój plik**.

## Gdy przycisk Instaluj jest nieaktywny

Sprawdź komunikat przy przycisku w kroku 4. Nawet po kompilacji instalator potrzebuje właściwego fabrycznego pliku i poprawki programu rozruchowego. Gdy obraz przejdzie kontrolę, pozostają potwierdzenia pod instrukcją, w tym zgoda na ryzyko, informacja o NRFB dla tego wariantu oraz kopia flash i możliwość odzyskania przez ROM, jeśli strona o nie pyta. Otwórz instalator przewodowy w osobnej karcie Chrome lub Edge na komputerze. Wybór portu następuje po kliknięciu przycisku **Instaluj**.

## Tryb aktualizacji {#the-update-mode}

Tryb przewodowy uruchamia się przez **PTT-A + `=` przy włączaniu radia**. Obsługuje go instalator i `tools/uv5r_flasher.py`. W tym trybie UART korzysta z pinów USB układu, RX z pinu 61 (`D+`), a TX z pinu 62 (`D-`). Przy przerwanym zapisie wybierz procedurę odpowiadającą stanowi urządzenia w [pomocy](help.md#the-flash-stopped-part-way).

## Pierwszy rozruch {#the-first-start}

Radio odczytuje dotychczasowe ustawienia, w tym blokadę szumów, dźwięk klawiszy i VFO. Gdy brak zapisanych ustawień, ekran startowy stroi VFO na 145,520 MHz. {{MENU}} otwiera sekcje i zatwierdza wybór, a {{EXIT}} wychodzi. Strzałki przewijają. Numer wprowadzony w menu prowadzi bezpośrednio do wybranej pozycji.

Polski interfejs wybierzesz w **SYSTEM → LANGUAGE → POLSKI**. Zobacz [menu](menu.md) i [klawisze](keys.md). Plan nadawania zależy od regionu i blokady skonfigurowanej w [menu ukrytym](hidden.md).
