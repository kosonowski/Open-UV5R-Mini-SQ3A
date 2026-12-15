/* Open-UV5R-Mini: dual watch timing. See radio/dualwatch.h. */
#include "radio/dualwatch.h"

static bool s_peek, s_held, s_after;       /* s_after: the active side had a signal or transmitted */
static uint32_t s_ms, s_wait, s_hang = DW_HANG_MS;   /* how long to stay: on the active side, on the other */
static uint16_t s_manual_wait;

/* the pause after a signal outlives it: a key or a menu doesn't end it early */
void DW_Reset(void) { s_peek = s_held = false; s_ms = 0; }
void DW_Pause(void) { s_after = true; s_ms = 0; s_wait = DW_AFTER_TX_MS; }
void DW_HoldOther(void) { s_peek = s_held = true; s_after = false; s_ms = 0; s_hang = DW_AFTER_TX_MS; }
bool DW_Waiting(void) { return s_after || DW_ManualActive(); }
bool DW_Peeking(void) { return s_peek; }
bool DW_Held(void) { return s_peek && s_held; }
bool DW_ManualActive(void) { return s_manual_wait != 0; }
uint16_t DW_ManualRemaining(void)
{
	if (s_peek)
		return s_manual_wait;            /* the manual delay starts again on the selected side */
	return s_manual_wait > s_ms ? (uint16_t)(s_manual_wait - s_ms) : 0;
}

void DW_ManualDelay(uint16_t ms)
{
	DW_Reset();
	s_after = false;
	s_manual_wait = ms;
}

void DW_ManualActivity(void)
{
	if (DW_ManualActive())
		s_ms = 0;
}

DwAction_t DW_Tick(bool enabled, bool busy, bool open, uint16_t tick_ms)
{
	if (!enabled)
		s_manual_wait = 0;
	if (!enabled || busy || (DW_ManualActive() && !s_peek && open)) {
		bool was = s_peek;
		DW_Reset();
		return was ? DW_END : DW_NONE;
	}
	s_ms += tick_ms;
	if (DW_ManualActive() && !s_peek) {
		if (s_ms < s_manual_wait)
			return DW_NONE;
		s_manual_wait = 0;
		/* The quiet interval already elapsed. Check the other side on this tick. */
		s_after = true;
		s_wait = 0;
	}
	if (!s_peek) {
		if (open) {
			s_after = true;
			s_ms = 0;
			s_wait = DW_AFTER_MS;
		} else if (s_ms >= (s_after ? s_wait : DW_ACTIVE_MS)) {
			s_after = false;
			s_peek = true;
			s_held = false;
			s_ms = 0;
			s_hang = DW_HANG_MS;
			return DW_BEGIN;
		}
		return DW_NONE;
	}
	if (open && !s_held && s_ms < DW_SETTLE_MS)
		open = false;                    /* just retuned: the RSSI and squelch still show the old side */
	if (open) {
		bool first = !s_held;
		s_held = true;
		s_ms = 0;
		s_hang = DW_HANG_MS;
		return first ? DW_HELD : DW_NONE;
	}
	if (s_ms >= (s_held ? s_hang : DW_PEEK_MS)) {
		DW_Reset();
		return DW_END;
	}
	return DW_NONE;
}

ActiveScanAction_t AS_Tick(ActiveScanClock_t *s, bool carrier, bool open, bool tone, uint16_t tick_ms,
                           uint16_t hang_ms, uint8_t a_interval)
{
	s->elapsed += tick_ms;
	bool quiet_b = s->phase == AS_B && !s->held && s->probe_quiet && !carrier && !open;
	s->probe_quiet = false;
	if (s->phase == AS_B && !s->held) {
		s->b_group_ms += tick_ms;
		if (s->b_group_ms >= AS_RECHECK_MS && (s->elapsed < DW_SETTLE_MS || !open)) {
			*s = (ActiveScanClock_t){ 0 };
			return AS_RETURN_A;
		}
	}
	if (s->elapsed < DW_SETTLE_MS && !quiet_b)
		return AS_STAY;
	if (s->phase != AS_B) {
		if (carrier) {
			/* Count quiet time from the end of the last signal, including one found in a short priority check. */
			*s = (ActiveScanClock_t){ .wait_a = DW_AFTER_MS + DW_SETTLE_MS, .elapsed = DW_SETTLE_MS };
			return AS_STAY;
		}
		if (s->phase == AS_CHECK_A && s->elapsed >= AS_CHECK_MS) {
			s->phase = AS_B;
			s->elapsed = 0;
			return AS_RESUME_B;
		}
		if (s->phase == AS_A && s->elapsed >= (s->wait_a ? s->wait_a : DW_ACTIVE_MS)) {
			*s = (ActiveScanClock_t){ .phase = AS_B, .b_count = 1 };
			return AS_NEXT_B;
		}
		return AS_STAY;
	}
	if (open) {
		s->held = true;
		s->silence = 0;
		/* The single receiver would mute B to check A. Keep it on B until the audio closes. */
		if (s->elapsed > AS_RECHECK_MS)
			s->elapsed = AS_RECHECK_MS;       /* keep the timer from wrapping during a long reception */
		return AS_STAY;
	}
	if (s->held)
		s->silence += tick_ms;
	/* A priority check resets elapsed, but the configured quiet period on B
	 * continues. Keep the minimum probe for no delay or a returning carrier. */
	if (s->held && (s->silence < hang_ms || ((!hang_ms || carrier) && s->elapsed < DW_PEEK_MS))) {
		if (s->silence < AS_RECHECK_MS || s->elapsed < AS_RECHECK_MS)
			return AS_STAY;
		s->phase = AS_CHECK_A;
		s->elapsed = 0;
	} else if (s->held || quiet_b || s->elapsed >= (carrier && tone ? AS_TONE_MS : DW_PEEK_MS)) {
		if (!s->held && s->b_count < a_interval) {
			s->elapsed = 0;
			s->b_count++;
			return AS_NEXT_B;
		}
		*s = (ActiveScanClock_t){ 0 };
	} else {
		return AS_STAY;
	}
	return AS_RETURN_A;
}
