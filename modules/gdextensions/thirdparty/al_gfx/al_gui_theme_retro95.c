/*
 * al_gui_theme_retro95.c - the "retro95" theme: the RetroWindowsGUI kit
 * (assets/retro95/, a Windows 95 look-alike) drawn with ui_retro95.h.
 *
 * The kit is pixel art shown at 2x: its sprites are pre-scaled x2 in
 * retro95_assets.h, so one kit pixel is 2x2 output pixels and every bevel
 * line is 2 px thick. Text is the kit's "M 8pt" font rendered smoothly
 * (retro95_font_m8_*.h): 12 px for labels and push buttons (the scene's
 * 16 px button text needs its 41 px buttons), 14 px for GUI_FONT_TITLE,
 * 17 px for window titles and 10 px for group box captions, as in the
 * kit's example scene (demos/demo7.c).
 *
 * Drawn from the kit's own sprites:
 *   window frame + title band  Window_Header[_Inactive][_Resizable]
 *   dialog / popup frame       Window_Base
 *   title and arrow buttons    Windows_Button[_Pressed] + Windows_Icons
 *   push buttons               Windows_Button, _Pressed, _Focus (default
 *                              ring), _Inactive, dotted focus as in
 *                              Windows_Button_Focus_Outlined
 *   edit, list, combo field    Windows_Toggle_Active (white sunken field)
 *   disabled field             Windows_Toggle_Inactive
 *   check box                  Toggle_Active + the tick of Toggle_Selected
 *   radio                      Windows_Ratio[_Selected|_Inactive]
 *   group box, box             Windows_Inner_Frame (etched)
 *   sunken panel, status cells Windows_Inner_Frame_Inverted
 *   slider                     Windows_Slider_Background + _Handle
 *   scroll bar                 SideBar_Underside track, button thumb, icons
 *   progress                   Toggle_Active + Windows_Progress_Fill
 *   separators                 Windows_Divider_Line
 *   size grip                  the grip of Window_Header_Resizable
 *
 * Built in the kit's style where it has no sprite (each hook says how):
 * menus, list selection, tabs, combo box, tree, icon list, spinner, switch,
 * tooltip, desktop, status bar, alert icons and cursors. They reuse the
 * sprites above as bevels, the kit's palette (magnesium face, navy
 * selection, 64/128 grey shadows) and its 2x2-pixel dither and focus dots.
 *
 * Windows 95 had no hover feedback, so D_GOTMOUSE draws nothing extra.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_retro95.h"

#define M (gui_theme_retro95.m)

/* ── palette (the kit's sprite colours) ───────────────────────────────── */

#define C_FACE    R95_MAGNESIUM            /* every sprite's face */
#define C_WHITE   R95_WHITE
#define C_BLACK   R95_BLACK
#define C_GRAY    makecol(128, 128, 128)   /* Inner_Frame / Ratio outer shadow */
#define C_DARK    makecol(64, 64, 64)      /* inner shadow of the bevel sprites */
#define C_NAVY    R95_NAVY                 /* title band, used for selections */
#define C_INK     R95_BTN_TEXT             /* push button text */
#define C_OFF     R95_DISABLED             /* disabled text */
#define C_DESKTOP makecol(0, 128, 128)     /* Windows 95's default desktop teal */
#define C_TIP     makecol(255, 255, 225)   /* Windows 95 tooltip yellow */

/* fonts */
#define F_CTL   R95_FONT_LABEL    /* 12 px: labels, lists, menus */
#define F_SMALL R95_FONT_CAPTION  /* 10 px: group box captions */
#define F_BTN   R95_FONT_FIELD    /* 14 px: d_label titles (GUI_FONT_TITLE) */
#define F_TITLE R95_FONT_TITLE    /* 17 px: window titles */

/* geometry of the 2x kit */
#define BAND    36   /* title band height (the kit's scene uses 46; 36 = 18 px Win95 bar x2) */
#define TBTN    30   /* title button size (kit) */
#define INFO_H  26   /* window info line */
#define CHECK   22   /* check box size (the kit's 27 px box does not fit 26 px rows) */
#define RADIO   26   /* Windows_Ratio at 2x */
#define HANDLE_H 42  /* Windows_Slider_Handle at 2x */

/* ── extra sprites (beyond ui_retro95.h's r95 set) ────────────────────── */

static struct {
	int ready;
	BITMAP *base, *focus, *radio_off, *field_off;
	BITMAP *icon[7], *icon_left, *icon_right;   /* Windows_Icons cells; left/right transposed */
	BITMAP *handle_v, *groove_v, *divider_v;    /* transposed for vertical widgets */
	BITMAP *tick, *dot;                         /* masks cut from Toggle_Selected / Ratio_Selected */
	BITMAP *alert[5];
} k;

static BITMAP *transpose(BITMAP *src) {
	BITMAP *t = create_bitmap_ex(32, src->h, src->w);
	for (int y = 0; y < src->h; y++)
		for (int x = 0; x < src->w; x++)
			putpixel(t, y, x, getpixel(src, x, y));
	return t;
}

/* The dark pixels of a sprite region as an opaque-black mask (for tinting). */
static BITMAP *cut_mask(BITMAP *src, int sx, int sy, int w, int h) {
	BITMAP *m = create_bitmap_ex(32, w, h);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			int p = getpixel(src, sx + x, sy + y);
			putpixel(m, x, y, (geta32(p) > 128 && getr32(p) < 100) ? makeacol32(0, 0, 0, 255) : makeacol32(0, 0, 0, 0));
		}
	return m;
}

/* ── alert icons: Windows 95 message box icons as 32x32 pixel art at 2x ── */

static void bubble(BITMAP *b, int shadow, int ink, int paper) {
	int tail_o[6] = {7, 17, 4, 29, 16, 21}, tail_i[6] = {9, 19, 6, 26, 14, 21};
	ellipsefill(b, 17, 14, 14, 11, shadow);
	ellipsefill(b, 15, 12, 14, 11, ink);
	polygon(b, 3, tail_o, ink);
	ellipsefill(b, 15, 12, 13, 10, paper);
	polygon(b, 3, tail_i, paper);
}

static BITMAP *make_alert_icon(int kind) {
	BITMAP *s = create_bitmap_ex(32, 32, 32), *big = create_bitmap_ex(32, 64, 64);
	int none = makeacol32(0, 0, 0, 0), shadow = makeacol32(0, 0, 0, 90), ink = makeacol32(0, 0, 0, 255);
	int white = makeacol32(255, 255, 255, 255), blue = makeacol32(0, 0, 255, 255);
	clear_to_color(s, none);
	switch (kind) {
		case GUI_ALERT_STOP: /* Win95 "critical": red disc with a white cross */
			circlefill(s, 17, 17, 13, shadow);
			circlefill(s, 15, 15, 14, ink);
			circlefill(s, 15, 15, 13, makeacol32(255, 0, 0, 255));
			for (int t = -1; t <= 1; t++) {
				line(s, 10 + t, 10, 20 + t, 20, white);
				line(s, 20 + t, 10, 10 + t, 20, white);
			}
			break;
		case GUI_ALERT_CAUTION: { /* Win95 "exclamation": yellow triangle */
			int sh[6] = {17, 4, 31, 30, 3, 30}, o[6] = {15, 1, 30, 28, 0, 28}, i[6] = {15, 4, 27, 27, 3, 27};
			polygon(s, 3, sh, shadow);
			polygon(s, 3, o, ink);
			polygon(s, 3, i, makeacol32(255, 255, 0, 255));
			rectfill(s, 14, 10, 16, 20, ink);
			rectfill(s, 14, 23, 16, 25, ink);
			break;
		}
		case GUI_ALERT_INFO: /* Win95 "information": speech balloon with an i */
			bubble(s, shadow, ink, white);
			rectfill(s, 14, 5, 16, 7, blue);
			rectfill(s, 14, 10, 16, 17, blue);
			hline(s, 12, 10, 13, blue);
			hline(s, 12, 18, 18, blue);
			break;
		default: { /* GUI_ALERT_NOTE: Win95 "question": balloon with a ? */
			static const char *q[] = {" #### ", "##  ##", "##  ##", "   ## ", "  ##  ", "  ##  ", "      ", "  ##  ", "  ##  "};
			bubble(s, shadow, ink, white);
			for (int y = 0; y < 9; y++)
				for (int x = 0; x < 6; x++)
					if (q[y][x] == '#')
						putpixel(s, 13 + x, 6 + y, blue);
			break;
		}
	}
	stretch_blit(s, big, 0, 0, 32, 32, 0, 0, 64, 64);
	destroy_bitmap(s);
	return big;
}

/* ── load / unload ────────────────────────────────────────────────────── */

static void load_sprites(void) {
	if (k.ready)
		return;
	r95_init();
	k.base = ui_image_load(&r95s_base);
	k.focus = ui_image_load(&r95s_button_focus);
	k.radio_off = ui_image_load(&r95s_ratio_inactive);
	k.field_off = ui_image_load(&r95s_toggle_inactive);
	for (int i = 0; i < 7; i++)
		k.icon[i] = create_sub_bitmap(r95.icons, i * 32, 0, 32, 32);
	k.icon_left = transpose(k.icon[R95_ICON_UP]);
	k.icon_right = transpose(k.icon[R95_ICON_DOWN]);
	k.handle_v = transpose(r95.slider_handle);
	k.groove_v = transpose(r95.slider_bg);
	k.divider_v = transpose(r95.divider);
	k.tick = cut_mask(r95.toggle_selected, 10, 12, 16, 10);
	k.dot = cut_mask(r95.radio_selected, 8, 8, 10, 10);
	for (int i = GUI_ALERT_NOTE; i <= GUI_ALERT_INFO; i++)
		k.alert[i] = make_alert_icon(i);
	k.ready = 1;
}

static void retro95_unload(GUI_THEME *t) {
	(void)t;
	if (!k.ready)
		return;
	for (int i = 0; i < 7; i++)
		destroy_bitmap(k.icon[i]); /* sub-bitmaps before their parent */
	BITMAP *own[] = {k.base, k.focus, k.radio_off, k.field_off, k.icon_left, k.icon_right, k.handle_v,
	                 k.groove_v, k.divider_v, k.tick, k.dot};
	for (size_t i = 0; i < sizeof(own) / sizeof(own[0]); i++)
		destroy_bitmap(own[i]);
	for (int i = 0; i < 5; i++)
		if (k.alert[i])
			destroy_bitmap(k.alert[i]);
	memset(&k, 0, sizeof(k));
	r95_exit();
}

static void retro95_load(GUI_THEME *t) {
	load_sprites();
	const AAFont *roles[GUI_FONT_COUNT] = {F_CTL, F_CTL, F_BTN, F_SMALL, F_CTL};
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = NULL;
		t->fonts[i].aa = roles[i];
		t->fonts[i].y_offset = 0;
	}
	t->c.fg = C_BLACK;
	t->c.bg = C_FACE;
	t->c.mg = C_GRAY;
	t->c.text = C_BLACK;
	t->c.text_disabled = C_OFF;
	t->c.face = C_FACE;
	t->c.light = C_WHITE;
	t->c.shadow = C_DARK;
	t->c.dark = C_BLACK;
	t->c.field = C_WHITE;
	t->c.field_text = C_BLACK;
	t->c.select = C_NAVY;
	t->c.select_text = C_WHITE;
	t->c.desktop = C_DESKTOP;
	t->c.window = C_FACE;
	t->c.title = C_NAVY;
	t->c.title_text = C_WHITE;
	t->c.accent = makecol(0, 0, 153); /* Windows_Progress_Fill */

	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = 2;
	/* menus: flat bar over a divider; popups in a Window_Base frame (4 px
	 * bevel + 2 px air), a 28 px check gutter on the left */
	m->menu_bar_h = 28;
	m->menu_item_h = 28;
	m->menu_sep_h = 12;
	m->menu_bar_pad = 20;
	m->menu_pad = 48;
	m->menu_child_w = 24;
	m->menu_frame = 6;
	m->menu_frame_extra = 0;
	m->menu_bar_x0 = 4;
	m->menu_drop_dx = 0;
	m->menu_drop_dy = 0;
	m->menu_sub_dx = 6;
	m->menu_sub_dy = -6;
	/* buttons and choices */
	m->button_h = 28;
	m->button_pad = 16;
	m->check_h = 26;
	m->edit_h = 28;
	m->edit_pad = 8;
	m->textbox_pad = 6;
	/* lists: 20 px rows; the kit's 30 px scroll bar inside the field's 2 px edge */
	m->row_h = 20;
	m->list_pad = 2;
	m->scroll_w = 32;
	m->scroll_arrow = 30;
	m->scroll_min_thumb = 16;
	m->scroll_inset = 0;
	m->icon_cell_w = 58;
	m->icon_cell_h = 62;
	m->tree_indent = 22;
	/* ranges */
	m->slider_handle = 22;
	m->slider_h = 36;
	m->progress_h = 22;
	m->stepper_w = 20;
	m->popup_h = 28;
	/* windows: 6 px frame above a 36 px band; 4 px bevel at the bottom */
	m->title_h = 6 + BAND;
	m->frame = 6;
	m->statusbar_h = 26;
	m->tab_h = 30;
	m->tab_pad = 10;
	m->tab_overlap = 0;
	m->groupbox_top = 20;
	/* alerts: Windows 95 message box, 32 px icon at 2x */
	m->alert_style = GUI_ALERT_STYLE_ICON;
	m->alert_button_order = 1; /* Windows message box: default button first */
	m->alert_pad = 16;
	m->alert_icon = 64;
	m->alert_button_w = 112;
	m->alert_button_h = 32;
	m->spacing = 6;
	m->margin = 6;
}

/* ── small helpers ────────────────────────────────────────────────────── */

typedef struct { int x1, y1, x2, y2; } CLIP;

static CLIP clip_push(BITMAP *b, int x1, int y1, int x2, int y2) {
	CLIP c;
	get_clip_rect(b, &c.x1, &c.y1, &c.x2, &c.y2);
	add_clip_rect(b, x1, y1, x2, y2);
	return c;
}
static void clip_pop(BITMAP *b, CLIP c) { set_clip_rect(b, c.x1, c.y1, c.x2, c.y2); }

/* '&' shortcut markers: copies s without them, returns the underlined index. */
static int amp_strip(const char *s, char *out, int size) {
	int accel = -1, n = 0;
	for (; *s && n < size - 1; s++) {
		if (*s == '&') {
			if (s[1] == '&') {
				out[n++] = '&';
				s++;
			} else if (s[1])
				accel = n;
			continue;
		}
		out[n++] = *s;
	}
	out[n] = 0;
	return accel;
}

static int caph(const AAFont *f) { return r95_cap_height(f); }
/* cap top that centres the capitals in y..y+h-1 */
static int capy(const AAFont *f, int y, int h) { return y + (h - caph(f)) / 2; }

static int tw(const AAFont *f, const char *s) {
	char buf[256];
	amp_strip(s, buf, sizeof(buf));
	return ui_aa_text_width(f, buf);
}

/* Text with '&' underlines, capitals from cap_y down (the kit's r95_text). */
static void tx(BITMAP *b, const AAFont *f, const char *s, int x, int cap_y, int color) {
	char buf[256];
	int a = amp_strip(s, buf, sizeof(buf));
	r95_text_accel(b, f, buf, a, x, cap_y, color);
}

/* Raw text shortened with "..." to fit w. Returns the drawn width. */
static int tx_fit(BITMAP *b, const AAFont *f, const char *s, int x, int cap_y, int w, int color) {
	char buf[256];
	snprintf(buf, sizeof(buf), "%s", s);
	if (ui_aa_text_width(f, buf) > w) {
		int len = (int)strlen(buf);
		while (len > 0) {
			buf[--len] = 0;
			char tmp[260];
			snprintf(tmp, sizeof(tmp), "%s...", buf);
			if (ui_aa_text_width(f, tmp) <= w) {
				snprintf(buf, sizeof(buf), "%s", tmp);
				break;
			}
		}
		if (len == 0)
			return 0;
	}
	r95_text(b, f, buf, x, cap_y, color);
	return ui_aa_text_width(f, buf);
}

/* Bevels: the kit's sprites nine-sliced (all bevels are 4 px at 2x). */
static void raised(BITMAP *b, int x, int y, int w, int h) { ui_nine_slice(b, r95.button, x, y, w, h, 4, 4, 4, 4); }
static void sunken_btn(BITMAP *b, int x, int y, int w, int h) {
	ui_nine_slice(b, r95.button_pressed, x, y, w, h, 4, 4, 4, 4);
}
static void field(BITMAP *b, int x, int y, int w, int h, int enabled) {
	ui_nine_slice(b, enabled ? r95.field : k.field_off, x, y, w, h, 4, 4, 4, 4);
}
static void base_frame(BITMAP *b, int x, int y, int w, int h) { ui_nine_slice(b, k.base, x, y, w, h, 6, 6, 6, 6); }
static void sunken_panel(BITMAP *b, int x, int y, int w, int h) {
	ui_nine_slice(b, r95.inner_frame_inv, x, y, w, h, 4, 4, 4, 4);
}

/* The dotted focus ring of Windows_Button_Focus_Outlined: 2x2 dots 4 px apart. */
static void focus_dots(BITMAP *b, int x1, int y1, int x2, int y2, int color) {
	for (int x = x1; x <= x2 - 1; x += 4) {
		rectfill(b, x, y1, x + 1, y1 + 1, color);
		rectfill(b, x, y2 - 1, x + 1, y2, color);
	}
	for (int y = y1 + 4; y <= y2 - 5; y += 4) {
		rectfill(b, x1, y, x1 + 1, y + 1, color);
		rectfill(b, x2 - 1, y, x2, y + 1, color);
	}
}

/* The kit's 2x2-block checkerboard (Windows_SideBar_Underside) in any colours. */
static void checker2(BITMAP *b, int x1, int y1, int x2, int y2, int c1, int c2) {
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++)
			putpixel(b, x, y, (((x >> 1) + (y >> 1)) & 1) ? c2 : c1);
}

/* 2x2 dotted lines in grey (tree connectors). */
static void dot_vline(BITMAP *b, int x, int y1, int y2, int color) {
	for (int y = y1; y <= y2; y++)
		if (!((y >> 1) & 1))
			hline(b, x, y, x + 1, color);
}
static void dot_hline(BITMAP *b, int x1, int x2, int y, int color) {
	for (int x = x1; x <= x2; x++)
		if (!((x >> 1) & 1))
			vline(b, x, y, y + 1, color);
}

/* An icon in Windows 95's disabled look: white emboss under a grey copy. */
static void draw_embossed(BITMAP *b, BITMAP *spr, int x, int y) {
	gui_draw_tinted(b, spr, x + 2, y + 2, C_WHITE);
	gui_draw_tinted(b, spr, x, y, C_GRAY);
}

/* A selected icon: covered with a 2x2 navy dither, as Windows 95 does. */
static void draw_selected_icon(BITMAP *b, BITMAP *spr, int x, int y) {
	gui_draw_alpha(b, spr, x, y);
	for (int j = 0; j < spr->h; j++)
		for (int i = 0; i < spr->w; i++) {
			int p = getpixel(spr, i, j);
			int a = bitmap_color_depth(spr) == 32 ? geta32(p) : (p != bitmap_mask_color(spr)) * 255;
			if (a > 128 && !((((x + i) >> 1) + ((y + j) >> 1)) & 1))
				putpixel(b, x + i, y + j, C_NAVY);
		}
}

/* A 2x-pixel triangle, 3 kit pixels tall (spinner arrows). dir 0 up, 1 down. */
static void arrow2x(BITMAP *b, int cx, int cy, int dir, int color) {
	for (int r = 0; r < 3; r++) {
		int half = r * 2 + 1, y = dir ? cy + 2 - 2 * r : cy - 4 + 2 * r;
		rectfill(b, cx - half, y, cx + half - 1, y + 1, color);
	}
}

/* Raised (or pressed) button with a kit icon centred in it. */
static void icon_button(BITMAP *b, int x, int y, int w, int h, BITMAP *icon, int pressed, int disabled) {
	if (pressed)
		sunken_btn(b, x, y, w, h);
	else
		raised(b, x, y, w, h);
	int ix = x + (w - icon->w) / 2 + (pressed ? 2 : 0), iy = y + (h - icon->h) / 2 + (pressed ? 2 : 0);
	CLIP c = clip_push(b, x + 2, y + 2, x + w - 3, y + h - 3);
	if (disabled)
		draw_embossed(b, icon, ix, iy);
	else
		ui_draw(b, icon, ix, iy);
	clip_pop(b, c);
}

static int disabled(const DIALOG *d) { return (d->flags & D_DISABLED) != 0; }
static int label_ink(const DIALOG *d) { return disabled(d) ? C_OFF : C_BLACK; }

/* ── surfaces ─────────────────────────────────────────────────────────── */

/* d_clear_proc: the dialog face colour every kit widget sits on. */
static void r_clear(BITMAP *b, DIALOG *d) {
	(void)d;
	clear_to_color(b, C_FACE);
}

/* Desktop: Windows 95 teal; images tiled or centred like its wallpapers. */
static void r_desktop(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	rectfill(b, d->x, d->y, x2, y2, C_DESKTOP);
	if (!img || img->w <= 0 || img->h <= 0)
		return;
	CLIP c = clip_push(b, d->x, d->y, x2, y2);
	if (d->d1 == GUI_DESKTOP_PATTERN || d->d1 == GUI_DESKTOP_TILE) {
		for (int y = d->y; y <= y2; y += img->h)
			for (int x = d->x; x <= x2; x += img->w)
				gui_draw_alpha(b, img, x, y);
	} else if (d->d1 == GUI_DESKTOP_PICTURE)
		gui_draw_alpha(b, img, d->x + (d->w - img->w) / 2, d->y + (d->h - img->h) / 2);
	clip_pop(b, c);
}

/* d_box_proc: a face-coloured area in the etched Windows_Inner_Frame. */
static void r_box(BITMAP *b, DIALOG *d) {
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, C_FACE);
	ui_nine_slice(b, r95.inner_frame, d->x, d->y, d->w, d->h, 4, 4, 4, 4);
}

/* d_shadow_box_proc: the raised Window_Base frame (dialogs, alerts). */
static void r_shadow_box(BITMAP *b, DIALOG *d) { base_frame(b, d->x, d->y, d->w, d->h); }

static void r_panel(BITMAP *b, DIALOG *d) {
	switch (d->d1) {
		case GUI_PANEL_RAISED: base_frame(b, d->x, d->y, d->w, d->h); break;
		case GUI_PANEL_INSET: /* sunken well: Windows_Toggle_Inactive */
			field(b, d->x, d->y, d->w, d->h, FALSE);
			break;
		case GUI_PANEL_INVERTED: /* the kit's inverted inner frame (its popup text panel) */
			sunken_panel(b, d->x, d->y, d->w, d->h);
			break;
		default: rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, C_FACE);
	}
}

/* Group box: r95_groupbox (etched frame, 10 px caption over a face mask),
 * the frame 6 px down so the caption fits inside the object. */
static void r_groupbox(BITMAP *b, DIALOG *d) {
	int top = d->y + 6;
	ui_nine_slice(b, r95.inner_frame, d->x, top, d->w, d->h - 6, 4, 4, 4, 4);
	if (d->dp && ugetc(d->dp)) {
		const AAFont *f = F_SMALL;
		int x = d->x + 17, w = MIN(tw(f, d->dp), d->w - 26);
		rectfill(b, x - 4, top, x + w + 3, top + 3, C_FACE);
		CLIP c = clip_push(b, x, d->y, x + w - 1, d->y + d->h - 1);
		tx(b, f, d->dp, x, top - 4, label_ink(d));
		clip_pop(b, c);
	}
}

/* Windows_Divider_Line, tiled (vertical: transposed). */
static void r_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h)
		ui_tile(b, r95.divider, d->x, d->y + (d->h - 4) / 2, d->w, 4);
	else
		ui_tile(b, k.divider_v, d->x + (d->w - 4) / 2, d->y, 4, d->h);
}

/* ── windows ──────────────────────────────────────────────────────────── */

static int is_frame(const DIALOG *d) { return d->proc == d_dialog_frame_proc; }
static int has_title(const DIALOG *d) { return !is_frame(d) || (d->dp && ugetc(d->dp)); }
/* the band shrinks only for collapsed windows (h = title_h + 1) */
static int band_h(const DIALOG *d) { return has_title(d) ? MAX(8, MIN(BAND, d->h - 10)) : 0; }
static int tbtn(const DIALOG *d) { return MIN(TBTN, band_h(d) - 6); }

/* title buttons right to left: close, zoom/maximize, collapse/minimize, help */
static int title_slot(int flags, int part) {
	static const int groups[4] = {GUI_WIN_CLOSE, GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE, GUI_WIN_COLLAPSE | GUI_WIN_MINIMIZE,
	                              GUI_WIN_HELP};
	int need, g;
	switch (part) {
		case GUI_PART_CLOSE: need = GUI_WIN_CLOSE, g = 0; break;
		case GUI_PART_ZOOM: need = GUI_WIN_ZOOM, g = 1; break;
		case GUI_PART_MAXIMIZE: need = GUI_WIN_MAXIMIZE, g = 1; break;
		case GUI_PART_COLLAPSE: need = GUI_WIN_COLLAPSE, g = 2; break;
		case GUI_PART_MINIMIZE: need = GUI_WIN_MINIMIZE, g = 2; break;
		case GUI_PART_HELP: need = GUI_WIN_HELP, g = 3; break;
		default: return -1;
	}
	if (!(flags & need))
		return -1;
	int slot = 0;
	for (int i = 0; i < g; i++)
		if (flags & groups[i])
			slot++;
	return slot;
}

static int r_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	int flags = is_frame(d) ? 0 : d->d1, band = band_h(d);
	int top = 6 + band, info = (!is_frame(d) && d->dp2) ? INFO_H : 0;
	int bars = (flags & GUI_WIN_SCROLLS) ? M.scroll_w : 0;
	switch (part) {
		case GUI_PART_CLIENT:
			*x = d->x + 6;
			*y = d->y + top + info;
			*w = d->w - 12 - bars;
			*h = d->h - top - info - 4 - bars;
			return *h > 0 && *w > 0;
		case GUI_PART_TITLE:
			if (!band)
				return 0;
			*x = d->x;
			*y = d->y;
			*w = d->w;
			*h = top;
			return 1;
		case GUI_PART_GROW:
			if (!(flags & GUI_WIN_GROW))
				return 0;
			*x = d->x + d->w - 22; /* the grip of Window_Header_Resizable */
			*y = d->y + d->h - 22;
			*w = *h = 18;
			return 1;
		case GUI_PART_INFO:
			if (!info)
				return 0;
			*x = d->x + 6;
			*y = d->y + top;
			*w = d->w - 12;
			*h = INFO_H;
			return 1;
		default: {
			int slot = title_slot(flags, part), bs = tbtn(d);
			if (slot < 0 || !band)
				return 0;
			*w = *h = bs;
			*x = d->x + d->w - 11 - bs - slot * (bs + 3); /* r95_window: 3 px apart */
			*y = d->y + 6 + (band - bs) / 2;
			return 1;
		}
	}
}

/* Window_Header nine-sliced (its 44 px band trimmed to `band` by painting
 * the face back), or Window_Base plus a band for short frames. */
static void window_frame(BITMAP *b, int x, int y, int w, int h, int band, int active, int grow) {
	int band_c = active ? C_NAVY : R95_INACTIVE;
	if (band > 0 && h >= 82 && w >= 64) {
		ui_nine_slice(b, r95.header[grow != 0][active != 0], x, y, w, h, 32, 50, 32, 32);
		if (band < 44)
			rectfill(b, x + 6, y + 6 + band, x + w - 7, y + 49, C_FACE);
		else if (band > 44)
			rectfill(b, x + 6, y + 50, x + w - 7, y + 5 + band, band_c);
	} else {
		base_frame(b, x, y, w, h);
		if (band > 0)
			rectfill(b, x + 6, y + 6, x + w - 7, y + 5 + band, band_c);
		if (grow && h >= 26 && w >= 26)
			ui_draw_part(b, r95.header[1][1], 74, 74, 18, 18, x + w - 22, y + h - 22);
	}
}

static void title_text(BITMAP *b, const DIALOG *d, int right) {
	if (!d->dp || !ugetc(d->dp))
		return;
	int band = band_h(d);
	const AAFont *f = band >= 30 ? F_TITLE : F_CTL;
	char buf[256];
	amp_strip(d->dp, buf, sizeof(buf));
	tx_fit(b, f, buf, d->x + 20, capy(f, d->y + 6, band), right - (d->x + 20), C_WHITE);
}

static void r_window(BITMAP *b, DIALOG *d, int pressed) {
	int active = !(d->flags & D_INACTIVE), flags = d->d1, x, y, w, h;
	int band = band_h(d);
	window_frame(b, d->x, d->y, d->w, d->h, band, active, (flags & GUI_WIN_GROW) != 0);

	static const int parts[] = {GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_MAXIMIZE, GUI_PART_COLLAPSE,
	                            GUI_PART_MINIMIZE, GUI_PART_HELP};
	int left = d->x + d->w - 6;
	for (int i = 0; i < 6; i++) {
		if (!r_window_part(d, parts[i], &x, &y, &w, &h))
			continue;
		BITMAP *icon;
		switch (parts[i]) {
			case GUI_PART_CLOSE: icon = k.icon[R95_ICON_CLOSE]; break;
			case GUI_PART_ZOOM:
			case GUI_PART_MAXIMIZE: icon = k.icon[R95_ICON_MAXIMIZE]; break;
			case GUI_PART_MINIMIZE: icon = k.icon[R95_ICON_MINIMIZE]; break;
			/* window shade: the kit's up arrow rolls up, down unrolls */
			case GUI_PART_COLLAPSE: icon = k.icon[d->d2 > 0 ? R95_ICON_DOWN : R95_ICON_UP]; break;
			default: icon = k.icon[R95_ICON_HELP];
		}
		icon_button(b, x, y, w, h, icon, pressed == parts[i], FALSE);
		left = MIN(left, x);
	}
	title_text(b, d, left - 6);
	if (d->d2 > 0)
		return; /* collapsed */

	if (r_window_part(d, GUI_PART_INFO, &x, &y, &w, &h)) {
		/* info line: label over an etched divider */
		tx_fit(b, F_CTL, d->dp2, x + 8, capy(F_CTL, y, h - 4), w - 16, C_BLACK);
		ui_tile(b, r95.divider, x, y + h - 4, w, 4);
	}
	if ((flags & GUI_WIN_SCROLLS) && r_window_part(d, GUI_PART_CLIENT, &x, &y, &w, &h)) {
		/* document window: empty kit scroll bars along the client edges */
		int s = M.scroll_w;
		gui_theme_retro95.scrollbar(b, x + w, y, s, h, TRUE, 0, 0, 0, D_DISABLED, GUI_SB_NONE);
		gui_theme_retro95.scrollbar(b, x, y + h, w, s, FALSE, 0, 0, 0, D_DISABLED, GUI_SB_NONE);
		rectfill(b, x + w, y + h, x + w + s - 1, y + h + s - 1, C_FACE);
	}
}

/* Modal frame: Window_Base, with an active title band when it has a title. */
static void r_dialog_frame(BITMAP *b, DIALOG *d) {
	window_frame(b, d->x, d->y, d->w, d->h, band_h(d), 1, 0);
	title_text(b, d, d->x + d->w - 12);
}

/* Status bar: Windows 95 cells (the kit's Inner_Frame_Inverted) - the first
 * one stretches, the others sit at the right - and the size grip of
 * Window_Header_Resizable in the corner. */
static void r_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *fields[8];
	int n = 0, y = d->y + 2, h = d->h - 2;
	rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, C_FACE);
	if (d->dp) {
		snprintf(buf, sizeof(buf), "%s", (const char *)d->dp);
		for (char *s = buf; s && n < 8;) {
			fields[n++] = s;
			s = strchr(s, '\t');
			if (s)
				*s++ = 0;
		}
	}
	int right = d->x + d->w - 18;
	for (int i = n - 1; i >= 0; i--) {
		int fx = i == 0 ? d->x : right - (ui_aa_text_width(F_CTL, fields[i]) + 20);
		int fw = right - fx;
		if (fw < 12)
			break;
		sunken_panel(b, fx, y, fw, h);
		CLIP c = clip_push(b, fx + 4, y + 4, fx + fw - 3, y + h - 3);
		r95_text(b, F_CTL, fields[i], fx + 8, capy(F_CTL, y + 1, h - 1), label_ink(d));
		clip_pop(b, c);
		right = fx - 4;
	}
	ui_draw_part(b, r95.header[1][1], 74, 74, 16, 18, d->x + d->w - 16, d->y + d->h - 18);
}

/* ── menus: built from the kit's frames, palette and icons ────────────── */

/* Menu bar: flat face over the kit's etched divider. */
static void r_menu_bar(BITMAP *b, int x, int y, int w, int h) {
	rectfill(b, x, y, x + w - 1, y + h - 5, C_FACE);
	ui_tile(b, r95.divider, x, y + h - 4, w, 4);
}

/* Popup: the raised Window_Base frame. */
static void r_menu_popup(BITMAP *b, int x, int y, int w, int h) { base_frame(b, x, y, w, h); }

static void r_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel) {
	const AAFont *f = F_CTL;
	int dis = (m->flags & D_DISABLED) != 0;
	char buf[256], *tab;
	if (!ugetc(m->text)) { /* separator: Windows_Divider_Line */
		rectfill(b, x, y, x + w - 1, y + h - 1, C_FACE);
		ui_tile(b, r95.divider, x + 2, y + (h - 4) / 2, w - 4, 4);
		return;
	}
	snprintf(buf, sizeof(buf), "%s", m->text);
	tab = strchr(buf, '\t');
	if (tab)
		*tab++ = 0;
	/* bar entries highlight the whole bar height (2 px air), popups the row */
	int hy1 = bar ? y - 4 : y, hy2 = bar ? y + h + 3 : y + h - 1;
	rectfill(b, x, hy1, x + w - 1, hy2, sel ? C_NAVY : C_FACE);
	int ink = dis ? C_OFF : sel ? C_WHITE : C_BLACK, cy = capy(f, y, h);
	if (bar) {
		tx(b, f, buf, x + (w - tw(f, buf)) / 2, cy, ink);
		return;
	}
	if (m->flags & D_SELECTED) /* the kit's check icon in the gutter */
		gui_draw_tinted(b, k.icon[R95_ICON_CHECK], x - 2, y + (h - 32) / 2, ink);
	else if (m->dp) {
		BITMAP *ic = m->dp;
		CLIP c = clip_push(b, x, y, x + 27, y + h - 1);
		gui_draw_alpha(b, ic, x + (28 - ic->w) / 2, y + (h - ic->h) / 2);
		clip_pop(b, c);
	}
	tx(b, f, buf, x + 28, cy, ink);
	int rx = x + w - (m->child ? M.menu_child_w : 0) - 16;
	if (tab)
		tx(b, f, tab, rx - tw(f, tab), cy, ink);
	if (m->child) /* the kit's down arrow turned right */
		gui_draw_tinted(b, k.icon_right, x + w - 28, y + h / 2 - 15, ink);
}

/* ── buttons ──────────────────────────────────────────────────────────── */

/* Push-button frame for flags; latched = a toggle that is on (pressed face
 * filled with the kit's checker, as Windows 95 draws latched buttons).
 * Returns the content offset (2 when pushed in). */
static int button_frame(BITMAP *b, int x, int y, int w, int h, int flags, int latched) {
	int focus = (flags & D_GOTFOCUS) != 0;
	if (flags & D_DISABLED) {
		ui_nine_slice(b, r95.button_inactive, x, y, w, h, 4, 4, 4, 4);
		if (latched && (flags & D_SELECTED))
			gui_blend_rect(b, x + 4, y + 4, x + w - 5, y + h - 5, C_WHITE, 96);
		return 0;
	}
	if (flags & D_SELECTED) {
		sunken_btn(b, x, y, w, h);
		if (latched && !(flags & D_PRESSED))
			ui_tile(b, r95.sidebar, x + 4, y + 4, w - 8, h - 8);
		if (focus)
			focus_dots(b, x + 6, y + 6, x + w - 7, y + h - 7, C_BLACK); /* Button_Pressed_Outlined */
		return 2;
	}
	if (focus || (flags & D_DEFAULT)) /* Windows_Button_Focus: the default button's black ring */
		ui_nine_slice(b, k.focus, x, y, w, h, 4, 4, 4, 4);
	else
		raised(b, x, y, w, h);
	if (focus)
		focus_dots(b, x + 6, y + 6, x + w - 7, y + h - 7, C_BLACK); /* Button_Focus_Outlined */
	return 0;
}

static void button_label(BITMAP *b, DIALOG *d, int off) {
	if (!d->dp)
		return;
	const AAFont *f = F_CTL;
	int w = tw(f, d->dp);
	CLIP c = clip_push(b, d->x + 4, d->y + 4, d->x + d->w - 5, d->y + d->h - 5);
	/* caps 1 px above centre so descenders clear the bottom bevel */
	tx(b, f, d->dp, d->x + (d->w - w) / 2 + off, capy(f, d->y, d->h) - 1 + off, disabled(d) ? C_OFF : C_INK);
	clip_pop(b, c);
}

static void r_button(BITMAP *b, DIALOG *d) { button_label(b, d, button_frame(b, d->x, d->y, d->w, d->h, d->flags, FALSE)); }
static void r_toggle(BITMAP *b, DIALOG *d) { button_label(b, d, button_frame(b, d->x, d->y, d->w, d->h, d->flags, TRUE)); }

/* d_icon_proc: Allegro's bitmap button (dp face, dp2 selected, dp3
 * disabled), pushed by d1 px, with the kit's focus dots. */
static void r_icon(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int depth = 0;
	if (d->dp2 && (d->flags & D_SELECTED))
		img = d->dp2;
	else if (d->flags & D_SELECTED)
		depth = d->d1 < 1 ? 2 : d->d1;
	if (d->dp3 && (d->flags & D_DISABLED))
		img = d->dp3;
	if (depth)
		rectfill(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, C_FACE);
	if (img)
		stretch_blit(img, b, 0, 0, img->w - depth, img->h - depth, d->x + depth, d->y + depth, d->w - depth,
		             d->h - depth);
	if ((d->flags & D_GOTFOCUS) && !((d->flags & D_SELECTED) && (d->flags & D_EXIT))) {
		int in = d->d2 ? d->d2 : 4;
		focus_dots(b, d->x + in + depth, d->y + in + depth, d->x + d->w - 1 - in, d->y + d->h - 1 - in, C_BLACK);
	}
}

static void draw_icon_state(BITMAP *b, BITMAP *icon, int x, int y, int dis) {
	if (dis)
		draw_embossed(b, icon, x, y);
	else
		gui_draw_alpha(b, icon, x, y);
}

/* Icon button: a push button holding the icon (dp) and an optional label. */
static void r_icon_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int off = button_frame(b, d->x, d->y, d->w, d->h, d->flags & ~D_DEFAULT, FALSE);
	int lw = d->dp2 ? tw(F_CTL, d->dp2) + 6 : 0, iw = icon ? icon->w : 0;
	int x = d->x + (d->w - iw - lw) / 2 + off;
	CLIP c = clip_push(b, d->x + 4, d->y + 4, d->x + d->w - 5, d->y + d->h - 5);
	if (icon)
		draw_icon_state(b, icon, x, d->y + (d->h - icon->h) / 2 + off, disabled(d));
	if (d->dp2)
		tx(b, F_CTL, d->dp2, x + iw + 6, capy(F_CTL, d->y, d->h) + off, label_ink(d));
	clip_pop(b, c);
}

/* Bevel button: a square push button, icon (dp2) over its label (dp). */
static void r_bevel_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp2;
	int off = button_frame(b, d->x, d->y, d->w, d->h, d->flags & ~D_DEFAULT, FALSE);
	const AAFont *f = F_CTL;
	int ch = d->dp ? caph(f) : 0, gap = (icon && d->dp) ? 6 : 0, ih = icon ? icon->h : 0;
	int top = d->y + (d->h - ih - gap - ch) / 2 + off;
	CLIP c = clip_push(b, d->x + 4, d->y + 4, d->x + d->w - 5, d->y + d->h - 5);
	if (icon)
		draw_icon_state(b, icon, d->x + (d->w - icon->w) / 2 + off, top, disabled(d));
	if (d->dp)
		tx(b, f, d->dp, d->x + (d->w - tw(f, d->dp)) / 2 + off, top + ih + gap, label_ink(d));
	clip_pop(b, c);
}

/* Focus ring around a label (check boxes, radios, switches, tabs). */
static void label_focus(BITMAP *b, const AAFont *f, const char *s, int x, int cap_y) {
	focus_dots(b, x - 4, cap_y - 4, x + tw(f, s) + 3, cap_y + caph(f) + 5, C_BLACK);
}

/* Switch: no kit sprite. A sunken slot (Toggle_Active) filled with the
 * progress navy when on, and a raised button-sprite knob. */
static void r_switch(BITMAP *b, DIALOG *d) {
	int on = (d->flags & D_SELECTED) != 0, dis = disabled(d);
	int sh = MIN(d->h, 20), sw = 32, sy = d->y + (d->h - sh) / 2, kw = 14, kh = sh - 6;
	field(b, d->x, sy, sw, sh, !dis);
	if (on)
		ui_tile(b, r95.progress_fill, d->x + 4, sy + 4, sw - 6, sh - 6);
	int kx = on ? d->x + sw - 2 - kw : d->x + 4;
	if (dis)
		ui_nine_slice(b, r95.button_inactive, kx, sy + 4, kw, kh, 4, 4, 4, 4);
	else
		raised(b, kx, sy + 4, kw, kh);
	if (d->dp) {
		int lx = d->x + sw + 6, cy = capy(F_CTL, d->y, d->h);
		tx(b, F_CTL, d->dp, lx, cy, label_ink(d));
		if (d->flags & D_GOTFOCUS)
			label_focus(b, F_CTL, d->dp, lx, cy);
	} else if (d->flags & D_GOTFOCUS)
		focus_dots(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, C_BLACK);
}

/* ── choices ──────────────────────────────────────────────────────────── */

/* Check box: r95_check (field sprite sliced square, the tick cut from
 * Toggle_Selected); disabled = Toggle_Inactive; mixed = grey tick on the
 * kit's checker, Windows 95's indeterminate state. */
static void r_check(BITMAP *b, DIALOG *d) {
	const AAFont *f = F_CTL;
	int dis = disabled(d), cy = capy(f, d->y, d->h);
	/* the box centred in the radio's 26 px column, labels aligned with radios */
	int bx = d->x + (RADIO - CHECK) / 2, by = d->y + (d->h - CHECK) / 2, lx = d->x + RADIO + 2;
	if (!d->d1 && d->dp) { /* Allegro: d1 = 0 puts the box after the text */
		lx = d->x;
		bx = d->x + tw(f, d->dp) + 6;
	}
	field(b, bx, by, CHECK, CHECK, !dis);
	if (d->flags & D_MIXED) {
		checker2(b, bx + 4, by + 4, bx + CHECK - 3, by + CHECK - 3, C_WHITE, C_FACE);
		gui_draw_tinted(b, k.tick, bx + 4, by + 8, C_GRAY);
	} else if (d->flags & D_SELECTED)
		gui_draw_tinted(b, k.tick, bx + 4, by + 8, dis ? C_GRAY : C_BLACK);
	if (d->dp) {
		tx(b, f, d->dp, lx, cy, label_ink(d));
		if (d->flags & D_GOTFOCUS)
			label_focus(b, f, d->dp, lx, cy);
	} else if (d->flags & D_GOTFOCUS)
		focus_dots(b, bx - 2, by - 2, bx + CHECK + 1, by + CHECK + 1, C_BLACK);
}

/* Radio: Windows_Ratio / _Selected / _Inactive (d2 = 1: a square box). */
static void r_radio(BITMAP *b, DIALOG *d) {
	const AAFont *f = F_CTL;
	int dis = disabled(d), sel = (d->flags & D_SELECTED) != 0, cy = capy(f, d->y, d->h);
	int by = d->y + (d->h - RADIO) / 2, lx = d->x + RADIO + 2;
	if (d->d2 == 1) {
		field(b, d->x + 1, by + 1, CHECK, CHECK, !dis);
		if (sel)
			rectfill(b, d->x + 9, by + 9, d->x + 18, by + 18, dis ? C_GRAY : C_BLACK);
	} else if (dis) {
		ui_draw(b, k.radio_off, d->x, by);
		if (sel)
			gui_draw_tinted(b, k.dot, d->x + 8, by + 8, C_GRAY);
	} else
		ui_draw(b, sel ? r95.radio_selected : r95.radio, d->x, by);
	if (d->dp) {
		tx(b, f, d->dp, lx, cy, label_ink(d));
		if (d->flags & D_GOTFOCUS)
			label_focus(b, f, d->dp, lx, cy);
	}
}

/* Pop-up: a Windows 95 drop-down combo box - white field (Toggle_Active)
 * with the kit's down-arrow button inside its edge; focus selects the text
 * in navy, open (D_SELECTED) pushes the button in. */
static void r_popup(BITMAP *b, DIALOG *d, const char *text) {
	const AAFont *f = F_CTL;
	int dis = disabled(d), sel = (d->flags & D_SELECTED) != 0;
	int bs = d->h - 6, bx = d->x + d->w - 2 - bs, by = d->y + 4;
	field(b, d->x, d->y, d->w, d->h, !dis);
	icon_button(b, bx, by, bs, bs, k.icon[R95_ICON_DOWN], sel, dis);
	int ink = dis ? C_OFF : C_BLACK, tx1 = d->x + 8, cy = capy(f, d->y, d->h);
	char buf[256];
	amp_strip(text ? text : "", buf, sizeof(buf));
	if ((d->flags & D_GOTFOCUS) && !dis) {
		rectfill(b, d->x + 6, d->y + 6, bx - 3, d->y + d->h - 5, C_NAVY);
		ink = C_WHITE;
	}
	tx_fit(b, f, buf, tx1, cy, bx - tx1 - 4, ink);
}

/* Stepper: a Windows 95 up-down control - a white field with the value and
 * two stacked kit buttons carrying 2x-pixel arrows. */
static void r_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	const AAFont *f = F_CTL;
	int dis = disabled(d), sw = M.stepper_w, fw = d->w - sw, h1 = d->h / 2;
	field(b, d->x, d->y, fw, d->h, !dis);
	snprintf(buf, sizeof(buf), "%d", d->d2);
	int ink = dis ? C_OFF : C_BLACK, cy = capy(f, d->y, d->h), w = ui_aa_text_width(f, buf);
	if ((d->flags & D_GOTFOCUS) && !dis) {
		rectfill(b, d->x + 6, cy - 2, d->x + 9 + w, cy + caph(f) + 1, C_NAVY);
		ink = C_WHITE;
	}
	CLIP c = clip_push(b, d->x + 4, d->y + 4, d->x + fw - 3, d->y + d->h - 3);
	r95_text(b, f, buf, d->x + 8, cy, ink);
	clip_pop(b, c);
	int ax = d->x + fw, acol = dis ? C_GRAY : C_BLACK;
	for (int i = 0; i < 2; i++) {
		int y = i ? d->y + h1 : d->y, h = i ? d->h - h1 : h1, p = pressed == i + 1 && !dis;
		if (dis)
			ui_nine_slice(b, r95.button_inactive, ax, y, sw, h, 4, 4, 4, 4);
		else if (p)
			sunken_btn(b, ax, y, sw, h);
		else
			raised(b, ax, y, sw, h);
		arrow2x(b, ax + sw / 2 + p, y + h / 2 + p, i, acol);
	}
}

/* ── text ─────────────────────────────────────────────────────────────── */

/* d_text/ctext/rtext/label: capitals centred in the object's height. */
static void r_text(BITMAP *b, DIALOG *d, int align, int role) {
	const GUI_FONT *gf = gui_current_font();
	int ink = label_ink(d);
	(void)role;
	if (!d->dp)
		return;
	if (!gf->aa) { /* a FONT * override (d_text_proc dp2) */
		int w = gui_strlen(d->dp);
		int x = align == 1 ? d->x + d->w / 2 : align == 2 ? d->x + d->w - w : d->x;
		gui_textout_ex(b, d->dp, x, d->y, ink, -1, align == 1);
		return;
	}
	const AAFont *f = gf->aa;
	int w = tw(f, d->dp);
	int x = align == 1 ? d->x + (d->w - w) / 2 : align == 2 ? d->x + d->w - w : d->x;
	int cy = d->h >= caph(f) ? capy(f, d->y, d->h) : d->y + ui_aa_glyph(f, 'H')->yoff;
	tx(b, f, d->dp, x, cy, ink);
}

/* Edit: r95_input's white field (disabled: Toggle_Inactive), a 2 px caret
 * and the kit's grey placeholder. */
static void r_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char pw[512];
	const AAFont *f = F_CTL;
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	int dis = disabled(d), x0 = d->x + M.edit_pad, cy = capy(f, d->y, d->h);
	field(b, d->x, d->y, d->w, d->h, !dis);
	CLIP c = clip_push(b, d->x + 4, d->y + 4, d->x + d->w - 3, d->y + d->h - 3);
	if (ustrlen(s) == 0 && d->dp2 && !(d->flags & D_GOTFOCUS))
		tx_fit(b, f, d->dp2, x0, cy, d->w - 2 * M.edit_pad, R95_PLACEHOLDER);
	else {
		const char *vis = s + uoffset(s, first);
		r95_text(b, f, vis, x0, cy, dis ? C_OFF : C_BLACK);
		if ((d->flags & D_GOTFOCUS) && !dis) {
			char buf[512];
			int n = MAX(0, uoffset(s, caret) - uoffset(s, first));
			snprintf(buf, sizeof(buf), "%.*s", n, vis);
			int cx = x0 + ui_aa_text_width(f, buf);
			rectfill(b, cx, cy - 3, cx + 1, cy + caph(f) + 2, C_BLACK);
		}
	}
	clip_pop(b, c);
}

/* ── scroll bars and lists ────────────────────────────────────────────── */

/* r95_vscroll generalised: kit icon buttons at the ends, the SideBar
 * checker track, a raised button-sprite thumb; pressed track = dark dither,
 * disabled or nothing to scroll = no thumb and embossed arrows. */
static void r_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset, int flags,
                        int pressed) {
	int len = vert ? h : w, a = MIN(M.scroll_arrow + M.scroll_inset, len / 2);
	int dis = (flags & D_DISABLED) || total <= visible;
	int tlen = len - 2 * a, pos = 0, size = 0;
	if (vert)
		ui_tile(b, r95.sidebar, x, y + a, w, tlen);
	else
		ui_tile(b, r95.sidebar, x + a, y, tlen, h);
	if (!dis && tlen >= M.scroll_min_thumb) { /* no room for a thumb: Windows 95 drops it */
		gui_scrollbar_thumb(MAX(1, tlen - 1), total, MIN(visible, total), offset, &pos, &size);
		size = MIN(size + 1, tlen - pos);
		int t0 = (vert ? y : x) + a;
		if (pressed == GUI_SB_TRACK1 || pressed == GUI_SB_TRACK2) {
			int p1 = pressed == GUI_SB_TRACK1 ? t0 : t0 + pos + size, p2 = pressed == GUI_SB_TRACK1 ? t0 + pos - 1
			                                                                                   : t0 + tlen - 1;
			if (vert)
				checker2(b, x, p1, x + w - 1, p2, C_BLACK, C_DARK);
			else
				checker2(b, p1, y, p2, y + h - 1, C_BLACK, C_DARK);
		}
		int tx0 = vert ? x : t0 + pos, ty0 = vert ? t0 + pos : y, tw0 = vert ? w : size, th0 = vert ? size : h;
		raised(b, tx0, ty0, tw0, th0);
		if ((flags & D_GOTFOCUS) && tw0 > 12 && th0 > 12)
			focus_dots(b, tx0 + 6, ty0 + 6, tx0 + tw0 - 7, ty0 + th0 - 7, C_BLACK);
	}
	BITMAP *i1 = vert ? k.icon[R95_ICON_UP] : k.icon_left, *i2 = vert ? k.icon[R95_ICON_DOWN] : k.icon_right;
	if (vert) {
		icon_button(b, x, y, w, a, i1, pressed == GUI_SB_ARROW1, dis);
		icon_button(b, x, y + h - a, w, a, i2, pressed == GUI_SB_ARROW2, dis);
	} else {
		icon_button(b, x, y, a, h, i1, pressed == GUI_SB_ARROW1, dis);
		icon_button(b, x + w - a, y, a, h, i2, pressed == GUI_SB_ARROW2, dis);
	}
}

/* The kit's scroll area (r95_scroll_area): 30 px bar inside the field's
 * right edge, from the top border to the bottom one. */
static void list_bar(BITMAP *b, DIALOG *d, int total, int visible, int offset) {
	r_scrollbar(b, d->x + d->w - 32, d->y + 4, 30, d->h - 6, TRUE, total, visible, offset, d->flags & D_DISABLED,
	            GUI_SB_NONE);
}

/* Inner rectangle of a list field (left of its bar). */
static CLIP list_inner(const DIALOG *d, int bar) {
	CLIP r = {d->x + 4, d->y + 4, d->x + d->w - 3 - (bar ? 30 : 0), d->y + d->h - 3};
	return r;
}

/* Text list: white field, navy selection rows (Windows 95), dotted focus
 * on the current row. */
static void r_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	const AAFont *f = F_CTL;
	int dis = disabled(d), rh = M.row_h;
	CLIP in = list_inner(d, l->bar);
	field(b, d->x, d->y, d->w, d->h, !dis);
	CLIP c = clip_push(b, in.x1, in.y1, in.x2, in.y2);
	for (int i = 0; i < l->rows + 1; i++) {
		int idx = l->offset + i, ry = d->y + M.list_pad + i * rh;
		if (idx >= l->size)
			break;
		int sel = l->sel ? l->sel[idx] : idx == l->current;
		if (sel)
			rectfill(b, in.x1, ry, in.x2, ry + rh - 1, dis ? C_GRAY : C_NAVY);
		tx_fit(b, f, l->text(idx, NULL), in.x1 + 4, capy(f, ry, rh), in.x2 - in.x1 - 8,
		       sel ? C_WHITE : dis ? C_OFF : C_BLACK);
		if (idx == l->current && (d->flags & D_GOTFOCUS))
			focus_dots(b, in.x1, ry, in.x2, ry + rh - 1, sel ? C_WHITE : C_BLACK);
	}
	clip_pop(b, c);
	if (l->bar)
		list_bar(b, d, l->size, l->rows, l->offset);
}

/* Icon list: Windows 95's large-icon view - icon over its label, selection
 * = navy-dithered icon and a navy label. */
static void r_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	const AAFont *f = F_CTL;
	int cw = M.icon_cell_w, ch = M.icon_cell_h, pad = M.list_pad;
	int cols = MAX(1, (d->w - 2 * pad - M.scroll_w) / MAX(1, cw));
	int total_rows = (l->size + cols - 1) / cols, bar = total_rows > l->rows;
	CLIP in = list_inner(d, bar);
	field(b, d->x, d->y, d->w, d->h, !disabled(d));
	CLIP c = clip_push(b, in.x1, in.y1, in.x2, in.y2);
	for (int r = 0; r < l->rows + 1; r++)
		for (int col = 0; col < cols; col++) {
			int i = (l->offset + r) * cols + col;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = d->x + pad + col * cw, y = d->y + pad + r * ch;
			int sel = l->sel ? l->sel[i] : (i == l->current), dis = disabled(d) || (it->flags & GUI_ITEM_DISABLED);
			if (it->icon) {
				int ix = x + (cw - it->icon->w) / 2, iy = y + 6;
				if (dis)
					draw_embossed(b, it->icon, ix, iy);
				else if (sel)
					draw_selected_icon(b, it->icon, ix, iy);
				else
					gui_draw_alpha(b, it->icon, ix, iy);
			}
			int lw = MIN(ui_aa_text_width(f, it->text), cw - 4), lx = x + (cw - lw) / 2, ly = y + 42;
			if (sel)
				rectfill(b, lx - 2, ly, lx + lw + 1, ly + 19, C_NAVY);
			tx_fit(b, f, it->text, lx, ly + 3, cw - 4, sel ? C_WHITE : dis ? C_OFF : C_BLACK);
			if (i == l->current && (d->flags & D_GOTFOCUS))
				focus_dots(b, lx - 4, ly - 2, lx + lw + 3, ly + 21, sel ? C_WHITE : C_BLACK);
		}
	clip_pop(b, c);
	if (bar)
		list_bar(b, d, total_rows, l->rows, l->offset);
}

/* Is there a later item at `depth` before the list climbs above it? */
static int has_later(const GUI_LIST *l, int idx, int depth) {
	for (int j = idx + 1; j < l->size; j++) {
		int dj = l->item(j, NULL)->depth;
		if (dj < depth)
			return 0;
		if (dj == depth)
			return 1;
	}
	return 0;
}

/* Tree: Windows 95's tree view - grey dotted connectors, +/- boxes in the
 * kit's 2 px lines, navy label selection. Columns follow the procs' hit
 * test (expander tree_indent wide at list_pad + depth * tree_indent). */
static void r_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	const AAFont *f = F_CTL;
	int rh = M.row_h, ind = M.tree_indent, x0 = d->x + M.list_pad;
	CLIP in = list_inner(d, l->bar);
	field(b, d->x, d->y, d->w, d->h, !disabled(d));
	CLIP c = clip_push(b, in.x1, in.y1, in.x2, in.y2);
	for (int i = 0; i < l->rows + 1; i++) {
		int idx = l->offset + i;
		if (idx >= l->size)
			break;
		GUI_ITEM *it = l->item(idx, NULL);
		int dep = it->depth, ry = d->y + M.list_pad + i * rh, mid = ry + rh / 2 - 1;
		int cx = x0 + dep * ind + ind / 2 - 1;
		for (int k2 = 0; k2 < dep; k2++)
			if (has_later(l, idx, k2))
				dot_vline(b, x0 + k2 * ind + ind / 2 - 1, ry, ry + rh - 1, C_GRAY);
		dot_vline(b, cx, (idx == 0 && dep == 0) ? mid : ry, has_later(l, idx, dep) ? ry + rh - 1 : mid, C_GRAY);
		dot_hline(b, cx, cx + ind / 2 + 2, mid, C_GRAY);
		if (it->flags & GUI_ITEM_PARENT) {
			int bx = cx - 6, by = mid - 6;
			rectfill(b, bx, by, bx + 13, by + 13, C_GRAY);
			rectfill(b, bx + 2, by + 2, bx + 11, by + 11, C_WHITE);
			rectfill(b, bx + 4, by + 6, bx + 9, by + 7, C_BLACK);
			if (!(it->flags & GUI_ITEM_EXPANDED))
				rectfill(b, bx + 6, by + 4, bx + 7, by + 9, C_BLACK);
		}
		int lx = x0 + (dep + 1) * ind + 4;
		if (it->icon) { /* icons shrink to the row */
			int s = rh - 4;
			ui_draw_part_stretched(b, it->icon, 0, 0, it->icon->w, it->icon->h, lx, ry + 2, s, s);
			lx += s + 4;
		}
		int sel = idx == l->current, dis = disabled(d) || (it->flags & GUI_ITEM_DISABLED);
		int lw = MIN(ui_aa_text_width(f, it->text), in.x2 - lx - 3);
		if (sel)
			rectfill(b, lx - 2, ry, lx + lw + 1, ry + rh - 1, dis ? C_GRAY : C_NAVY);
		tx_fit(b, f, it->text, lx, capy(f, ry, rh), in.x2 - lx - 3, sel ? C_WHITE : dis ? C_OFF : C_BLACK);
		if (sel && (d->flags & D_GOTFOCUS))
			focus_dots(b, lx - 2, ry, lx + lw + 1, ry + rh - 1, C_WHITE);
	}
	clip_pop(b, c);
	if (l->bar)
		list_bar(b, d, l->size, l->rows, l->offset);
}

/* Text box: white field, wrapped 12 px text, kit scroll bar when needed. */
static void r_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int bar = lines > rows;
	CLIP in = list_inner(d, bar);
	field(b, d->x, d->y, d->w, d->h, !disabled(d));
	CLIP c = clip_push(b, in.x1, in.y1, in.x2, in.y2);
	gui_wrap_text_ex(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w - (bar ? 32 : 0), d->h, offset, label_ink(d),
	              !(d->flags & D_SELECTED), TRUE, M.row_h);
	clip_pop(b, c);
	if (bar)
		list_bar(b, d, lines, rows, offset);
}

/* ── ranges ───────────────────────────────────────────────────────────── */

/* Slider: r95_slider's groove and pointed handle (handle body shortened by
 * nine-slicing to fit slider_h; transposed for vertical sliders). */
static void r_slider(BITMAP *b, DIALOG *d, int pos, int hh, int vert) {
	BITMAP *custom = d->dp;
	if (!vert) {
		int H = MIN(HANDLE_H, d->h), hy = d->y + (d->h - H) / 2, gy = hy + H - 12;
		ui_nine_slice(b, r95.slider_bg, d->x, gy, d->w, 10, 2, 0, 4, 0);
		if (custom)
			gui_draw_alpha(b, custom, d->x + pos, d->y + (d->h - custom->h) / 2);
		else {
			ui_nine_slice(b, r95.slider_handle, d->x + pos, hy, hh, H, 2, 2, 4, 12);
			if (disabled(d))
				checker2(b, d->x + pos + 2, hy + 2, d->x + pos + hh - 5, hy + H - 14, C_WHITE, C_FACE);
		}
	} else {
		int W = MIN(HANDLE_H, d->w), hx = d->x + (d->w - W) / 2, gx = hx + W - 12;
		int y = d->y + d->h - hh - pos;
		ui_nine_slice(b, k.groove_v, gx, d->y, 10, d->h, 0, 2, 0, 4);
		if (custom)
			gui_draw_alpha(b, custom, d->x + (d->w - custom->w) / 2, y);
		else {
			ui_nine_slice(b, k.handle_v, hx, y, W, hh, 2, 2, 12, 4);
			if (disabled(d))
				checker2(b, hx + 2, y + 2, hx + W - 14, y + hh - 5, C_WHITE, C_FACE);
		}
	}
	if (d->flags & D_GOTFOCUS)
		focus_dots(b, d->x, d->y, d->x + d->w - 1, d->y + d->h - 1, C_BLACK);
}

/* Progress: r95_progress (field + tiled Progress_Fill) with the label in
 * navy over the empty part and white over the fill; indeterminate = a navy
 * block sliding along. */
static void r_progress(BITMAP *b, DIALOG *d) {
	char buf[64];
	const AAFont *f = F_CTL;
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1, iw = d->w - 4;
	field(b, d->x, d->y, d->w, d->h, !disabled(d));
	if (d->d2 < 0) {
		int blk = MAX(8, iw / 4), phase = (gui_time_ms / 20 * 4) % MAX(1, iw);
		CLIP c = clip_push(b, d->x + 2, d->y + 2, x2 - 2, y2 - 2);
		for (int wrap = 0; wrap <= iw; wrap += iw) /* the block re-enters on the left */
			ui_tile(b, r95.progress_fill, d->x + 2 + phase - wrap, d->y + 2, blk, d->h - 4);
		clip_pop(b, c);
		return;
	}
	int v = CLAMP(0, d->d2, MAX(1, d->d1)), fill = iw * v / MAX(1, d->d1);
	if (fill > 0)
		ui_tile(b, r95.progress_fill, d->x + 2, d->y + 2, fill, d->h - 4);
	const char *label = d->dp;
	if (!label) {
		snprintf(buf, sizeof(buf), "%d%%", 100 * v / MAX(1, d->d1));
		label = buf;
	}
	int lx = d->x + (d->w - ui_aa_text_width(f, label)) / 2, cy = capy(f, d->y + 1, d->h - 1);
	CLIP c = clip_push(b, d->x + 2 + fill, d->y, x2, y2);
	r95_text(b, f, label, lx, cy, C_NAVY);
	set_clip_rect(b, c.x1, c.y1, c.x2, c.y2);
	add_clip_rect(b, d->x, d->y, d->x + 1 + fill, y2);
	r95_text(b, f, label, lx, cy, C_WHITE);
	clip_pop(b, c);
}

/* One tab: the kit's button sprite with its bottom edge cut off by the clip
 * and its top corners chamfered (a 1-px kit diagonal). */
static void tab_shape(BITMAP *b, int x1, int y1, int x2, int y2) {
	int corner[2][4];
	for (int i = 0; i < 4; i++) {
		corner[0][i] = getpixel(b, x1 + (i & 1), y1 + (i >> 1));
		corner[1][i] = getpixel(b, x2 - 1 + (i & 1), y1 + (i >> 1));
	}
	CLIP c = clip_push(b, x1, y1, x2, y2);
	raised(b, x1, y1, x2 - x1 + 1, y2 - y1 + 9);
	clip_pop(b, c);
	for (int i = 0; i < 4; i++) {
		if (corner[0][i] >= 0)
			putpixel(b, x1 + (i & 1), y1 + (i >> 1), corner[0][i]);
		if (corner[1][i] >= 0)
			putpixel(b, x2 - 1 + (i & 1), y1 + (i >> 1), corner[1][i]);
	}
}

/* Tabs: Windows 95 property-sheet tabs from the kit's bevels over a raised
 * Window_Base panel; the selected tab stands 4 px taller, 4 px wider each
 * side, and merges into the panel. */
static void r_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	const AAFont *f = F_CTL;
	int top = d->y + M.tab_h, x, y, w, h, sel_i = -1;
	int n = 0;
	while (names && names[n])
		n++;
	for (int pass = 0; pass < 2; pass++) {
		if (pass == 1)
			base_frame(b, d->x, top, d->w, d->h - M.tab_h);
		for (int i = 0; i < n; i++) {
			if (!gui_tab_rect(d, i, &x, &y, &w, &h))
				break;
			int sel = i == d->d1;
			if (sel)
				sel_i = i;
			if (sel != pass)
				continue;
			int x1 = sel ? MAX(d->x, x - 4) : x, x2 = sel ? MIN(d->x + d->w - 1, x + w + 3) : x + w - 1;
			int ty = sel ? y : y + 4, bottom = sel ? top + 3 : top - 1;
			tab_shape(b, x1, ty, x2, bottom);
			if (sel) /* reopen the panel's top bevel under the tab, keep its sides */
				rectfill(b, x1 + 4, top, x2 - 4, top + 3, C_FACE);
			int dis = disabled(d) || ((d->d2 >> i) & 1), cy = capy(f, ty + 2, top - ty - 2);
			int lx = x + (w - tw(f, names[i])) / 2;
			tx(b, f, names[i], lx, cy, dis ? C_OFF : C_BLACK);
			if (sel && (d->flags & D_GOTFOCUS))
				label_focus(b, f, names[i], lx, cy);
		}
	}
	(void)sel_i;
}

/* ── images, feedback ─────────────────────────────────────────────────── */

/* Desktop icon: Windows 95 - white label on the desktop; selected = navy
 * dithered icon and navy label. */
static void r_desktop_icon(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	const AAFont *f = F_CTL;
	int sel = (d->flags & D_SELECTED) != 0, iy = d->y;
	if (icon) {
		int ix = d->x + (d->w - icon->w) / 2;
		if (disabled(d))
			draw_embossed(b, icon, ix, iy);
		else if (sel)
			draw_selected_icon(b, icon, ix, iy);
		else
			gui_draw_alpha(b, icon, ix, iy);
		iy += icon->h + 4;
	}
	if (d->dp2) {
		int lw = MIN(ui_aa_text_width(f, d->dp2), d->w - 4), lx = d->x + (d->w - lw) / 2;
		if (sel)
			rectfill(b, lx - 2, iy, lx + lw + 1, iy + 19, C_NAVY);
		tx_fit(b, f, d->dp2, lx, iy + 3, d->w - 4, disabled(d) ? C_GRAY : C_WHITE);
		if (d->flags & D_GOTFOCUS)
			focus_dots(b, lx - 4, iy - 2, lx + lw + 3, iy + 21, C_WHITE);
	}
}

/* Tooltip: Windows 95's pale yellow tip with a 2 px (1 kit pixel) black edge. */
static void r_tooltip(BITMAP *b, DIALOG *d) {
	int x2 = d->x + d->w - 1, y2 = d->y + d->h - 1;
	rectfill(b, d->x, d->y, x2, y2, C_TIP);
	rectfill(b, d->x, d->y, x2, d->y + 1, C_BLACK);
	rectfill(b, d->x, y2 - 1, x2, y2, C_BLACK);
	rectfill(b, d->x, d->y, d->x + 1, y2, C_BLACK);
	rectfill(b, x2 - 1, d->y, x2, y2, C_BLACK);
	if (d->dp)
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w - 6, d->h, 0, C_BLACK, TRUE, TRUE);
}

static void r_alert_icon(BITMAP *b, int kind, int x, int y) {
	if (kind < GUI_ALERT_NOTE || kind > GUI_ALERT_INFO)
		kind = GUI_ALERT_NOTE;
	ui_draw(b, k.alert[kind], x, y);
}

/* Windows 95 cursors as 1-bit art, drawn at the kit's 2x: '#' black, '.' white. */
static const char *const cursor_arrow[] = {
	"#",           "##",          "#.#",         "#..#",        "#...#",       "#....#",      "#.....#",
	"#......#",    "#.......#",   "#........#",  "#.........#", "#......#####", "#...#..#",    "#..##..#",
	"#.#  #..#",   "##   #..#",   "#     #..#",  "      #..#",  "       ##",   NULL};
static const char *const cursor_busy[] = {
	"###########", "#.........#", "###########", " #.......#",  " #.......#",  " #.#.#.#.#",  " ##.#.#.##",
	"  ##.#.##",   "   ##.##",    "    #.#",     "   ##.##",    "  ##...##",   " ##..#..##",  " #...#...#",
	" #..###..#",  " #.#####.#",  "###########", "#.........#", "###########", NULL};
static const char *const cursor_ibeam[] = {
	".......", ".##.##.", "...#...", "  .#.", "  .#.", "  .#.", "  .#.", "  .#.", "  .#.", "  .#.",
	"  .#.",   "  .#.",   "  .#.",   "...#...", ".##.##.", ".......", NULL};

static void cursor_art(BITMAP *b, const char *const *art, int x, int y) {
	for (int j = 0; art[j]; j++)
		for (int i = 0; art[j][i]; i++)
			if (art[j][i] == '#' || art[j][i] == '.')
				rectfill(b, x + 2 * i, y + 2 * j, x + 2 * i + 1, y + 2 * j + 1, art[j][i] == '#' ? C_BLACK : C_WHITE);
}

static void r_cursor(BITMAP *b, int kind, int x, int y) {
	if (kind == GUI_CURSOR_BUSY)
		cursor_art(b, cursor_busy, x - 11, y - 19);
	else if (kind == GUI_CURSOR_IBEAM)
		cursor_art(b, cursor_ibeam, x - 7, y - 16);
	else
		cursor_art(b, cursor_arrow, x, y);
}

GUI_THEME gui_theme_retro95 = {
	.name = "retro95",
	.title = "RetroWindowsGUI (Windows 95)",
	.load = retro95_load,
	.unload = retro95_unload,
	.clear = r_clear,
	.desktop = r_desktop,
	.box = r_box,
	.shadow_box = r_shadow_box,
	.panel = r_panel,
	.groupbox = r_groupbox,
	.separator = r_separator,
	.window = r_window,
	.window_part = r_window_part,
	.dialog_frame = r_dialog_frame,
	.statusbar = r_statusbar,
	.menu_bar = r_menu_bar,
	.menu_popup = r_menu_popup,
	.menu_item = r_menu_item,
	.button = r_button,
	.toggle = r_toggle,
	.icon = r_icon,
	.icon_button = r_icon_button,
	.bevel_button = r_bevel_button,
	.switch_ = r_switch,
	.check = r_check,
	.radio = r_radio,
	.popup = r_popup,
	.stepper = r_stepper,
	.text = r_text,
	.edit = r_edit,
	.textbox = r_textbox,
	.list = r_list,
	.icon_list = r_icon_list,
	.tree = r_tree,
	.slider = r_slider,
	.scrollbar = r_scrollbar,
	.progress = r_progress,
	.tabs = r_tabs,
	.desktop_icon = r_desktop_icon,
	.tooltip = r_tooltip,
	.alert_icon = r_alert_icon,
	.cursor = r_cursor,
};
