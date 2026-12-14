#include "store/sq3a.h"
#include "driver/extflash.h"
#include "store/channels.h"
#include "store/settings.h"

#define SQ3A_REC (STORE_LO + 9u * CHANNEL_SIZE)

Sq3aPrefs_t gSq3a = {
	.dtmf_rx = 1, .dw_resume_s = 5, .battery_full = 100, .scan_preview = 1, .signal_readout = 1,
};

void SQ3A_Load(void)
{
	uint8_t r[12];
	EXTFLASH_Read(SQ3A_REC, r, sizeof r);
	if (r[0] != 'S' || r[1] != 'Q' || r[2] != 'L' || r[3] != '1')
		return;
	/* The original language record zero-filled bytes 5 and 6. These defaults also apply to that record. */
	gSq3a.language = r[4] == 1;
	gSq3a.dtmf_rx = r[5] != 1;
	if (r[6] && r[6] <= SQ3A_DW_RESUME_MAX + 1u)
		gSq3a.dw_resume_s = (uint8_t)(r[6] - 1u);
	if (r[7] >= SQ3A_BAT_FULL_MIN && r[7] <= 100u)
		gSq3a.battery_full = r[7];
	gSq3a.multiwatch_reply = r[8] == 1;
	gSq3a.scan_preview = r[9] != 1;
	gSq3a.boot_picture = r[10] == 1;
	gSq3a.signal_readout = r[11] != 1;   /* older records zero-filled this byte */
}

bool SQ3A_Save(void)
{
#if SETTINGS_ENABLE_SAVE
	const uint8_t r[CHANNEL_SIZE] = { 'S', 'Q', 'L', '1', gSq3a.language, !gSq3a.dtmf_rx,
	                                 (uint8_t)(gSq3a.dw_resume_s + 1u), gSq3a.battery_full,
	                                 gSq3a.multiwatch_reply, !gSq3a.scan_preview, gSq3a.boot_picture,
	                                 !gSq3a.signal_readout };
	return STORE_Put(SQ3A_REC, r) == 0;
#else
	return true;
#endif
}
