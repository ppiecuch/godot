// Presets: option resolution, batch jobs, output file names.
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

#include "lfx/preset.h"

namespace lfx {

RenderSettings merge(const RenderSettings &high, const RenderSettings &low) {
	RenderSettings r = low;
	if (high.quantize)
		r.quantize = high.quantize;
	if (high.gradient_scope)
		r.gradient_scope = high.gradient_scope;
	if (high.effect_scale)
		r.effect_scale = high.effect_scale;
	if (high.margin)
		r.margin = high.margin;
	if (high.crop)
		r.crop = high.crop;
	if (high.background)
		r.background = high.background;
	return r;
}

ResolvedRender resolve(const RenderSettings &s) {
	ResolvedRender r;
	if (s.quantize)
		r.quantize = *s.quantize;
	if (s.gradient_scope) {
		r.gradient_scope = *s.gradient_scope;
		r.gradient_scope_set = true;
	}
	if (s.effect_scale && *s.effect_scale >= 0.0f && std::isfinite(*s.effect_scale))
		r.effect_scale = *s.effect_scale;
	if (s.margin)
		r.margin = *s.margin < 0 ? -1 : *s.margin;
	if (s.crop)
		r.crop = *s.crop;
	if (s.background)
		r.background = *s.background;
	return r;
}

std::vector<std::pair<std::string, std::string>> describe(const ResolvedRender &r) {
	return {
		{ "quantize", quantize_name(r.quantize) },
		{ "gradient_scope", r.gradient_scope_set ? (r.gradient_scope == GradientScope::Label ? "label" : "glyph") : "style" },
		{ "effect_scale", effect_scale_name(r.effect_scale) },
		{ "margin", r.margin < 0 ? std::string("auto") : std::to_string(r.margin) },
		{ "crop", r.crop ? "true" : "false" },
		{ "background", color_name(r.background) },
	};
}

LabelOptions label_options(const Preset &p, const ResolvedRender &r) {
	LabelOptions o;
	o.layout.align = p.align;
	o.layout.line_spacing = p.line_spacing;
	o.layout.tracking = p.tracking;
	o.layout.kerning = p.kerning;
	o.render.gradient_scope = r.gradient_scope;
	o.render.use_style_hint = !r.gradient_scope_set;
	o.render.background = r.background;
	o.margin = r.margin;
	o.crop = r.crop;
	o.effects_auto = r.effect_scale == 0.0f;
	o.effect_scale = r.effect_scale > 0.0f ? r.effect_scale : 1.0f;
	return o;
}

// ---------------------------------------------------------------------------------------------
// Jobs

namespace {

std::string trim(const std::string &s) {
	size_t a = 0, b = s.size();
	while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
		++a;
	while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
		--b;
	return s.substr(a, b - a);
}

std::string lower_ascii(std::string s) {
	for (char &c : s)
		if (c >= 'A' && c <= 'Z')
			c = char(c - 'A' + 'a');
	return s;
}

// RFC 4180-ish: quoted fields with "" escapes, newlines inside quotes, , or ; separators (from the header).
std::vector<std::vector<std::string>> parse_csv(const std::string &text) {
	char sep = ',';
	{
		const size_t nl = text.find('\n');
		const std::string head = text.substr(0, nl);
		if (head.find(',') == std::string::npos && head.find(';') != std::string::npos)
			sep = ';';
	}
	std::vector<std::vector<std::string>> rows(1);
	std::string field;
	bool quoted = false, any = false;
	for (size_t i = 0; i < text.size(); ++i) {
		const char c = text[i];
		if (quoted) {
			if (c == '"') {
				if (i + 1 < text.size() && text[i + 1] == '"') {
					field += '"';
					++i;
				} else
					quoted = false;
			} else
				field += c;
			continue;
		}
		if (c == '"') {
			quoted = true;
			any = true;
		} else if (c == sep) {
			rows.back().push_back(field);
			field.clear();
			any = true;
		} else if (c == '\n') {
			if (any || !field.empty())
				rows.back().push_back(field);
			field.clear();
			any = false;
			rows.emplace_back();
		} else if (c != '\r') {
			field += c;
		}
	}
	if (any || !field.empty())
		rows.back().push_back(field);
	while (!rows.empty() && rows.back().empty())
		rows.pop_back();
	return rows;
}

} // namespace

Status make_jobs(LabelMode mode, const std::string &text, bool csv, std::vector<LabelJob> &out) {
	out.clear();
	if (csv) {
		const auto rows = parse_csv(text);
		if (rows.empty())
			return Status::error("empty CSV");
		int ti = -1, ni = -1;
		for (size_t c = 0; c < rows[0].size(); ++c) {
			const std::string h = lower_ascii(trim(rows[0][c]));
			if (h == "text")
				ti = int(c);
			else if (h == "name")
				ni = int(c);
		}
		if (ti < 0)
			return Status::error("CSV needs a 'text' column in its header row");
		for (size_t r = 1; r < rows.size(); ++r) {
			LabelJob j;
			if (size_t(ti) < rows[r].size())
				j.text = rows[r][size_t(ti)];
			if (ni >= 0 && size_t(ni) < rows[r].size())
				j.name = trim(rows[r][size_t(ni)]);
			if (trim(j.text).empty())
				continue;
			if (mode == LabelMode::Batch) {
				// One label per row; a newline inside a quoted field stays a line break of that label.
				out.push_back(j);
			} else {
				if (!out.empty())
					out[0].text += "\n" + j.text;
				else
					out.push_back(j);
			}
		}
		return Status::success();
	}
	if (mode == LabelMode::Single) {
		std::string t = text;
		while (!t.empty() && (t.back() == '\n' || t.back() == '\r'))
			t.pop_back();
		out.push_back(LabelJob{ t, "" });
		return Status::success();
	}
	size_t a = 0;
	while (a <= text.size()) {
		size_t b = text.find('\n', a);
		if (b == std::string::npos)
			b = text.size();
		std::string line = text.substr(a, b - a);
		while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
			line.pop_back();
		size_t lead = 0;
		while (lead < line.size() && (line[lead] == ' ' || line[lead] == '\t'))
			++lead;
		if (lead < line.size())
			out.push_back(LabelJob{ line.substr(lead), "" });
		a = b + 1;
	}
	return Status::success();
}

// ---------------------------------------------------------------------------------------------
// Names

namespace {

// ASCII for Latin-1 Supplement and Latin Extended-A letters ("" = not a letter: becomes a separator).
const char *fold(uint32_t cp) {
	static const char *const latin1[64] = {
		"a",
		"a",
		"a",
		"a",
		"a",
		"a",
		"ae",
		"c",
		"e",
		"e",
		"e",
		"e",
		"i",
		"i",
		"i",
		"i", // C0
		"d",
		"n",
		"o",
		"o",
		"o",
		"o",
		"o",
		"",
		"o",
		"u",
		"u",
		"u",
		"u",
		"y",
		"th",
		"ss", // D0
		"a",
		"a",
		"a",
		"a",
		"a",
		"a",
		"ae",
		"c",
		"e",
		"e",
		"e",
		"e",
		"i",
		"i",
		"i",
		"i", // E0
		"d",
		"n",
		"o",
		"o",
		"o",
		"o",
		"o",
		"",
		"o",
		"u",
		"u",
		"u",
		"u",
		"y",
		"th",
		"y", // F0
	};
	struct Range {
		uint32_t a, b;
		const char *s;
	};
	static const Range ext_a[] = {
		{ 0x100, 0x105, "a" },
		{ 0x106, 0x10D, "c" },
		{ 0x10E, 0x111, "d" },
		{ 0x112, 0x11B, "e" },
		{ 0x11C, 0x123, "g" },
		{ 0x124, 0x127, "h" },
		{ 0x128, 0x131, "i" },
		{ 0x132, 0x133, "ij" },
		{ 0x134, 0x135, "j" },
		{ 0x136, 0x138, "k" },
		{ 0x139, 0x142, "l" },
		{ 0x143, 0x14B, "n" },
		{ 0x14C, 0x151, "o" },
		{ 0x152, 0x153, "oe" },
		{ 0x154, 0x159, "r" },
		{ 0x15A, 0x161, "s" },
		{ 0x162, 0x167, "t" },
		{ 0x168, 0x173, "u" },
		{ 0x174, 0x175, "w" },
		{ 0x176, 0x178, "y" },
		{ 0x179, 0x17E, "z" },
		{ 0x17F, 0x17F, "s" },
	};
	if (cp >= 0xC0 && cp <= 0xFF)
		return latin1[cp - 0xC0];
	for (const Range &r : ext_a)
		if (cp >= r.a && cp <= r.b)
			return r.s;
	return "";
}

// Keeps a name usable as a file name on every platform (case kept).
std::string sanitize(const std::string &s) {
	std::string o;
	for (char c : s) {
		const unsigned char u = (unsigned char)c;
		if (u < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
			o += '_';
		else
			o += c;
	}
	while (!o.empty() && (o.back() == '.' || o.back() == ' '))
		o.pop_back();
	return o;
}

std::string padded(long v, int digits) {
	char b[32];
	if (v < 0)
		snprintf(b, sizeof b, "-%0*ld", digits > 0 ? digits : 1, -v);
	else
		snprintf(b, sizeof b, "%0*ld", digits > 0 ? digits : 1, v);
	return b;
}

std::string size_str(float s) {
	char b[32];
	if (std::fabs(s - std::round(s)) < 1e-3f)
		snprintf(b, sizeof b, "%d", int(std::lround(s)));
	else
		snprintf(b, sizeof b, "%.1f", double(s));
	return b;
}

} // namespace

std::string slugify(const std::string &utf8, size_t max_len) {
	std::string o;
	bool pending = false;
	for (char32_t ch : utf8_to_u32(utf8)) {
		const uint32_t cp = uint32_t(ch);
		std::string piece;
		if ((cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9'))
			piece = char(cp);
		else if (cp >= 'A' && cp <= 'Z')
			piece = char(cp - 'A' + 'a');
		else if (cp == '\'' || cp == 0x2019 || cp == 0x2018)
			continue; // "don't" -> "dont"
		else
			piece = fold(cp);
		if (piece.empty()) {
			pending = !o.empty();
			continue;
		}
		if (pending)
			o += '_';
		pending = false;
		o += piece;
	}
	if (o.size() > max_len)
		o.resize(max_len);
	while (!o.empty() && o.back() == '_')
		o.pop_back();
	return o;
}

std::vector<std::string> output_names(const OutputSettings &o, LabelMode mode, const NameContext &ctx, const std::vector<LabelJob> &jobs) {
	const bool batch = mode == LabelMode::Batch;
	const bool numbered = o.number ? *o.number : batch;
	const TextPart part = o.text_part ? *o.text_part : (batch ? TextPart::Slug : TextPart::None);
	const std::string base = ctx.preset.empty() ? std::string("label") : ctx.preset;
	const std::string prefix = o.prefix ? *o.prefix : base + "_";
	std::vector<std::string> names;
	std::set<std::string> used; // lower case: file systems that ignore case see one file
	for (size_t i = 0; i < jobs.size(); ++i) {
		const long n = long(o.start) + long(i) * long(o.step);
		const std::string slug = slugify(jobs[i].text);
		std::string text = part == TextPart::Slug ? slug : part == TextPart::CsvName ? (jobs[i].name.empty() ? slug : sanitize(jobs[i].name))
																					 : "";
		std::string name;
		if (!o.pattern.empty()) {
			const std::string &p = o.pattern;
			for (size_t k = 0; k < p.size(); ++k) {
				if (p[k] != '{') {
					name += p[k];
					continue;
				}
				const size_t e = p.find('}', k);
				if (e == std::string::npos) {
					name += p.substr(k);
					break;
				}
				const std::string tok = p.substr(k + 1, e - k - 1);
				if (tok == "prefix")
					name += prefix;
				else if (tok == "n")
					name += padded(n, o.digits);
				else if (tok.compare(0, 2, "n:") == 0)
					name += padded(n, std::atoi(tok.c_str() + 2));
				else if (tok == "slug")
					name += slug;
				else if (tok == "name")
					name += jobs[i].name.empty() ? slug : sanitize(jobs[i].name);
				else if (tok == "preset")
					name += base;
				else if (tok == "style")
					name += ctx.style;
				else if (tok == "size")
					name += size_str(ctx.size);
				else
					name += p.substr(k, e - k + 1); // unknown token: kept as written
				k = e;
			}
			name = sanitize(name);
		} else {
			const std::string num = numbered ? padded(n, o.digits) : "";
			if (num.empty() && text.empty()) {
				std::string pre = prefix;
				while (!pre.empty() && (pre.back() == '_' || pre.back() == '-' || pre.back() == ' ' || pre.back() == '.'))
					pre.pop_back();
				name = pre;
			} else {
				name = prefix + num + (!num.empty() && !text.empty() ? o.separator : "") + text;
			}
			name = sanitize(name);
		}
		if (name.empty())
			name = base;
		std::string unique = name;
		for (int k = 2; used.count(lower_ascii(unique)); ++k)
			unique = name + "_" + std::to_string(k);
		used.insert(lower_ascii(unique));
		names.push_back(unique + ".png");
	}
	return names;
}

// ---------------------------------------------------------------------------------------------
// Names <-> enums

const char *quantize_name(Quantize q) { return q == Quantize::Truncate ? "truncate" : "round"; }
bool parse_quantize(const std::string &s, Quantize &out) {
	if (s == "round")
		out = Quantize::Round;
	else if (s == "truncate")
		out = Quantize::Truncate;
	else
		return false;
	return true;
}

const char *hinting_name(Hinting h) {
	switch (h) {
		case Hinting::None:
			return "none";
		case Hinting::Light:
			return "light";
		case Hinting::Normal:
			return "normal";
	}
	return "light";
}
bool parse_hinting(const std::string &s, Hinting &out) {
	if (s == "none")
		out = Hinting::None;
	else if (s == "light")
		out = Hinting::Light;
	else if (s == "normal")
		out = Hinting::Normal;
	else
		return false;
	return true;
}

const char *align_name(Align a) { return a == Align::Center ? "center" : a == Align::Right ? "right"
																						   : "left"; }
bool parse_align(const std::string &s, Align &out) {
	if (s == "left")
		out = Align::Left;
	else if (s == "center" || s == "centre")
		out = Align::Center;
	else if (s == "right")
		out = Align::Right;
	else
		return false;
	return true;
}

const char *text_part_name(TextPart t) { return t == TextPart::None ? "none" : t == TextPart::CsvName ? "csv_name"
																									  : "slug"; }
bool parse_text_part(const std::string &s, TextPart &out) {
	if (s == "slug")
		out = TextPart::Slug;
	else if (s == "none")
		out = TextPart::None;
	else if (s == "csv_name" || s == "name")
		out = TextPart::CsvName;
	else
		return false;
	return true;
}

bool parse_effect_scale(const std::string &s, float &out) {
	if (s == "auto")
		out = 0;
	else if (s == "off" || s == "none")
		out = 1;
	else {
		char *end = nullptr;
		const float v = std::strtof(s.c_str(), &end);
		if (!end || *end || !(v > 0.0f) || !std::isfinite(v))
			return false;
		out = v;
	}
	return true;
}
std::string effect_scale_name(float k) {
	if (k == 0.0f)
		return "auto";
	if (k == 1.0f)
		return "off";
	char b[32];
	snprintf(b, sizeof b, "%g", double(k));
	return b;
}

bool parse_color(const std::string &h, Pixel &out) {
	if (h == "transparent" || h.empty()) {
		out = Pixel();
		return true;
	}
	if ((h.size() != 7 && h.size() != 9) || h[0] != '#')
		return false;
	for (size_t i = 1; i < h.size(); ++i)
		if (!std::isxdigit((unsigned char)h[i]))
			return false;
	auto hex = [&](size_t i) { return float(std::strtoul(h.substr(i, 2).c_str(), nullptr, 16)) / 255.0f; };
	out = Pixel{ hex(1), hex(3), hex(5), h.size() == 9 ? hex(7) : 1.0f };
	return true;
}
std::string color_name(const Pixel &p) {
	if (p.a <= 0.0f)
		return "transparent";
	char b[16];
	auto q = [](float v) { return int(quantize_channel(v, Quantize::Round)); };
	if (p.a >= 1.0f)
		snprintf(b, sizeof b, "#%02x%02x%02x", q(p.r), q(p.g), q(p.b));
	else
		snprintf(b, sizeof b, "#%02x%02x%02x%02x", q(p.r), q(p.g), q(p.b), q(p.a));
	return b;
}

} // namespace lfx
