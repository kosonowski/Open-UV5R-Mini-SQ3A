# Open UV-5R Mini · SQ3A Edition

Gałąź `sq3a` zaczyna się od tagu `v1.0.25`, commit `b0f95b543434d31e04a11fdf6066faa61e55f77b`. Gałąź `main` śledzi upstream. Porównanie z upstream `91d9bc2` wykazało osobne zmiany w AM, wyglądzie i czasowym pomijaniu kanałów zwykłego skanu. SQ3A wykorzystuje listę pomijanych kanałów z punktu wyjścia.

Autorzy projektu bazowego i jego aplikacji. [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini), [UV-5R-Mini-Apps](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps).

## Jak rozpoznać wersję SQ3A

W **MENU → O RADIU** sprawdź nazwę wydania, czas kompilacji i wariant NRF lub NRFB. Oznaczenie **S.1.36** odpowiada tagowi `v1.0.36`. W nazwie wydania pomijamy środkowe zero. Wydania z serii **v2.1** mają trzy człony i prefiks **v**. Wersja robocza ma po **S.** skrót commitu, np. **S.ABC7A58**. Niżej widać pełny identyfikator kompilacji, w razie potrzeby w dwóch wierszach. Przy zgłoszeniu problemu przyda się zdjęcie całego ekranu.

Strzałki **GÓRA** i **DÓŁ** przechodzą kolejno przez cztery strony. **O radiu** pokazuje urządzenie i kompilację, **Oprogramowanie** kontakt i wydanie bazowe, a **Strona WWW** i **Postaw kawę** mają osobne kody QR. **EXIT** wraca do menu. Na dwóch pierwszych stronach **1** otwiera **Dane systemu**, jeśli są dostępne w kompilacji. [SQ3A.pl](https://sq3a.pl/) · [Kontakt SDR SQ3A](https://sdr.sq3a.pl/) · [Wydanie bazowe](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/releases/tag/v1.0.25)

**KOMPILACJA UTC** podaje czas rozpoczęcia budowania pliku w formacie `RRRR-MM-DD GG:MM:SS`. Oznaczenie pochodzi z zegara komputera kompilującego firmware. Instalator pokazuje czas po zakończeniu kompilacji, a **Aplikacje** odczytują go z radia, jeśli firmware udostępnia tę informację. Starsze pliki nie zawierają tej daty.

Pierwsze osobne wydanie SQ3A z własnym tagiem to **S.1.26**. Instalator, programator i historia zmian pokazują trzy wydania pod nowymi nazwami.

| Wydanie | Poprzednia nazwa | Tag Git |
| --- | --- | --- |
| v2.1.1 | S.1.2.2 | `v1.2.2` |
| v2.1.2 | S.1.2.3 | `v1.2.3` |
| v2.1.3 | S.1.2.4 | `v1.2.4` |

Dotychczasowe binaria pokazują na radiu numer zapisany podczas kompilacji. Wcześniej zainstalowane firmware może pokazywać **SQ3A-1.0.26** lub **S.10.36**. Tagi Git zachowują format `vX.Y.Z`, a aktualizacje przyrostowe nadal identyfikują kompilację po pełnym identyfikatorze.

## Strona projektu i programator

Podgląd linków do serwisu korzysta z pliku [sq3a-og-v5.jpg](../web/img/sq3a-og-v5.jpg) w rozmiarze 1200 × 630 px. Powiększenie zawiera [zrzut ekranu Multiwatch](../web/img/radio-lcd-multiwatch.png). Zdjęcie MINI-5 pokazuje kompozycję z [rzeczywistym zrzutem ekranu SQ3A Edition](../web/img/main_sr3po_direct.png). Przy zmianie grafiki zaktualizuj jej nazwę i metadane Open Graph w publicznych plikach HTML. Serwisy społecznościowe mogą przez pewien czas używać zapisanego podglądu.

Oficjalny adres instalatora i programatora to [uv5r.sq3a.pl](https://uv5r.sq3a.pl/). Na nowej domenie ponownie wybierz radio lub port w oknie uprawnień przeglądarki. Dane robocze zapisane lokalnie w starym programatorze możesz przenieść przez eksport i import listy kanałów. Dotychczasowy programator otworzysz przez [adres do odzyskiwania danych lokalnych](https://kosonowski.github.io/Open-UV5R-Mini-SQ3A/remote.html?legacy=1&lang=pl#tools). Kod i wydania są w [publicznym repozytorium](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A).

[O projekcie](../web/about.html) zawiera przegląd funkcji projektu bazowego i SQ3A Edition po polsku i angielsku. Spis treści prowadzi do opisu m.in. skanowania, zasilania, programatora oraz Androida, a odnośniki przy sekcjach otwierają odpowiednie rozdziały wiki.

W [Instalacji](https://uv5r.sq3a.pl/flash.html?lang=pl) sekcja **Przed instalacją** wyjaśnia przygotowanie radia. Krok 1 służy do wyboru wariantu i wersji fabrycznej, a w kroku 2 wybiera się wydanie do zainstalowania.

W [Aktualizacjach](https://uv5r.sq3a.pl/remote.html?lang=pl#updates) możesz zaktualizować system i użyć przycisku **Zaktualizuj dodatki**, aby wgrać dostępne nowsze wersje już zainstalowanych, zgodnych modułów. Po restarcie i potwierdzeniu nowego firmware programator zapyta, czy od razu zainstalować pozostałe aktualizacje dodatków. Każdą instalację nadal potwierdzasz klawiszem **MENU** na radiu. [Dodatki](https://uv5r.sq3a.pl/remote.html?lang=pl#apps) pozwalają wybierać pojedyncze moduły i usuwać je z radia. Przełączanie widoków z bocznego menu programatora, także na **Start**, zachowuje połączenie z radiem i trwający transfer. Przycisk **Wyślij zmiany do radia** w Dodatkach otwiera pełnoekranowy widok z prośbą o potwierdzenie na radiu, paskiem postępu i informacją o ponownym połączeniu. Po sprawdzeniu wyniku programator wraca do listy. Pozycja **Instalacja** w menu pokazuje wymagania. Właściwy instalator przewodowy otwiera się w osobnej karcie po kliknięciu przycisku **Otwórz instalator w nowej karcie**.

Przy połączeniu przez przewód K1 programator sprawdza odpowiedź radia także na zakładkach innych niż **Sterowanie**. Jeśli wypniesz przewód z radia, status pokaże brak połączenia, nawet gdy adapter nadal jest w komputerze. Po ponownym wpięciu programator porówna identyfikator radia. To samo radio połączy się automatycznie. Przy innym radiu lub starszym firmware bez identyfikatora programator poprosi o potwierdzenie. Kopia robocza pozostanie w przeglądarce. Przed zapisem do innego radia odczytaj je lub świadomie otwórz plik do wgrania. Podczas nadawania firmware może wstrzymać odpowiedzi po przewodzie. Programator wtedy ponowi próbę, a po przejściu z innej karty przeglądarki od razu sprawdzi stan połączenia.

W menu **Połącz** wybierz, czy programator ma po połączeniu zapytać o odczyt, odczytać dane automatycznie, czy czekać na ręczne polecenie. W **Narzędzia → Kopia i przywracanie → Utwórz kopię radia** pobierzesz plik `.uv5r-backup`. Archiwum zawiera kanały, strefy, VFO, DTMF/ANI, obsługiwane preferencje SQ3A, skróty, skład Multiwatch, obraz startowy, oba sloty czcionek i ich przypisania. Starszy JSON nadal otwiera się jako zwykła kopia robocza.

Na drugim radiu otwórz archiwum, połącz urządzenie i wybierz **Przywróć kopię**. Programator przed zapisem proponuje kopię radia docelowego. Odczytuje z powrotem zapisane bloki. Po przywróceniu samych ustawień uruchom radio ponownie. Instalację dodatków zatwierdza się przyciskiem **MENU** na radiu.

Firmware podaje listę i sumy kontrolne zainstalowanych dodatków. Programator dołącza plik, jeśli znajdzie w katalogu dokładnie tę samą kompilację. Przywracanie pokazuje brakujące pliki i sprawdza zgodność z wariantem NRF lub NRFB. Dodatkowe aplikacje w radiu docelowym pozostają w pamięci. Archiwum pomija paletę motywu oraz prywatne dane dodatków, których firmware nie udostępnia programatorowi. Firmware, parowania i kalibracja sprzętu zostają w swoim radiu.

**Narzędzia → Ustawienia** pokazują parametry w kolejności z menu radia. Po połączeniu edytowalne są pozycje udostępnione przez firmware. Zmiany w tej zakładce trafiają od razu do radia. W **VFO** i **Kopia i przywracanie → Ustawienia podstawowe w kopii roboczej** zmiany trafiają do kopii roboczej. Wyślesz je później przyciskiem **Zapisz w radiu**. Obraz startowy i czcionki znajdziesz w zakładce **Radiotelefon**.

Po wejściu do **Dodatków** programator odczytuje z połączonego radia, które moduły są zainstalowane. Możesz ponowić odczyt przyciskiem **Odśwież z radia**. Przełącznik **Kafelki / Lista** zapamiętuje wybrany widok w przeglądarce. Kliknij miniaturę, aby powiększyć podgląd ekranu radia.

Na telefonie przycisk **Aktualizuj system** jest przypięty do dołu zakładki **Aktualizacje**. Pełnoekranowe okno pokazuje postęp aktualizacji systemu i aktualizacji dodatków uruchomionych z tej zakładki.

Po zatwierdzeniu aktualizacji radio wyłącza odbiornik VHF/UHF i wycisza głośnik. Przewód i Bluetooth nadal przesyłają dane. Odbiór wraca po zakończeniu instalacji, w tym po ewentualnym restarcie, po anulowaniu lub po upływie czasu bez danych. Odczyt danych z radia pozostawia odbiór aktywny.

W powiadomieniu o aktualizacji przycisk **Zobacz zmiany** rozwija opis oferowanego wydania. W zakładce **Aktualizacje** otwiera okno z listą zmian wybranej wersji.

[Historia zmian](../web/changelog.html) pokazuje opublikowane wydania na osobnych kartach, po pięć naraz. Narzędzie `web/tools/mksite.py` tworzy `changelog.json` z opisów oznaczonych tagami wydań w [polskiej](../CHANGELOG.md) i [angielskiej](CHANGELOG.en.md) historii zmian. Programator pobiera ten plik do wyświetlenia listy zmian. Test `node tests/firmware_notice.mjs` sprawdza porównanie opublikowanych wersji z identyfikatorem podłączonego radia.

[Formularz zgłoszenia błędu](https://uv5r.sq3a.pl/report.html?lang=pl) wypełnia tytuł i treść na GitHubie. Po zalogowaniu możesz je sprawdzić, opublikować i śledzić odpowiedzi. Zgłoszenie jest publiczne. W [GitHub Issues](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/issues) właściciel odpowiada komentarzem, oznacza przyjęte zgłoszenie etykietą `status: przyjęte` i zamyka je po opisaniu wyniku jako **Completed** (`status: naprawione`) albo **Not planned** (`status: odrzucone`). W opisie naprawy warto podać wydanie albo odnośnik do poprawki.

Na komputerze tabela kanałów i edytor po prawej mają wspólną wysokość. Przy długiej liście nagłówek tabeli pozostaje widoczny, a przy krótkiej przewijasz stronę. Po zawężeniu wyników wyszukiwanie pokazuje listę od początku.

[Instrukcja programatora](../wiki/pl/computer.md) opisuje przesunięcie TX względem RX oraz kolejność kanałów. Przeciągnięcie wstawia wiersze we wskazane miejsce w pełnej pamięci, również podczas filtrowania. Wybór konkretnego numeru zachowuje dotychczasową zamianę miejscami dla jednego kanału. Operacje sprawdza `node tests/cps_host.mjs`.

## Statystyki odwiedzin

W menu instalatora i programatora otwórz **Statystyki odwiedzin**, aby włączyć albo wyłączyć pomiar. Strona wysyła do SQ3A Statistics odsłony sekcji z losowymi identyfikatorami przeglądarki i wizyty. Usługa przetwarza także dane połączenia, m.in. szyfrowany adres IP. Raporty publiczne zawierają dane zagregowane. [Informacja o prywatności](https://stats.sq3a.pl/privacy)

Odmowa, wycofanie zgody, DNT lub GPC blokują pomiar. Wycofanie zgody usuwa identyfikatory zapisane w przeglądarce. Licznik pomija osadzone ramki, pobrania plików i dane z radia, w tym listę kanałów, nazwę oraz APRS. Przejście na inną zakładkę liczy się jako odsłona sekcji. Licznik wizyt jest prowadzony osobno od odsłon przez centralny panel.

## Język polski

- **Wiki.** Strona `/wiki/` otwiera bieżącą instrukcję SQ3A po polsku. Z górnej nawigacji przejdziesz do angielskiej wersji tej samej strony. Wybór wersji firmware prowadzi do oznaczonych archiwów angielskich. Katalog aplikacji korzysta z tych samych tłumaczeń co instalator.
- **Strona w przeglądarce**. Polski jest domyślnym językiem strony projektu, instalatora, katalogu aplikacji, sterowania i narzędzi. Pole **PL / EN** pozwala przełączyć się na angielski i zapamiętuje wybór w przeglądarce. Na małym ekranie menu w lewym górnym rogu zawiera wybór języka i motywu. Wyszukiwarka katalogu działa także po oryginalnych nazwach aplikacji i przyjmuje polskie hasła bez znaków diakrytycznych. Podstawowe identyfikatory protokołu, wpisy katalogów zewnętrznych i dane wczytane z radia zachowują oryginalną treść.
- **Instalator w przeglądarce**. Po przełączeniu języka instalator otwiera stronę od nowa i resetuje wybrane pliki oraz potwierdzenia ryzyka. Pierwszeństwo ma wersja wskazana przy budowie serwisu przez `--installer-head`. W innym przypadku instalator proponuje najnowsze wydanie SQ3A. Bez wydań forka korzysta z gałęzi `sq3a`, jeśli jest dostępna.
- **Instalator na komputerze**. Polecenie `python tools/uv5r_flasher.py --lang pl` otwiera polskie okno. Bez parametru wybiera język z ustawień systemowych. Dzienniki protokołu, interfejs CLI i szczegóły błędów bibliotek pozostają po angielsku.
- **Radiotelefon**. W angielskim menu wybierz **MENU → APPEARANCE → LANGUAGE → POLSKI**. Powrót przez **MENU → WYGLĄD → JĘZYK → ENGLISH**. Tryby menu, lista skanowania i aplikacje korzystają z polskich znaków. System tłumaczy nazwy i pomoc klawiszy 50 dodatkowych modułów oraz ich rozpoznane stałe etykiety. Zakres weryfikacji i pozostałe teksty opisuje [audyt lokalizacji](SQ3A-LOCALIZATION.md).

W języku polskim ekran postępu na radiu pokazuje **TRWA AKTUALIZACJA** i **NIE WYŁĄCZAJ RADIA**. Za ten ekran odpowiada rdzeń startowy. Jeśli używasz starszego rdzenia i nadal widzisz angielski komunikat, potrzebna jest pełna instalacja przewodowa, która wymienia również rdzeń.

## Menu v2 na radiu

Menu główne mieści dziewięć pozycji i pokazuje wersję firmware w nagłówku. Strzałkami przewiniesz listę do kolejnych pozycji. W podmenu u góry widzisz nazwę kategorii, np. **WYGLĄD**, a na dole wartość podświetlonej pozycji. Niższa stopka pozwala pokazać osiem wierszy tekstu standardowego lub siedem wierszy większego tekstu.

Krótko naciśnij przycisk latarki podczas przeglądania menu, aby otworzyć **Opcje menu**. Znajdziesz tam wyszukiwanie, numerację, rozmiar tekstu, wersję menu, czas automatycznego wyjścia i pomoc klawiszy. **EXIT** wraca do poprzedniego widoku.

Wybierz **MENU → SZUKAJ W MENU** albo naciśnij **\*** podczas przeglądania menu. Wpisz fragment nazwy klawiszami **2–9**, naciskając klawisz kilka razy, aby wybrać kolejną literę. **0** wstawia spację, **\*** usuwa ostatni znak, a **#** przełącza litery i cyfry. Pisz bez polskich znaków, np. **ODBIOR**, **JEZYK** lub **WYGLAD**. Strzałkami wybierz wynik i naciśnij **MENU**, aby przejść do pozycji albo otworzyć kategorię.

Wejdź do sekcji menu, zaznacz ustawienie i naciśnij **MENU**. Na osobnym ekranie zobaczysz nazwę parametru, jego wartość i opis działania. Opis używa języka radia. Na przykład w **Trybie odsłuchu** zmienia się wraz z wyborem Single VFO, Single Watch, Dual Watch lub Multiwatch VFO-B.

Strzałki zmieniają wartość, **MENU** zatwierdza lub kończy edycję, a **EXIT** wraca do listy. Ustawienia stosowane na bieżąco, takie jak głośność, nadal reagują od razu. Przy **Skanuj kanał** w Menu v2 zatwierdź zmianę drugim naciśnięciem **MENU**. Skróty i pozycje uruchamiające aplikacje lub skanowanie otwierają je bezpośrednio.

W **MENU → WYŚWIETLANIE → WERSJA MENU** wybierz domyślne **V2 Z OPISEM** albo **V1 KLASYCZNE**, gdzie edycja odbywa się na liście. Zatwierdź wybór klawiszem **MENU**. Radio zapamięta go po wyłączeniu.

W **MENU → WYGLĄD → ROZMIAR TEKSTU** wybierz **DUŻY**, aby zobaczyć sześć pozycji menu z większymi nazwami. Gdy zaznaczona nazwa się nie mieści, po chwili zacznie się przewijać. **STANDARDOWY** pokazuje siedem pozycji naraz.

W **WYGLĄDZIE** znajdziesz podświetlenie, wygląd VFO, S-metr, wskaźnik baterii, ekran startowy, język i wersję menu. **SYSTEM** zawiera dźwięk, kalibrację akumulatora, zasilanie, klawisze i diagnostykę. **System → Dźwięk TOT** włącza lub wyłącza lokalny sygnał po odcięciu nadawania. Domyślnie sygnał jest włączony.

Gdy przeglądasz menu, **A/B** przełącza między kategoriami a widokiem **CAŁE MENU**. W tym widoku wpisz numer pozycji z listy, np. `88`, i naciśnij **MENU**, aby ją otworzyć. Jeżeli po wpisaniu krótszego numeru ekran nadal pokazuje podkreślenie, pierwsze **MENU** zatwierdzi numer. Menu otwiera listę kategorii, a pozycje w działach mają domyślnie wspólną numerację. **System → Numeracja menu** pozwala przełączyć numerację na osobną dla każdego działu.

W **MENU → WYGLĄD → STYL IKON VFO** tryb **KLASYCZNY** pokazuje pełne kolorowe tła, a **DELIKATNY** kolorowe napisy na stonowanym tle. **WYŁ.** ukrywa belkę w widoku jednego i dwóch VFO oraz w VFO Focus. W widoku jednego VFO i w VFO Focus duża nazwa lub częstotliwość jest wtedy nieco niżej. W klasycznym układzie dwóch VFO dodatkowo powiększa litery, centruje nazwę w pionie i pogrubia skalę S-metru. Obok nazwy lub częstotliwości w widoku dwóch VFO nadal widać moc nadawania **H** lub **L**. Kanał odbiorczy jest oznaczony przekreślonym **TX**. Przy odwróconych częstotliwościach odbioru i nadawania nad S-metrem właściwego VFO pojawia się **R**. W układzie **Duże nazwy** możesz wybrać każdy styl belki. Wyłączenie belki zwiększa wysokość liter, a moc H/L nadal widać obok oznaczenia VFO.

W **MENU → WYGLĄD → OZNACZENIE VFO** wybierz **TŁO**, aby oba VFO zachowały pełną jasność. Wybrane VFO ma delikatne granatowe tło, a w trybie dziennym jasnoniebieskie. **PRZYCIEMNIENIE** przyciemnia nieaktywną stronę. Oba ustawienia działają także w układzie **Duże nazwy**. Kolory odbioru i nadawania pokazują, która strona pracuje.

Przy wyłączonym radiu przytrzymaj **1** (jedno VFO), **2** (dwa VFO z nasłuchem aktywnej strony), **3** (Dual Watch) albo **4** (Multiwatch VFO-B) i włącz radio. Po uruchomieniu puść klawisz. Wybrany tryb jest zapamiętywany na kolejne uruchomienia.

Po zapisie do pamięci w prawym dolnym rogu na chwilę pojawia się dyskietka. Skróty pokazują na dole wynik działania, np. wybraną moc nadawania. Po zapisaniu kanału komunikat podaje jego numer.

W **MENU → NADAWANIE → LIMIT CZASU TX** ustaw czas ciągłego nadawania. Podkreślenie nadawczego VFO skraca się, a na dole widać czas do końca, np. **TOT 0:07 VFO-B**. Przez ostatnie dziesięć sekund czerwona dioda miga cztery razy na sekundę. Po osiągnięciu limitu radio kończy nadawanie i daje lokalny sygnał dźwiękowy.

**MENU → SYSTEM → JASNY EKRAN** włącza białe tło i ciemne napisy na ekranie głównym i w menu. Radio zapamiętuje tryb po wyłączeniu. Aby przełączać go skrótem, otwórz **MENU → SYSTEM → MAPA KLAWISZY**, wybierz gest, np. **= KRÓTKO**, i przypisz **JASNY EKRAN**. Po wyłączeniu trybu wraca aktualna skórka. Osobno instalowane aplikacje korzystają z własnych palet.

## Domyślne klawisze i szybkie menu

Po pierwszym uruchomieniu oprogramowania przytrzymanie **V/M** otwiera wbudowany podgląd siły sygnału z wartościami S i dBm dla wybranego VFO. Przytrzymanie **A/B** pokazuje listę trybów odsłuchu. Dwa naciśnięcia bocznego **=** otwierają listę skanu, a przytrzymanie **=** włącza monitor na czas naciskania. Aktualizacja zachowuje zapisane przypisania.

Na ekranie głównym naciśnij krótko **# (F)** i przytrzymaj **A/B**, aby przełączyć **VFO Focus**. Widok powiększa słyszany lub nadający VFO, a w ciszy pokazuje wybraną stronę. Korzysta z ustawienia **Widok jednego VFO**. Dual Watch i Multiwatch działają w tle, a ponowienie skrótu przywraca poprzedni widok.

W widoku **Siła sygnału** odczyt zmienia się co 0,5 dB. Pełny S-metr korzysta z tej samej podziałki co ekran główny. Strzałka **GÓRA** włącza dodatkową skalę 12 dB (±6 dB od punktu odniesienia), a kolejne naciśnięcie zwęża ją do 6 dB (±3 dB). **DÓŁ** poszerza i wyłącza skalę. **MENU** ustawia bieżący odczyt jako punkt odniesienia. Wartość obok zoomu pokazuje zmianę od tego punktu, również poza zakresem paska. Ustawienie **Odświeżanie S-metru** reguluje uśrednianie odczytów.

Na ekranie głównym przytrzymaj **MENU** i puść klawisz. Naciśnij `1`–`9` lub `0`, żeby otworzyć przypisane ustawienie albo aplikację. Możesz też wybrać pozycję strzałkami i uruchomić ją przez **MENU**.

Zaznacz pozycję strzałkami i naciśnij `#`, żeby wybrać nowe przypisanie. Przejdź do ustawienia albo zainstalowanej aplikacji i zatwierdź przez **MENU**. `*` usuwa zaznaczony skrót, a naciśnięcie pustego numeru od razu otwiera listę wyboru. Radio zapamiętuje skróty po wyłączeniu.

Na początku **6** otwiera ustawienie podświetlenia, **7** ustawienie S-metru, a **8** ustawienie sposobu wyświetlania stanu akumulatora. Pełną listę podają [Klawisze i skróty](../wiki/pl/keys.md#quick-menu).

Krótkie **MENU** otwiera zwykłe menu. Jeśli długie **MENU** ma już przypisaną inną funkcję, użyj **MENU → SYSTEM → SZYBKIE MENU** albo zmień przypisanie w **MAPIE KLAWISZY**.

Na ekranie głównym przytrzymaj latarkę, aby wyświetlić pomoc klawiszy. Na pierwszej stronie wybierz numer od **1** do **7**, aby zmienić przypisanie. Strzałki przełączają akcje w edytorze, a w pomocy przechodzą o całą stronę. **MENU** zatwierdza zmianę, **EXIT** ją anuluje. **MENU** z widoku pomocy otwiera całą Mapę klawiszy.

## Skórki SQ3A

Na stronie wybierz **Jasny**, **Ciemny OLED** lub **Według systemu**, aby przeglądarka używała jednej z tych dwóch palet zgodnie z ustawieniem urządzenia. Na telefonie lista **Motyw** jest w menu bocznym. Android stosuje jasny lub ciemny tryb systemu.

Na radiu otwórz **MENU → APLIKACJE → SKINS** po zainstalowaniu aplikacji **Skórki SQ3A** z katalogu. Strzałki zmieniają podgląd. Do wyboru są **Fioletowa noc**, **Neonowy port**, **Pustynne złoto**, **Palmowe wybrzeże**, **Słoneczna zatoka** i **Fabryczne**. **MENU** stosuje wybraną skórkę, a **3** na liście przełącza język polski i angielski.

1. Naciśnij **\***, aby edytować wybraną skórkę, albo **0**, aby zacząć od bieżących kolorów radia. Strzałkami wybierz element ekranu i otwórz jego kolor przez **MENU**.
2. Wybierz składnik RGB klawiszami **4** i **6**. Strzałki zmieniają wartość o jeden, a **2** i **8** o osiem. **MENU** zatwierdza zmianę, a **EXIT** ją anuluje. Podgląd pokazuje stare i nowe kolory oraz fragment ekranu radia.
3. Na ekranie edycji naciśnij **0**, wybierz jedno z sześciu miejsc, wpisz nazwę i potwierdź **MENU**. Przy zbyt małym kontraście aplikacja zostawi Cię w edytorze. Zapisana skórka pojawia się na liście. Wybierz **MENU**, aby ją zastosować.

Biblioteka i używana skórka są dostępne po restarcie radia. Usunięcie aplikacji z radia usuwa jej bibliotekę. Czcionki wybierzesz w aplikacji **THEME**.

## Ekran startowy

W **kroku 2 instalatora → Pierwsze uruchomienie** wybierz język menu oraz **Układ VFO po uruchomieniu**. Podgląd LCD reaguje na wybór trybu VFO, S-metru i dolnej belki ikon. Przy opcji **Zachowaj tryb radia** podgląd pokazuje przykład z dwoma VFO. **Ekran powitalny** to osobny wybór.

Ustawienia trafiają do kompilacji z instalatora i służą do pierwszej konfiguracji radia bez zapisanych preferencji SQ3A. Aktualizacja zachowuje zapisane preferencje i tryb VFO. Styl ikon VFO wybierasz dla widoku jednego i dwóch VFO.

Domyślnie podświetlenie i limit bezczynności menu wynoszą 30 s. Menu numeruje pozycje od 01 w każdym dziale, a **A/B** otwiera listę z numeracją globalną. Belka ikon VFO jest wyłączona. Jeden VFO pokazuje historię RX/TX i wykres. S-metr pokazuje jednostki S z uśrednianiem 500 ms. W czuwaniu dioda pulsuje co 5 s, a przy niskim poziomie baterii daje trzy krótkie czerwone błyski co 10 s.

Wybierz **Nazwa i bateria**, **Logo projektu** albo **Od razu ekran VFO**. Po instalacji możesz zmienić te ustawienia w **MENU → WYŚWIETLANIE → JĘZYK** i **EKRAN STARTOWY**. Własny obraz wgrasz z instalatora po podłączeniu radia.

W trybie **Nazwa i bateria** na czarnym tle pojawia się zielona nazwa urządzenia. Pod nią mniejszą czcionką widać procent naładowania i napięcie baterii, np. **93% / 8,17 V**. Procent uwzględnia kalibrację wskaźnika baterii. Nazwę można ustawić w **MENU → WYŚWIETLANIE → NAZWA RADIA** lub w **Narzędzia → Ustawienia → Wygląd → Nazwa radia**. Mieści do 12 znaków i jest też używana w Bluetooth. Dłuższy napis dzieli się na dwie linie.

Na dole tekstowego ekranu startowego widać szarym drukiem wersję SQ3A Edition, datę i godzinę kompilacji w UTC oraz adres **SQ3A.PL**. Pełny identyfikator kompilacji odczytasz w menu **O RADIU**.

Dotychczasowy obraz można wyświetlić po wybraniu **MENU → WYŚWIETLANIE → EKRAN STARTOWY → OBRAZ**. Instalator w przeglądarce przyjmuje plik graficzny, np. PNG, lub kopię obrazu w formacie `.bin` (128 × 128, RGB565, 32 768 bajtów). Zmiana trybu na **TEKST** zachowuje obraz w pamięci. Przy pustej pamięci obrazu radio pokazuje nazwę i stan baterii.

## Kalibracja wskazania baterii

Po zakończeniu ładowania wybierz **SYSTEM → KALIBR. BATERII → USTAW OBECNE 100%** i potwierdź przez **MENU**. Radio użyje aktualnego pomiaru jako punktu 100% na górnym odcinku skali procentowej.

Aby skorygować wskazanie przy częściowym naładowaniu, wybierz **SYSTEM → KALIBR. BATERII → WPISZ PROCENT**, wpisz klawiszami aktualny poziom, np. `65`, i zatwierdź przez **MENU**. Klawisz `*` usuwa cyfrę, a **EXIT** anuluje wpis. Radio zapamiętuje ten punkt razem z wcześniej ustawionym 100%, jeśli oba pomiary mieszczą się na skali we właściwej kolejności. Wpisanie `100` działa tak samo jak **USTAW OBECNE 100%**. **PRZYWRÓĆ SKALĘ** usuwa oba punkty.

Kalibracja wpływa na wskazanie procentowe ekranu głównego i tekstowego ekranu startowego. Progi ochrony i ładowanie nadal korzystają z odczytów fabrycznych.

## Dodatek Bateria

Zainstaluj **Baterię** przez kartę **Dodatki** po aktualizacji firmware. Na radiu otwórz **MENU → Aplikacje → Bateria**. Strzałki zmieniają widok, a **EXIT** wraca do radia.

- **Stan** pokazuje napięcie, skorygowany procent i szacowany czas pracy. Prognoza pojawia się po co najmniej 30 minutach czytelnego spadku. Podczas wykrytego ładowania jest ukryta.
- **Historia** pokazuje średnie poziomy w odstępach 5 minut do około 5 godzin. Przerwa na wykresie oznacza brak pomiaru. Próbki podczas nadawania i przez 30 sekund po nim są pomijane, by nie brać chwilowego spadku napięcia za rozładowanie.
- **Czas pracy** pokazuje czas i udział procentowy nadawania, odbioru oraz czuwania od włączenia. Procent oznacza udział czasu w trybie. Radio nie mierzy oddzielnego poboru prądu w tych trybach.
- **Kalibracja** pokazuje poziom bazowy i wyświetlany, źródło progów, punkt pełnego naładowania oraz ręczny punkt procentowy. Edycja jest w **MENU → System → Kalibr. baterii**.

Historia powstaje także przy zamkniętym dodatku i zaczyna się od nowa po uruchomieniu radia. Prognoza korzysta z ostatniego trendu i może się zmienić przy innej intensywności nadawania, zmianie głośności lub podświetlenia.

## Siła sygnału

W **MENU → WYGLĄD → WYGLĄD VFO → DUŻE NAZWY** oba VFO dostają pełną skalę z numerami 1, 3, 5, 7, 9 oraz +20, +40 i +60 dB. Pasek wypełnia fragmenty segmentów zgodnie z poziomem sygnału. Odbierana nazwa zmienia kolor na zielony, nadawana na czerwony, a tło wyróżnia wybrane VFO. Podczas nadawania ekran pokazuje częstotliwość TX, czas do końca TOT i poziom mikrofonu, jeśli miernik mikrofonu jest włączony.

Gdy Multiwatch odtwarza kanał na B, przytrzymaj **V/M**, aby mierzyć ten kanał. Widok pokazuje jego częstotliwość i zachowuje nasłuch także między transmisjami. **EXIT** wznawia pracę Multiwatch z dotychczasowym wyborem A/B. **PTT-B** odpowiada na mierzonym kanale zgodnie z regułami Multiwatch.

Wartość S pojawia się po prawej w wierszu kanału. Pod tym wierszem jest pozioma skala, a po włączeniu dBm także przybliżony poziom sygnału, np. **−83 dBm** pod **S9+10**. Odczyt pojawia się przy odbierającej stronie A albo B, także w trybach Dual Watch i Multiwatch VFO-B. Powyżej S9 wartość S jest podawana co 10 dB, jak w aplikacji SIGNAL METER. Na VHF/UHF **S9 odpowiada −93 dBm**. [IARU Region 1, zalecenie R.1](https://www.iaru-r1.org/wp-content/uploads/2024/11/VHF_Handbook_V10_02.pdf#page=107)

W **MENU → WYGLĄD → S-METR** wybierz **S + dBm** (domyślnie) lub **TYLKO S** z pełną skalą. W układzie **Duże nazwy** opcja **TYLKO dBm** pokazuje sam wynik, a **WYŁ.** ukrywa odczyt. W klasycznym układzie **TYLKO dBm** pokazuje wynik obok krótszej skali, a **WYŁ.** przywraca klasyczne słupki. Opcja jest też dostępna w aplikacji Android i **Narzędzia → Ustawienia → Wygląd → S-metr**. W kompilacjach z zapisem wybór obowiązuje także po ponownym włączeniu radia.

W **MENU → WYGLĄD → STYL S-METRU** wybierz **Cienki**, z liczbami pod paskiem, lub **Gruby**, z liczbami w częściowo wypełnianych segmentach. Oba style działają w układzie jednego i dwóch VFO. **Automatyczny** wybiera grubą skalę w układzie **Duże nazwy**, a cienką w pozostałych.

Powyżej S9 obie skale pokazują liczby **20, 40 i 60 dB**. Na cienkiej skali krótkie pionowe kreski oznaczają **+30 i +50 dB**.

Cienka i gruba skala wypełniają się na zielono do S9 włącznie. Powyżej S9 wypełnienie ma kolor zakresu +dB, domyślnie żółty.

Gdy S-metr jest włączony, podziałkę widać stale na obu wyświetlanych VFO. Każda strona bez pomiaru ma przyciemnioną skalę, także podczas odbioru lub nadawania na drugiej stronie. Ikona anteny świeci na zielono podczas odbioru i na czerwono podczas nadawania.

Od wersji **1.0.26** radio odświeża tylko zmienione znaki i słupki. Podczas krótkiej kontroli A po ustaniu sygnału na B w Multiwatch na B pozostaje ostatni pomiar z tego kanału. Po powrocie odbiornika na B wskazanie pochodzi znów z bieżącego pomiaru. Jeśli A przejmie odbiór, wskazanie B znika.

W **MENU → WYGLĄD → ODŚWIEŻANIE S-METRU** wybierz **BIEŻĄCE** albo przedział od **100 do 1000 ms** z krokiem **100 ms**. Przy ustawionym przedziale pierwszy pomiar pojawia się od razu, a kolejne średnie aktualizują liczby i skalę równocześnie. W trybie **BIEŻĄCE** na ekranie głównym i w mierniku wbudowanym zmiana poziomu o 1 dB pojawia się po 250 ms stabilnego odczytu. Większa zmiana jest widoczna przy następnym pomiarze.

Podczas nadawania poziom mikrofonu pojawia się w miejscu skali S-metru na używanej stronie A lub B. Pasek jest oznaczony **MIKR** i działa także przy wyłączonej skali S-metru. Wyłączysz go w **MENU → SYSTEM → POZIOM MIKR.**. Dolny wiersz służy wtedy do wyświetlania komunikatów i licznika nadawania.

### Aplikacja Miernik sygnału

**Miernik S 2.0** jest dołączony do domyślnej kompilacji. Otworzysz go z menu aplikacji, przytrzymaniem **4** lub domyślnym przytrzymaniem **V/M**. **F → 4** pozostaje skrótem do FREQ COPY, gdy ten dodatek jest zainstalowany.

W wydaniu **S.1.51** (pierwotnie S.1.2.1) skrót **V/M** otwiera wbudowany ekran **Siła sygnału**. Jeśli masz **Miernik S 2.0** jako dodatek w tej wersji, otwórz go przytrzymaniem **4** lub z menu aplikacji.

Miernik pokazuje dBm z krokiem 0,5 dB, wartość S i wykres z ostatnich 60 sekund. Strzałki zmieniają zbliżenie, a **MENU** ustawia punkt odniesienia. Klawisz **=** w nowym firmware przełącza historię RX/TX. Klawisz **\*** otwiera nastawę uśredniania od **100 do 1000 ms** lub tryb **BIEŻĄCE**. W nowym firmware możesz też użyć **#**, a zapis przez **MENU** stosuje tę samą nastawę na ekranie głównym. **EXIT** cofa niezatwierdzoną zmianę.

W **Radiu FM** naciśnij **=** lub **MENU**, aby zacząć albo przerwać szukanie następnej stacji. **A/B** albo **V/M** przełącza ekran RDS, jeśli odbiornik FM wystartował. **EXIT** wraca z RDS do widoku stacji. Jeżeli radio wyświetla błąd uruchomienia FM, **MENU** ponawia próbę.

W **MENU → SYSTEM → PULS CZUWANIA** wybierz **WYŁ.**, **DIODA**, **PODŚWIETLENIE** lub **DIODA + PODŚW.**. Błysk podświetlenia działa po wygaszeniu ekranu przez zwykły licznik. W trakcie błysku obraz LCD pozostaje wygaszony. Jeżeli klawiatura Twojego egzemplarza jest podłączona do tej samej linii podświetlenia, rozbłyśnie razem z nim.

Po zgaśnięciu podświetlenia sterownik LCD zasypia, jeśli ustawienia czuwania i ostrzeżenie przed uśpieniem nie wymagają błysku. Gdy błysk jest przewidziany, panel pozostaje aktywny z czarną planszą. Radio nie przesyła wtedy nowych klatek interfejsu do LCD. Po naciśnięciu klawisza lub otwarciu blokady szumów podświetlenie wraca po narysowaniu aktualnego obrazu. Wybudzenie uśpionego sterownika trwa około 120 ms. Stan odbiornika zależy od ustawień **OSZCZĘDZANIE** i **UŚPIENIE**. Podgląd w programatorze nadal się odświeża przy wygaszonym LCD.

Po automatycznym wygaszeniu pierwszy klawisz funkcyjny tylko przywraca obraz. Puść go i naciśnij ponownie, aby wywołać funkcję. Przytrzymanie klawisza wybudzającego także nie uruchamia skrótu. PTT-A i PTT-B działają od razu.

**ODSTĘP BŁYSKÓW** ustala odstęp pulsu czuwania od 1 do 60 sekund (domyślnie 5). W **ALARMIE BATERII** wybierz **Dioda**, **Dioda + sygnał**, **Sygnał** lub **Wył.**. Domyślnie działa sama dioda. Przy niskim stanie baterii daje trzy szybkie czerwone błyski co 10 s. Sygnał dźwiękowy rozbrzmiewa co minutę. Alarm działa w czuwaniu poza ładowaniem. Wcześniejsze ustawienie **Wł.** odpowiada opcji **Dioda**, a **Wył.** zachowuje wyłączenie alarmu.

Czasy nasłuchu w trybach 1:1, 1:2 i 1:4 oraz zasady budzenia radia opisuje [instrukcja menu](../wiki/pl/menu.md).

## Kanały i przemienniki w przeglądarce

W edycji kanału **Blokada szumów → Użyj bieżącego VFO** pozostawia próg aktywnej strony A lub B. **0 · Blokada wyłączona** oznacza, że w zwykłym odsłuchu głośnik pozostaje otwarty także bez sygnału. Stare kanały bez własnego SQL i importy z CHIRP pokazują opcję użycia bieżącego VFO. Kanały z zapisanym SQL 0 zachowują tę wartość.

W **Narzędzia → Kanały** na komputerze kliknij wiersz, aby edytować kanał w prawym panelu. Na telefonie edytor otwiera się osobno po wybraniu **Edytuj kanał**. Gdy zaznaczysz przynajmniej jeden kanał, u dołu pojawi się pływający pasek z licznikiem. **Edycja zbiorcza** otwiera ustawienia zaznaczenia, a **Odznacz** usuwa zaznaczenie wszystkich kanałów.

Zmiany w edytorze trafiają automatycznie do kopii roboczej. Nazwa aktualizuje się w trakcie wpisywania, a częstotliwość i przesunięcie zatwierdzasz klawiszem **Enter** lub przejściem do innego pola. Przycisk **Kopiuj jako CSV** kopiuje jeden kanał w formacie CHIRP. Do przesłania zmian do radia użyj przycisku **Zapisz w radiu** i potwierdź zakres.

**Przenieś w górę** i **Przenieś w dół** zmieniają numery o jeden. **Przenieś do numeru** zamienia miejscami pojedynczy kanał z zajętym miejscem docelowym lub wstawia kilka kanałów jako blok od wskazanego numeru. Pozostałe kanały zachowują wzajemną kolejność przy wstawianiu bloku. Ustawienia i przynależność do stref podążają za kanałem, a zmiany możesz cofnąć. Po zmianie numeracji sprawdź indywidualne wybory listy Multiwatch, które radio zapisuje według numerów pamięci w osobnych ustawieniach.

W **Narzędzia → Kanały** przycisk **Dodaj przemiennik** otwiera katalog analogowych przemienników FM z pasm 2 m i 70 cm. Wpisz znak, miejscowość, lokator lub częstotliwość. Zaznacz jedną lub kilka pozycji i wybierz **Dodaj zaznaczone do kanałów**. Programator używa wolnych miejsc, pomija istniejące odpowiedniki i wraca do listy z zaznaczonymi nowymi kanałami. Opcja **Tylko odbiór** przygotowuje kanały bez częstotliwości nadawania. Katalog można też otworzyć bezpośrednio w **Narzędzia → Przemienniki**. Kliknij nagłówek kolumny, żeby sortować, a kolejnym kliknięciem odwróć kolejność. Na telefonie służy do tego pole **Sortuj według**.

Na stronie jest widoczna data danych z [Przemienniki.eu](https://przemienniki.eu/eksport-danych/). Plik katalogu odświeża się poleceniem `node web/tools/mkrepeaters.mjs YYYY-MM-DD`, podając datę pobrania. Przeglądarka pobiera mały katalog z GitHub Pages.

### Przemienniki na radiu

**Miernik sygnału** jest częścią systemu. Domyślna kompilacja zawiera też moduły **Bateria**, **Informacje o Bluetooth** i **Programowanie przez Bluetooth**. Po pełnej instalacji otwórz je z listy aplikacji w radiu. W ustawieniach kompilacji można także wybrać wbudowaną kopię przemienników. Narzędzia Bluetooth wymagają kompilacji z BLE, a programowanie korzysta z domyślnie włączonej obsługi CHIRP i sparowanego urządzenia.

W programatorze otwórz **Dodatki → Przemienniki** i wybierz **Zainstaluj**. Jeśli radio ma kopię wbudowaną, wybierz **Przenieś**. Programator zwalnia 32 KiB w głównej pamięci dopiero po przyjęciu dodatku przez radio. Przy przeniesieniu ustawienia skanowania mogą wymagać ponownego ustawienia. Katalog działa w radiu bez internetu. Obejmuje polskie przemienniki analogowe FM 2 m i 70 cm oznaczone w źródle jako działające lub testowane.

- **GÓRA/DÓŁ** wybiera pozycję. **1** otwiera wyszukiwanie po fragmencie znaku. Klawisz **#** w polu tekstowym przełącza litery i cyfry.
- **V/M** otwiera listę okręgów znaków **SR0–SR9**. Wybierz cyfrę lub użyj strzałek i zatwierdź przez **MENU**. Tu widać datę katalogu.
- **=** włącza lub wyłącza odsłuch. Po przewinięciu radio słucha wyjścia bieżącego przemiennika z bramką szumów. Wyjście z aplikacji przywraca poprzedni VFO.
- **2** uruchamia skan bieżącej listy. **3** otwiera ustawienia skanu, w tym wybór kilku okręgów, przerwę od 0 do 60 sekund (domyślnie 10) i skan inteligentny. Tryb inteligentny przeplata pozycje z listy z ostatnio słyszanymi. **EXIT** zatrzymuje skan.
- Gdy radio wykryje nośną, pozostaje na wyjściu przemiennika. Po zaniku nośnej odlicza czas do wznowienia. W tym czasie możesz nacisnąć PTT, aby odpowiedzieć na wejściu przemiennika z jego tonem dostępu i małą mocą. Radio stosuje blokady TX. Jeśli kilka skanowanych wpisów ma to samo wyjście i różne parametry TX, zawęź listę za pomocą okręgu lub znaku.
- Jeden pasek ikon pokazuje skróty **1**, **2**, **3** i **=**. Pod **MENU** znajdziesz wyszukiwanie, sterowanie skanem, ustawienia, wybór okręgu, odsłuch oraz pozycję **VFO lub pamięć**. Otwarcie MENU wstrzymuje przeskakiwanie między kanałami. **EXIT** z menu wznawia rozpoczęty skan.
- **MENU → 6 → 1 lub 2** ustawia odpowiednio VFO A lub B, zachowując częstotliwości RX i TX oraz ton dostępu z bazy. **MENU → 6 → 3** zapisuje pozycję w pierwszym wolnym kanale. Wpisy bez danych TX i splity poza zakresem ustawienia VFO można zapisać w pamięci.

Podczas działania dodatku radio rezerwuje oba przyciski PTT i wstrzymuje programowanie po przewodzie. Po wyjściu z dodatku przewód jest ponownie dostępny.

Przy przygotowaniu wydania pobierz świeży eksport poleceniem `node web/tools/mkrepeaters.mjs YYYY-MM-DD`, a następnie uruchom `python web/tools/repeater_catalog.py`. Zapisz w Git katalog `web/data/repeaters.json` i wygenerowany nagłówek `apps/sq3a/repeaters/repeater_db.h` używany podczas kompilacji firmware. Publikacja Pages pobiera świeży eksport i używa go w programatorze oraz wersji aplikacji dostępnej w **Dodatkach**. Gdy źródło jest niedostępne, używa katalogu zapisanego w repozytorium. Lokalne wydanie strony odtwarza zapisany katalog lub przyjmuje nowszy plik przez opcję `--repeaters`. Nowsza data podnosi wersję aplikacji w **Dodatkach**, gdzie można osobno odświeżyć katalog. Aktualizacja systemu z tej samej strony dołącza nowszą bazę, jeśli radio ma już wersję aplikacji zainstalowaną jako dodatek.


## Przesunięcie przemiennika w pamięci kanałów

Od wersji 1.0.29 w trybie **MR** klawisz **MENU** zapisuje zmianę odstępu lub kierunku w wybranym kanale. **EXIT** anuluje bieżącą edycję. Zmiany ze zdalnych ustawień zapisują się od razu. Kanał tylko do odbioru pozostaje zablokowany dla TX.

Jeśli SR3PO ma już prawidłowe ustawienia, pozostaw je bez zmian. Jeśli wrócił błędny odstęp, popraw go raz po aktualizacji.

1. Wybierz **SR3PO** w trybie **MR** i otwórz **MENU → KANAŁY**.
2. W **ODSTĘP TX/RX** wpisz `7600` (kHz) i zatwierdź przez **MENU**.
3. W **KIERUNEK SHIFTU** wybierz **−** i zatwierdź przez **MENU**.
4. Przełącz kanał i wróć na SR3PO. Dla odbioru 439,200 MHz i przesunięcia −7,600 MHz częstotliwość nadawania wynosi 431,600 MHz.

W widoku z dużą nazwą kanału nad nazwą widać częstotliwość odbioru, również po wybraniu strefy. Gdy nadajesz na przemienniku, wiersz pokazuje **TX** i częstotliwość nadawania. Po zwolnieniu PTT wraca częstotliwość odbioru.

Nie trzeba używać **ZAPISZ KANAŁ**. Aktualizacja zachowuje dotychczasowe wpisy. Własne ustawienia VFO pozostają oddzielne.

Radio zapisuje w kanale dwie częstotliwości. Jeśli widzisz nietypowy odstęp, odczytaj kanał w programatorze i sprawdź obie wartości. Przykładowo RX 144,800 MHz i TX 431,600 MHz dają **+286,800 MHz**, a RX 439,200 MHz i TX 152,400 MHz dają **−286,800 MHz**. Jeśli RX i TX są jednakowe, kanał pracuje bez przesunięcia.

Programator zachowuje dotychczasowe przesunięcie przy edycji RX w tabeli i w pełnym edytorze. Gdy błędne jest już samo przesunięcie, ustaw obie częstotliwości lub popraw kierunek i odstęp. Sprawdź wynik przed zapisem do radia. Firmware oddziela oczekujące odstępy dla A, B i pamięci kanałów. Aktualizacja nie przelicza automatycznie zapisanych par RX i TX.

## Multiwatch VFO-B

Na ekranie głównym wybierz **MENU → SKANOWANIE → TRYB ODSŁUCHU → MULTIWATCH VFO-B**. To nowa nazwa Active Scan. Opcja jest też dostępna w Remote → Tools i w dotychczasowym skrócie WATCH MODE. A ma pierwszeństwo, a B domyślnie przegląda kanały oznaczone **SKANUJ KANAŁ** (`SCAN ADD`) w swojej strefie lub całej pamięci. Multiwatch pomija puste wpisy, częstotliwości spoza odbiornika, kanały z modulacją aplikacji i radiofoniczne FM. Squelch 0 na skanowanym kanale B staje się na czas podglądu squelchem 1.

Lupa na górnej belce oznacza zwykłe skanowanie. Niebieskie **MW** oznacza przeszukiwanie listy, zielone odbiór, czerwone nadawanie, bursztynowe oczekiwanie na wznowienie, a szare pauzę lub pustą listę.

1. Na ekranie głównym krótko naciśnij **# (F)**, poczekaj na symbol **F** i naciśnij **MENU**. Listę otworzysz też przez **MENU → SKANOWANIE → LISTA SKANU**. Listę przewijają strzałki. **MENU** uruchamia skan, **#** przełącza go, a **EXIT** wraca do ekranu głównego. W Multiwatch lista pokazuje kanały B, a w pozostałych trybach kanały wybranej strony. Gdy trwa zwykłe skanowanie, najpierw je zatrzymaj.
2. Na ekranie głównym przytrzymaj **#**, aby uruchomić lub zatrzymać zwykły skan bądź wstrzymać lub wznowić Multiwatch. W trybie pamięci domyślne **SKANOWANIE → POKAŻ KAN. SKANU** pokazuje nazwę i numer następnego kanału z listy mniej więcej co sekundę. Odbiornik skanuje wszystkie pozycje z pełną szybkością przy obu ustawieniach. Gdy skan zatrzyma się na sygnale, ekran od razu pokaże jego kanał. Skan VFO przebiega po częstotliwościach.
3. W **SYSTEM → MAPA KLAWISZY** wybierz akcję **LISTA SKANU** albo **SKANOWANIE** dla wybranego skrótu, np. podwójnego naciśnięcia **=**. Udział w zwykłym skanie ustawisz w trybie MR przez **KANAŁY → SKANUJ KANAŁ**.

Gdy wybrane jest **A**, działa Multiwatch. Lista skanu B pomija wszystkie kanały o tej samej częstotliwości odbioru co A, zarówno gdy A pracuje w trybie VFO, jak i MR. Sygnał na tej częstotliwości jest odbierany na A. Po zmianie częstotliwości A poprzednia wraca do skanu zgodnie z zapisanym składem Multiwatch.

Po przełączeniu klawiszem **A/B** na **B** znika ikona Multiwatch, panel pokazuje przypisane VFO lub kanał B, a zwykły Dual Watch sprawdza obie strony. Obowiązuje ustawione opóźnienie **POWRÓT DUAL WATCH**. **A/B** z powrotem na **A** przywraca Multiwatch. Lista skanu na B dotyczy zwykłego skanowania.

Podczas odbioru na A mały wiersz skanu na B zachowuje ostatni wyświetlony numer i nazwę kanału. Jeśli skan jeszcze nie pokazał żadnego kanału, wiersz wyświetla **SKAN CZEKA**. Po zwolnieniu odbiornika wiersz znów pokazuje kolejne pozycje. Duży napis nadal wskazuje kanał wybrany jako cel odpowiedzi na B.

Na ekranie głównym **EXIT** wstrzymuje Multiwatch na A. U dołu pojawia się czerwony napis **MW WSTRZYMANE**, a po prawej klawisz wznowienia **EXIT**. Ręczna pauza pozostaje po przejściu na B i z powrotem oraz po zapisie kanałów przez programator. W **MENU → MULTIWATCH → AUTO POWRÓT** można ustawić wznowienie po 1–120 sekundach. Czas biegnie od naciśnięcia pauzy. Radio wznawia skan, gdy może wrócić do pracy na ekranie głównym. Domyślne **WYŁ.** zostawia wznowienie pod klawiszem **EXIT**. Po zapisie skan korzysta z nowej listy kanałów i stref. **# (F) → EXIT** przełącza na **POJEDYNCZY ODSŁUCH** z widocznymi A i B oraz aktywnym A. **# (F) → 8** w trybie Multiwatch przełącza bezpośrednio na **JEDNO VFO** z aktywnym A. Dalsze użycie skrótu **F → 8** przechodzi przez kolejne tryby odsłuchu.

**MULTIWATCH → CEL POWROTU MW** ustala, co panel B pokaże po przejściu z B na A, ręcznym wznowieniu skanu lub ponownym włączeniu trybu. **OSTATNI ODBIÓR** (domyślnie) zachowuje ostatni odebrany kanał, jeśli nadal jest na liście Multiwatch. **DOMYŚLNE VFO-B** przywraca kanał ustawiony na B. Radio wybiera go też przy braku ostatniego odbioru, m.in. po włączeniu radia. Jeśli docelowy kanał należy do listy, zostaje sprawdzony jako pierwszy. Po wykryciu kolejnej rozmowy panel B pokazuje nowy odbiór.

### Własna lista stref i kanałów

1. W trybie **MULTIWATCH VFO-B** otwórz **LISTĘ SKANU** przez **# (F) → MENU**. Krótko naciśnij **\***, aby otworzyć **SKŁAD MW**. Najpierw są strefy z oznaczeniem **Z**, potem kanały z numerami.
2. Za pomocą strzałek wybieraj pozycje i naciskaj **MENU**, aby je zaznaczyć lub odznaczyć. Możesz wybrać kilka stref oraz pojedyncze kanały spoza nich. Znak **+** oznacza pozycję zaznaczoną bezpośrednio. Kanał należący do kilku wybranych stref lub dodany również osobno zajmuje jedno miejsce na liście skanu.
3. Naciśnij **#**, aby zapisać skład i wrócić do listy, a potem **MENU**, aby wznowić Multiwatch. **EXIT** w edytorze anuluje zmiany. **0 → #** przywraca automatyczny dobór według strefy wybranej na VFO-B. Automatyczny dobór obowiązuje do czasu zapisania własnego składu.

**Kanał tylko w Multiwatch.** Wyłącz **KANAŁY → SKANUJ KANAŁ**. W **SKŁAD MW** znajdź numer kanału pod strefami, ustaw **+** przez **MENU** i zapisz przez **#**. Jeśli przechodzisz z automatycznego wyboru na własną listę i chcesz nadal słuchać całej dotychczasowej strefy B, zaznacz również jej nazwę. Sam wybór strefy nie włącza wykluczonych kanałów. Aby usunąć taki kanał, zmień **+** na **−** i zapisz.

Radio zachowuje własną listę po restarcie. Ręczne zaznaczenie kanału w Multiwatch nie zmienia jego ustawień w zwykłym skanie. Gdy w strefie nie ma żadnego kanału do zwykłego skanowania, radio wyświetla **BRAK KANAŁÓW**. Tymczasowe pominięcia w obu trybach są niezależne.

- **PRIORYTET A** w menu **SKANOWANIE** określa, ile kanałów B odbiornik sprawdza między wizytami na A. Zakres to 1–5, a domyślna wartość 1 zachowuje dotychczasową kolejność. Przy 3 kolejność to **A → B1 → B2 → B3 → A** i następna trójka.
- Od **1.0.33** po otwarciu bramki szumów na B radio pozostaje na tym kanale przez całą transmisję. W przerwie trwającej co najmniej sekundę A może przejąć odbiór podczas oczekiwania na wznowienie skanu. Przy krótszym czasie **POWRÓT MW** kontrola A przypada na wznowienie skanu.
- **INTELIGENTNY MW** przeplata normalny obieg dodatkowymi odsłuchami do ośmiu kanałów, na których w ciągu ostatnich dwóch minut wykryto nośną. Dodatkowy odsłuch zajmuje miejsce w tej samej grupie B. Kanały bez ostatniej aktywności nadal przechodzą przez normalny obieg.
- **SZYBKIE MW** po przestrojeniu kanału B odczekuje 10 ms i mierzy poziom sygnału. Jeśli bramka jest zamknięta, a poziom jest ponad 4 dB poniżej progu, radio może przejść do następnego kanału w kolejnym obiegu pętli. Kanały z możliwym sygnałem i niepewnym pomiarem zachowują zwykłe okna 200 ms lub do 400 ms przy oczekiwaniu na ton. Priorytet A działa według ustawionej liczby kanałów. Opcja jest domyślnie wyłączona.
- Gdy B zatrzyma się na sygnale, **GÓRA** pomija częstotliwość na 3 minuty, a **DÓŁ** pomija ją do restartu radia. **SKANOWANIE → CZAS POMINIĘCIA MW** pozwala zmienić czas GÓRA od 1 do 30 minut. Pominięcie obejmuje wszystkie wpisy o tej samej częstotliwości i usuwa je jako cel odpowiedzi PTT‑B, jeżeli sygnał był oznaczony jako **OST. RX**. Wspólna lista ma 192 miejsca, a pominięcie czasowe zajmuje dwa miejsca.

| Tryb | Widok i odbiór |
| --- | --- |
| SINGLE VFO / JEDNO VFO | Widać wybraną stronę A lub B i tylko ona jest odbierana. |
| SINGLE WATCH / POJEDYNCZY ODSŁUCH | Widać obie strony. Odbierana jest wyłącznie strona wybrana przyciskiem A/B. |
| DUAL WATCH / PODWÓJNY ODSŁUCH | Widać obie strony. Odbiornik sprawdza je na przemian. |
| MULTIWATCH VFO-B | A ma pierwszeństwo w skanie. Gdy bramka szumów na B jest otwarta, radio kontynuuje odbiór tego kanału i zapamiętuje go jako ostatni odebrany. |

### Pauza po ręcznym A/B

W **SKANOWANIE → POWRÓT DUAL WATCH** (`DW RESUME`) ustaw od 1 do 15 sekund i zatwierdź przez **MENU**. Domyślne ustawienie to 5 sekund. **WYŁ.** przywraca zwykłe czasy Dual Watch. Po ręcznej zmianie strony w trybie **PODWÓJNY ODSŁUCH** radio zostaje na wybranej stronie do upływu tego czasu. Naciśnięcie klawisza, nadawanie i sygnał na wybranej stronie zaczynają odliczanie od nowa. Po upływie ciszy radio sprawdza drugą stronę i odtwarza trwającą tam rozmowę. Na przykład po przejściu z A na B nadal wybrana będzie strona B, także wtedy, gdy odbierasz rozmowę na A podczas podwójnego nasłuchu. Ustawienie dotyczy `DUAL WATCH`.

Jeśli w trakcie tej pauzy nadasz przyciskiem PTT drugiej strony, radio będzie na niej nasłuchiwało odpowiedzi. Po zakończeniu rozmowy lub krótkim oczekiwaniu bez sygnału wróci na wybraną stronę i rozpocznie odliczanie od nowa. Gdy naciśnięcia PTT A i B nakładają się, przed kolejnym nadaniem puść oba przyciski.

Pozostałe sekundy widać w górnym pasku. Po wznowieniu nasłuchu ten sam obszar ponownie pokazuje oznaczenie **DW**.

### Odbiór i bramka szumów

W **MENU → ODBIÓR** są poziom bramki wybranego kanału lub VFO, ton RX, głośność, **Wyrównanie RX** oraz **AM FIX**. Profil **Standard** stosuje dotychczasowe czasy firmware. Zmiana progu lub czasu przełącza na profil **Własny**. Profil i jego progi dotyczą całego radia, również Dual Watch i Multiwatch. Po powrocie do Standardu radio pamięta wartości Własnego. W **ZAAWANSOWANE RX** można też przywrócić domyślne wartości.

| Ustawienie | Zakres | Standard |
| --- | --- | --- |
| Zanik CTCSS | 10–150 ms | 50 ms |
| Wyciszanie szumu FM | 10–150 ms | 30 ms |
| Wyciszanie po spadku RSSI | 10–250 ms | 100 ms |
| Spadek RSSI | 2–16 dB | 8 dB |
| Korekta progu szumu | −8 do +8 kroków wskaźnika układu | 0 |
| Otwarcie bramki | 10–250 ms | 30 ms |
| Zamknięcie bramki | 10–500 ms | 150 ms |
| Zamknięcie po zaniku tonu RX | 10–500 ms | 200 ms |
| Powrót dźwięku po wyciszeniu | 0–200 ms | 0 ms |

Wyciszenie dźwięku i zakończenie odbioru mają osobne czasy. Szybkie wyciszenie po tonie wymaga CTCSS ustawionego także po stronie RX. Przy SQL 0 i w trybie Monitor radio prowadzi otwarty odsłuch, więc omija wyciszanie końca odbioru.

W programatorze otwórz **Diagnostyka → Diagnostyka RX → Rozpocznij**. Panel **Zdarzenia RX** pojawia się po pierwszym odczycie. Oś czasu używa znaczników z radia i pokazuje zmiany bramki, tonu, szumu, sygnału i dźwięku. Do porównania na przemienniku zarejestruj kilka zakończeń nadawania na profilu Standard, potem zmień jeden parametr i powtórz próbę.

### Dekoder DTMF

W **SYSTEM → CZAS DTMF** ustaw, jak długo odebrane cyfry mają pozostać na ekranie.

Po pierwszej instalacji dekodowanie DTMF jest wyłączone. Aktualizacja zachowuje zapisaną wartość. W **SYSTEM → DEKODOWANIE DTMF** (`DTMF RX`) wybierz **WYŁ.**, aby zatrzymać dekodowanie, wyczyścić odebrane cyfry z ekranu i wyłączyć wywołania aplikacji przez odebrane kody DTMF. Ustawienie dotyczy odbioru. Tony przesłane w rozmowie mogą nadal być słyszalne, a klawisze DTMF i identyfikacja PTT podczas własnego nadawania zachowują dotychczasowe działanie. Oba ustawienia są dostępne też w **Remote → Tools** i są zapamiętywane w kompilacjach z zapisem ustawień.

### Kanał na VFO-B i nadawanie

Ikona obok strony B oznacza Multiwatch podczas pracy na A. W klasycznym układzie mała linia pokazuje kolejne pozycje z listy skanowania w porządku rosnących numerów pamięci i odświeża się mniej więcej co sekundę. W układzie **Duże nazwy** panel B pozostaje nieruchomy podczas przeszukiwania listy. Gdy radio odbierze sygnał na B, oba układy od razu pokazują odebrany kanał. Skanowanie inteligentne może sprawdzać ostatnio słyszane kanały częściej. Duża nazwa B i ikony pod nią wskazują kanał używany przez **PTT-B**. Pusta lista zostawia odbiornik na A. Gdy radio jest aktywne, oszczędzanie baterii ustępuje ciągłemu skanowaniu. Uśpienie wstrzymuje przeszukiwanie listy B.

PTT-A przerywa skan B i korzysta z konfiguracji A, łącznie z przesunięciem przemiennika. Przy wybranym B w zwykłym Dual Watch PTT-A również nadaje na A, a po zwolnieniu przycisku wybór B pozostaje. W pracy Multiwatch odliczanie do wznowienia skanu zaczyna się po ustaniu nośnej na A. Jeśli nośna powróci, odliczanie zaczyna się od nowa po jej zaniku.

### Powrót Multiwatch i wybór kanału

Jeśli słuchasz stacji znalezionej przez Multiwatch na B, naciśnij **A/B**, aby od razu wrócić do nasłuchu A. Radio zacznie ponownie skanować listę B po czasie ustawionym w **MULTIWATCH → POWRÓT MW**. Gdy w tym czasie pojawi się sygnał na A, radio poczeka do jego zakończenia i odliczy tę samą przerwę ponownie.

Gdy Multiwatch zatrzyma się na sygnale B, radio pokazuje ten kanał z oznaczeniem **OST. RX**. Podczas odbioru i odliczania do wznowienia skanu **PTT-B** korzysta z jego ustawień, w tym z częstotliwości wejściowej przemiennika.

Po wznowieniu skanu **MULTIWATCH → CEL POWROTU MW** ustala kanał B widoczny na ekranie i używany przez PTT-B.

- **OSTATNI ODBIÓR** zachowuje ostatni odebrany kanał, dopóki kwalifikuje się do listy. Jeśli jeszcze nic nie odebrano albo kanał został wykluczony, radio pokazuje kanał przypisany do B.
- **DOMYŚLNE VFO-B** przywraca kanał pamięci przypisany do B. Kanał spoza listy nadal może być używany przez PTT-B, jeśli pozwalają na to ustawienia TX.

Cel powrotu działa również po przejściu z B na A i po ręcznym wznowieniu przez **EXIT**. W trakcie ręcznej pauzy PTT-B używa kanału nadal pokazanego na B. Jeśli B jest ustawione na częstotliwość VFO, klawiszem **A/B** wybierz B, aby z niej nadawać. Kanał tylko do odbioru ma przekreślone TX. Po naciśnięciu PTT-B radio blokuje nadawanie i pokazuje **B: TYLKO ODBIÓR**. Inne blokady nadawania radia obowiązują również w Multiwatch.

Po zwolnieniu **PTT-B** radio od razu nasłuchuje na częstotliwości odbioru kanału, na którym nadawałeś. Przy przemienniku oznacza to jego wyjście. Wybór VFO pozostaje na A. Odpowiedź na B wstrzymuje odliczanie, które zaczyna się od nowa po zaniku nośnej. **PTT-A** pozwala od razu nadać na A.

Po włączeniu Multiwatch lub zakończeniu ręcznej pauzy dolna belka pokazuje **MULTIWATCH AKTYWNE** przez około dwie sekundy. Dalszy stan skanowania wskazuje symbol **MW** na górnej belce. Na dole nadal mogą się pojawić **MW WSTRZYMANE**, **MW: ODBIÓR NA VFO-A**, **MW: ODBIÓR NA VFO-B** i **MW: POWRÓT ZA 5S**. **MULTIWATCH → POWRÓT MW** ustala pauzę po odbiorze na B i po nadawaniu. Domyślnie trwa 5 sekund. Dostępny zakres to 1–30 sekund i **WYŁ.** Przy **WYŁ.** po nadawaniu pozostaje okno 300 ms ciszy na stronie użytej do nadawania. Po ręcznym wstrzymaniu Multiwatch radio nadal nasłuchuje odpowiedzi na B po PTT-B, a potem wraca na A. Jeśli ustawiono automatyczny powrót, skan może wznowić się po tym nasłuchu. VOX jest wstrzymany na ekranie głównym podczas Multiwatch.

Jeden BK4819 przełącza się między oknami odbioru. Przy braku sygnału okno A trwa 300 ms, a każde B 200 ms. B z nośną i oczekiwanym tonem może dostać do 400 ms na otwarcie. Grupa B bez potwierdzonego odbioru trwa najwyżej sekundę, także gdy radio kolejno czeka na kilka tonów. Po zamknięciu dźwięku B odbiornik może w trakcie odliczania na krótko sprawdzić A. Przy ciszy na A wraca do B po 160 ms plus czas ponownego strojenia i otwarcia blokady szumów. Wykryta nośna zatrzymuje odbiornik na A również podczas oczekiwania na zgodny ton. Po jej zaniku skan czeka około 2 sekund. Krótki sygnał w całości między odsłuchami A może zostać przeoczony.

Jeśli naciśniesz **PTT-A** już po zwolnieniu **PTT-B**, radio może zakończyć jeszcze trwającą końcówkę nadawania B i przygotować nadawanie na A. Gdy oba klawisze nachodzą na siebie, zwolnij oba przed kolejną próbą nadawania.

## Dźwięk mowy FM

**MENU → NADAWANIE → KOMPRESOR MIKR.** wyrównuje poziom mowy z mikrofonu przy PTT i VOX. **MENU → SYSTEM → WYRÓWNANIE RX** ścisza mocniejsze fragmenty odbieranej mowy FM maksymalnie o 4 kroki względem głośności ogólnej i korekty kanału. Po ściszeniu głośność wraca stopniowo do ustawionej wartości. Obie opcje są domyślnie wyłączone.

## Dźwięk klawiszy

Przy włączonym **SYSTEM → DŹWIĘK KLAWISZY** opcja **TYP DŹWIĘKU KLAW.** pozwala wybrać domyślny **KLIK** albo dotychczasowy **TON**. Klik to krótki impuls z lokalnego przetwornika audio. Głośność na fizycznym radiu pozostaje do sprawdzenia.

## APRS dla Polski

APRS SQ3A 1.7 to osobny moduł. Źródła, manifest i licencja są w [apps/sq3a/aprs](../apps/sq3a/aprs/). W przeglądarce otwórz **Dodatki**, wyszukaj **APRS SQ3A**, połącz radio i wybierz **Zainstaluj → Wyślij zmiany do radia**. Po instalacji otwórz na radiu **MENU → APLIKACJE → APRS**. Modulacja **APRS** pojawia się po zainstalowaniu modułu.

- W samodzielnej aplikacji **APRS → `*` → FREQ → MENU** wybierz **PL/EU 144.800** albo **AUTO REGION** klawiszami góra/dół, lub wpisz częstotliwość w MHz. Zatwierdź przez MENU, a następnie wyjdź z ustawień, aby przestroić odbiornik.
- W **Remote → Tools → APRS FREQUENCY** przy zamkniętej aplikacji wpisz `PL/EU`, `AUTO` lub częstotliwość od 130 do 520 MHz. Ustawienie jest wspólne z aplikacją APRS 1.6. Pola regionu i blokady nadawania zachowują własne znaczenie.
- Przy pustym ustawieniu SQ3A używa 144,800 MHz. W AUTO z regionem US używa 144,390 MHz. Aktualizacja starszej aplikacji APRS zachowuje jej prywatny rekord, a przy pierwszym otwarciu APRS SQ3A importuje zapisaną częstotliwość ręczną, jeśli nie ustawiono już profilu SQ3A.
- Aby dekodować z głównego ekranu, przejdź do **VFO** przez V/M, ustaw `144.800` i wybierz **MODULATION → APRS**. Dekoder pracuje na częstotliwości wybranej strony albo kanału. Zaplanowane beacony działają w samodzielnej aplikacji zgodnie z jej konfiguracją. Wyjście z samodzielnej aplikacji przywraca odbiór VFO.

Jeśli pakiety słychać, a lista stacji jest pusta, najpierw sprawdź samodzielną aplikację APRS. Ustaw **PL/EU 144,800 MHz**, użyj **M1** i zatrzymaj skanowanie. Klawisz `0` zmienia tryb odbioru. M1 wykorzystuje ustawienia Bell 202, a M2 jest trybem eksperymentalnym. W trybie VFO trzeba osobno sprawdzić częstotliwość i modulację APRS.

Połącz radio przez przewód K1 lub Bluetooth i wybierz **Diagnostyka** w bocznym menu programatora. Otwórz APRS na radiu. Panel **Odczyty APRS** pokazuje licznik i informacje o modemie po otrzymaniu próbki. Odczyty wykonywane mniej więcej raz na sekundę `!fsk` i `!state` pojawiają się w kolejności w **Przebiegu odbioru**, wraz z częstotliwością, nośną, siłą sygnału oraz licznikami modemu i dekodera. Przy słyszalnej transmisji możesz kliknąć **Słyszę pakiet**. Próbkowanie może przegapić krótką nośną. Pomiar rusza automatycznie po połączeniu i zatrzymuje się po zamknięciu widoku lub naciśnięciu **Zatrzymaj**.

**Komunikacja z radiem** pokazuje polecenia i ich wyniki, czasy udanych odpowiedzi, błędy oraz liczbę bajtów podczas programowania. Dziennik działa także w czasie przełączania widoków i przechowuje ostatnich 300 zdarzeń w pamięci karty. Parametry poleceń, ustawienia kanałów i treści ramek APRS pozostają poza dziennikiem. Przycisk **Zapisz raport** pobiera ostatnich 300 wpisów pomiaru APRS w formacie JSON. W natywnej aplikacji pojedynczy odczyt wykonuje też przycisk **Diagnostyka odbioru APRS**. Surowe liczniki polecenia `!fsk` są kumulacyjne od uruchomienia radia.

| Wynik | Co sprawdzić dalej |
| --- | --- |
| `active=0` | Czy uruchomiono samodzielną aplikację lub aktywną modulację APRS. |
| `active=1`, a `syncs` nie rośnie | Częstotliwość, M1, poziom i jakość sygnału oraz wersję układu RF w polu `chip`. Tor modemowy nie zgłosił synchronizacji. |
| Rosną `syncs` i `words`, ale `frames` stoi | Modem odebrał dane. Sprawdź, czy rośnie `bad`. Potrzebne jest porównanie z dobrze odebraną ramką z tej samej transmisji. |
| Rośnie `frames`, a lista pozostaje pusta | Ramki przechodzą kontrolę AX.25. Sprawdź typ pakietu i to, czy aplikacja wyświetla ten rodzaj danych. |

Dekoder firmware obsługuje ramkę rozpoczynającą się bezpośrednio po flagach zużytych przez synchronizację modemu. Test `tests/aprs_host.py` sprawdza to dla obu polaryzacji NRZI i osobno sprawdza programowy dekoder audio Bell 202 na komputerze. Emulator sprawdza odbiór od FIFO do ekranu radia i interfejsu TNC. Odbiór w eterze wykorzystuje modem układu RF i wymaga sprawdzenia na urządzeniu. Identyfikator układu `0x4819` lub `0x4829` odczytuje się z radia. Szczegóły są w [notatkach o układach RF](RE-NOTES.md#the-two-versions-of-the-rf-chip-reg_00--0x4819-or-0x4829).

### Pozycja z telefonu

Na zgodnym systemie SQ3A Android zapisuje oba wymiary w jednej operacji ustawienia **APRS POSITION**. Zamknij aplikację APRS w radiu przed zapisem i otwórz ją ponownie po potwierdzeniu. Wymagany jest ustawiony znak wywoławczy. Sam zapis lokalizacji nie wywołuje transmisji i nie zmienia harmonogramu beaconów. Zapis ma dotychczasową dokładność rekordu APRS radia, 0,1 minuty kątowej. Instrukcja i stan aplikacji są w [projekcie Android](../android/README.md).

Przydział 144,800 MHz. [Bandplan I Regionu IARU opublikowany przez PZK](https://pzk.org.pl/download/public/IARU/Bandplan_144_MHz_Cavtat.pdf).

## Prototyp odbioru YSF

`python tools/ysf_rx.py odbior.wav` odczytuje zdemodulowany sygnał dyskryminatora zapisany jako WAV PCM 16-bit mono 24 kHz. Wypisuje prawidłowe ramki, typ ramki, tryb danych i polaryzację. `python tests/ysf_host.py` weryfikuje synchronizację, obie polaryzacje, korekcję i CRC na referencyjnych nagłówkach i syntetycznych próbkach. Odrzuca syntetyczny szum, celowo błędne CRC oraz próbki z synchronizacją DMR i P25.

Tor WIRE opisany w [RX-WIRE.md](RX-WIRE.md) nominalnie daje 5 próbek na symbol. Sygnał na wyjściu audio BK4819 zależy od toru filtracji, a przerwy ADC są wypełniane ostatnią próbką. Prototyp używa dopasowania amplitudy i przesunięcia na słowie synchronizacji oraz twardych decyzji przy dekodowaniu FICH. Komputerowa tablica Golaya i ścieżki Viterbiego wymagają osobnej implementacji z mniejszym zużyciem RAM przed uruchomieniem w radiu. Przykładowa reprezentacja tablicy 4096 słów po 32 bity zajmuje 16 KiB, więcej niż współdzielone RAM aplikacji. Pomiar CPU, weryfikacja wpływu filtracji i potrzeb korekcji zegara wymagają próbek z danego toru albo stanowiska. Obecny prototyp działa na komputerze.

Format FICH i warstwa C4FM. [Yaesu Amateur Radio Digital Standards 1.02, sekcje 3.2, 4.2 i 4.5](https://www.yaesu.com/Files/DFDF4D53-1B78-7375-E6C7A6E4B192BE13/Yaesu_Amateur%20Radio%20Digital%20Specs_1V02_EN-GB.pdf?ts=7%2F15%2F2025+10%3A23%3A44+AM#page=29). Referencyjne bajty FICH pochodzą z enkodera MMDVMHost. [Wektory udokumentowane przez GopherTrunk](https://github.com/MattCheramie/GopherTrunk/blob/0c6f9b1ee74abad8db04c1865c0639164774b639/internal/radio/ysf/airframe_test.go).

## Kompilacja i odbiór etapu

Kompilacja według [BUILDING.md](BUILDING.md) i `.github/workflows/build.yml`. Linuxowy pi32v2-llvm `23.1.6-2` ma sumę SHA-256 `b9aa6878a3e9863d54f7dea96ec5dd2e4f438b02a1503f7b042fa601bb5e4c22`. Biblioteki JieLi pochodzą z commitu `fdc018de81629e21e594d677cf05f87d288be0f0`. Zestaw testowy wymaga `pi32v2-isa` obok repozytorium i `build/site` według `.github/workflows/pages.yml`.

Do sprawdzenia na stanowisku pozostają czasy z rzeczywistego BK4819, krótkie sygnały, CTCSS/DCS w torze RF oraz stan urządzenia NRFB. Wariant fabryczny V0.04 lub V0.05 wymaga potwierdzenia w oryginalnym zapisie radia. Lista prób odbiorowych jest w [testing.md](../testing.md#sq3a-edition).

Projekt [TNC KISS i APRS-IS](KISS-APRS-SQ3A.md) obejmuje odbiór binarny, transport do aplikacji APRS oraz zasady półdupleksowej pracy iGate. Plan kolejnych wersji obejmuje też ciągłą aktualizację GPS, APRS Radar i SmartBeaconing.
