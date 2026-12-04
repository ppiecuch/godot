extends Control
# Demo runner: a sidebar of examples. Everything on the right is a .gui component
# created through the GUI singleton.

const SHOWCASES := [
	["Main menu", "MainMenu"],
	["Controls", "ControlsShowcase"],
	["Dashboard", "Dashboard"],
	["Settings", "SettingsPanel"],
	["Profile", "ProfileCard"],
	["Login", "LoginForm"],
]

var _stage: MarginContainer
var _current: Node
var _banners: VBoxContainer
var _log: Label

func _ready() -> void:
	var root := HBoxContainer.new()
	root.set_anchors_and_margins_preset(Control.PRESET_WIDE)
	add_child(root)

	var side := VBoxContainer.new()
	side.rect_min_size = Vector2(190, 0)
	root.add_child(side)
	var heading := Label.new()
	heading.text = "Showcases"
	side.add_child(heading)
	for entry in SHOWCASES:
		var b := Button.new()
		b.text = entry[0]
		b.connect("pressed", self, "_show", [entry[1]])
		side.add_child(b)

	side.add_child(HSeparator.new())
	var alerts := Label.new()
	alerts.text = "Alerts"
	side.add_child(alerts)
	_add_button(side, "Confirm delete", "_on_confirm")
	_add_button(side, "Error dialog", "_on_error")
	_add_button(side, "Wrapped content", "_on_wrapped")
	_add_button(side, "Banner", "_on_banner")

	_log = Label.new()
	_log.autowrap = true
	_log.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_log.valign = Label.VALIGN_BOTTOM
	side.add_child(_log)

	var right := VBoxContainer.new()
	right.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	root.add_child(right)
	_banners = VBoxContainer.new()
	right.add_child(_banners)
	_stage = MarginContainer.new()
	_stage.size_flags_vertical = Control.SIZE_EXPAND_FILL
	right.add_child(_stage)

	_show("Dashboard")

func _add_button(parent: Node, text: String, method: String) -> void:
	var b := Button.new()
	b.text = text
	b.connect("pressed", self, method)
	parent.add_child(b)

func _show(component: String) -> void:
	if _current:
		_current.queue_free()
	_current = GUI.instance(component)
	if _current == null:
		return
	_stage.add_child(_current)

func _on_confirm() -> void:
	var dlg = GUI.popup("DeleteDialog")
	dlg.connect("confirmed", self, "_say", ["Deleted slot 2"])
	dlg.connect("cancelled", self, "_say", ["Delete cancelled"])

func _on_error() -> void:
	var dlg = GUI.popup("ErrorDialog", {"box/head/title:text": "Upload failed"})
	dlg.get_node("box/buttons/retry").connect("pressed", self, "_say", ["Retrying..."])

# ConfirmContent is not a Popup: GUI wraps it (AcceptDialog here, with its own OK button).
func _on_wrapped() -> void:
	var dlg = GUI.popup("ConfirmContent", {
		"title:text": "Quit game?",
		"message:text": "Unsaved progress will be lost.",
		"buttons:visible": false, # AcceptDialog provides its own OK button
	}, "AcceptDialog")
	dlg.connect("confirmed", self, "_say", ["Quit confirmed"])

func _on_banner() -> void:
	var banner = GUI.instance("AlertBanner", {"message": "Saved at %s" % OS.get_time()["second"]})
	banner.connect("dismissed", self, "_say", ["Banner dismissed"])
	_banners.add_child(banner)

func _say(text: String) -> void:
	_log.text = text
