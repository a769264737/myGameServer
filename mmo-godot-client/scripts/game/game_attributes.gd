class_name GameAttributes
extends RefCounted

## 战斗盘面珠子 ID（与 mmo_server board_orbs 一致）
const ORB_EMPTY := 0
const ORB_FIRE := 1
const ORB_WATER := 2
const ORB_WOOD := 3
const ORB_EARTH := 4
const ORB_LIGHT := 5
const ORB_DARK := 6
const ORB_RECOVERY := 7
const ORB_DEFENSE := 8
const ORB_MAX_ID := 8
const ORB_HEAL_ID := ORB_RECOVERY
## 可出现在盘面上的珠子（生命值为角色属性，不在此列表）
const ORB_BOARD_IDS: Array[int] = [1, 2, 3, 4, 5, 6, 7, 8]
## 不参与盘面三消，仅角色/猫咪属性
const CAT_STAT_ONLY_KEYS := ["hp", "agility"]

const ORB_NAMES := {
	ORB_FIRE: "火焰",
	ORB_WATER: "水滴",
	ORB_WOOD: "绿叶",
	ORB_EARTH: "岩石",
	ORB_LIGHT: "太阳",
	ORB_DARK: "月亮",
	ORB_RECOVERY: "恢复",
	ORB_DEFENSE: "盾牌",
}

const _PIXEL := preload("res://scripts/ui/pixel_palette.gd")

const ORB_COLORS := {
	ORB_EMPTY: _PIXEL.ORB_EMPTY,
	ORB_FIRE: _PIXEL.ORB_FIRE,
	ORB_WATER: _PIXEL.ORB_WATER,
	ORB_WOOD: _PIXEL.ORB_WOOD,
	ORB_EARTH: _PIXEL.ORB_EARTH,
	ORB_LIGHT: _PIXEL.ORB_LIGHT,
	ORB_DARK: _PIXEL.ORB_DARK,
	ORB_RECOVERY: _PIXEL.ORB_RECOVERY,
	ORB_DEFENSE: _PIXEL.ORB_DEFENSE,
}

## 猫咪随机属性（每项 1–3）
const CAT_ATTR_KEYS := [
	"fire", "water", "wood", "earth", "light", "dark",
	"hp", "agility", "recovery", "defense",
]
const CAT_ATTR_NAMES := {
	"fire": "火焰",
	"water": "水滴",
	"wood": "绿叶",
	"earth": "岩石",
	"light": "太阳",
	"dark": "月亮",
	"hp": "生命",
	"agility": "敏捷",
	"recovery": "恢复",
	"defense": "防御",
}

const _LEGACY_CAT_KEYS := {
	"vitality": "hp",
	"spirit": "light",
	"charm": "recovery",
	"courage": "earth",
}

static func is_board_orb(orb_id: int) -> bool:
	return orb_id in ORB_BOARD_IDS

static func orb_name(orb_id: int) -> String:
	return ORB_NAMES.get(clampi(orb_id, 1, ORB_MAX_ID), "?")

static func orb_color(orb_id: int) -> Color:
	if orb_id <= 0:
		return ORB_COLORS[ORB_EMPTY]
	return ORB_COLORS.get(clampi(orb_id, 1, ORB_MAX_ID), ORB_COLORS[ORB_EMPTY])

static func map_legacy_orb_id(server_id: int) -> int:
	if server_id <= 0:
		return ORB_EMPTY
	# 旧版 6=粉色恢复 → 7
	if server_id == 6 and ORB_HEAL_ID == 7:
		return ORB_RECOVERY
	return clampi(server_id, 1, ORB_MAX_ID)

static func cat_hp(attrs: Dictionary) -> int:
	return clampi(int(attrs.get("hp", 5)), 1, 99)

static func cat_defense(attrs: Dictionary) -> int:
	return clampi(int(attrs.get("defense", 0)), 0, 9)

static func cat_agility(attrs: Dictionary) -> int:
	return clampi(int(attrs.get("agility", 1)), 1, 9)

## 敏捷 1 点 = 单回合转珠 1 秒
static func agility_turn_ms(attrs: Dictionary) -> int:
	return cat_agility(attrs) * 1000

static func hp_max_from_stat(hp_stat: int) -> int:
	if hp_stat > 3:
		return hp_stat
	return maxi(20, clampi(hp_stat, 1, 3) * 20)

static func party_alive_agility_sec(party: Array) -> int:
	var sum := 0
	for c in party:
		if c is Dictionary and int(c.get("hp", 0)) > 0:
			sum += cat_agility(c)
	return maxi(1, sum)

static func party_alive_agility_ms(party: Array) -> int:
	return party_alive_agility_sec(party) * 1000

static func migrate_cat_attrs(data: Dictionary) -> Dictionary:
	if data.has("fire") or data.has("hp") or data.has("agility"):
		return data
	var out: Dictionary = {}
	for old_key in data:
		var nk: String = _LEGACY_CAT_KEYS.get(str(old_key), "")
		if nk != "":
			out[nk] = data[old_key]
	return out

static func cat_tint_color(attrs: Dictionary) -> Color:
	var best_key := "fire"
	var best_val := 0
	for key in ["fire", "water", "wood", "earth", "light", "dark"]:
		var v := int(attrs.get(key, 1))
		if v > best_val:
			best_val = v
			best_key = key
	match best_key:
		"fire":
			return ORB_COLORS[ORB_FIRE]
		"water":
			return ORB_COLORS[ORB_WATER]
		"wood":
			return ORB_COLORS[ORB_WOOD]
		"earth":
			return ORB_COLORS[ORB_EARTH]
		"light":
			return ORB_COLORS[ORB_LIGHT]
		"dark":
			return ORB_COLORS[ORB_DARK]
		_:
			return ORB_COLORS[ORB_FIRE]
