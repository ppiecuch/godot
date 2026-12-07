/**************************************************************************/
/*  albmp_node.cpp                                                        */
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

// AlBitmapGfxNode: draws a bitmap as a texture, uploading only the rows that
// changed.

#include "servers/visual_server.h"

#include "albmp_internal.h"

AlBitmapGfxNode::AlBitmapGfxNode() :
		centered(true),
		dirty(true),
		auto_update(true),
		tex_flags(Texture::FLAG_FILTER),
		last_upload_y(0),
		last_upload_rows(0) {
	set_process(true);
}

void AlBitmapGfxNode::set_bitmap(Ref<GdAlBitmapGfx> p_bitmap) {
	bitmap = p_bitmap;
	texture.unref(); // recreated (full upload) on the next update
	pixels = PoolByteArray();
	dirty = true;
	update();
}

Ref<GdAlBitmapGfx> AlBitmapGfxNode::get_bitmap() const {
	return bitmap;
}

void AlBitmapGfxNode::set_centered(bool p_centered) {
	if (centered == p_centered) {
		return;
	}
	centered = p_centered;
	update();
}

bool AlBitmapGfxNode::is_centered() const {
	return centered;
}

void AlBitmapGfxNode::set_auto_update(bool p_auto) {
	auto_update = p_auto;
}

bool AlBitmapGfxNode::is_auto_update() const {
	return auto_update;
}

void AlBitmapGfxNode::set_texture_flags(int p_flags) {
	if (tex_flags == p_flags) {
		return;
	}
	tex_flags = p_flags;
	texture.unref();
	dirty = true;
}

int AlBitmapGfxNode::get_texture_flags() const {
	return tex_flags;
}

void AlBitmapGfxNode::mark_dirty() {
	dirty = true;
}

Ref<ImageTexture> AlBitmapGfxNode::get_texture() const {
	return texture;
}

int AlBitmapGfxNode::update_texture() {
	dirty = false;
	last_upload_y = 0;
	last_upload_rows = 0;
	if (bitmap.is_null() || !bitmap->is_valid()) {
		if (texture.is_valid()) {
			texture.unref();
			update();
		}
		return 0;
	}
	BITMAP *bmp = bitmap->_get_bitmap();
	const int w = bmp->w, h = bmp->h;
	const int pitch = w * 4;
	const bool alpha = bitmap->is_keep_alpha();

	if (texture.is_null() || (int)texture->get_width() != w || (int)texture->get_height() != h ||
			pixels.size() != pitch * h) {
		// full upload
		pixels.resize(pitch * h);
		{
			PoolByteArray::Write wd = pixels.write();
			albmp::export_rgba8(bmp, wd.ptr(), 0, h, alpha);
		}
		Ref<Image> img;
		img.instance();
		img->create(w, h, false, Image::FORMAT_RGBA8, pixels);
		texture.instance();
		texture->create_from_image(img, tex_flags);
		last_upload_rows = h;
		update();
		return h;
	}

	// compare row by row with what the texture holds; upload the changed band
	scratch.resize(pitch);
	int y0 = -1, y1 = -1;
	{
		PoolByteArray::Write wd = pixels.write();
		for (int y = 0; y < h; y++) {
			albmp::export_rgba8(bmp, scratch.ptrw(), y, y + 1, alpha);
			uint8_t *row = wd.ptr() + (size_t)y * pitch;
			if (memcmp(row, scratch.ptr(), pitch) != 0) {
				memcpy(row, scratch.ptr(), pitch);
				if (y0 < 0) {
					y0 = y;
				}
				y1 = y + 1;
			}
		}
	}
	if (y0 < 0) {
		return 0;
	}
	const int rows = y1 - y0;
	PoolByteArray band;
	band.resize(rows * pitch);
	memcpy(band.write().ptr(), pixels.read().ptr() + (size_t)y0 * pitch, (size_t)rows * pitch);
	Ref<Image> img;
	img.instance();
	img->create(w, rows, false, Image::FORMAT_RGBA8, band);
	VS::get_singleton()->texture_set_data_partial(texture->get_rid(), img, 0, 0, w, rows, 0, y0, 0);
	last_upload_y = y0;
	last_upload_rows = rows;
	update();
	return rows;
}

void AlBitmapGfxNode::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PROCESS: {
			if (dirty || auto_update) {
				update_texture();
			}
		} break;

		case NOTIFICATION_DRAW: {
			if (texture.is_null()) {
				return;
			}
			Point2 ofs;
			if (centered) {
				ofs = -Size2(texture->get_width(), texture->get_height()) / 2;
			}
			draw_texture(texture, ofs);
		} break;
	}
}

void AlBitmapGfxNode::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_bitmap", "bitmap"), &AlBitmapGfxNode::set_bitmap);
	ClassDB::bind_method(D_METHOD("get_bitmap"), &AlBitmapGfxNode::get_bitmap);
	ClassDB::bind_method(D_METHOD("set_centered", "centered"), &AlBitmapGfxNode::set_centered);
	ClassDB::bind_method(D_METHOD("is_centered"), &AlBitmapGfxNode::is_centered);
	ClassDB::bind_method(D_METHOD("set_auto_update", "auto_update"), &AlBitmapGfxNode::set_auto_update);
	ClassDB::bind_method(D_METHOD("is_auto_update"), &AlBitmapGfxNode::is_auto_update);
	ClassDB::bind_method(D_METHOD("set_texture_flags", "flags"), &AlBitmapGfxNode::set_texture_flags);
	ClassDB::bind_method(D_METHOD("get_texture_flags"), &AlBitmapGfxNode::get_texture_flags);
	ClassDB::bind_method(D_METHOD("mark_dirty"), &AlBitmapGfxNode::mark_dirty);
	ClassDB::bind_method(D_METHOD("update_texture"), &AlBitmapGfxNode::update_texture);
	ClassDB::bind_method(D_METHOD("get_texture"), &AlBitmapGfxNode::get_texture);

	// GdAlBitmapGfx is a Reference, not a Resource: script-only property
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "bitmap", PROPERTY_HINT_NONE, "", 0), "set_bitmap", "get_bitmap");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "centered"), "set_centered", "is_centered");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_update"), "set_auto_update", "is_auto_update");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "texture_flags", PROPERTY_HINT_FLAGS, "Mipmaps,Repeat,Filter,Anisotropic Linear,Convert to Linear,Mirrored Repeat"), "set_texture_flags", "get_texture_flags");
}
