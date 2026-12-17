/* Open-UV5R-Mini: FM broadcast radio (ENABLE_APP_FM), 64-108 MHz, on the AC695N's own FM receiver through the
 * speaker (platform/jl_sdk/fmrx.h). Stock has one too (its FM RADIO side-key action); this is ours, on JieLi's FM
 * library from the public SDK.
 *
 * UP/DOWN seek in either direction or tune by 100 kHz, as set in MENU. Digits enter a frequency, = starts or
 * stops seeking, A/B or V/M opens RDS, * and # set volume. The BK4819 watches the VFO while FM plays.
 *
 * FM starts automatically after drawing the screen. MENU retries if the receiver could not be opened.
 * The previous startup trace (fmrx.h) remains visible until the receiver opens successfully.
 *
 * Transmit (ENABLE_APP_FMTX, off by default; platform/jl_sdk/fmtx.h): 0 (before any digit) switches the FM block from
 * receiving to transmitting on the same frequency (87.5-108 MHz) and back. While on air: = picks the sound (carrier,
 * 1 kHz tone, a Morse ID), * and # the power (0-3), tuning as when listening; it stops by itself after 15 minutes.
 * The output is the MCU's PB11 with no antenna: range of a few metres, the low-power unlicensed kind. */
#include "app/apps.h"
#include "ui/lang.h"
#if APP_FM_ENABLE
#include "app/app.h"
#include "app/bcast.h"
#include "app/fmdiag.h"
#include "app/keys.h"
#include "platform/jl_sdk/fmrx.h"
#if APP_FMTX_ENABLE
#include "platform/jl_sdk/fmtx.h"
#endif
#include "radio/radio.h"
#include "radio/rds.h"
#include "ui/screen_apps.h"
#include "ui/status.h"
#include "driver/system.h"
#include "driver/st7735s.h"
#include "ui/helper.h"
#include "ui/theme.h"

#define FM_SEEK_DWELL_MS 20u             /* the SDK also waits for the tuner on each step */
#define FM_SEEK_DISPLAY_MS 150u
#define FM_SEEK_STEP 100u                /* kHz */
#if APP_FMTX_ENABLE
#define APP_FMTX_HELP "0       TRANSMIT\n"
#else
#define APP_FMTX_HELP ""
#endif
#if APP_FMTX_ENABLE
static bool s_tx;                        /* on air (fmtx.h) */
#define APP_FMTX_ON() s_tx
#else
#define APP_FMTX_ON() false
#endif

static UiFm_t   s_f;
static uint32_t s_khz = 100700u;         /* kept while the radio is on */
static uint8_t  s_vol = 10;
static uint32_t s_typed_v;
static uint8_t  s_typed;
static int8_t   s_seek;                  /* -1 down, 0 playing, +1 up */
static uint16_t s_ms, s_msg_ms, s_seek_ms, s_seek_left, s_seek_display;
static uint32_t s_seek_from;
static bool     s_step_tune, s_resume, s_menu;
static uint8_t  s_menu_row;
static bool     s_ok, s_started;
static uint32_t s_mode;
static uint8_t  s_rt_len, s_rt_off;      /* RDS radio text: its length, where the scrolling window starts */
static uint16_t s_rt_ms;
static bool     s_rds_view;              /* A/B: all of RDS instead of the FM screen */
static UiRds_t  s_r;
static bool     s_rds_new;

static void draw(bool full);

static char *put_hex(char *p, uint32_t v, int digits)
{
	for (int i = digits - 1; i >= 0; i--) {
		uint32_t d = (v >> (4 * i)) & 0xFu;
		*p++ = (char)(d < 10u ? '0' + d : 'A' + d - 10u);
	}
	*p = 0;
	return p;
}

static void copy(char *d, const char *s, unsigned n)
{
	while (n-- > 1 && *s)
		*d++ = *s++;
	*d = 0;
}

#if APP_FMTX_ENABLE
static char *copy_to(char *d, const char *s)
{
	while (*s)
		*d++ = *s++;
	*d = 0;
	return d;
}
#endif

static void freq_text(void)
{
	char *p = APPS_PutInt(s_f.freq, (int)(s_khz / 1000u));
	*p++ = '.';
	*p++ = (char)('0' + s_khz / 100u % 10u);
	*p = 0;
}

static void say(const char *t, bool warn)
{
	copy(s_f.bottom, UI_AppText(t), sizeof s_f.bottom);
	s_f.bottom_warn = warn;
	s_msg_ms = 2000;
}

static void hint(void)
{
	copy(s_f.bottom, UI_AppText(s_seek ? "SEARCHING..." : "MENU      A/B RDS"), sizeof s_f.bottom);
	s_f.bottom_warn = false;
}

static void typed_text(void)
{
	char *p = s_f.bottom;

	copy(p, UI_AppText("TUNE "), sizeof s_f.bottom);
	while (*p)
		p++;
	p = APPS_PutInt(p, (int)s_typed_v);
	*p++ = '_';
	*p = 0;
	s_f.bottom_warn = true;
	s_msg_ms = 0;
}

/* the radio text window: 21 characters of it, scrolling when it is longer */
static void rt_window(void)
{
	const char *rt = RDS_Info()->rt;
	unsigned i;

	if (s_rt_len <= 21u) {
		for (i = 0; i < s_rt_len; i++)
			s_f.rt[i] = rt[i];
		s_f.rt[i] = 0;
		return;
	}
	for (i = 0; i < 21u; i++) {          /* round and round, three spaces between the end and the start */
		unsigned k = (s_rt_off + i) % (s_rt_len + 3u);
		s_f.rt[i] = k < s_rt_len ? rt[k] : ' ';
	}
	s_f.rt[21] = 0;
}

/* RDS changed: the station name (once its PI is known) and the radio text */
static void rds_text(void)
{
	const RdsInfo_t *r = RDS_Info();
	unsigned n = 64;

	if (r->pi)
		copy(s_f.ps, r->ps, sizeof s_f.ps);
	else
		s_f.ps[0] = 0;
	while (n && r->rt[n - 1u] == ' ')
		n--;
	if (n != s_rt_len)
		s_rt_off = 0;
	s_rt_len = (uint8_t)n;
	rt_window();
}

/* "98.9" style: tenths of MHz */
static char *put_mhz(char *p, uint32_t tenths)
{
	p = APPS_PutInt(p, (int)(tenths / 10u));
	*p++ = '.';
	*p++ = (char)('0' + tenths % 10u);
	*p = 0;
	return p;
}

static char *put_str(char *p, const char *t)
{
	while (*t)
		*p++ = *t++;
	*p = 0;
	return p;
}

static char *put_2(char *p, unsigned v)
{
	*p++ = (char)('0' + v / 10u % 10u);
	*p++ = (char)('0' + v % 10u);
	*p = 0;
	return p;
}

/* the RDS page: everything the decoder has */
static void rds_page(bool full)
{
	const RdsInfo_t *r = RDS_Info();
	char *p, cs[5];

	for (unsigned i = 0; i < UI_RDS_LINES; i++)
		s_r.line[i][0] = 0;
	put_mhz(s_r.right, s_khz / 100u);

	p = put_str(s_r.line[0], "PI ");               /* "PI 7B33 WOPN ECC A0" */
	if (r->pi) {
		p = put_hex(p, r->pi, 4);
		RDS_CallSign(r->pi, cs);
		if (cs[0]) {
			*p++ = ' ';
			p = put_str(p, cs);
		}
	} else
		p = put_str(p, "----");
	if (r->ecc) {
		p = put_str(p, " ECC ");
		put_hex(p, r->ecc, 2);
	}
	p = put_str(s_r.line[1], "PS  ");
	const char *name = r->ps;
	while (*name == ' ')
		name++;
	put_str(p, *name ? r->ps : UI_AppText("NO RDS YET"));
	p = put_str(s_r.line[2], "PTY ");
	p = APPS_PutInt(p, r->pty);
	*p++ = ' ';
	put_str(p, RDS_PtyName(r->pty));
	p = put_str(s_r.line[3], "PTYN ");
	put_str(p, r->ptyn);
	p = put_str(s_r.line[4], r->tp ? "TP1 " : "TP0 ");   /* "TP1 TA0 MUSIC DI 0001" */
	p = put_str(p, r->ta ? "TA1 " : "TA0 ");
	p = put_str(p, UI_AppText(r->ms ? "MUSIC DI " : "VOICE DI "));
	for (int b = 3; b >= 0; b--)
		*p++ = (char)('0' + ((r->di >> b) & 1u));
	*p = 0;
	if (r->ct) {                                     /* "UTC 2026-11-27 07:45", "LOCAL 02:45 -5.0H" */
		int32_t m;
		p = put_str(s_r.line[5], "UTC ");
		p = APPS_PutInt(p, r->ct_year);
		*p++ = '-';
		p = put_2(p, r->ct_month);
		*p++ = '-';
		p = put_2(p, r->ct_day);
		*p++ = ' ';
		p = put_2(p, r->ct_hour);
		*p++ = ':';
		put_2(p, r->ct_min);
		m = (int32_t)r->ct_hour * 60 + r->ct_min + r->ct_offset * 30;
		m = (m % 1440 + 1440) % 1440;
		p = put_str(s_r.line[6], UI_AppText("LOCAL "));
		p = put_2(p, (unsigned)(m / 60));
		*p++ = ':';
		p = put_2(p, (unsigned)(m % 60));
		*p++ = ' ';
		*p++ = r->ct_offset < 0 ? '-' : '+';
		{
			unsigned h = (unsigned)(r->ct_offset < 0 ? -r->ct_offset : r->ct_offset);
			p = APPS_PutInt(p, (int)(h / 2u));
			p = put_str(p, h & 1u ? ".5H" : ".0H");
		}
	} else
		put_str(s_r.line[5], UI_AppText("UTC NOT YET (4A)"));
	p = put_str(s_r.line[7], "AF");                  /* as many as fit */
	for (unsigned i = 0; i < r->naf && p - s_r.line[7] <= 15; i++) {
		*p++ = ' ';
		p = put_mhz(p, 875u + r->af[i]);
	}
	for (unsigned l = 0; l < 3u; l++) {             /* radio text, 3 lines */
		for (unsigned i = 0; i < 21u; i++)
			s_r.line[8 + l][i] = r->rt[21u * l + i];
		s_r.line[8 + l][21] = 0;
	}
	p = put_str(s_r.line[11], r->sync ? "S " : "- ");   /* "S P 109/199 0 2 4 A" */
	p = put_str(p, r->pilot ? "P " : "- ");
	p = APPS_PutInt(p, (int)(r->blocks_ok > 9999u ? 9999u : r->blocks_ok));
	*p++ = '/';
	p = APPS_PutInt(p, (int)(r->blocks_bad > 9999u ? 9999u : r->blocks_bad));
	for (unsigned t = 0; t < 16u && p - s_r.line[11] < 19; t++)   /* group types seen, hex */
		if (r->group_seen & (1u << t)) {
			*p++ = ' ';
			*p++ = (char)(t < 10u ? '0' + t : 'A' + t - 10u);
		}
	*p = 0;
	UI_RdsDraw(&s_r, full);
}

static void draw(bool full)
{
	if (s_menu) {
		static const char *const rows[] = { "UP", "DOWN", "UP/DN", "RDS" };

		if (!full)
			return;
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		UI_TitleBar("FM RADIO", "MENU");
		for (unsigned i = 0; i < sizeof rows / sizeof *rows; i++) {
			uint8_t y = (uint8_t)(20u + i * 18u);
			uint16_t bg = i == s_menu_row ? COLOR_BAR : COLOR_BG;
			UI_PrintPadded(UI_AppText(rows[i]), 2, y, COLOR_TEXT, bg, 20);
			if (i <= 2u)
				UI_PrintPadded(UI_AppText(i == 2u && s_step_tune ? "TUNE" : "SCAN"), 43, y, COLOR_INFO, bg, 13);
		}
		UI_PrintPadded("MENU OK   EXIT", 2, 116, COLOR_DIM, COLOR_BG, 20);
	} else if (s_rds_view)
		rds_page(full);
	else
		UI_FmDraw(&s_f, full);
}

static bool tune(uint32_t khz)
{
	s_f.ps[0] = s_f.rt[0] = 0;
	s_f.stereo = s_rds_new = false;
	s_rt_len = s_rt_off = 0;
	if (khz < FMRX_MIN_KHZ)
		khz = FMRX_MAX_KHZ;
	else if (khz > FMRX_MAX_KHZ)
		khz = FMRX_MIN_KHZ;
	s_khz = khz;
	freq_text();
#if APP_FMTX_ENABLE
	if (s_tx) {
		if (khz < FMTX_MIN_KHZ || khz > FMTX_MAX_KHZ) {
			s_khz = khz < FMTX_MIN_KHZ ? FMTX_MAX_KHZ : FMTX_MIN_KHZ;
			freq_text();
		}
		(void)FMTX_Tune(s_khz);
		draw(false);
		return false;
	}
#endif
	return FMRX_Tune(khz);
}

static void seek_stop(bool found)
{
	if (!s_seek)
		return;
	s_seek = 0;
	if (!found)
		tune(s_seek_from);
	FMRX_SetVolume(s_vol);
	hint();
}

static void seek_start(int8_t dir)
{
	if (!s_seek)
		s_seek_from = s_khz;
	s_seek = dir;
	s_seek_left = (FMRX_MAX_KHZ - FMRX_MIN_KHZ) / FM_SEEK_STEP;
	s_seek_ms = FM_SEEK_DWELL_MS;
	s_seek_display = FM_SEEK_DISPLAY_MS;
	s_typed = 0;
	s_msg_ms = 0;
	s_rds_view = false;
	s_f.level = 0;
	FMRX_SetVolume(0);
	hint();
}

/* digits: "1015" -> 101.5 MHz, "885" -> 88.5 MHz */
static void typed_tune(void)
{
	uint32_t v = s_typed_v, khz;

	s_typed = 0;
	if (v >= 640u && v <= 1080u)
		khz = v * 100u;
	else if (v >= 64u && v <= 108u)
		khz = v * 1000u;
	else {
		say("64-108 MHZ ONLY", true);
		return;
	}
	hint();
	tune(khz);
}

static void diag(void) { FMDIAG_Live(s_f.diag); }

static void last_try(void) { FMDIAG_Last(s_f.diag); }

static void start(uint32_t mode)
{
	s_mode = mode;
	s_started = true;
	copy(s_f.bottom, UI_AppText("STARTING..."), sizeof s_f.bottom);
	draw(false);
	FMRX_SetVolume(s_seek ? 0 : s_vol);
	s_ok = FMDIAG_Open(s_khz, mode);
	if (!s_ok)
		seek_stop(false);
	if (s_ok)
		for (unsigned i = 0; i < 3u; i++)
			s_f.diag[i][0] = 0;       /* stale diagnostics hide the RDS station and radio text */
	diag();
	if (!s_ok)
		say(FMRX_TooFast() ? "FM CLOCK WRONG: OFF" : "FM DID NOT START", true);
	else if (!(mode & FMRX_RX))
		copy(s_f.bottom, UI_AppText("1KHZ TONE VOL * F+UP"), sizeof s_f.bottom);
	else
		hint();
	draw(false);
}

#if APP_FMTX_ENABLE
#define TX_LIMIT_S 900u                  /* on air at most 15 minutes, then back to listening */
static uint8_t  s_tx_pwr, s_tx_what = FMTX_TONE;
static uint16_t s_tx_s, s_tx_ms;
static uint16_t s_mo_ms;                 /* Morse: time left in this element */
static uint8_t  s_mo_ch, s_mo_el;        /* the character, the element in it */
static bool     s_mo_on;
static const char MORSE_TEXT[] = "VVV DE OPEN UV5R MINI   ";
#define DOT_MS 80u                       /* 15 words a minute */
/* letters and digits as dots (1) and dashes (3), most significant first, ended by a 1 bit above them */
static uint8_t morse_code(char c)
{
	static const uint8_t L[26] = { 0x06, 0x11, 0x15, 0x09, 0x02, 0x14, 0x0B, 0x10, 0x04, 0x1E, 0x0D, 0x12, 0x07,
		0x05, 0x0F, 0x16, 0x1B, 0x0A, 0x08, 0x03, 0x0C, 0x18, 0x0E, 0x19, 0x1D, 0x13 };
	static const uint8_t D[10] = { 0x3F, 0x2F, 0x27, 0x23, 0x21, 0x20, 0x30, 0x38, 0x3C, 0x3E };
	if (c >= 'A' && c <= 'Z')
		return L[c - 'A'];
	if (c >= '0' && c <= '9')
		return D[c - '0'];
	return 0;                            /* a space */
}
static uint8_t code_len(uint8_t c) { uint8_t n = 0; while (c > 1u) { c >>= 1; n++; } return n; }

static void morse_tick(void)
{
	if (s_mo_ms > APP_TICK_MS) {
		s_mo_ms = (uint16_t)(s_mo_ms - APP_TICK_MS);
		return;
	}
	if (s_mo_on) {                       /* an element ends: a gap of one dot, or three at the character's end */
		uint8_t c = morse_code(MORSE_TEXT[s_mo_ch]);
		s_mo_on = false;
		FMTX_Key(false);
		if (++s_mo_el >= code_len(c)) {
			s_mo_el = 0;
			s_mo_ch = (uint8_t)((s_mo_ch + 1u) % (sizeof MORSE_TEXT - 1u));
			s_mo_ms = 3u * DOT_MS;
		} else
			s_mo_ms = DOT_MS;
		return;
	}
	uint8_t c = morse_code(MORSE_TEXT[s_mo_ch]);
	if (!c) {                            /* a space: seven dots in all (three already) */
		s_mo_ch = (uint8_t)((s_mo_ch + 1u) % (sizeof MORSE_TEXT - 1u));
		s_mo_ms = 4u * DOT_MS;
		return;
	}
	uint8_t n = code_len(c);
	bool dash = (c >> (n - 1u - s_mo_el)) & 1u;
	s_mo_on = true;
	FMTX_Key(true);
	s_mo_ms = (uint16_t)((dash ? 3u : 1u) * DOT_MS);
}

static void tx_text(void)
{
	static const char *const WHAT[] = { "CARRIER", "1KHZ TONE", "MORSE ID" };
	char *p = s_f.diag[0];
	p = APPS_PutInt((char *)copy_to(p, "ON AIR  PWR "), s_tx_pwr);
	*p = 0;
	copy(s_f.diag[1], WHAT[s_tx_what], sizeof s_f.diag[1]);
	p = (char *)copy_to(s_f.diag[2], "RATE ");
	p = APPS_PutInt(p, (int)FMTX_RateHz());
	p = (char *)copy_to(p, "  T ");
	p = APPS_PutInt(p, s_tx_s);
	*p = 0;
	copy(s_f.bottom, UI_AppText("0 RX = SOUND * # PWR"), sizeof s_f.bottom);
	s_f.bottom_warn = true;
	s_f.ps[0] = s_f.rt[0] = 0;
}

static void tx_on(bool on)
{
	if (on) {
		if (s_khz < FMTX_MIN_KHZ || s_khz > FMTX_MAX_KHZ) {
			say("TX 87.5-108 MHZ ONLY", true);
			return;
		}
		FMRX_Close();
		s_ok = false;
		s_seek = false;
		s_rds_view = false;
		s_tx_s = s_tx_ms = 0;
		s_mo_ch = s_mo_el = 0;
		s_mo_ms = 0;
		s_mo_on = false;
		FMTX_SetAudio(s_tx_what, 1000);
		if (!FMTX_Open(s_khz, s_tx_pwr)) {
			say("FM TX DID NOT START", true);
			start(FMRX_DAC | FMRX_RX | FMRX_FAST);
			return;
		}
		s_tx = true;
		tx_text();
		draw(true);
	} else {
		FMTX_Close();
		s_tx = false;
		for (int i = 0; i < 3; i++)
			s_f.diag[i][0] = 0;
		start(FMRX_DAC | FMRX_RX | FMRX_FAST);
		draw(true);
	}
}
#endif

static void level(void)
{
	int r = FMRX_Rssi();
	s_f.level = (uint8_t)(r <= 0 ? 0 : r >= 60 ? 100 : r * 100 / 60);
	s_f.stereo = FMRX_Stereo();
}

static void enter(void)
{
	if (!s_resume) {
		if (APP_FmKhz() >= FMRX_MIN_KHZ && APP_FmKhz() <= FMRX_MAX_KHZ)
			s_khz = APP_FmKhz();
		if (APP_FmVolume() <= 15u)
			s_vol = APP_FmVolume();
		s_seek = 0;
		s_menu = s_rds_view = false;
	}
	s_resume = false;
	s_typed = 0;
	s_ms = 0;
	s_msg_ms = 0;
	s_f = (UiFm_t){ 0 };
	s_f.vol = s_vol;
	s_ok = s_started = false;
	s_rds_new = false;
	s_rt_len = s_rt_off = 0;
	freq_text();
	last_try();
	copy(s_f.bottom, UI_AppText("STARTING..."), sizeof s_f.bottom);
	s_f.bottom_warn = true;
	draw(true);
	RADIO_ProbeBegin();                  /* the BK4819 quiet: no squelch, no audio */
}

static void leave(void)
{
	APP_SetFm(s_seek ? s_seek_from : s_khz, s_vol);
	gSystemIdle = 0;
	SYSTEM_SetTicksPerSec(0);
#if APP_FMTX_ENABLE
	if (s_tx) {
		FMTX_Close();
		s_tx = false;
	}
#endif
	FMRX_Close();
	FMRX_BeepPrepare();                  /* the DAC back to the key beeps */
	RADIO_ProbeEnd();
}

static AppsResult_t key(KEY_Code_t k)
{
	int d = KEY_Digit(k);

	if (k == KEY_FM_RESUME) {
		s_resume = true;
		return APPS_STAY;
	}
	if (!s_started) {                    /* the start screen */
		if (k == KEY_ACT_EXIT)
			return APPS_EXIT;
		if (k == KEY_ACT_MENU)
			start(FMRX_DAC | FMRX_RX | FMRX_FAST);   /* the receiver needs 96 MHz (fmrx.h) */
		else if (k == KEY_1)
			start(FMRX_RX | FMRX_FAST);
		else if (k == KEY_2)
			start(FMRX_DAC);
		return APPS_STAY;
	}
#if APP_FMTX_ENABLE
	if (k == KEY_0 && !s_typed) {        /* transmit / listen */
		tx_on(!s_tx);
		return APPS_STAY;
	}
	if (s_tx) {
		if (d >= 0 || (s_typed && (k == KEY_ACT_MENU || k == KEY_ACT_EXIT)) || k == KEY_ACT_UP || k == KEY_ACT_DOWN)
			;                            /* tuning, below */
		else if (k == KEY_ACT_EXIT)
			return APPS_EXIT;
		else {
			if (k == KEY_EQUALS) {
				s_tx_what = (uint8_t)((s_tx_what + 1u) % 3u);
				FMTX_SetAudio(s_tx_what, 0);
				FMTX_Key(false);
			} else if (k == KEY_STAR && s_tx_pwr > 0)
				s_tx_pwr--;
			else if (k == KEY_HASH && s_tx_pwr < FMTX_POWER_MAX)
				s_tx_pwr++;
			FMTX_SetPower(s_tx_pwr);
			tx_text();
			draw(false);
			return APPS_STAY;
		}
	}
#endif
	if (!s_ok && k == KEY_ACT_MENU) {
		FMRX_Close();
		start(FMRX_DAC | FMRX_RX | FMRX_FAST);
		return APPS_STAY;
	}
	if (s_menu) {
		if (k == KEY_ACT_UP || k == KEY_ACT_DOWN)
			s_menu_row = (uint8_t)((s_menu_row + (k == KEY_ACT_UP ? 3u : 1u)) % 4u);
		else if (k == KEY_ACT_EXIT)
			s_menu = false;
		else if (k == KEY_ACT_MENU) {
			if (s_menu_row == 2u)
				s_step_tune = !s_step_tune;
			else {
				s_menu = false;
				if (s_menu_row == 3u)
					s_rds_view = true;
				else
					seek_start(s_menu_row == 0u ? 1 : -1);
			}
		}
		draw(true);
		return APPS_STAY;
	}
	if ((k == KEY_ACT_AB || k == KEY_ACT_VM) && s_ok && (s_mode & FMRX_RX)) {
		seek_stop(false);
		s_rds_view = !s_rds_view;
		draw(true);
		return APPS_STAY;
	}
	if (k == KEY_ACT_EXIT && s_rds_view) {   /* from the RDS page back to the FM screen */
		s_rds_view = false;
		draw(true);
		return APPS_STAY;
	}
	if (!(s_mode & FMRX_RX) && d >= 0 && !APP_FMTX_ON())
		d = -1;                          /* tone test: no tuning */
	if (d >= 0) {
		seek_stop(false);
		s_typed_v = s_typed ? s_typed_v * 10u + (uint32_t)d : (uint32_t)d;
		s_typed++;
		/* 4 digits from 100 MHz up ("1015"), 3 below ("885") */
		if (s_typed >= 4u || (s_typed == 3u && s_typed_v / 100u != 1u))
			typed_tune();
		else
			typed_text();
	} else if (s_typed && k == KEY_ACT_MENU)
		typed_tune();
	else if (s_typed && k == KEY_ACT_EXIT) {
		s_typed = 0;
		hint();
	} else if (k == KEY_ACT_EXIT && s_seek)
		seek_stop(false);
	else if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	else if (k == KEY_ACT_MENU && (s_mode & FMRX_RX)) {
		seek_stop(false);
		s_rds_view = false;
		s_menu = true;
		s_menu_row = 0;
		draw(true);
		return APPS_STAY;
	} else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		s_typed = 0;
		if (!APP_FMTX_ON() && !s_step_tune && s_ok && (s_mode & FMRX_RX)) {
			bool full = s_rds_view;
			seek_start(k == KEY_ACT_UP ? 1 : -1);
			draw(full);
			return APPS_STAY;
		}
		seek_stop(false);
		tune(k == KEY_ACT_UP ? s_khz + FM_SEEK_STEP : s_khz - FM_SEEK_STEP);
		if (s_mode & FMRX_RX)
			hint();
	} else if (k == KEY_EQUALS && s_ok && (s_mode & FMRX_RX)) {
		bool full = s_rds_view;
		if (s_seek)
			seek_stop(false);
		else
			seek_start(1);
		draw(full);
		return APPS_STAY;
	} else if (k == KEY_STAR || k == KEY_HASH) {
		if (k == KEY_STAR && s_vol > 0)
			s_vol--;
		else if (k == KEY_HASH && s_vol < 15)
			s_vol++;
		s_f.vol = s_vol;
		FMRX_SetVolume(s_seek ? 0 : s_vol);
	}
	draw(false);
	return APPS_STAY;
}

/* RDS between ticks: the main loop's wait calls this over and over (driver/system.h gSystemIdle). Decoding more
 * often than every 10 ms decoded far more groups (Sean, 2026-11-27, when the ticks ran 9x fast by mistake). */
static void idle_rds(void)
{
	if (s_ok && !s_seek && (s_mode & FMRX_RX) && RDS_Poll())
		s_rds_new = true;
}

static AppsResult_t tick(bool full)
{
	if (!s_started) {                    /* the receiver starts by itself on the first tick, after the screen is up
	                                      * (Sean, 2026-11-26: no key press to start it) */
		start(FMRX_DAC | FMRX_RX | FMRX_FAST);
		return APPS_STAY;
	}
#if APP_FMTX_ENABLE
	if (s_tx) {
		if (s_tx_what == FMTX_MORSE)
			morse_tick();
		if ((s_tx_ms = (uint16_t)(s_tx_ms + APP_TICK_MS)) >= 1000u) {
			s_tx_ms = 0;
			FMTX_Second();
			if (++s_tx_s >= TX_LIMIT_S) {
				tx_on(false);
				say("TX TIME LIMIT", true);
				return APPS_STAY;
			}
			tx_text();
			draw(false);
		}
		if (s_msg_ms && (s_msg_ms = s_msg_ms > APP_TICK_MS ? (uint16_t)(s_msg_ms - APP_TICK_MS) : 0) == 0)
			tx_text();
		if (full)
			draw(true);
		return APPS_STAY;
	}
#endif
	if (s_ok && !(s_mode & FMRX_RX))
		FMRX_ToneFill();
	if (s_seek && (s_seek_ms += APP_TICK_MS) >= FM_SEEK_DWELL_MS) {
		s_seek_ms = 0;
		bool found = tune(s_seek > 0 ? s_khz + FM_SEEK_STEP : s_khz - FM_SEEK_STEP);
		if (found || --s_seek_left == 0u) {
			seek_stop(found);
			level();
			draw(false);
		} else if (s_seek_display >= FM_SEEK_DISPLAY_MS) {
			s_seek_display = 0;
			draw(false);
		}
	}
	if (s_seek)
		s_seek_display += APP_TICK_MS;
	if (s_msg_ms && (s_msg_ms = s_msg_ms > APP_TICK_MS ? (uint16_t)(s_msg_ms - APP_TICK_MS) : 0) == 0) {
		if (s_ok)
			hint();
		else
			copy(s_f.bottom, UI_AppText("MENU: RETRY FM"), sizeof s_f.bottom);
		draw(false);
	}
	if (s_ok && !s_seek)
		APP_SetFm(s_khz, s_vol);         /* saved once it stays put (app.c) */
	if (s_ok && (s_mode & FMRX_RX)) {    /* RDS: decode what the FM interrupt gathered; the text scrolls */
		BCAST_ClockCheck();             /* the timer's real rate (app/bcast.c) */
		gSystemIdle = idle_rds;
		bool redraw = false;
		if (!s_seek && (RDS_Poll() || s_rds_new)) {
			s_rds_new = false;
			rds_text();
			redraw = true;
		}
		if (s_rt_len > 21u && (s_rt_ms = (uint16_t)(s_rt_ms + APP_TICK_MS)) >= 400u) {
			s_rt_ms = 0;
			s_rt_off = (uint8_t)((s_rt_off + 1u) % (s_rt_len + 3u));
			rt_window();
			redraw = true;
		}
		if (redraw)
			draw(false);
	}
	if ((s_ms = (uint16_t)(s_ms + APP_TICK_MS)) >= 1000u) {
		s_ms = 0;
		diag();
		if (s_ok && !s_seek)
			level();
		draw(false);
	}
	if (full)
		draw(true);
	return APPS_STAY;
}

const AppDef_t APP_FM = { "FM RADIO", enter, key, tick, leave, false, false, "UP/DN   SEEK / TUNE\n0-9     FREQUENCY\nMENU    FM OPTIONS\n=       SEEK / STOP\n" APP_FMTX_HELP "* F+DN  VOLUME -\nF+UP    VOLUME +\nA/B / V/M  RDS\nEXIT    BACK / LEAVE", 0 };
#endif
