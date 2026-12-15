// Gradients: Photoshop interpolation baked into dense linear stops, sampling, the gradient
// parameter per pixel and the whole-pixel layout. Port of photocraft io/gradient_bake.rs,
// effects/paint.rs (gradient_t, PreparedGradient) and fill_layout.rs.
#include <algorithm>
#include <array>

#include "internal.h"

namespace vgplfx {
namespace core {

namespace {

using V3 = std::array<float, 3>;

float lin(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
float enc(float c) {
	c = clamp01(c);
	return c <= 0.0031308f ? 12.92f * c : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

V3 to_oklab(V3 rgb) {
	const float r = lin(rgb[0]), g = lin(rgb[1]), b = lin(rgb[2]);
	const float l = std::cbrt(0.41222146f * r + 0.53633255f * g + 0.051445995f * b);
	const float m = std::cbrt(0.2119035f * r + 0.6806995f * g + 0.10739696f * b);
	const float s = std::cbrt(0.08830246f * r + 0.28171885f * g + 0.6299787f * b);
	return V3{ 0.21045426f * l + 0.7936178f * m - 0.004072047f * s, 1.9779985f * l - 2.4285922f * m + 0.4505937f * s,
		0.025904037f * l + 0.78277177f * m - 0.80867577f * s };
}

V3 from_oklab(V3 p) {
	const float l = std::pow(p[0] + 0.39633778f * p[1] + 0.21580376f * p[2], 3.0f);
	const float m = std::pow(p[0] - 0.105561346f * p[1] - 0.06385417f * p[2], 3.0f);
	const float s = std::pow(p[0] - 0.08948418f * p[1] - 1.2914855f * p[2], 3.0f);
	return V3{ enc(4.0767417f * l - 3.3077116f * m + 0.23096994f * s), enc(-1.268438f * l + 2.6097574f * m - 0.34131938f * s),
		enc(-0.0041960863f * l - 0.7034186f * m + 1.7076147f * s) };
}

V3 into_space(GradientMethod m, V3 c) {
	switch (m) {
		case GradientMethod::Classic:
			return c;
		case GradientMethod::Linear:
			return V3{ lin(c[0]), lin(c[1]), lin(c[2]) };
		default:
			return to_oklab(c);
	}
}

V3 out_of_space(GradientMethod m, V3 p) {
	switch (m) {
		case GradientMethod::Classic:
			return V3{ clamp01(p[0]), clamp01(p[1]), clamp01(p[2]) };
		case GradientMethod::Linear:
			return V3{ enc(p[0]), enc(p[1]), enc(p[2]) };
		default:
			return from_oklab(p);
	}
}

const float SMOOTH_EASE[17] = { 0.0f, 0.0438f, 0.099f, 0.1644f, 0.2303f, 0.2988f, 0.3667f, 0.433f, 0.4974f, 0.5642f, 0.6302f, 0.6985f, 0.7656f, 0.8333f, 0.8945f, 0.9517f, 1.0f };

float smooth_ease(float u) {
	const float x = clamp01(u) * 16.0f;
	const int i = std::min(int(std::floor(x)), 15);
	return SMOOTH_EASE[i] + (SMOOTH_EASE[i + 1] - SMOOTH_EASE[i]) * (x - float(i));
}

struct Stop {
	float t;
	V3 c;
};

V3 eval(const std::vector<Stop> &stops, const std::vector<float> &mids, float smooth, float t, GradientMethod m) {
	const size_t n = stops.size();
	if (n == 0)
		return V3{ 0, 0, 0 };
	if (t <= stops[0].t || n < 2)
		return stops[0].c;
	if (t >= stops[n - 1].t)
		return stops[n - 1].c;
	size_t i = 0;
	for (size_t k = 0; k + 1 < n; ++k)
		if (t >= stops[k].t && t <= stops[k + 1].t) {
			i = k;
			break;
		}
	const float t0 = stops[i].t, t1 = stops[i + 1].t;
	const float h = std::max(t1 - t0, 1e-6f);
	float u = (t - t0) / h;
	const float mid = clampf(i < mids.size() ? mids[i] : 0.5f, 0.05f, 0.95f);
	u = u <= mid ? 0.5f * u / mid : 0.5f + 0.5f * (u - mid) / (1.0f - mid);
	const V3 &p0 = stops[i].c, &p1 = stops[i + 1].c;
	V3 out;
	if (m == GradientMethod::Smooth) {
		const float e = smooth_ease(u);
		for (int c = 0; c < 3; ++c)
			out[c] = p0[c] + (p1[c] - p0[c]) * e;
		return out;
	}
	auto tangent = [&](size_t k) {
		size_t a, b;
		if (k == 0) {
			a = 0;
			b = 1;
		} else if (k == n - 1) {
			a = n - 2;
			b = n - 1;
		} else {
			a = k - 1;
			b = k + 1;
		}
		const float d = std::max(stops[b].t - stops[a].t, 1e-6f);
		const float half = (k == 0 || k == n - 1) ? 0.5f : 1.0f;
		V3 r;
		for (int c = 0; c < 3; ++c)
			r[c] = (stops[b].c[c] - stops[a].c[c]) / d * half;
		return r;
	};
	const V3 m0 = tangent(i), m1 = tangent(i + 1);
	const float u2 = u * u, u3 = u2 * u;
	const float h00 = 2 * u3 - 3 * u2 + 1, h10 = u3 - 2 * u2 + u, h01 = -2 * u3 + 3 * u2, h11 = u3 - u2;
	for (int c = 0; c < 3; ++c) {
		const float linear = p0[c] + (p1[c] - p0[c]) * u;
		const float spline = h00 * p0[c] + h10 * h * m0[c] + h01 * p1[c] + h11 * h * m1[c];
		const float value = linear + (spline - linear) * smooth;
		const float lo = std::min(p0[c], p1[c]), hi = std::max(p0[c], p1[c]);
		out[c] = clampf(value, lo, hi);
	}
	return out;
}

bool plain(const std::vector<float> &mids) {
	for (float m : mids)
		if (std::fabs(m - 0.5f) >= 1e-3f)
			return false;
	return true;
}

constexpr int BAKE_N = 96;
constexpr float OPACITY_RESPONSE = 0.65f;

float unit(float v) { return std::isfinite(v) ? clamp01(v) : 0.0f; }

template <typename S>
std::vector<float> segment_mids(const std::vector<S> &sorted) {
	// The midpoint of the segment ending at stop k is stored on stop k.
	std::vector<float> mids;
	for (size_t k = 1; k < sorted.size(); ++k) {
		const float m = sorted[k].mid;
		mids.push_back(std::isfinite(m) ? clampf(m, 0.05f, 0.95f) : 0.5f);
	}
	return mids;
}

float sample_lin(const std::vector<std::pair<float, float>> &s, float t) {
	if (s.empty())
		return 1.0f;
	if (s.size() == 1 || t <= s[0].first)
		return s[0].second;
	auto it = std::lower_bound(s.begin(), s.end(), t, [](const std::pair<float, float> &a, float v) { return a.first < v; });
	if (it == s.end() || it == s.begin())
		return s.back().second;
	const auto &a = *(it - 1), &b = *it;
	const float k = b.first > a.first ? (t - a.first) / (b.first - a.first) : 0.0f;
	return a.second + (b.second - a.second) * k;
}

} // namespace

PreparedGradient::PreparedGradient(const Gradient &g) {
	if (g.noise) {
		// The generated ramp, used as it is (dense linear stops; no method or smoothness).
		const std::vector<Pixel> t = noise_gradient_table(g.noise_params);
		const float last = float(t.size() - 1);
		color.reserve(t.size());
		for (size_t i = 0; i < t.size(); ++i)
			color.push_back({ float(i) / last, RGB{ t[i].r, t[i].g, t[i].b } });
		if (g.noise_params.add_transparency)
			for (size_t i = 0; i < t.size(); ++i)
				opacity.push_back({ float(i) / last, t[i].a });
		else
			opacity.push_back({ 0.0f, 1.0f });
		return;
	}
	// Colours.
	std::vector<Gradient::ColorStop> cs = g.color_stops;
	for (auto &s : cs)
		s.at = unit(s.at);
	std::stable_sort(cs.begin(), cs.end(), [](const Gradient::ColorStop &a, const Gradient::ColorStop &b) { return a.at < b.at; });
	const std::vector<float> cmids = segment_mids(cs);
	const float smooth = std::isfinite(g.smoothness) ? clamp01(g.smoothness) : 0.0f;
	if (cs.size() < 2 || (smooth <= 0.0f && g.method == GradientMethod::Classic && plain(cmids))) {
		for (auto &s : cs)
			color.push_back({ s.at, s.color });
	} else {
		std::vector<Stop> pts;
		for (auto &s : cs)
			pts.push_back(Stop{ s.at, into_space(g.method, V3{ s.color.r, s.color.g, s.color.b }) });
		for (int k = 0; k <= BAKE_N; ++k) {
			const float t = float(k) / float(BAKE_N);
			const V3 rgb = out_of_space(g.method, eval(pts, cmids, smooth, t, g.method));
			color.push_back({ t, RGB{ rgb[0], rgb[1], rgb[2] } });
		}
	}
	// Opacity (Smooth keeps Classic's opacity curve).
	std::vector<Gradient::AlphaStop> as = g.alpha_stops;
	for (auto &s : as) {
		s.at = unit(s.at);
		s.alpha = std::isfinite(s.alpha) ? clamp01(s.alpha) : 1.0f;
	}
	std::stable_sort(as.begin(), as.end(), [](const Gradient::AlphaStop &a, const Gradient::AlphaStop &b) { return a.at < b.at; });
	const std::vector<float> amids = segment_mids(as);
	const GradientMethod om = g.method == GradientMethod::Smooth ? GradientMethod::Classic : g.method;
	if (as.size() < 2 || (smooth <= 0.0f && om == GradientMethod::Classic && plain(amids))) {
		for (auto &s : as)
			opacity.push_back({ s.at, s.alpha });
	} else {
		auto into = [&](float o) {
			switch (om) {
				case GradientMethod::Linear:
					return lin(o);
				case GradientMethod::Perceptual:
					return std::cbrt(lin(o));
				default:
					return o;
			}
		};
		auto out = [&](float v) {
			if (!std::isfinite(v))
				v = 1.0f;
			float y;
			switch (om) {
				case GradientMethod::Linear:
					y = v;
					break;
				case GradientMethod::Perceptual:
					y = std::pow(std::max(v, 0.0f), 3.0f);
					break;
				default:
					return clamp01(v);
			}
			return std::pow(clamp01(y), OPACITY_RESPONSE);
		};
		std::vector<Stop> pts;
		for (auto &s : as) {
			const float o = into(s.alpha);
			pts.push_back(Stop{ s.at, V3{ o, o, o } });
		}
		for (int k = 0; k <= BAKE_N; ++k) {
			const float t = float(k) / float(BAKE_N);
			opacity.push_back({ t, out(eval(pts, amids, smooth, t, GradientMethod::Classic)[0]) });
		}
	}
}

Pixel PreparedGradient::sample(float t) const {
	Pixel p;
	if (color.empty()) {
		p.r = p.g = p.b = t;
	} else if (color.size() == 1 || t <= color[0].first) {
		p.r = color[0].second.r;
		p.g = color[0].second.g;
		p.b = color[0].second.b;
	} else {
		auto it = std::lower_bound(color.begin(), color.end(), t, [](const std::pair<float, RGB> &a, float v) { return a.first < v; });
		if (it == color.end() || it == color.begin()) {
			const RGB &c = color.back().second;
			p.r = c.r;
			p.g = c.g;
			p.b = c.b;
		} else {
			const auto &a = *(it - 1), &b = *it;
			const float k = b.first > a.first ? (t - a.first) / (b.first - a.first) : 0.0f;
			p.r = a.second.r + (b.second.r - a.second.r) * k;
			p.g = a.second.g + (b.second.g - a.second.g) * k;
			p.b = a.second.b + (b.second.b - a.second.b) * k;
		}
	}
	p.a = sample_lin(opacity, t);
	return p;
}

static void gradient_units(float angle, float w, float h, float &chord, float &len) {
	const float a = angle * float(M_PI) / 180.0f;
	const float s = std::sin(a), c = std::cos(a);
	len = std::max(std::sqrt((c * w) * (c * w) + (s * h) * (s * h)), 1.0f);
	chord = std::max(std::min(w / std::max(std::fabs(c), 1e-6f), h / std::max(std::fabs(s), 1e-6f)), 1.0f);
}

float gradient_t(GradientStyle style, float angle, float scale, bool reverse, float off_x, float off_y, const Rect &b, float x, float y) {
	const float w = float(std::max(b.width(), 1)), h = float(std::max(b.height(), 1));
	const float cx = float(b.x0) + w / 2.0f + off_x * w;
	const float cy = float(b.y0) + h / 2.0f + off_y * h;
	const float a = angle * float(M_PI) / 180.0f;
	const float s = std::sin(a), c = std::cos(a);
	const float dx = x - cx, dy = y - cy;
	const float along = dx * c - dy * s;
	const float across = dx * s + dy * c;
	float chord, len;
	gradient_units(angle, w, h, chord, len);
	chord *= std::max(scale, 1e-3f);
	len *= std::max(scale, 1e-3f);
	const float corner = 0.5f * (c - s);
	float t;
	switch (style) {
		case GradientStyle::Reflected:
			t = std::fabs((along - corner) / (chord / 2.0f));
			break;
		case GradientStyle::Radial:
			t = std::sqrt(dx * dx + dy * dy) / (len / 2.0f);
			break;
		case GradientStyle::Diamond:
			t = (std::fabs(along) + std::fabs(across)) / (len / 2.0f);
			break;
		case GradientStyle::Angle: {
			const float tau = 2.0f * float(M_PI);
			t = std::fmod(a - std::atan2(-dy, dx), tau) / tau;
			if (t < 0)
				t += 1.0f;
			break;
		}
		case GradientStyle::Linear:
		default:
			t = (along - corner) / chord + 0.5f;
			break;
	}
	t = clamp01(t);
	return reverse ? 1.0f - t : t;
}

void gradient_layout(GradientStyle style, float &angle, float &scale, float &off_x, float &off_y, const Rect &frame) {
	if (!(style == GradientStyle::Linear || style == GradientStyle::Reflected) || !std::isfinite(angle) || !std::isfinite(scale) || !std::isfinite(off_x) || !std::isfinite(off_y))
		return;
	const double w = double(std::max(frame.width(), 1)), h = double(std::max(frame.height(), 1));
	const double cx = double(frame.x0) + w / 2.0 + double(off_x) * w, cy = double(frame.y0) + h / 2.0 + double(off_y) * h;
	auto chord_of = [&](double a) {
		const double s = std::sin(a), c = std::cos(a);
		return std::max(std::min(w / std::max(std::fabs(c), 1e-6), h / std::max(std::fabs(s), 1e-6)), 1.0);
	};
	const double a = double(angle) * M_PI / 180.0;
	const double half = chord_of(a) * double(std::max(scale, 1e-3f)) / 2.0;
	const double dx = std::cos(a) * half, dy = -std::sin(a) * half;
	auto snap = [](double v) { return std::floor(v + 1e-4); };
	const double ex = snap(cx + dx), ey = snap(cy + dy);
	double sx, sy, mx, my;
	if (style == GradientStyle::Reflected) {
		sx = mx = cx;
		sy = my = cy;
	} else {
		sx = snap(cx - dx);
		sy = snap(cy - dy);
		mx = (sx + ex) / 2.0;
		my = (sy + ey) / 2.0;
	}
	const double vx = ex - sx, vy = ey - sy;
	const double len = std::hypot(vx, vy);
	if (len < 0.5)
		return;
	const double a2 = std::atan2(-vy, vx);
	const double span = style == GradientStyle::Reflected ? 2.0 * len : len;
	angle = float(a2 * 180.0 / M_PI);
	scale = float(span / chord_of(a2));
	off_x += float((mx - cx) / w);
	off_y += float((my - cy) / h);
}

} // namespace core
} // namespace vgplfx
