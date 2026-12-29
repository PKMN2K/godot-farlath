extends SceneTree
## Synthetic packet checks. Optionally pass a private project root with
## regenerated GLBs in models/ to exercise both storage modes.
const Art = preload("res://mte/independent_art.gd")
const Materials = preload("res://mte/battler_materials.gd")
const Build = preload("res://mte/independent_build.gd")
const Context = preload("res://mte/context.gd")
var failures := 0

func check(ok: bool, label: String) -> bool:
	if not ok:
		failures+=1
		printerr("FAIL ",label)
	return ok

func fixture() -> PackedByteArray:
	var b := PackedByteArray()
	b.resize(600)
	var header := [Materials.MAGIC,600,344,3,1,1,1,320]
	for i in header.size(): b.encode_u32(i*4,header[i])
	b.encode_u32(32,3)
	b.encode_u32(48,1)
	for bank in 2:
		var at := 248+16*bank
		b.encode_u32(at,8)
		b.encode_u32(at+4,8)
		b.encode_u32(at+8,4)
		b.encode_u32(at+12,128*bank)
	b.encode_u32(280,9)
	b.encode_u32(288,3)
	b.encode_float(304,0.5)
	return b

func synthetic() -> void:
	# Two coincident leaves must keep opposing normals even across a UV seam.
	var leaf := PackedFloat32Array([0,0,0,0,0, 0,0,1,1,0, 1,0,0,0,1, 1,
			0,0,0,1,1, 1,0,0,0,0, 0,0,1,0,1, 1])
	var normals := Art.object_normals(leaf)
	check(normals.size()==6,"one normal per corner")
	for i in normals.size():
		check(normals[i]==Art.pack_normal(Vector3.UP if i<3 else Vector3.DOWN),"leaf orientation")
	var counts := PackedInt32Array([3])
	var b := fixture()
	check(Materials.validate(b,counts)==128,"one active palette")
	check(Materials.extract(PackedByteArray(),{},[]).is_empty(),"legacy GLB")
	check(Materials.validate(b,PackedInt32Array([6]))<0,"mesh size mismatch")
	for at in [0,4,8,12,16,20,24,28,32,48,248,276,280,284,288,292,304]:
		var copy := b.duplicate()
		copy.encode_u32(at,0xffffffff)
		check(Materials.validate(copy,counts)<0,"bad packet at "+str(at))
	var toggles := b.duplicate()
	toggles.encode_u32(284,3)
	check(Materials.validate(toggles,counts)<0,"legacy packet with visibility")
	toggles.encode_u32(0,Materials.WITH_VISIBILITY)
	toggles.encode_u32(36,Materials.HIDDEN)
	check(Materials.validate(toggles,counts)<0,"non-binary visibility")
	toggles.encode_float(304,1.0)
	check(Materials.validate(toggles,counts)==128,"one visible key")
	check(Materials.portrait_mask(toggles,0),"hidden default expression")
	toggles.encode_u32(284,4)
	check(Materials.validate(toggles,counts)<0,"missing visibility surface")
	var mapped := b.duplicate()
	mapped.encode_u32(36,Materials.BIND_NORMAL)
	check(Materials.validate(mapped,counts)<0,"normal map missing")
	mapped.encode_u32(96,1)
	check(Materials.validate(mapped,counts)<0,"unsupported normal format")
	for bank in 2:
		mapped.encode_u32(256+bank*16,0)
		mapped.encode_u32(260+bank*16,0)
	check(Materials.validate(mapped,counts)==256,"normal on unit 2")
	var lit := mapped.duplicate()
	lit.encode_u32(36,Materials.BIND_NORMAL|Materials.REFLECTION)
	check(Materials.validate(lit,counts)<0,"missing response tables")
	lit.resize(600+Materials.TABLE_BYTES)
	lit.encode_u32(4,lit.size())
	check(Materials.validate(lit,counts)<0,"image overlaps the table data")
	for bank in 2:
		lit.encode_u32(260+bank*16,Materials.TABLE_BYTES)
	check(Materials.validate(lit,counts)==256+Materials.TABLE_BYTES,"separate lookup and image data")
	lit.encode_u32(344,0x1000000)
	check(Materials.validate(lit,counts)<0,"response entries must fit in 24 bits")
	lit.encode_u32(344,0)
	lit.encode_u32(136,15<<16)
	check(Materials.validate(lit,counts)<0,"intermediate alpha is active on opaque surfaces")
	mapped.encode_u32(36,Materials.BIND_NORMAL|Materials.HIDDEN)
	check(Materials.validate(mapped,counts)<0,"legacy packet does not use hidden flags")
	mapped.encode_u32(0,Materials.WITH_VISIBILITY)
	check(Materials.validate(mapped,counts)==256 and Materials.portrait_mask(mapped,0),"mapped surface can be hidden")
	mapped.encode_u32(36,Materials.BIND_NORMAL|1)
	check(Materials.validate(mapped,counts)<0,"effect and normal conflict")
	var animation := Animation.new()
	animation.length=2.0/30
	var actions := {9:{"animation":animation}}
	check(Materials.timing(b,actions),"matching action")
	animation.length=0.5
	check(not Materials.timing(b,actions),"mismatched action")
	check(not Materials.timing(b,{}),"missing action")
	b.encode_u32(280,8)
	check(Materials.timing(b,{}),"archived transformation")
	b.encode_u32(36,1)
	b.encode_u32(44,0xff78ff21)
	check(Materials.portrait_mask(b,0),"no stencil volume in portrait")
	b.encode_u32(128,7)
	check(Materials.validate(b,counts)<0,"invalid texture stage")

func compile_model(name: String, inline_data: bool) -> Dictionary:
	var key := "species:check"
	var data := {"assets":{key:{"file":"models/"+name,"animated":true}}}
	var build := Build.new()
	build.asset_ids[key]=12
	build.buffer=StreamPeerBuffer.new()
	build.large=Build.Large.new()
	build.large.inline_data=inline_data
	var folder := OS.get_user_data_dir().path_join("packet-"+str(OS.get_process_id()))
	DirAccess.make_dir_recursive_absolute(folder)
	if not check(build.large.begin(folder,"",Callable()),build.large.error): return {}
	var result := {}
	if check(build._partners(data,[key],{"check":{}}),name+" "+build.error):
		var desc := build.buffer.data_array
		var glb := FileAccess.get_file_as_bytes(Context.root.path_join("models").path_join(name))
		var doc: Dictionary = JSON.parse_string(glb.slice(20,20+glb.decode_u32(12)).get_string_from_utf8())
		var expected := 7 if doc.get("extensions",{}).has("KHR_materials_variants") else 3
		check(desc.decode_u32(20)==expected and desc.decode_u32(24)>=32 and desc.decode_u32(28)==12,name+" material descriptor")
		var tag := desc.decode_u32(36)
		var clips := tag & ~(Build.Rig.MOUTH_SOCKET | Build.Rig.CONTACT_SOCKET)
		var offset := 40
		for flag in [Build.Rig.MOUTH_SOCKET,Build.Rig.CONTACT_SOCKET]:
			if tag & flag: offset+=16
		check(clips>=1 and clips<=18 and desc.size()==offset+8*clips,name+" clip count and socket layout")
		build.large.file.close()
		var stream := FileAccess.get_file_as_bytes(build.large.root.path_join("stream.bin"))
		if not inline_data: stream=stream.slice(20)
		check(stream.size()==build.large.size,name+" stream length")
		check(build.battle_profiles.has("check"),name+" battle measurement")
		result={"descriptor":desc,"clips":clips,"stream":stream,"profile":build.battle_profiles.get("check",{})}
	DirAccess.remove_absolute(build.large.root.path_join("stream.bin"))
	DirAccess.remove_absolute(build.large.root)
	DirAccess.remove_absolute(folder)
	return result

func _initialize() -> void:
	synthetic()
	var args := OS.get_cmdline_user_args()
	var total := 0
	var clips := 0
	var bytes := 0
	if not args.is_empty():
		Context.root=args[0]
		var names := DirAccess.get_files_at(Context.root.path_join("models"))
		var shard := int(args[1]) if args.size()>1 else 0
		var shards := maxi(1,int(args[2])) if args.size()>2 else 1
		for i in names.size():
			var name := names[i]
			if i%shards!=shard or name.get_extension().to_lower()!="glb": continue
			var standard := compile_model(name,true)
			if standard.is_empty(): continue
			check(standard==compile_model(name,false),name+" storage parity")
			total+=1
			clips+=standard.clips
			bytes+=standard.stream.size()
		check(total>0,"no regenerated GLBs found")
	print("Battler materials • models = ",total," clips = ",clips," bytes = ",bytes," failures = ",failures)
	quit(1 if failures else 0)
