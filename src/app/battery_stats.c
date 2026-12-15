#include "app/battery_stats.h"

#include "app/battery.h"
#include "store/sq3a.h"

#define SLOT_MS (BATTERY_HISTORY_MINUTES * 60000u)
#define TX_RECOVERY_MS 30000u
#define TREND_SAMPLES 24u

typedef struct {
	uint32_t seconds[BATTERY_USE_COUNT];
	uint32_t slot_at, sum;
	uint16_t part_ms[BATTERY_USE_COUNT], recovery_ms, samples;
	uint8_t history[BATTERY_HISTORY_SAMPLES], next, count, discharge_slots;
	bool charging, slot_charged;
} StatsState_t;

static StatsState_t s_stats __attribute__((section(".btram.system")));

void BATTERY_StatsInit(void)
{
	/* This storage is outside the cleared .bss and outside the Bluetooth heap. */
	s_stats = (StatsState_t){ 0 };
}

static void push(uint8_t sample)
{
	s_stats.history[s_stats.next] = sample;
	s_stats.next = (uint8_t)((s_stats.next + 1u) % BATTERY_HISTORY_SAMPLES);
	if (s_stats.count < BATTERY_HISTORY_SAMPLES)
		s_stats.count++;
}

static uint8_t sample_now(void)
{
	if (!s_stats.samples)
		return BATTERY_HISTORY_GAP;
	uint8_t p = (uint8_t)((s_stats.sum + s_stats.samples / 2u) / s_stats.samples);
	return (uint8_t)(p | (s_stats.slot_charged ? BATTERY_HISTORY_CHARGE : 0));
}

void BATTERY_StatsTick(uint32_t now, uint16_t ms, BatteryUse_t mode)
{
	unsigned whole = (unsigned)s_stats.part_ms[mode] + ms;
	if (whole >= 1000u) {
		whole -= 1000u;
		s_stats.seconds[mode]++;
	}
	s_stats.part_ms[mode] = (uint16_t)whole;

	if (mode == BATTERY_USE_TX)
		s_stats.recovery_ms = TX_RECOVERY_MS;
	else if (ms < s_stats.recovery_ms)
		s_stats.recovery_ms = (uint16_t)(s_stats.recovery_ms - ms);
	else
		s_stats.recovery_ms = 0;

	bool charging = BATTERY_Charging();
	if (charging != s_stats.charging) {
		s_stats.charging = charging;
		s_stats.discharge_slots = 0;
		s_stats.slot_charged = true;
		s_stats.sum = s_stats.samples = 0;
	}

	if (now - s_stats.slot_at < SLOT_MS)
		return;
	uint32_t slots = (now - s_stats.slot_at) / SLOT_MS;
	s_stats.slot_at += slots * SLOT_MS;
	if (!charging) {
		unsigned uncharged = s_stats.discharge_slots + slots - s_stats.slot_charged;
		s_stats.discharge_slots = (uint8_t)(uncharged < TREND_SAMPLES ? uncharged : TREND_SAMPLES);
	}
	if (slots > BATTERY_HISTORY_SAMPLES)
		s_stats.count = s_stats.next = 0;
	else {
		push(sample_now());
		while (--slots)
			push(BATTERY_HISTORY_GAP);
	}
	s_stats.slot_charged = charging;
	s_stats.sum = s_stats.samples = 0;
}

void BATTERY_StatsSample(void)
{
	if (!s_stats.recovery_ms && BATTERY_Raw()) {
		s_stats.sum += BATTERY_Percent();
		s_stats.samples++;
	}
}

static uint8_t calibrated(uint8_t raw)
{
	return BATTERY_AdjustPercent(raw, gSq3a.battery_full, gSq3a.battery_ref, gSq3a.battery_ref_percent);
}

static uint32_t remaining(const BatteryStats_t *report)
{
	if (report->charging || !report->millivolts || !report->percent)
		return 0;
	unsigned limit = s_stats.discharge_slots;
	if (limit > s_stats.count)
		limit = s_stats.count;
	unsigned newest = 0, oldest = 0, valid = 0;
	int recent = 0, first = 0;
	for (unsigned i = 0; i < limit; i++) {
		uint8_t p = s_stats.history[(s_stats.next + BATTERY_HISTORY_SAMPLES - 1u - i) % BATTERY_HISTORY_SAMPLES];
		if (p >= BATTERY_HISTORY_CHARGE)
			continue;
		first = calibrated(p);
		if (!valid) {
			newest = i;
			recent = first;
		}
		oldest = i;
		valid++;
	}
	if (valid < 5u || newest > 1u || oldest - newest < 6u || first - recent < 3)
		return 0;
	/* A rebound of the current level can be a load change or a charger not yet recognized. */
	if (report->percent > recent + 2)
		return 0;
	return (uint32_t)report->percent * (oldest - newest) * BATTERY_HISTORY_MINUTES / (unsigned)(first - recent);
}

void BATTERY_StatsRead(BatteryStats_t *out)
{
	*out = (BatteryStats_t){
		.millivolts = BATTERY_Millivolts(), .base_percent = BATTERY_Percent(),
		.full = gSq3a.battery_full, .reference = gSq3a.battery_ref, .reference_percent = gSq3a.battery_ref_percent,
		.factory = BATTERY_Level() != 0xff, .charging = BATTERY_Charging(), .polish = gSq3a.language != 0,
	};
	out->percent = calibrated(out->base_percent);
	for (unsigned i = 0; i < BATTERY_USE_COUNT; i++)
		out->seconds[i] = s_stats.seconds[i];
	unsigned start = (s_stats.next + BATTERY_HISTORY_SAMPLES - s_stats.count) % BATTERY_HISTORY_SAMPLES;
	uint8_t current = sample_now();
	if (current != BATTERY_HISTORY_GAP && s_stats.count == BATTERY_HISTORY_SAMPLES)
		start = (start + 1u) % BATTERY_HISTORY_SAMPLES;
	out->count = s_stats.count;
	if (current != BATTERY_HISTORY_GAP && out->count == BATTERY_HISTORY_SAMPLES)
		out->count--;
	for (unsigned i = 0; i < out->count; i++)
		out->history[i] = s_stats.history[(start + i) % BATTERY_HISTORY_SAMPLES];
	if (current != BATTERY_HISTORY_GAP)
		out->history[out->count++] = current;
	for (unsigned i = 0; i < out->count; i++) {
		uint8_t p = out->history[i];
		if (p != BATTERY_HISTORY_GAP)
			out->history[i] = (uint8_t)(calibrated(p & 127u) | (p & BATTERY_HISTORY_CHARGE));
	}
	out->remaining_minutes = remaining(out);
}
