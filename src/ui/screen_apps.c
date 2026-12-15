/* Open-UV5R-Mini: the apps' screens. See ui/screen_apps.h. */
#include "ui/screen_apps.h"
#include "app/apps.h"
#include "ui/signal_level.h"
#include "driver/st7735s.h"
#include "ui/helper.h"
#include "ui/lang.h"
#include "ui/theme.h"
#include "ui/status.h"

static unsigned text_len(const char *s)
{
	unsigned n = 0;
	while (s && s[n])
		n++;
	return n;
}

/* F, the title, the app's own text and the battery, as on every screen (ui/status.h) */
static void title_bar(const char *title, const char *right)
{
	UI_TitleBar(title, right);
}

/* ------------------------------------------------------------------------------------------- spectrum */
void UI_SpectrumFrame(const char *step, const char *left, const char *centre, const char *right)
{
	ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	title_bar("SPECTRUM", step);
	ST7735S_FillRect(0, (uint8_t)(UI_SPECTRUM_TOP + UI_SPECTRUM_H), LCD_WIDTH, 1, COLOR_DIM);
	UI_PrintString(left, 0, 99, COLOR_DIM, COLOR_BG, 1);
	UI_PrintString(centre, (uint8_t)(64 - 3 * text_len(centre)), 99, COLOR_TEXT, COLOR_BG, 1);
	UI_PrintString(right, (uint8_t)(128 - 6 * text_len(right)), 99, COLOR_DIM, COLOR_BG, 1);
	for (uint8_t i = 0; i < UI_SPECTRUM_N; i++)
		UI_SpectrumBar(i, 0, false);
}

void UI_SpectrumPeak(const char *text, bool warn)
{
	UI_PrintPadded(text, 0, 113, warn ? COLOR_WARN : COLOR_INFO, COLOR_BG, 21);
}

void UI_SpectrumBar(uint8_t i, uint8_t h, bool peak)
{
	uint8_t x = (uint8_t)(i * (LCD_WIDTH / UI_SPECTRUM_N)), w = LCD_WIDTH / UI_SPECTRUM_N;

	if (i >= UI_SPECTRUM_N)
		return;
	if (h > UI_SPECTRUM_H)
		h = UI_SPECTRUM_H;
	if (h < UI_SPECTRUM_H)
		ST7735S_FillRect(x, UI_SPECTRUM_TOP, w, (uint8_t)(UI_SPECTRUM_H - h), COLOR_BG);
	if (i == UI_SPECTRUM_N / 2 && h < UI_SPECTRUM_H - 4)   /* the centre, where the VFO is: a tick at the top */
		ST7735S_FillRect(x, UI_SPECTRUM_TOP, w, 4, COLOR_DIM);
	if (h)
		ST7735S_FillRect(x, (uint8_t)(UI_SPECTRUM_TOP + UI_SPECTRUM_H - h), w, h, peak ? COLOR_WARN : COLOR_RX);
}

/* ------------------------------------------------------------------------------------------- signal meter */
static UiMeter_t s_meter_shown;
static UiSignalLevel_t s_meter_level;

static int differ(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a != *b;
}

static uint8_t meter_x(int16_t dbm)                /* -130..-40 dBm across 4..124 */
{
	int v = dbm < -130 ? -130 : dbm > -40 ? -40 : dbm;
	return (uint8_t)(4 + (v + 130) * 120 / 90);
}

/* A sign and up to three digits. Leave each digit in its own opaque cell, even across -100 / -99. */
static void meter_number(char text[5], int16_t dbm)
{
	unsigned v = (unsigned)(dbm < 0 ? -dbm : dbm);
	unsigned digits = v >= 100 ? 3 : v >= 10 ? 2 : 1;
	for (unsigned i = 0; i < 4 - digits; i++)
		text[i] = ' ';
	if (dbm < 0)
		text[3 - digits] = '-';
	UI_FormatDec(text + 4 - digits, v, (uint8_t)digits);
}

static void meter_digits(int16_t dbm, int16_t prev, uint8_t x, uint8_t y, uint8_t scale, uint16_t color, bool all)
{
	char now[5], old[5];
	meter_number(now, dbm);
	meter_number(old, prev);
	for (unsigned i = 0; i < 4; i++) {
		if (all || now[i] != old[i]) {
			char cell[2] = { now[i], 0 };
			UI_PrintString(cell, (uint8_t)(x + i * 6 * scale), y, color, COLOR_BG, scale);
		}
	}
}

/* Keep the two-pixel peak inside the track, separated from the fill by a dark edge. */
static uint16_t meter_color(int x, int end, int peak)
{
	peak = peak < 5 ? 5 : peak > 123 ? 123 : peak;
	if (x == peak - 1 || x == peak)
		return COLOR_TEXT;
	if (x == peak - 2 || x == peak + 1)
		return COLOR_BG;
	if (x >= end)
		return COLOR_FAINT;
	return x < meter_x(-93) ? COLOR_RX : COLOR_WARN;
}

static void meter_bar(int16_t dbm, int16_t peak_dbm, const UiMeter_t *o, bool full)
{
	int end = meter_x(dbm), peak = meter_x(peak_dbm);
	int old_end = meter_x(o->dbm), old_peak = meter_x(o->peak_dbm);
	/* Coalesce adjacent changes into a single LCD window. A steady peak is never erased. */
	for (int x = 4; x < 124; ) {
		uint16_t color = meter_color(x, end, peak);
		int start = x++;
		if (!full && color == meter_color(start, old_end, old_peak))
			continue;
		while (x < 124 && color == meter_color(x, end, peak) &&
		       (full || color != meter_color(x, old_end, old_peak)))
			x++;
		ST7735S_FillRect((uint8_t)start, 48, (uint8_t)(x - start), 8, color);
	}
}

static uint8_t meter_height(const UiMeter_t *m, int i)
{
	return i >= m->hist_n ? 0 : m->hist[i] > 50 ? 50 : m->hist[i];
}

void UI_MeterDraw(const UiMeter_t *m, bool full)
{
	const UiMeter_t *o = &s_meter_shown;
	bool title_changed = differ(m->left, o->left) || differ(m->right, o->right);
	int16_t dbm = UI_StableDbm(&s_meter_level, m->dbm, gAppsUptimeMs, full || title_changed || m->tx != o->tx);
	char sunits[sizeof m->sunits];
	const char *units_at_level = dbm == m->dbm ? m->sunits : o->sunits;
	for (unsigned i = 0; i < sizeof sunits; i++)
		sunits[i] = units_at_level[i];

	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		ST7735S_FillRect(81, 16, 1, 24, COLOR_FAINT);
		UI_PrintString("DBM", 95, 17, COLOR_TEXT, COLOR_BG, 1);
		ST7735S_FillRect(0, 59, LCD_WIDTH, 1, COLOR_BAR);
		ST7735S_FillRect(0, 112, LCD_WIDTH, 1, COLOR_BAR);
	}
	if (full || title_changed)
		title_bar(m->left, m->right);
	if (full || dbm != o->dbm || m->open != o->open || m->tx != o->tx) {
		if (m->tx)
			UI_PrintString(" TX ", 4, 16, COLOR_TX, COLOR_BG, 3);
		else
			meter_digits(dbm, o->dbm, 4, 16, 3, m->open ? COLOR_RX : COLOR_TEXT,
			             full || o->tx || m->open != o->open);
	}
	if (full || differ(sunits, o->sunits)) {
		char units[7] = "      ";
		unsigned start = text_len(sunits) <= 2 ? 2 : 0;
		for (unsigned i = 0; i < 6 - start && sunits[i]; i++)
			units[start + i] = sunits[i];
		UI_PrintString(units, 87, 31, COLOR_INFO, COLOR_BG, 1);
	}
	if (full || dbm != o->dbm || m->peak_dbm != o->peak_dbm)
		meter_bar(dbm, m->peak_dbm, o, full);

	/* The middle of a scrolling graph can change even when both endpoints stay the same. */
	for (int i = 0; i < UI_METER_HIST; i++) {
		uint8_t h = meter_height(m, i), old = full ? 0 : meter_height(o, i);
		if (h != old) {
			uint8_t top = h > old ? h : old;
			ST7735S_FillRect((uint8_t)(2 + i), (uint8_t)(111 - top), 1,
			                 (uint8_t)(h > old ? h - old : old - h), h > old ? COLOR_ACCENT : COLOR_BG);
		}
	}
	if (m->bottom[0]) {
		if (full || differ(m->bottom, o->bottom))
			UI_PrintPadded(m->bottom, 2, 116, COLOR_WARN, COLOR_BG, 21);
	} else {
		bool restore = full || o->bottom[0];
		if (restore)
			UI_PrintPadded(UI_Local("PEAK"), 2, 116, COLOR_DIM, COLOR_BG, 5);
		if (restore || m->peak_dbm != o->peak_dbm)
			meter_digits(m->peak_dbm, o->peak_dbm, 32, 116, 1, COLOR_TEXT, restore);
		if (!full && o->bottom[0])
			ST7735S_FillRect(56, 116, 12, 8, COLOR_BG);
		if (restore || m->tick_sound != o->tick_sound)
			UI_PrintPadded(UI_Local(m->tick_sound ? "TICK ON" : "TICK OFF"), 68, 116, COLOR_DIM, COLOR_BG, 10);
	}
	s_meter_shown = *m;
	s_meter_shown.dbm = dbm;
	for (unsigned i = 0; i < sizeof sunits; i++)
		s_meter_shown.sunits[i] = sunits[i];
}

/* ------------------------------------------------------------------------------------------- info page */
void UI_InfoDraw(const UiInfo_t *p, bool full)
{
	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		title_bar(p->title, 0);
	}
	for (int r = 0; r < UI_INFO_ROWS; r++) {
		uint8_t y = (uint8_t)(15 + 11 * r);
		if (!p->label[r])
			continue;
		if (full)
			UI_PrintString(p->label[r], 2, y, COLOR_DIM, COLOR_BG, 1);
		UI_PrintPadded(p->value[r] ? p->value[r] : "", 56, y, COLOR_TEXT, COLOR_BG, 12);
	}
	if (full && p->hint)
		UI_PrintString(p->hint, 2, 118, COLOR_DIM, COLOR_BG, 1);
}

/* ------------------------------------------------------------------------------------------- games */
void UI_GameFrame(const char *title)
{
	ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	title_bar(title, 0);
	/* the board: UI_GAME_W x UI_GAME_H cells from (1, 12), with a frame round it */
	ST7735S_FillRect(0, 11, LCD_WIDTH, 1, COLOR_DIM);
	ST7735S_FillRect(0, (uint8_t)(12 + UI_GAME_H * UI_GAME_CELL), LCD_WIDTH, 1, COLOR_DIM);
}

void UI_GameCell(uint8_t x, uint8_t y, uint16_t color)
{
	if (x >= UI_GAME_W || y >= UI_GAME_H)
		return;
	ST7735S_FillRect((uint8_t)(1 + x * UI_GAME_CELL), (uint8_t)(12 + y * UI_GAME_CELL), UI_GAME_CELL - 1,
	                 UI_GAME_CELL - 1, color);
}

void UI_GameScore(const char *text)
{
	UI_TitleRight(text, COLOR_WARN);
}

/* ------------------------------------------------------------------------------------------- FM radio */
static UiFm_t s_fm_shown;

static UiRds_t s_rds_shown;

void UI_RdsDraw(const UiRds_t *r, bool full)
{
	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		title_bar("RDS", r->right);
	} else if (differ(r->right, s_rds_shown.right))
		title_bar("RDS", r->right);
	for (int i = 0; i < UI_RDS_LINES; i++)
		if (full || differ(r->line[i], s_rds_shown.line[i]))
			UI_PrintPadded(r->line[i], 2, (uint8_t)(13 + 9 * i), i >= 8 && i <= 10 ? COLOR_INFO : COLOR_TEXT,
			               COLOR_BG, 21);
	s_rds_shown = *r;
}

void UI_FmDraw(const UiFm_t *f, bool full)
{
	const UiFm_t *o = &s_fm_shown;

	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		ST7735S_FillRect(0, 112, LCD_WIDTH, 1, COLOR_BAR);
	}
	if (full || f->stereo != o->stereo)
		title_bar(UI_Local("FM RADIO"), f->stereo ? "STEREO" : "MONO");
	if (full || differ(f->freq, o->freq)) {
		unsigned n = text_len(f->freq);
		ST7735S_FillRect(0, 16, LCD_WIDTH, 24, COLOR_BG);
		UI_PrintString(f->freq, (uint8_t)(n * 18u < 100u ? (100u - n * 18u) / 2u : 0u), 16, COLOR_TEXT, COLOR_BG, 3);
		UI_PrintString("MHZ", 104, 30, COLOR_DIM, COLOR_BG, 1);
	}
	if (full || f->level != o->level) {
		uint8_t w = (uint8_t)(f->level > 100 ? 120 : f->level * 120u / 100u);
		ST7735S_FillRect(4, 46, 120, 8, COLOR_FAINT);
		if (w)
			ST7735S_FillRect(4, 46, w, 8, COLOR_RX);
	}
	if (full || f->vol != o->vol) {
		char b[8] = "VOL ";
		const char *vol = UI_Local("VOL ");
		for (unsigned i = 0; i < 4u; i++)
			b[i] = vol[i];
		b[4] = (char)('0' + f->vol / 10u);
		b[5] = (char)('0' + f->vol % 10u);
		b[6] = 0;
		UI_PrintPadded(b, 4, 60, COLOR_INFO, COLOR_BG, 8);
	}
	for (int i = 0; i < 3; i++)
		if (full || differ(f->diag[i], o->diag[i]))
			UI_PrintPadded(f->diag[i], 2, (uint8_t)(74 + 11 * i), COLOR_DIM, COLOR_BG, 21);
	if (!f->diag[0][0] && !f->diag[1][0] && !f->diag[2][0]) {   /* RDS where the diagnostics would be */
		if (full || differ(f->ps, o->ps)) {
			unsigned n = text_len(f->ps);
			while (n && f->ps[n - 1u] == ' ')   /* centred on the name, not its padding */
				n--;
			ST7735S_FillRect(0, 72, LCD_WIDTH, 18, COLOR_BG);
			UI_PrintString(f->ps, (uint8_t)(n * 12u < LCD_WIDTH ? (LCD_WIDTH - n * 12u) / 2u : 0u), 74, COLOR_TEXT,
			               COLOR_BG, 2);
		}
		if (full || differ(f->rt, o->rt))
			UI_PrintPadded(f->rt, 2, 96, COLOR_INFO, COLOR_BG, 21);
	}
	if (full || differ(f->bottom, o->bottom) || f->bottom_warn != o->bottom_warn)
		UI_PrintPadded(f->bottom, 2, 116, f->bottom_warn ? COLOR_WARN : COLOR_DIM, COLOR_BG, 21);
	s_fm_shown = *f;
}
