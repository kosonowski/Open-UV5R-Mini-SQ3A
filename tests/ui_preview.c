/* PC preview of the screens: src/ui/screen_main.c and screen_menu.c drawn into a framebuffer through a stand-in LCD, for a few
 * made-up scenes. tests/ui_preview.py builds it, checks the drawing stays on screen, and writes PNGs. */
#include <stdio.h>
#include <string.h>
#include "driver/extflash.h"
#include "driver/st7735s.h"
#include "ui/screen_main.h"
#include "ui/screen_menu.h"
#include "ui/screen_apps.h"
#include "ui/signal_level.h"
#include "ui/theme.h"
#include "ui/status.h"
#include "ui/helper.h"
#include "ui/lang.h"
#include "app/apps.h"
#include "app/app.h"
#include "app/keys.h"
#include "driver/system.h"

/* no font installed: the previews draw channel names with the built-in font */
void EXTFLASH_Read(uint32_t addr, uint8_t *b, uint32_t n) { (void)addr; memset(b, 0xFF, n); }
unsigned THEME_FontGet(void) { return 0; }
unsigned THEME_SysFontGet(void) { return 0; }
uint16_t THEME_DrawColor(unsigned role)
{
	static const uint16_t colors[THEME_COUNT] = {
		COLOR_BG, COLOR_BAR, COLOR_TEXT, COLOR_DIM, COLOR_FAINT,
		COLOR_ACCENT, COLOR_INFO, COLOR_RX, COLOR_TX, COLOR_WARN,
	};
	return role < THEME_COUNT ? colors[role] : 0;
}

bool test_pins[128];
Sq3aPrefs_t gSq3a;
static uint16_t fb[LCD_HEIGHT][LCD_WIDTH];
static uint8_t wx, wy, ww, wh;
static unsigned wpos, bad, drawn;        /* drawn: pixels written since it was last set to 0 */

void ST7735S_SetWindow(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
	if (!w || !h || x + w > LCD_WIDTH || y + h > LCD_HEIGHT) {
		bad++;
		printf("off screen: window %u,%u %ux%u\n", x, y, w, h);
	}
	wx = x; wy = y; ww = w; wh = h; wpos = 0;
}

void ST7735S_PushPixel(uint16_t c)
{
	unsigned x = wx + wpos % ww, y = wy + wpos / ww;
	if (wpos >= (unsigned)ww * wh || x >= LCD_WIDTH || y >= LCD_HEIGHT)
		bad++;
	else
		fb[y][x] = c;
	drawn++;
	wpos++;
}

void ST7735S_End(void)
{
	if (wpos != (unsigned)ww * wh) {
		bad++;
		printf("window %u,%u %ux%u ended after %u pixels\n", wx, wy, ww, wh, wpos);
	}
}

void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t c)
{
	ST7735S_SetWindow(x, y, w, h);
	for (unsigned n = (unsigned)w * h; n; n--)
		ST7735S_PushPixel(c);
}

/* the WEATHER and HEARD apps (the real files) with a made-up receiver and list */
uint16_t gAppTickMs = 10;
uint32_t gAppsUptimeMs = 400000u, gAppsTune;
int      gAppsChannel;
static uint32_t listening;
void     RADIO_ProbeBegin(void) {}
void     RADIO_ProbeEnd(void) {}
void     RADIO_ProbeListen(uint32_t f) { listening = f; }
uint16_t RADIO_ProbeLevel(void) { return 150; }
static unsigned probe_n;
uint16_t RADIO_ProbeRssi(uint32_t f, uint16_t us)
{
	(void)us;
	if (f >= 14600000u && f < 14700000u) {   /* for the WATERFALL: noise, a steady carrier, two that come and go */
		unsigned t = probe_n++ / 64u, x = (f - 14600000u) / 1250u;
		unsigned n = 60u + (probe_n * 2654435761u >> 28) / 2u;
		if (x == 60u || (x >= 37u && x <= 39u && t % 24u > 13u) || (x >= 70u && x <= 71u && t % 17u < 6u))
			return (uint16_t)(n + (x == 38u ? 56u : x == 37u || x == 39u ? 24u : 44u));
		return (uint16_t)n;
	}
	return f == 16247500u ? 150 : 60;
}
void     RADIO_Beep(uint16_t hz, uint16_t ms) { (void)hz; (void)ms; }
uint16_t RADIO_StepAt(uint8_t i) { (void)i; return 1250; }
uint8_t  RADIO_StepN(void) { return 8; }
Vfo_t    gVfo;
void     SYSTEM_WatchdogClear(void) {}
char *APPS_PutInt(char *b, int v) { return b + sprintf(b, "%d", v); }
char *APPS_FormatMhz(char *b, uint32_t f) { return b + sprintf(b, "%u.%03u", (unsigned)(f / 100000u), (unsigned)(f / 100u % 1000u)); }
static int n_heard = 4;
void APP_TimerSet(uint8_t which, const AppTimer_t *t) { (void)which; (void)t; }
bool APP_Heard(int i, Reception_t *h)
{
	static const Reception_t H[4] = { { 46256250u, 395000u, 4000u, -1, 0 }, { 14652000u, 370000u, 63000u, -1, 1 },
	                                  { 46271250u, 200000u, 12000u, 21, 0 }, { 14694000u, 20000u, 125000u, 998, 1 } };
	if (i < 0 || i >= n_heard)
		return false;
	*h = H[i];
	return true;
}
void APP_HeardClear(void) { n_heard = 0; }

static void dump_pixel(FILE *f, uint16_t c)
{
	unsigned char px[3] = { (unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2),
	                        (unsigned char)((c & 31) << 3) };
	fwrite(px, 1, sizeof px, f);
}

static void dump(const char *path)
{
	FILE *f = fopen(path, "wb");
	fprintf(f, "P6\n%d %d\n255\n", LCD_WIDTH, LCD_HEIGHT);
	for (int y = 0; y < LCD_HEIGHT; y++)
		for (int x = 0; x < LCD_WIDTH; x++)
			dump_pixel(f, fb[y][x]);
	fclose(f);
}

static void side(UiSide_t *s, uint32_t f, const char *label, int tone_kind, const char *tone)
{
	memset(s, 0, sizeof *s);
	s->freq = f;
	strcpy(s->label, label);
	s->tone_kind = (uint8_t)tone_kind;
	strcpy(s->tone, tone);
	s->meter = -1;
	s->signal_dbm = UI_SIGNAL_NONE;
}

/* Atlas for the installer: watch modes left to right, then one row per S-meter and icon-strip choice. */
static int installer_layouts(const char *dir, bool polish)
{
	static uint16_t views[4][LCD_HEIGHT][LCD_WIDTH];
	char path[512];
	snprintf(path, sizeof path, "%s/installer-layouts-%s.ppm", dir, polish ? "pl" : "en");
	FILE *f = fopen(path, "wb");
	if (!f)
		return 1;
	fprintf(f, "P6\n%d %d\n255\n", LCD_WIDTH * 4, LCD_HEIGHT * 12);

	gSq3a.language = polish;
	UiMain_t m = { .single_view = SQ3A_VFO_HISTORY };
	strcpy(m.battery_text, "85%");
	side(&m.side[0], 43920000u, "020 439.200", UI_TONE_CTCSS, "123.0");
	m.side[0].shift = -1;
	m.side[0].state = UI_STATE_RX;
	m.side[0].signal_dbm = -83;
	m.side[0].meter = 5;
	strcpy(m.side[0].big, "SR3PO");
	side(&m.side[1], 14555000u, "", UI_TONE_NONE, "");
	m.activity.rx_age = m.activity.tx_age = UI_HISTORY_NONE;
	for (unsigned signal = SQ3A_SIGNAL_OFF; signal <= SQ3A_SIGNAL_DBM; signal++) {
		m.signal_readout = signal;
		for (unsigned tags = SQ3A_TAGS_CLASSIC; tags <= SQ3A_TAGS_OFF; tags++) {
			m.channel_tags = tags;
			for (unsigned watch = 0; watch < 4; watch++) {
				m.single = watch == 0;
				m.dual_watch = watch == 2;
				m.side[1].multiwatch = watch == 3;
				m.mw_badge_role = watch == 3 ? THEME_RX : 0;
				m.mw_elapsed_s = watch == 3 ? 18 : 0;
				strcpy(m.bottom, watch == 3 ? UI_Local("MW: RX ON VFO-A") : "");
				m.bottom_color = COLOR_RX;
				UI_MainDraw(&m, true);
				memcpy(views[watch], fb, sizeof fb);
			}
			for (unsigned y = 0; y < LCD_HEIGHT; y++)
				for (unsigned watch = 0; watch < 4; watch++)
					for (unsigned x = 0; x < LCD_WIDTH; x++)
						dump_pixel(f, views[watch][y][x]);
		}
	}
	return fclose(f) != 0 || bad;
}

int main(int argc, char **argv)
{
	gUiStatus.battery = 3;                   /* the apps' bars: battery icon, F on in the FM radio */
	const char *dir = argc > 1 ? argv[1] : ".";
	if (argc > 2 && !strcmp(argv[2], "--installer-layouts"))
		return installer_layouts(dir, false) || installer_layouts(dir, true);
	char path[512];
	UiMain_t v;

	/* Fine frequency digits keep their position and only an all-zero pair is hidden. */
	{
		static const char *const pairs[] = { "25", "50", "75", "05", "" };
		static const unsigned fine[] = { 25, 50, 75, 5, 0 };
		static uint16_t expected[LCD_HEIGHT][LCD_WIDTH], actual[LCD_HEIGHT][LCD_WIDTH];
		UiMain_t m = { 0 };
		m.signal_readout = SQ3A_SIGNAL_BOTH;
		m.channel_tags = SQ3A_TAGS_OFF;
		strcpy(m.battery_text, "94%");
		side(&m.side[0], 43355000u, "", UI_TONE_NONE, "");
		side(&m.side[1], 14576250u, "", UI_TONE_NONE, "");
		m.side[0].high_power = true;
		m.side[1].rx_only = true;
		UI_MainDraw(&m, true);
		snprintf(path, sizeof path, "%s/main_frequency_precision.ppm", dir);
		dump(path);

		for (unsigned i = 0; i < sizeof fine / sizeof fine[0]; i++) {
			/* Prepare the expected pair on the untouched 433.550 display. */
			m.side[0].freq = 43355000u;
			UI_MainDraw(&m, true);
			UI_PrintString(pairs[i], 92, 38, COLOR_TEXT, COLOR_BG, 1);
			memcpy(expected, fb, sizeof fb);
			UI_MainDraw(&m, true);
			m.side[0].freq = 43355000u + fine[i];
			UI_MainDraw(&m, false);
			if (memcmp(expected, fb, sizeof fb)) {
				printf("FAIL: unexpected fine frequency digits: %u\n", fine[i]);
				return 1;
			}
		}
		m.channel_tags = SQ3A_TAGS_CLASSIC;
		m.side[0].freq = 43355050u;
		UI_MainDraw(&m, true);
		strcpy(m.entry, "433.55075");
		UI_MainDraw(&m, false);
		memcpy(actual, fb, sizeof fb);
		UI_MainDraw(&m, true);
		if (memcmp(actual, fb, sizeof fb)) {
			puts("FAIL: entering a frequency left stale fine digits");
			return 1;
		}
		m.entry[0] = 0;
		UI_MainDraw(&m, false);
		m.side[0].freq = 43355000u;
		UI_MainDraw(&m, false);
		memcpy(actual, fb, sizeof fb);
		UI_MainDraw(&m, true);
		if (memcmp(actual, fb, sizeof fb)) {
			puts("FAIL: hidden fine frequency digits left stale pixels");
			return 1;
		}

		m.channel_tags = SQ3A_TAGS_OFF;
		m.side[0].state = UI_STATE_RX;
		m.side[0].signal_dbm = -83;
		m.side[0].high_power = false;
		strcpy(m.battery_text, "85%");
		side(&m.side[1], 14555000u, "", UI_TONE_NONE, "");
		m.side[0].freq = 43920000u;
		strcpy(m.side[0].label, "020 439.200");
		strcpy(m.side[0].big, "SR3PO");
		UI_MainDraw(&m, true);
		snprintf(path, sizeof path, "%s/main_sr3po_direct.ppm", dir);
		dump(path);
	}

	{
		UiSignalLevel_t level = { 0 };
		if (UI_DisplayDbm(&level, -80, 100, 3, true) != -80 ||
		    UI_DisplayDbm(&level, -100, 220, 3, false) != -80 ||
		    UI_DisplayDbm(&level, -90, 400, 3, false) != -90 ||
		    UI_DisplayDbm(&level, -115, 410, 3, true) != -115 ||
		    UI_DisplayDbm(&level, -84, 450, 0, false) != -84) {
			puts("FAIL: averaging window, retune or return to live");
			return 1;
		}
	}

	{
		UiSignalLevel_t level = { 0 };
		if (UI_DisplayHalfDbm(&level, -120, 0, 0, true) != -120 ||
		    UI_DisplayHalfDbm(&level, -121, 100, 0, false) != -120 ||
		    UI_DisplayHalfDbm(&level, -121, 350, 0, false) != -121 ||
		    UI_DisplayHalfDbm(&level, -125, 355, 0, false) != -125 ||
		    UI_DisplayHalfDbm(&level, -121, 400, 3, true) != -121 ||
		    UI_DisplayHalfDbm(&level, -122, 550, 3, false) != -121 ||
		    UI_DisplayHalfDbm(&level, -122, 700, 3, false) != -122) {
			puts("FAIL: half-dB stability or averaging");
			return 1;
		}
	}

	memset(&v, 0, sizeof v);
	v.activity.rx_age = v.activity.tx_age = UI_HISTORY_NONE;
	v.signal_readout = true;
	side(&v.side[0], 14652000u, "", UI_TONE_NONE, "");
	side(&v.side[1], 44600625u, "CH-003 PMR3", UI_TONE_CTCSS, "88.5");
	v.side[0].high_power = true;
	v.side[1].narrow = true;
	v.side[0].meter = 1;
	v.side[0].squelch = 3; v.side[1].squelch = 5; v.battery = 3;
	v.bottom[0] = 0;
	v.bottom_color = COLOR_DIM;
	UI_MainDraw(&v, true);
	snprintf(path, sizeof path, "%s/main_idle.ppm", dir);
	dump(path);
	{
		/* The same channel must keep its exact placement when moved between VFOs. */
		static uint16_t upper[52][LCD_WIDTH];
		const uint8_t meters[] = { SQ3A_SIGNAL_OFF, SQ3A_SIGNAL_S };
		UiMain_t m = { .vfo_background = true, .signal_style = SQ3A_SCALE_THICK };
		strcpy(m.battery_text, "40%");
		side(&m.side[0], 43920000u, "021 439.200", UI_TONE_CTCSS, "110.9");
		strcpy(m.side[0].big, "SR3PO");
		m.side[0].channel = 21;
		m.side[0].squelch = 3;
		m.side[1] = m.side[0];
		for (unsigned layout = 0; layout < 2; layout++) {
			m.vfo_large = layout;
			for (unsigned style = SQ3A_TAGS_CLASSIC; style <= SQ3A_TAGS_OFF; style++) {
				m.channel_tags = style;
				for (unsigned meter = 0; meter < sizeof meters / sizeof meters[0]; meter++) {
					m.signal_readout = meters[meter];
					m.active = 0;
					UI_MainDraw(&m, true);
					memcpy(upper, &fb[11], sizeof upper);
					m.active = 1;
					UI_MainDraw(&m, false);
					for (unsigned y = 0; y < 52; y++) {
						/* Disregard the A/B badges while checking all other rows. */
						if (memcmp(&upper[y][24], &fb[63 + y][24], (LCD_WIDTH - 24) * sizeof(uint16_t))) {
							printf("FAIL: dual VFO alignment in layout %u, tag style %u, meter %u, row %u\n",
							       layout, style, m.signal_readout, y);
							return 1;
						}
					}
				}
			}
		}

		m.active = 0;
		m.vfo_large = m.vfo_background = false;
		m.channel_tags = SQ3A_TAGS_OFF;
		m.signal_readout = SQ3A_SIGNAL_S;
		m.side[0].state = UI_STATE_RX;
		m.side[0].signal_dbm = -72;
		side(&m.side[1], 43902500u, "025 SR3P", UI_TONE_NONE, "");
		strcpy(m.side[1].big, "SR3XX");
		m.side[1].multiwatch = true;
		m.mw_elapsed_s = 10;
		m.mw_badge_role = THEME_RX;
		m.bottom_color = COLOR_RX;
		gSq3a.language = 1;
		strcpy(m.bottom, UI_Local("MW: RX ON VFO-A"));
		UI_MainDraw(&m, true);
		snprintf(path, sizeof path, "%s/main_mw_balanced.ppm", dir);
		dump(path);
		gSq3a.language = 0;
	}
	{
		UiMain_t m = v;
		m.vfo_large = m.dual_watch = true;
		m.channel_tags = SQ3A_TAGS_OFF;
		m.signal_readout = SQ3A_SIGNAL_S;
		m.vfo_background = true;
		strcpy(m.battery_text, "93%");
		side(&m.side[0], 43920000u, "001", UI_TONE_NONE, "");
		side(&m.side[1], 43890000u, "002", UI_TONE_NONE, "");
		strcpy(m.side[0].big, "SR3PO");
		strcpy(m.side[1].big, "SR3PX");
		m.side[0].channel = 1;
		m.side[0].high_power = true;
		m.side[1].channel = 2;
		UI_MainDraw(&m, true);
		snprintf(path, sizeof path, "%s/large_vfo_idle.ppm", dir);
		dump(path);
		m.vfo_background = false;
		UI_MainDraw(&m, false);
		unsigned dim_name = 0;
		for (unsigned y = 74; y < 106; y++)
			for (unsigned x = 29; x < 128; x++)
				dim_name += fb[y][x] == COLOR_DIM;
		if (fb[21][0] != COLOR_BG || !dim_name) {
			puts("FAIL: Large Names must remove the tint and dim the inactive VFO in Dim mode");
			return 1;
		}
		m.vfo_background = true;
		m.active = 1;
		UI_MainDraw(&m, false);
		if (fb[21][0] != COLOR_BG || fb[73][0] != RGB565(16, 48, 112)) {
			puts("FAIL: Large Names background must follow the selected VFO");
			return 1;
		}
		m.active = 0;
		UI_MainDraw(&m, false);
		m.side[1].state = UI_STATE_RX;
		m.side[1].signal_dbm = -63;
		m.mw_elapsed_s = 18;
		UI_MainDraw(&m, false);
		if (fb[71][74] != COLOR_RX || fb[71][76] != COLOR_WARN || fb[71][99] != COLOR_WARN ||
		    fb[71][100] != COLOR_FAINT || fb[71][122] != COLOR_FAINT) {
			puts("FAIL: thick S-meter must use green through S9 and amber above it, including a partial block");
			return 1;
		}
		for (unsigned x = 0; x < LCD_WIDTH; x++) {
			if (fb[20][x] != RGB565(16, 48, 112) || fb[21][x] != RGB565(16, 48, 112) ||
			    fb[72][x] != COLOR_BG || fb[73][x] != COLOR_BG) {
				puts("FAIL: leave two clear rows between each S-meter and the name");
				return 1;
			}
		}
		snprintf(path, sizeof path, "%s/large_vfo_rx.ppm", dir);
		dump(path);
		drawn = 0;
		UI_MainDraw(&m, false);
		if (drawn) {
			puts("FAIL: unchanged large VFO redraws pixels");
			return 1;
		}
		m.side[1].signal_dbm = -93;
		UI_MainDraw(&m, false);
		if (fb[71][74] != COLOR_RX || fb[71][76] != COLOR_FAINT || fb[71][99] != COLOR_FAINT) {
			puts("FAIL: falling back to S9 must clear the amber fill");
			return 1;
		}
		m.side[0].state = UI_STATE_TX;
		m.side[0].freq = 43160000u;
		m.side[1].state = UI_STATE_IDLE;
		m.side[1].signal_dbm = UI_SIGNAL_NONE;
		m.mw_badge_role = THEME_TX;
		m.tot_seconds = 179;
		m.tot_fill = 121;
		m.mic = 10;
		UI_MainDraw(&m, false);
		if (fb[12][28] != COLOR_RX || fb[19][28] != COLOR_RX || fb[62][120] != COLOR_TX || fb[65][99] != COLOR_FAINT) {
			puts("FAIL: microphone, countdown bar or muted second meter");
			return 1;
		}
		for (unsigned x = 28; x < LCD_WIDTH; x++) {
			if (fb[20][x] != RGB565(16, 48, 112) || fb[21][x] != RGB565(16, 48, 112)) {
				puts("FAIL: leave two clear rows between the microphone meter and the name");
				return 1;
			}
		}
		snprintf(path, sizeof path, "%s/large_vfo_tx.ppm", dir);
		dump(path);
		UI_MainDraw(&v, true);
	}
	{
		static const char *const tags[] = { "classic", "subtle", "off" };
		static const char *const scales[] = { "auto", "thin", "thick" };
		static uint16_t incremental[LCD_HEIGHT][LCD_WIDTH];
		const uint16_t navy = RGB565(16, 48, 112);
		UiMain_t m = { .vfo_large = true, .dual_watch = true };
		strcpy(m.battery_text, "93%");
		side(&m.side[0], 43920000u, "020", UI_TONE_CTCSS, "110.9");
		side(&m.side[1], 43890000u, "024", UI_TONE_NONE, "");
		strcpy(m.side[0].big, "SR3PO");
		strcpy(m.side[1].big, "SR3PX");
		m.side[0].channel = 20;
		m.side[0].state = UI_STATE_RX;
		m.side[0].signal_dbm = -63;
		m.side[0].high_power = true;
		m.side[0].shift = -1;
		m.side[0].squelch = 3;
		m.side[1].channel = 24;
		m.side[1].squelch = 3;
		m.mw_elapsed_s = 18;

		for (unsigned highlight = 0; highlight <= 1; highlight++) {
			m.vfo_background = highlight;
			uint16_t bg = highlight ? navy : COLOR_BG;
			for (unsigned tag = 0; tag < sizeof tags / sizeof tags[0]; tag++) {
				m.channel_tags = tag;
				for (unsigned style = 0; style < sizeof scales / sizeof scales[0]; style++) {
					m.signal_style = style;
					for (unsigned mode = 0; mode <= SQ3A_SIGNAL_DBM; mode++) {
						m.signal_readout = mode;
						UI_MainDraw(&m, false);
						memcpy(incremental, fb, sizeof fb);
						UI_MainDraw(&m, true);
						unsigned dbm = 0;
						for (unsigned y = 13; y < 21; y++)
							for (unsigned x = 79; x < 128; x++)
								dbm += fb[y][x] == COLOR_TEXT;
						uint16_t tag_fill = fb[53][13];
						bool compact = mode == SQ3A_SIGNAL_BOTH || mode == SQ3A_SIGNAL_DBM;
						bool scale = mode == SQ3A_SIGNAL_BOTH || mode == SQ3A_SIGNAL_S;
						bool tag_ok = tag == SQ3A_TAGS_CLASSIC ? tag_fill == COLOR_INFO :
						              tag == SQ3A_TAGS_SUBTLE ? tag_fill != bg && tag_fill != COLOR_INFO : tag_fill == bg;
						if (memcmp(incremental, fb, sizeof fb) || fb[21][0] != bg ||
						    fb[13][4] != (scale ? COLOR_RX : bg) ||
						    fb[19][4] != (!scale || style == SQ3A_SCALE_THIN ? bg : COLOR_RX) ||
						    (compact && !dbm) || (mode == SQ3A_SIGNAL_S && fb[13][78] == bg) || !tag_ok) {
							printf("FAIL: Large Names options %u/%u/%u/%u (dBm %u, tag %04x)\n",
							       highlight, tag, style, mode, dbm, tag_fill);
							return 1;
						}
						if (style != SQ3A_SCALE_AUTO && (mode == SQ3A_SIGNAL_OFF || mode == SQ3A_SIGNAL_BOTH)) {
							snprintf(path, sizeof path, "%s/large_options_%s_%s_%s_%s.ppm", dir,
							         tags[tag], scales[style], highlight ? "background" : "dim", mode ? "dbm" : "off");
							dump(path);
						}
					}
				}
			}
		}

		/* Dropping the signal, switching sides and changing the only visible tags must not leave stale pixels. */
		m.channel_tags = SQ3A_TAGS_SUBTLE;
		m.signal_readout = SQ3A_SIGNAL_BOTH;
		UI_MainDraw(&m, true);
		m.active = 1;
		m.side[0].signal_dbm = UI_SIGNAL_NONE;
		m.side[0].state = UI_STATE_IDLE;
		m.side[1].signal_dbm = -83;
		m.side[1].state = UI_STATE_RX;
		m.side[1].rx_only = true;
		UI_MainDraw(&m, false);
		m.side[1].squelch = 6;
		strcpy(m.side[1].tone, "88.5");
		m.side[1].tone_kind = UI_TONE_CTCSS;
		UI_MainDraw(&m, false);
		memcpy(incremental, fb, sizeof fb);
		UI_MainDraw(&m, true);
		if (memcmp(incremental, fb, sizeof fb) || fb[21][0] != COLOR_BG || fb[73][0] != navy) {
			puts("FAIL: Large Names left stale pixels after changing side or tags");
			return 1;
		}
		UI_MainDraw(&v, true);
	}
	{
		static const char *const styles[] = { "classic", "subtle", "off" };
		static uint16_t incremental[LCD_HEIGHT][LCD_WIDTH];
		UiMain_t m = { 0 };
		gSq3a.language = 1;
		m.battery = 3;
		strcpy(m.battery_text, "75%");
		m.dual_watch = true;
		m.signal_readout = SQ3A_SIGNAL_BOTH;
		strcpy(m.bottom, "ODBIOR NA VFO-A");
		m.bottom_color = COLOR_RX;
		side(&m.side[0], 43920000u, "020 439.200", UI_TONE_CTCSS, "123.0");
		strcpy(m.side[0].big, "SR3PO");
		m.side[0].state = UI_STATE_RX;
		m.side[0].signal_dbm = -83;
		m.side[0].meter = 6;
		m.side[0].shift = -1;
		m.side[0].squelch = 3;
		m.side[0].high_power = true;
		side(&m.side[1], 14555000u, "", UI_TONE_NONE, "");
		m.side[1].squelch = 3;
		m.single_view = SQ3A_VFO_HISTORY;
		m.activity.rx_age = 24;
		m.activity.tx_age = 180;
		for (unsigned single = 0; single < 2; single++) {
			m.single = single;
			m.dual_watch = !single;
			for (unsigned style = 0; style < sizeof styles / sizeof styles[0]; style++) {
				m.channel_tags = (uint8_t)style;
				UI_MainDraw(&m, false);
				memcpy(incremental, fb, sizeof fb);
				UI_MainDraw(&m, true);
				if (memcmp(incremental, fb, sizeof fb)) {
					puts("FAIL: switching the channel tag style left stale pixels");
					return 1;
				}
				unsigned track_bottom = single ? 27 : 26;
				if (fb[track_bottom][4] != (!single && style == SQ3A_TAGS_OFF ? COLOR_RX : COLOR_BG)) {
					puts("FAIL: the channel tag style uses the wrong meter height");
					return 1;
				}
				if (!single && style == SQ3A_TAGS_OFF && (fb[46][119] != COLOR_WARN || fb[98][119] != COLOR_DIM)) {
					puts("FAIL: the compact layout does not show both transmit power levels");
					return 1;
				}
				if (single && style == SQ3A_TAGS_OFF) {
					for (unsigned y = 69; y < 78; y++)
						for (unsigned x = 0; x < LCD_WIDTH; x++)
							if (fb[y][x] != COLOR_BG) {
								puts("FAIL: Off left channel tags visible in Single VFO");
								return 1;
							}
				}
				snprintf(path, sizeof path, "%s/tags_%s_%s.ppm", dir, single ? "single" : "dual", styles[style]);
				dump(path);
			}
		}
		m.single = false;
		strcpy(m.bottom, "MOC NADAWANIA WYSOKA");
		m.bottom_color = COLOR_INFO;
		UI_MainDraw(&m, true);
		memcpy(incremental, fb, sizeof fb);
		m.saved = true;
		UI_MainDraw(&m, false);
		if (fb[118][118] != COLOR_ACCENT || fb[118][114] != COLOR_BG) {
			puts("FAIL: the save icon overlaps the notification");
			return 1;
		}
		m.saved = false;
		UI_MainDraw(&m, false);
		if (memcmp(incremental, fb, sizeof fb)) {
			puts("FAIL: the save icon did not restore the notification line");
			return 1;
		}
		strcpy(m.bottom, "WYSOKA MOC");
		m.saved = true;
		UI_MainDraw(&m, false);
		snprintf(path, sizeof path, "%s/main_save_notice.ppm", dir);
		dump(path);

		m.saved = false;
		m.side[0].state = UI_STATE_IDLE;
		m.side[0].signal_dbm = UI_SIGNAL_NONE;
		m.side[1].state = UI_STATE_TX;
		m.tot_fill = 60;
		m.mic = 7;
		m.side[1].multiwatch = true;
		m.mw_elapsed_s = 9;
		m.mw_badge_role = THEME_TX;
		strcpy(m.side[1].label, "TX 144.750");
		strcpy(m.side[1].big, "SR3XX");
		strcpy(m.bottom, "TOT 0:07 VFO-B");
		m.bottom_color = COLOR_TX;
		UI_MainDraw(&m, true);
		if (fb[62][59] != COLOR_ACCENT || fb[114][59] != COLOR_TX || fb[114][60] != COLOR_FAINT) {
			puts("FAIL: TOT uses the wrong VFO underline or length");
			return 1;
		}
		snprintf(path, sizeof path, "%s/main_tot_vfo_b.ppm", dir);
		dump(path);
		m.tot_fill = 28;
		UI_MainDraw(&m, false);
		m.side[1].state = UI_STATE_IDLE;
		m.side[0].state = UI_STATE_TX;
		UI_MainDraw(&m, false);
		if (fb[62][27] != COLOR_TX || fb[62][28] != COLOR_FAINT || fb[114][28] != COLOR_BAR) {
			puts("FAIL: the TOT bar did not move to VFO-A");
			return 1;
		}
		m.tot_fill = 0;
		UI_MainDraw(&m, false);
		if (fb[62][28] != COLOR_ACCENT) {
			puts("FAIL: the TOT bar did not restore the normal underline");
			return 1;
		}
		gSq3a.language = 0;
		UI_MainDraw(&v, true);
	}
	{
		/* channel mode with names (DISPLAY: NAME), as app.c side_view fills it: the name large, number and frequency small */
		UiMain_t n;

		memset(&n, 0, sizeof n);
		n.signal_readout = true;
		side(&n.side[0], 14655000u, "005 146.550", UI_TONE_NONE, "");
		strcpy(n.side[0].big, "SIMPLEX");
		n.side[0].high_power = true;
		n.side[0].meter = 1;
		side(&n.side[1], 44200000u, "012 442.000", UI_TONE_CTCSS, "100.0");
		strcpy(n.side[1].big, "RPT 70CM");
		n.side[1].shift = 1;
		n.side[1].high_power = true;
		n.side[0].squelch = 3; n.side[1].squelch = 9; n.battery = 4;
		n.bottom_color = COLOR_DIM;
		UI_MainDraw(&n, true);
		snprintf(path, sizeof path, "%s/main_names.ppm", dir);
		dump(path);
		/* receiving on a named channel, the other side a long name on two lines */
		n.side[0].state = UI_STATE_RX;
		n.side[0].meter = 5;
		n.side[0].signal_dbm = -105;
		side(&n.side[1], 46256250u, "001 462.5625", UI_TONE_NONE, "");
		strcpy(n.side[1].big, "FAMILY CH 1");
		n.side[1].narrow = true;
		n.dual_watch = true;
		n.side[0].rx_only = true;            /* the crossed-out "TX" icon on the big line */
		n.side[1].tone_kind = UI_TONE_CTCSS;
		n.side[1].shift = -1;
		strcpy(n.side[1].tone, "254.1/D023N");   /* a long pair: the squelch is only its digit */
		n.side[1].squelch = 4;
		UI_MainDraw(&n, true);
		snprintf(path, sizeof path, "%s/main_names_rx.ppm", dir);
		dump(path);
		/* receive only on a frequency: all 9 large characters still fit beside the icon */
		side(&n.side[0], 44600625u, "VFO", UI_TONE_NONE, "");
		n.side[0].rx_only = true;
		UI_MainDraw(&n, false);
		snprintf(path, sizeof path, "%s/main_rxonly.ppm", dir);
		dump(path);
	}
	for (v.fkey = UI_F_NEWS; v.fkey <= UI_F_BT_WAITS; v.fkey++) {   /* the place on the left of the bar */
		UI_MainDraw(&v, false);
		snprintf(path, sizeof path, "%s/bar_%d.ppm", dir, v.fkey);
		dump(path);
	}
	v.fkey = UI_F_NONE;

	/* receiving on A, dual watch and lamp on, then B in channel mode with DCS and a shift */
	v.side[0].state = UI_STATE_RX;
	v.side[0].meter = 6;
	v.side[0].signal_dbm = -83;
	v.dual_watch = v.lamp = v.locked = v.scan = v.warning = true;
	v.fkey = UI_F_KEY;
	strcpy(v.battery_text, "100%");               /* MENU -> BATTERY: PERCENT; every status icon on */
	side(&v.side[1], 43950000u, "012 439.500", UI_TONE_DCS, "D023N");
	v.side[1].shift = -1;
	strcpy(v.side[1].big, "CITY RPTR 70");   /* too long for large: two small lines */
	strcpy(v.bottom, "DTMF 123*#");
	v.bottom_color = COLOR_WARN;
	UI_MainDraw(&v, false);
	snprintf(path, sizeof path, "%s/main_rx.ppm", dir);
	dump(path);

	{
		UiMain_t m = v;
		m.dual_watch = false;
		m.side[1].multiwatch = true;
		m.scan = false;
		m.mw_badge_role = THEME_RX;
		m.mw_elapsed_s = 18;
		strcpy(m.bottom, "MW: RX ON VFO-A");
		m.bottom_color = COLOR_RX;
		UI_MainDraw(&m, false);
		m.mw_elapsed_s++;
		drawn = 0;
		UI_MainDraw(&m, false);
		if (drawn != 5u * 6u * 8u) {
			printf("FAIL: the MW RX timer wrote outside its five cells (%u pixels)\n", drawn);
			return 1;
		}
		snprintf(path, sizeof path, "%s/main_mw_rx.ppm", dir);
		dump(path);

		unsigned rx_ink = 0;
		for (unsigned y = 2; y < 10; y++)
			for (unsigned x = 28; x < 58; x++)
				rx_ink += fb[y][x] == COLOR_RX;
		m.mw_badge_role = THEME_TX;
		drawn = 0;
		UI_MainDraw(&m, false);
		unsigned tx_ink = 0, stale_rx_ink = 0;
		for (unsigned y = 2; y < 10; y++)
			for (unsigned x = 28; x < 58; x++) {
				tx_ink += fb[y][x] == COLOR_TX;
				stale_rx_ink += fb[y][x] == COLOR_RX;
			}
		if (!rx_ink || tx_ink != rx_ink || stale_rx_ink || fb[1][13] != COLOR_TX || fb[4][61] != COLOR_BAR) {
			puts("FAIL: the MW counter did not change from RX to TX color at the same second");
			return 1;
		}
		const uint8_t roles[] = { THEME_INFO, THEME_WARN, THEME_FAINT };
		m.mw_elapsed_s = 0;
		for (unsigned i = 0; i < sizeof roles; i++) {
			m.mw_badge_role = roles[i];
			UI_MainDraw(&m, false);
			if (fb[1][13] != THEME_DrawColor(roles[i]) || fb[4][61] != COLOR_BAR) {
				puts("FAIL: the MW badge color or ordinary scan icon is wrong");
				return 1;
			}
		}
		UI_MainDraw(&v, true);
	}

	{
		UiMain_t m = v;
		static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];

		memcpy(keep, fb, sizeof fb);
		/* Count LCD traffic too. Clearing a row before repainting it gives a correct final picture but flashes. */
		m.side[0].signal_dbm = -82;       /* S9+10 stays put */
		drawn = 0;
		UI_MainDraw(&m, false);
		if (drawn != 6u * 8u) {
			printf("FAIL: one dBm digit wrote %u pixels instead of 48\n", drawn);
			return 1;
		}
		m.side[0].meter = 5;              /* the legacy bar count is hidden while the scale is shown */
		drawn = 0;
		UI_MainDraw(&m, false);
		if (drawn) {
			printf("FAIL: the hidden legacy bars wrote %u pixels\n", drawn);
			return 1;
		}
		UI_MainDraw(&v, false);
		if (memcmp(keep, fb, sizeof fb)) {
			printf("FAIL: restoring one digit and bar changed the screen\n");
			return 1;
		}
		m = v;
		m.signal_readout = false;
		UI_MainDraw(&m, false);
		if (fb[22][105] != COLOR_RX) {
			printf("FAIL: turning off the S-meter did not restore the receive bars\n");
			return 1;
		}
		snprintf(path, sizeof path, "%s/main_rx_smeter_off.ppm", dir);
		dump(path);
		m.signal_readout = true;
		UI_MainDraw(&m, false);
		if (memcmp(keep, fb, sizeof fb)) {
			printf("FAIL: turning the S-meter back on did not restore the receive screen\n");
			return 1;
		}

		m.single = true;
		UI_MainDraw(&m, false);
		snprintf(path, sizeof path, "%s/main_single_rx.ppm", dir);
		dump(path);
		m.side[0].signal_dbm = -93;       /* shorter text after the signal drops */
		UI_MainDraw(&m, false);
		memcpy(keep, fb, sizeof fb);
		UI_MainDraw(&m, true);
		if (memcmp(keep, fb, sizeof fb)) {
			printf("FAIL: the S-meter left text behind after the reading shrank\n");
			return 1;
		}
		m.side[0].state = UI_STATE_IDLE;
		m.side[0].meter = 0;
		m.side[0].signal_dbm = UI_SIGNAL_NONE;
		UI_MainDraw(&m, false);
		memcpy(keep, fb, sizeof fb);
		UI_MainDraw(&m, true);
		if (memcmp(keep, fb, sizeof fb)) {
			printf("FAIL: the S-meter left text behind after the signal ended\n");
			return 1;
		}
	}

	/* Each VFO keeps its scale while quiet, and RX or TX updates only the side it uses. */
	{
		UiMain_t m = v;
		m.side[0].state = UI_STATE_IDLE;
		m.side[0].signal_dbm = UI_SIGNAL_NONE;
		m.side[0].meter = 0;
		UI_MainDraw(&m, false);
		if (fb[23][4] != COLOR_FAINT || fb[27][5] != COLOR_DIM || fb[75][4] != COLOR_FAINT || fb[79][5] != COLOR_DIM ||
		    fb[23][83] != COLOR_BG || fb[19][105] != COLOR_BG) {
			puts("FAIL: standby must show grey tracks and markings for both VFOs");
			return 1;
		}
		snprintf(path, sizeof path, "%s/main_smeter_idle_both.ppm", dir);
		dump(path);
		drawn = 0;
		UI_MainDraw(&m, false);
		if (drawn) {
			puts("FAIL: a steady standby scale must not repaint");
			return 1;
		}
		m.active = 1;
		UI_MainDraw(&m, false);
		if (fb[23][4] != COLOR_FAINT || fb[75][4] != COLOR_FAINT) {
			puts("FAIL: changing the selected VFO must keep both standby scales");
			return 1;
		}
		m.side[0].state = UI_STATE_RX;
		m.side[0].signal_dbm = -83;
		UI_MainDraw(&m, false);
		if (fb[75][4] != COLOR_FAINT || fb[23][4] != COLOR_RX || fb[20][89] != COLOR_RX || fb[21][90] != COLOR_BG) {
			puts("FAIL: RX must use the live scale and the shortened green antenna");
			return 1;
		}
		snprintf(path, sizeof path, "%s/main_smeter_rx_a_b_idle.ppm", dir);
		dump(path);
		m.side[0].state = UI_STATE_TX;
		m.side[0].signal_dbm = UI_SIGNAL_NONE;
		m.mic = 8;
		UI_MainDraw(&m, false);
		if (fb[20][95] != COLOR_TX || fb[21][96] != COLOR_BG ||
		    fb[23][4] != COLOR_RX || fb[30][4] != COLOR_RX || fb[31][4] != COLOR_BG ||
		    fb[75][4] != COLOR_FAINT) {
			puts("FAIL: TX must use the microphone level and the shortened red antenna");
			return 1;
		}
		m.side[0].state = UI_STATE_IDLE;
		UI_MainDraw(&m, false);
		m.side[1].state = UI_STATE_RX;
		m.side[1].signal_dbm = -83;
		UI_MainDraw(&m, false);
		if (fb[23][4] != COLOR_FAINT || fb[75][4] != COLOR_RX) {
			puts("FAIL: A must keep the dim scale during reception on B");
			return 1;
		}
		snprintf(path, sizeof path, "%s/main_smeter_rx_b_a_idle.ppm", dir);
		dump(path);
		m.signal_readout = SQ3A_SIGNAL_OFF;
		UI_MainDraw(&m, false);
		if (fb[24][4] != COLOR_BG || fb[75][4] != COLOR_BG) {
			puts("FAIL: both scales must respect S-meter OFF");
			return 1;
		}
	}

	/* Exercise both digit widths and both S9 references, including the end of reception on B. */
	for (unsigned mode = SQ3A_SIGNAL_BOTH; mode <= SQ3A_SIGNAL_DBM; mode++) {
		static const int16_t levels[] = { -100, -99, -83, -82, -73, -73, -9, 0, -160, UI_SIGNAL_NONE };
		static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
		UiMain_t m = v;
		m.signal_readout = (uint8_t)mode;
		m.side[1].state = UI_STATE_RX;
		m.side[1].meter = 4;
		UI_MainDraw(&m, true);
		bool compact = mode != SQ3A_SIGNAL_S;
		uint8_t plus10 = compact ? 41u : 68u, plus30 = compact ? 53u : 90u, plus50 = compact ? 66u : 112u;
		uint8_t label40 = compact ? 56u : 98u, label60 = compact ? 69u : 117u;
		if (fb[23][plus10] != COLOR_BG || fb[24][plus10] != COLOR_BG || fb[25][plus10] != COLOR_BG ||
		    fb[24][plus10 - 1u] != COLOR_WARN || fb[24][plus10 + 1u] != COLOR_FAINT ||
		    fb[76][plus10] != COLOR_BG || fb[27][plus10] != COLOR_BG ||
		    fb[23][plus30] != COLOR_BG || fb[23][plus30 + 1u] != COLOR_FAINT ||
		    fb[25][plus50] != COLOR_BG || fb[25][plus50 + 1u] != COLOR_FAINT ||
		    fb[27][label40] != COLOR_DIM || fb[27][label60] != COLOR_DIM) {
			printf("FAIL: missing or misaligned S-meter marks in mode %u\n", mode);
			return 1;
		}
		for (unsigned i = 0; i < sizeof levels / sizeof levels[0]; i++) {
			m.side[1].signal_dbm = levels[i];
			if (i == 5)
				m.side[1].freq = 2960000u;
			drawn = 0;
			UI_MainDraw(&m, false);
			/* -83 to -82 dBm crosses only the +10 gap, or rounds to the same column. */
			if (i == 3 && drawn != (mode == SQ3A_SIGNAL_S ? 0u : 48u)) {
				printf("FAIL: unnecessary signal redraw in mode %u (%u pixels)\n", mode, drawn);
				return 1;
			}
			memcpy(keep, fb, sizeof fb);
			UI_MainDraw(&m, true);
			if (memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: stale signal pixels in mode %u at %d dBm\n", mode, levels[i]);
				return 1;
			}
		}
	}

	/* Both scales fit in the Single VFO history view and switch cleanly to the microphone meter. */
	gSq3a.language = 1;
	{
		static uint16_t thin[LCD_HEIGHT][LCD_WIDTH], incremental[LCD_HEIGHT][LCD_WIDTH];
		UiMain_t m = { 0 };
		m.single = true;
		m.single_view = SQ3A_VFO_HISTORY;
		m.activity.rx_age = 60;
		m.activity.tx_age = 600;
		m.signal_readout = SQ3A_SIGNAL_BOTH;
		m.side[0].state = UI_STATE_RX;
		m.side[0].signal_dbm = -63;
		m.side[0].freq = 43920000u;
		m.side[0].squelch = 3;
		m.side[0].high_power = true;
		m.side[0].shift = -1;
		m.side[0].tone_kind = UI_TONE_CTCSS;
		strcpy(m.side[0].tone, "110.9");
		strcpy(m.side[0].label, "001 439.200");
		strcpy(m.side[0].big, "SR3PO");
		strcpy(m.battery_text, "90%");
		m.signal_style = SQ3A_SCALE_THIN;
		UI_MainDraw(&m, true);
		memcpy(thin, fb, sizeof fb);
		snprintf(path, sizeof path, "%s/smeter_thin_single.ppm", dir);
		dump(path);

		m.signal_style = SQ3A_SCALE_THICK;
		UI_MainDraw(&m, false);
		if (thin[30][6] == COLOR_RX || fb[30][6] != COLOR_RX ||
		    memcmp(&thin[36], &fb[36], sizeof fb[0] * (LCD_HEIGHT - 36u))) {
			puts("FAIL: thick S-meter did not fit above the Single VFO name and history");
			return 1;
		}
		snprintf(path, sizeof path, "%s/smeter_thick_single.ppm", dir);
		dump(path);
		m.side[0].state = UI_STATE_TX;
		m.side[0].signal_dbm = UI_SIGNAL_NONE;
		m.mic = 8;
		UI_MainDraw(&m, false);
		memcpy(incremental, fb, sizeof fb);
		UI_MainDraw(&m, true);
		if (memcmp(incremental, fb, sizeof fb)) {
			puts("FAIL: TX left old thick S-meter pixels");
			return 1;
		}
		m.side[0].state = UI_STATE_RX;
		m.side[0].signal_dbm = -100;
		m.mic = 0;
		UI_MainDraw(&m, false);
		memcpy(incremental, fb, sizeof fb);
		UI_MainDraw(&m, true);
		if (memcmp(incremental, fb, sizeof fb)) {
			puts("FAIL: RX left old microphone pixels");
			return 1;
		}
		m.single = false;
		m.vfo_large = true;
		m.vfo_background = true;
		m.signal_readout = SQ3A_SIGNAL_S;
		m.side[1].signal_dbm = UI_SIGNAL_NONE;
		UI_MainDraw(&m, false);
		if (fb[12][4] != RGB565(16, 48, 112) || fb[19][4] != COLOR_RX) {
			puts("FAIL: thick meter in Large Names");
			return 1;
		}
		m.signal_style = SQ3A_SCALE_THIN;
		UI_MainDraw(&m, false);
		if (fb[13][4] != COLOR_RX || fb[21][4] != RGB565(16, 48, 112)) {
			puts("FAIL: thin meter in Large Names");
			return 1;
		}
	}

	/* TX uses the transmitting panel's signal row, including when only one VFO or classic bars are shown. */
	{
		static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
		UiMain_t m = v;
		m.single = true;
		m.single_view = SQ3A_VFO_GRAPH;
		m.dual_watch = m.scan = m.lamp = m.warning = m.locked = false;
		m.fkey = UI_F_NONE;
		m.bottom[0] = 0;
		strcpy(m.battery_text, "75%");
		strcpy(m.side[m.active].label, "020 439.200");
		strcpy(m.side[m.active].big, "ABCDEFGHIJKL");
		m.side[m.active].state = UI_STATE_RX;
		m.activity.rx_age = 4;
		m.activity.tx_age = 12;
		memset(m.graph, 0, sizeof m.graph);
		for (unsigned i = 3; i <= 16; i++) m.graph[i] = 81;
		for (unsigned i = 43; i <= 55; i++) m.graph[i] = (uint8_t)(70u + i / 2u);
		UI_MainDraw(&m, true);
		unsigned upper = 0, lower = 0, last_letter = 0, left = 0, middle = 0, right = 0;
		for (unsigned y = 35; y < 111; y++)
			for (unsigned x = 27; x < 127; x++) {
				if (fb[y][x] != COLOR_RX)
					continue;
				if (y < 39) upper++;
				else if (y >= 59 && y < 63) {
					lower++;
					if (x >= 109 && x < 118) last_letter++;
				}
				else if (y >= 91) {
					if (x < 57) left++;
					else if (x > 94) right++;
					else middle++;
				}
			}
		if (!upper || !lower || !last_letter || !left || !right || middle) {
			printf("FAIL: single VFO name %u/%u and graph %u/%u/%u\n", upper, lower, left, middle, right);
			return 1;
		}
		snprintf(path, sizeof path, "%s/main_single_graph.ppm", dir);
		dump(path);
		drawn = 0;
		UI_MainDraw(&m, false);
		if (drawn) {
			puts("FAIL: an unchanged single VFO graph was redrawn");
			return 1;
		}
		strcpy(m.entry, "145.---");
		UI_MainDraw(&m, false);
		memcpy(keep, fb, sizeof fb);
		UI_MainDraw(&m, true);
		if (memcmp(keep, fb, sizeof fb)) {
			puts("FAIL: a tall channel name left pixels behind frequency entry");
			return 1;
		}
		m.entry[0] = 0;
		strcpy(m.side[m.active].big, "SR3PO");
		m.single_view = SQ3A_VFO_HISTORY;
		UI_MainDraw(&m, false);
		snprintf(path, sizeof path, "%s/main_single_history.ppm", dir);
		dump(path);
		UI_MainDraw(&v, true);
	}

	for (unsigned mode = SQ3A_SIGNAL_OFF; mode <= SQ3A_SIGNAL_DBM; mode++) {
		for (unsigned panel = 0; panel < 3; panel++) {
			UiMain_t rx = v;
			unsigned tx_side = panel != 0;
			unsigned y = (panel != 2 && mode ? 23u : 24u) + (panel == 1 ? 52u : 0u);
			unsigned height = panel == 2 || mode != SQ3A_SIGNAL_OFF ? 8u : 3u;
			static uint16_t before[LCD_HEIGHT][LCD_WIDTH], bottom[10][LCD_WIDTH];
			rx.single = panel == 2;
			rx.active = panel == 2 ? 1 : 0;
			rx.signal_readout = (uint8_t)mode;
			rx.side[tx_side].state = UI_STATE_RX;
			rx.side[tx_side].signal_dbm = -82;
			rx.side[tx_side ^ 1u].state = UI_STATE_IDLE;
			rx.side[tx_side ^ 1u].meter = -1;
			rx.side[tx_side ^ 1u].signal_dbm = UI_SIGNAL_NONE;
			rx.side[1].multiwatch = panel == 1;
			rx.fkey = UI_F_NONE;
			rx.dual_watch = rx.scan = rx.lamp = rx.warning = rx.locked = false;
			UI_MainDraw(&rx, true);
			memcpy(before, fb, sizeof before);

			UiMain_t t = rx;
			t.side[tx_side].state = UI_STATE_TX;
			t.side[tx_side].signal_dbm = UI_SIGNAL_NONE;
			t.side[tx_side].meter = UI_METER_BARS;
			if (panel == 1) {
				t.side[1].freq = 43190000u;
				strcpy(t.side[1].label, "TX 431.90000");
			}
			strcpy(t.bottom, panel == 1 ? UI_Local("MW: B TRANSMIT") : "TX 0:42");
			t.bottom_color = COLOR_TX;
			t.mic = 1;
			UI_MainDraw(&t, false);
			if (fb[y][4] != COLOR_FAINT || fb[y + height - 1u][4] != COLOR_FAINT ||
			    fb[y - 1u][4] != COLOR_BG || fb[y + height][4] != COLOR_BG) {
				puts("FAIL: the empty microphone track is missing from the TX panel");
				return 1;
			}
			memcpy(bottom, fb[118], sizeof bottom);
			t.mic = 8;                     /* seven green segments */
			drawn = 0;
			UI_MainDraw(&t, false);
			if (drawn != 7u * 9u * height || fb[y + height - 1u][64] != COLOR_RX || fb[y][74] != COLOR_FAINT) {
				puts("FAIL: the microphone level redraws more than the changed segments");
				return 1;
			}
			t.mic = 13;
			UI_MainDraw(&t, false);
			if (fb[y][84] != COLOR_WARN || fb[y][104] != COLOR_TX || memcmp(bottom, fb[118], sizeof bottom)) {
				puts("FAIL: the microphone meter colors are wrong or the bottom line changed");
				return 1;
			}
			if (mode == SQ3A_SIGNAL_BOTH && panel < 2) {
				snprintf(path, sizeof path, "%s/main_tx_mic_%c.ppm", dir, 'a' + panel);
				dump(path);
			}
			t.mic = 0;
			UI_MainDraw(&t, false);
			if (fb[y][4] != (mode == SQ3A_SIGNAL_OFF ? COLOR_BG : COLOR_FAINT) || memcmp(bottom, fb[118], sizeof bottom)) {
				puts("FAIL: turning off the microphone meter did not restore the expected scale");
				return 1;
			}
			t.mic = 13;
			UI_MainDraw(&t, false);
			UI_MainDraw(&rx, false);
			if (memcmp(before, fb, sizeof fb)) {
				puts("FAIL: leaving TX did not restore the receive screen");
				return 1;
			}
		}
	}
	gSq3a.language = 0;
	UI_MainDraw(&v, true);

	/* B active, typing a frequency, scanning, low battery, airband AM on A */
	side(&v.side[0], 11850000u, "", UI_TONE_NONE, "");
	v.side[0].am = v.side[0].narrow = true;
	v.active = 1;
	strcpy(v.entry, "145.5--  ");
	v.scan = true;
	v.battery = 1;
	v.battery_low = true;
	v.warning = true;
	strcpy(v.bottom, "CHANNEL SAVED");
	v.bottom_color = COLOR_ACCENT;
	UI_MainDraw(&v, false);
	snprintf(path, sizeof path, "%s/main_entry.ppm", dir);
	dump(path);

	/* broadcast FM in the VFO (release 1.0.0): A on WFM at 101.1 MHz with its RDS name (a made-up station), playing */
	{
		UiMain_t w = v;
		side(&w.side[0], 10110000u, "WOPN-FM", UI_TONE_NONE, "");
		w.side[0].wfm = true;
		w.side[0].state = UI_STATE_RX;
		w.side[0].meter = 5;
		w.active = 0;
		w.entry[0] = 0;
		w.scan = w.battery_low = w.warning = false;
		w.battery = 3;
		w.bottom[0] = 0;
		UI_MainDraw(&w, true);
		snprintf(path, sizeof path, "%s/main_wfm.ppm", dir);
		dump(path);
		/* the time since the last reception on both sides, a countdown in the battery's place; by changes as whole */
		w = v;
		side(&w.side[0], 14652000u, "", UI_TONE_NONE, "");
		side(&w.side[1], 46256250u, "CH-003 OPEN", UI_TONE_CTCSS, "100.0");
		w.side[0].high_power = w.side[1].high_power = true;
		w.side[0].meter = 0;
		w.side[1].shift = 1;
		w.active = 0;
		w.entry[0] = 0;
		w.battery_low = false;
		UI_MainDraw(&w, false);
		strcpy(w.side[0].since, "42S");
		w.side[0].since_new = true;
		strcpy(w.side[1].since, "5M");
		strcpy(w.battery_text, "09:58");
		w.timer = COLOR_WARN;
		w.bottom[0] = 0;
		UI_MainDraw(&w, false);
		snprintf(path, sizeof path, "%s/main_since.ppm", dir);
		dump(path);
		{
			static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
			UiMain_t x = w;
			x.side[0].state = UI_STATE_RX;   /* heard again, then quiet with the time again */
			x.side[0].meter = 5;
			x.side[0].since[0] = 0;
			UI_MainDraw(&x, false);
			UI_MainDraw(&w, false);
			memcpy(keep, fb, sizeof fb);
			UI_MainDraw(&w, true);
			if (memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: the time since a reception left something behind\n");
				return 1;
			}
		}
		UI_MainDraw(&v, true);           /* back to the scene the next checks expect */
	}

	/* the same scene drawn from scratch must look the same as the one drawn by changes */
	{
		static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
		memcpy(keep, fb, sizeof fb);
		memset(fb, 0xAA, sizeof fb);
		UI_MainDraw(&v, true);
		if (memcmp(keep, fb, sizeof fb)) {
			printf("FAIL: drawing only the changes left a different screen than a full redraw\n");
			return 1;
		}
	}
	/* the menu (src/ui/screen_menu.c): the first page (numbered sections with their item counts, ABOUT last), a section,
	 * a channel name being edited, and SYSTEM with the hidden items after a start with = held. Names and numbers
	 * as the app has them (ENABLE_KEYTEST on). */
	{
		static const char *const PAGE[] = { "CHANNEL", "SCAN", "TRANSMIT", "APPS", "BLUETOOTH", "SYSTEM", "ABOUT" };
		static const char *const PAGE_R[] = { "14", "18", "12", "8", "5", "32", 0 };
		static const char *const CH[] = { "SHIFT", "OFFSET", "TX POWER", "BANDWIDTH", "MODULATION", "STEP",
		                                  "SQUELCH" };
		static const char *const SYS[] = { "AUTO LOCK", "LOCK PTT", "MENU EXIT", "BUTTON MAP", "TASK MANAGER", "SLEEP NOW",
		                                   "KEY TEST", "REGION", "TX LOCK" };
		UiMenu_t m;
		memset(&m, 0, sizeof m);
		m.title = "MENU";
		m.count = 7;
		m.sel = 0;
		m.cursor = -1;
		for (int r = 0; r < 7; r++) {
			m.name[r] = PAGE[r];
			m.right[r] = PAGE_R[r];
			m.num[r] = (uint8_t)(r + 1);
		}
		strcpy(m.corner, "01/07");
		m.value = "MENU: OPEN";
		UI_MenuDraw(&m, true);
		snprintf(path, sizeof path, "%s/menu.ppm", dir);
		dump(path);
		{                                           /* What a key costs the panel, in pixels. This is what drawing by
		                                             * changes saves, and the last case must write nothing at all. */
			static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
			unsigned page, row, corner;
			UiMenu_t w = m;                         /* the first page, as it is on screen now */

			drawn = 0;
			UI_MenuDraw(&w, true);
			page = drawn;
			w.sel = 1;                              /* UP or DOWN: two rows move, and the value with them */
			w.value = "OPEN";
			drawn = 0;
			UI_MenuDraw(&w, false);
			row = drawn;
			strcpy(w.corner, "02/07");              /* a number typed in the corner: the corner alone */
			drawn = 0;
			UI_MenuDraw(&w, false);
			corner = drawn;
			memcpy(keep, fb, sizeof fb);
			drawn = 0;
			UI_MenuDraw(&w, false);                 /* nothing changed */
			if (drawn || memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: a menu drawn again with nothing changed wrote %u pixels\n", drawn);
				return 1;
			}
			printf("menu redraw in pixels: the page %u, a row %u, the corner %u, nothing %u\n", page, row, corner, drawn);
			UI_MenuDraw(&m, true);                  /* back to the scene the next checks expect */
		}
		{                                           /* a page is drawn over the page before it: the result must be the same as
		                                             * drawing that page into a blank panel */
			static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
			UiMenu_t u = m;
			u.title = "SYSTEM";
			u.count = 9;
			u.sel = 1;
			u.value = "ON";
			for (int r = 0; r < UI_MENU_ROWS; r++) {
				u.name[r] = SYS[r];
				u.num[r] = (uint8_t)(1 + r);
				u.right[r] = 0;
			}
			UI_MenuDraw(&u, true);
			memcpy(keep, fb, sizeof fb);
			memset(fb, 0xAA, sizeof fb);
			UI_MenuDraw(&u, true);
			if (memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: a menu page leaves something of the page before it\n");
				return 1;
			}
			/* One row scrolled off the top. The rows move up one and nothing is cleared first, so each row paints over
			 * the one it replaces. Drawn by changes, the panel must match that page drawn whole. */
			u.top = 1;
			u.sel = 4;
			for (int r = 0; r < UI_MENU_ROWS; r++)
				u.num[r] = (uint8_t)(2 + r);
			UI_MenuDraw(&u, true);                  /* the page the radio shows */
			u.top = 2;                              /* DOWN: one row on, and the selection with it */
			u.sel = 5;
			for (int r = 0; r < UI_MENU_ROWS; r++)
				u.num[r] = (uint8_t)(3 + r);
			UI_MenuDraw(&u, false);                 /* only what changed */
			memcpy(keep, fb, sizeof fb);
			memset(fb, 0xAA, sizeof fb);
			UI_MenuDraw(&u, true);
			if (memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: a menu scrolled a row is not that page drawn whole\n");
				return 1;
			}

			/* A page with fewer rows than the page before it, as APPS with three apps after a page of seven. The rows
			 * it hasn't got get their background, or the rows of the page before show through. */
			UI_MenuDraw(&m, true);                  /* the page of seven, as the next page finds it */
			u = m;
			u.count = 3;
			u.sel = 1;
			u.top = 0;
			u.value = "3 ITEMS";
			for (int r = 0; r < UI_MENU_ROWS; r++) {
				u.name[r] = r < 3 ? PAGE[r] : 0;
				u.right[r] = r < 3 ? PAGE_R[r] : 0;
			}
			UI_MenuDraw(&u, true);                  /* a page change is drawn whole (app.c sets s_redraw) */
			memcpy(keep, fb, sizeof fb);
			memset(fb, 0xAA, sizeof fb);
			UI_MenuDraw(&u, true);
			if (memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: a shorter menu page keeps rows of the page before it\n");
				return 1;
			}
			UI_MenuDraw(&m, true);
		}

		{
			static const char *const labels[] = {
				"VFO HIGHLIGHT", "DUAL VFO LAYOUT", "SINGLE VFO VIEW", "S-METER",
				"S-METER RATE", "MIC METER", "SHOW SCAN CH",
			};
			UiMenu_t look = { .count = 7, .number_count = 121, .sel = 5, .cursor = -1 };
			gSq3a.language = 1;
			look.title = UI_Local("APPEARANCE");
			look.value = UI_Local("ON");
			strcpy(look.corner, "106/121");
			for (unsigned r = 0; r < UI_MENU_ROWS; r++) {
				look.name[r] = UI_Local(labels[r]);
				look.num[r] = 101 + r;
			}
			UI_MenuDraw(&look, true);
			snprintf(path, sizeof path, "%s/menu_font_standard.ppm", dir);
			dump(path);
			memset(fb, 0xAA, sizeof fb);
			UI_MenuDrawText(&look, false, true, 0);
			for (unsigned r = 0; r < UI_MENU_LARGE_ROWS; r++) {
				bool ink = false;
				for (unsigned y = 13u + 14u * r; y < 25u + 14u * r; y++)
					for (unsigned x = 28; x < LCD_WIDTH; x++)
						ink |= fb[y][x] == COLOR_TEXT;
				if (!ink) {
					puts("FAIL: expected six visible rows in the larger menu");
					return 1;
				}
			}
			if (fb[97][0] != COLOR_BG || fb[98][0] != COLOR_DIM) {
				puts("FAIL: the larger menu leaves a stale strip or overlaps its divider");
				return 1;
			}
			snprintf(path, sizeof path, "%s/menu_font_medium.ppm", dir);
			dump(path);
			look.name[0] = PL_A PL_C PL_E PL_L PL_N PL_O PL_S PL_Z_ACUTE PL_Z_DOT;
			UI_MenuDrawText(&look, true, true, 0);
			unsigned x = 28, y = 13;
			if (fb[y + 12][x + 5] != COLOR_TEXT || fb[y + 12][x + 2 * 8 + 5] != COLOR_TEXT ||
			    fb[y + 6][x + 3 * 8 + 3] != COLOR_TEXT ||
			    fb[y][x + 7 * 8 + 4] != COLOR_TEXT || fb[y][x + 8 * 8 + 4] != COLOR_BG ||
			    fb[y + 1][x + 8 * 8 + 3] != COLOR_TEXT) {
				puts("FAIL: the menu font must draw Polish ogoneks, stroke, acute and dot");
				return 1;
			}
			look.submenu = true;
			look.value = "KLASYCZNY";
			look.count = 8;
			look.sel = 0;
			look.name[7] = "LAST VISIBLE";
			look.num[7] = 108;
			for (unsigned large = 0; large <= 1; large++) {
				memset(fb, 0xAA, sizeof fb);
				UI_MenuDrawText(&look, false, large, 0);
				unsigned seventh_or_eighth = 11u + (large ? 6u * 14u : 7u * 12u);
				bool ink = false;
				for (unsigned y = seventh_or_eighth; y < seventh_or_eighth + (large ? 13u : 9u); y++)
					for (unsigned x = 28; x < LCD_WIDTH; x++)
						ink |= fb[y][x] == COLOR_TEXT;
				if (!ink || fb[109][0] != COLOR_BG || fb[110][0] != COLOR_DIM) {
					puts("FAIL: the submenu must show an extra row above its compact footer");
					return 1;
				}
				for (unsigned y = 11; y < LCD_HEIGHT; y++)
					if (fb[y][0] == 0xAAAA) {
						puts("FAIL: the compact menu leaves an old row on screen");
						return 1;
					}
				unsigned first = LCD_HEIGHT, last = 0;
				for (unsigned y = 111; y < LCD_HEIGHT; y++)
					for (unsigned x = 0; x < LCD_WIDTH; x++)
						if (fb[y][x] == COLOR_WARN) {
							if (first == LCD_HEIGHT)
								first = y;
							last = y;
						}
				if (first + last != 111u + LCD_HEIGHT - 1u) {
					puts("FAIL: the compact menu value is not centered vertically");
					return 1;
				}
			}
			gSq3a.language = 0;
		}

		memset(&m, 0, sizeof m);                    /* an app's row: its version, then asked whether to delete it */
		m.title = "APPS";
		m.count = 4;
		m.sel = 2;
		m.cursor = -1;
		m.name[0] = "FM RADIO"; m.name[1] = "WEATHER"; m.name[2] = "SPECTRUM"; m.name[3] = "SNAKE";
		for (int r = 0; r < 4; r++)
			m.num[r] = (uint8_t)(1 + r);
		strcpy(m.corner, "03/04");
		m.value = "OPEN";
		m.note = "V1.0";
		UI_MenuDraw(&m, true);
		snprintf(path, sizeof path, "%s/menu_apps.ppm", dir);
		dump(path);
		{
			static uint16_t before[LCD_HEIGHT][LCD_WIDTH];
			static const struct { const char *value, *note; } cases[] = {
				{ "ON", 0 }, { "123456789M", 0 }, { "1234567890MS", 0 },
				{ "OPEN", "V1.0" }, { "DELETE?", "MENU TAK   EXIT NIE" },
			};
			for (unsigned submenu = 0; submenu <= 1; submenu++) {
				for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
					UiMenu_t save = m;
					save.submenu = submenu != 0;
					save.value = cases[i].value;
					save.note = cases[i].note;
					UI_MenuDraw(&save, true);
					memcpy(before, fb, sizeof before);
					save.saved = true;
					UI_MenuDraw(&save, false);
					if (fb[119][118] != COLOR_ACCENT) {
						puts("FAIL: the menu does not show the save icon");
						return 1;
					}
					for (unsigned y = 99; y < LCD_HEIGHT; y++) {
						for (unsigned x = 0; x < LCD_WIDTH; x++) {
							bool icon = x >= 118 && x < 126 && y >= 119 && y < 127;
							if ((icon && before[y][x] != COLOR_BG) || (!icon && fb[y][x] != before[y][x])) {
								printf("FAIL: saving moves or covers menu text in case %u\n", i);
								return 1;
							}
						}
					}
					save.saved = false;
					UI_MenuDraw(&save, false);
					if (memcmp(before, fb, sizeof before)) {
						puts("FAIL: hiding the save icon changes the menu");
						return 1;
					}
				}
			}
			UI_MenuDraw(&m, true);
		}
		{                                           /* DOWN moves to the next app: the value is the same word, OPEN, but the
		                                             * version under it is another, so the value line must be drawn again
		                                             * (2026-12-05) */
			static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
			UiMenu_t a = m;
			a.sel = 3;                              /* SNAKE */
			strcpy(a.corner, "04/04");
			a.note = "V1.3";
			UI_MenuDraw(&a, false);
			memcpy(keep, fb, sizeof fb);
			memset(fb, 0xAA, sizeof fb);
			UI_MenuDraw(&a, true);
			if (memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: the menu's value line keeps the note of the row before it\n");
				return 1;
			}
			UI_MenuDraw(&m, true);                  /* back to the scene the next checks expect */
		}
		m.value = "DELETE?";
		m.note = "MENU YES   EXIT NO";
		m.warn = true;
		UI_MenuDraw(&m, false);
		snprintf(path, sizeof path, "%s/menu_delete.ppm", dir);
		dump(path);

		{                                           /* a list that itself exceeds 99 items */
			UiMenu_t many = m;
			many.title = "APPLICATIONS";
			many.count = 115;
			many.sel = 99;
			many.top = UI_MenuTop(many.sel);
			many.value = "OPEN";
			many.note = "V1.0";
			many.warn = false;
			for (int r = 0; r < UI_MENU_ROWS; r++) {
				many.num[r] = (uint8_t)(many.top + r + 1);
				many.name[r] = "APPLICATION";
			}
			strcpy(many.corner, "100/115");
			UI_MenuDraw(&many, true);
			snprintf(path, sizeof path, "%s/menu_three_digits.ppm", dir);
			dump(path);
		}

		memset(&m, 0, sizeof m);
		m.title = "CHANNEL";
		m.count = 14;
		m.sel = 10;                                 /* SQUELCH, item 11 */
		m.top = UI_MenuTop(m.sel);
		m.cursor = -1;
		for (int r = 0; r < UI_MENU_ROWS; r++) {
			m.name[r] = CH[r];
			m.num[r] = (uint8_t)(m.top + r + 1);
		}
		strcpy(m.corner, "11/14");
		m.value = "3";
		UI_MenuDraw(&m, true);
		snprintf(path, sizeof path, "%s/menu_channel.ppm", dir);
		dump(path);

		m.sel = 1;                                  /* CH NAME, item 2, being edited */
		m.top = 0;
		{
			static const char *const TOP[] = { "FREQUENCY", "CH NAME", "RX TONE", "TX TONE", "SHIFT", "OFFSET",
			                                   "TX POWER" };
			for (int r = 0; r < UI_MENU_ROWS; r++) {
				m.name[r] = TOP[r];
				m.num[r] = (uint8_t)(r + 1);
			}
		}
		strcpy(m.corner, "ABC");             /* typing: letters (F: 123) */
		m.corner_warn = true;
		m.value = "CITY RPT";
		m.edit = true;
		m.cursor = 8;                                /* after the text: the next letter */
		UI_MenuDraw(&m, true);
		snprintf(path, sizeof path, "%s/menu_name.ppm", dir);
		dump(path);

		memset(&m, 0, sizeof m);
		m.title = "SYSTEM";
		m.count = 16;
		m.sel = 14;                                 /* REGION, item 15 */
		m.top = UI_MenuTop(m.sel);
		m.cursor = -1;
		for (int r = 0; r < UI_MENU_ROWS; r++) {
			m.name[r] = SYS[m.top + r - 7];
			m.num[r] = (uint8_t)(m.top + r + 1);
			m.hidden[r] = m.top + r >= 14;
		}
		strcpy(m.corner, "15/16");
		m.corner_warn = true;
		m.value = "US";
		m.edit = true;
		UI_MenuDraw(&m, true);
		snprintf(path, sizeof path, "%s/menu_hidden.ppm", dir);
		dump(path);
		{                                           /* a key draws only what changed, and that is the same screen */
			static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
			UiMenu_t n = m;
			UI_MenuDraw(&n, true);                  /* the page as it is, whole */
			n.sel = 12;                             /* the selection moved, its value with it */
			n.value = "OFF";
			UI_MenuDraw(&n, false);
			memcpy(keep, fb, sizeof fb);
			memset(fb, 0xAA, sizeof fb);
			UI_MenuDraw(&n, true);
			if (memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: the menu's changes are not the same screen as the whole page\n");
				return 1;
			}
			UI_MenuDraw(&m, true);
		}
		{
			static uint16_t classic[LCD_HEIGHT][LCD_WIDTH], detail[LCD_HEIGHT][LCD_WIDTH];
			UiMenu_t v = m;
			memcpy(classic, fb, sizeof fb);
			v.corner_warn = false;
			v.count = 14;
			strcpy(v.corner, "06/14");
			v.detail_title = "ODST" PL_E "P TX/RX";
			v.description = "ODST" PL_E "P TX/RX W MHZ. WPISZ W KHZ, NP. 7600.";
			v.detail_keys = "MENU OK  EXIT WR" PL_O PL_C;
			v.value = "7.600";
			v.note = "MENU: ZAPISZ";
			UI_MenuDraw(&v, false);               /* open the detail editor over the list */
			snprintf(path, sizeof path, "%s/menu_v2_pl.ppm", dir);
			dump(path);
			memcpy(detail, fb, sizeof fb);
			drawn = 0;
			UI_MenuDraw(&v, false);
			if (drawn) {
				printf("FAIL: unchanged Menu v2 wrote %u pixels\n", drawn);
				return 1;
			}
			v.value = "0.600";
			drawn = 0;
			UI_MenuDraw(&v, false);
			if (!drawn || drawn >= 4000u || memcmp(detail, fb, sizeof fb[0] * 33u) ||
			    memcmp(detail + 53, fb + 53, sizeof fb[0] * (LCD_HEIGHT - 53u))) {
				puts("FAIL: changing the value repainted the Menu v2 layout");
				return 1;
			}
			UI_MenuDraw(&m, false);
			if (memcmp(classic, fb, sizeof fb)) {
				puts("FAIL: leaving Menu v2 did not restore the list");
				return 1;
			}
			v.detail_title = "WATCH MODE";
			v.description = "PRIORITY TO VFO A. SCANS THE MULTIWATCH LIST ON VFO B.";
			v.detail_keys = "MENU OK  EXIT BACK";
			v.value = "MULTIWATCH VFO-B";
			v.note = 0;
			UI_MenuDraw(&v, false);
			snprintf(path, sizeof path, "%s/menu_v2_en.ppm", dir);
			dump(path);
		}
	}

	/* the apps (src/ui/screen_apps.c), with made-up readings */
	{
		/* spectrum: noise, a strong carrier left of centre, a weaker one right */
		UI_SpectrumFrame("12.5K 3.2MS", "-400K", "145.520", "+400K");
		for (int i = 0; i < UI_SPECTRUM_N; i++) {
			int h = 6 + (i * 7919) % 9;
			if (i >= 20 && i <= 22)
				h = i == 21 ? 70 : 38;
			if (i == 44)
				h = 30;
			UI_SpectrumBar((uint8_t)i, (uint8_t)h, i == 21);
		}
		UI_SpectrumPeak("PK 145.395 -76dBm", false);
		snprintf(path, sizeof path, "%s/app_spectrum.ppm", dir);
		dump(path);

		/* signal meter: a fox getting closer */
		static UiMeter_t m;
		memset(&m, 0, sizeof m);
		strcpy(m.left, "MR 012");
		strcpy(m.right, "FOX HUNT");
		m.dbm = -87;
		m.peak_dbm = -79;
		strcpy(m.sunits, "S9");
		m.hist_n = 90;
		for (int i = 0; i < m.hist_n; i++)
			m.hist[i] = (uint8_t)(8 + i * 30 / 90 + (i * 31) % 6);
		m.tick_sound = true;
		m.open = true;
		UI_MeterDraw(&m, true);
		snprintf(path, sizeof path, "%s/app_meter.ppm", dir);
		dump(path);

		/* The same S9+20 label must survive a change of the large dBm digits. */
		static uint16_t expected[LCD_HEIGHT][LCD_WIDTH];
		strcpy(m.left, "MR 020");
		strcpy(m.right, "SR3PO");
		m.dbm = -66;
		m.peak_dbm = -51;
		strcpy(m.sunits, "S9+20");
		m.tick_sound = false;
		m.hist_n = UI_METER_HIST;
		memset(m.hist, 35, sizeof m.hist);
		gSq3a.language = 1;
		UI_MeterDraw(&m, true);
		m.dbm = -64;
		drawn = 0;
		UI_MeterDraw(&m, false);
		unsigned digit_writes = drawn;
		memcpy(expected, fb, sizeof fb);
		UI_MeterDraw(&m, true);
		if (memcmp(expected, fb, sizeof fb) || digit_writes > 18u * 24u + 3u * 8u) {
			printf("FAIL: SIGNAL METER digit update clipped text or redrew too much (%u pixels)\n", digit_writes);
			return 1;
		}
		snprintf(path, sizeof path, "%s/app_meter_sq3a.ppm", dir);
		dump(path);
		printf("SIGNAL METER: -66 to -64 dBm wrote %u pixels\n", digit_writes);
		drawn = 0;
		UI_MeterDraw(&m, false);
		if (drawn) {
			printf("FAIL: steady reading redrew %u pixels\n", drawn);
			return 1;
		}
		/* A constant peak and history isolate the digits, S-units, and the level bar. */
		m.dbm = -85;
		strcpy(m.sunits, "S9");
		UI_MeterDraw(&m, true);
		for (int i = 0; i < 10; i++) {
			gAppsUptimeMs += 100u;
			m.dbm = (i % 2 == 0) ? -86 : -85;
			drawn = 0;
			UI_MeterDraw(&m, false);
			if (drawn) {
				puts("FAIL: SIGNAL METER toggled between adjacent dBm readings");
				return 1;
			}
		}

		m.dbm = -83;                     /* changes >= 2 dB are immediate */
		strcpy(m.sunits, "S9+10");
		UI_MeterDraw(&m, false);
		memcpy(expected, fb, sizeof fb);
		UI_MeterDraw(&m, true);
		if (memcmp(expected, fb, sizeof fb)) {
			puts("FAIL: SIGNAL METER delayed a 2 dB change");
			return 1;
		}
		m.dbm = -84;
		strcpy(m.sunits, "S9");
		UI_MeterDraw(&m, false);
		gAppsUptimeMs += 249u;
		UI_MeterDraw(&m, false);
		if (memcmp(expected, fb, sizeof fb)) {
			puts("FAIL: SIGNAL METER changed before 250 ms, or changed S-units separately");
			return 1;
		}
		gAppsUptimeMs += 1u;
		UI_MeterDraw(&m, false);
		if (!memcmp(expected, fb, sizeof fb)) {
			puts("FAIL: SIGNAL METER held a steady 1 dB change for too long");
			return 1;
		}
		memcpy(expected, fb, sizeof fb);
		UI_MeterDraw(&m, true);
		if (memcmp(expected, fb, sizeof fb)) {
			puts("FAIL: SIGNAL METER did not update dBm, S-units and the bar together");
			return 1;
		}
		puts("SIGNAL METER: no flicker on 1 dB alternation, 250 ms to accept a steady change");

		/* Once full, the history can scroll with identical first and last samples. */
		m.hist[62]++;
		drawn = 0;
		UI_MeterDraw(&m, false);
		if (drawn != 1 || fb[75][64] != COLOR_ACCENT) {
			printf("FAIL: one pixel of history changed, wrote %u\n", drawn);
			return 1;
		}
		for (int i = 0; i < 10; i++) {
			static const int level[] = { -100, -98, -93, -83, -40, -30, -160, -9, 0, -65 };
			m.dbm = m.peak_dbm = (int16_t)level[i];
			strcpy(m.sunits, m.dbm >= -83 ? "S9+60" : "S7");
			m.hist[i] = (uint8_t)(i * 6);
			m.hist_n = i == 6 ? 0 : UI_METER_HIST;
			m.tick_sound = i % 2;
			m.open = i % 3 != 0;
			m.tx = i == 7;
			strcpy(m.bottom, i == 4 ? "TUNE 145.5__" : "");
			UI_MeterDraw(&m, false);
			memcpy(expected, fb, sizeof fb);
			UI_MeterDraw(&m, true);
			if (memcmp(expected, fb, sizeof fb)) {
				printf("FAIL: stale SIGNAL METER pixels at %d dBm\n", level[i]);
				return 1;
			}
			for (int y = 46; y < 58; y++) {
				unsigned marker = 0;
				for (int x = 0; x < LCD_WIDTH; x++)
					marker += fb[y][x] == COLOR_TEXT;
				if (marker != (y >= 48 && y < 56 ? 2u : 0u)) {
					printf("FAIL: SIGNAL METER peak outside its track at %d dBm\n", level[i]);
					return 1;
				}
			}
		}
		gSq3a.language = 0;

		/* system info */
		UiInfo_t p;
		memset(&p, 0, sizeof p);
		p.title = "SYSTEM INFO";
		p.label[0] = "BATTERY";  p.value[0] = "7.42V 63%";
		p.label[1] = "CALIB";    p.value[1] = "OK";
		p.label[2] = "FLASH";    p.value[2] = "OK";
		p.label[3] = "CHANNELS"; p.value[3] = "37 USED";
		p.label[4] = "TX LOCK";  p.value[4] = "HAM US";
		p.label[5] = "UPTIME";   p.value[5] = "1:23:45";
		p.label[6] = "VERSION";  p.value[6] = "1.0.18";
		p.label[7] = "BUILD";    p.value[7] = "81689c1";
		p.label[8] = "START";    p.value[8] = "NORMAL";
		p.hint = "ANY KEY: BACK";
		UI_InfoDraw(&p, true);
		snprintf(path, sizeof path, "%s/app_sysinfo.ppm", dir);
		dump(path);

		/* FM radio, with its diagnostic lines as they should read when it runs */
		static UiFm_t fm;
		memset(&fm, 0, sizeof fm);
		strcpy(fm.freq, "101.5");
		fm.stereo = true;
		fm.level = 72;
		fm.vol = 10;
		strcpy(fm.diag[0], "S9 CK0200/01C2 H10272");
		strcpy(fm.diag[1], "IRQ/S 1172 PK 9311");
		strcpy(fm.diag[2], "OUT/S 48000 DR 0 A0");
		strcpy(fm.bottom, "=SEEK A/B RDS * F+UP");
		gUiStatus.fkey = UI_F_KEY;
		UI_FmDraw(&fm, true);
		gUiStatus.fkey = UI_F_NONE;
		snprintf(path, sizeof path, "%s/app_fm.ppm", dir);
		dump(path);

		/* a call over an app's bar, answering it, and the app's own bar after it, changed meanwhile */
		{
			static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
			UI_StatusRefresh();
			strcpy(gUiStatus.call, "B: CITY RPTR 70");
			gUiStatus.call_bars = 5;
			UI_StatusRefresh();
			snprintf(path, sizeof path, "%s/app_call.ppm", dir);
			dump(path);
			UI_TitleRight("MONO", COLOR_WARN);
			strcpy(gUiStatus.call, "A: 462.5625");
			gUiStatus.call_tx = true;
			gUiStatus.call_bars = 7;
			UI_StatusRefresh();
			snprintf(path, sizeof path, "%s/app_call_tx.ppm", dir);
			dump(path);
			gUiStatus.call[0] = 0;
			gUiStatus.call_tx = false;
			UI_StatusRefresh();
			memcpy(keep, fb, sizeof fb);
			UI_TitleBar("FM RADIO", "");
			UI_TitleRight("MONO", COLOR_WARN);
			if (memcmp(keep, fb, sizeof fb)) {
				printf("FAIL: the bar after a call\n");
				return 1;
			}
			strcpy(gUiStatus.battery_text, "1:05");
			gUiStatus.timer = COLOR_INFO;
			UI_StatusRefresh();
			snprintf(path, sizeof path, "%s/app_timerbar.ppm", dir);
			dump(path);
			gUiStatus.battery_text[0] = 0;
			gUiStatus.timer = 0;
			UI_StatusRefresh();
		}

		/* FM radio in a normal build: no diagnostics, RDS station name and radio text instead */
		memset(fm.diag, 0, sizeof fm.diag);
		strcpy(fm.freq, "101.1");
		strcpy(fm.ps, "WOPN    ");
		strcpy(fm.rt, "NOW PLAYING: SOME SON");
		UI_FmDraw(&fm, true);
		snprintf(path, sizeof path, "%s/app_fm_rds.ppm", dir);
		dump(path);

		/* the RDS page (A/B), as the FM app fills it */
		static UiRds_t rp;
		static const char *const RL[UI_RDS_LINES] = {
			"PI 7B33 WOPN", "PS  WOPN", "PTY 10 COUNTRY", "PTYN COUNTRY!", "TP1 TA0 MUSIC DI 0001",
			"UTC 2026-11-27 07:45", "LOCAL 02:45 -5.0H", "AF 101.1 103.3", "NOW PLAYING: SOME SON",
			"G BY SOMEONE ON WOPN ", "101.1                ", "S P 453/0 0 2 4 A" };
		memset(&rp, 0, sizeof rp);
		strcpy(rp.right, "101.1");
		for (int i = 0; i < UI_RDS_LINES; i++)
			strcpy(rp.line[i], RL[i]);
		UI_RdsDraw(&rp, true);
		snprintf(path, sizeof path, "%s/app_rds.ppm", dir);
		dump(path);

		/* channel book, drawn with the menu screen */
		static const char *const CH[] = { "001 CALLING", "002 145.500", "005 CITY RPTR", "012 W1AW",
		                                  "013 GMRS 20", "020 MARINE 16", "021 NOAA 1" };
		UiMenu_t c;
		memset(&c, 0, sizeof c);
		c.title = "CHANNELS";
		c.count = 7;
		c.sel = 2;
		c.cursor = -1;
		for (int r = 0; r < 7; r++)
			c.name[r] = CH[r];
		strcpy(c.corner, "CH 5");
		c.value = "146.94000";
		UI_MenuDraw(&c, true);
		snprintf(path, sizeof path, "%s/app_channels.ppm", dir);
		dump(path);

		/* snake */
		UI_GameFrame("SNAKE");
		UI_GameScore("SCORE 7");
		for (int i = 0; i < 9; i++)
			UI_GameCell((uint8_t)(6 + i), 9, i == 8 ? COLOR_ACCENT : COLOR_RX);
		for (int i = 0; i < 3; i++)
			UI_GameCell(5, (uint8_t)(9 - i), COLOR_RX);
		UI_GameCell(16, 4, COLOR_TX);
		snprintf(path, sizeof path, "%s/app_snake.ppm", dir);
		dump(path);

		/* WATERFALL, FREQ LIST, MARINE, TIMER and HAM REF are apps of UV-5R-Mini-Apps since 1.0.18 (commit 67eae4d took
		 * their sources out of this repo), so this preview has no scenes for them. */

		/* FREQ COPY, as app/fcopy.c lays it out, a radio caught */
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		UI_TitleBar("FREQ COPY", "");
		UI_PrintString("FREQ", 2, 14, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString("TONE", 2, 46, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString("146.52000 ", 2, 24, COLOR_ACCENT, COLOR_BG, 2);
		UI_PrintString("100.0HZ   ", 2, 56, COLOR_ACCENT, COLOR_BG, 2);
		UI_PrintString("SCAN CMP. ", 2, 80, COLOR_TEXT, COLOR_BG, 2);
		UI_PrintPadded("MENU SAVE  * AGAIN", 2, 118, COLOR_DIM, COLOR_BG, 21);
		snprintf(path, sizeof path, "%s/app_fcopy.ppm", dir);
		dump(path);

		/* MORSE, as app/morseapp.c lays it out: reading a CQ, then typing */
		for (int typing = 0; typing < 2; typing++) {
			static const char *const R[2][10] = {
				{ "HEARD  18 WPM", "", "CQ CQ CQ DE W1AW W1AW", "W1AW K", "SEND ON A 146.52000",
				  "CQ CQ DE N0CALL K", "SPEED 15 WPM (UP/DN)", "MENU TYPE A MESSAGE", "1 TRANSMIT IT",
				  "2 PLAY   3 PRACTICE" },
				{ "HEARD  18 WPM", "", "CQ CQ CQ DE W1AW W1AW", "W1AW K", "TYPE THE MESSAGE",
				  "CQ CQ DE N0C_     ABC", "2-9 LETTERS  0 SPACE", "SAME KEY: NEXT LETTER",
				  "* DELETE  # ABC/123", "MENU DONE" } };
			static const uint8_t Y[10] = { 13, 23, 33, 43, 66, 76, 86, 96, 106, 118 };
			ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
			UI_TitleBar("MORSE", "");
			UI_TitleRight("RX", COLOR_RX);
			for (int r = 0; r < 10; r++)
				UI_PrintPadded(R[typing][r], 2, Y[r], r == 4 ? (typing ? COLOR_WARN : COLOR_ACCENT)
				               : (r >= 1 && r <= 3) || r == 5 ? COLOR_TEXT : typing && r == 9 ? COLOR_ACCENT
				               : COLOR_DIM, COLOR_BG, 21);
			UI_PrintPadded("CARRIER 172       KEY", 2, 53, COLOR_RX, COLOR_BG, 21);
			snprintf(path, sizeof path, "%s/app_morse%s.ppm", dir, typing ? "_type" : "");
			dump(path);
		}

		APP_WEATHER.enter();
		APP_WEATHER.tick(true);
		if (listening != 16247500u) {
			printf("WEATHER did not choose the strongest\n");
			bad++;
		}
		snprintf(path, sizeof path, "%s/app_weather.ppm", dir);
		dump(path);
		APP_WEATHER.key(KEY_ACT_DOWN);       /* WX2, then past the ends */
		if (listening != 16240000u || (APP_WEATHER.key(KEY_7), listening != 16252500u)
		    || (APP_WEATHER.key(KEY_ACT_UP), listening != 16255000u)) {
			printf("WEATHER keys\n");
			bad++;
		}
		APP_HEARD.enter();
		APP_HEARD.tick(true);
		APP_HEARD.key(KEY_ACT_DOWN);
		APP_HEARD.key(KEY_ACT_DOWN);
		snprintf(path, sizeof path, "%s/app_heard.ppm", dir);
		dump(path);
		if (APP_HEARD.key(KEY_ACT_MENU) != APPS_CHANNEL || gAppsChannel != 21 || (APP_HEARD.key(KEY_ACT_UP), APP_HEARD.key(KEY_ACT_MENU)) != APPS_TUNE
		    || gAppsTune != 14652000u || (APP_HEARD.key(KEY_0), APP_HEARD.key(KEY_ACT_MENU)) != APPS_STAY) {
			printf("HEARD keys\n");
			bad++;
		}

		/* the main screen reading Morse on the bottom line */
		{
			static UiMain_t m;
			memset(&m, 0, sizeof m);
			m.signal_readout = true;
			side(&m.side[0], 14405000u, "", UI_TONE_NONE, "");
			side(&m.side[1], 44600625u, "CH-003 PMR3", UI_TONE_CTCSS, "88.5");
			m.side[0].state = UI_STATE_RX;
			m.side[0].meter = 5;
			m.side[0].squelch = 3; m.side[1].squelch = 3; m.battery = 3;
			strcpy(m.bottom, "CW CQ DE W1AW K");
			m.bottom_color = COLOR_ACCENT;
			UI_MainDraw(&m, true);
			snprintf(path, sizeof path, "%s/main_cw.ppm", dir);
			dump(path);
		}
	}

	{
		static uint16_t incremental[LCD_HEIGHT][LCD_WIDTH];
		gSq3a.language = 1;
		UI_SignalView(14552000u, 'A', -113, -113, -116, 3, true);
		snprintf(path, sizeof path, "%s/signal_zoom.ppm", dir);
		dump(path);
		UI_SignalView(14552000u, 'A', -109, -113, -116, 3, false);
		if (fb[97][122] != COLOR_WARN) {
			puts("FAIL: the zoom marker should stop at the edge for an out-of-range reading");
			return 1;
		}
		UI_SignalView(14552000u, 'A', -210, -109, -116, 3, false);
		memcpy(incremental, fb, sizeof fb);
		UI_SignalView(14552000u, 'A', -210, -210, -116, 3, true);
		if (memcmp(incremental, fb, sizeof fb)) {
			puts("FAIL: the signal view or its zoom keeps stale pixels after the level falls");
			return 1;
		}
		UI_SignalView(14552000u, 'A', -210, -210, -210, 0, true);
		snprintf(path, sizeof path, "%s/signal_fallback_pl.ppm", dir);
		dump(path);
		gSq3a.language = 0;
		UI_SignalView(14552000u, 'A', -210, -210, -210, 0, true);
		snprintf(path, sizeof path, "%s/signal_fallback_en.ppm", dir);
		dump(path);
	}

	if (bad) {
		printf("FAIL: %u pixels or windows off the screen\n", bad);
		return 1;
	}
	printf("ui_preview: all passed\n");
	return 0;
}
