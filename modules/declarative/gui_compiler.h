/**************************************************************************/
/*  gui_compiler.h                                                        */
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

#ifndef GUI_COMPILER_H
#define GUI_COMPILER_H

#include "core/map.h"
#include "gui_document.h"

// Single entry point for turning .gui source into a validated GUIDocument:
// tokenize -> parse -> resolve @imports -> validate. Used by GUILoader, the
// importer and the editor's live error checking, so they all report the same
// errors.
class GUICompiler {
	static Error _compile(const String &p_source, const String &p_path, GUIDocument &r_doc, GUIError &r_error, Vector<String> &r_stack);
	static Error _load_import(const GUIImport &p_import, const String &p_from, Ref<GUIComponentInfo> &r_info, GUIError &r_error, Vector<String> &r_stack);
	static Error _annotate(GUINode &r_node, const Map<String, Ref<GUIComponentInfo>> &p_imports, GUIError &r_error);

public:
	// p_path is used for error messages and to resolve relative @import/@script paths; may be empty.
	static Error compile(const String &p_source, const String &p_path, GUIDocument &r_doc, GUIError &r_error);

	// Resolves p_path relative to the directory of p_from_file (absolute paths are returned as-is).
	static String resolve_path(const String &p_path, const String &p_from_file);
};

#endif // GUI_COMPILER_H
