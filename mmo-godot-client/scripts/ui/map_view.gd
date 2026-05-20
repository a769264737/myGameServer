extends Control
class_name MapView

const _P := preload("res://scripts/ui/pixel_palette.gd")

const TILE := 40
const GAP := 2

var game_state: GameState

var _tile_colors := {
	"wall": Color("484858"),
	"monster": _P.MONSTER,
	"key": _P.ACCENT,
	"door_locked": _P.WOOD_DARK,
	"stair_up": _P.SKY_DEEP,
	"stair_down": _P.SKY_DEEP,
	"bonfire": _P.ORB_FIRE,
	"default": _P.BG_INPUT,
}

func _ready() -> void:
	_apply_map_minimum_size()
	resized.connect(_on_resized)

func _on_resized() -> void:
	queue_redraw()

func _map_pixel_size() -> Vector2:
	var step := TILE + GAP
	return Vector2(
		MsgIds.MAP_SIZE * step + 8,
		MsgIds.MAP_SIZE * step + 8,
	)

func _draw_offset() -> Vector2:
	var ms := _map_pixel_size()
	return Vector2(
		maxf(0.0, (size.x - ms.x) * 0.5),
		maxf(0.0, (size.y - ms.y) * 0.5),
	)

func _apply_map_minimum_size() -> void:
	custom_minimum_size = _map_pixel_size()

func _draw() -> void:
	if game_state == null:
		return
	var off := _draw_offset()
	var my := game_state.get_my_state()
	var cur_floor := int(my.get("floor", 1)) if not my.is_empty() else 1
	var step := TILE + GAP
	for y in range(MsgIds.MAP_SIZE):
		for x in range(MsgIds.MAP_SIZE):
			var px := off.x + x * step + 4
			var py := off.y + y * step + 4
			var col: Color = _tile_colors["default"]
			var obj = MapLogic.get_map_obj_at(game_state.map_objects, x, y, cur_floor)
			if obj != null:
				var t: String = str(obj.get("type", ""))
				col = _tile_colors.get(t, _tile_colors["default"])
			var r := Rect2i(int(px), int(py), TILE, TILE)
			draw_rect(r, col)
			draw_rect(Rect2i(r.position.x, r.position.y, r.size.x, 2), _P.BORDER)
			draw_rect(Rect2i(r.position.x, r.position.y, 2, r.size.y), _P.BORDER)
	if not my.is_empty():
		var ux := int(my.get("x", 0))
		var uy := int(my.get("y", 0))
		var ppx := off.x + ux * step + 4 + 8
		var ppy := off.y + uy * step + 4 + 8
		draw_rect(Rect2i(int(ppx), int(ppy), 24, 24), _P.PLAYER)
		draw_rect(Rect2i(int(ppx) + 6, int(ppy) + 6, 4, 4), _P.BORDER)
		draw_rect(Rect2i(int(ppx) + 14, int(ppy) + 6, 4, 4), _P.BORDER)
