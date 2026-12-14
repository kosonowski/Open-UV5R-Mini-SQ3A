# Audyt języka polskiego w SQ3A Edition

## Zakres

| Obszar | Wynik |
| --- | --- |
| Katalog Apps | Polskie nazwy i opisy dla 50 pozycji z katalogu wersji `feb3594`. Opcje, kategorie i statusy instalacji korzystają z lokalizacji strony. Zewnętrzne źródła dodane przez użytkownika mogą mieć własne opisy. |
| Dodatkowe moduły na LCD | Polskie nazwy i instrukcje klawiszy dla 50 modułów z tej wersji katalogu. Firmware tłumaczy też rozpoznane stałe etykiety wyświetlane przez moduły. |
| Moduły dołączane do firmware | Katalog obejmuje również Radio FM, Pogodę, Ostatnio odebrane, Dane systemu i Menedżer zadań. |
| APRS SQ3A 1.7 | Ekrany listy stacji, wiadomości i ustawień rozdzielają etykiety interfejsu od wartości. Znaki stacji, pakiety i odpowiedzi protokołu zachowują swój zapis. |
| SQ3A Radio na Androida | Sprawdzenie wykazało zgodność zestawów 96 kluczy w polskich i angielskich zasobach aplikacji. Podgląd LCD i wartości ustawień pochodzą z podłączonego firmware. |

W radiu wybierz **MENU → SYSTEM → LANGUAGE → POLSKI**. Przytrzymanie przycisku latarki podczas pracy modułu wyświetla pomoc klawiszy. Firmware dopasowuje pomoc do oryginalnego tekstu modułu. Gdy wersja aplikacji ma inną instrukcję, widoczna pozostaje jej własna pomoc, z właściwymi dla niej skrótami.

Część tekstów w niezależnych modułach nadal jest angielska. Dotyczy to zwłaszcza wierszy składanych w trakcie pracy, np. dopisku `AGO` w szczegółach stacji APRS. Takie miejsca wymagają zmian w poszczególnych modułach. Tłumaczenie stałych etykiet na LCD obejmuje literały zapisane w kodzie rozpoznanej aplikacji. Odebrane wiadomości, znaki wywoławcze, nazwy własne i zapisane przez użytkownika nazwy kanałów wyświetlają się w oryginalnej formie. Katalog web może pokazywać oryginalne zrzuty ekranów z angielskimi napisami.

## Weryfikacja

- `make check` weryfikuje katalog LCD, przełączanie języka, dopasowanie pomocy do wersji oraz zachowanie treści użytkownika.
- `node tests/oldapps_emu.mjs --polish` sprawdza ekran Kalkulatora i Minutnika oraz ich pomoc. `node tests/oldapps_emu.mjs` otwiera dodatkowe moduły w emulatorze i sprawdza zamknięcie ich przez EXIT.
- `node tests/aprs_freq_emu.mjs` sprawdza moduł APRS z katalogu strony, także etykiety **NASŁUCH** i **SYMBOL**. Próby na fizycznym radiu są w [planie testów](../testing.md#sq3a-edition).

Teksty LCD są w `apps/sq3a/localization`. Polecenie `python tools/mkapplocale.py` odświeża `src/ui/apps_pl.inc`. Pochodzenie dodatkowych modułów i warunki udostępniania opisuje [UV-5R-Mini-Apps](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps/tree/feb35944acd9829b64df3518bbebba12ce153145). Kopia licencji jest obok katalogu tłumaczeń.
