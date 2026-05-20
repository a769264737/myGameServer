extends Control
class_name HousePanel

const _P := preload("res://scripts/ui/pixel_palette.gd")
const _THEME := preload("res://scripts/ui/pixel_theme_builder.gd")

signal reset_pressed
signal map_pressed
signal next_day_pressed

const FLOOR_Y := 520.0
const HOUSE_W := 1180.0
const HOUSE_H := 420.0
const HOUSE_X := 50.0
const HOUSE_TOP := 100.0
const DOOR_CAT_POS := Vector2(408.0, FLOOR_Y - 20.0)
const DOOR_CLICK_RECT := Rect2(348.0, FLOOR_Y - 72.0, 120.0, 96.0)
const ROAM_RECT := Rect2(380.0, FLOOR_Y - 8.0, 860.0, 16.0)

@onready var _world: Node2D = %World
@onready var _platforms: Node2D = %Platforms
@onready var _cat_slot: Node2D = %CatSlot
@onready var _door_cat_slot: Node2D = %DoorCatSlot
@onready var _house_title: Label = %HouseTitleLabel
@onready var _player_label: Label = %PlayerLabel
@onready var _day_label: Label = %DayLabel
@onready var _cat_label: Label = %CatInfoLabel
@onready var _home_hint: Label = %HomeHintLabel
@onready var _log_list: ItemList = %LogList
@onready var _welcome: Control = %WelcomePanel
@onready var _welcome_text: Label = %WelcomeText
@onready var _door_panel: DoorKittenPanel = %DoorKittenPanel
@onready var _cat_info_panel: CatInfoPanel = %CatInfoPanel
@onready var _door_click_btn: Button = %DoorClickBtn

var game_state: GameState
var _roaming_cats: Array[HouseCat] = []
var _door_cat: HouseCat
var _user_id := ""
var _house_cat_scene: PackedScene

func _ready() -> void:
	_house_cat_scene = load("res://scenes/home/house_cat.tscn") as PackedScene
	_build_house_visuals()
	_build_platforms()
	_bring_cat_layer_front()
	_welcome.visible = false
	_cat_info_panel.visible = false
	_door_panel.adopt_pressed.connect(_on_door_adopt)
	_door_panel.discard_pressed.connect(_on_door_discard)
	_home_hint.text = "点击屋内猫咪查看属性（幼猫较小 / 成年猫较大）"
	if _house_title:
		_house_title.visible = false

func _bring_cat_layer_front() -> void:
	_cat_slot.z_index = 40
	_door_cat_slot.z_index = 38
	if _world.get_child_count() > 0:
		_world.move_child(_cat_slot, _world.get_child_count() - 1)

func bind_state(state: GameState) -> void:
	game_state = state

func set_player_text(text: String) -> void:
	_player_label.text = text

func append_log(level: String, text: String) -> void:
	var line := "[%s] %s" % [level, text]
	_log_list.add_item(line)
	_log_list.select(_log_list.item_count - 1)

func enter_home(user_id: String) -> void:
	_user_id = user_id
	HomeSave.ensure_all_cat_names(user_id)
	_cat_info_panel.hide_panel()
	_clear_roaming_cats()
	_refresh_day_label()
	var ids := HomeSave.list_cat_ids(user_id)
	var is_new := false
	if ids.is_empty():
		var profile := CatProfile.roll_kitten()
		HomeSave.add_kitten(user_id, profile)
		is_new = true
		_show_welcome(profile)
		_append_log("OK", "欢迎来到大房子！获得第一只幼猫")
	else:
		var kittens := HomeSave.list_kitten_ids(user_id)
		var adults := HomeSave.list_adult_ids(user_id)
		_append_log("OK", "第 %d 天 | 幼猫 %d 只 成年 %d 只" % [
			HomeSave.get_day(user_id), kittens.size(), adults.size(),
		])
	if game_state != null:
		_sync_home_cats_to_state()
	_spawn_all_roaming_cats()
	_update_home_cat_summary()
	_refresh_door_kitten()

func refresh_home() -> void:
	if _user_id != "":
		enter_home(_user_id)

func _sync_home_cats_to_state() -> void:
	game_state.home_cats.clear()
	for cid in HomeSave.list_cat_ids(_user_id):
		var p = HomeSave.load_cat(_user_id, str(cid))
		if p is CatProfile:
			game_state.home_cats[str(cid)] = (p as CatProfile).to_dict()

func _update_home_cat_summary() -> void:
	var kittens := HomeSave.list_kitten_ids(_user_id).size()
	var adults := HomeSave.list_adult_ids(_user_id).size()
	_cat_label.text = "家中猫咪 %d 只（幼猫 %d / 成年 %d）" % [kittens + adults, kittens, adults]

func _refresh_day_label() -> void:
	if _user_id == "":
		_day_label.text = "第 1 天"
	else:
		_day_label.text = "第 %d 天" % HomeSave.get_day(_user_id)

func _clear_roaming_cats() -> void:
	for c in _roaming_cats:
		if c != null and is_instance_valid(c):
			c.queue_free()
	_roaming_cats.clear()

func _spawn_all_roaming_cats() -> void:
	_clear_roaming_cats()
	if _house_cat_scene == null or _user_id == "":
		return
	var ids := HomeSave.list_cat_ids(_user_id)
	if ids.is_empty():
		return
	var n := ids.size()
	for i in range(n):
		var cid := str(ids[i])
		var loaded = HomeSave.load_cat(_user_id, cid)
		if not loaded is CatProfile:
			continue
		var cat := _house_cat_scene.instantiate() as HouseCat
		if cat == null:
			continue
		_cat_slot.add_child(cat)
		var t := float(i + 1) / float(n + 1)
		var start_x := ROAM_RECT.position.x + ROAM_RECT.size.x * t
		cat.setup_roaming(loaded as CatProfile, cid, ROAM_RECT, start_x)
		cat.inspect_requested.connect(_on_cat_inspect)
		_roaming_cats.append(cat)

func _on_cat_inspect(profile: CatProfile, cat_id: String) -> void:
	if profile == null:
		return
	if cat_id == "":
		_open_door_kitten_panel()
		return
	_cat_info_panel.show_cat(profile, cat_id)
	_append_log("INFO", "查看 %s：%s" % [cat_id, profile.stage_display_name()])

func _clear_door_kitten_visual() -> void:
	if _door_cat != null and is_instance_valid(_door_cat):
		_door_cat.queue_free()
	_door_cat = null
	_door_click_btn.visible = false

func _refresh_door_kitten() -> void:
	_clear_door_kitten_visual()
	var p = HomeSave.get_door_kitten(_user_id)
	if p == null or not (p is CatProfile):
		return
	if _house_cat_scene == null:
		return
	var cat := _house_cat_scene.instantiate() as HouseCat
	if cat == null:
		return
	_door_cat = cat
	_door_cat_slot.add_child(_door_cat)
	_door_cat.setup_door_display(p as CatProfile, DOOR_CAT_POS)
	_door_cat.inspect_requested.connect(_on_cat_inspect)
	_door_click_btn.position = DOOR_CLICK_RECT.position
	_door_click_btn.size = DOOR_CLICK_RECT.size
	_door_click_btn.visible = true
	_door_click_btn.disabled = false
	_door_click_btn.z_index = 50
	move_child(_door_click_btn, get_child_count() - 1)

func _on_door_click_btn_pressed() -> void:
	_open_door_kitten_panel()

func _open_door_kitten_panel() -> void:
	var p = HomeSave.get_door_kitten(_user_id)
	if p is CatProfile:
		_cat_info_panel.hide_panel()
		_door_panel.show_kitten(p as CatProfile)

func _on_door_adopt() -> void:
	var cid := HomeSave.adopt_door_kitten(_user_id)
	if cid == "":
		_append_log("WARN", "门口没有幼猫可领养")
		return
	_door_panel.hide_panel()
	_refresh_door_kitten()
	_sync_home_cats_to_state()
	_spawn_all_roaming_cats()
	_update_home_cat_summary()
	var p = HomeSave.load_cat(_user_id, cid)
	var nm := (p as CatProfile).display_name() if p is CatProfile else cid
	_append_log("OK", "领养了 %s" % nm)

func _on_door_discard() -> void:
	HomeSave.clear_door_kitten(_user_id)
	_refresh_door_kitten()
	_append_log("INFO", "已丢弃门口幼猫")

func _on_next_day_pressed() -> void:
	if _user_id == "":
		return
	var result := HomeSave.advance_day(_user_id)
	_refresh_day_label()
	_refresh_door_kitten()
	_sync_home_cats_to_state()
	_spawn_all_roaming_cats()
	_update_home_cat_summary()
	var bred := int(result.get("bred_count", 0))
	_append_log("OK", "进入第 %d 天，门口出现幼猫" % int(result.get("day", 1)))
	if bred > 0:
		_append_log("OK", "成年猫繁育了 %d 只新幼猫" % bred)
	next_day_pressed.emit()

func _show_welcome(profile: CatProfile) -> void:
	_welcome_text.text = (
		"你获得了一只幼猫「%s」！\n\n" % profile.display_name()
		+ profile.detail_text()
	)
	_world.visible = false
	_door_click_btn.visible = false
	_welcome.visible = true
	_welcome.move_to_front()

func _dismiss_welcome() -> void:
	_welcome.visible = false
	_world.visible = true
	_refresh_door_kitten()

func _append_log(level: String, text: String) -> void:
	append_log(level, text)

func _add_rect_poly(pos: Vector2, size: Vector2, color: Color, z: int) -> Polygon2D:
	var poly := Polygon2D.new()
	poly.color = color
	poly.z_index = z
	poly.polygon = PackedVector2Array([
		pos,
		pos + Vector2(size.x, 0.0),
		pos + size,
		pos + Vector2(0.0, size.y),
	])
	_world.add_child(poly)
	return poly

func _build_house_visuals() -> void:
	var sky := _add_rect_poly(Vector2.ZERO, Vector2(1280, 720), _P.SKY, -20)
	_world.move_child(sky, 0)
	_add_rect_poly(Vector2(0, 0), Vector2(1280, 80), _P.SKY_DEEP, -19)

	_add_rect_poly(Vector2(0, FLOOR_Y + 24), Vector2(1280, 200), _P.GRASS, -15)
	_add_rect_poly(Vector2(0, FLOOR_Y + 24), Vector2(1280, 8), _P.GRASS_DARK, -14)
	_add_rect_poly(Vector2(HOUSE_X, HOUSE_TOP), Vector2(HOUSE_W, HOUSE_H), _P.WOOD, -5)
	_build_pixel_roof()

	_add_rect_poly(
		Vector2(HOUSE_X + 24, HOUSE_TOP + 70),
		Vector2(HOUSE_W - 48, HOUSE_H - 90),
		_P.WALL_INNER,
		-3,
	)

	_add_rect_poly(Vector2(362, FLOOR_Y - 6), Vector2(100, 10), _P.PLATFORM, 4)
	_add_rect_poly(Vector2(382, FLOOR_Y - 88), Vector2(60, 92), _P.DOOR, 3)
	_add_rect_poly(Vector2(386, FLOOR_Y - 84), Vector2(52, 84), _P.WOOD_DARK, 4)

	_add_room_divider(Vector2(HOUSE_X + 420, HOUSE_TOP + 90), Vector2(HOUSE_X + 424, HOUSE_TOP + HOUSE_H - 30))
	_add_room_divider(Vector2(HOUSE_X + 780, HOUSE_TOP + 120), Vector2(HOUSE_X + 784, HOUSE_TOP + HOUSE_H - 30))

func _build_pixel_roof() -> void:
	var x0 := HOUSE_X - 8
	var w := HOUSE_W + 16
	var steps := 9
	var step_h := 8
	for i in range(steps):
		var inset := i * 48
		var rw := w - inset * 2
		if rw <= 0:
			break
		# 从下往上叠：底层最宽贴在墙顶，顶层最窄为屋脊
		var y := HOUSE_TOP - (i + 1) * step_h
		_add_rect_poly(
			Vector2(x0 + inset, y),
			Vector2(rw, step_h),
			_P.ROOF if i % 2 == 0 else _P.ROOF.lightened(0.08),
			-4,
		)

func _add_room_divider(from: Vector2, to: Vector2) -> void:
	var line := Line2D.new()
	line.z_index = -2
	line.points = PackedVector2Array([from, to])
	line.width = 2.0
	line.default_color = _P.BORDER
	line.joint_mode = Line2D.LINE_JOINT_SHARP
	line.begin_cap_mode = Line2D.LINE_CAP_BOX
	line.end_cap_mode = Line2D.LINE_CAP_BOX
	_world.add_child(line)

func _build_platforms() -> void:
	_add_platform(ROAM_RECT.position, Vector2(ROAM_RECT.size.x, 28))
	_add_platform(Vector2(358, FLOOR_Y - 4), Vector2(108, 22))
	_add_platform(Vector2(220, 468), Vector2(200, 18))
	_add_platform(Vector2(520, 340), Vector2(240, 18))
	_add_platform(Vector2(860, 390), Vector2(220, 18))
	_add_platform(Vector2(980, 300), Vector2(140, 16))

func _add_platform(top_left: Vector2, size: Vector2) -> void:
	var body := StaticBody2D.new()
	body.position = top_left + size * 0.5
	var shape := CollisionShape2D.new()
	var rect := RectangleShape2D.new()
	rect.size = size
	shape.shape = rect
	body.add_child(shape)
	_platforms.add_child(body)
	_add_rect_poly(top_left, size, _P.PLATFORM, 5)
	_add_rect_poly(top_left, Vector2(size.x, 2), _P.PLATFORM_EDGE, 6)
	_bring_cat_layer_front()

func _on_welcome_ok_pressed() -> void:
	_dismiss_welcome()

func _on_reset_pressed() -> void:
	reset_pressed.emit()

func _on_map_pressed() -> void:
	map_pressed.emit()
