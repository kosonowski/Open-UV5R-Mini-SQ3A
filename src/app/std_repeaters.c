/* Main-flash build of the same offline catalogue. The shelf build keeps its usual per-app storage. */
#include "app/userapp.h"
#include "driver/extflash.h"
#include "store/sq3a.h"

static uint32_t load_options(uint32_t key, void *data, uint32_t len)
{
	uint8_t record[CHANNEL_SIZE];
	uint32_t stored_key;
	EXTFLASH_Read(SQ3A_REPEATER_PREFS_ADDR, record, sizeof record);
	memcpy(&stored_key, record, sizeof stored_key);
	if (stored_key != key || len > sizeof record - sizeof stored_key)
		return 0;
	memcpy(data, record + sizeof stored_key, len);
	return len;
}

static uint32_t save_options_record(uint32_t key, const void *data, uint32_t len)
{
	uint8_t record[CHANNEL_SIZE] = { 0 };
	if (len > sizeof record - sizeof key)
		return 0;
	memcpy(record, &key, sizeof key);
	memcpy(record + sizeof key, data, len);
	return STORE_Put(SQ3A_REPEATER_PREFS_ADDR, record) == 0 ? len : 0;
}

static const StorageFeature_t native_store = {
	sizeof(StorageFeature_t), APPDATA_FEATURE_REV, load_options, save_options_record
};

#define APP_USER APP_STD_REPEATERS
#define SQ3A_REPEATER_STORE (&native_store)
#include "../../apps/sq3a/repeaters/repeaters.c"
