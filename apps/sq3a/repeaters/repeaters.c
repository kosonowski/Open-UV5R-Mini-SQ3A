#define APP_RF "TX"
#include "app/userapp.h"
#include "app/rf.h"

#ifndef SQ3A_REPEATER_STORE
#define SQ3A_REPEATER_STORE SYS_Feature(SYS_FEATURE_STORE, APPDATA_FEATURE_REV)
#endif

#define ROWS 7u
#define STATUS_ROW (ROWS + 1u)
#define CALL_LEN 12u
#define FILTER_LEN 12u
#define ALL_DISTRICTS 10u
#define EVERY_DISTRICT 0x03FFu
#define SCAN_DWELL_MS 110u
#define SCAN_DISPLAY_MS 1000u
#define RECENT_COUNT 4u
#define SCAN_DEFAULT_DELAY 10u
#define SCAN_MAX_DELAY 60u
#define SCAN_SETTINGS_KEY 0x52505431u

typedef struct {
	uint32_t rx, tx;
	uint16_t tone;
	uint8_t testing;
	char call[CALL_LEN + 1u];
	char qth[21];
} Repeater_t;

#include "repeater_db.h"

#define COUNT ((uint16_t)(sizeof repeaters / sizeof repeaters[0]))

typedef enum { LIST, COMMANDS, SEARCH, DISTRICT, OPTIONS, REGIONS, ACTIONS, SAVING } View_t;
typedef enum { CMD_SEARCH, CMD_SCAN, CMD_OPTIONS, CMD_DISTRICT, CMD_LISTEN, CMD_CHANNEL, CMD_COUNT } Command_t;
typedef enum { QUIET, SAVED, MEMORY_FULL, WRITE_FAILED, USE_MEMORY, LISTEN_FAILED, TX_FAILED, TX_AMBIGUOUS } Message_t;
typedef enum { SCAN_OFF, SCAN_SEEK, SCAN_RX, SCAN_HOLD, SCAN_TX } ScanState_t;

typedef struct {
	uint16_t regions;
	uint8_t delay, smart;
} ScanOptions_t;

static const RepeaterFeature_t *radio;
static const RepeaterScanFeature_t *scanner;
static const InputFeature_t *input;
static const RfFeature_t *rf;
static const StorageFeature_t *store;
static ScanOptions_t options, draft_options;
static ScanState_t scan_state;
static uint16_t candidate, cursor, recent[RECENT_COUNT];
static uint8_t recent_at, regular_steps, option_row, tx_handle, hold_seconds;
static uint32_t scan_at, display_at, ptt_since, ptt_contact, save_at;
static bool ptt_armed, ptt_reply, settings_dirty;
static View_t view, submenu_back;
static Message_t message;
static TextEntry_t text;
static char query[FILTER_LEN + 1u], draft[FILTER_LEN + 1u];
static uint16_t selected, top, shown, slot;
static uint8_t draft_district, action, command_row, footer_state;
static uint32_t listen_at;
static bool polish, listening, tune_pending, redraw, new_view;

/* The radio's font uses its own single-byte codes for Polish letters. */
static const char *label(const char *pl, const char *en) { return polish ? pl : en; }

static bool matches(uint16_t index, const char *pattern)
{
	const char *call = repeaters[index].call;
	if (options.regions != EVERY_DISTRICT &&
	    (call[0] != 'S' || call[1] != 'R' || call[2] < '0' || call[2] > '9' ||
	     !(options.regions & (1u << (call[2] - '0')))))
		return false;
	for (unsigned i = 0; ; ++i) {
		const char *a = call + i, *b = pattern;
		while (*b && *a == *b) {
			++a;
			++b;
		}
		if (!*b)
			return true;
		if (!call[i])
			return false;
	}
}

static uint16_t find(int index, int dir, const char *pattern)
{
	for (; index >= 0 && index < (int)COUNT; index += dir)
		if (matches((uint16_t)index, pattern))
			return (uint16_t)index;
	return COUNT;
}

static void switch_view(View_t next)
{
	view = next;
	redraw = new_view = true;
}

static void stop_listening(void)
{
	radio->listen(0);
	tune_pending = false;
}

static void queue_listen(void)
{
	if (!listening || selected == COUNT) {
		stop_listening();
		return;
	}
	tune_pending = true;
	listen_at = gAppsUptimeMs + 70u;
}

static void apply_filter(void)
{
	selected = top = find(0, 1, query);
	shown = 0;
	message = QUIET;
	switch_view(LIST);
	queue_listen();
}

static bool due(uint32_t now, uint32_t deadline) { return (int32_t)(now - deadline) >= 0; }

static void save_options(void)
{
	if (!settings_dirty || !store)
		return;
	settings_dirty = store->save(SCAN_SETTINGS_KEY, &options, sizeof options) != sizeof options;
	save_at = gAppsUptimeMs + APPDATA_GAP_MS;
}

static void change_options(void)
{
	if (options.regions != draft_options.regions || options.delay != draft_options.delay ||
	    options.smart != draft_options.smart) {
		options = draft_options;
		settings_dirty = true;
		save_options();
	}
	apply_filter();
}

static uint8_t single_district(void)
{
	for (uint8_t i = 0; i < ALL_DISTRICTS; ++i)
		if (options.regions == (1u << i))
			return i;
	return ALL_DISTRICTS;
}

static void enter(void)
{
	radio = APP_Repeater();
	scanner = APP_RepeaterScan();
	input = SYS_Feature(SYS_FEATURE_INPUT, INPUT_FEATURE_REV);
	rf = SYS_Feature(SYS_FEATURE_RF, RF_FEATURE_REV);
	if (!rf || !input || !input->claim(INPUT_PTT))
		input = 0;
	store = SQ3A_REPEATER_STORE;
	polish = radio->polish();
	options = (ScanOptions_t){ EVERY_DISTRICT, SCAN_DEFAULT_DELAY, 0 };
	if (store && store->load(SCAN_SETTINGS_KEY, &draft_options, sizeof draft_options) == sizeof draft_options &&
	    draft_options.regions && draft_options.regions <= EVERY_DISTRICT &&
	    draft_options.delay <= SCAN_MAX_DELAY && draft_options.smart <= 1u)
		options = draft_options;
	query[0] = 0;
	listening = settings_dirty = ptt_armed = false;
	tx_handle = 0;
	scan_state = SCAN_OFF;
	apply_filter();
}

static void end_scan(void)
{
	if (tx_handle) {
		rf->release(tx_handle);
		tx_handle = 0;
	}
	stop_listening();
	scan_state = SCAN_OFF;
	redraw = true;
}

static void leave(void)
{
	end_scan();
	save_options();
}

static void show_candidate(void)
{
	selected = top = candidate;
	shown = 0;
	display_at = gAppsUptimeMs + SCAN_DISPLAY_MS;
	redraw = true;
}

static void scan_seek(void)
{
	uint16_t next = COUNT;
	if (options.smart && regular_steps >= 3u) {
		for (unsigned i = 0; i < RECENT_COUNT; ++i) {
			uint16_t active = recent[recent_at];
			recent_at = (uint8_t)((recent_at + 1u) % RECENT_COUNT);
			if (active != COUNT && active != candidate) {
				next = active;
				break;
			}
		}
		regular_steps = 0;
	}
	if (next == COUNT) {
		next = find(cursor == COUNT ? 0 : (int)cursor + 1, 1, query);
		if (next == COUNT)
			next = find(0, 1, query);
		cursor = next;
		if (regular_steps < 3u)
			++regular_steps;
	}
	if (next == COUNT || !scanner->seek(repeaters[next].rx)) {
		end_scan();
		message = LISTEN_FAILED;
		return;
	}
	candidate = next;
	scan_at = gAppsUptimeMs + SCAN_DWELL_MS;
	scan_state = SCAN_SEEK;
	if (due(gAppsUptimeMs, display_at))
		show_candidate();
}

static void start_scan(void)
{
	if (selected == COUNT)
		return;
	if (!input) {
		message = LISTEN_FAILED;
		redraw = true;
		return;
	}
	stop_listening();
	for (unsigned i = 0; i < RECENT_COUNT; ++i)
		recent[i] = COUNT;
	recent_at = regular_steps = 0;
	candidate = cursor = COUNT;
	display_at = gAppsUptimeMs;
	message = QUIET;
	scan_seek();
}

static void remember_candidate(void)
{
	unsigned n = 0;
	while (n < RECENT_COUNT && recent[n] != candidate)
		++n;
	if (n == RECENT_COUNT)
		n = RECENT_COUNT - 1u;
	while (n) {
		recent[n] = recent[n - 1u];
		--n;
	}
	recent[0] = candidate;
}

static void start_hold(void)
{
	scan_state = SCAN_HOLD;
	hold_seconds = options.delay;
	scan_at = gAppsUptimeMs + (uint32_t)hold_seconds * 1000u;
	redraw = true;
}

static void scan_tick(void)
{
	uint32_t now = gAppsUptimeMs;
	bool carrier = scanner->carrier();
	switch (scan_state) {
	case SCAN_SEEK:
		if (carrier) {
			scan_state = SCAN_RX;
			remember_candidate();
			show_candidate();
		} else if (due(now, scan_at))
			scan_seek();
		break;
	case SCAN_RX:
		if (!carrier)
			start_hold();
		break;
	case SCAN_HOLD:
		if (carrier) {
			scan_state = SCAN_RX;
			message = QUIET;
			redraw = true;
		} else if (due(now, scan_at)) {
			message = QUIET;
			scan_seek();
			redraw = true;
		} else {
			uint8_t seconds = (uint8_t)((scan_at - now + 999u) / 1000u);
			if (seconds != hold_seconds) {
				hold_seconds = seconds;
				redraw = true;
			}
		}
		break;
	default:
		break;
	}
}

/* A carrier alone cannot identify co-channel repeaters with different uplinks. */
static bool ambiguous_reply(const Repeater_t *r)
{
	for (uint16_t i = 0; i < COUNT; ++i) {
		const Repeater_t *other = &repeaters[i];
		if (other->rx == r->rx && (other->tx != r->tx || other->tone != r->tone) && matches(i, query))
			return true;
	}
	return false;
}

static void ptt_tick(void)
{
	if (!input || !rf)
		return;
	uint32_t down = input->down() & INPUT_PTT;
	if (tx_handle && (!(down & ptt_contact) || RADIO_State() != RADIO_TX)) {
		rf->release(tx_handle);
		tx_handle = 0;
		if (scanner->seek(repeaters[candidate].rx)) {
			start_hold();
			/* Let the receiver settle on the reply channel even when the delay is zero. */
			if (!options.delay)
				scan_at += SCAN_DWELL_MS;
		} else
			end_scan();
	}
	if (!down) {
		ptt_contact = 0;
		ptt_armed = true;
		return;
	}
	if (!ptt_armed)
		return;
	if (down != ptt_contact) {
		ptt_contact = down;
		ptt_since = gAppsUptimeMs;
		ptt_reply = view == LIST && scan_state == SCAN_HOLD;
		return;
	}
	if (!due(gAppsUptimeMs, ptt_since + 25u))
		return;
	ptt_armed = false; /* one attempt per press, even if a carrier clears or the scanner finds a hit */
	if (!ptt_reply || view != LIST || scan_state != SCAN_HOLD || down == INPUT_PTT || scanner->carrier())
		return;
	const Repeater_t *r = &repeaters[candidate];
	if (!r->tx || ambiguous_reply(r)) {
		message = r->tx ? TX_AMBIGUOUS : TX_FAILED;
		redraw = true;
		return;
	}
	stop_listening();
	tx_handle = scanner->request_reply(r->tx, r->tone);
	if (tx_handle && rf->prepare(tx_handle) && rf->key(tx_handle, true)) {
		scan_state = SCAN_TX;
		message = QUIET;
		redraw = true;
		return;
	}
	if (tx_handle) {
		rf->release(tx_handle);
		tx_handle = 0;
	}
	if (scanner->seek(r->rx))
		start_hold();
	else
		end_scan();
	message = TX_FAILED;
	redraw = true;
}

static void move(KEY_Code_t key)
{
	int dir = key == KEY_UP ? -1 : 1;
	uint16_t next = find((int)selected + dir, dir, query);
	if (next == COUNT)
		return;
	selected = next;
	if (dir < 0 && shown == 0)
		top = selected;
	else if (dir > 0 && shown == ROWS - 1u)
		top = find((int)top + 1, 1, query);
	else
		shown = (uint16_t)((int)shown + dir);
	message = QUIET;
	redraw = true;
	queue_listen();
}

static Channel_t preset(void)
{
	const Repeater_t *r = &repeaters[selected];
	Channel_t ch = {
		.rx = r->rx, .tx = r->tx, .tx_tone = r->tone, .low_power = true, .scan = true,
		.has_ext = true, .mod = MOD_FM, .step = 0xFF, .squelch = 0xFF,
	};
	memcpy(ch.name, r->call, sizeof ch.name);
	return ch;
}

static AppsResult_t apply_action(void)
{
	Channel_t ch = preset();
	if (action < 2u) {
		if (radio->assign(action, &ch))
			return APPS_MAIN;
		message = USE_MEMORY;
		redraw = true;
	} else {
		slot = 0;
		switch_view(SAVING);
	}
	return APPS_STAY;
}

static bool channel_action_available(void)
{
	return selected != COUNT && scan_state != SCAN_SEEK;
}

static void cancel_submenu(void)
{
	switch_view(submenu_back);
	if (submenu_back == LIST)
		queue_listen();
}

static void choose_command(Command_t command, View_t back)
{
	if (command == CMD_CHANNEL && !channel_action_available())
		return;
	if (command == CMD_SCAN) {
		if (view != LIST)
			switch_view(LIST);
		if (scan_state == SCAN_OFF)
			start_scan();
		else {
			end_scan();
			queue_listen();
		}
		return;
	}
	if (scan_state != SCAN_OFF)
		end_scan();
	else
		stop_listening();

	submenu_back = back;
	message = QUIET;
	switch (command) {
	case CMD_SEARCH:
		memcpy(draft, query, sizeof draft);
		TEXT_Start(&text, draft, FILTER_LEN, TEXT_NAME);
		switch_view(SEARCH);
		break;
	case CMD_OPTIONS:
		draft_options = options;
		option_row = 0;
		switch_view(OPTIONS);
		break;
	case CMD_DISTRICT:
		draft_district = single_district();
		switch_view(DISTRICT);
		break;
	case CMD_LISTEN:
		listening = !listening;
		if (view != LIST)
			switch_view(LIST);
		redraw = true;
		queue_listen();
		break;
	case CMD_CHANNEL:
		action = 0;
		switch_view(ACTIONS);
		break;
	default:
		break;
	}
}

static AppsResult_t key(KEY_Code_t k)
{
	if (view == COMMANDS) {
		int digit = KEY_Digit(k);
		if (k == KEY_EXIT) {
			switch_view(LIST);
			if (scan_state == SCAN_OFF)
				queue_listen();
		} else if (k == KEY_UP || k == KEY_DOWN) {
			command_row = (uint8_t)((command_row + (k == KEY_UP ? CMD_COUNT - 1u : 1u)) % CMD_COUNT);
			redraw = true;
		} else if (k == KEY_MENU || (digit >= 1 && digit <= (int)CMD_COUNT))
			choose_command(k == KEY_MENU ? (Command_t)command_row : (Command_t)(digit - 1), COMMANDS);
		return APPS_STAY;
	}
	if (view == REGIONS) {
		int digit = KEY_Digit(k);
		if (digit >= 0) {
			draft_options.regions ^= (uint16_t)(1u << digit);
			redraw = true;
		} else if (k == KEY_STAR) {
			draft_options.regions = draft_options.regions == EVERY_DISTRICT ? 0u : EVERY_DISTRICT;
			redraw = true;
		} else if (k == KEY_MENU && draft_options.regions)
			switch_view(OPTIONS);
		else if (k == KEY_EXIT) {
			draft_options.regions = options.regions;
			switch_view(OPTIONS);
		}
		return APPS_STAY;
	}
	if (view == OPTIONS) {
		if (k == KEY_UP || k == KEY_DOWN) {
			option_row = (uint8_t)((option_row + (k == KEY_UP ? 3u : 1u)) % 4u);
			redraw = true;
		} else if (k == KEY_MENU) {
			switch (option_row) {
			case 0: switch_view(REGIONS); break;
			case 1:
				draft_options.delay = draft_options.delay + 5u > SCAN_MAX_DELAY ? 0u : (uint8_t)(draft_options.delay + 5u);
				redraw = true;
				break;
			case 2: draft_options.smart ^= 1u; redraw = true; break;
			default: change_options(); break;
			}
		} else if (option_row == 1u && (k == KEY_VM || k == KEY_AB)) {
			int delay = draft_options.delay + (k == KEY_VM ? -1 : 1);
			if ((unsigned)delay <= SCAN_MAX_DELAY)
				draft_options.delay = (uint8_t)delay;
			redraw = true;
		} else if (k == KEY_EXIT)
			cancel_submenu();
		return APPS_STAY;
	}
	if (view == SEARCH) {
		TextResult_t result = TEXT_Key(&text, k, gAppsUptimeMs);
		if (result == TEXT_DONE) {
			memcpy(query, draft, sizeof query);
			apply_filter();
		} else if (result == TEXT_CANCEL)
			cancel_submenu();
		else
			redraw = true;
		return APPS_STAY;
	}
	if (view == SAVING) {
		if (k == KEY_EXIT) {
			switch_view(LIST);
			queue_listen();
		}
		return APPS_STAY;
	}
	if (view == ACTIONS) {
		if (k == KEY_EXIT)
			cancel_submenu();
		else if (k == KEY_UP || k == KEY_DOWN) {
			action = (uint8_t)((action + (k == KEY_UP ? 2u : 1u)) % 3u);
			redraw = true;
		} else if (k >= KEY_1 && k <= KEY_3) {
			action = (uint8_t)(k - KEY_1);
			return apply_action();
		} else if (k == KEY_MENU)
			return apply_action();
		return APPS_STAY;
	}
	if (view == DISTRICT) {
		int digit = KEY_Digit(k);
		if (k == KEY_MENU || digit >= 0) {
			uint8_t district = digit >= 0 ? (uint8_t)digit : draft_district;
			draft_options = options;
			draft_options.regions = district == ALL_DISTRICTS ? EVERY_DISTRICT : (uint16_t)(1u << district);
			change_options();
		} else if (k == KEY_UP || k == KEY_DOWN) {
			draft_district = (uint8_t)((draft_district + (k == KEY_UP ? 10u : 1u)) % 11u);
			redraw = true;
		} else if (k == KEY_EXIT)
			cancel_submenu();
		return APPS_STAY;
	}
	if (scan_state == SCAN_TX && k != KEY_EXIT)
		return APPS_STAY;
	if (k == KEY_MENU) {
		if (scan_state == SCAN_OFF)
			stop_listening();
		command_row = channel_action_available() ? CMD_CHANNEL : CMD_SEARCH;
		switch_view(COMMANDS);
	} else if (k == KEY_2 || (k == KEY_EXIT && scan_state != SCAN_OFF)) {
		choose_command(CMD_SCAN, LIST);
	} else if (scan_state == SCAN_OFF) {
		if (k == KEY_EXIT)
			return APPS_EXIT;
		if (k == KEY_UP || k == KEY_DOWN) {
			if (selected != COUNT)
				move(k);
		} else if (k == KEY_1)
			choose_command(CMD_SEARCH, LIST);
		else if (k == KEY_3)
			choose_command(CMD_OPTIONS, LIST);
		else if (k == KEY_VM)
			choose_command(CMD_DISTRICT, LIST);
		else if (k == KEY_EQUALS)
			choose_command(CMD_LISTEN, LIST);
	}
	return APPS_STAY;
}

static void district_text(char *out, uint8_t area)
{
	if (area == ALL_DISTRICTS)
		Put(out, label("WSZYSTKIE", "ALL"));
	else
		PutInt(Put(out, "SR"), area);
}

/* Compact 7 x 7 bitmaps. Each row is stored from the leftmost pixel in bit 6. */
static const uint8_t ICON_SEARCH[] = { 0x38, 0x44, 0x44, 0x44, 0x38, 0x06, 0x03 };
static const uint8_t ICON_SCAN[]   = { 0x1C, 0x22, 0x41, 0x55, 0x41, 0x22, 0x1C };
static const uint8_t ICON_STOP[]   = { 0x00, 0x3E, 0x3E, 0x3E, 0x3E, 0x3E, 0x00 };
static const uint8_t ICON_CONFIG[] = { 0x08, 0x2A, 0x36, 0x63, 0x36, 0x2A, 0x08 };
static const uint8_t ICON_AUDIO[]  = { 0x08, 0x1A, 0x3D, 0x3D, 0x3D, 0x1A, 0x08 };
static const uint8_t ICON_LIST[]   = { 0x00, 0x7F, 0x00, 0x7F, 0x00, 0x7F, 0x00 };
static const uint8_t ICON_REPLY[]  = { 0x22, 0x14, 0x08, 0x08, 0x08, 0x08, 0x1C };

static void footer_key(uint8_t x, const char *key, const uint8_t icon[7], uint16_t color)
{
	uint8_t end = UI_PrintString(key, x, 118, color, COLOR_BG, 1);
	ST7735S_SetWindow((uint8_t)(end + 2u), 118, 7, 7);
	for (unsigned y = 0; y < 7u; ++y)
		for (unsigned col = 0; col < 7u; ++col)
			ST7735S_PushPixel(icon[y] & (0x40u >> col) ? color : COLOR_BG);
	ST7735S_End();
}

static void draw_footer(bool full)
{
	uint8_t state = (uint8_t)(2u * scan_state + listening);
	if (!full && state == footer_state)
		return;
	footer_state = state;
	ST7735S_FillRect(0, 115, LCD_WIDTH, 13, COLOR_BG);
	ST7735S_FillRect(2, 114, LCD_WIDTH - 4, 1, COLOR_FAINT);
	if (scan_state == SCAN_OFF) {
		footer_key(4, "1", ICON_SEARCH, COLOR_INFO);
		footer_key(24, "2", ICON_SCAN, COLOR_INFO);
		footer_key(44, "3", ICON_CONFIG, COLOR_INFO);
		footer_key(64, "=", ICON_AUDIO, listening ? COLOR_RX : COLOR_DIM);
	} else {
		footer_key(4, "2", ICON_STOP, scan_state == SCAN_TX ? COLOR_DIM : COLOR_INFO);
		if (scan_state == SCAN_HOLD)
			footer_key(32, "PTT", ICON_REPLY, COLOR_RX);
	}
	footer_key(88, "MENU", ICON_LIST, scan_state == SCAN_TX ? COLOR_DIM : COLOR_TEXT);
}

static void draw_list(bool full)
{
	char line[24], area[11];
	if (options.regions == EVERY_DISTRICT || single_district() != ALL_DISTRICTS)
		district_text(area, single_district());
	else
		Put(area, label("OKR\202GI", "REGIONS"));
	char *out = Put(line, area);
	if (query[0])
		Put(Put(out, " "), query);
	Print(0, line, COLOR_DIM);

	uint16_t index = top;
	for (unsigned row = 0; row < ROWS; ++row) {
		uint16_t color = COLOR_TEXT;
		line[0] = 0;
		if (index != COUNT) {
			const Repeater_t *r = &repeaters[index];
			out = Put(Put(line, index == selected ? ">" : " "), r->call);
			if (out - line <= 12)
				APPS_FormatMhz(Put(out, " "), r->rx);
			if (index == selected)
				color = COLOR_ACCENT;
			index = find((int)index + 1, 1, query);
		}
		Print((int)row + 1, line, color);
	}
	if (selected == COUNT)
		Print(2, label("BRAK WYNIK\205W", "NO RESULTS"), COLOR_WARN);
	if (scan_state != SCAN_OFF) {
		if (message == TX_FAILED)
			Print(STATUS_ROW, label("TX NIEDOST\202PNE", "TX UNAVAILABLE"), COLOR_WARN);
		else if (message == TX_AMBIGUOUS)
			Print(STATUS_ROW, label("NIEPEWNY KANA\203 TX", "AMBIGUOUS TX"), COLOR_WARN);
		else if (scan_state == SCAN_HOLD) {
			Put(PutInt(Put(line, label("WZNOWIENIE ZA ", "RESUME IN ")), hold_seconds), " S");
			Print(STATUS_ROW, line, COLOR_INFO);
		} else if (scan_state == SCAN_RX)
			Print(STATUS_ROW, label("ODBI\205R", "RECEIVING"), COLOR_ACCENT);
		else if (scan_state == SCAN_TX)
			Print(STATUS_ROW, label("NADAWANIE", "TRANSMITTING"), COLOR_WARN);
		else
			Print(STATUS_ROW, label("SKANOWANIE", "SCANNING"), COLOR_INFO);
	} else switch (message) {
	case SAVED:
		PutInt(Put(line, label("ZAPISANO W KAN. ", "SAVED IN CH ")), slot + 1);
		Print(STATUS_ROW, line, COLOR_ACCENT);
		break;
	case MEMORY_FULL: Print(STATUS_ROW, label("BRAK WOLNEGO KANA\203U", "NO FREE MEMORY"), COLOR_WARN); break;
	case WRITE_FAILED: Print(STATUS_ROW, label("B\203\200D ZAPISU", "SAVE FAILED"), COLOR_WARN); break;
	case LISTEN_FAILED: Print(STATUS_ROW, label("ODS\203UCH NIEDOST\202PNY", "LISTEN UNAVAILABLE"), COLOR_WARN); break;
	default: Print(STATUS_ROW, selected == COUNT ? "" : repeaters[selected].qth, COLOR_INFO); break;
	}
	draw_footer(full);
}

static void draw_commands(void)
{
	const char *const names[CMD_COUNT] = {
		label("SZUKAJ ZNAKU", "SEARCH CALLSIGN"),
		scan_state == SCAN_OFF ? label("URUCHOM SKAN", "START SCAN") : label("ZATRZYMAJ SKAN", "STOP SCAN"),
		label("USTAWIENIA SKANU", "SCAN SETTINGS"),
		label("OKR\202G ZNAKU", "CALLSIGN DISTRICT"),
		listening ? label("WY\203. ODS\203UCH", "LISTEN OFF") : label("W\203. ODS\203UCH", "LISTEN ON"),
		label("VFO LUB PAMI\202\201", "VFO OR MEMORY"),
	};

	Print(0, label("FUNKCJE", "ACTIONS"), COLOR_ACCENT);
	for (unsigned i = 0; i < CMD_COUNT; ++i) {
		char row[22];
		Put(Put(PutInt(row, (int)i + 1), " "), names[i]);
		uint16_t color = i == CMD_CHANNEL && !channel_action_available() ? COLOR_DIM :
		                 i == command_row ? COLOR_ACCENT : COLOR_TEXT;
		Print((int)i + 1, row, color);
	}
	Print(9, label("MENU WYBIERZ  EXIT", "MENU PICK  EXIT"), COLOR_DIM);
}

static void draw(bool full)
{
	char line[22];
	if (view == LIST) {
		draw_list(full);
	} else if (view == COMMANDS) {
		draw_commands();
	} else if (view == SEARCH) {
		Print(0, label("SZUKAJ ZNAKU", "SEARCH CALLSIGN"), COLOR_ACCENT);
		TEXT_Line(&text, line, 21);
		Print(2, line, COLOR_TEXT);
		Print(3, TEXT_ModeName(&text), COLOR_DIM);
		uint16_t first = find(0, 1, draft);
		Print(4, first == COUNT ? label("BRAK WYNIK\205W", "NO RESULTS") : repeaters[first].call, COLOR_INFO);
		Print(6, label("# LITERY/CYFRY", "# LETTERS/DIGITS"), COLOR_DIM);
		Print(7, label("* USU\204 ZNAK", "* DELETE"), COLOR_DIM);
		Print(9, label("MENU SZUKAJ  EXIT", "MENU SEARCH  EXIT"), COLOR_DIM);
	} else if (view == DISTRICT) {
		Print(0, label("OKR\202G ZNAKU", "CALLSIGN DISTRICT"), COLOR_ACCENT);
		district_text(line, draft_district);
		Print(2, line, COLOR_TEXT);
		Print(5, label("G\205RA/D\205\203 LUB 0-9", "UP/DOWN OR 0-9"), COLOR_DIM);
		Print(7, REPEATER_DATE, COLOR_DIM);
		Print(9, label("MENU WYBIERZ  EXIT", "MENU PICK  EXIT"), COLOR_DIM);
	} else if (view == OPTIONS) {
		Print(0, label("USTAWIENIA SKANU", "SCAN SETTINGS"), COLOR_ACCENT);
		Print(2, label("OKR\202GI", "REGIONS"), option_row == 0 ? COLOR_ACCENT : COLOR_TEXT);
		Put(PutInt(Put(line, label("WZN\205W PO ", "RESUME DELAY ")), draft_options.delay), " S");
		Print(3, line, option_row == 1 ? COLOR_ACCENT : COLOR_TEXT);
		Put(Put(line, label("INTEL. ", "SMART ")),
		    draft_options.smart ? label("W\203.", "ON") : label("WY\203.", "OFF"));
		Print(4, line, option_row == 2 ? COLOR_ACCENT : COLOR_TEXT);
		Print(5, label("ZAPISZ USTAWIENIA", "SAVE SETTINGS"), option_row == 3 ? COLOR_ACCENT : COLOR_TEXT);
		Print(7, option_row == 1 ? "V/M -1 S   A/B +1 S" : "", COLOR_DIM);
		Print(9, label(option_row == 1 ? "MENU +5 S  EXIT" : "MENU WYBIERZ  EXIT",
		               option_row == 1 ? "MENU +5 S  EXIT" : "MENU PICK  EXIT"), COLOR_DIM);
	} else if (view == REGIONS) {
		Print(0, label("WYBIERZ OKR\202GI", "SELECT REGIONS"), COLOR_ACCENT);
		for (unsigned row = 0; row < 5u; ++row) {
			char *out = line;
			for (unsigned i = row * 2u; i < row * 2u + 2u; ++i) {
				out = PutInt(Put(out, "SR"), (int)i);
				out = Put(out, draft_options.regions & (1u << i) ? " [X]  " : " [ ]  ");
			}
			Print((int)row + 1, line, COLOR_TEXT);
		}
		Print(7, label("0-9 ZMIE\204  * WSZYST.", "0-9 TOGGLE  * ALL"), COLOR_DIM);
		Print(9, draft_options.regions ? label("MENU DALEJ  EXIT", "MENU DONE  EXIT") :
		      label("WYBIERZ MIN. 1 OKR\202G", "SELECT AT LEAST ONE"), COLOR_DIM);
	} else if (view == ACTIONS) {
		const Repeater_t *r = &repeaters[selected];
		Print(0, r->call, COLOR_ACCENT);
		APPS_FormatMhz(Put(line, "RX "), r->rx);
		Print(1, line, COLOR_TEXT);
		if (r->tx)
			APPS_FormatMhz(Put(line, "TX "), r->tx);
		else
			Put(line, label("TYLKO ODBI\205R", "RECEIVE ONLY"));
		Print(2, line, COLOR_TEXT);
		if (r->testing)
			Print(3, label("W TRAKCIE TEST\205W", "UNDER TEST"), COLOR_DIM);
		Print(4, "1  VFO A", action == 0 ? COLOR_ACCENT : COLOR_TEXT);
		Print(5, "2  VFO B", action == 1 ? COLOR_ACCENT : COLOR_TEXT);
		Print(6, label("3  ZAPISZ DO PAMI\202CI", "3  SAVE TO MEMORY"), action == 2 ? COLOR_ACCENT : COLOR_TEXT);
		Print(8, message == USE_MEMORY ? label("WYBIERZ ZAPIS PAMI\202CI", "USE SAVE TO MEMORY") : "", COLOR_WARN);
		Print(9, label("MENU WYBIERZ  EXIT", "MENU PICK  EXIT"), COLOR_DIM);
	} else {
		Print(2, label("SZUKAM WOLNEGO KANA\203U", "FINDING A FREE SLOT"), COLOR_INFO);
		Print(9, label("EXIT ANULUJ", "EXIT CANCEL"), COLOR_DIM);
	}
}

static void save_tick(void)
{
	Channel_t ch = preset();
	/* Flash reads are bounded per tick even if all 999 channels are occupied. */
	for (unsigned n = 0; n < 8u && slot < CHANNEL_COUNT; ++n, ++slot) {
		RepeaterStore_t result = radio->save_free(slot, &ch);
		if (result == REPEATER_OCCUPIED)
			continue;
		message = result == REPEATER_STORED ? SAVED : WRITE_FAILED;
		switch_view(LIST);
		queue_listen();
		return;
	}
	if (slot == CHANNEL_COUNT) {
		message = MEMORY_FULL;
		switch_view(LIST);
		queue_listen();
	}
}

static AppsResult_t tick(bool full)
{
	ptt_tick();
	if (scan_state != SCAN_OFF) {
		if (view == LIST)
			scan_tick();
	} else if (due(gAppsUptimeMs, save_at))
		save_options();
	if (view == SAVING && !new_view)
		save_tick();
	if (tune_pending && (int32_t)(gAppsUptimeMs - listen_at) >= 0) {
		tune_pending = false;
		if (!radio->listen(repeaters[selected].rx)) {
			stop_listening();
			listening = false;
			message = LISTEN_FAILED;
			redraw = true;
		}
	}
	if (full || new_view)
		Clear(label("PRZEMIENNIKI", "REPEATERS"), "");
	if (full || redraw) {
		draw(full || new_view);
		redraw = new_view = false;
	}
	return APPS_STAY;
}

USER_APP_RX("REPEATERS", enter, key, tick, leave,
            "UP/DOWN  BROWSE\n=  LISTEN\n1  SEARCH CALLSIGN\n2  SCAN, 3  SETTINGS\nV/M  DISTRICT\nPTT  REPLY IN HOLD\nMENU  VFO OR MEMORY\nEXIT  BACK");
