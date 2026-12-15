# Ekran główny

Ekran pokazuje stronę A, stronę B lub obie, zależnie od trybu odsłuchu. Każda strona ma własne VFO albo zapisany kanał. W Multiwatch strona A ma priorytet, a B przegląda wybrane kanały i pamięta ostatni odbiór.

![Ekran VFO z częstotliwością 145,500 MHz na stronie A](img/pl/main-vfo.png)

Górna belka pokazuje **MW** na VFO-A i przygasza oznaczenie po ręcznym wstrzymaniu Multiwatch. Obok **MW** pojawia się czas trwającego odbioru na A lub B w formacie **MM:SS**. Dolny wiersz wskazuje stronę odbioru lub odlicza powrót do skanowania. Po wybraniu VFO-B aktywny podwójny odsłuch oznacza **DW**.

## Blok strony A lub B {#one-side}

| Element | Znaczenie |
| --- | --- |
| `A` lub `B` | Strona i oznaczenie bieżącego wyboru. |
| Główny wiersz | Nazwa, częstotliwość lub numer kanału zgodnie z ustawieniem widoku. Dłuższa nazwa może zająć dwa wiersze. |
| Mały wiersz | Częstotliwość odbioru albo aktualnie sprawdzany wpis skanu. |
| Antena | Zielona antena w kształcie Y sygnalizuje odbiór. Czerwona antena z falami oznacza nadawanie. Przekreślone `TX` po prawej od nazwy oznacza blokadę nadawania. |
| Skala sygnału | **SYSTEM → S-METR** pozwala pokazać wartość S i poziom w dBm po prawej. Przy włączonym dBm skala zwęża się, aby zrobić miejsce pod wartością S. **ODŚWIEŻANIE S-METRU** ustala wspólny przedział uśredniania cyfr i skali. |
| Znaczniki | Modulacja, szerokość (`W`, `N`, `WFM`), moc, przesunięcie przemiennikowe i ton `CTC` lub `DCS`. |
| Znacznik Multiwatch | Tryb B i **OST. RX** dla ostatniego odebranego kanału. |

Podczas nadawania przez przemiennik strona nadająca pokazuje częstotliwość jego wejścia. W widoku nazwy lub numeru kanału częstotliwość pojawia się w małym wierszu z oznaczeniem `TX`. Po zakończeniu nadawania wraca wskazanie częstotliwości odbioru.

Od wersji **1.0.26** zmieniają się tylko te cyfry i słupki, które pokazują nową wartość. Od **1.0.33** Multiwatch czeka z kontrolą A, aż sygnał na B ustanie. W trakcie kontroli na B widać ostatni odczyt. Gdy A przejmie odbiór, odczyt przenosi się na A.

## PTT-B w Multiwatch {#multiwatch-ptt-b}

Przy włączonej **ODPOWIEDZI PTT-B** przed pierwszym odbiorem możesz nadać na kanale pamięci przypisanym do B, również wtedy, gdy jest poza listą Multiwatch. Duży napis wskazuje kanał do odpowiedzi, a ikony pod nim pokazują ustawienia tego kanału. Mały wiersz nad nazwą pokazuje, co sprawdza skaner. Po ręcznym wybraniu B pojawia się jego zwykły widok i działa Dual Watch. Ikona Multiwatch wraca po przejściu na A.

Po odbiorze pierwszeństwo ma kanał oznaczony **OST. RX**. Komunikat **B: TYLKO ODBIÓR** oznacza, że kanał nie ma częstotliwości TX. Przy **MW: SPRAWDŹ LISTĘ B** sprawdź skład listy pod {{#}} (F) → {{MENU}} → {{*}}. Radio nie przełącza nadawania na inny kanał po odmowie.

![Odbiór kanału SR3XX w Multiwatch na VFO-B z poziomą skalą i odczytem dBm po prawej](img/pl/main-receive.png)

## Miernik sygnału {#signal-meter}

W **APLIKACJE → MIERNIK S** po lewej widać poziom sygnału, a po prawej jednostkę dBm i wartość S. Jasna kreska na pasku pokazuje maksimum od ostatniego zerowania. Naciśnij krótko **# (F)**, a potem **↑**, żeby przyjąć bieżący poziom jako nowe maksimum. Klawisz `*` przełącza dźwięk. Na dole są wykres ostatnich pomiarów, maksimum i stan dźwięku.

Poprawiony widok działa od wersji systemu **1.0.27** z modułem **SIGNAL METER 1.3**.

## Diody {#the-leds}

Zielona dioda świeci podczas odbioru przy otwartej blokadzie, czerwona podczas nadawania. Uśpione radio daje jeden czerwony błysk co 5 sekund. **PULS CZUWANIA** pozwala zapalić zieloną diodę, podświetlenie lub oba światła w ustawionych odstępach podczas czuwania. **ALARM BATERII** sygnalizuje niski poziom dwoma czerwonymi błyskami. **ODSTĘP BŁYSKÓW** ustala częstotliwość pulsowania i alertu w czuwaniu.

## Pasek stanu {#the-status-bar}

U góry widać głośność, blokadę szumów, tryb nasłuchu, symbol skanowania, latarkę i poziom baterii. Znak Bluetooth wskazuje aktywne połączenie. Żółte `F` oznacza oczekiwanie na klawisz skrótu. Trójkąt ostrzega o braku odpowiedzi zewnętrznej pamięci flash.

W **SYSTEM → AKUMULATOR** wybierz ikonę, procent albo napięcie. Minutnik przeplata swój odczyt ze stanem baterii. Po ręcznej zmianie strony w Dual Watch pasek pokazuje sekundy do wznowienia nasłuchu.

## Dolny wiersz {#the-bottom-line}

Dolna linia pokazuje czas `RX` i `TX`, odebrane DTMF przy włączonym dekoderze, rozpoznane CW oraz powód odmowy nadawania. Podczas nadawania wykres po prawej wskazuje poziom mikrofonu. Wpływa na niego ustawienie **WZM. MIKROFONU**. Miernik można przełączyć w sekcji nadawania.

Multiwatch używa tej linii m.in. dla komunikatów **MULTIWATCH AKTYWNE**, **MW WSTRZYMANE**, **MW: ODBIÓR NA A** i **MW: POWRÓT ZA 5S**. Przy ciszy blok A lub B może pokazywać czas od ostatniego sygnału. Moduł **Ostatnio odebrane** zawiera do 48 ostatnich pozycji z bieżącego uruchomienia.

## Radiofonia FM w VFO {#broadcast-fm-in-the-vfo}

W zakresie 87,5–108 MHz VFO może użyć odbiornika radiofonicznego FM. Oznaczenie `WFM` i nazwa stacji RDS pojawiają się po odebraniu danych. Opuszczenie zakresu przywraca zwykły odbiornik radiotelefonu. W paśmie radiofonicznym działa wyłącznie odbiór.

![Odbiór radiofonii FM na stronie A](img/pl/main-fm.png)

## Menu {#the-menu-screens}

{{MENU}} otwiera sekcje, a numer `NN/MM` oznacza pozycję i liczbę pozycji na otwartej liście. Każdy dział i poddział zaczyna numerację od 01. Wpisanie numeru zaznacza pozycję w bieżącym dziale. Więcej szczegółów podaje [Menu radia](menu.md).

![Lista sekcji menu](img/pl/menu.png)

![Pozycje w sekcji kanałów](img/pl/menu-channel.png)

Zrzuty pochodzą z emulatora z włączonym polskim menu. Kliknij obraz, aby go powiększyć.
