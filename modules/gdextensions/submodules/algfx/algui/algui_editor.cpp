/**************************************************************************/
/*  algui_editor.cpp                                                      */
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

#include "algui_editor.h"

#ifdef TOOLS_ENABLED

#include "core/io/resource_saver.h"
#include "core/os/file_access.h"
#include "editor/plugins/script_editor_plugin.h"

#include "algui_script.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#endif

String ResourceImporterAlGuiScript::get_importer_name() const {
	return "algui_script";
}

String ResourceImporterAlGuiScript::get_visible_name() const {
	return "al_gui Resource Script";
}

void ResourceImporterAlGuiScript::get_recognized_extensions(List<String> *p_extensions) const {
	p_extensions->push_back("rc");
}

String ResourceImporterAlGuiScript::get_save_extension() const {
	return "res";
}

String ResourceImporterAlGuiScript::get_resource_type() const {
	return "AlGuiScript";
}

int ResourceImporterAlGuiScript::get_preset_count() const {
	return 0;
}

String ResourceImporterAlGuiScript::get_preset_name(int p_idx) const {
	return String();
}

void ResourceImporterAlGuiScript::get_import_options(List<ImportOption> *r_options, int p_preset) const {
}

bool ResourceImporterAlGuiScript::get_option_visibility(const String &p_option, const Map<StringName, Variant> &p_options) const {
	return true;
}

Error ResourceImporterAlGuiScript::import(const String &p_source_file, const String &p_save_path, const Map<StringName, Variant> &p_options,
		List<String> *r_platform_variants, List<String> *r_gen_files, Variant *r_metadata) {
	Error err = OK;
	String source = FileAccess::get_file_as_string(p_source_file, &err);
	ERR_FAIL_COND_V_MSG(err != OK, ERR_CANT_OPEN, "Cannot open resource script '" + p_source_file + "'.");

	int line = 0;
	String message;
	ERR_FAIL_COND_V_MSG(!AlGuiScript::check(source, p_source_file, line, message), ERR_PARSE_ERROR,
			p_source_file + ":" + itos(line) + ": " + message);

	Ref<AlGuiScript> script;
	script.instance();
	script->set_source(source);
	err = ResourceSaver::save(p_save_path + "." + get_save_extension(), script);
	ERR_FAIL_COND_V_MSG(err != OK, err, "Cannot save imported resource script.");

	if (r_metadata) {
		Dictionary meta;
		meta["dialogs"] = script->get_dialog_names();
		*r_metadata = meta;
	}
	return OK;
}

bool AlGuiEditorPlugin::validate_source(const String &p_text, const String &p_path, int &r_line, int &r_column, String &r_message) {
	r_column = 1;
	return AlGuiScript::check(p_text, p_path, r_line, r_message);
}

AlGuiEditorPlugin::AlGuiEditorPlugin(EditorNode *p_node) {
	// The Script editor outlives every editor plugin's use of it, so nothing is unregistered.
	ScriptEditor *script_editor = ScriptEditor::get_singleton();
	script_editor->register_text_source_extension("rc");
	script_editor->register_text_file_validator("rc", &AlGuiEditorPlugin::validate_source);
}

// --- Doctests ---
#ifdef DOCTEST

#include "core/io/resource_loader.h"
#include "core/os/dir_access.h"
#include "core/os/os.h"

TEST_SUITE("algfx algui") {
	TEST_CASE("[AlGuiEditorPlugin] validate_source reports the line and message") {
		int line = -1, column = -1;
		String message;
		CHECK(AlGuiEditorPlugin::validate_source("DIALOG d 0, 0, 100, 50\nBEGIN\n  PUSHBUTTON \"OK\", ID_OK, 8, 8\nEND\n",
				"res://a.rc", line, column, message));
		CHECK_FALSE(AlGuiEditorPlugin::validate_source("DIALOG d 0, 0, 100, 50\nBEGIN\n  NOSUCHCONTROL ID_X, 1, 1\nEND\n",
				"res://a.rc", line, column, message));
		CHECK(line == 3);
		CHECK(column > 0);
		CHECK_FALSE(message.empty());
		CHECK(message.find("res://") == -1); // the error bar shows the line itself
	}

	TEST_CASE("[ResourceImporterAlGuiScript] imports .rc as a loadable AlGuiScript; bad scripts fail") {
		String dir = OS::get_singleton()->get_cache_path();
		String source = dir.plus_file("godot_algui_import.rc");
		String save_base = dir.plus_file("godot_algui_import_out");
		{
			FileAccessRef f = FileAccess::open(source, FileAccess::WRITE);
			REQUIRE(f);
			f->store_string("// test\nDIALOG first 0, 0, 120, 60\nBEGIN\n  CHECKBOX \"&Mute\", ID_MUTE, 8, 8\nEND\n"
							"DIALOG second CENTER, CENTER, 80, 40\nBEGIN\nEND\n");
		}
		Ref<ResourceImporterAlGuiScript> importer;
		importer.instance();
		CHECK(importer->get_resource_type() == "AlGuiScript");
		Map<StringName, Variant> options;
		List<String> variants;
		Variant metadata;
		REQUIRE(importer->import(source, save_base, options, &variants, nullptr, &metadata) == OK);
		Dictionary meta = metadata;
		PoolStringArray dialogs = meta["dialogs"];
		REQUIRE(dialogs.size() == 2);
		CHECK(dialogs[0] == "first");
		CHECK(dialogs[1] == "second");

		Ref<AlGuiScript> script = ResourceLoader::load(save_base + ".res", "AlGuiScript", true);
		REQUIRE(script.is_valid());
		CHECK(script->get_source().find("ID_MUTE") != -1);
		CHECK(script->get_error().empty());
		DirAccess::remove_file_or_error(save_base + ".res");

		{
			FileAccessRef f = FileAccess::open(source, FileAccess::WRITE);
			REQUIRE(f);
			f->store_string("DIALOG bad 0, 0, 10, 10\nBEGIN\n  EDITTEXT ID_E, AUTO, 0\nEND\n");
		}
		_print_error_enabled = false;
		CHECK(importer->import(source, save_base, options, &variants) != OK);
		_print_error_enabled = true;
		CHECK_FALSE(FileAccess::exists(save_base + ".res"));
		DirAccess::remove_file_or_error(source);
	}
}

#endif // DOCTEST

#endif // TOOLS_ENABLED
