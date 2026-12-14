/* The Polish LCD catalog. The menu and remote protocol retain their existing English setting identifiers. */
#include "ui/lang.h"
#include "driver/extflash.h"
#include "store/channels.h"
#include "store/settings.h"

#define LANG_REC (STORE_LO + 9u * CHANNEL_SIZE)

uint8_t gUiLanguage;

static const struct {
	const char *id, *pl;
} labels[] = {
	{ "CHANNEL", "KANA" PL_L },
	{ "SCAN", "SKANOWANIE" },
	{ "TRANSMIT", "NADAWANIE" },
	{ "APPS", "APLIKACJE" },
	{ "BUTTON MAP", "MAPA KLAWISZY" },
	{ "ABOUT", "O RADIU" },
	{ "WATCH MODE", "TRYB ODS" PL_L "UCHU" },
	{ "MEMORY", "PAMI" PL_E PL_C },
	{ "SCAN MODE", "TRYB SKANOWANIA" },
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
	{ "AWAKE LED", "DIODA CZUWANIA" },
	{ "LANGUAGE", "J" PL_E "ZYK" },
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
	{ "NONE", "BRAK" },
	{ "POWER", "MOC" },
	{ "LAMP", "LATARKA" },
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
	{ "ALL CHANNELS", "WSZYSTKIE KANA" PL_L "Y" },
	{ "MENU: RESUME", "MENU: WZN" PL_O "W" },
	{ "MENU: PAUSE", "MENU: WSTRZYMAJ" },
	{ "MENU: VFO SCAN", "MENU: SKAN VFO" },
	{ "ACTIVE SCAN PAUSED", "SKAN WSTRZYMANY" },
	{ "SCAN: NO CHANNELS", "BRAK KANA" PL_L PL_O "W" },
	{ "SCAN: B RECEIVING", "SKAN: ODBI" PL_O "R NA B" },
	{ "SCAN: NO TX ON B", "SKAN: ZAKAZ TX NA B" },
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
	{ "BATTERY LOW", "S" PL_L "ABY AKUMULATOR" },
	{ "CHANNEL DELETED", "USUNI" PL_E "TO KANA" PL_L },
	{ "CHANNEL SAVE FAILED", "B" PL_L PL_A "D ZAPISU KANA" PL_L "U" },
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
	{ "SAFE START", "BEZPIECZNY START" },
	{ "SAVE FAILED", "B" PL_L PL_A "D ZAPISU" },
	{ "SAVED", "ZAPISANO" },
	{ "TX BY VOX", "NADAWANIE PRZEZ VOX" },
	{ "VERSION", "WERSJA" },
	{ "BUILD", "KOMPIL." },
	{ "RESCUE", "RATUNEK" },
	{ "SYSTEM INFO", "DANE SYSTEMU" },
	{ "MENU:DEBUG  ELSE:BACK", "MENU:DEBUG EXIT:WR" PL_O PL_C },
	{ "ANY KEY: BACK", "KLAWISZ: POWR" PL_O "T" },
	{ "MAIN", "EKRAN G" PL_L PL_O "WNY" },
	{ "YOUR BUTTONS:", "TWOJE SKR" PL_O "TY:" },
	{ "FROM MAIN SCREEN:", "Z EKRANU G" PL_L PL_O "WNEGO:" },
};

const char *UI_Local(const char *text)
{
	if (!gUiLanguage || !text || !*text)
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

void UI_LanguageLoad(void)
{
	uint8_t r[5];
	EXTFLASH_Read(LANG_REC, r, sizeof r);
	gUiLanguage = r[0] == 'S' && r[1] == 'Q' && r[2] == 'L' && r[3] == '1' && r[4] == 1;
}

bool UI_LanguageSave(void)
{
#if SETTINGS_ENABLE_SAVE
	const uint8_t r[CHANNEL_SIZE] = { 'S', 'Q', 'L', '1', gUiLanguage };
	return STORE_Put(LANG_REC, r) == 0;
#else
	return true;
#endif
}
