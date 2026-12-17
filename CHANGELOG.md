# Open UV-5R Mini · SQ3A Edition

## Niewydane

## v2.1.5 · 17 grudnia 2026

### Menu radia, Multiwatch i programator

- Diagnostyka APRS zbiera próbki także przy włączonej diagnostyce RX. Historia pokazuje tryb modemu, a raport zapisuje przyczynę braku odczytu.

- Po pierwszej instalacji opcja **System → Dekodowanie DTMF** jest domyślnie wyłączona. Aktualizacja zachowuje zapisaną wartość.

- W układzie **Duże nazwy** VFO-B zachowuje nazwę kanału podczas skanowania Multiwatch. Działanie trybu wskazuje symbol **MW**, a napis **MULTIWATCH AKTYWNE** znika po około dwóch sekundach.

- Podmenu pokazuje samą nazwę kategorii w nagłówku. Niższa stopka z wartością mieści dodatkowy wiersz listy.

- Menu główne pokazuje dziewięć pozycji, a na górze jest wersja firmware. Krótkie naciśnięcie latarki w menu otwiera wyszukiwanie i skróty do ustawień menu.

- **Szukaj w menu** wyszukuje pozycje i kategorie po nazwie. Na klawiaturze radia można pisać bez polskich znaków.

- **Multiwatch** ma własną kategorię za **Skanowaniem**. Po ręcznej pauzie skan może wznowić się po ustawionym czasie, a w klasycznym układzie podgląd na VFO-B pokazuje kanały w kolejności numerów pamięci.

- Wartość i krótki opis w stopce menu radia zachowują położenie podczas wyświetlania ikony zapisu.

- **Wygląd VFO** jest pierwszą pozycją w kategorii **Wygląd** na radiu i w programatorze.

- Na stronie głównej usunięto podpis pod zdjęciami radiotelefonów. Kliknięcie podglądu nadal powiększa ekran.

- Diagnostyka pokazuje karty pomiaru RX i APRS nad dziennikiem komunikacji. Odczyty pojawiają się w osobnych panelach w miarę ich zbierania.

- **Wyślij zmiany do radia** w Dodatkach otwiera pełny ekran od przygotowania po sprawdzenie wyniku po restarcie radia.

- Przyciski dodatków są w prawym dolnym rogu każdej karty. Widok listy na komputerze umieszcza je po prawej stronie wiersza.

- Programator sprawdza odpowiedź radia podłączonego przewodem na wszystkich zakładkach. To samo radio łączy się automatycznie po ponownym wpięciu. Inny lub niepotwierdzony radiotelefon wymaga zgody przed połączeniem.

- Przycisk z ikoną w nagłówku przełącza motyw jasny, ciemny OLED i ustawienie systemowe.

- **Kopia i przywracanie** łączy kanały, strefy, VFO, preferencje SQ3A, obraz startowy, czcionki i zgodne pliki dodatków w jednym pliku `.uv5r-backup`. Przed zapisem można pobrać kopię radia docelowego. Starsze kopie JSON i format CSV pozostają dostępne.

- W **Narzędziach** katalog przemienników ma sortowane kolumny, a **Ustawienia** zachowują kolejność i grupy z menu radia. Po połączeniu można edytować parametry zgłoszone przez firmware. **Radiotelefon** zawiera obraz startowy i czcionki, **VFO** pokazuje podgląd RX i TX, a **Kopia i przywracanie** grupuje pliki i kopie robocze.

- **Radio FM 2.3** wycisza głośnik podczas szukania i szybciej sprawdza kolejne częstotliwości. Strzałki domyślnie szukają w obu kierunkach. W **MENU** można zmienić je na strojenie co 100 kHz lub otworzyć RDS. Na czas transmisji radio pokazuje VFO, a po przerwie w odbiorze wraca do Radia FM i kontynuuje przerwane szukanie.

- **Zobacz zmiany** w powiadomieniu o aktualizacji rozwija listę zmian oferowanego wydania. W zakładce **Aktualizacje** ten przycisk otwiera listę dla wersji wybranej w instalatorze.

- Wyśrodkowana karta **Instalacja przez przewód** pokazuje ostrzeżenie o ryzyku przed otwarciem instalatora.
- Instalator kończy się na kroku instalacji. Obraz startowy można edytować w **Narzędzia → Radiotelefon**.

- Menu radia zaczyna się od **Aplikacji**, a dalej pokazuje **Kanały**, **Skanowanie**, **Multiwatch**, **Nadawanie**, **Odbiór**, **Wygląd**, **Bluetooth**, **System** i **O radiu**. Powiązane ustawienia są obok siebie, w tym trzy opcje S-metru w **Wyglądzie**.

- **Zainstaluj aktualizację** w komunikacie po połączeniu uruchamia od razu pełnoekranowy proces aktualizacji. Zapis nadal wymaga potwierdzenia na radiu klawiszem MENU. Wydania wymagające przewodu otwierają instalator przewodowy.

- Strona główna pokazuje przycisk **Zainstaluj aplikację**, gdy przeglądarka udostępnia instalację PWA.

- **Alarm baterii** pozwala wybrać diodę, diodę z sygnałem lub sam sygnał. Domyślnie dioda daje trzy szybkie czerwone błyski co 10 s. W trybach z dźwiękiem sygnał odzywa się co minutę.

- Krótkie naciśnięcie **V/M** pokazuje na dole wybrany tryb częstotliwości, pamięci lub stref. Nad nazwą kanału radio wyświetla nazwę strefy bez dodanej litery „Z”.

## v2.1.4 · 16 grudnia 2026

### Jedno VFO i VFO Focus

- **Styl ikon VFO → Wył.** ukrywa belkę w widoku jednego VFO i w VFO Focus. Nazwa lub duża częstotliwość jest wtedy o 4 piksele niżej. Historia RX/TX i wykres wynikają z wybranego widoku.

## v2.1.3 · 16 grudnia 2026

### Ustawienia startowe i Miernik S

- Nowa instalacja domyślnie ustawia podświetlenie i czas wyjścia z menu na 30 s, numerację według działów, samą skalę S z uśrednianiem 500 ms, widok jednego VFO z historią i wykresem, wyłączoną belkę ikon w widoku dwóch VFO oraz puls diody co 5 s z alertem niskiego poziomu baterii.
- **Miernik S 2.1.** Wykres pod skalą S zaczyna się od pierwszego pomiaru i pokazuje również bardzo słaby sygnał.

### Programator i instalator

- Programator współdzieli sesję radia między Aktualizacjami, Dodatkami i Narzędziami. Przycisk **Pokaż wszystkie wersje** rozwija listę po jednym kliknięciu.
- **Instalacja** pokazuje wymagania i otwiera instalator przewodowy w nowej karcie dopiero po kliknięciu przycisku.
- **Start** przewija się razem z programatorem, a **Kanały** mają wszystkie zakładki nad listą, ikony operacji po prawej i pomoc w menu **Więcej**. **Radiotelefon** grupuje ustawienia w dwóch kolumnach na szerszym ekranie.
- Opcje automatycznego odczytu są w menu **Połącz**. W **Pliki** można pobrać z radia kopię JSON kanałów, stref, VFO, podstawowych ustawień oraz DTMF/ANI.
- Aktualizacja dodatków z zakładki **Aktualizacje** ma pełnoekranowy postęp.

## v2.1.2 · 16 grudnia 2026

### Wybudzanie ekranu klawiaturą

- Pierwsze naciśnięcie klawisza funkcyjnego po automatycznym wygaszeniu tylko budzi ekran. Radio ignoruje też przytrzymanie i powtarzanie tego klawisza. PTT działa od razu.

## v2.1.1 · 16 grudnia 2026

### Miernik z wykresem i poprawki Radia FM

- Menu **Instalacja** na komputerze otwiera instalator przewodowy od razu w nowej karcie. Na telefonie i pod dotychczasowym adresem sekcji przycisk otwarcia widać od razu.

- Pola potwierdzeń w instalatorze przewodowym są wyrównane do treści. Cały wiersz reaguje na dotknięcie lub kliknięcie.

- Instalator przewodowy odróżnia problem z otwarciem portu COM od przerwanej transmisji. Zapis błędu można pobrać także przed rozpoczęciem przesyłania firmware.

- **Miernik S 2.0** jest dołączony do domyślnej kompilacji i dostępny w katalogu dodatków. Pokazuje wyśrodkowane dBm, wartość S i wykres ostatnich 60 sekund. Ustawienie uśredniania otworzysz klawiszem ***** lub **#**.
- **Radio FM 2.2** szuka stacji klawiszem **=** lub **MENU**, a ekran RDS otwiera przez **A/B** lub **V/M**. Po udanym starcie dane RDS są widoczne od razu po ich odebraniu.

## S.1.51 · 16 grudnia 2026

- Instalator pokazuje domyślne skróty radia. Przytrzymanie **4** otwiera wbudowany miernik sygnału, jeśli osobny miernik jest niedostępny. **F → 4** uruchamia zainstalowany FREQ COPY.
- **Kanały pogodowe** i **Ostatnio odebrane** instalują się domyślnie jako dodatki w zewnętrznym flash. Istniejące kopie można przenieść po aktualizacji z karty Dodatki. Skróty zachowują przypisania.
- Wyrównano wysokość VFO-A i VFO-B oraz odstępy przy nazwie kanału, skali sygnału i pasku odliczania TOT na ekranie dwóch VFO.
- Miernik sygnału otwierany podczas nasłuchu zachowuje słyszany kanał w Dual Watch i Multiwatch. Odświeża poziom dBm, S-metr i wykres podczas trwającej transmisji.

## S.1.50 · 16 grudnia 2026

- Nowa kategoria **Odbiór** grupuje bramkę, ton RX, głośność, wyrównanie dźwięku i AM FIX. Profil **Własny** pozwala dostroić wyciszanie po zaniku tonu, wzroście szumu FM i spadku sygnału. Programator pokazuje przebieg odbioru na żywo w **Diagnostyce RX**.

- Krótkie naciśnięcie gwiazdki można przypisać w Mapie klawiszy. Domyślna akcja to **Następna strefa**, a długie przytrzymanie blokuje klawiaturę.

- Akcję **Następna strefa** można przypisać do wybranego skrótu w Mapie klawiszy, także do przełączania stref podczas skanowania.

- V/M przełącza między częstotliwością, wszystkimi kanałami i strefą. Krótkie `*` zmienia strefę, a ekran w czuwaniu przeplata jej nazwę z częstotliwością.

- Skróty klawiatury, m.in. Reverse, zmiana VFO, blokady szumów i trybu latarki, pokazują krótkie potwierdzenia na dolnej belce w języku radia. Latarka, bramka szumów i krok strojenia od razu pokazują aktualną wartość. Pozostałe potwierdzenia pojawiają się po kolei. Licznik TOT i komunikaty systemowe wstrzymują odliczanie czasu wyświetlania.

- Przyciski programatora i opcja **Najpierw wykonaj kopię** mają wspólną prawą krawędź.

- Przycisk **Dodaj przemiennik** w zakładce **Kanały** otwiera wyszukiwarkę katalogu i po dodaniu wraca do listy z zaznaczonymi nowymi kanałami.

- Edytor kanałów w programatorze automatycznie stosuje zmiany w kopii roboczej. Pojedynczy kanał można skopiować jako CSV, zduplikować lub usunąć.

- W Dual Watch czas odbioru jest wyświetlany raz, na górnej belce, w układzie klasycznym i w układzie Duże nazwy.

- Grubszy pasek poziomu mikrofonu podczas nadawania zajmuje miejsce skali S-metru i zachowuje odstęp od nazwy kanału.

- Radio szybciej wycisza szum na końcu odbioru FM, także na kanałach z tonem CTCSS ustawionym tylko do nadawania.

- **Przemienniki** instaluje się domyślnie jako dodatek w pamięci zewnętrznej. Przeniesienie wcześniejszej kopii wbudowanej zwalnia 32 KiB w głównej pamięci flash. Instalator podaje limit 76 KiB dla aplikacji wbudowanych we współczesnym układzie pamięci.

- Układ **Duże nazwy** obsługuje styl ikon VFO, wyłączenie i styl S-metru oraz odczyt dBm. Oznaczenie aktywnego VFO korzysta z granatowego tła, jasnoniebieskiego w trybie dziennym lub przyciemnienia drugiej strony.

## S.1.49 · 16 grudnia 2026

- Karuzela na stronie głównej pokazuje 41 widoków radia w ośmiu kategoriach. Przy zrzutach zostały krótkie podpisy. Opis funkcji firmware zawiera przykłady użycia.

- Gruby S-metr jest zielony do S9 włącznie. Powyżej S9 używa tego samego koloru co cienka skala.

- Menu **Statystyki odwiedzin** pozwala dobrowolnie włączyć pomiar odsłon UV‑5R Mini w panelu SQ3A Statistics i wycofać zgodę.

- Tryb **Oznaczenie VFO → Tło** wyróżnia aktywne VFO wyraźniejszym granatem na czarnym ekranie.

- Menu **Bluetooth** pokazuje aktywne połączenie BLE i do ośmiu par zapamiętanych przez radio. Wcześniejsza para trafia na listę po ponownym połączeniu.

- Zakładka **Instalacja** przewija się razem ze stroną, a belka stanu pozostaje nad formularzem. Aplikacje do kompilacji wybiera się z listy pogrupowanej według kategorii.

## S.1.48 · 16 grudnia 2026

- Głośnik wycisza się szybciej po zaniku odbieranego CTCSS, nawet gdy przemiennik nadal podaje nośną.
- Układ **Duże nazwy** uwzględnia wybór tła lub przyciemnienia VFO. Miernik sygnału pokazuje jednostkę **dBm** z właściwą wielkością liter.

## S.1.47 · 16 grudnia 2026

- **Nadawanie** grupuje wzmocnienie mikrofonu i kompresor. **System** grupuje dekodowanie DTMF i czas wyświetlania odebranych cyfr.

- **Wygląd → Styl S-metru** pozwala wybrać cienką skalę lub grube segmenty niezależnie od układu VFO. Ustawienie automatyczne dobiera dotychczasową skalę do układu.

- Sekcja **Widoki na radiu** pokazuje dwanaście zrzutów w sześciu kategoriach. Karuzelę można zatrzymać, przewijać ręcznie i powiększać zrzuty.
- Instalator podaje przy przycisku **Instaluj** przyczynę blokady i wskazuje brakujący plik, wybór albo potwierdzenie. Podgląd w programatorze prowadzi do osobnej karty, jeśli dostęp do portu jest zablokowany.
- Telefon pokazuje pełnoekranowy widok od przygotowania aktualizacji firmware do potwierdzenia po restarcie radia.
- Logo UV-5R Mini zasłania ekran do czasu wczytania wybranego języka na stronie głównej, w instalatorze i programatorze.
- **Baofeng UV5R 0.2.17** otwiera wspólny programator, ma lokalny katalog do pracy offline oraz usługę Androida do utrzymania sesji z radiem.

## S.1.46 · 16 grudnia 2026

- Zbliżenie na stronie głównej pokazuje zrzut ekranu radia z aktywnym Multiwatch.

- W **Aktualizacjach** można od razu zaktualizować zainstalowane dodatki. Po udanej aktualizacji firmware i ponownym połączeniu programator proponuje wgranie pozostałych zgodnych aktualizacji.

- W programatorze tabela kanałów i edytor po prawej korzystają z tej samej wysokości. Przewijanie listy i wybór strzałkami zachowują widoczną pozycję.
- Większa czcionka menu ma osobno rysowane litery pikselowe i polskie znaki. Mieści sześć pozycji, a długa zaznaczona nazwa się przewija.

- **Wygląd → Układ dwóch VFO → Duże nazwy** dodaje duże nazwy kanałów i pełną skalę S-metru do +60 dB. Segmenty wypełniają się stopniowo.
- **Kompresor mikr.** ogranicza różnice poziomu nadawanej mowy FM, a **Wyrównanie RX** przycisza głośniejsze sygnały głosowe. Obie opcje są domyślnie wyłączone.
- Przełączanie zakładek programatora, w tym przejście na **Start**, zachowuje połączenie z radiem i trwający odczyt, zapis lub aktualizację. Postęp jest widoczny nad bieżącym widokiem.

- **Diagnostyka** pokazuje na żywo kolejne pomiary APRS oraz dziennik komunikacji z radiem, w tym przebieg programowania. Pomiar APRS rusza po otwarciu zakładki i połączeniu radia. Plik JSON jest opcjonalny.

- **Baofeng UV5R 0.2.16** zawiera aktualny programator, w tym diagnostykę na żywo, poprawione przewijanie kanałów i aktualizacje dodatków.

## S.1.45 · 16 grudnia 2026

- **Wygląd → Oznaczenie VFO → Tło** wyróżnia wybrany panel kolorem tła i utrzymuje pełną jasność obu VFO.
- Katalog dodatków odczytuje listę z połączonego radia przy wejściu i przyciskiem **Odśwież z radia**. Ma też widok listy, uzupełnione podglądy i polskie opisy. Dodatek **Motywy** ma krótszy tytuł na stronie.
- W widoku z dużą nazwą kanału górny wiersz VFO pokazuje częstotliwość także w wybranej strefie. Podczas nadawania na przemienniku widać częstotliwość TX, a po zwolnieniu PTT wraca RX.
- Po wstrzymaniu Multiwatch radio wyświetla czerwony komunikat i podpowiedź **EXIT** po prawej. Po zapisie kanałów lub stref przez programator od razu odświeża listę skanowania.
- Instalator wyróżnia sekcję **Ustawienia zaawansowane** i domyślnie ją zwija.
- Potwierdzenie zapisu danych w radiu pokazuje po polsku całe podsumowanie zmian.
- Edytor kanałów na komputerze wykorzystuje całą szerokość części roboczej i pokazuje parametry kanału po prawej. Na komputerze i telefonie pływający pasek pokazuje liczbę zaznaczonych kanałów i otwiera edycję zbiorczą.
- Instalator pokazuje oficjalne wydania i dostępne czasy kompilacji. Przesyłanie firmware i dodatków blokuje nawigację do zakończenia operacji.
- Karta Mini Siege ma polski opis i zrzut ekranu z gry.
- Domyślna kompilacja zawiera Przemienniki, Baterię, Miernik sygnału, Informacje o Bluetooth i Programowanie przez Bluetooth.
- Instalator pokazuje układ VFO po uruchomieniu. Przy pierwszej instalacji można ustawić tryb VFO, S-metr i styl dolnej belki ikon. Ekran powitalny ma osobny wybór.
- Strona główna ma nowe wycięte zdjęcie radia i nakładkę ze zbliżeniem LCD. Grafika udostępniania pokazuje najważniejsze funkcje i dwa podglądy firmware.
- **Baofeng UV5R 0.2.15** zawiera aktualny programator, widok listy dodatków i odświeżanie ich stanu z radia.

## S.1.44 · 16 grudnia 2026

- Przy włączaniu radia przytrzymaj **1** dla jednego VFO, **2** dla dwóch VFO, **3** dla Dual Watch albo **4** dla Multiwatch VFO-B. Radio zapamiętuje wybrany tryb.
- **Wygląd** znajduje się nad **Systemem** w kategoriach menu. W widoku jednego VFO nazwa kanału jest wyśrodkowana w pionie.
- W **O radiu** pierwszy kod QR prowadzi do wsparcia projektu, a drugi do strony firmware i programatora. Pod oboma kodami jest opis.
- Duży odczyt częstotliwości VFO pokazuje trzy cyfry po kropce i dwie mniejsze u góry. Końcówka `00` jest ukryta.
- Strona główna pokazuje zbliżenie ekranu ze zdjęcia, podglądy VFO, akumulatora i przemienników oraz nową grafikę do udostępniania. Katalog pomija Nearby repeaters.
- **Baofeng UV5R 0.2.14** aktualizuje wbudowany programator.

## S.1.43 · 16 grudnia 2026

- Instalator pozwala wybrać język menu radia i podejrzeć trzy sposoby uruchamiania. Wybór obowiązuje przy pierwszym uruchomieniu bez zapisanych ustawień SQ3A.
- **Wyświetlanie → Ekran startowy** udostępnia logo projektu i przejście od razu do VFO obok tekstu i własnego obrazu.
- Instalator na [uv5r.sq3a.pl](https://uv5r.sq3a.pl/) korzysta z nowego adresu. Dawne linki z GitHub Pages zachowują język i zakładkę.
- **Baofeng UV5R 0.2.13** pobiera dane i pokazuje odnośniki do nowej domeny.

- **Wyświetlanie → Rozmiar tekstu** udostępnia większe nazwy w menu radia. Długa zaznaczona pozycja przewija się.
- Przy wyłączonej belce ikon **R** nad S-metrem wskazuje włączony Reverse.
- **A/B** przerywa odbiór znaleziony przez Multiwatch na B i wraca na VFO-A na czas ustawiony w ustawieniu **Powrót MW**.
- Ekran instalowania aktualizacji na radiu wyświetla polskie znaki zgodnie z językiem radia.

- W mobilnym programatorze przycisk aktualizacji systemu jest przypięty do dołu ekranu, a pływające okno pokazuje postęp pobierania kompilatora, kompilacji i przesyłania do radia.

## S.1.42 · 16 grudnia 2026

### Menu, wyświetlanie i dźwięk TOT

- **MENU** otwiera kategorie. Pozycje w działach mają domyślnie globalne numery. **A/B** otwiera pełną listę, a **System → Numeracja menu** pozwala używać numeracji w każdym dziale.
- Dział **Wyświetlanie** zbiera ustawienia podświetlenia, VFO, mierników, języka i ekranu startowego. Kalibracja akumulatora pozostaje w **Systemie**.
- **Styl ikon VFO** zastępuje nazwę **Styl oznaczeń**. Po wyłączeniu ikon nazwa kanału i częstotliwość są niżej, bliżej środka każdego panelu dwóch VFO.
- **System → Dźwięk TOT** pozwala wyciszyć lokalny ton odtwarzany po odcięciu nadawania. Domyślna wartość to **Wł.**
- Programator WWW i **Baofeng UV5R 0.2.12** pokazują aktualne nazwy ustawień oraz przełącznik dźwięku TOT.

## S.1.41 · 16 grudnia 2026

### Przemienniki, VFO Focus, Multiwatch i dodatki

- **Baofeng UV5R 0.2.11 na Androida** zawiera poprawiony katalog dodatków i widoczne komunikaty potwierdzenia oraz postępu instalacji i usuwania.

- **Przemienniki** pokazują siedem pozycji i jeden wiersz ikon skrótów. **MENU** skupia wyszukiwanie, skan, odsłuch, ustawienia oraz przypisanie do VFO lub pamięci.

- Katalog **Dodatki** sprawdza zgodność z radiem przed importem danych. Instalacja i usuwanie pokazują okno z instrukcją potwierdzenia na radiu, a pasek postępu pozostaje widoczny przy przewijaniu. Komunikat po odczycie sam znika. Karta **Przemienniki** ma powiększany zrzut ekranu po polsku i angielsku.

- **Przemienniki** skanują całą bazę lub wybrane okręgi. Skan wznawia się po ustawionym czasie, a tryb inteligentny częściej sprawdza ostatnio odebrane pozycje. Po zaniku nośnej można odpowiedzieć przez PTT lub wybrać VFO albo zapis do pamięci.

- Lupa oznacza zwykłe skanowanie. Kolor **MW** na górnej belce wskazuje skanowanie, odbiór, nadawanie, oczekiwanie na wznowienie lub pauzę.
- **TOT** odlicza czas od rozpoczęcia nadawania i pokazuje go na podkreśleniu nadającego VFO. Przez ostatnie 10 sekund czerwona dioda miga cztery razy na sekundę.
- **VFO Focus** powiększa jeden VFO podczas Dual Watch i Multiwatch. Na ekranie głównym naciśnij **# (F)** i przytrzymaj **A/B**.
- **System → Numeracja menu** zapamiętuje wybór między jedną listą z unikatowymi numerami (domyślnie) a numeracją w każdym dziale. **A/B** przełącza widok na czas bieżącej sesji.
- Strony **O radiu** pokazują kody QR projektu i wsparcia na osobnych ekranach dostępnych strzałkami.

- **System → Styl oznaczeń → Wył.** w widoku dwóch VFO ukrywa belkę pod kanałem, powiększa nazwę lub częstotliwość i pogrubia skalę S-metru. Moc nadawania **H/L** widać obok nazwy.
- Dyskietka w prawym dolnym rogu potwierdza zapis do pamięci. Komunikat skrótu pozostaje na ekranie, a zapis kanału podaje jego numer.

- Programator odświeża listę wydań po wejściu w Aktualizacje i po powrocie do karty. Pamięć podręczna przeglądarki nie opóźnia sprawdzenia, czy pojawiła się nowsza wersja.

## S.1.40 · 15 grudnia 2026

### Jedno VFO, Multiwatch, dodatki i programator

- **Jedno VFO** ma widok klasyczny, historię RX/TX i historię z 60-sekundowym wykresem dBm. Widoki historii pokazują do 12 znaków nazwy kanału w jednym wysokim wierszu. W widoku siły sygnału klawisz **=** pokazuje czas ostatniego RX i TX oraz szczyt RX.

- Lista kanałów programatora ma korektę głośności RX od −7 do +7. Radio stosuje ją też przy odbiorze w Dual Watch i Multiwatch.

- Mapa klawiszy i edytor skrótów na radiu wyświetlają polskie nazwy aplikacji i znanych akcji, np. SKÓRKI SQ3A, KALKULATOR i RICKROLL ODTWÓRZ.

- Uzupełniono polskie komunikaty programatora przez Bluetooth i przewód, menu, parowania, rozładowanego akumulatora, aktualizacji oraz wbudowanych aplikacji FM, informacyjnych i menedżera zadań. Przetłumaczono też kolejne komunikaty dodatku APRS i ekrany aktualizacji w rdzeniu.

- **Bluetooth → Zgodność BLE** pozwala sparowanemu komputerowi z Windows wyszukać radio po tej samej nazwie i adresie po zamknięciu okna parowania. Dostęp nadal wymaga szyfrowanego połączenia.

- Na telefonach przyciski edycji i przenoszenia kanałów mieszczą się w dwóch kolumnach. Poziome przewijanie szerokiej tabeli pozostaje w obrębie listy kanałów.

- Multiwatch pokazuje **MW** i czas w formacie **MM:SS** na górnej belce. Przy odbiorze na A lub B licznik jest zielony, a przy nadawaniu czerwony. Ręczna pauza przygasza oznaczenie MW.

- Ekran radia wybudza się automatycznie przy odczycie lub zapisie programatora, transferze obrazu i czcionek oraz rozpoczęciu aktualizacji systemu lub dodatków. Postęp jest widoczny na radiu.

- Programator pokazuje po połączeniu pływającą kartę pobierania danych z radia, z etapem odczytu, procentem i komunikatem o wyniku.

- **System → Styl oznaczeń** dodaje wariant **Delikatny** z kolorowymi napisami na stonowanym tle pod nazwą lub częstotliwością kanału.

- Podczas odbioru na A wiersz skanu Multiwatch na B zachowuje ostatni wyświetlony numer i nazwę kanału. Jeśli skan jeszcze się nie rozpoczął, pokazuje **SKAN CZEKA**.

- Miernik **Siła sygnału** otwarty podczas odbioru na B w Multiwatch pozostaje na słyszanym kanale. Po wyjściu radio wraca do Multiwatch z dotychczasowym wyborem A/B.

- Podczas wgrywania systemu, dodatków, obrazu startowego lub czcionki radio wstrzymuje nasłuch i wycisza głośnik. Odbiór wraca automatycznie po zakończeniu, anulowaniu lub przekroczeniu czasu bez danych.

- Pomoc klawiszy przewija się całymi stronami. Z ekranu głównego można wybrać numer od 1 do 7, aby edytować przypisany skrót, albo otworzyć Mapę klawiszy przez **MENU**.

- Wbudowany miernik **Siła sygnału** pokazuje dBm z krokiem 0,5 dB. Pod pełnym S-metrem można włączyć dodatkową skalę o szerokości 12 lub 6 dB i mierzyć zmiany względem wybranego poziomu.

- Przy pierwszym uruchomieniu długie **V/M** otwiera wbudowany podgląd siły sygnału, **A/B** wybiera tryb VFO z listy, a **MENU** otwiera Szybkie menu. Podwójne **=** otwiera listę skanu. Szybkie menu zawiera także podświetlenie, ustawienia S-metru i akumulator.

- Każdy dział menu i Mapa klawiszy mają własną numerację. Cyfry otwierają dział w menu głównym lub wybierają pozycję z bieżącej listy.
- **O radiu** ma trzecią podstronę z kodami QR do strony projektu i „Postaw kawę”. Każdy kod można wyświetlić osobno na ekranie radia.
- Dodatek **Przemienniki** przegląda bazę FM 2 m i 70 cm na radiu, wyszukuje znaki i okręgi, pozwala odsłuchać zaznaczoną pozycję oraz zapisać ustawienia na VFO A, VFO B lub w wolnym kanale pamięci.

- Android, zgłaszanie błędów i historia zmian są dostępne z menu na osobnych stronach. Historia pokazuje niezależne karty wydań i doładowuje je po pięć.
- Sekcja **Przed instalacją** w instalatorze wskazuje, gdzie wybrać wariant radia i wersję oprogramowania.
- Zakładka **O projekcie** opisuje funkcje Open UV-5R Mini, rozszerzenia SQ3A Edition oraz stan prac nad APRS i TNC KISS. Zawiera odnośniki do polskiej i angielskiej instrukcji.
- Zakładka **Android** pokazuje historię zmian aplikacji na rozwijanych kartach, po pięć wersji naraz.
- Karty i komunikaty w serwisie i wiki mają jednolite obramowania.
- Katalog dodatków pokazuje najpierw narzędzia krótkofalarskie, potem pozostałe narzędzia i gry. Dodatki wymagające modyfikacji radia trafiają do zwijanej sekcji na końcu.

- Dodatek **Bateria** pokazuje napięcie, kalibrację, wykres poziomu, czas TX/RX/czuwania i szacowany czas pracy od aktualnego poziomu.

- **Szybkie MW** skraca sprawdzanie cichych kanałów VFO-B. Kanały z możliwym sygnałem zachowują pełny czas sprawdzania nośnej i tonu.

- **Baofeng UV5R 0.2.10** zawiera nowy widok kanałów na telefonie, korektę głośności RX i katalog dodatków pogrupowany według zastosowania.

## S.1.39 · 15 grudnia 2026

### Podświetlenie, Multiwatch, Bluetooth i programator na Androida

- W **System → Podświetlenie** można wybrać 30 sekund, 1, 2 lub 3 minuty. Zapisane krótsze czasy zachowują swoje znaczenie.
- Przycisk latarki przełącza światło ciągłe, krótki błysk co 5 s, 3 s lub 1 s i wyłączenie.
- **Parowanie BT** prosi o zgodę na rozłączenie aktywnego urządzenia i zaczyna wyszukiwanie po zamknięciu łącza. Poprawiono obsługę PIN-u i rozpoczęcie parowania w programatorze Chrome na Windows.
- Multiwatch korzysta z jednego ustawienia celu powrotu, także po automatycznym wznowieniu skanu. PTT-B nadaje na kanale pokazywanym na B. Osobny przełącznik **Odpowiedź PTT-B** został usunięty.
- S-metr ma dodatkową kreskę przy **S9+10 dB** na obu VFO i w każdym widoku skali.
- Mapa klawiszy pozwala przypisać otwieranie listy trybów VFO lub przełączanie na następny tryb, np. przez przytrzymanie **A/B**.
- Tekstowy ekran startowy ma adres **SQ3A.PL** u góry, pod nim nazwę radia i stan akumulatora, a wersję oraz datę kompilacji u dołu.
- Programator ponownie łączy się z tym samym radiem po aktualizacji firmware lub dodatków, także gdy Bluetooth rozłączy się przed ostatnią odpowiedzią. Po powrocie sprawdza wynik aktualizacji.
- Baofeng UV5R 0.2.9 pokazuje przyciski **Sparuj** i **Anuluj**, oddziela odczyt LCD od klawiatury i udostępnia programator z WWW na natywnym połączeniu. APK sprawdza aktualizacje przy uruchomieniu, a po połączeniu programator sprawdza wersję firmware radia.
- Przycisk **Połącz** na stronie głównej i w instalatorze otwiera w programatorze wybór przewodu lub Bluetooth.
- Pasek na radiu podczas przesyłania systemu i dodatków odrysowuje tylko zmieniony fragment. Po restarcie sprawdzanie i zapis aktualizacji korzystają z jednego paska, który dochodzi do 100% po kontroli zapisu. Zmiana ekranu po restarcie jest dostępna po pełnej aktualizacji przewodowej.
- Włączony S-metr stale pokazuje skalę na obu VFO. Skala na stronie bez bieżącego pomiaru jest przyciemniona.
- Ekran parowania Bluetooth zachowuje stabilny obraz i korzysta z osobnego czasu na wpisanie PIN-u. Po przerwaniu lub upływie czasu radio zwalnia nieukończone połączenie. **MENU** ponawia próbę, a **EXIT** wraca do ustawień Bluetooth.

## S.1.38 · 15 grudnia 2026

### Czasowe pomijanie w Multiwatch i zgłoszenia na GitHubie

- Gdy Multiwatch zatrzyma się na sygnale B, **GÓRA** pomija jego częstotliwość na 3 minuty, a **DÓŁ** do restartu radia. W ustawieniu **Czas pominięcia MW** można wybrać od 1 do 30 minut. Po upływie ustawionego czasu kanał wraca do skanu także wtedy, gdy chwilowo żaden kanał B się nie kwalifikuje.
- Formularz **Zgłoś błąd** przekazuje tytuł i opis do publicznych GitHub Issues. Tam można śledzić odpowiedzi, status i opis naprawy.
- Baofeng UV5R 0.2.8 na Androida uzupełnia polską nazwę ustawienia Multiwatch.

## S.1.37 · 15 grudnia 2026

### Szybkie menu, Bluetooth i aplikacja Android

- Na stronie głównej można przygotować lub skopiować zgłoszenie błędu do wysłania e-mailem.

- Baofeng UV5R na Androida ma pikselową ikonę radiotelefonu w miętowej i ciemnozielonej palecie aplikacji.

- Odbiór i nadawanie używają tej samej, skróconej ikony anteny w zielonym i czerwonym kolorze. W czuwaniu aktywne VFO pokazuje wyszarzoną skalę S-metru.

- Strona główna ma osobną sekcję aplikacji Baofeng UV5R na Androida z przyciskiem pobrania APK i instrukcją połączenia.

- **Ręczna kalibracja akumulatora.** Wpisz aktualny poziom naładowania klawiaturą radia, aby skorygować skalę procentową także przy częściowym naładowaniu.

- **Cel powrotu Multiwatch.** Wybierz, czy po powrocie na A lub ręcznym wznowieniu Multiwatch panel B ma pokazać ostatni odebrany kanał, czy kanał ustawiony na VFO-B.

- **Szybkie menu.** Przytrzymaj **MENU**, aby wybrać klawiszem `1`–`9` lub `0` jedno z dziesięciu ustawień albo zainstalowanych aplikacji. Skróty można zmieniać na radiu.

- Skrócone oznaczenia wydań mają format **S.1.36** dla tagu `v1.0.36`. Radio i programator pokazują ten sam numer wydania, a instalator rozpoznaje też dotychczasowe oznaczenia.

- Błyski podświetlenia w czuwaniu i przed uśpieniem pokazują czarny ekran także przy włączonym **Jasnym ekranie**. Gdy błysk jest przewidziany, sterownik LCD wyświetla czarną planszę bez odświeżania treści interfejsu.

- **Bluetooth LE.** Radio ma ekran **Bluetooth → Parowanie BT** z nazwą urządzenia, kodem PIN i odliczaniem. Można sparować kolejno telefon i komputer. Jednocześnie działa jedna sesja sterowania.
- Identyfikator usługi radia jest dostępny już w podstawowej reklamie BLE. Radio ponawia pakiety rozsyłające klucze, jeśli kolejka kontrolera jest zajęta. Baofeng UV5R 0.2.7 i programator WWW poprawiają wybór radia oraz komunikaty o błędach wykrywania, połączenia i parowania.

## S.1.36 · 15 grudnia 2026

### Odbiór, mikrofon i aktualizacje

- Komunikaty Multiwatch rozróżniają odbiór i nośną na **VFO-A** oraz **VFO-B**. Aktywny odbiór wskazuje zielona antena w kształcie Y.
- Podczas nadawania poziom mikrofonu pojawia się w miejscu S-metru na używanej stronie A lub B. Dolny wiersz pozostaje dostępny dla komunikatów i licznika nadawania.
- Dual Watch nasłuchuje odpowiedzi po nadaniu na drugiej stronie także w trakcie ręcznej pauzy A/B. Blokada zajętości uwzględnia odbierane drugie VFO, a nakładające się naciśnięcia PTT wymagają puszczenia obu przycisków przed kolejnym nadaniem.
- Po puszczeniu PTT-B Multiwatch nasłuchuje odpowiedzi na częstotliwości odbioru tego samego kanału. Skan wraca po czasie ciszy ustawionym w **Powrót MW**.
- Po wygaszeniu podświetlenia sterownik LCD zasypia i przestaje odświeżać panel. Po klawiszu lub sygnale obraz wraca po około 120 ms. Ekran pozostaje czarny podczas błysków czuwania.
- **Aktualizacje** służą do aktualizacji systemu i sprawdzenia nowszych dodatków. Instalowanie, aktualizowanie i usuwanie modułów odbywa się w **Dodatkach**.
- Wersje SQ3A mają krótkie oznaczenia, np. **S.1.35**. Listy pokazują pięć najnowszych wydań, a starsze można rozwinąć.
- Tekstowy ekran startowy pokazuje wersję SQ3A, datę i godzinę kompilacji w UTC oraz adres **SQ3A.PL**.
- Karta **Aktualizacje** pokazuje bieżący etap i mierzalny postęp. Wyszukiwanie i filtrowanie są przy katalogu dodatków.
- Strona główna opisuje funkcje oprogramowania SQ3A Edition i wskazuje, jak zgłaszać błędy.

## S.1.35 · 15 grudnia 2026

### Jasny ekran radia i podgląd udostępnianych linków

- **Jasny ekran** zmienia tło ekranu głównego i menu na białe. Tryb można włączać i wyłączać z menu **System** albo przypisanym skrótem. Po wyłączeniu wraca wybrana skórka.
- Strona główna, instalator i programator mają opisy oraz grafikę podglądu udostępnianych linków. Przycisk **Postaw kawę** jest na dole bocznego menu i delikatnie pulsuje, gdy system zezwala na animacje.

- Opisy w menu radia i programatorze wyjaśniają czasy nasłuchu dla 1:1, 1:2 i 1:4 oraz różnicę między oszczędzaniem baterii a uśpieniem.
- Błysk podświetlenia w czuwaniu zostawia wygaszony ekran czarny. Obraz wraca po naciśnięciu klawisza lub po rozpoczęciu odbioru.
- Multiwatch na VFO-B zachowuje ikony kanału wskazanego dużą nazwą. Podgląd skanowania zmienia tylko mały wiersz nad nazwą.
- Aktywny odbiór na ekranie głównym sygnalizuje zielona antena w kształcie Y.
- Katalog pokazuje powiększane zrzuty ekranów Skórek radia i Menedżera zadań. Domyślnym motywem strony i instrukcji jest jasny.
- Programator może po połączeniu zapytać o import kanałów, stref, ustawień, DTMF i VFO albo pobrać je automatycznie, zachowując lokalne zmiany w kopii roboczej.
- Podczas nadawania przez przemiennik ekran pokazuje częstotliwość nadawania. Po zakończeniu nadawania wraca do częstotliwości odbioru.
- Sekcja **System** grupuje ustawienia dźwięku i odbioru, ekranu i S-metru, zasilania i czuwania, klawiszy i menu oraz języka i startu radia.
- Skala S-metru ma pionowe znaczniki +30 i +50 dB oraz cyfry 20, 40 i 60 powyżej S9, także w widoku z dBm.

## S.1.34 · 15 grudnia 2026

### Czytelniejszy S-metr i ustawienie odświeżania

- Ekran główny pokazuje wartość S u góry i poziomą skalę pod wierszem kanału. Po włączeniu dBm skala zwęża się, a poziom w dBm pojawia się po prawej pod wartością S.
- Ustawienie **Odświeżanie S-metru** pozwala wybrać odczyt bieżący lub uśrednianie w przedziale od 100 do 1000 ms, z krokiem 100 ms. Cyfry i pasek aktualizują się razem.
- Multiwatch pomija na liście skanu B wszystkie kanały o częstotliwości odbioru ustawionej na VFO-A. Po zmianie częstotliwości A kanały wracają do skanu zgodnie z zapisanym składem listy.
- Boczne menu strony ma zielony przycisk „Postaw kawę” w stylu SQ3A.pl, dostępny po polsku i angielsku.
- W katalogu aplikacji można powiększać zrzuty ekranów radia. Informacje o trybie badawczym i wymaganiach są pod opisem, na całej szerokości karty.

## S.1.33 · 15 grudnia 2026

### Ciągły odsłuch Multiwatch na VFO-B

- Multiwatch pozostaje na odbieranym kanale B z otwartą bramką szumów. Odbiornik sprawdza priorytetowe VFO-A podczas skanowania i po ustaniu sygnału na B. Klawisz PTT-A nadal pozwala od razu odpowiedzieć na A.
- Strona główna i polska instrukcja pokazują zrzuty z polskojęzycznego firmware’u SQ3A. Kliknięcie powiększa zrzut na stronie.

## S.1.32 · 15 grudnia 2026

### Android, odbiór AM i edytor kanałów

- Android 0.2.6 działa pod nazwą **Baofeng UV5R**. Poprawiono wybór polskich napisów przy angielskim języku systemu. Aplikacja ładuje tłumaczenia ustawień przy pierwszym użyciu i czeka na wynik parowania rozpoczętego przez Androida przed przejściem do sterowania radiem.
- Poprawiono wybór toru audio AM w odbiorniku i rozjaśniono domyślny kolor nieaktywnego VFO. Usunięto ostrzeżenie kompilatora dotyczące znacznika aktualizacji.
- Edytor oddziela SQL 0 od użycia bieżącej wartości VFO. Import kroku strojenia z CHIRP nie ustawia SQL na 0.
- Instalator wyjaśnia, kiedy spróbować PTT-B podczas uruchamiania aktualizacji, i odsyła do zgłoszenia błędu 0x88 dla NRFB V0.05.
- Zakładka **Radiotelefon** grupuje ustawienia podłączonego radia, pozwala je wyszukiwać i pokazuje opisy po polsku i angielsku. Status połączenia przesunięto na lewą stronę nagłówka.
- Edytor stref zajmuje całą szerokość zakładki. Listę kanałów strefy można filtrować i zaznaczać w jednym widoku.
- Poprawiono układ kanałów, ustawień radia, DTMF i VFO na węższych ekranach.

## S.1.31 · 14 grudnia 2026

### Polski w aktualizacjach

- Ekran aktualizacji w radiu w języku polskim pokazuje przetłumaczone potwierdzenie, postęp, wynik oraz komunikaty o błędach. Noty o zmianach przesłane z zakładki **Aplikacje** korzystają z języka radia.
- Zakładka **Aplikacje** oraz instalator przewodowy wyświetlają po polsku postęp i komunikaty aktualizacji. Uzupełniono polskie noty starszych wersji.
- Android 0.2.5 pokazuje po polsku przyczyny odmowy wykonania polecenia przez radio. W podglądzie ekranu językiem napisów nadal steruje ustawienie w radiu.

## S.1.30 · 14 grudnia 2026

### Strona, instalator i historia zmian

- Menu boczne używa jednej karty przeglądarki. W obrębie zdalnego sterowania, aplikacji i narzędzi zmiana widoku zachowuje połączenie z radiem. W menu jest link **Postaw kawę**, po angielsku **Buy me a coffee**.
- Treść i pola dopasowują się do szerokości sekcji instalatora. Historia zmian wyświetla pełne noty SQ3A po polsku i angielsku, po pięć wydań w partii.

### O radiu i oprogramowanie

- Strzałki przełączają dwa widoki w **O radiu**. Pierwszy pokazuje wariant urządzenia, wersję i kompilację. W **Oprogramowanie** znajdziesz kontakt do SQ3A oraz projekt bazowy Open-UV5R-Mini i jego wydanie v1.0.25, od którego powstał fork.

### Przełączanie Multiwatch i nadawanie na B

- Po wybraniu A działa Multiwatch. Na B znika jego ikona i działa zwykły Dual Watch. Klawisz **EXIT** na A wstrzymuje i wznawia listę. Ręczna pauza zostaje zachowana po przejściu na B i z powrotem.
- Przed pierwszym odbiorem PTT-B może nadać na przypisanym kanale B wykluczonym z listy skanu. Ustawienie mocy na B nie powoduje już przekreślenia TX na poprawnie przypisanym przemienniku.
- Tymczasowe pominięcie klawiszem **DÓŁ** dotyczy skanowania. Po ręcznym wybraniu pominiętego kanału na B i powrocie na A można na nim nadać bez przywracania go do listy.

### Puls czuwania i alarm baterii

- W Systemie można wybrać puls zielonej diody, podświetlenia, obu naraz lub go wyłączyć. Ustawienie **Odstęp błysków** określa ich częstotliwość od 1 do 60 sekund.
- Osobny **Alarm baterii** daje dwa czerwone błyski przy niskim poziomie w czuwaniu. Dioda zachowuje ciągły tryb podczas nadawania. Wykryte ładowanie wstrzymuje alert.

### Skórki radiotelefonu

- **Skórki SQ3A 1.1** zawierają pięć gotowych palet radia, podgląd i edytor dziesięciu kolorów. Można zachować sześć własnych skórek z nazwami i wracać do nich po restarcie radia.
- Strona SQ3A Edition udostępnia jasny motyw i Ciemny OLED z opcjonalnym wyborem według systemu. Android używa systemowego trybu jasnego lub ciemnego.

### Menu radiotelefonu

- Menu v2 otwiera osobny ekran edycji z nazwą parametru, wartością i opisem po polsku lub angielsku. W **SYSTEM → WERSJA MENU** można przywrócić klasyczną edycję na liście. Radio zapamiętuje wybór.
- W Menu v2 pozycja **SKANUJ KANAŁ** pozwala przejrzeć stan zwykłego skanowania tego kanału i zmienić go strzałkami. Zmianę zapisuje **MENU**.

### Strona SQ3A Edition

- Jedno menu boczne łączy instalator, sterowanie, aplikacje, narzędzia i historię zmian. Na telefonie menu otworzysz w lewym górnym rogu. Po lewej widać nazwę UV-5R Mini i oznaczenie SQ3A Edition, a po prawej stan połączenia. Motyw Ciemny OLED ma czarne tło i granatowe panele.
- W tabeli kanałów możesz wybrać przesunięcie ±0,6 MHz, ±7,6 MHz, zero albo własną wartość. Kolumny RX i TX pokazują pełne częstotliwości. Uchwyt pozwala przeciągnąć kanał lub całą zaznaczoną grupę.
- Po rozpoznaniu starszego wydania SQ3A strona proponuje obejrzenie aktualizacji. Decyzję można odłożyć. Lista wydań i opisy zmian są dostępne bez podłączania radia.
- SQ3A potwierdził działanie wariantu **5RMINI NRFB z fabrycznym V0.05 na sprzęcie V1.7** na jednym egzemplarzu. Nadal wybieraj plik zgodny z wersją fabryczną.

### Podgląd skanowania

- Podgląd zwykłego skanu pamięci przechodzi do następnego kanału z listy mniej więcej co sekundę. Mały wiersz Multiwatch odświeża się w tym samym tempie. Usunięto postój 220 ms wymuszany wcześniej przez podgląd zwykłego skanu. Gdy skan zatrzyma się na sygnale, ekran od razu pokazuje odebrany kanał.

### Miernik sygnału

- Odczyt dBm i wartość S na ekranie głównym oraz w aplikacji **Miernik S** nie przeskakują przy szybkich wahaniach o 1 dB. Zmiana o 1 dB pojawia się po 250 ms stabilnego odczytu. Zmiany od 2 dB widać od razu przy następnym pomiarze.

### Rozpoznawanie wersji

- **O RADIU** pokazuje przedrostek **SQ3A-**, datę i godzinę kompilacji w UTC z dokładnością do sekundy oraz wariant sprzętu. Wydanie ma numer, a kompilacja robocza krótki identyfikator Git.
- Instalator odróżnia wydania SQ3A od wersji oryginalnego projektu. Po kompilacji wyświetla jej czas. W zakładce **Aplikacje** odczytasz go również z podłączonego radia z nowym firmware.

### Przesunięcie i skanowanie

- **Odstęp przemiennika.** Po zmianie kanału lub strony radio nie przejmuje odstępu z poprzedniego wpisu. Przy zmianie częstotliwości kanału simplex nadawanie podąża za odbiorem. Jeśli w pamięci jest już błędna częstotliwość TX, popraw ją raz po sprawdzeniu RX i TX.
- **Programator.** Zmiana RX w tabeli i zapis przez Enter w edytorze zachowują znak i wartość przesunięcia. Samo otwarcie pola TX na kanale tylko do odbioru nie włącza nadawania.
- **Kanał tylko w Multiwatch.** Wyłącz **SKANUJ KANAŁ**. Krótko naciśnij **# (F) → MENU → \***, zaznacz numer kanału przez **MENU** i zapisz przez **#**. Kanał pozostanie poza zwykłym skanowaniem. Sam wybór strefy go nie doda.
- **Pusta strefa.** Zwykły skan wyświetla **BRAK KANAŁÓW**, gdy wszystkie kanały są wyłączone. Tymczasowe pominięcia zwykłego skanera są niezależne od Multiwatch.
- **Powrót Multiwatch.** Po sprawdzeniu A radio nie dolicza kolejnego minimalnego czasu nasłuchu do ustawionej pauzy, gdy na B nie ma nośnej.

## S.1.29 · 14 grudnia 2026

### Przesunięcie przemiennika w trybie MR

- **Trwały zapis.** Po zatwierdzeniu odstępu lub kierunku klawiszem **MENU** radio zapisuje częstotliwość TX w pamięci wybranego kanału. Wcześniej po zmianie kanału lub restarcie, także po aktualizacji, wracała poprzednia wartość. **EXIT** anuluje edycję. Zmiany ze zdalnych ustawień zapisują się od razu.
- **Pozostałe ustawienia.** Zapis zachowuje nazwę, tony, ustawienia skanowania i pozostałe pola kanału. Kanały tylko do odbioru pozostają bez TX.
- **SR3PO.** Jeśli w pamięci pozostał błędny odstęp, po aktualizacji ustaw raz **ODSTĘP TX/RX** na `7600` kHz i **KIERUNEK SHIFTU** na **−**. Zatwierdź każdą pozycję klawiszem **MENU**. Dla RX 439,200 MHz daje to TX 431,600 MHz.

Sprawdzono w emulatorze zmianę kanału, ponowne uruchomienie i odczyt tej samej pamięci w dwóch wersjach firmware. Test aktualizacji na fizycznym radiu pozostaje do wykonania.

## S.1.28 · 14 grudnia 2026

### Multiwatch VFO-B

- **PTT-B przed pierwszym odbiorem.** Przy włączonej opcji **ODPOWIEDŹ PTT-B** możesz od razu użyć kanału pamięci przypisanego do B, również po restarcie i podczas pauzy. Poprzednio obok nazwy, np. SR3XX, widniało przekreślone TX aż do pierwszego odbioru.
- **Wybór kanału.** Kanał musi należeć do listy, mieć włączone skanowanie i zapisaną częstotliwość TX. Po odbiorze pierwszeństwo ma **OST. RX**. Samo przewijanie listy nie zmienia kanału do odpowiedzi.
- **Komunikaty.** Radio rozróżnia kanał tylko do odbioru, wykluczenie z listy i zmianę ustawień pamięci. Przy odmowie nie wybiera innego kanału.

Sprawdzono w emulatorze z wpisem SR3XX z katalogu programatora. Test na fizycznym radiu pozostaje do wykonania.

## S.1.27 · 14 grudnia 2026

### Aplikacja Miernik sygnału

- **Odczyt dBm i S.** Cztery duże znaki, w tym minus, mieszczą się w osobnym polu. Zmiana liczby nie zasłania już początku napisu S9+20.
- **Odświeżanie.** Miernik podmienia zmienione cyfry oraz fragmenty paska i wykresu. Historia przesuwa się również wtedy, gdy jej pierwszy i ostatni punkt mają tę samą wysokość co poprzednio.
- **Maksimum.** Jasna kreska mieści się w pasku i nie zostawia śladów po zmianie położenia. Krótkie **# (F) → ↑** ustawia maksimum na bieżący pomiar. Dolny wiersz i podpowiedź skrótu są po polsku przy polskim języku radia.

Widok rysuje firmware. Zainstalowany moduł **SIGNAL METER 1.3** można zachować. Próba na fizycznym wyświetlaczu pozostaje do wykonania.

## S.1.26 · 14 grudnia 2026

Zmiany w SQ3A Edition dla Baofenga UV-5R Mini od wersji bazowej Open UV-5R Mini `v1.0.25`.

### Wyświetlanie siły sygnału

- **Płynne odświeżanie dBm i S-metru.** Radio podmienia tylko zmienione znaki i słupki. Wiersz pozostaje widoczny, a jednostka dBm jest w stałym miejscu także przy przejściu między −100 i −99 dBm.
- **Multiwatch VFO-B.** Podczas krótkiej kontroli priorytetowego A pozostaje widoczny ostatni pomiar z B. Po powrocie na B radio wznawia pomiar. Gdy A przejmie odbiór, poziom sygnału widać na A.

### Strona projektu i programator kanałów

- **Wiki po polsku.** Spolszczono bieżącą instrukcję radia, rozdziały o programatorze, katalog aplikacji, poradnik tworzenia modułów i opisy w tabeli API. Wyszukiwarka przyjmuje hasła z polskimi znakami i bez nich. Angielska instrukcja i archiwum wydań są dostępne z nawigacji wiki.
- **Strona SQ3A Edition.** Bezpośrednie wejścia do instalatora, aplikacji, programatora i przemienników. Sekcja o forku przedstawia Artura Kosonowskiego (SQ3A) i prowadzi do SQ3A.pl, kodu forka oraz projektu bazowego. Katalog aplikacji ma filtr kategorii.
- **Przenoszenie kanałów.** Zaznacz pojedynczy kanał lub kilka, przesuń wybór o jeden numer albo wstaw grupę od wskazanego numeru. Rekordy zachowują ustawienia i przynależność do stref. Operację można cofnąć.
- **Przemienniki FM.** Programator wyszukuje wpisy 2 m i 70 cm z Przemienniki.eu po znaku, miejscowości, lokatorze i częstotliwości. Wybrane wpisy trafiają do wolnych miejsc roboczej listy kanałów.

### Skanowanie i nasłuch

- **Odczyt siły sygnału.** W **SYSTEM → S-METR** można wybrać wartość S po prawej, dBm po lewej, oba odczyty albo same słupki. Przekreślone **TX** jest po prawej stronie nazwy kanału.
- **Multiwatch VFO-B**, wcześniej Active Scan. A ma pierwszeństwo, a B przegląda kanały oznaczone **SKANUJ KANAŁ** w swojej strefie. Ekran pokazuje stan Multiwatch i nazwę ostatniego kanału B. PTT-B może domyślnie odpowiedzieć na ostatnim odebranym kanale, a przy ręcznym wyborze B nadaje z jego ustawieniami. **POWRÓT MW** ustala czas przed wznowieniem skanowania, domyślnie 5 sekund.
- **Kanał początkowy Multiwatch.** Do pierwszego odbioru panel B pokazuje przypisany kanał lub częstotliwość VFO. Przypisany kanał ma pierwsze okno w skanie, jeśli należy do listy. Wyłączenie skanowania danego kanału usuwa go także jako bieżący cel odpowiedzi PTT-B.
- **Strefy i kanały Multiwatch.** Lista skanu pozwala połączyć kilka stref z pojedynczymi kanałami. Strefy są na górze. Radio zapamiętuje własny skład i odwiedza wspólny kanał raz w zwykłym obiegu.
- **PTT-A i wstrzymanie Multiwatch.** Nadawanie zatrzymuje skan B, a po PTT-A radio zostaje na A i odlicza powrót podczas ciszy. **EXIT** wstrzymuje i wznawia skan. **F → EXIT** wraca do zwykłego widoku A/B, a **F → 8** z Multiwatch pokazuje samo A.
- **Odbiór i nadawanie na A w Multiwatch.** Dłuższy odsłuch A łapie nośną po przestrojeniu, a kolejne oczekiwania na tony B nie odsuwają sprawdzenia A na ponad sekundę. PTT-A działa także po zwolnieniu PTT-B podczas jego końcówki nadawania.
- **Priorytet A i inteligentny Multiwatch.** Odstęp odsłuchu A można ustawić na 1–5 kanałów B. Tryb inteligentny dodatkowo sprawdza niedawno aktywne kanały. Góra przechodzi dalej przy zatrzymanym skanie, a dół pomija daną częstotliwość do wyłączenia radia.
- **Dźwięk klawiszy.** Domyślnym typem jest cichy klik. W Systemie nadal można wybrać zwykły ton lub wyłączyć dźwięk.
- **Lista kanałów pod skrótem.** Na ekranie głównym naciśnij krótko **# (F)**, a potem **MENU**, aby otworzyć **LISTĘ SKANU**. Z listy uruchomisz skan klawiszem **MENU**. Na ekranie głównym przytrzymanie **#** uruchamia lub zatrzymuje zwykły skan albo wstrzymuje i wznawia Active Scan. Listę i skan można też przypisać do klawisza w **MAPIE KLAWISZY**.
- **Odliczanie Dual Watch po zmianie A/B.** Pasek u góry pokazuje sekundy do wznowienia nasłuchu. W **SKANOWANIE → POWRÓT DUAL WATCH** ustawisz od 1 do 15 sekund, domyślnie **5 sekund bezczynności**. Klawisz, nadawanie i sygnał na wybranej stronie zaczynają odliczanie od nowa.
- **Widoczne kanały zwykłego skanu.** Po przytrzymaniu **#** w trybie pamięci radio wyświetla kolejno numery i nazwy sprawdzanych kanałów. Opcja **POKAŻ KAN. SKANU** przełącza między czytelnym widokiem a szybkim skanem.
- **Opcjonalne dekodowanie DTMF w odbiorze.** W **SYSTEM → DEKODOWANIE DTMF → WYŁ.** można zatrzymać rozpoznawanie cyfr i wywoływanie aplikacji odebranymi kodami. Odebrane tony nadal mogą być słyszalne w rozmowie. Funkcje DTMF podczas nadawania zachowują dotychczasowe działanie.

### Polski interfejs

- **Menu i pomoc aplikacji na radiu.** Dodano polskie nazwy i instrukcje klawiszy dla 50 dodatkowych modułów oraz tłumaczenia ich rozpoznanych stałych etykiet. Identyfikatory aplikacji nadal są używane przez instalator i protokół.
- **Strona SQ3A Edition.** Polski interfejs strony projektu, katalogu aplikacji, zdalnego sterowania, programatora kanałów i kreatora aplikacji. Wyszukiwarka przyjmuje polskie i oryginalne nazwy aplikacji. Ustawienie języka jest wspólne z instalatorem w przeglądarce.
- **Radiotelefon.** Polskie menu, w tym **KANAŁY**, pomoc klawiszy, lista skanu i komunikaty z polskimi znakami. Język wybiera się w **MENU → SYSTEM → LANGUAGE → POLSKI**. **ODSTĘP DIODY** pozwala ustawić odstęp błysków zielonej diody czuwania od 1 do 60 sekund.
- **Instalatory.** Instalator w przeglądarce ma wybór **Language / Język**, a instalator na komputerze można uruchomić przez `python tools/uv5r_flasher.py --lang pl`. Wybrany język radia, ustawienie DTMF i czas pauzy Dual Watch są zapamiętywane w kompilacjach z włączonym zapisem.
- **Kalibracja baterii.** W **SYSTEM → KALIBR. BATERII** można przypisać bieżącemu wskazaniu wartość 100% albo przywrócić skalę fabryczną. Kalibracja dotyczy wyłącznie wskaźnika procentowego.
- **Ekran startowy.** Na czarnym tle widać zieloną, edytowalną nazwę urządzenia, a pod nią mniejszy odczyt naładowania i napięcia baterii. Zapisany wcześniej lub wgrany własny obraz można wybrać w **SYSTEM → EKRAN STARTOWY → OBRAZ**.

### APRS i eksperymentalny odbiór YSF

- **SQ3A Radio 0.2.2 na Androida.** Uzupełniono polskie tłumaczenia ustawień i odpowiedzi radia. Klawisz **# / F** ma opis skrótu do listy skanowania. Polskie pola częstotliwości przyjmują przecinek dziesiętny.
- **SQ3A Radio 0.2.1 na Androida.** Dodano prowadzenie przez parowanie PIN, szczegółowe komunikaty Bluetooth, polski jako język domyślny i przełącznik języka oraz czytelniejszy panel połączenia i sterowania radiem.
- **Przygotowanie TNC KISS.** Firmware udostępnia Androidowi ostatnią poprawną ramkę AX.25, a aplikacja pokazuje odebrane pakiety APRS. Dodano kodek KISS i testy obu kierunków transportu z symulowanym TNC oraz testy reguł przekazywania pakietów APRS-IS.
- **Android i diagnostyka APRS.** Dodano natywny projekt SQ3A Radio z obsługą BLE i USB, podglądem ekranu, klawiaturą i ustawieniami. Zgodny firmware udostępnia zapis pary współrzędnych GPS oraz odczyt liczników synchronizacji, danych, poprawnych ramek AX.25 i błędów FCS.
- **APRS SQ3A 1.6.** Dodano domyślny profil **PL/EU 144,800 MHz**, tryb automatyczny zależny od regionu i ręczne ustawienie. Częstotliwość można zmienić w aplikacji APRS lub na stronie w **Narzędzia → Radiotelefon → Częstotliwość APRS**. W trybie modulacji APRS na ekranie głównym odbiornik pracuje na częstotliwości wybranej strony lub kanału.
- **APRS SQ3A 1.7.** Polskie etykiety listy stacji, wiadomości i ustawień wynikają z języka systemu radia.
- **Odbiór APRS.** Firmware przyjmuje poprawną ramkę także wtedy, gdy modem zużył wszystkie flagi otwierające na synchronizację. Emulator sprawdza listę stacji, odbiór wiadomości i odczyt binarny TNC. Katalog aplikacji w paczce SQ3A otwiera tę samą wersję co instalator.
- **YSF / C4FM.** Prototyp komputerowy dekoduje nagłówki FICH z próbek WAV po demodulacji. Służy do prób z plikami audio. Uruchomienie dekodera w radiotelefonie pozostaje w przygotowaniu.

### Stan testów

Przeszły testy automatyczne, a kompilacje NRF i NRFB zakończyły się powodzeniem w wersjach zwykłej i debug. W emulatorze sprawdzono między innymi filtr listy skanowania, powrót do rozmowy po pauzie Dual Watch, wyłączenie DTMF, zapis ustawień po restarcie i oba tryby ekranu startowego.

Próby opisanych zmian na fizycznym radiu pozostają do wykonania.

[Instrukcja SQ3A](docs/SQ3A.md) · [Plan testów SQ3A](testing.md#sq3a-edition) · [Projekt bazowy Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini)
