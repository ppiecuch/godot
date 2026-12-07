/*
 * al_gui_theme.c - theme registry and the drawing helpers shared by themes.
 */

#include <math.h>
#include <stdint.h>
#include <string.h>
#include "al_gui_theme.h"
#include "ui_image.h"

int usetat(char *s, int index, int c);
char *ustrzcpy(char *dest, int size, const char *src);

/* ══ Registry ══════════════════════════════════════════════════════════ */

#if !defined(GUI_HAVE_allegro) && !defined(GUI_HAVE_allegro12) && !defined(GUI_HAVE_mac6) && !defined(GUI_HAVE_mac9) && \
    !defined(GUI_HAVE_retro95) && !defined(GUI_HAVE_retrodesktop) && !defined(GUI_HAVE_simpleui) && \
    !defined(GUI_HAVE_atari_tos) && !defined(GUI_HAVE_cassette) && !defined(GUI_HAVE_classickit)
#error "no theme compiled in: define GUI_HAVE_<id> (see MODULE_DEFINES.txt)"
#endif

/* The themes compiled in (the Makefile passes -DGUI_HAVE_<id> for each
 * entry of GUI_THEMES), in gallery order. */
static GUI_THEME *const all_themes[] = {
#ifdef GUI_HAVE_allegro
	&gui_theme_allegro,
#endif
#ifdef GUI_HAVE_allegro12
	&gui_theme_allegro12,
#endif
#ifdef GUI_HAVE_mac6
	&gui_theme_mac6,
#endif
#ifdef GUI_HAVE_mac9
	&gui_theme_mac9,
#endif
#ifdef GUI_HAVE_retro95
	&gui_theme_retro95,
#endif
#ifdef GUI_HAVE_retrodesktop
	&gui_theme_retrodesktop,
#endif
#ifdef GUI_HAVE_simpleui
	&gui_theme_simpleui,
#endif
#ifdef GUI_HAVE_atari_tos
	&gui_theme_atari_tos,
#endif
#ifdef GUI_HAVE_cassette
	&gui_theme_cassette,
#endif
#ifdef GUI_HAVE_classickit
	&gui_theme_classickit,
#endif
	NULL,
};

GUI_THEME *const *gui_themes(void) { return all_themes; }

int gui_theme_follows_globals(const GUI_THEME *theme) {
#ifdef GUI_HAVE_allegro
	if (theme == &gui_theme_allegro)
		return 1;
#endif
#ifdef GUI_HAVE_allegro12
	if (theme == &gui_theme_allegro12)
		return 1;
#endif
	(void)theme;
	return 0;
}

GUI_THEME *gui_theme_by_name(const char *name) {
	for (int i = 0; all_themes[i]; i++)
		if (strcmp(all_themes[i]->name, name) == 0)
			return all_themes[i];
	return NULL;
}

const char *gui_theme_name(const GUI_THEME *t) {
	if (!t)
		t = gui_theme;
	return t ? t->name : NULL;
}

/* There is no default theme: NULL leaves the context without one (the GUI
 * calls that draw or lay out then do nothing; see gui_has_theme). */
void gui_set_theme(GUI_THEME *t) {
	gui_theme = t;
	if (!t)
		return;
	gui_theme->load(gui_theme);
	gui_theme->loaded = TRUE;
	if (!gui_theme_follows_globals(gui_theme)) {
		gui_fg_color = gui_theme->c.fg;
		gui_mg_color = gui_theme->c.mg;
		gui_bg_color = gui_theme->c.bg;
	}
}

GUI_THEME *gui_get_theme(void) { return gui_theme; }

void gui_themes_exit(void) {
	for (int i = 0; all_themes[i]; i++)
		if (all_themes[i]->loaded) {
			if (all_themes[i]->unload)
				all_themes[i]->unload(all_themes[i]);
			all_themes[i]->loaded = FALSE;
		}
	gui_theme = NULL;
}

/* ══ Fonts ═════════════════════════════════════════════════════════════ */

int gui_font_height(const GUI_FONT *f) {
	if (f->font)
		return text_height(f->font);
	if (f->aa)
		return ((const AAFont *)f->aa)->height;
	return text_height(font);
}

int gui_font_width(const GUI_FONT *f, const char *s) {
	if (f->font)
		return text_length(f->font, s);
	if (f->aa)
		return ui_aa_text_width((const AAFont *)f->aa, s);
	return text_length(font, s);
}

int gui_font_text_ex(BITMAP *b, const GUI_FONT *f, const char *s, int x, int y, int color, int bg) {
	y += f->y_offset;
	if (f->aa) {
		int w = ui_aa_text_width((const AAFont *)f->aa, s);
		if (bg >= 0)
			rectfill(b, x, y, x + w - 1, y + gui_font_height(f) - 1, bg);
		ui_aa_text(b, (const AAFont *)f->aa, s, x, y, color);
		return w;
	}
	FONT *fnt = f->font ? f->font : font;
	textout_ex(b, fnt, s, x, y, color, bg);
	return text_length(fnt, s);
}

int gui_font_text(BITMAP *b, const GUI_FONT *f, const char *s, int x, int y, int color) {
	return gui_font_text_ex(b, f, s, x, y, color, -1);
}

int gui_theme_text(BITMAP *b, int role, const char *s, int x, int y, int color, int centre) {
	const GUI_FONT *old = gui_set_current_font(&gui_theme->fonts[role]);
	int w = gui_textout_ex(b, s, x, y, color, -1, centre);
	gui_set_current_font(old);
	return w;
}

int gui_theme_text_plain(BITMAP *b, int role, const char *s, int x, int y, int color) {
	return gui_font_text(b, &gui_theme->fonts[role], s, x, y, color);
}

int gui_theme_text_width(int role, const char *s) {
	const GUI_FONT *old = gui_set_current_font(&gui_theme->fonts[role]);
	int w = gui_strlen(s);
	gui_set_current_font(old);
	return w;
}

int gui_theme_text_height(int role) { return gui_font_height(&gui_theme->fonts[role]); }

int gui_theme_text_fit(BITMAP *b, int role, const char *s, int x, int y, int w, int color) {
	const GUI_FONT *f = &gui_theme->fonts[role];
	char buf[256];
	if (gui_font_width(f, s) <= w)
		return gui_font_text(b, f, s, x, y, color);
	ustrzcpy(buf, (int)sizeof(buf) - 4, s);
	int len = ustrlen(buf);
	while (len > 0) {
		usetat(buf, len, 0);
		strcat(buf, "...");
		if (gui_font_width(f, buf) <= w)
			break;
		buf[strlen(buf) - 3] = 0;
		len--;
	}
	if (len == 0)
		return 0;
	return gui_font_text(b, f, buf, x, y, color);
}

/* Allegro's _draw_textbox wrapping (without its background fills): lines
 * start at x+pad, y+pad and break before w-pad-2; drawn while they fit
 * above y+h-pad+1. */
int gui_wrap_text(BITMAP *b, int role, const char *thetext, int x, int y, int w, int h, int offset, int color,
                  int wword, int draw) {
	return gui_wrap_text_ex(b, role, thetext, x, y, w, h, offset, color, wword, draw, 0);
}

/* gui_wrap_text with an explicit line pitch (0 = the font height). Text boxes
 * pass the theme's row_h, the pitch d_textbox_proc scrolls by. */
int gui_wrap_text_ex(BITMAP *b, int role, const char *thetext, int x, int y, int w, int h, int offset, int color,
                     int wword, int draw, int pitch) {
	const GUI_FONT *f = &gui_theme->fonts[role];
	int pad = gui_theme->m.textbox_pad;
	int th = gui_font_height(f);
	if (pitch <= 0)
		pitch = th;
	int y1 = y + pad;
	int x1;
	int len;
	int ww = w - pad - 2;
	char s[16];
	char space[16];
	const char *printed = "";
	const char *scanned = "";
	const char *oldscan;
	const char *ignore = NULL;
	const char *tmp, *ptmp;
	int width;
	int line = 0;
	int noignore;
	const int tabsize = 8;

	usetc(space + usetc(space, ' '), 0);

	if (thetext) {
		printed = thetext;
		scanned = thetext;
	}

	while (1) {
		width = 0;

		/* find the next break */
		while (ugetc(scanned)) {
			/* check for a forced break */
			if (ugetc(scanned) == '\n') {
				scanned += uwidth(scanned);
				break;
			}

			/* the next character length */
			usetc(s + usetc(s, ugetc(scanned)), 0);
			len = gui_font_width(f, s);

			/* modify length if its a tab */
			if (ugetc(s) == '\t')
				len = tabsize * gui_font_width(f, space);

			/* check for the end of a line by excess width of next char */
			if (width + len >= ww) {
				/* we have reached end of line do we go back to find start */
				if (wword) {
					oldscan = scanned;
					noignore = FALSE;

					/* go backwards looking for start of word */
					while (ugetc(scanned) != ' ' && ugetc(scanned) != '\t' && ugetc(scanned) != '\n') {
						/* don't wrap too far */
						if (scanned == printed) {
							/* the whole line is filled, so stop here */
							tmp = ptmp = scanned;
							while (ptmp != oldscan) {
								ptmp = tmp;
								tmp += uwidth(tmp);
							}
							scanned = ptmp;
							noignore = TRUE;
							break;
						}
						/* look further backwards to wrap */
						tmp = ptmp = printed;
						while (tmp < scanned) {
							ptmp = tmp;
							tmp += uwidth(tmp);
						}
						scanned = ptmp;
					}
					/* put the space at the end of the line */
					if (!noignore) {
						ignore = scanned;
						scanned += uwidth(scanned);
					} else
						ignore = NULL;

					/* check for endline at the convenient place */
					if (ugetc(scanned) == '\n')
						scanned += uwidth(scanned);
				}
				break;
			}

			/* the character can be added */
			scanned += uwidth(scanned);
			width += len;
		}

		/* check if we are to print it */
		if ((draw) && (line >= offset) && (y1 + th < (y + h - pad + 1))) {
			x1 = x + pad;

			while (printed != scanned) {
				switch (ugetc(printed)) {
					case '\r':
					case '\n':
						break;
					case '\t':
						x1 += tabsize * gui_font_width(f, space);
						break;
					default:
						if (printed != ignore) {
							usetc(s + usetc(s, ugetc(printed)), 0);
							x1 += gui_font_text(b, f, s, x1, y1, color);
						}
				}
				printed += uwidth(printed);
			}
			y1 += pitch;
		}
		printed = scanned;

		line++;

		if (!ugetc(printed))
			return line;
	}
}

/* ══ Primitives ════════════════════════════════════════════════════════ */

void gui_dotted_rect(BITMAP *b, int x1, int y1, int x2, int y2, int fg, int bg) {
	int x = ((x1 + y1) & 1) ? 1 : 0;
	for (int c = x1; c <= x2; c++)
		putpixel(b, c, y1, (((c + y1) & 1) == x) ? fg : bg);
	for (int c = x1; c <= x2; c++)
		putpixel(b, c, y2, (((c + y2) & 1) == x) ? fg : bg);
	for (int c = y1 + 1; c < y2; c++) {
		putpixel(b, x1, c, (((c + x1) & 1) == x) ? fg : bg);
		putpixel(b, x2, c, (((c + x2) & 1) == x) ? fg : bg);
	}
}

void gui_bevel(BITMAP *b, int x, int y, int w, int h, int tl, int br) {
	hline(b, x, y, x + w - 2, tl);
	vline(b, x, y, y + h - 2, tl);
	hline(b, x, y + h - 1, x + w - 1, br);
	vline(b, x + w - 1, y, y + h - 1, br);
}

void gui_bevel2(BITMAP *b, int x, int y, int w, int h, int tl_out, int br_out, int tl_in, int br_in) {
	gui_bevel(b, x, y, w, h, tl_out, br_out);
	gui_bevel(b, x + 1, y + 1, w - 2, h - 2, tl_in, br_in);
}

/* Corner offsets of a rounded rectangle of radius r at row i (0..r-1). */
static int round_inset(int r, int i) {
	double dy = r - i - 0.5;
	double dx = sqrt((double)r * r - dy * dy);
	return (int)(r - dx + 0.5);
}

void gui_round_rectfill(BITMAP *b, int x, int y, int w, int h, int r, int color) {
	r = MIN(r, MIN(w, h) / 2);
	if (r <= 0) {
		rectfill(b, x, y, x + w - 1, y + h - 1, color);
		return;
	}
	for (int i = 0; i < r; i++) {
		int in = round_inset(r, i);
		hline(b, x + in, y + i, x + w - 1 - in, color);
		hline(b, x + in, y + h - 1 - i, x + w - 1 - in, color);
	}
	rectfill(b, x, y + r, x + w - 1, y + h - 1 - r, color);
}

void gui_round_rect(BITMAP *b, int x, int y, int w, int h, int r, int color) {
	r = MIN(r, MIN(w, h) / 2);
	if (r <= 0) {
		rect(b, x, y, x + w - 1, y + h - 1, color);
		return;
	}
	int prev = round_inset(r, 0);
	hline(b, x + prev, y, x + w - 1 - prev, color);
	hline(b, x + prev, y + h - 1, x + w - 1 - prev, color);
	for (int i = 1; i < r; i++) {
		int in = round_inset(r, i);
		/* span from this row's inset to the previous row's, so the curve is connected */
		int a = in, z = MAX(in, prev - 1);
		hline(b, x + a, y + i, x + z, color);
		hline(b, x + w - 1 - z, y + i, x + w - 1 - a, color);
		hline(b, x + a, y + h - 1 - i, x + z, color);
		hline(b, x + w - 1 - z, y + h - 1 - i, x + w - 1 - a, color);
		prev = in;
	}
	vline(b, x, y + r, y + h - 1 - r, color);
	vline(b, x + w - 1, y + r, y + h - 1 - r, color);
}

void gui_checker(BITMAP *b, int x1, int y1, int x2, int y2, int c1, int c2) {
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++)
			putpixel(b, x, y, ((x + y) & 1) ? c2 : c1);
}

void gui_pattern8(BITMAP *b, int x1, int y1, int x2, int y2, const unsigned char pat[8], int fg, int bg) {
	for (int y = y1; y <= y2; y++) {
		unsigned char row = pat[y & 7];
		for (int x = x1; x <= x2; x++)
			putpixel(b, x, y, (row & (0x80 >> (x & 7))) ? fg : bg);
	}
}

int gui_mix(int c1, int c2, int t) {
	int r = getr(c1) + (getr(c2) - getr(c1)) * t / 256;
	int g = getg(c1) + (getg(c2) - getg(c1)) * t / 256;
	int bl = getb(c1) + (getb(c2) - getb(c1)) * t / 256;
	return makecol(r, g, bl);
}

void gui_vgradient(BITMAP *b, int x1, int y1, int x2, int y2, int top, int bottom) {
	int n = MAX(1, y2 - y1);
	for (int y = y1; y <= y2; y++)
		hline(b, x1, y, x2, gui_mix(top, bottom, (y - y1) * 256 / n));
}

void gui_hgradient(BITMAP *b, int x1, int y1, int x2, int y2, int left, int right) {
	int n = MAX(1, x2 - x1);
	for (int x = x1; x <= x2; x++)
		vline(b, x, y1, y2, gui_mix(left, right, (x - x1) * 256 / n));
}

void gui_arrow(BITMAP *b, int cx, int cy, int size, int dir, int color) {
	/* filled triangle with `size` rows: 1, 3, 5, ... pixels */
	for (int i = 0; i < size; i++) {
		int half = i;
		int o = i - size / 2;
		switch (dir) {
			case 0: hline(b, cx - half, cy + o, cx + half, color); break;
			case 1: hline(b, cx - half, cy - o, cx + half, color); break;
			case 2: vline(b, cx + o, cy - half, cy + half, color); break;
			default: vline(b, cx - o, cy - half, cy + half, color); break;
		}
	}
}

void gui_tick(BITMAP *b, int x, int y, int size, int color) {
	/* a check mark in a size x size box, 2 px thick */
	int s3 = size / 3;
	for (int t = 0; t < 2; t++) {
		line(b, x + t, y + size - s3 - 1, x + s3 + t, y + size - 1, color);
		line(b, x + s3 + t, y + size - 1, x + size - 1 + t - 1, y, color);
	}
}

void gui_draw_alpha(BITMAP *b, BITMAP *spr, int x, int y) {
	if (!spr)
		return;
	if (bitmap_color_depth(spr) == 32 && bitmap_color_depth(b) == 32) {
		ui_draw(b, spr, x, y);
		return;
	}
	masked_blit(spr, b, 0, 0, x, y, spr->w, spr->h);
}

void gui_draw_tinted(BITMAP *b, BITMAP *spr, int x, int y, int color) {
	if (!spr)
		return;
	int r = getr(color), g = getg(color), bl = getb(color);
	for (int j = 0; j < spr->h; j++)
		for (int i = 0; i < spr->w; i++) {
			int p = getpixel(spr, i, j);
			int a = bitmap_color_depth(spr) == 32 ? geta32(p) : (p == bitmap_mask_color(spr) ? 0 : 255);
			if (a > 0)
				ui_blend_pixel(b, x + i, y + j, makecol(r, g, bl), a);
		}
}

void gui_blend_rect(BITMAP *b, int x1, int y1, int x2, int y2, int color, int alpha) {
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++)
			ui_blend_pixel(b, x, y, color, alpha);
}
