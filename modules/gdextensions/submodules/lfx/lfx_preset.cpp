/*************************************************************************/
/*  lfx_preset.cpp                                                       */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

#include "lfx_preset.h"

#include "core/os/file_access.h"

#include "lfx/io.h"
#include "lfx_godot.h"

using namespace lfx_godot;

void LfxPreset::set_preset(const lfx::Preset &p_preset) {
	preset = p_preset;
	_change_notify();
	emit_changed();
}

Error LfxPreset::parse_yaml(const String &p_text, PoolStringArray *r_warnings) {
	lfx::Preset p;
	std::vector<std::string> w;
	const lfx::Status st = lfx::load_preset_yaml(to_std(p_text), p, &w);
	if (r_warnings) {
		for (const std::string &s : w) {
			r_warnings->push_back(from_std(s));
		}
	}
	if (!st) {
		ERR_PRINT("lfx preset: " + from_std(st.message));
		return ERR_PARSE_ERROR;
	}
	set_preset(p);
	return OK;
}

String LfxPreset::to_yaml() const {
	return from_std(lfx::save_preset_yaml(preset));
}

String LfxPreset::get_preset_name() const {
	const String p = get_path();
	return p.empty() ? String("label") : p.get_file().get_basename();
}

// ---------------------------------------------------------------------------------------------
// Properties

bool LfxPreset::_set(const StringName &p_name, const Variant &p_value) {
	const String n = p_name;
	lfx::Preset &p = preset;
	lfx::RenderSettings &r = p.render;
	lfx::OutputSettings &o = p.output;
	if (n == "style") {
		p.style = to_std(p_value);
	} else if (n == "style_name") {
		p.style_name = to_std(p_value);
	} else if (n == "font") {
		p.font = to_std(p_value);
	} else if (n == "size") {
		p.size = CLAMP(float(p_value), 1.0f, 2048.0f);
	} else if (n == "hinting") {
		p.hinting = lfx::Hinting(CLAMP(int(p_value), 0, 2));
	} else if (n == "kerning") {
		p.kerning = p_value;
	} else if (n == "mode") {
		p.mode = int(p_value) == 1 ? lfx::LabelMode::Batch : lfx::LabelMode::Single;
		_change_notify();
	} else if (n == "text") {
		p.text = to_std(p_value);
	} else if (n == "text_file") {
		p.text_file = to_std(p_value);
	} else if (n == "align") {
		p.align = lfx::Align(CLAMP(int(p_value), 0, 2));
	} else if (n == "line_spacing") {
		p.line_spacing = p_value;
	} else if (n == "tracking") {
		p.tracking = p_value;
	} else if (n == "render_quantize") {
		const int v = p_value;
		r.quantize = v == 1 ? std::optional<lfx::Quantize>(lfx::Quantize::Round) : v == 2 ? std::optional<lfx::Quantize>(lfx::Quantize::Truncate)
																						  : std::nullopt;
	} else if (n == "render_gradient_scope") {
		const int v = p_value;
		r.gradient_scope = v == 1 ? std::optional<lfx::GradientScope>(lfx::GradientScope::Glyph) : v == 2 ? std::optional<lfx::GradientScope>(lfx::GradientScope::Label)
																										  : std::nullopt;
	} else if (n == "render_effect_scale") {
		const String s = String(p_value).strip_edges();
		float k;
		if (s.empty()) {
			r.effect_scale.reset();
		} else if (lfx::parse_effect_scale(to_std(s), k)) {
			r.effect_scale = k;
		}
	} else if (n == "render_margin_mode") {
		const int v = p_value;
		if (v == 0) {
			r.margin.reset();
		} else if (v == 1) {
			r.margin = -1;
		} else {
			r.margin = MAX(r.margin.value_or(0), 0);
		}
		_change_notify();
	} else if (n == "render_margin") {
		if (r.margin && *r.margin >= 0) {
			r.margin = MAX(int(p_value), 0);
		}
	} else if (n == "render_crop") {
		const int v = p_value;
		r.crop = v == 1 ? std::optional<bool>(true) : v == 2 ? std::optional<bool>(false)
															 : std::nullopt;
	} else if (n == "render_background_mode") {
		const int v = p_value;
		if (v == 0) {
			r.background.reset();
		} else if (v == 1) {
			r.background = lfx::Pixel();
		} else {
			lfx::Pixel px = r.background.value_or(lfx::Pixel{ 0, 0, 0, 1 });
			if (px.a <= 0.0f) {
				px.a = 1.0f;
			}
			r.background = px;
		}
		_change_notify();
	} else if (n == "render_background") {
		if (r.background && r.background->a > 0.0f) {
			const Color c = p_value;
			r.background = lfx::Pixel{ c.r, c.g, c.b, MAX(c.a, 1.0f / 255.0f) };
		}
	} else if (n == "output_dir") {
		o.dir = to_std(p_value);
	} else if (n == "output_prefix_mode") {
		if (int(p_value) == 0) {
			o.prefix.reset();
		} else if (!o.prefix) {
			o.prefix = to_std(get_preset_name() + "_");
		}
		_change_notify();
	} else if (n == "output_prefix") {
		if (o.prefix) {
			o.prefix = to_std(p_value);
		}
	} else if (n == "output_number") {
		const int v = p_value;
		o.number = v == 1 ? std::optional<bool>(true) : v == 2 ? std::optional<bool>(false)
															   : std::nullopt;
	} else if (n == "output_number_start") {
		o.start = p_value;
	} else if (n == "output_number_step") {
		o.step = p_value;
	} else if (n == "output_number_digits") {
		o.digits = CLAMP(int(p_value), 1, 9);
	} else if (n == "output_text_part") {
		const int v = p_value;
		o.text_part = v == 1 ? std::optional<lfx::TextPart>(lfx::TextPart::Slug) : v == 2 ? std::optional<lfx::TextPart>(lfx::TextPart::None)
				: v == 3																  ? std::optional<lfx::TextPart>(lfx::TextPart::CsvName)
																						  : std::nullopt;
	} else if (n == "output_separator") {
		o.separator = to_std(p_value);
	} else if (n == "output_pattern") {
		o.pattern = to_std(p_value);
	} else if (n == "output_json") {
		o.json = p_value;
	} else {
		return false;
	}
	emit_changed();
	return true;
}

bool LfxPreset::_get(const StringName &p_name, Variant &r_ret) const {
	const String n = p_name;
	const lfx::Preset &p = preset;
	const lfx::RenderSettings &r = p.render;
	const lfx::OutputSettings &o = p.output;
	if (n == "style") {
		r_ret = from_std(p.style);
	} else if (n == "style_name") {
		r_ret = from_std(p.style_name);
	} else if (n == "font") {
		r_ret = from_std(p.font);
	} else if (n == "size") {
		r_ret = p.size;
	} else if (n == "hinting") {
		r_ret = int(p.hinting);
	} else if (n == "kerning") {
		r_ret = p.kerning;
	} else if (n == "mode") {
		r_ret = p.mode == lfx::LabelMode::Batch ? 1 : 0;
	} else if (n == "text") {
		r_ret = from_std(p.text);
	} else if (n == "text_file") {
		r_ret = from_std(p.text_file);
	} else if (n == "align") {
		r_ret = int(p.align);
	} else if (n == "line_spacing") {
		r_ret = p.line_spacing;
	} else if (n == "tracking") {
		r_ret = p.tracking;
	} else if (n == "render_quantize") {
		r_ret = r.quantize ? (*r.quantize == lfx::Quantize::Truncate ? 2 : 1) : 0;
	} else if (n == "render_gradient_scope") {
		r_ret = r.gradient_scope ? (*r.gradient_scope == lfx::GradientScope::Label ? 2 : 1) : 0;
	} else if (n == "render_effect_scale") {
		r_ret = r.effect_scale ? from_std(lfx::effect_scale_name(*r.effect_scale)) : String();
	} else if (n == "render_margin_mode") {
		r_ret = r.margin ? (*r.margin < 0 ? 1 : 2) : 0;
	} else if (n == "render_margin") {
		r_ret = r.margin && *r.margin >= 0 ? *r.margin : 0;
	} else if (n == "render_crop") {
		r_ret = r.crop ? (*r.crop ? 1 : 2) : 0;
	} else if (n == "render_background_mode") {
		r_ret = r.background ? (r.background->a > 0.0f ? 2 : 1) : 0;
	} else if (n == "render_background") {
		const lfx::Pixel px = r.background.value_or(lfx::Pixel{ 0, 0, 0, 1 });
		r_ret = Color(px.r, px.g, px.b, px.a > 0.0f ? px.a : 1.0f);
	} else if (n == "output_dir") {
		r_ret = from_std(o.dir);
	} else if (n == "output_prefix_mode") {
		r_ret = o.prefix ? 1 : 0;
	} else if (n == "output_prefix") {
		r_ret = o.prefix ? from_std(*o.prefix) : get_preset_name() + "_";
	} else if (n == "output_number") {
		r_ret = o.number ? (*o.number ? 1 : 2) : 0;
	} else if (n == "output_number_start") {
		r_ret = o.start;
	} else if (n == "output_number_step") {
		r_ret = o.step;
	} else if (n == "output_number_digits") {
		r_ret = o.digits;
	} else if (n == "output_text_part") {
		r_ret = o.text_part ? (*o.text_part == lfx::TextPart::Slug ? 1 : *o.text_part == lfx::TextPart::None ? 2
																											 : 3)
							: 0;
	} else if (n == "output_separator") {
		r_ret = from_std(o.separator);
	} else if (n == "output_pattern") {
		r_ret = from_std(o.pattern);
	} else if (n == "output_json") {
		r_ret = o.json;
	} else {
		return false;
	}
	return true;
}

void LfxPreset::_get_property_list(List<PropertyInfo> *p_list) const {
	const lfx::RenderSettings &r = preset.render;
	const uint32_t hidden = PROPERTY_USAGE_STORAGE; // kept for scripts, not shown
	const uint32_t shown = PROPERTY_USAGE_DEFAULT;
	p_list->push_back(PropertyInfo(Variant::STRING, "style", PROPERTY_HINT_FILE, "*.lfxstyle"));
	p_list->push_back(PropertyInfo(Variant::STRING, "style_name"));
	p_list->push_back(PropertyInfo(Variant::STRING, "font", PROPERTY_HINT_FILE, "*.ttf,*.otf,*.ttc,*.otc"));
	p_list->push_back(PropertyInfo(Variant::REAL, "size", PROPERTY_HINT_RANGE, "1,1024,0.5,or_greater"));
	p_list->push_back(PropertyInfo(Variant::INT, "hinting", PROPERTY_HINT_ENUM, "None,Light,Normal"));
	p_list->push_back(PropertyInfo(Variant::BOOL, "kerning"));
	p_list->push_back(PropertyInfo(Variant::INT, "mode", PROPERTY_HINT_ENUM, "Single Label,One Label Per Line"));
	p_list->push_back(PropertyInfo(Variant::STRING, "text", PROPERTY_HINT_MULTILINE_TEXT));
	p_list->push_back(PropertyInfo(Variant::STRING, "text_file", PROPERTY_HINT_FILE, "*.txt,*.csv"));
	p_list->push_back(PropertyInfo(Variant::INT, "align", PROPERTY_HINT_ENUM, "Left,Center,Right"));
	p_list->push_back(PropertyInfo(Variant::INT, "line_spacing", PROPERTY_HINT_RANGE, "-256,256,1"));
	p_list->push_back(PropertyInfo(Variant::INT, "tracking", PROPERTY_HINT_RANGE, "-256,256,1"));

	p_list->push_back(PropertyInfo(Variant::NIL, "Render", PROPERTY_HINT_NONE, "render_", PROPERTY_USAGE_GROUP));
	p_list->push_back(PropertyInfo(Variant::INT, "render_quantize", PROPERTY_HINT_ENUM, "Project Default,Round,Truncate"));
	p_list->push_back(PropertyInfo(Variant::INT, "render_gradient_scope", PROPERTY_HINT_ENUM, "Project Default,Glyph,Label"));
	p_list->push_back(PropertyInfo(Variant::STRING, "render_effect_scale", PROPERTY_HINT_PLACEHOLDER_TEXT, "project default (auto | off | factor)"));
	p_list->push_back(PropertyInfo(Variant::INT, "render_margin_mode", PROPERTY_HINT_ENUM, "Project Default,Auto,Pixels"));
	p_list->push_back(PropertyInfo(Variant::INT, "render_margin", PROPERTY_HINT_RANGE, "0,256,1", r.margin && *r.margin >= 0 ? shown : hidden));
	p_list->push_back(PropertyInfo(Variant::INT, "render_crop", PROPERTY_HINT_ENUM, "Project Default,On,Off"));
	p_list->push_back(PropertyInfo(Variant::INT, "render_background_mode", PROPERTY_HINT_ENUM, "Project Default,Transparent,Color"));
	p_list->push_back(PropertyInfo(Variant::COLOR, "render_background", PROPERTY_HINT_NONE, "", r.background && r.background->a > 0.0f ? shown : hidden));

	p_list->push_back(PropertyInfo(Variant::NIL, "Output", PROPERTY_HINT_NONE, "output_", PROPERTY_USAGE_GROUP));
	p_list->push_back(PropertyInfo(Variant::STRING, "output_dir", PROPERTY_HINT_DIR));
	p_list->push_back(PropertyInfo(Variant::INT, "output_prefix_mode", PROPERTY_HINT_ENUM, "Preset Name,Custom"));
	p_list->push_back(PropertyInfo(Variant::STRING, "output_prefix", PROPERTY_HINT_NONE, "", preset.output.prefix ? shown : hidden));
	p_list->push_back(PropertyInfo(Variant::INT, "output_number", PROPERTY_HINT_ENUM, "Default,On,Off"));
	p_list->push_back(PropertyInfo(Variant::INT, "output_number_start"));
	p_list->push_back(PropertyInfo(Variant::INT, "output_number_step"));
	p_list->push_back(PropertyInfo(Variant::INT, "output_number_digits", PROPERTY_HINT_RANGE, "1,9,1"));
	p_list->push_back(PropertyInfo(Variant::INT, "output_text_part", PROPERTY_HINT_ENUM, "Default,Slug,None,CSV Name"));
	p_list->push_back(PropertyInfo(Variant::STRING, "output_separator"));
	p_list->push_back(PropertyInfo(Variant::STRING, "output_pattern", PROPERTY_HINT_PLACEHOLDER_TEXT, "{prefix}{n}_{slug}"));
	p_list->push_back(PropertyInfo(Variant::BOOL, "output_json"));
}

void LfxPreset::_bind_methods() {
	ClassDB::bind_method(D_METHOD("parse_yaml", "text"), &LfxPreset::_parse_yaml_bind);
	ClassDB::bind_method(D_METHOD("to_yaml"), &LfxPreset::to_yaml);
	ClassDB::bind_method(D_METHOD("get_preset_name"), &LfxPreset::get_preset_name);
}

// ---------------------------------------------------------------------------------------------

RES ResourceFormatLoaderLfxPreset::load(const String &p_path, const String &p_original_path, Error *r_error, bool p_no_subresource_cache) {
	Error err;
	const String text = FileAccess::get_file_as_string(p_path, &err);
	if (err != OK) {
		if (r_error) {
			*r_error = err;
		}
		ERR_FAIL_V_MSG(RES(), "Cannot read lfx preset: " + p_path);
	}
	Ref<LfxPreset> preset;
	preset.instance();
	PoolStringArray warnings;
	err = preset->parse_yaml(text, &warnings);
	for (int i = 0; i < warnings.size(); ++i) {
		WARN_PRINT("lfx preset " + p_path + ": " + warnings[i]);
	}
	if (r_error) {
		*r_error = err;
	}
	if (err != OK) {
		return RES();
	}
	return preset;
}

void ResourceFormatLoaderLfxPreset::get_recognized_extensions(List<String> *p_extensions) const {
	p_extensions->push_back("lfxpreset");
}

bool ResourceFormatLoaderLfxPreset::handles_type(const String &p_type) const {
	return p_type == "LfxPreset";
}

String ResourceFormatLoaderLfxPreset::get_resource_type(const String &p_path) const {
	return p_path.get_extension().to_lower() == "lfxpreset" ? "LfxPreset" : "";
}

Error ResourceFormatSaverLfxPreset::save(const String &p_path, const RES &p_resource, uint32_t p_flags) {
	Ref<LfxPreset> preset = p_resource;
	ERR_FAIL_COND_V(preset.is_null(), ERR_INVALID_PARAMETER);
	Error err;
	FileAccessRef f = FileAccess::open(p_path, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err != OK, err, "Cannot write lfx preset: " + p_path);
	const CharString u = preset->to_yaml().utf8();
	f->store_buffer((const uint8_t *)u.get_data(), u.length());
	f->close();
	return OK;
}

bool ResourceFormatSaverLfxPreset::recognize(const RES &p_resource) const {
	return Object::cast_to<LfxPreset>(*p_resource) != nullptr;
}

void ResourceFormatSaverLfxPreset::get_recognized_extensions(const RES &p_resource, List<String> *p_extensions) const {
	if (Object::cast_to<LfxPreset>(*p_resource)) {
		p_extensions->push_back("lfxpreset");
	}
}
