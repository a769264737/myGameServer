extends Control
class_name BattlePanel

const _GA := preload("res://scripts/game/game_attributes.gd")
const _P := preload("res://scripts/ui/pixel_palette.gd")
signal path_submitted(path: Array)
signal panel_closed

const CELL_SIZE := 48
const MAX_PATH_LEN := 30
const PARTY_SLOT_W := 84
const PARTY_SLOT_H := 98
const MONSTER_HOST_SIZE := Vector2(160, 120)
const MONSTER_DRAW_OX := 12.0

var game_state: GameState

@onready var _info: Label = %InfoLabel
@onready var _party_bar: HBoxContainer = %PartyBar
@onready var _board_wrap: Control = %BoardWrap
@onready var _grid: GridContainer = %OrbGrid
@onready var _monster_hp_bar: ProgressBar = %MonsterHpBar
@onready var _monster_hp_label: Label = %MonsterHpLabel
@onready var _monster_host: Control = %MonsterHost
@onready var _monster_name: Label = %MonsterName
@onready var _clear_btn: Button = %ClearBtn
@onready var _submit_btn: Button = %SubmitBtn
@onready var _close_btn: Button = %CloseBtn
@onready var _cat_info: CatInfoPanel = %CatInfoPanel

var _cells: Array[BattleOrbCell] = []
var _path: Array[Vector2i] = []
var _board_w := 6
var _board_h := 5
var _dragging := false
var _floater: BattleOrbCell
var _path_line: Line2D
var _hover_cell: Vector2i = Vector2i(-1, -1)
var _cells_built_size := 0
var _cells_built_w := 0
var _cells_built_h := 0
var _battle_finished := false
var _last_submit_swapped: Array = []
var _turn_deadline_msec := 0
var _party_slots: Array[PanelContainer] = []
var _monster_body: ColorRect

func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	z_index = 200
	_grid.mouse_filter = Control.MOUSE_FILTER_STOP
	_grid.gui_input.connect(_on_grid_gui_input)
	_collect_cells()
	_ensure_floater()
	_ensure_path_line()
	_build_monster_visual()
	set_process(true)
	_clear_btn.pressed.connect(_on_clear_pressed)
	_submit_btn.pressed.connect(_on_submit_pressed)
	_close_btn.pressed.connect(_on_close_pressed)
	_build_party_slots()
	_monster_name.add_theme_color_override("font_color", _P.KENNEY_TEXT)
	_info.add_theme_color_override("font_color", _P.KENNEY_TEXT)
	if _cat_info:
		_cat_info.visible = false

func _build_monster_visual() -> void:
	for c in _monster_host.get_children():
		c.queue_free()
	_monster_host.custom_minimum_size = MONSTER_HOST_SIZE
	var ox := MONSTER_DRAW_OX
	var body := ColorRect.new()
	body.color = _P.MONSTER
	body.size = Vector2(96, 72)
	body.position = Vector2(32 + ox, 28)
	body.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_monster_host.add_child(body)
	_monster_body = body
	_add_monster_px(Vector2(24 + ox, 52), Vector2(24, 16), _P.MONSTER.darkened(0.15))
	_add_monster_px(Vector2(112 + ox, 52), Vector2(24, 16), _P.MONSTER.darkened(0.15))
	_add_monster_px(Vector2(40 + ox, 12), Vector2(80, 20), _P.MONSTER.lightened(0.06))
	var eye_l := ColorRect.new()
	eye_l.color = _P.MONSTER_EYE
	eye_l.size = Vector2(12, 12)
	eye_l.position = Vector2(52 + ox, 48)
	eye_l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_monster_host.add_child(eye_l)
	var eye_r := ColorRect.new()
	eye_r.color = _P.MONSTER_EYE
	eye_r.size = Vector2(12, 12)
	eye_r.position = Vector2(92 + ox, 48)
	eye_r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_monster_host.add_child(eye_r)

func _add_monster_px(pos: Vector2, size: Vector2, col: Color) -> void:
	var r := ColorRect.new()
	r.color = col
	r.position = pos
	r.size = size
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_monster_host.add_child(r)

func _build_party_slots() -> void:
	for c in _party_bar.get_children():
		c.queue_free()
	_party_slots.clear()
	for i in range(HomeSave.MAX_PARTY_SIZE):
		var slot := _make_cat_slot(i)
		_party_bar.add_child(slot)
		_party_slots.append(slot)

func _make_cat_slot(index: int) -> PanelContainer:
	var root := PanelContainer.new()
	root.custom_minimum_size = Vector2(PARTY_SLOT_W, PARTY_SLOT_H)
	var inner := VBoxContainer.new()
	inner.alignment = BoxContainer.ALIGNMENT_CENTER
	inner.add_theme_constant_override("separation", 4)
	var cat_host := Control.new()
	cat_host.name = "CatHost"
	cat_host.custom_minimum_size = Vector2(64, 52)
	cat_host.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var spr := PixelCatSprite.new()
	spr.name = "CatSprite"
	spr.position = Vector2(34, 46)
	spr.scale = Vector2(0.48, 0.48)
	cat_host.add_child(spr)
	var hp_bar := ProgressBar.new()
	hp_bar.name = "HpBar"
	hp_bar.custom_minimum_size = Vector2(72, 18)
	hp_bar.max_value = 100.0
	hp_bar.show_percentage = false
	var hp_lbl := Label.new()
	hp_lbl.name = "HpLabel"
	hp_lbl.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	hp_lbl.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	hp_lbl.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	hp_lbl.add_theme_font_size_override("font_size", 10)
	hp_lbl.mouse_filter = Control.MOUSE_FILTER_IGNORE
	hp_lbl.text = "0/0"
	hp_bar.add_child(hp_lbl)
	inner.add_child(cat_host)
	inner.add_child(hp_bar)
	root.add_child(inner)
	var hit := Button.new()
	hit.name = "HitBtn"
	hit.flat = true
	hit.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	hit.mouse_filter = Control.MOUSE_FILTER_STOP
	var idx := index
	hit.pressed.connect(func(): _show_cat_detail(idx))
	root.add_child(hit)
	root.set_meta("cat_sprite", spr)
	root.set_meta("hp_bar", hp_bar)
	root.set_meta("hp_label", hp_lbl)
	root.set_meta("frame", root)
	root.set_meta("hit_btn", hit)
	root.set_meta("slot_index", index)
	return root

func _ensure_floater() -> void:
	if _floater != null and is_instance_valid(_floater):
		return
	_floater = BattleOrbCell.new()
	_floater.name = "DragFloater"
	_floater.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_floater.visible = false
	_floater.z_index = 50
	_floater.custom_minimum_size = Vector2(CELL_SIZE, CELL_SIZE)
	_floater.size = Vector2(CELL_SIZE, CELL_SIZE)
	_floater.pivot_offset = _floater.size * 0.5
	_board_wrap.add_child(_floater)
	_board_wrap.move_child(_floater, _board_wrap.get_child_count() - 1)

func _ensure_path_line() -> void:
	if _path_line != null and is_instance_valid(_path_line):
		return
	_path_line = Line2D.new()
	_path_line.width = 5.0
	_path_line.default_color = _P.ACCENT
	_path_line.joint_mode = Line2D.LINE_JOINT_SHARP
	_path_line.z_index = 25
	_board_wrap.add_child(_path_line)
	_board_wrap.move_child(_path_line, _board_wrap.get_child_count() - 1)

func _collect_cells() -> void:
	_cells.clear()
	for child in _grid.get_children():
		if child is BattleOrbCell:
			_cells.append(child as BattleOrbCell)

func refresh() -> void:
	if game_state == null or not game_state.in_battle:
		visible = false
		_reset_drag()
		return
	visible = true
	if _cat_info:
		_cat_info.hide_panel()
	_battle_finished = false
	_submit_btn.disabled = false
	_grid.mouse_filter = Control.MOUSE_FILTER_STOP
	var b: Dictionary = game_state.battle_state
	var mhp := int(b.get("monster_hp", 0))
	if not b.has("monster_hp_max"):
		b["monster_hp_max"] = mhp
	_sync_layout()
	_ensure_board_cells()
	_reset_drag()
	_render_board(b.get("board_orbs", []))
	_refresh_monster_display(b)
	_refresh_party_bar()
	_update_info(b)

func _refresh_monster_display(b: Dictionary) -> void:
	var name_str := str(b.get("monster_name", "Monster"))
	var hp := int(b.get("monster_hp", 0))
	var hp_max := maxi(1, int(b.get("monster_hp_max", hp)))
	_monster_name.text = name_str
	_monster_hp_bar.max_value = float(hp_max)
	_monster_hp_bar.value = float(clampi(hp, 0, hp_max))
	_monster_hp_label.text = "%d / %d" % [hp, hp_max]
	if _monster_body:
		var ratio := float(hp) / float(hp_max)
		_monster_body.modulate = Color(1.0, 0.35 + ratio * 0.65, 0.35 + ratio * 0.65)

func _show_cat_detail(index: int) -> void:
	if game_state == null or _cat_info == null:
		return
	var party: Array = game_state.battle_state.get("party_cats", [])
	if index < 0 or index >= party.size():
		return
	var c: Dictionary = party[index]
	var prof := _profile_from_party_entry(c)
	if prof == null:
		return
	var hp := int(c.get("hp", 0))
	var hp_max := maxi(1, int(c.get("hp_max", hp)))
	var extra := "战斗序号: #%d\n当前生命: %d / %d" % [index + 1, hp, hp_max]
	if index == int(game_state.battle_state.get("active_cat_index", 0)):
		extra += "\n（当前出战猫）"
	_cat_info.show_cat(prof, str(c.get("cat_id", "")), extra)

func _profile_from_party_entry(c: Dictionary) -> CatProfile:
	var cid := str(c.get("cat_id", ""))
	var attrs: Dictionary = game_state.home_cats.get(cid, {}) if game_state else {}
	if attrs.is_empty():
		attrs = c.duplicate()
	else:
		attrs = attrs.duplicate()
	if not attrs.has("stage") and c.has("stage"):
		attrs["stage"] = c.get("stage")
	if attrs.is_empty():
		return null
	return CatProfile.from_dict(attrs)

func _refresh_party_bar() -> void:
	if game_state == null:
		return
	var party: Array = game_state.battle_state.get("party_cats", [])
	var active := int(game_state.battle_state.get("active_cat_index", game_state.active_battle_cat_index))
	for i in range(_party_slots.size()):
		var slot: PanelContainer = _party_slots[i]
		if i >= party.size():
			slot.visible = false
			continue
		slot.visible = true
		var c: Dictionary = party[i]
		var hp := int(c.get("hp", 0))
		var hp_max := maxi(1, int(c.get("hp_max", hp)))
		var dead := hp <= 0
		var spr: PixelCatSprite = slot.get_meta("cat_sprite")
		var hp_bar: ProgressBar = slot.get_meta("hp_bar")
		var hp_lbl: Label = slot.get_meta("hp_label")
		var frame: PanelContainer = slot.get_meta("frame")
		var hit: Button = slot.get_meta("hit_btn")
		var prof := _profile_from_party_entry(c)
		var display := prof.display_name() if prof else ("#%d" % (i + 1))
		hp_bar.max_value = float(hp_max)
		hp_bar.value = float(clampi(hp, 0, hp_max))
		hp_lbl.text = "%d/%d" % [hp, hp_max]
		slot.tooltip_text = "%s  点击查看属性" % display
		if spr and prof:
			spr.set_body_color(_GA.cat_tint_color(prof.attrs))
			var sc := 0.48 * prof.visual_scale()
			spr.scale = Vector2(sc, sc)
		if dead:
			if spr:
				spr.modulate = Color(0.35, 0.35, 0.35)
			hp_bar.modulate = Color(0.5, 0.5, 0.5)
			hp_lbl.modulate = Color(0.55, 0.55, 0.55)
		else:
			if spr:
				spr.modulate = Color.WHITE
			hp_bar.modulate = Color.WHITE
			hp_lbl.modulate = Color.WHITE
		var is_active := (i == active and not dead)
		if frame:
			frame.modulate = Color(1.15, 1.1, 0.75) if is_active else Color.WHITE
		hit.disabled = dead

func _active_cat_alive() -> bool:
	if game_state == null:
		return false
	var party: Array = game_state.battle_state.get("party_cats", [])
	var idx := int(game_state.active_battle_cat_index)
	if idx < 0 or idx >= party.size():
		return party.is_empty()
	return int(party[idx].get("hp", 0)) > 0

func on_battle_resolve(msg: Dictionary) -> void:
	if game_state == null or not game_state.in_battle:
		return
	game_state.battle_submitting = false
	_reset_drag()
	var b: Dictionary = game_state.battle_state
	_sync_layout()
	_ensure_board_cells()
	var orbs := _board_orbs_from_resolve(msg, b)
	if not ProtoUtil.proto_bool(msg.get("ok", false)):
		_render_board(orbs)
		_refresh_monster_display(b)
		_refresh_party_bar()
		_update_info(b)
		return
	_render_board(orbs)
	_last_submit_swapped.clear()
	_refresh_monster_display(game_state.battle_state)
	_refresh_party_bar()
	_update_info(game_state.battle_state)

func on_battle_end(msg: Dictionary) -> void:
	_battle_finished = true
	game_state.battle_submitting = false
	_reset_drag()
	_submit_btn.disabled = true
	_grid.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if ProtoUtil.proto_bool(msg.get("victory", false)):
		_info.text = "胜利！点击「关闭」返回"
	else:
		_info.text = "战败！点击「关闭」返回"

func on_battle_submit_failed() -> void:
	game_state.battle_submitting = false
	_reset_drag()
	if game_state and game_state.in_battle:
		_render_board(game_state.battle_state.get("board_orbs", []))

func reset_drag_visuals() -> void:
	_reset_drag()

func _reset_drag() -> void:
	_dragging = false
	_hover_cell = Vector2i(-1, -1)
	_path.clear()
	_clear_turn_timer()
	if _floater:
		_floater.visible = false
	if _path_line:
		_path_line.points = PackedVector2Array()

func _agility_turn_ms() -> int:
	if game_state == null:
		return 3000
	var b: Dictionary = game_state.battle_state
	return int(b.get("move_time_limit_ms", _GA.agility_turn_ms(game_state.home_cat)))

func _turn_limit_sec() -> int:
	return maxi(1, int(game_state.battle_state.get("agility", 1)) if game_state else 1)

func _turn_time_left_sec() -> float:
	if _turn_deadline_msec <= 0:
		return float(_agility_turn_ms()) / 1000.0
	return maxf(0.0, float(_turn_deadline_msec - Time.get_ticks_msec()) / 1000.0)

func _start_turn_timer() -> void:
	if _turn_deadline_msec > 0:
		return
	_turn_deadline_msec = Time.get_ticks_msec() + _agility_turn_ms()
	if game_state != null:
		game_state.battle_state["deadline_ms"] = _turn_deadline_msec

func _clear_turn_timer() -> void:
	_turn_deadline_msec = 0
	if game_state != null and game_state.battle_state is Dictionary:
		game_state.battle_state["deadline_ms"] = 0

func _sync_layout() -> void:
	var b: Dictionary = game_state.battle_state
	_board_w = maxi(1, int(b.get("board_width", 6)))
	_board_h = maxi(1, int(b.get("board_height", 5)))
	_grid.columns = _board_w
	var sh := CELL_SIZE + _grid.get_theme_constant("h_separation")
	var sv := CELL_SIZE + _grid.get_theme_constant("v_separation")
	var board_px := Vector2(
		_board_w * sh - _grid.get_theme_constant("h_separation"),
		_board_h * sv - _grid.get_theme_constant("v_separation"),
	)
	_board_wrap.custom_minimum_size = board_px
	_grid.custom_minimum_size = board_px
	_grid.size = board_px
	_grid.position = Vector2.ZERO

func _update_info(b: Dictionary) -> void:
	if _battle_finished:
		return
	var agi_sec := _total_agility_sec(b)
	var left_sec := _turn_time_left_sec()
	_info.text = "敏捷合计 %ds  剩余 %.1fs" % [agi_sec, left_sec]

func _total_agility_sec(b: Dictionary) -> int:
	var party: Array = b.get("party_cats", [])
	if not party.is_empty():
		return _GA.party_alive_agility_sec(party)
	return maxi(1, int(b.get("agility", 1)))

func _ensure_board_cells() -> void:
	var need := _board_w * _board_h
	if _cells_built_size == need and _cells_built_w == _board_w:
		return
	for child in _grid.get_children():
		child.queue_free()
	_cells.clear()
	for y in range(_board_h):
		for x in range(_board_w):
			var cell := BattleOrbCell.new()
			cell.custom_minimum_size = Vector2(CELL_SIZE, CELL_SIZE)
			cell.mouse_filter = Control.MOUSE_FILTER_IGNORE
			_grid.add_child(cell)
			_cells.append(cell)
	_cells_built_size = need
	_cells_built_w = _board_w
	_cells_built_h = _board_h

func _orb_color(orb_id: int) -> Color:
	return _GA.orb_color(_GA.map_legacy_orb_id(orb_id))

func _preview_orbs(hide_tail: bool) -> Array:
	var base: Array = game_state.battle_state.get("board_orbs", []).duplicate()
	return _swapped_orbs(base, _path, hide_tail)

func _swapped_orbs(base: Array, path: Array, hide_tail: bool) -> Array:
	var out: Array = base.duplicate()
	if path.size() < 2:
		pass
	else:
		for i in range(1, path.size()):
			var a: Vector2i = path[i - 1]
			var c: Vector2i = path[i]
			var ia := a.x + a.y * _board_w
			var ib := c.x + c.y * _board_w
			if ia >= 0 and ib >= 0 and ia < out.size() and ib < out.size():
				var t = out[ia]
				out[ia] = out[ib]
				out[ib] = t
	if hide_tail and not path.is_empty():
		var tail: Vector2i = path[path.size() - 1]
		var ti := tail.x + tail.y * _board_w
		if ti >= 0 and ti < out.size():
			out[ti] = 0
	return out

func _render_board(orbs: Array) -> void:
	for i in range(_cells.size()):
		var cell: BattleOrbCell = _cells[i]
		cell.scale = Vector2.ONE
		cell.modulate = Color.WHITE
		var v: int = int(orbs[i]) if i < orbs.size() else 0
		var mapped: int = _GA.map_legacy_orb_id(v)
		var col: Color = _orb_color(v)
		for p in _path:
			if p.x + p.y * _board_w == i:
				col = col.lightened(0.25)
				cell.scale = Vector2(1.08, 1.08)
		cell.set_orb_color(col)
		cell.tooltip_text = _GA.orb_name(mapped) if mapped > 0 else ""

func _render_drag() -> void:
	_render_board(_preview_orbs(_dragging and not _path.is_empty()))
	_update_path_line()

func _update_path_line() -> void:
	if _path.size() < 2:
		_path_line.points = PackedVector2Array()
		return
	var pts := PackedVector2Array()
	var o := _grid.position
	var sh := CELL_SIZE + _grid.get_theme_constant("h_separation")
	var sv := CELL_SIZE + _grid.get_theme_constant("v_separation")
	for p in _path:
		pts.append(o + Vector2(p.x * sh + CELL_SIZE * 0.5, p.y * sv + CELL_SIZE * 0.5))
	_path_line.points = pts

func _process(_delta: float) -> void:
	if not visible or game_state == null or not game_state.in_battle:
		return
	if _dragging and not _battle_finished and not game_state.battle_submitting:
		_update_floater_follow_mouse()
	if _battle_finished or game_state.battle_submitting:
		return
	if _turn_deadline_msec > 0 and Time.get_ticks_msec() >= _turn_deadline_msec:
		_on_turn_timeout()
	elif _turn_deadline_msec > 0:
		_update_info(game_state.battle_state)

func _on_turn_timeout() -> void:
	if game_state.battle_submitting or _battle_finished:
		return
	_clear_turn_timer()
	_dragging = false
	if _floater:
		_floater.visible = false
	if not _path.is_empty():
		_submit_now()
	else:
		_update_info(game_state.battle_state)

func _board_orbs_from_resolve(msg: Dictionary, b: Dictionary) -> Array:
	var raw = msg.get("board_orbs", msg.get("boardOrbs", []))
	if raw is Array and not raw.is_empty():
		var out: Array = []
		for v in raw:
			out.append(int(v))
		var need := _board_w * _board_h
		if out.size() >= need:
			return out.slice(0, need)
		return out
	return b.get("board_orbs", [])

func _update_floater_follow_mouse() -> void:
	if not _dragging or _path.is_empty() or _floater == null:
		return
	var preview: Array = _preview_orbs(false)
	var start: Vector2i = _path[0]
	var si := start.x + start.y * _board_w
	var orb_id := int(preview[si]) if si >= 0 and si < preview.size() else 1
	if orb_id <= 0:
		orb_id = 1
	_floater.set_orb_color(_orb_color(orb_id))
	_floater.scale = Vector2(1.12, 1.12)
	_floater.visible = true
	var local_mouse: Vector2 = _board_wrap.get_global_transform_with_canvas().affine_inverse() * get_global_mouse_position()
	_floater.position = local_mouse - _floater.size * 0.5
	_floater.move_to_front()

func _cell_at(local_pos: Vector2) -> Vector2i:
	var sh := CELL_SIZE + _grid.get_theme_constant("h_separation")
	var sv := CELL_SIZE + _grid.get_theme_constant("v_separation")
	if sh <= 0 or sv <= 0:
		return Vector2i(-1, -1)
	var x := int(local_pos.x / sh)
	var y := int(local_pos.y / sv)
	if x < 0 or x >= _board_w or y < 0 or y >= _board_h:
		return Vector2i(-1, -1)
	if local_pos.x - x * sh >= CELL_SIZE or local_pos.y - y * sv >= CELL_SIZE:
		return Vector2i(-1, -1)
	return Vector2i(x, y)

func _extend_path(cell: Vector2i) -> void:
	if _path.is_empty():
		_path.append(cell)
		return
	var last: Vector2i = _path[_path.size() - 1]
	if cell == last:
		return
	if absi(cell.x - last.x) + absi(cell.y - last.y) != 1:
		return
	if _path.size() >= MAX_PATH_LEN:
		return
	_path.append(cell)

func _on_grid_gui_input(ev: InputEvent) -> void:
	if game_state == null or not game_state.in_battle or _battle_finished:
		return
	if game_state.battle_submitting:
		return
	if not _active_cat_alive():
		return
	if ev is InputEventMouseButton:
		var mb := ev as InputEventMouseButton
		if mb.button_index != MOUSE_BUTTON_LEFT:
			return
		if mb.pressed:
			var cell := _cell_at(mb.position)
			if cell.x < 0:
				return
			_start_turn_timer()
			_dragging = true
			_hover_cell = cell
			_path = [cell]
			_render_drag()
			_update_floater_follow_mouse()
		else:
			_end_drag()
	elif ev is InputEventMouseMotion and _dragging:
		var mm := ev as InputEventMouseMotion
		if not (mm.button_mask & MOUSE_BUTTON_MASK_LEFT):
			_end_drag()
			return
		_update_floater_follow_mouse()
		var cell := _cell_at(mm.position)
		if cell.x < 0:
			return
		if cell == _hover_cell:
			return
		_hover_cell = cell
		_extend_path(cell)
		_render_drag()

func _end_drag() -> void:
	if not _dragging:
		return
	_dragging = false
	if _floater:
		_floater.visible = false
	if _path.is_empty():
		_render_board(game_state.battle_state.get("board_orbs", []))
		return
	_submit_now()

func _submit_now() -> void:
	if game_state == null or _path.is_empty() or game_state.battle_submitting:
		return
	if not _active_cat_alive():
		return
	var path_copy: Array = []
	for p in _path:
		path_copy.append({"x": p.x, "y": p.y})
	_last_submit_swapped = _swapped_orbs(
		game_state.battle_state.get("board_orbs", []),
		_path,
		false,
	)
	_path.clear()
	_hover_cell = Vector2i(-1, -1)
	_path_line.points = PackedVector2Array()
	_render_board(_last_submit_swapped)
	path_submitted.emit(path_copy)

func _on_clear_pressed() -> void:
	if game_state == null or not game_state.in_battle:
		return
	game_state.battle_submitting = false
	_reset_drag()
	_render_board(game_state.battle_state.get("board_orbs", []))

func _on_submit_pressed() -> void:
	if _battle_finished:
		return
	if _path.is_empty():
		_submit_now()
	elif not game_state.battle_submitting:
		_submit_now()

func _on_close_pressed() -> void:
	game_state.battle_submitting = false
	_reset_drag()
	if _cat_info:
		_cat_info.hide_panel()
	visible = false
	panel_closed.emit()
