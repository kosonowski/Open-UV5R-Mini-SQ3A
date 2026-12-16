/* Open-UV5R-Mini: the main screen (layout in ui/screen_main.h). */
#include "ui/screen_main.h"
#include "driver/st7735s.h"
#include "ui/font.h"
#include "ui/helper.h"
#include "ui/icons.h"
#include "ui/lang.h"
#include "ui/status.h"
#include "ui/theme.h"
#include "ui/theme_rules.h"
#include "ui/userfont.h"

#define BAR_H     11u
#define SIGNAL_Y   11u
#define SIGNAL_R   127u
#define PANEL_BIG  22u
#define PANEL_TAGS 38u
#define BOTTOM_Y  116u
#define PANEL_H   ((BOTTOM_Y - BAR_H) / 2u)
#define LARGE_METER_Y 2u
#define LARGE_METER_H 7u
#define LARGE_NAME_Y  11u
/* one side only: where its rows are, from SINGLE_Y */
#define SINGLE_Y    13u
#define SINGLE_BIG  23u
#define SINGLE_TAGS 56u
#define HISTORY_Y   81u
#define GRAPH_X     27u
#define GRAPH_Y     91u
#define GRAPH_W     96u
#define GRAPH_H     20u

static UiMain_t s_shown __attribute__((section(".ui_bss.main")));

/* the firmware has no C library: memcpy and memset only (driver/mem.c) */
static int differ(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a != *b;
}

char *UI_FormatFreq(char *b, uint32_t f)
{
	uint32_t mhz = f / 100000u, rest = f % 100000u;
	char *p = b;

	if (mhz >= 1000)                     /* "1296.5000": still 9 characters */
		*p++ = (char)('0' + mhz / 1000);
	*p++ = mhz >= 100 ? (char)('0' + mhz / 100 % 10) : ' ';
	*p++ = (char)('0' + mhz / 10 % 10);
	*p++ = (char)('0' + mhz % 10);
	*p++ = '.';
	for (uint32_t d = 10000u; d > (mhz >= 1000 ? 1u : 0u); d /= 10)
		*p++ = (char)('0' + rest / d % 10);
	*p = 0;
	return b;
}

/* ------------------------------------------------------------------------------------------- status bar */
/* A tag: text in a filled pill, 9 pixels high, the corners rounded off; the value goes inside with its label
 * ("CT 88.5"), so a tag reads as one thing (Sean, 2026-11-24: values outside the bubbles looked odd). Returns the x
 * after it and a 3-pixel gap. */
static uint8_t pill_on(uint8_t x, uint8_t y, const char *text, uint16_t fill, uint16_t ink, uint16_t around)
{
	uint8_t n = 0, w;

	while (text[n])
		n++;
	w = (uint8_t)(6 * n + 3);
	if (x + w > LCD_WIDTH)
		return x;
	ST7735S_FillRect(x, y, w, 9, fill);
	UI_PrintString(text, (uint8_t)(x + 2), (uint8_t)(y + 1), ink, fill, 1);
	ST7735S_FillRect(x, y, 1, 1, around);
	ST7735S_FillRect((uint8_t)(x + w - 1), y, 1, 1, around);
	ST7735S_FillRect(x, (uint8_t)(y + 8), 1, 1, around);
	ST7735S_FillRect((uint8_t)(x + w - 1), (uint8_t)(y + 8), 1, 1, around);
	return (uint8_t)(x + w + 3);
}

static uint8_t tag_next(uint8_t x, uint8_t y, const char *text, uint16_t color, uint8_t gap, bool soft, uint16_t bg)
{
	uint16_t ink = bg, fill = color;
	if (soft) {
		ink = brightness_gap(color, bg) >= 70u ? color : COLOR_TEXT;
		/* Keep most of the skin's background so even a bright label has a quiet fill. */
		fill = RGB565((7 * channel8(bg, 11, 5) + channel8(ink, 11, 5)) / 8,
		              (7 * channel8(bg, 5, 6) + channel8(ink, 5, 6)) / 8,
		              (7 * channel8(bg, 0, 5) + channel8(ink, 0, 5)) / 8);
	}
	uint8_t after = pill_on(x, y, text, fill, ink, bg);
	return after == x ? x : (uint8_t)(after - 3 + gap);
}

static void flag_icon(const Icon_t *icon, uint8_t x, bool on, uint16_t color)
{
	if (on)
		UI_DrawIcon(icon, x, 1, color, COLOR_BAR);
	else
		ST7735S_FillRect(x, 1, icon->w, icon->h, COLOR_BAR);
}

static void draw_battery(const UiMain_t *v)
{
	UiStatus_t s = { .battery = v->battery, .battery_low = v->battery_low, .battery_hide = v->battery_hide,
	                 .timer = v->timer };

	for (unsigned i = 0; i < sizeof s.battery_text; i++)
		s.battery_text[i] = v->battery_text[i];
	UI_DrawBattery(&s);                  /* the same as on every other screen (ui/status.c) */
}

static void draw_status(const UiMain_t *v, bool full)
{
	const UiMain_t *o = &s_shown;

	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, BAR_H, COLOR_BAR);
	}
	/* F at the far left, as on every screen (ui/status.h) */
	if (full || v->fkey != o->fkey)
		UI_DrawFKey(v->fkey);
	bool mw = v->side[1].multiwatch;
	bool watch_changed = full || mw != o->side[1].multiwatch ||
	                     v->dual_watch != o->dual_watch || v->dual_wait_s != o->dual_wait_s;
	if (watch_changed)
		ST7735S_FillRect(12, 1, 46, 9, COLOR_BAR);
	if (mw) {
		if (watch_changed || v->mw_badge_role != o->mw_badge_role)
			pill_on(12, 1, "MW", THEME_DrawColor(v->mw_badge_role),
			        v->mw_badge_role == THEME_FAINT ? COLOR_TEXT : COLOR_BG, COLOR_BAR);
	} else if (watch_changed) {
		if (v->dual_wait_s) {
			char text[7] = "DW ";
			uint8_t digits = v->dual_wait_s < 10u ? 1u : 2u;
			UI_FormatDec(text + 3, v->dual_wait_s, digits);
			text[3u + digits] = 'S';
			text[4u + digits] = 0;
			pill_on(12, 1, text, COLOR_WARN, COLOR_BG, COLOR_BAR);
		} else if (v->dual_watch)
			pill_on(12, 1, "DW", COLOR_INFO, COLOR_BG, COLOR_BAR);
	}
	bool mw_tx = v->mw_badge_role == THEME_TX;
	if (!v->dual_wait_s &&
	    (watch_changed || v->mw_elapsed_s != o->mw_elapsed_s ||
	           mw_tx != (o->mw_badge_role == THEME_TX) || v->tot_seconds != o->tot_seconds)) {
		char text[6] = "";
		unsigned seconds = v->vfo_large && v->tot_seconds ? v->tot_seconds : v->mw_elapsed_s;
		if (seconds) {
			unsigned elapsed = seconds - !(v->vfo_large && v->tot_seconds);
			UI_FormatDec(text, elapsed / 60u, 2);
			text[2] = ':';
			UI_FormatDec(text + 3, elapsed % 60u, 2);
		}
		UI_PrintPadded(text, 28, 2, mw_tx ? COLOR_TX : COLOR_RX, COLOR_BAR, 5);
	}
	/* the icons sit left of x 102 so a battery percentage ("100%", from x 103) has room */
	if (full || v->scan != o->scan || v->scan_hold != o->scan_hold)
		flag_icon(&ICON_STATUS_SCAN, 58, v->scan, v->scan_hold ? COLOR_RX : COLOR_WARN);
	if (full || v->lamp != o->lamp || v->strobe != o->strobe)
		flag_icon(&ICON_STATUS_LAMP, 69, v->lamp, v->strobe ? COLOR_TX : COLOR_WARN);
	if (full || v->warning != o->warning)
		flag_icon(&ICON_STATUS_WARNING, 80, v->warning, COLOR_TX);
	if (full || v->locked != o->locked)
		flag_icon(&ICON_STATUS_LOCK, 92, v->locked, COLOR_WARN);
	if (full || v->battery != o->battery || v->battery_low != o->battery_low || v->battery_hide != o->battery_hide
	    || v->timer != o->timer || differ(v->battery_text, o->battery_text))
		draw_battery(v);
}

/* ------------------------------------------------------------------------------------------- side panels */
static uint8_t panel_y(uint8_t side) { return (uint8_t)(BAR_H + side * PANEL_H); }

static void draw_meter(uint8_t y, const UiSide_t *s, const UiSide_t *old, uint16_t bg)
{
	if (s->meter < 0) {
		if (old && old->meter >= 0)
			ST7735S_FillRect(104, y, 22, 9, bg);
		return;
	}
	for (int i = 0; i < UI_METER_BARS; i++) {
		bool lit = i < s->meter;
		if (old && old->meter >= 0 && lit == (i < old->meter) &&
		    (!lit || (s->state == UI_STATE_TX) == (old->state == UI_STATE_TX)))
			continue;
		uint8_t h = (uint8_t)(3 + i), x = (uint8_t)(105 + 3 * i);
		uint16_t c = lit ? (s->state == UI_STATE_TX ? COLOR_TX : COLOR_RX) : COLOR_FAINT;
		ST7735S_FillRect(x, (uint8_t)(y + 9 - h), 2, h, c);
	}
}



/* The time since the last reception goes where the icon and the meter are, while the channel is quiet. */
static bool ago(const UiSide_t *s, bool readout)
{
	return s->since[0] && s->state == UI_STATE_IDLE && s->meter <= 0 && (!readout || s->signal_dbm == UI_SIGNAL_NONE);
}

/* Keep the units at fixed positions across -100 / -99 and right-align S in its own field. */
typedef struct {
	char dbm[9], units[6];
} SignalText_t;

/* IARU Region 1 R.1: S9 at -73 dBm below 30 MHz, -93 dBm at VHF/UHF. */
static int signal_delta(uint32_t freq, int half_dbm)
{
	return half_dbm + (freq < 3000000u ? 146 : 186);
}

static int side_signal_delta(const UiSide_t *side)
{
	return side ? signal_delta(side->freq, 2 * side->signal_dbm) : UI_SIGNAL_NONE;
}

/* Six dB per S-unit, then steps of 10 dB above S9. delta is in half dB. */
static void signal_units(char units[6], int delta)
{
	int unit = delta < 0 ? 9 - (11 - delta) / 12 : 9;
	char *p = units + (delta >= 20 ? 0 : 3);
	*p++ = 'S';
	*p++ = (char)('0' + (unit < 0 ? 0 : unit));
	if (delta >= 20) {
		*p++ = '+';
		UI_FormatDec(p, delta > 120 ? 60u : (unsigned)(delta / 20 * 10), 2);
	}
}

static void dbm_text(char *text, int dbm)
{
	unsigned magnitude = (unsigned)(dbm < 0 ? -dbm : dbm);
	uint8_t digits = magnitude >= 100 ? 3 : magnitude >= 10 ? 2 : 1;
	char *p = text + 4 - digits;
	if (dbm < 0)
		p[-1] = '-';
	UI_FormatDec(p, magnitude, digits);
	text[4] = ' ';
	text[5] = UI_UNIT_DBM[0];
	text[6] = 'B';
	text[7] = UI_UNIT_DBM[2];
}

static void signal_text(SignalText_t *out, const UiSide_t *s)
{
	*out = (SignalText_t){ "        ", "     " };
	if (!s || s->signal_dbm == UI_SIGNAL_NONE)
		return;
	signal_units(out->units, side_signal_delta(s));
	dbm_text(out->dbm, s->signal_dbm);
}

/* Each opaque glyph replaces all 6 x 8 pixels, including its background. Never blank the row first. */
static void signal_cells(const char *now, const char *old, uint8_t x, uint8_t y, uint16_t color, uint16_t bg)
{
	for (; *now; now++, old++, x += 6) {
		if (*now != *old) {
			char cell[2] = { *now, 0 };
			UI_PrintString(cell, x, y, color, bg, 1);
		}
	}
}

/* S1 through S9 and over S9 through +60 dB. Compact labels leave room for the dBm column. */
#define SCALE_WIDE_LABEL 0x80u
static const struct { uint8_t offset, digits; } SCALE_MARKS[] = {
	{ 0, 1 }, { 12, SCALE_WIDE_LABEL | 3 }, { 24, 5 }, { 36, SCALE_WIDE_LABEL | 7 }, { 48, 9 },
	{ 58, 0 }, { 68, 0x20 }, { 78, 0 }, { 88, 0x40 }, { 98, 0 }, { 108, 0x60 },
};
#define SCALE_LEFT 4u

static int scale_x(int offset, int right)
{
	if (offset < 0)
		offset = 0;
	if (offset > 216)
		offset = 216;
	return (int)SCALE_LEFT + ((right - (int)SCALE_LEFT) * offset + 108) / 216;
}

/* Five pixel digits fit between the track and the channel's existing 16 pixel text. */
static void scale_label(uint8_t digits, int x, uint8_t y, int right, uint16_t color)
{
	/* Five rows of three bits, with the top row in the low bits. */
	static const uint16_t glyphs[] = {
		0x7b6f, 0x74b2, 0x79cf, 0x73cf, 0x13ed,
		0x73e7, 0x7be7, 0x248f, 0x7bef, 0x73ef,
	};
	bool two = digits >= 0x10;
	int width = two ? 7 : 3;
	x -= width / 2;
	if (x < (int)SCALE_LEFT)
		x = SCALE_LEFT;
	if (x + width - 1 > right)
		x = right + 1 - width;
	for (int nibble = two ? 4 : 0; nibble >= 0; nibble -= 4, x += 4) {
		uint16_t glyph = glyphs[(digits >> nibble) & 0x0f];
		for (uint8_t row = 0; row < 5; row++, glyph >>= 3)
			for (uint8_t col = 0; col < 3; col++)
				if (glyph & (4u >> col))
					ST7735S_FillRect((uint8_t)(x + col), (uint8_t)(y + row), 1, 1, color);
	}
}

static void scale_fill(int left, int right, int low, int high, uint8_t y, uint8_t height, uint16_t color)
{
	if (low < left)
		low = left;
	if (high > right)
		high = right;
	if (low < high)
		ST7735S_FillRect((uint8_t)low, y, (uint8_t)(high - low), height, color);
}

static void draw_signal_scale(int delta, int previous, uint8_t y, uint8_t height, bool compact, bool fresh, uint16_t bg)
{
	int right = compact ? 72 : 123;
	int label_right = compact ? right + 3 : right; /* center 60 without entering the dBm column */
	bool reading = delta != UI_SIGNAL_NONE;
	uint8_t label_y = (uint8_t)(y + height + 1u);
	int end = scale_x(delta + 96, right);
	int old_end = fresh ? (int)SCALE_LEFT : scale_x(previous + 96, right);
	if (fresh) {
		ST7735S_FillRect(SCALE_LEFT, y, (uint8_t)(right + 1 - SCALE_LEFT), height, COLOR_FAINT);
		for (unsigned i = 0; i < sizeof SCALE_MARKS / sizeof SCALE_MARKS[0]; i++) {
			uint8_t digits = SCALE_MARKS[i].digits;
			if (digits && (!compact || !(digits & SCALE_WIDE_LABEL)))
				scale_label(digits & ~SCALE_WIDE_LABEL, scale_x(2 * SCALE_MARKS[i].offset, right),
			            label_y, label_right, reading && SCALE_MARKS[i].offset == 48 ? COLOR_TEXT : COLOR_DIM);
		}
	} else if (reading != (previous != UI_SIGNAL_NONE))
		scale_label(9, scale_x(96, right), label_y, label_right, reading ? COLOR_TEXT : COLOR_DIM);
	/* Leave the same one-pixel gap at each division, including the unlabelled ones. */
	bool falling = end < old_end;
	int low = falling ? end : old_end, high = falling ? old_end : end;
	for (unsigned i = 0; i + 1 < sizeof SCALE_MARKS / sizeof SCALE_MARKS[0]; i++) {
		int left = scale_x(2 * SCALE_MARKS[i].offset, right) + (i != 0);
		int next = scale_x(2 * SCALE_MARKS[i + 1].offset, right);
		unsigned role = falling ? THEME_FAINT : SCALE_MARKS[i].offset < 48 ? THEME_RX : THEME_WARN;
		scale_fill(left, next, low, high, y, height, THEME_DrawColor(role));
		if (fresh && i)
			ST7735S_FillRect((uint8_t)(left - 1), y, 1, height, bg);
	}
}

static void half_db_text(char text[7], int value, bool signed_delta)
{
	unsigned halves = (unsigned)(value < 0 ? -value : value);
	unsigned whole = halves / 2u;
	uint8_t digits = whole >= 100u ? 3u : whole >= 10u ? 2u : 1u;
	char *p = text + 4 - digits;

	for (char *q = text; q < p; q++)
		*q = ' ';
	if (value < 0 || (signed_delta && value > 0))
		p[-1] = value < 0 ? '-' : '+';
	UI_FormatDec(p, whole, digits);
	text[4] = gSq3a.language ? ',' : '.';
	text[5] = halves & 1u ? '5' : '0';
	text[6] = 0;
}

static uint8_t zoom_x(int delta, uint8_t zoom)
{
	int radius = 2 * zoom;
	int marker = delta < -radius ? -radius : delta > radius ? radius : delta;
	return (uint8_t)(64 + marker * 58 / radius);
}

/* Draw the marker just above the fixed ruler, so moving it only repaints the two marker positions. */
static void draw_signal_zoom(int delta, int previous, uint8_t zoom, bool full)
{
	char difference[7], before[7] = "      ";
	uint8_t x = zoom_x(delta, zoom), old_x = zoom_x(previous, zoom);

	if (full) {
		char left[] = "-0", right[] = "+0";
		left[1] = right[1] = (char)('0' + zoom);
		UI_PrintString(zoom == 3u ? "ZOOM 6 dB" : "ZOOM 12 dB", 4, 86, COLOR_TEXT, COLOR_BG, 1);
		UI_PrintString(UI_UNIT_DB, 110, 86, COLOR_DIM, COLOR_BG, 1);
		ST7735S_FillRect(4, 100, 120, 3, COLOR_FAINT);
		for (int tick = -(int)zoom; tick <= zoom; tick++) {
			uint8_t at = zoom_x(2 * tick, zoom);
			ST7735S_FillRect(at, 102, 1, tick ? 2 : 3, COLOR_DIM);
		}
		UI_PrintString(left, 4, 107, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString("0", 61, 107, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString(right, 112, 107, COLOR_DIM, COLOR_BG, 1);
	} else {
		half_db_text(before, previous, true);
		if (old_x != x)
			ST7735S_FillRect((uint8_t)(old_x - 1), 96, 3, 4, COLOR_BG);
	}
	half_db_text(difference, delta, true);
	signal_cells(difference, before, 70, 86, COLOR_RX, COLOR_BG);
	ST7735S_FillRect((uint8_t)(x - 1), 96, 3, 4, delta < -2 * zoom || delta > 2 * zoom ? COLOR_WARN : COLOR_RX);
}

static unsigned signal_text_length(const char *text)
{
	const char *end = text;
	while (*end)
		end++;
	return (unsigned)(end - text);
}

void UI_SignalView(uint32_t freq, char side, int16_t half_dbm, int16_t previous, int16_t reference, uint8_t zoom,
                   const char *rate, bool editing, bool full)
{
	char level[7], before[7], units[6] = "     ";
	int delta = signal_delta(freq, half_dbm), old_delta = signal_delta(freq, previous);
	signal_units(units, delta);
	half_db_text(level, half_dbm, false);
	half_db_text(before, previous, false);
	const char *value = level, *old_value = before;
	while (*value == ' ')
		value++;
	while (*old_value == ' ')
		old_value++;
	unsigned width = signal_text_length(value) * 12u + 24u;
	uint8_t x = (uint8_t)((LCD_WIDTH - width) / 2u);
	bool moved = signal_text_length(value) != signal_text_length(old_value);
	if (full) {
		char header[16] = "VFO A ";
		header[4] = side;
		UI_FormatFreq(header + 6, freq);
		UI_TitleBar(UI_Local("SIGNAL LEVEL"), 0);
		ST7735S_FillRect(0, BAR_H, LCD_WIDTH, LCD_HEIGHT - BAR_H, COLOR_BG);
		UI_PrintString(header, (uint8_t)((LCD_WIDTH - signal_text_length(header) * 6u) / 2u), 14, COLOR_TEXT, COLOR_BG, 1);
		if (editing) {
			UI_PrintString(UI_Local("AVERAGING"), 4, 88, COLOR_DIM, COLOR_BG, 1);
			UI_PrintString(rate, 4, 100, COLOR_ACCENT, COLOR_BG, 1);
			UI_PrintString(UI_Local("MENU OK  EXIT BACK"), 4, 118, COLOR_DIM, COLOR_BG, 1);
		} else {
			if (!zoom)
				UI_PrintString(rate, 4, 90, COLOR_DIM, COLOR_BG, 1);
			UI_PrintString(UI_Local(zoom ? "MENU REF  # AVG" : "UP/DN ZOOM  # AVG"), 4, 118, COLOR_DIM, COLOR_BG, 1);
		}
	}
	if (full || moved) {
		if (!full)
			ST7735S_FillRect(0, 29, LCD_WIDTH, 16, COLOR_BG);
		uint8_t end = UI_PrintString(value, x, 29, COLOR_TEXT, COLOR_BG, 2);
		UI_PrintString(UI_UNIT_DBM, (uint8_t)(end + 6u), 35, COLOR_DIM, COLOR_BG, 1);
	} else {
		for (; *value; value++, old_value++, x += 12u) {
			if (*value != *old_value) {
				char cell[2] = { *value, 0 };
				UI_PrintString(cell, x, 29, COLOR_TEXT, COLOR_BG, 2);
			}
		}
	}
	if (full || (delta >= 20) != (old_delta >= 20)) {
		if (!full)
			ST7735S_FillRect(0, 56, LCD_WIDTH, 8, COLOR_BG);
	}
	const char *s = units + (delta >= 20 ? 0 : 3);
	UI_PrintString(s, (uint8_t)((LCD_WIDTH - signal_text_length(s) * 6u) / 2u), 56, COLOR_RX, COLOR_BG, 1);
	draw_signal_scale(delta, old_delta, 72, 3, false, full, COLOR_BG);
	if (zoom && !editing)
		draw_signal_zoom(half_dbm - reference, previous - reference, zoom, full);
}

static void draw_signal_text(const UiSide_t *s, const UiSide_t *prev, uint8_t mode, uint8_t y, bool header_cleared, uint16_t bg)
{
	SignalText_t now, old;
	signal_text(&now, s);
	signal_text(&old, prev);
	if (mode != SQ3A_SIGNAL_S)
		signal_cells(now.dbm, old.dbm, SIGNAL_R - 8u * 6u, (uint8_t)(y + SIGNAL_Y), COLOR_TEXT, bg);
	if (mode != SQ3A_SIGNAL_DBM)
		signal_cells(now.units, header_cleared ? "     " : old.units, SIGNAL_R - 5u * 6u, (uint8_t)(y + 2), COLOR_RX, bg);
}

static void draw_mic(uint8_t y, int level, int old, bool compact, uint8_t height)
{
	const uint8_t x = compact ? 28u : SCALE_LEFT;
	const uint8_t step = compact ? (LCD_WIDTH - 28u - SCALE_LEFT) / UI_MIC_SEGS
	                             : (LCD_WIDTH - 2u * SCALE_LEFT) / UI_MIC_SEGS;
	int first = old < 0 ? 0 : old < level ? old : level;
	int last = old < 0 ? UI_MIC_SEGS : old > level ? old : level;
	for (int i = first; i < last; i++) {
		unsigned role = i >= level ? THEME_FAINT : i >= UI_MIC_SEGS * 5 / 6 ? THEME_TX
		                                       : i >= UI_MIC_SEGS * 2 / 3 ? THEME_WARN : THEME_RX;
		ST7735S_FillRect((uint8_t)(x + i * step), y, (uint8_t)(step - 1u), height, THEME_DrawColor(role));
	}
}

static void draw_ago(const UiSide_t *s, uint8_t y, uint16_t bg)
{
	char b[7] = "      ";
	unsigned n = 0;

	while (s->since[n])
		n++;
	for (unsigned i = 0; i < n; i++)
		b[6u - n + i] = s->since[i];
	UI_PrintString(b, 91, y, s->since_new ? COLOR_RX : COLOR_DIM, bg, 1);
}

static uint16_t freq_color(const UiSide_t *s, bool active)
{
	if (s->state == UI_STATE_TX)
		return COLOR_TX;
	if (s->state == UI_STATE_RX)
		return COLOR_RX;
	return active ? COLOR_TEXT : COLOR_DIM;
}

static unsigned length(const char *s)
{
	unsigned n = 0;

	while (s[n])
		n++;
	return n;
}

static void activity_time(char text[9], uint32_t seconds)
{
	if (seconds == UI_HISTORY_NONE) {
		text[0] = '-';
		text[1] = 0;
		return;
	}
	char unit = 'S';
	if (seconds >= 86400u) {
		seconds /= 86400u;
		unit = 'D';
	} else if (seconds >= 3600u) {
		seconds /= 3600u;
		unit = 'H';
	} else if (seconds >= 60u) {
		seconds /= 60u;
		unit = 'M';
	}
	unsigned digits = seconds < 10u ? 1u : seconds < 100u ? 2u : 3u;
	UI_FormatDec(text, seconds, (uint8_t)digits);
	text[digits] = unit;
	text[digits + 1u] = 0;
}

void UI_ActivityView(const UiActivity_t *activity)
{
	static const char *const labels[] = { "RX DURATION", "TX DURATION", "RX PEAK" };
	const uint32_t times[] = { activity->rx_age == UI_HISTORY_NONE ? UI_HISTORY_NONE : activity->rx_duration,
	                           activity->tx_age == UI_HISTORY_NONE ? UI_HISTORY_NONE : activity->tx_duration };
	uint16_t bg = COLOR_BG, dim = COLOR_DIM, rx = COLOR_RX, tx = COLOR_TX;

	UI_TitleBar(UI_Local("RX/TX HISTORY"), 0);
	ST7735S_FillRect(0, BAR_H, LCD_WIDTH, LCD_HEIGHT - BAR_H, bg);
	for (unsigned i = 0; i < 3; i++) {
		char text[9] = "        ";
		uint8_t y = (uint8_t)(29u + 21u * i);
		UI_PrintString(UI_Local(labels[i]), 4, y, dim, bg, 1);
		if (i == 2u && activity->peak)
			dbm_text(text, (int)activity->peak - 161);
		else
			activity_time(text, i < 2u ? times[i] : UI_HISTORY_NONE);
		UI_PrintString(text, i < 2u ? 100u : 76u, y, i == 1u ? tx : rx, bg, 1);
	}
	UI_PrintString(UI_Local("= SIGNAL  EXIT BACK"), 4, 118, dim, bg, 1);
}

static const char *split_name(const char *text, unsigned len, char first[13])
{
	unsigned middle = (len + 1u) / 2u, cut = middle, distance = len;
	for (unsigned i = 1; i < len; i++) {
		unsigned d = i > middle ? i - middle : middle - i;
		if (text[i] == ' ' && d < distance) {
			distance = d;
			cut = i;
		}
	}
	for (unsigned i = 0; i < cut; i++)
		first[i] = text[i];
	first[cut] = 0;
	return text + cut + (text[cut] == ' ');
}

static void draw_frequency(uint32_t freq, uint8_t x, uint8_t y, unsigned width, uint8_t scale, uint16_t color, uint16_t bg)
{
	char text[12], fraction[3];
	unsigned digits = freq < 100000000u ? 7u : 8u; /* MHz, dot and three decimals */
	unsigned fine = freq % 100u;

	UI_FormatFreq(text, freq);
	text[digits] = 0;
	if (scale) {
		/* Keep the large digits still when the small pair appears or disappears. */
		x = (uint8_t)(2u + (width - (digits + 1u) * 12u) / 2u);
		if (scale == UI_SCALE_TALL)
			y += 8u;
	}
	x = UI_PrintString(text, x, y, color, bg, 2u | (scale & UI_SCALE_Y3));
	if (fine)
		UI_PrintString(UI_FormatDec(fraction, fine, 2), x, y, color, bg, 1);
}

static void tall_name(const char *text, uint8_t y, unsigned width, uint8_t scale, uint16_t color, uint16_t bg)
{
	unsigned len = length(text);
	if (UFONT_Ready() && len * UFONT_Width() <= width) {
		unsigned height = 16u + (scale >> 3);
		UFONT_Print(text, (uint8_t)(2u + (width - len * UFONT_Width()) / 2u),
		            (uint8_t)(y + (height - UFONT_Height()) / 2u), color, bg, (uint8_t)len);
		return;
	}
	uint8_t size = len * 18u <= width ? 3u : len * 12u <= width ? 2u : 0u;
	uint8_t cell = size ? size * 6u : 9u;
	UI_PrintString(text, (uint8_t)(2u + (width - len * cell) / 2u), y, color, bg, size | scale);
}

static int graph_height(uint8_t point)
{
	int dbm = (int)point - 161;
	return (dbm <= -120 ? 0 : dbm >= -60 ? 60 : dbm + 120) * (GRAPH_H - 1u) / 60u;
}

static void draw_history_graph(const uint8_t *points)
{
	uint8_t low[GRAPH_W], high[GRAPH_W];
	int previous = -1;
	for (unsigned x = 0; x < GRAPH_W; x++) {
		unsigned point = points[x * UI_HISTORY_POINTS / GRAPH_W];
		int y = point ? graph_height(point) : -1;
		low[x] = (uint8_t)(y >= 0 && previous >= 0 && previous < y ? previous : y);
		high[x] = (uint8_t)(y >= 0 && previous > y ? previous : y);
		previous = y;
	}
	uint16_t bg = COLOR_BG, grid = COLOR_FAINT, ink = COLOR_RX;
	ST7735S_SetWindow(GRAPH_X, GRAPH_Y, GRAPH_W, GRAPH_H);
	for (int y = GRAPH_H - 1; y >= 0; y--)
		for (unsigned x = 0; x < GRAPH_W; x++)
			ST7735S_PushPixel(y >= low[x] && y <= high[x] ? ink : y == 0 || y == GRAPH_H - 1 ? grid : bg);
	ST7735S_End();
}

static void draw_single_history(const UiMain_t *v, bool full)
{
	const UiActivity_t *a = &v->activity, *old = &s_shown.activity;
	bool graph = v->single_view == SQ3A_VFO_GRAPH;
	for (unsigned tx = 0; tx <= 1; tx++) {
		uint32_t age = tx ? a->tx_age : a->rx_age;
		if (full || age != (tx ? old->tx_age : old->rx_age)) {
			char text[9];
			activity_time(text, age);
			UI_PrintPadded(text, graph ? 20u + 74u * tx : 6u + 64u * tx, graph ? HISTORY_Y : HISTORY_Y + 12,
			               tx ? COLOR_TX : COLOR_RX, COLOR_BG, graph ? 4 : 8);
		}
	}
	if (full) {
		UI_PrintString(UI_Local(graph ? "RX" : "LAST RX"), 6, HISTORY_Y, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString(UI_Local(graph ? "TX" : "LAST TX"), graph ? 80 : 70, HISTORY_Y, COLOR_DIM, COLOR_BG, 1);
		if (graph) {
			UI_PrintString(UI_UNIT_DBM, 54, HISTORY_Y, COLOR_DIM, COLOR_BG, 1);
			UI_PrintString("-60", 1, GRAPH_Y, COLOR_DIM, COLOR_BG, 1);
			UI_PrintString("-120", 1, GRAPH_Y + GRAPH_H - 8, COLOR_DIM, COLOR_BG, 1);
		}
	}
	if (graph) {
		unsigned i = 0;
		while (i < UI_HISTORY_POINTS && v->graph[i] == s_shown.graph[i])
			i++;
		if (full || i < UI_HISTORY_POINTS)
			draw_history_graph(v->graph);
	}
}
static void draw_tags(const UiSide_t *s, const UiSide_t *old, uint8_t y, bool active, bool soft, uint16_t bg)
{
	if (old && s->am == old->am && s->narrow == old->narrow && s->wfm == old->wfm &&
	    s->high_power == old->high_power && s->squelch == old->squelch && s->shift == old->shift &&
	    s->tone_kind == old->tone_kind && !differ(s->mode, old->mode) && !differ(s->tone, old->tone))
		return;

	uint16_t c = active ? COLOR_INFO : COLOR_DIM;
	const char *mode = s->wfm ? "WFM" : s->mode[0] ? s->mode : s->am > 1 ? "USB" : s->am ? "AM" : "FM";
	char tone[18], sq[4] = "SQ0", *p = tone;
	uint8_t x = 2, gap = 3, sq_x = LCD_WIDTH - 21;
	unsigned w;

	/* "CT 88.5"; a DCS code already says what it is ("D023N"), and so does a split "88.5/D023N" */
	if (s->tone_kind != UI_TONE_NONE) {
		const char *q = s->tone;
		bool split = false;
		for (const char *r = q; *r; r++)
			split |= *r == '/';
		if (s->tone_kind == UI_TONE_CTCSS && !split) {
			*p++ = 'C'; *p++ = 'T'; *p++ = ' ';
		}
		while (*q && p < tone + sizeof tone - 1)
			*p++ = *q++;
	}
	*p = 0;
	sq[2] = (char)('0' + s->squelch % 10u);
	/* the squelch stays at the right. A long pair of tones leaves less room: the tags move together, and the squelch
	 * is only its digit */
	w = 2u + 6u * length(mode) + 6u;
	if (!s->wfm)
		w += 24u;
	if (s->shift)
		w += 12u;
	if (tone[0])
		w += 6u * length(tone) + 6u;
	if (!s->wfm && w > sq_x) {
		gap = 1;
		sq_x = LCD_WIDTH - 9;
	}

	ST7735S_FillRect(0, y, LCD_WIDTH, 9, bg);
	x = tag_next(x, y, mode, c, gap, soft, bg);
	if (!s->wfm) {                       /* WFM is receive only: no power letter, and no squelch */
		x = tag_next(x, y, s->narrow ? "N" : "W", c, gap, soft, bg);
		x = tag_next(x, y, s->high_power ? "H" : "L", active && s->high_power ? COLOR_WARN : c, gap, soft, bg);
	}
	if (s->shift)
		x = tag_next(x, y, s->shift > 0 ? "+" : "-", c, gap, soft, bg);
	if (tone[0])
		tag_next(x, y, tone, c, gap, soft, bg);
	if (!s->wfm)
		tag_next(sq_x, y, sq_x == LCD_WIDTH - 9 ? sq + 2 : sq, active ? COLOR_TEXT : COLOR_DIM, gap, soft, bg);
}

/* Two 1-bit icons drawn together so that the TX text and its strike have their own colours. */
#define NOTX_RIGHT 126u

static void draw_no_tx(uint8_t y, uint16_t bg, bool compact)
{
	const Icon_t *t = &ICON_NOTX_TEXT, *x = &ICON_NOTX_CROSS;
	uint8_t stride = (uint8_t)((t->w + 7u) / 8u);

	/* In Large Names, the middle rows fit alongside the frequency. */
	uint8_t first = compact ? 2 : 0, end = t->h - first;
	ST7735S_SetWindow((uint8_t)(NOTX_RIGHT - t->w), y + first, t->w, end - first);
	for (uint8_t row = first; row < end; row++) {
		const uint8_t *text = t->bits + row * stride, *cross = x->bits + row * stride;
		for (uint8_t col = 0; col < t->w; col++) {
			unsigned i = col / 8u, mask = 0x80u >> (col % 8u);
			ST7735S_PushPixel(cross[i] & mask ? COLOR_TX : text[i] & mask ? COLOR_TEXT : bg);
		}
	}
	ST7735S_End();
}

static int block_level(int delta, int s_width, int db_width)
{
	if (delta < 0)
		return delta > -108 ? (delta + 108) * s_width / 12 : 0;
	return 9 * s_width + (delta < 120 ? delta * db_width / 40 : 3 * db_width);
}

/* Nine S units, then three 20 dB blocks. The last active block can fill partway. */
static void draw_block_scale(int delta, int previous, uint8_t y, bool compact, bool fresh)
{
	const int s_width = compact ? 5 : 8, db_width = compact ? 9 : 16;
	const int end = SCALE_LEFT + block_level(delta, s_width, db_width);
	const int prev = SCALE_LEFT + block_level(previous, s_width, db_width);
	if (!fresh && end == prev)
		return;
	for (int i = 0, x = SCALE_LEFT, width; i < 12; i++, x += width + 1) {
		width = (i < 9 ? s_width : db_width) - 1;
		int right = x + width;
		if (!fresh && ((end <= x && prev <= x) || (end >= right && prev >= right)))
			continue;
		int fill = end >= right ? width : end > x ? end - x : 0;
		if (fill < width)
			ST7735S_FillRect(x + fill, y, width - fill, LARGE_METER_H, COLOR_FAINT);
		if (fill)
			ST7735S_FillRect(x, y, fill, LARGE_METER_H, THEME_DrawColor(i < 9 ? THEME_RX : THEME_WARN));
		if (i >= 9 || (compact ? i % 4 == 0 : i % 2 == 0))
			scale_label(i < 9 ? i + 1 : (i - 8) * 0x20, x + (width + 1) / 2, y + 1u,
			            compact ? 74 : 122, fill >= width - 1 ? COLOR_BG : COLOR_TEXT);
	}
}

/* A zero track height selects the scale with numbers inside the blocks. */
static void draw_vfo_scale(const UiSide_t *now, const UiSide_t *old, uint8_t y, uint8_t track, bool compact,
                           bool fresh, uint16_t bg)
{
	int delta = side_signal_delta(now), previous = side_signal_delta(old);
	if (track)
		draw_signal_scale(delta, previous, y, track, compact, fresh, bg);
	else
		draw_block_scale(delta, previous, y, compact, fresh);
}

static uint16_t active_vfo_bg(void)
{
	return gSq3a.daylight ? RGB565(208, 228, 250) : COLOR_BG ^ RGB565(16, 48, 112);
}

static void large_side(const UiMain_t *v, uint8_t n, bool full)
{
	const UiSide_t *s = &v->side[n], *old = &s_shown.side[n];
	bool active = v->active == n, tx = s->state == UI_STATE_TX, rx = s->state == UI_STATE_RX;
	bool old_tx = old->state == UI_STATE_TX;
	uint8_t y = panel_y(n);
	uint8_t meter_y = y + LARGE_METER_Y;
	bool tags = v->channel_tags != SQ3A_TAGS_OFF;
	uint8_t info_y = y + (tags ? 34u : 43u);
	bool bright = active || v->vfo_background;
	uint16_t bg = active && v->vfo_background ? active_vfo_bg() : COLOR_BG;
	uint16_t ink = freq_color(s, bright), info = bright ? COLOR_INFO : COLOR_DIM;
	uint16_t badge = s->multiwatch ? COLOR_WARN : active ? COLOR_ACCENT : COLOR_DIM;
	bool panel = full || v->active != s_shown.active;
	bool entry = active && v->entry[0], old_entry = s_shown.active == n && s_shown.entry[0];
	if (panel)
		ST7735S_FillRect(0, y, LCD_WIDTH, PANEL_H, bg);
	bool mic = tx && v->mic, was_mic = old_tx && s_shown.mic;
	bool fresh = panel || mic != was_mic;
	if (!panel && fresh)
		ST7735S_FillRect(0, y + 1u, LCD_WIDTH, 9, bg);
	if (mic) {
		if (fresh)
			UI_PrintString("MIC", 4, meter_y, COLOR_TX, bg, 1);
		draw_mic(y + 1u, v->mic - 1, fresh ? -1 : s_shown.mic - 1, true, 8);
	} else if (v->signal_readout && (fresh || s->signal_dbm != old->signal_dbm || s->freq != old->freq)) {
		bool compact = v->signal_readout != SQ3A_SIGNAL_S;
		const UiSide_t *reading = s->signal_dbm == UI_SIGNAL_NONE ? 0 : s;
		const UiSide_t *before = fresh || old->signal_dbm == UI_SIGNAL_NONE ? 0 : old;
		if (compact)
			draw_signal_text(reading, before, SQ3A_SIGNAL_DBM, meter_y - SIGNAL_Y, false, bg);
		if (v->signal_readout != SQ3A_SIGNAL_DBM)
			draw_vfo_scale(reading, before, meter_y, v->signal_style == SQ3A_SCALE_THIN ? 2 : 0, compact, fresh, bg);
	}
	bool redraw = panel || s->state != old->state || s->freq != old->freq || s->channel != old->channel ||
	    s->rx_only != old->rx_only || s->reverse != old->reverse || s->high_power != old->high_power ||
	    s->multiwatch != old->multiwatch || s->wfm != old->wfm || entry != old_entry || (entry && differ(v->entry, s_shown.entry)) ||
	    differ(s->big, old->big) ||
	    (s->multiwatch && differ(s->label, old->label));
	if (redraw) {
		char text[12];
		ST7735S_FillRect(0, y + 10u, LCD_WIDTH, tags ? 32u : 41u, bg);
		UI_PrintString(tx ? "TX" : rx ? "RX" : "", 4, y + 14u, ink, bg, 1);
		if (s->reverse)
			UI_PrintString("R", 17, y + 14u, COLOR_WARN, bg, 1);
		UI_PrintString(s->channel ? UI_FormatDec(text, s->channel, 3) : "VFO", 4, y + 24u,
		               bright ? COLOR_TEXT : COLOR_DIM, bg, 1);
		UI_DrawIcon(s->multiwatch ? &ICON_SIDE_MULTI : n ? &ICON_SIDE_B : &ICON_SIDE_A, 3, info_y - 2u, badge, bg);
		if (!tags && !s->wfm)
			UI_PrintString(s->high_power ? "H" : "L", 16, info_y, bright && s->high_power ? COLOR_WARN : info, bg, 1);
		const char *large = entry ? v->entry : s->big[0] ? s->big : UI_FormatFreq(text, s->freq);
		unsigned size = length(large);
		UI_PrintString(large, 29, y + (tags ? 10u : LARGE_NAME_Y), entry ? COLOR_WARN : ink, bg,
		               (tags ? UI_SCALE_Y3 : UI_SCALE_TALL) | (size <= 5u ? 3u : size <= 8u ? 2u : size <= 11u ? 0u : 1u));
		if (s->rx_only)
			draw_no_tx(info_y - 2u, bg, true);
		else if (s->multiwatch && !rx && !tx && s->label[0] >= '0' && s->label[0] <= '9') {
			char scan[5] = { '>', s->label[0], s->label[1], s->label[2], 0 };
			UI_PrintString(scan, 101, info_y, COLOR_INFO, bg, 1);
		}
	}
	if (redraw || s->zone != old->zone || (s->zone && differ(s->label, old->label))) {
		char text[12];
		const char *line = s->zone ? s->label : "";
		if (!s->zone && (s->big[0] || entry)) {
			line = UI_FormatFreq(text, s->freq);
			if (!(s->freq % 100u))
				text[s->freq < 100000000u ? 7 : 8] = 0;
		}
		UI_PrintPadded(line, 29, info_y, tx ? COLOR_TX : info, bg, 12);
	}
	if (tags)
		draw_tags(s, panel ? 0 : old, y + 42u, bright, v->channel_tags == SQ3A_TAGS_SUBTLE, bg);
	if (panel || old_tx != tx || v->tot_fill != s_shown.tot_fill) {
		uint8_t fill = tx ? v->tot_fill : 0;
		ST7735S_FillRect(0, y + PANEL_H - 1u, LCD_WIDTH, 1, COLOR_FAINT);
		if (fill)
			ST7735S_FillRect(0, y + PANEL_H - 1u, fill, 1, COLOR_TX);
	}
}

static void draw_side(const UiMain_t *v, uint8_t n, bool full)
{
	const UiSide_t *s = &v->side[n], *o = &s_shown.side[n];
	bool active = v->active == n, was = s_shown.active == n;
	bool highlight = !v->single && v->vfo_background, bright_side = active || highlight;
	bool typing = active && v->entry[0], typed = was && s_shown.entry[0];
	bool expanded = v->single && v->single_view != SQ3A_VFO_CLASSIC;
	bool tags_off = !v->single && v->channel_tags == SQ3A_TAGS_OFF;
	bool blocks = v->signal_style == SQ3A_SCALE_THICK;
	uint8_t track = tags_off ? 4u : 3u;
	uint8_t scale_height = blocks ? 8u : track + 6u;
	uint8_t name_scale = tags_off ? UI_SCALE_Y3 : expanded ? UI_SCALE_TALL : 0u;
	uint8_t name_height = name_scale ? (uint8_t)(16u + (name_scale >> 3)) : 15u;
	uint8_t top = panel_y(n);
	uint8_t y = expanded ? SINGLE_Y : v->single ? 20u : top + (v->signal_readout ? 1u : 2u);
	uint8_t big = tags_off ? (v->signal_readout ? 26u : 21u)
	             : expanded ? SINGLE_BIG : v->single ? (v->signal_readout ? 28u : 22u) : v->signal_readout ? PANEL_BIG : 14u;
	uint8_t tags = expanded ? SINGLE_TAGS : v->single ? 52u : v->signal_readout ? PANEL_TAGS : 35u;
	uint16_t bg = active && highlight ? active_vfo_bg() : COLOR_BG;

	if (highlight && (full ? active : active != was)) {
		ST7735S_FillRect(0, top, LCD_WIDTH, PANEL_H, bg);
		full = true;
	}
	if (full || active != was || s->multiwatch != o->multiwatch) {
		const Icon_t *badge = s->multiwatch ? &ICON_SIDE_MULTI : n ? &ICON_SIDE_B : &ICON_SIDE_A;
		UI_DrawIcon(badge, 2, (uint8_t)(y + 1), s->multiwatch ? COLOR_WARN : bright_side ? COLOR_ACCENT : COLOR_DIM, bg);
	}
	uint8_t remaining = s->state == UI_STATE_TX ? v->tot_fill : 0;
	uint8_t previous = o->state == UI_STATE_TX ? s_shown.tot_fill : 0;
	if (full || active != was || remaining != previous) {
		unsigned line = v->single ? 111u : top + PANEL_H - 1u;
		if (remaining) {
			ST7735S_FillRect(0, (uint8_t)line, remaining, 1, COLOR_TX);
			if (remaining < UI_TOT_WIDTH)
				ST7735S_FillRect(remaining, (uint8_t)line, UI_TOT_WIDTH - remaining, 1, COLOR_FAINT);
		} else
			ST7735S_FillRect(0, (uint8_t)line, LCD_WIDTH, 1, !v->single && active && !highlight ? COLOR_ACCENT : COLOR_BAR);
	}
	if (full || active != was || differ(s->label, o->label) || (tags_off && s->reverse != o->reverse)) {
		bool reverse = tags_off && s->reverse;
		UI_PrintPadded(s->label[0] ? s->label : "VFO", 14, (uint8_t)(y + 2),
		               bright_side ? COLOR_TEXT : COLOR_DIM, bg, reverse ? 11 : 12);
		if (reverse)
			UI_PrintString("R", 80, (uint8_t)(y + 2), COLOR_WARN, bg, 1);
	}
	bool mic = v->mic && s->state == UI_STATE_TX;
	bool old_mic = s_shown.mic && o->state == UI_STATE_TX;
	bool scale = v->signal_readout && !mic;
	bool old_scale = s_shown.signal_readout && !old_mic;
	bool scaled = scale && s->signal_dbm != UI_SIGNAL_NONE;
	bool old_scaled = old_scale && o->signal_dbm != UI_SIGNAL_NONE;
	bool a = (!v->single || v->single_view == SQ3A_VFO_CLASSIC) && ago(s, v->signal_readout);
	bool old_a = (!s_shown.single || s_shown.single_view == SQ3A_VFO_CLASSIC) && ago(o, s_shown.signal_readout);
	bool bars = !mic && !scaled && !a && (!scale || s->state != UI_STATE_IDLE || s->meter > 0);
	bool old_bars = !old_mic && !old_scaled && !old_a && (!old_scale || o->state != UI_STATE_IDLE || o->meter > 0);
	bool changed = full || scaled != old_scaled || mic != old_mic || a != old_a || bars != old_bars;
	if (changed)
		ST7735S_FillRect(86, (uint8_t)(y + 1), 42, 9, bg);
	if (a && (changed || differ(s->since, o->since) || s->since_new != o->since_new))
		draw_ago(s, (uint8_t)(y + 2), bg);
	if (!a && (changed || s->state != o->state)) {
		uint8_t antenna_x = scaled ? 86u : 92u;
		if (s->state == UI_STATE_IDLE)
			ST7735S_FillRect(antenna_x, (uint8_t)(y + 1), 9, 9, bg);
		else
			UI_DrawIcon(&ICON_STATE_ANTENNA, antenna_x, (uint8_t)(y + 1),
			            s->state == UI_STATE_TX ? COLOR_TX : COLOR_RX, bg);
	}
	if (mic && changed)
		UI_PrintPadded(UI_Local("MIC"), 104, (uint8_t)(y + 2), COLOR_TX, bg, 4);
	if (bars && (changed || s->meter != o->meter || s->state != o->state))
		draw_meter((uint8_t)(y + 1), s, changed ? 0 : o, bg);
	uint8_t mic_height = big > 14u ? 8u : 3u;
	if (!full && mic != old_mic)
		ST7735S_FillRect(0, (uint8_t)(y + SIGNAL_Y), LCD_WIDTH, old_scale ? scale_height : mic_height, bg);
	if (mic && (changed || v->mic != s_shown.mic))
		draw_mic((uint8_t)(y + SIGNAL_Y), v->mic - 1, changed ? -1 : s_shown.mic - 1, false, mic_height);
	else if (scale && (changed || s->signal_dbm != o->signal_dbm || (scaled && s->freq != o->freq))) {
		const UiSide_t *reading = scaled ? s : 0;
		const UiSide_t *previous = !full && old_scaled ? o : 0;
		draw_signal_text(reading, previous, v->signal_readout, y, changed, bg);
		draw_vfo_scale(reading, previous, y + SIGNAL_Y, blocks ? 0 : track, v->signal_readout != SQ3A_SIGNAL_S,
		               full || !old_scale, bg);
	}
	if (typing) {
		if (!full && !typed && (expanded || tags_off || o->rx_only))
			ST7735S_FillRect(0, (uint8_t)(y + big), LCD_WIDTH, name_height, bg);
		if (full || !typed || differ(v->entry, s_shown.entry))
			UI_PrintString(v->entry, 10, (uint8_t)(y + big), COLOR_WARN, bg, 2);
	} else if (full || typed || active != was || (!s->big[0] && s->freq != o->freq) || differ(s->big, o->big) || s->state != o->state
	           || s->rx_only != o->rx_only || (tags_off && (s->high_power != o->high_power || s->wfm != o->wfm))) {
		uint8_t bx = s->rx_only ? 2u : 10u;
		unsigned width = s->rx_only ? NOTX_RIGHT - ICON_NOTX_TEXT.w - bx - 2u : LCD_WIDTH - bx - 2u;
		unsigned tall_width = s->rx_only || tags_off ? NOTX_RIGHT - ICON_NOTX_TEXT.w - 4u : LCD_WIDTH - 4u;
		const char *t = s->big;
		uint16_t color = freq_color(s, bright_side);
		if (!full)                           /* clear the previous name and icon together */
			ST7735S_FillRect(0, (uint8_t)(y + big), LCD_WIDTH, name_height, bg);
		unsigned len = length(t);
		if (!len) {
			draw_frequency(s->freq, bx, (uint8_t)(y + big), tall_width, name_scale, color, bg);
		} else if (name_scale) {
			tall_name(t, (uint8_t)(y + big), tall_width, name_scale, color, bg);
		} else if (UFONT_Ready() && len * UFONT_Width() <= width) {
			UFONT_Print(t, bx, (uint8_t)(y + big + (14u - UFONT_Height()) / 2u), color, bg,
			            (uint8_t)len);
		} else if (len <= 9) {                  /* large, 9 characters */
			char p[10];
			unsigned i = 0;
			for (; i < 9 && t[i]; i++)
				p[i] = t[i];
			for (; i < 9; i++)
				p[i] = ' ';
			p[9] = 0;
			UI_PrintString(p, bx, (uint8_t)(y + big), color, bg, 2);
		} else {
			/* too long for large: two lines of small text, split at the space nearest the middle (dropped), or
			 * half way through a name with no space */
			char l1[13];
			const char *l2 = split_name(t, len, l1);
			UI_PrintString(l1, bx, (uint8_t)(y + big), color, bg, 1);
			UI_PrintString(l2, bx, (uint8_t)(y + big + 8), color, bg, 1);
		}
		if (s->rx_only)
			draw_no_tx((uint8_t)(y + big + (tags_off ? 6u : expanded ? 10u : 1u)), bg, false);
		else if (tags_off && !s->wfm)
			UI_PrintString(s->high_power ? "H" : "L", 119, (uint8_t)(y + big + 8u),
			               bright_side ? s->high_power ? COLOR_WARN : COLOR_INFO : COLOR_DIM, bg, 1);
	}
	if (tags_off)
		return;
	draw_tags(s, full || active != was ? 0 : o, (uint8_t)(y + tags), bright_side, v->channel_tags == SQ3A_TAGS_SUBTLE, bg);
}

/* ------------------------------------------------------------------------------------------- whole screen */
void UI_MainDraw(const UiMain_t *v, bool full)
{
	/* the one side shown has changed, or the layout has: everything again */
	if (v->channel_tags != s_shown.channel_tags || v->vfo_background != s_shown.vfo_background || v->vfo_large != s_shown.vfo_large ||
	    v->single != s_shown.single || v->signal_readout != s_shown.signal_readout || v->signal_style != s_shown.signal_style ||
	    (v->single && (v->active != s_shown.active || v->single_view != s_shown.single_view)))
		full = true;
	if (full)
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	draw_status(v, full);
	if (v->single) {
		draw_side(v, v->active, full);
		if (v->single_view != SQ3A_VFO_CLASSIC)
			draw_single_history(v, full);
	} else if (v->vfo_large) {
		large_side(v, 0, full);
		large_side(v, 1, full);
	} else {
		draw_side(v, 0, full);
		draw_side(v, 1, full);
	}
	if (full || differ(v->bottom, s_shown.bottom) || v->bottom_color != s_shown.bottom_color ||
	    v->bottom_exit != s_shown.bottom_exit || v->saved != s_shown.saved) {
		UI_PrintPadded(v->bottom, 0, BOTTOM_Y + 2, v->bottom_color, COLOR_BG, v->bottom_exit ? 17 : v->saved ? 19 : 21);
		if (v->bottom_exit) {
			ST7735S_FillRect(102, BOTTOM_Y + 2, 2, 8, COLOR_BG);
			UI_PrintPadded("EXIT", LCD_WIDTH - 24, BOTTOM_Y + 2, COLOR_TEXT, COLOR_BG, 4);
		} else if (v->saved) {
			ST7735S_FillRect(114, BOTTOM_Y + 2, 4, 8, COLOR_BG);
			UI_DrawIcon(&ICON_STATUS_SAVE, 118, BOTTOM_Y + 2, COLOR_ACCENT, COLOR_BG);
		} else if (s_shown.bottom_exit) {
			ST7735S_FillRect(LCD_WIDTH - 2, BOTTOM_Y + 2, 2, 8, COLOR_BG);
		}
	}
	s_shown = *v;
}
