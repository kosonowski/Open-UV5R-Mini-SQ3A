# Klawisze i skróty

Domyślne działania klawiszy zależą od ekranu i trybu. Przycisk latarki daje dostęp do pomocy kontekstowej. Identyfikatory klawiszy są w `src/driver/keyboard.h`, a akcje w `src/app/keys.h`.

## Klawiatura {#the-keypad}

| Klawisz | Krótko | Przytrzymanie |
| --- | --- | --- |
| `MENU` | Otwórz menu, edytuj, zatwierdź | Szybkie menu lub akcja z mapy klawiszy |
| `GÓRA`, `DÓŁ` | Zmień pozycję lub krok strojenia | Przewijanie lub akcja danego widoku |
| `EXIT` | Anuluj, wyjdź albo wstrzymaj Multiwatch | W katalogu modułów wybierz usunięcie |
| `*` | Domyślnie następna strefa. W VFO lub przy braku stref zmienia szerokość pasma. W Mapie klawiszy ustawisz inną akcję. | Blokada klawiatury |
| `#` | Klawisz funkcyjny `F` | Start lub koniec skanu, albo pauza i wznowienie Multiwatch |
| `A/B` | Przejdź na drugą stronę | Otwórz listę trybów VFO |
| `V/M` | Przełącz VFO, wszystkie kanały i strefę | Pokaż siłę sygnału w jednostkach S i dBm |
| `=` | Dwa naciśnięcia otwierają listę skanu | Monitor na czas przytrzymania |
| Latarka | Światło ciągłe → błysk co 5 s → co 3 s → co 1 s → wyłączenie. Na ekranie głównym działa akcja z mapy klawiszy. | Pomoc klawiszy na bieżącym ekranie |
| `0`–`9` | Wpisz częstotliwość, numer lub znak | Skrót zależny od ekranu |
| PTT-A, PTT-B | Nadawanie według strony i bieżącego trybu | Przytrzymaj przez czas nadawania |

Te przypisania obowiązują przy pierwszym uruchomieniu, także po przejściu z fabrycznego firmware. Zmienisz je w **MENU → SYSTEM → MAPA KLAWISZY**. Aktualizacja zachowuje zapisane skróty.

W podglądzie **Siła sygnału** naciśnij **GÓRA**, aby włączyć i zawęzić skalę zoomu. **DÓŁ** poszerza lub wyłącza zoom. **MENU** ustawia punkt odniesienia na bieżącym odczycie, a **EXIT** wraca do VFO.

Na ekranie głównym naciśnij krótko **# (F)**, a potem przytrzymaj **A/B**, aby przełączyć **VFO Focus**. Widok powiększa słyszany lub nadający VFO, a podczas ciszy pokazuje wybraną stronę. Dual Watch i Multiwatch nadal pracują.

Podczas przeglądania menu **A/B** przełącza między kategoriami a widokiem **CAŁE MENU**. Wpisz numer widoczny przy pozycji, a następnie otwórz ją przez **MENU**. Na ekranie **O radiu** strzałki prowadzą też do osobnych stron z kodami QR.

## Wpisywanie częstotliwości {#frequency-entry}

Wpisz sześć cyfr, np. `145520` oznacza 145,520 MHz. `*` zastępuje separator, np. `1296*5` i {{MENU}} daje 1296,500 MHz. Strzałki stroją według ustawionego kroku. Zakres odbiornika obejmuje 18–660 MHz i 840–1300 MHz. Powyżej przerwy skuteczność zależy od toru wejściowego. Format pamięci ogranicza zapis częstotliwości od 1000 MHz.

## Klawisz funkcyjny F {#the-f-key}

Krótkie {{#}} włącza symbol `F`. Następny klawisz wykonuje funkcję dodatkową. **F → MENU** otwiera **LISTĘ SKANU**. Na ekranie głównym **F → GÓRA/DÓŁ** zmienia blokadę szumów, **F → A/B** odwraca częstotliwości i tony TX/RX, **F → V/M** przenosi kanał do VFO, **F → 4** uruchamia zainstalowany `FREQ COPY`, a **F → \*** uruchamia skan tonów. W aplikacji kombinacje F ze strzałkami mogą zastępować `#` i `*`.

## Dłuższe naciśnięcie na ekranie głównym {#held-keys}

| Klawisz | Funkcja domyślna |
| --- | --- |
| `1` | Następny krok strojenia |
| `2` | Zmiana A/B |
| `3` | VFO lub kanały |
| `4` | Miernik sygnału. Gdy osobny miernik jest niedostępny, otwiera wbudowany podgląd. |
| `5` | Analizator widma |
| `6` | Moc nadawania |
| `F → 7` | VOX |
| `8` | Tryb odsłuchu |
| `9` | Monitor |
| `0` | Radio FM |
| `*` | Blokada klawiatury |
| `#` | Skanowanie lub przełączenie pauzy Multiwatch |

## Szybkie menu {#quick-menu}

Przytrzymaj i puść **MENU** na ekranie głównym. Klawisze `1`–`9` i `0` otwierają przypisane ustawienia lub aplikacje. Aby zmienić skrót, zaznacz jego numer strzałkami, wciśnij `#`, wybierz element zwykłego menu i zatwierdź przez **MENU**. `*` czyści zaznaczony skrót. Pusty numer od razu otwiera listę wyboru.

Domyślne pozycje od `1` do `8` otwierają kolejno listę skanu, tryb odsłuchu, blokadę szumów, głośność, jasny ekran, podświetlenie, ustawienia S-metru i akumulator. `9` i `0` są wolne na własne skróty.

Jeśli przytrzymanie **MENU** ma inną funkcję, szybkie menu otworzysz przez **MENU → SYSTEM → SZYBKIE MENU**. W **MAPIE KLAWISZY** możesz ponownie przypisać tę akcję do przytrzymania **MENU**.

## Klawisze podczas skanowania {#what-the-keys-do-while-scanning}

W zwykłym skanie strzałki zmieniają kierunek. {{0}} pomija częstotliwość do wyłączenia radia, {{1}} przywraca pominięcia, a {{EXIT}} kończy skan i wraca do pozycji początkowej. Gdy Multiwatch zatrzyma się na sygnale B, **GÓRA** pomija częstotliwość na czas ustawiony w **Skanowanie → Czas pominięcia MW** (domyślnie 3 minuty). **DÓŁ** pomija ją do restartu. Na ekranie głównym {{EXIT}} wstrzymuje i wznawia Multiwatch. **F → EXIT** przełącza na pojedynczy odsłuch A/B. **F → 8** przechodzi z Multiwatch do jednego VFO.

## Pomoc klawiszy {#the-key-help-page}

Przytrzymaj przycisk latarki przez około pół sekundy. Strzałki przechodzą o całą stronę, a {{EXIT}} wraca do poprzedniego widoku. Pomoc działa na ekranie głównym, w menu, w **O radiu** oraz w aplikacjach. Moduły mogą dostarczyć własne wiersze do 21 znaków.

Na ekranie głównym pierwsza strona pomocy pokazuje siedem przypisań. Naciśnij numer od `1` do `7`, wybierz akcję strzałkami i zatwierdź przez {{MENU}}. {{EXIT}} odrzuca zmianę. {{MENU}} naciśnięte na liście pomocy otwiera całą **Mapę klawiszy**. Pozostałe strony opisują działanie klawiszy w radiu.

## Monitor i ton 1750 Hz {#monitor-and-the-1750-hz-tone}

Domyślne przytrzymanie bocznego `=` otwiera blokadę szumów na czas naciskania. Po przypisaniu `MONITOR` do krótkiego naciśnięcia stan przełączasz ponownym naciśnięciem. Podczas własnego nadawania przytrzymanie `=` wywołuje ton 1750 Hz.

## Blokada klawiatury {#key-lock}

Przytrzymaj {{*}}, aby przełączyć blokadę. **SYSTEM → BLOKADA PTT** rozszerza ją na PTT. **AUTO BLOKADA** włącza się po czasie bezczynności.

## Wpisywanie tekstu {#typing-text}

| Klawisz | Działanie |
| --- | --- |
| `2`–`9` | Litery jak na telefonie, np. `2` daje `A B C 2`, a `7` daje `P Q R S 7`. Ponów naciśnięcie w ciągu sekundy. |
| `0` | Spacja, następnie `0` |
| `1` | Znaki `.` `-` `/` `,` `?` `!` `'` `+` `#` `*` `(` `)` |
| `#` | Przełącz litery i cyfry |
| `*` | Skasuj ostatni znak |
| Strzałki | Zmień ostatni znak w zakresie dozwolonym dla pola |
| `MENU`, `EXIT` | Zatwierdź albo anuluj |

Znak krótkofalarski przyjmuje wielkie litery, cyfry i myślnik. Nazwa kanału dopuszcza także spację i dodatkowe znaki.

![Wpisywanie nazwy kanału w menu V2](img/pl/channel-name.png)

## Przy włączaniu radia {#at-power-on}

| Przytrzymaj | Działanie |
| --- | --- |
| `=` | [Menu ukryte](hidden.md) |
| PTT-A + `=` | Tryb aktualizacji przez przewód |
| `A/B`, `V/M` lub latarkę | Test klawiszy w kompilacjach z `ENABLE_KEYTEST=1` |

## Mapa klawiszy {#the-button-map}

Aby wybrać własny skrót, otwórz **System → Mapa klawiszy**, wybierz naciśnięcie lub przytrzymanie klawisza i ustaw **Następna strefa**. Skrót działa w trybie kanałowym i pozwala zmienić strefę także podczas skanowania.

W **SYSTEM → MAPA KLAWISZY** przypiszesz akcje do naciśnięcia, podwójnego naciśnięcia i przytrzymania `=`, naciśnięcia latarki lub gwiazdki i przytrzymania części klawiszy głównych. Dostępne są m.in. monitor, skan, lista skanu, A/B, tryb odsłuchu, blokada, moc, blokada szumów, odwrócenie RX/TX i aplikacje wykryte w radiu.

Wybierz na przykład **A/B PRZYTRZYMAJ** i przypisz jeden z dwóch skrótów do trybu odsłuchu.

- **MENU TRYBU VFO** otwiera listę trybów. Gwiazdka oznacza aktywny tryb. Użyj strzałek, zatwierdź klawiszem `MENU` lub wróć klawiszem `EXIT`.
- **NASTĘPNY TRYB VFO** od razu przełącza na kolejny tryb w kolejności **Jedno VFO → Pojedynczy odsłuch → Podwójny odsłuch → Multiwatch VFO-B → Jedno VFO**.

Krótkie naciśnięcie `A/B` nadal przełącza między stronami A i B.
