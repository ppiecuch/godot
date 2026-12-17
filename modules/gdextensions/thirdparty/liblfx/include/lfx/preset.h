// liblfx - label presets (*.lfxpreset): style + font + text + layout + render options + output naming,
// option resolution (call > preset > project > built-in), batch jobs and output file names.
// Everything here is plain data and pure functions; YAML I/O is in lfx/io.h.
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "lfx/image.h"
#include "lfx/label.h"
#include "lfx/style.h"
#include "lfx/text.h"

namespace lfx {

enum class LabelMode { Single,
	Batch };
enum class TextPart { Slug,
	None,
	CsvName };

// Render options. Every field is optional: an unset field is decided by the next level down.
struct RenderSettings {
	std::optional<Quantize> quantize;
	std::optional<GradientScope> gradient_scope;
	std::optional<float> effect_scale; // 0 = auto (font size / the style's source.font_size), else a factor (1 = off)
	std::optional<int> margin; // -1 = auto (just the style's reach)
	std::optional<bool> crop;
	std::optional<Pixel> background;

	bool empty() const { return !quantize && !gradient_scope && !effect_scale && !margin && !crop && !background; }
};

// Fields of `high` that are set, else those of `low`.
RenderSettings merge(const RenderSettings &high, const RenderSettings &low);

// All options decided: unset fields get the built-in defaults.
struct ResolvedRender {
	Quantize quantize = Quantize::Round;
	GradientScope gradient_scope = GradientScope::Glyph;
	bool gradient_scope_set = false; // false: the style's own render hint may decide
	float effect_scale = 0; // 0 = auto
	int margin = -1;
	bool crop = true;
	Pixel background;
};
ResolvedRender resolve(const RenderSettings &s);
// The options as strings, for the placement JSON and status lines.
std::vector<std::pair<std::string, std::string>> describe(const ResolvedRender &r);

struct OutputSettings {
	std::string dir; // empty = the caller's default (project setting / current directory)
	std::optional<std::string> prefix; // unset = preset name + "_"
	std::optional<bool> number; // unset = on in batch mode, off for a single label
	int start = 1, step = 1, digits = 2;
	std::optional<TextPart> text_part; // unset = slug in batch mode, none for a single label
	std::string separator = "_";
	std::string pattern; // non-empty: overrides the fields above ({prefix} {n} {n:03} {slug} {name} {preset} {style} {size})
	bool json = true;
};

struct Preset {
	std::string style; // style file path (res://, absolute, or relative to the preset)
	std::string style_name = "default";
	std::string font; // .ttf / .otf path
	float size = 32;
	Hinting hinting = Hinting::Light;
	bool kerning = true;
	LabelMode mode = LabelMode::Single;
	std::string text;
	std::string text_file; // batch input (.txt: one label per line; .csv: `text` and optional `name` columns)
	Align align = Align::Left;
	int line_spacing = 0, tracking = 0;
	RenderSettings render;
	OutputSettings output;
};

// Layout and render options for one label of `p`, with `r` already resolved.
LabelOptions label_options(const Preset &p, const ResolvedRender &r);

// One label to generate.
struct LabelJob {
	std::string text;
	std::string name; // CSV `name` column (empty otherwise)
};

// Single: one job with the whole text. Batch: one job per non-empty line, or per CSV row when `csv` is true
// (header row required; columns `text` and optional `name`).
Status make_jobs(LabelMode mode, const std::string &text, bool csv, std::vector<LabelJob> &out);

// File-safe lowercase ASCII: "Game Over!" -> "game_over", "Zażółć" -> "zazolc". Max `max_len` chars.
std::string slugify(const std::string &utf8, size_t max_len = 40);

struct NameContext {
	std::string preset; // preset name (file name without extension)
	std::string style; // style name
	float size = 0;
};

// Output file names (no directory) for `jobs`, ".png" included. Names repeated within the list get _2, _3...
std::vector<std::string> output_names(const OutputSettings &o, LabelMode mode, const NameContext &ctx, const std::vector<LabelJob> &jobs);

// Names <-> enums (as written in presets and on the command line).
const char *quantize_name(Quantize q);
bool parse_quantize(const std::string &s, Quantize &out);
const char *hinting_name(Hinting h);
bool parse_hinting(const std::string &s, Hinting &out);
const char *align_name(Align a);
bool parse_align(const std::string &s, Align &out);
const char *text_part_name(TextPart t);
bool parse_text_part(const std::string &s, TextPart &out);
bool parse_effect_scale(const std::string &s, float &out); // "auto" -> 0, "off" -> 1, or a positive factor
std::string effect_scale_name(float k);
bool parse_color(const std::string &s, Pixel &out); // #RRGGBB or #RRGGBBAA, or "transparent"
std::string color_name(const Pixel &p);

} // namespace lfx
