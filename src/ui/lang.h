/* The radio UI locale and the LCD's one-byte uppercase Polish letters. */
#ifndef UI_LANG_H
#define UI_LANG_H

#include <stdbool.h>
#include <stdint.h>

#define PL_A "\200"
#define PL_C "\201"
#define PL_E "\202"
#define PL_L "\203"
#define PL_N "\204"
#define PL_O "\205"
#define PL_S "\206"
#define PL_Z_ACUTE "\207"
#define PL_Z_DOT "\210"

extern uint8_t gUiLanguage;              /* 0 English, 1 Polish */
const char *UI_Local(const char *text);
void        UI_LanguageLoad(void);
bool        UI_LanguageSave(void);

#endif
