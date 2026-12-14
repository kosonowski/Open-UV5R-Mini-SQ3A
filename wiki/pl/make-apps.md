# Tworzenie aplikacji

Moduł to program w C wczytywany przez system radia. Możesz go skompilować w [kreatorze SQ3A Edition](../remote.html?lang=pl#make). Poniższy poradnik przedstawia pracę z kreatorem, cykl życia modułu i kontrakt interfejsu. Pełne przykłady oraz szczegóły poszczególnych tablic opisuje też [oryginalny poradnik angielski](../wiki/en/make-apps.html).

## Pierwszy moduł {#your-first-app-step-by-step}

1. Otwórz **Kreator aplikacji** i wybierz przykład `HELLO`.
2. Zmień komunikat w kodzie i wybierz **Kompiluj**. Pierwsze uruchomienie pobiera kompilator WebAssembly. Pozycje diagnostyki wskazują wiersze z problemami.
3. Zapisz źródło jako plik. Możesz zachować je też w przeglądarce przez menu **Otwórz** w kreatorze.
4. Po podłączeniu zgodnego radia użyj **Kompiluj i zainstaluj**. Radio prosi o potwierdzenie przez {{MENU}}. Zainstalowany moduł pojawia się w sekcji **APLIKACJE** lub **BLUETOOTH**.
5. Zmiana modułu o tym samym identyfikatorze aktualizuje istniejącą pozycję. W radiu przytrzymaj {{EXIT}} na pozycji, aby otworzyć akcję usunięcia.

## Cykl życia {#how-an-app-is-made}

```c
#include "app/userapp.h"

#define APP_VERSION "1.0"

static void enter(void) { }
static void leave(void) { }

static AppsResult_t key(KEY_Code_t k)
{
    return k == KEY_ACT_EXIT ? APPS_EXIT : APPS_STAY;
}

static AppsResult_t tick(bool full)
{
    if (full) {
        Clear("PROBA", "");
        Print(4, "DZIALA", COLOR_TEXT);
    }
    return APPS_STAY;
}

USER_APP("PROBA", enter, key, tick, leave, "EXIT   WYJDZ");
```

| Element | Działanie |
| --- | --- |
| `enter` | Inicjalizuje stan nowego uruchomienia. |
| `key` | Obsługuje akcję klawisza. `APPS_STAY` pozostawia moduł otwarty, `APPS_EXIT` wraca do systemu. Zapewnij obsługę `EXIT`. |
| `tick` | Aktualizuje moduł bez blokowania pętli systemu. `full` oznacza potrzebę pełnego odrysowania po otwarciu lub powrocie z przerwania. |
| `leave` | Oddaje zasoby i przywraca ustawienia wymagane przez wywołującą funkcję. |
| `USER_APP` | Rejestruje nazwę, funkcje i pomoc klawiszy otwieraną długim naciśnięciem latarki. |
| `USER_APP_RX` | Jest przeznaczone dla modułu samodzielnie zajmującego odbiornik. |

Nazwy modułów mają do 12 znaków. Klasyczna czcionka LCD używa wielkich liter i obsługuje ograniczony zestaw znaków. Aktualizuj rysunek po zmianie stanu. Czas operacji rozkładaj na wywołania `tick`, np. przez zapis terminu w oparciu o `gAppsUptimeMs`. Aplikacje dzielą pamięć roboczą i sloty wykonawcze. Wybór slotu dla modułu 16 lub 48 KB zależy od wersji systemu i sposobu instalacji.

## Źródła, manifest i C++ {#several-files-and-c}

Do prostego modułu wystarczy jeden plik C. Zestaw wielu plików składa się w katalogu z `manifest.json`. Manifest może wyliczać `sources`, opisywać autora, kategorię, wersję, minimalny system i grafikę. Rozszerzenia `.cpp` mają osobną obsługę zestawu języka. Unikaj konstrukcji wymagających globalnego konstruktora przy ładowaniu. Przykłady manifestów są w [UV-5R-Mini-Apps](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps).

| Pole lub makro | Znaczenie |
| --- | --- |
| `APP_VERSION` | Wersja modułu wyświetlana w katalogu. |
| `APP_AUTHOR`, `APP_WARN` | Autor i ostrzeżenie wyświetlane na karcie. |
| `APP_MOD`, `APP_MOD_TRIED` | Wymagana fizyczna modyfikacja i zakres jej sprawdzenia. |
| `APP_MODE`, `APP_BT` | Dostępność trybu w menu modulacji lub klasyfikacja modułu Bluetooth. |
| `APP_SYSTEM`, `APP_NEEDS` | Najstarsza obsługiwana wersja albo wymagana funkcja API. |

## Dostępne funkcje systemu {#what-an-app-can-use}

[Dokumentacja API](app-api.md) jest tworzona z `docs/app_api.h`. Adresy wewnętrzne i nieeksportowane symbole mogą zmieniać się między systemami. Po stronie przeglądarki do wiązania funkcji aplikacji służy lista w `src/module/modules.def`.

- **Ekran i tekst.** Korzystaj z `Clear`, `Print`, `APPS_*` i wartości kolorów z nagłówków. `TEXT_Start` oraz `TEXT_Key` obsługują pola znaku, nazwy i swobodnego tekstu. Nadpisuj tylko zmienione elementy ekranu.
- **Klawisze i szybkie wejście.** `key` obsługuje standardowe akcje systemowe. Tabela wejścia pozwala odczytać bieżące styki i uporządkowane zmiany. Zarezerwuj sterowanie tylko na czas, w którym moduł go potrzebuje.
- **Odbiór, dźwięk i TX.** Korzystaj z udostępnionego toru radiowego i istniejących blokad. Sprawdzaj wartości zwracane przy odmowie. Tryb z priorytetem aplikacji ogranicza przełączanie odbiornika z innymi funkcjami.
- **Kanały, strefy, barwy i latarka.** Odczyt i zapis wykonuj przez tabele funkcji. Zapis kanału używa pamięci flash, więc wywołuj go po zatwierdzeniu przez użytkownika. Przy zamykaniu oddaj zasoby połączenia i ekranu.
- **Pamięć prywatna, połączenie szeregowe i uruchamianie modułów.** Sprawdź dostępność i rewizję tabeli. Bufory i identyfikatory mają limity opisane w API.

## Zgodność binarna {#the-interface-and-what-a-system-promises}

Wywołuj `SYS_Feature(id, revision)` dla opcjonalnej funkcji. Wynik 0 oznacza niedostępność wymaganej rewizji. Każda tabela zaczyna się od `size` i `rev`. Nowe pola dodaje się na końcu tabeli. Przed użyciem sprawdź obecność pola, jeśli zależy ono od późniejszej rewizji. Rozszerzenie tabeli nie zmienia położenia istniejących pól.

Równie ważne jest zachowanie sygnatur i kolejności wpisów w `src/module/modules.def`. Dodawaj nowe wpisy zgodnie z kontraktem projektu, odświeżaj pliki przez `python tools/mkapi.py` i `python tools/mkappapi.py`, a wynik sprawdź przez `make check`. Adnotację `frozen` opisuje [referencja API](app-api.md).

## Praca w tle i tryb modulacji {#in-the-background}

Tryby tła mają ograniczony dostęp do współdzielonych zasobów. Moduł przestaje z nich korzystać, gdy aktywny widok lub system potrzebuje ich do obsługi radia. Tryb oferowany w **MODULACJA** rejestruje `APP_MODE` i używa kontraktu `gAppMode`. System uruchamia go dla wybranego VFO, a przy zmianie trybu zwalnia związane zasoby.

APRS SQ3A korzysta z osobnego ustawienia częstotliwości dla samodzielnej aplikacji. API `APP_GetAprsFrequency` i `APP_SetAprsFrequency` obsługuje wartość profilu i częstotliwość ręczną. Tryb głównego ekranu nadal używa bieżącego kanału. Zachowanie i profil PL/EU opisuje [instrukcja SQ3A](https://github.com/kosonowski/Open-UV5R-Mini-SQ3A/blob/codex/android-sq3a/docs/SQ3A.md#aprs-dla-polski).

## Przykłady i diagnostyka {#examples}

W kreatorze wybierz przykład z menu **Otwórz**. Projekty katalogowe pokazują rysowanie, tekst, pomiar sygnału, wejście klawiszy, przechowywanie danych i podstawy pracy w tle. Jeśli kompilator wskazuje niezdefiniowany symbol, sprawdź listę eksportowanych funkcji, wersję systemu i `APP_NEEDS`. Gdy moduł zamyka się niespodziewanie, ogranicz czas pojedynczej operacji, sprawdź rozmiar danych i zanotuj wersję systemu oraz modułu. [Pomoc](help.md) opisuje odzyskanie pracy po serii restartów.

## Publikacja modułu {#share-it-and-install-other-peoples}

Udostępnij źródło i manifest wraz z licencją oraz opisem wymaganych zmian sprzętowych. Użytkownik może wskazać repozytorium modułu z katalogu aplikacji. Zgłoszenie do wspólnego katalogu należy złożyć do repozytorium [UV-5R-Mini-Apps](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps). Przygotuj osobne dowody z emulatora i z radiotelefonu, jeśli próba sprzętowa została wykonana.
