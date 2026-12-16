/* The Polish LCD catalog. The menu and remote protocol retain their existing English setting identifiers. */
#include <stdbool.h>
#include <stddef.h>
#include "ui/lang.h"
#include "store/sq3a.h"

typedef struct {
	const char *id;
	uint32_t help_key;
	uint16_t title, help_flags;
} AppLocale_t;
#define APP_LOCALE_NATIVE 0x8000u
typedef struct { const char *id, *key, *title; } AppShortcut_t;
#include "ui/apps_pl.inc"

static unsigned packed_offset(const uint8_t *table, unsigned bit, unsigned width)
{
	const uint8_t *p = table + (bit >> 3);
	uint32_t packed = p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16;
	return (packed >> (bit & 7u)) & ((1u << width) - 1u);
}

static int text_cmp(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return (unsigned char)*a - (unsigned char)*b;
}

static const AppLocale_t *app_locale(const char *id)
{
	if (!id)
		return 0;
	for (unsigned i = 0; i < sizeof app_labels / sizeof app_labels[0]; i++)
		if (text_cmp(id, app_labels[i].id) == 0)
			return &app_labels[i];
	return 0;
}

const char *UI_AppName(const char *id)
{
	const AppLocale_t *app = gSq3a.language ? app_locale(id) : 0;
	return app ? app_locale_text + app->title : id;
}

const char *UI_AppShortcutName(const char *id, const char *shortcut)
{
	if (gSq3a.language)
		for (unsigned i = 0; i < sizeof app_shortcuts / sizeof app_shortcuts[0]; i++)
			if (text_cmp(id, app_shortcuts[i].id) == 0 && text_cmp(shortcut, app_shortcuts[i].key) == 0)
				return app_shortcuts[i].title;
	return shortcut;
}

/* The help tables use control bytes, the bytes above the LCD glyphs and lowercase ASCII as pair tokens. */
static char *help_char(char *out, uint8_t code, const uint8_t (*pairs)[2])
{
	for (;;) {
		unsigned i;
		if (code >= 0x89u)
			i = code - 0x89u;
		else if (code < 0x20u)
			i = 118u + code;
		else if (code >= 0x61u && code < 0x7eu)
			i = 150u + code - 0x61u;
		else
			break;
		out = help_char(out, pairs[i][0], pairs);
		code = pairs[i][1];
	}
	*out++ = code == 0x7fu ? '\n' : (char)code;
	return out;
}

void UI_UnpackHelp(char *out, const uint8_t *text, const uint8_t (*pairs)[2])
{
	while (*text)
		out = help_char(out, *text++, pairs);
	*out = 0;
}

const char *UI_AppHelp(const char *id, const char *help, char out[UI_APP_HELP_SIZE])
{
	if (!gSq3a.language || !id || !help)
		return help;
	uint32_t key = 2166136261u;
	for (const char *p = help; *p; p++)
		key = (key ^ (uint8_t)*p) * 16777619u;
	for (unsigned i = 0; i < sizeof app_labels / sizeof app_labels[0]; ++i) {
		const AppLocale_t *app = &app_labels[i];
		if (key == app->help_key && text_cmp(id, app->id) == 0) {
			const uint8_t *text = app_help_text + (app->help_flags & (APP_LOCALE_NATIVE - 1u));
			UI_UnpackHelp(out, text, app_help_pairs);
			return out;
		}
	}
	return help;
}

#if defined(SPLIT_IMAGE) && SPLIT_IMAGE && !CORE_BUILD
static uintptr_t s_app_start, s_app_end;

static int phrase_key_char(const char **text, uint8_t code)
{
	if (code >= 0x20u && code < 0x80u)
		return (uint8_t)*(*text)++ - code;
	/* Printable ASCII stays literal. Dictionary tokens use 0x80..0xff, then 0x01..0x1f. */
	const uint8_t *pair = app_phrase_pairs[code < 0x20u ? 127u + code : code - 128u];
	int cmp = phrase_key_char(text, pair[0]);
	return cmp ? cmp : phrase_key_char(text, pair[1]);
}

static int phrase_key_cmp(const char *text, const uint8_t *key)
{
	while (*key) {
		int cmp = phrase_key_char(&text, *key++);
		if (cmp)
			return cmp;
	}
	return (uint8_t)*text;
}

void UI_AppTextScope(const char *id, uintptr_t base, unsigned size)
{
	const AppLocale_t *app = app_locale(id);
	s_app_start = app && !(app->help_flags & APP_LOCALE_NATIVE) ? base : 0;
	s_app_end = s_app_start ? base + size : 0;
}

const char *UI_AppText(const char *text)
{
	uintptr_t p = (uintptr_t)text;
	/* Only literals in a known running module. User content and formatted buffers are outside this image. */
	if (!gSq3a.language || p < s_app_start || p >= s_app_end || !*text)
		return text;
	unsigned lo = 0, hi = APP_PHRASE_COUNT;
	while (lo < hi) {
		unsigned i = lo + (hi - lo) / 2u;
		unsigned block = i / APP_PHRASE_BLOCK_SIZE;
		const uint8_t *key = app_phrase_keys + packed_offset(app_phrase_key_blocks, block * APP_PHRASE_KEY_BITS, APP_PHRASE_KEY_BITS);
		/* Scan at most one block of short encoded keys instead of storing an offset for each one. */
		for (unsigned skip = i % APP_PHRASE_BLOCK_SIZE; skip; skip--)
			while (*key++) {}
		int cmp = phrase_key_cmp(text, key);
		if (!cmp)
			return app_phrase_text + packed_offset(app_phrase_text_offsets, i * APP_PHRASE_TEXT_BITS, APP_PHRASE_TEXT_BITS);
		if (cmp < 0)
			hi = i;
		else
			lo = i + 1u;
	}
	const char *title = UI_AppName(text);
	return title == text ? UI_Local(text) : title;
}
#else
void UI_AppTextScope(const char *id, uintptr_t base, unsigned size) { (void)id; (void)base; (void)size; }
#endif

/* English keys remain mergeable strings. The Polish pool uses packed offsets. */
#include "ui/labels_pl_data.inc"

static const char *const label_keys[] = {
#define LABEL(en, pl) en,
#include "ui/labels_pl.inc"
#undef LABEL
};

_Static_assert(LABEL_OFFSET_COUNT == sizeof label_keys / sizeof label_keys[0],
               "LCD keys and translations must stay in sync");

const char *UI_Local(const char *text)
{
	if (!gSq3a.language || !text || !*text)
		return text;
	for (unsigned i = 0; i < sizeof label_keys / sizeof label_keys[0]; i++)
		if (text_cmp(label_keys[i], text) == 0)
			return label_translations + packed_offset(label_offsets, i * LABEL_OFFSET_BITS, LABEL_OFFSET_BITS);
	return text;
}
