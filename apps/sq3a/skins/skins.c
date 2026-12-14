#include "app/userapp.h"
#include "theme_rules.h"

#define APP_VERSION "1.1"
#define LIBRARY_KEY 0x314E4B53u  /* SKN1 */
#define SLOT_COUNT 6u
#define NAME_LEN 11u
#define LIST_ROWS 5u

typedef struct {
	const char *pl, *en;
} Label_t;

typedef struct {
	const char *pl, *en;
	uint16_t colors[THEME_COUNT];
} Skin_t;

typedef struct {
	char name[NAME_LEN + 1u];
	uint16_t colors[THEME_COUNT];
} SavedSkin_t;

static const Skin_t presets[] = {
#include "palette.h"
	{ "FABRYCZNE", "FACTORY DEFAULT", {
		THEME_DEFAULT_BG, THEME_DEFAULT_BAR, THEME_DEFAULT_TEXT, THEME_DEFAULT_DIM,
		THEME_DEFAULT_FAINT, THEME_DEFAULT_ACCENT, THEME_DEFAULT_INFO, THEME_DEFAULT_RX,
		THEME_DEFAULT_TX, THEME_DEFAULT_WARN
	} },
};
#define PRESET_COUNT (sizeof presets / sizeof presets[0])

static const Label_t roles[THEME_COUNT] = {
	{ "T\203O", "BACKGROUND" }, { "PASEK", "STATUS BAR" }, { "TEKST", "MAIN TEXT" },
	{ "DRUGI TEKST", "SECONDARY TEXT" }, { "PUSTY MIERNIK", "EMPTY METER" },
	{ "ZAZNACZENIE", "HIGHLIGHT" }, { "OPISY", "LABELS" }, { "ODBI\205R", "RECEIVE" },
	{ "NADAWANIE", "TRANSMIT" }, { "OSTRZE\210ENIE", "WARNING" },
};

static const ThemeFeature_t *theme;
static const StorageFeature_t *store;
static SavedSkin_t library[SLOT_COUNT];
_Static_assert(sizeof(SavedSkin_t) == 32 && sizeof library <= APPDATA_MAX, "skin record must fit app storage");
static uint8_t entries[PRESET_COUNT + SLOT_COUNT];
static unsigned count, selected, role, component, slot;
static uint16_t working[THEME_COUNT], color;
static char name[NAME_LEN + 1u];
static TextEntry_t text;
static bool english, redraw;
static enum { LIBRARY, EDIT, COLOR, SLOTS, NAME } view;
static enum { QUIET, SAVED, UNAVAILABLE, UNREADABLE, RETRY, EMPTY_NAME } message;

static const char *label(const char *pl, const char *en) { return english ? en : pl; }

static unsigned next(unsigned value, unsigned limit, KEY_Code_t key)
{
	return (value + (key == KEY_UP ? limit - 1u : 1u)) % limit;
}

static const uint16_t *palette(unsigned id)
{
	return id < PRESET_COUNT ? presets[id].colors : library[id - PRESET_COUNT].colors;
}

static const char *skin_name(unsigned id)
{
	return id < PRESET_COUNT ? label(presets[id].pl, presets[id].en) : library[id - PRESET_COUNT].name;
}

static bool active(const uint16_t *colors)
{
	for (unsigned i = 0; i < THEME_COUNT; ++i)
		if (theme->get(i) != colors[i])
			return false;
	return true;
}

static void list_entries(void)
{
	count = 0;
	for (unsigned i = 0; i < PRESET_COUNT; ++i)
		entries[count++] = (uint8_t)i;
	for (unsigned i = 0; i < SLOT_COUNT; ++i)
		if (library[i].name[0])
			entries[count++] = (uint8_t)(PRESET_COUNT + i);
}

static void enter(void)
{
	theme = SYS_Feature(SYS_FEATURE_THEME, 1);
	store = SYS_Feature(SYS_FEATURE_STORE, APPDATA_FEATURE_REV);
	if (!store || store->load(LIBRARY_KEY, library, sizeof library) != sizeof library)
		memset(library, 0, sizeof library);
	for (unsigned i = 0; i < SLOT_COUNT; ++i)
		library[i].name[NAME_LEN] = 0;
	list_entries();
	selected = 0;
	if (theme)
		for (unsigned i = 0; i < count; ++i)
			if (active(palette(entries[i]))) {
				selected = i;
				break;
			}
	english = false;
	view = LIBRARY;
	message = QUIET;
	redraw = true;
}

static void start_edit(bool current)
{
	if (!store) {
		message = UNAVAILABLE;
		return;
	}
	unsigned id = entries[selected];
	if (current)
		for (unsigned i = 0; i < THEME_COUNT; ++i)
			working[i] = theme->get(i);
	else
		memcpy(working, palette(id), sizeof working);

	slot = 0;
	if (!current && id >= PRESET_COUNT)
		slot = id - PRESET_COUNT;
	else
		while (slot + 1u < SLOT_COUNT && library[slot].name[0])
			++slot;
	role = 0;
	view = EDIT;
}

static void save_name(void)
{
	unsigned first = 0;
	while (name[first] == ' ')
		++first;
	if (!name[first]) {
		message = EMPTY_NAME;
		TEXT_Start(&text, name, NAME_LEN, TEXT_NAME);
		return;
	}
	SavedSkin_t before = library[slot];
	SavedSkin_t saved = { 0 };
	Put(saved.name, name + first);
	memcpy(saved.colors, working, sizeof saved.colors);
	library[slot] = saved;
	if (store->save(LIBRARY_KEY, library, sizeof library) != sizeof library) {
		library[slot] = before;
		message = RETRY;
		TEXT_Start(&text, name, NAME_LEN, TEXT_NAME);
		return;
	}
	list_entries();
	for (unsigned i = 0; i < count; ++i)
		if (entries[i] == PRESET_COUNT + slot) {
			selected = i;
			break;
		}
	view = LIBRARY;
	message = SAVED;
}

static const uint8_t shifts[] = { 11, 5, 0 }, maxima[] = { 31, 63, 31 };

static void change_component(int delta)
{
	unsigned shift = shifts[component], mask = maxima[component];
	int value = (int)((color >> shift) & mask) + delta;
	if (value < 0)
		value = 0;
	if (value > (int)mask)
		value = (int)mask;
	color = (uint16_t)((color & ~(mask << shift)) | ((unsigned)value << shift));
}

static AppsResult_t key(KEY_Code_t k)
{
	if (!theme)
		return k == KEY_EXIT ? APPS_EXIT : APPS_STAY;
	redraw = true;
	message = QUIET;
	switch (view) {
	case LIBRARY:
		if (k == KEY_UP || k == KEY_DOWN)
			selected = next(selected, count, k);
		else if (k == KEY_3)
			english = !english;
		else if (k == KEY_STAR || k == KEY_0)
			start_edit(k == KEY_0);
		else if (k == KEY_MENU) {
			unsigned id = entries[selected];
			const uint16_t *c = palette(id);
			if (active(c) || (id == PRESET_COUNT - 1u ? theme->reset() : theme->set(c, THEME_COUNT)))
				return APPS_EXIT;
			message = RETRY;
		} else if (k == KEY_EXIT)
			return APPS_EXIT;
		break;
	case EDIT:
		if (k == KEY_UP || k == KEY_DOWN)
			role = next(role, THEME_COUNT, k);
		else if (k == KEY_MENU) {
			color = working[role];
			component = 0;
			view = COLOR;
		} else if (k == KEY_0) {
			if (THEME_ColorsValid(working, THEME_COUNT))
				view = SLOTS;
			else
				message = UNREADABLE;
		} else if (k == KEY_EXIT)
			view = LIBRARY;
		break;
	case COLOR:
		if (k == KEY_4 || k == KEY_6)
			component = next(component, 3, k == KEY_4 ? KEY_UP : KEY_DOWN);
		else if (k == KEY_UP || k == KEY_DOWN)
			change_component(k == KEY_UP ? 1 : -1);
		else if (k == KEY_2 || k == KEY_8)
			change_component(k == KEY_2 ? 8 : -8);
		else if (k == KEY_MENU || k == KEY_EXIT) {
			if (k == KEY_MENU)
				working[role] = color;
			view = EDIT;
		}
		break;
	case SLOTS:
		if (k == KEY_UP || k == KEY_DOWN)
			slot = next(slot, SLOT_COUNT, k);
		else if (k == KEY_MENU) {
			Put(name, library[slot].name);
			TEXT_Start(&text, name, NAME_LEN, TEXT_NAME);
			view = NAME;
		} else if (k == KEY_EXIT)
			view = EDIT;
		break;
	case NAME:
		switch (TEXT_Key(&text, k, gAppsUptimeMs)) {
		case TEXT_DONE: save_name(); break;
		case TEXT_CANCEL: view = SLOTS; break;
		case TEXT_EDITING: break;
		}
		break;
	}
	return APPS_STAY;
}

static void row(unsigned line, const char *name, bool focus, const uint16_t *sample)
{
	uint8_t y = (uint8_t)(13 + 10 * line);
	uint16_t bg = focus ? COLOR_ACCENT : COLOR_BG;
	ST7735S_FillRect(0, y, 128, 10, bg);
	UI_PrintPadded(name, 3, y + 1, COLOR_TEXT, bg, sample ? 18 : 20);
	if (sample) {
		ST7735S_FillRect(113, y + 1, 12, 8, COLOR_TEXT);
		ST7735S_FillRect(114, y + 2, 10, 6, *sample);
	}
}

static unsigned window_first(unsigned item)
{
	return item >= LIST_ROWS ? item - LIST_ROWS + 1u : 0;
}

static void preview(const uint16_t *c, uint8_t y)
{
	ST7735S_FillRect(2, y, 124, 26, c[THEME_BG]);
	ST7735S_FillRect(2, y, 124, 10, c[THEME_BAR]);
	UI_PrintString("VFO A", 5, y + 1, c[THEME_TEXT], c[THEME_BAR], 1);
	UI_PrintString("145.500", 5, y + 14, c[THEME_TEXT], c[THEME_BG], 1);
	UI_PrintString("RX", 64, y + 14, c[THEME_RX], c[THEME_BG], 1);
	UI_PrintString("TX", 85, y + 14, c[THEME_TX], c[THEME_BG], 1);
	UI_PrintString("!", 112, y + 14, c[THEME_WARN], c[THEME_BG], 1);
}

static void footer(const char *first, const char *second)
{
	const char *notice = 0;
	switch (message) {
	case SAVED: notice = label("ZAPISANO SK\205RK\202", "SKIN SAVED"); break;
	case UNAVAILABLE: notice = label("BRAK PAMI\202CI APLIKACJI", "APP STORAGE MISSING"); break;
	case UNREADABLE: notice = label("ZA MA\203Y KONTRAST", "LOW CONTRAST"); break;
	case RETRY: notice = label("ODCZEKAJ I PON\205W", "WAIT AND RETRY"); break;
	case EMPTY_NAME: notice = label("WPISZ NAZW\202", "ENTER A NAME"); break;
	case QUIET: break;
	}
	uint16_t ink = message == SAVED ? COLOR_RX : notice ? COLOR_WARN : COLOR_TEXT;
	Print(8, notice ? notice : first, ink);
	Print(9, second, COLOR_DIM);
}

static void draw_library(void)
{
	char position[8];
	PutInt(Put(PutInt(position, (int)selected + 1), "/"), (int)count);
	Clear(label("SK\205RKI SQ3A", "SQ3A SKINS"), position);
	unsigned first = window_first(selected);
	for (unsigned i = first; i < count && i < first + LIST_ROWS; ++i) {
		unsigned id = entries[i];
		row(i - first, skin_name(id), i == selected, &palette(id)[THEME_ACCENT]);
	}
	preview(palette(entries[selected]), 70);
	footer(label("MENU W\203\200CZ * EDYCJA", "MENU APPLY * EDIT"),
	       label("0 BIE\210\200CA 3 EN EXIT", "0 CURRENT 3 PL EXIT"));
}

static void draw_edit(void)
{
	Clear(label("EDYCJA SK\205RKI", "EDIT SKIN"), "");
	unsigned first = window_first(role);
	for (unsigned i = first; i < THEME_COUNT && i < first + LIST_ROWS; ++i)
		row(i - first, label(roles[i].pl, roles[i].en), i == role, &working[i]);
	preview(working, 70);
	footer(label("MENU KOLOR 0 ZAPISZ", "MENU COLOR 0 SAVE"), label("EXIT ODRZU\201", "EXIT DISCARD"));
}

static void draw_color(void)
{
	static const char *const rgb[] = { "R ", "G ", "B " };
	Clear(label(roles[role].pl, roles[role].en), "RGB");
	for (unsigned i = 0; i < 3; ++i) {
		char value[12];
		char *end = PutInt(Put(value, rgb[i]), (color >> shifts[i]) & maxima[i]);
		PutInt(Put(end, "/"), maxima[i]);
		row(i, value, i == component, 0);
	}
	ST7735S_FillRect(2, 46, 124, 19, COLOR_TEXT);
	ST7735S_FillRect(3, 47, 60, 17, working[role]);
	ST7735S_FillRect(65, 47, 60, 17, color);
	uint16_t sample[THEME_COUNT];
	memcpy(sample, working, sizeof sample);
	sample[role] = color;
	preview(sample, 70);
	footer("4/6 RGB    2/8 +/-8", label("MENU OK EXIT ANULUJ", "MENU OK EXIT CANCEL"));
}

static void draw_slots(void)
{
	Clear(label("ZAPISZ SK\205RK\202", "SAVE SKIN"), "");
	for (unsigned i = 0; i < SLOT_COUNT; ++i) {
		char line[NAME_LEN + 5u];
		Put(Put(PutInt(line, (int)i + 1), "  "),
		    library[i].name[0] ? library[i].name : label("WOLNE", "EMPTY"));
		row(i, line, i == slot, 0);
	}
	footer(label("MENU NAZWA", "MENU NAME"), label("EXIT WR\205\201", "EXIT BACK"));
}

static void draw_name(void)
{
	Clear(label("NAZWA SK\205RKI", "SKIN NAME"), TEXT_ModeName(&text));
	char field[NAME_LEN + 2u];
	TEXT_Line(&text, field, NAME_LEN + 1u);
	Print(2, field, COLOR_TEXT);
	if (library[slot].name[0]) {
		Print(4, label("ZAST\200PI ZAPIS", "REPLACES"), COLOR_DIM);
		Print(5, library[slot].name, COLOR_INFO);
	}
	footer(label("MENU ZAPISZ", "MENU SAVE"), label("* USU\204 # ABC/123", "* ERASE # ABC/123"));
}

static AppsResult_t tick(bool full)
{
	if (!full && !redraw)
		return APPS_STAY;
	redraw = false;
	if (!theme) {
		Clear(label("SK\205RKI SQ3A", "SQ3A SKINS"), "");
		Print(1, label("ZAKTUALIZUJ SYSTEM", "UPDATE THE SYSTEM"), COLOR_WARN);
		return APPS_STAY;
	}
	switch (view) {
	case LIBRARY: draw_library(); break;
	case EDIT: draw_edit(); break;
	case COLOR: draw_color(); break;
	case SLOTS: draw_slots(); break;
	case NAME: draw_name(); break;
	}
	return APPS_STAY;
}

static void leave(void)
{
	if (view == NAME)
		TEXT_End();
}

USER_APP("SKINS", enter, key, tick, leave,
	"UP/DN   KOLOR/COLOR\n"
	"MENU    W\203\200CZ/APPLY\n"
	"*       EDYCJA/EDIT\n"
	"0       ZAPIS/SAVE\n"
	"3       PL/EN\n"
	"EXIT    WR\205\201/BACK");
