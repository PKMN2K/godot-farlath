extends SceneTree
const Sizes = preload("res://mte/battle_scale.gd")
const Build = preload("res://mte/independent_build.gd")
const Art = preload("res://mte/independent_art.gd")
const Context = preload("res://mte/context.gd")
var failures := 0

func check(ok: bool, label: String) -> void:
	if not ok:
		failures += 1
		printerr("FAIL ",label)

func _initialize() -> void:
	for pair in [[79,0],[80,1],[179,1],[180,2]]:
		check(Sizes.camera_class(pair[0])==pair[1],"camera threshold")
	for pair in [[0,100],[40,59],[50,67],[81,88],[97,98],[100,100],[200,148]]:
		check(Sizes.adjusted_height(pair[0])==pair[1],"height "+str(pair))
	var cm := {"cm_per_unit":1}
	var body := Vector3(62,81,115)
	var tall := Sizes.resolve(Vector3(181.65,229.6,351.08),{"cm_per_unit":1,"cm_height":200,"cm_adjust_height":130,"camera_class":1},{})
	var small := Sizes.resolve(Vector3(48,47,43),{"cm_per_unit":1,"cm_height":40},{})
	var long := Sizes.resolve(Vector3(216,97,376),cm,{})
	var cat := Sizes.resolve(body,cm,{})
	check(tall["class"]==1 and tall.span==roundi(3.5108*0.65*65536),"native override")
	check(small.span*2<tall.span and long.span>cat.span*2,"relative size")
	check(Sizes.resolve(body,cm,{"battle_size":2}).span==cat.span,"camera independent of scale")
	check(Sizes.resolve(body/100.0,{},{}).span==cat.span,"centimetres and metres")
	check(Sizes.resolve(Vector3(62,81,230),cm,{}).span==cat.span*2 or abs(Sizes.resolve(Vector3(62,81,230),cm,{}).span-cat.span*2)==1,"tail does not shrink body")
	check(Sizes.resolve(Vector3.ONE,{},{"battle_height_cm":200,"battle_adjust_cm":130}).span==roundi(1.3*65536),"manual height")
	check(Sizes.metadata({"extensions":{"MTE_battler_materials":{}}}).cm_per_unit==1,"prior exports")
	check(Sizes.metadata({}).cm_per_unit==100,"glTF metres")
	for bad in [null,123,{"cm_height":-1},{"cm_per_unit":0},{"camera_class":3},{"cm_adjust_height":"123"}]:
		check(Sizes.resolve(body,bad,{}).has("error"),"reject invalid profile")
	var model := {"size":body,"battle_profile":cm}
	var b := Build.new()
	var animated := {"file":"models/duo.glb","animated":true}
	var assets := {
		"species:a":animated,
		"species:b":animated.duplicate(),
		"species:c":{"file":"models/duo.glb","animated":true,"watercolor":false},
		"species:d":{"file":"models/duo.glb"},
		"species:e":{"file":"models/other.glb","animated":true},
	}
	var aliases := {}
	var owners := b._partner_slots(assets,assets.keys(),17,aliases)
	check(owners==["species:a","species:c","species:d","species:e"],"preserve distinct bindings")
	check(aliases["species:a"]==["species:b"] and b.asset_ids["species:b"]==17,"share one animated rig")
	check(b.asset_ids["species:e"]==20,"contiguous partner descriptors")
	check(b._measure("actor:guest",model,{}) and b.battle_profiles.is_empty(),"no trainer changes")
	check(b._measure("species:a",model,{"a":{}}) and b._measure("species:b",model,{"b":{"battle_size":0}}),"forms")
	check(b.battle_profiles.a["class"]==1 and b.battle_profiles.b["class"]==0 and b.battle_profiles.a.span==b.battle_profiles.b.span,"shared geometry, separate forms")
	var args := OS.get_cmdline_user_args()
	if args.size():
		Context.root = args[0]
		var total := 0
		for file in DirAccess.get_files_at(Context.root.path_join("models")):
			if file.get_extension()!="glb": continue
			var art := Art.new()
			var model3d := art.glb_bytes(FileAccess.get_file_as_bytes(Context.root.path_join("models").path_join(file)),null,"",true)
			check(model3d.has("battle_profile"),file+" "+art.error)
			if model3d.has("battle_profile"):
				var entry := Sizes.resolve(model3d.size,model3d.battle_profile,{})
				check(not entry.has("error"),file)
				if not entry.has("error"):
					print("PROFILE ",JSON.stringify([file,model3d.size.x,model3d.size.y,model3d.size.z,entry]))
					total+=1
		check(total>0,"supply model folder")
	print("Battle scale failures = ",failures)
	quit(1 if failures else 0)
