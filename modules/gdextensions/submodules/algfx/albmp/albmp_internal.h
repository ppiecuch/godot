/**************************************************************************/
/*  albmp_internal.h                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#ifndef ALBMP_INTERNAL_H
#define ALBMP_INTERNAL_H

// Private to the algfx/albmp .cpp files; include it last, after every Godot
// header. al_gfx.h keeps Godot's MIN / MAX / CLAMP in C++; the library is
// linked with prefixed symbols (AL_PREFIX_SYMBOLS), and AL_PREFIX_UNDEF frees
// the plain names (line, rect, clear ...) for the classes' members, so the
// library is called as algfx_*. BITMAP::line is renamed too: reach rows with
// algfx_bmp_read_line / algfx_bmp_write_line.

#include "albmp_bitmap_gfx.h"

#include "al_gfx/al_gfx.h"
#define AL_PREFIX_UNDEF
#include "al_gfx/al_prefix.h"

namespace albmp {

// Godot Color -> pixel value for b (alpha: 32-bit keep_alpha bitmaps).
int color_to_pixel(BITMAP *b, const Color &c, bool alpha);
Color pixel_to_color(BITMAP *b, int c, bool alpha);

// Rows [y0, y1) of b as RGBA8 into dst (pitch b->w * 4). alpha false: 255.
void export_rgba8(BITMAP *b, uint8_t *dst, int y0, int y1, bool alpha);

// One TGA in memory (NULL on bad data). has_alpha: the file stores alpha.
BITMAP *load_tga_memory(const uint8_t *data, int size, bool *has_alpha);

Ref<GdAlBitmapGfx> wrap(BITMAP *b, bool keep_alpha);

// Bezigon arguments: nodes as x, y ints; curviness a number (every node) or a
// PoolRealArray (one per node). false (with an error printed) on bad input.
bool bezigon_args(const PoolVector2Array &nodes, const Variant &curviness, Vector<int> &pts, Vector<float> &curv);

} // namespace albmp

// Applies a bitmap's drawing state (colour depth, mode, pattern, blender,
// z-buffer) to the library for one call and restores the caller's state.
class GdAlDrawScope {
	AL_GFX_STATE saved;
	ZBUFFER *saved_zbuffer;

public:
	explicit GdAlDrawScope(const GdAlBitmapGfx *p_gfx);
	~GdAlDrawScope();
};

#endif // ALBMP_INTERNAL_H
