class_name MapLogic
extends Object

static func get_map_obj_at(map_objects: Array, x: int, y: int, floor: int):
	for m in map_objects:
		var f: int = int(m.get("floor", 1))
		if f == floor and int(m.get("x", -1)) == x and int(m.get("y", -1)) == y:
			return m
	return null

static func is_cell_blocked_by_map(map_objects: Array, x: int, y: int, floor: int, has_key: bool) -> bool:
	var obj = get_map_obj_at(map_objects, x, y, floor)
	if obj == null:
		return false
	var t: String = str(obj.get("type", ""))
	if t == "wall":
		return true
	if t == "door_locked":
		return not has_key
	if t == "monster":
		return false
	if t == "chest":
		return true
	return false

static func is_cell_occupied(players: Array, x: int, y: int, floor: int, ignore_user_id) -> bool:
	for p in players:
		var pf: int = int(p.get("floor", 1))
		if pf != floor or int(p.get("x", -1)) != x or int(p.get("y", -1)) != y:
			continue
		if ignore_user_id != null and ProtoUtil.same_user_id(p.get("user_id"), ignore_user_id):
			continue
		return true
	return false

static func can_walk(
	players: Array,
	map_objects: Array,
	x: int,
	y: int,
	floor: int,
	has_key: bool,
	ignore_user_id = null,
) -> bool:
	if x < 0 or x >= MsgIds.MAP_SIZE or y < 0 or y >= MsgIds.MAP_SIZE:
		return false
	if is_cell_blocked_by_map(map_objects, x, y, floor, has_key):
		return false
	if players.size() <= 1:
		return true
	return not is_cell_occupied(players, x, y, floor, ignore_user_id)

static func next_pos(x: int, y: int, input_bits: int) -> Vector2i:
	var nx := x
	var ny := y
	match input_bits:
		MsgIds.INPUT_UP:
			ny -= 1
		MsgIds.INPUT_DOWN:
			ny += 1
		MsgIds.INPUT_LEFT:
			nx -= 1
		MsgIds.INPUT_RIGHT:
			nx += 1
	return Vector2i(nx, ny)
