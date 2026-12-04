/**************************************************************************/
/*  gui_scene_generator.cpp                                               */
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

#include "gui_scene_generator.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/variant_parser.h"
#include "gui_parser.h"
#include "gui_tokenizer.h"

String GUISceneGenerator::_value_to_tscn(const Variant &p_value) {
	String text;
	VariantWriter::write_to_string(p_value, text);
	return text;
}

// Joins a path relative to a component root onto the real path of that root.
static String _join_rel(const String &p_base, const String &p_rel) {
	if (p_rel == ".") {
		return p_base;
	}
	return p_base == "." ? p_rel : p_base + "/" + p_rel;
}

int GUISceneGenerator::_ext_resource_id(const String &p_path, const String &p_type) {
	for (int i = 0; i < ext_resources.size(); i++) {
		if (ext_resources[i].path == p_path) {
			return i + 1;
		}
	}
	ExtResource ext;
	ext.path = p_path;
	ext.type = p_type;
	ext_resources.push_back(ext);
	return ext_resources.size();
}

void GUISceneGenerator::_mark_editable(const String &p_path) {
	if (editable.find(p_path) == -1) {
		editable.push_back(p_path);
	}
}

void GUISceneGenerator::_emit_header(const GUINode &p_node, const String &p_parent_path, int p_index, bool p_new) {
	nodes += "\n[node name=\"" + p_node.name + "\"";
	if (p_new) {
		if (p_node.instance.is_valid()) {
			// Written after parent so the tag reads like Godot's own output.
		} else {
			nodes += " type=\"" + p_node.type + "\"";
		}
	}
	if (!p_parent_path.empty()) {
		nodes += " parent=\"" + p_parent_path + "\"";
	}
	if (p_index >= 0) {
		nodes += " index=\"" + itos(p_index) + "\"";
	}
	if (p_new && p_node.instance.is_valid()) {
		nodes += " instance=ExtResource( " + itos(_ext_resource_id(p_node.instance->path, "PackedScene")) + " )";
	}
	nodes += "]\n";
}

void GUISceneGenerator::_emit_properties(const GUINode &p_node) {
	for (int i = 0; i < p_node.properties.size(); i++) {
		const GUIProperty &prop = p_node.properties[i];
		nodes += prop.name + " = " + _value_to_tscn(prop.value) + "\n";
	}
	if (p_node.is_children_slot) {
		Dictionary meta;
		meta[GUI_SLOT_META] = true;
		nodes += "__meta__ = " + _value_to_tscn(meta) + "\n";
	}
}

// A node created by this file: a plain node or an instance of an imported component.
void GUISceneGenerator::_emit_new(const GUINode &p_node, const String &p_logical, const String &p_real, const String &p_parent_real, int p_index) {
	_emit_header(p_node, p_parent_real, p_index, true);
	if (p_parent_real.empty() && script_id > 0) {
		nodes += "script = ExtResource( " + itos(script_id) + " )\n";
	}
	_emit_properties(p_node);
	real_paths[p_logical] = p_real;

	if (p_node.instance.is_valid()) {
		const Ref<GUIComponentInfo> &info = p_node.instance;
		_emit_children(p_node, p_logical, p_real, info->has_source ? &info->doc.component.root : nullptr, info, p_real);
	} else {
		_emit_children(p_node, p_logical, p_real, nullptr, Ref<GUIComponentInfo>(), String());
	}
}

// An existing inner node of an instance ("#name { }"): only its overridden values.
void GUISceneGenerator::_emit_override(const GUINode &p_node, const String &p_logical, const String &p_real, const String &p_parent_real, const GUINode *p_target, const String &p_instance_real) {
	_emit_header(p_node, p_parent_real, -1, false);
	_emit_properties(p_node);
	real_paths[p_logical] = p_real;
	_mark_editable(p_instance_real);

	if (p_target && p_target->instance.is_valid()) {
		const Ref<GUIComponentInfo> &inner = p_target->instance;
		_emit_children(p_node, p_logical, p_real, inner->has_source ? &inner->doc.component.root : nullptr, inner, p_real);
	} else {
		_emit_children(p_node, p_logical, p_real, p_target, Ref<GUIComponentInfo>(), p_instance_real);
	}
}

// p_structure: the imported node p_node stands for (null for plain nodes or
// unknown structure). p_slot_info: set when p_node is an instance root, whose
// new children go to the component's @children slot. p_instance_real: real
// path of the instance that must be marked editable when its inner nodes change.
void GUISceneGenerator::_emit_children(const GUINode &p_node, const String &p_logical, const String &p_real, const GUINode *p_structure, const Ref<GUIComponentInfo> &p_slot_info, const String &p_instance_real) {
	const GUINode *slot_parent = nullptr;
	String slot_parent_path;
	int slot_index = -1;
	bool has_slot = p_slot_info.is_valid() && p_slot_info->find_slot(&slot_parent, slot_parent_path, slot_index);
	int filled = 0;

	for (int i = 0; i < p_node.children.size(); i++) {
		const GUINode &child = p_node.children[i];
		String child_logical = GUIParser::join_path(p_logical, child.name);

		if (child.is_override) {
			const GUINode *target = p_structure ? GUIComponentInfo::find_child(*p_structure, child.name) : nullptr;
			_emit_override(child, child_logical, GUIParser::join_path(p_real, child.name), p_real, target, p_instance_real);
		} else if (has_slot) {
			String parent_real = _join_rel(p_real, slot_parent_path);
			_mark_editable(p_real);
			_emit_new(child, child_logical, GUIParser::join_path(parent_real, child.name), parent_real, slot_index + filled++);
		} else {
			if (!p_instance_real.empty()) {
				_mark_editable(p_instance_real); // a node added inside an instance
			}
			_emit_new(child, child_logical, GUIParser::join_path(p_real, child.name), p_real, -1);
		}
	}
}

void GUISceneGenerator::_emit_connections(const GUINode &p_node, const String &p_logical) {
	for (int i = 0; i < p_node.connections.size(); i++) {
		const GUISignalConnection &conn = p_node.connections[i];
		const Map<String, String>::Element *from = real_paths.find(p_logical);
		const Map<String, String>::Element *to = real_paths.find(conn.target_path);
		connections += "\n[connection signal=\"" + conn.signal_name + "\" from=\"" + (from ? from->get() : p_logical) + "\" to=\"" +
				(to ? to->get() : conn.target_path) + "\" method=\"" + conn.method + "\"]\n";
	}
	for (int i = 0; i < p_node.children.size(); i++) {
		const GUINode &child = p_node.children[i];
		_emit_connections(child, GUIParser::join_path(p_logical, child.name));
	}
}

String GUISceneGenerator::generate(const GUIDocument &p_doc) {
	const GUIComponent &comp = p_doc.component;
	if (comp.root.type.empty()) {
		return "";
	}
	nodes = "";
	connections = "";
	ext_resources.clear();
	editable.clear();
	real_paths.clear();
	script_id = comp.script_path.empty() ? 0 : _ext_resource_id(comp.script_path, "Script");

	_emit_new(comp.root, ".", ".", "", -1);
	_emit_connections(comp.root, ".");

	String output;
	if (ext_resources.empty()) {
		output += "[gd_scene format=2]\n";
	} else {
		output += "[gd_scene load_steps=" + itos(ext_resources.size() + 1) + " format=2]\n\n";
		for (int i = 0; i < ext_resources.size(); i++) {
			output += "[ext_resource path=\"" + ext_resources[i].path.c_escape_multiline() + "\" type=\"" + ext_resources[i].type + "\" id=" + itos(i + 1) + "]\n";
		}
	}
	output += nodes;
	output += connections;
	if (!editable.empty()) {
		output += "\n";
		for (int i = 0; i < editable.size(); i++) {
			output += "[editable path=\"" + editable[i] + "\"]\n";
		}
	}

	nodes = "";
	connections = "";
	return output;
}

// --- Doctests ---
#ifdef DOCTEST

#include "core/io/resource_loader.h"
#include "core/os/dir_access.h"
#include "core/os/file_access.h"
#include "core/os/os.h"
#include "scene/main/node.h"
#include "scene/resources/packed_scene.h"

static String _compile_gui(const String &p_source) {
	GUITokenizer tk;
	if (tk.tokenize(p_source) != OK) {
		return "";
	}
	GUIParser parser;
	GUIDocument doc;
	if (parser.parse(tk.get_tokens(), doc) != OK) {
		return "";
	}
	GUISceneGenerator gen;
	return gen.generate(doc);
}

static String _comp_src(const String &p_body, const String &p_base = "Control") {
	return "component App inherits " + p_base + " {\n" + p_body + "\n}\n";
}

// Writes p_tscn to a temporary file and instances it through Godot's own
// text scene loader. Returns nullptr if the scene does not load.
static Node *_instance_tscn(const String &p_tscn) {
	String path = OS::get_singleton()->get_cache_path().plus_file("godot_declarative_doctest.tscn");
	{
		FileAccessRef f = FileAccess::open(path, FileAccess::WRITE);
		REQUIRE(f);
		f->store_string(p_tscn);
	}
	Ref<PackedScene> scene = ResourceLoader::load(path, "PackedScene", true);
	DirAccess::remove_file_or_error(path);
	if (scene.is_null()) {
		return nullptr;
	}
	return scene->instance();
}

static bool _has_connection(Node *p_from, const String &p_signal, Node *p_to, const String &p_method) {
	List<Object::Connection> conns;
	p_from->get_signal_connection_list(p_signal, &conns);
	for (List<Object::Connection>::Element *E = conns.front(); E; E = E->next()) {
		if (E->get().target == p_to && String(E->get().method) == p_method) {
			return true;
		}
	}
	return false;
}

TEST_SUITE("declarative") {
	TEST_CASE("[GUISceneGenerator] minimal scene output") {
		String tscn = _compile_gui("component Foo inherits Control {\n}\n");
		CHECK(tscn.begins_with("[gd_scene format=2]\n"));
		CHECK(tscn.find("[node name=\"Foo\" type=\"Control\"]") != -1);
		CHECK(tscn.find("ext_resource") == -1);
	}

	TEST_CASE("[GUISceneGenerator] empty document yields empty output") {
		GUIDocument doc;
		GUISceneGenerator gen;
		CHECK(gen.generate(doc).empty());
	}

	TEST_CASE("[GUISceneGenerator] child node output") {
		String tscn = _compile_gui(_comp_src("Label {\n  text: \"Hello\"\n}", "VBoxContainer"));
		CHECK(tscn.find("[node name=\"App\" type=\"VBoxContainer\"]") != -1);
		CHECK(tscn.find("[node name=\"Label\" type=\"Label\" parent=\".\"]") != -1);
		CHECK(tscn.find("text = \"Hello\"") != -1);
	}

	TEST_CASE("[GUISceneGenerator] named node output") {
		String tscn = _compile_gui(_comp_src("Button #my_btn {\n  text: \"Click\"\n}"));
		CHECK(tscn.find("[node name=\"my_btn\" type=\"Button\" parent=\".\"]") != -1);
	}

	TEST_CASE("[GUISceneGenerator] signal connection output") {
		String tscn = _compile_gui(_comp_src("Button {\n  pressed => root.on_click()\n}"));
		CHECK(tscn.find("[connection signal=\"pressed\" from=\"Button\" to=\".\" method=\"on_click\"]") != -1);
	}

	TEST_CASE("[GUISceneGenerator] connection paths use resolved targets") {
		// Regression: "parent"/named targets used to be written verbatim as paths.
		String tscn = _compile_gui(_comp_src("VBoxContainer #box {\n Button #ok {\n  pressed => parent.a()\n  button_up => status.b()\n }\n}\nLabel #status {}"));
		CHECK(tscn.find("[connection signal=\"pressed\" from=\"box/ok\" to=\"box\" method=\"a\"]") != -1);
		CHECK(tscn.find("[connection signal=\"button_up\" from=\"box/ok\" to=\"status\" method=\"b\"]") != -1);
	}

	TEST_CASE("[GUISceneGenerator] script ext_resource") {
		String tscn = _compile_gui("@script: \"res://my.gd\"\ncomponent App inherits Control {\n}\n");
		CHECK(tscn.begins_with("[gd_scene load_steps=2 format=2]\n"));
		CHECK(tscn.find("[ext_resource path=\"res://my.gd\" type=\"Script\" id=1]") != -1);
		CHECK(tscn.find("script = ExtResource( 1 )") != -1);
	}

	TEST_CASE("[GUISceneGenerator] script is attached to the root, not the last node") {
		// Regression: the script line was appended after the whole node tree.
		String tscn = _compile_gui("@script: \"res://my.gd\"\ncomponent App inherits Control {\n Label {}\n Button {}\n}\n");
		int root_pos = tscn.find("[node name=\"App\" type=\"Control\"]");
		int script_pos = tscn.find("script = ExtResource( 1 )");
		int label_pos = tscn.find("[node name=\"Label\"");
		CHECK(root_pos != -1);
		CHECK(script_pos > root_pos);
		CHECK(script_pos < label_pos);
		CHECK(tscn.find("script = ExtResource", script_pos + 1) == -1);
	}

	TEST_CASE("[GUISceneGenerator] integer, float and boolean properties") {
		String tscn = _compile_gui(_comp_src("Label { align: 1 }\nLineEdit { secret: true }\nRange { step: 0.25 }"));
		CHECK(tscn.find("align = 1\n") != -1);
		CHECK(tscn.find("secret = true\n") != -1);
		CHECK(tscn.find("step = 0.25\n") != -1);
	}

	TEST_CASE("[GUISceneGenerator] strings use text-resource escaping") {
		// Regression: strings were XML-escaped ("a<b" became "a&lt;b").
		String tscn = _compile_gui(_comp_src("Label { text: \"a<b & \\\"q\\\" \\\\ end\" }"));
		CHECK(tscn.find("text = \"a<b & \\\"q\\\" \\\\ end\"") != -1);
		CHECK(tscn.find("&lt;") == -1);
	}

	TEST_CASE("[GUISceneGenerator] constructor values are emitted as Variants") {
		String tscn = _compile_gui(_comp_src("Control { rect_min_size: Vector2(100, 50) }"));
		CHECK(tscn.find("rect_min_size = Vector2( 100, 50 )") != -1);
	}

	TEST_CASE("[GUISceneGenerator] only literal values are written") {
		String tscn = _compile_gui(_comp_src("Label { text: \"Hi\" }"));
		CHECK(tscn.find("//") == -1);
		CHECK(tscn.find("_bind_") == -1);
		CHECK(tscn.find("__meta__") == -1);
	}

	TEST_CASE("[GUISceneGenerator] unnamed siblings get distinct paths") {
		String tscn = _compile_gui(_comp_src("HBoxContainer {\n Button { text: \"A\" }\n Button { text: \"B\" }\n}", "VBoxContainer"));
		CHECK(tscn.find("[node name=\"Button\" type=\"Button\" parent=\"HBoxContainer\"]") != -1);
		CHECK(tscn.find("[node name=\"Button2\" type=\"Button\" parent=\"HBoxContainer\"]") != -1);
	}

	TEST_CASE("[GUISceneGenerator] children slot") {
		String tscn = _compile_gui(_comp_src("VBoxContainer {\n  @children\n}", "PanelContainer"));
		CHECK(tscn.find("[node name=\"_slot\" type=\"Node\" parent=\"VBoxContainer\"]") != -1);
		CHECK(tscn.find("\"_is_gui_slot\": true") != -1);
	}

	TEST_CASE("[GUISceneGenerator] generated scene loads and instances in Godot") {
		// End-to-end check that the output is valid .tscn: run it through
		// ResourceFormatLoaderText and inspect the instanced tree.
		String src = _comp_src(
				"VBoxContainer #box {\n"
				"  Label #caption {\n"
				"    text: \"Hello\"\n"
				"    rect_min_size: Vector2(10, 20)\n"
				"  }\n"
				"  Button {\n"
				"    text: \"a<b \\\"c\\\"\"\n"
				"    pressed => caption.hide()\n"
				"    button_down => root.on_down()\n"
				"  }\n"
				"  Button { disabled: true }\n"
				"  @children\n"
				"}\n",
				"PanelContainer");
		String tscn = _compile_gui(src);
		REQUIRE_FALSE(tscn.empty());

		Node *root = _instance_tscn(tscn);
		REQUIRE_MESSAGE(root, "generated .tscn failed to load:\n", tscn);

		CHECK(root->get_class() == "PanelContainer");
		CHECK(String(root->get_name()) == "App");
		Node *caption = root->get_node_or_null(NodePath("box/caption"));
		Node *button = root->get_node_or_null(NodePath("box/Button"));
		Node *button2 = root->get_node_or_null(NodePath("box/Button2"));
		Node *slot = root->get_node_or_null(NodePath("box/_slot"));
		REQUIRE(caption);
		REQUIRE(button);
		REQUIRE(button2);
		REQUIRE(slot);

		CHECK(String(caption->get("text")) == "Hello");
		CHECK(Vector2(caption->get("rect_min_size")) == Vector2(10, 20));
		CHECK(String(button->get("text")) == "a<b \"c\"");
		CHECK(bool(button2->get("disabled")));
		CHECK(bool(slot->get_meta("_is_gui_slot")));

		CHECK(_has_connection(button, "pressed", caption, "hide"));
		CHECK(_has_connection(button, "button_down", root, "on_down"));

		memdelete(root);
	}
}

#endif // DOCTEST
