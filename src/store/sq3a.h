#ifndef STORE_SQ3A_H
#define STORE_SQ3A_H

#include <stdbool.h>
#include <stdint.h>

#define SQ3A_DW_RESUME_MAX 15u
#define SQ3A_BAT_FULL_MIN 80u

typedef struct {
	uint8_t language;
	uint8_t dtmf_rx;
	uint8_t dw_resume_s;
	uint8_t battery_full;
	uint8_t multiwatch_reply;
	uint8_t scan_preview;
	uint8_t boot_picture;             /* 0 shows the editable radio name and voltage */
	uint8_t signal_readout;           /* show S-units and dBm below the receive bars */
} Sq3aPrefs_t;

extern Sq3aPrefs_t gSq3a;
void SQ3A_Load(void);
bool SQ3A_Save(void);

#endif
