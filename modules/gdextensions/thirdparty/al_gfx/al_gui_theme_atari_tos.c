/*
 * al_gui_theme_atari_tos.c - the "atari_tos" theme: the Atari TOS 4.04 GEM
 * desktop (Falcon030), built on ui_tos.h (shared with demos/demo6.c).
 *
 * Where each look comes from:
 *   [demo6]  drawn with demo6's GEM code, to RetroMac's AtariTOS404
 *            measurements: window gadgets (closer, fuller, mover, info line,
 *            arrows, sliders, sizer), the menu bar and pulldowns (tick, dashed
 *            separator, stippled disabled items), the dialog box, buttons
 *            (3 px default border, inverted when selected), desktop icons and
 *            their 72x8 labels, the desktop colour, the VGA 8x16 system font
 *            and the 6x6 label font.
 *   [AES]    built from GEM AES object types and states (G_BOX, G_BUTTON,
 *            G_FTEXT / G_FBOXTEXT, G_ICON; SELECTED = inverted, CROSSED,
 *            CHECKED, OUTLINED, SHADOWED, DISABLED = 50% stipple) and TOS 4's
 *            3D face colours: everything GEM itself never had.
 *
 * GEM has no focus ring; keyboard focus is shown as a dotted rectangle, as
 * the later AES versions (MagiC, N.AES) did for keyboard-driven dialogs.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_tos.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

static int ugetat(const char *s, int i) { return ugetc(s + uoffset(s, i)); }

#define M (gui_theme_atari_tos.m)
#define TH 16 /* system font height */

static TosRect R(const DIALOG *d) { return tos_rc(d->x, d->y, d->w, d->h); }
static int disabled(const DIALOG *d) { return (d->flags & D_DISABLED) != 0; }
static int focused(const DIALOG *d) { return (d->flags & D_GOTFOCUS) != 0; }

/* [AES] DISABLED: half the pixels of the object's text turned to its
 * background, the same stipple GEM uses for dimmed menu entries. */
static void dim(BITMAP *b, int x, int y, int w, int h, int paper) { tos_checker(b, tos_rc(x, y, w, h), paper); }

/* Keyboard focus: a dotted rectangle (one pixel in two). */
static void focus_rect(BITMAP *b, int x1, int y1, int x2, int y2, int ink) {
	for (int x = x1; x <= x2; x++)
		if (((x + y1) & 1) == 0) {
			putpixel(b, x, y1, ink);
			putpixel(b, x, y2, ink);
		}
	for (int y = y1; y <= y2; y++)
		if (((x1 + y) & 1) == 0) {
			putpixel(b, x1, y, ink);
			putpixel(b, x2, y, ink);
		}
}

/* Text in the current font ('&' underlines a shortcut). */
static int text(BITMAP *b, const char *s, int x, int y, int c) { return gui_textout_ex(b, s, x, y, c, -1, FALSE); }
static int text_c(BITMAP *b, const char *s, int cx, int y, int c) { return gui_textout_ex(b, s, cx, y, c, -1, TRUE); }

/* '&' markers removed (GEM menus show shortcuts as text at the right only). */
static void strip_amp(char *dst, int size, const char *s) {
	int n = 0;
	for (; *s && n < size - 1; s++) {
		if (*s == '&') {
			if (s[1] != '&')
				continue;
			s++;
		}
		dst[n++] = *s;
	}
	dst[n] = 0;
}

/* SHADOWED: a 2 px black shadow right and below, inside r. Returns the box. */
static TosRect shadowed(BITMAP *b, TosRect r, int face) {
	TosRect box = tos_rc(r.x, r.y, r.w - 2, r.h - 2);
	tos_fill(b, tos_rc(r.x + 2, r.y + 2, r.w - 2, r.h - 2), TOS_BLACK);
	tos_fill(b, box, face);
	tos_outline(b, box, 1);
	return box;
}

/* Inverts the colours of the pixels of a sprite drawn at (x, y): GEM draws a
 * SELECTED icon with its mask black and its data white. */
static void invert_sprite(BITMAP *b, BITMAP *spr, int x, int y) {
	for (int j = 0; j < spr->h; j++)
		for (int i = 0; i < spr->w; i++) {
			if (geta32(getpixel(spr, i, j)) <= 128)
				continue;
			int c = getpixel(b, x + i, y + j);
			if (c >= 0)
				putpixel(b, x + i, y + j, makecol(255 - getr(c), 255 - getg(c), 255 - getb(c)));
		}
}

/* A vga 8x16 glyph at `scale` (alert icon marks). */
static void big_char(BITMAP *b, int ch, int x, int y, int scale, int c) {
	BITMAP *g = create_bitmap_ex(32, 8, 16);
	char s[2] = {(char)ch, 0};
	clear_to_color(g, 0);
	textout_ex(g, TOS_FONT, s, 0, 0, makecol32(255, 255, 255), -1);
	for (int j = 0; j < 16; j++)
		for (int i = 0; i < 8; i++)
			if (getpixel(g, i, j) != 0)
				rectfill(b, x + i * scale, y + j * scale, x + (i + 1) * scale - 1, y + (j + 1) * scale - 1, c);
	destroy_bitmap(g);
}

/* ── load ─────────────────────────────────────────────────────────────── */

static void tos_load(GUI_THEME *t) {
	if (!t->loaded)
		tos_init();
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = TOS_FONT; /* ST high / TT medium: 8x16 for menus and dialogs */
		t->fonts[i].aa = NULL;
		t->fonts[i].y_offset = 0;
	}
	t->fonts[GUI_FONT_SMALL].font = TOS_SMALL; /* the 6x6 icon label font */

	t->c.fg = TOS_BLACK;
	t->c.bg = TOS_WHITE;
	t->c.mg = TOS_SHADE;
	t->c.text = TOS_BLACK;
	t->c.text_disabled = TOS_SHADE;
	t->c.face = TOS_FACE;
	t->c.light = TOS_WHITE;
	t->c.shadow = TOS_SHADE;
	t->c.dark = TOS_BLACK;
	t->c.field = TOS_WHITE;
	t->c.field_text = TOS_BLACK;
	t->c.select = TOS_BLACK;
	t->c.select_text = TOS_WHITE;
	t->c.desktop = TOS_DESK;
	t->c.window = TOS_FACE;
	t->c.title = TOS_FACE;
	t->c.title_text = TOS_BLACK;
	t->c.accent = TOS_BLACK;

	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = 1;
	/* [demo6] bar 19 (18 white + 1 black), 16 px rows, titles with a space
	 * either side from x = 16 after the "Desk" title, pulldowns hang from
	 * the bar's black line with a 1 px border: two cells for the tick, the
	 * text and three cells to spare */
	m->menu_bar_h = TOS_BAR_H;
	m->menu_item_h = TOS_ROW_H;
	m->menu_sep_h = TOS_ROW_H;
	m->menu_bar_pad = 2 * TOS_CHAR_W;
	m->menu_pad = 5 * TOS_CHAR_W;
	m->menu_child_w = 2 * TOS_CHAR_W;
	m->menu_frame = 1;
	m->menu_frame_extra = 0;
	m->menu_bar_x0 = 16 + tos_menu_title_w("Desk");
	m->menu_drop_dx = 0;
	m->menu_drop_dy = -1;
	m->menu_sub_dx = 1;
	m->menu_sub_dy = -1;
	m->button_h = 24;
	m->button_pad = 2 * TOS_CHAR_W;
	m->check_h = 18;
	m->edit_h = 20;
	m->edit_pad = 4;
	m->textbox_pad = 4;
	m->row_h = TOS_ROW_H;
	m->list_pad = 2;
	m->scroll_w = 20;     /* dialog scroll bars: the window gadgets at 20 px */
	m->scroll_arrow = 19; /* arrow boxes share their line with the track */
	m->scroll_min_thumb = 16;
	m->scroll_inset = 0;
	m->icon_cell_w = TOS_CELL_W;
	m->icon_cell_h = TOS_CELL_H;
	m->tree_indent = 16;
	m->slider_handle = 20;
	m->slider_h = 20;
	m->progress_h = 20;
	m->stepper_w = 16;
	m->popup_h = 22;
	m->title_h = TOS_GADGET;
	m->frame = 1;
	m->statusbar_h = 22;
	m->tab_h = 22;
	m->tab_pad = 8;
	m->tab_overlap = 1;
	m->groupbox_top = TH;
	m->alert_style = GUI_ALERT_STYLE_ICON;
	m->alert_button_order = 1; /* GEM form_alert: buttons in reading order */
	m->alert_pad = 16;
	m->alert_icon = 32;
	m->alert_button_w = 74; /* demo6's OK button */
	m->alert_button_h = 24;
	m->spacing = 8;
	m->margin = 8;
}

static void tos_unload(GUI_THEME *t) {
	(void)t;
	tos_exit();
}

/* ── surfaces ─────────────────────────────────────────────────────────── */

static void a_clear(BITMAP *b, DIALOG *d) {
	(void)d;
	clear_to_color(b, TOS_DESK);
}

/* [demo6] the Falcon desktop's solid blue; patterns/pictures as given */
static void a_desktop(BITMAP *b, DIALOG *d) {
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
			rectfill(b, d->x, d->y, x2, y2, TOS_DESK);
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
			break;
		default: rectfill(b, d->x, d->y, x2, y2, TOS_DESK);
	}
}

/* [AES] G_BOX: the grey 3D face with a 1 px black border */
static void a_box(BITMAP *b, DIALOG *d) {
	tos_fill(b, R(d), TOS_FACE);
	tos_outline(b, R(d), 1);
}

/* [AES] G_BOX with SHADOWED */
static void a_shadow_box(BITMAP *b, DIALOG *d) { shadowed(b, R(d), TOS_FACE); }

static void a_panel(BITMAP *b, DIALOG *d) {
	TosRect r = R(d);
	switch (d->d1) {
		case GUI_PANEL_RAISED: tos_gadget(b, r); break;   /* [demo6] a gadget face */
		case GUI_PANEL_INSET:                             /* [AES] G_FBOXTEXT field */
			tos_fill(b, r, TOS_WHITE);
			tos_outline(b, r, 1);
			break;
		case GUI_PANEL_INVERTED: tos_fill(b, r, TOS_BLACK); break; /* SELECTED */
		default: a_box(b, d);
	}
}

/* [AES] a G_BOX frame with its caption cut into the top line (as XControl
 * and MagiC group boxes) */
static void a_groupbox(BITMAP *b, DIALOG *d) {
	int top = d->y + TH / 2;
	tos_outline(b, tos_rc(d->x, top, d->w, d->h - TH / 2), 1);
	if (d->dp && ugetc(d->dp)) {
		int w = gui_strlen(d->dp);
		tos_fill(b, tos_rc(d->x + 6, d->y, w + 4, TH), TOS_FACE);
		text(b, d->dp, d->x + 8, d->y, TOS_BLACK);
		if (disabled(d))
			dim(b, d->x + 8, d->y, w, TH, TOS_FACE);
	}
}

/* [demo6] the dashed rule of the Desktop Info dialog (vertical: the same
 * dashes turned) */
static void a_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h)
		tos_dash_rule(b, d->x, d->x + d->w, d->y + d->h / 2 - 1);
	else
		for (int y = d->y; y + 8 <= d->y + d->h; y += 8)
			for (int c = 1; c <= 6; c++)
				putpixel(b, d->x + d->w / 2 - 1 + (c + 1) % 2, y + c, TOS_BLACK);
}

/* ── windows [demo6] ──────────────────────────────────────────────────── */

typedef struct {
	TosWindow L;
	TosRect help; /* not GEM: a "?" gadget left of the others, if asked for */
	int collapsed;
} Win;

static void win_layout(const DIALOG *d, Win *w) {
	int f = d->d1, parts = TOS_W_NAME;
	w->collapsed = d->d2 > 0;
	if (f & GUI_WIN_CLOSE) parts |= TOS_W_CLOSER;
	if (f & (GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE)) parts |= TOS_W_FULLER;
	if (f & (GUI_WIN_COLLAPSE | GUI_WIN_MINIMIZE)) parts |= TOS_W_SMALLER;
	if (!w->collapsed) {
		if (d->dp2) parts |= TOS_W_INFO;
		if (f & GUI_WIN_GROW) parts |= TOS_W_SIZER;
		if (f & GUI_WIN_SCROLLS) parts |= TOS_W_VSLIDE | TOS_W_HSLIDE;
	}
	tos_window_layout(&w->L, tos_rc(d->x, d->y, d->w, w->collapsed ? TOS_GADGET : d->h), parts);
	w->help = tos_rc(0, 0, 0, 0);
	if (f & GUI_WIN_HELP) {
		TosRect *t = &w->L.title_bar;
		w->help = tos_rc(t->x + t->w - TOS_GADGET, t->y, TOS_GADGET, TOS_GADGET);
		t->w -= TOS_GADGET - 1;
	}
}

static int put_rect(TosRect r, int *x, int *y, int *w, int *h) {
	*x = r.x;
	*y = r.y;
	*w = r.w;
	*h = r.h;
	return r.w > 0 && r.h > 0;
}

static int a_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	Win W;
	win_layout(d, &W);
	switch (part) {
		case GUI_PART_CLIENT: return !W.collapsed && put_rect(W.L.content, x, y, w, h);
		case GUI_PART_TITLE: return put_rect(W.L.title_bar, x, y, w, h);
		case GUI_PART_CLOSE: return (d->d1 & GUI_WIN_CLOSE) && put_rect(W.L.close_box, x, y, w, h);
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
			return (d->d1 & (part == GUI_PART_ZOOM ? GUI_WIN_ZOOM : GUI_WIN_MAXIMIZE)) && put_rect(W.L.full_box, x, y, w, h);
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE:
			return (d->d1 & (part == GUI_PART_COLLAPSE ? GUI_WIN_COLLAPSE : GUI_WIN_MINIMIZE)) &&
			       put_rect(W.L.small_box, x, y, w, h);
		case GUI_PART_HELP: return put_rect(W.help, x, y, w, h);
		case GUI_PART_GROW: return (W.L.parts & TOS_W_SIZER) && put_rect(W.L.size_box, x, y, w, h);
		case GUI_PART_INFO: return (W.L.parts & TOS_W_INFO) && put_rect(W.L.info_line, x, y, w, h);
	}
	return 0;
}

static void a_window(BITMAP *b, DIALOG *d, int pressed) {
	Win W;
	int active = !(d->flags & D_INACTIVE);
	int wp = TOS_WP_NONE;
	switch (pressed) {
		case GUI_PART_CLOSE: wp = TOS_WP_CLOSE; break;
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE: wp = TOS_WP_FULL; break;
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE: wp = TOS_WP_SMALL; break;
		case GUI_PART_GROW: wp = TOS_WP_SIZE; break;
	}
	win_layout(d, &W);
	/* "empty" GEM sliders (GUI_WIN_SCROLLS): the thumb fills the track */
	tos_window(b, &W.L, d->dp, d->dp2, active, 1.0f, 0.0f, 1.0f, 0.0f, wp);
	if (W.help.w > 0) {
		tos_gadget_state(b, W.help, pressed == GUI_PART_HELP);
		tos_text(b, "?", tos_mid_x(W.help) - 3, W.help.y + 3, active ? TOS_BLACK : TOS_WHITE);
	}
	/* [AES] window dialogs (TOS 4's XControl, form windows) show the grey
	 * face in the work area; file windows paint it white themselves */
	if (!W.collapsed)
		tos_fill(b, W.L.content, TOS_FACE);
}

/* [demo6] the dialog box: grey edge, white/shade bevel and three black lines */
static void a_dialog_frame(BITMAP *b, DIALOG *d) {
	TosRect r = R(d);
	tos_dialog_box(b, r);
	if (d->dp && ugetc(d->dp)) { /* a heading line with the dashed rule under it */
		text_c(b, d->dp, tos_mid_x(r), r.y + 8, TOS_BLACK);
		tos_dash_rule(b, r.x + 8, r.x + r.w - 8, r.y + 8 + TH + 2);
	}
}

/* [demo6] the info line: white, black line along the top; tab-separated
 * fields are split by a vertical line */
static void a_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *f, *last;
	int x = d->x + 8, y = d->y + (d->h - TH) / 2;
	tos_fill(b, R(d), TOS_WHITE);
	tos_fill(b, tos_rc(d->x, d->y, d->w, 1), TOS_BLACK);
	if (!d->dp)
		return;
	ustrzcpy(buf, sizeof(buf), d->dp);
	for (f = ustrtok_r(buf, "\t", &last); f; f = ustrtok_r(NULL, "\t", &last)) {
		if (x > d->x + 8) {
			vline(b, x - 8, d->y + 1, d->y + d->h - 1, TOS_BLACK);
		}
		x += text(b, f, x, y, disabled(d) ? TOS_SHADE : TOS_BLACK) + 16;
	}
}

/* ── menus [demo6] ────────────────────────────────────────────────────── */

/* The bar, with GEM's "Desk" title first (the menu's own titles follow it,
 * from menu_bar_x0). */
static void a_menu_bar(BITMAP *b, int x, int y, int w, int h) {
	tos_fill(b, tos_rc(x, y, w, h - 1), TOS_WHITE);
	tos_fill(b, tos_rc(x, y + h - 1, w, 1), TOS_BLACK);
	tos_menu_title(b, x + 16, y, "Desk", 0);
}

static void a_menu_popup(BITMAP *b, int x, int y, int w, int h) { tos_menu_box(b, tos_rc(x, y, w, h)); }

static void a_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel) {
	char buf[256], *tab;
	int dimmed = (m->flags & D_DISABLED) != 0;
	TosRect r = tos_rc(x, y, w, h);
	if (bar) {
		strip_amp(buf, sizeof(buf), m->text);
		if (sel && !dimmed)
			tos_fill(b, tos_rc(x + 1, y, w - 2, h), TOS_BLACK);
		tos_text(b, buf, x + TOS_CHAR_W, y, sel && !dimmed ? TOS_WHITE : TOS_BLACK);
		if (dimmed)
			tos_checker(b, r, TOS_WHITE);
		return;
	}
	if (!ugetc(m->text)) {
		tos_dash_rule(b, x, x + w, y + 6); /* GEM's "-------" entry */
		return;
	}
	strip_amp(buf, sizeof(buf), m->text);
	tab = strchr(buf, '\t');
	if (tab)
		*tab++ = 0;
	tos_menu_row(b, r, buf, (m->flags & D_SELECTED) != 0, 0, sel && !dimmed);
	int ink = (sel && !dimmed) ? TOS_WHITE : TOS_BLACK;
	if (tab) /* keyboard shortcut, right-aligned with a cell to spare */
		tos_text(b, tab, x + w - tos_text_w(tab) - TOS_CHAR_W, y, ink);
	if (m->child) /* AES 4 submenu: the hollow arrow pointing right */
		tos_arrow(b, tos_rc(x + w - 16, y, 16, h), 3, ink);
	if (dimmed)
		tos_checker(b, r, TOS_WHITE);
}

/* ── buttons ──────────────────────────────────────────────────────────── */

/* [demo6] G_BUTTON: 1 px black border (3 px for the DEFAULT one) round a
 * raised face, inverted when SELECTED; [AES] DISABLED stipples the text */
static void a_button(BITMAP *b, DIALOG *d) {
	TosRect r = R(d);
	int sel = (d->flags & D_SELECTED) != 0, lw = tos_button_border(d->flags & D_DEFAULT);
	int ink = tos_button_frame(b, r, d->flags & D_DEFAULT, sel);
	int ty = tos_mid_y(r) - TH / 2;
	if (d->dp) {
		int tw = gui_strlen(d->dp);
		text_c(b, d->dp, tos_mid_x(r), ty, ink);
		if (disabled(d))
			dim(b, tos_mid_x(r) - tw / 2, ty, tw, TH + 1, sel ? TOS_BLACK : TOS_FACE);
	}
	if (focused(d))
		focus_rect(b, r.x + lw + 2, r.y + lw + 2, r.x + r.w - lw - 3, r.y + r.h - lw - 3, ink);
}

/* [AES] a G_BUTTON holding a G_ICON: SELECTED inverts face and icon */
static void a_icon_button(BITMAP *b, DIALOG *d) {
	DIALOG t = *d;
	BITMAP *icon = d->dp;
	int sel = (d->flags & D_SELECTED) != 0;
	t.dp = NULL;
	a_button(b, &t);
	int lw = d->dp2 ? gui_strlen(d->dp2) + 4 : 0;
	int iw = icon ? icon->w : 0;
	int x = d->x + (d->w - iw - lw) / 2;
	if (icon) {
		int iy = d->y + (d->h - icon->h) / 2;
		gui_draw_alpha(b, icon, x, iy);
		if (sel)
			invert_sprite(b, icon, x, iy);
		if (disabled(d))
			dim(b, x, iy, icon->w, icon->h, sel ? TOS_BLACK : TOS_FACE);
	}
	if (d->dp2) {
		text(b, d->dp2, x + iw + 4, d->y + (d->h - TH) / 2, sel ? TOS_WHITE : TOS_BLACK);
		if (disabled(d))
			dim(b, x + iw + 4, d->y + (d->h - TH) / 2, lw, TH, sel ? TOS_BLACK : TOS_FACE);
	}
}

/* [demo6] a window gadget used as a square button (icon over label):
 * raised, sunken while held, inverted when SELECTED */
static void a_bevel_button(BITMAP *b, DIALOG *d) {
	TosRect r = R(d);
	BITMAP *icon = d->dp2;
	int sel = (d->flags & D_SELECTED) != 0;
	tos_outline(b, r, 1);
	if (sel)
		tos_fill(b, tos_inset(r, 1), TOS_BLACK);
	else if (d->flags & D_PRESSED)
		tos_sunken(b, tos_inset(r, 1));
	else
		tos_raised(b, tos_inset(r, 1));
	int ink = sel ? TOS_WHITE : TOS_BLACK, paper = sel ? TOS_BLACK : TOS_FACE;
	int ty = r.y + (r.h - TH) / 2;
	if (icon) {
		int iy = r.y + (r.h - icon->h - (d->dp ? TH + 2 : 0)) / 2, ix = r.x + (r.w - icon->w) / 2;
		gui_draw_alpha(b, icon, ix, iy);
		if (sel)
			invert_sprite(b, icon, ix, iy);
		ty = iy + icon->h + 2;
	}
	if (d->dp) {
		int tw = gui_strlen(d->dp);
		text_c(b, d->dp, tos_mid_x(r), ty, ink);
		if (disabled(d))
			dim(b, tos_mid_x(r) - tw / 2, ty, tw, TH, paper);
	}
	if (focused(d))
		focus_rect(b, r.x + 3, r.y + 3, r.x + r.w - 4, r.y + r.h - 4, ink);
}

/* [AES] a two-position slider object: a 32x16 G_BOX track (white off,
 * black on) with a raised gadget knob, label to the right */
static void a_switch(BITMAP *b, DIALOG *d) {
	int on = (d->flags & D_SELECTED) != 0;
	int tw = 32, h = 16, y = d->y + (d->h - h) / 2;
	TosRect track = tos_rc(d->x, y, tw, h);
	tos_fill(b, track, on ? TOS_BLACK : TOS_WHITE);
	if (!on)
		tos_checker(b, tos_inset(track, 1), TOS_SHADE);
	tos_outline(b, track, 1);
	tos_gadget(b, tos_rc(on ? d->x + tw - h : d->x, y, h, h));
	if (disabled(d))
		dim(b, d->x, y, tw, h, TOS_FACE);
	if (d->dp) {
		int tx = d->x + tw + 6, ty = d->y + (d->h - TH) / 2;
		int w = text(b, d->dp, tx, ty, TOS_BLACK);
		if (disabled(d))
			dim(b, tx, ty, w, TH, TOS_FACE);
		if (focused(d))
			focus_rect(b, tx - 2, ty - 1, tx + w + 1, ty + TH, TOS_BLACK);
	} else if (focused(d))
		focus_rect(b, d->x - 2, y - 2, d->x + tw + 1, y + h + 1, TOS_BLACK);
}

/* d_icon_proc: the bitmap stretched to the object; [AES] G_ICON SELECTED
 * shows it inverted (or dp2, if given), DISABLED stippled (or dp3) */
static void a_icon(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int sel = (d->flags & D_SELECTED) != 0;
	if (d->dp2 && sel)
		img = d->dp2;
	if (d->dp3 && disabled(d))
		img = d->dp3;
	if (img)
		stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
	else
		tos_fill(b, R(d), TOS_WHITE);
	if (sel && !d->dp2)
		for (int y = d->y; y < d->y + d->h; y++)
			for (int x = d->x; x < d->x + d->w; x++) {
				int c = getpixel(b, x, y);
				if (c >= 0)
					putpixel(b, x, y, makecol(255 - getr(c), 255 - getg(c), 255 - getb(c)));
			}
	if (disabled(d) && !d->dp3)
		dim(b, d->x, d->y, d->w, d->h, TOS_FACE);
	tos_outline(b, R(d), 1);
	if (focused(d))
		focus_rect(b, d->x + 2, d->y + 2, d->x + d->w - 3, d->y + d->h - 3, sel ? TOS_WHITE : TOS_BLACK);
}

/* ── choices ──────────────────────────────────────────────────────────── */

/* Label of a check/radio row: returns its x after drawing. */
static void choice_label(BITMAP *b, DIALOG *d, int x, int y) {
	if (!d->dp)
		return;
	int w = text(b, d->dp, x, y, TOS_BLACK);
	if (disabled(d))
		dim(b, x, y, w, TH, TOS_FACE);
	if (focused(d))
		focus_rect(b, x - 2, y - 1, x + w + 1, y + TH, TOS_BLACK);
}

#define CHECK_SZ 14

/* [AES] a small white G_BOX: CROSSED when on (the X GEM draws across a
 * crossed object), a stippled fill when mixed */
static void a_check(BITMAP *b, DIALOG *d) {
	int ty = d->y + (d->h - TH) / 2, by = d->y + (d->h - CHECK_SZ) / 2;
	int lw = (d->d1 || !d->dp) ? 0 : gui_strlen(d->dp) + 6;
	int bx = d->x + lw;
	TosRect box = tos_rc(bx, by, CHECK_SZ, CHECK_SZ);
	tos_fill(b, box, TOS_WHITE);
	tos_outline(b, box, 1);
	if (d->flags & D_MIXED)
		tos_checker(b, tos_inset(box, 3), TOS_BLACK);
	else if (d->flags & D_SELECTED)
		for (int i = 3; i < CHECK_SZ - 3; i++) {
			hline(b, bx + i - 1, by + i, bx + i, TOS_BLACK);
			hline(b, bx + CHECK_SZ - 1 - i, by + i, bx + CHECK_SZ - i, TOS_BLACK);
		}
	if (disabled(d))
		dim(b, bx + 1, by + 1, CHECK_SZ - 2, CHECK_SZ - 2, TOS_WHITE);
	choice_label(b, d, d->d1 || !d->dp ? bx + CHECK_SZ + 6 : d->x, ty);
}

static const char *const radio_ring[] = {
	"    #####    ", "  ##.....##  ", " #.........# ", " #.........# ", "#...........#", "#...........#",
	"#...........#", "#...........#", "#...........#", " #.........# ", " #.........# ", "  ##.....##  ",
	"    #####    "};
static const char *const radio_dot[] = {" ### ", "#####", "#####", "#####", " ### "};

/* [AES] radio buttons: a round white button, the dot when SELECTED
 * (d2 = 1: a square G_BOX that inverts its centre) */
static void a_radio(BITMAP *b, DIALOG *d) {
	int ty = d->y + (d->h - TH) / 2, by = d->y + (d->h - 13) / 2;
	if (d->d2 == 1) {
		TosRect box = tos_rc(d->x, by, 13, 13);
		tos_fill(b, box, TOS_WHITE);
		tos_outline(b, box, 1);
		if (d->flags & D_SELECTED)
			tos_fill(b, tos_inset(box, 3), TOS_BLACK);
	} else {
		TOS_ART2(b, radio_ring, d->x, by, TOS_BLACK, TOS_WHITE);
		if (d->flags & D_SELECTED)
			TOS_ART(b, radio_dot, d->x + 4, by + 4, TOS_BLACK);
	}
	if (disabled(d))
		dim(b, d->x + 1, by + 1, 11, 11, TOS_WHITE);
	choice_label(b, d, d->x + 13 + 7, ty);
}

/* [AES] AES 3.3 popup: a SHADOWED white G_BOXTEXT, inverted while open,
 * with the hollow down arrow of the window gadgets */
static void a_popup(BITMAP *b, DIALOG *d, const char *s) {
	int sel = (d->flags & D_SELECTED) != 0;
	TosRect box = shadowed(b, R(d), sel ? TOS_BLACK : TOS_WHITE);
	int ink = sel ? TOS_WHITE : TOS_BLACK;
	int ty = box.y + (box.h - TH) / 2;
	char buf[256];
	strip_amp(buf, sizeof(buf), s ? s : "");
	gui_theme_text_fit(b, GUI_FONT_CONTROL, buf, box.x + 6, ty, box.w - 28, ink);
	tos_arrow(b, tos_rc(box.x + box.w - 18, box.y, 16, box.h), 1, ink);
	if (disabled(d))
		dim(b, box.x + 1, box.y + 1, box.w - 2, box.h - 2, sel ? TOS_BLACK : TOS_WHITE);
	if (focused(d))
		focus_rect(b, box.x + 2, box.y + 2, box.x + box.w - 22, box.y + box.h - 3, ink);
}

/* [AES] a G_FBOXTEXT number with two small gadget arrows stacked at the
 * right (the upper one counts up) */
static void a_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	int sw = M.stepper_w, ax = d->x + d->w - sw, mid = d->y + d->h / 2;
	TosRect field = tos_rc(d->x, d->y, d->w - sw + 1, d->h);
	tos_fill(b, field, TOS_WHITE);
	tos_outline(b, field, 1);
	TosRect up = tos_rc(ax, d->y, sw, mid - d->y + 1), down = tos_rc(ax, mid, sw, d->y + d->h - mid);
	int ink = disabled(d) ? TOS_WHITE : TOS_BLACK;
	tos_gadget_state(b, up, pressed == 1);
	tos_gadget_state(b, down, pressed == 2);
	gui_arrow(b, tos_mid_x(up), tos_mid_y(up), 3, 0, ink);
	gui_arrow(b, tos_mid_x(down), tos_mid_y(down), 3, 1, ink);
	snprintf(buf, sizeof(buf), "%d", d->d2);
	int tw = tos_text_w(buf), tx = ax - 4 - tw, ty = d->y + (d->h - TH) / 2;
	tos_text(b, buf, tx, ty, TOS_BLACK);
	if (disabled(d))
		dim(b, tx, ty, tw, TH, TOS_WHITE);
	if (focused(d))
		focus_rect(b, d->x + 2, d->y + 2, ax - 2, d->y + d->h - 3, TOS_BLACK);
}

/* ── text ─────────────────────────────────────────────────────────────── */

/* [AES] G_STRING / G_TEXT: black, transparent */
static void a_text(BITMAP *b, DIALOG *d, int align, int role) {
	(void)role;
	if (!d->dp)
		return;
	int w = gui_strlen(d->dp), x = d->x;
	if (align == 1)
		x = d->x + d->w / 2 - w / 2;
	else if (align == 2)
		x = d->x + d->w - w;
	text(b, d->dp, x, d->y, TOS_BLACK);
	if (disabled(d))
		dim(b, x, d->y, w, gui_font_height(gui_current_font()), TOS_FACE);
}

/* [AES] G_FBOXTEXT: a white field in a 1 px black box; the GEM text cursor
 * is a thin vertical bar before the character */
static void a_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char buf[16], pw[512];
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	const GUI_FONT *f = gui_current_font();
	int l = ustrlen(s), pad = M.edit_pad, fh = gui_font_height(f);
	int x = d->x + pad, y = d->y + (d->h - fh) / 2, right = d->x + d->w - pad;
	TosRect r = R(d);
	tos_fill(b, r, TOS_WHITE);
	tos_outline(b, r, 1);
	if (l == 0 && d->dp2 && !focused(d)) { /* placeholder: stippled like DISABLED text */
		int w = gui_theme_text_fit(b, GUI_FONT_CONTROL, d->dp2, x, y, d->w - 2 * pad, TOS_BLACK);
		dim(b, x, y, w, fh, TOS_WHITE);
		return;
	}
	set_clip_rect(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2);
	int cx = -1;
	for (int p = first; p <= l; p++) {
		if (p == caret)
			cx = x;
		if (p == l)
			break;
		usetc(buf + usetc(buf, ugetat(s, p)), 0);
		int w = gui_font_width(f, buf);
		if (x + w > right)
			break;
		gui_font_text(b, f, buf, x, y, TOS_BLACK);
		x += w;
	}
	if (disabled(d))
		dim(b, d->x + pad, y, x - d->x - pad, fh, TOS_WHITE);
	if (focused(d) && cx >= 0)
		vline(b, cx - 1, y, y + fh - 1, TOS_BLACK);
	set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
}

/* ── scroll bars and lists ────────────────────────────────────────────── */

/* [demo6] the window slider at dialog size: arrow gadgets, the stippled
 * track and a raised thumb; held parts are drawn sunken */
static void a_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                        int flags, int pressed) {
	int a = M.scroll_arrow, len = vert ? h : w;
	int ink = (flags & D_DISABLED) ? TOS_WHITE : TOS_BLACK;
	TosRect a1 = vert ? tos_rc(x, y, w, a + 1) : tos_rc(x, y, a + 1, h);
	TosRect a2 = vert ? tos_rc(x, y + h - a - 1, w, a + 1) : tos_rc(x + w - a - 1, y, a + 1, h);
	TosRect track = vert ? tos_rc(x, y + a, w, h - 2 * a) : tos_rc(x + a, y, w - 2 * a, h);
	int tlen = len - 2 * a - 1, pos, size;
	tos_track(b, track);
	if (total > visible && !(flags & D_DISABLED)) {
		gui_scrollbar_thumb(tlen, total, MIN(visible, total), offset, &pos, &size);
	} else {
		pos = 0;
		size = tlen;
	}
	TosRect th = vert ? tos_rc(x, y + a + pos, w, size + 1) : tos_rc(x + a + pos, y, size + 1, h);
	tos_gadget_state(b, th, pressed == GUI_SB_THUMB);
	tos_gadget_state(b, a1, pressed == GUI_SB_ARROW1);
	tos_gadget_state(b, a2, pressed == GUI_SB_ARROW2);
	tos_arrow(b, a1, vert ? 0 : 2, ink);
	tos_arrow(b, a2, vert ? 1 : 3, ink);
	if (flags & D_GOTFOCUS)
		focus_rect(b, th.x + 2, th.y + 2, th.x + th.w - 3, th.y + th.h - 3, TOS_BLACK);
}

/* A white G_BOX field with an optional scroll bar at its right edge (the
 * proc hit-tests the bar in the last scroll_w pixels). */
static void field_frame(BITMAP *b, DIALOG *d, int bar, int total, int visible, int offset) {
	tos_outline(b, R(d), 1);
	if (bar)
		a_scrollbar(b, d->x + d->w - M.scroll_w, d->y, M.scroll_w, d->h, TRUE, total, visible, offset,
		            d->flags & D_DISABLED, GUI_SB_NONE);
}

/* [AES] a list: white field, 16 px rows, SELECTED rows inverted */
static void list_rows(BITMAP *b, DIALOG *d, const GUI_LIST *l, int tree) {
	int pad = M.list_pad, right = d->x + d->w - 2 - (l->bar ? M.scroll_w - 1 : 0);
	tos_fill(b, R(d), TOS_WHITE);
	set_clip_rect(b, d->x + 1, d->y + 1, right, d->y + d->h - 2);
	for (int i = 0; i < l->rows && l->offset + i < l->size; i++) {
		int idx = l->offset + i, y = d->y + pad + i * M.row_h;
		int sel = l->sel ? l->sel[idx] : (idx == l->current);
		const char *s;
		int x = d->x + pad + 2, item_dis = 0;
		if (tree) {
			GUI_ITEM *it = l->item(idx, NULL);
			int cx = d->x + pad + it->depth * M.tree_indent;
			s = it->text;
			item_dis = (it->flags & GUI_ITEM_DISABLED) != 0;
			if (it->flags & GUI_ITEM_PARENT) /* the hollow arrow of the window gadgets */
				tos_arrow(b, tos_rc(cx, y, M.tree_indent, M.row_h), (it->flags & GUI_ITEM_EXPANDED) ? 1 : 3,
				          TOS_BLACK);
			x = cx + M.tree_indent + 2;
		} else
			s = l->text(idx, NULL);
		int tw = gui_font_width(gui_current_font(), s);
		int hx = tree ? x - 2 : d->x + 1, hw = tree ? tw + 4 : right - d->x;
		if (sel)
			tos_fill(b, tos_rc(hx, y, hw, M.row_h), TOS_BLACK);
		gui_theme_text_fit(b, GUI_FONT_CONTROL, s, x, y, right - x, sel ? TOS_WHITE : TOS_BLACK);
		if (item_dis || disabled(d))
			dim(b, x, y, tw, M.row_h, sel ? TOS_BLACK : TOS_WHITE);
		if (idx == l->current && focused(d))
			focus_rect(b, hx, y, hx + hw - 1, y + M.row_h - 1, sel ? TOS_WHITE : TOS_BLACK);
	}
	set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
	field_frame(b, d, l->bar, l->size, l->rows, l->offset);
}

static void a_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, FALSE); }
static void a_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, TRUE); }

/* [demo6] a directory window's icon view: 80x51 cells, icon centred over
 * its 72x8 label in the 6x6 font; selected icons inverted, label black */
static void a_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int cw = M.icon_cell_w, ch = M.icon_cell_h;
	int cols = MAX(1, (d->w - 2 * M.list_pad - M.scroll_w) / cw);
	int rows = l->rows, total_rows = (l->size + cols - 1) / cols;
	tos_fill(b, R(d), TOS_WHITE);
	set_clip_rect(b, d->x + 1, d->y + 1, d->x + d->w - 2 - (l->bar ? M.scroll_w - 1 : 0), d->y + d->h - 2);
	for (int r = 0; r < rows + 1; r++)
		for (int c = 0; c < cols; c++) {
			int i = (l->offset + r) * cols + c;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = d->x + M.list_pad + c * cw, y = d->y + M.list_pad + r * ch;
			int sel = l->sel ? l->sel[i] : (i == l->current);
			BITMAP *icon = it->icon ? it->icon : tos_icon_bmp[TOS_IC_TEXT][0];
			int ix = x + (cw - icon->w) / 2, iy = y + 4;
			gui_draw_alpha(b, icon, ix, iy);
			if (sel)
				invert_sprite(b, icon, ix, iy);
			char name[13];
			ustrzcpy(name, sizeof(name), it->text);
			int lx = x + (cw - TOS_LABEL_W) / 2, ly = iy + 32;
			tos_icon_label(b, lx, ly, name, sel);
			if ((it->flags & GUI_ITEM_DISABLED) || disabled(d))
				dim(b, lx, ly, TOS_LABEL_W, TOS_LABEL_H, sel ? TOS_BLACK : TOS_WHITE);
			if (i == l->current && focused(d))
				focus_rect(b, lx - 1, ly - 1, lx + TOS_LABEL_W, ly + TOS_LABEL_H, TOS_BLACK);
		}
	set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
	field_frame(b, d, l->bar, total_rows, rows, l->offset);
}

/* [AES] G_TEXT in a white G_BOX field, word-wrapped */
static void a_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int bar = lines > rows;
	int bw = bar ? M.scroll_w - 1 : 0;
	tos_fill(b, R(d), TOS_WHITE);
	set_clip_rect(b, d->x + 2, d->y + 2, d->x + d->w - 3 - bw, d->y + d->h - 3);
	gui_wrap_text_ex(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w - bw, d->h, offset, TOS_BLACK,
	              !(d->flags & D_SELECTED), TRUE, M.row_h);
	if (disabled(d))
		dim(b, d->x + 1, d->y + 1, d->w - 2 - bw, d->h - 2, TOS_WHITE);
	set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
	field_frame(b, d, bar, lines, rows, offset);
}

/* ── ranges ───────────────────────────────────────────────────────────── */

/* [demo6] the window slider: stippled track, raised thumb (XControl style:
 * the value in the thumb when it fits) */
static void a_slider(BITMAP *b, DIALOG *d, int pos, int handle, int vert) {
	BITMAP *spr = d->dp;
	TosRect r = R(d);
	tos_track(b, r);
	if (focused(d))
		tos_outline(b, r, 2);
	TosRect h = vert ? tos_rc(d->x, d->y + d->h - handle - pos, d->w, handle) : tos_rc(d->x + pos, d->y, handle, d->h);
	if (spr) {
		draw_sprite(b, spr, vert ? d->x + (d->w - spr->w) / 2 : h.x, vert ? h.y : d->y + (d->h - spr->h) / 2);
		return;
	}
	tos_gadget_state(b, h, d->flags & D_PRESSED);
	char buf[16];
	snprintf(buf, sizeof(buf), "%d", d->d2);
	if (tos_text_w(buf) <= h.w - 4 && h.h >= TH + 2)
		tos_text(b, buf, tos_mid_x(h) - tos_text_w(buf) / 2 + 1, tos_mid_y(h) - TH / 2,
		         disabled(d) ? TOS_WHITE : TOS_BLACK);
	if (disabled(d))
		dim(b, h.x + 1, h.y + 1, h.w - 2, h.h - 2, TOS_FACE);
}

/* [AES] a white G_BOX filled black from the left (SELECTED), the
 * percentage drawn in the opposite colour; busy: GEM's diagonal fill
 * pattern scrolling */
static void a_progress(BITMAP *b, DIALOG *d) {
	TosRect r = R(d), in = tos_inset(r, 1);
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	char buf[64];
	tos_fill(b, r, TOS_WHITE);
	if (d->d2 < 0) {
		int phase = (gui_time_ms / 40) % 8;
		set_clip_rect(b, in.x, in.y, in.x + in.w - 1, in.y + in.h - 1);
		for (int y = in.y; y < in.y + in.h; y++)
			for (int x = in.x; x < in.x + in.w; x++)
				if (((x + (in.y + in.h - y) - phase) & 7) < 3)
					putpixel(b, x, y, TOS_BLACK);
		set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
		tos_outline(b, r, 1);
		return;
	}
	int max = MAX(1, d->d1), v = CLAMP(0, d->d2, max);
	int fill = in.w * v / max;
	tos_fill(b, tos_rc(in.x, in.y, fill, in.h), TOS_BLACK);
	tos_outline(b, r, 1);
	const char *label = d->dp;
	if (!label) {
		snprintf(buf, sizeof(buf), "%d%%", 100 * v / max);
		label = buf;
	}
	int tx = d->x + d->w / 2, ty = d->y + (d->h - TH) / 2;
	set_clip_rect(b, in.x + fill, d->y, x2, y2);
	text_c(b, label, tx, ty, TOS_BLACK);
	set_clip_rect(b, d->x, d->y, in.x + fill - 1, y2);
	if (fill > 0)
		text_c(b, label, tx, ty, TOS_WHITE);
	set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
	if (disabled(d))
		dim(b, in.x, in.y, in.w, in.h, TOS_FACE);
}

/* [AES] tabs: raised G_BOXTEXT cards sharing their 1 px lines; the front
 * card joins the raised panel below, the others sit 2 px lower in shade */
static void a_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	int x, y, w, h, top = d->y + M.tab_h - 1;
	TosRect panel = tos_rc(d->x, top, d->w, d->h - M.tab_h + 1);
	tos_gadget(b, panel);
	for (int pass = 0; pass < 2; pass++) /* the front card last */
		for (int i = 0; names && names[i]; i++) {
			if (!gui_tab_rect(d, i, &x, &y, &w, &h))
				break;
			int sel = i == d->d1, dis = (d->d2 >> i) & 1;
			if (sel != pass)
				continue;
			int ty = sel ? y : y + 2;
			TosRect card = tos_rc(x, ty, w, top - ty + 1);
			tos_outline(b, card, 1);
			if (sel) {
				TosRect face = tos_rc(x + 1, ty + 1, w - 2, top - ty + 1);
				tos_fill(b, face, TOS_FACE);
				tos_fill(b, tos_rc(face.x, face.y, face.w, 1), TOS_WHITE);
				tos_fill(b, tos_rc(face.x, face.y, 1, face.h), TOS_WHITE);
				tos_fill(b, tos_rc(face.x + face.w - 1, face.y + 1, 1, face.h - 1), TOS_SHADE);
			} else
				tos_fill(b, tos_inset(card, 1), TOS_SHADE);
			int tw = gui_strlen(names[i]), tx = x + (w - tw) / 2, tyy = ty + (top - ty - TH) / 2 + 1;
			text(b, names[i], tx, tyy, TOS_BLACK);
			if (dis || disabled(d))
				dim(b, tx, tyy, tw, TH, sel ? TOS_FACE : TOS_SHADE);
			if (sel && focused(d))
				focus_rect(b, tx - 2, tyy - 1, tx + tw + 1, tyy + TH, TOS_BLACK);
		}
}

/* ── images, feedback ─────────────────────────────────────────────────── */

/* [demo6] a desktop icon: picture over the white 72x8 label; selected:
 * the picture inverted (GEM's SELECTED icon) and the label black */
static void a_desktop_icon(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp ? (BITMAP *)d->dp : tos_icon_bmp[TOS_IC_TEXT][0];
	int sel = (d->flags & D_SELECTED) != 0;
	int ix = d->x + (d->w - icon->w) / 2;
	gui_draw_alpha(b, icon, ix, d->y);
	if (sel)
		invert_sprite(b, icon, ix, d->y);
	if (d->dp2) {
		char name[13];
		ustrzcpy(name, sizeof(name), d->dp2);
		int lw = MIN(TOS_LABEL_W, d->w), lx = d->x + (d->w - lw) / 2, ly = d->y + icon->h;
		if (lw == TOS_LABEL_W)
			tos_icon_label(b, lx, ly, name, sel);
		else {
			tos_fill(b, tos_rc(lx, ly, lw, TOS_LABEL_H), sel ? TOS_BLACK : TOS_WHITE);
			tos_small_text(b, name, lx + 1, ly + 1, sel ? TOS_WHITE : TOS_BLACK);
		}
	}
}

/* [AES] BubbleGEM-style help: a white SHADOWED box, wrapped system font */
static void a_tooltip(BITMAP *b, DIALOG *d) {
	TosRect box = shadowed(b, R(d), TOS_WHITE);
	if (d->dp)
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, box.x, box.y, box.w + 2, box.h + 2, 0, TOS_BLACK, TRUE, TRUE);
}

/* GEM's form_alert icons: NOTE (!), WAIT (?) and STOP, white on black
 * plates with a white inner line. CAUTION uses NOTE, INFO uses WAIT. */
static void a_alert_icon(BITMAP *b, int kind, int x, int y) {
	if (kind == GUI_ALERT_STOP) {
		int o[16] = {x + 9, y, x + 22, y, x + 31, y + 9, x + 31, y + 22, x + 22, y + 31, x + 9, y + 31, x, y + 22, x, y + 9};
		int in[16] = {x + 10, y + 2, x + 21, y + 2, x + 29, y + 10, x + 29, y + 21,
		              x + 21, y + 29, x + 10, y + 29, x + 2, y + 21, x + 2, y + 10};
		polygon(b, 8, o, TOS_BLACK);
		for (int i = 0; i < 8; i++)
			line(b, in[2 * i], in[2 * i + 1], in[(2 * i + 2) % 16], in[(2 * i + 3) % 16], TOS_WHITE);
		/* "STOP" in the 6x6 font, emboldened */
		textout_ex(b, TOS_SMALL, "STOP", x + 4, y + 13, TOS_WHITE, -1);
		textout_ex(b, TOS_SMALL, "STOP", x + 5, y + 13, TOS_WHITE, -1);
		return;
	}
	TosRect plate = tos_rc(x, y, 32, 32);
	tos_fill(b, plate, TOS_BLACK);
	putpixel(b, x, y, TOS_WHITE);
	putpixel(b, x + 31, y, TOS_WHITE);
	putpixel(b, x, y + 31, TOS_WHITE);
	putpixel(b, x + 31, y + 31, TOS_WHITE);
	rect(b, x + 2, y + 2, x + 29, y + 29, TOS_WHITE);
	int ch = (kind == GUI_ALERT_INFO) ? '?' : '!';
	big_char(b, ch, x + 8, y - 1, 2, TOS_WHITE);
}

/* Mouse forms. ARROW is the AES's own (mask / data words); BUSYBEE and
 * TEXT_CRSR are redrawn at the same 16x16 size. */
static const unsigned short arrow_mask[16] = {0xC000, 0xE000, 0xF000, 0xF800, 0xFC00, 0xFE00, 0xFF00, 0xFF80,
                                              0xFFC0, 0xFFE0, 0xFE00, 0xEF00, 0xCF00, 0x8780, 0x0780, 0x0380};
static const unsigned short arrow_data[16] = {0x0000, 0x4000, 0x6000, 0x7000, 0x7800, 0x7C00, 0x7E00, 0x7F00,
                                              0x7F80, 0x7C00, 0x6C00, 0x4600, 0x0600, 0x0300, 0x0300, 0x0000};
/* ink '#', paper '.'; a 1 px white edge is added round the whole form */
static const char *const busy_bee[] = {
	"       ##   ##  ",
	"      #..# #..# ",
	"      #...#...# ",
	"       #..#..#  ",
	" #      #.#.#   ",
	"  #   ########  ",
	"  ## #.#.#.#.## ",
	" ######.#.#.#.##",
	" #.####.#.#.#.##",
	"  ## #.#.#.#.## ",
	"      ########  ",
	"      # #  # #  ",
	"     #  #  #  # ",
};
static const char *const text_crsr[] = {
	".##.##.", " ..#.. ", "  .#.  ", "  .#.  ", "  .#.  ", "  .#.  ", "  .#.  ", "  .#.  ",
	"  .#.  ", "  .#.  ", "  .#.  ", "  .#.  ", "  .#.  ", " ..#.. ", ".##.##.",
};

static void a_cursor(BITMAP *b, int kind, int x, int y) {
	if (kind == GUI_CURSOR_BUSY) {
		const int n = (int)(sizeof(busy_bee) / sizeof(busy_bee[0]));
		x -= 8;
		y -= 6;
		for (int j = -1; j <= n; j++) /* the white edge: every clear pixel next to the form */
			for (int i = -1; i <= 16; i++) {
				int near = 0;
				for (int dj = -1; dj <= 1; dj++)
					for (int di = -1; di <= 1; di++) {
						int jj = j + dj, ii = i + di;
						if (jj >= 0 && jj < n && ii >= 0 && ii < 16 && busy_bee[jj][ii] != ' ')
							near = 1;
					}
				int inside = j >= 0 && j < n && i >= 0 && i < 16 && busy_bee[j][i] != ' ';
				if (near && !inside)
					putpixel(b, x + i, y + j, TOS_WHITE);
			}
		tos_glyph_art2(b, busy_bee, n, x, y, TOS_BLACK, TOS_WHITE);
	}
	else if (kind == GUI_CURSOR_IBEAM)
		TOS_ART2(b, text_crsr, x - 3, y - 7, TOS_BLACK, TOS_WHITE);
	else
		for (int j = 0; j < 16; j++)
			for (int i = 0; i < 16; i++) {
				unsigned bit = 0x8000u >> i;
				if (arrow_data[j] & bit)
					putpixel(b, x + i, y + j, TOS_BLACK);
				else if (arrow_mask[j] & bit)
					putpixel(b, x + i, y + j, TOS_WHITE);
			}
}

GUI_THEME gui_theme_atari_tos = {
	.name = "atari_tos",
	.title = "Atari TOS 4.04 (GEM)",
	.load = tos_load,
	.unload = tos_unload,
	.clear = a_clear,
	.desktop = a_desktop,
	.box = a_box,
	.shadow_box = a_shadow_box,
	.panel = a_panel,
	.groupbox = a_groupbox,
	.separator = a_separator,
	.window = a_window,
	.window_part = a_window_part,
	.dialog_frame = a_dialog_frame,
	.statusbar = a_statusbar,
	.menu_bar = a_menu_bar,
	.menu_popup = a_menu_popup,
	.menu_item = a_menu_item,
	.button = a_button,
	.toggle = a_button,
	.icon = a_icon,
	.icon_button = a_icon_button,
	.bevel_button = a_bevel_button,
	.switch_ = a_switch,
	.check = a_check,
	.radio = a_radio,
	.popup = a_popup,
	.stepper = a_stepper,
	.text = a_text,
	.edit = a_edit,
	.textbox = a_textbox,
	.list = a_list,
	.icon_list = a_icon_list,
	.tree = a_tree,
	.slider = a_slider,
	.scrollbar = a_scrollbar,
	.progress = a_progress,
	.tabs = a_tabs,
	.desktop_icon = a_desktop_icon,
	.tooltip = a_tooltip,
	.alert_icon = a_alert_icon,
	.cursor = a_cursor,
};
