/**************************************************************************/
/*  gui_registry.h                                                        */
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

#ifndef GUI_REGISTRY_H
#define GUI_REGISTRY_H

#include "core/object.h"
#include "scene/resources/packed_scene.h"

class Popup;

// The "GUI" engine singleton: finds .gui components by name and instances
// them, optionally as a popup dialog.
//
//   var content = GUI.instance("ConfirmContent", {"message:text": "Quit?"})
//   var dlg = GUI.popup("ConfirmDialog", {"content/message:text": "Delete?"})
//
// Components are discovered by scanning the "gui/search_paths" project
// setting. Imported files are found through their .import metadata, which also
// works in exported projects where the .gui sources are not shipped; files
// without an .import (user://, mods) are compiled at runtime.
class GUIRegistry : public Object {
	GDCLASS(GUIRegistry, Object);

	static GUIRegistry *singleton;

	Map<String, String> components; // name -> .gui path
	bool scanned;

	void _scan_dir(const String &p_dir);
	void _register(const String &p_name, const String &p_path);
	void _ensure_scanned();
	String _resolve(const String &p_name_or_path);
	void _refit_popup(int64_t p_instance_id);

protected:
	static void _bind_methods();

public:
	static GUIRegistry *get_singleton() { return singleton; }

	// Reads the component name from .gui source ("" when there is none).
	static String read_component_name(const String &p_source);

	// Applies {"prop": v, "node/path:prop": v, ":prop": v} to p_root.
	// Returns false and fills r_error on the first unknown node or property.
	static bool apply_params(Node *p_root, const Dictionary &p_params, String &r_error);

	// Returns p_content itself when it is a Popup, otherwise wraps it in a new
	// p_wrapper_class popup. The popup frees itself once hidden. Null on error
	// (p_content is then freed).
	static Popup *make_popup(Node *p_content, const String &p_wrapper_class, String &r_error);

	Ref<PackedScene> get_scene(const String &p_name_or_path);
	Node *instance(const String &p_name_or_path, const Dictionary &p_params = Dictionary());
	Node *popup(const String &p_name_or_path, const Dictionary &p_params = Dictionary(), const String &p_wrapper_class = "PopupPanel", Node *p_parent = nullptr);

	bool has(const String &p_name);
	String get_path(const String &p_name);
	PoolStringArray list();
	void refresh();

	GUIRegistry();
	~GUIRegistry();
};

#endif // GUI_REGISTRY_H
