/**************************************************************************/
/*  algui_control.cpp                                                     */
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

#include "algui_control.h"

#include "core/engine.h"
#include "core/os/input_event.h"
#include "core/os/keyboard.h"
#include "core/os/os.h"
#include "servers/visual_server.h"

#include "al_gfx/al_gui_host.h"

#ifdef DOCTEST
#include "doctest/doctest.h"
#endif

static void _algui_log(int level, const char *message, void *) {
	String m = "al_gui: " + String::utf8(message);
	if (level >= 2) {
		ERR_PRINT(m);
	} else if (level == 1) {
		WARN_PRINT(m);
	} else {
		print_verbose(m);
	}
}

static const char *_theme_arg(const String &p_theme, CharString &r_buf) {
	if (p_theme.empty()) {
		return nullptr;
	}
	r_buf = p_theme.utf8();
	return r_buf.get_data();
}

// ---------------------------------------------------------------------------
// Host lifecycle
// ---------------------------------------------------------------------------

Size2i AlGuiControl::_target_size() const {
	Size2 s = get_size() / MAX(pixel_scale, 1);
	return Size2i(MAX((int)s.x, 0), MAX((int)s.y, 0));
}

void AlGuiControl::_create_host() {
	if (host) {
		return;
	}
	Size2i ts = _target_size();
	if (ts.x < 1 || ts.y < 1) {
		return;
	}
	static bool log_set = false;
	if (!log_set) {
		algui_set_log(_algui_log, nullptr);
		log_set = true;
	}
	if (gui_theme.empty()) { // there is no default theme
		last_error = "no gui_theme selected";
		return;
	}
	CharString tb;
	host = algui_host_create(ts.x, ts.y, _theme_arg(gui_theme, tb));
	if (!host) {
		last_error = String::utf8(algui_host_error());
		ERR_PRINT("AlGuiControl: " + last_error);
		return;
	}
	texture.unref();
	_reload();
}

void AlGuiControl::_free_host() {
	if (host) {
		algui_host_destroy(host);
		host = nullptr;
	}
	texture.unref();
	update();
}

void AlGuiControl::_reload() {
	if (!host) {
		return;
	}
	last_error = String();
	algui_host_close_dialog(host);
	if (gui_script.is_null()) {
		return;
	}
	CharString text = gui_script->get_source().utf8();
	String name = gui_script->get_path().empty() ? String("script") : gui_script->get_path();
	CharString cname = name.utf8();
	if (!algui_host_load_script(host, text.get_data(), cname.get_data())) {
		last_error = String::utf8(algui_host_error());
		ERR_PRINT("AlGuiControl: " + last_error);
		return;
	}
	// images: name -> Texture or Image, for the script's IMAGE / ICON names
	for (const Variant *k = images.next(); k; k = images.next(k)) {
		Variant v = images[*k];
		Ref<Image> img;
		Ref<Texture> tex = v;
		if (tex.is_valid()) {
			img = tex->get_data();
		} else {
			img = v;
		}
		if (img.is_null() || img->empty()) {
			WARN_PRINT("AlGuiControl: image '" + String(*k) + "' has no data.");
			continue;
		}
		if (img->is_compressed() || img->get_format() != Image::FORMAT_RGBA8) {
			img = img->duplicate();
			if (img->is_compressed()) {
				img->decompress();
			}
			img->convert(Image::FORMAT_RGBA8);
		}
		PoolByteArray data = img->get_data();
		CharString iname = String(*k).utf8();
		if (!algui_host_bind_image_rgba(host, iname.get_data(), data.read().ptr(), img->get_width(), img->get_height(), 0)) {
			WARN_PRINT("AlGuiControl: " + String::utf8(algui_host_error()));
		}
	}
	String d = dialog;
	if (d.empty()) {
		PoolStringArray names = gui_script->get_dialog_names();
		if (names.size()) {
			d = names[0];
		}
	}
	if (!d.empty() && !open_dialog(d)) {
		ERR_PRINT("AlGuiControl: " + last_error);
	}
}

void AlGuiControl::reload() {
	if (host) {
		_reload();
	} else {
		_create_host();
	}
}

void AlGuiControl::_resize_host() {
	if (!host) {
		_create_host();
		return;
	}
	Size2i ts = _target_size();
	if (ts.x < 1 || ts.y < 1) {
		_free_host();
		return;
	}
	if (ts.x != algui_host_width(host) || ts.y != algui_host_height(host)) {
		algui_host_resize(host, ts.x, ts.y);
		texture.unref(); // full upload at the new size
	}
}

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------

void AlGuiControl::step(float p_ms) {
	if (!host) {
		return;
	}
	clock_rest += p_ms;
	int ms = (int)clock_rest;
	clock_rest -= ms;
	algui_host_update(host, ms);
	_drain_events();
	if (!host) {
		return; // a signal handler freed the host (theme / script change)
	}
	_upload();

	CursorShape shape = CURSOR_ARROW;
	switch (algui_host_cursor(host)) {
		case ALGUI_CURSOR_BUSY:
			shape = CURSOR_BUSY;
			break;
		case ALGUI_CURSOR_IBEAM:
			shape = CURSOR_IBEAM;
			break;
		default:
			break;
	}
	if (get_default_cursor_shape() != shape) {
		set_default_cursor_shape(shape);
	}
	bool wants = algui_host_wants_text_input(host) && has_focus();
	if (wants != wanted_text && OS::get_singleton()->has_virtual_keyboard()) {
		if (wants) {
			OS::get_singleton()->show_virtual_keyboard("", get_global_rect());
		} else {
			OS::get_singleton()->hide_virtual_keyboard();
		}
	}
	wanted_text = wants;
}

void AlGuiControl::_drain_events() {
	ALGUI_EVENT ev;
	while (host && algui_host_poll_event(host, &ev)) {
		String id = String::utf8(ev.id);
		switch (ev.type) {
			case ALGUI_EVENT_ACTIVATED:
				emit_signal("activated", id, ev.value);
				break;
			case ALGUI_EVENT_CHANGED:
				emit_signal("changed", id, ev.value, String::utf8(ev.text));
				break;
			case ALGUI_EVENT_MODAL_RESULT:
				emit_signal("modal_result", id, ev.value);
				break;
			case ALGUI_EVENT_CLOSED:
				emit_signal("closed", id, ev.value);
				break;
			default:
				break;
		}
	}
}

void AlGuiControl::_upload() {
	int x, y, w, h;
	if (!algui_host_dirty(host, &x, &y, &w, &h)) {
		return;
	}
	const int tw = algui_host_width(host), th = algui_host_height(host);
	if (texture.is_null() || (int)texture->get_width() != tw || (int)texture->get_height() != th) {
		x = 0;
		y = 0;
		w = tw;
		h = th;
	}
	PoolByteArray band;
	band.resize(w * h * 4);
	algui_host_copy_rgba8(host, band.write().ptr(), w * 4, x, y, w, h);
	Ref<Image> img;
	img.instance();
	img->create(w, h, false, Image::FORMAT_RGBA8, band);
	if (w == tw && h == th) {
		if (texture.is_null() || (int)texture->get_width() != tw || (int)texture->get_height() != th) {
			texture.instance();
			texture->create_from_image(img, 0); // nearest, no mipmaps
		} else {
			texture->set_data(img);
		}
	} else {
		VS::get_singleton()->texture_set_data_partial(texture->get_rid(), img, 0, 0, w, h, x, y, 0);
	}
	update();
}

void AlGuiControl::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			set_process_internal(true);
			_create_host();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_free_host();
		} break;
		case NOTIFICATION_RESIZED: {
			if (is_inside_tree()) {
				_resize_host();
			}
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
			step(get_process_delta_time() * 1000.0);
		} break;
		case NOTIFICATION_FOCUS_EXIT: {
			if (host) {
				algui_host_reset_input(host);
			}
		} break;
		case NOTIFICATION_DRAW: {
			if (texture.is_valid() && host) {
				Size2 s(algui_host_width(host) * pixel_scale, algui_host_height(host) * pixel_scale);
				draw_texture_rect(texture, Rect2(Point2(), s), false);
			}
		} break;
	}
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

int AlGuiControl::map_key(int k) {
	if (k >= KEY_A && k <= KEY_Z) {
		return ALGUI_KEY_A + (k - KEY_A);
	}
	if (k >= KEY_0 && k <= KEY_9) {
		return ALGUI_KEY_0 + (k - KEY_0);
	}
	if (k >= KEY_KP_0 && k <= KEY_KP_9) {
		return ALGUI_KEY_0_PAD + (k - KEY_KP_0);
	}
	if (k >= KEY_F1 && k <= KEY_F12) {
		return ALGUI_KEY_F1 + (k - KEY_F1);
	}
	switch (k) {
		case KEY_ESCAPE:
			return ALGUI_KEY_ESC;
		case KEY_QUOTELEFT:
			return ALGUI_KEY_TILDE;
		case KEY_MINUS:
			return ALGUI_KEY_MINUS;
		case KEY_EQUAL:
			return ALGUI_KEY_EQUALS;
		case KEY_BACKSPACE:
			return ALGUI_KEY_BACKSPACE;
		case KEY_TAB:
			return ALGUI_KEY_TAB;
		case KEY_BACKTAB:
			return ALGUI_KEY_TAB;
		case KEY_BRACKETLEFT:
			return ALGUI_KEY_OPENBRACE;
		case KEY_BRACKETRIGHT:
			return ALGUI_KEY_CLOSEBRACE;
		case KEY_ENTER:
			return ALGUI_KEY_ENTER;
		case KEY_SEMICOLON:
			return ALGUI_KEY_COLON;
		case KEY_APOSTROPHE:
			return ALGUI_KEY_QUOTE;
		case KEY_BACKSLASH:
			return ALGUI_KEY_BACKSLASH;
		case KEY_COMMA:
			return ALGUI_KEY_COMMA;
		case KEY_PERIOD:
			return ALGUI_KEY_STOP;
		case KEY_SLASH:
			return ALGUI_KEY_SLASH;
		case KEY_SPACE:
			return ALGUI_KEY_SPACE;
		case KEY_INSERT:
			return ALGUI_KEY_INSERT;
		case KEY_DELETE:
			return ALGUI_KEY_DEL;
		case KEY_HOME:
			return ALGUI_KEY_HOME;
		case KEY_END:
			return ALGUI_KEY_END;
		case KEY_PAGEUP:
			return ALGUI_KEY_PGUP;
		case KEY_PAGEDOWN:
			return ALGUI_KEY_PGDN;
		case KEY_LEFT:
			return ALGUI_KEY_LEFT;
		case KEY_RIGHT:
			return ALGUI_KEY_RIGHT;
		case KEY_UP:
			return ALGUI_KEY_UP;
		case KEY_DOWN:
			return ALGUI_KEY_DOWN;
		case KEY_KP_DIVIDE:
			return ALGUI_KEY_SLASH_PAD;
		case KEY_KP_MULTIPLY:
			return ALGUI_KEY_ASTERISK;
		case KEY_KP_SUBTRACT:
			return ALGUI_KEY_MINUS_PAD;
		case KEY_KP_ADD:
			return ALGUI_KEY_PLUS_PAD;
		case KEY_KP_PERIOD:
			return ALGUI_KEY_DEL_PAD;
		case KEY_KP_ENTER:
			return ALGUI_KEY_ENTER_PAD;
		case KEY_PRINT:
			return ALGUI_KEY_PRTSCR;
		case KEY_PAUSE:
			return ALGUI_KEY_PAUSE;
		default:
			return 0;
	}
}

void AlGuiControl::_gui_input(const Ref<InputEvent> &p_event) {
	if (!host || Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	const int scale = MAX(pixel_scale, 1);
	Ref<InputEventWithModifiers> wm = p_event;
	if (wm.is_valid()) {
		int mods = 0;
		mods |= wm->get_shift() ? ALGUI_MOD_SHIFT : 0;
		mods |= wm->get_control() ? ALGUI_MOD_CTRL : 0;
		mods |= wm->get_alt() ? ALGUI_MOD_ALT : 0;
		mods |= wm->get_metakey() ? ALGUI_MOD_META : 0;
		algui_host_modifiers(host, mods);
	}

	Ref<InputEventMouseMotion> mm = p_event;
	if (mm.is_valid()) {
		Point2 p = mm->get_position() / scale;
		algui_host_mouse_move(host, (int)Math::floor(p.x), (int)Math::floor(p.y));
		accept_event();
		return;
	}
	Ref<InputEventMouseButton> mb = p_event;
	if (mb.is_valid()) {
		Point2 p = mb->get_position() / scale;
		algui_host_mouse_move(host, (int)Math::floor(p.x), (int)Math::floor(p.y));
		switch (mb->get_button_index()) {
			case BUTTON_LEFT:
				algui_host_mouse_button(host, ALGUI_MOUSE_LEFT, mb->is_pressed());
				break;
			case BUTTON_RIGHT:
				algui_host_mouse_button(host, ALGUI_MOUSE_RIGHT, mb->is_pressed());
				break;
			case BUTTON_MIDDLE:
				algui_host_mouse_button(host, ALGUI_MOUSE_MIDDLE, mb->is_pressed());
				break;
			case BUTTON_WHEEL_UP:
				if (mb->is_pressed()) {
					algui_host_wheel(host, 1);
				}
				break;
			case BUTTON_WHEEL_DOWN:
				if (mb->is_pressed()) {
					algui_host_wheel(host, -1);
				}
				break;
			default:
				return;
		}
		if (mb->is_pressed() && get_focus_mode() != FOCUS_NONE && is_inside_tree()) {
			grab_focus();
		}
		accept_event();
		return;
	}
	Ref<InputEventKey> k = p_event;
	if (k.is_valid()) {
		if (!k->is_pressed()) {
			return;
		}
		int key = map_key(k->get_scancode());
		int uc = k->get_unicode();
		if (uc < 32 || uc == 127 || k->get_control() || k->get_metakey()) {
			uc = 0;
		}
		if (key || uc) {
			algui_host_key(host, key, uc);
			accept_event();
		}
	}
}

// ---------------------------------------------------------------------------
// Properties
// ---------------------------------------------------------------------------

void AlGuiControl::_script_changed() {
	_reload();
}

void AlGuiControl::set_gui_script(const Ref<AlGuiScript> &p_script) {
	if (gui_script == p_script) {
		return;
	}
	if (gui_script.is_valid()) {
		gui_script->disconnect("changed", this, "_script_changed");
	}
	gui_script = p_script;
	if (gui_script.is_valid()) {
		gui_script->connect("changed", this, "_script_changed");
	}
	_reload();
	update_configuration_warning();
}

Ref<AlGuiScript> AlGuiControl::get_gui_script() const {
	return gui_script;
}

void AlGuiControl::set_dialog(const String &p_dialog) {
	dialog = p_dialog;
	_reload();
}

String AlGuiControl::get_dialog() const {
	return dialog;
}

void AlGuiControl::set_gui_theme(const String &p_theme) {
	// There is no default theme: until one is set the control shows nothing
	// (and the editor warns). A theme this build lacks (a scene saved by an
	// editor with every theme, run by a one-theme template) is an error.
	String t = p_theme;
	if (!t.empty()) {
		PoolStringArray names = theme_names();
		bool found = false;
		String list;
		for (int i = 0; i < names.size(); i++) {
			found = found || names[i] == t;
			list += (i ? ", " : "") + names[i];
		}
		if (!found) {
			last_error = "theme '" + t + "' is not in this build";
			ERR_PRINT("AlGuiControl: " + last_error + " (" + list + ").");
		}
	}
	if (t == gui_theme) {
		return;
	}
	gui_theme = t;
	// a fresh start in the new theme (or the first host, once a theme is set)
	_free_host();
	_create_host();
	update_configuration_warning();
}

String AlGuiControl::get_gui_theme() const {
	return gui_theme;
}

String AlGuiControl::get_configuration_warning() const {
	String w = Control::get_configuration_warning();
	if (gui_theme.empty()) {
		w += String(w.empty() ? "" : "\n") + TTR("Select a gui_theme: there is no default theme.");
	}
	if (gui_script.is_null()) {
		w += String(w.empty() ? "" : "\n") + TTR("Set a gui_script (an imported .rc resource script).");
	}
	return w;
}

void AlGuiControl::set_images(const Dictionary &p_images) {
	images = p_images;
	_reload();
}

Dictionary AlGuiControl::get_images() const {
	return images;
}

void AlGuiControl::set_pixel_scale(int p_scale) {
	pixel_scale = CLAMP(p_scale, 1, 8);
	if (is_inside_tree()) {
		_resize_host();
		update();
	}
}

int AlGuiControl::get_pixel_scale() const {
	return pixel_scale;
}

void AlGuiControl::_validate_property(PropertyInfo &property) const {
	if (property.name == "gui_theme") {
		String hint;
		PoolStringArray names = theme_names();
		for (int i = 0; i < names.size(); i++) {
			hint += (i ? "," : "") + names[i];
		}
		property.hint = PROPERTY_HINT_ENUM;
		property.hint_string = hint;
	} else if (property.name == "dialog" && gui_script.is_valid()) {
		PoolStringArray names = gui_script->get_dialog_names();
		if (names.size()) {
			String hint;
			for (int i = 0; i < names.size(); i++) {
				hint += (i ? "," : "") + names[i];
			}
			property.hint = PROPERTY_HINT_ENUM_SUGGESTION;
			property.hint_string = hint;
		}
	}
}

// ---------------------------------------------------------------------------
// Script API
// ---------------------------------------------------------------------------

bool AlGuiControl::open_dialog(const String &p_name) {
	ERR_FAIL_COND_V_MSG(!host, false, "AlGuiControl: no host yet (not in the tree, or zero size).");
	CharString n = p_name.utf8();
	if (!algui_host_open_dialog(host, n.get_data())) {
		last_error = String::utf8(algui_host_error());
		return false;
	}
	return true;
}

void AlGuiControl::close_dialog() {
	if (host) {
		algui_host_close_dialog(host);
	}
}

bool AlGuiControl::alert(const String &p_tag, const String &p_message, const PoolStringArray &p_buttons) {
	ERR_FAIL_COND_V(!host, false);
	ERR_FAIL_COND_V_MSG(p_buttons.size() > 3, false, "An alert has at most 3 buttons.");
	Vector<String> lines = p_message.split("\n");
	ERR_FAIL_COND_V_MSG(lines.size() > 3, false, "An alert has at most 3 lines.");
	CharString t = p_tag.utf8();
	CharString l[3], b[3];
	const char *lp[3] = { nullptr, nullptr, nullptr };
	const char *bp[3] = { nullptr, nullptr, nullptr };
	for (int i = 0; i < lines.size(); i++) {
		l[i] = lines[i].utf8();
		lp[i] = l[i].get_data();
	}
	if (p_buttons.size() == 0) {
		bp[0] = "OK";
	}
	for (int i = 0; i < p_buttons.size(); i++) {
		b[i] = p_buttons[i].utf8();
		bp[i] = b[i].get_data();
	}
	return algui_host_alert(host, t.get_data(), lp[0], lp[1], lp[2], bp[0], bp[1], bp[2]) != 0;
}

bool AlGuiControl::has_control(const String &p_id) const {
	CharString id = p_id.utf8();
	return host && algui_host_has(host, id.get_data());
}

Rect2 AlGuiControl::get_control_rect(const String &p_id) const {
	int x, y, w, h;
	CharString id = p_id.utf8();
	if (!host || !algui_host_rect(host, id.get_data(), &x, &y, &w, &h)) {
		return Rect2();
	}
	const int s = pixel_scale;
	return Rect2(x * s, y * s, w * s, h * s);
}

int AlGuiControl::get_value(const String &p_id) const {
	CharString id = p_id.utf8();
	return host ? algui_host_get_value(host, id.get_data()) : 0;
}

bool AlGuiControl::set_value(const String &p_id, int p_value) {
	CharString id = p_id.utf8();
	return host && algui_host_set_value(host, id.get_data(), p_value);
}

String AlGuiControl::get_text(const String &p_id) const {
	CharString id = p_id.utf8();
	const char *t = host ? algui_host_get_text(host, id.get_data()) : nullptr;
	return t ? String::utf8(t) : String();
}

bool AlGuiControl::set_text(const String &p_id, const String &p_text) {
	CharString id = p_id.utf8(), t = p_text.utf8();
	return host && algui_host_set_text(host, id.get_data(), t.get_data());
}

bool AlGuiControl::set_control_enabled(const String &p_id, bool p_enabled) {
	CharString id = p_id.utf8();
	return host && algui_host_set_enabled(host, id.get_data(), p_enabled);
}

bool AlGuiControl::set_control_visible(const String &p_id, bool p_visible) {
	CharString id = p_id.utf8();
	return host && algui_host_set_visible(host, id.get_data(), p_visible);
}

bool AlGuiControl::set_checked(const String &p_id, bool p_checked) {
	CharString id = p_id.utf8();
	return host && algui_host_set_checked(host, id.get_data(), p_checked);
}

String AlGuiControl::get_last_error() const {
	return last_error;
}

Ref<ImageTexture> AlGuiControl::get_texture() const {
	return texture;
}

PoolStringArray AlGuiControl::get_theme_names() const {
	return theme_names();
}

PoolStringArray AlGuiControl::theme_names() {
	PoolStringArray names;
	for (int i = 0; i < algui_theme_count(); i++) {
		names.push_back(String::utf8(algui_theme_name(i)));
	}
	return names;
}

void AlGuiControl::_bind_methods() {
	ClassDB::bind_method(D_METHOD("_gui_input"), &AlGuiControl::_gui_input);
	ClassDB::bind_method(D_METHOD("_script_changed"), &AlGuiControl::_script_changed);

	ClassDB::bind_method(D_METHOD("set_gui_script", "script"), &AlGuiControl::set_gui_script);
	ClassDB::bind_method(D_METHOD("get_gui_script"), &AlGuiControl::get_gui_script);
	ClassDB::bind_method(D_METHOD("set_dialog", "dialog"), &AlGuiControl::set_dialog);
	ClassDB::bind_method(D_METHOD("get_dialog"), &AlGuiControl::get_dialog);
	ClassDB::bind_method(D_METHOD("set_gui_theme", "theme"), &AlGuiControl::set_gui_theme);
	ClassDB::bind_method(D_METHOD("get_gui_theme"), &AlGuiControl::get_gui_theme);
	ClassDB::bind_method(D_METHOD("set_images", "images"), &AlGuiControl::set_images);
	ClassDB::bind_method(D_METHOD("get_images"), &AlGuiControl::get_images);
	ClassDB::bind_method(D_METHOD("set_pixel_scale", "scale"), &AlGuiControl::set_pixel_scale);
	ClassDB::bind_method(D_METHOD("get_pixel_scale"), &AlGuiControl::get_pixel_scale);

	ClassDB::bind_method(D_METHOD("step", "ms"), &AlGuiControl::step);
	ClassDB::bind_method(D_METHOD("reload"), &AlGuiControl::reload);
	ClassDB::bind_method(D_METHOD("open_dialog", "name"), &AlGuiControl::open_dialog);
	ClassDB::bind_method(D_METHOD("close_dialog"), &AlGuiControl::close_dialog);
	ClassDB::bind_method(D_METHOD("alert", "tag", "message", "buttons"), &AlGuiControl::alert, DEFVAL(PoolStringArray()));
	ClassDB::bind_method(D_METHOD("has_control", "id"), &AlGuiControl::has_control);
	ClassDB::bind_method(D_METHOD("get_control_rect", "id"), &AlGuiControl::get_control_rect);
	ClassDB::bind_method(D_METHOD("get_value", "id"), &AlGuiControl::get_value);
	ClassDB::bind_method(D_METHOD("set_value", "id", "value"), &AlGuiControl::set_value);
	ClassDB::bind_method(D_METHOD("get_text", "id"), &AlGuiControl::get_text);
	ClassDB::bind_method(D_METHOD("set_text", "id", "text"), &AlGuiControl::set_text);
	ClassDB::bind_method(D_METHOD("set_control_enabled", "id", "enabled"), &AlGuiControl::set_control_enabled);
	ClassDB::bind_method(D_METHOD("set_control_visible", "id", "visible"), &AlGuiControl::set_control_visible);
	ClassDB::bind_method(D_METHOD("set_checked", "id", "checked"), &AlGuiControl::set_checked);
	ClassDB::bind_method(D_METHOD("get_last_error"), &AlGuiControl::get_last_error);
	ClassDB::bind_method(D_METHOD("get_texture"), &AlGuiControl::get_texture);
	ClassDB::bind_method(D_METHOD("get_theme_names"), &AlGuiControl::get_theme_names);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "gui_script", PROPERTY_HINT_RESOURCE_TYPE, "AlGuiScript"), "set_gui_script", "get_gui_script");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "dialog"), "set_dialog", "get_dialog");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "gui_theme"), "set_gui_theme", "get_gui_theme");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "images"), "set_images", "get_images");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "pixel_scale", PROPERTY_HINT_RANGE, "1,8,1"), "set_pixel_scale", "get_pixel_scale");

	ADD_SIGNAL(MethodInfo("activated", PropertyInfo(Variant::STRING, "id"), PropertyInfo(Variant::INT, "value")));
	ADD_SIGNAL(MethodInfo("changed", PropertyInfo(Variant::STRING, "id"), PropertyInfo(Variant::INT, "value"), PropertyInfo(Variant::STRING, "text")));
	ADD_SIGNAL(MethodInfo("modal_result", PropertyInfo(Variant::STRING, "tag"), PropertyInfo(Variant::INT, "value")));
	ADD_SIGNAL(MethodInfo("closed", PropertyInfo(Variant::STRING, "id"), PropertyInfo(Variant::INT, "value")));
}

AlGuiControl::AlGuiControl() :
		host(nullptr),
		pixel_scale(1),
		clock_rest(0),
		wanted_text(false) {
	set_focus_mode(FOCUS_ALL);
	set_clip_contents(true);
}

AlGuiControl::~AlGuiControl() {
	if (host) {
		algui_host_destroy(host);
		host = nullptr;
	}
}

// --- Doctests ---
#ifdef DOCTEST

static const char *_test_rc =
		"DIALOG main 0, 0, 200, 120\n"
		"FRAME NONE\n"
		"BEGIN\n"
		"    CHECKBOX \"&Mute\", ID_MUTE, 8, 8\n"
		"    PUSHBUTTON \"Go\", ID_GO, 8, 40, 60, AUTO\n"
		"    EDITTEXT ID_NAME, 80, 40, 100, AUTO, \"x\", LIMIT 20\n"
		"    SLIDER ID_VOL, 8, 80, 150, AUTO, MAX 100, VALUE 30\n"
		"    PICTURE ID_PIC, 180, 8, 8, 8, IMAGE red\n"
		"END\n"
		"DIALOG other 0, 0, 100, 50\n"
		"BEGIN\n"
		"END\n";

static Ref<AlGuiScript> _test_script(const char *p_text = _test_rc) {
	Ref<AlGuiScript> s;
	s.instance();
	s->set_source(p_text);
	return s;
}

static void _frames(AlGuiControl *c, int n) {
	for (int i = 0; i < n; i++) {
		c->step(20);
	}
}

static void _click(AlGuiControl *c, const Point2 &p) {
	Ref<InputEventMouseMotion> mm;
	mm.instance();
	mm->set_position(p);
	c->_gui_input(mm);
	for (int down = 1; down >= 0; down--) {
		Ref<InputEventMouseButton> mb;
		mb.instance();
		mb->set_position(p);
		mb->set_button_index(BUTTON_LEFT);
		mb->set_pressed(down);
		c->_gui_input(mb);
		_frames(c, 2);
	}
}

static void _key(AlGuiControl *c, uint32_t scancode, uint32_t unicode = 0) {
	Ref<InputEventKey> k;
	k.instance();
	k->set_scancode(scancode);
	k->set_unicode(unicode);
	k->set_pressed(true);
	c->_gui_input(k);
	_frames(c, 2);
}

static AlGuiControl *_test_control(int scale = 1) {
	AlGuiControl *c = memnew(AlGuiControl);
	c->set_size(Size2(200, 120) * scale);
	c->set_pixel_scale(scale);
	c->set_gui_theme(AlGuiControl::theme_names()[0]); // no default theme: the test names one
	c->set_gui_script(_test_script());
	Dictionary images;
	Ref<Image> red;
	red.instance();
	red->create(8, 8, false, Image::FORMAT_RGBA8);
	red->fill(Color(1, 0, 0));
	images["red"] = red;
	c->set_images(images);
	c->reload();
	_frames(c, 3);
	return c;
}

TEST_SUITE("algfx algui") {
	TEST_CASE("[AlGuiScript] dialog names and parse errors") {
		Ref<AlGuiScript> s = _test_script();
		PoolStringArray names = s->get_dialog_names();
		REQUIRE(names.size() == 2);
		CHECK(names[0] == "main");
		CHECK(names[1] == "other");
		CHECK(s->get_error().empty());
		// commented-out dialogs are not listed
		CHECK(AlGuiScript::scan_dialog_names("// DIALOG a 0,0,1,1\n/* DIALOG b 0,0,1,1\n*/ dialog c 0, 0, 1, 1\n").size() == 1);
		s->set_source("DIALOG d 0, 0, 10, 10\nBEGIN\n  BOGUS ID_X\nEND\n");
		CHECK(s->get_error().begins_with("3: "));
	}

	TEST_CASE("[AlGuiControl] key mapping") {
		CHECK(AlGuiControl::map_key(KEY_A) == ALGUI_KEY_A);
		CHECK(AlGuiControl::map_key(KEY_Z) == ALGUI_KEY_Z);
		CHECK(AlGuiControl::map_key(KEY_7) == ALGUI_KEY_7);
		CHECK(AlGuiControl::map_key(KEY_KP_5) == ALGUI_KEY_5_PAD);
		CHECK(AlGuiControl::map_key(KEY_F12) == ALGUI_KEY_F12);
		CHECK(AlGuiControl::map_key(KEY_ENTER) == ALGUI_KEY_ENTER);
		CHECK(AlGuiControl::map_key(KEY_KP_ENTER) == ALGUI_KEY_ENTER_PAD);
		CHECK(AlGuiControl::map_key(KEY_ESCAPE) == ALGUI_KEY_ESC);
		CHECK(AlGuiControl::map_key(KEY_DELETE) == ALGUI_KEY_DEL);
		CHECK(AlGuiControl::map_key(KEY_SHIFT) == 0);
	}

	TEST_CASE("[AlGuiControl] host, first dialog, texture, images") {
		AlGuiControl *c = _test_control();
		REQUIRE(c->get_host());
		CHECK(c->get_last_error().empty());
		CHECK(c->has_control("ID_MUTE"));
		CHECK_FALSE(c->has_control("ID_NOPE"));
		REQUIRE(c->get_texture().is_valid());
		CHECK(c->get_texture()->get_width() == 200);
		CHECK(c->get_texture()->get_height() == 120);
		CHECK(c->get_value("ID_VOL") == 30);
		// the bound image is drawn by the PICTURE
		unsigned char px[4];
		algui_host_copy_rgba8(c->get_host(), px, 4, 183, 11, 1, 1);
		CHECK(px[0] == 255);
		CHECK(px[1] == 0);
		CHECK(px[3] == 255);
		CHECK(c->open_dialog("other"));
		CHECK_FALSE(c->has_control("ID_MUTE"));
		CHECK_FALSE(c->open_dialog("nope"));
		CHECK_FALSE(c->get_last_error().empty());
		memdelete(c);
	}

	TEST_CASE("[AlGuiControl] clicks, signals, values, text input") {
		AlGuiControl *c = _test_control();
		Ref<Reference> sink;
		sink.instance();
		c->connect("activated", sink.ptr(), "set_meta");
		c->connect("modal_result", sink.ptr(), "set_meta");

		Rect2 go = c->get_control_rect("ID_GO");
		REQUIRE(go.size.x > 0);
		_click(c, go.position + go.size / 2);
		_frames(c, 5);
		CHECK(sink->has_meta("ID_GO"));

		Rect2 mute = c->get_control_rect("ID_MUTE");
		CHECK(c->get_value("ID_MUTE") == 0);
		_frames(c, 20); // out of the double-click window
		_click(c, mute.position + Vector2(4, mute.size.y / 2));
		_frames(c, 5);
		CHECK(c->get_value("ID_MUTE") == 1);
		CHECK(c->set_value("ID_MUTE", 0));
		CHECK(c->get_value("ID_MUTE") == 0);

		CHECK(c->set_text("ID_NAME", ""));
		Rect2 name = c->get_control_rect("ID_NAME");
		_frames(c, 20);
		_click(c, name.position + name.size / 2);
		_frames(c, 20); // keys wait out the double-click window
		_key(c, KEY_A, 'a');
		_key(c, KEY_B, 'b');
		_key(c, 0, 0x017C); // U+017C, typed text only
		_frames(c, 5);
		CHECK(c->get_text("ID_NAME") == String::utf8("ab\xC5\xBC"));

		PoolStringArray buttons;
		buttons.push_back("&Yes");
		buttons.push_back("&No");
		CHECK(c->alert("ask", "Sure?\nReally?", buttons));
		_frames(c, 5);
		_key(c, KEY_ESCAPE);
		_frames(c, 5);
		REQUIRE(sink->has_meta("ask"));
		CHECK(int(sink->get_meta("ask")) == -1);
		memdelete(c);
	}

	TEST_CASE("[AlGuiControl] pixel_scale maps input and rects") {
		AlGuiControl *c = _test_control(2);
		REQUIRE(c->get_host());
		CHECK(algui_host_width(c->get_host()) == 200);
		CHECK(c->get_texture()->get_width() == 200);
		Rect2 mute = c->get_control_rect("ID_MUTE");
		CHECK(mute.position.x == 16); // 8 target pixels * 2
		_click(c, mute.position + Vector2(8, mute.size.y / 2));
		_frames(c, 5);
		CHECK(c->get_value("ID_MUTE") == 1);
		memdelete(c);
	}

	TEST_CASE("[AlGuiControl] themes and bad scripts") {
		PoolStringArray themes = AlGuiControl::theme_names();
		CHECK(themes.size() >= 1);
		AlGuiControl *c = _test_control();
		if (themes.size() > 1) {
			c->set_gui_theme(themes[1]);
			CHECK(c->get_gui_theme() == themes[1]);
			REQUIRE(c->get_host());
			_frames(c, 2);
			CHECK(c->has_control("ID_MUTE")); // a fresh start: script reopened
		}
		// no default theme: none, or one the build lacks, shows nothing
		_print_error_enabled = false;
		c->set_gui_theme("no-such-theme");
		_print_error_enabled = true;
		CHECK(c->get_gui_theme() == "no-such-theme");
		CHECK_FALSE(c->get_host());
		CHECK(c->get_last_error().find("no-such-theme") != -1);
		c->set_gui_theme("");
		CHECK_FALSE(c->get_host());
		CHECK(c->get_configuration_warning().find("gui_theme") != -1);
		c->set_gui_theme(themes[0]);
		CHECK(c->get_host());
		CHECK(c->get_configuration_warning().empty());
		AlGuiControl *fresh = memnew(AlGuiControl);
		CHECK(fresh->get_gui_theme().empty()); // nothing chosen for the user
		memdelete(fresh);

		_print_error_enabled = false;
		c->set_gui_script(_test_script("DIALOG d 0, 0, 10, 10\nBEGIN\n  BOGUS\nEND\n"));
		_print_error_enabled = true;
		CHECK(c->get_last_error().find(":3:") != -1);
		_frames(c, 2); // no dialog, no crash
		CHECK_FALSE(c->has_control("ID_MUTE"));
		memdelete(c);
	}
}

#endif // DOCTEST
