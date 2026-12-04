/**************************************************************************/
/*  gui_tokenizer.cpp                                                     */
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

#include "gui_tokenizer.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#else
#define DOCTEST_CONFIG_DISABLE
#endif

static inline bool _is_digit(CharType c) {
	return c >= '0' && c <= '9';
}

static inline bool _is_ident_start(CharType c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static inline bool _is_ident_char(CharType c) {
	return _is_ident_start(c) || _is_digit(c);
}

CharType GUITokenizer::_peek(int p_offset) const {
	int idx = pos + p_offset;
	return idx < source.length() ? source[idx] : 0;
}

CharType GUITokenizer::_advance() {
	CharType c = source[pos];
	pos++;
	column++;
	if (c == '\n') {
		line++;
		column = 1;
	}
	return c;
}

Error GUITokenizer::_error(const String &p_message, int p_line, int p_column) {
	error_message = p_message;
	error_line = p_line;
	error_column = p_column;
	return ERR_PARSE_ERROR;
}

void GUITokenizer::_skip_whitespace_and_comments() {
	while (!_at_end()) {
		CharType c = _peek();
		if (c == ' ' || c == '\t' || c == '\r') {
			_advance();
		} else if (c == '/' && _peek(1) == '/') {
			// Line comment — skip to end of line (the newline itself is a token).
			while (!_at_end() && _peek() != '\n') {
				_advance();
			}
		} else {
			break;
		}
	}
}

GUITokenizer::Token GUITokenizer::_read_string() {
	int start_line = line;
	int start_col = column;
	_advance(); // skip opening quote
	String result;
	while (!_at_end() && _peek() != '"') {
		CharType c = _advance();
		if (c == '\\' && !_at_end()) {
			CharType esc = _advance();
			switch (esc) {
				case 'n':
					result += '\n';
					break;
				case 't':
					result += '\t';
					break;
				default: // \\, \" and unknown escapes map to the character itself
					result += esc;
					break;
			}
		} else {
			result += c;
		}
	}
	if (_at_end()) {
		return Token(TK_ERROR, "Unterminated string", start_line, start_col);
	}
	_advance(); // skip closing quote
	return Token(TK_STRING, result, start_line, start_col);
}

GUITokenizer::Token GUITokenizer::_read_number() {
	int start_line = line;
	int start_col = column;
	String result;
	if (_peek() == '-') {
		result += _advance();
	}
	bool has_dot = false;
	while (!_at_end()) {
		CharType c = _peek();
		if (_is_digit(c)) {
			result += _advance();
		} else if (c == '.' && !has_dot && _is_digit(_peek(1))) {
			// Only treat '.' as a decimal point when a digit follows, so "1.x"
			// stays NUMBER DOT IDENTIFIER instead of swallowing the dot.
			has_dot = true;
			result += _advance();
		} else {
			break;
		}
	}
	return Token(TK_NUMBER, result, start_line, start_col);
}

GUITokenizer::Token GUITokenizer::_read_identifier_or_keyword() {
	int start_line = line;
	int start_col = column;
	String result;
	while (!_at_end() && _is_ident_char(_peek())) {
		result += _advance();
	}

	static const struct {
		const char *word;
		TokenType type;
	} keywords[] = {
		{ "component", TK_COMPONENT },
		{ "inherits", TK_INHERITS },
		{ "property", TK_PROPERTY },
		{ "signal", TK_SIGNAL },
		{ "in", TK_IN },
		{ "out", TK_OUT },
		{ "true", TK_BOOL_TRUE },
		{ "false", TK_BOOL_FALSE },
	};
	for (unsigned int i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++) {
		if (result == keywords[i].word) {
			return Token(keywords[i].type, result, start_line, start_col);
		}
	}
	return Token(TK_IDENTIFIER, result, start_line, start_col);
}

GUITokenizer::Token GUITokenizer::_read_directive() {
	int start_line = line;
	int start_col = column;
	_advance(); // skip @
	String name;
	while (!_at_end() && _is_ident_char(_peek())) {
		name += _advance();
	}
	if (name == "target") {
		return Token(TK_AT_TARGET, "@target", start_line, start_col);
	}
	if (name == "script") {
		return Token(TK_AT_SCRIPT, "@script", start_line, start_col);
	}
	if (name == "import") {
		return Token(TK_AT_IMPORT, "@import", start_line, start_col);
	}
	if (name == "children") {
		return Token(TK_AT_CHILDREN, "@children", start_line, start_col);
	}
	return Token(TK_ERROR, "Unknown directive: @" + name, start_line, start_col);
}

Error GUITokenizer::tokenize(const String &p_source) {
	source = p_source;
	pos = 0;
	line = 1;
	column = 1;
	tokens.clear();
	error_message = "";
	error_line = 0;
	error_column = 0;

	while (true) {
		_skip_whitespace_and_comments();
		if (_at_end()) {
			tokens.push_back(Token(TK_EOF, "", line, column));
			return OK;
		}

		CharType c = _peek();
		Token tk;

		if (c == '\n') {
			tk = Token(TK_NEWLINE, "\\n", line, column);
			_advance();
		} else if (c == '"') {
			tk = _read_string();
		} else if (_is_digit(c) || (c == '-' && _is_digit(_peek(1)))) {
			tk = _read_number();
		} else if (_is_ident_start(c)) {
			tk = _read_identifier_or_keyword();
		} else if (c == '@') {
			tk = _read_directive();
		} else {
			// Single/double character tokens.
			int tk_line = line;
			int tk_col = column;
			_advance();
			TokenType type;
			switch (c) {
				case '{':
					type = TK_BRACE_OPEN;
					break;
				case '}':
					type = TK_BRACE_CLOSE;
					break;
				case '(':
					type = TK_PAREN_OPEN;
					break;
				case ')':
					type = TK_PAREN_CLOSE;
					break;
				case '<':
					type = TK_ANGLE_OPEN;
					break;
				case '>':
					type = TK_ANGLE_CLOSE;
					break;
				case ':':
					type = TK_COLON;
					break;
				case ',':
					type = TK_COMMA;
					break;
				case '.':
					type = TK_DOT;
					break;
				case '#':
					type = TK_HASH;
					break;
				case '-':
					type = TK_MINUS;
					break;
				case '=':
					if (_peek() != '>') {
						return _error("Unexpected '=' (did you mean '=>'?)", tk_line, tk_col);
					}
					_advance();
					tokens.push_back(Token(TK_ARROW, "=>", tk_line, tk_col));
					continue;
				default:
					return _error("Unexpected character '" + String::chr(c) + "'", tk_line, tk_col);
			}
			tk = Token(type, String::chr(c), tk_line, tk_col);
		}

		if (tk.type == TK_ERROR) {
			return _error(tk.value, tk.line, tk.column);
		}
		tokens.push_back(tk);
	}
}

String GUITokenizer::get_error() const {
	if (error_message.empty()) {
		return "";
	}
	return error_message + " at line " + itos(error_line) + ":" + itos(error_column);
}

String GUITokenizer::token_type_name(TokenType p_type) {
	switch (p_type) {
		case TK_IDENTIFIER:
			return "IDENTIFIER";
		case TK_STRING:
			return "STRING";
		case TK_NUMBER:
			return "NUMBER";
		case TK_BOOL_TRUE:
			return "TRUE";
		case TK_BOOL_FALSE:
			return "FALSE";
		case TK_COMPONENT:
			return "COMPONENT";
		case TK_INHERITS:
			return "INHERITS";
		case TK_PROPERTY:
			return "PROPERTY";
		case TK_SIGNAL:
			return "SIGNAL";
		case TK_IN:
			return "IN";
		case TK_OUT:
			return "OUT";
		case TK_BRACE_OPEN:
			return "BRACE_OPEN";
		case TK_BRACE_CLOSE:
			return "BRACE_CLOSE";
		case TK_PAREN_OPEN:
			return "PAREN_OPEN";
		case TK_PAREN_CLOSE:
			return "PAREN_CLOSE";
		case TK_ANGLE_OPEN:
			return "ANGLE_OPEN";
		case TK_ANGLE_CLOSE:
			return "ANGLE_CLOSE";
		case TK_COLON:
			return "COLON";
		case TK_COMMA:
			return "COMMA";
		case TK_DOT:
			return "DOT";
		case TK_HASH:
			return "HASH";
		case TK_ARROW:
			return "ARROW";
		case TK_MINUS:
			return "MINUS";
		case TK_AT_TARGET:
			return "AT_TARGET";
		case TK_AT_SCRIPT:
			return "AT_SCRIPT";
		case TK_AT_IMPORT:
			return "AT_IMPORT";
		case TK_AT_CHILDREN:
			return "AT_CHILDREN";
		case TK_NEWLINE:
			return "NEWLINE";
		case TK_EOF:
			return "EOF";
		case TK_ERROR:
			return "ERROR";
	}
	return "UNKNOWN";
}

// --- Doctests ---
#ifdef DOCTEST

TEST_SUITE("declarative") {
	TEST_CASE("[GUITokenizer] empty input") {
		GUITokenizer tk;
		CHECK(tk.tokenize("") == OK);
		CHECK(tk.get_token_count() == 1);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_EOF);
	}

	TEST_CASE("[GUITokenizer] comments are skipped, newline kept") {
		GUITokenizer tk;
		CHECK(tk.tokenize("// this is a comment\nfoo // trailing") == OK);
		REQUIRE(tk.get_token_count() == 3);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_NEWLINE);
		CHECK(tk.get_token(1).type == GUITokenizer::TK_IDENTIFIER);
		CHECK(tk.get_token(1).value == "foo");
		CHECK(tk.get_token(2).type == GUITokenizer::TK_EOF);
	}

	TEST_CASE("[GUITokenizer] single slash is an error, not a comment") {
		GUITokenizer tk;
		CHECK(tk.tokenize("a / b") != OK);
		CHECK(tk.get_error().find("Unexpected character '/'") != -1);
	}

	TEST_CASE("[GUITokenizer] keywords") {
		GUITokenizer tk;
		CHECK(tk.tokenize("component inherits property signal in out true false") == OK);
		int idx = 0;
		CHECK(tk.get_token(idx++).type == GUITokenizer::TK_COMPONENT);
		CHECK(tk.get_token(idx++).type == GUITokenizer::TK_INHERITS);
		CHECK(tk.get_token(idx++).type == GUITokenizer::TK_PROPERTY);
		CHECK(tk.get_token(idx++).type == GUITokenizer::TK_SIGNAL);
		CHECK(tk.get_token(idx++).type == GUITokenizer::TK_IN);
		CHECK(tk.get_token(idx++).type == GUITokenizer::TK_OUT);
		CHECK(tk.get_token(idx++).type == GUITokenizer::TK_BOOL_TRUE);
		CHECK(tk.get_token(idx++).type == GUITokenizer::TK_BOOL_FALSE);
	}

	TEST_CASE("[GUITokenizer] keyword prefixes are identifiers") {
		GUITokenizer tk;
		CHECK(tk.tokenize("input outline signals true_ in2") == OK);
		for (int i = 0; i < 5; i++) {
			CHECK(tk.get_token(i).type == GUITokenizer::TK_IDENTIFIER);
		}
	}

	TEST_CASE("[GUITokenizer] string literal") {
		GUITokenizer tk;
		CHECK(tk.tokenize("\"hello world\"") == OK);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_STRING);
		CHECK(tk.get_token(0).value == "hello world");
	}

	TEST_CASE("[GUITokenizer] string escape sequences") {
		GUITokenizer tk;
		CHECK(tk.tokenize("\"line1\\nline2\\t\\\"quoted\\\"\\\\\"") == OK);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_STRING);
		CHECK(tk.get_token(0).value == "line1\nline2\t\"quoted\"\\");
	}

	TEST_CASE("[GUITokenizer] number literals") {
		GUITokenizer tk;
		CHECK(tk.tokenize("42 3.14 -7 -0.5") == OK);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_NUMBER);
		CHECK(tk.get_token(0).value == "42");
		CHECK(tk.get_token(1).value == "3.14");
		CHECK(tk.get_token(2).value == "-7");
		CHECK(tk.get_token(3).value == "-0.5");
	}

	TEST_CASE("[GUITokenizer] dot after number without digit is not consumed") {
		GUITokenizer tk;
		CHECK(tk.tokenize("1.x") == OK);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_NUMBER);
		CHECK(tk.get_token(0).value == "1");
		CHECK(tk.get_token(1).type == GUITokenizer::TK_DOT);
		CHECK(tk.get_token(2).type == GUITokenizer::TK_IDENTIFIER);
	}

	TEST_CASE("[GUITokenizer] minus not followed by digit is TK_MINUS") {
		GUITokenizer tk;
		CHECK(tk.tokenize("in-out") == OK);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_IN);
		CHECK(tk.get_token(1).type == GUITokenizer::TK_MINUS);
		CHECK(tk.get_token(2).type == GUITokenizer::TK_OUT);
	}

	TEST_CASE("[GUITokenizer] punctuation") {
		GUITokenizer tk;
		CHECK(tk.tokenize("{ } ( ) < > : , . # -") == OK);
		const GUITokenizer::TokenType expected[] = {
			GUITokenizer::TK_BRACE_OPEN,
			GUITokenizer::TK_BRACE_CLOSE,
			GUITokenizer::TK_PAREN_OPEN,
			GUITokenizer::TK_PAREN_CLOSE,
			GUITokenizer::TK_ANGLE_OPEN,
			GUITokenizer::TK_ANGLE_CLOSE,
			GUITokenizer::TK_COLON,
			GUITokenizer::TK_COMMA,
			GUITokenizer::TK_DOT,
			GUITokenizer::TK_HASH,
			GUITokenizer::TK_MINUS,
			GUITokenizer::TK_EOF,
		};
		REQUIRE(tk.get_token_count() == 12);
		for (int i = 0; i < 12; i++) {
			CHECK(tk.get_token(i).type == expected[i]);
		}
	}

	TEST_CASE("[GUITokenizer] arrow operator") {
		GUITokenizer tk;
		CHECK(tk.tokenize("=>") == OK);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_ARROW);
		CHECK(tk.get_token(0).value == "=>");
	}

	TEST_CASE("[GUITokenizer] lone '=' is an error") {
		GUITokenizer tk;
		CHECK(tk.tokenize("a = 1") != OK);
		CHECK(tk.get_error().find("did you mean '=>'") != -1);
		CHECK(tk.get_error().find("line 1:3") != -1);
	}

	TEST_CASE("[GUITokenizer] directives") {
		GUITokenizer tk;
		CHECK(tk.tokenize("@target @script @children @import") == OK);
		CHECK(tk.get_token(0).type == GUITokenizer::TK_AT_TARGET);
		CHECK(tk.get_token(1).type == GUITokenizer::TK_AT_SCRIPT);
		CHECK(tk.get_token(2).type == GUITokenizer::TK_AT_CHILDREN);
		CHECK(tk.get_token(3).type == GUITokenizer::TK_AT_IMPORT);
	}

	TEST_CASE("[GUITokenizer] unknown directive error") {
		GUITokenizer tk;
		CHECK(tk.tokenize("@foobar") != OK);
		CHECK(tk.get_error().find("Unknown directive: @foobar") != -1);
	}

	TEST_CASE("[GUITokenizer] unterminated string error") {
		GUITokenizer tk;
		CHECK(tk.tokenize("  \"unterminated") != OK);
		CHECK(tk.get_error().find("Unterminated string at line 1:3") != -1);
		CHECK(tk.get_error_message() == "Unterminated string");
		CHECK(tk.get_error_line() == 1);
		CHECK(tk.get_error_column() == 3);
	}

	TEST_CASE("[GUITokenizer] line and column tracking") {
		GUITokenizer tk;
		CHECK(tk.tokenize("foo\n  bar\n\tbaz") == OK);
		CHECK(tk.get_token(0).line == 1);
		CHECK(tk.get_token(0).column == 1);
		CHECK(tk.get_token(2).value == "bar");
		CHECK(tk.get_token(2).line == 2);
		CHECK(tk.get_token(2).column == 3);
		CHECK(tk.get_token(4).value == "baz");
		CHECK(tk.get_token(4).line == 3);
		CHECK(tk.get_token(4).column == 2);
	}

	TEST_CASE("[GUITokenizer] retokenize resets state") {
		GUITokenizer tk;
		CHECK(tk.tokenize("@bad") != OK);
		CHECK(tk.tokenize("ok") == OK);
		CHECK(tk.get_error().empty());
		CHECK(tk.get_token_count() == 2);
	}

	TEST_CASE("[GUITokenizer] full component tokenization") {
		GUITokenizer tk;
		String src = "@target: scene\n"
					 "component Foo inherits Control {\n"
					 "  Label #title {\n"
					 "    text: \"Hello\"\n"
					 "  }\n"
					 "}\n";
		CHECK(tk.tokenize(src) == OK);
		const GUITokenizer::TokenType expected[] = {
			GUITokenizer::TK_AT_TARGET, GUITokenizer::TK_COLON, GUITokenizer::TK_IDENTIFIER, GUITokenizer::TK_NEWLINE,
			GUITokenizer::TK_COMPONENT, GUITokenizer::TK_IDENTIFIER, GUITokenizer::TK_INHERITS, GUITokenizer::TK_IDENTIFIER,
			GUITokenizer::TK_BRACE_OPEN, GUITokenizer::TK_NEWLINE,
			GUITokenizer::TK_IDENTIFIER, GUITokenizer::TK_HASH, GUITokenizer::TK_IDENTIFIER, GUITokenizer::TK_BRACE_OPEN,
			GUITokenizer::TK_NEWLINE,
			GUITokenizer::TK_IDENTIFIER, GUITokenizer::TK_COLON, GUITokenizer::TK_STRING, GUITokenizer::TK_NEWLINE,
			GUITokenizer::TK_BRACE_CLOSE, GUITokenizer::TK_NEWLINE,
			GUITokenizer::TK_BRACE_CLOSE, GUITokenizer::TK_NEWLINE,
			GUITokenizer::TK_EOF
		};
		const int count = sizeof(expected) / sizeof(expected[0]);
		REQUIRE(tk.get_token_count() == count);
		for (int i = 0; i < count; i++) {
			CHECK_MESSAGE(tk.get_token(i).type == expected[i], "token ", i);
		}
	}
}

#endif // DOCTEST
