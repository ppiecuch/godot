/**************************************************************************/
/*  algui_script.h                                                        */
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

#ifndef ALGUI_SCRIPT_H
#define ALGUI_SCRIPT_H

#include "core/resource.h"

// AlGuiScript: an al_gui resource script (.rc text: DIALOGs and MENUs, see
// thirdparty/al_gfx/al_gui_res.h). Made by the .rc importer, used by
// AlGuiControl.
class AlGuiScript : public Resource {
	GDCLASS(AlGuiScript, Resource);

	String source;

protected:
	static void _bind_methods();

public:
	void set_source(const String &p_source);
	String get_source() const;

	// Names of the DIALOGs in the script, in order.
	PoolStringArray get_dialog_names() const;
	// "" if the script parses, else "line: message".
	String get_error() const;

	// Test parse (no theme needed). r_line is 1-based, 0 if unknown.
	static bool check(const String &p_text, const String &p_name, int &r_line, String &r_message);
	static PoolStringArray scan_dialog_names(const String &p_text);
};

#endif // ALGUI_SCRIPT_H
