# Baofeng UV5R na Androida

Natywna aplikacja dla Baofenga UV-5R Mini z otwartym firmware. Wymaga Androida 12 lub nowszego. Domyślny język to polski. W menu **Język aplikacji** można wybrać **Polski**, **English** lub **Język systemu**. Od Androida 13 wybór można też zmienić w systemowych ustawieniach aplikacji. Motyw jasny lub ciemny wynika z ustawień systemu.

W widoku klawiatury **# / F**, a następnie **MENU** otwiera listę skanu z ekranu głównego radia. Długie naciśnięcie **# / F** przełącza skanowanie. Ustawienia są pobierane z podłączonego firmware. W ustawieniach częstotliwości można użyć przecinka lub kropki dziesiętnej.

## Kompilacja

Potrzebne są JDK 17 lub 21, Android SDK 36 i standardowe Android SDK Build Tools. Otwórz katalog `android` wewnątrz klonu repozytorium lub zbuduj APK z tego katalogu. Kompilacja kopiuje wspólny polski słownik ustawień z `web/lib/radio-labels-pl.js`:

```powershell
.\gradlew.bat :app:assembleDebug :app:testDebugUnitTest :app:lintDebug
```

APK powstaje w `app/build/outputs/apk/debug/app-debug.apk`. Kompilacja debug służy do odbioru aplikacji. Projekt nie zawiera prywatnego klucza wydania ani plików fabrycznych radia.

## Połączenie i pozycja

1. Wybierz **Połącz przez Bluetooth** albo **Połącz przez USB** z przewodem K1 i adapterem USB OTG. Przy pierwszym połączeniu BLE wybierz w radiu **MENU → Bluetooth → Parowanie BT**. W aplikacji wybierz nazwę widoczną na radiu, naciśnij **Sparuj** i wpisz w systemowym oknie sześć cyfr z ekranu radia. W starszym firmware okno parowania otwiera ponowne włączenie Bluetooth. Zapisana para umożliwia połączenie bez wpisywania kodu.
2. Odczytaj ekran, użyj klawiszy albo wybierz **Kanały, ustawienia i aktualizacje**. Programator korzysta z otwartego natywnego połączenia. Możesz odczytać listę z pamięci radia, zmienić kanały lub strefy i zapisać zmiany. Przytrzymanie klawisza odpowiada długiemu naciśnięciu na radiu.
3. W radiu ustaw znak wywoławczy w APRS, wróć na ekran główny i zatrzymaj skanowanie. W Androidzie wybierz **GPS dla APRS → Odczytaj pozycję z GPS**, przyznaj dokładną lokalizację i potwierdź **Zapisz pozycję w radiu**. Po potwierdzeniu z radia możesz ponownie otworzyć APRS.

Jeśli Android pokaże powiadomienie o parowaniu, otwórz je od razu z panelu powiadomień. Jeśli radio odrzuca połączenie, rozłącz inne urządzenie sterujące tym radiem i ponownie otwórz jego okno parowania. Jeśli Android zgłasza błąd szyfrowania pomimo zapisanej pary, użyj **Jak sparować radio? → Ustawienia Bluetooth**, usuń parę dla tego radia i połącz się jeszcze raz. Aplikacja zapamiętuje identyfikator ostatniego radia Bluetooth lokalnie, aby ułatwić ponowne połączenie z zapisaną parą. System wyświetla monit o uprawnienie **Urządzenia w pobliżu**. Do połączenia Bluetooth aplikacja nie wymaga udostępnienia pozycji GPS.

Telefon pobiera pozycję tylko na żądanie z widocznego ekranu i nie zapisuje jej w plikach. GPS przyjmuje bieżący odczyt oraz dokładność zgłaszaną przez Androida do 150 m. Wysyłka odbywa się przez wybrane połączenie z radiem. Zapis do ustawień radia jest trwały w kompilacjach z obsługą zapisu. Późniejsze beacony radia mogą przekazać tę pozycję w eter. Automatyczna synchronizacja ruchu wymaga oddzielnej integracji z bieżącą pozycją w pamięci, żeby nie zapisywać jej wielokrotnie do flash.

W **Kanałach** kolumna **Głośność RX** pozwala przypisać korektę od −7 do +7 kroków. Radio stosuje ją podczas odbioru z firmware obsługującym tę funkcję.

## Układy do oceny

- **Pulpit** pokazuje ekran radia i klawiaturę, a niżej ustawienia i GPS.
- **Teren** zaczyna od dużego panelu GPS z pozycją i dokładnością. Sterowanie jest pod nim.
- **Serwis** przełącza osobne widoki ekranu radia, GPS i ustawień. Ułatwia pracę z jednym zestawem funkcji na małym ekranie.

Przycisk **Układ ekranu** pozwala przejść między widokami na tym samym połączeniu.

## Zgodność z aplikacją przeglądarkową

| Obszar | Stan w Androidzie |
| --- | --- |
| Zdalne sterowanie | Transport BLE i USB, stan, podgląd LCD i klawisze. |
| Narzędzia | Programator współdzielony z WWW. Kanały, przemienniki, strefy, ustawienia, VFO, DTMF, kopie CPS i CHIRP, ekran startowy i czcionki. |
| APRS | Odczyt GPS na żądanie i atomowy zapis pozycji. Liczniki odbioru dla firmware z `!fsk`. **Odebrane pakiety APRS** wyświetlają ostatnie ramki z radia, jeśli firmware obsługuje `!tnc rx`. |
| Katalog aplikacji | Wspólny katalog oraz instalacja, usuwanie i aktualizacje z wbudowanego programatora. |
| Firmware | Programator sprawdza aktualizacje po połączeniu z radiem. Zwykła aktualizacja używa tego samego protokołu co WWW i uwzględnia tryb potwierdzania w radiu. Pełna instalacja, która wymienia rdzeń, jest dostępna w osobnym instalatorze przewodowym na komputerze. |
| Kreator aplikacji i odsłuch | Te same widoki co w programatorze WWW. Kompilacja wymaga pobrania kompilatora, a odsłuch wymaga dodatku Audio Link. |
| TNC KISS | Kodek w obu kierunkach oraz podgląd danych z portu 0. Nadawanie KISS, połączenie z klientami zewnętrznymi i APRS-IS opisano w [projekcie TNC KISS i APRS](../docs/KISS-APRS-SQ3A.md). |

Implementacja korzysta z protokołu [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini). Problemy z aplikacją można opisać w [formularzu zgłoszenia błędu](https://kosonowski.github.io/Open-UV5R-Mini-SQ3A/report.html?lang=pl).

## Aktualizacje aplikacji Android

Opisy poszczególnych wersji są w [historii zmian aplikacji](https://kosonowski.github.io/Open-UV5R-Mini-SQ3A/android.html?lang=pl#android-changes). Przy przygotowywaniu nowej wersji APK uzupełnij polski i angielski wpis w [web/lib/android-releases.js](../web/lib/android-releases.js).

APK sprawdza dostępność nowszej wersji przy uruchomieniu. Można to też zrobić przyciskiem **Sprawdź aktualizacje aplikacji Android**. Pobranie wymaga potwierdzenia. Przed przekazaniem pliku do instalatora aplikacja sprawdza rozmiar, SHA-256, nazwę pakietu, wersję i zgodność podpisu z zainstalowanym APK. Instalację potwierdza się w oknie Androida.

Wydanie na GitHub Pages zawiera podpisane tym samym kluczem APK i plik `downloads/android-update.json`. Aby przygotować metadane, zmień nazwę zbudowanego APK na `Baofeng-UV5R-<wersja>-debug.apk` i wykonaj `python android/make-update-manifest.py --aapt <ścieżka-do-aapt> <plik.apk>`. Skrypt zapisuje metadane obok APK. Kod interfejsu programatora jest dołączany podczas kompilacji. Z sieci są pobierane katalog, dane wydań i narzędzia kompilacji.
