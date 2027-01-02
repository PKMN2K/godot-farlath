extends SceneTree
## Standalone MTB1 importer, editor preview and binary vertex regression.
const Art = preload("res://mte/independent_art.gd")
const Build = preload("res://mte/independent_build.gd")
const Context = preload("res://mte/context.gd")
const Preview = preload("res://mte/zone_preview.gd")
var failures := 0

func check(ok: bool, label: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ", label)

func fixture(role: int, first: float, last: float, x := 0.0, u := 0.1) -> Dictionary:
	var stream := StreamPeerBuffer.new()
	stream.big_endian = true
	stream.put_data("MTB1".to_ascii_buffer())
	stream.put_u16(64)
	stream.put_u16(1)
	var pixels := PackedByteArray()
	pixels.resize(64 * 64 * 4)
	pixels.fill(255)
	stream.put_data(pixels)
	stream.put_u16(4)
	stream.put_data("Test".to_ascii_buffer())
	for v in [role, 1, 1, 0]:
		stream.put_u8(v)
	stream.put_u16(1)
	for v in [x,first,0,u,0.1, 1,0,0,0.8,0.1, 0,last,1,0.1,0.8, 1]:
		stream.put_float(v)
	var hash := HashingContext.new()
	hash.start(HashingContext.HASH_SHA256)
	hash.update(stream.data_array)
	stream.put_data(hash.finish())
	hash.start(HashingContext.HASH_SHA256)
	hash.update(stream.data_array)
	var path := "models/" + hash.finish().hex_encode() + ".mtetiles"
	var file := FileAccess.open(Context.root.path_join(path), FileAccess.WRITE)
	file.store_buffer(stream.data_array)
	file.close()
	var result := Art.new().kit(path)
	DirAccess.remove_absolute(Context.root.path_join(path))
	return result

func _initialize() -> void:
	var previous := Context.root
	Context.root = "user://recess-" + Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(Context.root.path_join("models"))
	check(fixture(8,0,0).has("all"),"flat terrain")
	check(fixture(0,0,24).has("all"),"legacy height range")
	check(fixture(8,-0.5,0).is_empty(),"negative terrain")
	check(fixture(0,-24,1).is_empty(),"vertical span")
	check(fixture(0,-25,0).is_empty(),"depth")
	check(fixture(0,0,0,-0.5).is_empty(),"negative X")
	check(fixture(0,0,0,0,-0.1).is_empty(),"negative UV")
	check(fixture(0,NAN,0).is_empty(),"non-finite coordinate")
	var kit := fixture(0,-0.5,0.25)
	check(kit.has("all"),"recessed object")
	if kit.has("all"):
		var entry: Dictionary = kit.all[0]
		check(entry.size.y == 0.75 and entry.faces[1] == -0.5,"import extents")
		var preview := Preview.new()
		var mesh := preview._asset(entry,false,1.0)
		check(mesh.get_aabb().position.y == -0.5,"preview keeps depth")
		preview.camera.free()
		preview.surface.free()
		preview.markers.free()
		preview.walls.free()
		preview.free()
		var build := Build.new()
		check(build._sprite(entry,false,false,true,-1,false,0,true),"serialize")
		check(build.buffer.data_array.decode_s16(18) == -512,"signed vertical position")
	DirAccess.remove_absolute(Context.root.path_join("models"))
	DirAccess.remove_absolute(Context.root)
	Context.root = previous
	print("Recessed brush failures: ", failures)
	quit(1 if failures else 0)
