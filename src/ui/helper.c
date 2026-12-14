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

static void draw_char(char c, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
#if !CORE_BUILD
	/* One LCD cell per letter, including when a custom ASCII system font is installed. */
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
#endif
	if (c >= 'a' && c <= 'z')
		c -= 'a' - 'A';
	if (c < FONT_FIRST || c > FONT_LAST)
		c = '?';
#if !CORE_BUILD
	uint8_t  sw, sh;
	const uint8_t *sg = local ? 0 : UFONT_SysGlyph(c, &sw, &sh);
	const uint8_t *glyph = local ? local : gFont5x7[c - FONT_FIRST];
#else
	const uint8_t *glyph = gFont5x7[c - FONT_FIRST];
#endif
#if MON_ENABLE
	MON_Char(c, x, y, scale);            /* what the screen says, for the PC (!screen) */
#endif

#if !CORE_BUILD
	/* The system font puts its glyph in the top left of the same 6 x 8 cell: the columns and rows it does not cover
	 * are background, and each of its pixels is scale x scale, as the built-in font's are. */
	if (sg) {
		ST7735S_SetWindow(x, y, 6 * scale, 8 * scale);
		for (uint8_t row = 0; row < 8 * scale; row++) {
			for (uint8_t col = 0; col < 6 * scale; col++) {
				uint8_t gc = col / scale, gr = row / scale;
				int on = gc < sw && gr < sh && (sg[gc] >> gr) & 1;
				ST7735S_PushPixel(on ? fg : bg);
			}
		}
		ST7735S_End();
		return;
	}
#endif

	/* 6 columns (5 + 1 spacing) by 8 rows, row-major as the panel expects */
	ST7735S_SetWindow(x, y, 6 * scale, 8 * scale);
	for (uint8_t row = 0; row < 8 * scale; row++) {
		for (uint8_t col = 0; col < 6 * scale; col++) {
			uint8_t gc = col / scale, gr = row / scale;
			int on = gc < 5 && (glyph[gc] >> gr) & 1;
			ST7735S_PushPixel(on ? fg : bg);
		}
	}
	ST7735S_End();
}

uint8_t UI_PrintString(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
	str = UI_AppText(str);
	while (*str && x + 6 * scale <= LCD_WIDTH) {
		draw_char(*str++, x, y, fg, bg, scale);
		x += 6 * scale;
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
