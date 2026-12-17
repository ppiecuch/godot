/*************************************************************************/
/*  lfx_godot.cpp                                                        */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: thirdparty/liblfx/NOTICE. Glue: MIT, as the module.          */
/*************************************************************************/

#include "lfx_godot.h"

#include "core/pool_vector.h"
#include "core/project_settings.h"

#include <cstring>

namespace lfx_godot {

static_assert(sizeof(lfx::Pixel) == 4 * sizeof(float), "lfx::Pixel must be four packed floats");

lfx::Status decode_png(const std::vector<uint8_t> &png, lfx::ImageRGBA &out) {
	if (png.empty()) {
		return lfx::Status::error("empty PNG");
	}
	PoolVector<uint8_t> buf;
	buf.resize(int(png.size()));
	{
		PoolVector<uint8_t>::Write w = buf.write();
		memcpy(w.ptr(), png.data(), png.size());
	}
	Ref<Image> img;
	img.instance();
	if (img->load_png_from_buffer(buf) != OK || img->empty()) {
		return lfx::Status::error("cannot decode embedded PNG");
	}
	img->convert(Image::FORMAT_RGBA8); // 8-bit sources: exact; same levels liblfx's stb loader gives
	const int w = img->get_width(), h = img->get_height();
	out = lfx::ImageRGBA(w, h);
	PoolVector<uint8_t> data = img->get_data();
	PoolVector<uint8_t>::Read r = data.read();
	for (int i = 0; i < w * h; ++i) {
		const uint8_t *p = r.ptr() + i * 4;
		out.px[size_t(i)] = lfx::Pixel{ p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f, p[3] / 255.0f };
	}
	return lfx::Status::success();
}

Ref<Image> to_image(const lfx::ImageRGBA &img, OutputFormat fmt) {
	Ref<Image> out;
	out.instance();
	if (img.empty()) {
		return out;
	}
	PoolVector<uint8_t> data;
	if (fmt == OUTPUT_ROUND) {
		std::vector<unsigned char> b;
		lfx::to_rgba8(img, lfx::Quantize::Round, b);
		data.resize(int(b.size()));
		PoolVector<uint8_t>::Write w = data.write();
		memcpy(w.ptr(), b.data(), b.size());
	} else {
		const size_t bytes = img.px.size() * sizeof(lfx::Pixel);
		data.resize(int(bytes));
		PoolVector<uint8_t>::Write w = data.write();
		memcpy(w.ptr(), img.px.data(), bytes);
	}
	if (fmt == OUTPUT_ROUND) {
		out->create(img.w, img.h, false, Image::FORMAT_RGBA8, data);
	} else {
		out->create(img.w, img.h, false, Image::FORMAT_RGBAF, data);
		if (fmt == OUTPUT_TRUNCATE) {
			out->convert(Image::FORMAT_RGBA8); // Godot's own float -> 8-bit conversion
		}
	}
	return out;
}

// ---------------------------------------------------------------------------------------------
// Project settings

void register_project_settings() {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	GLOBAL_DEF("lfx/render/quantize", "round");
	ps->set_custom_property_info("lfx/render/quantize", PropertyInfo(Variant::STRING, "lfx/render/quantize", PROPERTY_HINT_ENUM, "round,truncate"));
	GLOBAL_DEF("lfx/render/gradient_scope", "style");
	ps->set_custom_property_info("lfx/render/gradient_scope", PropertyInfo(Variant::STRING, "lfx/render/gradient_scope", PROPERTY_HINT_ENUM, "style,glyph,label"));
	GLOBAL_DEF("lfx/render/effect_scale", "auto");
	ps->set_custom_property_info("lfx/render/effect_scale", PropertyInfo(Variant::STRING, "lfx/render/effect_scale", PROPERTY_HINT_PLACEHOLDER_TEXT, "auto | off | factor"));
	GLOBAL_DEF("lfx/render/margin", -1);
	ps->set_custom_property_info("lfx/render/margin", PropertyInfo(Variant::INT, "lfx/render/margin", PROPERTY_HINT_RANGE, "-1,256,1"));
	GLOBAL_DEF("lfx/render/crop", true);
	GLOBAL_DEF("lfx/render/background", Color(0, 0, 0, 0));
	GLOBAL_DEF("lfx/output/dir", "res://lfx_labels/");
	ps->set_custom_property_info("lfx/output/dir", PropertyInfo(Variant::STRING, "lfx/output/dir", PROPERTY_HINT_DIR));
}

static void apply_entry(lfx::RenderSettings &s, const String &key, const Variant &v, bool *r_float, Vector<String> *r_warnings) {
	const String sv = v.get_type() == Variant::STRING ? String(v) : String();
	if (key == "quantize") {
		if (sv == "none") {
			if (r_float) {
				*r_float = true;
			}
			return;
		}
		lfx::Quantize q;
		if (lfx::parse_quantize(to_std(sv), q)) {
			s.quantize = q;
		} else if (r_warnings) {
			r_warnings->push_back("quantize must be round, truncate or none, not '" + String(v) + "'");
		}
	} else if (key == "gradient_scope") {
		if (sv == "glyph") {
			s.gradient_scope = lfx::GradientScope::Glyph;
		} else if (sv == "label") {
			s.gradient_scope = lfx::GradientScope::Label;
		} else if (sv != "style" && r_warnings) {
			r_warnings->push_back("gradient_scope must be style, glyph or label, not '" + String(v) + "'");
		}
	} else if (key == "effect_scale") {
		float k;
		if (v.get_type() == Variant::REAL || v.get_type() == Variant::INT) {
			const float f = float(v);
			if (f >= 0.0f) {
				s.effect_scale = f;
			}
		} else if (lfx::parse_effect_scale(to_std(String(v).strip_edges()), k)) {
			s.effect_scale = k;
		} else if (r_warnings) {
			r_warnings->push_back("effect_scale must be auto, off or a factor, not '" + String(v) + "'");
		}
	} else if (key == "margin") {
		if (sv == "auto") {
			s.margin = -1;
		} else {
			s.margin = int(v) < 0 ? -1 : int(v);
		}
	} else if (key == "crop") {
		s.crop = bool(v);
	} else if (key == "background") {
		if (v.get_type() == Variant::COLOR) {
			const Color c = v;
			s.background = lfx::Pixel{ c.r, c.g, c.b, c.a };
		} else {
			lfx::Pixel p;
			if (lfx::parse_color(to_std(sv), p)) {
				s.background = p;
			} else if (r_warnings) {
				r_warnings->push_back("bad background '" + String(v) + "'");
			}
		}
	} else if (r_warnings) {
		r_warnings->push_back("unknown render option '" + key + "'");
	}
}

lfx::RenderSettings project_render_settings() {
	lfx::RenderSettings s;
	static const char *const keys[] = { "quantize", "gradient_scope", "effect_scale", "margin", "crop", "background" };
	for (const char *k : keys) {
		const String path = String("lfx/render/") + k;
		if (ProjectSettings::get_singleton()->has_setting(path)) {
			apply_entry(s, k, ProjectSettings::get_singleton()->get(path), nullptr, nullptr);
		}
	}
	return s;
}

String default_output_dir() {
	const String d = GLOBAL_GET("lfx/output/dir");
	return d.empty() ? String("res://lfx_labels/") : d;
}

lfx::RenderSettings render_settings_from_dict(const Dictionary &d, bool *r_float, Vector<String> *r_warnings) {
	lfx::RenderSettings s;
	const Array keys = d.keys();
	for (int i = 0; i < keys.size(); ++i) {
		apply_entry(s, String(keys[i]), d[keys[i]], r_float, r_warnings);
	}
	return s;
}

Dictionary describe_dict(const lfx::ResolvedRender &r) {
	Dictionary d;
	for (const auto &kv : lfx::describe(r)) {
		d[from_std(kv.first)] = from_std(kv.second);
	}
	return d;
}

String resolve_path(const String &p_path, const String &p_base_dir) {
	if (p_path.empty() || p_path.begins_with("res://") || p_path.begins_with("user://") || p_path.is_abs_path()) {
		return p_path;
	}
	return p_base_dir.plus_file(p_path).simplify_path();
}

} // namespace lfx_godot
