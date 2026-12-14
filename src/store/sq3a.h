#ifndef STORE_SQ3A_H
#define STORE_SQ3A_H

#include <stdbool.h>
#include <stdint.h>

#define SQ3A_DW_RESUME_MAX 15u

typedef struct {
	uint8_t language;
	uint8_t dtmf_rx;
	uint8_t dw_resume_s;
} Sq3aPrefs_t;

extern Sq3aPrefs_t gSq3a;
void SQ3A_Load(void);
bool SQ3A_Save(void);

#endif
