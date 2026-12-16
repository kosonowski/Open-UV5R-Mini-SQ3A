/* The radio UI locale and the LCD's one-byte uppercase Polish letters. */
#ifndef UI_LANG_H
#define UI_LANG_H

#include <stdint.h>
#include "ui/app_help_size.h"

#define PL_A "\200"
#define PL_C "\201"
#define PL_E "\202"
#define PL_L "\203"
#define PL_N "\204"
#define PL_O "\205"
#define PL_S "\206"
#define PL_Z_ACUTE "\207"
#define PL_Z_DOT "\210"

const char *UI_Local(const char *text);
const char *UI_AppName(const char *id);
const char *UI_AppShortcutName(const char *id, const char *shortcut);
void UI_UnpackHelp(char *out, const uint8_t *text, const uint8_t (*pairs)[2]);
const char *UI_AppHelp(const char *id, const char *help, char out[UI_APP_HELP_SIZE]);
void UI_AppTextScope(const char *id, uintptr_t base, unsigned size);

#if defined(SPLIT_IMAGE) && SPLIT_IMAGE && !CORE_BUILD
const char *UI_AppText(const char *text);
#else
static inline const char *UI_AppText(const char *text) { return text; }
#endif

#endif
