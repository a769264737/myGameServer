class_name KenneyUiTheme
extends RefCounted

## Kenney UI Pack: Pixel Adventure — Large / Thick outline (32×32, CC0)
## https://www.kenney.nl/assets/ui-pack-pixel-adventure

const TILE_DIR := "res://assets/kenney_ui_pixel_adventure/Tiles/Large tiles/Thick outline/"

const PATCH_MARGIN := 10
const CONTENT_MARGIN := 8
const BTN_CONTENT_MARGIN := 6

# Tile indices (see pack Preview.png / Sample.png)
const T_PANEL := "tile_0000.png"       # parchment panel
const T_BTN := "tile_0001.png"         # wood button
const T_PANEL_GREY := "tile_0002.png"  # slate panel / input bg
const T_BTN_HOVER := "tile_0034.png"   # green accent button
const T_PROGRESS_FILL := "tile_0045.png"

static var _tex_cache: Dictionary = {}

static func is_available() -> bool:
	return ResourceLoader.exists(_tile_path(T_PANEL))

static func build_styleboxes() -> Dictionary:
	return {
		"panel": patch(T_PANEL),
		"btn_normal": patch(T_BTN, PATCH_MARGIN, BTN_CONTENT_MARGIN),
		"btn_hover": patch(T_BTN_HOVER, PATCH_MARGIN, BTN_CONTENT_MARGIN),
		"btn_pressed": patch(T_PANEL_GREY, PATCH_MARGIN, BTN_CONTENT_MARGIN),
		"btn_disabled": patch(T_PANEL_GREY, PATCH_MARGIN, BTN_CONTENT_MARGIN),
		"input": patch(T_PANEL_GREY, PATCH_MARGIN, CONTENT_MARGIN),
		"input_focus": patch(T_BTN_HOVER, PATCH_MARGIN, CONTENT_MARGIN),
		"list": patch(T_PANEL_GREY, PATCH_MARGIN, CONTENT_MARGIN),
		"list_selected": patch(T_BTN_HOVER, PATCH_MARGIN, CONTENT_MARGIN),
		"progress_bg": patch(T_PANEL_GREY, 8, 4),
		"progress_fill": patch(T_PROGRESS_FILL, 8, 4),
	}

static func patch(file: String, margin: int = PATCH_MARGIN, content: int = CONTENT_MARGIN) -> StyleBoxTexture:
	var s := StyleBoxTexture.new()
	s.texture = load_tile(file)
	s.set_texture_margin_all(margin)
	s.set_content_margin_all(content)
	s.axis_stretch_horizontal = StyleBoxTexture.AXIS_STRETCH_MODE_TILE
	s.axis_stretch_vertical = StyleBoxTexture.AXIS_STRETCH_MODE_TILE
	s.modulate_color = Color.WHITE
	return s

static func load_tile(file: String) -> Texture2D:
	if _tex_cache.has(file):
		return _tex_cache[file]
	var path := _tile_path(file)
	var tex: Texture2D = load(path)
	if tex == null:
		push_warning("KenneyUiTheme: missing %s" % path)
		return null
	_tex_cache[file] = tex
	return tex

static func _tile_path(file: String) -> String:
	return TILE_DIR + file
