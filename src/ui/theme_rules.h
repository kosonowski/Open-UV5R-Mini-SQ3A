/* The contrast rules shared by the system and the radio skin editor. */
#ifndef UI_THEME_RULES_H
#define UI_THEME_RULES_H

#include "ui/theme.h"

/* one 8-bit channel of an RGB565 color: the LCD's five or six bits with the low ones copied in */
static inline int channel8(uint16_t c, unsigned shift, unsigned bits)
{
	int v = (c >> shift) & (int)((1u << bits) - 1u);
	return (v << (8u - bits)) | (v >> (2u * bits - 8u));
}

/* How far apart two colors are in brightness (0 to 255): the weighted sum of their 8-bit channels (0.299 R, 0.587 G,
 * 0.114 B). Text is read by brightness, not by hue: green on a mint-colored row has a large sum of differences and
 * cannot be read. */
static inline unsigned bright(uint16_t c)
{
	return (unsigned)(299 * channel8(c, 11, 5) + 587 * channel8(c, 5, 6) + 114 * channel8(c, 0, 5)) / 1000u;
}

static inline unsigned brightness_gap(uint16_t a, uint16_t b)
{
	unsigned x = bright(a), y = bright(b);

	return x > y ? x - y : y - x;
}

/* How different two colors are: the sum of their 8-bit red, green and blue differences. A color too close to the
 * background cannot be read (THEME_Set's checks). */
static inline unsigned contrast(uint16_t a, uint16_t b)
{
	int r = channel8(a, 11, 5) - channel8(b, 11, 5);
	int g = channel8(a, 5, 6) - channel8(b, 5, 6);
	int l = channel8(a, 0, 5) - channel8(b, 0, 5);

	if (r < 0)
		r = -r;
	if (g < 0)
		g = -g;
	if (l < 0)
		l = -l;
	return (unsigned)(r + g + l);
}

static inline bool THEME_ColorsValid(const uint16_t *c, unsigned n)
{
	/* what a color may not be: unreadable on the background (BAR has no minimum) */
	static const struct {
		uint8_t  role;
		uint16_t least;
	} needs[] = {
		{ THEME_TEXT, 300 }, { THEME_DIM, 150 }, { THEME_RX, 200 }, { THEME_TX, 200 },
		{ THEME_WARN, 200 }, { THEME_ACCENT, 200 }, { THEME_INFO, 200 },
	};

	if (!c || n != THEME_COUNT)
		return false;
	for (unsigned i = 0; i < sizeof needs / sizeof needs[0]; i++)
		if (contrast(c[needs[i].role], c[THEME_BG]) < needs[i].least)
			return false;
	/* text drawn on a bar or on a selected row (the menu's highlight is ACCENT) */
	if (brightness_gap(c[THEME_TEXT], c[THEME_ACCENT]) < 90 || brightness_gap(c[THEME_TEXT], c[THEME_BAR]) < 100 ||
	    brightness_gap(c[THEME_DIM], c[THEME_BAR]) < 40)
		return false;
	return true;
}

#endif
