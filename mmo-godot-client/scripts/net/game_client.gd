class_name GameClient
extends RefCounted

const _GA := preload("res://scripts/game/game_attributes.gd")

var config: GameConfig
var state: GameState
var _ws := JsonWsTransport.new()
var _tcp := TcpTransport.new()

var connected := false
var pending_login := false
var gateway_ready := false
var manual_close := false
var logged_first_frame := false
var _was_connected := false
var _gateway_fallback_left := 0.0
var _login_wait_left := 0.0
var _reconnect_left := 0.0
var _heartbeat_left := 0.0
var _connect_wait_left := 0.0
var _reconnecting := false
var _link_down_left := 0.0
const HEARTBEAT_SEC := 8.0
const LOGIN_WAIT_SEC := 12.0
const CONNECT_WAIT_SEC := 10.0
const LINK_DOWN_CONFIRM_SEC := 0.5

func _init(p_config: GameConfig, p_state: GameState) -> void:
	config = p_config
	state = p_state

func uses_tcp() -> bool:
	return config.use_tcp

func connect_server() -> void:
	manual_close = false
	_reconnect_left = 0.0
	if _is_transport_up():
		_connect_wait_left = 0.0
		_flush_pending_login()
		return
	if config.use_tcp:
		gateway_ready = true
		if not _tcp.connect_tcp(config.tcp_host, config.tcp_port):
			_log("ERR", "TCP 连接失败 %s:%d" % [config.tcp_host, config.tcp_port])
			_emit_connect_failed("TCP 连接失败")
			_schedule_reconnect(2.0)
			return
		_connect_wait_left = CONNECT_WAIT_SEC
	else:
		gateway_ready = false
		var url := config.normalize_wss_url(config.wss_url)
		config.wss_url = url
		if not _ws.connect_url(url):
			_log("ERR", "WebSocket 连接失败")
			_emit_connect_failed("WebSocket 连接失败")
			_schedule_reconnect(2.0)
			return
	_connect_wait_left = CONNECT_WAIT_SEC
	state.logged_in = false
	state.user_id = ""

func disconnect_server() -> void:
	manual_close = true
	pending_login = false
	if config.use_tcp:
		_tcp.disconnect_tcp()
	else:
		_ws.disconnect_ws()
	connected = false

func request_login() -> void:
	var acc := config.account.strip_edges()
	if acc == "" or config.password == "":
		_log("WARN", "请输入账号和密码")
		return
	manual_close = false
	_reconnect_left = 0.0
	_reconnecting = false
	pending_login = true
	if _is_transport_up():
		_flush_pending_login()
	else:
		_log("INFO", "正在连接 %s..." % config.connection_label())
		connect_server()

func tick(delta: float) -> void:
	if config.use_tcp:
		_tcp.poll()
		for body in _tcp.drain_envelopes():
			_on_envelope_body(body)
	else:
		_ws.poll()
		for text in _ws.drain_json():
			_on_gateway_json(text)
	var link_up := _is_transport_up()
	connected = link_up
	if link_up:
		_link_down_left = 0.0
		if not _was_connected:
			_connect_wait_left = 0.0
			_on_transport_open()
		_was_connected = true
	elif _was_connected:
		if _link_down_left <= 0.0:
			_link_down_left = LINK_DOWN_CONFIRM_SEC
		_link_down_left -= delta
		if _link_down_left <= 0.0:
			_was_connected = false
			_on_disconnected()
	if _connect_wait_left > 0.0 and not state.logged_in:
		_connect_wait_left -= delta
		if connected:
			_connect_wait_left = 0.0
		elif _connect_wait_left <= 0.0 or _transport_connect_failed():
			_connect_wait_left = 0.0
			_emit_connect_failed("连接超时，请确认 mmo_server 已启动 (端口 %d)" % config.tcp_port)
			disconnect_server()
	if not connected:
		return
	if not config.use_tcp:
		if _gateway_fallback_left > 0.0:
			_gateway_fallback_left -= delta
			if _gateway_fallback_left <= 0.0 and pending_login and not gateway_ready:
				gateway_ready = true
				_log("WARN", "网关就绪(超时回退)")
				_flush_pending_login()
	if _login_wait_left > 0.0:
		_login_wait_left -= delta
		if _login_wait_left <= 0.0 and not state.logged_in and connected:
			_log("ERR", "登录超时无响应")
			state.game_event.emit({"type": "login_fail", "reason": "登录超时无响应"})
	if _reconnect_left > 0.0:
		_reconnect_left -= delta
		if _reconnect_left <= 0.0 and not manual_close:
			if _is_transport_up():
				_reconnecting = false
				_flush_pending_login()
			else:
				connect_server()
	if state.logged_in:
		_heartbeat_left -= delta
		if _heartbeat_left <= 0.0:
			_heartbeat_left = HEARTBEAT_SEC
			_send_heartbeat()

func send_move(input_bits: int, frame_id: int) -> bool:
	if config.use_tcp:
		var payload := ProtoMessages.encode_frame_input_req(frame_id, input_bits)
		return _tcp.send_packet(PacketCodec.wrap_envelope(MsgIds.FRAME_INPUT_REQ, payload))
	return _ws.send_json({
		"msg_id": MsgIds.FRAME_INPUT_REQ,
		"type": "FrameInputReq",
		"frame_id": frame_id,
		"input_bits": input_bits,
	})

func set_name(player_name: String) -> bool:
	if config.use_tcp:
		var payload := ProtoMessages.encode_set_name_req(player_name)
		return _tcp.send_packet(PacketCodec.wrap_envelope(MsgIds.SET_NAME_REQ, payload))
	return _ws.send_json({
		"msg_id": MsgIds.SET_NAME_REQ,
		"type": "SetNameReq",
		"name": player_name,
	})

func reset_player() -> bool:
	if config.use_tcp:
		var payload := ProtoMessages.encode_reset_player_req()
		return _tcp.send_packet(PacketCodec.wrap_envelope(MsgIds.RESET_PLAYER_REQ, payload))
	return _ws.send_json({
		"msg_id": MsgIds.RESET_PLAYER_REQ,
		"type": "ResetPlayerReq",
	})

func submit_battle_party(cats: Array) -> bool:
	if config.use_tcp:
		var payload := ProtoMessages.encode_set_battle_party_req(cats)
		return _tcp.send_packet(PacketCodec.wrap_envelope(MsgIds.SET_BATTLE_PARTY_REQ, payload))
	return _ws.send_json({
		"msg_id": MsgIds.SET_BATTLE_PARTY_REQ,
		"type": "SetBattlePartyReq",
		"cats": cats,
	})

func submit_battle_path(path: Array, active_cat_index: int = 0) -> bool:
	_log("INFO", "提交战斗路径 %d 格（操作猫 #%d）" % [path.size(), active_cat_index])
	if config.use_tcp:
		var payload := ProtoMessages.encode_battle_move_req(path, active_cat_index)
		return _tcp.send_packet(PacketCodec.wrap_envelope(MsgIds.BATTLE_MOVE_REQ, payload))
	return _ws.send_json({
		"msg_id": MsgIds.BATTLE_MOVE_REQ,
		"type": "BattleMoveReq",
		"path": path,
		"active_cat_index": active_cat_index,
	})

func _send_heartbeat() -> void:
	if config.use_tcp:
		var payload := ProtoMessages.encode_heartbeat_req()
		_tcp.send_packet(PacketCodec.wrap_envelope(MsgIds.HEARTBEAT_REQ, payload))
	else:
		_ws.send_json({
			"msg_id": MsgIds.HEARTBEAT_REQ,
			"type": "HeartbeatReq",
			"client_time_ms": Time.get_ticks_msec(),
		})

func _on_transport_open() -> void:
	_reconnecting = false
	_connect_wait_left = 0.0
	state.game_event.emit({"type": "connected"})
	_log("OK", "已连接 %s" % config.connection_label())
	_flush_pending_login()

func _on_disconnected() -> void:
	_connect_wait_left = 0.0
	var want_relogin := pending_login or state.logged_in or _reconnecting
	state.logged_in = false
	state.user_id = ""
	state.frame_sync_ready = false
	state.has_pred_pos = false
	state.player_states.clear()
	state.map_objects.clear()
	state.leave_battle()
	state.party_submitted = false
	state.in_adventure = false
	state.adventure_party_ids.clear()
	state.adventure_party.clear()
	gateway_ready = false
	logged_first_frame = false
	_heartbeat_left = 0.0
	if manual_close:
		_reconnecting = false
		state.game_event.emit({"type": "disconnected"})
		_log("WARN", "连接已断开")
		return
	if want_relogin:
		if _reconnecting and _reconnect_left > 0.0:
			return
		pending_login = true
		_reconnecting = true
		_schedule_reconnect(1.5)
		state.game_event.emit({"type": "reconnecting"})
		_log("WARN", "连接波动，正在重连...")
		return
	_reconnecting = false
	state.game_event.emit({"type": "disconnected"})
	_log("WARN", "连接已断开")

func _is_transport_up() -> bool:
	if config.use_tcp:
		return _tcp.is_link_up()
	# WebSocket 仅 OPEN 时网关 TCP 可能尚未就绪，须等 GatewayConnected
	return _ws.is_link_up() and gateway_ready

func _reset_transport() -> void:
	if config.use_tcp:
		_tcp.disconnect_tcp()
	else:
		_ws.disconnect_ws()
	connected = false
	_was_connected = false

func _schedule_reconnect(sec: float) -> void:
	_reconnect_left = sec

func _transport_connect_failed() -> bool:
	if config.use_tcp:
		return _tcp.is_connect_failed()
	var state_ws := _ws.get_ready_state()
	return state_ws == WebSocketPeer.STATE_CLOSED and not _ws.is_link_up()

func _emit_connect_failed(reason: String) -> void:
	_connect_wait_left = 0.0
	_reconnecting = false
	pending_login = false
	_log("ERR", reason)
	state.game_event.emit({"type": "connect_failed", "reason": reason})

func _flush_pending_login() -> void:
	if not pending_login or not connected:
		return
	if not config.use_tcp and not gateway_ready:
		_log("INFO", "等待网关连接 mmo_server...")
		_gateway_fallback_left = 0.8
		return
	pending_login = false
	_login()

func _login() -> void:
	var acc := config.account.strip_edges()
	var sent := false
	if config.use_tcp:
		var payload := ProtoMessages.encode_login_req(acc, config.password)
		sent = _tcp.send_packet(PacketCodec.wrap_envelope(MsgIds.LOGIN_REQ, payload))
	else:
		sent = _ws.send_json({
			"msg_id": MsgIds.LOGIN_REQ,
			"type": "LoginReq",
			"account": acc,
			"password": config.password,
		})
	if not sent:
		_log("ERR", "发送失败")
		return
	_log("INFO", "正在登录 %s..." % acc)
	_login_wait_left = LOGIN_WAIT_SEC

func _on_envelope_body(body: PackedByteArray) -> void:
	var env := ProtoMessages.decode_envelope(body)
	var msg_id: int = int(env.get("msg_id", 0))
	var payload: PackedByteArray = env.get("payload", PackedByteArray())
	match msg_id:
		MsgIds.HEARTBEAT_RSP:
			pass
		MsgIds.LOGIN_RSP:
			_on_login_rsp(ProtoMessages.decode_login_rsp(payload))
		MsgIds.LOBBY_STATE_NTF:
			state.apply_lobby(ProtoMessages.decode_lobby_state_ntf(payload))
		MsgIds.FRAME_UPDATE_NTF:
			_on_frame(ProtoMessages.decode_frame_update_ntf(payload))
		MsgIds.SET_NAME_RSP:
			_on_set_name_rsp(ProtoMessages.decode_set_name_rsp(payload))
		MsgIds.RESET_PLAYER_RSP:
			_on_reset_rsp(ProtoMessages.decode_reset_player_rsp(payload))
		MsgIds.SET_BATTLE_PARTY_RSP:
			_on_set_party_rsp(ProtoMessages.decode_set_battle_party_rsp(payload))
		MsgIds.BATTLE_START_NTF:
			_on_battle_start(ProtoMessages.decode_battle_start_ntf(payload))
		MsgIds.BATTLE_RESOLVE_NTF:
			_on_battle_resolve(ProtoMessages.decode_battle_resolve_ntf(payload))
		MsgIds.BATTLE_END_NTF:
			_on_battle_end(ProtoMessages.decode_battle_end_ntf(payload))
		MsgIds.BATTLE_EVENT_NTF:
			_on_battle_event(ProtoMessages.decode_battle_event_ntf(payload))
		_:
			_log("WARN", "未处理 msg_id=%d" % msg_id)

func _on_gateway_json(text: String) -> void:
	var parsed = JSON.parse_string(text)
	if typeof(parsed) != TYPE_DICTIONARY:
		return
	var msg: Dictionary = parsed
	var typ: String = str(msg.get("type", ""))
	var msg_id := int(msg.get("msg_id", 0))
	if typ == "GatewayConnected":
		gateway_ready = true
		_log("OK", "网关已连接 mmo_server")
		_flush_pending_login()
		return
	if typ == "TcpError":
		_reconnecting = false
		pending_login = false
		gateway_ready = false
		_reconnect_left = 0.0
		_link_down_left = 0.0
		_was_connected = false
		var tcp_err := str(msg.get("message", ""))
		_log("ERR", "网关无法连接游戏服: %s（请确认 mmo_server :5000 已启动）" % tcp_err)
		state.game_event.emit({"type": "connect_failed", "reason": tcp_err})
		return
	if typ == "GatewayError":
		_reconnecting = false
		pending_login = false
		gateway_ready = false
		_reconnect_left = 0.0
		_link_down_left = 0.0
		_was_connected = false
		var gw_err := str(msg.get("message", ""))
		_log("ERR", "网关: %s" % gw_err)
		state.game_event.emit({"type": "connect_failed", "reason": gw_err})
		return
	if typ == "FrameUpdateNtf" or msg_id == MsgIds.FRAME_UPDATE_NTF:
		_on_frame(_frame_to_record(msg))
		return
	if typ == "BattleStartNtf" or msg_id == MsgIds.BATTLE_START_NTF:
		_on_battle_start(_battle_start_from_json(msg))
		return
	if typ == "BattleResolveNtf" or msg_id == MsgIds.BATTLE_RESOLVE_NTF:
		_on_battle_resolve(msg)
		return
	if typ == "BattleEndNtf" or msg_id == MsgIds.BATTLE_END_NTF:
		_on_battle_end(msg)
		return
	if typ == "BattleEventNtf" or msg_id == MsgIds.BATTLE_EVENT_NTF:
		_on_battle_event(msg)
		return
	match typ:
		"LoginRsp":
			_on_login_rsp(msg)
		"LobbyStateNtf":
			state.apply_lobby(_lobby_to_record(msg))
		"SetNameRsp":
			_on_set_name_rsp(msg)
		"ResetPlayerRsp":
			_on_reset_rsp(msg)

func _on_login_rsp(msg: Dictionary) -> void:
	_login_wait_left = 0.0
	if ProtoUtil.proto_bool(msg.get("ok", false)):
		state.logged_in = true
		state.user_id = ProtoUtil.user_id_key(msg.get("user_id"))
		state.player_name = ""
		state.last_server_frame = 0
		logged_first_frame = false
		state.reset_prediction_from_server()
		state._try_enable_frame_sync()
		_heartbeat_left = HEARTBEAT_SEC
		_reconnecting = false
		_reconnect_left = 0.0
		config.save_login(config.account.strip_edges(), config.password)
		state.game_event.emit({"type": "login_ok", "user_id": state.user_id})
		if _reconnecting:
			_log("OK", "重连并登录成功 uid=%s" % state.user_id)
		else:
			_log("OK", "登录成功 uid=%s" % state.user_id)
	else:
		state.logged_in = false
		state.user_id = ""
		state.has_pred_pos = false
		state.game_event.emit({"type": "login_fail", "reason": str(msg.get("reason", ""))})
		_log("ERR", "登录失败: %s" % str(msg.get("reason", "")))

func _on_frame(msg: Dictionary) -> void:
	if not logged_first_frame:
		logged_first_frame = true
		_log("OK", "帧同步就绪 frame=%d" % int(msg.get("frame_id", 0)))
	state.apply_frame(msg)

func _on_set_name_rsp(msg: Dictionary) -> void:
	if ProtoUtil.proto_bool(msg.get("ok", false)):
		state.player_name = str(msg.get("name", ""))
		state.game_event.emit({"type": "set_name_ok", "name": state.player_name})
	else:
		state.game_event.emit({"type": "set_name_fail", "reason": str(msg.get("reason", ""))})

func _on_reset_rsp(msg: Dictionary) -> void:
	if ProtoUtil.proto_bool(msg.get("ok", false)):
		state.game_event.emit({"type": "reset_ok"})
	else:
		state.game_event.emit({"type": "reset_fail", "reason": str(msg.get("reason", ""))})

func _on_set_party_rsp(msg: Dictionary) -> void:
	state.party_submitting = false
	if ProtoUtil.proto_bool(msg.get("ok", false)):
		state.party_submitted = true
		state.game_event.emit({"type": "party_ok"})
	else:
		state.game_event.emit({"type": "party_fail", "reason": str(msg.get("reason", ""))})

func _normalize_party_snaps(snaps: Array) -> Array:
	var out: Array = []
	for s in snaps:
		if s is Dictionary:
			out.append(s.duplicate(true))
	return out

func _apply_party_to_battle_state(b: Dictionary, snaps: Array) -> void:
	var party := _normalize_party_snaps(snaps)
	b["party_cats"] = party
	b["move_time_limit_ms"] = _GA.party_alive_agility_ms(party)
	b["agility"] = _GA.party_alive_agility_sec(party)
	state.adventure_party = party

func _on_battle_start(msg: Dictionary) -> void:
	state.in_battle = true
	var orbs_raw = msg.get("board_orbs", [])
	var orbs: Array = []
	for v in orbs_raw:
		orbs.append(int(v))
	var mhp := int(msg.get("monster_hp", 0))
	var php := int(msg.get("player_hp", 0))
	var party_snaps: Array = msg.get("party_cats", [])
	var turn_ms := int(msg.get("move_time_limit_ms", 0))
	if turn_ms <= 0:
		turn_ms = _GA.party_alive_agility_ms(_normalize_party_snaps(party_snaps))
	state.active_battle_cat_index = int(msg.get("active_cat_index", 0))
	state.battle_state = {
		"floor": int(msg.get("floor", 1)),
		"monster_name": str(msg.get("monster_name", "monster")),
		"monster_hp": mhp,
		"monster_hp_max": mhp,
		"player_hp": php,
		"player_hp_max": php,
		"board_width": int(msg.get("board_width", 6)),
		"board_height": int(msg.get("board_height", 5)),
		"board_orbs": orbs,
		"move_time_limit_ms": turn_ms,
		"agility": maxi(1, int(turn_ms / 1000)),
		"active_cat_index": state.active_battle_cat_index,
		"party_cats": _normalize_party_snaps(party_snaps),
		"deadline_ms": 0,
	}
	_apply_party_to_battle_state(state.battle_state, state.battle_state.get("party_cats", []))
	state.battle_drag_path.clear()
	state.game_event.emit({"type": "battle_start", "battle": state.battle_state})
	_log("OK", "进入战斗: %s（存活猫敏捷合计 %ds）" % [
		state.battle_state.get("monster_name", ""),
		int(state.battle_state.get("agility", 1)),
	])

func _on_battle_resolve(msg: Dictionary) -> void:
	state.battle_submitting = false
	if not state.in_battle:
		return
	var ok := ProtoUtil.proto_bool(msg.get("ok", false))
	if not ok:
		_log("ERR", "战斗结算失败: %s" % str(msg.get("reason", "")))
		state.game_event.emit({"type": "battle_resolve", "msg": msg})
		return
	var resolve_old: Array = []
	for v in state.battle_state.get("board_orbs", []):
		resolve_old.append(int(v))
	state.battle_state["resolve_old_orbs"] = resolve_old
	var bw0 := int(state.battle_state.get("board_width", 6))
	var bh0 := int(state.battle_state.get("board_height", 5))
	var orbs_raw = msg.get("board_orbs", msg.get("boardOrbs", []))
	if orbs_raw is Array and not orbs_raw.is_empty():
		var orbs: Array = []
		for v in orbs_raw:
			orbs.append(int(v))
		var bw_msg := int(msg.get("board_width", msg.get("boardWidth", 0)))
		var bh_msg := int(msg.get("board_height", msg.get("boardHeight", 0)))
		if bw_msg > 0:
			bw0 = bw_msg
		if bh_msg > 0:
			bh0 = bh_msg
		var need := bw0 * bh0
		if orbs.size() >= need:
			state.battle_state["board_orbs"] = orbs.slice(0, need)
		else:
			_log("WARN", "战斗结算 board_orbs 长度异常 %d/%d" % [orbs.size(), need])
	state.battle_state["monster_hp"] = int(msg.get("monster_hp", msg.get("monsterHp", 0)))
	state.battle_state["player_hp"] = int(msg.get("player_hp", msg.get("playerHp", 0)))
	var bw := int(msg.get("board_width", msg.get("boardWidth", 0)))
	var bh := int(msg.get("board_height", msg.get("boardHeight", 0)))
	if bw > 0:
		state.battle_state["board_width"] = bw
		bw0 = bw
	if bh > 0:
		state.battle_state["board_height"] = bh
		bh0 = bh
	var max_cleared := maxi(1, bw0 * bh0) * 32
	var cleared := clampi(int(msg.get("cleared_orb_count", msg.get("clearedOrbCount", 0))), 0, max_cleared)
	state.battle_state["cleared_orb_count"] = cleared
	var shield_gained := clampi(
		int(msg.get("shield_gained", msg.get("player_shield", msg.get("playerShield", 0)))),
		0,
		9999,
	)
	state.battle_state["shield_gained"] = shield_gained
	state.battle_state["shield_blocked"] = clampi(
		int(msg.get("shield_blocked", msg.get("shieldBlocked", 0))),
		0,
		99999,
	)
	state.battle_state["monster_hp_damage"] = clampi(
		int(msg.get("monster_hp_damage", msg.get("monsterHpDamage", 0))),
		0,
		99999,
	)
	state.battle_state["monster_damage_raw"] = clampi(
		int(msg.get("monster_damage", msg.get("monsterDamage", 0))),
		0,
		999999,
	)
	state.battle_state["player_damage"] = state.battle_state["monster_damage_raw"]
	var party_snaps: Array = msg.get("party_cats", [])
	if not party_snaps.is_empty():
		_apply_party_to_battle_state(state.battle_state, party_snaps)
		state.active_battle_cat_index = int(msg.get("active_cat_index", state.active_battle_cat_index))
		state.battle_state["active_cat_index"] = state.active_battle_cat_index
		state.battle_state["monster_target_cat"] = int(msg.get("monster_target_cat", 0))
		var active := state.active_battle_cat_index
		if active >= 0 and active < party_snaps.size():
			var ac: Dictionary = party_snaps[active]
			state.battle_state["turn_shield"] = clampi(int(ac.get("turn_shield", 0)), 0, 9999)
			if shield_gained <= 0:
				shield_gained = clampi(int(ac.get("shield_gained", 0)), 0, 9999)
				state.battle_state["shield_gained"] = shield_gained
	if cleared > 0:
		_log("INFO", "消除 %d 颗珠子" % cleared)
	var blocked := int(state.battle_state.get("shield_blocked", 0))
	if shield_gained > 0:
		_log("INFO", "本回合护盾 +%d" % shield_gained)
	if blocked > 0:
		_log("INFO", "护盾格挡 %d 点伤害" % blocked)
	var hp_dmg := int(state.battle_state.get("monster_hp_damage", 0))
	if hp_dmg > 0:
		var tgt := int(state.battle_state.get("monster_target_cat", 0))
		_log("WARN", "猫 #%d 受到 %d 点生命伤害" % [tgt + 1, hp_dmg])
	for i in range(party_snaps.size()):
		var c: Dictionary = party_snaps[i]
		var dmg := clampi(int(c.get("damage_dealt", 0)), 0, 999999)
		if dmg > 0:
			_log("INFO", "猫 #%d %s 造成 %d 伤害" % [i + 1, str(c.get("cat_id", "")), dmg])
	state.game_event.emit({"type": "battle_resolve", "msg": msg})
	if ProtoUtil.proto_bool(msg.get("battle_end", false)) and not state.battle_end_pending:
		state.battle_end_pending = true
		state.game_event.emit({
			"type": "battle_end",
			"msg": {
				"victory": ProtoUtil.proto_bool(msg.get("victory", false)),
				"reward_exp": int(msg.get("reward_exp", msg.get("rewardExp", 0))),
			},
		})

func _on_battle_end(msg: Dictionary) -> void:
	if state.battle_end_pending:
		return
	state.battle_end_pending = true
	state.game_event.emit({"type": "battle_end", "msg": msg})

func _on_battle_event(msg: Dictionary) -> void:
	var line := str(msg.get("text", ""))
	if line == "":
		line = "%s -> %s" % [str(msg.get("attacker", "")), str(msg.get("target", ""))]
	state.game_event.emit({"type": "battle_event", "text": line})

func _lobby_to_record(msg: Dictionary) -> Dictionary:
	var players: Array = []
	for p in msg.get("players", []):
		players.append(_player_to_record(p))
	var map_objs: Array = []
	for m in msg.get("map_objects", msg.get("mapObjects", [])):
		map_objs.append(_map_obj_to_record(m))
	return {"players": players, "map_objects": map_objs}

func _frame_to_record(msg: Dictionary) -> Dictionary:
	var players: Array = []
	for p in msg.get("players", []):
		players.append(_player_to_record(p))
	var map_objs: Array = []
	for m in msg.get("map_objects", msg.get("mapObjects", [])):
		map_objs.append(_map_obj_to_record(m))
	return {
		"frame_id": int(msg.get("frame_id", msg.get("frameId", 0))),
		"players": players,
		"map_objects": map_objs,
	}

func _battle_start_from_json(msg: Dictionary) -> Dictionary:
	var orbs: Array = []
	for v in msg.get("board_orbs", msg.get("boardOrbs", [])):
		orbs.append(int(v))
	return {
		"floor": int(msg.get("floor", 1)),
		"monster_name": str(msg.get("monster_name", msg.get("monsterName", "monster"))),
		"monster_hp": int(msg.get("monster_hp", msg.get("monsterHp", 0))),
		"player_hp": int(msg.get("player_hp", msg.get("playerHp", 0))),
		"board_width": int(msg.get("board_width", msg.get("boardWidth", 6))),
		"board_height": int(msg.get("board_height", msg.get("boardHeight", 5))),
		"board_orbs": orbs,
	}

func _player_to_record(p: Dictionary) -> Dictionary:
	return {
		"user_id": ProtoUtil.user_id_key(p.get("user_id", p.get("userId"))),
		"x": int(p.get("x", 0)),
		"y": int(p.get("y", 0)),
		"floor": int(p.get("floor", 1)),
		"name": str(p.get("name", "")),
		"hp": int(p.get("hp", 0)),
		"atk": int(p.get("atk", 0)),
		"def": int(p.get("def", 0)),
		"level": int(p.get("level", 0)),
		"exp": int(p.get("exp", 0)),
		"has_key": ProtoUtil.proto_bool(p.get("has_key", p.get("hasKey", false))),
	}

func _map_obj_to_record(m: Dictionary) -> Dictionary:
	return {
		"x": int(m.get("x", 0)),
		"y": int(m.get("y", 0)),
		"floor": int(m.get("floor", 1)),
		"type": str(m.get("type", "")),
		"monster_name": str(m.get("monster_name", m.get("monsterName", ""))),
	}

func _log(level: String, text: String) -> void:
	state.game_event.emit({"type": "log", "level": level, "text": text})
