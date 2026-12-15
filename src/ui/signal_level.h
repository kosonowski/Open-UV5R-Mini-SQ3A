/* Stabilise the displayed level. Keep RF measurements and decisions independent. */
#ifndef UI_SIGNAL_LEVEL_H
#define UI_SIGNAL_LEVEL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	uint32_t since;
	int16_t shown;
	int16_t pending;
	int32_t sum;
	uint16_t samples;
	uint8_t window;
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

static inline int16_t UI_DisplayDbm(UiSignalLevel_t *level, int16_t sample, uint32_t now, uint8_t window, bool reset)
{
	reset |= level->window != window;
	level->window = window;
	if (!window)
		return UI_StableDbm(level, sample, now, reset);
	if (reset) {
		level->shown = sample;
		level->since = now;
		level->sum = 0;
		level->samples = 0;
	}
	level->sum += sample;
	level->samples++;
	if (now - level->since >= (uint32_t)window * 100u) {
		int32_t half = level->samples / 2;
		level->shown = (int16_t)((level->sum + (level->sum < 0 ? -half : half)) / level->samples);
		level->sum = 0;
		level->samples = 0;
		level->since = now;
	}
	return level->shown;
}

#endif
