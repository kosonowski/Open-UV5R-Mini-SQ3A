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
typedef struct { uint16_t id, pl; } AppPhrase_t;
#include "ui/apps_pl.inc"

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

const char *UI_AppHelp(const char *id, const char *help)
{
	if (!gSq3a.language || !id || !help)
		return help;
	uint32_t key = 2166136261u;
	for (const char *p = help; *p; p++)
		key = (key ^ (uint8_t)*p) * 16777619u;
	for (unsigned i = 0; i < sizeof app_labels / sizeof app_labels[0]; ++i) {
		const AppLocale_t *app = &app_labels[i];
		if (key == app->help_key && text_cmp(id, app->id) == 0)
			return app_locale_text + (app->help_flags & (APP_LOCALE_NATIVE - 1u));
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
	unsigned lo = 0, hi = sizeof app_phrases / sizeof app_phrases[0];
	while (lo < hi) {
		unsigned i = lo + (hi - lo) / 2u;
		int cmp = phrase_key_cmp(text, app_phrase_keys + app_phrases[i].id);
		if (!cmp)
			return app_phrase_text + app_phrases[i].pl;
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

/* Keep the existing English keys as mergeable strings. Store the Polish
 * translations together so their indexes use two bytes instead of pointers. */
#define LABEL_FIELD_(line) label_##line
#define LABEL_FIELD(line) LABEL_FIELD_(line)
typedef struct {
#define LABEL(en, pl) char LABEL_FIELD(__LINE__)[sizeof(pl)];
#include "ui/labels_pl.inc"
#undef LABEL
} LabelTranslations_t;

static const LabelTranslations_t label_translations = {
#define LABEL(en, pl) pl,
#include "ui/labels_pl.inc"
#undef LABEL
};

static const uint16_t label_offsets[] = {
#define LABEL(en, pl) offsetof(LabelTranslations_t, LABEL_FIELD(__LINE__)),
#include "ui/labels_pl.inc"
#undef LABEL
};
#undef LABEL_FIELD
#undef LABEL_FIELD_

static const char *const label_keys[] = {
#define LABEL(en, pl) en,
#include "ui/labels_pl.inc"
#undef LABEL
};

_Static_assert(sizeof label_translations <= UINT16_MAX, "Polish label offsets must fit");

const char *UI_Local(const char *text)
{
	if (!gSq3a.language || !text || !*text)
		return text;
	for (unsigned i = 0; i < sizeof label_keys / sizeof label_keys[0]; i++)
		if (text_cmp(label_keys[i], text) == 0)
			return (const char *)&label_translations + label_offsets[i];
	return text;
}
