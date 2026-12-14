/* Stabilise the displayed level. Keep RF measurements and decisions independent. */
#ifndef UI_SIGNAL_LEVEL_H
#define UI_SIGNAL_LEVEL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	uint32_t since;
	int16_t shown;
	int16_t pending;
} UiSignalLevel_t;

/* A 1 dB change must persist for 250 ms. A change of 2 dB or more is shown on the next sample. */
static inline int16_t UI_StableDbm(UiSignalLevel_t *level, int16_t sample, uint32_t now, bool reset)
{
	int delta = sample - level->shown;

	if (reset || delta < -1 || delta > 1) {
		level->shown = level->pending = sample;
	} else if (sample != level->pending) {
		level->pending = sample;
		level->since = now;
	} else if (now - level->since >= 250u) {
		level->shown = sample;
	}
	return level->shown;
}

#endif
