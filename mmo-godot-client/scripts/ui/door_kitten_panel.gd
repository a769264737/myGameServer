extends PanelContainer
class_name DoorKittenPanel

signal adopt_pressed
signal discard_pressed

@onready var _text: Label = %DetailLabel

var _profile: CatProfile

func show_kitten(profile: CatProfile) -> void:
	_profile = profile
	_text.text = profile.detail_text() + "\n\n是否领养这只门口幼猫？"
	visible = true
	move_to_front()

func hide_panel() -> void:
	visible = false
	_profile = null

func _on_adopt_pressed() -> void:
	if _profile != null:
		adopt_pressed.emit()

func _on_discard_pressed() -> void:
	discard_pressed.emit()
	hide_panel()
