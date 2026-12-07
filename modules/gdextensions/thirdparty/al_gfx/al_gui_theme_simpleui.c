/*
 * al_gui_theme_simpleui.c - the "simpleui" theme: the Simple UI v0.5 kit
 * (smooth mobile-game style, see demos/demo5.c) as a desktop widget set.
 *
 * Pieces come from ui_simpleui.h. The kit's own sprites are used wherever
 * it has one, at half size (the "_s" set):
 *   - teal window panel (+ a blue-grey copy for inactive windows), cream
 *     content panel, light / dark frames, slanted tabs;
 *   - glossy buttons in green / red / sky / orange (+ pressed, hover and
 *     grey copies made at load time with Unity's Button colour tints);
 *   - gradient fills, toggles, the white vector icons, Fredoka One text,
 *     the radial backdrop.
 * Everything else is drawn anti-aliased in the kit's rounded style and
 * palette: check marks, radio dots, slider knobs, arrows, scroll bars,
 * selection pills, focus rings, cursors.
 *
 * Fonts: Fredoka One 14 px for controls and menus, 18 px for titles, 12 px
 * small (the kit's 18 / 30 px sizes are for a phone screen).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_simpleui.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

#define M (gui_theme_simpleui.m)

static const AAFont *const F_CTL = &fredoka14;
static const AAFont *const F_TITLE = &fredoka18;
static const AAFont *const F_SMALL = &fredoka12;

static int dis(const DIALOG *d) { return (d->flags & D_DISABLED) != 0; }
static int text_color(const DIALOG *d) { return dis(d) ? SUI_GREY : SUI_TEXT_DARK; }

/* ── text helpers ─────────────────────────────────────────────────────── */

/* Strip '&' markers: returns the index of the underlined character or -1. */
static int strip_amp(const char *s, char *out, int size) {
	int n = 0, ul = -1;
	for (; *s && n < size - 1; s++) {
		if (*s == '&') {
			if (s[1] == '&')
				s++;
			else {
				ul = n;
				continue;
			}
		}
		out[n++] = *s;
	}
	out[n] = 0;
	return ul;
}

static int amp_width(const AAFont *f, const char *s) {
	char buf[256];
	strip_amp(s, buf, sizeof(buf));
	return ui_aa_text_width(f, buf);
}

/* Text with '&' shortcut underline (2 px below the baseline), optional drop
 * shadow (shadow < 0: none). Returns the width. */
static int amp_text(BITMAP *b, const AAFont *f, const char *s, int x, int y, int color, int shadow) {
	char buf[256];
	int ul = strip_amp(s, buf, sizeof(buf));
	if (shadow >= 0)
		ui_aa_text(b, f, buf, x, y + 1, shadow);
	ui_aa_text(b, f, buf, x, y, color);
	if (ul >= 0 && buf[ul]) {
		const AAGlyph *H = ui_aa_glyph(f, 'H');
		int ux = x, uy = y + H->yoff + H->h + 2;
		for (int i = 0; i < ul; i++)
			ux += ui_aa_glyph(f, (unsigned char)buf[i])->advance;
		int uw = ui_aa_glyph(f, (unsigned char)buf[ul])->advance - 1;
		if (shadow >= 0)
			hline(b, ux, uy + 1, ux + uw - 1, shadow);
		hline(b, ux, uy, ux + uw - 1, color);
	}
	return ui_aa_text_width(f, buf);
}

/* Plain text clipped with "..." to w. */
static int fit_text(BITMAP *b, const AAFont *f, const char *s, int x, int y, int w, int color, int shadow) {
	char buf[256];
	ustrzcpy(buf, (int)sizeof(buf) - 4, s);
	if (ui_aa_text_width(f, buf) > w) {
		int len = (int)strlen(buf);
		while (len > 0) {
			buf[--len] = 0;
			strcat(buf, "...");
			if (ui_aa_text_width(f, buf) <= w)
				break;
			buf[len] = 0;
		}
		if (!len)
			return 0;
	}
	if (shadow >= 0)
		ui_aa_text(b, f, buf, x, y + 1, shadow);
	ui_aa_text(b, f, buf, x, y, color);
	return ui_aa_text_width(f, buf);
}

/* ── clipping ─────────────────────────────────────────────────────────── */

typedef struct { int x1, y1, x2, y2; } CLIP;

static CLIP clip_push(BITMAP *b, int x1, int y1, int x2, int y2) {
	CLIP c;
	get_clip_rect(b, &c.x1, &c.y1, &c.x2, &c.y2);
	add_clip_rect(b, x1, y1, x2, y2);
	return c;
}

static void clip_pop(BITMAP *b, CLIP c) { set_clip_rect(b, c.x1, c.y1, c.x2, c.y2); }

/* ── load ─────────────────────────────────────────────────────────────── */

static void sui_load(GUI_THEME *t) {
	sui_init();
	const AAFont *roles[GUI_FONT_COUNT] = {F_CTL, F_CTL, F_TITLE, F_SMALL, F_CTL};
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = NULL;
		t->fonts[i].aa = roles[i];
		t->fonts[i].y_offset = 0;
	}
	t->c.fg = SUI_TEXT_DARK;
	t->c.bg = SUI_CREAM;
	t->c.mg = SUI_GREY;
	t->c.text = SUI_TEXT_DARK;
	t->c.text_disabled = SUI_GREY;
	t->c.face = SUI_SKY;
	t->c.light = SUI_WHITE;
	t->c.shadow = SUI_CREAM_DD;
	t->c.dark = SUI_TEAL_DEEP;
	t->c.field = SUI_PAPER;
	t->c.field_text = SUI_TEXT_DARK;
	t->c.select = SUI_SKY;
	t->c.select_text = SUI_WHITE;
	t->c.desktop = SUI_BG_CENTRE;
	t->c.window = SUI_CREAM;
	t->c.title = SUI_TEAL;
	t->c.title_text = SUI_WHITE;
	t->c.accent = SUI_GREEN;

	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = 1;
	/* menus: teal bar, cream rounded pop-ups with a 3 px soft shadow */
	m->menu_bar_h = 26;
	m->menu_item_h = 24;
	m->menu_sep_h = 10;
	m->menu_bar_pad = 20;
	m->menu_pad = 44;
	m->menu_child_w = 16;
	m->menu_frame = 3;
	m->menu_frame_extra = 3;
	m->menu_bar_x0 = 6;
	m->menu_drop_dx = 0;
	m->menu_drop_dy = 1;
	m->menu_sub_dx = 8;
	m->menu_sub_dy = -3;
	/* buttons: the half-size button sprite, 26 px face + 4 px lip */
	m->button_h = 30;
	m->button_pad = 14;
	m->check_h = 22;
	m->edit_h = 26;
	m->edit_pad = 8;
	m->textbox_pad = 5;
	m->row_h = 20;
	m->list_pad = 4;
	m->scroll_w = 14;
	m->scroll_arrow = 0; /* mobile style: no arrow buttons */
	m->scroll_min_thumb = 20;
	m->scroll_inset = 4;
	m->icon_cell_w = 90;
	m->icon_cell_h = 52;
	m->tree_indent = 16;
	m->slider_handle = 20;
	m->slider_h = 22;
	m->progress_h = 18;
	m->stepper_w = 20;
	m->popup_h = 28;
	m->title_h = 30;
	m->frame = 6;
	m->statusbar_h = 24;
	m->tab_h = 26;
	m->tab_pad = 14;
	m->tab_overlap = 6;
	m->groupbox_top = 22;
	m->alert_style = GUI_ALERT_STYLE_ICON;
	m->alert_pad = 16;
	m->alert_icon = 40;
	m->alert_button_w = 84;
	m->alert_button_h = 30;
	m->spacing = 6;
	m->margin = 8;
}

static void sui_unload(GUI_THEME *t) {
	(void)t;
	sui_exit();
}

/* ── surfaces ─────────────────────────────────────────────────────────── */

/* the pack's sample background: a radial vignette */
static void s_clear(BITMAP *b, DIALOG *d) {
	(void)d;
	sui_backdrop(b, 0, 0, b->w, b->h);
}

static void s_desktop(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	switch (img ? d->d1 : (d->d1 == GUI_DESKTOP_THEME ? GUI_DESKTOP_THEME : GUI_DESKTOP_SOLID)) {
		case GUI_DESKTOP_PATTERN:
		case GUI_DESKTOP_TILE:
			drawing_mode(DRAW_MODE_COPY_PATTERN, img, 0, 0);
			rectfill(b, d->x, d->y, x2, y2, 0);
			solid_mode();
			break;
		case GUI_DESKTOP_PICTURE:
			rectfill(b, d->x, d->y, x2, y2, SUI_BG_EDGE);
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
			break;
		case GUI_DESKTOP_SOLID:
			rectfill(b, d->x, d->y, x2, y2, SUI_BG_CENTRE);
			break;
		default:
			sui_backdrop(b, d->x, d->y, d->w, d->h);
	}
}

/* cream content panel */
static void s_box(BITMAP *b, DIALOG *d) { sui_s_content(b, d->x, d->y, d->w, d->h); }

static void s_shadow_box(BITMAP *b, DIALOG *d) {
	sui_shadow(b, d->x, d->y, d->w, d->h, 8, 2);
	sui_s_content(b, d->x, d->y, d->w, d->h);
}

static void s_panel(BITMAP *b, DIALOG *d) {
	switch (d->d1) {
		case GUI_PANEL_RAISED: s_shadow_box(b, d); break;
		case GUI_PANEL_INSET: sui_s_frame(b, 0, d->x, d->y, d->w, d->h); break;    /* light frame */
		case GUI_PANEL_INVERTED: sui_s_frame(b, 1, d->x, d->y, d->w, d->h); break; /* dark frame */
		default: sui_round_fill(b, d->x, d->y, d->w, d->h, 8, SUI_CREAM_D, 255);  /* a well in the panel */
	}
}

/* a slightly darker rounded card with its caption inside the top band */
static void s_groupbox(BITMAP *b, DIALOG *d) {
	sui_round_fill(b, d->x, d->y, d->w, d->h, 8, SUI_CREAM_D, 255);
	if (d->dp && ugetc(d->dp))
		amp_text(b, F_CTL, d->dp, d->x + 10, sui_text_y(F_CTL, d->y + 2, M.groupbox_top - 2), text_color(d), -1);
}

/* an engraved 2 px rounded line */
static void s_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h) {
		int y = d->y + d->h / 2 - 1;
		sui_round_fill(b, d->x, y, d->w, 2, 1, SUI_CREAM_DD, 255);
		sui_round_fill(b, d->x, y + 2, d->w, 1, 0.5f, SUI_WHITE, 160);
	} else {
		int x = d->x + d->w / 2 - 1;
		sui_round_fill(b, x, d->y, 2, d->h, 1, SUI_CREAM_DD, 255);
		sui_round_fill(b, x + 2, d->y, 1, d->h, 0.5f, SUI_WHITE, 160);
	}
}

/* ── windows: teal window panel, white Fredoka title, cream client ─────── */

#define BOX 22 /* title bar buttons incl. their lip */

static int box_slot(int flags, int part) {
	/* slots from the right: close, zoom/maximise, collapse/minimise, help */
	static const int masks[4] = {GUI_WIN_CLOSE, GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE, GUI_WIN_COLLAPSE | GUI_WIN_MINIMIZE,
	                             GUI_WIN_HELP};
	int want;
	switch (part) {
		case GUI_PART_CLOSE: want = 0; break;
		case GUI_PART_ZOOM: case GUI_PART_MAXIMIZE: want = 1; break;
		case GUI_PART_COLLAPSE: case GUI_PART_MINIMIZE: want = 2; break;
		default: want = 3;
	}
	int slot = 0;
	for (int i = 0; i < want; i++)
		if (flags & masks[i])
			slot++;
	return slot;
}

static int s_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	int t = M.title_h, f = M.frame, flags = d->d1;
	switch (part) {
		case GUI_PART_CLIENT:
			*x = d->x + f;
			*y = d->y + t;
			*w = d->w - 2 * f;
			*h = d->h - t - f - 2;
			return *h > 0 && *w > 0;
		case GUI_PART_TITLE:
			*x = d->x;
			*y = d->y;
			*w = d->w;
			*h = t;
			return 1;
		case GUI_PART_CLOSE:
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE:
		case GUI_PART_HELP: {
			static const int need[] = {0, 0, 0, GUI_WIN_CLOSE, GUI_WIN_ZOOM, GUI_WIN_COLLAPSE, GUI_WIN_MINIMIZE,
			                           GUI_WIN_MAXIMIZE, GUI_WIN_HELP};
			if (!(flags & need[part]))
				return 0;
			*w = *h = BOX;
			*x = d->x + d->w - f - 2 - BOX - box_slot(flags, part) * (BOX + 4);
			*y = d->y + (t - BOX) / 2 + 1;
			return 1;
		}
		case GUI_PART_GROW:
			if (!(flags & GUI_WIN_GROW))
				return 0;
			*w = *h = 14;
			*x = d->x + d->w - f - *w;
			*y = d->y + d->h - f - 2 - *h;
			return 1;
		case GUI_PART_INFO:
			if (!d->dp2)
				return 0;
			*x = d->x + f;
			*y = d->y + t;
			*w = d->w - 2 * f;
			*h = F_CTL->height + 4;
			return 1;
	}
	return 0;
}

/* glyph of a title-bar button, white on its face */
static void box_glyph(BITMAP *b, int part, int x, int y, int w, int fh) {
	float cx = x + w / 2.0f, cy = y + fh / 2.0f;
	switch (part) {
		case GUI_PART_CLOSE: sui_put_centred(b, SUI_S_I_CLOSE, (int)cx, (int)cy); break; /* kit icon */
		case GUI_PART_ZOOM: sui_put_centred(b, SUI_S_I_PLUS, (int)cx, (int)cy); break;   /* kit icon */
		case GUI_PART_MAXIMIZE: sui_round_ring(b, (int)cx - 5, (int)cy - 5, 10, 10, 2.5f, 2, SUI_WHITE, 255); break;
		case GUI_PART_COLLAPSE: sui_stroke(b, cx - 4, cy, cx + 4, cy, 1.4f, SUI_WHITE); break;
		case GUI_PART_MINIMIZE: sui_stroke(b, cx - 4, cy + 3, cx + 4, cy + 3, 1.4f, SUI_WHITE); break;
		default: ui_aa_text_centre(b, F_CTL, "?", (int)cx + 1, sui_text_y(F_CTL, y, fh), SUI_WHITE);
	}
}

static void s_window(BITMAP *b, DIALOG *d, int pressed) {
	int active = !(d->flags & D_INACTIVE), x, y, w, h;
	sui_shadow(b, d->x, d->y, d->w, d->h, 8, 2);
	sui_s_window(b, active, d->x, d->y, d->w, d->h);

	static const int boxes[] = {GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_MAXIMIZE, GUI_PART_COLLAPSE,
	                            GUI_PART_MINIMIZE, GUI_PART_HELP};
	static const int colors[] = {SUI_C_RED, SUI_C_GREEN, SUI_C_GREEN, SUI_C_ORANGE, SUI_C_ORANGE, SUI_C_SKY};
	int right = d->x + d->w - M.frame;
	for (int i = 0; i < 6; i++) {
		if (!s_window_part(d, boxes[i], &x, &y, &w, &h))
			continue;
		int on = pressed == boxes[i];
		sui_s_button(b, active ? colors[i] : SUI_C_GREY, on ? SUI_PRESSED : 0, x, y, w, h);
		box_glyph(b, boxes[i], x, y + (on ? 1 : 0), w, h - SUI_S_LIP);
		right = MIN(right, x);
	}
	if (d->dp && ugetc(d->dp)) {
		const AAFont *f = F_TITLE;
		int tw = ui_aa_text_width(f, d->dp), left = d->x + M.frame + 6;
		int tx = d->x + (d->w - tw) / 2;
		if (tx + tw > right - 6)
			tx = MAX(left, (left + right - 6 - tw) / 2);
		int ty = sui_text_y(f, d->y + 1, M.title_h - 3);
		/* white with the deep teal drop shadow of the kit's window titles */
		fit_text(b, f, d->dp, tx, ty + 1, right - 6 - tx, active ? SUI_TEAL_DEEP : SUI_GREY_D, -1);
		fit_text(b, f, d->dp, tx, ty, right - 6 - tx, active ? SUI_WHITE : SUI_CREAM_D, -1);
	}
	if (d->d2 > 0 || !s_window_part(d, GUI_PART_CLIENT, &x, &y, &w, &h))
		return; /* collapsed: title bar only */
	sui_s_content(b, x, y, w, h);
	if (s_window_part(d, GUI_PART_INFO, &x, &y, &w, &h)) {
		fit_text(b, F_CTL, d->dp2, x + 8, sui_text_y(F_CTL, y, h), w - 16, SUI_TEXT_DARK, -1);
		sui_round_fill(b, x + 4, y + h - 1, w - 8, 2, 1, SUI_CREAM_DD, 255);
	}
	if (s_window_part(d, GUI_PART_GROW, &x, &y, &w, &h))
		for (int k = 0; k < 3; k++) /* three grip dots along the corner */
			for (int j = 0; j <= k; j++)
				sui_disc(b, x + w - 3.5f - (k - j) * 4, y + h - 3.5f - j * 4, 1.3f, SUI_CREAM_DD, 255);
}

/* window panel with the cream content inset (alerts, dialogs) */
static void s_dialog_frame(BITMAP *b, DIALOG *d) {
	int top = M.frame;
	sui_shadow(b, d->x, d->y, d->w, d->h, 8, 3);
	sui_s_window(b, !(d->flags & D_INACTIVE), d->x, d->y, d->w, d->h);
	if (d->dp && ugetc(d->dp)) {
		const AAFont *f = F_TITLE;
		int ty = sui_text_y(f, d->y + 1, M.title_h - 3);
		int tx = d->x + (d->w - ui_aa_text_width(f, d->dp)) / 2;
		ui_aa_text_shadow(b, f, d->dp, tx, ty, SUI_WHITE, SUI_TEAL_DEEP, 0, 1);
		top = M.title_h;
	}
	sui_s_content(b, d->x + M.frame, d->y + top, d->w - 2 * M.frame, d->h - top - M.frame - 2);
}

/* a teal footer band in the window colour; fields split at tabs */
static void s_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *f, *last;
	int x = d->x + 10;
	/* rounded top corners only: the bottom merges into the window frame */
	CLIP c = clip_push(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1);
	sui_round_fill(b, d->x, d->y, d->w, d->h + 8, 6, SUI_TEAL_DARK, 255);
	clip_pop(b, c);
	sui_round_fill(b, d->x + 3, d->y + 1, d->w - 6, 2, 1, SUI_TEAL, 255); /* top highlight */
	if (!d->dp)
		return;
	ustrzcpy(buf, sizeof(buf), d->dp);
	int ty = sui_text_y(F_CTL, d->y, d->h);
	for (f = ustrtok_r(buf, "\t", &last); f; f = ustrtok_r(NULL, "\t", &last)) {
		if (x > d->x + 10) {
			sui_disc(b, x - 8.5f, d->y + d->h / 2.0f, 2, SUI_WHITE, 140);
		}
		x += fit_text(b, F_CTL, f, x, ty, d->x + d->w - 8 - x, dis(d) ? SUI_GREY : SUI_WHITE, SUI_TEAL_DEEP) + 18;
	}
}

/* ── menus ────────────────────────────────────────────────────────────── */

/* the menu bar is a strip of the teal window panel */
static void s_menu_bar(BITMAP *b, int x, int y, int w, int h) { sui_s_window(b, 1, x, y, w, h); }

/* pop-ups: a cream content panel with a soft shadow */
static void s_menu_popup(BITMAP *b, int x, int y, int w, int h) {
	int e = M.menu_frame_extra;
	sui_shadow(b, x, y, w - e, h - e, 8, e);
	sui_s_content(b, x, y, w - e, h - e);
	sui_round_ring(b, x, y, w - e, h - e, 8, 1, SUI_TEAL_DEEP, 60);
}

static char *split_tab(const char *s, char **t1, char **t2) {
	char *buf = _al_ustrdup(s), *last;
	*t1 = ustrtok_r(buf, "\t", &last);
	*t2 = ustrtok_r(NULL, "", &last);
	return buf;
}

/* selection: the sky fill in a rounded pill (lists and menus) */
static void select_pill(BITMAP *b, int x, int y, int w, int h, int disabled) {
	if (disabled)
		sui_round_fill(b, x, y, w, h, 6, SUI_CREAM_D, 255);
	else {
		sui_round_fill(b, x, y + 1, w, h, 6, SUI_SKY_D, 255);
		sui_round_sprite(b, sui_sprite(SUI_FILL_SKY), x, y, w, h, 6, 255);
	}
}

static void s_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel) {
	const AAFont *f = F_CTL;
	int disabled = (m->flags & D_DISABLED) != 0;
	char *buf, *t1, *t2;

	if (bar) {
		int bh = M.menu_bar_h - 2 * M.menu_frame - 2; /* the bar's face, above its 2 px lip */
		if (sel)
			select_pill(b, x, y, w, bh - 1, disabled);
		if (!ugetc(m->text))
			return;
		buf = split_tab(m->text, &t1, &t2);
		if (t1)
			amp_text(b, f, t1, x + M.menu_bar_pad / 2, sui_text_y(f, y, bh), disabled ? SUI_TAB_GREY : SUI_WHITE,
			         disabled ? -1 : (sel ? SUI_SKY_D : SUI_TEAL_DEEP));
		free(buf);
		return;
	}

	if (!ugetc(m->text)) {
		sui_round_fill(b, x + 8, y + h / 2 - 1, w - 16, 2, 1, SUI_CREAM_DD, 255);
		return;
	}
	if (sel)
		select_pill(b, x + 2, y + 1, w - 4, h - 2, disabled);
	int ink = disabled ? SUI_GREY : sel ? SUI_WHITE : SUI_TEXT_DARK;
	int shadow = sel && !disabled ? SUI_SKY_D : -1;
	int ty = sui_text_y(f, y, h);
	buf = split_tab(m->text, &t1, &t2);
	if (t1)
		amp_text(b, f, t1, x + 22, ty, ink, shadow);
	if (t2)
		amp_text(b, f, t2, x + w - 12 - amp_width(f, t2) - (m->child ? 10 : 0), ty,
		         disabled ? SUI_GREY : sel ? SUI_WHITE : SUI_GREY_D, shadow);
	free(buf);
	if (m->child)
		sui_arrow(b, x + w - 11, y + h / 2.0f, 8, 3, ink);
	if (m->flags & D_SELECTED) { /* the check: a small green tick */
		int c = disabled ? SUI_GREY : sel ? SUI_WHITE : SUI_GREEN_D;
		float cy = y + h / 2.0f;
		sui_stroke(b, x + 8, cy, x + 11, cy + 3, 1.2f, c);
		sui_stroke(b, x + 11, cy + 3, x + 16, cy - 4, 1.2f, c);
	}
}

/* ── buttons ──────────────────────────────────────────────────────────── */

static int button_state(const DIALOG *d) {
	return (dis(d) ? SUI_DISABLED : 0) | ((d->flags & D_SELECTED) ? SUI_PRESSED : 0) |
	       ((d->flags & D_GOTMOUSE) ? SUI_HOT : 0);
}

/* label centred on the face (above the lip), white on the kit's lip-coloured shadow */
static void button_label(BITMAP *b, const DIALOG *d, const char *s, int color, int x, int y, int w, int h) {
	int st = button_state(d), off = (st & SUI_PRESSED) ? 1 : 0;
	int fh = h - SUI_S_LIP, tw = amp_width(F_CTL, s);
	int tx = x + (w - tw) / 2, ty = sui_text_y(F_CTL, y, fh) + off;
	if (st & SUI_DISABLED)
		amp_text(b, F_CTL, s, tx, ty, makecol(0xE4, 0xE9, 0xEC), -1);
	else
		amp_text(b, F_CTL, s, tx, ty, SUI_WHITE, sui_lip_color(color));
}

static void draw_button(BITMAP *b, DIALOG *d, int color) {
	sui_s_button(b, color, button_state(d), d->x, d->y, d->w, d->h);
	if (d->dp)
		button_label(b, d, d->dp, color, d->x, d->y, d->w, d->h);
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 8);
}

/* sky buttons; the default one is the kit's green "confirm" button */
static void s_button(BITMAP *b, DIALOG *d) { draw_button(b, d, (d->flags & D_DEFAULT) ? SUI_C_GREEN : SUI_C_SKY); }

/* a toggle that is on turns orange (pressed tint while the mouse holds it) */
static void s_toggle(BITMAP *b, DIALOG *d) {
	DIALOG t = *d;
	int on = d->flags & D_SELECTED;
	t.flags &= ~D_SELECTED;
	if (d->flags & D_PRESSED)
		t.flags |= D_SELECTED;
	draw_button(b, &t, on ? SUI_C_ORANGE : (d->flags & D_DEFAULT) ? SUI_C_GREEN : SUI_C_SKY);
}

static void draw_icon_faded(BITMAP *b, BITMAP *icon, int x, int y, int faded) {
	gui_draw_alpha(b, icon, x, y);
	if (faded) /* wash the icon out towards the grey of disabled text */
		for (int j = 0; j < icon->h; j++)
			for (int i = 0; i < icon->w; i++) {
				int p = getpixel(icon, i, j);
				int a = bitmap_color_depth(icon) == 32 ? geta32(p) : (p == bitmap_mask_color(icon) ? 0 : 255);
				if (a > 0)
					ui_blend_pixel(b, x + i, y + j, SUI_GREY, a * 160 / 255);
			}
}

/* d_icon_proc: the bitmap itself; pressed = shifted and darkened */
static void s_icon(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int sel = d->flags & D_SELECTED, depth = 0;
	if (sel && d->dp2)
		img = d->dp2;
	else if (sel)
		depth = d->d1 > 0 ? d->d1 : 2;
	if (dis(d) && d->dp3)
		img = d->dp3;
	if (img) {
		if (img->w == d->w - depth && img->h == d->h - depth)
			gui_draw_alpha(b, img, d->x + depth, d->y + depth);
		else
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x + depth, d->y + depth, d->w - depth, d->h - depth);
		if (sel && !d->dp2)
			sui_round_fill(b, d->x + depth, d->y + depth, d->w - depth, d->h - depth, 6, SUI_BG_EDGE, 60);
		if (dis(d) && !d->dp3)
			sui_round_fill(b, d->x, d->y, d->w, d->h, 6, SUI_CREAM, 150);
	}
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 6);
}

/* the kit's square navigation buttons: sky button with a centred icon */
static void s_icon_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int st = button_state(d), off = (st & SUI_PRESSED) ? 1 : 0, fh = d->h - SUI_S_LIP;
	sui_s_button(b, SUI_C_SKY, st, d->x, d->y, d->w, d->h);
	int lw = d->dp2 ? amp_width(F_CTL, d->dp2) + 4 : 0, iw = icon ? icon->w : 0;
	int x = d->x + (d->w - iw - lw) / 2;
	if (icon)
		draw_icon_faded(b, icon, x, d->y + (fh - icon->h) / 2 + off, st & SUI_DISABLED);
	if (d->dp2)
		amp_text(b, F_CTL, d->dp2, x + iw + 4, sui_text_y(F_CTL, d->y, fh) + off,
		         (st & SUI_DISABLED) ? makecol(0xE4, 0xE9, 0xEC) : SUI_WHITE, (st & SUI_DISABLED) ? -1 : SUI_SKY_D);
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 8);
}

/* square button: icon (dp2) above its label */
static void s_bevel_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp2;
	int color = (d->flags & D_DEFAULT) ? SUI_C_GREEN : SUI_C_SKY;
	int st = button_state(d), off = (st & SUI_PRESSED) ? 1 : 0, fh = d->h - SUI_S_LIP;
	sui_s_button(b, color, st, d->x, d->y, d->w, d->h);
	if (icon) {
		int ih = icon->h + (d->dp ? F_CTL->height : 0);
		int iy = d->y + (fh - ih) / 2 + off;
		draw_icon_faded(b, icon, d->x + (d->w - icon->w) / 2, iy, st & SUI_DISABLED);
		if (d->dp) {
			int tw = amp_width(F_CTL, d->dp);
			amp_text(b, F_CTL, d->dp, d->x + (d->w - tw) / 2, iy + icon->h,
			         (st & SUI_DISABLED) ? makecol(0xE4, 0xE9, 0xEC) : SUI_WHITE,
			         (st & SUI_DISABLED) ? -1 : sui_lip_color(color));
		}
	} else if (d->dp)
		button_label(b, d, d->dp, color, d->x, d->y, d->w, d->h);
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 8);
}

/* the kit's toggle sprites: green pill = on, grey = off */
static void s_switch(BITMAP *b, DIALOG *d) {
	int on = d->flags & D_SELECTED, cy = d->y + d->h / 2;
	sui_s_toggle(b, d->x - 2, cy - 18, on, dis(d));
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x + 1, cy - 10, 30, 20, 10);
	if (d->dp)
		amp_text(b, F_CTL, d->dp, d->x + 38, sui_text_y(F_CTL, d->y, d->h), text_color(d), -1);
}

/* ── choices ──────────────────────────────────────────────────────────── */

#define MARK 18 /* check box / radio size */

/* box position: d1 != 0 puts it left of the label (Allegro's d_check_proc) */
static int mark_x(const DIALOG *d, int *text_x) {
	if (d->d1 || !d->dp) {
		*text_x = d->x + MARK + 7;
		return d->x;
	}
	*text_x = d->x;
	return d->x + amp_width(F_CTL, d->dp) + 7;
}

static void s_check(BITMAP *b, DIALOG *d) {
	int tx, x = mark_x(d, &tx), y = d->y + (d->h - MARK) / 2;
	sui_s_check(b, x, y, MARK, (d->flags & D_SELECTED) != 0, (d->flags & D_MIXED) != 0, dis(d));
	if (d->dp)
		amp_text(b, F_CTL, d->dp, tx, sui_text_y(F_CTL, d->y, d->h), text_color(d), -1);
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, x, y, MARK, MARK, 4);
}

static void s_radio(BITMAP *b, DIALOG *d) {
	int x = d->x, y = d->y + (d->h - MARK) / 2;
	if (d->d2 == 1)
		sui_s_check(b, x, y, MARK, (d->flags & D_SELECTED) != 0, 0, dis(d));
	else
		sui_s_radio(b, x, y, MARK, (d->flags & D_SELECTED) != 0, dis(d));
	if (d->dp)
		amp_text(b, F_CTL, d->dp, x + MARK + 7, sui_text_y(F_CTL, d->y, d->h), text_color(d), -1);
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, x, y, MARK, MARK, d->d2 == 1 ? 4 : MARK / 2.0f);
}

/* light frame with a sky drop-down button inside its right end */
static void s_popup(BITMAP *b, DIALOG *d, const char *text) {
	int bw = 22, bx = d->x + d->w - bw - 3, by = d->y + 3, bh = d->h - 5;
	int st = (dis(d) ? SUI_DISABLED : 0) | ((d->flags & D_SELECTED) ? SUI_PRESSED : 0) |
	         ((d->flags & D_GOTMOUSE) ? SUI_HOT : 0);
	sui_s_frame(b, 0, d->x, d->y, d->w, d->h);
	sui_s_button(b, SUI_C_SKY, st, bx, by, bw, bh);
	sui_arrow(b, bx + bw / 2.0f, by + (bh - SUI_S_LIP) / 2.0f + ((st & SUI_PRESSED) ? 1 : 0), 8, 1,
	          (st & SUI_DISABLED) ? makecol(0xE4, 0xE9, 0xEC) : SUI_WHITE);
	fit_text(b, F_CTL, text, d->x + 9, sui_text_y(F_CTL, d->y, d->h), bx - d->x - 13, text_color(d), -1);
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 5);
}

/* number field with a sky button split into up / down halves */
static void s_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	int sw = M.stepper_w, bx = d->x + d->w - sw, fw = d->w - sw - 2;
	int fh = d->h - SUI_S_LIP, mid = d->y + d->h / 2; /* the proc splits at h / 2 */
	int st = dis(d) ? SUI_DISABLED : (d->flags & D_GOTMOUSE) ? SUI_HOT : 0;
	sui_s_frame(b, 0, d->x, d->y, fw, d->h);
	sui_s_button(b, SUI_C_SKY, st, bx, d->y, sw, d->h);
	if (pressed && !dis(d)) { /* the held half in the pressed tint */
		CLIP c = pressed == 1 ? clip_push(b, bx, d->y, bx + sw - 1, mid - 1)
		                      : clip_push(b, bx, mid, bx + sw - 1, d->y + d->h - 1);
		sui_s_button(b, SUI_C_SKY, SUI_PRESSED, bx, d->y, sw, d->h);
		clip_pop(b, c);
	}
	int ink = dis(d) ? makecol(0xE4, 0xE9, 0xEC) : SUI_WHITE;
	hline(b, bx + 3, mid, bx + sw - 4, dis(d) ? SUI_GREY : SUI_SKY_D);
	sui_arrow(b, bx + sw / 2.0f, d->y + (mid - d->y) / 2.0f + 0.5f + (pressed == 1), 7, 0, ink);
	sui_arrow(b, bx + sw / 2.0f, mid + (d->y + fh - mid) / 2.0f + 0.5f + (pressed == 2), 7, 1, ink);
	snprintf(buf, sizeof(buf), "%d", d->d2);
	ui_aa_text(b, F_CTL, buf, d->x + fw - 8 - ui_aa_text_width(F_CTL, buf), sui_text_y(F_CTL, d->y, d->h),
	           text_color(d));
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, fw, d->h, 5);
}

/* ── text ─────────────────────────────────────────────────────────────── */

static void s_text(BITMAP *b, DIALOG *d, int align, int role) {
	const GUI_FONT *gf = gui_current_font();
	int color = text_color(d);
	(void)role;
	if (!d->dp)
		return;
	if (gf->aa) {
		const AAFont *f = gf->aa;
		int w = amp_width(f, d->dp);
		int x = align == 1 ? d->x + (d->w - w) / 2 : align == 2 ? d->x + d->w - w : d->x;
		amp_text(b, f, d->dp, x, d->y + gf->y_offset, color, -1);
	} else /* a FONT override (dp2) */
		gui_textout_ex(b, d->dp, align == 1 ? d->x + d->w / 2 : align == 2 ? d->x + d->w - gui_strlen(d->dp) : d->x,
		               d->y, color, -1, align == 1);
}

/* a disabled field: the frame washed out */
static void field_disabled(BITMAP *b, int x, int y, int w, int h) {
	sui_round_fill(b, x + 2, y + 2, w - 4, h - 4, 3, SUI_CREAM, 200);
}

/* the light frame (white field with the kit's black rim) */
static void s_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char pw[512];
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	const AAFont *f = F_CTL;
	int x0 = d->x + M.edit_pad, w = d->w - 2 * M.edit_pad, ty = sui_text_y(f, d->y, d->h);
	int focus = (d->flags & D_GOTFOCUS) != 0;
	sui_s_frame(b, 0, d->x, d->y, d->w, d->h);
	if (dis(d))
		field_disabled(b, d->x, d->y, d->w, d->h);
	CLIP c = clip_push(b, d->x + 3, d->y + 2, d->x + d->w - 4, d->y + d->h - 3);
	if (!ugetc(s) && d->dp2 && !focus)
		fit_text(b, f, d->dp2, x0, ty, w, SUI_GREY, -1);
	else {
		int x = x0, cx = x0, len = ustrlen(s);
		for (int p = first; p <= len; p++) {
			if (p == caret)
				cx = x;
			if (p == len)
				break;
			char ch[8];
			usetc(ch + usetc(ch, ugetc(s + uoffset(s, p))), 0);
			int cw = ui_aa_text_width(f, ch);
			if (x + cw > x0 + w)
				break;
			ui_aa_text(b, f, ch, x, ty, text_color(d));
			x += cw;
		}
		if (focus) { /* caret: a rounded sky bar */
			const AAGlyph *H = ui_aa_glyph(f, 'H');
			sui_round_fill(b, cx, ty + H->yoff - 2, 2, H->h + 4, 1, SUI_SKY, 255);
		}
	}
	clip_pop(b, c);
	if (focus)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 5);
}

/* ── scroll bars: a darkened rounded track and a sky pill thumb ────────── */

static void draw_bar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset, int flags,
                     int pressed, int thick) {
	/* (x, y, w, h) is the proc's bar rectangle; the track follows sb_track() */
	int len = vert ? h : w, t0 = M.scroll_inset, tlen = MAX(1, len - 2 * M.scroll_inset - 1), pos, size;
	int across = vert ? w : h, a0 = (across - thick + 1) / 2;
	gui_scrollbar_thumb(tlen, total, MIN(visible, total), offset, &pos, &size);
	size = MAX(size, 1);
	int tx = vert ? x + a0 : x + t0 - 2, ty = vert ? y + t0 - 2 : y + a0;
	int tw = vert ? thick : tlen + 5, th = vert ? tlen + 5 : thick;
	sui_round_fill(b, tx, ty, tw, th, thick / 2.0f, SUI_TEAL_DEEP, 45);
	int kx = vert ? tx : x + t0 + pos, ky = vert ? y + t0 + pos : ty;
	int kw = vert ? thick : size + 1, kh = vert ? size + 1 : thick;
	if (flags & D_DISABLED)
		sui_round_fill(b, kx, ky, kw, kh, thick / 2.0f, SUI_GREY, 255);
	else {
		sui_round_fill(b, kx, ky, kw, kh, thick / 2.0f, SUI_SKY_D, 255);
		sui_round_sprite(b, sui_sprite(SUI_FILL_SKY), kx + 1, ky + 1, kw - 2, kh - 2, thick / 2.0f - 1, 255);
		if (pressed == GUI_SB_THUMB)
			sui_round_fill(b, kx, ky, kw, kh, thick / 2.0f, SUI_TEAL_DEEP, 70);
	}
}

static void s_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                        int flags, int pressed) {
	draw_bar(b, x, y, w, h, vert, total, visible, offset, flags, pressed, (vert ? w : h) - 2);
	if (flags & D_GOTFOCUS)
		sui_focus_ring(b, x, y, w, h, (vert ? w : h) / 2.0f);
}

/* bar inside a framed list's right edge */
static void inner_bar(BITMAP *b, DIALOG *d, int total, int visible, int offset) {
	draw_bar(b, d->x + d->w - M.scroll_w - 1, d->y, M.scroll_w, d->h, TRUE, total, visible, offset, d->flags,
	         GUI_SB_NONE, 8);
}

/* ── lists ────────────────────────────────────────────────────────────── */

static void list_frame(BITMAP *b, DIALOG *d) {
	sui_s_frame(b, 0, d->x, d->y, d->w, d->h);
	if (dis(d))
		field_disabled(b, d->x, d->y, d->w, d->h);
}

static void list_rows(BITMAP *b, DIALOG *d, const GUI_LIST *l, int tree) {
	const AAFont *f = F_CTL;
	int rw = d->w - 2 * M.list_pad - (l->bar ? M.scroll_w - 2 : 0);
	list_frame(b, d);
	CLIP c = clip_push(b, d->x + 2, d->y + 2, d->x + d->w - 3, d->y + d->h - 3);
	for (int i = 0; i < l->rows && l->offset + i < l->size; i++) {
		int idx = l->offset + i, x = d->x + M.list_pad, y = d->y + M.list_pad + i * M.row_h;
		int sel = l->sel ? l->sel[idx] : idx == l->current;
		const char *s;
		int indent = 0, item_dis = 0;
		if (tree) {
			GUI_ITEM *it = l->item(idx, NULL);
			s = it->text;
			item_dis = (it->flags & GUI_ITEM_DISABLED) != 0;
			indent = it->depth * M.tree_indent;
			if (it->flags & GUI_ITEM_PARENT) /* disclosure triangle in the click zone */
				sui_arrow(b, x + indent + M.tree_indent / 2.0f, y + M.row_h / 2.0f, 8,
				          (it->flags & GUI_ITEM_EXPANDED) ? 1 : 3, dis(d) ? SUI_GREY : SUI_ICON_DARK);
			indent += M.tree_indent;
		} else
			s = l->text(idx, NULL);
		int px = x + indent, pw = rw - indent;
		if (tree) /* trees highlight the label only */
			pw = MIN(pw, ui_aa_text_width(f, s) + 12);
		if (sel)
			select_pill(b, px, y + 1, pw, M.row_h - 2, dis(d));
		else if (idx == l->current && l->sel) /* the cursor in a multi-selection */
			sui_round_ring(b, px, y + 1, pw, M.row_h - 2, 6, 1.5f, SUI_SKY, 255);
		int ink = (dis(d) || item_dis) ? SUI_GREY : sel ? SUI_WHITE : SUI_TEXT_DARK;
		fit_text(b, f, s, px + 6, sui_text_y(f, y, M.row_h), pw - 10, ink, sel && !dis(d) ? SUI_SKY_D : -1);
	}
	clip_pop(b, c);
	if (l->bar)
		inner_bar(b, d, l->size, l->rows, l->offset);
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 5);
}

static void s_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, FALSE); }
static void s_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) { list_rows(b, d, l, TRUE); }

/* icon view on the cream panel: sky pill labels, a soft halo behind selected icons */
static void s_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	const AAFont *f = F_CTL;
	int cw = M.icon_cell_w, ch = M.icon_cell_h;
	int cols = MAX(1, (d->w - 2 * M.list_pad - M.scroll_w) / cw);
	int total_rows = (l->size + cols - 1) / cols;
	int gx = d->x + M.list_pad; /* left-aligned: the proc hit-tests cells from here */
	sui_s_content(b, d->x, d->y, d->w, d->h);
	CLIP c = clip_push(b, d->x + 1, d->y + 1, d->x + d->w - 2, d->y + d->h - 2);
	for (int r = 0; r < l->rows + 1; r++)
		for (int k = 0; k < cols; k++) {
			int i = (l->offset + r) * cols + k;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = gx + k * cw, y = d->y + M.list_pad + r * ch;
			int sel = l->sel ? l->sel[i] : i == l->current, faded = dis(d) || (it->flags & GUI_ITEM_DISABLED);
			int iy = y + 2;
			if (it->icon) {
				int ix = x + (cw - it->icon->w) / 2;
				if (sel)
					sui_round_fill(b, ix - 4, iy - 3, it->icon->w + 8, it->icon->h + 6, 8, SUI_SKY, 70);
				draw_icon_faded(b, it->icon, ix, iy, faded);
				iy += it->icon->h + 2;
			}
			int tw = MIN(ui_aa_text_width(f, it->text), cw - 12), tx = x + (cw - tw) / 2;
			if (sel)
				select_pill(b, tx - 5, iy, tw + 10, f->height + 1, dis(d));
			fit_text(b, f, it->text, tx, iy, cw - 12, faded ? SUI_GREY : sel ? SUI_WHITE : SUI_TEXT_DARK,
			         sel && !faded ? SUI_SKY_D : -1);
			if (i == l->current && (d->flags & D_GOTFOCUS))
				sui_round_ring(b, tx - 7, iy - 2, tw + 14, f->height + 5, 7, 1.5f, SUI_SKY, 255);
		}
	clip_pop(b, c);
	if (l->bar)
		inner_bar(b, d, total_rows, l->rows, l->offset);
}

static void s_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int bar = lines > rows ? M.scroll_w : 0;
	list_frame(b, d);
	CLIP c = clip_push(b, d->x + 3, d->y + 3, d->x + d->w - 4 - bar, d->y + d->h - 4);
	gui_wrap_text_ex(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w - bar, d->h, offset, text_color(d),
	              !(d->flags & D_SELECTED), TRUE, M.row_h);
	clip_pop(b, c);
	if (bar)
		inner_bar(b, d, lines, rows, offset);
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 5);
}

/* ── ranges ───────────────────────────────────────────────────────────── */

/* demo5's slider: a light-frame track with a gradient fill, plus a knob */
static void s_slider(BITMAP *b, DIALOG *d, int pos, int hh, int vert) {
	BITMAP *handle = d->dp;
	const int t = 14;
	int disabled = dis(d);
	float kx, ky, r = hh / 2.0f - 1;
	if (vert) {
		int tx = d->x + (d->w - t) / 2;
		ky = d->y + d->h - (hh + pos) + hh / 2.0f;
		kx = d->x + d->w / 2.0f;
		sui_s_frame(b, 0, tx, d->y, t, d->h);
		int fy = (int)ky, fh = d->y + d->h - 2 - fy;
		if (disabled)
			sui_round_fill(b, tx + 2, fy, t - 4, fh, 3, SUI_GREY, 255);
		else
			sui_round_sprite(b, sui_sprite(SUI_FILL_GREEN), tx + 2, fy, t - 4, fh, 3, 255);
	} else {
		int ty = d->y + (d->h - t) / 2;
		kx = d->x + pos + hh / 2.0f;
		ky = d->y + d->h / 2.0f;
		sui_s_frame(b, 0, d->x, ty, d->w, t);
		int fw = (int)kx - d->x - 2;
		if (disabled)
			sui_round_fill(b, d->x + 2, ty + 2, fw, t - 4, 3, SUI_GREY, 255);
		else
			sui_round_sprite(b, sui_sprite(SUI_FILL_GREEN), d->x + 2, ty + 2, fw, t - 4, 3, 255);
	}
	if (handle) {
		gui_draw_alpha(b, handle, (int)kx - handle->w / 2, (int)ky - handle->h / 2);
	} else
		sui_s_knob(b, kx, ky, MIN(r, (vert ? d->w : d->h) / 2.0f - 1), (d->flags & D_PRESSED) != 0, disabled);
	if (d->flags & D_GOTFOCUS) {
		float rr = MIN(r, (vert ? d->w : d->h) / 2.0f - 1);
		sui_round_ring(b, (int)(kx - rr - 3), (int)(ky - rr - 3), (int)(2 * rr + 6), (int)(2 * rr + 6), rr + 3, 2,
		               SUI_SKY, 230);
	}
}

/* the light frame with a green fill; indeterminate = an orange barber pole */
static void s_progress(BITMAP *b, DIALOG *d) {
	char buf[64];
	int ix = d->x + 2, iy = d->y + 2, iw = d->w - 4, ih = d->h - 4;
	sui_s_frame(b, 0, d->x, d->y, d->w, d->h);
	if (d->d2 < 0) {
		int phase = (gui_time_ms / 40) % 12;
		sui_round_sprite(b, sui_sprite(dis(d) ? SUI_FILL_SKY : SUI_FILL_ORANGE), ix, iy, iw, ih, 3, dis(d) ? 90 : 255);
		for (int y = iy; y < iy + ih; y++)
			for (int x = ix; x < ix + iw; x++)
				if (((x - y + phase + 1200) / 6) & 1) {
					float c = sui_round_cov(x, y, ix, iy, iw, ih, 3);
					if (c > 0)
						ui_blend_pixel(b, x, y, SUI_WHITE, (int)(c * 70));
				}
		return;
	}
	int range = MAX(1, d->d1), v = CLAMP(0, d->d2, range);
	int fill = iw * v / range;
	if (fill > 0) {
		if (dis(d))
			sui_round_fill(b, ix, iy, fill, ih, 3, SUI_GREY, 255);
		else
			sui_round_sprite(b, sui_sprite(SUI_FILL_GREEN), ix, iy, fill, ih, 3, 255);
	}
	const char *label = d->dp;
	if (!label) {
		snprintf(buf, sizeof(buf), "%d%%", 100 * v / range);
		label = buf;
	}
	const AAFont *f = F_SMALL;
	int tx = d->x + (d->w - ui_aa_text_width(f, label)) / 2, ty = sui_text_y(f, d->y, d->h);
	/* dark over the paper, white (with the green lip as shadow) over the fill */
	CLIP c = clip_push(b, ix + fill, d->y, d->x + d->w - 1, d->y + d->h - 1);
	ui_aa_text(b, f, label, tx, ty, text_color(d));
	clip_pop(b, c);
	c = clip_push(b, d->x, d->y, ix + fill - 1, d->y + d->h - 1);
	ui_aa_text_shadow(b, f, label, tx, ty, SUI_WHITE, dis(d) ? SUI_GREY_D : SUI_GREEN_D, 0, 1);
	clip_pop(b, c);
}

/* the kit's slanted tabs on top of the cream content panel */
static void s_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	int x, y, w, h, sel_i = -1;
	for (int i = 0; names && names[i]; i++) {
		if (!gui_tab_rect(d, i, &x, &y, &w, &h))
			break;
		if (i == d->d1) {
			sel_i = i;
			continue;
		}
		int off = (d->d2 >> i) & 1;
		sui_s_tab(b, x, y + 2, w, h - 2, 0, off || dis(d));
		ui_aa_text(b, F_CTL, names[i], x + (w - ui_aa_text_width(F_CTL, names[i])) / 2,
		           sui_text_y(F_CTL, y + 2, h - 2), (off || dis(d)) ? SUI_CREAM_D : SUI_WHITE);
	}
	sui_s_content(b, d->x, d->y + M.tab_h, d->w, d->h - M.tab_h);
	if (sel_i >= 0 && gui_tab_rect(d, sel_i, &x, &y, &w, &h)) {
		sui_s_tab(b, x, y, w, h + 1, 1, 0);
		int tw = ui_aa_text_width(F_CTL, names[sel_i]), tx = x + (w - tw) / 2, ty = sui_text_y(F_CTL, y, h);
		ui_aa_text(b, F_CTL, names[sel_i], tx, ty, text_color(d));
		if (d->flags & D_GOTFOCUS) {
			const AAGlyph *H = ui_aa_glyph(F_CTL, 'H');
			sui_round_fill(b, tx, ty + H->yoff + H->h + 3, tw, 2, 1, SUI_SKY, 255);
		}
	}
}

/* ── images, feedback ─────────────────────────────────────────────────── */

/* icon on the backdrop with a white shadowed label; selected = sky pill */
static void s_desktop_icon(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	const AAFont *f = F_CTL;
	int sel = d->flags & D_SELECTED, iy = d->y + 2;
	if (icon) {
		int ix = d->x + (d->w - icon->w) / 2;
		if (sel)
			sui_round_fill(b, ix - 5, iy - 2, icon->w + 10, icon->h + 4, 8, SUI_WHITE, 50);
		draw_icon_faded(b, icon, ix, iy, dis(d));
		iy += icon->h + 4;
	}
	if (d->dp2) {
		int tw = MIN(ui_aa_text_width(f, d->dp2), d->w - 10), tx = d->x + (d->w - tw) / 2;
		if (sel)
			select_pill(b, tx - 5, iy, tw + 10, f->height + 1, 0);
		fit_text(b, f, d->dp2, tx, iy, d->w - 10, dis(d) ? SUI_GREY : SUI_WHITE, sel ? SUI_SKY_D : SUI_BG_EDGE);
	}
	if (d->flags & D_GOTFOCUS)
		sui_focus_ring(b, d->x, d->y, d->w, d->h, 8);
}

/* the kit's dark frame (translucent black, black rim) with white text */
static void s_tooltip(BITMAP *b, DIALOG *d) {
	/* the frame is see-through by design: give it the backdrop's slate underneath */
	sui_shadow(b, d->x, d->y, d->w, d->h, 4, 2);
	sui_round_fill(b, d->x + 1, d->y + 1, d->w - 2, d->h - 2, 4, SUI_BG_CENTRE, 255);
	sui_s_frame(b, 1, d->x, d->y, d->w, d->h);
	if (d->dp)
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x + 1, d->y, d->w, d->h, 0, SUI_WHITE, TRUE, TRUE);
}

/* square kit buttons with a white glyph, like the pack's navigation buttons */
static void s_alert_icon(BITMAP *b, int kind, int x, int y) {
	int s = M.alert_icon, fh = s - SUI_S_LIP;
	int color = kind == GUI_ALERT_STOP ? SUI_C_RED : kind == GUI_ALERT_CAUTION ? SUI_C_ORANGE
	          : kind == GUI_ALERT_INFO ? SUI_C_GREEN : SUI_C_SKY;
	sui_s_button(b, color, 0, x, y, s, s);
	int cx = x + s / 2, cy = y + fh / 2;
	switch (kind) {
		case GUI_ALERT_STOP: sui_put_centred(b, SUI_I_CLOSE, cx, cy); break; /* kit icon */
		case GUI_ALERT_CAUTION:
		case GUI_ALERT_INFO: {
			const char *g = kind == GUI_ALERT_CAUTION ? "!" : "i";
			int ty = sui_text_y(&fredoka30, y, fh);
			ui_aa_text_shadow(b, &fredoka30, g, cx - ui_aa_text_width(&fredoka30, g) / 2, ty, SUI_WHITE,
			                  sui_lip_color(color), 0, 2);
			break;
		}
		default: sui_put_centred(b, SUI_S_I_ALARM, cx, cy); /* kit icon: the notification bell */
	}
}

/* cursors: white with a deep teal outline and a soft shadow */
static void s_cursor(BITMAP *b, int kind, int x, int y) {
	if (kind == GUI_CURSOR_BUSY) { /* the kit's settings gear on a sky disc */
		sui_disc(b, x + 0.5f, y + 1.5f, 11, SUI_BG_EDGE, 70);
		sui_disc(b, x + 0.5f, y + 0.5f, 11, SUI_TEAL_DEEP, 255);
		sui_disc(b, x + 0.5f, y + 0.5f, 9.5f, SUI_SKY, 255);
		sui_put_centred(b, SUI_S_I_SETTINGS, x + 1, y + 1);
	} else if (kind == GUI_CURSOR_IBEAM) {
		static const float seg[3][4] = {{0, -8, 0, 8}, {-3, -9, 3, -9}, {-3, 9, 3, 9}};
		for (int i = 0; i < 3; i++)
			sui_stroke(b, x + 0.5f + seg[i][0], y + 0.5f + seg[i][1], x + 0.5f + seg[i][2], y + 0.5f + seg[i][3], 2.2f,
			           SUI_TEAL_DEEP);
		for (int i = 0; i < 3; i++)
			sui_stroke(b, x + 0.5f + seg[i][0], y + 0.5f + seg[i][1], x + 0.5f + seg[i][2], y + 0.5f + seg[i][3], 0.9f,
			           SUI_WHITE);
	} else {
		static const float arrow[] = {0, 0, 0, 16, 4.2f, 12.3f, 7.2f, 18.6f, 10, 17.4f, 7.2f, 11.2f, 12.2f, 11.2f};
		float p[14];
		for (int i = 0; i < 14; i += 2) {
			p[i] = x + 1.5f + arrow[i] * 0.9f + 1;
			p[i + 1] = y + 1.5f + arrow[i + 1] * 0.9f + 2;
		}
		sui_poly(b, 7, p, SUI_BG_EDGE, 70); /* shadow */
		for (int i = 0; i < 14; i += 2) {
			p[i] -= 1;
			p[i + 1] -= 2;
		}
		sui_poly(b, 7, p, SUI_WHITE, 255);
		for (int i = 0; i < 7; i++) {
			int j = (i + 1) % 7;
			sui_stroke(b, p[2 * i], p[2 * i + 1], p[2 * j], p[2 * j + 1], 0.75f, SUI_TEAL_DEEP);
		}
	}
}

GUI_THEME gui_theme_simpleui = {
	.name = "simpleui",
	.title = "Simple UI",
	.load = sui_load,
	.unload = sui_unload,
	.clear = s_clear,
	.desktop = s_desktop,
	.box = s_box,
	.shadow_box = s_shadow_box,
	.panel = s_panel,
	.groupbox = s_groupbox,
	.separator = s_separator,
	.window = s_window,
	.window_part = s_window_part,
	.dialog_frame = s_dialog_frame,
	.statusbar = s_statusbar,
	.menu_bar = s_menu_bar,
	.menu_popup = s_menu_popup,
	.menu_item = s_menu_item,
	.button = s_button,
	.toggle = s_toggle,
	.icon = s_icon,
	.icon_button = s_icon_button,
	.bevel_button = s_bevel_button,
	.switch_ = s_switch,
	.check = s_check,
	.radio = s_radio,
	.popup = s_popup,
	.stepper = s_stepper,
	.text = s_text,
	.edit = s_edit,
	.textbox = s_textbox,
	.list = s_list,
	.icon_list = s_icon_list,
	.tree = s_tree,
	.slider = s_slider,
	.scrollbar = s_scrollbar,
	.progress = s_progress,
	.tabs = s_tabs,
	.desktop_icon = s_desktop_icon,
	.tooltip = s_tooltip,
	.alert_icon = s_alert_icon,
	.cursor = s_cursor,
};
