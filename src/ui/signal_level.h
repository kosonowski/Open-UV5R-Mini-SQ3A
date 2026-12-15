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

/* Small changes must persist for 250 ms. Show changes of at least immediate units on the next sample. */
static inline int16_t UI_StableLevel(UiSignalLevel_t *level, int16_t sample, uint32_t now, bool reset, int immediate)
{
	int delta = sample - level->shown;

	if (reset || delta <= -immediate || delta >= immediate) {
		level->shown = level->pending = sample;
	} else if (sample != level->pending) {
		level->pending = sample;
		level->since = now;
	} else if (now - level->since >= 250u) {
		level->shown = sample;
	}
	return level->shown;
}

static inline int16_t UI_StableDbm(UiSignalLevel_t *level, int16_t sample, uint32_t now, bool reset)
{
	return UI_StableLevel(level, sample, now, reset, 2);
}

static inline int16_t UI_DisplayLevel(UiSignalLevel_t *level, int16_t sample, uint32_t now, uint8_t window,
                                     bool reset, int immediate)
{
	reset |= level->window != window;
	level->window = window;
	if (!window)
		return UI_StableLevel(level, sample, now, reset, immediate);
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

static inline int16_t UI_DisplayDbm(UiSignalLevel_t *level, int16_t sample, uint32_t now, uint8_t window, bool reset)
{
	return UI_DisplayLevel(level, sample, now, window, reset, 2);
}

static inline int16_t UI_DisplayHalfDbm(UiSignalLevel_t *level, int16_t sample, uint32_t now, uint8_t window, bool reset)
{
	return UI_DisplayLevel(level, sample, now, window, reset, 4);
}

#endif
