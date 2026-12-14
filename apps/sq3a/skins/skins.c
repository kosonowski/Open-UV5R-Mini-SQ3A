#include "app/userapp.h"

#define APP_VERSION "1.0"

typedef struct {
	const char *pl, *en;
	uint16_t colors[THEME_COUNT];
} Skin_t;

static const Skin_t skins[] = {
#include "palette.h"
	{ "FABRYCZNE", "FACTORY DEFAULT", {
		THEME_DEFAULT_BG, THEME_DEFAULT_BAR, THEME_DEFAULT_TEXT, THEME_DEFAULT_DIM,
		THEME_DEFAULT_FAINT, THEME_DEFAULT_ACCENT, THEME_DEFAULT_INFO, THEME_DEFAULT_RX,
		THEME_DEFAULT_TX, THEME_DEFAULT_WARN
	} },
};
#define SKIN_COUNT (sizeof skins / sizeof skins[0])
_Static_assert(SKIN_COUNT <= 6, "the preview starts after the sixth row");

static const ThemeFeature_t *theme;
static unsigned selected;
static bool english, redraw, refused;

static const char *label(const char *pl, const char *en) { return english ? en : pl; }

static bool active(unsigned index)
{
	for (unsigned i = 0; i < THEME_COUNT; ++i)
		if (theme->get(i) != skins[index].colors[i])
			return false;
	return true;
}

static void enter(void)
{
	theme = SYS_Feature(SYS_FEATURE_THEME, 1);
	selected = 0;
	if (theme)
		for (unsigned i = 0; i < SKIN_COUNT; ++i)
			if (active(i)) {
				selected = i;
				break;
			}
	refused = english = false;
	redraw = true;
}

static AppsResult_t key(KEY_Code_t key)
{
	if (key == KEY_EXIT)
		return APPS_EXIT;
	if (!theme)
		return APPS_STAY;
	if (key == KEY_UP)
		selected = (selected + SKIN_COUNT - 1) % SKIN_COUNT;
	else if (key == KEY_DOWN)
		selected = (selected + 1) % SKIN_COUNT;
	else if (key == KEY_3)
		english = !english;
	else if (key == KEY_MENU) {
		if (active(selected) || (selected == SKIN_COUNT - 1 ? theme->reset() :
		    theme->set(skins[selected].colors, THEME_COUNT)))
			return APPS_EXIT;
		refused = redraw = true;
		return APPS_STAY;
	} else
		return APPS_STAY;
	refused = false;
	redraw = true;
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	if (!full && !redraw)
		return APPS_STAY;
	redraw = false;
	Clear(label("SK\205RKI SQ3A", "SQ3A SKINS"), english ? "EN" : "PL");
	if (!theme) {
		Print(1, label("ZAKTUALIZUJ SYSTEM", "UPDATE THE SYSTEM"), COLOR_WARN);
		return APPS_STAY;
	}
	for (unsigned i = 0; i < SKIN_COUNT; ++i) {
		const Skin_t *skin = &skins[i];
		uint8_t y = (uint8_t)(13 + 10 * i);
		uint16_t bg = i == selected ? COLOR_ACCENT : COLOR_BG;
		ST7735S_FillRect(0, y, 128, 10, bg);
		UI_PrintPadded(label(skin->pl, skin->en), 3, y + 1, COLOR_TEXT, bg, 18);
		ST7735S_FillRect(113, y + 1, 12, 8, skin->colors[THEME_ACCENT]);
	}
	const uint16_t *c = skins[selected].colors;
	ST7735S_FillRect(2, 77, 124, 26, c[THEME_BG]);
	ST7735S_FillRect(2, 77, 124, 10, c[THEME_BAR]);
	UI_PrintString("VFO A", 5, 78, c[THEME_TEXT], c[THEME_BAR], 1);
	UI_PrintString("145.500", 5, 91, c[THEME_TEXT], c[THEME_BG], 1);
	UI_PrintString("RX", 64, 91, c[THEME_RX], c[THEME_BG], 1);
	UI_PrintString("TX", 85, 91, c[THEME_TX], c[THEME_BG], 1);
	UI_PrintString("!", 112, 91, c[THEME_WARN], c[THEME_BG], 1);
	Print(8, refused ? label("SPR\205BUJ PONOWNIE", "TRY AGAIN") : label("MENU ZASTOSUJ", "MENU APPLY"),
	      refused ? COLOR_WARN : COLOR_TEXT);
	Print(9, label("3 EN        EXIT WR\205\201", "3 PL        EXIT BACK"), COLOR_DIM);
	return APPS_STAY;
}

static void leave(void) {}

USER_APP("SKINS", enter, key, tick, leave,
	"UP/DN   PALETTE\n"
	"MENU    APPLY\n"
	"3       PL/EN\n"
	"EXIT    BACK");
