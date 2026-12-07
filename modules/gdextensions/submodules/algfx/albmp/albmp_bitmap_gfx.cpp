/**************************************************************************/
/*  albmp_bitmap_gfx.cpp                                                  */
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

// GdAlFont, GdAlRleSprite, GdAlBitmapGfx and the shared helpers. The
// singleton is in albmp_singleton.cpp, the node in albmp_node.cpp, render_demo
// in albmp_demo.cpp and the doctests in albmp_tests.cpp.

#include "core/math/math_funcs.h"

#include "albmp_internal.h"

// ============================================================================
// Helpers
// ============================================================================

namespace albmp {

static inline int _c8(float v) {
	return CLAMP((int)Math::round(v * 255.0f), 0, 255);
}

int color_to_pixel(BITMAP *b, const Color &c, bool alpha) {
	int depth = algfx_bitmap_color_depth(b);
	if (depth == 32 && alpha) {
		return algfx_makeacol32(_c8(c.r), _c8(c.g), _c8(c.b), _c8(c.a));
	}
	return algfx_makecol_depth(depth, _c8(c.r), _c8(c.g), _c8(c.b));
}

Color pixel_to_color(BITMAP *b, int c, bool alpha) {
	int depth = algfx_bitmap_color_depth(b);
	float a = (depth == 32 && alpha) ? algfx_geta32(c) / 255.0f : 1.0f;
	return Color(algfx_getr_depth(depth, c) / 255.0f, algfx_getg_depth(depth, c) / 255.0f,
			algfx_getb_depth(depth, c) / 255.0f, a);
}

void export_rgba8(BITMAP *b, uint8_t *dst, int y0, int y1, bool alpha) {
	const int w = b->w;
	const int depth = algfx_bitmap_color_depth(b);
	const bool rgba_layout = algfx__rgb_r_shift_32 == 0 && algfx__rgb_g_shift_32 == 8 &&
			algfx__rgb_b_shift_32 == 16 && algfx__rgb_a_shift_32 == 24;
	for (int y = y0; y < y1; y++) {
		const uint8_t *sl = (const uint8_t *)algfx_bmp_read_line(b, y);
		uint8_t *d = dst + (size_t)(y - y0) * w * 4;
		switch (depth) {
			case 32:
				if (rgba_layout) {
					memcpy(d, sl, (size_t)w * 4);
					if (!alpha) {
						for (int x = 0; x < w; x++) {
							d[x * 4 + 3] = 255;
						}
					}
				} else {
					for (int x = 0; x < w; x++, d += 4) {
						int c = ((const int *)sl)[x];
						d[0] = algfx_getr32(c);
						d[1] = algfx_getg32(c);
						d[2] = algfx_getb32(c);
						d[3] = alpha ? algfx_geta32(c) : 255;
					}
				}
				break;
			case 24:
				for (int x = 0; x < w; x++, d += 4) {
					int c = (sl[x * 3 + 2] << 16) | (sl[x * 3 + 1] << 8) | sl[x * 3];
					d[0] = algfx_getr24(c);
					d[1] = algfx_getg24(c);
					d[2] = algfx_getb24(c);
					d[3] = 255;
				}
				break;
			case 16:
			case 15:
				for (int x = 0; x < w; x++, d += 4) {
					int c = ((const unsigned short *)sl)[x];
					d[0] = algfx_getr_depth(depth, c);
					d[1] = algfx_getg_depth(depth, c);
					d[2] = algfx_getb_depth(depth, c);
					d[3] = 255;
				}
				break;
			default: // 8-bit: through the current palette
				for (int x = 0; x < w; x++, d += 4) {
					int c = sl[x];
					d[0] = algfx_getr8(c);
					d[1] = algfx_getg8(c);
					d[2] = algfx_getb8(c);
					d[3] = 255;
				}
				break;
		}
	}
}

BITMAP *load_tga_memory(const uint8_t *data, int size, bool *has_alpha) {
	*has_alpha = false;
	if (!data || size < 18) {
		return nullptr;
	}
	struct AL_FILE *f = algfx_al_io_open_memory(data, size);
	if (!f) {
		return nullptr;
	}
	BITMAP *b = algfx_load_tga_pf(f, nullptr);
	algfx_al_io_fclose(f);
	// byte 16: bits per pixel; byte 17 low nibble: alpha bits
	*has_alpha = b && algfx_bitmap_color_depth(b) == 32 && (data[16] == 32 || (data[17] & 0x0F) != 0);
	return b;
}

Ref<GdAlBitmapGfx> wrap(BITMAP *b, bool keep_alpha) {
	Ref<GdAlBitmapGfx> r;
	ERR_FAIL_COND_V(!b, r);
	r.instance();
	r->_init_from_bitmap(b, true);
	r->set_keep_alpha(keep_alpha && algfx_bitmap_color_depth(b) == 32);
	return r;
}

} // namespace albmp

// ============================================================================
// GdAlDrawScope
// ============================================================================

GdAlDrawScope::GdAlDrawScope(const GdAlBitmapGfx *g) {
	algfx_al_gfx_state_save(&saved);
	saved_zbuffer = algfx__zbuffer;
	if (g->bmp) {
		algfx_set_color_depth(algfx_bitmap_color_depth(g->bmp));
	}
	const int r = g->blend_r, gr = g->blend_g, b = g->blend_b, a = g->blend_a;
	switch (g->blend_mode) {
		case GdAlBitmapGfx::BLEND_ALPHA:
			algfx_set_alpha_blender();
			break;
		case GdAlBitmapGfx::BLEND_WRITE_ALPHA:
			algfx_set_write_alpha_blender();
			break;
		case GdAlBitmapGfx::BLEND_ADD:
			algfx_set_add_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_BURN:
			algfx_set_burn_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_COLOR:
			algfx_set_color_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_DIFFERENCE:
			algfx_set_difference_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_DISSOLVE:
			algfx_set_dissolve_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_DODGE:
			algfx_set_dodge_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_HUE:
			algfx_set_hue_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_INVERT:
			algfx_set_invert_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_LUMINANCE:
			algfx_set_luminance_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_MULTIPLY:
			algfx_set_multiply_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_SATURATION:
			algfx_set_saturation_blender(r, gr, b, a);
			break;
		case GdAlBitmapGfx::BLEND_SCREEN:
			algfx_set_screen_blender(r, gr, b, a);
			break;
		default:
			algfx_set_trans_blender(r, gr, b, a);
			break;
	}
	BITMAP *pat = g->pattern.is_valid() ? g->pattern->bmp : nullptr;
	int mode = g->draw_mode;
	if (!pat && mode >= DRAW_MODE_COPY_PATTERN && mode <= DRAW_MODE_MASKED_PATTERN) {
		mode = DRAW_MODE_SOLID;
	}
	algfx_drawing_mode(mode, pat, g->pattern_x, g->pattern_y);
	algfx__zbuffer = (g->zbuf && g->zbuf_enabled) ? g->zbuf : nullptr;
}

GdAlDrawScope::~GdAlDrawScope() {
	algfx__zbuffer = saved_zbuffer;
	algfx_al_gfx_state_restore(&saved);
}

// ============================================================================
// GdAlRleSprite
// ============================================================================

GdAlRleSprite::GdAlRleSprite() :
		rle(nullptr) {}

GdAlRleSprite::~GdAlRleSprite() {
	if (rle) {
		algfx_destroy_rle_sprite(rle);
		rle = nullptr;
	}
}

void GdAlRleSprite::_init_from_rle(RLE_SPRITE *p_rle) {
	if (rle) {
		algfx_destroy_rle_sprite(rle);
	}
	rle = p_rle;
}

int GdAlRleSprite::get_width() const {
	return rle ? rle->w : 0;
}

int GdAlRleSprite::get_height() const {
	return rle ? rle->h : 0;
}

int GdAlRleSprite::get_color_depth() const {
	return rle ? rle->color_depth : 0;
}

int GdAlRleSprite::get_size() const {
	return rle ? rle->size : 0;
}

bool GdAlRleSprite::is_valid() const {
	return rle != nullptr;
}

void GdAlRleSprite::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_width"), &GdAlRleSprite::get_width);
	ClassDB::bind_method(D_METHOD("get_height"), &GdAlRleSprite::get_height);
	ClassDB::bind_method(D_METHOD("get_color_depth"), &GdAlRleSprite::get_color_depth);
	ClassDB::bind_method(D_METHOD("get_size"), &GdAlRleSprite::get_size);
	ClassDB::bind_method(D_METHOD("is_valid"), &GdAlRleSprite::is_valid);
}

// ============================================================================
// GdAlFont
// ============================================================================

GdAlFont::GdAlFont() :
		fnt(nullptr) {}

GdAlFont::~GdAlFont() {
	if (fnt) {
		algfx_destroy_font(fnt);
		fnt = nullptr;
	}
}

void GdAlFont::_init_from_font(FONT *p_font) {
	if (fnt) {
		algfx_destroy_font(fnt);
	}
	fnt = p_font;
}

int GdAlFont::get_height() const {
	return fnt ? algfx_text_height(fnt) : 0;
}

int GdAlFont::get_length(const String &str) const {
	if (!fnt) {
		return 0;
	}
	CharString cs = str.utf8();
	return algfx_text_length(fnt, cs.get_data());
}

bool GdAlFont::is_valid() const {
	return fnt != nullptr;
}

bool GdAlFont::is_mono() const {
	return fnt ? algfx_is_mono_font(fnt) != 0 : false;
}

bool GdAlFont::is_color() const {
	return fnt ? algfx_is_color_font(fnt) != 0 : false;
}

void GdAlFont::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_height"), &GdAlFont::get_height);
	ClassDB::bind_method(D_METHOD("get_length", "str"), &GdAlFont::get_length);
	ClassDB::bind_method(D_METHOD("is_valid"), &GdAlFont::is_valid);
	ClassDB::bind_method(D_METHOD("is_mono"), &GdAlFont::is_mono);
	ClassDB::bind_method(D_METHOD("is_color"), &GdAlFont::is_color);
}

// ============================================================================
// GdAlBitmapGfx
// ============================================================================

#define ALBMP_SCOPE GdAlDrawScope _scope(this)

// sprite-like sources: valid; same depth as this bitmap (or 8-bit when allow8)
#define ALBMP_CHECK_SRC(m_src, m_allow8)                                                       \
	ERR_FAIL_COND(!bmp);                                                                       \
	ERR_FAIL_COND_MSG(!_check_sprite(m_src), "Invalid source bitmap.");                        \
	ERR_FAIL_COND_MSG(algfx_bitmap_color_depth(m_src->bmp) != algfx_bitmap_color_depth(bmp) && \
					!((m_allow8) && algfx_bitmap_color_depth(m_src->bmp) == 8),                \
			"Source and destination color depths differ.")

int GdAlBitmapGfx::_color_from_godot(const Color &c) const {
	ERR_FAIL_COND_V(!bmp, 0);
	return albmp::color_to_pixel(bmp, c, keep_alpha);
}

Color GdAlBitmapGfx::_color_to_godot(int c) const {
	ERR_FAIL_COND_V(!bmp, Color());
	return albmp::pixel_to_color(bmp, c, keep_alpha);
}

bool GdAlBitmapGfx::_check_sprite(const Ref<GdAlBitmapGfx> &p_sprite) const {
	return p_sprite.is_valid() && p_sprite->bmp;
}

int GdAlBitmapGfx::_ztype(int p_type) const {
	return (zbuf && zbuf_enabled) ? (p_type | POLYTYPE_ZBUF) : p_type;
}

int GdAlBitmapGfx::get_width() const {
	return bmp ? bmp->w : 0;
}

int GdAlBitmapGfx::get_height() const {
	return bmp ? bmp->h : 0;
}

int GdAlBitmapGfx::get_color_depth() const {
	return bmp ? algfx_bitmap_color_depth(bmp) : 0;
}

bool GdAlBitmapGfx::is_valid() const {
	return bmp != nullptr;
}

bool GdAlBitmapGfx::is_sub_bitmap() const {
	return bmp && algfx_is_sub_bitmap(bmp);
}

void GdAlBitmapGfx::set_keep_alpha(bool p_keep) {
	keep_alpha = p_keep;
}

bool GdAlBitmapGfx::is_keep_alpha() const {
	return keep_alpha;
}

void GdAlBitmapGfx::clear(const Color &p_color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_clear_to_color(bmp, _color_from_godot(p_color));
}

void GdAlBitmapGfx::putpixel(int x, int y, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_putpixel(bmp, x, y, _color_from_godot(color));
}

Color GdAlBitmapGfx::getpixel(int x, int y) const {
	ERR_FAIL_COND_V(!bmp, Color());
	if (x < 0 || y < 0 || x >= bmp->w || y >= bmp->h) {
		return Color(0, 0, 0, 0);
	}
	return _color_to_godot(algfx_getpixel(bmp, x, y));
}

void GdAlBitmapGfx::hline(int x1, int y, int x2, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx__allegro_hline(bmp, x1, y, x2, _color_from_godot(color));
}

void GdAlBitmapGfx::vline(int x, int y1, int y2, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx__allegro_vline(bmp, x, y1, y2, _color_from_godot(color));
}

void GdAlBitmapGfx::line(int x1, int y1, int x2, int y2, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_line(bmp, x1, y1, x2, y2, _color_from_godot(color));
}

void GdAlBitmapGfx::rect(int x1, int y1, int x2, int y2, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_rect(bmp, x1, y1, x2, y2, _color_from_godot(color));
}

void GdAlBitmapGfx::rectfill(int x1, int y1, int x2, int y2, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_rectfill(bmp, x1, y1, x2, y2, _color_from_godot(color));
}

void GdAlBitmapGfx::circle(int x, int y, int radius, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_circle(bmp, x, y, radius, _color_from_godot(color));
}

void GdAlBitmapGfx::circlefill(int x, int y, int radius, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_circlefill(bmp, x, y, radius, _color_from_godot(color));
}

void GdAlBitmapGfx::ellipse(int x, int y, int rx, int ry, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_ellipse(bmp, x, y, rx, ry, _color_from_godot(color));
}

void GdAlBitmapGfx::ellipsefill(int x, int y, int rx, int ry, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_ellipsefill(bmp, x, y, rx, ry, _color_from_godot(color));
}

void GdAlBitmapGfx::arc(const Vector2 &center, float ang1_deg, float ang2_deg, int radius, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	// Allegro angles: 256 = full circle, fixed point (fractions kept)
	fixed a1 = algfx_ftofix(ang1_deg * 256.0 / 360.0);
	fixed a2 = algfx_ftofix(ang2_deg * 256.0 / 360.0);
	algfx_arc(bmp, (int)center.x, (int)center.y, a1, a2, radius, _color_from_godot(color));
}

void GdAlBitmapGfx::triangle(const Vector2 &v1, const Vector2 &v2, const Vector2 &v3, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_triangle(bmp, (int)v1.x, (int)v1.y, (int)v2.x, (int)v2.y, (int)v3.x, (int)v3.y, _color_from_godot(color));
}

void GdAlBitmapGfx::polygon(const PoolVector2Array &vertices, const Color &color) {
	ERR_FAIL_COND(!bmp);
	int count = vertices.size();
	ERR_FAIL_COND(count < 3);

	Vector<int> points;
	points.resize(count * 2);
	PoolVector2Array::Read r = vertices.read();
	for (int i = 0; i < count; i++) {
		points.write[i * 2] = (int)r[i].x;
		points.write[i * 2 + 1] = (int)r[i].y;
	}
	ALBMP_SCOPE;
	algfx_polygon(bmp, count, points.ptr(), _color_from_godot(color));
}

void GdAlBitmapGfx::floodfill(int x, int y, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	algfx_floodfill(bmp, x, y, _color_from_godot(color));
}

void GdAlBitmapGfx::spline(const PoolVector2Array &points, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND(points.size() != 4);

	int pts[8];
	PoolVector2Array::Read r = points.read();
	for (int i = 0; i < 4; i++) {
		pts[i * 2] = (int)r[i].x;
		pts[i * 2 + 1] = (int)r[i].y;
	}
	ALBMP_SCOPE;
	algfx_spline(bmp, pts, _color_from_godot(color));
}

bool albmp::bezigon_args(const PoolVector2Array &nodes, const Variant &curviness, Vector<int> &pts, Vector<float> &curv) {
	int n = nodes.size();
	ERR_FAIL_COND_V_MSG(n < 2, false, "A bezigon needs at least 2 nodes.");
	pts.resize(n * 2);
	curv.resize(n);
	PoolVector2Array::Read r = nodes.read();
	for (int i = 0; i < n; i++) {
		pts.write[i * 2] = (int)r[i].x;
		pts.write[i * 2 + 1] = (int)r[i].y;
	}
	if (curviness.get_type() == Variant::REAL || curviness.get_type() == Variant::INT) {
		float c = curviness;
		for (int i = 0; i < n; i++) {
			curv.write[i] = c;
		}
	} else if (curviness.get_type() == Variant::POOL_REAL_ARRAY || curviness.get_type() == Variant::ARRAY) {
		PoolRealArray a = curviness;
		ERR_FAIL_COND_V_MSG(a.size() != n, false, "curviness needs one value per node (" + itos(n) + "), got " + itos(a.size()) + ".");
		PoolRealArray::Read ar = a.read();
		for (int i = 0; i < n; i++) {
			curv.write[i] = ar[i];
		}
	} else {
		ERR_FAIL_V_MSG(false, "curviness must be a number or a PoolRealArray.");
	}
	return true;
}

void GdAlBitmapGfx::bezigon(const PoolVector2Array &nodes, const Color &color, const Variant &curviness, int quality) {
	ERR_FAIL_COND(!bmp);
	Vector<int> pts;
	Vector<float> curv;
	if (!albmp::bezigon_args(nodes, curviness, pts, curv)) {
		return;
	}
	ALBMP_SCOPE;
	algfx_bezigon(bmp, nodes.size(), pts.ptr(), curv.ptr(), quality, _color_from_godot(color));
}

void GdAlBitmapGfx::bezigon_outline(const PoolVector2Array &nodes, const Color &color, const Variant &curviness, int quality) {
	ERR_FAIL_COND(!bmp);
	Vector<int> pts;
	Vector<float> curv;
	if (!albmp::bezigon_args(nodes, curviness, pts, curv)) {
		return;
	}
	ALBMP_SCOPE;
	algfx_bezigon_outline(bmp, nodes.size(), pts.ptr(), curv.ptr(), quality, _color_from_godot(color));
}

FONT *GdAlBitmapGfx::_active_font() const {
	if (current_font.is_valid() && current_font->_get_font()) {
		return current_font->_get_font();
	}
	return algfx_font; // built-in 8x8
}

void GdAlBitmapGfx::set_font(Ref<GdAlFont> p_font) {
	current_font = p_font;
}

Ref<GdAlFont> GdAlBitmapGfx::get_font() const {
	return current_font;
}

void GdAlBitmapGfx::text(const String &str, int x, int y, const Color &fg, const Color &bg) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	int bg_col = (bg.r < 0) ? -1 : _color_from_godot(bg);
	CharString cs = str.utf8();
	algfx_textout_ex(bmp, _active_font(), cs.get_data(), x, y, _color_from_godot(fg), bg_col);
}

void GdAlBitmapGfx::text_centered(const String &str, int x, int y, const Color &fg, const Color &bg) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	int bg_col = (bg.r < 0) ? -1 : _color_from_godot(bg);
	CharString cs = str.utf8();
	algfx_textout_centre_ex(bmp, _active_font(), cs.get_data(), x, y, _color_from_godot(fg), bg_col);
}

void GdAlBitmapGfx::text_right(const String &str, int x, int y, const Color &fg, const Color &bg) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	int bg_col = (bg.r < 0) ? -1 : _color_from_godot(bg);
	CharString cs = str.utf8();
	algfx_textout_right_ex(bmp, _active_font(), cs.get_data(), x, y, _color_from_godot(fg), bg_col);
}

int GdAlBitmapGfx::get_text_length(const String &str) const {
	CharString cs = str.utf8();
	return algfx_text_length(_active_font(), cs.get_data());
}

int GdAlBitmapGfx::get_text_height() const {
	return algfx_text_height(_active_font());
}

void GdAlBitmapGfx::blit_from(Ref<GdAlBitmapGfx> source, const Rect2 &src_rect, const Vector2 &dest_pos) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND(!_check_sprite(source));
	ALBMP_SCOPE;
	// blit converts between colour depths
	algfx_blit(source->bmp, bmp, (int)src_rect.position.x, (int)src_rect.position.y,
			(int)dest_pos.x, (int)dest_pos.y, (int)src_rect.size.x, (int)src_rect.size.y);
}

void GdAlBitmapGfx::stretch_blit_from(Ref<GdAlBitmapGfx> source, const Rect2 &src_rect, const Rect2 &dest_rect) {
	ALBMP_CHECK_SRC(source, false);
	ALBMP_SCOPE;
	algfx_stretch_blit(source->bmp, bmp,
			(int)src_rect.position.x, (int)src_rect.position.y, (int)src_rect.size.x, (int)src_rect.size.y,
			(int)dest_rect.position.x, (int)dest_rect.position.y, (int)dest_rect.size.x, (int)dest_rect.size.y);
}

void GdAlBitmapGfx::masked_blit_from(Ref<GdAlBitmapGfx> source, const Rect2 &src_rect, const Vector2 &dest_pos) {
	ALBMP_CHECK_SRC(source, false);
	ALBMP_SCOPE;
	algfx_masked_blit(source->bmp, bmp, (int)src_rect.position.x, (int)src_rect.position.y,
			(int)dest_pos.x, (int)dest_pos.y, (int)src_rect.size.x, (int)src_rect.size.y);
}

void GdAlBitmapGfx::masked_stretch_blit_from(Ref<GdAlBitmapGfx> source, const Rect2 &src_rect, const Rect2 &dest_rect) {
	ALBMP_CHECK_SRC(source, false);
	ALBMP_SCOPE;
	algfx_masked_stretch_blit(source->bmp, bmp,
			(int)src_rect.position.x, (int)src_rect.position.y, (int)src_rect.size.x, (int)src_rect.size.y,
			(int)dest_rect.position.x, (int)dest_rect.position.y, (int)dest_rect.size.x, (int)dest_rect.size.y);
}

void GdAlBitmapGfx::draw_sprite(Ref<GdAlBitmapGfx> sprite, int x, int y) {
	ALBMP_CHECK_SRC(sprite, true);
	ALBMP_SCOPE;
	algfx_draw_sprite(bmp, sprite->bmp, x, y);
}

void GdAlBitmapGfx::stretch_sprite(Ref<GdAlBitmapGfx> sprite, const Rect2 &dest_rect) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_stretch_sprite(bmp, sprite->bmp, (int)dest_rect.position.x, (int)dest_rect.position.y,
			(int)dest_rect.size.x, (int)dest_rect.size.y);
}

void GdAlBitmapGfx::draw_sprite_h_flip(Ref<GdAlBitmapGfx> sprite, int x, int y) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_draw_sprite_h_flip(bmp, sprite->bmp, x, y);
}

void GdAlBitmapGfx::draw_sprite_v_flip(Ref<GdAlBitmapGfx> sprite, int x, int y) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_draw_sprite_v_flip(bmp, sprite->bmp, x, y);
}

void GdAlBitmapGfx::draw_sprite_vh_flip(Ref<GdAlBitmapGfx> sprite, int x, int y) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_draw_sprite_vh_flip(bmp, sprite->bmp, x, y);
}

void GdAlBitmapGfx::draw_trans_sprite(Ref<GdAlBitmapGfx> sprite, int x, int y) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND(!_check_sprite(sprite));
	// same depth, or a 32-bit sprite with the alpha blender on any truecolor
	ERR_FAIL_COND_MSG(sprite->get_color_depth() != get_color_depth() && sprite->get_color_depth() != 32,
			"Source and destination color depths differ.");
	ALBMP_SCOPE;
	algfx_draw_trans_sprite(bmp, sprite->bmp, x, y);
}

void GdAlBitmapGfx::draw_lit_sprite(Ref<GdAlBitmapGfx> sprite, int x, int y, int level, const Color &tint) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	if (tint.r >= 0) {
		algfx_set_trans_blender(albmp::_c8(tint.r), albmp::_c8(tint.g), albmp::_c8(tint.b), 0);
	}
	algfx_draw_lit_sprite(bmp, sprite->bmp, x, y, CLAMP(level, 0, 255));
}

void GdAlBitmapGfx::draw_alpha_sprite(Ref<GdAlBitmapGfx> sprite, int x, int y) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND(!_check_sprite(sprite));
	ERR_FAIL_COND_MSG(sprite->get_color_depth() != 32, "draw_alpha_sprite needs a 32-bit sprite.");
	ERR_FAIL_COND_MSG(get_color_depth() == 8, "draw_alpha_sprite needs a truecolor target.");
	BITMAP *s = sprite->bmp;

	// The alpha blender writes alpha 0: a keep_alpha target gets "over"
	// composited alpha afterwards.
	const bool fix_alpha = keep_alpha && get_color_depth() == 32;
	const int x0 = MAX(x, bmp->cl), y0 = MAX(y, bmp->ct);
	const int x1 = MIN(x + s->w, bmp->cr), y1 = MIN(y + s->h, bmp->cb);
	Vector<uint8_t> dest_alpha;
	if (fix_alpha && x1 > x0 && y1 > y0) {
		dest_alpha.resize((x1 - x0) * (y1 - y0));
		uint8_t *da = dest_alpha.ptrw();
		for (int py = y0; py < y1; py++) {
			const int *row = (const int *)algfx_bmp_read_line(bmp, py);
			for (int px = x0; px < x1; px++) {
				*da++ = algfx_geta32(row[px]);
			}
		}
	}
	{
		ALBMP_SCOPE;
		algfx_set_alpha_blender();
		algfx_draw_trans_sprite(bmp, s, x, y);
	}
	if (dest_alpha.size()) {
		const uint8_t *da = dest_alpha.ptr();
		const unsigned amask = 0xFFu << algfx__rgb_a_shift_32;
		for (int py = y0; py < y1; py++) {
			unsigned *row = (unsigned *)algfx_bmp_write_line(bmp, py);
			const int *srow = (const int *)algfx_bmp_read_line(s, py - y);
			for (int px = x0; px < x1; px++) {
				int sa = algfx_geta32(srow[px - x]);
				int d = *da++;
				unsigned out = sa + d * (255 - sa) / 255;
				row[px] = (row[px] & ~amask) | (out << algfx__rgb_a_shift_32);
			}
		}
	}
}

Ref<GdAlRleSprite> GdAlBitmapGfx::get_rle_sprite() const {
	ERR_FAIL_COND_V(!bmp, Ref<GdAlRleSprite>());
	RLE_SPRITE *rle = algfx_get_rle_sprite(bmp);
	ERR_FAIL_COND_V(!rle, Ref<GdAlRleSprite>());
	Ref<GdAlRleSprite> result;
	result.instance();
	result->_init_from_rle(rle);
	return result;
}

void GdAlBitmapGfx::draw_rle_sprite(Ref<GdAlRleSprite> sprite, int x, int y) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND(sprite.is_null() || !sprite->_get_rle());
	ERR_FAIL_COND_MSG(sprite->get_color_depth() != get_color_depth(), "Source and destination color depths differ.");
	ALBMP_SCOPE;
	algfx_draw_rle_sprite(bmp, sprite->_get_rle(), x, y);
}

static inline fixed _deg_to_fix(float deg) {
	return algfx_ftofix(deg * 256.0 / 360.0);
}

void GdAlBitmapGfx::rotate_sprite(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, float angle_deg) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_rotate_sprite(bmp, sprite->bmp, (int)pos.x, (int)pos.y, _deg_to_fix(angle_deg));
}

void GdAlBitmapGfx::rotate_scaled_sprite(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, float angle_deg, float scale) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_rotate_scaled_sprite(bmp, sprite->bmp, (int)pos.x, (int)pos.y, _deg_to_fix(angle_deg), algfx_ftofix(scale));
}

void GdAlBitmapGfx::pivot_sprite(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, const Vector2 &pivot, float angle_deg) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_pivot_sprite(bmp, sprite->bmp, (int)pos.x, (int)pos.y, (int)pivot.x, (int)pivot.y, _deg_to_fix(angle_deg));
}

void GdAlBitmapGfx::pivot_sprite_v_flip(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, const Vector2 &pivot, float angle_deg) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_pivot_sprite_v_flip(bmp, sprite->bmp, (int)pos.x, (int)pos.y, (int)pivot.x, (int)pivot.y, _deg_to_fix(angle_deg));
}

void GdAlBitmapGfx::pivot_scaled_sprite(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, const Vector2 &pivot, float angle_deg, float scale) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_pivot_scaled_sprite(bmp, sprite->bmp, (int)pos.x, (int)pos.y, (int)pivot.x, (int)pivot.y,
			_deg_to_fix(angle_deg), algfx_ftofix(scale));
}

void GdAlBitmapGfx::pivot_scaled_sprite_v_flip(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, const Vector2 &pivot, float angle_deg, float scale) {
	ALBMP_CHECK_SRC(sprite, false);
	ALBMP_SCOPE;
	algfx_pivot_scaled_sprite_v_flip(bmp, sprite->bmp, (int)pos.x, (int)pos.y, (int)pivot.x, (int)pivot.y,
			_deg_to_fix(angle_deg), algfx_ftofix(scale));
}

// Drawing state: stored here, applied by GdAlDrawScope around each call.

void GdAlBitmapGfx::set_drawing_mode(int mode, Ref<GdAlBitmapGfx> p_pattern, int x_anchor, int y_anchor) {
	ERR_FAIL_INDEX(mode, MODE_TRANS + 1);
	const bool needs_pattern = mode >= MODE_COPY_PATTERN && mode <= MODE_MASKED_PATTERN;
	ERR_FAIL_COND_MSG(needs_pattern && !_check_sprite(p_pattern), "This drawing mode needs a pattern bitmap.");
	ERR_FAIL_COND_MSG(p_pattern.ptr() == this, "A bitmap cannot be its own pattern.");
	draw_mode = mode;
	pattern = needs_pattern ? p_pattern : Ref<GdAlBitmapGfx>();
	pattern_x = x_anchor;
	pattern_y = y_anchor;
}

int GdAlBitmapGfx::get_drawing_mode() const {
	return draw_mode;
}

void GdAlBitmapGfx::solid_mode() {
	set_drawing_mode(MODE_SOLID);
}

void GdAlBitmapGfx::set_xor_mode(bool enabled) {
	set_drawing_mode(enabled ? MODE_XOR : MODE_SOLID);
}

void GdAlBitmapGfx::set_blender(int mode, int r, int g, int b, int a) {
	ERR_FAIL_INDEX(mode, BLEND_MAX);
	blend_mode = mode;
	blend_r = CLAMP(r, 0, 255);
	blend_g = CLAMP(g, 0, 255);
	blend_b = CLAMP(b, 0, 255);
	blend_a = CLAMP(a, 0, 255);
}

int GdAlBitmapGfx::get_blender() const {
	return blend_mode;
}

void GdAlBitmapGfx::set_trans_blender(int r, int g, int b, int a) {
	set_blender(BLEND_TRANS, r, g, b, a);
}

void GdAlBitmapGfx::set_add_blender(int r, int g, int b, int a) {
	set_blender(BLEND_ADD, r, g, b, a);
}

void GdAlBitmapGfx::set_alpha_blender() {
	set_blender(BLEND_ALPHA);
}

void GdAlBitmapGfx::set_clip_rect(int x1, int y1, int x2, int y2) {
	ERR_FAIL_COND(!bmp);
	algfx_set_clip_rect(bmp, x1, y1, x2, y2);
}

Rect2 GdAlBitmapGfx::get_clip_rect() const {
	ERR_FAIL_COND_V(!bmp, Rect2());
	int x1, y1, x2, y2;
	algfx_get_clip_rect(bmp, &x1, &y1, &x2, &y2);
	// Allegro's corners are inclusive
	return Rect2((real_t)x1, (real_t)y1, (real_t)(x2 - x1 + 1), (real_t)(y2 - y1 + 1));
}

Ref<GdAlBitmapGfx> GdAlBitmapGfx::create_sub_bitmap(int x, int y, int w, int h) {
	ERR_FAIL_COND_V(!bmp, Ref<GdAlBitmapGfx>());
	ERR_FAIL_COND_V_MSG(x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > bmp->w || y + h > bmp->h,
			Ref<GdAlBitmapGfx>(), "Sub-bitmap outside the parent bitmap.");
	BITMAP *sub = algfx_create_sub_bitmap(bmp, x, y, w, h);
	ERR_FAIL_COND_V(!sub, Ref<GdAlBitmapGfx>());

	Ref<GdAlBitmapGfx> result = albmp::wrap(sub, keep_alpha);
	result->parent = Ref<GdAlBitmapGfx>(this);
	return result;
}

Ref<Image> GdAlBitmapGfx::get_image() const {
	ERR_FAIL_COND_V(!bmp, Ref<Image>());
	const int w = bmp->w, h = bmp->h;
	PoolByteArray data;
	data.resize(w * h * 4);
	{
		PoolByteArray::Write wd = data.write();
		albmp::export_rgba8(bmp, wd.ptr(), 0, h, keep_alpha);
	}
	Ref<Image> img;
	img.instance();
	img->create(w, h, false, Image::FORMAT_RGBA8, data);
	return img;
}

// 3D

static inline void _v3d(V3D_f &v, const Vector3 &p, float u, float tv, int c) {
	v.x = p.x;
	v.y = p.y;
	v.z = p.z;
	v.u = u;
	v.v = tv;
	v.c = c;
}

void GdAlBitmapGfx::triangle3d_flat(const Vector3 &v1, const Vector3 &v2, const Vector3 &v3, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ALBMP_SCOPE;
	int c = _color_from_godot(color);
	V3D_f a, b, d;
	_v3d(a, v1, 0, 0, c);
	_v3d(b, v2, 0, 0, c);
	_v3d(d, v3, 0, 0, c);
	algfx_triangle3d_f(bmp, _ztype(POLYTYPE_FLAT), nullptr, &a, &b, &d);
}

void GdAlBitmapGfx::triangle3d_gouraud(const PoolVector3Array &vertices, const PoolColorArray &colors) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND(vertices.size() != 3);
	ERR_FAIL_COND(colors.size() != 3);
	ALBMP_SCOPE;
	PoolVector3Array::Read vr = vertices.read();
	PoolColorArray::Read cr = colors.read();
	V3D_f a, b, d;
	_v3d(a, vr[0], 0, 0, _color_from_godot(cr[0]));
	_v3d(b, vr[1], 0, 0, _color_from_godot(cr[1]));
	_v3d(d, vr[2], 0, 0, _color_from_godot(cr[2]));
	algfx_triangle3d_f(bmp, _ztype(POLYTYPE_GCOL), nullptr, &a, &b, &d);
}

void GdAlBitmapGfx::triangle3d(int polytype, const PoolVector3Array &vertices, const PoolColorArray &colors,
		Ref<GdAlBitmapGfx> texture, const PoolVector2Array &uvs) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_INDEX(polytype, POLYTYPE_MAX);
	ERR_FAIL_COND(vertices.size() != 3);
	ERR_FAIL_COND(colors.size() != 3);
	ERR_FAIL_COND_MSG(uvs.size() != 0 && uvs.size() != 3, "uvs needs one texel coordinate per vertex.");

	BITMAP *tex = nullptr;
	if (polytype >= POLY_ATEX) {
		ERR_FAIL_COND_MSG(!_check_sprite(texture), "Textured polygon types need a texture.");
		ERR_FAIL_COND_MSG(texture->get_color_depth() != get_color_depth(), "Texture and target color depths differ.");
		tex = texture->bmp;
	}
	const bool lit = polytype == POLY_ATEX_LIT || polytype == POLY_PTEX_LIT || polytype == POLY_ATEX_MASK_LIT ||
			polytype == POLY_PTEX_MASK_LIT;

	ALBMP_SCOPE;
	PoolVector3Array::Read vr = vertices.read();
	PoolColorArray::Read cr = colors.read();
	V3D_f v[3];
	for (int i = 0; i < 3; i++) {
		const Color &col = cr[i];
		int c;
		if (polytype == POLY_GRGB) {
			c = (albmp::_c8(col.r) << 16) | (albmp::_c8(col.g) << 8) | albmp::_c8(col.b); // 0xRRGGBB
		} else if (lit) {
			c = albmp::_c8(col.get_v()); // light level
		} else {
			c = _color_from_godot(col);
		}
		Vector2 uv = uvs.size() ? uvs[i] : Vector2();
		_v3d(v[i], vr[i], uv.x, uv.y, c);
	}
	algfx_triangle3d_f(bmp, _ztype(polytype), tex, &v[0], &v[1], &v[2]);
}

void GdAlBitmapGfx::quad3d_flat(const PoolVector3Array &vertices, const Color &color) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND(vertices.size() != 4);
	ALBMP_SCOPE;
	int c = _color_from_godot(color);
	PoolVector3Array::Read vr = vertices.read();
	V3D_f v[4];
	for (int i = 0; i < 4; i++) {
		_v3d(v[i], vr[i], 0, 0, c);
	}
	algfx_quad3d_f(bmp, _ztype(POLYTYPE_FLAT), nullptr, &v[0], &v[1], &v[2], &v[3]);
}

void GdAlBitmapGfx::quad3d_gouraud(const PoolVector3Array &vertices, const PoolColorArray &colors) {
	ERR_FAIL_COND(!bmp);
	ERR_FAIL_COND(vertices.size() != 4);
	ERR_FAIL_COND(colors.size() != 4);
	ALBMP_SCOPE;
	PoolVector3Array::Read vr = vertices.read();
	PoolColorArray::Read cr = colors.read();
	V3D_f v[4];
	for (int i = 0; i < 4; i++) {
		_v3d(v[i], vr[i], 0, 0, _color_from_godot(cr[i]));
	}
	algfx_quad3d_f(bmp, _ztype(POLYTYPE_GCOL), nullptr, &v[0], &v[1], &v[2], &v[3]);
}

// Z-buffer: owned by this bitmap, used by its 3D calls while enabled. The
// library's global _zbuffer is only set inside GdAlDrawScope.

void GdAlBitmapGfx::create_zbuffer() {
	ERR_FAIL_COND(!bmp);
	destroy_zbuffer();
	zbuf = algfx_create_zbuffer(bmp);
	ERR_FAIL_COND_MSG(!zbuf, "Failed to create Z-buffer");
	algfx_clear_zbuffer(zbuf, 0);
	zbuf_enabled = true;
}

void GdAlBitmapGfx::clear_zbuffer(float z) {
	ERR_FAIL_COND(!zbuf);
	algfx_clear_zbuffer(zbuf, z);
}

void GdAlBitmapGfx::enable_zbuffer() {
	ERR_FAIL_COND(!zbuf);
	zbuf_enabled = true;
}

void GdAlBitmapGfx::disable_zbuffer() {
	zbuf_enabled = false;
}

bool GdAlBitmapGfx::has_zbuffer() const {
	return zbuf != nullptr;
}

bool GdAlBitmapGfx::is_zbuffer_enabled() const {
	return zbuf && zbuf_enabled;
}

void GdAlBitmapGfx::destroy_zbuffer() {
	if (zbuf) {
		if (algfx__zbuffer == zbuf) {
			algfx__zbuffer = nullptr;
		}
		algfx_destroy_zbuffer(zbuf);
		zbuf = nullptr;
	}
	zbuf_enabled = false;
}

// Internal

void GdAlBitmapGfx::_init_from_bitmap(BITMAP *p_bmp, bool p_owns) {
	destroy_zbuffer();
	if (bmp && owns_bitmap) {
		algfx_destroy_bitmap(bmp);
	}
	bmp = p_bmp;
	owns_bitmap = p_owns;
	keep_alpha = false;
	parent.unref();
}

GdAlBitmapGfx::GdAlBitmapGfx() :
		bmp(nullptr),
		owns_bitmap(false),
		zbuf(nullptr),
		zbuf_enabled(false),
		keep_alpha(false),
		draw_mode(MODE_SOLID),
		pattern_x(0),
		pattern_y(0),
		blend_mode(BLEND_TRANS),
		blend_r(0),
		blend_g(0),
		blend_b(0),
		blend_a(128) {}

GdAlBitmapGfx::~GdAlBitmapGfx() {
	destroy_zbuffer();
	if (bmp && owns_bitmap) {
		algfx_destroy_bitmap(bmp); // a sub-bitmap: only its header; parent is still held
	}
	bmp = nullptr;
}

void GdAlBitmapGfx::_bind_methods() {
	// Info
	ClassDB::bind_method(D_METHOD("get_width"), &GdAlBitmapGfx::get_width);
	ClassDB::bind_method(D_METHOD("get_height"), &GdAlBitmapGfx::get_height);
	ClassDB::bind_method(D_METHOD("get_color_depth"), &GdAlBitmapGfx::get_color_depth);
	ClassDB::bind_method(D_METHOD("is_valid"), &GdAlBitmapGfx::is_valid);
	ClassDB::bind_method(D_METHOD("is_sub_bitmap"), &GdAlBitmapGfx::is_sub_bitmap);
	ClassDB::bind_method(D_METHOD("set_keep_alpha", "keep"), &GdAlBitmapGfx::set_keep_alpha);
	ClassDB::bind_method(D_METHOD("is_keep_alpha"), &GdAlBitmapGfx::is_keep_alpha);

	ClassDB::bind_method(D_METHOD("clear", "color"), &GdAlBitmapGfx::clear);
	ClassDB::bind_method(D_METHOD("putpixel", "x", "y", "color"), &GdAlBitmapGfx::putpixel);
	ClassDB::bind_method(D_METHOD("getpixel", "x", "y"), &GdAlBitmapGfx::getpixel);

	ClassDB::bind_method(D_METHOD("hline", "x1", "y", "x2", "color"), &GdAlBitmapGfx::hline);
	ClassDB::bind_method(D_METHOD("vline", "x", "y1", "y2", "color"), &GdAlBitmapGfx::vline);
	ClassDB::bind_method(D_METHOD("line", "x1", "y1", "x2", "y2", "color"), &GdAlBitmapGfx::line);
	ClassDB::bind_method(D_METHOD("rect", "x1", "y1", "x2", "y2", "color"), &GdAlBitmapGfx::rect);
	ClassDB::bind_method(D_METHOD("rectfill", "x1", "y1", "x2", "y2", "color"), &GdAlBitmapGfx::rectfill);
	ClassDB::bind_method(D_METHOD("circle", "x", "y", "radius", "color"), &GdAlBitmapGfx::circle);
	ClassDB::bind_method(D_METHOD("circlefill", "x", "y", "radius", "color"), &GdAlBitmapGfx::circlefill);
	ClassDB::bind_method(D_METHOD("ellipse", "x", "y", "rx", "ry", "color"), &GdAlBitmapGfx::ellipse);
	ClassDB::bind_method(D_METHOD("ellipsefill", "x", "y", "rx", "ry", "color"), &GdAlBitmapGfx::ellipsefill);
	ClassDB::bind_method(D_METHOD("arc", "center", "ang1_deg", "ang2_deg", "radius", "color"), &GdAlBitmapGfx::arc);
	ClassDB::bind_method(D_METHOD("triangle", "v1", "v2", "v3", "color"), &GdAlBitmapGfx::triangle);
	ClassDB::bind_method(D_METHOD("polygon", "vertices", "color"), &GdAlBitmapGfx::polygon);
	ClassDB::bind_method(D_METHOD("floodfill", "x", "y", "color"), &GdAlBitmapGfx::floodfill);
	ClassDB::bind_method(D_METHOD("spline", "points", "color"), &GdAlBitmapGfx::spline);
	ClassDB::bind_method(D_METHOD("bezigon", "nodes", "color", "curviness", "quality"), &GdAlBitmapGfx::bezigon, DEFVAL(0.25), DEFVAL(16));
	ClassDB::bind_method(D_METHOD("bezigon_outline", "nodes", "color", "curviness", "quality"), &GdAlBitmapGfx::bezigon_outline, DEFVAL(0.25), DEFVAL(16));

	ClassDB::bind_method(D_METHOD("set_font", "font"), &GdAlBitmapGfx::set_font);
	ClassDB::bind_method(D_METHOD("get_font"), &GdAlBitmapGfx::get_font);
	ClassDB::bind_method(D_METHOD("text", "str", "x", "y", "fg", "bg"), &GdAlBitmapGfx::text, DEFVAL(Color(-1, -1, -1, -1)));
	ClassDB::bind_method(D_METHOD("text_centered", "str", "x", "y", "fg", "bg"), &GdAlBitmapGfx::text_centered, DEFVAL(Color(-1, -1, -1, -1)));
	ClassDB::bind_method(D_METHOD("text_right", "str", "x", "y", "fg", "bg"), &GdAlBitmapGfx::text_right, DEFVAL(Color(-1, -1, -1, -1)));
	ClassDB::bind_method(D_METHOD("get_text_length", "str"), &GdAlBitmapGfx::get_text_length);
	ClassDB::bind_method(D_METHOD("get_text_height"), &GdAlBitmapGfx::get_text_height);

	ClassDB::bind_method(D_METHOD("blit_from", "source", "src_rect", "dest_pos"), &GdAlBitmapGfx::blit_from);
	ClassDB::bind_method(D_METHOD("stretch_blit_from", "source", "src_rect", "dest_rect"), &GdAlBitmapGfx::stretch_blit_from);
	ClassDB::bind_method(D_METHOD("masked_blit_from", "source", "src_rect", "dest_pos"), &GdAlBitmapGfx::masked_blit_from);
	ClassDB::bind_method(D_METHOD("masked_stretch_blit_from", "source", "src_rect", "dest_rect"), &GdAlBitmapGfx::masked_stretch_blit_from);

	ClassDB::bind_method(D_METHOD("draw_sprite", "sprite", "x", "y"), &GdAlBitmapGfx::draw_sprite);
	ClassDB::bind_method(D_METHOD("stretch_sprite", "sprite", "dest_rect"), &GdAlBitmapGfx::stretch_sprite);
	ClassDB::bind_method(D_METHOD("draw_sprite_h_flip", "sprite", "x", "y"), &GdAlBitmapGfx::draw_sprite_h_flip);
	ClassDB::bind_method(D_METHOD("draw_sprite_v_flip", "sprite", "x", "y"), &GdAlBitmapGfx::draw_sprite_v_flip);
	ClassDB::bind_method(D_METHOD("draw_sprite_vh_flip", "sprite", "x", "y"), &GdAlBitmapGfx::draw_sprite_vh_flip);
	ClassDB::bind_method(D_METHOD("draw_trans_sprite", "sprite", "x", "y"), &GdAlBitmapGfx::draw_trans_sprite);
	ClassDB::bind_method(D_METHOD("draw_lit_sprite", "sprite", "x", "y", "level", "tint"), &GdAlBitmapGfx::draw_lit_sprite, DEFVAL(Color(-1, -1, -1, -1)));
	ClassDB::bind_method(D_METHOD("draw_alpha_sprite", "sprite", "x", "y"), &GdAlBitmapGfx::draw_alpha_sprite);
	ClassDB::bind_method(D_METHOD("get_rle_sprite"), &GdAlBitmapGfx::get_rle_sprite);
	ClassDB::bind_method(D_METHOD("draw_rle_sprite", "sprite", "x", "y"), &GdAlBitmapGfx::draw_rle_sprite);

	ClassDB::bind_method(D_METHOD("rotate_sprite", "sprite", "pos", "angle_deg"), &GdAlBitmapGfx::rotate_sprite);
	ClassDB::bind_method(D_METHOD("rotate_scaled_sprite", "sprite", "pos", "angle_deg", "scale"), &GdAlBitmapGfx::rotate_scaled_sprite);
	ClassDB::bind_method(D_METHOD("pivot_sprite", "sprite", "pos", "pivot", "angle_deg"), &GdAlBitmapGfx::pivot_sprite);
	ClassDB::bind_method(D_METHOD("pivot_sprite_v_flip", "sprite", "pos", "pivot", "angle_deg"), &GdAlBitmapGfx::pivot_sprite_v_flip);
	ClassDB::bind_method(D_METHOD("pivot_scaled_sprite", "sprite", "pos", "pivot", "angle_deg", "scale"), &GdAlBitmapGfx::pivot_scaled_sprite);
	ClassDB::bind_method(D_METHOD("pivot_scaled_sprite_v_flip", "sprite", "pos", "pivot", "angle_deg", "scale"), &GdAlBitmapGfx::pivot_scaled_sprite_v_flip);

	ClassDB::bind_method(D_METHOD("set_drawing_mode", "mode", "pattern", "x_anchor", "y_anchor"), &GdAlBitmapGfx::set_drawing_mode, DEFVAL(Ref<GdAlBitmapGfx>()), DEFVAL(0), DEFVAL(0));
	ClassDB::bind_method(D_METHOD("get_drawing_mode"), &GdAlBitmapGfx::get_drawing_mode);
	ClassDB::bind_method(D_METHOD("solid_mode"), &GdAlBitmapGfx::solid_mode);
	ClassDB::bind_method(D_METHOD("set_xor_mode", "enabled"), &GdAlBitmapGfx::set_xor_mode);
	ClassDB::bind_method(D_METHOD("set_blender", "mode", "r", "g", "b", "a"), &GdAlBitmapGfx::set_blender, DEFVAL(0), DEFVAL(0), DEFVAL(0), DEFVAL(255));
	ClassDB::bind_method(D_METHOD("get_blender"), &GdAlBitmapGfx::get_blender);
	ClassDB::bind_method(D_METHOD("set_trans_blender", "r", "g", "b", "a"), &GdAlBitmapGfx::set_trans_blender);
	ClassDB::bind_method(D_METHOD("set_add_blender", "r", "g", "b", "a"), &GdAlBitmapGfx::set_add_blender);
	ClassDB::bind_method(D_METHOD("set_alpha_blender"), &GdAlBitmapGfx::set_alpha_blender);

	BIND_ENUM_CONSTANT(MODE_SOLID);
	BIND_ENUM_CONSTANT(MODE_XOR);
	BIND_ENUM_CONSTANT(MODE_COPY_PATTERN);
	BIND_ENUM_CONSTANT(MODE_SOLID_PATTERN);
	BIND_ENUM_CONSTANT(MODE_MASKED_PATTERN);
	BIND_ENUM_CONSTANT(MODE_TRANS);

	BIND_ENUM_CONSTANT(BLEND_TRANS);
	BIND_ENUM_CONSTANT(BLEND_ALPHA);
	BIND_ENUM_CONSTANT(BLEND_WRITE_ALPHA);
	BIND_ENUM_CONSTANT(BLEND_ADD);
	BIND_ENUM_CONSTANT(BLEND_BURN);
	BIND_ENUM_CONSTANT(BLEND_COLOR);
	BIND_ENUM_CONSTANT(BLEND_DIFFERENCE);
	BIND_ENUM_CONSTANT(BLEND_DISSOLVE);
	BIND_ENUM_CONSTANT(BLEND_DODGE);
	BIND_ENUM_CONSTANT(BLEND_HUE);
	BIND_ENUM_CONSTANT(BLEND_INVERT);
	BIND_ENUM_CONSTANT(BLEND_LUMINANCE);
	BIND_ENUM_CONSTANT(BLEND_MULTIPLY);
	BIND_ENUM_CONSTANT(BLEND_SATURATION);
	BIND_ENUM_CONSTANT(BLEND_SCREEN);

	ClassDB::bind_method(D_METHOD("set_clip_rect", "x1", "y1", "x2", "y2"), &GdAlBitmapGfx::set_clip_rect);
	ClassDB::bind_method(D_METHOD("get_clip_rect"), &GdAlBitmapGfx::get_clip_rect);
	ClassDB::bind_method(D_METHOD("create_sub_bitmap", "x", "y", "w", "h"), &GdAlBitmapGfx::create_sub_bitmap);
	ClassDB::bind_method(D_METHOD("get_image"), &GdAlBitmapGfx::get_image);

	ClassDB::bind_method(D_METHOD("triangle3d_flat", "v1", "v2", "v3", "color"), &GdAlBitmapGfx::triangle3d_flat);
	ClassDB::bind_method(D_METHOD("triangle3d_gouraud", "vertices", "colors"), &GdAlBitmapGfx::triangle3d_gouraud);
	ClassDB::bind_method(D_METHOD("triangle3d", "polytype", "vertices", "colors", "texture", "uvs"), &GdAlBitmapGfx::triangle3d, DEFVAL(Ref<GdAlBitmapGfx>()), DEFVAL(PoolVector2Array()));
	ClassDB::bind_method(D_METHOD("quad3d_flat", "vertices", "color"), &GdAlBitmapGfx::quad3d_flat);
	ClassDB::bind_method(D_METHOD("quad3d_gouraud", "vertices", "colors"), &GdAlBitmapGfx::quad3d_gouraud);

	BIND_ENUM_CONSTANT(POLY_FLAT);
	BIND_ENUM_CONSTANT(POLY_GCOL);
	BIND_ENUM_CONSTANT(POLY_GRGB);
	BIND_ENUM_CONSTANT(POLY_ATEX);
	BIND_ENUM_CONSTANT(POLY_PTEX);
	BIND_ENUM_CONSTANT(POLY_ATEX_MASK);
	BIND_ENUM_CONSTANT(POLY_PTEX_MASK);
	BIND_ENUM_CONSTANT(POLY_ATEX_LIT);
	BIND_ENUM_CONSTANT(POLY_PTEX_LIT);
	BIND_ENUM_CONSTANT(POLY_ATEX_MASK_LIT);
	BIND_ENUM_CONSTANT(POLY_PTEX_MASK_LIT);
	BIND_ENUM_CONSTANT(POLY_ATEX_TRANS);
	BIND_ENUM_CONSTANT(POLY_PTEX_TRANS);
	BIND_ENUM_CONSTANT(POLY_ATEX_MASK_TRANS);
	BIND_ENUM_CONSTANT(POLY_PTEX_MASK_TRANS);

	ClassDB::bind_method(D_METHOD("create_zbuffer"), &GdAlBitmapGfx::create_zbuffer);
	ClassDB::bind_method(D_METHOD("clear_zbuffer", "z"), &GdAlBitmapGfx::clear_zbuffer, DEFVAL(0.0f));
	ClassDB::bind_method(D_METHOD("enable_zbuffer"), &GdAlBitmapGfx::enable_zbuffer);
	ClassDB::bind_method(D_METHOD("disable_zbuffer"), &GdAlBitmapGfx::disable_zbuffer);
	ClassDB::bind_method(D_METHOD("has_zbuffer"), &GdAlBitmapGfx::has_zbuffer);
	ClassDB::bind_method(D_METHOD("is_zbuffer_enabled"), &GdAlBitmapGfx::is_zbuffer_enabled);
	ClassDB::bind_method(D_METHOD("destroy_zbuffer"), &GdAlBitmapGfx::destroy_zbuffer);

	ClassDB::bind_method(D_METHOD("render_demo"), &GdAlBitmapGfx::render_demo);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "width"), "", "get_width");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "height"), "", "get_height");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "color_depth"), "", "get_color_depth");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "keep_alpha"), "set_keep_alpha", "is_keep_alpha");
}
