/*
 * al_gui_theme_mac9.c - the "mac9" theme: Mac OS 9 Platinum.
 *
 * Ported from RetroMac (_projects/RetroMac, the MacOS9-Authentic theme):
 *   - the window: ClassicMacChrome.swift's PlatinumBar - a 22 px #DADADA bar
 *     with 12 white/#737373 stripe rows from y+5, 11 px gradient-faced close,
 *     zoom and collapse boxes at y = 5, the title on a #DADADA plaque - and
 *     the body of os9.ca's window.min.css as RetroMac's widgets carry it
 *     (AppFolder.html: 1 px black frame with a 1 px #111 shadow, white/#999
 *     inset bevel, the content inset 4 px in its own black line); inactive
 *     windows lose stripes and boxes, the frame goes #525252, the title 50 %;
 *   - the Finder "N items" header under the title (AppFolder .m9-info);
 *   - scroll bars, the status row and the grow box (AppFolder .vsb/.sb-*,
 *     .be-status/.be-count/.be-resize): #D8D8D8 ground, #F3F3F3->#CFCFCF
 *     arrow buttons in a #808080 line with #2C2C2C 7x4 arrows, the 45 degree
 *     #D2D2D2/#C4C4C4 striped track, a white->#E3E3E3->#C7C7C7 thumb with
 *     three grip dots;
 *   - menus: PlatinumMenu.swift - #DADADA face in a black line with a
 *     white/#999 bevel and a 1 px #111 shadow, 20 px rows, 9 px separators
 *     (#999 over white), #3366CC highlight with white text, #808080 dimmed
 *     text, the 2 px tick at x+5..13 and the 5x9 submenu arrow at right-12;
 *   - the dialog frame: WindowBorderController.swift's "macos9" 3 px bevel
 *     (2 px #FFF / #5A5A62 outside, 1 px #E4E4E8 / #9A9AA2 inside) in a
 *     black line, open at the top under a title bar when there is one;
 *   - sliders: PlatinumVolumeSlider.swift - the sunken 6 px track (black
 *     top-left, white bottom-right, #D9D9D9 inside), 3 px tick marks, and
 *     the 14x10 knob: white->#999 gradient, #222 outline, radius 2, with a
 *     3 px pointer at the ticks (vertical as RetroMac, horizontal turned);
 *   - icon selection (AppFolder .be-item.sel): label black with white text,
 *     the icon darkened; the desktop label colour #CFCFE1 (theme.json);
 *   - cursors (Resources/Cursors/AppleSystem9, shown at 1x), the alert faces
 *     (MacOS9-Classic's alert-stop/caution/note) and the Finder wallpaper.
 * Built from Appearance Manager (Platinum) conventions where RetroMac has no
 * spec: rounded push buttons with a light gradient and a 3 px default ring,
 * bevelled check boxes and radios that go dark while pressed (the Platinum
 * tick, a 6 px dot), the inset edit-text frame, list boxes, the pop-up
 * button with its double arrow, little arrows, Platinum tabs, etched group
 * boxes, bevel buttons, disclosure triangles, the blue-violet progress bar
 * and its barber pole, help balloons, the menu bar with the rainbow Apple,
 * the clock and the Application menu. The lavender #CCCCFF highlight and a
 * #6666CC two-pixel focus ring are the Appearance defaults of the "Blue"
 * scheme. Platinum rings only fields and lists (outside them); al_gui
 * redraws only the object's own rectangle when focus moves, so here every
 * ring is drawn inside the object: over the frame of fields, lists and
 * buttons and pop-ups, round slider and switch tracks, and as an underline
 * of check and radio labels. Chicago 12 for controls, menus and titles; Geneva 12 for small
 * text, the info header and icon labels; Courier 12 for mono.
 *
 * Extension: `gui_mac9_clock` (char[16]) is the clock text in the menu bar.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_image.h"
#include "mac_font_chicago12.h"
#include "mac_font_geneva12.h"
#include "mac_font_courier12.h"
#include "mac9_assets.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

static int ugetat(const char *s, int i) { return ugetc(s + uoffset(s, i)); }

#define M (gui_theme_mac9.m)
#define HEX(h) makecol(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)

/* RetroMac's measured colours */
#define C_BLACK HEX(0x000000)
#define C_WHITE HEX(0xFFFFFF)
#define C_BAR HEX(0xDADADA)       /* PlatinumBar.bar, menu face */
#define C_STRIPE HEX(0x737373)    /* PlatinumBar.stripeDk */
#define C_BLUR HEX(0x525252)      /* PlatinumBar.frameBlur (inactive frame) */
#define C_BEVEL HEX(0x999999)     /* PlatinumBar.bevelLo, menu bevel, separator */
#define C_BOXLINE HEX(0x222222)   /* PlatinumBar.boxLine, knob outline */
#define C_GLYPH HEX(0x202020)     /* PlatinumBar.glyph */
#define C_SHADOW HEX(0x111111)    /* menu / window drop shadow */
#define C_MENUSEL HEX(0x3366CC)   /* PlatinumMenu highlight */
#define C_DIM HEX(0x808080)       /* PlatinumMenu textDim */
#define C_SBGROUND HEX(0xD8D8D8)  /* AppFolder .vsb / .be-status */
#define C_SBLINE HEX(0x808080)    /* AppFolder scroll bar lines */
#define C_ARROW HEX(0x2C2C2C)     /* AppFolder ARROW fill */
#define C_LABEL HEX(0xCFCFE1)     /* theme.json desktopLabel.background */
/* Appearance Manager (Platinum) */
#define C_FACE HEX(0xDDDDDD)      /* dialog / control background */
#define C_HILITE HEX(0xCCCCFF)    /* text / list highlight (lavender) */
#define C_FOCUS HEX(0x6666CC)     /* keyboard focus ring */
#define C_OFF HEX(0x999999)       /* disabled outlines and text */

char gui_mac9_clock[16] = "12:00 PM";

static struct {
	int ready;
	BITMAP *wallpaper, *alert[3], *finder16;
} k;

static int th(void) { return gui_font_height(gui_current_font()); }
static int dis(const DIALOG *d) { return (d->flags & D_DISABLED) != 0; }
static int foc(const DIALOG *d) { return (d->flags & D_GOTFOCUS) != 0; }
static int sel(const DIALOG *d) { return (d->flags & D_SELECTED) != 0; }

typedef struct { int l, t, r, b; } CLIP;
static CLIP clip_push(BITMAP *b, int x1, int y1, int x2, int y2) {
	CLIP c;
	get_clip_rect(b, &c.l, &c.t, &c.r, &c.b);
	add_clip_rect(b, x1, y1, x2, y2);
	return c;
}
static void clip_pop(BITMAP *b, CLIP c) { set_clip_rect(b, c.l, c.t, c.r, c.b); }

/* ── text: Mac menus and controls never underline shortcuts ─────────── */

static void strip_amp(const char *s, char *buf, int size) {
	int o = 0;
	for (int i = 0; s[i] && o < size - 1; i++) {
		if (s[i] == '&') {
			if (s[i + 1] == '&')
				i++;
			else
				continue;
		}
		buf[o++] = s[i];
	}
	buf[o] = 0;
}

/* Text in the current font without '&' markers; centre = x is the middle */
static int mtext(BITMAP *b, const char *s, int x, int y, int col, int centre) {
	char buf[512];
	strip_amp(s, buf, sizeof(buf));
	const GUI_FONT *f = gui_current_font();
	if (centre)
		x -= gui_font_width(f, buf) / 2;
	return gui_font_text(b, f, buf, x, y, col);
}

/* Text fitted into w with "...", '&' removed */
static void mtext_fit(BITMAP *b, int role, const char *s, int x, int y, int w, int col) {
	char buf[512];
	strip_amp(s, buf, sizeof(buf));
	gui_theme_text_fit(b, role, buf, x, y, w, col);
}

/* ── shapes ─────────────────────────────────────────────────────────── */

static int rr_inset(int r, int i) {
	if (r <= 0 || i >= r)
		return 0;
	double dy = r - i - 0.5;
	return (int)(r - sqrt((double)r * r - dy * dy) + 0.5);
}

/* Rounded rectangle filled row by row: one colour, or a vertical gradient */
static void rr_grad(BITMAP *b, int x, int y, int w, int h, int r, int top, int bot) {
	if (w <= 0 || h <= 0)
		return;
	r = MIN(r, MIN(w, h) / 2);
	for (int j = 0; j < h; j++) {
		int in = MAX(rr_inset(r, j), rr_inset(r, h - 1 - j));
		int c = top == bot ? top : gui_mix(top, bot, h > 1 ? j * 256 / (h - 1) : 0);
		hline(b, x + in, y + j, x + w - 1 - in, c);
	}
}
static void rr_fill(BITMAP *b, int x, int y, int w, int h, int r, int c) { rr_grad(b, x, y, w, h, r, c, c); }

static int in_rr(int px, int py, int x, int y, int w, int h, int r) {
	if (px < x || py < y || px >= x + w || py >= y + h)
		return 0;
	r = MIN(r, MIN(w, h) / 2);
	int j = py - y, in = MAX(rr_inset(r, j), rr_inset(r, h - 1 - j));
	return px >= x + in && px <= x + w - 1 - in;
}

/* A 2 px focus ring around (x, y, w, h), drawn outside it: callers pass an
 * inset rectangle so the ring stays inside the object */
static void focus_ring(BITMAP *b, int x, int y, int w, int h, int r) {
	int R = r > 0 ? r + 2 : 0;
	for (int j = 0; j < h + 4; j++)
		for (int i = 0; i < w + 4; i++) {
			int px = x - 2 + i, py = y - 2 + j;
			if (in_rr(px, py, x - 2, y - 2, w + 4, h + 4, R) && !in_rr(px, py, x, y, w, h, r))
				putpixel(b, px, py, C_FOCUS);
		}
}

/* Focus on a push / bevel button, which Platinum does not show: the ring
 * takes the place of the outline so it stays inside the object */
static void edge_focus(BITMAP *b, int x, int y, int w, int h, int r) {
	focus_ring(b, x + 2, y + 2, w - 4, h - 4, r > 2 ? r - 2 : 0);
}

/* Raised and sunken 1 px bevels */
static void raised(BITMAP *b, int x, int y, int w, int h) { gui_bevel(b, x, y, w, h, C_WHITE, HEX(0x999999)); }
static void sunken(BITMAP *b, int x, int y, int w, int h) { gui_bevel(b, x, y, w, h, HEX(0x999999), C_WHITE); }

/* Etched line / frame: #888 over white */
static void etched_hline(BITMAP *b, int x1, int x2, int y) {
	hline(b, x1, y, x2, HEX(0x888888));
	hline(b, x1 + 1, y + 1, x2 + 1, C_WHITE);
}
static void etched_rect(BITMAP *b, int x, int y, int w, int h) {
	rect(b, x + 1, y + 1, x + w - 1, y + h - 1, C_WHITE);
	rect(b, x, y, x + w - 2, y + h - 2, HEX(0x888888));
}

static void art(BITMAP *b, const char *const *rows, int x, int y, const char *keys, const int *cols) {
	for (int j = 0; rows[j]; j++)
		for (int i = 0; rows[j][i]; i++) {
			const char *kk = strchr(keys, rows[j][i]);
			if (rows[j][i] != ' ' && kk)
				putpixel(b, x + i, y + j, cols[kk - keys]);
		}
}

/* Icon states: Finder-selected icons darken, dimmed ones fade to white */
static void icon_tint(BITMAP *b, BITMAP *icon, int x, int y, int col, int amount) {
	if (!icon || bitmap_color_depth(icon) != 32)
		return;
	for (int j = 0; j < icon->h; j++)
		for (int i = 0; i < icon->w; i++)
			if (geta32(getpixel(icon, i, j)) > 96) {
				int px = getpixel(b, x + i, y + j);
				if (px >= 0)
					putpixel(b, x + i, y + j, gui_mix(px, col, amount));
			}
}

/* ── load ─────────────────────────────────────────────────────────────── */

static BITMAP *opaque(BITMAP *bmp) {
	ui_strip_alpha(bmp, 0, 0, bmp->w, bmp->h); /* so blit() keeps save_tga opaque */
	return bmp;
}

static void load_assets(void) {
	if (k.ready)
		return;
	k.wallpaper = opaque(ui_indexed_image_load(&m9_wallpaper));
	k.alert[0] = ui_image_load(&m9_alert_note);
	k.alert[1] = ui_image_load(&m9_alert_caution);
	k.alert[2] = ui_image_load(&m9_alert_stop);
	k.finder16 = ui_image_load(&m9_finder16);
	k.ready = 1;
}

static void mac9_unload(GUI_THEME *t) {
	(void)t;
	if (!k.ready)
		return;
	destroy_bitmap(k.wallpaper);
	for (int i = 0; i < 3; i++)
		destroy_bitmap(k.alert[i]);
	destroy_bitmap(k.finder16);
	memset(&k, 0, sizeof(k));
}

static void mac9_load(GUI_THEME *t) {
	load_assets();
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = &chicago12_font;
		t->fonts[i].aa = NULL;
		t->fonts[i].y_offset = 0;
	}
	t->fonts[GUI_FONT_SMALL].font = &geneva12_font;
	t->fonts[GUI_FONT_MONO].font = &courier12_font;
	t->c.fg = C_BLACK;
	t->c.bg = C_FACE;
	t->c.mg = C_OFF;
	t->c.text = C_BLACK;
	t->c.text_disabled = C_OFF;
	t->c.face = C_FACE;
	t->c.light = C_WHITE;
	t->c.shadow = HEX(0x999999);
	t->c.dark = C_BLACK;
	t->c.field = C_WHITE;
	t->c.field_text = C_BLACK;
	t->c.select = C_HILITE;
	t->c.select_text = C_BLACK;
	t->c.desktop = HEX(0x666699);
	t->c.window = C_BAR;
	t->c.title = C_BAR;
	t->c.title_text = C_BLACK;
	t->c.accent = C_MENUSEL;

	int h = text_height(&chicago12_font); /* 15 */
	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = 1;
	/* menus: PlatinumMenu.swift - 20 px rows, 9 px separators, rows from 2 px
	 * in (black line + bevel); width = text + 16 tick column + room */
	m->menu_bar_h = 20;          /* the Mac OS menu bar */
	m->menu_item_h = 20;         /* PlatinumMenuController.rowHeight */
	m->menu_sep_h = 9;           /* PlatinumMenuController.separatorHeight */
	m->menu_bar_pad = 16;        /* 8 px either side of a title */
	m->menu_pad = 4 + 16 + 16;   /* frame + tick column + right margin */
	m->menu_child_w = 16;        /* the submenu arrow at right - 12 */
	m->menu_frame = 2;           /* padTop 2 (the shadow is the extra px) */
	m->menu_frame_extra = 0;
	m->menu_bar_x0 = 34;         /* after the rainbow Apple */
	m->menu_drop_dx = 0;
	m->menu_drop_dy = -1;        /* the menu's top line on the bar's bottom line */
	m->menu_sub_dx = 1;          /* PlatinumMenu: x = parent.maxX - 1 */
	m->menu_sub_dy = -2;         /* first row level with the parent row */
	m->button_h = 20;            /* Appearance push button */
	m->button_pad = 14;
	m->check_h = 18;
	m->edit_h = 22;
	m->edit_pad = 5;
	m->textbox_pad = 5;
	m->row_h = h + 1;
	m->list_pad = 2;
	m->scroll_w = 16;            /* AppFolder .vsb: 15 px + 1 px #808080 line */
	m->scroll_arrow = 15;        /* .sb-btn 15x15 */
	m->scroll_min_thumb = 16;
	m->scroll_inset = 0;
	m->icon_cell_w = 72;
	m->icon_cell_h = 62;
	m->tree_indent = 16;
	m->slider_handle = 10;       /* PlatinumVolumeSlider knob: 10 along the track */
	m->slider_h = 22;
	m->progress_h = 14;
	m->stepper_w = 13;           /* little arrows */
	m->popup_h = 20;
	m->title_h = 22;             /* PlatinumBar.height */
	m->frame = 6;
	m->statusbar_h = 16;
	m->tab_h = 22;
	m->tab_pad = 12;
	m->tab_overlap = 0;
	m->groupbox_top = h + 2;
	m->alert_style = GUI_ALERT_STYLE_ICON;
	m->alert_pad = 13;
	m->alert_icon = 32;
	m->alert_button_w = 68;
	m->alert_button_h = 20;
	m->alert_button_order = 0;   /* Mac: the default button right-most */
	m->spacing = 8;
	m->margin = 10;
}

/* ── surfaces ─────────────────────────────────────────────────────────── */

static void m_clear(BITMAP *b, DIALOG *d) { clear_to_color(b, C_FACE); }

static void tile(BITMAP *b, BITMAP *img, int x, int y, int w, int h) {
	CLIP c = clip_push(b, x, y, x + w - 1, y + h - 1);
	for (int ty = y; ty < y + h; ty += img->h)
		for (int tx = x; tx < x + w; tx += img->w)
			blit(img, b, 0, 0, tx, ty, img->w, img->h);
	clip_pop(b, c);
}

static void m_desktop(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	switch (img ? d->d1 : GUI_DESKTOP_THEME) {
		case GUI_DESKTOP_SOLID: rectfill(b, d->x, d->y, x2, y2, d->bg); break;
		case GUI_DESKTOP_PATTERN:
		case GUI_DESKTOP_TILE:
			drawing_mode(DRAW_MODE_COPY_PATTERN, img, d->x, d->y);
			rectfill(b, d->x, d->y, x2, y2, 0);
			solid_mode();
			break;
		case GUI_DESKTOP_PICTURE:
			rectfill(b, d->x, d->y, x2, y2, gui_theme_mac9.c.desktop);
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
			break;
		default: /* the Mac OS 9 Finder desktop picture, tiled as the Finder does */
			if (k.wallpaper)
				tile(b, k.wallpaper, d->x, d->y, d->w, d->h);
			else
				rectfill(b, d->x, d->y, x2, y2, gui_theme_mac9.c.desktop);
	}
}

/* Platinum raised placard */
static void placard(BITMAP *b, int x, int y, int w, int h, int face) {
	rectfill(b, x, y, x + w - 1, y + h - 1, face);
	rect(b, x, y, x + w - 1, y + h - 1, HEX(0x777777));
	raised(b, x + 1, y + 1, w - 2, h - 2);
}

static void m_box(BITMAP *b, DIALOG *d) { placard(b, d->x, d->y, d->w, d->h, C_FACE); }

/* WindowBorderController's macos9 bevel: 3 px, outer 2 #FFF/#5A5A62, inner
 * 1 #E4E4E8/#9A9AA2 (open_top: the sides run up to y) */
static void frame_bevel(BITMAP *b, int x, int y, int w, int h, int open_top) {
	int tl[3] = {HEX(0xFFFFFF), HEX(0xFFFFFF), HEX(0xE4E4E8)};
	int br[3] = {HEX(0x5A5A62), HEX(0x5A5A62), HEX(0x9A9AA2)};
	for (int i = 0; i < 3; i++) {
		int x1 = x + i, y1 = y + i, x2 = x + w - 1 - i, y2 = y + h - 1 - i;
		if (open_top)
			y1 = y;
		else
			hline(b, x1, y1, x2 - 1, tl[i]);
		vline(b, x1, y1, y2 - 1, tl[i]);
		hline(b, x1, y2, x2, br[i]);
		vline(b, x2, y1, y2, br[i]);
	}
}

static void m_shadow_box(BITMAP *b, DIALOG *d) {
	int x = d->x, y = d->y, w = d->w - 1, h = d->h - 1;
	hline(b, x + 1, y + h, x + w, C_SHADOW);
	vline(b, x + w, y + 1, y + h, C_SHADOW);
	rect(b, x, y, x + w - 1, y + h - 1, C_BLACK);
	rectfill(b, x + 1, y + 1, x + w - 2, y + h - 2, C_FACE);
	frame_bevel(b, x + 1, y + 1, w - 2, h - 2, FALSE);
}

static void m_panel(BITMAP *b, DIALOG *d) {
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	switch (d->d1) {
		case GUI_PANEL_RAISED: m_box(b, d); break;
		case GUI_PANEL_INSET: /* Platinum secondary group / well */
			rectfill(b, d->x, d->y, x2, y2, C_FACE);
			sunken(b, d->x, d->y, d->w, d->h);
			break;
		case GUI_PANEL_INVERTED: /* a white content well */
			rectfill(b, d->x, d->y, x2, y2, C_WHITE);
			sunken(b, d->x, d->y, d->w, d->h);
			rect(b, d->x + 1, d->y + 1, x2 - 1, y2 - 1, HEX(0x444444));
			break;
		default: rectfill(b, d->x, d->y, x2, y2, C_FACE);
	}
}

/* Primary group box: etched frame, the caption interrupting the top edge */
static void m_groupbox(BITMAP *b, DIALOG *d) {
	int top = d->y + th() / 2;
	etched_rect(b, d->x, top, d->w, d->y + d->h - top);
	if (d->dp && ugetc(d->dp)) {
		int w = gui_strlen(d->dp);
		rectfill(b, d->x + 7, d->y, d->x + 12 + w, d->y + th() - 1, C_FACE);
		mtext(b, d->dp, d->x + 10, d->y, dis(d) ? C_OFF : C_BLACK, FALSE);
	}
}

static void m_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h)
		etched_hline(b, d->x, d->x + d->w - 2, d->y + d->h / 2 - 1);
	else {
		vline(b, d->x + d->w / 2 - 1, d->y, d->y + d->h - 2, HEX(0x888888));
		vline(b, d->x + d->w / 2, d->y + 1, d->y + d->h - 1, C_WHITE);
	}
}

/* ── windows ──────────────────────────────────────────────────────────── */

#define BAR 22 /* PlatinumBar.height */
#define BOX 11 /* PlatinumBar.boxSize */
#define INFO_H 16 /* AppFolder .m9-info */

static int is_frame(const DIALOG *d) { return d->proc == d_dialog_frame_proc; }

/* Top of the content's black line, below the bar and the info header */
static int body_top(const DIALOG *d) { return BAR + (d->dp2 && !is_frame(d) ? INFO_H + 2 : 0); }

/* Slot of a right-hand box, counted from the right (collapse, zoom, help) */
static int right_slot(int flags, int part) {
	static const int order[3][2] = {{GUI_WIN_COLLAPSE, GUI_WIN_MINIMIZE}, {GUI_WIN_ZOOM, GUI_WIN_MAXIMIZE},
	                                {GUI_WIN_HELP, GUI_WIN_HELP}};
	int want = part == GUI_PART_COLLAPSE ? GUI_WIN_COLLAPSE : part == GUI_PART_MINIMIZE ? GUI_WIN_MINIMIZE
	         : part == GUI_PART_ZOOM ? GUI_WIN_ZOOM : part == GUI_PART_MAXIMIZE ? GUI_WIN_MAXIMIZE : GUI_WIN_HELP;
	if (!(flags & want))
		return -1;
	int slot = 0;
	for (int i = 0; i < 3; i++) {
		if (order[i][0] == want || order[i][1] == want)
			return slot;
		if (flags & (order[i][0] | order[i][1]))
			slot++;
	}
	return -1;
}

static int m_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	int flags = is_frame(d) ? 0 : d->d1, W = d->w, H = d->h;
	if (is_frame(d)) {
		int top = (d->dp && ugetc(d->dp)) ? BAR : 4;
		switch (part) {
			case GUI_PART_CLIENT:
				*x = d->x + 4, *y = d->y + top, *w = W - 9, *h = H - 5 - top;
				return *w > 0 && *h > 0;
			case GUI_PART_TITLE:
				if (top != BAR)
					return 0;
				*x = d->x, *y = d->y, *w = W, *h = BAR;
				return 1;
		}
		return 0;
	}
	int top = body_top(d), bars = (flags & GUI_WIN_SCROLLS) ? 16 : 0;
	switch (part) {
		case GUI_PART_CLIENT: /* inside the content's black line */
			*x = d->x + 6, *y = d->y + top + 1, *w = W - 13 - bars, *h = H - top - 8 - bars;
			return *w > 0 && *h > 0;
		case GUI_PART_TITLE: *x = d->x, *y = d->y, *w = W, *h = BAR; return 1;
		case GUI_PART_CLOSE:
			if (!(flags & GUI_WIN_CLOSE))
				return 0;
			*x = d->x + 6, *y = d->y + 5, *w = *h = BOX; /* PlatinumBar.boxRects */
			return 1;
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE:
		case GUI_PART_HELP: {
			int slot = right_slot(flags, part);
			if (slot < 0)
				return 0;
			/* collapse at bar width - 6 - 11, the zoom 8 px further left */
			*x = d->x + (W - 1) - 6 - BOX - slot * (BOX + 8), *y = d->y + 5, *w = *h = BOX;
			return 1;
		}
		case GUI_PART_GROW:
			if (!(flags & GUI_WIN_GROW) || H < BAR + 24)
				return 0;
			*w = *h = 16;
			*x = d->x + W - 8 - 15, *y = d->y + H - 8 - 15;
			return 1;
		case GUI_PART_INFO:
			if (!d->dp2)
				return 0;
			*x = d->x + 5, *y = d->y + BAR, *w = W - 11, *h = INFO_H;
			return 1;
	}
	return 0;
}

/* PlatinumBar.drawBar: fill, frame on top and sides, bevel, stripes */
static void bar_draw(BITMAP *b, int x, int y, int w, int active) {
	int line = active ? C_BLACK : C_BLUR;
	rectfill(b, x, y, x + w - 1, y + BAR - 1, C_BAR);
	hline(b, x, y, x + w - 1, line);
	vline(b, x, y, y + BAR - 1, line);
	vline(b, x + w - 1, y, y + BAR - 1, line);
	hline(b, x + 1, y + 1, x + w - 3, C_WHITE);
	vline(b, x + 1, y + 1, y + BAR - 1, C_WHITE);
	vline(b, x + w - 2, y + 1, y + BAR - 1, C_BEVEL);
	if (active)
		for (int row = 0; row < 12; row++)
			hline(b, x + 2, y + 5 + row, x + w - 3, row % 2 == 0 ? C_WHITE : C_STRIPE);
}

/* PlatinumBar.drawBox: #222 outline, a diagonal #999 -> white face (pressed:
 * darker and reversed), #CCC / #888 inset, #808080 / white drop shadow */
static void box_draw(BITMAP *b, int x, int y, int part, int pressed) {
	int s = BOX;
	hline(b, x - 1, y - 1, x + s - 1, HEX(0x808080));
	vline(b, x - 1, y - 1, y + s - 1, HEX(0x808080));
	hline(b, x, y + s, x + s, C_WHITE);
	vline(b, x + s, y, y + s, C_WHITE);
	rect(b, x, y, x + s - 1, y + s - 1, C_BOXLINE);
	int fs = s - 2, c0 = pressed ? HEX(0xD9D9D9) : HEX(0x999999), c1 = pressed ? HEX(0x737373) : C_WHITE;
	for (int j = 0; j < fs; j++)
		for (int i = 0; i < fs; i++) /* 45 degrees: top-left to bottom-right */
			putpixel(b, x + 1 + i, y + 1 + j, gui_mix(c0, c1, (i + j) * 256 / (2 * fs - 2)));
	hline(b, x + 1, y + 1, x + s - 2, HEX(0xCCCCCC));
	vline(b, x + 1, y + 1, y + s - 2, HEX(0xCCCCCC));
	hline(b, x + 1, y + s - 2, x + s - 2, HEX(0x888888));
	vline(b, x + s - 2, y + 1, y + s - 2, HEX(0x888888));
	switch (part) {
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE: /* bottom and right edge of a 5 px square */
			hline(b, x + 2, y + 6, x + 6, C_GLYPH);
			vline(b, x + 6, y + 2, y + 6, C_GLYPH);
			break;
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE: /* two lines a row apart */
			hline(b, x + 2, y + 5, x + s - 3, C_GLYPH);
			hline(b, x + 2, y + 7, x + s - 3, C_GLYPH);
			break;
		case GUI_PART_HELP:
			putpixel(b, x + 4, y + 3, C_GLYPH);
			hline(b, x + 5, y + 2, x + 6, C_GLYPH);
			putpixel(b, x + 7, y + 3, C_GLYPH);
			putpixel(b, x + 6, y + 4, C_GLYPH);
			putpixel(b, x + 5, y + 5, C_GLYPH);
			putpixel(b, x + 5, y + 7, C_GLYPH);
			break;
		default: break; /* close: the plain box */
	}
}

/* PlatinumBar.drawTitle: a #DADADA plaque 15 px tall at y+4, text + 16 wide,
 * centred, kept between lx and rx */
static void title_draw(BITMAP *b, int x, int y, int w, const char *title, int active, int lx, int rx) {
	if (!title || !ugetc(title))
		return;
	const GUI_FONT *old = gui_set_current_font(&gui_theme_mac9.fonts[GUI_FONT_TITLE]);
	char buf[256];
	strip_amp(title, buf, sizeof(buf));
	int limit = MAX(0, rx - lx - 16), tw = MIN(gui_strlen(buf), limit);
	int pw = tw + 16, px = x + (w - pw) / 2;
	px = MAX(lx, MIN(px, rx - pw));
	rectfill(b, px, y + 4, px + pw - 1, y + 4 + 14, C_BAR);
	int col = active ? C_BLACK : gui_mix(C_BLACK, C_BAR, 128);
	gui_theme_text_fit(b, GUI_FONT_TITLE, buf, px + 8, y + (BAR - th()) / 2 + 1, tw, col);
	gui_set_current_font(old);
}

/* RetroMac's .be-resize: #D8D8D8, #808080 line on the left (and top), a white
 * inset and two diagonal #8A8A8A ridges inset 3 px */
static void grow_box(BITMAP *b, int x, int y, int w, int h, int top_line) {
	rectfill(b, x, y, x + w - 1, y + h - 1, C_SBGROUND);
	vline(b, x, y, y + h - 1, C_SBLINE);
	if (top_line)
		hline(b, x, y, x + w - 1, C_SBLINE);
	hline(b, x + 1, y + (top_line ? 1 : 0), x + w - 1, C_WHITE);
	int n = MIN(w, h) - 1 - 6;
	for (int j = 0; j <= n; j++)
		for (int i = 0; i <= n; i++) {
			int t = (i + j) * 100 / MAX(1, 2 * n);
			if ((t >= 33 && t < 45) || (t >= 66 && t < 78))
				putpixel(b, x + w - 4 - n + i, y + h - 4 - n + j, HEX(0x8A8A8A));
		}
}

static void m_scrollbar_draw(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible,
                             int offset, int flags, int pressed, int framed);

static void m_window(BITMAP *b, DIALOG *d, int pressed) {
	int active = !(d->flags & D_INACTIVE), x, y, w, h;
	int X = d->x, Y = d->y, W = d->w - 1, H = MAX(d->h, BAR + 1) - 1; /* frame without its shadow */
	int line = active ? C_BLACK : C_BLUR, top = body_top(d);
	int collapsed = d->h <= BAR + 1;
	CLIP c = clip_push(b, X, Y, X + d->w - 1, Y + MAX(d->h, BAR + 1) - 1);
	/* the frame: 1 px line with a 1 px shadow, white / #999 inset bevel */
	hline(b, X + 1, Y + H, X + W, active ? C_SHADOW : C_BLUR);
	vline(b, X + W, Y + 1, Y + H, active ? C_SHADOW : C_BLUR);
	rectfill(b, X + 1, Y + 1, X + W - 2, Y + H - 2, C_BAR);
	rect(b, X, Y, X + W - 1, Y + H - 1, line);
	raised(b, X + 1, Y + 1, W - 2, H - 2);
	bar_draw(b, X, Y, W, active);
	if (collapsed)
		hline(b, X, Y + H - 1, X + W - 1, line);
	static const int boxes[] = {GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_MAXIMIZE, GUI_PART_COLLAPSE,
	                            GUI_PART_MINIMIZE, GUI_PART_HELP};
	int lx = X + 2, rx = X + W - 3;
	for (int i = 0; i < 6; i++)
		if (m_window_part(d, boxes[i], &x, &y, &w, &h)) {
			if (boxes[i] == GUI_PART_CLOSE)
				lx = MAX(lx, x + w + 4);
			else
				rx = MIN(rx, x - 5);
			if (active) {
				/* the boxes sit on a gap in the stripes */
				rectfill(b, x - 2, Y + 4, x + w + 1, Y + 17, C_BAR);
				box_draw(b, x, y, boxes[i], pressed == boxes[i]);
			}
		}
	title_draw(b, X, Y, W, d->dp, active, lx, rx);
	if (!collapsed) {
		if (m_window_part(d, GUI_PART_INFO, &x, &y, &w, &h)) {
			/* .m9-info: #DADADA in a black line, #9C9C9C / white outside,
			 * white / #B3B3B3 inside, the text centred */
			hline(b, x - 1, y - 1, x + w - 1, HEX(0x9C9C9C));
			vline(b, x - 1, y - 1, y + h - 1, HEX(0x9C9C9C));
			hline(b, x, y + h, x + w, C_WHITE);
			vline(b, x + w, y, y + h, C_WHITE);
			rectfill(b, x + 1, y + 1, x + w - 2, y + h - 2, C_BAR);
			rect(b, x, y, x + w - 1, y + h - 1, C_BLACK);
			gui_bevel(b, x + 1, y + 1, w - 2, h - 2, C_WHITE, HEX(0xB3B3B3));
			const GUI_FONT *f = &gui_theme_mac9.fonts[GUI_FONT_SMALL];
			CLIP c2 = clip_push(b, x + 2, y + 1, x + w - 3, y + h - 2);
			int tw = gui_font_width(f, d->dp2);
			gui_font_text(b, f, d->dp2, x + (w - tw) / 2, y + (h - gui_font_height(f)) / 2, C_BLACK);
			clip_pop(b, c2);
		}
		/* the content: its own black line, #9C9C9C / white outside it,
		 * white / #ACACAC inside */
		int bx = X + 5, by = Y + top, bw = W - 10, bh = H - 5 - top;
		if (bh > 2) {
			hline(b, bx - 1, by - 1, bx + bw - 1, HEX(0x9C9C9C));
			vline(b, bx - 1, by - 1, by + bh - 1, HEX(0x9C9C9C));
			hline(b, bx, by + bh, bx + bw, C_WHITE);
			vline(b, bx + bw, by, by + bh, C_WHITE);
			rect(b, bx, by, bx + bw - 1, by + bh - 1, C_BLACK);
			rectfill(b, bx + 1, by + 1, bx + bw - 2, by + bh - 2, C_FACE);
			gui_bevel(b, bx + 1, by + 1, bw - 2, bh - 2, C_WHITE, HEX(0xACACAC));
		}
		if ((d->d1 & GUI_WIN_SCROLLS) && m_window_part(d, GUI_PART_CLIENT, &x, &y, &w, &h)) {
			/* empty document scroll bars inside the content's black line */
			m_scrollbar_draw(b, x + w, y, 16, h, TRUE, 0, 0, 0, active ? 0 : D_DISABLED, GUI_SB_NONE, FALSE);
			m_scrollbar_draw(b, x, y + h, w, 16, FALSE, 0, 0, 0, active ? 0 : D_DISABLED, GUI_SB_NONE, FALSE);
		}
		if (m_window_part(d, GUI_PART_GROW, &x, &y, &w, &h))
			grow_box(b, x, y, w, h, TRUE);
	}
	clip_pop(b, c);
}

/* Movable modal / alert: black line, the 3 px Platinum frame, #DDDDDD body;
 * a title bar (stripes, no boxes) when it has a title */
static void m_dialog_frame(BITMAP *b, DIALOG *d) {
	int X = d->x, Y = d->y, W = d->w - 1, H = d->h - 1;
	int titled = d->dp && ugetc(d->dp);
	hline(b, X + 1, Y + H, X + W, C_SHADOW);
	vline(b, X + W, Y + 1, Y + H, C_SHADOW);
	rect(b, X, Y, X + W - 1, Y + H - 1, C_BLACK);
	rectfill(b, X + 1, Y + 1, X + W - 2, Y + H - 2, C_FACE);
	if (titled) {
		bar_draw(b, X, Y, W, TRUE);
		title_draw(b, X, Y, W, d->dp, TRUE, X + 2, X + W - 3);
		frame_bevel(b, X + 1, Y + BAR, W - 2, H - 1 - BAR, TRUE);
	} else
		frame_bevel(b, X + 1, Y + 1, W - 2, H - 2, FALSE);
}

/* Status row (.be-status): #D8D8D8 cells with a white top inset and a
 * #808080 line after each, the resize box at the right end */
static void m_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *f, *last;
	int x = d->x, x2 = d->x + d->w - 1, y2 = d->y + d->h - 1, gw = MIN(15, d->h);
	rectfill(b, d->x, d->y, x2, y2, C_SBGROUND);
	hline(b, d->x, d->y, x2, C_SBLINE);
	hline(b, d->x, d->y + 1, x2, C_WHITE);
	grow_box(b, x2 - gw + 1, d->y, gw, d->h, TRUE);
	if (!d->dp)
		return;
	const GUI_FONT *sf = &gui_theme_mac9.fonts[GUI_FONT_SMALL];
	ustrzcpy(buf, sizeof(buf), d->dp);
	for (f = ustrtok_r(buf, "\t", &last); f && x < x2 - gw; f = ustrtok_r(NULL, "\t", &last)) {
		int cw = MIN(MAX(96, gui_font_width(sf, f) + 16), x2 - gw - x + 1); /* .be-count: min 96, 8 px pad */
		CLIP c = clip_push(b, x + 1, d->y + 2, x + cw - 2, y2);
		gui_font_text(b, sf, f, x + 8, d->y + 1 + (d->h - 1 - gui_font_height(sf)) / 2, C_BLACK);
		clip_pop(b, c);
		vline(b, x + cw - 1, d->y + 1, y2, C_SBLINE);
		x += cw;
	}
}

/* ── menus (PlatinumMenu.swift) ──────────────────────────────────────── */

/* The six-stripe Apple of the Mac OS 9 Apple menu */
static const char *const apple_art[] = {
	"........gg..", ".......gg...", ".......g....", "..ggg.gggg..", ".gggggggggg.",
	"yyyyyyyyyyy.", "yyyyyyyyyy..", "oooooooooo..", "oooooooooo..", "rrrrrrrrrrr.",
	"rrrrrrrrrrrr", ".pppppppppp.", ".pppppppppp.", "..bbbbbbbb..", "...bbb.bbb..", NULL};

static void apple_draw(BITMAP *b, int x, int y) {
	/* RainbowAppleController's stripe colours */
	int cols[6] = {makecol(97, 187, 70), makecol(253, 184, 39), makecol(245, 130, 31),
	               makecol(224, 58, 62), makecol(150, 61, 151), makecol(0, 157, 220)};
	art(b, apple_art, x, y, "gyorpb", cols);
}

/* Appearance menu bar: #DDDDDD, white top line, black bottom line, the
 * screen's rounded top corners; Apple at the left, clock and Application
 * menu at the right */
static void m_menu_bar(BITMAP *b, int x, int y, int w, int h) {
	int x2 = x + w - 1, y2 = y + h - 1;
	rectfill(b, x, y, x2, y2, C_FACE);
	hline(b, x, y, x2, C_WHITE);
	hline(b, x, y2, x2, C_BLACK);
	static const int corner[4] = {4, 2, 1, 1};
	for (int j = 0; j < 4; j++) {
		hline(b, x, y + j, x + corner[j] - 1, C_BLACK);
		hline(b, x2 - corner[j] + 1, y + j, x2, C_BLACK);
	}
	apple_draw(b, x + 12, y + 2);
	if (w < 360)
		return;
	/* Application menu: the Finder's small icon and name, an etched line before it */
	const GUI_FONT *mf = &gui_theme_mac9.fonts[GUI_FONT_MENU];
	int aw = 16 + 6 + gui_font_width(mf, "Finder") + 10, ax = x2 - aw;
	vline(b, ax - 1, y + 2, y2 - 2, HEX(0x888888));
	vline(b, ax, y + 2, y2 - 2, C_WHITE);
	if (k.finder16)
		gui_draw_alpha(b, k.finder16, ax + 6, y + (h - 16) / 2);
	gui_font_text(b, mf, "Finder", ax + 6 + 16 + 5, y + (h - gui_font_height(mf)) / 2, C_BLACK);
	/* the clock */
	int cw = gui_font_width(mf, gui_mac9_clock);
	gui_font_text(b, mf, gui_mac9_clock, ax - 12 - cw, y + (h - gui_font_height(mf)) / 2, C_BLACK);
}

/* #DADADA face in a black line, white / #999 bevel, the 1 px #111 shadow */
static void m_menu_popup(BITMAP *b, int x, int y, int w, int h) {
	hline(b, x + 1, y + h - 1, x + w - 1, C_SHADOW);
	vline(b, x + w - 1, y + 1, y + h - 1, C_SHADOW);
	int bw = w - 1, bh = h - 1;
	rectfill(b, x + 1, y + 1, x + bw - 2, y + bh - 2, C_BAR);
	rect(b, x, y, x + bw - 1, y + bh - 1, C_BLACK);
	hline(b, x + 1, y + 1, x + bw - 2, C_WHITE);
	vline(b, x + 1, y + 1, y + bh - 2, C_WHITE);
	hline(b, x + 1, y + bh - 2, x + bw - 2, C_BEVEL);
	vline(b, x + bw - 2, y + 1, y + bh - 2, C_BEVEL);
}

static char *split_around_tab(const char *s, char **tok1, char **tok2) {
	char *buf = _al_ustrdup(s), *last;
	*tok1 = ustrtok_r(buf, "\t", &last);
	*tok2 = ustrtok_r(NULL, "", &last);
	return buf;
}

/* The command key (place of interest sign), 9x9 */
static const char *const cmd_art[] = {".##...##.", "#..#.#..#", "#..#.#..#", ".#######.", "...#.#...",
                                      ".#######.", "#..#.#..#", "#..#.#..#", ".##...##.", NULL};

/* Shortcut text: "Ctrl+X" is shown as the command key and X */
static void shortcut_draw(BITMAP *b, const char *s, int right, int y, int col) {
	int cols[1] = {col};
	if (!strncmp(s, "Ctrl+", 5)) {
		const char *key = s + 5;
		int kw = gui_strlen(key), kx = right - kw;
		mtext(b, key, kx, y, col, FALSE);
		art(b, cmd_art, kx - 11, y + 3, "#", cols);
	} else
		mtext(b, s, right - gui_strlen(s), y, col, FALSE);
}

static void m_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int selected) {
	int dimmed = (m->flags & D_DISABLED) != 0;
	char *buf, *tok1, *tok2;
	if (bar) {
		/* a menu title: highlighted in the menu colour while its menu is open */
		int on = selected && !dimmed;
		rectfill(b, x, y + 1, x + w - 1, y + h - 2, on ? C_MENUSEL : C_FACE);
		buf = split_around_tab(m->text, &tok1, &tok2);
		if (tok1)
			mtext(b, tok1, x + M.menu_bar_pad / 2, y + (h - th()) / 2, dimmed ? C_DIM : on ? C_WHITE : C_BLACK,
			      FALSE);
		free(buf);
		return;
	}
	/* the row as RetroMac lays it out: from x = 1 inside the black line */
	int rx = x - 1, rw = w + 1, mid = y + h / 2;
	if (!ugetc(m->text)) {
		rectfill(b, rx, y, rx + rw - 1, y + h - 1, C_BAR);
		hline(b, rx + 1, y + (h + 1) / 2 - 1, rx + rw - 2, C_BEVEL);
		hline(b, rx + 1, y + (h + 1) / 2, rx + rw - 2, C_WHITE);
		return;
	}
	int on = selected && !dimmed;
	rectfill(b, rx, y, rx + rw - 1, y + h - 1, on ? C_MENUSEL : C_BAR);
	if (!on) { /* put the bevel back under a plain row */
		vline(b, x - 1, y, y + h - 1, C_WHITE);
	}
	int col = dimmed ? C_DIM : on ? C_WHITE : C_BLACK;
	if (m->flags & D_SELECTED) {
		/* the tick, 2 px wide: (5,mid) (8,mid+3) (13,mid-4) - drawn 1 px further
		 * left, as Chicago's bitmap glyphs have no left bearing */
		for (int t = 0; t < 2; t++) {
			line(b, rx + 4, mid + t - 1, rx + 7, mid + 2 + t, col);
			line(b, rx + 7, mid + 2 + t, rx + 12, mid - 4 + t, col);
		}
	} else if (m->dp) {
		BITMAP *icon = m->dp;
		if (icon->h <= h && icon->w <= 16)
			gui_draw_alpha(b, icon, rx + 1, y + (h - icon->h) / 2);
	}
	int ty = y + (h - th()) / 2;
	buf = split_around_tab(m->text, &tok1, &tok2);
	if (tok1)
		mtext(b, tok1, rx + 16, ty, col, FALSE);
	if (tok2)
		shortcut_draw(b, tok2, rx + rw - 12, ty, col);
	free(buf);
	if (m->child) { /* a 5x9 triangle at right - 12 */
		int ax = rx + rw - 12;
		for (int i = 0; i < 5; i++)
			vline(b, ax + i, mid - 4 + i, mid + 4 - i, col);
	}
}

/* ── buttons ─────────────────────────────────────────────────────────── */

enum { ST_NORMAL, ST_PRESSED, ST_DISABLED, ST_LATCHED };

/* A Platinum body: outline, white / grey bevel, light vertical gradient.
 * Pressed: dark face, the bevel turned round. */
static void body(BITMAP *b, int x, int y, int w, int h, int r, int st) {
	static const int pal[4][5] = {
		/* outline, top-left, bottom-right, face top, face bottom */
		{0x000000, 0xFFFFFF, 0x9C9C9C, 0xF2F2F2, 0xD0D0D0},
		{0x000000, 0x555555, 0x9A9A9A, 0x6E6E6E, 0x868686},
		{0x999999, 0xF0F0F0, 0xCCCCCC, 0xE2E2E2, 0xDCDCDC},
		{0x000000, 0x8A8A8A, 0xE6E6E6, 0xA8A8A8, 0xBEBEBE},
	};
	const int *p = pal[st];
	rr_fill(b, x, y, w, h, r, HEX(p[0]));
	rr_fill(b, x + 1, y + 1, w - 2, h - 2, r - 1, HEX(p[2]));
	rr_fill(b, x + 1, y + 1, w - 3, h - 3, r - 1, HEX(p[1]));
	rr_grad(b, x + 2, y + 2, w - 4, h - 4, r - 2, HEX(p[3]), HEX(p[4]));
}

static int button_state(const DIALOG *d) {
	if (dis(d))
		return ST_DISABLED;
	return sel(d) ? ST_PRESSED : ST_NORMAL;
}

/* The default ring: 3 px round the button - a black line, a bevelled band */
static void default_ring(BITMAP *b, int x, int y, int w, int h, int r, int disabled) {
	rr_fill(b, x - 3, y - 3, w + 6, h + 6, r + 3, disabled ? C_OFF : C_BLACK);
	rr_fill(b, x - 2, y - 2, w + 4, h + 4, r + 2, HEX(0x8C8C8C));
	rr_fill(b, x - 2, y - 2, w + 3, h + 3, r + 2, C_WHITE);
	rr_fill(b, x - 1, y - 1, w + 2, h + 2, r + 1, disabled ? C_FACE : HEX(0xC8C8C8));
}

static void label_centre(BITMAP *b, const DIALOG *d, const char *s, int st) {
	int col = st == ST_DISABLED ? C_OFF : st == ST_PRESSED ? C_WHITE : C_BLACK;
	mtext(b, s, d->x + d->w / 2, d->y + (d->h - th()) / 2, col, TRUE);
}

#define BTN_R 4

static void m_button(BITMAP *b, DIALOG *d) {
	int st = button_state(d);
	if (d->flags & D_DEFAULT)
		default_ring(b, d->x, d->y, d->w, d->h, BTN_R, dis(d));
	body(b, d->x, d->y, d->w, d->h, BTN_R, st);
	if (foc(d) && !dis(d))
		edge_focus(b, d->x, d->y, d->w, d->h, BTN_R);
	if (d->dp)
		label_centre(b, d, d->dp, st);
}

/* Toggle: a push button that stays in (latched); dark while held */
static void m_toggle(BITMAP *b, DIALOG *d) {
	int st = dis(d) ? ST_DISABLED : (d->flags & D_PRESSED) ? ST_PRESSED : sel(d) ? ST_LATCHED : ST_NORMAL;
	body(b, d->x, d->y, d->w, d->h, BTN_R, st);
	if (foc(d) && !dis(d))
		edge_focus(b, d->x, d->y, d->w, d->h, BTN_R);
	if (d->dp)
		label_centre(b, d, d->dp, st);
}

/* Bevel button: square, 1 px #555 line, 2 px bevel; in = sunken grey */
static void bevel_body(BITMAP *b, int x, int y, int w, int h, int st) {
	int line = st == ST_DISABLED ? C_OFF : HEX(0x555555);
	rect(b, x, y, x + w - 1, y + h - 1, line);
	if (st == ST_NORMAL || st == ST_DISABLED) {
		rectfill(b, x + 1, y + 1, x + w - 2, y + h - 2, C_FACE);
		if (st == ST_NORMAL) {
			gui_bevel2(b, x + 1, y + 1, w - 2, h - 2, C_WHITE, HEX(0x888888), HEX(0xEEEEEE), HEX(0xAAAAAA));
		} else
			raised(b, x + 1, y + 1, w - 2, h - 2);
	} else {
		int face = st == ST_PRESSED ? HEX(0x7A7A7A) : HEX(0xAAAAAA);
		rectfill(b, x + 1, y + 1, x + w - 2, y + h - 2, face);
		gui_bevel2(b, x + 1, y + 1, w - 2, h - 2, HEX(0x555555), HEX(0xDDDDDD), gui_mix(face, C_BLACK, 64),
		           gui_mix(face, C_WHITE, 96));
	}
}

static int bevel_state(const DIALOG *d) {
	if (dis(d))
		return ST_DISABLED;
	if (d->flags & D_PRESSED)
		return ST_PRESSED;
	return sel(d) ? ST_LATCHED : ST_NORMAL;
}

static void m_bevel_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp2;
	int st = bevel_state(d), g = st == ST_PRESSED || st == ST_LATCHED;
	bevel_body(b, d->x, d->y, d->w, d->h, st);
	int col = st == ST_DISABLED ? C_OFF : st == ST_PRESSED ? C_WHITE : C_BLACK;
	int ty = d->y + (d->h - th()) / 2 + g;
	CLIP c = clip_push(b, d->x + 2, d->y + 2, d->x + d->w - 3, d->y + d->h - 3);
	if (icon) {
		int iy = d->y + (d->h - icon->h - (d->dp ? th() : 0)) / 2 + g;
		int ix = d->x + (d->w - icon->w) / 2 + g;
		gui_draw_alpha(b, icon, ix, iy);
		if (st == ST_DISABLED)
			icon_tint(b, icon, ix, iy, C_FACE, 128);
		ty = iy + icon->h;
	}
	if (d->dp)
		mtext(b, d->dp, d->x + d->w / 2 + g, ty, col, TRUE);
	clip_pop(b, c);
	if (foc(d) && !dis(d))
		edge_focus(b, d->x, d->y, d->w, d->h, 0);
}

static void m_icon_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int st = bevel_state(d), g = st == ST_PRESSED || st == ST_LATCHED;
	if (st == ST_NORMAL && sel(d))
		st = ST_LATCHED;
	bevel_body(b, d->x, d->y, d->w, d->h, st);
	int lw = d->dp2 ? gui_strlen(d->dp2) + 4 : 0, iw = icon ? icon->w : 0;
	int x = d->x + (d->w - iw - lw) / 2 + g;
	CLIP c = clip_push(b, d->x + 2, d->y + 2, d->x + d->w - 3, d->y + d->h - 3);
	if (icon) {
		int iy = d->y + (d->h - icon->h) / 2 + g;
		gui_draw_alpha(b, icon, x, iy);
		if (st == ST_DISABLED)
			icon_tint(b, icon, x, iy, C_FACE, 140);
		else if (st == ST_PRESSED)
			icon_tint(b, icon, x, iy, C_BLACK, 90);
	}
	if (d->dp2)
		mtext(b, d->dp2, x + iw + 4, d->y + (d->h - th()) / 2 + g, st == ST_DISABLED ? C_OFF : C_BLACK, FALSE);
	clip_pop(b, c);
	if (foc(d) && !dis(d))
		edge_focus(b, d->x, d->y, d->w, d->h, 0);
}

/* Label right of a control */
static void side_label(BITMAP *b, const DIALOG *d, int x) {
	if (d->dp)
		mtext(b, d->dp, x, d->y + (d->h - th()) / 2, dis(d) ? C_OFF : C_BLACK, FALSE);
}

/* Platinum checks and radios show no keyboard focus; al_gui wants one, so
 * the label is underlined in the focus colour (inside the object) */
static void label_focus(BITMAP *b, const DIALOG *d, int x) {
	if (d->dp) /* also wipes it on losing focus: these hooks do not clear their rectangle */
		hline(b, x, d->y + (d->h - th()) / 2 + th() - 2, x + gui_strlen(d->dp) - 1,
		      foc(d) && !dis(d) ? C_FOCUS : C_FACE);
}

/* The knob of the volume slider (14 across x 10 along): white -> #999
 * gradient, #222 outline, radius 2; st darkens it (pressed) or greys it */
static void knob(BITMAP *b, int x, int y, int w, int h, int st) {
	int top = st == ST_DISABLED ? HEX(0xEEEEEE) : st == ST_PRESSED ? HEX(0xBBBBBB) : C_WHITE;
	int bot = st == ST_DISABLED ? HEX(0xCCCCCC) : st == ST_PRESSED ? HEX(0x666666) : HEX(0x999999);
	rr_fill(b, x, y, w, h, 2, st == ST_DISABLED ? C_OFF : C_BOXLINE);
	rr_grad(b, x + 1, y + 1, w - 2, h - 2, 1, top, bot);
}

/* The sunken 6 px track of PlatinumVolumeSlider */
static void slider_track(BITMAP *b, int x, int y, int w, int h, int fill, int disabled) {
	rectfill(b, x, y, x + w - 1, y + h - 1, HEX(0x808080));
	rectfill(b, x + 1, y + 1, x + w - 2, y + h - 2, fill >= 0 ? fill : disabled ? HEX(0xE6E6E6) : HEX(0xD9D9D9));
	vline(b, x, y, y + h - 1, disabled ? C_OFF : C_BLACK);
	hline(b, x, y, x + w - 1, disabled ? C_OFF : C_BLACK);
	vline(b, x + w - 1, y + 1, y + h - 1, C_WHITE);
	hline(b, x + 1, y + h - 1, x + w - 1, C_WHITE);
}

/* Switch: a little Platinum slide switch - the track lit blue when on */
static void m_switch(BITMAP *b, DIALOG *d) {
	int on = sel(d), h = 12, w = 30, y = d->y + (d->h - h) / 2, x = d->x + 3;
	int st = dis(d) ? ST_DISABLED : (d->flags & D_PRESSED) ? ST_PRESSED : ST_NORMAL;
	rectfill(b, x - 3, y - 1, x + w + 2, y + h, C_FACE); /* the knob and focus ring move */
	slider_track(b, x, y + 3, w, 6, on && !dis(d) ? HEX(0x8080E0) : -1, dis(d));
	int kx = on ? x + w - 12 : x - 2;
	knob(b, kx, y - 1, 14, h + 2, st);
	vline(b, kx + 5, y + 3, y + h - 4, st == ST_DISABLED ? C_OFF : HEX(0x777777));
	vline(b, kx + 8, y + 3, y + h - 4, st == ST_DISABLED ? C_OFF : HEX(0x777777));
	if (foc(d) && !dis(d)) /* round the track, inside the object */
		focus_ring(b, x, y + 3, w, 6, 0);
	side_label(b, d, x + w + 8);
}

static void m_icon(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	if (d->dp2 && sel(d))
		img = d->dp2;
	if (d->dp3 && dis(d))
		img = d->dp3;
	if (img)
		stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
	if (sel(d) && !d->dp2) /* selected: darkened, as Finder icons */
		for (int j = 0; j < d->h; j++)
			for (int i = 0; i < d->w; i++)
				putpixel(b, d->x + i, d->y + j, gui_mix(getpixel(b, d->x + i, d->y + j), C_BLACK, 110));
	if (foc(d) && d->w > 4 && d->h > 4)
		focus_ring(b, d->x + 2, d->y + 2, d->w - 4, d->h - 4, 0);
}

/* ── choices ─────────────────────────────────────────────────────────── */

/* Platinum check mark: bold, inside the 12 px box */
static const char *const tick_art[] = {"         ##", "        ###", "       ###", "  ##  ###", "  #######",
                                       "   #####", "    ###", "     #", NULL};

static int choice_state(const DIALOG *d) {
	if (dis(d))
		return ST_DISABLED;
	return (d->flags & D_PRESSED) ? ST_PRESSED : ST_NORMAL;
}

/* 12x12 Platinum box: raised bevel, light gradient; dark while pressed */
static void check_box(BITMAP *b, int x, int y, int st) {
	body(b, x, y, 12, 12, 0, st);
}

static void m_check(BITMAP *b, DIALOG *d) {
	int bs = 12, by = d->y + (d->h - bs) / 2, st = choice_state(d);
	int bx = d->x;
	if (!d->d1 && d->dp) { /* box after the label */
		DIALOG t = *d;
		side_label(b, &t, d->x);
		bx = d->x + gui_strlen(d->dp) + 6;
	}
	check_box(b, bx, by, st);
	int ink = st == ST_DISABLED ? C_OFF : st == ST_PRESSED ? C_WHITE : C_BLACK;
	int cols[1] = {ink};
	if (d->flags & D_MIXED)
		rectfill(b, bx + 3, by + 5, bx + 8, by + 6, ink);
	else if (sel(d))
		art(b, tick_art, bx, by + 2, "#", cols);
	if (d->d1)
		side_label(b, d, bx + bs + 6);
	label_focus(b, d, d->d1 ? bx + bs + 6 : d->x);
}

static void m_radio(BITMAP *b, DIALOG *d) {
	int s = 12, x = d->x, y = d->y + (d->h - s) / 2, st = choice_state(d);
	int ink = st == ST_DISABLED ? C_OFF : st == ST_PRESSED ? C_WHITE : C_BLACK;
	if (d->d2 == 1) {
		check_box(b, x, y, st);
		if (sel(d))
			rectfill(b, x + 3, y + 3, x + 8, y + 8, ink);
	} else {
		static const int pal[4][5] = {
			{0x000000, 0xFFFFFF, 0x9C9C9C, 0xF2F2F2, 0xC8C8C8},
			{0x000000, 0x555555, 0x9A9A9A, 0x6E6E6E, 0x868686},
			{0x999999, 0xF0F0F0, 0xCCCCCC, 0xE2E2E2, 0xDCDCDC},
			{0x000000, 0x8A8A8A, 0xE6E6E6, 0xA8A8A8, 0xBEBEBE},
		};
		const int *p = pal[st];
		for (int j = 0; j < s; j++)
			for (int i = 0; i < s; i++) {
				double dx = i - 5.5, dy = j - 5.5, r = sqrt(dx * dx + dy * dy);
				int c;
				if (r > 6.1)
					continue;
				if (r > 5.0)
					c = HEX(p[0]);
				else if (r > 4.0)
					c = (dx + dy < 0) ? HEX(p[1]) : HEX(p[2]);
				else
					c = gui_mix(HEX(p[3]), HEX(p[4]), (j + i) * 256 / (2 * s - 2));
				putpixel(b, x + i, y + j, c);
			}
		if (sel(d)) /* the Platinum dot, 6 px with rounded corners */
			for (int j = 0; j < s; j++)
				for (int i = 0; i < s; i++) {
					double dx = i - 5.5, dy = j - 5.5;
					if (dx * dx + dy * dy < 8.6)
						putpixel(b, x + i, y + j, ink);
				}
	}
	side_label(b, d, x + s + 6);
	label_focus(b, d, x + s + 6);
}

/* The double arrow of a pop-up button */
static void double_arrow(BITMAP *b, int cx, int cy, int col) {
	gui_arrow(b, cx, cy - 4, 4, 0, col);
	gui_arrow(b, cx, cy + 3, 4, 1, col);
}

/* Pop-up menu button: a rounded push button with the double arrow in its
 * own section at the right */
static void m_popup(BITMAP *b, DIALOG *d, const char *s) {
	int st = dis(d) ? ST_DISABLED : sel(d) ? ST_PRESSED : ST_NORMAL, aw = 20;
	body(b, d->x, d->y, d->w, d->h, 3, st);
	if (foc(d) && !dis(d))
		edge_focus(b, d->x, d->y, d->w, d->h, 3);
	int ax = d->x + d->w - aw;
	vline(b, ax, d->y + 3, d->y + d->h - 4, st == ST_PRESSED ? HEX(0x555555) : HEX(0x999999));
	vline(b, ax + 1, d->y + 3, d->y + d->h - 4, st == ST_PRESSED ? HEX(0x999999) : C_WHITE);
	int col = st == ST_DISABLED ? C_OFF : st == ST_PRESSED ? C_WHITE : C_BLACK;
	double_arrow(b, ax + aw / 2, d->y + d->h / 2, col);
	mtext_fit(b, GUI_FONT_CONTROL, s, d->x + 9, d->y + (d->h - th()) / 2, d->w - aw - 14, col);
}

/* Sunken field frame: #999 / white outside, #333 / #888 inside */
static void field(BITMAP *b, int x, int y, int w, int h, int disabled) {
	rectfill(b, x + 2, y + 2, x + w - 3, y + h - 3, disabled ? HEX(0xEEEEEE) : C_WHITE);
	gui_bevel(b, x, y, w, h, HEX(0x999999), C_WHITE);
	gui_bevel(b, x + 1, y + 1, w - 2, h - 2, disabled ? C_OFF : HEX(0x333333), disabled ? HEX(0xCCCCCC) : HEX(0x888888));
}

/* Keyboard focus of a field: Platinum's 2 px ring sits outside the frame,
 * but al_gui only redraws the object's own rectangle when focus moves, so
 * the ring takes the frame's place instead (ring, then the dark line). */
static void field_focus(BITMAP *b, int x, int y, int w, int h) {
	focus_ring(b, x + 2, y + 2, w - 4, h - 4, 0);
	rect(b, x + 2, y + 2, x + w - 3, y + h - 3, HEX(0x333333));
}

/* Little arrows: a 13 px rounded control halved, a field with the value */
static void m_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	int sw = M.stepper_w, ax = d->x + d->w - sw, ah = MIN(d->h, 23), ay = d->y + (d->h - ah) / 2, mid = ay + ah / 2;
	int fw = ax - d->x - 3;
	field(b, d->x, d->y, fw, d->h, dis(d));
	if (foc(d) && !dis(d))
		field_focus(b, d->x, d->y, fw, d->h);
	rr_fill(b, ax, ay, sw, ah, 3, dis(d) ? C_OFF : C_BLACK);
	for (int half = 0; half < 2; half++) {
		int y1 = half ? mid + 1 : ay + 1, y2 = half ? ay + ah - 2 : mid - 1;
		int on = pressed == half + 1 && !dis(d);
		int st = dis(d) ? ST_DISABLED : on ? ST_PRESSED : ST_NORMAL;
		static const int pal[4][4] = {{0xFFFFFF, 0x9C9C9C, 0xF0F0F0, 0xCECECE},
		                              {0x555555, 0x9A9A9A, 0x6E6E6E, 0x868686},
		                              {0xF0F0F0, 0xCCCCCC, 0xE2E2E2, 0xDCDCDC},
		                              {0, 0, 0, 0}};
		CLIP c = clip_push(b, ax + 1, y1, ax + sw - 2, y2);
		rr_fill(b, ax + 1, ay + 1, sw - 2, ah - 2, 2, HEX(pal[st][1]));
		rr_fill(b, ax + 1, ay + 1, sw - 3, ah - 3, 2, HEX(pal[st][0]));
		rr_grad(b, ax + 2, ay + 2, sw - 4, ah - 4, 1, HEX(pal[st][2]), HEX(pal[st][3]));
		clip_pop(b, c);
		hline(b, ax + 2, y2 + (half ? 0 : 0), ax + sw - 3, half ? HEX(pal[st][1]) : HEX(pal[st][1]));
		gui_arrow(b, ax + sw / 2, half ? (y1 + y2) / 2 - 1 : (y1 + y2) / 2 - 1, 3, half, st == ST_DISABLED ? C_OFF
		          : on ? C_WHITE : C_BLACK);
	}
	hline(b, ax + 1, mid, ax + sw - 2, dis(d) ? C_OFF : C_BLACK);
	snprintf(buf, sizeof(buf), "%d", d->d2);
	int tw = gui_strlen(buf), tx = d->x + fw - 5 - tw, ty = d->y + (d->h - th()) / 2;
	if (foc(d) && !dis(d)) {
		rectfill(b, tx - 1, ty + 2, tx + tw, ty + th() - 2, C_HILITE);
		mtext(b, buf, tx, ty, C_BLACK, FALSE);
	} else
		mtext(b, buf, tx, ty, dis(d) ? C_OFF : C_BLACK, FALSE);
}

/* ── text ─────────────────────────────────────────────────────────────── */

static void m_text(BITMAP *b, DIALOG *d, int align, int role) {
	if (!d->dp)
		return;
	int col = dis(d) ? C_OFF : C_BLACK;
	if (align == 1)
		mtext(b, d->dp, d->x + d->w / 2, d->y, col, TRUE);
	else if (align == 2)
		mtext(b, d->dp, d->x + d->w - gui_strlen(d->dp), d->y, col, FALSE);
	else
		mtext(b, d->dp, d->x, d->y, col, FALSE);
}

static void m_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char buf[16], pw[512];
	const GUI_FONT *f = gui_current_font();
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	int l = ustrlen(s), x = 0, inner = d->w - 2 * M.edit_pad, x0 = d->x + M.edit_pad;
	int fh = gui_font_height(f), ty = d->y + (d->h - fh) / 2;
	field(b, d->x, d->y, d->w, d->h, dis(d));
	if (foc(d) && !dis(d))
		field_focus(b, d->x, d->y, d->w, d->h);
	if (l == 0 && d->dp2 && !foc(d)) {
		gui_theme_text_fit(b, GUI_FONT_CONTROL, d->dp2, x0, ty, inner, C_OFF);
		return;
	}
	CLIP c = clip_push(b, d->x + 2, d->y + 2, d->x + d->w - 3, d->y + d->h - 3);
	for (int p = first; p <= l; p++) {
		int ch = ugetat(s, p);
		usetc(buf + usetc(buf, ch ? ch : ' '), 0);
		int w = gui_font_width(f, buf);
		if (x + w > inner)
			break;
		if (ch)
			gui_font_text(b, f, buf, x0 + x, ty, dis(d) ? C_OFF : C_BLACK);
		if (p == caret && foc(d))
			vline(b, x0 + x - (ch ? 1 : 0), ty + 2, ty + fh - 3, C_BLACK);
		x += w;
	}
	clip_pop(b, c);
}

/* ── scroll bars and lists (AppFolder .vsb / .sb-*) ──────────────────── */

/* Arrow button: #F3F3F3 -> #CFCFCF in a #808080 line, the #2C2C2C arrow */
static void sb_button(BITMAP *b, int x, int y, int w, int h, int dir, int on, int disabled) {
	rect(b, x, y, x + w - 1, y + h - 1, C_SBLINE);
	if (on)
		gui_vgradient(b, x + 1, y + 1, x + w - 2, y + h - 2, HEX(0x9E9E9E), HEX(0xB8B8B8));
	else
		gui_vgradient(b, x + 1, y + 1, x + w - 2, y + h - 2, HEX(0xF3F3F3), HEX(0xCFCFCF));
	int cx = x + w / 2, cy = y + h / 2;
	int col = disabled ? HEX(0xA8A8A8) : C_ARROW;
	/* 7x4 (the 9x9 SVG polygons) */
	switch (dir) {
		case 0: gui_arrow(b, cx, cy - 2, 4, 0, col); break;
		case 1: gui_arrow(b, cx, cy - 1, 4, 1, col); break;
		case 2: gui_arrow(b, cx - 2, cy, 4, 2, col); break;
		default: gui_arrow(b, cx - 1, cy, 4, 3, col); break;
	}
}

/* The thumb: white -> #E3E3E3 (40 %) -> #C7C7C7 across, #808080 line, three
 * 3 px #7E7E7E grip dots with a white light under each */
static void sb_thumb(BITMAP *b, int x, int y, int w, int h, int vert, int pressed) {
	rect(b, x, y, x + w - 1, y + h - 1, C_SBLINE);
	int n = vert ? w - 2 : h - 2;
	int c0 = pressed ? HEX(0xC8C8C8) : C_WHITE, c1 = pressed ? HEX(0xACACAC) : HEX(0xE3E3E3),
	    c2 = pressed ? HEX(0x929292) : HEX(0xC7C7C7);
	for (int i = 0; i < n; i++) {
		int t = n > 1 ? i * 100 / (n - 1) : 0;
		int c = t < 40 ? gui_mix(c0, c1, t * 256 / 40) : gui_mix(c1, c2, (t - 40) * 256 / 60);
		if (vert)
			vline(b, x + 1 + i, y + 1, y + h - 2, c);
		else
			hline(b, x + 1, y + 1 + i, x + w - 2, c);
	}
	int len = vert ? h : w;
	if (len < 15)
		return;
	int cx = x + w / 2, cy = y + h / 2;
	for (int g = -1; g <= 1; g++) {
		int gx = vert ? cx : cx + g * 5, gy = vert ? cy + g * 5 : cy;
		hline(b, gx - 1, gy - 1, gx, HEX(0x7E7E7E));
		hline(b, gx - 1, gy, gx + 1, HEX(0x7E7E7E));
		hline(b, gx, gy + 1, gx + 1, HEX(0x7E7E7E));
		putpixel(b, gx - 1, gy + 1, HEX(0xA6A6A6));
		hline(b, gx, gy + 2, gx + 1, C_WHITE);
	}
}

/* The 45 degree striped track: 1 px #D2D2D2 then 2 px #C4C4C4 */
static void sb_track(BITMAP *b, int x1, int y1, int x2, int y2, int dark) {
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++) {
			int c = ((x - y) & 3) == 0 ? HEX(0xD2D2D2) : HEX(0xC4C4C4);
			putpixel(b, x, y, dark ? gui_mix(c, C_BLACK, 70) : c);
		}
}

/* A bar in (x, y, w, h). framed: a #808080 line all round (standalone bars);
 * else only the line on the content side, the container draws the rest. */
static void m_scrollbar_draw(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible,
                             int offset, int flags, int pressed, int framed) {
	int disabled = (flags & D_DISABLED) != 0, a = M.scroll_arrow;
	int x2 = x + w - 1, y2 = y + h - 1;
	rectfill(b, x, y, x2, y2, C_SBGROUND);
	if (framed)
		rect(b, x, y, x2, y2, C_SBLINE);
	else if (vert)
		vline(b, x, y, y2, C_SBLINE);
	else
		hline(b, x, y, x2, C_SBLINE);
	/* inner box the buttons and track fill */
	int ix = x, iy = y, iw = w, ih = h;
	if (vert) {
		ix = x;
		iw = w - (framed ? 0 : 0);
	} else {
		iy = y;
		ih = h;
	}
	int len = vert ? ih : iw, start = vert ? iy : ix;
	if (len < 2 * a + 4) { /* too short for a track: arrows only */
		a = len / 2;
	}
	if (vert) {
		sb_button(b, ix, iy, iw, a, 0, pressed == GUI_SB_ARROW1, disabled);
		sb_button(b, ix, iy + ih - a, iw, a, 1, pressed == GUI_SB_ARROW2, disabled);
	} else {
		sb_button(b, ix, iy, a, ih, 2, pressed == GUI_SB_ARROW1, disabled);
		sb_button(b, ix + iw - a, iy, a, ih, 3, pressed == GUI_SB_ARROW2, disabled);
	}
	int t1 = start + a, t2 = start + len - a - 1; /* track between the buttons */
	if (t2 < t1)
		return;
	visible = MIN(visible, total);
	if (disabled || total <= visible) {
		/* nothing to scroll: the plain ground */
		if (vert)
			rectfill(b, ix + 1, t1, ix + iw - 2, t2, C_SBGROUND);
		else
			rectfill(b, t1, iy + 1, t2, iy + ih - 2, C_SBGROUND);
		return;
	}
	int tlen = MAX(1, len - 2 * (M.scroll_inset + M.scroll_arrow) - 1), pos, size;
	gui_scrollbar_thumb(tlen, total, visible, offset, &pos, &size);
	int p0 = t1 + pos, p1 = MIN(t2, t1 + pos + size);
	if (vert) {
		sb_track(b, ix + 1, t1, ix + iw - 2, t2, 0);
		if (pressed == GUI_SB_TRACK1)
			sb_track(b, ix + 1, t1, ix + iw - 2, p0, 1);
		else if (pressed == GUI_SB_TRACK2)
			sb_track(b, ix + 1, p1, ix + iw - 2, t2, 1);
		sb_thumb(b, ix + (framed ? 0 : 0), p0, iw, p1 - p0 + 1, TRUE, pressed == GUI_SB_THUMB);
	} else {
		sb_track(b, t1, iy + 1, t2, iy + ih - 2, 0);
		if (pressed == GUI_SB_TRACK1)
			sb_track(b, t1, iy + 1, p0, iy + ih - 2, 1);
		else if (pressed == GUI_SB_TRACK2)
			sb_track(b, p1, iy + 1, t2, iy + ih - 2, 1);
		sb_thumb(b, p0, iy, p1 - p0 + 1, ih, FALSE, pressed == GUI_SB_THUMB);
	}
	if (flags & D_GOTFOCUS) /* inside the bar: see field_focus */
		focus_ring(b, x + 2, y + 2, w - 4, h - 4, 0);
}

static void m_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                        int flags, int pressed) {
	m_scrollbar_draw(b, x, y, w, h, vert, total, visible, offset, flags, pressed, TRUE);
}

/* List box: the field frame, white inside */
static void well(BITMAP *b, DIALOG *d) {
	field(b, d->x, d->y, d->w, d->h, dis(d));
	if (foc(d) && !dis(d))
		field_focus(b, d->x, d->y, d->w, d->h);
}

/* The bar inside a list's frame: its #808080 line against the rows; the
 * buttons' own lines meet the frame (AppFolder .be-mid .vsb) */
static void well_bar(BITMAP *b, DIALOG *d, int total, int visible, int offset) {
	m_scrollbar_draw(b, d->x + d->w - 2 - M.scroll_w, d->y + 2, M.scroll_w, d->h - 4, TRUE, total, visible,
	                 offset, d->flags & D_DISABLED, GUI_SB_NONE, FALSE);
}

/* Platinum disclosure triangle: dark outline, grey fill, white edge */
static void disclosure(BITMAP *b, int x, int y, int open, int disabled) {
	int line = disabled ? C_OFF : C_BLACK, fill = disabled ? C_FACE : HEX(0x9C9C9C);
	if (open) { /* pointing down, 11 x 6 */
		for (int i = 0; i < 6; i++)
			hline(b, x + i, y + 2 + i, x + 10 - i, i == 5 || i == 0 ? line : fill);
		for (int i = 0; i < 6; i++) {
			putpixel(b, x + i, y + 2 + i, line);
			putpixel(b, x + 10 - i, y + 2 + i, line);
		}
		hline(b, x + 2, y + 3, x + 8, C_WHITE);
	} else { /* pointing right, 6 x 11 */
		for (int i = 0; i < 6; i++)
			vline(b, x + 2 + i, y + i, y + 10 - i, i == 5 || i == 0 ? line : fill);
		for (int i = 0; i < 6; i++) {
			putpixel(b, x + 2 + i, y + i, line);
			putpixel(b, x + 2 + i, y + 10 - i, line);
		}
		vline(b, x + 3, y + 2, y + 8, C_WHITE);
	}
}

static void list_rows(BITMAP *b, DIALOG *d, const GUI_LIST *l, int tree) {
	int rh = M.row_h, right = d->x + d->w - 3 - (l->bar ? M.scroll_w : 0);
	well(b, d);
	CLIP c = clip_push(b, d->x + 2, d->y + 2, right, d->y + d->h - 3);
	for (int i = 0; i < l->rows && l->offset + i < l->size; i++) {
		int idx = l->offset + i, y = d->y + M.list_pad + i * rh, ty = y + (rh - th()) / 2;
		int x = d->x + 6, off = dis(d);
		BITMAP *icon = NULL;
		const char *s;
		if (tree) {
			GUI_ITEM *it = l->item(idx, NULL);
			s = it->text;
			int tx = d->x + M.list_pad + it->depth * M.tree_indent;
			if (it->flags & GUI_ITEM_PARENT)
				disclosure(b, tx + 3, y + (rh - 11) / 2, (it->flags & GUI_ITEM_EXPANDED) != 0, off);
			x = tx + M.tree_indent + 2;
			icon = it->icon;
			off |= (it->flags & GUI_ITEM_DISABLED) != 0;
		} else
			s = l->text(idx, NULL);
		int cur = idx == l->current, on = l->sel ? l->sel[idx] : cur;
		if (icon && icon->h <= rh + 2 && icon->w <= 20) { /* a small icon before the name */
			int iy = y + (rh - icon->h) / 2;
			gui_draw_alpha(b, icon, x, iy);
			if (on && !dis(d))
				icon_tint(b, icon, x, iy, C_BLACK, 110);
			x += icon->w + 4;
		}
		/* Mac OS 9: lists light the whole row; Finder list views the name */
		int x1 = tree ? x - 2 : d->x + 2, x2 = tree ? MIN(right, x + gui_strlen(s) + 2) : right;
		if (on && !dis(d))
			rectfill(b, x1, y, x2, y + rh - 1, C_HILITE);
		mtext_fit(b, GUI_FONT_CONTROL, s, x, ty, right - x - 2, off ? C_OFF : C_BLACK);
	}
	clip_pop(b, c);
	if (l->bar)
		well_bar(b, d, l->size, l->rows, l->offset);
}

static void m_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, FALSE); }
static void m_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, TRUE); }

/* Finder icon view: white, icons centred over Geneva labels; selected =
 * darkened icon and a black label with white text */
static void m_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int cw = M.icon_cell_w, ch = M.icon_cell_h;
	const GUI_FONT *sf = &gui_theme_mac9.fonts[GUI_FONT_SMALL];
	int h = gui_font_height(sf);
	int cols = MAX(1, (d->w - 2 * M.list_pad - M.scroll_w) / cw);
	int rows = l->rows, total_rows = (l->size + cols - 1) / cols;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, C_WHITE);
	CLIP c = clip_push(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1);
	for (int r = 0; r < rows + 1; r++)
		for (int kk = 0; kk < cols; kk++) {
			int i = (l->offset + r) * cols + kk;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = d->x + M.list_pad + kk * cw, y = d->y + M.list_pad + r * ch;
			int on = l->sel ? l->sel[i] : (i == l->current), off = dis(d) || (it->flags & GUI_ITEM_DISABLED);
			if (it->icon) {
				int ix = x + (cw - it->icon->w) / 2, iy = y + 6;
				gui_draw_alpha(b, it->icon, ix, iy);
				if (off)
					icon_tint(b, it->icon, ix, iy, C_WHITE, 128);
				else if (on)
					icon_tint(b, it->icon, ix, iy, C_BLACK, 110);
			}
			int tw = MIN(gui_font_width(sf, it->text), cw - 4), tx = x + (cw - tw) / 2, ty = y + 6 + 32 + 3;
			if (on && !off)
				rectfill(b, tx - 2, ty, tx + tw + 1, ty + h - 3, C_BLACK);
			CLIP c2 = clip_push(b, tx - 2, ty, tx + tw + 1, ty + h - 1);
			gui_theme_text_fit(b, GUI_FONT_SMALL, it->text, tx, ty - 1, cw - 4, off ? C_OFF : on ? C_WHITE : C_BLACK);
			clip_pop(b, c2);
			if (i == l->current && foc(d))
				gui_dotted_rect(b, tx - 3, ty - 1, tx + tw + 2, ty + h - 2, C_BLACK, C_WHITE);
		}
	clip_pop(b, c);
	if (total_rows > rows)
		m_scrollbar_draw(b, d->x + d->w - M.scroll_w, d->y, M.scroll_w, d->h, TRUE, total_rows, rows, l->offset,
		                 d->flags & D_DISABLED, GUI_SB_NONE, FALSE);
}

static void m_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int bar = lines > rows ? M.scroll_w - 1 : 0;
	well(b, d);
	CLIP c = clip_push(b, d->x + 2, d->y + 2, d->x + d->w - 3 - (bar ? M.scroll_w : 0), d->y + d->h - 3);
	gui_wrap_text_ex(b, GUI_FONT_CONTROL, d->dp, d->x + 1, d->y, d->w - bar - 2, d->h, offset,
	                 dis(d) ? C_OFF : C_BLACK, !sel(d), TRUE, M.row_h);
	clip_pop(b, c);
	if (bar)
		well_bar(b, d, lines, rows, offset);
}

/* ── ranges ───────────────────────────────────────────────────────────── */

/* PlatinumVolumeSlider: track 6 px, 8 ticks 3 px long 5 px off the track,
 * the knob with its pointer at the ticks */
static void m_slider(BITMAP *b, DIALOG *d, int pos, int hh, int vert) {
	BITMAP *han = d->dp;
	int st = dis(d) ? ST_DISABLED : (d->flags & D_PRESSED) ? ST_PRESSED : ST_NORMAL;
	int line = st == ST_DISABLED ? C_OFF : C_BOXLINE;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, C_FACE); /* the knob moves: clear its trail */
	if (vert) {
		/* as RetroMac: ticks and pointer on the left */
		int tx = d->x + d->w / 2 + 1, ky = d->y + d->h - hh - pos;
		slider_track(b, tx, d->y + hh / 2 - 2, 6, d->h - hh + 4, -1, dis(d));
		for (int i = 0; i <= 7; i++) {
			int y = d->y + hh / 2 + (d->h - hh) * i / 7;
			hline(b, tx - 5, y, tx - 3, st == ST_DISABLED ? C_OFF : C_BLACK);
		}
		if (han)
			draw_sprite(b, han, d->x + (d->w - han->w) / 2, ky);
		else {
			int kx = tx + 3 - 7;
			knob(b, kx, ky, 14, hh, st);
			for (int i = 0; i < 3; i++) /* pointer: (minX, minY+2) (minX-3, midY) (minX, maxY-2) */
				vline(b, kx - 1 - i, ky + 2 + i, ky + hh - 3 - i, line);
		}
	} else {
		/* turned: ticks below, the pointer down */
		int ty = d->y + 5, kx = d->x + pos;
		slider_track(b, d->x + hh / 2 - 2, ty, d->w - hh + 4, 6, -1, dis(d));
		if (d->h >= 20)
			for (int i = 0; i <= 7; i++) {
				int x = d->x + hh / 2 + (d->w - hh - 1) * i / 7;
				vline(b, x, ty + 6 + 5, ty + 6 + 7, st == ST_DISABLED ? C_OFF : C_BLACK);
			}
		if (han)
			draw_sprite(b, han, kx, d->y + (d->h - han->h) / 2);
		else {
			int ky = ty + 3 - 7;
			knob(b, kx, ky, hh, 14, st);
			for (int i = 0; i < 3; i++)
				hline(b, kx + 2 + i, ky + 14 + i, kx + hh - 3 - i, line);
		}
	}
	if (foc(d) && !dis(d)) {
		if (vert)
			focus_ring(b, d->x + d->w / 2 + 1, d->y + hh / 2 - 2, 6, d->h - hh + 4, 0);
		else
			focus_ring(b, d->x + hh / 2 - 2, d->y + 5, d->w - hh + 4, 6, 0);
	}
}

/* Progress bar: dark line, light trough, the blue-violet Platinum fill;
 * indeterminate = the barber pole */
static int prog_shade(int j, int n, int lit) {
	/* across the bar: a light band near the top, darker at the bottom */
	static const int ramp[6] = {0xCCCCFF, 0x9999FF, 0x8080EE, 0x6666CC, 0x5555BB, 0x333399};
	static const int pale[6] = {0xFFFFFF, 0xEEEEFF, 0xDDDDFF, 0xCCCCFF, 0xBBBBEE, 0x9999DD};
	const int *p = lit ? ramp : pale;
	int t = n > 1 ? j * 5 * 256 / (n - 1) : 0, i = MIN(4, t / 256);
	return gui_mix(HEX(p[i]), HEX(p[i + 1]), t - i * 256);
}

static void m_progress(BITMAP *b, DIALOG *d) {
	int x = d->x, y = d->y, w = d->w, h = d->h;
	rect(b, x, y, x + w - 1, y + h - 1, dis(d) ? C_OFF : HEX(0x555555));
	int ix = x + 1, iy = y + 1, iw = w - 2, ih = h - 2;
	gui_vgradient(b, ix, iy, ix + iw - 1, iy + ih - 1, HEX(0xBBBBBB), HEX(0xF4F4F4));
	hline(b, ix, iy, ix + iw - 1, HEX(0x999999));
	if (d->d2 < 0) {
		int phase = (gui_time_ms / 50) % 16;
		for (int j = 0; j < ih; j++)
			for (int i = 0; i < iw; i++) {
				int band = ((i + j + 16 - phase) / 8) & 1;
				putpixel(b, ix + i, iy + j, prog_shade(j, ih, band));
			}
		return;
	}
	int v = CLAMP(0, d->d2, MAX(1, d->d1)), fw = iw * v / MAX(1, d->d1);
	for (int j = 0; j < ih; j++)
		hline(b, ix, iy + j, ix + fw - 1, dis(d) ? gui_mix(prog_shade(j, ih, 1), C_FACE, 160) : prog_shade(j, ih, 1));
	if (fw > 0 && fw < iw)
		vline(b, ix + fw, iy, iy + ih - 1, HEX(0x333366));
	if (d->dp) {
		int tw = gui_strlen(d->dp);
		mtext(b, d->dp, x + (w - tw) / 2, y + (h - th()) / 2, C_BLACK, FALSE);
	}
}

/* Platinum tabs: rounded tops in a dark line on a raised pane; the front
 * tab is the pane's colour and opens into it */
static void m_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	int x, y, w, h, top = d->y + M.tab_h - 1, y2 = d->y + d->h - 1;
	int line = HEX(0x555555);
	rectfill(b, d->x, top, d->x + d->w - 1, y2, C_FACE);
	rect(b, d->x, top, d->x + d->w - 1, y2, line);
	gui_bevel(b, d->x + 1, top + 1, d->w - 2, y2 - top - 1, C_WHITE, HEX(0x999999));
	int fx1 = 0, fx2 = -1;
	for (int i = 0; names && names[i]; i++) {
		if (!gui_tab_rect(d, i, &x, &y, &w, &h))
			break;
		int front = i == d->d1, off = ((d->d2 >> i) & 1) || dis(d);
		int tx = x + 4, tw = w - 1, ty = front ? y : y + 2;
		int bot = top;
		/* body: outline, then a gradient face (behind: darker) */
		for (int j = 0; ty + j <= bot; j++) {
			int in = rr_inset(4, j);
			int yy = ty + j;
			if (j == 0)
				hline(b, tx + in, yy, tx + tw - 1 - in, line);
			else {
				int face = front ? gui_mix(HEX(0xEEEEEE), C_FACE, MIN(256, j * 40))
				                 : gui_mix(HEX(0xD4D4D4), HEX(0xB8B8B8), MIN(256, j * 256 / MAX(1, bot - ty)));
				hline(b, tx + in, yy, tx + tw - 1 - in, face);
				putpixel(b, tx + in, yy, line);
				putpixel(b, tx + tw - 1 - in, yy, line);
				if (j > 1 || in == 0) {
					putpixel(b, tx + in + 1, yy, C_WHITE);
					putpixel(b, tx + tw - 2 - in, yy, HEX(0x999999));
				}
			}
		}
		hline(b, tx + rr_inset(4, 1) + 1, ty + 1, tx + tw - 2 - rr_inset(4, 1), C_WHITE);
		if (front) {
			fx1 = tx + 1;
			fx2 = tx + tw - 2;
		}
		const GUI_FONT *old = gui_set_current_font(&gui_theme_mac9.fonts[GUI_FONT_CONTROL]);
		int lx = tx + tw / 2, ly = ty + (top - ty - th()) / 2 + 1;
		mtext(b, names[i], lx, ly, off ? C_OFF : C_BLACK, TRUE);
		if (front && foc(d)) {
			int lw = gui_strlen(names[i]);
			hline(b, lx - lw / 2, ly + th() - 3, lx - lw / 2 + lw - 1, C_FOCUS);
			hline(b, lx - lw / 2, ly + th() - 2, lx - lw / 2 + lw - 1, C_FOCUS);
		}
		gui_set_current_font(old);
	}
	if (fx2 >= fx1) { /* the front tab opens into the pane */
		hline(b, fx1, top, fx2, C_FACE);
		putpixel(b, fx1, top, C_WHITE);
		hline(b, fx1, top + 1, fx2, C_FACE);
	}
}

/* ── images, feedback ─────────────────────────────────────────────────── */

/* Desktop icon: the label on the #CFCFE1 band (theme.json desktopLabel);
 * selected = darkened icon, black label, white text */
static void m_desktop_icon(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int on = sel(d), iy = d->y;
	const GUI_FONT *sf = &gui_theme_mac9.fonts[GUI_FONT_SMALL];
	if (icon) {
		int ix = d->x + (d->w - icon->w) / 2;
		gui_draw_alpha(b, icon, ix, iy);
		if (on)
			icon_tint(b, icon, ix, iy, C_BLACK, 110);
		iy += icon->h + 2;
	}
	if (d->dp2) {
		int tw = MIN(gui_font_width(sf, d->dp2), d->w - 4), tx = d->x + (d->w - tw) / 2;
		int lh = gui_font_height(sf) - 3;
		rectfill(b, tx - 2, iy, tx + tw + 1, iy + lh - 1, on ? C_BLACK : C_LABEL);
		CLIP c = clip_push(b, tx - 2, iy, tx + tw + 1, iy + lh - 1);
		gui_theme_text_fit(b, GUI_FONT_SMALL, d->dp2, tx, iy - 1, d->w - 4, on ? C_WHITE : C_BLACK);
		clip_pop(b, c);
	}
}

/* Help balloon: white, rounded, black line, a 1 px shadow and a tail at
 * the bottom left */
static void m_tooltip(BITMAP *b, DIALOG *d) {
	int tail = 6, x = d->x, y = d->y, w = d->w - 1, h = d->h - 1 - tail;
	rr_fill(b, x + 1, y + 1, w, h, 7, HEX(0x777777));
	rr_fill(b, x, y, w, h, 7, C_BLACK);
	rr_fill(b, x + 1, y + 1, w - 2, h - 2, 6, C_WHITE);
	/* the tail: down-left from the bottom edge, each row 1 px left and shorter */
	int tx = x + 14, yb = y + h - 1;
	for (int j = 0; j <= tail; j++) {
		int x1 = tx - j, x2 = tx + 7 - 2 * j;
		if (x2 < x1)
			x2 = x1;
		hline(b, x1, yb + j, x2, C_BLACK);
		if (x2 - 1 >= x1 + 1)
			hline(b, x1 + 1, yb + j, x2 - 1, C_WHITE);
		if (j > 0)
			putpixel(b, x2 + 1, yb + j, HEX(0x777777));
	}
	if (d->dp) {
		CLIP c = clip_push(b, x + 1, y + 1, x + w - 2, y + h - 2);
		gui_wrap_text(b, GUI_FONT_SMALL, d->dp, x + 2, y - 3, w - 4, h + 12, 0, C_BLACK, TRUE, TRUE);
		clip_pop(b, c);
	}
}

static void m_alert_icon(BITMAP *b, int kind, int x, int y) {
	BITMAP *icon = kind == GUI_ALERT_STOP ? k.alert[2] : kind == GUI_ALERT_CAUTION ? k.alert[1] : k.alert[0];
	if (icon)
		gui_draw_alpha(b, icon, x, y);
	else
		rect(b, x, y, x + 31, y + 31, C_BLACK);
}

/* Resources/Cursors/AppleSystem9 at 1x: '#' black, '.' white */
static const char *const cur_arrow[] = {
	"..",         ".#.",        ".##.",       ".###.",      ".####.",     ".#####.",
	".######.",   ".#######.",  ".########.", ".#####...",  ".##.##.",    ".#. .##.",
	"..  .##.",   "     .##.",  "     .##.",  "      ...",  NULL};
static const char *const cur_wait[] = {
	"     #####",      "   ##.....##",    "  #.........#",   " ###.......###",  " ####.....####",
	"######...######", "#######.#######", "###############", "#######.#######", "######...######",
	" ####.....####",  " ###.......###",  "  #.........#",   "   ##.....##",    "     #####",
	NULL};
static const char *const cur_ibeam[] = {"##   ##", "  # #", "   #", "   #", "   #", "   #", "   #", "   #",
                                        "   #",     "   #",   "   #", "   #", "   #", "   #", "  # #", "##   ##",
                                        NULL};

static void m_cursor(BITMAP *b, int kind, int x, int y) {
	int cols[2] = {C_BLACK, C_WHITE};
	/* manifest.json hotspots: arrow (1,1), wait (8,8), ibeam (0,7) - at 2x; halved */
	if (kind == GUI_CURSOR_BUSY)
		art(b, cur_wait, x - 7, y - 7, "#.", cols);
	else if (kind == GUI_CURSOR_IBEAM)
		art(b, cur_ibeam, x - 3, y - 7, "#.", cols);
	else
		art(b, cur_arrow, x, y, "#.", cols);
}

GUI_THEME gui_theme_mac9 = {
	.name = "mac9",
	.title = "Mac OS 9 Platinum",
	.load = mac9_load,
	.unload = mac9_unload,
	.clear = m_clear,
	.desktop = m_desktop,
	.box = m_box,
	.shadow_box = m_shadow_box,
	.panel = m_panel,
	.groupbox = m_groupbox,
	.separator = m_separator,
	.window = m_window,
	.window_part = m_window_part,
	.dialog_frame = m_dialog_frame,
	.statusbar = m_statusbar,
	.menu_bar = m_menu_bar,
	.menu_popup = m_menu_popup,
	.menu_item = m_menu_item,
	.button = m_button,
	.toggle = m_toggle,
	.icon = m_icon,
	.icon_button = m_icon_button,
	.bevel_button = m_bevel_button,
	.switch_ = m_switch,
	.check = m_check,
	.radio = m_radio,
	.popup = m_popup,
	.stepper = m_stepper,
	.text = m_text,
	.edit = m_edit,
	.textbox = m_textbox,
	.list = m_list,
	.icon_list = m_icon_list,
	.tree = m_tree,
	.slider = m_slider,
	.scrollbar = m_scrollbar,
	.progress = m_progress,
	.tabs = m_tabs,
	.desktop_icon = m_desktop_icon,
	.tooltip = m_tooltip,
	.alert_icon = m_alert_icon,
	.cursor = m_cursor,
};
