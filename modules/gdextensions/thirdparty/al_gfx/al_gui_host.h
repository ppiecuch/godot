/*
 * al_gui_host.h - embedding API for al_gui (game engines, editors, any event
 * loop). Pure C, opaque handles, no Allegro types or macros: a C++ engine
 * module includes only this header.
 *
 * One ALGUI_HOST is one independent view: its own GUI context (input queue,
 * clock, dialogs, theme), its own 32-bit target bitmap and its own resource
 * script. Several hosts can live side by side; every call switches to its
 * host's context and back. Single-threaded: call from one thread.
 *
 * Per frame:
 *   feed input  algui_host_mouse_move / _mouse_button / _wheel / _key / _text
 *   step        algui_host_update(h, delta_ms)
 *   events      while (algui_host_poll_event(h, &ev)) ...
 *   pixels      if (algui_host_dirty(h, &x, &y, &w, &h)) algui_host_copy_rgba8(...)
 *
 * No file I/O: scripts are passed as text (embed .rc files with
 * tools/txt2header.py), images as RGBA8 memory.
 */

#ifndef AL_GUI_HOST_H
#define AL_GUI_HOST_H

#include "al_version.h" /* ALGFX_VERSION_STR: the version these headers belong to */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ALGUI_HOST ALGUI_HOST;

/* ── Lifecycle ──────────────────────────────────────────────────────────── */

/* theme: a name from algui_theme_name; required (there is no default theme).
 * NULL result on error (bad size, unknown or NULL theme). */
ALGUI_HOST *algui_host_create(int width, int height, const char *theme);
void algui_host_destroy(ALGUI_HOST *h);
/* Resize the target and relayout the open dialog (control values, checks
 * and texts are kept; open alerts are cancelled with result -1). */
int algui_host_resize(ALGUI_HOST *h, int width, int height);
/* Switch theme (editors; a release build holds one theme, so only that one
 * is accepted): a fresh start, not a relayout. The script is parsed again for
 * the new theme, images are rebound and the dialog reopened; control values,
 * texts set by the host, alerts and pending events are dropped. */
int algui_host_set_theme(ALGUI_HOST *h, const char *theme);
int algui_host_width(const ALGUI_HOST *h);
int algui_host_height(const ALGUI_HOST *h);

/* Version of the compiled library ("1.1.0", ALGFX_VERSION): compare with the
 * header's ALGFX_VERSION_STR to catch a stale build. */
const char *algui_version(void);
int algui_version_number(void);

/* Themes compiled into this build: one, or all of them. */
int algui_theme_count(void);
const char *algui_theme_name(int index);  /* id for create */
const char *algui_theme_title(int index); /* human readable */

/* Last error (script syntax, unknown dialog, unbound image ...). */
const char *algui_host_error(void);

/* Diagnostics go here (default: dropped). level: 0 info, 1 warning, 2 error. */
typedef void (*ALGUI_LOG_FN)(int level, const char *message, void *user);
void algui_set_log(ALGUI_LOG_FN fn, void *user);

/* ── Content ────────────────────────────────────────────────────────────── */

/* Parse a resource script (al_gui_res.h syntax); replaces the previous one
 * and closes its dialog. name is used in error messages. 1 = ok. */
int algui_host_load_script(ALGUI_HOST *h, const char *text, const char *name);
/* RGBA8 image for IMAGE / ICON names of the script (call after
 * load_script, before open_dialog). pitch in bytes (0 = width * 4). */
int algui_host_bind_image_rgba(ALGUI_HOST *h, const char *name, const unsigned char *rgba, int width,
                               int height, int pitch);
/* Open a DIALOG of the script as the root view (replaces the open one). */
int algui_host_open_dialog(ALGUI_HOST *h, const char *name);
void algui_host_close_dialog(ALGUI_HOST *h); /* no CLOSED event */
/* A message box over the dialog. Its answer arrives as ALGUI_EVENT_MODAL_RESULT
 * with id = tag and value 1, 2, 3 (button) or -1 (ESC / cancelled).
 * Lines and buttons may be NULL; "&Yes" marks the shortcut. */
int algui_host_alert(ALGUI_HOST *h, const char *tag, const char *line1, const char *line2, const char *line3,
                     const char *button1, const char *button2, const char *button3);

/* ── Input (target bitmap pixels; map engine coordinates first) ─────────── */

enum { ALGUI_MOUSE_LEFT = 1, ALGUI_MOUSE_RIGHT = 2, ALGUI_MOUSE_MIDDLE = 4 };
enum {
	ALGUI_MOD_SHIFT = 0x01, ALGUI_MOD_CTRL = 0x02, ALGUI_MOD_ALT = 0x04,
	ALGUI_MOD_META = 0x08 /* Windows / Command key */
};

void algui_host_mouse_move(ALGUI_HOST *h, int x, int y); /* coalesced until the next tick */
void algui_host_mouse_button(ALGUI_HOST *h, int button, int down);
void algui_host_wheel(ALGUI_HOST *h, int dz); /* > 0 = away from the user (up) */
void algui_host_modifiers(ALGUI_HOST *h, int mods);
/* A key press: key = ALGUI_KEY_* (0 if none), unicode = the character it
 * types (0 for navigation keys). Printable text may come through
 * algui_host_text instead (UTF-8); don't send the same press both ways. */
void algui_host_key(ALGUI_HOST *h, int key, int unicode);
void algui_host_text(ALGUI_HOST *h, const char *utf8);
void algui_host_reset_input(ALGUI_HOST *h); /* drop queued input, release buttons (focus lost) */

/* Scancodes (same values as al_gui's KEY_*). */
enum {
	ALGUI_KEY_A = 1, ALGUI_KEY_B, ALGUI_KEY_C, ALGUI_KEY_D, ALGUI_KEY_E, ALGUI_KEY_F, ALGUI_KEY_G, ALGUI_KEY_H, ALGUI_KEY_I, ALGUI_KEY_J, ALGUI_KEY_K, ALGUI_KEY_L, ALGUI_KEY_M,
	ALGUI_KEY_N, ALGUI_KEY_O, ALGUI_KEY_P, ALGUI_KEY_Q, ALGUI_KEY_R, ALGUI_KEY_S, ALGUI_KEY_T, ALGUI_KEY_U, ALGUI_KEY_V, ALGUI_KEY_W, ALGUI_KEY_X, ALGUI_KEY_Y, ALGUI_KEY_Z,
	ALGUI_KEY_0, ALGUI_KEY_1, ALGUI_KEY_2, ALGUI_KEY_3, ALGUI_KEY_4, ALGUI_KEY_5, ALGUI_KEY_6, ALGUI_KEY_7, ALGUI_KEY_8, ALGUI_KEY_9,
	ALGUI_KEY_0_PAD, ALGUI_KEY_1_PAD, ALGUI_KEY_2_PAD, ALGUI_KEY_3_PAD, ALGUI_KEY_4_PAD, ALGUI_KEY_5_PAD, ALGUI_KEY_6_PAD, ALGUI_KEY_7_PAD, ALGUI_KEY_8_PAD, ALGUI_KEY_9_PAD,
	ALGUI_KEY_F1, ALGUI_KEY_F2, ALGUI_KEY_F3, ALGUI_KEY_F4, ALGUI_KEY_F5, ALGUI_KEY_F6, ALGUI_KEY_F7, ALGUI_KEY_F8, ALGUI_KEY_F9, ALGUI_KEY_F10, ALGUI_KEY_F11, ALGUI_KEY_F12,
	ALGUI_KEY_ESC, ALGUI_KEY_TILDE, ALGUI_KEY_MINUS, ALGUI_KEY_EQUALS, ALGUI_KEY_BACKSPACE, ALGUI_KEY_TAB, ALGUI_KEY_OPENBRACE, ALGUI_KEY_CLOSEBRACE,
	ALGUI_KEY_ENTER, ALGUI_KEY_COLON, ALGUI_KEY_QUOTE, ALGUI_KEY_BACKSLASH, ALGUI_KEY_BACKSLASH2, ALGUI_KEY_COMMA, ALGUI_KEY_STOP, ALGUI_KEY_SLASH,
	ALGUI_KEY_SPACE, ALGUI_KEY_INSERT, ALGUI_KEY_DEL, ALGUI_KEY_HOME, ALGUI_KEY_END, ALGUI_KEY_PGUP, ALGUI_KEY_PGDN, ALGUI_KEY_LEFT, ALGUI_KEY_RIGHT,
	ALGUI_KEY_UP, ALGUI_KEY_DOWN, ALGUI_KEY_SLASH_PAD, ALGUI_KEY_ASTERISK, ALGUI_KEY_MINUS_PAD, ALGUI_KEY_PLUS_PAD, ALGUI_KEY_DEL_PAD,
	ALGUI_KEY_ENTER_PAD, ALGUI_KEY_PRTSCR, ALGUI_KEY_PAUSE, ALGUI_KEY_MAX = 127
};

/* ── Time ───────────────────────────────────────────────────────────────── */

/* Advance by elapsed_ms. The GUI runs fixed 20 ms ticks; input queued this
 * frame may run up to 5 ticks ahead of the clock (paid back later), so a
 * press and release inside one frame both count. Returns ALGUI_UPDATE_*. */
enum {
	ALGUI_UPDATE_TICKED = 1, /* at least one tick ran (check algui_host_dirty) */
	ALGUI_UPDATE_EVENTS = 2, /* events are waiting (algui_host_poll_event) */
	ALGUI_UPDATE_OPEN = 4,   /* a dialog is open */
	ALGUI_UPDATE_MODAL = 8   /* an alert is open over it */
};
int algui_host_update(ALGUI_HOST *h, int elapsed_ms);

/* ── Output ─────────────────────────────────────────────────────────────── */

/* Copy a rectangle of the target as R, G, B, 255 bytes (clipped). */
void algui_host_copy_rgba8(ALGUI_HOST *h, unsigned char *dst, int dst_pitch, int x, int y, int w, int h_);
/* Rectangle changed since the previous call (the first call: everything).
 * 0 = nothing changed. */
int algui_host_dirty(ALGUI_HOST *h, int *x, int *y, int *w, int *h_);

enum { ALGUI_CURSOR_ARROW, ALGUI_CURSOR_BUSY, ALGUI_CURSOR_IBEAM };
int algui_host_cursor(ALGUI_HOST *h);          /* for the pointer at its last position */
int algui_host_wants_text_input(ALGUI_HOST *h); /* an edit field has the focus (virtual keyboard) */

/* ── Events ─────────────────────────────────────────────────────────────── */

enum {
	ALGUI_EVENT_NONE,
	ALGUI_EVENT_ACTIVATED,    /* push button or menu item: id; value = object index or 0 */
	ALGUI_EVENT_CHANGED,      /* a control with an id changed by the user: value, text (edits) */
	ALGUI_EVENT_MODAL_RESULT, /* an alert answered: id = tag, value 1/2/3/-1 */
	ALGUI_EVENT_CLOSED        /* the dialog closed itself: id = exit control ("" if none), value = its index or -1 */
};
#define ALGUI_ID_MAX   64
#define ALGUI_TEXT_MAX 256
typedef struct ALGUI_EVENT {
	int type;
	int value;
	char id[ALGUI_ID_MAX];
	char text[ALGUI_TEXT_MAX];
} ALGUI_EVENT;
int algui_host_poll_event(ALGUI_HOST *h, ALGUI_EVENT *ev); /* 1 = got one */

/* ── Controls of the open dialog, by script id ──────────────────────────── *
 * value: check box / radio / switch / toggle 0, 1 (2 = mixed); slider,
 * stepper, scroll bar, progress: position; list, popup, tabs, tree, icon
 * list: selected index; edit: its number (atoi). Setters do not raise
 * CHANGED. Return 0 if the id is unknown. */
int algui_host_has(ALGUI_HOST *h, const char *id);
/* Its rectangle in target pixels (tooltips, overlays, scripted input). */
int algui_host_rect(ALGUI_HOST *h, const char *id, int *x, int *y, int *w, int *h_);
int algui_host_get_value(ALGUI_HOST *h, const char *id);
int algui_host_set_value(ALGUI_HOST *h, const char *id, int value);
const char *algui_host_get_text(ALGUI_HOST *h, const char *id); /* edit contents or label; NULL if none */
int algui_host_set_text(ALGUI_HOST *h, const char *id, const char *text);
int algui_host_set_enabled(ALGUI_HOST *h, const char *id, int enabled);
int algui_host_set_visible(ALGUI_HOST *h, const char *id, int visible);
int algui_host_set_checked(ALGUI_HOST *h, const char *id, int checked);

#ifdef __cplusplus
}
#endif

#endif
