# TNC KISS i APRS w SQ3A Edition

## Zakres

| Połączenie | Działa w tej wersji | Przewidziana rozbudowa |
| --- | --- | --- |
| Radiotelefon → Android | Odczyt ostatniej poprawnej ramki AX.25 przez BLE lub USB. Android wyświetla zawartość APRS. | Kolejka z licznikiem utraconych ramek, pomiary na fizycznym radiu. |
| Android ↔ klient pakietowy KISS | Kodowanie i dekodowanie KISS w obu kierunkach oraz budowanie i dekodowanie AX.25 UI w testach. | Osobny tryb lub gniazdo dla aplikacji APRS korzystającej ze standardowego KISS. |
| Android → radiotelefon → RF | Test generuje ramkę AX.25 bez sumy FCS i przesyła ją przez KISS do symulowanego TNC. | Przekazanie do modemu w aktywnej sesji TNC z blokadami radia i pomiary RF. |
| APRS-IS ↔ Android | Testy reguł przekazywania i formatu danych w obu kierunkach, bez połączenia sieciowego. | Klient sieciowy, historia stacji i osobno włączany iGate. |

## Format ramek i odbiór

Radio pracuje w Bell 202, 1200 bit/s. `FSKRX_Poll()` udostępnia ramkę po pozytywnej kontroli FCS. `!tnc rx` zwraca jej bajty bez FCS przez istniejący monitor. Android zachowuje oryginalną zawartość, także bajty spoza ASCII. Wyświetlany podgląd tekstowy służy wyłącznie do odczytu. [Specyfikacja KISS](https://www.ka9q.net/papers/kiss.html)

- `!tnc caps` zwraca `@tnc caps 1 rx max=254`. Aktualna obsługa radia obejmuje odbiór.
- `!tnc rx 0000` zwraca `@tnc none` albo `@tnc rx SSSS LL`. `SSSS` oznacza sekwencję, `LL` długość, obie wartości są szesnastkowe. Wiersze `@d OO HEX` zawierają przesunięcie i kolejne bajty danych, maksymalnie 48 bajtów na wiersz. Odpowiedź zamyka `@ok`.
- Kolejny odczyt podaje ostatnią sekwencję zamiast `0000`. Jeśli jest nadal aktualna, radio odsyła `@tnc none`. Android sprawdza długość i kolejność fragmentów. Po wyjściu z odbioru APRS migawka w radiu jest czyszczona.
- Obecna wersja przechowuje jedną ramkę w istniejącym buforze dekodera. Kilka szybkich pakietów przed odczytem może nadpisać starsze ramki. Migawka sprawdza transmisję bajtów bez rezerwowania w firmware miejsca na kolejkę.

Surowe ramki KISS używają `FEND` i `FESC`; bajt typu niesie numer portu oraz polecenie. Dane domyślnie przechodzą przez port 0. `!tnc` to obudowa monitorowa dla BLE i przewodu K1. Klient zewnętrzny ma dostawać osobne połączenie z surowym KISS. Wysyłanie bajtów KISS do normalnego monitora mogłoby mieszać dane z poleceniami tekstowymi lub programowaniem CPS. [Specyfikacja KISS](https://www.ka9q.net/papers/kiss.html)

## Nasłuch APRS w tle i wiadomości

Obecna modulacja APRS na ekranie głównym używa częstotliwości wybranej strony. Osobny nasłuch APRS w tle miałby własną częstotliwość z profilu APRS i krótkie okna w czasie bezczynności. Ponieważ oba VFO i Multiwatch współdzielą jeden układ RF, pakiet zaczynający się podczas rozmowy, nadawania albo pobytu na innym kanale może zostać pominięty. Szansę odbioru od początku zwiększa ciągły nasłuch APRS na jednej częstotliwości. Równoległy odbiór rozmów i APRS wymaga drugiego odbiornika.

1. Najpierw mierzymy odbiór na stałej częstotliwości w M1 dla obu spotykanych identyfikatorów układu RF. Używamy tej samej transmisji dla radia i odbiornika odniesienia. Zapisujemy liczbę pakietów odniesienia oraz przyrost `syncs`, `words`, `frames` i `bad`.
2. Niewidoczny VFO sprawdzamy tylko przy wolnym odbiorniku, po uwzględnieniu PTT i aktywności A/B. Okno musi mieć czas na przestrojenie i synchronizację przed odczytem. Po zgłoszeniu synchronizacji pozostajemy na APRS do końca ramki lub do limitu czasu, z możliwością przerwania przez PTT. Czasy dobieramy po pomiarach strat w APRS i przerw odsłuchu rozmów, również przy włączonym Multiwatch. Nadawanie automatyczne pozostaje osobną opcją.
3. Przenosimy odbiór wiadomości do wspólnej usługi dostępnej dla ekranu radia i telefonu. Odbiór obejmuje dopasowanie znaku i SSID, identyfikator wiadomości oraz odrzucanie duplikatów. Wysyłka rozróżnia przyjęcie do kolejki, faktyczną próbę nadania i potwierdzenie `ack` od adresata. Wiadomości z identyfikatorem i automatyczne odpowiedzi wymagają sprawdzenia z drugim niezależnym klientem. [Specyfikacja APRS, rozdział 14](https://files.tapr.org/software_library/aprs/aprsspec/spec/aprs101/APRS101.pdf#page=82)

## Nadawanie i współdzielenie radia

1. Najpierw osobna sesja TNC na jednej częstotliwości VFO i jedna właścicielska aplikacja. Wyjście z sesji, utrata łącza, rozpoczęcie programowania lub aktualizacji kończą sesję i kasują oczekujące pakiety. Skanowanie, zwykła rozmowa i TNC korzystają ze wspólnego układu RF.
2. Dla pierwszego uruchomienia nadawanie w TNC wymaga jawnego włączenia. Firmware sprawdza dopuszczalny kanał, istniejące blokady TX, zajętość częstotliwości i rozmiar ramki. KISS niesie dane bez FCS; firmware oblicza ją bezpośrednio przed nadaniem i dołącza preambułę i flagi. Dla APRS firmware akceptuje ramki UI z PID `F0`. Potwierdzenie transportu lokalnego oznacza przyjęcie do kolejki. KISS nie definiuje potwierdzenia nadania ani odebrania w eterze. [Specyfikacja KISS](https://www.ka9q.net/papers/kiss.html)
3. Limit pamięci określa liczbę pakietów i czas ich przechowywania. Kolejka ma odrzucać nowe pakiety po zapełnieniu, a po rozłączeniu radio nie powtarza wcześniej przyjętych ramek. Nieudana próba oceny wolnego kanału nie może spowodować awaryjnego nadania. Czas preambuły, opóźnienie i obsługa `TXDELAY`, `P`, `SlotTime` i `FullDuplex` wymagają pomiaru na sprzęcie. Praca przez jeden układ RF pozostaje półdupleksowa.
4. Zewnętrzna aplikacja APRS może docelowo używać gniazda KISS na `127.0.0.1` albo dedykowanej usługi BLE, zależnie od obsługiwanych transportów wybranego klienta. Tryb lokalny wymaga ręcznego uruchomienia, jednego połączenia i wygaśnięcia po zakończeniu sesji. Aktualnie aplikacja nie uruchamia serwera TCP.

## APRS-IS i iGate

Android może docelowo pracować jako klient APRS-IS na osobnym połączeniu. Typowy punkt wejścia to filtrowany port TCP `14580`; dostęp zależy od wybranego serwera. Wysyłanie wymaga skonfigurowanego znaku z SSID i zweryfikowanego logowania. Pełny strumień, automatyczny iGate i zapisywanie pozycji pozostają wyłączone w ustawieniach początkowych. [Łączenie z APRS-IS](https://www.aprs-is.net/Connecting.aspx)

- **RF → APRS-IS.** Przekazujemy tylko poprawne ramki APRS UI. Filtrowanie ma obsłużyć zapytania ogólne, znaczniki `NOGATE`, `RFONLY`, `TCPIP` i `TCPXX` oraz pakiety stron trzecich. Dozwolone pakiety otrzymują właściwy wpis `qAR` lub `qAO`, zgodnie z rolą iGate. [Reguły iGate](https://www.aprs-is.net/IGateDetails.aspx)
- **APRS-IS → RF.** Bramkowanie dotyczy przede wszystkim wiadomości do stacji słyszanych lokalnie i związanych z nimi pozycji po weryfikacji warunków zasięgu, pochodzenia i historii. Pakiet używa formatu strony trzeciej wymaganego przez APRS-IS. Lista stacji RF i deduplikacja są ograniczone czasowo; filtr sieciowy nie decyduje o nadawaniu. [Reguły iGate](https://www.aprs-is.net/IGateDetails.aspx)
- `AprsIgatePolicy` w testach formatuje poprawny ruch RF z `qAR` lub `qAO` i przygotowuje wiadomość APRS-IS w formacie strony trzeciej, gdy dostanie potwierdzenie lokalnego odbiorcy. Prototyp odrzuca zagnieżdżone pakiety i przekazuje w kierunku RF wyłącznie wiadomości. Historia stacji, deduplikacja oraz połączenie z APRS-IS pozostają do integracji. Odebrane pakiety są wyświetlane lokalnie i usuwane po zamknięciu monitora. Ustawienie GPS działa osobno.

## Sprawdzenie

- `python tests/aprs_host.py` testuje ramki Bell 202 na komputerze oraz kontrolę FCS i migawkę po zasymulowaniu słów FIFO modemu.
- `node tests/aprs_freq_emu.mjs` podaje do emulowanego FIFO dane po synchronizacji, sprawdza odrzucenie błędnego FCS, stację i wiadomość na ekranie oraz binarny odbiór i kursor `!tnc rx` w aplikacji i w trybie VFO. Sprawdza też odmowę polecenia nadawania.
- `gradlew :app:testDebugUnitTest` sprawdza obie strony transportu KISS, podział ramek na fragmenty, odzyskanie po błędnych i zbyt dużych ramkach oraz kompletność odpowiedzi radia.
- Odbiór i ewentualne nadawanie trzeba odebrać osobno na fizycznym radiu. W szczególności sprawdzamy rzeczywiste wykrycie pakietu Bell 202, liczbę utraconych ramek, wyjście z sesji i zgodność z wybranym klientem APRS.
