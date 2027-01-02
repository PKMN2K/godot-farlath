extends SceneTree
const Build = preload("res://mte/independent_build.gd")
const Zones = preload("res://mte/zone_data.gd")
var errors := 0

func check(ok: bool, label: String):
	if not ok:
		printerr(label)
		errors += 1

# Compile a one-event fixture through the real event writer. Check the
# words next to the event text rather than assuming a fixed map header.
func written(maps: Dictionary, assets: Dictionary, link: bool, expected: Array) -> void:
	var build := Build.new()
	build.map_indices = {"a":0,"b":1}
	var row: Dictionary = maps.a
	row.name = "Room"
	row.spawn = [5.5,5.5]
	row.events[0].id = "Gate"
	row.events[0].name = "Gate"
	row.events[0].layer = "deck"
	check(build._map(row,[],[],[],"a",maps,assets),build.error)
	check(build.stair_links==link,"runtime selection")
	var bytes := build.buffer.data_array
	# Gate and its terminator take eight bytes, empty text takes four,
	# then a zero encounter count. The last three event words precede them.
	var offset := bytes.size()-16-12
	var words := [bytes.decode_u32(offset),bytes.decode_u32(offset+4),bytes.decode_u32(offset+8)]
	check(words==expected,"compiled approaches, layer and range "+str(words))

func _initialize():
	var up := {"kind":"warp","map":"b","at":[5.5,4.5],"target":[5.5,5.5],"zone":[5,4,6,5]}
	var down := up.duplicate(true)
	down.map = "a"
	var a := {"bounds":[4,3,7,6],"world":{"indoor":true},"events":[up],"rooms":{"tiles":["...","ouo","ooo"]}}
	var b := a.duplicate(true)
	b.events = [down]
	b.rooms.tiles[1] = "ovo"
	var maps := {"a":a,"b":b}
	check(Zones.stair_link(maps,"a",up,{})==[0,0],"painted pair")
	check(Zones.door_flags(maps,"a",up)==0,"no front door")
	written(maps,{},true,[0,0,1024|Zones.STAIR_LINK])
	down.target[1] = 4.5
	check(Zones.stair_link(maps,"a",up,{}).is_empty(),"unsafe return")
	down.target[1] = 5.5
	down.zone[2] = 7
	check(Zones.stair_link(maps,"a",up,{}).is_empty(),"wide")
	down.zone[2] = 6
	down.transition = "warp"
	check(Zones.stair_link(maps,"a",up,{}).is_empty(),"explicit warp")
	written(maps,{},false,[0,0,1024])
	down.erase("transition")
	b.events = []
	check(Zones.stair_link(maps,"a",up,{}).is_empty(),"one way")
	b.events = [down]
	a.erase("rooms")
	b.erase("rooms")
	var assets := {"prop:44":{"label":"Test Stair runner","footprint":[1,2,false]},
		"prop:45":{"label":"Stairs up","footprint":[2,2,true]},
		"prop:46":{"label":"Downstairs","footprint":[2,2,true]}}
	check(Zones.stair_link(maps,"a",up,assets).is_empty(),"ordinary indoor portal")
	a.scenery = [[5,4,44]]
	b.scenery = [[5,4,44]]
	check(Zones.stair_link(maps,"a",up,assets).is_empty(),"floor covering alone")
	a.scenery.append([6,4,45])
	b.scenery.append([6,4,46])
	check(Zones.stair_link(maps,"a",up,assets)==[1,3],"right")
	written(maps,assets,true,[1,3,1024|Zones.STAIR_LINK])
	a.scenery[1][0] = 3
	b.scenery[1][0] = 3
	check(Zones.stair_link(maps,"b",down,assets)==[4,2],"left return")
	b.world.indoor = false
	check(Zones.stair_link(maps,"a",up,assets).is_empty(),"outdoor link")
	print("Stair link failures: ",errors)
	quit(int(errors!=0))
