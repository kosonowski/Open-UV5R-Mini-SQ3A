# Menu ukryte

Menu ukryte zawiera `REGION`, `TX LOCK` i `PC INSTALL`. Dwie pierwsze opcje określają kontrole nadawania wykonywane przez firmware. Trzecia określa, jakie aktualizacje przewodowe wymagają użycia klawisza na radiu.

## Otwieranie {#opening-it}

1. Wyłącz radio.
2. Przytrzymaj boczny klawisz `=`, włącz radio i poczekaj na otwarcie **SYSTEM** z wybraną pozycją `REGION`.
3. Zwolnij `=`. Żółte numery wyróżniają trzy dodatkowe pozycje. Zakończ przez {{EXIT}}. Po wyjściu na ekran główny te pozycje ponownie są ukryte.

![Ukryte ustawienia systemu z wybraną pozycją Region](img/pl/hidden.png)

**PTT-A + `=`** uruchamia przewodową aktualizację, więc jest innym skrótem rozruchowym. Projekt bazowy dokumentuje też, że rozruch z samym `=` umożliwia nadawanie przy wskazaniu baterii poniżej 5% do kolejnego uruchomienia. Zwykły rozruch pozostawia tę blokadę aktywną.

## Region {#region}

Poniższa tabela opisuje progi zapisane w kodzie radia. Reguły obowiązujące operatora wynikają z jego pozwolenia i kraju pracy.

| Profil | Zakresy amatorskie w firmware | Profil usługi lokalnej |
| --- | --- | --- |
| ITU | 144–146 MHz i 430–440 MHz | — |
| US | 144–148 MHz i 420–450 MHz | GMRS |
| EU/UK | 144–146 MHz i 430–440 MHz | PMR446 |
| AU | 144–148 MHz i 420–450 MHz | UHF CB |

Zmiana regionu zachowuje tryb blokady, jeśli jest dostępny. W przeciwnym razie wybiera `HAM`. `REGION=1`, `2` lub `3` ustala profil przy kompilacji, a `ENABLE_REGIONS=0` używa ITU.

## Blokada nadawania {#tx-lock}

| Tryb | Warunek firmware |
| --- | --- |
| `LOCKED` | Odmowa nadawania z komunikatem `TX LOCKED`. |
| `HAM` | Domyślny wybór. Wymaga częstotliwości w jednym z dwóch zakresów profilu. |
| `GMRS`, `PMR446`, `UHF CB` lub połączenie z `HAM` | Profil sprawdza częstotliwość kanału usługowego oraz wymagane ustawienia mocy i szerokości. |
| `UNLOCKED` | Wyłącza kontrolę granic pasm. Nadal obowiązują kontrole toru nadawczego, modulacji, wpisu tylko RX i kalibracji. |

Pozycje wynikają z regionu i opcji kompilacji. `ENABLE_TX_UNLOCK=0` usuwa `UNLOCKED`. Sprawdzenie obejmuje też próby nadawania przez moduły. Kody błędów i ich znaczenie są w [pomocy](help.md#the-radio-says-it-will-not-transmit).

## Instalacja z komputera {#pc-install}

| Wartość | Zachowanie podczas połączenia przewodowego |
| --- | --- |
| `ASK` | Czeka na {{MENU}} przed aktualizacją. |
| `APPS` | Przyjmuje moduł do zewnętrznej pamięci bez naciskania klawisza. |
| `APPS+SYS` | Obejmuje również poprawkę systemu i moduły wskazane w obrazie aktualizacji. |

Usuwanie aplikacji oraz aktualizacje przez Bluetooth wymagają potwierdzenia. Opcję `PC INSTALL` można zmienić wyłącznie klawiszem na radiu. Zapis pozostaje po restarcie. Dla komputera podłączonego do radia `APPS` i `APPS+SYS` nadają możliwość zapisu kodu. Ustawienie `ASK` przywraca zatwierdzanie każdej aktualizacji.

## Z poziomu strony {#from-the-web-page}

Gdy menu ukryte jest otwarte, zakładka **Narzędzia** pokazuje region i blokadę TX. `PC INSTALL` jest ustawieniem lokalnym radia.

## Stan testów {#what-has-been-tested}

`tests/ui_preview.py` rysuje dodatkowe pozycje, `tests/radio_host.py` sprawdza warunki blokady, a `tests/pcinst_emu.mjs` weryfikuje zapis po restarcie, rozróżnienie klawisza fizycznego od polecenia zdalnego i uprawnienia dla `APPS`. Szczegóły prób emulowanych i sprzętowych odnotowuje [Funkcje i stan testów](features.md).
