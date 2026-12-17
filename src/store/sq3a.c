#include "store/sq3a.h"
#include "driver/extflash.h"
#include "radio/radio.h"
#include "store/channels.h"
#include "store/settings.h"

#define MW_REC   (STORE_LO + 10u * CHANNEL_SIZE)
#define MW_PAYLOAD (8u + SQ3A_MW_BYTES)
#define QUICK_REC (STORE_LO + 15u * CHANNEL_SIZE)
#define QUICK_PAYLOAD (4u + 4u * SQ3A_QUICK_SLOTS)
#define AUX_REC (STORE_LO + 18u * CHANNEL_SIZE) /* S-meter style, manual Multiwatch resume */
#define BT_REC (STORE_LO + 19u * CHANNEL_SIZE)
#define RX_SQL_REC (STORE_LO + 22u * CHANNEL_SIZE)
typedef struct { uint32_t id, inverted; } BtRecord_t;
#define SCALE_TAG 0xA0u                 /* low bits carry SQ3A_SCALE_*; erased flash is 0xff */
_Static_assert(MW_REC + MW_PAYLOAD + 2u <= QUICK_REC, "Multiwatch overlaps quick menu");
_Static_assert(QUICK_REC + QUICK_PAYLOAD + 2u <= SQ3A_REPEATER_PREFS_ADDR, "quick menu overlaps repeater settings");
_Static_assert(SQ3A_REPEATER_PREFS_ADDR + CHANNEL_SIZE <= AUX_REC, "repeater settings overlap auxiliary preferences");
_Static_assert(AUX_REC + CHANNEL_SIZE <= BT_REC, "auxiliary preferences overlap Bluetooth history");
_Static_assert(BT_REC + sizeof(BtRecord_t) * SQ3A_BT_SLOTS <= SQ3A_STAR_PREFS_ADDR, "Bluetooth history overlaps star settings");
_Static_assert(SQ3A_STAR_PREFS_ADDR + 3u <= RX_SQL_REC, "Star settings overlap receive settings");
_Static_assert(RX_SQL_REC + CHANNEL_SIZE <= STORE_HI, "Receive settings outside settings area");
_Static_assert(sizeof(RadioSquelch_t) == 10, "Receive settings record format");

#ifndef DEFAULT_LANGUAGE
#define DEFAULT_LANGUAGE 0
#endif
#ifndef DEFAULT_BOOT_SCREEN
#define DEFAULT_BOOT_SCREEN 0
#endif
#ifndef DEFAULT_S_METER
#define DEFAULT_S_METER SQ3A_SIGNAL_S
#endif
#ifndef DEFAULT_VFO_ICONS
#define DEFAULT_VFO_ICONS SQ3A_TAGS_OFF
#endif
#ifndef DEFAULT_WATCH_MODE
#define DEFAULT_WATCH_MODE 0
#endif
_Static_assert(DEFAULT_LANGUAGE == 0 || DEFAULT_LANGUAGE == 1, "bad default language");
_Static_assert(DEFAULT_BOOT_SCREEN >= SQ3A_BOOT_TEXT && DEFAULT_BOOT_SCREEN <= SQ3A_BOOT_MAIN,
               "bad default startup screen");
_Static_assert(DEFAULT_S_METER >= SQ3A_SIGNAL_OFF && DEFAULT_S_METER <= SQ3A_SIGNAL_DBM, "bad default S-meter");
_Static_assert(DEFAULT_VFO_ICONS >= SQ3A_TAGS_CLASSIC && DEFAULT_VFO_ICONS <= SQ3A_TAGS_OFF, "bad default VFO icons");
_Static_assert(DEFAULT_WATCH_MODE >= 0 && DEFAULT_WATCH_MODE <= 4, "bad default watch mode");

Sq3aPrefs_t gSq3a = {
	.language = DEFAULT_LANGUAGE, .boot_screen = DEFAULT_BOOT_SCREEN,
	.dtmf_rx = 1, .dw_resume_s = 5, .battery_full = 100, .scan_preview = 1,
	.signal_readout = DEFAULT_S_METER, .channel_tags = DEFAULT_VFO_ICONS,
	.awake_led_period = 4, .mw_resume_s = 5, .menu_details = 1,
	.awake_pulse = SQ3A_PULSE_LED, .battery_alert = SQ3A_BAT_ALERT_LED,
	.signal_window = 5, .backlight_extended = SQ3A_BACKLIGHT_EXT_MIN,  /* 500 ms, 30 s */
	.single_view = SQ3A_VFO_GRAPH, .menu_by_section = 1, .mw_skip = 2, .tot_sound = 1,
};

/* Tag, ten one-byte settings and CRC. Older firmware leaves this settings slot alone. */
#define RX_SQL_PAYLOAD (2u + sizeof(RadioSquelch_t))

static void load_squelch(void)
{
	uint8_t r[RX_SQL_PAYLOAD + 2u];
	EXTFLASH_Read(RX_SQL_REC, r, sizeof r);
	if (r[0] != 'R' || r[1] != '1' ||
	    SETTINGS_Crc16(r, RX_SQL_PAYLOAD) != (uint16_t)(r[RX_SQL_PAYLOAD] | r[RX_SQL_PAYLOAD + 1u] << 8))
		return;
	const RadioSquelch_t cfg = { r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9], r[10], r[11] };
	if (cfg.custom <= 1u && cfg.ctcss_cut < 15u && cfg.noise_cut < 15u && cfg.dip_cut < 25u &&
	    cfg.dip_db < 15u && cfg.open < 25u && cfg.close < 50u && cfg.tone_close < 50u && cfg.restore <= 20u && cfg.noise_trim <= 16u)
		gRadioSql = cfg;
}

bool SQ3A_SaveSquelch(void)
{
#if SETTINGS_ENABLE_SAVE
	uint8_t r[RX_SQL_PAYLOAD + 2u] = { 'R', '1', gRadioSql.custom, gRadioSql.ctcss_cut,
	    gRadioSql.noise_cut, gRadioSql.dip_cut, gRadioSql.dip_db, gRadioSql.open, gRadioSql.close,
	    gRadioSql.tone_close, gRadioSql.restore, gRadioSql.noise_trim };
	uint16_t crc = SETTINGS_Crc16(r, RX_SQL_PAYLOAD);
	r[RX_SQL_PAYLOAD] = (uint8_t)crc;
	r[RX_SQL_PAYLOAD + 1u] = (uint8_t)(crc >> 8);
	return STORE_PutSettings(RX_SQL_REC, r, sizeof r) == 0;
#else
	return true;
#endif
}

bool SQ3A_Load(bool watch_saved)
{
	load_squelch();
	uint8_t aux[2];
	EXTFLASH_Read(AUX_REC, aux, sizeof aux);
	uint8_t style = aux[0] - SCALE_TAG;
	gSq3a.signal_style = style <= SQ3A_SCALE_THICK ? style : SQ3A_SCALE_AUTO;
	gSq3a.mw_auto_resume_s = aux[1] <= SQ3A_MW_AUTO_MAX ? aux[1] : 0;

	uint8_t r[32];
	EXTFLASH_Read(SQ3A_PREFS_ADDR, r, sizeof r);
	if (r[0] != 'S' || r[1] != 'Q' || r[2] != 'L' || r[3] != '1') {
		for (unsigned i = 0; i < sizeof r; i++)
			if (r[i] != 0xffu)
				return false;
		gSq3a.pending_watch = watch_saved ? 0u : DEFAULT_WATCH_MODE;
		return true;
	}
	/* The original language record zero-filled bytes 5 and 6. These defaults also apply to that record. */
	gSq3a.language = r[4] == 1;
	gSq3a.dtmf_rx = r[5] != 1;
	if (r[6] && r[6] <= SQ3A_DW_RESUME_MAX + 1u)
		gSq3a.dw_resume_s = (uint8_t)(r[6] - 1u);
	if (r[7] >= SQ3A_BAT_FULL_MIN && r[7] <= 100u)
		gSq3a.battery_full = r[7];
	/* 0 and 1 predate menu numbering. The upper nibble is a pending first-install watch mode. */
	uint8_t menu = r[8] >> 4 <= 4 ? r[8] : 0;
	gSq3a.menu_by_section = (menu & 2u) != 0;
	gSq3a.tot_sound = (menu & 4u) == 0;
	gSq3a.menu_large = (menu & 8u) != 0;
	gSq3a.pending_watch = menu >> 4;
	gSq3a.scan_preview = r[9] != 1;
	gSq3a.boot_screen = r[10] <= SQ3A_BOOT_MAIN ? r[10] : SQ3A_BOOT_TEXT;
	gSq3a.signal_readout = r[11] == 1 ? SQ3A_SIGNAL_OFF : SQ3A_SIGNAL_BOTH;
	if (r[12] == SQ3A_SIGNAL_S || r[12] == SQ3A_SIGNAL_DBM)
		gSq3a.signal_readout = r[12];
	/* Keep the S-meter mode readable by older versions: byte 11 must stay 1 when the meter is off. */
	gSq3a.vfo_background = r[11] == 2u || (r[11] == 1u && r[12] == 0x80u);
	if (r[13] && r[13] <= SQ3A_AWAKE_LED_MAX)
		gSq3a.awake_led_period = (uint8_t)(r[13] - 1u);
	if (r[14] && r[14] <= SQ3A_MW_RESUME_MAX + 1u)
		gSq3a.mw_resume_s = (uint8_t)(r[14] - 1u);
	gSq3a.key_tone = r[15] == 1;
	gSq3a.mw_a_interval = r[16] < SQ3A_MW_A_INTERVAL_MAX ? r[16] : 0;
	gSq3a.mw_smart = r[17] == 1;
	/* Low two bits keep the legacy menu format; zero is the default in old records. */
	gSq3a.menu_details = (r[18] & 3u) != 1u;
	if (r[18] < 32u) {
		gSq3a.vfo_large = r[18] >> 2 & 1u;
		gSq3a.mic_compress = r[18] >> 3 & 1u;
		gSq3a.rx_level = r[18] >> 4 & 1u;
	}
	gSq3a.awake_pulse = r[19] && r[19] <= SQ3A_PULSE_LEGACY ? (uint8_t)(r[19] - 1u) : SQ3A_PULSE_LEGACY;
	gSq3a.battery_alert = r[20] <= SQ3A_BAT_ALERT_SOUND ? r[20] : SQ3A_BAT_ALERT_LED;
	gSq3a.signal_window = r[21] <= SQ3A_SIGNAL_WINDOW_MAX ? r[21] : 0;
	gSq3a.daylight = r[22] == 1;
	gSq3a.mw_return = r[23] == 1 ? SQ3A_MW_RETURN_VFO_B : SQ3A_MW_RETURN_LAST;
	if (r[24] && r[24] < gSq3a.battery_full && r[25] < 100u) {
		gSq3a.battery_ref = r[24];
		gSq3a.battery_ref_percent = r[25];
	}
	if (r[26] && r[26] <= SQ3A_MW_SKIP_MAX)
		gSq3a.mw_skip = (uint8_t)(r[26] - 1u);
	gSq3a.backlight_extended = r[27] >= SQ3A_BACKLIGHT_EXT_MIN && r[27] < SQ3A_BACKLIGHT_COUNT ? r[27] : 0;
	gSq3a.channel_tags = r[28] <= SQ3A_TAGS_OFF ? r[28] : SQ3A_TAGS_CLASSIC;
	gSq3a.ble_compat = r[29] == 1;
	gSq3a.single_view = r[30] <= SQ3A_VFO_GRAPH ? r[30] : SQ3A_VFO_HISTORY;
	gSq3a.mw_fast = r[31] == 1;
	return false;
}

bool SQ3A_Save(void)
{
#if SETTINGS_ENABLE_SAVE
	uint8_t meter = gSq3a.signal_readout, highlight = gSq3a.vfo_background;
	const uint8_t r[CHANNEL_SIZE] = { 'S', 'Q', 'L', '1', gSq3a.language, !gSq3a.dtmf_rx,
	                                 (uint8_t)(gSq3a.dw_resume_s + 1u), gSq3a.battery_full,
	                                 (uint8_t)(gSq3a.menu_by_section * 2u + !gSq3a.tot_sound * 4u +
	                                           gSq3a.menu_large * 8u + (gSq3a.pending_watch << 4)),
	                                 !gSq3a.scan_preview, gSq3a.boot_screen,
	                                 meter ? 2u * highlight : 1u, meter ? meter : 0x80u * highlight,
	                                 (uint8_t)(gSq3a.awake_led_period + 1u),
	                                 (uint8_t)(gSq3a.mw_resume_s + 1u), gSq3a.key_tone,
	                                 gSq3a.mw_a_interval, gSq3a.mw_smart,
	                                 (uint8_t)(gSq3a.menu_details + 1u + 4u * gSq3a.vfo_large +
	                                           8u * gSq3a.mic_compress + 16u * gSq3a.rx_level),
	                                 (uint8_t)(gSq3a.awake_pulse + 1u), gSq3a.battery_alert, gSq3a.signal_window,
	                                 gSq3a.daylight, gSq3a.mw_return, gSq3a.battery_ref, gSq3a.battery_ref_percent,
	                                 (uint8_t)(gSq3a.mw_skip + 1u), gSq3a.backlight_extended, gSq3a.channel_tags, gSq3a.ble_compat,
	                                 gSq3a.single_view, gSq3a.mw_fast };
	return STORE_Put(SQ3A_PREFS_ADDR, r) == 0;
#else
	return true;
#endif
}

bool SQ3A_SaveAux(void)
{
#if SETTINGS_ENABLE_SAVE
	const uint8_t aux[] = { SCALE_TAG | gSq3a.signal_style, gSq3a.mw_auto_resume_s };
	return STORE_PutSettings(AUX_REC, aux, sizeof aux) == 0;
#else
	return true;
#endif
}

/* Separate from SQL1. The CRC covers the mode, selected zones and channel bits. */
void SQ3A_MwLoad(Sq3aMw_t *selection)
{
	uint8_t r[MW_PAYLOAD + 2u];
	*selection = (Sq3aMw_t){ 0 };
	EXTFLASH_Read(MW_REC, r, sizeof r);
	if (r[0] != 'S' || r[1] != 'M' || r[2] != 'W' || r[3] != '1' || r[4] != 1 ||
	    SETTINGS_Crc16(r, MW_PAYLOAD) != (uint16_t)(r[MW_PAYLOAD] | r[MW_PAYLOAD + 1u] << 8))
		return;
	selection->custom = true;
	selection->zones = r[5] | (uint32_t)r[6] << 8 | (uint32_t)r[7] << 16;
	for (unsigned i = 0; i < SQ3A_MW_BYTES; i++)
		selection->channels[i] = r[8u + i];
}

bool SQ3A_MwSave(const Sq3aMw_t *selection)
{
#if SETTINGS_ENABLE_SAVE
	uint8_t r[MW_PAYLOAD + 2u] = { 'S', 'M', 'W', '1', selection->custom, (uint8_t)selection->zones,
	                               (uint8_t)(selection->zones >> 8), (uint8_t)(selection->zones >> 16) };
	for (unsigned i = 0; i < SQ3A_MW_BYTES; i++)
		r[8u + i] = selection->channels[i];
	uint16_t crc = SETTINGS_Crc16(r, MW_PAYLOAD);
	r[MW_PAYLOAD] = (uint8_t)crc;
	r[MW_PAYLOAD + 1u] = (uint8_t)(crc >> 8);
	return STORE_PutSettings(MW_REC, r, sizeof r) == 0;
#else
	(void)selection;
	return false;
#endif
}

bool SQ3A_QuickLoad(uint32_t refs[SQ3A_QUICK_SLOTS])
{
	uint8_t r[QUICK_PAYLOAD + 2u];
	EXTFLASH_Read(QUICK_REC, r, sizeof r);
	if (r[0] != 'Q' || r[1] != 'M' || r[2] != 'N' || r[3] != '1' ||
	    SETTINGS_Crc16(r, QUICK_PAYLOAD) != (uint16_t)(r[QUICK_PAYLOAD] | r[QUICK_PAYLOAD + 1u] << 8))
		return false;
	for (unsigned i = 0; i < SQ3A_QUICK_SLOTS; i++) {
		const uint8_t *p = r + 4u + 4u * i;
		refs[i] = p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
	}
	return true;
}

bool SQ3A_QuickSave(const uint32_t refs[SQ3A_QUICK_SLOTS])
{
#if SETTINGS_ENABLE_SAVE
	uint8_t r[QUICK_PAYLOAD + 2u] = { 'Q', 'M', 'N', '1' };
	for (unsigned i = 0; i < SQ3A_QUICK_SLOTS; i++)
		for (unsigned j = 0; j < 4u; j++)
			r[4u + 4u * i + j] = (uint8_t)(refs[i] >> (8u * j));
	uint16_t crc = SETTINGS_Crc16(r, QUICK_PAYLOAD);
	r[QUICK_PAYLOAD] = (uint8_t)crc;
	r[QUICK_PAYLOAD + 1u] = (uint8_t)(crc >> 8);
	return STORE_PutSettings(QUICK_REC, r, sizeof r) == 0;
#else
	(void)refs;
	return false;
#endif
}

static bool bt_record_valid(const BtRecord_t *record)
{
	return record->id && record->inverted == ~record->id;
}

unsigned SQ3A_BtList(uint32_t ids[SQ3A_BT_SLOTS])
{
	BtRecord_t records[SQ3A_BT_SLOTS];
	unsigned count = 0;
	EXTFLASH_Read(BT_REC, (uint8_t *)records, sizeof records);
	for (unsigned i = 0; i < SQ3A_BT_SLOTS; i++)
		if (bt_record_valid(&records[i]))
			ids[count++] = records[i].id;
	return count;
}

void SQ3A_BtRemember(uint32_t id)
{
#if SETTINGS_ENABLE_SAVE
	BtRecord_t records[SQ3A_BT_SLOTS];
	unsigned slot = SQ3A_BT_SLOTS;
	if (!id)
		return;
	EXTFLASH_Read(BT_REC, (uint8_t *)records, sizeof records);
	for (unsigned i = 0; i < SQ3A_BT_SLOTS; i++) {
		if (records[i].id == id && bt_record_valid(&records[i]))
			return;
		if (slot == SQ3A_BT_SLOTS && records[i].id == UINT32_MAX && records[i].inverted == UINT32_MAX)
			slot = i;
	}
	/* Append only. A BT connection cannot cause the shared settings sector to be erased. */
	if (slot < SQ3A_BT_SLOTS) {
		const BtRecord_t record = { id, ~id };
		STORE_PutSettings(BT_REC + slot * sizeof record, (const uint8_t *)&record, sizeof record);
	}
#else
	(void)id;
#endif
}
