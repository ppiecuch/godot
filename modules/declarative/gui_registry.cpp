/**************************************************************************/
/*  gui_registry.cpp                                                      */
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

#include "gui_registry.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/io/resource_importer.h"
#include "core/io/resource_loader.h"
#include "core/os/dir_access.h"
#include "core/os/file_access.h"
#include "core/os/os.h"
#include "core/project_settings.h"
#include "gui_loader.h"
#include "gui_tokenizer.h"
#include "scene/gui/popup.h"
#include "scene/main/scene_tree.h"
#include "scene/main/viewport.h"

GUIRegistry *GUIRegistry::singleton = nullptr;

String GUIRegistry::read_component_name(const String &p_source) {
	GUITokenizer tokenizer;
	if (tokenizer.tokenize(p_source) != OK) {
		return String();
	}
	for (int i = 0; i + 1 < tokenizer.get_token_count(); i++) {
		if (tokenizer.get_token(i).type == GUITokenizer::TK_COMPONENT && tokenizer.get_token(i + 1).type == GUITokenizer::TK_IDENTIFIER) {
			return tokenizer.get_token(i + 1).value;
		}
	}
	return String();
}

void GUIRegistry::_register(const String &p_name, const String &p_path) {
	if (p_name.empty()) {
		return;
	}
	Map<String, String>::Element *E = components.find(p_name);
	if (E && E->get() != p_path) {
		WARN_PRINT("GUI component '" + p_name + "' is defined in both '" + E->get() + "' and '" + p_path + "'; using the first.");
		return;
	}
	components[p_name] = p_path;
}

void GUIRegistry::_scan_dir(const String &p_dir) {
	DirAccessRef da = DirAccess::open(p_dir);
	if (!da) {
		return;
	}
	if (da->file_exists(".gdignore")) {
		return;
	}
	Vector<String> dirs;
	da->list_dir_begin();
	for (String file = da->get_next(); !file.empty(); file = da->get_next()) {
		if (file.begins_with(".")) {
			continue; // ".", "..", ".import" and other hidden entries
		}
		String path = p_dir.plus_file(file);
		if (da->current_is_dir()) {
			dirs.push_back(path);
		} else if (file.ends_with(".gui.import")) {
			String source = path.get_basename(); // strip ".import"
			Dictionary meta = ResourceFormatImporter::get_singleton()->get_resource_metadata(source);
			_register(meta.get("component", String()), source);
		} else if (file.get_extension() == "gui" && !da->file_exists(file + ".import")) {
			_register(read_component_name(FileAccess::get_file_as_string(path)), path);
		}
	}
	da->list_dir_end();
	dirs.sort();
	for (int i = 0; i < dirs.size(); i++) {
		_scan_dir(dirs[i]);
	}
}

void GUIRegistry::_ensure_scanned() {
	if (scanned) {
		return;
	}
	scanned = true;
	components.clear();
	PoolStringArray paths = GLOBAL_GET("gui/search_paths");
	for (int i = 0; i < paths.size(); i++) {
		_scan_dir(paths[i]);
	}
}

String GUIRegistry::_resolve(const String &p_name_or_path) {
	if (p_name_or_path.find("://") != -1 || p_name_or_path.begins_with("/") || p_name_or_path.ends_with(".gui")) {
		return p_name_or_path;
	}
	_ensure_scanned();
	const Map<String, String>::Element *E = components.find(p_name_or_path);
	return E ? E->get() : String();
}

bool GUIRegistry::apply_params(Node *p_root, const Dictionary &p_params, String &r_error) {
	ERR_FAIL_NULL_V(p_root, false);
	const Variant *key = nullptr;
	while ((key = p_params.next(key))) {
		String k = *key;
		Node *target = p_root;
		Vector<StringName> property;
		if (k.find(":") == -1) {
			property.push_back(k);
		} else {
			NodePath np(k);
			property = np.get_subnames();
			String node_path = k.get_slice(":", 0);
			if (!node_path.empty()) {
				target = p_root->get_node_or_null(NodePath(node_path));
				if (!target) {
					r_error = "No node '" + node_path + "' in '" + String(p_root->get_name()) + "' (param '" + k + "').";
					return false;
				}
			}
		}
		if (property.empty()) {
			r_error = "Missing property name in param '" + k + "'.";
			return false;
		}
		bool valid = false;
		target->set_indexed(property, p_params[*key], &valid);
		if (!valid) {
			r_error = "Cannot set '" + k + "': no such property on " + target->get_class() + ".";
			return false;
		}
	}
	return true;
}

Popup *GUIRegistry::make_popup(Node *p_content, const String &p_wrapper_class, String &r_error) {
	ERR_FAIL_NULL_V(p_content, nullptr);
	Popup *popup = Object::cast_to<Popup>(p_content);
	if (!popup) {
		String wrapper = p_wrapper_class.empty() ? String("PopupPanel") : p_wrapper_class;
		if (!ClassDB::class_exists(wrapper) || !ClassDB::is_parent_class(wrapper, "Popup") || !ClassDB::can_instance(wrapper)) {
			r_error = "Wrapper class '" + wrapper + "' is not an instanceable Popup class.";
			memdelete(p_content);
			return nullptr;
		}
		popup = Object::cast_to<Popup>(ClassDB::instance(wrapper));
		popup->add_child(p_content);
	}
	// Dialogs are fire-and-forget: free once closed.
	popup->connect("popup_hide", popup, "queue_free", varray(), Object::CONNECT_ONESHOT | Object::CONNECT_DEFERRED);
	return popup;
}

void GUIRegistry::_refit_popup(int64_t p_instance_id) {
	Popup *popup = Object::cast_to<Popup>(ObjectDB::get_instance(p_instance_id));
	if (!popup || !popup->is_visible()) {
		return; // already closed
	}
	Size2 size = popup->get_combined_minimum_size();
	Size2 window = popup->get_viewport_rect().size;
	size = Size2(MIN(size.width, window.width), MIN(size.height, window.height));
	popup->set_size(size);
	popup->set_position(((window - size * popup->get_scale()) / 2.0).floor());
}

Ref<PackedScene> GUIRegistry::get_scene(const String &p_name_or_path) {
	String path = _resolve(p_name_or_path);
	ERR_FAIL_COND_V_MSG(path.empty(), Ref<PackedScene>(), "Unknown GUI component '" + p_name_or_path + "'.");
	// Imported files load their built scene; others are compiled by ResourceFormatLoaderGUI.
	Ref<PackedScene> scene = ResourceLoader::load(path, "PackedScene");
	ERR_FAIL_COND_V_MSG(scene.is_null(), scene, "Cannot load GUI component '" + path + "'.");
	return scene;
}

Node *GUIRegistry::instance(const String &p_name_or_path, const Dictionary &p_params) {
	Ref<PackedScene> scene = get_scene(p_name_or_path);
	if (scene.is_null()) {
		return nullptr;
	}
	Node *root = scene->instance();
	ERR_FAIL_NULL_V(root, nullptr);
	String error;
	if (!apply_params(root, p_params, error)) {
		ERR_PRINT(error);
	}
	return root;
}

Node *GUIRegistry::popup(const String &p_name_or_path, const Dictionary &p_params, const String &p_wrapper_class, Node *p_parent) {
	Node *parent = p_parent;
	if (!parent) {
		SceneTree *tree = Object::cast_to<SceneTree>(OS::get_singleton()->get_main_loop());
		ERR_FAIL_NULL_V_MSG(tree, nullptr, "GUI.popup() needs a parent node or a running SceneTree.");
		parent = tree->get_current_scene() ? tree->get_current_scene() : (Node *)tree->get_root();
	}
	ERR_FAIL_COND_V_MSG(!parent->is_inside_tree(), nullptr, "GUI.popup(): the parent node must be inside the scene tree.");

	Node *content = instance(p_name_or_path, p_params);
	if (!content) {
		return nullptr;
	}
	String error;
	Popup *popup = make_popup(content, p_wrapper_class, error);
	ERR_FAIL_NULL_V_MSG(popup, nullptr, error);
	parent->add_child(popup);
	popup->popup_centered();
	// Content such as wrapping labels only knows its real height once laid out: refit on the next frame.
	call_deferred("_refit_popup", (int64_t)popup->get_instance_id());
	return popup;
}

bool GUIRegistry::has(const String &p_name) {
	_ensure_scanned();
	return components.has(p_name);
}

String GUIRegistry::get_path(const String &p_name) {
	_ensure_scanned();
	const Map<String, String>::Element *E = components.find(p_name);
	return E ? E->get() : String();
}

PoolStringArray GUIRegistry::list() {
	_ensure_scanned();
	PoolStringArray names;
	for (const Map<String, String>::Element *E = components.front(); E; E = E->next()) {
		names.push_back(E->key());
	}
	return names;
}

void GUIRegistry::refresh() {
	scanned = false;
	components.clear();
}

void GUIRegistry::_bind_methods() {
	ClassDB::bind_method(D_METHOD("_refit_popup", "instance_id"), &GUIRegistry::_refit_popup);
	ClassDB::bind_method(D_METHOD("instance", "name_or_path", "params"), &GUIRegistry::instance, DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("popup", "name_or_path", "params", "wrapper_class", "parent"), &GUIRegistry::popup, DEFVAL(Dictionary()), DEFVAL("PopupPanel"), DEFVAL(Variant()));
	ClassDB::bind_method(D_METHOD("get_scene", "name_or_path"), &GUIRegistry::get_scene);
	ClassDB::bind_method(D_METHOD("has", "name"), &GUIRegistry::has);
	ClassDB::bind_method(D_METHOD("get_path", "name"), &GUIRegistry::get_path);
	ClassDB::bind_method(D_METHOD("list"), &GUIRegistry::list);
	ClassDB::bind_method(D_METHOD("refresh"), &GUIRegistry::refresh);
}

GUIRegistry::GUIRegistry() {
	if (!singleton) {
		singleton = this; // later instances (tests) leave the engine singleton alone
	}
	scanned = false;
}

GUIRegistry::~GUIRegistry() {
	if (singleton == this) {
		singleton = nullptr;
	}
}

// --- Doctests ---
#ifdef DOCTEST

#include "gui_parser.h"
#include "gui_scene_generator.h"
#include "scene/gui/dialogs.h"
#include "scene/gui/label.h"

static void _write_file(const String &p_path, const String &p_text) {
	FileAccessRef f = FileAccess::open(p_path, FileAccess::WRITE);
	REQUIRE(f);
	f->store_string(p_text);
}

TEST_SUITE("declarative") {
	TEST_CASE("[GUIRegistry] read_component_name") {
		CHECK(GUIRegistry::read_component_name("// c\n@script: \"res://a.gd\"\ncomponent Foo inherits Control {}\n") == "Foo");
		CHECK(GUIRegistry::read_component_name("") == "");
		CHECK(GUIRegistry::read_component_name("component {") == "");
	}

	TEST_CASE("[GUIRegistry] apply_params sets root, inner and indexed properties") {
		Ref<GUILoader> loader;
		loader.instance();
		Node *root = loader->load_source("component Box inherits VBoxContainer {\n  HBoxContainer #row { Label #msg { text: \"a\" } }\n}\n");
		REQUIRE(root);

		Dictionary params;
		params["visible"] = false;
		params["row/msg:text"] = "hello";
		params[":rect_min_size"] = Vector2(10, 20);
		params["row/msg:modulate:a"] = 0.5;
		String error;
		CHECK(GUIRegistry::apply_params(root, params, error));
		CHECK(error.empty());
		CHECK_FALSE(bool(root->get("visible")));
		CHECK(Vector2(root->get("rect_min_size")) == Vector2(10, 20));
		Node *msg = root->get_node(NodePath("row/msg"));
		CHECK(String(msg->get("text")) == "hello");
		CHECK(Color(msg->get("modulate")).a == doctest::Approx(0.5));

		Dictionary bad_node;
		bad_node["nope/msg:text"] = "x";
		CHECK_FALSE(GUIRegistry::apply_params(root, bad_node, error));
		CHECK(error.find("nope/msg") != -1);

		Dictionary bad_prop;
		bad_prop["row/msg:txet"] = "x";
		CHECK_FALSE(GUIRegistry::apply_params(root, bad_prop, error));
		CHECK(error.find("txet") != -1);

		memdelete(root);
	}

	TEST_CASE("[GUIRegistry] make_popup uses Popup roots and wraps other content") {
		String error;
		PopupPanel *panel = memnew(PopupPanel);
		Popup *p = GUIRegistry::make_popup(panel, "PopupPanel", error);
		CHECK(p == panel);
		CHECK(p->is_connected("popup_hide", p, "queue_free"));
		memdelete(p);

		Label *label = memnew(Label);
		p = GUIRegistry::make_popup(label, "", error);
		REQUIRE(p);
		CHECK(p->get_class() == "PopupPanel");
		CHECK(label->get_parent() == p);
		memdelete(p);

		label = memnew(Label);
		p = GUIRegistry::make_popup(label, "AcceptDialog", error);
		REQUIRE(p);
		CHECK(Object::cast_to<AcceptDialog>(p) != nullptr);
		CHECK(label->get_parent() == p);
		memdelete(p);

		uint64_t objects_before = ObjectDB::get_object_count();
		label = memnew(Label);
		CHECK(GUIRegistry::make_popup(label, "Label", error) == nullptr);
		CHECK(error.find("Label") != -1);
		CHECK(ObjectDB::get_object_count() == objects_before); // content freed on error
	}

	TEST_CASE("[GUIRegistry] finds imported and plain components, instances them with params") {
		String dir = OS::get_singleton()->get_cache_path().plus_file("godot_declarative_registry");
		DirAccessRef da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
		da->make_dir_recursive(dir.plus_file("sub"));

		// Plain (not imported) component, compiled at runtime.
		_write_file(dir.plus_file("plain.gui"), "component Plain inherits VBoxContainer {\n  Label #msg { text: \"plain\" }\n}\n");
		// Imported component: the .import metadata names it and points at the built scene.
		// The scene says "imported" while the source says "source", proving which one is used.
		_write_file(dir.plus_file("sub/fancy.gui"), "component Fancy inherits VBoxContainer {\n  Label #msg { text: \"source\" }\n}\n");
		{
			GUITokenizer tk;
			GUIParser parser;
			GUIDocument doc;
			REQUIRE(tk.tokenize("component Fancy inherits VBoxContainer {\n  Label #msg { text: \"imported\" }\n}\n") == OK);
			REQUIRE(parser.parse(tk.get_tokens(), doc) == OK);
			GUISceneGenerator gen;
			_write_file(dir.plus_file("sub/fancy_built.tscn"), gen.generate(doc));
		}
		_write_file(dir.plus_file("sub/fancy.gui.import"), "[remap]\n\nimporter=\"gui\"\ntype=\"PackedScene\"\npath=\"" + dir.plus_file("sub/fancy_built.tscn") + "\"\nmetadata={\n\"component\": \"Fancy\",\n\"inherits\": \"VBoxContainer\"\n}\n");

		Variant old_paths = ProjectSettings::get_singleton()->get("gui/search_paths");
		PoolStringArray paths;
		paths.push_back(dir);
		ProjectSettings::get_singleton()->set("gui/search_paths", paths);

		GUIRegistry *registry = memnew(GUIRegistry);
		CHECK(registry->has("Plain"));
		CHECK(registry->has("Fancy"));
		CHECK_FALSE(registry->has("Missing"));
		CHECK(registry->list().size() == 2);
		CHECK(registry->get_path("Fancy") == dir.plus_file("sub/fancy.gui"));

		Node *fancy = registry->instance("Fancy");
		REQUIRE(fancy);
		CHECK(String(fancy->get_node(NodePath("msg"))->get("text")) == "imported");
		memdelete(fancy);

		Dictionary params;
		params["msg:text"] = "hi";
		Node *plain = registry->instance("Plain", params);
		REQUIRE(plain);
		CHECK(plain->get_class() == "VBoxContainer");
		CHECK(String(plain->get_node(NodePath("msg"))->get("text")) == "hi");
		memdelete(plain);

		// By path, without the registry.
		plain = registry->instance(dir.plus_file("plain.gui"));
		REQUIRE(plain);
		memdelete(plain);

		CHECK(registry->get_scene("Missing").is_null());

		// refresh() picks up new files.
		_write_file(dir.plus_file("late.gui"), "component Late inherits Control {}\n");
		CHECK_FALSE(registry->has("Late"));
		registry->refresh();
		CHECK(registry->has("Late"));

		memdelete(registry);
		ProjectSettings::get_singleton()->set("gui/search_paths", old_paths);
		da->remove(dir.plus_file("late.gui"));
		da->remove(dir.plus_file("plain.gui"));
		da->remove(dir.plus_file("sub/fancy.gui"));
		da->remove(dir.plus_file("sub/fancy.gui.import"));
		da->remove(dir.plus_file("sub/fancy_built.tscn"));
		da->remove(dir.plus_file("sub"));
		da->remove(dir);
	}

	// Regression: an autowrap Label laid out at width ~0 kept its huge wrapped height (one character per line)
	// because resizing never told the container; the layout looked broken until the window was resized.
	TEST_CASE("[Label] autowrap recomputes its minimum height when resized") {
		// There is no SceneTree under doctest, so deliver NOTIFICATION_RESIZED by hand, as a tree would.
		Label *label = memnew(Label);
		label->set_text("A long label that wraps onto several lines when the panel is narrow, as a Label with autowrap does.");
		label->set_autowrap(true);

		label->set_size(Size2(20, 10));
		label->notification(Control::NOTIFICATION_RESIZED);
		float narrow = label->get_minimum_size().height;
		CHECK(narrow > 100); // wrapped at ~one character per line

		label->set_size(Size2(600, 10));
		label->notification(Control::NOTIFICATION_RESIZED);
		float wide = label->get_minimum_size().height;
		CHECK(wide < narrow / 4);
		CHECK(wide < 40); // fits on one or two lines

		// And back again: the cached minimum size follows every resize.
		label->set_size(Size2(20, 10));
		label->notification(Control::NOTIFICATION_RESIZED);
		CHECK(label->get_minimum_size().height == doctest::Approx(narrow));
		memdelete(label);
	}
}

#endif // DOCTEST
