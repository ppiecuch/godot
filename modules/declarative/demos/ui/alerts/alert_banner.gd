extends PanelContainer

signal dismissed

export var message := "Message" setget set_message
export var icon := "i" setget set_icon

func _ready() -> void:
	$row/message.text = message
	$row/icon.text = icon

func set_message(v: String) -> void:
	message = v
	if has_node("row/message"):
		$row/message.text = v

func set_icon(v: String) -> void:
	icon = v
	if has_node("row/icon"):
		$row/icon.text = v

func _on_close() -> void:
	emit_signal("dismissed")
	queue_free()
