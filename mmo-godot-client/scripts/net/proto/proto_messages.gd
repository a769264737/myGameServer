class_name ProtoMessages
extends Object

const _GA := preload("res://scripts/game/game_attributes.gd")
const MAX_PACKET := 8 * 1024 * 1024

static func encode_envelope(msg_id: int, payload: PackedByteArray, timestamp_ms: int = 0) -> PackedByteArray:
	if timestamp_ms <= 0:
		timestamp_ms = Time.get_ticks_msec()
	var body := PackedByteArray()
	body.append_array(ProtoWire.encode_uint32_field(1, msg_id))
	body.append_array(ProtoWire.encode_bytes_field(2, payload))
	body.append_array(ProtoWire.encode_uint64_field(3, timestamp_ms))
	return body

static func decode_envelope(buf: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(buf)
	return {
		"msg_id": ProtoWire.field_varint(f, 1, 0),
		"payload": ProtoWire.field_bytes(f, 2),
		"timestamp_ms": ProtoWire.field_varint(f, 3, 0),
	}

static func encode_login_req(account: String, password: String) -> PackedByteArray:
	var body := PackedByteArray()
	body.append_array(ProtoWire.encode_string_field(1, account))
	body.append_array(ProtoWire.encode_string_field(2, password))
	return body

static func decode_login_rsp(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"ok": ProtoWire.field_bool(f, 1, false),
		"reason": ProtoWire.field_string(f, 2, ""),
		"user_id": ProtoWire.field_varint(f, 3, 0),
		"is_new_user": ProtoWire.field_bool(f, 4, false),
	}

static func encode_frame_input_req(frame_id: int, input_bits: int) -> PackedByteArray:
	var body := PackedByteArray()
	body.append_array(ProtoWire.encode_uint32_field(1, frame_id))
	body.append_array(ProtoWire.encode_uint32_field(2, input_bits))
	return body

static func encode_set_name_req(name: String) -> PackedByteArray:
	return ProtoWire.encode_string_field(1, name)

static func encode_reset_player_req() -> PackedByteArray:
	return PackedByteArray()

static func encode_heartbeat_req(client_time_ms: int = 0) -> PackedByteArray:
	if client_time_ms <= 0:
		client_time_ms = Time.get_ticks_msec()
	return ProtoWire.encode_uint64_field(1, client_time_ms)

static func encode_battle_move_req(path: Array, active_cat_index: int = 0) -> PackedByteArray:
	var body := PackedByteArray()
	for p in path:
		var pos := PackedByteArray()
		pos.append_array(ProtoWire.encode_uint32_field(1, int(p.get("x", 0))))
		pos.append_array(ProtoWire.encode_uint32_field(2, int(p.get("y", 0))))
		body.append_array(ProtoWire.encode_embedded(1, pos))
	body.append_array(ProtoWire.encode_uint32_field(2, active_cat_index))
	return body

static func encode_battle_cat_snap(cat_id: String, attrs: Dictionary) -> PackedByteArray:
	var hp_val: int = _GA.cat_hp(attrs)
	var body := PackedByteArray()
	body.append_array(ProtoWire.encode_string_field(1, cat_id))
	body.append_array(ProtoWire.encode_uint32_field(2, hp_val))
	body.append_array(ProtoWire.encode_uint32_field(3, hp_val))
	body.append_array(ProtoWire.encode_uint32_field(4, _GA.cat_agility(attrs)))
	body.append_array(ProtoWire.encode_uint32_field(5, _GA.cat_defense(attrs)))
	for i in range(6):
		var key: String = ["fire", "water", "wood", "earth", "light", "dark"][i]
		body.append_array(ProtoWire.encode_uint32_field(6 + i, clampi(int(attrs.get(key, 0)), 0, 9)))
	return body

static func encode_set_battle_party_req(cats: Array) -> PackedByteArray:
	var body := PackedByteArray()
	for c in cats:
		if c is Dictionary:
			var snap := encode_battle_cat_snap(str(c.get("cat_id", "")), c.get("attrs", {}))
			body.append_array(ProtoWire.encode_embedded(1, snap))
	return body

static func _decode_battle_cat_snap(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"cat_id": ProtoWire.field_string(f, 1, ""),
		"hp": ProtoWire.field_varint(f, 2, 0),
		"hp_max": ProtoWire.field_varint(f, 3, 0),
		"agility": ProtoWire.field_varint(f, 4, 1),
		"def_stat": ProtoWire.field_varint(f, 5, 1),
		"fire": ProtoWire.field_varint(f, 6, 1),
		"water": ProtoWire.field_varint(f, 7, 1),
		"wood": ProtoWire.field_varint(f, 8, 1),
		"earth": ProtoWire.field_varint(f, 9, 1),
		"light": ProtoWire.field_varint(f, 10, 1),
		"dark": ProtoWire.field_varint(f, 11, 1),
		"turn_shield": ProtoWire.field_varint_u32(f, 12, 0),
		"damage_dealt": ProtoWire.field_varint_u64(f, 13, 0),
		"healed": ProtoWire.field_varint_u32(f, 14, 0),
		"shield_gained": ProtoWire.field_varint_u32(f, 15, 0),
	}

static func decode_set_battle_party_rsp(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"ok": ProtoWire.field_bool(f, 1, false),
		"reason": ProtoWire.field_string(f, 2, ""),
	}

static func _decode_party_cats(f: Dictionary, field_no: int) -> Array:
	var out: Array = []
	for chunk in ProtoWire.field_repeated_bytes(f, field_no):
		out.append(_decode_battle_cat_snap(chunk))
	return out

static func _decode_player(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"user_id": ProtoUtil.user_id_key(ProtoWire.field_varint(f, 1, 0)),
		"x": ProtoWire.field_varint(f, 2, 0),
		"y": ProtoWire.field_varint(f, 3, 0),
		"name": ProtoWire.field_string(f, 4, ""),
		"hp": ProtoWire.field_varint(f, 5, 0),
		"atk": ProtoWire.field_varint(f, 6, 0),
		"def": ProtoWire.field_varint(f, 7, 0),
		"level": ProtoWire.field_varint(f, 8, 0),
		"exp": ProtoWire.field_varint(f, 9, 0),
		"has_key": ProtoWire.field_bool(f, 10, false),
		"floor": ProtoWire.field_varint(f, 11, 1),
	}

static func _decode_map_object(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"x": ProtoWire.field_varint(f, 1, 0),
		"y": ProtoWire.field_varint(f, 2, 0),
		"type": ProtoWire.field_string(f, 3, ""),
		"monster_name": ProtoWire.field_string(f, 4, ""),
		"monster_hp": ProtoWire.field_varint(f, 5, 0),
		"monster_atk": ProtoWire.field_varint(f, 6, 0),
		"monster_def": ProtoWire.field_varint(f, 7, 0),
		"monster_level": ProtoWire.field_varint(f, 8, 0),
		"monster_exp": ProtoWire.field_varint(f, 9, 0),
		"floor": ProtoWire.field_varint(f, 10, 1),
	}

static func decode_lobby_state_ntf(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	var players: Array = []
	for chunk in ProtoWire.field_repeated_bytes(f, 3):
		players.append(_decode_player(chunk))
	var map_objects: Array = []
	for chunk in ProtoWire.field_repeated_bytes(f, 4):
		map_objects.append(_decode_map_object(chunk))
	return {"players": players, "map_objects": map_objects}

static func decode_frame_update_ntf(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	var players: Array = []
	for chunk in ProtoWire.field_repeated_bytes(f, 3):
		players.append(_decode_player(chunk))
	var map_objects: Array = []
	for chunk in ProtoWire.field_repeated_bytes(f, 4):
		map_objects.append(_decode_map_object(chunk))
	return {
		"frame_id": ProtoWire.field_varint(f, 1, 0),
		"players": players,
		"map_objects": map_objects,
	}

static func decode_set_name_rsp(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"ok": ProtoWire.field_bool(f, 1, false),
		"reason": ProtoWire.field_string(f, 2, ""),
		"name": ProtoWire.field_string(f, 3, ""),
	}

static func decode_reset_player_rsp(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"ok": ProtoWire.field_bool(f, 1, false),
		"reason": ProtoWire.field_string(f, 2, ""),
	}

static func decode_battle_start_ntf(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	var orbs: Array = ProtoWire.field_repeated_varint(f, 15)
	return {
		"floor": ProtoWire.field_varint(f, 1, 1),
		"monster_x": ProtoWire.field_varint(f, 2, 0),
		"monster_y": ProtoWire.field_varint(f, 3, 0),
		"monster_name": ProtoWire.field_string(f, 4, "monster"),
		"monster_hp": ProtoWire.field_varint(f, 5, 0),
		"monster_atk": ProtoWire.field_varint(f, 6, 0),
		"monster_def": ProtoWire.field_varint(f, 7, 0),
		"monster_level": ProtoWire.field_varint(f, 8, 0),
		"monster_exp": ProtoWire.field_varint(f, 9, 0),
		"player_hp": ProtoWire.field_varint(f, 10, 0),
		"player_atk": ProtoWire.field_varint(f, 11, 0),
		"player_def": ProtoWire.field_varint(f, 12, 0),
		"board_width": ProtoWire.field_varint(f, 13, 6),
		"board_height": ProtoWire.field_varint(f, 14, 5),
		"board_orbs": orbs,
		"move_time_limit_ms": ProtoWire.field_varint(f, 16, 6000),
		"party_cats": _decode_party_cats(f, 17),
		"active_cat_index": ProtoWire.field_varint(f, 18, 0),
	}

static func decode_battle_resolve_ntf(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"ok": ProtoWire.field_bool(f, 1, false),
		"reason": ProtoWire.field_string(f, 2, ""),
		"cleared_orb_count": ProtoWire.field_varint_u32(f, 3, 0),
		"player_damage": ProtoWire.field_varint_u64(f, 4, 0),
		"monster_damage": ProtoWire.field_varint(f, 5, 0),
		"player_hp": ProtoWire.field_varint(f, 6, 0),
		"monster_hp": ProtoWire.field_varint(f, 7, 0),
		"board_width": ProtoWire.field_varint(f, 8, 6),
		"board_height": ProtoWire.field_varint(f, 9, 5),
		"board_orbs": ProtoWire.field_repeated_varint(f, 10),
		"combo_count": ProtoWire.field_varint(f, 11, 0),
		"battle_end": ProtoWire.field_bool(f, 12, false),
		"victory": ProtoWire.field_bool(f, 13, false),
		"healed_hp": ProtoWire.field_varint(f, 14, 0),
		"player_shield": ProtoWire.field_varint_u32(f, 15, 0),
		"shield_gained": ProtoWire.field_varint_u32(f, 15, 0),
		"shield_blocked": ProtoWire.field_varint_u32(f, 16, 0),
		"monster_hp_damage": ProtoWire.field_varint(f, 17, 0),
		"party_cats": _decode_party_cats(f, 18),
		"active_cat_index": ProtoWire.field_varint(f, 19, 0),
		"monster_target_cat": ProtoWire.field_varint(f, 20, 0),
	}

static func decode_battle_end_ntf(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"victory": ProtoWire.field_bool(f, 1, false),
		"reward_exp": ProtoWire.field_varint(f, 2, 0),
		"player_hp": ProtoWire.field_varint(f, 3, 0),
		"player_floor": ProtoWire.field_varint(f, 4, 1),
		"player_x": ProtoWire.field_varint(f, 5, 0),
		"player_y": ProtoWire.field_varint(f, 6, 0),
	}

static func decode_battle_event_ntf(payload: PackedByteArray) -> Dictionary:
	var f := ProtoWire.decode_fields(payload)
	return {
		"text": ProtoWire.field_string(f, 1, ""),
		"event_type": ProtoWire.field_varint(f, 2, 0),
		"attacker": ProtoWire.field_string(f, 3, ""),
		"target": ProtoWire.field_string(f, 4, ""),
		"damage": ProtoWire.field_varint(f, 5, 0),
	}
