// *.lfxpreset (YAML) read / write.
#include <fstream>
#include <sstream>

#include "lfx/io.h"
#include "yaml-cpp/yaml.h"

namespace lfx {

namespace {

struct Reader {
	std::vector<std::string> *warnings;
	void warn(const std::string &m) const {
		if (warnings)
			warnings->push_back(m);
	}
	std::string str(const YAML::Node &n, const char *k, const std::string &def = "") const {
		const YAML::Node v = n[k];
		return v && v.IsScalar() ? v.as<std::string>() : def;
	}
	template <class T>
	bool get(const YAML::Node &n, const char *k, T &out) const {
		const YAML::Node v = n[k];
		if (!v || !v.IsScalar())
			return false;
		try {
			out = v.as<T>();
			return true;
		} catch (const std::exception &) {
			warn(std::string("bad value for '") + k + "': " + v.as<std::string>());
			return false;
		}
	}
};

void read_render(const Reader &r, const YAML::Node &n, RenderSettings &s) {
	if (!n || !n.IsMap())
		return;
	std::string v;
	if (!(v = r.str(n, "quantize")).empty()) {
		Quantize q;
		if (parse_quantize(v, q))
			s.quantize = q;
		else
			r.warn("quantize must be round or truncate, not '" + v + "'");
	}
	if (!(v = r.str(n, "gradient_scope")).empty()) {
		if (v == "glyph")
			s.gradient_scope = GradientScope::Glyph;
		else if (v == "label")
			s.gradient_scope = GradientScope::Label;
		else
			r.warn("gradient_scope must be glyph or label, not '" + v + "'");
	}
	if (!(v = r.str(n, "effect_scale")).empty()) {
		float k;
		if (parse_effect_scale(v, k))
			s.effect_scale = k;
		else
			r.warn("effect_scale must be auto, off or a factor, not '" + v + "'");
	}
	if (!(v = r.str(n, "margin")).empty()) {
		int m;
		if (v == "auto")
			s.margin = -1;
		else if (r.get(n, "margin", m))
			s.margin = m;
	}
	bool b;
	if (r.get(n, "crop", b))
		s.crop = b;
	if (!(v = r.str(n, "background")).empty()) {
		Pixel p;
		if (parse_color(v, p))
			s.background = p;
		else
			r.warn("bad background colour '" + v + "'");
	}
}

void read_output(const Reader &r, const YAML::Node &n, OutputSettings &o) {
	if (!n || !n.IsMap())
		return;
	o.dir = r.str(n, "dir");
	if (n["prefix"] && n["prefix"].IsScalar())
		o.prefix = n["prefix"].as<std::string>();
	const YAML::Node num = n["number"];
	if (num && num.IsScalar()) {
		bool b;
		if (r.get(n, "number", b))
			o.number = b;
	} else if (num && num.IsMap()) {
		bool b;
		if (r.get(num, "enabled", b))
			o.number = b;
		r.get(num, "start", o.start);
		r.get(num, "step", o.step);
		r.get(num, "digits", o.digits);
		if (o.digits < 1)
			o.digits = 1;
		if (o.digits > 9)
			o.digits = 9;
	}
	const std::string tp = r.str(n, "text_part");
	if (!tp.empty()) {
		TextPart t;
		if (parse_text_part(tp, t))
			o.text_part = t;
		else
			r.warn("text_part must be slug, none or csv_name, not '" + tp + "'");
	}
	if (n["separator"] && n["separator"].IsScalar())
		o.separator = n["separator"].as<std::string>();
	o.pattern = r.str(n, "pattern");
	r.get(n, "json", o.json);
}

} // namespace

Status load_preset_yaml(const std::string &text, Preset &out, std::vector<std::string> *warnings) {
	out = Preset();
	try {
		const YAML::Node root = YAML::Load(text);
		if (!root || !root.IsMap())
			return Status::error("not a YAML mapping");
		if (!root["lfx_preset"] || root["lfx_preset"].as<int>() != 1)
			return Status::error("not an lfx preset (missing 'lfx_preset: 1')");
		Reader r{ warnings };
		out.style = r.str(root, "style");
		out.style_name = r.str(root, "style_name", "default");
		out.font = r.str(root, "font");
		r.get(root, "size", out.size);
		std::string v;
		if (!(v = r.str(root, "hinting")).empty() && !parse_hinting(v, out.hinting))
			r.warn("hinting must be none, light or normal, not '" + v + "'");
		r.get(root, "kerning", out.kerning);
		if (!(v = r.str(root, "mode")).empty()) {
			if (v == "single")
				out.mode = LabelMode::Single;
			else if (v == "batch")
				out.mode = LabelMode::Batch;
			else
				r.warn("mode must be single or batch, not '" + v + "'");
		}
		out.text = r.str(root, "text");
		// Trailing newlines mean nothing in a label (yaml-cpp's `|` blocks add one).
		while (!out.text.empty() && (out.text.back() == '\n' || out.text.back() == '\r'))
			out.text.pop_back();
		out.text_file = r.str(root, "text_file");
		const YAML::Node lay = root["layout"];
		if (lay && lay.IsMap()) {
			if (!(v = r.str(lay, "align")).empty() && !parse_align(v, out.align))
				r.warn("align must be left, center or right, not '" + v + "'");
			r.get(lay, "line_spacing", out.line_spacing);
			r.get(lay, "tracking", out.tracking);
		}
		read_render(r, root["render"], out.render);
		read_output(r, root["output"], out.output);
	} catch (const std::exception &e) {
		return Status::error(std::string("YAML: ") + e.what());
	}
	return Status::success();
}

Status load_preset_yaml_file(const std::string &path, Preset &out, std::vector<std::string> *warnings) {
	std::ifstream f(path, std::ios::binary);
	if (!f)
		return Status::error("cannot open " + path);
	std::stringstream ss;
	ss << f.rdbuf();
	Status st = load_preset_yaml(ss.str(), out, warnings);
	if (!st)
		return Status::error(path + ": " + st.message);
	return st;
}

std::string save_preset_yaml(const Preset &p) {
	YAML::Emitter e;
	e << YAML::BeginMap;
	e << YAML::Key << "lfx_preset" << YAML::Value << 1;
	e << YAML::Key << "style" << YAML::Value << p.style;
	e << YAML::Key << "style_name" << YAML::Value << p.style_name;
	e << YAML::Key << "font" << YAML::Value << p.font;
	e << YAML::Key << "size" << YAML::Value << p.size;
	e << YAML::Key << "hinting" << YAML::Value << hinting_name(p.hinting);
	e << YAML::Key << "kerning" << YAML::Value << p.kerning;
	e << YAML::Key << "mode" << YAML::Value << (p.mode == LabelMode::Batch ? "batch" : "single");
	e << YAML::Key << "text" << YAML::Value;
	if (p.text.find('\n') != std::string::npos)
		e << YAML::Literal;
	e << p.text;
	if (!p.text_file.empty())
		e << YAML::Key << "text_file" << YAML::Value << p.text_file;
	e << YAML::Key << "layout" << YAML::Value << YAML::Flow << YAML::BeginMap;
	e << YAML::Key << "align" << YAML::Value << align_name(p.align);
	e << YAML::Key << "line_spacing" << YAML::Value << p.line_spacing;
	e << YAML::Key << "tracking" << YAML::Value << p.tracking;
	e << YAML::EndMap;
	const RenderSettings &r = p.render;
	if (!r.empty()) {
		e << YAML::Key << "render" << YAML::Value << YAML::Flow << YAML::BeginMap;
		if (r.quantize)
			e << YAML::Key << "quantize" << YAML::Value << quantize_name(*r.quantize);
		if (r.gradient_scope)
			e << YAML::Key << "gradient_scope" << YAML::Value << (*r.gradient_scope == GradientScope::Label ? "label" : "glyph");
		if (r.effect_scale)
			e << YAML::Key << "effect_scale" << YAML::Value << effect_scale_name(*r.effect_scale);
		if (r.margin) {
			e << YAML::Key << "margin" << YAML::Value;
			if (*r.margin < 0)
				e << "auto";
			else
				e << *r.margin;
		}
		if (r.crop)
			e << YAML::Key << "crop" << YAML::Value << *r.crop;
		if (r.background)
			e << YAML::Key << "background" << YAML::Value << color_name(*r.background);
		e << YAML::EndMap;
	}
	const OutputSettings &o = p.output;
	e << YAML::Key << "output" << YAML::Value << YAML::BeginMap;
	if (!o.dir.empty())
		e << YAML::Key << "dir" << YAML::Value << o.dir;
	if (o.prefix)
		e << YAML::Key << "prefix" << YAML::Value << YAML::DoubleQuoted << *o.prefix;
	e << YAML::Key << "number" << YAML::Value << YAML::Flow << YAML::BeginMap;
	if (o.number)
		e << YAML::Key << "enabled" << YAML::Value << *o.number;
	e << YAML::Key << "start" << YAML::Value << o.start;
	e << YAML::Key << "step" << YAML::Value << o.step;
	e << YAML::Key << "digits" << YAML::Value << o.digits;
	e << YAML::EndMap;
	if (o.text_part)
		e << YAML::Key << "text_part" << YAML::Value << text_part_name(*o.text_part);
	e << YAML::Key << "separator" << YAML::Value << YAML::DoubleQuoted << o.separator;
	if (!o.pattern.empty())
		e << YAML::Key << "pattern" << YAML::Value << YAML::DoubleQuoted << o.pattern;
	e << YAML::Key << "json" << YAML::Value << o.json;
	e << YAML::EndMap;
	e << YAML::EndMap;
	return std::string("# lfx label preset (lfx_preset/1). Unset render keys fall back to the project settings.\n") + e.c_str() + "\n";
}

} // namespace lfx
