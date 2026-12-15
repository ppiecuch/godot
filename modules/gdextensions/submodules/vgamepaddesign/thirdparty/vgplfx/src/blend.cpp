// Photoshop blend modes and the straight-alpha composite. Port of photocraft compose/psblend.rs
// and color/blend.rs (W3C Compositing formulas with Photoshop's variants).
#include <algorithm>
#include <cstring>

#include "internal.h"

namespace vgplfx {

namespace {
struct ModeName {
	const char *name;
	BlendMode mode;
};
const ModeName MODE_NAMES[] = {
	{ "normal", BlendMode::Normal },
	{ "dissolve", BlendMode::Dissolve },
	{ "darken", BlendMode::Darken },
	{ "multiply", BlendMode::Multiply },
	{ "color_burn", BlendMode::ColorBurn },
	{ "linear_burn", BlendMode::LinearBurn },
	{ "darker_color", BlendMode::DarkerColor },
	{ "lighten", BlendMode::Lighten },
	{ "screen", BlendMode::Screen },
	{ "color_dodge", BlendMode::ColorDodge },
	{ "linear_dodge", BlendMode::LinearDodge },
	{ "lighter_color", BlendMode::LighterColor },
	{ "overlay", BlendMode::Overlay },
	{ "soft_light", BlendMode::SoftLight },
	{ "hard_light", BlendMode::HardLight },
	{ "vivid_light", BlendMode::VividLight },
	{ "linear_light", BlendMode::LinearLight },
	{ "pin_light", BlendMode::PinLight },
	{ "hard_mix", BlendMode::HardMix },
	{ "difference", BlendMode::Difference },
	{ "exclusion", BlendMode::Exclusion },
	{ "subtract", BlendMode::Subtract },
	{ "divide", BlendMode::Divide },
	{ "hue", BlendMode::Hue },
	{ "saturation", BlendMode::Saturation },
	{ "color", BlendMode::Color },
	{ "luminosity", BlendMode::Luminosity },
	{ "pass_through", BlendMode::PassThrough },
};
} // namespace

bool blend_mode_from_name(const std::string &name, BlendMode &out) {
	std::string n;
	for (char c : name)
		n += (c == ' ' || c == '-') ? '_' : char(std::tolower((unsigned char)c));
	if (n == "linear_dodge_add" || n == "add")
		n = "linear_dodge";
	for (const ModeName &m : MODE_NAMES)
		if (n == m.name) {
			out = m.mode;
			return true;
		}
	return false;
}

namespace core {

namespace {

constexpr float EDGE = 1e-4f;

float vivid_light_ps(float cb, float cs) {
	if (cs <= 0.5f)
		return cs <= 0.0f ? 0.0f : 1.0f - std::min((1.0f - cb) / (2.0f * cs), 1.0f);
	if (cs >= 1.0f)
		return 1.0f;
	return std::min(cb / (2.0f * (1.0f - cs)), 1.0f);
}

float color_burn(float cb, float cs) {
	if (cb >= 1.0f - EDGE)
		return 1.0f;
	if (cs <= 0.0f)
		return 0.0f;
	return 1.0f - std::min((1.0f - cb) / cs, 1.0f);
}

float color_dodge(float cb, float cs) {
	if (cb <= EDGE)
		return 0.0f;
	if (cs >= 1.0f)
		return 1.0f;
	return std::min(cb / (1.0f - cs), 1.0f);
}

float vivid_light_generic(float cb, float cs) {
	if (cs <= 0.5f) {
		if (cb >= 1.0f - EDGE)
			return 1.0f;
		if (cs <= 0.0f)
			return 0.0f;
		return 1.0f - std::min((1.0f - cb) / (2.0f * cs), 1.0f);
	}
	if (cb <= EDGE)
		return 0.0f;
	if (cs >= 1.0f)
		return 1.0f;
	return std::min(cb / (2.0f * (1.0f - cs)), 1.0f);
}

float hard_light(float cb, float cs) {
	if (cs <= 0.5f)
		return cb * 2.0f * cs;
	const float s = 2.0f * cs - 1.0f;
	return cb + s - cb * s;
}

float soft_light(float cb, float cs) {
	if (cs <= 0.5f)
		return 2.0f * cb * cs + cb * cb * (1.0f - 2.0f * cs);
	const float b = std::max(cb, 0.0f);
	const float d = b <= 0.25f ? ((16.0f * b - 12.0f) * b + 4.0f) * b : std::sqrt(b);
	return 2.0f * cb * (1.0f - cs) + d * (2.0f * cs - 1.0f);
}

float channel(BlendMode mode, float cb, float cs) {
	switch (mode) {
		case BlendMode::Darken:
			return std::min(cb, cs);
		case BlendMode::Multiply:
			return cb * cs;
		case BlendMode::ColorBurn:
			return color_burn(cb, cs);
		case BlendMode::LinearBurn:
			return std::max(cb + cs - 1.0f, 0.0f);
		case BlendMode::Lighten:
			return std::max(cb, cs);
		case BlendMode::Screen:
			return cb + cs - cb * cs;
		case BlendMode::ColorDodge:
			return color_dodge(cb, cs);
		case BlendMode::LinearDodge:
			return std::min(cb + cs, 1.0f);
		case BlendMode::Overlay:
			return hard_light(cs, cb);
		case BlendMode::SoftLight:
			return soft_light(cb, cs);
		case BlendMode::HardLight:
			return hard_light(cb, cs);
		case BlendMode::VividLight:
			return vivid_light_ps(cb, cs);
		case BlendMode::LinearLight:
			return clamp01(cb + 2.0f * cs - 1.0f);
		case BlendMode::PinLight:
			return cs <= 0.5f ? std::min(cb, 2.0f * cs) : std::max(cb, 2.0f * cs - 1.0f);
		case BlendMode::HardMix:
			return vivid_light_generic(cb, cs) >= 0.5f - 1e-6f ? 1.0f : 0.0f;
		case BlendMode::Difference:
			return std::fabs(cb - cs);
		case BlendMode::Exclusion:
			return cb + cs - 2.0f * cb * cs;
		case BlendMode::Subtract:
			return std::max(cb - cs, 0.0f);
		case BlendMode::Divide:
			if (cs <= 0.0f)
				return cb <= 0.0f ? 0.0f : 1.0f;
			return std::min(cb / cs, 1.0f);
		default:
			return cs;
	}
}

using C3 = float[3];

float lum(const float *c) { return 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2]; }

void clip_color(float *c) {
	const float l = lum(c);
	const float n = std::min(c[0], std::min(c[1], c[2]));
	const float x = std::max(c[0], std::max(c[1], c[2]));
	if (n < 0.0f) {
		const float d = l - n;
		for (int i = 0; i < 3; ++i)
			c[i] = (l > 0.0f && d > 0.0f) ? l + (c[i] - l) * l / d : l;
	}
	if (x > 1.0f) {
		const float d = x - l;
		for (int i = 0; i < 3; ++i)
			c[i] = (l < 1.0f && d > 0.0f) ? l + (c[i] - l) * (1.0f - l) / d : l;
	}
}

void set_lum(const float *c, float l, float *out) {
	const float d = l - lum(c);
	for (int i = 0; i < 3; ++i)
		out[i] = c[i] + d;
	clip_color(out);
}

float sat(const float *c) { return std::max(c[0], std::max(c[1], c[2])) - std::min(c[0], std::min(c[1], c[2])); }

void set_sat(const float *c, float s, float *out) {
	int idx[3] = { 0, 1, 2 };
	std::stable_sort(idx, idx + 3, [&](int a, int b) { return c[a] < c[b]; });
	const int imin = idx[0], imid = idx[1], imax = idx[2];
	out[0] = out[1] = out[2] = 0.0f;
	if (c[imax] > c[imin]) {
		out[imid] = (c[imid] - c[imin]) * s / (c[imax] - c[imin]);
		out[imax] = s;
	}
	out[imin] = 0.0f;
}

void blend_rgb(BlendMode mode, const float *cb, const float *cs, float *out) {
	float t[3];
	switch (mode) {
		case BlendMode::Hue:
			set_sat(cs, sat(cb), t);
			set_lum(t, lum(cb), out);
			return;
		case BlendMode::Saturation:
			set_sat(cb, sat(cs), t);
			set_lum(t, lum(cb), out);
			return;
		case BlendMode::Color:
			set_lum(cs, lum(cb), out);
			return;
		case BlendMode::Luminosity:
			set_lum(cb, lum(cs), out);
			return;
		case BlendMode::DarkerColor:
			for (int i = 0; i < 3; ++i)
				out[i] = lum(cs) < lum(cb) ? cs[i] : cb[i];
			return;
		case BlendMode::LighterColor:
			for (int i = 0; i < 3; ++i)
				out[i] = lum(cs) > lum(cb) ? cs[i] : cb[i];
			return;
		default:
			for (int i = 0; i < 3; ++i)
				out[i] = channel(mode, cb[i], cs[i]);
	}
}

} // namespace

Pixel composite(BlendMode mode, const Pixel &backdrop, const Pixel &source, float opacity) {
	const float ab = backdrop.a;
	const float as = source.a * opacity;
	if (!(as > 0.0f))
		return backdrop;
	const float ao = as + ab * (1.0f - as);
	if (ao <= 0.0f)
		return Pixel();
	Pixel out;
	out.a = ao;
	if (mode == BlendMode::Normal || mode == BlendMode::Dissolve || mode == BlendMode::PassThrough) {
		const float kb = ab * (1.0f - as), inv = 1.0f / ao;
		out.r = (kb * backdrop.r + as * source.r) * inv;
		out.g = (kb * backdrop.g + as * source.g) * inv;
		out.b = (kb * backdrop.b + as * source.b) * inv;
		return out;
	}
	const float cb[3] = { backdrop.r, backdrop.g, backdrop.b };
	const float cs[3] = { source.r, source.g, source.b };
	float b[3];
	blend_rgb(mode, cb, cs, b);
	float o[3];
	for (int i = 0; i < 3; ++i)
		o[i] = ((1.0f - as) * ab * cb[i] + (1.0f - ab) * as * cs[i] + as * ab * b[i]) / ao;
	out.r = o[0];
	out.g = o[1];
	out.b = o[2];
	return out;
}

Pixel composite_fill(BlendMode mode, const Pixel &backdrop, const Pixel &source) {
	float neutral;
	switch (mode) {
		case BlendMode::ColorDodge:
		case BlendMode::LinearDodge:
		case BlendMode::Difference:
			neutral = 0.0f;
			break;
		case BlendMode::ColorBurn:
		case BlendMode::LinearBurn:
			neutral = 1.0f;
			break;
		case BlendMode::VividLight:
		case BlendMode::LinearLight:
			neutral = 0.5f;
			break;
		case BlendMode::HardMix:
			neutral = -1.0f;
			break; // its own formula below
		default:
			return composite(mode, backdrop, source, 1.0f);
	}
	const float f = clamp01(source.a), ab = backdrop.a;
	if (!(f > 0.0f))
		return backdrop;
	const float ao = f + ab * (1.0f - f);
	if (ao <= 0.0f)
		return Pixel();
	const float cb[3] = { backdrop.r, backdrop.g, backdrop.b };
	const float cs[3] = { source.r, source.g, source.b };
	float b[3];
	if (mode == BlendMode::HardMix) {
		// Hard mix at fill f: (B - f (1 - S)) / (1 - f), a contrast stretch that ends in the threshold.
		for (int i = 0; i < 3; ++i)
			b[i] = f >= 1.0f - 1e-4f ? channel(mode, cb[i], cs[i]) : clamp01((cb[i] - f * (1.0f - cs[i])) / (1.0f - f));
	} else {
		float scaled[3];
		for (int i = 0; i < 3; ++i)
			scaled[i] = neutral + (cs[i] - neutral) * f;
		blend_rgb(mode, cb, scaled, b);
	}
	// Over the backdrop the blend shows in full; where the backdrop is clear the source shows with coverage f.
	Pixel out;
	out.a = ao;
	const float kb = ab, ks = (1.0f - ab) * f;
	out.r = (ks * cs[0] + kb * b[0]) / ao;
	out.g = (ks * cs[1] + kb * b[1]) / ao;
	out.b = (ks * cs[2] + kb * b[2]) / ao;
	return out;
}

float hash_noise(long x, long y) {
	uint32_t h = (uint32_t(int32_t(x)) * 0x8da6b343u) ^ (uint32_t(int32_t(y)) * 0xd8163841u) ^ 0x9e3779b9u;
	h ^= h >> 15;
	h *= 0x2c1b3c6du;
	h ^= h >> 12;
	return float(h & 0xffffu) / 65536.0f;
}

} // namespace core
} // namespace vgplfx
