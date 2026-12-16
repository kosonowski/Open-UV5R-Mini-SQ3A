/* Receiver preview and explicit radio assignments for the repeater catalogue. */
#ifndef APP_REPEATER_H
#define APP_REPEATER_H

#include "store/channels.h"

typedef enum { REPEATER_STORED, REPEATER_OCCUPIED, REPEATER_STORE_FAILED } RepeaterStore_t;

typedef struct {
	bool (*listen)(uint32_t freq);       /* zero restores the radio's current VFO */
	bool (*assign)(unsigned side, const Channel_t *preset);
	RepeaterStore_t (*save_free)(uint16_t slot, const Channel_t *preset);
	bool (*polish)(void);
} RepeaterFeature_t;

const RepeaterFeature_t *APP_Repeater(void);

typedef struct {
	bool (*seek)(uint32_t freq);                       /* preview with at least squelch 1 */
	bool (*carrier)(void);                            /* qualified carrier on the preview frequency */
	uint8_t (*request_reply)(uint32_t tx, uint16_t tone); /* guarded RF handle for an FM reply */
} RepeaterScanFeature_t;

const RepeaterScanFeature_t *APP_RepeaterScan(void);

#endif
