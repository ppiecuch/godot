/*************************************************************************/
/*  lfx_renderer.h                                                       */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

// LfxRenderer: renders labels (Image + placement) from a TTF/OTF font and an LfxStyle, alone or from an
// LfxPreset, and writes a preset's PNGs (single label or one per line). Render options are resolved as
// call options > preset > lfx/render/* project settings > built-in defaults.
//
// Not thread-safe per instance (it caches the last font); use one renderer per thread.

#ifndef LFX_RENDERER_H
#define LFX_RENDERER_H

#include "core/image.h"
#include "core/reference.h"
#include "scene/resources/texture.h"

#include "lfx/label.h"
#include "lfx/preset.h"
#include "lfx_preset.h"
#include "lfx_style.h"

#include <memory>

namespace lfx {
class TtfFont;
}

class LfxRenderer : public Reference {
	GDCLASS(LfxRenderer, Reference);

public:
	// One label job of a preset: its text and the PNG it goes to.
	struct Job {
		String text;
		String name; // CSV name column
		String png_path;
	};

	// Everything a render needs, already loaded (safe to use from a worker thread).
	struct Input {
		lfx::Preset preset; // font/style paths resolved (res://, user:// or absolute)
		std::shared_ptr<const lfx::StyleSet> styles; // null = bare glyphs
		lfx::RenderSettings call; // highest-level options
		bool float_output = false;
	};

private:
	std::unique_ptr<lfx::TtfFont> font;
	String font_key;
	lfx::LabelResult last; // without the image
	Ref<Image> last_image;
	lfx::ResolvedRender last_options;
	PoolStringArray last_warnings;
	String last_error;

	Error _load_font(const String &p_path, float p_size, lfx::Hinting p_hinting);
	Error _fail(const String &p_error);

protected:
	static void _bind_methods();

public:
	// C++ API (dock, batch generation).
	Error render_input(const Input &p_in, const String &p_text, Ref<Image> &r_image);
	// Fills `r_input` from a preset resource (loads its style on the calling thread).
	Error make_input(const Ref<LfxPreset> &p_preset, const Dictionary &p_options, Input &r_input);
	// The preset's jobs with their output paths (single label or one per line; text_file read here).
	Error make_jobs(const lfx::Preset &p_preset, const String &p_preset_name, const String &p_base_dir, Vector<Job> &r_jobs, String *r_out_dir = nullptr);
	Error save_last(const String &p_png_path, bool p_json, lfx::Quantize p_quantize);
	const lfx::LabelResult &get_last_result() const { return last; }
	const lfx::ResolvedRender &get_last_options() const { return last_options; }

	// Script API.
	// options: render options, layout keys (align, hinting, kerning, line_spacing, tracking) and style_name ("default").
	Ref<Image> render(const String &p_text, const String &p_font_path, float p_size, const Ref<LfxStyle> &p_style, const Dictionary &p_options = Dictionary());
	Ref<Image> render_preset(const Ref<LfxPreset> &p_preset, const String &p_text_override = String(), const Dictionary &p_options = Dictionary());
	// The same, as a texture ready for a Sprite / TextureRect. options["texture_flags"]: Texture flags
	// (default FLAG_FILTER: smooth when scaled, no mipmaps, no repeat).
	Ref<ImageTexture> render_texture(const String &p_text, const String &p_font_path, float p_size, const Ref<LfxStyle> &p_style, const Dictionary &p_options = Dictionary());
	Ref<ImageTexture> render_preset_texture(const Ref<LfxPreset> &p_preset, const String &p_text_override = String(), const Dictionary &p_options = Dictionary());
	Array get_jobs(const Ref<LfxPreset> &p_preset);
	PoolStringArray generate(const Ref<LfxPreset> &p_preset, const Dictionary &p_options = Dictionary());
	Dictionary get_effective_options(const Ref<LfxPreset> &p_preset, const Dictionary &p_options = Dictionary()) const;
	Dictionary get_placement() const;
	PoolStringArray get_warnings() const { return last_warnings; }
	String get_error() const { return last_error; }
	Error save_png(const String &p_path) const;
	Error save_json(const String &p_path) const;
	String get_json(const String &p_image_path = String()) const;

	LfxRenderer();
	~LfxRenderer();
};

#endif // LFX_RENDERER_H
