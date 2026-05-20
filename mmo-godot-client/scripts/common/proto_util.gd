class_name ProtoUtil
extends Object

static func user_id_key(value) -> String:
	if value == null:
		return ""
	if typeof(value) == TYPE_STRING:
		return str(value).strip_edges()
	return str(value)

static func same_user_id(a, b) -> bool:
	var ak := user_id_key(a)
	var bk := user_id_key(b)
	return ak != "" and ak == bk

static func proto_bool(value) -> bool:
	if value == null:
		return false
	match typeof(value):
		TYPE_BOOL:
			return value
		TYPE_INT:
			return value != 0
		TYPE_FLOAT:
			return value != 0.0
		TYPE_STRING:
			var s := str(value).strip_edges().to_lower()
			return s == "true" or s == "1" or s == "yes"
		_:
			return false
