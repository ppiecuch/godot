extends HBoxContainer

signal changed(value)

export var caption := "Value" setget set_caption
export var value := 50.0 setget set_value

func _ready() -> void:
	$caption.text = caption
	$slider.value = value
	$readout.text = str(int(value))

func set_caption(v: String) -> void:
	caption = v
	if has_node("caption"):
		$caption.text = v

func set_value(v: float) -> void:
	value = v
	if has_node("slider"):
		$slider.value = v

func _on_value_changed(v: float) -> void:
	value = v
	$readout.text = str(int(v))
	emit_signal("changed", v)
