// liblfx - loaders (BMFont .fnt, *.lfx.yaml) and PNG I/O. Not needed when embedding the core in
// an engine that has its own font/image types.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "lfx/image.h"
#include "lfx/preset.h"
#include "lfx/style.h"
#include "lfx/text.h"

namespace lfx {

// Decodes PNG bytes into straight RGBA (used for embedded patterns).
using PngDecoder = std::function<Status(const std::vector<uint8_t> &png, ImageRGBA &out)>;

// Parse a *.lfx.yaml document. `decode` may be empty (patterns are then left without pixels).
Status load_style_yaml(const std::string &yaml_text, const PngDecoder &decode, StyleSet &out);
Status load_style_yaml_file(const std::string &path, const PngDecoder &decode, StyleSet &out);

// Label presets (*.lfxpreset). Unknown keys are ignored; bad values are reported in `warnings` and left at defaults.
Status load_preset_yaml(const std::string &yaml_text, Preset &out, std::vector<std::string> *warnings = nullptr);
Status load_preset_yaml_file(const std::string &path, Preset &out, std::vector<std::string> *warnings = nullptr);
std::string save_preset_yaml(const Preset &p);

// BMFont font (XML or text .fnt) with its atlas pages.
class FntFont : public FontSource {
public:
	struct Info {
		std::string face;
		float size = 0;
		int line_height = 0, base = 0, scale_w = 0, scale_h = 0;
		std::vector<std::string> page_files;
	};

	// Parses the descriptor only (no pages).
	Status parse(const std::string &text);
	// Parses `fnt_path` and loads its pages with `load_png` (paths relative to the .fnt). A single-page
	// font whose page file is missing falls back to `<fnt name>.png` next to the .fnt (fonts renamed
	// after export), with a note in warnings().
	Status load(const std::string &fnt_path, const std::function<Status(const std::string &, ImageRGBA &)> &load_png);

	const Info &info() const { return info_; }
	const std::vector<std::string> &warnings() const { return warnings_; }
	size_t glyph_count() const { return glyphs_.size(); }

	const GlyphInfo *glyph(uint32_t cp) const override;
	int kerning(uint32_t first, uint32_t second) const override;
	int line_height() const override { return info_.line_height; }
	int base() const override { return info_.base; }
	float size() const override { return info_.size; }
	const ImageRGBA *page(int index) const override;

private:
	Info info_;
	std::map<uint32_t, GlyphInfo> glyphs_;
	std::map<std::pair<uint32_t, uint32_t>, int> kerning_;
	std::vector<ImageRGBA> pages_;
	std::vector<std::string> warnings_;
};

// PNG I/O (stb_image / stb_image_write).
Status load_png(const std::string &path, ImageRGBA &out);
Status decode_png(const std::vector<uint8_t> &bytes, ImageRGBA &out);
Status save_png(const std::string &path, const ImageRGBA &img, Quantize q = Quantize::Round);

} // namespace lfx
