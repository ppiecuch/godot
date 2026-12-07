/*
 * al_gui_theme_cassette.c - the "cassette" theme: CGUI's PCB scheme
 * (cgui/themes/pcb.ccfg; reference renders in go-retro
 * examples/cassette/pcb), drawn with the shaped boxes of ui_cassette.h.
 *
 * From the PCB scheme:
 *   - windows: a round-cornered grey frame (#4F4F4F, #909090 when focused)
 *     around the #131313 interior; the cells touching the window's corners
 *     take its rounding, less the window padding (CGUI's corner_smart);
 *   - cells: a white outline, a gold (#C78B00) border and a dark teal fill,
 *     white text, Fixedsys;
 *   - buttons: the bottom-right corner cut; teal with black text, white when
 *     focused, dark with a white border when pressed, dark with grey text
 *     when disabled;
 *   - beacons: orange-red lamps (#CF4118) with a dark border, grey when off
 *     (the toggle when on, check marks, radio dots, the stop alert);
 *   - the gauge: a white outline around teal, filled in gold (progress,
 *     slider, scroll thumbs);
 *   - gold 45-degree stripes and the placeholder X (desktop, caution icon,
 *     barber pole, grow box);
 *   - the shadow colour #202020 (shadow box).
 * Built in that vocabulary (the scheme has no such widgets): the focus ring
 * of a cell (its border turns white), hover (a lighter teal), the menu bar
 * and pull-downs, gold selection rows in lists and menus, tabs (grey
 * beacon-off cells, the selected one a cell), the pill switch, scroll bars,
 * steppers, popups, tooltips, alert icons and cursors.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_cassette.h"
#include "classic_font_fixedsys.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

static int ugetat(const char *s, int i) { return ugetc(s + uoffset(s, i)); }

#define M (gui_theme_cassette.m)
#define OL 2           /* cell outline */
#define BD 2           /* cell border */
#define FR (OL + BD)   /* whole cell frame */
#define CUT 6          /* button corner cut */
#define WF 6           /* window frame */
#define WPAD 10        /* window edge to its cells */
#define WR 18          /* window corner radius */
#define TB 22          /* title row */
#define GAP 4          /* between cells */
#define SMART (WR - WPAD) /* corner of a cell in a window corner */

static int th(void) { return gui_font_height(gui_current_font()); }
static int dis(const DIALOG *d) { return d->flags & D_DISABLED; }
static int foc(const DIALOG *d) { return d->flags & D_GOTFOCUS; }
static int text_col(const DIALOG *d) { return dis(d) ? PCB_TEXT_DIS : PCB_TEXT; }

static CASS_SHAPE sq(void) { return cass_shape_square(); }
static CASS_SHAPE cut(void) { return cass_shape(CASS_SQUARE, CASS_SQUARE, CASS_CUT, CASS_SQUARE, CUT); }

/* ── cells ────────────────────────────────────────────────────────────── */

/* A kit cell: white outline, gold border (white when focused, dim when
 * disabled), the given fill. */
enum { CELL_NORMAL, CELL_FOCUS, CELL_HOT, CELL_DISABLED };

static void cell(BITMAP *b, int x, int y, int w, int h, CASS_SHAPE s, int state, int bg) {
	int ol = PCB_OUTLINE, bd = PCB_GOLD;
	if (state == CELL_FOCUS)
		bd = PCB_OUTLINE;
	else if (state == CELL_HOT)
		bd = gui_mix(PCB_GOLD, PCB_OUTLINE, 110);
	else if (state == CELL_DISABLED)
		ol = PCB_TEXT_DIS, bd = PCB_GOLD_DIM;
	cass_cell_shape(b, x, y, w, h, s, OL, ol, BD, bd, bg);
}

static int cell_state(const DIALOG *d) {
	if (dis(d))
		return CELL_DISABLED;
	if (foc(d))
		return CELL_FOCUS;
	return (d->flags & D_GOTMOUSE) ? CELL_HOT : CELL_NORMAL;
}

/* The usual field: teal, darker when disabled */
static void field(BITMAP *b, int x, int y, int w, int h, const DIALOG *d) {
	cell(b, x, y, w, h, sq(), cell_state(d), dis(d) ? PCB_TEAL_DARK : PCB_TEAL);
}

/* Button states of the scheme (+ hover and default, built). */
enum { BTN_IDLE, BTN_HOT, BTN_FOCUS, BTN_PRESSED, BTN_DISABLED };

static void button_cell(BITMAP *b, int x, int y, int w, int h, CASS_SHAPE s, int state, int def, int *fg) {
	switch (state) {
		case BTN_PRESSED:
			cass_cell_shape(b, x, y, w, h, s, OL + 1, PCB_WIN, BD, PCB_OUTLINE, PCB_TEAL_DARK);
			*fg = PCB_TEXT;
			return;
		case BTN_DISABLED:
			cass_cell_shape(b, x, y, w, h, s, OL, PCB_OUTLINE, BD, PCB_TEAL, PCB_TEAL_DARK);
			*fg = PCB_TEXT_DIS;
			return;
	}
	int bg = state == BTN_FOCUS ? PCB_TEXT : state == BTN_HOT ? PCB_BTN_HOT : PCB_BTN;
	cass_cell_shape(b, x, y, w, h, s, OL, PCB_OUTLINE, BD, def ? PCB_GOLD : PCB_TEAL, bg);
	*fg = PCB_INK;
}

static int button_state(const DIALOG *d) {
	if (dis(d))
		return BTN_DISABLED;
	if (d->flags & D_SELECTED)
		return BTN_PRESSED;
	if (foc(d))
		return BTN_FOCUS;
	return (d->flags & D_GOTMOUSE) ? BTN_HOT : BTN_IDLE;
}

/* A small button holding an arrow (popup, stepper, scroll bars). */
static void arrow_button(BITMAP *b, int x, int y, int w, int h, int dir, int pressed, int disabled) {
	int fg, st = disabled ? BTN_DISABLED : pressed ? BTN_PRESSED : BTN_IDLE;
	button_cell(b, x, y, w, h, sq(), st, FALSE, &fg);
	gui_arrow(b, x + w / 2, y + h / 2, 3, dir, fg);
}

/* A beacon lamp: on = orange-red, off = grey */
static void beacon(BITMAP *b, int x, int y, int w, int h, CASS_SHAPE s, int on, int ol) {
	cass_cell_shape(b, x, y, w, h, s, ol, PCB_OUTLINE, BD, on ? PCB_BCN_ON_BD : PCB_BCN_OFF_BD,
	                on ? PCB_BCN_ON : PCB_BCN_OFF);
}

/* Text in the colour ink where the gold bar covers it (x < split), white past it. */
static void split_text(BITMAP *b, const char *s, int cx, int y, int split, int x1, int x2) {
	int cl, ct, cr, cb;
	get_clip_rect(b, &cl, &ct, &cr, &cb);
	if (split > x1) {
		add_clip_rect(b, x1, ct, split - 1, cb);
		gui_textout_ex(b, s, cx, y, PCB_INK, -1, TRUE);
		set_clip_rect(b, cl, ct, cr, cb);
	}
	if (split <= x2) {
		add_clip_rect(b, split, ct, x2, cb);
		gui_textout_ex(b, s, cx, y, PCB_TEXT, -1, TRUE);
		set_clip_rect(b, cl, ct, cr, cb);
	}
}

typedef struct { int l, t, r, b; } CLIP;
static CLIP clip_push(BITMAP *b, int x1, int y1, int x2, int y2) {
	CLIP c;
	get_clip_rect(b, &c.l, &c.t, &c.r, &c.b);
	add_clip_rect(b, x1, y1, x2, y2);
	return c;
}
static void clip_pop(BITMAP *b, CLIP c) { set_clip_rect(b, c.l, c.t, c.r, c.b); }

/* Blend col over the opaque pixels of a 32-bit alpha icon drawn at x, y. */
static void tint_icon(BITMAP *b, BITMAP *icon, int x, int y, int col, int t256) {
	if (!icon || bitmap_color_depth(icon) != 32)
		return;
	for (int j = 0; j < icon->h; j++)
		for (int i = 0; i < icon->w; i++)
			if (geta32(getpixel(icon, i, j)) > 128)
				putpixel(b, x + i, y + j, gui_mix(getpixel(b, x + i, y + j), col, t256));
}

/* ── load ─────────────────────────────────────────────────────────────── */

static void cassette_load(GUI_THEME *t) {
	/* the PCB renders use Fixedsys; Allegro's 8x8 font for small text */
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = &fixedsys12_font;
		t->fonts[i].aa = NULL;
		t->fonts[i].y_offset = 0;
	}
	t->fonts[GUI_FONT_SMALL].font = font;
	t->c.fg = PCB_TEXT;
	t->c.bg = PCB_WIN;
	t->c.mg = PCB_TEXT_DIS;
	t->c.text = PCB_TEXT;
	t->c.text_disabled = PCB_TEXT_DIS;
	t->c.face = PCB_BTN;
	t->c.light = PCB_OUTLINE;
	t->c.shadow = PCB_GOLD;
	t->c.dark = PCB_WIN;
	t->c.field = PCB_TEAL;
	t->c.field_text = PCB_TEXT;
	t->c.select = PCB_GOLD;
	t->c.select_text = PCB_INK;
	t->c.desktop = PCB_DESK;
	t->c.window = PCB_WIN;
	t->c.title = PCB_TEAL;
	t->c.title_text = PCB_TEXT;
	t->c.accent = PCB_BCN_ON;

	int h = text_height(&fixedsys12_font); /* 14 */
	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = 1;
	/* the bar is a cell; pull-downs are small round-cornered windows */
	m->menu_frame = FR;
	m->menu_bar_h = 2 * FR + h + 4;
	m->menu_item_h = h + 6;
	m->menu_sep_h = 8;
	m->menu_bar_pad = 16;
	m->menu_pad = 16 + 10 + 2 * FR;
	m->menu_child_w = 12;
	m->menu_frame_extra = 0;
	m->menu_bar_x0 = FR;
	m->menu_drop_dx = -FR;
	m->menu_drop_dy = 0;
	m->menu_sub_dx = FR;
	m->menu_sub_dy = -FR;
	m->button_h = 2 * FR + h + 8;
	m->button_pad = 14;
	m->check_h = 18;
	m->edit_h = 2 * FR + h + 6;
	m->edit_pad = FR + 4;
	m->textbox_pad = FR + 2;
	m->row_h = h + 2;
	m->list_pad = FR + 1;
	m->scroll_w = 16;
	m->scroll_arrow = 16;
	m->scroll_min_thumb = 12;
	m->scroll_inset = 0;
	m->icon_cell_w = 64;
	m->icon_cell_h = 56;
	m->tree_indent = 14;
	m->slider_handle = 14;
	m->slider_h = 22;
	m->progress_h = 2 * OL + 2 + h + 4;
	m->stepper_w = 18;
	m->popup_h = m->edit_h;
	m->title_h = WPAD + TB + GAP;
	m->frame = WPAD;
	m->statusbar_h = 2 * FR + h + 2;
	m->tab_h = h + 12;
	m->tab_pad = 10;
	m->tab_overlap = 0;
	m->groupbox_top = h + 6;
	m->alert_style = GUI_ALERT_STYLE_ICON;
	m->alert_pad = WPAD + 6;
	m->alert_icon = 32;
	m->alert_button_w = 80;
	m->alert_button_h = m->button_h;
	m->spacing = 6;
	m->margin = 8;
}

/* ── surfaces ─────────────────────────────────────────────────────────── */

static void cs_clear(BITMAP *b, DIALOG *d) { clear_to_color(b, PCB_DESK); }

static void cs_desktop(BITMAP *b, DIALOG *d) {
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
			rectfill(b, d->x, d->y, x2, y2, PCB_DESK);
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
			break;
		case GUI_DESKTOP_SOLID: rectfill(b, d->x, d->y, x2, y2, PCB_DESK); break;
		default:
			/* the scheme's stripes, faint on the backdrop */
			rectfill(b, d->x, d->y, x2, y2, PCB_DESK);
			cass_hatch(b, d->x, d->y, d->w, d->h, 14, 3, 0, makecol(0x23, 0x23, 0x23));
	}
}

/* d_box_proc: a plain cell */
static void cs_box(BITMAP *b, DIALOG *d) { cell(b, d->x, d->y, d->w, d->h, sq(), CELL_NORMAL, PCB_TEAL); }

/* d_shadow_box_proc: a cell with the scheme's shadow (offset 2 * lin) */
static void cs_shadow_box(BITMAP *b, DIALOG *d) {
	int s = 4;
	rectfill(b, d->x + s, d->y + s, d->x + d->w - 1, d->y + d->h - 1, PCB_SHADOW);
	cell(b, d->x, d->y, d->w - s, d->h - s, sq(), CELL_NORMAL, PCB_TEAL);
}

static void cs_panel(BITMAP *b, DIALOG *d) {
	switch (d->d1) {
		case GUI_PANEL_RAISED: cs_box(b, d); break;
		case GUI_PANEL_INSET: cell(b, d->x, d->y, d->w, d->h, sq(), CELL_NORMAL, PCB_TEAL_DARK); break;
		case GUI_PANEL_INVERTED: cass_cell_shape(b, d->x, d->y, d->w, d->h, sq(), OL, PCB_OUTLINE, BD, PCB_TEAL, PCB_GOLD); break;
		default: rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, PCB_WIN);
	}
}

/* Group box: a round-cornered gold ring; the caption cuts into it */
static void cs_groupbox(BITMAP *b, DIALOG *d) {
	int top = d->y + th() / 2 - 1;
	CASS_SHAPE s = cass_shape_round(6);
	cass_ring_shape(b, d->x, top, d->w, d->y + d->h - top, &s, BD, dis(d) ? PCB_GOLD_DIM : PCB_GOLD);
	if (d->dp && ugetc(d->dp)) {
		int w = gui_strlen(d->dp);
		rectfill(b, d->x + 9, d->y, d->x + 18 + w, d->y + th() - 1, PCB_WIN);
		gui_textout_ex(b, d->dp, d->x + 14, d->y, text_col(d), -1, FALSE);
	}
}

static void cs_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h)
		rectfill(b, d->x, d->y + d->h / 2 - 1, d->x + d->w - 1, d->y + d->h / 2, PCB_GOLD);
	else
		rectfill(b, d->x + d->w / 2 - 1, d->y, d->x + d->w / 2, d->y + d->h - 1, PCB_GOLD);
}

/* ── windows ──────────────────────────────────────────────────────────── *
 * A round frame; the title row is a row of cells WPAD in from the edges:
 * the close box on the left, the other boxes on the right, the title cell
 * between them. The outer cells take the window's corner (less WPAD). */

static int cs_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	int flags = d->d1, bs = TB;
	int rx = d->x + d->w - WPAD - bs; /* right-most box */
	int zoom = !!(flags & (GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE)), coll = !!(flags & (GUI_WIN_COLLAPSE | GUI_WIN_MINIMIZE));
	*y = d->y + WPAD;
	*w = *h = bs;
	switch (part) {
		case GUI_PART_CLIENT:
			*x = d->x + WPAD;
			*y = d->y + M.title_h;
			*w = d->w - 2 * WPAD;
			*h = d->h - M.title_h - WPAD;
			return *h > 0 && *w > 0;
		case GUI_PART_TITLE:
			*x = d->x;
			*y = d->y;
			*w = d->w;
			*h = M.title_h;
			return 1;
		case GUI_PART_CLOSE:
			*x = d->x + WPAD;
			return (flags & GUI_WIN_CLOSE) != 0;
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
			*x = rx;
			return (flags & (part == GUI_PART_ZOOM ? GUI_WIN_ZOOM : GUI_WIN_MAXIMIZE)) != 0;
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE:
			*x = rx - zoom * (bs + GAP);
			return (flags & (part == GUI_PART_COLLAPSE ? GUI_WIN_COLLAPSE : GUI_WIN_MINIMIZE)) != 0;
		case GUI_PART_HELP:
			*x = rx - (zoom + coll) * (bs + GAP);
			return (flags & GUI_WIN_HELP) != 0;
		case GUI_PART_GROW:
			*w = *h = 16;
			*x = d->x + d->w - WPAD - *w;
			*y = d->y + d->h - WPAD - *h;
			return (flags & GUI_WIN_GROW) != 0;
		case GUI_PART_INFO:
			*x = d->x + WPAD;
			*y = d->y + M.title_h;
			*w = d->w - 2 * WPAD;
			*h = th() + 2 * BD + 6;
			return d->dp2 != NULL;
	}
	return 0;
}

/* Corner shape of a title-row cell: round on the window's corners */
static CASS_SHAPE row_shape(int left, int right, int r) {
	return cass_shape(left ? CASS_ROUND : CASS_SQUARE, right ? CASS_ROUND : CASS_SQUARE, CASS_SQUARE, CASS_SQUARE, r);
}

static void title_cell(BITMAP *b, int x, int y, int w, CASS_SHAPE s, const char *title, int active) {
	if (w <= 2 * FR)
		return;
	if (active)
		cass_cell_shape(b, x, y, w, TB, s, OL, PCB_OUTLINE, BD, PCB_GOLD, PCB_TEAL);
	else
		cass_cell_shape(b, x, y, w, TB, s, OL, PCB_WIN_BD, BD, PCB_BCN_OFF_BD, PCB_BCN_OFF);
	if (title && ugetc(title)) {
		const GUI_FONT *old = gui_set_current_font(&gui_theme_cassette.fonts[GUI_FONT_TITLE]);
		int tw = gui_strlen(title), avail = w - 2 * FR - 8, ty = y + (TB - th()) / 2;
		int col = active ? PCB_TEXT : PCB_TEXT_DIS;
		if (tw > avail)
			gui_theme_text_fit(b, GUI_FONT_TITLE, title, x + FR + 4, ty, avail, col);
		else
			gui_textout_ex(b, title, x + w / 2, ty, col, -1, TRUE);
		gui_set_current_font(old);
	}
}

static void window_box(BITMAP *b, int part, int x, int y, int s, CASS_SHAPE shape, int active, int on) {
	int ink;
	if (active)
		button_cell(b, x, y, s, s, shape, on ? BTN_PRESSED : BTN_IDLE, FALSE, &ink);
	else {
		cass_cell_shape(b, x, y, s, s, shape, OL, PCB_WIN_BD, BD, PCB_BCN_OFF_BD, PCB_BCN_OFF);
		ink = PCB_TEXT_DIS;
	}
	int x1 = x + FR + 3, y1 = y + FR + 3, x2 = x + s - FR - 4, y2 = y + s - FR - 4;
	switch (part) {
		case GUI_PART_CLOSE: /* the placeholder X */
			for (int t = 0; t < 2; t++) {
				line(b, x1 + t, y1, x2, y2 - t, ink);
				line(b, x1, y1 + t, x2 - t, y2, ink);
				line(b, x2 - t, y1, x1, y2 - t, ink);
				line(b, x2, y1 + t, x1 + t, y2, ink);
			}
			break;
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
			rect(b, x1, y1, x2, y2, ink);
			hline(b, x1, y1 + 1, x2, ink);
			break;
		case GUI_PART_COLLAPSE: rectfill(b, x1, y1 + 2, x2, y1 + 3, ink); break;
		case GUI_PART_MINIMIZE: rectfill(b, x1, y2 - 1, x2, y2, ink); break;
		default: gui_textout_ex(b, "?", x + s / 2, y + (s - th()) / 2, ink, -1, TRUE);
	}
}

static const int win_boxes[] = {GUI_PART_CLOSE, GUI_PART_HELP, GUI_PART_COLLAPSE, GUI_PART_MINIMIZE, GUI_PART_ZOOM,
                                GUI_PART_MAXIMIZE};

/* The frame and the title row (shared by windows and dialog frames). */
static void window_chrome(BITMAP *b, DIALOG *d, int h, int active, int boxes, int pressed) {
	int x, y, w, bh, lx = d->x + WPAD, rx = d->x + d->w - WPAD, collapsed = h < 2 * WPAD + TB + WF;
	int r = collapsed ? WF + 4 : WR, smart = MAX(0, r - WPAD);
	int frame = active ? PCB_WIN_FOC : PCB_WIN_BD;
	CASS_SHAPE win = cass_shape_round(r);
	cass_cell_shape(b, d->x, d->y, d->w, h, win, 0, -1, WF, frame, PCB_WIN);
	for (int i = 0; boxes && i < 6; i++)
		if (cs_window_part(d, win_boxes[i], &x, &y, &w, &bh)) {
			if (win_boxes[i] == GUI_PART_CLOSE)
				lx = MAX(lx, x + w + GAP);
			else
				rx = MIN(rx, x - GAP);
		}
	for (int i = 0; boxes && i < 6; i++)
		if (cs_window_part(d, win_boxes[i], &x, &y, &w, &bh))
			window_box(b, win_boxes[i], x, y, w, row_shape(x == d->x + WPAD, x + w == d->x + d->w - WPAD, smart),
			           active, pressed == win_boxes[i]);
	title_cell(b, lx, d->y + WPAD, rx - lx, row_shape(lx == d->x + WPAD, rx == d->x + d->w - WPAD, smart), d->dp,
	           active);
}

static void cs_window(BITMAP *b, DIALOG *d, int pressed) {
	int active = !(d->flags & D_INACTIVE), x, y, w, h;
	CLIP c = clip_push(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1);
	window_chrome(b, d, d->h, active, TRUE, pressed);
	if (d->d2 <= 0) {
		if (cs_window_part(d, GUI_PART_INFO, &x, &y, &w, &h)) {
			cass_cell_shape(b, x, y, w, h, sq(), 0, -1, BD, PCB_GOLD, PCB_TEAL_DARK);
			gui_theme_text_fit(b, GUI_FONT_CONTROL, d->dp2, x + BD + 5, y + (h - th()) / 2, w - 2 * BD - 10,
			                   active ? PCB_TEXT : PCB_TEXT_DIS);
		}
		if (cs_window_part(d, GUI_PART_GROW, &x, &y, &w, &h)) {
			CASS_SHAPE s = cass_shape(CASS_SQUARE, CASS_SQUARE, CASS_ROUND, CASS_SQUARE, SMART);
			cass_cell_shape(b, x, y, w, h, s, 0, -1, BD, PCB_GOLD, PCB_TEAL);
			cass_hatch(b, x + BD, y + BD, w - 2 * BD - 2, h - 2 * BD - 2, 4, 1, 0, PCB_GOLD);
		}
	}
	clip_pop(b, c);
}

static void cs_dialog_frame(BITMAP *b, DIALOG *d) {
	int has_title = d->dp && ugetc(d->dp);
	if (has_title)
		window_chrome(b, d, d->h, TRUE, FALSE, GUI_PART_NONE);
	else
		cass_cell_shape(b, d->x, d->y, d->w, d->h, cass_shape_round(WR), 0, -1, WF, PCB_WIN_FOC, PCB_WIN);
}

static void cs_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *f, *last;
	int x = d->x + FR + 6, x2 = d->x + d->w - 1 - FR;
	cell(b, d->x, d->y, d->w, d->h, sq(), CELL_NORMAL, PCB_TEAL);
	if (!d->dp)
		return;
	ustrzcpy(buf, sizeof(buf), d->dp);
	int ty = d->y + (d->h - th() + 1) / 2;
	for (f = ustrtok_r(buf, "\t", &last); f; f = ustrtok_r(NULL, "\t", &last)) {
		gui_textout_ex(b, f, x, ty, PCB_TEXT, -1, FALSE);
		x += gui_strlen(f) + 16;
		if (x - 8 < x2)
			rectfill(b, x - 9, d->y + FR, x - 8, d->y + d->h - 1 - FR, PCB_GOLD);
	}
}

/* ── menus ───────────────────────────────────────────────────────────── */

static void cs_menu_bar(BITMAP *b, int x, int y, int w, int h) {
	cass_cell_shape(b, x, y, w, h, sq(), OL, PCB_OUTLINE, BD, PCB_GOLD, PCB_TEAL);
}

/* Pull-down: a little window (round 7 px, 3 px frame) */
static void cs_menu_popup(BITMAP *b, int x, int y, int w, int h) {
	cass_cell_shape(b, x, y, w, h, cass_shape_round(7), 0, -1, 3, PCB_WIN_FOC, PCB_WIN);
}

static char *split_around_tab(const char *s, char **tok1, char **tok2) {
	char *buf = _al_ustrdup(s), *last;
	*tok1 = ustrtok_r(buf, "\t", &last);
	*tok2 = ustrtok_r(NULL, "", &last);
	return buf;
}

static void cs_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel) {
	int disabled = m->flags & D_DISABLED;
	int fg = disabled ? PCB_TEXT_DIS : sel ? PCB_INK : PCB_TEXT;
	int bg = sel ? (disabled ? PCB_GOLD_DIM : PCB_GOLD) : (bar ? PCB_TEAL : PCB_WIN);
	char *buf, *tok1, *tok2;

	if (!ugetc(m->text)) { /* separator: a gold line */
		rectfill(b, x, y, x + w - 1, y + h - 1, PCB_WIN);
		rectfill(b, x + 3, y + h / 2 - 1, x + w - 4, y + h / 2, PCB_GOLD);
		return;
	}
	rectfill(b, x, y, x + w - 1, y + h - 1, bar ? PCB_TEAL : bg);
	if (bar && sel) /* 1 px of teal keeps it off the bar's gold border */
		rectfill(b, x + 1, y + 1, x + w - 2, y + h - 2, bg);
	int ty = y + (h - th() + 1) / 2;
	buf = split_around_tab(m->text, &tok1, &tok2);
	int tx = bar ? x + M.menu_bar_pad / 2 : x + 16;
	if (!bar && m->dp) {
		BITMAP *icon = m->dp;
		if (icon->h <= h && !(m->flags & D_SELECTED))
			gui_draw_alpha(b, icon, x + 2, y + (h - icon->h) / 2);
	}
	if (tok1)
		gui_textout_ex(b, tok1, tx, ty, fg, -1, FALSE);
	if (tok2)
		gui_textout_ex(b, tok2, x + w - gui_strlen(tok2) - 8, ty, sel ? fg : PCB_GOLD, -1, FALSE);
	if (m->child && !bar)
		gui_arrow(b, x + w - 7, y + h / 2, 4, 3, fg);
	if (m->flags & D_SELECTED) /* a lit beacon */
		beacon(b, x + 3, y + h / 2 - 4, 9, 9, sq(), !disabled, 0);
	free(buf);
}

/* ── buttons ─────────────────────────────────────────────────────────── */

static void cs_button(BITMAP *b, DIALOG *d) {
	int fg;
	button_cell(b, d->x, d->y, d->w, d->h, cut(), button_state(d), (d->flags & D_DEFAULT) != 0, &fg);
	if (d->dp)
		gui_textout_ex(b, d->dp, d->x + d->w / 2, d->y + (d->h - th()) / 2, fg, -1, TRUE);
}

/* Toggle: off = a button, on = a lit beacon (white border when focused) */
static void cs_toggle(BITMAP *b, DIALOG *d) {
	if (!(d->flags & D_SELECTED) || (d->flags & D_PRESSED)) {
		cs_button(b, d);
		return;
	}
	int bd = dis(d) ? PCB_BCN_OFF_BD : foc(d) ? PCB_OUTLINE : PCB_BCN_ON_BD;
	int bg = dis(d) ? gui_mix(PCB_BCN_ON, PCB_WIN, 150) : (d->flags & D_GOTMOUSE) ? gui_mix(PCB_BCN_ON, PCB_TEXT, 40)
	                                                                               : PCB_BCN_ON;
	cass_cell_shape(b, d->x, d->y, d->w, d->h, cut(), OL, PCB_OUTLINE, BD, bd, bg);
	if (d->dp)
		gui_textout_ex(b, d->dp, d->x + d->w / 2, d->y + (d->h - th()) / 2, dis(d) ? PCB_TEXT_DIS : PCB_INK, -1,
		               TRUE);
}

static void cs_icon_button(BITMAP *b, DIALOG *d) {
	int fg;
	BITMAP *icon = d->dp;
	button_cell(b, d->x, d->y, d->w, d->h, cut(), button_state(d), FALSE, &fg);
	int g = (d->flags & D_SELECTED) ? 1 : 0;
	int lw = d->dp2 ? gui_strlen(d->dp2) + 4 : 0, iw = icon ? icon->w : 0;
	int x = d->x + (d->w - iw - lw) / 2 + g;
	CLIP c = clip_push(b, d->x + FR, d->y + FR, d->x + d->w - 1 - FR, d->y + d->h - 1 - FR);
	if (icon) {
		int iy = d->y + (d->h - icon->h) / 2 + g;
		gui_draw_alpha(b, icon, x, iy);
		if (dis(d))
			tint_icon(b, icon, x, iy, PCB_TEAL_DARK, 150);
	}
	if (d->dp2)
		gui_textout_ex(b, d->dp2, x + iw + 4, d->y + (d->h - th()) / 2 + g, fg, -1, FALSE);
	clip_pop(b, c);
}

/* Bevel button: a square cell holding icon + label; on = gold */
static void cs_bevel_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp2;
	int sel = (d->flags & D_SELECTED) && !dis(d);
	int bg = dis(d) ? PCB_TEAL_DARK : sel ? PCB_GOLD : (d->flags & D_GOTMOUSE) ? gui_mix(PCB_TEAL, PCB_BTN, 90) : PCB_TEAL;
	cell(b, d->x, d->y, d->w, d->h, sq(), cell_state(d), bg);
	int ty = d->y + (d->h - th()) / 2;
	if (icon) {
		int iy = d->y + (d->h - icon->h - (d->dp ? th() + 2 : 0)) / 2;
		gui_draw_alpha(b, icon, d->x + (d->w - icon->w) / 2, iy);
		ty = iy + icon->h + 2;
	}
	if (d->dp)
		gui_textout_ex(b, d->dp, d->x + d->w / 2, ty, dis(d) ? PCB_TEXT_DIS : sel ? PCB_INK : PCB_TEXT, -1, TRUE);
}

/* Switch: a pill cell, a lit beacon when on, with a white knob */
static void cs_switch(BITMAP *b, DIALOG *d) {
	int on = d->flags & D_SELECTED;
	int h = MIN(d->h, 20), w = h * 2 - 2, y = d->y + (d->h - h) / 2;
	CASS_SHAPE pill = cass_shape_round(h / 2.0f);
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, PCB_WIN);
	int fill = on ? (dis(d) ? gui_mix(PCB_BCN_ON, PCB_WIN, 150) : PCB_BCN_ON) : dis(d) ? PCB_TEAL_DARK : PCB_TEAL;
	cell(b, d->x, y, w, h, pill, cell_state(d), fill);
	int k = h - 2 * FR - 2, kx = on ? d->x + w - FR - 1 - k : d->x + FR + 1;
	CASS_SHAPE knob = cass_shape_round(k / 2.0f);
	cass_fill_shape(b, kx, y + FR + 1, k, k, &knob, dis(d) ? PCB_TEXT_DIS : PCB_OUTLINE);
	if (d->dp)
		gui_textout_ex(b, d->dp, d->x + w + 6, d->y + (d->h - th()) / 2, text_col(d), -1, FALSE);
}

/* d_icon_proc: the bitmap pushed in by d1 when selected, a white ring on focus */
static void cs_icon(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int depth = 0;
	if (!d->dp2 && (d->flags & D_SELECTED))
		depth = d->d1 < 1 ? 2 : d->d1;
	if (d->dp2 && (d->flags & D_SELECTED))
		img = d->dp2;
	if (d->dp3 && dis(d))
		img = d->dp3;
	if (img)
		stretch_blit(img, b, 0, 0, img->w - depth, img->h - depth, d->x + depth, d->y + depth, d->w - depth,
		             d->h - depth);
	if (depth > 0) {
		rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + depth - 1, PCB_WIN);
		rectfill(b, d->x, d->y, d->x + depth - 1, d->y + d->h - 1, PCB_WIN);
	}
	if (foc(d)) {
		CASS_SHAPE s = sq();
		cass_ring_shape(b, d->x + depth, d->y + depth, d->w - depth, d->h - depth, &s, 2, PCB_OUTLINE);
	}
}

/* ── choices ─────────────────────────────────────────────────────────── */

/* Check box: a 16 px cell; checked = a lit beacon, mixed = a gold bar */
static void cs_check(BITMAP *b, DIALOG *d) {
	int bs = 16, by = d->y + (d->h - bs) / 2, ty = d->y + (d->h - th()) / 2;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, PCB_WIN);
	int bx = d->x;
	if (!d->d1 && d->dp) /* text first (Allegro's d1 = 0) */
		bx = d->x + gui_textout_ex(b, d->dp, d->x, ty, text_col(d), -1, FALSE) + 6;
	field(b, bx, by, bs, bs, d);
	int ix = bx + FR, iy = by + FR, iw = bs - 2 * FR;
	if (d->flags & D_MIXED)
		rectfill(b, ix + 1, iy + iw / 2 - 1, ix + iw - 2, iy + iw / 2, dis(d) ? PCB_GOLD_DIM : PCB_GOLD);
	else if (d->flags & D_SELECTED)
		rectfill(b, ix, iy, ix + iw - 1, iy + iw - 1, dis(d) ? gui_mix(PCB_BCN_ON, PCB_WIN, 150) : PCB_BCN_ON);
	if (d->d1 && d->dp)
		gui_textout_ex(b, d->dp, bx + bs + 7, ty, text_col(d), -1, FALSE);
}

/* Radio: a round cell with a lit lamp inside (d2 = 1: the square cell) */
static void cs_radio(BITMAP *b, DIALOG *d) {
	int bs = 16, by = d->y + (d->h - bs) / 2, ty = d->y + (d->h - th()) / 2;
	CASS_SHAPE s = d->d2 == 1 ? sq() : cass_shape_round(bs / 2.0f);
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, PCB_WIN);
	cell(b, d->x, by, bs, bs, s, cell_state(d), dis(d) ? PCB_TEAL_DARK : PCB_TEAL);
	if (d->flags & D_SELECTED) {
		CASS_SHAPE in = cass_shape_inset(s, FR);
		cass_fill_shape(b, d->x + FR, by + FR, bs - 2 * FR, bs - 2 * FR, &in,
		                dis(d) ? gui_mix(PCB_BCN_ON, PCB_WIN, 150) : PCB_BCN_ON);
	}
	if (d->dp)
		gui_textout_ex(b, d->dp, d->x + bs + 7, ty, text_col(d), -1, FALSE);
}

/* Popup: a field with the text and an arrow button on the right */
static void cs_popup(BITMAP *b, DIALOG *d, const char *text) {
	int aw = 20;
	field(b, d->x, d->y, d->w - aw + OL, d->h, d);
	arrow_button(b, d->x + d->w - aw, d->y, aw, d->h, 1, (d->flags & D_SELECTED) && !dis(d), dis(d));
	gui_theme_text_fit(b, GUI_FONT_CONTROL, text, d->x + FR + 5, d->y + (d->h - th()) / 2, d->w - aw - 2 * FR - 8,
	                   text_col(d));
}

/* Stepper: a value field with two stacked arrow buttons */
static void cs_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	int sw = M.stepper_w, ax = d->x + d->w - sw, mid = d->y + d->h / 2;
	field(b, d->x, d->y, d->w - sw + OL, d->h, d);
	arrow_button(b, ax, d->y, sw, mid - d->y, 0, pressed == 1, dis(d));
	arrow_button(b, ax, mid, sw, d->y + d->h - mid, 1, pressed == 2, dis(d));
	snprintf(buf, sizeof(buf), "%d", d->d2);
	gui_textout_ex(b, buf, ax - FR - 3 - gui_strlen(buf), d->y + (d->h - th()) / 2, text_col(d), -1, FALSE);
}

/* ── text ─────────────────────────────────────────────────────────────── */

static void cs_text(BITMAP *b, DIALOG *d, int align, int role) {
	int fg = text_col(d);
	if (!d->dp)
		return;
	if (align == 1)
		gui_textout_ex(b, d->dp, d->x + d->w / 2, d->y, fg, -1, TRUE);
	else if (align == 2)
		gui_textout_ex(b, d->dp, d->x + d->w - gui_strlen(d->dp), d->y, fg, -1, FALSE);
	else
		gui_textout_ex(b, d->dp, d->x, d->y, fg, -1, FALSE);
}

/* Edit: a field, white text, a gold block caret */
static void cs_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char buf[16], pw[512];
	const GUI_FONT *f = gui_current_font();
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	int l = ustrlen(s), x = 0, inner = d->w - 2 * M.edit_pad, x0 = d->x + M.edit_pad;
	int ty = d->y + (d->h - gui_font_height(f)) / 2;
	field(b, d->x, d->y, d->w, d->h, d);
	if (l == 0 && d->dp2 && !foc(d)) {
		gui_theme_text_fit(b, GUI_FONT_CONTROL, d->dp2, x0, ty, inner, PCB_TEXT_DIS);
		return;
	}
	for (int p = first; p <= l; p++) {
		int ch = ugetat(s, p);
		usetc(buf + usetc(buf, ch ? ch : ' '), 0);
		int w = gui_font_width(f, buf);
		if (x + w > inner)
			break;
		int on = p == caret && foc(d);
		if (on)
			rectfill(b, x0 + x, ty, x0 + x + w - 1, ty + gui_font_height(f) - 1, PCB_GOLD);
		if (ch)
			gui_font_text(b, f, buf, x0 + x, ty, on ? PCB_INK : text_col(d));
		x += w;
	}
}

/* ── scroll bars and lists ───────────────────────────────────────────── */

/* A dark cell with arrow buttons at the ends and a gold thumb (the gauge bar) */
static void cs_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                         int flags, int pressed) {
	int disabled = flags & D_DISABLED;
	int st = disabled ? CELL_DISABLED : (flags & D_GOTFOCUS) ? CELL_FOCUS : CELL_NORMAL;
	int len = vert ? h : w, start = vert ? y : x, a = M.scroll_arrow;
	cell(b, x, y, w, h, sq(), st, PCB_TEAL_DARK);
	int t0 = start + M.scroll_inset + a, tlen = MAX(1, len - 2 * (M.scroll_inset + a) - 1), pos, size;
	visible = MIN(visible, total);
	gui_scrollbar_thumb(tlen, total, visible, offset, &pos, &size);
	if (pressed == GUI_SB_TRACK1 || pressed == GUI_SB_TRACK2) {
		int p1 = pressed == GUI_SB_TRACK1 ? t0 : t0 + pos + size, p2 = pressed == GUI_SB_TRACK1 ? t0 + pos : start + len - a;
		if (vert)
			rectfill(b, x + FR, p1, x + w - 1 - FR, p2, PCB_TEAL);
		else
			rectfill(b, p1, y + FR, p2, y + h - 1 - FR, PCB_TEAL);
	}
	if (vert) {
		arrow_button(b, x, y, w, a, 0, pressed == GUI_SB_ARROW1, disabled);
		arrow_button(b, x, y + h - a, w, a, 1, pressed == GUI_SB_ARROW2, disabled);
	} else {
		arrow_button(b, x, y, a, h, 2, pressed == GUI_SB_ARROW1, disabled);
		arrow_button(b, x + w - a, y, a, h, 3, pressed == GUI_SB_ARROW2, disabled);
	}
	if (disabled || total <= visible)
		return;
	int tc = pressed == GUI_SB_THUMB ? PCB_OUTLINE : PCB_GOLD;
	if (vert)
		rectfill(b, x + FR, t0 + pos + 1, x + w - 1 - FR, t0 + pos + size - 1, tc);
	else
		rectfill(b, t0 + pos + 1, y + FR, t0 + pos + size - 1, y + h - 1 - FR, tc);
}

/* Row i highlight: gold for the focused cursor, dim gold for selections */
static int row_bg(const DIALOG *d, const GUI_LIST *l, int i, int *fg) {
	int cur = i == l->current, sel = l->sel ? l->sel[i] : cur;
	if (!sel && !(cur && l->sel))
		return -1;
	if (dis(d))
		return PCB_TEAL_DARK;
	if (cur && foc(d)) {
		*fg = PCB_INK;
		return PCB_GOLD;
	}
	return sel ? PCB_GOLD_DIM : -1;
}

static void list_rows(BITMAP *b, DIALOG *d, const GUI_LIST *l, int tree) {
	int rh = M.row_h, right = d->x + d->w - 1 - FR - (l->bar ? M.scroll_w - OL : 0) - 1;
	field(b, d->x, d->y, d->w, d->h, d);
	CLIP c = clip_push(b, d->x + FR, d->y + FR, d->x + d->w - 1 - FR, d->y + d->h - 1 - FR);
	for (int i = 0; i < l->rows && l->offset + i < l->size; i++) {
		int idx = l->offset + i, y = d->y + M.list_pad + i * rh, ty = y + (rh - th()) / 2;
		int x = d->x + FR + 4, fg = text_col(d), afg = fg;
		const char *s;
		GUI_ITEM *it = NULL;
		if (tree) {
			it = l->item(idx, NULL);
			s = it->text;
			int tx = d->x + M.list_pad + it->depth * M.tree_indent;
			if (it->flags & GUI_ITEM_PARENT)
				gui_arrow(b, tx + M.tree_indent / 2 + 1, y + rh / 2, 4, (it->flags & GUI_ITEM_EXPANDED) ? 1 : 3,
				          dis(d) ? PCB_GOLD_DIM : PCB_GOLD);
			x = tx + M.tree_indent + 2;
			if (it->flags & GUI_ITEM_DISABLED)
				fg = afg = PCB_TEXT_DIS;
		} else
			s = l->text(idx, NULL);
		int bg = row_bg(d, l, idx, &afg);
		int x2 = tree ? MIN(right, x + gui_strlen(s) + 5) : right;
		if (bg >= 0) {
			rectfill(b, tree ? x : d->x + FR + 1, y, x2, y + rh - 1, bg);
			fg = afg;
		}
		gui_theme_text_fit(b, GUI_FONT_CONTROL, s, tree ? x + 3 : x, ty, right - x - 3, fg);
	}
	clip_pop(b, c);
	if (l->bar)
		cs_scrollbar(b, d->x + d->w - M.scroll_w, d->y, M.scroll_w, d->h, TRUE, l->size, l->rows, l->offset,
		             d->flags, GUI_SB_NONE);
}

static void cs_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, FALSE); }
static void cs_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, TRUE); }

static void cs_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int cw = M.icon_cell_w, ch = M.icon_cell_h, h = th();
	int cols = MAX(1, (d->w - 2 * M.list_pad - M.scroll_w) / cw);
	int rows = l->rows, total_rows = (l->size + cols - 1) / cols;
	field(b, d->x, d->y, d->w, d->h, d);
	CLIP c = clip_push(b, d->x + FR, d->y + FR, d->x + d->w - 1 - FR, d->y + d->h - 1 - FR);
	for (int r = 0; r < rows + 1; r++)
		for (int k = 0; k < cols; k++) {
			int i = (l->offset + r) * cols + k;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = d->x + M.list_pad + k * cw, y = d->y + M.list_pad + r * ch;
			int sel = l->sel ? l->sel[i] : (i == l->current), off = dis(d) || (it->flags & GUI_ITEM_DISABLED);
			int cur = i == l->current && foc(d) && !off;
			if (it->icon) {
				int ix = x + (cw - it->icon->w) / 2, iy = y + 4;
				gui_draw_alpha(b, it->icon, ix, iy);
				if (off)
					tint_icon(b, it->icon, ix, iy, PCB_TEAL, 140);
				else if (sel)
					tint_icon(b, it->icon, ix, iy, PCB_GOLD, 110);
			}
			int tw = MIN(gui_strlen(it->text), cw - 6), tx = x + (cw - tw) / 2, ty = y + ch - h - 4;
			if (sel)
				rectfill(b, tx - 3, ty - 1, tx + tw + 2, ty + h, off ? PCB_TEAL_DARK : cur ? PCB_GOLD : PCB_GOLD_DIM);
			gui_theme_text_fit(b, GUI_FONT_CONTROL, it->text, tx, ty, cw - 6,
			                   off ? PCB_TEXT_DIS : sel && cur ? PCB_INK : PCB_TEXT);
		}
	clip_pop(b, c);
	if (total_rows > rows)
		cs_scrollbar(b, d->x + d->w - M.scroll_w, d->y, M.scroll_w, d->h, TRUE, total_rows, rows, l->offset,
		             d->flags, GUI_SB_NONE);
}

/* Text box: rows of row_h, wrapped like Allegro's textbox */
static void cs_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int bar = lines > rows ? M.scroll_w - OL : 0, pad = M.textbox_pad, h1 = th();
	field(b, d->x, d->y, d->w, d->h, d);
	CLIP c = clip_push(b, d->x + FR, d->y + FR, d->x + d->w - 1 - FR - bar, d->y + d->h - 1 - FR);
	for (int r = 0; r < rows && offset + r < lines; r++)
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x, d->y + r * M.row_h + (M.row_h - h1) / 2, d->w - bar,
		              2 * pad + h1, offset + r, text_col(d), !(d->flags & D_SELECTED), TRUE);
	clip_pop(b, c);
	if (bar)
		cs_scrollbar(b, d->x + d->w - M.scroll_w, d->y, M.scroll_w, d->h, TRUE, lines, rows, offset, d->flags,
		             GUI_SB_NONE);
}

/* ── ranges ───────────────────────────────────────────────────────────── */

/* Gauge trough: white outline around teal, gold bar from the start */
static void gauge(BITMAP *b, int x, int y, int w, int h, int state, int fill_to, int vert) {
	int ol = state == CELL_DISABLED ? PCB_TEXT_DIS : state == CELL_FOCUS ? PCB_GOLD : PCB_OUTLINE;
	int bar = state == CELL_DISABLED ? PCB_GOLD_DIM : PCB_GOLD;
	cass_cell_shape(b, x, y, w, h, sq(), OL, ol, 0, -1, state == CELL_DISABLED ? PCB_TEAL_DARK : PCB_TEAL);
	int p = OL + 2;
	if (vert) {
		if (fill_to < y + h - p)
			rectfill(b, x + p, MAX(fill_to, y + p), x + w - 1 - p, y + h - 1 - p, bar);
	} else if (fill_to > x + p)
		rectfill(b, x + p, y + p, MIN(fill_to, x + w - p) - 1, y + h - 1 - p, bar);
}

/* Slider: a gauge filled up to a button-style handle */
static void cs_slider(BITMAP *b, DIALOG *d, int pos, int hh, int vert) {
	BITMAP *han = d->dp;
	int t = 12, fg, st = dis(d) ? BTN_DISABLED : foc(d) ? BTN_FOCUS : (d->flags & D_GOTMOUSE) ? BTN_HOT : BTN_IDLE;
	int gs = dis(d) ? CELL_DISABLED : CELL_NORMAL;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, PCB_WIN);
	if (vert) {
		int tx = d->x + (d->w - t) / 2, hy = d->y + d->h - hh - pos;
		gauge(b, tx, d->y, t, d->h, gs, hy + hh / 2, TRUE);
		if (han)
			draw_sprite(b, han, d->x + (d->w - han->w) / 2, hy);
		else
			button_cell(b, d->x, hy, d->w, hh, sq(), st, FALSE, &fg);
	} else {
		int ty = d->y + (d->h - t) / 2, hx = d->x + pos;
		gauge(b, d->x, ty, d->w, t, gs, hx + hh / 2, FALSE);
		if (han)
			draw_sprite(b, han, hx, d->y + (d->h - han->h) / 2);
		else {
			button_cell(b, hx, d->y, hh, d->h, cut(), st, FALSE, &fg);
			vline(b, hx + hh / 2 - 1, d->y + FR + 2, d->y + d->h - FR - 3, fg);
		}
	}
}

/* Progress: the PCB gauge; text black over the bar, white past it;
 * indeterminate = gold stripes marching */
static void cs_progress(BITMAP *b, DIALOG *d) {
	char buf[64];
	int p = OL + 2;
	if (d->d2 < 0) {
		int phase = (gui_time_ms / 40) % 12;
		gauge(b, d->x, d->y, d->w, d->h, dis(d) ? CELL_DISABLED : CELL_NORMAL, 0, FALSE);
		cass_hatch(b, d->x + p, d->y + p, d->w - 2 * p, d->h - 2 * p, 12, 5, phase, PCB_GOLD);
		return;
	}
	int v = CLAMP(0, d->d2, MAX(1, d->d1));
	int bar = d->x + p + (int)((long)(d->w - 2 * p) * v / MAX(1, d->d1));
	const char *label = d->dp;
	if (!label) {
		snprintf(buf, sizeof(buf), "%d%%", 100 * v / MAX(1, d->d1));
		label = buf;
	}
	gauge(b, d->x, d->y, d->w, d->h, dis(d) ? CELL_DISABLED : CELL_NORMAL, bar, FALSE);
	split_text(b, label, d->x + d->w / 2, d->y + (d->h - th()) / 2, bar, d->x + p, d->x + d->w - 1 - p);
}

/* Tabs: separate cells along the top, round on top; unselected ones are
 * grey beacon-off cells, the selected one a teal cell; the body below */
static void cs_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	int x, y, w, h, top = d->y + M.tab_h;
	cell(b, d->x, top, d->w, d->y + d->h - top, sq(), CELL_NORMAL, PCB_TEAL_DARK);
	CASS_SHAPE s = cass_shape(CASS_ROUND, CASS_ROUND, CASS_SQUARE, CASS_SQUARE, 6);
	for (int i = 0; names && names[i]; i++) {
		if (!gui_tab_rect(d, i, &x, &y, &w, &h))
			break;
		int sel = i == d->d1, off = (d->d2 >> i) & 1 || dis(d);
		w -= 2; /* separate cells, 2 px apart */
		if (sel)
			cell(b, x, y, w, h - 2, s, off ? CELL_DISABLED : foc(d) ? CELL_FOCUS : CELL_NORMAL, PCB_TEAL);
		else
			cass_cell_shape(b, x, y + 3, w, h - 5, s, OL, PCB_WIN_BD, BD, PCB_BCN_OFF_BD, PCB_BCN_OFF);
		gui_textout_ex(b, names[i], x + w / 2, y + (h - 2 - th()) / 2 + (sel ? 0 : 2),
		               off ? PCB_TEXT_DIS : PCB_TEXT, -1, TRUE);
	}
}

/* ── images, feedback ─────────────────────────────────────────────────── */

static void cs_desktop_icon(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int sel = d->flags & D_SELECTED, iy = d->y;
	if (icon) {
		int ix = d->x + (d->w - icon->w) / 2;
		gui_draw_alpha(b, icon, ix, iy);
		if (sel)
			tint_icon(b, icon, ix, iy, PCB_GOLD, 110);
		iy += icon->h + 3;
	}
	if (d->dp2) {
		int tw = gui_strlen(d->dp2), tx = d->x + (d->w - tw) / 2;
		rectfill(b, tx - 3, iy, tx + tw + 2, iy + th() + 1, sel ? PCB_GOLD : PCB_DESK);
		gui_textout_ex(b, d->dp2, tx, iy + 1, sel ? PCB_INK : PCB_TEXT, -1, FALSE);
	}
}

/* Tooltip: the focused-button look (white, teal border, cut corner) */
static void cs_tooltip(BITMAP *b, DIALOG *d) {
	cass_cell_shape(b, d->x, d->y, d->w, d->h, cut(), 0, -1, BD, PCB_TEAL, PCB_TEXT);
	if (d->dp)
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w, d->h, 0, PCB_INK, TRUE, TRUE);
}

/* 3-px-stroke "i" for the 32x32 alert icons */
static void glyph_i(BITMAP *b, int x, int y, int col) {
	rectfill(b, x + 14, y + 7, x + 17, y + 10, col);
	rectfill(b, x + 14, y + 13, x + 17, y + 23, col);
	rectfill(b, x + 12, y + 13, x + 13, y + 15, col);
	rectfill(b, x + 12, y + 22, x + 19, y + 24, col);
}

static void cs_alert_icon(BITMAP *b, int kind, int x, int y) {
	switch (kind) {
		case GUI_ALERT_STOP: /* a critical beacon crossed by the placeholder X */
			beacon(b, x, y, 32, 32, cut(), TRUE, OL);
			for (int t = 0; t < 3; t++) {
				cass_aa_line(b, x + 8 + t, y + 8, x + 23, y + 23 - t, PCB_INK);
				cass_aa_line(b, x + 8, y + 8 + t, x + 23 - t, y + 23, PCB_INK);
				cass_aa_line(b, x + 23 - t, y + 8, x + 8, y + 23 - t, PCB_INK);
				cass_aa_line(b, x + 23, y + 8 + t, x + 8 + t, y + 23, PCB_INK);
			}
			break;
		case GUI_ALERT_CAUTION: /* the stripes cell with a "!" plate */
			cell(b, x, y, 32, 32, sq(), CELL_NORMAL, PCB_TEAL);
			cass_hatch(b, x + FR, y + FR, 32 - 2 * FR, 32 - 2 * FR, 7, 2, 0, PCB_GOLD);
			rectfill(b, x + 11, y + 5, x + 20, y + 26, PCB_TEAL);
			rectfill(b, x + 14, y + 8, x + 17, y + 18, PCB_TEXT);
			rectfill(b, x + 14, y + 21, x + 17, y + 23, PCB_TEXT);
			break;
		case GUI_ALERT_INFO: /* a label cell */
			cell(b, x, y, 32, 32, sq(), CELL_NORMAL, PCB_TEAL);
			glyph_i(b, x, y, PCB_TEXT);
			break;
		default: { /* note: a button */
			int fg;
			button_cell(b, x, y, 32, 32, cut(), BTN_IDLE, FALSE, &fg);
			glyph_i(b, x, y, fg);
		}
	}
}

/* Cursors: '#' black outline, '.' white, 'o' gold */
static const char *const cur_arrow[] = {
	"#",          "##",         "#.#",        "#..#",       "#...#",      "#....#",     "#.....#",
	"#......#",   "#.......#",  "#........#", "#.....####", "#..#..#",    "#.# #..#",   "##  #..#",
	"#    #..#",  "      #..#", "      ###",  NULL};
static const char *const cur_busy[] = { /* a little gauge filling up */
	"################", "#..............#", "#.############.#", "#.#oooooo#   #.#", "#.#oooooo#   #.#",
	"#.#oooooo#   #.#", "#.#oooooo#   #.#", "#.############.#", "#..............#", "################",
	NULL};
static const char *const cur_ibeam[] = {"###.###", "#..#..#", "###.###", "  #.#", "  #.#", "  #.#", "  #.#",
                                        "  #.#",   "  #.#",   "  #.#",   "  #.#", "###.###", "#..#..#", "###.###",
                                        NULL};

static void cursor_art(BITMAP *b, const char *const *art, int x, int y) {
	for (int j = 0; art[j]; j++)
		for (int i = 0; art[j][i]; i++) {
			int c = art[j][i];
			if (c == '#')
				putpixel(b, x + i, y + j, PCB_INK);
			else if (c == '.')
				putpixel(b, x + i, y + j, PCB_TEXT);
			else if (c == 'o')
				putpixel(b, x + i, y + j, PCB_GOLD);
		}
}

static void cs_cursor(BITMAP *b, int kind, int x, int y) {
	if (kind == GUI_CURSOR_BUSY)
		cursor_art(b, cur_busy, x - 8, y - 5);
	else if (kind == GUI_CURSOR_IBEAM)
		cursor_art(b, cur_ibeam, x - 3, y - 7);
	else
		cursor_art(b, cur_arrow, x, y);
}

GUI_THEME gui_theme_cassette = {
	.name = "cassette",
	.title = "Cassette (PCB)",
	.load = cassette_load,
	.clear = cs_clear,
	.desktop = cs_desktop,
	.box = cs_box,
	.shadow_box = cs_shadow_box,
	.panel = cs_panel,
	.groupbox = cs_groupbox,
	.separator = cs_separator,
	.window = cs_window,
	.window_part = cs_window_part,
	.dialog_frame = cs_dialog_frame,
	.statusbar = cs_statusbar,
	.menu_bar = cs_menu_bar,
	.menu_popup = cs_menu_popup,
	.menu_item = cs_menu_item,
	.button = cs_button,
	.toggle = cs_toggle,
	.icon = cs_icon,
	.icon_button = cs_icon_button,
	.bevel_button = cs_bevel_button,
	.switch_ = cs_switch,
	.check = cs_check,
	.radio = cs_radio,
	.popup = cs_popup,
	.stepper = cs_stepper,
	.text = cs_text,
	.edit = cs_edit,
	.textbox = cs_textbox,
	.list = cs_list,
	.icon_list = cs_icon_list,
	.tree = cs_tree,
	.slider = cs_slider,
	.scrollbar = cs_scrollbar,
	.progress = cs_progress,
	.tabs = cs_tabs,
	.desktop_icon = cs_desktop_icon,
	.tooltip = cs_tooltip,
	.alert_icon = cs_alert_icon,
	.cursor = cs_cursor,
};
