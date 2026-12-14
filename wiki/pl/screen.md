# Ekran główny

Ekran pokazuje stronę A, stronę B lub obie, zależnie od trybu odsłuchu. Każda strona ma własne VFO albo zapisany kanał. W Multiwatch strona A ma priorytet, a B przegląda wybrane kanały i pamięta ostatni odbiór.

![Ekran VFO z częstotliwością 146,520 MHz na A](img/main_idle.png)

## Blok strony A lub B {#one-side}

| Element | Znaczenie |
| --- | --- |
| `A` lub `B` | Strona i oznaczenie bieżącego wyboru. |
| Główny wiersz | Nazwa, częstotliwość lub numer kanału zgodnie z ustawieniem widoku. Dłuższa nazwa może zająć dwa wiersze. |
| Mały wiersz | Częstotliwość odbioru albo aktualnie sprawdzany wpis skanu. |
| `RX` i `TX` | Odbiór i nadawanie. Przekreślone `TX` po prawej od nazwy oznacza blokadę nadawania. |
| Słupki sygnału | Siła odbioru. **SYSTEM → S-METR** steruje odczytem `S` po prawej i `dBm` po lewej. |
| Znaczniki | Modulacja, szerokość (`W`, `N`, `WFM`), moc, przesunięcie przemiennikowe i ton `CTC` lub `DCS`. |
| Znacznik Multiwatch | Tryb B i **OST. RX** dla ostatniego odebranego kanału. |

Od wersji **1.0.26** zmieniają się tylko te cyfry i słupki, które pokazują nową wartość. W Multiwatch podczas krótkiego sprawdzania A na B widać ostatni odczyt. Gdy A przejmie odbiór, odczyt przenosi się na A.

## PTT-B w Multiwatch {#multiwatch-ptt-b}

Od wersji **1.0.28** przy włączonej **ODPOWIEDZI PTT-B** możesz użyć kanału pamięci przypisanego do B jeszcze przed pierwszym odbiorem. Kanał musi należeć do listy Multiwatch i mieć zapisaną częstotliwość TX. Jeśli ma wyłączone **SKANUJ KANAŁ**, zaznacz go [osobno na liście Multiwatch](menu.md#scan). Duży napis wskazuje kanał do odpowiedzi. Mały wiersz pokazuje, co sprawdza skaner.

Po odbiorze pierwszeństwo ma kanał oznaczony **OST. RX**. Komunikat **B: TYLKO ODBIÓR** oznacza, że kanał nie ma częstotliwości TX. Przy **MW: SPRAWDŹ LISTĘ B** sprawdź skład listy pod {{#}} (F) → {{MENU}} → {{*}}. Radio nie przełącza nadawania na inny kanał po odmowie.

![Dłuższa nazwa kanału na stronie B](img/main_names_rx.png)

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

![Odbiór radiofonii FM na stronie A](img/main_wfm.png)

## Menu {#the-menu-screens}

{{MENU}} otwiera sekcje, a numer `NN/MM` oznacza pozycję i liczbę pozycji. Wpisanie numeru przenosi do odpowiedniego ustawienia. Więcej szczegółów podaje [Menu radia](menu.md).

![Lista sekcji menu](img/menu.png)

![Pozycje w sekcji kanałów](img/menu_channel.png)

Zrzuty pochodzą z renderowania kodu firmware na komputerze przez `python tests/ui_preview.py`. Część etykiet na przykładach pochodzi z wersji angielskiej.
