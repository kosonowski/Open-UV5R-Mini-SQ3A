/* gcc -std=c11 -Wall -Wextra -Werror -Isrc tests/battery_stats_host.c src/app/battery_stats.c -o build/battery_stats_host */
#include <assert.h>
#include <stdio.h>

#include "app/battery.h"
#include "app/battery_stats.h"
#include "store/sq3a.h"

static bool charging, present = true;
static uint8_t percent = 85;
static uint32_t now;
Sq3aPrefs_t gSq3a = { .battery_full = 100 };

uint8_t BATTERY_Raw(void) { return present ? 180 : 0; }
uint16_t BATTERY_Millivolts(void) { return present ? 7800 : 0; }
uint8_t BATTERY_Percent(void) { return present ? percent : 0; }
uint8_t BATTERY_Level(void) { return 5; }
bool BATTERY_Charging(void) { return charging; }
uint8_t BATTERY_AdjustPercent(unsigned p, uint8_t full, uint8_t ref, uint8_t comparison)
{
	assert(ref == gSq3a.battery_ref && comparison == gSq3a.battery_ref_percent);
	return (uint8_t)(p < full ? p * 100u / full : 100u);
}

static void tick(unsigned dt, BatteryUse_t mode)
{
	now += dt;
	BATTERY_StatsTick(now, (uint16_t)dt, mode);
}

static void slot(void)
{
	BATTERY_StatsSample();
	now = (now / 300000u + 1u) * 300000u;
	BATTERY_StatsTick(now, 10, BATTERY_USE_IDLE);
}

int main(void)
{
	BatteryStats_t s;
	BATTERY_StatsInit();
	for (unsigned i = 0; i < 10; i++)
		tick(200, BATTERY_USE_IDLE);
	for (unsigned i = 0; i < 5; i++)
		tick(200, BATTERY_USE_RX);
	for (unsigned i = 0; i < 15; i++)
		tick(200, BATTERY_USE_TX);
	BATTERY_StatsSample();
	BATTERY_StatsRead(&s);
	assert(s.seconds[BATTERY_USE_IDLE] == 2 && s.seconds[BATTERY_USE_RX] == 1 && s.seconds[BATTERY_USE_TX] == 3);
	assert(s.count == 0 && s.remaining_minutes == 0);   /* a TX voltage drop cannot skew the calculation */
	for (unsigned i = 0; i < 120; i++)
		tick(250, BATTERY_USE_IDLE);
	for (unsigned i = 0; i < 6; i++, percent--)
		slot();
	BATTERY_StatsRead(&s);
	assert(s.count == 6 && s.remaining_minutes == 0);   /* wait for enough time between readings */
	slot();
	BATTERY_StatsRead(&s);
	assert(s.count == 7 && s.history[0] == 85 && s.history[6] == 79 && s.remaining_minutes == 395);
	gSq3a.battery_full = 80;
	BATTERY_StatsRead(&s);
	assert(s.history[0] == 100 && s.percent == 98 && s.full == 80);

	charging = true;
	tick(10, BATTERY_USE_IDLE);
	slot();
	BATTERY_StatsRead(&s);
	assert(s.charging && s.remaining_minutes == 0 && (s.history[s.count - 1] & BATTERY_HISTORY_CHARGE));
	charging = false;
	tick(10, BATTERY_USE_IDLE);
	slot();
	BATTERY_StatsRead(&s);
	assert(!s.charging && s.remaining_minutes == 0);   /* previous discharge cannot predict a fresh charge */
	present = false;
	slot();
	BATTERY_StatsRead(&s);
	assert(s.millivolts == 0 && s.history[s.count - 1] == BATTERY_HISTORY_GAP && s.remaining_minutes == 0);

	present = true;
	for (unsigned i = 0; i < 80; i++)
		slot();
	BATTERY_StatsRead(&s);
	assert(s.count == BATTERY_HISTORY_SAMPLES && s.remaining_minutes == 0);  /* flat curve, full ring */
	percent = 75;
	BATTERY_StatsSample();
	BATTERY_StatsRead(&s);
	assert(s.count == BATTERY_HISTORY_SAMPLES && s.history[s.count - 1] == 93);
	puts("battery_stats_host: all passed");
	return 0;
}
