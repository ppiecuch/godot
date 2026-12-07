/*
 * al_gui_theme_retrodesktop.c - the "retrodesktop" theme: SeeOne's Pixel
 * Retro Desktop UI Kit v1.0 (https://seeone.itch.io/).
 *
 * The kit is 1X pixel art meant to be shown at 2x. The theme draws natively
 * at 2x: every kit pixel is a K x K block (K = 2), the kit's sprites are
 * pre-scaled x2 (nearest) in retrodesktop_gui_assets.h (tools/regen_assets.sh)
 * and its 6x6 fonts (retrodesktop_font*.h) are doubled once at load time.
 * Nothing is stretched per frame.
 *
 * Kit sprites used as they are: title-bar buttons (ButtonLight_* / ButtonDark_*,
 * idle and pressed), small check boxes and radio "lamps", the scroll bar
 * arrows (Scrollbar1_*), the media player volume handle (slider), Icon_Check
 * (menu check mark), Icon_Information / Icon_LightBulb (alerts) and the arrow
 * and text cursors.
 *
 * Kit structures redrawn at any size from their measured sprites (all flat
 * fills and 1-kit-pixel ink lines, so primitives reproduce them exactly):
 * windows (Windows_Small_*, as rdt_window in ui_retrodesktop.h), buttons
 * (Button_Rect_Light_Big_Idle / _Pressed: face, 1 px ink drop shadow; pressed
 * = darker face moved into the shadow), input fields (InputField_*), loading
 * bars (LoadingBar_* + Fill_B), scroll bar tracks (Scrollbar1_Track), the
 * volume bar (MediaPlayer_VolumeBar) and pills (PillH_* / PillV_*: rounded
 * by cutting 2 + 1 kit pixels off each corner).
 *
 * Widgets the kit has no art for are built from the same vocabulary and are
 * commented where they are drawn: menus, lists, trees, tabs, pop-ups,
 * steppers, group boxes, the switch, tooltips, the status bar, the busy
 * cursor and the caution / stop alert icons.
 *
 * Focus is the kit's accent blue: a 1 kit pixel blue ring inside buttons and
 * around switch labels, a blue frame on check boxes, radios, fields and
 * lists, and the blue text caret of the kit's input field (demo4). The kit
 * has no hover state (only idle / pressed), so D_GOTMOUSE draws nothing extra.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_retrodesktop.h"
#include "retrodesktop_gui_assets.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

#define M (gui_theme_retrodesktop.m)
#define K 2 /* output pixels per kit pixel */

/* ── Kit palette (ui_retrodesktop.h has the window colours) ───────────── */

#define C_INK    RD_INK                       /* 212123: lines, text, shadows */
#define C_CREAM  RD_CREAM                     /* F2F0E5: window fill, fields */
#define C_BLUE   RD_BLUE                      /* 4B80CA: title band, fills, selection */
#define C_FACE   RD_FRAME                     /* B8B5B9: frames, button face */
#define C_DARK   RD_FRAME_IN                  /* 646365: inactive frame, dark buttons */
#define C_PRESS  RD_FILL_IN                   /* 868188: pressed face, inactive fill */
#define C_TITLE_IN RD_TITLE_IN                /* 43436A: inactive title band */
#define C_DESK   RD_DESK                      /* 3A3858: desktop */
#define C_YELLOW makecol(0xED, 0xE1, 0x9E)    /* media player screen, warning icon */
#define C_RED    makecol(0xB4, 0x52, 0x52)    /* cross, error icon */
#define C_GREEN  makecol(0x8A, 0xB0, 0x60)    /* check mark */
#define C_CURSOR makecol(0x35, 0x2B, 0x42)    /* cursor ink */

/* ── Assets ───────────────────────────────────────────────────────────── */

enum {
	/* title buttons: [light/dark][minimize/fullscreen/exit][idle/pressed] */
	S_TB_FIRST,
	S_CHECK_ON = S_TB_FIRST + 12, S_CHECK_OFF, S_RADIO_ON, S_RADIO_OFF, S_RADIO_DIS,
	S_SCROLL_UP, S_SCROLL_DOWN, S_VOLUME_HANDLE, S_ICON_CHECK, S_ICON_INFO, S_ICON_BULB,
	S_CURSOR_ARROW, S_CURSOR_TEXT,
	S_COUNT_EMBEDDED,
	S_SCROLL_LEFT = S_COUNT_EMBEDDED, S_SCROLL_RIGHT, /* transposed from up / down */
	S_COUNT
};

static const EmbeddedImage *const sprite_src[S_COUNT_EMBEDDED] = {
	&rdg_tb_light_minimize_idle, &rdg_tb_light_minimize_pressed, &rdg_tb_light_fullscreen_idle,
	&rdg_tb_light_fullscreen_pressed, &rdg_tb_light_exit_idle, &rdg_tb_light_exit_pressed,
	&rdg_tb_dark_minimize_idle, &rdg_tb_dark_minimize_pressed, &rdg_tb_dark_fullscreen_idle,
	&rdg_tb_dark_fullscreen_pressed, &rdg_tb_dark_exit_idle, &rdg_tb_dark_exit_pressed,
	&rdg_checkbox_small_check, &rdg_checkbox_small_empty, &rdg_radio_small_toogleon,
	&rdg_radio_small_toogleoff, &rdg_radio_small_disabled, &rdg_scroll_up, &rdg_scroll_down,
	&rdg_volume_handle, &rdg_icon_check, &rdg_icon_information, &rdg_icon_lightbulb,
	&rdg_cursor_arrow, &rdg_cursor_text,
};

static BITMAP *spr[S_COUNT];

/* The kit's fonts doubled: 6x6 body font and the two-layer title font. */
static FONT *font_body, *font_title_light, *font_title_shade;

/* A mono FONT scaled by `s` (nearest), allocated once. */
static FONT *scale_font(const FONT *src, int s) {
	const FONT_MONO_DATA *sd = src->data;
	FONT_MONO_DATA *head = NULL, **link = &head;
	for (; sd; sd = sd->next) {
		int n = sd->end - sd->begin;
		FONT_MONO_DATA *md = calloc(1, sizeof(*md));
		md->begin = sd->begin;
		md->end = sd->end;
		md->glyphs = calloc((size_t)n, sizeof(FONT_GLYPH *));
		for (int i = 0; i < n; i++) {
			const FONT_GLYPH *g = sd->glyphs[i];
			int w = g->w * s, h = g->h * s, stride = (w + 7) / 8, sstride = (g->w + 7) / 8;
			FONT_GLYPH *ng = calloc(1, sizeof(FONT_GLYPH) + (size_t)(stride * h));
			ng->w = (short)w;
			ng->h = (short)h;
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
					if (g->dat[(y / s) * sstride + (x / s) / 8] & (0x80 >> ((x / s) % 8)))
						ng->dat[y * stride + x / 8] |= (unsigned char)(0x80 >> (x % 8));
			md->glyphs[i] = ng;
		}
		*link = md;
		link = &md->next;
	}
	FONT *f = calloc(1, sizeof(FONT));
	f->data = head;
	f->height = src->height * s;
	f->vtable = src->vtable;
	return f;
}

static void free_font(FONT *f) {
	if (!f)
		return;
	FONT_MONO_DATA *md = f->data;
	while (md) {
		FONT_MONO_DATA *next = md->next;
		for (int i = 0; i < md->end - md->begin; i++)
			free(md->glyphs[i]);
		free(md->glyphs);
		free(md);
		md = next;
	}
	free(f);
}

/* Transposed copy of a sprite (the vertical scroll arrows give the
 * horizontal ones: the kit's Scrollbar_Left/Right art is a pixel taller). */
static BITMAP *transpose(BITMAP *s) {
	BITMAP *t = create_bitmap_ex(32, s->h, s->w);
	for (int y = 0; y < s->h; y++)
		for (int x = 0; x < s->w; x++)
			putpixel(t, y, x, getpixel(s, x, y));
	return t;
}

/* ── Small drawing helpers (output pixels; kit pixels are K wide) ─────── */

static void fill(BITMAP *b, int x, int y, int w, int h, int c) {
	if (w > 0 && h > 0)
		rectfill(b, x, y, x + w - 1, y + h - 1, c);
}

/* 1 kit pixel frame inside the rectangle */
static void frame(BITMAP *b, int x, int y, int w, int h, int c) {
	fill(b, x, y, w, K, c);
	fill(b, x, y + h - K, w, K, c);
	fill(b, x, y + K, K, h - 2 * K, c);
	fill(b, x + w - K, y + K, K, h - 2 * K, c);
}

/* Pill (PillH_* / PillV_*): a filled rectangle with 2 + 1 kit pixels cut off
 * every corner. */
static void pill(BITMAP *b, int x, int y, int w, int h, int c) {
	if (w < 4 * K || h < 4 * K) {
		fill(b, x, y, w, h, c);
		return;
	}
	fill(b, x + 2 * K, y, w - 4 * K, K, c);
	fill(b, x + K, y + K, w - 2 * K, K, c);
	fill(b, x, y + 2 * K, w, h - 4 * K, c);
	fill(b, x + K, y + h - 2 * K, w - 2 * K, K, c);
	fill(b, x + 2 * K, y + h - K, w - 4 * K, K, c);
}

/* Kit button (Button_Rect_Light_Big_Idle / _Pressed): idle = face with a 1 kit
 * pixel ink drop shadow on the right and bottom; pressed = the darker face
 * moved one kit pixel down-right, no shadow. Returns the face rectangle. */
static void kit_button(BITMAP *b, int x, int y, int w, int h, int pressed, int face, int shadow, int bg, int *fx,
                       int *fy, int *fw, int *fh) {
	*fw = w - K;
	*fh = h - K;
	if (pressed) {
		fill(b, x, y, w, K, bg);
		fill(b, x, y + K, K, h - K, bg);
		*fx = x + K;
		*fy = y + K;
		fill(b, *fx, *fy, *fw, *fh, face);
	} else {
		*fx = x;
		*fy = y;
		fill(b, x, y, *fw, *fh, face);
		fill(b, x + w - K, y, K, K, bg);
		fill(b, x, y + h - K, K, K, bg);
		fill(b, x + w - K, y + K, K, h - K, shadow);
		fill(b, x + K, y + h - K, w - 2 * K, K, shadow);
	}
}

/* Pixel-art triangle of n kit pixels: dir 0 up, 1 down, 2 left, 3 right;
 * (x, y) is its top-left corner. */
static void tri(BITMAP *b, int x, int y, int n, int dir, int c) {
	for (int i = 0; i < n; i++) {
		int len = 2 * (n - i) - 1; /* row i from the base */
		switch (dir) {
			case 0: fill(b, x + i * K, y + (n - 1 - i) * K, len * K, K, c); break;
			case 1: fill(b, x + i * K, y + i * K, len * K, K, c); break;
			case 2: fill(b, x + (n - 1 - i) * K, y + i * K, K, len * K, c); break;
			default: fill(b, x + i * K, y + i * K, K, len * K, c);
		}
	}
}

/* Text art at kit scale: each char selects a colour from `pal` by its index
 * in `keys`; spaces are transparent. */
static void art(BITMAP *b, const char *const *rows, int x, int y, const char *keys, const int *pal) {
	for (int j = 0; rows[j]; j++)
		for (int i = 0; rows[j][i]; i++) {
			const char *k = strchr(keys, rows[j][i]);
			if (rows[j][i] != ' ' && k)
				fill(b, x + i * K, y + j * K, K, K, pal[k - keys]);
		}
}

/* Washed-out look for disabled sprites: half the window cream over them. */
static void wash(BITMAP *b, int x, int y, int w, int h) {
	gui_blend_rect(b, MAX(x, b->cl), MAX(y, b->ct), MIN(x + w, b->cr) - 1, MIN(y + h, b->cb) - 1, C_CREAM, 140);
}

/* Colour of the surface a widget sits on, read from a pixel the widget never
 * draws on: the cream window fill, the grey fill of an inactive window, the
 * desktop or a grey face. Anything else (an unknown canvas) counts as cream. */
static int under(BITMAP *b, int x, int y) {
	if (x < 0 || y < 0 || x >= b->w || y >= b->h)
		return C_CREAM;
	int p = getpixel(b, x, y) & 0xFFFFFF;
	const int known[] = {C_CREAM, C_PRESS, C_DESK, C_FACE, C_YELLOW};
	for (int i = 0; i < (int)(sizeof(known) / sizeof(known[0])); i++)
		if (p == (known[i] & 0xFFFFFF))
			return known[i];
	return C_CREAM;
}

static const GUI_FONT *gf(int role) { return &gui_theme_retrodesktop.fonts[role]; }

/* Height of the ink rows of the body font (row 7 is the descender row). */
#define INK_H (6 * K)
#define TEXT_H (7 * K)

static int text_w(int role, const char *s) { return gui_theme_text_width(role, s) - K; /* no trailing gap */ }

/* Text with an '&' shortcut: the underline is one kit pixel thick, one kit
 * pixel under the glyphs. Returns the width. */
static int text_amp(BITMAP *b, int role, const char *s, int x, int y, int c) {
	char buf[512];
	int pos = -1, n = 0;
	for (const char *p = s; *p && n < (int)sizeof(buf) - 1; p++) {
		if (*p == '&') {
			if (p[1] == '&')
				p++;
			else {
				pos = n;
				continue;
			}
		}
		buf[n++] = *p;
	}
	buf[n] = 0;
	const GUI_FONT *f = gf(role);
	int w = gui_font_text(b, f, buf, x, y, c);
	if (pos >= 0 && buf[pos]) {
		char ch[2] = {buf[pos], 0};
		buf[pos] = 0;
		int ux = gui_font_width(f, buf), uw = gui_font_width(f, ch) - K;
		fill(b, x + ux, y + f->y_offset + INK_H + K, uw, K, c);
	}
	return w - K;
}

/* Title font: light layer over its lower grey shade, as in the kit's bands. */
static void title_text(BITMAP *b, const char *s, int x, int y, int light, int shade) {
	textout_ex(b, font_title_shade, s, x, y, shade, -1);
	textout_ex(b, font_title_light, s, x, y, light, -1);
}

static void clip_to(BITMAP *b, int x, int y, int w, int h) {
	set_clip_rect(b, MAX(0, x), MAX(0, y), MIN(b->w, x + w) - 1, MIN(b->h, y + h) - 1);
}
static void unclip(BITMAP *b) { set_clip_rect(b, 0, 0, b->w - 1, b->h - 1); }

static int disabled(const DIALOG *d) { return d->flags & D_DISABLED; }
static int ink(const DIALOG *d) { return disabled(d) ? C_PRESS : C_INK; }

/* ── load ─────────────────────────────────────────────────────────────── */

static void rdt_load(GUI_THEME *t) {
	if (!spr[0]) {
		rd_init(); /* ui_retrodesktop.h's 1X sprites (palette and helpers are shared) */
		for (int i = 0; i < S_COUNT_EMBEDDED; i++)
			spr[i] = ui_image_load(sprite_src[i]);
		spr[S_SCROLL_LEFT] = transpose(spr[S_SCROLL_UP]);
		spr[S_SCROLL_RIGHT] = transpose(spr[S_SCROLL_DOWN]);
		font_body = scale_font(&rd6_font, K);
		font_title_light = scale_font(&rdtl_font, K);
		font_title_shade = scale_font(&rdts_font, K);
	}
	for (int i = 0; i < GUI_FONT_COUNT; i++) {
		t->fonts[i].font = font_body;
		t->fonts[i].aa = NULL;
		t->fonts[i].y_offset = 0;
	}
	t->fonts[GUI_FONT_TITLE].font = font_title_light;

	t->c.fg = C_INK;
	t->c.bg = C_CREAM;
	t->c.mg = C_PRESS;
	t->c.text = C_INK;
	t->c.text_disabled = C_PRESS;
	t->c.face = C_FACE;
	t->c.light = C_CREAM;
	t->c.shadow = C_DARK;
	t->c.dark = C_INK;
	t->c.field = C_CREAM;
	t->c.field_text = C_INK;
	t->c.select = C_BLUE;
	t->c.select_text = C_CREAM;
	t->c.desktop = C_DESK;
	t->c.window = C_CREAM;
	t->c.title = C_BLUE;
	t->c.title_text = C_CREAM;
	t->c.accent = C_BLUE;

	GUI_METRICS *m = &t->m;
	memset(m, 0, sizeof(*m));
	m->pixel_scale = K;
	/* menus: 12 kit px bar (11 + its ink line), 11 kit px items, check column
	 * of 11 kit px (Icon_Check), 1 kit px frame + 1 kit px drop shadow */
	m->menu_bar_h = 12 * K;
	m->menu_item_h = 11 * K;
	m->menu_sep_h = 5 * K;
	m->menu_bar_pad = 10 * K;
	m->menu_pad = 16 * K;
	m->menu_child_w = 8 * K;
	m->menu_frame = K;
	m->menu_frame_extra = K;
	m->menu_bar_x0 = 2 * K;
	m->menu_drop_dx = -K;
	m->menu_drop_dy = -K;
	m->menu_sub_dx = 2 * K;
	m->menu_sub_dy = -K;
	/* buttons: 11 kit px face + shadow */
	m->button_h = 12 * K;
	m->button_pad = 6 * K;
	m->check_h = 10 * K;
	/* fields: 13 kit px (the kit's InputField is 16 at its 4 px button font) */
	m->edit_h = 13 * K;
	m->edit_pad = 3 * K;
	m->textbox_pad = 2 * K;
	m->row_h = 9 * K;
	m->list_pad = K;
	/* Scrollbar1: 14 kit px wide, 15 kit px arrows, a pill thumb */
	m->scroll_w = 14 * K;
	m->scroll_arrow = 15 * K;
	m->scroll_min_thumb = 8 * K;
	m->scroll_inset = 0;
	m->icon_cell_w = 30 * K;
	m->icon_cell_h = 28 * K;
	m->tree_indent = 9 * K;
	m->slider_handle = 6 * K; /* MediaPlayer_VolumeHandle */
	m->slider_h = 12 * K;
	m->progress_h = 12 * K;
	m->stepper_w = 12 * K;
	m->popup_h = 15 * K; /* the Scrollbar1_Down arrow is the drop button */
	/* windows: Windows_Small_* = 1 frame + 10 band + 5 strip + 1 ink line */
	m->title_h = 17 * K;
	m->frame = K;
	m->statusbar_h = 10 * K;
	m->tab_h = 13 * K;
	m->tab_pad = 2 * K;
	m->tab_overlap = 0;
	m->groupbox_top = 11 * K;
	/* alerts: kit dialog proportions; the pad clears the title band */
	m->alert_style = GUI_ALERT_STYLE_ICON;
	m->alert_pad = 20 * K;
	m->alert_icon = 16 * K;
	m->alert_button_w = 32 * K;
	m->alert_button_h = 12 * K;
	m->spacing = 4 * K;
	m->margin = 5 * K;
}

static void rdt_unload(GUI_THEME *t) {
	(void)t;
	for (int i = 0; i < S_COUNT; i++) {
		destroy_bitmap(spr[i]);
		spr[i] = NULL;
	}
	free_font(font_body);
	free_font(font_title_light);
	free_font(font_title_shade);
	font_body = font_title_light = font_title_shade = NULL;
	rd_exit();
}

/* ── surfaces ─────────────────────────────────────────────────────────── */

static void rdt_clear(BITMAP *b, DIALOG *d) {
	(void)d;
	clear_to_color(b, C_DESK);
}

/* The kit's desktop is flat (demo4); pictures and patterns as in Allegro. */
static void rdt_desktop(BITMAP *b, DIALOG *d) {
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
			rectfill(b, d->x, d->y, x2, y2, C_DESK);
			stretch_blit(img, b, 0, 0, img->w, img->h, d->x, d->y, d->w, d->h);
			break;
		default: rectfill(b, d->x, d->y, x2, y2, C_DESK);
	}
}

/* d_box_proc: an InputField-style box (ink frame, cream). */
static void rdt_box(BITMAP *b, DIALOG *d) {
	fill(b, d->x, d->y, d->w, d->h, C_CREAM);
	frame(b, d->x, d->y, d->w, d->h, ink(d));
}

/* d_shadow_box_proc: the box with the kit buttons' ink drop shadow. */
static void rdt_shadow_box(BITMAP *b, DIALOG *d) {
	int bg = under(b, d->x + d->w - 1, d->y);
	fill(b, d->x, d->y, d->w - K, d->h - K, C_CREAM);
	frame(b, d->x, d->y, d->w - K, d->h - K, ink(d));
	fill(b, d->x + d->w - K, d->y, K, K, bg);
	fill(b, d->x, d->y + d->h - K, K, K, bg);
	fill(b, d->x + d->w - K, d->y + K, K, d->h - K, C_INK);
	fill(b, d->x + K, d->y + d->h - K, d->w - 2 * K, K, C_INK);
}

static void rdt_panel(BITMAP *b, DIALOG *d) {
	int fx, fy, fw, fh;
	switch (d->d1) {
		case GUI_PANEL_RAISED: /* a big kit button */
			kit_button(b, d->x, d->y, d->w, d->h, FALSE, C_FACE, C_INK, under(b, d->x + d->w - 1, d->y), &fx,
			           &fy, &fw, &fh);
			break;
		case GUI_PANEL_INSET: /* the window client edge: grey frame, ink line top and left */
			fill(b, d->x, d->y, d->w, d->h, C_CREAM);
			frame(b, d->x, d->y, d->w, d->h, C_FACE);
			fill(b, d->x + K, d->y + K, d->w - 2 * K, K, C_INK);
			fill(b, d->x + K, d->y + K, K, d->h - 2 * K, C_INK);
			break;
		case GUI_PANEL_INVERTED: fill(b, d->x, d->y, d->w, d->h, C_BLUE); break;
		case GUI_PANEL_FLAT: fill(b, d->x, d->y, d->w, d->h, C_FACE); break;
		default: rdt_box(b, d);
	}
}

/* Group box (no kit art): a grey 1 kit px frame with the caption on a small
 * blue title band, in the title font, like a window title. */
static void rdt_groupbox(BITMAP *b, DIALOG *d) {
	int top = d->y + 4 * K;
	frame(b, d->x, top, d->w, d->y + d->h - top, disabled(d) ? C_PRESS : C_FACE);
	if (d->dp && ugetc(d->dp)) {
		int tw = text_length(font_title_light, d->dp) - K;
		int bx = d->x + 4 * K, bw = MIN(tw + 6 * K, d->w - 8 * K);
		fill(b, bx, d->y, bw, 9 * K, disabled(d) ? C_TITLE_IN : C_BLUE);
		clip_to(b, bx, d->y, bw, 9 * K);
		title_text(b, d->dp, bx + 3 * K, d->y + 2 * K, disabled(d) ? C_PRESS : C_CREAM,
		           disabled(d) ? C_DARK : C_FACE);
		unclip(b);
	}
}

/* Separator: the grey of the kit's frames, one kit pixel. */
static void rdt_separator(BITMAP *b, DIALOG *d) {
	if (d->w >= d->h)
		fill(b, d->x, d->y + d->h / 2 - K / 2, d->w, K, C_FACE);
	else
		fill(b, d->x + d->w / 2 - K / 2, d->y, K, d->h, C_FACE);
}

/* ── windows (Windows_Small_Active / _Inactive) ───────────────────────── */

/* Title buttons sit in the 10 kit px band: 7 kit px faces + shadow, 9 kit px
 * apart, the right-most 10 kit px from the window's right edge. Parts are
 * packed from the right: close (Exit), zoom/maximise (Fullscreen),
 * collapse/minimise (Minimize), help. */
static int title_slot(const DIALOG *d, int part) {
	int f = d->d1, slot = 0;
	static const int order[4] = {GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_COLLAPSE, GUI_PART_HELP};
	int key = part == GUI_PART_MAXIMIZE ? GUI_PART_ZOOM : part == GUI_PART_MINIMIZE ? GUI_PART_COLLAPSE : part;
	for (int i = 0; i < 4; i++) {
		int has = order[i] == GUI_PART_CLOSE      ? (f & GUI_WIN_CLOSE)
		          : order[i] == GUI_PART_ZOOM     ? (f & (GUI_WIN_ZOOM | GUI_WIN_MAXIMIZE))
		          : order[i] == GUI_PART_COLLAPSE ? (f & (GUI_WIN_COLLAPSE | GUI_WIN_MINIMIZE))
		                                          : (f & GUI_WIN_HELP);
		if (order[i] == key)
			return has ? slot : -1;
		if (has)
			slot++;
	}
	return -1;
}

static int rdt_window_part(const DIALOG *d, int part, int *x, int *y, int *w, int *h) {
	switch (part) {
		case GUI_PART_CLIENT:
			*x = d->x + 2 * K;
			*y = d->y + 17 * K;
			*w = d->w - 3 * K;
			*h = d->h - 18 * K;
			return *h > 0;
		case GUI_PART_TITLE:
			*x = d->x;
			*y = d->y;
			*w = d->w;
			*h = 17 * K;
			return 1;
		case GUI_PART_CLOSE:
		case GUI_PART_ZOOM:
		case GUI_PART_MAXIMIZE:
		case GUI_PART_COLLAPSE:
		case GUI_PART_MINIMIZE:
		case GUI_PART_HELP: {
			if ((part == GUI_PART_ZOOM && !(d->d1 & GUI_WIN_ZOOM)) ||
			    (part == GUI_PART_MAXIMIZE && !(d->d1 & GUI_WIN_MAXIMIZE)) ||
			    (part == GUI_PART_COLLAPSE && !(d->d1 & GUI_WIN_COLLAPSE)) ||
			    (part == GUI_PART_MINIMIZE && !(d->d1 & GUI_WIN_MINIMIZE)))
				return 0;
			int slot = title_slot(d, part);
			if (slot < 0)
				return 0;
			*x = d->x + d->w - (10 + 9 * slot) * K;
			*y = d->y + 2 * K;
			*w = *h = 8 * K;
			return 1;
		}
		case GUI_PART_GROW:
			if (!(d->d1 & GUI_WIN_GROW))
				return 0;
			*w = *h = 7 * K;
			*x = d->x + d->w - K - *w;
			*y = d->y + d->h - K - *h;
			return 1;
		case GUI_PART_INFO:
			if (!d->dp2)
				return 0;
			*x = d->x + 2 * K;
			*y = d->y + 17 * K;
			*w = d->w - 3 * K;
			*h = 10 * K;
			return 1;
	}
	return 0;
}

/* The help box has no kit sprite: a title button face with a '?' glyph. */
static void help_button(BITMAP *b, int x, int y, int active, int pressed) {
	static const char *const q[] = {" ### ", "#   #", "   # ", "  #  ", "     ", "  #  ", NULL};
	int face = pressed ? C_PRESS : active ? C_FACE : C_DARK, pal[1] = {C_INK};
	if (pressed)
		x += K, y += K;
	else {
		fill(b, x + K, y + 7 * K, 7 * K, K, C_INK);
		fill(b, x + 7 * K, y + K, K, 6 * K, C_INK);
	}
	fill(b, x, y, 7 * K, 7 * K, face);
	art(b, q, x + K, y + K / 2 + K / 2, "#", pal);
}

/* Window chrome at any size (rdt_window's structure at 2x). Returns nothing;
 * buttons drawn by the caller. */
static void chrome(BITMAP *b, const DIALOG *d, int active, int collapsed) {
	int x = d->x, y = d->y, w = d->w, h = d->h;
	fill(b, x, y, w, h, active ? C_FACE : C_DARK);
	fill(b, x + K, y + K, w - 2 * K, 10 * K, active ? C_BLUE : C_TITLE_IN);
	if (collapsed || h <= 17 * K + K)
		return;
	fill(b, x + K, y + 16 * K, w - 2 * K, K, C_INK);
	fill(b, x + K, y + 16 * K, K, h - 17 * K, C_INK);
	fill(b, x + 2 * K, y + 17 * K, w - 3 * K, h - 18 * K, active ? C_CREAM : C_PRESS);
}

static void rdt_window(BITMAP *b, DIALOG *d, int pressed) {
	static const int parts[] = {GUI_PART_CLOSE, GUI_PART_ZOOM, GUI_PART_MAXIMIZE, GUI_PART_COLLAPSE,
	                            GUI_PART_MINIMIZE, GUI_PART_HELP};
	int active = !(d->flags & D_INACTIVE), collapsed = d->d2 > 0, x, y, w, h;
	int left = d->x + d->w - K; /* left edge of the button row */
	chrome(b, d, active, collapsed);
	for (int i = 0; i < 6; i++) {
		if (!rdt_window_part(d, parts[i], &x, &y, &w, &h))
			continue;
		left = MIN(left, x);
		int on = pressed == parts[i];
		if (parts[i] == GUI_PART_HELP) {
			help_button(b, x, y, active, on);
			continue;
		}
		int kind = parts[i] == GUI_PART_CLOSE ? 2 : (parts[i] == GUI_PART_ZOOM || parts[i] == GUI_PART_MAXIMIZE) ? 1 : 0;
		ui_draw(b, spr[S_TB_FIRST + (active ? 0 : 6) + kind * 2 + on], x, y);
	}
	if (d->dp) {
		clip_to(b, d->x + 3 * K, d->y + K, left - d->x - 5 * K, 10 * K);
		title_text(b, d->dp, d->x + 3 * K, d->y + 2 * K, active ? C_CREAM : C_PRESS, active ? C_FACE : C_DARK);
		unclip(b);
	}
	if (collapsed)
		return;
	if (rdt_window_part(d, GUI_PART_INFO, &x, &y, &w, &h)) {
		/* info line: a grey strip like the band's lower part */
		fill(b, x, y, w, h, C_FACE);
		fill(b, x, y + h - K, w, K, C_INK);
		clip_to(b, x, y, w, h);
		gui_font_text(b, gf(GUI_FONT_CONTROL), d->dp2, x + 3 * K, y + (h - K - INK_H) / 2, C_INK);
		unclip(b);
	}
	if (rdt_window_part(d, GUI_PART_GROW, &x, &y, &w, &h)) {
		/* sizer (no kit art): three ink ridges in the corner, kit line width */
		for (int i = 0; i < 3; i++)
			for (int j = 0; j <= 2 * i + 1; j++)
				fill(b, x + w - (2 * i + 2) * K + j * K, y + h - K - j * K, K, K, C_INK);
	}
}

/* Dialog frame: the kit's Dialog_* windows (a window with no title buttons). */
static void rdt_dialog_frame(BITMAP *b, DIALOG *d) {
	chrome(b, d, TRUE, FALSE);
	if (d->dp && ugetc(d->dp)) {
		clip_to(b, d->x + 3 * K, d->y + K, d->w - 6 * K, 10 * K);
		title_text(b, d->dp, d->x + 3 * K, d->y + 2 * K, C_CREAM, C_FACE);
		unclip(b);
	}
}

/* Status bar (no kit art): the grey strip of the window band, with an ink
 * line on top and ink separators. */
static void rdt_statusbar(BITMAP *b, DIALOG *d) {
	char buf[256], *f, *last;
	int x = d->x + 3 * K, ty = d->y + K + (d->h - K - INK_H) / 2;
	fill(b, d->x, d->y, d->w, d->h, C_FACE);
	fill(b, d->x, d->y, d->w, K, C_INK);
	if (!d->dp)
		return;
	ustrzcpy(buf, sizeof(buf), d->dp);
	clip_to(b, d->x, d->y, d->w, d->h);
	for (f = ustrtok_r(buf, "\t", &last); f; f = ustrtok_r(NULL, "\t", &last)) {
		if (x > d->x + 3 * K) {
			fill(b, x, d->y + 3 * K, K, d->h - 5 * K, C_INK);
			x += 5 * K;
		}
		x += gui_font_text(b, gf(GUI_FONT_CONTROL), f, x, ty, ink(d)) + 3 * K;
	}
	unclip(b);
}

/* ── menus (no kit art) ───────────────────────────────────────────────── */

/* Bar: the grey window strip with an ink line underneath. */
static void rdt_menu_bar(BITMAP *b, int x, int y, int w, int h) {
	fill(b, x, y, w, h - K, C_FACE);
	fill(b, x, y + h - K, w, K, C_INK);
}

/* Pop-up: cream like a window, ink frame and the buttons' ink drop shadow. */
static void rdt_menu_popup(BITMAP *b, int x, int y, int w, int h) {
	fill(b, x, y, w - K, h - K, C_CREAM);
	frame(b, x, y, w - K, h - K, C_INK);
	fill(b, x + w - K, y + K, K, h - K, C_INK);
	fill(b, x + K, y + h - K, w - 2 * K, K, C_INK);
}

static char *split_tab(const char *s, char **tok1, char **tok2) {
	char *buf = _al_ustrdup(s), *last;
	*tok1 = ustrtok_r(buf, "\t", &last);
	*tok2 = ustrtok_r(NULL, "", &last);
	return buf;
}

/* Items: the selection is the kit's blue with cream text (as a title band),
 * the check mark is Icon_Check, disabled text the inactive grey. */
static void rdt_menu_item(BITMAP *b, MENU *m, int x, int y, int w, int h, int bar, int sel) {
	int dis = m->flags & D_DISABLED;
	int bg = sel ? C_BLUE : bar ? C_FACE : C_CREAM;
	int fg = dis ? (sel ? C_FACE : bar ? C_DARK : C_PRESS) : sel ? C_CREAM : C_INK;
	int ty = y + (h - INK_H) / 2;
	char *buf, *tok1, *tok2;

	fill(b, x, y, w, h, bg);
	if (!ugetc(m->text)) { /* separator: a grey kit line */
		fill(b, x + 2 * K, y + h / 2 - K / 2, w - 4 * K, K, C_FACE);
		return;
	}
	buf = split_tab(m->text, &tok1, &tok2);
	clip_to(b, x, y, w, h);
	if (bar) {
		if (tok1)
			text_amp(b, GUI_FONT_MENU, tok1, x + M.menu_bar_pad / 2, ty, fg);
	} else {
		if (tok1)
			text_amp(b, GUI_FONT_MENU, tok1, x + 11 * K, ty, fg);
		if (tok2)
			text_amp(b, GUI_FONT_MENU, tok2, x + w - text_w(GUI_FONT_MENU, tok2) - 5 * K, ty, fg);
		if (m->flags & D_SELECTED)
			ui_draw(b, spr[S_ICON_CHECK], x + K, y + (h - spr[S_ICON_CHECK]->h) / 2);
		if (m->child)
			tri(b, x + w - 5 * K, y + (h - 5 * K) / 2, 3, 3, fg);
	}
	unclip(b);
	free(buf);
}

/* ── buttons ──────────────────────────────────────────────────────────── */

/* Background behind a button: its bottom-left kit pixel is never drawn on. */
static int button_bg(BITMAP *b, const DIALOG *d) { return under(b, d->x, d->y + d->h - 1); }

/* Face of a push button; returns the face rectangle and draws the default
 * ring (no kit art: an ink line inside the face) and focus (blue ring). */
static void button_face(BITMAP *b, DIALOG *d, int *fx, int *fy, int *fw, int *fh) {
	int sel = d->flags & D_SELECTED, dis = disabled(d);
	kit_button(b, d->x, d->y, d->w, d->h, sel, sel ? C_PRESS : C_FACE, dis ? C_DARK : C_INK, button_bg(b, d), fx,
	           fy, fw, fh);
	int in = 0;
	if (d->flags & D_DEFAULT) {
		frame(b, *fx, *fy, *fw, *fh, dis ? C_DARK : C_INK);
		in = K;
	}
	if ((d->flags & D_GOTFOCUS) && !dis)
		frame(b, *fx + in + K, *fy + in + K, *fw - 2 * in - 2 * K, *fh - 2 * in - 2 * K, C_BLUE);
}

/* Label colour on a button face: grey when disabled (lighter on the pressed
 * face, which is that grey). */
static int button_ink(const DIALOG *d) {
	return !disabled(d) ? C_INK : (d->flags & D_SELECTED) ? C_FACE : C_PRESS;
}

static void rdt_button(BITMAP *b, DIALOG *d) {
	int fx, fy, fw, fh;
	button_face(b, d, &fx, &fy, &fw, &fh);
	if (d->dp) {
		int tw = text_w(GUI_FONT_CONTROL, d->dp);
		clip_to(b, fx, fy, fw, fh);
		text_amp(b, GUI_FONT_CONTROL, d->dp, fx + (fw - tw) / 2, fy + (fh - INK_H + 1) / 2, button_ink(d));
		unclip(b);
	}
}

static void rdt_icon_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int fx, fy, fw, fh;
	button_face(b, d, &fx, &fy, &fw, &fh);
	int lw = d->dp2 ? text_w(GUI_FONT_CONTROL, d->dp2) + 2 * K : 0, iw = icon ? icon->w : 0;
	int x = fx + (fw - iw - lw) / 2;
	clip_to(b, fx, fy, fw, fh);
	if (icon) {
		ui_draw(b, icon, x, fy + (fh - icon->h) / 2);
		if (disabled(d))
			wash(b, x, fy + (fh - icon->h) / 2, icon->w, icon->h);
	}
	if (d->dp2)
		gui_font_text(b, gf(GUI_FONT_CONTROL), d->dp2, x + iw + 2 * K, fy + (fh - INK_H) / 2, button_ink(d));
	unclip(b);
}

/* Bevel button: Button_Square_Light_Big at any size, icon above the label. */
static void rdt_bevel_button(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp2;
	int fx, fy, fw, fh;
	button_face(b, d, &fx, &fy, &fw, &fh);
	int ty = fy + (fh - INK_H) / 2;
	clip_to(b, fx, fy, fw, fh);
	if (icon) {
		int iy = fy + (fh - icon->h - (d->dp ? TEXT_H + K : 0)) / 2;
		ui_draw(b, icon, fx + (fw - icon->w) / 2, iy);
		if (disabled(d))
			wash(b, fx + (fw - icon->w) / 2, iy, icon->w, icon->h);
		ty = iy + icon->h + 2 * K;
	}
	if (d->dp)
		text_amp(b, GUI_FONT_CONTROL, d->dp, fx + (fw - text_w(GUI_FONT_CONTROL, d->dp)) / 2, ty, button_ink(d));
	unclip(b);
}

/* Labels of check boxes, radios and switches may run into the gap to the
 * next control: the kit's 6x6 font at 2x is wide. */
#define LABEL_SPILL (M.spacing - 1)

/* Blue focus ring around a label at (x, y) of width w. */
static void label_focus(BITMAP *b, int x, int y, int w) { frame(b, x - 2 * K, y - 2 * K, w + 4 * K, INK_H + 4 * K, C_BLUE); }

/* Switch (no kit art): an ink pill (PillH_Med_B) turning blue (PillH_Med_Bl)
 * when on, with a cream pill knob. */
static void rdt_switch(BITMAP *b, DIALOG *d) {
	int on = d->flags & D_SELECTED, dis = disabled(d);
	int ph = 8 * K, pw = 14 * K, py = d->y + (d->h - ph) / 2;
	fill(b, d->x, d->y, d->w, d->h, under(b, d->x, d->y));
	pill(b, d->x, py, pw, ph, dis ? C_PRESS : on ? C_BLUE : C_INK);
	pill(b, d->x + (on ? pw - 7 * K : K), py + K, 6 * K, 6 * K, dis ? C_FACE : C_CREAM);
	if (d->dp) {
		int tx = d->x + pw + 3 * K, ty = d->y + (d->h - INK_H) / 2;
		clip_to(b, d->x, d->y, d->w + LABEL_SPILL, d->h);
		int tw = text_amp(b, GUI_FONT_CONTROL, d->dp, tx, ty, ink(d));
		if (d->flags & D_GOTFOCUS)
			label_focus(b, tx, ty, tw);
		unclip(b);
	}
}

/* d_icon_proc: Allegro's bitmap button (stretched image, pushed by d1). */
static void rdt_icon(BITMAP *b, DIALOG *d) {
	BITMAP *img = d->dp;
	int depth = 0;
	if (d->dp2 && (d->flags & D_SELECTED))
		img = d->dp2;
	else if (d->flags & D_SELECTED)
		depth = d->d1 > 0 ? d->d1 : K;
	if (d->dp3 && disabled(d))
		img = d->dp3;
	if (depth) {
		fill(b, d->x, d->y, d->w, depth, button_bg(b, d));
		fill(b, d->x, d->y, depth, d->h, button_bg(b, d));
	}
	if (img)
		stretch_blit(img, b, 0, 0, img->w - depth, img->h - depth, d->x + depth, d->y + depth, d->w - depth,
		             d->h - depth);
	if ((d->flags & D_GOTFOCUS) && !(d->flags & D_SELECTED))
		frame(b, d->x, d->y, d->w, d->h, C_BLUE);
}

/* ── choices ──────────────────────────────────────────────────────────── */

/* Check box: Checkbox_Small_Check / _Empty; mixed = the empty box with a
 * green dash (the check mark's green); disabled = washed out. */
static void rdt_check(BITMAP *b, DIALOG *d) {
	int bs = 8 * K, by = d->y + (d->h - bs) / 2, ty = d->y + (d->h - INK_H) / 2;
	int tw = d->dp ? text_w(GUI_FONT_CONTROL, d->dp) : 0;
	int bx = d->d1 ? d->x : d->x + 2 * K + tw + 2 * K;
	int tx = d->d1 ? d->x + bs + 2 * K : d->x + 2 * K;
	fill(b, d->x, d->y, d->w, d->h, under(b, d->x, d->y));
	int on = (d->flags & D_SELECTED) && !(d->flags & D_MIXED);
	ui_draw(b, spr[on ? S_CHECK_ON : S_CHECK_OFF], bx, by);
	if (d->flags & D_MIXED)
		fill(b, bx + 2 * K, by + 3 * K + K / 2, 4 * K, K, C_GREEN);
	if (disabled(d))
		wash(b, bx, by, bs, bs);
	else if (d->flags & D_GOTFOCUS) /* focus: the box frame turns blue, like a field's */
		frame(b, bx, by, bs, bs, C_BLUE);
	if (d->dp) {
		clip_to(b, d->x, d->y, d->w + LABEL_SPILL, d->h);
		text_amp(b, GUI_FONT_CONTROL, d->dp, tx, ty, ink(d));
		unclip(b);
	}
}

/* Radio: the kit's small lamps (Radio_Small_ToogleOn / _ToogleOff /
 * _Disabled). */
static void rdt_radio(BITMAP *b, DIALOG *d) {
	int bs = 8 * K, by = d->y + (d->h - bs) / 2, ty = d->y + (d->h - INK_H) / 2, tx = d->x + bs + 2 * K;
	fill(b, d->x, d->y, d->w, d->h, under(b, d->x, d->y));
	ui_draw(b, spr[disabled(d) ? S_RADIO_DIS : (d->flags & D_SELECTED) ? S_RADIO_ON : S_RADIO_OFF], d->x, by);
	if (disabled(d) && !(d->flags & D_SELECTED))
		wash(b, d->x, by, bs, bs);
	else if ((d->flags & D_GOTFOCUS) && !disabled(d))
		frame(b, d->x, by, bs, bs, C_BLUE);
	if (d->dp) {
		clip_to(b, d->x, d->y, d->w + LABEL_SPILL, d->h);
		text_amp(b, GUI_FONT_CONTROL, d->dp, tx, ty, ink(d));
		unclip(b);
	}
}

/* Field: InputField's ink frame on cream; focused fields get a blue frame. */
static void field(BITMAP *b, int x, int y, int w, int h, int flags) {
	fill(b, x + K, y + K, w - 2 * K, h - 2 * K, (flags & D_DISABLED) ? C_FACE : C_CREAM);
	frame(b, x, y, w, h, (flags & D_GOTFOCUS) ? C_BLUE : (flags & D_DISABLED) ? C_PRESS : C_INK);
}

/* Pop-up (no kit art): an input field followed by the kit's Scrollbar1_Down
 * arrow as its drop button; open = blue selection. */
static void rdt_popup(BITMAP *b, DIALOG *d, const char *text) {
	BITMAP *arrow = spr[S_SCROLL_DOWN];
	int aw = arrow->w, ax = d->x + d->w - aw, sel = d->flags & D_SELECTED;
	int fw = d->w - aw + K;
	field(b, d->x, d->y, fw, d->h, d->flags & ~D_GOTFOCUS);
	if (sel)
		fill(b, d->x + K, d->y + K, fw - 2 * K, d->h - 2 * K, C_BLUE);
	else if (d->flags & D_GOTFOCUS)
		frame(b, d->x + K, d->y + K, fw - 2 * K, d->h - 2 * K, C_BLUE);
	clip_to(b, d->x + 2 * K, d->y, fw - 4 * K, d->h);
	gui_theme_text_fit(b, GUI_FONT_CONTROL, text, d->x + 3 * K, d->y + (d->h - INK_H) / 2, fw - 5 * K,
	                   sel ? C_CREAM : ink(d));
	unclip(b);
	int ay = d->y + (d->h - arrow->h) / 2;
	fill(b, ax + K, ay + K, aw - 2 * K, arrow->h - 2 * K, sel ? C_BLUE : C_CREAM);
	clip_to(b, ax, d->y, aw, d->h);
	ui_draw(b, arrow, ax, ay);
	unclip(b);
	if (disabled(d))
		wash(b, ax, d->y, aw, d->h);
}

/* Stepper (no kit art): a field with the value and a column of two cells
 * framed like the kit Slider's -/+ cells, "+" over "-" (the proc steps up
 * in the upper half, down in the lower half). Pressed cell = blue. */
static void rdt_stepper(BITMAP *b, DIALOG *d, int pressed) {
	char buf[32];
	int sw = M.stepper_w, ax = d->x + d->w - sw, mid = d->y + d->h / 2;
	int c = ink(d);
	field(b, d->x, d->y, d->w - sw + K, d->h, d->flags);
	/* the two cells */
	for (int i = 0; i < 2; i++) {
		int cy = i ? mid - K : d->y, ch = i ? d->y + d->h - (mid - K) : mid - d->y + K / 2;
		int on = pressed == i + 1;
		fill(b, ax + K, cy + K, sw - 2 * K, ch - 2 * K, on ? C_BLUE : C_CREAM);
		frame(b, ax, cy, sw, ch, disabled(d) ? C_PRESS : C_INK);
		int g = on ? C_CREAM : c, gx = ax + (sw - 5 * K) / 2, gy = cy + (ch - 5 * K) / 2;
		fill(b, gx, gy + 2 * K, 5 * K, K, g);
		if (i == 0)
			fill(b, gx + 2 * K, gy, K, 5 * K, g);
	}
	snprintf(buf, sizeof(buf), "%d", d->d2);
	gui_font_text(b, gf(GUI_FONT_CONTROL), buf, ax - 3 * K - text_w(GUI_FONT_CONTROL, buf),
	              d->y + (d->h - INK_H) / 2, c);
}

/* ── text ─────────────────────────────────────────────────────────────── */

/* Labels in ink; the title role uses the kit's title font with its grey
 * shade, embossed in ink. */
static void rdt_text(BITMAP *b, DIALOG *d, int align, int role) {
	if (!d->dp)
		return;
	int title = role == GUI_FONT_TITLE;
	int w = title ? text_length(font_title_light, d->dp) - K : text_w(role, d->dp);
	int x = align == 1 ? d->x + (d->w - w) / 2 : align == 2 ? d->x + d->w - w : d->x;
	if (title)
		title_text(b, d->dp, x, d->y, ink(d), disabled(d) ? C_FACE : C_FACE);
	else
		text_amp(b, role, d->dp, x, d->y, ink(d));
}

/* Edit: InputField with the kit's blue caret (demo4's "pLayer one|"). */
static void rdt_edit(BITMAP *b, DIALOG *d, int first, int caret) {
	char pw[512];
	const char *s = gui_edit_text(d, pw, sizeof(pw));
	const GUI_FONT *f = gf(GUI_FONT_CONTROL);
	int x = d->x + M.edit_pad, ty = d->y + (d->h - INK_H) / 2;
	field(b, d->x, d->y, d->w, d->h, d->flags);
	clip_to(b, d->x + 2 * K, d->y + K, d->w - 4 * K, d->h - 2 * K);
	if (!ugetc(s) && d->dp2 && !(d->flags & D_GOTFOCUS)) {
		gui_theme_text_fit(b, GUI_FONT_CONTROL, d->dp2, x, ty, d->w - 2 * M.edit_pad, C_PRESS);
	} else {
		const char *start = s + uoffset(s, first);
		gui_font_text(b, f, start, x, ty, ink(d));
		if (d->flags & D_GOTFOCUS) {
			char buf[512];
			ustrzcpy(buf, sizeof(buf), start);
			usetat(buf, MAX(0, caret - first), 0);
			int cx = x + gui_font_width(f, buf) - (caret > first ? K / 2 : K);
			fill(b, MAX(cx, d->x + 2 * K), ty - K, K, INK_H + 2 * K, C_BLUE);
		}
	}
	unclip(b);
}

/* ── scroll bars and lists ────────────────────────────────────────────── */

/* Scroll bar: Scrollbar1_Up / _Down arrows, the track's two ink lines, and
 * a pill thumb (PillV_Long_B / PillH_Long_B; no kit art) that turns blue
 * when pressed or focused. Pressed arrows fill blue. */
static void rdt_scrollbar(BITMAP *b, int x, int y, int w, int h, int vert, int total, int visible, int offset,
                         int flags, int pressed) {
	BITMAP *a1 = spr[vert ? S_SCROLL_UP : S_SCROLL_LEFT], *a2 = spr[vert ? S_SCROLL_DOWN : S_SCROLL_RIGHT];
	int dis = flags & D_DISABLED, line = dis ? C_PRESS : C_INK;
	int al = M.scroll_arrow, pos, size;
	int len = vert ? h : w, tlen = len - 2 * al - 1;
	clip_to(b, x, y, w, h);
	if (vert) {
		int cx = x + (w - a1->w) / 2;
		fill(b, cx + K, y, a1->w - 2 * K, h, C_CREAM);
		fill(b, cx, y, K, h, line);
		fill(b, cx + a1->w - K, y, K, h, line);
		if (pressed == GUI_SB_ARROW1)
			fill(b, cx + K, y + K, a1->w - 2 * K, al - 2 * K, C_BLUE);
		if (pressed == GUI_SB_ARROW2)
			fill(b, cx + K, y + h - al + K, a1->w - 2 * K, al - 2 * K, C_BLUE);
		ui_draw(b, a1, cx, y);
		ui_draw(b, a2, cx, y + h - a2->h);
		if (tlen > 0 && total > visible) {
			gui_scrollbar_thumb(tlen, total, MIN(visible, total), offset, &pos, &size);
			pill(b, cx + 2 * K, y + al + pos, a1->w - 4 * K, MAX(size, 4 * K),
			     (pressed == GUI_SB_THUMB || (flags & D_GOTFOCUS)) ? C_BLUE : line);
		}
	} else {
		int cy = y + (h - a1->h) / 2;
		fill(b, x, cy + K, w, a1->h - 2 * K, C_CREAM);
		fill(b, x, cy, w, K, line);
		fill(b, x, cy + a1->h - K, w, K, line);
		if (pressed == GUI_SB_ARROW1)
			fill(b, x + K, cy + K, al - 2 * K, a1->h - 2 * K, C_BLUE);
		if (pressed == GUI_SB_ARROW2)
			fill(b, x + w - al + K, cy + K, al - 2 * K, a1->h - 2 * K, C_BLUE);
		ui_draw(b, a1, x, cy);
		ui_draw(b, a2, x + w - a2->w, cy);
		if (tlen > 0 && total > visible) {
			gui_scrollbar_thumb(tlen, total, MIN(visible, total), offset, &pos, &size);
			pill(b, x + al + pos, cy + 2 * K, MAX(size, 4 * K), a1->h - 4 * K,
			     (pressed == GUI_SB_THUMB || (flags & D_GOTFOCUS)) ? C_BLUE : line);
		}
	}
	if (dis)
		wash(b, x, y, w, h);
	unclip(b);
}

/* Frame of a list-like widget, with the scroll bar sharing its right edge. */
static void list_frame(BITMAP *b, DIALOG *d, int bar, int total, int visible, int offset) {
	frame(b, d->x, d->y, d->w, d->h, (d->flags & D_GOTFOCUS) ? C_BLUE : disabled(d) ? C_PRESS : C_INK);
	if (bar)
		rdt_scrollbar(b, d->x + d->w - M.scroll_w, d->y, M.scroll_w, d->h, TRUE, total, visible, offset,
		             d->flags & D_DISABLED, GUI_SB_NONE);
}

/* List rows (no kit art): the current row is the kit's blue with cream text,
 * other selected rows the frame grey. */
static void rdt_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int rh = M.row_h, x = d->x + K, w = d->w - 2 * K - (l->bar ? M.scroll_w - K : 0);
	fill(b, x, d->y + K, w, d->h - 2 * K, C_CREAM);
	clip_to(b, x, d->y + K, w, d->h - 2 * K);
	for (int i = 0; i < l->rows && l->offset + i < l->size; i++) {
		int idx = l->offset + i, y = d->y + M.list_pad + i * rh;
		int cur = idx == l->current, sel = l->sel ? l->sel[idx] : cur;
		int bg = (sel && cur) || (!l->sel && cur) ? C_BLUE : sel ? C_FACE : C_CREAM;
		int fg = bg == C_BLUE ? C_CREAM : ink(d);
		fill(b, x, y, w, rh, bg);
		gui_theme_text_fit(b, GUI_FONT_CONTROL, l->text(idx, NULL), x + 3 * K, y + (rh - INK_H) / 2,
		                   w - 5 * K, fg);
		if (cur && l->sel && !sel)
			frame(b, x, y, w, rh, C_BLUE);
	}
	unclip(b);
	list_frame(b, d, l->bar, l->size, l->rows, l->offset);
}

/* Tree (no kit art): list rows with ink disclosure triangles in the kit's
 * scroll-arrow weight; the current item's label is highlighted. */
static void rdt_tree(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int rh = M.row_h, x0 = d->x + K, w = d->w - 2 * K - (l->bar ? M.scroll_w - K : 0);
	fill(b, x0, d->y + K, w, d->h - 2 * K, C_CREAM);
	clip_to(b, x0, d->y + K, w, d->h - 2 * K);
	for (int i = 0; i < l->rows && l->offset + i < l->size; i++) {
		int idx = l->offset + i, y = d->y + M.list_pad + i * rh;
		GUI_ITEM *it = l->item(idx, NULL);
		int tx = d->x + M.list_pad + it->depth * M.tree_indent;
		int dis = disabled(d) || (it->flags & GUI_ITEM_DISABLED);
		if (it->flags & GUI_ITEM_PARENT) {
			if (it->flags & GUI_ITEM_EXPANDED)
				tri(b, tx + 2 * K, y + (rh - 3 * K) / 2, 3, 1, dis ? C_PRESS : C_INK);
			else
				tri(b, tx + 3 * K, y + (rh - 5 * K) / 2, 3, 3, dis ? C_PRESS : C_INK);
		}
		tx += M.tree_indent;
		if (it->icon) {
			ui_draw(b, it->icon, tx, y + (rh - it->icon->h) / 2);
			tx += it->icon->w + 2 * K;
		}
		int tw = MIN(text_w(GUI_FONT_CONTROL, it->text), d->x + d->w - tx - 3 * K);
		int cur = idx == l->current;
		if (cur)
			fill(b, tx - 2 * K, y, tw + 4 * K, rh, C_BLUE);
		gui_theme_text_fit(b, GUI_FONT_CONTROL, it->text, tx, y + (rh - INK_H) / 2, tw + K,
		                   cur ? C_CREAM : dis ? C_PRESS : C_INK);
	}
	unclip(b);
	list_frame(b, d, l->bar, l->size, l->rows, l->offset);
}

/* Icon list (no kit art): rd_file_icon's layout (icon, label underneath) on
 * the surface below it, so it turns grey in an inactive window like the
 * kit's Files window; selection = blue label, icon dithered blue. */
static void rdt_icon_list(BITMAP *b, DIALOG *d, const GUI_LIST *l) {
	int cw = M.icon_cell_w, ch = M.icon_cell_h;
	int cols = MAX(1, (d->w - 2 * M.list_pad - M.scroll_w) / cw);
	int rows = l->rows, total_rows = (l->size + cols - 1) / cols, bar = total_rows > rows;
	int bg = under(b, d->x, d->y);
	if (bg != C_PRESS)
		bg = C_CREAM;
	int ox = d->x + M.list_pad + (d->w - 2 * M.list_pad - (bar ? M.scroll_w : 0) - cols * cw) / 2;
	fill(b, d->x, d->y, d->w, d->h, bg);
	clip_to(b, d->x, d->y, d->w - (bar ? M.scroll_w : 0), d->h);
	for (int r = 0; r < rows + 1; r++)
		for (int c = 0; c < cols; c++) {
			int i = (l->offset + r) * cols + c;
			if (i >= l->size)
				break;
			GUI_ITEM *it = l->item(i, NULL);
			int x = ox + c * cw, y = d->y + M.list_pad + r * ch;
			int sel = l->sel ? l->sel[i] : (i == l->current), dis = it->flags & GUI_ITEM_DISABLED;
			int ty = y + 2 * K;
			if (it->icon) {
				int ix = x + (cw - it->icon->w) / 2;
				ui_draw(b, it->icon, ix, ty);
				if (sel)
					for (int yy = 0; yy < it->icon->h; yy++)
						for (int xx = (yy & 1); xx < it->icon->w; xx += 2)
							if (geta32(getpixel(it->icon, xx, yy)) > 128)
								putpixel(b, ix + xx, ty + yy, C_BLUE);
				if (dis)
					gui_blend_rect(b, ix, ty, ix + it->icon->w - 1, ty + it->icon->h - 1, bg, 140);
				ty += it->icon->h + 2 * K;
			}
			int tw = MIN(text_w(GUI_FONT_CONTROL, it->text), cw - 2 * K), tx = x + (cw - tw) / 2;
			if (sel)
				fill(b, tx - 2 * K, ty - K, tw + 4 * K, INK_H + 2 * K, C_BLUE);
			gui_theme_text_fit(b, GUI_FONT_CONTROL, it->text, tx, ty, cw - 2 * K,
			                   sel ? C_CREAM : dis ? (bg == C_PRESS ? C_FACE : C_PRESS) : C_INK);
			if (i == l->current && (d->flags & D_GOTFOCUS) && !sel)
				label_focus(b, tx, ty, tw);
		}
	unclip(b);
	if (bar)
		rdt_scrollbar(b, d->x + d->w - M.scroll_w, d->y, M.scroll_w, d->h, TRUE, total_rows, rows, l->offset,
		             d->flags & D_DISABLED, GUI_SB_NONE);
}

static void rdt_textbox(BITMAP *b, DIALOG *d, int lines, int offset, int rows) {
	int bar = lines > rows;
	int tw = d->w - (bar ? M.scroll_w - K : 0);
	fill(b, d->x + K, d->y + K, tw - 2 * K, d->h - 2 * K, C_CREAM);
	clip_to(b, d->x + K, d->y + K, tw - 2 * K, d->h - 2 * K);
	gui_wrap_text_ex(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, tw, d->h, offset, ink(d), !(d->flags & D_SELECTED),
	              TRUE, M.row_h);
	unclip(b);
	list_frame(b, d, bar, lines, rows, offset);
}

/* ── ranges ───────────────────────────────────────────────────────────── */

/* Slider: MediaPlayer_VolumeBar (a 2 kit px ink line) with its round
 * handle; the part before the handle is the kit's blue fill (Slider_50%).
 * Focus turns the handle's centre blue. */
static void rdt_slider(BITMAP *b, DIALOG *d, int slp, int hh, int vert) {
	BITMAP *han = d->dp ? (BITMAP *)d->dp : spr[S_VOLUME_HANDLE];
	int line = disabled(d) ? C_PRESS : C_INK, hx, hy;
	fill(b, d->x, d->y, d->w, d->h, under(b, d->x, d->y));
	if (vert) {
		int cx = d->x + d->w / 2 - K;
		hy = d->y + d->h - hh - slp;
		hx = d->x + (d->w - han->w) / 2;
		fill(b, cx, d->y + hh / 2, 2 * K, d->h - hh, line);
		if (!disabled(d))
			fill(b, cx, hy + hh / 2, 2 * K, d->y + d->h - hh / 2 - (hy + hh / 2), C_BLUE);
	} else {
		int cy = d->y + d->h / 2 - K;
		hx = d->x + slp;
		hy = d->y + (d->h - han->h) / 2;
		fill(b, d->x + hh / 2, cy, d->w - hh, 2 * K, line);
		if (!disabled(d))
			fill(b, d->x + hh / 2, cy, slp, 2 * K, C_BLUE);
	}
	ui_draw(b, han, hx, hy);
	if (!d->dp && (d->flags & D_GOTFOCUS)) {
		fill(b, hx + 2 * K, hy + K, 2 * K, 4 * K, C_BLUE);
		fill(b, hx + K, hy + 2 * K, 4 * K, 2 * K, C_BLUE);
	}
	if (disabled(d))
		wash(b, hx, hy, han->w, han->h);
}

/* Progress: LoadingBar_* (ink frame, LoadingBar_Fill_B), the value centred,
 * ink over the empty part and cream over the fill. Indeterminate (no kit
 * art): blue blocks marching along the bar. */
static void rdt_progress(BITMAP *b, DIALOG *d) {
	char buf[64];
	int x = d->x + K, y = d->y + K, w = d->w - 2 * K, h = d->h - 2 * K;
	fill(b, x, y, w, h, C_CREAM);
	frame(b, d->x, d->y, d->w, d->h, ink(d));
	if (d->d2 < 0) {
		int phase = (int)((gui_time_ms / 60) % 6) * K;
		clip_to(b, x, y, w, h);
		for (int bx = x - 6 * K + phase; bx < x + w; bx += 6 * K)
			fill(b, bx + K, y + K, 4 * K, h - 2 * K, disabled(d) ? C_PRESS : C_BLUE);
		unclip(b);
		return;
	}
	int fillw = w * CLAMP(0, d->d2, MAX(1, d->d1)) / MAX(1, d->d1);
	fill(b, x, y, fillw, h, disabled(d) ? C_PRESS : C_BLUE);
	const char *label = d->dp;
	if (!label) {
		snprintf(buf, sizeof(buf), "%d%%", 100 * CLAMP(0, d->d2, MAX(1, d->d1)) / MAX(1, d->d1));
		label = buf;
	}
	int tx = x + (w - text_w(GUI_FONT_CONTROL, label)) / 2, ty = y + (h - INK_H) / 2;
	clip_to(b, x + fillw, y, w - fillw, h);
	gui_font_text(b, gf(GUI_FONT_CONTROL), label, tx, ty, ink(d));
	clip_to(b, x, y, fillw, h);
	gui_font_text(b, gf(GUI_FONT_CONTROL), label, tx, ty, C_CREAM);
	unclip(b);
}

/* Tabs (no kit art): the selected tab is a title band (blue, cream text),
 * the others grey kit faces one kit pixel lower; all framed in ink above a
 * cream panel. */
static void rdt_tabs(BITMAP *b, DIALOG *d) {
	const char *const *names = d->dp;
	int x, y, w, h, top = d->y + M.tab_h - K;
	fill(b, d->x, top, d->w, d->y + d->h - top, C_CREAM);
	frame(b, d->x, top, d->w, d->y + d->h - top, ink(d));
	for (int i = 0; names && names[i]; i++) {
		if (!gui_tab_rect(d, i, &x, &y, &w, &h))
			break;
		int sel = i == d->d1, dis = disabled(d) || ((d->d2 >> i) & 1);
		int ty = sel ? y : y + 2 * K, tw = w - K;
		if (x + tw > d->x + d->w)
			break;
		fill(b, x, ty, tw, top - ty + (sel ? K : 0), sel ? C_BLUE : C_FACE);
		fill(b, x, ty, tw, K, C_INK);
		fill(b, x, ty, K, top - ty + K, C_INK);
		fill(b, x + tw - K, ty, K, top - ty + K, C_INK);
		int lw = text_w(GUI_FONT_CONTROL, names[i]), lx = x + (tw - lw) / 2;
		int ly = ty + K + (top - ty - K - INK_H) / 2 + (sel ? K / 2 : 0);
		text_amp(b, GUI_FONT_CONTROL, names[i], lx, ly, sel ? C_CREAM : dis ? C_PRESS : C_INK);
		if (sel && (d->flags & D_GOTFOCUS))
			frame(b, x + 2 * K, ty + 2 * K, tw - 4 * K, top - ty - 2 * K, C_CREAM);
	}
}

/* ── images, feedback ─────────────────────────────────────────────────── */

/* Desktop icon: rd_desk_icon (icon, cream label underneath on the desk);
 * selected = blue label, icon dithered blue. */
static void rdt_desktop_icon(BITMAP *b, DIALOG *d) {
	BITMAP *icon = d->dp;
	int sel = d->flags & D_SELECTED, iy = d->y;
	if (icon) {
		int ix = d->x + (d->w - icon->w) / 2;
		ui_draw(b, icon, ix, iy);
		if (sel)
			for (int y = 0; y < icon->h; y++)
				for (int x = (y & 1); x < icon->w; x += 2)
					if (geta32(getpixel(icon, x, y)) > 128)
						putpixel(b, ix + x, iy + y, C_BLUE);
		iy += icon->h + 3 * K;
	}
	if (d->dp2) {
		int tw = text_w(GUI_FONT_CONTROL, d->dp2), tx = d->x + (d->w - tw) / 2;
		clip_to(b, d->x - M.spacing / 2, iy - K, d->w + M.spacing / 2 * 2, INK_H + 2 * K);
		int pad = CLAMP(0, (d->w + M.spacing / 2 * 2 - tw) / 2 - K, 2 * K);
		if (sel)
			fill(b, tx - pad, iy - K, tw + 2 * pad, INK_H + 2 * K, C_BLUE);
		gui_font_text(b, gf(GUI_FONT_CONTROL), d->dp2, tx, iy, disabled(d) ? C_PRESS : C_CREAM);
		unclip(b);
	}
}

/* Tooltip (no kit art): the media player's yellow screen in an ink frame,
 * with the kit buttons' ink drop shadow. */
static void rdt_tooltip(BITMAP *b, DIALOG *d) {
	fill(b, d->x, d->y, d->w - K, d->h - K, C_YELLOW);
	frame(b, d->x, d->y, d->w - K, d->h - K, C_INK);
	fill(b, d->x + d->w - K, d->y + K, K, d->h - K, C_INK);
	fill(b, d->x + K, d->y + d->h - K, d->w - 2 * K, K, C_INK);
	if (d->dp) {
		clip_to(b, d->x + K, d->y + K, d->w - 3 * K, d->h - 3 * K);
		gui_wrap_text(b, GUI_FONT_CONTROL, d->dp, d->x, d->y, d->w - K, d->h, 0, C_INK, TRUE, TRUE);
		unclip(b);
	}
}

/* Alert icons, 16 kit px: note = Icon_LightBulb, info = Icon_Information
 * (kit sprites); caution and stop (no kit art at this size) redraw the
 * kit's Icon_Warning triangle and Icon_Error disc with an ink outline. */
static void rdt_alert_icon(BITMAP *b, int kind, int x, int y) {
	static const char *const caution[] = {
		"       ##       ", "      #yy#      ", "      #yy#      ", "     #yyyy#     ", "     #y##y#     ",
		"    #yy##yy#    ", "    #yy##yy#    ", "   #yyy##yyy#   ", "   #yyy##yyy#   ", "  #yyyyyyyyyy#  ",
		"  #yyyy##yyyy#  ", " #yyyyy##yyyyy# ", " #yyyyyyyyyyyy# ", "#yyyyyyyyyyyyyy#", "################",
		NULL};
	static const char *const stop[] = {
		"     ######     ", "   ##rrrrrr##   ", "  #rrrrrrrrrr#  ", " #rrrrrrrrrrrr# ", " #rr.rrrrrr.rr# ",
		"#rrr..rrrr..rrr#", "#rrrr..rr..rrrr#", "#rrrrr....rrrrr#", "#rrrrrr..rrrrrr#", "#rrrrr....rrrrr#",
		"#rrrr..rr..rrrr#", " #rr..rrrr..rr# ", " #rrrrrrrrrrrr# ", "  #rrrrrrrrrr#  ", "   ##rrrrrr##   ",
		"     ######     ", NULL};
	switch (kind) {
		case GUI_ALERT_CAUTION: {
			int pal[2] = {C_INK, C_YELLOW};
			art(b, caution, x, y + K, "#y", pal);
			break;
		}
		case GUI_ALERT_STOP: {
			int pal[3] = {C_INK, C_RED, C_CREAM};
			art(b, stop, x, y, "#r.", pal);
			break;
		}
		case GUI_ALERT_NOTE: ui_draw(b, spr[S_ICON_BULB], x, y); break;
		default: ui_draw(b, spr[S_ICON_INFO], x, y);
	}
}

/* Cursors: Cursor_Arrow_Light and Cursor_Text_Dark; busy (no kit art) is
 * an hourglass in the cursors' ink and cream. */
static void rdt_cursor(BITMAP *b, int kind, int x, int y) {
	static const char *const busy[] = {
		"#########", "#.......#", " #.....# ", " #.###.# ", "  #.#.#  ", "   #.#   ", "   #.#   ",
		"  #...#  ", " #..#..# ", " #.###.# ", "#.#####.#", "#########", NULL};
	if (kind == GUI_CURSOR_BUSY) {
		int pal[2] = {C_CURSOR, C_CREAM};
		art(b, busy, x - 4 * K, y - 6 * K, "#.", pal);
	} else if (kind == GUI_CURSOR_IBEAM)
		ui_draw(b, spr[S_CURSOR_TEXT], x - spr[S_CURSOR_TEXT]->w / 2, y - spr[S_CURSOR_TEXT]->h / 2);
	else
		ui_draw(b, spr[S_CURSOR_ARROW], x - K, y); /* hot spot: the tip */
}

GUI_THEME gui_theme_retrodesktop = {
	.name = "retrodesktop",
	.title = "Pixel Retro Desktop",
	.load = rdt_load,
	.unload = rdt_unload,
	.clear = rdt_clear,
	.desktop = rdt_desktop,
	.box = rdt_box,
	.shadow_box = rdt_shadow_box,
	.panel = rdt_panel,
	.groupbox = rdt_groupbox,
	.separator = rdt_separator,
	.window = rdt_window,
	.window_part = rdt_window_part,
	.dialog_frame = rdt_dialog_frame,
	.statusbar = rdt_statusbar,
	.menu_bar = rdt_menu_bar,
	.menu_popup = rdt_menu_popup,
	.menu_item = rdt_menu_item,
	.button = rdt_button,
	.toggle = rdt_button,
	.icon = rdt_icon,
	.icon_button = rdt_icon_button,
	.bevel_button = rdt_bevel_button,
	.switch_ = rdt_switch,
	.check = rdt_check,
	.radio = rdt_radio,
	.popup = rdt_popup,
	.stepper = rdt_stepper,
	.text = rdt_text,
	.edit = rdt_edit,
	.textbox = rdt_textbox,
	.list = rdt_list,
	.icon_list = rdt_icon_list,
	.tree = rdt_tree,
	.slider = rdt_slider,
	.scrollbar = rdt_scrollbar,
	.progress = rdt_progress,
	.tabs = rdt_tabs,
	.desktop_icon = rdt_desktop_icon,
	.tooltip = rdt_tooltip,
	.alert_icon = rdt_alert_icon,
	.cursor = rdt_cursor,
};
