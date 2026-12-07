/*
 * ui_tos.h - Atari TOS 4.04 GEM desktop pieces (Falcon030), drawn to the
 * measurements of RetroMac's AtariTOS404 theme (Sources/Desktop/GEM/
 * GEMChrome.swift et al., docs/reference/com.retromac.atari.tos404.md).
 *
 * Shared by demo6 and the al_gui "atari_tos" theme (al_gui_theme_atari_tos.c):
 *   - the GEMChrome palette and metrics;
 *   - primitives: black outlines, the raised 3D face, the 50% stipple;
 *   - window gadgets (closer, fuller, iconifier, mover, info line, arrows,
 *     sliders, sizer) with a layout function for any combination of them;
 *   - the menu bar, pulldowns, the dashed separator and the menu tick;
 *   - the dialog box frame and buttons (default = 3 px border, selected =
 *     inverted);
 *   - desktop icons (the original DESKICON.RSC images, tos_assets.h) with
 *     their 72x8 labels;
 *   - fonts: PxPlus IBM VGA 8x16 (VileR, CC BY-SA 4.0) for the system font,
 *     and the 6x6 GEM label font ported from RetroMac.
 *
 * Header-only, for truecolour bitmaps. Call tos_init() before drawing desktop
 * icons and tos_exit() at the end (both are reference counted).
 */

#ifndef UI_TOS_H
#define UI_TOS_H

#include <ctype.h>
#include <string.h>
#include "al_gfx.h"
#include "ui_image.h"
#include "tos_assets.h"
#include "tos_font_vga.h"
#include "tos_font_small.h"

/* ── Palette (RetroMac GEMChrome) ──────────────────────────────────── */

#define TOS_DESK  makecol(0x9E, 0xBE, 0xFF)
#define TOS_FACE  makecol(0xCF, 0xCF, 0xCF)
#define TOS_SHADE makecol(0xB2, 0xB2, 0xB2)
#define TOS_WHITE makecol(255, 255, 255)
#define TOS_BLACK makecol(0, 0, 0)

/* ── Metrics ───────────────────────────────────────────────────────── */

#define TOS_BAR_H    19 /* menu bar: 18 white rows + 1 black */
#define TOS_CHAR_W   8  /* system font cell */
#define TOS_ROW_H    16
#define TOS_CELL_W   80 /* desktop icon cell */
#define TOS_CELL_H   51
#define TOS_ICON_IN  20 /* icon picture inset in its cell */
#define TOS_LABEL_W  72
#define TOS_LABEL_H  8
#define TOS_GADGET   23 /* a window gadget including its line */
#define TOS_INFO_H   18 /* info line including its lines */

#define TOS_FONT  (&vga16_font)
#define TOS_SMALL (&gemsmall_font)

typedef struct {
	int x, y, w, h;
} TosRect;

static inline TosRect tos_rc(int x, int y, int w, int h) {
	TosRect r = {x, y, w, h};
	return r;
}
static inline TosRect tos_inset(TosRect r, int d) { return tos_rc(r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d); }
static inline int tos_mid_x(TosRect r) { return r.x + r.w / 2; }
static inline int tos_mid_y(TosRect r) { return r.y + r.h / 2; }

/* ── Primitives ────────────────────────────────────────────────────── */

static inline void tos_fill(BITMAP *b, TosRect r, int c) {
	if (r.w > 0 && r.h > 0)
		rectfill(b, r.x, r.y, r.x + r.w - 1, r.y + r.h - 1, c);
}

/* A black outline `width` pixels thick inside r. */
static inline void tos_outline(BITMAP *b, TosRect r, int width) {
	tos_fill(b, tos_rc(r.x, r.y, r.w, width), TOS_BLACK);
	tos_fill(b, tos_rc(r.x, r.y + r.h - width, r.w, width), TOS_BLACK);
	tos_fill(b, tos_rc(r.x, r.y, width, r.h), TOS_BLACK);
	tos_fill(b, tos_rc(r.x + r.w - width, r.y, width, r.h), TOS_BLACK);
}

/* Raised face: white along top/left, shade along bottom/right. */
static inline void tos_raised(BITMAP *b, TosRect r) {
	tos_fill(b, r, TOS_FACE);
	tos_fill(b, tos_rc(r.x, r.y, r.w - 1, 1), TOS_WHITE);
	tos_fill(b, tos_rc(r.x, r.y, 1, r.h - 1), TOS_WHITE);
	tos_fill(b, tos_rc(r.x + 1, r.y + r.h - 1, r.w - 1, 1), TOS_SHADE);
	tos_fill(b, tos_rc(r.x + r.w - 1, r.y + 1, 1, r.h - 1), TOS_SHADE);
}

/* Sunken face (a raised face upside down): what a held gadget looks like. */
static inline void tos_sunken(BITMAP *b, TosRect r) {
	tos_fill(b, r, TOS_SHADE);
	tos_fill(b, tos_rc(r.x, r.y, r.w - 1, 1), TOS_BLACK);
	tos_fill(b, tos_rc(r.x, r.y, 1, r.h - 1), TOS_BLACK);
	tos_fill(b, tos_rc(r.x + 1, r.y + r.h - 1, r.w - 1, 1), TOS_FACE);
	tos_fill(b, tos_rc(r.x + r.w - 1, r.y + 1, 1, r.h - 1), TOS_FACE);
}

/* A window gadget: 1 px black line around a raised face. */
static inline void tos_gadget(BITMAP *b, TosRect r) {
	tos_outline(b, r, 1);
	tos_raised(b, tos_inset(r, 1));
}

/* Half the pixels, alternately: GEM's stipple for tracks and dimmed text. */
static inline void tos_checker(BITMAP *b, TosRect r, int c) {
	for (int y = r.y; y < r.y + r.h; y++)
		for (int x = r.x + ((r.x + y) & 1); x < r.x + r.w; x += 2)
			putpixel(b, x, y, c);
}

/* A one-colour bitmap: '#' set, anything else clear. */
static inline void tos_glyph_art(BITMAP *b, const char *const *rows, int n, int x, int y, int c) {
	for (int j = 0; j < n; j++)
		for (int i = 0; rows[j][i]; i++)
			if (rows[j][i] == '#')
				putpixel(b, x + i, y + j, c);
}
#define TOS_ART(b, rows, x, y, c) tos_glyph_art(b, rows, (int)(sizeof(rows) / sizeof(rows[0])), x, y, c)

/* A two-colour bitmap (mouse forms): '#' ink, '.' paper, others clear. */
static inline void tos_glyph_art2(BITMAP *b, const char *const *rows, int n, int x, int y, int ink, int paper) {
	for (int j = 0; j < n; j++)
		for (int i = 0; rows[j][i]; i++) {
			if (rows[j][i] == '#')
				putpixel(b, x + i, y + j, ink);
			else if (rows[j][i] == '.')
				putpixel(b, x + i, y + j, paper);
		}
}
#define TOS_ART2(b, rows, x, y, ink, paper) \
	tos_glyph_art2(b, rows, (int)(sizeof(rows) / sizeof(rows[0])), x, y, ink, paper)

/* The dashed separator: six dots every eight pixels, alternating rows. */
static inline void tos_dash_rule(BITMAP *b, int x0, int x1, int y) {
	for (int x = x0; x + 8 <= x1; x += 8)
		for (int c = 1; c <= 6; c++)
			putpixel(b, x + c, y + (c + 1) % 2, TOS_BLACK);
}

/* ── Text ──────────────────────────────────────────────────────────── */

/* System font text, top of the 16-row cell at y. */
static inline void tos_text(BITMAP *b, const char *s, int x, int y, int c) { textout_ex(b, TOS_FONT, s, x, y, c, -1); }
static inline int tos_text_w(const char *s) { return text_length(TOS_FONT, s); }
static inline void tos_text_centre(BITMAP *b, TosRect r, const char *s, int y, int c) {
	tos_text(b, s, tos_mid_x(r) - tos_text_w(s) / 2, y, c);
}

/* 6x6 label font: GEM file names were upper case. */
static inline void tos_upper(char *dst, int size, const char *s) {
	int n = 0;
	for (; *s && n < size - 1; s++)
		dst[n++] = (char)toupper((unsigned char)*s);
	dst[n] = 0;
}
static inline void tos_small_text(BITMAP *b, const char *s, int x, int y, int c) {
	char up[32];
	tos_upper(up, (int)sizeof(up), s);
	textout_ex(b, TOS_SMALL, up, x, y, c, -1);
}

/* ── Bitmaps (RetroMac GEMChrome, read off TOS 4.04 screenshots) ───── */

static const char *const tos_close_mark[] = {".#####.", "..###..", "#.###.#", "#..#..#", "##.#.##", "##...##",
                                             "##.#.##", "#..#..#", "#.###.#", "..###..", ".#####."};
static const char *const tos_full_mark[] = {".#####", "######", "##....", "##....", "##.###", "##.###",
                                            "##..##", "##..##", "##..##", "##..##", "######", ".####."};
static const char *const tos_size_mark[] = {"#######", "#.....#", "#.....#", "#..####", "#..#..#", "#..#..#",
                                            "####..#"};
static const char *const tos_tick[] = {"       #", "       #", "      ##", "      ##", "     ## ", "     ## ", "#   ##  ",
                                       "#   ##  ", "## ##   ", " # ##   ", " ###    ", "  ##    ", "  #     "};
static const char *const tos_fuji[] = {
	"          ## ### ##          ", "          ## ### ##          ", "          ## ### ##          ",
	"          ## ### ##          ", "          ## ### ##          ", "          ## ### ##          ",
	"         ### ### ###         ", "         ### ### ###         ", "         ### ### ###         ",
	"         ### ### ###         ", "        #### ### ####        ", "        #### ### ####        ",
	"       ##### ### #####       ", "      #####  ###  #####      ", "     ######  ###  ######     ",
	"   #######   ###   #######   ", "#########    ###    #########", "########     ###     ########",
	"######       ###       ######", "####         ###         ####", "                             ",
	"   #  ######  #    #####   ##", "  ### ###### ###   ######  ##", "  ###   ##   ###   ##  ### ##",
	" ## ##  ##  ## ##  ##  ### ##", " ## ##  ##  ## ##  ## ###  ##", "####### ## ####### ## ##   ##",
	"####### ## ####### ## ###  ##", "##   ## ## ##   ## ##  ### ##", "##   ## ## ##   ## ##   ## ##",
};
/* Hollow scroll arrow pointing up; other directions are derived. */
static const char *const tos_arrow_up[] = {"...#...", "..#.#..", ".#...#.", "##...##",
                                           "..#.#..", "..#.#..", "..#.#..", "..###.."};
/* AES 4.1 iconifier (SMALLER): a small window in the lower left corner of
 * the gadget, in the same 7 px wide style as the sizer mark. */
static const char *const tos_smaller_mark[] = {"#######", "#.....#", "#.....#", "#.....#",
                                               "####..#", "####..#", "#######"};

/* dir: 0 up, 1 down, 2 left, 3 right */
static inline void tos_arrow(BITMAP *b, TosRect r, int dir, int c) {
	int n = 8, w = 7;
	int aw = (dir < 2) ? w : n, ah = (dir < 2) ? n : w;
	int ox = tos_mid_x(r) - aw / 2, oy = tos_mid_y(r) - ah / 2;
	for (int j = 0; j < n; j++)
		for (int i = 0; i < w; i++) {
			if (tos_arrow_up[j][i] != '#')
				continue;
			switch (dir) {
				case 0: putpixel(b, ox + i, oy + j, c); break;
				case 1: putpixel(b, ox + i, oy + (n - 1 - j), c); break;
				case 2: putpixel(b, ox + j, oy + i, c); break;
				default: putpixel(b, ox + (n - 1 - j), oy + i, c); break;
			}
		}
}

/* ── Desktop icons (DESKICON.RSC) ──────────────────────────────────── */

enum {
	TOS_IC_DISK, TOS_IC_FLOPPY, TOS_IC_FOLDER, TOS_IC_GAMES, TOS_IC_PAINT, TOS_IC_PENCIL, TOS_IC_PROGRAM,
	TOS_IC_TEXT, TOS_IC_TOOLS, TOS_IC_TRASH, TOS_IC_TRASH_FULL, TOS_IC_COUNT
};

static const EmbeddedImage *const tos_icon_src[TOS_IC_COUNT][2] = {
	{&tos_gem_disk, &tos_gem_disk_sel},       {&tos_gem_floppy, &tos_gem_floppy_sel},
	{&tos_gem_folder, &tos_gem_folder_sel},   {&tos_gem_games, &tos_gem_games_sel},
	{&tos_gem_paint, &tos_gem_paint_sel},     {&tos_gem_pencil, &tos_gem_pencil_sel},
	{&tos_gem_program, &tos_gem_program_sel}, {&tos_gem_text, &tos_gem_text_sel},
	{&tos_gem_tools, &tos_gem_tools_sel},     {&tos_gem_trash, &tos_gem_trash_sel},
	{&tos_gem_trash_full, &tos_gem_trash_full_sel},
};

/* [icon][selected], 32x32 RGBA; valid between tos_init() and tos_exit(). */
static BITMAP *tos_icon_bmp[TOS_IC_COUNT][2];
static int tos_refs;

static inline void tos_init(void) {
	if (tos_refs++)
		return;
	for (int i = 0; i < TOS_IC_COUNT; i++)
		for (int s = 0; s < 2; s++)
			tos_icon_bmp[i][s] = ui_image_load(tos_icon_src[i][s]);
}

static inline void tos_exit(void) {
	if (tos_refs <= 0 || --tos_refs)
		return;
	for (int i = 0; i < TOS_IC_COUNT; i++)
		for (int s = 0; s < 2; s++) {
			destroy_bitmap(tos_icon_bmp[i][s]);
			tos_icon_bmp[i][s] = NULL;
		}
}

/* The 72x8 label under a desktop icon: white with black text, or black
 * with white text when selected; the text centred in 6 px cells. */
static inline void tos_icon_label(BITMAP *b, int x, int y, const char *name, int sel) {
	TosRect lr = tos_rc(x, y, TOS_LABEL_W, TOS_LABEL_H);
	tos_fill(b, lr, sel ? TOS_BLACK : TOS_WHITE);
	int tw = (int)strlen(name) * 6;
	tos_small_text(b, name, lr.x + (TOS_LABEL_W - tw) / 2, lr.y + 1, sel ? TOS_WHITE : TOS_BLACK);
}

/* An icon in its 80x51 cell: picture 20 in, white 72x8 label underneath
 * (black with white text when selected), drive letter at icon + (13, 19). */
static inline void tos_desk_icon(BITMAP *b, int cx, int cy, int icon, const char *name, char letter, int sel) {
	ui_draw(b, tos_icon_bmp[icon][sel ? 1 : 0], cx + TOS_ICON_IN, cy);
	if (letter) {
		char s[2] = {letter, 0};
		tos_small_text(b, s, cx + TOS_ICON_IN + 13, cy + 19, TOS_BLACK);
	}
	tos_icon_label(b, cx, cy + 32, name, sel);
}

/* ── Menu bar and pulldowns ────────────────────────────────────────── */

/* The bar: white with a black bottom line. */
static inline void tos_menu_bar(BITMAP *b, int x, int y, int w) {
	tos_fill(b, tos_rc(x, y, w, TOS_BAR_H - 1), TOS_WHITE);
	tos_fill(b, tos_rc(x, y + TOS_BAR_H - 1, w, 1), TOS_BLACK);
}

/* Width of a bar title: a space either side. */
static inline int tos_menu_title_w(const char *s) { return tos_text_w(s) + 2 * TOS_CHAR_W; }

/* A bar title at (x, y = bar top); the open one is inverted. */
static inline void tos_menu_title(BITMAP *b, int x, int y, const char *s, int open) {
	if (open)
		tos_fill(b, tos_rc(x + 1, y + 1, tos_menu_title_w(s) - 2, TOS_BAR_H - 2), TOS_BLACK);
	tos_text(b, s, x + TOS_CHAR_W, y + 1, open ? TOS_WHITE : TOS_BLACK);
}

/* Pulldown box: white, 1 px black border. */
static inline void tos_menu_box(BITMAP *b, TosRect m) {
	tos_fill(b, m, TOS_WHITE);
	tos_outline(b, m, 1);
}

/* One 16 px pulldown row r (inside the border). title NULL = separator.
 * Text 17 px in, the tick in the two cells before it; dimmed rows are
 * stippled white, the hovered row inverted. */
static inline void tos_menu_row(BITMAP *b, TosRect r, const char *title, int ticked, int dimmed, int hovered) {
	if (!title) {
		tos_dash_rule(b, r.x, r.x + r.w, r.y + 6);
		return;
	}
	int sel = hovered && !dimmed;
	if (sel)
		tos_fill(b, r, TOS_BLACK);
	int ink = sel ? TOS_WHITE : TOS_BLACK;
	if (ticked)
		TOS_ART(b, tos_tick, r.x + 2, r.y + 2, ink);
	tos_text(b, title, r.x + 17, r.y, ink);
	if (dimmed)
		tos_checker(b, r, TOS_WHITE);
}

/* ── Window ────────────────────────────────────────────────────────── */

/* tos_window_layout() parts (GEM's wind_create kind bits) */
#define TOS_W_NAME    0x001 /* title bar (mover); always drawn */
#define TOS_W_CLOSER  0x002
#define TOS_W_FULLER  0x004
#define TOS_W_INFO    0x008
#define TOS_W_SIZER   0x010
#define TOS_W_VSLIDE  0x020 /* up/down arrows and the vertical slider */
#define TOS_W_HSLIDE  0x040 /* left/right arrows and the horizontal slider */
#define TOS_W_SMALLER 0x080 /* AES 4.1 iconifier, left of the fuller */
#define TOS_W_ALL     (TOS_W_NAME | TOS_W_CLOSER | TOS_W_FULLER | TOS_W_INFO | TOS_W_SIZER | TOS_W_VSLIDE | TOS_W_HSLIDE)

typedef struct {
	int parts;
	TosRect frame;
	TosRect close_box, full_box, small_box, title_bar, info_line;
	TosRect content_box, content; /* content = inside its black line */
	TosRect up_box, down_box, v_track, left_box, right_box, h_track, size_box;
	TosRect v_column, h_row; /* the whole right column / bottom row */
} TosWindow;

/* Where every gadget of a window goes. Neighbouring gadgets share their
 * 1 px lines. The right column exists with VSLIDE, the bottom row with
 * HSLIDE; a SIZER without sliders sits at the foot of an empty right
 * column, as the AES builds its vertical bar for SIZER too. */
static inline void tos_window_layout(TosWindow *L, TosRect w, int parts) {
	const int g = TOS_GADGET, W = w.w, H = w.h;
	TosRect none = {0, 0, 0, 0};
	int sizer = (parts & TOS_W_SIZER) != 0;
	int hrow = (parts & TOS_W_HSLIDE) != 0;
	int vcol = (parts & TOS_W_VSLIDE) || (sizer && !hrow);
#define AT(px, py, pw, ph) tos_rc(w.x + (px), w.y + (py), (pw), (ph))
	memset(L, 0, sizeof(*L));
	L->parts = parts;
	L->frame = w;
	int left = 0, right = W;
	if (parts & TOS_W_CLOSER) {
		L->close_box = AT(0, 0, g, g);
		left = g - 1;
	}
	if (parts & TOS_W_FULLER) {
		L->full_box = AT(right - g, 0, g, g);
		right -= g - 1;
	}
	if (parts & TOS_W_SMALLER) {
		L->small_box = AT(right - g, 0, g, g);
		right -= g - 1;
	}
	L->title_bar = AT(left, 0, right - left, g);
	int content_top = g - 1;
	if (parts & TOS_W_INFO) {
		L->info_line = AT(0, g - 1, W, TOS_INFO_H);
		content_top += TOS_INFO_H - 1;
	}
	L->content_box = AT(0, content_top, W - (vcol ? g - 1 : 0), H - content_top - (hrow ? g - 1 : 0));
	L->content = tos_inset(L->content_box, 1);
	if (vcol) {
		int bottom = (hrow || sizer) ? H - g + 1 : H; /* column end, exclusive */
		L->v_column = AT(W - g, content_top, g, bottom - content_top);
		if (parts & TOS_W_VSLIDE) {
			L->up_box = AT(W - g, content_top, g, g);
			L->down_box = AT(W - g, bottom - g, g, g);
			L->v_track = tos_rc(w.x + W - g, L->up_box.y + g - 1, g, L->down_box.y - (L->up_box.y + g) + 2);
		}
	}
	if (hrow) {
		int end = (vcol || sizer) ? W - g + 1 : W;
		L->h_row = AT(0, H - g, end, g);
		L->left_box = AT(0, H - g, g, g);
		L->right_box = AT(end - g, H - g, g, g);
		L->h_track = tos_rc(L->left_box.x + g - 1, w.y + H - g, L->right_box.x - (L->left_box.x + g) + 2, g);
	}
	L->size_box = sizer ? AT(W - g, H - g, g, g) : none;
#undef AT
}

/* A slider thumb: length = visible share, position = scrolled share. */
static inline TosRect tos_thumb(TosRect track, int vertical, float visible, float pos) {
	int len = vertical ? track.h : track.w;
	int t = (int)(len * visible + 0.5f);
	if (t < TOS_GADGET)
		t = TOS_GADGET;
	if (t > len) /* a track shorter than a gadget */
		t = len;
	int off = (int)((len - t) * pos + 0.5f);
	return vertical ? tos_rc(track.x, track.y + off, track.w, t) : tos_rc(track.x + off, track.y, t, track.h);
}

/* A slider track: white, stippled black inside its line. */
static inline void tos_track(BITMAP *b, TosRect r) {
	tos_fill(b, r, TOS_WHITE);
	tos_checker(b, tos_inset(r, 1), TOS_BLACK);
	tos_outline(b, r, 1);
}

/* A gadget holding a mark; pressed (held) gadgets are drawn sunken. */
static inline void tos_gadget_state(BITMAP *b, TosRect r, int pressed) {
	if (pressed) {
		tos_outline(b, r, 1);
		tos_sunken(b, tos_inset(r, 1));
	} else
		tos_gadget(b, r);
}

/* Which gadget is held (tos_window `pressed`). */
enum { TOS_WP_NONE, TOS_WP_CLOSE, TOS_WP_FULL, TOS_WP_SMALL, TOS_WP_SIZE };

/* The window chrome: gadgets, title (centred, 3 px down), info line, the
 * white work area and its line, arrows and sliders. Inactive windows keep
 * their gadgets but draw the marks white and the info text grey. Slider
 * thumbs from visible/pos shares (0..1). The caller draws the content. */
static inline void tos_window(BITMAP *b, const TosWindow *L, const char *title, const char *info, int active,
                              float vvis, float vpos, float hvis, float hpos, int pressed) {
	const int g = TOS_GADGET;
	int ink = active ? TOS_BLACK : TOS_WHITE;
	if (L->parts & TOS_W_CLOSER) {
		tos_gadget_state(b, L->close_box, pressed == TOS_WP_CLOSE);
		TOS_ART(b, tos_close_mark, L->close_box.x + (g - 7) / 2, L->close_box.y + (g - 11) / 2, ink);
	}
	if (L->parts & TOS_W_FULLER) {
		tos_gadget_state(b, L->full_box, pressed == TOS_WP_FULL);
		TOS_ART(b, tos_full_mark, L->full_box.x + (g - 6) / 2, L->full_box.y + (g - 12) / 2, ink);
	}
	if (L->parts & TOS_W_SMALLER) {
		tos_gadget_state(b, L->small_box, pressed == TOS_WP_SMALL);
		TOS_ART(b, tos_smaller_mark, tos_mid_x(L->small_box) - 4, tos_mid_y(L->small_box) - 4, ink);
	}
	tos_gadget(b, L->title_bar);
	if (title)
		tos_text_centre(b, L->title_bar, title, L->title_bar.y + 3, ink);

	if (L->parts & TOS_W_INFO) {
		tos_fill(b, L->info_line, TOS_WHITE);
		tos_outline(b, L->info_line, 1);
		if (info)
			tos_text(b, info, L->info_line.x + 8, L->info_line.y + 1, active ? TOS_BLACK : TOS_SHADE);
	}

	if (L->content_box.h > 0) {
		tos_fill(b, L->content_box, TOS_WHITE);
		tos_outline(b, L->content_box, 1);
	}

	if (L->parts & TOS_W_VSLIDE) {
		tos_gadget(b, L->up_box);
		tos_arrow(b, L->up_box, 0, ink);
		tos_gadget(b, L->down_box);
		tos_arrow(b, L->down_box, 1, ink);
	} else if (L->v_column.w > 0) {
		tos_gadget(b, L->v_column); /* sizer without sliders: an empty bar above it */
	}
	if (L->parts & TOS_W_HSLIDE) {
		tos_gadget(b, L->left_box);
		tos_arrow(b, L->left_box, 2, ink);
		tos_gadget(b, L->right_box);
		tos_arrow(b, L->right_box, 3, ink);
	}
	if (L->parts & TOS_W_VSLIDE) {
		tos_track(b, L->v_track);
		tos_gadget(b, tos_thumb(L->v_track, 1, vvis, vpos));
	}
	if (L->parts & TOS_W_HSLIDE) {
		tos_track(b, L->h_track);
		tos_gadget(b, tos_thumb(L->h_track, 0, hvis, hpos));
	}
	if (L->parts & TOS_W_SIZER) {
		tos_gadget_state(b, L->size_box, pressed == TOS_WP_SIZE);
		TOS_ART(b, tos_size_mark, tos_mid_x(L->size_box) - 4, tos_mid_y(L->size_box) - 4, ink);
	}
}

/* ── Dialogs ───────────────────────────────────────────────────────── */

/* Grey edge + two white rows outside top/left, three shade rows bottom/right,
 * then three black lines around the grey face. The face is inset(r, 6). */
static inline void tos_dialog_box(BITMAP *b, TosRect r) {
	tos_fill(b, r, TOS_SHADE);
	tos_fill(b, tos_rc(r.x, r.y, r.w - 3, 1), TOS_FACE);
	tos_fill(b, tos_rc(r.x, r.y, 1, r.h - 3), TOS_FACE);
	tos_fill(b, tos_rc(r.x + 1, r.y + 1, r.w - 4, 2), TOS_WHITE);
	tos_fill(b, tos_rc(r.x + 1, r.y + 1, 2, r.h - 4), TOS_WHITE);
	TosRect in = tos_inset(r, 3);
	tos_fill(b, in, TOS_FACE);
	tos_outline(b, in, 3);
}

/* Border of a button: 3 px for the default (EXIT|DEFAULT) one, else 1. */
static inline int tos_button_border(int is_default) { return is_default ? 3 : 1; }

/* Button frame and face; the face is inset by tos_button_border(). Selected
 * buttons are inverted. Returns the text colour. */
static inline int tos_button_frame(BITMAP *b, TosRect r, int is_default, int pressed) {
	int lw = tos_button_border(is_default);
	tos_outline(b, r, lw);
	TosRect in = tos_inset(r, lw);
	if (pressed)
		tos_fill(b, in, TOS_BLACK);
	else
		tos_raised(b, in);
	return pressed ? TOS_WHITE : TOS_BLACK;
}

static inline void tos_button(BITMAP *b, TosRect r, const char *title, int is_default, int pressed) {
	int ink = tos_button_frame(b, r, is_default, pressed);
	tos_text_centre(b, r, title, tos_mid_y(r) - 8, ink);
}

#endif /* UI_TOS_H */
