class_name PixelThemeBuilder
extends RefCounted

const _P := preload("res://scripts/ui/pixel_palette.gd")
const _K := preload("res://scripts/ui/kenney_ui_theme.gd")

static var _font_cache: Dictionary = {}

static func build() -> Theme:
	var theme := Theme.new()
	var font := get_font(14)
	theme.default_font = font
	theme.default_font_size = 14

	if _K.is_available():
		_apply_kenney(theme, font)
	else:
		_apply_flat(theme, font)

	theme.set_constant("h_separation", "GridContainer", 6)
	theme.set_constant("v_separation", "GridContainer", 6)
	return theme

static func get_font(size: int) -> Font:
	if _font_cache.has(size):
		return _font_cache[size]
	var font := SystemFont.new()
	font.font_names = PackedStringArray([
		"Microsoft YaHei UI", "SimHei", "PingFang SC", "Noto Sans SC", "sans-serif",
	])
	font.font_weight = 700
	font.antialiasing = TextServer.FONT_ANTIALIASING_NONE
	font.hinting = TextServer.HINTING_NONE
	font.subpixel_positioning = TextServer.SUBPIXEL_POSITIONING_DISABLED
	_font_cache[size] = font
	return font

static func apply_world_label(label: Label, size: int = 16, color: Color = _P.TEXT_LIGHT) -> void:
	label.add_theme_font_override("font", get_font(size))
	label.add_theme_font_size_override("font_size", size)
	label.add_theme_color_override("font_color", color)

static func _apply_kenney(theme: Theme, font: Font) -> void:
	var sb: Dictionary = _K.build_styleboxes()
	var panel: StyleBox = sb["panel"]
	var btn_n: StyleBox = sb["btn_normal"]
	var btn_h: StyleBox = sb["btn_hover"]
	var btn_p: StyleBox = sb["btn_pressed"]
	var btn_d: StyleBox = sb["btn_disabled"]
	btn_d.modulate_color = Color(1, 1, 1, 0.55)

	theme.set_stylebox("panel", "PanelContainer", panel)
	theme.set_stylebox("panel", "PopupPanel", panel)
	_set_btn_states(theme, "Button", btn_n, btn_h, btn_p, btn_d)

	theme.set_stylebox("normal", "LineEdit", sb["input"])
	theme.set_stylebox("focus", "LineEdit", sb["input_focus"])
	theme.set_stylebox("read_only", "LineEdit", sb["input"])

	theme.set_stylebox("normal", "ItemList", sb["list"])
	theme.set_stylebox("selected", "ItemList", sb["list_selected"])
	theme.set_stylebox("selected_focus", "ItemList", sb["list_selected"])

	theme.set_stylebox("normal", "ProgressBar", sb["progress_bg"])
	theme.set_stylebox("fill", "ProgressBar", sb["progress_fill"])

	_bind_fonts(theme, font)
	theme.set_color("font_color", "Label", _P.KENNEY_TEXT)
	theme.set_color("font_color", "Button", _P.KENNEY_TEXT)
	theme.set_color("font_color", "LineEdit", _P.KENNEY_TEXT)
	theme.set_color("font_placeholder_color", "LineEdit", _P.KENNEY_TEXT_MUTED)
	theme.set_color("font_color", "ItemList", _P.KENNEY_TEXT)
	theme.set_color("font_selected_color", "ItemList", _P.KENNEY_TEXT)
	theme.set_color("font_color", "CheckBox", _P.KENNEY_TEXT)
	theme.set_color("font_color", "ProgressBar", _P.KENNEY_TEXT)

static func _apply_flat(theme: Theme, font: Font) -> void:
	var panel := _box(_P.BG_PANEL, _P.BORDER, 0)
	theme.set_stylebox("panel", "PanelContainer", panel)
	theme.set_stylebox("panel", "PopupPanel", panel)

	var btn := _box(_P.BG_PANEL_LIGHT, _P.BORDER, 2)
	var btn_hover := _box(_P.BORDER_HI, _P.ACCENT, 2)
	var btn_pressed := _box(_P.ACCENT_PRESS, _P.BORDER, 2)
	var btn_disabled := _box(_P.BG_INPUT, _P.BORDER, 2)
	_set_btn_states(theme, "Button", btn, btn_hover, btn_pressed, btn_disabled)

	var input := _box(_P.BG_INPUT, _P.BORDER, 2)
	var input_focus := _box(_P.BG_INPUT, _P.ACCENT, 2)
	theme.set_stylebox("normal", "LineEdit", input)
	theme.set_stylebox("focus", "LineEdit", input_focus)
	theme.set_stylebox("read_only", "LineEdit", input)

	theme.set_stylebox("normal", "ItemList", _box(_P.BG_INPUT, _P.BORDER, 2))
	theme.set_stylebox("selected", "ItemList", _box(_P.BG_PANEL_LIGHT, _P.ACCENT, 2))
	theme.set_stylebox("selected_focus", "ItemList", _box(_P.BG_PANEL_LIGHT, _P.ACCENT, 2))

	theme.set_stylebox("normal", "ProgressBar", _box(_P.BG_INPUT, _P.BORDER, 0))
	theme.set_stylebox("fill", "ProgressBar", _box(_P.OK, _P.BORDER, 0))

	_bind_fonts(theme, font)
	theme.set_color("font_color", "Label", _P.TEXT_LIGHT)
	theme.set_color("font_color", "Button", _P.TEXT_LIGHT)
	theme.set_color("font_color", "LineEdit", _P.TEXT_LIGHT)
	theme.set_color("font_placeholder_color", "LineEdit", _P.TEXT_MUTED)
	theme.set_color("font_color", "ItemList", _P.TEXT_LIGHT)
	theme.set_color("font_selected_color", "ItemList", _P.TEXT_DARK)
	theme.set_color("font_color", "CheckBox", _P.TEXT_LIGHT)

static func _bind_fonts(theme: Theme, font: Font) -> void:
	theme.set_font("font", "Label", font)
	theme.set_font("font", "Button", font)
	theme.set_font("font", "LineEdit", font)
	theme.set_font_size("font_size", "Label", 14)
	theme.set_font_size("font_size", "Button", 14)
	theme.set_font_size("font_size", "LineEdit", 14)
	theme.set_font_size("small_font_size", "ItemList", 12)

static func _box(bg: Color, border: Color, margin: int) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = bg
	s.border_color = border
	s.set_border_width_all(2)
	s.set_corner_radius_all(0)
	s.set_content_margin_all(margin)
	s.anti_aliasing = false
	return s

static func _set_btn_states(
	theme: Theme,
	cls: StringName,
	normal: StyleBox,
	hover: StyleBox,
	pressed: StyleBox,
	disabled: StyleBox,
) -> void:
	theme.set_stylebox("normal", cls, normal)
	theme.set_stylebox("hover", cls, hover)
	theme.set_stylebox("pressed", cls, pressed)
	theme.set_stylebox("disabled", cls, disabled)
	theme.set_stylebox("focus", cls, hover)
