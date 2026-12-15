// liblfx core internals. Algorithms ported from photocraft (storytold/photocraft,
// crates/compose/src/effects, Apache-2.0 OR MIT); see NOTICE for the pinned commit.
#pragma once

#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "vgplfx/image.h"
#include "vgplfx/style.h"

namespace vgplfx {
namespace core {

using Map = ImageF;

// A pixel counts as inside the shape above this alpha (photocraft INSIDE_EPS).
constexpr float INSIDE_EPS = 0.5f / 255.0f;
// Farthest an effect is rendered from the shape (photocraft MAX_REACH).
constexpr float MAX_REACH = 512.0f;
// Outside stroke width from which the exact EDT replaces the chamfer (photocraft STROKE_CHAMFER_MAX).
constexpr float STROKE_CHAMFER_MAX = 20.0f;

inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline bool inside(float a) { return a > INSIDE_EPS; }

// ---- blur.cpp ----
void tent(Map &m, float w); // two box passes of width w along each axis
void blur(Map &m, float size); // = tent(size) for finite sizes
void size_one_blur(Map &m); // [1/4 1/2 1/4] separable
Map dilate(const Map &s, float r); // grow by r px (chamfer metric, keeps soft edge)
Map shifted(const Map &m, float dx, float dy, float outside); // bilinear shift
void tent_kernel(float w, int &radius, std::vector<float> &weights);
bool box_end_taps(float w, float &end, float &next);

// ---- distance.cpp ----
enum class Metric { Euclidean,
	Chamfer };
// Exact squared-free Euclidean distance to the nearest `inside` pixel + its index.
void edt_nearest(const std::vector<uint8_t> &inside, int w, int h, std::vector<float> &dist, std::vector<uint32_t> &nearest);
std::vector<float> dist_outside_by(const Map &s, Metric m);
std::vector<float> dist_inside(const Map &s);
std::vector<float> stroke_inside_distance(const Map &s, bool raster);
Map local_coverage(const Map &s);

// ---- contour.cpp ----
constexpr int LUT_SIZE = 4096;
std::vector<float> curve_lut(const std::vector<Contour::Point> &pts); // natural cubic spline
std::vector<float> contour_lut(const Contour *c); // empty = identity
float lut_at(const std::vector<float> &lut, float v);
std::vector<float> ranged_lut(const Contour *c, float range); // empty = identity
bool anti_aliased_contour(const Contour *c);
void apply_lut(Map &m, const std::vector<float> &lut);

// ---- gradient.cpp ----
struct PreparedGradient {
	std::vector<std::pair<float, RGB>> color;
	std::vector<std::pair<float, float>> opacity;
	explicit PreparedGradient(const Gradient &g);
	Pixel sample(float t) const;
};
float gradient_t(GradientStyle style, float angle, float scale, bool reverse, float off_x, float off_y, const Rect &bounds, float x, float y);
// Snaps a linear/reflected gradient's end points to whole pixels (photocraft fill_layout::gradient_layout).
void gradient_layout(GradientStyle style, float &angle, float &scale, float &off_x, float &off_y, const Rect &frame);

// ---- noise_gradient.cpp ----
constexpr int NOISE_ENTRIES = 4097; // Photoshop's ramp locations 0..4096
// The noise gradient's ramp: NOISE_ENTRIES straight-alpha RGBA entries on whole 8-bit levels.
std::vector<Pixel> noise_gradient_table(const Gradient::NoiseParams &n);

// ---- blend.cpp ----
Pixel composite(BlendMode mode, const Pixel &backdrop, const Pixel &source, float opacity);
// Composites a layer effect's colour with coverage source.a. For Photoshop's "special eight" modes
// (colour/linear burn, colour/linear dodge, vivid/linear light, hard mix, difference) coverage acts like
// fill opacity: it moves the colour towards the mode's neutral colour, which is then blended in full.
// Other modes composite as composite() does.
Pixel composite_fill(BlendMode mode, const Pixel &backdrop, const Pixel &source);
float hash_noise(long x, long y);

// ---- pattern.cpp ----
struct Placement {
	double ox = 0, oy = 0, c = 1, s = 0, inv_scale = 1;
	static Placement anchored(double ax, double ay, bool link, float phase_x, float phase_y, float scale, float angle);
	void map(double x, double y, double &u, double &v) const;
};
Pixel pattern_sample_area(const ImageRGBA &tile, const Placement &p, double x, double y);

// ---- noise / offsets (effects.cpp) ----
void noise(Map &m, float amount, int x0, int y0);
void offset(float angle, float distance, float &dx, float &dy);
void spread_split(float size, float spread, float &r, float &bw);

// ---- bevel.cpp ----
enum class BevelPaint { Inner,
	Outer,
	Both };
struct BevelGeom {
	BevelPaint paint = BevelPaint::Inner;
	float width = 1, depth = 1, chisel_soft = 0;
	bool pillow = false;
};
struct BevelTexture {
	const ImageRGBA *tile = nullptr;
	Placement place;
};
BevelGeom bevel_geom(const Effect &b);
// Highlight and shadow coverage maps of a bevel on `shape`; `paint` says where they are painted.
void bevel_maps(const Map &shape, const Effect &b, const BevelTexture &tex, Map &hi, Map &sh, BevelPaint &paint);

} // namespace core
} // namespace vgplfx
