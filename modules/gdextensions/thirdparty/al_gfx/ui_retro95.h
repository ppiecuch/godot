/*
 * ui_retro95.h - Widgets of the RetroWindowsGUI kit (assets/retro95/), drawn
 * from the kit's own sprites the way its Unity example scene shows them:
 * sprites at 2x (pre-scaled in retro95_assets.h) and the "M 8pt" pixel font
 * rendered smoothly at the scene's text sizes (retro95_font_m8_*.h).
 *
 * Geometry is in output pixels and was measured from
 * assets/retro95/reference/Windows_Example_Main.png / _Popup.png.
 *
 * Header-only, for 32-bit bitmaps. Call r95_init() once, r95_exit() at the end.
 */

#ifndef UI_RETRO95_H
#define UI_RETRO95_H

#include <string.h>
#include "ui_image.h"
#include "retro95_assets.h"
#include "retro95_font_m8_10.h"
#include "retro95_font_m8_12.h"
#include "retro95_font_m8_14.h"
#include "retro95_font_m8_16.h"
#include "retro95_font_m8_17.h"

/* Kit palette (SPRITE_REFERENCE.md) plus the text colours of the scene */
#define R95_MAGNESIUM   makecol(212, 208, 200)
#define R95_NAVY        makecol(0, 0, 128)
#define R95_INACTIVE    makecol(140, 140, 140)   /* inactive title bar */
#define R95_WHITE       makecol(255, 255, 255)
#define R95_BLACK       makecol(0, 0, 0)
#define R95_BTN_TEXT    makecol(50, 50, 50)
#define R95_DISABLED    makecol(128, 128, 128)
#define R95_PLACEHOLDER makecol(152, 152, 152)

/* Text sizes used by the example scene */
#define R95_FONT_CAPTION (&m8_10)   /* group box captions */
#define R95_FONT_LABEL   (&m8_12)   /* labels, popup body text */
#define R95_FONT_FIELD   (&m8_14)   /* input placeholder, progress percentage */
#define R95_FONT_BUTTON  (&m8_16)   /* push buttons */
#define R95_FONT_TITLE   (&m8_17)   /* window titles */

/* Windows_Icons.png cells */
enum { R95_ICON_DOWN, R95_ICON_UP, R95_ICON_HELP, R95_ICON_CLOSE, R95_ICON_CHECK, R95_ICON_MAXIMIZE, R95_ICON_MINIMIZE };

/* r95_window() flags */
#define R95_ACTIVE    0x01
#define R95_RESIZABLE 0x02
#define R95_HELP      0x04
#define R95_CLOSE     0x08
#define R95_MINIMIZE  0x10
#define R95_MAXIMIZE  0x20

/* r95_button() states */
enum { R95_NORMAL, R95_PRESSED, R95_DISABLED_STATE, R95_FOCUS };

static struct {
	BITMAP *header[2][2]; /* [resizable][active] */
	BITMAP *button, *button_pressed, *button_inactive, *button_focus;
	BITMAP *field, *inner_frame, *inner_frame_inv, *divider, *progress_fill;
	BITMAP *radio, *radio_selected, *toggle_selected, *sidebar;
	BITMAP *slider_bg, *slider_handle, *icons;
} r95;

static inline void r95_init(void) {
	r95.header[0][0] = ui_image_load(&r95s_header_inactive);
	r95.header[0][1] = ui_image_load(&r95s_header);
	r95.header[1][0] = ui_image_load(&r95s_header_resizable_inactive);
	r95.header[1][1] = ui_image_load(&r95s_header_resizable);
	r95.button = ui_image_load(&r95s_button);
	r95.button_pressed = ui_image_load(&r95s_button_pressed);
	r95.button_inactive = ui_image_load(&r95s_button_inactive);
	r95.button_focus = ui_image_load(&r95s_button_focus_outlined);
	r95.field = ui_image_load(&r95s_toggle_active);
	r95.inner_frame = ui_image_load(&r95s_inner_frame);
	r95.inner_frame_inv = ui_image_load(&r95s_inner_frame_inverted);
	r95.divider = ui_image_load(&r95s_divider_line);
	r95.progress_fill = ui_image_load(&r95s_progress_fill);
	r95.radio = ui_image_load(&r95s_ratio);
	r95.radio_selected = ui_image_load(&r95s_ratio_selected);
	r95.toggle_selected = ui_image_load(&r95s_toggle_selected);
	r95.sidebar = ui_image_load(&r95s_sidebar_underside);
	r95.slider_bg = ui_image_load(&r95s_slider_background);
	r95.slider_handle = ui_image_load(&r95s_slider_handle);
	r95.icons = ui_image_load(&r95s_icons);
}

static inline void r95_exit(void) {
	BITMAP **all = (BITMAP **)&r95;
	for (size_t i = 0; i < sizeof(r95) / sizeof(BITMAP *); i++) {
		if (all[i])
			destroy_bitmap(all[i]);
		all[i] = NULL;
	}
}

/* ── Text ────────────────────────────────────────────────────────────── */

/* Draw text with the top of its capitals at cap_y. Returns the pen x. */
static inline int r95_text(BITMAP *dst, const AAFont *f, const char *s, int x, int cap_y, int color) {
	return ui_aa_text(dst, f, s, x, cap_y - ui_aa_glyph(f, 'H')->yoff, color);
}

static inline int r95_cap_height(const AAFont *f) {
	return ui_aa_glyph(f, 'H')->h;
}

/* Text with the character at index `accel` underlined (<u>O</u>kay), -1 = none. */
static inline void r95_text_accel(BITMAP *dst, const AAFont *f, const char *s, int accel, int x, int cap_y, int color) {
	r95_text(dst, f, s, x, cap_y, color);
	if (accel < 0 || accel >= (int)strlen(s))
		return;
	int ux = x;
	for (int i = 0; i < accel; i++)
		ux += ui_aa_glyph(f, (unsigned char)s[i])->advance;
	int uw = ui_aa_glyph(f, (unsigned char)s[accel])->advance - 1;
	int uy = cap_y + r95_cap_height(f) + 2;
	hline(dst, ux, uy, ux + uw - 1, color);
}

static inline int r95_text_width(const AAFont *f, const char *s) {
	return ui_aa_text_width(f, s);
}

/* Word-wrap `s` into lines no wider than w, line_h apart. */
static inline void r95_text_wrap(BITMAP *dst, const AAFont *f, const char *s, int x, int cap_y, int w, int line_h, int color) {
	char line[256];
	while (*s) {
		int len = 0, last_fit = 0;
		for (;;) {
			int end = len;
			while (s[end] && s[end] != ' ')
				end++;
			if (end >= (int)sizeof(line))
				break;
			memcpy(line, s, end);
			line[end] = 0;
			if (last_fit && r95_text_width(f, line) > w)
				break;
			last_fit = end;
			if (!s[end])
				break;
			len = end + 1;
		}
		if (!last_fit) /* a single word wider than w */
			while (s[last_fit] && s[last_fit] != ' ')
				last_fit++;
		memcpy(line, s, last_fit);
		line[last_fit] = 0;
		r95_text(dst, f, line, x, cap_y, color);
		cap_y += line_h;
		s += last_fit;
		while (*s == ' ')
			s++;
	}
}

/* ── Frames ──────────────────────────────────────────────────────────── */

/* White sunken field (Toggle_Active sliced): input field, list, progress. */
static inline void r95_field(BITMAP *dst, int x, int y, int w, int h) {
	ui_nine_slice(dst, r95.field, x, y, w, h, 4, 4, 4, 4);
}

/* Inverted inner frame at reduced opacity (the popup's sunken text panel). */
static inline void r95_panel_inverted(BITMAP *dst, int x, int y, int w, int h, int alpha) {
	BITMAP *tmp = create_bitmap_ex(32, w, h);
	if (!tmp)
		return;
	clear_to_color(tmp, 0); /* fully transparent */
	BITMAP *spr = r95.inner_frame_inv;
	/* nine-slice into tmp with straight copies so the sprite alpha is kept */
	int b = 4;
	int sx[3] = {0, b, spr->w - b}, sw[3] = {b, spr->w - 2 * b, b};
	int dx[3] = {0, b, w - b}, dw[3] = {b, w - 2 * b, b};
	int dy[3] = {0, b, h - b}, dh[3] = {b, h - 2 * b, b};
	for (int r = 0; r < 3; r++)
		for (int c = 0; c < 3; c++)
			stretch_blit(spr, tmp, sx[c], sx[r], sw[c], sw[r], dx[c], dy[r], dw[c], dh[r]);
	for (int yy = 0; yy < h; yy++) {
		uint32_t *row = (uint32_t *)tmp->line[yy];
		for (int xx = 0; xx < w; xx++) {
			uint32_t a = (row[xx] >> 24) * (uint32_t)alpha / 255;
			row[xx] = (row[xx] & 0x00FFFFFF) | (a << 24);
		}
	}
	ui_draw(dst, tmp, x, y);
	destroy_bitmap(tmp);
}

/* Etched group box with a caption breaking its top edge. */
static inline void r95_groupbox(BITMAP *dst, int x, int y, int w, int h, const char *caption) {
	ui_nine_slice(dst, r95.inner_frame, x, y, w, h, 4, 4, 4, 4);
	if (!caption)
		return;
	const AAFont *f = R95_FONT_CAPTION;
	int tx = x + 17, tw = r95_text_width(f, caption);
	rectfill(dst, tx - 4, y, tx + tw + 3, y + 3, R95_MAGNESIUM); /* the scene's LabelMask */
	r95_text(dst, f, caption, tx, y - 4, R95_BLACK);
}

/* Horizontal etched divider (Windows_Divider_Line tiled). */
static inline void r95_divider(BITMAP *dst, int x, int y, int w) {
	ui_tile(dst, r95.divider, x, y, w, r95.divider->h);
}

/* ── Buttons ─────────────────────────────────────────────────────────── */

static inline void r95_icon(BITMAP *dst, int icon, int x, int y) {
	ui_draw_part(dst, r95.icons, icon * 32, 0, 32, 32, x, y);
}

/* Square bevelled button with a kit icon (title bar, scroll arrows). */
static inline void r95_icon_button(BITMAP *dst, int x, int y, int size, int icon, int pressed) {
	ui_nine_slice(dst, pressed ? r95.button_pressed : r95.button, x, y, size, size, 10, 10, 10, 10);
	r95_icon(dst, icon, x + (size - 32) / 2 + pressed, y + (size - 32) / 2 + pressed);
}

/* Push button. `accel` is the index of the underlined letter (-1: none). */
static inline void r95_button(BITMAP *dst, int x, int y, int w, int h, const char *label, int accel, int state) {
	BITMAP *spr = state == R95_PRESSED ? r95.button_pressed
	            : state == R95_DISABLED_STATE ? r95.button_inactive
	            : state == R95_FOCUS ? r95.button_focus : r95.button;
	ui_nine_slice(dst, spr, x, y, w, h, 10, 10, 10, 10);
	if (state == R95_FOCUS) {
		/* Button_Focus_Outlined's dotted ring would stretch into dashes when
		 * sliced; repeat its 2x2 dots instead, 4px apart, 6px inside. */
		rectfill(dst, x + 4, y + 4, x + w - 5, y + h - 5, R95_MAGNESIUM);
		for (int dx = x + 6; dx <= x + w - 8; dx += 4) {
			rectfill(dst, dx, y + 6, dx + 1, y + 7, R95_BLACK);
			rectfill(dst, dx, y + h - 8, dx + 1, y + h - 7, R95_BLACK);
		}
		for (int dy = y + 10; dy <= y + h - 12; dy += 4) {
			rectfill(dst, x + 6, dy, x + 7, dy + 1, R95_BLACK);
			rectfill(dst, x + w - 8, dy, x + w - 7, dy + 1, R95_BLACK);
		}
	}
	if (!label)
		return;
	const AAFont *f = R95_FONT_BUTTON;
	int off = state == R95_PRESSED ? 2 : 0;
	int tx = x + (w - r95_text_width(f, label)) / 2 + off;
	int ty = y + (h - r95_cap_height(f)) / 2 + off;
	r95_text_accel(dst, f, label, accel, tx, ty, state == R95_DISABLED_STATE ? R95_DISABLED : R95_BTN_TEXT);
}

/* ── Windows ─────────────────────────────────────────────────────────── */

/* Window with a 46px title bar. Returns nothing; the client area starts at
 * (x + 6, y + 52). Title buttons are 30px, 3px apart, right-aligned. */
static inline void r95_window(BITMAP *dst, int x, int y, int w, int h, const char *title, int flags) {
	int active = (flags & R95_ACTIVE) != 0;
	ui_nine_slice(dst, r95.header[(flags & R95_RESIZABLE) != 0][active], x, y, w, h, 32, 50, 32, 32);
	/* the sprite's title band is 44px at 2x; the scene stretches it to 46 */
	rectfill(dst, x + 6, y + 50, x + w - 7, y + 51, active ? R95_NAVY : R95_INACTIVE);
	if (title)
		r95_text(dst, R95_FONT_TITLE, title, x + 20, y + 19, R95_WHITE);

	static const struct { int flag, icon; } btns[] = {
		{R95_CLOSE, R95_ICON_CLOSE}, {R95_MAXIMIZE, R95_ICON_MAXIMIZE},
		{R95_MINIMIZE, R95_ICON_MINIMIZE}, {R95_HELP, R95_ICON_HELP},
	};
	int bx = x + w - 41, by = y + 14;
	for (int i = 0; i < 4; i++) {
		if (!(flags & btns[i].flag))
			continue;
		r95_icon_button(dst, bx, by, 30, btns[i].icon, 0);
		bx -= 33;
	}
}

/* ── Controls ────────────────────────────────────────────────────────── */

static inline void r95_input(BITMAP *dst, int x, int y, int w, int h, const char *text, int placeholder) {
	r95_field(dst, x, y, w, h);
	const AAFont *f = R95_FONT_FIELD;
	r95_text(dst, f, text, x + 10, y + (h - r95_cap_height(f)) / 2, placeholder ? R95_PLACEHOLDER : R95_BLACK);
}

/* Horizontal slider: 10px groove at y, pointed handle above it. value 0..1 */
static inline void r95_slider(BITMAP *dst, int x, int y, int w, float value) {
	ui_nine_slice(dst, r95.slider_bg, x, y, w, 10, 2, 0, 4, 0); /* last two source columns form the end cap */
	int hx = x + (int)(value * w + 0.5f) - r95.slider_handle->w / 2;
	ui_draw(dst, r95.slider_handle, hx, y - 30);
}

static inline void r95_radio(BITMAP *dst, int x, int y, const char *label, int selected) {
	ui_draw(dst, selected ? r95.radio_selected : r95.radio, x, y);
	if (label)
		r95_text(dst, R95_FONT_LABEL, label, x + 29, y + 7, R95_BLACK);
}

/* Check box: the field sprite sliced to 27x28 as in the scene; the tick is
 * taken unscaled from Windows_Toggle_Selected. */
static inline void r95_check(BITMAP *dst, int x, int y, const char *label, int checked) {
	r95_field(dst, x, y, 27, 28);
	if (checked) /* tick occupies rows 6..10, cols 5..12 of the 16px sprite */
		ui_draw_part(dst, r95.toggle_selected, 10, 12, 16, 10, x + 5, y + 8);
	if (label)
		r95_text(dst, R95_FONT_LABEL, label, x + 30, y + 7, R95_BLACK);
}

/* Vertical scrollbar, 30px wide: arrow buttons, a button-sprite thumb and the
 * checkerboard track. thumb_pos / thumb_len are fractions of the track. */
static inline void r95_vscroll(BITMAP *dst, int x, int y, int h, float thumb_pos, float thumb_len) {
	int track_y = y + 30, track_h = h - 60;
	ui_tile(dst, r95.sidebar, x, track_y, 30, track_h);
	int th = (int)(track_h * thumb_len + 0.5f);
	int ty = track_y + (int)((track_h - th) * thumb_pos + 0.5f);
	ui_nine_slice(dst, r95.button, x, ty, 30, th, 10, 10, 10, 10);
	r95_icon_button(dst, x, y, 30, R95_ICON_UP, 0);
	r95_icon_button(dst, x, y + h - 30, 30, R95_ICON_DOWN, 0);
}

/* White list area with a vertical scrollbar along its right edge. */
static inline void r95_scroll_area(BITMAP *dst, int x, int y, int w, int h, float thumb_pos, float thumb_len) {
	r95_field(dst, x, y, w, h);
	r95_vscroll(dst, x + w - 32, y + 4, h - 6, thumb_pos, thumb_len);
}

/* Progress bar with a centred percentage label. */
static inline void r95_progress(BITMAP *dst, int x, int y, int w, int h, float value, const char *label) {
	r95_field(dst, x, y, w, h);
	int fw = (int)((w - 4) * value + 0.5f);
	if (fw > 0)
		ui_tile(dst, r95.progress_fill, x + 2, y + 2, fw, h - 4);
	if (label) {
		const AAFont *f = R95_FONT_FIELD;
		r95_text(dst, f, label, x + (w - r95_text_width(f, label)) / 2, y + (h - r95_cap_height(f)) / 2, R95_WHITE);
	}
}

#endif /* UI_RETRO95_H */
