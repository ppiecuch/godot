/*
 * al_gui_theme_allegro.c - the "allegro" theme: Allegro 4's own GUI look.
 *
 * The drawing code of guiproc.c / gui.c (by Shawn Hargreaves and the
 * Allegro contributors) moved behind the theme hooks: d->fg / d->bg and
 * gui_fg/mg/bg_color as in Allegro, the global `font`, black shadows,
 * dotted focus rectangles, the checkered scroll bar thumb.
 *
 * Widgets Allegro 4 never had (windows, tabs, pop-ups, progress bars, ...)
 * are drawn from the same vocabulary: 1 px fg boxes, black drop shadows,
 * inverted selections and dotted focus.
 *
 * al_gui_theme_allegro12.c builds this file again with ALLEGRO_THEME_8X12:
 * the "allegro12" theme, the same look with the 8x12 font
 * (allegro_font_8x12.h, the 8x8 font's characters) instead of the global
 * `font`. A build may link either theme or both.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

static int ugetat(const char *s, int i) { return ugetc(s + uoffset(s, i)); }

#ifdef ALLEGRO_THEME_8X12
#include "allegro_font_8x12.h"
#define THEME gui_theme_allegro12
#define THEME_FONT (&allegro_8x12_font) /* the theme's own font */
#define AF (&allegro_8x12_font)
#else
#define THEME gui_theme_allegro
#define THEME_FONT NULL /* = the global font, like Allegro */
#define AF font
#endif

#define M (THEME.m)

static int th(void) { return text_height(AF); }
static int black(void) { return makecol(0, 0, 0); }
static int fgc(const DIALOG *d) { return (d->flags & D_DISABLED) ? gui_mg_color : d->fg; }
static int bgc(const DIALOG *d) { return d->bg < 0 ? gui_bg_color : d->bg; }

static void dotted_rect(BITMAP *b, int x1, int y1, int x2, int y2, int fg, int bg) {
	gui_dotted_rect(b, x1, y1, x2, y2, fg, bg);
}

/* ── load: metrics follow the theme's font (allegro: the global one) ──── */

static void allegro_load(GUI_THEME *t) {
	int h = th();
	int avg_w = text_length(AF, " ");
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = THEME_FONT;
		t->fonts[i].aa = NULL;
		t->fonts[i].y_offset = 0;
	}
	t->c.fg = gui_fg_color;
	t->c.bg = gui_bg_color;
	t->c.mg = gui_mg_color;
	t->c.text = gui_fg_color;
	t->c.text_disabled = gui_mg_color;
	t->c.face = gui_bg_color;
	t->c.light = gui_bg_color;
	t->c.shadow = gui_mg_color;
	t->c.dark = black();
	t->c.field = gui_bg_color;
	t->c.field_text = gui_fg_color;
	t->c.select = gui_fg_color;
	t->c.select_text = gui_bg_color;
	t->c.desktop = gui_bg_color;
	t->c.window = gui_bg_color;
	t->c.title = gui_fg_color;
	t->c.title_text = gui_bg_color;
	t->c.accent = gui_fg_color;

	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = 1;
	/* gui.c: bar = th+7, items th+4, entries text+16, popups text+16 (+22 with
	 * submenus), 1 px frame + 1 px shadow */
	m->menu_bar_h = h + 7;
	m->menu_item_h = h + 4;
	m->menu_sep_h = h + 4;
	m->menu_bar_pad = 16;
	m->menu_pad = 16;
	m->menu_child_w = 22;
	m->menu_frame = 1;
	m->menu_frame_extra = 1;
	m->menu_bar_x0 = 1;
	m->menu_drop_dx = 6;
	m->menu_drop_dy = 1;
	m->menu_sub_dx = 3;
	m->menu_sub_dy = h / 4;
	/* alert3: buttons avg_h*2 high, text + avg_w*3 wide */
	m->button_h = h * 2;
	m->button_pad = avg_w * 3 / 2;
	m->check_h = h + 4;
	m->edit_h = h;
	m->edit_pad = 0;
	m->textbox_pad = 4;
	/* guiproc.c: list rows th, inset 2, 12 px scroll bar + separator */
	m->row_h = h;
	m->list_pad = 2;
	m->scroll_w = 13;
	m->scroll_arrow = 0;
	m->scroll_min_thumb = 0;
	m->scroll_inset = 2;
	m->icon_cell_w = 72;
	m->icon_cell_h = 48 + h;
	m->tree_indent = 12;
	m->slider_handle = 7;
	m->slider_h = 16;
	m->progress_h = h + 6;
	m->stepper_w = 12;
	m->popup_h = h + 6;
	m->title_h = h + 6;
	m->frame = 1;
	m->statusbar_h = h + 6;
	m->tab_h = h + 8;
	m->tab_pad = 8;
	m->tab_overlap = 0;
	m->groupbox_top = h;
	m->alert_style = GUI_ALERT_STYLE_ALLEGRO;
	m->alert_pad = h;
	m->alert_icon = 32;
	m->alert_button_w = 0;
	m->alert_button_h = h * 2;
	m->spacing = avg_w;
	m->margin = avg_w;
}

/* ── surfaces ─────────────────────────────────────────────────────────── */

static void al_clear(BITMAP *b, DIALOG *d) { clear_to_color(b, d->bg); }

static void al_desktop(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	switch (img ? d->d1 : GUI_DESKTOP_SOLID) {
		case GUI_DESKTOP_PATTERN:
		case GUI_DESKTOP_TILE:
			drawing_mode(DRAW_MODE_COPY_PATTERN, img, 0, 0);
			rectfill(b, d->x, d->y, x2, y2, 0);
			solid_mode();
			break;
		case GUI_DESKTOP_PICTURE:
			rectfill(b, d->x, d->y, x2, y2, d->bg);
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
			break;
		default:
			if (d->d1 == GUI_DESKTOP_THEME)
				gui_checker(b, d->x, d->y, x2, y2, d->bg, gui_mg_color);
			else
				rectfill(b, d->x, d->y, x2, y2, d->bg);
	}
}

/* d_box_proc */
static void al_box(BITMAP *b, DIALOG *d) {
	rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2, d->bg);
	rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, fgc(d));
}

/* d_shadow_box_proc */
static void al_shadow_box(BITMAP *b, DIALOG *d) {
	int fg = fgc(d);
	rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 3, d->y + d->h - 3, d->bg);
	rect(b, d->x, d->y, d->x + d->w - 2, d->y + d->h - 2, fg);
	vline(b, d->x + d->w - 1, d->y + 1, d->y + d->h - 1, black());
	hline(b, d->x + 1, d->y + d->h - 1, d->x + d->w - 1, black());
}

static void al_panel(BITMAP *b, DIALOG *d) {
	int fg = fgc(d), x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	switch (d->d1) {
		case GUI_PANEL_RAISED: al_shadow_box(b, d); break;
		case GUI_PANEL_INSET:
			rectfill(b, d->x, d->y, x2, y2, d->bg);
			rect(b, d->x, d->y, x2, y2, fg);
			hline(b, d->x + 1, d->y + 1, x2 - 1, black());
			vline(b, d->x + 1, d->y + 1, y2 - 1, black());
			break;
		case GUI_PANEL_INVERTED:
			rectfill(b, d->x, d->y, x2, y2, fg);
			break;
		default: al_box(b, d);
	}
}

static void al_groupbox(BITMAP *b, DIALOG *d) {
	int fg = fgc(d), top = d->y + th() / 2;
	rect(b, d->x, top, d->x + d->w - 1, d->y + d->h - 1, fg);
	if (d->dp && ugetc(d->dp)) {
		int w = gui_strlen(d->dp);
		rectfill(b, d->x + 6, d->y, d->x + 10 + w, d->y + th() - 1, bgc(d));
		gui_textout_ex(b, d->dp, d->x + 8, d->y, fg, -1, FALSE);
	}
}

static void al_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h)
		hline(b, d->x, d->y + d->h / 2, d->x + d->w - 1, fgc(d));
	else
		vline(b, d->x + d->w / 2, d->y, d->y + d->h - 1, fgc(d));
}

/* ── windows ──────────────────────────────────────────────────────────── */

static int al_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	int t = M.title_h, bs = t - 6, flags = d->d1;
	int rx = d->x + d->w - 2 - 3 - bs; /* right-most box, inside the shadow */
	switch (part) {
		case GUI_PART_CLIENT:
			*x = d->x + 1;
			*y = d->y + t;
			*w = d->w - 3;
			*h = d->h - t - 2;
			return d->h > t + 2;
		case GUI_PART_TITLE:
			*x = d->x;
			*y = d->y;
			*w = d->w - 1;
			*h = t;
			return 1;
		case GUI_PART_CLOSE:
			if (!(flags & GUI_WIN_CLOSE)) return 0;
			*x = d->x + 3;
			*y = d->y + 3;
			*w = *h = bs;
			return 1;
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
			if (!(flags & (part == GUI_PART_ZOOM ? GUI_WIN_ZOOM : GUI_WIN_MAXIMIZE))) return 0;
			*x = rx;
			*y = d->y + 3;
			*w = *h = bs;
			return 1;
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE:
			if (!(flags & (part == GUI_PART_COLLAPSE ? GUI_WIN_COLLAPSE : GUI_WIN_MINIMIZE))) return 0;
			*x = rx - ((flags & (GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE)) ? bs + 3 : 0);
			*y = d->y + 3;
			*w = *h = bs;
			return 1;
		case GUI_PART_HELP: {
			int n = !!(flags & (GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE)) + !!(flags & (GUI_WIN_COLLAPSE | GUI_WIN_MINIMIZE));
			if (!(flags & GUI_WIN_HELP)) return 0;
			*x = rx - n * (bs + 3);
			*y = d->y + 3;
			*w = *h = bs;
			return 1;
		}
		case GUI_PART_GROW:
			if (!(flags & GUI_WIN_GROW)) return 0;
			*w = *h = 11;
			*x = d->x + d->w - 2 - *w;
			*y = d->y + d->h - 2 - *h;
			return 1;
		case GUI_PART_INFO:
			if (!d->dp2) return 0;
			*x = d->x + 1;
			*y = d->y + t;
			*w = d->w - 3;
			*h = th() + 2;
			return 1;
	}
	return 0;
}

static void al_window(BITMAP *b, DIALOG *d, int pressed) {
	int fg = fgc(d), bg = bgc(d), x, y, w, h;
	int active = !(d->flags & D_INACTIVE);
	al_shadow_box(b, d);
	if (d->d2 > 0) /* collapsed: title bar only */
		;
	/* title bar: inverted when active */
	rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 3, d->y + M.title_h - 1, active ? fg : bg);
	hline(b, d->x, d->y + M.title_h - 1, d->x + d->w - 2, fg);
	if (!active)
		for (int yy = d->y + 3; yy < d->y + M.title_h - 3; yy += 2)
			hline(b, d->x + 3, yy, d->x + d->w - 5, gui_mg_color);
	if (d->dp) {
		int tw = gui_strlen(d->dp);
		int cx = d->x + (d->w - 1) / 2, ty = d->y + (M.title_h - th()) / 2;
		if (!active)
			rectfill(b, cx - tw / 2 - 4, d->y + 2, cx + tw / 2 + 4, d->y + M.title_h - 3, bg);
		gui_textout_ex(b, d->dp, cx, ty, active ? bg : fg, -1, TRUE);
	}
	static const int boxes[] = {GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_MAXIMIZE, GUI_PART_COLLAPSE,
	                            GUI_PART_MINIMIZE, GUI_PART_HELP};
	for (int i = 0; i < 6; i++) {
		if (!al_window_part(d, boxes[i], &x, &y, &w, &h))
			continue;
		int on = pressed == boxes[i];
		int box_fg = active ? bg : fg, box_bg = active ? fg : bg;
		if (on) {
			int t = box_fg;
			box_fg = box_bg;
			box_bg = t;
		}
		rectfill(b, x, y, x + w - 1, y + h - 1, box_bg);
		rect(b, x, y, x + w - 1, y + h - 1, box_fg);
		switch (boxes[i]) {
			case GUI_PART_CLOSE:
				line(b, x + 2, y + 2, x + w - 3, y + h - 3, box_fg);
				line(b, x + 2, y + h - 3, x + w - 3, y + 2, box_fg);
				break;
			case GUI_PART_ZOOM:
			case GUI_PART_MAXIMIZE:
				rect(b, x + 2, y + 2, x + w - 3, y + h - 3, box_fg);
				hline(b, x + 2, y + 3, x + w - 3, box_fg);
				break;
			case GUI_PART_COLLAPSE:
			case GUI_PART_MINIMIZE:
				hline(b, x + 2, y + h - 3, x + w - 3, box_fg);
				break;
			default:
				gui_textout_ex(b, "?", x + w / 2 + 1, y + (h - th()) / 2, box_fg, -1, TRUE);
		}
	}
	if (d->d2 > 0)
		return;
	if (al_window_part(d, GUI_PART_INFO, &x, &y, &w, &h)) {
		gui_textout_ex(b, d->dp2, x + 4, y + 1, fg, -1, FALSE);
		hline(b, x, y + h - 1, x + w - 1, fg);
	}
	if (al_window_part(d, GUI_PART_GROW, &x, &y, &w, &h)) {
		rect(b, x, y, x + w - 1, y + h - 1, fg);
		rect(b, x + 3, y + 3, x + w - 1, y + h - 1, fg);
	}
}

static void al_dialog_frame(BITMAP *b, DIALOG *d) {
	al_shadow_box(b, d);
	if (d->dp && ugetc(d->dp)) {
		rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 3, d->y + th() + 3, fgc(d));
		gui_textout_ex(b, d->dp, d->x + d->w / 2, d->y + 2, bgc(d), -1, TRUE);
	}
}

static void al_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *f, *last;
	int x = d->x + 4, fg = fgc(d);
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, d->bg);
	hline(b, d->x, d->y, d->x + d->w - 1, fg);
	if (!d->dp)
		return;
	ustrzcpy(buf, sizeof(buf), d->dp);
	for (f = ustrtok_r(buf, "\t", &last); f; f = ustrtok_r(NULL, "\t", &last)) {
		gui_textout_ex(b, f, x, d->y + (d->h - th()) / 2 + 1, fg, -1, FALSE);
		x += gui_strlen(f) + 12;
		vline(b, x - 6, d->y + 2, d->y + d->h - 2, fg);
	}
}

/* ── menus (gui.c draw_menu / draw_menu_item) ─────────────────────────── */

static void al_menu_frame(BITMAP *b, int x, int y, int w, int h) {
	rectfill(b, x, y, x + w - 2, y + h - 2, gui_bg_color);
	rect(b, x, y, x + w - 2, y + h - 2, gui_fg_color);
	vline(b, x + w - 1, y + 1, y + h - 1, gui_fg_color);
	hline(b, x + 1, y + h - 1, x + w - 1, gui_fg_color);
}

static char *split_around_tab(const char *s, char **tok1, char **tok2) {
	char *buf = _al_ustrdup(s), *last;
	*tok1 = ustrtok_r(buf, "\t", &last);
	*tok2 = ustrtok_r(NULL, "", &last);
	return buf;
}

static void al_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel) {
	int fg, bg, my;
	char *buf, *tok1, *tok2;

	if (m->flags & D_DISABLED) {
		fg = gui_mg_color;
		bg = sel ? gui_fg_color : gui_bg_color;
	} else {
		fg = sel ? gui_bg_color : gui_fg_color;
		bg = sel ? gui_fg_color : gui_bg_color;
	}

	rectfill(b, x, y, x + w - 1, y + th() + 3, bg);

	if (ugetc(m->text)) {
		buf = split_around_tab(m->text, &tok1, &tok2);
		if (tok1)
			gui_textout_ex(b, tok1, x + 8, y + 1, fg, bg, FALSE);
		if (tok2)
			gui_textout_ex(b, tok2, x + w - gui_strlen(tok2) - 10, y + 1, fg, bg, FALSE);

		if ((m->child) && (!bar)) {
			my = y + th() / 2;
			hline(b, x + w - 8, my + 1, x + w - 4, fg);
			hline(b, x + w - 8, my + 0, x + w - 5, fg);
			hline(b, x + w - 8, my - 1, x + w - 6, fg);
			hline(b, x + w - 8, my - 2, x + w - 7, fg);
			putpixel(b, x + w - 8, my - 3, fg);
			hline(b, x + w - 8, my + 2, x + w - 5, fg);
			hline(b, x + w - 8, my + 3, x + w - 6, fg);
			hline(b, x + w - 8, my + 4, x + w - 7, fg);
			putpixel(b, x + w - 8, my + 5, fg);
		}
		free(buf);
	} else
		hline(b, x, y + th() / 2 + 2, x + w, fg);

	if (m->flags & D_SELECTED) {
		line(b, x + 1, y + th() / 2 + 1, x + 3, y + th() + 1, fg);
		line(b, x + 3, y + th() + 1, x + 6, y + 2, fg);
	}
	(void)h;
}

/* ── buttons ──────────────────────────────────────────────────────────── */

/* d_button_proc */
static void al_button(BITMAP *b, DIALOG *d) {
	int state1, state2, g;
	if (d->flags & D_SELECTED) {
		g = 1;
		state1 = d->bg;
		state2 = (d->flags & D_DISABLED) ? gui_mg_color : d->fg;
	} else {
		g = 0;
		state1 = (d->flags & D_DISABLED) ? gui_mg_color : d->fg;
		state2 = d->bg;
	}

	rectfill(b, d->x + 1 + g, d->y + 1 + g, d->x + d->w - 3 + g, d->y + d->h - 3 + g, state2);
	rect(b, d->x + g, d->y + g, d->x + d->w - 2 + g, d->y + d->h - 2 + g, state1);
	if (d->flags & D_DEFAULT) /* al_gui: default button gets a double frame */
		rect(b, d->x + 1 + g, d->y + 1 + g, d->x + d->w - 3 + g, d->y + d->h - 3 + g, state1);
	if (d->dp)
		gui_textout_ex(b, d->dp, d->x + d->w / 2 + g, d->y + d->h / 2 - th() / 2 + g, state1, -1, TRUE);

	if (d->flags & D_SELECTED) {
		vline(b, d->x, d->y, d->y + d->h - 2, d->bg);
		hline(b, d->x, d->y, d->x + d->w - 2, d->bg);
	} else {
		vline(b, d->x + d->w - 1, d->y + 1, d->y + d->h - 2, black());
		hline(b, d->x + 1, d->y + d->h - 1, d->x + d->w - 1, black());
	}

	if ((d->flags & D_GOTFOCUS) && (!(d->flags & D_SELECTED) || !(d->flags & D_EXIT))) {
		int in = (d->flags & D_DEFAULT) ? 2 : 1;
		dotted_rect(b, d->x + in + g, d->y + in + g, d->x + d->w - 2 - in + g, d->y + d->h - 2 - in + g, state1, state2);
	}
}

static void al_bevel_button(BITMAP *b, DIALOG *d) {
	/* square button: icon (dp2) above its label */
	BITMAP *icon = d->dp2;
	int sel = d->flags & D_SELECTED, fg = fgc(d);
	int face = sel ? fg : d->bg, ink = sel ? d->bg : fg;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, face);
	rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, fg);
	int ty = d->y + (d->h - th()) / 2;
	if (icon) {
		int iy = d->y + (d->h - icon->h - (d->dp ? th() + 2 : 0)) / 2;
		gui_draw_alpha(b, icon, d->x + (d->w - icon->w) / 2, iy);
		ty = iy + icon->h + 2;
	}
	if (d->dp)
		gui_textout_ex(b, d->dp, d->x + d->w / 2, ty, ink, -1, TRUE);
	if (d->flags & D_GOTFOCUS)
		dotted_rect(b, d->x + 2, d->y + 2, d->x + d->w - 3, d->y + d->h - 3, ink, face);
}

static void al_icon_button(BITMAP *b, DIALOG *d) {
	/* a d_button frame with an icon (and optional label to its right) */
	DIALOG t = *d;
	BITMAP *icon = d->dp;
	t.dp = NULL;
	al_button(b, &t);
	int g = (d->flags & D_SELECTED) ? 1 : 0;
	int lw = d->dp2 ? gui_strlen(d->dp2) + 4 : 0;
	int iw = icon ? icon->w : 0;
	int x = d->x + (d->w - 1 - iw - lw) / 2 + g;
	if (icon)
		gui_draw_alpha(b, icon, x, d->y + (d->h - 1 - icon->h) / 2 + g);
	if (d->dp2)
		gui_textout_ex(b, d->dp2, x + iw + 4, d->y + d->h / 2 - th() / 2 + g,
		               (d->flags & D_SELECTED) ? d->bg : fgc(d), -1, FALSE);
}

static void al_switch(BITMAP *b, DIALOG *d) {
	int fg = fgc(d), bg = bgc(d), on = d->flags & D_SELECTED;
	int h = MIN(d->h, th() + 4), w = h * 2, y = d->y + (d->h - h) / 2;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, bg);
	rectfill(b, d->x, y, d->x + w - 1, y + h - 1, on ? fg : bg);
	rect(b, d->x, y, d->x + w - 1, y + h - 1, fg);
	int kx = on ? d->x + w - h : d->x;
	rectfill(b, kx + 2, y + 2, kx + h - 3, y + h - 3, on ? bg : fg);
	if (d->dp)
		gui_textout_ex(b, d->dp, d->x + w + h / 2, d->y + (d->h - th()) / 2, fg, -1, FALSE);
	if (d->flags & D_GOTFOCUS)
		dotted_rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, fg, bg);
}

/* d_icon_proc (Allegro: stretched bitmap, push depth d1, focus indent d2) */
static void al_icon(BITMAP *b, DIALOG *d) {
	BITMAP *butimage = (BITMAP *)d->dp;
	int index, indent, depth = 0;

	if ((d->dp2 == NULL) && (d->flags & D_SELECTED)) {
		depth = d->d1;
		if (depth < 1)
			depth = 2;
	}
	if ((d->dp2 != NULL) && (d->flags & D_SELECTED))
		butimage = (BITMAP *)d->dp2;
	if ((d->dp3 != NULL) && (d->flags & D_DISABLED))
		butimage = (BITMAP *)d->dp3;

	indent = d->d2;
	if (indent == 0)
		indent = 2;

	if (butimage)
		stretch_blit(butimage, b, 0, 0, butimage->w - depth, butimage->h - depth, d->x + depth, d->y + depth,
		             d->w - depth, d->h - depth);

	if ((d->flags & D_GOTFOCUS) && (!(d->flags & D_SELECTED) || !(d->flags & D_EXIT))) {
		for (index = indent; index < d->w - (indent + 1); index += 2) {
			putpixel(b, d->x + index + depth, d->y + indent + depth, d->fg);
			putpixel(b, d->x + index + depth, d->y + d->h - (indent + 1) + depth, d->fg);
		}
		for (index = indent; index < d->h - (indent + 1); index += 2) {
			putpixel(b, d->x + indent + depth, d->y + index + depth, d->fg);
			putpixel(b, d->x + d->w - (indent + 1) + depth, d->y + index + depth, d->fg);
		}
	}

	for (index = 0; index < depth; index++) {
		hline(b, d->x, d->y + index, d->x + d->w - 1, d->bg);
		vline(b, d->x + index, d->y, d->y + d->h - 1, d->bg);
	}
}

/* ── choices ──────────────────────────────────────────────────────────── */

/* d_check_proc */
static void al_check(BITMAP *b, DIALOG *d) {
	int x, y, h;
	int fg = fgc(d), bg = bgc(d);

	h = th();
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, bg);
	if (d->flags & D_GOTFOCUS)
		dotted_rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, fg, bg);
	y = d->y + ((d->h - (h - gui_font_baseline)) / 2);
	x = d->x + ((d->d1) ? 0 : gui_textout_ex(b, d->dp, d->x, y, fg, -1, FALSE) + h / 2);
	rect(b, x, y, x + h - 1, y + h - 1, fg);
	if (d->d1)
		gui_textout_ex(b, d->dp, x + h + h / 2, y, fg, -1, FALSE);
	if (d->flags & D_MIXED) {
		rectfill(b, x + 2, y + h / 2 - 1, x + h - 3, y + h / 2, fg);
	} else if (d->flags & D_SELECTED) {
		line(b, x, y, x + h - 1, y + h - 1, fg);
		line(b, x, y + h - 1, x + h - 1, y, fg);
	}
}

/* d_radio_proc */
static void al_radio(BITMAP *b, DIALOG *d) {
	int x, y, h, r;
	int centerx, centery;
	int fg = fgc(d), bg = bgc(d);

	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, bg);
	if (d->flags & D_GOTFOCUS)
		dotted_rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, fg, bg);

	h = th();
	y = d->y + (d->h - (h - gui_font_baseline)) / 2;

	gui_textout_ex(b, d->dp, d->x + h + h / 2, y, fg, -1, FALSE);

	x = d->x;
	r = h / 2;

	centerx = d->x + r;
	centery = d->y + d->h / 2;

	switch (d->d2) {
		case 1:
			rect(b, d->x, y, x + h - 1, y + h - 1, fg);
			if (d->flags & D_SELECTED)
				rectfill(b, centerx - r / 2, centery - r / 2, centerx + r / 2 - 1, centery + r / 2 - 1, fg);
			break;

		default:
			circle(b, centerx, centery, r, fg);
			if (d->flags & D_SELECTED)
				circlefill(b, centerx, centery, r / 2, fg);
			break;
	}
}

static void al_popup(BITMAP *b, DIALOG *d, const char *text) {
	int fg = fgc(d), sel = d->flags & D_SELECTED;
	DIALOG t = *d;
	t.dp = NULL;
	t.flags &= ~D_SELECTED;
	al_shadow_box(b, &t);
	int ink = sel ? d->bg : fg;
	if (sel)
		rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 3, d->y + d->h - 3, fg);
	gui_theme_text_fit(b, GUI_FONT_CONTROL, text, d->x + 6, d->y + (d->h - 1 - th()) / 2, d->w - 26, ink);
	gui_arrow(b, d->x + d->w - 11, d->y + (d->h - 1) / 2, 4, 1, ink);
	vline(b, d->x + d->w - 20, d->y + 2, d->y + d->h - 4, ink);
	if (d->flags & D_GOTFOCUS)
		dotted_rect(b, d->x + 2, d->y + 2, d->x + d->w - 22, d->y + d->h - 4, ink, sel ? fg : d->bg);
}

static void al_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	int fg = fgc(d), sw = M.stepper_w, ax = d->x + d->w - sw, mid = d->y + d->h / 2;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, d->bg);
	rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, fg);
	vline(b, ax, d->y, d->y + d->h - 1, fg);
	hline(b, ax, mid, d->x + d->w - 1, fg);
	if (pressed == 1)
		rectfill(b, ax + 1, d->y + 1, d->x + d->w - 2, mid - 1, fg);
	if (pressed == 2)
		rectfill(b, ax + 1, mid + 1, d->x + d->w - 2, d->y + d->h - 2, fg);
	gui_arrow(b, ax + sw / 2, d->y + (mid - d->y) / 2 + 1, 3, 0, pressed == 1 ? d->bg : fg);
	gui_arrow(b, ax + sw / 2, mid + (d->y + d->h - mid) / 2, 3, 1, pressed == 2 ? d->bg : fg);
	snprintf(buf, sizeof(buf), "%d", d->d2);
	gui_textout_ex(b, buf, ax - 4 - gui_strlen(buf), d->y + (d->h - th()) / 2, fg, -1, FALSE);
	if (d->flags & D_GOTFOCUS)
		dotted_rect(b, d->x + 1, d->y + 1, ax - 2, d->y + d->h - 2, fg, d->bg);
}

/* ── text ─────────────────────────────────────────────────────────────── */

/* d_text_proc / d_ctext_proc / d_rtext_proc */
static void al_text(BITMAP *b, DIALOG *d, int align, int role) {
	int fg = fgc(d);
	if (!d->dp)
		return;
	if (align == 1)
		gui_textout_ex(b, d->dp, d->x + d->w / 2, d->y, fg, d->bg, TRUE);
	else if (align == 2)
		gui_textout_ex(b, d->dp, d->x + d->w - gui_strlen(d->dp), d->y, fg, d->bg, FALSE);
	else
		gui_textout_ex(b, d->dp, d->x, d->y, fg, d->bg, FALSE);
	(void)role;
}

/* d_edit_proc MSG_DRAW */
static void al_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char buf[16], pw[512];
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	int l = ustrlen(s), x = 0, p, w, f, fg = fgc(d);
	int last = (first > 0) ? caret : l;

	if (l == 0 && d->dp2 && !(d->flags & D_GOTFOCUS)) {
		rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + th() - 1, d->bg);
		gui_theme_text_fit(b, GUI_FONT_CONTROL, d->dp2, d->x, d->y, d->w, gui_mg_color);
		return;
	}
	for (p = first; p <= last; p++) {
		f = ugetat(s, p);
		usetc(buf + usetc(buf, (f) ? f : ' '), 0);
		w = text_length(AF, buf);
		if (x + w > d->w)
			break;
		f = ((p == caret) && (d->flags & D_GOTFOCUS));
		textout_ex(b, AF, buf, d->x + x, d->y, (f) ? d->bg : fg, (f) ? fg : d->bg);
		x += w;
	}
	if (x < d->w)
		rectfill(b, d->x + x, d->y, d->x + d->w - 1, d->y + th() - 1, d->bg);
}

/* ── scroll bars and lists (guiproc.c _draw_scrollable_frame / _draw_listbox) ── */

/* The checkered thumb inside the bar rectangle (x..x+w-1 incl. its separator line). */
static void al_scroll_thumb(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                            int fg, int bg) {
	BITMAP *pattern = create_bitmap_ex(bitmap_color_depth(b), 2, 2);
	int len = vert ? h : w, pos, size;
	putpixel(pattern, 0, 1, bg);
	putpixel(pattern, 1, 0, bg);
	putpixel(pattern, 0, 0, fg);
	putpixel(pattern, 1, 1, fg);
	gui_scrollbar_thumb(len - 5, total, visible, offset, &pos, &size);

	if (vert) {
		int xx = x + 2, yy = y + 2, x2 = x + w - 3, end = y + h - 3;
		if (pos > 0) {
			rectfill(b, xx, yy, x2, yy + pos, bg);
			yy += pos;
		}
		if (yy + size < end) {
			drawing_mode(DRAW_MODE_COPY_PATTERN, pattern, 0, 0);
			rectfill(b, xx, yy, x2, yy + size, 0);
			solid_mode();
			yy += size + 1;
			rectfill(b, xx, yy, x2, end, bg);
		} else {
			drawing_mode(DRAW_MODE_COPY_PATTERN, pattern, 0, 0);
			rectfill(b, xx, yy, x2, end, 0);
			solid_mode();
		}
	} else {
		int yy = y + 2, xx = x + 2, y2 = y + h - 3, end = x + w - 3;
		if (pos > 0) {
			rectfill(b, xx, yy, xx + pos, y2, bg);
			xx += pos;
		}
		drawing_mode(DRAW_MODE_COPY_PATTERN, pattern, 0, 0);
		rectfill(b, xx, yy, MIN(xx + size, end), y2, 0);
		solid_mode();
		if (xx + size + 1 <= end)
			rectfill(b, xx + size + 1, yy, end, y2, bg);
	}
	destroy_bitmap(pattern);
}

static void al_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                         int flags, int pressed) {
	int fg = (flags & D_DISABLED) ? gui_mg_color : gui_fg_color, bg = gui_bg_color;
	rect(b, x, y, x + w - 1, y + h - 1, fg);
	if (flags & D_GOTFOCUS)
		dotted_rect(b, x + 1, y + 1, x + w - 2, y + h - 2, fg, bg);
	else
		rect(b, x + 1, y + 1, x + w - 2, y + h - 2, bg);
	al_scroll_thumb(b, x, y, w, h, vert, total, MIN(visible, total), offset, pressed == GUI_SB_THUMB ? bg : fg,
	                pressed == GUI_SB_THUMB ? fg : bg);
}

/* _draw_scrollable_frame */
static void al_scrollable_frame(BITMAP *b, DIALOG *d, int listsize, int offset, int height, int fg_color, int bg) {
	rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, fg_color);

	if (listsize > height) {
		vline(b, d->x + d->w - 13, d->y + 1, d->y + d->h - 2, fg_color);

		if (d->flags & D_GOTFOCUS) {
			dotted_rect(b, d->x + 1, d->y + 1, d->x + d->w - 14, d->y + d->h - 2, fg_color, bg);
			dotted_rect(b, d->x + d->w - 12, d->y + 1, d->x + d->w - 2, d->y + d->h - 2, fg_color, bg);
		} else {
			rect(b, d->x + 1, d->y + 1, d->x + d->w - 14, d->y + d->h - 2, bg);
			rect(b, d->x + d->w - 12, d->y + 1, d->x + d->w - 2, d->y + d->h - 2, bg);
		}

		al_scroll_thumb(b, d->x + d->w - 13, d->y, 13, d->h, TRUE, listsize, height, offset, fg_color, bg);
	} else {
		if (d->flags & D_GOTFOCUS)
			dotted_rect(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2, fg_color, bg);
		else
			rect(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2, bg);
	}
}

/* Row colours of _draw_listbox. */
static void list_row_colors(DIALOG *d, const GUI_LIST *l, int i, int *fg, int *bg) {
	int fg_color = fgc(d);
	const char *sel = l->sel;
	if (sel) {
		if ((sel[i]) && (i == l->current)) {
			*fg = d->bg;
			*bg = fg_color;
		} else if (sel[i]) {
			*fg = d->bg;
			*bg = gui_mg_color;
		} else {
			*fg = fg_color;
			*bg = d->bg;
		}
	} else if (i == l->current) {
		*fg = d->bg;
		*bg = fg_color;
	} else {
		*fg = fg_color;
		*bg = d->bg;
	}
}

/* _draw_listbox; tree rows add indent and a disclosure triangle */
static void al_list_rows(BITMAP *b, DIALOG *d, const GUI_LIST *l, int tree) {
	int height = l->rows, listsize = l->size, i, len, bar = l->bar, x, y, w;
	int fg, bg;
	char s[1024];
	int h = th();

	w = (bar ? d->w - 15 : d->w - 3);

	for (i = 0; i < height; i++) {
		if (l->offset + i < listsize) {
			int idx = l->offset + i;
			GUI_ITEM *it = tree ? l->item(idx, NULL) : NULL;
			list_row_colors(d, l, idx, &fg, &bg);
			ustrzcpy(s, sizeof(s), tree ? it->text : l->text(idx, NULL));
			x = d->x + 2;
			y = d->y + 2 + i * h;
			int indent = tree ? it->depth * M.tree_indent + M.tree_indent : 0;
			rectfill(b, x, y, x + 7 + indent, y + h - 1, tree ? d->bg : bg);
			if (tree && (it->flags & GUI_ITEM_PARENT))
				gui_arrow(b, x + it->depth * M.tree_indent + 5, y + h / 2, 4,
				          (it->flags & GUI_ITEM_EXPANDED) ? 1 : 3, fgc(d));
			x += 8 + indent;
			len = ustrlen(s);
			while (text_length(AF, s) >= MAX(d->w - 1 - (bar ? 22 : 10) - indent - (tree ? 4 : 0), 1)) {
				len--;
				usetat(s, len, 0);
			}
			if (tree) { /* the tree highlights the label only, with a little air around it */
				rectfill(b, x, y, x + 1, y + h - 1, bg);
				x += 2;
			}
			textout_ex(b, AF, s, x, y, fg, bg);
			x += text_length(AF, s);
			if (tree) {
				rectfill(b, x, y, x + 1, y + h - 1, bg);
				x += 2;
			}
			if (x <= d->x + w)
				rectfill(b, x, y, d->x + w, y + h - 1, tree ? d->bg : bg);
			if (idx == l->current)
				dotted_rect(b, d->x + 2, y, d->x + d->w - (bar ? 15 : 3), y + h - 1, d->fg, d->bg);
		} else {
			rectfill(b, d->x + 2, d->y + 2 + i * h, d->x + w, d->y + 1 + (i + 1) * h, d->bg);
		}
	}

	if (d->y + 2 + i * h <= d->y + d->h - 3)
		rectfill(b, d->x + 2, d->y + 2 + i * h, d->x + w, d->y + d->h - 3, d->bg);

	al_scrollable_frame(b, d, listsize, l->offset, height, fgc(d), d->bg);
}

static void al_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) { al_list_rows(b, d, l, FALSE); }
static void al_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) { al_list_rows(b, d, l, TRUE); }

static void al_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int cw = M.icon_cell_w, ch = M.icon_cell_h, h = th(), fg = fgc(d);
	int cols = MAX(1, (d->w - 2 * M.list_pad - M.scroll_w) / cw);
	int rows = l->rows, total_rows = (l->size + cols - 1) / cols;
	rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2, d->bg);
	set_clip_rect(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2);
	for (int r = 0; r < rows + 1; r++)
		for (int c = 0; c < cols; c++) {
			int i = (l->offset + r) * cols + c;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = d->x + M.list_pad + c * cw, y = d->y + M.list_pad + r * ch;
			int sel = l->sel ? l->sel[i] : (i == l->current);
			if (it->icon) {
				gui_draw_alpha(b, it->icon, x + (cw - it->icon->w) / 2, y + 4);
				if (sel) /* 50% dither of the icon in fg, like a selected Finder icon */
					for (int yy = 0; yy < it->icon->h; yy++)
						for (int xx = (yy & 1); xx < it->icon->w; xx += 2)
							if (geta32(getpixel(it->icon, xx, yy)) > 128)
								putpixel(b, x + (cw - it->icon->w) / 2 + xx, y + 4 + yy, fg);
			}
			int tw = MIN(gui_strlen(it->text), cw - 2), tx = x + (cw - tw) / 2, ty = y + ch - h - 2;
			if (sel)
				rectfill(b, tx - 1, ty - 1, tx + tw, ty + h - 1, fg);
			gui_theme_text_fit(b, GUI_FONT_CONTROL, it->text, tx, ty, cw - 2, sel ? d->bg : fg);
			if (i == l->current && (d->flags & D_GOTFOCUS))
				dotted_rect(b, tx - 2, ty - 2, tx + tw + 1, ty + h, fg, d->bg);
		}
	set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
	al_scrollable_frame(b, d, total_rows, l->offset, rows, fg, d->bg);
}

/* d_textbox_proc MSG_DRAW */
static void al_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int fg = (d->flags & D_DISABLED) ? gui_mg_color : d->fg;
	int bar = lines > rows ? 12 : 0;
	rectfill(b, d->x + 1, d->y + 1, d->x + d->w - 2 - bar, d->y + d->h - 2, d->bg);
	set_clip_rect(b, d->x + 2, d->y + 2, d->x + d->w - 3 - bar, d->y + d->h - 3);
	gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w - bar, d->h, offset, fg, !(d->flags & D_SELECTED),
	              TRUE);
	set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
	al_scrollable_frame(b, d, lines, offset, rows, fg, d->bg);
}

/* ── ranges ───────────────────────────────────────────────────────────── */

/* d_slider_proc MSG_DRAW */
static void al_slider(BITMAP *b, DIALOG *d, int slp, int hh, int vert) {
	BITMAP *slhan = d->dp;
	int sfg = fgc(d);
	int slx, sly, slh, slw;

	if (vert) {
		rectfill(b, d->x, d->y, d->x + d->w / 2 - 2, d->y + d->h - 1, d->bg);
		rectfill(b, d->x + d->w / 2 - 1, d->y, d->x + d->w / 2 + 1, d->y + d->h - 1, sfg);
		rectfill(b, d->x + d->w / 2 + 2, d->y, d->x + d->w - 1, d->y + d->h - 1, d->bg);
	} else {
		rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h / 2 - 2, d->bg);
		rectfill(b, d->x, d->y + d->h / 2 - 1, d->x + d->w - 1, d->y + d->h / 2 + 1, sfg);
		rectfill(b, d->x, d->y + d->h / 2 + 2, d->x + d->w - 1, d->y + d->h - 1, d->bg);
	}

	if (slhan) {
		if (vert) {
			slx = d->x + (d->w / 2) - (slhan->w / 2);
			sly = d->y + (d->h - 1) - (hh + slp);
		} else {
			slx = d->x + slp;
			sly = d->y + (d->h / 2) - (slhan->h / 2);
		}
		draw_sprite(b, slhan, slx, sly);
	} else {
		if (vert) {
			slx = d->x;
			sly = d->y + (d->h) - (hh + slp);
			slw = d->w - 1;
			slh = hh - 1;
		} else {
			slx = d->x + slp;
			sly = d->y;
			slw = hh - 1;
			slh = d->h - 1;
		}

		rectfill(b, slx + 2, sly, slx + (slw - 2), sly + slh, sfg);
		vline(b, slx + 1, sly + 1, sly + slh - 1, sfg);
		vline(b, slx + slw - 1, sly + 1, sly + slh - 1, sfg);
		vline(b, slx, sly + 2, sly + slh - 2, sfg);
		vline(b, slx + slw, sly + 2, sly + slh - 2, sfg);
		vline(b, slx + 1, sly + 2, sly + slh - 2, d->bg);
		hline(b, slx + 2, sly + 1, slx + slw - 2, d->bg);
		putpixel(b, slx + 2, sly + 2, d->bg);
	}

	if (d->flags & D_GOTFOCUS)
		dotted_rect(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, sfg, d->bg);
}

static void al_progress(BITMAP *b, DIALOG *d) {
	int fg = fgc(d), x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	char buf[64];
	rectfill(b, d->x + 1, d->y + 1, x2 - 1, y2 - 1, d->bg);
	rect(b, d->x, d->y, x2, y2, fg);
	if (d->d2 < 0) {
		/* indeterminate: moving diagonal stripes */
		int phase = (gui_time_ms / 40) % 8;
		for (int x = d->x + 2 - 8 + phase; x < x2; x += 8)
			for (int k = 0; k < 4; k++)
				line(b, MAX(d->x + 2, x + k), y2 - 2, MIN(x2 - 2, x + k + d->h - 4), d->y + 2, fg);
		rect(b, d->x, d->y, x2, y2, fg);
		return;
	}
	int fill = (d->w - 4) * CLAMP(0, d->d2, MAX(1, d->d1)) / MAX(1, d->d1);
	if (fill > 0)
		rectfill(b, d->x + 2, d->y + 2, d->x + 1 + fill, y2 - 2, fg);
	const char *label = d->dp;
	if (!label) {
		snprintf(buf, sizeof(buf), "%d%%", 100 * CLAMP(0, d->d2, MAX(1, d->d1)) / MAX(1, d->d1));
		label = buf;
	}
	int tx = d->x + d->w / 2, ty = d->y + (d->h - th()) / 2;
	/* text in fg over the empty part, bg over the fill */
	set_clip_rect(b, d->x + 2 + fill, d->y, x2, y2);
	gui_textout_ex(b, label, tx, ty, fg, -1, TRUE);
	set_clip_rect(b, d->x, d->y, d->x + 1 + fill, y2);
	gui_textout_ex(b, label, tx, ty, d->bg, -1, TRUE);
	set_clip_rect(b, 0, 0, b->w - 1, b->h - 1);
}

static void al_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	int fg = fgc(d), x, y, w, h, sx = 0, sw = 0;
	int top = d->y + M.tab_h - 1;
	al_shadow_box(b, &(DIALOG){NULL, d->x, top, d->w, d->h - M.tab_h + 1, d->fg, d->bg, 0, d->flags & D_DISABLED,
	                           0, 0, NULL, NULL, NULL});
	for (int i = 0; names && names[i]; i++) {
		if (!gui_tab_rect(d, i, &x, &y, &w, &h))
			break;
		int sel = i == d->d1, dis = (d->d2 >> i) & 1;
		int ty = sel ? y : y + 2;
		rectfill(b, x, ty, x + w - 1, top, d->bg);
		hline(b, x + 1, ty, x + w - 2, fg);
		vline(b, x, ty + 1, top, fg);
		vline(b, x + w - 1, ty + 1, top, fg);
		gui_textout_ex(b, names[i], x + w / 2, ty + (top - ty - th()) / 2 + 1, dis ? gui_mg_color : fg, -1, TRUE);
		if (sel) {
			sx = x;
			sw = w;
		}
		if (sel && (d->flags & D_GOTFOCUS))
			dotted_rect(b, x + 2, ty + 2, x + w - 3, top - 2, fg, d->bg);
	}
	if (sw)
		hline(b, sx + 1, top, sx + sw - 2, d->bg);
}

/* ── images, feedback ─────────────────────────────────────────────────── */

static void al_desktop_icon(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int sel = d->flags & D_SELECTED, fg = fgc(d);
	int iy = d->y;
	if (icon) {
		int ix = d->x + (d->w - icon->w) / 2;
		gui_draw_alpha(b, icon, ix, iy);
		if (sel)
			for (int y = 0; y < icon->h; y++)
				for (int x = (y & 1); x < icon->w; x += 2)
					if (geta32(getpixel(icon, x, y)) > 128)
						putpixel(b, ix + x, iy + y, fg);
		iy += icon->h + 2;
	}
	if (d->dp2) {
		int tw = gui_strlen(d->dp2), tx = d->x + (d->w - tw) / 2;
		rectfill(b, tx - 2, iy, tx + tw + 1, iy + th(), sel ? fg : d->bg);
		gui_textout_ex(b, d->dp2, tx, iy + 1, sel ? d->bg : fg, -1, FALSE);
	}
}

static void al_tooltip(BITMAP *b, DIALOG *d) {
	DIALOG t = *d;
	al_shadow_box(b, &t);
	if (d->dp)
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x - 1, d->y - 2, d->w, d->h + 4, 0, fgc(d), TRUE, TRUE);
}

static void al_alert_icon(BITMAP *b, int kind, int x, int y) {
	int fg = gui_fg_color, bg = gui_bg_color;
	switch (kind) {
		case GUI_ALERT_STOP:
			circlefill(b, x + 15, y + 15, 15, fg);
			rectfill(b, x + 7, y + 13, x + 23, y + 17, bg);
			break;
		case GUI_ALERT_CAUTION: {
			int pts[6] = {x + 15, y + 1, x + 30, y + 29, x, y + 29};
			polygon(b, 3, pts, fg);
			rectfill(b, x + 14, y + 10, x + 16, y + 21, bg);
			rectfill(b, x + 14, y + 24, x + 16, y + 26, bg);
			break;
		}
		default:
			circlefill(b, x + 15, y + 15, 15, fg);
			circlefill(b, x + 15, y + 15, 13, bg);
			rectfill(b, x + 14, y + 7, x + 16, y + 9, fg);
			rectfill(b, x + 14, y + 12, x + 16, y + 23, fg);
			hline(b, x + 12, y + 12, x + 16, fg);
			hline(b, x + 12, y + 23, x + 18, fg);
	}
}

/* 1-bit cursors: '#' black, '.' white */
static const char *const cursor_arrow[] = {
	"#",           "##",          "#.#",         "#..#",        "#...#",       "#....#",
	"#.....#",     "#......#",    "#.......#",   "#........#",  "#.....#####", "#..#..#",
	"#.# #..#",    "##  #..#",    "#    #..#",   "     #..#",   "      ##",    NULL};
static const char *const cursor_busy[] = {
	"###########", "#.........#", " #.......#",  " #.#.#.#.#",  "  #.#.#.#",   "   #.#.#",
	"    #.#",     "    #.#",     "   #...#",    "  #..#..#",   " #...#...#",  " #..#.#..#",
	"#.#.#.#.#.#", "###########", NULL};
static const char *const cursor_ibeam[] = {
	"##.##", "  #", "  #", "  #", "  #", "  #", "  #", "  #", "  #", "  #", "  #", "  #", "  #", "##.##", NULL};

static void draw_cursor_art(BITMAP *b, const char *const *art, int x, int y, int ink, int paper) {
	for (int j = 0; art[j]; j++)
		for (int i = 0; art[j][i]; i++) {
			if (art[j][i] == '#')
				putpixel(b, x + i, y + j, ink);
			else if (art[j][i] == '.')
				putpixel(b, x + i, y + j, paper);
		}
}

static void al_cursor(BITMAP *b, int kind, int x, int y) {
	int ink = black(), paper = makecol(255, 255, 255);
	if (kind == GUI_CURSOR_BUSY)
		draw_cursor_art(b, cursor_busy, x - 5, y - 7, ink, paper);
	else if (kind == GUI_CURSOR_IBEAM)
		draw_cursor_art(b, cursor_ibeam, x - 2, y - 7, ink, paper);
	else
		draw_cursor_art(b, cursor_arrow, x, y, ink, paper);
}

GUI_THEME THEME = {
#ifdef ALLEGRO_THEME_8X12
	.name = "allegro12",
	.title = "Allegro 4 (8x12 font)",
#else
	.name = "allegro",
	.title = "Allegro 4",
#endif
	.load = allegro_load,
	.clear = al_clear,
	.desktop = al_desktop,
	.box = al_box,
	.shadow_box = al_shadow_box,
	.panel = al_panel,
	.groupbox = al_groupbox,
	.separator = al_separator,
	.window = al_window,
	.window_part = al_window_part,
	.dialog_frame = al_dialog_frame,
	.statusbar = al_statusbar,
	.menu_bar = al_menu_frame,
	.menu_popup = al_menu_frame,
	.menu_item = al_menu_item,
	.button = al_button,
	.toggle = al_button,
	.icon = al_icon,
	.icon_button = al_icon_button,
	.bevel_button = al_bevel_button,
	.switch_ = al_switch,
	.check = al_check,
	.radio = al_radio,
	.popup = al_popup,
	.stepper = al_stepper,
	.text = al_text,
	.edit = al_edit,
	.textbox = al_textbox,
	.list = al_list,
	.icon_list = al_icon_list,
	.tree = al_tree,
	.slider = al_slider,
	.scrollbar = al_scrollbar,
	.progress = al_progress,
	.tabs = al_tabs,
	.desktop_icon = al_desktop_icon,
	.tooltip = al_tooltip,
	.alert_icon = al_alert_icon,
	.cursor = al_cursor,
};
