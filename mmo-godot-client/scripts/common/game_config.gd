class_name GameConfig
extends RefCounted

## Default: direct TCP + Protobuf (no ws_gateway).
var use_tcp := true
var tcp_host: String = "127.0.0.1"
var tcp_port: int = 5000
var wss_url: String = MsgIds.DEFAULT_WSS_URL
var account: String = "test"
var password: String = "123456"

const _PATH := "user://mmo_client.cfg"

func load_from_disk() -> void:
	var cfg := ConfigFile.new()
	if cfg.load(_PATH) != OK:
		return
	# 默认 TCP 直连，避免 WebSocket 网关未连上 5000 时出现假断线
	use_tcp = bool(cfg.get_value("net", "use_tcp", true))
	tcp_host = str(cfg.get_value("net", "tcp_host", tcp_host))
	tcp_port = int(cfg.get_value("net", "tcp_port", tcp_port))
	wss_url = str(cfg.get_value("net", "wss_url", wss_url))
	account = str(cfg.get_value("auth", "account", account))
	password = str(cfg.get_value("auth", "password", password))

func save_login(acc: String, pwd: String) -> void:
	account = acc
	password = pwd
	var cfg := ConfigFile.new()
	cfg.set_value("net", "use_tcp", use_tcp)
	cfg.set_value("net", "tcp_host", tcp_host)
	cfg.set_value("net", "tcp_port", tcp_port)
	cfg.set_value("net", "wss_url", wss_url)
	cfg.set_value("auth", "account", account)
	cfg.set_value("auth", "password", password)
	cfg.save(_PATH)

func normalize_wss_url(raw: String) -> String:
	var u := raw.strip_edges()
	if u.ends_with("/ws"):
		u = u.substr(0, u.length() - 3)
	while u.ends_with("/"):
		u = u.substr(0, u.length() - 1)
	return u

func connection_label() -> String:
	if use_tcp:
		return "%s:%d (TCP+Protobuf)" % [tcp_host, tcp_port]
	return "%s (WebSocket JSON)" % normalize_wss_url(wss_url)
