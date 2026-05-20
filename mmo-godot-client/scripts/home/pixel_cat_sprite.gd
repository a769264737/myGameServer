extends Node2D
class_name PixelCatSprite

var body_color: Color = Color("f08830")
var facing_left: bool = false

func set_body_color(c: Color) -> void:
	body_color = c
	queue_redraw()

func set_facing_left(left: bool) -> void:
	if facing_left != left:
		facing_left = left
		queue_redraw()

func _draw() -> void:
	var flip := -1.0 if facing_left else 1.0
	var ox := 0.0
	var dark := body_color.darkened(0.22)
	var light := body_color.lightened(0.12)
	var outline := Color("1a1828")

	_draw_px(ox + flip * -20, -6, 8, 6, outline)
	_draw_px(ox + flip * -18, -4, 28, 14, body_color)
	_draw_px(ox + flip * -16, -18, 20, 12, body_color)
	_draw_px(ox + flip * -18, -22, 6, 6, light)
	_draw_px(ox + flip * 2, -22, 6, 6, light)
	_draw_px(ox + flip * -12, -14, 4, 4, outline)
	_draw_px(ox + flip * -4, -14, 4, 4, outline)
	_draw_px(ox + flip * 14, -2, 10, 4, dark)
	_draw_px(ox + flip * 18, -6, 8, 8, dark)

func _draw_px(x: float, y: float, w: float, h: float, col: Color) -> void:
	draw_rect(Rect2(floor(x), floor(y), w, h), col)
