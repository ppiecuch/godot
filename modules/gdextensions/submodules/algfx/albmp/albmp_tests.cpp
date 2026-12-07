/**************************************************************************/
/*  albmp_tests.cpp                                                       */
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

// Doctests (tools builds): --doctest-run --doctest-test-suite='algfx*'

#include "core/os/dir_access.h"
#include "core/os/file_access.h"
#include "core/os/os.h"
#include "core/project_settings.h"

#include "albmp_internal.h"

#ifdef DOCTEST

#include "doctest/doctest.h"

// The module is a static library: an object file nothing references is not
// linked, and its tests never register. AlBitmapGfx's constructor calls this.
void albmp_link_tests() {}
// ============================================================================
// Tests
// ============================================================================

// Helper: ensure al_gfx is initialized for tests
static void _ensure_al_init() {
	static bool inited = false;
	if (!inited) {
		algfx_install_error(nullptr);
		algfx_set_color_depth(32);
		algfx_set_palette(algfx_desktop_palette);
		inited = true;
	}
}

// Helper: create a raw BITMAP for low-level tests
static BITMAP *_test_bitmap(int w, int h) {
	_ensure_al_init();
	BITMAP *b = algfx_create_bitmap(w, h);
	algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
	return b;
}

TEST_SUITE("algfx albmp") {
	// -----------------------------------------------------------------------
	// Bitmap creation and properties
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: create_bitmap returns valid bitmap") {
		BITMAP *b = _test_bitmap(64, 48);
		REQUIRE(b != nullptr);
		CHECK(b->w == 64);
		CHECK(b->h == 48);
		CHECK(algfx_bitmap_color_depth(b) == 32);
		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: create_bitmap_ex with different color depths") {
		_ensure_al_init();
		int depths[] = { 8, 15, 16, 24, 32 };
		for (int d : depths) {
			BITMAP *b = algfx_create_bitmap_ex(d, 32, 32);
			REQUIRE(b != nullptr);
			CHECK(algfx_bitmap_color_depth(b) == d);
			algfx_destroy_bitmap(b);
		}
	}

	TEST_CASE("al_gfx: clear_to_color fills entire bitmap") {
		BITMAP *b = _test_bitmap(16, 16);
		int fill = algfx_makecol(100, 150, 200);
		algfx_clear_to_color(b, fill);
		for (int y = 0; y < 16; y++) {
			for (int x = 0; x < 16; x++) {
				CHECK(algfx_getpixel(b, x, y) == fill);
			}
		}
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Pixel operations
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: putpixel and getpixel round-trip") {
		BITMAP *b = _test_bitmap(8, 8);
		int c = algfx_makecol(255, 128, 64);
		algfx_putpixel(b, 3, 5, c);
		CHECK(algfx_getpixel(b, 3, 5) == c);
		// Other pixels remain black
		CHECK(algfx_getpixel(b, 0, 0) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: getpixel out-of-bounds returns -1") {
		BITMAP *b = _test_bitmap(8, 8);
		CHECK(algfx_getpixel(b, -1, 0) == -1);
		CHECK(algfx_getpixel(b, 8, 0) == -1);
		CHECK(algfx_getpixel(b, 0, -1) == -1);
		CHECK(algfx_getpixel(b, 0, 8) == -1);
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Color functions
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: makecol and getr/g/b round-trip at 32-bit") {
		_ensure_al_init();
		int c = algfx_makecol_depth(32, 200, 100, 50);
		CHECK(algfx_getr_depth(32, c) == 200);
		CHECK(algfx_getg_depth(32, c) == 100);
		CHECK(algfx_getb_depth(32, c) == 50);
	}

	TEST_CASE("al_gfx: makecol at 16-bit preserves approximate values") {
		_ensure_al_init();
		int c = algfx_makecol_depth(16, 255, 128, 0);
		// 16-bit has reduced precision: 5-6-5 bits
		int r = algfx_getr_depth(16, c);
		int g = algfx_getg_depth(16, c);
		int b = algfx_getb_depth(16, c);
		CHECK(r >= 248); // 5-bit: 255 -> 248..255
		CHECK(g >= 124); // 6-bit: 128 -> 124..131
		CHECK(g <= 131);
		CHECK(b == 0);
	}

	TEST_CASE("al_gfx: hsv_to_rgb and rgb_to_hsv round-trip") {
		_ensure_al_init();
		int r_out, g_out, b_out;
		algfx_hsv_to_rgb(120.0f, 1.0f, 1.0f, &r_out, &g_out, &b_out);
		CHECK(r_out == 0);
		CHECK(g_out == 255);
		CHECK(b_out == 0);

		float h, s, v;
		algfx_rgb_to_hsv(255, 0, 0, &h, &s, &v);
		CHECK(h == doctest::Approx(0.0f).epsilon(1.0f));
		CHECK(s == doctest::Approx(1.0f));
		CHECK(v == doctest::Approx(1.0f));
	}

	// -----------------------------------------------------------------------
	// Line drawing
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: hline draws horizontal line") {
		BITMAP *b = _test_bitmap(32, 8);
		int c = algfx_makecol(255, 0, 0);
		algfx__allegro_hline(b, 5, 3, 20, c);
		for (int x = 5; x <= 20; x++) {
			CHECK(algfx_getpixel(b, x, 3) == c);
		}
		// Pixel before and after should be black
		CHECK(algfx_getpixel(b, 4, 3) == algfx_makecol(0, 0, 0));
		CHECK(algfx_getpixel(b, 21, 3) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: vline draws vertical line") {
		BITMAP *b = _test_bitmap(8, 32);
		int c = algfx_makecol(0, 255, 0);
		algfx__allegro_vline(b, 4, 2, 15, c);
		for (int y = 2; y <= 15; y++) {
			CHECK(algfx_getpixel(b, 4, y) == c);
		}
		CHECK(algfx_getpixel(b, 4, 1) == algfx_makecol(0, 0, 0));
		CHECK(algfx_getpixel(b, 4, 16) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: line draws diagonal") {
		BITMAP *b = _test_bitmap(16, 16);
		int c = algfx_makecol(0, 0, 255);
		algfx_line(b, 0, 0, 15, 15, c);
		// Diagonal pixels should be colored
		CHECK(algfx_getpixel(b, 0, 0) == c);
		CHECK(algfx_getpixel(b, 7, 7) == c);
		CHECK(algfx_getpixel(b, 15, 15) == c);
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Rectangles
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: rectfill fills area") {
		BITMAP *b = _test_bitmap(32, 32);
		int c = algfx_makecol(128, 64, 32);
		algfx_rectfill(b, 5, 5, 10, 10, c);
		// Interior should be filled
		CHECK(algfx_getpixel(b, 7, 7) == c);
		CHECK(algfx_getpixel(b, 5, 5) == c);
		CHECK(algfx_getpixel(b, 10, 10) == c);
		// Outside should be black
		CHECK(algfx_getpixel(b, 4, 7) == algfx_makecol(0, 0, 0));
		CHECK(algfx_getpixel(b, 11, 7) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: rect draws outline only") {
		BITMAP *b = _test_bitmap(32, 32);
		int c = algfx_makecol(255, 255, 0);
		algfx_rect(b, 5, 5, 15, 15, c);
		// Edges should be colored
		CHECK(algfx_getpixel(b, 5, 5) == c);
		CHECK(algfx_getpixel(b, 10, 5) == c);
		CHECK(algfx_getpixel(b, 15, 5) == c);
		CHECK(algfx_getpixel(b, 5, 10) == c);
		CHECK(algfx_getpixel(b, 15, 10) == c);
		// Interior should be black
		CHECK(algfx_getpixel(b, 10, 10) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Circles and ellipses
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: circlefill fills circle area") {
		BITMAP *b = _test_bitmap(64, 64);
		int c = algfx_makecol(0, 200, 100);
		algfx_circlefill(b, 32, 32, 10, c);
		// Center should be filled
		CHECK(algfx_getpixel(b, 32, 32) == c);
		// Points on cardinal directions within radius
		CHECK(algfx_getpixel(b, 32, 23) == c); // top edge (radius 9 < 10)
		CHECK(algfx_getpixel(b, 32, 41) == c); // bottom edge
		// Point well outside radius
		CHECK(algfx_getpixel(b, 0, 0) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: circle draws outline") {
		BITMAP *b = _test_bitmap(64, 64);
		int c = algfx_makecol(255, 128, 0);
		algfx_circle(b, 32, 32, 15, c);
		// Center should be black (outline only)
		CHECK(algfx_getpixel(b, 32, 32) == algfx_makecol(0, 0, 0));
		// Top of circle should be colored
		CHECK(algfx_getpixel(b, 32, 17) == c);
		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: ellipsefill fills elliptical area") {
		BITMAP *b = _test_bitmap(64, 64);
		int c = algfx_makecol(200, 50, 150);
		algfx_ellipsefill(b, 32, 32, 20, 10, c);
		// Center filled
		CHECK(algfx_getpixel(b, 32, 32) == c);
		// Horizontal extent (within rx=20)
		CHECK(algfx_getpixel(b, 50, 32) == c);
		// Vertical extent (within ry=10)
		CHECK(algfx_getpixel(b, 32, 41) == c);
		// Outside ellipse
		CHECK(algfx_getpixel(b, 32, 20) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Triangle
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: triangle fills triangular area") {
		BITMAP *b = _test_bitmap(64, 64);
		int c = algfx_makecol(255, 0, 128);
		algfx_triangle(b, 10, 50, 32, 10, 54, 50, c);
		// Centroid area should be filled
		CHECK(algfx_getpixel(b, 32, 35) == c);
		// Outside should be black
		CHECK(algfx_getpixel(b, 0, 0) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Polygon
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: polygon fills convex polygon") {
		BITMAP *b = _test_bitmap(64, 64);
		int c = algfx_makecol(100, 200, 50);
		// Square polygon
		int pts[] = { 10, 10, 50, 10, 50, 50, 10, 50 };
		algfx_polygon(b, 4, pts, c);
		// Interior should be filled
		CHECK(algfx_getpixel(b, 30, 30) == c);
		// Outside
		CHECK(algfx_getpixel(b, 5, 5) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Flood fill
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: floodfill fills bounded region") {
		BITMAP *b = _test_bitmap(32, 32);
		int border = algfx_makecol(255, 255, 255);
		int fill = algfx_makecol(255, 0, 0);

		// Draw a rectangle border
		algfx_rect(b, 5, 5, 25, 25, border);
		// Flood fill inside
		algfx_floodfill(b, 15, 15, fill);

		// Interior should be filled
		CHECK(algfx_getpixel(b, 15, 15) == fill);
		CHECK(algfx_getpixel(b, 6, 6) == fill);
		// Border should remain
		CHECK(algfx_getpixel(b, 5, 5) == border);
		// Outside should be black
		CHECK(algfx_getpixel(b, 0, 0) == algfx_makecol(0, 0, 0));
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Blitting
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: blit copies rectangular region") {
		BITMAP *src = _test_bitmap(16, 16);
		BITMAP *dst = _test_bitmap(32, 32);

		int c = algfx_makecol(111, 222, 33);
		algfx_rectfill(src, 0, 0, 15, 15, c);

		algfx_blit(src, dst, 0, 0, 8, 8, 16, 16);

		// Destination should have the copied pixels
		CHECK(algfx_getpixel(dst, 8, 8) == c);
		CHECK(algfx_getpixel(dst, 23, 23) == c);
		// Outside the blit region should be black
		CHECK(algfx_getpixel(dst, 0, 0) == algfx_makecol(0, 0, 0));

		algfx_destroy_bitmap(src);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("al_gfx: stretch_blit scales content") {
		BITMAP *src = _test_bitmap(8, 8);
		BITMAP *dst = _test_bitmap(16, 16);

		int c = algfx_makecol(200, 100, 50);
		algfx_rectfill(src, 0, 0, 7, 7, c);

		algfx_stretch_blit(src, dst, 0, 0, 8, 8, 0, 0, 16, 16);

		// Entire destination should be filled (2x scale)
		CHECK(algfx_getpixel(dst, 0, 0) == c);
		CHECK(algfx_getpixel(dst, 15, 15) == c);

		algfx_destroy_bitmap(src);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("al_gfx: masked_blit skips mask color") {
		BITMAP *src = _test_bitmap(8, 8);
		BITMAP *dst = _test_bitmap(16, 16);

		int bg = algfx_makecol(50, 50, 50);
		int obj = algfx_makecol(255, 255, 0);
		int mask = algfx_makecol(255, 0, 255); // magenta mask for 32-bit

		algfx_clear_to_color(src, mask);
		algfx_rectfill(src, 2, 2, 5, 5, obj);

		algfx_clear_to_color(dst, bg);
		algfx_masked_blit(src, dst, 0, 0, 4, 4, 8, 8);

		// Object pixels should be transferred
		CHECK(algfx_getpixel(dst, 6, 6) == obj);
		// Mask pixels should leave background untouched
		CHECK(algfx_getpixel(dst, 4, 4) == bg);

		algfx_destroy_bitmap(src);
		algfx_destroy_bitmap(dst);
	}

	// -----------------------------------------------------------------------
	// Sub-bitmaps
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: sub-bitmap shares parent memory") {
		BITMAP *parent = _test_bitmap(32, 32);
		BITMAP *sub = algfx_create_sub_bitmap(parent, 8, 8, 16, 16);
		REQUIRE(sub != nullptr);
		CHECK(sub->w == 16);
		CHECK(sub->h == 16);
		CHECK(algfx_is_sub_bitmap(sub));

		// Draw on sub-bitmap
		int c = algfx_makecol(255, 128, 64);
		algfx_putpixel(sub, 0, 0, c);

		// Should be visible on parent at offset (8,8)
		CHECK(algfx_getpixel(parent, 8, 8) == c);

		algfx_destroy_bitmap(sub);
		algfx_destroy_bitmap(parent);
	}

	// -----------------------------------------------------------------------
	// Sprite drawing
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: draw_sprite with masked transparency") {
		BITMAP *dst = _test_bitmap(32, 32);
		BITMAP *sprite = algfx_create_bitmap(8, 8);
		int mask = algfx_makecol(255, 0, 255);
		int obj = algfx_makecol(0, 255, 0);
		int bg = algfx_makecol(50, 50, 50);

		algfx_clear_to_color(sprite, mask);
		algfx_rectfill(sprite, 2, 2, 5, 5, obj);
		algfx_clear_to_color(dst, bg);

		algfx_draw_sprite(dst, sprite, 10, 10);

		// Object pixels transferred
		CHECK(algfx_getpixel(dst, 12, 12) == obj);
		// Masked pixels leave background
		CHECK(algfx_getpixel(dst, 10, 10) == bg);

		algfx_destroy_bitmap(sprite);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("al_gfx: draw_trans_sprite with alpha blending") {
		_ensure_al_init();
		BITMAP *dst = algfx_create_bitmap_ex(32, 32, 32);
		BITMAP *sprite = algfx_create_bitmap_ex(32, 8, 8);

		// Fill destination with solid blue
		algfx_clear_to_color(dst, algfx_makeacol32(0, 0, 255, 255));

		// Fill sprite with semi-transparent red (alpha=128)
		algfx_clear_to_color(sprite, algfx_makeacol32(255, 0, 0, 128));

		// Set alpha blender for RGBA sprites
		algfx_set_alpha_blender();

		algfx_draw_trans_sprite(dst, sprite, 4, 4);

		// Pixel inside sprite area should be blended (not pure blue, not pure red)
		int c = algfx_getpixel(dst, 8, 8);
		int r = algfx_getr32(c);
		int b = algfx_getb32(c);
		CHECK(r > 50); // has some red from sprite
		CHECK(b > 50); // has some blue from destination
		CHECK(r < 230); // not fully red
		CHECK(b < 230); // not fully blue

		// Pixel outside sprite area should be unchanged (pure blue)
		int c2 = algfx_getpixel(dst, 0, 0);
		CHECK(algfx_getr32(c2) == 0);
		CHECK(algfx_getb32(c2) == 255);

		algfx_destroy_bitmap(sprite);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("al_gfx: draw_lit_sprite tints pixels") {
		_ensure_al_init();
		BITMAP *dst = algfx_create_bitmap_ex(32, 32, 32);
		BITMAP *sprite = algfx_create_bitmap_ex(32, 8, 8);

		algfx_clear_to_color(dst, algfx_makecol32(0, 0, 0));
		// White sprite — lit_sprite will tint it
		algfx_clear_to_color(sprite, algfx_makecol32(255, 255, 255));

		// Set translucent blender with a red tint
		algfx_set_trans_blender(255, 0, 0, 0);

		// color=128 means mid-level lighting
		algfx_draw_lit_sprite(dst, sprite, 4, 4, 128);

		// Pixel inside sprite area should have been drawn (not black background)
		int c = algfx_getpixel(dst, 8, 8);
		int brightness = algfx_getr32(c) + algfx_getg32(c) + algfx_getb32(c);
		CHECK(brightness > 0); // something was drawn

		// Pixel outside sprite area should be unchanged (black)
		int c2 = algfx_getpixel(dst, 0, 0);
		CHECK(algfx_getr32(c2) == 0);
		CHECK(algfx_getg32(c2) == 0);
		CHECK(algfx_getb32(c2) == 0);

		algfx_destroy_bitmap(sprite);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("GdAlBitmapGfx: draw_trans_sprite wrapper") {
		_ensure_al_init();
		Ref<GdAlBitmapGfx> dst;
		dst.instance();
		dst->_init_from_bitmap(algfx_create_bitmap_ex(32, 32, 32), true);
		dst->clear(Color(0, 0, 1)); // blue

		Ref<GdAlBitmapGfx> sprite;
		sprite.instance();
		sprite->_init_from_bitmap(algfx_create_bitmap_ex(32, 8, 8), true);
		// Semi-transparent red
		BITMAP *sb = sprite->_get_bitmap();
		algfx_clear_to_color(sb, algfx_makeacol32(255, 0, 0, 128));

		dst->set_alpha_blender();
		dst->draw_trans_sprite(sprite, 4, 4);

		// Verify blending occurred
		Color px = dst->getpixel(8, 8);
		CHECK(px.r > 0.2);
		CHECK(px.b > 0.2);
		CHECK(px.r < 0.9);
		CHECK(px.b < 0.9);
	}

	TEST_CASE("GdAlBitmapGfx: draw_lit_sprite wrapper") {
		_ensure_al_init();
		Ref<GdAlBitmapGfx> dst;
		dst.instance();
		dst->_init_from_bitmap(algfx_create_bitmap_ex(32, 32, 32), true);
		dst->clear(Color(0, 0, 0)); // black

		Ref<GdAlBitmapGfx> sprite;
		sprite.instance();
		sprite->_init_from_bitmap(algfx_create_bitmap_ex(32, 8, 8), true);
		sprite->clear(Color(1, 1, 1)); // white

		dst->set_trans_blender(255, 0, 0, 0);
		dst->draw_lit_sprite(sprite, 4, 4, 128);

		// Something was drawn at sprite location
		Color px = dst->getpixel(8, 8);
		float brightness = px.r + px.g + px.b;
		CHECK(brightness > 0.0);

		// Background untouched
		Color bg = dst->getpixel(0, 0);
		CHECK(bg.r == doctest::Approx(0.0).epsilon(0.02));
		CHECK(bg.g == doctest::Approx(0.0).epsilon(0.02));
		CHECK(bg.b == doctest::Approx(0.0).epsilon(0.02));
	}

	// -----------------------------------------------------------------------
	// XOR drawing mode
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: xor_mode XORs pixels") {
		BITMAP *b = _test_bitmap(16, 16);
		int c1 = algfx_makecol(255, 0, 0);
		int c2 = algfx_makecol(0, 255, 0);

		algfx_putpixel(b, 5, 5, c1);
		algfx_xor_mode(TRUE);
		algfx_putpixel(b, 5, 5, c2);
		algfx_xor_mode(FALSE);

		int result = algfx_getpixel(b, 5, 5);
		// XOR of red and green should give yellow-ish
		CHECK(algfx_getr_depth(32, result) == 255);
		CHECK(algfx_getg_depth(32, result) == 255);
		CHECK(algfx_getb_depth(32, result) == 0);

		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: drawing_mode with COPY_PATTERN fills from pattern") {
		_ensure_al_init();
		// Create a 4x4 checkerboard pattern (power-of-two required)
		BITMAP *pattern = algfx_create_bitmap_ex(32, 4, 4);
		algfx_clear_to_color(pattern, algfx_makecol(0, 0, 0));
		// Top-left and bottom-right quadrants white
		algfx_rectfill(pattern, 0, 0, 1, 1, algfx_makecol(255, 255, 255));
		algfx_rectfill(pattern, 2, 2, 3, 3, algfx_makecol(255, 255, 255));

		BITMAP *dst = algfx_create_bitmap_ex(32, 16, 16);
		algfx_clear_to_color(dst, algfx_makecol(128, 128, 128));

		algfx_drawing_mode(DRAW_MODE_COPY_PATTERN, pattern, 0, 0);
		// Draw a filled rect — should use pattern instead of solid color
		algfx_rectfill(dst, 0, 0, 15, 15, algfx_makecol(255, 0, 0)); // color ignored in COPY_PATTERN
		algfx_solid_mode();

		// Pixel at (0,0) should come from pattern (0,0) = white
		int c00 = algfx_getpixel(dst, 0, 0);
		CHECK(algfx_getr32(c00) == 255);
		CHECK(algfx_getg32(c00) == 255);

		// Pixel at (1,0) should come from pattern (1,0) = white
		// Pixel at (2,0) should come from pattern (2,0) = black
		int c20 = algfx_getpixel(dst, 2, 0);
		CHECK(algfx_getr32(c20) == 0);

		algfx_destroy_bitmap(pattern);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("al_gfx: drawing_mode with MASKED_PATTERN skips mask-colored pixels") {
		_ensure_al_init();
		BITMAP *pattern = algfx_create_bitmap_ex(32, 4, 4);
		// Mask color (magenta) = skip; other colors = draw in specified color
		algfx_clear_to_color(pattern, algfx_bitmap_mask_color(pattern));
		algfx_rectfill(pattern, 0, 0, 1, 1, algfx_makecol(255, 255, 255)); // non-mask = draw

		BITMAP *dst = algfx_create_bitmap_ex(32, 16, 16);
		algfx_clear_to_color(dst, algfx_makecol(0, 0, 0));

		algfx_drawing_mode(DRAW_MODE_MASKED_PATTERN, pattern, 0, 0);
		algfx_rectfill(dst, 0, 0, 15, 15, algfx_makecol(255, 0, 0)); // draws red where pattern is non-mask
		algfx_solid_mode();

		// Where pattern is non-mask → red
		int c00 = algfx_getpixel(dst, 0, 0);
		CHECK(algfx_getr32(c00) == 255);
		CHECK(algfx_getb32(c00) == 0);

		// Where pattern is mask → untouched (black)
		int c20 = algfx_getpixel(dst, 2, 0);
		CHECK(algfx_getr32(c20) == 0);

		algfx_destroy_bitmap(pattern);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("GdAlBitmapGfx: set_drawing_mode and solid_mode wrapper") {
		_ensure_al_init();
		Ref<GdAlBitmapGfx> pattern;
		pattern.instance();
		pattern->_init_from_bitmap(algfx_create_bitmap_ex(32, 4, 4), true);
		pattern->clear(Color(0, 0, 0));
		pattern->rectfill(0, 0, 1, 1, Color(1, 1, 1));
		pattern->rectfill(2, 2, 3, 3, Color(1, 1, 1));

		Ref<GdAlBitmapGfx> dst;
		dst.instance();
		dst->_init_from_bitmap(algfx_create_bitmap_ex(32, 16, 16), true);
		dst->clear(Color(0.5, 0.5, 0.5));

		dst->set_drawing_mode(GdAlBitmapGfx::MODE_COPY_PATTERN, pattern, 0, 0);
		dst->rectfill(0, 0, 15, 15, Color(1, 0, 0));
		dst->solid_mode();

		// Pattern white area
		Color c00 = dst->getpixel(0, 0);
		CHECK(c00.r > 0.9);
		CHECK(c00.g > 0.9);

		// Pattern black area
		Color c20 = dst->getpixel(2, 0);
		CHECK(c20.r < 0.1);
		CHECK(c20.g < 0.1);
	}

	// -----------------------------------------------------------------------
	// Clipping
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: set_clip_rect limits drawing") {
		BITMAP *b = _test_bitmap(32, 32);
		algfx_set_clip_rect(b, 10, 10, 20, 20);

		int c = algfx_makecol(255, 255, 255);
		// Draw a line that extends beyond clip rect
		algfx__allegro_hline(b, 0, 15, 31, c);

		// Within clip: should be drawn
		CHECK(algfx_getpixel(b, 15, 15) == c);
		// Outside clip: should be black
		CHECK(algfx_getpixel(b, 5, 15) == algfx_makecol(0, 0, 0));
		CHECK(algfx_getpixel(b, 25, 15) == algfx_makecol(0, 0, 0));

		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: get_clip_rect returns current clip") {
		BITMAP *b = _test_bitmap(64, 64);
		algfx_set_clip_rect(b, 5, 10, 50, 40);
		int x1, y1, x2, y2;
		algfx_get_clip_rect(b, &x1, &y1, &x2, &y2);
		CHECK(x1 == 5);
		CHECK(y1 == 10);
		CHECK(x2 == 50);
		CHECK(y2 == 40);
		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Text rendering
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: textout_ex draws text pixels") {
		BITMAP *b = _test_bitmap(128, 16);
		int fg = algfx_makecol(255, 255, 255);
		algfx_textout_ex(b, algfx_font, "Hi", 0, 0, fg, -1);

		// At least some pixels should be white (text rendered)
		bool found_fg = false;
		for (int y = 0; y < 8 && !found_fg; y++) {
			for (int x = 0; x < 20 && !found_fg; x++) {
				if (algfx_getpixel(b, x, y) == fg) {
					found_fg = true;
				}
			}
		}
		CHECK(found_fg);
		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: text_length returns positive for non-empty string") {
		_ensure_al_init();
		int len = algfx_text_length(algfx_font, "Hello");
		CHECK(len > 0);
		// Built-in font is 8px wide per char
		CHECK(len == 5 * 8);
	}

	TEST_CASE("al_gfx: text_height returns positive") {
		_ensure_al_init();
		int h = algfx_text_height(algfx_font);
		CHECK(h > 0);
		CHECK(h == 8); // Built-in font is 8px tall
	}

	// -----------------------------------------------------------------------
	// Fixed-point math
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: itofix and fixtoi round-trip") {
		CHECK(algfx_fixtoi(algfx_itofix(42)) == 42);
		CHECK(algfx_fixtoi(algfx_itofix(0)) == 0);
		CHECK(algfx_fixtoi(algfx_itofix(-10)) == -10);
	}

	TEST_CASE("al_gfx: ftofix and fixtof round-trip") {
		CHECK(algfx_fixtof(algfx_ftofix(1.5)) == doctest::Approx(1.5).epsilon(0.001));
		CHECK(algfx_fixtof(algfx_ftofix(-3.25)) == doctest::Approx(-3.25).epsilon(0.001));
	}

	TEST_CASE("al_gfx: fixsin and fixcos produce correct values") {
		// 64 = 90 degrees in Allegro (256 = full circle)
		fixed sin90 = algfx_fixsin(algfx_itofix(64));
		fixed cos90 = algfx_fixcos(algfx_itofix(64));
		CHECK(algfx_fixtof(sin90) == doctest::Approx(1.0).epsilon(0.01));
		CHECK(algfx_fixtof(cos90) == doctest::Approx(0.0).epsilon(0.01));

		// 0 degrees
		fixed sin0 = algfx_fixsin(algfx_itofix(0));
		fixed cos0 = algfx_fixcos(algfx_itofix(0));
		CHECK(algfx_fixtof(sin0) == doctest::Approx(0.0).epsilon(0.01));
		CHECK(algfx_fixtof(cos0) == doctest::Approx(1.0).epsilon(0.01));
	}

	TEST_CASE("al_gfx: fixmul multiplies correctly") {
		fixed a = algfx_ftofix(3.0);
		fixed b = algfx_ftofix(4.0);
		fixed result = algfx_fixmul(a, b);
		CHECK(algfx_fixtof(result) == doctest::Approx(12.0).epsilon(0.01));
	}

	TEST_CASE("al_gfx: fixdiv divides correctly") {
		fixed a = algfx_ftofix(10.0);
		fixed b = algfx_ftofix(4.0);
		fixed result = algfx_fixdiv(a, b);
		CHECK(algfx_fixtof(result) == doctest::Approx(2.5).epsilon(0.01));
	}

	TEST_CASE("al_gfx: fixsqrt computes square root") {
		fixed val = algfx_ftofix(16.0);
		fixed result = algfx_fixsqrt(val);
		CHECK(algfx_fixtof(result) == doctest::Approx(4.0).epsilon(0.01));
	}

	// -----------------------------------------------------------------------
	// 3D triangles
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: triangle3d_f flat-shaded fills pixels") {
		BITMAP *b = _test_bitmap(64, 64);
		int c = algfx_makecol(200, 50, 50);

		V3D_f v1, v2, v3;
		v1.x = 32;
		v1.y = 10;
		v1.z = 0;
		v1.c = c;
		v2.x = 10;
		v2.y = 50;
		v2.z = 0;
		v2.c = c;
		v3.x = 54;
		v3.y = 50;
		v3.z = 0;
		v3.c = c;
		algfx_triangle3d_f(b, POLYTYPE_FLAT, nullptr, &v1, &v2, &v3);

		// Centroid area should be filled
		CHECK(algfx_getpixel(b, 32, 35) == c);
		// Outside should be black
		CHECK(algfx_getpixel(b, 0, 0) == algfx_makecol(0, 0, 0));

		algfx_destroy_bitmap(b);
	}

	TEST_CASE("al_gfx: triangle3d_f gouraud produces gradient") {
		BITMAP *b = _test_bitmap(128, 128);
		V3D_f v1, v2, v3;
		v1.x = 64;
		v1.y = 10;
		v1.z = 0;
		v1.c = algfx_makecol(255, 0, 0);
		v2.x = 10;
		v2.y = 110;
		v2.z = 0;
		v2.c = algfx_makecol(0, 255, 0);
		v3.x = 118;
		v3.y = 110;
		v3.z = 0;
		v3.c = algfx_makecol(0, 0, 255);
		// POLYTYPE_GCOL extracts R/G/B via getr_depth (works with makecol).
		// POLYTYPE_GRGB expects raw (R<<16|G<<8|B) packing instead.
		algfx_triangle3d_f(b, POLYTYPE_GCOL, nullptr, &v1, &v2, &v3);

		// Near top vertex should be reddish
		int top = algfx_getpixel(b, 64, 20);
		CHECK(algfx_getr_depth(32, top) > 128);

		// Near bottom-left should be greenish
		int bl = algfx_getpixel(b, 30, 100);
		CHECK(algfx_getg_depth(32, bl) > 64);

		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Spline
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: spline draws curve through control points") {
		BITMAP *b = _test_bitmap(128, 128);
		int c = algfx_makecol(255, 128, 255);
		int pts[8] = { 10, 64, 40, 10, 90, 118, 118, 64 };
		algfx_spline(b, pts, c);

		// Start and end points should have colored pixels nearby
		bool found_start = false, found_end = false;
		for (int dy = -2; dy <= 2 && !found_start; dy++) {
			for (int dx = -2; dx <= 2 && !found_start; dx++) {
				if (algfx_getpixel(b, 10 + dx, 64 + dy) == c)
					found_start = true;
			}
		}
		for (int dy = -2; dy <= 2 && !found_end; dy++) {
			for (int dx = -2; dx <= 2 && !found_end; dx++) {
				if (algfx_getpixel(b, 118 + dx, 64 + dy) == c)
					found_end = true;
			}
		}
		CHECK(found_start);
		CHECK(found_end);

		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Arc
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: arc draws partial circle") {
		BITMAP *b = _test_bitmap(64, 64);
		int c = algfx_makecol(0, 255, 128);
		// Draw arc from 0 to 64 (0 to 90 degrees), radius 20
		algfx_arc(b, 32, 32, algfx_itofix(0), algfx_itofix(64), 20, c);

		// Should have pixels in first quadrant (right and above center)
		bool found = false;
		for (int x = 33; x <= 52 && !found; x++) {
			if (algfx_getpixel(b, x, 32) == c)
				found = true;
		}
		CHECK(found);

		algfx_destroy_bitmap(b);
	}

	// -----------------------------------------------------------------------
	// Rotation
	// -----------------------------------------------------------------------

	TEST_CASE("al_gfx: rotate_sprite produces output") {
		BITMAP *sprite = _test_bitmap(16, 16);
		BITMAP *dst = _test_bitmap(64, 64);

		algfx_clear_to_color(sprite, algfx_makecol(255, 0, 255)); // mask
		algfx_rectfill(sprite, 4, 4, 11, 11, algfx_makecol(0, 200, 255));

		algfx_rotate_sprite(dst, sprite, 24, 24, algfx_itofix(32)); // 45 degrees

		// Some non-black pixels should exist around center
		bool found = false;
		for (int y = 20; y < 48 && !found; y++) {
			for (int x = 20; x < 48 && !found; x++) {
				if (algfx_getpixel(dst, x, y) != algfx_makecol(0, 0, 0))
					found = true;
			}
		}
		CHECK(found);

		algfx_destroy_bitmap(sprite);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("al_gfx: pivot_sprite rotates around pivot point") {
		_ensure_al_init();
		BITMAP *sprite = algfx_create_bitmap_ex(32, 16, 16);
		BITMAP *dst = algfx_create_bitmap_ex(32, 64, 64);

		algfx_clear_to_color(sprite, algfx_makecol(255, 0, 255)); // mask
		algfx_rectfill(sprite, 0, 0, 15, 15, algfx_makecol(0, 200, 100));
		algfx_clear_to_color(dst, algfx_makecol(0, 0, 0));

		// Pivot at center of sprite (8,8), placed at (32,32), rotated 45 degrees
		algfx_pivot_sprite(dst, sprite, 32, 32, 8, 8, algfx_itofix(32));

		// Some non-black pixels should appear around the placement point
		bool found = false;
		for (int y = 16; y < 48 && !found; y++) {
			for (int x = 16; x < 48 && !found; x++) {
				if (algfx_getpixel(dst, x, y) != algfx_makecol(0, 0, 0))
					found = true;
			}
		}
		CHECK(found);

		algfx_destroy_bitmap(sprite);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("al_gfx: pivot_scaled_sprite scales and rotates") {
		_ensure_al_init();
		BITMAP *sprite = algfx_create_bitmap_ex(32, 8, 8);
		BITMAP *dst = algfx_create_bitmap_ex(32, 64, 64);

		algfx_clear_to_color(sprite, algfx_makecol(255, 128, 0));
		algfx_clear_to_color(dst, algfx_makecol(0, 0, 0));

		// 2x scale, no rotation, pivot at sprite center
		algfx_pivot_scaled_sprite(dst, sprite, 32, 32, 4, 4, algfx_itofix(0), algfx_ftofix(2.0));

		// At 2x scale an 8x8 sprite becomes 16x16, centered at (32,32)
		// Check that the scaled area has non-black pixels
		bool found = false;
		for (int y = 24; y < 40 && !found; y++) {
			for (int x = 24; x < 40 && !found; x++) {
				if (algfx_getpixel(dst, x, y) != algfx_makecol(0, 0, 0))
					found = true;
			}
		}
		CHECK(found);

		// Far corner should still be black (not affected by 2x scale)
		CHECK(algfx_getpixel(dst, 0, 0) == algfx_makecol(0, 0, 0));
		CHECK(algfx_getpixel(dst, 63, 63) == algfx_makecol(0, 0, 0));

		algfx_destroy_bitmap(sprite);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("GdAlBitmapGfx: pivot_sprite wrapper") {
		_ensure_al_init();
		Ref<GdAlBitmapGfx> dst;
		dst.instance();
		dst->_init_from_bitmap(algfx_create_bitmap_ex(32, 64, 64), true);
		dst->clear(Color(0, 0, 0));

		Ref<GdAlBitmapGfx> sprite;
		sprite.instance();
		sprite->_init_from_bitmap(algfx_create_bitmap_ex(32, 16, 16), true);
		sprite->clear(Color(0, 0.8, 0.4));

		// Place at (32,32), pivot at sprite center (8,8), rotate 90 degrees
		dst->pivot_sprite(sprite, Vector2(32, 32), Vector2(8, 8), 90.0);

		// Should have drawn something near center
		bool found = false;
		for (int y = 20; y < 44 && !found; y++) {
			for (int x = 20; x < 44 && !found; x++) {
				Color px = dst->getpixel(x, y);
				if (px.g > 0.3)
					found = true;
			}
		}
		CHECK(found);
	}

	TEST_CASE("GdAlBitmapGfx: pivot_scaled_sprite wrapper") {
		_ensure_al_init();
		Ref<GdAlBitmapGfx> dst;
		dst.instance();
		dst->_init_from_bitmap(algfx_create_bitmap_ex(32, 64, 64), true);
		dst->clear(Color(0, 0, 0));

		Ref<GdAlBitmapGfx> sprite;
		sprite.instance();
		sprite->_init_from_bitmap(algfx_create_bitmap_ex(32, 8, 8), true);
		sprite->clear(Color(1, 0.5, 0));

		// 2x scale, no rotation
		dst->pivot_scaled_sprite(sprite, Vector2(32, 32), Vector2(4, 4), 0.0, 2.0);

		// Should have orange pixels in center area
		Color center = dst->getpixel(32, 32);
		CHECK(center.r > 0.5);

		// Corners should be untouched
		Color corner = dst->getpixel(0, 0);
		CHECK(corner.r == doctest::Approx(0.0).epsilon(0.02));
	}

	// -----------------------------------------------------------------------
	// Godot wrapper: GdAlBitmapGfx
	// -----------------------------------------------------------------------

	TEST_CASE("GdAlBitmapGfx: default is invalid") {
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		CHECK(!gfx->is_valid());
		CHECK(gfx->get_width() == 0);
		CHECK(gfx->get_height() == 0);
	}

	TEST_CASE("GdAlBitmapGfx: init_from_bitmap makes it valid") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(32, 24);
		REQUIRE(b != nullptr);

		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		CHECK(gfx->is_valid());
		CHECK(gfx->get_width() == 32);
		CHECK(gfx->get_height() == 24);
		CHECK(gfx->get_color_depth() == 32);
	}

	TEST_CASE("GdAlBitmapGfx: clear and getpixel") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(8, 8);
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		gfx->clear(Color(1, 0, 0));
		Color c = gfx->getpixel(4, 4);
		CHECK(c.r == doctest::Approx(1.0).epsilon(0.02));
		CHECK(c.g == doctest::Approx(0.0).epsilon(0.02));
		CHECK(c.b == doctest::Approx(0.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: putpixel and getpixel round-trip") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(8, 8);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		Color input(0.5, 0.75, 0.25);
		gfx->putpixel(3, 3, input);
		Color output = gfx->getpixel(3, 3);
		// 8-bit per channel precision
		CHECK(output.r == doctest::Approx(input.r).epsilon(0.01));
		CHECK(output.g == doctest::Approx(input.g).epsilon(0.01));
		CHECK(output.b == doctest::Approx(input.b).epsilon(0.01));
	}

	TEST_CASE("GdAlBitmapGfx: line drawing") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(32, 32);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		Color c(0, 1, 0);
		gfx->hline(0, 5, 31, c);
		gfx->vline(10, 0, 31, c);

		Color px1 = gfx->getpixel(15, 5);
		CHECK(px1.g == doctest::Approx(1.0).epsilon(0.02));

		Color px2 = gfx->getpixel(10, 20);
		CHECK(px2.g == doctest::Approx(1.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: get_image produces valid Image") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(16, 16);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		// Draw a red rectangle
		gfx->rectfill(0, 0, 15, 15, Color(1, 0, 0));

		Ref<Image> img = gfx->get_image();
		REQUIRE(img.is_valid());
		CHECK(img->get_width() == 16);
		CHECK(img->get_height() == 16);
		CHECK(img->get_format() == Image::FORMAT_RGBA8);

		img->lock();
		Color px = img->get_pixel(8, 8);
		img->unlock();
		CHECK(px.r == doctest::Approx(1.0).epsilon(0.02));
		CHECK(px.g == doctest::Approx(0.0).epsilon(0.02));
		CHECK(px.b == doctest::Approx(0.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: create_sub_bitmap shares pixels") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(32, 32);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> parent;
		parent.instance();
		parent->_init_from_bitmap(b, true);

		Ref<GdAlBitmapGfx> sub = parent->create_sub_bitmap(8, 8, 16, 16);
		REQUIRE(sub.is_valid());
		CHECK(sub->get_width() == 16);
		CHECK(sub->get_height() == 16);

		// Draw on sub-bitmap
		sub->putpixel(0, 0, Color(1, 1, 0));

		// Should be visible on parent at offset
		Color px = parent->getpixel(8, 8);
		CHECK(px.r == doctest::Approx(1.0).epsilon(0.02));
		CHECK(px.g == doctest::Approx(1.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: polygon with PoolVector2Array") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(64, 64);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		PoolVector2Array verts;
		verts.push_back(Vector2(10, 10));
		verts.push_back(Vector2(50, 10));
		verts.push_back(Vector2(50, 50));
		verts.push_back(Vector2(10, 50));
		gfx->polygon(verts, Color(0, 0, 1));

		Color px = gfx->getpixel(30, 30);
		CHECK(px.b == doctest::Approx(1.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: spline with PoolVector2Array") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(128, 128);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		PoolVector2Array pts;
		pts.push_back(Vector2(10, 64));
		pts.push_back(Vector2(40, 10));
		pts.push_back(Vector2(90, 118));
		pts.push_back(Vector2(118, 64));
		gfx->spline(pts, Color(1, 0.5, 1));

		// Should have some colored pixels
		bool found = false;
		for (int y = 0; y < 128 && !found; y++) {
			for (int x = 0; x < 128 && !found; x++) {
				Color px = gfx->getpixel(x, y);
				if (px.r > 0.5 && px.b > 0.5)
					found = true;
			}
		}
		CHECK(found);
	}

	TEST_CASE("GdAlBitmapGfx: bezigon fill, outline and per-node curviness") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(80, 80);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		PoolVector2Array nodes;
		nodes.push_back(Vector2(20, 20));
		nodes.push_back(Vector2(60, 20));
		nodes.push_back(Vector2(60, 60));
		nodes.push_back(Vector2(20, 60));

		// round (0.25): bulges past the square's edge midpoints
		gfx->bezigon(nodes, Color(0, 1, 0));
		CHECK(gfx->getpixel(40, 40).g > 0.9);
		CHECK(gfx->getpixel(40, 17).g > 0.9);
		CHECK(gfx->getpixel(5, 5).g < 0.1);

		// curviness 0 = the polygon: nothing above the top edge
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		gfx->bezigon(nodes, Color(0, 1, 0), 0.0);
		CHECK(gfx->getpixel(40, 40).g > 0.9);
		CHECK(gfx->getpixel(40, 17).g < 0.1);

		// outline only: the centre stays empty
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		gfx->bezigon_outline(nodes, Color(1, 0, 0), 0.25, 8);
		CHECK(gfx->getpixel(40, 40).r < 0.1);
		CHECK(gfx->getpixel(20, 20).r > 0.9);

		// per-node curviness; a wrong count is refused (nothing drawn)
		PoolRealArray curv;
		curv.push_back(0);
		curv.push_back(0.4);
		curv.push_back(0);
		curv.push_back(0.4);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		gfx->bezigon(nodes, Color(0, 0, 1), curv);
		CHECK(gfx->getpixel(40, 40).b > 0.9);
		curv.resize(3);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		_print_error_enabled = false;
		gfx->bezigon(nodes, Color(0, 0, 1), curv);
		_print_error_enabled = true;
		CHECK(gfx->getpixel(40, 40).b < 0.1);
	}

	TEST_CASE("AlBitmapGfx: calc_bezigon and version") {
		_ensure_al_init();
		AlBitmapGfx *own = AlBitmapGfx::get_singleton() ? nullptr : memnew(AlBitmapGfx);
		AlBitmapGfx *s = own ? own : AlBitmapGfx::get_singleton();
		PoolVector2Array nodes;
		nodes.push_back(Vector2(0, 0));
		nodes.push_back(Vector2(30, 0));
		nodes.push_back(Vector2(30, 30));
		PoolVector2Array poly = s->calc_bezigon(nodes, 0.25, 5);
		CHECK(poly.size() == 15);
		CHECK(poly[0] == Vector2(0, 0));
		CHECK(poly[5] == Vector2(30, 0));
		CHECK(poly[10] == Vector2(30, 30));
		CHECK(s->calc_bezigon(nodes, 0.25, 1).size() == 3);

		// the linked library is the one these headers describe
		CHECK(s->get_version() == String(ALGFX_VERSION_STR));
		Dictionary info = s->get_version_info();
		CHECK(String(info["gui"]) == String(ALGFX_VERSION_STR));
		CHECK(int(info["number"]) == ALGFX_VERSION);
		CHECK(String(info["allegro"]) == "4.4.3");
		if (own) {
			memdelete(own);
		}
	}

	TEST_CASE("GdAlBitmapGfx: text rendering") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(128, 16);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		gfx->text("AB", 0, 0, Color(1, 1, 1));

		bool found = false;
		for (int y = 0; y < 8 && !found; y++) {
			for (int x = 0; x < 16 && !found; x++) {
				Color px = gfx->getpixel(x, y);
				if (px.r > 0.9)
					found = true;
			}
		}
		CHECK(found);
		CHECK(gfx->get_text_length("AB") == 16);
		CHECK(gfx->get_text_height() == 8);
	}

	TEST_CASE("GdAlBitmapGfx: blit_from copies pixels") {
		_ensure_al_init();
		BITMAP *sb = algfx_create_bitmap(8, 8);
		BITMAP *db = algfx_create_bitmap(16, 16);
		algfx_clear_to_color(sb, algfx_makecol(0, 0, 0));
		algfx_clear_to_color(db, algfx_makecol(0, 0, 0));

		Ref<GdAlBitmapGfx> src, dst;
		src.instance();
		dst.instance();
		src->_init_from_bitmap(sb, true);
		dst->_init_from_bitmap(db, true);

		src->rectfill(0, 0, 7, 7, Color(0, 1, 1));
		dst->blit_from(src, Rect2(0, 0, 8, 8), Vector2(4, 4));

		Color px = dst->getpixel(6, 6);
		CHECK(px.g == doctest::Approx(1.0).epsilon(0.02));
		CHECK(px.b == doctest::Approx(1.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: triangle3d_flat draws filled triangle (Vector3)") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(64, 64);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		gfx->triangle3d_flat(Vector3(32, 10, 0), Vector3(10, 50, 0), Vector3(54, 50, 0), Color(1, 0, 0));

		Color px = gfx->getpixel(32, 35);
		CHECK(px.r == doctest::Approx(1.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: triangle3d_gouraud produces color gradient (Vector3)") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(128, 128);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		PoolVector3Array verts;
		verts.push_back(Vector3(64, 10, 0));
		verts.push_back(Vector3(10, 110, 0));
		verts.push_back(Vector3(118, 110, 0));
		PoolColorArray cols;
		cols.push_back(Color(1, 0, 0));
		cols.push_back(Color(0, 1, 0));
		cols.push_back(Color(0, 0, 1));
		gfx->triangle3d_gouraud(verts, cols);

		// Near top vertex: should be reddish
		Color top = gfx->getpixel(64, 20);
		CHECK(top.r > 0.5);
	}

	TEST_CASE("GdAlBitmapGfx: quad3d_flat draws filled quad") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(64, 64);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		PoolVector3Array verts;
		verts.push_back(Vector3(10, 10, 0));
		verts.push_back(Vector3(50, 10, 0));
		verts.push_back(Vector3(50, 50, 0));
		verts.push_back(Vector3(10, 50, 0));
		gfx->quad3d_flat(verts, Color(0, 1, 0));

		Color center = gfx->getpixel(30, 30);
		CHECK(center.g == doctest::Approx(1.0).epsilon(0.02));

		// Outside the quad should be black
		Color outside = gfx->getpixel(5, 5);
		CHECK(outside.r == doctest::Approx(0.0).epsilon(0.02));
		CHECK(outside.g == doctest::Approx(0.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: quad3d_gouraud produces gradient") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(64, 64);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		PoolVector3Array verts;
		verts.push_back(Vector3(10, 10, 0));
		verts.push_back(Vector3(50, 10, 0));
		verts.push_back(Vector3(50, 50, 0));
		verts.push_back(Vector3(10, 50, 0));
		PoolColorArray cols;
		cols.push_back(Color(1, 0, 0));
		cols.push_back(Color(0, 1, 0));
		cols.push_back(Color(0, 0, 1));
		cols.push_back(Color(1, 1, 0));
		gfx->quad3d_gouraud(verts, cols);

		// Center should have some mix of colors (not black)
		Color center = gfx->getpixel(30, 30);
		CHECK((center.r + center.g + center.b) > 0.3);
	}

	TEST_CASE("GdAlBitmapGfx: Z-buffer lifecycle") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(32, 32);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		CHECK(!gfx->has_zbuffer());

		gfx->create_zbuffer();
		CHECK(gfx->has_zbuffer());

		gfx->clear_zbuffer(0.0f);
		gfx->enable_zbuffer();
		gfx->disable_zbuffer();

		gfx->destroy_zbuffer();
		CHECK(!gfx->has_zbuffer());
	}

	TEST_CASE("GdAlBitmapGfx: Z-buffer depth ordering") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(64, 64);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		gfx->create_zbuffer();
		gfx->clear_zbuffer(0.0f);

		// Allegro Z-buffer stores 1/z: higher z = larger 1/z = closer.
		// Draw a red triangle at z=0.5 (closer, 1/z=2.0)
		gfx->triangle3d_flat(
				Vector3(10, 10, 0.5f), Vector3(50, 10, 0.5f), Vector3(30, 50, 0.5f),
				Color(1, 0, 0));

		// Draw a blue triangle at z=0.3 (even closer, 1/z=3.33) — should overwrite red
		gfx->triangle3d_flat(
				Vector3(10, 10, 0.3f), Vector3(50, 10, 0.3f), Vector3(30, 50, 0.3f),
				Color(0, 0, 1));

		// The overlapping area should be blue (higher 1/z wins)
		Color px = gfx->getpixel(30, 25);
		CHECK(px.b > 0.5);
		CHECK(px.r < 0.1);

		// Now draw a green triangle at z=0.1 (closest, 1/z=10) — should overwrite blue
		gfx->triangle3d_flat(
				Vector3(10, 10, 0.1f), Vector3(50, 10, 0.1f), Vector3(30, 50, 0.1f),
				Color(0, 1, 0));

		Color px2 = gfx->getpixel(30, 25);
		CHECK(px2.g > 0.5);

		// Draw yellow at z=0.8 (farther, 1/z=1.25) — should NOT overwrite
		gfx->triangle3d_flat(
				Vector3(10, 10, 0.8f), Vector3(50, 10, 0.8f), Vector3(30, 50, 0.8f),
				Color(1, 1, 0));

		Color px3 = gfx->getpixel(30, 25);
		CHECK(px3.g > 0.5); // still green
		CHECK(px3.r < 0.1); // no yellow

		gfx->destroy_zbuffer();
	}

	TEST_CASE("GdAlBitmapGfx: triangle3d generic with POLY_FLAT") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(64, 64);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		PoolVector3Array verts;
		verts.push_back(Vector3(32, 5, 0));
		verts.push_back(Vector3(5, 55, 0));
		verts.push_back(Vector3(59, 55, 0));
		PoolColorArray cols;
		cols.push_back(Color(0, 1, 0));
		cols.push_back(Color(0, 1, 0));
		cols.push_back(Color(0, 1, 0));
		gfx->triangle3d(GdAlBitmapGfx::POLY_FLAT, verts, cols);

		Color px = gfx->getpixel(32, 30);
		CHECK(px.g == doctest::Approx(1.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: render_demo does not crash on large bitmap") {
		_ensure_al_init();
		// Demo requires at least 800x630
		BITMAP *b = algfx_create_bitmap(800, 630);
		REQUIRE(b != nullptr);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));

		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		// Should not crash
		gfx->render_demo();

		// Title area should have some non-black pixels
		bool found = false;
		for (int x = 300; x < 500 && !found; x++) {
			Color px = gfx->getpixel(x, 10);
			if (px.r > 0.5 || px.g > 0.5 || px.b > 0.5)
				found = true;
		}
		CHECK(found);
	}

	TEST_CASE("GdAlBitmapGfx: clip_rect limits drawing") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap(32, 32);
		algfx_clear_to_color(b, algfx_makecol(0, 0, 0));
		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		gfx->set_clip_rect(10, 10, 20, 20);
		Rect2 cr = gfx->get_clip_rect();
		CHECK(cr.position.x == 10);
		CHECK(cr.position.y == 10);

		gfx->rectfill(0, 0, 31, 31, Color(1, 1, 1));

		// Inside clip: drawn
		Color inside = gfx->getpixel(15, 15);
		CHECK(inside.r == doctest::Approx(1.0).epsilon(0.02));

		// Outside clip: not drawn
		Color outside = gfx->getpixel(5, 5);
		CHECK(outside.r == doctest::Approx(0.0).epsilon(0.02));
	}

	TEST_CASE("GdAlBitmapGfx: get_image scanline optimization — 32-bit RGBA roundtrip") {
		_ensure_al_init();
		BITMAP *b = algfx_create_bitmap_ex(32, 4, 4);
		REQUIRE(b);

		// Write known pixels directly via scanline
		for (int y = 0; y < 4; y++) {
			int *row = (int *)((unsigned char *)algfx_bmp_write_line(b, y));
			for (int x = 0; x < 4; x++) {
				int r = (y * 4 + x) * 15;
				int g = 255 - r;
				int b_val = (x * 60) & 0xFF;
				int a = 200 + x;
				row[x] = algfx_makeacol32(r, g, b_val, a);
			}
		}

		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);
		gfx->set_keep_alpha(true); // a raw bitmap's alpha byte is real here

		Ref<Image> img = gfx->get_image();
		REQUIRE(img.is_valid());
		CHECK(img->get_width() == 4);
		CHECK(img->get_height() == 4);

		// Verify every pixel matches
		img->lock();
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				int r = (y * 4 + x) * 15;
				int g = 255 - r;
				int b_val = (x * 60) & 0xFF;
				int a = 200 + x;
				Color px = img->get_pixel(x, y);
				CHECK(px.r == doctest::Approx(r / 255.0).epsilon(0.02));
				CHECK(px.g == doctest::Approx(g / 255.0).epsilon(0.02));
				CHECK(px.b == doctest::Approx(b_val / 255.0).epsilon(0.02));
				CHECK(px.a == doctest::Approx(a / 255.0).epsilon(0.02));
			}
		}
		img->unlock();
	}

	TEST_CASE("AlBitmapGfx: from_image scanline optimization — roundtrip preserves pixels") {
		_ensure_al_init();

		// Create a Godot Image with known RGBA data
		int w = 8, h = 8;
		PoolByteArray data;
		data.resize(w * h * 4);
		{
			PoolByteArray::Write wd = data.write();
			for (int y = 0; y < h; y++) {
				for (int x = 0; x < w; x++) {
					int idx = (y * w + x) * 4;
					wd[idx + 0] = (x * 30) & 0xFF; // R
					wd[idx + 1] = (y * 30) & 0xFF; // G
					wd[idx + 2] = ((x + y) * 20) & 0xFF; // B
					wd[idx + 3] = 128 + (x & 0x7F); // A
				}
			}
		}

		Ref<Image> src_img;
		src_img.instance();
		src_img->create(w, h, false, Image::FORMAT_RGBA8, data);
		REQUIRE(src_img.is_valid());

		// Convert to al_gfx bitmap via from_image
		AlBitmapGfx *factory = AlBitmapGfx::get_singleton();
		REQUIRE(factory);
		Ref<GdAlBitmapGfx> gfx = factory->from_image(src_img);
		REQUIRE(gfx.is_valid());
		CHECK(gfx->get_width() == w);
		CHECK(gfx->get_height() == h);

		// Convert back via get_image
		Ref<Image> result = gfx->get_image();
		REQUIRE(result.is_valid());

		// Verify roundtrip pixel accuracy
		result->lock();
		src_img->lock();
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				Color orig = src_img->get_pixel(x, y);
				Color rt = result->get_pixel(x, y);
				CHECK(rt.r == doctest::Approx(orig.r).epsilon(0.02));
				CHECK(rt.g == doctest::Approx(orig.g).epsilon(0.02));
				CHECK(rt.b == doctest::Approx(orig.b).epsilon(0.02));
				CHECK(rt.a == doctest::Approx(orig.a).epsilon(0.02));
			}
		}
		result->unlock();
		src_img->unlock();
	}

	TEST_CASE("GdAlBitmapGfx: get_image works with non-32-bit depth") {
		_ensure_al_init();
		// Test 16-bit depth — uses the general scanline path
		BITMAP *b = algfx_create_bitmap_ex(16, 8, 8);
		REQUIRE(b);
		algfx_clear_to_color(b, algfx_makecol_depth(16, 0, 0, 0));

		// Draw some colored pixels via putpixel
		algfx_putpixel(b, 0, 0, algfx_makecol_depth(16, 255, 0, 0));
		algfx_putpixel(b, 1, 0, algfx_makecol_depth(16, 0, 255, 0));
		algfx_putpixel(b, 2, 0, algfx_makecol_depth(16, 0, 0, 255));

		Ref<GdAlBitmapGfx> gfx;
		gfx.instance();
		gfx->_init_from_bitmap(b, true);

		Ref<Image> img = gfx->get_image();
		REQUIRE(img.is_valid());
		CHECK(img->get_format() == Image::FORMAT_RGBA8);

		img->lock();
		// Red pixel (16-bit has lower precision, allow wider epsilon)
		Color r = img->get_pixel(0, 0);
		CHECK(r.r > 0.9);
		CHECK(r.g < 0.1);
		CHECK(r.b < 0.1);
		CHECK(r.a == doctest::Approx(1.0)); // non-32-bit always 255 alpha

		// Green pixel
		Color g = img->get_pixel(1, 0);
		CHECK(g.r < 0.1);
		CHECK(g.g > 0.9);
		CHECK(g.b < 0.1);

		// Blue pixel
		Color bl = img->get_pixel(2, 0);
		CHECK(bl.r < 0.1);
		CHECK(bl.g < 0.1);
		CHECK(bl.b > 0.9);
		img->unlock();
	}

	TEST_CASE("al_gfx: get_rle_sprite creates compressed sprite") {
		_ensure_al_init();
		BITMAP *src = algfx_create_bitmap_ex(32, 16, 16);
		// Fill with mask color (transparent) except a small rect
		algfx_clear_to_color(src, algfx_makecol(255, 0, 255));
		algfx_rectfill(src, 4, 4, 11, 11, algfx_makecol(0, 200, 100));

		RLE_SPRITE *rle = algfx_get_rle_sprite(src);
		REQUIRE(rle != nullptr);
		CHECK(rle->w == 16);
		CHECK(rle->h == 16);
		CHECK(rle->color_depth == 32);
		CHECK(rle->size > 0);
		// RLE should be smaller than raw bitmap (16*16*4 = 1024 bytes)
		CHECK(rle->size < 1024);

		algfx_destroy_rle_sprite(rle);
		algfx_destroy_bitmap(src);
	}

	TEST_CASE("al_gfx: draw_rle_sprite renders correctly") {
		_ensure_al_init();
		BITMAP *src = algfx_create_bitmap_ex(32, 8, 8);
		algfx_clear_to_color(src, algfx_makecol(255, 0, 255)); // mask
		algfx_rectfill(src, 2, 2, 5, 5, algfx_makecol(0, 255, 0)); // green center

		RLE_SPRITE *rle = algfx_get_rle_sprite(src);
		REQUIRE(rle);

		BITMAP *dst = algfx_create_bitmap_ex(32, 32, 32);
		algfx_clear_to_color(dst, algfx_makecol(0, 0, 0));

		algfx_draw_rle_sprite(dst, rle, 10, 10);

		// Green pixels should appear in the drawn area
		int c = algfx_getpixel(dst, 12, 12);
		CHECK(algfx_getg32(c) == 255);
		CHECK(algfx_getr32(c) == 0);

		// Masked area should remain black
		int bg = algfx_getpixel(dst, 10, 10);
		CHECK(bg == algfx_makecol(0, 0, 0));

		// Outside sprite area should be black
		CHECK(algfx_getpixel(dst, 0, 0) == algfx_makecol(0, 0, 0));

		algfx_destroy_rle_sprite(rle);
		algfx_destroy_bitmap(src);
		algfx_destroy_bitmap(dst);
	}

	TEST_CASE("GdAlBitmapGfx: get_rle_sprite and draw_rle_sprite wrapper") {
		_ensure_al_init();
		Ref<GdAlBitmapGfx> src;
		src.instance();
		src->_init_from_bitmap(algfx_create_bitmap_ex(32, 16, 16), true);

		// Fill with mask color, draw green rect
		BITMAP *sb = src->_get_bitmap();
		algfx_clear_to_color(sb, algfx_makecol(255, 0, 255));
		algfx_rectfill(sb, 4, 4, 11, 11, algfx_makecol(0, 200, 100));

		Ref<GdAlRleSprite> rle = src->get_rle_sprite();
		REQUIRE(rle.is_valid());
		CHECK(rle->is_valid());
		CHECK(rle->get_width() == 16);
		CHECK(rle->get_height() == 16);
		CHECK(rle->get_color_depth() == 32);
		CHECK(rle->get_size() > 0);

		// Draw RLE sprite onto destination
		Ref<GdAlBitmapGfx> dst;
		dst.instance();
		dst->_init_from_bitmap(algfx_create_bitmap_ex(32, 32, 32), true);
		dst->clear(Color(0, 0, 0));

		dst->draw_rle_sprite(rle, 4, 4);

		// Check drawn pixel
		Color px = dst->getpixel(8, 8);
		CHECK(px.g > 0.5);

		// Check masked area left background
		Color bg = dst->getpixel(4, 4);
		CHECK(bg.r == doctest::Approx(0.0).epsilon(0.02));
		CHECK(bg.g == doctest::Approx(0.0).epsilon(0.02));
		CHECK(bg.b == doctest::Approx(0.0).epsilon(0.02));
	}

	// -----------------------------------------------------------------------
	// Font from bitmap
	// -----------------------------------------------------------------------

	// Helper: create a minimal bitmap font with 2 characters ('A' and 'B').
	// Layout: yellow separator border around two 8x8 character cells.
	// For 32-bit truecolor, separator is yellow (255,255,0).
	//
	//  Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y
	//  Y . . . . . . . . Y . . . . . . . . Y
	//  Y . . . . . . . . Y . . . . . . . . Y
	//  Y . (A glyph) . . Y . (B glyph) . . Y
	//  ...
	//  Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y Y
	//
	static BITMAP *_make_test_font_bitmap() {
		// 2 chars, each 6x8, with 1px separator borders
		// Total: (1 + 6 + 1 + 6 + 1) x (1 + 8 + 1) = 15 x 10
		int cw = 6, ch = 8;
		int bw = 1 + cw + 1 + cw + 1; // 15
		int bh = 1 + ch + 1; // 10

		BITMAP *bmp = algfx_create_bitmap_ex(32, bw, bh);
		int yellow = algfx_makecol(255, 255, 0);
		int white = algfx_makecol(255, 255, 255);

		// Fill all yellow (separator)
		algfx_clear_to_color(bmp, yellow);

		// Clear character cells to black
		// Cell 0: x=1..6, y=1..8
		algfx_rectfill(bmp, 1, 1, cw, ch, 0);
		// Cell 1: x=8..13, y=1..8
		algfx_rectfill(bmp, cw + 2, 1, cw + 2 + cw - 1, ch, 0);

		// Draw a simple 'space' glyph (cell 0 — just black, since range starts at ' ')
		// Actually the first char IS space (ASCII 32). Let's put patterns in them
		// to verify font extraction works.

		// Cell 0 (space): leave black — no pixels
		// Cell 1 ('!'): draw a vertical line
		for (int y = 1; y <= 6; y++) {
			algfx_putpixel(bmp, cw + 2 + 2, y, white);
		}
		// Dot at bottom
		algfx_putpixel(bmp, cw + 2 + 2, 8, white);

		return bmp;
	}

	TEST_CASE("al_gfx: grab_font_from_bitmap creates font") {
		_ensure_al_init();
		BITMAP *fb = _make_test_font_bitmap();
		REQUIRE(fb);

		FONT *f = algfx_grab_font_from_bitmap(fb);
		REQUIRE(f);

		// 32-bit bitmaps always produce color fonts (mono detection uses
		// raw pixel value 255, which only works for 8-bit paletted bitmaps)
		CHECK(algfx_is_color_font(f));

		// Height should match cell height (8)
		CHECK(algfx_text_height(f) == 8);

		// Text length for "!" should equal the glyph width
		int len = algfx_text_length(f, "!");
		CHECK(len == 6);

		// Render with the font and verify pixels appear
		BITMAP *canvas = algfx_create_bitmap_ex(32, 32, 16);
		algfx_clear_to_color(canvas, 0);
		algfx_textout_ex(canvas, f, "!", 0, 0, algfx_makecol(255, 255, 255), -1);

		// Should have some white pixels from the '!' glyph
		bool found_white = false;
		for (int y = 0; y < 10 && !found_white; y++) {
			for (int x = 0; x < 10 && !found_white; x++) {
				if (algfx_getpixel(canvas, x, y) == algfx_makecol(255, 255, 255))
					found_white = true;
			}
		}
		CHECK(found_white);

		algfx_destroy_font(f);
		algfx_destroy_bitmap(canvas);
		algfx_destroy_bitmap(fb);
	}

	TEST_CASE("GdAlFont: wrapper creation and queries") {
		_ensure_al_init();
		BITMAP *fb = _make_test_font_bitmap();
		REQUIRE(fb);

		FONT *f = algfx_grab_font_from_bitmap(fb);
		REQUIRE(f);

		Ref<GdAlFont> gf;
		gf.instance();
		gf->_init_from_font(f);

		CHECK(gf->is_valid());
		CHECK(!gf->is_mono()); // 32-bit bitmap → color font
		CHECK(gf->is_color());
		CHECK(gf->get_height() == 8);
		CHECK(gf->get_length("!") == 6);

		algfx_destroy_bitmap(fb);
		// font is owned by GdAlFont — will be freed on destruction
	}

	TEST_CASE("GdAlBitmapGfx: set_font uses custom font for text rendering") {
		_ensure_al_init();
		BITMAP *fb = _make_test_font_bitmap();
		REQUIRE(fb);

		FONT *f = algfx_grab_font_from_bitmap(fb);
		REQUIRE(f);

		Ref<GdAlFont> gf;
		gf.instance();
		gf->_init_from_font(f);

		// Create canvas
		Ref<GdAlBitmapGfx> canvas;
		canvas.instance();
		canvas->_init_from_bitmap(algfx_create_bitmap_ex(32, 64, 16), true);
		canvas->clear(Color(0, 0, 0));

		// Set custom font and draw
		canvas->set_font(gf);
		CHECK(canvas->get_font() == gf);

		// Text height should now reflect custom font
		CHECK(canvas->get_text_height() == 8);
		CHECK(canvas->get_text_length("!") == 6);

		canvas->text("!", 0, 0, Color(1, 1, 1));

		// Verify pixels were drawn
		bool found = false;
		for (int y = 0; y < 10 && !found; y++) {
			for (int x = 0; x < 10 && !found; x++) {
				Color px = canvas->getpixel(x, y);
				if (px.r > 0.5 && px.g > 0.5 && px.b > 0.5)
					found = true;
			}
		}
		CHECK(found);

		// Reset font to built-in
		canvas->set_font(Ref<GdAlFont>());
		CHECK(canvas->get_text_height() == 8); // built-in is also 8px

		algfx_destroy_bitmap(fb);
	}

	TEST_CASE("AlBitmapGfx: font_from_bitmap creates GdAlFont from wrapper bitmap") {
		_ensure_al_init();

		// Create the test font bitmap via wrapper
		Ref<GdAlBitmapGfx> fb_wrap;
		fb_wrap.instance();
		fb_wrap->_init_from_bitmap(_make_test_font_bitmap(), true);

		// Use existing singleton registered by register_types
		AlBitmapGfx *factory = AlBitmapGfx::get_singleton();
		REQUIRE(factory);
		Ref<GdAlFont> gf = factory->font_from_bitmap(fb_wrap);

		REQUIRE(gf.is_valid());
		CHECK(gf->is_valid());
		CHECK(gf->is_color()); // 32-bit bitmap → color font
		CHECK(gf->get_height() == 8);
	}

} // TEST_SUITE("algfx albmp")

// ============================================================================
// Wrapper behaviour (memo.md: issues fixed 2026-12-04 and new features)
// ============================================================================

static Ref<GdAlBitmapGfx> _gfx(int w, int h, int depth = 32) {
	_ensure_al_init();
	Ref<GdAlBitmapGfx> g = AlBitmapGfx::get_singleton()->create_bitmap_ex(depth, w, h);
	REQUIRE(g.is_valid());
	return g;
}

static int _count_pixels(const Ref<GdAlBitmapGfx> &g, const Color &c) {
	int n = 0;
	for (int y = 0; y < g->get_height(); y++) {
		for (int x = 0; x < g->get_width(); x++) {
			n += g->getpixel(x, y).is_equal_approx(c);
		}
	}
	return n;
}

static PoolVector3Array _quad(float z) {
	PoolVector3Array q;
	q.push_back(Vector3(0, 0, z));
	q.push_back(Vector3(31, 0, z));
	q.push_back(Vector3(31, 31, z));
	q.push_back(Vector3(0, 31, z));
	return q;
}

TEST_SUITE("algfx albmp wrapper") {
	TEST_CASE("get_image: primitives on a plain bitmap export opaque") {
		Ref<GdAlBitmapGfx> g = _gfx(8, 8);
		CHECK_FALSE(g->is_keep_alpha());
		g->clear(Color(0, 0, 1));
		g->rectfill(2, 2, 5, 5, Color(1, 0, 0));
		Ref<Image> img = g->get_image();
		img->lock();
		CHECK(img->get_pixel(0, 0).is_equal_approx(Color(0, 0, 1, 1)));
		CHECK(img->get_pixel(3, 3).is_equal_approx(Color(1, 0, 0, 1)));
		img->unlock();
	}

	TEST_CASE("keep_alpha: drawn alpha is kept and exported") {
		Ref<GdAlBitmapGfx> g = _gfx(4, 4);
		g->set_keep_alpha(true);
		g->clear(Color(0, 0, 0, 0));
		g->putpixel(1, 1, Color(1, 0, 0, 0.5));
		CHECK(g->getpixel(0, 0).a == doctest::Approx(0.0));
		CHECK(g->getpixel(1, 1).a == doctest::Approx(128 / 255.0));
		Ref<Image> img = g->get_image();
		img->lock();
		CHECK(img->get_pixel(0, 0).a == doctest::Approx(0.0));
		CHECK(img->get_pixel(1, 1).a == doctest::Approx(128 / 255.0));
		img->unlock();
		// 16-bit bitmaps have no alpha: always opaque
		Ref<GdAlBitmapGfx> g16 = _gfx(2, 2, 16);
		g16->set_keep_alpha(true);
		g16->clear(Color(1, 1, 1, 0));
		CHECK(g16->getpixel(0, 0).a == doctest::Approx(1.0));
	}

	TEST_CASE("from_image keeps alpha; from_image to other depths") {
		Ref<Image> img;
		img.instance();
		img->create(4, 2, false, Image::FORMAT_RGBA8);
		img->lock();
		img->set_pixel(0, 0, Color(1, 0, 0, 0.25));
		img->set_pixel(1, 0, Color(0, 1, 0, 1));
		img->unlock();
		Ref<GdAlBitmapGfx> g = AlBitmapGfx::get_singleton()->from_image(img);
		REQUIRE(g.is_valid());
		CHECK(g->is_keep_alpha());
		CHECK(g->getpixel(0, 0).a == doctest::Approx(0.25).epsilon(0.01));

		Ref<GdAlBitmapGfx> g16 = AlBitmapGfx::get_singleton()->from_image(img, 16);
		REQUIRE(g16.is_valid());
		CHECK(g16->get_color_depth() == 16);
		CHECK_FALSE(g16->is_keep_alpha());
		CHECK(g16->getpixel(1, 0).g > 0.9);

		// RGB8 images convert too
		Ref<Image> rgb = img->duplicate();
		rgb->convert(Image::FORMAT_RGB8);
		Ref<GdAlBitmapGfx> g3 = AlBitmapGfx::get_singleton()->from_image(rgb);
		REQUIRE(g3.is_valid());
		CHECK(g3->getpixel(1, 0).is_equal_approx(Color(0, 1, 0, 1)));
	}

	TEST_CASE("colours clamp (HDR / negative components)") {
		Ref<GdAlBitmapGfx> g = _gfx(2, 2);
		g->putpixel(0, 0, Color(2.0, -1.0, 0.5));
		Color c = g->getpixel(0, 0);
		CHECK(c.r == doctest::Approx(1.0));
		CHECK(c.g == doctest::Approx(0.0));
		CHECK(c.b == doctest::Approx(128 / 255.0));
		// out of the bitmap: transparent black, not a converted -1
		CHECK(g->getpixel(5, 5) == Color(0, 0, 0, 0));
	}

	TEST_CASE("TGA buffers: round trip, 24-bit for plain bitmaps, alpha kept") {
		AlBitmapGfx *f = AlBitmapGfx::get_singleton();
		Ref<GdAlBitmapGfx> g = _gfx(5, 3);
		g->clear(Color(0, 0.5, 1));
		g->putpixel(4, 2, Color(1, 0, 0));
		PoolByteArray tga = f->save_tga_to_buffer(g);
		REQUIRE(tga.size() > 18);
		CHECK(tga[16] == 24); // no alpha channel written

		Ref<GdAlBitmapGfx> back = f->load_tga_from_buffer(tga);
		REQUIRE(back.is_valid());
		CHECK(back->get_width() == 5);
		CHECK(back->get_height() == 3);
		CHECK(back->getpixel(4, 2).is_equal_approx(Color(1, 0, 0)));
		CHECK(back->getpixel(0, 0).is_equal_approx(g->getpixel(0, 0)));
		CHECK_FALSE(back->is_keep_alpha());

		Ref<GdAlBitmapGfx> a = _gfx(2, 2);
		a->set_keep_alpha(true);
		a->clear(Color(1, 1, 1, 0.5));
		PoolByteArray tga32 = f->save_tga_to_buffer(a);
		REQUIRE(tga32.size() > 18);
		CHECK(tga32[16] == 32);
		Ref<GdAlBitmapGfx> a2 = f->load_tga_from_buffer(tga32);
		REQUIRE(a2.is_valid());
		CHECK(a2->is_keep_alpha());
		CHECK(a2->getpixel(1, 1).a == doctest::Approx(128 / 255.0));
	}

	TEST_CASE("TGA buffers: bad data is rejected") {
		AlBitmapGfx *f = AlBitmapGfx::get_singleton();
		Ref<GdAlBitmapGfx> g = _gfx(16, 16);
		PoolByteArray tga = f->save_tga_to_buffer(g);
		PoolByteArray truncated = tga.subarray(0, tga.size() / 2);
		_print_error_enabled = false;
		CHECK(f->load_tga_from_buffer(truncated).is_null());
		PoolByteArray junk;
		junk.resize(40);
		memset(junk.write().ptr(), 0xEE, 40);
		CHECK(f->load_tga_from_buffer(junk).is_null());
		CHECK(f->load_tga_from_buffer(PoolByteArray()).is_null());
		_print_error_enabled = true;
	}

	TEST_CASE("TGA files: user:// path with non-ASCII name") {
		AlBitmapGfx *f = AlBitmapGfx::get_singleton();
		Ref<GdAlBitmapGfx> g = _gfx(3, 3);
		g->clear(Color(0, 1, 0));
		const String path = "user://algfx_tést_żółw.tga";
		REQUIRE(f->save_tga(path, g) == OK);
		Ref<GdAlBitmapGfx> back = f->load_tga(path);
		REQUIRE(back.is_valid());
		CHECK(back->getpixel(1, 1).is_equal_approx(Color(0, 1, 0)));
		DirAccess::remove_file_or_error(ProjectSettings::get_singleton()->globalize_path(path));
		_print_error_enabled = false;
		CHECK(f->load_tga("user://algfx_missing.tga").is_null());
		_print_error_enabled = true;
	}

	TEST_CASE("text is UTF-8") {
		Ref<GdAlBitmapGfx> g = _gfx(64, 16);
		const int w = g->get_text_length("a");
		CHECK(w == 8);
		CHECK(g->get_text_length(String::utf8("ééé")) == 3 * w);
		CHECK(g->get_text_length(String::utf8("żółw")) == 4 * w);
		g->clear(Color(0, 0, 0));
		g->text(String::utf8("é"), 0, 0, Color(1, 1, 1));
		CHECK(_count_pixels(g, Color(1, 1, 1)) > 0);
	}

	TEST_CASE("get_clip_rect has inclusive corners") {
		Ref<GdAlBitmapGfx> g = _gfx(20, 10);
		CHECK(g->get_clip_rect() == Rect2(0, 0, 20, 10));
		g->set_clip_rect(2, 3, 9, 7);
		CHECK(g->get_clip_rect() == Rect2(2, 3, 8, 5));
	}

	TEST_CASE("arc keeps fractional angles") {
		Ref<GdAlBitmapGfx> a = _gfx(420, 420);
		Ref<GdAlBitmapGfx> b = _gfx(420, 420);
		a->clear(Color(0, 0, 0));
		b->clear(Color(0, 0, 0));
		// itofix() truncated both to 1 Allegro unit (1.4 degrees)
		a->arc(Vector2(210, 210), 0, 2.0, 200, Color(1, 1, 1));
		b->arc(Vector2(210, 210), 0, 2.8, 200, Color(1, 1, 1));
		CHECK(_count_pixels(b, Color(1, 1, 1)) > _count_pixels(a, Color(1, 1, 1)));
	}

	TEST_CASE("drawing state is per bitmap and never leaks") {
		Ref<GdAlBitmapGfx> a = _gfx(4, 4);
		Ref<GdAlBitmapGfx> b = _gfx(4, 4);
		a->clear(Color(1, 1, 1));
		b->clear(Color(1, 1, 1));
		a->set_xor_mode(true);
		CHECK(a->get_drawing_mode() == GdAlBitmapGfx::MODE_XOR);
		a->putpixel(0, 0, Color(1, 1, 1)); // xor: white ^ white = black
		b->putpixel(0, 0, Color(1, 0, 0)); // b stays solid
		CHECK(a->getpixel(0, 0).is_equal_approx(Color(0, 0, 0)));
		CHECK(b->getpixel(0, 0).is_equal_approx(Color(1, 0, 0)));
		// the library itself is still in solid mode
		BITMAP *raw = _test_bitmap(2, 2);
		algfx_putpixel(raw, 0, 0, algfx_makecol(255, 0, 0));
		algfx_putpixel(raw, 0, 0, algfx_makecol(255, 0, 0));
		CHECK(algfx_getpixel(raw, 0, 0) == algfx_makecol(255, 0, 0));
		algfx_destroy_bitmap(raw);
		a->solid_mode();
		a->putpixel(1, 0, Color(1, 0, 0));
		CHECK(a->getpixel(1, 0).is_equal_approx(Color(1, 0, 0)));

		// pattern modes need a pattern, and not the bitmap itself
		_print_error_enabled = false;
		a->set_drawing_mode(GdAlBitmapGfx::MODE_COPY_PATTERN);
		CHECK(a->get_drawing_mode() == GdAlBitmapGfx::MODE_SOLID);
		a->set_drawing_mode(GdAlBitmapGfx::MODE_COPY_PATTERN, a);
		CHECK(a->get_drawing_mode() == GdAlBitmapGfx::MODE_SOLID);
		_print_error_enabled = true;
	}

	TEST_CASE("blenders are per bitmap (trans, multiply)") {
		Ref<GdAlBitmapGfx> a = _gfx(4, 4);
		Ref<GdAlBitmapGfx> b = _gfx(4, 4);
		a->clear(Color(1, 1, 1));
		b->clear(Color(1, 1, 1));
		a->set_blender(GdAlBitmapGfx::BLEND_MULTIPLY, 0, 0, 0, 255);
		a->set_drawing_mode(GdAlBitmapGfx::MODE_TRANS);
		b->set_trans_blender(0, 0, 0, 128);
		b->set_drawing_mode(GdAlBitmapGfx::MODE_TRANS);
		a->rectfill(0, 0, 3, 3, Color(1, 0, 0));
		b->rectfill(0, 0, 3, 3, Color(0, 0, 0));
		Color ca = a->getpixel(1, 1);
		Color cb = b->getpixel(1, 1);
		CHECK(a->get_blender() == GdAlBitmapGfx::BLEND_MULTIPLY);
		CHECK(ca.r > 0.9);
		CHECK(ca.g < 0.05); // white * red = red
		CHECK(cb.r == doctest::Approx(0.5).epsilon(0.03)); // half way to black
		CHECK(cb.g == doctest::Approx(0.5).epsilon(0.03));
	}

	TEST_CASE("z-buffer: disable works, global _zbuffer not left set") {
		Ref<GdAlBitmapGfx> g = _gfx(32, 32);
		g->clear(Color(0, 0, 0));
		g->create_zbuffer();
		CHECK(g->is_zbuffer_enabled());
		CHECK(algfx__zbuffer == nullptr);
		// near (z small) red, then far blue behind it
		g->quad3d_flat(_quad(1), Color(1, 0, 0));
		g->quad3d_flat(_quad(10), Color(0, 0, 1));
		CHECK(g->getpixel(16, 16).is_equal_approx(Color(1, 0, 0)));
		CHECK(algfx__zbuffer == nullptr);
		g->disable_zbuffer();
		CHECK_FALSE(g->is_zbuffer_enabled());
		CHECK(g->has_zbuffer());
		g->quad3d_flat(_quad(10), Color(0, 0, 1));
		CHECK(g->getpixel(16, 16).is_equal_approx(Color(0, 0, 1)));
		g->destroy_zbuffer();
		CHECK_FALSE(g->has_zbuffer());
		CHECK(algfx__zbuffer == nullptr);
	}

	TEST_CASE("sub-bitmap keeps its parent alive") {
		Ref<GdAlBitmapGfx> sub;
		{
			Ref<GdAlBitmapGfx> parent = _gfx(16, 16);
			parent->clear(Color(0, 0, 1));
			sub = parent->create_sub_bitmap(4, 4, 8, 8);
			REQUIRE(sub.is_valid());
		} // parent's last script reference dropped
		CHECK(sub->is_sub_bitmap());
		CHECK(sub->getpixel(0, 0).is_equal_approx(Color(0, 0, 1)));
		sub->putpixel(1, 1, Color(1, 0, 0));
		CHECK(sub->getpixel(1, 1).is_equal_approx(Color(1, 0, 0)));
		_print_error_enabled = false;
		CHECK(sub->create_sub_bitmap(4, 4, 8, 8).is_null()); // outside
		_print_error_enabled = true;
	}

	TEST_CASE("draw_lit_sprite: level and tint") {
		Ref<GdAlBitmapGfx> spr = _gfx(4, 4);
		spr->clear(Color(1, 1, 1));
		Ref<GdAlBitmapGfx> dst = _gfx(8, 8);
		dst->clear(Color(0, 0, 0));
		dst->draw_lit_sprite(spr, 0, 0, 255, Color(1, 0, 0));
		Color c = dst->getpixel(1, 1);
		CHECK(c.r > 0.9);
		CHECK(c.g < 0.1);
		dst->draw_lit_sprite(spr, 4, 4, 0, Color(1, 0, 0)); // level 0: untouched sprite
		CHECK(dst->getpixel(5, 5).is_equal_approx(Color(1, 1, 1)));
	}

	TEST_CASE("stretch_sprite and masked_stretch_blit_from skip the mask colour") {
		Ref<GdAlBitmapGfx> spr = _gfx(2, 2);
		spr->clear(Color(1, 0, 1)); // magenta = mask colour at 32-bit
		spr->putpixel(0, 0, Color(1, 1, 0));
		Ref<GdAlBitmapGfx> dst = _gfx(8, 8);
		dst->clear(Color(0, 0, 1));
		dst->stretch_sprite(spr, Rect2(0, 0, 4, 4));
		CHECK(dst->getpixel(1, 1).is_equal_approx(Color(1, 1, 0)));
		CHECK(dst->getpixel(3, 3).is_equal_approx(Color(0, 0, 1)));
		dst->masked_stretch_blit_from(spr, Rect2(0, 0, 2, 2), Rect2(4, 4, 4, 4));
		CHECK(dst->getpixel(4, 4).is_equal_approx(Color(1, 1, 0)));
		CHECK(dst->getpixel(7, 7).is_equal_approx(Color(0, 0, 1)));
		dst->stretch_blit_from(spr, Rect2(0, 0, 2, 2), Rect2(0, 4, 4, 4));
		CHECK(dst->getpixel(3, 7).is_equal_approx(Color(1, 0, 1))); // not masked
	}

	TEST_CASE("draw_alpha_sprite blends per pixel and composites alpha") {
		Ref<Image> img;
		img.instance();
		img->create(2, 2, false, Image::FORMAT_RGBA8);
		img->fill(Color(1, 0, 0, 0.5));
		Ref<GdAlBitmapGfx> spr = AlBitmapGfx::get_singleton()->from_image(img);
		Ref<GdAlBitmapGfx> dst = _gfx(4, 4);
		dst->clear(Color(0, 0, 1));
		dst->draw_alpha_sprite(spr, 0, 0);
		Color c = dst->getpixel(0, 0);
		CHECK(c.r == doctest::Approx(0.5).epsilon(0.03));
		CHECK(c.b == doctest::Approx(0.5).epsilon(0.03));
		CHECK(dst->getpixel(3, 3).is_equal_approx(Color(0, 0, 1)));
		Ref<Image> out = dst->get_image();
		out->lock();
		CHECK(out->get_pixel(0, 0).a == doctest::Approx(1.0)); // plain target: opaque
		out->unlock();

		Ref<GdAlBitmapGfx> layer = _gfx(4, 4);
		layer->set_keep_alpha(true);
		layer->clear(Color(0, 0, 0, 0));
		layer->draw_alpha_sprite(spr, 1, 1);
		CHECK(layer->getpixel(1, 1).a == doctest::Approx(128 / 255.0).epsilon(0.02));
		CHECK(layer->getpixel(0, 0).a == doctest::Approx(0.0));
	}

	TEST_CASE("triangle3d: textures with uvs, GRGB colours, bad input") {
		Ref<GdAlBitmapGfx> tex = _gfx(16, 16);
		tex->clear(Color(0, 1, 0));
		Ref<GdAlBitmapGfx> g = _gfx(32, 32);
		g->clear(Color(0, 0, 0));
		PoolVector3Array v;
		v.push_back(Vector3(0, 0, 1));
		v.push_back(Vector3(31, 0, 1));
		v.push_back(Vector3(0, 31, 1));
		PoolColorArray c;
		for (int i = 0; i < 3; i++) {
			c.push_back(Color(1, 0, 0));
		}
		PoolVector2Array uv;
		uv.push_back(Vector2(0, 0));
		uv.push_back(Vector2(15, 0));
		uv.push_back(Vector2(0, 15));
		g->triangle3d(GdAlBitmapGfx::POLY_ATEX, v, c, tex, uv);
		CHECK(g->getpixel(5, 5).is_equal_approx(Color(0, 1, 0)));

		g->clear(Color(0, 0, 0));
		g->triangle3d(GdAlBitmapGfx::POLY_GRGB, v, c);
		CHECK(g->getpixel(5, 5).is_equal_approx(Color(1, 0, 0)));

		g->clear(Color(0, 0, 0));
		_print_error_enabled = false;
		g->triangle3d(GdAlBitmapGfx::POLY_ATEX, v, c); // no texture: refused, no crash
		g->triangle3d(99, v, c);
		PoolVector2Array one_uv;
		one_uv.push_back(Vector2());
		g->triangle3d(GdAlBitmapGfx::POLY_FLAT, v, c, Ref<GdAlBitmapGfx>(), one_uv); // needs 3 uvs
		_print_error_enabled = true;
		CHECK(_count_pixels(g, Color(0, 0, 0)) == 32 * 32);
	}

	TEST_CASE("sources of another depth are refused") {
		Ref<GdAlBitmapGfx> s16 = _gfx(4, 4, 16);
		Ref<GdAlBitmapGfx> d = _gfx(8, 8);
		d->clear(Color(0, 0, 0));
		s16->clear(Color(1, 1, 1));
		_print_error_enabled = false;
		d->stretch_blit_from(s16, Rect2(0, 0, 4, 4), Rect2(0, 0, 8, 8));
		d->rotate_sprite(s16, Vector2(), 0);
		_print_error_enabled = true;
		CHECK(_count_pixels(d, Color(0, 0, 0)) == 64);
		d->blit_from(s16, Rect2(0, 0, 4, 4), Vector2()); // blit converts
		CHECK(d->getpixel(1, 1).is_equal_approx(Color(1, 1, 1)));
	}

	TEST_CASE("AlBitmapGfx.set_color_depth is only the create_bitmap default") {
		AlBitmapGfx *f = AlBitmapGfx::get_singleton();
		f->set_color_depth(16);
		Ref<GdAlBitmapGfx> g = f->create_bitmap(4, 4);
		CHECK(g->get_color_depth() == 16);
		CHECK(algfx_get_color_depth() == 32);
		g->clear(Color(1, 0, 0));
		CHECK(g->getpixel(0, 0).r > 0.9);
		f->set_color_depth(32);
		_print_error_enabled = false;
		f->set_color_depth(12);
		_print_error_enabled = true;
		CHECK(f->get_color_depth() == 32);
	}

	TEST_CASE("8-bit palette API") {
		AlBitmapGfx *f = AlBitmapGfx::get_singleton();
		PoolColorArray saved = f->get_palette();
		CHECK(saved.size() == 256);

		PoolColorArray pal;
		pal.push_back(Color(0, 0, 0));
		pal.push_back(Color(1, 0, 0));
		pal.push_back(Color(0, 0, 1));
		f->set_palette(pal);
		PoolColorArray back = f->get_palette();
		CHECK(back.size() == 256);
		CHECK(back[1].is_equal_approx(Color(1, 0, 0)));
		CHECK(back[200].is_equal_approx(Color(0, 0, 0)));

		Ref<GdAlBitmapGfx> g8 = _gfx(4, 4, 8);
		g8->clear(Color(0, 0, 1));
		g8->putpixel(0, 0, Color(1, 0, 0));
		Ref<Image> img = g8->get_image();
		img->lock();
		CHECK(img->get_pixel(0, 0).is_equal_approx(Color(1, 0, 0, 1)));
		CHECK(img->get_pixel(1, 1).is_equal_approx(Color(0, 0, 1, 1)));
		img->unlock();

		PoolColorArray p332 = f->generate_332_palette();
		CHECK(p332.size() == 256);
		Ref<GdAlBitmapGfx> src = _gfx(8, 8);
		src->clear(Color(0.2, 0.6, 0.4));
		CHECK(f->generate_optimized_palette(src).size() == 256);

		f->set_palette(saved);
	}

	TEST_CASE("AlBitmapGfxNode uploads only changed rows") {
		AlBitmapGfxNode *node = memnew(AlBitmapGfxNode);
		Ref<GdAlBitmapGfx> g = _gfx(16, 12);
		g->clear(Color(0, 0, 0));
		node->set_bitmap(g);
		CHECK(node->update_texture() == 12); // first upload: everything
		REQUIRE(node->get_texture().is_valid());
		CHECK(node->get_texture()->get_width() == 16);
		CHECK(node->update_texture() == 0); // nothing changed
		g->putpixel(3, 5, Color(1, 1, 1));
		g->putpixel(3, 7, Color(1, 1, 1));
		CHECK(node->update_texture() == 3);
		CHECK(node->get_last_upload() == Vector2(5, 3));
		CHECK(node->update_texture() == 0);
		// a new bitmap of another size: full upload again
		node->set_bitmap(_gfx(8, 8));
		CHECK(node->update_texture() == 8);
		node->set_bitmap(Ref<GdAlBitmapGfx>());
		CHECK(node->update_texture() == 0);
		CHECK(node->get_texture().is_null());
		memdelete(node);
	}
}

#endif // DOCTEST
