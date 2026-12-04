/**************************************************************************/
/*  gui_parser.h                                                          */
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

#ifndef GUI_PARSER_H
#define GUI_PARSER_H

#include "core/map.h"
#include "gui_document.h"
#include "gui_tokenizer.h"

// Builds a GUIDocument from a token stream and checks everything that can be
// checked without the engine: syntax, unique sibling names, resolvable signal
// targets, a single @children slot. Class/property/signal existence is checked
// later by GUIValidator.
class GUIParser {
	typedef GUITokenizer::Token Token;
	typedef GUITokenizer::TokenType TokenType;
	typedef Map<String, Vector<String>> NamePathMap; // node name -> paths with that name

	const Vector<Token> *tokens;
	int pos;
	GUIError error;

	// Token stream helpers.
	const Token &_current() const { return _peek(0); }
	const Token &_peek(int p_offset) const;
	const Token &_previous() const { return tokens->get(pos - 1); }
	bool _at_end() const { return _current().type == GUITokenizer::TK_EOF; }
	bool _check(TokenType p_type) const { return _current().type == p_type; }
	bool _match(TokenType p_type);
	bool _expect(TokenType p_type, const String &p_context);
	void _skip_newlines();
	Error _error(const String &p_message); // at the current token
	Error _error_at(int p_line, int p_column, const String &p_message);

	// Syntax.
	Error _parse_directives(GUIDocument &r_doc);
	Error _parse_script_directive(GUIComponent &r_comp);
	Error _parse_component(GUIComponent &r_comp);
	Error _parse_node(GUINode &r_node, bool &r_slot_seen);
	Error _parse_override(GUINode &r_node, bool &r_slot_seen);
	Error _parse_body(GUINode &r_node, GUIComponent *r_comp, bool &r_slot_seen);
	Error _parse_property_assignment(GUINode &r_node);
	Error _parse_signal_connection(GUINode &r_node);
	Error _parse_literal(Variant &r_value, const String &p_context);
	Error _parse_constructor(Variant &r_value);

	// Semantic pass.
	Error _assign_child_names(GUINode &r_node);
	void _collect_paths(const GUINode &p_node, const String &p_path, NamePathMap &r_map) const;
	Error _resolve_connections(GUINode &r_node, const String &p_path, const String &p_parent_path, const NamePathMap &p_map);

public:
	GUIParser() :
			tokens(nullptr), pos(0) {}

	// p_tokens must come from a successful GUITokenizer::tokenize() (ends with TK_EOF).
	Error parse(const Vector<Token> &p_tokens, GUIDocument &r_document);

	// "message at line L:C"
	String get_error() const { return error.to_string(); }
	const GUIError &get_error_info() const { return error; }

	// Joins a node path segment onto a parent path ("." is the component root).
	static String join_path(const String &p_parent, const String &p_name) {
		return p_parent == "." ? p_name : p_parent + "/" + p_name;
	}
};

#endif // GUI_PARSER_H
