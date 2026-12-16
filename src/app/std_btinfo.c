/* UV-5R-Mini-Apps feb35944acd9829b64df3518bbebba12ce153145, btinfo/btinfo.c. Licence: apps/sq3a/localization/LICENSE-UV5R-Mini-Apps.md. */
#define APP_USER APP_STD_BTINFO
/* Open-UV5R-Mini: BT INFO (ENABLE_APP_BTINFO), after Flipper Zero's Bluetooth settings page: MENU -> APPS -> BT INFO.
 * What the linked Bluetooth backend can do (bt/bt.h BT_Caps), whether a link is up, the radio's own address if the
 * backend knows it, and the first bytes of the stock firmware's Bluetooth info area (BTIF, flash 0xFE000 on both kinds),
 * read only, raw, as stored. Refreshed every second; any key goes back.
 * UP/DOWN change between the current connection, the saved bonds and controller diagnostics. */
#include "app/userapp.h"
#define APP_BT 1                         /* under BLUETOOTH, the link lent to it */
#include "app/app.h"
#include "bt/bt.h"
#include "driver/flash.h"
#include "platform/jl_sdk/bt_le.h"
#include "store/sq3a.h"
#include "ui/screen_apps.h"

#define BTIF_ADDR 0xFE000u               /* NRF and NRFB alike (their app-area directories) */

static struct {
	UiInfo_t p;
	char     caps[13], scan[13], link[13], addr[13], btif0[13], btif1[13], stack[13];
	char pair[SQ3A_BT_SLOTS][10], number[SQ3A_BT_SLOTS][3];
	uint32_t drawn_at;
	uint8_t page;
	bool repaint;
} S __attribute__((section(".ram2.btinfo")));

static char *put(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }

static char *hex(char *o, const uint8_t *b, unsigned n)
{
	static const char H[] = "0123456789ABCDEF";
	for (unsigned i = 0; i < n; i++) {
		*o++ = H[b[i] >> 4];
		*o++ = H[b[i] & 15];
	}
	*o = 0;
	return o;
}

static void fill_diagnostics(void)
{
	uint8_t c = BT_Caps(), a[6];
	char *o;

	o = S.caps;
	*o = 0;
	if (!c)
		put(o, "NONE");
	if (c & BT_CAP_SPP)
		o = put(o, "SPP ");
	if (c & BT_CAP_LE_DATA)
		o = put(o, "BLE ");
	if (c & BT_CAP_HID)
		o = put(o, "HID");
	o = S.scan;
	*o = 0;
	if (c & BT_CAP_LE_SCAN)
		o = put(o, "SCAN ");
	if (c & BT_CAP_LE_ADV)
		o = put(o, "ADVERTISE");
	if (!(c & (BT_CAP_LE_SCAN | BT_CAP_LE_ADV)))
		put(o, "-");
	put(S.link, !BT_IsAvailable() ? "-" : BT_IsConnected() ? "CONNECTED" : "WAITING");
#if BT_LE_ENABLE
	/* the BLE backend: OFF, how far its start got (1-5) if it stopped there, or ON and the events it has sent */
	if (!gBtLe.step)
		put(S.stack, "OFF");
	else if (gBtLe.step == 6) {
		o = put(S.stack, "ON EV ");
		APPS_PutInt(o, (int)(gBtLe.events % 100000u));
	} else {
		o = put(S.stack, "STEP ");
		APPS_PutInt(o, gBtLe.step);
	}
#else
	put(S.stack, "NOT BUILT");
#endif
	if (BT_GetAddress(a))
		hex(S.addr, a, 6);
	else
		put(S.addr, "UNKNOWN");
}

static void read_btif(void)
{
	uint8_t b[10];
	uint32_t e = FLASH_Read(BTIF_ADDR, b, sizeof b);

	if (e == FLASH_OK) {
		hex(S.btif0, b, 6);
		hex(S.btif1, b + 6, 4);
	} else {                             /* driver/flash.h: E1 continuous-read mode, E2 time-out */
		b[0] = (uint8_t)(e >> 24);
		hex(put(S.btif0, "READ ERR "), b, 1);
		S.btif1[0] = 0;
	}
}

static void diagnostics(void)
{
	S.p.title = "BT INFO";
	S.p.label[0] = "BACKEND";  S.p.value[0] = BT_Backend();
	S.p.label[1] = "LINKS";    S.p.value[1] = S.caps;
	S.p.label[2] = "BLE";      S.p.value[2] = S.scan;
	S.p.label[3] = "LINK";     S.p.value[3] = S.link;
	S.p.label[4] = "ADDRESS";  S.p.value[4] = S.addr;
	S.p.label[5] = "BTIF 0-5"; S.p.value[5] = S.btif0;
	S.p.label[6] = "BTIF 6-9"; S.p.value[6] = S.btif1;
	S.p.label[7] = "CONTROL";  S.p.value[7] = S.stack;
	fill_diagnostics();
}

static void put_id(char *out, uint32_t id)
{
	uint8_t bytes[4] = { (uint8_t)(id >> 24), (uint8_t)(id >> 16), (uint8_t)(id >> 8), (uint8_t)id };
	hex(out, bytes, sizeof bytes);
}

static void link_status(void)
{
	BtLeLinkInfo_t link;
	APP_BtDevices(&link, 0);
	S.p.title = "ACTIVE LINKS";
	S.p.label[0] = "LINK";
	S.p.value[0] = !(link.flags & BTLE_LINK_ACTIVE) ? "NO LINK" :
	              link.flags & BTLE_LINK_CLOSING ? "CLOSING" :
	              link.flags & BTLE_LINK_READY ? "CONNECTED" : "WAITING";
	S.p.label[2] = "ADDRESS";
	S.p.value[2] = S.addr;
	S.p.label[3] = "SECURITY";
	S.p.value[3] = link.flags & BTLE_LINK_ENCRYPTED ? "ENCRYPTED" : "-";
	S.p.label[4] = "ID";
	S.p.value[4] = S.pair[0];
	put(S.addr, "-");
	put(S.pair[0], "-");
	if (link.flags & BTLE_LINK_ACTIVE)
		hex(S.addr, link.addr, sizeof link.addr);
	if (link.bond_id)
		put_id(S.pair[0], link.bond_id);
}

static void paired_devices(void)
{
	BtLeLinkInfo_t link;
	uint32_t ids[SQ3A_BT_SLOTS];
	unsigned count = APP_BtDevices(&link, ids);
	S.p.title = "PAIRED DEVICES";
	S.p.label[0] = "BONDS";
	APPS_PutInt(S.link, (int)count);
	S.p.value[0] = S.link;
	for (unsigned i = 0; i < SQ3A_BT_SLOTS; i++) {
		char *number = S.number[i];
		number[0] = i < count ? (char)('1' + i) : ' ';
		number[1] = ' ';
		number[2] = 0;
		S.p.label[i + 1] = number;
		S.p.value[i + 1] = S.pair[i];
		S.pair[i][0] = 0;
		if (i < count) {
			S.pair[i][0] = ids[i] == link.bond_id ? '>' : ' ';
			put_id(S.pair[i] + 1, ids[i]);
		}
	}
}

static void enter(void)
{
	S.page = (uint8_t)APP_BtDevices(0, 0);
	S.repaint = true;
	S.drawn_at = 0;
	read_btif();
}

static void leave(void) {}

static AppsResult_t key(KEY_Code_t k)
{
	if (k == KEY_EXIT)
		return APPS_EXIT;
	if (k == KEY_UP || k == KEY_DOWN) {
		S.page = (uint8_t)((S.page + (k == KEY_DOWN ? 1u : 2u)) % 3u);
		S.repaint = true;
	}
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	if (gAppsUptimeMs - S.drawn_at >= 500u || full || S.repaint) {
		S.drawn_at = gAppsUptimeMs;
		for (unsigned i = 0; i < UI_INFO_ROWS; i++)
			S.p.label[i] = S.p.value[i] = 0;
		S.p.hint = "UP/DOWN  EXIT";
		if (!S.page)
			link_status();
		else if (S.page == 1)
			paired_devices();
		else
			diagnostics();
		UI_InfoDraw(&S.p, full || S.repaint);
		S.repaint = false;
	}
	return APPS_STAY;
}

USER_APP_FULL("BT INFO", enter, key, tick, leave, false, false, "UP/DN  PAGES\nEXIT  BACK", 0);
