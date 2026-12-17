// Text layout over a bitmap font and rasterisation of the glyph run into one coverage layer.
#include <algorithm>
#include <climits>

#include "../core/internal.h"
#include "lfx/text.h"

namespace lfx {

Rect PlacedGlyph::ink() const {
	if (!glyph || glyph->ink_w <= 0 || glyph->ink_h <= 0)
		return Rect();
	const int ix = x + (glyph->ink_x - glyph->x), iy = y + (glyph->ink_y - glyph->y);
	return Rect{ ix, iy, ix + glyph->ink_w, iy + glyph->ink_h };
}

Rect GlyphRun::bounds() const {
	Rect r;
	for (const PlacedGlyph &g : glyphs)
		if (g.glyph && g.glyph->width > 0 && g.glyph->height > 0)
			r = r.united(Rect{ g.x, g.y, g.x + g.glyph->width, g.y + g.glyph->height });
	return r;
}

Rect GlyphRun::ink_bounds() const {
	Rect r;
	for (const PlacedGlyph &g : glyphs)
		r = r.united(g.ink());
	return r;
}

std::u32string utf8_to_u32(const std::string &s) {
	std::u32string out;
	size_t i = 0;
	while (i < s.size()) {
		const unsigned char c = (unsigned char)s[i];
		uint32_t cp;
		int n;
		if (c < 0x80) {
			cp = c;
			n = 0;
		} else if ((c >> 5) == 6) {
			cp = c & 0x1f;
			n = 1;
		} else if ((c >> 4) == 14) {
			cp = c & 0x0f;
			n = 2;
		} else if ((c >> 3) == 30) {
			cp = c & 0x07;
			n = 3;
		} else {
			out.push_back(0xfffd);
			++i;
			continue;
		}
		bool ok = true;
		for (int k = 1; k <= n; ++k) {
			if (i + size_t(k) >= s.size() || (((unsigned char)s[i + size_t(k)]) >> 6) != 2) {
				ok = false;
				break;
			}
			cp = (cp << 6) | (((unsigned char)s[i + size_t(k)]) & 0x3f);
		}
		if (!ok) {
			out.push_back(0xfffd);
			++i;
			continue;
		}
		out.push_back(cp);
		i += size_t(n) + 1;
	}
	return out;
}

Status layout(const FontSource &font, const std::u32string &text, const LayoutOptions &opt, GlyphRun &out) {
	out = GlyphRun();
	out.line_height = font.line_height();
	out.base = font.base();
	out.origin_x = 0;
	out.origin_y = font.base();
	int pen = 0, line = 0;
	uint32_t prev = 0;
	const int step = font.line_height() + opt.line_spacing;
	for (char32_t ch : text) {
		const uint32_t cp = uint32_t(ch);
		if (cp == '\r')
			continue;
		if (cp == '\n') {
			++line;
			pen = 0;
			prev = 0;
			continue;
		}
		const GlyphInfo *g = font.glyph(cp);
		uint32_t used = cp;
		if (!g) {
			char buf[64];
			snprintf(buf, sizeof buf, "missing glyph U+%04X", cp);
			if (opt.fallback && (g = font.glyph(opt.fallback))) {
				used = opt.fallback;
				out.warnings.push_back(std::string(buf) + ", using fallback");
			} else {
				out.warnings.push_back(std::string(buf) + ", skipped");
				continue;
			}
		}
		if (opt.kerning && prev)
			pen += font.kerning(prev, used);
		PlacedGlyph pg;
		pg.codepoint = used;
		pg.glyph = g;
		pg.x = pen + g->xoffset;
		pg.y = line * step + g->yoffset;
		pg.line = line;
		out.glyphs.push_back(pg);
		pen += g->xadvance + opt.tracking;
		prev = used;
	}
	out.lines = text.empty() ? 0 : line + 1;
	if (opt.align != Align::Left && out.lines > 1) {
		// Align lines by their ink extents.
		std::vector<int> x0(size_t(out.lines), INT_MAX), x1(size_t(out.lines), INT_MIN);
		for (const PlacedGlyph &g : out.glyphs) {
			const Rect r = g.ink();
			if (r.empty())
				continue;
			x0[size_t(g.line)] = std::min(x0[size_t(g.line)], r.x0);
			x1[size_t(g.line)] = std::max(x1[size_t(g.line)], r.x1);
		}
		int lo = INT_MAX, hi = INT_MIN;
		for (int l = 0; l < out.lines; ++l)
			if (x0[size_t(l)] <= x1[size_t(l)]) {
				lo = std::min(lo, x0[size_t(l)]);
				hi = std::max(hi, x1[size_t(l)]);
			}
		if (lo <= hi) {
			for (PlacedGlyph &g : out.glyphs) {
				const int l = g.line;
				if (x0[size_t(l)] > x1[size_t(l)])
					continue;
				const int shift = opt.align == Align::Right ? hi - x1[size_t(l)] : ((hi + lo) - (x1[size_t(l)] + x0[size_t(l)])) / 2;
				g.x += shift;
			}
		}
	}
	return Status::success();
}

Status rasterize(const FontSource &font, const GlyphRun &run, int margin, Raster &out) {
	out = Raster();
	Rect b = run.bounds().united(run.ink_bounds());
	if (b.empty())
		b = Rect{ 0, 0, 1, 1 };
	b = b.inflated(std::max(margin, 0));
	const int W = b.width(), H = b.height();
	if (W > 16384 || H > 16384 || size_t(W) * size_t(H) > size_t(64) << 20)
		return Status::error("label too large");
	out.canvas = b;
	out.coverage = ImageF(W, H, 0.0f);
	out.content = ImageRGBA(W, H, Pixel{ 1, 1, 1, 0 });
	out.owners.w = W;
	out.owners.h = H;
	out.owners.owner.assign(size_t(W) * size_t(H), -1);
	out.owners.ink.resize(run.glyphs.size());
	for (size_t gi = 0; gi < run.glyphs.size(); ++gi) {
		const PlacedGlyph &pg = run.glyphs[gi];
		const GlyphInfo *g = pg.glyph;
		Rect ink = pg.ink();
		if (!ink.empty())
			ink = Rect{ ink.x0 - b.x0, ink.y0 - b.y0, ink.x1 - b.x0, ink.y1 - b.y0 };
		out.owners.ink[gi] = ink;
		if (!g || g->width <= 0 || g->height <= 0)
			continue;
		const ImageRGBA *page = font.page(g->page);
		if (!page)
			return Status::error("glyph page " + std::to_string(g->page) + " not loaded");
		for (int y = 0; y < g->height; ++y) {
			const int sy = g->y + y, dy = pg.y + y - b.y0;
			if (sy < 0 || sy >= page->h || dy < 0 || dy >= H)
				continue;
			for (int x = 0; x < g->width; ++x) {
				const int sx = g->x + x, dx = pg.x + x - b.x0;
				if (sx < 0 || sx >= page->w || dx < 0 || dx >= W)
					continue;
				const Pixel &p = page->at(sx, sy);
				const size_t i = size_t(dy) * W + dx;
				if (p.a > out.coverage.v[i]) {
					out.coverage.v[i] = p.a;
					out.content.px[i] = p;
					if (p.a > core::INSIDE_EPS)
						out.owners.owner[i] = int(gi);
				}
			}
		}
	}
	// Pixels outside every glyph belong to the nearest glyph pixel (outer strokes, glows).
	std::vector<uint8_t> owned(out.owners.owner.size());
	bool any = false;
	for (size_t i = 0; i < owned.size(); ++i) {
		owned[i] = out.owners.owner[i] >= 0;
		any = any || owned[i];
	}
	if (any) {
		std::vector<float> d;
		std::vector<uint32_t> near;
		core::edt_nearest(owned, W, H, d, near);
		for (size_t i = 0; i < owned.size(); ++i)
			if (!owned[i])
				out.owners.owner[i] = out.owners.owner[near[i]];
	}
	return Status::success();
}

} // namespace lfx
