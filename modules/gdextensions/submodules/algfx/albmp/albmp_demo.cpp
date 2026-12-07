/**************************************************************************/
/*  albmp_demo.cpp                                                        */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

// render_demo(): demos/demo.c of the al_gfx project as a method.

#include "albmp_internal.h"

// ============================================================================
// Demo rendering — reimplementation of demo.c as a method
// ============================================================================

// Demo grid configuration
#define DEMO_COLS 4
#define DEMO_ROWS 4
#define DEMO_CELL_W 200
#define DEMO_CELL_H 150
#define DEMO_PADDING 2
#define DEMO_SCREEN_W (DEMO_COLS * DEMO_CELL_W)
#define DEMO_SCREEN_H (DEMO_ROWS * DEMO_CELL_H + 30)

#define DEMO_CELL_X(col) ((col) * DEMO_CELL_W)
#define DEMO_CELL_Y(row) ((row) * DEMO_CELL_H + 30)

static void _demo_draw_cell(BITMAP *b, int col, int row, const char *label) {
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);
	int border = algfx_makecol(80, 80, 80);
	int bg = algfx_makecol(20, 20, 30);
	algfx_rectfill(b, x + DEMO_PADDING, y + DEMO_PADDING,
			x + DEMO_CELL_W - DEMO_PADDING - 1, y + DEMO_CELL_H - DEMO_PADDING - 1, bg);
	algfx_rect(b, x + DEMO_PADDING, y + DEMO_PADDING,
			x + DEMO_CELL_W - DEMO_PADDING - 1, y + DEMO_CELL_H - DEMO_PADDING - 1, border);
	algfx_textout_ex(b, algfx_font, label, x + 5, y + 5, algfx_makecol(255, 255, 0), -1);
}

static void _demo_primitives(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Primitives");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);
	int cx = x + DEMO_CELL_W / 2;
	int cy = y + DEMO_CELL_H / 2;

	srand(42);
	for (int i = 0; i < 100; i++) {
		int px = x + 10 + (rand() % 80);
		int py = y + 20 + (rand() % 100);
		int c = algfx_makecol(rand() % 256, rand() % 256, rand() % 256);
		algfx_putpixel(b, px, py, c);
	}
	for (int i = 0; i < 16; i++) {
		float angle = i * AL_PI / 8.0f;
		int x2 = cx + 50 + (int)(60 * cosf(angle));
		int y2 = cy + (int)(50 * sinf(angle));
		int c = algfx_makecol(128 + i * 8, 64, 255 - i * 8);
		algfx_line(b, cx + 50, cy, x2, y2, c);
	}
	algfx__allegro_hline(b, x + 100, y + DEMO_CELL_H - 20, x + DEMO_CELL_W - 10, algfx_makecol(0, 255, 0));
	algfx__allegro_vline(b, x + DEMO_CELL_W - 20, y + 20, y + DEMO_CELL_H - 10, algfx_makecol(0, 255, 255));
}

static void _demo_rectangles(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Rectangles");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	for (int i = 0; i < 5; i++) {
		int c = algfx_makecol(50 + i * 40, 100, 200 - i * 30);
		algfx_rect(b, x + 10 + i * 8, y + 25 + i * 8, x + 90 - i * 8, y + 105 - i * 8, c);
	}
	for (int i = 0; i < 8; i++) {
		int c = algfx_makecol(255 - i * 20, i * 30, 128);
		algfx_rectfill(b, x + 100 + i * 10, y + 30 + i * 10, x + 120 + i * 10, y + 50 + i * 10, c);
	}
}

static void _demo_circles(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Circles/Ellipses");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);
	int cx = x + 50;
	int cy = y + 75;

	for (int r = 5; r <= 40; r += 5) {
		int c = algfx_makecol(r * 6, 255 - r * 5, 128);
		algfx_circle(b, cx, cy, r, c);
	}
	algfx_circlefill(b, x + 120, y + 50, 25, algfx_makecol(200, 100, 50));
	algfx_circle(b, x + 120, y + 50, 25, algfx_makecol(255, 200, 100));
	algfx_ellipse(b, x + 150, y + 100, 40, 20, algfx_makecol(100, 200, 255));
	algfx_ellipsefill(b, x + 120, y + 110, 25, 15, algfx_makecol(150, 50, 200));
}

static void _demo_polygons(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Triangles/Polygons");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	algfx_triangle(b, x + 30, y + 110, x + 70, y + 30, x + 110, y + 110, algfx_makecol(255, 100, 100));

	int pentagon[10];
	int pcx = x + 155, pcy = y + 70;
	for (int i = 0; i < 5; i++) {
		float angle = -AL_PI / 2 + i * 2 * AL_PI / 5;
		pentagon[i * 2] = pcx + (int)(35 * cosf(angle));
		pentagon[i * 2 + 1] = pcy + (int)(35 * sinf(angle));
	}
	algfx_polygon(b, 5, pentagon, algfx_makecol(100, 200, 100));

	int tx = x + 60, ty = y + 65;
	algfx_line(b, tx, ty - 20, tx - 25, ty + 20, algfx_makecol(255, 255, 0));
	algfx_line(b, tx - 25, ty + 20, tx + 25, ty + 20, algfx_makecol(255, 255, 0));
	algfx_line(b, tx + 25, ty + 20, tx, ty - 20, algfx_makecol(255, 255, 0));
}

static void _demo_arcs(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Arcs/Splines");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	algfx_arc(b, x + 50, y + 70, algfx_itofix(0), algfx_itofix(64), 30, algfx_makecol(255, 100, 100));
	algfx_arc(b, x + 50, y + 70, algfx_itofix(64), algfx_itofix(128), 35, algfx_makecol(100, 255, 100));
	algfx_arc(b, x + 50, y + 70, algfx_itofix(128), algfx_itofix(192), 40, algfx_makecol(100, 100, 255));
	algfx_arc(b, x + 50, y + 70, algfx_itofix(192), algfx_itofix(256), 45, algfx_makecol(255, 255, 100));

	int points[8] = {
		x + 100, y + 100,
		x + 120, y + 30,
		x + 160, y + 120,
		x + 185, y + 50
	};
	algfx_spline(b, points, algfx_makecol(255, 128, 255));
	for (int i = 0; i < 4; i++) {
		algfx_circlefill(b, points[i * 2], points[i * 2 + 1], 3, algfx_makecol(255, 255, 255));
	}
}

static void _demo_text(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Text Rendering");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	algfx_textout_ex(b, algfx_font, "Left aligned", x + 10, y + 30, algfx_makecol(255, 255, 255), -1);
	algfx_textout_centre_ex(b, algfx_font, "Centered", x + DEMO_CELL_W / 2, y + 50, algfx_makecol(255, 200, 100), -1);
	algfx_textout_right_ex(b, algfx_font, "Right aligned", x + DEMO_CELL_W - 10, y + 70, algfx_makecol(100, 200, 255), -1);
	algfx_textout_ex(b, algfx_font, "With BG", x + 10, y + 90, algfx_makecol(0, 0, 0), algfx_makecol(200, 200, 0));
	algfx_textprintf_ex(b, algfx_font, x + 10, y + 110, algfx_makecol(200, 255, 200), -1, "Value: %d", 42);
	algfx_textprintf_ex(b, algfx_font, x + 10, y + 125, algfx_makecol(200, 200, 255), -1, "Pi: %.2f", 3.14159);
}

static void _demo_blitting(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Blit/Sprites");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	BITMAP *sprite = algfx_create_bitmap(24, 24);
	algfx_clear_to_color(sprite, algfx_makecol(255, 0, 255));
	algfx_circlefill(sprite, 12, 12, 10, algfx_makecol(255, 220, 180));
	algfx_circle(sprite, 12, 12, 10, algfx_makecol(0, 0, 0));
	algfx_putpixel(sprite, 8, 9, algfx_makecol(0, 0, 0));
	algfx_putpixel(sprite, 16, 9, algfx_makecol(0, 0, 0));
	algfx_arc(sprite, 12, 14, algfx_itofix(64), algfx_itofix(192), 4, algfx_makecol(200, 50, 50));

	algfx_blit(sprite, b, 0, 0, x + 20, y + 40, 24, 24);
	algfx_textout_ex(b, algfx_font, "blit", x + 15, y + 70, algfx_makecol(180, 180, 180), -1);

	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 2; j++) {
			algfx_blit(sprite, b, 0, 0, x + 55 + i * 26, y + 35 + j * 26, 24, 24);
		}
	}
	algfx_textout_ex(b, algfx_font, "tiled", x + 65, y + 95, algfx_makecol(180, 180, 180), -1);

	algfx_draw_sprite(b, sprite, x + 140, y + 40);
	algfx_draw_sprite_h_flip(b, sprite, x + 166, y + 40);
	algfx_draw_sprite_v_flip(b, sprite, x + 140, y + 66);
	algfx_draw_sprite_vh_flip(b, sprite, x + 166, y + 66);
	algfx_textout_ex(b, algfx_font, "flips", x + 145, y + 100, algfx_makecol(180, 180, 180), -1);

	algfx_destroy_bitmap(sprite);
}

static void _demo_rotation(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Rotate/Scale");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	BITMAP *arrow = algfx_create_bitmap(20, 20);
	algfx_clear_to_color(arrow, algfx_makecol(255, 0, 255));
	algfx_triangle(arrow, 10, 2, 2, 17, 18, 17, algfx_makecol(0, 200, 255));
	algfx_line(arrow, 10, 2, 10, 17, algfx_makecol(255, 255, 255));

	for (int i = 0; i < 8; i++) {
		fixed angle = algfx_itofix(i * 32);
		int px = x + 30 + (i % 4) * 40;
		int py = y + 45 + (i / 4) * 50;
		algfx_rotate_sprite(b, arrow, px, py, angle);
	}
	algfx_rotate_scaled_sprite(b, arrow, x + 140, y + 80, algfx_itofix(32), algfx_ftofix(2.0));

	algfx_destroy_bitmap(arrow);
}

static void _demo_gradients(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Color Gradients");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	for (int i = 0; i < 180; i++) {
		int r = i * 255 / 180;
		int g = 128;
		int bl = 255 - i * 255 / 180;
		algfx__allegro_vline(b, x + 10 + i, y + 25, y + 55, algfx_makecol(r, g, bl));
	}
	for (int i = 0; i < 60; i++) {
		int r = 255;
		int g = i * 255 / 60;
		algfx__allegro_hline(b, x + 10, y + 65 + i, x + 90, algfx_makecol(r, g, 0));
	}
	for (int r = 40; r > 0; r--) {
		int intensity = 255 - r * 5;
		int c = algfx_makecol(intensity, intensity / 2, intensity);
		algfx_circlefill(b, x + 145, y + 95, r, c);
	}
}

static void _demo_3d_poly(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "3D Polygons");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	V3D_f v1, v2, v3;
	v1.x = x + 50;
	v1.y = y + 35;
	v1.z = 0;
	v1.c = algfx_makecol(200, 50, 50);
	v2.x = x + 20;
	v2.y = y + 95;
	v2.z = 0;
	v2.c = algfx_makecol(200, 50, 50);
	v3.x = x + 80;
	v3.y = y + 95;
	v3.z = 0;
	v3.c = algfx_makecol(200, 50, 50);
	algfx_triangle3d_f(b, POLYTYPE_FLAT, nullptr, &v1, &v2, &v3);
	algfx_textout_ex(b, algfx_font, "flat", x + 35, y + 105, algfx_makecol(180, 180, 180), -1);

	V3D_f g1, g2, g3;
	g1.x = x + 145;
	g1.y = y + 35;
	g1.z = 0;
	g1.c = algfx_makecol(255, 0, 0);
	g2.x = x + 110;
	g2.y = y + 95;
	g2.z = 0;
	g2.c = algfx_makecol(0, 255, 0);
	g3.x = x + 180;
	g3.y = y + 95;
	g3.z = 0;
	g3.c = algfx_makecol(0, 0, 255);
	algfx_triangle3d_f(b, POLYTYPE_GCOL, nullptr, &g1, &g2, &g3);
	algfx_textout_ex(b, algfx_font, "gouraud", x + 120, y + 105, algfx_makecol(180, 180, 180), -1);
}

static void _demo_blending(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Drawing Modes");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	algfx_textout_ex(b, algfx_font, "SOLID:", x + 10, y + 25, algfx_makecol(200, 200, 200), -1);
	algfx_rectfill(b, x + 10, y + 35, x + 60, y + 65, algfx_makecol(255, 0, 0));
	algfx_rectfill(b, x + 40, y + 45, x + 90, y + 75, algfx_makecol(0, 0, 255));

	algfx_textout_ex(b, algfx_font, "XOR:", x + 100, y + 25, algfx_makecol(200, 200, 200), -1);
	algfx_rectfill(b, x + 100, y + 35, x + 150, y + 65, algfx_makecol(255, 0, 0));
	algfx_xor_mode(TRUE);
	algfx_rectfill(b, x + 130, y + 45, x + 180, y + 75, algfx_makecol(0, 0, 255));
	algfx_xor_mode(FALSE);

	algfx_textout_ex(b, algfx_font, "Masked Sprite:", x + 10, y + 85, algfx_makecol(200, 200, 200), -1);
	BITMAP *sprite = algfx_create_bitmap(40, 30);
	algfx_clear_to_color(sprite, algfx_makecol(255, 0, 255));
	algfx_circlefill(sprite, 20, 15, 12, algfx_makecol(0, 255, 255));
	algfx_circle(sprite, 20, 15, 12, algfx_makecol(255, 255, 0));
	for (int i = 0; i < 8; i++) {
		algfx_rectfill(b, x + 10 + i * 20, y + 95, x + 20 + i * 20, y + 130, algfx_makecol(100 + i * 15, 50, 50));
	}
	algfx_masked_blit(sprite, b, 0, 0, x + 50, y + 97, 40, 30);
	algfx_masked_blit(sprite, b, 0, 0, x + 100, y + 97, 40, 30);
	algfx_destroy_bitmap(sprite);
}

static void _demo_floodfill(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Flood Fill");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	int star[20];
	int scx = x + 50, scy = y + 70;
	for (int i = 0; i < 10; i++) {
		float angle = -AL_PI / 2 + i * AL_PI / 5;
		int r = (i % 2 == 0) ? 35 : 15;
		star[i * 2] = scx + (int)(r * cosf(angle));
		star[i * 2 + 1] = scy + (int)(r * sinf(angle));
	}
	for (int i = 0; i < 10; i++) {
		int next = (i + 1) % 10;
		algfx_line(b, star[i * 2], star[i * 2 + 1], star[next * 2], star[next * 2 + 1], algfx_makecol(255, 255, 255));
	}
	algfx_floodfill(b, scx, scy, algfx_makecol(255, 200, 0));

	algfx_rect(b, x + 110, y + 35, x + 180, y + 105, algfx_makecol(255, 255, 255));
	algfx_circle(b, x + 145, y + 70, 20, algfx_makecol(255, 255, 255));
	algfx_floodfill(b, x + 115, y + 40, algfx_makecol(100, 150, 255));
}

static void _demo_xor_mode(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "XOR Mode");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	for (int i = 0; i < 6; i++) {
		algfx_rectfill(b, x + 15 + i * 30, y + 30, x + 35 + i * 30, y + 110, algfx_makecol(200, 100, 50 + i * 30));
	}
	algfx_xor_mode(TRUE);
	algfx_rectfill(b, x + 30, y + 50, x + 170, y + 90, algfx_makecol(255, 255, 255));
	algfx_circlefill(b, x + 100, y + 70, 30, algfx_makecol(255, 255, 255));
	algfx_xor_mode(FALSE);
}

static void _demo_subbitmaps(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Sub-Bitmaps");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	BITMAP *parent = algfx_create_bitmap(100, 80);
	algfx_clear_to_color(parent, algfx_makecol(50, 50, 80));

	BITMAP *sub = algfx_create_sub_bitmap(parent, 10, 10, 40, 40);
	algfx_clear_to_color(sub, algfx_makecol(255, 100, 100));
	algfx_circle(sub, 20, 20, 15, algfx_makecol(255, 255, 0));
	algfx_textout_ex(sub, algfx_font, "SUB", 5, 15, algfx_makecol(0, 0, 0), -1);

	algfx_rect(parent, 8, 8, 52, 52, algfx_makecol(0, 255, 0));
	algfx_textout_ex(parent, algfx_font, "Parent", 55, 35, algfx_makecol(200, 200, 200), -1);

	algfx_blit(parent, b, 0, 0, x + 50, y + 40, 100, 80);

	algfx_destroy_bitmap(sub);
	algfx_destroy_bitmap(parent);
}

static void _demo_colors(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Color Depth");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);

	algfx_textprintf_ex(b, algfx_font, x + 10, y + 25, algfx_makecol(255, 255, 255), -1,
			"Depth: %d-bit", algfx_bitmap_color_depth(b));

	for (int i = 0; i < 64; i++) {
		algfx__allegro_vline(b, x + 10 + i * 2, y + 45, y + 55, algfx_makecol(i * 4, 0, 0));
		algfx__allegro_vline(b, x + 10 + i * 2 + 1, y + 45, y + 55, algfx_makecol(i * 4, 0, 0));
	}
	for (int i = 0; i < 64; i++) {
		algfx__allegro_vline(b, x + 10 + i * 2, y + 60, y + 70, algfx_makecol(0, i * 4, 0));
		algfx__allegro_vline(b, x + 10 + i * 2 + 1, y + 60, y + 70, algfx_makecol(0, i * 4, 0));
	}
	for (int i = 0; i < 64; i++) {
		algfx__allegro_vline(b, x + 10 + i * 2, y + 75, y + 85, algfx_makecol(0, 0, i * 4));
		algfx__allegro_vline(b, x + 10 + i * 2 + 1, y + 75, y + 85, algfx_makecol(0, 0, i * 4));
	}
	for (int i = 0; i < 128; i++) {
		int g = i * 2;
		algfx__allegro_vline(b, x + 10 + i, y + 95, y + 105, algfx_makecol(g, g, g));
	}
	algfx_textout_ex(b, algfx_font, "R G B Gray", x + 145, y + 70, algfx_makecol(180, 180, 180), -1);
}

static void _demo_fixedpoint(BITMAP *b, int col, int row) {
	_demo_draw_cell(b, col, row, "Fixed-Point Math");
	int x = DEMO_CELL_X(col);
	int y = DEMO_CELL_Y(row);
	int cy = y + 75;

	int prev_sy = cy;
	for (int i = 0; i < 180; i++) {
		fixed angle = algfx_itofix(i);
		fixed sin_val = algfx_fixsin(angle);
		int sy = cy - algfx_fixtoi(algfx_fixmul(sin_val, algfx_itofix(35)));
		if (i > 0) {
			algfx_line(b, x + 9 + i, prev_sy, x + 10 + i, sy, algfx_makecol(100, 255, 100));
		}
		prev_sy = sy;
	}
	prev_sy = cy;
	for (int i = 0; i < 180; i++) {
		fixed angle = algfx_itofix(i);
		fixed cos_val = algfx_fixcos(angle);
		int sy = cy - algfx_fixtoi(algfx_fixmul(cos_val, algfx_itofix(35)));
		if (i > 0) {
			algfx_line(b, x + 9 + i, prev_sy, x + 10 + i, sy, algfx_makecol(255, 100, 100));
		}
		prev_sy = sy;
	}
	algfx__allegro_hline(b, x + 10, cy, x + 190, algfx_makecol(80, 80, 80));
	algfx_textout_ex(b, algfx_font, "sin", x + 10, y + 25, algfx_makecol(100, 255, 100), -1);
	algfx_textout_ex(b, algfx_font, "cos", x + 40, y + 25, algfx_makecol(255, 100, 100), -1);
}

void GdAlBitmapGfx::render_demo() {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND_MSG(bmp->w < DEMO_SCREEN_W || bmp->h < DEMO_SCREEN_H,
			vformat("Bitmap too small for demo. Need at least %dx%d, got %dx%d.",
					DEMO_SCREEN_W, DEMO_SCREEN_H, bmp->w, bmp->h));
	// the demo switches modes and blenders: keep them inside this call
	GdAlDrawScope scope(this);

	algfx_clear_to_color(bmp, algfx_makecol(30, 30, 40));
	algfx_textout_centre_ex(bmp, algfx_font, "al_gfx Library Demo - Allegro 4.4.3 Amalgamation",
			DEMO_SCREEN_W / 2, 10, algfx_makecol(255, 255, 255), -1);

	algfx_acquire_bitmap(bmp);

	_demo_primitives(bmp, 0, 0);
	_demo_rectangles(bmp, 1, 0);
	_demo_circles(bmp, 2, 0);
	_demo_polygons(bmp, 3, 0);

	_demo_arcs(bmp, 0, 1);
	_demo_text(bmp, 1, 1);
	_demo_blitting(bmp, 2, 1);
	_demo_rotation(bmp, 3, 1);

	_demo_gradients(bmp, 0, 2);
	_demo_3d_poly(bmp, 1, 2);
	_demo_blending(bmp, 2, 2);
	_demo_floodfill(bmp, 3, 2);

	_demo_xor_mode(bmp, 0, 3);
	_demo_subbitmaps(bmp, 1, 3);
	_demo_colors(bmp, 2, 3);
	_demo_fixedpoint(bmp, 3, 3);

	algfx_release_bitmap(bmp);
}
