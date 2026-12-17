/* Open-UV5R-Mini: the menu screen, laid out like the UV-K5 open firmware's menu.
 *
 *   y 0-10    title bar: the page ("MENU", "CHANNEL", ...) and, at the right, the selected item's number out of the
 *             total ("05/43") or the number being typed
 *   y 13-96   UI_MENU_ROWS rows: item number, name, and small text at the right (a section's item count); the
 *             selected row highlighted; hidden items' numbers in yellow
 *   y 98      rule
 *   y 100-127 the selected item's value, large if it fits (green while it is being changed), with a cursor under one
 *             character while a name is edited
 *
 * Submenus start just after the header and add one row, with a shallower value footer.
 *
 * The app fills a UiMenu_t and calls UI_MenuDraw; nothing here reads the radio, so the screen can be drawn on the
 * PC (tests/ui_preview.py). */
#ifndef UI_SCREEN_MENU_H
#define UI_SCREEN_MENU_H

#include <stdbool.h>
#include <stdint.h>

#define UI_MENU_ROOT_ROWS 9
#define UI_MENU_ROWS 7
#define UI_MENU_LARGE_ROWS 6

/* Both the keypad and the LCD use the width needed by the current list. */
static inline uint8_t UI_MenuDigits(unsigned count) { return count > 99u ? 3u : 2u; }

typedef struct {
	const char *title;                 /* "MENU", or the section's name */
	char        corner[12];             /* top right: "05/43", or the number being typed ("1_") */
	bool        root, submenu;          /* full-width header and more visible rows */
	bool        corner_warn;           /* corner in yellow (a hidden item, or typing) */
	uint8_t     count;                 /* rows in the list */
	uint8_t     number_count;          /* total used for numbering, or 0 to use count */
	uint8_t     sel;                   /* selected row, 0-based */
	uint8_t     top;                   /* first row on screen */
	bool        edit;                  /* the value is being changed */
	const char *name[UI_MENU_ROOT_ROWS];    /* visible rows starting at top */
	uint8_t     num[UI_MENU_ROOT_ROWS];     /* the item number at the left; 0 = none */
	bool        hidden[UI_MENU_ROOT_ROWS];  /* a hidden item: number in yellow */
	const char *right[UI_MENU_ROOT_ROWS];   /* small text at the right, or 0 */
	const char *value;                 /* the selected row's value */
	const char *note;                  /* small text under it, or 0 */
	const char *detail_title;          /* open editor's parameter name, or 0 for the list */
	const char *description;           /* localized help, below the value */
	const char *detail_keys;           /* localized footer */
	bool        warn;                  /* the value in red */
	bool        saved;                 /* a successful flash write */
	int8_t      cursor;                /* the value's character with a cursor under it; -1 = none */
} UiMenu_t;

static inline unsigned UI_MenuRows(const UiMenu_t *m, bool large)
{
	return m->root ? UI_MENU_ROOT_ROWS : (large ? UI_MENU_LARGE_ROWS : UI_MENU_ROWS) + m->submenu;
}

/* The first row to show so that sel is on screen. */
uint8_t UI_MenuTop(uint8_t sel);
/* Draw the menu. The panel is painted over rather than cleared, and only the parts that differ from the last call are
 * drawn. With full = false what is compared is the selected row, the value and its note, the corner, and their colours.
 * Draw it whole (full = true) when the title, the row texts or the number of rows change, and after another screen has
 * drawn over the panel. */
void    UI_MenuDraw(const UiMenu_t *m, bool full);
void    UI_MenuDrawText(const UiMenu_t *m, bool full, bool large, uint8_t scroll_step);

#endif
