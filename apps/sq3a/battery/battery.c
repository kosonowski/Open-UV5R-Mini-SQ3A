#include "app/userapp.h"
#include "app/battery_stats.h"
#include "ui/lang.h"

#define APP_VERSION "1.0"

enum { STATUS, HISTORY, USAGE, CALIBRATION, PAGES };
static uint8_t page;
static uint16_t refresh_ms;
static BatteryStats_t last;

static const char *label(const char *pl, const char *en) { return last.polish ? pl : en; }

#define BG THEME_DrawColor(THEME_BG)
#define TEXT THEME_DrawColor(THEME_TEXT)
#define DIM THEME_DrawColor(THEME_DIM)
#define FAINT THEME_DrawColor(THEME_FAINT)
#define INFO THEME_DrawColor(THEME_INFO)
#define GREEN THEME_DrawColor(THEME_RX)
#define YELLOW THEME_DrawColor(THEME_WARN)

static void line(unsigned y, const char *text, uint16_t fg)
{
	UI_PrintPadded(text, 2, (uint8_t)y, fg, BG, 21);
}

static char *pc(char *to, unsigned value)
{
	return Put(PutInt(to, (int)value), "%");
}

static char *clock_time(char *to, uint32_t seconds)
{
	if (seconds >= 360000u)
		return Put(PutInt(to, (int)(seconds / 86400u)), " D");
	to = PutInt(to, (int)(seconds / 3600u));
	*to++ = ':';
	*to++ = (char)('0' + seconds / 600u % 6u);
	*to++ = (char)('0' + seconds / 60u % 10u);
	*to++ = ':';
	*to++ = (char)('0' + seconds / 10u % 6u);
	*to++ = (char)('0' + seconds % 10u);
	*to = 0;
	return to;
}

static void status(const BatteryStats_t *s)
{
	char b[24];
	char *p = s->millivolts ? pc(b, s->percent) : Put(b, "--");
	while (p < b + 4)
		*p++ = ' ';
	*p = 0;
	UI_PrintString(b, 3, 29, s->millivolts && s->percent <= 10u ? YELLOW : GREEN, BG, 3);

	p = Put(b, label("NAPI" PL_E "CIE  ", "VOLTAGE  "));
	if (s->millivolts) {
		p = PutInt(p, s->millivolts / 1000u);
		*p++ = last.polish ? ',' : '.';
		*p++ = (char)('0' + s->millivolts / 100u % 10u);
		*p++ = (char)('0' + s->millivolts / 10u % 10u);
		Put(p, " V");
	} else
		Put(p, "--");
	line(60, b, TEXT);
	line(80, label("SZAC. CZAS PRACY", "EST. TIME LEFT"), INFO);
	if (s->charging)
		line(93, label(PL_L "ADOWANIE", "CHARGING"), GREEN);
	else if (!s->remaining_minutes)
		line(93, label("BRAK TRENDU SPADKU", "NO DISCHARGE TREND"), DIM);
	else {
		p = b;
		if (s->remaining_minutes >= 60u)
			p = Put(PutInt(p, (int)(s->remaining_minutes / 60u)), " H ");
		Put(PutInt(p, (int)(s->remaining_minutes % 60u)), " MIN");
		line(93, b, TEXT);
	}
}

static void history(const BatteryStats_t *s)
{
	static const uint8_t LEFT = 23, RIGHT = 124, TOP = 31, BOTTOM = 92;
	ST7735S_FillRect(0, 25, LCD_WIDTH, 74, BG);
	UI_PrintString("100", 2, TOP - 3, DIM, BG, 1);
	UI_PrintString("50", 8, (TOP + BOTTOM) / 2u - 3u, DIM, BG, 1);
	UI_PrintString("0", 14, BOTTOM - 3, DIM, BG, 1);
	for (unsigned i = 0; i < 3u; i++)
		ST7735S_FillRect(LEFT, (uint8_t)(TOP + i * (BOTTOM - TOP) / 2u), RIGHT - LEFT + 1u, 1, FAINT);
	unsigned previous_x = 0, previous_y = 0;
	unsigned intervals = s->count > 1u ? s->count - 1u : 0;
	bool have_samples = false;
	for (unsigned i = 0; i < s->count; i++) {
		uint8_t p = s->history[i];
		if (p == BATTERY_HISTORY_GAP) {
			previous_x = 0;
			continue;
		}
		unsigned x = intervals ? LEFT + i * (RIGHT - LEFT) / intervals : RIGHT;
		unsigned y = BOTTOM - (p & 127u) * (BOTTOM - TOP) / 100u;
		have_samples = true;
		uint16_t fg = p & BATTERY_HISTORY_CHARGE ? INFO : GREEN;
		if (previous_x) {
			unsigned top = y < previous_y ? y : previous_y;
			unsigned height = y < previous_y ? previous_y - y : y - previous_y;
			ST7735S_FillRect((uint8_t)previous_x, (uint8_t)previous_y, (uint8_t)(x - previous_x + 1u), 1, fg);
			ST7735S_FillRect((uint8_t)x, (uint8_t)top, 1, (uint8_t)(height + 1u), fg);
		}
		ST7735S_FillRect((uint8_t)x, (uint8_t)y, 2, 2, fg);
		previous_x = x;
		previous_y = y;
	}
	if (!have_samples)
		UI_PrintPadded(label("ZBIERAM DANE", "COLLECTING DATA"), 26, 56, DIM, BG, 16);
	char b[22];
	Put(PutInt(Put(b, label("ZAKRES  ", "SPAN  ")), (int)(intervals * BATTERY_HISTORY_MINUTES)), " MIN");
	line(101, intervals ? b : label("PR" PL_O "BKA CO 5 MIN", "SAMPLE EVERY 5 MIN"), DIM);
}

static void usage(const BatteryStats_t *s)
{
	static const BatteryUse_t modes[] = { BATTERY_USE_TX, BATTERY_USE_RX, BATTERY_USE_IDLE };
	const char *const names[] = { label("NAD. ", "TX  "), label("ODB. ", "RX  "), label("CZUWANIE ", "STANDBY  ") };
	const uint16_t colors[] = { THEME_DrawColor(THEME_TX), GREEN, INFO };
	uint32_t total = s->seconds[BATTERY_USE_TX] + s->seconds[BATTERY_USE_RX] + s->seconds[BATTERY_USE_IDLE];
	for (unsigned i = 0; i < sizeof modes / sizeof modes[0]; i++) {
		char b[22], pct[5];
		uint32_t seconds = s->seconds[modes[i]];
		unsigned share = total ? (unsigned)((uint64_t)seconds * 100u / total) : 0;
		char *p = clock_time(Put(b, names[i]), seconds);
		unsigned digits = (unsigned)(pc(pct, share) - pct);
		while (p < b + 21u - digits)
			*p++ = ' ';
		Put(p, pct);
		uint8_t y = (uint8_t)(29u + 23u * i), w = (uint8_t)(share * 124u / 100u);
		line(y, b, TEXT);
		if (w)
			ST7735S_FillRect(2, (uint8_t)(y + 10u), w, 4, colors[i]);
		if (w < 124u)
			ST7735S_FillRect((uint8_t)(2u + w), (uint8_t)(y + 10u), (uint8_t)(124u - w), 4, FAINT);
	}
	line(101, label("CZAS OD W" PL_L PL_A "CZENIA", "TIME SINCE POWER ON"), DIM);
}

static void calibration(const BatteryStats_t *s)
{
	char b[24];
	line(29, s->factory ? label("PROGI FABRYCZNE", "FACTORY THRESHOLDS") : label("SKALA ZAST" PL_E "PCZA", "FALLBACK SCALE"), INFO);
	if (s->millivolts) {
		pc(Put(b, label("BAZOWY  ", "BASE    ")), s->base_percent);
		line(44, b, TEXT);
		pc(Put(b, label("WSKAZANIE  ", "DISPLAYED  ")), s->percent);
		line(55, b, TEXT);
	} else {
		line(44, label("BRAK POMIARU", "NO READING"), DIM);
		line(55, "", DIM);
	}
	Put(pc(Put(b, label("PE" PL_L "NA  ", "FULL AT  ")), s->full), " > 100%");
	line(70, b, TEXT);
	if (s->reference) {
		pc(Put(pc(Put(b, label("PUNKT  ", "POINT  ")), s->reference), " > "), s->reference_percent);
		line(84, b, TEXT);
	} else
		line(84, label("BRAK PUNKTU R" PL_E "CZNEGO", "NO MANUAL POINT"), DIM);
	line(101, label("SYSTEM > KALIBRACJA", "SYSTEM > BATTERY CAL"), DIM);
}

static void draw(const BatteryStats_t *s, bool full)
{
	if (full || s->polish != last.polish) {
		full = true;
		last.polish = s->polish;
		char right[] = { (char)('1' + page), '/', '4', 0 };
		const char *const titles[] = {
			label("STAN", "STATUS"), label("HISTORIA (%)", "HISTORY (%)"),
			label("CZAS PRACY", "USAGE"), label("KALIBRACJA", "CALIBRATION")
		};
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, BG);
		UI_TitleBar(label("BATERIA", "BATTERY"), right);
		line(15, titles[page], INFO);
		line(118, label("G" PL_O "RA/D" PL_O PL_L "  EXIT", "UP/DOWN    EXIT"), DIM);
	}
	if (page == STATUS)
		status(s);
	else if (page == HISTORY) {
		bool changed = full || last.count != s->count;
		for (unsigned i = 0; !changed && i < s->count; i++)
			changed = last.history[i] != s->history[i];
		if (changed)
			history(s);
	} else if (page == USAGE)
		usage(s);
	else
		calibration(s);
	last = *s;
}

static void enter(void)
{
	page = STATUS;
	refresh_ms = 0;
}

static void leave(void) {}

static AppsResult_t key(KEY_Code_t key)
{
	if (key == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (key == KEY_ACT_UP || key == KEY_ACT_DOWN) {
		BatteryStats_t s;
		page = (uint8_t)((page + (key == KEY_ACT_UP ? PAGES - 1u : 1u)) % PAGES);
		BATTERY_StatsRead(&s);
		draw(&s, true);
	}
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	refresh_ms = (uint16_t)(refresh_ms + APP_TICK_MS);
	if (full || refresh_ms >= 1000u) {
		BatteryStats_t s;
		refresh_ms = 0;
		BATTERY_StatsRead(&s);
		draw(&s, full);
	}
	return APPS_STAY;
}

USER_APP_FULL("BATTERY", enter, key, tick, leave, false, true,
              "UP/DOWN: PAGES\nEXIT: BACK", 0);
