"""Polish interface of the desktop flasher. Protocol logs keep their original wording."""
import locale
import os

PL = {
    "Open UV-5R Mini Flasher": "Instalator Open UV-5R Mini",
    "Emulated radio (built in)": "Wbudowany emulator radia",
    "Choose what to flash: stock back, or a firmware file.": "Wybierz przywrócenie oprogramowania fabrycznego lub instalację z pliku.",
    "Browse...": "Przeglądaj…",
    "Stock .ufw (V0.27, V0.04, V0.05)": "Fabryczny .ufw (V0.27, V0.04, V0.05)",
    "All": "Wszystkie",
    "Flash": "Instaluj",
    "Stock (put the original back)": "Przywróć wersję fabryczną",
    "From file:": "Z pliku",
    "Patch or UFW": "Łatka lub UFW",
    "Radio": "Radiotelefon",
    "Refresh": "Odśwież",
    "Loader speed": "Prędkość aktualizacji",
    "(if it fails part-way, pick a lower one: 9600 is slow but safest)": "(jeśli zapis się przerwie, wybierz 9600)",
    "Emulated radio": "Emulator radia",
    "Cut the power during the write at": "Odłącz zasilanie przy",
    "Check": "Kontrola",
    "Detail": "Szczegóły",
    "BAD": "BŁĄD",
    "%s is missing. Make it once: make %s TOOLCHAIN=... (docs/BUILDING.md).": "Brak pliku %s. Wygeneruj go poleceniem make %s TOOLCHAIN=... (docs/BUILDING.md).",
    "Pick a firmware file, or choose Stock.": "Wybierz plik firmware lub przywrócenie wersji fabrycznej.",
    "Firmware": "Oprogramowanie radia",
    "Checks FAILED: this image will not be flashed.": "Kontrola wykryła błąd. Instalacja tego obrazu jest zablokowana.",
    "All checks passed for %s.": "Plik %s przeszedł wszystkie kontrole.",
    "Emulated radio created with the stock file in its flash: %s.": "Emulator uruchomiono z fabrycznym plikiem radia %s.",
    "Stopped.": "Przerwano.",
    "Error: %s": "Błąd: %s",
    "Not recoverable over the cable": "Brak gwarancji odzyskania radia przez przewód",
    "Continue anyway?": "Czy kontynuować mimo ryzyka?",
    "Flash a real radio": "Instalacja na podłączonym radiu",
    "Port": "Port",
    "Byte log: %s": "Zapis transmisji: %s",
    "Finished: ": "Ukończono: ",
    "Not finished: ": "Nie ukończono: ",
    "Emulated radio boot check: %s%s": "Kontrola rozruchu emulatora: %s%s",
    "FAILED (%s)": "BŁĄD (%s)",
    "Check image": "Sprawdź plik",
    "Stop": "Zatrzymaj",
    "Emu: boot check": "Emulator: rozruch",
    "Emu: back to stock": "Emulator: przywróć fabryczne",
    "rescue": "UWAGA: trybu aktualizacji przez przewód dla tego obrazu nie potwierdzono na radiu. Jeżeli tryb zawiedzie, ponowna instalacja przez ten przewód będzie niemożliwa. Odzyskanie radia wymaga otwarcia obudowy, przylutowania przewodów do pól G, M i P, użycia trybu ratunkowego USB w ROM, nadajnika kluczy (ESP32 z tools/jl_usbkey) oraz wcześniej wykonanej pełnej kopii pamięci flash radia (docs/TESTING.md, plan 1.8). Kontynuuj wyłącznie, jeśli masz te środki.",
    "confirm": "Zainstalować „%s” na radiu podłączonym do portu %s?\n\nNaładuj akumulator. Wyłącz radio, przytrzymaj PTT-A i =, włącz je i zwolnij klawisze po komunikacie UPDATE... Następnie wybierz Tak. Pozostaw przewód podłączony aż do ponownego uruchomienia radia.",
}


def translator(language=None):
    if language is None:
        system = (os.environ.get('LC_ALL') or os.environ.get('LC_MESSAGES') or os.environ.get('LANG')
                  or locale.getlocale()[0] or '')
        language = 'pl' if system.lower().startswith(('pl', 'polish')) else 'en'

    def tr(key, english=None):
        fallback = key if english is None else english
        return PL.get(key, fallback) if language == 'pl' else fallback

    return tr
