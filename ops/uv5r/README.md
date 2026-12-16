# Hosting Open UV-5R Mini na uv5r.sq3a.pl

Publiczna trasa istniejÄ…cego tunelu DELL-SRV2 kieruje do `http://uv5r-web:8080` w sieci Docker `proxy`. Katalog wdroĹĽenia to `/opt/docker/apps/uv5r-sq3a`. Kontener Nginx publikuje wyĹ‚Ä…cznie statycznÄ… stronÄ™. Kompilacja dziaĹ‚a w przeglÄ…darce. Repozytorium i wydania sÄ… w GitHubie.

## WdroĹĽenie kolejnej wersji

Przygotuj kompletnÄ… statycznÄ… stronÄ™ wedĹ‚ug [instrukcji instalatora](../../docs/WEB-FLASHER.md). Skopiuj `robots.txt` i `sitemap.xml` z tego katalogu do kopii dla domeny SQ3A. Zadbaj o pliki wersji firmware, katalog dodatkĂłw, SDK, kompilator WebAssembly i zatwierdzone APK. Zainstaluj sprawdzone artefakty w nowym podkatalogu `releases/` i dopiero wtedy atomowo przeĹ‚Ä…cz symlink `releases/current`. Nginx odczytuje ten katalog przez ten sam wolumen. Przy zmianach konfiguracji sprawdĹş `docker compose config --quiet` i stan usĹ‚ugi. Kontrola gotowoĹ›ci to `/healthz`, a wersjÄ™ pokazuje `/meta.json`.

Przed wdroĹĽeniem sprawdĹş pozycjÄ™ domyĹ›lnÄ… w katalogu wydaĹ„, pobranie moduĹ‚u i kompilatora, dziaĹ‚anie instalatora i programatora oraz PL/EN. Do weryfikacji poĹ‚Ä…czeĹ„ potrzebny jest fizyczny radiotelefon. Zachowaj ostatni dziaĹ‚ajÄ…cy katalog na serwerze i archiwum wydania poza serwerem.

## GitHub Pages i starsze aplikacje

W drzewie publikowanym na `gh-pages` doĹ‚Ä…cz `legacy-redirect.js` **na poczÄ…tku** istniejÄ…cego `theme.js`. Witryna pod nowÄ… domenÄ… korzysta z podstawowego `theme.js`. Przekierowanie w przeglÄ…darce zachowuje Ĺ›cieĹĽkÄ™, parametry i zakĹ‚adkÄ™, a przy braku parametru jÄ™zyka uĹĽywa zapisanego wyboru. Parametr `legacy=1` pozwala otworzyÄ‡ dotychczasowe narzÄ™dzia i wyeksportowaÄ‡ lokalnÄ… listÄ™ kanaĹ‚Ăłw. Publikacja na Pages powinna nadal zawieraÄ‡ kompletne katalogi `versions/`, `downloads/`, `market/`, `apps/`, `sdk/` i `toolchain/`. Starsze APK czytajÄ… te zasoby bezpoĹ›rednio bez podÄ…ĹĽania za przekierowaniami HTTP. Nie konfiguruj domeny niestandardowej GitHub Pages, bo przeniosĹ‚aby rĂłwnieĹĽ te pliki.

## Wycofanie

W razie regresji przeĹ‚Ä…cz `releases/current` z powrotem na poprzedni sprawdzony katalog. JeĹ›li trzeba przywrĂłciÄ‡ stary adres jako gĹ‚Ăłwny, utwĂłrz nowy commit Pages przywracajÄ…cy wczeĹ›niejsze `theme.js`; katalogi danych zostajÄ… na swoich Ĺ›cieĹĽkach. Backup pliku gĹ‚Ăłwnego SQ3A.pl sprzed dodania karty projektu znajduje siÄ™ w `rollback/sq3a-index-before-uv5r.php` na tym samym serwerze. Przywracaj wyĹ‚Ä…cznie kartÄ™ projektu lub sprawdzony plik bez nowszych zmian strony.

Kartę na stronie sq3a.pl utrzymuje [zmiana w szablonie PHP](sq3a-project-card.patch). Karta korzysta ze zdjęcia public/assets/uv5r-radio-sq3a.webp, tego samego pliku co strona projektu. Przed powtórzeniem zmiany porównaj lokalny diff z aktualnym index.php na serwerze i wykonaj php -l.
