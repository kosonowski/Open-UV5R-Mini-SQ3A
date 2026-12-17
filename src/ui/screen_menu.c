/* Open-UV5R-Mini: the menu screen. See ui/screen_menu.h. */
#include "ui/screen_menu.h"
#include "app/monitor.h"
#include "driver/st7735s.h"
#include "ui/helper.h"
#include "ui/theme.h"
#include "ui/status.h"

/* Where the parts of the panel are. ui/screen_menu.h has the layout itself.
 * The screen is not cleared before it is drawn, so between them these parts have to cover every row of the panel.
 * tests/ui_preview.c checks that. */
#define MENU_RULE_Y    98                  /* the line under the list */
#define SUBMENU_RULE_Y 110                 /* eight standard or seven large rows */

#define MENU_GLYPH_W    8u            /* seven pixels and one column of spacing */
#define MENU_GLYPH_H    9u
#define MENU_GLYPH_ASCENT 3u          /* above the body, used for Polish accents */

static void menu_print_large(const char *text, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg)
{
	static const uint8_t glyphs[][MENU_GLYPH_H] = {
#include "ui/menu_glyphs.inc"
	};
	_Static_assert(sizeof glyphs / sizeof glyphs[0] == 36u, "expected digits and uppercase letters");

	for (const char *p = text; *p; p++, x += MENU_GLYPH_W) {
		uint8_t c = (uint8_t)*p;
		unsigned accent = c - 0x80u;
		if (accent < 9u)
			c = "ACELNOSZZ"[accent];
		if (c >= 'a' && c <= 'z')
			c -= 'a' - 'A';
		unsigned index;
		if (c >= '0' && c <= '9')
			index = c - '0';
		else if (c >= 'A' && c <= 'Z')
			index = 10u + c - 'A';
		else {
			char punctuation[2] = { (char)c, 0 };
			ST7735S_FillRect(x, y, MENU_GLYPH_W, 13, bg);
			UI_PrintString(punctuation, x + 1u, y + 5u, fg, bg, 1);
			continue;
		}
#if MON_ENABLE
		MON_Char((char)c, x, y, 1);
#endif
		uint8_t rows[13] = { 0 };
		for (unsigned r = 0; r < sizeof glyphs[0]; r++)
			rows[r + MENU_GLYPH_ASCENT] = glyphs[index][r];
		if (accent == 0u || accent == 2u) {         /* Ą, Ę */
			rows[12] = 0x03u;
		} else if (accent == 3u) {                  /* Ł */
			rows[6] |= 0x08u;
			rows[7] |= 0x30u;
		} else if (accent == 8u) {                  /* Ż */
			rows[1] = 0x08u;
		} else if (accent < 9u) {                   /* Ć, Ń, Ó, Ś, Ź */
			rows[0] = 0x04u;
			rows[1] = 0x08u;
		}

		ST7735S_SetWindow(x, y, MENU_GLYPH_W, sizeof rows);
		for (unsigned r = 0; r < sizeof rows; r++) {
			for (unsigned bit = 0x40u; bit; bit >>= 1)
				ST7735S_PushPixel(rows[r] & bit ? fg : bg);
			ST7735S_PushPixel(bg);
		}
		ST7735S_End();
	}
}

static unsigned text_len(const char *s)
{
	unsigned n = 0;
	while (s && s[n])
		n++;
	return n;
}

/* A 32-bit hash of a text, to tell whether what the app asks for is still what was drawn. hash_add goes on from a hash
 * already begun, which is how two texts are made into one hash.
 * The texts are not kept: .bss is full (the RAM region is 0x14000..0x22000), and the app's own buffer (draw_menu's
 * char b[14]) is overwritten by the next call anyway (2026-12-05). */
static uint32_t hash_add(uint32_t h, const char *s)
{
	for (; s && *s; s++)
		h = h * 31u + (uint8_t)*s;
	return h;
}

static uint32_t hash(const char *s) { return hash_add(0u, s); }

/* Keep the whole counter beside the title, even when the translated section name is long. */
static void menu_title_bar(const UiMenu_t *m, const char *title)
{
	const unsigned title_cells = (UI_BAR_RIGHT_END - 12u - 3u) / 6u;
	unsigned room = title_cells - (2u * UI_MenuDigits(m->number_count ? m->number_count : m->count) + 1u);
	char short_title[15];

	if (!m->corner[0] || text_len(title) <= room) {
		UI_TitleBar(title, 0);
		return;
	}
	for (unsigned i = 0; i + 1u < room; ++i)
		short_title[i] = title[i];
	short_title[room - 1u] = '.';
	short_title[room] = 0;
	UI_TitleBar(short_title, 0);
}

static void menu_navigation_bar(const UiMenu_t *m, const char *title)
{
	unsigned cells = (LCD_WIDTH - 6u) / 6u;
	unsigned right = text_len(m->corner);
	unsigned len = text_len(title);
	char left[21];
	if (!m->root && !m->corner_warn && len + right > cells)
		right = 0;                       /* the title takes priority over an idle counter */
	unsigned room = cells - right;
	unsigned n = len < room ? len : room;
	for (unsigned i = 0; i < n; i++)
		left[i] = title[i];
	if (len > room)
		left[room - 1u] = '.';
	left[n] = 0;
	UI_StatusHide();
	ST7735S_FillRect(0, 0, LCD_WIDTH, UI_BAR_H, COLOR_BAR);
	UI_PrintString(left, 3, 2, COLOR_TEXT, COLOR_BAR, 1);
	if (right)
		UI_PrintString(m->corner, (uint8_t)(LCD_WIDTH - 3u - 6u * right), 2,
		               m->corner_warn ? COLOR_WARN : COLOR_TEXT, COLOR_BAR, 1);
}

/* What was drawn last time. The rows of a page are the section's items starting at top, so the list is drawn again when
 * top moves or the highlight moves. The corner and the value line are drawn again when their text or colour changes. */
static struct {
	bool     ok;                           /* something has been drawn, so there is something to compare with */
	bool     submenu;
	uint8_t  scroll;
	uint32_t value, corner;                /* hash of the value line (the value and its note), hash of the corner */
	uint8_t  top, sel, flags;
	int8_t   cursor;
} s_menu_drawn;
enum { F_WARN = 1, F_EDIT = 2, F_CORNER_WARN = 4, F_DETAIL = 8, F_CORNER = 16, F_SAVED = 32, F_LARGE = 64, F_ROOT = 128 };
#define F_VALUE (F_WARN | F_EDIT | F_SAVED)

/* 20 six-pixel cells leave a four-pixel gutter on each side. */
static void detail_text(const char *text, uint8_t y, unsigned rows, uint16_t color, bool center)
{
	while (rows-- && text && *text) {
		char line[21];
		unsigned n = 0, space = 0;
		while (n < 20u && text[n]) {
			if (text[n] == ' ')
				space = n;
			n++;
		}
		if (text[n] && text[n] != ' ' && space)
			n = space;
		for (unsigned i = 0; i < n; i++)
			line[i] = text[i];
		line[n] = 0;
		UI_PrintString(line, center ? (uint8_t)((128u - 6u * n) / 2u) : 4, y, color, COLOR_BG, 1);
		text += n;
		while (*text == ' ')
			text++;
		y += 9u;
	}
}

static void detail_draw(const UiMenu_t *m, bool full, uint8_t flags)
{
	uint32_t vhash = hash(m->value);
	uint32_t layout = hash_add(hash(m->detail_title), m->description);
	layout = hash_add(hash_add(hash_add(layout, m->detail_keys), m->corner), m->note);
	flags |= F_DETAIL;
	bool all = full || !(s_menu_drawn.flags & F_DETAIL) || layout != s_menu_drawn.corner
	           || ((flags ^ s_menu_drawn.flags) & F_CORNER_WARN);
	if (all) {
		menu_title_bar(m, "MENU V2");
		UI_TitleRight(m->corner, m->corner_warn ? COLOR_WARN : COLOR_DIM);
		ST7735S_FillRect(0, UI_BAR_H, 128, 33 - UI_BAR_H, COLOR_BG);
		detail_text(m->detail_title, 15, 2, COLOR_TEXT, true);
		ST7735S_FillRect(0, 53, 128, 75, COLOR_BG);
		detail_text(m->note, 53, 1, COLOR_DIM, true);
		ST7735S_FillRect(4, 63, 120, 1, COLOR_DIM);
		detail_text(m->description, 67, 5, COLOR_TEXT, false);
		ST7735S_FillRect(4, 115, 120, 1, COLOR_DIM);
		detail_text(m->detail_keys, 119, 1, COLOR_DIM, true);
	}
	if (all || vhash != s_menu_drawn.value || ((flags ^ s_menu_drawn.flags) & F_VALUE)
	    || m->cursor != s_menu_drawn.cursor) {
		const char *value = m->value ? m->value : "";
		unsigned n = text_len(value);
		uint16_t fg = m->warn ? COLOR_TX : COLOR_RX;
		ST7735S_FillRect(0, 33, 128, 20, COLOR_BG);
		if (n <= 20u) {
			uint8_t size = n <= 10u && m->cursor < 0 ? 2 : 1;
			uint8_t cell = (uint8_t)(6u * size), x = (uint8_t)((128u - cell * n) / 2u);
			uint8_t y = size == 2 ? 33 : 37;
			UI_PrintString(value, x, y, fg, COLOR_BG, size);
			if (m->cursor >= 0 && x + cell * m->cursor <= 122)
				ST7735S_FillRect((uint8_t)(x + cell * m->cursor), (uint8_t)(y + 8u * size), (uint8_t)(cell - 1u), 1, COLOR_TEXT);
		} else
			detail_text(value, 34, 2, fg, true);
	}
	s_menu_drawn.ok = true;
	s_menu_drawn.value = vhash;
	s_menu_drawn.corner = layout;
	s_menu_drawn.flags = flags;
	s_menu_drawn.cursor = m->cursor;
}

uint8_t UI_MenuTop(uint8_t sel)
{
	return sel < UI_MENU_ROWS ? 0 : (uint8_t)(sel - UI_MENU_ROWS + 1);
}

void UI_MenuDrawText(const UiMenu_t *m, bool full, bool large, uint8_t scroll_step)
{
	const char *title = m->title ? m->title : "MENU", *value = m->value ? m->value : "", *note = m->note ? m->note : "";
	uint8_t flags = (uint8_t)((m->warn ? F_WARN : 0u) | (m->edit ? F_EDIT : 0u)
	                          | (m->corner_warn ? F_CORNER_WARN : 0u) | (m->corner[0] ? F_CORNER : 0u)
	                          | (m->saved ? F_SAVED : 0u) | (large ? F_LARGE : 0u) | (m->root ? F_ROOT : 0u));
	/* The value line is one part of the panel: the value, and the note under it, so both are hashed together. On the
	 * APPS page every row's value is the word OPEN and the note is that app's version, so the selection can move while
	 * the value stays the same (2026-12-05). */
	uint32_t vhash = hash_add(hash(value), note), chash = hash(m->corner);
	bool all, value_again, corner_again;
	char n[4];
	uint8_t digits = UI_MenuDigits(m->number_count ? m->number_count : m->count);

	if (m->detail_title) {
		detail_draw(m, full, flags);
		return;
	}
	all = full || !s_menu_drawn.ok || (s_menu_drawn.flags & F_DETAIL) || m->submenu != s_menu_drawn.submenu ||
	      ((flags ^ s_menu_drawn.flags) & (F_LARGE | F_ROOT));
	value_again = all || vhash != s_menu_drawn.value || (flags & F_VALUE) != (s_menu_drawn.flags & F_VALUE)
	              || m->cursor != s_menu_drawn.cursor;
	corner_again = all || chash != s_menu_drawn.corner
	               || (flags & F_CORNER_WARN) != (s_menu_drawn.flags & F_CORNER_WARN);

	if (m->root || m->submenu) {
		if (corner_again)
			menu_navigation_bar(m, title);
	} else if (all || ((flags ^ s_menu_drawn.flags) & F_CORNER))
		menu_title_bar(m, title);
	unsigned rows = UI_MenuRows(m, large);
	unsigned step = large ? 14u : 12u;
	uint8_t list_y = m->root || m->submenu ? UI_BAR_H : 13u;
	uint8_t rule_y = m->submenu ? SUBMENU_RULE_Y : MENU_RULE_Y;
	if (all && !m->root) {
		/* Paint only the gaps around the list. Clearing the whole display made page changes flicker. */
		uint8_t end = (uint8_t)(list_y + rows * step);
		if (list_y > UI_BAR_H)
			ST7735S_FillRect(0, UI_BAR_H, LCD_WIDTH, list_y - UI_BAR_H, COLOR_BG);
		ST7735S_FillRect(0, end, LCD_WIDTH, rule_y - end, COLOR_BG);
		ST7735S_FillRect(0, rule_y, LCD_WIDTH, 1, COLOR_DIM);
	}
	if (corner_again && !m->root && !m->submenu)
		UI_TitleRight(m->corner, m->corner_warn ? COLOR_WARN : COLOR_DIM);

	bool list_changed = all || m->top != s_menu_drawn.top;
	for (unsigned r = 0; r < rows; r++) {
		unsigned row = m->top + r;
		if (!list_changed && row != m->sel && row != s_menu_drawn.sel)
			continue;

		const char *name = m->name[r] ? m->name[r] : "";
		unsigned x = m->root ? 16u : m->num[r] ? 10u + digits * 6u : 6u;
		unsigned right = m->right[r] ? 125u - 6u * text_len(m->right[r]) : 128u;
		unsigned len = text_len(name);
		unsigned max = (right - x) / (large ? MENU_GLYPH_W : 6u);
		unsigned scroll = 0;
		bool sel = row == m->sel && row < m->count;
		if (large && sel && len > max) {
			unsigned last = len - max;
			scroll = scroll_step % (last + 4u);
			if (scroll > last)
				scroll = last;
		}
		bool name_only = sel && !list_changed && m->sel == s_menu_drawn.sel;
		if (name_only && scroll == s_menu_drawn.scroll)
			continue;
		if (sel)
			s_menu_drawn.scroll = (uint8_t)scroll;

		uint8_t y = (uint8_t)(list_y + step * r);
		uint8_t meta_y = (uint8_t)(y + (large ? 4u : 2u));
		uint16_t bg = sel ? COLOR_ACCENT : COLOR_BG;
		if (!name_only)
			ST7735S_FillRect(0, y, 128, (uint8_t)(m->root ? step : step - 1u), bg);
		if (all && !m->root)
			ST7735S_FillRect(0, (uint8_t)(y + step - 1u), 128, 1, COLOR_BG);
		if (row >= m->count)
			continue;
		if (!name_only && m->num[r]) {
			unsigned width = m->root ? 1u + (m->num[r] >= 10u) : digits;
			UI_PrintString(UI_FormatDec(n, m->num[r], width), 3, meta_y,
			               sel ? COLOR_TEXT : m->hidden[r] ? COLOR_WARN : m->root ? COLOR_INFO : COLOR_DIM, bg, 1);
		}
		char text[22];
		unsigned j = 0;
		for (; j < max && scroll + j < len; ++j)
			text[j] = name[scroll + j];
		text[j] = 0;
		if (large)
			menu_print_large(text, (uint8_t)x, y, COLOR_TEXT, bg);
		else
			UI_PrintString(text, (uint8_t)x, meta_y, COLOR_TEXT, bg, 1);
		if (!name_only && m->right[r])
			UI_PrintString(m->right[r], (uint8_t)right, meta_y, sel ? COLOR_TEXT : COLOR_DIM, bg, 1);
	}

	/* The value of the selected row, large if it fits, and the note under it */
	if (m->root && value_again) {
		const uint8_t y = UI_BAR_H + 12u * UI_MENU_ROOT_ROWS;
		ST7735S_FillRect(0, y, LCD_WIDTH, LCD_HEIGHT - y, COLOR_BG);
		if (*value)
			UI_PrintPadded(value, 3, y, COLOR_WARN, COLOR_BG, 20);
	} else if (value_again) {
		unsigned len = text_len(value);
		uint16_t fg = m->warn ? COLOR_TX : m->edit ? COLOR_RX : COLOR_WARN;
		/* A ten-character value reaches the icon's column. Keep its extra space even when no icon is shown. */
		uint8_t up = (*note || len == 10u) ? 5u : 0u;
		uint8_t footer = (uint8_t)(rule_y + 1u);
		uint8_t note_y = m->submenu ? 120u : 119u;

		ST7735S_FillRect(0, footer, LCD_WIDTH, LCD_HEIGHT - footer, COLOR_BG);
		if (m->submenu) {
			if (!*note && m->cursor < 0 && len <= 13u) {
				/* Center the letter body, with room for accents above it. */
				uint8_t y = (uint8_t)(footer + (LCD_HEIGHT - footer - MENU_GLYPH_H) / 2u - MENU_GLYPH_ASCENT);
				menu_print_large(value, (uint8_t)((LCD_WIDTH - MENU_GLYPH_W * len) / 2u), y, fg, COLOR_BG);
			} else {
				/* Keep long values above the save icon. Its appearance never moves the value. */
				uint8_t x = (uint8_t)(len < 21u ? (LCD_WIDTH - 6u * len) / 2u : 0u);
				uint8_t y = *note || m->cursor >= 0 || len > 18u ? footer : 115u;
				UI_PrintString(value, x, y, fg, COLOR_BG, 1);
				if (m->cursor >= 0)
					ST7735S_FillRect((uint8_t)(x + 6u * m->cursor), 119u, 5u, 1u, COLOR_TEXT);
			}
		} else if (len <= 10) {
			uint8_t x = (uint8_t)((128 - 12 * len) / 2);
			UI_PrintString(value, x, (uint8_t)(107 - up), fg, COLOR_BG, 2);
			if (m->cursor >= 0)
				ST7735S_FillRect((uint8_t)(x + 12 * m->cursor), 123, 10, 2, COLOR_TEXT);
		} else {
			uint8_t x = (uint8_t)(len < 21 ? (128 - 6 * len) / 2 : 0);
			UI_PrintString(value, x, (uint8_t)(110 - up), fg, COLOR_BG, 1);
			if (m->cursor >= 0)
				ST7735S_FillRect((uint8_t)(x + 6 * m->cursor), 119, 5, 1, COLOR_TEXT);
		}
		if (*note) {
			len = text_len(note);
			if ((m->submenu || m->saved) && len > 19u)
				UI_PrintPadded(note, 0, note_y, COLOR_DIM, COLOR_BG, 19);
			else {
				uint8_t x = len == 19u ? 2u : (uint8_t)(len < 21u ? (128u - 6u * len) / 2u : 0u);
				UI_PrintString(note, x, note_y, COLOR_DIM, COLOR_BG, 1);
			}
		}
		if (m->saved)
			UI_DrawIcon(&ICON_STATUS_SAVE, 118, 119, COLOR_ACCENT, COLOR_BG);
	}

	s_menu_drawn.ok = true;
	s_menu_drawn.submenu = m->submenu;
	s_menu_drawn.value = vhash;
	s_menu_drawn.corner = chash;
	s_menu_drawn.top = m->top;
	s_menu_drawn.sel = m->sel;
	s_menu_drawn.flags = flags;
	s_menu_drawn.cursor = m->cursor;
}

void UI_MenuDraw(const UiMenu_t *m, bool full)
{
	UI_MenuDrawText(m, full, false, 0);
}
