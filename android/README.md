# SQ3A Radio na Androida

Natywna aplikacja dla Baofenga UV-5R Mini z otwartym firmware. Wymaga Androida 12 lub nowszego. Domyślny język to polski. W menu **Język aplikacji** można wybrać **Polski**, **English** lub **Język systemu**. Od Androida 13 wybór można też zmienić w systemowych ustawieniach aplikacji. W ustawieniu **Motyw** można użyć trybu systemowego, wymusić jasny lub ciemny interfejs albo wybrać jedną z pięciu skórek SQ3A. Wybór pozostaje po zamknięciu aplikacji.

W widoku klawiatury **# / F**, a następnie **MENU** otwiera listę skanu z ekranu głównego radia. Długie naciśnięcie **# / F** przełącza skanowanie. Ustawienia są pobierane z podłączonego firmware. W ustawieniach częstotliwości można użyć przecinka lub kropki dziesiętnej.

## Kompilacja

Potrzebne są JDK 17 lub 21, Android SDK 36 i standardowe Android SDK Build Tools. Otwórz katalog `android` wewnątrz klonu repozytorium lub zbuduj APK z tego katalogu. Kompilacja kopiuje wspólny polski słownik ustawień z `web/lib/radio-labels-pl.js`:

```powershell
.\gradlew.bat :app:assembleDebug :app:testDebugUnitTest :app:lintDebug
```

APK powstaje w `app/build/outputs/apk/debug/app-debug.apk`. Kompilacja debug służy do odbioru aplikacji. Projekt nie zawiera prywatnego klucza wydania ani plików fabrycznych radia.

## Połączenie i pozycja

1. Wybierz **Połącz przez Bluetooth** albo **Połącz przez USB** z przewodem K1 i adapterem USB OTG. Przy pierwszym połączeniu BLE w radiu włącz **MENU → BLUETOOTH → BLUETOOTH**. Gdy Bluetooth jest już włączony, wyłącz go i włącz ponownie, aby otworzyć na dwie minuty okno parowania. Klawisz `5` w aplikacji BT SERIAL lub BT CPS także otwiera okno parowania. W Androidzie wybierz radio, naciśnij **Sparuj** i wpisz w systemowym oknie sześć cyfr wyświetlonych przez radio. Przy prawidłowo zapisanej parze aplikacja przechodzi bezpośrednio do połączenia.
2. Odczytaj ekran, użyj klawiszy albo otwórz listę ustawień zwróconych przez radio. Przytrzymanie przycisku na ekranie odpowiada długiemu naciśnięciu klawisza na radiu.
3. W radiu ustaw znak wywoławczy w APRS, wróć na ekran główny i zatrzymaj skanowanie. W Androidzie wybierz **GPS dla APRS → Odczytaj pozycję z GPS**, przyznaj dokładną lokalizację i potwierdź **Zapisz pozycję w radiu**. Po potwierdzeniu z radia możesz ponownie otworzyć APRS.

Jeśli radio odrzuca połączenie, rozłącz inne urządzenie sterujące tym radiem i ponownie otwórz jego okno parowania. Jeśli Android zgłasza błąd szyfrowania pomimo zapisanej pary, użyj **Jak sparować radio? → Ustawienia Bluetooth**, usuń parę dla tego radia i połącz się jeszcze raz. Aplikacja zapamiętuje identyfikator ostatniego radia Bluetooth lokalnie, aby ułatwić ponowne połączenie z zapisaną parą. System wyświetla monit o uprawnienie **Urządzenia w pobliżu**. Do połączenia Bluetooth aplikacja nie wymaga udostępnienia pozycji GPS.

Telefon pobiera pozycję tylko na żądanie z widocznego ekranu i nie zapisuje jej w plikach. GPS przyjmuje bieżący odczyt oraz dokładność zgłaszaną przez Androida do 150 m. Wysyłka odbywa się przez wybrane połączenie z radiem. Zapis do ustawień radia jest trwały w kompilacjach z obsługą zapisu. Późniejsze beacony radia mogą przekazać tę pozycję w eter. Automatyczna synchronizacja ruchu wymaga oddzielnej integracji z bieżącą pozycją w pamięci, żeby nie zapisywać jej wielokrotnie do flash.

## Układy do oceny

- **Pulpit** pokazuje ekran radia i klawiaturę, a niżej ustawienia i GPS.
- **Teren** zaczyna od dużego panelu GPS z pozycją i dokładnością. Sterowanie jest pod nim.
- **Serwis** przełącza osobne widoki ekranu radia, GPS i ustawień. Ułatwia pracę z jednym zestawem funkcji na małym ekranie.

Przycisk **Układ ekranu** pozwala przejść między widokami na tym samym połączeniu.

## Zgodność z aplikacją przeglądarkową

| Obszar | Stan w Androidzie |
| --- | --- |
| Zdalne sterowanie | Transport BLE i USB, stan, podgląd LCD i klawisze. |
| Narzędzia | Odczyt i zapis ustawień monitora. Pełny programator kanałów i stref, pliki CPS i CHIRP oraz edytory grafiki i czcionek są planowane. |
| APRS | Odczyt GPS na żądanie i atomowy zapis pozycji. Liczniki odbioru dla firmware z `!fsk`. **Odebrane pakiety APRS** wyświetlają ostatnie ramki z radia, jeśli firmware obsługuje `!tnc rx`. |
| Katalog aplikacji | Instalacja, usuwanie i aktualizacje modułów oraz systemu są planowane. |
| Kompilacja i instalacja firmware | Kompilator i protokół aktualizacji przewodem są planowane jako osobny etap. |
| Kreator aplikacji i odsłuch | Edytor, kompilator modułów i strumień audio są planowane. |
| TNC KISS | Kodek w obu kierunkach oraz podgląd danych z portu 0. Nadawanie KISS, połączenie z klientami zewnętrznymi i APRS-IS opisano w [projekcie TNC KISS i APRS](../docs/KISS-APRS-SQ3A.md). |

Implementacja korzysta z protokołu [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini). Zgłoszenia przyjmuje [repozytorium SQ3A Edition](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/issues).
