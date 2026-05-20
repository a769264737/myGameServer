class_name HomeSave
extends RefCounted

const SAVE_PATH := "user://home_cats.json"
const MAX_PARTY_SIZE := 5

static func _load_all() -> Dictionary:
	if not FileAccess.file_exists(SAVE_PATH):
		return {}
	var f := FileAccess.open(SAVE_PATH, FileAccess.READ)
	if f == null:
		return {}
	var text := f.get_as_text()
	f.close()
	var parsed = JSON.parse_string(text)
	return parsed if parsed is Dictionary else {}

static func _write_all(data: Dictionary) -> void:
	var f := FileAccess.open(SAVE_PATH, FileAccess.WRITE)
	if f == null:
		push_warning("HomeSave: cannot write %s" % SAVE_PATH)
		return
	f.store_string(JSON.stringify(data, "\t"))
	f.close()

static func _user_record(user_id: String) -> Dictionary:
	var all := _load_all()
	if not all.has(user_id):
		return {}
	var raw = all[user_id]
	if raw is Dictionary and raw.has("cats"):
		return raw
	if raw is Dictionary:
		var migrated: Dictionary = {
			"cats": {"cat_home": CatProfile.from_dict(raw).to_dict()},
			"party_ids": [],
			"day": 1,
			"door_kitten": null,
		}
		all[user_id] = migrated
		_write_all(all)
		return migrated
	return {}

static func _save_user_record(user_id: String, rec: Dictionary) -> void:
	var all := _load_all()
	all[user_id] = rec
	_write_all(all)

static func ensure_all_cat_names(user_id: String) -> void:
	if user_id == "":
		return
	var rec := _user_record(user_id)
	var changed := false
	var cats: Dictionary = rec.get("cats", {})
	for cid in cats.keys():
		var raw = cats[cid]
		if raw is Dictionary and str(raw.get("name", "")).strip_edges() == "":
			raw["name"] = CatProfile.roll_name()
			cats[cid] = raw
			changed = true
	var dk = rec.get("door_kitten", null)
	if dk is Dictionary and str(dk.get("name", "")).strip_edges() == "":
		dk["name"] = CatProfile.roll_name()
		rec["door_kitten"] = dk
		changed = true
	if changed:
		rec["cats"] = cats
		_save_user_record(user_id, rec)

static func get_day(user_id: String) -> int:
	return int(_user_record(user_id).get("day", 1))

static func list_cat_ids(user_id: String) -> Array:
	var cats: Dictionary = _user_record(user_id).get("cats", {})
	return cats.keys()

static func list_kitten_ids(user_id: String) -> Array:
	var out: Array = []
	for cid in list_cat_ids(user_id):
		var p = load_cat(user_id, str(cid))
		if p is CatProfile and (p as CatProfile).is_kitten():
			out.append(str(cid))
	return out

static func list_adult_ids(user_id: String) -> Array:
	var out: Array = []
	for cid in list_cat_ids(user_id):
		var p = load_cat(user_id, str(cid))
		if p is CatProfile and (p as CatProfile).is_adult():
			out.append(str(cid))
	return out

static func load_cat(user_id: String, cat_id: String) -> Variant:
	if user_id == "" or cat_id == "":
		return null
	var cats: Dictionary = _user_record(user_id).get("cats", {})
	if not cats.has(cat_id):
		return null
	var raw = cats[cat_id]
	if raw is Dictionary:
		return CatProfile.from_dict(raw)
	return null

static func save_cat(user_id: String, cat_id: String, profile: CatProfile) -> void:
	if user_id == "" or cat_id == "":
		return
	var rec := _user_record(user_id)
	var cats: Dictionary = rec.get("cats", {})
	cats[cat_id] = profile.to_dict()
	rec["cats"] = cats
	_save_user_record(user_id, rec)

static func _new_cat_id(cats: Dictionary) -> String:
	var new_id := "cat_%d" % Time.get_ticks_msec()
	while cats.has(new_id):
		new_id = "cat_%d" % (Time.get_ticks_msec() + randi())
	return new_id

static func add_kitten(user_id: String, profile: CatProfile) -> String:
	var rec := _user_record(user_id)
	var cats: Dictionary = rec.get("cats", {})
	profile.stage = CatProfile.STAGE_KITTEN
	if profile.name.strip_edges() == "":
		profile.name = CatProfile.roll_name()
	var cid := _new_cat_id(cats)
	cats[cid] = profile.to_dict()
	rec["cats"] = cats
	_save_user_record(user_id, rec)
	return cid

static func has_cat(user_id: String) -> bool:
	return not list_cat_ids(user_id).is_empty()

static func load_party_ids(user_id: String) -> Array:
	var ids: Array = _user_record(user_id).get("party_ids", [])
	var out: Array = []
	for id in ids:
		out.append(str(id))
	return out

static func save_party_ids(user_id: String, ids: Array) -> void:
	var rec := _user_record(user_id)
	var out: Array = []
	for id in ids:
		out.append(str(id))
	rec["party_ids"] = out
	_save_user_record(user_id, rec)

static func clear_party(user_id: String) -> void:
	save_party_ids(user_id, [])

static func mark_cats_adult(user_id: String, cat_ids: Array) -> void:
	var rec := _user_record(user_id)
	var cats: Dictionary = rec.get("cats", {})
	for cid in cat_ids:
		var key := str(cid)
		if not cats.has(key):
			continue
		var raw = cats[key]
		if raw is Dictionary:
			raw["stage"] = CatProfile.STAGE_ADULT
			cats[key] = raw
	rec["cats"] = cats
	rec["party_ids"] = []
	_save_user_record(user_id, rec)

static func get_door_kitten(user_id: String) -> Variant:
	var dk = _user_record(user_id).get("door_kitten", null)
	if dk is Dictionary and not dk.is_empty():
		return CatProfile.from_dict(dk)
	return null

static func clear_door_kitten(user_id: String) -> void:
	var rec := _user_record(user_id)
	rec["door_kitten"] = null
	_save_user_record(user_id, rec)

static func set_door_kitten(user_id: String, profile: CatProfile) -> void:
	var rec := _user_record(user_id)
	rec["door_kitten"] = profile.to_dict()
	_save_user_record(user_id, rec)

static func adopt_door_kitten(user_id: String) -> String:
	var p = get_door_kitten(user_id)
	if p == null or not (p is CatProfile):
		return ""
	var cid := add_kitten(user_id, p as CatProfile)
	clear_door_kitten(user_id)
	return cid

## 推进一天：门口刷幼猫 + 成年猫随机两两繁育
static func advance_day(user_id: String) -> Dictionary:
	var rec := _user_record(user_id)
	var day := int(rec.get("day", 1)) + 1
	rec["day"] = day
	rec["door_kitten"] = CatProfile.roll_kitten().to_dict()
	var adults: Array = list_adult_ids(user_id)
	adults.shuffle()
	var bred := 0
	var cats: Dictionary = rec.get("cats", {})
	while adults.size() >= 2:
		var a: String = str(adults.pop_back())
		var b: String = str(adults.pop_back())
		var kid := CatProfile.roll_kitten()
		var kid_id := _new_cat_id(cats)
		cats[kid_id] = kid.to_dict()
		bred += 1
	rec["cats"] = cats
	_save_user_record(user_id, rec)
	return {"day": day, "bred_count": bred, "door_spawned": true}
