/**************************************************************************/
/*  gui_validator.cpp                                                     */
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

#include "gui_validator.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/class_db.h"
#include "core/io/resource_loader.h"

Error GUIValidator::_fail(int p_line, int p_column, const String &p_message) {
	error->set(p_message, p_line, p_column);
	return ERR_INVALID_DATA;
}

Error GUIValidator::_validate_class(const GUINode &p_node) {
	const String &type = p_node.type;
	if (!ClassDB::class_exists(type)) {
		return _fail(p_node.line, p_node.column, "Unknown class '" + type + "'");
	}
	if (!ClassDB::is_parent_class(type, "Node")) {
		return _fail(p_node.line, p_node.column, "Class '" + type + "' is not a Node");
	}
	if (!ClassDB::can_instance(type)) {
		return _fail(p_node.line, p_node.column, "Class '" + type + "' cannot be instanced");
	}
	return OK;
}

// Looks p_prop up as an engine property of p_class, then as an exported
// property of p_script (the component script of the node, if any).
bool GUIValidator::_find_property(const String &p_class, const Ref<Script> &p_script, const GUIProperty &p_prop, PropertyInfo &r_info, String &r_problem) const {
	List<PropertyInfo> class_props;
	ClassDB::get_property_list(p_class, &class_props);
	for (List<PropertyInfo>::Element *E = class_props.front(); E; E = E->next()) {
		const PropertyInfo &pi = E->get();
		if (pi.name == p_prop.name && !(pi.usage & (PROPERTY_USAGE_CATEGORY | PROPERTY_USAGE_GROUP))) {
			r_info = pi;
			return true;
		}
	}

	if (p_script.is_valid()) {
		List<PropertyInfo> script_props;
		p_script->get_script_property_list(&script_props);
		for (List<PropertyInfo>::Element *E = script_props.front(); E; E = E->next()) {
			const PropertyInfo &pi = E->get();
			if (pi.name != p_prop.name) {
				continue;
			}
			if (!(pi.usage & PROPERTY_USAGE_EDITOR)) {
				r_problem = "'" + p_prop.name + "' is a variable of " + p_script->get_path() + " but is not exported (use 'export var')";
				return false;
			}
			r_info = pi;
			return true;
		}
		r_problem = "'" + p_prop.name + "' is neither a property of " + p_class + " nor exported by " + p_script->get_path();
		return false;
	}

	r_problem = "'" + p_prop.name + "' is not a property of " + p_class;
	return false;
}

Error GUIValidator::_validate_members(const GUINode &p_node, const String &p_class, const Ref<Script> &p_script) {
	for (int i = 0; i < p_node.properties.size(); i++) {
		const GUIProperty &prop = p_node.properties[i];
		PropertyInfo info;
		String problem;
		if (!_find_property(p_class, p_script, prop, info, problem)) {
			return _fail(prop.line, prop.column, problem);
		}
		Variant::Type from = prop.value.get_type();
		if (info.type != Variant::NIL && from != info.type && !Variant::can_convert_strict(from, info.type)) {
			return _fail(prop.line, prop.column, "Property '" + prop.name + "' expects " + Variant::get_type_name(info.type) + ", got " + Variant::get_type_name(from));
		}
	}

	for (int i = 0; i < p_node.connections.size(); i++) {
		const GUISignalConnection &conn = p_node.connections[i];
		bool exists = ClassDB::has_signal(p_class, conn.signal_name);
		if (!exists && p_script.is_valid()) {
			exists = p_script->has_script_signal(conn.signal_name);
		}
		if (!exists) {
			String where = p_script.is_valid() ? " nor " + p_script->get_path() : "";
			return _fail(conn.line, conn.column, "Neither " + p_class + where + " has a signal '" + conn.signal_name + "'");
		}
	}
	return OK;
}

// Depth-first search for a node named p_name below p_node; r_path is its path from p_node.
bool GUIValidator::_find_descendant(const GUINode &p_node, const String &p_name, const String &p_prefix, String &r_path) {
	for (int i = 0; i < p_node.children.size(); i++) {
		const GUINode &child = p_node.children[i];
		if (child.is_children_slot || child.is_override) {
			continue;
		}
		String path = p_prefix.empty() ? child.name : p_prefix + "/" + child.name;
		if (child.name == p_name) {
			r_path = path;
			return true;
		}
		if (_find_descendant(child, p_name, path, r_path)) {
			return true;
		}
	}
	return false;
}

Ref<Script> GUIValidator::_component_script(const Ref<GUIComponentInfo> &p_info) {
	if (p_info->script_path.empty()) {
		return Ref<Script>();
	}
	return ResourceLoader::load(p_info->script_path, "Script");
}

Error GUIValidator::_validate_node(const GUINode &p_node, const Ref<Script> &p_script) {
	if (p_node.is_children_slot) {
		return OK;
	}
	if (p_node.is_override) {
		return _fail(p_node.line, p_node.column, "Override block '#" + p_node.name + "' is only allowed inside an instance of an imported component");
	}
	if (p_node.instance.is_valid()) {
		const Ref<GUIComponentInfo> &info = p_node.instance;
		Ref<Script> script = _component_script(info);
		Error err = _validate_members(p_node, info->inherits, script);
		if (err != OK) {
			return err;
		}
		return _validate_imported_children(p_node, info->has_source ? &info->doc.component.root : nullptr, info, info->name);
	}

	Error err = _validate_class(p_node);
	if (err != OK) {
		return err;
	}
	err = _validate_members(p_node, p_node.type, p_script);
	if (err != OK) {
		return err;
	}
	for (int i = 0; i < p_node.children.size(); i++) {
		err = _validate_node(p_node.children[i], Ref<Script>());
		if (err != OK) {
			return err;
		}
	}
	return OK;
}

// Children of a node that stands for an imported node: an instance root
// (p_slot_info set: plain children fill the component's @children slot) or an
// override target (plain children are added to it). p_structure is the
// imported node (null when the imported source is not available).
Error GUIValidator::_validate_imported_children(const GUINode &p_node, const GUINode *p_structure, const Ref<GUIComponentInfo> &p_slot_info, const String &p_where) {
	const GUINode *slot_parent = nullptr;
	String slot_parent_path;
	int slot_index = -1;
	bool has_slot = p_slot_info.is_valid() && p_slot_info->find_slot(&slot_parent, slot_parent_path, slot_index);

	for (int i = 0; i < p_node.children.size(); i++) {
		const GUINode &child = p_node.children[i];
		Error err = OK;

		if (child.is_override) {
			if (!p_structure) {
				// Imported scene without source: names cannot be checked here; instancing reports unknown nodes.
				err = _validate_imported_children(child, nullptr, Ref<GUIComponentInfo>(), p_where + "/" + child.name);
			} else {
				const GUINode *target = GUIComponentInfo::find_child(*p_structure, child.name);
				if (!target) {
					String hint;
					String nested;
					if (_find_descendant(*p_structure, child.name, "", nested)) {
						// Overrides address direct children only; point at the nesting that would work.
						Vector<String> parts = nested.split("/");
						String open, close;
						for (int k = 0; k < parts.size(); k++) {
							open += "#" + parts[k] + " { ";
							close += " }";
						}
						hint = " (it is nested at '" + nested + "': write " + open + "..." + close + ")";
					}
					return _fail(child.line, child.column, "'" + p_where + "' has no node '" + child.name + "'" + hint);
				}
				if (target->instance.is_valid()) {
					const Ref<GUIComponentInfo> &inner = target->instance;
					err = _validate_members(child, inner->inherits, _component_script(inner));
					if (err == OK) {
						err = _validate_imported_children(child, inner->has_source ? &inner->doc.component.root : nullptr, inner, p_where + "/" + child.name);
					}
				} else {
					err = _validate_members(child, target->type, Ref<Script>());
					if (err == OK) {
						err = _validate_imported_children(child, target, Ref<GUIComponentInfo>(), p_where + "/" + child.name);
					}
				}
			}
		} else if (child.is_children_slot && p_slot_info.is_valid()) {
			return _fail(child.line, child.column, "@children cannot be placed inside an instance of '" + p_slot_info->name + "'");
		} else {
			// A new node: goes to the instance's slot, or is added to the override target.
			const GUINode *new_parent = p_structure;
			if (p_slot_info.is_valid()) {
				if (!p_slot_info->has_source) {
					return _fail(child.line, child.column, "Cannot add nodes to '" + p_slot_info->name + "': its .gui source is not available");
				}
				if (!has_slot) {
					return _fail(child.line, child.column, "'" + p_slot_info->name + "' has no @children slot; to add nodes inside one of its nodes, use '#name { ... }'");
				}
				new_parent = slot_parent;
			}
			if (new_parent && GUIComponentInfo::find_child(*new_parent, child.name)) {
				return _fail(child.line, child.column, "'" + p_where + "' already has a node named '" + child.name + "' there; give the new node another #name");
			}
			err = _validate_node(child, Ref<Script>());
		}
		if (err != OK) {
			return err;
		}
	}
	return OK;
}

Error GUIValidator::validate(const GUIDocument &p_doc, GUIError &r_error) {
	error = &r_error;
	root_script = Ref<Script>();
	const GUIComponent &comp = p_doc.component;

	Error err = _validate_class(comp.root);
	if (err != OK) {
		return err;
	}

	if (!comp.script_path.empty()) {
		root_script = ResourceLoader::load(comp.script_path, "Script");
		if (root_script.is_null()) {
			return _fail(comp.script_line, comp.script_column, "Cannot load script '" + comp.script_path + "'");
		}
		StringName base = root_script->get_instance_base_type();
		if (base != StringName() && !ClassDB::is_parent_class(comp.inherits, base)) {
			return _fail(comp.script_line, comp.script_column, "Script '" + comp.script_path + "' extends " + String(base) + ", which " + comp.inherits + " does not inherit");
		}
	}

	return _validate_node(comp.root, root_script);
}

// --- Doctests ---
#ifdef DOCTEST

#include "core/os/dir_access.h"
#include "core/os/file_access.h"
#include "core/os/os.h"
#include "gui_parser.h"
#include "gui_tokenizer.h"
#include "modules/modules_enabled.gen.h" // For gdscript.

// Parses and validates; returns the error string ("" on success).
static String _validate_src(const String &p_source) {
	GUITokenizer tk;
	if (tk.tokenize(p_source) != OK) {
		return "tokenizer: " + tk.get_error();
	}
	GUIParser parser;
	GUIDocument doc;
	if (parser.parse(tk.get_tokens(), doc) != OK) {
		return "parser: " + parser.get_error();
	}
	GUIValidator validator;
	GUIError err;
	if (validator.validate(doc, err) != OK) {
		return err.to_string();
	}
	return "";
}

static String _vcomp(const String &p_body, const String &p_base = "Control", const String &p_header = "") {
	return p_header + "component App inherits " + p_base + " {\n" + p_body + "\n}\n";
}

TEST_SUITE("declarative") {
	TEST_CASE("[GUIValidator] valid component") {
		CHECK(_validate_src(_vcomp(
					  "alignment: 1\n"
					  "Label #l { text: \"Hi\"\n align: 1\n rect_min_size: Vector2(10, 10) }\n"
					  "Button { text: \"Go\"\n disabled: true\n pressed => l.hide() }\n"
					  "HSlider { value: 3 }\n" // INT literal into a REAL property
					  "VBoxContainer { @children }",
					  "VBoxContainer")) == "");
	}

	TEST_CASE("[GUIValidator] classes must exist, be Nodes and be instanceable") {
		CHECK(_validate_src(_vcomp("Label {}\nNoSuchNode {}")) == "Unknown class 'NoSuchNode' at line 3:1");
		CHECK(_validate_src("component A inherits NoSuchRoot {}") == "Unknown class 'NoSuchRoot' at line 1:1");
		CHECK(_validate_src(_vcomp("Image {}")) == "Class 'Image' is not a Node at line 2:1");
		CHECK(_validate_src(_vcomp("CanvasItem {}")) == "Class 'CanvasItem' cannot be instanced at line 2:1");
	}

	TEST_CASE("[GUIValidator] unknown properties are reported where they are written") {
		CHECK(_validate_src(_vcomp("Label {\n  txet: \"typo\"\n}")) == "'txet' is not a property of Label at line 3:3");
		CHECK(_validate_src(_vcomp("bogus: 1")) == "'bogus' is not a property of Control at line 2:1");
	}

	TEST_CASE("[GUIValidator] value types must be compatible") {
		CHECK(_validate_src(_vcomp("Label { text: 5 }")).find("Property 'text' expects String, got int") != -1);
		CHECK(_validate_src(_vcomp("Label { align: \"center\" }")).find("Property 'align' expects int, got String") != -1);
		CHECK(_validate_src(_vcomp("Control { rect_min_size: 3 }")).find("expects Vector2, got int") != -1);
	}

	TEST_CASE("[GUIValidator] signals must exist") {
		CHECK(_validate_src(_vcomp("Button { no_such_signal => root.f() }")) == "Neither Button has a signal 'no_such_signal' at line 2:10");
	}

	TEST_CASE("[GUIValidator] override blocks need an imported instance") {
		CHECK(_validate_src(_vcomp("VBoxContainer { #x { visible: false } }")).find("Override block '#x' is only allowed inside an instance of an imported component") != -1);
	}

	TEST_CASE("[GUIValidator] missing script") {
		CHECK(_validate_src("@script: \"res://does/not/exist.gd\"\ncomponent A inherits Control {}") ==
				"Cannot load script 'res://does/not/exist.gd' at line 1:1");
	}

#ifdef MODULE_GDSCRIPT_ENABLED
	TEST_CASE("[GUIValidator] script exports are the component interface") {
		String path = OS::get_singleton()->get_cache_path().plus_file("godot_declarative_validator.gd");
		{
			FileAccessRef f = FileAccess::open(path, FileAccess::WRITE);
			REQUIRE(f);
			f->store_string(
					"extends PanelContainer\n"
					"signal answered(ok)\n"
					"export var title := \"Card\"\n"
					"var internal := 0\n");
		}
		String header = "@script: \"" + path + "\"\n";

		CHECK(_validate_src(_vcomp("title: \"Settings\"\nanswered => self.queue_free()", "PanelContainer", header)) == "");
		CHECK(_validate_src(_vcomp("internal: 1", "PanelContainer", header)).find("'internal' is a variable of") != -1);
		CHECK(_validate_src(_vcomp("internal: 1", "PanelContainer", header)).find("is not exported") != -1);
		CHECK(_validate_src(_vcomp("titel: \"x\"", "PanelContainer", header)).find("'titel' is neither a property of PanelContainer nor exported by") != -1);
		CHECK(_validate_src(_vcomp("title: 3", "PanelContainer", header)).find("Property 'title' expects String, got int") != -1);
		CHECK(_validate_src(_vcomp("nope => self.f()", "PanelContainer", header)).find("Neither PanelContainer nor") != -1);
		// Script properties only apply to the root, not to children.
		CHECK(_validate_src(_vcomp("Label { title: \"x\" }", "PanelContainer", header)).find("'title' is not a property of Label") != -1);
		// The script must fit the root class.
		CHECK(_validate_src(_vcomp("", "Button", header)).find("extends PanelContainer, which Button does not inherit") != -1);

		DirAccess::remove_file_or_error(path);
	}
#endif
}

#endif // DOCTEST
