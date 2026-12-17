# Menu radia

Klawisz {{MENU}} otwiera listę kategorii. Domyślnie każdy dział zaczyna się od `01`. **System → Numeracja menu → Globalna** nadaje każdej pozycji wspólny numer dla całego menu. **A/B** przełącza między kategoriami a widokiem **Całe menu**.

Wpisz numer widoczny przy pozycji, aby ją zaznaczyć, a następnie naciśnij {{MENU}}, aby ją otworzyć. Jeśli krótki numer może być początkiem dłuższego, radio czeka chwilę na kolejną cyfrę. Numer możesz też wpisać z zerem z przodu albo zatwierdzić klawiszem {{MENU}}. Na listach z ponad 99 pozycjami radio pokazuje trzy cyfry. Dłuższe naciśnięcie latarki otwiera [pomoc klawiszy](keys.md#the-key-help-page).

W domyślnym **Menu v2** naciśnij {{MENU}} na ustawieniu, aby wyświetlić osobny ekran z nazwą, wartością i opisem w języku radia. Zmieniaj wartość strzałkami. {{MENU}} zatwierdza lub kończy edycję, a {{EXIT}} wraca do listy. Ustawienia stosowane na bieżąco, np. głośność, zmieniają się od razu. **WYGLĄD → WERSJA MENU → V1 KLASYCZNE** przywraca edycję na liście.

## Aplikacje {#apps}

{{MENU}} otwiera wybrany moduł. Przytrzymanie {{EXIT}} na pozycji może wyświetlić pytanie o usunięcie, które zatwierdza się przez {{MENU}}. [Indeks aplikacji](apps.md) zawiera wersje i opisy.

## Kanały {#channel}

| Pozycja (`EN`) | Wartości i działanie |
| --- | --- |
| `FREQUENCY` | Wpisz częstotliwość lub użyj strzałek. Zatwierdź przez {{MENU}}. |
| `A/B`, `MEMORY` | Wybór strony oraz VFO lub pamięci kanałów. |
| `CH NAME` | Nazwa kanału wpisywana klawiaturą. |
| `TX TONE` | Wyłączony albo ton CTCSS lub DCS wysyłany w trakcie nadawania. |
| `SHIFT`, `OFFSET` | Przesunięcie przemiennikowe `+` lub `−`, krok przesunięcia 100 kHz. Kanał tylko odbiorczy pokazuje `RX ONLY`. |
| `TX POWER` | Podstawowe ustawienia mocy według kalibracji oraz możliwość wyłączenia nadawania. |
| `BANDWIDTH` | Wąska lub szeroka modulacja, w zakresie radiofonicznym także ustawienie `BROADCAST`. |
| `MODULATION` | `AUTO`, FM, AM, USB i tryby modułów. `AUTO` wybiera AM w paśmie lotniczym i FM gdzie indziej. USB służy do odbioru. |
| `STEP` | Krok od 2,5 do 100 kHz. Dla USB od 0,1 do 4 kHz. |
| `ZONE` | Wybiera strefę kanałów niezależnie dla A i B. Numer wpisany ręcznie pozwala wybrać kanał spoza strefy. |
| `SCAN ADD` | Gdy **SKANUJ KANAŁ** jest wyłączone, zwykły skan pomija kanał, nawet jeśli w strefie nie ma innych kanałów do skanowania. W Multiwatch możesz dodać go ręcznie. |
| `SAVE CH`, `DEL CH` | Zapis ustawień VFO do pamięci lub usunięcie kanału. |

Od SQ3A 1.0.29 w trybie **MR** zatwierdź każdą zmianę przesunięcia przez {{MENU}}. Klawisz {{EXIT}} anuluje edycję. Jeśli na SR3PO pozostał błędny odstęp, w **ODSTĘP TX/RX** wpisz `7600` (kHz) i naciśnij {{MENU}}. W **KIERUNEK SHIFTU** wybierz **−** i naciśnij {{MENU}}. Po powrocie na kanał powinno zostać 439,200 MHz RX i 431,600 MHz TX. Poprawnie zapisane kanały nie wymagają zmian.

W programatorze zmiana RX zachowuje dotychczasowy odstęp. Jeśli widzisz np. **286,800 MHz**, sprawdź obie częstotliwości i popraw błędną parę w edytorze kanału. Aktualizacja nie zmienia automatycznie istniejących wpisów.

Po instalacji modułu APRS wybór jego modulacji uruchamia dekoder na częstotliwości VFO. Możliwości innych modułów zależą od wersji i sprzętu. [Katalog aplikacji](apps.md) podaje wymagania.

Na ekranie głównym krótkie **V/M** przełącza **VFO → wszystkie kanały → strefa → VFO**. Gdy w pamięci nie ma żadnej strefy z kanałami, radio pomija pozycję strefy. Domyślnie w trybie kanałowym naciśnij krótko {{*}}, aby przejść do następnej strefy. Za ostatnią strefą są wszystkie kanały. Podczas skanowania radio od razu kontynuuje skan w nowej strefie. Długie przytrzymanie gwiazdki blokuje lub odblokowuje klawiaturę.

Strzałki i zwykły skan przeglądają kanały w wybranej strefie. Podczas czuwania i skanowania belka przeplata nazwę strefy z odczytem częstotliwości. Przy aktywnym odbiorze lub nadawaniu radio pokazuje częstotliwość. Listę źródeł Multiwatch ustawia się osobno.

## Skanowanie {#scan}

| Pozycja (`EN`) | Wartości i działanie |
| --- | --- |
| `WATCH MODE` | **JEDNO VFO** rysuje i odbiera wybraną stronę, **POJEDYNCZY ODSŁUCH** pokazuje obie strony i odbiera wybraną, **PODWÓJNY ODSŁUCH** przełącza strony, a **MULTIWATCH VFO-B** na A przegląda listę B. Po wybraniu B działa zwykły podwójny odsłuch. **EXIT** na A wstrzymuje i wznawia Multiwatch. |
| `MW FAST` | **SZYBKIE MW** skraca sprawdzanie cichych kanałów B. Kanały z możliwym sygnałem i tonem odbiorczym zachowują zwykły czas odsłuchu. Domyślnie wyłączone. |
| `MW RETURN CH` | **CEL POWROTU MW** wybiera **OSTATNI ODBIÓR** lub **DOMYŚLNE VFO-B** po odliczeniu, ręcznym wznowieniu albo po powrocie na A. **PTT-B** używa kanału pokazanego na B. Przy braku ostatniego odbioru radio pokazuje kanał przypisany do VFO-B. |
| `MW SKIP TIME` | **CZAS POMINIĘCIA MW** ustala, na ile minut GÓRA pomija częstotliwość wykrytą na B. Domyślnie 3 minuty, zakres 1–30 minut. DÓŁ pomija częstotliwość do restartu. |
| `SCAN`, `SCAN LIST` | Skan zakresu VFO lub pamięci. Lista skanu pozwala zobaczyć wybór kanałów. Skrót **F → MENU** otwiera listę. |
| `SCAN MODE` | `TIME` wznawia po 5 s od sygnału, `CARRIER` około 2 s po jego zaniku, `SEARCH` zatrzymuje skan. |
| `SCAN FROM`, `SCAN TO` | Początek i koniec zakresu skanu VFO. Domyślne wartości to 400–470 MHz. |
| `TONE SCAN`, `TSCAN SAVE` | Wykrywa CTCSS lub DCS. Ustaw, czy wynik ma trafić do RX, TX albo do obu. |

W SQ3A **POKAŻ KAN. SKANU** pokazuje kolejne sprawdzane kanały. **POWRÓT DUAL WATCH** ustala pauzę po ręcznej zmianie A/B, domyślnie 5 s. **POWRÓT MW** ustala czas ciszy przed wznowieniem skanu. W tym czasie PTT-B korzysta z odebranego kanału B. W **LIŚCIE SKANU** klawisz {{*}} otwiera skład Multiwatch, w którym zaznaczysz strefy i pojedyncze kanały. Lista skanu B automatycznie pomija kanały na częstotliwości odbioru A. Szczegóły są w [instrukcji Multiwatch](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/SQ3A.md#multiwatch-vfo-b).

### Jak dodać kanał tylko do Multiwatch

1. Pozostaw **KANAŁY → SKANUJ KANAŁ** wyłączone. W trybie **MULTIWATCH VFO-B** naciśnij krótko {{#}} (F), potem {{MENU}} i {{*}}.
2. W **SKŁAD MW** wybierz strzałkami numer kanału pod listą stref. Naciśnij {{MENU}}, żeby zmienić **−** na **+**. Jeśli nadal chcesz słuchać całej dotychczasowej strefy B, zaznacz też jej nazwę.
3. Zapisz listę przez {{#}}. Naciśnij {{MENU}}, aby wznowić Multiwatch.

Sam wybór strefy pomija kanały z wyłączonym **SKANUJ KANAŁ**. Po odznaczeniu pojedynczego kanału i zapisaniu listy znowu będzie pomijany. {{0}} i {{#}} przywracają automatyczny wybór według strefy B.

## Nadawanie {#transmit}

| Pozycja (`EN`) | Wartości i działanie |
| --- | --- |
| `TX TIMEOUT` | Wyłączony albo limit 15–180 s. Przed końcem widać odliczanie. |
| **Dźwięk TOT** | Sygnał po przekroczeniu limitu. Ustawienie jest w **Systemie**, przy dźwiękach klawiszy. |
| `BUSY LOCK` | Blokuje PTT na częstotliwości VFO, na której radio właśnie odbiera. W Dual Watch dotyczy również odbieranego drugiego VFO. |
| `ROGER` | Sygnał końca nadawania. |
| `TAIL ELIM`, `RPT TAIL` | Wygaszenie ogona blokady oraz czas podtrzymania po tonie, 0–1000 ms. |
| `PTT ID` | Identyfikator DTMF na początku, na końcu lub przy obu zdarzeniach. |
| `SIDETONE` | Podgląd dźwiękowy własnych cyfr DTMF i identyfikatora. |
| `VOX`, `VOX LEVEL`, `VOX DELAY` | Przełącza nadawanie głosem, ustawia poziom 1–9 oraz zwłokę 500–2000 ms. |
| `MIC GAIN` | Wzmocnienie od −15 do +15 w krokach po 0,5 dB. Zero utrzymuje poziom z kalibracji. |
| `MIC COMPRESSOR` | Włącza łagodną kompresję mowy podczas nadawania. |

[Pomoc](help.md#the-radio-says-it-will-not-transmit) wyjaśnia komunikaty odmowy. [Menu ukryte](hidden.md) opisuje profile blokady.

## Odbiór {#receive}

**Blokada szumów** (0–9, osobno dla każdego VFO) i **Ton RX** (CTCSS lub DCS) określają, kiedy radio otwiera dźwięk. **Profil bramki**, opóźnienie wyciszania po zaniku CTCSS i wyciszanie od szumu FM są obok siebie. W **Zaawansowane RX** znajdziesz czasy otwierania i zamykania bramki, próg zaniku sygnału i moment przywrócenia audio. **Głośność** (0–15), **Wyrównanie RX** dla mowy w FM i korekcja AM są w dolnej części działu.

## Wygląd {#display}

Opcje VFO obejmują układy jednego i dwóch VFO, wyróżnienie aktywnego VFO i styl jego ikon. Kolejne trzy pozycje **S-metr**, **Odświeżanie S-metru** i **Styl S-metru** ustawiają zakres wskazań (S, dBm lub oba), wyświetlanie na bieżąco lub uśrednianie 100–1000 ms oraz grubość skali. **Poziom mikr.** pokazuje poziom mikrofonu podczas nadawania w tym samym miejscu.

W tym dziale ustawisz też podświetlenie, tryb dzienny, sposób pokazywania baterii (ikona, procent lub napięcie), ekran powitalny, nazwę radia i wygląd menu. Podświetlenie może działać stale albo przez 5, 10, 15, 20 lub 30 s albo 1, 2 lub 3 min od ostatniej aktywności. Uśpienie może zgasić ekran wcześniej. Pierwsze naciśnięcie klawisza budzi wygaszony ekran.

## Bluetooth {#bluetooth}

Po przełączniku Bluetooth są aktywne połączenia, sparowane urządzenia, parowanie i zgodność BLE. Dalej są moduły Bluetooth. [Bluetooth i parowanie](bluetooth.md) opisuje kod parowania oraz połączenie z CPS lub sterowaniem.

## System {#system}

| Pozycja (`EN`) | Wartości i działanie |
| --- | --- |
| `BEEP`, `KEY SOUND` | Klawisze mogą wydawać cichy klik lub zwykły ton. Można je wyciszyć. |
| `DTMF RX` | Przełącza dekodowanie DTMF i wywołania aplikacji odebranym kodem. |
| `DTMF HOLD` | Czas wyświetlania odebranych cyfr, 3–10 s. |
| **KALIBR. BATERII** | Po ładowaniu wybierz **USTAW OBECNE 100%**. Przy częściowym naładowaniu wybierz **WPISZ PROCENT**, wpisz wartość i zatwierdź przez **MENU**. **PRZYWRÓĆ SKALĘ** usuwa własne punkty. |
| **OSZCZĘDZANIE** (`BAT SAVE`) | Po 10 s bezczynności skraca czas pracy odbiornika w czuwaniu. |
| **UŚPIENIE**, **SEN PRZY ŁADOW.** | Czas do uśpienia i zachowanie podczas ładowania. |
| **PULS CZUWANIA**, **ODSTĘP BŁYSKÓW** | Wybierz zieloną diodę, podświetlenie, oba naraz lub wyłączenie. Ustaw odstęp 1–60 s. Podświetlenie błyska po wygaszeniu ekranu, a LCD pozostaje czarny. |
| **ALARM BATERII** | Dioda, dioda z sygnałem lub sam sygnał. Domyślna dioda daje trzy szybkie czerwone błyski co 10 s. Sygnał dźwiękowy odzywa się co minutę. |
| **UŚPIJ TERAZ** | Uśpienie po puszczeniu klawisza, gdy radio jest bezczynne. |
| `AUTO LOCK`, `LOCK PTT` | Samoczynna blokada klawiszy i objęcie nią PTT. |
| `BUTTON MAP` | Przypisania gestów klawiszy. |
| `MENU EXIT` | Czas wyjścia z menu po 5–60 s bezczynności. |
| `LANGUAGE` | Polski lub angielski. |
| `TASK MANAGER` | Widok pamięci, zadań i modułów. |

### Oszczędzanie baterii i uśpienie {#battery-save-and-sleep}

**Oszczędzanie** wchodzi po około 10 sekundach bezczynności na ekranie głównym. Radio pozostaje w czuwaniu, a odbiornik przeplata nasłuch z przerwami.

| Tryb | Okno nasłuchu | Przerwa | Nominalny udział nasłuchu w cyklu |
| --- | ---: | ---: | ---: |
| Wyłączone | Ciągłe | — | 100% |
| 1:1 | 100 ms | 100 ms | 50% |
| 1:2 | 100 ms | 200 ms | ok. 33% |
| 1:4 | 100 ms | 400 ms | 20% |

Część wywołania, która przypada na przerwę, może zostać ucięta. Krótki sygnał może wypaść w całości między oknami i zostać pominięty. Po otwarciu blokady szumów radio odbiera ciągle do końca rozmowy. Jeżeli ustawiono ton odbiorczy CTCSS lub DCS, odbiornik czeka na jego rozpoznanie. W Dual Watch kolejne okna przypadają naprzemiennie na A i B. Podczas skanowania oraz aktywnego Multiwatch oszczędzanie ustępuje pracy odbiornika. Procent w tabeli opisuje czas nasłuchu w czuwaniu. Rzeczywisty pobór energii całego radia zależy też od podświetlenia, Bluetooth, dźwięku i czasu nadawania.

**Uśpienie** włącza się po wybranym czasie bezczynności. Przez ostatnie 10 sekund przed automatycznym uśpieniem podświetlenie ostrzega błyskami. **Uśpij teraz** pomija to odliczanie. W uśpieniu ekran gaśnie, czerwona dioda błyska co 5 sekund, a wolny odbiornik robi przerwę około 3 sekund, po czym nasłuchuje około 200 ms. Lista Multiwatch jest wtedy wstrzymana. Krótkie wywołanie łatwiej przeoczyć, a początek dłuższej rozmowy może zostać ucięty o kilka sekund. Aplikacje korzystające z odbiornika, np. Radio FM, mogą go utrzymywać włączonego podczas uśpienia ekranu.

Radio budzi klawisz, PTT, podłączenie ładowarki lub sygnał, który otworzy blokadę szumów w oknie nasłuchu. Pierwszy klawisz służy wyłącznie do wybudzenia. Po wybudzeniu sygnałem radio może wrócić do uśpienia po około 15 sekundach ciszy. Gdy **SEN PRZY ŁADOW.** ustawisz na **WYŁ.**, radio pozostaje w czuwaniu podczas wykrytego ładowania. Ręczne **Uśpij teraz** jest wtedy dostępne.

**Podświetlenie** ustala osobny czas wygaszenia ekranu. Można je wygasić również podczas ciągłego nasłuchu.

### Pozycje ukryte {#the-hidden-items}

Włącz radio z przytrzymanym `=`, aby otworzyć trzy dodatkowe pozycje na końcu **SYSTEM**. Opisuje je [Menu ukryte](hidden.md).

## Mapa klawiszy {#button-map}

**SYSTEM → MAPA KLAWISZY** przypisuje działania do bocznego `=`, latarki i długiego naciśnięcia wybranych klawiszy. Dostępne są działania systemowe oraz zgodne aplikacje. Zobacz [klawisze i skróty](keys.md#the-button-map).

## O radiu {#about}

Na ekranie **O RADIU** przedrostek **SQ3A-** poprzedza numer wydania lub skrót commitu wersji roboczej. **KOMPILACJA UTC** pokazuje datę i godzinę utworzenia pliku z dokładnością do sekundy. Czas pozostaje taki sam po instalacji i ponownym uruchomieniu radia.

Na stronie **1/3** widać nazwę i wariant urządzenia, wersję systemu oraz kompilację. **DÓŁ** otwiera stronę **2/3**, **Oprogramowanie**, z danymi kontaktowymi SQ3A i informacją o wydaniu bazowym. Na stronie **3/3** klawisz {{1}} pokazuje kod QR strony projektu, a {{2}} kod „Postaw kawę”. **GÓRA** cofa o stronę, a {{EXIT}} do menu.

Na dwóch pierwszych stronach {{1}} otwiera informacje o baterii, kalibracji, pamięci i stanie radia. `*` przechodzi do USB ROM procesora. To tryb serwisowy korzystający z pól na płytce, opisany w [pomocy](help.md#the-radio-does-not-start-and-the-cable-cannot-reach-it).
