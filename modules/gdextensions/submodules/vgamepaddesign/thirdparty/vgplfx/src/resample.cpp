// Image resampling for rendering a label at another size: premultiplied, separable Mitchell-Netravali
// (B = C = 1/3) filter, widened by 1/scale when shrinking so it averages the pixels it covers.
#include <algorithm>
#include <cmath>

#include "vgplfx/image.h"

namespace vgplfx {

namespace {

float mitchell(float x) {
	x = std::fabs(x);
	if (x < 1.0f)
		return (7.0f * x * x * x - 12.0f * x * x + 16.0f / 3.0f) / 6.0f;
	if (x < 2.0f)
		return (-7.0f / 3.0f * x * x * x + 12.0f * x * x - 20.0f * x + 32.0f / 3.0f) / 6.0f;
	return 0.0f;
}

struct Taps {
	int first = 0;
	std::vector<float> w;
};

// Taps of destination samples 0..n-1 along one axis: destination corner coordinate U maps to source
// corner coordinate (U - dst_anchor) / scale + src_anchor. Weights are normalised over the whole
// kernel; pixels past the source edge take the `outside` colour (transparent for a cropped label).
std::vector<Taps> axis_taps(int n, float scale, float src_anchor, float dst_anchor) {
	const float widen = scale < 1.0f ? 1.0f / scale : 1.0f;
	const float support = 2.0f * widen;
	std::vector<Taps> out(size_t(n > 0 ? n : 0));
	for (int u = 0; u < n; ++u) {
		const float centre = (float(u) + 0.5f - dst_anchor) / scale + src_anchor - 0.5f; // source pixel-centre coordinates
		const int lo = int(std::floor(centre - support)), hi = int(std::ceil(centre + support));
		Taps &t = out[size_t(u)];
		t.first = lo;
		float sum = 0.0f;
		for (int i = lo; i <= hi; ++i) {
			const float wt = mitchell((float(i) - centre) / widen);
			t.w.push_back(wt);
			sum += wt;
		}
		if (sum != 0.0f)
			for (float &wt : t.w)
				wt /= sum;
	}
	return out;
}

struct P4 {
	float r = 0, g = 0, b = 0, a = 0;
};

} // namespace

ImageRGBA resample(const ImageRGBA &src, float scale, float anchor_x, float anchor_y, int &out_anchor_x, int &out_anchor_y, const Pixel &outside) {
	out_anchor_x = int(std::lround(anchor_x));
	out_anchor_y = int(std::lround(anchor_y));
	if (!(scale > 0.0f) || !std::isfinite(scale) || src.empty() || scale == 1.0f)
		return src;
	// The anchor lands on a whole destination pixel corner, far enough in that the source's left/top
	// edge (corner 0) maps to a coordinate >= 0.
	const int ax = int(std::ceil(anchor_x * scale - 1e-4f)), ay = int(std::ceil(anchor_y * scale - 1e-4f));
	const int W = std::max(int(std::ceil(float(ax) + (float(src.w) - anchor_x) * scale - 1e-4f)), 1);
	const int H = std::max(int(std::ceil(float(ay) + (float(src.h) - anchor_y) * scale - 1e-4f)), 1);
	out_anchor_x = ax;
	out_anchor_y = ay;
	const std::vector<Taps> tx = axis_taps(W, scale, anchor_x, float(ax));
	const std::vector<Taps> ty = axis_taps(H, scale, anchor_y, float(ay));

	// Premultiply, then filter rows, then columns.
	const P4 out_pre{ outside.r * outside.a, outside.g * outside.a, outside.b * outside.a, outside.a };
	std::vector<P4> pre(src.px.size());
	for (size_t i = 0; i < pre.size(); ++i) {
		const Pixel &p = src.px[i];
		pre[i] = P4{ p.r * p.a, p.g * p.a, p.b * p.a, p.a };
	}
	std::vector<P4> rows(size_t(W) * size_t(src.h));
	for (int y = 0; y < src.h; ++y)
		for (int x = 0; x < W; ++x) {
			const Taps &t = tx[size_t(x)];
			P4 acc;
			for (size_t k = 0; k < t.w.size(); ++k) {
				const int sx = t.first + int(k);
				const P4 &p = (sx < 0 || sx >= src.w) ? out_pre : pre[size_t(y) * size_t(src.w) + size_t(sx)];
				const float wt = t.w[k];
				acc.r += p.r * wt;
				acc.g += p.g * wt;
				acc.b += p.b * wt;
				acc.a += p.a * wt;
			}
			rows[size_t(y) * size_t(W) + size_t(x)] = acc;
		}
	ImageRGBA out(W, H);
	for (int y = 0; y < H; ++y) {
		const Taps &t = ty[size_t(y)];
		for (int x = 0; x < W; ++x) {
			P4 acc;
			for (size_t k = 0; k < t.w.size(); ++k) {
				const int sy = t.first + int(k);
				const P4 &p = (sy < 0 || sy >= src.h) ? out_pre : rows[size_t(sy) * size_t(W) + size_t(x)];
				const float wt = t.w[k];
				acc.r += p.r * wt;
				acc.g += p.g * wt;
				acc.b += p.b * wt;
				acc.a += p.a * wt;
			}
			// The filter's small negative lobes can overshoot: clamp to a valid premultiplied pixel.
			const float a = std::min(std::max(acc.a, 0.0f), 1.0f);
			Pixel &o = out.at(x, y);
			if (a < 0.5f / 255.0f)
				continue;
			o.a = a;
			o.r = std::min(std::max(acc.r, 0.0f), a) / a;
			o.g = std::min(std::max(acc.g, 0.0f), a) / a;
			o.b = std::min(std::max(acc.b, 0.0f), a) / a;
		}
	}
	return out;
}

} // namespace vgplfx
