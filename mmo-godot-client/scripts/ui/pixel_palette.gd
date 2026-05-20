class_name PixelPalette
extends RefCounted

## 16-bit 风格像素调色板（UI / 场景 / 珠子共用）

const SKY := Color("5ab8e8")
const SKY_DEEP := Color("3a88c8")
const GRASS := Color("4a9c48")
const GRASS_DARK := Color("2e6c30")
const WOOD := Color("8b5c3a")
const WOOD_DARK := Color("5c3a24")
const WOOD_LIGHT := Color("c8a070")
const WALL_INNER := Color("e8d8b0")
const ROOF := Color("6c3828")
const PLATFORM := Color("6a5038")
const PLATFORM_EDGE := Color("3a2818")
const DOOR := Color("4a2818")
const TEXT_LIGHT := Color("f8f0d8")
const TEXT_MUTED := Color("b8c8d8")
const TEXT_DARK := Color("1a1828")

## Kenney parchment panels — dark text on light UI
const KENNEY_TEXT := Color("3a2818")
const KENNEY_TEXT_MUTED := Color("6a5848")

const BG_PANEL := Color("2a2840")
const BG_PANEL_LIGHT := Color("3a3858")
const BG_INPUT := Color("1e1c30")
const BORDER := Color("101018")
const BORDER_HI := Color("686080")
const ACCENT := Color("f0c030")
const ACCENT_PRESS := Color("c89820")
const DANGER := Color("d03048")
const OK := Color("48c868")

const ORB_FIRE := Color("f04830")
const ORB_WATER := Color("3088f0")
const ORB_WOOD := Color("38c848")
const ORB_EARTH := Color("a07040")
const ORB_LIGHT := Color("f8e038")
const ORB_DARK := Color("6858a0")
const ORB_RECOVERY := Color("f068a8")
const ORB_DEFENSE := Color("a0a8b8")
const ORB_EMPTY := Color("181820")

const PLAYER := Color("38e898")
const MONSTER := Color("d02838")
const MONSTER_EYE := Color("f8f030")

static func orb_color_for_id(orb_id: int) -> Color:
	match orb_id:
		1: return ORB_FIRE
		2: return ORB_WATER
		3: return ORB_WOOD
		4: return ORB_EARTH
		5: return ORB_LIGHT
		6: return ORB_DARK
		7: return ORB_RECOVERY
		8: return ORB_DEFENSE
		_: return ORB_EMPTY

static func snap_color(c: Color) -> Color:
	return Color.from_rgba8(
		clampi(int(c.r8 / 64) * 64, 0, 255),
		clampi(int(c.g8 / 64) * 64, 0, 255),
		clampi(int(c.b8 / 64) * 64, 0, 255),
		c.a8,
	)
