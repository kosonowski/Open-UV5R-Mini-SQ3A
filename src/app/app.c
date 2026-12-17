/* Open-UV5R-Mini: the radio application: main screen, frequency entry, menu, PTT.
 *
 * Laid out the way the UV-K5 open firmware splits a radio (a radio core in radio/radio.c, screens drawn from state,
 * keys turned into actions), written fresh for this radio. Not tried on a radio yet. The cable update mode is kept:
 * PTT-A + '=' at power-on, as stock (update/update_radio.c).
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void *memset(void *dst, int value, size_t size);
void *memcpy(void *dst, const void *src, size_t size);
#include "app/app.h"
#include "app/bcast.h"
#include "driver/crash.h"
#include "app/battery.h"
#include "app/battery_stats.h"
#include "app/flat.h"
#include "app/apps.h"
#include "app/appdata.h"
#include "app/input.h"
#include "app/io.h"
#include "app/light.h"
#include "app/rf.h"
#include "app/serial.h"
#include "app/serialguard.h"
#include "app/apptx.h"
#include "app/scratch.h"
#include "app/tot.h"
#include "store/calib.h"
#include "store/channels.h"
#include "store/zones.h"
#include "app/keys.h"
#include "app/launch.h"
#include "app/memory.h"
#include "app/repeater.h"
#include "app/zone.h"
#if KEYTEST_ENABLE
#include "app/keytest.h"
#endif
#include "app/monitor.h"
#include "app/audiolink.h"
#include "app/remset.h"
#include "radio/aprsfreq.h"
/* The APRS app's settings on the Remote page: in the system, shown when the app is installed (it is in the apps repo since
 * 1.0.18; Sean, 2026-12-03: "we absolutely need app settings in the remote") */
#define APRS_SETTINGS 1
#if MON_ENABLE && APRS_SETTINGS
#include "radio/aprsconf.h"
#endif
#include "driver/uart.h"
#include "app/program.h"
#include "app/version.h"
#include "radio/radio.h"
#include "radio/dualwatch.h"
#include "radio/dtmfseq.h"
#include "radio/morse.h"
#include "radio/scan.h"
#include "radio/vox.h"
#include "store/settings.h"
#include "store/sq3a.h"
#include "radio/tones.h"
#include "radio/txlock.h"
#include "update/update.h"
#include "app/updater.h"
#include "app/taskman.h"
#include "module/feature.h"
#include "module/loader.h"
#include "module/shelf.h"
#include "board.h"
#include "bt/bt.h"
#if BT_LE_ENABLE
#include "platform/jl_sdk/bt_le.h"
#endif
#include "driver/adc.h"
#include "driver/bk4819.h"
#include "driver/extflash.h"
#include "store/name.h"
#include "ui/userfont.h"
#include "driver/gpio.h"
#include "driver/io.h"
#include "driver/irq.h"
#include "driver/keyboard.h"
#include "driver/st7735s.h"
#include "driver/system.h"
#include "driver/wire.h"
#include "driver/uart.h"
#include "ui/helper.h"
#include "ui/about_qr.inc"
#include "ui/lang.h"
#include "ui/textentry.h"
#include "ui/screen_main.h"
#include "ui/signal_level.h"
#include "ui/screen_help.h"
#include "ui/screen_menu.h"
#include "ui/theme.h"
#include "ui/status.h"
#if APP_FM_ENABLE
#include "platform/jl_sdk/fmrx.h"
#endif
#if APP_FMTX_ENABLE
#include "platform/jl_sdk/fmtx.h"
#define POWER_SWITCH_OFF() (FMTX_IsOpen() ? FMTX_PowerSense() : GPIO_CheckBit(PIN_POWER_SENSE))
#else
#define POWER_SWITCH_OFF() GPIO_CheckBit(PIN_POWER_SENSE)
#endif
#if APP_FM_ENABLE
#endif


typedef enum { SCREEN_MAIN, SCREEN_MENU, SCREEN_ABOUT, SCREEN_APP, SCREEN_HELP, SCREEN_SCAN_LIST, SCREEN_BT_PAIR,
               SCREEN_QUICK, SCREEN_WATCH } Screen_t;
static const AppDef_t *s_app;            /* the app open (SCREEN_APP) */

static Screen_t s_screen;
enum { ABOUT_RADIO, ABOUT_SOFTWARE, ABOUT_COFFEE, ABOUT_WEBSITE };
static uint8_t  s_about_page;
static bool     s_redraw = true;         /* whole screen */

/* Something shown changed. The main screen draws only what differs from what it shows (UI_MainDraw), so it needs no
 * full redraw, which used to wipe the whole screen for a lamp icon or for each dual-watch hop (Sean, 2026-11-27). The
 * menu compares too, but over fewer things (UI_MenuDraw), so it is asked here to draw the whole screen. */
static void changed(void)
{
	if (s_screen != SCREEN_MAIN)
		s_redraw = true;
}
#define LAMP_PULSE_MS 200u
enum { LAMP_OFF, LAMP_ON };
static const struct { uint16_t period; const char *label; } LAMP_MODES[] = {
	[LAMP_OFF] = { 0, "FLASHLIGHT OFF" }, [LAMP_ON] = { 0, "FLASHLIGHT ON" },
	{ 5000, "FLASHLIGHT: 5S" }, { 3000, "FLASHLIGHT: 3S" }, { 1000, "FLASHLIGHT: 1S" },
};
static uint8_t  s_lamp_mode;
static uint16_t s_lamp_ms;
/* The function key (#, as the UV-K5's F; Sean, 2026-11-27): a tap switches F on and off, shown at the left of every
 * top bar. On the main screen F then a key does what holding that key does, and F goes off; in an app F then UP / DOWN
 * stand for # and * (the apps' second pair). F is for one key, then off, on every screen (Sean, 2026-11-27). */
static bool     s_fkey;
static char     s_entry[8];              /* digits typed, MHz then the decimals (up to 5: 10 Hz, "462.5625") */
static uint32_t s_entry_t;               /* gAppsUptimeMs of the last digit: 3 decimals or more finish after a pause */
static uint8_t  s_entry_len;
static uint8_t  s_entry_dot;             /* * typed: how many of them are the MHz; 0: three */
static uint8_t  s_menu_sel, s_menu_edit;
uint16_t gAppTickMs MODULE_VAR(gAppTickMs) = 10;               /* app/app.h APP_TICK_MS */
static uint16_t s_off_ticks, s_batt_ticks;   /* in ms */
static uint32_t s_light_at, s_tx_ms;     /* last backlight activity, time spent transmitting */
static uint32_t s_idle_ms;                /* main screen with no key, for auto lock */
static uint32_t s_menu_ms;                /* menu with no key, for the menu time-out */
static bool     s_light_on = true;
static bool     s_mr;                    /* channel mode */
static int      s_ch = -1;               /* channel slot shown, 0-based */
static char     s_ch_name[13];
static bool     s_xf_ok;                 /* external flash answered */
static bool     s_ptt_down;
static bool     s_ptt_owner_b, s_ptt_interlock;
static bool     s_ptt_armed;             /* both PTTs released since power-on before either works */
#if INPUT_ENABLE
static uint32_t s_ptt_filtered;         /* voice debounce state, also used to keep handoffs muted during CW waits */
#endif
static KEY_Code_t s_key_held;           /* the key down now (key_event; defined there) */
enum { PULSE_GREEN = 1, PULSE_RED = 2, PULSE_LIGHT = 4, PULSE_STARTED = 8, PULSE_SLEEP_WARN = 32 };
static uint8_t  s_awake_outputs;
static uint8_t  s_mic_on = 1;            /* MIC METER: 1 shows the bar and reads the chip for it, 0 neither; saved in bit 7 of EXT_SLEEP (inverted) */
static uint8_t  s_mic;                   /* the microphone level while transmitting after the gain, in quarter segments (0..48), falling slowly */
static uint32_t s_trx_ms;                /* how long the radio has been transmitting, or receiving with squelch open */
static uint8_t  s_tot_left_s;            /* seconds until the TX time-out, zero when inactive */
static uint8_t  s_am_fix = 1;            /* MENU -> AM FIX (radio.c) */
static uint8_t  s_lock_ptt;              /* the key lock also locks PTT (MENU -> LOCK PTT) */
#define PTT_LOCKED (s_lock_ptt && gStock.raw[SET_KEY_LOCK] && !s_ptt_down)
static bool     s_boot_eq;               /* switched on with = held */
static bool     s_duty_on;               /* the receiver's duty cycle is running (battery save or sleep) */
static uint8_t  s_batt_show;             /* 0 icon, 1 percent, 2 volts; saved in gStock.ext[EXT_BATT] */
static const char *s_note;              /* a message on the bottom line for a few seconds (saving, loading) */
static uint16_t s_note_color;
static uint32_t s_note_ms;
static uint16_t s_saved_ms;

static __attribute__((noinline)) void note(const char *text, uint16_t color)
{
	s_note = text;
	s_note_color = color;
	s_note_ms = 4000u;
}

/* apps.h: what a mode heard, on the main screen's bottom line for 8 s (as other radios show an APRS station or a talkgroup) */
void APP_ModeSay(const char *text, uint16_t color)
{
	static char t[22];
	unsigned i = 0;

	while (text && text[i] && i < sizeof t - 1u) {
		t[i] = text[i] >= 'a' && text[i] <= 'z' ? (char)(text[i] - 32) : text[i];
		i++;
	}
	t[i] = 0;
	note(t, color);
	s_note_ms = 8000u;
}
static uint16_t s_tail_ms;     /* transmit still on after PTT was let go */
static bool     s_eot;         /* the down code is being sent after PTT was let go */

/* PTT-ID: the up (bit 0) or down (bit 1) code if the channel (in VFO mode setting 0x0B) and the ANI block both ask
 * for it (stock 0x01E507B0 / 0x01E508C2: channel byte 13 bit, then the ANI byte 6 bit). Stock does something else when the channel asks and
 * the ANI byte doesn't (a group call path, not followed here). */
static bool ptt_id_start(uint8_t bit)
{
	const uint8_t *codes = bit == 1 ? gStock.up_code : gStock.down_code;

	uint8_t mode = s_mr ? gVfo.ptt_id : gStock.raw[SET_PTT_ID];   /* stock sub_01E3F9D0 */

	if (!(mode & bit) || !(gStock.ani[6] & bit))
		return false;
	return DTMFSEQ_Start(codes, bit == 1 ? DTMFSEQ_WaitMs(gStock.raw[0x0C]) : 0, DTMFSEQ_TimeMs(gStock.ani[7]),
	                     DTMFSEQ_TimeMs(gStock.ani[8]));
}

/* transmit end, the stock order: roger, tail tone, then 400 ms more (sub_01E4DCC2) */
static void tx_release(void)
{
	if (gStock.raw[SET_ROGER])
		RADIO_Roger();
	if (gStock.raw[SET_STE])
		RADIO_TxTail();
	s_tail_ms = RADIO_TX_TAIL_MS;
}

static void ptt_id_tick(void)
{
	int c = DTMFSEQ_Tick(APP_TICK_MS);

	if (c >= 0)
		RADIO_TxTone((uint8_t)c, (gStock.raw[SET_DTMF_MON] & 2u) != 0);
	else if (c == DTMFSEQ_GAP)
		RADIO_TxToneSilence();
	else if (c == DTMFSEQ_DONE) {
		RADIO_TxToneOff();
		if (s_eot) {
			s_eot = false;
			tx_release();
		}
	}
}

/* The two sides, A and B, as stock has them. gVfo, s_mr, s_ch and s_ch_name are the active side's working copy;
 * s_side[] holds both and is brought up to date before the other side is tuned. */
typedef struct {
	Vfo_t vfo;
	bool  mr;
	int   ch;
	char  name[13];
} Side_t;
static Side_t   s_side[2];
static uint8_t  s_active;                /* 0 = A, 1 = B */

/* Zones (store/zones.h): how many the table has, and each side's, 0 = all channels. UP, DOWN and the channel scan stay
 * in the side's zone; a channel entered by number need not be in it. Kept in bytes 14-16 of MODE_REC. */
static uint8_t  s_zones, s_zone[2];

static unsigned zone_of(unsigned side) { return s_zone[side] <= s_zones ? s_zone[side] : 0u; }

/* Keep zone names out of the flash bus while drawing the main screen. */
static char s_zone_name[ZONES_MAX][ZONES_NAME_LEN + 1u] __attribute__((section(".ui_bss.main")));

static int ch_next(int n, int dir)       /* CHANNEL_Next, within the active side's zone */
{
	unsigned z = zone_of(s_active);
	int m = z ? ZONES_Next(z - 1u, n, dir) : -1;

	return m >= 0 ? m : CHANNEL_Next(n, dir);   /* a zone with no channel left: all of them */
}

/* Modes of apps (MOD_F_MODE, apps.h gAppMode): each side's, by the app's id and which of its modes (an app may offer up
 * to four, map.h ModHead_t modes): id | index << 8, 0: the chip's own, gVfo.mod. Kept in a record of the external flash
 * (channels.h STORE_LO + 8 * 32: 'M', A's id, B's id, the sum, A's index, B's index). The side's VFO is FM meanwhile.
 * Bytes 6-12 of it: BUTTON MAP's seven keys as a whole byte each (the action + 1, 0 = the default), and 'K' at 13 once they
 * are there (1.0.18): the settings' own bytes have 6 bits for each, which ended app ids at 39. */
#define MODE_REC (STORE_LO + 8u * 32u)
static uint32_t s_aprs_freq;             /* SQ3A preset or 10 Hz units (MODE_REC 27–31) */
static bool     s_one;                   /* WATCH MODE SINGLE VFO: the main screen shows the active side only (MODE_REC 25) */
static bool     s_vfo_focus;             /* presentation only; never retunes the receiver */
static bool     s_active_scan;           /* WATCH MODE MULTIWATCH VFO-B (MODE_REC 25 has value 2) */
static bool     s_scan_paused;           /* the current session's Multiwatch switch */
static bool     s_tx_swapped;            /* temporary PTT swap, separate from the operator's A/B selection */

static bool mw_on_a(void)
{
	return s_active_scan && (s_active ^ s_tx_swapped) == 0;
}

static bool dual_watch(void)
{
	return s_active_scan ? !mw_on_a() : gStock.raw[SET_DUAL_WATCH] != 0;
}
static struct {
	ActiveScanClock_t clock;
	Side_t candidate;                /* transient B; never copied to either saved side */
	Channel_t source, heard;          /* the current probe and the last qualified B reception */
	uint16_t heard_number;            /* 1..999, 0 if no eligible reception */
	uint16_t resume_ms;               /* time before hopping again after PTT, on the transmitting side */
	uint16_t next_regular;
	uint32_t map_a_freq;              /* A's receive frequency when the B scan map was built */
	uint8_t hot_cursor;
	bool running, map_ready, empty, ptt_b_blocked;
	bool replying, reply_listen;
	bool return_first;                /* try the selected return target before scanning the list */
	bool use_heard;                   /* the B panel and PTT-B use the same target */
	bool carrier_b, hot_turn;
} s_asc;
static uint16_t s_mode[2];               /* each side's mode now: the VFO's, or its channel's */
static uint16_t s_vfo_mode[2];           /* each side's VFO mode, kept in MODE_REC */
static uint16_t s_dw_said;               /* the mode "DW PAUSED" was said for */
static uint16_t s_mode_run;              /* the mode running now (0: none) */
static uint32_t s_mode_freq, s_mode_try; /* the frequency it runs on; when the last start was tried */
static bool     s_bg_mode;               /* the background app is a mode: its RAM stays in place (no bg_swap) */
static const char *s_mode_why;           /* why the side's mode doesn't run, said last on the main screen (0: it runs) */

/* a mode app's modes: how many (1 to 4), each name copied to names[i] (13 bytes each) if names */
static int mode_names(const ModRow_t *r, char (*names)[13])
{
	char b[20];
	int n = 0;

	MODULES_ModeNames(r->id, b);
	for (const char *q = b; *q && n < 4; n++) {
		int i = 0;
		for (; *q; q++)
			if (names && i < 12)
				names[n][i++] = *q;
		if (names)
			names[n][i] = 0;
		q++;
	}
	if (!n && names) {                   /* none given: one, by the app's name */
		int i = 0;
		for (; r->name[i] && i < 12; i++)
			names[0][i] = r->name[i];
		names[0][i] = 0;
	}
	return n ? n : 1;
}

/* the k-th mode of all (id | index << 8), its name in name if name; 0 after the last */
static uint16_t mode_at(int k, char name[13])
{
	ModRow_t r;
	char nm[4][13];

	for (int i = 0; MODULES_Row(i, &r); i++)
		if (r.flags & MOD_F_MODE) {
			int n = mode_names(&r, nm);
			if (k < n) {
				if (name)
					for (int j = 0; j < 13; j++)
						name[j] = nm[k][j];
				return (uint16_t)(r.id | k << 8);
			}
			k -= n;
		}
	return 0;
}

static int mode_count(void)
{
	int n = 0;

	while (mode_at(n, 0))
		n++;
	return n;
}

static int mode_index(uint16_t m)        /* its place in the list; -1: not in this radio (now) */
{
	uint16_t x;

	for (int k = 0; m && (x = mode_at(k, 0)) != 0; k++)
		if (x == m)
			return k;
	return -1;
}

static const char *mode_name(uint16_t m) /* 0: none; the name stays until the next call */
{
	static char name[13];
	int k = mode_index(m);

	return k >= 0 && mode_at(k, name) ? name : 0;
}

static bool mode_load(void)
{
	uint8_t r[4];
	bool watch_saved;

	EXTFLASH_Read(MODE_REC, r, sizeof r);
	uint8_t x[2];

	EXTFLASH_Read(MODE_REC + 4u, x, sizeof x);                      /* which of the app's modes; 0 before 1.0.16 */
	if (r[0] == 'M' && (uint8_t)(r[0] + r[1] + r[2]) == r[3]) {
		s_mode[0] = s_vfo_mode[0] = (uint16_t)(r[1] | (r[1] && x[0] < 4u ? x[0] : 0u) << 8);
		s_mode[1] = s_vfo_mode[1] = (uint16_t)(r[2] | (r[2] && x[1] < 4u ? x[1] : 0u) << 8);
	}
	{
		uint8_t v[2];
		EXTFLASH_Read(MODE_REC + 25u, v, sizeof v);
		watch_saved = v[1] == 'V' && v[0] <= 2u;
		s_one = watch_saved && v[0] == 1u;
		s_active_scan = watch_saved && v[0] == 2u;
	}
	{
		uint8_t z[3];
		EXTFLASH_Read(MODE_REC + 14u, z, sizeof z);
		if (z[2] == 'Z') {
			s_zone[0] = z[0];
			s_zone[1] = z[1];
		}
	}
	{
		uint8_t f[5];
		EXTFLASH_Read(MODE_REC + 27u, f, sizeof f);
		uint32_t n = (uint32_t)f[1] | (uint32_t)f[2] << 8 | (uint32_t)f[3] << 16 | (uint32_t)f[4] << 24;
		if (f[0] == 'F' && (n == APRS_FREQ_PL_EU || n == APRS_FREQ_AUTO || APRS_FreqManual(n)))
			s_aprs_freq = n;
	}
	return watch_saved;
}

static bool     s_peek;                  /* dual watch: tuned to the other side for a moment */
static bool     s_peek_held;             /* ... and it opened */
static bool     s_dw_runs;               /* dual watch is on and really watching both sides now */
static Vfo_t    s_vfo_keep[2];           /* each side's VFO while it shows channels: VFO/MR back puts it back (Sean) */
static bool     s_vfo_kept[2];
static void side_save(void);
static void side_load(uint8_t side);

static char *put_num(char *p, unsigned n)          /* decimal, no padding; returns the end */
{
	char t[6];
	int i = 0;

	do
		t[i++] = (char)('0' + n % 10u);
	while ((n /= 10u) && i < 6);
	while (i)
		*p++ = t[--i];
	return p;
}

static char *put_minutes_seconds(char *p, unsigned seconds)
{
	p = put_num(p, seconds / 60u);
	*p++ = ':';
	UI_FormatDec(p, seconds % 60u, 2);
	return p + 2;
}

static bool     s_tscan;                 /* tone scan running */
static uint16_t s_tscan_last, s_tscan_ms;
static uint8_t  s_tscan_same;
static char     s_dtmf[17];              /* DTMF heard on receive */
static uint8_t  s_dtmf_len;
static uint32_t s_dtmf_ms;
static uint16_t s_call_app;              /* ms left of an app a DTMF code opened, until a key or a message */
static void     call_app(const char *d);
static void     sleep_wake(void);
static void     light_wake(void);
static void     standby_lights(bool idle);
static void     app_close(AppsResult_t r);
static const AppDef_t *s_news;           /* who has a message not seen yet: the top bar's envelope */
static void     tscan_start(void);
static void side_switch(void);
static void dw_end(void);
static void mw_return_target(bool first);

static bool signal_meter_id(uint8_t id)
{
	return id == MOD_METER || id == MOD_STD_SIGNAL;
}

static bool signal_meter(const AppDef_t *app)
{
	return app && (app == &APP_SIGNAL_VIEW || signal_meter_id(MODULES_Id(app)));
}

/* Keep the receiver on the call the user was hearing without changing the selected VFO. */
static bool signal_holds_other(void)
{
	return s_peek && signal_meter(s_app);
}

static char *fmt_step(char *b, uint16_t s)        /* 10 Hz units -> "12.5K", "6.25K", "100K" */
{
	char *p = b, t[6];
	uint32_t whole = s / 100u, frac = s % 100u;
	int n = 0;

	do
		t[n++] = (char)('0' + whole % 10);
	while ((whole /= 10) && n < 5);
	while (n)
		*p++ = t[--n];
	if (frac) {
		*p++ = '.';
		*p++ = (char)('0' + frac / 10);
		if (frac % 10)
			*p++ = (char)('0' + frac % 10);
	}
	*p++ = 'K';
	*p = 0;
	return b;
}

/* DTMF heard: shown above the key help for the stock hang time (setting 0x39: min(n, 7) + 3 s), up to 16 characters
 * as the stock buffer. */
static void dtmf_tick(void)
{
	char c = RADIO_DtmfPoll();
	uint8_t hang = gStock.raw[0x39] > 7 ? 7 : gStock.raw[0x39];

	if (c) {
		if (s_dtmf_len >= 16)
			s_dtmf_len = 0;
		s_dtmf[s_dtmf_len++] = c;
		s_dtmf[s_dtmf_len] = 0;
		s_dtmf_ms = 0;
		if (s_dtmf_len >= 5)
			call_app(s_dtmf + s_dtmf_len - 5);
	} else if (s_dtmf_len && (s_dtmf_ms += APP_TICK_MS) >= (hang + 3u) * 1000u) {
		s_dtmf_len = 0;
		s_dtmf[0] = 0;
	}
}

/* Morse heard on receive (ENABLE_CW_DECODE): read live on the main screen and shown on the bottom line as DTMF is,
 * "CW " and the last 16 characters, for the same hang time. The key is the carrier, or the audio level when the
 * MORSE app is set to TONE (radio/morse.h). A run shows from its third character, so a kerchunk ("E", "T") or
 * noise doesn't; a voice call's carrier is held too long to be Morse. Its state is in .ram2 (.bss is full). */
#ifndef CW_DECODE
#define CW_DECODE 1
#endif
#if CW_DECODE
static struct {
	MorseDec_t d;
	char       text[17];                 /* shown */
	char       pend[8];                  /* a new run, until it has 3 characters */
	uint8_t    len, np, nletters, shorts;
	bool       real;                     /* a letter of three or more elements was in it */
	uint32_t   ms;                       /* since the last character */
	uint16_t   magic;                    /* .ram2 is not cleared at start-up */
} s_cw __attribute__((section(".ram2.cwdec")));

static void cw_put(char c)
{
	if (s_cw.len >= 16u) {               /* full: the line moves left */
		for (uint8_t i = 0; i < 15u; i++)
			s_cw.text[i] = s_cw.text[i + 1];
		s_cw.len = 15;
	}
	s_cw.text[s_cw.len++] = c;
	s_cw.text[s_cw.len] = 0;
}

static void cw_tick(void)
{
	uint8_t hang = gStock.raw[0x39] > 7 ? 7 : gStock.raw[0x39];
	char c = 0;

	if (s_cw.magic != 0x4357u) {
		MORSE_DecReset(&s_cw.d);
		s_cw.shorts = 0;
		s_cw.real = false;
		s_cw.len = s_cw.np = s_cw.nletters = 0;
		s_cw.text[0] = 0;
		s_cw.ms = 0;
		s_cw.magic = 0x4357u;
	}
	if (s_screen == SCREEN_MAIN && RADIO_State() != RADIO_TX)
		/* not what dual watch hears on the other side */
		c = MORSE_DecTick(&s_cw.d, !s_peek && RADIO_CwKey(gMorseSource == MORSE_SRC_TONE, gMorseToneLevel, 0),
		                  APP_TICK_MS);
	else
		MORSE_DecReset(&s_cw.d);
	if (c) {
		/* Noise and fading come out as E, T and I (one or two elements; Sean, 2026-11-28: "cw keeps saying
		 * eeeeee"): a run shows once it has a longer letter, and ends after six short ones in a row. */
		bool real = c != ' ' && c != '*' && MORSE_Len(MORSE_Code(c)) >= 3u;

		s_cw.ms = 0;
		if (real)
			s_cw.shorts = 0;
		else if (c != ' ' && ++s_cw.shorts >= 6u) {
			s_cw.len = s_cw.np = s_cw.nletters = s_cw.shorts = 0;
			s_cw.real = false;
			s_cw.text[0] = 0;
			c = ' ';
		}
		s_cw.real = s_cw.real || real;
		if (s_cw.len)
			cw_put(c);
		else if (c != ' ' || s_cw.np) {
			if (s_cw.np >= sizeof s_cw.pend) {   /* full: the oldest goes */
				for (uint8_t i = 0; i + 1u < sizeof s_cw.pend; i++)
					s_cw.pend[i] = s_cw.pend[i + 1u];
				s_cw.np--;
			}
			s_cw.pend[s_cw.np++] = c;
			if (c != ' ' && s_cw.nletters < 3u)
				s_cw.nletters++;
			if (s_cw.nletters >= 3u && s_cw.real) {
				for (uint8_t i = 0; i < s_cw.np; i++)
					if (s_cw.pend[i] != ' ' || s_cw.len)
						cw_put(s_cw.pend[i]);
				s_cw.np = s_cw.nletters = 0;
			}
		}
	} else if ((s_cw.len || s_cw.np) && (s_cw.ms += APP_TICK_MS) >= (hang + 3u) * 1000u) {
		s_cw.len = s_cw.np = s_cw.nletters = s_cw.shorts = 0;
		s_cw.real = false;
		s_cw.text[0] = 0;
	}
}
static bool cw_shown(void) { return s_cw.len != 0; }
#else
static void cw_tick(void) {}
static bool cw_shown(void) { return false; }
#endif

/* ------------------------------------------------------------------------------------------- main screen
 * Both sides at once (src/ui/screen_main.h): this fills the screen's snapshot from the radio state, and the screen
 * draws what changed. */
static UiMain_t s_view __attribute__((section(".ui_bss.main")));
static void single_activity(UiMain_t *v, uint32_t freq, int ch);
static int tuned_memory(void);
#define SCAN_DISPLAY_MS 1000u
static Side_t   s_scan_display;         /* last displayed memory in the ordinary scan */
static uint32_t s_scan_display_at;
static uint16_t s_mw_notice_ms __attribute__((section(".ram2.mwnotice")));
static int16_t  s_mw_display_ch = -1;
static uint32_t s_mw_display_at;   /* last preview change, or start of a manual pause */

static int scan_next_memory(int after, Channel_t *ch, bool multiwatch);
static int8_t   s_meter_kept = -1;       /* the active side's meter while dual watch looks at the other side */
static int16_t  s_signal_kept = UI_SIGNAL_NONE;
static UiSignalLevel_t s_signal_level;
static uint32_t s_signal_freq;           /* 0 after carrier loss or TX */
static uint8_t s_signal_side;

static int rssi_dbm(uint16_t raw)
{
	return (int)raw / 2 - 160;
}

/* RSSI to 0..7 bars: about -125 dBm and up, 9 dB a bar. Only while there is a signal (the chip's squelch result,
 * RADIO_Carrier): on a radio (2026-11-24) the noise floor alone lit 2-3 bars, which read as a signal. */
static int8_t meter_bars(int dbm)
{
	int n = (dbm + 125) / 9;

	return (int8_t)(n < 0 ? 0 : n > UI_METER_BARS ? UI_METER_BARS : n);
}

static void copy_text(char *d, const char *s, unsigned n)
{
	unsigned i = 0;

	for (; i + 1 < n && s[i]; i++)
		d[i] = s[i];
	d[i] = 0;
}

#define KEY_NOTE_COUNT 4u
#define KEY_NOTE_MS 2200u
typedef struct {
	char text[sizeof ((UiMain_t *)0)->bottom];
	uint16_t visible_ms;
} KeyNote_t;
static struct {
	KeyNote_t items[KEY_NOTE_COUNT + 1u];
	uint8_t read_index, write_index;
} s_key_notes __attribute__((section(".ui_bss.notifications")));

#define LATEST_KEY_NOTE s_key_notes.items[KEY_NOTE_COUNT]

static void key_note_text(KeyNote_t *item, const char *text)
{
	copy_text(item->text, UI_Local(text), sizeof item->text);
}

static __attribute__((noinline)) void key_note(const char *text)
{
	/* On overflow keep the current, oldest waiting and newest results. */
	if ((uint8_t)(s_key_notes.write_index - s_key_notes.read_index) < KEY_NOTE_COUNT)
		s_key_notes.write_index++;
	unsigned slot = (s_key_notes.write_index - 1u) % KEY_NOTE_COUNT;
	KeyNote_t *item = &s_key_notes.items[slot];
	item->visible_ms = 0;
	key_note_text(item, text);
}

static void key_note_latest(const char *text)
{
	LATEST_KEY_NOTE.visible_ms = 1u;
	copy_text(LATEST_KEY_NOTE.text, text, sizeof LATEST_KEY_NOTE.text);
}

/* Broadcast FM in the VFO (release 1.0.0, ROADMAP 3.13): the WFM bandwidth on a frequency the MCU's FM receiver
 * covers (64-108 MHz) plays there through the MCU's FM receiver instead of the BK4819 (bc_tick). */
static bool bc_mode(const Vfo_t *v)
{
	return APP_FM_ENABLE && v->wfm && v->freq >= BCAST_MIN && v->freq <= BCAST_MAX;
}

static uint32_t since_heard(uint32_t freq, int ch);
static void channel_vfo(Vfo_t *v, const Channel_t *ch);

/* "42S" under a minute, then "5M", from 100 minutes "2H"; "" = not heard since power-on */
static void since_text(UiSide_t *u, uint32_t freq, int ch)
{
	uint32_t end = since_heard(freq, ch), s = (gAppsUptimeMs - end) / 1000u;
	char *p = u->since;

	u->since_new = end && s < 60u;
	if (end && s < 360000u) {
		p = put_num(p, (unsigned)(s < 60u ? s : s < 6000u ? s / 60u : s / 3600u));
		*p++ = s < 60u ? 'S' : s < 6000u ? 'M' : 'H';
	}
	*p = 0;
}

/* Reverse belongs to the shown channel and frequency pair, not to the scan tuner. */
static struct { uint32_t rx, tx; int ch; } s_reverse[2] __attribute__((section(".ui_bss.main")));

static bool reverse_active(unsigned n, const Vfo_t *v, int ch)
{
	return s_reverse[n].rx == v->freq && s_reverse[n].tx == v->tx_freq && s_reverse[n].ch == ch;
}

static __attribute__((noinline)) void side_view(UiSide_t *u, uint8_t n, const Vfo_t *vf, bool mr, int ch, const char *name)
{
	char b[12], t[8];
	ToneKind_t rk = TONE_Kind(vf->rx_tone), tk = TONE_Kind(vf->tx_tone);
	uint8_t dm = gStock.raw[n ? SET_DISP_B : SET_DISP_A];   /* stock display mode: 0 name, 1 frequency, 2 number */

	u->freq = vf->freq;
	u->channel = mr && ch >= 0 ? (uint16_t)(ch + 1) : 0;
	u->label[0] = u->big[0] = 0;
	u->zone = false;
	if (u->channel) {
		bool named = dm == 0 && name[0];
		unsigned zone = zone_of(n);
		UI_FormatDec(u->label + (named ? 0u : 3u), u->channel, 3);
		if (named) {
			UI_FormatFreq(b, vf->freq);
			for (unsigned len = 9u; len > 7u + (vf->freq >= 100000000u) && b[len - 1u] == '0'; len--)
				b[len - 1u] = 0;
			u->label[3] = ' ';
			copy_text(u->label + 4, b + (vf->freq < 10000000u) + (vf->freq < 1000000u), sizeof u->label - 4u);
			copy_text(u->big, name, sizeof u->big);
		} else {
			u->label[0] = 'C'; u->label[1] = 'H'; u->label[2] = '-';
			u->label[6] = ' ';
			copy_text(u->label + 7, name, sizeof u->label - 7u);
			if (dm == 2)
				copy_text(u->big, u->label, 7);
		}
		if (zone && (gAppsUptimeMs & 2048u) && RADIO_State() == RADIO_RX && !(n && mw_on_a())) {
			copy_text(u->label, s_zone_name[zone - 1u], sizeof u->label);
			u->zone = true;
		}
	}
	u->am = vf->mod == MOD_USB ? 2 : vf->mod == MOD_AM || (vf->mod == MOD_AUTO && vf->freq >= 10800000u && vf->freq < 13600000u);
	u->narrow = vf->narrow || u->am;
	u->wfm = bc_mode(vf);
	{
		const char *m = mode_name(s_mode[n]);
		copy_text(u->mode, m && !u->wfm ? m : "", sizeof u->mode);
		if ((uint8_t)s_mode[n] == MOD_APRS && !u->wfm && !u->zone)
			UI_FormatFreq(u->label, vf->freq);
	}
	if (u->wfm && !(mr && ch >= 0))      /* the station's RDS name, once heard, where "VFO" would be */
		copy_text(u->label, n == s_active && BCAST_Name() ? BCAST_Name() : UI_Local("BROADCAST"), sizeof u->label);
	u->high_power = vf->power == POWER_HIGH;
	u->rx_only = vf->rx_only;
	u->reverse = reverse_active(n, vf, mr ? ch : -1);
	u->squelch = vf->squelch;
	u->shift = (int8_t)(!vf->tx_freq || vf->tx_freq == vf->freq ? 0 : vf->tx_freq > vf->freq ? 1 : -1);
	u->tone_kind = UI_TONE_NONE;
	u->tone[0] = 0;
	if (rk != TONE_NONE || tk != TONE_NONE) {
		ToneKind_t k = rk != TONE_NONE ? rk : tk;
		u->tone_kind = k == TONE_CTCSS ? UI_TONE_CTCSS : UI_TONE_DCS;
		if (rk != TONE_NONE && tk != TONE_NONE && vf->rx_tone != vf->tx_tone) {
			char *p = u->tone;
			const char *q = TONE_Format(t, vf->rx_tone);
			while (*q)
				*p++ = *q++;
			*p++ = '/';
			copy_text(p, TONE_Format(t, vf->tx_tone), (unsigned)(sizeof u->tone - (unsigned)(p - u->tone)));
		} else
			copy_text(u->tone, TONE_Format(t, rk != TONE_NONE ? vf->rx_tone : vf->tx_tone), sizeof u->tone);
	}
	since_text(u, vf->freq, mr ? ch : -1);
}

/* ---- TIMER going on in the background (Sean, 2026-11-29): the app hands over every change (apps.h), and this shows the
 * time in the battery's place on every screen (3 s battery, 5 s timer), beeps at the countdown's end and starts it
 * again. Nothing while the app is not in the radio. */
#define TIMER_ENDED_MS 10000u            /* "0:00" in red this long after the end */
static AppTimer_t s_timer[2];            /* stopwatch, countdown */
static uint16_t   s_timer_end_ms, s_timer_beep_ms;
static uint8_t    s_timer_beeps;

void APP_TimerSet(uint8_t which, const AppTimer_t *v)
{
	if (which > 1u)
		return;
	s_timer[which] = *v;
	if (which)
		s_timer_end_ms = s_timer_beeps = 0;
}

/* The other way: TIMER's RAM is cleared when its app is loaded, so an app opened again takes the clocks back from here. */
bool APP_TimerGet(uint8_t which, AppTimer_t *v)
{
	if (which > 1u || !v)
		return false;
	*v = s_timer[which];
	return true;
}

static uint32_t timer_passed(const AppTimer_t *w) { return w->sum + (w->on ? gAppsUptimeMs - w->from : 0u); }

/* true: the countdown has just ended */
static bool timer_tick(void)
{
	AppTimer_t *c = &s_timer[1];
	bool ended = false;
	uint32_t p = timer_passed(c);

	if (s_timer_end_ms)
		s_timer_end_ms = s_timer_end_ms > APP_TICK_MS ? (uint16_t)(s_timer_end_ms - APP_TICK_MS) : 0;
	if (c->on && c->total && p >= c->total) {
		if (c->again) {
			c->sum = 0;
			c->from = gAppsUptimeMs - p % c->total;
		} else {
			c->sum = c->total;
			c->on = 0;
			s_timer_end_ms = TIMER_ENDED_MS;
		}
		s_timer_beeps = 4;
		s_timer_beep_ms = 0;
		ended = true;
	}
	if (s_timer_beeps && RADIO_State() != RADIO_TX) {
		if (!s_timer_beep_ms) {
			s_timer_beeps--;
			s_timer_beep_ms = 300;
			RADIO_Beep(1200, 150);
		}
		s_timer_beep_ms = s_timer_beep_ms > APP_TICK_MS ? (uint16_t)(s_timer_beep_ms - APP_TICK_MS) : 0;
	}
	return ended;
}

/* the running one's time as the battery's text ("M:SS", "MM:SS", "1H40" from 100 minutes), the countdown first */
static void timer_text(UiStatus_t *v)
{
	const AppTimer_t *w = s_timer[1].on ? &s_timer[1] : &s_timer[0];
	char *p = v->battery_text;
	uint32_t s = timer_passed(w);

	v->timer = 0;
	if (!MODULES_Find(MOD_TIMER))
		return;
	if (s_timer_end_ms) {
		v->timer = COLOR_TX;
		s = 0;
	} else if (w->on && gAppsUptimeMs % 8000u >= 3000u) {
		v->timer = w == &s_timer[1] ? COLOR_WARN : COLOR_INFO;
		if (w == &s_timer[1])            /* what is left, rounded up as the app has it */
			s = s >= w->total ? 0 : w->total - s + 999u;
		s /= 1000u;
	} else
		return;
	if (s >= 6000u) {
		uint32_t m = s / 60u;
		p = put_num(p, (unsigned)(m / 60u % 100u));
		*p++ = 'H';
		*p++ = (char)('0' + m % 60u / 10u);
		*p++ = (char)('0' + m % 60u % 10u);
	} else {
		p = put_minutes_seconds(p, s);
	}
	*p = 0;
}

/* gUiStatus (ui/status.h): F and the battery, for every screen's top bar (the call is call_tick's) */
static void status_fill(void)
{
	UiStatus_t *v = &gUiStatus;
	int lvl = BATTERY_Level();

	v->fkey = s_fkey ? UI_F_KEY : UI_F_NONE;
#if BT_LE_ENABLE
	if (!s_fkey && BTLE_IsOn())
		v->fkey = BT_IsConnected() || gBtRaw.links ? UI_F_BT : UI_F_BT_WAITS;
#endif
	if (!s_fkey && s_news && (v->fkey == UI_F_NONE || (gAppsUptimeMs & 1024u)))   /* both: in turn */
		v->fkey = UI_F_NEWS;
	v->battery = (int8_t)(lvl == 0xFF || !BATTERY_Raw() ? -1 : (lvl * 4 + 5) / 6);
	if (BATTERY_Charging() && v->battery >= 0)
		v->battery |= UI_CHARGING;
	v->battery_low = BATTERY_Low() && !BATTERY_Charging();
	v->battery_hide = v->battery_low && s_batt_ticks % 1000u < 500u;
	v->battery_text[0] = 0;
	if (s_batt_show && BATTERY_Raw()) {            /* "84%" or "4.1V" (K5 feature 4.8) */
		char *p = v->battery_text;
		if (s_batt_show == 1) {
			p = put_num(p, BATTERY_DisplayPercent(gSq3a.battery_full, gSq3a.battery_ref, gSq3a.battery_ref_percent));
			*p++ = '%';
		} else {
			uint16_t mv = (uint16_t)(BATTERY_Millivolts() + 50u);
			*p++ = (char)('0' + mv / 1000u % 10u);
			*p++ = '.';
			*p++ = (char)('0' + mv / 100u % 10u);
			*p++ = 'V';
		}
		*p = 0;
	}
	timer_text(v);
}

static void main_view(UiMain_t *v, uint16_t elapsed)
{
	uint8_t other = (uint8_t)(s_active ^ 1u), tuned = (uint8_t)(s_active ^ (s_peek ? 1u : 0u));
	const Side_t *o = &s_side[other];
	RadioState_t st = RADIO_State();
	bool split_tx = st == RADIO_TX && gVfo.tx_freq && gVfo.tx_freq != gVfo.freq;
	bool mw = mw_on_a(), dw = dual_watch();
	v->single = s_vfo_focus || (s_one && !dw);
	v->vfo_large = gSq3a.vfo_large && !v->single;
	/* A held B channel is still selected during the priority check and while B settles on return.
	 * AS_Tick drops held as soon as A takes over. Save the last displayed sample before side_view resets it. */
	bool keep_b = mw && !s_active && s_asc.running && s_asc.clock.held && st != RADIO_TX &&
	              (s_asc.clock.phase == AS_CHECK_A || (s_asc.clock.phase == AS_B && s_asc.clock.elapsed < DW_SETTLE_MS));
	int16_t b_dbm = v->side[1].signal_dbm;
	int8_t b_meter = v->side[1].meter;
	uint8_t b_state = v->side[1].state;
	bool mw_a_carrier = mw && !s_active && !s_peek && !s_asc.replying && !keep_b && RADIO_Carrier();
	bool mw_scanning = mw && s_asc.running && !s_asc.resume_ms && !mw_a_carrier;
	/* Only the classic layout previews the list. Large Names shows the B reply target. */
	bool preview_b = !v->vfo_large && !s_active && mw_scanning && !s_asc.replying &&
	                 s_asc.map_ready && s_asc.candidate.ch >= 0;
	bool scan_waits_for_a = !v->vfo_large && mw_a_carrier && s_asc.running;
	/* A owns the receiver. Keep the last visible scan label while the B list waits. */
	bool show_preview_b = preview_b || (scan_waits_for_a && s_asc.map_ready && s_mw_display_ch >= 0);
	/* A qualified signal on B takes precedence over the preview cadence. */
	bool refresh_b = preview_b && (s_mw_display_ch < 0 || s_asc.clock.held ||
	                               gAppsUptimeMs - s_mw_display_at >= SCAN_DISPLAY_MS);
	bool scanning = SCAN_Active(), scan_holding = SCAN_Holding();
	bool ordinary = scanning && s_mr && s_ch >= 0;
	const Side_t *preview = ordinary && !scan_holding && s_scan_display.ch >= 0 ? &s_scan_display : 0;
	char b[12];

	/* while dual watch looks at the other side, gVfo is that side's; the active side is in s_side[] */
	if (preview)
		side_view(&v->side[s_active], s_active, &preview->vfo, true, preview->ch, preview->name);
	else
		side_view(&v->side[s_active], s_active, s_peek ? &s_side[s_active].vfo : &gVfo, s_mr, s_ch, s_ch_name);
	if (!show_preview_b)
		s_mw_display_ch = -1;
	v->side[0].multiwatch = false;
	v->side[1].multiwatch = mw;
	if (mw && !s_active) {
		const Side_t *b = &s_asc.candidate;
		const Channel_t *heard = &s_asc.heard;
		UiSide_t *u = &v->side[1];
		bool last = s_asc.use_heard;
		if (s_asc.replying) {
			side_view(&v->side[0], 0, &s_side[0].vfo, s_mr, s_ch, s_ch_name);
			side_view(u, 1, &gVfo, true, last ? s_asc.heard_number - 1u : (unsigned)o->ch, last ? heard->name : o->name);
			if (last)
				copy_text(u->big, heard->name, sizeof u->big);
			tuned = 1;
		} else {
			char label[sizeof u->label];
			if (show_preview_b && !refresh_b)
				copy_text(label, u->label, sizeof label);
			if (last) {
				Vfo_t vfo = o->vfo;
				channel_vfo(&vfo, heard);
				side_view(u, 1, &vfo, true, s_asc.heard_number - 1u, heard->name);
				copy_text(u->mode, UI_Local("LAST RX"), sizeof u->mode);
				copy_text(u->big, heard->name, sizeof u->big);
			} else {
				side_view(u, 1, &o->vfo, o->mr, o->ch, o->name);
				u->rx_only |= !s_xf_ok || !o->mr || o->ch < 0 || s_mode[1] || bc_mode(&o->vfo);
			}
			/* The scan preview owns only the small label. The rest describes the channel shown below it. */
			if (refresh_b) {
				Channel_t ch;
				int next = !s_asc.clock.held ? scan_next_memory(s_mw_display_ch, &ch, true) : -1;
				s_mw_display_ch = next < 0 ? b->ch : next;
				s_mw_display_at = gAppsUptimeMs;
				UI_FormatDec(u->label, (unsigned)s_mw_display_ch + 1u, 3);
				u->label[3] = ' ';
				copy_text(u->label + 4, next < 0 ? b->name : ch.name, sizeof u->label - 4u);
			} else if (show_preview_b) {
				copy_text(u->label, label, sizeof u->label);
			} else if (scan_waits_for_a) {
				copy_text(u->label, UI_Local("SCAN PAUSED"), sizeof u->label);
			}
		}
	} else {
		side_view(&v->side[other], other, &o->vfo, o->mr, o->ch, o->name);
	}
	if (ordinary && gSq3a.scan_preview) {
		UiSide_t *u = &v->side[s_active];
		copy_text(u->big, preview ? preview->name : s_ch_name, sizeof u->big);
		if (!zone_of(s_active)) {
			copy_text(u->label, UI_Local("SCAN "), sizeof u->label);
			UI_FormatDec(u->label + 5, (unsigned)(preview ? preview->ch : s_ch) + 1u, 3);
		}
	}
	for (unsigned side = 0; side < 2; side++) {
		v->side[side].state = UI_STATE_IDLE;
		v->side[side].meter = -1;
		v->side[side].signal_dbm = UI_SIGNAL_NONE;
	}
	v->active = s_active;
	if (keep_b) {
		v->side[1].meter = b_meter;
		v->side[1].signal_dbm = b_dbm;
		v->side[1].state = b_state;
	} else if (!s_peek || s_peek_held) {
		UiSide_t *u = &v->side[tuned];
		u->state = st == RADIO_TX ? UI_STATE_TX : st == RADIO_RX_OPEN ? UI_STATE_RX : UI_STATE_IDLE;
		u->meter = st == RADIO_TX ? UI_METER_BARS : 0;
		if (split_tx) {
			u->freq = gVfo.tx_freq;
			if (u->big[0] || (uint8_t)s_mode[tuned] == MOD_APRS) {
				/* Keep the channel name or number and replace its receive label for TX. */
				copy_text(u->label, "TX ", sizeof u->label);
				UI_FormatFreq(u->label + 3, u->freq);
			}
		}
		if (BCAST_On()) {                /* broadcast FM playing: its own level */
			u->state = UI_STATE_RX;
			u->meter = BCAST_Bars(UI_METER_BARS);
		} else if (st != RADIO_TX && (!preview || preview->ch == s_ch) && RADIO_Carrier()) {
			uint16_t raw = RADIO_Rssi();
			int dbm = rssi_dbm(raw);
			if (raw && !RADIO_OverlayOn()) {
				bool reset = s_signal_freq != gVfo.freq || s_signal_side != tuned;
				u->signal_dbm = UI_DisplayDbm(&s_signal_level, (int16_t)dbm, gAppsUptimeMs, gSq3a.signal_window, reset);
				dbm = u->signal_dbm;
				s_signal_freq = gVfo.freq;
				s_signal_side = tuned;
			}
			u->meter = meter_bars(dbm);
		}
		if (u->signal_dbm == UI_SIGNAL_NONE)
			s_signal_freq = 0;
		if (!s_peek && !s_asc.replying) {
			s_meter_kept = u->meter;
			s_signal_kept = u->signal_dbm;
		}
	} else {
		/* Keep the active side's reading during a brief look at the other side. */
		v->side[s_active].meter = s_meter_kept;
		v->side[s_active].signal_dbm = s_signal_kept;
	}

	v->entry[0] = 0;
	if (s_entry_len && !split_tx) {
		unsigned i = 0;
		if (s_mr) {
			v->entry[i++] = 'C'; v->entry[i++] = 'H'; v->entry[i++] = ' ';
			for (int k = 0; k < 3; k++)
				v->entry[i++] = k < s_entry_len ? s_entry[k] : '-';
		} else
			for (int k = 0, m = s_entry_dot ? s_entry_dot : 3, e = s_entry_len > m + 3 ? s_entry_len : m + 3; k < e; k++) {
				if (k == m)
					v->entry[i++] = '.';
				v->entry[i++] = k < s_entry_len ? s_entry[k] : '-';
			}
		while (i < 9)
			v->entry[i++] = ' ';
		v->entry[i] = 0;
	}

	v->dual_watch = s_dw_runs;           /* gone while it is paused (Sean, 2026-11-28) */
	v->dual_wait_s = dw && st != RADIO_RX_OPEN ? (uint8_t)((DW_ManualRemaining() + 999u) / 1000u) : 0;
	v->scan = scanning;
	v->scan_hold = scan_holding;
	v->mw_badge_role = st == RADIO_TX ? THEME_TX
	                 : (s_scan_paused || scanning || s_asc.empty) ? THEME_FAINT
	                 : (st == RADIO_RX_OPEN || (keep_b && b_state == UI_STATE_RX)) ? THEME_RX
	                 : (s_asc.resume_ms || s_asc.clock.silence || s_asc.clock.wait_a) ? THEME_WARN : THEME_INFO;
	v->mw_elapsed_s = 0;
	if (st != RADIO_RX && (mw || v->vfo_large || (dw && st == RADIO_RX_OPEN))) {
		unsigned seconds = s_trx_ms / 1000u;
		v->mw_elapsed_s = (uint16_t)(1u + (seconds <= 5999u ? seconds : 5999u));   /* MM:SS up to 99:59 */
	}
	if (s_vfo_focus && !s_entry_len && (st == RADIO_TX || st == RADIO_RX_OPEN || keep_b))
		v->active = keep_b ? 1 : s_peek && !s_peek_held ? s_active : tuned;
	v->single_view = gSq3a.single_view;
	if (v->single && v->single_view != SQ3A_VFO_CLASSIC) {
		if (s_vfo_focus && (v->active != s_active || !s_peek) && !preview) {
			uint32_t freq = keep_b ? s_asc.candidate.vfo.freq : gVfo.freq;
			int ch = keep_b ? s_asc.candidate.ch : tuned_memory();
			single_activity(v, freq, ch);
		} else if (s_vfo_focus && s_peek && !preview)
			single_activity(v, s_side[s_active].vfo.freq, s_mr ? s_ch : -1);
		else
			single_activity(v, preview ? preview->vfo.freq : gVfo.freq, s_mr ? (preview ? preview->ch : s_ch) : -1);
	}
	v->signal_readout = gSq3a.signal_readout;
	v->signal_style = gSq3a.signal_style;
	v->channel_tags = gSq3a.channel_tags;
	v->vfo_background = gSq3a.vfo_background;
	v->tot_seconds = st == RADIO_TX ? s_tot_left_s : 0;
	v->saved = s_saved_ms != 0;
	v->mic = 0;
	if (st == RADIO_TX && s_mic_on) {
		unsigned lit = s_mic / 4u;
		v->mic = (uint8_t)(1u + (lit > UI_MIC_SEGS ? UI_MIC_SEGS : lit));
	}
	v->lamp = s_lamp_mode != LAMP_OFF;
	v->strobe = s_lamp_mode > LAMP_ON;
	v->warning = !CALIB_Present();
	v->locked = gStock.raw[SET_KEY_LOCK] != 0;
	v->fkey = gUiStatus.fkey;            /* status_fill */
	v->battery = gUiStatus.battery;
	v->battery_low = gUiStatus.battery_low;
	v->battery_hide = gUiStatus.battery_hide;
	v->timer = gUiStatus.timer;
	copy_text(v->battery_text, gUiStatus.battery_text, sizeof v->battery_text);

	/* bottom line, most important first */
	v->bottom_color = COLOR_DIM;
	v->bottom_exit = false;
	v->tot_fill = 0;
	const char *refusal = TOT_Refusal();
	if (refusal) {
		copy_text(v->bottom, UI_Local(refusal), sizeof v->bottom);
		v->bottom_color = COLOR_TX;
	} else if (st == RADIO_TX && s_tot_left_s) {
		char *p = v->bottom;
		copy_text(p, "TOT ", 5);
		p = put_minutes_seconds(p + 4, s_tot_left_s);
		*p++ = ' ';
		copy_text(p, tuned ? "VFO-B" : "VFO-A", 6);
		v->tot_fill = (uint8_t)(UI_TOT_WIDTH - s_tx_ms * UI_TOT_WIDTH / (TOT_STEP_MS * gStock.raw[SET_TOT]));
		v->bottom_color = COLOR_TX;
	} else if (s_note_ms && s_note) {
		copy_text(v->bottom, UI_Local(s_note), sizeof v->bottom);
		v->bottom_color = s_note_color;
	} else if (st == RADIO_TX && RADIO_TxToneOn() && s_key_held == KEY_EQUALS) {
		copy_text(v->bottom, "1750 HZ", sizeof v->bottom);
		v->bottom_color = COLOR_WARN;
	} else if ((LATEST_KEY_NOTE.visible_ms || s_key_notes.read_index != s_key_notes.write_index) && st != RADIO_TX && !s_entry_len) {
		/* Rapid adjustments use their own slot and pause the normal queue while visible. */
		unsigned slot = LATEST_KEY_NOTE.visible_ms ? KEY_NOTE_COUNT : s_key_notes.read_index % KEY_NOTE_COUNT;
		KeyNote_t *item = &s_key_notes.items[slot];
		copy_text(v->bottom, item->text, sizeof v->bottom);
		v->bottom_color = COLOR_INFO;
		if ((item->visible_ms += elapsed) >= KEY_NOTE_MS) {
			item->visible_ms = 0;
			s_key_notes.read_index += slot != KEY_NOTE_COUNT;
		}
	} else if (RADIO_MonitorOn() && st != RADIO_TX) {
		copy_text(v->bottom, UI_Local("MONITOR"), sizeof v->bottom);
		v->bottom_color = COLOR_RX;
	} else if (gVfo.rx_tone && !s_tscan && !mw && st != RADIO_TX && RADIO_Carrier()) {
		/* a signal on a channel with a receive tone: say whether its tone matches (open) or not (stays muted) */
		bool ok = RADIO_ToneHeard();
		copy_text(v->bottom, UI_Local(ok ? "TONE OK" : "NO TONE MATCH"), sizeof v->bottom);
		v->bottom_color = ok ? COLOR_ACCENT : COLOR_WARN;
	} else if (s_tscan) {
		char *p = v->bottom;
		const char *q = UI_Local("TONE SCAN ");
		while (*q)
			*p++ = *q++;
		copy_text(p, s_tscan_last ? TONE_Format(b, s_tscan_last) : "...", 8);
		v->bottom_color = COLOR_WARN;
	} else if (mw && !scanning && !s_dtmf_len && !cw_shown()) {
		unsigned wait = s_asc.resume_ms;
		const char *status;
		if (s_asc.replying) {
			status = "MW: B TRANSMIT";
			v->bottom_color = COLOR_TX;
		} else if (st == RADIO_TX && !s_active) {
			status = "MW: A TRANSMIT";
			v->bottom_color = COLOR_TX;
			wait = 0;
		} else if (s_asc.reply_listen && s_asc.carrier_b) {
			status = st == RADIO_RX_OPEN ? "MW: RX ON VFO-B" : "MW: CARRIER VFO-B";
			v->bottom_color = COLOR_RX;
			wait = 0;
		} else if (!s_asc.reply_listen && (s_scan_paused || s_active || (!s_asc.running && !wait))) {
			status = "MULTIWATCH PAUSED";
			v->bottom_color = COLOR_TX;
			v->bottom_exit = s_scan_paused && !s_fkey && !s_entry_len;
			wait = 0;
		} else if (mw_a_carrier) {
			status = st == RADIO_RX_OPEN ? "MW: RX ON VFO-A" : "MW: CARRIER VFO-A";
			v->bottom_color = COLOR_RX;
			wait = 0;
		} else if (wait) {
			status = "MW: RESUME IN";
			v->bottom_color = COLOR_WARN;
		} else if (s_asc.empty && s_asc.map_ready) {
			status = "MW: NO CHANNELS";
		} else if (s_asc.clock.held) {
			unsigned hang = gSq3a.mw_resume_s * 1000u;
			wait = s_asc.clock.silence && s_asc.clock.silence < hang ? hang - s_asc.clock.silence : 0;
			status = wait ? "MW: RESUME IN" : "MW: RX ON VFO-B";
			v->bottom_color = wait ? COLOR_WARN : COLOR_RX;
		} else if (s_peek && s_asc.carrier_b) {
			status = "MW: CARRIER VFO-B";
			v->bottom_color = COLOR_RX;
		} else if (s_mw_notice_ms) {
			status = "MULTIWATCH ACTIVE";
			v->bottom_color = COLOR_ACCENT;
		} else {
			status = "";
		}
		copy_text(v->bottom, UI_Local(status), sizeof v->bottom);
		if (wait) {
			char *p = v->bottom;
			while (*p)
				p++;
			*p++ = ' ';
			p = put_num(p, (wait + 999u) / 1000u);
			*p++ = 'S';
			*p = 0;
		}
	} else if ((st == RADIO_TX || (st == RADIO_RX_OPEN && !v->mw_elapsed_s)) &&
	           s_trx_ms >= 1000u && !s_dtmf_len && !cw_shown()) {
		/* how long this transmission or reception has gone on: "TX 0:42" */
		uint32_t t = s_trx_ms / 1000u;
		char *p = v->bottom;
		*p++ = st == RADIO_TX ? 'T' : 'R';
		*p++ = 'X';
		*p++ = ' ';
		put_minutes_seconds(p, t);
		v->bottom_color = st == RADIO_TX ? COLOR_TX : COLOR_RX;
	} else if (s_dtmf_len) {
		char *p = v->bottom;
		*p++ = 'D'; *p++ = 'T'; *p++ = 'M'; *p++ = 'F'; *p++ = ' ';
		copy_text(p, s_dtmf, 17);
		v->bottom_color = COLOR_WARN;
#if CW_DECODE
	} else if (s_cw.len) {
		char *p = v->bottom;
		*p++ = 'C'; *p++ = 'W'; *p++ = ' ';
		copy_text(p, s_cw.text, 17);
		v->bottom_color = COLOR_ACCENT;
#endif
	} else if (DW_ManualActive()) {
		copy_text(v->bottom, UI_Local("DW: MANUAL PAUSE"), sizeof v->bottom);
	} else if (gStock.raw[0x3A] == 1u) {
		/* VOX keys the radio on any sound (a key beep, a breath): always in sight while on (Sean, 2026-11-27) */
		copy_text(v->bottom, UI_Local("VOX ON"), sizeof v->bottom);
		v->bottom_color = COLOR_WARN;
	} else
		v->bottom[0] = 0;               /* only DTMF and notifications here (Sean, 2026-11-24): no hints */
}

static void scan_display_refresh(void);

static void draw_main(uint16_t elapsed)
{
	scan_display_refresh();
	main_view(&s_view, elapsed);
	UI_MainDraw(&s_view, s_redraw);
}

/* ------------------------------------------------------------------------------------------- menu */
enum { M_AB, M_DW, M_MEM, M_SCAN, M_SCANMODE, M_SQL, M_VOL, M_STEP, M_BW, M_MOD, M_RXTONE, M_TXTONE, M_SHIFT,
       M_OFFSET, M_POWER, M_TSCAN, M_TSCANSAVE, M_CHSAVE, M_CHDEL, M_SCANADD, M_CHNAME, M_FREQ, M_SCANLO, M_SCANHI, M_NAME, M_ZONE, M_SET0 };
static const char *const MENU_NAMES[M_SET0] = {
	"A/B", "WATCH MODE", "MEMORY", "SCAN", "SCAN MODE", "SQUELCH", "VOLUME", "STEP", "BANDWIDTH", "MODULATION",
	"RX TONE", "TX TONE", "SHIFT", "OFFSET", "TX POWER", "TONE SCAN", "TSCAN SAVE", "SAVE CH", "DEL CH", "SCAN ADD",
	"CH NAME", "FREQUENCY", "SCAN FROM", "SCAN TO", "RADIO NAME", "ZONE",
};

/* Settings with a menu row each, kept in one byte: a list of names, or a number shown as add + mul x value with a unit
 * (stock's bytes: values as CHIRP's UV-5R Mini driver has them, settings_obj in chirp/drivers/baofeng_uv17Pro.py).
 * A new one needs a row here (at the end), its M_ name, its place in a section below, and for a byte of our own a
 * place in gStock.ext (save_now, start_from_stock). The menu and the web page's Tools tab (app/remset.h) then have it. */
enum { SET_CHOICES, SET_KEYS, SET_NUMBER, SET_NUMBER_OFF, SET_SIGNED /* the value less .add, shown with its sign */ };
typedef struct {
	const char *name;
	uint8_t    *var;
	union {
		const char *const *list; /* SET_CHOICES or SET_KEYS */
		const char        *unit; /* SET_NUMBER or SET_NUMBER_OFF */
	};
	uint16_t mul, add;
	uint8_t  count, style;
} SetItem_t;
static bool mode_save(void);
static unsigned watch_mode(void);
static const char *const L_ONOFF[] = { "OFF", "ON" };
static const char *const L_STANDBY_PULSE[] = { "OFF", "LED", "BACKLIGHT", "LED+BACKLIGHT" };
static const char *const L_KEY_SOUND[] = { "CLICK", "TONE" };
static const char *const L_BAT_ALERT[] = { "OFF", "LED", "LED+SOUND", "SOUND" };
static const char *const L_LANGUAGE[] = { "ENGLISH", "POLSKI" };
static const char *const L_BOOT_SCREEN[] = { "TEXT", "PICTURE", "PROJECT LOGO", "MAIN SCREEN" };
static const char *const L_SIGNAL[] = { "OFF", "S + DBM", "S ONLY", "DBM ONLY" };
static const char *const L_SIGNAL_RATE[] = {
	"LIVE", "100 MS", "200 MS", "300 MS", "400 MS", "500 MS", "600 MS", "700 MS", "800 MS", "900 MS", "1000 MS",
};
/* WATCH MODE: the stock setting says whether both sides are watched, s_one whether only one is shown. A system or a
 * programmer that turns dual watch on shows both again: nothing is ever heard from a side that is not on the screen. */
static const char *const L_WATCH[] = { "SINGLE VFO", "SINGLE WATCH", "DUAL WATCH", "MULTIWATCH VFO-B" };
#define WATCH_COUNT (sizeof L_WATCH / sizeof L_WATCH[0])
static const char *const L_BACKLIGHT[] = { "ALWAYS", "5S", "10S", "15S", "20S", "30S", "1 MIN", "2 MIN", "3 MIN" };
static const uint8_t BACKLIGHT_S[] = { 0, 5, 10, 15, 20, 30, 60, 120, 180 };
_Static_assert(sizeof L_BACKLIGHT / sizeof L_BACKLIGHT[0] == SQ3A_BACKLIGHT_COUNT &&
               sizeof BACKLIGHT_S == SQ3A_BACKLIGHT_COUNT, "backlight choices and durations differ");

static uint8_t backlight_index(void)
{
	if (gSq3a.backlight_extended)
		return gSq3a.backlight_extended;
	uint8_t stock = gStock.raw[SET_BACKLIGHT];
	return stock < SQ3A_BACKLIGHT_EXT_MIN ? stock : 0u;
}
static const char *const L_PTTID[] = { "OFF", "BOT", "EOT", "BOTH" };
static const char *const L_DISP[] = { "NAME", "FREQ", "NUMBER" };
static const char *const L_SIDETONE[] = { "OFF", "KEYS", "ID", "BOTH" };
static const char *const L_MENU_EXIT[] = { "5S", "10S", "15S", "20S", "25S", "30S", "35S", "40S", "45S", "50S",
                                           "60S" };
/* What a key of BUTTON MAP does (K5 features 1.13 monitor, 4.18 assignable keys): one of these, or KA_APP0 + an app's id.
 * The legacy settings store six bits and MODE_REC stores the full action byte. Keep the old action and app numbers.
 * New built-in actions follow the app range. The gaps are the old fixed shortcuts to apps. MONITOR on a key
 * that is held: open while it is; else on until pressed again. While transmitting, = held always sends 1750 Hz. */
enum { KA_NONE, KA_MONITOR, KA_SCAN, KA_AB, KA_VM, KA_BW, KA_POWER, KA_LAMP, KA_DW, KA_LOCK, KA_SQL_UP = 12, KA_SQL_DOWN,
       KA_REVERSE = 15, KA_TOVFO, KA_SCAN_LIST = 18, KA_DAYLIGHT, KA_QUICK, KA_MENU_NONE, KA_WATCH_MENU, KA_SIGNAL,
       KA_APP0 = 23, KA_APP_MAX = 127, KA_ZONE = KA_APP0 + KA_APP_MAX + 1, KA_MAX = 63 };
static const char *const L_KEYACT[] = { "NONE", "MONITOR", "SCAN", "A/B", "VFO/MR", "W/N", "POWER",
                                        "LAMP", "NEXT WATCH MODE", "KEY LOCK",
                                        "SQUELCH +", "SQUELCH -", "REVERSE", "CH TO VFO", "SCAN LIST", "DAYLIGHT DISPLAY",
                                        "QUICK MENU", "WATCH MODE MENU", "SIGNAL LEVEL", "NEXT ZONE" };
static const uint8_t KA_IDS[] = { KA_NONE, KA_MONITOR, KA_SCAN, KA_AB, KA_VM, KA_BW, KA_POWER, KA_LAMP, KA_DW, KA_LOCK,
                                  KA_SQL_UP, KA_SQL_DOWN, KA_REVERSE, KA_TOVFO, KA_SCAN_LIST, KA_DAYLIGHT, KA_QUICK,
                                  KA_WATCH_MENU, KA_SIGNAL, KA_ZONE };    /* as L_KEYACT */
#define KA_N ((int)sizeof KA_IDS)
/* The seven original gestures keep their positions in MODE_REC and the stock settings. */
enum { K_EQ, K_EQ2, K_EQHOLD, K_LAMP, K_AB, K_VM, K_MENU, K_LEGACY_COUNT, K_STAR = K_LEGACY_COUNT, K_COUNT };
static const uint8_t KEY_DEFAULTS[K_COUNT] = {
	[K_EQ2] = KA_SCAN_LIST, [K_EQHOLD] = KA_MONITOR, [K_LAMP] = KA_LAMP,
	[K_AB] = KA_WATCH_MENU, [K_VM] = KA_SIGNAL, [K_MENU] = KA_QUICK, [K_STAR] = KA_ZONE,
};
static uint8_t s_key_act[K_COUNT];
static uint8_t s_key_sub[K_COUNT];       /* a key set to an app: 0 opens it, 1-4 its shortcut (APP_SHORTCUTS) */
static KEY_Code_t s_mon_held = KEY_INVALID;   /* the key MONITOR is open for while held (not =) */
static const char *const L_BATT[] = { "ICON", "PERCENT", "VOLTS" };
/* Sleep, after F4HWN's (SetOff; Sean, 2026-11-24): after this long with no key, signal or transmit (sleep_tick). */
static const char *const L_SLEEP[] = { "OFF", "1 MIN", "5 MIN", "10 MIN", "15 MIN", "30 MIN", "1 HOUR",
                                       "2 HOURS" };
static const uint16_t SLEEP_S[] = { 0, 60, 300, 600, 900, 1800, 3600, 7200 };
#define SLEEP_N       8
#define SLEEP_DEFAULT 6                  /* 1 hour */
/* Battery save (stock's Save Mode, setting 0x01, which CHIRP's UV-5R Mini driver shows as Off/On; the ratios as
 * the UV-K5's BatSav): after 10 s idle on the main screen the receiver listens 100 ms, then is off for n x 100 ms.
 * The ratio is our own byte; the stock byte is kept as on/off. */
static const char *const L_BSAVE[] = { "OFF", "1:1", "1:2", "1:4" };
static const uint8_t BSAVE_OFF[] = { 0, 1, 2, 4 };       /* off time in 100 ms */
static uint8_t s_bsave = 3;              /* 1:4; from the stock byte when ours is not set */
static bool    s_sleep_now;              /* SLEEP NOW chosen: sleep once the keys are let go */
static struct {
	uint16_t done, at;
	uint8_t phase;
} s_file_display __attribute__((section(".ram2.filedisplay")));   /* .bss has no space */
static uint8_t s_sleep_set = SLEEP_DEFAULT;
static uint8_t s_chg_sleep = 1;          /* CHG SLEEP: off, no sleep by itself while it is charged */

static uint8_t s_bt_on;                  /* the remote control's link, for paired phones, from power-on (bg_tick) */
#define RAW(o) &gStock.raw[o]
#define CHOICES(label, value, n, names) \
	{ .name = label, .var = value, .list = names, .count = n, .style = SET_CHOICES }
#define BUTTON(label, key) \
	{ .name = label, .var = &s_key_act[key], .list = L_KEYACT, .count = KA_MAX, .style = SET_KEYS }
#define NUMBER(label, value, n, factor, base, suffix, format) \
	{ .name = label, .var = value, .unit = suffix, .mul = factor, .add = base, .count = n, .style = format }
static const SetItem_t SET_ITEMS[] = {
	CHOICES("BACKLIGHT",  &gSq3a.backlight_extended, SQ3A_BACKLIGHT_COUNT, L_BACKLIGHT),
	CHOICES("BEEP",       RAW(SET_BEEP),      2, L_ONOFF),
	NUMBER("TX TIMEOUT",  RAW(SET_TOT),     13,  15,   0, "S",  SET_NUMBER_OFF),
	CHOICES("BUSY LOCK",  RAW(SET_BCL),       2, L_ONOFF),
	CHOICES("ROGER",      RAW(SET_ROGER),     2, L_ONOFF),
	CHOICES("TAIL ELIM",  RAW(SET_STE),       2, L_ONOFF),
	NUMBER("RPT TAIL",    RAW(SET_RPT_CLEAR), 11, 100, 0, "MS", SET_NUMBER),
	CHOICES("PTT ID",     RAW(SET_PTT_ID),    4, L_PTTID),
	CHOICES("SIDETONE",   RAW(SET_DTMF_MON),  4, L_SIDETONE),
	CHOICES("VOX",        RAW(0x3A),          2, L_ONOFF),
	NUMBER("VOX LEVEL",   RAW(0x02),          9,   1,   1, "",    SET_NUMBER),
	NUMBER("VOX DELAY",   RAW(0x20),         16, 100, 500, "MS",  SET_NUMBER),
	NUMBER("DTMF HOLD",   RAW(0x39),          8,   1,   3, "S",   SET_NUMBER),
	CHOICES("AUTO LOCK",  RAW(SET_AUTO_LOCK), 2, L_ONOFF),
	CHOICES("MENU EXIT",  RAW(SET_MENU_EXIT),  11, L_MENU_EXIT),
	CHOICES("SHOW A AS",  RAW(SET_DISP_A),    3, L_DISP),             /* a channel's name, frequency, number */
	CHOICES("SHOW B AS",  RAW(SET_DISP_B),    3, L_DISP),
	CHOICES("BATTERY",    &s_batt_show,       3, L_BATT),
	CHOICES("SLEEP",      &s_sleep_set,       SLEEP_N, L_SLEEP),
	CHOICES("BAT SAVE",   &s_bsave,           4, L_BSAVE),
	BUTTON("= PRESS", K_EQ),
	BUTTON("= DOUBLE", K_EQ2),
	BUTTON("= HOLD", K_EQHOLD),
	CHOICES("LOCK PTT",   &s_lock_ptt,        2, L_ONOFF),
	BUTTON("LAMP PRESS", K_LAMP),
	BUTTON("A/B HOLD", K_AB),
	BUTTON("V/M HOLD", K_VM),
	BUTTON("MENU HOLD", K_MENU),
	CHOICES("AM FIX",     &s_am_fix,          2, L_ONOFF),           /* row 28 */
	CHOICES("BLUETOOTH",  &s_bt_on,           2, L_ONOFF),           /* row 29 */
	CHOICES("CHG SLEEP",  &s_chg_sleep,       2, L_ONOFF),           /* row 30 */
	NUMBER("MIC GAIN",    &gRadioMicTrim,    31,   1,  15, "",   SET_SIGNED),   /* row 31: what is sent: -15..+15 chip steps (0.5 dB each) off the calibrated gain */
	CHOICES("MIC METER",  &s_mic_on,          2, L_ONOFF),           /* row 32: microphone level on the transmitting side */
	CHOICES("AWAKE LED",  &gSq3a.awake_pulse, SQ3A_PULSE_LEGACY, L_STANDBY_PULSE), /* row 33 */
	CHOICES("LANGUAGE",   &gSq3a.language,    2, L_LANGUAGE),        /* row 34 */
	CHOICES("DTMF RX",    &gSq3a.dtmf_rx,     2, L_ONOFF),           /* row 35 */
	NUMBER("DW RESUME",   &gSq3a.dw_resume_s, SQ3A_DW_RESUME_MAX + 1u, 1, 0, "S", SET_NUMBER_OFF),
	/* Row 37 was PTT-B REPLY. Keep the IDs of the other settings. */
	[38] = CHOICES("SHOW SCAN CH", &gSq3a.scan_preview, 2, L_ONOFF),
	CHOICES("BOOT SCREEN", &gSq3a.boot_screen, 4, L_BOOT_SCREEN),    /* row 39 */
	CHOICES("S-METER", &gSq3a.signal_readout, 4, L_SIGNAL),           /* row 40 */
	NUMBER("LED INTERVAL", &gSq3a.awake_led_period, SQ3A_AWAKE_LED_MAX, 1, 1, "S", SET_NUMBER),
	NUMBER("MW RESUME", &gSq3a.mw_resume_s, SQ3A_MW_RESUME_MAX + 1u, 1, 0, "S", SET_NUMBER_OFF),
	CHOICES("KEY SOUND", &gSq3a.key_tone, 2, L_KEY_SOUND),
	NUMBER("MW A PRIORITY", &gSq3a.mw_a_interval, SQ3A_MW_A_INTERVAL_MAX, 1, 1, "", SET_NUMBER),
	CHOICES("MW SMART", &gSq3a.mw_smart, 2, L_ONOFF),
	CHOICES("S-METER RATE", &gSq3a.signal_window, SQ3A_SIGNAL_WINDOW_MAX + 1u, L_SIGNAL_RATE),
};
static const char *const L_MW_RETURN[] = { "LAST HEARD", "ASSIGNED VFO-B" };
static const char *const L_CHANNEL_TAGS[] = { "CLASSIC", "SUBTLE", "OFF" };
static const char *const L_VFO_HIGHLIGHT[] = { "DIM", "BACKGROUND" };
static const char *const L_VFO_LAYOUT[] = { "CLASSIC", "LARGE NAMES" };
static const char *const L_SIGNAL_STYLE[] = { "AUTOMATIC", "THIN", "THICK" };
static const char *const L_SINGLE_VIEW[] = { "RX/TX HISTORY", "CLASSIC", "HISTORY + GRAPH" };
static const char *const L_MENU_VERSION[] = { "V1 CLASSIC", "V2 DETAILS" };
static const char *const L_MENU_NUMBER[] = { "GLOBAL", "BY SECTION" };
static const char *const L_MENU_TEXT[] = { "STANDARD", "LARGE" };
#define SET_COUNT  ((int)(sizeof SET_ITEMS / sizeof SET_ITEMS[0]))
#define M_SETEND   (M_SET0 + SET_COUNT)  /* first item after the setting bytes */
#define M_BATT     (M_SET0 + 17)
#define M_SLEEP    (M_SET0 + 18)
#define M_BSAVE    (M_SET0 + 19)
#define M_EQ_PRESS (M_SET0 + 20)
#define M_EQ_DBL   (M_SET0 + 21)
#define M_EQ_HOLD  (M_SET0 + 22)
#define M_LOCKPTT  (M_SET0 + 23)
#define M_DW_RESUME (M_SET0 + 36)
/* Items are numbered by position (draw_menu), so one left out of the build leaves no gap in the numbers. */
#define M_SLEEPNOW M_SETEND             /* sleep at once */
#if KEYTEST_ENABLE
#define M_KEYTEST  (M_SLEEPNOW + 1)
#define M_TASKS    (M_KEYTEST + 1)
#else
#define M_TASKS    (M_SLEEPNOW + 1)     /* no KEY TEST in this build (features.mk ENABLE_KEYTEST) */
#endif
#define M_BATCAL   (M_TASKS + 1)         /* display calibration, applied explicitly */
#define M_BTNMAP   (M_BATCAL + 1)        /* the BUTTON MAP page */
#define M_ABOUT    (M_BTNMAP + 1)
#define M_SCANLIST (M_ABOUT + 1)
/* Hidden items, after the normal ones: shown only when the radio was switched on with = held (the update mode's key
 * without PTT-A), which opens the menu at the first of them. They go again when the menu is left. */
#define M_REGION   (M_SCANLIST + 1)
#define M_TXLOCK   (M_REGION + 1)
#define M_PCINST   (M_TXLOCK + 1)        /* PC INSTALL (app/updater.h): set by the radio's own keys only */
#define M_MENU_VERSION (M_PCINST + 1)   /* display preference on the radio */
#define M_LOW_BATT_LED (M_MENU_VERSION + 1)
#define M_DAYLIGHT (M_LOW_BATT_LED + 1)
#define M_BT_PAIR  (M_DAYLIGHT + 1)
#define M_QUICK    (M_BT_PAIR + 1)
#define M_MW_RETURN (M_QUICK + 1)
#define M_MW_SKIP  (M_MW_RETURN + 1)
#define M_CHANNEL_TAGS (M_MW_SKIP + 1)
#define M_BLE_COMPAT (M_CHANNEL_TAGS + 1)
#define M_SINGLE_VIEW (M_BLE_COMPAT + 1)
#define M_MW_FAST  (M_SINGLE_VIEW + 1)
#define M_MENU_NUMBER (M_MW_FAST + 1)
#define M_TOT_SOUND (M_MENU_NUMBER + 1)
#define M_MENU_TEXT (M_TOT_SOUND + 1)
#define M_VFO_HIGHLIGHT (M_MENU_TEXT + 1)
#define M_VFO_LAYOUT   (M_VFO_HIGHLIGHT + 1)
#define M_MIC_COMPRESS (M_VFO_LAYOUT + 1)
#define M_RX_LEVEL     (M_MIC_COMPRESS + 1)
#define M_SIGNAL_STYLE (M_RX_LEVEL + 1)
#define M_BT_LINK      (M_SIGNAL_STYLE + 1)
#define M_BT_BONDS     (M_BT_LINK + 1)
#define M_STAR_PRESS   (M_BT_BONDS + 1)
#define M_SQL_PROFILE  (M_STAR_PRESS + 1)
#define M_SQL_CTCSS    (M_SQL_PROFILE + 1)
#define M_SQL_NOISE    (M_SQL_CTCSS + 1)
#define M_SQL_DIP      (M_SQL_NOISE + 1)
#define M_SQL_DIP_DB   (M_SQL_DIP + 1)
#define M_SQL_OPEN     (M_SQL_DIP_DB + 1)
#define M_SQL_CLOSE    (M_SQL_OPEN + 1)
#define M_SQL_TONE_END (M_SQL_CLOSE + 1)
#define M_SQL_RESTORE  (M_SQL_TONE_END + 1)
#define M_SQL_TRIM     (M_SQL_RESTORE + 1)
#define M_SQL_ADV      (M_SQL_TRIM + 1)
#define M_SQL_RESET    (M_SQL_ADV + 1)
#define M_MW_AUTO      (M_SQL_RESET + 1)
#define M_FIND_MENU    (M_MW_AUTO + 1)
#define M_HELP_KEYS    (M_FIND_MENU + 1)
#define M_COUNT        (M_HELP_KEYS + 1)

#define EXTRA_ITEM(id) [id - M_MENU_VERSION]
static const SetItem_t EXTRA_ITEMS[] = {
	EXTRA_ITEM(M_MENU_VERSION)  = CHOICES("MENU VERSION", &gSq3a.menu_details, 2, L_MENU_VERSION),
	EXTRA_ITEM(M_LOW_BATT_LED)  = CHOICES("BATTERY ALERT", &gSq3a.battery_alert, 4, L_BAT_ALERT),
	EXTRA_ITEM(M_DAYLIGHT)      = CHOICES("DAYLIGHT DISPLAY", &gSq3a.daylight, 2, L_ONOFF),
	EXTRA_ITEM(M_MW_RETURN)     = CHOICES("MW RETURN CH", &gSq3a.mw_return, 2, L_MW_RETURN),
	EXTRA_ITEM(M_MW_SKIP)       = NUMBER("MW SKIP TIME", &gSq3a.mw_skip, SQ3A_MW_SKIP_MAX, 1, 1, "MIN", SET_NUMBER),
	EXTRA_ITEM(M_CHANNEL_TAGS)  = CHOICES("CHANNEL TAGS", &gSq3a.channel_tags, 3, L_CHANNEL_TAGS),
	EXTRA_ITEM(M_BLE_COMPAT)    = CHOICES("BLE COMPATIBILITY", &gSq3a.ble_compat, 2, L_ONOFF),
	EXTRA_ITEM(M_SINGLE_VIEW)   = CHOICES("SINGLE VFO VIEW", &gSq3a.single_view, 3, L_SINGLE_VIEW),
	EXTRA_ITEM(M_MW_FAST)       = CHOICES("MW FAST", &gSq3a.mw_fast, 2, L_ONOFF),
	EXTRA_ITEM(M_MENU_NUMBER)   = CHOICES("MENU NUMBERING", &gSq3a.menu_by_section, 2, L_MENU_NUMBER),
	EXTRA_ITEM(M_TOT_SOUND)     = CHOICES("TOT SOUND", &gSq3a.tot_sound, 2, L_ONOFF),
	EXTRA_ITEM(M_MENU_TEXT)     = CHOICES("MENU TEXT", &gSq3a.menu_large, 2, L_MENU_TEXT),
	EXTRA_ITEM(M_VFO_HIGHLIGHT) = CHOICES("VFO HIGHLIGHT", &gSq3a.vfo_background, 2, L_VFO_HIGHLIGHT),
	EXTRA_ITEM(M_VFO_LAYOUT)    = CHOICES("DUAL VFO LAYOUT", &gSq3a.vfo_large, 2, L_VFO_LAYOUT),
	EXTRA_ITEM(M_MIC_COMPRESS)  = CHOICES("MIC COMPRESSOR", &gSq3a.mic_compress, 2, L_ONOFF),
	EXTRA_ITEM(M_RX_LEVEL)      = CHOICES("RX LEVELING", &gSq3a.rx_level, 2, L_ONOFF),
	EXTRA_ITEM(M_SIGNAL_STYLE)  = CHOICES("S-METER STYLE", &gSq3a.signal_style, 3, L_SIGNAL_STYLE),
};
static const SetItem_t STAR_PRESS_ITEM = BUTTON("* PRESS", K_STAR);
static const SetItem_t MW_AUTO_ITEM =
	NUMBER("MW AUTO RESUME", &gSq3a.mw_auto_resume_s, SQ3A_MW_AUTO_MAX + 1u, 1, 0, "S", SET_NUMBER_OFF);
static const char *const L_SQL_PROFILE[] = { "STANDARD", "CUSTOM" };
static const SetItem_t RX_SQL_ITEMS[] = {
	CHOICES("SQL PROFILE", &gRadioSql.custom, 2, L_SQL_PROFILE),
	NUMBER("CTCSS MUTE", &gRadioSql.ctcss_cut, 15, 10, 10, "MS", SET_NUMBER),
	NUMBER("NOISE MUTE", &gRadioSql.noise_cut, 15, 10, 10, "MS", SET_NUMBER),
	NUMBER("RSSI MUTE", &gRadioSql.dip_cut, 25, 10, 10, "MS", SET_NUMBER),
	NUMBER("RSSI DROP", &gRadioSql.dip_db, 15, 1, 2, "DB", SET_NUMBER),
	NUMBER("SQL OPEN TIME", &gRadioSql.open, 25, 10, 10, "MS", SET_NUMBER),
	NUMBER("SQL CLOSE TIME", &gRadioSql.close, 50, 10, 10, "MS", SET_NUMBER),
	NUMBER("TONE CLOSE TIME", &gRadioSql.tone_close, 50, 10, 10, "MS", SET_NUMBER),
	NUMBER("RX AUDIO RETURN", &gRadioSql.restore, 21, 10, 0, "MS", SET_NUMBER),
	NUMBER("NOISE THRESHOLD", &gRadioSql.noise_trim, 17, 1, 8, "", SET_SIGNED),
};
_Static_assert(sizeof RX_SQL_ITEMS / sizeof RX_SQL_ITEMS[0] == M_SQL_ADV - M_SQL_PROFILE, "RX menu ids");
#undef NUMBER
#undef BUTTON
#undef CHOICES
#undef RAW

static const SetItem_t *menu_setting(int id)
{
	const SetItem_t *it;
	if (id >= M_SET0 && id < M_SETEND)
		it = &SET_ITEMS[id - M_SET0];
	else if (id >= M_MENU_VERSION && id < M_BT_LINK)
		it = &EXTRA_ITEMS[id - M_MENU_VERSION];
	else if (id == M_STAR_PRESS)
		return &STAR_PRESS_ITEM;
	else if (id == M_MW_AUTO)
		return &MW_AUTO_ITEM;
	else if (id >= M_SQL_PROFILE && id < M_SQL_ADV)
		return &RX_SQL_ITEMS[id - M_SQL_PROFILE];
	else
		return 0;
	return it->var ? it : 0;
}

static bool s_menu_hidden;               /* the hidden items are in the list */
static bool s_menu_all;                  /* show the visible rows as one numbered list */
static bool s_quick_assign;

/* Display order within each section. The item IDs remain stable for shortcuts and the settings protocol. */
#define SI(n) (M_SET0 + (n))             /* SET_ITEMS row n */
#define M_SIGNAL_RATE SI(46)
#define BT_ROW (MON_ENABLE && BT_LE_ENABLE)
static const uint8_t SEC_CH[] = {
	M_FREQ, M_STEP, M_MOD, M_BW,
	M_AB, M_MEM, M_ZONE,
	M_SHIFT, M_OFFSET, M_TXTONE, M_POWER,
	M_CHNAME, M_SCANADD, M_CHSAVE, M_CHDEL,
};
static const uint8_t SEC_RX[] = {
	M_SQL, M_RXTONE, M_SQL_PROFILE, M_SQL_CTCSS, M_SQL_NOISE, M_SQL_ADV,
	M_VOL, M_RX_LEVEL, SI(28),
};
static const uint8_t SEC_RX_ADV[] = { M_SQL_DIP, M_SQL_DIP_DB, M_SQL_TRIM, M_SQL_OPEN, M_SQL_CLOSE,
                                     M_SQL_TONE_END, M_SQL_RESTORE, M_SQL_RESET };
static const uint8_t SEC_SCAN[] = {
	M_SCAN, M_SCANMODE, M_SCANLO, M_SCANHI, M_SCANLIST, SI(38),
	M_TSCAN, M_TSCANSAVE,
	M_DW, M_DW_RESUME,
};
static const uint8_t SEC_MWATCH[] = {
	SI(44), SI(45), M_MW_FAST, SI(42), M_MW_AUTO, M_MW_RETURN, M_MW_SKIP,
};
static const uint8_t SEC_TX[] = {
	SI(2), SI(3),
	SI(31), M_MIC_COMPRESS,
	SI(9), SI(10), SI(11),
	SI(7), SI(8),
	SI(4), SI(5), SI(6),
};
static const uint8_t SEC_DISPLAY[] = {
	M_VFO_LAYOUT, SI(0), M_DAYLIGHT,
	M_SINGLE_VIEW, M_VFO_HIGHLIGHT, SI(15), SI(16), M_CHANNEL_TAGS,
	SI(40), M_SIGNAL_RATE, M_SIGNAL_STYLE, SI(32),
	M_BATT, SI(39), M_NAME,
	M_MENU_VERSION, M_MENU_TEXT,
};
static const uint8_t SEC_SYS[] = {
	SI(1), SI(43), M_TOT_SOUND,
	SI(35), SI(12),
	M_BATCAL, M_LOW_BATT_LED, M_BSAVE, M_SLEEP, SI(30), M_SLEEPNOW, SI(33), SI(41),
	SI(13), M_LOCKPTT, M_BTNMAP, M_QUICK,
	SI(34), SI(14), M_MENU_NUMBER,
	M_TASKS,
#if KEYTEST_ENABLE
	M_KEYTEST,
#endif
	M_REGION, M_TXLOCK, M_PCINST,
};
#define HIDDEN_N 3                       /* the hidden items at the end of SEC_SYS */
static const uint8_t SEC_KEYS[] = { M_EQ_PRESS, M_EQ_DBL, M_EQ_HOLD, SI(24), SI(25), SI(26), SI(27), M_STAR_PRESS };
static const uint8_t SEC_BT[] = { SI(29), M_BT_LINK, M_BT_BONDS, M_BT_PAIR, M_BLE_COMPAT };

/* APPS and BLUETOOTH: one row per app found in flash (module/loader.h); menu ids M_APP0 + n, the radio apps first,
 * then the Bluetooth ones, which have their own top-level section (Sean, 2026-11-27) */
#define M_APP0     M_COUNT

static const AppDef_t *menu_app(int id)          /* the app of a menu id, or 0 */
{
	int n = id - M_APP0, r = MODULES_Count(false);

	return n < 0 ? 0 : n < r ? MODULES_At(false, n) : MODULES_At(true, n - r);
}
typedef struct {
	const char    *name;
	const uint8_t *items;                /* the menu ids, or 0: the apps */
	uint8_t        n;
	uint8_t        bt;                   /* the apps under BLUETOOTH */
} Section_t;
/* The first page ends with ABOUT. The flat list also includes the two nested pages. */
enum { SEC_APPS, SEC_CHANNELS, SEC_SCANNING, SEC_MW, SEC_TRANSMIT, SEC_RECEIVE, SEC_LOOK, SEC_BLUETOOTH, SEC_SYSTEM,
       SEC_TOP, SEC_MAP = SEC_TOP, SEC_RX_MORE, SEC_COUNT, SEC_MENU_OPTIONS = SEC_COUNT };
static const uint8_t MENU_OPTIONS[] = { M_FIND_MENU, M_MENU_NUMBER, M_MENU_TEXT, M_MENU_VERSION, SI(14), M_HELP_KEYS };
static const Section_t SECTIONS[] = {
	[SEC_APPS]      = { "APPS",        0, 0, 0 },
	[SEC_CHANNELS]  = { "CHANNEL",     SEC_CH,      sizeof SEC_CH, 0 },
	[SEC_SCANNING]  = { "SCAN",        SEC_SCAN,    sizeof SEC_SCAN, 0 },
	[SEC_MW]        = { "MULTIWATCH",  SEC_MWATCH,  sizeof SEC_MWATCH, 0 },
	[SEC_TRANSMIT]  = { "TRANSMIT",    SEC_TX,      sizeof SEC_TX, 0 },
	[SEC_RECEIVE]   = { "RECEIVE",     SEC_RX,      sizeof SEC_RX, 0 },
	[SEC_LOOK]      = { "APPEARANCE",  SEC_DISPLAY, sizeof SEC_DISPLAY, 0 },
	[SEC_BLUETOOTH] = { "BLUETOOTH",   0, 0, 1 },
	[SEC_SYSTEM]    = { "SYSTEM",      SEC_SYS,     sizeof SEC_SYS, 0 },
	[SEC_MAP]       = { "BUTTON MAP",  SEC_KEYS,    sizeof SEC_KEYS, 0 },
	[SEC_RX_MORE]   = { "RX ADVANCED", SEC_RX_ADV,  sizeof SEC_RX_ADV, 0 },
	[SEC_MENU_OPTIONS] = { "OPTIONS", MENU_OPTIONS, sizeof MENU_OPTIONS, 0 },
};

static int8_t  s_menu_sec = -1;          /* the section open; -1 = the first page */
static uint8_t s_menu_page_sel;          /* the first page's selected row */
static struct {
	int16_t target;                    /* flat row, or section index minus SEC_TOP */
	uint8_t row, count;
	bool open;
} s_menu_find __attribute__((section(".ram2.menufind")));
static struct {
	int8_t section;
	uint8_t item;
	bool all;
} s_menu_from __attribute__((section(".ram2.menuoptions")));
static bool    s_menu_del;               /* an app is about to be deleted: MENU does it (EXIT held on it) */
static const char *s_menu_say;           /* what came of it, until the next key */
static uint8_t s_menu_num, s_menu_num_len;   /* an item number being typed */
static uint16_t s_menu_num_at __attribute__((section(".ram2.menunumber")));
static uint8_t s_quick_slot;
enum { HELP_MAP_CLOSED, HELP_MAP_LIST, HELP_MAP_DIRECT };
static struct {
	uint16_t top, rows, map_top;
	int16_t choice;                    /* pending choice when Button Map was opened from help */
	uint8_t from, map;
} s_help;

/* row r of section sec: its menu id */
static uint8_t sec_item(int sec, int r)
{
	const Section_t *t = &SECTIONS[sec];
	if (t->bt && BT_ROW) {
		if (r < (int)sizeof SEC_BT)
			return SEC_BT[r];
		r -= (int)sizeof SEC_BT;
	}
	return t->items ? t->items[r] : (uint8_t)(M_APP0 + (t->bt ? MODULES_Count(false) : 0) + r);
}

static int sec_len(int sec)
{
	if (!SECTIONS[sec].items)
		return MODULES_Count(SECTIONS[sec].bt) + (SECTIONS[sec].bt && BT_ROW ? sizeof SEC_BT : 0);
	return SECTIONS[sec].n - (sec == SEC_SYSTEM && !s_menu_hidden ? HIDDEN_N : 0);
}

static int all_before(int sec)
{
	int rows = 0;
	for (int i = 0; i < sec; i++)
		rows += sec_len(i);
	return rows;
}

static int menu_count(void)
{
	return s_menu_all ? all_before(SEC_COUNT) + 1 : s_menu_sec < 0 ? SEC_TOP + 1 + !s_quick_assign : sec_len(s_menu_sec);
}

static bool menu_global_numbers(void)
{
	return s_menu_all || (s_menu_sec >= 0 && s_menu_sec != SEC_MENU_OPTIONS && !gSq3a.menu_by_section && !s_help.map);
}

static int menu_number_count(void)
{
	return menu_global_numbers() ? all_before(SEC_COUNT) + 1 : menu_count();
}

static int menu_item_at(int row, int *section, bool flat)
{
	if (flat) {
		for (int sec = 0; sec < SEC_COUNT; sec++) {
			int n = sec_len(sec);
			if (row < n) {
				*section = sec;
				return sec_item(sec, row);
			}
			row -= n;
		}
		*section = -1;
		return M_ABOUT;
	}
	*section = s_menu_sec;
	return sec_item(s_menu_sec, row);
}

static int sec_row(int sec, int id)              /* the row of item id in sec, or 0 */
{
	for (int r = 0; r < (SECTIONS[sec].items ? SECTIONS[sec].n : sec_len(sec)); r++)
		if (sec_item(sec, r) == id)
			return r;
	return 0;
}

static int menu_row(void)
{
	int row = s_menu_sec < 0 ? 0 : sec_row(s_menu_sec, s_menu_sel);
	return s_menu_all ? row + all_before(s_menu_sec < 0 ? SEC_COUNT : s_menu_sec) : row;
}

/* an app that can be deleted is selected */
static bool menu_on_app(void)
{
	ModRow_t r;

	return s_menu_sec >= 0 && s_menu_sel >= M_APP0 && menu_app(s_menu_sel) && MODULES_RowOf(menu_app(s_menu_sel), &r);
}

static const char *menu_name(int i)
{
	if (i < M_SET0)
		return MENU_NAMES[i];
	const SetItem_t *it = menu_setting(i);
	if (it)
		return it->name;
	if (i >= M_APP0)
		return menu_app(i) ? menu_app(i)->name : "";
	switch (i) {
#if KEYTEST_ENABLE
	case M_KEYTEST: return "KEY TEST";
#endif
	case M_SLEEPNOW: return "SLEEP NOW";
	case M_ABOUT:   return "ABOUT";
	case M_FIND_MENU: return "SEARCH MENU";
	case M_HELP_KEYS: return "KEY HELP";
	case M_TASKS:   return "TASK MANAGER";
	case M_BATCAL:  return "BATTERY CAL";
	case M_SQL_ADV: return "RX ADVANCED";
	case M_SQL_RESET: return "RESET SQL PROFILE";
	case M_BTNMAP:  return "BUTTON MAP";
	case M_SCANLIST: return "SCAN LIST";
	case M_BT_PAIR:  return "BT PAIRING";
	case M_BT_LINK:  return "ACTIVE LINKS";
	case M_BT_BONDS: return "PAIRED DEVICES";
	case M_QUICK:    return "QUICK MENU";
	case M_REGION:  return "REGION";
	case M_TXLOCK:  return "TX LOCK";
	case M_PCINST:  return "PC INSTALL";
	default:        return "";
	}
}

static bool mode_save(void)
{
#if SETTINGS_ENABLE_SAVE
	uint8_t a = (uint8_t)s_vfo_mode[0], b = (uint8_t)s_vfo_mode[1];
	uint8_t r[CHANNEL_SIZE] = { 'M', a, b, (uint8_t)('M' + a + b), (uint8_t)(s_vfo_mode[0] >> 8), (uint8_t)(s_vfo_mode[1] >> 8) }, was[CHANNEL_SIZE];
	bool same = true;

	for (unsigned i = 0; i < K_LEGACY_COUNT; i++)
		r[6u + i] = (uint8_t)(s_key_act[i] + 1u);
	r[6u + K_LEGACY_COUNT] = 'K';
	r[14] = s_zone[0];
	r[15] = s_zone[1];
	r[16] = 'Z';
	for (unsigned i = 0; i < K_LEGACY_COUNT; i++)
		r[17u + i] = s_key_sub[i];       /* which of the app's shortcuts */
	r[17u + K_LEGACY_COUNT] = 'S';
	r[25] = s_active_scan ? 2u : s_one;
	r[26] = 'V';
	if (s_aprs_freq) {
		r[27] = 'F';
		for (unsigned i = 0; i < 4u; i++)
			r[28u + i] = (uint8_t)(s_aprs_freq >> (i * 8u));
	}
	EXTFLASH_Read(MODE_REC, was, sizeof was);
	for (unsigned i = 0; i < sizeof was; i++)
		same = same && was[i] == r[i];
	return gAppsFlashOk && (same || STORE_Put(MODE_REC, r) == 0);
#else
	return false;
#endif
}

uint32_t APP_AprsFrequency(void) { return s_aprs_freq; }

bool APP_SetAprsFrequency(uint32_t value)
{
	if (value != APRS_FREQ_PL_EU && value != APRS_FREQ_AUTO && !APRS_FreqManual(value))
		return false;
	if (value == s_aprs_freq)
		return true;
	if (RADIO_State() == RADIO_TX || UPD_Busy())
		return false;
	uint32_t previous = s_aprs_freq;
	s_aprs_freq = value;
	if (mode_save())
		return true;
	s_aprs_freq = previous;
	return false;
}

/* a key's action in the settings' 6 bits: + 1, or 0 (the default) when it doesn't fit; the whole byte is in MODE_REC */
static unsigned key6(uint8_t a) { return a + 1u <= 63u ? a + 1u : 0u; }

/* BUTTON MAP's keys from the record, over the 6 bits of the settings (an app over id 39). c: the 6-bit codes the settings
 * have; a key whose code isn't what the record would have written was changed since by an older system: that one wins. */
static void keys_load(const uint8_t c[])
{
	uint8_t k[K_LEGACY_COUNT + 1u];

	if (!gAppsFlashOk)
		return;
	EXTFLASH_Read(MODE_REC + 6u, k, sizeof k);
	if (k[K_LEGACY_COUNT] != 'K')
		return;
	for (unsigned i = 0; i < K_LEGACY_COUNT; i++)
		if (k[i] && k[i] != 0xFFu && k[i] - 1u <= KA_ZONE && key6((uint8_t)(k[i] - 1u)) == c[i])
			s_key_act[i] = (uint8_t)(k[i] - 1u);
	{
		uint8_t sub[K_LEGACY_COUNT + 1u];

		EXTFLASH_Read(MODE_REC + 17u, sub, sizeof sub);
		if (sub[K_LEGACY_COUNT] == 'S')
			for (unsigned i = 0; i < K_LEGACY_COUNT; i++)
				if (sub[i] <= 4u && k[i] && s_key_act[i] == (uint8_t)(k[i] - 1u))
					s_key_sub[i] = sub[i];
	}
}
/* The apps' part of the choices: each app, then its shortcuts. Walks to position want (-1: none), or to the choice
 * (action, sub) when action is not 0. Returns the position found, or -1 - how many there are. */
static int ka_walk(int want, uint8_t action, uint8_t sub, uint8_t *act_out, uint8_t *sub_out, char *label, bool lcd)
{
	const AppDef_t *a;
	int at = 0;

	for (int i = 0; (a = menu_app(M_APP0 + i)) != 0; i++) {
		char names[20];
		uint8_t id = MODULES_Id(a);
		unsigned count;

		if (id > KA_APP_MAX || signal_meter(a))
			continue;                 /* already offered as KA_SIGNAL */
		count = MODULES_Shortcuts(id, names);
		for (unsigned k = 0, p = 0; k <= count; k++, at++) {
			if (at == want || (action && action == KA_APP0 + id && sub == k)) {
				if (act_out)
					*act_out = (uint8_t)(KA_APP0 + id);
				if (sub_out)
					*sub_out = (uint8_t)k;
				if (label) {
					const char *title = lcd ? UI_AppName(a->name) : a->name;
					unsigned limit = title == a->name ? 12u : 14u;
					unsigned n = 0;

					for (; n < limit && title[n]; n++)
						label[n] = title[n];
					if (k) {
						const char *name = names + p;
						if (lcd)
							name = UI_AppShortcutName(a->name, name);
						label[n++] = ' ';
						while (n < 25u && *name)
							label[n++] = *name++;
					}
					label[n] = 0;
				}
				return at;
			}
			if (k)                               /* past the name just passed */
				while (p < sizeof names - 1u && names[p++])
					;
		}
	}
	return -1 - at;
}

static int ka_apps(void) { return -1 - ka_walk(-1, 0, 0, 0, 0, 0, false); }

static int set_count(const SetItem_t *it)
{
	return it->style == SET_KEYS ? KA_N + ka_apps() : it->count;
}


static const char *set_label(const SetItem_t *it, unsigned v, char *b, bool lcd)
{
	char *p;

	if (it->style == SET_KEYS && v >= KA_N) {
		static char label[26];

		return ka_walk(v - KA_N, 0, 0, 0, 0, label, lcd) >= 0 ? label : "";
	}
	if (it->style == SET_CHOICES || it->style == SET_KEYS)
		return it->list[v];
	if (it->style == SET_NUMBER_OFF && !v)
		return "OFF";
	if (it->style == SET_SIGNED) {
		int n = (int)v - (int)it->add;

		p = b;
		if (n)
			*p++ = n < 0 ? '-' : '+';
		p = put_num(p, (unsigned)(n < 0 ? -n : n));
		*p = 0;                          /* put_num does not end the text */
		return b;
	}
	p = put_num(b, (unsigned)(it->add + it->mul * v));
	copy_text(p, it->unit, 4);
	return b;
}

static int set_index(const SetItem_t *it)        /* -1: an app that is not in the radio (now) */
{
	if (it->var == &gSq3a.backlight_extended)
		return backlight_index();
	if (it->style == SET_KEYS) {
		if (*it->var == KA_MENU_NONE)
			return 0;                    /* explicit NONE for MENU HOLD */
		uint8_t action = signal_meter_id((uint8_t)(*it->var - KA_APP0)) ? KA_SIGNAL : *it->var;
		uint8_t sub = s_key_sub[it->var - s_key_act];
		int i = KA_N;

		while (--i >= 0 && KA_IDS[i] != action)
			;
		if (i >= 0 || *it->var < KA_APP0)
			return i;
		i = ka_walk(-1, *it->var, sub, 0, 0, 0, false);
		if (i < 0 && sub)                    /* the app is there, that shortcut of it no more */
			i = ka_walk(-1, *it->var, 0, 0, 0, 0, false);
		return i < 0 ? -1 : KA_N + i;
	}
	return *it->var < it->count ? *it->var : 0;
}

static void set_to(const SetItem_t *it, int i)
{
	if (it->style == SET_KEYS) {
		uint8_t act = KA_NONE, sub = 0;

		if (i < KA_N)
			act = KA_IDS[i];
		else
			(void)ka_walk(i - KA_N, 0, 0, &act, &sub, 0, false);
		if (it->var == &s_key_act[K_MENU] && act == KA_NONE)
			act = KA_MENU_NONE;
		*it->var = act;
		s_key_sub[it->var - s_key_act] = sub;
		return;
	}
	*it->var = (uint8_t)i;
}

static const char *set_value(const SetItem_t *it, char *b)
{
	int i = set_index(it);
	return i < 0 ? "NO SUCH APP" : set_label(it, (unsigned)i, b, false);
}

static void bt_switch(void);

static bool replace_squelch(RadioSquelch_t cfg)
{
	RadioSquelch_t old = gRadioSql;
	gRadioSql = cfg;
	if (!gAppsFlashOk || SQ3A_SaveSquelch())
		return true;
	gRadioSql = old;
	return false;
}

static bool set_setting(const SetItem_t *it, int at)
{
	unsigned rx_offset = (uintptr_t)it->var - (uintptr_t)&gRadioSql;
	if ((uintptr_t)it->var - (uintptr_t)&gRadioSql < sizeof gRadioSql) {
		RadioSquelch_t cfg = gRadioSql;
		if (*it->var == at)
			return true;
		((uint8_t *)&cfg)[rx_offset] = (uint8_t)at;
		if (it->var != &gRadioSql.custom)
			cfg.custom = 1u;
		return replace_squelch(cfg);
	}
	uint8_t was = *it->var;
	if (it->var == &gSq3a.backlight_extended) {
		/* Keep the stock byte readable by older firmware and codeplug editors. */
		gSq3a.backlight_extended = at >= (int)SQ3A_BACKLIGHT_EXT_MIN ? (uint8_t)at : 0u;
		if (gSq3a.backlight_extended != was && gAppsFlashOk && !SQ3A_Save()) {
			gSq3a.backlight_extended = was;
			return false;
		}
		if (!gSq3a.backlight_extended)
			gStock.raw[SET_BACKLIGHT] = (uint8_t)at;
		light_wake();
		return true;
	}
#if SETTINGS_ENABLE_SAVE
	uint8_t star_sub = s_key_sub[K_STAR];
#endif
	set_to(it, at);
#if SETTINGS_ENABLE_SAVE
	if (it->var == &s_key_act[K_STAR] && gAppsFlashOk &&
	    (was != *it->var || star_sub != s_key_sub[K_STAR])) {
		const uint8_t r[] = { '*', *it->var, s_key_sub[K_STAR] };
		if (STORE_PutSettings(SQ3A_STAR_PREFS_ADDR, r, sizeof r)) {
			*it->var = was;
			s_key_sub[K_STAR] = star_sub;
			return false;
		}
	}
#endif
	if ((uintptr_t)it->var - (uintptr_t)&gSq3a < sizeof gSq3a) {
		if (*it->var == was)
			return true;
		bool aux = it->var == &gSq3a.signal_style || it->var == &gSq3a.mw_auto_resume_s;
		if (gAppsFlashOk && !(aux ? SQ3A_SaveAux() : SQ3A_Save())) {
			*it->var = was;
			return false;
		}
		if (it->var == &gSq3a.dtmf_rx) {
			RADIO_SetDtmfReceive(gSq3a.dtmf_rx);
			s_dtmf_len = 0;
			s_dtmf[0] = 0;
			s_dtmf_ms = 0;
		} else if (it->var == &gSq3a.language) {
			s_key_notes.read_index = s_key_notes.write_index;
			LATEST_KEY_NOTE.visible_ms = 0;
		} else if (it->var == &gSq3a.dw_resume_s && DW_ManualActive())
			DW_ManualDelay((uint16_t)(gSq3a.dw_resume_s * 1000u));
		else if (it->var == &gSq3a.mw_return && mw_on_a() && !s_scan_paused && !s_asc.clock.held && !s_asc.reply_listen)
			mw_return_target(false);
		else if (it->var == &gSq3a.mw_fast)
			s_asc.clock.probe_quiet = false;
		else if (it->var == &gSq3a.daylight)
			APP_ThemeChanged();
		/* The editor compares its own texts, including labels changed by LANGUAGE. */
		if (s_screen != SCREEN_MENU || !s_menu_edit || !gSq3a.menu_details)
			s_redraw = true;
	}
	if (it->var == &gStock.raw[0x3A])
		VOX_Reset();
	if (it->var == &s_bt_on)
		bt_switch();
	if (it->style == SET_KEYS)
		RADIO_Monitor(false);            /* a monitor left on by the old action ends */
	return true;
}

/* SHIFT OFF can keep an offset until a direction is chosen. A memory's pending
 * value belongs only to that side and is cleared on the next channel load. */
#define OFFSET_LIMIT 10000000u           /* 100 MHz, exclusive, in 10 Hz units */
static uint32_t s_vfo_offset[2], s_mr_offset[2];
static uint32_t s_edit_offset;           /* pending MR edit, never used for PTT */
static int8_t   s_edit_shift;
static int      s_ch_pick = -1;          /* SAVE CH: the slot being chosen, 0-based */
static bool     s_ch_typed;              /* a digit was typed in SAVE CH or OFFSET since the row was opened */

static int vfo_shift(void)
{
	if (gVfo.rx_only || !gVfo.tx_freq || gVfo.tx_freq == gVfo.freq)
		return 0;
	return gVfo.tx_freq > gVfo.freq ? 1 : -1;
}

static uint32_t vfo_offset(void)
{
	int sh = vfo_shift();
	if (sh)
		return sh > 0 ? gVfo.tx_freq - gVfo.freq : gVfo.freq - gVfo.tx_freq;
	return gVfo.rx_only ? 0 : s_mr ? s_mr_offset[s_active] : s_vfo_offset[s_active];
}

static uint32_t default_offset(void)
{
	return gVfo.freq < 30000000u ? 60000u : 500000u;    /* 600 kHz on 2 m, 5 MHz on 70 cm */
}

static void shift_set(int dir, uint32_t offset)
{
	if (!offset)
		offset = default_offset();
	gVfo.rx_only = false;
	if (dir > 0)
		gVfo.tx_freq = gVfo.freq + offset;
	else if (dir < 0 && gVfo.freq > offset)
		gVfo.tx_freq = gVfo.freq - offset;
	else
		gVfo.tx_freq = 0;
}

/* Keep an imported split readable, but don't apply an out-of-range shift to a new TX. */
static bool shift_too_large(int dir, uint32_t offset)
{
	return dir && offset >= OFFSET_LIMIT && (dir != vfo_shift() || offset != vfo_offset());
}

/* MR stores an absolute TX, separate from both VFO logs. Commit once on MENU or a remote
 * setting, after checking that the channel still matches the working copy. */
static const char *channel_shift(int dir, uint32_t offset)
{
	if (gVfo.rx_only)
		return "RX ONLY";
	if ((unsigned)s_ch >= CHANNEL_COUNT)
		return "no channel there";
	if (shift_too_large(dir, offset))
		return "0 to 99 MHz";
	if (dir < 0 && offset >= gVfo.freq)
		return "outside the receiver";
	uint32_t tx = dir < 0 ? gVfo.freq - offset : dir > 0 ? gVfo.freq + offset : gVfo.freq;
	if (!FREQ_OK(tx) || tx > FREQ_SAVED_MAX)
		return "outside the receiver";
#if SETTINGS_ENABLE_SAVE
	uint32_t previous = gVfo.tx_freq ? gVfo.tx_freq : gVfo.freq;
	if (!s_xf_ok || CHANNEL_SaveTx((uint16_t)s_ch, gVfo.freq, previous, tx))
		return "the flash did not take it";
	Side_t *other = &s_side[s_active ^ 1u];
	if (other->mr && other->ch == s_ch && other->vfo.freq == gVfo.freq && !other->vfo.rx_only &&
	    other->vfo.tx_freq == previous)
		other->vfo.tx_freq = tx;
	if (s_asc.heard_number == (unsigned)s_ch + 1u && s_asc.heard.rx == gVfo.freq && s_asc.heard.tx == previous)
		s_asc.heard.tx = tx;
#endif
	s_mr_offset[s_active] = !dir && offset < OFFSET_LIMIT ? offset : 0;
	gVfo.tx_freq = tx;
	RADIO_Apply();
	return 0;
}

static bool channel_shift_edit(int id)
{
	return s_screen == SCREEN_MENU && s_mr && s_menu_edit && s_menu_sel == id;
}

/* a new RX frequency keeps the shift */
static void vfo_retune(uint32_t f)
{
	int sh = vfo_shift();
	uint32_t offset = vfo_offset();
	s_reverse[s_active].rx = 0;
	gVfo.freq = f;
	if (sh)
		shift_set(sh, offset);
	else
		gVfo.tx_freq = 0;                /* a simplex memory had TX == old RX */
}

/* CH NAME editing: the name padded to 12, the cursor, and the characters UP/DOWN step through */
static char    s_name_buf[13];
static int8_t  s_name_cur;
static TextEntry_t s_name_te;            /* the channel name being typed (ui/textentry.h) */
/* FREQUENCY typed in the menu: kHz digits so far */
static uint32_t s_freq_khz;
static uint8_t  s_freq_n;
static uint8_t  s_pref_edit;             /* adjust with the arrows, write flash once on MENU */

static bool menu_staged(int id)
{
	return id == M_DW_RESUME || id == M_MENU_VERSION || id == M_MENU_NUMBER;
}
#if SETTINGS_ENABLE_SAVE
static bool     s_scan_add_edit;
#endif
enum { BAT_CAL_FULL, BAT_CAL_MANUAL, BAT_CAL_RESET, BAT_CAL_INPUT };
#define BAT_CAL_EMPTY 0xFFFFu
static uint8_t s_bat_action;
static uint16_t s_bat_percent;

static const char *battery_cal_value(char *b)
{
	if (s_menu_edit) {
		static const char *const ACTIONS[] = { "SET CURRENT 100%", "ENTER PERCENT", "RESET SCALE" };
		if (s_bat_action != BAT_CAL_INPUT)
			return ACTIONS[s_bat_action];
		if (s_bat_percent == BAT_CAL_EMPTY)
			return "ENTER PERCENT";
		copy_text(put_num(b, s_bat_percent), "%", 2);
		return b;
	}
	if (!gSq3a.battery_ref && gSq3a.battery_full == 100u)
		return "FACTORY SCALE";
	char *p = put_num(b, gSq3a.battery_ref ? gSq3a.battery_ref : gSq3a.battery_full);
	copy_text(p, "% = ", 5);
	p = put_num(p + 4, gSq3a.battery_ref ? gSq3a.battery_ref_percent : 100u);
	copy_text(p, "%", 2);
	return b;
}

static void scan_range(uint32_t *lo, uint32_t *hi);
static void scan_range_set(bool low, uint32_t mhz);

static const char *const L_MOD[] = { "AUTO", "FM", "AM", "USB" };
static const char *const L_TSAVE[] = { "RX+TX", "RX", "TX" };
static const char *const L_SCANMODE[] = { "TIME", "CARRIER", "SEARCH" };
static const char *const L_AB[] = { "A", "B" };
static const char *const L_MEM[] = { "VFO", "CHANNELS" };
static const char *const L_BW[] = { "WIDE", "NARROW", "BROADCAST" };
static const char *const L_SHIFT[] = { "OFF", "+", "-" };
/* OFF: no transmitting on this channel or VFO (Sean: a per-channel TX inhibit); kept as stock's receive-only channel, TX
 * frequency FF FF FF FF, which CHIRP shows as duplex "off". The same as SHIFT's RX ONLY. */
static const char *const L_POWER[] = { "HIGH", "LOW", "OFF" };
static int power_index(void) { return gVfo.rx_only ? 2 : gVfo.power == POWER_LOW; }
static uint8_t tsave_index(void) { return gStock.raw[0x2B] <= 2 ? gStock.raw[0x2B] : 0; }
static uint8_t scanmode_index(void) { return gStock.raw[SET_SCAN_MODE] <= 2 ? gStock.raw[SET_SCAN_MODE] : 1; }
static uint8_t bw_index(void) { return bc_mode(&gVfo) ? 2 : gVfo.narrow ? 1 : 0; }
/* WIDE, NARROW, and BROADCAST where the FM receiver reaches (64-108 MHz) */
static uint8_t bw_count(void) { return APP_FM_ENABLE && gVfo.freq >= BCAST_MIN && gVfo.freq <= BCAST_MAX ? 3 : 2; }

static bool naming(void) { return s_menu_edit && (s_menu_sel == M_CHNAME || s_menu_sel == M_NAME); }

static const char *menu_value(int i, char *b)
{
	const SetItem_t *it = menu_setting(i);
	if (it)
		return s_menu_edit && i == s_menu_sel && menu_staged(i)
		       ? set_label(it, s_pref_edit, b, false) : set_value(it, b);
	if (i >= M_APP0)
		return menu_app(i) ? "OPEN" : "";
	switch (i) {
	case M_BATCAL:  return battery_cal_value(b);
	case M_AB:      return L_AB[s_active ? 1 : 0];
	case M_DW:      return L_WATCH[watch_mode()];
	case M_MEM:     return L_MEM[s_mr ? 1 : 0];
	case M_SCAN:    return "START";
	case M_SCANLO: case M_SCANHI: {
		uint32_t lo, hi;
		scan_range(&lo, &hi);
		copy_text(put_num(b, (unsigned)((i == M_SCANLO ? lo : hi) / 100000u)), " MHZ", 5);
		return b;
	}
	case M_TSCAN:   return "START";
	case M_TSCANSAVE: return L_TSAVE[tsave_index()];
	case M_SCANMODE: return L_SCANMODE[scanmode_index()];
	case M_SQL:     return UI_FormatDec(b, gVfo.squelch, 1);
	case M_VOL:     return UI_FormatDec(b, gVfo.volume, 2);
	case M_STEP:    return fmt_step(b, RADIO_Step());
	case M_BW:      return L_BW[bw_index()];
	case M_MOD:     return mode_name(s_mode[s_active]) ? mode_name(s_mode[s_active]) : L_MOD[gVfo.mod];
	case M_RXTONE:  return TONE_Format(b, gVfo.rx_tone);
	case M_TXTONE:  return TONE_Format(b, gVfo.tx_tone);
	case M_SHIFT: {
		int sh = channel_shift_edit(i) ? s_edit_shift : vfo_shift();
		return gVfo.rx_only ? "RX ONLY" : sh > 0 ? "+" : sh < 0 ? "-" : "OFF";
	}
	case M_OFFSET: {                     /* MHz.kHz */
		uint32_t o = channel_shift_edit(i) ? s_edit_offset : vfo_offset();
		char *p = put_num(b, (unsigned)(o / 100000u));
		o = (o / 100u) % 1000u;
		*p++ = '.';
		*p++ = (char)('0' + o / 100u);
		*p++ = (char)('0' + o / 10u % 10u);
		*p++ = (char)('0' + o % 10u);
		*p = 0;
		return b;
	}
	case M_POWER:   return L_POWER[power_index()];
#if SETTINGS_ENABLE_SAVE
	case M_CHSAVE: {
		Channel_t c;
		int n = s_menu_edit ? s_ch_pick : (s_mr ? s_ch : -1);
		char *p;
		if (n < 0)
			return s_xf_ok ? "PICK" : "NO FLASH";
		p = put_num(b, (unsigned)n + 1u);
		if (s_menu_edit) {
			*p++ = ' ';
			copy_text(p, UI_Local(CHANNEL_Load((uint16_t)n, &c) ? "USED" : "NEW"), 10);
		} else
			*p = 0;
		return b;
	}
	case M_CHDEL: {
		char *p;
		if (!s_mr || s_ch < 0)
			return "-";
		p = put_num(b, (unsigned)s_ch + 1u);
		if (s_menu_edit) {
			*p++ = ' ';
			copy_text(p, UI_Local("SURE?"), 10);
		} else
			*p = 0;
		return b;
	}
	case M_SCANADD: {
		Channel_t c;
		if (s_menu_edit && s_menu_sel == i)
			return s_scan_add_edit ? "ON" : "OFF";
		if (!s_mr || s_ch < 0 || !CHANNEL_Load((uint16_t)s_ch, &c))
			return "-";
		return c.scan ? "ON" : "OFF";
	}
#else
	case M_CHSAVE: case M_CHDEL: case M_SCANADD: return "NO SAVE";
#endif
	case M_SLEEPNOW: case M_BTNMAP: case M_SCANLIST: case M_BT_PAIR: case M_BT_LINK: case M_BT_BONDS:
	case M_QUICK: case M_SQL_ADV: return "PRESS MENU";
	case M_SQL_RESET: return s_menu_edit ? "MENU YES  EXIT NO" : "PRESS MENU";
	case M_NAME:
		return s_menu_edit ? s_name_buf : gRadioName;
	case M_ZONE:
		if (!s_zones)
			return "NO ZONES";
		if (!s_mr)
			return "VFO: NONE";
		if (!zone_of(s_active))
			return "ALL";
		return s_zone_name[zone_of(s_active) - 1u];
	case M_CHNAME:
		if (s_menu_edit)
			return s_name_buf;
		if (!s_mr || s_ch < 0)
			return "VFO: NONE";
		return s_ch_name[0] ? s_ch_name : "NO NAME";
	case M_FREQ:
		if (s_menu_edit && s_freq_n) {       /* "145.5__" while typing */
			uint32_t v = s_freq_khz;
			for (int k = 0; k < 7; k++)
				b[k] = k == 3 ? '.' : '_';
			b[7] = 0;
			for (int k = s_freq_n - 1; k >= 0; k--) {   /* the digits typed, from the last one back */
				b[k < 3 ? k : k + 1] = (char)('0' + v % 10u);
				v /= 10u;
			}
			return b;
		}
		return UI_FormatFreq(b, gVfo.freq);
	case M_ABOUT:   return VERSION_Label();
	case M_FIND_MENU: case M_HELP_KEYS: return "MENU: OPEN";
	case M_REGION:  return TXLOCK_RegionName(TXLOCK_Region());
	case M_TXLOCK:  return TXLOCK_ModeName(TXLOCK_Mode(), TXLOCK_Region());
	case M_PCINST:  return gUpdAuto >= 2u ? "APPS+SYS" : gUpdAuto ? "APPS" : "ASK";
	default:        return "";
	}
}

static void channel_show(int n);

#if SETTINGS_ENABLE_SAVE
/* the working VFO as a channel record (the name kept when the slot had one) */
static int channel_write(int n)
{
	Channel_t c, old;
	bool had = CHANNEL_Load((uint16_t)n, &old);

	if (gVfo.freq > FREQ_SAVED_MAX || (!gVfo.rx_only && gVfo.tx_freq > FREQ_SAVED_MAX))
		return -1;
	for (int i = 0; i < 13; i++)
		c.name[i] = had ? old.name[i] : 0;
	c.rx = gVfo.freq;
	c.tx = gVfo.rx_only ? 0 : gVfo.tx_freq ? gVfo.tx_freq : gVfo.freq;
	c.rx_tone = gVfo.rx_tone;
	c.tx_tone = gVfo.tx_tone;
	c.low_power = gVfo.power == POWER_LOW;
	c.narrow = gVfo.narrow;
	c.scan = had ? old.scan : true;
	c.ptt_id = gVfo.ptt_id;
	c.has_ext = true;                    /* the channel's own modulation, mode, step and squelch */
	c.mode = (uint8_t)s_mode[s_active];
	c.mode_idx = (uint8_t)(s_mode[s_active] >> 8);
	c.mod = (uint8_t)gVfo.mod;
	c.step = gVfo.step;
	c.squelch = gVfo.squelch;
	return CHANNEL_Save((uint16_t)n, &c);
}

/* In channel mode, squelch, step and modulation changed: into the channel shown, right away, so they are that channel's and
 * not the side's (a channel saved before 1.0.14, or by CHIRP, gets them the first time). Sean, 2026-12-03: "squelch is
 * following the vfo and not the channel". */
static void channel_keep_as(bool power)
{
#if SETTINGS_ENABLE_SAVE
	Channel_t c;

	if (!s_mr || s_ch < 0 || !CHANNEL_Load((uint16_t)s_ch, &c))
		return;
	if (power) {                         /* POWER: HIGH, LOW or OFF (receive only: tx 0; back on, it transmits on rx) */
		c.low_power = gVfo.power == POWER_LOW;
		if (gVfo.rx_only)
			c.tx = 0;
		else if (!c.tx)
			c.tx = gVfo.tx_freq ? gVfo.tx_freq : gVfo.freq;
	}
	c.has_ext = true;
	c.mode = (uint8_t)s_mode[s_active];
	c.mode_idx = (uint8_t)(s_mode[s_active] >> 8);
	c.mod = (uint8_t)gVfo.mod;
	c.step = gVfo.step;
	c.squelch = gVfo.squelch;
	(void)CHANNEL_Save((uint16_t)s_ch, &c);
#else
	(void)power;
#endif
}

static void channel_keep(void) { channel_keep_as(false); }

/* a name typed: the channel's or the radio's. 0: kept */
static const char *put_name(int id, const char *v)
{
	Channel_t c;
	int n = 0;

	for (; v[n]; n++)
		if (n >= 12 || v[n] < 32 || v[n] > 126)
			return "12 letters at most";
	while (n && v[n - 1] == ' ')
		n--;
	if (id == M_NAME)
		return NAME_Set(v) ? "the flash did not take it" : 0;
	if (!CHANNEL_Load((uint16_t)s_ch, &c))
		return "no channel there";
	for (int j = 0; j < 13; j++)
		s_ch_name[j] = c.name[j] = j < n ? v[j] : 0;
	return CHANNEL_Save((uint16_t)s_ch, &c) ? "the flash did not take it" : 0;
}

static int first_free_channel(void)
{
	Channel_t c;
	for (int n = 0; n < (int)CHANNEL_COUNT; n++)
		if (!CHANNEL_Load((uint16_t)n, &c))
			return n;
	return 0;
}
#endif

static unsigned watch_mode(void) { return s_active_scan ? 3u : gStock.raw[SET_DUAL_WATCH] ? 2u : s_one ? 0u : 1u; }

static __attribute__((noinline)) void watch_note(void)
{
	if (!s_active_scan)
		key_note(L_WATCH[watch_mode()]);
}

static void watch_set(unsigned mode)
{
	bool to_a = mode == 3u || (s_active_scan && mode < 2u);
	dw_end();
	if (DW_ManualActive())
		DW_ManualDelay(0);
	gStock.raw[SET_DUAL_WATCH] = mode == 2u;
	s_one = mode == 0u;
	s_active_scan = mode == 3u;
	s_mw_notice_ms = s_active_scan ? KEY_NOTE_MS : 0;
	s_scan_paused = false;
	s_asc.resume_ms = 0;
	s_asc.map_ready = s_asc.running = false;
	s_asc.clock = (ActiveScanClock_t){ 0 };
	if (to_a && s_active)
		side_switch();
	if (s_active_scan)
		mw_return_target(true);
	mode_save();
	s_redraw = true;
}

/* A selected channel zone, z (0 is all channels): the selected side, and its channel when that
 * channel is not in the zone. */
static void zone_apply(unsigned z)
{
	s_zone[s_active] = (uint8_t)z;
	if (z && !ZONES_Has(z - 1u, (unsigned)s_ch))
		channel_show(ZONES_Next(z - 1u, s_ch, +1));
}

static __attribute__((noinline)) void menu_change(int i, int dir)
{
#if SETTINGS_ENABLE_SAVE
	if (i == M_SCANADD) {
		s_scan_add_edit = !s_scan_add_edit;
		return;
	}
#endif
	if (i == M_BATCAL) {
		if (s_bat_action != BAT_CAL_INPUT)
			s_bat_action = (uint8_t)((s_bat_action + BAT_CAL_INPUT + dir) % BAT_CAL_INPUT);
		return;
	}
	const SetItem_t *it = menu_setting(i);
	if (it) {
		bool preview = s_menu_edit && menu_staged(i);
		int n = set_count(it), at = preview ? s_pref_edit : set_index(it);
		int next = ((at < 0 ? 0 : at) + n + (dir ? dir : 1)) % n;
		if (preview)
			s_pref_edit = (uint8_t)next;
		else if (!set_setting(it, next))
			s_menu_say = "SAVE FAILED";
		return;
	}
	switch (i) {
	case M_ZONE: {                       /* the next zone that has a channel, and all of them */
		unsigned z = zone_of(s_active);
		if (!s_zones || !s_mr) {
			RADIO_Beep(400, 120);
			return;
		}
		do
			z = (z + s_zones + 1u + (dir < 0 ? -1 : 1)) % (s_zones + 1u);
		while (z && ZONES_Next(z - 1u, -1, +1) < 0);
		zone_apply(z);
		return;
	}
	case M_NAME: case M_CHNAME:          /* the last character, through what a name may have (ui/textentry.c) */
		TEXT_Key(&s_name_te, dir > 0 ? KEY_UP : KEY_DOWN, SYSTEM_Ms());
		s_name_cur = (int8_t)(s_name_te.len < 12 ? s_name_te.len : 11);
		return;
	case M_FREQ: {                       /* one step, on the step grid */
		uint32_t st = RADIO_Step(), f = gVfo.freq - gVfo.freq % st;
		f = dir > 0 ? f + st : f - st;
		s_freq_n = 0;
		if (f >= FREQ_MIN && f <= FREQ_MAX)
			vfo_retune(f);
		break;
	}
	case M_REGION:                       /* fixed by the build: no change */
		if (TXLOCK_RegionFixed())
			RADIO_Beep(400, 120);
		else
			TXLOCK_Set(TXLOCK_Mode(), (Region_t)((TXLOCK_Region() + REGION_COUNT + dir) % REGION_COUNT));
		return;
	case M_TXLOCK: {                     /* the next mode this build and region have */
		int m = TXLOCK_Mode();
		do
			m = (m + TXL_COUNT + (dir ? dir : 1)) % TXL_COUNT;
		while (!TXLOCK_Available((TxLock_t)m, TXLOCK_Region()));
		TXLOCK_Set((TxLock_t)m, TXLOCK_Region());
		return;
	}
	case M_PCINST:
		if (KEYBOARD_Poll() == KEY_INVALID)      /* a key pressed over the link does not count */
			RADIO_Beep(400, 120);
		else
			gUpdAuto = (uint8_t)((gUpdAuto + (dir < 0 ? 2u : 1u)) % 3u);
		return;
	case M_MEM: {
		static int16_t ch_last[2] = { -1, -1 };   /* the channel each side was on before VFO mode (1.0.20: always 1) */
		if (!s_mr) {
			s_vfo_keep[s_active] = gVfo;
			s_vfo_kept[s_active] = true;
		} else
			ch_last[s_active] = (int16_t)s_ch;
		s_mr = s_xf_ok && !s_mr;
		if (s_mr) {
			int c = s_ch >= 0 ? s_ch : ch_last[s_active];
			int found = ch_next(c < 0 ? -1 : c - 1, +1);
			s_mr = found >= 0;
			channel_show(found);
		}
		else if (s_vfo_kept[s_active]) {     /* where the VFO was, not the channel's frequency */
			uint8_t volume = gVfo.volume;
			gVfo = s_vfo_keep[s_active];
			gVfo.volume = volume;
			s_mode[s_active] = s_vfo_mode[s_active];
			s_ch = -1;
			s_ch_name[0] = 0;
		} else {
			gVfo.tx_freq = 0;
			gVfo.rx_only = false;
		}
		break;
	}
	case M_AB:
		side_switch();
		if (dual_watch() && gSq3a.dw_resume_s)
			DW_ManualDelay((uint16_t)(gSq3a.dw_resume_s * 1000u));
		else
			DW_ManualDelay(0);
		if (s_active_scan) {
			s_asc.clock = (ActiveScanClock_t){ 0 };
			s_asc.running = s_asc.map_ready = false;
			s_asc.resume_ms = 0;
			if (!s_active)
				mw_return_target(true);
		}
		return;
	case M_DW: {
		unsigned m = (watch_mode() + WATCH_COUNT + (unsigned)(dir ? dir : 1)) % WATCH_COUNT;
		watch_set(m);
		break;
	}
	case M_TSCANSAVE:
		gStock.raw[0x2B] = (uint8_t)((tsave_index() + 3 + dir) % 3);
		break;
	case M_SCANLO: case M_SCANHI: {      /* 1 MHz a step */
		uint32_t lo, hi;
		scan_range(&lo, &hi);
		scan_range_set(i == M_SCANLO, (i == M_SCANLO ? lo : hi) / 100000u + (uint32_t)dir);
		return;
	}
	case M_SCANMODE:
		gStock.raw[SET_SCAN_MODE] = (uint8_t)((scanmode_index() + 3 + dir) % 3);
		break;
	case M_SQL:   gVfo.squelch = (uint8_t)((gVfo.squelch + 10 + dir) % 10); channel_keep(); break;
	case M_VOL:   gVfo.volume = (uint8_t)((gVfo.volume + 16 + dir) % 16); break;
	case M_STEP:  gVfo.step = (uint8_t)((gVfo.step + RADIO_StepCount + dir) % RADIO_StepCount); channel_keep(); break;
	case M_BW: {
		int n = bw_count();
		int i = bw_index();
		i = (i + n + dir) % n;
		gVfo.wfm = i == 2;
		if (i < 2)
			gVfo.narrow = i == 1;
		break;
	}
	case M_MOD: {                        /* AUTO, FM, AM, USB, then the modes of apps */
		int n = 4 + mode_count(), k = mode_index(s_mode[s_active]);
		uint16_t m;
		k = ((k >= 0 ? 4 + k : (int)gVfo.mod) + n + dir) % n;
		if (k < 4) {
			gVfo.mod = (Modulation_t)k;
			s_mode[s_active] = 0;
		} else if ((m = mode_at(k - 4, 0)) != 0) {
			gVfo.mod = MOD_FM;
			s_mode[s_active] = m;
		}
		if (!s_mr) {
			s_vfo_mode[s_active] = s_mode[s_active];
			mode_save();
		} else
			channel_keep();
		break;
	}
	case M_RXTONE: gVfo.rx_tone = TONE_Step(gVfo.rx_tone, dir); break;
	case M_TXTONE: gVfo.tx_tone = TONE_Step(gVfo.tx_tone, dir); break;
	case M_SHIFT: {                      /* OFF, +, - */
		int sh = channel_shift_edit(i) ? s_edit_shift : vfo_shift();
		int next = dir > 0 ? (sh == 0 ? 1 : sh == 1 ? -1 : 0) : (sh == 0 ? -1 : sh == -1 ? 1 : 0);
		if (channel_shift_edit(i)) {
			s_edit_shift = (int8_t)next;
			if (next && !s_edit_offset)
				s_edit_offset = default_offset();
			return;
		}
		uint32_t offset = vfo_offset();
		s_vfo_offset[s_active] = offset < OFFSET_LIMIT ? offset : 0;
		gVfo.rx_only = false;
		if (next)
			shift_set(next, s_vfo_offset[s_active]);
		else
			gVfo.tx_freq = 0;
		break;
	}
	case M_OFFSET: {                     /* 100 kHz a step */
		uint32_t o = channel_shift_edit(i) ? s_edit_offset : vfo_offset();
		if (dir > 0 && o < OFFSET_LIMIT - 10000u)
			o += 10000u;
		else if (dir < 0)
			o = o > 10000u ? o - 10000u : 0;
		if (channel_shift_edit(i)) {
			s_edit_offset = o;
			return;
		}
		int sh = vfo_shift();
		s_vfo_offset[s_active] = o < OFFSET_LIMIT ? o : 0;
		if (sh)
			shift_set(sh, o);
		break;
	}
	case M_POWER:
		if (!dir)                        /* the POWER key: HIGH / LOW only */
			gVfo.power = gVfo.power == POWER_LOW ? POWER_HIGH : POWER_LOW;
		else {
			int k = (power_index() + (dir < 0 ? 2 : 1)) % 3;
			gVfo.rx_only = k == 2;
			if (k < 2)
				gVfo.power = k ? POWER_LOW : POWER_HIGH;
		}
		channel_keep_as(true);           /* the channel's own (Sean, 2026-12-03: OFF was gone after leaving it) */
		break;
#if SETTINGS_ENABLE_SAVE
	case M_CHSAVE:
		if (s_ch_pick < 0)
			s_ch_pick = 0;
		s_ch_pick = (s_ch_pick + (int)CHANNEL_COUNT + dir) % (int)CHANNEL_COUNT;
		return;
#endif
	default: break;
	}
	RADIO_Apply();
}

#include "ui/menu_help.inc"

static const char *menu_description(unsigned id, char *description)
{
	if (id == M_BATCAL && s_bat_action == BAT_CAL_INPUT)
		return UI_Local("TYPE 0-100%. * DELETES A DIGIT.");
	if (id == M_DW)
		id = HELP_WATCH_0 + watch_mode();
	else if (id == M_SCANMODE)
		id = HELP_SCAN_0 + scanmode_index();
	else if (id == M_BSAVE)
		id = HELP_SAVE_0 + (s_bsave < 4u ? s_bsave : 0u);
	else if (id == M_BT_LINK)
		return UI_Local("SHOWS THE CURRENT BLE LINK.");
	else if (id == M_BT_BONDS)
		return UI_Local("SHOWS BONDS SEEN BY THE RADIO.");
	return menu_help_item(id, description);
}

#define MENU_SCROLL_MS 250u

static const char *menu_label(int id)
{
	return id >= M_APP0 && menu_app(id) != &APP_SIGNAL_VIEW ? UI_AppName(menu_name(id)) : UI_Local(menu_name(id));
}

static bool menu_match(const char *label, const char *query)
{
	for (; *label; label++) {
		const unsigned char *p = (const unsigned char *)label;
		const char *q = query;
		for (; *q && *p; p++, q++) {
			unsigned c = *p;
			/* The LCD's Polish glyphs are stored in the order defined in ui/lang.h. */
			if (c >= 0x80 && c <= 0x88)
				c = (unsigned char)"ACELNOSZZ"[c - 0x80];
			else if (c >= 'a' && c <= 'z')
				c -= 'a' - 'A';
			if (c != (unsigned char)*q)
				break;
		}
		if (!*q)
			return true;
	}
	return false;
}

static void draw_menu_find(void)
{
	char query[13];
	TEXT_Line(&s_name_te, query, sizeof query - 1);
	UiMenu_t m = { .title = UI_Local("FIND"), .value = query, .cursor = -1,
	               .sel = s_menu_find.row, .top = UI_MenuTop(s_menu_find.row) };
	copy_text(m.corner, TEXT_ModeName(&s_name_te), sizeof m.corner);
	if (s_name_te.len) {
		int end = all_before(SEC_COUNT);
		for (int r = -SEC_TOP; r <= end; r++) {
			int sec;
			const char *name = r < 0 ? UI_Local(SECTIONS[SEC_TOP + r].name)
			                        : menu_label(menu_item_at(r, &sec, true));
			if (!menu_match(name, s_name_buf))
				continue;
			if (m.count == m.sel)
				s_menu_find.target = (int16_t)r;
			if (m.count >= m.top && m.count - m.top < UI_MENU_ROWS)
				m.name[m.count - m.top] = name;
			m.count++;
		}
	}
	s_menu_find.count = m.count;
	m.note = UI_Local(m.count ? "MENU: OPEN" : s_name_te.len ? "NO MATCHES" : "TYPE A NAME");
	UI_MenuDraw(&m, s_redraw);
}

static __attribute__((noinline)) void draw_menu(void)
{
	if (s_menu_find.open) {
		draw_menu_find();
		return;
	}
	UiMenu_t m = { 0 };
	char b[14];
	char ver[12];
	char description[MENU_HELP_BUFFER];
	char section_counts[UI_MENU_ROWS][4]; /* the visible sections' counts */
	char *p;

	m.edit = s_menu_edit != 0;
	m.root = s_menu_sec < 0 && !s_menu_all && !s_quick_assign;
	m.submenu = s_menu_sec >= 0 && !s_menu_all && !s_quick_assign && !s_help.map;
	bool large = gSq3a.menu_large && !m.root;
	unsigned rows = UI_MenuRows(&m, large);
	uint8_t scroll_step = large && s_menu_ms >= 3u * MENU_SCROLL_MS ? (uint8_t)(s_menu_ms / MENU_SCROLL_MS - 2u) : 0;
	m.saved = !m.edit && !s_menu_say && s_saved_ms;
	m.note = 0;
	m.warn = false;
	m.cursor = -1;
	m.corner_warn = s_menu_num_len != 0;
	m.count = (uint8_t)menu_count();
	m.number_count = (uint8_t)menu_number_count();
	uint8_t number_base = menu_global_numbers() && !s_menu_all ? (uint8_t)all_before(s_menu_sec) : 0;
	if (s_menu_sec < 0 && !s_menu_all) { /* the first page: the sections, then ABOUT */
		m.title = m.root ? UI_Local("[-] HELP") : UI_Local("SET SHORTCUT");
		m.sel = s_menu_page_sel;
		m.top = m.sel < rows ? 0 : (uint8_t)(m.sel + 1u - rows);
		for (unsigned r = 0; r < rows && m.top + r < m.count; r++) {
			int i = m.top + r;
			m.name[r] = UI_Local(i < SEC_TOP ? SECTIONS[i].name : i == SEC_TOP ? "ABOUT" : "SEARCH MENU");
			m.num[r] = (uint8_t)(i + 1);
			if (!m.root && i < SEC_TOP) {
				*put_num(section_counts[r], (unsigned)sec_len(i)) = 0;
				m.right[r] = section_counts[r];
			}
		}
		if (s_menu_say)
			m.value = UI_Local(s_menu_say);
		else if (m.root)
			m.value = "";
		else if (m.sel != SEC_TOP)
			m.value = UI_Local("MENU: OPEN");
		else
			m.value = VERSION_Label();
		m.note = m.root ? 0 : UI_Local("A/B: ALL ITEMS");
	} else {
		int section;
		m.title = UI_Local(s_menu_all ? "ALL ITEMS" : SECTIONS[s_menu_sec].name);
		m.sel = (uint8_t)menu_row();
		m.top = m.sel < rows ? 0 : (uint8_t)(m.sel + 1u - rows);
		for (unsigned r = 0; r < rows && m.top + r < m.count; r++) {
			int id = menu_item_at(m.top + r, &section, s_menu_all);
			m.name[r] = menu_label(id);
			m.num[r] = (uint8_t)(number_base + m.top + r + 1);
			m.hidden[r] = id == M_REGION || id == M_TXLOCK || id == M_PCINST;
		}
		const SetItem_t *button = s_menu_sec == SEC_MAP ? menu_setting(s_menu_sel) : 0;
		bool help_edit = button && s_help.map && s_menu_edit;
		int button_choice = button ? (help_edit ? s_help.choice : set_index(button)) : 0;
		if (button)
			m.value = button_choice < 0 ? "NO SUCH APP" : set_label(button, (unsigned)button_choice, b, true);
		else
			m.value = menu_value(s_menu_sel, b);
		if (s_menu_sel == M_BATCAL)
			m.note = UI_Local(s_menu_edit ? "MENU: SAVE" : "PRESS MENU");
#if SETTINGS_ENABLE_SAVE
		if (s_mr && s_menu_edit && (s_menu_sel == M_SHIFT || s_menu_sel == M_OFFSET))
			m.note = UI_Local("MENU: SAVE");
#endif
		if (s_menu_sel == M_SCAN && mw_on_a() && !s_scan_paused)
			m.value = "STOP";
		if (s_menu_sel != M_NAME && (s_menu_sel != M_CHNAME || !s_mr || !s_ch_name[0]) &&
		    (s_menu_sel != M_ZONE || !s_mr || !zone_of(s_active)) &&
		    (s_menu_sel != M_MOD || !s_mode[s_active]) &&
		    (!button || button_choice < KA_N))
			m.value = UI_Local(m.value);
		if (s_menu_sel >= M_APP0 && menu_app(s_menu_sel)) {   /* the version, small */
			ModRow_t r;
			bool mod = MODULES_RowOf(menu_app(s_menu_sel), &r);
			if (mod && r.ver) {
				copy_text(ver, "V", 2);
				p = put_num(ver + 1, r.ver >> 8);
				*p++ = '.';
				*put_num(p, r.ver & 255u) = 0;
				m.note = ver;
			} else if (!mod)
				m.note = VERSION_Label();
		}
		if (s_menu_del) {
			m.value = UI_Local("DELETE?");
			m.note = UI_Local("MENU YES   EXIT NO");
			m.warn = true;
		} else if (s_menu_say) {
			m.value = UI_Local(s_menu_say);
			m.note = 0;
			m.warn |= s_menu_sel == M_BATCAL && s_menu_edit;
		}
		if (gSq3a.menu_details && s_menu_edit && s_menu_sel < M_APP0) {
			m.detail_title = UI_Local(menu_name(s_menu_sel));
			m.description = menu_description(s_menu_sel, description);
			m.detail_keys = UI_Local("MENU OK  EXIT BACK");
			m.warn |= s_menu_sel == M_CHDEL;
		}
		if (naming())
			m.cursor = s_name_cur;
		if (naming() && !s_menu_num_len) {   /* ABC or 123 in the corner */
			const char *q = TEXT_ModeName(&s_name_te);
			p = m.corner;
			while (*q)
				*p++ = *q++;
			*p = 0;
			m.corner_warn = true;
			UI_MenuDrawText(&m, s_redraw, large, scroll_step);
			return;
		}
		m.corner_warn |= s_menu_sel == M_REGION || s_menu_sel == M_TXLOCK || s_menu_sel == M_PCINST;
	}
	if (s_menu_all && !s_menu_edit && !m.note)
		m.note = UI_Local("A/B: SECTIONS");
	if (s_quick_assign) {
		if (s_menu_say) {
			m.value = UI_Local(s_menu_say);
			m.note = 0;
			m.warn = true;
		} else
			m.note = UI_Local(!s_menu_all && s_menu_sec < 0 && m.sel < SEC_TOP ? "SELECT ITEM" : "MENU: ASSIGN");
	}
	if (s_menu_num_len) {                /* keep a leading zero while the next digit is pending */
		UI_FormatDec(m.corner, s_menu_num, s_menu_num_len);
		m.corner[s_menu_num_len] = '_';
		m.corner[s_menu_num_len + 1u] = 0;
	} else if (m.root)
		copy_text(m.corner, VERSION_Label(), sizeof m.corner);
	else if (!s_quick_assign || s_menu_sec >= 0) {
		uint8_t digits = UI_MenuDigits(m.number_count);
		UI_FormatDec(m.corner, m.count ? number_base + m.sel + 1u : 0u, digits);
		m.corner[digits] = '/';
		UI_FormatDec(m.corner + digits + 1u, m.number_count, digits);
	}
	UI_MenuDrawText(&m, s_redraw, large, scroll_step);
}

/* A key wants the menu drawn now. If a whole screen is due anyway (s_redraw), it is left to the main loop, which draws it
 * once at the end of the tick. Before, a page change was drawn here and then again there, both times whole, and the
 * screen flickered (2026-12-05). */
static void menu_show(void)
{
	if (!s_redraw)
		draw_menu();
}
/* ------------------------------------------------------------------------------------------- keys */
static void app_text_scope(const AppDef_t *a)
{
	const ModHead_t *h = a ? MODULES_HeadOf(a) : 0;
	UI_AppTextScope(a ? a->name : 0, (uintptr_t)h, h ? h->size : 0);
}

static void go(Screen_t s)
{
	if (s_awake_outputs && s != SCREEN_MAIN)
		standby_lights(false);
	if (mw_on_a() && s != SCREEN_MAIN && !(s == SCREEN_APP && signal_holds_other())) {
		dw_end();
		s_asc.running = s_asc.map_ready = false;
	}
	if (s_menu_find.open && s != SCREEN_MENU) {
		s_menu_find.open = false;
		TEXT_End();
	}
	if (s == SCREEN_MAIN) {
		if (naming())
			s_menu_edit = 0;             /* a name being typed is dropped */
		TEXT_End();
		s_menu_hidden = false;           /* the hidden items go with the menu */
		s_menu_all = false;
		s_menu_sec = -1;                 /* the menu opens at its first page */
		s_menu_num_len = 0;
	}
	s_menu_del = false;
	s_menu_say = 0;
	if (s != SCREEN_MENU && s != SCREEN_HELP) {
		s_quick_assign = false;
		s_help.map = HELP_MAP_CLOSED;
	}
	if (s == SCREEN_ABOUT && (s_screen == SCREEN_MENU || s_screen == SCREEN_QUICK))
		s_about_page = ABOUT_RADIO;
	s_screen = s;
	app_text_scope(s == SCREEN_APP ? s_app : 0);
	s_redraw = true;
}

static void freq_step(int dir)
{
	uint32_t st = RADIO_Step();
	uint32_t f = gVfo.freq - gVfo.freq % st;

	if (dir > 0)
		f += st;
	else if (f == gVfo.freq)
		f -= st;
	if (f > FREQ_GAP_LO && f < FREQ_GAP_HI)
		f = dir > 0 ? FREQ_GAP_HI : FREQ_GAP_LO;
	if (f < FREQ_MIN || f > FREQ_MAX) {
		RADIO_Beep(400, 80);
		return;
	}
	vfo_retune(f);
	RADIO_Apply();
}

/* Copy a memory channel to a VFO. The receiver and the selected side are still untouched. */
static void channel_vfo(Vfo_t *v, const Channel_t *ch)
{
	v->freq = ch->rx;
	v->tx_freq = ch->tx;
	v->rx_only = ch->tx == 0;
	v->rx_tone = ch->rx_tone;
	v->tx_tone = ch->tx_tone;
	v->power = ch->low_power ? POWER_LOW : POWER_HIGH;
	v->ptt_id = ch->ptt_id;
	v->narrow = ch->narrow;
	v->wfm = false;
	v->mod = ch->has_ext ? (Modulation_t)ch->mod : MOD_AUTO;
	if (ch->has_ext && ch->step < RADIO_StepCount)
		v->step = ch->step;
	if (ch->has_ext && ch->squelch <= 9u)
		v->squelch = ch->squelch;
}

/* Apply a loaded memory to the selected side, without tuning the receiver yet. */
static void channel_select(int n, const Channel_t *ch)
{
	s_reverse[s_active].rx = 0;
	s_ch = n;
	s_mr_offset[s_active] = 0;
	for (int i = 0; i < 13; i++)
		s_ch_name[i] = ch->name[i];
	channel_vfo(&gVfo, ch);
	s_mode[s_active] = (uint16_t)(ch->mode | (ch->mode ? ch->mode_idx : 0u) << 8);
}

static bool channel_set(int n)
{
	Channel_t ch;

	if (n < 0 || !CHANNEL_Load((uint16_t)n, &ch)) {
		RADIO_Beep(400, 120);
		return false;
	}
	channel_select(n, &ch);
	return true;
}

static void channel_show(int n)
{
	if (channel_set(n))
		RADIO_Apply();
}

/* app/memory.h: an app's writes to the memory channels. The channel on the screen follows. */
static bool memory_put(uint16_t n, const Channel_t *ch)
{
#if SETTINGS_ENABLE_SAVE
	if (!s_xf_ok || n >= CHANNEL_COUNT || PROGRAM_Busy() || RADIO_State() == RADIO_TX)
		return false;
	if (ch) {
		if (!FREQ_OK(ch->rx) || ch->rx > FREQ_SAVED_MAX || (ch->tx && (!FREQ_OK(ch->tx) || ch->tx > FREQ_SAVED_MAX)))
			return false;
		if (CHANNEL_Save(n, ch) != 0)
			return false;
	} else if (CHANNEL_Delete(n) != 0) {
		return false;
	}
	if (s_mr && s_ch == (int)n) {
		int next = ch ? (int)n : CHANNEL_Next(s_ch, +1);

		if (next >= 0) {
			channel_show(next);
		} else {                           /* no channel left: back to VFO */
			s_mr = false;
			s_ch = -1;
			gVfo.tx_freq = 0;
			gVfo.rx_only = false;
			RADIO_Apply();
		}
	}
	return true;
#else
	(void)n;
	(void)ch;
	return false;
#endif
}

bool APP_MemorySave(uint16_t n, const Channel_t *ch) { return ch && memory_put(n, ch); }
bool APP_MemoryRemove(uint16_t n) { return memory_put(n, 0); }

#if SETTINGS_ENABLE_SAVE
static void save_soon(void);
#endif

/* The catalogue never overwrites a memory, including a record the decoder does not recognise. */
static RepeaterStore_t repeater_save_free(uint16_t slot, const Channel_t *preset)
{
	uint8_t first = 0;

	if (!s_app || !s_xf_ok || slot >= CHANNEL_COUNT || UPD_Busy() || PROGRAM_Busy())
		return REPEATER_STORE_FAILED;
	EXTFLASH_Read((uint32_t)slot * CHANNEL_SIZE, &first, 1);
	if (first != 0xFFu)
		return REPEATER_OCCUPIED;
	if (!APP_MemorySave(slot, preset))
		return REPEATER_STORE_FAILED;
	s_asc.map_ready = false;
	return REPEATER_STORED;
}

static bool repeater_preview;
static bool repeater_preview_start(uint32_t freq, bool scan)
{
	if (!freq) {
		if (repeater_preview)
			RADIO_ProbeEnd();
		repeater_preview = false;
		return true;
	}
	if (!s_app || s_screen != SCREEN_APP || UPD_Busy() || PROGRAM_Busy())
		return false;
	if (!RADIO_ProbePreview(freq, scan))
		return false;
	repeater_preview = true;
	return true;
}

static bool repeater_listen(uint32_t freq) { return repeater_preview_start(freq, false); }
static bool repeater_seek(uint32_t freq) { return repeater_preview_start(freq, true); }

static bool repeater_assign(unsigned side, const Channel_t *preset)
{
	if (!s_app || side >= 2u || !preset || !FREQ_OK(preset->rx) || !FREQ_OK(preset->tx) ||
	    preset->rx > FREQ_SAVED_MAX || preset->tx > FREQ_SAVED_MAX ||
	    RADIO_State() == RADIO_TX || UPD_Busy() || PROGRAM_Busy())
		return false;
	uint32_t offset = preset->tx > preset->rx ? preset->tx - preset->rx : preset->rx - preset->tx;
	if (offset >= OFFSET_LIMIT)
		return false;                     /* use a memory for splits that the VFO log cannot store */
	repeater_listen(0);
	dw_end();
	side_save();
	Side_t *to = &s_side[side];
	channel_vfo(&to->vfo, preset);
	to->mr = false;
	to->ch = -1;
	to->name[0] = 0;
	s_vfo_kept[side] = false;
	s_vfo_offset[side] = offset;
	s_mode[side] = 0;
	s_asc.map_ready = false;
	side_load((uint8_t)side);
#if SETTINGS_ENABLE_SAVE
	save_soon();
#endif
	return true;
}

static bool repeater_polish(void) { return gSq3a.language != 0; }

const RepeaterFeature_t *APP_Repeater(void)
{
	static const RepeaterFeature_t feature = {
		.listen = repeater_listen,
		.assign = repeater_assign,
		.save_free = repeater_save_free,
		.polish = repeater_polish,
	};
	return &feature;
}

const RepeaterScanFeature_t *APP_RepeaterScan(void)
{
	static const RepeaterScanFeature_t feature = { repeater_seek, RADIO_ProbeCarrier, RF_RequestRepeater };
	return &feature;
}

/* app/zone.h. set is the selected side only: switch sides on the main screen to change the other. */

unsigned APP_Zone(unsigned side)
{
	return side < 2u ? zone_of(side) : 0u;
}

bool APP_ZoneSet(unsigned zone)
{
	if (!s_zones || !s_mr || zone > s_zones || (zone && ZONES_Next(zone - 1u, -1, +1) < 0))
		return false;
	zone_apply(zone);
#if SETTINGS_ENABLE_SAVE
	save_soon();
#endif
	return true;
}

static void entry_finish(void)
{
	if (s_mr) {
		uint32_t n = 0;
		for (int i = 0; i < s_entry_len; i++)
			n = n * 10 + (uint32_t)(s_entry[i] - '0');
		s_entry_len = 0;
		changed();
		channel_show(n >= 1 && n <= CHANNEL_COUNT ? (int)n - 1 : -1);
		return;
	}
	uint32_t f = 0;                      /* 10 Hz units: the MHz and five decimals */

	for (int i = 0; i < (s_entry_dot ? s_entry_dot : 3) + 5; i++)
		f = f * 10 + (uint32_t)(i < s_entry_len ? s_entry[i] - '0' : 0);
	s_entry_len = 0;
	if (!FREQ_OK(f)) {
		RADIO_Beep(400, 120);
		changed();
		return;
	}
	vfo_retune(f);
	RADIO_Apply();
	changed();
}

/* ------------------------------------------------------------------------------------------- tone scan
 * As the stock tone scan: the chip's sub-audio scan, read every 100 ms; a result read twice in a row is kept, in
 * the receive tone, the transmit tone or both by stock setting 0x2B (0 both, 1 receive, 2 transmit). */
static void tscan_start(void)
{
	SCAN_Stop();
	gVfo.rx_tone = 0;                    /* no tone squelch while looking */
	RADIO_Apply();
	BK4819_CssScanStart();
	s_tscan = true;
	s_tscan_last = s_tscan_ms = 0;
	s_tscan_same = 0;
	s_entry_len = 0;
}

static void tscan_stop(void)
{
	if (!s_tscan)
		return;
	s_tscan = false;
	RADIO_Apply();                       /* REG_51 back to the VFO's own tone */
}

static void tscan_tick(void)
{
	uint32_t v;
	uint16_t t = 0;

	if (!s_tscan || (s_tscan_ms += APP_TICK_MS) < 100u)
		return;
	s_tscan_ms = 0;
	switch (BK4819_CssScanRead(&v)) {
	case BK4819_TONE_CTCSS: t = TONE_FromCtcss(v); break;
	case BK4819_TONE_DCS_N: t = TONE_FromDcsWord(v); break;
	default: break;
	}
	if (!t) {
		s_tscan_same = 0;
		return;
	}
	s_tscan_same = t == s_tscan_last ? (uint8_t)(s_tscan_same + 1) : 1;
	s_tscan_last = t;
	if (s_tscan_same < 2)
		return;
	if (gStock.raw[0x2B] != 2)
		gVfo.rx_tone = t;
	if (gStock.raw[0x2B] != 1)
		gVfo.tx_tone = t;
	tscan_stop();
	RADIO_Beep(1200, 120);
}

/* ------------------------------------------------------------------------------------------- scanning */
/* The stock VFO scan range, whole MHz (setting bytes 0x2C-0x2F); stock defaults 400-470. */
static void scan_range(uint32_t *lo, uint32_t *hi)
{
	uint32_t l = (uint32_t)(gStock.raw[0x2C] | gStock.raw[0x2D] << 8), h = (uint32_t)(gStock.raw[0x2E] | gStock.raw[0x2F] << 8);

	if (!l || h <= l || h > FREQ_GAP_LO / 100000u) {
		l = 400;
		h = 470;
	}
	*lo = l * 100000u;
	*hi = h * 100000u;
}

/* one end of it, whole MHz; refused (a low beep) where it would cross the other end or leave the receiver's range */
static void scan_range_set(bool low, uint32_t mhz)
{
	uint32_t lo, hi;

	scan_range(&lo, &hi);
	lo /= 100000u;
	hi /= 100000u;
	if (low)
		lo = mhz;
	else
		hi = mhz;
	if (lo < FREQ_MIN / 100000u || hi > FREQ_GAP_LO / 100000u || lo >= hi) {
		RADIO_Beep(400, 80);
		return;
	}
	gStock.raw[0x2C] = (uint8_t)lo;
	gStock.raw[0x2D] = (uint8_t)(lo >> 8);
	gStock.raw[0x2E] = (uint8_t)hi;
	gStock.raw[0x2F] = (uint8_t)(hi >> 8);
}

/* Fast scanning (ENABLE_FAST_SCAN; the idea is OneOfEleven's on the UV-K5, Sean, 2026-11-28): the frequencies are
 * only looked at for their level (RADIO_Probe*, about 4 ms each, SWEEP_N a tick) until one reaches the squelch's
 * level; there the receiver is set up in full and the squelch and tone decide as ever. The channels with the scan
 * flag are noted once when the scan starts, so the empty ones cost nothing. */
#ifndef FAST_SCAN
#define FAST_SCAN 1
#endif
#define SWEEP_N 4
static bool    s_sweep;                  /* looking from one to the next, the receiver held by RADIO_Probe* */
static const char NO_SCAN_CHANNELS[] = "SCAN: NO CHANNELS";
static uint8_t s_scan_map[CHANNEL_COUNT / 8u + 1u] __attribute__((section(".ram2.scanmap")));
static uint16_t s_scan_wait;             /* ms waited for a tone on a carrier */
/* skipped while scanning (0; 1 takes them all back), until the radio is switched off */
#define SKIP_F 16u
static struct {
	uint8_t  map[CHANNEL_COUNT / 8u + 1u];
	uint32_t f[SKIP_F];
	uint8_t  n;
} s_skip __attribute__((section(".ram2.scanskip")));

static void skip_clear(void)
{
	s_asc.map_ready = false;
	for (unsigned i = 0; i < sizeof s_skip.map; i++)
		s_skip.map[i] = 0;
	s_skip.n = 0;
}

static bool skipped(uint32_t f)
{
	for (unsigned i = 0; i < s_skip.n; i++)
		if (s_skip.f[i] == f)
			return true;
	return false;
}

static void skip_this(void)
{
	if (s_mr && s_ch >= 0)
		s_skip.map[s_ch >> 3] |= (uint8_t)(1u << (s_ch & 7));
	else if (!s_mr && !skipped(gVfo.freq)) {
		if (s_skip.n == SKIP_F) {        /* full: the oldest comes back */
			for (unsigned i = 0; i + 1u < SKIP_F; i++)
				s_skip.f[i] = s_skip.f[i + 1u];
			s_skip.n--;
		}
		s_skip.f[s_skip.n++] = gVfo.freq;
	}
}

static void sweep_end(void)
{
	if (!s_sweep)
		return;
	s_sweep = false;
	if (RADIO_State() != RADIO_TX)
		RADIO_ProbeEnd();                /* on gVfo */
}

static void scan_map(void)
{
	s_asc.map_ready = false;           /* a fresh ordinary scan shares this bitmap */
	for (unsigned n = 0; n < CHANNEL_COUNT; n++) {
		Channel_t ch;
		uint8_t bit = (uint8_t)(1u << (n & 7u));
		if (s_xf_ok && CHANNEL_Load((uint16_t)n, &ch) && ch.scan)
			s_scan_map[n >> 3] |= bit;
		else
			s_scan_map[n >> 3] = (uint8_t)(s_scan_map[n >> 3] & ~bit);
	}
}

static bool scan_member(unsigned n, unsigned zone)
{
	return !(s_skip.map[n >> 3] & (1u << (n & 7u))) && (!zone || ZONES_Has(zone - 1u, n));
}

#define MW_IGNORE_WORDS 192u
#define MW_HOT_MAX 8u
#define MW_HOT_MS 120000u
/* Permanent frequencies grow from the front. Timed entries grow from the other
 * end, with one frequency and one expiry each. Both live only in RAM. */
static uint32_t s_mw_ignore[MW_IGNORE_WORDS];
static uint8_t s_mw_ignore_count, s_mw_timed_count;
static struct {
	uint32_t freq, at;
	uint16_t number;                             /* channel + 1, 0 for an unused slot */
} s_mw_hot[MW_HOT_MAX];

static uint32_t *mw_timed_entry(unsigned i)
{
	return &s_mw_ignore[MW_IGNORE_WORDS - 2u * (i + 1u)];
}

static bool mw_permanently_skipped(uint32_t freq)
{
	for (unsigned i = 0; i < s_mw_ignore_count; i++)
		if (s_mw_ignore[i] == freq)
			return true;
	return false;
}

static unsigned mw_timed_index(uint32_t freq)
{
	for (unsigned i = 0; i < s_mw_timed_count; i++)
		if (mw_timed_entry(i)[0] == freq)
			return i;
	return s_mw_timed_count;
}

static bool mw_ignored(uint32_t freq)
{
	return mw_permanently_skipped(freq) || mw_timed_index(freq) < s_mw_timed_count;
}

static void mw_remove_timed(unsigned i)
{
	uint32_t *entry = mw_timed_entry(i);
	const uint32_t *last = mw_timed_entry(--s_mw_timed_count);
	entry[0] = last[0];
	entry[1] = last[1];
}

static bool mw_expire_skips(void)
{
	bool changed = false;
	for (unsigned i = 0; i < s_mw_timed_count;) {
		uint32_t *entry = mw_timed_entry(i);
		if ((int32_t)(gAppsUptimeMs - entry[1]) < 0) {
			i++;
			continue;
		}
		mw_remove_timed(i);
		changed = true;
	}
	return changed;
}

static void mw_heard(unsigned n, uint32_t freq)
{
	unsigned slot = 0;
	for (unsigned i = 0; i < MW_HOT_MAX; i++) {
		if (s_mw_hot[i].number == n + 1u) {
			slot = i;
			break;
		}
		if (s_mw_hot[slot].number && (!s_mw_hot[i].number ||
		    gAppsUptimeMs - s_mw_hot[i].at > gAppsUptimeMs - s_mw_hot[slot].at))
			slot = i;
	}
	s_mw_hot[slot].number = (uint16_t)(n + 1u);
	s_mw_hot[slot].freq = freq;
	s_mw_hot[slot].at = gAppsUptimeMs;
}

/* A saved memory can be tuned manually regardless of either scanner's exclusions. */
static bool mw_memory(unsigned n, Channel_t *ch, Vfo_t *vfo)
{
	if (!CHANNEL_Load((uint16_t)n, ch) || ch->mode || !FREQ_OK(ch->rx))
		return false;
	*vfo = s_side[1].vfo;
	channel_vfo(vfo, ch);
	return !bc_mode(vfo);
}

static uint32_t mw_a_frequency(void)
{
	/* While probing or replying on B, the live tuner no longer holds A. */
	return s_active || s_peek || s_asc.replying ? s_side[0].vfo.freq : gVfo.freq;
}

static bool active_scan_channel(unsigned n, Channel_t *ch, Vfo_t *vfo, bool edit)
{
	return mw_memory(n, ch, vfo) && !mw_ignored(ch->rx) && (edit || ch->rx != mw_a_frequency());
}

static uint32_t mw_zones(const Sq3aMw_t *selection)
{
	if (selection->custom)
		return selection->zones & ((1u << s_zones) - 1u);
	unsigned z = zone_of(1);
	return z ? 1u << (z - 1u) : 0u;
}

/* SCAN ADD supplies the default for automatic and zone membership. Only an
 * explicit channel selection overrides it, without changing the channel. */
static bool mw_explicit(const Sq3aMw_t *selection, unsigned n)
{
	return selection->custom && (selection->channels[n >> 3] & (1u << (n & 7u)));
}

/* A set union avoids probing the same channel twice when zones overlap. */
static unsigned mw_scan_map(const Sq3aMw_t *selection, uint32_t zones, bool edit)
{
	uint8_t members[ZONES_BITS_LEN];
	bool all = edit || (!selection->custom && !zones);
	for (unsigned i = 0; i < sizeof s_scan_map; i++)
		s_scan_map[i] = all ? 0xFFu : selection->channels[i];
	for (unsigned z = 0; !all && z < s_zones; z++) {
		if (!(zones & (1u << z)))
			continue;
		ZONES_ReadMap(z, members);
		for (unsigned i = 0; i < sizeof s_scan_map; i++)
			s_scan_map[i] |= members[i];
	}
	unsigned count = 0;
	for (unsigned n = 0; n < CHANNEL_COUNT; n++) {
		Channel_t ch;
		Vfo_t vfo;
		uint8_t *p = &s_scan_map[n >> 3], bit = (uint8_t)(1u << (n & 7u));
		if ((*p & bit) && s_xf_ok && active_scan_channel(n, &ch, &vfo, edit) &&
		    (edit || ch.scan || mw_explicit(selection, n)))
			count++;
		else
			*p &= (uint8_t)~bit;
	}
	return count;
}

static bool mw_channel_selected(unsigned n, bool scan)
{
	if (s_asc.map_ready && scan)
		return s_scan_map[n >> 3] & (1u << (n & 7u));
	Sq3aMw_t selection;
	SQ3A_MwLoad(&selection);
	if (mw_explicit(&selection, n))
		return true;
	if (!scan)
		return false;
	uint32_t zones = mw_zones(&selection);
	if (!selection.custom && !zones)
		return true;
	for (unsigned z = 0; z < s_zones; z++)
		if ((zones & (1u << z)) && ZONES_Has(z, n))
			return true;
	return false;
}

static bool same_text(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return *a == *b;
}

/* Match the visible memory and its frequency pair. Local edits to power, bandwidth or tones remain valid on B. */
static bool mw_assigned_matches(const Side_t *b, const Channel_t *ch)
{
	uint32_t tx = b->vfo.tx_freq ? b->vfo.tx_freq : b->vfo.freq;
	return ch->rx == b->vfo.freq && same_text(b->name, ch->name) && (b->vfo.rx_only || ch->tx == tx);
}

/* A changed or reprogrammed memory must not become a reply target without a new reception. */
static bool mw_heard_matches(const Channel_t *target, const Channel_t *ch)
{
	return ch->rx == target->rx && ch->tx == target->tx && ch->rx_tone == target->rx_tone && ch->tx_tone == target->tx_tone &&
	       ch->low_power == target->low_power && ch->narrow == target->narrow && ch->ptt_id == target->ptt_id &&
	       ch->mod == target->mod && ch->has_ext == target->has_ext && same_text(ch->name, target->name);
}

static void mw_forget_heard(void)
{
	s_asc.heard_number = 0;
	s_asc.use_heard = false;
}

static unsigned mw_target_slot(void)
{
	if (s_asc.use_heard)
		return s_asc.heard_number - 1u;
	return s_side[1].mr && !s_mode[1] ? (unsigned)s_side[1].ch : CHANNEL_COUNT;
}

static int tuned_memory(void)
{
	if (s_asc.replying)
		return (int)mw_target_slot();
	if (s_peek) {
		const Side_t *other = &s_side[s_active ^ 1u];
		return mw_on_a() ? s_asc.candidate.ch : other->mr ? other->ch : -1;
	}
	return s_mr ? s_ch : -1;
}

bool APP_RxLeveling(void) { return gSq3a.rx_level && s_screen != SCREEN_APP; }

int8_t APP_RxCorrection(void)
{
	if (!s_xf_ok || PROGRAM_Busy())
		return 0;
	int ch = tuned_memory();
	return ch >= 0 ? CHANNEL_RxCorrection((uint16_t)ch, gVfo.freq) : 0;
}

/* A manual return checks the chosen memory first. An automatic return keeps the scan order. */
static void mw_return_target(bool first)
{
	unsigned last = s_asc.heard_number - 1u;
	Channel_t ch;
	Vfo_t v;
	s_asc.return_first = first;
	s_asc.use_heard = gSq3a.mw_return == SQ3A_MW_RETURN_LAST && s_xf_ok && last < CHANNEL_COUNT &&
	                 active_scan_channel(last, &ch, &v, false) && mw_heard_matches(&s_asc.heard, &ch) &&
	                 mw_channel_selected(last, ch.scan);
}

static bool active_scan_pick(unsigned n, uint32_t learned_freq)
{
	Side_t *b = &s_asc.candidate;
	Channel_t ch;
	if (!(s_scan_map[n >> 3] & (1u << (n & 7u))) || !active_scan_channel(n, &ch, &b->vfo, false))
		return false;
	if (learned_freq && ch.rx != learned_freq)
		return false;                       /* the memory slot was reprogrammed */
	b->vfo.rx_only = true;
	b->vfo.tx_freq = b->vfo.tx_tone = b->vfo.ptt_id = 0;
	if (!b->vfo.squelch)
		b->vfo.squelch = 1;      /* scan with the speaker closed between signals */
	b->ch = (int)n;
	s_asc.source = ch;
	copy_text(b->name, ch.name, sizeof b->name);
	return true;
}

static bool active_scan_hot(void)
{
	for (unsigned i = 0; i < MW_HOT_MAX; i++) {
		unsigned slot = (s_asc.hot_cursor + i) % MW_HOT_MAX, n = s_mw_hot[slot].number - 1u;
		if (n < CHANNEL_COUNT && (int)n != s_asc.candidate.ch && n != s_asc.next_regular &&
		    gAppsUptimeMs - s_mw_hot[slot].at < MW_HOT_MS &&
		    active_scan_pick(n, s_mw_hot[slot].freq)) {
			s_asc.hot_cursor = (uint8_t)((slot + 1u) % MW_HOT_MAX);
			return true;
		}
	}
	return false;
}

static bool active_scan_next(void)
{
	unsigned n = s_asc.next_regular;
	if (s_asc.return_first) {
		unsigned target = mw_target_slot();
		uint32_t freq = s_asc.use_heard ? s_asc.heard.rx : s_side[1].vfo.freq;
		s_asc.return_first = false;
		if (target < CHANNEL_COUNT && active_scan_pick(target, freq)) {
			s_asc.next_regular = (uint16_t)(target + 1u);
			s_asc.hot_turn = true;
			return true;
		}
	}
	if (gSq3a.mw_smart && s_asc.hot_turn && active_scan_hot()) {
		s_asc.hot_turn = false;
		return true;
	}
	for (unsigned i = 0; i < CHANNEL_COUNT; i++, n++) {
		if (n == CHANNEL_COUNT)
			n = 0;
		if (active_scan_pick(n, 0)) {
			s_asc.next_regular = (uint16_t)(n + 1u);
			s_asc.hot_turn = true;
			return true;
		}
	}
	s_asc.empty = true;                /* retry only after channels, zone or skip list could have changed */
	s_asc.candidate.ch = -1;
	return false;
}

static bool active_scan_arrow(KEY_Code_t key)
{
	return (key == KEY_ACT_UP || key == KEY_ACT_DOWN) && s_screen == SCREEN_MAIN && !s_fkey &&
	       !s_entry_len && mw_on_a() && !s_active && s_asc.running && s_asc.candidate.ch >= 0 &&
	       (s_asc.clock.held || (s_peek && s_asc.carrier_b));
}

static void active_scan_reject(KEY_Code_t key)
{
	uint32_t freq = s_asc.source.rx;
	bool permanent = key == KEY_ACT_DOWN;
	if (!mw_permanently_skipped(freq)) {
		unsigned i = mw_timed_index(freq);
		bool timed = i < s_mw_timed_count;
		if (!timed && s_mw_ignore_count + 2u * s_mw_timed_count + (permanent ? 1u : 2u) > MW_IGNORE_WORDS) {
			note("MW: SKIP LIST FULL", COLOR_WARN);
			return;
		}
		if (permanent) {
			if (timed)
				mw_remove_timed(i);
			s_mw_ignore[s_mw_ignore_count++] = freq;
		} else {
			if (!timed)
				s_mw_timed_count++;
			uint32_t *entry = mw_timed_entry(i);
			entry[0] = freq;
			entry[1] = gAppsUptimeMs + (gSq3a.mw_skip + 1u) * 60000u;
		}
	}
	if (s_asc.heard_number && s_asc.heard.rx == freq)
		mw_forget_heard();
	for (unsigned i = 0; i < MW_HOT_MAX; i++)
		if (s_mw_hot[i].freq == freq)
			s_mw_hot[i].number = 0;
	s_asc.hot_turn = s_asc.map_ready = false;
	dw_end();
	key_note(permanent ? "MW: FREQ SKIPPED" : "MW: TIMED SKIP");
}

#if SETTINGS_ENABLE_SAVE
static bool scan_add_set(unsigned n, Channel_t *ch, bool scan)
{
	ch->scan = scan;
	if (CHANNEL_Save((uint16_t)n, ch))
		return false;
	s_asc.map_ready = false;
	if (s_asc.heard_number == n + 1u) {
		s_asc.heard.scan = scan;
		if (!mw_channel_selected(n, scan))
			mw_forget_heard();
	}
	return true;
}
#endif

/* PTT-B uses the memory on the B panel, even while the tuner probes another frequency. */
static const char *mw_ptt_b_vfo(Vfo_t *vfo)
{
	unsigned n = mw_target_slot();
	bool last = s_asc.use_heard;
	const Side_t *b = &s_side[1];
	Channel_t ch;

	if (s_active || s_mode[0] || RADIO_OverlayOn() || !s_xf_ok || n >= CHANNEL_COUNT)
		return "MW: NO REPLY CH";
	if (last ? !s_asc.heard.tx : b->vfo.rx_only)
		return "MW: B RX ONLY";
	if (!mw_memory(n, &ch, vfo) || (last &&
	    (ch.rx == mw_a_frequency() || mw_ignored(ch.rx) || !mw_channel_selected(n, ch.scan))))
		return "MW: CHECK B LIST";
	if (last ? !mw_heard_matches(&s_asc.heard, &ch) : bc_mode(&b->vfo) || !mw_assigned_matches(b, &ch))
		return "MW: B CHANGED";
	if (!last)
		*vfo = b->vfo;
	vfo->volume = gVfo.volume;
	return 0;
}

/* Ordinary scan follows its direction and zone. The Multiwatch preview uses the prepared B list in memory order. */
static int scan_next_memory(int after, Channel_t *ch, bool multiwatch)
{
	unsigned z = multiwatch ? 0 : zone_of(s_active);
	int dir = multiwatch ? 1 : SCAN_Dir();
	int n = after;
	for (unsigned i = 0; i < CHANNEL_COUNT; i++) {
		n = (n + (int)CHANNEL_COUNT + dir) % (int)CHANNEL_COUNT;
		if ((s_scan_map[n >> 3] & (1u << (n & 7u))) && (multiwatch || scan_member((unsigned)n, z)) && CHANNEL_Load((uint16_t)n, ch))
			return n;
	}
	return -1;
}

static void scan_display_refresh(void)
{
	if (!SCAN_Active() || !s_mr || s_ch < 0)
		return;
	if (SCAN_Holding()) {
		s_scan_display.ch = -1;        /* the real reception is shown while the scan is stopped */
		return;
	}
	if (s_scan_display.ch < 0) {
		s_scan_display.ch = s_ch;
		s_scan_display.vfo = gVfo;
		copy_text(s_scan_display.name, s_ch_name, sizeof s_scan_display.name);
	} else if (gAppsUptimeMs - s_scan_display_at >= SCAN_DISPLAY_MS) {
		Channel_t ch;
		int next = scan_next_memory(s_scan_display.ch, &ch, false);
		if (next < 0)
			return;
		s_scan_display.ch = next;
		s_scan_display.vfo = gVfo;
		channel_vfo(&s_scan_display.vfo, &ch);
		copy_text(s_scan_display.name, ch.name, sizeof s_scan_display.name);
	} else
		return;
	s_scan_display_at = gAppsUptimeMs;
}

/* the next frequency or channel into gVfo; false: there is none (the scan is over) */
static bool scan_next(void)
{
	if (s_mr) {
		Channel_t ch;
		int n = scan_next_memory(s_ch, &ch, false);
		if (n >= 0) {
			channel_select(n, &ch);
			return true;
		}
		SCAN_Stop();                     /* no channel to scan */
		note(NO_SCAN_CHANNELS, COLOR_WARN);
		RADIO_Beep(400, 150);
		return false;
	}
	uint32_t lo, hi, st = RADIO_Steps[gVfo.step], f;
	scan_range(&lo, &hi);
	f = gVfo.freq - gVfo.freq % st;
	f = SCAN_Dir() > 0 ? f + st : f - st;
	if (f < lo || f > hi || gVfo.freq < lo || gVfo.freq > hi)
		f = SCAN_Dir() > 0 ? lo : hi;
	for (unsigned i = 0; i < SKIP_F && skipped(f); i++) {
		f = SCAN_Dir() > 0 ? f + st : f - st;
		if (f < lo || f > hi)
			f = SCAN_Dir() > 0 ? lo : hi;
	}
	vfo_retune(f);
	return true;
}

static void scan_hop(void)
{
	s_scan_wait = 0;
	/* MR with SQL 0 uses the SQL 1 carrier threshold in the fast probe. */
	if (!FAST_SCAN || (!s_mr && !gVfo.squelch)) {
		if (scan_next())
			RADIO_Apply();
		return;
	}
	if (!s_sweep) {
		RADIO_ProbeBegin();
		s_sweep = true;
	}
	for (int i = 0; i < SWEEP_N && s_sweep; i++) {
		if (!scan_next() || bc_mode(&gVfo) || RADIO_ProbeHit()) {
			sweep_end();                 /* tuned in full: the squelch decides */
			SCAN_Found();
		}
	}
}

static bool scan_open(void)
{
	/* In MR, an open speaker at SQL 0 is a find only after carrier detection. */
	return RADIO_State() == RADIO_RX_OPEN && (!s_mr || gVfo.squelch || RADIO_Carrier());
}

static uint32_t s_scan_from;             /* where the scan started: frequency, and channel (-1 in VFO mode) */
static int      s_scan_from_ch = -1;

static void scan_start(int dir)
{
	uint8_t m = gStock.raw[SET_SCAN_MODE];
	bool starting = !SCAN_Active();

	if (starting) {
		if (s_mr)
			scan_map();
		s_scan_display.ch = -1;
		s_scan_from = gVfo.freq;
		s_scan_from_ch = s_mr ? s_ch : -1;
	}

	SCAN_Start(dir, (ScanResume_t)(m <= 2 ? m : 1), APP_TICK_MS);
	s_entry_len = 0;
	/* Don't hold on an excluded starting memory if it already has a carrier. */
	if (s_mr && ((unsigned)s_ch >= CHANNEL_COUNT || !(s_scan_map[s_ch >> 3] & (1u << (s_ch & 7u))) ||
	             !scan_member((unsigned)s_ch, zone_of(s_active)))) {
		if (scan_next())
			RADIO_Apply();
	}
	if (starting)
		scan_display_refresh();
}

static void key_action(uint8_t a);
static void key_do(int k);
#if SETTINGS_ENABLE_SAVE
static void save_soon(void);
#endif
static void app_open(const AppDef_t *a);

static void mw_toggle_pause(void)
{
	s_scan_paused = !s_scan_paused;
	s_mw_notice_ms = s_scan_paused ? 0 : KEY_NOTE_MS;
	dw_end();
	s_asc.clock = (ActiveScanClock_t){ 0 };
	s_asc.resume_ms = 0;
	s_asc.running = s_asc.map_ready = false;
	if (s_scan_paused)
		s_mw_display_at = gAppsUptimeMs;
	else
		mw_return_target(true);
}

static bool mw_pause_key(KEY_Code_t k)
{
	return k == KEY_ACT_EXIT && s_screen == SCREEN_MAIN && mw_on_a() && !s_fkey &&
	       !s_entry_len && !s_tscan && !SCAN_Active();
}

static uint16_t s_scan_list_count, s_scan_list_sel;
static uint32_t s_scan_list_zones;
static Sq3aMw_t s_mw_draft;
static bool s_mw_edit, s_mw_dirty, s_mw_error;

static void scan_list_map(void)
{
	s_asc.map_ready = false;           /* the list borrows the same bitmap as both scanners */
	s_scan_list_zones = 0;
	if (mw_on_a()) {
		if (s_xf_ok && !s_mw_edit)
			SQ3A_MwLoad(&s_mw_draft);
		uint32_t zones = mw_zones(&s_mw_draft);
		s_scan_list_zones = s_mw_edit ? (1u << s_zones) - 1u : zones;
		s_scan_list_count = (uint16_t)mw_scan_map(&s_mw_draft, zones, s_mw_edit);
		for (unsigned z = 0; z < s_zones; z++)
			if (s_scan_list_zones & (1u << z))
				s_scan_list_count++;
		return;
	}
	unsigned z = zone_of(s_active);
	s_scan_list_count = 0;
	scan_map();
	for (unsigned n = 0; n < CHANNEL_COUNT; n++) {
		uint8_t bit = (uint8_t)(1u << (n & 7u));
		if ((s_scan_map[n >> 3] & bit) && scan_member(n, z))
			s_scan_list_count++;
		else
			s_scan_map[n >> 3] &= (uint8_t)~bit;
	}
}

static void scan_list_open(void)
{
	SCAN_Stop();
	go(SCREEN_SCAN_LIST);
	s_fkey = false;
	s_scan_list_sel = 0;
	s_mw_edit = s_mw_dirty = s_mw_error = false;
	scan_list_map();
}

static bool scan_list_has(unsigned entry)
{
	if (entry < ZONES_MAX)
		return s_scan_list_zones & (1u << entry);
	unsigned n = entry - ZONES_MAX;
	return s_scan_map[n >> 3] & (1u << (n & 7u));
}

static void draw_scan_list(void)
{
	bool mw = mw_on_a();
	UiMenu_t m = { .title = UI_Local(mw && s_mw_edit ? "MW SELECTION" : "SCAN LIST"), .cursor = -1 };
	char names[UI_MENU_ROWS][ZONES_NAME_LEN + 1u], numbers[UI_MENU_ROWS][6], zone[ZONES_NAME_LEN + 1u];
	unsigned z = zone_of(s_active);
	unsigned first = s_scan_list_sel - s_scan_list_sel % UI_MENU_ROWS;

	m.sel = (uint8_t)(s_scan_list_sel - first);
	for (unsigned entry = 0, at = 0; entry < ZONES_MAX + CHANNEL_COUNT && m.count < UI_MENU_ROWS; entry++) {
		if (!scan_list_has(entry) || at++ < first)
			continue;
		unsigned r = m.count++;
		m.name[r] = names[r];
		m.right[r] = numbers[r];
		bool edit = mw && s_mw_edit;
		if (entry < ZONES_MAX) {
			ZONES_Name(entry, names[r]);
			numbers[r][0] = 'Z';
			numbers[r][1] = ' ';
			numbers[r][2] = s_mw_draft.custom && (s_mw_draft.zones & (1u << entry)) ? '+' : '-';
			numbers[r][edit ? 3 : 1] = 0;
			continue;
		}
		unsigned n = entry - ZONES_MAX;
		Channel_t ch;
		if (CHANNEL_Load((uint16_t)n, &ch) && ch.name[0])
			copy_text(names[r], ch.name, sizeof names[r]);
		else
			m.name[r] = UI_Local("NO NAME");
		UI_FormatDec(numbers[r], n + 1u, 3);
		if (edit) {
			numbers[r][3] = ' ';
			numbers[r][4] = mw_explicit(&s_mw_draft, n) ? '+' : '-';
			numbers[r][5] = 0;
		}
	}
	if (mw) {
		m.value = s_mw_error ? UI_Local("MW SAVE FAILED") : !m.count && !s_mw_edit ? UI_Local(NO_SCAN_CHANNELS)
		        : s_mw_draft.custom ? UI_Local("MW CUSTOM LIST") : UI_Local("MW AUTO B");
		m.note = UI_Local(s_mw_edit ? "MENU +/-  # SAVE" : SETTINGS_ENABLE_SAVE && s_xf_ok ? "MENU START  * EDIT" : "MENU: START");
		m.warn = s_mw_error;
	} else {
		if (z)
			ZONES_Name(z - 1u, zone);
		m.value = !m.count ? UI_Local(NO_SCAN_CHANNELS) : z ? zone : UI_Local("ALL CHANNELS");
		m.note = UI_Local(!s_mr ? "MENU: VFO SCAN" : m.count ? "MENU: START" : "EXIT: BACK");
	}
	UI_MenuDraw(&m, true);
}

static void mw_edit_toggle(void)
{
	for (unsigned entry = 0, at = 0; entry < ZONES_MAX + CHANNEL_COUNT; entry++) {
		if (!scan_list_has(entry) || at++ != s_scan_list_sel)
			continue;
		s_mw_draft.custom = true;
		if (entry < ZONES_MAX)
			s_mw_draft.zones ^= 1u << entry;
		else {
			unsigned n = entry - ZONES_MAX;
			s_mw_draft.channels[n >> 3] ^= (uint8_t)(1u << (n & 7u));
		}
		s_mw_dirty = true;
		return;
	}
}

static void key_scan_list(KEY_Code_t k)
{
	bool mw = mw_on_a();
	if (mw && s_mw_edit && (k == KEY_ACT_EXIT || k == KEY_HASH)) {
		if (k == KEY_HASH && s_mw_dirty) {
			if (!s_xf_ok || PROGRAM_Busy() || RADIO_State() == RADIO_TX || !SQ3A_MwSave(&s_mw_draft)) {
				s_mw_error = s_redraw = true;
				return;
			}
			if (s_asc.heard_number && !mw_channel_selected(s_asc.heard_number - 1u, s_asc.heard.scan))
				mw_forget_heard();
		}
		s_mw_edit = s_mw_dirty = s_mw_error = false;
		s_scan_list_sel = 0;
		scan_list_map();
		s_redraw = true;
	} else if (mw && s_mw_edit && (k == KEY_ACT_MENU || k == KEY_0)) {
		if (k == KEY_0) {
			s_mw_draft = (Sq3aMw_t){ 0 };
			s_mw_dirty = true;
		} else
			mw_edit_toggle();
		s_mw_error = false;
		s_redraw = true;
	} else if (mw && !s_mw_edit && k == KEY_STAR && SETTINGS_ENABLE_SAVE && s_xf_ok) {
		s_mw_edit = true;
		s_scan_list_sel = 0;
		scan_list_map();
		s_redraw = true;
	} else if (k == KEY_ACT_EXIT) {
		go(SCREEN_MAIN);
	} else if (k == KEY_HASH || k == KEY_ACT_MENU) {
		if (!mw && s_mr && !s_scan_list_count)
			return;
		go(SCREEN_MAIN);
		if (!mw || k == KEY_HASH || s_scan_paused)
			key_action(KA_SCAN);
	} else if (s_scan_list_count && (k == KEY_ACT_UP || k == KEY_ACT_DOWN)) {
		int dir = k == KEY_ACT_UP ? -1 : 1;
		s_scan_list_sel = (uint16_t)((s_scan_list_sel + s_scan_list_count + dir) % s_scan_list_count);
		s_redraw = true;
	}
}

static void lamp_step(void)
{
	s_lamp_mode = (uint8_t)((s_lamp_mode + 1u) % (sizeof LAMP_MODES / sizeof LAMP_MODES[0]));
	s_lamp_ms = 0;
	IO_Lamp(s_lamp_mode != LAMP_OFF);
	if (s_screen == SCREEN_MAIN)
		key_note_latest(UI_Local(LAMP_MODES[s_lamp_mode].label));
}

static void lamp_tick(void)
{
	uint16_t period = LAMP_MODES[s_lamp_mode].period;
	if (!period)
		return;
	s_lamp_ms = (uint16_t)(s_lamp_ms + APP_TICK_MS);
	if (s_lamp_ms >= period)
		s_lamp_ms -= period;
	bool on = s_lamp_ms < LAMP_PULSE_MS;
	if (IO_LampIsOn() != on)
		IO_Lamp(on);
}

static unsigned held_button_slot(KEY_Code_t k)
{
	switch (k) {
	case KEY_ACT_AB:   return K_AB;
	case KEY_ACT_VM:   return K_VM;
	case KEY_ACT_MENU: return K_MENU;
	default:           return K_COUNT;
	}
}

/* Held, or F then the key, on the main screen: the UV-K5's (egzumer's) layout where this radio has the same thing,
 * our nearest feature where it hasn't (K5: 1 band, 4 frequency copy, 8 reverse, 9 call channel). Returns false for
 * a key with no second job, which then does its usual one. */
static bool key_fn(KEY_Code_t k, bool held)
{
	if (held) {
		unsigned b = held_button_slot(k);
		uint8_t action = b < K_COUNT ? s_key_act[b] : KA_NONE;
		if (SCAN_Active() && action != KA_ZONE)
			return false;
		if (b < K_COUNT) {
			if (action == KA_MONITOR) {
				s_mon_held = k;
				RADIO_Monitor(true);
			} else
				key_do(b);
			return true;
		}
	}
	switch (k) {
	case KEY_1: {                        /* the next tuning step */
		char t[16];
		char b[12];
		menu_change(M_STEP, +1);
		copy_text(t, UI_Local("STEP "), sizeof t);
		copy_text(t + 5, fmt_step(b, RADIO_Step()), sizeof t - 5u);
		key_note_latest(t);
		changed();
#if SETTINGS_ENABLE_SAVE
		save_soon();
#endif
		return true;
	}
	case KEY_2: key_action(KA_AB); return true;
	case KEY_3: key_action(KA_VM); return true;
	case KEY_4: app_open(MODULES_Find(held ? MOD_STD_SIGNAL : MOD_FCOPY)); return true;
	case KEY_5: app_open(MODULES_Find(MOD_SPECTRUM)); return true;
	case KEY_6:
		key_action(KA_POWER);
		return true;
	case KEY_7:                          /* VOX on / off (stock setting 0x3A): F then 7 only, never 7 held, which a
	                                      * slow 7 typed first did by accident (Sean, 2026-11-27) */
		if (held)
			return true;
		gStock.raw[0x3A] = gStock.raw[0x3A] == 1u ? 0u : 1u;
		VOX_Reset();
		key_note(gStock.raw[0x3A] ? "VOX ON" : "VOX OFF");
#if SETTINGS_ENABLE_SAVE
		save_soon();
#endif
		return true;
	case KEY_8: key_action(KA_DW); return true;
	case KEY_9: key_action(KA_MONITOR); return true;
	case KEY_0: {
#if APP_FM_ENABLE
		const AppDef_t *fm = MODULES_Find(MOD_FMRADIO);
		if (fm) {
			app_open(fm);
			return true;
		}
#endif
		key_note("APP NOT INSTALLED");
		RADIO_Beep(400, 120);
		return true;
	}
	case KEY_HASH:                       /* held: scan (# tapped is F, taken before this) */
		if (held)
			key_action(KA_SCAN);
		return held;
	case KEY_STAR:                       /* F then *: the tone scan (K5: CTCSS / DCS scan); held is the key lock */
		if (!s_mr)
			tscan_start();
		else
			key_note("VFO ONLY");
		return true;
	case KEY_ACT_AB: case KEY_ACT_VM: case KEY_ACT_MENU:
		if (k == KEY_ACT_MENU) {
			key_action(KA_SCAN_LIST);   /* F, then MENU */
			return true;
		}
		key_action(k == KEY_ACT_AB ? KA_REVERSE : KA_TOVFO);
		return true;
	case KEY_ACT_UP: key_action(KA_SQL_UP); return true;
	case KEY_ACT_DOWN: key_action(KA_SQL_DOWN); return true;
	case KEY_ACT_EXIT:
		if (!held && s_active_scan) {
			watch_set(1u);                /* F then EXIT: two ordinary VFOs, listening on A */
			watch_note();
		}
		return true;
	default: return false;
	}
}

static __attribute__((noinline)) void key_memory(bool zone_step)
{
	if (zone_step && (!s_mr || !s_zones)) {
		key_note_latest(UI_Local(s_zones ? "VFO: NONE" : "NO ZONES"));
		return;
	}
	int dir = zone_step && SCAN_Active() ? SCAN_Dir() : 0;
	if (dir)
		SCAN_Stop();
	unsigned zone = zone_of(s_active);
	if (s_mr && s_zones && (zone_step || !zone))
		menu_change(M_ZONE, +1);
	if (!zone_step && (!s_mr || zone || !zone_of(s_active))) {
		if (!s_mr)
			s_zone[s_active] = 0;
		menu_change(M_MEM, 0);
	}
	zone = zone_of(s_active);
	if (zone_step)
		key_note_latest(zone ? s_zone_name[zone - 1u] : UI_Local("ALL CHANNELS"));
	else
		key_note_latest(UI_Local(!s_mr ? "FREQUENCY MODE" : zone ? "ZONE MODE" : "MEMORY MODE"));
	if (dir)
		scan_start(dir);
#if SETTINGS_ENABLE_SAVE
	save_soon();
#endif
}

static bool focus_key(KEY_Code_t k)
{
	return s_screen == SCREEN_MAIN && k == KEY_LONG(KEY_ACT_AB) && s_fkey &&
	       !s_entry_len && !s_tscan && !SCAN_Active();
}

static void key_bandwidth(void)
{
	menu_change(M_BW, +1);
	key_note(L_BW[bw_index()]);
}

static __attribute__((noinline)) void key_main(KEY_Code_t k)
{
	int d;

	if (focus_key(k)) {
		s_vfo_focus = !s_vfo_focus;
		key_note(s_vfo_focus ? "VFO FOCUS ON" : "VFO FOCUS OFF");
		s_fkey = false;
		s_redraw = true;
		return;
	}
	if (KEY_IS_LONG(k) && !s_entry_len && !s_tscan && key_fn(KEY_BASE(k), true))
		return;
	k = KEY_BASE(k);                     /* while typing or scanning, a held key is the key */
	d = KEY_Digit(k);
	if (s_fkey && !s_entry_len && !s_tscan && !SCAN_Active()) {
		s_fkey = false;
		if (key_fn(k, false))
			return;
	}

	if (s_tscan) {                       /* any key ends the tone scan */
		tscan_stop();
		key_note("SCAN STOPPED");
		return;
	}
	if (k == KEY_STAR && !s_entry_len && (s_key_act[K_STAR] != KA_ZONE || (s_mr && s_zones))) {
		key_do(K_STAR);
		return;
	}
	if (SCAN_Active()) {
		if (k == KEY_ACT_UP || k == KEY_ACT_DOWN)
			scan_start(k == KEY_ACT_UP ? +1 : -1);
		else if (k == KEY_0) {           /* stopped on one: not this one again */
			if (SCAN_Holding()) {
				skip_this();
				SCAN_Skip();
				scan_hop();
				key_note("SKIPPED (1 UNDOES)");
			}
		} else if (k == KEY_1) {
			skip_clear();
			key_note("SKIPS CLEARED");
		} else {
			SCAN_Stop();
			if (k == KEY_ACT_EXIT) {         /* EXIT: back where the scan started; any other key keeps the find */
				if (s_mr && s_scan_from_ch >= 0)
					channel_show(s_scan_from_ch);
				else if (!s_mr) {
					vfo_retune(s_scan_from);
					RADIO_Apply();
				}
			}
			key_note(k == KEY_ACT_EXIT ? "SCAN CANCELLED" : "SCAN STOPPED");
		}
		return;
	}

	if (d >= 0) {
		if (!s_entry_len)
			s_entry_dot = 0;
		int m = s_entry_dot ? s_entry_dot : 3;
		if (s_entry_len < sizeof s_entry)
			s_entry[s_entry_len++] = (char)('0' + d);
		s_entry_t = gAppsUptimeMs;
		/* a channel: 3 digits; a frequency: 5 decimals (4 above 999 MHz, to fit the screen), or MENU, or a pause */
		if (s_entry_len == (s_mr ? 3 : m + (m > 3 ? 4 : 5)))
			entry_finish();
		return;
	}
	if (s_entry_len) {
		if (k == KEY_ACT_EXIT) {
			s_entry_len = 0;
			changed();
		} else if (k == KEY_STAR && !s_mr && !s_entry_dot && s_entry_len <= 4) {
			s_entry_dot = s_entry_len;       /* the point: "1296*5", "70*1" */
			changed();
		} else if (k == KEY_ACT_MENU)
			entry_finish();
		return;
	}
	if (mw_pause_key(k))
		mw_toggle_pause();
	else if ((k == KEY_ACT_UP || k == KEY_ACT_DOWN) && s_mr)
		channel_show(ch_next(s_ch, k == KEY_ACT_UP ? +1 : -1));
	else if (k == KEY_ACT_UP)
		freq_step(+1);
	else if (k == KEY_ACT_DOWN)
		freq_step(-1);
	else if (k == KEY_ACT_MENU) {
		s_menu_edit = 0;
		s_menu_all = false;
		s_menu_sec = -1;
		s_menu_sel = M_FREQ;
		go(SCREEN_MENU);
	} else if (k == KEY_ACT_LAMP)
		lamp_step();
	else if (k == KEY_ACT_VM)
		key_memory(false);
	else if (k == KEY_ACT_BW)
		key_bandwidth();
	else if (k == KEY_ACT_AB) {
		menu_change(M_AB, 0);
		key_note(s_active ? "VFO-B" : "VFO-A");
		changed();
	}
}

bool gDebug = true;                      /* app/apps.h DEBUG_ON: only used in DEBUGGING builds */

/* Up to 21 cells per line on the 128 px screen. */
static void about_line(const char *text, uint8_t y, uint16_t color)
{
	unsigned n = 0;
	while (n < 21u && text[n])
		n++;
	UI_PrintString(text, 64u - n * 3u, y, color, COLOR_BG, 1);
}

static void draw_about_radio(void)
{
	about_line("BAOFENG " FW_NAME, 17, COLOR_TEXT);
	about_line(FW_TARGET, 29, COLOR_DIM);
	ST7735S_FillRect(7, 40, 114, 1, COLOR_BAR);
	about_line(VERSION_Label(), 46, COLOR_ACCENT);
	const char *build = VERSION_Build();
	char first[22];
	unsigned len = 0;
	while (build[len])
		len++;
	copy_text(first, build, sizeof first);
	/* Keep the compiler and configuration codes together when they fit. */
	unsigned cut = 21;
	if (len > cut) {
		for (unsigned i = cut; i >= len - 21; i--)
			if (build[i] == '-') {
				cut = i;
				break;
			}
		first[cut] = 0;
	}
	about_line(first, 57, COLOR_TEXT);
	if (len > cut)
		about_line(build + cut, 67, COLOR_TEXT);
	if (*VERSION_Stamp()) {
		about_line(UI_Local("BUILT UTC"), 79, COLOR_DIM);
		about_line(VERSION_Stamp(), 90, COLOR_TEXT);
	}
	if (MODULES_Find(MOD_SYSINFO))
		UI_PrintString(UI_Local("1:INFO"), 3, 104, COLOR_DIM, COLOR_BG, 1);
#if DEBUGGING
	UI_PrintString(UI_Local(gDebug ? "DEBUG ON" : "DEBUG OFF"), 42, 104, gDebug ? COLOR_WARN : COLOR_TEXT, COLOR_BG, 1);
	UI_PrintString("*:USB", 98, 104, COLOR_DIM, COLOR_BG, 1);
#else
	UI_PrintString(UI_Local("*: RESCUE"), 65, 104, COLOR_DIM, COLOR_BG, 1);
#endif
}

static void draw_about_software(void)
{
	about_line("SQ3A Edition", 17, COLOR_ACCENT);
	about_line(FW_AUTHOR, 29, COLOR_TEXT);
	about_line("sq3a.pl", 41, COLOR_INFO);
	about_line("artur@kosonowski.pl", 52, COLOR_TEXT);
	ST7735S_FillRect(7, 63, 114, 1, COLOR_BAR);
	about_line(UI_Local("UPSTREAM BASE"), 70, COLOR_DIM);
	about_line("Open-UV5R-Mini", 81, COLOR_TEXT);
	about_line("MegaTheLEGEND", 92, COLOR_TEXT);
	about_line(FW_UPSTREAM_BASE, 103, COLOR_INFO);
}

static void draw_about_links(void)
{
	/* Keep the four-module quiet zone and use fixed colours in every radio theme. */
	const uint8_t (*qr)[ABOUT_QR_STRIDE] = s_about_page == ABOUT_COFFEE ? ABOUT_QR_COFFEE : ABOUT_QR_WEBSITE;
	const unsigned quiet = 4u, scale = 2u, pixels = (ABOUT_QR_SIZE + 2u * quiet) * scale;

	ST7735S_SetWindow((LCD_WIDTH - pixels) / 2u, 15, pixels, pixels);
	for (unsigned y = 0; y < pixels; ++y) {
		unsigned row = y / scale;
		for (unsigned x = 0; x < pixels; ++x) {
			unsigned col = x / scale;
			bool dark = row >= quiet && row < ABOUT_QR_SIZE + quiet &&
			            col >= quiet && col < ABOUT_QR_SIZE + quiet &&
			            (qr[row - quiet][(col - quiet) / 8u] & (0x80u >> ((col - quiet) % 8u)));
			ST7735S_PushPixel(dark ? 0x0000u : 0xFFFFu);
		}
	}
	ST7735S_End();
	about_line(UI_Local(s_about_page == ABOUT_COFFEE ? "SUPPORT THE PROJECT" : "FIRMWARE AND TOOLS"), 101, COLOR_INFO);
}

static void draw_about(void)
{
	static const char *const titles[] = { "ABOUT", "SOFTWARE", "BUY A COFFEE", "WEBSITE" };
	char page[] = "1/4";
	page[0] += s_about_page;

	ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	UI_TitleBar(UI_Local(titles[s_about_page]), 0);
	if (s_about_page >= ABOUT_COFFEE)
		draw_about_links();
	else if (s_about_page == ABOUT_SOFTWARE)
		draw_about_software();
	else
		draw_about_radio();
	ST7735S_FillRect(7, 112, 114, 1, COLOR_BAR);
	UI_PrintString(UI_Local("UP/DOWN  EXIT"), 3, 117, COLOR_DIM, COLOR_BG, 1);
	UI_PrintString(page, 108, 117, COLOR_INFO, COLOR_BG, 1);
}

/* Restart into the boot ROM's USB download mode (the rescue mode), without the USB key. In every build, not only
 * debug ones (Sean, 2026-11-27). The AC695N's boot ROM
 * (dumped from Sean's radio, read 2026-11-27) checks 8 bytes of RAM at 0x10804 before booting: "usb" 0xED 0x63 0x81
 * 0x67 0xEF means USB download mode (another tag, "uart"..., the UART one); it clears the tag once read, so the
 * next power-on boots normally. The ROM restarts the chip itself by writing 0x10 to P33 register 0xA0 (P3_PR_PWR in
 * JieLi's public BR23 SDK). The PC must be on the radio's USB lines (the rescue cable) to see it. Not run on a
 * radio yet. */
static void reboot_to_rescue(void)
{
	CRASH_CleanOff();
	IRQ_GlobalOff();
	/* Sean, 2026-11-27: the first try restarted but the PC found nothing. Our cable UART had the USB pins (D+ / D-)
	 * and the USB controller off, and the soft reset may leave those as they are: give them back, and hold off a
	 * moment so the PC sees the line let go before the ROM starts its USB device. */
	UART_Release();
	/* one * does it all (Sean, 2026-11-27: no second press, no fixed wait): the lines let go for 1 s, then the
	 * restart */
	for (unsigned i = 0; i < 1000u; i++) {
		SYSTEM_WatchdogClear();
		SYSTEM_DelayUs(1000);
	}
	*(volatile uint32_t *)0x00010804u = 0xED627375u;   /* "usb" 0xED */
	*(volatile uint32_t *)0x00010808u = 0xEF678163u;
	P33_Write(0xA0u, 0x10u);
	for (;;)
		;
}

/* ------------------------------------------------------------------------------------------- apps (app/apps.h) */

/* ---- for the apps (app/apps.h): the selected side, as the main screen's keys change it */
bool        APP_ChannelMode(void) { return signal_holds_other() ? tuned_memory() >= 0 : s_mr; }
int         APP_Channel(void) { return signal_holds_other() ? tuned_memory() : s_mr ? s_ch : -1; }
const char *APP_ChannelName(void)
{
	if (!signal_holds_other())
		return s_ch_name;
	if (!mw_on_a())
		return s_side[s_active ^ 1u].name;
	return s_asc.reply_listen && gVfo.freq != s_asc.heard.rx ? "" : s_asc.heard.name;
}

void APP_SetChannelMode(bool mr)
{
	if (mr != s_mr)
		menu_change(M_MEM, 0);
	RADIO_Apply();
}

void APP_Step(int dir)                   /* the next channel, or a frequency step */
{
	if (s_mr)
		channel_show(ch_next(s_ch, dir));
	else
		freq_step(dir);
}

bool APP_TuneChannel(int n)              /* 0-based; false if the slot is empty */
{
	if (!s_xf_ok || n < 0 || n >= (int)CHANNEL_COUNT || CHANNEL_Next(n - 1, +1) != n)
		return false;
	s_mr = true;
	channel_show(n);
	return true;
}

bool APP_TuneFreq(uint32_t f)            /* VFO mode; false outside the receiver's range */
{
	if (!FREQ_OK(f))
		return false;
	if (s_mr)
		menu_change(M_MEM, 0);
	vfo_retune(f);
	RADIO_Apply();
	return true;
}

char         APP_Side(void) { return s_active ? 'B' : 'A'; }
const Vfo_t *APP_Vfo(void) { return s_peek ? &s_side[s_active].vfo : &gVfo; }
void         APP_OwnSide(void) { dw_end(); }

/* FREQ COPY's save, as the UV-K5's: the tone on receive and transmit, no shift, and (VFO) a step that fits. Called
 * while the app has the receiver: its leave tunes to the result. */
bool APP_CopySave(uint32_t f, uint16_t tone, int ch)
{
	Vfo_t keep = gVfo;

	if (!FREQ_OK(f))
		return false;
	gVfo.freq = f;
	gVfo.tx_freq = 0;
	gVfo.rx_only = false;
	gVfo.rx_tone = gVfo.tx_tone = tone;
	if (ch < 0) {
		s_mr = false;
		s_ch = -1;
		if (f % RADIO_Steps[gVfo.step])
			gVfo.step = f % 250u ? 2 : 0;    /* 6.25 or 2.5 kHz */
		return true;
	}
#if SETTINGS_ENABLE_SAVE
	if (s_xf_ok && ch < (int)CHANNEL_COUNT && channel_write(ch) == 0) {
		gVfo = keep;
		s_mr = true;
		channel_show(ch);
		return true;
	}
#endif
	gVfo = keep;
	return false;
}
static Screen_t s_app_from;              /* the menu or ABOUT (SYSTEM INFO): EXIT goes back there, else to the main screen */
static bool s_ptt_here;                  /* this PTT press transmits on the selected side (it left the spectrum) */

/* ---- receptions, for HEARD */
static struct {
	Reception_t h[HEARD_MAX];
	uint8_t n;
} s_heard __attribute__((section(".ram2.heard")));

typedef struct {
	uint32_t freq, end;
	int16_t ch;
	uint16_t duration;
	uint8_t peak;
} ActivityRecord_t;

#define RX_HISTORY_SIZE 48u
#define TX_HISTORY_SIZE 16u
static ActivityRecord_t s_last_rx[RX_HISTORY_SIZE] __attribute__((section(".ui_bss.activity")));
static ActivityRecord_t s_last_tx[TX_HISTORY_SIZE] __attribute__((section(".ui_bss.activity")));
static struct {
	uint32_t freq, start;
	int16_t ch;
	RadioState_t state;
	uint8_t peak;
} s_live_activity __attribute__((section(".ui_bss.activity")));
static struct {
	uint32_t freq, second;
	int16_t ch;
	uint8_t points[UI_HISTORY_POINTS];
} s_signal_history __attribute__((section(".ui_bss.activity")));

void APP_HeardClear(void)
{
	s_heard.n = 0;
	memset(s_last_rx, 0, sizeof s_last_rx);
	if (s_live_activity.state == RADIO_RX_OPEN)
		s_live_activity.state = RADIO_RX;
}

static void activity_finish(uint32_t now)
{
	bool tx = s_live_activity.state == RADIO_TX;
	ActivityRecord_t *table = tx ? s_last_tx : s_last_rx, *at = table;
	unsigned count = tx ? TX_HISTORY_SIZE : RX_HISTORY_SIZE;
	uint32_t duration = (now - s_live_activity.start) / 1000u;

	for (unsigned i = 0; i < count; i++) {
		ActivityRecord_t *e = &table[i];
		if (e->end && e->freq == s_live_activity.freq && e->ch == s_live_activity.ch) {
			at = e;
			break;
		}
		if (!e->end || (at->end && now - e->end > now - at->end))
			at = e;
	}
	*at = (ActivityRecord_t){ .freq = s_live_activity.freq, .end = now ? now : 1,
	                         .ch = s_live_activity.ch, .peak = s_live_activity.peak,
	                         .duration = (uint16_t)(duration > UINT16_MAX ? UINT16_MAX : duration) };
}

static const ActivityRecord_t *latest_activity(const ActivityRecord_t *table, unsigned count, uint32_t freq, int ch)
{
	const ActivityRecord_t *last = 0;
	for (unsigned i = 0; i < count; i++) {
		const ActivityRecord_t *entry = &table[i];
		if (entry->end && entry->freq == freq && (ch < 0 || entry->ch == ch) &&
		    (!last || gAppsUptimeMs - entry->end < gAppsUptimeMs - last->end))
			last = entry;
	}
	return last;
}

static uint32_t since_heard(uint32_t freq, int ch)
{
	const ActivityRecord_t *rx = latest_activity(s_last_rx, RX_HISTORY_SIZE, freq, ch);
	return rx ? rx->end : 0;
}

static UiActivity_t activity_view(uint32_t freq, int ch)
{
	const ActivityRecord_t *rx = latest_activity(s_last_rx, RX_HISTORY_SIZE, freq, ch);
	const ActivityRecord_t *tx = latest_activity(s_last_tx, TX_HISTORY_SIZE, freq, ch);

	return (UiActivity_t){ .rx_age = rx ? (gAppsUptimeMs - rx->end) / 1000u : UI_HISTORY_NONE,
	                        .tx_age = tx ? (gAppsUptimeMs - tx->end) / 1000u : UI_HISTORY_NONE,
	                        .rx_duration = rx ? rx->duration : 0, .tx_duration = tx ? tx->duration : 0,
	                        .peak = rx ? rx->peak : 0 };
}

static void single_activity(UiMain_t *v, uint32_t freq, int ch)
{
	v->activity = activity_view(freq, ch);
	if (v->single_view != SQ3A_VFO_GRAPH)
		return;
	if (freq != s_signal_history.freq || ch != s_signal_history.ch) {
		memset(v->graph, 0, sizeof v->graph);
		return;
	}
	memcpy(v->graph, s_signal_history.points, sizeof v->graph);
}

static void signal_history_tick(int tuned_ch, uint8_t sample)
{
	if (!s_vfo_focus && (!s_one || dual_watch())) {
		s_signal_history.freq = 0;
		return;
	}
	if (s_vfo_focus && s_peek && !s_peek_held)
		return;
	const Side_t *selected = &s_side[s_active ^ 1u];
	bool other = !s_vfo_focus && (s_peek || s_tx_swapped);
	uint32_t freq = other ? selected->vfo.freq : gVfo.freq, second = gAppsUptimeMs / 1000u;
	int ch = other ? (selected->mr ? selected->ch : -1) : tuned_ch;

	if (freq != s_signal_history.freq || ch != s_signal_history.ch) {
		memset(s_signal_history.points, 0, sizeof s_signal_history.points);
		s_signal_history.freq = freq;
		s_signal_history.ch = (int16_t)ch;
		s_signal_history.second = second - 1u;
	}
	uint32_t steps = second - s_signal_history.second;
	if (!steps)
		return;
	unsigned keep = steps < UI_HISTORY_POINTS ? UI_HISTORY_POINTS - steps : 0;
	unsigned i = 0;
	for (; i < keep; i++)
		s_signal_history.points[i] = s_signal_history.points[i + steps];
	for (; i < UI_HISTORY_POINTS - 1u; i++)
		s_signal_history.points[i] = 0;
	s_signal_history.points[UI_HISTORY_POINTS - 1u] = other ? 0 : sample;
	s_signal_history.second = second;
}

static void activity_tick(void)
{
	RadioState_t state = RADIO_State();
	int ch = tuned_memory();
	if (ch >= (int)CHANNEL_COUNT)
		ch = -1;
	if (state == RADIO_RX_OPEN && (RADIO_Probing() || RADIO_Parked() ||
	    (s_peek && mw_on_a() && !s_peek_held) ||
	    ((!gVfo.squelch || RADIO_MonitorOn()) && !RADIO_Carrier())))
		state = RADIO_RX;
	unsigned raw = state == RADIO_RX_OPEN ? RADIO_Rssi() : 0;
	uint8_t sample = raw ? (uint8_t)(raw >= 508u ? 255u : raw / 2u + 1u) : 0;
	if (state != s_live_activity.state || gVfo.freq != s_live_activity.freq || ch != s_live_activity.ch) {
		if (s_live_activity.state != RADIO_RX)
			activity_finish(gAppsUptimeMs);
		s_live_activity.freq = gVfo.freq;
		s_live_activity.ch = (int16_t)ch;
		s_live_activity.start = gAppsUptimeMs;
		s_live_activity.state = state;
		s_live_activity.peak = 0;
	}
	if (sample > s_live_activity.peak)
		s_live_activity.peak = sample;
	signal_history_tick(ch, sample);
}


bool APP_Heard(int i, Reception_t *h)
{
	if (i < 0 || i >= s_heard.n)
		return false;
	*h = s_heard.h[i];
	return true;
}

static void heard_tick(void)
{
	static uint32_t ms, freq;
	const Side_t *o = &s_side[s_active ^ 1u];
	int16_t ch = (int16_t)(s_peek && mw_on_a() ? s_asc.candidate.ch
	                      : s_peek ? (o->mr ? o->ch : -1) : s_mr ? s_ch : -1);
	Reception_t *h = &s_heard.h[0];

	if (freq != gVfo.freq || (s_peek && mw_on_a() && !s_peek_held)) {
		ms = 0;
		freq = gVfo.freq;
	}
	if (RADIO_State() != RADIO_RX_OPEN || RADIO_MonitorOn() || !gVfo.squelch) {
		ms = 0;
		return;
	}
	ms += APP_TICK_MS;
	if (ms < 500u)
		return;
	if (ms - APP_TICK_MS < 500u) {       /* long enough: a new one, unless it goes on within 5 s of the last */
		bool same = s_heard.n && h->freq == gVfo.freq && h->ch == ch && gAppsUptimeMs - h->end < 5000u;
		if (!same) {
			for (unsigned i = HEARD_MAX - 1u; i; i--)
				s_heard.h[i] = s_heard.h[i - 1u];
			if (s_heard.n < HEARD_MAX)
				s_heard.n++;
			h->freq = gVfo.freq;
			h->len_ms = 0;
		}
		h->len_ms += 500u;
		h->ch = ch;
		h->side = (uint8_t)(s_active ^ (s_peek ? 1u : 0u));
	} else if (h->freq == gVfo.freq)
		h->len_ms += APP_TICK_MS;
	h->end = gAppsUptimeMs;
}

/* ---- a call while an app is open (call_tick below): the app's top bar shows it. One that has the receiver is left for
 * the call with its picture kept (s_paused), and entered again after it. */
#define CALL_MS 5000u                    /* the bar, and the pause, last this long after the call */
static bool     s_paused, s_ptt_call;    /* s_ptt_call: PTT answers the call without leaving the app */
static uint16_t s_call_ms, s_pause_ms;

/* An app going on after it was left (apps.h APP_Background): its RAM is kept here and exchanged with the area the apps
 * share for each of its ticks. Not while the radio block or the scratch RAM is somebody else's. */
#define BG_RAM 256u
static const AppDef_t *s_bg, *s_leaving;
static void          (*s_bg_tick)(bool run);
static uint8_t         s_bg_again;       /* the app that lost its RAM: started again when that is free */
static bool            s_bg_runs;
static uint32_t        s_bg_ram[BG_RAM / 4u];

static void bg_swap(void)
{
	const ModHead_t *h = MODULES_HeadOf(s_bg);

	if (s_bg_mode)
		return;
	uint32_t *p = (uint32_t *)(uintptr_t)(h->data_start & ~3u), *e = (uint32_t *)(uintptr_t)h->bss_end, *k = s_bg_ram;

	while (p < e) {
		uint32_t v = *p;
		*p++ = *k;
		*k++ = v;
	}
}

/* platform/jl_sdk/fm_glue.c: whose an app's malloc is; builds without FM have no app heap, so these do nothing */
#if !APP_FM_ENABLE
uint8_t gAppHeapMark;
void FMGLUE_AppBlocks(uint32_t from, uint32_t to) { (void)from; (void)to; }
#else
extern uint8_t gAppHeapMark;
void FMGLUE_AppBlocks(uint32_t from, uint32_t to);
#endif
static void bg_run(bool run)
{
	if (!s_bg || (!run && !s_bg_runs))
		return;
	s_bg_runs = run;
	bg_swap();
	gAppHeapMark = 3u;
#if INPUT_ENABLE
	INPUT_Foreground(false);             /* the contacts are the open app's, not the background's (app/input.c) */
#endif
	SERIAL_Foreground(false);            /* nor has it a session on the cable (app/serial.c) */
	IO_Foreground(false);                /* nor the pins, the wire or the clock (app/io.c) */
	RF_Foreground(false);                /* nor the radio (app/rf.c) */
	APPDATA_Foreground(false);           /* nor the open app's bytes (app/appdata.c) */
	s_bg_tick(run);
#if INPUT_ENABLE
	INPUT_Foreground(true);
#endif
	SERIAL_Foreground(true);
	IO_Foreground(true);
	RF_Foreground(true);
	APPDATA_Foreground(true);
	gAppHeapMark = 2u;
	bg_swap();
}

void APP_BackgroundEnd(void)
{
	bg_run(false);
	if (s_bg)
		s_bg_again = MODULES_Id(s_bg);
	s_bg = 0;
	FMGLUE_AppBlocks(3, 0);              /* what it took and didn't give back */
}

const AppDef_t *APP_BackgroundDef(void) { return s_bg; }

void APP_Evicted(const AppDef_t *a)
{
	if (s_bg == a)
		APP_BackgroundEnd();
	if (s_news == a)
		s_news = 0;
	APPTX_End();                         /* it is out of the run slot: out of the air too (app/apptx.c) */
#if INPUT_ENABLE
	INPUT_Reset(a);                      /* and its contacts are the radio's again, not another app's (app/input.c) */
#endif
	SERIAL_Reset(a);                     /* and the cable is not its session any more (app/serial.c) */
	IO_Reset(a);                       /* the pins, the wire and the clock are the radio's again (app/io.c) */
	LIGHT_Reset(s_light_on);          /* the flashlight and LEDs off, the backlight as it was (app/light.c) */
	RF_Reset(a);
	APPDATA_Reset(a);                    /* nor does its record follow it out of the run slot (app/appdata.c) */
}

uint8_t *SCRATCH_Get(uint32_t *len)
{
	APP_BackgroundEnd();                 /* who had it */
	*len = SCRATCH_LEN;
	return gScratch;
}

bool APP_Background(void (*tick)(bool run))
{
	const ModHead_t *h = MODULES_HeadOf(s_leaving);

	if (s_bg || !h || (!s_bg_mode && h->bss_end - (h->data_start & ~3u) > BG_RAM))
		return false;
	s_bg = s_leaving;
	s_bg_tick = tick;
	s_bg_runs = true;
	return true;
}

static __attribute__((noinline)) void app_ports_reset(const AppDef_t *a)
{
	/* Its contacts are the radio's again whether it has gone or gone to the background: a background app has no
	 * contacts (app/input.c, and the owner is this app, so only its own end). What it keyed goes on only for one that
	 * keeps running there (app/apptx.c). */
#if INPUT_ENABLE
	INPUT_Reset(a);
#endif
	SERIAL_Reset(a);
	IO_Reset(a);                       /* the pins, the wire and the clock are the radio's again (app/io.c) */
	LIGHT_Reset(s_light_on);          /* the flashlight and LEDs off, the backlight as it was (app/light.c) */
	RF_Reset(a);
	APPDATA_Reset(a);                    /* its bytes stay in the flash, but not open to it any more (app/appdata.c) */
}

static void app_leave(const AppDef_t *a)
{
	repeater_listen(0);
	if (a && !s_paused) {
		s_leaving = a;
		a->leave();
		s_leaving = 0;
		if (s_bg == a)
			bg_swap();
	}
	app_ports_reset(a);
	if (s_peek && signal_meter(a) && RADIO_State() == RADIO_RX_OPEN)
		IO_LedRx(true);                   /* the call continues on B without reapplying the receiver */
	if (a && s_bg != a)
		APPTX_End();
	FMGLUE_AppBlocks(2, a && s_bg == a ? 3 : 0);   /* its memory: the background's now, or given back */
	s_paused = false;
}

/* DTMF that says which app what comes next is for: D, three digits made of its name, D */
static uint16_t app_code(const char *n)
{
	uint16_t h = 0;

	while (*n)
		h = (uint16_t)(h * 31u + (uint8_t)*n++);
	return h % 1000u;
}

/* FIND HUB (app/findhub.c) sends for 5 s every minute in the background: its busy() is that tick, its leave() ends it.
 * Not while the FM receiver, another Bluetooth app or an app that listens by itself needs the radio block or the time. */
uint32_t gFindHub[FINDHUB_LEN / 4u] MODULE_VAR(gFindHub);

/* an app that needs the radio block (or is being written): those of the Bluetooth menu, the FM radio and UPDATE */
static bool bt_app(const AppDef_t *a)
{
	const ModHead_t *h = MODULES_HeadOf(a);

	return a && (h ? (h->flags & MOD_F_BT) != 0 : true);
}

static void find_free(const AppDef_t *but)
{
#ifdef MOD_FINDHUB                       /* FIND HUB is an app of the apps repo since 2026-12-03 */
	const AppDef_t *f = BT_LE_ENABLE ? MODULES_Find(MOD_FINDHUB) : 0;
#else
	const AppDef_t *f = 0;
#endif

	if (f && f != but)
		f->leave();
	if (but && !bt_app(but))
		return;
	bg_run(false);
#if MON_ENABLE
	if (gMonBt && (!but || !MODULES_Id(but)) && but != &APP_UPDATE)   /* FM: the same radio block */
		BT_Init(0);
#endif
}

/* The active side's mode: its app entered as that mode (gAppMode) and left to go on in the background. Ended when another
 * app opens, the side, its mode or its frequency changes, or the radio does something else (sends, scans, dual watch, the
 * FM receiver); started again 3 s later at most. */
static void mode_stop(void)
{
	if (s_bg_mode && s_bg)
		APP_BackgroundEnd();
	if (s_bg_mode)
		s_bg_again = 0;                  /* not started again as an app */
	s_bg_mode = false;
	s_mode_run = 0;
}

/* why the mode doesn't run, once on the main screen (the side still shows the mode's name, so silence needs a reason) */
static void mode_why(const char *why)
{
	if (why && why != s_mode_why && s_screen == SCREEN_MAIN)
		APP_ModeSay(why, COLOR_WARN);
	s_mode_why = why;
}

static void mode_tick(void)
{
	uint16_t want = s_mode[s_active];
	bool ok = want && !s_app && !s_paused && !BCAST_On() && !gVfo.wfm && RADIO_State() != RADIO_TX && !SCAN_Active() && !s_tscan
	          && !s_dw_runs && !s_peek;
	const AppDef_t *a;
	const char *why;

	if (s_mode_run && (!ok || want != s_mode_run || gVfo.freq != s_mode_freq || !s_bg))
		mode_stop();
	if (want && dual_watch() && s_dw_said != want && s_screen == SCREEN_MAIN && mode_name(want)) {
		static char t[22];               /* a mode keeps its side: dual watch waits, and the bottom line says so */
		char *o = t;
		for (const char *q = "DW PAUSED: "; *q; ) *o++ = *q++;
		for (const char *q = mode_name(want); *q && o < t + 21; ) *o++ = *q++;
		*o = 0;
		APP_ModeSay(t, COLOR_WARN);
		s_dw_said = want;
	} else if (!want || !dual_watch())
		s_dw_said = 0;
	if (!want)
		s_mode_why = 0;
	else if (!s_app && !s_paused && RADIO_State() != RADIO_TX)   /* what keeps it off for longer than a moment */
		mode_why(SCAN_Active() || s_tscan ? "MODE OFF: SCANNING" : gVfo.wfm || BCAST_On() ? "MODE OFF: FM RADIO" : s_mode_why);
	if (!ok || s_mode_run || (s_mode_try && gAppsUptimeMs - s_mode_try < 3000u))
		return;
	s_mode_try = gAppsUptimeMs ? gAppsUptimeMs : 1u;
	if (!(a = MODULES_Find((uint8_t)want))) {
		mode_why("MODE APP NOT THERE");
		return;
	}
	if (!(a = MODULES_Ready(a, &why))) {
		mode_why(why);                   /* "UPDATE WAITING", "APP IS DAMAGED", ... */
		return;
	}
	if (s_bg)                            /* one app in the background: the mode */
		APP_BackgroundEnd();
	s_bg_again = 0;
	AUDIO_Release();                     /* the wire is the mode's */
	gAppMode = gVfo.freq;
	gAppModeIdx = want >> 8;
	s_bg_mode = true;
	MODULES_Open(a);
	a->enter();
	app_leave(a);
	gAppMode = 0;
	if (s_bg == a) {
		s_mode_run = want;
		s_mode_freq = gVfo.freq;
		s_mode_why = 0;
	} else {
		s_bg_mode = false;
		mode_why("MODE DID NOT START");
	}
}

/* An app of the external flash is copied where it can run first. 0: it can't, and the screen says why */
static const AppDef_t *app_ready(const AppDef_t *a)
{
	const char *why;
	ModRow_t r;

	if (s_app || s_paused)               /* never what is open */
		return MODULES_HeadOf(a) || !MODULES_RowOf(a, &r) ? a : 0;
	a = MODULES_Ready(a, &why);
	if (!a) {
		note(why, COLOR_WARN);
		s_menu_say = why;
		s_redraw = true;
		RADIO_Beep(400, 120);
	}
	return a;
}

static int16_t s_signal_reference;
static uint8_t s_signal_zoom;           /* radius, in dB: 0, 6 or 3 */
static bool s_signal_details __attribute__((section(".ui_bss.activity")));
static UiActivity_t s_signal_last_details __attribute__((section(".ui_bss.activity")));

static void signal_view_reset(void)
{
	s_signal_freq = 0;
	s_signal_zoom = 0;
	s_signal_details = false;
}

static AppsResult_t signal_view_key(KEY_Code_t key)
{
	if (key == KEY_EXIT)
		return APPS_EXIT;
	if (key == KEY_EQUALS) {
		s_signal_details = !s_signal_details;
		if (!s_signal_details)
			s_signal_freq = 0;
		s_redraw = true;
		return APPS_STAY;
	}
	if (s_signal_details)
		return APPS_STAY;
	uint8_t zoom = s_signal_zoom;
	if (key == KEY_ACT_UP)
		zoom = !zoom ? 6u : 3u;
	else if (key == KEY_ACT_DOWN)
		zoom = zoom == 3u ? 6u : 0u;
	if ((!s_signal_zoom && zoom) || (key == KEY_ACT_MENU && zoom)) {
		s_signal_reference = s_signal_level.shown;
		s_redraw = true;
	}
	if (zoom != s_signal_zoom) {
		s_signal_zoom = zoom;
		s_redraw = true;
	}
	return APPS_STAY;
}

static AppsResult_t signal_view_tick(bool full)
{
	uint8_t side = s_active ^ s_peek;
	bool retuned = s_signal_freq != gVfo.freq || s_signal_side != side;
	if (s_signal_details) {
		UiActivity_t a = activity_view(gVfo.freq, tuned_memory());
		const UiActivity_t *old = &s_signal_last_details;
		if (full || retuned || a.rx_duration != old->rx_duration || a.tx_duration != old->tx_duration ||
		    a.peak != old->peak || (a.rx_age == UI_HISTORY_NONE) != (old->rx_age == UI_HISTORY_NONE) ||
		    (a.tx_age == UI_HISTORY_NONE) != (old->tx_age == UI_HISTORY_NONE))
			UI_ActivityView(&a);
		s_signal_last_details = a;
		s_signal_freq = gVfo.freq;
		s_signal_side = side;
		return APPS_STAY;
	}
	int16_t previous = s_signal_level.shown;
	int16_t half_dbm = UI_DisplayHalfDbm(&s_signal_level, (int16_t)((int)RADIO_Rssi() - 320),
	                                    gAppsUptimeMs, gSq3a.signal_window, retuned);
	s_signal_freq = gVfo.freq;
	s_signal_side = side;
	if (retuned)
		s_signal_reference = half_dbm;
	if (full || retuned || half_dbm != previous)
		UI_SignalView(gVfo.freq, (char)('A' + side), half_dbm, previous, s_signal_reference, s_signal_zoom,
		              full || retuned);
	return APPS_STAY;
}

static uint8_t signal_rate(void) { return gSq3a.signal_window; }

static bool signal_rate_save(uint8_t window)
{
	return window <= SQ3A_SIGNAL_WINDOW_MAX && set_setting(menu_setting(M_SIGNAL_RATE), window);
}

static void signal_activity(void)
{
	UiActivity_t a = activity_view(gVfo.freq, tuned_memory());
	UI_ActivityView(&a);
}

const SignalFeature_t SIGNAL_FEATURE = {
	.size = sizeof(SignalFeature_t), .rev = SIGNAL_FEATURE_REV,
	.rate = signal_rate, .save = signal_rate_save, .activity = signal_activity,
};

const AppDef_t APP_SIGNAL_VIEW = {
	.name = "SIGNAL LEVEL", .enter = signal_view_reset, .leave = signal_view_reset,
	.key = signal_view_key, .tick = signal_view_tick,
	.help = "UP/DN  ZOOM\nMENU  SET REFERENCE\n=  RX/TX HISTORY\nEXIT  BACK",
};

static const char SIGNAL_VIEW_HELP_PL[] =
	"UP/DN  ZBLI" PL_Z_DOT "ENIE\nMENU  USTAW ODN.\n=  HISTORIA RX/TX\nEXIT  WR" PL_O PL_C;

static __attribute__((noinline)) void app_ports_open(const AppDef_t *a)
{
#if INPUT_ENABLE
	INPUT_Open(a);
#endif
	SERIAL_Open(a);
	IO_Open(a);
	RF_Open(a);
	APPDATA_Open(a);
}

static __attribute__((noinline)) void app_suspend(void)
{
	const AppDef_t *a = s_app;

	TEXT_End();
	a->leave();
	app_ports_reset(a);
	s_paused = true;
}

static void app_open(const AppDef_t *a)
{
	ModRow_t r;

	if (signal_meter(a))
		a = MODULES_Find(MOD_STD_SIGNAL);
	mode_stop();                         /* its RAM is the apps' */
	AUDIO_Release();                     /* the wire is the app's, if it wants it */
	if (!a) {                            /* not in this radio */
		note("APP NOT INSTALLED", COLOR_WARN);
		RADIO_Beep(400, 120);
		return;
	}
	if (!s_app && !MODULES_HeadOf(a) && MODULES_RowOf(a, &r))
		UI_PrintPadded(UI_Local("OPENING..."), 2, 118, COLOR_INFO, COLOR_BG, 21);
	if (!(a = app_ready(a)))
		return;
	s_paused = false;
	find_free(a);
	if (a == &APP_UPDATE)
		APP_BackgroundEnd();
	sweep_end();                         /* before the app takes the receiver */
	BCAST_Stop();                        /* an app has the receiver (and the FM radio app the FM block) to itself */
	if (!(s_peek && s_peek_held && RADIO_State() == RADIO_RX_OPEN && RADIO_Carrier() && signal_meter(a)))
		dw_end();
	SCAN_Stop();
	tscan_stop();
	RADIO_Monitor(false);
	s_app_from = s_screen;
	s_app = a;
	s_call_app = 0;
	if (s_news == a)
		s_news = 0;
	if (s_bg_again && s_bg_again == MODULES_Id(a))
		s_bg_again = 0;
	if (s_bg == a) {                     /* as it was left */
		bg_swap();
		s_bg = 0;
	} else
		MODULES_Open(a);
#if INPUT_ENABLE
	/* An app may claim the PTT contacts: set their pull-ups again (a paddle plugged in at power-on lost them). */
	GPIO_ConfigInput(PIN_PTT, true);
	GPIO_ConfigInput(PIN_PTT2, true);
#endif
	app_ports_open(a);
	LAUNCH_Opening(a);                   /* a message another app left for it (app/launch.c) */
	app_text_scope(a);
	a->enter();
	go(SCREEN_APP);
}

/* "D123D" heard on the main screen: the app it is for, for half a minute if nothing comes */
static void call_app(const char *d)
{
	ModRow_t r;
	unsigned n = 0;

	if (d[0] != 'D' || d[4] != 'D' || s_screen != SCREEN_MAIN || s_app || SCAN_Active() || s_tscan)
		return;
	for (int i = 1; i < 4; i++)
		n = n * 10u + (unsigned)(d[i] - '0');
	for (int i = 0; MODULES_Row(i, &r); i++) {
		if (!(r.shelf ? (r.flags & MOD_F_CALL) != 0 : r.def->ptt_stays) || app_code(r.name) != n)
			continue;
		if (s_peek) {                    /* the other side's */
			dw_end();
			side_switch();
		}
		app_open(r.def);
		if (!s_app)
			return;
		s_call_app = 30000;
		sleep_wake();
		light_wake();
		return;
	}
}

#if MON_ENABLE
#define PAIR_MS 120000u
#define PAIR_DISCONNECT_MS 8000u
typedef enum { PAIR_CLOSED, PAIR_DONE, PAIR_FAILED, PAIR_SEARCH, PAIR_WAIT, PAIR_PIN,
               PAIR_CONFIRM, PAIR_DISCONNECTING, PAIR_DISCONNECT_FAILED, PAIR_LINK_LOST } PairScreen_t;
static uint32_t s_pair_ms;               /* the deadline for the current phase */
static uint8_t s_pair_result;
static bool s_pair_started;

static void bt_pair_start(void)
{
	s_bt_on = gMonBt = 1;
	BT_SetPairable(true);
	s_pair_ms = gAppsUptimeMs + PAIR_MS;
	s_pair_result = PAIR_CLOSED;
	s_pair_started = false;
}

#if BT_LE_ENABLE
static void bt_pair_request(void)
{
	BT_PairState_t state = BT_PairState();
	if (s_screen == SCREEN_BT_PAIR && s_pair_result == PAIR_DISCONNECTING)
		return;
	if (BT_Pairable() && (state == BT_PAIR_PAIRING || (s_pair_started && state == BT_PAIR_PAIRED)))
		return;  /* MENU during an attempt keeps its current PIN and link. */
	if (BT_Pairable() && state == BT_PAIR_LINK) {
		if (s_screen != SCREEN_BT_PAIR)
			return;
		BT_SetPairable(false);  /* MENU retries an unpaired link that has yet to ask for a PIN. */
		state = BT_PairState();
	}
	if ((s_screen == SCREEN_BT_PAIR && s_pair_result == PAIR_CONFIRM) || state == BT_PAIR_DISCONNECTING) {
		BT_Disconnect();
		s_pair_result = PAIR_DISCONNECTING;
		s_pair_ms = gAppsUptimeMs + PAIR_DISCONNECT_MS;
	} else if (state == BT_PAIR_PAIRED || state == BT_PAIR_LINK) {
		BT_SetPairable(false);
		s_pair_result = PAIR_CONFIRM;
	} else {
		bt_pair_start();
	}
}
#endif

/* Preserve the local power switch's pairing shortcut. Remote settings must not open the window. */
static void bt_switch(void)
{
	gMonBt = s_bt_on;
	if (s_bt_on && KEYBOARD_Poll() != KEY_INVALID) {
		bt_pair_start();
		note("PAIR YOUR PHONE NOW", COLOR_INFO);
	} else if (!s_bt_on) {
		BT_SetPairable(false);
		if (!bt_app(s_app))
			BT_Init(0);
	}
}

/* BT SERIAL and BT CHIRP have their own pairing display. */
static void bt_pair_tick(void)
{
	static char pin[12] = "CODE ";
	static bool shown;
	bool theirs = s_app && (s_app == MODULES_Find(MOD_BTSERIAL) || s_app == MODULES_Find(MOD_BTCHIRP));
	uint8_t mode = BT_SERIAL_NAMED;
	if (gMonBt && !theirs)
		mode = gSq3a.ble_compat ? BT_SERIAL_PAIRED_STABLE : BT_SERIAL_PAIRED_RPA;
	BT_SerialMode(mode);
	if (theirs)
		return;
	BT_PairState_t state = BT_PairState();
	if (s_screen == SCREEN_BT_PAIR && s_pair_result == PAIR_DISCONNECTING) {
		if (state == BT_PAIR_NONE)
			bt_pair_start();
		else if ((int32_t)(gAppsUptimeMs - s_pair_ms) >= 0)
			s_pair_result = PAIR_DISCONNECT_FAILED;
	} else if (s_screen == SCREEN_BT_PAIR && s_pair_result == PAIR_CONFIRM && state == BT_PAIR_NONE) {
		bt_pair_start();
	}
	if (BT_Pairable()) {
		if (BT_NewBond()) {
			s_pair_result = PAIR_DONE;
			note("PHONE PAIRED", COLOR_ACCENT);
			BT_SetPairable(false);
		} else if (state == BT_PAIR_FAILED) {
			s_pair_result = PAIR_FAILED;
			BT_SetPairable(false);
		} else if (s_pair_started && (state == BT_PAIR_NONE || state == BT_PAIR_DISCONNECTING)) {
			s_pair_result = PAIR_LINK_LOST;
			BT_SetPairable(false);
		} else if (state == BT_PAIR_PAIRING && !s_pair_started) {
			/* A phone found just before the discovery window closed still gets time to enter its PIN. */
			s_pair_started = true;
			s_pair_ms = gAppsUptimeMs + PAIR_MS;
		} else if (s_screen == SCREEN_BT_PAIR && state == BT_PAIR_PAIRED && !s_pair_started) {
			s_pair_result = PAIR_CONFIRM;
			BT_SetPairable(false);
		} else if ((int32_t)(gAppsUptimeMs - s_pair_ms) >= 0) {
			s_pair_result = PAIR_CLOSED;
			BT_SetPairable(false);
		}
	}
	if (s_screen == SCREEN_BT_PAIR) {
		if (BT_Pairable() || s_pair_result == PAIR_CONFIRM || s_pair_result == PAIR_DISCONNECTING) {
			light_wake();
			sleep_wake();
		}
		return;
	}
	int32_t pk = BT_Pairable() ? BT_Passkey() : -1;
	if (pk >= 0) {                       /* typed on the phone */
		for (int i = 10; i >= 5; i--, pk /= 10)
			pin[i] = (char)('0' + pk % 10);
		const char *prefix = UI_Local("CODE ");
		for (unsigned i = 0; i < 5u; i++)
			pin[i] = prefix[i];
		note(pin, COLOR_WARN);
		sleep_wake();
		light_wake();
		if (!shown && s_app)
			app_close(APPS_EXIT);
		if (!shown && s_screen != SCREEN_MAIN)
			go(SCREEN_MAIN);
		shown = true;
	} else if (shown) {
		shown = false;
		if (s_note == pin)
			s_note_ms = 0;
	}
}

#if BT_LE_ENABLE
static void draw_bt_pair(bool full)
{
	static int32_t shown_pin;
	static uint8_t shown_phase, shown_seconds;
	bool pairing = BT_Pairable();
	int32_t pin = pairing ? BT_Passkey() : -1;
	BT_PairState_t state = pairing ? BT_PairState() : BT_PAIR_NONE;
	PairScreen_t phase = (PairScreen_t)s_pair_result;
	if (pairing)
		phase = pin >= 0 ? PAIR_PIN : state == BT_PAIR_PAIRING || state == BT_PAIR_PAIRED ? PAIR_WAIT : PAIR_SEARCH;
	uint8_t seconds = pairing ? (uint8_t)((s_pair_ms - gAppsUptimeMs + 999u) / 1000u) : 0;
	bool changed = full || phase != shown_phase || pin != shown_pin;
	char value[7];

	if (full) {
		ST7735S_FillRect(0, 0, 128, 128, COLOR_BG);
		UI_TitleBar(UI_Local("BT PAIRING"), 0);
		about_line(UI_Local("BT DEVICE NAME"), 19, COLOR_DIM);
		about_line(gRadioName, 31, COLOR_TEXT);
		ST7735S_FillRect(7, 45, 114, 1, COLOR_BAR);
	} else if (changed)
		ST7735S_FillRect(0, 49, 128, 59, COLOR_BG);
	if (changed) {
		shown_phase = (uint8_t)phase;
		shown_pin = pin;
		if (phase == PAIR_PIN) {
			for (int i = 5; i >= 0; i--, pin /= 10)
				value[i] = (char)('0' + pin % 10);
			value[6] = 0;
			about_line(UI_Local("ENTER PIN ON DEVICE"), 52, COLOR_INFO);
			UI_PrintString(value, 28, 70, COLOR_ACCENT, COLOR_BG, 2);
		} else if (phase == PAIR_CONFIRM) {
			about_line(UI_Local("ACTIVE BT LINK"), 54, COLOR_INFO);
			about_line(UI_Local("DISCONNECT TO PAIR?"), 71, COLOR_TEXT);
		} else {
			static const char *const labels[] = { [PAIR_CLOSED] = "BT PAIRING CLOSED", [PAIR_DONE] = "DEVICE PAIRED",
				[PAIR_FAILED] = "BT PAIR FAILED", [PAIR_SEARCH] = "FIND RADIO VIA BLE", [PAIR_WAIT] = "PAIRING IN PROGRESS",
				[PAIR_DISCONNECTING] = "DISCONNECTING BT", [PAIR_DISCONNECT_FAILED] = "BT DISCONNECT FAILED",
				[PAIR_LINK_LOST] = "BT LINK LOST" };
			about_line(UI_Local(labels[phase]), pairing ? 59 : 65,
			           phase == PAIR_DONE ? COLOR_ACCENT : phase == PAIR_CLOSED ? COLOR_DIM : COLOR_INFO);
		}
		ST7735S_FillRect(0, 111, 128, 17, COLOR_BG);
		about_line(UI_Local(phase == PAIR_CONFIRM ? "MENU YES  EXIT NO" :
		                    phase == PAIR_PIN || phase == PAIR_WAIT || phase == PAIR_DISCONNECTING ? "EXIT CANCEL" :
		                    "MENU AGAIN  EXIT"), 115, COLOR_DIM);
	}
	if (pairing && (changed || seconds != shown_seconds)) {
		char *end = put_num(value, seconds);
		copy_text(end, " s", 3);
		UI_PrintPadded(value, 49, phase == PAIR_PIN ? 94 : 77, COLOR_TEXT, COLOR_BG, 5);
	}
	shown_seconds = seconds;
}

static void remember_bt_device(void)
{
#if SETTINGS_ENABLE_SAVE
	static uint32_t last;
	uint32_t id = BTLE_LinkInfo().bond_id;
	if (id != last && (!id || (gAppsFlashOk && RADIO_State() != RADIO_TX && !UPD_Busy() && !REMSET_Busy()))) {
		if (id)
			SQ3A_BtRemember(id);
		last = id;
	}
#endif
}
#endif
#else
static void bt_switch(void) {}
#endif

unsigned APP_BtDevices(BtLeLinkInfo_t *link, uint32_t *ids)
{
	if (link) {
#if BT_LE_ENABLE
		*link = BTLE_LinkInfo();
#else
		*link = (BtLeLinkInfo_t){ 0 };
#endif
	}
	if (ids)
		return gAppsFlashOk ? SQ3A_BtList(ids) : 0;
	return s_menu_sel == M_BT_LINK ? 0u : s_menu_sel == M_BT_BONDS ? 1u : 2u;
}

/* the remote control's link, and the app in the background */
static void bg_tick(void)
{
	bool taken = BCAST_On() || bt_app(s_app);
#if MON_ENABLE
	static uint32_t alone;

	if (BT_IsConnected() || taken)
		alone = gAppsUptimeMs;
	bt_pair_tick();
#if BT_ROW
	remember_bt_device();
#endif
	if (gMonBt && (!taken || s_app == &APP_UPDATE)) {
		if (gMonBt == 2 && gAppsUptimeMs - alone > 300000u)   /* on by itself, and off by itself */
			gMonBt = 0;
		BT_Init(gMonBt ? MON_BtReceive : 0);
	}
	if (gMonBt < 2 && gMonBt != s_bt_on && !CRASH_Safe())   /* BT SERIAL's 9 */
		s_bt_on = gMonBt;
#endif
	if (s_bg)
		bg_run(!taken);
	else if (s_bg_again && !s_app && !taken) {
		const AppDef_t *a = MODULES_Find(s_bg_again);
		s_bg_again = 0;
		if (a && (a = app_ready(a)) != 0) {
			MODULES_Open(a);
			a->enter();
			app_leave(a);
		}
	}
	if (s_call_app && s_app && (s_call_app = s_call_app > APP_TICK_MS ? (uint16_t)(s_call_app - APP_TICK_MS) : 0) == 0)
		app_close(APPS_EXIT);
}

/* the app is done: its result says where to go */
static void app_close(AppsResult_t r)
{
	const AppDef_t *a = s_app;

	s_app = 0;
	TEXT_End();                          /* a field it was typing in is gone */
	app_leave(a);
	if (r == APPS_MAIN) {
		go(SCREEN_MAIN);
	} else if (r == APPS_TUNE) {         /* the VFO on that frequency (VFO mode, no shift) */
		s_mr = false;
		s_ch = -1;
		gVfo.tx_freq = 0;
		gVfo.rx_only = false;
		vfo_retune(gAppsTune);
		RADIO_Apply();
		go(SCREEN_MAIN);
	} else if (r == APPS_CHANNEL && gAppsChannel >= 0) {
		s_mr = true;
		channel_show(gAppsChannel);
		go(SCREEN_MAIN);
	} else if (r == APPS_CHANNEL || r == APPS_EXIT)
		go(a != 0 && (s_app_from == SCREEN_MENU || s_app_from == SCREEN_ABOUT || s_app_from == SCREEN_QUICK)
		   ? s_app_from : SCREEN_MAIN);
}

static void menu_open(int sec, int id);
static void menu_find_start(void);
static void help_open(void);
static void quick_open(void);

static void battery_cal_confirm(void)
{
	if (!s_menu_edit) {
		s_bat_action = BAT_CAL_FULL;
		s_menu_edit = 1;
		return;
	}
	if (s_bat_action == BAT_CAL_MANUAL) {
		s_bat_action = BAT_CAL_INPUT;
		s_bat_percent = BAT_CAL_EMPTY;
		return;
	}
	uint8_t old_full = gSq3a.battery_full, old_ref = gSq3a.battery_ref, old_percent = gSq3a.battery_ref_percent;
	uint8_t full = old_full, ref = old_ref, percent = old_percent;
	if (s_bat_action == BAT_CAL_RESET) {
		full = 100u;
		ref = percent = 0;
	} else if (s_bat_action == BAT_CAL_FULL || s_bat_percent == 100u) {
		full = BATTERY_Percent();
		if (full < SQ3A_BAT_FULL_MIN) {
			s_menu_say = "BATTERY BELOW 80%";
			return;
		}
		if (ref >= full)
			ref = percent = 0;
	} else {
		if (s_bat_percent > 100u) {
			s_menu_say = s_bat_percent == BAT_CAL_EMPTY ? "ENTER PERCENT" : "MAX 100%";
			return;
		}
		ref = BATTERY_Percent();
		if (!ref || ref >= full) {
			s_menu_say = "PARTIAL CHARGE ONLY";
			return;
		}
		percent = (uint8_t)s_bat_percent;
	}
	if (full != old_full || ref != old_ref || percent != old_percent) {
		gSq3a.battery_full = full;
		gSq3a.battery_ref = ref;
		gSq3a.battery_ref_percent = percent;
		if (!SETTINGS_ENABLE_SAVE || !gAppsFlashOk || !SQ3A_Save()) {
			gSq3a.battery_full = old_full;
			gSq3a.battery_ref = old_ref;
			gSq3a.battery_ref_percent = old_percent;
			s_menu_say = "SAVE FAILED";
			return;
		}
	}
	s_menu_edit = 0;
	s_redraw = true;
}

/* MENU on a row: rows that act at once, rows that ask first (SAVE CH, DEL CH), or edit with UP/DOWN. */
static __attribute__((noinline)) void menu_enter(void)
{
	if (s_mr && (s_menu_sel == M_SHIFT || s_menu_sel == M_OFFSET)) {
		if (gVfo.rx_only)
			s_menu_say = "RX ONLY";
		else if (!s_menu_edit) {
			s_edit_shift = (int8_t)vfo_shift();
			s_edit_offset = vfo_offset();
			s_ch_typed = false;
			s_menu_edit = 1;
		} else if (shift_too_large(s_edit_shift, s_edit_offset))
			s_menu_say = "SET OFFSET FIRST";
		else if (!channel_shift(s_edit_shift, s_edit_offset))
			s_menu_edit = 0;
		else
			s_menu_say = "CHANNEL SAVE FAILED";
		return;
	}
	if (s_menu_sel >= M_APP0) {
		app_open(menu_app(s_menu_sel));
		return;
	}
	switch (s_menu_sel) {
	case M_QUICK:
		quick_open();
		return;
#if BT_ROW
	case M_BT_LINK: case M_BT_BONDS:
		app_open(MODULES_Find(MOD_STD_BTINFO));
		return;
	case M_BT_PAIR:
		if (KEYBOARD_Poll() == KEY_INVALID)
			s_menu_say = "PRESS IT ON THE RADIO";
		else {
			bt_pair_request();
			go(SCREEN_BT_PAIR);
		}
		return;
#endif
#if KEYTEST_ENABLE
	case M_KEYTEST:
		KEYTEST_Run();
		s_redraw = true;
		return;
#endif
	case M_FIND_MENU:
		menu_find_start();
		return;
	case M_HELP_KEYS:
		help_open();
		return;
	case M_ABOUT:
		go(SCREEN_ABOUT);
		return;
	case M_TASKS:
		if (MODULES_Find(MOD_TASKS))
			app_open(MODULES_Find(MOD_TASKS));
		return;
	case M_BTNMAP:
		menu_open(SEC_MAP, M_EQ_PRESS);
		return;
	case M_BATCAL:
		battery_cal_confirm();
		return;
	case M_SQL_ADV:
		menu_open(SEC_RX_MORE, M_SQL_DIP);
		return;
	case M_SQL_RESET:
		if (s_menu_edit) {
			bool saved = replace_squelch(RADIO_SquelchStandard);
			s_menu_say = saved ? "STANDARD" : "SAVE FAILED";
		}
		s_menu_edit = !s_menu_edit;
		return;
	case M_SLEEPNOW:
		s_sleep_now = true;              /* sleep_tick sleeps once MENU is let go */
		go(SCREEN_MAIN);
		return;
	case M_NAME: case M_CHNAME:
#if SETTINGS_ENABLE_SAVE
		if (!s_xf_ok || (s_menu_sel == M_CHNAME && (!s_mr || s_ch < 0))) {
			RADIO_Beep(400, 120);
			return;
		}
		if (!s_menu_edit) {                  /* start: typing after the name as it is (ui/textentry.h) */
			const char *was = s_menu_sel == M_NAME ? gRadioName : s_ch_name;
			int k = 0;
			for (; k < 12 && was[k]; k++)
				s_name_buf[k] = was[k];
			s_name_buf[k] = 0;
			TEXT_Start(&s_name_te, s_name_buf, 12, TEXT_NAME);
			s_name_cur = (int8_t)(k < 12 ? k : 11);
			s_menu_edit = 1;
			return;
		}
		TEXT_End();
		s_menu_edit = 0;                     /* MENU again: save it (trailing spaces dropped) */
		if (put_name(s_menu_sel, s_name_buf))
			note("SAVE FAILED", COLOR_TX);
		else
			note("NAME SAVED", COLOR_ACCENT);
#else
		RADIO_Beep(400, 120);
#endif
		return;
	case M_FREQ:
		if (s_menu_edit && s_freq_n) {       /* digits typed but not all 6: the rest are 0, as on the main screen */
			uint32_t khz = s_freq_khz;
			for (int k = s_freq_n; k < 6; k++)
				khz *= 10u;
			s_freq_n = 0;
			if (FREQ_OK(khz * 100u)) {
				vfo_retune(khz * 100u);
				RADIO_Apply();
			} else
				RADIO_Beep(400, 120);
		}
		s_freq_n = 0;
		s_menu_edit = !s_menu_edit;
		return;
	case M_SCAN:
		go(SCREEN_MAIN);
		key_action(KA_SCAN);
		return;
	case M_SCANLIST:
		key_action(KA_SCAN_LIST);
		return;
	case M_TSCAN:
		tscan_start();
		go(SCREEN_MAIN);
		return;
#if SETTINGS_ENABLE_SAVE
	case M_CHSAVE:
		if (!s_xf_ok) {
			RADIO_Beep(400, 120);
			return;
		}
		if (!s_menu_edit) {
			s_ch_pick = s_mr && s_ch >= 0 ? s_ch : first_free_channel();
			s_ch_typed = false;
			s_menu_edit = 1;
			return;
		}
		s_menu_edit = 0;
		if (channel_write(s_ch_pick) == 0) {
			static char text[22];
			copy_text(text, UI_Local("CHANNEL SAVED"), sizeof text - 4u);
			char *p = text;
			while (*p)
				p++;
			*p++ = ' ';
			UI_FormatDec(p, (unsigned)s_ch_pick + 1u, 3);
			note(text, COLOR_ACCENT);
			if (s_mr && s_ch_pick == s_ch)
				channel_show(s_ch);
		} else
			note("CHANNEL SAVE FAILED", COLOR_TX);
		go(SCREEN_MAIN);
		return;
	case M_CHDEL:
		if (!s_mr || s_ch < 0) {
			RADIO_Beep(400, 120);
			return;
		}
		if (!s_menu_edit) {
			s_menu_edit = 1;
			return;
		}
		s_menu_edit = 0;
		if (CHANNEL_Delete((uint16_t)s_ch) == 0) {
			int n = CHANNEL_Next(s_ch, +1);
			note("CHANNEL DELETED", COLOR_WARN);
			if (n >= 0)
				channel_show(n);
			else {                           /* no channel left: back to VFO */
				s_mr = false;
				s_ch = -1;
				gVfo.tx_freq = 0;
				gVfo.rx_only = false;
				RADIO_Apply();
			}
		} else
			note("DELETE FAILED", COLOR_TX);
		go(SCREEN_MAIN);
		return;
	case M_SCANADD: {
		Channel_t c;
		if (!s_mr || s_ch < 0 || !CHANNEL_Load((uint16_t)s_ch, &c)) {
			RADIO_Beep(400, 120);
			return;
		}
		if (!gSq3a.menu_details) {
			if (!scan_add_set((unsigned)s_ch, &c, !c.scan))
				note("SAVE FAILED", COLOR_TX);
		} else if (!s_menu_edit) {
			s_scan_add_edit = c.scan;
			s_menu_edit = 1;
		} else if (c.scan == s_scan_add_edit || scan_add_set((unsigned)s_ch, &c, s_scan_add_edit))
			s_menu_edit = 0;
		else
			s_menu_say = "SAVE FAILED";
		return;
	}
#else
	case M_CHSAVE: case M_CHDEL: case M_SCANADD:
		RADIO_Beep(400, 120);
		return;
#endif
	case M_MENU_VERSION: case M_MENU_NUMBER: case M_DW_RESUME: {
		const SetItem_t *it = menu_setting(s_menu_sel);
		if (!s_menu_edit) {
			s_pref_edit = *it->var;
			s_menu_edit = 1;
		} else if ((s_pref_edit == *it->var || s_menu_sel == M_DW_RESUME || gAppsFlashOk) &&
		           set_setting(it, s_pref_edit))
			s_menu_edit = 0;
		else
			s_menu_say = "SAVE FAILED";
		return;
	}
	default:
		s_menu_edit = !s_menu_edit;
		s_freq_n = 0;
		s_ch_typed = false;
		return;
	}
}

static void menu_open(int sec, int id)
{
	s_menu_sec = (int8_t)sec;
	s_menu_sel = (uint8_t)id;
	s_menu_edit = 0;
	s_redraw = true;
}

static void draw_watch_picker(void)
{
	unsigned current = watch_mode();
	UiMenu_t m = { .title = UI_Local("WATCH MODE MENU"), .count = WATCH_COUNT, .sel = s_menu_sel,
	               .note = UI_Local("MENU OK  EXIT BACK"), .cursor = -1 };

	for (unsigned i = 0; i < WATCH_COUNT; i++) {
		m.name[i] = UI_Local(L_WATCH[i]);
		if (i == current)
			m.right[i] = "*";
	}
	UI_MenuDraw(&m, s_redraw);
}

static void watch_picker_open(void)
{
	s_menu_sel = (uint8_t)watch_mode();
	s_menu_edit = 0;
	s_fkey = false;
	go(SCREEN_WATCH);
}

static void key_watch_picker(KEY_Code_t k)
{
	if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		s_menu_sel = (uint8_t)((s_menu_sel + WATCH_COUNT + (k == KEY_ACT_UP ? -1 : 1)) % WATCH_COUNT);
		if (!s_redraw)
			draw_watch_picker();
	} else if (k == KEY_ACT_MENU || k == KEY_ACT_EXIT) {
		if (k == KEY_ACT_MENU && s_menu_sel != watch_mode()) {
			watch_set(s_menu_sel);
			RADIO_Apply();
			watch_note();
		}
		go(SCREEN_MAIN);
	}
}

/* Menu positions change with the build and installed modules. Use the canonical name for menu items
 * and the same module IDs as Button Map for apps. Zero represents an explicitly empty slot. */
#define QUICK_APP_REF 0x80000000u
static uint32_t quick_menu_ref(int id)
{
	if (id == M_QUICK || id == M_REGION || id == M_TXLOCK || id == M_PCINST)
		return 0;
	uint32_t h = 2166136261u;
	for (const char *p = menu_name(id); *p; p++)
		h = (h ^ (uint8_t)*p) * 16777619u;
	h &= ~QUICK_APP_REF;
	return h ? h : 1u;
}

static int quick_menu_item(uint32_t ref, int *section)
{
	if (ref == quick_menu_ref(M_ABOUT)) {
		*section = -1;
		return M_ABOUT;
	}
	for (int sec = 0; sec < SEC_COUNT; sec++)
		for (int row = 0; row < sec_len(sec); row++) {
			int id = sec_item(sec, row);
			if (id >= M_APP0)
				break;
			if (ref == quick_menu_ref(id)) {
				*section = sec;
				return id;
			}
		}
	return -1;
}

static void quick_load(uint32_t refs[SQ3A_QUICK_SLOTS])
{
	static const uint8_t defaults[] = {
		M_SCANLIST, M_DW, M_SQL, M_VOL, M_DAYLIGHT, SI(0), SI(40), M_BATT,
	};
	if (gAppsFlashOk && SQ3A_QuickLoad(refs))
		return;
	for (unsigned i = 0; i < SQ3A_QUICK_SLOTS; i++)
		refs[i] = i < sizeof defaults ? quick_menu_ref(defaults[i]) : 0;
}

static bool quick_save(uint32_t ref)
{
	if (!SETTINGS_ENABLE_SAVE || !gAppsFlashOk)
		return false;
	uint32_t refs[SQ3A_QUICK_SLOTS];
	quick_load(refs);
	if (refs[s_quick_slot] == ref)
		return true;
	refs[s_quick_slot] = ref;
	return SQ3A_QuickSave(refs);
}

static void quick_open(void)
{
	s_quick_slot = 0;
	s_fkey = false;
	s_menu_edit = 0;
	s_menu_hidden = false;
	s_menu_all = false;
	go(SCREEN_QUICK);
}

static void quick_picker(void)
{
	go(SCREEN_MENU);
	s_menu_sec = -1;
	s_menu_page_sel = 0;
	s_menu_num_len = 0;
	s_quick_assign = true;
}

static void quick_assign_item(int id)
{
	if (s_menu_sec >= 0 && !sec_len(s_menu_sec)) {
		s_menu_say = "UNAVAILABLE";
		s_redraw = true;
		return;
	}
	const AppDef_t *app = menu_app(id);
	uint32_t ref = id < M_APP0 ? quick_menu_ref(id) : app ? QUICK_APP_REF | MODULES_Id(app) : 0;
	if (ref && quick_save(ref))
		go(SCREEN_QUICK);
	else {
		s_menu_say = ref ? "SAVE FAILED" : "UNAVAILABLE";
		s_redraw = true;
	}
}

static void quick_activate(void)
{
	uint32_t refs[SQ3A_QUICK_SLOTS];
	quick_load(refs);
	uint32_t ref = refs[s_quick_slot];
	if (!ref) {
		quick_picker();
		return;
	}
	if (ref & QUICK_APP_REF) {
		const AppDef_t *app = MODULES_Find((uint8_t)ref);
		if (app) {
			app_open(app);
			return;
		}
	} else {
		int section, id = quick_menu_item(ref, &section);
		if (id >= 0) {
			go(SCREEN_MENU);
			menu_open(section, id);
			s_menu_num_len = 0;
			if (section < 0)
				s_menu_page_sel = SEC_TOP;
			menu_enter();
			return;
		}
	}
	s_menu_say = "UNAVAILABLE";
}

static void key_quick(KEY_Code_t k)
{
	int digit = KEY_Digit(k);
	s_menu_say = 0;
	s_redraw = true;
	if (digit >= 0) {
		s_quick_slot = (uint8_t)((digit + 9) % 10);
		quick_activate();
	} else if (k == KEY_ACT_MENU)
		quick_activate();
	else if (k == KEY_HASH)
		quick_picker();
	else if (k == KEY_STAR) {
		if (!quick_save(0))
			s_menu_say = "SAVE FAILED";
	} else if (k == KEY_ACT_EXIT)
		go(SCREEN_MAIN);
	else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN)
		s_quick_slot = (uint8_t)((s_quick_slot + (k == KEY_ACT_UP ? 9 : 1)) % 10);
}

static void draw_quick(void)
{
	uint32_t refs[SQ3A_QUICK_SLOTS];
	quick_load(refs);
	UI_TitleBar(UI_Local("QUICK MENU"), 0);
	for (unsigned i = 0; i < SQ3A_QUICK_SLOTS; i++) {
		uint32_t ref = refs[i];
		const char *name = UI_Local(ref ? "UNAVAILABLE" : "EMPTY");
		if (ref & QUICK_APP_REF) {
			const AppDef_t *app = MODULES_Find((uint8_t)ref);
			if (app)
				name = UI_AppName(app->name);
		} else if (ref) {
			int section, id = quick_menu_item(ref, &section);
			if (id >= 0)
				name = UI_Local(menu_name(id));
		}
		uint8_t y = (uint8_t)(12u + i * 10u);
		uint16_t bg = i == s_quick_slot ? COLOR_ACCENT : COLOR_BG;
		uint16_t fg = i == s_quick_slot || ref ? COLOR_TEXT : COLOR_DIM;
		char line[21] = { (char)('0' + (i + 1u) % 10u), ' ' };
		copy_text(line + 2, name, sizeof line - 2u);
		ST7735S_FillRect(0, y, 128, 10, bg);
		UI_PrintString(line, 4, y + 1u, fg, bg, 1);
	}
	ST7735S_FillRect(0, UI_BAR_H, 128, 12 - UI_BAR_H, COLOR_BG);
	ST7735S_FillRect(0, 112, 128, 16, COLOR_BG);
	ST7735S_FillRect(0, 113, 128, 1, COLOR_DIM);
	about_line(UI_Local(s_menu_say ? s_menu_say : "# EDIT * CLEAR EXIT"), 117, COLOR_DIM);
}

static void menu_find_start(void)
{
	s_menu_find.open = true;
	s_menu_find.count = s_menu_find.row = s_menu_num_len = 0;
	s_name_buf[0] = 0;
	TEXT_Start(&s_name_te, s_name_buf, 12, TEXT_NAME);
	s_redraw = true;
}

static void menu_select_section(int row)
{
	s_menu_page_sel = (uint8_t)row;
	s_redraw = true;
	if (row > SEC_TOP)
		menu_find_start();
	else if (row == SEC_TOP) {
		if (s_quick_assign)
			quick_assign_item(M_ABOUT);
		else
			go(SCREEN_ABOUT);
	} else if (sec_len(row))
		menu_open(row, sec_item(row, 0));
	else
		s_menu_say = "NO ITEMS";
}

static void menu_select_row(int row, bool flat)
{
	int sec, id = menu_item_at(row, &sec, flat);
	if (!s_menu_all && sec < 0) {
		menu_select_section(SEC_TOP);
		return;
	}
	s_redraw |= !s_menu_all && s_menu_sec != sec;
	s_menu_sec = (int8_t)sec;
	s_menu_sel = (uint8_t)id;
}

/* Digits open a category on the first page or select a numbered row. */
static void menu_jump(int n)
{
	if (n < 1 || n > menu_number_count())
		RADIO_Beep(400, 120);
	else if (!s_menu_all && s_menu_sec < 0)
		menu_select_section(n - 1);
	else
		menu_select_row(n - 1, menu_global_numbers());
}

/* MENU on DELETE?: only the radio's own key, like every write to its flash */
static void menu_delete(void)
{
	const AppDef_t *a = menu_app(s_menu_sel);
	int r = sec_row(s_menu_sec, s_menu_sel);

	if (KEYBOARD_Poll() == KEY_INVALID) {
		s_menu_say = "PRESS IT ON THE RADIO";
		return;
	}
	s_menu_say = UPD_Delete(a);
	if (s_menu_say) {
		RADIO_Beep(400, 120);
		return;
	}
	s_menu_say = "DELETED";
	if (!sec_len(s_menu_sec)) {
		s_menu_sec = -1;
		s_menu_all = false;
	} else
		s_menu_sel = sec_item(s_menu_sec, r < sec_len(s_menu_sec) ? r : sec_len(s_menu_sec) - 1);
	s_redraw = true;
}

static void help_return_from_map(void);

static void key_help_map(KEY_Code_t key)
{
	const SetItem_t *it = menu_setting(s_menu_sel);
	if (key == KEY_ACT_EXIT) {
		s_menu_edit = 0;
		if (s_help.map == HELP_MAP_DIRECT)
			help_return_from_map();
	} else if (key == KEY_ACT_MENU) {
		int current = set_index(it);
		if (!s_menu_edit) {
			s_help.choice = (int16_t)current;
			s_menu_edit = 1;
			return;
		}
		if (s_help.choice >= set_count(it) ||
		    (s_help.choice >= 0 && s_help.choice != current && !set_setting(it, s_help.choice))) {
			s_menu_say = "SAVE FAILED";
			return;
		}
		s_menu_edit = 0;
		if (s_help.map == HELP_MAP_DIRECT)
			help_return_from_map();
	} else if (key == KEY_ACT_UP || key == KEY_ACT_DOWN) {
		int count = set_count(it), dir = key == KEY_ACT_UP ? 1 : -1;
		int at = s_help.choice < 0 ? (dir > 0 ? -1 : 0) : s_help.choice;
		s_help.choice = (int16_t)((at + count + dir) % count);
	}
}

static void menu_options_toggle(void)
{
	s_menu_num_len = 0;
	if (s_menu_sec == SEC_MENU_OPTIONS) {
		s_menu_all = s_menu_from.all;
		menu_open(s_menu_from.section, s_menu_from.item);
	} else {
		s_menu_from.section = s_menu_sec;
		s_menu_from.item = s_menu_sel;
		s_menu_from.all = s_menu_all;
		s_menu_all = false;
		menu_open(SEC_MENU_OPTIONS, M_FIND_MENU);
	}
}

static void key_menu_find(KEY_Code_t k)
{
	int n = s_menu_find.count;
	if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		if (n)
			s_menu_find.row = (uint8_t)((s_menu_find.row + n + (k == KEY_ACT_UP ? -1 : 1)) % n);
	} else if (k == KEY_ACT_EXIT || (k == KEY_ACT_MENU && n)) {
		TEXT_End();
		s_menu_find.open = false;
		if (k == KEY_ACT_MENU) {
			int target = s_menu_find.target, sec;
			s_menu_all = false;
			if (target < 0)
				menu_select_section(SEC_TOP + target);
			else {
				int id = menu_item_at(target, &sec, true);
				if (sec < 0)
					menu_select_section(SEC_TOP);
				else
					menu_open(sec, id);
			}
		}
	} else if (k == KEY_STAR || k == KEY_HASH || KEY_Digit(k) >= 0) {
		TEXT_Key(&s_name_te, k, SYSTEM_Ms());
		s_menu_find.row = 0;
	}
	s_redraw = true;
}

static __attribute__((noinline)) void key_menu(KEY_Code_t k)
{
	int d = KEY_Digit(k);

	s_menu_say = 0;
	if (s_menu_find.open) {
		key_menu_find(KEY_BASE(k));
		return;
	}
	if (k == KEY_ACT_LAMP) {
		if (!s_menu_edit && !s_menu_del && !s_quick_assign && !s_help.map)
			menu_options_toggle();
		return;
	}
	if (!s_menu_edit && s_menu_sec == SEC_MENU_OPTIONS && k == KEY_ACT_EXIT) {
		menu_options_toggle();
		return;
	}
	if (s_menu_sec == SEC_MENU_OPTIONS && k == KEY_ACT_AB)
		return;
	if (!s_menu_edit && !s_menu_del && !s_quick_assign && !s_help.map && k == KEY_STAR) {
		menu_find_start();
		return;
	}
	if (s_menu_del) {
		s_menu_del = false;
		if (k == KEY_ACT_MENU)
			menu_delete();
		menu_show();
		return;
	}
	if (k == KEY_LONG(KEY_ACT_EXIT)) {
		s_menu_num_len = 0;
		s_menu_del = !s_quick_assign && menu_on_app();
		menu_show();
		return;
	}
	if (!s_menu_edit && !s_help.map && (k == KEY_ACT_AB || (k == KEY_ACT_EXIT && s_menu_all && !s_menu_num_len))) {
		s_menu_num_len = 0;
		s_menu_all = !s_menu_all;
		if (!s_menu_all && s_menu_sec < 0)
			s_menu_page_sel = SEC_TOP;
		else if (s_menu_all && s_menu_sec < 0)
			menu_select_row(all_before(s_menu_page_sel >= SEC_TOP ? SEC_COUNT : s_menu_page_sel), true);
		s_redraw = true;
		return;
	}

	/* The current list's number, not a value being edited. MENU also accepts a shorter number. */
	if (s_menu_num_len && d < 0) {
		s_menu_num_len = 0;
		if (k == KEY_ACT_MENU)
			menu_jump(s_menu_num);
		if (s_screen == SCREEN_MENU)
			menu_show();
		if (k == KEY_ACT_MENU || k == KEY_ACT_EXIT)
			return;
	}
	if (d >= 0 && !s_menu_edit) {
		int n = s_menu_num_len ? s_menu_num * 10 + d : d;
		int count = menu_number_count();
		if (++s_menu_num_len >= UI_MenuDigits(count) || (n > 0 && n * 10 > count)) {
			s_menu_num_len = 0;
			menu_jump(n);
		} else {
			s_menu_num = (uint8_t)n;
			s_menu_num_at = (uint16_t)gAppsUptimeMs;
		}
		if (s_screen == SCREEN_MENU)
			menu_show();
		return;
	}

	if (s_help.map && s_menu_sec == SEC_MAP && (s_menu_edit || k == KEY_ACT_MENU)) {
		key_help_map(k);
		if (s_screen == SCREEN_MENU)
			menu_show();
		return;
	}

	if (s_menu_sec < 0 && !s_menu_all) { /* the first page */
		if (k == KEY_ACT_EXIT)
			go(s_quick_assign ? SCREEN_QUICK : SCREEN_MAIN);
		else if (k == KEY_ACT_MENU)
			menu_select_section(s_menu_page_sel);
		else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN)
			s_menu_page_sel = (uint8_t)((s_menu_page_sel + menu_count() + (k == KEY_ACT_UP ? -1 : 1)) % menu_count());
		if (s_screen == SCREEN_MENU)
			menu_show();
		return;
	}

	if (k == KEY_ACT_EXIT) {
		if (s_menu_edit) {
			if (naming())
				TEXT_End();
			s_menu_edit = 0;                 /* a name or typed frequency being edited is dropped */
			s_freq_n = 0;
		} else if (s_menu_sec == SEC_MAP) {
			if (s_help.map)
				help_return_from_map();
			else
				menu_open(SEC_SYSTEM, M_BTNMAP);
		}
		else if (s_menu_sec == SEC_RX_MORE)
			menu_open(SEC_RECEIVE, M_SQL_ADV);
		else {
			s_menu_page_sel = s_menu_sec < SEC_TOP ? (uint8_t)s_menu_sec : SEC_TOP;
			s_menu_sec = -1;
			s_redraw = true;
		}
	} else if (k == KEY_ACT_MENU) {
		if (s_quick_assign)
			quick_assign_item(s_menu_sel);
		else
			menu_enter();
		if (s_screen != SCREEN_MENU)
			return;
	} else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		int dir = k == KEY_ACT_UP ? -1 : 1;
		if (s_menu_edit)
			menu_change(s_menu_sel, -dir);
		else {
			int n = menu_count();
			if (n)
				menu_select_row((menu_row() + n + dir) % n, s_menu_all);
		}
	} else if (s_menu_edit && s_menu_sel == M_BATCAL && s_bat_action == BAT_CAL_INPUT && (d >= 0 || k == KEY_STAR)) {
		if (d >= 0) {
			unsigned n = (s_bat_percent == BAT_CAL_EMPTY ? 0u : s_bat_percent * 10u) + (unsigned)d;
			if (n <= 9999u)
				s_bat_percent = (uint16_t)n;
		} else if (s_bat_percent != BAT_CAL_EMPTY)
			s_bat_percent = s_bat_percent < 10u ? BAT_CAL_EMPTY : (uint16_t)(s_bat_percent / 10u);
	} else if (naming() && (k == KEY_STAR || k == KEY_HASH || d >= 0)) {
		/* keypad letters (ui/textentry.h): digits type, * deletes, # (F) letters <-> numbers */
		TEXT_Key(&s_name_te, k, SYSTEM_Ms());
		s_name_cur = (int8_t)(s_name_te.len < 12 ? s_name_te.len : 11);
	} else if (d >= 0 && s_menu_edit && s_menu_sel == M_FREQ) {
		/* MHz then kHz, 6 digits as on the main screen; the 6th tunes */
		s_freq_khz = s_freq_n ? s_freq_khz * 10u + (uint32_t)d : (uint32_t)d;
		if (++s_freq_n == 6) {
			s_freq_n = 0;
			if (FREQ_OK(s_freq_khz * 100u)) {
				vfo_retune(s_freq_khz * 100u);
				RADIO_Apply();
			} else
				RADIO_Beep(400, 120);
		}
	} else if (d >= 0 && s_menu_edit && (s_menu_sel == M_SCANLO || s_menu_sel == M_SCANHI)) {
		/* three digits: MHz */
		s_freq_khz = s_freq_n ? s_freq_khz * 10u + (uint32_t)d : (uint32_t)d;
		if (++s_freq_n == 3) {
			s_freq_n = 0;
			scan_range_set(s_menu_sel == M_SCANLO, s_freq_khz);
		}
	} else if (d >= 0 && s_menu_edit && s_menu_sel == M_OFFSET) {
		/* typed in kHz: 6 0 0 = 600 kHz, 5 0 0 0 = 5 MHz */
		uint32_t khz = s_ch_typed ? (s_mr ? s_edit_offset : vfo_offset()) / 100u : 0;
		khz = khz * 10u + (uint32_t)d;
		if (khz > 99999u)
			khz = (uint32_t)d;
		s_ch_typed = true;
		if (s_mr)
			s_edit_offset = khz * 100u;
		else {
			int sh = vfo_shift();
			s_vfo_offset[s_active] = khz * 100u;
			if (sh)
				shift_set(sh, s_vfo_offset[s_active]);
			RADIO_Apply();
		}
	}
#if SETTINGS_ENABLE_SAVE
	else if (d >= 0 && s_menu_edit && s_menu_sel == M_CHSAVE) {
		/* typed channel number, 1-999 */
		int n = s_ch_typed ? s_ch_pick + 1 : 0;
		n = n * 10 + d;
		if (n > (int)CHANNEL_COUNT)
			n = d;
		s_ch_pick = n ? n - 1 : 0;
		s_ch_typed = true;
	}
#endif
	menu_show();
}
/* press events, with repeat for UP/DOWN after 0.5 s */
static KEY_Code_t s_key_held = KEY_INVALID;
#if MON_ENABLE
/* Keys pressed from the PC (!key), one after the other with a let-go between, so fast presses all count. */
#define MON_KEYS   8u
#define MON_GAP_MS 40u                   /* no key between two: longer than the debounce */
static struct { KEY_Code_t k; uint16_t ms; } s_mon_keys[MON_KEYS];
static uint8_t s_mon_w, s_mon_r;         /* counts of keys put in and done with */
static uint16_t s_mon_gap;

void APP_MonKey(KEY_Code_t k, uint16_t ms)
{
	if ((uint8_t)(s_mon_w - s_mon_r) >= MON_KEYS)
		return;
	s_mon_keys[s_mon_w % MON_KEYS].k = k;
	s_mon_keys[s_mon_w % MON_KEYS].ms = ms;
	s_mon_w++;
	light_wake();                        /* a remote operator already sees the screen */
}

/* the key held for the PC now, else what the keypad says */
static KEY_Code_t mon_key(KEY_Code_t raw)
{
	uint16_t *ms = &s_mon_keys[s_mon_r % MON_KEYS].ms;

	if (s_mon_gap) {
		s_mon_gap = s_mon_gap > APP_TICK_MS ? (uint16_t)(s_mon_gap - APP_TICK_MS) : 0;
		return raw;
	}
	if (s_mon_r == s_mon_w)
		return raw;
	raw = s_mon_keys[s_mon_r % MON_KEYS].k;
	if (*ms > APP_TICK_MS)
		*ms = (uint16_t)(*ms - APP_TICK_MS);
	else {
		s_mon_r++;
		s_mon_gap = MON_GAP_MS;
	}
	return raw;
}
#endif
static bool       s_wait_release;

/* Most keys act when pressed. Keys with a second job held act when let go if they were let go soon enough, or as
 * KEY_LONG(key) once held KEY_LONG_MS (as on the UV-K5): the lamp (help), * (held: the key lock, printed on the key),
 * and on the main screen the digits, # (F; held: scan) and the keys with a hold in BUTTON MAP (key_fn); EXIT on an app in the menu (held: delete it). */
static bool key_holds(KEY_Code_t k)
{
	if (k == KEY_STAR || k == KEY_ACT_LAMP)
		return true;
	if (s_screen == SCREEN_MENU && k == KEY_ACT_EXIT)
		return menu_on_app() && !s_menu_del && !s_menu_num_len;
	return s_screen == SCREEN_MAIN && (KEY_Digit(k) >= 0 || k == KEY_HASH || (k == KEY_ACT_AB && (s_fkey || s_key_act[K_AB]))
	                                   || (k == KEY_ACT_VM && s_key_act[K_VM]) || (k == KEY_ACT_MENU && s_key_act[K_MENU] != KA_MENU_NONE));
}

static KEY_Code_t key_event(void)
{
	static KEY_Code_t last = KEY_INVALID, queued = KEY_INVALID, cand = KEY_INVALID;
	static uint16_t held, rep, cand_ms;  /* ms */
	static bool pend, fired;             /* last waits for its let-go; its held job was done (or not wanted) */
	KEY_Code_t raw = KEYBOARD_Poll(), k, out = KEY_INVALID;

#if MON_ENABLE
	raw = mon_key(raw);
#endif

	/* a new reading counts once it has stayed KEY_DEBOUNCE_MS (the loop polls every few ms now) */
	if (raw != cand) {
		cand = raw;
		cand_ms = 0;
	} else if (cand_ms < KEY_DEBOUNCE_MS)
		cand_ms = (uint16_t)(cand_ms + APP_TICK_MS);
	k = cand_ms >= KEY_DEBOUNCE_MS ? cand : last;

	s_key_held = k;
	if (s_wait_release) {                    /* ignore the whole press that powered on or woke the display */
		if (cand == KEY_INVALID && cand_ms >= KEY_DEBOUNCE_MS)
			s_wait_release = false;
		last = queued = KEY_INVALID;
		pend = false;
		return KEY_INVALID;
	}
	if (queued != KEY_INVALID) {             /* a press that came with another key's let-go */
		out = queued;
		queued = KEY_INVALID;
		return out;
	}
	if (k != last) {
		if (pend && !fired)
			out = last;                      /* let go soon enough: the tap */
		last = k;
		held = rep = 0;
		pend = fired = false;
		if (k != KEY_INVALID) {
			if (key_holds(k))
				pend = true;
			else if (out == KEY_INVALID)
				return k;
			else
				queued = k;
		}
		return out;
	}
	if (k == KEY_INVALID)
		return KEY_INVALID;
	held = (uint16_t)(held + APP_TICK_MS < 60000u ? held + APP_TICK_MS : 60000u);
	if (RADIO_State() == RADIO_TX)
		fired = true;                        /* a key held for its DTMF tone does nothing when let go */
	if ((k == KEY_ACT_UP || k == KEY_ACT_DOWN) && held >= 500u) {   /* repeat after 0.5 s, 10 a second */
		if ((rep = (uint16_t)(rep + APP_TICK_MS)) >= 100u) {
			rep = (uint16_t)(rep - 100u);
			return k;
		}
	}
	if (pend && !fired && k == KEY_STAR && held >= KEY_LOCK_MS) {
		fired = true;
		return KEY_ACT_LOCK;                 /* * held: lock or unlock the keys */
	}
	if (pend && !fired && k != KEY_STAR && held >= KEY_LONG_MS) {
		fired = true;
		return KEY_LONG(k);
	}
	return KEY_INVALID;
}

/* ------------------------------------------------------------------------------------------- key help */
/* The lamp key held, on any screen: what the keys do there (Sean, 2026-11-27). EXIT goes back. */
static void help_open(void)
{
	if (s_screen != SCREEN_HELP)
		s_help.from = s_screen;
	s_help.top = 0;
	s_screen = SCREEN_HELP;
	s_redraw = true;
}

static void help_close(void)
{
	s_screen = s_help.from;
	s_redraw = true;
}

static void help_return_from_map(void)
{
	s_menu_num_len = 0;
	s_help.map = HELP_MAP_CLOSED;
	s_help.from = SCREEN_MAIN;
	s_help.top = s_help.map_top;
	go(SCREEN_HELP);
}

static void key_help(KEY_Code_t k)
{
	int digit = KEY_Digit(k);
	if (k == KEY_ACT_EXIT)
		help_close();
	else if (k == KEY_ACT_UP && s_help.top) {
		s_help.top -= UI_HELP_ROWS;
		s_redraw = true;
	} else if (k == KEY_ACT_DOWN && s_help.top + UI_HELP_ROWS < s_help.rows) {
		s_help.top += UI_HELP_ROWS;
		s_redraw = true;
	} else if (s_help.from == SCREEN_MAIN && (k == KEY_ACT_MENU || (digit >= 1 && digit <= K_COUNT))) {
		s_help.map_top = s_help.top;
		s_help.map = k == KEY_ACT_MENU ? HELP_MAP_LIST : HELP_MAP_DIRECT;
		s_menu_num_len = 0;
		menu_open(SEC_MAP, SEC_KEYS[k == KEY_ACT_MENU ? 0 : digit - 1]);
		go(SCREEN_MENU);
		if (s_help.map == HELP_MAP_DIRECT)
			key_help_map(KEY_ACT_MENU);
	}
}

static const char HELP_MAIN[] =
	"HOLD, OR F THEN KEY:\n"
	"1  STEP\n"
	"2  A/B\n"
	"3  VFO/MR\n"
	"4  FCOPY\n"
	"5  SPECTRUM\n"
	"6  POWER\n"
	"F 7  VOX\n"
	"8  WATCH MODE\n"
	"9  MONITOR\n"
	"0  FM RADIO\n"
	"#  SCAN\n"
	"F MENU  SCAN LIST\n"
	"F HOLD A/B  VFO FOCUS\n"
	"F *  TONE SCAN\n"
	"F UP/DN  SQUELCH\n"
	"SHORT PRESS:\n"
	"#  F\n"
	"WHILE SCANNING:\n"
	"0  SKIP\n"
	"1  UNSKIP\n"
	"MULTIWATCH:\n"
	"EXIT  PAUSE/RESUME\n"
	"F EXIT  ORDINARY A/B\n"
	"MW ON B SIGNAL:\n"
	"UP  TIMED SKIP\n"
	"DOWN  SKIP UNTIL OFF\n"
	"AFTER F:\n"
	"A/B  REVERSE\n"
	"V/M  CH TO VFO\n"
	"HOLD *  KEY LOCK";

static const char HELP_MENU[] =
	"UP/DN  MOVE\n"
	"0-9  NUMBER IN LIST\n"
	"MENU  OPEN / SET\n"
	"EXIT  BACK\n"
	"HOLD EXIT  DELETE APP\n"
	"#  F ON/OFF\n"
	"HOLD *  KEY LOCK\n"
	"LAMP  MENU OPTIONS\n"
	"*  SEARCH MENU\n"
	"A/B  ALL ITEMS\n"
	"HOLD LAMP  THIS PAGE";

/* added under every app's own */
static const char HELP_APP[] =
	"#  F ON/OFF\n"
	"LAMP  LIGHT";

static const char HELP_MAIN_PL[] =
	"PRZYTRZ. LUB F + KLAW\n"
	"1  KROK\n"
	"2  A/B\n"
	"3  VFO/MR\n"
	"4  KOPIUJ CZ" PL_E "ST.\n"
	"5  WIDMO\n"
	"6  MOC\n"
	"F 7  VOX\n"
	"8  ODS" PL_L "UCH\n"
	"9  MONITOR\n"
	"0  RADIO FM\n"
	"#  SKAN\n"
	"F MENU  LISTA SKANU\n"
	"F+D" PL_L ". A/B VFO FOCUS\n"
	"F *  SKAN TON" PL_O "W\n"
	"F UP/DN  BLOK. SZUM" PL_O "W\n"
	"KR" PL_O "TKIE NACI" PL_S "NI" PL_E "CIE:\n"
	"#  F\n"
	"PODCZAS SKANU:\n"
	"0  POMI" PL_N "\n"
	"1  COFNIJ POM.\n"
	"MULTIWATCH:\n"
	"EXIT  PAUZA/WZN" PL_O "W\n"
	"F EXIT  ZWYK" PL_L "E A/B\n"
	"MW, SYGNA" PL_L " NA B:\n"
	"G" PL_O "RA  POMI" PL_N " CZASOWO\n"
	"D" PL_O PL_L "  POMI" PL_N " DO WY" PL_L ".\n"
	"PO F:\n"
	"A/B  ZAMIE" PL_N " RX/TX\n"
	"V/M  KANA" PL_L " DO VFO\n"
	"HOLD *  BLOK. KLAW.";

static const char HELP_MENU_PL[] =
	"UP/DN  PRZEWIJAJ\n"
	"0-9  NUMER Z LISTY\n"
	"MENU  OTW" PL_O "RZ\n"
	"EXIT  WR" PL_O PL_C "\n"
	"HOLD EXIT  USU" PL_N " APLIK.\n"
	"#  W" PL_L "./WY" PL_L ". F\n"
	"HOLD *  BLOK. KLAW.\n"
	"LAMP  OPCJE MENU\n"
	"*  SZUKAJ W MENU\n"
	"A/B  CA" PL_L "E MENU\n"
	"HOLD LAMP  POMOC";

static const char HELP_APP_PL[] =
	"#  W" PL_L "./WY" PL_L ". F\n"
	"LAMP  LATARKA";

static const char HELP_ABOUT[] =
	"UP/DN  CHANGE PAGE\n"
	"EXIT  BACK\n"
	"*  USB RESCUE";

static const char HELP_ABOUT_PL[] =
	"G/D  ZMIE" PL_N " STRON" PL_E "\n"
	"EXIT  WR" PL_O PL_C "\n"
	"*  RATUNEK USB";

static const char HELP_SCAN_LIST_PL[] =
	"UP/DN  PRZEWIJAJ\n"
	"MENU  START\n"
	"#  W" PL_L "./WY" PL_L ". SKAN\n"
	"EXIT  WR" PL_O PL_C;

static const char HELP_SCAN_LIST[] = "UP/DN  MOVE\nMENU  START\n#  TOGGLE SCAN\nEXIT  BACK";

static const char HELP_QUICK[] =
	"1-9, 0  OPEN SHORTCUT\n"
	"UP/DN  MOVE\n"
	"MENU  OPEN SELECTED\n"
	"#  ASSIGN SHORTCUT\n"
	"*  CLEAR SHORTCUT\n"
	"EXIT  BACK";
static const char HELP_QUICK_PL[] =
	"1-9, 0  OTW" PL_O "RZ SKR" PL_O "T\n"
	"G" PL_O "RA/D" PL_O PL_L "  WYBIERZ\n"
	"MENU  OTW" PL_O "RZ WYBRANY\n"
	"#  PRZYPISZ SKR" PL_O "T\n"
	"*  USU" PL_N " SKR" PL_O "T\n"
	"EXIT  WR" PL_O PL_C;

static const char HELP_MW_LIST[] =
	"UP/DN  MOVE\nMENU  START\n*  EDIT SELECTION\n#  TOGGLE SCAN\nEXIT  BACK";
static const char HELP_MW_LIST_PL[] =
	"UP/DN  PRZEWIJAJ\nMENU  START\n*  ZMIE" PL_N " SK" PL_L "AD\n#  W" PL_L "./WY" PL_L ". SKAN\nEXIT  WR" PL_O PL_C;
static const char HELP_MW_EDIT[] =
	"Z  ZONE\nMENU  SELECT / CLEAR\n0  AUTO VFO-B\n#  SAVE\nEXIT  CANCEL";
static const char HELP_MW_EDIT_PL[] =
	"Z  STREFA\nMENU  ZAZN./ODZN.\n0  AUTO VFO-B\n#  ZAPISZ\nEXIT  ANULUJ";

static void help_shortcuts(void)
{
	static const char *const keys[K_COUNT] = { "1 =", "2 X2 =", "3 HOLD =", "4 LAMP", "5 A/B", "6 V/M", "7 MENU", "8 *" };
	_Static_assert(K_COUNT + 1u == UI_HELP_ROWS, "the editable shortcuts fill the first help page");

	UI_HelpAdd(UI_Local("YOUR BUTTONS:"));
	for (unsigned k = 0; k < K_COUNT; k++) {
		const SetItem_t *it = menu_setting(SEC_KEYS[k]);
		int choice = set_index(it);
		char b[8];
		const char *action = choice < 0 ? "NO SUCH APP" : set_label(it, (unsigned)choice, b, true);
		UI_HelpShortcut(UI_Local(keys[k]), choice < KA_N ? UI_Local(action) : action);
	}
	UI_HelpAdd(UI_Local("HOLD A/B V/M MENU"));
}

/* App help includes the main-screen buttons assigned to open that app. */
static void help_buttons(const AppDef_t *app)
{
	static const char *const KEY[K_COUNT] = { "=  ", "X2 =  ", "HOLD =  ", "LAMP  ", "HOLD A/B  ", "HOLD V/M  ",
	                                          "HOLD MENU  ", "*  " };
	bool head = false;

	for (int k = 0; k < K_COUNT; k++) {
		uint8_t a = s_key_act[k];
		const SetItem_t *it = menu_setting(SEC_KEYS[k]);
		char line[40], b[8];
		int i;

		if (a < KA_APP0 || MODULES_Find((uint8_t)(a - KA_APP0)) != app)
			continue;
		i = set_index(it);
		if (i < 0)                       /* an app that is not in the radio now */
			continue;
		if (!head)
			UI_HelpAdd(UI_Local("FROM MAIN SCREEN:"));
		head = true;
		copy_text(line, UI_Local(KEY[k]), 16);
		unsigned n = 0;
		while (line[n])
			n++;
		const char *label = set_label(it, (unsigned)i, b, true);
		copy_text(line + n, label, sizeof line - n - 1u);
		UI_HelpAdd(line);
	}
}

static void draw_help(void)
{
	char app_help[UI_APP_HELP_SIZE];
	const char *lines = gSq3a.language ? HELP_MAIN_PL : HELP_MAIN;
	const char *more = 0, *title = UI_Local("SHORTCUTS");

	if (s_help.from == SCREEN_MENU) {
		lines = gSq3a.language ? HELP_MENU_PL : HELP_MENU;
		title = "MENU";
	} else if (s_help.from == SCREEN_ABOUT) {
		lines = gSq3a.language ? HELP_ABOUT_PL : HELP_ABOUT;
		title = UI_Local("ABOUT");
	} else if (s_help.from == SCREEN_QUICK) {
		lines = gSq3a.language ? HELP_QUICK_PL : HELP_QUICK;
		title = UI_Local("QUICK MENU");
	} else if (s_help.from == SCREEN_WATCH) {
		lines = gSq3a.language ? "* AKTYWNY TRYB\nG" PL_O "RA/D" PL_O PL_L "  WYBIERZ\nMENU OK  EXIT WR" PL_O PL_C
		                       : "* ACTIVE MODE\nUP/DOWN  SELECT\nMENU OK  EXIT BACK";
		title = UI_Local("WATCH MODE MENU");
	} else if (s_help.from == SCREEN_SCAN_LIST) {
		lines = gSq3a.language ? HELP_SCAN_LIST_PL : HELP_SCAN_LIST;
		if (mw_on_a() && SETTINGS_ENABLE_SAVE && s_xf_ok)
			lines = s_mw_edit ? (gSq3a.language ? HELP_MW_EDIT_PL : HELP_MW_EDIT)
			                 : (gSq3a.language ? HELP_MW_LIST_PL : HELP_MW_LIST);
		title = UI_Local("SCAN LIST");
	} else if (s_help.from == SCREEN_APP && s_app) {
		bool builtin = s_app == &APP_UPDATE || s_app == &APP_SIGNAL_VIEW;
		title = builtin ? UI_Local(s_app->name) : UI_AppName(s_app->name);
		lines = s_app == &APP_SIGNAL_VIEW && gSq3a.language ? SIGNAL_VIEW_HELP_PL :
		        builtin ? UI_Local(s_app->help) : UI_AppHelp(s_app->name, s_app->help, app_help);
		more = gSq3a.language ? HELP_APP_PL : HELP_APP;
	}
	UI_HelpBegin(title, s_help.top);
	if (s_help.from == SCREEN_MAIN)
		help_shortcuts();
	UI_HelpAdd(lines);
	if (s_help.from == SCREEN_ABOUT) {
		if (s_about_page < ABOUT_COFFEE && MODULES_Find(MOD_SYSINFO))
			UI_HelpAdd(gSq3a.language ? "1  DANE SYSTEMU" : "1  SYSTEM INFO");
		if (DEBUGGING && s_about_page == ABOUT_RADIO)
			UI_HelpAdd(gSq3a.language ? "MENU  PRZE" PL_L PL_A "CZ DEBUG" : "MENU  TOGGLE DEBUG");
	}
	UI_HelpAdd(more);
	if (more)
		help_buttons(s_app);
	s_help.rows = (uint16_t)UI_HelpEnd(s_help.from == SCREEN_MAIN ? "1-8 EDIT  MENU" : 0);
}

/* ------------------------------------------------------------------------------------------- entry points */
/* Start where we (or the stock app) left off: squelch and the other settings, both sides' VFOs, the active side,
 * and channel mode for a side that was in it. Our own bytes (gStock.ext, saved with the settings) add what stock's
 * records have no place for: the channel each side was on, the volume, and each side's modulation. Without them
 * (a log written by stock), channel mode starts at the first filled channel. */
enum {
	EXT_MAGIC = 0,                   /* EXT_MAGIC_VALUE once we have saved; stock leaves it 0 */
	EXT_VOLUME = 1,                  /* 0-15 */
	EXT_CH_A = 2,                    /* 2 bytes each, little-endian, 0-998; FFFF none (A at 2, B at 4) */
	EXT_MOD_A = 6,                   /* Modulation_t (A at 6, B at 7) */
	EXT_TXLOCK = 8,                  /* TxLock_t + 1 (radio/txlock.h); 0 = not set */
	EXT_REGION = 9,                  /* Region_t + 1; 0 = not set */
	EXT_BATT = 10,                   /* bits 0-1 battery on the status bar: 0 icon, 1 percent, 2 volts; bits 2-3 PC INSTALL: 2 apps, 3 apps + system, bit 4 LOCK PTT,
	                                  * 5 AM FIX off, 6 BLUETOOTH, 7 CHG SLEEP off */
	EXT_EQ = 11,                     /* = key actions + 1 (press 11, double 12, hold 13) in bits 0-5; 0 = the default.
	                                  * The other keys of BUTTON MAP, 6 bits each, are where there was room: LAMP in bits
	                                  * 2-7 of EXT_DEBUG, A/B and V/M in those of EXT_MOD_A's two, MENU in bits 6-7 here */
	EXT_SLEEP = 14,                  /* bits 0-5: sleep time index + 1 (L_SLEEP), 0 = the default; bit 6: AWAKE LED on; bit 7: MIC METER off */
	EXT_BSAVE = 15,                  /* bits 0-2: battery save ratio + 1 (L_BSAVE), 0 = from stock's on/off byte; bits 3-7: MIC GAIN + 1 (the steps off the calibrated gain + 16), 0 = as calibrated */
	EXT_FM = 16,                     /* the FM radio's station, 10 kHz, little-endian (16, 17); 0 = not set */
	EXT_FM_VOL = 18,                 /* the FM radio's volume + 1; 0 = not set */
	EXT_DEBUG = 19,                  /* MENU -> ABOUT's debug switch + 1 (DEBUGGING builds), bits 0-1; 0 = not set (on) */
	EXT_APRS = 20,                   /* the APRS settings, 10 bytes (20-29, radio/aprs.h APRS_Pack); 0s = not set */
	EXT_MAGIC_VALUE = 0xA5,
};

static bool ext_ok(void)
{
	return gStock.ext[EXT_MAGIC] == EXT_MAGIC_VALUE;
}

/* BUTTON MAP's keys as the settings keep them: 6 bits each, the action + 1, 0 = the default (all 0 before we saved) */
static void key_codes(uint8_t c[])
{
	const uint8_t *e = gStock.ext;
	bool ok = ext_ok();

	c[K_EQ] = ok ? e[EXT_EQ] & 63u : 0u;
	c[K_EQ2] = ok ? e[EXT_EQ + 1] & 63u : 0u;
	c[K_EQHOLD] = ok ? e[EXT_EQ + 2] & 63u : 0u;
	c[K_LAMP] = ok ? e[EXT_DEBUG] >> 2 : 0u;
	c[K_AB] = ok ? e[EXT_MOD_A] >> 2 : 0u;
	c[K_VM] = ok ? e[EXT_MOD_A + 1] >> 2 : 0u;
	c[K_MENU] = ok ? (uint8_t)(e[EXT_EQ] >> 6 | (e[EXT_EQ + 1] >> 6) << 2 | (e[EXT_EQ + 2] >> 6) << 4) : 0u;
}

static void start_side(uint8_t side);

/* The FM radio's station and volume, kept with the settings (Sean, 2026-11-27): saved once they have stayed the
 * same FM_SAVE_WAIT_MS (a seek or held UP changes them every tick), or at power-off. */
#define FM_SAVE_WAIT_MS 5000u
static uint16_t s_fm_10k;                /* 10 kHz units; 0 = none yet */
static uint8_t  s_fm_vol = 0xFFu;        /* 0-15; 0xFF = none yet */
static uint16_t s_fm_wait;               /* ms until saved; 0 = nothing to save */

uint32_t APP_FmKhz(void) { return (uint32_t)s_fm_10k * 10u; }
uint8_t  APP_FmVolume(void) { return s_fm_vol; }

/* The APRS settings (call sign, position, icon, beacon), kept with the settings as 10 packed bytes */
static uint8_t s_aprs[10];
static bool    s_hold_saves;             /* an app has the VFO on its own frequency: no saving until it leaves */

void APP_AprsConf(uint8_t out[10])
{
	for (int i = 0; i < 10; i++)
		out[i] = s_aprs[i];
}

void APP_SetAprsConf(const uint8_t in[10])
{
	bool same = true;
	for (int i = 0; i < 10; i++) {
		same = same && s_aprs[i] == in[i];
		s_aprs[i] = in[i];
	}
#if SETTINGS_ENABLE_SAVE
	if (!same)
		save_soon();
#endif
}

void APP_HoldSaves(bool on)
{
	s_hold_saves = on;
}

void APP_SetFm(uint32_t khz, uint8_t vol)
{
	uint16_t f = (uint16_t)(khz / 10u);

	if (f != s_fm_10k || vol != s_fm_vol) {
		s_fm_10k = f;
		s_fm_vol = vol;
		s_fm_wait = FM_SAVE_WAIT_MS;
	}
}

/* The optional picture keeps the existing 128 x 128 RGB565 little-endian format in external flash. */
#define SPLASH_MIN_MS 1500u

static bool splash_picture(void)
{
	uint8_t *const b = gScratch;         /* 8 rows at a time, before any app owns scratch RAM */
	enum { SPLASH_PIECE = 2048 };
	const uint32_t length = LCD_WIDTH * LCD_HEIGHT * 2u;
	uint32_t first = 0;
	while (first < length) {
		unsigned i = 0;
		EXTFLASH_Read(EXTFLASH_PIC_LO + first, b, SPLASH_PIECE);
		while (i < SPLASH_PIECE && b[i] == 0xFFu)
			i++;
		if (i < SPLASH_PIECE)
			break;
		first += SPLASH_PIECE;
		SYSTEM_WatchdogClear();
	}
	if (first == length)
		return false;
	/* a few rows at a time: the flash and the LCD share SPI1 (the LCD's pixels go out by DMA), so each read finishes
	 * before its rows are drawn and each window ends before the next read (Sean, 2026-11-27: reading inside one
	 * open window drew two white rows, then black, then the radio restarted) */
	if (first)
		ST7735S_FillRect(0, 0, LCD_WIDTH, (uint8_t)(first / (LCD_WIDTH * 2u)), 0xFFFFu);
	for (uint32_t a = first; a < length; a += SPLASH_PIECE) {
		if (a != first)
			EXTFLASH_Read(EXTFLASH_PIC_LO + a, b, SPLASH_PIECE);
		ST7735S_SetWindow(0, (uint8_t)(a / (LCD_WIDTH * 2u)), LCD_WIDTH,
		                 (uint8_t)(SPLASH_PIECE / (LCD_WIDTH * 2u)));
		for (unsigned i = 0; i < SPLASH_PIECE; i += 2u)
			ST7735S_PushPixel((uint16_t)(b[i] | b[i + 1u] << 8));
		ST7735S_End();
		SYSTEM_WatchdogClear();
	}
	return true;
}

static void splash_line(const char *text, uint8_t y, uint16_t color, uint8_t scale)
{
	unsigned n = 0, cells = LCD_WIDTH / (6u * scale);
	while (n < cells && text[n])
		n++;
	unsigned width = n * 6u * scale;
	UI_PrintString(text, (uint8_t)((LCD_WIDTH - width) / 2u), y, color, 0x0000u, scale);
}

static void splash_identity(bool logo)
{
	const uint16_t name_color = 0x07E0u;
	const uint16_t info_color = RGB565(148, 148, 148);
	unsigned len = 0;
	while (gRadioName[len])
		len++;
	ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x0000u);
	splash_line("SQ3A.PL", 9, info_color, 1);
	if (logo) {
		UI_DrawIcon(&ICON_STATE_ANTENNA, 59, 26, name_color, 0x0000u);
		splash_line("UV-5R MINI", 43, name_color, 2);
	} else if (len <= LCD_WIDTH / 12u) {
		splash_line(gRadioName, 33, name_color, 2);
	} else {
		char first[NAME_LEN + 1u];
		unsigned mid = (len + 1u) / 2u, split = mid;
		while (split > 3u && gRadioName[split] != ' ')
			split--;
		if (gRadioName[split] != ' ')
			split = mid;
		for (unsigned i = 0; i < split; i++)
			first[i] = gRadioName[i];
		first[split] = 0;
		const char *second = gRadioName + split;
		while (*second == ' ')
			second++;
		splash_line(first, 24, name_color, 2);
		splash_line(second, 44, name_color, 2);
	}
	uint16_t mv = BATTERY_Millivolts();
	char battery[16];
	if (mv) {
		char *p = put_num(battery, BATTERY_DisplayPercent(gSq3a.battery_full, gSq3a.battery_ref, gSq3a.battery_ref_percent));
		*p++ = '%';
		*p++ = ' ';
		*p++ = '/';
		*p++ = ' ';
		p = put_num(p, mv / 1000u);
		*p++ = gSq3a.language ? ',' : '.';
		*p++ = (char)('0' + mv / 100u % 10u);
		*p++ = (char)('0' + mv / 10u % 10u);
		copy_text(p, " V", 3);
	} else
		copy_text(battery, "--% / -- V", sizeof battery);
	splash_line(battery, 70, 0xC618u, 1);
	splash_line(VERSION_Label(), 94, info_color, 1);
	const char *stamp = VERSION_Stamp();
	if (*stamp) {
		char built[sizeof "YYYY-MM-DD HH:MM UTC"];
		copy_text(built, stamp, sizeof "YYYY-MM-DD HH:MM");
		copy_text(built + sizeof "YYYY-MM-DD HH:MM" - 1u, " UTC", sizeof " UTC");
		splash_line(built, 108, info_color, 1);
	}
}

static void buttons_from_stock(void)
{
	for (unsigned i = 0; i < K_COUNT; i++) {
		s_key_act[i] = KEY_DEFAULTS[i];
		s_key_sub[i] = 0;
	}
	if (s_xf_ok) {
		uint8_t star[3];
		EXTFLASH_Read(SQ3A_STAR_PREFS_ADDR, star, sizeof star);
		if (star[0] == '*' && star[1] <= KA_ZONE && star[2] <= 4u) {
			s_key_act[K_STAR] = star[1];
			s_key_sub[K_STAR] = star[2];
		}
	}
	if (!ext_ok())
		return;
	uint8_t c[K_LEGACY_COUNT];
	key_codes(c);
	for (unsigned i = 0; i < K_LEGACY_COUNT; i++)
		if (c[i]) {
			uint8_t a = (uint8_t)(c[i] - 1u);       /* four apps had numbers of their own */
			s_key_act[i] = a == 10u ? KA_APP0 + MOD_SPECTRUM : a == 11u ? KA_APP0 + MOD_METER
			             : a == 14u ? KA_APP0 + MOD_FCOPY : a == 17u ? KA_APP0 + MOD_WEATHER : a;
		}
	keys_load(c);
	if (s_key_act[K_MENU] == KA_NONE)      /* legacy unassigned MENU slot; explicit NONE uses KA_MENU_NONE */
		s_key_act[K_MENU] = KA_QUICK;
}

static void start_from_stock(void)
{
	dw_end();
	/* A CPS write may replace both the memories and the zone membership. Discard the old scan cursors and previews. */
	SCAN_Stop();
	tscan_stop();
	memset(&s_asc, 0, sizeof s_asc);
	s_asc.candidate.ch = -1;
	s_scan_display.ch = s_mw_display_ch = -1;
	memset(s_mw_hot, 0, sizeof s_mw_hot);
	SETTINGS_Defaults();
	s_active = 0;
	side_save();                            /* without stock settings both sides start as the default VFO */
	s_side[1] = s_side[0];
	s_zones = s_xf_ok ? (uint8_t)ZONES_Check() : 0u;
	for (unsigned z = 0; z < s_zones; z++) {
		ZONES_Name(z, s_zone_name[z]);
	}
	bool loaded = s_xf_ok && SETTINGS_Load();
	if (gSq3a.awake_pulse == SQ3A_PULSE_LEGACY)
		gSq3a.awake_pulse = loaded && ext_ok() && (gStock.ext[EXT_SLEEP] & 0x40u) ? SQ3A_PULSE_LED : SQ3A_PULSE_OFF;
	if (!loaded) {
		buttons_from_stock();
		return;
	}
	/* A setting byte outside its menu range shows as the menu's first value (set_value), so it acts as that too:
	 * Sean's VOX byte read OFF in the menu while the VOX code took any non-zero byte as on, and blowing on the mic
	 * keyed the radio (2026-11-27). */
	for (int i = 0; i < SET_COUNT; i++)
		if (SET_ITEMS[i].var && *SET_ITEMS[i].var >= SET_ITEMS[i].count)
			*SET_ITEMS[i].var = 0;
	buttons_from_stock();
	if (gStock.raw[SET_BACKLIGHT] >= SQ3A_BACKLIGHT_EXT_MIN)
		gStock.raw[SET_BACKLIGHT] = 0;
	if (gStock.raw[SET_SQUELCH] <= 9)
		gVfo.squelch = gStock.raw[SET_SQUELCH];
	if (ext_ok() && gStock.ext[EXT_VOLUME] <= 15)
		gVfo.volume = gStock.ext[EXT_VOLUME];
	/* stored + 1, so the 0 of a log saved before these bytes existed means "not set"; bad values fall back to HAM */
	if (ext_ok() && gStock.ext[EXT_TXLOCK] && gStock.ext[EXT_REGION])
		TXLOCK_Set((TxLock_t)(gStock.ext[EXT_TXLOCK] - 1u), (Region_t)(gStock.ext[EXT_REGION] - 1u));
	if (ext_ok() && (gStock.ext[EXT_BATT] & 3u) <= 2)
		s_batt_show = gStock.ext[EXT_BATT] & 3u;
	s_am_fix = !(ext_ok() && (gStock.ext[EXT_BATT] & 0x20u));
	gUpdAuto = ext_ok() && (gStock.ext[EXT_BATT] >> 2 & 3u) >= 2u ? (gStock.ext[EXT_BATT] >> 2 & 3u) - 1u : 0;
	s_bt_on = ext_ok() && (gStock.ext[EXT_BATT] & 0x40u) ? 1 : 0;
	s_chg_sleep = !(ext_ok() && (gStock.ext[EXT_BATT] & 0x80u));
	s_lock_ptt = ext_ok() && (gStock.ext[EXT_BATT] & 0x10u) ? 1 : 0;
	if (ext_ok() && (gStock.ext[EXT_SLEEP] & 0x3Fu) && (gStock.ext[EXT_SLEEP] & 0x3Fu) <= SLEEP_N)
		s_sleep_set = (uint8_t)((gStock.ext[EXT_SLEEP] & 0x3Fu) - 1u);
	if (ext_ok()) {                      /* the FM radio's last station and volume */
		uint16_t f = (uint16_t)(gStock.ext[EXT_FM] | gStock.ext[EXT_FM + 1] << 8);
		if (f >= 6400u && f <= 10800u)
			s_fm_10k = f;
		if (gStock.ext[EXT_FM_VOL] && gStock.ext[EXT_FM_VOL] <= 16u)
			s_fm_vol = (uint8_t)(gStock.ext[EXT_FM_VOL] - 1u);
		if (DEBUGGING && (gStock.ext[EXT_DEBUG] & 3u))
			gDebug = (gStock.ext[EXT_DEBUG] & 3u) == 2u;   /* as it was left (Sean, 2026-11-27) */
		for (int i = 0; i < 10; i++)
			s_aprs[i] = gStock.ext[EXT_APRS + i];
	}
	if (ext_ok() && (gStock.ext[EXT_BSAVE] & 7u) && (gStock.ext[EXT_BSAVE] & 7u) <= 4)
		s_bsave = (uint8_t)((gStock.ext[EXT_BSAVE] & 7u) - 1u);
	else
		s_bsave = gStock.raw[SET_POWER_SAVE] ? 3 : 0;
	s_mic_on = ext_ok() && (gStock.ext[EXT_SLEEP] & 0x80u) ? 0u : 1u;
	gRadioMicTrim = ext_ok() && (gStock.ext[EXT_BSAVE] >> 3) ? (uint8_t)((gStock.ext[EXT_BSAVE] >> 3) - 1u) : 15u;
	s_side[0].vfo = s_side[1].vfo = gVfo;
	s_side[0].ch = s_side[1].ch = -1;
	for (uint8_t side = 0; side < 2; side++) {
		s_active = side;
		start_side(side);
		side_save();
	}
	s_active = !s_active_scan && gStock.raw[SET_ACTIVE_SIDE] ? 1 : 0;
	gVfo = s_side[s_active].vfo;
	if (s_active_scan)
		mw_return_target(true);
	s_mr = s_side[s_active].mr;
	s_ch = s_side[s_active].ch;
	for (int i = 0; i < 13; i++)
		s_ch_name[i] = s_side[s_active].name[i];
	RADIO_Apply();
}

/* One side from the stock VFO log and work mode, into the working copy. */
static void start_side(uint8_t side)
{
	gVfo = s_side[side].vfo;
	s_mr = false;
	s_ch = -1;
	s_ch_name[0] = 0;
	if (gStock.have_vfo) {
		const StockVfo_t *v = &gStock.vfo[side];
		gVfo.freq = v->freq;
		gVfo.rx_tone = v->rx_tone;
		gVfo.tx_tone = v->tx_tone;
		gVfo.power = v->power ? POWER_LOW : POWER_HIGH;
		gVfo.narrow = v->narrow;
		gVfo.step = v->step < RADIO_StepCount ? v->step : 4;
		if (v->shift && v->offset)
			gVfo.tx_freq = v->shift > 0 ? v->freq + v->offset : v->freq - v->offset;
		if (v->squelch <= 9u)            /* this side's own squelch (record byte 31); else the shared byte */
			gVfo.squelch = v->squelch;
	}
	if (ext_ok())
		gVfo.mod = (Modulation_t)(gStock.ext[EXT_MOD_A + side] & 3u);
	RADIO_Apply();
	if ((gStock.raw[SET_WORK_MODE] >> (side ? 4 : 0) & 0xFu) == 1) {
		int saved = ext_ok() ? (int)(gStock.ext[EXT_CH_A + 2 * side] | gStock.ext[EXT_CH_A + 2 * side + 1] << 8) : -1;
		int n = saved >= 0 && saved < (int)CHANNEL_COUNT && CHANNEL_Next(saved - 1, +1) == saved
		        ? saved : CHANNEL_Next(-1, +1);     /* the saved channel if it is still filled, else the first */
		if (n >= 0) {
			s_vfo_keep[side] = gVfo;         /* the VFO from the stock log, for VFO/MR later */
			s_vfo_kept[side] = true;
			s_mr = true;
			channel_show(n);
		}
	}
}

/* ------------------------------------------------------------------------------------------- A/B and dual watch */
static void side_save(void)
{
	if (s_peek || s_asc.replying)
		return;                          /* the receiver currently contains another channel's VFO */
	Side_t *s = &s_side[s_active];

	s->vfo = gVfo;
	s->mr = s_mr;
	s->ch = s_ch;
	for (int i = 0; i < 13; i++)
		s->name[i] = s_ch_name[i];
}

static void side_load(uint8_t side)
{
	const Side_t *s = &s_side[side];
	uint8_t volume = gVfo.volume;

	s_active = side;
	gVfo = s->vfo;                          /* each side has its own squelch (Sean, 2026-11-27, release 1.0.0) */
	gVfo.volume = volume;                   /* one volume for both sides, as stock */
	s_mr = s->mr;
	s_ch = s->ch;
	for (int i = 0; i < 13; i++)
		s_ch_name[i] = s->name[i];
	RADIO_Apply();
	changed();
}

static void side_switch(void)
{
	dw_end();
	side_save();
	side_load(s_active ^ 1u);
}

/* Tune the other side for a moment. Only the radio settings are swapped in; the screen keeps the active side
 * until the other side opens. */
static void dw_begin(void)
{
	Vfo_t keep = gVfo;

	side_save();
	gVfo = s_side[s_active ^ 1u].vfo;
	gVfo.volume = keep.volume;            /* one volume for both, as stock; the squelch is the other side's own */
	s_peek = true;
	s_peek_held = false;
	RADIO_Apply();
}

static void peek_end(void)
{
	if (!s_peek)
		return;
	s_peek = s_peek_held = false;
	gVfo = s_side[s_active].vfo;
	RADIO_Apply();
}

static void dw_end(void)
{
	if (s_peek)
		DW_Reset();
	if (s_asc.reply_listen) {
		s_asc.reply_listen = false;
		s_asc.resume_ms = 0;
		s_asc.candidate.ch = -1;
	}
	if (s_asc.clock.phase != AS_A)
		s_asc.clock = (ActiveScanClock_t){ 0 };
	s_asc.carrier_b = false;
	peek_end();
}

static void multiwatch_reply_end(bool listen)
{
	if (!s_asc.replying)
		return;
	s_asc.replying = false;
	if (listen && s_asc.resume_ms) {
		/* RADIO_EndTx already restored receive on this memory. Use the same temporary B path as the scan. */
		s_asc.reply_listen = true;
		s_asc.candidate.ch = (int)mw_target_slot();
		s_asc.source.rx = gVfo.freq;
		s_peek = s_peek_held = true;
		return;
	}
	s_asc.resume_ms = 0;
	gVfo = s_side[s_active].vfo;
	RADIO_Apply();
}

static uint16_t mw_tx_quiet_ms(void)
{
	uint16_t ms = (uint16_t)(gSq3a.mw_resume_s * 1000u);
	return ms < DW_ACTIVE_MS ? DW_ACTIVE_MS : ms;
}

static void active_scan_tick(bool busy)
{
	uint32_t a_freq = mw_a_frequency();
	if (s_asc.map_ready && s_asc.map_a_freq != a_freq) {
		s_asc.map_ready = false;
		dw_end();
	}
	if (s_asc.heard_number && !s_asc.replying && s_asc.heard.rx == a_freq)
		mw_forget_heard();

	if (s_scan_paused && !busy && !s_asc.reply_listen && gSq3a.mw_auto_resume_s &&
	    gAppsUptimeMs - s_mw_display_at >= gSq3a.mw_auto_resume_s * 1000u)
		mw_toggle_pause();
	s_asc.running = !busy && !s_scan_paused;
	if (busy || (s_scan_paused && !s_asc.reply_listen)) {
		dw_end();
		if (RADIO_State() == RADIO_TX) {
			s_asc.clock = (ActiveScanClock_t){ 0 };
			s_asc.resume_ms = mw_tx_quiet_ms();
		}
		return;
	}
	bool carrier = RADIO_Carrier();
	if (s_asc.resume_ms) {
		/* Count from the end of the last carrier on the side used to transmit. */
		if (s_asc.reply_listen)
			s_asc.carrier_b = carrier;
		if (carrier) {
			s_asc.resume_ms = mw_tx_quiet_ms();
			return;
		}
		if (s_asc.resume_ms > APP_TICK_MS) {
			s_asc.resume_ms = (uint16_t)(s_asc.resume_ms - APP_TICK_MS);
			return;
		}
		if (s_asc.reply_listen) {
			if (!s_scan_paused)
				mw_return_target(false);
			dw_end();
			return;
		}
		s_asc.resume_ms = 0;
		s_asc.clock.elapsed = DW_ACTIVE_MS;
	}
	if (s_asc.map_ready && s_asc.empty)
		return;

	bool open = carrier && RADIO_State() == RADIO_RX_OPEN;
	if (s_peek && !s_asc.carrier_b && carrier && s_asc.clock.elapsed >= DW_SETTLE_MS) {
		s_asc.carrier_b = true;
		if (gSq3a.mw_smart)
			mw_heard((unsigned)s_asc.candidate.ch, s_asc.source.rx);
	}
	bool was_held = s_asc.clock.held;
	ActiveScanAction_t action = AS_Tick(&s_asc.clock, carrier, open, gVfo.rx_tone != 0, APP_TICK_MS,
	                                    (uint16_t)(gSq3a.mw_resume_s * 1000u), (uint8_t)(gSq3a.mw_a_interval + 1u));
	if (action == AS_RETURN_A) {
		if (was_held && !s_asc.clock.held)
			mw_return_target(false);
		s_asc.carrier_b = false;
		peek_end();
		return;
	}
	if (action == AS_NEXT_B) {
		/* A signal during the priority check can end the B hold before the scan is free to resume. */
		if (!s_peek && s_asc.use_heard && gSq3a.mw_return == SQ3A_MW_RETURN_VFO_B)
			mw_return_target(false);
		if (!s_asc.map_ready) {
			Sq3aMw_t selection = { 0 };
			if (s_xf_ok)
				SQ3A_MwLoad(&selection);
			mw_scan_map(&selection, mw_zones(&selection), false);
			s_asc.map_a_freq = a_freq;
			s_asc.map_ready = true;
			s_asc.empty = false;
			s_asc.candidate.ch = -1;
			s_asc.next_regular = 0;
			s_asc.hot_turn = false;
		}
		if (!active_scan_next()) {
			s_asc.clock = (ActiveScanClock_t){ 0 };
			peek_end();
			return;
		}
	}
	if (action == AS_NEXT_B || action == AS_RESUME_B) {
		if (!s_peek)
			side_save();                  /* consecutive B windows must keep the original A */
		gVfo = s_asc.candidate.vfo;
		gVfo.volume = s_side[0].vfo.volume;
		s_peek = true;
		s_asc.carrier_b = false;
		RADIO_Apply();
		if (action == AS_NEXT_B && gSq3a.mw_fast) {
			SYSTEM_WaitUs(AS_FAST_SETTLE_US);
			s_asc.clock.probe_quiet = RADIO_RxClearlyQuiet();
		}
	}
	if (s_peek && s_asc.clock.held && !s_peek_held) {
		s_asc.use_heard = true;
		s_asc.heard = s_asc.source;
		s_asc.heard_number = (uint16_t)(s_asc.candidate.ch + 1);
	}
	s_peek_held = s_peek && s_asc.clock.held;
}

static void dw_tick(bool busy)
{
	if (RADIO_State() == RADIO_TX)
		DW_Pause();                      /* a reply comes on the same side */
	switch (DW_Tick(dual_watch(), busy, RADIO_Carrier(), APP_TICK_MS)) {
	case DW_BEGIN:
		dw_begin();
		break;
	case DW_END:
		dw_end();
		break;
	case DW_HELD:
		s_peek_held = true;
		break;
	default:
		break;
	}
}

#if SETTINGS_ENABLE_SAVE
/* ------------------------------------------------------------------------------------------- saving
 * Only with SETTINGS_ENABLE_SAVE (store/settings.h). As soon as a change is done (the key let go, nothing typed half
 * way, no PTT or scan), the state goes back into the stock layout and both logs are written; an unchanged log is not
 * written, so held keys and repeats don't wear the flash (Sean, 2026-11-22: save at once, not 3 s later). A side in channel mode keeps its stock VFO
 * record: only the work-mode bit says it is in channel mode (the channel number is not known to us yet). */
static bool     s_save_due;

static void save_now(void)
{
	s_save_due = false;
	bool mode_saved = mode_save();       /* BUTTON MAP's whole bytes (and the modes) in MODE_REC */
	side_save();
	gStock.ext[EXT_MAGIC] = EXT_MAGIC_VALUE;
	gStock.ext[EXT_VOLUME] = gVfo.volume;
	gStock.ext[EXT_TXLOCK] = (uint8_t)(TXLOCK_Mode() + 1u);
	gStock.ext[EXT_REGION] = (uint8_t)(TXLOCK_Region() + 1u);
	gStock.ext[EXT_BATT] = (uint8_t)(s_batt_show | (gUpdAuto ? (gUpdAuto + 1u) << 2 : 0) | (s_lock_ptt ? 0x10u : 0) | (s_am_fix ? 0 : 0x20u) | (s_bt_on ? 0x40u : 0) | (s_chg_sleep ? 0 : 0x80u));
	gStock.ext[EXT_SLEEP] = (uint8_t)((s_sleep_set + 1u) | (s_mic_on ? 0u : 0x80u) | ((gSq3a.awake_pulse & SQ3A_PULSE_LED) ? 0x40u : 0u));
	gStock.ext[EXT_BSAVE] = (uint8_t)((s_bsave + 1u) | (gRadioMicTrim == 15u ? 0u : ((gRadioMicTrim + 1u) << 3)));   /* bits 3-7: MIC GAIN + 1, 0 = as calibrated */
	gStock.ext[EXT_FM] = (uint8_t)s_fm_10k;
	gStock.ext[EXT_FM + 1] = (uint8_t)(s_fm_10k >> 8);
	gStock.ext[EXT_FM_VOL] = s_fm_vol <= 15u ? (uint8_t)(s_fm_vol + 1u) : 0u;
	gStock.ext[EXT_DEBUG] = (uint8_t)((DEBUGGING ? gDebug + 1u : gStock.ext[EXT_DEBUG] & 3u) | key6(s_key_act[K_LAMP]) << 2);
	for (int i = 0; i < 10; i++)
		gStock.ext[EXT_APRS + i] = s_aprs[i];
	s_fm_wait = 0;
	gStock.raw[SET_POWER_SAVE] = s_bsave != 0;    /* stock's Save Mode as on/off, as CHIRP shows it */
	for (int i = 0; i < 3; i++)
		gStock.ext[EXT_EQ + i] = (uint8_t)(key6(s_key_act[i]) | (key6(s_key_act[K_MENU]) >> (2 * i) & 3u) << 6);
	for (int i = 0; i < 2; i++) {
		uint16_t ch = s_side[i].ch < 0 ? 0xFFFFu : (uint16_t)s_side[i].ch;
		gStock.ext[EXT_CH_A + 2 * i] = (uint8_t)ch;
		gStock.ext[EXT_CH_A + 2 * i + 1] = (uint8_t)(ch >> 8);
		gStock.ext[EXT_MOD_A + i] = (uint8_t)((unsigned)(s_side[i].mr && s_vfo_kept[i] ? s_vfo_keep[i] : s_side[i].vfo).mod
		                                      | key6(s_key_act[K_AB + i]) << 2);
	}
	gStock.raw[SET_SQUELCH] = gVfo.squelch;  /* the active side's, for stock and CHIRP; each side's in its VFO record */
	gStock.raw[SET_ACTIVE_SIDE] = s_active;
	gStock.raw[SET_WORK_MODE] = (uint8_t)((s_side[0].mr ? 0x01u : 0u) | (s_side[1].mr ? 0x10u : 0u));
	for (int i = 0; i < 2; i++) {
		const Vfo_t *v = s_side[i].mr && s_vfo_kept[i] ? &s_vfo_keep[i] : &s_side[i].vfo;   /* the VFO's, not a channel's */
		StockVfo_t *sv = &gStock.vfo[i];
		sv->squelch = v->squelch;        /* kept in channel mode too: it is the side's, not the VFO frequency's */
		if ((s_side[i].mr && !s_vfo_kept[i]) || v->freq > FREQ_SAVED_MAX)
			continue;
		sv->freq = v->freq;
		sv->rx_tone = v->rx_tone;
		sv->tx_tone = v->tx_tone;
		sv->power = v->power == POWER_LOW;
		sv->narrow = v->narrow;
		sv->step = v->step;
		if (v->tx_freq && v->tx_freq != v->freq) {
			sv->shift = v->tx_freq > v->freq ? 1 : -1;
			sv->offset = v->tx_freq > v->freq ? v->tx_freq - v->freq : v->freq - v->tx_freq;
		} else {
			sv->shift = 0;
			sv->offset = 0;
		}
	}
	int rs = s_xf_ok ? SETTINGS_SaveSettings() : -1;
	int rv = s_xf_ok && gStock.have_vfo ? SETTINGS_SaveVfos() : 0;
	if (mode_saved && !rs && !rv && gSq3a.pending_watch) {
		uint8_t pending = gSq3a.pending_watch;
		gSq3a.pending_watch = 0;
		if (!SQ3A_Save())
			gSq3a.pending_watch = pending;
	}
	if (rs || rv) {
		/* "SAVE FAIL S1 V0 E5 ST1C": which log failed, the flash driver's reason (extflash.h), status register */
		static char m[24];
		char *p = m, b[4];
		const char *q = "SAVE FAIL S";
		while (*q)
			*p++ = *q++;
		*p++ = rs ? '1' : '0'; *p++ = ' '; *p++ = 'V'; *p++ = rv ? '1' : '0'; *p++ = ' '; *p++ = 'E';
		*p++ = (char)('0' + (s_xf_ok ? EXTFLASH_LastError() % 10u : 9u)); *p++ = ' '; *p++ = 'S'; *p++ = 'T';
		UI_FormatHex(b, EXTFLASH_ReadStatus(), 2);
		*p++ = b[0]; *p++ = b[1]; *p = 0;
		gStoreWritten = gSettingsWritten = false;
		s_saved_ms = 0;
		note(m, COLOR_TX);
		RADIO_Beep(300, 400);
	}
}

static void save_tick(bool busy)
{
	if (!s_save_due || busy || s_hold_saves || s_key_held != KEY_INVALID)
		return;
	save_now();
}

static void save_soon(void)
{
	s_save_due = true;
}
#endif

void APP_Init(void)
{
	skip_clear();                       /* .ram2 is not cleared at start-up */
	BATTERY_StatsInit();
	MODULES_Init();
	APP_HeardClear();
	BOARD_Init();
	IO_BootGuard();                     /* PC6 input/no-pulls, before any app or the wire (app/io.c) */
	ST7735S_KeepDark(true);             /* lit once, with the picture or the main screen (below) */
	ST7735S_Init();
	KEYBOARD_Init();
#ifndef SPLIT_IMAGE                          /* the core does it first (core/core.c) */
	if (UPDATE_Requested()) {
		EXTFLASH_Init();
		ST7735S_SetBacklight(true);
		UPDATE_Mode(UPDATE_ReadPolish());  /* PTT-A + '=' at power-on; does not return */
	}
#endif
	CRASH_Init();               /* exception handlers, the restart record, a safe start after restarts in a row */
	RF_Init();                  /* .ram2 is not cleared: no stale session at power-on */
	s_file_display.phase = REMSET_NO_FILE;
	if (MON_ENABLE)
		REMSET_ProgressInit();
	APPDATA_Init();             /* nor a stale record owner (app/appdata.c) */
	SERIALGUARD_Reset();        /* no cable session at power-on (app/serialguard.c) */
#if APP_FM_ENABLE
	gRadioBeepHook = FMRX_Beep;  /* key beeps on the MCU's DAC, as stock; not the BK4819 (it blipped on the air) */
#endif
	BK4819_Init();
	/* = held at power-on without PTT-A (the update mode's check, update_radio.c, without the PTT): the menu, opened
	 * at its hidden items (region, TX lock). Read here, as UPDATE_Requested reads it: rows all low, PC2 low. */
	bool hidden_menu = !KEYBOARD_IsPttPressed() && !GPIO_CheckBit(PIN_KEY_COL0);
	KEY_Code_t boot_key = KEYBOARD_Poll();
	s_boot_eq = hidden_menu;             /* also lets the radio transmit under 5 % battery */
	EXTFLASH_Init();
	s_xf_ok = EXTFLASH_ReadId() == EXTFLASH_ID;
	gRadioSql = RADIO_SquelchStandard;
	bool first_install = s_xf_ok && SQ3A_Load(mode_load());
#if KEYTEST_ENABLE
	/* a top-row key (wired to GND) held at power-on, PTT not held: the key test */
	if (!hidden_menu && !KEYBOARD_IsPttPressed()) {
		if (boot_key == KEY_DIRECT0 || boot_key == KEY_VM || boot_key == KEY_AB || boot_key == KEY_LAMP) {
			ST7735S_SetBacklight(true);
			KEYTEST_Run();
		}
	}
#endif
	/* The screen's colors (ui/theme.c): the record, or the defaults when EXIT is held at power-on, which is the
	 * way back from a record that cannot be read. Scanned here, as the key test does, because this is before the
	 * main loop. */
	THEME_Init(s_xf_ok && boot_key != KEY_EXIT);          /* and with it the two fonts (ui/userfont.c) */
	SHELF_Init();
	MODULES_Reshelve();
	gAppsFlashOk = s_xf_ok;
	if (s_xf_ok) {
		uint8_t *cal = gScratch;         /* copied by CALIB_Set; nothing has the scratch RAM yet at power-on */
		EXTFLASH_Read(CALIB_ADDR, cal, CALIB_LEN);
		CALIB_Set(cal);
		NAME_Load();
	}
	BK4819_Filters();                    /* once: NRFB's per-radio filter sets, from the calibration just read */
	ADC_Init();
	BATTERY_Set(ADC_Read(ADC_CH_BATTERY, 8));
	RADIO_Init();
	RADIO_SetDtmfReceive(gSq3a.dtmf_rx);
	start_from_stock();
	s_mw_notice_ms = 0;                 /* .ram2 is not cleared at start-up */
	if (first_install) {
		bool legacy = ext_ok();
		if (legacy) {
			gSq3a.backlight_extended = 0;
			gSq3a.awake_pulse = (gStock.ext[EXT_SLEEP] & 0x40u) ? SQ3A_PULSE_LED : SQ3A_PULSE_OFF;
		} else
			gStock.raw[SET_MENU_EXIT] = SETTINGS_MENU_EXIT_DEFAULT;
#if SETTINGS_ENABLE_SAVE
		/* Commit the stock timer first. If that write fails, the blank SQ3A record retries on boot. */
		if (legacy || !gStock.have_settings || SETTINGS_SaveSettings() == 0)
			SQ3A_Save();
#endif
	}
	if (!CRASH_Safe() && !hidden_menu && !KEYBOARD_IsPttPressed() && !KEYBOARD_IsPtt2Pressed()) {
		unsigned key_mode = boot_key == KEY_4 ? 3u : (unsigned)boot_key - KEY_1;
		bool key_selects_mode = key_mode < WATCH_COUNT && boot_key != KEY_STAR;
		if (key_selects_mode)
			s_wait_release = true;
		unsigned mode = key_selects_mode ? key_mode : (unsigned)gSq3a.pending_watch - 1u;
		if (mode < WATCH_COUNT && (gSq3a.pending_watch || mode != watch_mode())) {
			watch_set(mode);
#if SETTINGS_ENABLE_SAVE
			save_soon();
#endif
		}
	}
	{
		/* "LOAD S1 V1 X1": settings log, VFO log, our extra bytes (channel numbers, volume) found at start-up */
		static char m[] = "LOAD S0 V0 X0";
		copy_text(m, UI_Local("LOAD S0 V0 X0"), sizeof m);
		m[6] = gStock.have_settings ? '1' : '0';
		m[9] = gStock.have_vfo ? '1' : '0';
		m[12] = ext_ok() ? '1' : '0';
		note(s_xf_ok ? m : "NO EXT FLASH", s_xf_ok ? COLOR_DIM : COLOR_TX);
		if (CRASH_Safe())                /* restarted early twice in a row: nothing starts by itself this time */
			note("SAFE START", COLOR_TX);
		else if (CRASH_Restarted())
			note(CRASH_Text(), COLOR_WARN);
	}
#if PROGRAM_ENABLE
	if (s_xf_ok)
		PROGRAM_Init();         /* CHIRP over the cable (app/program.c) */
#endif
#if PROGRAM_ENABLE && PROGRAM_BT && !BT_LE_ENABLE
	BT_Init(PROGRAM_BtReceive);  /* CHIRP over Bluetooth SPP (Bluetooth edition) */
#else
	BT_Init(0);
#endif
	/* PROGRAM_Init restarts the display, so draw the startup screen after it. */
	bool splash_on = !CRASH_Safe() && !hidden_menu && gSq3a.boot_screen != SQ3A_BOOT_MAIN;
	if (splash_on) {
		ST7735S_SetBacklight(false);
		if (gSq3a.boot_screen != SQ3A_BOOT_PICTURE || !s_xf_ok || !splash_picture())
			splash_identity(gSq3a.boot_screen == SQ3A_BOOT_LOGO);
		ST7735S_SetBacklight(true);
	}
	uint32_t splash_t0 = SYSTEM_Ms();    /* held from when it shows */
#if APP_FM_ENABLE
	if (!CRASH_Safe())
		FMRX_BeepPrepare();              /* the beeps' DAC, with everything else ready (behind the picture) */
#endif
	while (splash_on && SYSTEM_Ms() - splash_t0 < SPLASH_MIN_MS)
		SYSTEM_DelayMs(10);
	ST7735S_KeepDark(false);
	ST7735S_SetBacklight(true);
#if MON_ENABLE
	gMonBt = s_bt_on && !CRASH_Safe();   /* bg_tick starts it */
#endif
	go(SCREEN_MAIN);
	if (hidden_menu) {
		s_menu_hidden = true;
		s_menu_sec = SEC_SYSTEM;             /* SYSTEM, at the first hidden item */
		s_menu_sel = M_REGION;
		s_menu_edit = 0;
		s_wait_release = true;               /* the = still held is not a press */
		go(SCREEN_MENU);
	}
#if APP_FM_ENABLE && FM_DEV_AUTOSTART
	else if (MODULES_Find(MOD_FMRADIO))
		app_open(MODULES_Find(MOD_FMRADIO));
#endif
}

/* Backlight time is measured from the last key, PTT or reception. A zero duration keeps it on. */
static void light_wake(void)
{
	s_light_at = gAppsUptimeMs;
	if (!s_light_on) {
		s_light_on = true;
		ST7735S_SetBacklight(true);
	}
}

static void light_tick(void)
{
	uint32_t seconds = BACKLIGHT_S[backlight_index()];
	if (s_light_on && seconds && gAppsUptimeMs - s_light_at >= seconds * 1000u) {
		s_light_on = false;
		ST7735S_SetBacklight(false);
	}
}

/* Transmit refusals from the stock settings: busy lockout in VFO mode (0x0F) refuses PTT while a signal is
 * heard; the time-out timer (0x05, n x 15 s) ends a long transmission until PTT is let go. */
/* Under 5 %: transmit refused, unless the radio was switched on with = held (Sean, 2026-11-24) */
static bool tx_batt_locked(void)
{
	return !s_boot_eq && BATTERY_Raw() && BATTERY_Percent() < 5;
}

static bool tx_busy_locked(bool mr)
{
	return !mr && gStock.raw[SET_BCL] && RADIO_State() == RADIO_RX_OPEN && (gVfo.squelch || RADIO_Carrier());
}

/* The = key: one press, two presses (the second within EQ_DOUBLE_MS of letting go) and held (EQ_HOLD_MS), each
 * with the action chosen in BUTTON MAP. Only on the main screen with the keys unlocked; a press waits EQ_DOUBLE_MS
 * for a second one only when a double-press action is set. While transmitting, = sends 1750 Hz (app_tick). */
#define EQ_HOLD_MS   500u
#define EQ_DOUBLE_MS 300u

static void key_feedback(void)
{
	if (!gStock.raw[SET_BEEP])
		return;
	if (gSq3a.key_tone)
		RADIO_Beep(1000, 40);
#if APP_FM_ENABLE
	else if (RADIO_State() != RADIO_TX && !RADIO_OverlayOn())
		FMRX_KeyClick();
#endif
}

static void key_action(uint8_t a)
{
	switch (a) {
	case KA_MONITOR:
		RADIO_Monitor(!RADIO_MonitorOn());
		key_note(RADIO_MonitorOn() ? "MONITOR ON" : "MONITOR OFF");
		break;
	case KA_SCAN:
		if (mw_on_a())
			mw_toggle_pause();
		else if (SCAN_Active()) {
			SCAN_Stop();
			key_note("SCAN STOPPED");
		} else {
			scan_start(+1);
			if (SCAN_Active())
				key_note("SCAN");
		}
		break;
	case KA_SCAN_LIST: scan_list_open(); break;
	case KA_QUICK: quick_open(); break;
	case KA_WATCH_MENU: watch_picker_open(); break;
	case KA_SIGNAL: app_open(MODULES_Find(MOD_STD_SIGNAL)); break;
	case KA_DAYLIGHT:
		if (set_setting(menu_setting(M_DAYLIGHT), !gSq3a.daylight))
			key_note(gSq3a.daylight ? "DAYLIGHT ON" : "DAYLIGHT OFF");
		else
			note("SAVE FAILED", COLOR_TX);
		break;
	case KA_AB:    key_main(KEY_ACT_AB); break;
	case KA_VM:    key_main(KEY_ACT_VM); break;
	case KA_ZONE:  key_memory(true); break;
	case KA_BW:    key_bandwidth(); break;
	case KA_LAMP:  lamp_step(); break;
	case KA_POWER:
		menu_change(M_POWER, 0);
		RADIO_Apply();
		key_note(gVfo.rx_only ? "RX ONLY" : gVfo.power == POWER_LOW ? "POWER LOW" : "POWER HIGH");
		break;
	case KA_DW:
		menu_change(M_DW, 0);
		watch_note();
		break;
	case KA_LOCK:
		gStock.raw[SET_KEY_LOCK] = 1;
		key_note("KEYS LOCKED");
		break;
	case KA_SQL_UP:
	case KA_SQL_DOWN: {                  /* squelch one step, shown on the bottom line (K5 feature 4.19) */
		char t[12];
		if (a == KA_SQL_UP ? gVfo.squelch < 9 : gVfo.squelch > 0)
			gVfo.squelch = (uint8_t)(a == KA_SQL_UP ? gVfo.squelch + 1u : gVfo.squelch - 1u);
		RADIO_Apply();
		channel_keep();
		copy_text(t, UI_Local("SQUELCH "), sizeof t);
		t[8] = (char)('0' + gVfo.squelch);
		t[9] = 0;
		key_note_latest(t);
		break;
	}
	case KA_REVERSE:                     /* listen on a repeater's input, send on its output; again: back */
		if (gVfo.rx_only || !gVfo.tx_freq || gVfo.tx_freq == gVfo.freq) {
			note("NO SHIFT HERE", COLOR_WARN);
			RADIO_Beep(400, 120);
			return;
		} else {
			int ch = s_mr ? s_ch : -1;
			bool undo = reverse_active(s_active, &gVfo, ch);
			uint32_t f = gVfo.freq;
			uint16_t t = gVfo.rx_tone;
			gVfo.freq = gVfo.tx_freq;
			gVfo.tx_freq = f;
			gVfo.rx_tone = gVfo.tx_tone;
			gVfo.tx_tone = t;
			s_reverse[s_active].rx = undo ? 0 : gVfo.freq;
			s_reverse[s_active].tx = f;
			s_reverse[s_active].ch = ch;
			RADIO_Apply();
			key_note(undo ? "REVERSE OFF" : "REVERSE");
		}
		break;
	case KA_TOVFO:                       /* the channel as a VFO that can be tuned and changed */
		if (!s_mr) {
			key_note("ALREADY IN VFO");
			RADIO_Beep(400, 120);
			return;
		}
		s_mr = false;
		s_ch = -1;
		s_ch_name[0] = 0;
		s_vfo_mode[s_active] = s_mode[s_active];
		mode_save();
		key_note("CHANNEL TO VFO");
		break;
	default:
		if (a >= KA_APP0)
			app_open(MODULES_Find((uint8_t)(a - KA_APP0)));
		return;
	}
	key_feedback();
	light_wake();
	changed();
#if SETTINGS_ENABLE_SAVE
	if (a != KA_DAYLIGHT && a != KA_LAMP)
		save_soon();                    /* Daylight saves separately, and the flashlight is temporary. */
#endif
}

static bool signal_action(uint8_t action)
{
	return action == KA_SIGNAL || signal_meter_id((uint8_t)(action - KA_APP0));
}

/* the action of a BUTTON MAP key, with its shortcut */
static void key_do(int k)
{
	uint8_t a = s_key_act[k];

	/* = resolves its action later. If it didn't open the meter, act on the selected VFO. */
	if (k <= K_EQHOLD && s_peek && !signal_action(a))
		dw_end();
	if (a >= KA_APP0 && a < KA_ZONE && s_key_sub[k]) {
		const AppDef_t *app = MODULES_Find((uint8_t)(a - KA_APP0));

		if (app)
			LAUNCH_Shortcut((uint8_t)(a - KA_APP0), s_key_sub[k]);
	}
	key_action(a);
}

static void eq_tick(bool ptt)
{
	static uint8_t  taps;
	static uint16_t ms;
	static bool     held, was, block;
	bool down;

	if (s_mon_held != KEY_INVALID && s_key_held != s_mon_held) {
		s_mon_held = KEY_INVALID;
		RADIO_Monitor(false);
		key_note("MONITOR OFF");
	}
	down = s_key_held == KEY_EQUALS && !s_wait_release && s_screen == SCREEN_MAIN && !ptt
	            && RADIO_State() != RADIO_TX && !gStock.raw[SET_KEY_LOCK] && !s_entry_len;

	/* a = still down from something else (the 1750 Hz tone, the menu, the lock) counts only after it is let go */
	if (s_key_held != KEY_EQUALS)
		block = false;
	else if (!down && !was)
		block = true;
	down = down && !block;

	if (ms < 0xFFFFu - APP_TICK_MS)
		ms += APP_TICK_MS;
	if (down != was)
		ms = 0;
	if (down && !was)
		light_wake();
	if (down && !was && !held)
		taps++;
	if (down && taps == 1 && !held && ms >= EQ_HOLD_MS) {
		held = true;
		taps = 0;
		if (s_key_act[K_EQHOLD] == KA_MONITOR) {
			if (mw_on_a() && s_peek)
				dw_end();
			RADIO_Monitor(true);         /* open while held */
		} else
			key_do(K_EQHOLD);
	}
	if (!down && held) {
		held = false;
		if (s_key_act[K_EQHOLD] == KA_MONITOR) {
			RADIO_Monitor(false);
			key_note("MONITOR OFF");
		}
	}
	if (!down && taps) {
		if (taps >= 2) {
			taps = 0;
			key_do(K_EQ2);
		} else if (s_key_act[K_EQ2] == KA_NONE || ms >= EQ_DOUBLE_MS) {
			taps = 0;
			key_do(K_EQ);
		}
	}
	was = down;
}

/* ------------------------------------------------------------------------------------------- power saving
 * One receiver duty cycle for both, as on the UV-K5 (its app/app.c, FUNCTION_POWER_SAVE): the BK4819 asleep
 * (RADIO_RxSleep: REG_30 = 0, REG_37 = 0x1D00) for an off time, then awake to listen, on A and B in turn when dual
 * watch is on. A carrier keeps it listening up to DUTY_HOLD_MS so a tone can be checked; the squelch opening makes
 * sleep_tick busy, which ends the duty cycle and the radio receives as usual.
 *  - Battery save (MENU -> BAT SAVE): after BSAVE_IDLE_MS idle on the main screen, listen 100 ms, off n x 100 ms.
 *  - Sleep, after F4HWN's SetOff (MENU -> SLEEP, or SLEEP NOW): after the set time the last 10 s blink the
 *    backlight; then the panel sleeps, the backlight is off, listen SLEEP_LISTEN_MS, off SLEEP_OFF_MS; the red
 *    LED blinks every 5 s (F4HWN blinks its red one every 2 s). A key wakes it (and is not acted on), as does PTT.
 *    The charger wakes it too. With CHG SLEEP off the time does not run while it is charged (SLEEP NOW still works): it
 *    does from the unplugging on, SLEEP_AGAIN_MS of it if the charger had woken it.
 *    A signal wakes it too; SLEEP_AGAIN_MS after that signal it sleeps again (2026-11-29: before, it stayed up for the
 *    whole time set, so with a busy channel it hardly ever slept). An open app that only uses the receiver (SPECTRUM)
 *    is left and entered again at waking; one that plays or records something (FM RADIO, WEATHER, MARINE, APRS,
 *    SUB-GHZ, FREQ COPY, MORSE, BT CHIRP) keeps the receiver on, and so does broadcast FM in the VFO.
 * Asleep, the main loop runs every SLEEP_TICK_MS and the CPU stops in between (SYSTEM_Rest). */
#define SLEEP_OFF_MS    3000u
#define SLEEP_LISTEN_MS  200u
#define SLEEP_WARN_MS  10000u
#define SLEEP_AGAIN_MS 15000u
#define BSAVE_IDLE_MS  10000u
#define BSAVE_LISTEN_MS  100u
#define DUTY_HOLD_MS    1000u

static uint32_t s_cable_ms;             /* when bytes last came in on the cable */
static bool     s_cable_used;

/* Every core refusal that applies to an app's own transmission, in the voice PTT's order, and the cable and key
 * lock too (the goal's phase 4 list). app/rf.c calls this for a request and for every key, the same checks the PTT
 * path runs in this file. A string is the reason; 0 means the radio's own checks are the only ones left.
 *
 * The cable is the serial guard's (app/serialguard.h), not "any byte in 5 s": an unplugged plug's isolated 00/FF is
 * contact noise and must not stop a CW session, while a programming hello or a monitor command (and any other byte,
 * while it is unqualified) must. The voice PTT keeps the plain 5 s rule below, as before. */
AppTxRefusal_t APP_TxRefusal(void)
{
	if (UPD_Busy())
		return APP_TX_UPDATING;
	if (tx_busy_locked(s_mr))
		return APP_TX_BUSY;
	if (tx_batt_locked())
		return APP_TX_BATTERY;
	if (gStock.raw[SET_KEY_LOCK])
		return APP_TX_LOCK;
	if (SERIALGUARD_Confirmed(SYSTEM_Ms()))
		return APP_TX_CABLE;
	if (SERIALGUARD_Blocked(SYSTEM_Ms()))
		return APP_TX_SERIAL;
	return APP_TX_OK;
}

/* An app that declares APP_RF drives the radio itself: what it hears is its own business. */
#define IS_RF_APP (s_app && MODULES_RfAllowed(s_app))
#if INPUT_ENABLE
/* An app that claims both PTT contacts has them as paddles: raw levels, and it debounces them itself. */
#define PTT_PADDLE INPUT_Claimed(INPUT_PTT)

/* The core's contacts during a bounded radio wait (radio.h, APP_ContactPoll): a CW session's tick is 2 ms, but a mark's
 * 4 ms ramp and its 1 + 5 ms settle run inside RADIO_CwKeyTx, and a tap there must still reach the app. Reads the
 * keyboard and the core's own RAM only: no UART, display or BK4819 work. An edge seen here carries the current tick's
 * time. The same startup, LOCK PTT and paddle-claim gates as APP_Tick decide the level the app sees. */
void APP_ContactPoll(void)
{
	uint32_t raw = INPUT_PttMask(KEYBOARD_IsPttPressed(), KEYBOARD_IsPtt2Pressed());
	uint32_t shown = INPUT_PttShown(raw, s_ptt_filtered, PTT_PADDLE, s_ptt_armed, PTT_LOCKED);

	INPUT_Tick(gAppsUptimeMs, s_key_held, shown, raw | s_ptt_filtered);
}
#endif
static bool     s_asleep;
static uint32_t s_idle_sleep_ms;        /* how long nothing has happened (sleep_tick) */
static uint16_t s_blink_ms;
static uint32_t s_battery_alert_at;
static uint16_t s_phase_ms;             /* time in this off or listen phase */
static bool     s_listening;            /* the receiver is awake for a listen window */
static bool     s_listen_other;         /* this window is on the other side (dual watch) */
static bool     s_by_signal;            /* woken by a signal, no key since: asleep again SLEEP_AGAIN_MS after it */
static bool     s_sleep_paused;         /* the open app was left for the sleep (s_paused) */

/* Back to the active side: end a listen window on the other side first. */
static void duty_rx_active(void)
{
	if (s_peek && !signal_holds_other())
		dw_end();                        /* the active side again (RADIO_Apply) */
}

static void duty_start(void)
{
	if (s_duty_on)
		return;
	s_duty_on = true;
	s_phase_ms = 0;
	s_listening = false;
	s_listen_other = false;
	RADIO_Monitor(false);
	duty_rx_active();
	RADIO_RxSleep();
}

static void duty_stop(void)
{
	if (!s_duty_on)
		return;
	s_duty_on = false;
	s_listening = false;
	/* a signal heard on the other side: back to the active side, and dual watch finds it again within its cycle */
	duty_rx_active();
	DW_Reset();
	if (RADIO_RxAsleep())
		RADIO_Apply();
}

static void duty_tick(uint16_t off_ms, uint16_t listen_ms)
{
	s_phase_ms = (uint16_t)(s_phase_ms + APP_TICK_MS);
	if (!s_listening) {
		if (s_phase_ms >= off_ms) {          /* listen: the next side in turn with dual watch on, else this one */
			s_phase_ms = 0;
			s_listening = true;
			s_listen_other = dual_watch() && !DW_ManualActive() && !s_listen_other;
			if (s_listen_other)
				dw_begin();              /* the other side's settings, receiver awake (RADIO_Apply) */
			else
				RADIO_Apply();
		}
	} else if (s_phase_ms >= (RADIO_Carrier() ? DUTY_HOLD_MS : listen_ms)) {
		s_phase_ms = 0;                      /* nothing for this radio: off again */
		s_listening = false;
		duty_rx_active();
		RADIO_RxSleep();
	}
}

static bool sleep_rx_free(void);         /* below */

/* Backlight pulses keep the panel blank throughout timed-out standby. RX, TX and the normal backlight timer
 * take over when the radio becomes busy. Battery monitoring samples after the brief change in backlight load. */
static void standby_lights(bool idle)
{
	uint8_t next = 0, mode = gSq3a.awake_pulse;

	if (idle && mode) {
		s_blink_ms = (uint16_t)(s_blink_ms + APP_TICK_MS);
		if (s_blink_ms >= (gSq3a.awake_led_period + 1u) * 1000u) {
			s_blink_ms = 0;
			next = PULSE_STARTED;
		} else if (s_blink_ms < 80u)
			next = s_awake_outputs & PULSE_STARTED;

		if (next & PULSE_STARTED) {
			if ((mode & SQ3A_PULSE_LED) && s_blink_ms < 50u)
				next |= PULSE_GREEN;
			if ((mode & SQ3A_PULSE_LIGHT) && !s_light_on)
				next |= PULSE_LIGHT;
		}
	} else
		s_blink_ms = 0;

	uint8_t alarm = gSq3a.battery_alert;
	if (!alarm || BATTERY_Charging() || !BATTERY_Low())
		s_battery_alert_at = gAppsUptimeMs;
	else if (idle) {
		uint32_t elapsed = gAppsUptimeMs - s_battery_alert_at;
		/* Three 50 ms flashes in the last 300 ms of each 10 s interval. */
		unsigned phase = elapsed % 10000u;
		if (alarm != SQ3A_BAT_ALERT_SOUND && phase >= 9700u && phase % 100u < 50u)
			next = (next & ~PULSE_GREEN) | PULSE_RED;
		if (elapsed >= 60000u) {
			s_battery_alert_at = gAppsUptimeMs;
			if (alarm >= SQ3A_BAT_ALERT_BOTH)
				RADIO_Beep(500, 300);
		}
	}

	uint8_t changed = next ^ s_awake_outputs;
	if ((changed & PULSE_GREEN) && RADIO_State() != RADIO_RX_OPEN)
		IO_LedRx((next & PULSE_GREEN) != 0);
	if ((changed & PULSE_RED) && RADIO_State() != RADIO_TX)
		IO_LedTx((next & PULSE_RED) != 0);
	s_awake_outputs = next;
}

static void sleep_enter(void)
{
	standby_lights(false);
	s_asleep = true;
	s_by_signal = false;
	if (s_screen == SCREEN_APP && s_app && RADIO_Probing() && sleep_rx_free()) {
		app_suspend();
		s_sleep_paused = true;
	}
	s_blink_ms = 0;
	BATTERY_Slept();
	ST7735S_SetBacklight(false);
	s_light_on = false;
#if APP_FM_ENABLE
	FMRX_BeepOff();                      /* no DAC current while asleep (an open FM radio keeps it) */
#endif
	if (sleep_rx_free())
		duty_start();
}

static void sleep_wake(void)
{
	s_idle_sleep_ms = 0;
	duty_stop();
	if (!s_asleep)
		return;
	s_asleep = false;
	if (s_sleep_paused && s_paused)
		s_pause_ms = s_by_signal ? 0 : CALL_MS;   /* a key: the app at once; a signal: 5 s after it */
	s_sleep_paused = false;
	if (RADIO_State() != RADIO_RX_OPEN)
		IO_LedRx(false);
	IO_LedTx(false);
#if APP_FM_ENABLE
	FMRX_BeepPrepare();                  /* the beeps' DAC again */
#endif
	s_redraw = true;
	s_light_on = false;
	light_wake();
}

static uint16_t s_news_ms;

/* an app has news: the screen on, the green LED three times */
void APP_Notify(void)
{
	sleep_wake();
	light_wake();
	s_news_ms = 600;
	s_call_app = 0;
	if (s_bg)
		s_news = s_bg;
}

/* busy: something that keeps the radio awake (a key down, PTT, transmit, an open squelch, scanning, typing) */
static void sleep_tick(bool busy)
{
	uint32_t limit = (uint32_t)SLEEP_S[s_sleep_set < SLEEP_N ? s_sleep_set : SLEEP_DEFAULT] * 1000u;
	uint8_t bs = s_bsave < 4 ? BSAVE_OFF[s_bsave] : 0;

	gSystemRest = false;
	if (busy) {
		standby_lights(false);
		if (RADIO_State() == RADIO_RX)
			s_by_signal = false;         /* a key or the like */
		else if (s_asleep)
			s_by_signal = RADIO_State() == RADIO_RX_OPEN;
		sleep_wake();                    /* SLEEP NOW stays pending until the keys are let go */
		return;
	}
	if (s_sleep_now) {
		s_sleep_now = false;
		sleep_enter();
		return;
	}
	if (s_asleep) {                      /* the red LED on for 50 ms every 5 s */
		s_blink_ms = (uint16_t)(((unsigned)s_blink_ms + APP_TICK_MS) % 5000u);
		IO_LedTx(s_blink_ms < 50u);
		if (sleep_rx_free())
			duty_tick(SLEEP_OFF_MS, SLEEP_LISTEN_MS);
		/* the charger comes: the screen on, as with a signal. 300 ms after a listen window the battery is calm again */
		static uint16_t look_ms;
		if (s_duty_on && !s_listening && s_phase_ms >= 300u && !BCAST_On() && (look_ms = (uint16_t)(look_ms + APP_TICK_MS)) >= 100u) {
			look_ms = 0;
			if (BATTERY_WatchSleep(ADC_Sum(ADC_CH_BATTERY, 16))) {
				s_by_signal = true;      /* asleep again after a while */
				sleep_wake();
				return;
			}
		}
		/* the CPU stops between ticks: only with the receiver off, nothing coming in on the cable and no Bluetooth */
		gSystemRest = RADIO_RxAsleep() && !gSystemIdle && !UPD_Busy()
		              && !(s_cable_used && gAppsUptimeMs - s_cable_ms < 5000u)
#if BT_LE_ENABLE
		              && !BTLE_IsOn()
#endif
		              ;
		return;
	}
	if (BATTERY_Charging() && !s_chg_sleep)
		s_idle_sleep_ms = 0;             /* and no battery save: the receiver's going on and off would hide the unplugging */
	else if (s_idle_sleep_ms < 0xFFFF0000u)
		s_idle_sleep_ms += APP_TICK_MS;
	if (s_by_signal && (!limit || limit > SLEEP_AGAIN_MS))
		limit = SLEEP_AGAIN_MS;          /* also after SLEEP NOW with SLEEP off */
	bool sleep_warning = limit && !s_by_signal && s_idle_sleep_ms < limit && limit - s_idle_sleep_ms <= SLEEP_WARN_MS;
	standby_lights(s_screen == SCREEN_MAIN && !s_news_ms && !sleep_warning);
	if (limit) {
		if (sleep_warning) {
			/* the last 10 s: the backlight on for 0.5 s every 2 s (as F4HWN) */
			if (ST7735S_BacklightRequested())
				ST7735S_SetBacklight(false);
			s_light_on = false;          /* a key then lights it again (light_wake) */
			s_awake_outputs |= PULSE_SLEEP_WARN;
			if ((limit - s_idle_sleep_ms) % 2000u >= 1500u)
				s_awake_outputs |= PULSE_LIGHT;
		}
		if (s_idle_sleep_ms >= limit) {
			sleep_enter();
			return;
		}
	}
	bool multiwatch = mw_on_a() && (s_asc.reply_listen || (!s_scan_paused && !(s_asc.map_ready && s_asc.empty)));
	if (bs && s_screen == SCREEN_MAIN && !BCAST_On() && !s_mode_run && !DW_ManualActive() && !multiwatch &&
	    s_idle_sleep_ms >= BSAVE_IDLE_MS) {
		duty_start();
		duty_tick((uint16_t)(bs * 100u), BSAVE_LISTEN_MS);
	} else
		duty_stop();
}

/* A PTT pin counts as changed only after PTT_STABLE_MS of the same readings (it bounced on a radio). One reading never
 * stands for more than PTT_READ_MS: after a slow tick a single low one used to be enough, and with the remote control
 * busy PTT-B keyed by itself (Sean, radio, 2026-11-28). A press after a slow tick is looked at for 8 ms more, and while
 * bytes come in on the cable (its contacts are beside the speaker-mic's PTT) it has to stay longer. */
#define PTT_STABLE_MS 40u
#define PTT_CABLE_MS  150u
#define PTT_READ_MS   5u
#define PTT_ARM_MS    1000u        /* both PTTs released this long after power-on before either works */
static uint16_t s_ptt_arm_ms;
static bool ptt_debounced(bool raw, unsigned i)
{
	static bool    state[2];
	static uint8_t ms[2];
	uint8_t step = (uint8_t)(APP_TICK_MS < PTT_READ_MS ? APP_TICK_MS : PTT_READ_MS);
	uint8_t need = raw && s_cable_used && gAppsUptimeMs - s_cable_ms < 500u ? PTT_CABLE_MS : PTT_STABLE_MS;

	if (raw && !state[i] && APP_TICK_MS > 2u * PTT_READ_MS) {
		for (unsigned k = 0; k < 16u && raw; k++) {
			SYSTEM_DelayUs(500);
			raw = i ? KEYBOARD_IsPtt2Pressed() : KEYBOARD_IsPttPressed();
		}
		step = (uint8_t)(APP_TICK_MS < 20u ? APP_TICK_MS : 20u);
	}
	if (raw == state[i])
		ms[i] = 0;
	else if ((ms[i] = (uint8_t)(ms[i] + step)) >= need) {
		state[i] = raw;
		ms[i] = 0;
	}
	return state[i];
}

/* The battery is empty (app/flat.h). Counted once a second while nothing transmits: FLAT_WARN_S seconds low, then it says so for as long
 * again, asleep it doesn't; then everything goes off. A key or PTT while it says so: FLAT_MORE_MS more, as often as one likes. */
#define FLAT_WARN_S  30u
#define FLAT_MORE_MS 300000u
static uint8_t  s_flat_s;
static bool     s_flat_more;
static uint32_t s_flat_until;

static void flat_enter(void)
{
	sweep_end();
	SCAN_Stop();
	tscan_stop();
	if (s_app) {
		const AppDef_t *a = s_app;
		s_app = 0;
		TEXT_End();
		app_leave(a);
	}
	APP_BackgroundEnd();
	BCAST_Stop();
	dw_end();
	duty_rx_active();
#if SETTINGS_ENABLE_SAVE
	if (s_save_due || s_fm_wait)
		save_now();
#endif
	ST7735S_SetBacklight(false);
	ST7735S_Sleep(true);
	IO_Lamp(false);
	IO_LedRx(false);
	IO_LedTx(false);
#if APP_FM_ENABLE
	FMRX_BeepOff();
#endif
	RADIO_RxSleep();
	IO_Amp(0xFF, false);
#if BT_LE_ENABLE
	BT_Init(0);
	for (unsigned i = 0; i < 30u; i++) {     /* the link gets to say so */
		SYSTEM_DelayMs(10);
		BTLE_Tick();
	}
#endif
	FLAT_Run();
}

/* once a second */
static void flat_tick(void)
{
	uint16_t mv = BATTERY_Millivolts();

	if (s_flat_more && (int32_t)(gAppsUptimeMs - s_flat_until) >= 0)
		s_flat_more = false;
	if (mv < FLAT_MIN_MV || mv > FLAT_MV || s_flat_more || BATTERY_Charging() || UPD_Busy()
#if MON_ENABLE
	    || REMSET_Busy()
#endif
	    ) {
		s_flat_s = 0;
		return;
	}
	s_flat_s++;
	if (s_flat_s >= FLAT_WARN_S * (s_asleep ? 1u : 2u))
		flat_enter();
	if (s_flat_s >= FLAT_WARN_S && !s_asleep) {
		if (s_flat_s == FLAT_WARN_S)
			light_wake();
		note("EMPTY: KEY = 5 MIN", COLOR_TX);
		if (s_flat_s % 5u == 0)
			RADIO_Beep(500, 200);
	}
}

/* a key or PTT */
static void flat_key(void)
{
	if (s_flat_s >= FLAT_WARN_S) {
		s_flat_more = true;
		s_flat_until = gAppsUptimeMs + FLAT_MORE_MS;
		note("ON FOR 5 MIN MORE", COLOR_WARN);
	}
	s_flat_s = 0;
}

/* what an app's key or tick returned */
/* Broadcast FM in the VFO (bc_mode): tuning into 87.5-108 MHz picks WFM by itself, leaving 64-108 MHz drops it;
 * the FM receiver plays while the selected side is on WFM on the main screen or in the menus, and stops for an
 * app, a scan, a tone scan, dual watch's look at the other side or a transmission (PTT is refused on WFM by
 * RADIO_Park). It starts once the frequency has stayed BC_SETTLE_MS (starting takes about a second; then retuning
 * is quick). A start that fails is not tried again on that frequency. */
#define BC_SETTLE_MS 300u
static uint32_t s_bc_last[2];            /* each side's frequency at the last tick */
static uint32_t s_bc_fail;               /* the frequency a start failed on */
static uint32_t s_bc_freq;               /* where the FM receiver is tuned */
static uint8_t  s_bc_vol;
static uint16_t s_bc_wait;

static void bc_tick(void)
{
	bool want;

	if (!APP_FM_ENABLE)
		return;
	if (!s_peek) {
		uint32_t f = gVfo.freq, was = s_bc_last[s_active];
		bool auto_now = f >= BCAST_AUTO_MIN && f <= BCAST_MAX, auto_was = was >= BCAST_AUTO_MIN && was <= BCAST_MAX;
		if (f < BCAST_MIN || f > BCAST_MAX)
			gVfo.wfm = false;            /* tuned away: the BK4819 again, on W or N as before */
		else if (auto_now && !auto_was && !CRASH_Safe())
			gVfo.wfm = true;             /* into the broadcast band: WFM (not on a safe start) */
		if (f != was)
			s_bc_wait = 0;
		s_bc_last[s_active] = f;
	}
	want = bc_mode(&gVfo) && !s_peek && s_screen != SCREEN_APP && !SCAN_Active() && !s_tscan && !RADIO_TransferParked()
	       && RADIO_State() != RADIO_TX && gVfo.freq != s_bc_fail;
	if (!want) {
		if (BCAST_On())
			BCAST_Stop();
		if (!bc_mode(&gVfo))
			s_bc_fail = 0;
		s_bc_wait = 0;
		return;
	}
	if (!BCAST_On()) {
		if ((s_bc_wait = (uint16_t)(s_bc_wait + APP_TICK_MS)) < BC_SETTLE_MS)
			return;
		s_bc_wait = 0;
		find_free(0);
		dw_end();
		RADIO_Monitor(false);
		if (!BCAST_Start(gVfo.freq, RADIO_RxVolume())) {
			s_bc_fail = gVfo.freq;
			note("FM RECEIVER FAILED", COLOR_TX);
			return;
		}
		s_bc_freq = gVfo.freq;
		s_bc_vol = gVfo.volume;
		s_redraw = true;                 /* the start took about a second */
	}
	bool retuned = gVfo.freq != s_bc_freq;
	if (retuned) {
		s_bc_freq = gVfo.freq;
		BCAST_Tune(s_bc_freq);
	}
	if (retuned || gVfo.volume != s_bc_vol) {
		s_bc_vol = gVfo.volume;
		BCAST_Volume(RADIO_RxVolume());
	}
	BCAST_Tick();
}

/* Receive priority (ENABLE_RX_PRIORITY): a call on the selected side (or, with dual watch on, the other one) while an
 * app is open takes over the app's top bar, and the app stays open (Sean, 2026-11-29; before, the main screen came up).
 * An app that leaves the receiver on gVfo: the squelch opening (RADIO_RX_OPEN, tone included) is enough, and it goes on
 * underneath. An app that has the receiver (spectrum, FM: RADIO_Probe*): once a second and side a few ms there
 * (RADIO_ProbePeek), two hits in a row. FM RADIO uses both receivers: the VFO takes over the display and audio
 * during a call, and the FM app resumes CALL_MS after it.
 * Programming over the cable is never interrupted (a CHIRP session runs inside PROGRAM_Poll); neither is
 * transmitting. */
#ifndef RX_PRIORITY
#define RX_PRIORITY 1
#endif

/* which app is open; a build without that app: never */
#define IS_METER signal_meter(s_app)
#define IS_APRS (s_app && s_app == MODULES_Find(MOD_APRS))
#define IS_SUBGHZ (s_app && s_app == MODULES_Find(MOD_SUBGHZ))
#define IS_FCOPY (s_app && s_app == MODULES_Find(MOD_FCOPY))
#define IS_TEXT (s_app && s_app == MODULES_Find(MOD_TEXT))
/* people's own (USER_APP_RX): an app with busy(), but for FIND HUB, whose it is another thing */
#define IS_OWN_RX (s_app && s_app->busy && s_app != MODULES_Find(MOD_FINDHUB))
#define IS_BTCHIRP (s_app && s_app == MODULES_Find(MOD_BTCHIRP))
/* The callers already have an open app. */
static __attribute__((noinline)) bool fm_app(void) { return APP_FM_ENABLE && s_app == MODULES_Find(MOD_FMRADIO); }

/* an app with the selected side (APP_RF, SIGNAL METER) or the receiver on its own frequency (APRS, SUB-GHZ, FREQ
 * COPY) or the selected side's modem (TEXT): what it hears is its own business, so it is left open */
static bool hears(void) { return s_app == &APP_UPDATE || IS_RF_APP || IS_METER || IS_APRS || IS_SUBGHZ || IS_FCOPY || IS_TEXT || IS_OWN_RX; }

/* the receiver is free for the duty cycle: no app plays or records with it */
static bool sleep_rx_free(void)
{
	if (BCAST_On())
		return false;
	if (s_screen != SCREEN_APP || !s_app || s_paused)
		return true;
	return !(hears() && !IS_METER) && !IS_BTCHIRP && !RADIO_ProbeListening() && !fm_app();
}

/* dual watch in the open app: not in one that has the receiver or its own frequency, nor the signal meter (the level
 * would jump), nor while BT CHIRP reads the settings. APP_RF: after 5 s without a signal, so a message isn't cut. */
static bool dw_in_app(void)
{
	static uint16_t quiet_ms;

	if (!s_app || RADIO_Probing() || RADIO_State() == RADIO_TX)
		return false;
	if (IS_BTCHIRP)
		return false;
	if (IS_RF_APP) {                     /* dual watch after 5 s with nothing heard, sent or busy */
		if (s_peek)
			return true;
		if (RADIO_Carrier() || RADIO_CwActive() || (s_app->busy && s_app->busy()))
			quiet_ms = 0;
		else if (quiet_ms < 5000u)
			quiet_ms = (uint16_t)(quiet_ms + APP_TICK_MS);
		return quiet_ms >= 5000u;
	}
	return !hears();
}

#if APP_FM_ENABLE
/* the BK4819 listens to the selected side while FM RADIO plays; with dual watch to both by turns, staying where a signal is
 * looked at (a tone takes a moment) */
static __attribute__((noinline)) bool fm_watch(void)
{
	static uint8_t at, ms10;
	const Vfo_t *o = &s_side[s_active ^ 1u].vfo;
	bool dw = dual_watch();

	if (!dw)
		at = 0;
	if (dw && ++ms10 >= (RADIO_ProbeWatchBusy() ? 60u : 15u)) {
		ms10 = 0;
		at ^= 1u;
	}
	if (bc_mode(at ? o : &gVfo))         /* broadcast FM: not the BK4819's */
		return false;
	if (!at)
		return RADIO_ProbeWatch();
	side_save();
	gVfo = *o;
	if (!RADIO_ProbeWatch()) {
		gVfo = s_side[s_active].vfo;
		return false;
	}
	gVfo.volume = s_side[s_active].vfo.volume;
	s_peek = s_peek_held = true;
	DW_HoldOther();
	return true;
}
#endif

static bool incoming(void)
{
	static uint16_t ms;
	static uint8_t  hits[2];
	static bool     other;
	uint8_t i;
	bool dw = dual_watch(), hit;
	const Vfo_t *o = &s_side[s_active ^ 1u].vfo;

	if (!RX_PRIORITY || RADIO_State() == RADIO_TX || s_ptt_here || (hears() && !s_peek_held)) {
		hits[0] = hits[1] = 0;
		return false;
	}
#if APP_FM_ENABLE
	if (fm_app())
		return fm_watch();
#endif
	if ((ms = (uint16_t)(ms + APP_TICK_MS)) < (dw ? 500u : 1000u))
		return false;
	ms = 0;
	other = dw && !other;
	i = other;
	if (bc_mode(other ? o : &gVfo))      /* broadcast FM: not the BK4819's */
		return false;
	if (other) {
		Vfo_t keep = gVfo;
		side_save();
		gVfo = *o;
		hit = RADIO_ProbePeek();
		gVfo = keep;
	} else
		hit = RADIO_ProbePeek();
	hits[i] = hit ? (uint8_t)(hits[i] + 1u) : 0;
	if (hits[i] < 2u)
		return false;
	hits[0] = hits[1] = 0;
	return true;
}

static bool in_app(void) { return s_app && (s_screen == SCREEN_APP || s_screen == SCREEN_HELP); }

/* no ticks and keys for the app: it was left for a call, the call is on the other side and the app listens to the
 * receiver itself (APP_RF), or the call is being answered */
static bool app_frozen(void) { return s_paused || s_ptt_call || (IS_RF_APP && s_peek_held); }

/* the games and the like: their keys have nothing to do with the sides, so a call on the other one goes on, and so does
 * looking there (in a game keys come faster than DW_ACTIVE_MS: it never got to look) */
static bool key_keeps_call(KEY_Code_t k)
{
	static const uint8_t IDS[] = { MOD_SNAKE, MOD_TIMER, MOD_HAMREF };

	if (signal_holds_other())
		return true;                    /* zoom and averaging keep listening to the measured side */
	if (s_screen == SCREEN_MAIN && s_peek) {
		if (k == KEY_EQUALS)            /* its action will be chosen by eq_tick */
			return signal_action(s_key_act[K_EQ]) || signal_action(s_key_act[K_EQ2]) || signal_action(s_key_act[K_EQHOLD]);
		if (k == KEY_STAR && !s_fkey)
			return !s_entry_len && signal_action(s_key_act[K_STAR]);
		if (k == KEY_ACT_LAMP)
			return !s_entry_len && signal_action(s_key_act[K_LAMP]);
		unsigned slot = held_button_slot(KEY_BASE(k));
		return KEY_IS_LONG(k) && !s_entry_len && !s_tscan && !SCAN_Active() &&
		       (KEY_BASE(k) == KEY_4 || (slot < K_COUNT && signal_action(s_key_act[slot])));
	}
	if (s_screen != SCREEN_APP || !s_app || KEY_BASE(k) == KEY_ACT_EXIT)
		return false;
	for (unsigned i = 0; i < sizeof IDS; i++)
		if (s_app == MODULES_Find(IDS[i]))
			return true;
	{
		const ModHead_t *h = MODULES_HeadOf(s_app);
		return h && (h->flags & MOD_F_QUIET);
	}
}

/* the top bar: side and name or frequency, and the strength */
static void call_show(void)
{
	UiStatus_t *u = &gUiStatus;
	const Side_t *o = &s_side[s_active ^ 1u];
	bool mr = s_peek ? o->mr : s_mr;
	const char *n = s_peek ? o->name : s_ch_name;
	char b[12], *p = u->call;

	*p++ = (char)('A' + (s_active ^ (s_peek ? 1u : 0u)));
	*p++ = ':';
	*p++ = ' ';
	if (!(mr && n[0])) {
		int k = 8;
		n = UI_FormatFreq(b, gVfo.freq);
		while (*n == ' ')
			n++;
		while (k > 6 && b[k] == '0')     /* 462.5625, 146.520 */
			b[k--] = 0;
	}
	copy_text(p, n, (unsigned)(u->call + sizeof u->call - p));
}

static void call_tick(bool ptt)
{
	UiStatus_t *u = &gUiStatus;
	bool tx = RADIO_State() == RADIO_TX;

	if (s_ptt_call && !ptt && !tx && !s_tx_swapped && !s_tail_ms && !s_eot)
		s_ptt_call = false;
	if (!RX_PRIORITY || !in_app() || signal_holds_other()) {
		s_call_ms = 0;
		s_paused = s_ptt_call = false;
		u->call[0] = 0;
		return;
	}
	if (s_ptt_call && tx) {
		s_call_ms = CALL_MS;
		call_show();
		u->call_tx = true;
		u->call_bars = UI_CALL_BARS;
	} else if (!tx && !RADIO_Probing() && RADIO_State() == RADIO_RX_OPEN && gVfo.squelch && !RADIO_MonitorOn()
	           && !(hears() && !s_peek_held)) {
		s_call_ms = CALL_MS;
		call_show();
		u->call_tx = false;
		u->call_bars = RADIO_Carrier() ? meter_bars(rssi_dbm(RADIO_Rssi())) : 0;
		s_pause_ms = 0;
	} else if (s_call_ms) {
		u->call_tx = false;
		u->call_bars = 0;
		if (!s_ptt_call)
			s_call_ms = s_call_ms > APP_TICK_MS ? (uint16_t)(s_call_ms - APP_TICK_MS) : 0;
	}
	if (!s_call_ms)
		u->call[0] = 0;
	if (!s_paused || s_asleep)           /* left for a call, or for the sleep (sleep_enter) */
		return;
	if (ptt || RADIO_State() != RADIO_RX || s_peek_held || s_tx_swapped || s_tail_ms || s_eot || s_screen != SCREEN_APP) {
		s_pause_ms = 0;                  /* still talking, or answering */
		return;
	}
	if ((s_pause_ms = (uint16_t)(s_pause_ms + APP_TICK_MS)) < CALL_MS)
		return;
	s_paused = false;
	dw_end();
	BCAST_Stop();
	app_ports_open(s_app);
	if (fm_app())
		s_app->key(KEY_FM_RESUME);
	s_app->enter();
	s_redraw = true;
}

static void find_tick(void)
{
#ifdef MOD_FINDHUB                       /* FIND HUB is an app of the apps repo since 2026-12-03 */
	const AppDef_t *f = BT_LE_ENABLE ? MODULES_Find(MOD_FINDHUB) : 0;
#else
	const AppDef_t *f = 0;
#endif

	if (!f || s_app == f || s_app == &APP_UPDATE || UPD_Busy())   /* it may be written just now (app_open ended it) */
		return;
	if (BCAST_On() || hears() || bt_app(s_app))
		f->leave();
	else
		f->busy();
}

static void app_result(AppsResult_t r)
{
	if (r == APPS_RELOAD) {              /* BT CHIRP wrote new channels and settings: as after a cable upload */
		start_from_stock();
		return;
	}
	if (r != APPS_STAY) {
		const AppDef_t *next;
		app_close(r);
		if ((next = TASKS_Chosen()) != 0 || (next = LAUNCH_Next()) != 0)   /* TASK MANAGER, or the app asked for one */
			app_open(next);
	}
}

bool APP_QuietTransfer(void)
{
	RADIO_TransferPark(true);
	if (!RADIO_TransferParked())
		return false;
	BCAST_Stop();
	return true;
}

void APP_WakeForTransfer(void)
{
	sleep_tick(true);
	if (!ST7735S_BacklightRequested())
		s_light_on = false;
	light_wake();
}

static void transfer_quiet_tick(void)
{
	if (UPD_Quiet() || (MON_ENABLE && REMSET_Writing()))
		(void)APP_QuietTransfer();
	else
		RADIO_TransferPark(false);
}

void APP_Tick(void)
{
	KEY_Code_t k;
	bool ptt;

	SYSTEM_WatchdogClear();
	if (RF_SessionActive())
		gSystemRest = false;              /* the real-time session keeps the 2 ms loop; never rest */
	if (UPD_WantsScreen() && RADIO_State() != RADIO_TX) {   /* the PC has an update: ask (app/updater.h) */
		if (s_app && s_app != &APP_UPDATE)
			app_close(APPS_EXIT);
		if (s_app != &APP_UPDATE) {
			app_open(&APP_UPDATE);
			s_app_from = SCREEN_MAIN;
			APP_WakeForTransfer();
		}
	}
#if BT_LE_ENABLE
	if (!RF_SessionActive() || RF_ServiceDue(RF_SERVICE_BT))
		BTLE_Tick();                     /* the Bluetooth controller, while an app has it on (10 ms while in a session) */
#endif
#if INPUT_ENABLE
	/* A guarded RF app that owns both paddle inputs has the accessory to itself. */
	bool pause_cable = INPUT_Claimed(INPUT_PTT) && s_app && MODULES_RfAllowed(s_app)
	                   && !UPD_Busy() && !REMSET_Busy();
#else
	const bool pause_cable = false;
#endif
	if (PROGRAM_ENABLE)
		PROGRAM_PauseCable(pause_cable);

	if (PROGRAM_ENABLE && s_xf_ok && RADIO_State() != RADIO_TX && !s_asc.replying
	    && (!RF_SessionActive() || RF_ServiceDue(RF_SERVICE_SERIAL))) {
#if MON_ENABLE
		int p = PROGRAM_IDLE;
#if PROGRAM_BT
		if (gMonBt && !s_app && !UPD_Busy() && !REMSET_Busy())
			p = PROGRAM_PollBt();        /* programming on the remote's link (MON_BtReceive); a BT app polls its own */
#endif
		if (p == PROGRAM_IDLE && !pause_cable) {
			uint8_t mb[32];
			int mn = UART_Receive(mb, sizeof mb, 0);
			if (mn > 0) {
				s_cable_ms = gAppsUptimeMs;
				s_cable_used = true;
			}
			MON_Feed(mb, mn);           /* monitor commands first, then CHIRP sees the same bytes */
			for (int more = 0; (UPD_Busy() || REMSET_Busy()) && mn > 0 && more < 64; more++) {
				mn = UART_Receive(mb, sizeof mb, 0);
				MON_Feed(mb, mn);
			}
			p = UPD_Busy() || REMSET_Busy() ? PROGRAM_IDLE : PROGRAM_PollBytes(mb, mn);
		}
		if (UPD_Busy() || REMSET_Busy() || p != PROGRAM_IDLE) {
			SERIAL_LinkTaken();          /* an update, a picture or a session (Bluetooth too) has the link (app/serial.c) */
			IO_LinkTaken();              /* and the app's pin, stream and fast clock go with it (app/io.c) */
			RF_LinkTaken();              /* and the radio (app/rf.c) */
		}
#else
		int p = PROGRAM_Poll();          /* a whole CHIRP session runs inside this call */
#endif
		if (p == PROGRAM_IDLE)
			MON_PUMP();
		if (p == PROGRAM_DONE_WRITTEN)
			start_from_stock();          /* new channels and settings */
		if (p != PROGRAM_IDLE) {
			transfer_quiet_tick();
			light_wake();
			if (s_paused) {              /* left for a call already */
				s_app = 0;
				s_paused = false;
			}
			go(SCREEN_MAIN);
			return;
		}
	}

	transfer_quiet_tick();
	bool transfer = RADIO_TransferParked();
	uint16_t file_done = 0, file_total = 0;
	uint8_t file_phase = MON_ENABLE && RADIO_State() != RADIO_TX &&
	                     !UPD_WantsScreen() && s_app != &APP_UPDATE ?
	                     REMSET_Progress(&file_done, &file_total) : REMSET_NO_FILE;
	if (file_phase)
		APP_WakeForTransfer();

	/* power switch: PB11 high = off (stock sub_01E4C978); act after 0.2 s */
	if (POWER_SWITCH_OFF()) {             /* the FM transmitter drives PB11: read it as an input for a moment */
		if ((s_off_ticks = (uint16_t)(s_off_ticks + APP_TICK_MS)) >= 200u) {
			RADIO_EndTx();
			multiwatch_reply_end(false);
			if (s_app) {                 /* its leave puts back what it changed (the APRS app's VFO) */
				const AppDef_t *a = s_app;
				s_app = 0;
				app_leave(a);
			}
#if SETTINGS_ENABLE_SAVE
			if (s_save_due || s_fm_wait) {   /* a change not saved yet (key still held): save it now */
				dw_end();
				save_now();
			}
#endif
			IO_Amp(0xFF, false);
			CRASH_CleanOff();            /* switched off: not a crash */
			BOARD_PowerOff();
		}
	} else
		s_off_ticks = 0;

	/* PTT; PTT-A transmits on side A and PTT-B on side B (see below). Neither counts until both have read released for
	 * PTT_ARM_MS since power-on: on a radio (2026-11-24) the radio switched to B and keyed 1-3 short blips at every
	 * start-up, so PTT-B (PA12) reads low for a while as the board powers up. A PTT held at power-on is ignored
	 * until it is let go. */
	bool raw_a = KEYBOARD_IsPttPressed(), raw_b = KEYBOARD_IsPtt2Pressed();
#if INPUT_ENABLE
	/* A paddle app debounces for itself. The 40/150 ms voice filter can miss taps and hide release gaps. */
	bool paddle = PTT_PADDLE;
	uint32_t raw_ptt = INPUT_PttMask(raw_a, raw_b);
#else
	const bool paddle = false;
#endif
	bool ptt_a = ptt_debounced(raw_a && !paddle, 0), ptt_b = ptt_debounced(raw_b && !paddle, 1);
#if INPUT_ENABLE
	s_ptt_filtered = INPUT_PttMask(ptt_a, ptt_b);
#endif
	if (!s_ptt_armed) {
		if (raw_a || raw_b)
			s_ptt_arm_ms = 0;
		else if ((s_ptt_arm_ms += APP_TICK_MS) >= PTT_ARM_MS)
			s_ptt_armed = true;
		ptt_a = ptt_b = false;
	}
	/* LOCK PTT on and the keys locked: PTT does nothing (said once a press) */
	bool ptt_locked = PTT_LOCKED;
	if (ptt_locked) {
		static bool said;
		if ((ptt_a || ptt_b) && !said)
			note("LOCKED: HOLD *", COLOR_WARN);
		said = ptt_a || ptt_b;
		ptt_a = ptt_b = false;
	}
	bool mw_a_press = mw_on_a() && s_ptt_armed && raw_a && !paddle && !ptt_locked;
#if INPUT_ENABLE
	uint32_t app_ptt = INPUT_PttShown(raw_ptt, INPUT_PttMask(ptt_a, ptt_b), paddle, s_ptt_armed, ptt_locked);
	/* An app that claimed one reads it through the feature's down() and edges() instead: it does not key the radio,
	 * leave the app or answer a call, and one held since the app left (INPUT_Reset) is not the radio's until it has been
	 * let go. */
	ptt_a = ptt_a && !INPUT_Taken(INPUT_BIT(INPUT_PTT_A));
	mw_a_press = mw_a_press && !INPUT_Taken(INPUT_BIT(INPUT_PTT_A));
	ptt_b = ptt_b && !INPUT_Taken(INPUT_BIT(INPUT_PTT_B));
#endif
	Vfo_t reply;
	bool reply_b = false;
	bool mw_tx_b = s_asc.replying || (mw_on_a() && s_active && RADIO_State() == RADIO_TX &&
	                                  (s_ptt_down || s_tail_ms || s_eot));
	bool other_only = s_ptt_owner_b ? ptt_a && !ptt_b : ptt_b && !ptt_a;
	if ((transfer && (ptt_a || ptt_b)) || (s_ptt_down && other_only) || (mw_tx_b && ptt_a && (ptt_b || raw_b)))
		s_ptt_interlock = true;           /* release both before a different PTT can take over */
	if (s_ptt_interlock) {
		s_ptt_interlock = ptt_a || ptt_b;
		ptt_a = ptt_b = false;
	}
	bool mw_a_handoff = ptt_a && mw_tx_b;         /* B was released, but its tail or end code may still be on air */
	bool mw_reply_screen = (s_screen == SCREEN_MAIN && !s_active) || (s_screen == SCREEN_APP && signal_holds_other());
	if (!ptt_b)
		s_asc.ptt_b_blocked = false;
	else if (mw_on_a() && (mw_reply_screen || s_screen == SCREEN_SCAN_LIST ||
	         (s_screen == SCREEN_HELP && (s_help.from == SCREEN_MAIN || s_help.from == SCREEN_SCAN_LIST)))) {
		const char *why = "MW: NO REPLY CH";
		reply_b = !ptt_a && s_asc.replying;
		if (!ptt_a && !reply_b && !s_ptt_down && !s_asc.ptt_b_blocked && mw_reply_screen) {
			why = mw_ptt_b_vfo(&reply);
			reply_b = !why;
		}
		if (!reply_b) {
			if (!ptt_a && !s_asc.ptt_b_blocked)
				note(why, COLOR_WARN);
			s_asc.ptt_b_blocked = true;
			ptt_b = false;
		}
	}
	ptt = ptt_a || ptt_b;
	if (ptt && s_screen == SCREEN_APP && s_app && s_call_ms && !s_ptt_down && !RADIO_Probing())
		s_ptt_call = true;               /* answering a call shown on the app's bar: each PTT its side, the app stays */
	if (s_ptt_call)
		;
	else if (ptt && s_screen == SCREEN_APP && s_app && s_app->ptt_stays)
		s_ptt_here = !signal_holds_other();  /* on a borrowed receiver the two PTT buttons keep their own sides */
	else if (ptt && s_screen == SCREEN_APP) { /* PTT leaves an app (the spectrum has the receiver) */
		const AppDef_t *a = s_app;
		bool tunes = a && a->ptt_tunes && !s_paused;
		s_app = 0;
		app_leave(a);
		if (tunes) {
			/* the spectrum: transmit where it is tuned, on the selected side, whichever PTT (Sean, 2026-11-24) */
			if (gAppsTune && gAppsTune != gVfo.freq) {
				s_mr = false;
				s_ch = -1;
				gVfo.tx_freq = 0;
				gVfo.rx_only = false;
				vfo_retune(gAppsTune);
				RADIO_Apply();
			}
			s_ptt_here = true;
		}
		go(SCREEN_MAIN);
	}
	uint8_t want = s_ptt_here ? s_active : ptt_a ? 0u : 1u;
	uint8_t tuned = s_active ^ (s_peek || s_asc.replying);
	bool target_mr = s_peek || want != tuned ? s_side[want].mr : s_mr;
	/* Restoring the active VFO below closes the squelch. Check the VFO already being heard first. */
	bool heard_busy = ptt && !s_ptt_down && !reply_b &&
	                  (tuned == want || s_side[want].vfo.freq == gVfo.freq) && tx_busy_locked(target_mr);
	if (ptt) {
		dw_end();
		tscan_stop();
	}
	if (mw_a_handoff || (ptt && !s_ptt_down && (s_tail_ms || s_eot))) {
		s_tail_ms = 0;
		s_eot = false;
		DTMFSEQ_Stop();
		RADIO_EndTx();
		if (mw_a_handoff) {
			multiwatch_reply_end(false);     /* restore A before checking whether it can transmit */
			s_ptt_down = false;
		}
	}
	if (ptt && !s_ptt_down) {
		/* each PTT transmits on its own side (A wins if both), without changing the selection: the other side is
		 * swapped in for the transmission and swapped back when it ends (s_tx_swapped). Only A/B changes the
		 * selected side (Sean, 2026-11-24: PTT-B used to make B the selected side, and PTT-A sent on B then). */
		s_ptt_owner_b = ptt_b && !ptt_a;
		if (reply_b) {
			if (!s_asc.replying) {
				side_save();
				s_asc.resume_ms = 0;     /* armed only once the radio actually transmits */
				gVfo = reply;
				s_asc.replying = true;
				RADIO_Apply();
			}
		} else if (s_active != want) {
			side_switch();
			s_tx_swapped = !s_tx_swapped;
		}
		light_wake();
		gTotTx.tot_hit = false;
		bool busy_lock = heard_busy || (!reply_b && tx_busy_locked(s_mr));
		gTotTx.tx_why = UPD_Busy() ? "NO TX: UPDATING" : busy_lock ? "NO TX: BUSY"
		                         : tx_batt_locked() ? "NO TX: BATTERY LOW" : RADIO_TxRefusal();
		gTotTx.tx_refused = gTotTx.tx_why || !RADIO_StartTx();
		if (!gTotTx.tx_refused && gSq3a.mic_compress)
			RADIO_CompressVoice();
		if (gTotTx.tx_refused)
			RADIO_Beep(400, 150);
		else {
			ptt_id_start(1);
			if (DEBUG_ON)                    /* what keyed it (Sean, 2026-11-27: TX on EXIT and on blowing into the mic) */
				note(ptt_a && ptt_b ? "TX BY PTT-A+B" : ptt_a ? "TX BY PTT-A" : "TX BY PTT-B", COLOR_WARN);
		}
	} else if (!ptt && s_ptt_down) {
		if (RADIO_State() == RADIO_TX) {
			DTMFSEQ_Stop();                /* an up code still going is cut short */
			RADIO_TxToneOff();
			s_eot = ptt_id_start(2);
			if (!s_eot)
				tx_release();
		}
		gTotTx.tx_refused = gTotTx.tot_hit = false;
	}
	s_ptt_down = ptt;
	if (!ptt)
		s_ptt_here = false;

	if (RADIO_State() != RADIO_TX) {
		DTMFSEQ_Stop();
		s_eot = false;
	} else
		ptt_id_tick();
	if (s_tail_ms && (s_tail_ms = s_tail_ms > APP_TICK_MS ? (uint16_t)(s_tail_ms - APP_TICK_MS) : 0) == 0) {
		RADIO_EndTx();
		/* stock 0x01E4FF94: setting 0x15 x 100 ms with the receive audio held off */
		RADIO_MuteRx((uint16_t)((gStock.raw[SET_RPT_CLEAR] < 30 ? gStock.raw[SET_RPT_CLEAR] : 30) * 100u));
	}
	if (!ptt && !s_tail_ms && !s_eot && RADIO_State() != RADIO_TX)
		multiwatch_reply_end(true);
	if (s_tx_swapped && !ptt && !s_tail_ms && !s_eot && RADIO_State() != RADIO_TX) {
		side_switch();                     /* the transmission on the other side is over: back to the selected one */
		s_tx_swapped = false;
		if (dual_watch() && (s_screen == SCREEN_MAIN || s_ptt_call || IS_METER)) {
			/* The reply comes there: listen a moment more. */
			dw_begin();
			s_peek_held = true;
			DW_HoldOther();
		}
	}
	{
		/* radio.c counts in 10 ms steps (beep length, squelch open / close, tone checks): one step each 10 ms of real
		 * time, however often this tick runs (Sean, 2026-11-27: at 2 ms ticks the beeps ran 5x long) */
		static uint16_t radio_ms;
		radio_ms = (uint16_t)(radio_ms + APP_TICK_MS);
		while (radio_ms >= 10u) {
			radio_ms = (uint16_t)(radio_ms - 10u);
			gRadioAmFix = s_am_fix && !s_app;   /* not under an app: some read the level */
			RADIO_Tick();
		}
	}
	AUDIO_Tick(!s_app && !gAppMode);     /* the wire's sound to the phone on the main screen (app/audiolink.h) */
	gAppsUptimeMs += APP_TICK_MS;
	if (s_mw_timed_count && mw_expire_skips()) {
		s_asc.map_ready = false;           /* even a list with no eligible channels can resume */
		if (s_screen == SCREEN_SCAN_LIST && mw_on_a()) {
			scan_list_map();
			s_redraw = true;
		}
	}
	CRASH_Tick(gAppsUptimeMs);
#if APP_FM_ENABLE
	FMRX_BeepTick(APP_TICK_MS);          /* keeps the beep's samples coming; the DAC off after 3 s quiet */
#endif
	{
		static RadioState_t last;
		RadioState_t st = RADIO_State();
		bool receiving = BCAST_On() || (st == RADIO_RX_OPEN &&
		                 ((gVfo.squelch && !RADIO_MonitorOn()) || RADIO_Carrier()));
		BATTERY_StatsTick(gAppsUptimeMs, APP_TICK_MS,
		                  st == RADIO_TX ? BATTERY_USE_TX : receiving ? BATTERY_USE_RX : BATTERY_USE_IDLE);
		if (st != last)
			s_trx_ms = 0;
		else if (st != RADIO_RX && s_trx_ms < 0xFFFF0000u)
			s_trx_ms += APP_TICK_MS;
		last = st;
	}
	TOT_AppTick(&s_tx_ms, &s_tot_left_s, RADIO_State() == RADIO_TX, gStock.raw[SET_TOT], APP_TICK_MS);
	/* What is keyed because an app asked for it: not while PTT is held (voice, even under a ptt_stays app) and not
	 * through the tail or the PTT-ID code after it. That is what the ceiling counts, so the radio's own
	 * transmissions keep the TX TIMEOUT rule and nothing else (app/apptx.c). */
	bool app_tx = (s_app != 0 || s_bg != 0) && !s_ptt_down && !s_tail_ms && !s_eot;
	if (APPTX_Tick(APP_TICK_MS, app_tx, gStock.raw[SET_TOT]))
		TOT_Notify();
	APPTX_Guard();                       /* the PA off behind a transmission that ended without RADIO_EndTx */
	RF_Tick();                           /* the app RF deadline, and the core taking the radio (app/rf.c) */
	tscan_tick();
	if (s_entry_len && !s_mr && s_entry_len >= (s_entry_dot ? s_entry_dot : 3) + 3 && gAppsUptimeMs - s_entry_t >= 1500u)
		entry_finish();                  /* "146520" and a pause, as before; more decimals keep it open */
	if (!s_asc.replying) {
		heard_tick();
		dtmf_tick();
		cw_tick();
	}
#if RADIO_ENABLE_TX
	/* VOX (stock setting 0x3A), not while PTT is held, scanning or in a menu, nor before PTT is armed at start-up */
	if (gStock.raw[0x3A] == 1u && s_ptt_armed && !ptt && !SCAN_Active() && !mw_on_a() && !s_tscan && s_screen == SCREEN_MAIN) {
		uint16_t a = ADC_Read(ADC_CH_PA1, 1);
		VoxAction_t v = VOX_Tick(a == 0xFFFFu ? 0 : (uint8_t)(a >> 2), gStock.raw[0x02], gStock.raw[0x20],
		                         RADIO_State() == RADIO_TX, APP_TICK_MS);
		if (v == VOX_START && !UPD_Busy() && !tx_busy_locked(s_mr) && !tx_batt_locked()) {
			dw_end();
			if (RADIO_StartTx() && gSq3a.mic_compress)
				RADIO_CompressVoice();
			if (DEBUG_ON)
				note("TX BY VOX", COLOR_WARN);
		} else if (v == VOX_STOP)
			RADIO_EndTx();
	}
#endif
	BT_Quiet(RADIO_State() == RADIO_TX);   /* the Bluetooth chip's advertising is heard in the transmitted audio */
	/* the microphone meter, after the MIC GAIN: the BK4819's voice amplitude (REG_64, which the UV-K5
	 * firmware also reads for its transmit bar), on a log scale: 6 dB a segment from 8, a quarter segment a step, kept at
	 * its peak and let fall by a step a tick. Not measured on a radio: the scale is a guess. */
	if (s_mic_on && RADIO_State() == RADIO_TX && s_screen == SCREEN_MAIN) {
		uint16_t a = BK4819_GetVoiceLevel();
		uint8_t m = 0;

		if (a >= 8u) {
			unsigned b = 4;                      /* the bit length of a, from 4 */

			while (b < 15u && (a >> b))
				b++;
			m = (uint8_t)((b - 3u) * 4u + ((a >> (b - 3u)) & 3u));   /* 8..15 = 4..7 */
		}
		s_mic = m > s_mic ? m : (uint8_t)(s_mic ? s_mic - 1u : 0u);
	} else
		s_mic = 0;
	bc_tick();
	/* shown on the main screen: paused by a key entry, a scan, a signal, the 2 s after one... (battery save looks at both
	 * sides in turn by itself) */
		s_dw_runs = dual_watch() && !transfer && !RADIO_OverlayOn() && !(ptt || RADIO_MonitorOn() || s_tscan || SCAN_Active() || s_entry_len || s_mode[s_active]
	            || RADIO_State() == RADIO_TX || s_tail_ms || s_peek_held || DW_Waiting() || (!s_peek && RADIO_Carrier())
	            || cw_shown() || bc_mode(&gVfo) || bc_mode(&s_side[s_active ^ 1u].vfo));
	if (mw_on_a()) {
		if (!signal_holds_other())
			active_scan_tick(s_active || s_screen != SCREEN_MAIN || s_app || s_duty_on || RADIO_OverlayOn()
			                 || mw_a_press || ptt || s_tail_ms || s_eot || transfer || RADIO_MonitorOn()
			                 || RADIO_State() == RADIO_TX || SCAN_Active() || s_tscan || s_entry_len || s_mode[0]
			                 || cw_shown() || bc_mode(&gVfo));
	} else if (!s_duty_on && !RADIO_OverlayOn() && !transfer && !signal_holds_other())
		dw_tick(ptt || RADIO_MonitorOn() || s_tscan || SCAN_Active() || s_entry_len || s_mode[s_active]   /* a mode keeps its side */
		        || !(s_screen == SCREEN_MAIN || (s_screen == SCREEN_APP && dw_in_app()))
		        || (DW_ManualActive() && (s_key_held != KEY_INVALID || s_tail_ms || s_eot))
		        || RADIO_State() == RADIO_TX || (s_screen == SCREEN_MAIN && cw_shown()) || bc_mode(&gVfo) || bc_mode(&s_side[s_active ^ 1u].vfo));
	if (RADIO_State() == RADIO_RX_OPEN)
		light_wake();
	else
		light_tick();
	if (UPD_KeepsLight())
		light_wake();
	if (ptt)
		SCAN_Stop();
	else if (!transfer && !RADIO_OverlayOn() && SCAN_Active() && s_sweep)
		scan_hop();
	else if (!transfer && !RADIO_OverlayOn() && SCAN_Active() && !SCAN_Holding() && RADIO_State() == RADIO_RX && gVfo.rx_tone && s_scan_wait < 400u
	         && RADIO_Carrier())
		s_scan_wait = (uint16_t)(s_scan_wait + APP_TICK_MS);   /* a carrier: time for its tone to be heard */
	else if (!transfer && !RADIO_OverlayOn() && (SCAN_SetTick(APP_TICK_MS), SCAN_Tick(scan_open())) == SCAN_HOP)
		scan_hop();
	if (!SCAN_Active())
		sweep_end();

	/* battery about once a second, never while transmitting (the voltage sags) */
	if (RADIO_State() == RADIO_TX) {
		BATTERY_Sagged();
		s_flat_s = 0;
	}
	if ((s_batt_ticks = (uint16_t)(s_batt_ticks + APP_TICK_MS)) >= 1000u && RADIO_State() != RADIO_TX &&
	    !(s_awake_outputs & (PULSE_GREEN | PULSE_RED | PULSE_LIGHT))) {
		/* A reading holds the receive wire's sampling for about 10 ms (driver/wire.h): once a second that put a hole in every
		 * decoder's audio (P25 lost frames, 2026-12-11). While the wire is in use, read about every 10 s, the last value between. */
		bool held_reading = WIRE_On() && gAppsUptimeMs % 10000u >= 1500u && BATTERY_Raw();
		uint32_t sum = held_reading ? (uint32_t)BATTERY_Raw() * 128u : ADC_Sum(ADC_CH_BATTERY, 32);
		s_batt_ticks = 0;
		BATTERY_Set(sum == 0xFFFFFFFFu ? 0xFFFF : (uint16_t)(sum / 32u));
		/* what draws current: while a station is heard or an app plays it changes all the time */
		bool was = BATTERY_Charging();
		bool changing_load = s_app && !same_text(s_app->name, "BATTERY");
		BATTERY_Watch(sum, s_asleep || changing_load || RADIO_State() == RADIO_RX_OPEN ? 0
		              : 1u | (uint32_t)RADIO_State() << 1 | (uint32_t)s_light_on << 5 | (uint32_t)IO_LampIsOn() << 6 | (uint32_t)SCAN_Active() << 8
		                | (uint32_t)s_screen << 9);
		if (!held_reading)
			BATTERY_StatsSample();
		if (BATTERY_Charging() && !was)
			light_wake();
		flat_tick();
	}
	{
		/* Under 5 %: show a warning at once, then every minute. The standby alarm owns the sound. */
		static uint32_t warn_ms = 60000u;
		if (BATTERY_Raw() && BATTERY_Percent() < 5 && s_flat_s < FLAT_WARN_S) {
			if ((warn_ms += APP_TICK_MS) >= 60000u && RADIO_State() != RADIO_TX && !s_asleep) {
				warn_ms = 0;
				note("BATTERY LOW", COLOR_TX);
			}
		} else
			warn_ms = 60000u;
	}

	k = key_event();
	bool key_down = s_key_held != KEY_INVALID;
	if ((k != KEY_INVALID || key_down) && (s_asleep || (!s_light_on && !ST7735S_BacklightRequested()))) {
		sleep_wake();
		s_menu_ms = s_idle_ms = 0;
		k = KEY_INVALID;
		s_wait_release = true;
	}
	if (s_wait_release)
		s_key_held = KEY_INVALID;         /* no shortcuts, tones or app input until the key is released */
#if INPUT_ENABLE
	INPUT_Tick(gAppsUptimeMs, s_key_held, app_ptt, raw_ptt | s_ptt_filtered);
	/* a key an app claimed is that app's: it is read through the feature's down() and edges() and goes no further here
	 * (EXIT cannot be claimed). s_key_held still knows it is down, and the feature has its edge. */
	if (k != KEY_INVALID && (unsigned)KEY_BASE(k) < 32u && INPUT_Taken(INPUT_BIT((unsigned)KEY_BASE(k))))
		k = KEY_INVALID;
#endif
	/* while transmitting, a held digit, * or # sends its DTMF pair (stock 0x01E5457E / 0x01E5072C) */
	if (RADIO_State() == RADIO_TX && DTMFSEQ_Busy())
		k = KEY_INVALID;                   /* keys wait while a PTT-ID is sent */
	else if (RADIO_State() == RADIO_TX) {
		/* the tone starts when the key goes down: digits on the main screen have a held job, so their key event
		 * only comes when they are let go (1.0.20: no DTMF from the keypad at all) */
		static KEY_Code_t tone_key = KEY_INVALID;
		int d = KEY_Digit(s_key_held);

		if (s_key_held == KEY_STAR)
			d = 14;
		else if (s_key_held == KEY_HASH)
			d = 15;
		else if (s_key_held == KEY_EQUALS)
			d = 19;                        /* = held: the 1750 Hz repeater tone burst (K5 feature 1.14) */
		if (d >= 0) {
			if (s_key_held != tone_key)
				RADIO_TxTone((uint8_t)d, gStock.raw[SET_DTMF_MON] & 1u);
			k = KEY_INVALID;
		} else {
			if (RADIO_TxToneOn())
				RADIO_TxToneOff();
			if (KEY_Digit(k) >= 0 || k == KEY_STAR || k == KEY_HASH || k == KEY_EQUALS)
				k = KEY_INVALID;           /* its let-go event: the tone was its job */
		}
		tone_key = d >= 0 ? s_key_held : KEY_INVALID;
	}
	if (k != KEY_INVALID || ptt)
		flat_key();
	if (k != KEY_INVALID || key_down)
		light_wake();
	/* Key lock (stock setting 0x1B, kept across power-off): * held 1 s locks and unlocks; while locked, only PTT
	 * works. Auto lock (setting 0x10): locks after KEY_AUTOLOCK_MS on the main screen with no key (our timing). */
	if (k == KEY_ACT_LOCK) {
		gStock.raw[SET_KEY_LOCK] = !gStock.raw[SET_KEY_LOCK];
		key_note(gStock.raw[SET_KEY_LOCK] ? "KEYS LOCKED" : "KEYS UNLOCKED");
		RADIO_Beep(gStock.raw[SET_KEY_LOCK] ? 800 : 1200, 60);
#if SETTINGS_ENABLE_SAVE
		save_soon();
#endif
		s_idle_ms = 0;
		k = KEY_INVALID;
	} else if (k != KEY_INVALID && gStock.raw[SET_KEY_LOCK] && !(k == KEY_ACT_LAMP && s_key_act[K_LAMP] == KA_LAMP)
	           && k != KEY_LONG(KEY_ACT_LAMP)
	           && !(s_screen == SCREEN_HELP && k == KEY_ACT_EXIT)) {
		/* the flashlight and its help still work while locked */
		if (k != KEY_STAR)
			note("LOCKED: HOLD *", COLOR_WARN);
		k = KEY_INVALID;
	}
	if (k != KEY_INVALID || ptt || s_screen != SCREEN_MAIN || s_entry_len)
		s_idle_ms = 0;
	else if (gStock.raw[SET_AUTO_LOCK] && !gStock.raw[SET_KEY_LOCK] && (s_idle_ms += APP_TICK_MS) >= KEY_AUTOLOCK_MS) {
		gStock.raw[SET_KEY_LOCK] = 1;
		note("KEYS LOCKED", COLOR_WARN);
#if SETTINGS_ENABLE_SAVE
		save_soon();
#endif
	}
	/* menu time-out (stock setting 0x21: 5-50 s in 5 s steps, then 60 s), not while a value is being edited */
	if (k != KEY_INVALID || s_screen == SCREEN_MAIN || s_screen == SCREEN_APP || s_screen == SCREEN_HELP || s_screen == SCREEN_BT_PAIR
	    || s_menu_edit || s_menu_find.open || s_menu_hidden)
		s_menu_ms = 0;
	else if ((s_menu_ms += APP_TICK_MS) >= (gStock.raw[SET_MENU_EXIT] < 10 ? 5000u * (gStock.raw[SET_MENU_EXIT] + 1u) : 60000u)) {
		s_menu_ms = 0;
		go(SCREEN_MAIN);
	}
	bool mw_arrow = active_scan_arrow(k);
	bool mw_back = k == KEY_ACT_AB && s_screen == SCREEN_MAIN && mw_on_a() && !s_active &&
	               !s_fkey && !s_entry_len && (s_asc.clock.held || (s_peek && (s_asc.carrier_b || s_asc.reply_listen)));
	bool display_key = (s_screen == SCREEN_MAIN && k == KEY_HASH) || focus_key(k);
	if (k != KEY_INVALID && !display_key) {
		DW_ManualActivity();
		if (!mw_arrow && !key_keeps_call(k))
			dw_end();                      /* keys act on the active side */
		sweep_end();                       /* and find the receiver tuned, scanning or not */
	}
	if (k != KEY_INVALID || ptt)
		s_by_signal = false;
	if (!s_bg && !s_bg_again)
		find_tick();
	mode_tick();
	bg_tick();
	if (k != KEY_INVALID || ptt)
		s_call_app = 0;
	if (!RADIO_OverlayOn() && !s_asc.replying)
		call_tick(ptt);
	if (timer_tick()) {
		sleep_wake();
		light_wake();
	}
	bool had_save_icon = s_saved_ms != 0;
	if (s_saved_ms)
		s_saved_ms = s_saved_ms > APP_TICK_MS ? (uint16_t)(s_saved_ms - APP_TICK_MS) : 0;
#if SETTINGS_ENABLE_SAVE
	bool lamp_key = k == KEY_ACT_LAMP && (s_screen != SCREEN_MAIN || s_key_act[K_LAMP] == KA_LAMP);
	if (k != KEY_INVALID && !display_key && !lamp_key && !mw_arrow && !mw_pause_key(k) &&
	    !(s_screen == SCREEN_SCAN_LIST && s_mw_edit))
		save_soon();
	if (s_fm_wait && (s_fm_wait = s_fm_wait > APP_TICK_MS ? (uint16_t)(s_fm_wait - APP_TICK_MS) : 0) == 0)
		save_soon();                     /* the FM station has settled */
	save_tick(ptt || RF_RepeaterActive() || s_tx_swapped || s_asc.replying || s_peek || s_tscan || SCAN_Active() || s_entry_len);
#endif
	if (s_note_ms)
		s_note_ms = s_note_ms > APP_TICK_MS ? s_note_ms - APP_TICK_MS : 0;
	if (s_mw_notice_ms)
		s_mw_notice_ms = s_mw_notice_ms > APP_TICK_MS ? (uint16_t)(s_mw_notice_ms - APP_TICK_MS) : 0;
	lamp_tick();
	if (k != KEY_INVALID && (k != KEY_EQUALS || s_screen == SCREEN_APP) && !ptt && !s_tx_swapped && !s_asc.replying) {
		/* = is eq_tick's on the main screen; an app gets it as a key */
		if (!display_key)
			key_feedback();
		if (k == KEY_ACT_LAMP) {
			if (s_screen == SCREEN_MENU) {
				s_fkey = false;
				key_menu(k);
			} else if (s_screen != SCREEN_MAIN)
				lamp_step();
			else if (!s_entry_len)
				key_do(K_LAMP);
		} else if (k == KEY_LONG(KEY_ACT_LAMP))
			help_open();
		else if (s_screen == SCREEN_HELP)
			key_help(k);
#if BT_ROW
		else if (s_screen == SCREEN_BT_PAIR) {
			if (k == KEY_ACT_EXIT) {
				BT_SetPairable(false);
				s_pair_result = PAIR_CLOSED;
				go(SCREEN_MENU);
			} else if (k == KEY_ACT_MENU && KEYBOARD_Poll() != KEY_INVALID)
				bt_pair_request();
		}
#endif
		else if (s_screen == SCREEN_SCAN_LIST)
			key_scan_list(KEY_BASE(k));
		else if (s_screen == SCREEN_QUICK)
			key_quick(KEY_BASE(k));
		else if (s_screen == SCREEN_WATCH)
			key_watch_picker(KEY_BASE(k));
		else if (k == KEY_HASH && !gTextActive && !(s_screen == SCREEN_APP && signal_meter(s_app)))
			s_fkey = !s_fkey;                    /* F; while typing (ui/textentry.h) # is the field's letters/numbers */
		else if (mw_back) {
			s_note_ms = 0;
			s_asc.clock = (ActiveScanClock_t){ 0 };
			s_asc.resume_ms = (uint16_t)(gSq3a.mw_resume_s * 1000u);
		} else if (mw_arrow)
			active_scan_reject(k);
		else if (s_screen == SCREEN_MAIN)
			key_main(k);
		else if (s_screen == SCREEN_APP) {
			KEY_Code_t a = KEY_BASE(k);
			AppsResult_t r;
			if (s_fkey && a == KEY_ACT_UP)       /* F in an app: UP / DOWN are the app's # and * */
				a = KEY_HASH;
			else if (s_fkey && a == KEY_ACT_DOWN)
				a = KEY_STAR;
			s_fkey = false;                      /* F is for one key, then off */
			if (s_app && app_frozen()) {     /* a call: EXIT closes the app, MENU to the main screen; the rest waits */
				if (a == KEY_ACT_MENU)
					s_app_from = SCREEN_MAIN;
				r = a == KEY_ACT_EXIT || a == KEY_ACT_MENU ? APPS_EXIT : APPS_STAY;
			} else
				r = s_app ? s_app->key(a) : APPS_EXIT;
			app_result(r);
		} else if (s_screen == SCREEN_ABOUT) {
			s_fkey = false;
			KEY_Code_t base = KEY_BASE(k);
			if (k == KEY_STAR) {             /* rescue mode, every build: the serial (USB) lines let go, then the restart */
				ST7735S_FillRect(0, 115, 128, 13, COLOR_BG);
				about_line(UI_Local("USB RESCUE..."), 117, COLOR_WARN);
				reboot_to_rescue();
			}
			if (base == KEY_ACT_UP || base == KEY_ACT_DOWN) {
				uint8_t was = s_about_page;
				if (base == KEY_ACT_UP && s_about_page > ABOUT_RADIO)
					--s_about_page;
				else if (base == KEY_ACT_DOWN && s_about_page < ABOUT_WEBSITE)
					++s_about_page;
				s_redraw |= was != s_about_page;
			} else if (s_about_page >= ABOUT_COFFEE && (k == KEY_1 || k == KEY_2)) {
				s_about_page = k == KEY_1 ? ABOUT_COFFEE : ABOUT_WEBSITE;
				s_redraw = true;
			} else if (k == KEY_1 && s_about_page < ABOUT_COFFEE && MODULES_Find(MOD_SYSINFO)) {
				app_open(MODULES_Find(MOD_SYSINFO));       /* EXIT comes back to the same page */
			} else if (DEBUGGING && s_about_page == ABOUT_RADIO && k == KEY_ACT_MENU) {
				gDebug = !gDebug;
				s_redraw = true;
#if SETTINGS_ENABLE_SAVE
				save_soon();
#endif
			} else
				go(SCREEN_MENU);
		}
		else {
			s_fkey = false;
			key_menu(k == KEY_LONG(KEY_ACT_EXIT) ? k : KEY_BASE(k));
		}
	}

	if (s_screen == SCREEN_MENU && s_menu_num_len &&
	    (uint16_t)(gAppsUptimeMs - s_menu_num_at) >= 800u) {
		s_menu_num_len = 0;
		if (s_menu_num)
			menu_jump(s_menu_num);
		s_redraw = true;
	}
	eq_tick(ptt || s_asc.replying);
#if SETTINGS_ENABLE_SAVE
	if (gStoreWritten || gSettingsWritten) {
		gStoreWritten = gSettingsWritten = false;
		s_saved_ms = 1500u;
	}
#endif

	{
		bool saving = false;
#if SETTINGS_ENABLE_SAVE
		saving = s_save_due;             /* a change still to be written: stay awake until it is */
#endif
		/* every screen sleeps the same way (Sean, 2026-11-27); an app keeps running with its screen off */
		sleep_tick(RF_SessionActive() || transfer || file_phase || UPD_KeepsLight() || ptt || key_down || RADIO_State() != RADIO_RX || SCAN_Active() || s_tscan
		           || s_entry_len || s_eot || s_tail_ms || saving);
	}
	if (s_news_ms) {
		s_news_ms = s_news_ms > APP_TICK_MS ? (uint16_t)(s_news_ms - APP_TICK_MS) : 0;
		IO_LedRx(s_news_ms % 200u >= 100u || RADIO_State() == RADIO_RX_OPEN);
	}
	status_fill();
	if (s_screen == SCREEN_APP && s_app && RADIO_Probing() && incoming()) {   /* a call: the receiver goes to it */
		app_suspend();
		s_pause_ms = 0;
		s_redraw |= fm_app();
		if (s_asleep)
			sleep_tick(true);            /* wake the screen for it */
		light_wake();
	}
	bool keep_black = !s_asleep && ((s_awake_outputs & PULSE_SLEEP_WARN) ||
	                                (s_screen == SCREEN_MAIN && (gSq3a.awake_pulse & SQ3A_PULSE_LIGHT)));
	LCD_Power_t lcd = ST7735S_UpdatePower(s_asleep || !ST7735S_BacklightRequested(), keep_black,
	                                      (s_awake_outputs & PULSE_LIGHT) != 0);
	if (lcd == LCD_NEEDS_FRAME)
		s_redraw = true;
	if (file_phase) {
		bool font = file_phase >= REMSET_FONT_READ;
		bool first = !s_file_display.phase || font != (s_file_display.phase >= REMSET_FONT_READ) || lcd == LCD_NEEDS_FRAME;
		if (lcd != LCD_DARK && (first || file_phase != s_file_display.phase || (file_done != s_file_display.done &&
		    (uint16_t)(gAppsUptimeMs - s_file_display.at) >= 150u))) {
			bool write = file_phase == REMSET_BOOT_WRITE || file_phase == REMSET_FONT_WRITE;
			UI_StatusHide();
			PROGRAM_DrawProgress(font ? "FONT TRANSFER" : "STARTUP IMAGE",
			                     write ? "WRITING DATA" : "READING DATA", file_done, file_total, first);
			ST7735S_Present();
			s_file_display.phase = file_phase;
			s_file_display.done = file_done;
			s_file_display.at = (uint16_t)gAppsUptimeMs;
		}
		s_redraw = true;                /* restore the underlying screen when the transfer ends */
		return;
	}
	s_file_display.phase = REMSET_NO_FILE;
	activity_tick();
	bool render = !s_asleep && (lcd != LCD_DARK
#if MON_ENABLE
	              || MON_ViewActive()
#endif
	              );
	bool full = render && s_redraw;
	bool main_frame = s_screen == SCREEN_MAIN || (s_screen == SCREEN_APP && s_paused && fm_app());
	if (full)
		UI_StatusHide();                   /* the screen draws its bar again, or has none */
	if (s_screen == SCREEN_APP && !main_frame) {  /* asleep too: the FM radio plays on */
		if (s_app && app_frozen() && !(full && !s_paused)) {
			if (full) {                     /* back from the help page or sleep with the app left: a bar and nothing else */
				ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
				UI_TitleBar(s_app->name, "");
				s_redraw = false;
			}
		} else {
			s_redraw = false;            /* an app that closes here leaves the next screen to be drawn whole */
			app_result(s_app ? s_app->tick(full) : APPS_EXIT);
		}
		if (render && s_screen == SCREEN_APP) {
			UI_StatusRefresh();
			if (full && !s_redraw)
				ST7735S_Present();
		}
		return;
	}
	if (!render)
		return;
	if (main_frame) {
		if (RF_SessionActive() && !RF_ServiceDue(RF_SERVICE_DISPLAY))
			return;
		static uint16_t drawn_ms;        /* while sweeping, the screen only now and then: it takes longer than a look */
		if (!s_sweep || s_redraw || (drawn_ms = (uint16_t)(drawn_ms + APP_TICK_MS)) >= 80u) {
			draw_main(drawn_ms ? drawn_ms : APP_TICK_MS);
			drawn_ms = 0;
		}
	} else if (s_redraw && s_screen == SCREEN_ABOUT)
		draw_about();
#if BT_ROW
	else if (s_screen == SCREEN_BT_PAIR)
		draw_bt_pair(full);
#endif
	else if (s_redraw && s_screen == SCREEN_SCAN_LIST)
		draw_scan_list();
	else if (s_redraw && s_screen == SCREEN_QUICK)
		draw_quick();
	else if (s_redraw && s_screen == SCREEN_WATCH)
		draw_watch_picker();
	else if (s_redraw && s_screen == SCREEN_HELP)
		draw_help();
	else if (s_screen == SCREEN_MENU && (s_redraw || had_save_icon != (s_saved_ms != 0) ||
	         (gSq3a.menu_large && s_menu_ms >= 3u * MENU_SCROLL_MS && s_menu_ms % MENU_SCROLL_MS < APP_TICK_MS)))
		draw_menu();
	if (!main_frame)
		UI_StatusRefresh();
	if (full)
		ST7735S_Present();
	s_redraw = false;
}

#if MON_ENABLE
/* ------------------------------------------------------------------------------------------- settings over the link
 * app/remset.h: what the web page's Tools tab lists. The rows come from the menu's own sections, so a new menu row is
 * there by itself: as a list if it is one of SET_ITEMS or known to list_info, else with a + and a - (menu_change).
 * Settings an app keeps with the radio's (they are not in the menu) are in EXTRA, shown only while the app is in the
 * radio. */
enum { X_FM = 200, X_FMVOL, X_CALL, X_SSID, X_ICON, X_EVERY, X_LAT, X_LON, X_APRS_FREQ, X_APRS_POSITION };
typedef struct { uint8_t id, bt, mod; const char *name; } Extra_t;   /* bt: under BLUETOOTH; mod: the app it needs, 0 = none */
static const Extra_t EXTRA[] = {
#if APP_FM_ENABLE
	{ X_FM,    0, 0, "FM RADIO STATION" },
	{ X_FMVOL, 0, 0, "FM RADIO VOLUME" },
#endif
#if APRS_SETTINGS
	{ X_APRS_FREQ, 0, MOD_APRS, "APRS FREQUENCY" },
	{ X_CALL,  0, MOD_APRS, "APRS CALL SIGN" },
	{ X_SSID,  0, MOD_APRS, "APRS SSID" },
	{ X_ICON,  0, MOD_APRS, "APRS ICON" },
	{ X_EVERY, 0, MOD_APRS, "APRS BEACON" },
	{ X_LAT,   0, MOD_APRS, "APRS LATITUDE" },
	{ X_LON,   0, MOD_APRS, "APRS LONGITUDE" },
	{ X_APRS_POSITION, 0, MOD_APRS, "APRS POSITION" },
#endif
	{ 0, 0, 0, 0 },
};

static bool is_setting(int id)           /* a menu row that is a value to change, now */
{
	switch (id) {
	case M_SCAN: case M_TSCAN: case M_CHSAVE: case M_CHDEL: case M_SLEEPNOW: case M_TASKS: case M_BTNMAP: case M_ABOUT:
	case M_SCANLIST: case M_QUICK: case M_BT_LINK: case M_BT_BONDS: case M_SQL_ADV: case M_SQL_RESET:
#if KEYTEST_ENABLE
	case M_KEYTEST:
#endif
	case M_PCINST: case M_ZONE: case M_BATCAL: case M_MENU_VERSION: case M_MENU_NUMBER: /* not over the link */
		return false;
	case M_NAME:
		return SETTINGS_ENABLE_SAVE && s_xf_ok;
	case M_CHNAME: case M_SCANADD:       /* the channel the radio is on */
		return SETTINGS_ENABLE_SAVE && s_xf_ok && s_mr && s_ch >= 0;
	case M_REGION:
		return !TXLOCK_RegionFixed();
	default:
		return true;
	}
}

/* The on-wire section IDs stay in their original order. */
static const uint8_t SETTINGS_SECTIONS[] = {
	SEC_CHANNELS, SEC_SCANNING, SEC_TRANSMIT, SEC_APPS, SEC_BLUETOOTH, SEC_SYSTEM, SEC_LOOK, SEC_RECEIVE,
	SEC_MAP, SEC_RX_MORE, SEC_MW,
};
_Static_assert(sizeof SETTINGS_SECTIONS == SEC_COUNT, "settings section IDs");

int         SETLIST_Sections(void) { return SEC_COUNT; }
const char *SETLIST_Section(int sec) { return SECTIONS[SETTINGS_SECTIONS[sec]].name; }

int SETLIST_Row(int sec, int r)
{
	sec = SETTINGS_SECTIONS[sec];
	if (SECTIONS[sec].items) {
		for (int i = 0; i < sec_len(sec); i++)
			if (is_setting(sec_item(sec, i)) && r-- == 0)
				return sec_item(sec, i);
		return -1;
	}
	if (SECTIONS[sec].bt && BT_ROW)
		for (unsigned i = 0; i < sizeof SEC_BT; i++)
			if (is_setting(SEC_BT[i]) && r-- == 0)
				return SEC_BT[i];
	for (const Extra_t *x = EXTRA; x->name; x++)
		if (x->bt == SECTIONS[sec].bt && (!x->mod || MODULES_Find(x->mod)) && r-- == 0)
			return x->id;
	return -1;
}

static const Extra_t *extra(int id)
{
	for (const Extra_t *x = EXTRA; x->name; x++)
		if (x->id == id)
			return x;
	return 0;
}

static bool listed(int id)               /* one of the rows there are now */
{
	const Extra_t *x = extra(id);

	if (x)
		return !x->mod || MODULES_Find(x->mod);
	if (id == SI(29) || id == M_BLE_COMPAT)
		return BT_ROW;
	for (int sec = 0; sec < SEC_COUNT; sec++)
		for (int i = 0; SECTIONS[sec].items && i < sec_len(sec); i++)
			if (sec_item(sec, i) == id)
				return is_setting(id);
	return false;
}

/* 1/100000 as text with a point: "145.5", "-12.25" (zeros at the end left out) */
static char *put_dec(char *p, int32_t v)
{
	uint32_t a = (uint32_t)(v < 0 ? -v : v), f = a % 100000u, d = 10000u;

	if (v < 0)
		*p++ = '-';
	p = put_num(p, (unsigned)(a / 100000u));
	*p++ = '.';
	do {
		*p++ = (char)('0' + f / d);
		f %= d;
		d /= 10u;
	} while (f);
	*p = 0;
	return p;
}

static bool get_dec(const char *s, int32_t *v)
{
	bool neg = *s == '-', any = false;
	int32_t x = 0, d = 100000;

	if (neg)
		s++;
	for (; *s >= '0' && *s <= '9'; s++, any = true)
		if ((x = x * 10 + (*s - '0')) > 2000)
			return false;
	x *= 100000;
	if (*s == '.')
		for (s++; *s >= '0' && *s <= '9'; s++, any = true)
			x += (*s - '0') * (d /= 10);
	while (*s == ' ')
		s++;
	*v = neg ? -x : x;
	return any && !*s;
}

static bool get_int(const char *s, int *v)
{
	int x = 0;

	if (*s < '0' || *s > '9')
		return false;
	for (; *s >= '0' && *s <= '9'; s++)
		if ((x = x * 10 + (*s - '0')) > 99999)
			return false;
	*v = x;
	return !*s;
}

#if APRS_SETTINGS
static AprsConf_t aprs_conf(void)
{
	AprsConf_t c;

	aprsconf_unpack(s_aprs, &c);
	return c;
}
static const char *const L_EVERY[] = { "OFF", "10 MIN", "20 MIN", "30 MIN" };
#endif

/* how many choices a list row has and which is set; 0 = not a list */
static int list_info(int id, int *at)
{
	const SetItem_t *it = menu_setting(id);
	if (it) {
		*at = set_index(it);
		return set_count(it);
	}
	switch (id) {
	case M_AB:       *at = s_active; return 2;
	case M_DW:       *at = (int)watch_mode(); return WATCH_COUNT;
	case M_MEM:      *at = s_mr; return 2;
	case M_SCANMODE: *at = scanmode_index(); return 3;
	case M_TSCANSAVE: *at = tsave_index(); return 3;
	case M_SQL:      *at = gVfo.squelch; return 10;
	case M_VOL:      *at = gVfo.volume; return 16;
	case M_STEP:     *at = gVfo.step; return RADIO_StepCount;
	case M_BW:       *at = bw_index(); return bw_count();
	case M_MOD:      *at = mode_index(s_mode[s_active]) >= 0 ? 4 + mode_index(s_mode[s_active]) : (int)gVfo.mod; return 4 + mode_count();
	case M_RXTONE:   *at = TONE_Index(gVfo.rx_tone); return TONE_INDEXES;
	case M_TXTONE:   *at = TONE_Index(gVfo.tx_tone); return TONE_INDEXES;
	case M_SHIFT:    *at = gVfo.rx_only ? -1 : vfo_shift() > 0 ? 1 : vfo_shift() < 0 ? 2 : 0; return 3;
	case M_POWER:    *at = power_index(); return 3;
	case M_SCANADD: {
		Channel_t c;
		*at = s_ch >= 0 && CHANNEL_Load((uint16_t)s_ch, &c) && c.scan;
		return 2;
	}
	case X_FMVOL:    *at = s_fm_vol <= 15u ? s_fm_vol : -1; return 16;
#if APRS_SETTINGS
	case X_SSID:     *at = aprs_conf().ssid; return 16;
	case X_ICON:     *at = aprs_conf().icon; return (int)APRS_ICONS;
	case X_EVERY:    *at = aprs_conf().every; return 4;
#endif
	default:         return 0;
	}
}

const char *SETLIST_Option(int id, int k, char b[24])
{
	const SetItem_t *it = menu_setting(id);
	if (it)
		return set_label(it, (unsigned)k, b, false);
	switch (id) {
	case M_AB:       return L_AB[k];
	case M_DW:       return L_WATCH[k];
	case M_SCANADD:  return L_ONOFF[k];
	case M_MEM:      return L_MEM[k];
	case M_SCANMODE: return L_SCANMODE[k];
	case M_TSCANSAVE: return L_TSAVE[k];
	case M_STEP:     return fmt_step(b, (uint16_t)(RADIO_Steps[k] / (gVfo.mod == MOD_USB ? 25u : 1u)));
	case M_BW:       return L_BW[k];
	case M_MOD:
		return k < 4 ? L_MOD[k] : mode_at(k - 4, b) ? b : "";
	case M_RXTONE: case M_TXTONE: return TONE_Format(b, TONE_Step(0, k));
	case M_SHIFT:    return L_SHIFT[k];
	case M_POWER:    return L_POWER[k];
#if APRS_SETTINGS
	case X_ICON:     return APRSCONF_ICONS[k].name;
	case X_EVERY:    return L_EVERY[k];
#endif
	default:         *put_num(b, (unsigned)k) = 0; return b;   /* a plain number: squelch, volume, SSID */
	}
}

static bool setlist_get(int id, SetRow_t *o)
{
	const Extra_t *x = extra(id);
	uint32_t lo, hi;
	int n, at = 0;

	o->name = x ? x->name : menu_name(id);
	o->value = "";
	o->buf[0] = 0;
	o->a = o->b = 0;
	n = list_info(id, &at);
	if (n) {
		o->kind = SETK_LIST;
		o->a = n;
		o->b = at;
		o->value = at >= 0 ? SETLIST_Option(id, at, o->buf) : id < M_APP0 ? menu_value(id, o->buf) : "NOT SET";
		return true;
	}
	o->kind = SETK_DEC;
	switch (id) {
	case M_FREQ:
		o->a = (int)(FREQ_MIN / 100000u);
		o->b = (int)(FREQ_MAX / 100000u);
		copy_text(put_dec(o->buf, (int32_t)gVfo.freq), " MHZ", 5);
		break;
	case M_OFFSET:
		o->b = 99;
		copy_text(put_dec(o->buf, (int32_t)vfo_offset()), " MHZ", 5);
		break;
	case M_SCANLO: case M_SCANHI:
		scan_range(&lo, &hi);
		o->kind = SETK_NUM;
		o->a = (int)(FREQ_MIN / 100000u);
		o->b = (int)(FREQ_GAP_LO / 100000u);
		copy_text(put_num(o->buf, (unsigned)((id == M_SCANLO ? lo : hi) / 100000u)), " MHZ", 5);
		break;
	case M_NAME: case M_CHNAME:
		o->kind = SETK_TEXT;
		o->a = 12;
		o->value = id == M_NAME ? gRadioName : s_ch_name;
		return true;
	case X_FM:
		o->a = 64;
		o->b = 108;
		if (s_fm_10k)
			copy_text(put_dec(o->buf, (int32_t)s_fm_10k * 1000), " MHZ", 5);
		break;
#if APRS_SETTINGS
	case X_APRS_FREQ:
		o->kind = SETK_TEXT;
		o->a = 9;
		if (APRS_FreqManual(s_aprs_freq))
			put_dec(o->buf, (int32_t)s_aprs_freq);
		else
			copy_text(o->buf, s_aprs_freq == APRS_FREQ_AUTO ? "AUTO" : "PL/EU", sizeof o->buf);
		break;
	case X_CALL:
		o->kind = SETK_TEXT;
		o->a = 6;
		copy_text(o->buf, aprs_conf().call, 7);
		break;
	case X_LAT: case X_LON:              /* 1/100 minute to 1/100000 degree */
		o->b = id == X_LAT ? 90 : 180;
		o->a = -o->b;
		n = id == X_LAT ? aprs_conf().lat : aprs_conf().lon;
		put_dec(o->buf, (n * 50 + (n < 0 ? -1 : 1)) / 3);
		break;
	case X_APRS_POSITION: {
		const AprsConf_t c = aprs_conf();
		char *p = put_dec(o->buf, (c.lat * 50 + (c.lat < 0 ? -1 : 1)) / 3);
		*p++ = ',';
		put_dec(p, (c.lon * 50 + (c.lon < 0 ? -1 : 1)) / 3);
		o->kind = SETK_TEXT;
		o->a = 23;
		break;
	}
#endif
	default:                             /* a row this code has not heard of */
		o->kind = SETK_STEP;
		o->value = menu_value(id, o->buf);
		return true;
	}
	o->value = o->buf;
	return true;
}

bool SETLIST_Get(int id, SetRow_t *o)
{
	if (!listed(id))
		return false;
	if (!signal_holds_other()) {
		dw_end();                        /* gVfo is the active side's */
		return setlist_get(id, o);
	}
	/* Tools reads the selected VFO's settings while the meter keeps receiving on the other side. */
	Vfo_t tuned = gVfo;
	gVfo = s_side[s_active].vfo;
	bool got = setlist_get(id, o);
	gVfo = tuned;
	return got;
}

static const char *put_list(int id, int k)
{
	int at = 0, n = list_info(id, &at);

	if (k < 0 || k >= n)
		return "not one of its values";
	if (s_mr && id == M_SHIFT) {
		uint32_t offset = vfo_offset();
		if (k && !offset)
			offset = default_offset();
		return channel_shift(k == 2 ? -1 : k, offset);
	}
	const SetItem_t *it = menu_setting(id);
	if (it)
		return set_setting(it, k) ? 0 : "the flash did not take it";
	switch (id) {
	case M_RXTONE: gVfo.rx_tone = TONE_Step(0, k); RADIO_Apply(); return 0;
	case M_TXTONE: gVfo.tx_tone = TONE_Step(0, k); RADIO_Apply(); return 0;
	case M_STEP:   gVfo.step = (uint8_t)k; RADIO_Apply(); channel_keep(); return 0;
	case M_SQL:    gVfo.squelch = (uint8_t)k; RADIO_Apply(); channel_keep(); return 0;
	case M_VOL:    gVfo.volume = (uint8_t)k; RADIO_Apply(); return 0;
	case M_SCANADD:
#if SETTINGS_ENABLE_SAVE
		{
			Channel_t c;
			if (!CHANNEL_Load((uint16_t)s_ch, &c))
				return "no channel there";
			return scan_add_set((unsigned)s_ch, &c, k != 0) ? 0 : "the flash did not take it";
		}
#else
		return "built without saving";
#endif
	case X_FMVOL:  APP_SetFm(APP_FmKhz(), (uint8_t)k); return 0;
#if APRS_SETTINGS
	case X_SSID: case X_ICON: case X_EVERY: {
		AprsConf_t c = aprs_conf();
		uint8_t p[APRS_PACK_LEN];
		*(id == X_SSID ? &c.ssid : id == X_ICON ? &c.icon : &c.every) = (uint8_t)k;
		aprsconf_pack(&c, p);
		APP_SetAprsConf(p);
		return 0;
	}
#endif
	default:                             /* as the menu does it, one step at a time */
		for (int i = 0; i < n && at != k; i++) {
			menu_change(id, 1);
			list_info(id, &at);
		}
		return at == k ? 0 : "not possible now";
	}
}

#if APRS_SETTINGS
static bool same_keyword(const char *text, const char *upper)
{
	while (*text && *upper) {
		char c = *text++;
		if (c >= 'a' && c <= 'z')
			c = (char)(c - ('a' - 'A'));
		if (c != *upper++)
			return false;
	}
	return *text == *upper;
}
#endif

static const char *put_other(int id, const char *v)
{
	int32_t d = 0;
	int n = 0;

	switch (id) {
	case M_FREQ:
		if (!get_dec(v, &d) || d < 0 || !FREQ_OK((uint32_t)d))
			return "outside the receiver";
		vfo_retune((uint32_t)d);
		RADIO_Apply();
		return 0;
	case M_OFFSET:
		if (!get_dec(v, &d) || d < 0 || d >= (int32_t)OFFSET_LIMIT)
			return "0 to 99 MHz";
		n = vfo_shift();
		if (s_mr)
			return channel_shift(n, (uint32_t)d);
		s_vfo_offset[s_active] = (uint32_t)d;
		if (n)
			shift_set(n, s_vfo_offset[s_active]);
		RADIO_Apply();
		return 0;
	case M_SCANLO: case M_SCANHI: {
		uint32_t lo, hi;
		if (!get_int(v, &n))
			return "whole MHz";
		scan_range_set(id == M_SCANLO, (uint32_t)n);
		scan_range(&lo, &hi);
		return (id == M_SCANLO ? lo : hi) == (uint32_t)n * 100000u ? 0 : "out of range";
	}
	case M_NAME: case M_CHNAME:
#if SETTINGS_ENABLE_SAVE
		return put_name(id, v);
#else
		return "built without saving";
#endif
	case X_FM:
		if (!get_dec(v, &d) || d < 6400000 || d > 10800000)
			return "64 to 108 MHz";
		APP_SetFm((uint32_t)d / 100u, s_fm_vol);
		return 0;
#if APRS_SETTINGS
	case X_APRS_FREQ: {
		uint32_t f;
		if (same_keyword(v, "PL/EU"))
			f = APRS_FREQ_PL_EU;
		else if (same_keyword(v, "AUTO"))
			f = APRS_FREQ_AUTO;
		else if (get_dec(v, &d) && d > 0 && APRS_FreqManual((uint32_t)d))
			f = (uint32_t)d;
		else
			return "use PL/EU, AUTO, or 130 to 520 MHz";
		return APP_SetAprsFrequency(f) ? 0 : "frequency was not saved";
	}
	case X_APRS_POSITION: {
		AprsConf_t c = aprs_conf();
		uint8_t p[APRS_PACK_LEN];
		char latitude[12];
		int32_t lat, lon;
		if (!c.call[0])
			return "set the call sign first";
		for (n = 0; v[n] && v[n] != ',' && n < (int)sizeof latitude - 1; n++)
			latitude[n] = v[n];
		latitude[n] = 0;
		if (v[n] != ',' || !get_dec(latitude, &lat) || !get_dec(v + n + 1, &lon) ||
		    lat < -9000000 || lat > 9000000 || lon < -18000000 || lon > 18000000)
			return "use latitude,longitude in decimal degrees";
		c.lat = (lat * 3 + (lat < 0 ? -25 : 25)) / 50;
		c.lon = (lon * 3 + (lon < 0 ? -25 : 25)) / 50;
		aprsconf_pack(&c, p);
		APP_SetAprsConf(p);
		return 0;
	}
	case X_CALL: case X_LAT: case X_LON: {
		AprsConf_t c = aprs_conf();
		uint8_t p[APRS_PACK_LEN];
		if (id == X_CALL) {
			for (n = 0; v[n]; n++) {
				char ch = v[n] >= 'a' && v[n] <= 'z' ? (char)(v[n] - 32) : v[n];
				if (n >= 6 || !((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')))
					return "6 letters and digits at most";
				c.call[n] = ch;
			}
			c.call[n] = 0;
		} else {
			int32_t lim = id == X_LAT ? 9000000 : 18000000;
			if (!c.call[0])
				return "set the call sign first";   /* without one nothing is kept (aprsconf_unpack) */
			if (!get_dec(v, &d) || d < -lim || d > lim)
				return "degrees, as 12.345 or -12.345";
			d = d * 3;
			d = (d + (d < 0 ? -25 : 25)) / 50;
			*(id == X_LAT ? &c.lat : &c.lon) = d;
		}
		aprsconf_pack(&c, p);
		APP_SetAprsConf(p);
		return 0;
	}
#endif
	default:
		if ((v[0] != '+' && v[0] != '-') || v[1])
			return "+ or -";
		menu_change(id, v[0] == '+' ? 1 : -1);
		return 0;
	}
}

const char *SETLIST_Put(int id, const char *v)
{
	const char *why;
	int at, k;

	if (!listed(id))
		return "not in this radio";
	if (RADIO_State() == RADIO_TX || s_ptt_down || s_tx_swapped)
		return "the radio is transmitting";
	if (SCAN_Active() || s_tscan)
		return "the radio is scanning";
	if (s_entry_len || (s_screen == SCREEN_MENU && s_menu_edit))
		return "typing on the radio";
	if (s_screen == SCREEN_APP && (id < M_SET0 || id >= M_APP0 || id == M_REGION || id == M_TXLOCK))
		return "an app is open";   /* it has the VFO, or keeps its own copy */
	sleep_wake();
	dw_end();
	sweep_end();
	if (list_info(id, &at))
		why = get_int(v, &k) ? put_list(id, k) : "a number";
	else
		why = put_other(id, v);
	if (!why) {
		s_asc.map_ready = false;
		if (s_screen == SCREEN_SCAN_LIST && (id == M_AB || id == M_DW ||
		    ((id == M_FREQ || id == M_MEM) && mw_on_a() && !s_mw_edit)))
			scan_list_open();
		s_redraw = true;
#if SETTINGS_ENABLE_SAVE
		save_soon();
#endif
	}
	return why;
}
#endif

/* ui/theme.c: the colors changed, so the screen in sight is drawn again. */
void APP_ThemeChanged(void) { s_redraw = true; }

#if MON_ENABLE
void APP_MonRedraw(void) { s_redraw = true; }

/* !state on the cable (app/monitor.h) */
void APP_MonState(char *out, unsigned max)
{
	static const char *const SCR[] = { "MAIN", "MENU", "ABOUT", "APP", "HELP", "SCAN LIST", "BT PAIRING", "QUICK MENU", "WATCH MODE" };
	char b[160], *o = b;
	const char *q;
	uint16_t r = RADIO_Rssi();

	for (q = "screen "; *q; ) *o++ = *q++;
	for (q = SCR[s_screen]; *q; ) *o++ = *q++;
	if (s_screen == SCREEN_APP && s_app) {
		for (q = " app "; *q; ) *o++ = *q++;
		for (q = s_app->name; *q; q++)
			*o++ = *q == ' ' ? '_' : *q;
	}
	if (s_mode_run && mode_name(s_mode_run)) {   /* an app running as the main screen's mode */
		for (q = " mode "; *q; ) *o++ = *q++;
		for (q = mode_name(s_mode_run); *q; q++)
			*o++ = *q == ' ' ? '_' : *q;
	}
	for (q = " freq "; *q; ) *o++ = *q++;
	o = APPS_FormatMhz(o, gVfo.freq);
	for (q = RADIO_State() == RADIO_TX ? " TX" : " RX"; *q; ) *o++ = *q++;
	for (q = " rssi "; *q; ) *o++ = *q++;
	o = APPS_PutInt(o, rssi_dbm(r));
	for (q = RADIO_Carrier() ? " carrier" : " quiet"; *q; ) *o++ = *q++;
	for (q = s_mr ? " MR " : " VFO "; *q; ) *o++ = *q++;
	o = APPS_PutInt(o, s_ch);
	for (q = " up_ms "; *q; ) *o++ = *q++;
	o = APPS_PutInt(o, (int)gAppsUptimeMs);
	for (q = " tick "; *q; ) *o++ = *q++;
	o = APPS_PutInt(o, gAppTickMs);
	*o = 0;
	{
		unsigned i = 0;
		for (; i + 1u < max && b[i]; i++)
			out[i] = b[i];
		out[i] = 0;
	}
}
#endif
