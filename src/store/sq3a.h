#ifndef STORE_SQ3A_H
#define STORE_SQ3A_H

#include <stdbool.h>
#include <stdint.h>
#include "store/channels.h"

#define SQ3A_PREFS_ADDR (STORE_LO + 9u * CHANNEL_SIZE)  /* SQL1 record; language at byte 4 */
#define SQ3A_REPEATER_PREFS_ADDR (STORE_LO + 17u * CHANNEL_SIZE)
#define SQ3A_STAR_PREFS_ADDR (STORE_LO + 21u * CHANNEL_SIZE) /* short star action and app shortcut */
#define SQ3A_DW_RESUME_MAX 15u
#define SQ3A_MW_RESUME_MAX 30u
#define SQ3A_MW_AUTO_MAX 120u
#define SQ3A_MW_SKIP_MAX 30u
#define SQ3A_MW_A_INTERVAL_MAX 5u
#define SQ3A_AWAKE_LED_MAX 60u
#define SQ3A_BAT_FULL_MIN 80u
#define SQ3A_SIGNAL_WINDOW_MAX 10u
#define SQ3A_BACKLIGHT_EXT_MIN 5u
#define SQ3A_BACKLIGHT_COUNT 9u

enum { SQ3A_SIGNAL_OFF, SQ3A_SIGNAL_BOTH, SQ3A_SIGNAL_S, SQ3A_SIGNAL_DBM };
enum { SQ3A_SCALE_AUTO, SQ3A_SCALE_THIN, SQ3A_SCALE_THICK };
enum { SQ3A_PULSE_OFF, SQ3A_PULSE_LED, SQ3A_PULSE_LIGHT, SQ3A_PULSE_BOTH, SQ3A_PULSE_LEGACY };
enum { SQ3A_BAT_ALERT_OFF, SQ3A_BAT_ALERT_LED, SQ3A_BAT_ALERT_BOTH, SQ3A_BAT_ALERT_SOUND };
enum { SQ3A_MW_RETURN_LAST, SQ3A_MW_RETURN_VFO_B };
enum { SQ3A_VFO_HISTORY, SQ3A_VFO_CLASSIC, SQ3A_VFO_GRAPH };
enum { SQ3A_TAGS_CLASSIC, SQ3A_TAGS_SUBTLE, SQ3A_TAGS_OFF };
enum { SQ3A_BOOT_TEXT, SQ3A_BOOT_PICTURE, SQ3A_BOOT_LOGO, SQ3A_BOOT_MAIN };

typedef struct {
	uint8_t language;
	uint8_t dtmf_rx;
	uint8_t dw_resume_s;
	uint8_t battery_full;
	uint8_t scan_preview;
	uint8_t boot_screen;              /* SQ3A_BOOT_* */
	uint8_t signal_readout;           /* SQ3A_SIGNAL_* */
	uint8_t signal_style;             /* SQ3A_SCALE_* */
	uint8_t awake_led_period;         /* seconds minus one, the menu index */
	uint8_t mw_resume_s;
	uint8_t key_tone;
	uint8_t mw_a_interval;            /* channels between A checks, minus one */
	uint8_t mw_smart;
	uint8_t menu_details;
	uint8_t awake_pulse;              /* SQ3A_PULSE_*, with LED and LIGHT as bits */
	uint8_t battery_alert;
	uint8_t signal_window;            /* 0 live, otherwise averaging window in 100 ms units */
	uint8_t daylight;
	uint8_t mw_return;
	uint8_t battery_ref;              /* factory percentage at the manual point, 0 when unset */
	uint8_t battery_ref_percent;      /* displayed percentage at the manual point */
	uint8_t mw_skip;                  /* minutes minus one */
	uint8_t backlight_extended;       /* 0 uses the stock setting, 5..8 are longer timeout choices */
	uint8_t channel_tags;            /* SQ3A_TAGS_* */
	uint8_t ble_compat;               /* paired BLE using the named static address */
	uint8_t single_view;              /* SQ3A_VFO_* */
	uint8_t mw_fast;
	uint8_t menu_by_section;
	uint8_t tot_sound;
	uint8_t menu_large;
	uint8_t vfo_background;
	uint8_t vfo_large, mic_compress, rx_level;
	uint8_t pending_watch;           /* first-install mode + 1, cleared after both settings writes */
	uint8_t mw_auto_resume_s;       /* after a manual pause, 0 keeps it paused */
} Sq3aPrefs_t;

extern Sq3aPrefs_t gSq3a;
bool SQ3A_Load(bool watch_saved);    /* true for a blank preferences record */
bool SQ3A_Save(void);
bool SQ3A_SaveAux(void);
bool SQ3A_SaveSquelch(void);

#define SQ3A_MW_BYTES ((CHANNEL_COUNT + 7u) / 8u)
typedef struct {
	uint32_t zones;                   /* selected zone slots; bits 0..23 */
	uint8_t channels[SQ3A_MW_BYTES];   /* individually selected memory slots */
	bool custom;                      /* false follows the zone selected on B */
} Sq3aMw_t;

void SQ3A_MwLoad(Sq3aMw_t *selection);
bool SQ3A_MwSave(const Sq3aMw_t *selection);

#define SQ3A_QUICK_SLOTS 10u
bool SQ3A_QuickLoad(uint32_t refs[SQ3A_QUICK_SLOTS]);
bool SQ3A_QuickSave(const uint32_t refs[SQ3A_QUICK_SLOTS]);

#define SQ3A_BT_SLOTS 8u
unsigned SQ3A_BtList(uint32_t ids[SQ3A_BT_SLOTS]);
void SQ3A_BtRemember(uint32_t id);

#endif
