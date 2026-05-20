class_name GameState
extends RefCounted

signal game_event(ev: Dictionary)

var logged_in := false
var user_id: String = ""
var player_name := ""
var frame_id := 1
var last_server_frame := 0
var last_frame_at_ms := 0
var frame_sync_ready := false
var my_pred_pos: Vector2i = Vector2i(-1, -1)
var has_pred_pos := false
var last_move_send_ms := 0
## Grid position when the last move input was sent (server may still be here).
var _pred_anchor_pos: Vector2i = Vector2i(-1, -1)

var player_states: Array = []
var map_objects: Array = []

var in_battle := false
var battle_state: Dictionary = {}
var battle_drag_path: Array = []
var battle_submitting := false
var battle_end_pending := false

## Local home cat attrs (fire/water/.../hp/recovery/defense).
var home_cat: Dictionary = {}
## 家中所有猫 id -> attrs
var home_cats: Dictionary = {}
## 冒险编队（战斗快照 Dictionary 数组，与 party_cats 一致）
var adventure_party: Array = []
var active_battle_cat_index := 0
var party_submitted := false
var party_submitting := false
## 本次冒险出战的幼猫 id（返回家园后变成年猫）
var adventure_party_ids: Array = []
## 已外出冒险（从编队进图到返回家园）
var in_adventure := false

var _frame_stall_warned := false

func get_input_frame_id() -> int:
	return last_server_frame + MsgIds.INPUT_DELAY_FRAMES

func can_send_move_now() -> bool:
	return Time.get_ticks_msec() - last_move_send_ms >= 80

func note_move_sent(_target_frame: int, from_pos: Vector2i) -> void:
	last_move_send_ms = Time.get_ticks_msec()
	_pred_anchor_pos = from_pos

func find_me() -> Dictionary:
	if user_id == "":
		return {}
	for p in player_states:
		if ProtoUtil.same_user_id(p.get("user_id"), user_id):
			return p
	return {}

func get_my_state() -> Dictionary:
	var base := find_me()
	if not has_pred_pos:
		return base
	if base.is_empty():
		return {
			"user_id": user_id,
			"x": my_pred_pos.x,
			"y": my_pred_pos.y,
			"floor": 1,
			"name": "",
			"hp": 0,
			"atk": 0,
			"def": 0,
			"level": 0,
			"exp": 0,
			"has_key": false,
		}
	var out := base.duplicate(true)
	out["x"] = my_pred_pos.x
	out["y"] = my_pred_pos.y
	return out

func _patch_my_grid_pos(pos: Vector2i) -> void:
	for p in player_states:
		if ProtoUtil.same_user_id(p.get("user_id"), user_id):
			p["x"] = pos.x
			p["y"] = pos.y
			return

## Call after a move is sent: keep logic (player_states) in sync so the next step works.
func apply_client_move_pred(from_pos: Vector2i, to_pos: Vector2i) -> void:
	_patch_my_grid_pos(to_pos)
	my_pred_pos = to_pos
	_pred_anchor_pos = from_pos
	has_pred_pos = true

func reset_prediction_from_server() -> void:
	has_pred_pos = false
	if user_id == "":
		return
	var my := find_me()
	if not my.is_empty():
		var p := Vector2i(int(my.get("x", 0)), int(my.get("y", 0)))
		my_pred_pos = p
		_pred_anchor_pos = p

func apply_lobby(msg: Dictionary) -> void:
	player_states = msg.get("players", [])
	map_objects = msg.get("map_objects", [])
	_sync_name_from_players()
	reset_prediction_from_server()
	_try_enable_frame_sync()
	game_event.emit({
		"type": "lobby",
		"players": player_states,
		"map_objects": map_objects,
	})

func apply_frame(msg: Dictionary) -> void:
	frame_sync_ready = true
	var server_frame := int(msg.get("frame_id", 0))
	last_server_frame = server_frame
	last_frame_at_ms = Time.get_ticks_msec()
	_frame_stall_warned = false
	if msg.has("players"):
		player_states = msg.get("players", [])
	if msg.has("map_objects"):
		map_objects = msg.get("map_objects", [])
	_sync_name_from_players()
	var had_pred := has_pred_pos
	var pred_pos := my_pred_pos
	var anchor := _pred_anchor_pos
	if had_pred and not find_me().is_empty():
		var sp := Vector2i(int(find_me().get("x", 0)), int(find_me().get("y", 0)))
		if sp == pred_pos:
			has_pred_pos = false
			my_pred_pos = sp
			_pred_anchor_pos = sp
		elif sp == anchor:
			has_pred_pos = true
			my_pred_pos = pred_pos
		else:
			reset_prediction_from_server()
	else:
		reset_prediction_from_server()
	var prev := find_me()
	frame_id = get_input_frame_id()
	var now := find_me()
	if not prev.is_empty() and not now.is_empty():
		if int(prev.get("x", 0)) != int(now.get("x", 0)) or int(prev.get("y", 0)) != int(now.get("y", 0)):
			game_event.emit({
				"type": "log",
				"level": "OK",
				"text": "移动已同步 (%d,%d) frame=%d" % [int(now.get("x", 0)), int(now.get("y", 0)), server_frame],
			})
	game_event.emit({
		"type": "frame",
		"frame_id": server_frame,
		"players": player_states,
		"map_objects": map_objects,
	})

func leave_battle() -> void:
	in_battle = false
	battle_state = {}
	battle_drag_path.clear()
	battle_submitting = false
	battle_end_pending = false

func _try_enable_frame_sync() -> void:
	if user_id == "":
		return
	if not find_me().is_empty():
		frame_sync_ready = true
		frame_id = get_input_frame_id()

func _sync_name_from_players() -> void:
	var me := find_me()
	if not me.is_empty():
		var n: String = str(me.get("name", "")).strip_edges()
		if n != "":
			player_name = n
