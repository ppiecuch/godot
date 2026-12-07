/*************************************************************************/
/*  lfx_dock.h                                                           */
/*************************************************************************/
/*  lfx: Photoshop layer styles on TTF/OTF labels (liblfx glue).         */
/*  liblfx: see liblfx/NOTICE. Glue: MIT, as the rest of the module.     */
/*************************************************************************/

// The lfx dock: a tree of the project's presets and styles (hide / unhide all / delete / duplicate / rename),
// the selected preset's settings, a live preview, and Generate & Save (single label or one label per line).
// Rendering and batch generation run on a worker thread; generated PNGs keep no link to presets or styles.

#ifndef LFX_DOCK_H
#define LFX_DOCK_H

#ifdef TOOLS_ENABLED

#include "core/os/mutex.h"
#include "core/os/thread.h"
#include "scene/gui/box_container.h"

#include "../lfx_preset.h"
#include "../lfx_renderer.h"
#include "../lfx_style.h"

#include <atomic>

class Button;
class CheckBox;
class ColorPickerButton;
class ConfirmationDialog;
class AcceptDialog;
class EditorFileDialog;
class GridContainer;
class Label;
class LineEdit;
class OptionButton;
class PopupMenu;
class ProgressBar;
class ScrollContainer;
class SplitContainer;
class SpinBox;
class TextEdit;
class TextureRect;
class Timer;
class Tree;
class TreeItem;

class LfxDock : public VBoxContainer {
	GDCLASS(LfxDock, VBoxContainer);

	enum ItemType {
		ITEM_SECTION,
		ITEM_FOLDER,
		ITEM_PRESET,
		ITEM_STYLE_FILE,
		ITEM_STYLE,
		ITEM_YAML, // *.lfx.yaml (claimed by the yaml importer): offered for conversion
	};
	enum MenuId {
		MENU_HIDE,
		MENU_UNHIDE,
		MENU_UNHIDE_ALL,
		MENU_DELETE,
		MENU_DUPLICATE,
		MENU_RENAME,
		MENU_SHOW_IN_FILESYSTEM,
		MENU_CONVERT,
		MENU_USE_STYLE,
		MENU_OPEN_PRESET,
	};
	enum PendingAction {
		PENDING_NONE,
		PENDING_DELETE,
		PENDING_DELETE_FOREVER,
		PENDING_OVERWRITE,
		PENDING_UPDATE_PRESETS,
		PENDING_SWITCH,
	};

	// Layout: three panes in two nested splits, horizontal or vertical by the dock's shape.
	VBoxContainer *pane_library = nullptr;
	ScrollContainer *pane_settings = nullptr;
	ScrollContainer *pane_output = nullptr;
	SplitContainer *outer_split = nullptr;
	SplitContainer *inner_split = nullptr;
	bool layout_horizontal = false;
	// Divider offsets, kept separately per layout ("h_outer", "h_inner", "v_outer", "v_inner"), in
	// <editor settings dir>/lfx_dock.cfg so they apply in every project.
	Dictionary split_offsets;
	bool split_offsets_loaded = false;
	Timer *layout_save_timer = nullptr;

	// Toolbar and tree.
	LineEdit *filter = nullptr;
	Button *new_preset_button = nullptr;
	Button *save_button = nullptr;
	Button *unhide_all_button = nullptr;
	Button *refresh_button = nullptr;
	CheckBox *show_hidden = nullptr;
	Tree *tree = nullptr;
	PopupMenu *tree_menu = nullptr;

	// Preset panel.
	Label *preset_title = nullptr;
	OptionButton *style_file = nullptr;
	OptionButton *style_name = nullptr;
	LineEdit *font_path = nullptr;
	Button *font_browse = nullptr;
	SpinBox *size = nullptr;
	OptionButton *hinting = nullptr;
	CheckBox *kerning = nullptr;
	OptionButton *mode = nullptr;
	TextEdit *text = nullptr;
	LineEdit *text_file = nullptr;
	Button *text_file_browse = nullptr;
	OptionButton *align = nullptr;
	SpinBox *line_spacing = nullptr;
	SpinBox *tracking = nullptr;
	OptionButton *gradient_scope = nullptr;
	OptionButton *effect_scale_mode = nullptr;
	SpinBox *effect_scale = nullptr;
	OptionButton *margin_mode = nullptr;
	SpinBox *margin = nullptr;
	OptionButton *crop = nullptr;
	OptionButton *quantize = nullptr;
	OptionButton *background_mode = nullptr;
	ColorPickerButton *background = nullptr;

	// Preview.
	TextureRect *checker = nullptr;
	TextureRect *preview = nullptr;
	OptionButton *zoom = nullptr;
	Button *prev_line = nullptr;
	Button *next_line = nullptr;
	Label *line_label = nullptr;

	// Output.
	LineEdit *out_dir = nullptr;
	Button *out_dir_browse = nullptr;
	OptionButton *prefix_mode = nullptr;
	LineEdit *prefix = nullptr;
	LineEdit *separator = nullptr;
	OptionButton *number = nullptr;
	SpinBox *number_start = nullptr;
	SpinBox *number_step = nullptr;
	SpinBox *number_digits = nullptr;
	OptionButton *text_part = nullptr;
	LineEdit *pattern = nullptr;
	CheckBox *json = nullptr;
	Label *names_preview = nullptr;
	Button *generate_button = nullptr;
	Button *cancel_button = nullptr;
	ProgressBar *progress = nullptr;
	Label *status = nullptr;

	// Dialogs.
	EditorFileDialog *font_dialog = nullptr;
	EditorFileDialog *text_file_dialog = nullptr;
	EditorFileDialog *dir_dialog = nullptr;
	EditorFileDialog *save_dialog = nullptr;
	ConfirmationDialog *confirm = nullptr;
	AcceptDialog *message = nullptr;
	Button *discard_button = nullptr; // "Don't save" in the confirm dialog
	Timer *render_timer = nullptr;

	// State.
	Ref<LfxPreset> preset; // the preset being edited (a fresh, uncached instance)
	String preset_path; // empty: scratch preset
	bool dirty = false;
	bool updating_ui = false;
	int preview_line = 0;
	int line_count = 1;
	Vector<String> style_files;
	Vector<String> preset_files;
	PendingAction pending = PENDING_NONE;
	Dictionary pending_data;
	Dictionary menu_item; // metadata of the item the context menu is for
	String select_after_scan; // path to select once the file system has picked it up
	bool rename_after_scan = false;

	// Library scan: style/preset summaries parsed on a worker thread, cached by modification time, so the
	// tree never loads files on the main thread.
	struct FileInfo {
		uint64_t mtime = 0;
		bool parsed = false;
		bool valid = false;
		String error;
		PoolStringArray names; // style files: style names
		float source_size = 0; // style files: source.font_size
		String style; // presets: style path as written (resolve against the preset's folder)
		String style_name;
		String font;
		float size = 0;
	};
	Map<String, FileInfo> file_info; // main thread only
	Thread scan_thread;
	Vector<String> scan_queue; // read-only while the scan runs
	Vector<uint64_t> scan_mtimes;
	Map<String, FileInfo> scan_results; // guarded by `mutex`
	std::atomic<bool> scan_cancel;
	bool scan_again = false;
	static void _scan_thread_func(void *p_self);
	static FileInfo _parse_file(const String &p_path);
	void _start_scan();
	void _scan_done();
	const FileInfo *_info(const String &p_path) const;
	void _info_from_style(const String &p_path, const Ref<LfxStyle> &p_style);

	// Worker.
	Thread thread;
	Mutex mutex;
	std::atomic<bool> busy;
	std::atomic<bool> cancel_requested;
	bool render_pending = false;
	bool generate_pending = false;
	bool work_is_batch = false;
	LfxRenderer::Input work_input;
	String work_text;
	Vector<LfxRenderer::Job> work_jobs;
	Ref<LfxRenderer> worker_renderer; // used only on the worker thread while busy
	Ref<LfxRenderer> main_renderer; // job lists and names on the main thread
	Ref<Image> work_image;
	String work_error;
	PoolStringArray work_warnings;
	Vector<String> work_written;
	Vector<String> work_failed;
	int work_done = 0;
	uint64_t work_msec = 0;
	Dictionary work_placement;
	String work_out_dir;

	static void _render_thread(void *p_self);
	static void _generate_thread(void *p_self);

	// Building.
	void _build_ui();
	void _update_layout();
	void _apply_layout(bool p_horizontal);
	String _layout_config_path() const;
	void _load_layout();
	void _save_layout();
	void _split_dragged(int p_offset, const String &p_key);
	Control *_row(GridContainer *p_grid, const String &p_label, Control *p_control);
	OptionButton *_option(const Vector<String> &p_items, const String &p_prop);
	SpinBox *_spin(double p_min, double p_max, double p_step, const String &p_prop);

	// Tree.
	void _scan_files();
	void _rebuild_tree();
	Array _hidden() const;
	void _set_hidden(const Array &p_hidden);
	bool _is_hidden(const String &p_key) const;
	static String _item_key(const Dictionary &p_meta);
	TreeItem *_find_item(TreeItem *p_from, const String &p_path, const String &p_style = String());
	Vector<String> _presets_using(const String &p_style_path, const String &p_style_name = String());

	// Preset panel.
	void _load_preset(const String &p_path);
	void _new_scratch();
	void _sync_ui();
	void _fill_style_options();
	void _set_prop(const String &p_prop, const Variant &p_value);
	void _mark_dirty();
	void _update_title();
	void _update_names();
	void _store_scratch();
	Error _save_preset(const String &p_path);

	// Library actions.
	void _do_delete(bool p_forever);
	void _duplicate(const Dictionary &p_meta);
	void _convert_yaml(const String &p_path);
	Error _write_style_text(const String &p_path, const String &p_text);
	void _set_style_text(const String &p_path, const String &p_text); // undo/redo target
	void _update_preset_references(const String &p_old_path, const String &p_new_path, const String &p_old_style, const String &p_new_style);
	String _unique_path(const String &p_path, const String &p_suffix);
	void _show_message(const String &p_text);
	void _ask(const String &p_text, PendingAction p_action, const Dictionary &p_data, const String &p_ok = String());

	// Rendering.
	void _schedule_render();
	void _start_render();
	void _render_done();
	void _start_generate();
	void _generate_progress(int p_done, int p_total);
	void _generate_done();
	void _show_preview();

protected:
	void _notification(int p_what);
	static void _bind_methods();

	// Signal handlers.
	void _filesystem_changed();
	void _filter_changed(const String &p_text);
	void _show_hidden_toggled(bool p_on);
	void _unhide_all();
	void _refresh();
	void _tree_selected();
	void _tree_activated();
	void _tree_rmb(const Vector2 &p_pos);
	void _tree_empty_rmb(const Vector2 &p_pos);
	void _tree_edited();
	void _menu_id(int p_id);
	void _option_changed(int p_index, const String &p_prop);
	void _spin_changed(double p_value, const String &p_prop);
	void _check_toggled(bool p_on, const String &p_prop);
	void _line_changed(const String &p_text, const String &p_prop);
	void _color_changed(const Color &p_color, const String &p_prop);
	void _text_changed();
	void _style_file_selected(int p_index);
	void _style_name_selected(int p_index);
	void _effect_scale_changed(double p_value);
	void _effect_scale_mode_selected(int p_index);
	void _browse(const String &p_which);
	void _font_selected(const String &p_path);
	void _text_file_selected(const String &p_path);
	void _dir_selected(const String &p_path);
	void _save_selected(const String &p_path);
	void _new_preset();
	void _save_pressed();
	void _generate_pressed();
	void _cancel_pressed();
	void _confirmed();
	void _confirm_custom(const String &p_action);
	void _zoom_selected(int p_index);
	void _step_line(int p_delta);
	void _timer_timeout();

public:
	LfxDock();
	~LfxDock();
};

#endif // TOOLS_ENABLED

#endif // LFX_DOCK_H
