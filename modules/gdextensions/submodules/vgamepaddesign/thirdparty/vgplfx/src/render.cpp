// Layer-style compositing of a rasterised label. Port of photocraft compose/effects
// (paint.rs shadow/glow maps, bevel.rs satin map, composite.rs composite_with_effects).
//
// Differences from photocraft, by design:
// - Gradient overlays and gradient strokes can be laid out per glyph (GradientScope::Glyph):
//   each pixel takes the frame of the glyph that owns it (Raster::owners).
// - Bevel & Emboss is not implemented yet (reported as a warning).
#include <algorithm>
#include <memory>

#include "internal.h"
#include "vgplfx/render.h"

namespace vgplfx {

using namespace core;

namespace core {

void offset(float angle, float distance, float &dx, float &dy) {
	const float a = angle * float(M_PI) / 180.0f;
	dx = std::round(-std::cos(a) * distance);
	dy = std::round(std::sin(a) * distance);
}

void spread_split(float size, float spread, float &r, float &bw) {
	r = std::round(size * spread);
	bw = size * (1.0f - spread);
}

void noise(Map &m, float amount, int x0, int y0) {
	if (!std::isfinite(amount) || amount <= 0.0f)
		return;
	for (int y = 0; y < m.h; ++y) {
		for (int x = 0; x < m.w; ++x) {
			float &v = m.v[size_t(y) * m.w + x];
			if (v <= 0.0f)
				continue;
			const float n = hash_noise(long(x0 + x), long(y0 + y));
			if (v >= 0.95f) {
				v = clamp01(v * (1.0f + (n - 0.5f) * 2.0f * amount));
				continue;
			}
			const float kill = std::min(amount * (1.0f - v) * (0.22f + 0.024f / v), 1.0f);
			v = n < kill ? 0.0f : clamp01(v * (1.0f + 2.0f * amount * n));
		}
	}
}

} // namespace core

namespace {

// ---------------------------------------------------------------------------------------------
// Effect maps
// ---------------------------------------------------------------------------------------------

float aa_shift(bool on, const Contour *c, float size, float spread) {
	float r, bw;
	spread_split(size, spread, r, bw);
	return (on && anti_aliased_contour(c) && r <= 0.0f && bw > 1.0f) ? -1.0f / 3.0f : 0.0f;
}

Map invert(const Map &s) {
	Map m = s;
	for (float &v : m.v)
		v = 1.0f - v;
	return m;
}

Map shadow_map(const Map &shape, const Effect &e, bool inner, int ox, int oy) {
	float dx, dy;
	offset(e.angle, e.distance, dx, dy);
	const float aa = aa_shift(e.anti_alias, e.contour.get(), e.size, e.spread);
	Map m = shifted(inner ? invert(shape) : shape, dx + aa, dy + aa, inner ? 1.0f : 0.0f);
	float r, bw;
	spread_split(e.size, e.spread, r, bw);
	m = dilate(m, r);
	if (inner && e.size == 1.0f && e.spread == 0.0f)
		size_one_blur(m);
	else
		blur(m, bw);
	apply_lut(m, contour_lut(e.contour.get()));
	noise(m, e.noise, ox, oy);
	if (inner)
		for (size_t i = 0; i < m.v.size(); ++i)
			m.v[i] *= shape.v[i];
	return m;
}

float softer_full_coverage(float bw) {
	int r;
	std::vector<float> t;
	tent_kernel(bw, r, t);
	if (r < 1)
		return 0.0f;
	auto at = [&](int i) { return (i >= 0 && size_t(i) < t.size()) ? t[size_t(i)] : 0.0f; };
	return at(r) * at(2 * r - 1);
}

std::vector<float> glow_lut(const Effect &g, bool inner) {
	const bool linear = !g.contour || g.contour->is_linear();
	const bool softer_edge = linear && !g.precise && !g.source_center && g.spread == 0.0f;
	if (softer_edge && !inner) {
		// softer_edge_lut
		const float range = std::isfinite(g.range) ? clampf(g.range, 0.01f, 1.0f) : 1.0f;
		const float levels = std::round(range * 255.0f) / 255.0f;
		float end, next, floor_ = 0.0f;
		if (box_end_taps(g.size, end, next) && end < 0.999f * next)
			floor_ = end * end;
		const float full = levels * (1.0f - floor_);
		std::vector<float> l(static_cast<size_t>(LUT_SIZE));
		for (int k = 0; k < LUT_SIZE; ++k)
			l[size_t(k)] = clamp01((float(k) / float(LUT_SIZE - 1) - floor_) / full);
		return l;
	}
	if (softer_edge && g.size == 10.0f && std::fabs(g.range - 0.01f) < 1e-6f) {
		int r;
		std::vector<float> t;
		tent_kernel(g.size, r, t);
		const float end = t.empty() ? 0.0f : t.back();
		const float full = g.range + 0.75f * end;
		std::vector<float> l(static_cast<size_t>(LUT_SIZE));
		for (int k = 0; k < LUT_SIZE; ++k)
			l[size_t(k)] = clamp01((float(k) / float(LUT_SIZE - 1) - end) / full);
		return l;
	}
	return ranged_lut(g.contour.get(), g.range);
}

std::vector<float> glow_paint_lut(const Effect &g, bool inner) {
	std::vector<float> lut = glow_lut(g, inner);
	if (inner || !g.contour || g.contour->is_linear() || lut.empty())
		return lut;
	const float range = std::isfinite(g.range) ? clampf(g.range, 0.01f, 1.0f) : 1.0f;
	float r, bw;
	spread_split(g.size, g.spread, r, bw);
	const float full = g.precise ? 0.12f : softer_full_coverage(bw);
	const float steps = float(LUT_SIZE - 1);
	const float per = steps / std::max(std::floor(full * steps), 1.0f);
	std::vector<float> out(static_cast<size_t>(LUT_SIZE));
	for (int k = 0; k < LUT_SIZE; ++k) {
		const float v = float(k) / steps;
		const float c = lut_at(lut, v);
		const float linear = std::min(v / range, 1.0f);
		float edge = v == 0.0f ? 0.0f : per * v;
		edge = std::isfinite(edge) ? clamp01(edge) : 1.0f;
		out[size_t(k)] = std::min(c, std::max(edge, linear));
	}
	return out;
}

Map glow_map(const Map &shape, const Effect &g, bool inner, int ox, int oy) {
	Map src = inner ? invert(shape) : shape;
	Map m;
	if (!g.precise && inner && !g.source_center && g.size == 1.0f && g.spread == 0.0f) {
		m = src;
		size_one_blur(m);
	} else if (g.precise) {
		const std::vector<float> d = inner ? dist_inside(shape) : dist_outside_by(src, Metric::Euclidean);
		const float solid = g.size * g.spread;
		const float soft = std::max(g.size + 1.0f - solid, 1e-3f);
		m = Map(shape.w, shape.h, 0.0f);
		for (size_t i = 0; i < m.v.size(); ++i) {
			const float dd = d[i] + 0.5f;
			m.v[i] = dd <= solid ? 1.0f : 0.5f * clamp01(1.0f - (dd - solid) / soft);
		}
	} else {
		float r, bw;
		spread_split(g.size, g.spread, r, bw);
		m = dilate(src, r);
		if (!inner && g.size == 1.0f && g.spread == 0.0f)
			size_one_blur(m);
		else
			blur(m, bw);
	}
	apply_lut(m, glow_paint_lut(g, inner));
	if (inner && g.source_center)
		for (float &v : m.v)
			v = 1.0f - v;
	const bool measured = inner && !g.precise && !g.source_center;
	noise(m, (measured && g.noise > 0.0f) ? std::sqrt(g.noise) : g.noise, ox, oy);
	if (inner)
		for (size_t i = 0; i < m.v.size(); ++i)
			m.v[i] *= shape.v[i];
	return m;
}

// Satin: the shape shifted both ways along the angle and blurred, each copy run through the contour,
// then their difference. Photoshop applies the contour to the copies, not to the difference: for a linear
// contour that's the same, for curved ones (Gaussian, Ring, custom) it's what test/satin-test.psd shows
// (within 0.8 and 3 levels; contour-after-difference, as photocraft does, is off by 3.5 and 11).
Map satin_map(const Map &shape, const Effect &s) {
	float dx, dy;
	offset(s.angle, std::max(s.distance, 1.0f), dx, dy);
	Map a = shifted(shape, dx, dy, 0.0f);
	Map b = shifted(shape, -dx, -dy, 0.0f);
	if (s.size == 1.0f) {
		size_one_blur(a);
		size_one_blur(b);
	} else {
		tent(a, s.size);
		tent(b, s.size);
	}
	const std::vector<float> lut = contour_lut(s.contour.get());
	apply_lut(a, lut);
	apply_lut(b, lut);
	Map m(shape.w, shape.h);
	for (size_t i = 0; i < m.v.size(); ++i)
		m.v[i] = std::fabs(a.v[i] - b.v[i]);
	if (s.invert)
		for (float &v : m.v)
			v = 1.0f - v;
	for (size_t i = 0; i < m.v.size(); ++i)
		m.v[i] *= shape.v[i];
	return m;
}

void knock_out_exterior(Map &m, const Map &shape, float fill_opacity) {
	const float see = 1.0f - clamp01(fill_opacity);
	for (size_t i = 0; i < m.v.size(); ++i)
		m.v[i] *= 1.0f - shape.v[i] * see;
}

Map relative_to_shape(const Map &m, const Map &shape) {
	Map out(m.w, m.h);
	for (size_t i = 0; i < m.v.size(); ++i)
		out.v[i] = inside(shape.v[i]) ? std::min(m.v[i] / shape.v[i], 1.0f) : 0.0f;
	return out;
}

void stroke_widths(const Effect &st, float &in_w, float &out_w) {
	switch (st.position) {
		case Effect::StrokePosition::Outside:
			in_w = 0;
			out_w = st.size;
			break;
		case Effect::StrokePosition::Inside:
			in_w = st.size;
			out_w = 0;
			break;
		default:
			in_w = out_w = st.size / 2.0f;
	}
}

Rect pixel_bounds(const Map &shape) {
	Rect r{ 0, 0, 0, 0 };
	bool any = false;
	for (int y = 0; y < shape.h; ++y)
		for (int x = 0; x < shape.w; ++x)
			if (shape.v[size_t(y) * shape.w + x] > INSIDE_EPS) {
				if (!any) {
					r = Rect{ x, y, x + 1, y + 1 };
					any = true;
				} else {
					r.x0 = std::min(r.x0, x);
					r.y0 = std::min(r.y0, y);
					r.x1 = std::max(r.x1, x + 1);
					r.y1 = std::max(r.y1, y + 1);
				}
			}
	return r;
}

float outline_share(float cov, float l) {
	const float outside = std::max(1.0f - clamp01(cov), 0.0f);
	if (outside <= 1e-6f)
		return 0.0f;
	const float rest = 1.0f - clamp01(l);
	return rest <= 1e-6f ? 1.0f : std::min(outside / rest, 1.0f);
}

void replace_under_stroke(Pixel &p, const Pixel &paint, float coverage) {
	if (paint.a <= 0.0f)
		return;
	const float kept = p.a * (1.0f - clamp01(coverage));
	const float alpha = kept + paint.a;
	if (alpha > 0.0f) {
		p.r = (p.r * kept + paint.r * paint.a) / alpha;
		p.g = (p.g * kept + paint.g * paint.a) / alpha;
		p.b = (p.b * kept + paint.b * paint.a) / alpha;
		p.a = std::min(alpha, 1.0f);
	}
}

Pixel mix_premul(const Pixel &a, const Pixel &b, float k) {
	const float alpha = a.a + (b.a - a.a) * k;
	if (alpha <= 0.0f)
		return Pixel();
	Pixel o;
	o.r = (a.r * a.a + (b.r * b.a - a.r * a.a) * k) / alpha;
	o.g = (a.g * a.a + (b.g * b.a - a.g * a.a) * k) / alpha;
	o.b = (a.b * a.a + (b.b * b.a - a.b * a.a) * k) / alpha;
	o.a = alpha;
	return o;
}

bool is_normalish(BlendMode m) { return m == BlendMode::Normal; }

// ---------------------------------------------------------------------------------------------
// The pass
// ---------------------------------------------------------------------------------------------

struct Pass {
	const Style &style;
	const Raster &raster;
	GradientScope scope;
	RenderReport *report;
	int W, H;
	int ox, oy; // noise/dissolve coordinates of canvas pixel (0, 0)
	Map shape; // the layer's shape (coverage)
	Rect layer_bounds; // canvas space: shape pixel bounds
	Rect label_frame; // canvas space: union of glyph ink rects (gradient frame for scope Label)
	double ax, ay; // pattern anchor (canvas space)
	std::vector<const Effect *> items;

	Pass(const Style &s, const Raster &r, GradientScope sc, bool canvas_origin, RenderReport *rep) : style(s), raster(r), scope(sc), report(rep) {
		W = r.coverage.w;
		H = r.coverage.h;
		ox = canvas_origin ? 0 : r.canvas.x0;
		oy = canvas_origin ? 0 : r.canvas.y0;
		shape = r.coverage;
		for (float &v : shape.v)
			v = clamp01(v);
		layer_bounds = pixel_bounds(shape);
		label_frame = Rect();
		for (const Rect &ink : r.owners.ink)
			label_frame = label_frame.united(ink);
		if (label_frame.empty())
			label_frame = layer_bounds;
		if (label_frame.empty())
			label_frame = Rect{ 0, 0, W, H };
		ax = layer_bounds.x0;
		ay = layer_bounds.y0;
		for (const Effect &e : s.effects)
			items.push_back(&e);
	}

	void warn(const std::string &w) {
		if (!report)
			return;
		for (const std::string &x : report->warnings)
			if (x == w)
				return;
		report->warnings.push_back(w);
	}

	int owner(size_t i) const {
		if (raster.owners.owner.size() != size_t(W) * size_t(H))
			return -1;
		return raster.owners.owner[i];
	}

	// Gradient frame of pixel i: its glyph's ink rect (scope Glyph) or the label's.
	struct GradientPainter {
		PreparedGradient pg;
		const GradientPlacement &gp;
		struct Layout {
			Rect frame;
			float angle, scale, offx, offy;
		};
		std::vector<Layout> glyph;
		Layout label;
		bool per_glyph;
		GradientPainter(const Pass &p, const GradientPlacement &g, int grow) : pg(*g.gradient), gp(g) {
			per_glyph = p.scope == GradientScope::Glyph && g.align_with_layer && !p.raster.owners.ink.empty();
			const Rect canvas{ 0, 0, p.W, p.H };
			label = make(g.align_with_layer ? p.label_frame.inflated(grow) : canvas);
			if (per_glyph)
				for (const Rect &ink : p.raster.owners.ink)
					glyph.push_back(make(ink.empty() ? p.label_frame : ink.inflated(grow)));
		}
		Layout make(const Rect &f) const {
			Layout l{ f, gp.angle, gp.scale, gp.offset_x, gp.offset_y };
			gradient_layout(gp.style, l.angle, l.scale, l.offx, l.offy, f);
			return l;
		}
		Pixel at(int own, int x, int y) const {
			const Layout &l = (per_glyph && own >= 0 && size_t(own) < glyph.size()) ? glyph[size_t(own)] : label;
			return pg.sample(gradient_t(gp.style, l.angle, l.scale, gp.reverse, l.offx, l.offy, l.frame, float(x) + 0.5f, float(y) + 0.5f));
		}
	};

	template <typename F>
	void paint(ImageRGBA &dst, const Map &m, F color, BlendMode blend, float opacity) {
		for (int y = 0; y < H; ++y) {
			for (int x = 0; x < W; ++x) {
				const size_t i = size_t(y) * W + x;
				const float a = m.v[i] * opacity;
				if (!(a > 0.0f))
					continue;
				const Pixel c = color(i, x, y);
				Pixel &p = dst.px[i];
				if (blend == BlendMode::Dissolve) {
					if (hash_noise(long(ox + x), long(oy + y)) < c.a * a)
						p = composite(BlendMode::Normal, p, Pixel{ c.r, c.g, c.b, 1.0f }, 1.0f);
					continue;
				}
				p = composite_fill(blend, p, Pixel{ c.r, c.g, c.b, c.a * a });
			}
		}
	}

	void paint_color(ImageRGBA &dst, const Map &m, const RGB &c, BlendMode blend, float opacity) {
		const Pixel px{ c.r, c.g, c.b, 1.0f };
		paint(dst, m, [&](size_t, int, int) { return px; }, blend, opacity);
	}

	void paint_gradient(ImageRGBA &dst, const Map &m, const GradientPlacement &g, int grow, BlendMode blend, float opacity) {
		if (!g.gradient) {
			warn("gradient missing; effect skipped");
			return;
		}
		if (g.style == GradientStyle::ShapeBurst)
			warn("shape burst gradients are not supported; rendered as linear");
		GradientPainter gp(*this, g, grow);
		paint(dst, m, [&](size_t i, int x, int y) { return gp.at(owner(i), x, y); }, blend, opacity);
	}

	void paint_pattern(ImageRGBA &dst, const Map &m, const PatternPlacement &pp, BlendMode blend, float opacity) {
		if (!pp.pattern || pp.pattern->image.empty()) {
			warn("pattern image missing; effect skipped");
			return;
		}
		const Placement place = Placement::anchored(ax, ay, pp.link_with_layer, pp.phase_x, pp.phase_y, pp.scale, pp.angle);
		const ImageRGBA &tile = pp.pattern->image;
		paint(dst, m, [&](size_t, int x, int y) { return pattern_sample_area(tile, place, double(x) + 0.5, double(y) + 0.5); }, blend, opacity);
	}

	void paint_fill(ImageRGBA &dst, const Map &m, const Paint &p, int grow, BlendMode blend, float opacity) {
		switch (p.type) {
			case Paint::Type::Color:
				paint_color(dst, m, p.color, blend, opacity);
				break;
			case Paint::Type::Gradient:
				paint_gradient(dst, m, p.gradient, grow, blend, opacity);
				break;
			case Paint::Type::Pattern:
				paint_pattern(dst, m, p.pattern, blend, opacity);
				break;
		}
	}

	void paint_glow(ImageRGBA &dst, const Map &m, const Effect &g) {
		if (g.fill.type != Paint::Type::Gradient)
			return paint_color(dst, m, g.fill.color, g.mode, g.opacity);
		if (!g.fill.gradient.gradient)
			return warn("glow gradient missing; glow skipped");
		const PreparedGradient pg(*g.fill.gradient.gradient);
		const float r = std::isfinite(g.range) ? clampf(g.range, 0.01f, 1.0f) : 1.0f;
		const float gain = 1.0f / (r * r);
		Map strength = m;
		for (float &v : strength.v)
			v = std::min(v * gain, 1.0f);
		paint(dst, strength, [&](size_t i, int, int) { return pg.sample(1.0f - clamp01(m.v[i])); }, g.mode, g.opacity);
	}

	bool blends_inside() const {
		bool any_stroke = false, all_inside = true;
		for (const Effect *e : items)
			if (e->type == EffectType::Stroke) {
				float in_w, out_w;
				stroke_widths(*e, in_w, out_w);
				any_stroke = true;
				all_inside = all_inside && out_w <= 0.0f;
			}
		for (const Effect *e : items) {
			const bool b = !is_normalish(e->mode);
			switch (e->type) {
				case EffectType::ColorOverlay:
				case EffectType::GradientOverlay:
				case EffectType::PatternOverlay:
				case EffectType::Satin:
				case EffectType::InnerGlow:
				case EffectType::InnerShadow:
					if (b)
						return true;
					break;
				case EffectType::Stroke: {
					float in_w, out_w;
					stroke_widths(*e, in_w, out_w);
					if (in_w > 0.0f && b)
						return true;
					break;
				}
				case EffectType::BevelEmboss: {
					const bool shades = !is_normalish(e->highlight.mode) || !is_normalish(e->shadow.mode);
					if (e->bevel_style == Effect::BevelStyle::StrokeEmboss) {
						if (any_stroke && all_inside && shades)
							return true;
					} else if (e->bevel_style == Effect::BevelStyle::InnerBevel && shades) {
						return true;
					}
					break;
				}
				default:
					break;
			}
		}
		return false;
	}

	bool premerges() const {
		if (style.blend_interior)
			return false;
		switch (style.mode) {
			case BlendMode::PassThrough:
			case BlendMode::Dissolve:
				return false;
			case BlendMode::Normal:
				return blends_inside();
			default:
				return true;
		}
	}

	bool interior_group() const { return style.blend_interior && style.fill_opacity < 1.0f; }

	// Bevel maps of item k: highlight into hi, shadow into sh, where to paint into paint.
	void build_bevel(const Effect &b, Map &hi, Map &sh, BevelPaint &paint) {
		BevelTexture tex;
		if (b.has_texture) {
			if (b.texture.pattern && !b.texture.pattern->image.empty()) {
				tex.tile = &b.texture.pattern->image;
				tex.place = Placement::anchored(ax, ay, b.texture.link_with_layer, b.texture.phase_x, b.texture.phase_y, b.texture.scale, 0.0f);
			} else {
				warn("bevel texture pattern missing; texture skipped");
			}
		}
		if (b.bevel_style != Effect::BevelStyle::StrokeEmboss) {
			bevel_maps(shape, b, tex, hi, sh, paint);
			return;
		}
		// Stroke emboss: an inner bevel of the outline including the strokes, shading only the strokes.
		std::vector<const Effect *> strokes;
		for (const Effect *e : items)
			if (e->type == EffectType::Stroke)
				strokes.push_back(e);
		hi = Map(W, H);
		sh = Map(W, H);
		if (strokes.empty()) {
			paint = BevelPaint::Inner;
			return;
		}
		Map band(W, H);
		bool all_inside = true;
		for (const Effect *st : strokes) {
			float in_w, out_w;
			stroke_widths(*st, in_w, out_w);
			all_inside = all_inside && out_w <= 0.0f;
			std::vector<float> din, dout;
			if (in_w > 0.0f)
				din = stroke_inside_distance(shape, false);
			if (out_w > 0.0f)
				dout = dist_outside_by(shape, out_w >= STROKE_CHAMFER_MAX ? Metric::Euclidean : Metric::Chamfer);
			for (size_t i = 0; i < band.v.size(); ++i) {
				float v;
				if (inside(shape.v[i]))
					v = din.empty() ? 0.0f : clamp01(in_w + 0.5f - din[i]);
				else
					v = dout.empty() ? 0.0f : clamp01(out_w + 0.5f - dout[i]);
				band.v[i] = std::max(band.v[i], v);
			}
		}
		paint = all_inside ? BevelPaint::Inner : BevelPaint::Both;
		Map outline(W, H);
		for (size_t i = 0; i < outline.v.size(); ++i)
			outline.v[i] = inside(shape.v[i]) ? shape.v[i] : std::max(shape.v[i], band.v[i]);
		Effect inner = b;
		inner.bevel_style = Effect::BevelStyle::InnerBevel;
		BevelPaint ignored;
		bevel_maps(outline, inner, tex, hi, sh, ignored);
		for (size_t i = 0; i < band.v.size(); ++i) {
			hi.v[i] *= band.v[i];
			sh.v[i] *= band.v[i];
		}
	}

	// Bevels whose paint is `kind`, bottom-first: highlight, then shadow.
	void paint_bevels(ImageRGBA &dst, const std::vector<Map> &hi, const std::vector<Map> &sh, const std::vector<BevelPaint> &paint, BevelPaint kind, bool rel) {
		for (size_t k = 0; k < items.size(); ++k) {
			const Effect &b = *items[k];
			if (b.type != EffectType::BevelEmboss || paint[k] != kind)
				continue;
			if (rel) {
				paint_color(dst, relative_to_shape(hi[k], shape), b.highlight.color, b.highlight.mode, b.highlight.opacity);
				paint_color(dst, relative_to_shape(sh[k], shape), b.shadow.color, b.shadow.mode, b.shadow.opacity);
			} else {
				paint_color(dst, hi[k], b.highlight.color, b.highlight.mode, b.highlight.opacity);
				paint_color(dst, sh[k], b.shadow.color, b.shadow.mode, b.shadow.opacity);
			}
		}
	}

	void run(const RenderOptions &opt, ImageRGBA &out) {
		const size_t N = size_t(W) * size_t(H);
		// Maps.
		std::vector<Map> maps(items.size()), bevel_sh(items.size());
		std::vector<BevelPaint> bevel_paint(items.size(), BevelPaint::Inner);
		for (size_t k = 0; k < items.size(); ++k) {
			const Effect &e = *items[k];
			switch (e.type) {
				case EffectType::DropShadow:
					maps[k] = shadow_map(shape, e, false, ox, oy);
					break;
				case EffectType::InnerShadow:
					maps[k] = shadow_map(shape, e, true, ox, oy);
					break;
				case EffectType::OuterGlow:
					maps[k] = glow_map(shape, e, false, ox, oy);
					break;
				case EffectType::InnerGlow:
					maps[k] = glow_map(shape, e, true, ox, oy);
					break;
				case EffectType::Satin:
					maps[k] = satin_map(shape, e);
					break;
				case EffectType::BevelEmboss:
					build_bevel(e, maps[k], bevel_sh[k], bevel_paint[k]);
					break;
				default:
					break;
			}
		}

		ImageRGBA before(W, H, opt.background);
		ImageRGBA work = before;

		// Exterior: drop shadows, then outer glows (bottom-first within each kind).
		float see_through = 1.0f;
		if (style.mode == BlendMode::Normal || style.mode == BlendMode::Dissolve || style.mode == BlendMode::PassThrough)
			see_through = 1.0f - clamp01(style.fill_opacity);
		for (size_t k = 0; k < items.size(); ++k)
			if (items[k]->type == EffectType::DropShadow) {
				Map m = maps[k];
				if (items[k]->layer_knocks_out)
					knock_out_exterior(m, shape, 1.0f - see_through);
				paint_color(work, m, items[k]->color, items[k]->mode, items[k]->opacity);
			}
		for (size_t k = 0; k < items.size(); ++k)
			if (items[k]->type == EffectType::OuterGlow) {
				Map m = maps[k];
				knock_out_exterior(m, shape, style.fill_opacity);
				paint_glow(work, m, *items[k]);
			}

		// The layer at fill opacity.
		const float content_fill = interior_group() ? 1.0f : style.fill_opacity;
		const bool relative = !style.transparency_shapes;
		ImageRGBA lay(W, H);
		for (size_t i = 0; i < N; ++i) {
			const Pixel &p = raster.content.px[i];
			const float a = shape.v[i];
			Pixel o = p;
			if (opt.override_content_color) {
				o.r = opt.content_color.r;
				o.g = opt.content_color.g;
				o.b = opt.content_color.b;
			}
			o.a = !inside(a) ? 0.0f : (relative ? content_fill * std::min(p.a / a, 1.0f) : content_fill);
			lay.px[i] = o;
		}
		const bool premerge = premerges();
		if (premerge)
			for (size_t i = 0; i < N; ++i)
				lay.px[i] = composite(style.mode, work.px[i], lay.px[i], 1.0f);

		// Interior effects.
		Map full(W, H);
		for (size_t i = 0; i < N; ++i)
			full.v[i] = inside(shape.v[i]) ? 1.0f : 0.0f;
		for (const Effect *e : items)
			if (e->type == EffectType::PatternOverlay)
				paint_pattern(lay, full, e->pattern, e->mode, e->opacity);
		for (const Effect *e : items)
			if (e->type == EffectType::GradientOverlay)
				paint_gradient(lay, full, e->gradient, 0, e->mode, e->opacity);
		for (const Effect *e : items)
			if (e->type == EffectType::ColorOverlay)
				paint_color(lay, full, e->color, e->mode, e->opacity);
		for (size_t k = 0; k < items.size(); ++k)
			if (items[k]->type == EffectType::Satin)
				paint_color(lay, relative_to_shape(maps[k], shape), items[k]->color, items[k]->mode, items[k]->opacity);
		for (size_t k = 0; k < items.size(); ++k)
			if (items[k]->type == EffectType::InnerGlow)
				paint_glow(lay, relative_to_shape(maps[k], shape), *items[k]);
		if (interior_group())
			for (Pixel &p : lay.px)
				p.a *= std::max(style.fill_opacity, 0.0f);
		for (size_t k = 0; k < items.size(); ++k)
			if (items[k]->type == EffectType::InnerShadow)
				paint_color(lay, relative_to_shape(maps[k], shape), items[k]->color, items[k]->mode, items[k]->opacity);

		// Strokes.
		std::vector<const Effect *> strokes;
		for (const Effect *e : items)
			if (e->type == EffectType::Stroke)
				strokes.push_back(e);
		std::vector<float> din;
		bool need_in = false;
		for (const Effect *st : strokes) {
			float in_w, out_w;
			stroke_widths(*st, in_w, out_w);
			need_in = need_in || in_w > 0.0f;
		}
		if (need_in)
			din = stroke_inside_distance(shape, true);
		for (const Effect *st : strokes) { // bottom-first
			float in_w, out_w;
			stroke_widths(*st, in_w, out_w);
			if (in_w <= 0.0f)
				continue;
			const float limit = in_w + 0.5f;
			const int grow = out_w > 0.0f ? std::max(int(std::ceil(std::min(out_w, MAX_REACH))) - 1, 0) : 0;
			Map m(W, H);
			for (size_t i = 0; i < N; ++i)
				m.v[i] = inside(shape.v[i]) ? clamp01(limit - din[i]) : 0.0f;
			if (st->mode == BlendMode::Normal) {
				ImageRGBA spx(W, H);
				paint_fill(spx, m, st->fill, grow, BlendMode::Normal, st->opacity);
				for (size_t i = 0; i < N; ++i)
					replace_under_stroke(lay.px[i], spx.px[i], m.v[i]);
			} else {
				paint_fill(lay, m, st->fill, grow, st->mode, st->opacity);
			}
		}

		paint_bevels(lay, maps, bevel_sh, bevel_paint, BevelPaint::Inner, true);

		// The shape's own alpha.
		for (size_t i = 0; i < N; ++i)
			lay.px[i].a *= std::min(shape.v[i], 1.0f);

		// Outside strokes (top-first), sharing coverage.
		bool any_out = false;
		for (const Effect *st : strokes) {
			float in_w, out_w;
			stroke_widths(*st, in_w, out_w);
			any_out = any_out || out_w > 0.0f;
		}
		if (any_out) {
			const ImageRGBA base = work;
			std::vector<Pixel> acc(N);
			std::vector<float> cover(N, 0.0f);
			std::unique_ptr<std::vector<float>> dch, dex;
			for (auto it = strokes.rbegin(); it != strokes.rend(); ++it) {
				const Effect &st = **it;
				float in_w, out_w;
				stroke_widths(st, in_w, out_w);
				if (out_w <= 0.0f)
					continue;
				const bool exact = out_w >= STROKE_CHAMFER_MAX;
				std::unique_ptr<std::vector<float>> &slot = exact ? dex : dch;
				if (!slot)
					slot.reset(new std::vector<float>(dist_outside_by(shape, exact ? Metric::Euclidean : Metric::Chamfer)));
				const std::vector<float> &d = *slot;
				std::vector<float> share(N, 0.0f);
				Map ones(W, H);
				for (size_t i = 0; i < N; ++i) {
					const float band = clamp01(out_w + 0.5f - d[i]);
					float k = inside(shape.v[i]) ? band * outline_share(shape.v[i], lay.px[i].a) : band;
					k *= st.opacity;
					if (st.mode == BlendMode::Dissolve) {
						const long x = long(ox) + long(i % size_t(W)), y = long(oy) + long(i / size_t(W));
						k = (k > 0.0f && hash_noise(x, y) < k) ? 1.0f : 0.0f;
					}
					share[i] = k * (1.0f - cover[i]);
					cover[i] += share[i];
					if (share[i] > 0.0f)
						ones.v[i] = 1.0f;
				}
				ImageRGBA blended = base;
				const int grow = std::max(int(std::ceil(std::min(out_w, MAX_REACH))) - 1, 0);
				paint_fill(blended, ones, st.fill, grow, st.mode == BlendMode::Dissolve ? BlendMode::Normal : st.mode, 1.0f);
				for (size_t i = 0; i < N; ++i) {
					const float s = share[i];
					if (s <= 0.0f)
						continue;
					const Pixel &b = blended.px[i];
					acc[i].r += s * b.r * b.a;
					acc[i].g += s * b.g * b.a;
					acc[i].b += s * b.b * b.a;
					acc[i].a += s * b.a;
				}
			}
			for (size_t i = 0; i < N; ++i) {
				if (cover[i] <= 0.0f)
					continue;
				Pixel &p = work.px[i];
				const float k = 1.0f - std::min(cover[i], 1.0f);
				const float alpha = p.a * k + acc[i].a;
				if (alpha > 0.0f) {
					p = Pixel{ (p.r * p.a * k + acc[i].r) / alpha, (p.g * p.a * k + acc[i].g) / alpha, (p.b * p.a * k + acc[i].b) / alpha, std::min(alpha, 1.0f) };
				}
			}
		}

		paint_bevels(work, maps, bevel_sh, bevel_paint, BevelPaint::Outer, false);

		// The layer onto the exterior result.
		const BlendMode mode = (premerge || style.mode == BlendMode::PassThrough) ? BlendMode::Normal : style.mode;
		for (size_t i = 0; i < N; ++i)
			if (lay.px[i].a > 0.0f)
				work.px[i] = composite(mode, work.px[i], lay.px[i], 1.0f);
		// Emboss styles (and stroke emboss with strokes outside) shade the composited layer.
		paint_bevels(work, maps, bevel_sh, bevel_paint, BevelPaint::Both, false);

		// Write back at layer opacity.
		out = ImageRGBA(W, H);
		for (size_t i = 0; i < N; ++i) {
			if (style.mode == BlendMode::Dissolve) {
				const long x = long(ox) + long(i % size_t(W)), y = long(oy) + long(i / size_t(W));
				out.px[i] = hash_noise(x, y) < style.opacity ? work.px[i] : before.px[i];
			} else {
				out.px[i] = mix_premul(before.px[i], work.px[i], style.opacity);
			}
		}
	}
};

} // namespace

Status render(const Style &style, const Raster &raster, const RenderOptions &opt, ImageRGBA &out, RenderReport *report) {
	const int W = raster.coverage.w, H = raster.coverage.h;
	if (W <= 0 || H <= 0)
		return Status::error("empty raster");
	if (raster.content.w != W || raster.content.h != H)
		return Status::error("raster content and coverage sizes differ");
	GradientScope scope = opt.gradient_scope;
	if (opt.use_style_hint && style.has_render_hint)
		scope = style.gradient_scope_hint;
	if (style.knockout != Knockout::None && report)
		report->warnings.push_back("knockout has no effect on a single label layer");
	Pass pass(style, raster, scope, opt.canvas_noise_origin, report);
	pass.run(opt, out);
	return Status::success();
}

} // namespace vgplfx
