# Baofeng UV5R na Androida

Aplikacja dla Baofenga UV-5R Mini z otwartym firmware. Wymaga Androida 12 lub nowszego. Uruchamia wspólny programator z tym samym menu co strona. Język i motyw można zmienić w ustawieniach na górnym pasku.

## Kompilacja

Potrzebne są JDK 17 lub 21, Android SDK 36 i Android SDK Build Tools. W katalogu `android` podaj ścieżkę do zbudowanej strony odpowiadającej publicznemu wydaniu firmware.

```powershell
.\gradlew.bat :app:assembleDebug :app:testDebugUnitTest :app:lintDebug "-PprogrammerOfflineSite=C:/sciezka/do/site-ready"
```

APK powstaje w `app/build/outputs/apk/debug/app-debug.apk`. Kompilacja z dołączoną stroną zawiera katalog dodatków, dane bieżącego wydania, kompilator i jego biblioteki. Bez parametru `programmerOfflineSite` lokalne narzędzia kanałów i stref pozostają dostępne, a katalog i kompilator są pobierane z internetu.

## Połączenie i pozycja

1. Na górnym pasku wybierz **Połącz**, a następnie Bluetooth lub przewód K1 z adapterem USB OTG. Przy pierwszym połączeniu BLE wybierz w radiu **MENU → Bluetooth → Parowanie BT**, wskaż radio w aplikacji, naciśnij **Sparuj** i wpisz kod z ekranu radia.
2. Android utrzymuje połączenie w usłudze podczas blokady ekranu. Po utracie zasięgu próbuje połączyć się ponownie. Zapisane radio BLE jest wybierane ponownie po otwarciu aplikacji. Ręczne **Rozłącz** kończy sesję i wyłącza automatyczne łączenie do następnego ręcznego połączenia. Powiadomienie sesji udostępnia osobny przycisk rozłączenia.
3. W **Narzędziach** możesz odczytać pamięć, zmienić kanały lub strefy i zapisać zmiany. Praca z lokalną kopią i dołączonym katalogiem działa bez internetu. Aktualizacje spoza dołączonego wydania wymagają sieci. Postęp aktualizacji firmware blokuje dostęp do pozostałych widoków do zakończenia operacji.
4. Aby przekazać współrzędne, ustaw znak w APRS na radiu, zamknij dodatek, zatrzymaj skanowanie i wybierz **Przekaż pozycję GPS do radia**. Przyznaj dokładną lokalizację i potwierdź zapis. Jest to jednorazowy odczyt. Wysyłka pozycji w eter jest sterowana przez ustawienia i funkcje APRS w radiu.

## Zgodność z aplikacją przeglądarkową

| Obszar | Stan w Androidzie |
| --- | --- |
| Zdalne sterowanie | Transport BLE i USB, stan, podgląd LCD i klawisze. |
| Narzędzia | Programator współdzielony z WWW. Kanały, przemienniki, strefy, ustawienia, VFO, DTMF, kopie CPS i CHIRP, ekran startowy i czcionki. |
| APRS | Odczyt GPS na żądanie i atomowy zapis pozycji. Liczniki odbioru dla firmware z `!fsk`. Biblioteka odbioru obsługuje polecenie `!tnc rx`. |
| Katalog aplikacji | Wspólny katalog oraz instalacja, usuwanie i aktualizacje z wbudowanego programatora. |
| Firmware | Programator sprawdza aktualizacje po połączeniu z radiem. Zwykła aktualizacja używa tego samego protokołu co WWW i uwzględnia tryb potwierdzania w radiu. Pełna instalacja, która wymienia rdzeń, jest dostępna w osobnym instalatorze przewodowym na komputerze. |
| Kreator aplikacji i odsłuch | Te same widoki co w programatorze WWW. Kompilacja korzysta z dołączonego lub pobranego kompilatora. Odsłuch wymaga dodatku Audio Link. |
| TNC KISS | Kodek w obu kierunkach oraz odczyt danych z portu 0 na poziomie biblioteki. Nadawanie KISS, połączenie z klientami zewnętrznymi i APRS-IS opisano w [projekcie TNC KISS i APRS](../docs/KISS-APRS-SQ3A.md). |

Implementacja korzysta z protokołu [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini). Problemy z aplikacją można opisać w [formularzu zgłoszenia błędu](https://uv5r.sq3a.pl/report.html?lang=pl).

## Aktualizacje aplikacji Android

Opisy poszczególnych wersji są w [historii zmian aplikacji](https://uv5r.sq3a.pl/android.html?lang=pl#android-changes). Przy przygotowywaniu nowej wersji APK uzupełnij polski i angielski wpis w [web/lib/android-releases.js](../web/lib/android-releases.js).

APK sprawdza dostępność nowszej wersji przy uruchomieniu. Można to też zrobić przyciskiem **Sprawdź aktualizacje aplikacji Android**. Pobranie wymaga potwierdzenia. Przed przekazaniem pliku do instalatora aplikacja sprawdza rozmiar, SHA-256, nazwę pakietu, wersję i zgodność podpisu z zainstalowanym APK. Instalację potwierdza się w oknie Androida.

Wydanie na GitHub Pages zawiera podpisane tym samym kluczem APK i plik `downloads/android-update.json`. Aby przygotować metadane, zmień nazwę zbudowanego APK na `Baofeng-UV5R-<wersja>-debug.apk` i wykonaj `python android/make-update-manifest.py --aapt <ścieżka-do-aapt> <plik.apk>`. Skrypt zapisuje metadane obok APK. Kod interfejsu programatora jest dołączany podczas kompilacji. Aplikacja pobiera aktualny katalog i dane wydań z sieci, kiedy połączenie jest dostępne.
