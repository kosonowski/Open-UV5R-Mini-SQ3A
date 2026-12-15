/* Open-UV5R-Mini: settings and the power-on picture over the remote link. See app/remset.h. */
#include "app/remset.h"
#include "app/monitor.h"
#if MON_ENABLE
#include "app/app.h"
#include "app/program.h"
#include "app/updater.h"
#include "radio/radio.h"
#include "store/settings.h"
#include "ui/theme.h"
#include "ui/userfont.h"

#define BOOT_LEN  0x8000u                /* the power-on picture, 128 x 128 RGB565 (app.c splash) */
#define BOOT_LINE 96u
#define HAVE_BOOT PROGRAM_ENABLE         /* its reading and writing is in program.c */
#define FONT_SLOT_LEN 2048u              /* ui/userfont.h: two of them at 0xC8000 */
#define FONT_LINE     96u
#define HAVE_FONT (HAVE_BOOT && SETTINGS_ENABLE_SAVE)

enum { FILE_BUSY = 1u, FILE_WRITING = 2u };
#define FILE_SILENT_MS 5000u

static uint32_t s_boot_ms;
static uint8_t  s_boot;
static uint32_t s_font_ms;
static uint8_t  s_font;
static struct {
	uint16_t offset;
	uint8_t phase;
} s_file __attribute__((section(".ram2.fileprogress"))); /* .bss has no space */

static char *put(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }

static char *put_int(char *o, int v)
{
	char t[12];
	int n = 0;
	unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;

	if (v < 0)
		*o++ = '-';
	do
		t[n++] = (char)('0' + u % 10u);
	while ((u /= 10u) != 0);
	while (n)
		*o++ = t[--n];
	*o = 0;
	return o;
}

static const char *skip(const char *s) { while (*s == ' ') s++; return s; }

static bool word(const char **s, const char *w)
{
	const char *p = skip(*s);

	while (*w)
		if (*p++ != *w++)
			return false;
	if (*p && *p != ' ')
		return false;
	*s = skip(p);
	return true;
}

static bool dec(const char **s, int *v)
{
	const char *p = skip(*s);
	unsigned x = 0, n = 0;

	for (; *p >= '0' && *p <= '9' && n < 6u; p++, n++)
		x = x * 10u + (unsigned)(*p - '0');
	if (!n || (*p && *p != ' '))
		return false;
	*s = p;
	*v = (int)x;
	return true;
}

static void row_line(int id)
{
	static const char *const KIND[] = { "list", "text", "num", "dec", "step" };
	SetRow_t r;
	char b[128], *o;
	const char *q;

	if (!SETLIST_Get(id, &r))
		return;
	o = put_int(put(b, "@set "), id);
	*o++ = ' ';
	o = put(o, KIND[r.kind]);
	*o++ = ' ';
	o = put_int(o, r.a);
	*o++ = ' ';
	o = put_int(o, r.b);
	*o++ = ' ';
	for (q = r.name; *q && o < b + 80; q++)
		*o++ = *q;
	*o++ = '|';
	for (q = r.value ? r.value : ""; *q && o < b + sizeof b - 1; q++)
		*o++ = *q;
	*o = 0;
	MON_Line(b);
}

const char *REMSET_Command(const char *s)
{
	char b[128], t[24], *o;
	int n, from = 0, i;

	s = skip(s);
	if (!*s) {
		o = put_int(put(b, "@conf save="), SETTINGS_ENABLE_SAVE);
		o = put_int(put(o, " boot="), HAVE_BOOT && SETTINGS_ENABLE_SAVE ? (int)BOOT_LEN : 0);
		put_int(put(o, " font="), HAVE_FONT ? 2 : 0);   /* the fonts the link can write (ui/userfont.h) */
		MON_Line(b);
		for (int sec = 0; sec < SETLIST_Sections(); sec++) {
			for (n = 0; SETLIST_Row(sec, n) >= 0; n++)
				;
			if (!n)
				continue;
			o = put_int(put(b, "@sec "), sec);
			*o++ = ' ';
			o = put_int(o, n);
			*o++ = ' ';
			put(o, SETLIST_Section(sec));
			MON_Line(b);
		}
		return 0;
	}
	if (word(&s, "sec")) {
		if (!dec(&s, &n) || n >= SETLIST_Sections())
			return "no such section";
		(void)dec(&s, &from);
		for (i = 0; i < 6; i++) {
			int id = SETLIST_Row(n, from + i);
			if (id < 0)
				return 0;
			row_line(id);
		}
		if (SETLIST_Row(n, from + i) >= 0)
			MON_Line("@more");
		return 0;
	}
	if (word(&s, "opt")) {
		SetRow_t r;
		if (!dec(&s, &n) || !SETLIST_Get(n, &r) || r.kind != SETK_LIST)
			return "no such list";
		(void)dec(&s, &from);
		for (i = 0; i < 3 && from < r.a; i++) {
			o = put(b, "@opt ");
			for (; from < r.a && o < b + 96; from++) {
				if (o != b + 5)
					*o++ = '|';
				o = put(o, SETLIST_Option(n, from, t));
			}
			MON_Line(b);
		}
		if (from < r.a)
			MON_Line("@more");
		return 0;
	}
	if (word(&s, "put")) {
		const char *why;
		if (!dec(&s, &n))
			return "no such setting";
		if (*s == ' ')                   /* the rest as it is: a name may have spaces */
			s++;
		why = SETLIST_Put(n, s);
		if (!why)
			row_line(n);
		return why;
	}
	return "set, set sec N, set opt ID, set put ID VALUE";
}

/* a picture or a font is coming in: read the link faster */
bool REMSET_Busy(void)
{
	return (s_boot && gAppsUptimeMs - s_boot_ms < 1000u) || (s_font && gAppsUptimeMs - s_font_ms < 1000u);
}

/* Reads keep the faster polling but do not interrupt receive. */
bool REMSET_Writing(void)
{
	return ((s_boot & FILE_WRITING) && gAppsUptimeMs - s_boot_ms < FILE_SILENT_MS) ||
	       ((s_font & FILE_WRITING) && gAppsUptimeMs - s_font_ms < FILE_SILENT_MS);
}

void REMSET_ProgressInit(void)
{
	s_file.phase = REMSET_NO_FILE;             /* .ram2 is not cleared at boot */
}

uint8_t REMSET_Progress(uint16_t *done, uint16_t *total)
{
#if HAVE_BOOT
	if (!s_file.phase)
		return REMSET_NO_FILE;
	bool font = s_file.phase >= REMSET_FONT_READ;
	uint32_t age = gAppsUptimeMs - (font ? s_font_ms : s_boot_ms);
	bool read = s_file.phase == REMSET_BOOT_READ || s_file.phase == REMSET_FONT_READ;
	uint16_t size = font ? FONT_SLOT_LEN : BOOT_LEN;
	if (age < FILE_SILENT_MS && (!read || s_file.offset != size || age < 750u)) {
		*done = s_file.offset;
		*total = size;
		return s_file.phase;
	}
	s_file.phase = REMSET_NO_FILE;
#else
	(void)done;
	(void)total;
#endif
	return REMSET_NO_FILE;
}

#if HAVE_BOOT
static void file_progress(uint8_t phase, unsigned offset)
{
	s_file.phase = phase;
	s_file.offset = (uint16_t)offset;
	if (phase >= REMSET_FONT_READ) {
		s_font |= FILE_BUSY;
		s_font_ms = gAppsUptimeMs;
	} else {
		s_boot |= FILE_BUSY;
		s_boot_ms = gAppsUptimeMs;
	}
}
#endif

#if HAVE_BOOT
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int unb64(char c)
{
	for (int i = 0; i < 64; i++)
		if (B64[i] == c)
			return i;
	return -1;
}

/* "@d OFF base64", as 'boot r' and 'font r' answer */
static void d_line(char *b, int off, const uint8_t *d, unsigned n)
{
	char *o = put_int(put(b, "@d "), off);

	*o++ = ' ';
	for (unsigned i = 0; i < n; i += 3u) {
		uint32_t v = (uint32_t)d[i] << 16 | (i + 1u < n ? (uint32_t)d[i + 1u] << 8 : 0) | (i + 2u < n ? d[i + 2u] : 0u);
		*o++ = B64[v >> 18];
		*o++ = B64[v >> 12 & 63u];
		*o++ = i + 1u < n ? B64[v >> 6 & 63u] : '=';
		*o++ = i + 2u < n ? B64[v & 63u] : '=';
	}
	*o = 0;
	MON_Line(b);
}

/* the base64 of a 'w' line into d, up to max bytes: false when a character is not base64 or the line is too long */
static bool b64_in(const char *s, uint8_t *d, unsigned max, unsigned *n)
{
	uint32_t acc = 0, bits = 0;

	*n = 0;
	for (s = skip(s); *s && *s != '='; s++) {
		int v = unb64(*s);
		if (v < 0 || *n >= max)
			return false;
		acc = acc << 6 | (uint32_t)v;
		bits += 6u;
		if (bits >= 8u) {
			bits -= 8u;
			d[(*n)++] = (uint8_t)(acc >> bits);
		}
	}
	return true;
}
#endif

const char *REMSET_Boot(const char *s)
{
#if HAVE_BOOT
	uint8_t d[BOOT_LINE];
	char b[148];
	int off, lines = 1;

	if (gAppsUptimeMs - s_boot_ms >= FILE_SILENT_MS) {
		s_boot = 0;
		if (s_file.phase == REMSET_BOOT_READ || s_file.phase == REMSET_BOOT_WRITE)
			s_file.phase = REMSET_NO_FILE;
	}
	if (word(&s, "end")) {
		if (UPD_Quiet())
			return "an update is coming in";
		if (!APP_QuietTransfer())
			return "transmitting";
		s_boot &= (uint8_t)~FILE_WRITING;
		if (s_file.phase == REMSET_BOOT_READ || s_file.phase == REMSET_BOOT_WRITE)
			s_file.phase = REMSET_NO_FILE;
		return PROGRAM_PictureEnd() ? 0 : "the flash did not take it";
	}
	if (word(&s, "r")) {
		if (!dec(&s, &off))
			return "boot r OFF";
		(void)dec(&s, &lines);
		for (; lines > 0 && off >= 0 && off < (int)BOOT_LEN; lines--) {
			unsigned n = BOOT_LEN - (unsigned)off < BOOT_LINE ? BOOT_LEN - (unsigned)off : BOOT_LINE;
			PROGRAM_PictureRead((uint32_t)off, d, n);
			d_line(b, off, d, n);
			off += (int)n;
			file_progress(REMSET_BOOT_READ, (unsigned)off);
		}
		return 0;
	}
	if (word(&s, "w")) {
		unsigned n;

		if (!dec(&s, &off))
			return "boot w OFF base64";
		if (!b64_in(s, d, BOOT_LINE, &n))
			return "damaged line";
		if (!n || (uint32_t)off + n > BOOT_LEN)
			return "outside the picture";
		if (UPD_Quiet())
			return "an update is coming in";
		if (!APP_QuietTransfer())
			return "transmitting";
		if (!PROGRAM_PictureWrite((uint32_t)off, d, n)) {
			s_boot &= (uint8_t)~FILE_WRITING;
			s_file.phase = REMSET_NO_FILE;
			return "the flash did not take it";
		}
		s_boot |= FILE_WRITING;
		file_progress(REMSET_BOOT_WRITE, (unsigned)off + n);
		return 0;
	}
	return "boot r OFF, boot w OFF base64, boot end";
#else
	(void)s;
	return "not in this build";
#endif
}

/* ------------------------------------------------------------------ the fonts
 * !font w SLOT OFF BASE64   up to 96 bytes at byte OFF (0..2047) of slot SLOT (1 or 2)
 * !font r SLOT OFF LINES    96 bytes a line: @d OFF base64
 * !font x SLOT              the slot blank again, 0xFF
 * !font use N               the channel name's font: 0 the built-in one, 1 or 2 a slot
 * !font use N sys           the SYSTEM font (ui/helper.c draws every string in it): only a slot of at most 6 x 8
 * !font get                 @font ACTIVE NAME1|NAME2 SYS ('-' for an empty slot, a space as '_', SYS 0 built in)
 * !font end                 writes what is still in memory, then checks both fonts against the slots
 */
#if HAVE_FONT
/* after the write: both active slots checked against the flash again (THEME_FontsReload). A slot that is empty now,
 * or too big for the screens, sets its setting back to 0; a font that changed is read again; and every screen is drawn
 * again. One record write and one redraw, because the same slot may have been both. */
static const char *font_end(void)
{
	if (!PROGRAM_FontEnd())
		return "the flash did not take it";
	return THEME_FontsReload() ? 0 : "the font is not valid, and the record did not take the built-in one";
}
#endif

const char *REMSET_Font(const char *s)
{
#if HAVE_FONT
	uint8_t d[FONT_LINE];
	char b[148];
	int slot, off, lines = 1;

	if (gAppsUptimeMs - s_font_ms >= FILE_SILENT_MS) {
		s_font = 0;
		if (s_file.phase >= REMSET_FONT_READ)
			s_file.phase = REMSET_NO_FILE;
	}
	if (RADIO_State() == RADIO_TX)
		return "transmitting";
	if (UPD_Quiet())
		return "an update is coming in";
	if (PROGRAM_Busy())
		return "programming";
	if (word(&s, "end")) {
		if (!APP_QuietTransfer())
			return "transmitting";
		s_font &= (uint8_t)~FILE_WRITING;
		if (s_file.phase >= REMSET_FONT_READ)
			s_file.phase = REMSET_NO_FILE;
		return font_end();
	}
	if (word(&s, "r")) {
		if (!dec(&s, &slot) || !dec(&s, &off))
			return "font r SLOT OFF [LINES]";
		if (slot < 1 || slot > 2 || off < 0 || off >= (int)FONT_SLOT_LEN)
			return "no such font slot";
		(void)dec(&s, &lines);
		/* Reading only the header is a web-tool probe, not a bulk transfer. */
		bool bulk = off > 0 || lines > 1;
		for (; lines > 0 && off < (int)FONT_SLOT_LEN; lines--) {
			unsigned n = FONT_SLOT_LEN - (unsigned)off < FONT_LINE ? FONT_SLOT_LEN - (unsigned)off : FONT_LINE;
			PROGRAM_FontRead((unsigned)slot, (uint32_t)off, d, n);
			d_line(b, off, d, n);
			off += (int)n;
			if (bulk)
				file_progress(REMSET_FONT_READ, (unsigned)off);
		}
		return 0;
	}
	if (word(&s, "w")) {
		unsigned n;

		if (!dec(&s, &slot) || !dec(&s, &off))
			return "font w SLOT OFF base64";
		if (slot < 1 || slot > 2)
			return "no such font slot";
		if (!b64_in(s, d, FONT_LINE, &n))
			return "damaged line";
		if (!n || off < 0 || (uint32_t)off + n > FONT_SLOT_LEN)
			return "outside the font slot";
		if (!APP_QuietTransfer())
			return "transmitting";
		if (!PROGRAM_FontWrite((unsigned)slot, (uint32_t)off, d, n)) {
			s_font &= (uint8_t)~FILE_WRITING;
			s_file.phase = REMSET_NO_FILE;
			return "the flash did not take it";
		}
		s_font |= FILE_WRITING;
		file_progress(REMSET_FONT_WRITE, (unsigned)off + n);
		return 0;
	}
	if (word(&s, "x")) {
		if (!dec(&s, &slot) || slot < 1 || slot > 2)
			return "no such font slot";
		if (!APP_QuietTransfer())
			return "transmitting";
		if (!PROGRAM_FontBlank((unsigned)slot))
			return "the flash did not take it";
		s_font &= (uint8_t)~FILE_WRITING;
		return font_end();
	}
	if (word(&s, "use")) {
		uint8_t w = 0, h = 0;
		bool    have;

		if (!dec(&s, &slot) || slot < 0 || slot > 2)
			return "no such font slot";
		have = !slot || UFONT_SlotInfo((unsigned)slot, 0, &w, &h);
		if (word(&s, "sys")) {         /* the system font: every string of every screen */
			if (THEME_SysFontSet((unsigned)slot))
				return 0;
			if (slot && !have)
				return "that slot has no font";
			if (slot && (w > UFONT_SYS_W || h > UFONT_SYS_H))
				return "that font is too big for menus (6 x 8 at most)";
			return "not saved, try again in a moment";
		}
		if (THEME_FontSet((unsigned)slot))
			return 0;
		/* the slot's own refusal says itself; anything else is the write gap or the busy radio */
		if (slot && !have)
			return "that slot has no font";
		return "not saved, try again in a moment";
	}
	if (word(&s, "get")) {
		char    name[17], *o;

		o = put_int(put(b, "@font "), (int)THEME_FontGet());
		*o++ = ' ';
		for (unsigned i = 1; i <= UFONT_SLOTS; i++) {
			if (i > 1)
				*o++ = '|';
			if (!UFONT_SlotInfo(i, name, 0, 0))
				*o++ = '-';
			else
				for (const char *q = name; *q; q++)
					*o++ = *q == ' ' ? '_' : *q;
		}
		*o++ = ' ';
		*o = 0;
		put_int(o, (int)THEME_SysFontGet());   /* the third field: an older page reads the first two and stops */
		MON_Line(b);
		return 0;
	}
	return "font r SLOT OFF, font w SLOT OFF base64, font x SLOT, font use N [sys], font get, font end";
#else
	(void)s;
	return "not in this build";
#endif
}
#endif
