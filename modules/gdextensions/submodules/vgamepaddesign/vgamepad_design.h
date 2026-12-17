/**************************************************************************/
/*  vgamepad_design.h                                                     */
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

#ifndef GD_VGAMEPAD_DESIGN_H
#define GD_VGAMEPAD_DESIGN_H

#include "core/image.h"
#include "core/reference.h"
#include "scene/main/node.h"
#include "scene/resources/texture.h"

// VGamePadDesign: built-in artwork for on-screen (touch) gamepads.
//
// Every texture comes from INCBIN-embedded PNGs (res/set1/, tables generated
// by tools/gen_res.py):
//   - joystick base ring and knob (for VirtualJoystick),
//   - the D-pad in all 9 states plus its decor ring,
//   - two button templates (style 1 = brushed metal 83 px, style 2 = red
//     glass 256 px), each with a "not pressed" and a "pressed" image,
//   - composited buttons: a template with a glyph drawn into its face.
//
// A glyph is a label or a symbol written "#name". Glyphs are pre-generated
// 128 px coverage masks (tools/gen_glyph_masks.py: Blinker Bold + geometric
// symbols), embedded like the textures:
//   text:    A-Z 0-9 L1 R1 L2 R2 L3 R3 LB RB LT RT ZL ZR SL SR START SELECT
//            MENU BACK HOME OK GO FIRE JUMP RUN
//   symbols: #cross #circle #square #triangle #up #down #left #right #plus
//            #minus #menu #dot #home
// Any other label is composed from the letter/digit masks (lower case is
// upper-cased, unsupported characters are skipped). glyph_effect picks
// engraved / embossed / printed, or a liblfx layer style (bevel, neon, gold,
// carved, outline); glyph_color overrides the auto colour
// (alpha 0 = auto, derived from the template's face colour).
//
// Every label has one size (the cap height follows the face). A label wider
// than the round face gets a pill-shaped button (label_fit = STRETCH, the
// default): the template is cut through the face centre and the centre
// column repeated, so the texture is wider than tall - use its own size.
// debug_draw overlays the label's ink box, the centre, a grid and the face.
//
// GDScript:
//
//   var design = VGamePadDesign.new()
//   design.apply_to($VirtualJoystick)
//   design.setup_button($Jump, "A")                   # TouchScreenButton or TextureButton
//   design.setup_button($Bomb, "#circle", VGamePadDesign.BUTTON_STYLE_2, 160)
//   design.attach_auto_hide($TouchControls)           # hide while a pad is connected
//
class VGamePadAutoHide;

class VGamePadDesign : public Reference {
	GDCLASS(VGamePadDesign, Reference);

public:
	enum DesignSet {
		DESIGN_SET1,
	};

	enum ButtonStyle {
		BUTTON_STYLE_1,
		BUTTON_STYLE_2,
		BUTTON_STYLE_MAX,
	};

	enum GlyphEffect {
		GLYPH_ENGRAVED,
		GLYPH_EMBOSSED,
		GLYPH_PRINTED,
		// Layer-style looks rendered by liblfx (thirdparty/vgplfx):
		GLYPH_BEVEL, // raised glossy glyph: inner bevel + drop shadow
		GLYPH_NEON, // light core with an outer glow (glyph_color = glow colour)
		GLYPH_GOLD, // gold gradient, chisel bevel, dark rim
		GLYPH_CARVED, // cut into the face: inner shadow + lit lower edge
		GLYPH_OUTLINE, // light fill, dark stroke, soft shadow
		GLYPH_EFFECT_MAX,
	};

	// How a label wider than the round face fits.
	enum LabelFit {
		LABEL_FIT_STRETCH, // one label size everywhere: the button grows into a pill (cut at the face centre, centre repeated)
		LABEL_FIT_SHRINK, // the button stays round: the label shrinks
	};

	// Debug overlays drawn over composed buttons (bit flags).
	enum DebugDraw {
		DEBUG_NONE = 0,
		DEBUG_LABEL_BOX = 1, // the label's ink extent (half-coverage edges, sub-pixel): what gets centred
		DEBUG_CENTER = 2, // crosshair through the layout centre (face centre; the middle of a pill)
		DEBUG_GRID = 4, // lines every quarter face radius, symmetric about the centre
		DEBUG_FACE = 8, // the measured face outline (circle, or the pill's stadium)
	};

	enum DPadDirection {
		DPAD_NONE,
		DPAD_UP,
		DPAD_DOWN,
		DPAD_LEFT,
		DPAD_RIGHT,
		DPAD_UP_LEFT,
		DPAD_UP_RIGHT,
		DPAD_DOWN_LEFT,
		DPAD_DOWN_RIGHT,
		DPAD_MAX,
	};

	// Face of a button template, as fractions of the template size.
	struct Face {
		real_t cx, cy, radius;
	};

private:
	DesignSet current_set;
	GlyphEffect glyph_effect;
	Color glyph_color;
	real_t glyph_scale;
	LabelFit label_fit;
	int debug_draw;

	mutable Ref<ImageTexture> joystick_back;
	mutable Ref<ImageTexture> joystick_knob;
	mutable Ref<ImageTexture> dpad[DPAD_MAX];
	mutable Ref<ImageTexture> dpad_decor;
	mutable Ref<ImageTexture> templates[BUTTON_STYLE_MAX][2];
	mutable HashMap<String, Ref<ImageTexture>> buttons;

	static Ref<Image> _load_embedded_image(const uint8_t *p_data, size_t p_size, const String &p_name);
	static Ref<ImageTexture> _texture(const Ref<Image> &p_image);
	Ref<Image> _template_image(ButtonStyle p_style, bool p_pressed, int p_size) const;
	Ref<Image> _composite(const Ref<Image> &p_template, const Vector<float> &p_mask, ButtonStyle p_style) const;
	void _composite_lfx(Image *p_image, const Vector<float> &p_mask, const Color &p_face, real_t p_face_radius) const;
	Vector<float> _place_mask(const Ref<Image> &p_mask, ButtonStyle p_style, bool p_pressed, int p_size, int p_extend) const;
	int _extend_for(const Ref<Image> &p_mask, ButtonStyle p_style, int p_size) const;
	void _draw_debug(Image *p_image, const Vector<float> &p_mask, ButtonStyle p_style, bool p_pressed, int p_extend) const;
	String _key(const String &p_what, ButtonStyle p_style, bool p_pressed, int p_size) const;
	void _clear_cache();
	PoolStringArray _get_glyph_names() const;
	String _glyph_for_label(const String &p_label) const;

protected:
	static void _bind_methods();

public:
	static Face get_face(ButtonStyle p_style, bool p_pressed = false);
	// Pre-generated mask (FORMAT_L8, 128 px) by exact name ("A", "#cross"); null if none.
	static Ref<Image> get_glyph_mask(const String &p_name);
	static PoolStringArray get_glyph_names();
	// Mask for any label: exact mask, else composed from letter/digit masks; null if nothing drawable.
	static Ref<Image> make_glyph_mask_image(const String &p_glyph);
	// Coverage (width*size, 0..1, width = get_button_width) of a glyph laid out in the face of p_style;
	// empty if nothing drawable.
	Vector<float> make_glyph_mask(const String &p_glyph, ButtonStyle p_style, bool p_pressed, int p_size) const;
	// Width of the button made for p_glyph: p_size (0 = the template's) for round buttons, more for a pill.
	int get_button_width(const String &p_glyph, ButtonStyle p_style = BUTTON_STYLE_1, int p_size = 0) const;
	// p_template (size x size) cut through the face centre column and widened by p_extend repeats of it.
	static Ref<Image> stretch_template(const Ref<Image> &p_template, real_t p_center_x, int p_extend);

	Ref<Texture> get_joystick_back() const;
	Ref<Texture> get_joystick_knob() const;
	Ref<Texture> get_dpad(DPadDirection p_direction) const;
	Ref<Texture> get_dpad_decor() const;
	Ref<Texture> get_button_template(ButtonStyle p_style, bool p_pressed) const;

	Ref<Image> make_button_image(const String &p_glyph, ButtonStyle p_style = BUTTON_STYLE_1, bool p_pressed = false, int p_size = 0) const;
	Ref<Image> make_icon_button_image(const Ref<Image> &p_icon, ButtonStyle p_style = BUTTON_STYLE_1, bool p_pressed = false, int p_size = 0) const;
	Ref<Texture> get_button(const String &p_glyph, ButtonStyle p_style = BUTTON_STYLE_1, bool p_pressed = false, int p_size = 0) const;
	Ref<Texture> get_icon_button(const Ref<Texture> &p_icon, ButtonStyle p_style = BUTTON_STYLE_1, bool p_pressed = false, int p_size = 0) const;

	void set_design_set(DesignSet p_set);
	DesignSet get_design_set() const;
	void set_glyph_effect(GlyphEffect p_effect);
	GlyphEffect get_glyph_effect() const;
	void set_glyph_color(const Color &p_color);
	Color get_glyph_color() const;
	void set_glyph_scale(real_t p_scale);
	real_t get_glyph_scale() const;
	void set_label_fit(LabelFit p_fit);
	LabelFit get_label_fit() const;
	void set_debug_draw(int p_flags);
	int get_debug_draw() const;

	// Convenience: apply this design to a VirtualJoystick node.
	void apply_to(Node *p_joystick, const Vector2 &p_sizes = Vector2(-1, -1));
	// Sets normal + pressed textures of a TouchScreenButton or TextureButton.
	void setup_button(Node *p_button, const String &p_glyph, ButtonStyle p_style = BUTTON_STYLE_1, int p_size = 0);

	// Device-aware glyphs (via InputHelper when gdextensions core is built):
	// "Cross" -> "#cross", "DPad Up" -> "#up", "+" -> "#plus", "Start" -> "START".
	static String glyph_for_label(const String &p_label);
	// Glyph of a joypad button (JOY_BUTTON_*) on p_device ("xbox", "playstation",
	// "switch", "steamdeck", "generic"); empty = the device in use / last pad / xbox.
	String get_joy_glyph(int p_joy_button, const String &p_device = String()) const;
	Ref<Texture> get_joy_button(int p_joy_button, ButtonStyle p_style = BUTTON_STYLE_1, bool p_pressed = false, int p_size = 0, const String &p_device = String()) const;
	void setup_joy_button(Node *p_button, int p_joy_button, ButtonStyle p_style = BUTTON_STYLE_1, int p_size = 0, const String &p_device = String());

	// True when at least one joypad (built-in handheld controls included) is connected.
	bool has_gamepad() const;
	// Adds a VGamePadAutoHide child to p_overlay that hides it while a gamepad is in use.
	VGamePadAutoHide *attach_auto_hide(Node *p_overlay, int p_mode = 1);

	VGamePadDesign();
};

// VGamePadAutoHide: hides a touch overlay (its target CanvasItem, the parent
// by default) when the device has physical gamepad buttons.
//   MODE_HIDE_WHEN_CONNECTED - hidden while any non-ignored joypad is connected
//                              (handhelds report their built-in controls as one).
//   MODE_HIDE_ON_PAD_INPUT   - hidden on the first pad button / stick input,
//                              shown again on a screen touch or when the last pad goes.
// ignored_devices: case-insensitive substrings of joypad names to ignore
// (for devices that misreport non-gamepad hardware as a joypad).
class VGamePadAutoHide : public Node {
	GDCLASS(VGamePadAutoHide, Node);

public:
	enum Mode {
		MODE_DISABLED,
		MODE_HIDE_WHEN_CONNECTED,
		MODE_HIDE_ON_PAD_INPUT,
	};

private:
	Mode mode;
	NodePath target_path;
	PoolStringArray ignored_devices;
	real_t axis_threshold;

	Set<int> pads;
	bool pad_used;
	bool hidden;

	bool _ignored(int p_device) const;
	void _update();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_mode(Mode p_mode);
	Mode get_mode() const;
	void set_target_path(const NodePath &p_path);
	NodePath get_target_path() const;
	void set_ignored_devices(const PoolStringArray &p_names);
	PoolStringArray get_ignored_devices() const;
	void set_axis_threshold(real_t p_threshold);
	real_t get_axis_threshold() const;

	void refresh(); // re-read the connected joypads from Input
	bool is_gamepad_present() const;
	bool is_overlay_hidden() const;

	void _joy_connection_changed(int p_device, bool p_connected);
	void handle_event(const Ref<InputEvent> &p_event);

	VGamePadAutoHide();
};

VARIANT_ENUM_CAST(VGamePadDesign::DesignSet);
VARIANT_ENUM_CAST(VGamePadDesign::ButtonStyle);
VARIANT_ENUM_CAST(VGamePadDesign::GlyphEffect);
VARIANT_ENUM_CAST(VGamePadDesign::DPadDirection);
VARIANT_ENUM_CAST(VGamePadDesign::LabelFit);
VARIANT_ENUM_CAST(VGamePadDesign::DebugDraw);
VARIANT_ENUM_CAST(VGamePadAutoHide::Mode);

#endif // GD_VGAMEPAD_DESIGN_H
