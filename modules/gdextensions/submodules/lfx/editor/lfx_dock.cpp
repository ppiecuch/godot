/*************************************************************************/
/*  lfx_dock.cpp                                                         */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

#ifdef TOOLS_ENABLED

#include "lfx_dock.h"

#include "core/io/config_file.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/os/dir_access.h"
#include "core/os/file_access.h"
#include "core/os/os.h"
#include "core/project_settings.h"
#include "editor/editor_file_dialog.h"
#include "editor/editor_file_system.h"
#include "editor/editor_node.h"
#include "editor/editor_scale.h"
#include "editor/editor_settings.h"
#include "editor/filesystem_dock.h"
#include "scene/gui/button.h"
#include "scene/gui/check_box.h"
#include "scene/gui/color_picker.h"
#include "scene/gui/dialogs.h"
#include "scene/gui/grid_container.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/option_button.h"
#include "scene/gui/progress_bar.h"
#include "scene/gui/scroll_container.h"
#include "scene/gui/separator.h"
#include "scene/gui/spin_box.h"
#include "scene/gui/split_container.h"
#include "scene/gui/text_edit.h"
#include "scene/gui/texture_rect.h"
#include "scene/gui/tree.h"
#include "scene/main/timer.h"
#include "scene/resources/texture.h"

#include "../lfx_godot.h"
#include "lfx/io.h"
#include "lfx_style_doc.h"

using namespace lfx_godot;

static bool is_preset_file(const String &p) {
	return p.get_extension().to_lower() == "lfxpreset";
}
static bool is_style_file(const String &p) {
	return p.get_extension().to_lower() == "lfxstyle";
}
static bool is_yaml_style(const String &p) {
	return p.to_lower().ends_with(".lfx.yaml");
}

// =============================================================================================
// Construction

LfxDock::LfxDock() {
	busy = false;
	cancel_requested = false;
	scan_cancel = false;
	worker_renderer.instance();
	main_renderer.instance();
	_build_ui();
}

LfxDock::~LfxDock() {
	cancel_requested = true;
	scan_cancel = true;
	if (thread.is_started()) {
		thread.wait_to_finish();
	}
	if (scan_thread.is_started()) {
		scan_thread.wait_to_finish();
	}
}

Control *LfxDock::_row(GridContainer *p_grid, const String &p_label, Control *p_control) {
	Label *l = memnew(Label);
	l->set_text(p_label);
	p_grid->add_child(l);
	p_control->set_h_size_flags(SIZE_EXPAND_FILL);
	p_grid->add_child(p_control);
	return p_control;
}

OptionButton *LfxDock::_option(const Vector<String> &p_items, const String &p_prop) {
	OptionButton *o = memnew(OptionButton);
	for (int i = 0; i < p_items.size(); ++i) {
		o->add_item(p_items[i], i);
	}
	if (!p_prop.empty()) {
		o->connect("item_selected", this, "_option_changed", varray(p_prop));
	}
	o->set_clip_text(true);
	return o;
}

SpinBox *LfxDock::_spin(double p_min, double p_max, double p_step, const String &p_prop) {
	SpinBox *s = memnew(SpinBox);
	s->set_min(p_min);
	s->set_max(p_max);
	s->set_step(p_step);
	if (!p_prop.empty()) {
		s->connect("value_changed", this, "_spin_changed", varray(p_prop));
	}
	return s;
}

static Vector<String> items(const char *const *p, int n) {
	Vector<String> v;
	for (int i = 0; i < n; ++i) {
		v.push_back(p[i]);
	}
	return v;
}
#define ITEMS(...)                                      \
	([]() {                                             \
		static const char *const a[] = { __VA_ARGS__ }; \
		return items(a, int(sizeof(a) / sizeof(a[0]))); \
	}())

void LfxDock::_build_ui() {
	// Three panes (library | preset settings | preview + output), placed by _apply_layout(): side by side
	// when the dock is wide (bottom panel), stacked when it is tall (side dock).
	pane_library = memnew(VBoxContainer);
	pane_library->set_h_size_flags(SIZE_EXPAND_FILL);
	pane_library->set_v_size_flags(SIZE_EXPAND_FILL);

	// Toolbar.
	HBoxContainer *bar = memnew(HBoxContainer);
	pane_library->add_child(bar);
	filter = memnew(LineEdit);
	filter->set_placeholder(TTR("Filter presets and styles"));
	filter->set_clear_button_enabled(true);
	filter->set_h_size_flags(SIZE_EXPAND_FILL);
	filter->connect("text_changed", this, "_filter_changed");
	bar->add_child(filter);
	new_preset_button = memnew(Button);
	new_preset_button->set_flat(true);
	new_preset_button->set_tooltip(TTR("New preset from the current settings..."));
	new_preset_button->connect("pressed", this, "_new_preset");
	bar->add_child(new_preset_button);
	save_button = memnew(Button);
	save_button->set_flat(true);
	save_button->set_tooltip(TTR("Save the preset"));
	save_button->connect("pressed", this, "_save_pressed");
	bar->add_child(save_button);
	unhide_all_button = memnew(Button);
	unhide_all_button->set_flat(true);
	unhide_all_button->set_tooltip(TTR("Unhide all"));
	unhide_all_button->connect("pressed", this, "_unhide_all");
	bar->add_child(unhide_all_button);
	refresh_button = memnew(Button);
	refresh_button->set_flat(true);
	refresh_button->set_tooltip(TTR("Rescan the project"));
	refresh_button->connect("pressed", this, "_refresh");
	bar->add_child(refresh_button);

	show_hidden = memnew(CheckBox);
	show_hidden->set_text(TTR("Show hidden"));
	show_hidden->connect("toggled", this, "_show_hidden_toggled");
	pane_library->add_child(show_hidden);

	tree = memnew(Tree);
	tree->set_hide_root(true);
	tree->set_columns(2);
	tree->set_column_expand(1, true);
	tree->set_column_min_width(0, 3);
	tree->set_column_min_width(1, 2);
	tree->set_v_size_flags(SIZE_EXPAND_FILL);
	tree->set_allow_rmb_select(true);
	tree->connect("item_selected", this, "_tree_selected");
	tree->connect("item_activated", this, "_tree_activated");
	tree->connect("item_rmb_selected", this, "_tree_rmb");
	tree->connect("empty_tree_rmb_selected", this, "_tree_empty_rmb");
	tree->connect("item_edited", this, "_tree_edited");
	pane_library->add_child(tree);
	tree_menu = memnew(PopupMenu);
	tree_menu->connect("id_pressed", this, "_menu_id");
	add_child(tree_menu);

	pane_settings = memnew(ScrollContainer);
	pane_settings->set_enable_h_scroll(false);
	pane_settings->set_h_size_flags(SIZE_EXPAND_FILL);
	pane_settings->set_v_size_flags(SIZE_EXPAND_FILL);
	VBoxContainer *panel = memnew(VBoxContainer);
	panel->set_h_size_flags(SIZE_EXPAND_FILL);
	pane_settings->add_child(panel);

	preset_title = memnew(Label);
	preset_title->set_clip_text(true);
	panel->add_child(preset_title);

	// Label settings.
	GridContainer *g = memnew(GridContainer);
	g->set_columns(2);
	panel->add_child(g);
	style_file = memnew(OptionButton);
	style_file->set_clip_text(true);
	style_file->connect("item_selected", this, "_style_file_selected");
	_row(g, TTR("Style"), style_file);
	style_name = memnew(OptionButton);
	style_name->set_clip_text(true);
	style_name->connect("item_selected", this, "_style_name_selected");
	_row(g, "", style_name);

	HBoxContainer *font_row = memnew(HBoxContainer);
	font_path = memnew(LineEdit);
	font_path->set_placeholder("res://fonts/font.ttf");
	font_path->set_h_size_flags(SIZE_EXPAND_FILL);
	font_path->connect("text_changed", this, "_line_changed", varray("font"));
	font_row->add_child(font_path);
	font_browse = memnew(Button);
	font_browse->set_text("...");
	font_browse->connect("pressed", this, "_browse", varray("font"));
	font_row->add_child(font_browse);
	_row(g, TTR("Font"), font_row);

	HBoxContainer *size_row = memnew(HBoxContainer);
	size = _spin(1, 1024, 0.5, "size");
	size->set_suffix("px");
	size->set_allow_greater(true);
	size->set_h_size_flags(SIZE_EXPAND_FILL);
	size_row->add_child(size);
	hinting = _option(ITEMS("No hinting", "Light", "Normal"), "hinting");
	hinting->set_tooltip(TTR("Hinting"));
	size_row->add_child(hinting);
	kerning = memnew(CheckBox);
	kerning->set_text(TTR("Kerning"));
	kerning->connect("toggled", this, "_check_toggled", varray("kerning"));
	size_row->add_child(kerning);
	_row(g, TTR("Size"), size_row);

	mode = _option(ITEMS("Single label", "One label per line"), "mode");
	_row(g, TTR("Mode"), mode);

	text = memnew(TextEdit);
	text->set_custom_minimum_size(Size2(0, 64 * EDSCALE));
	text->connect("text_changed", this, "_text_changed");
	text->connect("cursor_changed", this, "_text_changed");
	_row(g, TTR("Text"), text);

	HBoxContainer *tf_row = memnew(HBoxContainer);
	text_file = memnew(LineEdit);
	text_file->set_placeholder(TTR("or a .txt / .csv file"));
	text_file->set_h_size_flags(SIZE_EXPAND_FILL);
	text_file->connect("text_changed", this, "_line_changed", varray("text_file"));
	tf_row->add_child(text_file);
	text_file_browse = memnew(Button);
	text_file_browse->set_text("...");
	text_file_browse->connect("pressed", this, "_browse", varray("text_file"));
	tf_row->add_child(text_file_browse);
	_row(g, "", tf_row);

	HBoxContainer *layout_row = memnew(HBoxContainer);
	align = _option(ITEMS("Left", "Center", "Right"), "align");
	layout_row->add_child(align);
	line_spacing = _spin(-256, 256, 1, "line_spacing");
	line_spacing->set_tooltip(TTR("Line spacing (px)"));
	layout_row->add_child(line_spacing);
	tracking = _spin(-256, 256, 1, "tracking");
	tracking->set_tooltip(TTR("Tracking (px)"));
	layout_row->add_child(tracking);
	_row(g, TTR("Layout"), layout_row);

	// Render options ("Project default" = the lfx/render/* project settings).
	panel->add_child(memnew(HSeparator));
	GridContainer *r = memnew(GridContainer);
	r->set_columns(2);
	panel->add_child(r);
	gradient_scope = _option(ITEMS("Project default", "Glyph", "Label"), "render_gradient_scope");
	_row(r, TTR("Gradient scope"), gradient_scope);
	HBoxContainer *es_row = memnew(HBoxContainer);
	effect_scale_mode = _option(ITEMS("Project default", "Auto", "Off", "Factor"), "");
	effect_scale_mode->connect("item_selected", this, "_effect_scale_mode_selected");
	es_row->add_child(effect_scale_mode);
	effect_scale = _spin(0.01, 16, 0.01, "");
	effect_scale->connect("value_changed", this, "_effect_scale_changed");
	es_row->add_child(effect_scale);
	_row(r, TTR("Effect scale"), es_row);
	HBoxContainer *m_row = memnew(HBoxContainer);
	margin_mode = _option(ITEMS("Project default", "Auto", "Pixels"), "render_margin_mode");
	m_row->add_child(margin_mode);
	margin = _spin(0, 256, 1, "render_margin");
	m_row->add_child(margin);
	_row(r, TTR("Margin"), m_row);
	crop = _option(ITEMS("Project default", "On", "Off"), "render_crop");
	_row(r, TTR("Crop"), crop);
	quantize = _option(ITEMS("Project default", "Round", "Truncate"), "render_quantize");
	quantize->set_tooltip(TTR("8-bit conversion: Round (as lfx-render) or Truncate (as Godot's Image::convert)"));
	_row(r, TTR("8-bit"), quantize);
	HBoxContainer *bg_row = memnew(HBoxContainer);
	background_mode = _option(ITEMS("Project default", "Transparent", "Color"), "render_background_mode");
	bg_row->add_child(background_mode);
	background = memnew(ColorPickerButton);
	background->set_custom_minimum_size(Size2(32 * EDSCALE, 0));
	background->connect("color_changed", this, "_color_changed", varray("render_background"));
	bg_row->add_child(background);
	_row(r, TTR("Background"), bg_row);

	// Preview and output.
	pane_output = memnew(ScrollContainer);
	pane_output->set_enable_h_scroll(false);
	pane_output->set_h_size_flags(SIZE_EXPAND_FILL);
	pane_output->set_v_size_flags(SIZE_EXPAND_FILL);
	panel = memnew(VBoxContainer);
	panel->set_h_size_flags(SIZE_EXPAND_FILL);
	panel->set_v_size_flags(SIZE_EXPAND_FILL);
	pane_output->add_child(panel);
	HBoxContainer *pv_bar = memnew(HBoxContainer);
	panel->add_child(pv_bar);
	zoom = _option(ITEMS("Fit", "1x", "2x", "4x"), "");
	zoom->connect("item_selected", this, "_zoom_selected");
	pv_bar->add_child(zoom);
	pv_bar->add_spacer();
	prev_line = memnew(Button);
	prev_line->set_flat(true);
	prev_line->connect("pressed", this, "_step_line", varray(-1));
	pv_bar->add_child(prev_line);
	line_label = memnew(Label);
	pv_bar->add_child(line_label);
	next_line = memnew(Button);
	next_line->set_flat(true);
	next_line->connect("pressed", this, "_step_line", varray(1));
	pv_bar->add_child(next_line);

	Control *pv = memnew(Control);
	pv->set_custom_minimum_size(Size2(0, 120 * EDSCALE));
	pv->set_clip_contents(true);
	pv->set_v_size_flags(SIZE_EXPAND_FILL); // the preview takes the room the output rows leave
	panel->add_child(pv);
	checker = memnew(TextureRect);
	checker->set_stretch_mode(TextureRect::STRETCH_TILE);
	checker->set_expand(true);
	checker->set_anchors_and_margins_preset(PRESET_WIDE);
	pv->add_child(checker);
	preview = memnew(TextureRect);
	preview->set_expand(true);
	preview->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
	preview->set_anchors_and_margins_preset(PRESET_WIDE);
	pv->add_child(preview);

	// Output.
	panel->add_child(memnew(HSeparator));
	GridContainer *o = memnew(GridContainer);
	o->set_columns(2);
	panel->add_child(o);
	HBoxContainer *dir_row = memnew(HBoxContainer);
	out_dir = memnew(LineEdit);
	out_dir->set_h_size_flags(SIZE_EXPAND_FILL);
	out_dir->connect("text_changed", this, "_line_changed", varray("output_dir"));
	dir_row->add_child(out_dir);
	out_dir_browse = memnew(Button);
	out_dir_browse->set_text("...");
	out_dir_browse->connect("pressed", this, "_browse", varray("output_dir"));
	dir_row->add_child(out_dir_browse);
	_row(o, TTR("Folder"), dir_row);
	HBoxContainer *pre_row = memnew(HBoxContainer);
	prefix_mode = _option(ITEMS("Preset name", "Custom"), "output_prefix_mode");
	pre_row->add_child(prefix_mode);
	prefix = memnew(LineEdit);
	prefix->set_h_size_flags(SIZE_EXPAND_FILL);
	prefix->connect("text_changed", this, "_line_changed", varray("output_prefix"));
	pre_row->add_child(prefix);
	_row(o, TTR("Prefix"), pre_row);
	HBoxContainer *num_row = memnew(HBoxContainer);
	number = _option(ITEMS("Default", "On", "Off"), "output_number");
	number->set_tooltip(TTR("Numbered names (default: on for one label per line, off for a single label)"));
	num_row->add_child(number);
	number_start = _spin(-99999, 99999, 1, "output_number_start");
	number_start->set_tooltip(TTR("Start"));
	num_row->add_child(number_start);
	number_step = _spin(-1000, 1000, 1, "output_number_step");
	number_step->set_tooltip(TTR("Step"));
	num_row->add_child(number_step);
	number_digits = _spin(1, 9, 1, "output_number_digits");
	number_digits->set_tooltip(TTR("Digits"));
	num_row->add_child(number_digits);
	_row(o, TTR("Number"), num_row);
	HBoxContainer *tp_row = memnew(HBoxContainer);
	text_part = _option(ITEMS("Default", "Slug", "None", "CSV name"), "output_text_part");
	text_part->set_tooltip(TTR("Text part of the name (default: slug for one label per line, none for a single label)"));
	tp_row->add_child(text_part);
	separator = memnew(LineEdit);
	separator->set_custom_minimum_size(Size2(32 * EDSCALE, 0));
	separator->set_tooltip(TTR("Separator between number and text"));
	separator->connect("text_changed", this, "_line_changed", varray("output_separator"));
	tp_row->add_child(separator);
	json = memnew(CheckBox);
	json->set_text("JSON");
	json->set_tooltip(TTR("Also write the placement JSON next to each PNG"));
	json->connect("toggled", this, "_check_toggled", varray("output_json"));
	tp_row->add_child(json);
	_row(o, TTR("Text part"), tp_row);
	pattern = memnew(LineEdit);
	pattern->set_placeholder(TTR("pattern (overrides): {prefix}{n:02}_{slug}"));
	pattern->set_tooltip(TTR("Tokens: {prefix} {n} {n:03} {slug} {name} {preset} {style} {size}"));
	pattern->connect("text_changed", this, "_line_changed", varray("output_pattern"));
	_row(o, TTR("Pattern"), pattern);
	names_preview = memnew(Label);
	names_preview->set_autowrap(true);
	panel->add_child(names_preview);

	HBoxContainer *gen_row = memnew(HBoxContainer);
	panel->add_child(gen_row);
	generate_button = memnew(Button);
	generate_button->set_text(TTR("Generate & Save"));
	generate_button->connect("pressed", this, "_generate_pressed");
	gen_row->add_child(generate_button);
	progress = memnew(ProgressBar);
	progress->set_h_size_flags(SIZE_EXPAND_FILL);
	progress->set_percent_visible(false);
	progress->hide();
	gen_row->add_child(progress);
	cancel_button = memnew(Button);
	cancel_button->set_text(TTR("Cancel"));
	cancel_button->connect("pressed", this, "_cancel_pressed");
	cancel_button->hide();
	gen_row->add_child(cancel_button);
	status = memnew(Label);
	status->set_autowrap(true);
	panel->add_child(status);

	layout_save_timer = memnew(Timer);
	layout_save_timer->set_one_shot(true);
	layout_save_timer->set_wait_time(0.5);
	layout_save_timer->connect("timeout", this, "_save_layout");
	add_child(layout_save_timer);
	_apply_layout(true); // starts in the bottom panel

	// Dialogs.
	font_dialog = memnew(EditorFileDialog);
	font_dialog->set_mode(EditorFileDialog::MODE_OPEN_FILE);
	font_dialog->set_access(EditorFileDialog::ACCESS_RESOURCES);
	font_dialog->add_filter("*.ttf, *.otf, *.ttc, *.otc ; " + TTR("Vector fonts"));
	font_dialog->connect("file_selected", this, "_font_selected");
	add_child(font_dialog);
	text_file_dialog = memnew(EditorFileDialog);
	text_file_dialog->set_mode(EditorFileDialog::MODE_OPEN_FILE);
	text_file_dialog->set_access(EditorFileDialog::ACCESS_RESOURCES);
	text_file_dialog->add_filter("*.txt, *.csv ; " + TTR("Text"));
	text_file_dialog->connect("file_selected", this, "_text_file_selected");
	add_child(text_file_dialog);
	dir_dialog = memnew(EditorFileDialog);
	dir_dialog->set_mode(EditorFileDialog::MODE_OPEN_DIR);
	dir_dialog->set_access(EditorFileDialog::ACCESS_RESOURCES);
	dir_dialog->connect("dir_selected", this, "_dir_selected");
	add_child(dir_dialog);
	save_dialog = memnew(EditorFileDialog);
	save_dialog->set_mode(EditorFileDialog::MODE_SAVE_FILE);
	save_dialog->set_access(EditorFileDialog::ACCESS_RESOURCES);
	save_dialog->add_filter("*.lfxpreset ; " + TTR("lfx preset"));
	save_dialog->connect("file_selected", this, "_save_selected");
	add_child(save_dialog);
	confirm = memnew(ConfirmationDialog);
	confirm->connect("confirmed", this, "_confirmed");
	confirm->connect("custom_action", this, "_confirm_custom");
	discard_button = confirm->add_button(TTR("Don't save"), OS::get_singleton()->get_swap_ok_cancel(), "discard");
	add_child(confirm);
	message = memnew(AcceptDialog);
	add_child(message);

	render_timer = memnew(Timer);
	render_timer->set_one_shot(true);
	render_timer->set_wait_time(0.25);
	render_timer->connect("timeout", this, "_timer_timeout");
	add_child(render_timer);
}

void LfxDock::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
		case NOTIFICATION_THEME_CHANGED: {
			new_preset_button->set_icon(get_icon("New", "EditorIcons"));
			save_button->set_icon(get_icon("Save", "EditorIcons"));
			unhide_all_button->set_icon(get_icon("GuiVisibilityVisible", "EditorIcons"));
			refresh_button->set_icon(get_icon("Reload", "EditorIcons"));
			prev_line->set_icon(get_icon("ArrowLeft", "EditorIcons"));
			next_line->set_icon(get_icon("ArrowRight", "EditorIcons"));
			checker->set_texture(get_icon("Checkerboard", "EditorIcons"));
			filter->set_right_icon(get_icon("Search", "EditorIcons"));
			if (p_what == NOTIFICATION_ENTER_TREE) {
				if (!split_offsets_loaded) {
					_load_layout();
					const String k = layout_horizontal ? "h_" : "v_";
					outer_split->set_split_offset(split_offsets.get(k + "outer", 0));
					inner_split->set_split_offset(split_offsets.get(k + "inner", 0));
				}
				EditorFileSystem::get_singleton()->connect("filesystem_changed", this, "_filesystem_changed");
				const String last = EditorSettings::get_singleton()->get_project_metadata("lfx", "preset", String());
				if (!last.empty() && FileAccess::exists(last)) {
					_load_preset(last);
				} else {
					_new_scratch();
				}
				_filesystem_changed();
			}
		} break;
		case NOTIFICATION_RESIZED: {
			_update_layout();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (EditorFileSystem::get_singleton()->is_connected("filesystem_changed", this, "_filesystem_changed")) {
				EditorFileSystem::get_singleton()->disconnect("filesystem_changed", this, "_filesystem_changed");
			}
			_store_scratch();
			if (layout_save_timer && !layout_save_timer->is_stopped()) {
				_save_layout(); // a drag in the last half second
			}
		} break;
	}
}

// =============================================================================================
// Layout

void LfxDock::_update_layout() {
	// Hysteresis, so dragging a split near the threshold does not flip the layout back and forth.
	const Size2 sz = get_size();
	if (sz.x <= 0 || sz.y <= 0) {
		return;
	}
	const bool want = layout_horizontal ? sz.x > sz.y * 1.3 : sz.x > sz.y * 1.8;
	if (want != layout_horizontal) {
		call_deferred("_apply_layout", want); // not while the parent is sorting its children
	}
}

void LfxDock::_apply_layout(bool p_horizontal) {
	if (outer_split && p_horizontal == layout_horizontal) {
		return;
	}
	layout_horizontal = p_horizontal;
	SplitContainer *old_outer = outer_split;
	if (old_outer) {
		pane_library->get_parent()->remove_child(pane_library);
		pane_settings->get_parent()->remove_child(pane_settings);
		pane_output->get_parent()->remove_child(pane_output);
		remove_child(old_outer);
		memdelete(old_outer); // inner split is its child
	}
	if (p_horizontal) {
		outer_split = memnew(HSplitContainer);
		inner_split = memnew(HSplitContainer);
		pane_library->set_custom_minimum_size(Size2(200 * EDSCALE, 0));
		pane_settings->set_custom_minimum_size(Size2(300 * EDSCALE, 0));
		pane_output->set_custom_minimum_size(Size2(300 * EDSCALE, 0));
	} else {
		outer_split = memnew(VSplitContainer);
		inner_split = memnew(VSplitContainer);
		pane_library->set_custom_minimum_size(Size2(0, 160 * EDSCALE));
		pane_settings->set_custom_minimum_size(Size2(0, 160 * EDSCALE));
		pane_output->set_custom_minimum_size(Size2(0, 200 * EDSCALE));
	}
	_load_layout(); // no-op until the editor settings exist (see NOTIFICATION_ENTER_TREE)
	const String k = p_horizontal ? "h_" : "v_";
	outer_split->set_split_offset(split_offsets.get(k + "outer", 0));
	inner_split->set_split_offset(split_offsets.get(k + "inner", 0));
	outer_split->connect("dragged", this, "_split_dragged", varray(k + "outer"));
	inner_split->connect("dragged", this, "_split_dragged", varray(k + "inner"));
	outer_split->set_v_size_flags(SIZE_EXPAND_FILL);
	outer_split->set_h_size_flags(SIZE_EXPAND_FILL);
	inner_split->set_v_size_flags(SIZE_EXPAND_FILL);
	inner_split->set_h_size_flags(SIZE_EXPAND_FILL);
	add_child(outer_split);
	outer_split->add_child(pane_library);
	outer_split->add_child(inner_split);
	inner_split->add_child(pane_settings);
	inner_split->add_child(pane_output);
}

String LfxDock::_layout_config_path() const {
	return EditorSettings::get_singleton()->get_settings_dir().plus_file("lfx_dock.cfg");
}

void LfxDock::_load_layout() {
	if (split_offsets_loaded || !EditorSettings::get_singleton()) {
		return;
	}
	split_offsets_loaded = true;
	Ref<ConfigFile> cf;
	cf.instance();
	if (cf->load(_layout_config_path()) != OK) {
		return;
	}
	static const char *const keys[] = { "h_outer", "h_inner", "v_outer", "v_inner" };
	for (int i = 0; i < 4; ++i) {
		if (cf->has_section_key("splits", keys[i])) {
			split_offsets[keys[i]] = int(cf->get_value("splits", keys[i]));
		}
	}
}

void LfxDock::_save_layout() {
	Ref<ConfigFile> cf;
	cf.instance();
	cf->load(_layout_config_path()); // keep other sections
	const Array keys = split_offsets.keys();
	for (int i = 0; i < keys.size(); ++i) {
		cf->set_value("splits", keys[i], split_offsets[keys[i]]);
	}
	cf->save(_layout_config_path());
}

void LfxDock::_split_dragged(int p_offset, const String &p_key) {
	split_offsets[p_key] = p_offset;
	if (layout_save_timer->is_inside_tree()) {
		layout_save_timer->start();
	}
}

// =============================================================================================
// Tree

Array LfxDock::_hidden() const {
	return EditorSettings::get_singleton()->get_project_metadata("lfx", "hidden", Array());
}

void LfxDock::_set_hidden(const Array &p_hidden) {
	EditorSettings::get_singleton()->set_project_metadata("lfx", "hidden", p_hidden);
}

bool LfxDock::_is_hidden(const String &p_key) const {
	return _hidden().has(p_key);
}

String LfxDock::_item_key(const Dictionary &p_meta) {
	const String path = p_meta.get("path", String());
	const String style = p_meta.get("style", String());
	return style.empty() ? path : path + "::" + style;
}

static void scan_dir(EditorFileSystemDirectory *d, Vector<String> &styles, Vector<String> &presets) {
	if (!d) {
		return;
	}
	for (int i = 0; i < d->get_file_count(); ++i) {
		const String p = d->get_file_path(i);
		if (is_preset_file(p)) {
			presets.push_back(p);
		} else if (is_style_file(p) || is_yaml_style(p)) {
			styles.push_back(p);
		}
	}
	for (int i = 0; i < d->get_subdir_count(); ++i) {
		scan_dir(d->get_subdir(i), styles, presets);
	}
}

void LfxDock::_scan_files() {
	style_files.clear();
	preset_files.clear();
	scan_dir(EditorFileSystem::get_singleton()->get_filesystem(), style_files, preset_files);
	style_files.sort();
	preset_files.sort();
}

void LfxDock::_rebuild_tree() {
	// Keep the selection and the collapsed folders across rebuilds.
	String sel_key;
	if (TreeItem *s = tree->get_selected()) {
		sel_key = _item_key(s->get_metadata(0));
	}
	Set<String> collapsed;
	for (TreeItem *it = tree->get_root() ? tree->get_root()->get_children() : nullptr; it; it = it->get_next()) {
		if (it->is_collapsed()) {
			collapsed.insert("section:" + it->get_text(0));
		}
		for (TreeItem *c = it->get_children(); c; c = c->get_next()) {
			if (c->is_collapsed()) {
				collapsed.insert(_item_key(c->get_metadata(0)));
			}
			for (TreeItem *cc = c->get_children(); cc; cc = cc->get_next()) {
				if (cc->is_collapsed()) {
					collapsed.insert(_item_key(cc->get_metadata(0)));
				}
			}
		}
	}

	tree->clear();
	TreeItem *root = tree->create_item();
	const String f = filter->get_text().strip_edges().to_lower();
	const bool show = show_hidden->is_pressed();
	const Array hidden = _hidden();
	const Color dim = get_color("disabled_font_color", "Editor");
	const Color err = get_color("error_color", "Editor");
	TreeItem *to_select = nullptr;

	auto section = [&](const String &p_name) {
		TreeItem *s = tree->create_item(root);
		s->set_text(0, p_name);
		s->set_selectable(0, false);
		s->set_selectable(1, false);
		Dictionary m;
		m["type"] = ITEM_SECTION;
		s->set_metadata(0, m);
		s->set_collapsed(collapsed.has("section:" + p_name));
		return s;
	};
	auto folder = [&](TreeItem *p_parent, Map<String, TreeItem *> &p_folders, const String &p_dir) {
		if (p_folders.has(p_dir)) {
			return p_folders[p_dir];
		}
		TreeItem *d = tree->create_item(p_parent);
		d->set_text(0, p_dir);
		d->set_icon(0, get_icon("Folder", "EditorIcons"));
		d->set_selectable(0, false);
		d->set_selectable(1, false);
		Dictionary m;
		m["type"] = ITEM_FOLDER;
		m["path"] = p_dir;
		d->set_metadata(0, m);
		d->set_collapsed(collapsed.has(p_dir));
		p_folders[p_dir] = d;
		return d;
	};

	// Presets.
	TreeItem *presets = section(TTR("Presets"));
	Map<String, TreeItem *> folders;
	for (int i = 0; i < preset_files.size(); ++i) {
		const String p = preset_files[i];
		const bool hid = hidden.has(p);
		if ((hid && !show) || (!f.empty() && p.get_file().to_lower().find(f) < 0)) {
			continue;
		}
		TreeItem *it = tree->create_item(folder(presets, folders, p.get_base_dir()));
		it->set_text(0, p.get_file());
		it->set_icon(0, get_icon("File", "EditorIcons"));
		Dictionary m;
		m["type"] = ITEM_PRESET;
		m["path"] = p;
		it->set_metadata(0, m);
		// Short summary: style and font (from the background scan).
		const FileInfo *fi = _info(p);
		if (!fi) {
			it->set_text(1, TTR("reading..."));
			it->set_custom_color(1, dim);
		} else if (!fi->valid) {
			it->set_text(1, fi->error);
			it->set_custom_color(1, err);
		} else {
			it->set_text(1, fi->style.get_file().get_basename() + " · " + fi->font.get_file().get_basename() + " " + rtos(fi->size));
			it->set_custom_color(1, dim);
		}
		if (hid) {
			it->set_custom_color(0, dim);
		}
		if (p == preset_path) {
			it->set_custom_bg_color(0, get_color("box_selection_fill_color", "Editor"));
		}
		if (_item_key(m) == sel_key) {
			to_select = it;
		}
	}

	// Styles.
	TreeItem *styles = section(TTR("Styles"));
	folders.clear();
	for (int i = 0; i < style_files.size(); ++i) {
		const String p = style_files[i];
		const bool hid = hidden.has(p);
		if (hid && !show) {
			continue;
		}
		const FileInfo *fi = is_style_file(p) ? _info(p) : nullptr;
		PoolStringArray names;
		if (fi) {
			names = fi->names;
		}
		bool file_match = f.empty() || p.get_file().to_lower().find(f) >= 0;
		bool any_style_match = false;
		for (int k = 0; k < names.size() && !file_match; ++k) {
			any_style_match = any_style_match || names[k].to_lower().find(f) >= 0;
		}
		if (!file_match && !any_style_match) {
			continue;
		}
		TreeItem *it = tree->create_item(folder(styles, folders, p.get_base_dir()));
		it->set_text(0, p.get_file());
		Dictionary m;
		m["path"] = p;
		if (is_yaml_style(p)) {
			m["type"] = ITEM_YAML;
			it->set_icon(0, get_icon("File", "EditorIcons"));
			it->set_text(1, TTR("convert to .lfxstyle (right click)"));
			it->set_custom_color(1, dim);
		} else {
			m["type"] = ITEM_STYLE_FILE;
			it->set_icon(0, get_icon("Theme", "EditorIcons"));
			if (!fi) {
				it->set_text(1, TTR("reading..."));
				it->set_custom_color(1, dim);
			} else if (!fi->valid) {
				it->set_text(1, fi->error);
				it->set_custom_color(1, err);
			} else if (fi->source_size > 0) {
				it->set_text(1, vformat(TTR("made for %d px"), int(fi->source_size)));
				it->set_custom_color(1, dim);
			}
		}
		it->set_metadata(0, m);
		it->set_collapsed(collapsed.has(p));
		if (hid) {
			it->set_custom_color(0, dim);
		}
		if (_item_key(m) == sel_key) {
			to_select = it;
		}
		for (int k = 0; k < names.size(); ++k) {
			const String key = p + "::" + names[k];
			const bool shid = hidden.has(key);
			if ((shid && !show) || (!file_match && names[k].to_lower().find(f) < 0)) {
				continue;
			}
			TreeItem *s = tree->create_item(it);
			s->set_text(0, names[k]);
			Dictionary sm;
			sm["type"] = ITEM_STYLE;
			sm["path"] = p;
			sm["style"] = names[k];
			s->set_metadata(0, sm);
			if (shid) {
				s->set_custom_color(0, dim);
			}
			const lfx::Preset &cur = preset->get_preset();
			if (from_std(cur.style) == p && from_std(cur.style_name) == names[k]) {
				s->set_text(1, TTR("in use"));
				s->set_custom_color(1, dim);
			}
			if (_item_key(sm) == sel_key) {
				to_select = s;
			}
		}
	}
	if (presets->get_children() == nullptr) {
		TreeItem *e = tree->create_item(presets);
		e->set_text(0, TTR("(none: New preset in the toolbar)"));
		e->set_custom_color(0, dim);
		e->set_selectable(0, false);
		e->set_selectable(1, false);
	}
	if (styles->get_children() == nullptr) {
		TreeItem *e = tree->create_item(styles);
		e->set_text(0, TTR("(none: add *.lfxstyle files from lfx-extract)"));
		e->set_custom_color(0, dim);
		e->set_selectable(0, false);
		e->set_selectable(1, false);
	}
	if (!select_after_scan.empty()) {
		if (TreeItem *it = _find_item(root, select_after_scan)) {
			to_select = it;
			if (rename_after_scan) {
				it->select(0);
				it->set_editable(0, true);
				tree->call_deferred("edit_selected");
			}
			select_after_scan = String();
			rename_after_scan = false;
		}
	}
	if (to_select) {
		updating_ui = true;
		to_select->select(0);
		updating_ui = false;
	}
	unhide_all_button->set_disabled(hidden.empty());
}

TreeItem *LfxDock::_find_item(TreeItem *p_from, const String &p_path, const String &p_style) {
	for (TreeItem *it = p_from->get_children(); it; it = it->get_next()) {
		const Dictionary m = it->get_metadata(0);
		const int type = m.get("type", -1);
		if ((type == ITEM_PRESET || type == ITEM_STYLE_FILE || type == ITEM_YAML || type == ITEM_STYLE) && String(m.get("path", "")) == p_path &&
				String(m.get("style", "")) == p_style) {
			return it;
		}
		if (TreeItem *f = _find_item(it, p_path, p_style)) {
			return f;
		}
	}
	return nullptr;
}

Vector<String> LfxDock::_presets_using(const String &p_style_path, const String &p_style_name) {
	Vector<String> out;
	for (int i = 0; i < preset_files.size(); ++i) {
		const FileInfo *fi = _info(preset_files[i]);
		if (!fi || !fi->valid) {
			continue;
		}
		if (resolve_path(fi->style, preset_files[i].get_base_dir()) != p_style_path) {
			continue;
		}
		if (!p_style_name.empty() && fi->style_name != p_style_name) {
			continue;
		}
		out.push_back(preset_files[i]);
	}
	return out;
}

void LfxDock::_filesystem_changed() {
	_scan_files();
	_start_scan();
	_fill_style_options();
	_rebuild_tree();
}

// ---------------------------------------------------------------------------------------------
// Background scan

const LfxDock::FileInfo *LfxDock::_info(const String &p_path) const {
	const Map<String, FileInfo>::Element *e = file_info.find(p_path);
	return e && e->get().parsed ? &e->get() : nullptr;
}

LfxDock::FileInfo LfxDock::_parse_file(const String &p_path) {
	FileInfo fi;
	fi.parsed = true;
	if (is_yaml_style(p_path)) {
		fi.valid = true; // offered for conversion only
		return fi;
	}
	Error err;
	const String text = FileAccess::get_file_as_string(p_path, &err);
	if (err != OK) {
		fi.error = TTR("cannot read");
		return fi;
	}
	if (is_preset_file(p_path)) {
		lfx::Preset p;
		const lfx::Status st = lfx::load_preset_yaml(to_std(text), p);
		fi.valid = bool(st);
		fi.error = from_std(st.message);
		fi.style = from_std(p.style);
		fi.style_name = from_std(p.style_name);
		fi.font = from_std(p.font);
		fi.size = p.size;
		return fi;
	}
	// Style: names and source size only, so embedded patterns are not decoded.
	lfx::StyleSet s;
	const lfx::PngDecoder skip = [](const std::vector<uint8_t> &, lfx::ImageRGBA &out) {
		out = lfx::ImageRGBA(1, 1);
		return lfx::Status::success();
	};
	const lfx::Status st = lfx::load_style_yaml(to_std(text), skip, s);
	fi.valid = bool(st);
	fi.error = from_std(st.message);
	for (const auto &kv : s.styles) {
		fi.names.push_back(from_std(kv.first));
	}
	fi.source_size = s.font_size;
	return fi;
}

void LfxDock::_start_scan() {
	if (scan_thread.is_started()) {
		scan_again = true; // the file system changed during the scan
		return;
	}
	// Forget files that are gone; queue new and modified ones (stat calls only on this thread).
	Set<String> present;
	Vector<String> all = style_files;
	all.append_array(preset_files);
	scan_queue.clear();
	scan_mtimes.clear();
	for (int i = 0; i < all.size(); ++i) {
		present.insert(all[i]);
		const uint64_t mt = FileAccess::get_modified_time(all[i]);
		const Map<String, FileInfo>::Element *e = file_info.find(all[i]);
		if (!e || e->get().mtime != mt) {
			scan_queue.push_back(all[i]);
			scan_mtimes.push_back(mt);
		}
	}
	Vector<String> gone;
	for (Map<String, FileInfo>::Element *e = file_info.front(); e; e = e->next()) {
		if (!present.has(e->key())) {
			gone.push_back(e->key());
		}
	}
	for (int i = 0; i < gone.size(); ++i) {
		file_info.erase(gone[i]);
	}
	if (scan_queue.empty()) {
		return;
	}
	scan_cancel = false;
	scan_thread.start(_scan_thread_func, this);
}

void LfxDock::_scan_thread_func(void *p_self) {
	LfxDock *self = (LfxDock *)p_self;
	for (int i = 0; i < self->scan_queue.size() && !self->scan_cancel; ++i) {
		FileInfo fi = _parse_file(self->scan_queue[i]);
		fi.mtime = self->scan_mtimes[i];
		MutexLock lock(self->mutex);
		self->scan_results[self->scan_queue[i]] = fi;
	}
	if (!self->scan_cancel) {
		self->call_deferred("_scan_done");
	}
}

void LfxDock::_scan_done() {
	if (scan_thread.is_started()) {
		scan_thread.wait_to_finish();
	}
	{
		MutexLock lock(mutex);
		for (Map<String, FileInfo>::Element *e = scan_results.front(); e; e = e->next()) {
			file_info[e->key()] = e->get();
		}
		scan_results.clear();
	}
	_fill_style_options();
	_rebuild_tree();
	if (scan_again) {
		scan_again = false;
		_start_scan();
	}
}

void LfxDock::_info_from_style(const String &p_path, const Ref<LfxStyle> &p_style) {
	FileInfo fi;
	fi.parsed = true;
	fi.mtime = FileAccess::get_modified_time(p_path);
	fi.valid = p_style->is_valid();
	fi.error = p_style->get_error();
	fi.names = p_style->get_style_names();
	fi.source_size = p_style->get_source_font_size();
	file_info[p_path] = fi;
}

void LfxDock::_filter_changed(const String &p_text) {
	_rebuild_tree();
}

void LfxDock::_show_hidden_toggled(bool p_on) {
	_rebuild_tree();
}

void LfxDock::_unhide_all() {
	_set_hidden(Array());
	_rebuild_tree();
}

void LfxDock::_refresh() {
	EditorFileSystem::get_singleton()->scan_changes();
	_filesystem_changed();
}

void LfxDock::_tree_selected() {
	if (updating_ui) {
		return;
	}
	TreeItem *it = tree->get_selected();
	if (!it) {
		return;
	}
	const Dictionary m = it->get_metadata(0);
	const int type = m.get("type", -1);
	if (type == ITEM_PRESET) {
		const String p = m["path"];
		if (p == preset_path) {
			return;
		}
		if (dirty) {
			Dictionary d;
			d["path"] = p;
			_ask(vformat(TTR("Save changes to %s first?"), preset_path.empty() ? TTR("the scratch preset") : preset_path.get_file()), PENDING_SWITCH, d, TTR("Save"));
			return;
		}
		_load_preset(p);
	} else if (type == ITEM_STYLE) {
		// Try the style on the current preset.
		_set_prop("style", m["path"]);
		_set_prop("style_name", m["style"]);
		_sync_ui();
		_rebuild_tree();
	} else if (type == ITEM_STYLE_FILE) {
		Ref<LfxStyle> st = ResourceLoader::load(String(m["path"]), "LfxStyle");
		if (st.is_valid() && st->is_valid()) {
			const PoolStringArray names = st->get_style_names();
			_set_prop("style", m["path"]);
			if (names.size() && !st->has_style(from_std(preset->get_preset().style_name))) {
				_set_prop("style_name", names[0]);
			}
			_sync_ui();
			_rebuild_tree();
		} else if (st.is_valid()) {
			status->set_text(st->get_error());
		}
	}
}

void LfxDock::_tree_activated() {
	TreeItem *it = tree->get_selected();
	if (!it) {
		return;
	}
	const Dictionary m = it->get_metadata(0);
	const int type = m.get("type", -1);
	if (type == ITEM_PRESET || type == ITEM_STYLE_FILE || type == ITEM_STYLE) {
		menu_item = m;
		_menu_id(MENU_RENAME);
	}
}

void LfxDock::_tree_rmb(const Vector2 &p_pos) {
	TreeItem *it = tree->get_selected();
	if (!it) {
		return;
	}
	menu_item = it->get_metadata(0);
	const int type = menu_item.get("type", -1);
	tree_menu->clear();
	const bool hid = _is_hidden(_item_key(menu_item));
	switch (type) {
		case ITEM_PRESET:
			tree_menu->add_icon_item(get_icon("Load", "EditorIcons"), TTR("Open"), MENU_OPEN_PRESET);
			tree_menu->add_separator();
			break;
		case ITEM_STYLE_FILE:
		case ITEM_STYLE:
			tree_menu->add_icon_item(get_icon("Play", "EditorIcons"), TTR("Use in the current preset"), MENU_USE_STYLE);
			tree_menu->add_separator();
			break;
		case ITEM_YAML:
			tree_menu->add_icon_item(get_icon("Theme", "EditorIcons"), TTR("Convert to .lfxstyle"), MENU_CONVERT);
			tree_menu->add_separator();
			break;
		default:
			tree_menu->add_icon_item(get_icon("GuiVisibilityVisible", "EditorIcons"), TTR("Unhide all"), MENU_UNHIDE_ALL);
			tree_menu->set_position(tree->get_global_position() + p_pos);
			tree_menu->popup();
			return;
	}
	if (hid) {
		tree_menu->add_icon_item(get_icon("GuiVisibilityVisible", "EditorIcons"), TTR("Unhide"), MENU_UNHIDE);
	} else {
		tree_menu->add_icon_item(get_icon("GuiVisibilityHidden", "EditorIcons"), TTR("Hide"), MENU_HIDE);
	}
	tree_menu->add_icon_item(get_icon("GuiVisibilityVisible", "EditorIcons"), TTR("Unhide all"), MENU_UNHIDE_ALL);
	if (type != ITEM_YAML) {
		tree_menu->add_separator();
		tree_menu->add_icon_item(get_icon("Duplicate", "EditorIcons"), TTR("Duplicate"), MENU_DUPLICATE);
		tree_menu->add_icon_item(get_icon("Rename", "EditorIcons"), TTR("Rename"), MENU_RENAME);
		tree_menu->add_icon_item(get_icon("Remove", "EditorIcons"), TTR("Delete"), MENU_DELETE);
	}
	if (type != ITEM_STYLE) {
		tree_menu->add_separator();
		tree_menu->add_icon_item(get_icon("Folder", "EditorIcons"), TTR("Show in FileSystem"), MENU_SHOW_IN_FILESYSTEM);
	}
	tree_menu->set_position(tree->get_global_position() + p_pos);
	tree_menu->popup();
}

void LfxDock::_tree_empty_rmb(const Vector2 &p_pos) {
	menu_item = Dictionary();
	tree_menu->clear();
	tree_menu->add_icon_item(get_icon("GuiVisibilityVisible", "EditorIcons"), TTR("Unhide all"), MENU_UNHIDE_ALL);
	tree_menu->set_position(tree->get_global_position() + p_pos);
	tree_menu->popup();
}

void LfxDock::_menu_id(int p_id) {
	const Dictionary m = menu_item;
	const int type = m.get("type", -1);
	const String path = m.get("path", String());
	const String style = m.get("style", String());
	switch (p_id) {
		case MENU_OPEN_PRESET: {
			if (path != preset_path) {
				if (dirty) {
					Dictionary d;
					d["path"] = path;
					_ask(vformat(TTR("Save changes to %s first?"), preset_path.empty() ? TTR("the scratch preset") : preset_path.get_file()), PENDING_SWITCH, d, TTR("Save"));
				} else {
					_load_preset(path);
				}
			}
		} break;
		case MENU_USE_STYLE: {
			_set_prop("style", path);
			if (!style.empty()) {
				_set_prop("style_name", style);
			}
			_sync_ui();
			_rebuild_tree();
		} break;
		case MENU_HIDE: {
			Array h = _hidden();
			if (!h.has(_item_key(m))) {
				h.push_back(_item_key(m));
			}
			_set_hidden(h);
			_rebuild_tree();
		} break;
		case MENU_UNHIDE: {
			Array h = _hidden();
			h.erase(_item_key(m));
			_set_hidden(h);
			_rebuild_tree();
		} break;
		case MENU_UNHIDE_ALL: {
			_unhide_all();
		} break;
		case MENU_SHOW_IN_FILESYSTEM: {
			EditorNode::get_singleton()->get_filesystem_dock()->navigate_to_path(path);
		} break;
		case MENU_CONVERT: {
			_convert_yaml(path);
		} break;
		case MENU_DUPLICATE: {
			_duplicate(m);
		} break;
		case MENU_RENAME: {
			TreeItem *it = _find_item(tree->get_root(), path, style);
			if (it) {
				it->select(0);
				it->set_editable(0, true);
				tree->call_deferred("edit_selected");
			}
		} break;
		case MENU_DELETE: {
			Dictionary d = m;
			if (type == ITEM_STYLE) {
				const Vector<String> users = _presets_using(path, style);
				String t = vformat(TTR("Delete style '%s' from %s?"), style, path.get_file());
				if (users.size()) {
					t += "\n" + vformat(TTR("%d preset(s) use it: %s"), users.size(), String(", ").join(users));
				}
				_ask(t, PENDING_DELETE, d, TTR("Delete"));
			} else {
				Vector<String> users;
				if (type == ITEM_STYLE_FILE) {
					users = _presets_using(path);
				}
				String t = vformat(TTR("Move %s to the trash?"), path);
				if (users.size()) {
					t += "\n" + vformat(TTR("%d preset(s) use it: %s"), users.size(), String(", ").join(users));
				}
				t += "\n" + TTR("Images already generated are not affected.");
				_ask(t, PENDING_DELETE, d, TTR("Delete"));
			}
		} break;
	}
}

void LfxDock::_tree_edited() {
	TreeItem *it = tree->get_edited();
	if (!it) {
		return;
	}
	it->set_editable(0, false);
	const Dictionary m = it->get_metadata(0);
	const int type = m.get("type", -1);
	const String path = m.get("path", String());
	const String new_name = it->get_text(0).strip_edges();
	if (type == ITEM_STYLE) {
		const String old = m["style"];
		if (new_name == old || new_name.empty()) {
			it->set_text(0, old);
			return;
		}
		Ref<LfxStyle> st = ResourceLoader::load(path, "LfxStyle");
		ERR_FAIL_COND(st.is_null());
		String t = st->get_yaml_text(), e;
		if (!lfx_style_doc::rename_style(t, old, new_name, e)) {
			it->set_text(0, old);
			_show_message(e);
			return;
		}
		UndoRedo *ur = EditorNode::get_undo_redo();
		ur->create_action(TTR("lfx: rename style"));
		ur->add_do_method(this, "_set_style_text", path, t);
		ur->add_undo_method(this, "_set_style_text", path, st->get_yaml_text());
		ur->commit_action();
		Array h = _hidden();
		if (h.has(path + "::" + old)) {
			h.erase(path + "::" + old);
			h.push_back(path + "::" + new_name);
			_set_hidden(h);
		}
		if (from_std(preset->get_preset().style) == path && from_std(preset->get_preset().style_name) == old) {
			_set_prop("style_name", new_name);
		}
		const Vector<String> users = _presets_using(path, old);
		if (users.size()) {
			Dictionary d;
			d["old_path"] = path;
			d["new_path"] = path;
			d["old_style"] = old;
			d["new_style"] = new_name;
			_ask(vformat(TTR("Update %d preset(s) that use '%s'?\n%s"), users.size(), old, String(", ").join(users)), PENDING_UPDATE_PRESETS, d, TTR("Update"));
		}
		return;
	}
	if (type != ITEM_PRESET && type != ITEM_STYLE_FILE) {
		return;
	}
	String file = new_name;
	const String ext = path.get_extension();
	if (file.get_extension().to_lower() != ext.to_lower()) {
		file += "." + ext;
	}
	if (file == path.get_file() || !file.get_basename().is_valid_filename()) {
		it->set_text(0, path.get_file());
		if (!file.get_basename().is_valid_filename()) {
			_show_message(TTR("Not a valid file name."));
		}
		return;
	}
	const String new_path = path.get_base_dir().plus_file(file);
	if (FileAccess::exists(new_path)) {
		it->set_text(0, path.get_file());
		_show_message(vformat(TTR("%s already exists."), new_path));
		return;
	}
	DirAccessRef da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	if (da->rename(path, new_path) != OK) {
		it->set_text(0, path.get_file());
		_show_message(vformat(TTR("Cannot rename %s."), path));
		return;
	}
	// Godot's resource cache: the old path is gone.
	if (ResourceCache::has(path)) {
		Ref<Resource> r = ResourceCache::get(path);
		r->set_path(new_path, true);
	}
	Array h = _hidden();
	for (int i = 0; i < h.size(); ++i) {
		const String k = h[i];
		if (k == path || k.begins_with(path + "::")) {
			h[i] = new_path + k.substr(path.length(), k.length());
		}
	}
	_set_hidden(h);
	if (type == ITEM_PRESET && path == preset_path) {
		preset_path = new_path;
		preset->set_path(new_path, true);
		EditorSettings::get_singleton()->set_project_metadata("lfx", "preset", new_path);
		_update_title();
	}
	if (type == ITEM_STYLE_FILE && from_std(preset->get_preset().style) == path) {
		_set_prop("style", new_path);
	}
	select_after_scan = new_path;
	EditorFileSystem::get_singleton()->update_file(path);
	EditorFileSystem::get_singleton()->update_file(new_path);
	EditorFileSystem::get_singleton()->scan_changes();
	if (type == ITEM_STYLE_FILE) {
		const Vector<String> users = _presets_using(path);
		if (users.size()) {
			Dictionary d;
			d["old_path"] = path;
			d["new_path"] = new_path;
			_ask(vformat(TTR("Update %d preset(s) that use %s?\n%s"), users.size(), path.get_file(), String(", ").join(users)), PENDING_UPDATE_PRESETS, d, TTR("Update"));
		}
	}
}

// =============================================================================================
// Library actions

String LfxDock::_unique_path(const String &p_path, const String &p_suffix) {
	const String base = p_path.get_basename(), ext = p_path.get_extension();
	String p = base + p_suffix + "." + ext;
	for (int i = 2; FileAccess::exists(p); ++i) {
		p = base + p_suffix + itos(i) + "." + ext;
	}
	return p;
}

void LfxDock::_duplicate(const Dictionary &p_meta) {
	const int type = p_meta.get("type", -1);
	const String path = p_meta.get("path", String());
	if (type == ITEM_STYLE) {
		const String style = p_meta["style"];
		Ref<LfxStyle> st = ResourceLoader::load(path, "LfxStyle");
		ERR_FAIL_COND(st.is_null());
		String t = st->get_yaml_text(), e;
		const String name = lfx_style_doc::unique_style_name(t, style + "_copy");
		if (!lfx_style_doc::duplicate_style(t, style, name, e)) {
			_show_message(e);
			return;
		}
		UndoRedo *ur = EditorNode::get_undo_redo();
		ur->create_action(TTR("lfx: duplicate style"));
		ur->add_do_method(this, "_set_style_text", path, t);
		ur->add_undo_method(this, "_set_style_text", path, st->get_yaml_text());
		ur->commit_action();
		if (TreeItem *it = _find_item(tree->get_root(), path, name)) {
			it->select(0);
			it->set_editable(0, true);
			tree->call_deferred("edit_selected");
		}
		return;
	}
	const String to = _unique_path(path, "_copy");
	DirAccessRef da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	if (da->copy(path, to) != OK) {
		_show_message(vformat(TTR("Cannot copy %s."), path));
		return;
	}
	select_after_scan = to;
	rename_after_scan = true;
	EditorFileSystem::get_singleton()->update_file(to);
	EditorFileSystem::get_singleton()->scan_changes();
}

void LfxDock::_convert_yaml(const String &p_path) {
	String to = p_path.substr(0, p_path.length() - String(".lfx.yaml").length()) + ".lfxstyle";
	if (FileAccess::exists(to)) {
		to = _unique_path(to, "_converted");
	}
	Error err;
	const String text = FileAccess::get_file_as_string(p_path, &err);
	if (err != OK) {
		_show_message(vformat(TTR("Cannot read %s."), p_path));
		return;
	}
	Ref<LfxStyle> st;
	st.instance();
	if (st->set_yaml_text(text) != OK) {
		_show_message(vformat(TTR("%s is not a valid lfx style: %s"), p_path.get_file(), st->get_error()));
		return;
	}
	if (_write_style_text(to, text) != OK) {
		return;
	}
	select_after_scan = to;
	EditorFileSystem::get_singleton()->update_file(to);
	EditorFileSystem::get_singleton()->scan_changes();
	status->set_text(vformat(TTR("Converted to %s (the .lfx.yaml file is left as it is)."), to));
}

Error LfxDock::_write_style_text(const String &p_path, const String &p_text) {
	FileAccessRef f = FileAccess::open(p_path, FileAccess::WRITE);
	if (!f) {
		_show_message(vformat(TTR("Cannot write %s."), p_path));
		return ERR_CANT_CREATE;
	}
	const CharString u = p_text.utf8();
	f->store_buffer((const uint8_t *)u.get_data(), u.length());
	f->close();
	return OK;
}

void LfxDock::_set_style_text(const String &p_path, const String &p_text) {
	if (_write_style_text(p_path, p_text) != OK) {
		return;
	}
	Ref<LfxStyle> st = ResourceLoader::load(p_path, "LfxStyle");
	if (st.is_valid()) {
		st->set_yaml_text(p_text); // the cached instance: everyone using it sees the change
		_info_from_style(p_path, st);
	}
	_rebuild_tree();
	_fill_style_options();
	_schedule_render();
}

void LfxDock::_update_preset_references(const String &p_old_path, const String &p_new_path, const String &p_old_style, const String &p_new_style) {
	int n = 0;
	for (int i = 0; i < preset_files.size(); ++i) {
		const String pf = preset_files[i] == p_old_path ? p_new_path : preset_files[i];
		Ref<LfxPreset> pr = ResourceLoader::load(pf, "LfxPreset", true);
		if (pr.is_null()) {
			continue;
		}
		lfx::Preset pp = pr->get_preset();
		if (resolve_path(from_std(pp.style), pf.get_base_dir()) != p_old_path) {
			continue;
		}
		if (!p_old_style.empty() && from_std(pp.style_name) != p_old_style) {
			continue;
		}
		pp.style = to_std(p_new_path);
		if (!p_new_style.empty()) {
			pp.style_name = to_std(p_new_style);
		}
		pr->set_preset(pp);
		if (ResourceSaver::save(pf, pr) == OK) {
			++n;
			if (ResourceCache::has(pf)) {
				Ref<LfxPreset> cached = Ref<Resource>(ResourceCache::get(pf));
				if (cached.is_valid()) {
					cached->set_preset(pp);
				}
			}
		}
	}
	status->set_text(vformat(TTR("%d preset(s) updated."), n));
	_rebuild_tree();
}

void LfxDock::_do_delete(bool p_forever) {
	const Dictionary m = pending_data;
	const int type = m.get("type", -1);
	const String path = m.get("path", String());
	if (type == ITEM_STYLE) {
		const String style = m["style"];
		Ref<LfxStyle> st = ResourceLoader::load(path, "LfxStyle");
		ERR_FAIL_COND(st.is_null());
		String t = st->get_yaml_text(), e;
		if (!lfx_style_doc::delete_style(t, style, e)) {
			_show_message(e);
			return;
		}
		UndoRedo *ur = EditorNode::get_undo_redo();
		ur->create_action(TTR("lfx: delete style"));
		ur->add_do_method(this, "_set_style_text", path, t);
		ur->add_undo_method(this, "_set_style_text", path, st->get_yaml_text());
		ur->commit_action();
		return;
	}
	Error err;
	if (p_forever) {
		DirAccessRef da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
		err = da->remove(path);
	} else {
		err = OS::get_singleton()->move_to_trash(ProjectSettings::get_singleton()->globalize_path(path));
		if (err != OK) {
			Dictionary d = m;
			_ask(vformat(TTR("This platform has no trash. Delete %s permanently?"), path), PENDING_DELETE_FOREVER, d, TTR("Delete"));
			return;
		}
	}
	if (err != OK) {
		_show_message(vformat(TTR("Cannot delete %s."), path));
		return;
	}
	if (path == preset_path) {
		preset_path = String();
		preset->set_path("");
		EditorSettings::get_singleton()->set_project_metadata("lfx", "preset", String());
		_mark_dirty();
	}
	Array h = _hidden();
	h.erase(path);
	_set_hidden(h);
	EditorFileSystem::get_singleton()->update_file(path);
	EditorFileSystem::get_singleton()->scan_changes();
}

void LfxDock::_show_message(const String &p_text) {
	message->set_text(p_text);
	message->popup_centered_minsize();
}

void LfxDock::_ask(const String &p_text, PendingAction p_action, const Dictionary &p_data, const String &p_ok) {
	pending = p_action;
	pending_data = p_data;
	confirm->set_text(p_text);
	confirm->get_ok()->set_text(p_ok.empty() ? TTR("OK") : p_ok);
	// A "Don't save" button only for switching presets.
	discard_button->set_visible(p_action == PENDING_SWITCH);
	confirm->popup_centered_minsize();
}

void LfxDock::_confirmed() {
	const PendingAction a = pending;
	pending = PENDING_NONE;
	switch (a) {
		case PENDING_DELETE:
			_do_delete(false);
			break;
		case PENDING_DELETE_FOREVER:
			_do_delete(true);
			break;
		case PENDING_OVERWRITE:
			_start_generate();
			break;
		case PENDING_UPDATE_PRESETS:
			_update_preset_references(pending_data["old_path"], pending_data["new_path"], pending_data.get("old_style", String()), pending_data.get("new_style", String()));
			break;
		case PENDING_SWITCH:
			if (preset_path.empty()) {
				// Scratch preset: ask where to save it, then stay on it.
				save_dialog->set_current_path("res://new_label.lfxpreset");
				save_dialog->popup_centered_ratio(0.6);
			} else {
				_save_preset(preset_path);
				_load_preset(pending_data["path"]);
			}
			break;
		default:
			break;
	}
}

void LfxDock::_confirm_custom(const String &p_action) {
	if (p_action == "discard" && pending == PENDING_SWITCH) {
		pending = PENDING_NONE;
		confirm->hide();
		dirty = false;
		_load_preset(pending_data["path"]);
	}
}

// =============================================================================================
// Preset panel

void LfxDock::_new_scratch() {
	preset.instance();
	preset_path = String();
	const String yaml = EditorSettings::get_singleton()->get_project_metadata("lfx", "scratch", String());
	if (!yaml.empty()) {
		preset->parse_yaml(yaml);
	} else {
		lfx::Preset p;
		p.size = 64;
		p.text = "Sample";
		preset->set_preset(p);
	}
	dirty = false;
	_sync_ui();
	_schedule_render();
}

void LfxDock::_load_preset(const String &p_path) {
	Ref<LfxPreset> p = ResourceLoader::load(p_path, "LfxPreset", true); // an uncached copy to edit
	if (p.is_null()) {
		_show_message(vformat(TTR("Cannot load %s."), p_path));
		return;
	}
	if (preset_path.empty()) {
		_store_scratch();
	}
	preset = p;
	preset->set_path(p_path, true);
	preset_path = p_path;
	dirty = false;
	preview_line = 0;
	EditorSettings::get_singleton()->set_project_metadata("lfx", "preset", p_path);
	_sync_ui();
	_rebuild_tree();
	_schedule_render();
}

void LfxDock::_store_scratch() {
	if (preset.is_valid() && preset_path.empty()) {
		EditorSettings::get_singleton()->set_project_metadata("lfx", "scratch", preset->to_yaml());
	}
}

void LfxDock::_fill_style_options() {
	if (!style_file) {
		return;
	}
	const bool was = updating_ui;
	updating_ui = true;
	style_file->clear();
	const String cur = preset.is_valid() ? from_std(preset->get_preset().style) : String();
	const String cur_resolved = resolve_path(cur, preset_path.get_base_dir());
	int sel = -1;
	for (int i = 0; i < style_files.size(); ++i) {
		if (!is_style_file(style_files[i])) {
			continue;
		}
		style_file->add_item(style_files[i].get_file());
		style_file->set_item_metadata(style_file->get_item_count() - 1, style_files[i]);
		style_file->set_item_tooltip(style_file->get_item_count() - 1, style_files[i]);
		if (style_files[i] == cur_resolved) {
			sel = style_file->get_item_count() - 1;
		}
	}
	if (sel < 0 && !cur.empty()) {
		style_file->add_item(cur.get_file() + " " + TTR("(missing)"));
		style_file->set_item_metadata(style_file->get_item_count() - 1, cur);
		sel = style_file->get_item_count() - 1;
	}
	if (sel < 0) {
		style_file->add_item(TTR("(pick a style)"));
		style_file->set_item_metadata(style_file->get_item_count() - 1, String());
		sel = style_file->get_item_count() - 1;
	}
	style_file->select(sel);

	style_name->clear();
	const String cur_name = preset.is_valid() ? from_std(preset->get_preset().style_name) : String("default");
	const FileInfo *fi = cur_resolved.empty() ? nullptr : _info(cur_resolved);
	int nsel = -1;
	if (fi) {
		const PoolStringArray names = fi->names;
		for (int i = 0; i < names.size(); ++i) {
			style_name->add_item(names[i]);
			if (names[i] == cur_name) {
				nsel = i;
			}
		}
	}
	if (nsel < 0) {
		// Not read yet by the background scan: no "(missing)" until it is.
		const bool pending_scan = !fi && !cur_resolved.empty() && file_info.has(cur_resolved) == false && style_files.find(cur_resolved) >= 0;
		style_name->add_item(pending_scan ? cur_name : cur_name + " " + TTR("(missing)"));
		nsel = style_name->get_item_count() - 1;
	}
	style_name->select(nsel);
	updating_ui = was;
}

void LfxDock::_sync_ui() {
	if (preset.is_null()) {
		return;
	}
	updating_ui = true;
	const lfx::Preset &p = preset->get_preset();
	_fill_style_options();
	font_path->set_text(from_std(p.font));
	size->set_value(p.size);
	hinting->select(int(p.hinting));
	kerning->set_pressed(p.kerning);
	mode->select(p.mode == lfx::LabelMode::Batch ? 1 : 0);
	if (text->get_text() != from_std(p.text)) {
		text->set_text(from_std(p.text));
	}
	text_file->set_text(from_std(p.text_file));
	align->select(int(p.align));
	line_spacing->set_value(p.line_spacing);
	tracking->set_value(p.tracking);
	gradient_scope->select(preset->get("render_gradient_scope"));
	const String es = preset->get("render_effect_scale");
	if (es.empty()) {
		effect_scale_mode->select(0);
	} else if (es == "auto") {
		effect_scale_mode->select(1);
	} else if (es == "off") {
		effect_scale_mode->select(2);
	} else {
		effect_scale_mode->select(3);
		effect_scale->set_value(es.to_double());
	}
	effect_scale->set_visible(effect_scale_mode->get_selected() == 3);
	margin_mode->select(preset->get("render_margin_mode"));
	margin->set_value(preset->get("render_margin"));
	margin->set_visible(margin_mode->get_selected() == 2);
	crop->select(preset->get("render_crop"));
	quantize->select(preset->get("render_quantize"));
	background_mode->select(preset->get("render_background_mode"));
	background->set_pick_color(preset->get("render_background"));
	background->set_visible(background_mode->get_selected() == 2);
	out_dir->set_text(from_std(p.output.dir));
	out_dir->set_placeholder(default_output_dir());
	prefix_mode->select(preset->get("output_prefix_mode"));
	prefix->set_text(preset->get("output_prefix"));
	prefix->set_editable(prefix_mode->get_selected() == 1);
	number->select(preset->get("output_number"));
	number_start->set_value(p.output.start);
	number_step->set_value(p.output.step);
	number_digits->set_value(p.output.digits);
	text_part->select(preset->get("output_text_part"));
	separator->set_text(from_std(p.output.separator));
	pattern->set_text(from_std(p.output.pattern));
	json->set_pressed(p.output.json);
	updating_ui = false;
	_update_title();
	_update_names();
}

void LfxDock::_set_prop(const String &p_prop, const Variant &p_value) {
	if (preset.is_null()) {
		return;
	}
	Variant cur = preset->get(p_prop);
	if (cur == p_value) {
		return;
	}
	preset->set(p_prop, p_value);
	_mark_dirty();
}

void LfxDock::_mark_dirty() {
	dirty = true;
	_update_title();
	_update_names();
	_schedule_render();
}

void LfxDock::_update_title() {
	String t = preset_path.empty() ? TTR("Scratch preset (not saved)") : preset_path;
	if (dirty && !preset_path.empty()) {
		t += " *";
	}
	preset_title->set_text(t);
	save_button->set_disabled(!preset_path.empty() && !dirty);
}

void LfxDock::_update_names() {
	if (preset.is_null()) {
		return;
	}
	Vector<LfxRenderer::Job> jobs;
	const String base = preset_path.empty() ? String("res://") : preset_path.get_base_dir();
	const String name = preset_path.empty() ? String("label") : preset_path.get_file().get_basename();
	if (main_renderer->make_jobs(preset->get_preset(), name, base, jobs) != OK) {
		names_preview->set_text(main_renderer->get_error());
		line_count = 1;
	} else {
		String t;
		for (int i = 0; i < jobs.size() && i < 3; ++i) {
			t += (i ? ", " : "") + jobs[i].png_path.get_file();
		}
		if (jobs.size() > 3) {
			t += ", ...";
		}
		if (jobs.size()) {
			t = "→ " + jobs[0].png_path.get_base_dir() + "/  " + t;
		}
		if (jobs.size() > 1) {
			t += "  " + vformat(TTR("(%d labels)"), jobs.size());
		}
		names_preview->set_text(t);
		line_count = MAX(jobs.size(), 1);
	}
	preview_line = CLAMP(preview_line, 0, line_count - 1);
	const bool batch = line_count > 1;
	prev_line->set_visible(batch);
	next_line->set_visible(batch);
	line_label->set_visible(batch);
	line_label->set_text(vformat("%d / %d", preview_line + 1, line_count));
}

Error LfxDock::_save_preset(const String &p_path) {
	preset->set_path(p_path, true);
	const Error err = ResourceSaver::save(p_path, preset);
	if (err != OK) {
		_show_message(vformat(TTR("Cannot save %s."), p_path));
		return err;
	}
	if (ResourceCache::has(p_path)) {
		Ref<LfxPreset> cached = Ref<Resource>(ResourceCache::get(p_path));
		if (cached.is_valid() && cached != preset) {
			cached->set_preset(preset->get_preset());
		}
	}
	dirty = false;
	preset_path = p_path;
	EditorSettings::get_singleton()->set_project_metadata("lfx", "preset", p_path);
	EditorFileSystem::get_singleton()->update_file(p_path);
	EditorFileSystem::get_singleton()->scan_changes();
	_update_title();
	_update_names();
	return OK;
}

// Signal handlers for the panel's controls.

void LfxDock::_option_changed(int p_index, const String &p_prop) {
	if (updating_ui) {
		return;
	}
	_set_prop(p_prop, p_index);
	if (p_prop == "render_margin_mode" || p_prop == "render_background_mode" || p_prop == "output_prefix_mode") {
		_sync_ui();
	}
}

void LfxDock::_spin_changed(double p_value, const String &p_prop) {
	if (updating_ui) {
		return;
	}
	if (p_prop == "size") {
		_set_prop(p_prop, float(p_value));
	} else {
		_set_prop(p_prop, int(p_value));
	}
}

void LfxDock::_check_toggled(bool p_on, const String &p_prop) {
	if (!updating_ui) {
		_set_prop(p_prop, p_on);
	}
}

void LfxDock::_line_changed(const String &p_text, const String &p_prop) {
	if (!updating_ui) {
		_set_prop(p_prop, p_text);
	}
}

void LfxDock::_color_changed(const Color &p_color, const String &p_prop) {
	if (!updating_ui) {
		_set_prop(p_prop, p_color);
	}
}

void LfxDock::_text_changed() {
	if (updating_ui) {
		return;
	}
	if (from_std(preset->get_preset().text) != text->get_text()) {
		_set_prop("text", text->get_text());
	}
	// In batch mode the preview follows the line the cursor is on.
	if (preset->get_preset().mode == lfx::LabelMode::Batch && preset->get_preset().text_file.empty()) {
		int line = 0;
		for (int i = 0; i < text->cursor_get_line() && i < text->get_line_count(); ++i) {
			if (!text->get_line(i).strip_edges().empty()) {
				++line;
			}
		}
		if (line != preview_line && line < line_count) {
			preview_line = line;
			_update_names();
			_schedule_render();
		}
	}
}

void LfxDock::_style_file_selected(int p_index) {
	if (updating_ui) {
		return;
	}
	const String path = style_file->get_item_metadata(p_index);
	_set_prop("style", path);
	Ref<LfxStyle> st = path.empty() ? Ref<LfxStyle>() : Ref<LfxStyle>(ResourceLoader::load(path, "LfxStyle"));
	if (st.is_valid() && st->is_valid() && !st->has_style(from_std(preset->get_preset().style_name))) {
		const PoolStringArray names = st->get_style_names();
		if (names.size()) {
			_set_prop("style_name", names[0]);
		}
	}
	_sync_ui();
	_rebuild_tree();
}

void LfxDock::_style_name_selected(int p_index) {
	if (updating_ui) {
		return;
	}
	String n = style_name->get_item_text(p_index);
	if (n.ends_with(" " + TTR("(missing)"))) {
		return;
	}
	_set_prop("style_name", n);
	_rebuild_tree();
}

void LfxDock::_effect_scale_mode_selected(int p_index) {
	if (updating_ui) {
		return;
	}
	static const char *const values[] = { "", "auto", "off", "" };
	if (p_index == 3) {
		_set_prop("render_effect_scale", rtos(MAX(effect_scale->get_value(), 0.01)));
	} else {
		_set_prop("render_effect_scale", values[p_index]);
	}
	effect_scale->set_visible(p_index == 3);
}

void LfxDock::_effect_scale_changed(double p_value) {
	if (!updating_ui && effect_scale_mode->get_selected() == 3) {
		_set_prop("render_effect_scale", rtos(p_value));
	}
}

void LfxDock::_browse(const String &p_which) {
	if (p_which == "font") {
		font_dialog->popup_centered_ratio(0.6);
	} else if (p_which == "text_file") {
		text_file_dialog->popup_centered_ratio(0.6);
	} else {
		dir_dialog->popup_centered_ratio(0.6);
	}
}

void LfxDock::_font_selected(const String &p_path) {
	_set_prop("font", p_path);
	_sync_ui();
}

void LfxDock::_text_file_selected(const String &p_path) {
	_set_prop("text_file", p_path);
	_sync_ui();
}

void LfxDock::_dir_selected(const String &p_path) {
	_set_prop("output_dir", p_path.ends_with("/") ? p_path : p_path + "/");
	_sync_ui();
}

void LfxDock::_new_preset() {
	save_dialog->set_current_path((preset_path.empty() ? String("res://") : preset_path.get_base_dir()).plus_file("new_label.lfxpreset"));
	save_dialog->popup_centered_ratio(0.6);
}

void LfxDock::_save_selected(const String &p_path) {
	// Paths in the preset stay as they are (res:// paths are what the dock writes).
	const bool from_scratch = preset_path.empty();
	if (_save_preset(p_path) == OK && from_scratch) {
		EditorSettings::get_singleton()->set_project_metadata("lfx", "scratch", String());
	}
	select_after_scan = p_path;
	_rebuild_tree();
}

void LfxDock::_save_pressed() {
	if (preset_path.empty()) {
		_new_preset();
	} else {
		_save_preset(preset_path);
	}
}

void LfxDock::_zoom_selected(int p_index) {
	_show_preview();
}

void LfxDock::_step_line(int p_delta) {
	preview_line = CLAMP(preview_line + p_delta, 0, line_count - 1);
	_update_names();
	_schedule_render();
}

// =============================================================================================
// Rendering

void LfxDock::_schedule_render() {
	if (render_timer && render_timer->is_inside_tree()) {
		render_timer->start();
	}
}

void LfxDock::_timer_timeout() {
	_start_render();
}

void LfxDock::_start_render() {
	if (busy) {
		render_pending = true;
		return;
	}
	if (preset.is_null()) {
		return;
	}
	const lfx::Preset &p = preset->get_preset();
	if (p.font.empty()) {
		status->set_text(TTR("Pick a .ttf / .otf font."));
		preview->set_texture(Ref<Texture>());
		return;
	}
	Ref<LfxPreset> tmp = preset;
	if (preset_path.empty()) {
		// Scratch: relative paths resolve against res://.
		tmp = Ref<Resource>(preset->duplicate());
		tmp->set_path("res://scratch.lfxpreset", true);
	}
	LfxRenderer::Input in;
	if (main_renderer->make_input(tmp, Dictionary(), in) != OK) {
		status->set_text(main_renderer->get_error());
		preview->set_texture(Ref<Texture>());
		return;
	}
	Vector<LfxRenderer::Job> jobs;
	const String base = preset_path.empty() ? String("res://") : preset_path.get_base_dir();
	if (main_renderer->make_jobs(p, preset_path.get_file().get_basename(), base, jobs) != OK || jobs.empty()) {
		status->set_text(jobs.empty() && main_renderer->get_error().empty() ? TTR("No text.") : main_renderer->get_error());
		preview->set_texture(Ref<Texture>());
		return;
	}
	work_input = in;
	work_text = jobs[CLAMP(preview_line, 0, jobs.size() - 1)].text;
	work_is_batch = false;
	busy = true;
	work_msec = OS::get_singleton()->get_ticks_msec();
	thread.start(_render_thread, this);
}

void LfxDock::_render_thread(void *p_self) {
	LfxDock *self = (LfxDock *)p_self;
	Ref<Image> img;
	const Error err = self->worker_renderer->render_input(self->work_input, self->work_text, img);
	{
		MutexLock lock(self->mutex);
		self->work_image = err == OK ? img : Ref<Image>();
		self->work_error = err == OK ? String() : self->worker_renderer->get_error();
		self->work_warnings = self->worker_renderer->get_warnings();
	}
	self->call_deferred("_render_done");
}

void LfxDock::_render_done() {
	if (thread.is_started()) {
		thread.wait_to_finish();
	}
	busy = false;
	{
		MutexLock lock(mutex);
		if (work_image.is_valid()) {
			const uint64_t ms = OS::get_singleton()->get_ticks_msec() - work_msec;
			String s = vformat("%d×%d px · %d ms", work_image->get_width(), work_image->get_height(), int(ms));
			const lfx::ResolvedRender &o = worker_renderer->get_last_options();
			s += " · " + String(lfx::quantize_name(o.quantize));
			if (work_warnings.size()) {
				s += " · " + vformat(TTR("%d warning(s): "), work_warnings.size()) + work_warnings[0];
			}
			status->set_text(s);
		} else {
			status->set_text(work_error);
		}
	}
	_show_preview();
	if (generate_pending) {
		generate_pending = false;
		_start_generate();
	} else if (render_pending) {
		render_pending = false;
		_start_render();
	}
}

void LfxDock::_show_preview() {
	Ref<Image> img;
	{
		MutexLock lock(mutex);
		img = work_image;
	}
	if (img.is_null() || img->empty()) {
		preview->set_texture(Ref<Texture>());
		return;
	}
	Ref<ImageTexture> tex;
	tex.instance();
	tex->create_from_image(img, 0); // no filter: zoom shows pixels
	preview->set_texture(tex);
	const int z = zoom->get_selected();
	Control *pv = Object::cast_to<Control>(preview->get_parent());
	if (z == 0) {
		preview->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
		pv->set_custom_minimum_size(Size2(0, 120 * EDSCALE));
	} else {
		const int k = z == 1 ? 1 : z == 2 ? 2
										  : 4;
		preview->set_stretch_mode(k == 1 ? TextureRect::STRETCH_KEEP_CENTERED : TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
		pv->set_custom_minimum_size(Size2(0, MAX(120 * EDSCALE, img->get_height() * k)));
	}
}

// =============================================================================================
// Generation

void LfxDock::_generate_pressed() {
	if (preset.is_null()) {
		return;
	}
	Ref<LfxPreset> tmp = preset;
	if (preset_path.empty()) {
		tmp = Ref<Resource>(preset->duplicate());
		tmp->set_path("res://scratch.lfxpreset", true);
	}
	LfxRenderer::Input in;
	if (main_renderer->make_input(tmp, Dictionary(), in) != OK) {
		_show_message(main_renderer->get_error());
		return;
	}
	Vector<LfxRenderer::Job> jobs;
	const String base = preset_path.empty() ? String("res://") : preset_path.get_base_dir();
	String dir;
	if (main_renderer->make_jobs(preset->get_preset(), preset_path.empty() ? String("label") : preset_path.get_file().get_basename(), base, jobs, &dir) != OK || jobs.empty()) {
		_show_message(jobs.empty() && main_renderer->get_error().empty() ? TTR("No text.") : main_renderer->get_error());
		return;
	}
	work_input = in;
	work_jobs = jobs;
	work_out_dir = dir;
	Vector<String> existing;
	for (int i = 0; i < jobs.size(); ++i) {
		if (FileAccess::exists(jobs[i].png_path)) {
			existing.push_back(jobs[i].png_path.get_file());
		}
	}
	if (existing.size()) {
		String list;
		for (int i = 0; i < existing.size() && i < 8; ++i) {
			list += "\n  " + existing[i];
		}
		if (existing.size() > 8) {
			list += "\n  ...";
		}
		_ask(vformat(TTR("%d of %d file(s) in %s already exist and will be overwritten:"), existing.size(), jobs.size(), dir) + list, PENDING_OVERWRITE, Dictionary(), TTR("Overwrite"));
		return;
	}
	_start_generate();
}

void LfxDock::_start_generate() {
	if (busy) {
		generate_pending = true;
		return;
	}
	busy = true;
	cancel_requested = false;
	work_is_batch = true;
	work_done = 0;
	work_written.clear();
	work_failed.clear();
	work_msec = OS::get_singleton()->get_ticks_msec();
	progress->set_max(work_jobs.size());
	progress->set_value(0);
	progress->show();
	cancel_button->show();
	generate_button->set_disabled(true);
	status->set_text(vformat(TTR("Generating %d label(s)..."), work_jobs.size()));
	thread.start(_generate_thread, this);
}

void LfxDock::_generate_thread(void *p_self) {
	LfxDock *self = (LfxDock *)p_self;
	const int n = self->work_jobs.size();
	LfxRenderer::Input in = self->work_input;
	in.float_output = false;
	for (int i = 0; i < n && !self->cancel_requested; ++i) {
		const LfxRenderer::Job &j = self->work_jobs[i];
		Ref<Image> img;
		Error err = self->worker_renderer->render_input(in, j.text, img);
		if (err == OK) {
			err = self->worker_renderer->save_last(j.png_path, in.preset.output.json, self->worker_renderer->get_last_options().quantize);
		}
		{
			MutexLock lock(self->mutex);
			if (err == OK) {
				self->work_written.push_back(j.png_path);
			} else {
				self->work_failed.push_back(j.png_path.get_file() + ": " + self->worker_renderer->get_error());
			}
		}
		self->call_deferred("_generate_progress", i + 1, n);
	}
	self->call_deferred("_generate_done");
}

void LfxDock::_generate_progress(int p_done, int p_total) {
	progress->set_value(p_done);
}

void LfxDock::_generate_done() {
	if (thread.is_started()) {
		thread.wait_to_finish();
	}
	busy = false;
	progress->hide();
	cancel_button->hide();
	generate_button->set_disabled(false);
	const uint64_t ms = OS::get_singleton()->get_ticks_msec() - work_msec;
	String s;
	{
		MutexLock lock(mutex);
		s = vformat(TTR("%d label(s) written to %s in %d ms."), work_written.size(), work_out_dir, int(ms));
		if (cancel_requested) {
			s += " " + TTR("Cancelled.");
		}
		if (work_failed.size()) {
			s += " " + vformat(TTR("%d failed: %s"), work_failed.size(), work_failed[0]);
			for (int i = 0; i < work_failed.size(); ++i) {
				WARN_PRINT("lfx: " + work_failed[i]);
			}
		}
	}
	status->set_text(s);
	if (work_out_dir.begins_with("res://")) {
		EditorFileSystem::get_singleton()->scan_changes();
	}
	if (render_pending) {
		render_pending = false;
		_start_render();
	}
}

void LfxDock::_cancel_pressed() {
	cancel_requested = true;
}

// =============================================================================================

void LfxDock::_bind_methods() {
	ClassDB::bind_method(D_METHOD("_filesystem_changed"), &LfxDock::_filesystem_changed);
	ClassDB::bind_method(D_METHOD("_filter_changed"), &LfxDock::_filter_changed);
	ClassDB::bind_method(D_METHOD("_show_hidden_toggled"), &LfxDock::_show_hidden_toggled);
	ClassDB::bind_method(D_METHOD("_unhide_all"), &LfxDock::_unhide_all);
	ClassDB::bind_method(D_METHOD("_refresh"), &LfxDock::_refresh);
	ClassDB::bind_method(D_METHOD("_tree_selected"), &LfxDock::_tree_selected);
	ClassDB::bind_method(D_METHOD("_tree_activated"), &LfxDock::_tree_activated);
	ClassDB::bind_method(D_METHOD("_tree_rmb"), &LfxDock::_tree_rmb);
	ClassDB::bind_method(D_METHOD("_tree_empty_rmb"), &LfxDock::_tree_empty_rmb);
	ClassDB::bind_method(D_METHOD("_tree_edited"), &LfxDock::_tree_edited);
	ClassDB::bind_method(D_METHOD("_menu_id"), &LfxDock::_menu_id);
	ClassDB::bind_method(D_METHOD("_option_changed"), &LfxDock::_option_changed);
	ClassDB::bind_method(D_METHOD("_spin_changed"), &LfxDock::_spin_changed);
	ClassDB::bind_method(D_METHOD("_check_toggled"), &LfxDock::_check_toggled);
	ClassDB::bind_method(D_METHOD("_line_changed"), &LfxDock::_line_changed);
	ClassDB::bind_method(D_METHOD("_color_changed"), &LfxDock::_color_changed);
	ClassDB::bind_method(D_METHOD("_text_changed"), &LfxDock::_text_changed);
	ClassDB::bind_method(D_METHOD("_style_file_selected"), &LfxDock::_style_file_selected);
	ClassDB::bind_method(D_METHOD("_style_name_selected"), &LfxDock::_style_name_selected);
	ClassDB::bind_method(D_METHOD("_effect_scale_changed"), &LfxDock::_effect_scale_changed);
	ClassDB::bind_method(D_METHOD("_effect_scale_mode_selected"), &LfxDock::_effect_scale_mode_selected);
	ClassDB::bind_method(D_METHOD("_browse"), &LfxDock::_browse);
	ClassDB::bind_method(D_METHOD("_font_selected"), &LfxDock::_font_selected);
	ClassDB::bind_method(D_METHOD("_text_file_selected"), &LfxDock::_text_file_selected);
	ClassDB::bind_method(D_METHOD("_dir_selected"), &LfxDock::_dir_selected);
	ClassDB::bind_method(D_METHOD("_save_selected"), &LfxDock::_save_selected);
	ClassDB::bind_method(D_METHOD("_new_preset"), &LfxDock::_new_preset);
	ClassDB::bind_method(D_METHOD("_save_pressed"), &LfxDock::_save_pressed);
	ClassDB::bind_method(D_METHOD("_generate_pressed"), &LfxDock::_generate_pressed);
	ClassDB::bind_method(D_METHOD("_cancel_pressed"), &LfxDock::_cancel_pressed);
	ClassDB::bind_method(D_METHOD("_confirmed"), &LfxDock::_confirmed);
	ClassDB::bind_method(D_METHOD("_confirm_custom"), &LfxDock::_confirm_custom);
	ClassDB::bind_method(D_METHOD("_zoom_selected"), &LfxDock::_zoom_selected);
	ClassDB::bind_method(D_METHOD("_step_line"), &LfxDock::_step_line);
	ClassDB::bind_method(D_METHOD("_timer_timeout"), &LfxDock::_timer_timeout);
	ClassDB::bind_method(D_METHOD("_render_done"), &LfxDock::_render_done);
	ClassDB::bind_method(D_METHOD("_generate_progress"), &LfxDock::_generate_progress);
	ClassDB::bind_method(D_METHOD("_generate_done"), &LfxDock::_generate_done);
	ClassDB::bind_method(D_METHOD("_set_style_text"), &LfxDock::_set_style_text);
	ClassDB::bind_method(D_METHOD("_apply_layout"), &LfxDock::_apply_layout);
	ClassDB::bind_method(D_METHOD("_scan_done"), &LfxDock::_scan_done);
	ClassDB::bind_method(D_METHOD("_save_layout"), &LfxDock::_save_layout);
	ClassDB::bind_method(D_METHOD("_split_dragged"), &LfxDock::_split_dragged);
}

#endif // TOOLS_ENABLED
