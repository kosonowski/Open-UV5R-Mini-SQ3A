#ifndef APP_BATTERY_STATS_H
#define APP_BATTERY_STATS_H

#include <stdbool.h>
#include <stdint.h>

#define BATTERY_HISTORY_SAMPLES 60u
#define BATTERY_HISTORY_MINUTES 5u
#define BATTERY_HISTORY_GAP 255u
#define BATTERY_HISTORY_CHARGE 128u

typedef enum { BATTERY_USE_IDLE, BATTERY_USE_RX, BATTERY_USE_TX, BATTERY_USE_COUNT } BatteryUse_t;

/* Since this power-on. History is oldest first, one averaged value per five minutes. */
typedef struct {
	uint32_t seconds[BATTERY_USE_COUNT];
	uint32_t remaining_minutes;       /* zero when there is no usable discharge trend */
	uint16_t millivolts;
	uint8_t percent, base_percent, full, reference, reference_percent;
	uint8_t count, history[BATTERY_HISTORY_SAMPLES];
	bool factory, charging, polish;
} BatteryStats_t;

void BATTERY_StatsInit(void);
void BATTERY_StatsTick(uint32_t now, uint16_t ms, BatteryUse_t mode);
void BATTERY_StatsSample(void);      /* after an existing voltage reading */
void BATTERY_StatsRead(BatteryStats_t *out);

#endif
