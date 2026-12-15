/* The Polish LCD catalog. The menu and remote protocol retain their existing English setting identifiers. */
#include <stdbool.h>
#include "ui/lang.h"
#include "store/sq3a.h"

typedef struct {
	const char *id, *title;
	uint32_t help_key;
	const char *help;
	bool native_text;
} AppLocale_t;
typedef struct { const char *id, *key, *title; } AppShortcut_t;
typedef struct { uint16_t id, pl; } AppPhrase_t;
#include "ui/apps_pl.inc"

static int text_cmp(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return (unsigned char)*a - (unsigned char)*b;
}

static const AppLocale_t *app_locale(const char *id)
{
	if (!id)
		return 0;
	for (unsigned i = 0; i < sizeof app_labels / sizeof app_labels[0]; i++)
		if (text_cmp(id, app_labels[i].id) == 0)
			return &app_labels[i];
	return 0;
}

const char *UI_AppName(const char *id)
{
	const AppLocale_t *app = gSq3a.language ? app_locale(id) : 0;
	return app ? app->title : id;
}

const char *UI_AppShortcutName(const char *id, const char *shortcut)
{
	if (gSq3a.language)
		for (unsigned i = 0; i < sizeof app_shortcuts / sizeof app_shortcuts[0]; i++)
			if (text_cmp(id, app_shortcuts[i].id) == 0 && text_cmp(shortcut, app_shortcuts[i].key) == 0)
				return app_shortcuts[i].title;
	return shortcut;
}

const char *UI_AppHelp(const char *id, const char *help)
{
	const AppLocale_t *app = gSq3a.language && help ? app_locale(id) : 0;
	if (app) {
		uint32_t key = 2166136261u;
		for (const char *p = help; *p; p++)
			key = (key ^ (uint8_t)*p) * 16777619u;
		if (key == app->help_key)
			return app->help;
	}
	return help;
}

#if defined(SPLIT_IMAGE) && SPLIT_IMAGE && !CORE_BUILD
static uintptr_t s_app_start, s_app_end;

void UI_AppTextScope(const char *id, uintptr_t base, unsigned size)
{
	const AppLocale_t *app = app_locale(id);
	s_app_start = app && !app->native_text ? base : 0;
	s_app_end = s_app_start ? base + size : 0;
}

const char *UI_AppText(const char *text)
{
	uintptr_t p = (uintptr_t)text;
	/* Only literals in a known running module. User content and formatted buffers are outside this image. */
	if (!gSq3a.language || p < s_app_start || p >= s_app_end || !*text)
		return text;
	unsigned lo = 0, hi = sizeof app_phrases / sizeof app_phrases[0];
	while (lo < hi) {
		unsigned i = lo + (hi - lo) / 2u;
		int cmp = text_cmp(text, app_phrase_text + app_phrases[i].id);
		if (!cmp)
			return app_phrase_text + app_phrases[i].pl;
		if (cmp < 0)
			hi = i;
		else
			lo = i + 1u;
	}
	const char *title = UI_AppName(text);
	return title == text ? UI_Local(text) : title;
}
#else
void UI_AppTextScope(const char *id, uintptr_t base, unsigned size) { (void)id; (void)base; (void)size; }
#endif

static const struct {
	const char *id, *pl;
} labels[] = {
	{ "SYSTEM", "SYSTEM" },
	{ "SYSTEM + ", "SYSTEM + " },
	{ "REGION", "REGION" },
	{ "AUTO", "AUTO" },
	{ "ASK", "PYTAJ" },
	{ "PART OF THE SYSTEM", "CZ" PL_E PL_S PL_C " SYSTEMU" },
	{ "MEMORY ERROR", "B" PL_L PL_A "D PAMI" PL_E "CI" },
	{ "NO EXT FLASH", "BRAK ZEWN. FLASH" },
	{ "LOAD S0 V0 X0", "WCZ. S0 V0 X0" },
	{ "SCAN ", "SKAN " },
	{ "STEP ", "KROK " },
	{ "CODE ", "KOD  " },
	{ "MONITOR", "NAS" PL_L "UCH" },
	{ "TONE OK", "TON ZGODNY" },
	{ "NO TONE MATCH", "TON NIEZGODNY" },
	{ "TONE SCAN ", "SKAN TONU " },
	{ "TX ENDS IN ", "KONIEC TX ZA " },
	{ "TX TIME OUT", "LIMIT CZASU TX" },
	{ "TX BY PTT-A+B", "NADAWANIE PTT-A+B" },
	{ "TX BY PTT-A", "NADAWANIE PTT-A" },
	{ "TX BY PTT-B", "NADAWANIE PTT-B" },
	{ "NO TX HERE", "NADAWANIE ZABLOK." },
	{ "KEYS UNLOCKED", "KLAWISZE ODBLOK." },
	{ "1:INFO", "1:DANE" },
	{ "KEY", "KLAWISZ" },
	{ "ROWS", "RZ" PL_E "DY" },
	{ "DEPLETED", "ROZ" PL_L "ADOW." },
	{ "NOW     ", "OBECNIE " },
	{ "ON FROM ", "START OD " },
	{ "CHARGE THE BATTERY", "NA" PL_L "ADUJ AKUMULATOR" },
	{ "OR SWITCH OFF", "LUB WY" PL_L PL_A "CZ RADIO" },
	{ "KEY ", "KOD " },
	{ "PAIRED, ENCRYPTED", "SPAROWANO, SZYFR." },
	{ "PAIR FAILED  5 AGAIN", "B" PL_L PL_A "D PARY  5 PON" PL_O "W" },
	{ "PAIRING ON ", "PAROWANIE " },
	{ "S  5 OFF", "S  5 WY" PL_L "." },
	{ "5 PAIRING MODE", "5 PAROWANIE" },
	{ "PINS OK", "LINIE OK" },
	{ "PINS ??", "B" PL_L PL_A "D LINII" },
	{ "SKIP ", "POM. " },
	{ "FLASH OK", "PAMI" PL_E PL_C " OK" },
	{ "FLASH BAD", "B" PL_L PL_A "D PAMI" PL_E "CI" },
	{ "T1 BOOT", "T1 START" },
	{ "W1 FIXED", "W1 NAPRAWA" },
	{ "CPS CABLE", "CPS PRZEW" PL_O "D" },
	{ "PROGRAMMING BT", "PROGRAMOWANIE BT" },
	{ "FM RADIO", "RADIO FM" },
	{ "VOL ", "G" PL_L ". " },
	{ "SENDING...", "WYSY" PL_L "ANIE..." },
	{ "CALLING...", "WYWO" PL_L "YWANIE..." },
	{ "SENT", "WYS" PL_L "ANO" },
	{ "RECEIVED", "ODEBRANO" },
	{ "SENDING", "WYSY" PL_L "ANIE" },
	{ "DELIVERED", "DOSTARCZONO" },
	{ "NOT DELIVERED", "NIEDOSTARCZONA" },
	{ "NO ANSWER", "BRAK ODPOWIEDZI" },
	{ "TX REFUSED", "NADAWANIE ZABLOK." },
	{ "NO ANSWER: THE CHIP", "BRAK ODP. UK" PL_L "ADU" },
	{ "STILL SENDING", "TRWA WYSY" PL_L "ANIE" },
	{ "STOPPED", "ZATRZYMANO" },
	{ "NO MESSAGES YET", "BRAK WIADOMO" PL_S "CI" },
	{ " BAD ", " B" PL_L PL_E "DY " },
	{ "TRY ", "PR" PL_O "BA " },
	{ "  EXIT STOPS", "  EXIT STOP" },
	{ "1 WRITE   2 QUICK", "1 PISZ  2 GOTOWE" },
	{ "1 ANSWER   EXIT BACK", "1 ODPOW.   EXIT WR" PL_O PL_C },
	{ "EXIT BACK", "EXIT WR" PL_O PL_C },
	{ "MENU SEND * DEL F 123", "MENU WY" PL_S "LIJ *USU" PL_N " F123" },
	{ "MENU SEND  EXIT BACK", "MENU WY" PL_S "LIJ EXIT WR" PL_O PL_C },
	{ "SQUELCH ", "BRAMKA  " },
	{ "CHANNEL", "KANA" PL_L "Y" },
	{ "SCAN", "SKANOWANIE" },
	{ "TRANSMIT", "NADAWANIE" },
	{ "APPS", "APLIKACJE" },
	{ "BUTTON MAP", "MAPA KLAWISZY" },
	{ "QUICK MENU", "SZYBKIE MENU" },
	{ "SET SHORTCUT", "PRZYPISZ SKR" PL_O "T" },
	{ "SELECT ITEM", "WYBIERZ POZYCJ" PL_E },
	{ "NO ITEMS", "BRAK POZYCJI" },
	{ "MENU: OPEN", "MENU OTW" PL_O "RZ" },
	{ "MENU: ASSIGN", "MENU: PRZYPISZ" },
	{ "# EDIT * CLEAR EXIT", "# EDYC. * USU" PL_N " EXIT" },
	{ "EMPTY", "WOLNE" },
	{ "UNAVAILABLE", "NIEDOST" PL_E "PNE" },
	{ "ABOUT", "O RADIU" },
	{ "WATCH MODE", "TRYB ODS" PL_L "UCHU" },
	{ "NEXT WATCH MODE", "NAST" PL_E "PNY TRYB VFO" },
	{ "WATCH MODE MENU", "MENU TRYBU VFO" },
	{ "MEMORY", "PAMI" PL_E PL_C },
	{ "SCAN MODE", "TRYB SKANOWANIA" },
	{ "DW RESUME", "POWR" PL_O "T DUAL WATCH" },
	{ "DW: MANUAL PAUSE", "DUAL WATCH: PAUZA" },
	{ "DTMF RX", "DEKODOWANIE DTMF" },
	{ "BATTERY CAL", "KALIBR. BATERII" },
	{ "SET CURRENT 100%", "USTAW OBECNE 100%" },
	{ "ENTER PERCENT", "WPISZ PROCENT" },
	{ "TYPE 0-100%. * DELETES A DIGIT.", "WPISZ 0-100%. * USUWA CYFR" PL_E "." },
	{ "PARTIAL CHARGE ONLY", "USTAW PRZY 1-99%" },
	{ "MAX 100%", "MAKS. 100%" },
	{ "RESET SCALE", "PRZYWR" PL_O PL_C " SKAL" PL_E },
	{ "FACTORY SCALE", "SKALA FABRYCZNA" },
	{ "BOOT SCREEN", "EKRAN STARTOWY" },
	{ "S-METER", "S-METR" },
	{ "SIGNAL LEVEL", "SI" PL_L "A SYGNA" PL_L "U" },
	{ "UP/DN ZOOM  EXIT", "G/D ZOOM  EXIT" },
	{ "UP/DN ZOOM  MENU REF", "G/D ZOOM  MENU PUNKT" },
	{ "UP/DN  ZOOM\nMENU  SET REFERENCE\nEXIT  BACK", "UP/DN  ZOOM\nMENU  PUNKT ODNIESIENIA\nEXIT  WR" PL_O PL_C },
	{ "S-METER RATE", "OD" PL_S "WIE" PL_Z_DOT "ANIE S-METRU" },
	{ "DAYLIGHT DISPLAY", "JASNY EKRAN" },
	{ "CHANNEL TAGS", "STYL OZNACZE" PL_N },
	{ "CLASSIC", "KLASYCZNY" },
	{ "SUBTLE", "DELIKATNY" },
	{ "DAYLIGHT ON", "JASNY EKRAN W" PL_L "." },
	{ "DAYLIGHT OFF", "JASNY EKRAN WY" PL_L "." },
	{ "LIVE", "BIE" PL_Z_DOT PL_A "CE" },
	{ "PEAK", "MAKS" },
	{ "TICK ON", "TON W" PL_L "." },
	{ "TICK OFF", "TON WY" PL_L "." },
	{ "S + DBM", "S + dBm" },
	{ "S ONLY", "TYLKO S" },
	{ "DBM ONLY", "TYLKO dBm" },
	{ "LED INTERVAL", "ODST" PL_E "P B" PL_L "YSK" PL_O "W" },
	{ "MW RESUME", "POWR" PL_O "T MW" },
	{ "MW RETURN CH", "CEL POWROTU MW" },
	{ "MW SKIP TIME", "CZAS POMINI" PL_E "CIA MW" },
	{ "LAST HEARD", "OSTATNI ODBI" PL_O "R" },
	{ "ASSIGNED VFO-B", "DOMY" PL_S "LNE VFO-B" },
	{ "MW A PRIORITY", "PRIORYTET A" },
	{ "MW SMART", "INTELIGENTNY MW" },
	{ "MW FAST", "SZYBKIE MW" },
	{ "MW: A TRANSMIT", "MW: NADAWANIE NA A" },
	{ "MW: RX ON VFO-A", "MW: ODBI" PL_O "R NA VFO-A" },
	{ "MW: CARRIER VFO-A", "MW: NO" PL_S "NA NA VFO-A" },
	{ "MW: CARRIER VFO-B", "MW: NO" PL_S "NA NA VFO-B" },
	{ "MW: TIMED SKIP", "MW: POMINI" PL_E "CIE CZAS." },
	{ "MW: FREQ SKIPPED", "MW: POMINI" PL_E "TA CZ." },
	{ "MW: SKIP LIST FULL", "MW: PE" PL_L "NA LISTA" },
	{ "TEXT", "TEKST" },
	{ "PICTURE", "OBRAZ" },
	{ "BATTERY BELOW 80%", "AKUMULATOR < 80%" },
	{ "MENU: SAVE", "MENU: ZAPISZ" },
	{ "SHOW SCAN CH", "POKA" PL_Z_DOT " KAN. SKANU" },
	{ "SCAN PAUSED", "SKAN CZEKA" },
	{ "LAST RX", "OST. RX" },
	{ "LAST TX", "OST. TX" },
	{ "SINGLE VFO VIEW", "WIDOK JEDNEGO VFO" },
	{ "RX/TX HISTORY", "HISTORIA RX/TX" },
	{ "HISTORY + GRAPH", "HISTORIA + WYKRES" },
	{ "RX DURATION", "CZAS ODBIORU" },
	{ "TX DURATION", "CZAS NADAWANIA" },
	{ "RX PEAK", "SZCZYT RX" },
	{ "= SIGNAL  EXIT BACK", "= SYGNA" PL_L " EXIT WR" PL_O PL_C },
	{ "MENU REF  = RX/TX", "MENU ODN.  = RX/TX" },
	{ "MW: NO REPLY CH", "BRAK KANA" PL_L "U TX" },
	{ "MW: B RX ONLY", "B: TYLKO ODBI" PL_O "R" },
	{ "MW: CHECK B LIST", "MW: SPRAWD" PL_Z_ACUTE " LIST" PL_E " B" },
	{ "MW: B CHANGED", "MW: ZMIANA KANA" PL_L "U B" },
	{ "MW: B TRANSMIT", "MW: NADAWANIE VFO-B" },
	{ "MULTIWATCH ACTIVE", "MULTIWATCH AKTYWNE" },
	{ "MULTIWATCH PAUSED", "MW WSTRZYMANE" },
	{ "MW: RESUME IN", "MW: POWR" PL_O "T ZA" },
	{ "MW: NO CHANNELS", "BRAK KANA" PL_L PL_O "W" },
	{ "MW: RX ON VFO-B", "MW: ODBI" PL_O "R NA VFO-B" },
	{ "SQUELCH", "BLOKADA SZUM" PL_O "W" },
	{ "VOLUME", "G" PL_L "O" PL_S "NO" PL_S PL_C },
	{ "STEP", "KROK" },
	{ "BANDWIDTH", "SZEROKO" PL_S PL_C " PASMA" },
	{ "MODULATION", "MODULACJA" },
	{ "RX TONE", "TON ODBIORU" },
	{ "TX TONE", "TON NADAWANIA" },
	{ "SHIFT", "KIERUNEK SHIFTU" },
	{ "OFFSET", "ODST" PL_E "P TX/RX" },
	{ "TX POWER", "MOC NADAWANIA" },
	{ "TONE SCAN", "SKAN TON" PL_O "W" },
	{ "TSCAN SAVE", "ZAPIS TONU" },
	{ "SAVE CH", "ZAPISZ KANA" PL_L },
	{ "DEL CH", "USU" PL_N " KANA" PL_L },
	{ "SCAN ADD", "SKANUJ KANA" PL_L },
	{ "CH NAME", "NAZWA KANA" PL_L "U" },
	{ "FREQUENCY", "CZ" PL_E "STOTLIWO" PL_S PL_C },
	{ "SCAN FROM", "SKAN OD" },
	{ "SCAN TO", "SKAN DO" },
	{ "RADIO NAME", "NAZWA RADIA" },
	{ "ZONE", "STREFA" },
	{ "BACKLIGHT", "POD" PL_S "WIETLENIE" },
	{ "BEEP", "D" PL_Z_ACUTE "WI" PL_E "K KLAWISZY" },
	{ "KEY SOUND", "TYP D" PL_Z_ACUTE "WI" PL_E "KU KLAW." },
	{ "CLICK", "KLIK" },
	{ "TONE", "TON" },
	{ "TX TIMEOUT", "LIMIT CZASU TX" },
	{ "BUSY LOCK", "BLOKADA ZAJ" PL_E "TEGO" },
	{ "TAIL ELIM", "T" PL_L "UMIENIE KO" PL_N "CA" },
	{ "RPT TAIL", "KONIEC PRZEM." },
	{ "SIDETONE", "ODS" PL_L "UCH DTMF" },
	{ "VOX LEVEL", "PR" PL_O "G VOX" },
	{ "VOX DELAY", "OP" PL_O PL_Z_ACUTE "NIENIE VOX" },
	{ "DTMF HOLD", "CZAS DTMF" },
	{ "AUTO LOCK", "AUTO BLOKADA" },
	{ "MENU EXIT", "CZAS MENU" },
	{ "SHOW A AS", "WIDOK A" },
	{ "SHOW B AS", "WIDOK B" },
	{ "BATTERY", "AKUMULATOR" },
	{ "SLEEP", "U" PL_S "PIENIE" },
	{ "BAT SAVE", "OSZCZ" PL_E "DZANIE" },
	{ "= PRESS", "= KR" PL_O "TKO" },
	{ "= DOUBLE", "= PODW" PL_O "JNIE" },
	{ "= HOLD", "= PRZYTRZYMAJ" },
	{ "LOCK PTT", "BLOKADA PTT" },
	{ "LAMP PRESS", "LATARKA KR" PL_O "TKO" },
	{ "A/B HOLD", "A/B PRZYTRZYMAJ" },
	{ "V/M HOLD", "V/M PRZYTRZYMAJ" },
	{ "MENU HOLD", "MENU PRZYTRZYMAJ" },
	{ "AM FIX", "KOREKCJA AM" },
	{ "CHG SLEEP", "SEN PRZY " PL_L "ADOW." },
	{ "MIC GAIN", "WZMOCN. MIKR." },
	{ "MIC METER", "POZIOM MIKR." },
	{ "MIC", "MIKR" },
	{ "AWAKE LED", "PULS CZUWANIA" },
	{ "LED", "DIODA" },
	{ "LED+BACKLIGHT", "DIODA + POD" PL_S "W." },
	{ "LOW BATTERY LED", "ALARM BATERII" },
	{ "LANGUAGE", "J" PL_E "ZYK" },
	{ "MENU VERSION", "WERSJA MENU" },
	{ "V1 CLASSIC", "V1 KLASYCZNE" },
	{ "V2 DETAILS", "V2 Z OPISEM" },
	{ "MENU OK  EXIT BACK", "MENU OK  EXIT WR" PL_O PL_C },
	{ "SLEEP NOW", "U" PL_S "PIJ TERAZ" },
	{ "KEY TEST", "TEST PRZYCISK" PL_O "W" },
	{ "TASK MANAGER", "MENED" PL_Z_DOT "ER ZADA" PL_N },
	{ "TX LOCK", "BLOKADA TX" },
	{ "PC INSTALL", "INSTALACJA Z PC" },
	{ "OFF", "WY" PL_L "." },
	{ "ON", "W" PL_L "." },
	{ "SINGLE VFO", "JEDNO VFO" },
	{ "SINGLE WATCH", "POJEDYNCZY ODS" PL_L "UCH" },
	{ "DUAL WATCH", "PODW" PL_O "JNY ODS" PL_L "UCH" },
	{ "ACTIVE SCAN", "AKTYWNY SKAN" },
	{ "ALWAYS", "ZAWSZE" },
	{ "BOTH", "OBA" },
	{ "NAME", "NAZWA" },
	{ "FREQ", "CZ" PL_E "ST." },
	{ "NUMBER", "NUMER" },
	{ "KEYS", "KLAWISZE" },
	{ "HELP", "POMOC" },
	{ "UP/DN PAGE EXIT", "G/D STRONA EXIT" },
	{ "1-7 EDIT  MENU", "1-7 EDYCJA MENU" },
	{ "EXIT: BACK", "EXIT: WR" PL_O PL_C },
	{ "NONE", "BRAK" },
	{ "POWER", "MOC" },
	{ "LAMP", "LATARKA" },
	{ "FLASHLIGHT OFF", "LATARKA WY" PL_L "." },
	{ "FLASHLIGHT ON", "LATARKA CI" PL_A "G" PL_L "A" },
	{ "FLASHLIGHT: 5S", "LATARKA CO 5 S" },
	{ "FLASHLIGHT: 3S", "LATARKA CO 3 S" },
	{ "FLASHLIGHT: 1S", "LATARKA CO 1 S" },
	{ "KEY LOCK", "BLOKADA KLAW." },
	{ "SQUELCH +", "BLOK. SZUM" PL_O "W +" },
	{ "SQUELCH -", "BLOK. SZUM" PL_O "W -" },
	{ "REVERSE", "ZAMIANA RX/TX" },
	{ "CH TO VFO", "KANA" PL_L " DO VFO" },
	{ "ICON", "IKONA" },
	{ "PERCENT", "PROCENTY" },
	{ "VOLTS", "WOLTY" },
	{ "1 HOUR", "1 GODZ." },
	{ "2 HOURS", "2 GODZ." },
	{ "TIME", "CZAS" },
	{ "CARRIER", "NO" PL_S "NA" },
	{ "SEARCH", "ZATRZYMANIE" },
	{ "CHANNELS", "KANA" PL_L "Y" },
	{ "WIDE", "SZEROKIE" },
	{ "NARROW", "W" PL_A "SKIE" },
	{ "BROADCAST", "RADIO FM" },
	{ "HIGH", "WYSOKA" },
	{ "LOW", "NISKA" },
	{ "START", "URUCHOM" },
	{ "STOP", "ZATRZYMAJ" },
	{ "OPEN", "OTW" PL_O "RZ" },
	{ "RX ONLY", "TYLKO ODBI" PL_O "R" },
	{ "PICK", "WYBIERZ" },
	{ "NO FLASH", "BRAK PAMI" PL_E "CI" },
	{ "NO SAVE", "ZAPIS NIEDOST" PL_E "PNY" },
	{ "PRESS MENU", "NACI" PL_S "NIJ MENU" },
	{ "NO ZONES", "BRAK STREF" },
	{ "VFO: NONE", "VFO: BRAK" },
	{ "ALL", "WSZYSTKIE" },
	{ "NO NAME", "BEZ NAZWY" },
	{ "NO SUCH APP", "BRAK APLIKACJI" },
	{ "DELETE?", "USUN" PL_A PL_C "?" },
	{ "MENU YES   EXIT NO", "MENU TAK   EXIT NIE" },
	{ "DELETED", "USUNI" PL_E "TO" },
	{ "PRESS IT ON THE RADIO", "NACI" PL_S "NIJ NA RADIU" },
	{ "SCAN LIST", "LISTA SKANU" },
	{ "MW SELECTION", "SK" PL_L "AD MW" },
	{ "MW CUSTOM LIST", "W" PL_L "ASNA LISTA" },
	{ "MW AUTO B", "AUTO VFO-B" },
	{ "MW SAVE FAILED", "B" PL_L PL_A "D ZAPISU LISTY" },
	{ "MENU +/-  # SAVE", "MENU +/-  # ZAPISZ" },
	{ "MENU START  * EDIT", "MENU START  * EDYTUJ" },
	{ "ALL CHANNELS", "WSZYSTKIE KANA" PL_L "Y" },
	{ "MENU: START", "MENU: URUCHOM" },
	{ "MENU: RESUME", "MENU: WZN" PL_O "W" },
	{ "MENU: PAUSE", "MENU: WSTRZYMAJ" },
	{ "MENU: VFO SCAN", "MENU: SKAN VFO" },
	{ "ACTIVE SCAN PAUSED", "SKAN WSTRZYMANY" },
	{ "SCAN: NO CHANNELS", "BRAK KANA" PL_L PL_O "W" },
	{ "SCAN: B RECEIVING", "SKAN: ODBI" PL_O "R NA B" },
	{ "SCAN CANCELLED", "SKAN ANULOWANY" },
	{ "SKIPPED (1 UNDOES)", "POMINI" PL_E "TO (COFNIJ 1)" },
	{ "SKIPS CLEARED", "USUNI" PL_E "TO POMINI" PL_E "CIA" },
	{ "VOX ON", "VOX W" PL_L "." },
	{ "VOX OFF", "VOX WY" PL_L "." },
	{ "MONITOR ON", "MONITOR W" PL_L "." },
	{ "MONITOR OFF", "MONITOR WY" PL_L "." },
	{ "POWER LOW", "NISKA MOC" },
	{ "POWER HIGH", "WYSOKA MOC" },
	{ "NEW", "NOWY" },
	{ "USED", "ZAJ" PL_E "TY" },
	{ "SURE?", "NA PEWNO?" },
	{ "APP NOT INSTALLED", "BRAK APLIKACJI" },
	{ "OPENING...", "OTWIERANIE..." },
	{ "APP IS DAMAGED", "USZKODZONA APLIKACJA" },
	{ "APP TOO OLD", "ZBYT STARA APLIKACJA" },
	{ "NO ROOM TO RUN", "BRAK MIEJSCA" },
	{ "UPDATE THE SYSTEM", "ZAKTUALIZUJ SYSTEM" },
	{ "FLASH MAP", "MAPA FLASH" },
	{ "FLASH WRITE", "B" PL_L PL_A "D ZAPISU FLASH" },
	{ "NOT IN THIS BUILD", "BRAK W TEJ WERSJI" },
	{ "BATTERY LOW", "S" PL_L "ABY AKUMULATOR" },
	{ "CHANNEL DELETED", "USUNI" PL_E "TO KANA" PL_L },
	{ "CHANNEL SAVE FAILED", "B" PL_L PL_A "D ZAPISU KANA" PL_L "U" },
	{ "SET OFFSET FIRST", "NAJPIERW ODST" PL_E "P" },
	{ "CHANNEL SAVED", "ZAPISANO KANA" PL_L },
	{ "CHANNEL TO VFO", "KANA" PL_L " DO VFO" },
	{ "DELETE FAILED", "B" PL_L PL_A "D USUWANIA" },
	{ "EMPTY: KEY = 5 MIN", "PUSTO: = NA 5 MIN" },
	{ "FM RECEIVER FAILED", "B" PL_L PL_A "D ODBIORNIKA FM" },
	{ "KEYS LOCKED", "KLAWISZE ZABLOK." },
	{ "LOCKED: HOLD *", "BLOKADA: PRZYTRZ. *" },
	{ "NAME SAVED", "ZAPISANO NAZW" PL_E },
	{ "NO SHIFT HERE", "BRAK SHIFTU" },
	{ "ON FOR 5 MIN MORE", "W" PL_L PL_A "CZONO NA 5 MIN" },
	{ "PAIR YOUR PHONE NOW", "SPARUJ TELEFON" },
	{ "PHONE PAIRED", "TELEFON SPAROWANY" },
	{ "BT PAIRING", "PAROWANIE BT" },
	{ "BLE COMPATIBILITY", "ZGODNO" PL_S PL_C " BLE" },
	{ "BT DEVICE NAME", "NAZWA BLUETOOTH" },
	{ "ENTER PIN ON DEVICE", "WPISZ PIN W URZ" PL_A "DZ." },
	{ "DEVICE PAIRED", "URZ" PL_A "DZENIE SPAROWANE" },
	{ "ACTIVE BT LINK", "AKTYWNE PO" PL_L PL_A "CZENIE" },
	{ "DISCONNECT TO PAIR?", "ROZ" PL_L PL_A "CZY" PL_C " SPRZ" PL_E "T?" },
	{ "DISCONNECTING BT", "ROZ" PL_L PL_A "CZANIE BT" },
	{ "BT DISCONNECT FAILED", "B" PL_L PL_A "D ROZ" PL_L PL_A "CZENIA" },
	{ "BT LINK LOST", "PO" PL_L PL_A "CZENIE UTRACONE" },
	{ "MENU YES  EXIT NO", "MENU TAK  EXIT NIE" },
	{ "EXIT CANCEL", "EXIT ANULUJ" },
	{ "BT PAIR FAILED", "B" PL_L PL_A "D PAROWANIA" },
	{ "PAIRING IN PROGRESS", "TRWA PAROWANIE" },
	{ "FIND RADIO VIA BLE", "WYSZUKAJ RADIO W BLE" },
	{ "BT PAIRING CLOSED", "PAROWANIE ZAMKNI" PL_E "TE" },
	{ "MENU AGAIN  EXIT", "MENU PON" PL_O "W  EXIT" },
	{ "SAFE START", "BEZPIECZNY START" },
	{ "SAVE FAILED", "B" PL_L PL_A "D ZAPISU" },
	{ "SAVED", "ZAPISANO" },
	{ "TX BY VOX", "NADAWANIE PRZEZ VOX" },
	{ "VERSION", "WERSJA" },
	{ "BUILD", "KOMPIL." },
	{ "BUILT UTC", "KOMPILACJA UTC" },
	{ "SYSTEM INFO", "DANE SYSTEMU" },
	{ "UPDATE", "AKTUALIZACJA" },
	{ "PROGRAMMING", "PROGRAMOWANIE" },
	{ "READING DATA", "ODCZYT DANYCH" },
	{ "WRITING DATA", "ZAPIS DANYCH" },
	{ "STARTUP IMAGE", "OBRAZ STARTOWY" },
	{ "FONT TRANSFER", "PRZESY" PL_L "ANIE CZCIONKI" },
	{ "DELETE", "USUWANIE" },
	{ "RECEIVING", "ODBIERANIE" },
	{ "APP", "APLIKACJA" },
	{ "FAILED", "NIEPOWODZENIE" },
	{ "RESTARTING...", "PONOWNE URUCHOMIENIE" },
	{ "LINK LOST", "UTRACONO PO" PL_L PL_A "CZENIE" },
	{ "WRITE FAILED", "B" PL_L PL_A "D ZAPISU" },
	{ "flash", "B" PL_L PL_A "D PAMI" PL_E "CI FLASH" },
	{ "crc", "B" PL_L PL_A "D SUMY CRC" },
	{ "not for this system", "NIEZGODNA Z SYSTEMEM" },
	{ "no room", "BRAK MIEJSCA" },
	{ "KEEP THE LINK AND", "NIE ROZ" PL_L PL_A "CZAJ" },
	{ "THE RADIO ON", "NIE WY" PL_L PL_A "CZAJ RADIA" },
	{ "WAITING FOR THE PC", "OCZEKIWANIE NA DANE" },
	{ "EXIT   CANCEL", "EXIT   ANULUJ" },
	{ "NO TX: UPDATING", "TX ZABLOK. AKTUAL." },
	{ "UPDATE AVAILABLE", "JEST AKTUALIZACJA" },
	{ "DELETE THESE APPS?", "USUN" PL_A PL_C " APLIKACJE?" },
	{ "DELETE THIS APP?", "USUN" PL_A PL_C " APLIKACJ" PL_E "?" },
	{ " APP", " APL." },
	{ " APPS", " APL." },
	{ "MENU DELETE", "MENU USU" PL_N },
	{ "MENU INSTALL", "MENU INSTALUJ" },
	{ "EXIT KEEP", "EXIT ZACHOWAJ" },
	{ "EXIT LATER", "EXIT P" PL_O PL_Z_ACUTE "NIEJ" },
	{ "UP", "G" PL_O "RA" },
	{ "DOWN", "D" PL_O PL_L },
	{ "UPDATE UNDER WAY", "TRWA AKTUALIZACJA" },
	{ "MENU    YES\nEXIT    LATER\nUP/DOWN WHAT IS NEW\nTHE PC OR PHONE SENDS\nTHE UPDATE; THE RADIO\nRESTARTS AT THE END.",
	  "MENU    INSTALUJ\nEXIT    P" PL_O PL_Z_ACUTE "NIEJ\nG" PL_O "RA/D" PL_O PL_L "  ZMIANY\nNIE ROZ" PL_L PL_A "CZAJ\nNIE WY" PL_L PL_A "CZAJ RADIA\nRADIO SAMO SI" PL_E " WZNOWI" },
	{ "SOFTWARE", "OPROGRAMOWANIE" },
	{ "WEBSITE", "STRONA WWW" },
	{ "BUY A COFFEE", "POSTAW KAW" PL_E },
	{ "1  WEBSITE", "1  STRONA" },
	{ "2  COFFEE", "2  KAWA" },
	{ "UPSTREAM BASE", "BAZA PROJEKTU" },
	{ "UP/DOWN  EXIT", "G" PL_O "RA/D" PL_O PL_L "  EXIT" },
	{ "*: RESCUE", "*: RATUNEK" },
	{ "USB RESCUE...", "RATUNEK USB..." },
#if DEBUGGING
	{ "DEBUG ON", "DEBUG W" PL_L },
	{ "DEBUG OFF", "DEBUG WY" PL_L },
#endif
	{ "MAIN", "EKRAN G" PL_L PL_O "WNY" },
	{ "SHORTCUTS", "SKR" PL_O "TY" },
	{ "YOUR BUTTONS:", "TWOJE SKR" PL_O "TY:" },
	{ "2 X2 =", "2 2X =" },
	{ "3 HOLD =", "3 D" PL_L "UGO =" },
	{ "4 LAMP", "4 LAMPKA" },
	{ "HOLD A/B V/M MENU", "D" PL_L "UGO A/B V/M MENU" },
	{ "X2 =  ", "2X =  " },
	{ "HOLD =  ", "D" PL_L ". =  " },
	{ "LAMP  ", "LATARKA  " },
	{ "HOLD A/B  ", "D" PL_L ". A/B  " },
	{ "HOLD V/M  ", "D" PL_L ". V/M  " },
	{ "HOLD MENU  ", "D" PL_L ". MENU  " },
	{ "FROM MAIN SCREEN:", "Z EKRANU G" PL_L PL_O "WNEGO:" },
};

const char *UI_Local(const char *text)
{
	if (!gSq3a.language || !text || !*text)
		return text;
	for (unsigned i = 0; i < sizeof labels / sizeof labels[0]; i++) {
		const char *a = labels[i].id, *b = text;
		while (*a && *a == *b) {
			a++;
			b++;
		}
		if (!*a && !*b)
			return labels[i].pl;
	}
	return text;
}
