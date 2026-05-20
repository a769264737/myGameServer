extends Control
class_name LoginPanel

signal connect_pressed
signal login_pressed

@onready var _use_tcp: CheckBox = %UseTcpCheck
@onready var _tcp_host: LineEdit = %TcpHostEdit
@onready var _tcp_port: LineEdit = %TcpPortEdit
@onready var _wss_url: LineEdit = %WssEdit
@onready var _account: LineEdit = %AccountEdit
@onready var _password: LineEdit = %PasswordEdit
@onready var _status: Label = %StatusLabel
@onready var _ws_row: HBoxContainer = %WsRow

func _ready() -> void:
	_use_tcp.toggled.connect(_on_tcp_toggled)
	_on_tcp_toggled(_use_tcp.button_pressed)

func apply_config(cfg: GameConfig) -> void:
	_use_tcp.button_pressed = cfg.use_tcp
	_tcp_host.text = cfg.tcp_host
	_tcp_port.text = str(cfg.tcp_port)
	_wss_url.text = cfg.wss_url
	_account.text = cfg.account
	_password.text = cfg.password
	_on_tcp_toggled(cfg.use_tcp)

func write_back(cfg: GameConfig) -> void:
	cfg.use_tcp = _use_tcp.button_pressed
	cfg.tcp_host = _tcp_host.text.strip_edges()
	cfg.tcp_port = int(_tcp_port.text) if _tcp_port.text.is_valid_int() else 5000
	cfg.wss_url = cfg.normalize_wss_url(_wss_url.text)
	cfg.account = _account.text
	cfg.password = _password.text

func set_status(text: String) -> void:
	_status.text = text

func _on_tcp_toggled(on: bool) -> void:
	_ws_row.visible = not on
	_tcp_host.editable = on
	_tcp_port.editable = on

func _on_connect_btn_pressed() -> void:
	connect_pressed.emit()

func _on_login_btn_pressed() -> void:
	login_pressed.emit()
