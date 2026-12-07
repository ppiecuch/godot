/*************************************************************************/
/*  lfx_style.cpp                                                        */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

#include "lfx_style.h"

#include "core/os/file_access.h"

#include "lfx/io.h"
#include "lfx_godot.h"
#include "yaml-cpp/yaml.h"

using namespace lfx_godot;

Error LfxStyle::set_yaml_text(const String &p_text) {
	yaml_text = p_text;
	warnings.resize(0);
	error = String();
	std::shared_ptr<lfx::StyleSet> s = std::make_shared<lfx::StyleSet>();
	const lfx::Status st = lfx::load_style_yaml(to_std(p_text), decode_png, *s);
	for (const std::string &w : s->warnings) {
		warnings.push_back(from_std(w));
	}
	if (!st) {
		error = from_std(st.message);
		set.reset();
		emit_changed();
		return ERR_PARSE_ERROR;
	}
	set = s;
	emit_changed();
	return OK;
}

PoolStringArray LfxStyle::get_style_names() const {
	PoolStringArray names;
	if (set) {
		for (const auto &kv : set->styles) {
			names.push_back(from_std(kv.first));
		}
	}
	return names;
}

bool LfxStyle::has_style(const String &p_name) const {
	return set && set->find(to_std(p_name)) != nullptr;
}

float LfxStyle::get_source_font_size() const {
	return set ? set->font_size : 0.0f;
}

Dictionary LfxStyle::get_source() const {
	Dictionary d;
	try {
		const YAML::Node root = YAML::Load(to_std(yaml_text));
		const YAML::Node src = root["source"];
		if (src && src.IsMap()) {
			for (auto it = src.begin(); it != src.end(); ++it) {
				if (it->second.IsScalar()) {
					d[from_std(it->first.as<std::string>())] = from_std(it->second.as<std::string>());
				}
			}
		}
	} catch (const std::exception &) {
	}
	return d;
}

void LfxStyle::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_yaml_text", "text"), &LfxStyle::set_yaml_text);
	ClassDB::bind_method(D_METHOD("get_yaml_text"), &LfxStyle::get_yaml_text);
	ClassDB::bind_method(D_METHOD("is_valid"), &LfxStyle::is_valid);
	ClassDB::bind_method(D_METHOD("get_error"), &LfxStyle::get_error);
	ClassDB::bind_method(D_METHOD("get_warnings"), &LfxStyle::get_warnings);
	ClassDB::bind_method(D_METHOD("get_style_names"), &LfxStyle::get_style_names);
	ClassDB::bind_method(D_METHOD("has_style", "name"), &LfxStyle::has_style);
	ClassDB::bind_method(D_METHOD("get_source_font_size"), &LfxStyle::get_source_font_size);
	ClassDB::bind_method(D_METHOD("get_source"), &LfxStyle::get_source);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "yaml_text", PROPERTY_HINT_MULTILINE_TEXT, "", PROPERTY_USAGE_EDITOR), "set_yaml_text", "get_yaml_text");
}

// ---------------------------------------------------------------------------------------------

RES ResourceFormatLoaderLfxStyle::load(const String &p_path, const String &p_original_path, Error *r_error, bool p_no_subresource_cache) {
	Error err;
	const String text = FileAccess::get_file_as_string(p_path, &err);
	if (err != OK) {
		if (r_error) {
			*r_error = err;
		}
		ERR_FAIL_V_MSG(RES(), "Cannot read lfx style: " + p_path);
	}
	Ref<LfxStyle> style;
	style.instance();
	if (style->set_yaml_text(text) != OK) {
		// Still returned, so the dock can show the file and the error.
		WARN_PRINT("lfx style " + p_path + ": " + style->get_error());
	}
	if (r_error) {
		*r_error = OK;
	}
	return style;
}

void ResourceFormatLoaderLfxStyle::get_recognized_extensions(List<String> *p_extensions) const {
	p_extensions->push_back("lfxstyle");
}

bool ResourceFormatLoaderLfxStyle::handles_type(const String &p_type) const {
	return p_type == "LfxStyle";
}

String ResourceFormatLoaderLfxStyle::get_resource_type(const String &p_path) const {
	return p_path.get_extension().to_lower() == "lfxstyle" ? "LfxStyle" : "";
}

Error ResourceFormatSaverLfxStyle::save(const String &p_path, const RES &p_resource, uint32_t p_flags) {
	Ref<LfxStyle> style = p_resource;
	ERR_FAIL_COND_V(style.is_null(), ERR_INVALID_PARAMETER);
	Error err;
	FileAccessRef f = FileAccess::open(p_path, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err != OK, err, "Cannot write lfx style: " + p_path);
	const CharString u = style->get_yaml_text().utf8();
	f->store_buffer((const uint8_t *)u.get_data(), u.length());
	f->close();
	return OK;
}

bool ResourceFormatSaverLfxStyle::recognize(const RES &p_resource) const {
	return Object::cast_to<LfxStyle>(*p_resource) != nullptr;
}

void ResourceFormatSaverLfxStyle::get_recognized_extensions(const RES &p_resource, List<String> *p_extensions) const {
	if (Object::cast_to<LfxStyle>(*p_resource)) {
		p_extensions->push_back("lfxstyle");
	}
}
