/*
 * al_gui_theme_mac6.c - the "mac6" theme: Macintosh System 6, one bit deep
 * (Mac Plus / SE), with the artwork of ui_mac6.h (shared with demos/demo9.c).
 *
 * Black and white only. "Grey" is QuickDraw's 50% pattern, aligned to the
 * screen: disabled text is drawn black and then has every other pixel
 * cleared (grayishTextOr), disabled lines become dotted.
 *
 * Where each look comes from:
 *   [RM]   ported from RetroMac (_projects/RetroMac): Sources/Desktop/
 *          System6Chrome.swift + ChromeStyle.system6() (the window), the
 *          system.css blocks of Resources/Widgets/AppFolder + Notepad
 *          (zoom box, pressed close box, scroll bars, window shadow), and
 *          Sources/Crashes/CrashDialogRenderer.macAlert (the alert layout).
 *          Artwork: the MacOS6-Classic theme's icons and desktop patterns and
 *          Resources/Cursors/AppleSystem6.
 *   [HIG]  built from the classic Macintosh Human Interface Guidelines /
 *          Inside Macintosh where RetroMac has no spec: the menu bar, menus,
 *          controls, dialogs, lists, and the widgets System 6 never had
 *          (slider, tabs, switch, stepper, bevel buttons, tree, tooltips),
 *          drawn in the same 1-bit vocabulary.
 *
 * Keyboard focus: System 6 had none. It is shown as a dotted (50% grey)
 * rectangle around the label, the way System 7 keyboard navigation
 * utilities drew it.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_mac6.h"
#include "mac_font_chicago12.h"
#include "mac_font_geneva12.h"
#include "mac_font_courier12.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);
/* the alert's buttons (al_gui.c MAKE_PROC): told apart for RetroMac's radius */
int _gui_button_proc(int msg, DIALOG *d, int c);

static int ugetat(const char *s, int i) { return ugetc(s + uoffset(s, i)); }

#define M (gui_theme_mac6.m)

/* ── [RM] window chrome (System6Chrome.swift, ChromeStyle.system6) ── */
#define TITLE_H 20   /* titleHeight: 20 */
#define BOX 15       /* boxSize: 15 (close / zoom box side) */
#define BOX_INSET 8  /* buttonInset: 8 (box to window edge) */
#define BOX_Y 2      /* (titleHeight - boxSize) / 2 = 2.5, on the stripe rows */
#define STRIPE_X 3   /* stripes inset 3 px from the sides ... */
#define STRIPE_Y0 2  /* ... rows bar.minY + 3 .. maxY - 3 step 2 (rows 2..16 top-down) */
#define STRIPE_Y1 16
#define PLAQUE_PAD 8 /* white title plaque: title width + 16 */
#define WIN_SHADOW 2 /* Notepad #win: box-shadow 2px 2px */
/* ── [RM] alerts (CrashDialogRenderer.macAlert) ── */
#define ALERT_PAD 13
#define ALERT_ICON 32
#define ALERT_BTN_W 72
#define ALERT_BTN_H 20
#define ALERT_BTN_R 5 /* roundedRect xRadius 5 */
#define ALERT_GAP 10  /* bx += buttonW + 10 */
/* ── [HIG] ── */
#define BAR_H 20      /* menu bar: 19 px + the black line under it */
#define ITEM_H 16     /* Chicago 12 menu items */
#define MARK_W 14     /* check-mark column of a menu */
#define BTN_R 8       /* push button: FrameRoundRect(r, 16, 16) */
#define RING 3        /* default button: PenSize(3, 3) ... */
#define RING_OUT 4    /* ... InsetRect(r, -4, -4): 1 px gap */
#define CHECK 12      /* check box / radio button */
#define SB 16         /* scroll bar width, arrow and thumb size */
#define INFO_H 20     /* Finder window header (dp2) */

static int ink(void) { return makecol(0, 0, 0); }
static int paper(void) { return makecol(255, 255, 255); }
static int disabled(const DIALOG *d) { return (d->flags & D_DISABLED) != 0; }
static int focused(const DIALOG *d) { return (d->flags & D_GOTFOCUS) != 0; }
static int selected(const DIALOG *d) { return (d->flags & D_SELECTED) != 0; }

typedef struct { int l, t, r, b; } CLIP;
static CLIP clip_push(BITMAP *b, int x1, int y1, int x2, int y2) {
	CLIP c;
	get_clip_rect(b, &c.l, &c.t, &c.r, &c.b);
	add_clip_rect(b, x1, y1, x2, y2);
	return c;
}
static void clip_pop(BITMAP *b, CLIP c) { set_clip_rect(b, c.l, c.t, c.r, c.b); }

/* ── 1-bit helpers ───────────────────────────────────────────────────── */

/* QuickDraw grey: pixels of colour `from` on the odd squares of the screen's
 * checkerboard become `to` (grayishTextOr for text, dotted for lines). */
static void dim(BITMAP *b, int x1, int y1, int x2, int y2, int from, int to) {
	int cl, ct, cr, cb;
	get_clip_rect(b, &cl, &ct, &cr, &cb);
	x1 = MAX(x1, cl), y1 = MAX(y1, ct), x2 = MIN(x2, cr), y2 = MIN(y2, cb);
	for (int y = y1; y <= y2; y++)
		for (int x = x1 + ((x1 + y + 1) & 1); x <= x2; x += 2)
			if (getpixel(b, x, y) == from)
				putpixel(b, x, y, to);
}

static void gray(BITMAP *b, int x1, int y1, int x2, int y2) { gui_checker(b, x1, y1, x2, y2, ink(), paper()); }

static void dotted_hline(BITMAP *b, int x1, int x2, int y) {
	for (int x = x1; x <= x2; x++)
		putpixel(b, x, y, ((x + y) & 1) ? paper() : ink());
}

static void dotted_rect(BITMAP *b, int x1, int y1, int x2, int y2) { gui_dotted_rect(b, x1, y1, x2, y2, ink(), paper()); }

/* Text art: '#' ink, '.' paper, anything else transparent; swap inverts. */
static void art(BITMAP *b, const char *const *rows, int x, int y, int swap) {
	int k = swap ? paper() : ink(), p = swap ? ink() : paper();
	for (int j = 0; rows[j]; j++)
		for (int i = 0; rows[j][i]; i++)
			if (rows[j][i] == '#')
				putpixel(b, x + i, y + j, k);
			else if (rows[j][i] == '.')
				putpixel(b, x + i, y + j, p);
}

/* The same with the rows transformed: 0 as is, 1 flipped vertically,
 * 2 transposed (rows become columns), 3 transposed and flipped. */
static void art_dir(BITMAP *b, const char *const *rows, int x, int y, int dir, int col) {
	int n = 0, w = (int)strlen(rows[0]);
	while (rows[n])
		n++;
	for (int j = 0; j < n; j++)
		for (int i = 0; i < w; i++) {
			if (rows[j][i] != '#')
				continue;
			int jj = (dir & 1) ? n - 1 - j : j;
			if (dir & 2)
				putpixel(b, x + jj, y + i, col);
			else
				putpixel(b, x + i, y + jj, col);
		}
}

enum { ICON_NORMAL, ICON_INVERT, ICON_DIM };

/* Any 32-bit alpha icon drawn one bit deep: alpha >= 128 is the mask,
 * luminance < 128 black. ICON_INVERT is the Finder's selected icon. */
static void mono_icon(BITMAP *b, BITMAP *icon, int x, int y, int mode) {
	if (!icon)
		return;
	if (bitmap_color_depth(icon) != 32) {
		masked_blit(icon, b, 0, 0, x, y, icon->w, icon->h);
		return;
	}
	int k = ink(), p = paper();
	for (int j = 0; j < icon->h; j++)
		for (int i = 0; i < icon->w; i++) {
			int c = getpixel(icon, i, j);
			if (geta32(c) < 128)
				continue;
			int black = (getr32(c) * 299 + getg32(c) * 587 + getb32(c) * 114) / 1000 < 128;
			if (mode == ICON_INVERT)
				black = !black;
			else if (mode == ICON_DIM && black && ((x + i + y + j) & 1))
				black = 0;
			putpixel(b, x + i, y + j, black ? k : p);
		}
}

/* ── text: Mac menus and buttons have no '&' underlines ──────────────── */

static const GUI_FONT *F(int role) { return &gui_theme_mac6.fonts[role]; }

static const char *plain(const char *s, char *buf, int size) {
	int n = 0;
	if (!s)
		s = "";
	for (; *s && n < size - 1; s++) {
		if (*s == '&') {
			if (s[1] != '&')
				continue;
			s++;
		}
		buf[n++] = *s;
	}
	buf[n] = 0;
	return buf;
}

static int text_w(const GUI_FONT *f, const char *s) {
	char buf[256];
	return gui_font_width(f, plain(s, buf, sizeof(buf)));
}

/* Text in ink (paper when inverted); dimmed with the grey pattern. */
static int text(BITMAP *b, const GUI_FONT *f, const char *s, int x, int y, int inv, int dimmed) {
	char buf[256];
	plain(s, buf, sizeof(buf));
	int w = gui_font_text(b, f, buf, x, y, inv ? paper() : ink());
	if (dimmed)
		dim(b, x, y + f->y_offset, x + w - 1, y + f->y_offset + gui_font_height(f) - 1, inv ? paper() : ink(),
		    inv ? ink() : paper());
	return w;
}

static int text_centre(BITMAP *b, const GUI_FONT *f, const char *s, int cx, int y, int inv, int dimmed) {
	return text(b, f, s, cx - text_w(f, s) / 2, y, inv, dimmed);
}

/* Text clipped with "..." to w. */
static void text_fit(BITMAP *b, const GUI_FONT *f, const char *s, int x, int y, int w, int inv, int dimmed) {
	char buf[256], out[256];
	plain(s, buf, sizeof(buf));
	if (gui_font_width(f, buf) <= w) {
		text(b, f, buf, x, y, inv, dimmed);
		return;
	}
	for (int len = ustrlen(buf); len > 0; len--) {
		ustrzcpy(out, (int)sizeof(out) - 4, buf);
		usetat(out, len, 0);
		strcat(out, "...");
		if (gui_font_width(f, out) <= w) {
			text(b, f, out, x, y, inv, dimmed);
			return;
		}
	}
}

static int th(const GUI_FONT *f) { return gui_font_height(f); }

/* Dotted focus rectangle around a label at (x, y). */
static void focus_label(BITMAP *b, const GUI_FONT *f, const char *s, int x, int y) {
	dotted_rect(b, x - 2, y, x + text_w(f, s) + 1, y + th(f) - 1);
}

/* ── load ─────────────────────────────────────────────────────────────── */

static BITMAP *cur_arrow, *cur_ibeam, *cur_wait, *apple_logo, *alert_art[3];

static void mac6_load(GUI_THEME *t) {
	if (!t->loaded) {
		cur_arrow = ui_image_load(&mac6_cur_arrow);
		cur_ibeam = ui_image_load(&mac6_cur_ibeam);
		cur_wait = ui_image_load(&mac6_cur_wait);
		apple_logo = mac6_icon_load(MAC6_IC_APPLE);
		alert_art[0] = mac6_icon_load(MAC6_IC_NOTE);
		alert_art[1] = mac6_icon_load(MAC6_IC_CAUTION);
		alert_art[2] = mac6_icon_load(MAC6_IC_STOP);
	}
	/* Chicago: menus, titles, controls; Geneva: labels and small text;
	 * Courier: mono (the System 6 bitmap faces, assets/mac) */
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = &chicago12_font;
		t->fonts[i].aa = NULL;
		t->fonts[i].y_offset = 0;
	}
	t->fonts[GUI_FONT_SMALL].font = &geneva12_font;
	t->fonts[GUI_FONT_MONO].font = &courier12_font;

	int k = ink(), p = paper();
	t->c.fg = k;
	t->c.bg = p;
	t->c.mg = k; /* no grey on a 1-bit screen */
	t->c.text = k;
	t->c.text_disabled = k;
	t->c.face = p;
	t->c.light = p;
	t->c.shadow = k;
	t->c.dark = k;
	t->c.field = p;
	t->c.field_text = k;
	t->c.select = k;
	t->c.select_text = p;
	t->c.desktop = k;
	t->c.window = p;
	t->c.title = p;
	t->c.title_text = k;
	t->c.accent = k;

	int h = text_height(&chicago12_font); /* 15 */
	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = 1;
	/* [HIG] menu bar 20 px (19 + line), Chicago items 16 px, separators a
	 * full item (a dotted line); titles 8 px either side of the text */
	m->menu_bar_h = BAR_H;
	m->menu_item_h = ITEM_H;
	m->menu_sep_h = ITEM_H;
	m->menu_bar_pad = 16;
	m->menu_pad = MARK_W + 12; /* mark column + right margin */
	m->menu_child_w = 14;      /* submenu triangle */
	m->menu_frame = 1;         /* 1 px frame ... */
	m->menu_frame_extra = 1;   /* ... and a 1 px shadow */
	m->menu_bar_x0 = 10;       /* the Apple menu starts 10 px in */
	m->menu_drop_dx = 0;       /* pull-downs line up with the title highlight */
	m->menu_drop_dy = -1;      /* and share the bar's bottom line */
	m->menu_sub_dx = 4;
	m->menu_sub_dy = -1;
	/* [HIG] 20 px push buttons; edit text: a 16 px line framed 3 px out */
	m->button_h = 20;
	m->button_pad = 14;
	m->check_h = 16;
	m->edit_h = 22;
	m->edit_pad = 4;
	m->textbox_pad = 4;
	m->row_h = 16;
	m->list_pad = 1;
	/* [RM] 16 px scroll bars: 1 px framed arrows, 4x4 checker track, white
	 * thumb (system.css .sb-*); the bar shares the list's frame */
	m->scroll_w = SB;
	m->scroll_arrow = SB;
	m->scroll_min_thumb = SB;
	m->scroll_inset = 0;
	m->icon_cell_w = 80; /* Finder icon view grid (Geneva 12 names) */
	m->icon_cell_h = 32 + h + 10;
	m->tree_indent = 16;
	m->slider_handle = 11;
	m->slider_h = 16;
	m->progress_h = 12; /* the Finder's copy thermometer */
	m->stepper_w = 13;  /* "little arrows" */
	m->popup_h = 20;
	m->title_h = TITLE_H;
	m->frame = 1; /* 1 px frame (windowFrame) + WIN_SHADOW outside */
	m->statusbar_h = h + 3;
	m->tab_h = 22;
	m->tab_pad = 10;
	m->tab_overlap = 0;
	m->groupbox_top = h;
	/* [RM] alert: 13 px padding, 32 px icon, 72x20 buttons 10 px apart */
	m->alert_style = GUI_ALERT_STYLE_ICON;
	m->alert_pad = ALERT_PAD;
	m->alert_icon = ALERT_ICON;
	m->alert_button_w = ALERT_BTN_W;
	m->alert_button_h = ALERT_BTN_H;
	m->alert_button_order = 0; /* Mac: the default button right-most */
	m->spacing = ALERT_GAP;
	m->margin = 10;
}

static void mac6_unload(GUI_THEME *t) {
	BITMAP **all[] = {&cur_arrow, &cur_ibeam, &cur_wait, &apple_logo, &alert_art[0], &alert_art[1], &alert_art[2]};
	for (int i = 0; i < (int)(sizeof(all) / sizeof(all[0])); i++)
		if (*all[i]) {
			destroy_bitmap(*all[i]);
			*all[i] = NULL;
		}
}

/* ── surfaces ─────────────────────────────────────────────────────────── */

static void m6_clear(BITMAP *b, DIALOG *d) { clear_to_color(b, paper()); }

/* [HIG] The rounded corners of the Mac's black screen border (radius 5). */
static const char *const corner_art[] = {"#####", "###", "##", "#", "#", NULL};

static void screen_corners(BITMAP *b, int x, int y, int w, int h, int top, int bottom) {
	for (int j = 0; corner_art[j]; j++) {
		int n = (int)strlen(corner_art[j]);
		if (top) {
			hline(b, x, y + j, x + n - 1, ink());
			hline(b, x + w - n, y + j, x + w - 1, ink());
		}
		if (bottom) {
			hline(b, x, y + h - 1 - j, x + n - 1, ink());
			hline(b, x + w - n, y + h - 1 - j, x + w - 1, ink());
		}
	}
}

/* Desktop: the Mac Plus 50% grey; patterns tiled from the screen origin
 * (RetroMac's patterns via ui_mac6.h). A desktop that fills the screen gets
 * the rounded screen corners. */
static void m6_desktop(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	switch (img ? d->d1 : GUI_DESKTOP_THEME) {
		case GUI_DESKTOP_PATTERN:
		case GUI_DESKTOP_TILE:
			drawing_mode(DRAW_MODE_COPY_PATTERN, img, 0, 0);
			rectfill(b, d->x, d->y, x2, y2, 0);
			solid_mode();
			break;
		case GUI_DESKTOP_PICTURE:
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
			break;
		case GUI_DESKTOP_SOLID: rectfill(b, d->x, d->y, x2, y2, paper()); break;
		default: gray(b, d->x, d->y, x2, y2);
	}
	if (d->x <= 0 && d->y <= 0 && x2 >= b->w - 1 && y2 >= b->h - 1)
		screen_corners(b, 0, 0, b->w, b->h, TRUE, TRUE);
}

static void frame_box(BITMAP *b, int x, int y, int w, int h) {
	rectfill(b, x + 1, y + 1, x + w - 2, y + h - 2, paper());
	rect(b, x, y, x + w - 1, y + h - 1, ink());
}

/* 1 px frame with an s px drop shadow, all inside (x, y, w, h). */
static void shadow_frame(BITMAP *b, int x, int y, int w, int h, int s) {
	frame_box(b, x, y, w - s, h - s);
	rectfill(b, x + w - s, y + s, x + w - 1, y + h - 1, ink());
	rectfill(b, x + s, y + h - s, x + w - 1, y + h - 1, ink());
}

static void m6_box(BITMAP *b, DIALOG *d) { frame_box(b, d->x, d->y, d->w, d->h); }

/* [HIG] altDBoxProc: a plain box with a 2 px shadow */
static void m6_shadow_box(BITMAP *b, DIALOG *d) { shadow_frame(b, d->x, d->y, d->w, d->h, 2); }

static void m6_panel(BITMAP *b, DIALOG *d) {
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	switch (d->d1) {
		case GUI_PANEL_RAISED: shadow_frame(b, d->x, d->y, d->w, d->h, 1); break;
		case GUI_PANEL_INSET: /* a frame with a second line top and left */
			frame_box(b, d->x, d->y, d->w, d->h);
			hline(b, d->x + 1, d->y + 1, x2 - 1, ink());
			vline(b, d->x + 1, d->y + 1, y2 - 1, ink());
			break;
		case GUI_PANEL_INVERTED: rectfill(b, d->x, d->y, x2, y2, ink()); break;
		default: rectfill(b, d->x, d->y, x2, y2, paper());
	}
}

/* [HIG] Group box: a 1 px frame, the caption on a white plaque in the top
 * line (Control Panel style); disabled = dotted. */
static void m6_groupbox(BITMAP *b, DIALOG *d) {
	const GUI_FONT *f = gui_current_font();
	int top = d->y + th(f) / 2, x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	rect(b, d->x, top, x2, y2, ink());
	if (disabled(d))
		dim(b, d->x, top, x2, y2, ink(), paper());
	if (d->dp && ugetc(d->dp)) {
		int w = text_w(f, d->dp);
		rectfill(b, d->x + 6, d->y, d->x + 13 + w, d->y + th(f) - 1, paper());
		text(b, f, d->dp, d->x + 10, d->y, FALSE, disabled(d));
	}
}

/* [HIG] separators are the grey (dotted) line of the menus */
static void m6_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h)
		dotted_hline(b, d->x, d->x + d->w - 1, d->y + d->h / 2);
	else
		for (int y = d->y; y < d->y + d->h; y++)
			putpixel(b, d->x + d->w / 2, y, ((d->x + d->w / 2 + y) & 1) ? paper() : ink());
}

/* ── scroll bars ([RM] system.css .vsb/.sb-*) ────────────────────────── */

/* The System 6 scroll arrow: a hollow arrow, filled while pressed. */
static const char *const arrow_outline[] = {
	"     #     ", "    #.#    ", "   #...#   ", "  #.....#  ", " #.......# ", "####...####",
	"   #...#   ", "   #...#   ", "   #...#   ", "   #####   ", NULL};

static void sb_arrow(BITMAP *b, int x, int y, int dir, int on) {
	/* dir: 0 up, 1 down, 2 left, 3 right; (x, y) = the SB x SB button */
	static const int tf[4] = {0, 1, 2, 3};
	int ox = (dir < 2) ? x + 2 : x + 3, oy = (dir < 2) ? y + 3 : y + 2;
	art_dir(b, arrow_outline, ox, oy, tf[dir], ink());
	if (on) { /* fill the inside: the '.' cells */
		int n = 0;
		while (arrow_outline[n])
			n++;
		for (int j = 0; j < n; j++)
			for (int i = 0; arrow_outline[j][i]; i++)
				if (arrow_outline[j][i] == '.') {
					int jj = (dir & 1) ? n - 1 - j : j;
					if (dir & 2)
						putpixel(b, ox + jj, oy + i, ink());
					else
						putpixel(b, ox + i, oy + jj, ink());
				}
	}
}

/* A scroll bar in (x, y, w, h), its outer lines included. active = 0 draws
 * the inactive bar: white, without arrows or thumb (an inactive window or
 * nothing to scroll is still drawn with arrows, see thumb). */
static void sb_draw(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                    int active, int thumb, int pressed) {
	int x2 = x + w - 1, y2 = y + h - 1;
	rectfill(b, x, y, x2, y2, paper());
	rect(b, x, y, x2, y2, ink());
	if (!active)
		return;
	int len = vert ? h : w, a = M.scroll_arrow;
	if (len < 2 * a + 2)
		return;
	if (vert) {
		hline(b, x, y + a - 1, x2, ink());
		hline(b, x, y2 - a + 1, x2, ink());
		gray(b, x + 1, y + a, x2 - 1, y2 - a);
		sb_arrow(b, x, y, 0, pressed == GUI_SB_ARROW1);
		sb_arrow(b, x, y2 - a + 1, 1, pressed == GUI_SB_ARROW2);
	} else {
		vline(b, x + a - 1, y, y2, ink());
		vline(b, x2 - a + 1, y, y2, ink());
		gray(b, x + a, y + 1, x2 - a, y2 - 1);
		sb_arrow(b, x, y, 2, pressed == GUI_SB_ARROW1);
		sb_arrow(b, x2 - a + 1, y, 3, pressed == GUI_SB_ARROW2);
	}
	if (!thumb)
		return;
	/* the engine's thumb geometry (sb_track / gui_scrollbar_thumb), so it
	 * matches the hit testing; the thumb overlaps the arrow lines by 1 */
	int t0 = (vert ? y : x) + a, tlen = MAX(1, len - 2 * a - 1), pos, size;
	gui_scrollbar_thumb(tlen, total, MIN(visible, total), offset, &pos, &size);
	int p1 = t0 + pos - 1, p2 = t0 + pos + size;
	if (vert) {
		rectfill(b, x + 1, p1, x2 - 1, p2, paper());
		rect(b, x, p1, x2, p2, ink());
		if (pressed == GUI_SB_THUMB) /* dragging: a second frame */
			rect(b, x + 1, p1 + 1, x2 - 1, p2 - 1, ink());
	} else {
		rectfill(b, p1, y + 1, p2, y2 - 1, paper());
		rect(b, p1, y, p2, y2, ink());
		if (pressed == GUI_SB_THUMB)
			rect(b, p1 + 1, y + 1, p2 - 1, y2 - 1, ink());
	}
}

static void m6_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                         int flags, int pressed) {
	/* an inactive control (or one with nothing to scroll) is plain white */
	int active = !(flags & D_DISABLED) && total > visible;
	sb_draw(b, x, y, w, h, vert, total, visible, offset, active, TRUE, pressed);
	if ((flags & D_GOTFOCUS) && active)
		dotted_rect(b, x - 2, y - 2, x + w + 1, y + h + 1);
}

/* ── windows ([RM] System6Chrome) ────────────────────────────────────── */

static int is_dialog_frame(const DIALOG *d) { return d->proc == d_dialog_frame_proc; }
static int has_info(const DIALOG *d) { return !is_dialog_frame(d) && d->dp2 && ugetc((const char *)d->dp2); }

static int m6_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	int flags = d->d1;
	if (is_dialog_frame(d)) { /* the modal frame: a 4 px double border */
		int t = (d->dp && ugetc((const char *)d->dp)) ? th(F(GUI_FONT_TITLE)) + 6 : 0;
		switch (part) {
			case GUI_PART_CLIENT:
				*x = d->x + 4, *y = d->y + 4 + t, *w = d->w - 8, *h = d->h - 8 - t;
				return *w > 0 && *h > 0;
			case GUI_PART_TITLE:
				if (!t) return 0;
				*x = d->x + 4, *y = d->y + 4, *w = d->w - 8, *h = t;
				return 1;
		}
		return 0;
	}
	int top = d->y + TITLE_H + (has_info(d) ? INFO_H : 0);
	int vbar = (flags & GUI_WIN_SCROLLS) != 0, hbar = (flags & (GUI_WIN_SCROLLS | GUI_WIN_GROW)) != 0;
	switch (part) {
		case GUI_PART_CLIENT:
			*x = d->x + 1;
			*y = top;
			*w = d->w - 2 - (vbar ? SB - 1 : 0);
			*h = d->y + d->h - 1 - top - (hbar ? SB - 1 : 0);
			return *h > 0 && *w > 0;
		case GUI_PART_TITLE:
			*x = d->x, *y = d->y, *w = d->w, *h = TITLE_H;
			return 1;
		case GUI_PART_CLOSE:
			if (!(flags & GUI_WIN_CLOSE)) return 0;
			*x = d->x + BOX_INSET, *y = d->y + BOX_Y, *w = *h = BOX;
			return 1;
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE: /* System 6 has one box on the right: zoom */
			if (part == GUI_PART_ZOOM ? !(flags & GUI_WIN_ZOOM)
			                          : (!(flags & GUI_WIN_MAXIMIZE) || (flags & GUI_WIN_ZOOM)))
				return 0;
			*x = d->x + d->w - BOX_INSET - BOX, *y = d->y + BOX_Y, *w = *h = BOX;
			return 1;
		case GUI_PART_GROW:
			if (!(flags & GUI_WIN_GROW)) return 0;
			*x = d->x + d->w - SB, *y = d->y + d->h - SB, *w = *h = SB;
			return 1;
		case GUI_PART_INFO:
			if (!has_info(d)) return 0;
			*x = d->x + 1, *y = d->y + TITLE_H, *w = d->w - 2, *h = INFO_H;
			return 1;
	}
	return 0; /* no collapse, minimise or help boxes in System 6 */
}

/* [RM] closeBox: white, 1 px frame; pressed = system.css's starburst (a
 * plus and a rotated plus, the spokes 32% of the box, the centre open). */
static void close_box(BITMAP *b, int x, int y, int pressed) {
	rectfill(b, x - 1, y, x + BOX, y + BOX - 1, paper()); /* 1 px clear of the stripes */
	rect(b, x, y, x + BOX - 1, y + BOX - 1, ink());
	if (pressed) {
		int c = x + BOX / 2, m = y + BOX / 2;
		hline(b, x + 2, m, x + 4, ink()), hline(b, x + BOX - 5, m, x + BOX - 3, ink());
		vline(b, c, y + 2, y + 4, ink()), vline(b, c, y + BOX - 5, y + BOX - 3, ink());
		for (int i = 0; i < 2; i++) {
			putpixel(b, x + 3 + i, y + 3 + i, ink()), putpixel(b, x + BOX - 4 - i, y + 3 + i, ink());
			putpixel(b, x + 3 + i, y + BOX - 4 - i, ink()), putpixel(b, x + BOX - 4 - i, y + BOX - 4 - i, ink());
		}
	}
}

/* [RM] resizeBox: white, 1 px frame, a small square in the top left
 * (x + 2.5, 4 px + stroke); pressed = the inside filled black (inset 3) */
static void zoom_box(BITMAP *b, int x, int y, int pressed) {
	rectfill(b, x - 1, y, x + BOX, y + BOX - 1, paper());
	rect(b, x, y, x + BOX - 1, y + BOX - 1, ink());
	rect(b, x + 2, y + 2, x + 6, y + 6, ink());
	if (pressed)
		rectfill(b, x + 3, y + 3, x + BOX - 4, y + BOX - 4, ink());
}

/* [HIG] DrawGrowIcon: two overlapping squares */
static void grow_box(BITMAP *b, int x, int y, int active) {
	rectfill(b, x + 1, y + 1, x + SB - 2, y + SB - 2, paper());
	rect(b, x, y, x + SB - 1, y + SB - 1, ink());
	if (!active)
		return;
	rect(b, x + 5, y + 5, x + 12, y + 12, ink());
	rectfill(b, x + 3, y + 3, x + 8, y + 8, paper());
	rect(b, x + 3, y + 3, x + 8, y + 8, ink());
}

/* The title bar's rows 1..18 between the frame and the line at row 19:
 * [RM] titleBar (white; active: 1 px stripes every 2 px, inset 3) and
 * titlePlaque (centred Chicago title on a white plaque, width + 16).
 * lx..rx is the room between the boxes. */
static void title_bar(BITMAP *b, int x, int y, int w, const char *title, int active, int lx, int rx) {
	rectfill(b, x + 1, y + 1, x + w - 2, y + TITLE_H - 2, paper());
	if (active)
		for (int sy = y + STRIPE_Y0; sy <= y + STRIPE_Y1; sy += 2)
			hline(b, x + STRIPE_X, sy, x + w - 1 - STRIPE_X, ink());
	if (!title || !ugetc(title))
		return;
	const GUI_FONT *f = F(GUI_FONT_TITLE);
	int tw = text_w(f, title), avail = rx - lx - 2 * PLAQUE_PAD, ty = y + (TITLE_H - th(f)) / 2;
	if (avail <= 0)
		return;
	if (tw > avail) {
		rectfill(b, lx, y + 1, rx, y + TITLE_H - 2, paper());
		text_fit(b, f, title, lx + PLAQUE_PAD, ty, avail, FALSE, FALSE);
		return;
	}
	int tx = x + (w - tw) / 2;
	tx = CLAMP(lx + PLAQUE_PAD, tx, rx - PLAQUE_PAD - tw);
	rectfill(b, tx - PLAQUE_PAD, y + 1, tx + tw + PLAQUE_PAD - 1, y + TITLE_H - 2, paper());
	/* System 6 keeps the title black when inactive (RetroMac greys it to
	 * #A5A5A5, the System 7 colour look) */
	text(b, f, title, tx, ty, FALSE, FALSE);
}

static void info_strip(BITMAP *b, int x, int y, int w, const char *s) {
	char buf[256], *f, *last, *fields[8];
	int n = 0;
	const GUI_FONT *g = F(GUI_FONT_SMALL);
	rectfill(b, x, y, x + w - 1, y + INFO_H - 1, paper());
	/* the Finder's header: "5 items  1,234K in disk  56K available" over a
	 * double line */
	hline(b, x, y + INFO_H - 3, x + w - 1, ink());
	hline(b, x, y + INFO_H - 1, x + w - 1, ink());
	ustrzcpy(buf, sizeof(buf), s);
	for (f = ustrtok_r(buf, "\t", &last); f && n < 8; f = ustrtok_r(NULL, "\t", &last))
		fields[n++] = f;
	/* the first field left, the last right, the rest spread between them;
	 * when they do not fit, one clipped slot each */
	int ty = y + (INFO_H - 3 - th(g)) / 2, inner = w - 16, total = 0, fw[8];
	for (int i = 0; i < n; i++)
		total += fw[i] = text_w(g, fields[i]);
	int fit = total + 12 * (n - 1) <= inner, fx = x + 8;
	CLIP c = clip_push(b, x, y, x + w - 1, y + INFO_H - 4);
	for (int i = 0; i < n; i++) {
		int sx = x + 8 + inner * i / n, sw = inner / n - 4;
		if (fit) {
			text(b, g, fields[i], fx, ty, FALSE, FALSE);
			fx += fw[i] + (n > 1 ? (inner - total) / (n - 1) : 0);
			if (i == n - 2) /* the last one flush right */
				fx = x + 8 + inner - fw[n - 1];
		} else {
			CLIP s2 = clip_push(b, sx, y, sx + sw - 1, y + INFO_H - 4);
			text_fit(b, g, fields[i], i == n - 1 ? sx + sw - MIN(fw[i], sw) : sx, ty, sw, FALSE, FALSE);
			clip_pop(b, s2);
		}
	}
	clip_pop(b, c);
}

static void m6_window(BITMAP *b, DIALOG *d, int pressed) {
	int active = !(d->flags & D_INACTIVE), x, y, w, h;
	int wh = MAX(d->h, TITLE_H + 1), x2 = d->x + d->w - 1, y2 = d->y + wh - 1;
	CLIP c = clip_push(b, d->x, d->y, x2 + WIN_SHADOW, y2 + WIN_SHADOW);
	/* [RM] windowFrame 1 px + the 2 px drop shadow (Notepad #win) */
	frame_box(b, d->x, d->y, d->w, wh);
	rectfill(b, x2 + 1, d->y + WIN_SHADOW, x2 + WIN_SHADOW, y2 + WIN_SHADOW, ink());
	rectfill(b, d->x + WIN_SHADOW, y2 + 1, x2 + WIN_SHADOW, y2 + WIN_SHADOW, ink());
	hline(b, d->x, d->y + TITLE_H - 1, x2, ink());

	int lx = d->x + 1, rx = x2 - 1;
	if (m6_window_part(d, GUI_PART_CLOSE, &x, &y, &w, &h))
		lx = x + w + 1;
	if (m6_window_part(d, GUI_PART_ZOOM, &x, &y, &w, &h) || m6_window_part(d, GUI_PART_MAXIMIZE, &x, &y, &w, &h))
		rx = x - 2;
	title_bar(b, d->x, d->y, d->w, d->dp, active, lx, rx);
	if (active) { /* an inactive window hides its boxes */
		if (m6_window_part(d, GUI_PART_CLOSE, &x, &y, &w, &h))
			close_box(b, x, y, pressed == GUI_PART_CLOSE);
		if (m6_window_part(d, GUI_PART_ZOOM, &x, &y, &w, &h))
			zoom_box(b, x, y, pressed == GUI_PART_ZOOM);
		else if (m6_window_part(d, GUI_PART_MAXIMIZE, &x, &y, &w, &h))
			zoom_box(b, x, y, pressed == GUI_PART_MAXIMIZE);
	}
	if (d->d2 <= 0 && d->h > TITLE_H + 1) {
		if (m6_window_part(d, GUI_PART_INFO, &x, &y, &w, &h))
			info_strip(b, x, y, w, d->dp2);
		int top = d->y + TITLE_H - 1 + (has_info(d) ? INFO_H : 0);
		int flags = d->d1, grow = flags & GUI_WIN_GROW;
		if (flags & GUI_WIN_SCROLLS) { /* empty document scroll bars */
			/* a thumb at the top / left, as the Finder shows a fresh window */
			sb_draw(b, x2 - SB + 1, top, SB, y2 - SB + 2 - top, TRUE, 100, 1, 0, active, TRUE, GUI_SB_NONE);
			sb_draw(b, d->x, y2 - SB + 1, d->w - SB + 1, SB, FALSE, 100, 1, 0, active, TRUE, GUI_SB_NONE);
		} else if (grow) /* DrawGrowIcon's bottom strip line */
			hline(b, d->x, y2 - SB + 1, x2, ink());
		if (grow || (flags & GUI_WIN_SCROLLS))
			grow_box(b, x2 - SB + 1, y2 - SB + 1, active && grow);
	}
	clip_pop(b, c);
}

/* [HIG] dBoxProc: the modal dialog's double border, 1 px black, 1 px
 * white, 2 px black (RetroMac's System 6 alert draws 1 + 2 white + 1). An
 * optional title sits in a band under the top border. */
static void m6_dialog_frame(BITMAP *b, DIALOG *d) {
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	rectfill(b, d->x, d->y, x2, y2, paper());
	rect(b, d->x, d->y, x2, y2, ink());
	rect(b, d->x + 2, d->y + 2, x2 - 2, y2 - 2, ink());
	rect(b, d->x + 3, d->y + 3, x2 - 3, y2 - 3, ink());
	int x, y, w, h;
	if (m6_window_part(d, GUI_PART_TITLE, &x, &y, &w, &h)) {
		const GUI_FONT *f = F(GUI_FONT_TITLE);
		text_centre(b, f, d->dp, x + w / 2, y + (h - 1 - th(f)) / 2, FALSE, FALSE);
		hline(b, x, y + h - 1, x + w - 1, ink());
	}
}

/* Status bar: the Finder header's look at the bottom (a line on top,
 * Geneva fields) */
static void m6_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *f, *last;
	const GUI_FONT *g = F(GUI_FONT_SMALL);
	int x = d->x + 6, x2 = d->x + d->w - 1;
	rectfill(b, d->x, d->y, x2, d->y + d->h - 1, paper());
	hline(b, d->x, d->y, x2, ink());
	if (!d->dp)
		return;
	ustrzcpy(buf, sizeof(buf), d->dp);
	CLIP c = clip_push(b, d->x, d->y + 1, x2, d->y + d->h - 1);
	for (f = ustrtok_r(buf, "\t", &last); f && x < x2; f = ustrtok_r(NULL, "\t", &last)) {
		text(b, g, f, x, d->y + 1 + (d->h - 1 - th(g)) / 2, FALSE, disabled(d));
		x += MAX(d->w / 3, text_w(g, f) + 16);
	}
	clip_pop(b, c);
}

/* ── menus [HIG] ─────────────────────────────────────────────────────── */

static void m6_menu_bar(BITMAP *b, int x, int y, int w, int h) {
	rectfill(b, x, y, x + w - 1, y + h - 2, paper());
	hline(b, x, y + h - 1, x + w - 1, ink());
	if (x <= 0 && y <= 0 && x + w >= b->w) /* the screen's top corners */
		screen_corners(b, 0, 0, b->w, h, TRUE, FALSE);
}

/* 1 px frame and a 1 px shadow right and below */
static void m6_menu_popup(BITMAP *b, int x, int y, int w, int h) {
	frame_box(b, x, y, w - 1, h - 1);
	vline(b, x + w - 1, y + 2, y + h - 1, ink());
	hline(b, x + 2, y + h - 1, x + w - 1, ink());
}

static char *split_around_tab(const char *s, char **tok1, char **tok2) {
	char *buf = _al_ustrdup(s), *last;
	*tok1 = ustrtok_r(buf, "\t", &last);
	*tok2 = ustrtok_r(NULL, "", &last);
	return buf;
}

/* Chicago's check mark and command key */
static const char *const check_art[] = {"       ##", "      ## ", "##   ##  ", " ## ##   ", "  ###    ", "   #     ", NULL};
static const char *const cmd_art[] = {" ##   ## ", "#  # #  #", "#  # #  #", " ####### ", "   # #   ",
                                      " ####### ", "#  # #  #", "#  # #  #", " ##   ## ", NULL};

/* A shortcut: "Ctrl+N" / "Cmd+N" is shown the Mac way, as the command key
 * glyph and the letter; returns the width. */
static int shortcut(BITMAP *b, const GUI_FONT *f, const char *s, int x, int y, int inv, int dimmed, int draw) {
	int cmd = 0;
	if (!strncmp(s, "Ctrl+", 5) || !strncmp(s, "Cmd+", 4)) {
		s += s[1] == 't' ? 5 : 4;
		cmd = 11;
	}
	int w = cmd + text_w(f, s);
	if (draw) {
		if (cmd)
			art(b, cmd_art, x, y + 3, inv);
		text(b, f, s, x + cmd, y, inv, dimmed);
		if (cmd && dimmed)
			dim(b, x, y, x + cmd - 1, y + th(f) - 1, inv ? paper() : ink(), inv ? ink() : paper());
	}
	return w;
}

static void m6_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel) {
	const GUI_FONT *f = gui_current_font();
	int off = (m->flags & D_DISABLED) != 0, inv = sel && !off; /* disabled items never highlight */
	char *buf, *tok1, *tok2;
	if (bar) {
		/* the highlight runs from the top of the bar to the line under it */
		rectfill(b, x, y - 1, x + w - 1, y + h, inv ? ink() : paper());
		if (m->text && !strcmp(m->text, "@")) { /* the Apple menu */
			if (apple_logo)
				gui_draw_tinted(b, apple_logo, x + (w - apple_logo->w) / 2, y + (h + 1 - apple_logo->h) / 2,
				                inv ? paper() : ink());
			return;
		}
		buf = split_around_tab(m->text, &tok1, &tok2);
		if (tok1)
			text(b, f, tok1, x + M.menu_bar_pad / 2, y + (h + 1 - th(f)) / 2, inv, off);
		free(buf);
		return;
	}
	rectfill(b, x, y, x + w - 1, y + h - 1, inv ? ink() : paper());
	if (!ugetc(m->text)) { /* separator: a dimmed line */
		dotted_hline(b, x, x + w - 1, y + h / 2);
		return;
	}
	int ty = y + (h - th(f)) / 2;
	buf = split_around_tab(m->text, &tok1, &tok2);
	if (m->dp && !(m->flags & D_SELECTED) && ((BITMAP *)m->dp)->h <= h)
		mono_icon(b, m->dp, x + 1, y + (h - ((BITMAP *)m->dp)->h) / 2, inv ? ICON_INVERT : ICON_NORMAL);
	if (tok1)
		text(b, f, tok1, x + MARK_W, ty, inv, off);
	if (tok2) {
		int sw = shortcut(b, f, tok2, 0, 0, inv, off, FALSE);
		shortcut(b, f, tok2, x + w - 8 - sw, ty, inv, off, TRUE);
	}
	if (m->child) /* submenu: a black triangle */
		gui_arrow(b, x + w - 9, y + h / 2, 5, 3, inv ? paper() : ink());
	if (m->flags & D_SELECTED) {
		art(b, check_art, x + 3, y + (h - 6) / 2, inv);
		if (off)
			dim(b, x + 3, y, x + 12, y + h - 1, ink(), paper());
	}
	free(buf);
}

/* ── buttons [HIG] ───────────────────────────────────────────────────── */

/* Push button: a 20 px round rect (radius 8; RetroMac's alert: 5), black
 * when pressed; default = a 3 px ring 1 px outside (it spills 4 px). */
static void push_button(BITMAP *b, DIALOG *d, int inv) {
	int r = d->proc == _gui_button_proc ? ALERT_BTN_R : BTN_R;
	const GUI_FONT *f = gui_current_font();
	if (d->flags & D_DEFAULT) { /* a solid ring: the outer round rect minus the inner one */
		gui_round_rectfill(b, d->x - RING_OUT, d->y - RING_OUT, d->w + 2 * RING_OUT, d->h + 2 * RING_OUT,
		                   r + RING_OUT - 1, ink());
		gui_round_rectfill(b, d->x - RING_OUT + RING, d->y - RING_OUT + RING, d->w + 2 * (RING_OUT - RING),
		                   d->h + 2 * (RING_OUT - RING), r, paper());
	}
	gui_round_rectfill(b, d->x, d->y, d->w, d->h, r, inv ? ink() : paper());
	gui_round_rect(b, d->x, d->y, d->w, d->h, r, ink());
	if (!d->dp)
		return;
	int ty = d->y + (d->h - th(f)) / 2, cx = d->x + d->w / 2;
	CLIP c = clip_push(b, d->x + 2, d->y + 1, d->x + d->w - 3, d->y + d->h - 2);
	text_centre(b, f, d->dp, cx, ty, inv, disabled(d));
	clip_pop(b, c);
	if (focused(d) && !disabled(d)) {
		int tw = text_w(f, d->dp), x1 = MAX(d->x + 4, cx - tw / 2 - 3), x2 = MIN(d->x + d->w - 5, cx - tw / 2 + tw + 2);
		gui_dotted_rect(b, x1, ty, x2, ty + th(f) - 1, inv ? paper() : ink(), inv ? ink() : paper());
	}
}

static void m6_button(BITMAP *b, DIALOG *d) { push_button(b, d, selected(d)); }
/* toggle: latched on = inverted, like a pressed button */
static void m6_toggle(BITMAP *b, DIALOG *d) { push_button(b, d, selected(d)); }

/* Icon and bevel buttons: a square-cornered box with a 1 px shadow (the
 * Control Panel's icon buttons); on = inverted, icon included. */
static void square_face(BITMAP *b, DIALOG *d, int inv) {
	shadow_frame(b, d->x, d->y, d->w, d->h, 1);
	if (inv)
		rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 3, d->y + d->h - 3, ink());
}

static void m6_icon_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int inv = selected(d);
	const GUI_FONT *f = gui_current_font();
	square_face(b, d, inv);
	int lw = d->dp2 ? text_w(f, d->dp2) + 4 : 0, iw = icon ? icon->w : 0;
	int x = d->x + (d->w - 1 - iw - lw) / 2;
	CLIP c = clip_push(b, d->x + 1, d->y + 1, d->x + d->w - 3, d->y + d->h - 3);
	if (icon)
		mono_icon(b, icon, x, d->y + (d->h - 1 - icon->h) / 2, disabled(d) ? ICON_DIM : inv ? ICON_INVERT : ICON_NORMAL);
	if (d->dp2)
		text(b, f, d->dp2, x + iw + 4, d->y + (d->h - 1 - th(f)) / 2, inv, disabled(d));
	clip_pop(b, c);
	if (focused(d) && !disabled(d))
		gui_dotted_rect(b, d->x + 3, d->y + 3, d->x + d->w - 5, d->y + d->h - 5, inv ? paper() : ink(),
		                inv ? ink() : paper());
}

static void m6_bevel_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp2;
	int inv = selected(d);
	const GUI_FONT *f = gui_current_font();
	square_face(b, d, inv);
	int ty = d->y + (d->h - 1 - th(f)) / 2;
	CLIP c = clip_push(b, d->x + 1, d->y + 1, d->x + d->w - 3, d->y + d->h - 3);
	if (icon) {
		int iy = d->y + (d->h - 1 - icon->h - (d->dp ? th(f) : 0)) / 2;
		mono_icon(b, icon, d->x + (d->w - 1 - icon->w) / 2, iy, disabled(d) ? ICON_DIM : inv ? ICON_INVERT : ICON_NORMAL);
		ty = iy + icon->h;
	}
	if (d->dp)
		text_centre(b, f, d->dp, d->x + (d->w - 1) / 2, ty, inv, disabled(d));
	clip_pop(b, c);
	if (focused(d) && !disabled(d))
		gui_dotted_rect(b, d->x + 3, d->y + 3, d->x + d->w - 5, d->y + d->h - 5, inv ? paper() : ink(),
		                inv ? ink() : paper());
}

/* Label right of a control (Chicago), dimmed / focus as usual. */
static void side_label(BITMAP *b, DIALOG *d, int x) {
	if (!d->dp)
		return;
	const GUI_FONT *f = gui_current_font();
	int ty = d->y + (d->h - th(f)) / 2;
	text(b, f, d->dp, x, ty, FALSE, disabled(d));
	if (focused(d))
		focus_label(b, f, d->dp, x, ty);
}

/* Switch: a pill track with a square knob; on = black track, knob right. */
static void m6_switch(BITMAP *b, DIALOG *d) {
	int on = selected(d), h = MIN(d->h, 14), w = 2 * h + 2, y = d->y + (d->h - h) / 2;
	gui_round_rectfill(b, d->x, y, w, h, h / 2, on ? ink() : paper());
	gui_round_rect(b, d->x, y, w, h, h / 2, ink());
	int kx = on ? d->x + w - h : d->x;
	gui_round_rectfill(b, kx, y, h, h, h / 2, paper());
	gui_round_rect(b, kx, y, h, h, h / 2, ink());
	if (d->flags & D_PRESSED)
		gui_round_rect(b, kx + 1, y + 1, h - 2, h - 2, h / 2 - 1, ink());
	if (disabled(d))
		dim(b, d->x, y, d->x + w - 1, y + h - 1, ink(), paper());
	side_label(b, d, d->x + w + 6);
}

/* d_icon_proc: Allegro's bitmap button (dp, dp2 selected, dp3 disabled);
 * selected without dp2 = inverted */
static void m6_icon(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	if (d->dp2 && selected(d))
		img = d->dp2;
	if (d->dp3 && disabled(d))
		img = d->dp3;
	if (img)
		stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
	if (selected(d) && !d->dp2) {
		int k = ink(), p = paper();
		for (int y = d->y; y < d->y + d->h; y++)
			for (int x = d->x; x < d->x + d->w; x++)
				putpixel(b, x, y, getpixel(b, x, y) == k ? p : k);
	}
	if (focused(d) && d->w > 4 && d->h > 4)
		dotted_rect(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2);
}

/* ── choices [HIG] ───────────────────────────────────────────────────── */

/* Check box: 12x12, an X corner to corner; a 2 px frame while the mouse
 * holds it (the Control Manager's highlight). */
static void m6_check(BITMAP *b, DIALOG *d) {
	const GUI_FONT *f = gui_current_font();
	int by = d->y + (d->h - CHECK) / 2, bx = d->x;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, paper());
	if (!d->d1 && d->dp) { /* label first */
		DIALOG t = *d;
		side_label(b, &t, d->x);
		bx = d->x + text_w(f, d->dp) + 6;
	}
	int x2 = bx + CHECK - 1, y2 = by + CHECK - 1;
	rect(b, bx, by, x2, y2, ink());
	if (d->flags & D_PRESSED)
		rect(b, bx + 1, by + 1, x2 - 1, y2 - 1, ink());
	if (d->flags & D_MIXED)
		rectfill(b, bx + 3, by + 5, x2 - 3, by + 6, ink());
	else if (selected(d)) {
		line(b, bx, by, x2, y2, ink());
		line(b, x2, by, bx, y2, ink());
	}
	if (disabled(d))
		dim(b, bx, by, x2, y2, ink(), paper());
	if (d->d1)
		side_label(b, d, bx + CHECK + 5);
}

static const char *const radio_art[] = {
	"    ####    ", "  ##....##  ", " #........# ", " #........# ", "#..........#", "#..........#",
	"#..........#", "#..........#", " #........# ", " #........# ", "  ##....##  ", "    ####    ", NULL};
static const char *const radio_dot[] = {"  ##  ", " #### ", "######", "######", " #### ", "  ##  ", NULL};
static const char *const radio_ring[] = {"    ####    ", "  ########  ", " ###....### ", " ##......## ", "###......###",
                                         "##........##", "##........##", "###......###", " ##......## ",
                                         " ###....### ", "  ########  ", "    ####    ", NULL};

/* Radio button: a 12 px circle, a 6 px dot when on; d2 == 1 = square */
static void m6_radio(BITMAP *b, DIALOG *d) {
	int x = d->x, y = d->y + (d->h - CHECK) / 2;
	rectfill(b, d->x, d->y, d->x + CHECK - 1, d->y + d->h - 1, paper());
	if (d->d2 == 1) {
		rect(b, x, y, x + CHECK - 1, y + CHECK - 1, ink());
		if (d->flags & D_PRESSED)
			rect(b, x + 1, y + 1, x + CHECK - 2, y + CHECK - 2, ink());
		if (selected(d))
			rectfill(b, x + 3, y + 3, x + CHECK - 4, y + CHECK - 4, ink());
	} else {
		art(b, (d->flags & D_PRESSED) ? radio_ring : radio_art, x, y, FALSE);
		if (selected(d))
			art(b, radio_dot, x + 3, y + 3, FALSE);
	}
	if (disabled(d))
		dim(b, x, y, x + CHECK - 1, y + CHECK - 1, ink(), paper());
	side_label(b, d, x + CHECK + 5);
}

/* Pop-up menu: a 1 px box with a 1 px drop shadow, the item, a down
 * triangle at the right; open = inverted (the menu's title highlight). */
static void m6_popup(BITMAP *b, DIALOG *d, const char *s) {
	const GUI_FONT *f = gui_current_font();
	int inv = selected(d), x2 = d->x + d->w - 2, y2 = d->y + d->h - 2;
	frame_box(b, d->x, d->y, d->w - 1, d->h - 1);
	vline(b, x2 + 1, d->y + 2, y2 + 1, ink());
	hline(b, d->x + 2, y2 + 1, x2 + 1, ink());
	if (inv)
		rectfill(b, d->x + 1, d->y + 1, x2 - 1, y2 - 1, ink());
	int ty = d->y + (d->h - 1 - th(f)) / 2, ax = x2 - 13;
	CLIP c = clip_push(b, d->x + 1, d->y + 1, ax - 2, y2 - 1);
	text_fit(b, f, s, d->x + 8, ty, ax - d->x - 10, inv, disabled(d));
	clip_pop(b, c);
	/* the System 7 pop-up triangle: 11 px wide, 6 rows */
	int col = inv ? paper() : ink(), cy = d->y + (d->h - 1) / 2 - 3;
	for (int i = 0; i < 6; i++)
		hline(b, ax + i, cy + i, ax + 10 - i, col);
	if (disabled(d))
		dim(b, ax, cy, ax + 10, cy + 5, col, inv ? ink() : paper());
	if (focused(d) && !disabled(d))
		gui_dotted_rect(b, d->x + 3, d->y + 3, x2 - 3, y2 - 3, inv ? paper() : ink(), inv ? ink() : paper());
}

/* Stepper: a framed number and System 7's "little arrows" (a 13 px round
 * rect split in two, the pressed half inverted). */
static void m6_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	const GUI_FONT *f = gui_current_font();
	int sw = M.stepper_w, ax = d->x + d->w - sw, mid = d->y + d->h / 2;
	frame_box(b, d->x, d->y, ax - d->x - 2, d->h);
	gui_round_rectfill(b, ax, d->y, sw, d->h, 4, paper());
	if (pressed == 1)
		gui_round_rectfill(b, ax, d->y, sw, mid - d->y + 4, 4, ink()), rectfill(b, ax, mid, ax + sw - 1, mid + 3, paper());
	if (pressed == 2)
		gui_round_rectfill(b, ax, mid - 4, sw, d->y + d->h - mid + 4, 4, ink()), rectfill(b, ax, mid - 4, ax + sw - 1, mid, paper());
	gui_round_rect(b, ax, d->y, sw, d->h, 4, ink());
	hline(b, ax, mid, ax + sw - 1, ink());
	int cx = ax + sw / 2;
	gui_arrow(b, cx, d->y + (mid - d->y) / 2, 4, 0, pressed == 1 ? paper() : ink());
	gui_arrow(b, cx, mid + (d->y + d->h - mid) / 2, 4, 1, pressed == 2 ? paper() : ink());
	if (disabled(d))
		dim(b, ax + 1, d->y + 1, ax + sw - 2, d->y + d->h - 2, ink(), paper());
	snprintf(buf, sizeof(buf), "%d", d->d2);
	int tw = text_w(f, buf), tx = ax - 7 - tw, ty = d->y + (d->h - th(f)) / 2;
	if (focused(d) && !disabled(d)) { /* the selected number, as TextEdit shows it */
		rectfill(b, tx - 1, ty, tx + tw, ty + th(f) - 1, ink());
		text(b, f, buf, tx, ty, TRUE, FALSE);
	} else
		text(b, f, buf, tx, ty, FALSE, disabled(d));
}

/* ── text ─────────────────────────────────────────────────────────────── */

static void m6_text(BITMAP *b, DIALOG *d, int align, int role) {
	const GUI_FONT *f = gui_current_font();
	if (!d->dp)
		return;
	if (align == 1)
		text_centre(b, f, d->dp, d->x + d->w / 2, d->y, FALSE, disabled(d));
	else if (align == 2)
		text(b, f, d->dp, d->x + d->w - text_w(f, d->dp), d->y, FALSE, disabled(d));
	else
		text(b, f, d->dp, d->x, d->y, FALSE, disabled(d));
}

/* [HIG] Edit text: a 1 px box 3 px around the text, a 1 px caret. */
static void m6_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char buf[16], pw[512];
	const GUI_FONT *f = gui_current_font();
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	int l = ustrlen(s), x = 0, inner = d->w - 2 * M.edit_pad, x0 = d->x + M.edit_pad;
	int fh = th(f), ty = d->y + (d->h - fh) / 2;
	frame_box(b, d->x, d->y, d->w, d->h);
	if (disabled(d))
		dim(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, ink(), paper());
	if (l == 0 && d->dp2 && !focused(d)) { /* placeholder: dimmed */
		text_fit(b, F(GUI_FONT_CONTROL), d->dp2, x0, ty, inner, FALSE, TRUE);
		return;
	}
	CLIP c = clip_push(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2);
	for (int p = first; p <= l; p++) {
		int ch = ugetat(s, p);
		usetc(buf + usetc(buf, ch ? ch : ' '), 0);
		int w = gui_font_width(f, buf);
		if (x + w > inner)
			break;
		if (ch)
			text(b, f, buf, x0 + x, ty, FALSE, disabled(d));
		if (p == caret && focused(d))
			vline(b, x0 + x - (ch ? 1 : 0), ty + 1, ty + fh - 2, ink());
		x += w;
	}
	clip_pop(b, c);
}

/* ── lists [HIG] (List Manager: a 1 px frame, inverse selection, the
 * scroll bar on the frame's right edge) ────────────────────────────────── */

static void list_bar(BITMAP *b, DIALOG *d, int total, int visible, int offset) {
	sb_draw(b, d->x + d->w - SB, d->y, SB, d->h, TRUE, total, visible, offset, !disabled(d), TRUE, GUI_SB_NONE);
}

/* the System 7 Finder's disclosure triangle: right = closed, down = open */
static void disclosure(BITMAP *b, int x, int y, int open, int col) {
	if (open)
		gui_arrow(b, x + 5, y + 5, 6, 1, col);
	else
		gui_arrow(b, x + 4, y + 5, 6, 3, col);
}

static void list_rows(BITMAP *b, DIALOG *d, const GUI_LIST *l, int tree) {
	const GUI_FONT *f = gui_current_font();
	int rh = M.row_h, right = d->x + d->w - 2 - (l->bar ? SB - 1 : 0);
	frame_box(b, d->x, d->y, d->w, d->h);
	CLIP c = clip_push(b, d->x + 1, d->y + 1, right, d->y + d->h - 2);
	for (int i = 0; i < l->rows && l->offset + i < l->size; i++) {
		int idx = l->offset + i, y = d->y + M.list_pad + i * rh, ty = y + (rh - th(f)) / 2;
		int x = d->x + 4, off = disabled(d);
		const char *s;
		if (tree) {
			GUI_ITEM *it = l->item(idx, NULL);
			s = it->text;
			int tx = d->x + M.list_pad + it->depth * M.tree_indent;
			if (it->flags & GUI_ITEM_PARENT)
				disclosure(b, tx + 3, y + (rh - 11) / 2, (it->flags & GUI_ITEM_EXPANDED) != 0, ink());
			x = tx + M.tree_indent + 2;
			if (it->icon && it->icon->h <= rh) {
				mono_icon(b, it->icon, x, y + (rh - it->icon->h) / 2, ICON_NORMAL);
				x += it->icon->w + 3;
			}
			off |= (it->flags & GUI_ITEM_DISABLED) != 0;
		} else
			s = l->text(idx, NULL);
		int cur = idx == l->current, sel = l->sel ? l->sel[idx] : cur;
		int x1 = tree ? x - 2 : d->x + 1, x2 = tree ? MIN(right, x + text_w(f, s) + 1) : right;
		int inv = sel && !disabled(d);
		if (inv)
			rectfill(b, x1, y, x2, y + rh - 1, ink());
		text_fit(b, f, s, x, ty, right - x - 2, inv, off);
		if (cur && focused(d))
			gui_dotted_rect(b, x1, y, x2, y + rh - 1, inv ? paper() : ink(), inv ? ink() : paper());
	}
	clip_pop(b, c);
	if (l->bar)
		list_bar(b, d, l->size, l->rows, l->offset);
}

static void m6_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, FALSE); }
static void m6_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, TRUE); }

/* An icon with its name under it, the Finder way: selected = the icon
 * inverted and the name white on black; disabled = dimmed. The name is
 * Geneva on a white plaque (so it reads on the desktop pattern). */
static void icon_with_name(BITMAP *b, BITMAP *icon, const char *name, int cx, int y, int w, int sel, int off) {
	const GUI_FONT *g = F(GUI_FONT_SMALL);
	if (icon) {
		mono_icon(b, icon, cx - icon->w / 2, y, off ? ICON_DIM : sel ? ICON_INVERT : ICON_NORMAL);
		y += icon->h + 1;
	}
	if (name) {
		int tw = MIN(text_w(g, name), w - 2), tx = cx - tw / 2;
		tx = MAX(tx, b->cl + 1); /* keep a long name inside the view */
		tx = MIN(tx, b->cr - 2 - tw);
		rectfill(b, tx - 1, y, tx + tw, y + th(g) - 1, sel && !off ? ink() : paper());
		text_fit(b, g, name, tx, y, w - 2, sel && !off, off);
	}
}

static void m6_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int cw = M.icon_cell_w, ch = M.icon_cell_h;
	int cols = MAX(1, (d->w - 2 * M.list_pad - M.scroll_w) / cw);
	int rows = l->rows, total_rows = (l->size + cols - 1) / cols, bar = total_rows > rows;
	/* the Finder's icon view has no frame of its own: it is the window */
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, paper());
	CLIP c = clip_push(b, d->x, d->y, d->x + d->w - 1 - (bar ? SB : 0), d->y + d->h - 1);
	for (int r = 0; r < rows + 1; r++)
		for (int k = 0; k < cols; k++) {
			int i = (l->offset + r) * cols + k;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = d->x + M.list_pad + k * cw, y = d->y + M.list_pad + r * ch;
			int sel = l->sel ? l->sel[i] : (i == l->current), off = disabled(d) || (it->flags & GUI_ITEM_DISABLED);
			/* names may run 8 px into the neighbouring cells, as in the Finder */
			icon_with_name(b, it->icon, it->text, x + cw / 2, y + 5, cw + 16, sel, off);
			if (i == l->current && focused(d))
				dotted_rect(b, x + 2, y + 2, x + cw - 3, y + ch - 3);
		}
	clip_pop(b, c);
	if (bar)
		sb_draw(b, d->x + d->w - SB, d->y - 1, SB, d->h + 1, TRUE, total_rows, rows, l->offset, !disabled(d), TRUE,
		        GUI_SB_NONE);
}

static void m6_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int bar = lines > rows ? M.scroll_w - 1 : 0;
	frame_box(b, d->x, d->y, d->w, d->h);
	CLIP c = clip_push(b, d->x + 1, d->y + 1, d->x + d->w - 2 - bar, d->y + d->h - 2);
	gui_wrap_text_ex(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w - bar, d->h, offset, ink(),
	                 !(d->flags & D_SELECTED), TRUE, M.row_h);
	if (disabled(d))
		dim(b, d->x + 1, d->y + 1, d->x + d->w - 2 - bar, d->y + d->h - 2, ink(), paper());
	clip_pop(b, c);
	if (bar)
		list_bar(b, d, lines, rows, offset);
}

/* ── ranges [HIG] ────────────────────────────────────────────────────── */

/* Slider (the Control Panel's speaker-volume look): a 1 px channel, grey
 * up to the knob, a white knob with a grip line and a 1 px shadow. */
static void m6_slider(BITMAP *b, DIALOG *d, int pos, int hh, int vert) {
	BITMAP *han = d->dp;
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	rectfill(b, d->x, d->y, x2, y2, paper());
	if (!vert) {
		int gy = d->y + d->h / 2 - 2, hx = d->x + pos;
		rect(b, d->x, gy, x2, gy + 4, ink());
		if (pos > 1)
			gray(b, d->x + 1, gy + 1, hx, gy + 3);
		if (han)
			draw_sprite(b, han, hx, d->y + (d->h - han->h) / 2);
		else {
			shadow_frame(b, hx, d->y, hh, d->h, 1);
			vline(b, hx + (hh - 1) / 2, d->y + 3, y2 - 4, ink());
			if (d->flags & D_PRESSED)
				rect(b, hx + 1, d->y + 1, hx + hh - 3, y2 - 2, ink());
		}
	} else {
		int gx = d->x + d->w / 2 - 2, hy = y2 - pos - hh + 1;
		rect(b, gx, d->y, gx + 4, y2, ink());
		if (pos > 1)
			gray(b, gx + 1, hy + hh, gx + 3, y2 - 1);
		if (han)
			draw_sprite(b, han, d->x + (d->w - han->w) / 2, hy);
		else {
			shadow_frame(b, d->x, hy, d->w, hh, 1);
			hline(b, d->x + 3, hy + (hh - 1) / 2, x2 - 4, ink());
			if (d->flags & D_PRESSED)
				rect(b, d->x + 1, hy + 1, x2 - 2, hy + hh - 3, ink());
		}
	}
	if (disabled(d))
		dim(b, d->x, d->y, x2, y2, ink(), paper());
	if (focused(d))
		dotted_rect(b, d->x - 2, d->y - 2, x2 + 2, y2 + 2);
}

/* Progress: the Finder's thermometer, a 1 px frame filling black from the
 * left; indeterminate = a moving barber pole. A label is drawn in both
 * colours so it reads over the fill. */
static void m6_progress(BITMAP *b, DIALOG *d) {
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1, fill_x = d->x;
	frame_box(b, d->x, d->y, d->w, d->h);
	if (d->d2 < 0) {
		int phase = (gui_time_ms / 60) % 8;
		for (int y = d->y + 1; y < y2; y++)
			for (int x = d->x + 1; x < x2; x++)
				if (((x + y + 8 - phase) & 7) < 4)
					putpixel(b, x, y, ink());
	} else {
		int v = CLAMP(0, d->d2, MAX(1, d->d1));
		fill_x = d->x + 1 + (d->w - 2) * v / MAX(1, d->d1);
		if (fill_x > d->x + 1)
			rectfill(b, d->x + 1, d->y + 1, fill_x - 1, y2 - 1, ink());
	}
	if (d->dp && d->d2 >= 0) {
		const GUI_FONT *f = F(GUI_FONT_SMALL);
		int ty = d->y + (d->h - th(f)) / 2, cx = d->x + d->w / 2;
		CLIP c = clip_push(b, d->x + 1, d->y + 1, fill_x - 1, y2 - 1);
		text_centre(b, f, d->dp, cx, ty, TRUE, FALSE);
		clip_pop(b, c);
		c = clip_push(b, fill_x, d->y + 1, x2 - 1, y2 - 1);
		text_centre(b, f, d->dp, cx, ty, FALSE, FALSE);
		clip_pop(b, c);
	}
	if (disabled(d))
		dim(b, d->x, d->y, x2, y2, ink(), paper());
}

/* Tabs: rounded-top 1 px tabs sharing their side lines, on a body with a
 * 1 px shadow; the selected tab is 3 px taller and opens into the body. */
static void tab_shape(BITMAP *b, int x1, int y1, int x2, int bottom, int open) {
	if (!open)
		bottom--; /* stops on the body's top line */
	CLIP c = clip_push(b, x1, y1, x2, bottom);
	gui_round_rectfill(b, x1, y1, x2 - x1 + 1, bottom - y1 + 8, 4, paper());
	gui_round_rect(b, x1, y1, x2 - x1 + 1, bottom - y1 + 8, 4, ink());
	clip_pop(b, c);
	if (open)
		hline(b, x1 + 1, bottom, x2 - 1, paper());
}

static void m6_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	const GUI_FONT *f = gui_current_font();
	int x, y, w, h, top = d->y + M.tab_h - 1;
	shadow_frame(b, d->x, top, d->w, d->y + d->h - top, 1);
	for (int pass = 0; pass < 2; pass++) /* the selected tab last, on top */
		for (int i = 0; names && names[i] && gui_tab_rect(d, i, &x, &y, &w, &h); i++) {
			int sel = i == d->d1, off = ((d->d2 >> i) & 1) || disabled(d);
			if (sel != pass)
				continue;
			int ty = sel ? y : y + 3, x2 = MIN(x + w, d->x + d->w - 2);
			tab_shape(b, x, ty, x2, top, sel);
			int ly = ty + (top - ty - th(f)) / 2 + 1, lx = x + (x2 - x + 1) / 2;
			text_centre(b, f, names[i], lx, ly, FALSE, off);
			if (sel && focused(d))
				focus_label(b, f, names[i], lx - text_w(f, names[i]) / 2, ly);
		}
}

/* ── images, feedback ─────────────────────────────────────────────────── */

static void m6_desktop_icon(BITMAP *b, DIALOG *d) {
	/* the name may be wider than the icon's object (it spills, as in the Finder) */
	icon_with_name(b, d->dp, d->dp2, d->x + d->w / 2, d->y, d->w + 24, selected(d), disabled(d));
}

/* [HIG] Balloon Help: a 1 px round rect, Geneva text */
static void m6_tooltip(BITMAP *b, DIALOG *d) {
	gui_round_rectfill(b, d->x, d->y, d->w, d->h, 6, paper());
	gui_round_rect(b, d->x, d->y, d->w, d->h, 6, ink());
	if (d->dp)
		gui_wrap_text(b, GUI_FONT_SMALL, d->dp, d->x + 2, d->y + 1, d->w - 4, d->h - 2, 0, ink(), TRUE, TRUE);
}

/* Note (and info), caution, stop: System 6 style text art (ui_mac6.h) */
static void m6_alert_icon(BITMAP *b, int kind, int x, int y) {
	BITMAP *icon = kind == GUI_ALERT_STOP ? alert_art[2] : kind == GUI_ALERT_CAUTION ? alert_art[1] : alert_art[0];
	mono_icon(b, icon, x, y, ICON_NORMAL);
}

/* [RM] Resources/Cursors/AppleSystem6, halved to 1x. Hot spots: the
 * manifest's (1, 1) for the arrow; the I-beam and the watch are centred. */
static void m6_cursor(BITMAP *b, int kind, int x, int y) {
	if (kind == GUI_CURSOR_BUSY && cur_wait) {
		int frame = (gui_time_ms / 100) % 7; /* 7 frames, 0.1 s (manifest) */
		BITMAP *sub = create_sub_bitmap(cur_wait, 0, frame * 16, 11, 16);
		gui_draw_alpha(b, sub, x - 5, y - 8);
		destroy_bitmap(sub);
	} else if (kind == GUI_CURSOR_IBEAM && cur_ibeam)
		gui_draw_alpha(b, cur_ibeam, x - 3, y - 8);
	else if (cur_arrow)
		gui_draw_alpha(b, cur_arrow, x - 1, y - 1);
}

GUI_THEME gui_theme_mac6 = {
	.name = "mac6",
	.title = "Mac OS 6",
	.load = mac6_load,
	.unload = mac6_unload,
	.clear = m6_clear,
	.desktop = m6_desktop,
	.box = m6_box,
	.shadow_box = m6_shadow_box,
	.panel = m6_panel,
	.groupbox = m6_groupbox,
	.separator = m6_separator,
	.window = m6_window,
	.window_part = m6_window_part,
	.dialog_frame = m6_dialog_frame,
	.statusbar = m6_statusbar,
	.menu_bar = m6_menu_bar,
	.menu_popup = m6_menu_popup,
	.menu_item = m6_menu_item,
	.button = m6_button,
	.toggle = m6_toggle,
	.icon = m6_icon,
	.icon_button = m6_icon_button,
	.bevel_button = m6_bevel_button,
	.switch_ = m6_switch,
	.check = m6_check,
	.radio = m6_radio,
	.popup = m6_popup,
	.stepper = m6_stepper,
	.text = m6_text,
	.edit = m6_edit,
	.textbox = m6_textbox,
	.list = m6_list,
	.icon_list = m6_icon_list,
	.tree = m6_tree,
	.slider = m6_slider,
	.scrollbar = m6_scrollbar,
	.progress = m6_progress,
	.tabs = m6_tabs,
	.desktop_icon = m6_desktop_icon,
	.tooltip = m6_tooltip,
	.alert_icon = m6_alert_icon,
	.cursor = m6_cursor,
};
