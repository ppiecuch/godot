// Distance fields: exact Euclidean (Felzenszwalb & Huttenlocher) and the 5x5 chamfer.
// Port of photocraft crates/compose/src/effects/distance.rs (single-threaded).
#include <algorithm>
#include <limits>

#include "internal.h"

namespace vgplfx {
namespace core {

namespace {

constexpr float INF = 1e20f;
constexpr float CHAMFER_INF = 1e20f;

// 1D squared distance transform.
void dt1(const float *f, float *out, size_t n, size_t *v, float *z, size_t *near) {
	size_t k = 0;
	v[0] = 0;
	z[0] = -std::numeric_limits<float>::infinity();
	z[1] = std::numeric_limits<float>::infinity();
	for (size_t q = 1; q < n; ++q) {
		for (;;) {
			const size_t p = v[k];
			const float s = ((f[q] + float(q * q)) - (f[p] + float(p * p))) / (2.0f * float(q) - 2.0f * float(p));
			if (s <= z[k] && k > 0) {
				--k;
				continue;
			}
			if (s <= z[k]) {
				v[0] = q;
				z[0] = -std::numeric_limits<float>::infinity();
				z[1] = std::numeric_limits<float>::infinity();
				break;
			}
			++k;
			v[k] = q;
			z[k] = s;
			z[k + 1] = std::numeric_limits<float>::infinity();
			break;
		}
	}
	k = 0;
	for (size_t q = 0; q < n; ++q) {
		while (z[k + 1] < float(q))
			++k;
		const size_t p = v[k];
		const float d = float(q) - float(p);
		out[q] = d * d + f[p];
		near[q] = p;
	}
}

// Chamfer transform from per-pixel start values (CHAMFER_INF = not a seed).
void chamfer_from(std::vector<float> &d, int w, int h, std::vector<size_t> *near_out) {
	const float S2 = 1.41421356f, S5 = 2.236068f;
	struct Step {
		int ox, oy;
		float wt;
	};
	const Step FWD[8] = { { -1, 0, 1.0f }, { -1, -1, S2 }, { 0, -1, 1.0f }, { 1, -1, S2 }, { -1, -2, S5 }, { 1, -2, S5 }, { -2, -1, S5 }, { 2, -1, S5 } };
	std::vector<size_t> near;
	if (near_out) {
		near.resize(size_t(w) * size_t(h));
		for (size_t i = 0; i < near.size(); ++i)
			near[i] = i;
	}
	auto relax = [&](int x, int y, int sign) {
		const size_t i = size_t(y) * w + x;
		float best = d[i];
		size_t bn = near_out ? near[i] : 0;
		for (const Step &st : FWD) {
			const int nx = x + st.ox * sign, ny = y + st.oy * sign;
			if (nx < 0 || ny < 0 || nx >= w || ny >= h)
				continue;
			const size_t j = size_t(ny) * w + nx;
			const float c = d[j] + st.wt;
			if (c < best) {
				best = c;
				if (near_out)
					bn = near[j];
			}
		}
		d[i] = best;
		if (near_out)
			near[i] = bn;
	};
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			relax(x, y, 1);
	for (int y = h - 1; y >= 0; --y)
		for (int x = w - 1; x >= 0; --x)
			relax(x, y, -1);
	if (near_out)
		*near_out = std::move(near);
}

} // namespace

void edt_nearest(const std::vector<uint8_t> &inside_mask, int w, int h, std::vector<float> &dist, std::vector<uint32_t> &nearest) {
	const size_t total = size_t(w) * size_t(h);
	if (total == 0 || inside_mask.size() != total) {
		dist.assign(inside_mask.size(), INF);
		nearest.assign(inside_mask.size(), 0);
		return;
	}
	const size_t n = size_t(std::max(w, h));
	std::vector<float> f(n), o(n), z(n + 1);
	std::vector<size_t> v(n), near(n);
	// columns
	std::vector<float> gc(total);
	std::vector<uint32_t> nc(total);
	for (int x = 0; x < w; ++x) {
		for (int y = 0; y < h; ++y)
			f[size_t(y)] = inside_mask[size_t(y) * w + x] ? 0.0f : INF;
		dt1(f.data(), o.data(), size_t(h), v.data(), z.data(), near.data());
		for (int y = 0; y < h; ++y) {
			gc[size_t(x) * h + y] = o[size_t(y)];
			nc[size_t(x) * h + y] = uint32_t(near[size_t(y)]);
		}
	}
	dist.assign(total, 0.0f);
	nearest.assign(total, 0);
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x)
			f[size_t(x)] = gc[size_t(x) * h + y];
		dt1(f.data(), o.data(), size_t(w), v.data(), z.data(), near.data());
		for (int x = 0; x < w; ++x) {
			dist[size_t(y) * w + x] = std::sqrt(o[size_t(x)]);
			const size_t px = near[size_t(x)];
			nearest[size_t(y) * w + x] = uint32_t(size_t(nc[px * h + y]) * w + px);
		}
	}
}

std::vector<float> dist_outside_by(const Map &s, Metric m) {
	const size_t total = s.v.size();
	std::vector<float> out(total);
	if (m == Metric::Chamfer) {
		// Seeds start at their sub-pixel edge offset (1 - coverage).
		std::vector<float> d(total);
		for (size_t i = 0; i < total; ++i)
			d[i] = s.v[i] > INSIDE_EPS ? 1.0f - std::min(s.v[i], 1.0f) : CHAMFER_INF;
		chamfer_from(d, s.w, s.h, nullptr);
		for (size_t i = 0; i < total; ++i)
			out[i] = s.v[i] > INSIDE_EPS ? -0.5f : d[i] - 0.5f;
		return out;
	}
	std::vector<uint8_t> in(total);
	for (size_t i = 0; i < total; ++i)
		in[i] = s.v[i] > INSIDE_EPS;
	std::vector<float> d;
	std::vector<uint32_t> near;
	edt_nearest(in, s.w, s.h, d, near);
	for (size_t i = 0; i < total; ++i)
		out[i] = in[i] ? -0.5f : d[i] - 0.5f + (1.0f - std::min(s.v[near[i]], 1.0f));
	return out;
}

std::vector<float> dist_inside(const Map &s) {
	const size_t total = s.v.size();
	std::vector<uint8_t> outside(total);
	for (size_t i = 0; i < total; ++i)
		outside[i] = s.v[i] <= INSIDE_EPS;
	std::vector<float> d;
	std::vector<uint32_t> near;
	edt_nearest(outside, s.w, s.h, d, near);
	std::vector<float> out(total);
	for (size_t i = 0; i < total; ++i)
		out[i] = outside[i] ? -0.5f : d[i] - 0.5f;
	return out;
}

Map local_coverage(const Map &s) {
	Map out = s;
	for (int y = 0; y < s.h; ++y) {
		for (int x = 0; x < s.w; ++x) {
			const float a = s.get(x, y);
			if (a <= INSIDE_EPS)
				continue;
			float mx = a;
			for (int dy = -1; dy <= 1; ++dy)
				for (int dx = -1; dx <= 1; ++dx)
					mx = std::max(mx, s.get(x + dx, y + dy));
			out.v[size_t(y) * s.w + x] = std::min(a / mx, 1.0f);
		}
	}
	return out;
}

std::vector<float> stroke_inside_distance(const Map &s, bool raster) {
	// Partly covered edge pixels start at their local coverage.
	std::vector<float> seeds = local_coverage(s).v;
	for (size_t i = 0; i < seeds.size(); ++i) {
		const float alpha = s.v[i];
		if (alpha <= INSIDE_EPS)
			seeds[i] = 0.0f;
		else if (seeds[i] < 1.0f - INSIDE_EPS)
			; // keep
		else
			seeds[i] = CHAMFER_INF;
	}
	chamfer_from(seeds, s.w, s.h, nullptr);
	for (size_t i = 0; i < seeds.size(); ++i) {
		const float alpha = s.v[i], d = seeds[i];
		if (alpha <= INSIDE_EPS)
			seeds[i] = -0.5f;
		else if (raster && alpha < 1.0f && d > 1.0f)
			seeds[i] = 0.0f; // translucent raster interiors also take the stroke
		else
			seeds[i] = d - 0.5f;
	}
	return seeds;
}

} // namespace core
} // namespace vgplfx
