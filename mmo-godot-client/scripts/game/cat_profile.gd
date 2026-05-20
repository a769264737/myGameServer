class_name CatProfile
extends RefCounted

const _GA := preload("res://scripts/game/game_attributes.gd")

const STAGE_KITTEN := "kitten"
const STAGE_ADULT := "adult"
const VISUAL_SCALE_KITTEN := 0.72
const VISUAL_SCALE_ADULT := 1.42
const VISUAL_SCALE_DOOR_KITTEN := 0.82

## 幼猫随机：除 hp / agility / defense 外再随机一条
const KITTEN_ROLL_KEYS := [
	"fire", "water", "wood", "earth", "light", "dark", "recovery",
]

const NAME_CHARS := [
	"小", "花", "团", "子", "豆", "橘", "雪", "球", "奶", "茶",
	"丸", "糕", "饼", "条", "虎", "豹", "咪", "喵", "糯", "米",
	"福", "乐", "呆", "萌", "乖", "皮", "朵", "云", "月", "星",
	"糖", "果", "栗", "杏", "桃", "梨", "柠", "柚", "莓", "椒",
]

var name: String = ""
var attrs: Dictionary = {}
var stage: String = STAGE_KITTEN

static func roll_name() -> String:
	var a: String = NAME_CHARS[randi() % NAME_CHARS.size()]
	var b: String = NAME_CHARS[randi() % NAME_CHARS.size()]
	var guard := 0
	while b == a and guard < 8:
		b = NAME_CHARS[randi() % NAME_CHARS.size()]
		guard += 1
	return a + b

static func roll_kitten() -> CatProfile:
	var p := CatProfile.new()
	p.name = roll_name()
	p.stage = STAGE_KITTEN
	for key in _GA.CAT_ATTR_KEYS:
		p.attrs[key] = 0
	p.attrs["hp"] = randi_range(5, 10)
	p.attrs["defense"] = randi_range(0, 3)
	p.attrs["agility"] = randi_range(1, 2)
	var pick: String = KITTEN_ROLL_KEYS[randi() % KITTEN_ROLL_KEYS.size()]
	p.attrs[pick] = randi_range(1, 3)
	return p

static func roll_random() -> CatProfile:
	return roll_kitten()

static func from_dict(data: Dictionary) -> CatProfile:
	var p := CatProfile.new()
	var migrated := _GA.migrate_cat_attrs(data)
	p.name = str(data.get("name", "")).strip_edges()
	if p.name == "":
		p.name = roll_name()
	p.stage = str(data.get("stage", STAGE_ADULT))
	if not p.stage in [STAGE_KITTEN, STAGE_ADULT]:
		p.stage = STAGE_ADULT
	for key in _GA.CAT_ATTR_KEYS:
		if key == "hp":
			p.attrs[key] = clampi(int(migrated.get(key, 5)), 1, 99)
		elif key == "agility":
			p.attrs[key] = clampi(int(migrated.get(key, 1)), 1, 9)
		elif key == "defense":
			p.attrs[key] = clampi(int(migrated.get(key, 0)), 0, 9)
		else:
			p.attrs[key] = clampi(int(migrated.get(key, 0)), 0, 9)
	return p

func to_dict() -> Dictionary:
	var out: Dictionary = {"name": name, "stage": stage}
	for key in _GA.CAT_ATTR_KEYS:
		out[key] = int(attrs.get(key, 0))
	return out

func is_kitten() -> bool:
	return stage == STAGE_KITTEN

func is_adult() -> bool:
	return stage == STAGE_ADULT

func visual_scale() -> float:
	return VISUAL_SCALE_ADULT if is_adult() else VISUAL_SCALE_KITTEN

func stage_display_name() -> String:
	return "幼猫" if is_kitten() else "成年猫"

func display_name() -> String:
	if name.strip_edges() != "":
		return name
	return "无名喵"

func summary_text() -> String:
	return "%s [%s] 生命%d 防%d 敏%d" % [
		display_name(),
		stage_display_name(),
		_GA.cat_hp(attrs),
		_GA.cat_defense(attrs),
		_GA.cat_agility(attrs),
	] + _trait_suffix()

func detail_text(cat_id: String = "") -> String:
	var lines: PackedStringArray = []
	lines.append("名字: %s" % display_name())
	if cat_id != "":
		lines.append("编号: %s" % cat_id)
	lines.append("阶段: %s（体型 %s）" % [
		stage_display_name(),
		"小" if is_kitten() else "大",
	])
	lines.append("生命: %d" % _GA.cat_hp(attrs))
	lines.append("防御: %d" % _GA.cat_defense(attrs))
	lines.append("敏捷: %d" % _GA.cat_agility(attrs))
	var trait_line := _trait_suffix()
	if trait_line != "":
		lines.append("特性: %s" % trait_line.strip_edges())
	if is_kitten():
		lines.append("\n可编入队外出冒险，归来后成长为成年猫。")
	else:
		lines.append("\n成年猫留在家中，可参与繁育。")
	return "\n".join(lines)

func _trait_suffix() -> String:
	var parts: PackedStringArray = []
	for key in KITTEN_ROLL_KEYS:
		var v := int(attrs.get(key, 0))
		if v > 0:
			parts.append("%s%d" % [_GA.CAT_ATTR_NAMES.get(key, key), v])
	if parts.is_empty():
		return ""
	return " " + " ".join(parts)
