extends Control
class_name BattleOrbCell

var orb_color: Color = Color("181820")

func _ready() -> void:
	custom_minimum_size = Vector2(48, 48)
	mouse_filter = Control.MOUSE_FILTER_IGNORE

func set_orb_color(c: Color) -> void:
	orb_color = c
	queue_redraw()

func _draw() -> void:
	var center := size * 0.5
	var radius := minf(size.x, size.y) * 0.42
	if orb_color.a < 0.01:
		return
	draw_circle(center, radius + 1.5, Color("101018"))
	draw_circle(center, radius, orb_color)
	var hi := orb_color.lightened(0.18)
	draw_circle(center + Vector2(-radius * 0.22, -radius * 0.22), radius * 0.22, hi)
