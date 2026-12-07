/**************************************************************************/
/*  algui_control.h                                                       */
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

#ifndef ALGUI_CONTROL_H
#define ALGUI_CONTROL_H

#include "scene/gui/control.h"
#include "scene/resources/texture.h"

#include "algui_script.h"

struct ALGUI_HOST;

// AlGuiControl: an al_gui dialog (from an AlGuiScript) as a Control. It owns
// one al_gui host (its own input queue, clock, theme and 32-bit target). The
// target is the control's size divided by pixel_scale; it is shown with
// nearest filtering and only its changed rectangle is uploaded. Input is
// forwarded in target pixels; results come back as signals. In the editor it
// renders (tool mode) but takes no input.
class AlGuiControl : public Control {
	GDCLASS(AlGuiControl, Control);

	ALGUI_HOST *host;
	Ref<AlGuiScript> gui_script;
	String dialog;
	String gui_theme; // a theme of this build; empty = none (nothing is shown)
	Dictionary images;
	int pixel_scale;

	Ref<ImageTexture> texture;
	double clock_rest; // fraction of a millisecond carried over
	bool wanted_text;
	String last_error;

	void _create_host();
	void _free_host();
	void _reload();
	void _resize_host();
	void _upload();
	void _drain_events();
	void _script_changed();
	Size2i _target_size() const;

protected:
	static void _bind_methods();
	void _notification(int p_what);
	void _validate_property(PropertyInfo &property) const;

public:
	void _gui_input(const Ref<InputEvent> &p_event);
	// Parse the script again and reopen the dialog (creates the host when the
	// control has a size, also outside the tree).
	void reload();
	// One frame: advance the GUI by p_ms, emit its events, upload its pixels.
	void step(float p_ms);
	ALGUI_HOST *get_host() const { return host; }

	void set_gui_script(const Ref<AlGuiScript> &p_script);
	Ref<AlGuiScript> get_gui_script() const;
	void set_dialog(const String &p_dialog);
	String get_dialog() const;
	void set_gui_theme(const String &p_theme);
	String get_gui_theme() const;
	String get_configuration_warning() const;
	void set_images(const Dictionary &p_images);
	Dictionary get_images() const;
	void set_pixel_scale(int p_scale);
	int get_pixel_scale() const;

	bool open_dialog(const String &p_name);
	void close_dialog();
	// A message box over the dialog: up to 3 lines (split at \n), up to 3
	// buttons ("&Yes" marks the shortcut). Answer: modal_result(tag, 1..3 or -1).
	bool alert(const String &p_tag, const String &p_message, const PoolStringArray &p_buttons = PoolStringArray());

	bool has_control(const String &p_id) const;
	Rect2 get_control_rect(const String &p_id) const; // in this control's pixels
	int get_value(const String &p_id) const;
	bool set_value(const String &p_id, int p_value);
	String get_text(const String &p_id) const;
	bool set_text(const String &p_id, const String &p_text);
	bool set_control_enabled(const String &p_id, bool p_enabled);
	bool set_control_visible(const String &p_id, bool p_visible);
	bool set_checked(const String &p_id, bool p_checked);

	String get_last_error() const;
	Ref<ImageTexture> get_texture() const;
	PoolStringArray get_theme_names() const;
	static PoolStringArray theme_names();

	static int map_key(int p_godot_scancode);

	AlGuiControl();
	~AlGuiControl();
};

#endif // ALGUI_CONTROL_H
