/* The BLE backend's serial link on the PC (src/platform/jl_sdk/bt_le.c with the real GATT server and pairing, a pretend controller):
 * a burst of packets between two ticks is kept whole, and the connection is asked to be fast while much goes over it and slow after;
 * and the check of received packets: the counter is put right after one that came twice or never.
 *
 *   gcc -std=c11 -DBT_LE_ENABLE=1 -DENABLE_BT_LE=1 -Isrc -Wno-attributes -o build/btrate_host tests/btrate_host.c src/bt/gatt.c src/bt/smp.c && build/btrate_host */
#include <stdio.h>
#include <string.h>
#include "platform/jl_sdk/bt_le.c"

static uint32_t now;
static unsigned req_fast, req_slow, frees, got;
static unsigned security_requests, auth_errors, disconnects;
static int bad;
static uint8_t last[256];

uint32_t SYSTEM_Ms(void) { return now; }
void ll_hci_private_free_dma_rx(const uint8_t *p) { (void)p; frees++; }
int le_hci_send_acl_packet(const uint8_t *p, uint16_t n)
{
	uint8_t back[7] = { 0x13, 5, 1, p[0], p[1] & 0x0F, 1, 0 };   /* Number Of Completed Packets: at once */
	if (n == 10 && p[6] == 6 && p[8] == 0x0B)
		security_requests++;
	if (n == 13 && p[6] == 4 && p[8] == 0x01 && p[12] == 0x05)
		auth_errors++;
	if (n >= 20 && p[6] == 5 && p[8] == 0x12) {           /* L2CAP signalling, Connection Parameter Update Request */
		unsigned lo = p[12] | p[13] << 8, hi = p[14] | p[15] << 8;
		if (lo == 12 && hi == 12) req_fast++;
		else if (lo == 24 && hi == 40) req_slow++;
		else bad++;
	}
	hci_packet_handler(4, back, sizeof back);
	return 0;
}
int ll_hci_disconnect(uint16_t handle, uint8_t reason)
{
	if (handle == 0x40 && reason == 0x13)
		disconnects++;
	else
		bad++;
	return 0;
}

uint8_t __btram_data_start[4], __btram_data_end[4], __btram_data_load[4], __btram_bss_start[4], __btram_bss_end[4], __btram_heap_start[4], __btram_heap_end[4];
int config_btctler_le_roles, config_btctler_le_hw_nums;
char gRadioName[16] = "TEST";
int os_taskq_pend(const char *t, int *m, int n) { (void)t; (void)m; (void)n; return 0; }
void hci_controller_run_loop(void) { }
uint8_t CALIB_Byte(uint16_t a) { (void)a; return 0; }
uint32_t FLASH_Read(uint32_t a, uint8_t *b, uint32_t n) { (void)a; memset(b, 0, n); return n; }

/* the library's decryption: the first byte of the key is the sum, the counter (low byte) is in the check, the plain text is the packet */
void __real_ccm_memory_v2(const uint8_t *key, const uint8_t *nonce, const uint8_t *aad, uint32_t aad_len, uint8_t *out, uint32_t len,
                          const uint8_t *in, uint8_t *mic, uint32_t mic_len, uint32_t decrypt)
{
	(void)aad; (void)aad_len; (void)mic_len; (void)decrypt;
	memcpy(out, in, len);
	for (int i = 0; i < 4; i++)
		mic[i] = (uint8_t)(nonce[i] ^ key[0]);
}

static struct { uint32_t count, iv[2]; uint8_t key[16]; } inst;   /* as in the library's link: the counter 12 bytes before the key */

/* a packet the phone sent with counter c, as le_hw_upload_data hands it over: what the radio makes of it, 0 = thrown away */
static int packet(uint32_t c)
{
	uint8_t in[14] = { 10, 11, 12, 13, 14, 15, 16, 17, 18, 19 }, out[10], mic[16], nonce[13] = { 0 };

	for (int i = 0; i < 4; i++) {
		in[10 + i] = (uint8_t)((uint8_t)(c >> 8 * i) ^ inst.key[0]);
		nonce[i] = (uint8_t)(inst.count >> 8 * i);
	}
	inst.count++;                            /* the library counts first */
	__wrap_ccm_memory_v2(inst.key, nonce, nonce, 1, out, 10, in, mic, 4, 1);
	return out[0] == 10 && out[9] == 19 ? 1 : out[0] == 0xFF && out[9] == 0xFF ? 0 : -1;
}

/* the rest of the controller: nothing */
__asm__(".text\n"
	".globl bt_max_pwr_set, bt_pll_para, btctrler_task_init, BTGLUE_QueueReset, BTGLUE_TimersReset, BTGLUE_TimersRun, dev_hci_set_event_mask\n"
	".globl FMGLUE_BtHeap, hci_controller_destory, hci_controller_init, hci_transport_h4_controller_instance, IRQ_Free, IRQ_GlobalOn, IRQ_Init\n"
	".globl le_controller_set_mac, le_controller_set_random_mac, ll_event_handler, ll_hci_adv_enable, ll_hci_adv_scan_response_set_data\n"
	".globl ll_hci_adv_set_data, ll_hci_adv_set_params, ll_hci_cmd_handler, ll_hci_long_term_key_request_nagative_reply\n"
	".globl ll_hci_long_term_key_request_reply, ll_hci_scan_enable, ll_hci_scan_set_params, ll_hci_set_event_mask\n"
	"bt_max_pwr_set: bt_pll_para: btctrler_task_init: BTGLUE_QueueReset: BTGLUE_TimersReset: BTGLUE_TimersRun: dev_hci_set_event_mask:\n"
	"FMGLUE_BtHeap: hci_controller_destory: hci_controller_init: hci_transport_h4_controller_instance: IRQ_Free: IRQ_GlobalOn: IRQ_Init:\n"
	"le_controller_set_mac: le_controller_set_random_mac: ll_event_handler: ll_hci_adv_enable: ll_hci_adv_scan_response_set_data:\n"
	"ll_hci_adv_set_data: ll_hci_adv_set_params: ll_hci_cmd_handler: ll_hci_long_term_key_request_nagative_reply:\n"
	"ll_hci_long_term_key_request_reply: ll_hci_scan_enable: ll_hci_scan_set_params: ll_hci_set_event_mask: ret\n");

static void check(bool ok, const char *what) { printf("%-5s %s\n", ok ? "ok" : "FAIL", what); bad += !ok; }

static void got_bytes(const uint8_t *d, uint16_t n)
{
	for (int i = 0; i < n; i++)
		last[(got + i) & 255u] = d[i];
	got += n;
}

static uint16_t rx_handle;
static void phone(uint16_t cid, const uint8_t *att, int n)   /* one packet from the phone */
{
	uint8_t p[64] = { 0x40, 0x20, (uint8_t)(n + 4), 0, (uint8_t)n, 0, (uint8_t)cid, (uint8_t)(cid >> 8) };
	memcpy(p + 8, att, (size_t)n);
	hci_packet_handler(2, p, (uint16_t)(8 + n));
}

static void write20(uint8_t tag)
{
	uint8_t a[23] = { 0x52, (uint8_t)rx_handle, (uint8_t)(rx_handle >> 8) };
	memset(a + 3, tag, 20);
	phone(4, a, 23);
}

static void run(uint32_t ms) { for (uint32_t i = 0; i < ms; i += 10) { now += 10; BTLE_Tick(); } }

static void interval(unsigned v)
{
	uint8_t e[12] = { 0x3E, 10, 0x03, 0, 0x40, 0, (uint8_t)v, (uint8_t)(v >> 8), 0, 0, 0x90, 1 };
	hci_packet_handler(4, e, 12);
}

int main(void)
{
	uint8_t e[21] = { 0x3E, 19, 0x01, 0, 0x40, 0, 1, 0, 1, 2, 3, 4, 5, 6, 24, 0, 0, 0, 0x90, 1, 0 };

	s_on = s_ser = 1;
	now = 1000000;
	s_rx = got_bytes;
	s_kind = 1;
	hci_packet_handler(4, e, sizeof e);
	run(100);
	check(s_conn && req_slow == 1 && !req_fast, "a new link: slow asked");
	BtLeLinkInfo_t info = BTLE_LinkInfo();
	check(info.flags == BTLE_LINK_ACTIVE && !info.bond_id && info.addr[0] == 6 && info.addr[5] == 1,
	      "active link shows the remote address in display order");
	for (unsigned h = 1; h < 40 && !got; h++) {           /* the RX characteristic's value: the handle that takes a write */
		rx_handle = (uint16_t)h;
		write20(0);
		run(10);
	}
	check(got == 20, "a write gets to the radio");
	run(10000);
	req_fast = req_slow = 0;
	check(!s_fast, "quiet: slow");

	got = 0;
	frees = 0;
	for (int i = 0; i < 24; i++)                          /* three lines of an update, between two ticks */
		write20((uint8_t)(i + 1));
	run(10);
	check(got == 480 && frees == 24 && !gBtLe.acl_dropped, "24 packets at once: none lost, every buffer given back");
	check(last[0] == 13 && last[223] == 24 && last[255] == 13, "in order");
	run(600);
	check(s_fast && req_fast == 1 && !req_slow, "much comes in: fast asked, once");
	interval(12);
	run(1000);
	check(req_fast == 1 && !req_slow, "fast given: nothing more asked");
	interval(6);
	run(1000);
	check(!req_slow, "faster than that: left");
	run(6000);
	check(!s_fast && req_slow == 1, "quiet for 5 s: slow asked");
	interval(6);
	run(100);
	check(req_slow == 2, "a phone that stays fast when it is quiet: asked again");
	for (int i = 0; i < 10; i++)
		interval(6), run(100);
	check(req_slow == 3, "three times at most");
	for (int k = 0; k < 4; k++) {                         /* a command now and then */
		write20(9);
		run(2000);
	}
	check(!s_fast && req_fast == 1, "a command now and then: stays slow");
	got = 0;
	for (int i = 0; i < 40; i++)
		write20(1);
	run(10);
	check(got == 640 && gBtLe.acl_dropped == 8, "more than there is room for: the rest is dropped and counted");
	inst.key[0] = 0x5A;
	inst.count = 7;
	check(packet(900) == 1 && !gBtMic.ok && !gBtMic.bad, "no right one yet: not ours to judge");
	inst.count = 0;
	for (uint32_t i = 0; i < 300; i++)
		if (packet(i) != 1)
			bad++;
	check(gBtMic.ok == 300 && !bad, "300 in order");
	check(packet(299) == 0 && packet(300) == 1 && gBtMic.twice == 1 && gBtMic.ok == 301, "one that came twice is thrown away, the next is right");
	check(packet(302) == 1 && packet(303) == 1 && gBtMic.lost == 1 && gBtMic.ok == 302, "one that never came: the next is good, and so on");
	check(packet(311) == 1 && packet(312) == 1 && gBtMic.lost == 2, "eight that never came");
	check(packet(310) == 0 && packet(313) == 1 && gBtMic.twice == 2, "an old one again");
	check(packet(5000) == 0 && packet(314 + 1) == 1 && s_mic_row == 0 && gBtMic.bad == 1, "rubbish, then in step again");
	uint32_t cn = 400;
	for (int i = 0; i < 4; i++)
		(void)packet(cn += 1000);
	check(s_mic_row == 4 && gBtMic.bad == 5, "four of them: out of step");
	run(10);
	check(s_mic_row == 0, "the link is ended");

	uint8_t dropped[6] = { 0x05, 4, 0, 0x40, 0, 0x13 };
	uint8_t encrypted[6] = { 0x08, 4, 0, 0x40, 0, 1 };
	hci_packet_handler(4, dropped, sizeof dropped);
	const uint8_t identity[6] = { 6, 5, 4, 3, 2, 0xC1 };
	for (int i = 0; i < 6; i++)
		R.addr[i] = identity[5 - i];
	BT_SerialMode(BT_SERIAL_PAIRED_RPA);
	run(30);
	check((s_ra[5] & 0xC0u) == 0x40u, "ordinary paired mode advertises a resolvable private address");
	BT_SerialMode(BT_SERIAL_PAIRED_STABLE);
	run(30);
	check(!memcmp(s_ra, identity, sizeof identity) && R.rsp[1] == 9 && !memcmp(R.rsp + 2, "TEST", 4) && !BT_Pairable(),
	      "compatibility advertises the name and identity address with pairing closed");
	now += AIR_MS;
	run(30);
	check(!memcmp(s_ra, identity, sizeof identity) && !BT_Pairable(), "the compatibility address stays fixed past the rotation interval");
	BT_SetPairable(true);
	security_requests = auth_errors = disconnects = req_slow = req_fast = 0;
	hci_packet_handler(4, e, sizeof e);
	run(100);
	check(BT_PairState() == BT_PAIR_LINK && !security_requests && !req_slow && !req_fast,
	      "a new link in pairing mode waits for the client before starting security or requesting a new interval");
	const uint8_t notify[5] = { 0x12, GATT_H_TX_CCCD, 0, 1, 0 };
	phone(L2CAP_CID_ATT, notify, sizeof notify);
	run(20);
	check(auth_errors == 1 && !BT_IsConnected(), "an unpaired notification subscription still requires authentication");
	now += 119000u;
	const uint8_t pairing[7] = { 0x01, 0x04, 0, 1, 16, 0, 3 };
	phone(L2CAP_CID_SMP, pairing, sizeof pairing);
	run(20);
	int32_t pin = BT_Passkey();
	check(pin >= 0 && BT_PairState() == BT_PAIR_PAIRING, "a client-initiated pairing displays a PIN");
	dropped[3] = encrypted[3] = 0x41;
	hci_packet_handler(4, dropped, sizeof dropped);
	hci_packet_handler(4, encrypted, sizeof encrypted);
	run(1500);
	check(BT_Passkey() == pin && !SMP_IsEncrypted() && !disconnects,
	      "events for another handle and the earlier link deadline leave the live PIN intact");
	dropped[3] = encrypted[3] = 0x40;
	hci_packet_handler(4, dropped, sizeof dropped);
	BT_SetPairable(false);
	hci_packet_handler(4, e, sizeof e);
	run(20);
	check(security_requests == 1, "reconnection in compatibility mode requests security with pairing closed");
	phone(L2CAP_CID_ATT, notify, sizeof notify);
	run(20);
	check(auth_errors == 2 && !BT_IsConnected(), "the stable address still rejects unencrypted GATT subscriptions");
	const uint8_t resume[] = { 0x3E, 13, 0x05, 0x40, 0, 1, 2, 3, 4, 5, 6, 7, 8, 1, 0 };
	hci_packet_handler(4, resume, sizeof resume);
	run(20);
	check(!BTLE_LinkInfo().bond_id, "a key request alone does not identify a paired link");
	hci_packet_handler(4, encrypted, sizeof encrypted);
	run(20);
	check(BT_PairState() == BT_PAIR_PAIRED && BT_Passkey() < 0, "an already paired link is recognized without a PIN");
	phone(L2CAP_CID_ATT, notify, sizeof notify);
	run(20);
	check(BT_IsConnected(), "the paired client subscribes with no new pairing window");
	info = BTLE_LinkInfo();
	check(info.bond_id && (info.flags & (BTLE_LINK_READY | BTLE_LINK_ENCRYPTED)) ==
	      (BTLE_LINK_READY | BTLE_LINK_ENCRYPTED), "an encrypted and subscribed link reports its bond label");
	BT_Disconnect();
	check(disconnects == 1 && BT_PairState() == BT_PAIR_DISCONNECTING && !BT_Pairable(), "explicit disconnect waits for the controller");
	hci_packet_handler(4, dropped, sizeof dropped);
	check(BT_PairState() == BT_PAIR_NONE, "only the current link's disconnect event completes the handoff");
	check(!BTLE_LinkInfo().flags && !BTLE_LinkInfo().bond_id, "disconnect clears the active link");
	e[8] ^= 0x20;
	hci_packet_handler(4, e, sizeof e);
	hci_packet_handler(4, resume, sizeof resume);
	run(20);
	hci_packet_handler(4, encrypted, sizeof encrypted);
	run(20);
	check(BTLE_LinkInfo().bond_id == info.bond_id && BTLE_LinkInfo().addr[5] != info.addr[5],
	      "the same bond keeps its label when the peer address changes");
	hci_packet_handler(4, dropped, sizeof dropped);
	BT_SerialMode(BT_SERIAL_PAIRED_RPA);
	run(30);
	check((s_ra[5] & 0xC0u) == 0x40u, "turning compatibility off switches back to private advertising");
	puts(bad ? "FAILED" : "btrate_host: all passed");
	return bad != 0;
}
