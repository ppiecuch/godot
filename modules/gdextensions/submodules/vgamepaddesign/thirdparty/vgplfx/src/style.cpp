// Style helpers.
#include <algorithm>

#include "internal.h"

namespace vgplfx {

const char *effect_type_name(EffectType t) {
	switch (t) {
		case EffectType::DropShadow:
			return "drop_shadow";
		case EffectType::InnerShadow:
			return "inner_shadow";
		case EffectType::OuterGlow:
			return "outer_glow";
		case EffectType::InnerGlow:
			return "inner_glow";
		case EffectType::BevelEmboss:
			return "bevel_emboss";
		case EffectType::Satin:
			return "satin";
		case EffectType::ColorOverlay:
			return "color_overlay";
		case EffectType::GradientOverlay:
			return "gradient_overlay";
		case EffectType::PatternOverlay:
			return "pattern_overlay";
		case EffectType::Stroke:
			return "stroke";
	}
	return "?";
}

int Style::margin() const {
	float m = 0;
	for (const Effect &e : effects) {
		float r = 0;
		switch (e.type) {
			case EffectType::DropShadow:
			case EffectType::InnerShadow:
				r = e.distance + e.size;
				break;
			case EffectType::OuterGlow:
			case EffectType::InnerGlow:
				r = e.size;
				break;
			case EffectType::Stroke:
				r = e.size;
				break;
			case EffectType::Satin:
				r = std::max(e.distance, 1.0f) + e.size;
				break;
			case EffectType::BevelEmboss:
				// Bevels that shade outside the shape reach a pixel past `size` (the chisel ramp ends at
				// size + 1.5 and its neighbouring pixel is still shaded). photocraft's margin stops at
				// size + soften and clips that last ring.
				r = e.size + e.soften + (e.bevel_style == Effect::BevelStyle::InnerBevel ? 0.0f : 1.0f);
				break;
			default:
				break;
		}
		if (std::isfinite(r))
			m = std::max(m, r);
	}
	return int(std::ceil(core::clampf(m, 0.0f, core::MAX_REACH))) + 2;
}

void scale_effects(Style &style, float k) {
	if (!(k > 0.0f) || k == 1.0f || !std::isfinite(k))
		return;
	for (Effect &e : style.effects) {
		e.distance *= k;
		e.size *= k;
		e.soften *= k;
		for (PatternPlacement *pp : { &e.pattern, &e.fill.pattern, &e.texture }) {
			pp->scale *= k;
			pp->phase_x *= k; // document px, so the pattern keeps its place relative to the glyphs
			pp->phase_y *= k;
		}
	}
}

const Style *StyleSet::find(const std::string &name) const {
	auto it = styles.find(name);
	return it == styles.end() ? nullptr : &it->second;
}

} // namespace vgplfx
