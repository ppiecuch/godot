/**************************************************************************/
/*  gui_preview_dock.h                                                    */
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

#ifndef GUI_PREVIEW_DOCK_H
#define GUI_PREVIEW_DOCK_H

#include "scene/gui/box_container.h"

class Label;
class Timer;
class Viewport;
class ViewportContainer;

// Side dock that renders the .gui file active in the Script editor, rebuilt
// live from the unsaved text each time it validates. On an error the last good
// preview stays and the error is shown below it.
class GUIPreviewDock : public VBoxContainer {
	GDCLASS(GUIPreviewDock, VBoxContainer);

	static GUIPreviewDock *singleton;

	Label *status;
	ViewportContainer *viewport_container;
	Viewport *viewport;
	Node *preview_root;
	Timer *poll_timer;
	String current_path;

	static String _active_gui_path();
	void _poll_active_file();
	void _clear_preview();

protected:
	static void _bind_methods();

public:
	static GUIPreviewDock *get_singleton() { return singleton; }

	// Called by the .gui text validator with the editor's current text.
	void source_validated(const String &p_text, const String &p_path, bool p_valid, const String &p_error);

	GUIPreviewDock();
	~GUIPreviewDock();
};

#endif // GUI_PREVIEW_DOCK_H
