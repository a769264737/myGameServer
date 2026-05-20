extends CharacterBody2D
class_name HouseCat

signal inspect_requested(profile: CatProfile, cat_id: String)

const _GA := preload("res://scripts/game/game_attributes.gd")
const GRAVITY := 1200.0
const WALK_SPEED := 110.0
const JUMP_SPEED := -380.0

var profile: CatProfile
var cat_id: String = ""
var roam_rect := Rect2(200, 420, 880, 80)
var _target_x := 0.0
var _idle_left := 0.0
var _jump_cd := 0.0
var _is_door_display := false
var _base_scale := 1.0

@onready var _visual: Node2D = $Visual
@onready var _sprite: PixelCatSprite = $Visual/PixelCatSprite

func _ready() -> void:
	_attach_inspect_area()

func setup_roaming(cat: CatProfile, id: String, area: Rect2, start_x: float = -1.0) -> void:
	profile = cat
	cat_id = id
	_is_door_display = false
	roam_rect = area
	_apply_stage_scale()
	var floor_top := area.position.y
	var foot_y := _foot_offset()
	if start_x < 0.0:
		start_x = area.position.x + area.size.x * 0.5
	global_position = Vector2(start_x, floor_top - foot_y)
	velocity = Vector2.ZERO
	_target_x = global_position.x
	_pick_new_target()
	_idle_left = randf_range(0.2, 1.0)
	_tint_from_profile()
	set_physics_process(true)
	set_process(false)

func setup_door_display(cat: CatProfile, world_pos: Vector2) -> void:
	profile = cat
	cat_id = ""
	_is_door_display = true
	roam_rect = Rect2(world_pos.x - 50.0, world_pos.y - 40.0, 100.0, 40.0)
	_base_scale = CatProfile.VISUAL_SCALE_DOOR_KITTEN
	_apply_visual_scale(_base_scale)
	global_position = world_pos - Vector2(0, _foot_offset() - 20.0)
	velocity = Vector2.ZERO
	_target_x = world_pos.x
	_tint_from_profile()
	set_physics_process(false)
	set_process(true)
	_idle_left = 0.0
	_update_click_area_radius()

func _apply_stage_scale() -> void:
	if profile == null:
		_base_scale = 1.0
	else:
		_base_scale = profile.visual_scale()
	_apply_visual_scale(_base_scale)
	_update_click_area_radius()

func _apply_visual_scale(s: float) -> void:
	var sy := s
	var sx := sy if _visual.scale.x >= 0 else -sy
	_visual.scale = Vector2(sx, sy)

func _foot_offset() -> float:
	return 18.0 + _base_scale * 14.0

func _process(_delta: float) -> void:
	if not _is_door_display:
		return
	var t := Time.get_ticks_msec() * 0.003
	var pulse := 1.0 + sin(t) * 0.04
	_apply_visual_scale(_base_scale * pulse)

func _tint_from_profile() -> void:
	if profile == null or _sprite == null:
		return
	_sprite.set_body_color(_GA.cat_tint_color(profile.attrs))

func _physics_process(delta: float) -> void:
	_jump_cd = maxf(0.0, _jump_cd - delta)
	if not is_on_floor():
		velocity.y += GRAVITY * delta
	else:
		if velocity.y > 0.0:
			velocity.y = 0.0
		_think_on_floor(delta)
	var speed := WALK_SPEED * (0.85 if profile != null and profile.is_adult() else 1.0)
	if absf(global_position.x - _target_x) > 8.0:
		velocity.x = signf(_target_x - global_position.x) * speed
	else:
		velocity.x = 0.0
	move_and_slide()
	_clamp_inside()
	_flip_facing()

func _flip_facing() -> void:
	if _is_door_display or absf(velocity.x) < 1.0:
		return
	var sy := absf(_visual.scale.y)
	_visual.scale.x = -sy if velocity.x < 0.0 else sy

func _attr_val(key: String, default_val: int = 2) -> int:
	if profile == null:
		return default_val
	return int(profile.attrs.get(key, default_val))

func _think_on_floor(delta: float) -> void:
	_idle_left -= delta
	if _idle_left <= 0.0:
		_pick_new_target()
		_idle_left = randf_range(0.5, 1.8)
	var nimble := mini(4, _attr_val("light") + _attr_val("water") - 1)
	if _jump_cd <= 0.0 and randf() < 0.02 * nimble:
		_try_jump()

func _try_jump() -> void:
	if not is_on_floor():
		return
	var courage := _attr_val("earth") + _attr_val("fire") - 1
	courage = clampi(courage, 1, 5)
	velocity.y = JUMP_SPEED * (0.88 + courage * 0.05)
	_jump_cd = randf_range(1.0, 2.5)
	_pick_new_target()

func _pick_new_target() -> void:
	var margin := 40.0 + _base_scale * 12.0
	_target_x = randf_range(
		roam_rect.position.x + margin,
		roam_rect.position.x + roam_rect.size.x - margin,
	)

func _clamp_inside() -> void:
	var p := global_position
	var m := 16.0 + _base_scale * 10.0
	p.x = clampf(p.x, roam_rect.position.x + m, roam_rect.position.x + roam_rect.size.x - m)
	global_position = p

var _click_area: Area2D

func _attach_inspect_area() -> void:
	if _click_area != null and is_instance_valid(_click_area):
		return
	_click_area = Area2D.new()
	_click_area.name = "InspectArea"
	_click_area.input_pickable = true
	_click_area.monitorable = false
	_click_area.monitoring = false
	var shape := CollisionShape2D.new()
	shape.name = "Shape"
	var circle := CircleShape2D.new()
	circle.radius = 32.0
	shape.shape = circle
	_click_area.add_child(shape)
	_click_area.input_event.connect(_on_inspect_input)
	add_child(_click_area)

func _update_click_area_radius() -> void:
	if _click_area == null:
		return
	var shape_node := _click_area.get_node_or_null("Shape") as CollisionShape2D
	if shape_node == null or not (shape_node.shape is CircleShape2D):
		return
	(shape_node.shape as CircleShape2D).radius = 26.0 + _base_scale * 14.0

func _on_inspect_input(_viewport: Node, event: InputEvent, _shape_idx: int) -> void:
	if event is InputEventMouseButton:
		var mb := event as InputEventMouseButton
		if mb.pressed and mb.button_index == MOUSE_BUTTON_LEFT and profile != null:
			inspect_requested.emit(profile, cat_id)
			get_viewport().set_input_as_handled()
