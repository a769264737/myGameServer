class_name PacketCodec
extends Object

const MAX_PACKET := ProtoMessages.MAX_PACKET

static func _encode_u32_be(buf: PackedByteArray, offset: int, value: int) -> void:
	buf[offset] = (value >> 24) & 0xFF
	buf[offset + 1] = (value >> 16) & 0xFF
	buf[offset + 2] = (value >> 8) & 0xFF
	buf[offset + 3] = value & 0xFF

static func _decode_u32_be(buf: PackedByteArray, offset: int) -> int:
	return (buf[offset] << 24) | (buf[offset + 1] << 16) | (buf[offset + 2] << 8) | buf[offset + 3]

static func wrap_envelope(msg_id: int, payload: PackedByteArray) -> PackedByteArray:
	var body := ProtoMessages.encode_envelope(msg_id, payload)
	var out := PackedByteArray()
	out.resize(4 + body.size())
	_encode_u32_be(out, 0, body.size())
	for i in range(body.size()):
		out[4 + i] = body[i]
	return out

static func try_decode(buffer: PackedByteArray) -> Dictionary:
	var packets: Array = []
	var offset := 0
	while buffer.size() - offset >= 4:
		var body_len := _decode_u32_be(buffer, offset)
		if body_len > MAX_PACKET or body_len < 0:
			break
		if buffer.size() - offset < 4 + body_len:
			break
		packets.append(buffer.slice(offset + 4, offset + 4 + body_len))
		offset += 4 + body_len
	var rest := buffer.slice(offset) if offset < buffer.size() else PackedByteArray()
	return {"packets": packets, "rest": rest}
