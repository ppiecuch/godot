/*************************************************************************/
/*  lfx_renderer.cpp                                                     */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: thirdparty/liblfx/NOTICE. Glue: MIT, as the module.          */
/*************************************************************************/

#include "lfx_renderer.h"

#include "core/io/resource_loader.h"
#include "core/os/dir_access.h"
#include "core/os/file_access.h"

#include "lfx/ttf.h"
#include "lfx_godot.h"

#include <cstring>

using namespace lfx_godot;

LfxRenderer::LfxRenderer() {}
LfxRenderer::~LfxRenderer() {}

Error LfxRenderer::_fail(const String &p_error) {
	last_error = p_error;
	return FAILED;
}

Error LfxRenderer::_load_font(const String &p_path, float p_size, lfx::Hinting p_hinting) {
	const String key = p_path + "|" + rtos(p_size) + "|" + itos(int(p_hinting));
	if (font && key == font_key) {
		return OK;
	}
	font.reset();
	font_key = String();
	if (p_path.empty()) {
		return _fail("no font");
	}
	Error err;
	const Vector<uint8_t> bytes = FileAccess::get_file_as_array(p_path, &err);
	if (err != OK || bytes.empty()) {
		return _fail("cannot read font " + p_path);
	}
	std::vector<uint8_t> data(bytes.ptr(), bytes.ptr() + bytes.size());
	std::unique_ptr<lfx::TtfFont> f(new lfx::TtfFont);
	const lfx::Status st = f->load_memory(std::move(data), p_size, p_hinting);
	if (!st) {
		return _fail(p_path + ": " + from_std(st.message));
	}
	font = std::move(f);
	font_key = key;
	return OK;
}

Error LfxRenderer::render_input(const Input &p_in, const String &p_text, Ref<Image> &r_image) {
	last_error = String();
	last_warnings.resize(0);
	last_image.unref();
	const lfx::Preset &p = p_in.preset;
	Error err = _load_font(from_std(p.font), p.size, p.hinting);
	if (err != OK) {
		return err;
	}
	const lfx::Style *style = nullptr;
	if (p_in.styles) {
		style = p_in.styles->find(p.style_name);
		if (!style) {
			return _fail("style '" + from_std(p.style_name) + "' not found");
		}
	}
	const lfx::ResolvedRender rr = lfx::resolve(lfx::merge(p_in.call, lfx::merge(p.render, project_render_settings())));
	const lfx::LabelOptions opt = lfx::label_options(p, rr);
	lfx::LabelResult res;
	const lfx::Status st = lfx::render_label(*font, style, p_in.styles ? p_in.styles->font_size : 0.0f, lfx::utf8_to_u32(to_std(p_text)), opt, res);
	if (!st) {
		return _fail(from_std(st.message));
	}
	if (p_in.styles && !p_in.styles->overrides.empty()) {
		res.warnings.push_back(std::to_string(p_in.styles->overrides.size()) + " per-glyph style override(s) ignored: the label is styled as one layer");
	}
	for (const std::string &w : res.warnings) {
		last_warnings.push_back(from_std(w));
	}
	r_image = to_image(res.image, p_in.float_output ? OUTPUT_FLOAT : output_format(rr.quantize));
	last_image = r_image;
	res.image = lfx::ImageRGBA();
	last = std::move(res);
	last_options = rr;
	return OK;
}

Error LfxRenderer::make_input(const Ref<LfxPreset> &p_preset, const Dictionary &p_options, Input &r_input) {
	if (p_preset.is_null()) {
		return _fail("no preset");
	}
	const String base = p_preset->get_path().get_base_dir();
	r_input = Input();
	r_input.preset = p_preset->get_preset();
	r_input.preset.font = to_std(resolve_path(from_std(r_input.preset.font), base));
	const String style_path = resolve_path(from_std(r_input.preset.style), base);
	r_input.preset.style = to_std(style_path);
	Vector<String> warnings;
	r_input.call = render_settings_from_dict(p_options, &r_input.float_output, &warnings);
	for (int i = 0; i < warnings.size(); ++i) {
		WARN_PRINT("LfxRenderer: " + warnings[i]);
	}
	if (style_path.empty()) {
		return _fail("the preset has no style");
	}
	Ref<LfxStyle> style = ResourceLoader::load(style_path, "LfxStyle");
	if (style.is_null()) {
		return _fail("cannot load style " + style_path);
	}
	if (!style->is_valid()) {
		return _fail(style_path + ": " + style->get_error());
	}
	r_input.styles = style->get_style_set();
	return OK;
}

Error LfxRenderer::make_jobs(const lfx::Preset &p_preset, const String &p_preset_name, const String &p_base_dir, Vector<Job> &r_jobs, String *r_out_dir) {
	r_jobs.clear();
	std::string text = p_preset.text;
	bool csv = false;
	if (!p_preset.text_file.empty()) {
		const String path = resolve_path(from_std(p_preset.text_file), p_base_dir);
		Error err;
		const String t = FileAccess::get_file_as_string(path, &err);
		if (err != OK) {
			return _fail("cannot read " + path);
		}
		text = to_std(t);
		csv = path.get_extension().to_lower() == "csv";
	}
	std::vector<lfx::LabelJob> jobs;
	const lfx::Status st = lfx::make_jobs(p_preset.mode, text, csv, jobs);
	if (!st) {
		return _fail(from_std(st.message));
	}
	lfx::NameContext ctx{ to_std(p_preset_name), p_preset.style_name, p_preset.size };
	const std::vector<std::string> names = lfx::output_names(p_preset.output, p_preset.mode, ctx, jobs);
	String dir = p_preset.output.dir.empty() ? default_output_dir() : resolve_path(from_std(p_preset.output.dir), p_base_dir);
	if (r_out_dir) {
		*r_out_dir = dir;
	}
	for (size_t i = 0; i < jobs.size(); ++i) {
		Job j;
		j.text = from_std(jobs[i].text);
		j.name = from_std(jobs[i].name);
		j.png_path = dir.plus_file(from_std(names[i]));
		r_jobs.push_back(j);
	}
	return OK;
}

Error LfxRenderer::save_last(const String &p_png_path, bool p_json, lfx::Quantize p_quantize) {
	if (last_image.is_null() || last_image->empty()) {
		return _fail("nothing rendered");
	}
	const String dir = p_png_path.get_base_dir();
	DirAccessRef da = DirAccess::create_for_path(dir);
	if (!da->dir_exists(dir) && da->make_dir_recursive(dir) != OK) {
		return _fail("cannot create " + dir);
	}
	Ref<Image> img = last_image;
	if (img->get_format() != Image::FORMAT_RGBA8) {
		// Float output: quantise for the PNG as the options say.
		if (p_quantize == lfx::Quantize::Round) {
			lfx::ImageRGBA f(last_image->get_width(), last_image->get_height());
			const PoolVector<uint8_t> data = last_image->get_data();
			PoolVector<uint8_t>::Read rd = data.read();
			memcpy(f.px.data(), rd.ptr(), f.px.size() * sizeof(lfx::Pixel));
			img = to_image(f, OUTPUT_ROUND);
		} else {
			img = img->duplicate();
			img->convert(Image::FORMAT_RGBA8);
		}
	}
	if (img->save_png(p_png_path) != OK) {
		return _fail("cannot write " + p_png_path);
	}
	if (p_json) {
		const String json_path = p_png_path.get_basename() + ".json";
		FileAccessRef f = FileAccess::open(json_path, FileAccess::WRITE);
		if (!f) {
			return _fail("cannot write " + json_path);
		}
		f->store_string(get_json(p_png_path));
		f->close();
	}
	return OK;
}

// ---------------------------------------------------------------------------------------------
// Script API

Ref<Image> LfxRenderer::render(const String &p_text, const String &p_font_path, float p_size, const Ref<LfxStyle> &p_style, const Dictionary &p_options) {
	Input in;
	in.preset.font = to_std(p_font_path);
	in.preset.size = p_size;
	// Style name and layout keys in the options too (a preset carries them otherwise).
	Dictionary render_opts = p_options.duplicate();
	if (render_opts.has("style_name")) {
		in.preset.style_name = to_std(render_opts["style_name"]);
		render_opts.erase("style_name");
	}
	if (render_opts.has("align")) {
		lfx::parse_align(to_std(render_opts["align"]), in.preset.align);
		render_opts.erase("align");
	}
	if (render_opts.has("hinting")) {
		lfx::parse_hinting(to_std(render_opts["hinting"]), in.preset.hinting);
		render_opts.erase("hinting");
	}
	if (render_opts.has("kerning")) {
		in.preset.kerning = render_opts["kerning"];
		render_opts.erase("kerning");
	}
	if (render_opts.has("line_spacing")) {
		in.preset.line_spacing = render_opts["line_spacing"];
		render_opts.erase("line_spacing");
	}
	if (render_opts.has("tracking")) {
		in.preset.tracking = render_opts["tracking"];
		render_opts.erase("tracking");
	}
	Vector<String> warnings;
	in.call = render_settings_from_dict(render_opts, &in.float_output, &warnings);
	for (int i = 0; i < warnings.size(); ++i) {
		WARN_PRINT("LfxRenderer: " + warnings[i]);
	}
	if (p_style.is_valid()) {
		if (!p_style->is_valid()) {
			_fail("invalid style: " + p_style->get_error());
			return Ref<Image>();
		}
		in.styles = p_style->get_style_set();
	}
	Ref<Image> img;
	if (render_input(in, p_text, img) != OK) {
		ERR_PRINT("LfxRenderer: " + last_error);
		return Ref<Image>();
	}
	return img;
}

Ref<Image> LfxRenderer::render_preset(const Ref<LfxPreset> &p_preset, const String &p_text_override, const Dictionary &p_options) {
	Input in;
	if (make_input(p_preset, p_options, in) != OK) {
		ERR_PRINT("LfxRenderer: " + last_error);
		return Ref<Image>();
	}
	String text = p_text_override;
	if (text.empty()) {
		Vector<Job> jobs;
		if (make_jobs(in.preset, p_preset->get_preset_name(), p_preset->get_path().get_base_dir(), jobs) != OK || jobs.empty()) {
			ERR_PRINT("LfxRenderer: " + (last_error.empty() ? String("no text") : last_error));
			return Ref<Image>();
		}
		text = jobs[0].text;
	}
	Ref<Image> img;
	if (render_input(in, text, img) != OK) {
		ERR_PRINT("LfxRenderer: " + last_error);
		return Ref<Image>();
	}
	return img;
}

Array LfxRenderer::get_jobs(const Ref<LfxPreset> &p_preset) {
	Array out;
	ERR_FAIL_COND_V(p_preset.is_null(), out);
	Vector<Job> jobs;
	if (make_jobs(p_preset->get_preset(), p_preset->get_preset_name(), p_preset->get_path().get_base_dir(), jobs) != OK) {
		ERR_PRINT("LfxRenderer: " + last_error);
		return out;
	}
	for (int i = 0; i < jobs.size(); ++i) {
		Dictionary d;
		d["text"] = jobs[i].text;
		d["name"] = jobs[i].name;
		d["path"] = jobs[i].png_path;
		out.push_back(d);
	}
	return out;
}

PoolStringArray LfxRenderer::generate(const Ref<LfxPreset> &p_preset, const Dictionary &p_options) {
	PoolStringArray written;
	Input in;
	if (make_input(p_preset, p_options, in) != OK) {
		ERR_PRINT("LfxRenderer: " + last_error);
		return written;
	}
	Vector<Job> jobs;
	if (make_jobs(in.preset, p_preset->get_preset_name(), p_preset->get_path().get_base_dir(), jobs) != OK) {
		ERR_PRINT("LfxRenderer: " + last_error);
		return written;
	}
	in.float_output = false;
	for (int i = 0; i < jobs.size(); ++i) {
		Ref<Image> img;
		if (render_input(in, jobs[i].text, img) != OK || save_last(jobs[i].png_path, in.preset.output.json, last_options.quantize) != OK) {
			ERR_PRINT("LfxRenderer: " + jobs[i].png_path + ": " + last_error);
			continue;
		}
		written.push_back(jobs[i].png_path);
	}
	return written;
}

Dictionary LfxRenderer::get_effective_options(const Ref<LfxPreset> &p_preset, const Dictionary &p_options) const {
	lfx::RenderSettings preset_settings;
	if (p_preset.is_valid()) {
		preset_settings = p_preset->get_preset().render;
	}
	const lfx::ResolvedRender rr = lfx::resolve(lfx::merge(render_settings_from_dict(p_options, nullptr, nullptr), lfx::merge(preset_settings, project_render_settings())));
	return describe_dict(rr);
}

Dictionary LfxRenderer::get_placement() const {
	Dictionary d;
	if (last_image.is_null()) {
		return d;
	}
	d["width"] = last_image->get_width();
	d["height"] = last_image->get_height();
	d["origin"] = Vector2(last.origin_x, last.origin_y);
	d["line_height"] = last.line_height;
	d["base"] = last.base;
	d["lines"] = last.lines;
	d["scale"] = last.scale;
	d["effect_scale"] = last.effect_scale;
	d["gradient_scope"] = last.gradient_scope == lfx::GradientScope::Label ? "label" : "glyph";
	Array glyphs;
	for (const lfx::LabelGlyph &g : last.glyphs) {
		Dictionary gd;
		gd["id"] = int(g.id);
		gd["line"] = g.line;
		gd["position"] = Vector2(g.x, g.y);
		if (g.has_ink) {
			gd["ink"] = Rect2(g.ink_x, g.ink_y, g.ink_w, g.ink_h);
		}
		glyphs.push_back(gd);
	}
	d["glyphs"] = glyphs;
	d["options"] = describe_dict(last_options);
	d["warnings"] = last_warnings;
	return d;
}

String LfxRenderer::get_json(const String &p_image_path) const {
	return from_std(lfx::placement_json(last, to_std(p_image_path), lfx::describe(last_options)));
}

Error LfxRenderer::save_png(const String &p_path) const {
	ERR_FAIL_COND_V(last_image.is_null(), ERR_UNCONFIGURED);
	Ref<Image> img = last_image;
	if (img->get_format() != Image::FORMAT_RGBA8) {
		img = img->duplicate();
		img->convert(Image::FORMAT_RGBA8);
	}
	return img->save_png(p_path);
}

Error LfxRenderer::save_json(const String &p_path) const {
	ERR_FAIL_COND_V(last_image.is_null(), ERR_UNCONFIGURED);
	FileAccessRef f = FileAccess::open(p_path, FileAccess::WRITE);
	ERR_FAIL_COND_V(!f, ERR_CANT_CREATE);
	f->store_string(get_json(p_path.get_basename() + ".png"));
	f->close();
	return OK;
}

static Ref<ImageTexture> to_texture(const Ref<Image> &p_image, const Dictionary &p_options) {
	if (p_image.is_null() || p_image->empty()) {
		return Ref<ImageTexture>();
	}
	Ref<ImageTexture> tex;
	tex.instance();
	tex->create_from_image(p_image, int(p_options.get("texture_flags", int(Texture::FLAG_FILTER))));
	return tex;
}

static Dictionary without_texture_keys(const Dictionary &p_options) {
	Dictionary d = p_options.duplicate();
	d.erase("texture_flags");
	return d;
}

Ref<ImageTexture> LfxRenderer::render_texture(const String &p_text, const String &p_font_path, float p_size, const Ref<LfxStyle> &p_style, const Dictionary &p_options) {
	return to_texture(render(p_text, p_font_path, p_size, p_style, without_texture_keys(p_options)), p_options);
}

Ref<ImageTexture> LfxRenderer::render_preset_texture(const Ref<LfxPreset> &p_preset, const String &p_text_override, const Dictionary &p_options) {
	return to_texture(render_preset(p_preset, p_text_override, without_texture_keys(p_options)), p_options);
}

void LfxRenderer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("render", "text", "font_path", "size", "style", "options"), &LfxRenderer::render, DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("render_preset", "preset", "text_override", "options"), &LfxRenderer::render_preset, DEFVAL(String()), DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("render_texture", "text", "font_path", "size", "style", "options"), &LfxRenderer::render_texture, DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("render_preset_texture", "preset", "text_override", "options"), &LfxRenderer::render_preset_texture, DEFVAL(String()), DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("get_jobs", "preset"), &LfxRenderer::get_jobs);
	ClassDB::bind_method(D_METHOD("generate", "preset", "options"), &LfxRenderer::generate, DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("get_effective_options", "preset", "options"), &LfxRenderer::get_effective_options, DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("get_placement"), &LfxRenderer::get_placement);
	ClassDB::bind_method(D_METHOD("get_warnings"), &LfxRenderer::get_warnings);
	ClassDB::bind_method(D_METHOD("get_error"), &LfxRenderer::get_error);
	ClassDB::bind_method(D_METHOD("save_png", "path"), &LfxRenderer::save_png);
	ClassDB::bind_method(D_METHOD("save_json", "path"), &LfxRenderer::save_json);
	ClassDB::bind_method(D_METHOD("get_json", "image_path"), &LfxRenderer::get_json, DEFVAL(String()));
}
