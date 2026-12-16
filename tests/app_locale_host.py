#!/usr/bin/env python3
"""Check the LCD locale dispatch without radio hardware."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]
TEST = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "store/sq3a.h"
#include "ui/lang.h"

Sq3aPrefs_t gSq3a;

int main(int argc, char **argv)
{
    static const char help[] = "UP  +\nDOWN  -\nV/M  X\nA/B  /\n*  POINT\nMENU  =\n#  CLEAR\nEXIT  BACK/LEAVE";
    static const char other_help[] = "OTHER HELP";
    static const char skins_help[] = "UP/DN   KOLOR/COLOR\nMENU    W" PL_L PL_A "CZ/APPLY\n*       EDYCJA/EDIT\n"
                                      "0       ZAPIS/SAVE\n3       PL/EN\nEXIT    WR" PL_O PL_C "/BACK";
    static const char firmware_text[] = "MENU START";
    static const char fm_text[] = "SEARCHING...";
    static const char unnamed[] = "(NO NAME)";
    char app_help[UI_APP_HELP_SIZE];
    char user_text[] = "MENU START";

    assert(!strcmp(UI_AppName("CALC"), "CALC"));
    assert(!strcmp(UI_AppShortcutName("RICKROLL", "PLAY"), "PLAY"));
    assert(!strcmp(UI_Local("PROGRAMMING BT"), "PROGRAMMING BT"));
    UI_AppTextScope("CALC", (uintptr_t)firmware_text, sizeof firmware_text);
    assert(UI_AppText(firmware_text) == firmware_text);

    gSq3a.language = 1;
    assert(!strcmp(UI_Local("PROGRAMMING BT"), "PROGRAMOWANIE BT"));
    assert(!strcmp(UI_Local("READING DATA"), "ODCZYT DANYCH"));
    assert(!strcmp(UI_Local("WRITING DATA"), "ZAPIS DANYCH"));
#define LABEL(en, pl) assert(!strcmp(UI_Local(en), pl));
#include "ui/labels_pl.inc"
#undef LABEL
    assert(!strcmp(UI_Local("DEPLETED"), "ROZ" PL_L "ADOW."));
    assert(!strcmp(UI_AppName("CALC"), "KALKULATOR"));
    assert(!strcmp(UI_AppName("SKINS"), "SK" PL_O "RKI SQ3A"));
    assert(!strcmp(UI_AppHelp("SKINS", skins_help, app_help), "UP/DN  KOLOR\nMENU  W" PL_L PL_A "CZ\n*  EDYCJA\n"
                                                    "0  ZAPIS\n3  PL/EN\nEXIT  WR" PL_O PL_C));
    assert(!strcmp(UI_AppShortcutName("RICKROLL", "PLAY"), "ODTW" PL_O "RZ"));
    assert(!strcmp(UI_AppShortcutName("RICKROLL", "OTHER"), "OTHER"));
    assert(!strcmp(UI_AppShortcutName("MY OWN APP", "PLAY"), "PLAY"));
    assert(!strcmp(UI_AppName("OFF"), "OFF"));   /* a custom app name, even if it matches a normal UI label */
    assert(strstr(UI_AppHelp("CALC", help, app_help), "KROPKA"));
    assert(UI_AppHelp("CALC", other_help, app_help) == other_help);
    assert(UI_AppText(user_text) == user_text);
    assert(!strcmp(UI_AppText(firmware_text), "MENU URUCHOM"));
    UI_AppTextScope("FM RADIO", (uintptr_t)fm_text, sizeof fm_text);
    assert(!strcmp(UI_AppText(fm_text), "SZUKANIE..."));
    UI_AppTextScope("FM RADIO", (uintptr_t)unnamed, sizeof unnamed);
    assert(!strcmp(UI_AppText(unnamed), "(BEZ NAZWY)"));

    UI_AppTextScope("MY OWN APP", (uintptr_t)firmware_text, sizeof firmware_text);
    assert(UI_AppText(firmware_text) == firmware_text);
    UI_AppTextScope("SKINS", (uintptr_t)firmware_text, sizeof firmware_text);
    assert(UI_AppText(firmware_text) == firmware_text);  /* the app has its own PL/EN switch */
    UI_AppTextScope(0, 0, 0);
    assert(UI_AppText(firmware_text) == firmware_text);

    assert(argc == 2);
    FILE *catalogue = fopen(argv[1], "rb");
    assert(catalogue);
    char phrase[256];
    while (fgets(phrase, sizeof phrase, catalogue)) {
        char *translated = strchr(phrase, '\t');
        assert(translated);
        *translated++ = 0;
        char *end = strchr(translated, '\n');
        assert(end);
        *end = 0;
        UI_AppTextScope("CALC", (uintptr_t)phrase, (unsigned)strlen(phrase) + 1u);
        assert(!strcmp(UI_AppText(phrase), translated));
    }
    fclose(catalogue);
    return 0;
}
'''


with TemporaryDirectory() as work:
    source = Path(work) / 'test.c'
    exe = Path(work) / 'test-app-locale.exe'
    source.write_text(TEST, encoding='ascii')
    phrases = Path(work) / 'phrases.tsv'
    glyphs = str.maketrans('ĄĆĘŁŃÓŚŹŻ', ''.join(chr(code) for code in range(0x80, 0x89)))
    catalog = ROOT / 'apps/sq3a/localization/phrases-pl.tsv'
    rows = []
    for line in catalog.read_text(encoding='utf-8').splitlines():
        if line and not line.startswith('//'):
            key, value = line.split('\t')
            rows.append(key + '\t' + value.upper().translate(glyphs) + '\n')
    phrases.write_bytes(''.join(rows).encode('latin1'))

    for debugging in (0, 1):
        subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-DSPLIT_IMAGE=1',
                        f'-DDEBUGGING={debugging}', '-Isrc', str(source), 'src/ui/lang.c', '-o', str(exe)],
                       cwd=ROOT, check=True)
        subprocess.run([exe, phrases], check=True)
print('app_locale_host: verified Polish and English, debug labels, app phrases, legacy help and user data')
