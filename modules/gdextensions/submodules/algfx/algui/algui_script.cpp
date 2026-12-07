/**************************************************************************/
/*  algui_script.cpp                                                      */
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

#include "algui_script.h"

#include "al_gfx/al_gui_host.h"

void AlGuiScript::set_source(const String &p_source) {
	source = p_source;
	emit_changed();
}

String AlGuiScript::get_source() const {
	return source;
}

PoolStringArray AlGuiScript::scan_dialog_names(const String &p_text) {
	PoolStringArray names;
	Vector<String> lines = p_text.split("\n");
	bool in_block_comment = false;
	for (int i = 0; i < lines.size(); i++) {
		String l = lines[i];
		if (in_block_comment) {
			int e = l.find("*/");
			if (e < 0) {
				continue;
			}
			l = l.substr(e + 2, l.length());
			in_block_comment = false;
		}
		int b = l.find("/*");
		if (b >= 0 && l.find("*/", b) < 0) {
			in_block_comment = true;
			l = l.substr(0, b);
		}
		int c = l.find("//");
		if (c >= 0) {
			l = l.substr(0, c);
		}
		Vector<String> words = l.strip_edges().split_spaces();
		if (words.size() >= 2 && words[0].to_upper() == "DIALOG") {
			names.push_back(words[1]);
		}
	}
	return names;
}

PoolStringArray AlGuiScript::get_dialog_names() const {
	return scan_dialog_names(source);
}

bool AlGuiScript::check(const String &p_text, const String &p_name, int &r_line, String &r_message) {
	r_line = 0;
	r_message = String();
	// only parses: any theme of the build will do (a host always names one)
	ALGUI_HOST *h = algui_theme_count() > 0 ? algui_host_create(64, 64, algui_theme_name(0)) : nullptr;
	ERR_FAIL_COND_V_MSG(!h, false, "al_gui: cannot create a host.");
	CharString text = p_text.utf8();
	CharString name = p_name.utf8();
	const bool ok = algui_host_load_script(h, text.get_data(), name.get_data()) != 0;
	if (!ok) {
		// "name:line: message"
		String err = String::utf8(algui_host_error());
		String prefix = p_name + ":";
		if (err.begins_with(prefix)) {
			String rest = err.substr(prefix.length(), err.length());
			int colon = rest.find(":");
			if (colon > 0 && rest.substr(0, colon).is_valid_integer()) {
				r_line = rest.substr(0, colon).to_int();
				rest = rest.substr(colon + 1, rest.length());
			}
			r_message = rest.strip_edges();
		} else {
			r_message = err;
		}
	}
	algui_host_destroy(h);
	return ok;
}

String AlGuiScript::get_error() const {
	int line = 0;
	String message;
	if (check(source, get_path().empty() ? String("script") : get_path(), line, message)) {
		return String();
	}
	return line > 0 ? itos(line) + ": " + message : message;
}

void AlGuiScript::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_source", "source"), &AlGuiScript::set_source);
	ClassDB::bind_method(D_METHOD("get_source"), &AlGuiScript::get_source);
	ClassDB::bind_method(D_METHOD("get_dialog_names"), &AlGuiScript::get_dialog_names);
	ClassDB::bind_method(D_METHOD("get_error"), &AlGuiScript::get_error);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "source", PROPERTY_HINT_MULTILINE_TEXT), "set_source", "get_source");
}
