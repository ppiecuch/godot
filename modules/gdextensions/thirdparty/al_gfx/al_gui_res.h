/*
 * al_gui_res.h - resource scripts for al_gui, in the spirit of Windows .rc
 * files: dialogs, windows and menus are described in text and built into
 * DIALOG / MENU arrays at run time, laid out for the current theme.
 *
 *   MENU main_menu
 *   BEGIN
 *       POPUP "&File"
 *       BEGIN
 *           MENUITEM "&Open...\tCtrl+O", ID_OPEN
 *           MENUITEM SEPARATOR
 *           MENUITEM "&Quit", ID_QUIT
 *       END
 *   END
 *
 *   DIALOG prefs CENTER, CENTER, 280, 160      // x, y, client width, client height
 *   CAPTION "Preferences"
 *   STYLE CLOSE | COLLAPSE
 *   BEGIN
 *       LTEXT        "Name:", -1, 10, 12
 *       EDITTEXT     ID_NAME, 60, 10, FILL, AUTO, "Untitled", LIMIT 30, FOCUS
 *       CHECKBOX     "&Sound", ID_SOUND, 10, 40, AUTO, AUTO, CHECKED
 *       SLIDER       ID_VOLUME, 10, 70, FILL, AUTO, MAX 100, VALUE 60, ON volume_changed
 *       PUSHBUTTON   "Cancel", ID_CANCEL, -100, -10, 80, AUTO, EXIT
 *       DEFPUSHBUTTON "OK", ID_OK, -10, -10, 80, AUTO
 *   END
 *
 * Syntax
 *   - Comments: // and C block comments. Strings: "..." with \n \t \" \\.
 *     Characters: 'q'. Words are case-insensitive, names are not.
 *   - DIALOG name x, y, w, h  [options]  BEGIN controls END
 *       x, y: position of the frame (CENTER centres it in the target bitmap).
 *       w, h: size of the CLIENT area, so the content fits in every theme
 *       whatever its title bar and borders.
 *     Options: CAPTION "title"        -> a d_window_proc frame
 *              STYLE CLOSE|ZOOM|COLLAPSE|MINIMIZE|MAXIMIZE|HELP|GROW|SCROLLS|INACTIVE
 *              INFO "text"            -> the window's info line
 *              FRAME WINDOW|DIALOG|NONE   (default: WINDOW with a caption or
 *                                      style, otherwise NONE)
 *              UNITS PIXELS|DLU       (DLU: x / 4 of the average character
 *                                      width, y / 8 of the text height, like
 *                                      Windows dialog units)
 *              ON name                -> window callback (dp3)
 *   - Controls:  KEYWORD ["text",] id [, x, y [, w [, h]]] {[,] attribute}
 *       id is a name (looked up with gui_res_find) or -1.
 *       x, y are relative to the client area; negative values measure from
 *       the right / bottom edge to the control's right / bottom edge.
 *       w, h: a number, AUTO (from the theme metrics and the text) or FILL
 *       (up to the client edge minus the theme margin). Omitted = AUTO.
 *       Coordinates are within -16384..16384; AUTO / FILL are sizes only.
 *   - Numbers are decimal or 0x hex; names are at most 63 characters,
 *     string literals at most 1023 bytes; POPUPs nest at most 16 deep.
 *   - MENU name BEGIN { POPUP "text" [, flags] BEGIN ... END
 *                      | MENUITEM "text", id [, flags] | MENUITEM SEPARATOR } END
 *       flags: CHECKED, DISABLED, ICON name. A MENUITEM's callback is the
 *       function bound to its id.
 *
 * Control keywords (proc, and what the text / attributes mean):
 *   PUSHBUTTON, DEFPUSHBUTTON (D_DEFAULT + EXIT), TOGGLE, BEVELBUTTON,
 *   ICONBUTTON (IMAGE), CHECKBOX, RADIOBUTTON (GROUP n, SQUARE), SWITCH,
 *   LTEXT, CTEXT, RTEXT, LABEL (ROLE TITLE|CONTROL|MENU|SMALL|MONO, ALIGN),
 *   EDITTEXT (text = initial value, LIMIT n, PLACEHOLDER "..", PASSWORD),
 *   TEXTBOX, LISTBOX (ITEMS {..}, ROWS n, MULTI), TEXTLIST, TREE, ICONLIST,
 *   POPUP (ITEMS {..}, VALUE n), STEPPER (MAX, VALUE), SLIDER (MAX, VALUE,
 *   VERTICAL), SCROLLBAR (MAX = total, VALUE = offset, PAGE n, VERTICAL),
 *   PROGRESS (MAX, VALUE; VALUE -1 = indeterminate), TABS (ITEMS {..},
 *   VALUE n), GROUPBOX, SEPARATOR, PANEL (STYLE RAISED|INSET|INVERTED|FLAT),
 *   BOX, SHADOWBOX, STATUSBAR (fields split by \t), TOOLTIP, PICTURE (IMAGE
 *   name), DESKTOPICON (IMAGE), DESKTOP (IMAGE, STYLE SOLID|PATTERN|TILE|
 *   PICTURE), MENUBAR (MENU name), CONTROL "text", id, procname, x, y, w, h
 *   (procname: a name bound with gui_res_bind_func, or a built-in proc whose
 *   dp is the text: d_box/shadow_box/clear/yield/text/ctext/rtext/button/
 *   check/radio/textbox/panel/groupbox/separator/window/dialog_frame/
 *   statusbar/toggle/bevel_button/switch/stepper/label/scrollbar/progress/
 *   tooltip_proc; the others take data in dp and have their own keyword).
 *
 * Attributes: EXIT DEFAULT DISABLED HIDDEN CHECKED/SELECTED MIXED PASSWORD
 *   FOCUS INACTIVE  KEY 'c'  MAX n  VALUE n  LIMIT n  GROUP n  ROWS n  PAGE n
 *   D1 n (EDITTEXT: the length limit, as LIMIT)  D2 n  ROLE r  ALIGN LEFT|CENTER|RIGHT  STYLE s  VERTICAL  SQUARE
 *   MULTI  PLACEHOLDER "s"  IMAGE name  MENU name  ON name
 *   ITEMS { "a", "b", ... }  - for TREE / ICONLIST each item is
 *           "text" [depth] [PARENT] [EXPANDED] [DISABLED] [ICON name]
 *
 * Callbacks bound with ON (or to a MENUITEM id) use the control's own
 * signature: push buttons int (*)(DIALOG *) (its return value replaces
 * D_CLOSE), sliders int (*)(void *dp3, int value), popups / steppers / tabs /
 * scroll bars int (*)(DIALOG *, int), windows int (*)(DIALOG *, int part),
 * menu items int (*)(void).
 */

#ifndef AL_GUI_RES_H
#define AL_GUI_RES_H

#include "al_gui.h"

typedef struct GUI_RES GUI_RES;
typedef void (*GUI_RES_FUNC)(void); /* any function; cast to the control's signature */

/* Parse a script (name is used in error messages). NULL on error. */
/* The script is text embedded in the program (tools/txt2header.py); the
 * library reads no files. */
GUI_RES *gui_res_parse(const char *text, const char *name);
void gui_res_free(GUI_RES *res); /* also frees every dialog / menu built from it */
const char *gui_res_error(void); /* "name:line: message" of the last failure */

/* Bind names used by the script (ON, IMAGE, ICON, MENU item ids, CONTROL procs). */
void gui_res_bind_func(GUI_RES *res, const char *name, GUI_RES_FUNC fn);
void gui_res_bind_data(GUI_RES *res, const char *name, void *data);

/* A catch-all for controls the script leaves unbound, for hosts that route
 * activations to their own event system instead of C callbacks. With a
 * handler set (before gui_res_dialog / gui_res_menu):
 *   - a PUSHBUTTON / DEFPUSHBUTTON with an id and no ON calls it on click.
 *     A plain push button then stays open unless the handler returns
 *     D_CLOSE; an EXIT / DEFPUSHBUTTON closes as before. Its return value is
 *     merged into the dialog's (D_O_K, D_REDRAW, D_CLOSE).
 *   - a MENUITEM whose id has no bound function calls it when chosen.
 * kind is GUI_RES_BUTTON or GUI_RES_MENUITEM; value is the object index
 * (buttons) or 0. */
enum { GUI_RES_BUTTON = 1, GUI_RES_MENUITEM = 2 };
typedef int (*GUI_RES_HANDLER)(void *user, const char *id, int kind, int value);
void gui_res_set_handler(GUI_RES *res, GUI_RES_HANDLER fn, void *user);

/* Build a NULL-terminated dialog for the current theme (call after
 * gui_set_theme / gui_set_screen). Owned by res; NULL on error. */
DIALOG *gui_res_dialog(GUI_RES *res, const char *name);
void gui_res_dialog_free(DIALOG *dialog);
/* Build a menu (owned by res). */
MENU *gui_res_menu(GUI_RES *res, const char *name);

/* Lookups on a built dialog / menu. */
int gui_res_find(const DIALOG *dialog, const char *id);      /* index or -1 */
DIALOG *gui_res_obj(DIALOG *dialog, const char *id);         /* or NULL */
const char *gui_res_id(const DIALOG *dialog, int index);     /* id of an object, or NULL */
const char *gui_res_text(const DIALOG *dialog, const char *id); /* edit buffer / text */
const char *gui_res_menu_id(const MENU *item);               /* id of a built menu item */
int gui_res_focus(const DIALOG *dialog);
/* What an object's state is, from its keyword (for generic hosts):
 *   FLAG  D_SELECTED (TOGGLE, CHECKBOX, RADIOBUTTON, SWITCH; D_MIXED too)
 *   POS   d2 (STEPPER, SLIDER, SCROLLBAR, PROGRESS)
 *   SEL   d1 (LISTBOX, TEXTLIST, TREE, ICONLIST, POPUP, TABS)
 *   EDIT  the dp buffer (EDITTEXT, d1 = LIMIT; the buffer holds 4 * (d1 + 1) bytes) */
enum { GUI_RES_VALUE_NONE, GUI_RES_VALUE_FLAG, GUI_RES_VALUE_POS, GUI_RES_VALUE_SEL, GUI_RES_VALUE_EDIT };
int gui_res_value_kind(const DIALOG *dialog, int index);
/* Where its text lives: dp (buttons, labels, check boxes, group boxes,
 * status bars ...), dp2 (ICONBUTTON / DESKTOPICON label), the edit buffer. */
enum { GUI_RES_TEXT_NONE, GUI_RES_TEXT_DP, GUI_RES_TEXT_DP2, GUI_RES_TEXT_EDIT };
int gui_res_text_kind(const DIALOG *dialog, int index);                     /* the FOCUS control, or -1: do_dialog(d, gui_res_focus(d)) */

#endif
