/**************************************************************************/
/*  gui_loader.h                                                          */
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

#ifndef GUI_LOADER_H
#define GUI_LOADER_H

#include "core/io/resource_loader.h"
#include "core/reference.h"
#include "core/script_language.h"
#include "gui_document.h"
#include "scene/resources/packed_scene.h"

class Node;

// Low-level, script-facing API: compiles .gui source to .tscn text, a
// PackedScene, or a live node tree. Most users go through the importer
// (load() returns a PackedScene) or the GUI singleton instead.
class GUILoader : public Reference {
	GDCLASS(GUILoader, Reference);

	String last_error;

	Ref<PackedScene> _build_scene(const String &p_source, const String &p_path);

protected:
	static void _bind_methods();

public:
	// Compile .gui source text to .tscn text. Returns "" on error.
	String compile_to_scene(const String &p_source, const String &p_path = "");

	// Compile .gui source text to a PackedScene, or null on error.
	Ref<PackedScene> compile_to_packed_scene(const String &p_source, const String &p_path = "");

	// Load a .gui file and return a live node tree (owned by the caller), or null on error.
	Node *load_file(const String &p_path);

	// Load .gui source text and return a live node tree (owned by the caller), or null on error.
	// p_path is used for error messages and to resolve relative paths.
	Node *load_source(const String &p_source, const String &p_path = "");

	String get_last_error() const { return last_error; }
};

// Loads .gui files that were not imported (user://, mods, or before the editor
// imported them) by compiling them at load time. Imported files are handled by
// ResourceFormatImporter, which is consulted first.
class ResourceFormatLoaderGUI : public ResourceFormatLoader {
public:
	virtual RES load(const String &p_path, const String &p_original_path = "", Error *r_error = nullptr, bool p_no_subresource_cache = false);
	virtual void get_recognized_extensions(List<String> *p_extensions) const;
	virtual bool handles_type(const String &p_type) const;
	virtual String get_resource_type(const String &p_path) const;
};

#endif // GUI_LOADER_H
