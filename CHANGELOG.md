# Open UV-5R Mini · SQ3A Edition

## W przygotowaniu · 14 grudnia 2026

Zmiany w SQ3A Edition dla Baofenga UV-5R Mini od wersji bazowej Open UV-5R Mini `v1.0.25`.

### Skanowanie i nasłuch

- **Active Scan z priorytetem A.** Strona A ma pierwszeństwo, a B przegląda kanały oznaczone **SKANUJ KANAŁ** (`SCAN ADD`) w swojej strefie. Bez wybranej strefy lista obejmuje oznaczone kanały z całej pamięci. Podczas odbioru na B radio okresowo sprawdza A. W tym trybie PTT-A korzysta z konfiguracji A, a PTT-B jest zablokowany na ekranie głównym i liście skanu.
- **Lista kanałów pod skrótem.** Na ekranie głównym naciśnij krótko **# (F)**, a potem **MENU**, aby otworzyć **LISTĘ SKANU**. Z listy uruchomisz skan klawiszem **MENU**. Na ekranie głównym przytrzymanie **#** uruchamia lub zatrzymuje zwykły skan albo wstrzymuje i wznawia Active Scan. Listę i skan można też przypisać do klawisza w **MAPIE KLAWISZY**.
- **Regulowana pauza Dual Watch po zmianie A/B.** W **SKANOWANIE → POWRÓT DUAL WATCH** ustawisz od 1 do 15 sekund. Domyślna pauza wynosi **5 sekund bezczynności**. Klawisz, nadawanie i sygnał na wybranej stronie zaczynają odliczanie od nowa. Gdy po przejściu na B rozmowa na A wciąż trwa, radio wróci do jej odbioru po upływie pauzy. B pozostanie wybraną stroną. Ustawienie **WYŁ.** przywraca zwykłe czasy Dual Watch.
- **Opcjonalne dekodowanie DTMF w odbiorze.** W **SYSTEM → DEKODOWANIE DTMF → WYŁ.** można zatrzymać rozpoznawanie cyfr i wywoływanie aplikacji odebranymi kodami. Odebrane tony nadal mogą być słyszalne w rozmowie. Funkcje DTMF podczas nadawania zachowują dotychczasowe działanie.

### Polski interfejs

- **Radiotelefon.** Polskie menu systemowe, pomoc klawiszy, lista skanu i główne komunikaty z polskimi znakami. Język wybiera się w **MENU → SYSTEM → LANGUAGE → POLSKI**.
- **Instalatory.** Instalator w przeglądarce ma wybór **Language / Język**, a instalator na komputerze można uruchomić przez `python tools/uv5r_flasher.py --lang pl`. Wybrany język radia, ustawienie DTMF i czas pauzy Dual Watch są zapamiętywane w kompilacjach z włączonym zapisem.

### APRS i eksperymentalny odbiór YSF

- **APRS SQ3A 1.6.** Dodano domyślny profil **PL/EU 144,800 MHz**, tryb automatyczny zależny od regionu i ręczne ustawienie. Częstotliwość można zmienić w aplikacji APRS lub w **Remote → Tools → APRS FREQUENCY**. W trybie modulacji APRS na ekranie głównym odbiornik pracuje na częstotliwości wybranej strony lub kanału.
- **YSF / C4FM.** Prototyp komputerowy dekoduje nagłówki FICH z próbek WAV po demodulacji. Służy do prób z plikami audio. Uruchomienie dekodera w radiotelefonie pozostaje w przygotowaniu.

### Stan testów

Przeszły testy automatyczne, a kompilacje NRF i NRFB zakończyły się powodzeniem w wersjach zwykłej i debug. W emulatorze sprawdzono między innymi filtr listy skanowania, powrót do rozmowy po pauzie Dual Watch, wyłączenie DTMF i zapis ustawień po restarcie.

Próby opisanych zmian na fizycznym radiu pozostają do wykonania.

[Instrukcja SQ3A](docs/SQ3A.md) · [Plan testów SQ3A](testing.md#sq3a-edition) · [Projekt bazowy Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini)
