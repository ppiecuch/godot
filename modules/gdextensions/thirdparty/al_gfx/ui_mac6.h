/*
 * ui_mac6.h - Mac System 6 (1-bit) artwork shared by the "mac6" GUI theme
 * (al_gui_theme_mac6.c) and demos/demo9.c.
 *
 *   mac6_assets.h  RetroMac's MacOS6-Classic theme: icons (resampled to 32x32,
 *                  so they are thresholded to 1 bit here), the 8x8 desktop
 *                  patterns and the AppleSystem6 cursors (halved to 1x).
 *   mac6_art.h     icons redrawn as 1-bit text art (tools/txt2icon.py), the
 *                  alert icons and the Apple logo.
 *
 * Everything loads as 32-bit bitmaps: icons keep a 0/255 alpha mask (draw
 * them with gui_draw_alpha / ui_draw), patterns are opaque with alpha 0 so
 * they can be used with DRAW_MODE_COPY_PATTERN straight onto the screen.
 */

#ifndef UI_MAC6_H
#define UI_MAC6_H

#include "ui_image.h"
#include "mac6_assets.h"
#include "mac6_art.h"

enum {
	MAC6_IC_HARDDISK, MAC6_IC_FLOPPY, MAC6_IC_TRASH, MAC6_IC_FOLDER, MAC6_IC_DOCUMENT, MAC6_IC_CALCULATOR,
	MAC6_IC_CLOCK, MAC6_IC_HAPPYMAC, MAC6_IC_TICTACTOE, MAC6_IC_BOMB,
	MAC6_IC_STOP, MAC6_IC_NOTE, MAC6_IC_CAUTION, MAC6_IC_APPLE,
	MAC6_IC_COUNT
};

static const EmbeddedImage *const mac6_icon_src[MAC6_IC_COUNT] = {
	&mac6_art_harddisk, &mac6_icon_floppy, &mac6_icon_trash_empty, &mac6_art_folder, &mac6_icon_notes,
	&mac6_icon_calculator, &mac6_icon_clock, &mac6_icon_happymac, &mac6_icon_tictactoe, &mac6_icon_bomb,
	&mac6_art_stop, &mac6_art_note, &mac6_art_caution, &mac6_art_apple,
};

/* wallpaper-tile (RetroMac's default "System 6 Pattern") and patterns 01..11 */
#define MAC6_PATTERN_COUNT 12
static const EmbeddedImage *const mac6_pattern_src[MAC6_PATTERN_COUNT] = {
	&mac6_pat_tile, &mac6_pat_01, &mac6_pat_02, &mac6_pat_03, &mac6_pat_04, &mac6_pat_05,
	&mac6_pat_06, &mac6_pat_07, &mac6_pat_08, &mac6_pat_09, &mac6_pat_10, &mac6_pat_11,
};

static inline int mac6_luma(const unsigned char *p) { return (p[0] * 299 + p[1] * 587 + p[2] * 114) / 1000; }

/* An image thresholded to 1 bit: alpha >= 128 is opaque, luminance < 128 is
 * black, the rest white; everything else fully transparent. */
static inline BITMAP *mac6_mono_load(const EmbeddedImage *img) {
	BITMAP *bmp = create_bitmap_ex(32, img->w, img->h);
	if (!bmp)
		return NULL;
	const unsigned char *p = img->data;
	for (int y = 0; y < img->h; y++)
		for (int x = 0; x < img->w; x++, p += 4) {
			int c = makeacol32(0, 0, 0, 0);
			if (p[3] >= 128)
				c = mac6_luma(p) < 128 ? makeacol32(0, 0, 0, 255) : makeacol32(255, 255, 255, 255);
			putpixel(bmp, x, y, c);
		}
	return bmp;
}

static inline BITMAP *mac6_icon_load(int which) {
	return which >= 0 && which < MAC6_IC_COUNT ? mac6_mono_load(mac6_icon_src[which]) : NULL;
}

/* An 8x8 desktop pattern, thresholded, opaque (alpha 0), in the current colour depth. */
static inline BITMAP *mac6_pattern_load(int which) {
	if (which < 0 || which >= MAC6_PATTERN_COUNT)
		return NULL;
	const EmbeddedImage *img = mac6_pattern_src[which];
	BITMAP *bmp = create_bitmap(img->w, img->h);
	if (!bmp)
		return NULL;
	const unsigned char *p = img->data;
	for (int y = 0; y < img->h; y++)
		for (int x = 0; x < img->w; x++, p += 4)
			putpixel(bmp, x, y, mac6_luma(p) < 128 ? makecol(0, 0, 0) : makecol(255, 255, 255));
	return bmp;
}

/* The classic Mac Plus desktop: the 50% grey pattern. */
static inline BITMAP *mac6_gray_pattern(void) {
	BITMAP *bmp = create_bitmap(8, 8);
	if (bmp)
		for (int y = 0; y < 8; y++)
			for (int x = 0; x < 8; x++)
				putpixel(bmp, x, y, ((x + y) & 1) ? makecol(255, 255, 255) : makecol(0, 0, 0));
	return bmp;
}

#endif /* UI_MAC6_H */
