// TrueType / OpenType glyphs through FreeType. Metrics follow Godot 3's DynamicFont: ascent and
// descent from the size metrics, kerning from FT_Get_Kerning (the `kern` table), no shaping.
#include "lfx/ttf.h"

#include <cmath>
#include <cstdio>
#include <deque>
#include <fstream>
#include <map>

#include <ft2build.h>
#include FT_FREETYPE_H

namespace lfx {

struct TtfFont::Impl {
	FT_Library lib = nullptr;
	FT_Face face = nullptr;
	std::vector<uint8_t> bytes;
	float size_px = 0;
	Hinting hinting = Hinting::Light;
	int ascent = 0, descent = 0;
	// Lazily filled caches (glyph() is const in FontSource).
	mutable std::map<uint32_t, GlyphInfo> glyphs;
	mutable std::map<uint32_t, bool> missing;
	mutable std::deque<ImageRGBA> pages; // one per glyph with pixels; deque keeps references valid

	~Impl() {
		if (face)
			FT_Done_Face(face);
		if (lib)
			FT_Done_FreeType(lib);
	}

	FT_Int32 load_flags() const {
		switch (hinting) {
			case Hinting::None:
				return FT_LOAD_NO_HINTING;
			case Hinting::Light:
				return FT_LOAD_TARGET_LIGHT;
			case Hinting::Normal:
				return FT_LOAD_TARGET_NORMAL;
		}
		return FT_LOAD_DEFAULT;
	}
	FT_Render_Mode render_mode() const { return hinting == Hinting::Light ? FT_RENDER_MODE_LIGHT : FT_RENDER_MODE_NORMAL; }
};

TtfFont::TtfFont() : d(new Impl) {}
TtfFont::~TtfFont() = default;

Status TtfFont::load_memory(std::vector<uint8_t> bytes, float size_px, Hinting hinting, int face_index) {
	d.reset(new Impl);
	if (!(size_px >= 1.0f && size_px <= 2048.0f))
		return Status::error("font size must be 1..2048 px");
	if (bytes.empty())
		return Status::error("empty font data");
	d->bytes = std::move(bytes);
	d->size_px = size_px;
	d->hinting = hinting;
	if (FT_Init_FreeType(&d->lib))
		return Status::error("cannot initialise FreeType");
	if (FT_New_Memory_Face(d->lib, d->bytes.data(), FT_Long(d->bytes.size()), face_index, &d->face))
		return Status::error("not a font FreeType can read");
	if (!FT_IS_SCALABLE(d->face))
		return Status::error("not a vector font (bitmap-only faces are not supported)");
	FT_Select_Charmap(d->face, FT_ENCODING_UNICODE);
	if (FT_Set_Pixel_Sizes(d->face, 0, FT_UInt(std::lround(size_px))))
		return Status::error("cannot set the font size");
	// 26.6 fixed point; rounded like Godot's DynamicFont (ascent/descent are floats there; the label uses whole px).
	d->ascent = int(std::lround(d->face->size->metrics.ascender / 64.0));
	d->descent = int(std::lround(-d->face->size->metrics.descender / 64.0));
	return Status::success();
}

Status TtfFont::load_file(const std::string &path, float size_px, Hinting hinting, int face_index) {
	std::ifstream f(path, std::ios::binary);
	if (!f)
		return Status::error("cannot open " + path);
	std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
	Status st = load_memory(std::move(bytes), size_px, hinting, face_index);
	if (!st)
		return Status::error(path + ": " + st.message);
	return st;
}

std::string TtfFont::family() const { return d->face && d->face->family_name ? d->face->family_name : ""; }
std::string TtfFont::style_name() const { return d->face && d->face->style_name ? d->face->style_name : ""; }
bool TtfFont::has_kerning() const { return d->face && FT_HAS_KERNING(d->face); }

const GlyphInfo *TtfFont::glyph(uint32_t cp) const {
	if (!d->face)
		return nullptr;
	auto it = d->glyphs.find(cp);
	if (it != d->glyphs.end())
		return &it->second;
	if (d->missing.count(cp))
		return nullptr;
	const FT_UInt index = FT_Get_Char_Index(d->face, cp);
	if (index == 0 || FT_Load_Glyph(d->face, index, d->load_flags()) || FT_Render_Glyph(d->face->glyph, d->render_mode())) {
		d->missing[cp] = true;
		return nullptr;
	}
	const FT_GlyphSlot slot = d->face->glyph;
	const FT_Bitmap &bm = slot->bitmap;
	GlyphInfo g;
	g.id = cp;
	g.xadvance = int(std::lround(slot->advance.x / 64.0));
	g.xoffset = slot->bitmap_left;
	g.yoffset = d->ascent - slot->bitmap_top;
	if (bm.width > 0 && bm.rows > 0 && (bm.pixel_mode == FT_PIXEL_MODE_GRAY || bm.pixel_mode == FT_PIXEL_MODE_MONO)) {
		ImageRGBA img(int(bm.width), int(bm.rows));
		for (int y = 0; y < img.h; ++y) {
			const unsigned char *row = bm.buffer + std::ptrdiff_t(y) * bm.pitch;
			for (int x = 0; x < img.w; ++x) {
				float a;
				if (bm.pixel_mode == FT_PIXEL_MODE_GRAY)
					a = row[x] / float(bm.num_grays > 1 ? bm.num_grays - 1 : 255);
				else
					a = (row[x >> 3] & (0x80 >> (x & 7))) ? 1.0f : 0.0f;
				img.at(x, y) = Pixel{ 1, 1, 1, a };
			}
		}
		g.page = int(d->pages.size());
		g.width = g.ink_w = img.w;
		g.height = g.ink_h = img.h;
		d->pages.push_back(std::move(img));
	}
	return &(d->glyphs[cp] = g);
}

int TtfFont::kerning(uint32_t first, uint32_t second) const {
	if (!d->face || !FT_HAS_KERNING(d->face))
		return 0;
	const FT_UInt a = FT_Get_Char_Index(d->face, first), b = FT_Get_Char_Index(d->face, second);
	if (!a || !b)
		return 0;
	FT_Vector k;
	if (FT_Get_Kerning(d->face, a, b, FT_KERNING_DEFAULT, &k))
		return 0;
	return int(std::lround(k.x / 64.0));
}

int TtfFont::line_height() const { return d->ascent + d->descent; }
int TtfFont::base() const { return d->ascent; }
float TtfFont::size() const { return d->size_px; }

const ImageRGBA *TtfFont::page(int index) const {
	if (index < 0 || size_t(index) >= d->pages.size())
		return nullptr;
	return &d->pages[size_t(index)];
}

} // namespace lfx
