# Aplikacje radia

Moduły dodaje się z zakładki [Aplikacje](../remote.html?lang=pl#apps), przez przewód lub Bluetooth. Dodatkowe moduły pochodzą z [UV-5R-Mini-Apps](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps), a SQ3A Edition udostępnia własną odmianę APRS.

Przejdź do kategorii [Odbiór](apps-listen.md), [Narzędzia](apps-tools.md), [Tryby cyfrowe](apps-digital.md), [Gry](apps-games.md) lub [Bluetooth](apps-bluetooth.md). Na końcu strony znajdziesz [indeks aplikacji](#every-app).

W katalogu WWW najpierw są narzędzia krótkofalarskie, dalej pozostałe narzędzia i gry. Na końcu jest domyślnie zwinięta sekcja eksperymentalnych dodatków wymagających modyfikacji radia. Wyszukiwanie i filtrowanie pokazuje także pasujące pozycje z tej sekcji.

## Działanie modułów {#how-apps-behave}

- Większość modułów przejmuje ekran. Przy włączonym priorytecie odbioru rozmowa na VFO może chwilowo przerwać widok. Po rozmowie aplikacja wraca na ekran.
- Niektóre moduły pracują w tle. Bitchat może sygnalizować odebraną wiadomość kopertą. Tryby oferowane w **MODULACJA** działają na ekranie głównym. Przykłady to APRS, P25, NXDN i DMR.
- Wybrane dekodery korzystają z przewodu audio wewnątrz radia. Informacja o wymaganiu jest przy module. Nadające moduły podlegają kontroli TX.
- Aplikacje z pamięci zewnętrznej korzystają ze wspólnego slotu w pamięci wewnętrznej. Zależnie od systemu moduł może mieć do 48 KB. Menedżer zadań pokazuje aplikacje i użycie pamięci.
- Przytrzymaj latarkę podczas pracy modułu, aby zobaczyć jego skróty. [Instrukcja klawiszy](keys.md#the-key-help-page) opisuje obsługę pomocy.

## Aplikacje dostępne w kompilacji {#built-in}

| Moduł | Zastosowanie |
| --- | --- |
| `FM RADIO` | Radiofonia 64–108 MHz, pamięć stacji i RDS. Strzałki domyślnie szukają stacji w obu kierunkach z wyciszonym dźwiękiem. W menu można wybrać ręczne strojenie co 100 kHz. Podczas odbioru na VFO radio pokazuje ekran główny, a po przerwie w odbiorze wraca do Radia FM. |
| `WEATHER` | Kanały pogodowe NOAA i Kanady z wyborem najsilniejszego sygnału. |
| `HEARD` | Lista ostatnio odebranych sygnałów i przejście na daną częstotliwość. |
| `SYSTEM INFO` | Bateria, kalibracja, pamięć, kanały, ograniczenia TX, czas pracy i kompilacja. |
| `TASK MANAGER` | Pamięć, zadania i aplikacje w sekcji systemu. |

![Lista zainstalowanych aplikacji w polskim menu radia](img/pl/apps-menu.png)

Katalog pokazuje faktyczną dostępność modułów dla wybranego systemu. APRS SQ3A pojawia się na radiu pod nazwą **APRS**. Gdy moduł jest zainstalowany, możesz go uruchomić z menu albo wybrać **MODULACJA → APRS** na częstotliwości VFO.
