extends PopupPanel

signal confirmed
signal cancelled

func _on_ok() -> void:
	emit_signal("confirmed")
	hide()

func _on_cancel() -> void:
	emit_signal("cancelled")
	hide()
