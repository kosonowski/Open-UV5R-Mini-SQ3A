/* Menu v2 on the 128x128 LCD: up to five lines of 20 characters per description.
 * Polish letters use the LCD's one-byte glyphs from ui/lang.h. */
enum { HELP_WATCH_0 = M_COUNT, HELP_SCAN_0 = HELP_WATCH_0 + 4,
       HELP_SAVE_0 = HELP_SCAN_0 + 3, HELP_TOTAL = HELP_SAVE_0 + 4 };

#include "ui/menu_help_data.inc"

/* Dictionary bytes above the LCD glyphs or below space expand to pairs of earlier symbols. */
static char *menu_help_char(char *out, uint8_t c)
{
	while (c >= MENU_HELP_TOKEN_BASE || c < MENU_HELP_LOW_TOKEN_END) {
		unsigned index = c < MENU_HELP_LOW_TOKEN_END ? 255u + c - MENU_HELP_TOKEN_BASE : c - MENU_HELP_TOKEN_BASE;
		const uint8_t *pair = menu_help_pairs[index];
		out = menu_help_char(out, pair[0]);
		c = pair[1];
	}
	*out++ = (char)c;
	return out;
}

static const char *menu_help_item(unsigned id, char *out)
{
	uint16_t offset = menu_help_offsets[id];
	if (!offset)
		return 0;
	const uint8_t *text = menu_help_text + offset - 1u;
	if (gSq3a.language)
		while (*text++)
			;
	char *end = out;
	while (*text)
		end = menu_help_char(end, *text++);
	*end = 0;
	return out;
}
