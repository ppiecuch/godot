// The whole label pipeline (was lfx-render's main()).
#include <cmath>
#include <cstdio>
#include <sstream>

#include "lfx/label.h"

namespace lfx {

namespace {

// Pixels with visible alpha, or empty.
Rect visible_rect(const ImageRGBA &img) {
	Rect vis;
	for (int y = 0; y < img.h; ++y)
		for (int x = 0; x < img.w; ++x)
			if (img.at(x, y).a >= 0.5f / 255.0f)
				vis = vis.united(Rect{ x, y, x + 1, y + 1 });
	return vis;
}

// `r` of `img`; pixels outside the image get `fill`.
ImageRGBA extract(const ImageRGBA &img, const Rect &r, const Pixel &fill) {
	ImageRGBA out(r.width(), r.height(), fill);
	for (int y = 0; y < r.height(); ++y)
		for (int x = 0; x < r.width(); ++x) {
			const int sx = r.x0 + x, sy = r.y0 + y;
			if (sx >= 0 && sy >= 0 && sx < img.w && sy < img.h)
				out.at(x, y) = img.at(sx, sy);
		}
	return out;
}

// A JSON number: integers stay integers, others get at most 2 decimals.
std::string num(double v) {
	char b[32];
	if (std::fabs(v - std::round(v)) < 1e-6)
		snprintf(b, sizeof b, "%.0f", std::round(v));
	else {
		snprintf(b, sizeof b, "%.2f", v);
		std::string t = b;
		while (!t.empty() && t.back() == '0')
			t.pop_back();
		if (!t.empty() && t.back() == '.')
			t.pop_back();
		return t == "-0" ? "0" : t;
	}
	return std::string(b) == "-0" ? "0" : std::string(b);
}

std::string json_escape(const std::string &s) {
	std::string o;
	for (char c : s) {
		if (c == '"' || c == '\\')
			o += '\\', o += c;
		else if ((unsigned char)c < 0x20) {
			char b[8];
			snprintf(b, sizeof b, "\\u%04x", c);
			o += b;
		} else
			o += c;
	}
	return o;
}

} // namespace

Status render_label(const FontSource &font, const Style *style, float style_font_size, const std::u32string &text,
		const LabelOptions &opt, LabelResult &out) {
	out = LabelResult();
	Style used; // the style actually applied (scaled copy, or the bare-glyph style)
	int canvas_margin = 0;
	float effect_scale = opt.effects_auto ? ((style_font_size > 0 && font.size() > 0) ? font.size() / style_font_size : 1.0f) : opt.effect_scale;
	if (!(effect_scale > 0.0f) || !std::isfinite(effect_scale))
		effect_scale = 1.0f;
	if (style) {
		Style scaled = *style;
		scale_effects(scaled, effect_scale);
		canvas_margin = scaled.margin();
		if (!opt.plain)
			used = scaled;
		if (!opt.plain && !opt.effects_auto && effect_scale == 1.0f && style_font_size > 0 && font.size() > 0 &&
				std::fabs(style_font_size - font.size()) > 0.5f)
			out.warnings.push_back("style was made for a " + std::to_string(int(style_font_size)) + " px font, this font is " +
					std::to_string(int(font.size())) + " px; effect sizes are not scaled");
	}
	if (!style || opt.plain) {
		used = Style();
		used.fill_opacity = 1;
	}
	const float k = (opt.output_scale > 0.0f && std::isfinite(opt.output_scale)) ? opt.output_scale : 1.0f;

	GlyphRun run;
	Status st = layout(font, text, opt.layout, run);
	if (!st)
		return st;
	for (const std::string &w : run.warnings)
		out.warnings.push_back(w);

	Raster raster;
	st = rasterize(font, run, (opt.margin >= 0 ? opt.margin : 0) + canvas_margin, raster);
	if (!st)
		return st;

	ImageRGBA img;
	RenderReport rep;
	st = render(used, raster, opt.render, img, &rep);
	if (!st)
		return st;
	for (const std::string &w : rep.warnings)
		out.warnings.push_back(w);

	// Label space: the pen starts at x 0 on the first line's top. Image coordinates of a label-space
	// point: x * k + ox, (y - base) * k + oy, where (ox, oy) is the first baseline's pen position.
	const Pixel pad = opt.render.background;
	Rect keep{ 0, 0, img.w, img.h };
	if (opt.crop) {
		keep = visible_rect(img);
		if (keep.empty())
			keep = Rect{ 0, 0, 1, 1 };
		if (opt.margin > 0 && k == 1.0f)
			keep = keep.inflated(opt.margin);
	}
	ImageRGBA outimg = extract(img, keep, pad);
	int ox = -(raster.canvas.x0 + keep.x0), oy = run.base - (raster.canvas.y0 + keep.y0);
	if (k != 1.0f) {
		int nx, ny;
		outimg = resample(outimg, k, float(ox), float(oy), nx, ny, pad);
		ox = nx;
		oy = ny;
		if (opt.crop) {
			Rect vis = visible_rect(outimg);
			if (vis.empty())
				vis = Rect{ 0, 0, 1, 1 };
			if (opt.margin > 0)
				vis = vis.inflated(opt.margin);
			outimg = extract(outimg, vis, pad);
			ox -= vis.x0;
			oy -= vis.y0;
		}
	}
	out.image = std::move(outimg);
	out.origin_x = ox;
	out.origin_y = oy;
	out.line_height = run.line_height * double(k);
	out.base = run.base * double(k);
	out.lines = run.lines;
	out.scale = k;
	out.effect_scale = effect_scale;
	out.gradient_scope = (opt.render.use_style_hint && used.has_render_hint) ? used.gradient_scope_hint : opt.render.gradient_scope;
	auto X = [&](double lx) { return lx * k + ox; };
	auto Y = [&](double ly) { return (ly - run.base) * k + oy; };
	for (const PlacedGlyph &g : run.glyphs) {
		LabelGlyph lg;
		lg.id = g.codepoint;
		lg.line = g.line;
		lg.x = X(g.x);
		lg.y = Y(g.y);
		const Rect ink = g.ink();
		if (!ink.empty()) {
			lg.has_ink = true;
			lg.ink_x = X(ink.x0);
			lg.ink_y = Y(ink.y0);
			lg.ink_w = ink.width() * double(k);
			lg.ink_h = ink.height() * double(k);
		}
		out.glyphs.push_back(lg);
	}
	return Status::success();
}

std::string placement_json(const LabelResult &r, const std::string &image_path, const std::vector<std::pair<std::string, std::string>> &options) {
	std::ostringstream j;
	j << "{\n  \"image\": \"" << json_escape(image_path) << "\",\n";
	j << "  \"width\": " << r.image.w << ", \"height\": " << r.image.h << ",\n";
	j << "  \"origin\": {\"x\": " << r.origin_x << ", \"y\": " << r.origin_y << "},\n";
	j << "  \"line_height\": " << num(r.line_height) << ", \"base\": " << num(r.base) << ", \"lines\": " << r.lines << ",\n";
	j << "  \"scale\": " << num(r.scale) << ", \"effect_scale\": " << num(r.effect_scale) << ",\n";
	j << "  \"gradient_scope\": \"" << (r.gradient_scope == GradientScope::Label ? "label" : "glyph") << "\",\n";
	if (!options.empty()) {
		j << "  \"options\": {";
		for (size_t i = 0; i < options.size(); ++i)
			j << (i ? ", " : "") << "\"" << json_escape(options[i].first) << "\": \"" << json_escape(options[i].second) << "\"";
		j << "},\n";
	}
	j << "  \"glyphs\": [";
	for (size_t i = 0; i < r.glyphs.size(); ++i) {
		const LabelGlyph &g = r.glyphs[i];
		j << (i ? ",\n" : "\n") << "    {\"id\": " << g.id << ", \"line\": " << g.line << ", \"x\": " << num(g.x) << ", \"y\": " << num(g.y);
		if (g.has_ink)
			j << ", \"ink\": [" << num(g.ink_x) << ", " << num(g.ink_y) << ", " << num(g.ink_w) << ", " << num(g.ink_h) << "]";
		j << "}";
	}
	j << "\n  ],\n  \"warnings\": [";
	for (size_t i = 0; i < r.warnings.size(); ++i)
		j << (i ? ", " : "") << "\"" << json_escape(r.warnings[i]) << "\"";
	j << "]\n}\n";
	return j.str();
}

} // namespace lfx
