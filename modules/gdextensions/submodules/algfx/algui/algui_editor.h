/**************************************************************************/
/*  algui_editor.h                                                        */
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

#ifndef ALGUI_EDITOR_H
#define ALGUI_EDITOR_H

#ifdef TOOLS_ENABLED

#include "core/io/resource_importer.h"
#include "editor/editor_plugin.h"

// .rc -> AlGuiScript (.res). The import fails on a script error, so the
// message ("file:line: message") shows in the editor.
class ResourceImporterAlGuiScript : public ResourceImporter {
	GDCLASS(ResourceImporterAlGuiScript, ResourceImporter);

public:
	virtual String get_importer_name() const;
	virtual String get_visible_name() const;
	virtual void get_recognized_extensions(List<String> *p_extensions) const;
	virtual String get_save_extension() const;
	virtual String get_resource_type() const;
	virtual int get_preset_count() const;
	virtual String get_preset_name(int p_idx) const;
	virtual void get_import_options(List<ImportOption> *r_options, int p_preset = 0) const;
	virtual bool get_option_visibility(const String &p_option, const Map<StringName, Variant> &p_options) const;
	virtual Error import(const String &p_source_file, const String &p_save_path, const Map<StringName, Variant> &p_options,
			List<String> *r_platform_variants, List<String> *r_gen_files = nullptr, Variant *r_metadata = nullptr);
};

// .rc files open as text in the Script editor, with live errors; saving
// reimports them (ScriptEditor text sources).
class AlGuiEditorPlugin : public EditorPlugin {
	GDCLASS(AlGuiEditorPlugin, EditorPlugin);

public:
	virtual String get_name() const { return "AlGui"; }
	static bool validate_source(const String &p_text, const String &p_path, int &r_line, int &r_column, String &r_message);

	AlGuiEditorPlugin(EditorNode *p_node);
};

#endif // TOOLS_ENABLED

#endif // ALGUI_EDITOR_H
