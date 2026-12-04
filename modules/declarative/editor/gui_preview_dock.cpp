/**************************************************************************/
/*  gui_preview_dock.cpp                                                  */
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

#include "gui_preview_dock.h"

#include "editor/editor_scale.h"
#include "editor/plugins/script_editor_plugin.h"
#include "modules/declarative/gui_loader.h"
#include "scene/gui/label.h"
#include "scene/gui/popup.h"
#include "scene/gui/viewport_container.h"
#include "scene/main/timer.h"
#include "scene/main/viewport.h"

GUIPreviewDock *GUIPreviewDock::singleton = nullptr;

String GUIPreviewDock::_active_gui_path() {
	ScriptEditor *script_editor = ScriptEditor::get_singleton();
	ScriptEditorBase *se = script_editor ? script_editor->get_current_editor() : nullptr;
	if (!se) {
		return String();
	}
	RES res = se->get_edited_resource();
	if (res.is_null() || res->get_path().get_extension().to_lower() != "gui") {
		return String();
	}
	return res->get_path();
}

void GUIPreviewDock::_poll_active_file() {
	if (!is_visible_in_tree()) {
		return;
	}
	String path = _active_gui_path();
	if (path == current_path) {
		return;
	}
	current_path = path;
	_clear_preview();
	if (path.empty()) {
		status->set_text(TTR("Open a .gui file in the Script editor to preview it."));
		return;
	}
	status->set_text("");
	// Re-validate the editor's current (possibly unsaved) text, which calls source_validated().
	ScriptEditor::get_singleton()->get_current_editor()->validate();
}

void GUIPreviewDock::_clear_preview() {
	if (preview_root) {
		viewport->remove_child(preview_root);
		memdelete(preview_root);
		preview_root = nullptr;
	}
}

void GUIPreviewDock::source_validated(const String &p_text, const String &p_path, bool p_valid, const String &p_error) {
	// Ignore files that are being opened in the background (e.g. when the editor restores its layout).
	if (p_path != _active_gui_path()) {
		return;
	}
	current_path = p_path;

	if (!p_valid) {
		status->set_text(p_error); // keep the last good preview
		return;
	}

	Ref<GUILoader> loader;
	loader.instance();
	Node *root = loader->load_source(p_text, p_path);
	if (!root) {
		status->set_text(loader->get_last_error());
		return;
	}
	status->set_text("");
	_clear_preview();

	preview_root = root;
	Control *control = Object::cast_to<Control>(root);
	if (control) {
		control->set_anchors_and_margins_preset(Control::PRESET_WIDE);
	}
	viewport->add_child(root);
	if (Object::cast_to<Popup>(root)) {
		Object::cast_to<Popup>(root)->show(); // popups start hidden
	}
}

void GUIPreviewDock::_bind_methods() {
	ClassDB::bind_method("_poll_active_file", &GUIPreviewDock::_poll_active_file);
}

GUIPreviewDock::GUIPreviewDock() {
	singleton = this;
	preview_root = nullptr;
	set_name(TTR("GUI Preview"));

	viewport_container = memnew(ViewportContainer);
	viewport_container->set_stretch(true);
	viewport_container->set_v_size_flags(SIZE_EXPAND_FILL);
	viewport_container->set_custom_minimum_size(Size2(0, 200) * EDSCALE);
	add_child(viewport_container);

	viewport = memnew(Viewport);
	viewport->set_disable_3d(true);
	viewport->set_usage(Viewport::USAGE_2D);
	viewport_container->add_child(viewport);

	status = memnew(Label);
	status->set_autowrap(true);
	status->set_text(TTR("Open a .gui file in the Script editor to preview it."));
	add_child(status);

	poll_timer = memnew(Timer);
	poll_timer->set_wait_time(0.3);
	poll_timer->set_autostart(true);
	poll_timer->connect("timeout", this, "_poll_active_file");
	add_child(poll_timer);
}

GUIPreviewDock::~GUIPreviewDock() {
	if (singleton == this) {
		singleton = nullptr;
	}
}
