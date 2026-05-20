class_name JsonWsTransport
extends RefCounted

var connected := false
var _ws: WebSocketPeer = WebSocketPeer.new()
var _inbox: Array[String] = []
var _url := ""

func connect_url(url: String) -> bool:
	_url = url
	var err := _ws.connect_to_url(url)
	if err != OK:
		push_error("WebSocket connect failed: %s" % err)
		return false
	return true

func disconnect_ws() -> void:
	_ws.close()
	connected = false
	_inbox.clear()

func is_link_up() -> bool:
	return connected

func get_ready_state() -> int:
	return _ws.get_ready_state()

func poll() -> void:
	_ws.poll()
	var state := _ws.get_ready_state()
	if state == WebSocketPeer.STATE_OPEN:
		if not connected:
			connected = true
	elif state == WebSocketPeer.STATE_CLOSED:
		if connected:
			connected = false
	while _ws.get_available_packet_count() > 0:
		var pkt: PackedByteArray = _ws.get_packet()
		_inbox.append(pkt.get_string_from_utf8())

func drain_json() -> Array[String]:
	var out := _inbox.duplicate()
	_inbox.clear()
	return out

func send_json(obj: Dictionary) -> bool:
	if not connected:
		return false
	var text := JSON.stringify(obj)
	var err := _ws.send_text(text)
	return err == OK
