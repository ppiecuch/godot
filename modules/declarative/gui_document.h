/**************************************************************************/
/*  gui_document.h                                                        */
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

#ifndef GUI_DOCUMENT_H
#define GUI_DOCUMENT_H

#include "core/reference.h"
#include "core/ustring.h"
#include "core/variant.h"
#include "core/vector.h"

// Intermediate representation of a .gui file. One file describes exactly one
// component: a root node of a Godot class plus its subtree. The component's
// optional @script is its interface (exported vars, signals); the .gui itself
// only describes structure, literal property values and signal connections.

struct GUIProperty {
	String name;
	Variant value;
	int line;
	int column;

	GUIProperty() :
			line(0), column(0) {}
};

struct GUISignalConnection {
	String signal_name; // e.g. "pressed"
	String target; // as written: "root", "self", "parent", or a node name
	String method; // e.g. "on_click"
	String target_path; // resolved, relative to the component root ("." = root)
	int line;
	int column;

	GUISignalConnection() :
			line(0), column(0) {}
};

class GUIComponentInfo;

struct GUINode {
	String type; // Godot class name or imported component name; empty for override blocks
	String name; // from #name syntax, or auto-generated (unique among siblings)
	Vector<GUIProperty> properties;
	Vector<GUISignalConnection> connections;
	Vector<GUINode> children;
	bool is_children_slot; // an @children marker
	bool has_explicit_name; // the name came from #name syntax
	bool is_override; // "#name { ... }": overrides an existing inner node of an imported component
	Ref<GUIComponentInfo> instance; // set by GUICompiler when type names an imported component
	int line;
	int column;

	GUINode() :
			is_children_slot(false), has_explicit_name(false), is_override(false), line(0), column(0) {}
};

struct GUIImport {
	String path;
	int line;
	int column;

	GUIImport() :
			line(0), column(0) {}
};

struct GUIComponent {
	String name;
	String inherits; // root node class
	String script_path; // optional @script, attached to the root
	int script_line;
	int script_column;
	GUINode root; // type == inherits, name == component name

	GUIComponent() :
			script_line(0), script_column(0) {}
};

struct GUIDocument {
	String source_path; // empty when compiled from a string
	Vector<GUIImport> imports;
	GUIComponent component;
};

// An imported component, resolved by GUICompiler from an @import. Shared by
// every node that instances it.
class GUIComponentInfo : public Reference {
public:
	String path; // the imported .gui file
	String name;
	String inherits;
	String script_path;
	bool has_source; // false when only the imported scene exists (exported projects)
	GUIDocument doc; // the compiled imported file, when has_source

	GUIComponentInfo() :
			has_source(false) {}

	// The direct child of p_node named p_name, skipping @children slots.
	static const GUINode *find_child(const GUINode &p_node, const String &p_name) {
		for (int i = 0; i < p_node.children.size(); i++) {
			const GUINode &child = p_node.children[i];
			if (!child.is_children_slot && child.name == p_name) {
				return &child;
			}
		}
		return nullptr;
	}

	// Locates this component's @children slot: its parent node, the parent's
	// path relative to the component root ("." for the root) and the slot's
	// index among the parent's children. Slots are never inside instances.
	bool find_slot(const GUINode **r_parent, String &r_parent_path, int &r_index) const {
		return has_source && _find_slot(doc.component.root, ".", r_parent, r_parent_path, r_index);
	}

private:
	static bool _find_slot(const GUINode &p_node, const String &p_path, const GUINode **r_parent, String &r_parent_path, int &r_index) {
		if (p_node.instance.is_valid() || p_node.is_override) {
			return false;
		}
		for (int i = 0; i < p_node.children.size(); i++) {
			const GUINode &child = p_node.children[i];
			if (child.is_children_slot) {
				*r_parent = &p_node;
				r_parent_path = p_path;
				r_index = i;
				return true;
			}
		}
		for (int i = 0; i < p_node.children.size(); i++) {
			const GUINode &child = p_node.children[i];
			String child_path = p_path == "." ? child.name : p_path + "/" + child.name;
			if (_find_slot(child, child_path, r_parent, r_parent_path, r_index)) {
				return true;
			}
		}
		return false;
	}
};

// A compile error with its position. line == 0 means "no position".
struct GUIError {
	String message;
	String file;
	int line;
	int column;

	GUIError() :
			line(0), column(0) {}

	void set(const String &p_message, int p_line, int p_column) {
		message = p_message;
		line = p_line;
		column = p_column;
	}
	void clear() {
		message = "";
		line = 0;
		column = 0;
	}
	bool is_set() const { return !message.empty(); }

	// "res://ui/a.gui:3:7: message", or "message at line 3:7" without a file.
	String to_string() const {
		if (line <= 0) {
			return file.empty() ? message : file + ": " + message;
		}
		if (file.empty()) {
			return message + " at line " + itos(line) + ":" + itos(column);
		}
		return file + ":" + itos(line) + ":" + itos(column) + ": " + message;
	}
};

// Name of the placeholder node generated for an @children slot, and the
// metadata key that tags it.
#define GUI_SLOT_NODE_NAME "_slot"
#define GUI_SLOT_META "_is_gui_slot"

#endif // GUI_DOCUMENT_H
