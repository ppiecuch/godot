// liblfx - TrueType / OpenType font source over FreeType (built with LFX_WITH_FREETYPE).
// Glyphs are rasterised on first use into their own small coverage images; they are never output.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "lfx/text.h"

namespace lfx {

class TtfFont : public FontSource {
public:
	TtfFont();
	~TtfFont() override;
	TtfFont(const TtfFont &) = delete;
	TtfFont &operator=(const TtfFont &) = delete;

	// `bytes` is kept for the face's lifetime. size_px: the pixel size (FT_Set_Pixel_Sizes).
	Status load_memory(std::vector<uint8_t> bytes, float size_px, Hinting hinting = Hinting::Light, int face_index = 0);
	Status load_file(const std::string &path, float size_px, Hinting hinting = Hinting::Light, int face_index = 0);

	std::string family() const;
	std::string style_name() const;
	bool has_kerning() const;

	// FontSource. Not thread-safe: glyphs are rasterised lazily (one font per render thread).
	const GlyphInfo *glyph(uint32_t codepoint) const override;
	int kerning(uint32_t first, uint32_t second) const override;
	int line_height() const override;
	int base() const override;
	float size() const override;
	const ImageRGBA *page(int index) const override;

private:
	struct Impl;
	std::unique_ptr<Impl> d;
};

} // namespace lfx
