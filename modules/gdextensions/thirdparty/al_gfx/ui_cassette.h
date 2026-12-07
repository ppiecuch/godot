/*
 * ui_cassette.h - the "Cassette" kit (CGUI), hand-drawn with primitives.
 *
 * Two parts:
 *   - the Oxide colours and flat boxes demo3's panel 1 uses (OX_*, cass_box,
 *     cass_window, cass_button, cass_beacon, cass_gauge, cass_stripes, ...):
 *     every widget a solid box with a 3 px border, Allegro's 8x8 font;
 *   - the PCB scheme the cassette GUI theme uses (PCB_* palette) and CGUI's
 *     shaped boxes: corners square, round or cut per corner, anti-aliased on
 *     truecolor targets (coverage as in cgui box.c / go-retro's renderer),
 *     cells built from an outline, a border and a fill sharing one shape.
 *
 * Header-only, any colour depth (makecol). No init needed.
 */

#ifndef UI_CASSETTE_H
#define UI_CASSETTE_H

#include <math.h>
#include "al_gfx.h"

/* ── Oxide palette ─────────────────────────────────────────────────── */

#define OX_BG        makecol(0x20, 0x20, 0x20) /* window interior */
#define OX_BD        makecol(0x80, 0x80, 0x80) /* box border */
#define OX_BD_FOC    makecol(0xCC, 0xCC, 0xCC) /* focused border / window frame */
#define OX_CELL_BG   makecol(0x40, 0x40, 0x40) /* cell fill */
#define OX_BTN_IDLE  makecol(0x60, 0x20, 0x00) /* button: rust */
#define OX_BTN_FOC   makecol(0xA0, 0x40, 0x00) /* button: focused / hover */
#define OX_BTN_PRES  makecol(0xFF, 0xFF, 0xFF) /* button: pressed */
#define OX_BTN_DIS   makecol(0x30, 0x10, 0x00) /* button: disabled */
#define OX_BCN_OFF   makecol(0x40, 0x40, 0x40) /* beacon off */
#define OX_BCN_ON    makecol(0x9B, 0x2E, 0x21) /* beacon on */
#define OX_BCN_ON_BD makecol(0x40, 0x1A, 0x16) /* beacon on: 6 px border */
#define OX_BCN_OFF_BD makecol(0x20, 0x20, 0x20) /* beacon off: 6 px border */
#define OX_LINE      makecol(0x80, 0x80, 0x80) /* stripes, placeholder cross */
#define OX_GAUGE_BG  makecol(0x40, 0x40, 0x40)
#define OX_GAUGE_FG  makecol(0x00, 0x30, 0x30) /* gauge fill: dark teal */
#define OX_GAUGE_CUR makecol(0x00, 0x45, 0x45) /* gauge cursor line */
#define OX_TEXT      makecol(0xFF, 0xFF, 0xFF)
#define OX_TEXT_DIS  makecol(0x80, 0x80, 0x80)
#define OX_SCREEN    makecol(30, 30, 30)       /* backdrop behind the window */

/* Text centred on cx in font f (top at y). */
static inline void cass_label_f(BITMAP *bmp, FONT *f, int cx, int y, const char *text, int col) {
	int tw = text_length(f, text);
	textout_ex(bmp, f, text, cx - tw / 2, y, col, -1);
}

static inline void cass_label(BITMAP *bmp, int cx, int y, const char *text, int col) {
	cass_label_f(bmp, font, cx, y, text, col);
}

/* Cassette box: border + background fill */
static inline void cass_box(BITMAP *bmp, int x, int y, int w, int h, int bg, int bd, int bd_sz) {
	rectfill(bmp, x, y, x + w - 1, y + h - 1, bd);
	if (bd_sz > 0 && w > bd_sz * 2 && h > bd_sz * 2)
		rectfill(bmp, x + bd_sz, y + bd_sz, x + w - bd_sz - 1, y + h - bd_sz - 1, bg);
}

/* A plain grey cell (the kit's filler) */
static inline void cass_cell(BITMAP *bmp, int x, int y, int w, int h) {
	cass_box(bmp, x, y, w, h, OX_CELL_BG, OX_BD, 3);
}

/* Cassette window: 6 px border in bd around the dark interior */
static inline void cass_window(BITMAP *bmp, int x, int y, int w, int h, int bd) {
	int bd_sz = 6;
	rectfill(bmp, x, y, x + w - 1, y + h - 1, bd);
	rectfill(bmp, x + bd_sz, y + bd_sz, x + w - bd_sz - 1, y + h - bd_sz - 1, OX_BG);
}

/* Stripes pattern (45-degree diagonal lines, 3 px thick every 18 px) in a cell */
static inline void cass_stripes(BITMAP *bmp, int x, int y, int w, int h, int bg, int bd, int line_col) {
	cass_box(bmp, x, y, w, h, bg, bd, 3);
	int ix = x + 3, iy = y + 3, iw = w - 6, ih = h - 6;
	int total = iw + ih;
	for (int off = 0; off < total; off += 18) {
		int x1 = ix + off, y1 = iy;
		int x2 = ix, y2 = iy + off;
		if (x1 > ix + iw - 1) {
			int e = x1 - (ix + iw - 1);
			x1 = ix + iw - 1;
			y1 += e;
		}
		if (y2 > iy + ih - 1) {
			int e = y2 - (iy + ih - 1);
			y2 = iy + ih - 1;
			x2 += e;
		}
		if (y1 <= iy + ih - 1 && x2 <= ix + iw - 1) {
			for (int t = 0; t < 3; t++)
				line(bmp, x1, y1 + t, x2 + t, y2, line_col);
		}
	}
}

/* The same stripes clipped to a rectangle, any pitch, shifted by phase
 * (for barber poles and hatched fills). */
static inline void cass_hatch(BITMAP *bmp, int x, int y, int w, int h, int step, int thick, int phase, int col) {
	int cl, ct, cr, cb;
	if (w <= 0 || h <= 0)
		return;
	get_clip_rect(bmp, &cl, &ct, &cr, &cb);
	add_clip_rect(bmp, x, y, x + w - 1, y + h - 1);
	for (int off = phase % step - step; off < w + h; off += step)
		for (int t = 0; t < thick; t++)
			line(bmp, x + off + t, y, x + off + t - h, y + h, col);
	set_clip_rect(bmp, cl, ct, cr, cb);
}

/* Placeholder X cross in a cell */
static inline void cass_placeholder(BITMAP *bmp, int x, int y, int w, int h, int bg, int bd, int line_col) {
	cass_box(bmp, x, y, w, h, bg, bd, 3);
	int ix = x + 3, iy = y + 3, iw = w - 6, ih = h - 6;
	for (int t = 0; t < 3; t++) {
		line(bmp, ix + t, iy, ix + iw - 1, iy + ih - 1 - t, line_col);
		line(bmp, ix, iy + t, ix + iw - 1 - t, iy + ih - 1, line_col);
		line(bmp, ix + iw - 1 - t, iy, ix, iy + ih - 1 - t, line_col);
		line(bmp, ix + iw - 1, iy + t, ix + t, iy + ih - 1, line_col);
	}
}

/* Gauge bar: teal fill, a cursor line at its end, centred label (or none) */
static inline void cass_gauge(BITMAP *bmp, int x, int y, int w, int h, float value, const char *label) {
	cass_box(bmp, x, y, w, h, OX_GAUGE_BG, OX_BD, 3);
	int ix = x + 3, iy = y + 3, iw = w - 6, ih = h - 6;
	int bar_w = (int)(iw * value);
	if (bar_w > 0)
		rectfill(bmp, ix, iy, ix + bar_w - 1, iy + ih - 1, OX_GAUGE_FG);
	/* Cursor */
	int cur_x = ix + bar_w;
	if (cur_x < ix + iw)
		vline(bmp, cur_x, iy, iy + ih - 1, OX_GAUGE_CUR);
	if (label)
		cass_label(bmp, x + w / 2, y + (h - 8) / 2, label, OX_TEXT);
}

/* Beacon (status lamp): 6 px dark border, red when on, grey when off */
static inline void cass_beacon(BITMAP *bmp, int x, int y, int w, int h, int on, const char *label) {
	cass_box(bmp, x, y, w, h, on ? OX_BCN_ON : OX_BCN_OFF, on ? OX_BCN_ON_BD : OX_BCN_OFF_BD, 6);
	if (label)
		cass_label(bmp, x + w / 2, y + h / 2 - 4, label, OX_TEXT);
}

/* Button states */
enum { CASS_NORMAL, CASS_FOCUS, CASS_PRESSED, CASS_DISABLED };

/* Fill, border and text colours of a button state */
static inline void cass_button_colors(int state, int *bg, int *bd, int *fg) {
	switch (state) {
		case CASS_FOCUS: *bg = OX_BTN_FOC; *bd = OX_BD_FOC; *fg = OX_TEXT; break;
		case CASS_PRESSED: *bg = OX_BTN_PRES; *bd = OX_BD_FOC; *fg = OX_BG; break;
		case CASS_DISABLED: *bg = OX_BTN_DIS; *bd = OX_BD; *fg = OX_TEXT_DIS; break;
		default: *bg = OX_BTN_IDLE; *bd = OX_BD; *fg = OX_TEXT; break;
	}
}

/* Push button: rust box with a 3 px border, label centred */
static inline void cass_button(BITMAP *bmp, int x, int y, int w, int h, const char *label, int state) {
	int bg, bd, fg;
	cass_button_colors(state, &bg, &bd, &fg);
	cass_box(bmp, x, y, w, h, bg, bd, 3);
	if (label)
		cass_label(bmp, x + w / 2, y + h / 2 - 4, label, fg);
}

/* ── PCB palette (CGUI's pcb.ccfg, go-retro examples/cassette/pcb) ───── */

#define PCB_DESK      makecol(0x1E, 0x1E, 0x1E) /* desktop */
#define PCB_WIN       makecol(0x13, 0x13, 0x13) /* window interior */
#define PCB_WIN_BD    makecol(0x4F, 0x4F, 0x4F) /* window frame */
#define PCB_WIN_FOC   makecol(0x90, 0x90, 0x90) /* focused window frame */
#define PCB_WIN_DIS   makecol(0x30, 0x30, 0x30) /* disabled window / popup frame */
#define PCB_WIN_LOCK  makecol(0xCF, 0x41, 0x18) /* locked window frame */
#define PCB_OUTLINE   makecol(0xEE, 0xEE, 0xEE) /* cell outline */
#define PCB_GOLD      makecol(0xC7, 0x8B, 0x00) /* cell border, lines, gauge bar */
#define PCB_GOLD_DIM  makecol(0x5E, 0x45, 0x0A) /* (built) disabled border */
#define PCB_TEAL      makecol(0x00, 0x31, 0x31) /* cell fill */
#define PCB_TEAL_DARK makecol(0x00, 0x19, 0x19) /* pressed / disabled button fill */
#define PCB_BTN       makecol(0x00, 0x8B, 0x8B) /* button fill */
#define PCB_BTN_HOT   makecol(0x2A, 0xB0, 0xB0) /* (built) button under the mouse */
#define PCB_BCN_ON    makecol(0xCF, 0x41, 0x18) /* beacon on */
#define PCB_BCN_ON_BD makecol(0x4C, 0x17, 0x08)
#define PCB_BCN_OFF   makecol(0x40, 0x40, 0x40) /* beacon off */
#define PCB_BCN_OFF_BD makecol(0x20, 0x20, 0x20)
#define PCB_SHADOW    makecol(0x20, 0x20, 0x20)
#define PCB_TEXT      makecol(0xFF, 0xFF, 0xFF)
#define PCB_TEXT_DIS  makecol(0x80, 0x80, 0x80)
#define PCB_INK       makecol(0x00, 0x00, 0x00) /* text on light fills */

/* ── shaped boxes: CGUI corners (square / round / cut), anti-aliased ──── */

enum { CASS_SQUARE, CASS_ROUND, CASS_CUT };

/* Corner types and sizes, in the order top-left, top-right, bottom-right,
 * bottom-left. A size is the radius (round) or the leg of the 45-degree cut. */
typedef struct {
	int type[4];
	float size[4];
} CASS_SHAPE;

static inline CASS_SHAPE cass_shape(int tl, int tr, int br, int bl, float size) {
	CASS_SHAPE s = {{tl, tr, br, bl}, {size, size, size, size}};
	return s;
}

static inline CASS_SHAPE cass_shape_round(float r) { return cass_shape(CASS_ROUND, CASS_ROUND, CASS_ROUND, CASS_ROUND, r); }
static inline CASS_SHAPE cass_shape_square(void) { return cass_shape(CASS_SQUARE, CASS_SQUARE, CASS_SQUARE, CASS_SQUARE, 0); }

/* The shape d px further in: CGUI shrinks a cut by d * (1 - sin(pi/8)) so
 * the band along the diagonal keeps the width of the straight edges. */
static inline CASS_SHAPE cass_shape_inset(CASS_SHAPE s, int d) {
	for (int i = 0; i < 4; i++) {
		if (s.type[i] == CASS_SQUARE)
			continue;
		s.size[i] -= d * (s.type[i] == CASS_CUT ? 0.61731657f : 1.0f);
		if (s.size[i] < 0)
			s.size[i] = 0;
	}
	return s;
}

/* Coverage (0..1) of pixel px, py by the shape filling x, y, w, h. */
static inline float cass_coverage(int px, int py, int x, int y, int w, int h, const CASS_SHAPE *s) {
	static const int sx[4] = {1, -1, -1, 1}, sy[4] = {1, 1, -1, -1};
	float cov = 1;
	if (px < x || px >= x + w || py < y || py >= y + h)
		return 0;
	for (int i = 0; i < 4; i++) {
		float sz = s->size[i], c;
		if (s->type[i] == CASS_SQUARE || sz <= 0)
			continue;
		int cx = sx[i] > 0 ? x : x + w - 1, cy = sy[i] > 0 ? y : y + h - 1;
		float rx = (float)((px - cx) * sx[i]), ry = (float)((py - cy) * sy[i]);
		if (rx > sz || ry > sz)
			continue;
		rx += 0.5f; /* pixel centre */
		ry += 0.5f;
		if (s->type[i] == CASS_ROUND) {
			float dx = rx - sz, dy = ry - sz;
			c = sz - sqrtf(dx * dx + dy * dy) + 0.5f;
		} else
			c = (rx + ry - sz) * 0.70710678f + 0.5f;
		c = c < 0 ? 0 : c > 1 ? 1 : c;
		if (c < cov)
			cov = c;
	}
	return cov;
}

/* col blended over pixel px, py at coverage a (an 8-bit target rounds it). */
static inline void cass_blend_pixel(BITMAP *bmp, int px, int py, int col, float a) {
	int depth = bitmap_color_depth(bmp), cl, ct, cr, cb;
	if (a <= 0)
		return;
	get_clip_rect(bmp, &cl, &ct, &cr, &cb);
	if (px < cl || px > cr || py < ct || py > cb)
		return;
	if (a >= 0.999f || depth == 8) {
		if (a >= 0.5f)
			putpixel(bmp, px, py, col);
		return;
	}
	int d = getpixel(bmp, px, py);
	if (d < 0)
		return;
	int r = (int)(getr_depth(depth, col) * a + getr_depth(depth, d) * (1 - a) + 0.5f);
	int g = (int)(getg_depth(depth, col) * a + getg_depth(depth, d) * (1 - a) + 0.5f);
	int b = (int)(getb_depth(depth, col) * a + getb_depth(depth, d) * (1 - a) + 0.5f);
	putpixel(bmp, px, py, makecol_depth(depth, r, g, b));
}

/* Fill the shape: straight runs with hline, corners pixel by pixel. */
static inline void cass_fill_shape(BITMAP *bmp, int x, int y, int w, int h, const CASS_SHAPE *s, int col) {
	if (w <= 0 || h <= 0)
		return;
	for (int py = y; py < y + h; py++) {
		int lz = 0, rz = 0, top = py - y, bot = y + h - 1 - py;
		for (int i = 0; i < 4; i++) {
			int zone = s->type[i] == CASS_SQUARE ? 0 : (int)s->size[i] + 1;
			if ((i < 2 ? top : bot) >= zone)
				continue;
			if (i == 0 || i == 3)
				lz = zone > lz ? zone : lz;
			else
				rz = zone > rz ? zone : rz;
		}
		if (lz > w)
			lz = w;
		if (rz > w - lz)
			rz = w - lz;
		for (int px = x; px < x + lz; px++)
			cass_blend_pixel(bmp, px, py, col, cass_coverage(px, py, x, y, w, h, s));
		for (int px = x + w - rz; px < x + w; px++)
			cass_blend_pixel(bmp, px, py, col, cass_coverage(px, py, x, y, w, h, s));
		if (x + lz <= x + w - rz - 1)
			hline(bmp, x + lz, py, x + w - rz - 1, col);
	}
}

/* A CGUI cell inside x, y, w, h: an ol px outline, a bd px border, then the
 * fill (a colour < 0 skips that layer), all sharing the shape s. */
static inline void cass_cell_shape(BITMAP *bmp, int x, int y, int w, int h, CASS_SHAPE s, int ol, int ol_col, int bd,
                                   int bd_col, int bg) {
	if (ol > 0 && ol_col >= 0)
		cass_fill_shape(bmp, x, y, w, h, &s, ol_col);
	if (ol > 0) {
		s = cass_shape_inset(s, ol);
		x += ol, y += ol, w -= 2 * ol, h -= 2 * ol;
	}
	if (bd > 0 && bd_col >= 0)
		cass_fill_shape(bmp, x, y, w, h, &s, bd_col);
	if (bd > 0) {
		s = cass_shape_inset(s, bd);
		x += bd, y += bd, w -= 2 * bd, h -= 2 * bd;
	}
	if (bg >= 0)
		cass_fill_shape(bmp, x, y, w, h, &s, bg);
}

/* Only the band between the shape and the shape t px further in (the
 * inside is left untouched): group boxes, focus rings. */
static inline void cass_ring_shape(BITMAP *bmp, int x, int y, int w, int h, const CASS_SHAPE *s, int t, int col) {
	CASS_SHAPE in = cass_shape_inset(*s, t);
	int z = t;
	if (w <= 0 || h <= 0 || t <= 0)
		return;
	for (int i = 0; i < 4; i++)
		if (s->type[i] != CASS_SQUARE && (int)s->size[i] + 1 > z)
			z = (int)s->size[i] + 1;
	for (int py = y; py < y + h; py++) {
		int edge = py - y < z || y + h - 1 - py < z;
		for (int px = x; px < x + w; px++) {
			if (!edge && px == x + z && x + w - z > px)
				px = x + w - z; /* skip the inside of a middle row */
			float a = cass_coverage(px, py, x, y, w, h, s) -
			          cass_coverage(px, py, x + t, y + t, w - 2 * t, h - 2 * t, &in);
			cass_blend_pixel(bmp, px, py, col, a);
		}
	}
}

/* A 1 px anti-aliased line (Wu), for the placeholder cross. */
static inline void cass_aa_line(BITMAP *bmp, float x0, float y0, float x1, float y1, int col) {
	int steep = fabsf(y1 - y0) > fabsf(x1 - x0);
	float t;
	if (steep) {
		t = x0, x0 = y0, y0 = t;
		t = x1, x1 = y1, y1 = t;
	}
	if (x0 > x1) {
		t = x0, x0 = x1, x1 = t;
		t = y0, y0 = y1, y1 = t;
	}
	float grad = x1 > x0 ? (y1 - y0) / (x1 - x0) : 1, yy = y0;
	for (int px = (int)floorf(x0 + 0.5f); px <= (int)floorf(x1 + 0.5f); px++, yy += grad) {
		int iy = (int)floorf(yy);
		float f = yy - iy;
		if (steep) {
			cass_blend_pixel(bmp, iy, px, col, 1 - f);
			cass_blend_pixel(bmp, iy + 1, px, col, f);
		} else {
			cass_blend_pixel(bmp, px, iy, col, 1 - f);
			cass_blend_pixel(bmp, px, iy + 1, col, f);
		}
	}
}

#endif /* UI_CASSETTE_H */
