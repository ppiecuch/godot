// Bevel & Emboss: height map (smooth tent or chisel ramp over sub-pixel edge distances), contour
// and texture elements, soften, then shading against the light through the gloss contour.
// Port of photocraft crates/compose/src/effects/bevel.rs and the sharp-edge distances of
// effects/distance.rs.
#include <algorithm>

#include "internal.h"

namespace vgplfx {
namespace core {

namespace {

constexpr float BEVEL_H_EPS = 1e-5f;
constexpr float EDGE_REACH = 0.75f;
constexpr int NORMAL_RADIUS = 3;
constexpr float EDGE_LINE_MIN_SPREAD = 0.7f;
constexpr float EDGE_LINE_MAX_OFF = 0.1f;
constexpr int FOOT_RADIUS = 2;
constexpr float EDGE_MARGIN = 2.0f;

// Signed distance from a pixel centre of coverage a to the straight edge crossing it (positive inside).
float edge_offset(float nx, float ny, float a) {
	if (!std::isfinite(a))
		return 0.0f;
	const float u = std::max(std::fabs(nx), std::fabs(ny)), v = std::min(std::fabs(nx), std::fabs(ny));
	const bool in = a > 0.5f;
	const float c = clampf(in ? 1.0f - a : a, 0.0f, 0.5f);
	const float corner = u > 0.0f ? v / (2.0f * u) : 0.0f;
	const float r = c >= corner ? (0.5f - c) * u : 0.5f * (u + v) - std::sqrt(2.0f * u * v * c);
	return in ? r : -r;
}

struct SharpEdge {
	float offset = 0, nx = 0, ny = 0;
	bool distance(float dx, float dy, bool inside_, float &out) const {
		if (nx == 0.0f && ny == 0.0f)
			return false;
		const float signed_ = offset + dx * nx + dy * ny;
		const float across = inside_ ? signed_ : -signed_;
		const float along = std::fabs(dx * -ny + dy * nx);
		if (!(across > 0.0f))
			return false;
		out = std::hypot(across, std::max(along - EDGE_REACH, 0.0f));
		return true;
	}
};

struct EdgePixel {
	uint32_t at;
	float cov;
	SharpEdge edge;
};

struct SharpEdges {
	int w = 0, h = 0;
	std::vector<uint32_t> slot; // 1-based index into pixels, 0 = none
	std::vector<EdgePixel> pixels;
	const SharpEdge *get(size_t i) const {
		if (i >= slot.size() || slot[i] == 0)
			return nullptr;
		return &pixels[slot[i] - 1].edge;
	}
	const SharpEdge *at(long x, long y) const {
		if (x < 0 || y < 0 || x >= w || y >= h)
			return nullptr;
		return get(size_t(y) * size_t(w) + size_t(x));
	}
	bool empty() const { return pixels.empty(); }
};

void refine_edge_normals(std::vector<EdgePixel> &pixels, const std::vector<uint32_t> &slot, int w, int h) {
	std::vector<std::pair<float, float>> points(pixels.size());
	std::vector<SharpEdge> before(pixels.size());
	for (size_t k = 0; k < pixels.size(); ++k) {
		const EdgePixel &p = pixels[k];
		points[k] = { float(long(p.at) % w) - p.edge.offset * p.edge.nx, float(long(p.at) / w) - p.edge.offset * p.edge.ny };
		before[k] = p.edge;
	}
	std::vector<std::pair<float, float>> near;
	for (size_t k = 0; k < pixels.size(); ++k) {
		EdgePixel &pixel = pixels[k];
		const SharpEdge &e = before[k];
		const long x = long(pixel.at) % w, y = long(pixel.at) / w;
		float n = 0, sx = 0, sy = 0;
		near.clear();
		for (int dy = -NORMAL_RADIUS; dy <= NORMAL_RADIUS; ++dy)
			for (int dx = -NORMAL_RADIUS; dx <= NORMAL_RADIUS; ++dx) {
				const long nx = x + dx, ny = y + dy;
				if (dx * dx + dy * dy > NORMAL_RADIUS * NORMAL_RADIUS || nx < 0 || ny < 0 || nx >= w || ny >= h)
					continue;
				const uint32_t s = slot[size_t(ny) * size_t(w) + size_t(nx)];
				if (s == 0)
					continue;
				const SharpEdge &o = before[s - 1];
				if (o.nx * e.nx + o.ny * e.ny > 0.9f) {
					const auto &p = points[s - 1];
					near.push_back(p);
					sx += p.first;
					sy += p.second;
					n += 1.0f;
				}
			}
		if (near.size() < 3)
			continue;
		const float mx = sx / n, my = sy / n;
		float sxx = 0, sxy = 0, syy = 0;
		for (const auto &p : near) {
			const float dx = p.first - mx, dy = p.second - my;
			sxx += dx * dx;
			sxy += dx * dy;
			syy += dy * dy;
		}
		const float half = 0.5f * (sxx + syy);
		const float root = std::sqrt(0.25f * (sxx - syy) * (sxx - syy) + sxy * sxy);
		const float along = std::sqrt(std::max((half + root) / n, 0.0f)), across = std::sqrt(std::max((half - root) / n, 0.0f));
		if (!(along > EDGE_LINE_MIN_SPREAD && across < EDGE_LINE_MAX_OFF))
			continue;
		const float angle = 0.5f * std::atan2(2.0f * sxy, sxx - syy);
		float nnx = -std::sin(angle), nny = std::cos(angle);
		if (nnx * e.nx + nny * e.ny < 0.0f) {
			nnx = -nnx;
			nny = -nny;
		}
		pixel.edge.nx = nnx;
		pixel.edge.ny = nny;
		pixel.edge.offset = edge_offset(nnx, nny, pixel.cov);
	}
}

SharpEdges sharp_edges(const Map &s) {
	SharpEdges out;
	const int w = s.w, h = s.h;
	out.w = w;
	out.h = h;
	if (w == 0 || h == 0)
		return out;
	auto cov_at = [&](long x, long y) {
		const float a = s.v[size_t(y) * w + size_t(x)];
		if (a <= INSIDE_EPS)
			return a;
		float mx = a;
		for (int dy = -1; dy <= 1; ++dy)
			for (int dx = -1; dx <= 1; ++dx)
				mx = std::max(mx, s.get(x + dx, y + dy));
		return std::min(a / mx, 1.0f);
	};
	auto cov_clamped = [&](long x, long y) { return cov_at(std::min(std::max(x, 0L), long(w - 1)), std::min(std::max(y, 0L), long(h - 1))); };
	auto solid = [&](long x, long y) {
		if (x < 0 || y < 0 || x >= w || y >= h)
			return true;
		const float a = s.v[size_t(y) * w + size_t(x)];
		return std::isnan(a) || a > INSIDE_EPS;
	};
	for (long y = 0; y < h; ++y) {
		for (long x = 0; x < w; ++x) {
			if (!solid(x, y))
				continue;
			bool all = true;
			for (int dy = -1; dy <= 1 && all; ++dy)
				for (int dx = -1; dx <= 1; ++dx)
					if (!solid(x + dx, y + dy)) {
						all = false;
						break;
					}
			if (all)
				continue;
			const size_t i = size_t(y) * w + size_t(x);
			const float c = cov_at(x, y);
			if (s.v[i] <= INSIDE_EPS || c >= 1.0f - INSIDE_EPS)
				continue;
			bool emp = false, full = false;
			for (int dy = -1; dy <= 1; ++dy)
				for (int dx = -1; dx <= 1; ++dx) {
					const long nx = x + dx, ny = y + dy;
					if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= w || ny >= h)
						continue;
					emp = emp || s.get(nx, ny) <= INSIDE_EPS;
					full = full || cov_at(nx, ny) >= 1.0f - INSIDE_EPS;
				}
			if (!(emp && full))
				continue;
			const auto at = cov_clamped;
			const float gx = (at(x + 1, y - 1) + 2.0f * at(x + 1, y) + at(x + 1, y + 1)) - (at(x - 1, y - 1) + 2.0f * at(x - 1, y) + at(x - 1, y + 1));
			const float gy = (at(x - 1, y + 1) + 2.0f * at(x, y + 1) + at(x + 1, y + 1)) - (at(x - 1, y - 1) + 2.0f * at(x, y - 1) + at(x + 1, y - 1));
			const float len = std::hypot(gx, gy);
			SharpEdge e;
			float nx = 1.0f, ny = 0.0f;
			if (std::isfinite(len) && len > 1e-6f) {
				e.nx = nx = gx / len;
				e.ny = ny = gy / len;
			}
			e.offset = edge_offset(nx, ny, c);
			out.pixels.push_back(EdgePixel{ uint32_t(i), c, e });
		}
	}
	out.slot.assign(size_t(w) * size_t(h), 0);
	for (size_t k = 0; k < out.pixels.size(); ++k)
		out.slot[out.pixels[k].at] = uint32_t(k + 1);
	refine_edge_normals(out.pixels, out.slot, w, h);
	return out;
}

bool edge_distance(const SharpEdges &sharp, long px_, long py_, long qx, long qy, bool inside_, float &best) {
	const float px = float(px_), py = float(py_);
	const SharpEdge *e = sharp.at(qx, qy);
	if (!e || !e->distance(px - float(qx), py - float(qy), inside_, best))
		return false;
	const float signed_ = e->offset + (px - float(qx)) * e->nx + (py - float(qy)) * e->ny;
	const long fx = long(std::round(px - signed_ * e->nx)), fy = long(std::round(py - signed_ * e->ny));
	for (long sy = std::max(fy - FOOT_RADIUS, 0L); sy <= std::min(fy + FOOT_RADIUS, long(sharp.h - 1)); ++sy)
		for (long sx = std::max(fx - FOOT_RADIUS, 0L); sx <= std::min(fx + FOOT_RADIUS, long(sharp.w - 1)); ++sx) {
			const SharpEdge *nearE = sharp.at(sx, sy);
			float d;
			if (nearE && nearE->distance(px - float(sx), py - float(sy), inside_, d))
				best = std::min(best, d);
		}
	return true;
}

std::vector<float> bevel_dist_inside(const Map &s, const SharpEdges &sharp, float reach) {
	const size_t N = s.v.size();
	std::vector<uint8_t> emp(N);
	for (size_t i = 0; i < N; ++i)
		emp[i] = s.v[i] <= INSIDE_EPS;
	std::vector<float> d;
	std::vector<uint32_t> near;
	edt_nearest(emp, s.w, s.h, d, near);
	std::vector<float> out(N);
	for (long y = 0; y < s.h; ++y)
		for (long x = 0; x < s.w; ++x) {
			const size_t i = size_t(y) * s.w + size_t(x);
			if (emp[i]) {
				out[i] = -0.5f;
				continue;
			}
			if (const SharpEdge *e = sharp.get(i)) {
				out[i] = e->offset;
				continue;
			}
			const float plain = d[i] - 0.5f;
			if (d[i] > reach + EDGE_MARGIN || sharp.empty()) {
				out[i] = plain;
				continue;
			}
			const long ox = long(near[i] % uint32_t(s.w)), oy = long(near[i] / uint32_t(s.w));
			long bx = -1, by = -1, bd = LONG_MAX;
			for (int dy = -1; dy <= 1; ++dy)
				for (int dx = -1; dx <= 1; ++dx) {
					const long qx = ox + dx, qy = oy + dy;
					if (qx < 0 || qy < 0 || !sharp.at(qx, qy))
						continue;
					const long dd = (qx - x) * (qx - x) + (qy - y) * (qy - y);
					if (dd < bd) {
						bd = dd;
						bx = qx;
						by = qy;
					}
				}
			float refined;
			out[i] = (bx >= 0 && edge_distance(sharp, x, y, bx, by, true, refined)) ? std::min(refined, plain) : plain;
		}
	return out;
}

std::vector<float> bevel_dist_outside(const Map &s, const SharpEdges &sharp, float reach) {
	const size_t N = s.v.size();
	std::vector<uint8_t> in(N);
	for (size_t i = 0; i < N; ++i)
		in[i] = s.v[i] > INSIDE_EPS;
	std::vector<float> d;
	std::vector<uint32_t> near;
	edt_nearest(in, s.w, s.h, d, near);
	std::vector<float> out(N);
	for (long y = 0; y < s.h; ++y)
		for (long x = 0; x < s.w; ++x) {
			const size_t i = size_t(y) * s.w + size_t(x);
			if (const SharpEdge *e = sharp.get(i)) {
				out[i] = -e->offset;
				continue;
			}
			if (in[i]) {
				out[i] = -0.5f;
				continue;
			}
			const size_t q = near[i];
			const SharpEdge *e = sharp.get(q);
			if (!e) {
				out[i] = d[i] - (std::min(s.v[q], 1.0f) - 0.5f);
				continue;
			}
			const long qx = long(q % size_t(s.w)), qy = long(q / size_t(s.w));
			float m;
			bool ok;
			if (d[i] <= reach + EDGE_MARGIN)
				ok = edge_distance(sharp, x, y, qx, qy, false, m);
			else
				ok = e->distance(float(x - qx), float(y - qy), false, m);
			out[i] = ok ? m : d[i] - e->offset;
		}
	return out;
}

float bevel_chisel_h(BevelPaint paint, float size, float din, float dout, bool soft) {
	const float ramp = size + 1.0f;
	switch (paint) {
		case BevelPaint::Outer:
			if (!soft) {
				const float top = (size + 2.0f) / ramp;
				return dout > 0.0f ? clampf((size + 1.5f - dout) / ramp, 0.0f, top) : top;
			}
			return dout > 0.0f ? 1.0f - clamp01((dout + 0.5f) / ramp) : (size + 2.0f) / ramp;
		case BevelPaint::Both: {
			const float half = size / 2.0f + 0.5f;
			return din > 0.0f ? 0.5f + 0.5f * clamp01(din / half) : 0.5f - 0.5f * clamp01(dout / half);
		}
		case BevelPaint::Inner:
		default:
			if (soft)
				return din > 0.0f ? clampf((din + 1.5f) / ramp, 0.0f, (size + 2.0f) / ramp) : 0.0f;
			return din > 0.0f ? clamp01((din + 0.5f) / ramp) : 0.0f;
	}
}

} // namespace

BevelGeom bevel_geom(const Effect &b) {
	BevelGeom g;
	const float size = std::max(b.size, 1.0f);
	const bool emboss = b.bevel_style == Effect::BevelStyle::Emboss || b.bevel_style == Effect::BevelStyle::PillowEmboss;
	switch (b.bevel_style) {
		case Effect::BevelStyle::OuterBevel:
			g.paint = BevelPaint::Outer;
			break;
		case Effect::BevelStyle::Emboss:
		case Effect::BevelStyle::PillowEmboss:
			g.paint = BevelPaint::Both;
			break;
		default:
			g.paint = BevelPaint::Inner;
	}
	g.width = emboss ? std::ceil(size / 2.0f) : size;
	const bool smooth = b.technique == Effect::BevelTechnique::Smooth;
	g.depth = b.depth * (smooth ? g.width : size / 2.0f) * (b.direction_down ? -1.0f : 1.0f);
	g.pillow = b.bevel_style == Effect::BevelStyle::PillowEmboss;
	g.chisel_soft = b.technique == Effect::BevelTechnique::ChiselSoft ? std::max(size / 4.0f, 1.0f) : 0.0f;
	return g;
}

void bevel_maps(const Map &shape, const Effect &b, const BevelTexture &tex, Map &hi_out, Map &sh_out, BevelPaint &paint_out) {
	const BevelGeom g = bevel_geom(b);
	const float size = std::max(b.size, 1.0f);
	Map h;
	if (b.technique == Effect::BevelTechnique::Smooth) {
		h = shape;
		tent(h, g.width);
	} else {
		const SharpEdges sharp = sharp_edges(shape);
		const std::vector<float> din = bevel_dist_inside(shape, sharp, size);
		const std::vector<float> dout = bevel_dist_outside(shape, sharp, size);
		const bool soft = g.chisel_soft > 0.0f;
		h = Map(shape.w, shape.h);
		for (size_t i = 0; i < h.v.size(); ++i)
			h.v[i] = bevel_chisel_h(g.paint, size, din[i], dout[i], soft);
		if (soft && g.paint == BevelPaint::Both)
			tent(h, g.chisel_soft);
	}
	// The bevel's extent comes from the height before the contour and texture elements. Both lift
	// pixels outside the bevel (a contour that starts above 0, a texture everywhere), which would turn
	// the whole canvas into bevel for outer and emboss styles. photocraft does that; Photoshop keeps
	// both to the bevel (test-preview/mixcoatl-mono-scifi-1.psd, chicago-drone.psd).
	const bool textured = b.has_texture && tex.tile && !tex.tile->empty();
	const bool lifted = textured || b.has_bevel_contour;
	// An outer bevel also keeps the extent of its unsoftened heights: soften smooths the shading inside
	// the bevel but doesn't widen it (size 3 + soften 5 shades 4 px in test-preview/mixcoatl-mono-scifi-1.psd).
	const bool hard_extent = g.paint == BevelPaint::Outer && b.soften >= 1.0f;
	Map extent;
	if (lifted || hard_extent)
		extent = h;
	if (b.has_bevel_contour) {
		std::vector<float> lut = contour_lut(b.bevel_contour.get());
		if (lut.empty()) {
			lut.resize(size_t(LUT_SIZE));
			for (int k = 0; k < LUT_SIZE; ++k)
				lut[size_t(k)] = float(k) / float(LUT_SIZE - 1);
		}
		apply_lut(h, lut);
	}
	if (textured) {
		const float unit = std::fabs(b.depth) > 1e-6f ? std::max(std::fabs(g.depth / b.depth), 1e-3f) : std::max(g.width, 1.0f);
		const float k = b.texture_depth / unit;
		for (int y = 0; y < h.h; ++y)
			for (int x = 0; x < h.w; ++x) {
				const Pixel p = pattern_sample_area(*tex.tile, tex.place, double(x) + 0.5, double(y) + 0.5);
				const float l = (0.299f * p.r + 0.587f * p.g + 0.114f * p.b) * p.a;
				h.v[size_t(y) * h.w + x] += k * (b.texture_invert ? 1.0f - l : l);
			}
	}
	if (b.soften >= 1.0f) {
		tent(h, b.soften);
		if (lifted && !hard_extent)
			tent(extent, b.soften);
	}
	const Map &hreg = (lifted || hard_extent) ? extent : h;
	// Heights past the canvas repeat its edge: the canvas border is not an edge of the bevel.
	auto hat = [&](long x, long y) { return h.get(std::min(std::max(x, 0L), long(h.w - 1)), std::min(std::max(y, 0L), long(h.h - 1))); };

	const float ar = b.angle * float(M_PI) / 180.0f, er = b.altitude * float(M_PI) / 180.0f;
	const float sa = std::sin(ar), ca = std::cos(ar), se = std::sin(er), ce = std::cos(er);
	const float lv[3] = { ca * ce, -sa * ce, se };
	const bool reach_past = g.paint == BevelPaint::Both || (g.paint == BevelPaint::Outer && b.technique != Effect::BevelTechnique::Smooth && !hard_extent);
	auto on_bevel = [&](long x, long y) {
		if (hreg.get(x, y) > BEVEL_H_EPS)
			return true;
		if (!reach_past)
			return false;
		return hreg.get(x + 1, y) > BEVEL_H_EPS || hreg.get(x - 1, y) > BEVEL_H_EPS || hreg.get(x, y + 1) > BEVEL_H_EPS || hreg.get(x, y - 1) > BEVEL_H_EPS;
	};
	const std::vector<float> gloss = contour_lut(b.contour.get());
	auto shade_into = [&](float depth, bool outer_region, Map &hi, Map &sh) {
		hi = Map(shape.w, shape.h);
		sh = Map(shape.w, shape.h);
		for (long y = 0; y < shape.h; ++y)
			for (long x = 0; x < shape.w; ++x) {
				const size_t i = size_t(y) * shape.w + size_t(x);
				const float gx = (hat(x + 1, y) - hat(x - 1, y)) * 0.5f * depth;
				const float gy = (hat(x, y + 1) - hat(x, y - 1)) * 0.5f * depth;
				const float len = std::sqrt(gx * gx + gy * gy + 1.0f);
				const float shade = (-gx * lv[0] + -gy * lv[1] + lv[2]) / len;
				const float region = !outer_region ? shape.v[i] : ((shape.v[i] < 1.0f - INSIDE_EPS && on_bevel(x, y)) ? 1.0f : 0.0f);
				const float k = (gloss.empty() ? shade : lut_at(gloss, shade)) - se;
				if (k > 0.0f)
					hi.v[i] = clamp01(k / std::max(1.0f - se, 1e-3f)) * region;
				else
					sh.v[i] = clamp01(-k / std::max(se, 1e-3f)) * region;
			}
	};
	paint_out = g.paint;
	if (g.paint != BevelPaint::Both) {
		shade_into(g.depth, g.paint == BevelPaint::Outer, hi_out, sh_out);
		return;
	}
	Map hi, sh, ho, so;
	shade_into(g.depth, false, hi, sh);
	shade_into(g.pillow ? -g.depth : g.depth, true, ho, so);
	hi_out = Map(shape.w, shape.h);
	sh_out = Map(shape.w, shape.h);
	for (size_t i = 0; i < shape.v.size(); ++i) {
		const float s = shape.v[i], keep = 1.0f - std::min(s, 1.0f);
		hi_out.v[i] = (s > INSIDE_EPS ? hi.v[i] : 0.0f) + ho.v[i] * keep;
		sh_out.v[i] = (s > INSIDE_EPS ? sh.v[i] : 0.0f) + so.v[i] * keep;
	}
}

} // namespace core
} // namespace vgplfx
