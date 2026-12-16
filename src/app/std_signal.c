/* Extended from the UV-5R-Mini-Apps meter (feb35944acd9829b64df3518bbebba12ce153145).
 * Licence: apps/sq3a/localization/LICENSE-UV5R-Mini-Apps.md. */
#ifndef SQ3A_EXTERNAL_METER
#define APP_USER APP_STD_SIGNAL
#endif
#include "app/userapp.h"
#include "ui/font.h"
#include "ui/lang.h"
#include "ui/signal_level.h"

#ifndef SYS_FEATURE_SIGNAL
#define SYS_FEATURE_SIGNAL 12u
typedef struct {
	uint16_t size, rev;
	uint8_t (*rate)(void);
	bool (*save)(uint8_t);
	void (*activity)(void);
} SignalFeature_t;
#endif

#define HISTORY_COUNT 120u
#define HISTORY_MS 500u
#define FLOOR_Y 109u
#define GRAPH_HEIGHT 32u
#define MIN_HALF_DBM (-260)

static const SignalFeature_t *s_feature;
static const StorageFeature_t *s_store;
static UiSignalLevel_t s_level;
static int16_t s_ref;
static uint32_t s_freq, s_sample, s_graph_at;
static char s_side;
static uint8_t s_history[HISTORY_COUNT], s_history_count, s_window, s_zoom;
static int8_t s_edit;
static bool s_details, s_full, s_tx;

static char receiving_side(void)
{
	char side = APP_Side();
	return APP_Vfo() == &gVfo ? side : side == 'A' ? 'B' : 'A';
}

static int s_delta(int level)
{
	return level + (s_freq < 3000000u ? 146 : 186);
}

static int bounded(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static unsigned length(const char *text)
{
	const char *end = text;
	while (*end)
		end++;
	return (unsigned)(end - text);
}

static void centered(const char *text, uint8_t y, uint16_t color, uint8_t scale)
{
	UI_PrintString(text, (uint8_t)((LCD_WIDTH - length(text) * 6u * scale) / 2u), y, color, COLOR_BG, scale);
}

static char *level_text(char *text, int halves)
{
	unsigned a = (unsigned)(halves < 0 ? -halves : halves);
	char *p = text;
	if (halves < 0)
		*p++ = '-';
	p = PutInt(p, (int)(a / 2u));
	*p++ = '.';
	*p++ = (a & 1u) ? '5' : '0';
	*p = 0;
	return p;
}

static void readout(int level, int before, bool full)
{
	char value[7], old[7], s[6] = "S9";
	int delta = s_delta(level), past = s_delta(before);
	unsigned size = (unsigned)(level_text(value, level) - value);
	unsigned old_size = (unsigned)(level_text(old, before) - old);
	uint8_t x = (uint8_t)((LCD_WIDTH - (12u * size + 24u)) / 2u);
	if (full || size != old_size) {
		if (!full)
			ST7735S_FillRect(0, 25, LCD_WIDTH, 16, COLOR_BG);
		uint8_t end = UI_PrintString(value, x, 25, COLOR_TEXT, COLOR_BG, 2);
		UI_PrintString(UI_UNIT_DBM, (uint8_t)(end + 6u), 31, COLOR_DIM, COLOR_BG, 1);
	} else {
		for (unsigned i = 0; i < size; i++)
			if (value[i] != old[i]) {
				char cell[2] = { value[i], 0 };
				UI_PrintString(cell, (uint8_t)(x + 12u * i), 25, COLOR_TEXT, COLOR_BG, 2);
			}
	}
	if (delta < 0)
		s[1] = (char)('0' + bounded(9 - (11 - delta) / 12, 0, 9));
	else if (delta >= 20) {
		s[2] = '+';
		PutInt(s + 3, bounded(delta / 20 * 10, 0, 60));
	}
	if (!full && (delta >= 20) != (past >= 20))
		ST7735S_FillRect(0, 44, LCD_WIDTH, 8, COLOR_BG);
	centered(s, 44, COLOR_RX, 1);
}

static unsigned bar_column(int delta) { return (unsigned)bounded(delta + 96, 0, 216) * 120u / 216u; }

static void scale_bar(int level, int before, bool full)
{
	static const uint8_t marks[] = { 0, 12, 24, 36, 48, 68, 88, 108 };
	static const char *const labels[] = { "1", "3", "5", "7", "9", "20", "40", "60" };
	unsigned end = bar_column(s_delta(level)), prior = full ? 0u : bar_column(s_delta(before));
	if (full) {
		ST7735S_FillRect(4, 55, 120, 4, COLOR_FAINT);
		for (unsigned i = 0; i < sizeof marks; i++)
			UI_PrintString(labels[i], (uint8_t)bounded((int)(4u + marks[i] * 120u / 108u) - 3, 4, 112),
			               62, i == 4u ? COLOR_TEXT : COLOR_DIM, COLOR_BG, 1);
	}
	for (unsigned i = end < prior ? end : prior; i < (end > prior ? end : prior);) {
		bool green = i < bar_column(0);
		unsigned next = end > prior && green && end > bar_column(0) ? bar_column(0) : end > prior ? end : prior;
		ST7735S_FillRect((uint8_t)(4u + i), 55, (uint8_t)(next - i), 4, end < prior ? COLOR_FAINT : green ? COLOR_RX : COLOR_WARN);
		i = next;
	}
}

static uint8_t graph_height(int level)
{
	/* Reserve two pixels for samples at or below the bottom of the scale. */
	return (uint8_t)(2 + bounded(level - MIN_HALF_DBM, 0, 180) * (GRAPH_HEIGHT - 2) / 180);
}

static void graph_col(unsigned x, uint8_t height, uint8_t old)
{
	if (height != old) {
		uint8_t high = height > old ? height : old;
		ST7735S_FillRect((uint8_t)(4u + x), (uint8_t)(FLOOR_Y - high), 1,
		                 height > old ? height - old : old - height, height > old ? COLOR_RX : COLOR_BG);
	}
}

static void draw_graph(bool visible, bool full, bool sample)
{
	if (visible && full)
		ST7735S_FillRect(4, FLOOR_Y, HISTORY_COUNT, 1, COLOR_DIM);

	/* Fill from the left with real samples. Scroll only after a full minute is present. */
	uint8_t previous_count = s_history_count;
	bool scroll = sample && previous_count == HISTORY_COUNT;
	if (sample && !scroll)
		s_history_count++;
	uint8_t next = graph_height(s_level.shown);
	for (unsigned i = 0; i < s_history_count; i++) {
		uint8_t old = i < previous_count ? s_history[i] : 0;
		if (sample && i + 1u == s_history_count)
			s_history[i] = next;
		else if (scroll)
			s_history[i] = s_history[i + 1u];
		if (visible)
			graph_col(i, s_history[i], full ? 0 : old);
	}
}

static void zoom_draw(int level, int before, bool full)
{
	int r = 2 * s_zoom;
	int x = 64 + bounded(level - s_ref, -r, r) * 58 / r;
	int old = 64 + bounded(before - s_ref, -r, r) * 58 / r;
	char value[12], *p = value;
	if (level > s_ref)
		*p++ = '+';
	level_text(p, level - s_ref);
	if (full) {
		centered(s_zoom == 3u ? "ZOOM 6 dB" : "ZOOM 12 dB", 76, COLOR_DIM, 1);
		ST7735S_FillRect(6, 105, 117, 2, COLOR_FAINT);
		for (int i = -s_zoom; i <= s_zoom; i++)
			ST7735S_FillRect((uint8_t)(64 + i * 58 / s_zoom), 106, 1, i ? 2 : 3, COLOR_DIM);
	} else if (old != x)
		ST7735S_FillRect((uint8_t)(old - 1), 101, 3, 4, COLOR_BG);
	UI_PrintPadded(value, 40, 88, COLOR_RX, COLOR_BG, 8);
	ST7735S_FillRect((uint8_t)(x - 1), 101, 3, 4, COLOR_RX);
}

static void rate_text(uint8_t window)
{
	char s[12];
	const char *text = UI_AppText("LIVE");
	if (window) {
		Put(PutInt(s, window * 100), " ms");
		text = s;
	}
	centered(text, 88, COLOR_TEXT, 1);
}

static void enter(void)
{
	s_feature = SYS_Feature(SYS_FEATURE_SIGNAL, 1);
	s_store = SYS_Feature(SYS_FEATURE_STORE, APPDATA_FEATURE_REV);
	s_window = s_feature ? s_feature->rate() : 3u;
	if (!s_feature && s_store) {
		uint8_t saved;
		if (s_store->load(1u, &saved, sizeof saved) == sizeof saved && saved <= 10u)
			s_window = saved;
	}
	s_freq = 0;
	s_history_count = 0;
	s_zoom = 0;
	s_edit = -1;
	s_details = false;
	s_full = true;
}

static void leave(void) {}

static AppsResult_t key(KEY_Code_t k)
{
	if (s_edit >= 0) {
		if (k == KEY_ACT_UP || k == KEY_ACT_DOWN)
			s_edit = (int8_t)((s_edit + (k == KEY_ACT_UP ? 1 : 10)) % 11);
		else if (k == KEY_ACT_MENU) {
			uint8_t rate = (uint8_t)s_edit;
			if (!s_feature || s_feature->save(rate))
				s_window = rate;
			if (!s_feature && s_store)
				s_store->save(1u, &rate, sizeof rate);
			s_edit = -1;
		} else if (k == KEY_ACT_EXIT)
			s_edit = -1;
		s_full = true;
		return APPS_STAY;
	}
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_EQUALS) {
		if (s_feature)
			s_details = !s_details;
		else
			s_zoom = 0;
	} else if (!s_details) {
		if (k == KEY_HASH || k == KEY_STAR)
			s_edit = (int8_t)s_window;
		else if (k == KEY_ACT_UP) {
			if (!s_zoom)
				s_ref = s_level.shown;
			s_zoom = s_zoom ? 3u : 6u;
		} else if (k == KEY_ACT_DOWN)
			s_zoom = s_zoom == 3u ? 6u : 0u;
		else if (k == KEY_ACT_MENU && s_zoom)
			s_ref = s_level.shown;
		else
			return APPS_STAY;
	}
	s_full = true;
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	uint32_t now = gAppsUptimeMs;
	char side = receiving_side();
	bool tune = s_freq != gVfo.freq || s_side != side;
	bool tx = RADIO_State() == RADIO_TX;
	bool update = tune || s_tx != tx || now - s_sample >= 40u;
	bool point = !tx && (tune || !s_history_count || now - s_graph_at >= HISTORY_MS);
	int16_t before = s_level.shown;

	full |= s_full || tune || s_tx != tx;
	s_full = false;
	s_tx = tx;
	if (tune) {
		s_freq = gVfo.freq;
		s_side = side;
		s_history_count = 0;
	}
	if (update && !tx) {
		s_sample = now;
		UI_DisplayHalfDbm(&s_level, (int16_t)((int)RADIO_Rssi() - 320), now, s_window, tune);
		if (tune)
			s_ref = s_level.shown;
	}
	if (point)
		s_graph_at = now;
	if (s_details) {
		if (full)
			s_feature->activity();
		if (point)
			draw_graph(false, false, true);
		return APPS_STAY;
	}
	if (full) {
		char header[16] = "VFO A ";
		header[4] = s_side;
		UI_FormatFreq(header + 6, s_freq);
		Clear(UI_AppName("SIGNAL METER"), "");
		centered(header, 14, COLOR_TEXT, 1);
		if (s_edit >= 0) {
			centered(UI_AppText("AVERAGING"), 76, COLOR_DIM, 1);
			rate_text((uint8_t)s_edit);
			centered(UI_AppText("MENU OK  EXIT BACK"), 118, COLOR_DIM, 1);
		} else
			centered(UI_AppText(s_zoom ? "MENU REF  * AVG" : "UP/DN ZOOM  * AVG"), 118, COLOR_DIM, 1);
	}
	if (full || before != s_level.shown) {
		readout(s_level.shown, before, full);
		scale_bar(s_level.shown, before, full);
	}
	bool graph = !s_zoom && s_edit < 0;
	if (s_zoom && s_edit < 0 && (full || before != s_level.shown))
		zoom_draw(s_level.shown, before, full);
	if (point || (graph && full))
		draw_graph(graph, full, point);
	return APPS_STAY;
}

USER_APP_FULL("SIGNAL METER", enter, key, tick, leave, false, true,
              "UP/DN  ZOOM\nMENU  SET REFERENCE\n* OR #  AVERAGING\n=  RX/TX HISTORY\nEXIT  BACK", 0);
