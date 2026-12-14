# Rozwiązywanie problemów

Oddziel problem związany z pracą modułu od awarii rozruchu. Procedury sprzętowe są opisane w [TESTING.md](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/TESTING.md).

## Samoczynny restart {#the-radio-restarted-by-itself}

Układ nadzorczy restartuje radio, gdy aplikacja przestaje odpowiadać. Przy powtarzających się wczesnych restartach system może uruchomić się bez ładowania modułów. Aby usunąć wadliwy moduł, przytrzymaj {{EXIT}} na nim w **APLIKACJE** i zatwierdź przez {{MENU}}. Moduł wbudowany można przywrócić razem z obrazem systemu.

## Radio nie startuje i przewód go nie wykrywa {#the-radio-does-not-start-and-the-cable-cannot-reach-it}

Przewodowy tryb aktualizacji zależy od działającego **Core**. Gdy problem blokuje wczesny rozruch, odzyskanie systemu może wymagać użycia trybu ROM USB procesora. Dokumentacja projektu opisuje dostęp przez pola na płytce oraz narzędzie `tools/jl_usbkey`. Pełny odczyt i odtworzenie sprawdzono w projekcie bazowym na jednym urządzeniu. Zachowaj kopię kalibracji swojego egzemplarza.

## Zapis przerwał się w połowie {#the-flash-stopped-part-way}

Jeśli instalator zgłasza przerwany zapis, pozostaw przewód podłączony. Wyłącz radio, uruchom je ponownie bez naciskania klawiszy i postępuj zgodnie z komunikatem o wznowieniu. W tym stanie ekran może pozostać ciemny. Przy kolejnych błędach sprawdź właściwy wariant i procedurę w [instrukcji instalacji](install.md).

## Instalator odrzuca radio lub plik {#the-page-refuses-the-radio-or-the-file}

Porównaj fabryczną wersję firmware, oznaczenie po uruchomieniu z {{8}} i wariant wybrany w instalatorze. Dla NRFB sprawdź oddzielnie V0.04 i V0.05. W razie problemu z portem zamknij CHIRP lub terminal korzystający z tego samego przewodu.

## Odmowa nadawania {#the-radio-says-it-will-not-transmit}

| Komunikat | Znaczenie |
| --- | --- |
| `NO TX: NOT HAM BAND` | Częstotliwość nie należy do pasm dopuszczonych przez bieżący profil blokady. |
| `RX ONLY CHANNEL` | Kanał ustawiono tylko do odbioru. |
| `NO TX IN AM` | Bieżąca modulacja AM nie ma obsługi nadawania. |
| `NO TX: NOT GMRS CH`, `NO TX: NOT PMR446`, `NO TX: NOT UHF CB` | Częstotliwość nie odpowiada siatce kanałów wybranego profilu. |
| `NO TX PATH HERE` | Brak toru nadawczego w tej części zakresu. |
| `NO TX: NO CALIB`, `NO TX: CALIB 0` | Brak prawidłowej kalibracji mocy dla częstotliwości. |
| `NO TX: BUSY` | Aktywna blokada zajętego kanału. |
| `TX TIME OUT` | Osiągnięto limit czasu. Zwolnij PTT. |
| `TX OFF IN BUILD`, `TX LOCKED` | Nadawanie jest wyłączone w kompilacji lub zablokowane ustawieniem. |

## Blokada szumów lub pusty odbiór APRS {#a-station-is-quiet-or-the-squelch-will-not-open}

Każda strona A/B ma własną blokadę szumów. Domyślne przytrzymanie `=` otwiera monitor. Progi opierają się na kalibracji radia, a przy błędnej tabeli na wartościach zastępczych. Radiofonia FM korzysta z osobnego toru.

Dla APRS otwórz moduł, wybierz **M1** i potwierdź częstotliwość. W profilu PL/EU ustawienie początkowe to **144,800 MHz**. Porównaj liczniki `!fsk` przed pakietem i po nim. Wzrost `syncs` oznacza synchronizację modemu, `words` odebrane dane, a `frames` poprawne ramki AX.25. Więcej opisuje [APRS SQ3A](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/SQ3A.md#aprs-dla-polski).

## Trójkąt ostrzegawczy {#a-warning-triangle-on-the-status-bar}

Zewnętrzna pamięć flash nie odpowiedziała. Mogą zniknąć kanały, ustawienia, obraz startowy i dodatkowe moduły. Jeśli po ponownym uruchomieniu ostrzeżenie wraca, zgłoś błąd z wersją firmware i identyfikatorem sprzętu. [Mapa pamięci](memory-map.md) wyjaśnia podział obszarów.

## Rozładowana bateria {#the-battery-is-empty}

Przy komunikacie `EMPTY: KEY = 5 MIN` radio sygnalizuje rozładowanie. Klawisz lub PTT może przedłużyć działanie o pięć minut. Firmware może wyłączyć urządzenie, jeśli brak reakcji. Naładuj akumulator przed próbą aktualizacji.

## Aplikacja nie otwiera się {#an-app-will-not-open}

Sprawdź, czy moduł jest zainstalowany i katalog pokazuje zgodny system. Brakująca aplikacja może widnieć w mapie klawiszy jako `NO SUCH APP`. Otwórz [Aplikacje](../remote.html?lang=pl#apps) i wybierz właściwą pozycję.

## Powrót do fabrycznego firmware {#getting-back-to-stock}

Przygotuj plik przewidziany dla konkretnego radia i postępuj według [TESTING.md](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/TESTING.md). Zgodność NRF/NRFB oraz fabrycznych wariantów NRFB V0.04 i V0.05 jest istotna dla rozruchu.
