/* Open-UV5R-Mini: dual watch timing (stock setting 0x04). app/app.c does the tuning; this decides when.
 *
 * Active side without a signal for 300 ms: listen on the other side for 200 ms. The first 40 ms after the retune are
 * ignored (the RSSI and the chip's squelch still show the old side). A signal there holds the radio on that side
 * until it has been gone for 2 s; a signal on
 * the active side keeps it there for 2 s more, a transmission for 0.5 s (Sean: 2 s for both 2026-11-28, too long after
 * transmitting 2026-11-29). "Signal" is a carrier
 * (RADIO_Carrier), not the full squelch: the tone detector needs a couple of hundred ms to lock, and swapping sides
 * restarts it (radio, 2026-11-22: with the full squelch and a 100 ms peek, tones never opened and the other side never
 * received). The timing is our own choice; the stock app's is not traced yet.
 */
#ifndef APP_DUALWATCH_H
#define APP_DUALWATCH_H

#include <stdbool.h>
#include <stdint.h>

#define DW_ACTIVE_MS 300u
#define DW_PEEK_MS   200u
#define DW_SETTLE_MS 40u
#define DW_HANG_MS   2000u
#define DW_AFTER_MS  2000u
#define DW_AFTER_TX_MS 500u

typedef enum { DW_NONE = 0, DW_BEGIN, DW_END, DW_HELD } DwAction_t;

void       DW_Reset(void);                 /* back on the active side (after dual watch was ended) */
bool       DW_Peeking(void);
bool       DW_Held(void);                  /* peeking and the other side has a signal */
void       DW_Pause(void);                 /* transmitting on the active side: stay DW_AFTER_TX_MS once it ends */
void       DW_HoldOther(void);             /* transmitted on the other side, tuned to it by the caller: listen there DW_AFTER_TX_MS */
bool       DW_Waiting(void);               /* paused on the active side after a signal or a transmission */
void       DW_ManualDelay(uint16_t ms);    /* a manual A/B switch; wait for ms of inactivity, 0 cancels */
void       DW_ManualActivity(void);        /* a key or other activity restarts a pending quiet interval */
bool       DW_ManualActive(void);
uint16_t   DW_ManualRemaining(void);      /* milliseconds of quiet still needed */
/* Every tick. busy: something needs the active side (PTT, scan, entry, menu). open: a carrier now. */
DwAction_t DW_Tick(bool enabled, bool busy, bool open, uint16_t tick_ms);

/* Active Scan uses one receiver. A gets priority checks between B windows and during the quiet hold after B. */
#define AS_CHECK_MS 160u
#define AS_RECHECK_MS 1000u
#define AS_TONE_MS 400u
#define AS_FAST_SETTLE_US 10000u

typedef enum { AS_A, AS_B, AS_CHECK_A } ActiveScanPhase_t;
typedef enum { AS_STAY, AS_NEXT_B, AS_RESUME_B, AS_RETURN_A } ActiveScanAction_t;
typedef struct {
	uint16_t elapsed, silence, wait_a, b_group_ms;
	ActiveScanPhase_t phase;
	uint8_t b_count;                         /* B windows since the last A visit */
	bool held, probe_quiet;                  /* one early RSSI result for a new B visit */
} ActiveScanClock_t;

ActiveScanAction_t AS_Tick(ActiveScanClock_t *s, bool carrier, bool open, bool tone, uint16_t tick_ms,
                           uint16_t hang_ms, uint8_t a_interval);

#endif
