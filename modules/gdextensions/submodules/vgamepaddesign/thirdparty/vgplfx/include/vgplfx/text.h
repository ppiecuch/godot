// liblfx - text layout and rasterisation over a bitmap font.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "vgplfx/image.h"

namespace vgplfx {

// One glyph of a bitmap font.
struct GlyphInfo {
	uint32_t id = 0;
	int page = 0;
	// Source rectangle in the atlas page (BMFont x, y, width, height; may include padding).
	int x = 0, y = 0, width = 0, height = 0;
	// Ink rectangle in the atlas page (custom data_* attributes; = source rect if absent).
	int ink_x = 0, ink_y = 0, ink_w = 0, ink_h = 0;
	int xoffset = 0, yoffset = 0, xadvance = 0;
};

// Where glyph shapes come from. The CLI implements it over a BMFont .fnt + atlas PNGs; a Godot
// module can implement it over BitmapFont.
class FontSource {
public:
	virtual ~FontSource() = default;
	virtual const GlyphInfo *glyph(uint32_t codepoint) const = 0;
	virtual int kerning(uint32_t first, uint32_t second) const = 0;
	virtual int line_height() const = 0;
	virtual int base() const = 0; // baseline offset from the line top
	virtual float size() const = 0; // nominal font size in px (0 = unknown)
	// Atlas page as straight RGBA (coverage in alpha).
	virtual const ImageRGBA *page(int index) const = 0;
};

enum class Align { Left,
	Center,
	Right };

// Glyph outline hinting for vector fonts (TtfFont).
enum class Hinting { None,
	Light,
	Normal };

struct LayoutOptions {
	Align align = Align::Left;
	int line_spacing = 0; // extra px between lines
	int tracking = 0; // extra px between glyphs
	bool kerning = true;
	uint32_t fallback = '?'; // used for missing glyphs (0 = skip them)
};

struct PlacedGlyph {
	uint32_t codepoint = 0;
	const GlyphInfo *glyph = nullptr;
	int x = 0, y = 0; // top-left of the glyph's source rect in label space
	int line = 0;
	Rect ink() const; // ink rect in label space
};

struct GlyphRun {
	std::vector<PlacedGlyph> glyphs;
	int lines = 0;
	int line_height = 0, base = 0;
	int origin_x = 0, origin_y = 0; // first line's pen start on the baseline (label space)
	std::vector<std::string> warnings;
	Rect bounds() const; // union of source rects
	Rect ink_bounds() const; // union of ink rects
};

Status layout(const FontSource &font, const std::u32string &text, const LayoutOptions &opt, GlyphRun &out);

// Which glyph a pixel belongs to (for per-glyph gradients). -1 = none.
struct OwnerMap {
	int w = 0, h = 0;
	std::vector<int> owner;
	std::vector<Rect> ink; // per glyph index, in canvas space
};

// The rasterised label: coverage (alpha), content colour, owner map, all over one canvas.
struct Raster {
	Rect canvas; // canvas rect in label space
	ImageF coverage; // shape alpha
	ImageRGBA content; // the glyph pixels (atlas colour, coverage in alpha)
	OwnerMap owners;
};

// margin: transparent border around the text (px, >= the style's reach).
Status rasterize(const FontSource &font, const GlyphRun &run, int margin, Raster &out);

std::u32string utf8_to_u32(const std::string &s);

} // namespace vgplfx
