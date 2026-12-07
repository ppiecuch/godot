/*
 * ui_classickit.h - the "ClassicKit" kit: a classic-era desktop look with
 * magnesium (192 grey) faces, 2 px white/black bevels, a navy title bar with
 * white pinstripes and a bevelled close box, silver scroll tracks and a
 * block progress bar, hand-drawn with primitives (demo3 panel 2).
 *
 * Three bevels make up the whole kit:
 *   ck_window_bevel  raised, soft outer light (window frames, close box, thumb)
 *   ck_button_bevel  raised, crisp white highlight (buttons, arrows)
 *   ck_inset_bevel   sunken (fields, content areas, progress, status cells)
 *
 * Header-only, any colour depth (makecol). No init needed.
 */

#ifndef UI_CLASSICKIT_H
#define UI_CLASSICKIT_H

#include "al_gfx.h"

/* ── palette ───────────────────────────────────────────────────────── */

#define CK_MAG     makecol(192, 192, 192) /* magnesium face */
#define CK_SILVER  makecol(223, 223, 224) /* scroll track */
#define CK_MID     makecol(  2,   0, 128) /* title bar navy, progress blocks */
#define CK_WHITE   makecol(255, 255, 255)
#define CK_BLACK   makecol(  0,   0,   0)
#define CK_DARK    makecol(115, 115, 115) /* button bevel shadow */
#define CK_CONTENT makecol(102, 102, 102) /* empty content area */

/* bg + (fg - bg) * alpha / 255, rounded down per channel */
static inline int ck_blend(int bg, int fg, int alpha255) {
	float a = alpha255 / 255.0f;
	return makecol((int)(getr(bg) * (1 - a) + getr(fg) * a), (int)(getg(bg) * (1 - a) + getg(fg) * a),
	               (int)(getb(bg) * (1 - a) + getb(fg) * a));
}

/* Text centred on cx in font f (top at y). */
static inline void ck_label_f(BITMAP *bmp, FONT *f, int cx, int y, const char *text, int col) {
	int tw = text_length(f, text);
	textout_ex(bmp, f, text, cx - tw / 2, y, col, -1);
}

static inline void ck_label(BITMAP *bmp, int cx, int y, const char *text, int col) {
	ck_label_f(bmp, font, cx, y, text, col);
}

/* ── bevels ────────────────────────────────────────────────────────── */

/* Raised: black + 30% shade at the bottom right, 50% white + white at the top left */
static inline void ck_window_bevel(BITMAP *bmp, int x, int y, int w, int h) {
	int w50 = ck_blend(CK_MAG, CK_WHITE, 128);
	int b30 = ck_blend(CK_MAG, CK_BLACK, 77);
	hline(bmp, x, y + h - 1, x + w - 1, CK_BLACK);
	vline(bmp, x + w - 1, y, y + h - 1, CK_BLACK);
	hline(bmp, x + 1, y + h - 2, x + w - 2, b30);
	vline(bmp, x + w - 2, y + 1, y + h - 2, b30);
	hline(bmp, x, y, x + w - 2, w50);
	vline(bmp, x, y, y + h - 2, w50);
	hline(bmp, x + 1, y + 1, x + w - 3, CK_WHITE);
	vline(bmp, x + 1, y + 1, y + h - 3, CK_WHITE);
}

/* Raised button: black + dark grey at the bottom right, 2 px white at the top left */
static inline void ck_button_bevel(BITMAP *bmp, int x, int y, int w, int h) {
	int dm = CK_DARK;
	hline(bmp, x, y + h - 1, x + w - 1, CK_BLACK);
	vline(bmp, x + w - 1, y, y + h - 1, CK_BLACK);
	hline(bmp, x + 1, y + h - 2, x + w - 2, dm);
	vline(bmp, x + w - 2, y + 1, y + h - 2, dm);
	hline(bmp, x, y, x + w - 2, CK_WHITE);
	vline(bmp, x, y, y + h - 2, CK_WHITE);
	hline(bmp, x + 1, y + 1, x + w - 3, CK_WHITE);
	vline(bmp, x + 1, y + 1, y + h - 3, CK_WHITE);
}

/* Sunken: 30% shade + black at the top left, white at the bottom right */
static inline void ck_inset_bevel(BITMAP *bmp, int x, int y, int w, int h) {
	int w50 = ck_blend(CK_WHITE, CK_WHITE, 128);
	int b30 = ck_blend(CK_WHITE, CK_BLACK, 77);
	hline(bmp, x, y + h - 1, x + w - 1, CK_WHITE);
	vline(bmp, x + w - 1, y, y + h - 1, CK_WHITE);
	hline(bmp, x + 1, y + h - 2, x + w - 2, w50);
	vline(bmp, x + w - 2, y + 1, y + h - 2, w50);
	hline(bmp, x, y, x + w - 2, b30);
	vline(bmp, x, y, y + h - 2, b30);
	hline(bmp, x + 1, y + 1, x + w - 3, CK_BLACK);
	vline(bmp, x + 1, y + 1, y + h - 3, CK_BLACK);
}

/* Magnesium face with a raised button bevel */
static inline void ck_button_face(BITMAP *bmp, int x, int y, int w, int h) {
	rectfill(bmp, x, y, x + w - 1, y + h - 1, CK_MAG);
	ck_button_bevel(bmp, x, y, w, h);
}

/* White field with a sunken bevel */
static inline void ck_field(BITMAP *bmp, int x, int y, int w, int h) {
	rectfill(bmp, x, y, x + w - 1, y + h - 1, CK_WHITE);
	ck_inset_bevel(bmp, x, y, w, h);
}

/* ── title bar and window ──────────────────────────────────────────── */

/* Close box: a small raised magnesium square */
static inline void ck_close_box(BITMAP *bmp, int x, int y, int size) {
	rectfill(bmp, x, y, x + size - 1, y + size - 1, CK_MAG);
	ck_window_bevel(bmp, x, y, size, size);
}

/* Navy title bar of height tbh inside a window at x, y, w (3 px frame):
 * close box at the left, white pinstripes, the title centred on a navy
 * plate in font f. */
static inline void ck_title_bar_ex(BITMAP *bmp, int x, int y, int w, int tbh, FONT *f, const char *title) {
	int tbx = x + 3, tby = y + 3, tbw = w - 6;
	rectfill(bmp, tbx, tby, tbx + tbw - 1, tby + tbh - 1, CK_MID);
	/* Close box */
	int cb = 13, cbx = tbx + 3, cby = tby + (tbh - cb) / 2;
	ck_close_box(bmp, cbx, cby, cb);
	/* Stripes */
	int sx = cbx + cb + 4, ex = tbx + tbw - 2;
	for (int sy = tby + 5; sy < tby + tbh - 4; sy += 2)
		hline(bmp, sx, sy, ex, CK_WHITE);
	/* Title */
	if (title) {
		int tw = text_length(f, title);
		int tx = tbx + (tbw - tw) / 2;
		rectfill(bmp, tx - 4, tby + 2, tx + tw + 3, tby + tbh - 3, CK_MID);
		textout_ex(bmp, f, title, tx, tby + (tbh - text_height(f)) / 2, CK_WHITE, -1);
	}
}

static inline void ck_title_bar(BITMAP *bmp, int x, int y, int w, const char *title) {
	ck_title_bar_ex(bmp, x, y, w, 20, font, title);
}

/* Window: black outline, magnesium body with a raised bevel, title bar */
static inline void ck_window(BITMAP *bmp, int x, int y, int w, int h, const char *title) {
	rect(bmp, x, y, x + w - 1, y + h - 1, CK_BLACK);
	rectfill(bmp, x + 1, y + 1, x + w - 2, y + h - 2, CK_MAG);
	ck_window_bevel(bmp, x + 1, y + 1, w - 2, h - 2);
	ck_title_bar(bmp, x, y, w, title);
}

/* ── scroll bar, progress, buttons ─────────────────────────────────── */

/* Arrow glyph, 4 rows (1, 3, 3, 5 px): dir 0 up, 1 down, 2 left, 3 right */
static inline void ck_arrow_col(BITMAP *bmp, int cx, int cy, int dir, int col) {
	for (int row = 0; row < 4; row++) {
		int span = row + 1;
		for (int c = -span / 2; c <= span / 2; c++) {
			int p = (dir == 0 || dir == 2) ? -2 + row : 2 - row;
			if (dir < 2)
				putpixel(bmp, cx + c, cy + p, col);
			else
				putpixel(bmp, cx + p, cy + c, col);
		}
	}
}

/* demo3's scroll-button glyph: dir 0 marks the top button, 1 the bottom
 * one; as in demo3 the glyphs point away from their ends (0 draws a down
 * arrow, 1 an up arrow). */
static inline void ck_arrow(BITMAP *bmp, int cx, int cy, int dir) { ck_arrow_col(bmp, cx, cy, dir ^ 1, CK_BLACK); }

/* Square scroll button (glyph as ck_arrow) */
static inline void ck_arrow_button(BITMAP *bmp, int x, int y, int size, int dir) {
	ck_button_face(bmp, x, y, size, size);
	ck_arrow(bmp, x + size / 2, y + size / 2, dir);
}

/* Vertical scroll bar w wide: silver track, arrow buttons at both ends,
 * a window-bevelled thumb at thumb_y (absolute), thumb_h high. */
static inline void ck_vscrollbar(BITMAP *bmp, int x, int y, int w, int h, int thumb_y, int thumb_h) {
	rectfill(bmp, x, y, x + w - 1, y + h - 1, CK_SILVER);
	ck_arrow_button(bmp, x, y, w, 0);
	ck_arrow_button(bmp, x, y + h - w, w, 1);
	rectfill(bmp, x, thumb_y, x + w - 1, thumb_y + thumb_h - 1, CK_MAG);
	ck_window_bevel(bmp, x, thumb_y, w, thumb_h);
}

/* Progress: sunken magnesium trough with square navy blocks */
static inline void ck_progress(BITMAP *bmp, int x, int y, int w, int h, float pct) {
	rectfill(bmp, x, y, x + w - 1, y + h - 1, CK_MAG);
	ck_inset_bevel(bmp, x, y, w, h);
	int ix = x + 2, iy = y + 2, iw = w - 4, ih = h - 4;
	int bar_h = (int)(ih * 0.6f);
	int spacing = 4;
	int bar_w = bar_h;
	int total = (iw - spacing) / (bar_w + spacing);
	int filled = (int)(total * pct);
	for (int i = 0; i < filled; i++) {
		int bx = ix + spacing + i * (bar_w + spacing);
		int by = iy + (ih - bar_h) / 2;
		rectfill(bmp, bx, by, bx + bar_w - 1, by + bar_h - 1, CK_MID);
	}
}

/* Toolbar glyphs */
enum { CK_GLYPH_BACK, CK_GLYPH_FORWARD, CK_GLYPH_STOP, CK_GLYPH_REFRESH };

static inline void ck_glyph(BITMAP *bmp, int glyph, int icx, int icy, int col) {
	switch (glyph) {
		case CK_GLYPH_BACK:
			line(bmp, icx + 3, icy, icx - 3, icy, col);
			line(bmp, icx - 3, icy, icx, icy - 3, col);
			line(bmp, icx - 3, icy, icx, icy + 3, col);
			break;
		case CK_GLYPH_FORWARD:
			line(bmp, icx - 3, icy, icx + 3, icy, col);
			line(bmp, icx + 3, icy, icx, icy - 3, col);
			line(bmp, icx + 3, icy, icx, icy + 3, col);
			break;
		case CK_GLYPH_STOP:
			rectfill(bmp, icx - 3, icy - 3, icx + 3, icy + 3, col);
			break;
		default:
			circle(bmp, icx, icy, 4, col);
			break;
	}
}

/* Square toolbar button with a glyph */
static inline void ck_tool_button(BITMAP *bmp, int x, int y, int size, int glyph) {
	ck_button_face(bmp, x, y, size, size);
	ck_glyph(bmp, glyph, x + size / 2, y + size / 2, CK_BLACK);
}

#endif /* UI_CLASSICKIT_H */
