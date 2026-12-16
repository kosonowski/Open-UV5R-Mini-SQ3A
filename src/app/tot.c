/* Open-UV5R-Mini: the transmit time-out timer (stock setting 0x05, 15 s x n, up to 12), split from app.c so the
 * host test can drive the same code. The display counts down from TX start and the last 10 s blink the red LED (K5 feature
 * 4.23); at the limit RADIO_EndTx() ends the transmission. The caller keeps the two state values. */
#include <stdbool.h>
#include <stdint.h>
#include "app/tot.h"
#include "app/input.h"
#include "app/rf.h"
#include "driver/io.h"
#include "module/feature.h"
#include "radio/radio.h"
#include "store/sq3a.h"
#include "ui/theme.h"

TOT_TxState_t gTotTx;

const char *TOT_Refusal(void)
{
	return gTotTx.tx_refused ? (gTotTx.tx_why ? gTotTx.tx_why : "NO TX HERE") : 0;
}

/* The exported app-facing refusal read; its implementation lives here beside the state it publishes. */
const char *APP_TxRefused(void)
{
	return TOT_Refusal();
}

bool TOT_BottomLine(char *out, uint8_t max, uint16_t *color)
{
	if (!TOT_RefusalText(out, max))
		return false;
	if (color)
		*color = COLOR_TX;
	return true;
}

bool TOT_RefusalText(char *out, uint8_t max)
{
	const char *why = TOT_Refusal();
	uint8_t n = 0;

	if (!out || !max)
		return false;
	if (!why) {
		out[0] = 0;
		return false;
	}
	while (n + 1u < max && why[n]) {
		out[n] = why[n];
		n++;
	}
	out[n] = 0;
	return true;
}

bool TOT_Tick(uint32_t *tx_ms, uint8_t *left_s, bool tx, uint8_t tot, uint32_t tick_ms)
{
	*left_s = 0;
	if (!tx || !tot || tot > 12u) {
		*tx_ms = 0;
		return false;
	}
	*tx_ms += tick_ms;
	uint32_t limit = TOT_STEP_MS * tot;
	if (*tx_ms >= limit) {
		RADIO_EndTx();
		return true;
	}
	uint32_t left = limit - *tx_ms;
	*left_s = (uint8_t)((left + 999u) / 1000u);
	if (left <= TOT_WARN_MS)
		IO_LedTx(((TOT_WARN_MS - left) / 125u & 1u) == 0);
	return false;
}

void TOT_Notify(void)
{
	gTotTx.tot_hit = gTotTx.tx_refused = true;
	gTotTx.tx_why = "TX TIME OUT";
	if (gSq3a.tot_sound)
		RADIO_Beep(400, 300);
}

bool TOT_AppTick(uint32_t *tx_ms, uint8_t *left_s, bool tx, uint8_t tot, uint32_t tick_ms)
{
	if (!TOT_Tick(tx_ms, left_s, tx, tot, tick_ms))
		return false;
	TOT_Notify();
	RF_Tick();                       /* the keyed session closes; ownership stays with the app */
#if INPUT_ENABLE
	INPUT_Release(INPUT_PTT);        /* the app keeps its other contacts; PTT can be claimed again */
#endif
	return true;
}
