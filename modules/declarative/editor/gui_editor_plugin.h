/**************************************************************************/
/*  gui_editor_plugin.h                                                   */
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

#ifndef GUI_EDITOR_PLUGIN_H
#define GUI_EDITOR_PLUGIN_H

#include "editor/editor_plugin.h"

class EditorFileDialog;
class GUIPreviewDock;
class LineEdit;

// Makes .gui files first-class in the editor: they open as text in the Script
// editor (double-click in the FileSystem dock), get syntax highlighting and
// live error checking, reimport on save, and can be created from
// Project > Tools > New GUI Component... The GUI Preview dock renders the
// active .gui live.
class GUIEditorPlugin : public EditorPlugin {
	GDCLASS(GUIEditorPlugin, EditorPlugin);

	EditorNode *editor;
	EditorFileDialog *new_component_dialog;
	LineEdit *new_component_base;
	GUIPreviewDock *preview_dock;

	void _new_component_pressed(const Variant &p_ud);
	void _new_component_file_selected(const String &p_path);
	void _filesystem_changed();

protected:
	static void _bind_methods();

public:
	// Text-file validator registered with the Script editor for *.gui.
	static bool validate_source(const String &p_text, const String &p_path, int &r_line, int &r_column, String &r_message);

	// Source text for a new component file; the name is derived from the file name.
	static String make_template(const String &p_path, const String &p_base_class);

	virtual String get_name() const { return "GUI"; }

	GUIEditorPlugin(EditorNode *p_node);
	~GUIEditorPlugin();
};

#endif // GUI_EDITOR_PLUGIN_H
