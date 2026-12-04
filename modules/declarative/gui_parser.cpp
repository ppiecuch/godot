/**************************************************************************/
/*  gui_parser.cpp                                                        */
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

#include "gui_parser.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

#include "core/set.h"
#include "core/variant_parser.h"

// Messages for syntax that existed in earlier versions of the language.
#define GUI_MSG_REMOVED_PROPERTY "'property' declarations were removed: declare 'export var <name>' in the component's @script"
#define GUI_MSG_REMOVED_SIGNAL "'signal' declarations were removed: declare the signal in the component's @script"
#define GUI_MSG_REMOVED_BINDING "Bindings were removed: use a literal value, or update the property from the component's @script"
#define GUI_MSG_REMOVED_TARGET "'@target' was removed: a .gui file always describes one component"

// --- Token stream helpers ---

const GUITokenizer::Token &GUIParser::_peek(int p_offset) const {
	int idx = pos + p_offset;
	if (idx >= tokens->size()) {
		return tokens->get(tokens->size() - 1); // EOF
	}
	return tokens->get(idx);
}

bool GUIParser::_match(TokenType p_type) {
	if (!_at_end() && _check(p_type)) {
		pos++;
		return true;
	}
	return false;
}

bool GUIParser::_expect(TokenType p_type, const String &p_context) {
	if (_at_end() || !_check(p_type)) {
		const Token &tk = _current();
		_error("Expected " + GUITokenizer::token_type_name(p_type) + " in " + p_context + ", got " +
				GUITokenizer::token_type_name(tk.type) + " ('" + tk.value + "')");
		return false;
	}
	pos++;
	return true;
}

void GUIParser::_skip_newlines() {
	while (_check(GUITokenizer::TK_NEWLINE)) {
		pos++;
	}
}

Error GUIParser::_error(const String &p_message) {
	return _error_at(_current().line, _current().column, p_message);
}

Error GUIParser::_error_at(int p_line, int p_column, const String &p_message) {
	error.set(p_message, p_line, p_column);
	return ERR_PARSE_ERROR;
}

static Variant _number_to_variant(const String &p_text, bool p_negate) {
	if (p_text.find(".") != -1) {
		double v = p_text.to_double();
		return Variant(p_negate ? -v : v);
	}
	int64_t v = p_text.to_int64();
	return Variant(p_negate ? -v : v);
}

// --- Syntax ---

// @script: "path" — sets the component script (once per file).
Error GUIParser::_parse_script_directive(GUIComponent &r_comp) {
	const Token &directive = _current();
	pos++;
	if (!_expect(GUITokenizer::TK_COLON, "@script")) {
		return ERR_PARSE_ERROR;
	}
	if (!_expect(GUITokenizer::TK_STRING, "@script path")) {
		return ERR_PARSE_ERROR;
	}
	if (!r_comp.script_path.empty()) {
		return _error_at(directive.line, directive.column, "The component already has a @script");
	}
	r_comp.script_path = _previous().value;
	r_comp.script_line = directive.line;
	r_comp.script_column = directive.column;
	return OK;
}

// File header: any number of @import and at most one @script.
Error GUIParser::_parse_directives(GUIDocument &r_doc) {
	_skip_newlines();
	while (true) {
		if (_check(GUITokenizer::TK_AT_IMPORT)) {
			GUIImport imp;
			imp.line = _current().line;
			imp.column = _current().column;
			pos++;
			if (!_expect(GUITokenizer::TK_COLON, "@import")) {
				return ERR_PARSE_ERROR;
			}
			if (!_expect(GUITokenizer::TK_STRING, "@import path")) {
				return ERR_PARSE_ERROR;
			}
			imp.path = _previous().value;
			r_doc.imports.push_back(imp);
		} else if (_check(GUITokenizer::TK_AT_SCRIPT)) {
			Error err = _parse_script_directive(r_doc.component);
			if (err != OK) {
				return err;
			}
		} else if (_check(GUITokenizer::TK_AT_TARGET)) {
			return _error(GUI_MSG_REMOVED_TARGET);
		} else {
			break;
		}
		_skip_newlines();
	}
	return OK;
}

// Parse: component Name inherits Base { body }
Error GUIParser::_parse_component(GUIComponent &r_comp) {
	if (!_expect(GUITokenizer::TK_COMPONENT, "component declaration")) {
		return ERR_PARSE_ERROR;
	}
	r_comp.root.line = _previous().line;
	r_comp.root.column = _previous().column;
	if (!_expect(GUITokenizer::TK_IDENTIFIER, "component name")) {
		return ERR_PARSE_ERROR;
	}
	r_comp.name = _previous().value;

	if (!_expect(GUITokenizer::TK_INHERITS, "component inherits")) {
		return ERR_PARSE_ERROR;
	}
	if (!_expect(GUITokenizer::TK_IDENTIFIER, "base class name")) {
		return ERR_PARSE_ERROR;
	}
	r_comp.inherits = _previous().value;

	// The root node is an instance of the inherited type named after the component.
	r_comp.root.type = r_comp.inherits;
	r_comp.root.name = r_comp.name;
	r_comp.root.has_explicit_name = true;

	_skip_newlines();
	if (!_expect(GUITokenizer::TK_BRACE_OPEN, "component body")) {
		return ERR_PARSE_ERROR;
	}
	bool slot_seen = false;
	Error err = _parse_body(r_comp.root, &r_comp, slot_seen);
	if (err != OK) {
		return err;
	}
	if (!_expect(GUITokenizer::TK_BRACE_CLOSE, "component body end")) {
		return ERR_PARSE_ERROR;
	}
	return OK;
}

// Parse: TypeName [#name] { body }
Error GUIParser::_parse_node(GUINode &r_node, bool &r_slot_seen) {
	if (!_expect(GUITokenizer::TK_IDENTIFIER, "node type")) {
		return ERR_PARSE_ERROR;
	}
	r_node.type = _previous().value;
	r_node.line = _previous().line;
	r_node.column = _previous().column;

	if (_match(GUITokenizer::TK_HASH)) {
		if (!_expect(GUITokenizer::TK_IDENTIFIER, "node name")) {
			return ERR_PARSE_ERROR;
		}
		r_node.name = _previous().value;
		r_node.has_explicit_name = true;
	}
	// Otherwise the name is assigned in _assign_child_names().

	_skip_newlines();
	if (!_expect(GUITokenizer::TK_BRACE_OPEN, "node body")) {
		return ERR_PARSE_ERROR;
	}
	Error err = _parse_body(r_node, nullptr, r_slot_seen);
	if (err != OK) {
		return err;
	}
	if (!_expect(GUITokenizer::TK_BRACE_CLOSE, "node body end")) {
		return ERR_PARSE_ERROR;
	}
	return OK;
}

// Parse: #name { body } — overrides an existing inner node of an imported component.
Error GUIParser::_parse_override(GUINode &r_node, bool &r_slot_seen) {
	r_node.line = _current().line;
	r_node.column = _current().column;
	pos++; // '#'
	if (!_expect(GUITokenizer::TK_IDENTIFIER, "override node name")) {
		return ERR_PARSE_ERROR;
	}
	r_node.name = _previous().value;
	r_node.has_explicit_name = true;
	r_node.is_override = true;

	_skip_newlines();
	if (!_expect(GUITokenizer::TK_BRACE_OPEN, "override body")) {
		return ERR_PARSE_ERROR;
	}
	Error err = _parse_body(r_node, nullptr, r_slot_seen);
	if (err != OK) {
		return err;
	}
	if (!_expect(GUITokenizer::TK_BRACE_CLOSE, "override body end")) {
		return ERR_PARSE_ERROR;
	}
	return OK;
}

// Parse the inside of a { } block, up to (not including) the closing brace.
// r_comp is non-null only for the component root, where @script is allowed.
Error GUIParser::_parse_body(GUINode &r_node, GUIComponent *r_comp, bool &r_slot_seen) {
	_skip_newlines();
	while (!_at_end() && !_check(GUITokenizer::TK_BRACE_CLOSE)) {
		const Token &tk = _current();
		Error err = OK;

		switch (tk.type) {
			case GUITokenizer::TK_PROPERTY:
			case GUITokenizer::TK_IN:
			case GUITokenizer::TK_OUT:
				return _error(GUI_MSG_REMOVED_PROPERTY);
			case GUITokenizer::TK_SIGNAL:
				return _error(GUI_MSG_REMOVED_SIGNAL);
			case GUITokenizer::TK_AT_SCRIPT:
				if (!r_comp) {
					return _error("@script is only allowed at file or component level");
				}
				err = _parse_script_directive(*r_comp);
				break;
			case GUITokenizer::TK_AT_CHILDREN: {
				if (r_node.is_override) {
					return _error("@children is not allowed inside an override block");
				}
				if (r_slot_seen) {
					return _error("Only one @children slot is allowed per component");
				}
				r_slot_seen = true;
				pos++;
				GUINode slot;
				slot.is_children_slot = true;
				slot.type = "Node"; // ignored by containers, so an empty slot takes no space
				slot.name = GUI_SLOT_NODE_NAME;
				slot.has_explicit_name = true;
				slot.line = tk.line;
				slot.column = tk.column;
				r_node.children.push_back(slot);
			} break;
			case GUITokenizer::TK_HASH: {
				GUINode override_node;
				err = _parse_override(override_node, r_slot_seen);
				if (err == OK) {
					r_node.children.push_back(override_node);
				}
			} break;
			case GUITokenizer::TK_IDENTIFIER: {
				// Distinguish by the token after the identifier (newlines allowed):
				//   name: value          property assignment
				//   signal => t.method() signal connection
				//   Type [#name] { }     child node
				int lookahead = 1;
				while (_peek(lookahead).type == GUITokenizer::TK_NEWLINE) {
					lookahead++;
				}
				TokenType next = _peek(lookahead).type;
				if (next == GUITokenizer::TK_COLON) {
					err = _parse_property_assignment(r_node);
				} else if (next == GUITokenizer::TK_ARROW) {
					err = _parse_signal_connection(r_node);
				} else if (next == GUITokenizer::TK_BRACE_OPEN || next == GUITokenizer::TK_HASH) {
					GUINode child;
					err = _parse_node(child, r_slot_seen);
					if (err == OK) {
						r_node.children.push_back(child);
					}
				} else {
					return _error("Unexpected token after identifier '" + tk.value + "' (got " +
							GUITokenizer::token_type_name(next) + ", expected ':', '=>' or '{')");
				}
			} break;
			case GUITokenizer::TK_COMPONENT:
				return _error("Only one component per .gui file is allowed; component definitions cannot be nested");
			default:
				return _error("Unexpected token '" + tk.value + "' in " + (r_comp ? "component" : "node") + " body");
		}

		if (err != OK) {
			return err;
		}
		_skip_newlines();
	}
	return OK;
}

// Parse: name: literal
Error GUIParser::_parse_property_assignment(GUINode &r_node) {
	const Token &name_tk = _current();
	pos++;
	_skip_newlines();
	if (!_expect(GUITokenizer::TK_COLON, "property assignment")) {
		return ERR_PARSE_ERROR;
	}
	_skip_newlines();

	for (int i = 0; i < r_node.properties.size(); i++) {
		if (r_node.properties[i].name == name_tk.value) {
			return _error_at(name_tk.line, name_tk.column, "Property '" + name_tk.value + "' assigned twice");
		}
	}

	GUIProperty prop;
	prop.name = name_tk.value;
	prop.line = name_tk.line;
	prop.column = name_tk.column;

	if (_check(GUITokenizer::TK_IDENTIFIER) && _peek(1).type != GUITokenizer::TK_PAREN_OPEN) {
		return _error(GUI_MSG_REMOVED_BINDING);
	}
	Error err = _parse_literal(prop.value, "value of property '" + prop.name + "'");
	if (err != OK) {
		return err;
	}

	r_node.properties.push_back(prop);
	return OK;
}

// Parse: signal_name => target.method[()]
Error GUIParser::_parse_signal_connection(GUINode &r_node) {
	const Token &name_tk = _current();
	pos++;
	_skip_newlines();
	if (!_expect(GUITokenizer::TK_ARROW, "signal connection")) {
		return ERR_PARSE_ERROR;
	}
	_skip_newlines();

	GUISignalConnection conn;
	conn.signal_name = name_tk.value;
	conn.line = name_tk.line;
	conn.column = name_tk.column;

	if (!_expect(GUITokenizer::TK_IDENTIFIER, "signal target")) {
		return ERR_PARSE_ERROR;
	}
	conn.target = _previous().value;
	if (!_expect(GUITokenizer::TK_DOT, "signal target.method")) {
		return ERR_PARSE_ERROR;
	}
	if (!_expect(GUITokenizer::TK_IDENTIFIER, "signal method name")) {
		return ERR_PARSE_ERROR;
	}
	conn.method = _previous().value;
	if (_match(GUITokenizer::TK_PAREN_OPEN)) {
		if (!_expect(GUITokenizer::TK_PAREN_CLOSE, "signal method parens")) {
			return ERR_PARSE_ERROR;
		}
	}

	r_node.connections.push_back(conn);
	return OK;
}

// Parse a literal: string, number (optionally negated), bool, or constructor.
Error GUIParser::_parse_literal(Variant &r_value, const String &p_context) {
	const Token &tk = _current();
	switch (tk.type) {
		case GUITokenizer::TK_STRING:
			r_value = tk.value;
			pos++;
			return OK;
		case GUITokenizer::TK_NUMBER:
			r_value = _number_to_variant(tk.value, false);
			pos++;
			return OK;
		case GUITokenizer::TK_BOOL_TRUE:
			r_value = true;
			pos++;
			return OK;
		case GUITokenizer::TK_BOOL_FALSE:
			r_value = false;
			pos++;
			return OK;
		case GUITokenizer::TK_MINUS: // "- 5" (the tokenizer folds "-5" into the number)
			pos++;
			if (!_expect(GUITokenizer::TK_NUMBER, "negative number")) {
				return ERR_PARSE_ERROR;
			}
			r_value = _number_to_variant(_previous().value, true);
			return OK;
		case GUITokenizer::TK_IDENTIFIER:
			if (_peek(1).type == GUITokenizer::TK_PAREN_OPEN) {
				return _parse_constructor(r_value);
			}
			return _error("Expected a literal for " + p_context + ", got identifier '" + tk.value + "'");
		default:
			return _error("Expected a value for " + p_context + ", got " +
					GUITokenizer::token_type_name(tk.type) + " ('" + tk.value + "')");
	}
}

// Parse a constructor such as Vector2(10, 20) or Color(1, 0, 0, 1) into a real
// Variant. The tokens are re-assembled into Godot's text-resource value syntax
// and handed to VariantParser, so every constructor .tscn understands works.
Error GUIParser::_parse_constructor(Variant &r_value) {
	const Token &start = _current();
	String text = start.value + "(";
	pos += 2; // identifier and '('

	int depth = 1;
	while (true) {
		const Token &tk = _current();
		if (tk.type == GUITokenizer::TK_EOF) {
			return _error_at(start.line, start.column, "Unterminated constructor '" + start.value + "('");
		}
		pos++;
		if (tk.type == GUITokenizer::TK_NEWLINE) {
			continue;
		}
		if (tk.type == GUITokenizer::TK_PAREN_OPEN) {
			depth++;
		} else if (tk.type == GUITokenizer::TK_PAREN_CLOSE && --depth == 0) {
			break;
		}
		text += " ";
		text += tk.type == GUITokenizer::TK_STRING ? "\"" + tk.value.c_escape_multiline() + "\"" : tk.value;
	}
	text += " )";

	VariantParser::StreamString ss;
	ss.s = text;
	String err_str;
	int err_line = 1;
	if (VariantParser::parse(&ss, r_value, err_str, err_line) != OK) {
		return _error_at(start.line, start.column, "Invalid constructor '" + start.value + "': " + err_str);
	}
	return OK;
}

// --- Semantic pass ---

// Make child names unique among siblings. Explicit (#name) names must not
// collide; unnamed nodes get their type name, suffixed 2, 3, ... as needed
// (the same scheme Godot uses for duplicated nodes). Override blocks refer to
// existing inner nodes, so they only have to be unique among themselves.
Error GUIParser::_assign_child_names(GUINode &r_node) {
	Set<String> used;
	Set<String> overridden;
	for (int i = 0; i < r_node.children.size(); i++) {
		const GUINode &child = r_node.children[i];
		if (child.is_override) {
			if (overridden.has(child.name)) {
				return _error_at(child.line, child.column, "Node '" + child.name + "' is overridden twice");
			}
			overridden.insert(child.name);
			continue;
		}
		if (!child.has_explicit_name) {
			continue;
		}
		if (used.has(child.name)) {
			return _error_at(child.line, child.column, "Duplicate node name '" + child.name + "' under '" + r_node.name + "'");
		}
		used.insert(child.name);
	}
	for (int i = 0; i < r_node.children.size(); i++) {
		GUINode &child = r_node.children.write[i];
		if (!child.has_explicit_name) {
			String candidate = child.type;
			for (int n = 2; used.has(candidate); n++) {
				candidate = child.type + itos(n);
			}
			child.name = candidate;
			used.insert(candidate);
		}
		Error err = _assign_child_names(child);
		if (err != OK) {
			return err;
		}
	}
	return OK;
}

void GUIParser::_collect_paths(const GUINode &p_node, const String &p_path, NamePathMap &r_map) const {
	if (p_node.is_children_slot) {
		return;
	}
	r_map[p_node.name].push_back(p_path);
	for (int i = 0; i < p_node.children.size(); i++) {
		const GUINode &child = p_node.children[i];
		_collect_paths(child, join_path(p_path, child.name), r_map);
	}
}

Error GUIParser::_resolve_connections(GUINode &r_node, const String &p_path, const String &p_parent_path, const NamePathMap &p_map) {
	for (int i = 0; i < r_node.connections.size(); i++) {
		GUISignalConnection &conn = r_node.connections.write[i];
		if (conn.target == "root") {
			conn.target_path = ".";
		} else if (conn.target == "self") {
			conn.target_path = p_path;
		} else if (conn.target == "parent") {
			if (p_parent_path.empty()) {
				return _error_at(conn.line, conn.column, "Signal target 'parent' is not valid on the component root");
			}
			conn.target_path = p_parent_path;
		} else {
			const NamePathMap::Element *E = p_map.find(conn.target);
			if (!E) {
				return _error_at(conn.line, conn.column, "Unknown signal target '" + conn.target + "' (expected root, self, parent or a node name)");
			}
			if (E->get().size() > 1) {
				return _error_at(conn.line, conn.column, "Ambiguous signal target '" + conn.target + "' matches " + itos(E->get().size()) + " nodes; give the target a unique #name");
			}
			conn.target_path = E->get()[0];
		}
	}
	for (int i = 0; i < r_node.children.size(); i++) {
		GUINode &child = r_node.children.write[i];
		if (child.is_children_slot) {
			continue;
		}
		Error err = _resolve_connections(child, join_path(p_path, child.name), p_path, p_map);
		if (err != OK) {
			return err;
		}
	}
	return OK;
}

Error GUIParser::parse(const Vector<Token> &p_tokens, GUIDocument &r_document) {
	error.clear();
	if (p_tokens.empty() || p_tokens[p_tokens.size() - 1].type != GUITokenizer::TK_EOF) {
		error.message = "Token stream must end with EOF";
		return ERR_INVALID_PARAMETER;
	}
	tokens = &p_tokens;
	pos = 0;

	Error err = _parse_directives(r_document);
	if (err != OK) {
		return err;
	}
	if (_at_end()) {
		error.message = "No component found in .gui file";
		return ERR_PARSE_ERROR;
	}
	if (!_check(GUITokenizer::TK_COMPONENT)) {
		return _error("Expected 'component' declaration, got '" + _current().value + "'");
	}
	err = _parse_component(r_document.component);
	if (err != OK) {
		return err;
	}
	_skip_newlines();
	if (_check(GUITokenizer::TK_COMPONENT)) {
		return _error("Only one component per .gui file is allowed");
	}
	if (!_at_end()) {
		return _error("Unexpected '" + _current().value + "' after the component");
	}

	GUINode &root = r_document.component.root;
	err = _assign_child_names(root);
	if (err != OK) {
		return err;
	}
	NamePathMap paths;
	_collect_paths(root, ".", paths);
	return _resolve_connections(root, ".", "", paths);
}

// --- Doctests ---
#ifdef DOCTEST

static Error _tokenize_and_parse(const String &p_source, GUIDocument &r_doc, String *r_error = nullptr) {
	GUITokenizer tk;
	Error err = tk.tokenize(p_source);
	if (err != OK) {
		if (r_error) {
			*r_error = tk.get_error();
		}
		return err;
	}
	GUIParser parser;
	err = parser.parse(tk.get_tokens(), r_doc);
	if (r_error) {
		*r_error = parser.get_error();
	}
	return err;
}

// Wraps a component body in a minimal document (body starts on line 2).
static String _comp(const String &p_body, const String &p_base = "Control") {
	return "component App inherits " + p_base + " {\n" + p_body + "\n}\n";
}

// Parses p_source expecting failure; returns the error message.
static String _parse_error(const String &p_source) {
	GUIDocument doc;
	String err;
	CHECK(_tokenize_and_parse(p_source, doc, &err) != OK);
	return err;
}

TEST_SUITE("declarative") {
	TEST_CASE("[GUIParser] minimal component") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse("component Foo inherits Control {\n}\n", doc) == OK);
		CHECK(doc.component.name == "Foo");
		CHECK(doc.component.inherits == "Control");
		CHECK(doc.component.root.type == "Control");
		CHECK(doc.component.root.name == "Foo");
		CHECK(doc.component.script_path.empty());
		CHECK(doc.imports.empty());
	}

	TEST_CASE("[GUIParser] file-level directives") {
		GUIDocument doc;
		String src = "// header comment\n@import: \"res://a.gui\"\n@script: \"res://app.gd\"\n@import: \"b.gui\"\ncomponent X inherits Control {}\n";
		CHECK(_tokenize_and_parse(src, doc) == OK);
		CHECK(doc.component.script_path == "res://app.gd");
		CHECK(doc.component.script_line == 3);
		REQUIRE(doc.imports.size() == 2);
		CHECK(doc.imports[0].path == "res://a.gui");
		CHECK(doc.imports[0].line == 2);
		CHECK(doc.imports[1].path == "b.gui");
	}

	TEST_CASE("[GUIParser] @script inside the component body") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse(_comp("@script: \"res://c.gd\"\nLabel {}"), doc) == OK);
		CHECK(doc.component.script_path == "res://c.gd");
		CHECK(_parse_error("@script: \"a.gd\"\n" + _comp("@script: \"b.gd\"")).find("already has a @script") != -1);
		CHECK(_parse_error(_comp("Label { @script: \"a.gd\" }")).find("only allowed at file or component level") != -1);
	}

	TEST_CASE("[GUIParser] child node with properties") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse(_comp("Label {\n  text: \"Hello\"\n  align: 1\n  percent: 0.5\n}"), doc) == OK);
		REQUIRE(doc.component.root.children.size() == 1);
		const GUINode &label = doc.component.root.children[0];
		CHECK(label.type == "Label");
		CHECK(label.line == 2);
		CHECK(label.column == 1);
		REQUIRE(label.properties.size() == 3);
		CHECK(label.properties[0].name == "text");
		CHECK(label.properties[0].line == 3);
		CHECK(label.properties[0].column == 3);
		CHECK(String(label.properties[0].value) == "Hello");
		CHECK(label.properties[1].value.get_type() == Variant::INT);
		CHECK(label.properties[2].value.get_type() == Variant::REAL);
		CHECK(double(label.properties[2].value) == doctest::Approx(0.5));
	}

	TEST_CASE("[GUIParser] negative numbers and values on the next line") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse(_comp("Control {\n a: -5\n b: - 2.5\n c:\n   \"x\"\n}"), doc) == OK);
		const GUINode &n = doc.component.root.children[0];
		CHECK(int(n.properties[0].value) == -5);
		CHECK(double(n.properties[1].value) == doctest::Approx(-2.5));
		CHECK(String(n.properties[2].value) == "x");
	}

	TEST_CASE("[GUIParser] properties and connections on the component root") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse(_comp("alignment: 1\nsort_children => self.on_sort()", "VBoxContainer"), doc) == OK);
		const GUINode &root = doc.component.root;
		REQUIRE(root.properties.size() == 1);
		CHECK(root.properties[0].name == "alignment");
		REQUIRE(root.connections.size() == 1);
		CHECK(root.connections[0].target_path == ".");
	}

	TEST_CASE("[GUIParser] named node and signal connection") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse(_comp("Button #my_btn {\n  pressed => root.on_click()\n  toggled => root.t\n}"), doc) == OK);
		const GUINode &btn = doc.component.root.children[0];
		CHECK(btn.name == "my_btn");
		CHECK(btn.has_explicit_name);
		REQUIRE(btn.connections.size() == 2);
		CHECK(btn.connections[0].signal_name == "pressed");
		CHECK(btn.connections[0].target == "root");
		CHECK(btn.connections[0].method == "on_click");
		CHECK(btn.connections[0].target_path == ".");
		CHECK(btn.connections[0].line == 3);
		CHECK(btn.connections[1].method == "t");
	}

	TEST_CASE("[GUIParser] constructor values become real Variants") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse(_comp("Control {\n rect_min_size: Vector2(100, -50.5)\n modulate: Color(1, 0, 0, 1)\n p: NodePath(\"a/b c\")\n r: Rect2(\n  1, 2,\n  3, 4\n )\n}"), doc) == OK);
		const GUINode &n = doc.component.root.children[0];
		CHECK(Vector2(n.properties[0].value) == Vector2(100, -50.5));
		CHECK(Color(n.properties[1].value) == Color(1, 0, 0, 1));
		CHECK(String(n.properties[2].value.operator NodePath()) == "a/b c");
		CHECK(Rect2(n.properties[3].value) == Rect2(1, 2, 3, 4));
	}

	TEST_CASE("[GUIParser] constructor errors") {
		CHECK(_parse_error(_comp("Control { p: Bogus(1) }")).find("Invalid constructor 'Bogus'") != -1);
		CHECK(_parse_error(_comp("Control { p: Vector2(1, 2 }")).find("Unterminated constructor") != -1);
	}

	TEST_CASE("[GUIParser] removed syntax gives migration errors") {
		String err = _parse_error(_comp("in property<String> title: \"Hi\""));
		CHECK(err.find("'property' declarations were removed") != -1);
		CHECK(err.find("export var") != -1);
		CHECK(err.find("line 2:1") != -1);
		CHECK(_parse_error(_comp("property<int> a")).find("'property' declarations were removed") != -1);
		CHECK(_parse_error(_comp("out property<int> a")).find("'property' declarations were removed") != -1);
		CHECK(_parse_error(_comp("signal clicked(x)")).find("'signal' declarations were removed") != -1);
		CHECK(_parse_error(_comp("Label { text: root.title }")).find("Bindings were removed") != -1);
		CHECK(_parse_error(_comp("Label { align: center }")).find("Bindings were removed") != -1);
		CHECK(_parse_error("@target: scene\n" + _comp("")).find("'@target' was removed") != -1);
	}

	TEST_CASE("[GUIParser] exactly one component per file") {
		CHECK(_parse_error("component A inherits Control {}\ncomponent B inherits Control {}").find("Only one component per .gui file") != -1);
		CHECK(_parse_error(_comp("component B inherits Control {}")).find("Only one component per .gui file") != -1);
		CHECK(_parse_error("").find("No component found") != -1);
		CHECK(_parse_error("// only a comment\n@import: \"x.gui\"\n").find("No component found") != -1);
	}

	TEST_CASE("[GUIParser] @children slot") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse(_comp("VBoxContainer {\n  @children\n}", "PanelContainer"), doc) == OK);
		const GUINode &vbox = doc.component.root.children[0];
		REQUIRE(vbox.children.size() == 1);
		CHECK(vbox.children[0].is_children_slot);
		CHECK(vbox.children[0].name == GUI_SLOT_NODE_NAME);
		CHECK(_parse_error(_comp("@children\nVBoxContainer { @children }")).find("Only one @children") != -1);
	}

	TEST_CASE("[GUIParser] override blocks") {
		GUIDocument doc;
		String body = "Card #card {\n"
					  "  title: \"x\"\n"
					  "  #message { text: \"Delete?\" }\n"
					  "  #buttons {\n"
					  "    #ok { text: \"Yes\"\n pressed => root.on_ok() }\n"
					  "    Button { text: \"Extra\" }\n"
					  "  }\n"
					  "  Label { text: \"slotted\" }\n"
					  "}";
		CHECK(_tokenize_and_parse(_comp(body), doc) == OK);
		const GUINode &card = doc.component.root.children[0];
		REQUIRE(card.children.size() == 3);
		const GUINode &message = card.children[0];
		CHECK(message.is_override);
		CHECK(message.type.empty());
		CHECK(message.name == "message");
		CHECK(message.line == 4);
		const GUINode &buttons = card.children[1];
		CHECK(buttons.is_override);
		REQUIRE(buttons.children.size() == 2);
		CHECK(buttons.children[0].is_override);
		CHECK(buttons.children[0].connections[0].target_path == ".");
		CHECK_FALSE(buttons.children[1].is_override);
		CHECK(buttons.children[1].name == "Button");
		CHECK_FALSE(card.children[2].is_override);
	}

	TEST_CASE("[GUIParser] override block errors") {
		CHECK(_parse_error(_comp("Card { #a {}\n#a {} }")).find("Node 'a' is overridden twice") != -1);
		CHECK(_parse_error(_comp("Card { #a { @children } }")).find("not allowed inside an override block") != -1);
		CHECK(_parse_error(_comp("Card { # {} }")).find("override node name") != -1);
	}

	TEST_CASE("[GUIParser] unnamed siblings get unique names") {
		GUIDocument doc;
		CHECK(_tokenize_and_parse(_comp("Button {}\nButton #Button2 {}\nButton {}\nLabel {}"), doc) == OK);
		const GUINode &root = doc.component.root;
		CHECK(root.children[0].name == "Button");
		CHECK(root.children[1].name == "Button2");
		CHECK(root.children[2].name == "Button3");
		CHECK(root.children[3].name == "Label");
		String err = _parse_error(_comp("Button #ok {}\nLabel #ok {}"));
		CHECK(err.find("Duplicate node name 'ok' under 'App'") != -1);
		CHECK(err.find("line 3:1") != -1);
	}

	TEST_CASE("[GUIParser] connection target resolution") {
		GUIDocument doc;
		String body = "VBoxContainer #box {\n"
					  "  Button #ok {\n"
					  "    pressed => self.a()\n"
					  "    button_down => parent.b()\n"
					  "    button_up => status.c()\n"
					  "    toggled => App.d()\n"
					  "  }\n"
					  "}\n"
					  "Label #status {}";
		CHECK(_tokenize_and_parse(_comp(body), doc) == OK);
		const GUINode &ok = doc.component.root.children[0].children[0];
		CHECK(ok.connections[0].target_path == "box/ok");
		CHECK(ok.connections[1].target_path == "box");
		CHECK(ok.connections[2].target_path == "status");
		CHECK(ok.connections[3].target_path == ".");
	}

	TEST_CASE("[GUIParser] connection target errors") {
		CHECK(_parse_error(_comp("Button { pressed => nobody.f() }")).find("Unknown signal target 'nobody'") != -1);
		CHECK(_parse_error(_comp("VBoxContainer { Label {} }\nHBoxContainer { Label {} }\nButton { pressed => Label.f() }"))
						.find("Ambiguous signal target 'Label' matches 2 nodes") != -1);
		CHECK(_parse_error(_comp("resized => parent.f()")).find("'parent' is not valid on the component root") != -1);
	}

	TEST_CASE("[GUIParser] syntax errors carry positions") {
		CHECK(_parse_error("component Foo {\n}\n").find("Expected INHERITS in component inherits, got BRACE_OPEN ('{') at line 1:15") != -1);
		CHECK(_parse_error("component Foo inherits Control {").find("got EOF") != -1);
		CHECK(_parse_error("Label {}").find("Expected 'component' declaration") != -1);
		CHECK(_parse_error(_comp("Label 5")).find("Unexpected token after identifier 'Label'") != -1);
		CHECK(_parse_error(_comp("Label { text: }")).find("Expected a value for value of property 'text'") != -1);
		CHECK(_parse_error(_comp("Label { text: \"a\"\n text: \"b\" }")).find("assigned twice") != -1);
		CHECK(_parse_error(_comp("\"stray\"")).find("Unexpected token 'stray' in component body") != -1);
		CHECK(_parse_error("component A inherits Control {}\n}").find("Unexpected '}' after the component") != -1);
	}

	TEST_CASE("[GUIParser] structured error info") {
		GUITokenizer tk;
		REQUIRE(tk.tokenize(_comp("Label { text: }")) == OK);
		GUIDocument doc;
		GUIParser parser;
		CHECK(parser.parse(tk.get_tokens(), doc) != OK);
		CHECK(parser.get_error_info().line == 2);
		CHECK(parser.get_error_info().column == 15);
		CHECK(parser.get_error_info().message.begins_with("Expected a value"));
	}

	TEST_CASE("[GUIParser] rejects token streams without EOF") {
		Vector<GUITokenizer::Token> tokens;
		GUIDocument doc;
		GUIParser parser;
		CHECK(parser.parse(tokens, doc) == ERR_INVALID_PARAMETER);
	}
}

#endif // DOCTEST
