# Open UV-5R Mini · SQ3A Edition

Gałąź `sq3a` zaczyna się od tagu `v1.0.25`, commit `b0f95b543434d31e04a11fdf6066faa61e55f77b`. Gałąź `main` śledzi upstream. Porównanie z upstream `91d9bc2` wykazało osobne zmiany w AM, wyglądzie i czasowym pomijaniu kanałów zwykłego skanu. SQ3A wykorzystuje listę pomijanych kanałów z punktu wyjścia.

Autorzy projektu bazowego i jego aplikacji. [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini), [UV-5R-Mini-Apps](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps).

## Język polski

- **Instalator w przeglądarce**. Otwórz `flash.html` i wybierz **Polski** w polu **Language / Język**. Przy pierwszym otwarciu instalator odczytuje język przeglądarki. Wybór można zmienić później. Przełączenie języka otwiera ponownie stronę i resetuje wybrane pliki oraz potwierdzenia ryzyka. Instalator domyślnie wybiera aktualną wersję gałęzi `sq3a`, gdy znajduje ją w katalogu wersji.
- **Instalator na komputerze**. Polecenie `python tools/uv5r_flasher.py --lang pl` otwiera polskie okno. Bez parametru wybiera język z ustawień systemowych. Dzienniki protokołu, interfejs CLI i szczegóły błędów bibliotek pozostają po angielsku.
- **Radiotelefon**. W angielskim menu wybierz **MENU → SYSTEM → LANGUAGE → POLSKI**. Powrót przez **MENU → SYSTEM → JĘZYK → ENGLISH**. W kompilacjach z zapisem i sprawną pamięcią flash język jest zapamiętywany w osobnym rekordzie SQ3A. Obsługę polskich znaków mają menu systemowe, pomoc, lista skanowania i polskie komunikaty na ekranie głównym. Komunikaty trybu odzyskiwania, niezależnych aplikacji i angielskie identyfikatory Remote Tools nie zmieniają języka razem z menu radia.

## Active Scan

Na ekranie głównym wybierz **MENU → SCAN → WATCH MODE → ACTIVE SCAN**. Opcja jest też dostępna w Remote → Tools i w dotychczasowym skrócie WATCH MODE. Ustaw strefę po stronie B, jeśli chcesz ograniczyć listę. A otrzymuje priorytet, B przegląda kanały oznaczone **SCAN ADD** z tej strefy. Skan pomija puste wpisy, częstotliwości spoza odbiornika, kanały z modulacją aplikacji, FM radio i pozycje pomijane przez zwykły skan. Squelch 0 na skanowanym kanale B staje się na czas podglądu squelchem 1.

1. Na ekranie głównym krótko naciśnij **# (F)**, a potem **MENU**, aby otworzyć **LISTĘ SKANU**. Listę przewijają strzałki. **MENU** uruchamia skan, **#** przełącza go, a **EXIT** wraca do ekranu głównego bez zmiany ręcznej pauzy. W trybie Active Scan lista pokazuje kwalifikujące się kanały strefy B. W pozostałych trybach pokazuje kanały wybranej strony. Zwykły skan VFO nadal przebiega po częstotliwościach.
2. Na ekranie głównym przytrzymaj **#**, aby uruchomić lub zatrzymać zwykły skan bądź wstrzymać lub wznowić Active Scan. Ręczna pauza Active Scan trwa do wznowienia, zmiany trybu odsłuchu lub restartu.
3. W **SYSTEM → MAPA KLAWISZY** wybierz akcję **LISTA SKANU** albo **SKANOWANIE** dla wybranego skrótu, np. podwójnego naciśnięcia **=**. Zaznaczenie kanału do skanu zmienia się z zaprogramowanego kanału przez **KANAŁ → SKANUJ KANAŁ**.

| Tryb | Widok i odbiór |
| --- | --- |
| SINGLE VFO / JEDNO VFO | Widać wybraną stronę A lub B i tylko ona jest odbierana. |
| SINGLE WATCH / POJEDYNCZY ODSŁUCH | Widać obie strony. Odbierana jest wyłącznie strona wybrana przyciskiem A/B. |
| DUAL WATCH / PODWÓJNY ODSŁUCH | Widać obie strony. Odbiornik sprawdza je na przemian. |
| ACTIVE SCAN / AKTYWNY SKAN | A ma pierwszeństwo, a B przegląda listę kanałów, kiedy odbiornik może jej użyć. |

### Pauza po ręcznym A/B

W **SKANOWANIE → POWRÓT DUAL WATCH** (`DW RESUME`) ustaw od 1 do 15 sekund i zatwierdź przez **MENU**. Domyślne ustawienie to 5 sekund. **WYŁ.** przywraca zwykłe czasy Dual Watch. Po ręcznej zmianie strony w trybie **PODWÓJNY ODSŁUCH** radio zostaje na wybranej stronie do upływu tego czasu. Naciśnięcie klawisza, nadawanie i sygnał na wybranej stronie zaczynają odliczanie od nowa. Po upływie ciszy radio sprawdza drugą stronę i odtwarza trwającą tam rozmowę. Na przykład po przejściu z A na B nadal wybrana będzie strona B, także wtedy, gdy odbierasz rozmowę na A podczas podwójnego nasłuchu. Ustawienie dotyczy `DUAL WATCH`.

### Dekoder DTMF

W **SYSTEM → DEKODOWANIE DTMF** (`DTMF RX`) wybierz **WYŁ.**, aby zatrzymać dekodowanie, wyczyścić odebrane cyfry z ekranu i wyłączyć wywołania aplikacji przez odebrane kody DTMF. Ustawienie dotyczy odbioru. Tony przesłane w rozmowie mogą nadal być słyszalne, a klawisze DTMF i identyfikacja PTT podczas własnego nadawania zachowują dotychczasowe działanie. Oba ustawienia są dostępne też w **Remote → Tools** i są zapamiętywane w kompilacjach z zapisem ustawień.

### Zachowanie Active Scan

Puste B zostawia odbiornik na A i pokazuje **SCAN: NO CHANNELS**. Przełączenie A/B na stronę B pozwala ją konfigurować i wstrzymuje skan. Powrót na A przywraca skanowanie. Menu, aplikacja, oszczędzanie energii, zwykły skan, monitor i dekoder modulacji A wstrzymują Active Scan na czas przejęcia odbiornika.

PTT-A korzysta z konfiguracji A wraz z przesunięciem przemiennika. W trybie Active Scan PTT-B jest zablokowane na ekranie głównym i na liście skanu, a VOX jest wstrzymany na ekranie głównym. Ustawienia zapisanych stron są oddzielone od chwilowego strojenia skanera.

Jeden BK4819 przełącza się między oknami odbioru. Przy braku sygnału okno A trwa 300 ms, a B 200 ms. Test zegara stanów dał 5 s dla 10 kanałów i 15 s dla 30. B z nośną i oczekiwanym tonem może dostać do 400 ms na otwarcie. Po sygnale na A skan czeka 2 s, po PTT-A 500 ms. Podczas odbioru B powrót na A następuje co 1 s. Przy ciszy na A powrót do tego samego B jest zaplanowany po 80 ms. Dochodzi ponowne strojenie i otwarcie squelcha lub tonu, więc faktyczna przerwa w audio B może być dłuższa. Sygnał w całości pomiędzy oknami odbioru może zostać przeoczony.

## APRS dla Polski

APRS SQ3A 1.6 to osobny moduł budowany przez ten sam kompilator WebAssembly co pozostałe aplikacje. Źródła, manifest i licencja są w [apps/sq3a/aprs](../apps/sq3a/aprs/). Katalog Apps przygotowany przez SQ3A zawiera tę wersję pod nazwą radiową **APRS**. Wymaga systemu SQ3A z nowymi funkcjami API.

- W samodzielnej aplikacji **APRS → `*` → FREQ → MENU** wybierz **PL/EU 144.800** albo **AUTO REGION** klawiszami góra/dół, lub wpisz częstotliwość w MHz. Zatwierdź przez MENU, a następnie wyjdź z ustawień, aby przestroić odbiornik.
- W **Remote → Tools → APRS FREQUENCY** przy zamkniętej aplikacji wpisz `PL/EU`, `AUTO` lub częstotliwość od 130 do 520 MHz. Ustawienie jest wspólne z aplikacją APRS 1.6. Pola regionu i blokady nadawania zachowują własne znaczenie.
- Przy pustym ustawieniu SQ3A używa 144,800 MHz. W AUTO z regionem US używa 144,390 MHz. Aktualizacja starszej aplikacji APRS zachowuje jej prywatny rekord, a przy pierwszym otwarciu APRS SQ3A importuje zapisaną częstotliwość ręczną, jeśli nie ustawiono już profilu SQ3A.
- Aby dekodować z głównego ekranu, przejdź do **VFO** przez V/M, ustaw `144.800` i wybierz **MODULATION → APRS**. Dekoder pracuje na częstotliwości wybranej strony albo kanału. Zaplanowane beacony działają w samodzielnej aplikacji zgodnie z jej konfiguracją. Wyjście z samodzielnej aplikacji przywraca odbiór VFO.

Przydział 144,800 MHz. [Bandplan I Regionu IARU opublikowany przez PZK](https://pzk.org.pl/download/public/IARU/Bandplan_144_MHz_Cavtat.pdf).

## Prototyp odbioru YSF

`python tools/ysf_rx.py odbior.wav` odczytuje zdemodulowany sygnał dyskryminatora zapisany jako WAV PCM 16-bit mono 24 kHz. Wypisuje prawidłowe ramki, typ ramki, tryb danych i polaryzację. `python tests/ysf_host.py` weryfikuje synchronizację, obie polaryzacje, korekcję i CRC na referencyjnych nagłówkach i syntetycznych próbkach. Odrzuca syntetyczny szum, celowo błędne CRC oraz próbki z synchronizacją DMR i P25.

Tor WIRE opisany w [RX-WIRE.md](RX-WIRE.md) nominalnie daje 5 próbek na symbol. Sygnał na wyjściu audio BK4819 zależy od toru filtracji, a przerwy ADC są wypełniane ostatnią próbką. Prototyp używa dopasowania amplitudy i przesunięcia na słowie synchronizacji oraz twardych decyzji przy dekodowaniu FICH. Komputerowa tablica Golaya i ścieżki Viterbiego wymagają osobnej implementacji z mniejszym zużyciem RAM przed uruchomieniem w radiu. Przykładowa reprezentacja tablicy 4096 słów po 32 bity zajmuje 16 KiB, więcej niż współdzielone RAM aplikacji. Pomiar CPU, weryfikacja wpływu filtracji i potrzeb korekcji zegara wymagają próbek z danego toru albo stanowiska. Obecny prototyp działa na komputerze.

Format FICH i warstwa C4FM. [Yaesu Amateur Radio Digital Standards 1.02, sekcje 3.2, 4.2 i 4.5](https://www.yaesu.com/Files/DFDF4D53-1B78-7375-E6C7A6E4B192BE13/Yaesu_Amateur%20Radio%20Digital%20Specs_1V02_EN-GB.pdf?ts=7%2F15%2F2025+10%3A23%3A44+AM#page=29). Referencyjne bajty FICH pochodzą z enkodera MMDVMHost. [Wektory udokumentowane przez GopherTrunk](https://github.com/MattCheramie/GopherTrunk/blob/0c6f9b1ee74abad8db04c1865c0639164774b639/internal/radio/ysf/airframe_test.go).

## Kompilacja i odbiór etapu

Kompilacja według [BUILDING.md](BUILDING.md) i `.github/workflows/build.yml`. Linuxowy pi32v2-llvm `23.1.6-2` ma sumę SHA-256 `b9aa6878a3e9863d54f7dea96ec5dd2e4f438b02a1503f7b042fa601bb5e4c22`. Biblioteki JieLi pochodzą z commitu `fdc018de81629e21e594d677cf05f87d288be0f0`. Zestaw testowy wymaga `pi32v2-isa` obok repozytorium i `build/site` według `.github/workflows/pages.yml`.

Do sprawdzenia na stanowisku pozostają czasy z rzeczywistego BK4819, krótkie sygnały, CTCSS/DCS w torze RF oraz stan urządzenia NRFB. Wariant fabryczny V0.04 lub V0.05 wymaga potwierdzenia w oryginalnym zapisie radia. Lista prób odbiorowych jest w [testing.md](../testing.md#sq3a-edition).

Plan kolejnych wersji obejmuje GPS przez BLE, APRS Radar, SmartBeaconing i KISS TNC.
