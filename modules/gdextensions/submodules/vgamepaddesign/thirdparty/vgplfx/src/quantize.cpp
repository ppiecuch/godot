// Float to 8-bit conversion (rounded, or truncated like Godot's Image::convert()).
#include <cmath>

#include "vgplfx/image.h"

namespace vgplfx {

unsigned char quantize_channel(float v, Quantize q) {
	if (q == Quantize::Truncate) {
		// Exactly Godot's set_pixel(): uint8_t(CLAMP(c * 255.0, 0, 255)), multiplied in double.
		const double c = double(v) * 255.0;
		return (unsigned char)(c < 0.0 ? 0.0 : c > 255.0 ? 255.0
														 : c);
	}
	const float c = std::fmin(std::fmax(v, 0.0f), 1.0f) * 255.0f; // NaN -> 0 (fmax returns the number)
	return (unsigned char)std::lround(c);
}

void to_rgba8(const ImageRGBA &img, Quantize q, std::vector<unsigned char> &out) {
	out.resize(img.px.size() * 4);
	for (size_t i = 0; i < img.px.size(); ++i) {
		const Pixel &p = img.px[i];
		out[i * 4 + 0] = quantize_channel(p.r, q);
		out[i * 4 + 1] = quantize_channel(p.g, q);
		out[i * 4 + 2] = quantize_channel(p.b, q);
		out[i * 4 + 3] = quantize_channel(p.a, q);
	}
}

} // namespace vgplfx
