/**************************************************************************/
/*  albmp_singleton.cpp                                                   */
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

// AlBitmapGfx: the singleton (factory, TGA, Image and font conversion, the
// 8-bit palette).

#include "core/os/file_access.h"

#include "albmp_internal.h"

#include "al_gfx/al_gui_host.h" // algui_version

#ifdef DOCTEST
void albmp_link_tests(); // albmp_tests.cpp
#endif

AlBitmapGfx *AlBitmapGfx::singleton = nullptr;

static bool _valid_depth(int d) {
	return d == 8 || d == 15 || d == 16 || d == 24 || d == 32;
}

Ref<GdAlBitmapGfx> AlBitmapGfx::create_bitmap(int width, int height) {
	return create_bitmap_ex(default_depth, width, height);
}

Ref<GdAlBitmapGfx> AlBitmapGfx::create_bitmap_ex(int color_depth, int width, int height) {
	ERR_FAIL_COND_V(width <= 0 || height <= 0, Ref<GdAlBitmapGfx>());
	ERR_FAIL_COND_V_MSG(!_valid_depth(color_depth), Ref<GdAlBitmapGfx>(), "Color depth must be 8, 15, 16, 24 or 32.");
	BITMAP *b = algfx_create_bitmap_ex(color_depth, width, height);
	ERR_FAIL_COND_V(!b, Ref<GdAlBitmapGfx>());
	return albmp::wrap(b, false);
}

void AlBitmapGfx::set_color_depth(int depth) {
	ERR_FAIL_COND_MSG(!_valid_depth(depth), "Color depth must be 8, 15, 16, 24 or 32.");
	default_depth = depth;
}

int AlBitmapGfx::get_color_depth() const {
	return default_depth;
}

// TGA: the library has no file I/O. Bytes come from / go to FileAccess (so
// res:// and user:// work) through memory AL_FILEs.

Ref<GdAlBitmapGfx> AlBitmapGfx::load_tga_from_buffer(const PoolByteArray &data) {
	ERR_FAIL_COND_V(data.size() == 0, Ref<GdAlBitmapGfx>());
	PoolByteArray::Read r = data.read();
	bool has_alpha = false;
	BITMAP *b = albmp::load_tga_memory(r.ptr(), data.size(), &has_alpha);
	ERR_FAIL_COND_V_MSG(!b, Ref<GdAlBitmapGfx>(), "Not a valid TGA image.");
	return albmp::wrap(b, has_alpha);
}

PoolByteArray AlBitmapGfx::save_tga_to_buffer(Ref<GdAlBitmapGfx> bmp) {
	PoolByteArray out;
	ERR_FAIL_COND_V(bmp.is_null() || !bmp->_get_bitmap(), out);
	BITMAP *src = bmp->_get_bitmap();
	// alpha 0 is not transparency without keep_alpha: write 24-bit
	BITMAP *tmp = nullptr;
	if (algfx_bitmap_color_depth(src) == 32 && !bmp->is_keep_alpha()) {
		tmp = algfx_create_bitmap_ex(24, src->w, src->h);
		ERR_FAIL_COND_V(!tmp, out);
		algfx_blit(src, tmp, 0, 0, 0, 0, src->w, src->h);
		src = tmp;
	}
	struct AL_FILE *f = algfx_al_io_open_buffer();
	if (f) {
		if (algfx_save_tga_pf(f, src, nullptr) == 0) {
			long size = 0;
			const void *bytes = algfx_al_io_buffer_data(f, &size);
			if (bytes && size > 0) {
				out.resize(size);
				memcpy(out.write().ptr(), bytes, size);
			}
		}
		algfx_al_io_fclose(f);
	}
	if (tmp) {
		algfx_destroy_bitmap(tmp);
	}
	ERR_FAIL_COND_V_MSG(out.size() == 0, out, "Failed to encode TGA.");
	return out;
}

Ref<GdAlBitmapGfx> AlBitmapGfx::load_tga(const String &path) {
	Error err = OK;
	Vector<uint8_t> bytes = FileAccess::get_file_as_array(path, &err);
	ERR_FAIL_COND_V_MSG(err != OK || bytes.size() == 0, Ref<GdAlBitmapGfx>(), "Cannot read TGA: " + path);
	bool has_alpha = false;
	BITMAP *b = albmp::load_tga_memory(bytes.ptr(), bytes.size(), &has_alpha);
	ERR_FAIL_COND_V_MSG(!b, Ref<GdAlBitmapGfx>(), "Failed to load TGA: " + path);
	return albmp::wrap(b, has_alpha);
}

Error AlBitmapGfx::save_tga(const String &path, Ref<GdAlBitmapGfx> bmp) {
	ERR_FAIL_COND_V(bmp.is_null() || !bmp->_get_bitmap(), ERR_INVALID_PARAMETER);
	PoolByteArray data = save_tga_to_buffer(bmp);
	ERR_FAIL_COND_V(data.size() == 0, FAILED);
	Error err = OK;
	FileAccess *fa = FileAccess::open(path, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(!fa, err != OK ? err : ERR_CANT_OPEN, "Cannot write TGA: " + path);
	fa->store_buffer(data.read().ptr(), data.size());
	bool failed = fa->get_error() != OK;
	fa->close();
	memdelete(fa);
	return failed ? ERR_FILE_CANT_WRITE : OK;
}

Ref<GdAlBitmapGfx> AlBitmapGfx::from_image(Ref<Image> image, int color_depth) {
	ERR_FAIL_COND_V(image.is_null() || image->empty(), Ref<GdAlBitmapGfx>());
	ERR_FAIL_COND_V_MSG(color_depth != 0 && !_valid_depth(color_depth), Ref<GdAlBitmapGfx>(), "Color depth must be 0, 8, 15, 16, 24 or 32.");
	const int w = image->get_width();
	const int h = image->get_height();

	Ref<Image> src = image;
	if (src->is_compressed()) {
		src = src->duplicate();
		ERR_FAIL_COND_V(src->decompress() != OK, Ref<GdAlBitmapGfx>());
	}
	if (src->get_format() != Image::FORMAT_RGBA8) {
		if (src == image) {
			src = src->duplicate();
		}
		src->convert(Image::FORMAT_RGBA8);
	}

	BITMAP *b = algfx_create_bitmap_ex(32, w, h);
	ERR_FAIL_COND_V(!b, Ref<GdAlBitmapGfx>());

	PoolByteArray data = src->get_data();
	PoolByteArray::Read rd = data.read();
	const bool rgba_layout = algfx__rgb_r_shift_32 == 0 && algfx__rgb_g_shift_32 == 8 &&
			algfx__rgb_b_shift_32 == 16 && algfx__rgb_a_shift_32 == 24;
	for (int y = 0; y < h; y++) {
		const uint8_t *s = &rd[y * w * 4];
		uint8_t *row = (uint8_t *)algfx_bmp_write_line(b, y);
		if (rgba_layout) {
			memcpy(row, s, (size_t)w * 4);
		} else {
			for (int x = 0; x < w; x++, s += 4) {
				((int *)row)[x] = algfx_makeacol32(s[0], s[1], s[2], s[3]);
			}
		}
	}

	if (color_depth == 0 || color_depth == 32) {
		return albmp::wrap(b, color_depth == 0);
	}
	// another depth: blit converts (8-bit: nearest colour of the palette)
	AL_GFX_STATE st;
	algfx_al_gfx_state_save(&st);
	algfx_set_color_depth(color_depth);
	BITMAP *conv = algfx_create_bitmap_ex(color_depth, w, h);
	if (conv) {
		algfx_blit(b, conv, 0, 0, 0, 0, w, h);
	}
	algfx_al_gfx_state_restore(&st);
	algfx_destroy_bitmap(b);
	ERR_FAIL_COND_V(!conv, Ref<GdAlBitmapGfx>());
	return albmp::wrap(conv, false);
}

Ref<GdAlFont> AlBitmapGfx::load_bitmap_font(const String &path) {
	Ref<Image> img;
	img.instance();
	Error err = img->load(path);
	ERR_FAIL_COND_V_MSG(err != OK, Ref<GdAlFont>(), "Failed to load font image: " + path);
	Ref<GdAlBitmapGfx> bmp_wrapper = from_image(img);
	ERR_FAIL_COND_V(bmp_wrapper.is_null(), Ref<GdAlFont>());
	return font_from_bitmap(bmp_wrapper);
}

Ref<GdAlFont> AlBitmapGfx::font_from_bitmap(Ref<GdAlBitmapGfx> bitmap) {
	ERR_FAIL_COND_V(bitmap.is_null() || !bitmap->_get_bitmap(), Ref<GdAlFont>());
	FONT *f = algfx_grab_font_from_bitmap(bitmap->_get_bitmap());
	ERR_FAIL_COND_V_MSG(!f, Ref<GdAlFont>(), "Failed to extract font from bitmap");
	Ref<GdAlFont> result;
	result.instance();
	result->_init_from_font(f);
	return result;
}

// Palette: Allegro's entries are 6-bit (0..63).

static PoolColorArray _palette_to_colors(const RGB *pal) {
	PoolColorArray out;
	out.resize(PAL_SIZE);
	PoolColorArray::Write w = out.write();
	for (int i = 0; i < PAL_SIZE; i++) {
		w[i] = Color(pal[i].r / 63.0f, pal[i].g / 63.0f, pal[i].b / 63.0f, 1.0f);
	}
	return out;
}

static inline unsigned char _c6(float v) {
	return (unsigned char)CLAMP((int)Math::round(v * 63.0f), 0, 63);
}

void AlBitmapGfx::set_palette(const PoolColorArray &colors) {
	ERR_FAIL_COND_MSG(colors.size() > PAL_SIZE, "A palette has at most 256 colors.");
	PALETTE pal;
	memset(pal, 0, sizeof(pal));
	PoolColorArray::Read r = colors.read();
	for (int i = 0; i < colors.size(); i++) {
		pal[i].r = _c6(r[i].r);
		pal[i].g = _c6(r[i].g);
		pal[i].b = _c6(r[i].b);
	}
	algfx_set_palette(pal);
}

PoolColorArray AlBitmapGfx::get_palette() const {
	PALETTE pal;
	algfx_get_palette(pal);
	return _palette_to_colors(pal);
}

PoolColorArray AlBitmapGfx::generate_332_palette() {
	PALETTE pal;
	algfx_generate_332_palette(pal);
	algfx_set_palette(pal);
	return _palette_to_colors(pal);
}

PoolColorArray AlBitmapGfx::generate_optimized_palette(Ref<GdAlBitmapGfx> bitmap) {
	ERR_FAIL_COND_V(bitmap.is_null() || !bitmap->_get_bitmap(), PoolColorArray());
	ERR_FAIL_COND_V_MSG(bitmap->get_color_depth() == 8, PoolColorArray(), "The source must be a truecolor bitmap.");
	PALETTE pal;
	signed char rsvd[PAL_SIZE];
	memset(rsvd, 0, sizeof(rsvd));
	int n = algfx_generate_optimized_palette(bitmap->_get_bitmap(), pal, rsvd);
	ERR_FAIL_COND_V(n <= 0, PoolColorArray());
	return _palette_to_colors(pal);
}

AlBitmapGfx::AlBitmapGfx() :
		default_depth(32) {
	ERR_FAIL_COND_MSG(singleton, "AlBitmapGfx singleton already exists.");
	singleton = this;
	algfx_install_error(nullptr);
	algfx_set_color_depth(32);
	algfx_set_palette(algfx_desktop_palette);
#ifdef DOCTEST
	albmp_link_tests();
#endif
}

AlBitmapGfx::~AlBitmapGfx() {
	if (singleton == this) {
		singleton = nullptr;
	}
}

PoolVector2Array AlBitmapGfx::calc_bezigon(const PoolVector2Array &nodes, const Variant &curviness, int quality) {
	PoolVector2Array result;
	Vector<int> pts;
	Vector<float> curv;
	if (!albmp::bezigon_args(nodes, curviness, pts, curv)) {
		return result;
	}
	int q = CLAMP(quality, 1, 256);
	Vector<int> out;
	out.resize(nodes.size() * q * 2);
	int count = algfx_calc_bezigon(nodes.size(), pts.ptr(), curv.ptr(), q, out.ptrw());
	result.resize(count);
	PoolVector2Array::Write w = result.write();
	for (int i = 0; i < count; i++) {
		w[i] = Vector2(out[i * 2], out[i * 2 + 1]);
	}
	return result;
}

String AlBitmapGfx::get_version() const {
	return ALGFX_VERSION_STR;
}

Dictionary AlBitmapGfx::get_version_info() const {
	Dictionary d;
	d["version"] = ALGFX_VERSION_STR;
	d["major"] = ALGFX_VERSION_MAJOR;
	d["minor"] = ALGFX_VERSION_MINOR;
	d["patch"] = ALGFX_VERSION_PATCH;
	d["number"] = ALGFX_VERSION;
	d["allegro"] = ALLEGRO_VERSION_STR;
	d["gui"] = String(algui_version());
	return d;
}

void AlBitmapGfx::_bind_methods() {
	ClassDB::bind_method(D_METHOD("create_bitmap", "width", "height"), &AlBitmapGfx::create_bitmap);
	ClassDB::bind_method(D_METHOD("create_bitmap_ex", "color_depth", "width", "height"), &AlBitmapGfx::create_bitmap_ex);
	ClassDB::bind_method(D_METHOD("set_color_depth", "depth"), &AlBitmapGfx::set_color_depth);
	ClassDB::bind_method(D_METHOD("get_color_depth"), &AlBitmapGfx::get_color_depth);

	ClassDB::bind_method(D_METHOD("load_tga", "path"), &AlBitmapGfx::load_tga);
	ClassDB::bind_method(D_METHOD("save_tga", "path", "bitmap"), &AlBitmapGfx::save_tga);
	ClassDB::bind_method(D_METHOD("load_tga_from_buffer", "data"), &AlBitmapGfx::load_tga_from_buffer);
	ClassDB::bind_method(D_METHOD("save_tga_to_buffer", "bitmap"), &AlBitmapGfx::save_tga_to_buffer);

	ClassDB::bind_method(D_METHOD("from_image", "image", "color_depth"), &AlBitmapGfx::from_image, DEFVAL(0));

	ClassDB::bind_method(D_METHOD("load_bitmap_font", "path"), &AlBitmapGfx::load_bitmap_font);
	ClassDB::bind_method(D_METHOD("font_from_bitmap", "bitmap"), &AlBitmapGfx::font_from_bitmap);

	ClassDB::bind_method(D_METHOD("set_palette", "colors"), &AlBitmapGfx::set_palette);
	ClassDB::bind_method(D_METHOD("get_palette"), &AlBitmapGfx::get_palette);
	ClassDB::bind_method(D_METHOD("generate_332_palette"), &AlBitmapGfx::generate_332_palette);
	ClassDB::bind_method(D_METHOD("generate_optimized_palette", "bitmap"), &AlBitmapGfx::generate_optimized_palette);

	ClassDB::bind_method(D_METHOD("calc_bezigon", "nodes", "curviness", "quality"), &AlBitmapGfx::calc_bezigon, DEFVAL(0.25), DEFVAL(16));
	ClassDB::bind_method(D_METHOD("get_version"), &AlBitmapGfx::get_version);
	ClassDB::bind_method(D_METHOD("get_version_info"), &AlBitmapGfx::get_version_info);
}
