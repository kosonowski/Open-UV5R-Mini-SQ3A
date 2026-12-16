/* Open-UV5R-Mini: the main screen. Both sides, A and B, are shown at once, each in its own panel.
 *
 *   y 0-10    status bar: F, DW/MW, Multiwatch RX/TX time, scan, lamp, warning, battery (ui/status.h)
 *   y 13-60   side A: badge, channel label, RX/TX icon; receive signal or microphone level; frequency and tags
 *   y 64-111  side B: the same
 *   the transmitting VFO's underline shows the remaining transmit time
 *   y 118-125 bottom line: TX countdown, DTMF and notifications
 *
 * With `single` set only the active side is shown, in the middle of the screen, with more room between its rows.
 *
 * A side with nothing on it now shows how long ago it was last heard where its receive icon and S-meter would be.
 *
 * The app fills a UiMain_t with what should be on screen and calls UI_MainDraw; only what changed is drawn again
 * (the LCD is slow). Nothing here reads the radio: the screen can be drawn on the PC (tests/ui_preview.py). */
#ifndef UI_SCREEN_MAIN_H
#define UI_SCREEN_MAIN_H

#include <stdbool.h>
#include <stdint.h>
#include "store/sq3a.h"

enum { UI_STATE_IDLE = 0, UI_STATE_RX = 1, UI_STATE_TX = 2 };
enum { UI_TONE_NONE = 0, UI_TONE_CTCSS = 1, UI_TONE_DCS = 2 };

#define UI_METER_BARS 7
#define UI_SIGNAL_NONE INT16_MIN
#define UI_MIC_SEGS   12   /* segments of the transmitting side's microphone meter */
#define UI_HISTORY_POINTS 60u
#define UI_HISTORY_NONE UINT32_MAX

#define UI_TOT_WIDTH 128u

typedef struct {
	uint32_t rx_age, tx_age;    /* seconds since completion, or UI_HISTORY_NONE */
	uint16_t rx_duration, tx_duration;
	uint8_t peak;             /* RSSI / 2 + 1, or zero when unavailable */
} UiActivity_t;

typedef struct {
	uint32_t freq;          /* displayed frequency, RX or TX, in 10 Hz units */
	char     big[13];       /* shown instead of the frequency when set (channel name or number): large up to 9
	                         * characters, longer on two smaller lines */
	char     label[13];     /* small text by the badge: channel name or "CH-012"; "" shows "VFO" */
	char     tone[14];      /* tone text ("88.5", "D023N", "88.5/D023N"); "" when none */
	uint8_t  tone_kind;     /* UI_TONE_* */
	int8_t   shift;         /* repeater shift: -1, 0, +1 */
	uint8_t  am;                         /* 0 FM, 1 AM, 2 USB */
	bool     narrow, high_power;
	bool     rx_only;       /* a channel (or VFO) with no transmit: crossed-out TX at the right of the name */
	uint8_t  squelch;       /* this side's own, 0..9: the "SQ3" tag */
	bool     wfm;           /* broadcast FM on the MCU's FM receiver: one "WFM" tag instead of FM/AM and W/N */
	bool     multiwatch : 1, reverse : 1, zone : 1;
	char     mode[9];       /* an app's mode (MODULATION): its name instead of FM/AM; "" = none */
	uint8_t  state;         /* UI_STATE_IDLE, UI_STATE_RX, UI_STATE_TX */
	char     since[5];      /* how long ago something was heard there: "42S", "5M", "2H"; "" = not since power-on */
	bool     since_new;     /* less than a minute */
	int8_t   meter;         /* 0..UI_METER_BARS bars lit; -1 = this side isn't tuned now, no meter */
	int16_t  signal_dbm;    /* estimated receive level, or UI_SIGNAL_NONE */
	uint16_t channel;       /* one-based displayed memory, zero for frequency mode */
} UiSide_t;

typedef struct {
	UiSide_t side[2];       /* 0 = A, 1 = B */
	uint8_t  active;        /* the side keys act on */
	bool     single;        /* WATCH MODE SINGLE VFO: only the active side is drawn, with more room */
	uint8_t  single_view;   /* SQ3A_VFO_* */
	UiActivity_t activity;
	uint8_t  graph[UI_HISTORY_POINTS]; /* chronological RSSI / 2 + 1; zero is a gap */
	uint8_t  signal_readout; /* SQ3A_SIGNAL_*: scale below the header, dBm in the right column */
	uint8_t  signal_style;   /* SQ3A_SCALE_* */
	char     entry[10];     /* typed digits, shown large on the active side; "" when not typing */
	uint8_t  fkey;          /* UI_F_ (ui/status.h) */
	uint8_t  dual_wait_s;   /* visible countdown while Dual Watch waits after A/B */
	bool     dual_watch : 1, scan : 1, scan_hold : 1, lamp : 1, strobe : 1, warning : 1, locked : 1, saved : 1;
	uint8_t  mw_badge_role;  /* THEME_* role for the current Multiwatch state */
	uint16_t mw_elapsed_s;  /* RX or TX time plus one, 0 when idle */
	int8_t   battery;       /* 0..4 bars, -1 unknown */
	bool     battery_low, battery_hide;
	uint8_t  channel_tags;  /* SQ3A_TAGS_* */
	bool     vfo_background : 1, vfo_large : 1;
	uint8_t  tot_seconds;
	uint16_t timer;         /* as in UiStatus_t */
	char     battery_text[6];   /* "84%" or "4.1V" shown instead of the battery icon; "" = the icon */
	uint8_t  mic;           /* TX side's microphone level: 0 = hidden, else 1 + the number of segments lit */
	char     bottom[22];
	bool     bottom_exit;  /* right-aligned resume hint for a manual Multiwatch pause */
	uint8_t  tot_fill;      /* remaining transmit time in the active TX underline, zero means ordinary lines */
	uint16_t bottom_color;
} UiMain_t;

/* Draw what differs from the last call; full = everything (after another screen was shown). */
void UI_MainDraw(const UiMain_t *v, bool full);

/* Measurements and reference in half dBm. The zoom radius is in dB (0 hides it). */
void UI_SignalView(uint32_t freq, char side, int16_t half_dbm, int16_t previous, int16_t reference, uint8_t zoom,
                   const char *rate, bool editing, bool full);
void UI_ActivityView(const UiActivity_t *activity);

/* "145.52000" from 10 Hz units (9 characters, a leading space below 100 MHz). */
char *UI_FormatFreq(char *buf, uint32_t freq);

#endif
