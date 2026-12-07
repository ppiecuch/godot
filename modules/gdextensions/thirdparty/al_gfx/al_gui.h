/*
 * al_gui.h - Allegro 4 GUI (gui.c + guiproc.c) for al_gfx, with themes.
 *
 * Hardware independent: the GUI draws into a target bitmap (gui_set_screen)
 * and all layout (centring, menu clamping, focus wrap) uses that bitmap's
 * size. There are no mouse/keyboard/timer drivers: input is injected
 * (gui_input_*) or supplied by a front-end through gui_poll_hook and the
 * gui_mouse_* hooks, exactly like Allegro's own hooks.
 *
 *   gui_set_screen(bmp);                 // target bitmap (falls back to `screen`)
 *   gui_set_theme(gui_theme_by_name("mac9"));
 *   gui_input_mouse(40, 30, 1); gui_input_mouse(40, 30, 0);   // scripted click
 *   int obj = do_dialog(dlg, -1);        // -1 when the injected input runs out
 *   gui_render_dialog(bmp, dlg, -1);     // or just draw a still frame
 *
 * The Allegro 4 API is kept (DIALOG, MENU, d_*_proc, do_dialog, init/update/
 * shutdown_dialog, menus, alert/alert3, gui_* variables and hooks). Every
 * proc draws through the active GUI_THEME (see al_gui_theme.h); the default
 * "allegro" theme is Allegro's original drawing code.
 */

#ifndef AL_GUI_H
#define AL_GUI_H

#include "al_gfx.h"

#ifdef __cplusplus
extern "C" {
#endif

struct DIALOG;
typedef int (*DIALOG_PROC)(int msg, struct DIALOG *d, int c);

typedef struct DIALOG {
	DIALOG_PROC proc;
	int x, y, w, h;       /* position and size of the object */
	int fg, bg;           /* foreground and background colours (allegro theme) */
	int key;              /* keyboard shortcut (ASCII code) */
	int flags;            /* flags about the object state */
	int d1, d2;           /* any data the object might require */
	void *dp, *dp2, *dp3; /* pointers to more object data */
} DIALOG;

typedef struct MENU {
	char *text;           /* item text; "" is a separator; "\t" splits off a shortcut */
	int (*proc)(void);    /* callback function */
	struct MENU *child;   /* to allow nested menus */
	int flags;            /* D_SELECTED (check mark), D_DISABLED */
	void *dp;             /* optional 32-bit alpha icon (BITMAP *) drawn by the themes */
} MENU;

typedef struct DIALOG_PLAYER {
	int obj;
	int res;
	int mouse_obj;
	int focus_obj;
	int joy_on;
	int click_wait;
	int mouse_ox, mouse_oy;
	int mouse_oz;
	int mouse_b;
	DIALOG *dialog;
	/* al_gui: the object tracking the held mouse button (a drag, a pressed
	 * button), stepped once per update_dialog instead of a blocking loop */
	DIALOG *capture_obj;
	int (*capture_fn)(DIALOG *d, int *state, void *ptr, int phase);
	void *capture_ptr;
	int capture_state[12];
} DIALOG_PLAYER;

typedef struct MENU_PLAYER {
	MENU *menu;
	int bar;
	int size;
	int sel;
	int x, y, w, h;
	int (*proc)(void);
	BITMAP *saved;
	int mouse_button_was_pressed;
	int back_from_child;
	int timestamp;
	int mouse_sel;
	int redraw;
	int auto_open;
	int ret;
	DIALOG *dialog;
	struct MENU_PLAYER *parent;
	struct MENU_PLAYER *child;
} MENU_PLAYER;

/* bits for the flags field */
#define D_EXIT      0x0001 /* object makes the dialog exit */
#define D_SELECTED  0x0002 /* object is selected */
#define D_GOTFOCUS  0x0004 /* object has the input focus */
#define D_GOTMOUSE  0x0008 /* mouse is on top of object */
#define D_HIDDEN    0x0010 /* object is not visible */
#define D_DISABLED  0x0020 /* object is visible but inactive */
#define D_DIRTY     0x0040 /* object needs to be redrawn */
#define D_INTERNAL  0x0080 /* reserved for internal use */
#define D_DEFAULT   0x0100 /* default button (ring / bold frame), activated by Enter */
#define D_MIXED     0x0200 /* check box in the mixed state */
#define D_PASSWORD  0x0400 /* edit box shows bullets */
#define D_INACTIVE  0x0800 /* window / title bar drawn inactive */
#define D_PRESSED   0x1000 /* mouse held down on the object (set while tracking) */
#define D_USER      0x10000 /* from here on is free for your own use */

/* return values for the dialog procedures */
#define D_O_K           0
#define D_CLOSE         1
#define D_REDRAW        2
#define D_REDRAWME      4
#define D_WANTFOCUS     8
#define D_USED_CHAR     16
#define D_REDRAW_ALL    32
#define D_DONTWANTMOUSE 64

/* messages for the dialog procedures */
#define MSG_START     1
#define MSG_END       2
#define MSG_DRAW      3
#define MSG_CLICK     4
#define MSG_DCLICK    5
#define MSG_KEY       6
#define MSG_CHAR      7
#define MSG_UCHAR     8
#define MSG_XCHAR     9
#define MSG_WANTFOCUS 10
#define MSG_GOTFOCUS  11
#define MSG_LOSTFOCUS 12
#define MSG_GOTMOUSE  13
#define MSG_LOSTMOUSE 14
#define MSG_IDLE      15
#define MSG_RADIO     16
#define MSG_WHEEL     17
#define MSG_LPRESS    18
#define MSG_LRELEASE  19
#define MSG_MPRESS    20
#define MSG_MRELEASE  21
#define MSG_RPRESS    22
#define MSG_RRELEASE  23
#define MSG_WANTMOUSE 24
#define MSG_USER      25
/* al_gui: one tick of a mouse drag a widget started on MSG_CLICK (c = 0
 * step, 1 release, 2 abort). Procs that wrap a standard proc pass it on
 * (like any other message); the release returns D_CLOSE etc. as MSG_CLICK
 * used to. Out of the MSG_USER range. */
#define MSG_TRACK     0x7F00

/* Handles MSG_TRACK for a standard proc (procs call it for MSG_TRACK). */
int gui_track_message(DIALOG *d, int phase);

/* ── Allegro 4 dialog procedures ─────────────────────────────────────── */

int d_yield_proc(int msg, DIALOG *d, int c);
int d_clear_proc(int msg, DIALOG *d, int c);
int d_box_proc(int msg, DIALOG *d, int c);
int d_shadow_box_proc(int msg, DIALOG *d, int c);
int d_bitmap_proc(int msg, DIALOG *d, int c);
int d_text_proc(int msg, DIALOG *d, int c);
int d_ctext_proc(int msg, DIALOG *d, int c);
int d_rtext_proc(int msg, DIALOG *d, int c);
int d_button_proc(int msg, DIALOG *d, int c);
int d_check_proc(int msg, DIALOG *d, int c);    /* D_MIXED: mixed state */
int d_radio_proc(int msg, DIALOG *d, int c);    /* d1 group, d2 style (0 round, 1 square) */
int d_icon_proc(int msg, DIALOG *d, int c);
int d_keyboard_proc(int msg, DIALOG *d, int c);
int d_edit_proc(int msg, DIALOG *d, int c);     /* dp2: placeholder text, D_PASSWORD */
int d_list_proc(int msg, DIALOG *d, int c);
int d_text_list_proc(int msg, DIALOG *d, int c);
int d_textbox_proc(int msg, DIALOG *d, int c);
int d_slider_proc(int msg, DIALOG *d, int c);
int d_menu_proc(int msg, DIALOG *d, int c);

/* ── Extended widget set (drawn by every theme) ──────────────────────── */

/* Surfaces */
int d_desktop_proc(int msg, DIALOG *d, int c);   /* d1 GUI_DESKTOP_*, dp BITMAP * (pattern/tile/picture) */
int d_panel_proc(int msg, DIALOG *d, int c);     /* d1 GUI_PANEL_* */
int d_groupbox_proc(int msg, DIALOG *d, int c);  /* dp caption */
int d_separator_proc(int msg, DIALOG *d, int c); /* horizontal if w >= h */
/* Windows */
int d_window_proc(int msg, DIALOG *d, int c);    /* dp title, dp2 info line, dp3 int (*)(DIALOG *, int part); d1 GUI_WIN_* */
int d_dialog_frame_proc(int msg, DIALOG *d, int c); /* modal dialog frame; dp optional title */
int d_statusbar_proc(int msg, DIALOG *d, int c); /* dp text, fields split by '\t' */
/* Buttons */
int d_toggle_proc(int msg, DIALOG *d, int c);    /* push-on / push-off button, D_SELECTED = on */
int d_icon_button_proc(int msg, DIALOG *d, int c); /* dp 32-bit alpha icon, dp2 optional label */
int d_bevel_button_proc(int msg, DIALOG *d, int c); /* dp label, dp2 optional icon */
int d_switch_proc(int msg, DIALOG *d, int c);    /* toggle switch, dp optional label, D_SELECTED = on */
/* Choices */
int d_popup_proc(int msg, DIALOG *d, int c);     /* dp MENU *, d1 selected item, dp2 int (*)(DIALOG *, int) on change */
int d_stepper_proc(int msg, DIALOG *d, int c);   /* d1 max, d2 value (0..d1), dp2 int (*)(DIALOG *, int) */
/* Text */
int d_label_proc(int msg, DIALOG *d, int c);     /* dp text, d1 GUI_FONT_* role, d2 0 left / 1 centre / 2 right */
/* Lists */
int d_icon_list_proc(int msg, DIALOG *d, int c); /* dp GUI_ITEM *(*)(int index, int *size), d1 current, dp2 sel */
int d_tree_proc(int msg, DIALOG *d, int c);      /* dp GUI_ITEM *(*)(int index, int *size) (visible rows), d1 current */
/* Ranges */
int d_scrollbar_proc(int msg, DIALOG *d, int c); /* d1 total, d2 offset, dp2 (intptr_t) page, dp3 int (*)(DIALOG *, int) */
int d_progress_proc(int msg, DIALOG *d, int c);  /* d1 max, d2 value (< 0: indeterminate), dp optional label */
/* Tabs */
int d_tabs_proc(int msg, DIALOG *d, int c);      /* dp const char *[] (NULL-terminated), d1 selected, d2 disabled mask, dp2 int (*)(DIALOG *, int) */
/* Images */
int d_image_proc(int msg, DIALOG *d, int c);     /* dp 32-bit alpha BITMAP *, drawn blended */
int d_desktop_icon_proc(int msg, DIALOG *d, int c); /* dp icon, dp2 label, D_SELECTED; D_EXIT closes on double click */
/* Feedback */
int d_tooltip_proc(int msg, DIALOG *d, int c);   /* dp text */

/* Item for icon lists and trees. */
typedef struct GUI_ITEM {
	const char *text;
	BITMAP *icon;      /* optional 32-bit alpha icon */
	int depth;         /* tree indent level */
	int flags;         /* GUI_ITEM_* */
} GUI_ITEM;
#define GUI_ITEM_PARENT   1 /* has children (draws a disclosure triangle) */
#define GUI_ITEM_EXPANDED 2 /* children shown; toggled by clicking the triangle */
#define GUI_ITEM_DISABLED 4

enum { GUI_DESKTOP_THEME, GUI_DESKTOP_SOLID, GUI_DESKTOP_PATTERN, GUI_DESKTOP_TILE, GUI_DESKTOP_PICTURE };
enum { GUI_PANEL_RAISED, GUI_PANEL_INSET, GUI_PANEL_INVERTED, GUI_PANEL_FLAT };
enum { GUI_FONT_CONTROL, GUI_FONT_MENU, GUI_FONT_TITLE, GUI_FONT_SMALL, GUI_FONT_MONO, GUI_FONT_COUNT };
enum { GUI_ALERT_NONE, GUI_ALERT_NOTE, GUI_ALERT_CAUTION, GUI_ALERT_STOP, GUI_ALERT_INFO };
enum { GUI_CURSOR_ARROW, GUI_CURSOR_BUSY, GUI_CURSOR_IBEAM };

/* Window boxes (d1 of d_window_proc) and the parts reported to its callback. */
#define GUI_WIN_CLOSE    0x01
#define GUI_WIN_ZOOM     0x02 /* Mac zoom / GEM fuller */
#define GUI_WIN_COLLAPSE 0x04 /* Mac OS 8/9 window shade */
#define GUI_WIN_MINIMIZE 0x08
#define GUI_WIN_MAXIMIZE 0x10
#define GUI_WIN_HELP     0x20
#define GUI_WIN_GROW     0x40 /* grow box / sizer */
#define GUI_WIN_SCROLLS  0x80 /* draw empty scroll bars (document window look) */
enum { GUI_PART_NONE, GUI_PART_CLIENT, GUI_PART_TITLE, GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_COLLAPSE,
       GUI_PART_MINIMIZE, GUI_PART_MAXIMIZE, GUI_PART_HELP, GUI_PART_GROW, GUI_PART_INFO, GUI_PART_COUNT };

/* ── Overridable procs and hooks (Allegro 4) ─────────────────────────── */

/* ── Instances (contexts) ────────────────────────────────────────────── *
 * Every piece of GUI state - the input queue, virtual mouse, keyboard
 * buffer and clock, open dialog players and menus, tracked widget, modal
 * stack, target bitmap, theme and the public variables below - belongs to
 * the current GUI_CONTEXT. A built-in default context is current from the
 * start, so single-view programs never touch this API. A host with several
 * views creates one context per view and makes it current around each call:
 *   GUI_CONTEXT *prev = gui_context_make_current(view->ctx);
 *   ... gui_input_*, gui_update(), ...
 *   gui_context_make_current(prev);
 * Process-wide: theme structs and their loaded assets, gui_res registries,
 * al_gfx state (font, colour depth). Not thread-safe: one thread at a time. */
typedef struct GUI_CONTEXT GUI_CONTEXT;
GUI_CONTEXT *gui_context_create(void);            /* fresh state, allegro theme, default colours */
void gui_context_destroy(GUI_CONTEXT *ctx);       /* closes its pushed dialogs; the default one is kept */
GUI_CONTEXT *gui_context_current(void);
GUI_CONTEXT *gui_context_make_current(GUI_CONTEXT *ctx); /* NULL = default; returns the previous one */

/* The public variables of the current context. The old names below are
 * macros onto it, so Allegro-style code (gui_fg_color = ..., key_shifts &
 * KB_SHIFT_FLAG, active_dialog, ...) keeps compiling unchanged. */
typedef struct GUI_VARS {
	/* overridable procs and hooks (Allegro 4) */
	DIALOG_PROC shadow_box_proc, ctext_proc, button_proc, edit_proc, list_proc, text_list_proc;
	void (*menu_draw_menu)(int x, int y, int w, int h);
	void (*menu_draw_menu_item)(MENU *m, int x, int y, int w, int h, int bar, int sel);
	DIALOG *active_dialog;
	MENU *active_menu;
	int mouse_focus;
	int fg_color, mg_color, bg_color;
	int font_baseline;
	int menu_opening_delay;
	int (*mouse_x)(void), (*mouse_y)(void), (*mouse_z)(void), (*mouse_b)(void);
	int blocking_allowed;
	void (*poll_hook)(void);
	int time_ms;
	int key_shifts;
	struct GUI_THEME *theme;
} GUI_VARS;
extern GUI_VARS *gui_vars;

#define gui_shadow_box_proc     (gui_vars->shadow_box_proc)
#define gui_ctext_proc          (gui_vars->ctext_proc)
#define gui_button_proc         (gui_vars->button_proc)
#define gui_edit_proc           (gui_vars->edit_proc)
#define gui_list_proc           (gui_vars->list_proc)
#define gui_text_list_proc      (gui_vars->text_list_proc)
#define gui_menu_draw_menu      (gui_vars->menu_draw_menu)
#define gui_menu_draw_menu_item (gui_vars->menu_draw_menu_item)
#define active_dialog           (gui_vars->active_dialog)
#define active_menu             (gui_vars->active_menu)
#define gui_mouse_focus         (gui_vars->mouse_focus)
#define gui_fg_color            (gui_vars->fg_color)
#define gui_mg_color            (gui_vars->mg_color)
#define gui_bg_color            (gui_vars->bg_color)
#define gui_font_baseline       (gui_vars->font_baseline)
#define gui_menu_opening_delay  (gui_vars->menu_opening_delay) /* ms before a submenu opens on hover; < 0 disables */
#define gui_mouse_x             (gui_vars->mouse_x)
#define gui_mouse_y             (gui_vars->mouse_y)
#define gui_mouse_z             (gui_vars->mouse_z)
#define gui_mouse_b             (gui_vars->mouse_b)
#define gui_blocking_allowed    (gui_vars->blocking_allowed)
#define gui_poll_hook           (gui_vars->poll_hook)
#define gui_time_ms             (gui_vars->time_ms)    /* virtual clock */
#define key_shifts              (gui_vars->key_shifts)
#define gui_theme               (gui_vars->theme)      /* the active theme (GUI_THEME *) */

void gui_set_screen(BITMAP *bmp);
BITMAP *gui_get_screen(void);
int gui_textout_ex(BITMAP *bmp, const char *s, int x, int y, int color, int bg, int centre);
int gui_strlen(const char *s);
void position_dialog(DIALOG *dialog, int x, int y);
void centre_dialog(DIALOG *dialog);
void set_dialog_color(DIALOG *dialog, int fg, int bg);
int find_dialog_focus(DIALOG *dialog);
int offer_focus(DIALOG *dialog, int obj, int *focus_obj, int force);
int object_message(DIALOG *dialog, int msg, int c);
int dialog_message(DIALOG *dialog, int msg, int c, int *obj);
int broadcast_dialog_message(int msg, int c);
int do_dialog(DIALOG *dialog, int focus_obj);
int popup_dialog(DIALOG *dialog, int focus_obj);
DIALOG_PLAYER *init_dialog(DIALOG *dialog, int focus_obj);
int update_dialog(DIALOG_PLAYER *player);
int shutdown_dialog(DIALOG_PLAYER *player);
int do_menu(MENU *menu, int x, int y);
MENU_PLAYER *init_menu(MENU *menu, int x, int y);
int update_menu(MENU_PLAYER *player);
int shutdown_menu(MENU_PLAYER *player);
int alert(const char *s1, const char *s2, const char *s3, const char *b1, const char *b2, int c1, int c2);
int alert3(const char *s1, const char *s2, const char *s3, const char *b1, const char *b2, const char *b3, int c1, int c2, int c3);
/* Alert with an icon (GUI_ALERT_*), laid out the theme's way. Returns 1..3. */
int alert_ex(int icon, const char *s1, const char *s2, const char *s3, const char *b1, const char *b2,
             const char *b3, int c1, int c2, int c3);

/* ── Non-blocking dialogs (hosts: game engines, event loops) ─────────── *
 * update_dialog never blocks: drags and pressed buttons are stepped once
 * per call, popup menus run inside the dialog player. Nested dialogs and
 * alerts go on a stack instead of a nested do_dialog loop:
 *   gui_push_dialog(dlg, focus, FALSE, NULL, NULL);
 *   every frame: feed input, then gui_update();
 *   from a callback: alert_async("Quit?", NULL, NULL, "Yes", "No", NULL,
 *                               'y', 'n', 0, on_answer, ctx);
 * The blocking calls (do_dialog, popup_dialog, do_menu, alert*) return -1
 * at once while gui_blocking_allowed is 0. */
typedef void (*GUI_DONE_FN)(int result, void *user);
/* Push a dialog on top (restore_bg: put back what was under it when it
 * closes). done(exit object or -1, user) runs when it closes. Returns the
 * stack depth, or -1. */
int gui_push_dialog(DIALOG *dialog, int focus_obj, int restore_bg, GUI_DONE_FN done, void *user);
/* One tick of the top dialog; pops it when it closes. Returns the depth. */
int gui_update(void);
int gui_dialog_depth(void);
DIALOG_PLAYER *gui_top_player(void);
void gui_close_all(int report); /* shut every pushed dialog down (report: call done with -1 etc.) */
/* An alert on the stack; done(1, 2, 3, or -1 when closed with ESC / gave up).
 * The strings are copied. Returns the depth, or -1. */
int alert_async(int icon, const char *s1, const char *s2, const char *s3, const char *b1, const char *b2,
                const char *b3, int c1, int c2, int c3, GUI_DONE_FN done, void *user);

/* ── Still images ────────────────────────────────────────────────────── */

/* Draw a dialog once into bmp (MSG_START, MSG_DRAW, MSG_END); focus_obj as in
 * do_dialog. Objects keep their flags, so set D_SELECTED/D_GOTMOUSE/... to show
 * states. */
void gui_render_dialog(BITMAP *bmp, DIALOG *dialog, int focus_obj);
/* Draw a menu (bar or popup) at x, y as it looks open; sel = highlighted item. */
void gui_render_menu(BITMAP *bmp, MENU *menu, int x, int y, int bar, int sel);
/* Size an open popup menu would have. */
void gui_menu_size(MENU *menu, int bar, int *w, int *h);
/* Build an alert dialog without running it (for screenshots); returns a
 * static DIALOG array valid until the next alert call. */
DIALOG *gui_alert_dialog(int icon, const char *s1, const char *s2, const char *s3, const char *b1,
                         const char *b2, const char *b3, int c1, int c2, int c3);
/* Software cursor of the active theme. */
void gui_draw_cursor(BITMAP *bmp, int kind, int x, int y);

/* ── Injected input (replaces the mouse/keyboard/timer drivers) ──────── */

/* Events are queued and consumed one step at a time by the GUI loop: each
 * poll (one per update_dialog / update_menu / tracking-loop iteration)
 * advances the virtual clock by 20 ms (one Allegro GUI timer tick) and
 * applies queued events up to the next mouse change or wait. */
void gui_input_mouse(int x, int y, int b);   /* move and set buttons (1 left, 2 right, 4 middle) */
/* a move with the buttons unchanged: replaces a queued move that has not
 * been consumed yet (so a burst of host motion events costs one tick) */
void gui_input_motion(int x, int y, int b);
void gui_input_wheel(int dz);
void gui_input_click(int x, int y);          /* move, press, release */
void gui_input_key(int scancode, int ascii); /* one key press (KEY_* / ASCII or 0) */
void gui_input_text(const char *s);          /* UTF-8 text as key presses */
void gui_input_shifts(int kb_flags);         /* KB_*_FLAG state from here on */
void gui_input_wait(int ms);                 /* idle time (lets double-click / menu timers run) */
void gui_input_reset(void);                  /* drop queued input, release buttons */
int gui_input_pending(void);                 /* queued events + buffered keys */
/* Called once per poll before the queue: a live front-end can read real
 * devices here and feed gui_input_* (or replace gui_mouse_*), present the
 * target bitmap, sleep, ... When set, do_dialog never gives up for lack of
 * input. (gui_poll_hook, gui_time_ms: see GUI_VARS.) */
void gui_poll(void);

/* keyboard state as Allegro 4 */
int keypressed(void);
int readkey(void);
int ureadkey(int *scancode);
void simulate_keypress(int keycode);
void simulate_ukeypress(int key, int scancode);
void clear_keybuf(void);
int scancode_to_ascii(int scancode);

#define KB_SHIFT_FLAG    0x0001
#define KB_CTRL_FLAG     0x0002
#define KB_ALT_FLAG      0x0004
#define KB_LWIN_FLAG     0x0008
#define KB_RWIN_FLAG     0x0010
#define KB_MENU_FLAG     0x0020
#define KB_COMMAND_FLAG  0x0040

enum {
	KEY_A = 1, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M,
	KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z,
	KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
	KEY_0_PAD, KEY_1_PAD, KEY_2_PAD, KEY_3_PAD, KEY_4_PAD, KEY_5_PAD, KEY_6_PAD, KEY_7_PAD, KEY_8_PAD, KEY_9_PAD,
	KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11, KEY_F12,
	KEY_ESC, KEY_TILDE, KEY_MINUS, KEY_EQUALS, KEY_BACKSPACE, KEY_TAB, KEY_OPENBRACE, KEY_CLOSEBRACE,
	KEY_ENTER, KEY_COLON, KEY_QUOTE, KEY_BACKSLASH, KEY_BACKSLASH2, KEY_COMMA, KEY_STOP, KEY_SLASH,
	KEY_SPACE, KEY_INSERT, KEY_DEL, KEY_HOME, KEY_END, KEY_PGUP, KEY_PGDN, KEY_LEFT, KEY_RIGHT,
	KEY_UP, KEY_DOWN, KEY_SLASH_PAD, KEY_ASTERISK, KEY_MINUS_PAD, KEY_PLUS_PAD, KEY_DEL_PAD,
	KEY_ENTER_PAD, KEY_PRTSCR, KEY_PAUSE, KEY_MAX = 127
};

/* ── Themes ──────────────────────────────────────────────────────────── */

struct GUI_THEME;
typedef struct GUI_THEME GUI_THEME;

/* Activate a theme. Loads its assets on first use and sets
 * gui_fg/mg/bg_color from it. There is no default theme: a fresh context has
 * none, and until one is set (or after gui_set_theme(NULL)) the GUI calls that
 * draw or lay out do nothing and return -1 / NULL / 0. */
void gui_set_theme(GUI_THEME *theme);
GUI_THEME *gui_get_theme(void);
int gui_has_theme(void);
GUI_THEME *gui_theme_by_name(const char *name);
/* NULL-terminated list of every built-in theme. */
GUI_THEME *const *gui_themes(void);
const char *gui_theme_name(const GUI_THEME *theme);
/* Free assets of all themes that were loaded. */
void gui_themes_exit(void);

/* Theme metrics that layouts need, so one dialog fits every theme. */
enum {
	GUI_M_PIXEL_SCALE,  /* the kit is pixel art meant to be shown at this scale */
	GUI_M_TEXT_H,       /* control font height */
	GUI_M_BUTTON_H,     /* push button height */
	GUI_M_EDIT_H,       /* single-line edit height */
	GUI_M_CHECK_H,      /* check box / radio row height */
	GUI_M_ROW_H,        /* list row height */
	GUI_M_SCROLL_W,     /* scroll bar thickness */
	GUI_M_MENU_BAR_H,
	GUI_M_MENU_ITEM_H,
	GUI_M_TITLE_H,      /* window title bar height */
	GUI_M_TAB_H,
	GUI_M_SLIDER_H,
	GUI_M_PROGRESS_H,
	GUI_M_POPUP_H,
	GUI_M_SPACING,      /* recommended gap between controls */
	GUI_M_MARGIN,       /* recommended window content margin */
	GUI_M_COUNT
};
int gui_metric(int which);
/* Client (content) rectangle of a d_window_proc / d_dialog_frame_proc. */
void gui_window_client(const DIALOG *window, int *x, int *y, int *w, int *h);
/* Width a button needs for its label in the active theme. */
int gui_button_width(const char *label);

#ifdef __cplusplus
}
#endif

#endif /* AL_GUI_H */
