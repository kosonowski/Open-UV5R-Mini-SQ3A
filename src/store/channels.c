/* Open-UV5R-Mini: stock channel memory. See store/channels.h. */
#include "store/channels.h"
#include "store/settings.h"
#include "radio/tones.h"
#ifndef CHANNELS_HOST_TEST
#include "driver/extflash.h"
#else
void EXTFLASH_Read(uint32_t addr, uint8_t *buf, uint32_t len);
int  EXTFLASH_Erase4K(uint32_t addr);
int  EXTFLASH_Program(uint32_t addr, const uint8_t *buf, uint32_t len);
#endif

static bool bcd32(const uint8_t *p, uint32_t *out)
{
	uint32_t v = 0;

	for (int i = 3; i >= 0; i--) {
		uint8_t hi = p[i] >> 4, lo = p[i] & 15u;
		if (hi > 9 || lo > 9)
			return false;
		v = v * 100u + hi * 10u + lo;
	}
	*out = v;
	return true;
}

static uint16_t tone(const uint8_t *p)
{
	return TONE_Normalise((uint16_t)(p[0] | p[1] << 8));
}

_Static_assert(sizeof(Channel_t) == 36, "Channel_t: apps built before have this size");

static bool has_extension(const uint8_t *rec)
{
	return (uint8_t)(0x5Au ^ (uint8_t)(rec[16] + rec[17] + rec[18])) == rec[19];
}

bool CHANNEL_Decode(const uint8_t rec[CHANNEL_SIZE], Channel_t *ch)
{
	int i;

	if (rec[0] == 0xFF || !bcd32(rec, &ch->rx) || ch->rx == 0)
		return false;
	if ((rec[4] & rec[5] & rec[6] & rec[7]) == 0xFF || !bcd32(rec + 4, &ch->tx))
		ch->tx = 0;
	else if (ch->tx == 0)
		ch->tx = ch->rx;                 /* 00 00 00 00 read as simplex */
	ch->rx_tone = tone(rec + 8);
	ch->tx_tone = tone(rec + 10);
	ch->low_power = (rec[14] & 3u) != 0;
	ch->ptt_id = rec[13] & 3u;
	ch->narrow = (rec[15] & 0x40u) != 0;
	ch->scan = (rec[15] & 0x04u) != 0;
	ch->has_ext = has_extension(rec);
	ch->mode = ch->has_ext ? rec[16] : 0;
	ch->mod = ch->has_ext ? rec[17] & 3u : 0;
	ch->mode_idx = ch->has_ext ? rec[17] >> 2 & 3u : 0;
	ch->step = ch->has_ext ? rec[17] >> 4 : 0;
	ch->squelch = ch->has_ext ? rec[18] & 15u : 0;
	for (i = 0; i < 12 && rec[20 + i] && rec[20 + i] != 0xFF; i++)
		ch->name[i] = (char)(rec[20 + i] >= 0x20 && rec[20 + i] < 0x7F ? rec[20 + i] : '?');
	while (i && ch->name[i - 1] == ' ')   /* CHIRP pads names with spaces: an all-space name is no name */
		i--;
	ch->name[i] = 0;
	return true;
}

bool CHANNEL_Load(uint16_t n, Channel_t *ch)
{
	uint8_t rec[CHANNEL_SIZE];

	if (n >= CHANNEL_COUNT)
		return false;
	EXTFLASH_Read((uint32_t)n * CHANNEL_SIZE, rec, sizeof rec);
	return CHANNEL_Decode(rec, ch);
}

int8_t CHANNEL_RxCorrection(uint16_t n, uint32_t rx)
{
	uint8_t rec[20];
	uint32_t saved;

	if (n >= CHANNEL_COUNT)
		return 0;
	EXTFLASH_Read((uint32_t)n * CHANNEL_SIZE, rec, sizeof rec);
	if (!has_extension(rec) || !bcd32(rec, &saved) || saved != rx)
		return 0;
	int value = rec[18] >> 4;
	return (int8_t)(value > 8 ? value - 16 : value == 8 ? 0 : value);
}

bool CHANNEL_Filled(uint16_t n)
{
	uint8_t freq[4];
	uint32_t rx;

	if (n >= CHANNEL_COUNT)
		return false;
	EXTFLASH_Read((uint32_t)n * CHANNEL_SIZE, freq, sizeof freq);
	return freq[0] != 0xFF && bcd32(freq, &rx) && rx != 0;
}

int CHANNEL_Next(int n, int dir)
{
	for (unsigned k = 1; k <= CHANNEL_COUNT; k++) {
		int m = (n + dir * (int)k) % (int)CHANNEL_COUNT;

		if (m < 0)
			m += (int)CHANNEL_COUNT;
		if (CHANNEL_Filled((uint16_t)m))
			return m;
	}
	return -1;
}

/* ------------------------------------------------------------------------------------------- writing */
static void put_bcd32(uint8_t *p, uint32_t v)
{
	for (int i = 0; i < 4; i++) {
		uint32_t two = v % 100u;
		p[i] = (uint8_t)((two / 10u) << 4 | two % 10u);
		v /= 100u;
	}
}

void CHANNEL_Encode(uint8_t rec[CHANNEL_SIZE], const Channel_t *ch, const uint8_t old[CHANNEL_SIZE])
{
	int i;

	for (i = 0; i < (int)CHANNEL_SIZE; i++)
		rec[i] = old && old[0] != 0xFF ? old[i] : 0x00;      /* bytes we don't model are kept (signal code etc.) */
	put_bcd32(rec, ch->rx);
	if (ch->tx)
		put_bcd32(rec + 4, ch->tx);
	else
		rec[4] = rec[5] = rec[6] = rec[7] = 0xFF;            /* receive only */
	rec[8] = (uint8_t)ch->rx_tone;
	rec[9] = (uint8_t)(ch->rx_tone >> 8);
	rec[10] = (uint8_t)ch->tx_tone;
	rec[11] = (uint8_t)(ch->tx_tone >> 8);
	rec[13] = (uint8_t)((rec[13] & ~3u) | (ch->ptt_id & 3u));
	rec[14] = (uint8_t)((rec[14] & ~3u) | (ch->low_power ? 1u : 0u));
	rec[15] = (uint8_t)((rec[15] & ~0x44u) | (ch->narrow ? 0x40u : 0u) | (ch->scan ? 0x04u : 0u));
	if (ch->has_ext) {
		uint8_t correction = has_extension(rec) ? rec[18] & 0xF0u : 0;
		rec[16] = ch->mode;
		rec[17] = (uint8_t)((ch->mod & 3u) | (ch->mode_idx & 3u) << 2 | (ch->step & 15u) << 4);
		rec[18] = (uint8_t)(correction | (ch->squelch & 15u));
		rec[19] = (uint8_t)(0x5Au ^ (uint8_t)(rec[16] + rec[17] + rec[18]));
	}
	for (i = 0; i < 12; i++) {
		char c = ch->name[i];
		rec[20 + i] = (uint8_t)(c ? c : 0);
		if (!c) {
			for (i++; i < 12; i++)
				rec[20 + i] = 0;
			break;
		}
	}
}

#if SETTINGS_ENABLE_SAVE
bool gStoreWritten;
/* One 4 KB sector holds 128 records. A record that only clears bits (an empty slot being filled) is programmed in
 * place; anything else reads the sector, erases it and writes it back, then reads the record back to check. */
static uint8_t s_sec[4096];

static int store_put(uint32_t a, const uint8_t *data, unsigned len)
{
	uint32_t base = a & ~0xFFFu;
	uint8_t part[CHANNEL_SIZE];
	bool clear_only = true, changed = false;

	for (unsigned off = 0; off < len; off += sizeof part) {
		unsigned n = len - off < sizeof part ? len - off : sizeof part;
		EXTFLASH_Read(a + off, part, n);
		for (unsigned i = 0; i < n; i++) {
			changed |= part[i] != data[off + i];
			clear_only &= (part[i] & data[off + i]) == data[off + i];
		}
	}
	if (!changed)
		return 0;
	if (clear_only) {
		if (EXTFLASH_Program(a, data, len))
			return -1;
	} else {
		EXTFLASH_Read(base, s_sec, sizeof s_sec);
		for (unsigned i = 0; i < len; i++)
			s_sec[a - base + i] = data[i];
		if (EXTFLASH_Erase4K(base) || EXTFLASH_Program(base, s_sec, sizeof s_sec))
			return -1;
	}
	for (unsigned off = 0; off < len; off += sizeof part) {
		unsigned n = len - off < sizeof part ? len - off : sizeof part;
		EXTFLASH_Read(a + off, part, n);
		for (unsigned i = 0; i < n; i++)
			if (part[i] != data[off + i])
				return -1;
	}
	gStoreWritten = true;
	return 0;
}

int STORE_Put(uint32_t a, const uint8_t rec[CHANNEL_SIZE])
{
	if ((a & 31u) || (a >= CHANNEL_COUNT * CHANNEL_SIZE && (a < STORE_LO || a >= STORE_HI)))
		return -1;
	return store_put(a, rec, CHANNEL_SIZE);
}

int STORE_PutSettings(uint32_t a, const uint8_t *data, unsigned len)
{
	if (a < STORE_LO || a >= STORE_HI || !len || len > STORE_HI - a)
		return -1;
	return store_put(a, data, len);
}

int CHANNEL_Save(uint16_t n, const Channel_t *ch)
{
	uint8_t old[CHANNEL_SIZE], rec[CHANNEL_SIZE];

	if (n >= CHANNEL_COUNT || !ch->rx)
		return -1;
	EXTFLASH_Read((uint32_t)n * CHANNEL_SIZE, old, sizeof old);
	CHANNEL_Encode(rec, ch, old);
	return STORE_Put((uint32_t)n * CHANNEL_SIZE, rec);
}

int CHANNEL_SaveTx(uint16_t n, uint32_t rx, uint32_t previous, uint32_t tx)
{
	Channel_t ch;
	uint8_t b[4];
	if (!tx || tx > 99999999u || !previous || !CHANNEL_Load(n, &ch) || ch.rx != rx || ch.tx != previous)
		return -1;
	if (tx == previous)
		return 0;
	put_bcd32(b, tx);
	return store_put((uint32_t)n * CHANNEL_SIZE + 4u, b, sizeof b);
}

int CHANNEL_Delete(uint16_t n)
{
	uint8_t rec[CHANNEL_SIZE];

	for (unsigned i = 0; i < CHANNEL_SIZE; i++)
		rec[i] = 0xFF;                                       /* empty, as stock and CHIRP leave it */
	return n < CHANNEL_COUNT ? STORE_Put((uint32_t)n * CHANNEL_SIZE, rec) : -1;
}
#endif
