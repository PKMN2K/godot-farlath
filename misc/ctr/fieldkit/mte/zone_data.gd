extends RefCounted
## Logical places group physical maps. Never change table order or reuse an
## existing event index when adding doors (party saves refer to both).
const Rules = preload("pokemon_rules.gd")
const Document = preload("res://addons/map_painter/document.gd")
const Brush = preload("res://addons/map_painter/brush.gd")
const Rooms = preload("res://addons/map_painter/room_plan.gd")
const MAX_MAPS := 4096
const PAGE_SIZE := 64
const LIGHT := ["Daylight","Sunset","Moonlight","Cavern","Warm interior"]
const CAMERA := ["Standard","Close","High","Overhead"]
const BATTLE := ["Meadow","Beach","Cavern","Indoor","Snowfield"]
# Wire order matches MoveEnvironment in the standalone map reader.
const MOVE_ENVIRONMENTS := ["Automatic","Plain or building","Grass or forest","Sand or rock",
	"Cave","Water","Snow","Ice cave","Volcano","Burial ground","Sky or Sky Pillar","Space","Marsh","Encore (special)"]
const ACTION := ["None","Show message","Heal party","Heal and show message"]
# Wire order matches curves[] in standalone/encounters.h.
const CURVES := [
	"Grass  ·  +3 every step, max 13%, 2 safe steps",
	"Deep grass  ·  +3 every step, max 13%, 1 safe step",
	"Cave  ·  +2 every 18 steps, max 7%, 8 safe steps",
	"Trail  ·  +2 every 10 steps, max 11%, 4 safe steps",
	"Surf  ·  +1 every 12 steps, max 7%, 3 safe steps"
]
const DEFAULT := {"group":"","indoor":false,"light":0,"camera":0,"battle":0,"cycle":true,"surf":true,
	"run":true,"fly":false,"landing":false,"escape":false,"return_map":"","x":50,"y":50,
	"entry":0,"exit":0,"entry_text":"","exit_text":"","rate":20,
	"adaptive":false,"grass_curve":0,"cave_curve":2,"surf_curve":4,"horde_rate":10,"move_environment":0}
const LIMITS := {"x":100,"y":100,"entry":3,"exit":3,"rate":100,"horde_rate":100,
	"grass_curve":4,"cave_curve":4,"surf_curve":4,"light":4,"camera":3,"battle":4,
	"move_environment":13}
const FLAGS := ["indoor","cycle","surf","run","fly","landing","escape"]

static func properties(row: Dictionary, index: int) -> Dictionary:
	var settings := DEFAULT.duplicate()
	settings.x = 8+(index%8)*12
	settings.y = 8+((index%PAGE_SIZE)/8)*12
	settings.merge(row.get("world",{}),true)
	return settings

static func validate(value, maps: Dictionary) -> String:
	if not value is Dictionary:
		return "Invalid map properties."
	for key in value:
		if not DEFAULT.has(key):
			return "Unknown map property "+key
		var v = value[key]
		if key in LIMITS:
			if not Rules.whole(v,0,LIMITS[key]):
				return "Check "+key+" in Map Properties."
		elif key in FLAGS or key=="adaptive":
			if not v is bool:
				return "Invalid permission "+key
		elif not v is String or v.length()>(240 if key.ends_with("_text") else 63):
			return "Check the text for "+key
	if value.get("return_map","") and not maps.has(value.return_map):
		return "Select an existing Escape Rope destination."
	for key in ["entry","exit"]:
		if int(value.get(key,0))%2 and value.get(key+"_text","").strip_edges().is_empty():
			return "Enter a message for the "+key+" event."
	return ""

# The fixed-rate encoding remains 0..100. Adaptive maps set bit 7, use
# the low seven bits for mixed land hordes and three bits per curve.
static func encounter_word(p: Dictionary) -> int:
	if not p.adaptive: return int(p.rate)
	return 128 | int(p.horde_rate) | (int(p.grass_curve)<<8) | (int(p.cave_curve)<<11) | (int(p.surf_curve)<<14)

static func write(out: StreamPeerBuffer, row: Dictionary, indices: Dictionary, index: int, home: int, put_text: Callable) -> void:
	var p := properties(row,index)
	var flags := 0
	for i in FLAGS.size():
		if p[FLAGS[i]]:
			flags |= 1<<i
	# Keep legacy backdrop IDs byte-for-byte when no override is selected.
	var battle := int(p.battle) | (int(p.move_environment)<<8)
	for n in [flags,p.light,p.camera,battle,p.x,p.y,encounter_word(p),p.entry,p.exit,indices[p.return_map] if p.return_map else home]:
		out.put_u32(int(n))
	for key in ["group","entry_text","exit_text"]:
		put_text.call(p[key])

static func set_environment(row: Dictionary, mode: int) -> void:
	if mode==0: return
	var cave := mode==2
	row.world.merge({"indoor":true,"cycle":false,"surf":cave,"light":3 if cave else 4,
		"escape":cave,"battle":2 if cave else 3},true)
	var dims := Brush.bounds(row).size
	row.rooms = Rooms.make(dims,mode)
	row.paint = {"ground":[]}
	for y in dims.y: row.paint.ground.append("c".repeat(dims.x))

static func create(maps: Dictionary, title: String, width: int, height: int, group: String, indoor: bool, environment := 0) -> String:
	if maps.size()>=MAX_MAPS or title.strip_edges().is_empty() or title.length()>63 or width<4 or height<4 or width>256 or height>256:
		return ""
	var n := 1
	while maps.has("zone_"+str(n)):
		n += 1
	var id := "zone_"+str(n)
	var row := Brush.make_map(title.strip_edges(),width,height,0,[])
	row.world = {"adaptive":true,"group":group,"indoor":indoor,"cycle":not indoor,"surf":not indoor,"light":4 if indoor else 0,"battle":3 if indoor else 0}
	set_environment(row,environment if environment else int(indoor))
	maps[id] = row
	return id

# Bits in the existing event range, shared by resident and streamed worlds.
const SINGLE_DOOR := 8192
const NORTH_MAT := 16384 # Earlier projects put the inside landing below the mat.

static func _front_pair(a: Dictionary, b: Dictionary) -> bool:
	var first: Dictionary = a.get("world",{})
	var second: Dictionary = b.get("world",{})
	if first.get("indoor",false)==second.get("indoor",false): return false
	for row in [a,b]:
		var props: Dictionary = row.get("world",{})
		if props.get("escape",false) or props.get("light",0)==3 or props.get("battle",0)==2 or row.get("rooms",{}).get("mode",0)==2:
			return false
	return true

static func _single(row: Dictionary, e: Dictionary) -> bool:
	if e.kind!="warp" or e.get("transition","auto")!="auto": return false
	var at := Vector2i(floori(e.at[0]),floori(e.at[1]))
	if row.has("rooms") and Rooms.tile(row.rooms,at-Vector2i(row.bounds[0],row.bounds[1])) in ["u","v"]: return false
	if not e.has("zone"): return true
	var z: Array = e.zone
	return Vector2i(ceili(z[0]-.5),ceili(z[1]-.5))==at and Vector2i(ceili(z[2]-.5),ceili(z[3]-.5))==at+Vector2i.ONE

static func _landing(e: Dictionary, other: Dictionary) -> int:
	if floori(e.target[0])!=floori(other.at[0]): return 0
	return floori(e.target[1])-floori(other.at[1])

# Discover existing paired entrances without relying on names, event numbers,
# the order of maps, or a particular project. Never tag a one-way teleport.
static func door_flags(maps: Dictionary, id: String, e: Dictionary) -> int:
	var a: Dictionary = maps[id]
	var b: Dictionary = maps[e.map]
	if not _front_pair(a,b) or not _single(a,e): return 0
	for other in b.events:
		if other.get("map","")!=id or not _single(b,other): continue
		var outside: bool = not a.get("world",{}).get("indoor",false)
		var street := _landing(other,e) if outside else _landing(e,other)
		var floor_side := _landing(e,other) if outside else _landing(other,e)
		if street==1 and abs(floor_side)==1:
			return SINGLE_DOOR | (NORTH_MAT if floor_side==1 else 0)
	return 0

# 257 is a rectangular warp. A paired stair uses 258 and stores the
# approach on this floor and the destination in the two unused sight words.
const STAIR_LINK := 258
const STRAIGHT := 0
const UP_EAST := 1
const UP_WEST := 2
const DOWN_EAST := 3
const DOWN_WEST := 4

static func _stair_at(row: Dictionary, e: Dictionary, assets: Dictionary) -> Vector2i:
	if e.kind!="warp" or e.get("transition","auto")!="auto" or not row.get("world",{}).get("indoor",false):
		return Vector2i.ZERO
	var at := Vector2i(floori(e.at[0]),floori(e.at[1]))
	if e.has("zone"):
		var z: Array = e.zone
		if Vector2i(ceili(z[0]-.5),ceili(z[1]-.5))!=at or Vector2i(ceili(z[2]-.5),ceili(z[3]-.5))!=at+Vector2i.ONE:
			return Vector2i.ZERO
	if row.has("rooms"):
		var tile := Rooms.tile(row.rooms,at-Vector2i(row.bounds[0],row.bounds[1]))
		if tile in ["u","v"]:
			return Vector2i(1 if tile=="u" else -1,STRAIGHT)
	# Earlier custom interiors use a runner and a separate, solid flight.
	# Require both adjoining parts. A decorative rug alone is not a stair.
	var runner := false
	var flight := Vector2i.ZERO
	for obj in row.get("scenery",[]):
		if int(obj[1])!=at.y: continue
		var ref: Dictionary = assets.get("prop:"+str(int(obj[2])),{})
		var name := str(ref.get("label","")).to_lower()
		var dims: Array = ref.get("footprint",[])
		if dims.size()<3: continue
		if int(obj[0])==at.x and not dims[2] and "stair runner" in name:
			runner = true
		if not dims[2]: continue
		var east := int(obj[0])==at.x+1
		if not east and int(obj[0])+int(dims[0])!=at.x: continue
		if "stairs up" in name:
			flight = Vector2i(1,UP_EAST if east else UP_WEST)
		elif "downstairs" in name or "stairs down" in name:
			flight = Vector2i(-1,DOWN_EAST if east else DOWN_WEST)
	return flight if runner else Vector2i.ZERO

static func stair_link(maps: Dictionary, id: String, e: Dictionary, assets: Dictionary) -> Array:
	if e.kind!="warp" or e.map==id: return []
	var source := _stair_at(maps[id],e,assets)
	if source.x==0: return []
	var dest: Dictionary = maps[e.map]
	for back in dest.events:
		if back.kind!="warp" or back.map!=id or _landing(e,back)!=1 or _landing(back,e)!=1: continue
		var other := _stair_at(dest,back,assets)
		if other.x==-source.x:
			return [source.y,other.y]
	return []

static func connect_pair(maps: Dictionary, a: String, ap: Vector2i, b: String, bp: Vector2i) -> String:
	if not maps.has(a) or not maps.has(b) or a==b:
		return "Choose two different maps."
	var doors := []
	var landings := []
	var front := _front_pair(maps[a],maps[b])
	for pair in [[a,ap],[b,bp]]:
		var plan: Dictionary = maps[pair[0]].get("rooms",{})
		if plan and Rooms.tile(plan,pair[1]) in ["u","v"]: front = false
	for pair in [[a,ap],[b,bp]]:
		var row: Dictionary = maps[pair[0]]
		if row.events.size()>=Document.Scenery.MAX_EVENTS:
			return "No free events on "+row.name
		var tile := Vector2(pair[1])+Vector2(row.bounds[0],row.bounds[1])
		var at := tile+Vector2(0.5,0.5)
		var mat: bool = front and row.get("world",{}).get("indoor",false)
		var landing := at+(Vector2.UP if mat else Vector2.DOWN)
		if not Document.free_at(row,at) or not Document.free_at(row,landing):
			return "Leave a clear tile "+("above the exit mat" if mat else "below the door")+" on "+row.name
		landings.append(landing)
		var ids := {}
		for e in row.events:
			ids[e.id] = true
			if Vector2(e.at[0],e.at[1]).floor() in [tile,landing.floor()]:
				return "An event already uses that door or approach on "+row.name
		var n := 1
		while ids.has("door_"+str(n)):
			n += 1
		doors.append({"kind":"warp","id":"door_"+str(n),"at":[at.x,at.y],"zone":[tile.x,tile.y,tile.x+1,tile.y+1]})
	for i in 2:
		var dest: Vector2 = landings[1-i]
		doors[i].target = [dest.x,dest.y]
		doors[i].map = b if i==0 else a
		doors[i].name = maps[doors[i].map].name
	maps[a].events.append(doors[0])
	maps[b].events.append(doors[1])
	return ""
