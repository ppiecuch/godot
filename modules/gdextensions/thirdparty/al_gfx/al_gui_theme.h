/*
 * al_gui_theme.h - the GUI_THEME vtable and helpers for writing themes.
 *
 * A theme supplies fonts, colours, metrics and one draw hook per widget.
 * Every hook is mandatory (tests/test_gui.c checks each theme): one widget
 * set, drawn by every theme in its own style. Procs keep Allegro's
 * behaviour in al_gui.c and only call the theme to draw.
 *
 * Conventions for hooks:
 *   - draw inside the object's rectangle (d->x, d->y, d->w, d->h) unless the
 *     widget is documented to spill (shadows, focus rings: +-3 px);
 *   - read state from d->flags: D_SELECTED (on / pressed), D_PRESSED (mouse
 *     held), D_GOTFOCUS, D_GOTMOUSE (hover), D_DISABLED, D_DEFAULT, D_INACTIVE;
 *   - use gui_theme_text*() for text so FONT and anti-aliased fonts both work;
 *   - only the allegro theme uses d->fg / d->bg; other themes use their palette.
 */

#ifndef AL_GUI_THEME_H
#define AL_GUI_THEME_H

#include "al_gui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A font for one role: an Allegro FONT, an anti-aliased atlas (AAFont from
 * ui_image.h), or neither = Allegro's global `font`. */
typedef struct GUI_FONT {
	FONT *font;
	const void *aa;     /* const AAFont * */
	int y_offset;       /* added to y when drawing (baseline tweaks) */
} GUI_FONT;

typedef struct GUI_COLORS {
	int fg, bg, mg;          /* Allegro's gui_fg/bg/mg_color */
	int text, text_disabled; /* control text */
	int face, light, shadow, dark; /* control face and bevel */
	int field, field_text;   /* edit / list background and text */
	int select, select_text; /* selection highlight */
	int desktop, window, title, title_text;
	int accent;
} GUI_COLORS;

/* Everything the procs need to lay out and hit-test widgets. */
typedef struct GUI_METRICS {
	int pixel_scale;
	/* menus */
	int menu_bar_h, menu_item_h, menu_sep_h;
	int menu_bar_pad;        /* added to each bar entry's text width */
	int menu_pad;            /* popup: text width + menu_pad */
	int menu_child_w;        /* extra popup width when items have submenus */
	int menu_frame;          /* popup border thickness (items start inside it) */
	int menu_frame_extra;    /* extra w/h for the popup shadow */
	int menu_bar_x0;         /* x of the first bar entry inside the bar */
	int menu_drop_dx, menu_drop_dy; /* pull-down position: entry x + dx, bar bottom + dy */
	int menu_sub_dx, menu_sub_dy;   /* submenu position: popup right - dx, item top + dy */
	/* buttons and choices */
	int button_h, button_pad;
	int check_h;
	/* text fields */
	int edit_h, edit_pad;
	int textbox_pad;
	/* lists and scroll bars */
	int row_h, list_pad;
	int scroll_w;            /* scroll bar thickness incl. its separator line */
	int scroll_arrow;        /* arrow button length (0: none) */
	int scroll_min_thumb;
	int scroll_inset;        /* track inset at both ends */
	int icon_cell_w, icon_cell_h;
	int tree_indent;
	/* ranges */
	int slider_handle;       /* handle length along the track */
	int slider_h;
	int progress_h;
	int stepper_w;
	int popup_h;
	/* windows */
	int title_h;
	int frame;               /* window frame thickness (left/right/bottom) */
	int statusbar_h;
	int tab_h, tab_pad, tab_overlap;
	int groupbox_top;        /* caption band at the top of a group box */
	/* alerts */
	int alert_style;         /* GUI_ALERT_STYLE_* */
	int alert_pad, alert_icon, alert_button_w, alert_button_h;
	int alert_button_order;  /* icon style: 0 = Mac (default button right-most), 1 = reading order */
	int spacing, margin;
} GUI_METRICS;

enum { GUI_ALERT_STYLE_ALLEGRO, GUI_ALERT_STYLE_ICON };

/* State a list-like widget hands to its hook. */
typedef struct GUI_LIST {
	int size;           /* number of items */
	int offset;         /* first visible row (or icon row) */
	int rows;           /* visible rows */
	int current;        /* item with the cursor (d1) */
	const char *sel;    /* multi-selection array (dp2) or NULL */
	int bar;            /* scroll bar shown */
	const char *(*text)(int index, int *size); /* text lists */
	GUI_ITEM *(*item)(int index, int *size);   /* icon lists / trees */
} GUI_LIST;

/* Scroll bar parts for the scrollbar hook's `pressed` argument. */
enum { GUI_SB_NONE, GUI_SB_ARROW1, GUI_SB_ARROW2, GUI_SB_TRACK1, GUI_SB_TRACK2, GUI_SB_THUMB };

struct GUI_THEME {
	const char *name;   /* id for gui_theme_by_name() */
	const char *title;  /* human readable */
	int loaded;
	void (*load)(GUI_THEME *t);   /* load assets, fill fonts/colours/metrics */
	void (*unload)(GUI_THEME *t);

	GUI_FONT fonts[GUI_FONT_COUNT];
	GUI_COLORS c;
	GUI_METRICS m;

	/* surfaces */
	void (*clear)(BITMAP *b, DIALOG *d);
	void (*desktop)(BITMAP *b, DIALOG *d);
	void (*box)(BITMAP *b, DIALOG *d);
	void (*shadow_box)(BITMAP *b, DIALOG *d);
	void (*panel)(BITMAP *b, DIALOG *d);
	void (*groupbox)(BITMAP *b, DIALOG *d);
	void (*separator)(BITMAP *b, DIALOG *d);
	/* windows */
	void (*window)(BITMAP *b, DIALOG *d, int pressed_part);
	/* Rectangle of a window part (GUI_PART_*); returns 0 if the window has none. */
	int (*window_part)(const DIALOG *d, int part, int *x, int *y, int *w, int *h);
	void (*dialog_frame)(BITMAP *b, DIALOG *d);
	void (*statusbar)(BITMAP *b, DIALOG *d);
	/* menus */
	void (*menu_bar)(BITMAP *b, int x, int y, int w, int h);
	void (*menu_popup)(BITMAP *b, int x, int y, int w, int h);
	void (*menu_item)(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel);
	/* buttons */
	void (*button)(BITMAP *b, DIALOG *d);
	void (*toggle)(BITMAP *b, DIALOG *d);
	void (*icon)(BITMAP *b, DIALOG *d);          /* d_icon_proc (Allegro bitmap button) */
	void (*icon_button)(BITMAP *b, DIALOG *d);
	void (*bevel_button)(BITMAP *b, DIALOG *d);
	void (*switch_)(BITMAP *b, DIALOG *d);
	/* choices */
	void (*check)(BITMAP *b, DIALOG *d);
	void (*radio)(BITMAP *b, DIALOG *d);
	void (*popup)(BITMAP *b, DIALOG *d, const char *text);
	void (*stepper)(BITMAP *b, DIALOG *d, int pressed); /* pressed: 0, 1 up, 2 down */
	/* text */
	void (*text)(BITMAP *b, DIALOG *d, int align, int role); /* d_text/ctext/rtext/label */
	void (*edit)(BITMAP *b, DIALOG *d, int first, int caret);
	void (*textbox)(BITMAP *b, DIALOG *d, int lines, int offset, int rows);
	/* lists */
	void (*list)(BITMAP *b, DIALOG *d, const GUI_LIST *l);
	void (*icon_list)(BITMAP *b, DIALOG *d, const GUI_LIST *l);
	void (*tree)(BITMAP *b, DIALOG *d, const GUI_LIST *l);
	/* ranges */
	void (*slider)(BITMAP *b, DIALOG *d, int pos, int handle, int vertical);
	void (*scrollbar)(BITMAP *b, int x, int y, int w, int h, int vertical, int total, int visible,
	                  int offset, int flags, int pressed);
	void (*progress)(BITMAP *b, DIALOG *d);
	void (*tabs)(BITMAP *b, DIALOG *d);
	/* images */
	void (*desktop_icon)(BITMAP *b, DIALOG *d);
	/* feedback */
	void (*tooltip)(BITMAP *b, DIALOG *d);
	void (*alert_icon)(BITMAP *b, int kind, int x, int y);
	void (*cursor)(BITMAP *b, int kind, int x, int y);
};

/* Number of draw hooks and access by index (for the conformance test). */
#define GUI_THEME_HOOK_FIRST(t) ((void (**)(void))&(t)->clear)
#define GUI_THEME_HOOK_COUNT \
	((int)((offsetof(GUI_THEME, cursor) - offsetof(GUI_THEME, clear)) / sizeof(void (*)(void)) + 1))

/* The compiled-in themes (-DGUI_HAVE_<id> per theme; a build may contain one
 * theme or all of them). There is no default theme: a fresh context has none
 * (gui_theme NULL) until gui_set_theme picks one. */
extern GUI_THEME gui_theme_allegro;
extern GUI_THEME gui_theme_allegro12;
extern GUI_THEME gui_theme_retro95;
extern GUI_THEME gui_theme_retrodesktop;
extern GUI_THEME gui_theme_simpleui;
extern GUI_THEME gui_theme_atari_tos;
extern GUI_THEME gui_theme_cassette;
extern GUI_THEME gui_theme_classickit;
extern GUI_THEME gui_theme_mac6;
extern GUI_THEME gui_theme_mac9;

/* Does this theme follow the global font / gui_*_color (re-measured on use)? Only allegro. */
int gui_theme_follows_globals(const GUI_THEME *theme);

/* The active theme (never NULL): gui_theme, a macro onto the current context (al_gui.h). */
/* Font used by gui_textout_ex / the procs right now (control font, or a
 * d_text_proc dp2 override). */
const GUI_FONT *gui_current_font(void);
/* Make f the current font (NULL = the theme's control font); returns the
 * previous one for restoring. */
const GUI_FONT *gui_set_current_font(const GUI_FONT *f);
/* Text an edit box displays: dp, or bullets for D_PASSWORD. */
const char *gui_edit_text(const DIALOG *d, char *buf, int size);

/* ── Helpers for theme authors ───────────────────────────────────────── */

/* Text in a font role, honouring '&' shortcut underlines like gui_textout_ex. */
int gui_theme_text(BITMAP *b, int role, const char *s, int x, int y, int color, int centre);
int gui_theme_text_plain(BITMAP *b, int role, const char *s, int x, int y, int color);
int gui_theme_text_width(int role, const char *s);   /* ignores '&' */
int gui_theme_text_height(int role);
/* Same for an explicit font; bg >= 0 fills the text box first. */
int gui_font_text_ex(BITMAP *b, const GUI_FONT *f, const char *s, int x, int y, int color, int bg);
int gui_font_text(BITMAP *b, const GUI_FONT *f, const char *s, int x, int y, int color);
int gui_font_width(const GUI_FONT *f, const char *s);
int gui_font_height(const GUI_FONT *f);
/* Text clipped with "..." to fit w. Returns the drawn width. */
int gui_theme_text_fit(BITMAP *b, int role, const char *s, int x, int y, int w, int color);
/* Word-wrapped text (Allegro's textbox algorithm): draws lines offset..
 * into the rectangle; returns the number of lines. draw = 0 only counts. */
int gui_wrap_text(BITMAP *b, int role, const char *s, int x, int y, int w, int h, int offset, int color,
                  int wrap_words, int draw);
int gui_wrap_text_ex(BITMAP *b, int role, const char *s, int x, int y, int w, int h, int offset, int color,
                     int wrap_words, int draw, int pitch);

/* Primitives shared by themes. */
void gui_dotted_rect(BITMAP *b, int x1, int y1, int x2, int y2, int fg, int bg);
void gui_bevel(BITMAP *b, int x, int y, int w, int h, int tl, int br);          /* 1px */
void gui_bevel2(BITMAP *b, int x, int y, int w, int h, int tl_out, int br_out, int tl_in, int br_in);
void gui_round_rect(BITMAP *b, int x, int y, int w, int h, int r, int color);   /* outline */
void gui_round_rectfill(BITMAP *b, int x, int y, int w, int h, int r, int color);
void gui_checker(BITMAP *b, int x1, int y1, int x2, int y2, int c1, int c2);   /* 50% dither */
void gui_pattern8(BITMAP *b, int x1, int y1, int x2, int y2, const unsigned char pat[8], int fg, int bg);
void gui_vgradient(BITMAP *b, int x1, int y1, int x2, int y2, int top, int bottom);
void gui_hgradient(BITMAP *b, int x1, int y1, int x2, int y2, int left, int right);
/* Small glyphs: arrows (dir 0 up, 1 down, 2 left, 3 right), tick, cross. */
void gui_arrow(BITMAP *b, int cx, int cy, int size, int dir, int color);
void gui_tick(BITMAP *b, int x, int y, int size, int color);
/* Blend a 32-bit alpha sprite (makeacol32) onto b, leaving alpha 0. */
void gui_draw_alpha(BITMAP *b, BITMAP *spr, int x, int y);
/* Draw a 32-bit alpha sprite tinted to one colour (keeps coverage). */
void gui_draw_tinted(BITMAP *b, BITMAP *spr, int x, int y, int color);
/* Blend color over the rectangle with alpha 0..255. */
void gui_blend_rect(BITMAP *b, int x1, int y1, int x2, int y2, int color, int alpha);
int gui_mix(int c1, int c2, int t256);  /* c1 + (c2 - c1) * t / 256 */

/* Geometry shared by procs and hooks. */
void gui_scrollbar_thumb(int len, int total, int visible, int offset, int *pos, int *size);
/* Tab rectangle i of a d_tabs_proc (relative to the screen). Returns 0 past the end. */
int gui_tab_rect(const DIALOG *d, int i, int *x, int *y, int *w, int *h);
/* Height of one popup menu item (separators use menu_sep_h). */
int gui_menu_item_height(const MENU *m);

#ifdef __cplusplus
}
#endif

#endif /* AL_GUI_THEME_H */
