/**************************************************************************/
/*  gui_scene_generator.h                                                 */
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

#ifndef GUI_SCENE_GENERATOR_H
#define GUI_SCENE_GENERATOR_H

#include "core/map.h"
#include "gui_document.h"

// Emits a validated GUIDocument's component as .tscn text: one [node] per
// GUINode (root first), the @script as an ext_resource on the root, literal
// property values via VariantWriter, and one [connection] per signal
// connection. Imported components become scene instances by reference
// (instance=ExtResource): "#name { }" overrides become property-only nodes
// inside the instance, new children are placed at the instance's @children
// slot, and every instance whose inner nodes change is marked [editable].
class GUISceneGenerator {
	struct ExtResource {
		String path;
		String type;
	};

	String nodes;
	String connections;
	Vector<ExtResource> ext_resources;
	Vector<String> editable;
	Map<String, String> real_paths; // node path in the .gui tree -> path in the scene
	int script_id;

	int _ext_resource_id(const String &p_path, const String &p_type);
	void _mark_editable(const String &p_path);
	void _emit_header(const GUINode &p_node, const String &p_parent_path, int p_index, bool p_new);
	void _emit_properties(const GUINode &p_node);
	void _emit_new(const GUINode &p_node, const String &p_logical, const String &p_real, const String &p_parent_real, int p_index);
	void _emit_override(const GUINode &p_node, const String &p_logical, const String &p_real, const String &p_parent_real, const GUINode *p_target, const String &p_instance_real);
	void _emit_children(const GUINode &p_node, const String &p_logical, const String &p_real, const GUINode *p_structure, const Ref<GUIComponentInfo> &p_slot_info, const String &p_instance_real);
	void _emit_connections(const GUINode &p_node, const String &p_logical);
	static String _value_to_tscn(const Variant &p_value);

public:
	GUISceneGenerator() :
			script_id(0) {}

	// Returns an empty string if the document has no component.
	String generate(const GUIDocument &p_doc);
};

#endif // GUI_SCENE_GENERATOR_H
