/**************************************************************************/
/*  albmp_bitmap_gfx.h                                                    */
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

#ifndef ALBMP_BITMAP_GFX_H
#define ALBMP_BITMAP_GFX_H

// Godot side of the al_gfx binding. This header must not include al_gfx.h
// (its MIN / MAX / TRUE macros and unprefixed names); the .cpp files include
// it through albmp_internal.h.

#include "core/image.h"
#include "core/object.h"
#include "core/reference.h"
#include "scene/2d/node_2d.h"
#include "scene/resources/texture.h"

struct BITMAP;
struct FONT;
struct RLE_SPRITE;
typedef struct BITMAP ZBUFFER;

class GdAlDrawScope;

// GdAlFont: an al_gfx FONT (the built-in 8x8 font or one grabbed from a
// bitmap of character cells).
class GdAlFont : public Reference {
	GDCLASS(GdAlFont, Reference)

	FONT *fnt;

protected:
	static void _bind_methods();

public:
	int get_height() const;
	int get_length(const String &str) const;
	bool is_valid() const;
	bool is_mono() const;
	bool is_color() const;

	void _init_from_font(FONT *p_font);
	FONT *_get_font() const { return fnt; }

	GdAlFont();
	~GdAlFont();
};

// GdAlRleSprite: a run-length encoded sprite (fast masked drawing).
class GdAlRleSprite : public Reference {
	GDCLASS(GdAlRleSprite, Reference)

	RLE_SPRITE *rle;

protected:
	static void _bind_methods();

public:
	int get_width() const;
	int get_height() const;
	int get_color_depth() const;
	int get_size() const;
	bool is_valid() const;

	void _init_from_rle(RLE_SPRITE *p_rle);
	RLE_SPRITE *_get_rle() const { return rle; }

	GdAlRleSprite();
	~GdAlRleSprite();
};

// GdAlBitmapGfx: an al_gfx memory BITMAP with Allegro 4's software drawing.
//
//   var bmp = AlBitmapGfx.create_bitmap(320, 240)
//   bmp.clear(Color.black)
//   bmp.circle(160, 120, 50, Color.yellow)
//   $TextureRect.texture = ImageTexture.new()
//   $TextureRect.texture.create_from_image(bmp.get_image(), 0)
//
// Drawing state (drawing mode, pattern, blender, z-buffer) belongs to the
// bitmap: it is applied around each of its calls and the library's global
// state is restored afterwards, so bitmaps don't affect each other.
class GdAlBitmapGfx : public Reference {
	GDCLASS(GdAlBitmapGfx, Reference)

	friend class GdAlDrawScope;

public:
	// Drawing modes (prefixed MODE_ to avoid collision with al_gfx macros)
	enum DrawMode {
		MODE_SOLID = 0,
		MODE_XOR = 1,
		MODE_COPY_PATTERN = 2,
		MODE_SOLID_PATTERN = 3,
		MODE_MASKED_PATTERN = 4,
		MODE_TRANS = 5,
	};

	// Truecolor blenders (used by MODE_TRANS, draw_trans_sprite, draw_lit_sprite)
	enum BlendMode {
		BLEND_TRANS = 0,
		BLEND_ALPHA,
		BLEND_WRITE_ALPHA,
		BLEND_ADD,
		BLEND_BURN,
		BLEND_COLOR,
		BLEND_DIFFERENCE,
		BLEND_DISSOLVE,
		BLEND_DODGE,
		BLEND_HUE,
		BLEND_INVERT,
		BLEND_LUMINANCE,
		BLEND_MULTIPLY,
		BLEND_SATURATION,
		BLEND_SCREEN,
		BLEND_MAX
	};

	// 3D polygon types (prefixed POLY_ to avoid collision with al_gfx macros)
	enum PolyType {
		POLY_FLAT = 0,
		POLY_GCOL = 1,
		POLY_GRGB = 2,
		POLY_ATEX = 3,
		POLY_PTEX = 4,
		POLY_ATEX_MASK = 5,
		POLY_PTEX_MASK = 6,
		POLY_ATEX_LIT = 7,
		POLY_PTEX_LIT = 8,
		POLY_ATEX_MASK_LIT = 9,
		POLY_PTEX_MASK_LIT = 10,
		POLY_ATEX_TRANS = 11,
		POLY_PTEX_TRANS = 12,
		POLY_ATEX_MASK_TRANS = 13,
		POLY_PTEX_MASK_TRANS = 14,
	};

private:
	BITMAP *bmp;
	bool owns_bitmap;
	Ref<GdAlBitmapGfx> parent; // sub-bitmaps keep their parent's pixels alive
	Ref<GdAlFont> current_font; // null = built-in 8x8
	ZBUFFER *zbuf;
	bool zbuf_enabled;
	bool keep_alpha; // 32-bit: the alpha byte is real (drawn, exported)

	int draw_mode;
	Ref<GdAlBitmapGfx> pattern;
	int pattern_x, pattern_y;
	int blend_mode;
	int blend_r, blend_g, blend_b, blend_a;

	FONT *_active_font() const;
	int _ztype(int p_type) const;
	bool _check_sprite(const Ref<GdAlBitmapGfx> &p_sprite) const;

protected:
	static void _bind_methods();

public:
	int _color_from_godot(const Color &c) const;
	Color _color_to_godot(int c) const;

	// Bitmap info
	int get_width() const;
	int get_height() const;
	int get_color_depth() const;
	bool is_valid() const;
	bool is_sub_bitmap() const;

	// Alpha channel (32-bit only): off = drawn colours are opaque and images
	// export with alpha 255; on = Color.a is drawn and exported as is.
	void set_keep_alpha(bool p_keep);
	bool is_keep_alpha() const;

	void clear(const Color &p_color);

	void putpixel(int x, int y, const Color &color);
	Color getpixel(int x, int y) const;

	void hline(int x1, int y, int x2, const Color &color);
	void vline(int x, int y1, int y2, const Color &color);
	void line(int x1, int y1, int x2, int y2, const Color &color);

	void rect(int x1, int y1, int x2, int y2, const Color &color);
	void rectfill(int x1, int y1, int x2, int y2, const Color &color);

	void circle(int x, int y, int radius, const Color &color);
	void circlefill(int x, int y, int radius, const Color &color);
	void ellipse(int x, int y, int rx, int ry, const Color &color);
	void ellipsefill(int x, int y, int rx, int ry, const Color &color);

	// Arc: centre, angle range in degrees (counter-clockwise from 3 o'clock)
	void arc(const Vector2 &center, float ang1_deg, float ang2_deg, int radius, const Color &color);
	void triangle(const Vector2 &v1, const Vector2 &v2, const Vector2 &v3, const Color &color);
	void polygon(const PoolVector2Array &vertices, const Color &color);
	void floodfill(int x, int y, const Color &color);
	void spline(const PoolVector2Array &points, const Color &color);
	// Bezigon: a closed shape with Bezier edges through the nodes.
	// curviness: a float for every node (0 = polygon, 0.25 = round) or a
	// PoolRealArray with one per node (0 = sharp corner). quality: vertices
	// per edge, 1..256.
	void bezigon(const PoolVector2Array &nodes, const Color &color, const Variant &curviness = 0.25, int quality = 16);
	void bezigon_outline(const PoolVector2Array &nodes, const Color &color, const Variant &curviness = 0.25, int quality = 16);

	// Text (UTF-8; the current font or the built-in 8x8). bg.r < 0 = transparent
	void set_font(Ref<GdAlFont> p_font);
	Ref<GdAlFont> get_font() const;
	void text(const String &str, int x, int y, const Color &fg, const Color &bg = Color(-1, -1, -1, -1));
	void text_centered(const String &str, int x, int y, const Color &fg, const Color &bg = Color(-1, -1, -1, -1));
	void text_right(const String &str, int x, int y, const Color &fg, const Color &bg = Color(-1, -1, -1, -1));
	int get_text_length(const String &str) const;
	int get_text_height() const;

	// Blitting (src_rect = Rect2(sx, sy, w, h))
	void blit_from(Ref<GdAlBitmapGfx> source, const Rect2 &src_rect, const Vector2 &dest_pos);
	void stretch_blit_from(Ref<GdAlBitmapGfx> source, const Rect2 &src_rect, const Rect2 &dest_rect);
	void masked_blit_from(Ref<GdAlBitmapGfx> source, const Rect2 &src_rect, const Vector2 &dest_pos);
	void masked_stretch_blit_from(Ref<GdAlBitmapGfx> source, const Rect2 &src_rect, const Rect2 &dest_rect);

	// Sprites (mask colour = transparent)
	void draw_sprite(Ref<GdAlBitmapGfx> sprite, int x, int y);
	void stretch_sprite(Ref<GdAlBitmapGfx> sprite, const Rect2 &dest_rect);
	void draw_sprite_h_flip(Ref<GdAlBitmapGfx> sprite, int x, int y);
	void draw_sprite_v_flip(Ref<GdAlBitmapGfx> sprite, int x, int y);
	void draw_sprite_vh_flip(Ref<GdAlBitmapGfx> sprite, int x, int y);
	void draw_trans_sprite(Ref<GdAlBitmapGfx> sprite, int x, int y);
	// level 0..255 towards tint (tint.r < 0 = this bitmap's blender colour)
	void draw_lit_sprite(Ref<GdAlBitmapGfx> sprite, int x, int y, int level, const Color &tint = Color(-1, -1, -1, -1));
	// Per-pixel alpha (a 32-bit keep_alpha sprite, e.g. from_image)
	void draw_alpha_sprite(Ref<GdAlBitmapGfx> sprite, int x, int y);

	Ref<GdAlRleSprite> get_rle_sprite() const;
	void draw_rle_sprite(Ref<GdAlRleSprite> sprite, int x, int y);

	// Rotation / scaling (angles in degrees, clockwise)
	void rotate_sprite(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, float angle_deg);
	void rotate_scaled_sprite(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, float angle_deg, float scale);
	void pivot_sprite(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, const Vector2 &pivot, float angle_deg);
	void pivot_sprite_v_flip(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, const Vector2 &pivot, float angle_deg);
	void pivot_scaled_sprite(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, const Vector2 &pivot, float angle_deg, float scale);
	void pivot_scaled_sprite_v_flip(Ref<GdAlBitmapGfx> sprite, const Vector2 &pos, const Vector2 &pivot, float angle_deg, float scale);

	// Drawing mode and blender of this bitmap
	void set_drawing_mode(int mode, Ref<GdAlBitmapGfx> p_pattern = Ref<GdAlBitmapGfx>(), int x_anchor = 0, int y_anchor = 0);
	int get_drawing_mode() const;
	void solid_mode();
	void set_xor_mode(bool enabled);
	void set_blender(int mode, int r = 0, int g = 0, int b = 0, int a = 255);
	int get_blender() const;
	void set_trans_blender(int r, int g, int b, int a);
	void set_add_blender(int r, int g, int b, int a);
	void set_alpha_blender();

	// Clipping (inclusive corners, like Allegro)
	void set_clip_rect(int x1, int y1, int x2, int y2);
	Rect2 get_clip_rect() const;

	Ref<GdAlBitmapGfx> create_sub_bitmap(int x, int y, int w, int h);

	Ref<Image> get_image() const;

	// 3D (screen-space vertices; z for the z-buffer)
	void triangle3d_flat(const Vector3 &v1, const Vector3 &v2, const Vector3 &v3, const Color &color);
	void triangle3d_gouraud(const PoolVector3Array &vertices, const PoolColorArray &colors);
	// uvs: texel coordinates per vertex for the textured types (empty = 0, 0)
	void triangle3d(int polytype, const PoolVector3Array &vertices, const PoolColorArray &colors,
			Ref<GdAlBitmapGfx> texture = Ref<GdAlBitmapGfx>(), const PoolVector2Array &uvs = PoolVector2Array());
	void quad3d_flat(const PoolVector3Array &vertices, const Color &color);
	void quad3d_gouraud(const PoolVector3Array &vertices, const PoolColorArray &colors);

	// Z-buffer of this bitmap (used by the 3D calls while enabled)
	void create_zbuffer();
	void clear_zbuffer(float z = 0.0f);
	void enable_zbuffer();
	void disable_zbuffer();
	bool has_zbuffer() const;
	bool is_zbuffer_enabled() const;
	void destroy_zbuffer();

	void render_demo();

	// Internal: wrap an existing BITMAP (takes ownership or not)
	void _init_from_bitmap(BITMAP *p_bmp, bool p_owns);
	BITMAP *_get_bitmap() const { return bmp; }

	GdAlBitmapGfx();
	~GdAlBitmapGfx();
};

VARIANT_ENUM_CAST(GdAlBitmapGfx::DrawMode);
VARIANT_ENUM_CAST(GdAlBitmapGfx::BlendMode);
VARIANT_ENUM_CAST(GdAlBitmapGfx::PolyType);

// AlBitmapGfx: singleton factory, TGA / Image / font conversion, the 8-bit
// palette.
class AlBitmapGfx : public Object {
	GDCLASS(AlBitmapGfx, Object)

	static AlBitmapGfx *singleton;
	int default_depth;

protected:
	static void _bind_methods();

public:
	static AlBitmapGfx *get_singleton() { return singleton; }

	Ref<GdAlBitmapGfx> create_bitmap(int width, int height);
	Ref<GdAlBitmapGfx> create_bitmap_ex(int color_depth, int width, int height);

	// Depth of create_bitmap / from_image (8, 15, 16, 24, 32). Colours are
	// always converted with the target bitmap's own depth.
	void set_color_depth(int depth);
	int get_color_depth() const;

	// TGA (paths go through FileAccess: res://, user://). A 32-bit bitmap
	// without keep_alpha is saved as 24-bit.
	Ref<GdAlBitmapGfx> load_tga(const String &path);
	Error save_tga(const String &path, Ref<GdAlBitmapGfx> bmp);
	Ref<GdAlBitmapGfx> load_tga_from_buffer(const PoolByteArray &data);
	PoolByteArray save_tga_to_buffer(Ref<GdAlBitmapGfx> bmp);

	// Image -> bitmap (depth 0 = 32-bit with keep_alpha; else converted)
	Ref<GdAlBitmapGfx> from_image(Ref<Image> image, int color_depth = 0);

	Ref<GdAlFont> load_bitmap_font(const String &path);
	Ref<GdAlFont> font_from_bitmap(Ref<GdAlBitmapGfx> bitmap);

	// The 8-bit palette (256 colours; process-wide, like Allegro's)
	void set_palette(const PoolColorArray &colors);
	PoolColorArray get_palette() const;
	PoolColorArray generate_332_palette();
	PoolColorArray generate_optimized_palette(Ref<GdAlBitmapGfx> bitmap);

	// The bezigon's flattened outline (the polygon bezigon() fills)
	PoolVector2Array calc_bezigon(const PoolVector2Array &nodes, const Variant &curviness = 0.25, int quality = 16);

	// The al_gfx / al_gui distribution linked in (al_version.h; its
	// CHANGELOG.md and VERSION are in thirdparty/al_gfx/)
	String get_version() const;
	// { version, major, minor, patch, number, allegro, gui }
	Dictionary get_version_info() const;

	AlBitmapGfx();
	~AlBitmapGfx();
};

// AlBitmapGfxNode: draws a GdAlBitmapGfx as a texture. Only rows that
// changed since the last upload are sent to the GPU. With auto_update the
// bitmap is compared every frame; without it, call mark_dirty() after
// drawing (or update_texture() to upload at once).
class AlBitmapGfxNode : public Node2D {
	GDCLASS(AlBitmapGfxNode, Node2D)

	Ref<GdAlBitmapGfx> bitmap;
	Ref<ImageTexture> texture;
	PoolByteArray pixels; // what the texture holds (RGBA8)
	Vector<uint8_t> scratch; // one converted row
	bool centered;
	bool dirty;
	bool auto_update;
	int tex_flags;
	int last_upload_y, last_upload_rows; // for tests / profiling

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_bitmap(Ref<GdAlBitmapGfx> p_bitmap);
	Ref<GdAlBitmapGfx> get_bitmap() const;

	void set_centered(bool p_centered);
	bool is_centered() const;

	void set_auto_update(bool p_auto);
	bool is_auto_update() const;

	void set_texture_flags(int p_flags);
	int get_texture_flags() const;

	void mark_dirty();
	// Upload now; returns the number of rows sent (0 = nothing changed)
	int update_texture();
	Ref<ImageTexture> get_texture() const;
	Vector2 get_last_upload() const { return Vector2(last_upload_y, last_upload_rows); }

	AlBitmapGfxNode();
};

#endif // ALBMP_BITMAP_GFX_H
