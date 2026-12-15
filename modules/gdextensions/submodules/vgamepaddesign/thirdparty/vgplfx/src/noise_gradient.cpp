// Noise gradients (Photoshop's Gradient Type: Noise, descriptor `GrdF = ClNs`).
//
// Port of PhotoSplice crates/io/src/noise_gradient.rs (eolix/PhotoSplice @ d4223faf, MIT OR Apache-2.0, used under MIT),
// whose generator was decoded clean-room from Photoshop's own renders and reproduces them within one
// 8-bit level:
//
// * Draws come from the Park-Miller minimal standard generator (x <- 16807 x mod 2^31 - 1, started
//   from the seed; u = x / (2^31 - 1)). Each of TERMS terms takes eight draws: the amplitudes of the
//   four channels (the model's three, then transparency), then their phases.
// * A channel is a sum of sines at geometric frequencies over the ramp's 4096 locations:
//   127.5 + sum_j 127.5 q^j (1 - 2 a_j) sin 2pi(0.12 * 1.18^j * p / 4096 + phi_j), with the falloff
//   q = (0.2 + 0.7 roughness)^0.15. The sine is a 4096-step table whose step is truncated towards
//   the half turn.
// * Restrict Colors pulls a colour farther than 127.5 from mid grey back onto that sphere; channels
//   then clip to 0..255 and scale into their min..max range.
// * HSB maps the channels to hue (0..360), saturation and brightness, Lab to L (0..100) and a, b
//   (-128..127). The ramp is stored in whole 8-bit levels.
#include <algorithm>
#include <cmath>

#include "internal.h"

namespace vgplfx {
namespace core {

namespace {

constexpr int TERMS = 51;
constexpr uint64_t MODULUS = 2147483647ull; // 2^31 - 1
constexpr int STEPS = 4096; // sine table steps per turn

std::vector<double> draws(uint32_t seed) {
	std::vector<double> out(size_t(TERMS) * 8);
	uint64_t x = uint64_t(seed) % MODULUS;
	for (double &u : out) {
		x = x * 16807ull % MODULUS;
		u = double(x) / double(MODULUS);
	}
	return out;
}

// Entry k + STEPS/2 holds sin 2pi(k / STEPS + 1/2), k in -STEPS/2 .. STEPS/2.
std::vector<double> sine_table() {
	std::vector<double> t(STEPS);
	const double half = STEPS / 2;
	for (int i = 0; i < STEPS; ++i)
		t[size_t(i)] = std::sin(2.0 * M_PI * ((double(i) - half) / double(STEPS) + 0.5));
	return t;
}

// The table sine of `turns`: the step counted from the half turn, truncated towards it.
double sine_at(const std::vector<double> &table, double turns) {
	if (!std::isfinite(turns))
		return 0.0;
	const double f = turns - std::floor(turns);
	const double k = std::trunc((f - 0.5) * double(STEPS)) + double(STEPS / 2);
	// f rounding up to a whole turn lands past the end: the turn's start, sin 0.
	return (k >= 0.0 && k < double(STEPS)) ? table[size_t(k)] : 0.0;
}

// A value on whole 8-bit levels; half-way rounds down (mid grey 127.5 reads 127).
float level(double v) {
	if (!std::isfinite(v))
		v = 0.0;
	v = std::min(std::max(v, 0.0), 1.0);
	return float(std::min(std::max(std::ceil(v * 255.0 - 0.5), 0.0), 255.0) / 255.0);
}

void hsb_to_rgb(double h, double s, double v, double out[3]) {
	h = std::fmod(h, 360.0);
	if (h < 0)
		h += 360.0;
	const double c = v * s, x = c * (1.0 - std::fabs(std::fmod(h / 60.0, 2.0) - 1.0)), m = v - c;
	double r = 0, g = 0, b = 0;
	if (h < 60)
		r = c, g = x;
	else if (h < 120)
		r = x, g = c;
	else if (h < 180)
		g = c, b = x;
	else if (h < 240)
		g = x, b = c;
	else if (h < 300)
		r = x, b = c;
	else
		r = c, b = x;
	out[0] = r + m;
	out[1] = g + m;
	out[2] = b + m;
}

// Photoshop Lab (D50) to sRGB: Lab -> XYZ D50 -> Bradford -> XYZ D65 -> sRGB, clipped.
void lab_to_rgb(double L, double a, double b, double out[3]) {
	const double fy = (L + 16.0) / 116.0, fx = fy + a / 500.0, fz = fy - b / 200.0;
	auto finv = [](double t) { return t > 6.0 / 29.0 ? t * t * t : 3.0 * (6.0 / 29.0) * (6.0 / 29.0) * (t - 4.0 / 29.0); };
	const double X = 0.96422 * finv(fx), Y = finv(fy), Z = 0.82521 * finv(fz);
	const double x = 0.9555766 * X - 0.0230393 * Y + 0.0631636 * Z;
	const double y = -0.0282895 * X + 1.0099416 * Y + 0.0210077 * Z;
	const double z = 0.0122982 * X - 0.0204830 * Y + 1.3299098 * Z;
	const double lin[3] = { 3.2404542 * x - 1.5371385 * y - 0.4985314 * z, -0.9692660 * x + 1.8760108 * y + 0.0415560 * z,
		0.0556434 * x - 0.2040259 * y + 1.0572252 * z };
	for (int i = 0; i < 3; ++i) {
		const double c = std::min(std::max(lin[i], 0.0), 1.0);
		out[i] = c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055;
	}
}

} // namespace

std::vector<Pixel> noise_gradient_table(const Gradient::NoiseParams &n) {
	const std::vector<double> d = draws(n.seed);
	const std::vector<double> sine = sine_table();
	const double rough = std::isfinite(n.roughness) ? std::min(std::max(double(n.roughness), 0.0), 1.0) : 0.5;
	const double falloff = std::pow(0.2 + 0.7 * rough, 0.15);
	const double lacunarity = double(1.18f); // Photoshop's is the single-precision 1.18
	double freq[TERMS], weight[TERMS];
	for (int j = 0; j < TERMS; ++j) {
		freq[j] = 0.12 * std::pow(lacunarity, j) / 4096.0;
		weight[j] = 127.5 * std::pow(falloff, j);
	}
	auto channel = [&](int c, double p) {
		double v = 127.5;
		for (int j = 0; j < TERMS; ++j) {
			const double a = d[size_t(8 * j + c)], phase = d[size_t(8 * j + 4 + c)];
			v += weight[j] * (1.0 - 2.0 * a) * sine_at(sine, freq[j] * p + phase);
		}
		return v;
	};
	auto bound = [&](int c, double &lo, double &hi) {
		auto fin = [](float v, float def) { return double(std::isfinite(v) ? std::min(std::max(v, 0.0f), 1.0f) : def); };
		lo = fin(n.min[c], 0.0f);
		hi = std::max(fin(n.max[c], 1.0f), lo); // a minimum above the maximum keeps the minimum
	};
	auto scale = [&](int c, double raw) {
		double lo, hi;
		bound(c, lo, hi);
		return lo + (hi - lo) * std::min(std::max(raw, 0.0), 255.0) / 255.0;
	};
	std::vector<Pixel> out(static_cast<size_t>(NOISE_ENTRIES));
	for (int i = 0; i < NOISE_ENTRIES; ++i) {
		const double p = double(i);
		double v[3] = { channel(0, p), channel(1, p), channel(2, p) };
		if (n.restrict_colors) {
			const double dx = v[0] - 127.5, dy = v[1] - 127.5, dz = v[2] - 127.5;
			const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
			if (len > 127.5) {
				const double k = 127.5 / len;
				v[0] = 127.5 + dx * k;
				v[1] = 127.5 + dy * k;
				v[2] = 127.5 + dz * k;
			}
		}
		const double a = scale(0, v[0]), b = scale(1, v[1]), c = scale(2, v[2]);
		double rgb[3];
		switch (n.model) {
			case Gradient::NoiseParams::Model::Hsb:
				hsb_to_rgb(a * 360.0, b, c, rgb);
				break;
			case Gradient::NoiseParams::Model::Lab:
				lab_to_rgb(a * 100.0, b * 255.0 - 128.0, c * 255.0 - 128.0, rgb);
				break;
			default:
				rgb[0] = a;
				rgb[1] = b;
				rgb[2] = c;
		}
		const double alpha = n.add_transparency ? scale(3, channel(3, p)) : 1.0;
		out[size_t(i)] = Pixel{ level(rgb[0]), level(rgb[1]), level(rgb[2]), level(alpha) };
	}
	return out;
}

} // namespace core
} // namespace vgplfx
