#include "app/userapp.h"

#define ROWS 5u
#define CALL_LEN 12u
#define FILTER_LEN 12u
#define ALL_DISTRICTS 10u

typedef struct {
	uint32_t rx, tx;
	uint16_t tone;
	uint8_t testing;
	char call[CALL_LEN + 1u];
	char qth[21];
} Repeater_t;

#include "repeater_db.h"

#define COUNT ((uint16_t)(sizeof repeaters / sizeof repeaters[0]))

typedef enum { LIST, SEARCH, DISTRICT, ACTIONS, SAVING } View_t;
typedef enum { QUIET, SAVED, MEMORY_FULL, WRITE_FAILED, USE_MEMORY, LISTEN_FAILED } Message_t;

static const RepeaterFeature_t *radio;
static View_t view;
static Message_t message;
static TextEntry_t text;
static char query[FILTER_LEN + 1u], draft[FILTER_LEN + 1u];
static uint16_t selected, top, shown, slot;
static uint8_t district, draft_district, action;
static uint32_t listen_at;
static bool polish, listening, tune_pending, redraw, new_view;

/* The radio's font uses its own single-byte codes for Polish letters. */
static const char *label(const char *pl, const char *en) { return polish ? pl : en; }

static bool matches(uint16_t index, const char *pattern)
{
	const char *call = repeaters[index].call;
	if (district != ALL_DISTRICTS &&
	    (call[0] != 'S' || call[1] != 'R' || call[2] != '0' + district))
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

static void enter(void)
{
	radio = APP_Repeater();
	polish = radio->polish();
	district = ALL_DISTRICTS;
	query[0] = 0;
	listening = false;
	apply_filter();
}

static void leave(void) { stop_listening(); }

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

static AppsResult_t key(KEY_Code_t k)
{
	if (view == SEARCH) {
		TextResult_t result = TEXT_Key(&text, k, gAppsUptimeMs);
		if (result == TEXT_DONE) {
			memcpy(query, draft, sizeof query);
			apply_filter();
		} else if (result == TEXT_CANCEL) {
			switch_view(LIST);
			queue_listen();
		} else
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
		if (k == KEY_EXIT) {
			switch_view(LIST);
			queue_listen();
		} else if (k == KEY_UP || k == KEY_DOWN) {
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
			district = digit >= 0 ? (uint8_t)digit : draft_district;
			apply_filter();
		} else if (k == KEY_UP || k == KEY_DOWN) {
			draft_district = (uint8_t)((draft_district + (k == KEY_UP ? 10u : 1u)) % 11u);
			redraw = true;
		} else if (k == KEY_EXIT) {
			switch_view(LIST);
			queue_listen();
		}
		return APPS_STAY;
	}
	if (k == KEY_EXIT)
		return APPS_EXIT;
	if (k == KEY_UP || k == KEY_DOWN) {
		if (selected != COUNT)
			move(k);
	} else if (k == KEY_EQUALS) {
		listening = !listening;
		message = QUIET;
		queue_listen();
		redraw = true;
	} else if (k == KEY_1) {
		stop_listening();
		memcpy(draft, query, sizeof draft);
		TEXT_Start(&text, draft, FILTER_LEN, TEXT_NAME);
		switch_view(SEARCH);
	} else if (k == KEY_VM) {
		stop_listening();
		draft_district = district;
		switch_view(DISTRICT);
	} else if (k == KEY_MENU && selected != COUNT) {
		stop_listening();
		action = 0;
		message = QUIET;
		switch_view(ACTIONS);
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

static void draw_list(void)
{
	char line[24], area[11];
	district_text(area, district);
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
	Print(6, selected == COUNT ? "" : repeaters[selected].qth, COLOR_INFO);
	switch (message) {
	case SAVED:
		PutInt(Put(line, label("ZAPISANO W KAN. ", "SAVED IN CH ")), slot + 1);
		Print(7, line, COLOR_ACCENT);
		break;
	case MEMORY_FULL: Print(7, label("BRAK WOLNEGO KANA\203U", "NO FREE MEMORY"), COLOR_WARN); break;
	case WRITE_FAILED: Print(7, label("B\203\200D ZAPISU", "SAVE FAILED"), COLOR_WARN); break;
	case LISTEN_FAILED: Print(7, label("ODS\203UCH NIEDOST\202PNY", "LISTEN UNAVAILABLE"), COLOR_WARN); break;
	default: Print(7, listening ? label("ODS\203UCH W\203.", "LISTEN ON") : label("ODS\203UCH WY\203.", "LISTEN OFF"), COLOR_DIM); break;
	}
	Print(8, label("= ODS\203UCH  MENU WYB.", "= LISTEN  MENU PICK"), COLOR_DIM);
	Print(9, label("1 SZUKAJ  V/M OKR\202G", "1 SEARCH  V/M AREA"), COLOR_DIM);
}

static void draw(void)
{
	char line[22];
	if (view == LIST) {
		draw_list();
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
		draw();
		redraw = new_view = false;
	}
	return APPS_STAY;
}

USER_APP_RX("REPEATERS", enter, key, tick, leave,
            "UP/DOWN  BROWSE\n=  LISTEN\n1  SEARCH CALLSIGN\nV/M  DISTRICT\nMENU  VFO OR MEMORY\nEXIT  BACK");
