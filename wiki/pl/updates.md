# Aktualizacja systemu i aplikacji

Po zainstalowaniu systemu możesz dodawać i aktualizować moduły przez przewód (115200 b/s) lub BLE w działającym radiu. Pełny tryb przewodowy służy do pierwszej instalacji, odzyskiwania systemu i powrotu do oprogramowania fabrycznego.

Po połączeniu z radiem strona porównuje rozpoznane wydanie SQ3A z najnowszym opublikowanym wydaniem forka. W oknie aktualizacji wybierz **Zobacz aktualizację** lub **Później**. Obejrzenie zmian nie uruchamia instalacji. Zestawienie wydań znajdziesz w [historii zmian](../changelog.html?lang=pl).

Na stronie [Aktualizacje](../remote.html?lang=pl#updates) wybierz wersję oprogramowania i kliknij **Aktualizuj system**. Potwierdź operację na radiu klawiszem {{MENU}}. Na tej samej stronie jest lista zainstalowanych dodatków, które mają nowsze wersje.

## Instalowanie i usuwanie modułów {#install-update-and-delete-apps}

1. Połącz radio i otwórz [Dodatki](../remote.html?lang=pl#apps).
2. Zaznacz moduły do dodania, zaktualizowania lub usunięcia i wybierz **Wyślij zmiany do radia**.
3. Gdy przeglądarka wyświetli potwierdzenie, naciśnij {{MENU}} na radiu. Pasek postępu pozostaje widoczny podczas przewijania. Po zapisaniu zmian radio uruchomi się ponownie.

Moduł możesz usunąć również w menu **APLIKACJE** lub **BLUETOOTH**. Przytrzymaj {{EXIT}} na pozycji i potwierdź przez {{MENU}}. Moduł wbudowany można odzyskać razem z pełnym obrazem lub zainstalować osobno, jeśli katalog ma jego zgodną wersję.

## Gdzie są aplikacje {#where-apps-live}

Wbudowane aplikacje mieszczą się w pamięci wewnętrznej. Moduły instalowane później trafiają do pamięci zewnętrznej, która mieści do 64 pozycji w ok. 1 MB. Przed wykonaniem procesor kopiuje moduł do wewnętrznego slotu. Maksymalny rozmiar to 48 KB w wersjach mających duży slot. Dostęp do slotu i RAM jest współdzielony. Uruchomienie kolejnego modułu może zakończyć aplikację działającą w tle.

## Kontrola zapisu {#what-an-update-cannot-break}

Nowa kopia modułu przechodzi weryfikację przed zastąpieniem starej. Dane są sprawdzane przed kopiowaniem i po odczycie przez procesor. Aktualizacje modułowe pozostawiają obszar **Core** z przewodowym trybem odzyskiwania. Aktualizacja przez przewód obejmuje także **Core**. Test `tests/flasher_guard.py` sprawdza zgodność obrazu z wymaganiami trybu aktualizacji.

## System jako poprawka {#the-system-as-a-patch}

System jest oddzielony od **Core** i modułów. Aktualizacja przygotowana podczas pracy radia wchodzi w życie po ponownym uruchomieniu. Jeśli obraz poprawki okaże się uszkodzony, **Core** przechodzi do trybu aktualizacji przewodowej.

## Instalacja przez monitor {#without-the-menu}

Ustawienie `PC INSTALL` w [menu ukrytym](hidden.md#pc-install) określa, które operacje radio przyjmie bez potwierdzania na klawiaturze. Przez przewód możesz również wysłać moduł z własnej kompilacji:

```text
python tools/radio_update.py apps --port COM5 --image build/fw/firmware.bin --only "FM RADIO"
```

Przy ustawieniu wymagającym potwierdzenia radio prosi o {{MENU}}. Używaj obrazów zgodnych z wariantem urządzenia.

## Odczyt wersji {#versions}

**MENU → O radiu** pokazuje wersję lub identyfikator kompilacji. W katalogu obok modułu jest jego wersja i opis zmian. Po aktualizacji wybrane moduły wyświetlają krótką informację o nowościach.
