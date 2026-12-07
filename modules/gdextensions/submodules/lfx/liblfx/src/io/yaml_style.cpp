// *.lfx.yaml loader (schema lfx/1) on yaml-cpp. yaml-cpp reports errors with exceptions; they
// are caught here and turned into a Status, so callers (and the core) never see one.
#include <fstream>
#include <sstream>

#include "lfx/io.h"
#include "yaml-cpp/yaml.h"

namespace lfx {

namespace {

struct Ctx {
	StyleSet &set;
	const PngDecoder &decode;
	std::vector<std::string> &warnings;
	void warn(const std::string &w) { warnings.push_back(w); }
};

float f(const YAML::Node &n, const char *k, float def) {
	const YAML::Node v = n[k];
	return v && v.IsScalar() ? v.as<float>() : def;
}

bool b(const YAML::Node &n, const char *k, bool def) {
	const YAML::Node v = n[k];
	return v && v.IsScalar() ? v.as<bool>() : def;
}

std::string s(const YAML::Node &n, const char *k, const std::string &def = std::string()) {
	const YAML::Node v = n[k];
	return v && v.IsScalar() ? v.as<std::string>() : def;
}

bool parse_hex(const std::string &h, RGB &out) {
	if (h.size() < 7 || h[0] != '#')
		return false;
	auto hex = [&](size_t i) { return float(std::stoul(h.substr(i, 2), nullptr, 16)) / 255.0f; };
	out = RGB{ hex(1), hex(3), hex(5) };
	return true;
}

RGB color(Ctx &c, const YAML::Node &n, const char *k) {
	RGB rgb;
	const std::string v = s(n, k);
	if (!v.empty() && !parse_hex(v, rgb))
		c.warn("bad colour '" + v + "'");
	return rgb;
}

BlendMode mode(Ctx &c, const YAML::Node &n, const char *k = "mode") {
	BlendMode m = BlendMode::Normal;
	const std::string v = s(n, k, "normal");
	if (!blend_mode_from_name(v, m))
		c.warn("unknown blend mode '" + v + "', using normal");
	return m;
}

std::shared_ptr<const Contour> contour(Ctx &c, const YAML::Node &n) {
	if (!n || n.IsNull())
		return nullptr;
	const std::string name = n.as<std::string>();
	auto it = c.set.contours.find(name);
	if (it == c.set.contours.end()) {
		c.warn("unknown contour '" + name + "', using linear");
		return nullptr;
	}
	return it->second;
}

std::shared_ptr<const Gradient> gradient(Ctx &c, const YAML::Node &n) {
	if (!n || n.IsNull())
		return nullptr;
	const std::string name = n.as<std::string>();
	auto it = c.set.gradients.find(name);
	if (it == c.set.gradients.end()) {
		c.warn("unknown gradient '" + name + "'");
		return nullptr;
	}
	return it->second;
}

std::shared_ptr<const Pattern> pattern(Ctx &c, const YAML::Node &n) {
	if (!n || n.IsNull())
		return nullptr;
	const std::string name = n.as<std::string>();
	auto it = c.set.patterns.find(name);
	if (it == c.set.patterns.end()) {
		c.warn("unknown pattern '" + name + "'");
		return nullptr;
	}
	return it->second;
}

GradientPlacement gradient_placement(Ctx &c, const YAML::Node &n) {
	GradientPlacement g;
	g.gradient = gradient(c, n["gradient"]);
	const std::string st = s(n, "style", "linear");
	if (st == "linear")
		g.style = GradientStyle::Linear;
	else if (st == "radial")
		g.style = GradientStyle::Radial;
	else if (st == "angle")
		g.style = GradientStyle::Angle;
	else if (st == "reflected")
		g.style = GradientStyle::Reflected;
	else if (st == "diamond")
		g.style = GradientStyle::Diamond;
	else if (st == "shape_burst")
		g.style = GradientStyle::ShapeBurst;
	else
		c.warn("unknown gradient style '" + st + "'");
	g.angle = f(n, "angle", 90);
	g.scale = f(n, "scale", 1);
	g.reverse = b(n, "reverse", false);
	g.dither = b(n, "dither", false);
	g.align_with_layer = b(n, "align_with_layer", true);
	const YAML::Node o = n["offset"];
	if (o && o.IsSequence() && o.size() == 2) {
		g.offset_x = o[0].as<float>();
		g.offset_y = o[1].as<float>();
	}
	return g;
}

PatternPlacement pattern_placement(Ctx &c, const YAML::Node &n) {
	PatternPlacement p;
	p.pattern = pattern(c, n["pattern"]);
	p.scale = f(n, "scale", 1);
	p.angle = f(n, "angle", 0);
	p.link_with_layer = b(n, "link_with_layer", true);
	const YAML::Node ph = n["phase"];
	if (ph && ph.IsSequence() && ph.size() == 2) {
		p.phase_x = ph[0].as<float>();
		p.phase_y = ph[1].as<float>();
	}
	return p;
}

Shade shade(Ctx &c, const YAML::Node &n, float def_opacity) {
	Shade sh;
	if (!n || !n.IsMap())
		return sh;
	sh.mode = mode(c, n);
	sh.color = color(c, n, "color");
	sh.opacity = f(n, "opacity", def_opacity);
	return sh;
}

bool effect(Ctx &c, const YAML::Node &n, Effect &e) {
	const std::string t = s(n, "type");
	if (t == "drop_shadow")
		e.type = EffectType::DropShadow;
	else if (t == "inner_shadow")
		e.type = EffectType::InnerShadow;
	else if (t == "outer_glow")
		e.type = EffectType::OuterGlow;
	else if (t == "inner_glow")
		e.type = EffectType::InnerGlow;
	else if (t == "bevel_emboss")
		e.type = EffectType::BevelEmboss;
	else if (t == "satin")
		e.type = EffectType::Satin;
	else if (t == "color_overlay")
		e.type = EffectType::ColorOverlay;
	else if (t == "gradient_overlay")
		e.type = EffectType::GradientOverlay;
	else if (t == "pattern_overlay")
		e.type = EffectType::PatternOverlay;
	else if (t == "stroke")
		e.type = EffectType::Stroke;
	else {
		c.warn("unknown effect type '" + t + "' skipped");
		return false;
	}
	if (!b(n, "enabled", true))
		return false;
	e.mode = mode(c, n);
	e.opacity = f(n, "opacity", 1);
	e.color = color(c, n, "color");
	e.angle = f(n, "angle", e.type == EffectType::Satin ? 19.0f : 120.0f);
	e.distance = f(n, "distance", 0);
	e.size = f(n, "size", 0);
	e.spread = f(n, "spread", f(n, "choke", 0));
	e.noise = f(n, "noise", 0);
	e.anti_alias = b(n, "anti_alias", false);
	switch (e.type) {
		case EffectType::DropShadow:
		case EffectType::InnerShadow:
			e.contour = contour(c, n["contour"]);
			e.layer_knocks_out = b(n, "layer_knocks_out", true);
			break;
		case EffectType::OuterGlow:
		case EffectType::InnerGlow: {
			e.contour = contour(c, n["contour"]);
			const YAML::Node fill = n["fill"];
			if (fill && s(fill, "type") == "gradient") {
				e.fill.type = Paint::Type::Gradient;
				e.fill.gradient.gradient = gradient(c, fill["gradient"]);
			} else if (fill) {
				e.fill.color = color(c, fill, "color");
			}
			e.precise = s(n, "technique", "softer") == "precise";
			e.source_center = s(n, "source", "edge") == "center";
			e.range = f(n, "range", 0.5f);
			e.jitter = f(n, "jitter", 0);
			if (e.jitter > 0)
				c.warn("glow jitter is not implemented");
			break;
		}
		case EffectType::Satin:
			e.contour = contour(c, n["contour"]);
			e.invert = b(n, "invert", true);
			break;
		case EffectType::GradientOverlay:
			e.gradient = gradient_placement(c, n);
			break;
		case EffectType::PatternOverlay:
			e.pattern = pattern_placement(c, n);
			break;
		case EffectType::Stroke: {
			const std::string pos = s(n, "position", "outside");
			e.position = pos == "inside" ? Effect::StrokePosition::Inside : pos == "center" ? Effect::StrokePosition::Center
																							: Effect::StrokePosition::Outside;
			e.size = f(n, "size", 3);
			e.overprint = b(n, "overprint", false);
			const YAML::Node fill = n["fill"];
			const std::string ft = fill ? s(fill, "type", "color") : "color";
			if (ft == "gradient") {
				e.fill.type = Paint::Type::Gradient;
				e.fill.gradient = gradient_placement(c, fill);
			} else if (ft == "pattern") {
				e.fill.type = Paint::Type::Pattern;
				e.fill.pattern = pattern_placement(c, fill);
			} else if (fill) {
				e.fill.color = color(c, fill, "color");
			}
			break;
		}
		case EffectType::BevelEmboss: {
			const std::string st = s(n, "style", "inner_bevel");
			e.bevel_style = st == "outer_bevel" ? Effect::BevelStyle::OuterBevel
					: st == "emboss"			? Effect::BevelStyle::Emboss
					: st == "pillow_emboss"		? Effect::BevelStyle::PillowEmboss
					: st == "stroke_emboss"		? Effect::BevelStyle::StrokeEmboss
												: Effect::BevelStyle::InnerBevel;
			const std::string tq = s(n, "technique", "smooth");
			e.technique = tq == "chisel_hard" ? Effect::BevelTechnique::ChiselHard : tq == "chisel_soft" ? Effect::BevelTechnique::ChiselSoft
																										 : Effect::BevelTechnique::Smooth;
			e.depth = f(n, "depth", 1);
			e.direction_down = s(n, "direction", "up") == "down";
			e.soften = f(n, "soften", 0);
			e.altitude = f(n, "altitude", 30);
			e.contour = contour(c, n["gloss_contour"]);
			e.gloss_anti_alias = b(n, "gloss_anti_alias", false);
			e.highlight = shade(c, n["highlight"], 0.75f);
			e.shadow = shade(c, n["shadow"], 0.75f);
			const YAML::Node bc = n["contour"];
			if (bc && bc.IsMap()) {
				e.has_bevel_contour = true;
				e.bevel_contour = contour(c, bc["curve"]);
				e.bevel_contour_range = f(bc, "range", 0.5f);
				e.bevel_contour_anti_alias = b(bc, "anti_alias", false);
			}
			const YAML::Node tx = n["texture"];
			if (tx && tx.IsMap()) {
				e.has_texture = true;
				e.texture = pattern_placement(c, tx);
				e.texture_depth = f(tx, "depth", 1);
				e.texture_invert = b(tx, "invert", false);
			}
			break;
		}
		default:
			break;
	}
	return true;
}

void style(Ctx &c, const std::string &name, const YAML::Node &n, Style &st) {
	st.name = name;
	const YAML::Node bl = n["blend"];
	if (bl && bl.IsMap()) {
		st.mode = mode(c, bl);
		st.opacity = f(bl, "opacity", 1);
		st.fill_opacity = f(bl, "fill_opacity", 1);
		st.blend_interior = b(bl, "blend_interior", false);
		st.blend_clipped = b(bl, "blend_clipped", true);
		st.transparency_shapes = b(bl, "transparency_shapes", true);
		const std::string ko = s(bl, "knockout", "none");
		st.knockout = ko == "shallow" ? Knockout::Shallow : ko == "deep" ? Knockout::Deep
																		 : Knockout::None;
	}
	const YAML::Node fx = n["effects"];
	if (fx && fx.IsSequence())
		for (const YAML::Node &e : fx) {
			Effect eff;
			if (effect(c, e, eff))
				st.effects.push_back(eff);
		}
	const YAML::Node r = n["render"];
	if (r && r.IsMap() && r["gradient_scope"]) {
		st.has_render_hint = true;
		st.gradient_scope_hint = s(r, "gradient_scope") == "label" ? GradientScope::Label : GradientScope::Glyph;
	}
}

void resources(Ctx &c, const YAML::Node &res) {
	if (!res || !res.IsMap())
		return;
	const YAML::Node cs = res["contours"];
	if (cs && cs.IsMap())
		for (auto it = cs.begin(); it != cs.end(); ++it) {
			auto ct = std::make_shared<Contour>();
			ct->name = s(it->second, "name");
			const YAML::Node pts = it->second["points"];
			if (pts && pts.IsSequence())
				for (const YAML::Node &p : pts) {
					if (!p.IsSequence() || p.size() < 2)
						continue;
					Contour::Point cp;
					cp.in = p[0].as<float>() / 255.0f;
					cp.out = p[1].as<float>() / 255.0f;
					cp.corner = p.size() > 2 && p[2].as<std::string>() == "corner";
					ct->points.push_back(cp);
				}
			c.set.contours[it->first.as<std::string>()] = ct;
		}
	const YAML::Node gs = res["gradients"];
	if (gs && gs.IsMap())
		for (auto it = gs.begin(); it != gs.end(); ++it) {
			const YAML::Node g = it->second;
			auto gr = std::make_shared<Gradient>();
			const std::string key = it->first.as<std::string>();
			gr->name = s(g, "name", key);
			const std::string kind = s(g, "kind", "solid");
			const std::string m = s(g, "method", "classic");
			gr->method = m == "perceptual" ? GradientMethod::Perceptual : m == "linear" ? GradientMethod::Linear
					: m == "smooth"														? GradientMethod::Smooth
																						: GradientMethod::Classic;
			gr->smoothness = f(g, "smoothness", 1);
			if (kind == "noise") {
				gr->noise = true;
				Gradient::NoiseParams &np = gr->noise_params;
				// RndS is any 32-bit value; a negative integer keeps its bits.
				const YAML::Node sd = g["seed"];
				np.seed = sd ? uint32_t(sd.as<long long>()) : 0u;
				np.roughness = f(g, "roughness", 0.5f);
				const std::string cm = s(g, "color_model", "rgbc");
				np.model = (cm == "hsbl" || cm == "hsbc") ? Gradient::NoiseParams::Model::Hsb
						: cm == "lbcl"					  ? Gradient::NoiseParams::Model::Lab
														  : Gradient::NoiseParams::Model::Rgb;
				np.restrict_colors = g["restrict_colors"] && g["restrict_colors"].as<bool>();
				np.add_transparency = g["add_transparency"] && g["add_transparency"].as<bool>();
				const YAML::Node mn = g["minimum"], mx = g["maximum"];
				for (int k = 0; k < 4; ++k) {
					if (mn && mn.IsSequence() && size_t(k) < mn.size())
						np.min[k] = mn[size_t(k)].as<float>() / 100.0f;
					if (mx && mx.IsSequence() && size_t(k) < mx.size())
						np.max[k] = mx[size_t(k)].as<float>() / 100.0f;
				}
			}
			const YAML::Node cst = g["color_stops"];
			if (cst && cst.IsSequence())
				for (const YAML::Node &st : cst) {
					Gradient::ColorStop c0;
					c0.at = f(st, "at", 0);
					c0.mid = f(st, "mid", 0.5f);
					parse_hex(s(st, "color", "#000000"), c0.color);
					gr->color_stops.push_back(c0);
				}
			const YAML::Node ast = g["alpha_stops"];
			if (ast && ast.IsSequence())
				for (const YAML::Node &st : ast)
					gr->alpha_stops.push_back(Gradient::AlphaStop{ f(st, "at", 0), f(st, "alpha", 1), f(st, "mid", 0.5f) });
			c.set.gradients[key] = gr;
		}
	const YAML::Node ps = res["patterns"];
	if (ps && ps.IsMap())
		for (auto it = ps.begin(); it != ps.end(); ++it) {
			auto pt = std::make_shared<Pattern>();
			const std::string key = it->first.as<std::string>();
			pt->name = s(it->second, "name", key);
			pt->id = s(it->second, "id");
			const YAML::Node img = it->second["image"];
			if (img && c.decode) {
				const YAML::Binary bin = img.as<YAML::Binary>();
				std::vector<uint8_t> bytes(bin.data(), bin.data() + bin.size());
				Status st = c.decode(bytes, pt->image);
				if (!st)
					c.warn("pattern '" + key + "': " + st.message);
			} else if (!img) {
				c.warn("pattern '" + key + "' has no image");
			}
			c.set.patterns[key] = pt;
		}
}

} // namespace

Status load_style_yaml(const std::string &text, const PngDecoder &decode, StyleSet &out) {
	out = StyleSet();
	try {
		const YAML::Node root = YAML::Load(text);
		if (!root || !root.IsMap())
			return Status::error("not a YAML mapping");
		if (!root["lfx"] || root["lfx"].as<int>() != 1)
			return Status::error("not an lfx/1 document (missing 'lfx: 1')");
		Ctx c{ out, decode, out.warnings };
		const YAML::Node src = root["source"];
		if (src && src.IsMap())
			out.font_size = f(src, "font_size", 0);
		resources(c, root["resources"]);
		const YAML::Node styles = root["styles"];
		if (!styles || !styles.IsMap())
			return Status::error("no styles");
		for (auto it = styles.begin(); it != styles.end(); ++it) {
			const std::string name = it->first.as<std::string>();
			if (name == "overrides") {
				if (!it->second.IsMap())
					continue;
				for (auto ov = it->second.begin(); ov != it->second.end(); ++ov) {
					Style st;
					style(c, ov->first.as<std::string>(), ov->second, st);
					out.overrides[ov->first.as<std::string>()] = st;
				}
				continue;
			}
			Style st;
			style(c, name, it->second, st);
			out.styles[name] = st;
		}
	} catch (const std::exception &e) {
		return Status::error(std::string("YAML: ") + e.what());
	}
	return Status::success();
}

Status load_style_yaml_file(const std::string &path, const PngDecoder &decode, StyleSet &out) {
	std::ifstream f(path, std::ios::binary);
	if (!f)
		return Status::error("cannot open " + path);
	std::stringstream ss;
	ss << f.rdbuf();
	Status st = load_style_yaml(ss.str(), decode, out);
	if (!st)
		return Status::error(path + ": " + st.message);
	return st;
}

} // namespace lfx
