/**************************************************************************/
/*  gui_syntax_highlighter.cpp                                            */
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

#include "gui_syntax_highlighter.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/class_db.h"
#include "editor/editor_settings.h"

static bool _is_ident_start(CharType c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool _is_ident_char(CharType c) {
	return _is_ident_start(c) || (c >= '0' && c <= '9');
}

static bool _is_digit(CharType c) {
	return c >= '0' && c <= '9';
}

static bool _is_builtin_type(const String &p_word) {
	for (int i = 1; i < Variant::VARIANT_MAX; i++) { // skip NIL
		if (p_word == Variant::get_type_name(Variant::Type(i))) {
			return true;
		}
	}
	return false;
}

static void _push(Vector<GUISyntaxHighlighter::Span> &r_spans, int p_column, GUISyntaxHighlighter::Kind p_kind) {
	if (r_spans.size() && r_spans[r_spans.size() - 1].kind == p_kind) {
		return;
	}
	GUISyntaxHighlighter::Span span;
	span.column = p_column;
	span.kind = p_kind;
	r_spans.push_back(span);
}

Vector<GUISyntaxHighlighter::Span> GUISyntaxHighlighter::highlight_line(const String &p_line) {
	Vector<Span> spans;
	const int len = p_line.length();
	int i = 0;
	bool after_arrow = false; // inside "signal => target.method", method names follow a '.'

	while (i < len) {
		CharType c = p_line[i];

		if (c == '/' && i + 1 < len && p_line[i + 1] == '/') {
			_push(spans, i, KIND_COMMENT);
			break; // rest of line
		}

		if (c == '"') {
			_push(spans, i, KIND_STRING);
			i++;
			while (i < len && p_line[i] != '"') {
				i += (p_line[i] == '\\' && i + 1 < len) ? 2 : 1;
			}
			i++; // closing quote (or past the end for an unterminated string)
			continue;
		}

		if (c == '@' && i + 1 < len && _is_ident_start(p_line[i + 1])) {
			_push(spans, i, KIND_DIRECTIVE);
			i++;
			while (i < len && _is_ident_char(p_line[i])) {
				i++;
			}
			continue;
		}

		if (c == '#' && i + 1 < len && _is_ident_start(p_line[i + 1])) {
			_push(spans, i, KIND_NAME);
			i++;
			while (i < len && _is_ident_char(p_line[i])) {
				i++;
			}
			continue;
		}

		if (_is_digit(c) || (c == '-' && i + 1 < len && _is_digit(p_line[i + 1]))) {
			_push(spans, i, KIND_NUMBER);
			i++;
			while (i < len && (_is_digit(p_line[i]) || p_line[i] == '.')) {
				i++;
			}
			continue;
		}

		if (_is_ident_start(c)) {
			int start = i;
			while (i < len && _is_ident_char(p_line[i])) {
				i++;
			}
			String word = p_line.substr(start, i - start);

			// Look at the next non-space character to classify the word.
			int j = i;
			while (j < len && (p_line[j] == ' ' || p_line[j] == '\t')) {
				j++;
			}
			CharType next = j < len ? p_line[j] : 0;
			CharType prev = start > 0 ? p_line[start - 1] : 0;

			Kind kind = KIND_TEXT;
			if (word == "component" || word == "inherits" || word == "true" || word == "false") {
				kind = KIND_KEYWORD;
			} else if (prev == '.' && after_arrow) {
				kind = KIND_METHOD;
			} else if (next == ':') {
				kind = KIND_PROPERTY;
			} else if (ClassDB::class_exists(word) || _is_builtin_type(word)) {
				kind = KIND_TYPE;
			} else if (next == '{') {
				kind = KIND_NAME; // override block: name { ... }
			}
			_push(spans, start, kind);
			continue;
		}

		if (c == '=' && i + 1 < len && p_line[i + 1] == '>') {
			_push(spans, i, KIND_SYMBOL);
			after_arrow = true;
			i += 2;
			continue;
		}

		if (c == ' ' || c == '\t') {
			i++; // whitespace keeps the current color
			continue;
		}

		_push(spans, i, KIND_SYMBOL);
		i++;
	}
	return spans;
}

SyntaxHighlighter *GUISyntaxHighlighter::create() {
	return memnew(GUISyntaxHighlighter);
}

void GUISyntaxHighlighter::_update_cache() {
	colors[KIND_TEXT] = EDITOR_GET("text_editor/highlighting/text_color");
	colors[KIND_COMMENT] = EDITOR_GET("text_editor/highlighting/comment_color");
	colors[KIND_STRING] = EDITOR_GET("text_editor/highlighting/string_color");
	colors[KIND_NUMBER] = EDITOR_GET("text_editor/highlighting/number_color");
	colors[KIND_KEYWORD] = EDITOR_GET("text_editor/highlighting/keyword_color");
	colors[KIND_DIRECTIVE] = EDITOR_GET("text_editor/highlighting/control_flow_keyword_color");
	colors[KIND_TYPE] = EDITOR_GET("text_editor/highlighting/engine_type_color");
	colors[KIND_NAME] = EDITOR_GET("text_editor/highlighting/function_color");
	colors[KIND_PROPERTY] = EDITOR_GET("text_editor/highlighting/member_variable_color");
	colors[KIND_METHOD] = EDITOR_GET("text_editor/highlighting/function_color");
	colors[KIND_SYMBOL] = EDITOR_GET("text_editor/highlighting/symbol_color");
}

Map<int, TextEdit::HighlighterInfo> GUISyntaxHighlighter::_get_line_syntax_highlighting(int p_line) {
	Map<int, TextEdit::HighlighterInfo> result;
	Vector<Span> spans = highlight_line(text_editor->get_line(p_line));
	for (int i = 0; i < spans.size(); i++) {
		TextEdit::HighlighterInfo info;
		info.color = colors[spans[i].kind];
		result[spans[i].column] = info;
	}
	return result;
}

String GUISyntaxHighlighter::get_name() const {
	return "GUI";
}

List<String> GUISyntaxHighlighter::get_supported_languages() {
	List<String> languages;
	languages.push_back("gui"); // file extension, matched for text files
	return languages;
}

// --- Doctests ---
#ifdef DOCTEST

static GUISyntaxHighlighter::Kind _kind_at(const Vector<GUISyntaxHighlighter::Span> &p_spans, int p_column) {
	GUISyntaxHighlighter::Kind kind = GUISyntaxHighlighter::KIND_TEXT;
	for (int i = 0; i < p_spans.size() && p_spans[i].column <= p_column; i++) {
		kind = p_spans[i].kind;
	}
	return kind;
}

TEST_SUITE("declarative") {
	TEST_CASE("[GUISyntaxHighlighter] component header") {
		String line = "component Dialog inherits PanelContainer {";
		Vector<GUISyntaxHighlighter::Span> spans = GUISyntaxHighlighter::highlight_line(line);
		CHECK(_kind_at(spans, 0) == GUISyntaxHighlighter::KIND_KEYWORD);
		CHECK(_kind_at(spans, line.find("inherits")) == GUISyntaxHighlighter::KIND_KEYWORD);
		CHECK(_kind_at(spans, line.find("PanelContainer")) == GUISyntaxHighlighter::KIND_TYPE);
		CHECK(_kind_at(spans, line.find("{")) == GUISyntaxHighlighter::KIND_SYMBOL);
	}

	TEST_CASE("[GUISyntaxHighlighter] nodes, properties, strings, numbers, comments") {
		String line = "  Button #ok { text: \"O//K\"  rect_min_size: Vector2(-4, 2.5) } // tail";
		Vector<GUISyntaxHighlighter::Span> spans = GUISyntaxHighlighter::highlight_line(line);
		CHECK(_kind_at(spans, line.find("Button")) == GUISyntaxHighlighter::KIND_TYPE);
		CHECK(_kind_at(spans, line.find("#ok")) == GUISyntaxHighlighter::KIND_NAME);
		CHECK(_kind_at(spans, line.find("text")) == GUISyntaxHighlighter::KIND_PROPERTY);
		CHECK(_kind_at(spans, line.find("O//K")) == GUISyntaxHighlighter::KIND_STRING);
		CHECK(_kind_at(spans, line.find("rect_min_size")) == GUISyntaxHighlighter::KIND_PROPERTY);
		CHECK(_kind_at(spans, line.find("Vector2")) == GUISyntaxHighlighter::KIND_TYPE);
		CHECK(_kind_at(spans, line.find("-4")) == GUISyntaxHighlighter::KIND_NUMBER);
		CHECK(_kind_at(spans, line.find("2.5")) == GUISyntaxHighlighter::KIND_NUMBER);
		CHECK(_kind_at(spans, line.find("// tail")) == GUISyntaxHighlighter::KIND_COMMENT);
		CHECK(_kind_at(spans, line.length() - 1) == GUISyntaxHighlighter::KIND_COMMENT);
	}

	TEST_CASE("[GUISyntaxHighlighter] directives, connections and override blocks") {
		Vector<GUISyntaxHighlighter::Span> spans = GUISyntaxHighlighter::highlight_line("@import: \"res://a.gui\"");
		CHECK(_kind_at(spans, 0) == GUISyntaxHighlighter::KIND_DIRECTIVE);
		CHECK(_kind_at(spans, 10) == GUISyntaxHighlighter::KIND_STRING);

		String line = "pressed => root.hide()";
		spans = GUISyntaxHighlighter::highlight_line(line);
		CHECK(_kind_at(spans, 0) == GUISyntaxHighlighter::KIND_TEXT);
		CHECK(_kind_at(spans, line.find("=>")) == GUISyntaxHighlighter::KIND_SYMBOL);
		CHECK(_kind_at(spans, line.find("hide")) == GUISyntaxHighlighter::KIND_METHOD);

		line = "  message { text: \"x\" }";
		spans = GUISyntaxHighlighter::highlight_line(line);
		CHECK(_kind_at(spans, line.find("message")) == GUISyntaxHighlighter::KIND_NAME);
	}

	TEST_CASE("[GUISyntaxHighlighter] unterminated string and empty line do not crash") {
		CHECK(GUISyntaxHighlighter::highlight_line("").size() == 0);
		Vector<GUISyntaxHighlighter::Span> spans = GUISyntaxHighlighter::highlight_line("text: \"abc\\");
		CHECK(spans[spans.size() - 1].kind == GUISyntaxHighlighter::KIND_STRING);
	}
}

#endif // DOCTEST
