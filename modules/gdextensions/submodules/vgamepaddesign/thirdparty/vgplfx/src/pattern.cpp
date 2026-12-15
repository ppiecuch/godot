// Pattern tiling: placement (origin, rotation, scale) and wrapped bilinear sampling with area
// taps when minifying. Port of photocraft compose/pattern.rs.
#include <algorithm>

#include "internal.h"

namespace vgplfx {
namespace core {

namespace {

constexpr int MAX_TAPS = 8;

struct P4 {
	float r = 0, g = 0, b = 0, a = 0;
};

P4 texel_premul(const ImageRGBA &t, long x, long y) {
	long xi = x % t.w, yi = y % t.h;
	if (xi < 0)
		xi += t.w;
	if (yi < 0)
		yi += t.h;
	const Pixel &p = t.px[size_t(yi) * size_t(t.w) + size_t(xi)];
	return P4{ p.r * p.a, p.g * p.a, p.b * p.a, p.a };
}

P4 sample_premul(const ImageRGBA &t, double u, double v) {
	u -= 0.5;
	v -= 0.5;
	const double x0 = std::floor(u), y0 = std::floor(v);
	const float fx = float(u - x0), fy = float(v - y0);
	P4 acc;
	const float wy[2] = { 1.0f - fy, fy }, wx[2] = { 1.0f - fx, fx };
	for (int dy = 0; dy < 2; ++dy) {
		if (wy[dy] == 0.0f)
			continue;
		for (int dx = 0; dx < 2; ++dx) {
			if (wx[dx] == 0.0f)
				continue;
			const P4 p = texel_premul(t, long(x0) + dx, long(y0) + dy);
			const float k = wx[dx] * wy[dy];
			acc.r += p.r * k;
			acc.g += p.g * k;
			acc.b += p.b * k;
			acc.a += p.a * k;
		}
	}
	return acc;
}

Pixel unpremultiply(const P4 &a) {
	if (a.a <= 0.0f)
		return Pixel();
	return Pixel{ a.r / a.a, a.g / a.a, a.b / a.a, std::min(a.a, 1.0f) };
}

} // namespace

Placement Placement::anchored(double ax, double ay, bool link, float phase_x, float phase_y, float scale, float angle) {
	Placement p;
	p.ox = (link ? ax : 0.0) + double(phase_x);
	p.oy = (link ? ay : 0.0) + double(phase_y);
	const double s = double(scale);
	p.inv_scale = (std::isfinite(s) && s > 0.0) ? 1.0 / std::max(s, 1e-6) : 1.0;
	const double a = double(angle) * M_PI / 180.0;
	p.c = std::cos(a);
	p.s = std::sin(a);
	return p;
}

void Placement::map(double x, double y, double &u, double &v) const {
	const double dx = x - ox, dy = y - oy;
	u = (dx * c - dy * s) * inv_scale;
	v = (dx * s + dy * c) * inv_scale;
}

Pixel pattern_sample_area(const ImageRGBA &tile, const Placement &p, double x, double y) {
	if (tile.empty())
		return Pixel();
	const float sc = float(p.inv_scale);
	const int n = (std::isfinite(sc) && sc > 1.0f) ? std::min(int(std::ceil(sc)), MAX_TAPS) : 1;
	double u, v;
	if (n == 1) {
		p.map(x, y, u, v);
		return unpremultiply(sample_premul(tile, u, v));
	}
	P4 acc;
	for (int j = 0; j < n; ++j) {
		for (int i = 0; i < n; ++i) {
			p.map(x + (i + 0.5) / n - 0.5, y + (j + 0.5) / n - 0.5, u, v);
			const P4 q = sample_premul(tile, u, v);
			acc.r += q.r;
			acc.g += q.g;
			acc.b += q.b;
			acc.a += q.a;
		}
	}
	const float k = 1.0f / float(n * n);
	acc.r *= k;
	acc.g *= k;
	acc.b *= k;
	acc.a *= k;
	return unpremultiply(acc);
}

} // namespace core
} // namespace vgplfx
