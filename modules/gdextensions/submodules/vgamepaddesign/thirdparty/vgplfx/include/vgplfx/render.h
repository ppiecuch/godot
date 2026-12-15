// liblfx - apply a layer style to a rasterised label.
#pragma once

#include <string>
#include <vector>

#include "vgplfx/image.h"
#include "vgplfx/style.h"
#include "vgplfx/text.h"

namespace vgplfx {

struct RenderOptions {
	GradientScope gradient_scope = GradientScope::Glyph;
	bool use_style_hint = true; // take Style::gradient_scope_hint when the style has one
	Pixel background; // backdrop (default transparent)
	// Optional: replace the content (glyph pixel) colour, keeping coverage.
	bool override_content_color = false;
	RGB content_color;
	// Noise and Dissolve hash pixel coordinates. Default: label space (the pattern stays put when
	// the canvas margin changes). true: canvas space, as photocraft does for a document that is
	// exactly the canvas (used by the oracle tests).
	bool canvas_noise_origin = false;
};

struct RenderReport {
	std::vector<std::string> warnings; // e.g. effects not implemented yet
};

// Composite `raster` with `style` over the background. `out` covers raster.canvas.
Status render(const Style &style, const Raster &raster, const RenderOptions &opt, ImageRGBA &out, RenderReport *report = nullptr);

} // namespace vgplfx
