# Wiki SQ3A Edition

Instrukcja otwartego oprogramowania dla Baofenga UV-5R Mini. SQ3A Edition to fork projektu [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini), rozwijany przez [Artura Kosonowskiego SQ3A](https://sq3a.pl/). Wersja SQ3A dodaje polskie menu, Multiwatch na VFO-B, zmiany APRS i programator kanałów z wyszukiwarką przemienników.

![Ekran główny z nazwami kanałów po obu stronach i wstrzymanym Multiwatch](img/pl/main-names.png)

## Pierwsze kroki {#the-short-version}

1. Sprawdź wariant sprzętu. Przytrzymaj {{8}} podczas włączania radia i odczytaj `NRF` lub `NRFB`. W informacjach o radiu sprawdź też fabryczną wersję firmware.
2. Przygotuj pełną kopię pamięci. Szczegóły znajdziesz na stronie [Instalacja firmware](install.md).
3. Na komputerze otwórz [instalator](../flash.html?lang=pl) w Chrome lub Edge. Wybierz właściwy wariant radia, funkcje i aplikacje.
4. Po pierwszej instalacji możesz zarządzać modułami w zakładce [Aplikacje](../remote.html?lang=pl#apps), przez przewód lub Bluetooth.

## Gdzie szukać informacji {#where-to-go-next}

| Zagadnienie | Strona |
| --- | --- |
| Warianty radia, kopia zapasowa i rozruch | [Instalacja firmware](install.md) |
| Wskaźniki, klawisze i ustawienia | [Ekran główny](screen.md), [Klawisze](keys.md), [Menu](menu.md), [Menu ukryte](hidden.md) |
| Funkcje i stan weryfikacji | [Funkcje](features.md) |
| Moduły do pobrania | [Indeks aplikacji](apps.md#every-app) |
| Programowanie kanałów, przemienniki i CHIRP | [Programator i sterowanie](computer.md) |
| Połączenie z komputerem lub telefonem | [Bluetooth](bluetooth.md), [Aktualizacje](updates.md) |
| Błędy, nieudany rozruch i odzyskiwanie | [Rozwiązywanie problemów](help.md) |
| Kod i tworzenie modułów | [Rozwój wiki](contribute.md), [Tworzenie aplikacji](make-apps.md), [API](app-api.md) |

## Zakres weryfikacji {#what-it-is-not-yet}

Testy emisji, instalacji, aplikacji i zachowania obu wariantów radia mają różny zakres. [Funkcje i stan testów](features.md) rozróżniają próby sprzętowe, emulator i komputer. Przed aktualizacją przeczytaj [instrukcję dla swojego wariantu](install.md).

## Źródła projektu {#where-the-firmware-comes-from}

Firmware napisano w C. Projekt bazowy opisuje sprzęt, narzędzia i pochodzenie zależności w [AGENTS.md](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/AGENTS.md) i [THIRD-PARTY.md](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/docs/THIRD-PARTY.md). [Instrukcja SQ3A](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/SQ3A.md) i [historia zmian](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/CHANGELOG.md) opisują rozwój forka.
