# Mapa pamięci flash

Mapa dotyczy układu 4, wprowadzonego w Open UV-5R Mini 1.0.23 i używanego przez SQ3A Edition. Układ 1.0.22 jest dostępny z przełącznika archiwum. Wewnętrzny flash mieści 1 MB, zewnętrzny 2 MB. Adresy w tabelach są adresami pamięci flash.

## Wewnętrzny flash AC695N {#internal-flash-ac695n-1-mb}

Procesor udostępnia aplikację w przestrzeni `0x01E00000 + (adres flash − 0x4000)`. Warianty NRF i NRFB różnią się od `0x7C000`. Wspólne obszary mają te same granice:

| Adres | Rozmiar | Zawartość | Źródło zapisu |
| --- | --- | --- | --- |
| `0x00000`–`0x03FFF` | 16 KB | Pliki rozruchowe układu | Fabryczny obszar |
| `0x04000`–`0x09FFF` | 24 KB | Core, tryb przewodowy i instalator aktualizacji | Pełna aktualizacja przewodowa |
| `0x0A000`–`0x55FFF` | 304 KB | System radia | Przewód lub aktualizacja systemu |
| `0x56000`–`0x6CFFF` | 92 KB | Moduły kompilacji | Przewód lub aplikacje |
| `0x5A000`–`0x5DFFF` | 16 KB | Mały slot uruchomieniowy w obszarze modułów | Uruchomienie modułu |
| `0x6D000`–`0x6DFFF` | 4 KB | Dziennik instalacji | Aktualizacja |
| `0x6E000`–`0x6EFFF` | 4 KB | Sektor rezerwowy do instalacji | Aktualizacja |
| `0x6F000`–`0x7AFFF` | 48 KB | Duży slot uruchomieniowy | Uruchomienie dużego modułu |
| `0x7B000`–`0x7BFFF` | 4 KB | Koniec obrazu fabrycznego | Fabryczny obszar |

:::tab NRF (V0.27)

| Adres | Rozmiar | Zawartość |
| --- | --- | --- |
| `0x7C000`–`0x92FFF` | 92 KB | Fabryczne podpowiedzi głosowe i dźwięki. Obszar chroniony. |
| `0x93000`–`0x93FFF` | 4 KB | Dane egzemplarza. Obszar chroniony. |
| `0x94000`–`0xF9FFF` | 408 KB | Ustawienia układu (`VM`). |
| `0xFA000`–`0xFDFFF` | 16 KB | Slot programu aktualizacji na końcu `VM`. |
| `0xFE000`–`0xFEFFF` | 4 KB | Dane Bluetooth (`BTIF`). |
| `0xFF000`–`0xFFFFF` | 4 KB | `key_mac`. |

:::tab NRFB (V0.04 i V0.05)

| Adres | Rozmiar | Zawartość |
| --- | --- | --- |
| `0x7C000`–`0x94FFF` | 100 KB | Pliki fabryczne i dane egzemplarza. Obszar chroniony. |
| `0x95000`–`0xF8FFF` | 400 KB | Ustawienia układu (`VM`). |
| `0xF9000`–`0xFCFFF` | 16 KB | Slot programu aktualizacji na końcu `VM`. |
| `0xFD000`–`0xFDFFF` | 4 KB | Obszar poza `VM`. |
| `0xFE000`–`0xFEFFF` | 4 KB | Dane Bluetooth (`BTIF`). |
| `0xFF000`–`0xFFFFF` | 4 KB | `key_mac`. |

:::

W obu wariantach chronione obszary fabryczne i kalibracja pozostają poza zapisem SQ3A. Slot programu aktualizacji jest osobnym obszarem używanym przez pełny proces przewodowy.

## Zewnętrzny flash GT25Q16 {#external-spi-nor-gt25q16-2-mb}

| Adres | Rozmiar | Zawartość | Źródło zapisu |
| --- | --- | --- | --- |
| `0x000000`–`0x007FFF` | 32 KB | 999 rekordów kanałów | Radio, CPS, CHIRP i moduły przez API kanałów |
| `0x008000`–`0x009FFF` | 8 KB | VFO i ustawienia radia | Radio, CPS i CHIRP |
| `0x00A000`–`0x00A7FF` | 2 KB | Dane DTMF | Programator |
| `0x00A800`–`0x00AFFF` | 2 KB | Nazwa radia i dane aplikacji | Radio |
| `0x00B000`–`0x00EFFF` | 16 KB | Fabryczne dane lub obszary używane przez rozszerzenia, w tym strefy od `0x00C000` | Według mapy funkcji |
| `0x00F000`–`0x00FFFF` | 4 KB | Kalibracja egzemplarza | Obszar chroniony |
| `0x010000`–`0x0BFFFF` | 704 KB | Fabryczne czcionki i dane | Fabryczny obszar |
| `0x0C0000`–`0x0C7FFF` | 32 KB | Obraz startowy | Strona projektu |
| `0x0C9000`–`0x0FFFFF` | 220 KB | Bufor instalacji aktualizacji systemu | Aktualizacja |
| `0x100000`–`0x1FFFFF` | 1 MB | Do 64 modułów z danymi prywatnymi aplikacji | Strona i moduły |

Bufor instalacji znajduje się poza półką modułów. Aktualny układ zapisują m.in. `src/module/map.h`, `src/store/zones.h` i `src/store/sq3a.c`.

## Zmiany po 1.0.22 {#changes-from-1022}

| Obszar | 1.0.22 | 1.0.23 i nowsze w tym układzie |
| --- | --- | --- |
| System | 204 KB | 304 KB |
| Moduły wewnętrzne | 100 KB | 92 KB |
| Bufor aktualizacji | Wewnętrzny flash, wspólnie z dużym slotem | Zewnętrzny flash |
| Duży slot | 48 KB we wspólnym obszarze | Oddzielne 48 KB |

Przejście między tymi układami wymaga pełnej aktualizacji przewodowej z odpowiednio przygotowanym obrazem.
