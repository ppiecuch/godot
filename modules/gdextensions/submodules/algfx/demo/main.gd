extends Control

# al_gui demo: the mixer panel (mixer.rc) in an AlGuiControl, and an output
# meter drawn with GdAlBitmapGfx into an AlBitmapGfxNode.
# Run with `-- --selftest` to click through it and quit with the result.

onready var gui = $Gui
onready var theme_picker: OptionButton = $Top/Theme
onready var scale_box: SpinBox = $Top/Scale
onready var meter = $Meter
onready var log_label: Label = $Log

var meter_bmp
var level := 0.0
var lines := []
var seen := {}


func _ready():
	var themes = gui.get_theme_names()
	for t in themes:
		theme_picker.add_item(t)
	theme_picker.select(themes.find(gui.gui_theme)) # the theme set in main.tscn
	theme_picker.connect("item_selected", self, "_on_theme_selected")
	scale_box.connect("value_changed", self, "_on_scale_changed")

	gui.connect("activated", self, "_on_activated")
	gui.connect("changed", self, "_on_changed")
	gui.connect("modal_result", self, "_on_modal_result")
	gui.connect("closed", self, "_on_closed")
	gui.grab_focus()

	meter_bmp = AlBitmapGfx.create_bitmap(64, 128)
	meter.bitmap = meter_bmp
	_log("al_gfx " + AlBitmapGfx.get_version() + ", themes in this build: " + PoolStringArray(themes).join(", "))
	if "--selftest" in OS.get_cmdline_args():
		_selftest()


func _process(_delta):
	# a fake output level following the volume slider, unless muted
	var target := 0.0
	if gui.get_value("ID_MUTE") == 0:
		var wobble = 0.65 + 0.35 * abs(sin(OS.get_ticks_msec() / 170.0))
		target = gui.get_value("ID_VOLUME") / 100.0 * wobble
	level = lerp(level, target, 0.25)
	gui.set_value("ID_LEVEL", int(level * 100))
	_draw_meter()


func _draw_meter():
	meter_bmp.clear(Color(0.06, 0.06, 0.08))
	var bars := 12
	for i in range(bars):
		var c := Color(0.2, 0.85, 0.3)
		if i >= 10:
			c = Color(1.0, 0.25, 0.2)
		elif i >= 8:
			c = Color(1.0, 0.8, 0.2)
		if float(i) / bars >= level:
			c = c.darkened(0.8)
		var y := 120 - i * 10
		meter_bmp.rectfill(10, y - 7, 53, y, c)
	meter_bmp.text_centered("%d%%" % int(level * 100), 32, 2, Color.white)
	meter.mark_dirty() # auto_update is off: upload the changed rows only


func _on_theme_selected(index):
	gui.gui_theme = theme_picker.get_item_text(index)
	_log("theme: " + gui.gui_theme)


func _on_scale_changed(value):
	gui.pixel_scale = int(value)
	gui.rect_size = Vector2(400, 300) * gui.pixel_scale


func _on_activated(id, value):
	seen[id] = true
	_log("activated " + id)
	match id:
		"ID_APPLY":
			gui.set_text("ID_STATUS", "Applied preset '%s'" % gui.get_text("ID_NAME"))
		"ID_RESET":
			gui.reload()
		"ID_QUIT":
			gui.alert("quit", "Quit the demo?", ["&Yes", "&No"])


func _on_changed(id, value, text):
	seen[id] = true
	_log("changed %s = %d %s" % [id, value, text])


func _on_modal_result(tag, value):
	_log("alert %s -> %d" % [tag, value])
	if tag == "quit" and value == 1:
		get_tree().quit()


func _on_closed(id, value):
	_log("closed by %s; reopening" % id)
	gui.reload()


func _log(text):
	lines.append(text)
	if lines.size() > 4:
		lines.pop_front()
	log_label.text = PoolStringArray(lines).join("\n")
	print(text)


# --- self test: scripted input through the control -------------------------

func _frames(n):
	for _i in range(n):
		yield(get_tree(), "idle_frame")


func _click(id):
	var r: Rect2 = gui.get_control_rect(id)
	var p = r.position + Vector2(min(6, r.size.x / 2), r.size.y / 2)
	var mm = InputEventMouseMotion.new()
	mm.position = p
	gui._gui_input(mm)
	for down in [true, false]:
		var mb = InputEventMouseButton.new()
		mb.position = p
		mb.button_index = BUTTON_LEFT
		mb.pressed = down
		gui._gui_input(mb)
		yield(_frames(3), "completed")
	yield(_frames(25), "completed") # past the double-click window


func _selftest():
	var ok := true
	yield(_frames(5), "completed")
	ok = ok and gui.has_control("ID_MUTE")
	var mute_before = gui.get_value("ID_MUTE")
	yield(_click("ID_MUTE"), "completed")
	ok = ok and gui.get_value("ID_MUTE") == 1 - mute_before and seen.has("ID_MUTE")
	yield(_click("ID_APPLY"), "completed")
	ok = ok and seen.has("ID_APPLY") and gui.get_text("ID_STATUS").begins_with("Applied")
	for t in gui.get_theme_names():
		gui.gui_theme = t
		yield(_frames(3), "completed")
		ok = ok and gui.has_control("ID_VOLUME") and gui.get_texture() != null
	ok = ok and meter.get_texture() != null
	var nodes = PoolVector2Array([Vector2(0, 0), Vector2(30, 0), Vector2(30, 30), Vector2(0, 30)])
	ok = ok and AlBitmapGfx.calc_bezigon(nodes, 0.25, 8).size() == 32
	ok = ok and AlBitmapGfx.get_version_info()["gui"] == AlBitmapGfx.get_version()
	gui.gui_theme = "allegro"
	yield(_frames(10), "completed")
	var shot = get_viewport().get_texture().get_data()
	shot.flip_y()
	shot.save_png("user://selftest.png")
	print("SELFTEST " + ("OK" if ok else "FAILED") + " (screenshot: %s)" % ProjectSettings.globalize_path("user://selftest.png"))
	get_tree().quit(0 if ok else 1)
