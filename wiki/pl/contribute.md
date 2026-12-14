# Rozwój firmware i wiki

Kod SQ3A Edition znajduje się w [repozytorium forka](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A). [AGENTS.md](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/AGENTS.md) opisuje układ projektu, granice zapisu pamięci i wymagane testy.

## Kompilacja {#building-it}

Potrzebujesz Pythona 3.10 lub nowszego, Git, `make` i GCC do testów na komputerze. Do kompilacji radia użyj [pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm). [pi32v2-isa](https://github.com/jvitkauskas/pi32v2-isa) służy m.in. narzędziom emulacji.

```text
make check
make TOOLCHAIN=<ścieżka>/pi32v2-llvm/bin
make ufw TOOLCHAIN=<ścieżka>/pi32v2-llvm/bin
```

Przy tworzeniu UFW użyj zgodnej fabrycznej kopii własnego radia. `python tools/setup.py` sprawdza i rozpakowuje lokalny plik. Kod fabryczny pozostaje poza historią repozytorium. Przełączniki kompilacji są w `features.mk`. [BUILDING.md](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/BUILDING.md) podaje szczegóły budowania obu wariantów.

## Pisanie aplikacji {#writing-an-app}

Zacznij od [poradnika aplikacji](make-apps.md) i przykładów z [UV-5R-Mini-Apps](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps). Rozszerzenia interfejsu systemowego dodaje się w module i sprawdza przez `python tools/mkapi.py`. Wersja modułu oraz opis zmiany powinny odpowiadać zawartości wydania.

## Dokumentacja źródłowa {#the-documentation}

| Plik | Zakres |
| --- | --- |
| `docs/SQ3A.md` | Funkcje forka i instrukcja użytkownika. |
| `docs/ROADMAP.md`, `docs/RADIO.md` | Stan projektu bazowego i zachowanie interfejsu radia. |
| `docs/RE-NOTES.md`, `docs/LAYOUT.md` | Układy, piny i mapa firmware. |
| `docs/TESTING.md`, `docs/BUILDING.md` | Testy, odzyskiwanie i kompilacja. |
| `CHANGELOG.md` | Historia zmian SQ3A. |

## Edycja wiki {#this-wiki}

Polskie strony są w `wiki/pl/`, angielskie w `wiki/`, a wspólna kolejność w `wiki/nav.json`. Przy nowej stronie dodaj oba pliki i metadane w `wiki/pl/locale.json`. Zrzuty są wspólne w `wiki/img/`. Zapis `## Tytuł {#id}` zachowuje działanie istniejących linków do sekcji.

Uruchom `python web/tools/mkwiki.py -o build/wiki`. Generator potrzebuje Node.js do odczytu polskich opisów aplikacji ze wspólnego słownika strony. Bieżące wersje trafiają do `wiki/` i `wiki/en/`. Archiwalne tagi są osobnymi, oznaczonymi wydaniami pod `wiki/v/`.

## Przesłanie zmiany {#sending-a-change}

Rozdziel zmiany na małe commity i kieruj je na właściwą gałąź forka. Podaj zakres sprawdzenia na komputerze, w emulatorze i na sprzęcie. Kod i dokumentacja przechodzą wspólną weryfikację, a statyczne HTML powstaje razem ze stroną.
