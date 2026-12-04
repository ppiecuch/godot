/**************************************************************************/
/*  gui_editor_plugin.cpp                                                 */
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

#include "gui_editor_plugin.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/os/file_access.h"
#include "editor/editor_file_dialog.h"
#include "editor/editor_file_system.h"
#include "editor/editor_node.h"
#include "editor/plugins/script_editor_plugin.h"
#include "modules/declarative/editor/gui_preview_dock.h"
#include "modules/declarative/editor/gui_syntax_highlighter.h"
#include "modules/declarative/gui_compiler.h"
#include "modules/declarative/gui_registry.h"
#include "scene/gui/box_container.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"

bool GUIEditorPlugin::validate_source(const String &p_text, const String &p_path, int &r_line, int &r_column, String &r_message) {
	GUIDocument doc;
	GUIError error;
	bool valid = GUICompiler::compile(p_text, p_path, doc, error) == OK;
	if (!valid) {
		r_line = error.line;
		r_column = error.column;
		r_message = error.message;
	}
	if (GUIPreviewDock::get_singleton()) {
		String shown = valid || error.line <= 0 ? error.message : "error(" + itos(error.line) + "," + itos(error.column) + "): " + error.message;
		GUIPreviewDock::get_singleton()->source_validated(p_text, p_path, valid, shown);
	}
	return valid;
}

String GUIEditorPlugin::make_template(const String &p_path, const String &p_base_class) {
	String name = p_path.get_file().get_basename().capitalize().replace(" ", "");
	if (name.empty() || !(name[0] == '_' || (name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= 'a' && name[0] <= 'z'))) {
		name = "Component" + name;
	}
	String base = p_base_class.strip_edges();
	if (base.empty()) {
		base = "Control";
	}
	return "// " + name + ": one .gui file is one component. Saving reimports it as a scene.\n"
						  "component " +
			name + " inherits " + base + " {\n"
										 "    Label #title { text: \"" +
			name + "\" }\n"
				   "}\n";
}

void GUIEditorPlugin::_new_component_pressed(const Variant &p_ud) {
	new_component_dialog->popup_centered_ratio();
}

void GUIEditorPlugin::_new_component_file_selected(const String &p_path) {
	String base = new_component_base->get_text().strip_edges();
	if (base.empty()) {
		base = "Control";
	}
	if (!ClassDB::class_exists(base) || !ClassDB::is_parent_class(base, "Node")) {
		EditorNode::get_singleton()->show_warning(vformat(TTR("'%s' is not a Node class."), base));
		return;
	}

	Error err;
	FileAccessRef f = FileAccess::open(p_path, FileAccess::WRITE, &err);
	if (!f) {
		EditorNode::get_singleton()->show_warning(vformat(TTR("Cannot create '%s'."), p_path));
		return;
	}
	f->store_string(make_template(p_path, base));
	f->close();

	// Pick up the new file (this creates its .import, so later saves reimport it).
	EditorFileSystem::get_singleton()->scan_changes();
	ScriptEditor::get_singleton()->open_text_file(p_path);
}

void GUIEditorPlugin::_filesystem_changed() {
	// Components may have been added, renamed or reimported.
	if (GUIRegistry::get_singleton()) {
		GUIRegistry::get_singleton()->refresh();
	}
}

void GUIEditorPlugin::_bind_methods() {
	ClassDB::bind_method("_filesystem_changed", &GUIEditorPlugin::_filesystem_changed);
	ClassDB::bind_method("_new_component_pressed", &GUIEditorPlugin::_new_component_pressed);
	ClassDB::bind_method("_new_component_file_selected", &GUIEditorPlugin::_new_component_file_selected);
}

GUIEditorPlugin::GUIEditorPlugin(EditorNode *p_node) {
	editor = p_node;

	// The Script editor outlives every editor plugin's use of it, so nothing is unregistered.
	ScriptEditor *script_editor = ScriptEditor::get_singleton();
	script_editor->register_text_source_extension("gui");
	script_editor->register_text_file_validator("gui", &GUIEditorPlugin::validate_source);
	ScriptEditor::register_create_syntax_highlighter_function(GUISyntaxHighlighter::create);

	new_component_dialog = memnew(EditorFileDialog);
	new_component_dialog->set_mode(EditorFileDialog::MODE_SAVE_FILE);
	new_component_dialog->set_access(EditorFileDialog::ACCESS_RESOURCES);
	new_component_dialog->set_title(TTR("New GUI Component"));
	new_component_dialog->add_filter("*.gui ; " + TTR("GUI Component"));
	HBoxContainer *base_hb = memnew(HBoxContainer);
	Label *base_label = memnew(Label);
	base_label->set_text(TTR("Inherits:"));
	base_hb->add_child(base_label);
	new_component_base = memnew(LineEdit);
	new_component_base->set_text("VBoxContainer");
	new_component_base->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	base_hb->add_child(new_component_base);
	new_component_dialog->get_vbox()->add_child(base_hb);
	new_component_dialog->connect("file_selected", this, "_new_component_file_selected");
	EditorNode::get_singleton()->get_gui_base()->add_child(new_component_dialog);

	add_tool_menu_item(TTR("New GUI Component..."), this, "_new_component_pressed");

	EditorFileSystem::get_singleton()->connect("filesystem_changed", this, "_filesystem_changed");

	preview_dock = memnew(GUIPreviewDock);
	add_control_to_dock(DOCK_SLOT_RIGHT_BL, preview_dock);
}

GUIEditorPlugin::~GUIEditorPlugin() {
	remove_control_from_docks(preview_dock);
	memdelete(preview_dock);
}

// --- Doctests ---
#ifdef DOCTEST

TEST_SUITE("declarative") {
	TEST_CASE("[GUIEditorPlugin] validate_source reports line, column and message") {
		int line = -1;
		int column = -1;
		String message;
		CHECK(GUIEditorPlugin::validate_source("component A inherits Control {\n  Label { text: \"x\" }\n}\n", "res://a.gui", line, column, message));

		CHECK_FALSE(GUIEditorPlugin::validate_source("component A inherits Control {\n  Label { txet: \"x\" }\n}\n", "res://a.gui", line, column, message));
		CHECK(line == 2);
		CHECK(column > 0);
		CHECK(message.find("txet") != -1);
		CHECK(message.find("res://") == -1); // the error bar shows line/column itself

		CHECK_FALSE(GUIEditorPlugin::validate_source("", "res://a.gui", line, column, message));
		CHECK(message.find("No component") != -1);
	}

	TEST_CASE("[GUIEditorPlugin] template compiles and is named after the file") {
		String text = GUIEditorPlugin::make_template("res://ui/confirm_content.gui", "VBoxContainer");
		CHECK(text.find("component ConfirmContent inherits VBoxContainer {") != -1);
		int line, column;
		String message;
		CHECK(GUIEditorPlugin::validate_source(text, "res://ui/confirm_content.gui", line, column, message));

		// Names must start with a letter; the base class defaults to Control.
		text = GUIEditorPlugin::make_template("res://2fa.gui", "");
		CHECK(text.find("component Component2") != -1);
		CHECK(text.find(" inherits Control {") != -1);
		CHECK(GUIEditorPlugin::validate_source(text, "res://2fa.gui", line, column, message));
	}
}

#endif // DOCTEST
