/* Open-UV5R-Mini: the key help as a table (ui/screen_help.h). */
#include <stdbool.h>
#include "ui/screen_help.h"
#include "driver/st7735s.h"
#include "ui/helper.h"
#include "ui/lang.h"
#include "ui/status.h"
#include "ui/theme.h"

#define KEY_COLS  9u                /* characters of the keys column */
#define ACT_COLS  11u               /* ... and of what they do */
#define NOTE_COLS 20u
#define ACT_X     60u
#define ROW_Y     13u
#define ROW_H     11u

static const char *const KEY_WORDS[] = { "MENU", "EXIT", "UP", "DN", "DOWN", "UP/DN", "UP/DOWN", "LAMP", "PTT", "HOLD",
                                         "TAP", "F", "A/B", "V/M", "X2", "2X", "LATARKA", "D" PL_L "." };

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

/* is s[0..n) the name of a key */
static bool key_word(const char *s, unsigned n)
{
	if (n == 1u && (is_digit(s[0]) || s[0] == '*' || s[0] == '#' || s[0] == '='))
		return true;
	if (n == 3u && is_digit(s[0]) && s[1] == '-' && is_digit(s[2]))
		return true;
	for (unsigned i = 0; i < sizeof KEY_WORDS / sizeof *KEY_WORDS; i++) {
		const char *w = KEY_WORDS[i];
		unsigned k = 0;

		while (k < n && w[k] && w[k] == s[k])
			k++;
		if (k == n && !w[k])
			return true;
	}
	return false;
}

/* How much of the line s[0..n) is key names (to the end of the last one). 0: a note. Two spaces or more after a key
 * name end the keys: what follows is the action even if it begins like one ("1 7     SCAN STEP", "#  F ON/OFF"). */
static unsigned keys_in(const char *s, unsigned n)
{
	unsigned i = 0, end = 0;

	while (i < n) {
		unsigned j = i;

		while (j < n && s[j] != ' ')
			j++;
		if (!key_word(s + i, j - i))
			break;
		end = j;
		for (i = j; i < n && s[i] == ' ';)
			i++;
		if (i - j >= 2u)
			break;
	}
	return end;
}

/* The next row's worth of s[*at..n), at most `cols` characters, split at a space where there is one. */
static unsigned take(const char *s, unsigned n, unsigned *at, unsigned cols, char *out)
{
	unsigned i = *at, len, cut;

	while (i < n && s[i] == ' ')
		i++;
	len = n - i;
	if (len > cols) {
		for (cut = cols; cut && s[i + cut] != ' ';)
			cut--;
		len = cut ? cut : cols;
	}
	*at = i + len;
	while (len && s[i + len - 1u] == ' ')
		len--;
	for (unsigned k = 0; k < len; k++)
		out[k] = s[i + k];
	out[len] = 0;
	return len;
}

static bool left(const char *s, unsigned n, unsigned at)
{
	while (at < n)
		if (s[at++] != ' ')
			return true;
	return false;
}

static void table(const char *p, unsigned top, uint16_t *row)
{
	bool note = true;               /* what an indented line continues */

	while (p && *p) {
		unsigned n = 0, k, kat = 0, aat = 0;
		bool first = true, indented = *p == ' ';

		while (p[n] && p[n] != '\n')
			n++;
		k = indented ? 0u : keys_in(p, n);
		if (!indented)
			note = !k;
		/* A line of key names alone is a heading without a key column. */
		if (k && !left(p, n, k)) {
			note = true;
			k = 0;
		}
		const char *act = p + k;
		unsigned an = n - k;
		while (n && (first || left(p, k, kat) || left(act, an, aat))) {
			bool on = *row >= top && *row < top + UI_HELP_ROWS;
			uint8_t y = (uint8_t)(ROW_Y + (*row - top) * ROW_H);
			char b[NOTE_COLS + 1u];

			if (note) {
				take(p, n, &aat, NOTE_COLS, b);
				if (on)
					UI_PrintString(b, 2, (uint8_t)(y + 2), COLOR_DIM, COLOR_BG, 1);
			} else {
				bool key = take(p, k, &kat, KEY_COLS, b) != 0;

				if (on) {
					if (first)
						ST7735S_FillRect(0, y, 124, 1, COLOR_FAINT);
					if (key)
						UI_PrintString(b, 2, (uint8_t)(y + 2), COLOR_INFO, COLOR_BG, 1);
					ST7735S_FillRect(ACT_X - 3, y, 1, ROW_H, COLOR_FAINT);
				}
				take(act, an, &aat, ACT_COLS, b);
				if (on)
					UI_PrintString(b, ACT_X, (uint8_t)(y + 2), COLOR_TEXT, COLOR_BG, 1);
			}
			(*row)++;
			first = false;
		}
		p += n;
		if (*p)
			p++;
	}
}

static uint16_t s_top, s_rows;

void UI_HelpBegin(const char *title, unsigned top)
{
	s_top = top;
	s_rows = 0;
	ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
#if defined(SPLIT_IMAGE) && SPLIT_IMAGE && !CORE_BUILD
	UI_TitleBar(UI_Local("HELP"), title);
#else
	UI_TitleBar(UI_Local("KEYS"), title);
#endif
}

void UI_HelpAdd(const char *text) { table(text, s_top, &s_rows); }

void UI_HelpShortcut(const char *key, const char *action)
{
	uint16_t row = s_rows++;
	if (row < s_top || row >= s_top + UI_HELP_ROWS)
		return;
	char label[ACT_COLS + 1u];
	unsigned n = 0;
	while (n < ACT_COLS && action[n]) {
		label[n] = action[n];
		n++;
	}
	if (n == ACT_COLS && action[n])
		label[n - 1u] = '.';
	label[n] = 0;

	uint8_t y = (uint8_t)(ROW_Y + (row - s_top) * ROW_H);
	ST7735S_FillRect(0, y, 124, 1, COLOR_FAINT);
	ST7735S_FillRect(ACT_X - 3, y, 1, ROW_H, COLOR_FAINT);
	UI_PrintString(key, 2, (uint8_t)(y + 2), COLOR_INFO, COLOR_BG, 1);
	UI_PrintString(label, ACT_X, (uint8_t)(y + 2), COLOR_TEXT, COLOR_BG, 1);
}

unsigned UI_HelpEnd(const char *hint)
{
	unsigned pages = (s_rows + UI_HELP_ROWS - 1u) / UI_HELP_ROWS;
	if (pages > 1u) {
		unsigned all = UI_HELP_ROWS * ROW_H, page = s_top / UI_HELP_ROWS;
		unsigned start = all * page / pages, end = all * (page + 1u) / pages;
		char counter[8];
		uint8_t digits = pages >= 100u ? 3u : pages >= 10u ? 2u : 1u;

		ST7735S_FillRect(126, ROW_Y, 2, (uint8_t)all, COLOR_FAINT);
		ST7735S_FillRect(126, (uint8_t)(ROW_Y + start), 2, (uint8_t)(end - start), COLOR_ACCENT);
		UI_FormatDec(counter, page + 1u, digits);
		counter[digits] = '/';
		UI_FormatDec(counter + digits + 1u, pages, digits);
		UI_PrintString(counter, (uint8_t)(125u - 6u * (2u * digits + 1u)), 118, COLOR_DIM, COLOR_BG, 1);
	}
	const char *footer = hint ? hint : pages > 1u ? "UP/DN PAGE EXIT" : "EXIT: BACK";
#if defined(SPLIT_IMAGE) && SPLIT_IMAGE && !CORE_BUILD
	footer = UI_Local(footer);
#endif
	UI_PrintString(footer, 2, 118, COLOR_DIM, COLOR_BG, 1);
	return s_rows;
}
