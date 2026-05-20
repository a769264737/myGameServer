extends Node

const _THEME := preload("res://scripts/ui/pixel_theme_builder.gd")

func _ready() -> void:
	var theme := _THEME.build()
	get_tree().root.theme = theme
	_apply_viewport_pixel_settings()

func _apply_viewport_pixel_settings() -> void:
	var vp := get_viewport()
	if vp == null:
		return
	vp.snap_2d_transforms_to_pixel = true
	vp.snap_2d_vertices_to_pixel = true
	vp.canvas_item_default_texture_filter = Viewport.DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST
