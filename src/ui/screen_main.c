/* Open-UV5R-Mini: the main screen (layout in ui/screen_main.h). */
#include "ui/screen_main.h"
#include "driver/st7735s.h"
#include "ui/helper.h"
#include "ui/icons.h"
#include "ui/lang.h"
#include "ui/status.h"
#include "ui/theme.h"
#include "ui/theme_rules.h"
#include "ui/userfont.h"

#define BAR_H     11u
#define PANEL_Y0  13u
#define PANEL_H   48u
#define PANEL_GAP 3u
#define SIGNAL_Y   11u
#define SIGNAL_R   127u
#define PANEL_BIG  22u
#define PANEL_TAGS 38u
#define BOTTOM_Y  116u
/* one side only: where its rows are, from SINGLE_Y */
#define SINGLE_Y    20u
#define SINGLE_BIG  26u
#define SINGLE_TAGS 52u

static UiMain_t s_shown;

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

static uint8_t tag_next(uint8_t x, uint8_t y, const char *text, uint16_t color, uint8_t gap, bool soft)
{
	uint16_t bg = COLOR_BG, ink = bg, fill = color;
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
	bool watch_changed = full || mw != o->side[1].multiwatch || v->mw_paused != o->mw_paused ||
	                     v->dual_watch != o->dual_watch || v->dual_wait_s != o->dual_wait_s;
	if (watch_changed) {
		ST7735S_FillRect(12, 1, 46, 9, COLOR_BAR);
		if (mw)
			pill_on(12, 1, "MW", v->mw_paused ? COLOR_FAINT : COLOR_INFO,
			        v->mw_paused ? COLOR_TEXT : COLOR_BG, COLOR_BAR);
		else if (v->dual_wait_s) {
			char text[7] = "DW ";
			uint8_t digits = v->dual_wait_s < 10u ? 1u : 2u;
			UI_FormatDec(text + 3, v->dual_wait_s, digits);
			text[3u + digits] = 'S';
			text[4u + digits] = 0;
			pill_on(12, 1, text, COLOR_WARN, COLOR_BG, COLOR_BAR);
		} else if (v->dual_watch)
			pill_on(12, 1, "DW", COLOR_INFO, COLOR_BG, COLOR_BAR);
	}
	if (mw && (watch_changed || v->mw_elapsed_s != o->mw_elapsed_s ||
	           v->mw_transmitting != o->mw_transmitting)) {
		char text[6] = "";
		if (v->mw_elapsed_s) {
			unsigned elapsed = v->mw_elapsed_s - 1u;
			UI_FormatDec(text, elapsed / 60u, 2);
			text[2] = ':';
			UI_FormatDec(text + 3, elapsed % 60u, 2);
		}
		UI_PrintPadded(text, 28, 2, v->mw_transmitting ? COLOR_TX : COLOR_RX, COLOR_BAR, 5);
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
static uint8_t panel_y(uint8_t side) { return (uint8_t)(PANEL_Y0 + side * (PANEL_H + PANEL_GAP)); }

static void draw_meter(uint8_t y, const UiSide_t *s, const UiSide_t *old)
{
	if (s->meter < 0) {
		if (old && old->meter >= 0)
			ST7735S_FillRect(104, y, 22, 9, COLOR_BG);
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

static void signal_text(SignalText_t *out, const UiSide_t *s)
{
	*out = (SignalText_t){ "        ", "     " };
	if (!s || s->signal_dbm == UI_SIGNAL_NONE)
		return;
	int dbm = s->signal_dbm;
	signal_units(out->units, side_signal_delta(s));

	unsigned magnitude = (unsigned)(dbm < 0 ? -dbm : dbm);
	uint8_t digits = magnitude >= 100 ? 3 : magnitude >= 10 ? 2 : 1;
	char *p = out->dbm + 4 - digits;
	if (dbm < 0)
		p[-1] = '-';
	UI_FormatDec(p, magnitude, digits);
	out->dbm[4] = ' ';
	out->dbm[5] = 'd';
	out->dbm[6] = 'B';
	out->dbm[7] = 'm';
}

/* Each opaque glyph replaces all 6 x 8 pixels, including its background. Never blank the row first. */
static void signal_cells(const char *now, const char *old, uint8_t x, uint8_t y, uint16_t color)
{
	for (; *now; now++, old++, x += 6) {
		if (*now != *old) {
			char cell[2] = { *now, 0 };
			UI_PrintString(cell, x, y, color, COLOR_BG, 1);
		}
	}
}

/* S1 through S9 and over S9 through +60 dB. Compact labels leave room for the dBm column. */
static const struct { const char *label; uint8_t offset; bool compact; } SCALE_MARKS[] = {
	{ "1", 0, true }, { "3", 12, false }, { "5", 24, true }, { "7", 36, false }, { "9", 48, true },
	{ 0, 58, false }, { "20", 68, true }, { 0, 78, false }, { "40", 88, true }, { 0, 98, false }, { "60", 108, true },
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
static void scale_label(const char *text, int x, uint8_t y, int right, uint16_t color)
{
	static const uint8_t rows[][5] = {
		{ 7, 5, 5, 5, 7 }, { 2, 6, 2, 2, 7 }, { 7, 1, 7, 4, 7 }, { 7, 1, 7, 1, 7 },
		{ 5, 5, 7, 1, 1 }, { 7, 4, 7, 1, 7 }, { 7, 4, 7, 5, 7 }, { 7, 1, 2, 2, 2 },
		{ 7, 5, 7, 5, 7 }, { 7, 5, 7, 1, 7 },
	};
	int width = text[1] ? 7 : 3;
	x -= width / 2;
	if (x < (int)SCALE_LEFT)
		x = SCALE_LEFT;
	if (x + width - 1 > right)
		x = right + 1 - width;
	for (; *text; text++, x += 4) {
		const uint8_t *glyph = rows[*text - '0'];
		for (uint8_t row = 0; row < 5; row++)
			for (uint8_t col = 0; col < 3; col++)
				if (glyph[row] & (4u >> col))
					ST7735S_FillRect((uint8_t)(x + col), (uint8_t)(y + row), 1, 1, color);
	}
}

static void scale_fill(int left, int right, int end, int old_end, uint8_t y, uint16_t color)
{
	if (old_end < left)
		old_end = left;
	if (old_end > right)
		old_end = right;
	if (end < left)
		end = left;
	if (end > right)
		end = right;
	if (end > old_end)
		ST7735S_FillRect((uint8_t)old_end, y, (uint8_t)(end - old_end), 3, color);
	if (end < old_end)
		ST7735S_FillRect((uint8_t)end, y, (uint8_t)(old_end - end), 3, COLOR_FAINT);
}

static void draw_signal_scale(int delta, int previous, uint8_t y, bool compact, bool fresh)
{
	int right = compact ? 72 : 123;
	int label_right = compact ? right + 3 : right; /* center 60 without entering the dBm column */
	bool reading = delta != UI_SIGNAL_NONE;
	int end = scale_x(delta + 96, right);
	int old_end = fresh ? (int)SCALE_LEFT : scale_x(previous + 96, right);
	if (fresh) {
		ST7735S_FillRect(SCALE_LEFT, y, (uint8_t)(right + 1 - SCALE_LEFT), 3, COLOR_FAINT);
		for (unsigned i = 0; i < sizeof SCALE_MARKS / sizeof SCALE_MARKS[0]; i++)
			if (SCALE_MARKS[i].label && (!compact || SCALE_MARKS[i].compact))
				scale_label(SCALE_MARKS[i].label, scale_x(2 * SCALE_MARKS[i].offset, right),
				            (uint8_t)(y + 4), label_right, reading && SCALE_MARKS[i].offset == 48 ? COLOR_TEXT : COLOR_DIM);
	} else if (reading != (previous != UI_SIGNAL_NONE))
		scale_label("9", scale_x(96, right), (uint8_t)(y + 4), label_right, reading ? COLOR_TEXT : COLOR_DIM);
	/* Leave the same one-pixel gap at each division, including the unlabelled ones. */
	for (unsigned i = 0; i + 1 < sizeof SCALE_MARKS / sizeof SCALE_MARKS[0]; i++) {
		int left = scale_x(2 * SCALE_MARKS[i].offset, right) + (i != 0);
		int next = scale_x(2 * SCALE_MARKS[i + 1].offset, right);
		scale_fill(left, next, end, old_end, y, SCALE_MARKS[i].offset < 48 ? COLOR_RX : COLOR_WARN);
		if (fresh && i)
			ST7735S_FillRect((uint8_t)(left - 1), y, 1, 3, COLOR_BG);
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
		UI_PrintString("dB", 110, 86, COLOR_DIM, COLOR_BG, 1);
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
	signal_cells(difference, before, 70, 86, COLOR_RX);
	ST7735S_FillRect((uint8_t)(x - 1), 96, 3, 4, delta < -2 * zoom || delta > 2 * zoom ? COLOR_WARN : COLOR_RX);
}

void UI_SignalView(uint32_t freq, char side, int16_t half_dbm, int16_t previous, int16_t reference, uint8_t zoom, bool full)
{
	char level[7], units[6] = "     ";
	int delta = signal_delta(freq, half_dbm);
	signal_units(units, delta);
	half_db_text(level, half_dbm, false);
	if (full) {
		char header[16] = "VFO A ";
		header[4] = side;
		UI_FormatFreq(header + 6, freq);
		UI_TitleBar(UI_Local("SIGNAL LEVEL"), 0);
		ST7735S_FillRect(0, BAR_H, LCD_WIDTH, LCD_HEIGHT - BAR_H, COLOR_BG);
		UI_PrintString(header, 19, 14, COLOR_TEXT, COLOR_BG, 1);
		UI_PrintString("dBm", 104, 41, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString(UI_Local(zoom ? "UP/DN ZOOM  MENU REF" : "UP/DN ZOOM  EXIT"), 4, 118, COLOR_DIM, COLOR_BG, 1);
	}
	UI_PrintString(level + 4, 77, 35, COLOR_TEXT, COLOR_BG, 2);
	level[4] = 0;
	UI_PrintString(level, 4, 28, COLOR_TEXT, COLOR_BG, 3);
	UI_PrintString(units, 8, 54, COLOR_RX, COLOR_BG, 2);
	draw_signal_scale(delta, signal_delta(freq, previous), 72, false, full);
	if (zoom)
		draw_signal_zoom(half_dbm - reference, previous - reference, zoom, full);
}

static void draw_signal_text(const UiSide_t *s, const UiSide_t *prev, uint8_t mode, uint8_t y, bool header_cleared)
{
	SignalText_t now, old;
	signal_text(&now, s);
	signal_text(&old, prev);
	if (mode != SQ3A_SIGNAL_S)
		signal_cells(now.dbm, old.dbm, SIGNAL_R - 8u * 6u, (uint8_t)(y + SIGNAL_Y), COLOR_TEXT);
	if (mode != SQ3A_SIGNAL_DBM)
		signal_cells(now.units, header_cleared ? "     " : old.units, SIGNAL_R - 5u * 6u, (uint8_t)(y + 2), COLOR_RX);
}

static void draw_mic(uint8_t y, int level, int old)
{
	const uint8_t step = (LCD_WIDTH - 2u * SCALE_LEFT) / UI_MIC_SEGS;
	for (int i = 0; i < UI_MIC_SEGS; i++) {
		bool lit = i < level;
		if (old >= 0 && lit == (i < old))
			continue;
		uint16_t color = !lit ? COLOR_FAINT : i * 6 >= UI_MIC_SEGS * 5 ? COLOR_TX
		                                  : i * 3 >= UI_MIC_SEGS * 2 ? COLOR_WARN : COLOR_RX;
		ST7735S_FillRect((uint8_t)(SCALE_LEFT + i * step), y, (uint8_t)(step - 1u), 3, color);
	}
}

static void draw_ago(const UiSide_t *s, uint8_t y)
{
	char b[7] = "      ";
	unsigned n = 0;

	while (s->since[n])
		n++;
	for (unsigned i = 0; i < n; i++)
		b[6u - n + i] = s->since[i];
	UI_PrintString(b, 91, y, s->since_new ? COLOR_RX : COLOR_DIM, COLOR_BG, 1);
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

static void draw_tags(const UiSide_t *s, uint8_t y, bool active, bool soft)
{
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

	ST7735S_FillRect(0, y, LCD_WIDTH, 9, COLOR_BG);
	x = tag_next(x, y, mode, c, gap, soft);
	if (!s->wfm) {                       /* WFM is receive only: no power letter, and no squelch */
		x = tag_next(x, y, s->narrow ? "N" : "W", c, gap, soft);
		x = tag_next(x, y, s->high_power ? "H" : "L", active && s->high_power ? COLOR_WARN : c, gap, soft);
	}
	if (s->shift)
		x = tag_next(x, y, s->shift > 0 ? "+" : "-", c, gap, soft);
	if (tone[0])
		tag_next(x, y, tone, c, gap, soft);
	if (!s->wfm)
		tag_next(sq_x, y, sq_x == LCD_WIDTH - 9 ? sq + 2 : sq, active ? COLOR_TEXT : COLOR_DIM, gap, soft);
}

/* Two 1-bit icons drawn together so that the TX text and its strike have their own colours. */
#define NOTX_RIGHT 126u

static void draw_no_tx(uint8_t y)
{
	const Icon_t *t = &ICON_NOTX_TEXT, *x = &ICON_NOTX_CROSS;
	uint8_t stride = (uint8_t)((t->w + 7u) / 8u);

	ST7735S_SetWindow((uint8_t)(NOTX_RIGHT - t->w), y, t->w, t->h);
	for (uint8_t row = 0; row < t->h; row++)
		for (uint8_t col = 0; col < t->w; col++) {
			unsigned i = row * stride + col / 8u, bit = 7u - col % 8u;
			ST7735S_PushPixel(x->bits[i] >> bit & 1u ? COLOR_TX : t->bits[i] >> bit & 1u ? COLOR_TEXT : COLOR_BG);
		}
	ST7735S_End();
}

static void draw_side(const UiMain_t *v, uint8_t n, bool full)
{
	const UiSide_t *s = &v->side[n], *o = &s_shown.side[n];
	bool active = v->active == n, was = s_shown.active == n;
	bool typing = active && v->entry[0], typed = was && s_shown.entry[0];
	uint8_t y = v->single ? SINGLE_Y : (uint8_t)(panel_y(n) - (!n && v->signal_readout));
	uint8_t big = v->single ? SINGLE_BIG : v->signal_readout ? PANEL_BIG : 14u;
	uint8_t tags = v->single ? SINGLE_TAGS : v->signal_readout ? PANEL_TAGS : 35u;
	char b[12];

	if (full || active != was || s->multiwatch != o->multiwatch) {
		const Icon_t *badge = s->multiwatch ? &ICON_SIDE_MULTI : n ? &ICON_SIDE_B : &ICON_SIDE_A;
		UI_DrawIcon(badge, 2, (uint8_t)(y + 1), s->multiwatch ? COLOR_WARN : active ? COLOR_ACCENT : COLOR_DIM, COLOR_BG);
		if (!v->single)
			ST7735S_FillRect(0, v->signal_readout ? (n ? 112u : 62u) : (uint8_t)(y + PANEL_H - 1),
			                 LCD_WIDTH, 1, active ? COLOR_ACCENT : COLOR_BAR);
	}
	if (full || active != was || differ(s->label, o->label))
		UI_PrintPadded(s->label[0] ? s->label : "VFO", 14, (uint8_t)(y + 2), active ? COLOR_TEXT : COLOR_DIM, COLOR_BG, 12);
	bool mic = v->mic && s->state == UI_STATE_TX;
	bool old_mic = s_shown.mic && o->state == UI_STATE_TX;
	bool scale = v->signal_readout && !mic;
	bool old_scale = s_shown.signal_readout && !old_mic;
	bool scaled = scale && s->signal_dbm != UI_SIGNAL_NONE;
	bool old_scaled = old_scale && o->signal_dbm != UI_SIGNAL_NONE;
	bool a = ago(s, v->signal_readout);
	bool old_a = ago(o, s_shown.signal_readout);
	bool bars = !mic && !scaled && !a && (!scale || s->state != UI_STATE_IDLE || s->meter > 0);
	bool old_bars = !old_mic && !old_scaled && !old_a && (!old_scale || o->state != UI_STATE_IDLE || o->meter > 0);
	bool changed = full || scaled != old_scaled || mic != old_mic || a != old_a || bars != old_bars;
	if (changed)
		ST7735S_FillRect(86, (uint8_t)(y + 1), 42, 9, COLOR_BG);
	if (a && (changed || differ(s->since, o->since) || s->since_new != o->since_new))
		draw_ago(s, (uint8_t)(y + 2));
	if (!a && (changed || s->state != o->state)) {
		uint8_t antenna_x = scaled ? 86u : 92u;
		if (s->state == UI_STATE_IDLE)
			ST7735S_FillRect(antenna_x, (uint8_t)(y + 1), 9, 9, COLOR_BG);
		else
			UI_DrawIcon(&ICON_STATE_ANTENNA, antenna_x, (uint8_t)(y + 1),
			            s->state == UI_STATE_TX ? COLOR_TX : COLOR_RX, COLOR_BG);
	}
	if (mic && changed)
		UI_PrintPadded(UI_Local("MIC"), 104, (uint8_t)(y + 2), COLOR_TX, COLOR_BG, 4);
	if (bars && (changed || s->meter != o->meter || s->state != o->state))
		draw_meter((uint8_t)(y + 1), s, changed ? 0 : o);
	if (!full && mic != old_mic)
		ST7735S_FillRect(0, (uint8_t)(y + SIGNAL_Y), LCD_WIDTH, old_scale ? 9 : 3, COLOR_BG);
	if (mic && (changed || v->mic != s_shown.mic))
		draw_mic((uint8_t)(y + SIGNAL_Y), v->mic - 1, changed ? -1 : s_shown.mic - 1);
	else if (scale && (changed || s->signal_dbm != o->signal_dbm || (scaled && s->freq != o->freq))) {
		const UiSide_t *reading = scaled ? s : 0;
		const UiSide_t *previous = !full && old_scaled ? o : 0;
		draw_signal_text(reading, previous, v->signal_readout, y, changed);
		draw_signal_scale(side_signal_delta(reading), side_signal_delta(previous), (uint8_t)(y + SIGNAL_Y),
		                  v->signal_readout != SQ3A_SIGNAL_S, full || !old_scale);
	}
	if (typing) {
		if (!full && !typed && o->rx_only)
			ST7735S_FillRect(0, (uint8_t)(y + big), LCD_WIDTH, 14, COLOR_BG);
		if (full || !typed || differ(v->entry, s_shown.entry))
			UI_PrintString(v->entry, 10, (uint8_t)(y + big), COLOR_WARN, COLOR_BG, 2);
	} else if (full || typed || active != was || (!s->big[0] && s->freq != o->freq) || differ(s->big, o->big) || s->state != o->state
	           || s->rx_only != o->rx_only) {
		uint8_t bx = s->rx_only ? 2u : 10u;
		unsigned width = s->rx_only ? NOTX_RIGHT - ICON_NOTX_TEXT.w - bx - 2u : LCD_WIDTH - bx - 2u;
		const char *t = s->big[0] ? s->big : UI_FormatFreq(b, s->freq);
		if (!full)                           /* clear the previous name and icon together */
			ST7735S_FillRect(0, (uint8_t)(y + big), LCD_WIDTH, 15, COLOR_BG);
		unsigned len = length(t);
		if (s->big[0] && UFONT_Ready() && len * UFONT_Width() <= width) {
			UFONT_Print(t, bx, (uint8_t)(y + big + (14u - UFONT_Height()) / 2u), freq_color(s, active), COLOR_BG,
			            (uint8_t)len);
		} else if (len <= 9) {                  /* large, 9 characters */
			char p[10];
			unsigned i = 0;
			for (; i < 9 && t[i]; i++)
				p[i] = t[i];
			for (; i < 9; i++)
				p[i] = ' ';
			p[9] = 0;
			UI_PrintString(p, bx, (uint8_t)(y + big), freq_color(s, active), COLOR_BG, 2);
		} else {
			/* too long for large: two lines of small text, split at the space nearest the middle (dropped), or
			 * half way through a name with no space */
			char l1[13], l2[13];
			unsigned cut = (len + 1) / 2, skip = 0, i;
			for (unsigned d = 0; d <= len / 2; d++) {
				if (cut >= d && cut - d > 0 && t[cut - d] == ' ') { cut -= d; skip = 1; break; }
				if (cut + d < len && t[cut + d] == ' ') { cut += d; skip = 1; break; }
			}
			for (i = 0; i < cut && i < 12; i++)
				l1[i] = t[i];
			l1[i] = 0;
			for (i = 0; cut + skip + i < len && i < 12; i++)
				l2[i] = t[cut + skip + i];
			l2[i] = 0;
			UI_PrintString(l1, bx, (uint8_t)(y + big), freq_color(s, active), COLOR_BG, 1);
			UI_PrintString(l2, bx, (uint8_t)(y + big + 8), freq_color(s, active), COLOR_BG, 1);
		}
		if (s->rx_only)
			draw_no_tx((uint8_t)(y + big + 1));
	}
	if (full || active != was || v->soft_tags != s_shown.soft_tags ||
	    s->am != o->am || s->narrow != o->narrow || s->wfm != o->wfm || s->high_power != o->high_power
	    || s->squelch != o->squelch
	    || differ(s->mode, o->mode)
	    || s->shift != o->shift || s->tone_kind != o->tone_kind || differ(s->tone, o->tone))
		draw_tags(s, (uint8_t)(y + tags), active, v->soft_tags);
}

/* ------------------------------------------------------------------------------------------- whole screen */
void UI_MainDraw(const UiMain_t *v, bool full)
{
	/* the one side shown has changed, or the layout has: everything again */
	if (v->single != s_shown.single || v->signal_readout != s_shown.signal_readout ||
	    (v->single && v->active != s_shown.active))
		full = true;
	if (full)
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	draw_status(v, full);
	if (v->single) {
		if (full)                            /* the line over the bottom text, where side B's panel ends */
			ST7735S_FillRect(0, PANEL_Y0 + 2 * PANEL_H + PANEL_GAP - 1, LCD_WIDTH, 1, COLOR_BAR);
		draw_side(v, v->active, full);
	} else {
		draw_side(v, 0, full);
		draw_side(v, 1, full);
	}
	if (full || differ(v->bottom, s_shown.bottom) || v->bottom_color != s_shown.bottom_color)
		UI_PrintPadded(v->bottom, 0, BOTTOM_Y + 2, v->bottom_color, COLOR_BG, 21);
	s_shown = *v;
}
