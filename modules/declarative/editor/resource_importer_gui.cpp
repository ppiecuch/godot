/**************************************************************************/
/*  resource_importer_gui.cpp                                             */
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

#include "resource_importer_gui.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/os/file_access.h"
#include "modules/declarative/gui_compiler.h"
#include "modules/declarative/gui_scene_generator.h"

String ResourceImporterGUI::get_importer_name() const {
	return "gui";
}

String ResourceImporterGUI::get_visible_name() const {
	return "GUI Component";
}

void ResourceImporterGUI::get_recognized_extensions(List<String> *p_extensions) const {
	p_extensions->push_back("gui");
}

String ResourceImporterGUI::get_save_extension() const {
	return "tscn";
}

String ResourceImporterGUI::get_resource_type() const {
	return "PackedScene";
}

int ResourceImporterGUI::get_preset_count() const {
	return 0;
}

String ResourceImporterGUI::get_preset_name(int p_idx) const {
	return String();
}

void ResourceImporterGUI::get_import_options(List<ImportOption> *r_options, int p_preset) const {
}

bool ResourceImporterGUI::get_option_visibility(const String &p_option, const Map<StringName, Variant> &p_options) const {
	return true;
}

Error ResourceImporterGUI::import(const String &p_source_file, const String &p_save_path, const Map<StringName, Variant> &p_options, List<String> *r_platform_variants, List<String> *r_gen_files, Variant *r_metadata) {
	Error err = OK;
	String source = FileAccess::get_file_as_string(p_source_file, &err);
	ERR_FAIL_COND_V_MSG(err != OK, ERR_CANT_OPEN, "Cannot open GUI file '" + p_source_file + "'.");

	GUIDocument doc;
	GUIError error;
	err = GUICompiler::compile(source, p_source_file, doc, error);
	ERR_FAIL_COND_V_MSG(err != OK, err, error.to_string());

	GUISceneGenerator gen;
	String tscn = gen.generate(doc);
	ERR_FAIL_COND_V(tscn.empty(), ERR_BUG);

	String save_path = p_save_path + "." + get_save_extension();
	FileAccessRef f = FileAccess::open(save_path, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(!f, ERR_CANT_CREATE, "Cannot write imported scene '" + save_path + "'.");
	f->store_string(tscn);

	if (r_metadata) {
		Dictionary meta;
		meta["component"] = doc.component.name;
		meta["inherits"] = doc.component.inherits;
		*r_metadata = meta;
	}
	return OK;
}

// --- Doctests ---
#ifdef DOCTEST

#include "core/io/resource_loader.h"
#include "core/os/dir_access.h"
#include "core/os/os.h"
#include "scene/main/node.h"
#include "scene/resources/packed_scene.h"

TEST_SUITE("declarative") {
	TEST_CASE("[ResourceImporterGUI] imports a .gui file as a loadable PackedScene") {
		String dir = OS::get_singleton()->get_cache_path();
		String source = dir.plus_file("godot_declarative_import.gui");
		String save_base = dir.plus_file("godot_declarative_import_out");
		{
			FileAccessRef f = FileAccess::open(source, FileAccess::WRITE);
			REQUIRE(f);
			f->store_string("component ConfirmContent inherits VBoxContainer {\n"
							"  Label #message { text: \"Are you sure?\" }\n"
							"  HBoxContainer #buttons {\n"
							"    Button #ok { text: \"OK\"\n pressed => root.hide() }\n"
							"  }\n"
							"}\n");
		}

		Ref<ResourceImporterGUI> importer;
		importer.instance();
		CHECK(importer->get_resource_type() == "PackedScene");
		Map<StringName, Variant> options;
		List<String> variants;
		Variant metadata;
		REQUIRE(importer->import(source, save_base, options, &variants, nullptr, &metadata) == OK);

		Dictionary meta = metadata;
		CHECK(String(meta["component"]) == "ConfirmContent");
		CHECK(String(meta["inherits"]) == "VBoxContainer");

		Ref<PackedScene> scene = ResourceLoader::load(save_base + ".tscn", "PackedScene", true);
		REQUIRE(scene.is_valid());
		Node *root = scene->instance();
		REQUIRE(root);
		CHECK(root->get_class() == "VBoxContainer");
		CHECK(String(root->get_name()) == "ConfirmContent");
		Node *message = root->get_node_or_null(NodePath("message"));
		REQUIRE(message);
		CHECK(String(message->get("text")) == "Are you sure?");
		Node *ok = root->get_node_or_null(NodePath("buttons/ok"));
		REQUIRE(ok);
		List<Object::Connection> conns;
		ok->get_signal_connection_list("pressed", &conns);
		CHECK(conns.size() == 1);
		memdelete(root);

		DirAccess::remove_file_or_error(source);
		DirAccess::remove_file_or_error(save_base + ".tscn");
	}

	TEST_CASE("[ResourceImporterGUI] invalid files fail the import") {
		String dir = OS::get_singleton()->get_cache_path();
		String source = dir.plus_file("godot_declarative_import_bad.gui");
		{
			FileAccessRef f = FileAccess::open(source, FileAccess::WRITE);
			REQUIRE(f);
			f->store_string("component Bad inherits Control {\n  Nope {}\n}\n");
		}
		Ref<ResourceImporterGUI> importer;
		importer.instance();
		Map<StringName, Variant> options;
		List<String> variants;
		String save_base = dir.plus_file("godot_declarative_import_bad_out");
		CHECK(importer->import(source, save_base, options, &variants) != OK);
		CHECK_FALSE(FileAccess::exists(save_base + ".tscn"));
		DirAccess::remove_file_or_error(source);
	}
}

#endif // DOCTEST
