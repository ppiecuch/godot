// liblfx - Photoshop layer styles for bitmap-font text labels.
// Style data model (mirrors schema lfx/1, see tools/lfx/schema/lfx-1.schema.json).
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "vgplfx/image.h"

namespace vgplfx {

enum class BlendMode {
	Normal,
	Dissolve,
	Darken,
	Multiply,
	ColorBurn,
	LinearBurn,
	DarkerColor,
	Lighten,
	Screen,
	ColorDodge,
	LinearDodge,
	LighterColor,
	Overlay,
	SoftLight,
	HardLight,
	VividLight,
	LinearLight,
	PinLight,
	HardMix,
	Difference,
	Exclusion,
	Subtract,
	Divide,
	Hue,
	Saturation,
	Color,
	Luminosity,
	PassThrough,
};

bool blend_mode_from_name(const std::string &name, BlendMode &out);

struct RGB {
	float r = 0, g = 0, b = 0;
};

// A contour (transfer curve). Points are 0..1 in/out; corner points split the spline.
struct Contour {
	std::string name; // Photoshop preset name ("Linear", "Gaussian", "Custom", ...)
	struct Point {
		float in = 0, out = 0;
		bool corner = false;
	};
	std::vector<Point> points;
	bool is_linear() const; // identity (no transfer)
};

enum class GradientMethod { Classic,
	Perceptual,
	Linear,
	Smooth };

struct Gradient {
	std::string name;
	// A noise gradient (Photoshop's Gradient Type: Noise) is generated from noise_params; its stops,
	// method and smoothness are unused.
	bool noise = false;
	struct NoiseParams {
		uint32_t seed = 0; // RndS
		float roughness = 0.5f; // Smth / 4096, 0..1
		enum class Model { Rgb,
			Hsb,
			Lab } model = Model::Rgb;
		bool restrict_colors = false, add_transparency = false;
		float min[4] = { 0, 0, 0, 0 }, max[4] = { 1, 1, 1, 1 }; // per channel (model's three, then transparency), 0..1
	} noise_params;
	GradientMethod method = GradientMethod::Classic;
	float smoothness = 1.0f;
	struct ColorStop {
		float at = 0;
		RGB color;
		float mid = 0.5f;
	};
	struct AlphaStop {
		float at = 0, alpha = 1, mid = 0.5f;
	};
	std::vector<ColorStop> color_stops;
	std::vector<AlphaStop> alpha_stops;
};

struct Pattern {
	std::string name, id;
	ImageRGBA image; // straight alpha
};

enum class GradientStyle { Linear,
	Radial,
	Angle,
	Reflected,
	Diamond,
	ShapeBurst };

struct GradientPlacement {
	std::shared_ptr<const Gradient> gradient;
	GradientStyle style = GradientStyle::Linear;
	float angle = 90, scale = 1;
	bool reverse = false, dither = false, align_with_layer = true;
	float offset_x = 0, offset_y = 0; // fractions of the frame
};

struct PatternPlacement {
	std::shared_ptr<const Pattern> pattern;
	float scale = 1, angle = 0;
	bool link_with_layer = true;
	float phase_x = 0, phase_y = 0;
};

// Paint of a stroke or glow.
struct Paint {
	enum class Type { Color,
		Gradient,
		Pattern } type = Type::Color;
	RGB color;
	GradientPlacement gradient; // Type::Gradient (glows use only .gradient)
	PatternPlacement pattern; // Type::Pattern
};

enum class EffectType {
	DropShadow,
	InnerShadow,
	OuterGlow,
	InnerGlow,
	BevelEmboss,
	Satin,
	ColorOverlay,
	GradientOverlay,
	PatternOverlay,
	Stroke,
};

const char *effect_type_name(EffectType t);

struct Shade {
	BlendMode mode = BlendMode::Normal;
	RGB color;
	float opacity = 0.75f;
};

// One effect. Fields not used by an effect type keep their defaults.
struct Effect {
	EffectType type = EffectType::ColorOverlay;
	BlendMode mode = BlendMode::Normal;
	float opacity = 1;
	RGB color;

	// shadows, glows, satin, bevel
	float angle = 120, distance = 0, size = 0;
	float spread = 0; // drop shadow spread / inner shadow choke / glow spread or choke
	float noise = 0;
	std::shared_ptr<const Contour> contour; // shadow/glow/satin contour; bevel: gloss contour
	bool anti_alias = false;
	bool layer_knocks_out = true; // drop shadow

	// glows
	Paint fill; // glow and stroke paint (glow: Color or Gradient)
	bool precise = false; // technique precise (else softer)
	bool source_center = false; // inner glow source
	float range = 0.5f, jitter = 0;

	// satin
	bool invert = true;

	// overlays
	GradientPlacement gradient;
	PatternPlacement pattern;

	// stroke
	enum class StrokePosition { Outside,
		Inside,
		Center } position = StrokePosition::Outside;
	bool overprint = false;

	// bevel & emboss
	enum class BevelStyle { OuterBevel,
		InnerBevel,
		Emboss,
		PillowEmboss,
		StrokeEmboss } bevel_style = BevelStyle::InnerBevel;
	enum class BevelTechnique { Smooth,
		ChiselHard,
		ChiselSoft } technique = BevelTechnique::Smooth;
	float depth = 1, soften = 0, altitude = 30;
	bool direction_down = false, gloss_anti_alias = false;
	Shade highlight, shadow;
	bool has_bevel_contour = false;
	std::shared_ptr<const Contour> bevel_contour;
	float bevel_contour_range = 0.5f;
	bool bevel_contour_anti_alias = false;
	bool has_texture = false;
	PatternPlacement texture;
	float texture_depth = 1;
	bool texture_invert = false;
};

enum class Knockout { None,
	Shallow,
	Deep };
enum class GradientScope { Glyph,
	Label };

struct Style {
	std::string name;
	BlendMode mode = BlendMode::Normal;
	float opacity = 1, fill_opacity = 1;
	bool blend_interior = false, blend_clipped = true, transparency_shapes = true;
	Knockout knockout = Knockout::None;
	std::vector<Effect> effects; // bottom -> top
	bool has_render_hint = false;
	GradientScope gradient_scope_hint = GradientScope::Glyph;

	// Pixels the effects can reach outside the shape (photocraft `margin`).
	int margin() const;
};

// Photoshop's Scale Effects: multiplies the style's pixel parameters by k. Those are shadow and satin
// distance and size, glow size, stroke size, bevel size and soften, and the scale and phase of
// patterns and bevel textures. Percentages, angles, contours and gradient scale (relative to the
// layer) stay as they are. k = 1 leaves the style unchanged.
void scale_effects(Style &style, float k);

struct StyleSet {
	std::map<std::string, Style> styles; // "default", "group", named styles
	std::map<std::string, Style> overrides; // keyed by character id ("65") or "@layer"
	std::map<std::string, std::shared_ptr<Contour>> contours;
	std::map<std::string, std::shared_ptr<Gradient>> gradients;
	std::map<std::string, std::shared_ptr<Pattern>> patterns;
	float font_size = 0; // source.font_size (0 = unknown)
	std::vector<std::string> warnings;

	const Style *find(const std::string &name) const;
};

} // namespace vgplfx
