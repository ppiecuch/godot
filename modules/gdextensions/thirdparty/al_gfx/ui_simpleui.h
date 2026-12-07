/*
 * ui_simpleui.h - Widgets of the Simple UI v0.5 kit (assets/simpleui/): a
 * smooth mobile-game style of nine-sliced rounded panels and glossy buttons
 * with a darker lip, white vector icons tinted at load time and
 * anti-aliased Fredoka One text.
 *
 * Two sprite sets come from simpleui_assets.h:
 *   - full size, as the pack ships them (demo5's 800x480 game screen);
 *   - "_s" pieces pre-scaled to half size for dense desktop widgets (the
 *     al_gui simpleui theme). Shapes the pack has no sprite for (check
 *     marks, radio dots, knobs, arrows) are drawn with the anti-aliased
 *     helpers at the end, in the pack's colours.
 *
 * Header-only, for 32-bit bitmaps. Call sui_init() once (after
 * set_color_depth(32)), sui_exit() at the end.
 */

#ifndef UI_SIMPLEUI_H
#define UI_SIMPLEUI_H

#include <math.h>
#include <stdio.h>
#include "ui_image.h"
#include "simpleui_assets.h"
#include "simpleui_font_fredoka12.h"
#include "simpleui_font_fredoka14.h"
#include "simpleui_font_fredoka18.h"
#include "simpleui_font_fredoka30.h"

/* ── Palette (sampled from the pack's sprites and sample scene) ────────── */

#define SUI_BG_CENTRE makecol(0x2F, 0x3C, 0x46) /* Samples/Background.png vignette */
#define SUI_BG_EDGE   makecol(0x11, 0x1A, 0x22)
#define SUI_WHITE     makecol(255, 255, 255)
#define SUI_TEXT_DARK makecol(0x3D, 0x52, 0x60)
#define SUI_ICON_DARK makecol(0x55, 0x70, 0x80)
#define SUI_TEAL_DEEP makecol(0x03, 0x47, 0x5C) /* window lip, title shadow */
#define SUI_TEAL      makecol(0x4B, 0x9B, 0xBB) /* window body */
#define SUI_TEAL_DARK makecol(0x3B, 0x7C, 0x96) /* window body, bottom */
#define SUI_TAB_GREY  makecol(0x91, 0xB2, 0xBF) /* inactive tab */
#define SUI_CREAM     makecol(0xE9, 0xE3, 0xD8) /* content panel */
#define SUI_CREAM_D   makecol(0xD9, 0xD0, 0xC1) /* sunken areas on the content panel */
#define SUI_CREAM_DD  makecol(0xC4, 0xB9, 0xA7)
#define SUI_PAPER     makecol(0xF8, 0xF5, 0xEF) /* inside the light frame */
#define SUI_INK       makecol(0x00, 0x00, 0x00) /* frame outline */
#define SUI_GREEN_D   makecol(0x11, 0x63, 0x11) /* button lips */
#define SUI_ORANGE_D  makecol(0x8A, 0x3C, 0x00)
#define SUI_RED_D     makecol(0xAE, 0x04, 0x04)
#define SUI_SKY_D     makecol(0x14, 0x60, 0x91)
#define SUI_SKY       makecol(0x2D, 0xA6, 0xDE)
#define SUI_RED       makecol(0xE5, 0x43, 0x19)
#define SUI_ORANGE    makecol(0xFF, 0x94, 0x01)
#define SUI_GREEN     makecol(0x4C, 0xD1, 0x37)
#define SUI_GREY      makecol(0x9A, 0xA8, 0xB0)
#define SUI_GREY_D    makecol(0x6B, 0x7A, 0x84)
#define SUI_GOLD      makecol(0xFF, 0xC8, 0x3D)

/* ── Sprites ───────────────────────────────────────────────────────────── */

enum {
	/* full size (demo5) */
	SUI_WINDOW, SUI_CONTENT, SUI_BTN_GREEN, SUI_BTN_RED, SUI_BTN_SKY, SUI_BTN_ORANGE, SUI_FRAME_LIGHT,
	SUI_FRAME_DARK, SUI_TAB_ON, SUI_TAB_OFF, SUI_FILL_GREEN, SUI_FILL_ORANGE, SUI_FILL_SKY, SUI_COINS, SUI_GEMS,
	SUI_WOOD, SUI_I_HOME, SUI_I_STORE, SUI_I_TROPHY, SUI_I_GIFT, SUI_I_MUSIC, SUI_I_SOUND, SUI_I_ALARM,
	SUI_I_SETTINGS, SUI_I_CLOSE, SUI_I_PLUS, SUI_I_STAR, SUI_I_STAR_DIM, SUI_I_TOGGLE_ON, SUI_I_TOGGLE_OFF,
	/* half size (dense widgets) */
	SUI_S_BTN_GREEN, SUI_S_BTN_RED, SUI_S_BTN_SKY, SUI_S_BTN_ORANGE, SUI_S_WINDOW, SUI_S_CONTENT,
	SUI_S_FRAME_LIGHT, SUI_S_FRAME_DARK, SUI_S_TAB_ON, SUI_S_TAB_OFF, SUI_S_TOGGLE_ON, SUI_S_TOGGLE_OFF,
	SUI_S_I_CLOSE, SUI_S_I_PLUS, SUI_S_I_SETTINGS, SUI_S_I_HOME, SUI_S_I_ALARM, SUI_S_I_STAR,
	/* derived at load time from the sprites above */
	SUI_S_BTN_GREEN_DOWN, SUI_S_BTN_RED_DOWN, SUI_S_BTN_SKY_DOWN, SUI_S_BTN_ORANGE_DOWN, /* pressed tint */
	SUI_S_BTN_GREEN_HOT, SUI_S_BTN_RED_HOT, SUI_S_BTN_SKY_HOT, SUI_S_BTN_ORANGE_HOT,     /* hover tint */
	SUI_S_BTN_GREY, SUI_S_WINDOW_OFF, SUI_S_TAB_DIS, SUI_S_TOGGLE_DIS, SUI_S_TOGGLE_DIS_ON,
	SUI_SPRITE_COUNT
};

/* Button colours of the pack, for the sui_s_button() family. */
enum { SUI_C_GREEN, SUI_C_RED, SUI_C_SKY, SUI_C_ORANGE, SUI_C_GREY };

/* sui_s_button() states (bit flags) */
#define SUI_PRESSED  0x01
#define SUI_DISABLED 0x02
#define SUI_HOT      0x04

/* derived sprite recipes */
enum { SUI_DERIVE_PRESSED, SUI_DERIVE_HOT, SUI_DERIVE_GREY, SUI_DERIVE_FADE };

static struct {
	int loaded;
	BITMAP *spr[SUI_SPRITE_COUNT];
} sui;

/* tint indices of the white vector icons: -1 keeps colours */
enum { SUI_T_NONE = -1, SUI_T_ICON_DARK, SUI_T_GOLD, SUI_T_GREY, SUI_T_GREEN, SUI_T_WHITE };

static inline BITMAP *sui_derive(BITMAP *src, int recipe) {
	BITMAP *b = create_bitmap_ex(32, src->w, src->h);
	for (int y = 0; y < src->h; y++)
		for (int x = 0; x < src->w; x++) {
			int p = getpixel(src, x, y), a = geta32(p);
			int r = getr32(p), g = getg32(p), bl = getb32(p);
			switch (recipe) {
				case SUI_DERIVE_PRESSED: /* Unity Button "Pressed Color" #C8C8C8 multiply */
					r = r * 200 / 255, g = g * 200 / 255, bl = bl * 200 / 255;
					break;
				case SUI_DERIVE_HOT: /* a little lighter, like the highlighted tint */
					r += (255 - r) / 6, g += (255 - g) / 6, bl += (255 - bl) / 6;
					break;
				case SUI_DERIVE_GREY: { /* a blue-grey button: luminance on the kit's grey */
					int l = (r * 30 + g * 59 + bl * 11) / 100;
					r = 70 + l * 120 / 255, g = 84 + l * 120 / 255, bl = 94 + l * 120 / 255;
					break;
				}
				default: { /* faded: half way to the grey of disabled text, 60% opacity */
					int l = (r * 30 + g * 59 + bl * 11) / 100;
					r = (l + 180) / 2, g = (l + 190) / 2, bl = (l + 196) / 2;
					a = a * 150 / 255;
				}
			}
			putpixel(b, x, y, makeacol32(MIN(r, 255), MIN(g, 255), MIN(bl, 255), a));
		}
	return b;
}

static inline void sui_init(void) {
	static const struct {
		const EmbeddedImage *img;
		int tint;
	} src[SUI_S_BTN_GREEN_DOWN] = {
		{&sui_panel_window, -1},   {&sui_panel_content, -1}, {&sui_btn_green, -1},     {&sui_btn_red, -1},
		{&sui_btn_sky, -1},        {&sui_btn_orange, -1},    {&sui_frame_light, -1},   {&sui_frame_dark, -1},
		{&sui_tab_active, -1},     {&sui_tab_inactive, -1},  {&sui_fill_green, -1},    {&sui_fill_orange, -1},
		{&sui_fill_sky, -1},       {&sui_res_coins, -1},     {&sui_res_gems, -1},      {&sui_res_wood, -1},
		{&sui_icon_home, -1},      {&sui_icon_store, -1},    {&sui_icon_trophy, -1},   {&sui_icon_gift, -1},
		{&sui_icon_musicon, 0},    {&sui_icon_soundon, 0},   {&sui_icon_alarmon, 0},   {&sui_icon_settings, -1},
		{&sui_icon_close, -1},     {&sui_icon_plus, -1},     {&sui_icon_star, 1},      {&sui_icon_star, 2},
		{&sui_icon_toggleon, 3},   {&sui_icon_toggleoff, 2}, {&sui_s_btn_green, -1},   {&sui_s_btn_red, -1},
		{&sui_s_btn_sky, -1},      {&sui_s_btn_orange, -1},  {&sui_s_panel_window, -1}, {&sui_s_panel_content, -1},
		{&sui_s_frame_light, -1},  {&sui_s_frame_dark, -1},  {&sui_s_tab_active, -1},  {&sui_s_tab_inactive, -1},
		{&sui_s_icon_toggleon, 3}, {&sui_s_icon_toggleoff, 2}, {&sui_s_icon_close, -1}, {&sui_s_icon_plus, -1},
		{&sui_s_icon_settings, -1}, {&sui_s_icon_home, -1},  {&sui_icon_alarmon, 4},   {&sui_icon_star, 4},
	};
	if (sui.loaded)
		return;
	int tints[5] = {SUI_ICON_DARK, SUI_GOLD, SUI_GREY, SUI_GREEN, SUI_WHITE};
	for (int i = 0; i < SUI_S_BTN_GREEN_DOWN; i++)
		sui.spr[i] = src[i].tint < 0 ? ui_image_load(src[i].img) : ui_image_load_tinted(src[i].img, tints[src[i].tint]);
	for (int c = 0; c < 4; c++) {
		sui.spr[SUI_S_BTN_GREEN_DOWN + c] = sui_derive(sui.spr[SUI_S_BTN_GREEN + c], SUI_DERIVE_PRESSED);
		sui.spr[SUI_S_BTN_GREEN_HOT + c] = sui_derive(sui.spr[SUI_S_BTN_GREEN + c], SUI_DERIVE_HOT);
	}
	sui.spr[SUI_S_BTN_GREY] = sui_derive(sui.spr[SUI_S_BTN_SKY], SUI_DERIVE_GREY);
	sui.spr[SUI_S_WINDOW_OFF] = sui_derive(sui.spr[SUI_S_WINDOW], SUI_DERIVE_GREY);
	sui.spr[SUI_S_TAB_DIS] = sui_derive(sui.spr[SUI_S_TAB_OFF], SUI_DERIVE_FADE);
	sui.spr[SUI_S_TOGGLE_DIS] = sui_derive(sui.spr[SUI_S_TOGGLE_OFF], SUI_DERIVE_FADE);
	sui.spr[SUI_S_TOGGLE_DIS_ON] = sui_derive(sui.spr[SUI_S_TOGGLE_ON], SUI_DERIVE_FADE);
	sui.loaded = 1;
}

static inline void sui_exit(void) {
	for (int i = 0; i < SUI_SPRITE_COUNT; i++) {
		if (sui.spr[i])
			destroy_bitmap(sui.spr[i]);
		sui.spr[i] = NULL;
	}
	sui.loaded = 0;
}

static inline BITMAP *sui_sprite(int id) { return sui.spr[id]; }
static inline void sui_put(BITMAP *b, int id, int x, int y) { ui_draw(b, sui.spr[id], x, y); }
static inline void sui_put_centred(BITMAP *b, int id, int cx, int cy) {
	sui_put(b, id, cx - sui.spr[id]->w / 2, cy - sui.spr[id]->h / 2);
}

/* ── Text ──────────────────────────────────────────────────────────────── */

/* y of the line top that centres the capitals of f in a band (y, h). */
static inline int sui_text_y(const AAFont *f, int y, int h) {
	const AAGlyph *g = ui_aa_glyph(f, 'H');
	return y + (h - g->h + 1) / 2 - g->yoff;
}

/* ── Full-size pieces (demo5's game screen) ─────────────────────────────── */

/* Radial vignette like the pack's sample background, over (x, y, w, h). */
static inline void sui_backdrop(BITMAP *b, int x0, int y0, int w, int h) {
	int c0 = SUI_BG_CENTRE, c1 = SUI_BG_EDGE;
	float cx = w / 2.0f, cy = h / 2.0f, maxd = sqrtf(cx * cx + cy * cy);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			float t = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)) / maxd;
			t = t * t * (3 - 2 * t); /* smoothstep */
			putpixel(b, x0 + x, y0 + y,
			         makecol((int)(getr(c0) + (getr(c1) - getr(c0)) * t), (int)(getg(c0) + (getg(c1) - getg(c0)) * t),
			                 (int)(getb(c0) + (getb(c1) - getb(c0)) * t)));
		}
}

/* Glossy button: rounded body with a darker 10 px lip at the bottom. */
static inline void sui_button(BITMAP *b, int id, int x, int y, int w, int h) {
	ui_nine_slice(b, sui.spr[id], x, y, w, h, 16, 16, 16, 24);
}

/* White label with a drop shadow, centred on the face above the lip. */
static inline void sui_button_label(BITMAP *b, const AAFont *f, const char *s, int x, int y, int w, int h,
                                    int shadow) {
	int ty = y + (h - 10 - f->height) / 2;
	int tx = x + (w - ui_aa_text_width(f, s)) / 2;
	ui_aa_text_shadow(b, f, s, tx, ty, SUI_WHITE, shadow, 0, 2);
}

/* Square button with a centred icon (the pack's navigation buttons). */
static inline void sui_nav_button(BITMAP *b, int id, int icon, int x, int y) {
	sui_button(b, id, x, y, 64, 68);
	sui_put_centred(b, icon, x + 32, y + 29);
}

/* Frame: light (white field) or dark (translucent black) with a black rim. */
static inline void sui_frame(BITMAP *b, int dark, int x, int y, int w, int h) {
	ui_nine_slice(b, sui.spr[dark ? SUI_FRAME_DARK : SUI_FRAME_LIGHT], x, y, w, h, 12, 12, 12, 12);
}

/* Cream content panel. */
static inline void sui_content(BITMAP *b, int x, int y, int w, int h) {
	ui_nine_slice(b, sui.spr[SUI_CONTENT], x, y, w, h, 16, 16, 16, 16);
}

/* Teal window panel with a centred Fredoka 30 title (NULL: none). */
static inline void sui_window(BITMAP *b, int x, int y, int w, int h, const char *title) {
	ui_nine_slice(b, sui.spr[SUI_WINDOW], x, y, w, h, 16, 16, 16, 20);
	if (title)
		ui_aa_text_shadow(b, &fredoka30, title, x + (w - ui_aa_text_width(&fredoka30, title)) / 2, y + 10, SUI_WHITE,
		                  SUI_TEAL_DEEP, 0, 3);
}

/* Red close button with the cross icon (44x48). */
static inline void sui_close_button(BITMAP *b, int x, int y) {
	sui_button(b, SUI_BTN_RED, x, y, 44, 48);
	sui_put_centred(b, SUI_I_CLOSE, x + 22, y + 19);
}

/* Slanted tab (140x40) with a Fredoka 18 label. */
static inline void sui_tab(BITMAP *b, int x, int y, int active, const char *label) {
	sui_put(b, active ? SUI_TAB_ON : SUI_TAB_OFF, x, y);
	ui_aa_text(b, &fredoka18, label, x + (140 - ui_aa_text_width(&fredoka18, label)) / 2, y + 10,
	           active ? SUI_TEXT_DARK : SUI_WHITE);
}

/* Slider: framed track with a gradient fill at `pct` percent and its value. */
static inline void sui_slider(BITMAP *b, int x, int y, int w, int fill_id, int pct) {
	BITMAP *fill = sui.spr[fill_id];
	sui_frame(b, 0, x, y, w, 30);
	int iw = (w - 8) * pct / 100;
	ui_draw_part_stretched(b, fill, 0, 0, fill->w, fill->h, x + 4, y + 4, iw, 22);
	char s[8];
	snprintf(s, sizeof(s), "%d%%", pct);
	ui_aa_text(b, &fredoka18, s, x + w + 10, y + 4, SUI_TEXT_DARK);
}

/* Resource counter: dark pill, big icon overlapping its left end, value, "+" button. */
static inline void sui_counter(BITMAP *b, int x, int y, int icon, const char *value) {
	sui_frame(b, 1, x + 20, y + 6, 156, 38);
	sui_put(b, icon, x, y);
	ui_aa_text(b, &fredoka18, value, x + 56, y + 14, SUI_WHITE);
	sui_button(b, SUI_BTN_GREEN, x + 146, y + 8, 28, 34);
	sui_put_centred(b, SUI_I_PLUS, x + 160, y + 20);
}

/* ── Anti-aliased shapes (for what the pack has no sprite for) ─────────── */

/* Coverage (0..1) of pixel (px, py) by a rounded rectangle (x, y, w, h, r). */
static inline float sui_round_cov(int px, int py, float x, float y, float w, float h, float r) {
	float hx = w / 2, hy = h / 2;
	r = MIN(r, MIN(hx, hy));
	float qx = fabsf(px + 0.5f - (x + hx)) - (hx - r), qy = fabsf(py + 0.5f - (y + hy)) - (hy - r);
	float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
	float d = sqrtf(ox * ox + oy * oy) + (qx > qy ? (qx < 0 ? qx : 0) : (qy < 0 ? qy : 0)) - r;
	float c = 0.5f - d;
	return c < 0 ? 0 : c > 1 ? 1 : c;
}

/* Rounded rectangle blended in `color` at opacity alpha (0..255). */
static inline void sui_round_fill(BITMAP *b, int x, int y, int w, int h, float r, int color, int alpha) {
	for (int py = y; py < y + h; py++)
		for (int px = x; px < x + w; px++) {
			float c = sui_round_cov(px, py, x, y, w, h, r);
			if (c > 0)
				ui_blend_pixel(b, px, py, color, (int)(c * alpha + 0.5f));
		}
}

/* Rounded outline `t` px thick (the inside stays untouched). */
static inline void sui_round_ring(BITMAP *b, int x, int y, int w, int h, float r, float t, int color, int alpha) {
	for (int py = y; py < y + h; py++)
		for (int px = x; px < x + w; px++) {
			float c = sui_round_cov(px, py, x, y, w, h, r) -
			          sui_round_cov(px, py, x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 0);
			if (c > 0)
				ui_blend_pixel(b, px, py, color, (int)(c * alpha + 0.5f));
		}
}

/* A gradient sprite (the pack's fills) stretched into a rounded rectangle. */
static inline void sui_round_sprite(BITMAP *b, BITMAP *spr, int x, int y, int w, int h, float r, int alpha) {
	if (w <= 0 || h <= 0)
		return;
	for (int py = y; py < y + h; py++) {
		int sy = (py - y) * spr->h / h;
		for (int px = x; px < x + w; px++) {
			float c = sui_round_cov(px, py, x, y, w, h, r);
			if (c > 0) {
				int p = getpixel(spr, (px - x) * spr->w / w, sy);
				ui_blend_pixel(b, px, py, makecol32(getr32(p), getg32(p), getb32(p)), (int)(c * alpha * geta32(p) / 255 + 0.5f));
			}
		}
	}
}

/* Filled disc centred on (cx, cy) (pixel-centre coordinates). */
static inline void sui_disc(BITMAP *b, float cx, float cy, float r, int color, int alpha) {
	for (int py = (int)floorf(cy - r - 1); py <= (int)ceilf(cy + r + 1); py++)
		for (int px = (int)floorf(cx - r - 1); px <= (int)ceilf(cx + r + 1); px++) {
			float d = sqrtf((px + 0.5f - cx) * (px + 0.5f - cx) + (py + 0.5f - cy) * (py + 0.5f - cy));
			float c = r + 0.5f - d;
			if (c > 0)
				ui_blend_pixel(b, px, py, color, (int)((c > 1 ? 1 : c) * alpha + 0.5f));
		}
}

/* Filled polygon (n points, xy pairs), 4x4 supersampled. */
static inline void sui_poly(BITMAP *b, int n, const float *p, int color, int alpha) {
	float x0 = p[0], x1 = p[0], y0 = p[1], y1 = p[1];
	for (int i = 1; i < n; i++) {
		x0 = MIN(x0, p[2 * i]), x1 = MAX(x1, p[2 * i]);
		y0 = MIN(y0, p[2 * i + 1]), y1 = MAX(y1, p[2 * i + 1]);
	}
	for (int py = (int)floorf(y0); py <= (int)ceilf(y1); py++)
		for (int px = (int)floorf(x0); px <= (int)ceilf(x1); px++) {
			int hits = 0;
			for (int sy = 0; sy < 4; sy++)
				for (int sx = 0; sx < 4; sx++) {
					float tx = px + (sx + 0.5f) / 4, ty = py + (sy + 0.5f) / 4;
					int in = 0;
					for (int i = 0, j = n - 1; i < n; j = i++) {
						float xi = p[2 * i], yi = p[2 * i + 1], xj = p[2 * j], yj = p[2 * j + 1];
						if ((yi > ty) != (yj > ty) && tx < (xj - xi) * (ty - yi) / (yj - yi) + xi)
							in = !in;
					}
					hits += in;
				}
			if (hits)
				ui_blend_pixel(b, px, py, color, hits * alpha / 16);
		}
}

/* Thick line with round caps (for ticks and grips). */
static inline void sui_stroke(BITMAP *b, float x0, float y0, float x1, float y1, float r, int color) {
	float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
	for (int py = (int)floorf(MIN(y0, y1) - r - 1); py <= (int)ceilf(MAX(y0, y1) + r + 1); py++)
		for (int px = (int)floorf(MIN(x0, x1) - r - 1); px <= (int)ceilf(MAX(x0, x1) + r + 1); px++) {
			float qx = px + 0.5f - x0, qy = py + 0.5f - y0;
			float t = l2 > 0 ? (qx * dx + qy * dy) / l2 : 0;
			t = t < 0 ? 0 : t > 1 ? 1 : t;
			float ex = qx - t * dx, ey = qy - t * dy;
			float c = r + 0.5f - sqrtf(ex * ex + ey * ey);
			if (c > 0)
				ui_blend_pixel(b, px, py, color, (int)((c > 1 ? 1 : c) * 255));
		}
}

/* Rounded triangle arrow centred on (cx, cy); dir 0 up, 1 down, 2 left, 3 right. */
static inline void sui_arrow(BITMAP *b, float cx, float cy, float size, int dir, int color) {
	float s = size / 2, pts[6];
	static const float shape[4][6] = {{0, -0.6f, 1, 0.5f, -1, 0.5f}, {-1, -0.5f, 1, -0.5f, 0, 0.6f},
	                                  {-0.6f, 0, 0.5f, -1, 0.5f, 1}, {-0.5f, -1, 0.6f, 0, -0.5f, 1}};
	for (int i = 0; i < 6; i += 2) {
		pts[i] = cx + shape[dir][i] * s;
		pts[i + 1] = cy + shape[dir][i + 1] * s;
	}
	sui_poly(b, 3, pts, color, 255);
}

/* Soft drop shadow under a rounded shape. */
static inline void sui_shadow(BITMAP *b, int x, int y, int w, int h, float r, int dy) {
	sui_round_fill(b, x + 1, y + dy, w, h, r, SUI_BG_EDGE, 60);
	sui_round_fill(b, x, y + dy + 1, w, h, r + 1, SUI_BG_EDGE, 40);
}

/* ── Half-size widgets (the al_gui theme) ──────────────────────────────── */

#define SUI_S_LIP 4 /* lip height of the half-size buttons */

/* Glossy button at half size: colour SUI_C_*, state SUI_PRESSED/DISABLED/HOT. */
static inline void sui_s_button(BITMAP *b, int color, int state, int x, int y, int w, int h) {
	int id;
	if ((state & SUI_DISABLED) || color == SUI_C_GREY)
		id = SUI_S_BTN_GREY;
	else if (state & SUI_PRESSED)
		id = SUI_S_BTN_GREEN_DOWN + color;
	else if (state & SUI_HOT)
		id = SUI_S_BTN_GREEN_HOT + color;
	else
		id = SUI_S_BTN_GREEN + color;
	ui_nine_slice(b, sui.spr[id], x, y, w, h, 8, 8, 8, 12);
}

/* Lip colour of a button (label shadows). */
static inline int sui_lip_color(int color) {
	switch (color) {
		case SUI_C_GREEN: return SUI_GREEN_D;
		case SUI_C_RED: return SUI_RED_D;
		case SUI_C_ORANGE: return SUI_ORANGE_D;
		case SUI_C_SKY: return SUI_SKY_D;
		default: return SUI_GREY_D;
	}
}

/* Light (white, black rim) or dark (translucent black) frame at half size. */
static inline void sui_s_frame(BITMAP *b, int dark, int x, int y, int w, int h) {
	ui_nine_slice(b, sui.spr[dark ? SUI_S_FRAME_DARK : SUI_S_FRAME_LIGHT], x, y, w, h, 6, 6, 6, 6);
}

static inline void sui_s_content(BITMAP *b, int x, int y, int w, int h) {
	ui_nine_slice(b, sui.spr[SUI_S_CONTENT], x, y, w, h, 8, 8, 8, 8);
}

/* Teal window panel (inactive: blue-grey) with its 2 px lip. */
static inline void sui_s_window(BITMAP *b, int active, int x, int y, int w, int h) {
	ui_nine_slice(b, sui.spr[active ? SUI_S_WINDOW : SUI_S_WINDOW_OFF], x, y, w, h, 8, 8, 8, 10);
}

/* Slanted tab, 26 px tall: active (cream), inactive (grey-teal) or disabled. */
static inline void sui_s_tab(BITMAP *b, int x, int y, int w, int h, int active, int disabled) {
	int id = active ? SUI_S_TAB_ON : disabled ? SUI_S_TAB_DIS : SUI_S_TAB_OFF;
	ui_nine_slice(b, sui.spr[id], x, y, w, h, 9, 0, 9, 0);
}

/* Gradient fill (SUI_FILL_*) inside a light frame's well. */
static inline void sui_s_fill(BITMAP *b, int fill_id, int x, int y, int w, int h) {
	BITMAP *f = sui.spr[fill_id];
	if (w > 0 && h > 0)
		ui_draw_part_stretched(b, f, 0, 0, f->w, f->h, x, y, w, h);
}

/* Focus ring: 2 px of the sky lip colour, 2 px outside the widget. */
static inline void sui_focus_ring(BITMAP *b, int x, int y, int w, int h, float r) {
	sui_round_ring(b, x - 3, y - 3, w + 6, h + 6, r + 3, 2, SUI_SKY, 230);
}

/* The pack's toggle (on: green, off: grey), 36x36 sprite with a 30x18 pill. */
static inline void sui_s_toggle(BITMAP *b, int x, int y, int on, int disabled) {
	int id = disabled ? (on ? SUI_S_TOGGLE_DIS_ON : SUI_S_TOGGLE_DIS) : on ? SUI_S_TOGGLE_ON : SUI_S_TOGGLE_OFF;
	sui_put(b, id, x, y);
}

/* Check box: the light frame as an 18 px rounded square; checked = green fill
 * with a white tick; mixed = green fill with a white bar. */
static inline void sui_s_check(BITMAP *b, int x, int y, int s, int checked, int mixed, int disabled) {
	if (checked || mixed) {
		sui_round_fill(b, x, y, s, s, 4, disabled ? SUI_GREY_D : SUI_INK, disabled ? 120 : 255);
		sui_round_sprite(b, sui.spr[disabled ? SUI_FILL_SKY : SUI_FILL_GREEN], x + 2, y + 2, s - 4, s - 4, 3,
		                 disabled ? 90 : 255);
		float m = s / 2.0f;
		if (mixed)
			sui_stroke(b, x + s * 0.3f, y + m, x + s * 0.7f, y + m, 1.3f, SUI_WHITE);
		else {
			sui_stroke(b, x + s * 0.27f, y + s * 0.52f, x + s * 0.43f, y + s * 0.68f, 1.3f, SUI_WHITE);
			sui_stroke(b, x + s * 0.43f, y + s * 0.68f, x + s * 0.74f, y + s * 0.33f, 1.3f, SUI_WHITE);
		}
	} else if (disabled) {
		sui_round_fill(b, x, y, s, s, 4, SUI_GREY, 255);
		sui_round_fill(b, x + 2, y + 2, s - 4, s - 4, 3, SUI_CREAM, 255);
	} else
		ui_nine_slice(b, sui.spr[SUI_S_FRAME_LIGHT], x, y, s, s, 6, 6, 6, 6);
}

/* Radio: a light-frame disc; selected = green gradient dot. */
static inline void sui_s_radio(BITMAP *b, int x, int y, int s, int on, int disabled) {
	float c = s / 2.0f, r = s / 2.0f - 0.5f;
	sui_disc(b, x + c, y + c, r, disabled ? SUI_GREY : SUI_INK, 255);
	sui_disc(b, x + c, y + c, r - 2, disabled ? SUI_CREAM : SUI_PAPER, 255);
	if (on) {
		int d = (int)(s / 2.0f + 1);
		sui_disc(b, x + c, y + c, d / 2.0f, disabled ? SUI_GREY : SUI_GREEN_D, 255);
		sui_round_sprite(b, sui.spr[disabled ? SUI_FILL_SKY : SUI_FILL_GREEN], (int)(x + c - d / 2.0f + 1),
		                 (int)(y + c - d / 2.0f + 1), d - 2, d - 2, (d - 2) / 2.0f, disabled ? 90 : 255);
	}
}

/* Round white knob with the black rim of the frames (slider handles). */
static inline void sui_s_knob(BITMAP *b, float cx, float cy, float r, int pressed, int disabled) {
	sui_disc(b, cx, cy + 1.5f, r, SUI_BG_EDGE, 70); /* shadow */
	sui_disc(b, cx, cy, r, disabled ? SUI_GREY : SUI_INK, 255);
	sui_disc(b, cx, cy, r - 2, pressed ? SUI_CREAM_D : disabled ? SUI_CREAM : SUI_PAPER, 255);
	sui_disc(b, cx, cy + r * 0.25f, r * 0.45f, pressed ? SUI_CREAM_DD : SUI_CREAM_D, 255);
}

#endif /* UI_SIMPLEUI_H */
