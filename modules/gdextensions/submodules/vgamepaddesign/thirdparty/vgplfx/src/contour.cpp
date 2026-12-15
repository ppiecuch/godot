// Contour transfer curves. Port of photocraft adjust_tone::curve_lut / contour_curve_lut and
// effects/paint.rs contour_lut, ranged_lut.
#include <algorithm>

#include "internal.h"

namespace vgplfx {

bool Contour::is_linear() const {
	if (points.size() < 2)
		return true;
	for (const Point &p : points)
		if (std::fabs(p.in - p.out) > 1e-4f)
			return false;
	return true;
}

namespace core {

namespace {

struct P {
	float x, y;
	bool corner;
};

std::vector<P> sorted_unique(const std::vector<Contour::Point> &pts) {
	std::vector<P> v;
	for (const Contour::Point &p : pts)
		if (std::isfinite(p.in) && std::isfinite(p.out))
			v.push_back(P{ p.in, p.out, p.corner });
	std::stable_sort(v.begin(), v.end(), [](const P &a, const P &b) { return a.x < b.x; });
	std::vector<P> out;
	for (const P &p : v)
		if (out.empty() || std::fabs(out.back().x - p.x) >= 1e-6f)
			out.push_back(p);
	return out;
}

std::vector<float> spline_lut(const std::vector<P> &pts) {
	const int N = LUT_SIZE;
	const float last = float(N - 1);
	std::vector<float> lut(static_cast<size_t>(N));
	if (pts.size() < 2) {
		for (int i = 0; i < N; ++i)
			lut[size_t(i)] = float(i) / last;
		return lut;
	}
	const size_t n = pts.size();
	std::vector<double> m2(n, 0.0);
	if (n > 2) {
		std::vector<double> c(n, 0.0), d(n, 0.0);
		for (size_t i = 1; i + 1 < n; ++i) {
			const double h0 = double(pts[i].x) - pts[i - 1].x, h1 = double(pts[i + 1].x) - pts[i].x;
			const double a = h0 / 6.0, b = (h0 + h1) / 3.0, cc = h1 / 6.0;
			const double r = (double(pts[i + 1].y) - pts[i].y) / h1 - (double(pts[i].y) - pts[i - 1].y) / h0;
			const double denom = b - a * c[i - 1];
			c[i] = cc / denom;
			d[i] = (r - a * d[i - 1]) / denom;
		}
		for (size_t i = n - 2; i >= 1; --i)
			m2[i] = d[i] - c[i] * m2[i + 1];
	}
	size_t seg = 0;
	for (int k = 0; k < N; ++k) {
		const float xv = float(k) / last;
		if (xv <= pts[0].x) {
			lut[size_t(k)] = clamp01(pts[0].y);
			continue;
		}
		if (xv >= pts[n - 1].x) {
			lut[size_t(k)] = clamp01(pts[n - 1].y);
			continue;
		}
		while (seg + 2 < n && xv > pts[seg + 1].x)
			++seg;
		const double x0 = pts[seg].x, y0 = pts[seg].y, x1 = pts[seg + 1].x, y1 = pts[seg + 1].y;
		const double h = x1 - x0, t = xv;
		const double a = (x1 - t) / h, b = (t - x0) / h;
		const double y = a * y0 + b * y1 + ((a * a * a - a) * m2[seg] + (b * b * b - b) * m2[seg + 1]) * h * h / 6.0;
		lut[size_t(k)] = clamp01(float(y));
	}
	return lut;
}

} // namespace

std::vector<float> curve_lut(const std::vector<Contour::Point> &points) {
	std::vector<P> pts = sorted_unique(points);
	bool any_corner = false;
	for (const P &p : pts)
		any_corner = any_corner || p.corner;
	if (!any_corner)
		return spline_lut(pts);
	// Each run between corner points is its own natural spline.
	std::vector<float> out;
	size_t start = 0;
	const size_t last = pts.empty() ? 0 : pts.size() - 1;
	for (size_t i = 1; i <= last; ++i) {
		if (!(pts[i].corner || i == last))
			continue;
		std::vector<P> seg(pts.begin() + long(start), pts.begin() + long(i) + 1);
		const float from = seg.front().x;
		std::vector<float> lut = spline_lut(seg);
		if (out.empty()) {
			out = lut;
		} else {
			for (size_t k = 0; k < out.size(); ++k)
				if (float(k) / float(LUT_SIZE - 1) >= from)
					out[k] = lut[k];
		}
		start = i;
	}
	return out.empty() ? spline_lut(pts) : out;
}

std::vector<float> contour_lut(const Contour *c) {
	if (!c || c->is_linear())
		return std::vector<float>();
	return curve_lut(c->points);
}

float lut_at(const std::vector<float> &l, float v) {
	if (l.empty())
		return clamp01(v);
	const float x = clamp01(std::isnan(v) ? 0.0f : v) * float(l.size() - 1);
	const size_t i = size_t(std::floor(x));
	const size_t j = std::min(i + 1, l.size() - 1);
	return l[i] + (l[j] - l[i]) * (x - float(i));
}

std::vector<float> ranged_lut(const Contour *c, float range) {
	std::vector<float> base = contour_lut(c);
	range = std::isfinite(range) ? clampf(range, 0.01f, 1.0f) : 1.0f;
	if (range >= 0.999f)
		return base;
	std::vector<float> out(static_cast<size_t>(LUT_SIZE));
	for (int k = 0; k < LUT_SIZE; ++k) {
		const float v = std::min(float(k) / float(LUT_SIZE - 1) / range, 1.0f);
		out[size_t(k)] = base.empty() ? v : lut_at(base, v);
	}
	return out;
}

bool anti_aliased_contour(const Contour *c) {
	if (!c || c->is_linear())
		return false;
	std::string n = c->name;
	for (char &ch : n)
		ch = char(std::tolower((unsigned char)ch));
	return n == "gaussian";
}

void apply_lut(Map &m, const std::vector<float> &lut) {
	if (lut.empty())
		return;
	for (float &v : m.v)
		v = lut_at(lut, v);
}

} // namespace core
} // namespace vgplfx
