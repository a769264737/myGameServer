extends Control

@onready var _login: LoginPanel = $LoginPanel
@onready var _house: Control = $HouseUi
@onready var _hall: HallPanel = $HallUi
@onready var _battle: BattlePanel = $BattlePanel
@onready var _party: PartyPanel = $PartyPanel

var _config := GameConfig.new()
var _state := GameState.new()
var _client: GameClient
var _in_map_mode := false

func _ready() -> void:
	_config.load_from_disk()
	if not _config.use_tcp:
		push_warning("WebSocket 模式需 ws_gateway:5001 与 mmo_server:5000 同时运行，易出现假断线")
	_client = GameClient.new(_config, _state)
	_login.apply_config(_config)
	_house.bind_state(_state)
	_hall.bind_state(_state)
	_party.bind_state(_state)
	_battle.game_state = _state
	_state.game_event.connect(_on_game_event)
	_login.connect_pressed.connect(_on_connect_pressed)
	_login.login_pressed.connect(_on_login_pressed)
	_house.reset_pressed.connect(_on_reset_pressed)
	_house.map_pressed.connect(_on_map_pressed)
	_house.next_day_pressed.connect(_on_next_day_pressed)
	_party.party_confirmed.connect(_on_party_confirmed)
	_hall.move_pressed.connect(_on_move_pressed)
	_hall.reset_pressed.connect(_on_reset_pressed)
	_hall.home_pressed.connect(_on_home_pressed)
	_battle.path_submitted.connect(_on_battle_path_submitted)
	_battle.panel_closed.connect(_on_battle_panel_closed)
	_show_login()
	_house.append_log("INFO", "Godot 客户端就绪。登录后进入大房子")

func _process(delta: float) -> void:
	_client.tick(delta)

func _show_login() -> void:
	_login.visible = true
	_house.visible = false
	_hall.visible = false
	_battle.visible = false
	_in_map_mode = false

func _show_home() -> void:
	_login.visible = false
	_house.visible = true
	_hall.visible = false
	_battle.visible = false
	_in_map_mode = false
	_refresh_player_label()
	if _state.user_id != "":
		_house.enter_home(_state.user_id)

func _show_map() -> void:
	_login.visible = false
	_house.visible = false
	_hall.visible = true
	_battle.visible = false
	_in_map_mode = true
	_refresh_player_label()
	_hall.map_view.queue_redraw()
	_log_active("OK", "外出冒险中（方向键移动，返回家园后幼猫成年）")

func _log_active(level: String, text: String) -> void:
	if _house.visible:
		_house.append_log(level, text)
	elif _hall.visible:
		_hall.append_log(level, text)

func _on_connect_pressed() -> void:
	_login.write_back(_config)
	_login.set_status("连接中...")
	_client.connect_server()

func _on_login_pressed() -> void:
	_login.write_back(_config)
	_login.set_status("连接中...")
	_client.request_login()

func _on_reset_pressed() -> void:
	_client.reset_player()

func _on_next_day_pressed() -> void:
	pass

func _on_map_pressed() -> void:
	if not _state.logged_in:
		return
	if _state.party_submitted and not _state.adventure_party_ids.is_empty():
		_show_map()
		return
	_party.open_panel()

func _on_party_confirmed() -> void:
	if not _client.connected or not _state.logged_in:
		_log_active("WARN", "未连接，无法同步编队")
		return
	var payload: Array = (_party as PartyPanel).build_party_payload()
	_state.party_submitting = true
	if not _client.submit_battle_party(payload):
		_state.party_submitting = false
		_log_active("ERR", "编队请求发送失败")
		return
	_log_active("INFO", "正在同步冒险编队...")

func _on_home_pressed() -> void:
	if not _state.logged_in:
		return
	if _state.in_adventure:
		_finish_adventure_return_home()
	else:
		_show_home()
		_log_active("OK", "返回家园")

func _on_move_pressed(bits: int) -> void:
	if not _client.connected or not _state.logged_in:
		_log_active("WARN", "未登录")
		return
	if _state.in_battle:
		_state.leave_battle()
		_battle.visible = false
		_set_overlay_input_passthrough(false)
	var my := _state.get_my_state()
	if my.is_empty():
		_log_active("WARN", "尚无坐标")
		return
	if not _state.frame_sync_ready:
		_log_active("WARN", "等待帧同步...")
		return
	var mx := int(my.get("x", 0))
	var my_y := int(my.get("y", 0))
	var cur_floor := int(my.get("floor", 1))
	var nxt := MapLogic.next_pos(mx, my_y, bits)
	if not MapLogic.can_walk(
		_state.player_states,
		_state.map_objects,
		nxt.x,
		nxt.y,
		cur_floor,
		ProtoUtil.proto_bool(my.get("has_key", false)),
		_state.user_id,
	):
		_log_active("WARN", "无法移动")
		return
	if not _state.can_send_move_now():
		return
	var target_frame := _state.get_input_frame_id()
	if not _client.send_move(bits, target_frame):
		_log_active("ERR", "发送失败")
		return
	_state.note_move_sent(target_frame, Vector2i(mx, my_y))
	_state.apply_client_move_pred(Vector2i(mx, my_y), nxt)
	_hall.map_view.queue_redraw()
	_log_active("INFO", "移动 frame=%d srv=%d" % [target_frame, _state.last_server_frame])

func _on_battle_panel_closed() -> void:
	_set_overlay_input_passthrough(false)
	_state.leave_battle()
	_battle.reset_drag_visuals()
	_battle.visible = false
	if _in_map_mode:
		_hall.map_view.queue_redraw()
	else:
		_show_home()

func _finish_adventure_return_home() -> void:
	if _state.in_battle:
		_state.leave_battle()
		_battle.visible = false
		_set_overlay_input_passthrough(false)
	_graduate_adventure_cats()
	_show_home()

func _graduate_adventure_cats() -> void:
	if _state.user_id == "" or _state.adventure_party_ids.is_empty():
		_clear_adventure_state()
		return
	HomeSave.mark_cats_adult(_state.user_id, _state.adventure_party_ids)
	_log_active("OK", "冒险归来：%d 只幼猫已成长为成年猫" % _state.adventure_party_ids.size())
	_clear_adventure_state()
	if _house.has_method("refresh_home"):
		_house.refresh_home()

func _clear_adventure_state() -> void:
	_state.in_adventure = false
	_state.adventure_party_ids.clear()
	_state.party_submitted = false
	_state.adventure_party.clear()

func _set_overlay_input_passthrough(passthrough: bool) -> void:
	var filter := Control.MOUSE_FILTER_IGNORE if passthrough else Control.MOUSE_FILTER_STOP
	if _house.visible:
		_apply_control_mouse_filter(_house.get_node("Hud"), filter)
	if _hall.visible:
		_apply_control_mouse_filter(_hall, filter)

func _apply_control_mouse_filter(node: Node, filter: Control.MouseFilter) -> void:
	if node is Control:
		(node as Control).mouse_filter = filter
	for child in node.get_children():
		_apply_control_mouse_filter(child, filter)

func _on_battle_path_submitted(path: Array) -> void:
	if _state.battle_submitting:
		return
	_state.battle_submitting = true
	_log_active("INFO", "已提交战斗路径 %d 格" % path.size())
	if not _client.submit_battle_path(path, _state.active_battle_cat_index):
		_state.battle_submitting = false
		_log_active("ERR", "战斗路径发送失败")
		_battle.on_battle_submit_failed()

func _on_game_event(ev: Dictionary) -> void:
	var typ: String = str(ev.get("type", ""))
	match typ:
		"connected":
			if _state.logged_in:
				pass
			elif _client.pending_login:
				_login.set_status("正在登录...")
			else:
				_login.set_status("已连接，可登录")
		"connect_failed":
			_login.set_status("连接失败")
			_show_login()
		"reconnecting":
			if _house.visible or _hall.visible:
				_log_active("WARN", "网络波动，正在重连...")
			else:
				_login.set_status("重连中...")
		"disconnected":
			_login.set_status("未连接")
			_show_login()
		"login_ok":
			_login.set_status("登录成功")
			_show_home()
			_log_active("OK", "已进入大房子")
		"login_fail":
			_login.set_status("登录失败")
		"lobby", "frame":
			_refresh_player_label()
			if _in_map_mode:
				_hall.map_view.queue_redraw()
		"battle_start":
			if not _in_map_mode:
				_show_map()
			_set_overlay_input_passthrough(true)
			_battle.visible = true
			_battle.z_index = 1000
			_battle.refresh()
			_log_active("OK", "进入战斗（松手提交路径，或点「提交路径」）")
		"battle_resolve":
			var resolve_msg: Dictionary = ev.get("msg", {})
			if resolve_msg is Dictionary and not ProtoUtil.proto_bool(resolve_msg.get("ok", false)):
				_log_active("ERR", "战斗结算失败: %s" % str(resolve_msg.get("reason", "")))
			_battle.on_battle_resolve(resolve_msg)
		"battle_end":
			var bm = ev.get("msg", {})
			var victory := bm is Dictionary and ProtoUtil.proto_bool(bm.get("victory", false))
			_battle.on_battle_end(bm)
			_set_overlay_input_passthrough(false)
			if victory:
				_state.leave_battle()
				_battle.visible = false
				if _in_map_mode:
					_hall.map_view.queue_redraw()
				else:
					_finish_adventure_return_home()
			else:
				_log_active("WARN", "战败，点击「关闭」返回")
				_set_overlay_input_passthrough(true)
				if _in_map_mode:
					_hall.map_view.queue_redraw()
		"party_ok":
			_state.party_submitting = false
			_state.party_submitted = true
			_state.in_adventure = true
			if _state.adventure_party_ids.is_empty():
				_state.adventure_party_ids = (_party as PartyPanel).get_party_ids()
			_party.visible = false
			_show_map()
			_log_active("OK", "开始冒险（%d 只幼猫），返回家园后才会成年" % _state.adventure_party_ids.size())
		"party_fail":
			_state.party_submitting = false
			_log_active("ERR", "编队失败: %s" % str(ev.get("reason", "")))
		"log":
			_log_active(str(ev.get("level", "INFO")), str(ev.get("text", "")))

func _refresh_player_label() -> void:
	var my := _state.get_my_state()
	var text := "角色: -"
	if not my.is_empty():
		text = "%s (%d,%d) F%d HP%d" % [
			str(my.get("name", _state.user_id)),
			int(my.get("x", 0)),
			int(my.get("y", 0)),
			int(my.get("floor", 1)),
			int(my.get("hp", 0)),
		]
	_house.set_player_text(text)
	_hall.set_player_text(text)
