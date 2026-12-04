/**************************************************************************/
/*  gui_loader.cpp                                                        */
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

#include "gui_loader.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/class_db.h"
#include "core/io/resource_loader.h"
#include "core/os/dir_access.h"
#include "core/os/file_access.h"
#include "core/os/os.h"
#include "core/safe_refcount.h"
#include "gui_compiler.h"
#include "gui_scene_generator.h"
#include "scene/main/node.h"
#include "scene/resources/resource_format_text.h"

// Every path (live trees, packed scenes, runtime .gui loading) goes through the
// generated .tscn text and Godot's own scene loader, so instancing, imported
// components, [editable] overrides and connections behave exactly as in the
// imported scene.
Ref<PackedScene> GUILoader::_build_scene(const String &p_source, const String &p_path) {
	last_error = "";
	GUIDocument doc;
	GUIError error;
	if (GUICompiler::compile(p_source, p_path, doc, error) != OK) {
		last_error = error.to_string();
		return Ref<PackedScene>();
	}
	GUISceneGenerator gen;
	String tscn = gen.generate(doc);

	ERR_FAIL_NULL_V(ResourceFormatLoaderText::singleton, Ref<PackedScene>());

	// The text goes through a temporary file: ResourceFormatLoaderText::load_from_data() does not
	// terminate on FileAccessMemory streams. Unique name per call, as loads may run on threads.
	static SafeNumeric<uint32_t> counter;
	String dir = OS::get_singleton()->get_cache_path();
	if (dir.empty()) {
		dir = "user://";
	}
	String temp_path = dir.plus_file("godot_gui_" + itos(OS::get_singleton()->get_process_id()) + "_" + itos(counter.increment()) + ".tscn");
	{
		Error err = OK;
		FileAccessRef f = FileAccess::open(temp_path, FileAccess::WRITE, &err);
		if (!f) {
			last_error = "Cannot write temporary scene '" + temp_path + "'";
			return Ref<PackedScene>();
		}
		f->store_string(tscn);
	}

	Error err = OK;
	// No subresource cache: the built scene must not take a resource cache entry (the temp path).
	Ref<ResourceInteractiveLoader> ril = ResourceFormatLoaderText::singleton->load_interactive(temp_path, "", &err, true);
	Ref<PackedScene> scene;
	if (ril.is_valid()) {
		do {
			err = ril->poll();
		} while (err == OK);
		if (err == ERR_FILE_EOF) {
			scene = ril->get_resource();
		}
	}
	ril.unref(); // closes the file
	DirAccess::remove_file_or_error(temp_path);

	if (scene.is_null()) {
		last_error = (p_path.empty() ? String() : p_path + ": ") + "Cannot build the scene (an imported component or script failed to load)";
	}
	return scene;
}

String GUILoader::compile_to_scene(const String &p_source, const String &p_path) {
	last_error = "";
	GUIDocument doc;
	GUIError error;
	if (GUICompiler::compile(p_source, p_path, doc, error) != OK) {
		last_error = error.to_string();
		return "";
	}
	GUISceneGenerator gen;
	return gen.generate(doc);
}

Ref<PackedScene> GUILoader::compile_to_packed_scene(const String &p_source, const String &p_path) {
	return _build_scene(p_source, p_path);
}

Node *GUILoader::load_file(const String &p_path) {
	last_error = "";
	Error err = OK;
	FileAccessRef f = FileAccess::open(p_path, FileAccess::READ, &err);
	if (!f) {
		last_error = "Cannot open file: " + p_path;
		return nullptr;
	}
	String source = f->get_as_utf8_string();
	f->close();
	return load_source(source, p_path);
}

Node *GUILoader::load_source(const String &p_source, const String &p_path) {
	Ref<PackedScene> scene = _build_scene(p_source, p_path);
	if (scene.is_null()) {
		return nullptr;
	}
	Node *root = scene->instance();
	if (!root) {
		last_error = "Cannot instance the scene";
	}
	return root;
}

void GUILoader::_bind_methods() {
	ClassDB::bind_method(D_METHOD("compile_to_scene", "source", "path"), &GUILoader::compile_to_scene, DEFVAL(""));
	ClassDB::bind_method(D_METHOD("compile_to_packed_scene", "source", "path"), &GUILoader::compile_to_packed_scene, DEFVAL(""));
	ClassDB::bind_method(D_METHOD("load_file", "path"), &GUILoader::load_file);
	ClassDB::bind_method(D_METHOD("load_source", "source", "path"), &GUILoader::load_source, DEFVAL(""));
	ClassDB::bind_method(D_METHOD("get_last_error"), &GUILoader::get_last_error);
}

// --- ResourceFormatLoaderGUI ---

RES ResourceFormatLoaderGUI::load(const String &p_path, const String &p_original_path, Error *r_error, bool p_no_subresource_cache) {
	if (r_error) {
		*r_error = ERR_CANT_OPEN;
	}
	Error err = OK;
	String source = FileAccess::get_file_as_string(p_path, &err);
	ERR_FAIL_COND_V_MSG(err != OK, RES(), "Cannot open GUI file '" + p_path + "'.");

	Ref<GUILoader> loader;
	loader.instance();
	Ref<PackedScene> scene = loader->compile_to_packed_scene(source, p_original_path.empty() ? p_path : p_original_path);
	if (scene.is_null()) {
		if (r_error) {
			*r_error = ERR_PARSE_ERROR;
		}
		ERR_FAIL_V_MSG(RES(), loader->get_last_error());
	}
	if (r_error) {
		*r_error = OK;
	}
	return scene;
}

void ResourceFormatLoaderGUI::get_recognized_extensions(List<String> *p_extensions) const {
	p_extensions->push_back("gui");
}

bool ResourceFormatLoaderGUI::handles_type(const String &p_type) const {
	return ClassDB::is_parent_class("PackedScene", p_type);
}

String ResourceFormatLoaderGUI::get_resource_type(const String &p_path) const {
	return p_path.get_extension().to_lower() == "gui" ? "PackedScene" : "";
}

// --- Doctests ---
#ifdef DOCTEST

#include "core/os/dir_access.h"
#include "core/os/os.h"
#include "modules/modules_enabled.gen.h" // For gdscript.

static String _loader_src(const String &p_body, const String &p_base = "Control", const String &p_header = "") {
	return p_header + "component App inherits " + p_base + " {\n" + p_body + "\n}\n";
}

static bool _connected(Node *p_from, const String &p_signal, Node *p_to, const String &p_method, int *r_flags = nullptr) {
	List<Object::Connection> conns;
	p_from->get_signal_connection_list(p_signal, &conns);
	for (List<Object::Connection>::Element *E = conns.front(); E; E = E->next()) {
		if (E->get().target == p_to && String(E->get().method) == p_method) {
			if (r_flags) {
				*r_flags = E->get().flags;
			}
			return true;
		}
	}
	return false;
}

// Loads p_source expecting failure without leaking objects; returns last_error.
static String _load_error(const String &p_source) {
	Ref<GUILoader> loader;
	loader.instance();
	int objects_before = ObjectDB::get_object_count();
	Node *n = loader->load_source(p_source);
	CHECK(n == nullptr);
	if (n) {
		memdelete(n);
	}
	CHECK_MESSAGE(ObjectDB::get_object_count() == objects_before, "objects leaked by failed load");
	return loader->get_last_error();
}

static String _write_temp(const String &p_name, const String &p_content) {
	String path = OS::get_singleton()->get_cache_path().plus_file(p_name);
	FileAccessRef f = FileAccess::open(path, FileAccess::WRITE);
	REQUIRE(f);
	f->store_string(p_content);
	return path;
}

TEST_SUITE("declarative") {
	TEST_CASE("[GUILoader] builds a node tree with properties") {
		Ref<GUILoader> loader;
		loader.instance();
		Node *root = loader->load_source(_loader_src(
				"alignment: 1\n"
				"Label #title { text: \"Hello\" }\n"
				"HBoxContainer {\n"
				"  Button { text: \"A\" }\n"
				"  Button { text: \"B\"\n disabled: true }\n"
				"}\n"
				"Control { rect_min_size: Vector2(30, 40) }",
				"VBoxContainer"));
		REQUIRE_MESSAGE(root, loader->get_last_error());
		CHECK(loader->get_last_error().empty());
		CHECK(root->get_class() == "VBoxContainer");
		CHECK(String(root->get_name()) == "App");
		CHECK(int(root->get("alignment")) == 1);
		REQUIRE(root->get_child_count() == 3);

		Node *title = root->get_node_or_null(NodePath("title"));
		REQUIRE(title);
		CHECK(String(title->get("text")) == "Hello");
		CHECK(title->get_owner() == root);

		Node *b = root->get_node_or_null(NodePath("HBoxContainer/Button2"));
		REQUIRE(b);
		CHECK(String(b->get("text")) == "B");
		CHECK(bool(b->get("disabled")));
		CHECK(b->get_index() == 1);
		CHECK(b->get_owner() == root);

		Node *ctl = root->get_node_or_null(NodePath("Control"));
		REQUIRE(ctl);
		CHECK(Vector2(ctl->get("rect_min_size")) == Vector2(30, 40));
		memdelete(root);
	}

	TEST_CASE("[GUILoader] children slot is a tagged Node") {
		Ref<GUILoader> loader;
		loader.instance();
		Node *root = loader->load_source(_loader_src("VBoxContainer { @children }", "PanelContainer"));
		REQUIRE(root);
		Node *slot = root->get_node_or_null(NodePath("VBoxContainer/_slot"));
		REQUIRE(slot);
		CHECK(slot->get_class() == "Node");
		CHECK(bool(slot->get_meta("_is_gui_slot")));
		memdelete(root);
	}

	TEST_CASE("[GUILoader] connections resolve to the right targets") {
		Ref<GUILoader> loader;
		loader.instance();
		Node *root = loader->load_source(_loader_src(
				"VBoxContainer #box {\n"
				"  Button #ok {\n"
				"    pressed => root.a()\n"
				"    button_down => self.b()\n"
				"    button_up => parent.c()\n"
				"    toggled => status.d()\n"
				"  }\n"
				"}\n"
				"Label #status {}"));
		REQUIRE_MESSAGE(root, loader->get_last_error());
		Node *box = root->get_node(NodePath("box"));
		Node *ok = root->get_node(NodePath("box/ok"));
		Node *status = root->get_node(NodePath("status"));
		int flags = -1;
		CHECK(_connected(ok, "pressed", root, "a", &flags));
		CHECK(_connected(ok, "button_down", ok, "b"));
		CHECK(_connected(ok, "button_up", box, "c"));
		CHECK(_connected(ok, "toggled", status, "d"));
		CHECK(flags == Object::CONNECT_PERSIST);
		memdelete(root);
	}

	TEST_CASE("[GUILoader] validation errors fail the load without leaking") {
		CHECK(_load_error(_loader_src("Label {}\nVBoxContainer {\n  Label {}\n  NoSuchNode {}\n}")) == "Unknown class 'NoSuchNode' at line 5:3");
		CHECK(_load_error(_loader_src("Label {}\nImage {}")).find("Class 'Image' is not a Node") != -1);
		CHECK(_load_error(_loader_src("Button { no_such_signal => root.f() }")).find("has a signal 'no_such_signal'") != -1);
		CHECK(_load_error(_loader_src("Label { txet: \"x\" }")).find("'txet' is not a property of Label") != -1);
	}

	TEST_CASE("[GUILoader] syntax errors are reported with positions") {
		CHECK(_load_error("component App inherits Control { = }") == "Unexpected '=' (did you mean '=>'?) at line 1:34");
		CHECK(_load_error("component App Control {}").begins_with("Expected INHERITS"));
		CHECK(_load_error(_loader_src("in property<int> x")).find("'property' declarations were removed") != -1);
	}

	TEST_CASE("[GUILoader] last_error is cleared by a successful call") {
		Ref<GUILoader> loader;
		loader.instance();
		CHECK(loader->load_source("bad") == nullptr);
		CHECK_FALSE(loader->get_last_error().empty());
		Node *root = loader->load_source("component A inherits Control {}");
		REQUIRE(root);
		CHECK(loader->get_last_error().empty());
		memdelete(root);
	}

	TEST_CASE("[GUILoader] compile_to_scene") {
		Ref<GUILoader> loader;
		loader.instance();
		String tscn = loader->compile_to_scene("component A inherits Control { Label { text: \"x\" } }");
		CHECK(tscn.find("[node name=\"Label\" type=\"Label\" parent=\".\"]") != -1);
		CHECK(loader->get_last_error().empty());

		CHECK(loader->compile_to_scene("component A {}", "res://a.gui").empty());
		CHECK(loader->get_last_error().begins_with("res://a.gui:1:13: Expected INHERITS"));
	}

	TEST_CASE("[GUILoader] load_file reports errors with the file path") {
		Ref<GUILoader> loader;
		loader.instance();
		String path = _write_temp("godot_declarative_doctest.gui", "component FromFile inherits Panel {\n  Label #l { text: \"ok\" }\n}\n");
		Node *root = loader->load_file(path);
		REQUIRE_MESSAGE(root, loader->get_last_error());
		CHECK(String(root->get_name()) == "FromFile");
		CHECK(String(root->get_node(NodePath("l"))->get("text")) == "ok");
		memdelete(root);

		_write_temp("godot_declarative_doctest.gui", "component Bad inherits Panel {\n  Nope {}\n}\n");
		CHECK(loader->load_file(path) == nullptr);
		CHECK(loader->get_last_error() == path + ":2:3: Unknown class 'Nope'");
		DirAccess::remove_file_or_error(path);

		CHECK(loader->load_file(path) == nullptr);
		CHECK(loader->get_last_error().begins_with("Cannot open file: "));
	}

#ifdef MODULE_GDSCRIPT_ENABLED
	TEST_CASE("[GUILoader] script is attached before properties, so exported setters run") {
		Ref<GUILoader> loader;
		loader.instance();
		String script_path = _write_temp("godot_declarative_loader.gd",
				"extends PanelContainer\n"
				"signal answered(ok)\n"
				"export var title := \"Card\" setget set_title\n"
				"var setter_calls := 0\n"
				"func set_title(v):\n"
				"\ttitle = v\n"
				"\tsetter_calls += 1\n"
				"func on_answer(ok):\n"
				"\tpass\n");
		String src = _loader_src("title: \"Settings\"\nanswered => self.on_answer()\nLabel {}", "PanelContainer",
				"@script: \"" + script_path + "\"\n");
		Node *root = loader->load_source(src);
		DirAccess::remove_file_or_error(script_path);
		REQUIRE_MESSAGE(root, loader->get_last_error());
		Ref<Script> script = root->get_script();
		REQUIRE(script.is_valid());
		CHECK(String(root->get("title")) == "Settings");
		CHECK(int(root->get("setter_calls")) == 1);
		CHECK(_connected(root, "answered", root, "on_answer"));
		// The script goes on the root only.
		CHECK(root->get_node(NodePath("Label"))->get_script().is_null());
		memdelete(root);
	}
#endif
}

#endif // DOCTEST
