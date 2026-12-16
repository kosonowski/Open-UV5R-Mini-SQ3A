/* Menu v2 on the 128x128 LCD: up to five lines of 20 characters per description.
 * Polish letters use the LCD's one-byte glyphs from ui/lang.h. */
static const MenuHelp_t WATCH_HELP[] = {
	{ "SHOWS AND LISTENS TO ONLY THE SELECTED VFO.",
	  "POKAZUJE I NAS" PL_L "UCHUJE TYLKO WYBRANEGO VFO." },
	{ "SHOWS TWO VFOS. LISTENS ONLY TO THE SELECTED ONE.",
	  "POKAZUJE OBA VFO. NAS" PL_L "UCHUJE TYLKO WYBRANEGO." },
	{ "CHECKS VFO A AND VFO B IN TURN.",
	  "SPRAWDZA NAPRZEMIENNIE VFO A I VFO B." },
	{ "ON A, SCANS THE B LIST. SELECT B FOR DUAL WATCH.",
	  "NA A SKANUJE LIST" PL_E " B. WYBIERZ B, ABY W" PL_L PL_A "CZY" PL_C " PODW" PL_O "JNY ODS" PL_L "UCH." },
};

static const MenuHelp_t SCAN_MODE_HELP[] = {
	{ "RESUMES THE SCAN AFTER A TIMED PAUSE, EVEN IF THE SIGNAL CONTINUES.",
	  "WZNAWIA SKAN PO UP" PL_L "YWIE CZASU, NAWET GDY SYGNA" PL_L " TRWA." },
	{ "RESUMES THE SCAN AFTER THE SIGNAL ENDS.",
	  "WZNAWIA SKAN, GDY ZNIKNIE SYGNA" PL_L "." },
	{ "ENDS THE SCAN AT THE FIRST SIGNAL FOUND.",
	  "KO" PL_N "CZY SKAN NA PIERWSZYM WYKRYTYM SYGNALE." },
};

/* The labels and timings follow L_BSAVE, BSAVE_LISTEN_MS and BSAVE_OFF. */
#define BAT_SAVE_HELP_EN(ms) "AFTER 10 S IDLE IT LISTENS FOR 100 MS. PAUSE " ms " MS. SHORT CALLS MAY BE MISSED."
#define BAT_SAVE_HELP_PL(ms) "PO 10 S CZUWANIA ODBI" PL_O "R 100 MS. PRZERWA " ms " MS. MO" PL_Z_DOT "E UCI" PL_A PL_C " POCZ" PL_A "TEK LUB POMIN" PL_A PL_C " SYGNA" PL_L "."
static const MenuHelp_t BAT_SAVE_HELP[] = {
	{ "CONTINUOUS LISTENING IN STANDBY. SLEEP HAS ITS OWN CYCLE.",
	  "CI" PL_A "G" PL_L "Y NAS" PL_L "UCH W CZUWANIU. U" PL_S "PIENIE MA W" PL_L "ASNY CYKL." },
	{ BAT_SAVE_HELP_EN("100"), BAT_SAVE_HELP_PL("100") },
	{ BAT_SAVE_HELP_EN("200"), BAT_SAVE_HELP_PL("200") },
	{ BAT_SAVE_HELP_EN("400"), BAT_SAVE_HELP_PL("400") },
};
#undef BAT_SAVE_HELP_PL
#undef BAT_SAVE_HELP_EN

#include "ui/menu_help_data.inc"

/* Dictionary bytes above the LCD glyphs or below space expand to pairs of earlier symbols. */
static char *menu_help_char(char *out, uint8_t c)
{
	while (c >= MENU_HELP_TOKEN_BASE || c < MENU_HELP_LOW_TOKEN_END) {
		unsigned index = c < MENU_HELP_LOW_TOKEN_END ? 255u + c - MENU_HELP_TOKEN_BASE : c - MENU_HELP_TOKEN_BASE;
		const uint8_t *pair = menu_help_pairs[index];
		out = menu_help_char(out, pair[0]);
		c = pair[1];
	}
	*out++ = (char)c;
	return out;
}

static const char *menu_help_item(unsigned id, char *out)
{
	uint16_t offset = menu_help_offsets[id];
	if (!offset)
		return 0;
	const uint8_t *text = menu_help_text + offset - 1u;
	if (gSq3a.language)
		while (*text++)
			;
	char *end = out;
	while (*text)
		end = menu_help_char(end, *text++);
	*end = 0;
	return out;
}
