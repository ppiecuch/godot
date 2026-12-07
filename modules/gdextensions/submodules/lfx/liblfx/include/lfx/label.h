// liblfx - one styled label from start to finish: layout, raster, effects, crop, resample, placement.
// This is what lfx-render and the Godot module both call; it does no file I/O.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "lfx/image.h"
#include "lfx/render.h"
#include "lfx/style.h"
#include "lfx/text.h"

namespace lfx {

struct LabelOptions {
	LayoutOptions layout;
	RenderOptions render; // gradient scope (set use_style_hint = false to force it), background...
	int margin = -1; // extra transparent border in px; -1 = none beyond the style's reach
	bool crop = true; // crop to visible pixels (+ margin)
	float output_scale = 1.0f; // resample the finished image by this factor (bitmap fonts: --size / --scale)
	bool effects_auto = true; // scale the style's pixel sizes by font size / style_font_size
	float effect_scale = 1.0f; // used when !effects_auto
	// Bare glyphs (fill 100 %, no effects). With a style, the canvas still gets that style's reach.
	bool plain = false;
};

// A glyph's position in the output image (px; fractional when resampled).
struct LabelGlyph {
	uint32_t id = 0;
	int line = 0;
	double x = 0, y = 0;
	bool has_ink = false;
	double ink_x = 0, ink_y = 0, ink_w = 0, ink_h = 0;
};

struct LabelResult {
	ImageRGBA image;
	int origin_x = 0, origin_y = 0; // first line's pen start on the baseline, in image px
	double line_height = 0, base = 0;
	int lines = 0;
	float scale = 1.0f, effect_scale = 1.0f;
	GradientScope gradient_scope = GradientScope::Glyph; // the scope actually used
	std::vector<LabelGlyph> glyphs;
	std::vector<std::string> warnings;
};

// style may be null (bare glyphs). style_font_size: the font size the style was made for (StyleSet::font_size, 0 = unknown).
Status render_label(const FontSource &font, const Style *style, float style_font_size, const std::u32string &text,
		const LabelOptions &opt, LabelResult &out);

// Placement metadata as JSON (the format lfx-render writes with --json). `options` adds an "options" object with
// the settings used (string values), e.g. {"quantize", "round"}.
std::string placement_json(const LabelResult &r, const std::string &image_path,
		const std::vector<std::pair<std::string, std::string>> &options = {});

} // namespace lfx
