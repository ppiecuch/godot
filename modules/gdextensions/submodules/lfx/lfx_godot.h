/*************************************************************************/
/*  lfx_godot.h                                                          */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: thirdparty/liblfx/NOTICE. Glue: MIT, as the module.          */
/*************************************************************************/

// Helpers shared by the lfx classes: string conversion, PNG decoding through Godot's Image, the lfx/*
// project settings, and liblfx image -> Godot Image conversion.

#ifndef LFX_GODOT_H
#define LFX_GODOT_H

#include "core/image.h"
#include "core/ustring.h"
#include "core/variant.h"

#include "lfx/image.h"
#include "lfx/preset.h"

#include <string>
#include <vector>

namespace lfx_godot {

inline std::string to_std(const String &s) {
	const CharString u = s.utf8();
	return std::string(u.get_data(), u.length());
}
inline String from_std(const std::string &s) {
	String r;
	r.parse_utf8(s.c_str(), int(s.size()));
	return r;
}

// PNG bytes -> liblfx image, through Image::load_png_from_buffer() (embedded style patterns).
lfx::Status decode_png(const std::vector<uint8_t> &png, lfx::ImageRGBA &out);

// How a liblfx image becomes a Godot Image.
enum OutputFormat {
	OUTPUT_ROUND, // RGBA8, rounded (liblfx's own quantisation; = lfx-render's PNGs)
	OUTPUT_TRUNCATE, // RGBA8 through Godot's own Image::convert() from RGBAF (truncates)
	OUTPUT_FLOAT, // RGBAF, unquantised
};
Ref<Image> to_image(const lfx::ImageRGBA &img, OutputFormat fmt);
inline OutputFormat output_format(lfx::Quantize q) { return q == lfx::Quantize::Truncate ? OUTPUT_TRUNCATE : OUTPUT_ROUND; }

// Project settings (registered at startup, also in export templates built with lfx_runtime=yes):
//   lfx/render/quantize        round | truncate
//   lfx/render/gradient_scope  style | glyph | label   (style: the style's own hint decides)
//   lfx/render/effect_scale    auto | off | a factor
//   lfx/render/margin          -1 = auto (the style's reach), else px
//   lfx/render/crop            bool
//   lfx/render/background      Color (alpha 0 = transparent)
//   lfx/output/dir             default output folder (res://lfx_labels/)
void register_project_settings();
lfx::RenderSettings project_render_settings();
String default_output_dir();

// Render options from a script Dictionary (keys as in the project settings, without the prefix; "quantize"
// also accepts "none": float output, reported through `r_float`). Unknown keys and bad values go to `r_warnings`.
lfx::RenderSettings render_settings_from_dict(const Dictionary &d, bool *r_float, Vector<String> *r_warnings);
Dictionary describe_dict(const lfx::ResolvedRender &r);

// res://, user:// and absolute paths stay; others are relative to `base_dir`.
String resolve_path(const String &p_path, const String &p_base_dir);

} // namespace lfx_godot

#endif // LFX_GODOT_H
