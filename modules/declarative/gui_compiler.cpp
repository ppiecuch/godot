/**************************************************************************/
/*  gui_compiler.cpp                                                      */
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

#include "gui_compiler.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/class_db.h"
#include "core/io/resource_importer.h"
#include "core/os/file_access.h"
#include "gui_parser.h"
#include "gui_tokenizer.h"
#include "gui_validator.h"

String GUICompiler::resolve_path(const String &p_path, const String &p_from_file) {
	if (p_path.find("://") != -1 || p_path.begins_with("/") || p_from_file.empty()) {
		return p_path;
	}
	return p_from_file.get_base_dir().plus_file(p_path).simplify_path();
}

Error GUICompiler::_load_import(const GUIImport &p_import, const String &p_from, Ref<GUIComponentInfo> &r_info, GUIError &r_error, Vector<String> &r_stack) {
	String path = resolve_path(p_import.path, p_from);

	int cycle_start = r_stack.find(path);
	if (cycle_start != -1) {
		String chain;
		for (int i = cycle_start; i < r_stack.size(); i++) {
			chain += r_stack[i] + " -> ";
		}
		r_error.set("Import cycle: " + chain + path, p_import.line, p_import.column);
		return ERR_CYCLIC_LINK;
	}

	r_info.instance();
	r_info->path = path;

	if (FileAccess::exists(path)) {
		Error err = OK;
		String source = FileAccess::get_file_as_string(path, &err);
		if (err != OK) {
			r_error.set("Cannot read imported file '" + path + "'", p_import.line, p_import.column);
			return err;
		}
		GUIError inner;
		inner.file = path;
		r_stack.push_back(path);
		err = _compile(source, path, r_info->doc, inner, r_stack);
		r_stack.resize(r_stack.size() - 1);
		if (err != OK) {
			r_error.set("In imported " + inner.to_string(), p_import.line, p_import.column);
			return err;
		}
		r_info->has_source = true;
		r_info->name = r_info->doc.component.name;
		r_info->inherits = r_info->doc.component.inherits;
		r_info->script_path = r_info->doc.component.script_path;
		return OK;
	}

	// Exported projects ship only the imported scene; its .import metadata names the component.
	if (FileAccess::exists(path + ".import")) {
		Dictionary meta = ResourceFormatImporter::get_singleton()->get_resource_metadata(path);
		r_info->name = meta.get("component", String());
		r_info->inherits = meta.get("inherits", String());
		if (!r_info->name.empty() && !r_info->inherits.empty()) {
			return OK;
		}
	}

	r_error.set("Cannot find imported file '" + path + "'", p_import.line, p_import.column);
	return ERR_FILE_NOT_FOUND;
}

Error GUICompiler::_annotate(GUINode &r_node, const Map<String, Ref<GUIComponentInfo>> &p_imports, GUIError &r_error) {
	if (!r_node.is_override && !r_node.is_children_slot) {
		const Map<String, Ref<GUIComponentInfo>>::Element *E = p_imports.find(r_node.type);
		if (E) {
			r_node.instance = E->get();
		}
	}
	for (int i = 0; i < r_node.children.size(); i++) {
		Error err = _annotate(r_node.children.write[i], p_imports, r_error);
		if (err != OK) {
			return err;
		}
	}
	return OK;
}

Error GUICompiler::_compile(const String &p_source, const String &p_path, GUIDocument &r_doc, GUIError &r_error, Vector<String> &r_stack) {
	r_doc = GUIDocument();
	r_doc.source_path = p_path;

	GUITokenizer tokenizer;
	Error err = tokenizer.tokenize(p_source);
	if (err != OK) {
		r_error.set(tokenizer.get_error_message(), tokenizer.get_error_line(), tokenizer.get_error_column());
		return err;
	}

	GUIParser parser;
	err = parser.parse(tokenizer.get_tokens(), r_doc);
	if (err != OK) {
		const GUIError &pe = parser.get_error_info();
		r_error.set(pe.message, pe.line, pe.column);
		return err;
	}

	GUIComponent &comp = r_doc.component;
	if (!comp.script_path.empty()) {
		comp.script_path = resolve_path(comp.script_path, p_path);
	}

	Map<String, Ref<GUIComponentInfo>> imports;
	for (int i = 0; i < r_doc.imports.size(); i++) {
		GUIImport &imp = r_doc.imports.write[i];
		Ref<GUIComponentInfo> info;
		err = _load_import(imp, p_path, info, r_error, r_stack);
		if (err != OK) {
			return err;
		}
		imp.path = info->path;
		if (ClassDB::class_exists(info->name)) {
			r_error.set("Imported component '" + info->name + "' has the same name as an engine class", imp.line, imp.column);
			return ERR_ALREADY_EXISTS;
		}
		const Map<String, Ref<GUIComponentInfo>>::Element *E = imports.find(info->name);
		if (E) {
			if (E->get()->path == info->path) {
				continue; // the same file imported twice
			}
			r_error.set("Component '" + info->name + "' is imported from both '" + E->get()->path + "' and '" + info->path + "'", imp.line, imp.column);
			return ERR_ALREADY_EXISTS;
		}
		imports[info->name] = info;
	}

	if (imports.has(comp.inherits)) {
		r_error.set("A component cannot inherit the imported component '" + comp.inherits + "'; add it as a child node instead", comp.root.line, comp.root.column);
		return ERR_INVALID_DATA;
	}
	err = _annotate(comp.root, imports, r_error);
	if (err != OK) {
		return err;
	}

	GUIValidator validator;
	return validator.validate(r_doc, r_error);
}

Error GUICompiler::compile(const String &p_source, const String &p_path, GUIDocument &r_doc, GUIError &r_error) {
	r_error = GUIError();
	r_error.file = p_path;
	Vector<String> stack;
	if (!p_path.empty()) {
		stack.push_back(p_path);
	}
	return _compile(p_source, p_path, r_doc, r_error, stack);
}

// --- Doctests ---
#ifdef DOCTEST

#include "core/io/resource_loader.h"
#include "core/os/dir_access.h"
#include "core/os/os.h"
#include "gui_loader.h"
#include "scene/main/node.h"
#include "scene/resources/packed_scene.h"

// A set of temporary .gui files for the composition tests, removed on destruction.
struct _CompositionFiles {
	String dir, content, content_copy, frame, dialog, page, broken, cycle_a, cycle_b, label;
	Vector<String> written;

	String write(const String &p_name, const String &p_text) {
		String path = dir.plus_file(p_name);
		FileAccessRef f = FileAccess::open(path, FileAccess::WRITE);
		if (f) {
			f->store_string(p_text);
		}
		written.push_back(path);
		return path;
	}

	_CompositionFiles() {
		dir = OS::get_singleton()->get_cache_path().plus_file("godot_declarative_compose");
		DirAccessRef da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
		da->make_dir_recursive(dir);
		const char *content_src = "component Content inherits VBoxContainer {\n"
								  "  Label #message { text: \"Are you sure?\" }\n"
								  "  HBoxContainer #buttons {\n"
								  "    Button #ok { text: \"OK\" }\n"
								  "    Button #cancel { text: \"Cancel\" }\n"
								  "  }\n"
								  "}\n";
		content = write("content.gui", content_src);
		content_copy = write("content_copy.gui", content_src);
		frame = write("frame.gui", "component Frame inherits PanelContainer {\n"
								   "  VBoxContainer #box {\n"
								   "    Label #title { text: \"T\" }\n"
								   "    @children\n"
								   "    Label #footer {}\n"
								   "  }\n"
								   "}\n");
		dialog = write("dialog.gui", "@import: \"content.gui\"\n"
									 "component Dialog inherits PopupPanel {\n"
									 "  Content #content {\n"
									 "    alignment: 1\n"
									 "    #message { text: \"Delete?\" }\n"
									 "    #buttons { #ok { text: \"Yes\"\n pressed => root.hide() } }\n"
									 "  }\n"
									 "}\n");
		page = write("page.gui", "@import: \"frame.gui\"\n"
								 "component Page inherits Control {\n"
								 "  Frame #frame {\n"
								 "    Button #a {}\n"
								 "    Button #b { pressed => root.hide() }\n"
								 "  }\n"
								 "}\n");
		broken = write("broken.gui", "component Broken inherits Control {\n  Nope {}\n}\n");
		cycle_a = write("cycle_a.gui", "@import: \"cycle_b.gui\"\ncomponent CycleA inherits Control {}\n");
		cycle_b = write("cycle_b.gui", "@import: \"cycle_a.gui\"\ncomponent CycleB inherits Control {}\n");
		label = write("label.gui", "component Label inherits Control {}\n");
	}

	~_CompositionFiles() {
		DirAccessRef da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
		for (int i = 0; i < written.size(); i++) {
			da->remove(written[i]);
		}
		da->remove(dir);
	}
};

static Error _compile_file(const String &p_path, GUIDocument &r_doc, GUIError &r_err) {
	return GUICompiler::compile(FileAccess::get_file_as_string(p_path), p_path, r_doc, r_err);
}

// Returns the formatted error, or "" when p_source compiles.
static String _compile_error(const String &p_source, const String &p_path) {
	GUIDocument doc;
	GUIError err;
	return GUICompiler::compile(p_source, p_path, doc, err) == OK ? String() : err.to_string();
}

TEST_SUITE("declarative") {
	TEST_CASE("[GUICompiler] success") {
		GUIDocument doc;
		GUIError err;
		CHECK(GUICompiler::compile("component A inherits Control { Label { text: \"x\" } }", "res://a.gui", doc, err) == OK);
		CHECK_FALSE(err.is_set());
		CHECK(doc.source_path == "res://a.gui");
		CHECK(doc.component.root.children.size() == 1);
	}

	TEST_CASE("[GUICompiler] errors from every stage carry file and position") {
		GUIDocument doc;
		GUIError err;
		CHECK(GUICompiler::compile("component A inherits Control { = }", "res://a.gui", doc, err) != OK);
		CHECK(err.to_string() == "res://a.gui:1:32: Unexpected '=' (did you mean '=>'?)");

		CHECK(GUICompiler::compile("component A {}", "res://a.gui", doc, err) != OK);
		CHECK(err.line == 1);
		CHECK(err.column == 13);
		CHECK(err.message.begins_with("Expected INHERITS"));

		CHECK(GUICompiler::compile("component A inherits Control {\n  Label { txet: \"x\" }\n}", "res://a.gui", doc, err) != OK);
		CHECK(err.to_string() == "res://a.gui:2:11: 'txet' is not a property of Label");

		CHECK(GUICompiler::compile("component A inherits Control { Nope {} }", "", doc, err) != OK);
		CHECK(err.to_string() == "Unknown class 'Nope' at line 1:32");
	}

	TEST_CASE("[GUICompiler] reusing the output document resets it") {
		GUIDocument doc;
		GUIError err;
		CHECK(GUICompiler::compile("component A inherits Control { Label {} }", "", doc, err) == OK);
		CHECK(doc.component.root.children.size() == 1);
		CHECK(GUICompiler::compile("component B inherits Control {}", "", doc, err) == OK);
		CHECK(doc.component.root.children.empty());
		CHECK(doc.component.name == "B");
	}

	// --- @import and composition ---

	TEST_CASE("[GUICompiler] @import resolves relative paths and tags instances") {
		_CompositionFiles files;
		GUIDocument doc;
		GUIError err;
		REQUIRE_MESSAGE(_compile_file(files.dialog, doc, err) == OK, err.to_string());
		REQUIRE(doc.imports.size() == 1);
		CHECK(doc.imports[0].path == files.content);
		const GUINode &content = doc.component.root.children[0];
		REQUIRE(content.instance.is_valid());
		CHECK(content.instance->name == "Content");
		CHECK(content.instance->inherits == "VBoxContainer");
		CHECK(content.instance->has_source);
		CHECK(content.instance->path == files.content);
	}

	TEST_CASE("[GUICompiler] instances are validated against the imported component") {
		_CompositionFiles files;
		String header = "@import: \"content.gui\"\n@import: \"frame.gui\"\ncomponent T inherits Control {\n";
		String where = files.dir.plus_file("t.gui");
		CHECK(_compile_error(header + "Content #c { #nope {} }\n}", where).find("'Content' has no node 'nope'") != -1);
		CHECK(_compile_error(header + "Content #c { #buttons { #nope {} } }\n}", where).find("'Content/buttons' has no node 'nope'") != -1);
		CHECK(_compile_error(header + "Content #c { #message { pressed: true } }\n}", where).find("'pressed' is not a property of Label") != -1);
		CHECK(_compile_error(header + "Content #c { txet: 1 }\n}", where).find("'txet' is not a property of VBoxContainer") != -1);
		CHECK(_compile_error(header + "Content #c { Button {} }\n}", where).find("'Content' has no @children slot") != -1);
		CHECK(_compile_error(header + "Content #c { @children }\n}", where).find("@children cannot be placed inside an instance of 'Content'") != -1);
		CHECK(_compile_error(header + "Frame #f { Label #title {} }\n}", where).find("already has a node named 'title'") != -1);
		CHECK(_compile_error(header + "Content #c { #message { Label #x {} } }\n}", where).empty()); // adding inside an inner node is fine
		CHECK(_compile_error(header + "Content #c { #message { autowrap: true } }\n}", where).empty());
	}

	TEST_CASE("[GUICompiler] import errors") {
		_CompositionFiles files;
		String where = files.dir.plus_file("t.gui");
		String err = _compile_error("@import: \"missing.gui\"\ncomponent T inherits Control {}", where);
		CHECK(err.find("t.gui:1:1: Cannot find imported file '" + files.dir.plus_file("missing.gui") + "'") != -1);

		CHECK(_compile_error("@import: \"broken.gui\"\ncomponent T inherits Control {}", where).find("In imported " + files.broken + ":2:3: Unknown class 'Nope'") != -1);
		CHECK(_compile_error("@import: \"cycle_a.gui\"\ncomponent T inherits Control {}", where).find("Import cycle: " + files.cycle_a + " -> " + files.cycle_b + " -> " + files.cycle_a) != -1);
		CHECK(_compile_error("@import: \"content.gui\"\ncomponent T inherits Content {}", where).find("cannot inherit the imported component 'Content'") != -1);
		CHECK(_compile_error("@import: \"label.gui\"\ncomponent T inherits Control {}", where).find("same name as an engine class") != -1);
		CHECK(_compile_error("@import: \"content.gui\"\n@import: \"content_copy.gui\"\ncomponent T inherits Control {}", where).find("is imported from both") != -1);
		CHECK(_compile_error("@import: \"content.gui\"\n@import: \"./content.gui\"\ncomponent T inherits Control { Content {} }", where).empty()); // same file twice
	}

	TEST_CASE("[GUISceneGenerator] instances, overrides, slot children and [editable]") {
		_CompositionFiles files;
		Ref<GUILoader> loader;
		loader.instance();
		String tscn = loader->compile_to_scene(FileAccess::get_file_as_string(files.dialog), files.dialog);
		REQUIRE_MESSAGE(!tscn.empty(), loader->get_last_error());
		CHECK(tscn.find("[ext_resource path=\"" + files.content + "\" type=\"PackedScene\" id=1]") != -1);
		CHECK(tscn.find("[node name=\"content\" parent=\".\" instance=ExtResource( 1 )]\nalignment = 1\n") != -1);
		CHECK(tscn.find("[node name=\"message\" parent=\"content\"]\ntext = \"Delete?\"\n") != -1);
		CHECK(tscn.find("[node name=\"ok\" parent=\"content/buttons\"]\ntext = \"Yes\"\n") != -1);
		CHECK(tscn.find("[connection signal=\"pressed\" from=\"content/buttons/ok\" to=\".\" method=\"hide\"]") != -1);
		CHECK(tscn.find("[editable path=\"content\"]") != -1);

		tscn = loader->compile_to_scene(FileAccess::get_file_as_string(files.page), files.page);
		REQUIRE_MESSAGE(!tscn.empty(), loader->get_last_error());
		CHECK(tscn.find("[node name=\"a\" type=\"Button\" parent=\"frame/box\" index=\"1\"]") != -1);
		CHECK(tscn.find("[node name=\"b\" type=\"Button\" parent=\"frame/box\" index=\"2\"]") != -1);
		CHECK(tscn.find("[connection signal=\"pressed\" from=\"frame/box/b\" to=\".\" method=\"hide\"]") != -1);
		CHECK(tscn.find("[editable path=\"frame\"]") != -1);
	}

	TEST_CASE("[GUILoader] composed components instance like edited scenes") {
		_CompositionFiles files;
		Ref<GUILoader> loader;
		loader.instance();
		uint64_t objects_before = ObjectDB::get_object_count();
		{
			Node *root = loader->load_file(files.dialog);
			REQUIRE_MESSAGE(root, loader->get_last_error());
			CHECK(root->get_class() == "PopupPanel");
			Node *content = root->get_node_or_null(NodePath("content"));
			REQUIRE(content);
			CHECK(content->get_filename() == files.content);
			CHECK(content->get_owner() == root);
			CHECK(root->is_editable_instance(content));
			CHECK(int(content->get("alignment")) == 1);
			CHECK(String(root->get_node(NodePath("content/message"))->get("text")) == "Delete?");
			Node *ok = root->get_node(NodePath("content/buttons/ok"));
			CHECK(String(ok->get("text")) == "Yes");
			List<Object::Connection> conns;
			ok->get_signal_connection_list("pressed", &conns);
			bool to_root = false;
			for (List<Object::Connection>::Element *E = conns.front(); E; E = E->next()) {
				to_root = to_root || (E->get().target == root && String(E->get().method) == "hide");
			}
			CHECK(to_root);
			memdelete(root);
		}
		{
			Node *root = loader->load_file(files.page);
			REQUIRE_MESSAGE(root, loader->get_last_error());
			Node *box = root->get_node(NodePath("frame/box"));
			REQUIRE(box->get_child_count() == 5);
			CHECK(String(box->get_child(0)->get_name()) == "title");
			CHECK(String(box->get_child(1)->get_name()) == "a");
			CHECK(String(box->get_child(2)->get_name()) == "b");
			CHECK(String(box->get_child(3)->get_name()) == GUI_SLOT_NODE_NAME);
			CHECK(String(box->get_child(4)->get_name()) == "footer");
			CHECK(box->get_child(1)->get_owner() == root);
			memdelete(root);
		}
		CHECK(ObjectDB::get_object_count() == objects_before); // imported scenes are released with their users
	}

	TEST_CASE("[GUILoader] a composed scene packs back into a PackedScene") {
		_CompositionFiles files;
		Ref<GUILoader> loader;
		loader.instance();
		Node *root = loader->load_file(files.dialog);
		REQUIRE_MESSAGE(root, loader->get_last_error());
		Ref<PackedScene> packed;
		packed.instance();
		REQUIRE(packed->pack(root) == OK);
		memdelete(root);
		Node *again = packed->instance();
		REQUIRE(again);
		CHECK(String(again->get_node(NodePath("content/message"))->get("text")) == "Delete?");
		CHECK(String(again->get_node(NodePath("content/buttons/ok"))->get("text")) == "Yes");
		memdelete(again);
	}

	TEST_CASE("[GUICompiler] override of a nested node explains the nesting that works") {
		_CompositionFiles files;
		String where = files.dir.plus_file("t.gui");
		String header = "@import: \"content.gui\"\ncomponent T inherits Control {\n";
		// 'ok' exists, but under #buttons.
		String err = _compile_error(header + "Content #c { #ok { text: \"x\" } }\n}", where);
		CHECK(err.find("'Content' has no node 'ok'") != -1);
		CHECK(err.find("nested at 'buttons/ok': write #buttons { #ok { ... } }") != -1);
		// A name that exists nowhere gets no hint.
		err = _compile_error(header + "Content #c { #zzz {} }\n}", where);
		CHECK(err.find("has no node 'zzz'") != -1);
		CHECK(err.find("nested at") == -1);
	}

	TEST_CASE("[GUILoader] loading leaves no temporary scene files behind") {
		String dir = OS::get_singleton()->get_cache_path();
		DirAccessRef da = DirAccess::open(dir);
		REQUIRE(da);
		auto count_temp = [&]() {
			int n = 0;
			da->list_dir_begin();
			for (String f = da->get_next(); !f.empty(); f = da->get_next()) {
				if (f.begins_with("godot_gui_")) {
					n++;
				}
			}
			da->list_dir_end();
			return n;
		};
		int before = count_temp();
		Ref<GUILoader> loader;
		loader.instance();
		Node *ok = loader->load_source("component A inherits Control { Label {} }");
		REQUIRE(ok);
		memdelete(ok);
		CHECK(loader->load_source("component A inherits Control { Nope {} }") == nullptr);
		CHECK(count_temp() == before);
	}

	// The demo project is real-world input: multi-level composition, slots, scripts. Everything in it must
	// compile and instance. (Skipped when the demos are not on disk, e.g. outside a source checkout.)
	TEST_CASE("[GUICompiler] every .gui in modules/declarative/demos compiles and instances") {
		String root = "res://modules/declarative/demos/ui"; // the doctests run from the repo root
		if (!DirAccess::exists(root)) {
			return;
		}
		Vector<String> files;
		Vector<String> stack;
		stack.push_back(root);
		while (!stack.empty()) {
			String dir = stack[stack.size() - 1];
			stack.resize(stack.size() - 1);
			DirAccessRef da = DirAccess::open(dir);
			REQUIRE(da);
			da->list_dir_begin();
			for (String f = da->get_next(); !f.empty(); f = da->get_next()) {
				if (f.begins_with(".")) {
					continue;
				}
				if (da->current_is_dir()) {
					stack.push_back(dir.plus_file(f));
				} else if (f.get_extension() == "gui") {
					files.push_back(dir.plus_file(f));
				}
			}
			da->list_dir_end();
		}
		CHECK(files.size() >= 15);

		Ref<GUILoader> loader;
		loader.instance();
		for (int i = 0; i < files.size(); i++) {
			GUIDocument doc;
			GUIError err;
			INFO(files[i]);
			CHECK_MESSAGE(_compile_file(files[i], doc, err) == OK, err.to_string());
			Node *node = loader->load_file(files[i]);
			CHECK_MESSAGE(node != nullptr, loader->get_last_error());
			if (node) {
				memdelete(node);
			}
		}

		// Structure of a composed component: Card's @children slot sits inside its #body.
		Node *profile = loader->load_file(root.plus_file("panels/profile_card.gui"));
		REQUIRE_MESSAGE(profile, loader->get_last_error());
		CHECK(String(profile->get_node(NodePath("card/body/title"))->get("text")) == "Player profile");
		CHECK(String(profile->get_node(NodePath("card/body/level/value"))->get("text")) == "42");
		Node *body = profile->get_node(NodePath("card/body"));
		// title, rule, 4 rows, actions, then the (empty) slot placeholder.
		CHECK(body->get_child_count() == 8);
		CHECK(String(body->get_child(2)->get_name()) == "level");
		CHECK(String(body->get_child(6)->get_name()) == "actions");
		memdelete(profile);

		// Three levels deep: Dashboard -> StatsPanel -> Card.
		Node *dash = loader->load_file(root.plus_file("showcases/dashboard.gui"));
		REQUIRE_MESSAGE(dash, loader->get_last_error());
		CHECK(String(dash->get_node(NodePath("columns/left/stats/card/body/title"))->get("text")) == "Character stats");
		CHECK(String(dash->get_node(NodePath("columns/left/session/body/ping/value"))->get("text")) == "23 ms");
		memdelete(dash);
	}
}

#endif // DOCTEST
