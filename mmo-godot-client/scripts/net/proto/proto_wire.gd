class_name ProtoWire
extends Object

const WT_VARINT := 0
const WT_FIXED64 := 1
const WT_LENGTH := 2
const WT_FIXED32 := 5

static func encode_varint(value: int) -> PackedByteArray:
	var v: int = value
	if v < 0:
		v = v & 0x7FFFFFFFFFFFFFFF
	var out := PackedByteArray()
	while true:
		if (v & ~0x7F) == 0:
			out.append(v & 0xFF)
			break
		out.append((v & 0x7F) | 0x80)
		v = v >> 7
	return out

static func read_varint(buf: PackedByteArray, offset: int) -> Dictionary:
	var result: int = 0
	var shift := 0
	var pos := offset
	while pos < buf.size():
		var b: int = buf[pos]
		pos += 1
		result |= (b & 0x7F) << shift
		if (b & 0x80) == 0:
			return {"value": result, "next": pos}
		shift += 7
		if shift > 63:
			break
	return {"value": 0, "next": buf.size()}

static func read_varint_u64(buf: PackedByteArray, offset: int) -> Dictionary:
	var result: int = 0
	var shift := 0
	var pos := offset
	while pos < buf.size():
		var b: int = buf[pos]
		pos += 1
		result |= (b & 0x7F) << shift
		if (b & 0x80) == 0:
			return {"value": result, "next": pos}
		shift += 7
		if shift > 63:
			break
	return {"value": 0, "next": buf.size()}

static func encode_tag(field_no: int, wire_type: int) -> PackedByteArray:
	return encode_varint((field_no << 3) | wire_type)

static func encode_string_field(field_no: int, text: String) -> PackedByteArray:
	var body := text.to_utf8_buffer()
	var out := PackedByteArray()
	out.append_array(encode_tag(field_no, WT_LENGTH))
	out.append_array(encode_varint(body.size()))
	out.append_array(body)
	return out

static func encode_bytes_field(field_no: int, data: PackedByteArray) -> PackedByteArray:
	var out := PackedByteArray()
	out.append_array(encode_tag(field_no, WT_LENGTH))
	out.append_array(encode_varint(data.size()))
	out.append_array(data)
	return out

static func encode_uint32_field(field_no: int, value: int) -> PackedByteArray:
	var out := PackedByteArray()
	out.append_array(encode_tag(field_no, WT_VARINT))
	out.append_array(encode_varint(value))
	return out

static func encode_uint64_field(field_no: int, value: int) -> PackedByteArray:
	return encode_uint32_field(field_no, value)

static func encode_bool_field(field_no: int, value: bool) -> PackedByteArray:
	return encode_uint32_field(field_no, 1 if value else 0)

static func encode_embedded(field_no: int, msg: PackedByteArray) -> PackedByteArray:
	return encode_bytes_field(field_no, msg)

static func decode_fields(buf: PackedByteArray) -> Dictionary:
	var fields: Dictionary = {}
	var offset := 0
	while offset < buf.size():
		var tag_res := read_varint(buf, offset)
		offset = int(tag_res.next)
		var tag: int = int(tag_res.value)
		var field_no := tag >> 3
		var wire_type := tag & 7
		match wire_type:
			WT_VARINT:
				var vr := read_varint(buf, offset)
				offset = int(vr.next)
				_append_field(fields, field_no, int(vr.value))
			WT_LENGTH:
				var lr := read_varint(buf, offset)
				offset = int(lr.next)
				var length: int = int(lr.value)
				if length < 0 or offset + length > buf.size():
					return fields
				var chunk := buf.slice(offset, offset + length)
				offset += length
				_append_field(fields, field_no, chunk)
			WT_FIXED32:
				if offset + 4 > buf.size():
					return fields
				offset += 4
			WT_FIXED64:
				if offset + 8 > buf.size():
					return fields
				offset += 8
			_:
				return fields
	return fields

static func _append_field(fields: Dictionary, field_no: int, value) -> void:
	if not fields.has(field_no):
		fields[field_no] = value
		return
	var cur = fields[field_no]
	if cur is Array:
		(cur as Array).append(value)
	else:
		fields[field_no] = [cur, value]

static func field_bytes(fields: Dictionary, field_no: int) -> PackedByteArray:
	if not fields.has(field_no):
		return PackedByteArray()
	var v = fields[field_no]
	if v is PackedByteArray:
		return v
	if v is Array and not v.is_empty() and v[0] is PackedByteArray:
		return v[0]
	return PackedByteArray()

static func field_varint(fields: Dictionary, field_no: int, default: int = 0) -> int:
	return field_varint_u32(fields, field_no, default)

static func field_varint_u32(fields: Dictionary, field_no: int, default: int = 0) -> int:
	if not fields.has(field_no):
		return default
	var v = fields[field_no]
	if v is int:
		return clampi(v, 0, 2147483647)
	if v is Array and not v.is_empty() and v[0] is int:
		return clampi(int(v[0]), 0, 2147483647)
	return default

static func field_varint_u64(fields: Dictionary, field_no: int, default: int = 0) -> int:
	if not fields.has(field_no):
		return default
	var v = fields[field_no]
	if v is int:
		return maxi(0, v)
	if v is Array and not v.is_empty() and v[0] is int:
		return maxi(0, int(v[0]))
	return default

static func field_string(fields: Dictionary, field_no: int, default: String = "") -> String:
	var b := field_bytes(fields, field_no)
	if b.is_empty():
		return default
	return b.get_string_from_utf8()

static func field_bool(fields: Dictionary, field_no: int, default: bool = false) -> bool:
	return field_varint(fields, field_no, 0) != 0

static func field_repeated_bytes(fields: Dictionary, field_no: int) -> Array:
	if not fields.has(field_no):
		return []
	var v = fields[field_no]
	if v is PackedByteArray:
		return [v]
	if v is Array:
		return v.duplicate()
	return []

static func decode_packed_varints(chunk: PackedByteArray) -> Array:
	var out: Array = []
	var offset := 0
	while offset < chunk.size():
		var vr := read_varint(chunk, offset)
		offset = int(vr.next)
		out.append(int(vr.value))
	return out

static func field_repeated_varint(fields: Dictionary, field_no: int) -> Array:
	var out: Array = []
	if not fields.has(field_no):
		return out
	var v = fields[field_no]
	if v is PackedByteArray:
		return decode_packed_varints(v)
	if v is int:
		out.append(v)
	elif v is Array:
		for item in v:
			if item is PackedByteArray:
				out.append_array(decode_packed_varints(item))
			else:
				out.append(int(item))
	return out
