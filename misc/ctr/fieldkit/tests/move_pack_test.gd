extends SceneTree
## Optional private fixture: pass the path to the extracted MTE/moves.json.
const Profiles = preload("res://mte/move_profiles.gd")

func _check_battle_fields(packet: PackedByteArray) -> void:
	# Use a synthetic record so the round trip also runs without a game image.
	var data := PackedByteArray()
	data.resize(36)
	data[2] = 1
	data[3] = 73
	data[4] = 95
	data[5] = 15
	data[8] = 4
	data[10] = 30
	data.encode_u16(16, 401)
	data[21] = 2
	data.encode_s8(24, -1)
	data[27] = 20
	data.encode_u16(32, 257)
	var move := Profiles.decode(data, 659, "Test")
	move.presentation = Marshalls.raw_to_base64(packet.compress(FileAccess.COMPRESSION_DEFLATE))
	var path := "user://move-roundtrip-%d.json" % OS.get_process_id()
	var file := FileAccess.open(path, FileAccess.WRITE)
	assert(file != null)
	file.store_string(JSON.stringify({"move_659": move}))
	file.close()
	var imported := Profiles.from_pack(path, {})
	assert(imported.has("move_659"), str(imported.get("error", "")))
	var row: Dictionary = imported.move_659
	assert(row.pp == 15 and row.power == 73 and row.accuracy == 95)
	assert(row.status == "burn" and row.chance == 30 and row.contact)
	var words := []
	Profiles.write(row, func(value): words.append(int(value)))
	assert(words == [401, 659, 0, 0, 0, 4, 257, 0, 0, 1, 2, -1, 20])
	for field in ["pp", "power", "routine", "chance"]:
		var edited := imported.duplicate(true)
		edited.move_659[field] += 1
		assert(Profiles.from_pack(path, edited).has("error"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))

func _initialize() -> void:
	var allowed := 0
	for id in range(622, 729):
		var expected := (id >= 659 and id <= 694) or (id >= 704 and id <= 718) or (id >= 720 and id <= 722)
		assert(Profiles.valid({"serial":id}) == expected)
		if expected: allowed += 1
	assert(allowed == 54)
	var packet := PackedByteArray()
	packet.resize(32820)
	packet.encode_u32(0, 0x3158464d)
	packet.encode_u32(4, 60)
	packet.encode_u32(8, 1)
	packet.encode_u32(24, 20)
	packet.encode_u16(32802, 30)
	assert(Profiles.valid_presentation(packet))
	_check_battle_fields(packet)
	for offset in [0,4,8,12,16,20,24,28,32800,32804,32808]:
		var broken := packet.duplicate()
		broken.encode_u32(offset, 0xffffffff)
		assert(not Profiles.valid_presentation(broken))
	var args := OS.get_cmdline_user_args()
	if args.size():
		var rows := Profiles.from_pack(args[0], {})
		assert(rows.size() == 54, str(rows.get("error","")))
		for id in range(622, 729):
			assert(Profiles.valid({"serial":id}) == rows.has("move_%03d" % id))
		assert(Profiles.from_pack(args[0], rows) == rows)
		assert(Profiles.from_pack(args[0], {"other":{"serial":662}}).has("error"))
		assert(Profiles.from_pack(args[0], {"move_662":{"serial":0}}).has("error"))
		print("Verified 54 imported moves and both conflict guards.")
	print("Move ID and animation validation passed.")
	quit()
