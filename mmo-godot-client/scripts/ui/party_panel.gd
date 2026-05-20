extends Control
class_name PartyPanel

const _GA := preload("res://scripts/game/game_attributes.gd")

signal party_confirmed
signal closed

const MAX_PARTY := 5

@onready var _hint: Label = %HintLabel
@onready var _owned: ItemList = %OwnedList
@onready var _party: ItemList = %PartyList
@onready var _add_btn: Button = %AddBtn
@onready var _remove_btn: Button = %RemoveBtn
@onready var _confirm_btn: Button = %ConfirmBtn
@onready var _close_btn: Button = %CloseBtn

var game_state: GameState
var _owned_ids: Array = []
var _party_ids: Array = []

func _ready() -> void:
	_add_btn.pressed.connect(_on_add_pressed)
	_remove_btn.pressed.connect(_on_remove_pressed)
	_confirm_btn.pressed.connect(_on_confirm_pressed)
	_close_btn.pressed.connect(_on_close_pressed)
	visible = false

func bind_state(state: GameState) -> void:
	game_state = state

func open_panel() -> void:
	if game_state == null or game_state.user_id == "":
		return
	_reload_owned()
	if _owned_ids.is_empty():
		_hint.text = "没有可出战的幼猫，请在大房子点击「下一天」或门口领养"
		visible = true
		return
	var saved := HomeSave.load_party_ids(game_state.user_id)
	_party_ids.clear()
	for id in saved:
		if str(id) in _owned_ids and str(id) not in _party_ids:
			_party_ids.append(str(id))
	_refresh_lists()
	_update_hint()
	visible = true

func _reload_owned() -> void:
	_owned_ids = HomeSave.list_kitten_ids(game_state.user_id)
	game_state.home_cats.clear()
	for cid in _owned_ids:
		var p = HomeSave.load_cat(game_state.user_id, cid)
		if p is CatProfile:
			game_state.home_cats[cid] = (p as CatProfile).to_dict()

func _update_hint() -> void:
	_hint.text = (
		"选择幼猫外出冒险（返回家园后才会变成年猫）\n"
		+ "当前 %d 只，最多 %d 只（至少 1 只）" % [_party_ids.size(), mini(MAX_PARTY, _owned_ids.size())]
	)

func _refresh_lists() -> void:
	_owned.clear()
	_party.clear()
	for cid in _owned_ids:
		var attrs: Dictionary = game_state.home_cats.get(cid, {})
		var cid_str: String = str(cid)
		var selected: bool = cid_str in _party_ids
		var mark: String = " [已选]" if selected else ""
		_owned.add_item("%s%s | %s" % [_cat_label(attrs, cid_str), mark, _attrs_short(attrs)])
	for i in range(_party_ids.size()):
		var cid: String = _party_ids[i]
		var attrs: Dictionary = game_state.home_cats.get(cid, {})
		_party.add_item("%d. %s | %s" % [i + 1, _cat_label(attrs, cid), _attrs_short(attrs)])

func _cat_label(attrs: Dictionary, fallback_id: String) -> String:
	var nm := str(attrs.get("name", "")).strip_edges()
	return nm if nm != "" else fallback_id

func _attrs_short(attrs: Dictionary) -> String:
	if attrs.is_empty():
		return "?"
	return "HP%d 防%d 敏%d" % [
		_GA.cat_hp(attrs),
		_GA.cat_defense(attrs),
		_GA.cat_agility(attrs),
	]

func _on_add_pressed() -> void:
	var max_pick := mini(MAX_PARTY, _owned_ids.size())
	if _party_ids.size() >= max_pick:
		return
	var sel := _owned.get_selected_items()
	if sel.is_empty():
		return
	var idx := int(sel[0])
	if idx < 0 or idx >= _owned_ids.size():
		return
	var cid: String = _owned_ids[idx]
	if cid in _party_ids:
		return
	_party_ids.append(cid)
	_refresh_lists()
	_update_hint()

func _on_remove_pressed() -> void:
	var sel := _party.get_selected_items()
	if sel.is_empty():
		return
	var idx := int(sel[0])
	if idx >= 0 and idx < _party_ids.size():
		_party_ids.remove_at(idx)
	_refresh_lists()
	_update_hint()

func _on_confirm_pressed() -> void:
	if _party_ids.is_empty():
		_hint.text = "请至少选择 1 只幼猫出战"
		return
	HomeSave.save_party_ids(game_state.user_id, _party_ids)
	game_state.adventure_party_ids = _party_ids.duplicate()
	party_confirmed.emit()

func _on_close_pressed() -> void:
	visible = false
	closed.emit()

func build_party_payload() -> Array:
	var out: Array = []
	for cid in _party_ids:
		var attrs: Dictionary = game_state.home_cats.get(cid, {})
		out.append({"cat_id": cid, "attrs": attrs})
	return out

func get_party_ids() -> Array:
	return _party_ids.duplicate()
