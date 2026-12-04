/**************************************************************************/
/*  gui_syntax_highlighter.h                                              */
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

#ifndef GUI_SYNTAX_HIGHLIGHTER_H
#define GUI_SYNTAX_HIGHLIGHTER_H

#include "scene/gui/text_edit.h"

// Syntax highlighting for .gui files in the Script editor. Selected
// automatically for *.gui text files (get_supported_languages() lists the
// "gui" extension).
class GUISyntaxHighlighter : public SyntaxHighlighter {
public:
	enum Kind {
		KIND_TEXT,
		KIND_COMMENT,
		KIND_STRING,
		KIND_NUMBER,
		KIND_KEYWORD, // component, inherits, true, false
		KIND_DIRECTIVE, // @import, @script, @children
		KIND_TYPE, // engine class names
		KIND_NAME, // #name, and override block names
		KIND_PROPERTY, // name before ':'
		KIND_METHOD, // name after '.' in a connection
		KIND_SYMBOL,
		KIND_MAX
	};

	struct Span {
		int column;
		Kind kind;
	};

	// Splits one line into spans (start column + kind), merging adjacent spans
	// of the same kind. Pure function, so it can be tested without an editor.
	static Vector<Span> highlight_line(const String &p_line);

private:
	Color colors[KIND_MAX];

public:
	static SyntaxHighlighter *create();

	virtual void _update_cache();
	virtual Map<int, TextEdit::HighlighterInfo> _get_line_syntax_highlighting(int p_line);

	virtual String get_name() const;
	virtual List<String> get_supported_languages();
};

#endif // GUI_SYNTAX_HIGHLIGHTER_H
