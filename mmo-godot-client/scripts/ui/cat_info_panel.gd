extends Control
class_name CatInfoPanel

const _P := preload("res://scripts/ui/pixel_palette.gd")

@onready var _title: Label = %TitleLabel
@onready var _stage_badge: Label = %StageBadge
@onready var _detail: Label = %DetailLabel

func show_cat(profile: CatProfile, cat_id: String = "", extra_lines: String = "") -> void:
	if profile == null:
		return
	_title.text = "「%s」" % profile.display_name()
	_stage_badge.text = profile.stage_display_name()
	if profile.is_adult():
		_stage_badge.add_theme_color_override("font_color", _P.ACCENT)
	else:
		_stage_badge.add_theme_color_override("font_color", _P.SKY)
	var body := profile.detail_text(cat_id)
	if extra_lines.strip_edges() != "":
		body += "\n\n" + extra_lines.strip_edges()
	_detail.text = body
	visible = true
	move_to_front()

func hide_panel() -> void:
	visible = false

func _on_close_pressed() -> void:
	hide_panel()

func _on_backdrop_gui_input(event: InputEvent) -> void:
	if event is InputEventMouseButton:
		var mb := event as InputEventMouseButton
		if mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT:
			hide_panel()
