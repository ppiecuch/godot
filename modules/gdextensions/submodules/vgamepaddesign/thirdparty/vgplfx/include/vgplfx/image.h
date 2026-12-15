// liblfx - image containers (float, straight alpha).
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace vgplfx {

// Result of an operation: ok, or an error message. The core never throws.
struct Status {
	bool ok = true;
	std::string message;
	static Status success() { return Status(); }
	static Status error(std::string msg) {
		Status s;
		s.ok = false;
		s.message = std::move(msg);
		return s;
	}
	explicit operator bool() const { return ok; }
};

// Single-channel float image (coverage, distance, maps).
struct ImageF {
	int w = 0, h = 0;
	std::vector<float> v;
	ImageF() = default;
	ImageF(int w_, int h_, float fill = 0.0f) : w(w_), h(h_), v(size_t(w_ > 0 ? w_ : 0) * size_t(h_ > 0 ? h_ : 0), fill) {}
	float &at(int x, int y) { return v[size_t(y) * size_t(w) + size_t(x)]; }
	float at(int x, int y) const { return v[size_t(y) * size_t(w) + size_t(x)]; }
	// Zero outside.
	float get(long x, long y) const { return (x < 0 || y < 0 || x >= w || y >= h) ? 0.0f : v[size_t(y) * size_t(w) + size_t(x)]; }
	bool empty() const { return w <= 0 || h <= 0; }
};

// RGBA float image, straight (non-premultiplied) alpha, values 0..1, sRGB-encoded colour.
struct Pixel {
	float r = 0, g = 0, b = 0, a = 0;
};

struct ImageRGBA {
	int w = 0, h = 0;
	std::vector<Pixel> px;
	ImageRGBA() = default;
	ImageRGBA(int w_, int h_, Pixel fill = Pixel()) : w(w_), h(h_), px(size_t(w_ > 0 ? w_ : 0) * size_t(h_ > 0 ? h_ : 0), fill) {}
	Pixel &at(int x, int y) { return px[size_t(y) * size_t(w) + size_t(x)]; }
	const Pixel &at(int x, int y) const { return px[size_t(y) * size_t(w) + size_t(x)]; }
	bool empty() const { return w <= 0 || h <= 0; }
};

// Axis-aligned integer rectangle [x0, x1) x [y0, y1).
struct Rect {
	int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	int width() const { return x1 - x0; }
	int height() const { return y1 - y0; }
	bool empty() const { return x1 <= x0 || y1 <= y0; }
	Rect united(const Rect &o) const {
		if (empty())
			return o;
		if (o.empty())
			return *this;
		return Rect{ x0 < o.x0 ? x0 : o.x0, y0 < o.y0 ? y0 : o.y0, x1 > o.x1 ? x1 : o.x1, y1 > o.y1 ? y1 : o.y1 };
	}
	Rect inflated(int d) const { return Rect{ x0 - d, y0 - d, x1 + d, y1 + d }; }
};

// Resamples `src` by `scale` (premultiplied Mitchell filter, widened when shrinking). The source
// corner point (anchor_x, anchor_y), e.g. a label's baseline origin, lands exactly on the whole
// destination pixel corner returned in (out_anchor_x, out_anchor_y). The result is just large
// enough for everything the source covers. Pixels past the source's edge read as `outside`
// (transparent by default; the backdrop colour for a label on a background). scale = 1 returns the
// source unchanged.
ImageRGBA resample(const ImageRGBA &src, float scale, float anchor_x, float anchor_y, int &out_anchor_x, int &out_anchor_y,
		const Pixel &outside = Pixel());

// How float channels become 8-bit values.
//   Round:    lround(c * 255), the nearest level (liblfx's PNGs, the Photoshop comparisons).
//   Truncate: uint8_t(c * 255), the level below (what Godot's Image::convert() does from float formats).
enum class Quantize { Round,
	Truncate };

// Straight RGBA8, row-major, 4 bytes per pixel; channels clamped to 0..1 first.
void to_rgba8(const ImageRGBA &img, Quantize q, std::vector<unsigned char> &out);
unsigned char quantize_channel(float v, Quantize q);

} // namespace vgplfx
