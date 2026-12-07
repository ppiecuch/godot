/*
 * al_gui_theme_classickit.c - the "classickit" theme: magnesium faces, 2 px
 * bevels and a navy pinstriped title bar (ui_classickit.h, demo3 panel 2).
 *
 * From demo3's ClassicKit panel:
 *   - the window: black outline, magnesium body, ck_window_bevel, and the
 *     navy title bar with white pinstripes, a bevelled close box and the
 *     title on a navy plate in Allegro's 8x8 font (ck_window);
 *   - push buttons: ck_button_bevel on magnesium (the nav / Go buttons);
 *   - fields: white with ck_inset_bevel (the address bar), content wells;
 *   - the scroll bar: silver track, bevelled arrow buttons, a window-
 *     bevelled thumb (ck_vscrollbar);
 *   - the status bar: magnesium with sunken cells;
 *   - the progress bar: navy blocks in a sunken trough (ck_progress);
 *   - the tool bar: magnesium strip with a black bottom line (menu bar).
 * Built from the same bevels and palette (the kit does not show them):
 * pressed = the inverted bevel, the default button's black ring, Windows
 * 3.x/95-era check, radio, combo, trackbar, tabs and tree; navy selection
 * (the title colour); dotted focus rectangles; MS Sans Serif 11 px
 * (classic_font_mssans.h) for controls and menus, winreg10 for small text,
 * Fixedsys for mono. Alert icons use the VGA red/yellow of the period.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_classickit.h"
#include "classic_font_mssans.h"
#include "classic_font_fixedsys.h"
#include "classic_font_winreg.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

static int ugetat(const char *s, int i) { return ugetc(s + uoffset(s, i)); }

#define M (gui_theme_classickit.m)
#define TB 20 /* title bar height (demo3) */

#define CK_GREY makecol(128, 128, 128)  /* etched lines, disabled text */
#define CK_RED makecol(192, 0, 0)       /* stop icon (VGA) */
#define CK_YELLOW makecol(255, 255, 0)  /* caution icon (VGA) */

static int th(void) { return gui_font_height(gui_current_font()); }
static int dis(const DIALOG *d) { return d->flags & D_DISABLED; }
static int foc(const DIALOG *d) { return d->flags & D_GOTFOCUS; }

typedef struct { int l, t, r, b; } CLIP;
static CLIP clip_push(BITMAP *b, int x1, int y1, int x2, int y2) {
	CLIP c;
	get_clip_rect(b, &c.l, &c.t, &c.r, &c.b);
	add_clip_rect(b, x1, y1, x2, y2);
	return c;
}
static void clip_pop(BITMAP *b, CLIP c) { set_clip_rect(b, c.l, c.t, c.r, c.b); }

/* Text in the current font: black, or engraved (white under grey) when disabled */
static void text(BITMAP *b, const char *s, int x, int y, int disabled, int centre) {
	if (disabled) {
		gui_textout_ex(b, s, x + 1, y + 1, CK_WHITE, -1, centre);
		gui_textout_ex(b, s, x, y, CK_GREY, -1, centre);
	} else
		gui_textout_ex(b, s, x, y, CK_BLACK, -1, centre);
}

static void focus_rect(BITMAP *b, int x1, int y1, int x2, int y2, int fg, int bg) {
	gui_dotted_rect(b, x1, y1, x2, y2, fg, bg);
}

/* The pressed button: black / dark grey top left, white bottom right */
static void pressed_bevel(BITMAP *b, int x, int y, int w, int h) {
	gui_bevel2(b, x, y, w, h, CK_BLACK, CK_WHITE, CK_DARK, CK_MAG);
}

static void pressed_face(BITMAP *b, int x, int y, int w, int h, int face) {
	rectfill(b, x, y, x + w - 1, y + h - 1, face);
	pressed_bevel(b, x, y, w, h);
}

/* Etched line / frame (grey + white) */
static void etched_hline(BITMAP *b, int x1, int x2, int y) {
	hline(b, x1, y, x2, CK_GREY);
	hline(b, x1, y + 1, x2, CK_WHITE);
}

static void etched_rect(BITMAP *b, int x, int y, int w, int h) {
	rect(b, x, y, x + w - 2, y + h - 2, CK_GREY);
	rect(b, x + 1, y + 1, x + w - 1, y + h - 1, CK_WHITE);
	putpixel(b, x + w - 2, y + 1, CK_WHITE); /* the light line crosses the dark one */
}

/* 50% dither of col over the opaque pixels of an icon (selected icons) */
static void dither_icon(BITMAP *b, BITMAP *icon, int x, int y, int col) {
	if (!icon || bitmap_color_depth(icon) != 32)
		return;
	for (int j = 0; j < icon->h; j++)
		for (int i = (j & 1); i < icon->w; i += 2)
			if (geta32(getpixel(icon, i, j)) > 128)
				putpixel(b, x + i, y + j, col);
}

static void art(BITMAP *b, const char *const *rows, int x, int y, const char *keys, const int *cols) {
	for (int j = 0; rows[j]; j++)
		for (int i = 0; rows[j][i]; i++) {
			const char *k = strchr(keys, rows[j][i]);
			if (rows[j][i] != ' ' && k)
				putpixel(b, x + i, y + j, cols[k - keys]);
		}
}

/* Windows-era check mark, 7x7 */
static const char *const tick_art[] = {"      #", "     ##", "#   ###", "## ### ", "#####  ", " ###   ", "  #    ",
                                       NULL};
static void tick(BITMAP *b, int x, int y, int col) {
	int cols[1] = {col};
	art(b, tick_art, x, y, "#", cols);
}

/* ── load ─────────────────────────────────────────────────────────────── */

static void classickit_load(GUI_THEME *t) {
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = &mssans11_font;
		t->fonts[i].aa = NULL;
		t->fonts[i].y_offset = 0;
	}
	/* the generated fonts have a 2 px space; MS Sans Serif's is wider */
	mssans11_0x20.w = 4;
	winreg10_0x20.w = 3;
	t->fonts[GUI_FONT_TITLE].font = font; /* the title bar's 8x8 (demo3) */
	t->fonts[GUI_FONT_SMALL].font = &winreg10_font;
	t->fonts[GUI_FONT_MONO].font = &fixedsys12_font;
	t->c.fg = CK_BLACK;
	t->c.bg = CK_MAG;
	t->c.mg = CK_GREY;
	t->c.text = CK_BLACK;
	t->c.text_disabled = CK_GREY;
	t->c.face = CK_MAG;
	t->c.light = CK_WHITE;
	t->c.shadow = CK_DARK;
	t->c.dark = CK_BLACK;
	t->c.field = CK_WHITE;
	t->c.field_text = CK_BLACK;
	t->c.select = CK_MID;
	t->c.select_text = CK_WHITE;
	t->c.desktop = CK_CONTENT;
	t->c.window = CK_MAG;
	t->c.title = CK_MID;
	t->c.title_text = CK_WHITE;
	t->c.accent = CK_MID;

	int h = text_height(&mssans11_font);
	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = 1;
	/* menus: the tool-bar strip; pop-ups are magnesium with the window bevel */
	m->menu_bar_h = 20;
	m->menu_item_h = h + 6;
	m->menu_sep_h = 8;
	m->menu_bar_pad = 16;
	m->menu_pad = 18 + 16 + 4;
	m->menu_child_w = 14;
	m->menu_frame = 2;
	m->menu_frame_extra = 0;
	m->menu_bar_x0 = 4;
	m->menu_drop_dx = 0;
	m->menu_drop_dy = 0;
	m->menu_sub_dx = 3;
	m->menu_sub_dy = -2;
	m->button_h = 22; /* demo3's nav buttons */
	m->button_pad = 12;
	m->check_h = 18;
	m->edit_h = 20;
	m->edit_pad = 4;
	m->textbox_pad = 4;
	m->row_h = h + 2;
	m->list_pad = 2;
	/* demo3: an 18 px bar over the right edge of a sunken well, 2 px in */
	m->scroll_w = 18;
	m->scroll_arrow = 18;
	m->scroll_min_thumb = 16;
	m->scroll_inset = 2;
	m->icon_cell_w = 64;
	m->icon_cell_h = 58;
	m->tree_indent = 16;
	m->slider_handle = 11;
	m->slider_h = 22;
	m->progress_h = 18;
	m->stepper_w = 16;
	m->popup_h = 22;
	m->title_h = 3 + TB + 3; /* demo3: content starts 26 px down */
	m->frame = 3;
	m->statusbar_h = h + 6;
	m->tab_h = 22;
	m->tab_pad = 10;
	m->tab_overlap = 0;
	m->groupbox_top = h + 2;
	m->alert_style = GUI_ALERT_STYLE_ICON;
	m->alert_pad = 12;
	m->alert_icon = 32;
	m->alert_button_w = 72;
	m->alert_button_h = 22;
	m->spacing = 6;
	m->margin = 8;
}

/* ── surfaces ─────────────────────────────────────────────────────────── */

static void ck_clear(BITMAP *b, DIALOG *d) { clear_to_color(b, CK_MAG); }

static void ck_desktop_draw(BITMAP *b, DIALOG *d) {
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
			rectfill(b, d->x, d->y, x2, y2, CK_CONTENT);
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
			break;
		default: /* the grey of demo3's empty content well */
			rectfill(b, d->x, d->y, x2, y2, CK_CONTENT);
	}
}

static void ck_box(BITMAP *b, DIALOG *d) {
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_MAG);
	ck_window_bevel(b, d->x, d->y, d->w, d->h);
}

/* d_shadow_box_proc: the window body without a title bar */
static void ck_shadow_box(BITMAP *b, DIALOG *d) {
	rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_BLACK);
	rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2, CK_MAG);
	ck_window_bevel(b, d->x + 1, d->y + 1, d->w - 2, d->h - 2);
}

static void ck_panel(BITMAP *b, DIALOG *d) {
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	switch (d->d1) {
		case GUI_PANEL_RAISED: ck_box(b, d); break;
		case GUI_PANEL_INSET:
			rectfill(b, d->x, d->y, x2, y2, CK_MAG);
			ck_inset_bevel(b, d->x, d->y, d->w, d->h);
			break;
		case GUI_PANEL_INVERTED: rectfill(b, d->x, d->y, x2, y2, CK_MID); break;
		default: rectfill(b, d->x, d->y, x2, y2, CK_MAG);
	}
}

static void ck_groupbox(BITMAP *b, DIALOG *d) {
	int top = d->y + th() / 2;
	etched_rect(b, d->x, top, d->w, d->y + d->h - top);
	if (d->dp && ugetc(d->dp)) {
		int w = gui_strlen(d->dp);
		rectfill(b, d->x + 6, d->y, d->x + 11 + w, d->y + th() - 1, CK_MAG);
		text(b, d->dp, d->x + 9, d->y, dis(d), FALSE);
	}
}

static void ck_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h)
		etched_hline(b, d->x, d->x + d->w - 1, d->y + d->h / 2 - 1);
	else {
		vline(b, d->x + d->w / 2 - 1, d->y, d->y + d->h - 1, CK_GREY);
		vline(b, d->x + d->w / 2, d->y, d->y + d->h - 1, CK_WHITE);
	}
}

/* ── windows (demo3's ck_window) ─────────────────────────────────────── */

static int ck_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	int flags = d->d1, bs = 13, by = d->y + 3 + (TB - bs) / 2;
	int rx = d->x + d->w - 6 - bs;
	switch (part) {
		case GUI_PART_CLIENT: {
			/* below the info line when there is one */
			int info = d->dp2 ? text_height(&mssans11_font) + 6 : 0;
			*x = d->x + 3;
			*y = d->y + M.title_h + info;
			*w = d->w - 6;
			*h = d->h - M.title_h - info - 3;
			return *h > 0 && *w > 0;
		}
		case GUI_PART_TITLE:
			*x = d->x;
			*y = d->y;
			*w = d->w;
			*h = M.title_h;
			return 1;
		case GUI_PART_CLOSE:
			if (!(flags & GUI_WIN_CLOSE)) return 0;
			*x = d->x + 6;
			*y = by;
			*w = *h = bs;
			return 1;
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
			if (!(flags & (part == GUI_PART_ZOOM ? GUI_WIN_ZOOM : GUI_WIN_MAXIMIZE))) return 0;
			*x = rx;
			*y = by;
			*w = *h = bs;
			return 1;
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE:
			if (!(flags & (part == GUI_PART_COLLAPSE ? GUI_WIN_COLLAPSE : GUI_WIN_MINIMIZE))) return 0;
			*x = rx - ((flags & (GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE)) ? bs + 4 : 0);
			*y = by;
			*w = *h = bs;
			return 1;
		case GUI_PART_HELP: {
			int n = !!(flags & (GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE)) + !!(flags & (GUI_WIN_COLLAPSE | GUI_WIN_MINIMIZE));
			if (!(flags & GUI_WIN_HELP)) return 0;
			*x = rx - n * (bs + 4);
			*y = by;
			*w = *h = bs;
			return 1;
		}
		case GUI_PART_GROW:
			if (!(flags & GUI_WIN_GROW)) return 0;
			*w = *h = 16;
			*x = d->x + d->w - 3 - *w;
			*y = d->y + d->h - 3 - *h;
			return 1;
		case GUI_PART_INFO:
			if (!d->dp2) return 0;
			*x = d->x + 3;
			*y = d->y + M.title_h;
			*w = d->w - 6;
			*h = text_height(&mssans11_font) + 6;
			return 1;
	}
	return 0;
}

/* The title bar of ck_title_bar_ex with boxes on both sides: stripes run
 * between them; inactive = a plain grey bar without stripes or boxes. */
static void title_bar(BITMAP *b, int x, int y, int w, const char *title, int active, int lx, int rx) {
	int tbx = x + 3, tby = y + 3, tbw = w - 6;
	rectfill(b, tbx, tby, tbx + tbw - 1, tby + TB - 1, active ? CK_MID : CK_DARK);
	if (active)
		for (int sy = tby + 5; sy < tby + TB - 4; sy += 2)
			hline(b, lx, sy, rx, CK_WHITE);
	if (title && ugetc(title)) {
		const GUI_FONT *old = gui_set_current_font(&gui_theme_classickit.fonts[GUI_FONT_TITLE]);
		int tw = gui_strlen(title), avail = rx - lx - 8;
		int ty = tby + (TB - th()) / 2;
		if (tw > avail && avail > 0) {
			rectfill(b, lx, tby + 2, rx, tby + TB - 3, active ? CK_MID : CK_DARK);
			gui_theme_text_fit(b, GUI_FONT_TITLE, title, lx + 4, ty, avail, active ? CK_WHITE : CK_MAG);
		} else {
			int tx = tbx + (tbw - tw) / 2;
			rectfill(b, tx - 4, tby + 2, tx + tw + 3, tby + TB - 3, active ? CK_MID : CK_DARK);
			gui_textout_ex(b, title, tx, ty, active ? CK_WHITE : CK_MAG, -1, FALSE);
		}
		gui_set_current_font(old);
	}
}

static void window_box(BITMAP *b, int part, int x, int y, int s, int on) {
	if (on)
		pressed_face(b, x, y, s, s, CK_MAG);
	else
		ck_close_box(b, x, y, s);
	int o = on ? 1 : 0;
	switch (part) {
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
			rect(b, x + 3 + o, y + 3 + o, x + s - 4 + o, y + s - 4 + o, CK_BLACK);
			hline(b, x + 3 + o, y + 4 + o, x + s - 4 + o, CK_BLACK);
			break;
		case GUI_PART_COLLAPSE: /* window shade */
			hline(b, x + 3 + o, y + 4 + o, x + s - 4 + o, CK_BLACK);
			hline(b, x + 3 + o, y + 6 + o, x + s - 4 + o, CK_BLACK);
			break;
		case GUI_PART_MINIMIZE:
			hline(b, x + 3 + o, y + s - 5 + o, x + s - 4 + o, CK_BLACK);
			hline(b, x + 3 + o, y + s - 4 + o, x + s - 4 + o, CK_BLACK);
			break;
		case GUI_PART_HELP:
			textout_centre_ex(b, font, "?", x + s / 2 + o, y + (s - 8) / 2 + o, CK_BLACK, -1);
			break;
		default: /* close: an empty box, as in demo3 */
			break;
	}
}

static void ck_window_draw(BITMAP *b, DIALOG *d, int pressed) {
	int active = !(d->flags & D_INACTIVE), x, y, w, h;
	CLIP c = clip_push(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1);
	int wh = MAX(d->h, M.title_h + 1);
	rect(b, d->x, d->y, d->x + d->w - 1, d->y + wh - 1, CK_BLACK);
	rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + wh - 2, CK_MAG);
	ck_window_bevel(b, d->x + 1, d->y + 1, d->w - 2, wh - 2);
	static const int boxes[] = {GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_MAXIMIZE, GUI_PART_COLLAPSE,
	                            GUI_PART_MINIMIZE, GUI_PART_HELP};
	int lx = d->x + 6, rx = d->x + d->w - 5;
	for (int i = 0; i < 6; i++)
		if (ck_window_part(d, boxes[i], &x, &y, &w, &h)) {
			if (boxes[i] == GUI_PART_CLOSE)
				lx = MAX(lx, x + w + 4);
			else
				rx = MIN(rx, x - 4);
		}
	title_bar(b, d->x, d->y, d->w, d->dp, active, lx, rx);
	if (active) /* Mac: an inactive window hides its boxes */
		for (int i = 0; i < 6; i++)
			if (ck_window_part(d, boxes[i], &x, &y, &w, &h))
				window_box(b, boxes[i], x, y, w, pressed == boxes[i]);
	if (d->d2 <= 0) {
		if (ck_window_part(d, GUI_PART_INFO, &x, &y, &w, &h)) {
			/* the tool-bar strip of demo3's browser */
			gui_textout_ex(b, d->dp2, x + 4, y + (h - 1 - th()) / 2, CK_BLACK, -1, FALSE);
			hline(b, x, y + h - 1, x + w - 1, CK_BLACK);
		}
		if (ck_window_part(d, GUI_PART_GROW, &x, &y, &w, &h)) {
			ck_button_face(b, x, y, w, h);
			rect(b, x + 4, y + 4, x + 11, y + 11, CK_BLACK);
			rect(b, x + 3, y + 3, x + 8, y + 8, CK_BLACK);
			rectfill(b, x + 4, y + 4, x + 7, y + 7, CK_MAG);
		}
	}
	clip_pop(b, c);
}

static void ck_dialog_frame(BITMAP *b, DIALOG *d) {
	ck_shadow_box(b, d);
	if (d->dp && ugetc(d->dp))
		title_bar(b, d->x, d->y, d->w, d->dp, TRUE, d->x + 6, d->x + d->w - 5);
}

/* Status bar: magnesium with a sunken cell per field (demo3) */
static void ck_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *f, *last;
	int x = d->x, x2 = d->x + d->w - 1;
	rectfill(b, d->x, d->y, x2, d->y + d->h - 1, CK_MAG);
	if (!d->dp)
		return;
	ustrzcpy(buf, sizeof(buf), d->dp);
	for (f = ustrtok_r(buf, "\t", &last); f && x < x2; f = ustrtok_r(NULL, "\t", &last)) {
		int cw = MIN(MAX(d->w / 3, gui_strlen(f) + 10), x2 - x + 1);
		ck_inset_bevel(b, x, d->y + 1, cw, d->h - 2);
		CLIP c = clip_push(b, x + 2, d->y, x + cw - 3, d->y + d->h - 1);
		gui_textout_ex(b, f, x + 4, d->y + (d->h - th()) / 2, CK_BLACK, -1, FALSE);
		clip_pop(b, c);
		x += cw + 2;
	}
}

/* ── menus ───────────────────────────────────────────────────────────── */

/* the browser's tool-bar strip: magnesium, black bottom line */
static void ck_menu_bar(BITMAP *b, int x, int y, int w, int h) {
	rectfill(b, x, y, x + w - 1, y + h - 1, CK_MAG);
	hline(b, x, y + h - 1, x + w - 1, CK_BLACK);
}

static void ck_menu_popup(BITMAP *b, int x, int y, int w, int h) {
	rectfill(b, x, y, x + w - 1, y + h - 1, CK_MAG);
	ck_window_bevel(b, x, y, w, h);
}

static char *split_around_tab(const char *s, char **tok1, char **tok2) {
	char *buf = _al_ustrdup(s), *last;
	*tok1 = ustrtok_r(buf, "\t", &last);
	*tok2 = ustrtok_r(NULL, "", &last);
	return buf;
}

static void ck_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel) {
	int disabled = m->flags & D_DISABLED;
	char *buf, *tok1, *tok2;
	if (!ugetc(m->text)) {
		rectfill(b, x, y, x + w - 1, y + h - 1, CK_MAG);
		etched_hline(b, x + 1, x + w - 2, y + h / 2 - 1);
		return;
	}
	rectfill(b, x, y, x + w - 1, y + h - 1, sel ? CK_MID : CK_MAG);
	int fg = sel ? (disabled ? CK_MAG : CK_WHITE) : CK_BLACK;
	int ty = y + (h - th() + 1) / 2;
	buf = split_around_tab(m->text, &tok1, &tok2);
	int tx = bar ? x + M.menu_bar_pad / 2 : x + 18;
	if (!bar && m->dp) {
		BITMAP *icon = m->dp;
		if (icon->h <= h && !(m->flags & D_SELECTED))
			gui_draw_alpha(b, icon, x + 1, y + (h - icon->h) / 2);
	}
	if (disabled && !sel) {
		if (tok1)
			text(b, tok1, tx, ty, TRUE, FALSE);
		if (tok2)
			text(b, tok2, x + w - gui_strlen(tok2) - 10, ty, TRUE, FALSE);
	} else {
		if (tok1)
			gui_textout_ex(b, tok1, tx, ty, fg, -1, FALSE);
		if (tok2)
			gui_textout_ex(b, tok2, x + w - gui_strlen(tok2) - 10, ty, fg, -1, FALSE);
	}
	if (m->child && !bar)
		gui_arrow(b, x + w - 8, y + h / 2, 4, 3, disabled && !sel ? CK_GREY : fg);
	if (m->flags & D_SELECTED)
		tick(b, x + 6, y + (h - 7) / 2, disabled && !sel ? CK_GREY : fg);
	free(buf);
}

/* ── buttons ─────────────────────────────────────────────────────────── */

/* Push button: ck_button_bevel; pressed = the inverted bevel with the label
 * nudged; default = a black ring; focus = a dotted rectangle */
static void button_frame(BITMAP *b, DIALOG *d, int face_on, int *g) {
	int x = d->x, y = d->y, w = d->w, h = d->h;
	if (d->flags & D_DEFAULT) {
		rect(b, x, y, x + w - 1, y + h - 1, CK_BLACK);
		x++, y++, w -= 2, h -= 2;
	}
	if (d->flags & D_SELECTED) {
		pressed_face(b, x, y, w, h, CK_MAG);
		if (face_on && !(d->flags & D_PRESSED))
			gui_checker(b, x + 2, y + 2, x + w - 3, y + h - 3, CK_MAG, CK_WHITE); /* latched toggle */
		*g = 1;
	} else {
		ck_button_face(b, x, y, w, h);
		*g = 0;
	}
}

static void button_label(BITMAP *b, DIALOG *d, int g) {
	if (!d->dp)
		return;
	int ty = d->y + (d->h - th()) / 2 + g, cx = d->x + d->w / 2 + g;
	text(b, d->dp, cx, ty, dis(d), TRUE);
	if (foc(d) && !dis(d)) {
		int tw = gui_strlen(d->dp), in = (d->flags & D_DEFAULT) ? 5 : 4;
		int x1 = MAX(d->x + in, cx - tw / 2 - 3), x2 = MIN(d->x + d->w - 1 - in, cx - tw / 2 + tw + 2);
		focus_rect(b, x1 + g, ty - 1, x2, ty + th(), CK_BLACK, (d->flags & D_SELECTED) ? CK_WHITE : CK_MAG);
	}
}

static void ck_button(BITMAP *b, DIALOG *d) {
	int g;
	button_frame(b, d, FALSE, &g);
	button_label(b, d, g);
}

static void ck_toggle(BITMAP *b, DIALOG *d) {
	int g;
	button_frame(b, d, TRUE, &g);
	button_label(b, d, g);
}

static void ck_icon_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	DIALOG t = *d;
	int g;
	t.flags &= ~D_DEFAULT;
	button_frame(b, &t, FALSE, &g);
	int lw = d->dp2 ? gui_strlen(d->dp2) + 4 : 0, iw = icon ? icon->w : 0;
	int x = d->x + (d->w - iw - lw) / 2 + g;
	CLIP c = clip_push(b, d->x + 2, d->y + 2, d->x + d->w - 3, d->y + d->h - 3);
	if (icon) {
		int iy = d->y + (d->h - icon->h) / 2 + g;
		gui_draw_alpha(b, icon, x, iy);
		if (dis(d))
			dither_icon(b, icon, x, iy, CK_MAG);
	}
	if (d->dp2)
		text(b, d->dp2, x + iw + 4, d->y + (d->h - th()) / 2 + g, dis(d), FALSE);
	clip_pop(b, c);
	if (foc(d) && !dis(d))
		focus_rect(b, d->x + 4, d->y + 4, d->x + d->w - 5, d->y + d->h - 5, CK_BLACK, CK_MAG);
}

/* Bevel button: icon above label on a raised face; on = sunken silver */
static void ck_bevel_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp2;
	int g = 0;
	if (d->flags & D_SELECTED) {
		pressed_face(b, d->x, d->y, d->w, d->h, CK_SILVER);
		g = 1;
	} else
		ck_button_face(b, d->x, d->y, d->w, d->h);
	int ty = d->y + (d->h - th()) / 2 + g;
	if (icon) {
		int iy = d->y + (d->h - icon->h - (d->dp ? th() + 2 : 0)) / 2 + g;
		gui_draw_alpha(b, icon, d->x + (d->w - icon->w) / 2 + g, iy);
		ty = iy + icon->h + 2;
	}
	if (d->dp)
		text(b, d->dp, d->x + d->w / 2 + g, ty, dis(d), TRUE);
	if (foc(d) && !dis(d))
		focus_rect(b, d->x + 4 + g, d->y + 4 + g, d->x + d->w - 5, d->y + d->h - 5, CK_BLACK,
		           (d->flags & D_SELECTED) ? CK_SILVER : CK_MAG);
}

/* Label right of a control, dotted focus rectangle around it */
static void side_label(BITMAP *b, DIALOG *d, int x) {
	if (!d->dp)
		return;
	int ty = d->y + (d->h - th()) / 2;
	text(b, d->dp, x, ty, dis(d), FALSE);
	if (foc(d))
		focus_rect(b, x - 2, ty - 1, x + gui_strlen(d->dp) + 1, ty + th(), CK_BLACK, CK_MAG);
}

/* Switch: a sunken white trough (navy when on) with a raised knob */
static void ck_switch(BITMAP *b, DIALOG *d) {
	int on = d->flags & D_SELECTED;
	int h = MIN(d->h, 18), w = h * 2, y = d->y + (d->h - h) / 2;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_MAG);
	rectfill(b, d->x, y, d->x + w - 1, y + h - 1, dis(d) ? CK_MAG : on ? CK_MID : CK_WHITE);
	ck_inset_bevel(b, d->x, y, w, h);
	int kx = on ? d->x + w - h : d->x;
	ck_button_face(b, kx, y, h, h);
	if (dis(d))
		gui_checker(b, kx + 2, y + 2, kx + h - 3, y + h - 3, CK_MAG, CK_WHITE);
	else
		for (int i = 0; i < 3; i++) /* grip */
			vline(b, kx + h / 2 - 3 + 3 * i, y + 5, y + h - 6, CK_DARK);
	side_label(b, d, d->x + w + 6);
}

static void ck_icon(BITMAP *b, DIALOG *d) {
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
		rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + depth - 1, CK_MAG);
		rectfill(b, d->x, d->y, d->x + depth - 1, d->y + d->h - 1, CK_MAG);
	}
	if (foc(d) && d->w > 4 && d->h > 4)
		focus_rect(b, d->x + 2 + depth, d->y + 2 + depth, d->x + d->w - 3, d->y + d->h - 3, CK_BLACK, CK_WHITE);
}

/* ── choices ─────────────────────────────────────────────────────────── */

static void ck_check(BITMAP *b, DIALOG *d) {
	int bs = 13, by = d->y + (d->h - bs) / 2;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_MAG);
	int bx = d->x;
	if (!d->d1 && d->dp) {
		DIALOG t = *d;
		t.w = gui_strlen(d->dp) + 4;
		side_label(b, &t, d->x + 2);
		bx = d->x + t.w + 4;
	}
	rectfill(b, bx, by, bx + bs - 1, by + bs - 1, dis(d) ? CK_MAG : CK_WHITE);
	ck_inset_bevel(b, bx, by, bs, bs);
	int ink = dis(d) ? CK_GREY : CK_BLACK;
	if (d->flags & D_MIXED)
		rectfill(b, bx + 3, by + 5, bx + 9, by + 7, ink);
	else if (d->flags & D_SELECTED)
		tick(b, bx + 3, by + 3, ink);
	if (d->d1)
		side_label(b, d, bx + bs + 5);
}

/* Radio: a round well from the inset bevel's colours, a black dot when on */
static void ck_radio(BITMAP *b, DIALOG *d) {
	int s = 12, x = d->x, y = d->y + (d->h - s) / 2;
	int field = dis(d) ? CK_MAG : CK_WHITE, ink = dis(d) ? CK_GREY : CK_BLACK;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_MAG);
	if (d->d2 == 1) {
		rectfill(b, x, y, x + s - 1, y + s - 1, field);
		ck_inset_bevel(b, x, y, s, s);
		if (d->flags & D_SELECTED)
			rectfill(b, x + 4, y + 4, x + s - 5, y + s - 5, ink);
	} else {
		for (int j = 0; j < s; j++)
			for (int i = 0; i < s; i++) {
				double r = sqrt((i - 5.5) * (i - 5.5) + (j - 5.5) * (j - 5.5));
				int tl = i + j < s - 1;
				int c;
				if (r > 6.2)
					continue;
				else if (r > 5.0)
					c = tl ? CK_GREY : CK_WHITE;
				else if (r > 4.0)
					c = tl ? CK_BLACK : CK_MAG;
				else
					c = field;
				putpixel(b, x + i, y + j, c);
			}
		if (d->flags & D_SELECTED) { /* a 4x4 dot with clipped corners */
			rectfill(b, x + 5, y + 4, x + 6, y + 7, ink);
			rectfill(b, x + 4, y + 5, x + 7, y + 6, ink);
		}
	}
	side_label(b, d, x + s + 5);
}

/* An arrow button of any size (scroll bars, popup, stepper) */
static void arrow_button(BITMAP *b, int x, int y, int w, int h, int dir, int on, int disabled) {
	if (on)
		pressed_face(b, x, y, w, h, CK_MAG);
	else
		ck_button_face(b, x, y, w, h);
	int o = on ? 1 : 0, cx = x + w / 2 + o, cy = y + h / 2 + o;
	if (disabled)
		ck_arrow_col(b, cx + 1, cy + 1, dir, CK_WHITE);
	ck_arrow_col(b, cx, cy, dir, disabled ? CK_GREY : CK_BLACK);
}

/* Popup: the address field + Go button pair as a combo box */
static void ck_popup(BITMAP *b, DIALOG *d, const char *s) {
	int sel = d->flags & D_SELECTED, bw = 16;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, dis(d) ? CK_MAG : CK_WHITE);
	ck_inset_bevel(b, d->x, d->y, d->w, d->h);
	arrow_button(b, d->x + d->w - 2 - bw, d->y + 2, bw, d->h - 4, 1, sel, dis(d));
	int tx = d->x + 5, ty = d->y + (d->h - th()) / 2, tw = d->w - bw - 12;
	if (foc(d) && !dis(d)) {
		rectfill(b, d->x + 3, d->y + 3, d->x + d->w - bw - 4, d->y + d->h - 4, CK_MID);
		gui_theme_text_fit(b, GUI_FONT_CONTROL, s, tx, ty, tw, CK_WHITE);
		focus_rect(b, d->x + 3, d->y + 3, d->x + d->w - bw - 4, d->y + d->h - 4, CK_WHITE, CK_MID);
	} else
		gui_theme_text_fit(b, GUI_FONT_CONTROL, s, tx, ty, tw, dis(d) ? CK_GREY : CK_BLACK);
}

/* Stepper: a field with two small stacked arrow buttons */
static void ck_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	int sw = M.stepper_w, ax = d->x + d->w - sw, mid = d->y + d->h / 2;
	rectfill(b, d->x, d->y, ax - 2, d->y + d->h - 1, dis(d) ? CK_MAG : CK_WHITE);
	ck_inset_bevel(b, d->x, d->y, ax - d->x - 1, d->h);
	arrow_button(b, ax, d->y, sw, mid - d->y, 0, pressed == 1, dis(d));
	arrow_button(b, ax, mid, sw, d->y + d->h - mid, 1, pressed == 2, dis(d));
	snprintf(buf, sizeof(buf), "%d", d->d2);
	int tw = gui_strlen(buf), tx = ax - 6 - tw, ty = d->y + (d->h - th()) / 2;
	if (foc(d) && !dis(d)) {
		rectfill(b, tx - 1, ty, tx + tw, ty + th() - 1, CK_MID);
		gui_textout_ex(b, buf, tx, ty, CK_WHITE, -1, FALSE);
	} else
		gui_textout_ex(b, buf, tx, ty, dis(d) ? CK_GREY : CK_BLACK, -1, FALSE);
}

/* ── text ─────────────────────────────────────────────────────────────── */

static void ck_text(BITMAP *b, DIALOG *d, int align, int role) {
	if (!d->dp)
		return;
	if (align == 1)
		text(b, d->dp, d->x + d->w / 2, d->y, dis(d), TRUE);
	else if (align == 2)
		text(b, d->dp, d->x + d->w - gui_strlen(d->dp), d->y, dis(d), FALSE);
	else
		text(b, d->dp, d->x, d->y, dis(d), FALSE);
}

/* Edit: demo3's address field; a 1 px black caret */
static void ck_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char buf[16], pw[512];
	const GUI_FONT *f = gui_current_font();
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	int l = ustrlen(s), x = 0, inner = d->w - 2 * M.edit_pad, x0 = d->x + M.edit_pad;
	int fh = gui_font_height(f), ty = d->y + (d->h - fh) / 2;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, dis(d) ? CK_MAG : CK_WHITE);
	ck_inset_bevel(b, d->x, d->y, d->w, d->h);
	if (l == 0 && d->dp2 && !foc(d)) {
		gui_theme_text_fit(b, GUI_FONT_CONTROL, d->dp2, x0, ty, inner, CK_GREY);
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
			gui_font_text(b, f, buf, x0 + x, ty, dis(d) ? CK_GREY : CK_BLACK);
		if (p == caret && foc(d))
			vline(b, x0 + x - (ch ? 1 : 0), ty, ty + fh - 2, CK_BLACK);
		x += w;
	}
	clip_pop(b, c);
}

/* ── scroll bars and lists ───────────────────────────────────────────── */

/* demo3's bar inside the rectangle (x, y, w, h), 2 px in along its length */
static void ck_scrollbar_draw(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                              int flags, int pressed) {
	int disabled = flags & D_DISABLED, in = M.scroll_inset, a = M.scroll_arrow;
	int bx = vert ? x : x + in, by = vert ? y + in : y, bw = vert ? w : w - 2 * in, bh = vert ? h - 2 * in : h;
	int len = vert ? h : w, start = vert ? y : x;
	int t0 = start + in + a, tlen = MAX(1, len - 2 * (in + a) - 1), pos, size;
	visible = MIN(visible, total);
	gui_scrollbar_thumb(tlen, total, visible, offset, &pos, &size);
	rectfill(b, bx, by, bx + bw - 1, by + bh - 1, CK_SILVER);
	if (!disabled && (pressed == GUI_SB_TRACK1 || pressed == GUI_SB_TRACK2)) {
		int p1 = pressed == GUI_SB_TRACK1 ? t0 : t0 + pos + size, p2 = pressed == GUI_SB_TRACK1 ? t0 + pos : start + len - in - a - 1;
		if (vert)
			rectfill(b, x, p1, x + w - 1, p2, CK_DARK);
		else
			rectfill(b, p1, y, p2, y + h - 1, CK_DARK);
	}
	if (vert) {
		arrow_button(b, bx, by, bw, a, 0, pressed == GUI_SB_ARROW1, disabled);
		arrow_button(b, bx, by + bh - a, bw, a, 1, pressed == GUI_SB_ARROW2, disabled);
	} else {
		arrow_button(b, bx, by, a, bh, 2, pressed == GUI_SB_ARROW1, disabled);
		arrow_button(b, bx + bw - a, by, a, bh, 3, pressed == GUI_SB_ARROW2, disabled);
	}
	if (disabled || total <= visible)
		return;
	int tx = vert ? x : t0 + pos, ty = vert ? t0 + pos : y, tw = vert ? w : size + 1, tht = vert ? size + 1 : h;
	rectfill(b, tx, ty, tx + tw - 1, ty + tht - 1, CK_MAG);
	ck_window_bevel(b, tx, ty, tw, tht);
	if ((flags & D_GOTFOCUS) || pressed == GUI_SB_THUMB) /* focused thumb: dithered (Windows) */
		gui_checker(b, tx + 2, ty + 2, tx + tw - 3, ty + tht - 3, CK_MAG, pressed == GUI_SB_THUMB ? CK_DARK : CK_WHITE);
}

/* Standalone bar: framed by the sunken bevel it sits in in demo3 */
static void ck_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                         int flags, int pressed) {
	rectfill(b, x, y, x + w - 1, y + h - 1, CK_SILVER);
	ck_inset_bevel(b, x, y, w, h);
	ck_scrollbar_draw(b, x, y, w, h, vert, total, visible, offset, flags, pressed);
}

static void well(BITMAP *b, DIALOG *d) {
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, dis(d) ? CK_MAG : CK_WHITE);
	ck_inset_bevel(b, d->x, d->y, d->w, d->h);
}

static void well_bar(BITMAP *b, DIALOG *d, int total, int visible, int offset) {
	ck_scrollbar_draw(b, d->x + d->w - M.scroll_w, d->y, M.scroll_w, d->h, TRUE, total, visible, offset,
	                  d->flags & D_DISABLED, GUI_SB_NONE);
}

/* Tree expander: a 9x9 box with + or - */
static void expander(BITMAP *b, int x, int y, int open, int disabled) {
	rectfill(b, x, y, x + 8, y + 8, CK_WHITE);
	rect(b, x, y, x + 8, y + 8, CK_GREY);
	hline(b, x + 2, y + 4, x + 6, disabled ? CK_GREY : CK_BLACK);
	if (!open)
		vline(b, x + 4, y + 2, y + 6, disabled ? CK_GREY : CK_BLACK);
}

static void list_rows(BITMAP *b, DIALOG *d, const GUI_LIST *l, int tree) {
	int rh = M.row_h, right = d->x + d->w - 3 - (l->bar ? M.scroll_w - 2 : 0);
	well(b, d);
	CLIP c = clip_push(b, d->x + 2, d->y + 2, right, d->y + d->h - 3);
	for (int i = 0; i < l->rows && l->offset + i < l->size; i++) {
		int idx = l->offset + i, y = d->y + M.list_pad + i * rh, ty = y + (rh - th()) / 2;
		int x = d->x + 4, off = dis(d);
		const char *s;
		if (tree) {
			GUI_ITEM *it = l->item(idx, NULL);
			s = it->text;
			int tx = d->x + M.list_pad + it->depth * M.tree_indent;
			if (it->flags & GUI_ITEM_PARENT)
				expander(b, tx + (M.tree_indent - 9) / 2, y + (rh - 9) / 2, it->flags & GUI_ITEM_EXPANDED, off);
			x = tx + M.tree_indent + 2;
			off |= it->flags & GUI_ITEM_DISABLED;
		} else
			s = l->text(idx, NULL);
		int cur = idx == l->current, sel = l->sel ? l->sel[idx] : cur;
		int x1 = tree ? x : d->x + 2, x2 = tree ? MIN(right, x + gui_strlen(s) + 4) : right;
		if (sel && !dis(d)) {
			rectfill(b, x1, y, x2, y + rh - 1, CK_MID);
			gui_theme_text_fit(b, GUI_FONT_CONTROL, s, x + 2, ty, right - x - 3, CK_WHITE);
		} else
			gui_theme_text_fit(b, GUI_FONT_CONTROL, s, x + 2, ty, right - x - 3, off ? CK_GREY : CK_BLACK);
		if (cur && foc(d))
			focus_rect(b, x1, y, x2, y + rh - 1, sel ? CK_WHITE : CK_BLACK, sel ? CK_MID : CK_WHITE);
	}
	clip_pop(b, c);
	if (l->bar)
		well_bar(b, d, l->size, l->rows, l->offset);
}

static void ck_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, FALSE); }
static void ck_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, TRUE); }

static void ck_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int cw = M.icon_cell_w, ch = M.icon_cell_h, h = th();
	int cols = MAX(1, (d->w - 2 * M.list_pad - M.scroll_w) / cw);
	int rows = l->rows, total_rows = (l->size + cols - 1) / cols;
	well(b, d);
	CLIP c = clip_push(b, d->x + 2, d->y + 2, d->x + d->w - 3, d->y + d->h - 3);
	for (int r = 0; r < rows + 1; r++)
		for (int k = 0; k < cols; k++) {
			int i = (l->offset + r) * cols + k;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = d->x + M.list_pad + k * cw, y = d->y + M.list_pad + r * ch;
			int sel = l->sel ? l->sel[i] : (i == l->current), off = dis(d) || (it->flags & GUI_ITEM_DISABLED);
			if (it->icon) {
				int ix = x + (cw - it->icon->w) / 2, iy = y + 6;
				gui_draw_alpha(b, it->icon, ix, iy);
				if (off)
					dither_icon(b, it->icon, ix, iy, CK_WHITE);
				else if (sel)
					dither_icon(b, it->icon, ix, iy, CK_MID);
			}
			int tw = MIN(gui_strlen(it->text), cw - 4), tx = x + (cw - tw) / 2, ty = y + ch - h - 4;
			if (sel && !off)
				rectfill(b, tx - 2, ty - 1, tx + tw + 1, ty + h, CK_MID);
			gui_theme_text_fit(b, GUI_FONT_CONTROL, it->text, tx, ty, cw - 4,
			                   off ? CK_GREY : sel ? CK_WHITE : CK_BLACK);
			if (i == l->current && foc(d))
				focus_rect(b, tx - 2, ty - 1, tx + tw + 1, ty + h, sel ? CK_WHITE : CK_BLACK, sel ? CK_MID : CK_WHITE);
		}
	clip_pop(b, c);
	if (total_rows > rows)
		well_bar(b, d, total_rows, rows, l->offset);
}

static void ck_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int bar = lines > rows ? M.scroll_w - 1 : 0, pad = M.textbox_pad, h1 = th();
	well(b, d);
	CLIP c = clip_push(b, d->x + 2, d->y + 2, d->x + d->w - 3 - (bar ? M.scroll_w - 2 : 0), d->y + d->h - 3);
	for (int r = 0; r < rows && offset + r < lines; r++)
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x, d->y + r * M.row_h + (M.row_h - h1) / 2, d->w - bar,
		              2 * pad + h1, offset + r, dis(d) ? CK_GREY : CK_BLACK, !(d->flags & D_SELECTED), TRUE);
	clip_pop(b, c);
	if (bar)
		well_bar(b, d, lines, rows, offset);
}

/* ── ranges ───────────────────────────────────────────────────────────── */

/* Trackbar: a sunken groove and a raised thumb */
static void ck_slider(BITMAP *b, DIALOG *d, int pos, int hh, int vert) {
	BITMAP *han = d->dp;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_MAG);
	if (vert) {
		int gx = d->x + d->w / 2 - 2, hy = d->y + d->h - hh - pos;
		gui_bevel2(b, gx, d->y, 4, d->h, CK_GREY, CK_WHITE, CK_BLACK, CK_MAG);
		if (han)
			draw_sprite(b, han, d->x + (d->w - han->w) / 2, hy);
		else {
			ck_button_face(b, d->x + 2, hy, d->w - 4, hh);
			if (dis(d))
				gui_checker(b, d->x + 4, hy + 2, d->x + d->w - 5, hy + hh - 3, CK_MAG, CK_WHITE);
		}
	} else {
		int gy = d->y + d->h / 2 - 2, hx = d->x + pos;
		gui_bevel2(b, d->x, gy, d->w, 4, CK_GREY, CK_WHITE, CK_BLACK, CK_MAG);
		if (han)
			draw_sprite(b, han, hx, d->y + (d->h - han->h) / 2);
		else {
			ck_button_face(b, hx, d->y + 2, hh, d->h - 4);
			if (dis(d))
				gui_checker(b, hx + 2, d->y + 4, hx + hh - 3, d->y + d->h - 5, CK_MAG, CK_WHITE);
		}
	}
	if (foc(d))
		focus_rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_BLACK, CK_MAG);
}

/* Progress: demo3's navy blocks; indeterminate = three marching blocks */
static void ck_progress_draw(BITMAP *b, DIALOG *d) {
	if (d->d2 < 0) {
		ck_progress(b, d->x, d->y, d->w, d->h, 0.0f);
		int ih = d->h - 4, bar = (int)(ih * 0.6f), sp = 4, step = bar + sp;
		int n = MAX(1, (d->w - 4 - sp) / step), phase = (gui_time_ms / 120) % n;
		for (int k = 0; k < MIN(3, n); k++) {
			int bx = d->x + 2 + sp + ((phase + k) % n) * step, by = d->y + 2 + (ih - bar) / 2;
			rectfill(b, bx, by, bx + bar - 1, by + bar - 1, CK_MID);
		}
		return;
	}
	int v = CLAMP(0, d->d2, MAX(1, d->d1));
	ck_progress(b, d->x, d->y, d->w, d->h, (float)v / MAX(1, d->d1));
	if (d->dp) {
		int tw = gui_strlen(d->dp), tx = d->x + (d->w - tw) / 2, ty = d->y + (d->h - th()) / 2;
		rectfill(b, tx - 3, d->y + 2, tx + tw + 2, d->y + d->h - 3, CK_MAG);
		gui_textout_ex(b, d->dp, tx, ty, CK_BLACK, -1, FALSE);
	}
}

/* Tabs: raised tabs on a raised body; the selected one is taller and
 * opens into the body */
static void ck_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	int x, y, w, h, top = d->y + M.tab_h - 2, y2 = d->y + d->h - 1;
	rectfill(b, d->x, top, d->x + d->w - 1, y2, CK_MAG);
	ck_window_bevel(b, d->x, top, d->w, y2 - top + 1);
	for (int i = 0; names && names[i]; i++) {
		if (!gui_tab_rect(d, i, &x, &y, &w, &h))
			break;
		int sel = i == d->d1, off = ((d->d2 >> i) & 1) || dis(d);
		int tx = sel ? x - 1 : x + 1, tw = sel ? w + 2 : w - 2, ty = sel ? y : y + 2;
		int bot = sel ? top + 1 : top - 1;
		rectfill(b, tx, ty + 1, tx + tw - 1, bot, CK_MAG);
		/* white top / left, black + dark right, rounded corners */
		hline(b, tx + 2, ty, tx + tw - 3, CK_WHITE);
		putpixel(b, tx + 1, ty + 1, CK_WHITE);
		vline(b, tx, ty + 2, bot, CK_WHITE);
		vline(b, tx + 1, ty + 2, bot, ck_blend(CK_MAG, CK_WHITE, 128));
		putpixel(b, tx + tw - 2, ty + 1, CK_BLACK);
		vline(b, tx + tw - 1, ty + 2, bot, CK_BLACK);
		vline(b, tx + tw - 2, ty + 2, bot, CK_DARK);
		if (sel)
			rectfill(b, tx + 2, top, tx + tw - 3, top + 1, CK_MAG);
		int lx = x + w / 2, ly = ty + (top - ty - th()) / 2 + 1;
		text(b, names[i], lx, ly, off, TRUE);
		if (sel && foc(d)) {
			int lw = gui_strlen(names[i]);
			focus_rect(b, lx - lw / 2 - 3, ly - 1, lx - lw / 2 + lw + 2, ly + th(), CK_BLACK, CK_MAG);
		}
	}
}

/* ── images, feedback ─────────────────────────────────────────────────── */

static void ck_desktop_icon(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int sel = d->flags & D_SELECTED, iy = d->y;
	if (icon) {
		int ix = d->x + (d->w - icon->w) / 2;
		gui_draw_alpha(b, icon, ix, iy);
		if (sel)
			dither_icon(b, icon, ix, iy, CK_MID);
		iy += icon->h + 3;
	}
	if (d->dp2) {
		int tw = gui_strlen(d->dp2), tx = d->x + (d->w - tw) / 2;
		if (sel)
			rectfill(b, tx - 2, iy, tx + tw + 1, iy + th(), CK_MID);
		gui_textout_ex(b, d->dp2, tx, iy + 1, CK_WHITE, -1, FALSE);
	}
}

static void ck_tooltip(BITMAP *b, DIALOG *d) {
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_SILVER);
	rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, CK_BLACK);
	if (d->dp)
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w, d->h, 0, CK_BLACK, TRUE, TRUE);
}

static void glyph_i(BITMAP *b, int x, int y, int col) {
	rectfill(b, x + 14, y + 7, x + 17, y + 10, col);
	rectfill(b, x + 14, y + 13, x + 17, y + 23, col);
	rectfill(b, x + 12, y + 13, x + 13, y + 14, col);
	rectfill(b, x + 12, y + 23, x + 19, y + 24, col);
}

static void ck_alert_icon(BITMAP *b, int kind, int x, int y) {
	switch (kind) {
		case GUI_ALERT_STOP: { /* Windows-era red stop sign with a white X */
			int o = 9, pts[16] = {x + o, y, x + 31 - o, y, x + 31, y + o, x + 31, y + 31 - o,
			                      x + 31 - o, y + 31, x + o, y + 31, x, y + 31 - o, x, y + o};
			polygon(b, 8, pts, CK_BLACK);
			int in[16] = {x + o, y + 1, x + 31 - o, y + 1, x + 30, y + o, x + 30, y + 31 - o,
			              x + 31 - o, y + 30, x + o, y + 30, x + 1, y + 31 - o, x + 1, y + o};
			polygon(b, 8, in, CK_RED);
			for (int t = -1; t <= 1; t++) {
				line(b, x + 10 + t, y + 10, x + 21 + t, y + 21, CK_WHITE);
				line(b, x + 21 + t, y + 10, x + 10 + t, y + 21, CK_WHITE);
			}
			break;
		}
		case GUI_ALERT_CAUTION: { /* yellow triangle, black ! */
			int pts[6] = {x + 15, y + 1, x + 31, y + 29, x, y + 29};
			polygon(b, 3, pts, CK_BLACK);
			int in[6] = {x + 15, y + 4, x + 28, y + 27, x + 3, y + 27};
			polygon(b, 3, in, CK_YELLOW);
			rectfill(b, x + 14, y + 10, x + 16, y + 20, CK_BLACK);
			rectfill(b, x + 14, y + 23, x + 16, y + 25, CK_BLACK);
			break;
		}
		case GUI_ALERT_INFO: /* navy disc, white i */
			circlefill(b, x + 15, y + 15, 15, CK_BLACK);
			circlefill(b, x + 15, y + 15, 14, CK_MID);
			glyph_i(b, x - 1, y, CK_WHITE);
			break;
		default: /* note: a white speech disc, navy i */
			circlefill(b, x + 15, y + 15, 15, CK_BLACK);
			circlefill(b, x + 15, y + 15, 14, CK_WHITE);
			glyph_i(b, x - 1, y, CK_MID);
	}
}

/* Mac-classic cursors: '#' black, '.' white */
static const char *const cur_arrow[] = {
	".",           "..",          ".#.",         ".##.",        ".###.",       ".####.",
	".#####.",     ".######.",    ".#######.",   ".########.",  ".#####.....", ".##.##.",
	".#. .##.",    "..  .##.",    ".    .##.",   "     .##.",   "      ..",    NULL};
static const char *const cur_watch[] = {
	"    ######    ", "    ######    ", "   ########   ", "  #........#  ", " #....#.....# ", " #....#.....##",
	" #....###...##", " #..........# ", " #..........# ", "  #........#  ", "   ########   ", "    ######    ",
	"    ######    ", NULL};
static const char *const cur_ibeam[] = {"... ...", ".##.##.", "...#...", "  .#.", "  .#.", "  .#.", " ..#..",
                                        " .###.", " ..#..", "  .#.", "  .#.", "  .#.", "...#...", ".##.##.",
                                        "... ...", NULL};

static void ck_cursor(BITMAP *b, int kind, int x, int y) {
	int cols[2] = {CK_BLACK, CK_WHITE};
	if (kind == GUI_CURSOR_BUSY)
		art(b, cur_watch, x - 7, y - 6, "#.", cols);
	else if (kind == GUI_CURSOR_IBEAM)
		art(b, cur_ibeam, x - 3, y - 7, "#.", cols);
	else
		art(b, cur_arrow, x, y, "#.", cols);
}

GUI_THEME gui_theme_classickit = {
	.name = "classickit",
	.title = "ClassicKit",
	.load = classickit_load,
	.clear = ck_clear,
	.desktop = ck_desktop_draw,
	.box = ck_box,
	.shadow_box = ck_shadow_box,
	.panel = ck_panel,
	.groupbox = ck_groupbox,
	.separator = ck_separator,
	.window = ck_window_draw,
	.window_part = ck_window_part,
	.dialog_frame = ck_dialog_frame,
	.statusbar = ck_statusbar,
	.menu_bar = ck_menu_bar,
	.menu_popup = ck_menu_popup,
	.menu_item = ck_menu_item,
	.button = ck_button,
	.toggle = ck_toggle,
	.icon = ck_icon,
	.icon_button = ck_icon_button,
	.bevel_button = ck_bevel_button,
	.switch_ = ck_switch,
	.check = ck_check,
	.radio = ck_radio,
	.popup = ck_popup,
	.stepper = ck_stepper,
	.text = ck_text,
	.edit = ck_edit,
	.textbox = ck_textbox,
	.list = ck_list,
	.icon_list = ck_icon_list,
	.tree = ck_tree,
	.slider = ck_slider,
	.scrollbar = ck_scrollbar,
	.progress = ck_progress_draw,
	.tabs = ck_tabs,
	.desktop_icon = ck_desktop_icon,
	.tooltip = ck_tooltip,
	.alert_icon = ck_alert_icon,
	.cursor = ck_cursor,
};
