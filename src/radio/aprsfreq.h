/* SQ3A Edition: the standalone APRS app's receive frequency policy (10 Hz units).
 * A main-screen APRS mode keeps the frequency of its selected channel or VFO. */
#ifndef RADIO_APRSFREQ_H
#define RADIO_APRSFREQ_H

#include "radio/txlock.h"

#define APRS_FREQ_UNSET 0u              /* default to PL/EU; the legacy app may still supply a saved manual value */
#define APRS_FREQ_AUTO  1u
#define APRS_FREQ_PL_EU 2u
#define APRS_FREQ_EU    14480000u
#define APRS_FREQ_MIN   13000000u
#define APRS_FREQ_MAX   52000000u

static inline bool APRS_FreqManual(uint32_t f)
{
	return f >= APRS_FREQ_MIN && f <= APRS_FREQ_MAX;
}

static inline uint32_t APRS_FreqResolve(uint32_t choice, Region_t region)
{
	if (APRS_FreqManual(choice))
		return choice;
	if (choice == APRS_FREQ_AUTO) {
		if (region == REGION_US)
			return 14439000u;
		if (region == REGION_AU)
			return 14517500u;
	}
	return APRS_FREQ_EU;
}

#endif
