/* Open-UV5R-Mini: text drawing. */
#include "ui/helper.h"
#include "driver/gpio.h"
#include "driver/st7735s.h"
#include "board.h"
#include "ui/font.h"
#include "ui/lang.h"
#if !CORE_BUILD
#include "ui/userfont.h"          /* the system font: the core image has the built-in one only */
#endif
#include "app/monitor.h"

static void draw_char(char c, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale, uint8_t width)
{
	/* Boot and system screens use the same Polish glyphs. */
	static const uint8_t polish[][5] = {
		{0x3E,0x09,0x09,0x49,0xBE}, /* Ą */
		{0x78,0x84,0x86,0x85,0x48}, /* Ć */
		{0x3F,0x25,0x25,0x65,0xA1}, /* Ę */
		{0x7F,0x48,0x44,0x40,0x40}, /* Ł */
		{0xFC,0x08,0x12,0x21,0xFC}, /* Ń */
		{0x78,0x84,0x86,0x85,0x78}, /* Ó */
		{0x48,0x94,0x96,0x95,0x68}, /* Ś */
		{0xC4,0xA4,0x96,0x8D,0x84}, /* Ź */
		{0xC4,0xA4,0x95,0x8C,0x84}, /* Ż */
	};
	unsigned letter = (uint8_t)c - 0x80u;
	const uint8_t *local = letter < sizeof polish / sizeof polish[0] ? polish[letter] : 0;
	if (local)
		c = "ACELNOSZZ"[letter];        /* cable text stays ASCII; the pixel capture preserves accents */
	if (c >= 'a' && c <= 'z')
		c -= 'a' - 'A';
	if (c < FONT_FIRST || c > FONT_LAST)
		c = '?';
	const uint8_t *glyph = local ? local : gFont5x7[c - FONT_FIRST];
	uint8_t glyph_w = 5, glyph_h = 8;
#if !CORE_BUILD
	const uint8_t *custom = local ? 0 : UFONT_SysGlyph(c, &glyph_w, &glyph_h);
	if (custom)
		glyph = custom;
#endif
	uint8_t column_scale = scale & UI_SCALE_WIDTH_MASK;
	uint8_t row_scale = scale >> 6;
	row_scale = row_scale ? row_scale + 2u : column_scale;
	bool medium = scale == UI_SCALE_MEDIUM;
	uint8_t height = medium ? 12u : 8u * row_scale;
#if MON_ENABLE
	MON_Char(c, x, y, column_scale ? column_scale : 1u);
#endif

	ST7735S_SetWindow(x, y, width, height);
	for (uint8_t row = 0; row < height; row++) {
		uint8_t gr = medium ? row * 2u / 3u : row / row_scale;
		for (uint8_t col = 0; col < width; col++) {
			uint8_t gc = medium ? col * 3u / 4u : column_scale ? col / column_scale : col * 2u / 3u;
			int on = gc < glyph_w && gr < glyph_h && (glyph[gc] >> gr) & 1;
			ST7735S_PushPixel(on ? fg : bg);
		}
	}
	ST7735S_End();
}

uint8_t UI_PrintString(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
	uint8_t column_scale = scale & UI_SCALE_WIDTH_MASK;
	uint8_t width = scale == UI_SCALE_MEDIUM ? UI_MEDIUM_CELL : column_scale ? 6u * column_scale : 9u;
	str = UI_AppText(str);
	while (*str && x + width <= LCD_WIDTH) {
		draw_char(*str++, x, y, fg, bg, scale, width);
		x += width;
	}
	return x;
}

void UI_DrawIcon(const Icon_t *icon, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg)
{
	uint8_t stride = (uint8_t)((icon->w + 7u) / 8u);

	if (x + icon->w > LCD_WIDTH || y + icon->h > LCD_HEIGHT)
		return;
	ST7735S_SetWindow(x, y, icon->w, icon->h);
	for (uint8_t row = 0; row < icon->h; row++)
		for (uint8_t col = 0; col < icon->w; col++)
			ST7735S_PushPixel((icon->bits[row * stride + col / 8u] >> (7u - col % 8u)) & 1u ? fg : bg);
	ST7735S_End();
}

uint8_t UI_PrintPadded(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t width)
{
	str = UI_AppText(str);
	char p[22];
	uint8_t i = 0;

	for (; i < width && i < sizeof p - 1 && str[i]; i++)
		p[i] = str[i];
	for (; i < width && i < sizeof p - 1; i++)
		p[i] = ' ';
	p[i] = 0;
	return UI_PrintString(p, x, y, fg, bg, 1);
}

char *UI_FormatDec(char *buf, uint32_t value, uint8_t digits)
{
	buf[digits] = 0;
	while (digits--) {
		buf[digits] = '0' + value % 10;
		value /= 10;
	}
	return buf;
}

char *UI_FormatHex(char *buf, uint32_t value, uint8_t digits)
{
	buf[digits] = 0;
	while (digits--) {
		buf[digits] = "0123456789ABCDEF"[value & 15];
		value >>= 4;
	}
	return buf;
}
