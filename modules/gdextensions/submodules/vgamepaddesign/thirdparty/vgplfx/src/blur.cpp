// Soft falloffs: tent blur (two box passes), the measured Size-1 kernel, dilation and shifts.
// Port of photocraft crates/compose/src/effects/blur.rs and Map::shifted.
#include <algorithm>

#include "internal.h"

namespace vgplfx {
namespace core {

namespace {

// A box width as the blurs use it: at least 1, at most MAX_REACH, 1 for NaN.
float box_width(float w) {
	if (std::isnan(w))
		return 1.0f;
	return clampf(w, 1.0f, MAX_REACH);
}

// Normalised weights of a centred box of (fractional) width w.
std::vector<float> box_weights(float w) {
	w = box_width(w);
	const float half = w / 2.0f;
	const long r = std::max(0L, long(std::ceil(half - 0.5f)));
	std::vector<float> v;
	float sum = 0;
	for (long i = -r; i <= r; ++i) {
		float x = std::max(0.0f, std::min(float(i) + 0.5f, half) - std::max(float(i) - 0.5f, -half));
		v.push_back(x);
		sum += x;
	}
	for (float &x : v)
		x /= sum;
	return v;
}

// (r, end-tap weight f, 1/width).
void box_geom(float bw, long &r, double &f, double &norm) {
	bw = box_width(bw);
	const float half = bw / 2.0f;
	r = std::max(0L, long(std::ceil(half - 0.5f)));
	f = double(clampf(half - (float(r) - 0.5f), 0.0f, 1.0f));
	norm = 1.0 / double(bw);
}

// One box pass over src (zero outside) evaluated at x0 .. x0 + dst.size(), as a running sum.
void box_line(const std::vector<double> &src, long x0, std::vector<double> &dst, float bw) {
	const long n = long(src.size());
	long r;
	double f, norm;
	box_geom(bw, r, f, norm);
	auto at = [&](long i) { return (i >= 0 && i < n) ? src[size_t(i)] : 0.0; };
	if (r == 0) {
		for (size_t k = 0; k < dst.size(); ++k)
			dst[k] = at(x0 + long(k));
		return;
	}
	double inner = 0;
	long last_covered = LONG_MIN;
	for (long x = x0 - (r - 1); x <= x0 + (r - 1); ++x)
		inner += at(x);
	for (long x = x0 + (r - 1); x >= x0 - (r - 1); --x) {
		if (at(x) != 0.0) {
			last_covered = x;
			break;
		}
	}
	for (size_t k = 0; k < dst.size(); ++k) {
		const long x = x0 + long(k);
		dst[k] = (inner + f * (at(x - r) + at(x + r))) * norm;
		const double entering = at(x + r);
		inner += entering - at(x - r + 1);
		if (entering != 0.0)
			last_covered = x + r;
		// Cancellation can leave positive residue after the last covered pixel leaves.
		if (last_covered < x - r + 2)
			inner = 0.0;
	}
}

// Two box passes along a line (exactly the convolution with tent_kernel, zero outside).
void tent_line(const float *src, float *dst, size_t n, float bw) {
	long r;
	double f, norm;
	box_geom(bw, r, f, norm);
	std::vector<double> s(n);
	for (size_t i = 0; i < n; ++i)
		s[i] = double(src[i]);
	std::vector<double> mid(n + 2 * size_t(r), 0.0);
	box_line(s, -r, mid, bw);
	std::vector<double> out(n, 0.0);
	box_line(mid, r, out, bw);
	for (size_t i = 0; i < n; ++i)
		dst[i] = float(out[i]);
}

} // namespace

void tent_kernel(float w, int &radius, std::vector<float> &t) {
	const std::vector<float> b = box_weights(w);
	const size_t n = b.size() * 2 - 1;
	t.assign(n, 0.0f);
	for (size_t i = 0; i < b.size(); ++i)
		for (size_t j = 0; j < b.size(); ++j)
			t[i + j] += b[i] * b[j];
	radius = int((n - 1) / 2);
}

bool box_end_taps(float w, float &end, float &next) {
	const std::vector<float> b = box_weights(w);
	if (b.size() < 2)
		return false;
	end = b[b.size() - 1];
	next = b[b.size() - 2];
	return true;
}

void tent(Map &m, float w) {
	int radius;
	std::vector<float> k;
	tent_kernel(w, radius, k);
	if (radius == 0 || m.v.empty())
		return;
	const int W = m.w, H = m.h;
	std::vector<float> a(m.v.size());
	for (int y = 0; y < H; ++y)
		tent_line(&m.v[size_t(y) * W], &a[size_t(y) * W], size_t(W), w);
	// columns
	std::vector<float> col(static_cast<size_t>(H)), out(static_cast<size_t>(H));
	for (int x = 0; x < W; ++x) {
		for (int y = 0; y < H; ++y)
			col[size_t(y)] = a[size_t(y) * W + x];
		tent_line(col.data(), out.data(), size_t(H), w);
		for (int y = 0; y < H; ++y)
			m.v[size_t(y) * W + x] = out[size_t(y)];
	}
}

void blur(Map &m, float size) {
	if (std::isfinite(size))
		tent(m, size);
}

void size_one_blur(Map &m) {
	const int w = m.w, h = m.h;
	if (w == 0 || h == 0)
		return;
	const float t0 = 0.25f, t1 = 0.5f, t2 = 0.25f;
	std::vector<float> a(m.v.size());
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			a[size_t(y) * w + x] = t0 * m.get(x - 1, y) + t1 * m.get(x, y) + t2 * m.get(x + 1, y);
	auto at = [&](long x, long y) { return (x < 0 || y < 0 || x >= w || y >= h) ? 0.0f : a[size_t(y) * w + size_t(x)]; };
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			m.v[size_t(y) * w + x] = t0 * at(x, y - 1) + t1 * at(x, y) + t2 * at(x, y + 1);
}

Map dilate(const Map &s, float r) {
	if (r <= 0.0f)
		return s;
	const std::vector<float> d = dist_outside_by(s, Metric::Chamfer);
	Map out = s;
	for (size_t i = 0; i < out.v.size(); ++i) {
		float &o = out.v[i];
		// Partly covered pixels (distance sentinel < 0) grow by r from their own coverage.
		o = d[i] < 0.0f ? std::min(o + r, 1.0f) : std::max(o, clamp01(r + 0.5f - d[i]));
	}
	return out;
}

Map shifted(const Map &m, float dx, float dy, float outside) {
	Map out(m.w, m.h, 0.0f);
	auto reach = [](float d) { return std::isfinite(d) ? clampf(d, -1.0e9f, 1.0e9f) : 0.0f; };
	dx = reach(dx);
	dy = reach(dy);
	const float fx = std::floor(dx), fy = std::floor(dy);
	const float ax = dx - fx, ay = dy - fy;
	auto s = [&](long x, long y) { return (x < 0 || y < 0 || x >= m.w || y >= m.h) ? outside : m.v[size_t(y) * m.w + size_t(x)]; };
	for (long y = 0; y < m.h; ++y) {
		for (long x = 0; x < m.w; ++x) {
			const long sx = x - long(fx), sy = y - long(fy);
			const float v00 = s(sx, sy), v10 = s(sx - 1, sy), v01 = s(sx, sy - 1), v11 = s(sx - 1, sy - 1);
			const float top = v00 * (1.0f - ax) + v10 * ax;
			const float bot = v01 * (1.0f - ax) + v11 * ax;
			out.v[size_t(y) * m.w + size_t(x)] = top * (1.0f - ay) + bot * ay;
		}
	}
	return out;
}

} // namespace core
} // namespace vgplfx
