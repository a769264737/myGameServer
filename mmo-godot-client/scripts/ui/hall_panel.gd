extends PanelContainer
class_name HallPanel

signal move_pressed(input_bits: int)
signal reset_pressed
signal home_pressed

@onready var map_view = %MapViewHost
@onready var _player_label: Label = %PlayerLabel
@onready var _log_list: ItemList = %LogList

func bind_state(state: GameState) -> void:
	map_view.game_state = state

func set_player_text(text: String) -> void:
	_player_label.text = text

func append_log(level: String, text: String) -> void:
	var line := "[%s] %s" % [level, text]
	_log_list.add_item(line)
	_log_list.select(_log_list.item_count - 1)

func _on_reset_pressed() -> void:
	reset_pressed.emit()

func _on_home_pressed() -> void:
	home_pressed.emit()

func _on_up_pressed() -> void:
	move_pressed.emit(MsgIds.INPUT_UP)

func _on_down_pressed() -> void:
	move_pressed.emit(MsgIds.INPUT_DOWN)

func _on_left_pressed() -> void:
	move_pressed.emit(MsgIds.INPUT_LEFT)

func _on_right_pressed() -> void:
	move_pressed.emit(MsgIds.INPUT_RIGHT)
