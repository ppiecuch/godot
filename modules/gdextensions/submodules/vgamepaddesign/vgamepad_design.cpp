/**************************************************************************/
/*  vgamepad_design.cpp                                                   */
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

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "vgamepad_design.h"

#include "core/os/input.h"
#include "scene/2d/touch_screen_button.h"
#include "scene/gui/texture_button.h"
#include "scene/gui/virtual_joystick.h"

#ifdef GDEXT_CORE_ENABLED
#include "core/input_helper.h"
#endif

#include "vgplfx/render.h"

#include "res/vgamepad_faces.gen.h"
#include "res/vgamepad_glyphs.gen.h"
#include "res/vgamepad_res.h"

struct _Embedded {
	const unsigned char *data;
	const unsigned int *size;
	const char *name;
};

#define EMBED(m_sym) \
	{ m_sym##_png_data, &m_sym##_png_size, #m_sym }

static const _Embedded _dpad_pngs[VGamePadDesign::DPAD_MAX] = {
	EMBED(set1_DPad_NotPressed),
	EMBED(set1_DPad_U),
	EMBED(set1_DPad_D),
	EMBED(set1_DPad_L),
	EMBED(set1_DPad_R),
	EMBED(set1_DPad_UL),
	EMBED(set1_DPad_UR),
	EMBED(set1_DPad_DL),
	EMBED(set1_DPad_DR),
};

static const _Embedded _template_pngs[VGamePadDesign::BUTTON_STYLE_MAX][2] = {
	{ EMBED(set1_button1__NotPress), EMBED(set1_button1__Press) },
	{ EMBED(set1_button2__NotPress), EMBED(set1_button2__Press) },
};

static const int GLYPH_SIZE = 128; // pre-generated mask size
static const real_t GLYPH_BOX = 1.12; // mask box side, in face radii
static const real_t GLYPH_MAX_WIDTH = 1.45; // widest ink, in face radii
static const real_t PRESS_SHIFT = 0.03; // glyph moves down when pressed, in face radii

Ref<Image> VGamePadDesign::_load_embedded_image(const uint8_t *p_data, size_t p_size, const String &p_name) {
	Ref<Image> image = memnew(Image(p_data, p_size));
	ERR_FAIL_COND_V_MSG(image->empty(), Ref<Image>(), "VGamePadDesign: failed to load embedded PNG: " + p_name);
	return image;
}

Ref<ImageTexture> VGamePadDesign::_texture(const Ref<Image> &p_image) {
	ERR_FAIL_COND_V(p_image.is_null(), Ref<ImageTexture>());
	Ref<ImageTexture> texture = memnew(ImageTexture);
	texture->create_from_image(p_image, Texture::FLAG_FILTER);
	return texture;
}

static Ref<ImageTexture> _cached(Ref<ImageTexture> &r_cache, const unsigned char *p_data, unsigned int p_size, const char *p_name) {
	if (r_cache.is_null()) {
		Ref<Image> image = memnew(Image(p_data, p_size));
		ERR_FAIL_COND_V_MSG(image->empty(), Ref<ImageTexture>(), String("VGamePadDesign: failed to load embedded PNG: ") + p_name);
		r_cache.instance();
		r_cache->create_from_image(image, Texture::FLAG_FILTER);
	}
	return r_cache;
}

VGamePadDesign::Face VGamePadDesign::get_face(ButtonStyle p_style, bool p_pressed) {
	// Measured by tools/measure_faces.py; the radius is the "not pressed" one in both states.
	Face f = { 0.5, 0.5, 0.3 };
	ERR_FAIL_INDEX_V(p_style, BUTTON_STYLE_MAX, f);
	const float *m = vgamepad_faces[p_style][p_pressed ? 1 : 0];
	f.cx = m[0];
	f.cy = m[1];
	f.radius = m[2];
	return f;
}

Ref<Texture> VGamePadDesign::get_joystick_back() const {
	return _cached(joystick_back, set1_Joystick_Back_png_data, set1_Joystick_Back_png_size, "Joystick_Back");
}

Ref<Texture> VGamePadDesign::get_joystick_knob() const {
	return _cached(joystick_knob, set1_Joystick_Knob_png_data, set1_Joystick_Knob_png_size, "Joystick_Knob");
}

Ref<Texture> VGamePadDesign::get_dpad(DPadDirection p_direction) const {
	ERR_FAIL_INDEX_V(p_direction, DPAD_MAX, Ref<Texture>());
	const _Embedded &e = _dpad_pngs[p_direction];
	return _cached(dpad[p_direction], e.data, *e.size, e.name);
}

Ref<Texture> VGamePadDesign::get_dpad_decor() const {
	return _cached(dpad_decor, set1_DPad_Decor_png_data, set1_DPad_Decor_png_size, "DPad_Decor");
}

Ref<Texture> VGamePadDesign::get_button_template(ButtonStyle p_style, bool p_pressed) const {
	ERR_FAIL_INDEX_V(p_style, BUTTON_STYLE_MAX, Ref<Texture>());
	const _Embedded &e = _template_pngs[p_style][p_pressed ? 1 : 0];
	return _cached(templates[p_style][p_pressed ? 1 : 0], e.data, *e.size, e.name);
}

Ref<Image> VGamePadDesign::_template_image(ButtonStyle p_style, bool p_pressed, int p_size) const {
	ERR_FAIL_INDEX_V(p_style, BUTTON_STYLE_MAX, Ref<Image>());
	const _Embedded &e = _template_pngs[p_style][p_pressed ? 1 : 0];
	Ref<Image> image = _load_embedded_image(e.data, *e.size, e.name);
	ERR_FAIL_COND_V(image.is_null(), image);
	image->convert(Image::FORMAT_RGBA8);
	if (p_size > 0 && (image->get_width() != p_size || image->get_height() != p_size)) {
		image->resize(p_size, p_size, Image::INTERPOLATE_LANCZOS);
	}
	return image;
}

// Glyph masks.

static float _cap_dy(const String &p_name) {
	for (int i = 0; i < VGAMEPAD_GLYPH_MASK_COUNT; i++) {
		if (p_name == vgamepad_glyph_masks[i].name) {
			return vgamepad_glyph_masks[i].cap_dy;
		}
	}
	return 0;
}

Ref<Image> VGamePadDesign::get_glyph_mask(const String &p_name) {
	for (int i = 0; i < VGAMEPAD_GLYPH_MASK_COUNT; i++) {
		if (p_name == vgamepad_glyph_masks[i].name) {
			const VGamePadGlyphMask &g = vgamepad_glyph_masks[i];
			Ref<Image> image = _load_embedded_image(g.data, *g.size, g.name);
			if (image.is_valid()) {
				image->convert(Image::FORMAT_L8);
			}
			return image;
		}
	}
	return Ref<Image>();
}

String VGamePadDesign::_glyph_for_label(const String &p_label) const {
	return glyph_for_label(p_label);
}

PoolStringArray VGamePadDesign::_get_glyph_names() const {
	return get_glyph_names();
}

PoolStringArray VGamePadDesign::get_glyph_names() {
	PoolStringArray names;
	for (int i = 0; i < VGAMEPAD_GLYPH_MASK_COUNT; i++) {
		names.push_back(vgamepad_glyph_masks[i].name);
	}
	return names;
}

Ref<Image> VGamePadDesign::make_glyph_mask_image(const String &p_glyph) {
	if (p_glyph.empty()) {
		return Ref<Image>();
	}
	Ref<Image> exact = get_glyph_mask(p_glyph);
	if (exact.is_null()) {
		exact = get_glyph_mask(p_glyph.to_upper());
	}
	if (exact.is_valid()) {
		return exact;
	}
	// Compose from per-character masks: they share one cap height, so
	// trimming each to its ink columns and abutting them gives a label.
	const int gap = GLYPH_SIZE * 7 / 100;
	const int space = GLYPH_SIZE * 30 / 100;
	struct Piece {
		Ref<Image> image;
		int x0, x1;
		int dy; // moves the character onto the shared cap line
	};
	Vector<Piece> pieces;
	int width = 0;
	const String text = p_glyph.to_upper();
	for (int i = 0; i < text.length(); i++) {
		if (text[i] == ' ') {
			Piece p;
			p.x0 = 0;
			p.x1 = space;
			p.dy = 0;
			pieces.push_back(p);
			width += space;
			continue;
		}
		Ref<Image> m = (text[i] < 128) ? get_glyph_mask(String::chr(text[i])) : Ref<Image>();
		if (m.is_null() || text[i] == '#') {
			continue;
		}
		PoolByteArray::Read r = m->get_data().read();
		int x0 = GLYPH_SIZE, x1 = -1;
		for (int y = 0; y < GLYPH_SIZE; y++) {
			for (int x = 0; x < GLYPH_SIZE; x++) {
				if (r[y * GLYPH_SIZE + x]) {
					x0 = MIN(x0, x);
					x1 = MAX(x1, x);
				}
			}
		}
		if (x1 < x0) {
			continue;
		}
		Piece p;
		p.image = m;
		p.x0 = x0;
		p.x1 = x1 + 1;
		p.dy = (int)Math::round(_cap_dy(String::chr(text[i])));
		if (width > 0) {
			width += gap;
		}
		pieces.push_back(p);
		width += p.x1 - p.x0;
	}
	// Trim leading/trailing spaces.
	while (pieces.size() && pieces[0].image.is_null()) {
		width -= pieces[0].x1;
		pieces.remove(0);
	}
	while (pieces.size() && pieces[pieces.size() - 1].image.is_null()) {
		width -= pieces[pieces.size() - 1].x1;
		pieces.remove(pieces.size() - 1);
	}
	if (pieces.empty() || width <= 0) {
		return Ref<Image>();
	}
	PoolByteArray data;
	data.resize(width * GLYPH_SIZE);
	{
		PoolByteArray::Write w = data.write();
		memset(w.ptr(), 0, data.size());
		int x = 0;
		for (int i = 0; i < pieces.size(); i++) {
			const Piece &p = pieces[i];
			if (p.image.is_null()) {
				x += p.x1;
				continue;
			}
			if (i > 0 && pieces[i - 1].image.is_valid()) {
				x += gap;
			}
			PoolByteArray::Read r = p.image->get_data().read();
			for (int y = 0; y < GLYPH_SIZE; y++) {
				const int ty = y + p.dy;
				if (ty < 0 || ty >= GLYPH_SIZE) {
					continue;
				}
				for (int c = p.x0; c < p.x1; c++) {
					w[ty * width + x + c - p.x0] = r[y * GLYPH_SIZE + c];
				}
			}
			x += p.x1 - p.x0;
		}
	}
	Ref<Image> image;
	image.instance();
	image->create(width, GLYPH_SIZE, false, Image::FORMAT_L8, data);
	return image;
}

Vector<float> VGamePadDesign::_place_mask(const Ref<Image> &p_mask, ButtonStyle p_style, bool p_pressed, int p_size) const {
	Vector<float> out;
	ERR_FAIL_COND_V(p_mask.is_null() || p_size <= 0, out);
	// Crop to the ink: the glyph is centred by what is drawn, not by its mask box.
	const int mw = p_mask->get_width(), mh = p_mask->get_height();
	// (x0..x1: every covered pixel, kept; h*: the half-coverage extent, which is
	// what reads as the glyph's edge, so that is what gets centred)
	int x0 = mw, y0 = mh, x1 = -1, y1 = -1;
	int hx0 = mw, hy0 = mh, hx1 = -1, hy1 = -1;
	{
		PoolByteArray::Read rd = p_mask->get_data().read();
		for (int y = 0; y < mh; y++) {
			for (int x = 0; x < mw; x++) {
				const uint8_t v = rd[y * mw + x];
				if (v) {
					x0 = MIN(x0, x);
					y0 = MIN(y0, y);
					x1 = MAX(x1, x);
					y1 = MAX(y1, y);
				}
				if (v >= 128) {
					hx0 = MIN(hx0, x);
					hy0 = MIN(hy0, y);
					hx1 = MAX(hx1, x);
					hy1 = MAX(hy1, y);
				}
			}
		}
	}
	if (x1 < x0) {
		return out;
	}
	if (hx1 < hx0) { // faint everywhere: centre what there is
		hx0 = x0, hy0 = y0, hx1 = x1, hy1 = y1;
	}
	const int iw = x1 - x0 + 1, ih = y1 - y0 + 1;
	Ref<Image> m = p_mask->get_rect(Rect2(x0, y0, iw, ih));

	// Size: the mask box (one cap height for all labels) relative to the face;
	// labels wider than GLYPH_MAX_WIDTH shrink.
	const Face f = get_face(p_style, p_pressed);
	const real_t r = f.radius * p_size;
	real_t scale = GLYPH_BOX * r * glyph_scale / GLYPH_SIZE;
	if (iw * scale > GLYPH_MAX_WIDTH * r * glyph_scale) {
		scale = GLYPH_MAX_WIDTH * r * glyph_scale / iw;
	}
	const int w = MAX(1, (int)Math::round(iw * scale));
	const int h = MAX(1, (int)Math::round(ih * scale));
	m->resize(w, h, Image::INTERPOLATE_LANCZOS);

	// Sub-pixel placement: the centre of the half-coverage extent lands on the face centre.
	const real_t sx = real_t(w) / iw, sy = real_t(h) / ih;
	const real_t mid_x = ((hx0 + hx1 + 1) * 0.5 - x0) * sx;
	const real_t mid_y = ((hy0 + hy1 + 1) * 0.5 - y0) * sy;
	const real_t left = f.cx * p_size - mid_x;
	const real_t top = f.cy * p_size + (p_pressed ? PRESS_SHIFT * r : 0) - mid_y;
	out.resize(p_size * p_size);
	float *o = out.ptrw();
	memset(o, 0, sizeof(float) * p_size * p_size);
	PoolByteArray::Read rd = m->get_data().read();
	auto src = [&](int x, int y) -> float {
		return (x < 0 || y < 0 || x >= w || y >= h) ? 0.0f : rd[y * w + x] / 255.0f;
	};
	const int bx0 = MAX(0, (int)Math::floor(left) - 1), bx1 = MIN(p_size - 1, (int)Math::ceil(left + w) + 1);
	const int by0 = MAX(0, (int)Math::floor(top) - 1), by1 = MIN(p_size - 1, (int)Math::ceil(top + h) + 1);
	for (int y = by0; y <= by1; y++) {
		const real_t v = y - top; // source row (pixel centres align at integer + 0.5 on both sides)
		const int iv = (int)Math::floor(v);
		const float fv = v - iv;
		for (int x = bx0; x <= bx1; x++) {
			const real_t u = x - left;
			const int iu = (int)Math::floor(u);
			const float fu = u - iu;
			const float a = src(iu, iv) * (1 - fu) + src(iu + 1, iv) * fu;
			const float b = src(iu, iv + 1) * (1 - fu) + src(iu + 1, iv + 1) * fu;
			o[y * p_size + x] = a * (1 - fv) + b * fv;
		}
	}
	return out;
}

Vector<float> VGamePadDesign::make_glyph_mask(const String &p_glyph, ButtonStyle p_style, bool p_pressed, int p_size) const {
	Ref<Image> m = make_glyph_mask_image(p_glyph);
	if (m.is_null()) {
		return Vector<float>();
	}
	return _place_mask(m, p_style, p_pressed, p_size);
}

// Compositing.

static float _at(const Vector<float> &p_mask, int p_size, int p_x, int p_y) {
	if (p_x < 0 || p_y < 0 || p_x >= p_size || p_y >= p_size) {
		return 0;
	}
	return p_mask[p_y * p_size + p_x];
}

static Vector<float> _blur(const Vector<float> &p_mask, int p_size, int p_radius) {
	Vector<float> a = p_mask, b = p_mask;
	const float n = 2 * p_radius + 1;
	for (int pass = 0; pass < 2; pass++) {
		for (int y = 0; y < p_size; y++) {
			for (int x = 0; x < p_size; x++) {
				float s = 0;
				for (int k = -p_radius; k <= p_radius; k++) {
					s += _at(a, p_size, x + k, y);
				}
				b.write[y * p_size + x] = s / n;
			}
		}
		for (int y = 0; y < p_size; y++) {
			for (int x = 0; x < p_size; x++) {
				float s = 0;
				for (int k = -p_radius; k <= p_radius; k++) {
					s += _at(b, p_size, x, y + k);
				}
				a.write[y * p_size + x] = s / n;
			}
		}
	}
	return a;
}

// Paints p_color through p_mask shifted down by p_dy pixels.
static void _paint(Image *p_image, const Vector<float> &p_mask, int p_dy, const Color &p_color) {
	const int size = p_image->get_width();
	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			const float a = _at(p_mask, size, x, y - p_dy) * p_color.a;
			if (a <= 0) {
				continue;
			}
			const Color d = p_image->get_pixel(x, y);
			Color c = d.linear_interpolate(p_color, a);
			c.a = MAX(d.a, a);
			p_image->set_pixel(x, y, c);
		}
	}
}

// liblfx looks. Effect sizes are given for a 40 px face radius and scaled
// (Photoshop's Scale Effects) to the button being made.

static vgplfx::RGB _rgb(const Color &p_c) {
	vgplfx::RGB c;
	c.r = p_c.r;
	c.g = p_c.g;
	c.b = p_c.b;
	return c;
}

static vgplfx::Effect _overlay(const Color &p_color) {
	vgplfx::Effect e;
	e.type = vgplfx::EffectType::ColorOverlay;
	e.color = _rgb(p_color);
	return e;
}

static vgplfx::Effect _drop_shadow(float p_distance, float p_size, float p_opacity) {
	vgplfx::Effect e;
	e.type = vgplfx::EffectType::DropShadow;
	e.mode = vgplfx::BlendMode::Multiply;
	e.angle = 90;
	e.distance = p_distance;
	e.size = p_size;
	e.opacity = p_opacity;
	return e;
}

static vgplfx::Effect _stroke(float p_size, const Color &p_color, float p_opacity) {
	vgplfx::Effect e;
	e.type = vgplfx::EffectType::Stroke;
	e.position = vgplfx::Effect::StrokePosition::Outside;
	e.size = p_size;
	e.opacity = p_opacity;
	e.fill.type = vgplfx::Paint::Type::Color;
	e.fill.color = _rgb(p_color);
	return e;
}

static vgplfx::Effect _bevel(vgplfx::Effect::BevelTechnique p_technique, float p_size, float p_depth, bool p_down) {
	vgplfx::Effect e;
	e.type = vgplfx::EffectType::BevelEmboss;
	e.bevel_style = vgplfx::Effect::BevelStyle::InnerBevel;
	e.technique = p_technique;
	e.size = p_size;
	e.depth = p_depth;
	e.direction_down = p_down;
	e.angle = 110;
	e.altitude = 35;
	e.highlight.mode = vgplfx::BlendMode::Screen;
	e.highlight.color = _rgb(Color(1, 1, 1));
	e.highlight.opacity = 0.75;
	e.shadow.mode = vgplfx::BlendMode::Multiply;
	e.shadow.color = _rgb(Color(0, 0, 0));
	e.shadow.opacity = 0.6;
	return e;
}

static vgplfx::Style _lfx_style(VGamePadDesign::GlyphEffect p_effect, const Color &p_face, const Color &p_custom) {
	const bool custom = p_custom.a > 0;
	vgplfx::Style st;
	switch (p_effect) {
		case VGamePadDesign::GLYPH_BEVEL: {
			st.effects.push_back(_drop_shadow(2, 3, 0.55));
			st.effects.push_back(_overlay(custom ? p_custom : Color(0.95, 0.95, 0.95)));
			st.effects.push_back(_bevel(vgplfx::Effect::BevelTechnique::Smooth, 3, 1.6, false));
		} break;
		case VGamePadDesign::GLYPH_NEON: {
			const Color glow = custom ? p_custom : Color(0.35, 0.85, 1.0);
			vgplfx::Effect outer;
			outer.type = vgplfx::EffectType::OuterGlow;
			outer.mode = vgplfx::BlendMode::Screen;
			outer.size = 7;
			outer.spread = 0.1f;
			outer.opacity = 0.95;
			outer.fill.type = vgplfx::Paint::Type::Color;
			outer.fill.color = _rgb(glow);
			st.effects.push_back(outer);
			st.effects.push_back(_overlay(glow.linear_interpolate(Color(1, 1, 1), 0.8)));
			vgplfx::Effect inner;
			inner.type = vgplfx::EffectType::InnerGlow;
			inner.size = 2.5;
			inner.opacity = 0.8;
			inner.fill.type = vgplfx::Paint::Type::Color;
			inner.fill.color = _rgb(glow);
			st.effects.push_back(inner);
		} break;
		case VGamePadDesign::GLYPH_GOLD: {
			st.effects.push_back(_drop_shadow(2, 2.5, 0.6));
			auto g = std::make_shared<vgplfx::Gradient>();
			const Color stops[] = { Color(0.55, 0.36, 0.08), Color(1.0, 0.86, 0.42), Color(0.80, 0.56, 0.16), Color(1.0, 0.93, 0.62) };
			for (int i = 0; i < 4; i++) {
				vgplfx::Gradient::ColorStop c;
				c.at = i / 3.0f;
				c.color = _rgb(stops[i]);
				g->color_stops.push_back(c);
			}
			vgplfx::Gradient::AlphaStop a0, a1;
			a1.at = 1;
			g->alpha_stops.push_back(a0);
			g->alpha_stops.push_back(a1);
			vgplfx::Effect go;
			go.type = vgplfx::EffectType::GradientOverlay;
			go.gradient.gradient = g;
			go.gradient.angle = 90;
			st.effects.push_back(go);
			st.effects.push_back(_bevel(vgplfx::Effect::BevelTechnique::ChiselSoft, 2.5, 2.0, false));
			st.effects.push_back(_stroke(1, Color(0.30, 0.18, 0.03), 0.9));
		} break;
		case VGamePadDesign::GLYPH_CARVED: {
			st.effects.push_back(_overlay(custom ? p_custom : Color(p_face.r * 0.5, p_face.g * 0.5, p_face.b * 0.5)));
			vgplfx::Effect is;
			is.type = vgplfx::EffectType::InnerShadow;
			is.mode = vgplfx::BlendMode::Multiply;
			is.angle = 90;
			is.distance = 2.5;
			is.size = 3;
			is.opacity = 0.85;
			st.effects.push_back(is);
			st.effects.push_back(_bevel(vgplfx::Effect::BevelTechnique::Smooth, 2, 1.0, true));
		} break;
		default: { // GLYPH_OUTLINE
			st.effects.push_back(_drop_shadow(1.5, 2.5, 0.5));
			st.effects.push_back(_overlay(custom ? p_custom : Color(0.98, 0.98, 0.98)));
			st.effects.push_back(_stroke(2.5, Color(0.06, 0.06, 0.08), 0.9));
		} break;
	}
	return st;
}

void VGamePadDesign::_composite_lfx(Image *p_image, const Vector<float> &p_mask, const Color &p_face, real_t p_face_radius) const {
	const int size = p_image->get_width();
	vgplfx::Raster raster;
	raster.canvas = vgplfx::Rect{ 0, 0, size, size };
	raster.coverage = vgplfx::ImageF(size, size);
	raster.content = vgplfx::ImageRGBA(size, size);
	for (int i = 0; i < size * size; i++) {
		raster.coverage.v[i] = p_mask[i];
		vgplfx::Pixel &px = raster.content.px[i];
		px.r = px.g = px.b = 1;
		px.a = p_mask[i];
	}
	vgplfx::Style style = _lfx_style(glyph_effect, p_face, glyph_color);
	vgplfx::scale_effects(style, MAX(0.25f, (float)(p_face_radius / 40.0)));
	vgplfx::RenderOptions opt;
	vgplfx::ImageRGBA out;
	const vgplfx::Status status = vgplfx::render(style, raster, opt, out);
	ERR_FAIL_COND_MSG(!status.ok || out.w != size || out.h != size, String("VGamePadDesign: lfx render failed: ") + status.message.c_str());
	// The rendered layer (straight alpha) goes over the template.
	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			const vgplfx::Pixel &s = out.at(x, y);
			if (s.a <= 0) {
				continue;
			}
			const Color d = p_image->get_pixel(x, y);
			const float a = MIN(1.0f, s.a);
			Color c = d.linear_interpolate(Color(s.r, s.g, s.b), a);
			c.a = MAX(d.a, a);
			p_image->set_pixel(x, y, c);
		}
	}
}

Ref<Image> VGamePadDesign::_composite(const Ref<Image> &p_template, const Vector<float> &p_mask, ButtonStyle p_style) const {
	Ref<Image> image = p_template;
	const int size = image->get_width();
	if (p_mask.size() != size * size) {
		return image;
	}
	// Face colour: average of a small patch at the centre of the template.
	image->lock();
	Color face(0, 0, 0, 0);
	const int c = size / 2, k = MAX(1, size / 40);
	int n = 0;
	for (int y = c - k; y <= c + k; y++) {
		for (int x = c - k; x <= c + k; x++) {
			face += image->get_pixel(x, y);
			n++;
		}
	}
	face = face / n;
	face.a = 1;
	const int u = MAX(1, (int)Math::round(size * 0.012));
	const bool custom = glyph_color.a > 0;
	switch (glyph_effect) {
		case GLYPH_ENGRAVED: {
			_paint(image.ptr(), p_mask, u, Color(1, 1, 1, 0.55).linear_interpolate(face, 0.3)); // lit lower rim
			_paint(image.ptr(), p_mask, 0, custom ? glyph_color : Color(face.r * 0.42, face.g * 0.42, face.b * 0.42));
		} break;
		case GLYPH_EMBOSSED: {
			_paint(image.ptr(), p_mask, u, Color(0, 0, 0, 0.55));
			_paint(image.ptr(), p_mask, 0, custom ? glyph_color : face.linear_interpolate(Color(1, 1, 1), 0.65));
		} break;
		case GLYPH_PRINTED: {
			_paint(image.ptr(), _blur(p_mask, size, u), u, Color(0, 0, 0, 0.6));
			_paint(image.ptr(), p_mask, 0, custom ? glyph_color : Color(0.97, 0.97, 0.97));
		} break;
		default: {
			_composite_lfx(image.ptr(), p_mask, face, get_face(p_style).radius * size);
		} break;
	}
	image->unlock();
	return image;
}

Ref<Image> VGamePadDesign::make_button_image(const String &p_glyph, ButtonStyle p_style, bool p_pressed, int p_size) const {
	Ref<Image> image = _template_image(p_style, p_pressed, p_size);
	ERR_FAIL_COND_V(image.is_null(), image);
	return _composite(image, make_glyph_mask(p_glyph, p_style, p_pressed, image->get_width()), p_style);
}

Ref<Image> VGamePadDesign::make_icon_button_image(const Ref<Image> &p_icon, ButtonStyle p_style, bool p_pressed, int p_size) const {
	Ref<Image> image = _template_image(p_style, p_pressed, p_size);
	ERR_FAIL_COND_V(image.is_null() || p_icon.is_null() || p_icon->empty(), image);
	// The icon's alpha (or luminance, for an opaque icon) is the mask.
	Ref<Image> icon = p_icon->duplicate();
	if (icon->is_compressed()) {
		icon->decompress();
	}
	icon->convert(Image::FORMAT_RGBA8);
	const bool opaque = icon->detect_alpha() == Image::ALPHA_NONE;
	Ref<Image> mask;
	mask.instance();
	mask->create(icon->get_width(), icon->get_height(), false, Image::FORMAT_L8);
	icon->lock();
	mask->lock();
	for (int y = 0; y < icon->get_height(); y++) {
		for (int x = 0; x < icon->get_width(); x++) {
			const Color c = icon->get_pixel(x, y);
			const float v = opaque ? c.get_v() : c.a;
			mask->set_pixel(x, y, Color(v, v, v));
		}
	}
	mask->unlock();
	icon->unlock();
	// Icons fill their box edge to edge; scale so their larger side matches a symbol's extent.
	const int side = MAX(mask->get_width(), mask->get_height());
	Ref<Image> boxed;
	boxed.instance();
	const int box = side * 100 / 76; // symbols span 76% of the mask box
	boxed->create(box, box, false, Image::FORMAT_L8);
	boxed->blit_rect(mask, Rect2(Vector2(), mask->get_size()), Vector2((box - mask->get_width()) / 2, (box - mask->get_height()) / 2));
	boxed->resize(GLYPH_SIZE, GLYPH_SIZE, Image::INTERPOLATE_LANCZOS);
	return _composite(image, _place_mask(boxed, p_style, p_pressed, image->get_width()), p_style);
}

String VGamePadDesign::_key(const String &p_what, ButtonStyle p_style, bool p_pressed, int p_size) const {
	return p_what + "|" + itos(p_style) + "|" + itos(p_pressed) + "|" + itos(p_size);
}

Ref<Texture> VGamePadDesign::get_button(const String &p_glyph, ButtonStyle p_style, bool p_pressed, int p_size) const {
	const String key = _key("g:" + p_glyph, p_style, p_pressed, p_size);
	if (Ref<ImageTexture> *t = buttons.getptr(key)) {
		return *t;
	}
	Ref<ImageTexture> texture = _texture(make_button_image(p_glyph, p_style, p_pressed, p_size));
	buttons[key] = texture;
	return texture;
}

Ref<Texture> VGamePadDesign::get_icon_button(const Ref<Texture> &p_icon, ButtonStyle p_style, bool p_pressed, int p_size) const {
	ERR_FAIL_COND_V(p_icon.is_null(), Ref<Texture>());
	const String key = _key("i:" + itos(p_icon->get_instance_id()), p_style, p_pressed, p_size);
	if (Ref<ImageTexture> *t = buttons.getptr(key)) {
		return *t;
	}
	Ref<ImageTexture> texture = _texture(make_icon_button_image(p_icon->get_data(), p_style, p_pressed, p_size));
	buttons[key] = texture;
	return texture;
}

void VGamePadDesign::_clear_cache() {
	buttons.clear();
}

void VGamePadDesign::set_design_set(DesignSet p_set) {
	if (current_set == p_set) {
		return;
	}
	current_set = p_set;
	// Invalidate cached textures so they reload from the new set.
	joystick_back = Ref<ImageTexture>();
	joystick_knob = Ref<ImageTexture>();
	dpad_decor = Ref<ImageTexture>();
	for (int i = 0; i < DPAD_MAX; i++) {
		dpad[i] = Ref<ImageTexture>();
	}
	for (int i = 0; i < BUTTON_STYLE_MAX; i++) {
		templates[i][0] = templates[i][1] = Ref<ImageTexture>();
	}
	_clear_cache();
}

VGamePadDesign::DesignSet VGamePadDesign::get_design_set() const {
	return current_set;
}

void VGamePadDesign::set_glyph_effect(GlyphEffect p_effect) {
	if (glyph_effect != p_effect) {
		glyph_effect = p_effect;
		_clear_cache();
	}
}

VGamePadDesign::GlyphEffect VGamePadDesign::get_glyph_effect() const {
	return glyph_effect;
}

void VGamePadDesign::set_glyph_color(const Color &p_color) {
	if (glyph_color != p_color) {
		glyph_color = p_color;
		_clear_cache();
	}
}

Color VGamePadDesign::get_glyph_color() const {
	return glyph_color;
}

void VGamePadDesign::set_glyph_scale(real_t p_scale) {
	p_scale = CLAMP(p_scale, 0.1, 2.0);
	if (glyph_scale != p_scale) {
		glyph_scale = p_scale;
		_clear_cache();
	}
}

real_t VGamePadDesign::get_glyph_scale() const {
	return glyph_scale;
}

void VGamePadDesign::apply_to(Node *p_joystick, const Vector2 &p_sizes) {
	VirtualJoystick *vj = Object::cast_to<VirtualJoystick>(p_joystick);
	ERR_FAIL_NULL_MSG(vj, "VGamePadDesign::apply_to: node is not a VirtualJoystick.");
	vj->setup(get_joystick_back(), Ref<Texture>(), get_joystick_knob(), Ref<Texture>(), p_sizes);
}

void VGamePadDesign::setup_button(Node *p_button, const String &p_glyph, ButtonStyle p_style, int p_size) {
	const Ref<Texture> normal = get_button(p_glyph, p_style, false, p_size);
	const Ref<Texture> pressed = get_button(p_glyph, p_style, true, p_size);
	if (TouchScreenButton *tsb = Object::cast_to<TouchScreenButton>(p_button)) {
		tsb->set_texture(normal);
		tsb->set_texture_pressed(pressed);
	} else if (TextureButton *tb = Object::cast_to<TextureButton>(p_button)) {
		tb->set_normal_texture(normal);
		tb->set_pressed_texture(pressed);
	} else {
		ERR_FAIL_MSG("VGamePadDesign::setup_button: node is not a TouchScreenButton or TextureButton.");
	}
}

String VGamePadDesign::glyph_for_label(const String &p_label) {
	static const char *map[][2] = {
		{ "cross", "#cross" },
		{ "circle", "#circle" },
		{ "square", "#square" },
		{ "triangle", "#triangle" },
		{ "dpad up", "#up" },
		{ "dpad down", "#down" },
		{ "dpad left", "#left" },
		{ "dpad right", "#right" },
		{ "+", "#plus" },
		{ "-", "#minus" },
	};
	const String l = p_label.strip_edges().to_lower();
	for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
		if (l == map[i][0]) {
			return map[i][1];
		}
	}
	return p_label.strip_edges().to_upper();
}

String VGamePadDesign::get_joy_glyph(int p_joy_button, const String &p_device) const {
#ifdef GDEXT_CORE_ENABLED
	if (InputHelper *ih = InputHelper::get_singleton()) {
		String device = p_device;
		if (device.empty()) {
			device = ih->is_gamepad() ? ih->get_device() : ih->get_last_known_joypad_device();
		}
		if (device.empty() || device == InputHelper::DEVICE_KEYBOARD) {
			device = InputHelper::DEVICE_XBOX;
		}
		return glyph_for_label(ih->get_gamepad_button_label(device, p_joy_button));
	}
#endif
	// Without InputHelper: Xbox layout.
	static const char *xbox[16] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "BACK", "START", "L3", "R3", "#up", "#down", "#left", "#right" };
	return (p_joy_button >= 0 && p_joy_button < 16) ? String(xbox[p_joy_button]) : itos(p_joy_button);
}

Ref<Texture> VGamePadDesign::get_joy_button(int p_joy_button, ButtonStyle p_style, bool p_pressed, int p_size, const String &p_device) const {
	return get_button(get_joy_glyph(p_joy_button, p_device), p_style, p_pressed, p_size);
}

void VGamePadDesign::setup_joy_button(Node *p_button, int p_joy_button, ButtonStyle p_style, int p_size, const String &p_device) {
	setup_button(p_button, get_joy_glyph(p_joy_button, p_device), p_style, p_size);
}

bool VGamePadDesign::has_gamepad() const {
	return Input::get_singleton() && Input::get_singleton()->get_connected_joypads().size() > 0;
}

VGamePadAutoHide *VGamePadDesign::attach_auto_hide(Node *p_overlay, int p_mode) {
	ERR_FAIL_NULL_V(p_overlay, nullptr);
	VGamePadAutoHide *guard = memnew(VGamePadAutoHide);
	guard->set_name("VGamePadAutoHide");
	guard->set_mode(VGamePadAutoHide::Mode(p_mode));
	p_overlay->add_child(guard);
	return guard;
}

void VGamePadDesign::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_joystick_back"), &VGamePadDesign::get_joystick_back);
	ClassDB::bind_method(D_METHOD("get_joystick_knob"), &VGamePadDesign::get_joystick_knob);
	ClassDB::bind_method(D_METHOD("get_dpad", "direction"), &VGamePadDesign::get_dpad, DEFVAL(DPAD_NONE));
	ClassDB::bind_method(D_METHOD("get_dpad_decor"), &VGamePadDesign::get_dpad_decor);
	ClassDB::bind_method(D_METHOD("get_button_template", "style", "pressed"), &VGamePadDesign::get_button_template, DEFVAL(BUTTON_STYLE_1), DEFVAL(false));

	ClassDB::bind_method(D_METHOD("get_button", "glyph", "style", "pressed", "size"), &VGamePadDesign::get_button, DEFVAL(BUTTON_STYLE_1), DEFVAL(false), DEFVAL(0));
	ClassDB::bind_method(D_METHOD("get_icon_button", "icon", "style", "pressed", "size"), &VGamePadDesign::get_icon_button, DEFVAL(BUTTON_STYLE_1), DEFVAL(false), DEFVAL(0));
	ClassDB::bind_method(D_METHOD("make_button_image", "glyph", "style", "pressed", "size"), &VGamePadDesign::make_button_image, DEFVAL(BUTTON_STYLE_1), DEFVAL(false), DEFVAL(0));
	ClassDB::bind_method(D_METHOD("make_icon_button_image", "icon", "style", "pressed", "size"), &VGamePadDesign::make_icon_button_image, DEFVAL(BUTTON_STYLE_1), DEFVAL(false), DEFVAL(0));
	ClassDB::bind_method(D_METHOD("get_glyph_names"), &VGamePadDesign::_get_glyph_names);

	ClassDB::bind_method(D_METHOD("set_design_set", "set"), &VGamePadDesign::set_design_set);
	ClassDB::bind_method(D_METHOD("get_design_set"), &VGamePadDesign::get_design_set);
	ClassDB::bind_method(D_METHOD("set_glyph_effect", "effect"), &VGamePadDesign::set_glyph_effect);
	ClassDB::bind_method(D_METHOD("get_glyph_effect"), &VGamePadDesign::get_glyph_effect);
	ClassDB::bind_method(D_METHOD("set_glyph_color", "color"), &VGamePadDesign::set_glyph_color);
	ClassDB::bind_method(D_METHOD("get_glyph_color"), &VGamePadDesign::get_glyph_color);
	ClassDB::bind_method(D_METHOD("set_glyph_scale", "scale"), &VGamePadDesign::set_glyph_scale);
	ClassDB::bind_method(D_METHOD("get_glyph_scale"), &VGamePadDesign::get_glyph_scale);

	ClassDB::bind_method(D_METHOD("apply_to", "virtual_joystick", "sizes"), &VGamePadDesign::apply_to, DEFVAL(Vector2(-1, -1)));
	ClassDB::bind_method(D_METHOD("setup_button", "button", "glyph", "style", "size"), &VGamePadDesign::setup_button, DEFVAL(BUTTON_STYLE_1), DEFVAL(0));
	ClassDB::bind_method(D_METHOD("has_gamepad"), &VGamePadDesign::has_gamepad);
	ClassDB::bind_method(D_METHOD("glyph_for_label", "label"), &VGamePadDesign::_glyph_for_label);
	ClassDB::bind_method(D_METHOD("get_joy_glyph", "joy_button", "device"), &VGamePadDesign::get_joy_glyph, DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("get_joy_button", "joy_button", "style", "pressed", "size", "device"), &VGamePadDesign::get_joy_button, DEFVAL(BUTTON_STYLE_1), DEFVAL(false), DEFVAL(0), DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("setup_joy_button", "button", "joy_button", "style", "size", "device"), &VGamePadDesign::setup_joy_button, DEFVAL(BUTTON_STYLE_1), DEFVAL(0), DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("attach_auto_hide", "overlay", "mode"), &VGamePadDesign::attach_auto_hide, DEFVAL(VGamePadAutoHide::MODE_HIDE_WHEN_CONNECTED));

	ADD_PROPERTY(PropertyInfo(Variant::INT, "design_set", PROPERTY_HINT_ENUM, "Set1"), "set_design_set", "get_design_set");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "glyph_effect", PROPERTY_HINT_ENUM, "Engraved,Embossed,Printed,Bevel,Neon,Gold,Carved,Outline"), "set_glyph_effect", "get_glyph_effect");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "glyph_color"), "set_glyph_color", "get_glyph_color");
	ADD_PROPERTY(PropertyInfo(Variant::REAL, "glyph_scale", PROPERTY_HINT_RANGE, "0.1,2,0.01"), "set_glyph_scale", "get_glyph_scale");

	BIND_ENUM_CONSTANT(DESIGN_SET1);
	BIND_ENUM_CONSTANT(BUTTON_STYLE_1);
	BIND_ENUM_CONSTANT(BUTTON_STYLE_2);
	BIND_ENUM_CONSTANT(GLYPH_ENGRAVED);
	BIND_ENUM_CONSTANT(GLYPH_EMBOSSED);
	BIND_ENUM_CONSTANT(GLYPH_PRINTED);
	BIND_ENUM_CONSTANT(GLYPH_BEVEL);
	BIND_ENUM_CONSTANT(GLYPH_NEON);
	BIND_ENUM_CONSTANT(GLYPH_GOLD);
	BIND_ENUM_CONSTANT(GLYPH_CARVED);
	BIND_ENUM_CONSTANT(GLYPH_OUTLINE);
	BIND_ENUM_CONSTANT(DPAD_NONE);
	BIND_ENUM_CONSTANT(DPAD_UP);
	BIND_ENUM_CONSTANT(DPAD_DOWN);
	BIND_ENUM_CONSTANT(DPAD_LEFT);
	BIND_ENUM_CONSTANT(DPAD_RIGHT);
	BIND_ENUM_CONSTANT(DPAD_UP_LEFT);
	BIND_ENUM_CONSTANT(DPAD_UP_RIGHT);
	BIND_ENUM_CONSTANT(DPAD_DOWN_LEFT);
	BIND_ENUM_CONSTANT(DPAD_DOWN_RIGHT);
}

VGamePadDesign::VGamePadDesign() {
	current_set = DESIGN_SET1;
	glyph_effect = GLYPH_PRINTED;
	glyph_color = Color(0, 0, 0, 0);
	glyph_scale = 1;
}

// VGamePadAutoHide

bool VGamePadAutoHide::_ignored(int p_device) const {
	if (ignored_devices.size() == 0 || !Input::get_singleton()) {
		return false;
	}
	const String name = Input::get_singleton()->get_joy_name(p_device).to_lower();
	PoolStringArray::Read r = ignored_devices.read();
	for (int i = 0; i < ignored_devices.size(); i++) {
		const String pattern = r[i].strip_edges().to_lower();
		if (!pattern.empty() && name.find(pattern) != -1) {
			return true;
		}
	}
	return false;
}

void VGamePadAutoHide::_update() {
	bool hide = false;
	switch (mode) {
		case MODE_DISABLED:
			break;
		case MODE_HIDE_WHEN_CONNECTED:
			hide = !pads.empty();
			break;
		case MODE_HIDE_ON_PAD_INPUT:
			hide = pad_used;
			break;
	}
	if (hide == hidden) {
		return;
	}
	hidden = hide;
	if (CanvasItem *target = Object::cast_to<CanvasItem>(get_node_or_null(target_path))) {
		target->set_visible(!hide);
	}
	emit_signal("overlay_visibility_changed", !hide);
}

void VGamePadAutoHide::refresh() {
	const bool was = !pads.empty();
	pads.clear();
	if (Input::get_singleton()) {
		const Array devices = Input::get_singleton()->get_connected_joypads();
		for (int i = 0; i < devices.size(); i++) {
			if (!_ignored(devices[i])) {
				pads.insert(devices[i]);
			}
		}
	}
	if (pads.empty()) {
		pad_used = false;
	}
	if (was != !pads.empty()) {
		emit_signal("gamepad_presence_changed", !pads.empty());
	}
	_update();
}

void VGamePadAutoHide::_joy_connection_changed(int p_device, bool p_connected) {
	const bool was = !pads.empty();
	if (p_connected && !_ignored(p_device)) {
		pads.insert(p_device);
	} else {
		pads.erase(p_device);
	}
	if (pads.empty()) {
		pad_used = false;
	}
	if (was != !pads.empty()) {
		emit_signal("gamepad_presence_changed", !pads.empty());
	}
	_update();
}

void VGamePadAutoHide::handle_event(const Ref<InputEvent> &p_event) {
	if (mode != MODE_HIDE_ON_PAD_INPUT || p_event.is_null()) {
		return;
	}
	Ref<InputEventJoypadButton> jb = p_event;
	Ref<InputEventJoypadMotion> jm = p_event;
	Ref<InputEventScreenTouch> st = p_event;
	if (jb.is_valid() && jb->is_pressed() && !_ignored(jb->get_device())) {
		pad_used = true;
	} else if (jm.is_valid() && Math::abs(jm->get_axis_value()) >= axis_threshold && !_ignored(jm->get_device())) {
		pad_used = true;
	} else if (st.is_valid() && st->is_pressed()) {
		pad_used = false;
	} else {
		return;
	}
	_update();
}

void VGamePadAutoHide::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			if (Input::get_singleton() && !Input::get_singleton()->is_connected("joy_connection_changed", this, "_joy_connection_changed")) {
				Input::get_singleton()->connect("joy_connection_changed", this, "_joy_connection_changed");
			}
			set_process_input(true);
			refresh();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (Input::get_singleton() && Input::get_singleton()->is_connected("joy_connection_changed", this, "_joy_connection_changed")) {
				Input::get_singleton()->disconnect("joy_connection_changed", this, "_joy_connection_changed");
			}
		} break;
	}
}

void VGamePadAutoHide::set_mode(Mode p_mode) {
	mode = p_mode;
	if (mode != MODE_HIDE_ON_PAD_INPUT) {
		pad_used = false;
	}
	_update();
}

VGamePadAutoHide::Mode VGamePadAutoHide::get_mode() const {
	return mode;
}

void VGamePadAutoHide::set_target_path(const NodePath &p_path) {
	target_path = p_path;
}

NodePath VGamePadAutoHide::get_target_path() const {
	return target_path;
}

void VGamePadAutoHide::set_ignored_devices(const PoolStringArray &p_names) {
	ignored_devices = p_names;
	if (is_inside_tree()) {
		refresh();
	}
}

PoolStringArray VGamePadAutoHide::get_ignored_devices() const {
	return ignored_devices;
}

void VGamePadAutoHide::set_axis_threshold(real_t p_threshold) {
	axis_threshold = CLAMP(p_threshold, 0.0, 1.0);
}

real_t VGamePadAutoHide::get_axis_threshold() const {
	return axis_threshold;
}

bool VGamePadAutoHide::is_gamepad_present() const {
	return !pads.empty();
}

bool VGamePadAutoHide::is_overlay_hidden() const {
	return hidden;
}

void VGamePadAutoHide::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_mode", "mode"), &VGamePadAutoHide::set_mode);
	ClassDB::bind_method(D_METHOD("get_mode"), &VGamePadAutoHide::get_mode);
	ClassDB::bind_method(D_METHOD("set_target_path", "path"), &VGamePadAutoHide::set_target_path);
	ClassDB::bind_method(D_METHOD("get_target_path"), &VGamePadAutoHide::get_target_path);
	ClassDB::bind_method(D_METHOD("set_ignored_devices", "names"), &VGamePadAutoHide::set_ignored_devices);
	ClassDB::bind_method(D_METHOD("get_ignored_devices"), &VGamePadAutoHide::get_ignored_devices);
	ClassDB::bind_method(D_METHOD("set_axis_threshold", "threshold"), &VGamePadAutoHide::set_axis_threshold);
	ClassDB::bind_method(D_METHOD("get_axis_threshold"), &VGamePadAutoHide::get_axis_threshold);
	ClassDB::bind_method(D_METHOD("refresh"), &VGamePadAutoHide::refresh);
	ClassDB::bind_method(D_METHOD("is_gamepad_present"), &VGamePadAutoHide::is_gamepad_present);
	ClassDB::bind_method(D_METHOD("is_overlay_hidden"), &VGamePadAutoHide::is_overlay_hidden);
	ClassDB::bind_method(D_METHOD("_joy_connection_changed", "device", "connected"), &VGamePadAutoHide::_joy_connection_changed);
	ClassDB::bind_method(D_METHOD("_input", "event"), &VGamePadAutoHide::handle_event);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "mode", PROPERTY_HINT_ENUM, "Disabled,Hide When Connected,Hide On Pad Input"), "set_mode", "get_mode");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "target_path"), "set_target_path", "get_target_path");
	ADD_PROPERTY(PropertyInfo(Variant::POOL_STRING_ARRAY, "ignored_devices"), "set_ignored_devices", "get_ignored_devices");
	ADD_PROPERTY(PropertyInfo(Variant::REAL, "axis_threshold", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_axis_threshold", "get_axis_threshold");

	ADD_SIGNAL(MethodInfo("gamepad_presence_changed", PropertyInfo(Variant::BOOL, "present")));
	ADD_SIGNAL(MethodInfo("overlay_visibility_changed", PropertyInfo(Variant::BOOL, "visible")));

	BIND_ENUM_CONSTANT(MODE_DISABLED);
	BIND_ENUM_CONSTANT(MODE_HIDE_WHEN_CONNECTED);
	BIND_ENUM_CONSTANT(MODE_HIDE_ON_PAD_INPUT);
}

VGamePadAutoHide::VGamePadAutoHide() {
	mode = MODE_HIDE_WHEN_CONNECTED;
	target_path = NodePath("..");
	axis_threshold = 0.5;
	pad_used = false;
	hidden = false;
}

// ============================================================
// Doctests
// ============================================================

#ifdef DOCTEST

#include "scene/gui/control.h"
#include <string>

static Vector2 _centroid(const Vector<float> &p_mask, int p_size, float *r_total = nullptr) {
	double sx = 0, sy = 0, t = 0;
	for (int y = 0; y < p_size; y++) {
		for (int x = 0; x < p_size; x++) {
			const float v = p_mask[y * p_size + x];
			sx += v * (x + 0.5);
			sy += v * (y + 0.5);
			t += v;
		}
	}
	if (r_total) {
		*r_total = t;
	}
	return t > 0 ? Vector2(sx / t, sy / t) : Vector2();
}

TEST_SUITE("vgamepaddesign") {
	TEST_CASE("[VGamePadDesign] embedded textures load") {
		Ref<VGamePadDesign> d = memnew(VGamePadDesign);
		CHECK(d->get_joystick_back().is_valid());
		CHECK(d->get_joystick_knob().is_valid());
		CHECK(d->get_dpad_decor().is_valid());
		for (int i = 0; i < VGamePadDesign::DPAD_MAX; i++) {
			CHECK(d->get_dpad(VGamePadDesign::DPadDirection(i)).is_valid());
		}
		CHECK(d->get_button_template(VGamePadDesign::BUTTON_STYLE_1, false)->get_width() == 83);
		CHECK(d->get_button_template(VGamePadDesign::BUTTON_STYLE_1, true)->get_width() == 83);
		CHECK(d->get_button_template(VGamePadDesign::BUTTON_STYLE_2, false)->get_width() == 256);
		CHECK(d->get_button_template(VGamePadDesign::BUTTON_STYLE_2, true)->get_width() == 256);
		CHECK(d->get_joystick_back() == d->get_joystick_back()); // cached
	}

	TEST_CASE("[VGamePadDesign] glyph mask table") {
		const PoolStringArray names = VGamePadDesign::get_glyph_names();
		CHECK(names.size() >= 73);
		const char *expected[] = { "A", "B", "C", "D", "X", "Y", "Z", "0", "9", "LB", "RT", "ZL", "START", "SELECT",
			"#cross", "#circle", "#square", "#triangle", "#up", "#down", "#left", "#right", "#plus", "#minus", "#menu", "#home" };
		for (const char *n : expected) {
			Ref<Image> m = VGamePadDesign::get_glyph_mask(n);
			REQUIRE_MESSAGE(m.is_valid(), n);
			CHECK(m->get_width() == 128);
			CHECK(m->get_height() == 128);
			CHECK(m->get_format() == Image::FORMAT_L8);
			CHECK(m->detect_alpha() == Image::ALPHA_NONE);
		}
		CHECK(VGamePadDesign::get_glyph_mask("nope").is_null());
	}

	TEST_CASE("[VGamePadDesign] labels: exact, upper-cased, composed, empty") {
		CHECK(VGamePadDesign::make_glyph_mask_image("lb")->get_width() == 128); // exact "LB"
		Ref<Image> ab = VGamePadDesign::make_glyph_mask_image("AB");
		REQUIRE(ab.is_valid());
		CHECK(ab->get_height() == 128);
		CHECK(ab->get_width() > 128); // two trimmed letters + gap
		Ref<Image> spaced = VGamePadDesign::make_glyph_mask_image(" A B ");
		REQUIRE(spaced.is_valid());
		CHECK(spaced->get_width() > ab->get_width()); // inner space kept, outer trimmed
		CHECK(VGamePadDesign::make_glyph_mask_image("").is_null());
		CHECK(VGamePadDesign::make_glyph_mask_image("@@").is_null());
		CHECK(VGamePadDesign::make_glyph_mask_image("#").is_null());
	}

	TEST_CASE("[VGamePadDesign] measured faces are sane") {
		for (int s = 0; s < VGamePadDesign::BUTTON_STYLE_MAX; s++) {
			for (int pr = 0; pr < 2; pr++) {
				const VGamePadDesign::Face f = VGamePadDesign::get_face(VGamePadDesign::ButtonStyle(s), pr);
				CHECK(Math::abs(f.cx - 0.5) < 0.03);
				CHECK(Math::abs(f.cy - 0.5) < 0.03);
				CHECK(f.radius > 0.25);
				CHECK(f.radius < 0.45);
			}
			// one layout radius: a glyph does not change size when pressed
			CHECK(VGamePadDesign::get_face(VGamePadDesign::ButtonStyle(s), false).radius == VGamePadDesign::get_face(VGamePadDesign::ButtonStyle(s), true).radius);
		}
		// button1: the face ring is centred in the 83 px canvas (measured 41.5 +- 0.4)
		const VGamePadDesign::Face b1 = VGamePadDesign::get_face(VGamePadDesign::BUTTON_STYLE_1);
		CHECK(Math::abs(b1.cx * 83 - 41.5) < 0.5);
		CHECK(Math::abs(b1.cy * 83 - 41.5) < 0.5);
	}

	TEST_CASE("[VGamePadDesign] the ink of every glyph is centred on the face, sub-pixel") {
		// Regression: masks were placed by their 128 px box rounded to whole pixels
		// and the face table was off by about a pixel.
		Ref<VGamePadDesign> d = memnew(VGamePadDesign);
		const char *glyphs[] = { "A", "B", "X", "Y", "Q", "J", "1", "LB", "ZR", "START", "SELECT", "JUMP", "Fire it", "#cross", "#circle", "#square", "#triangle", "#up", "#left", "#minus", "#menu" };
		for (int s = 0; s < VGamePadDesign::BUTTON_STYLE_MAX; s++) {
			const VGamePadDesign::ButtonStyle style = VGamePadDesign::ButtonStyle(s);
			for (int size : { 83, 200 }) {
				for (int pr = 0; pr < 2; pr++) {
					const VGamePadDesign::Face f = VGamePadDesign::get_face(style, pr);
					const real_t tx = f.cx * size;
					const real_t ty = f.cy * size + (pr ? 0.03 * f.radius * size : 0);
					for (const char *g : glyphs) {
						const Vector<float> m = d->make_glyph_mask(g, style, pr, size);
						REQUIRE(m.size() == size * size);
						// coverage-weighted extent: the ink box with anti-aliased edges counted fractionally
						double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
						for (int y = 0; y < size; y++) {
							for (int x = 0; x < size; x++) {
								const float v = m[y * size + x];
								if (v >= 0.5) {
									x0 = MIN(x0, (double)x);
									x1 = MAX(x1, (double)x + 1);
									y0 = MIN(y0, (double)y);
									y1 = MAX(y1, (double)y + 1);
								}
							}
						}
						const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
						CHECK_MESSAGE(Math::abs(cx - tx) <= 0.75, std::string(g) << " style " << s << " size " << size << " pressed " << pr << " dx " << (cx - tx));
						CHECK_MESSAGE(Math::abs(cy - ty) <= 0.75, std::string(g) << " style " << s << " size " << size << " pressed " << pr << " dy " << (cy - ty));
						// ink stays inside the face
						for (int y = 0; y < size; y++) {
							for (int x = 0; x < size; x++) {
								if (m[y * size + x] > 0.02 && Vector2(x + 0.5, y + 0.5).distance_to(Vector2(tx, ty)) >= f.radius * size) {
									FAIL_CHECK(g << " leaves the face at " << x << "," << y);
									x = y = size; // one report per glyph
								}
							}
						}
					}
				}
			}
		}
	}

	TEST_CASE("[VGamePadDesign] composed labels share one baseline") {
		// Regression: each letter mask is centred on its own ink, so composing put a Q
		// (tail below the baseline) 7 px higher than its neighbours.
		Ref<Image> m = VGamePadDesign::make_glyph_mask_image("HQH");
		REQUIRE(m.is_valid());
		Ref<Image> h = VGamePadDesign::get_glyph_mask("H");
		const int w = m->get_width();
		PoolByteArray::Read r = m->get_data().read();
		// top ink row of the first H columns and of the middle (Q) columns
		auto top = [&](int c0, int c1) {
			for (int y = 0; y < m->get_height(); y++) {
				for (int x = c0; x < c1; x++) {
					if (r[y * w + x] > 127) {
						return y;
					}
				}
			}
			return -1;
		};
		const int third = w / 3;
		const int th = top(0, third / 2), tq = top(third + third / 4, 2 * third - third / 4);
		CHECK(th >= 0);
		CHECK(Math::abs(th - tq) <= 2); // Q's bowl overshoots the cap line by a pixel or so
		CHECK(h.is_valid());
	}

	TEST_CASE("[VGamePadDesign] button image keeps the template outside the glyph") {
		Ref<VGamePadDesign> d = memnew(VGamePadDesign);
		for (int e = 0; e < VGamePadDesign::GLYPH_EFFECT_MAX; e++) {
			d->set_glyph_effect(VGamePadDesign::GlyphEffect(e));
			Ref<Image> plain = d->make_button_image("", VGamePadDesign::BUTTON_STYLE_2);
			Ref<Image> a = d->make_button_image("A", VGamePadDesign::BUTTON_STYLE_2);
			REQUIRE(a.is_valid());
			CHECK(a->get_width() == 256);
			const VGamePadDesign::Face f = VGamePadDesign::get_face(VGamePadDesign::BUTTON_STYLE_2);
			plain->lock();
			a->lock();
			int changed = 0, outside = 0;
			// glows and shadows of the liblfx looks may reach a little past the face
			const real_t limit = f.radius * 256 * (e >= VGamePadDesign::GLYPH_BEVEL ? 1.15 : 1.0);
			for (int y = 0; y < 256; y++) {
				for (int x = 0; x < 256; x++) {
					const bool diff = plain->get_pixel(x, y) != a->get_pixel(x, y);
					changed += diff;
					if (diff && Vector2(x + 0.5, y + 0.5).distance_to(Vector2(f.cx, f.cy) * 256) > limit) {
						outside++;
					}
				}
			}
			a->unlock();
			plain->unlock();
			CHECK_MESSAGE(changed > 200, "effect " << e);
			CHECK_MESSAGE(outside == 0, "effect " << e << " outside " << outside);
		}
	}

	TEST_CASE("[VGamePadDesign] size, colour and cache") {
		Ref<VGamePadDesign> d = memnew(VGamePadDesign);
		Ref<Image> big = d->make_button_image("B", VGamePadDesign::BUTTON_STYLE_1, false, 160);
		CHECK(big->get_width() == 160);
		CHECK(big->get_height() == 160);

		d->set_glyph_color(Color(0, 1, 0));
		Ref<Image> green = d->make_button_image("#square", VGamePadDesign::BUTTON_STYLE_2);
		const Vector<float> m = d->make_glyph_mask("#square", VGamePadDesign::BUTTON_STYLE_2, false, 256);
		int best = 0;
		for (int i = 1; i < m.size(); i++) {
			best = m[i] > m[best] ? i : best;
		}
		green->lock();
		const Color c = green->get_pixel(best % 256, best / 256);
		green->unlock();
		CHECK(c.g > 0.95);
		CHECK(c.r < 0.05);

		Ref<Texture> t1 = d->get_button("X");
		CHECK(t1 == d->get_button("X"));
		CHECK(t1 != d->get_button("X", VGamePadDesign::BUTTON_STYLE_1, true));
		d->set_glyph_effect(VGamePadDesign::GLYPH_ENGRAVED);
		CHECK(t1 != d->get_button("X")); // cache invalidated
	}

	TEST_CASE("[VGamePadDesign] icon button uses the icon alpha as mask") {
		Ref<VGamePadDesign> d = memnew(VGamePadDesign);
		Ref<Image> icon;
		icon.instance();
		icon->create(32, 32, false, Image::FORMAT_RGBA8);
		icon->fill(Color(1, 1, 1, 1));
		Ref<Image> plain = d->make_button_image("");
		Ref<Image> b = d->make_icon_button_image(icon);
		CHECK(b->get_width() == plain->get_width());
		CHECK(b->get_data().size() == plain->get_data().size());
		CHECK(memcmp(b->get_data().read().ptr(), plain->get_data().read().ptr(), b->get_data().size()) != 0);
	}

	TEST_CASE("[VGamePadDesign] setup_button sets normal and pressed textures") {
		Ref<VGamePadDesign> d = memnew(VGamePadDesign);
		TouchScreenButton *tsb = memnew(TouchScreenButton);
		d->setup_button(tsb, "Y", VGamePadDesign::BUTTON_STYLE_2, 128);
		CHECK(tsb->get_texture().is_valid());
		CHECK(tsb->get_texture_pressed().is_valid());
		CHECK(tsb->get_texture() != tsb->get_texture_pressed());
		CHECK(tsb->get_texture()->get_width() == 128);
		memdelete(tsb);
		TextureButton *tb = memnew(TextureButton);
		d->setup_button(tb, "#triangle");
		CHECK(tb->get_normal_texture().is_valid());
		CHECK(tb->get_pressed_texture().is_valid());
		memdelete(tb);
	}

	TEST_CASE("[VGamePadDesign] InputHelper labels map to glyphs") {
		CHECK(VGamePadDesign::glyph_for_label("Cross") == "#cross");
		CHECK(VGamePadDesign::glyph_for_label("DPad Left") == "#left");
		CHECK(VGamePadDesign::glyph_for_label("+") == "#plus");
		CHECK(VGamePadDesign::glyph_for_label("Start") == "START");
		Ref<VGamePadDesign> d = memnew(VGamePadDesign);
		const char *devices[] = { "xbox", "playstation", "switch", "steamdeck", "generic" };
		for (const char *dev : devices) {
			for (int b = 0; b < 16; b++) {
				const String g = d->get_joy_glyph(b, dev);
				CHECK_MESSAGE(VGamePadDesign::make_glyph_mask_image(g).is_valid(), (String(dev) + " " + itos(b) + " -> " + g).utf8().get_data());
				if (g.begins_with("#")) {
					CHECK_MESSAGE(VGamePadDesign::get_glyph_mask(g).is_valid(), g.utf8().get_data()); // a symbol, not composed text
				}
			}
		}
#ifdef GDEXT_CORE_ENABLED
		// InputHelper's own tests construct and destroy instances, which clears the
		// singleton; provide one for this test if needed.
		InputHelper *own = InputHelper::get_singleton() ? nullptr : memnew(InputHelper);
		CHECK(d->get_joy_glyph(0, "playstation") == "#cross");
		CHECK(d->get_joy_glyph(3, "playstation") == "#triangle");
		CHECK(d->get_joy_glyph(0, "switch") == "B");
		CHECK(d->get_joy_glyph(7, "switch") == "ZR");
		CHECK(d->get_joy_glyph(9, "playstation") == "OPTIONS");
		if (own) {
			memdelete(own);
		}
#endif
		CHECK(d->get_joy_glyph(0, "xbox") == "A");
		CHECK(d->get_joy_glyph(4, "xbox") == "LB");
		CHECK(d->get_joy_glyph(12, "xbox") == "#up");
		CHECK(d->get_joy_button(1, VGamePadDesign::BUTTON_STYLE_2, false, 96)->get_width() == 96);
	}

	TEST_CASE("[VGamePadAutoHide] hides the overlay while a pad is connected") {
		Control *overlay = memnew(Control);
		VGamePadAutoHide *h = memnew(VGamePadAutoHide);
		overlay->add_child(h);
		CHECK(overlay->is_visible());
		h->_joy_connection_changed(3, true);
		CHECK(h->is_gamepad_present());
		CHECK(!overlay->is_visible());
		h->_joy_connection_changed(4, true);
		h->_joy_connection_changed(3, false);
		CHECK(!overlay->is_visible()); // one pad still there
		h->_joy_connection_changed(4, false);
		CHECK(!h->is_gamepad_present());
		CHECK(overlay->is_visible());

		h->set_mode(VGamePadAutoHide::MODE_DISABLED);
		h->_joy_connection_changed(3, true);
		CHECK(overlay->is_visible());
		h->set_mode(VGamePadAutoHide::MODE_HIDE_WHEN_CONNECTED);
		CHECK(!overlay->is_visible()); // mode change applies at once
		memdelete(overlay);
	}

	TEST_CASE("[VGamePadAutoHide] on pad input: pad hides, touch shows") {
		Control *overlay = memnew(Control);
		VGamePadAutoHide *h = memnew(VGamePadAutoHide);
		overlay->add_child(h);
		h->set_mode(VGamePadAutoHide::MODE_HIDE_ON_PAD_INPUT);
		h->_joy_connection_changed(0, true);
		CHECK(overlay->is_visible()); // connected but unused

		Ref<InputEventJoypadMotion> small;
		small.instance();
		small->set_axis_value(0.2);
		h->handle_event(small);
		CHECK(overlay->is_visible()); // stick noise below threshold

		Ref<InputEventJoypadButton> jb;
		jb.instance();
		jb->set_pressed(true);
		h->handle_event(jb);
		CHECK(!overlay->is_visible());

		Ref<InputEventScreenTouch> st;
		st.instance();
		st->set_pressed(true);
		h->handle_event(st);
		CHECK(overlay->is_visible());

		Ref<InputEventJoypadMotion> big;
		big.instance();
		big->set_axis_value(-0.9);
		h->handle_event(big);
		CHECK(!overlay->is_visible());
		h->_joy_connection_changed(0, false); // last pad gone
		CHECK(overlay->is_visible());
		memdelete(overlay);
	}

	TEST_CASE("[VGamePadAutoHide] empty ignore patterns match nothing") {
		Control *overlay = memnew(Control);
		VGamePadAutoHide *h = memnew(VGamePadAutoHide);
		overlay->add_child(h);
		PoolStringArray ignored;
		ignored.push_back("");
		ignored.push_back("  ");
		h->set_ignored_devices(ignored);
		h->_joy_connection_changed(1, true);
		CHECK(!overlay->is_visible());
		memdelete(overlay);
	}
}

#endif // DOCTEST
