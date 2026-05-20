class_name TcpTransport
extends RefCounted

var connected := false
var _peer: StreamPeerTCP = StreamPeerTCP.new()
var _rx := PackedByteArray()
var _inbox: Array = []

func connect_tcp(host: String, port: int) -> bool:
	_rx.clear()
	_inbox.clear()
	connected = false
	_peer = StreamPeerTCP.new()
	var err := _peer.connect_to_host(host, port)
	return err == OK

func disconnect_tcp() -> void:
	if _peer.get_status() != StreamPeerTCP.STATUS_NONE:
		_peer.disconnect_from_host()
	connected = false
	_rx.clear()
	_inbox.clear()

func is_link_up() -> bool:
	return _peer.get_status() == StreamPeerTCP.STATUS_CONNECTED

func is_connect_failed() -> bool:
	return _peer.get_status() == StreamPeerTCP.STATUS_ERROR

func poll() -> void:
	_peer.poll()
	var status := _peer.get_status()
	connected = status == StreamPeerTCP.STATUS_CONNECTED
	if not connected:
		return
	var avail := _peer.get_available_bytes()
	if avail > 0:
		var data: Array = _peer.get_data(avail)
		if data[0] == OK:
			_rx.append_array(data[1])
	while true:
		var res := PacketCodec.try_decode(_rx)
		_rx = res.rest
		for pkt in res.packets:
			_inbox.append(pkt)
		if res.packets.is_empty():
			break

func drain_envelopes() -> Array:
	var out := _inbox.duplicate()
	_inbox.clear()
	return out

func send_packet(packet: PackedByteArray) -> bool:
	if not connected:
		return false
	var err := _peer.put_data(packet)
	return err == OK
