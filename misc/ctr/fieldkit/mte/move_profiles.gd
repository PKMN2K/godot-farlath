@tool
extends RefCounted
## Standalone move properties. Keep the wire order in sync with standalone/game.cpp.
const Targets := {"select":"Select combatant","either":"Self or ally","ally":"Ally","foe":"One opponent","nearby":"Everyone except user","opponents":"All opponents","team":"Own team","self":"User","everyone":"Everyone","random":"Random foe","field":"Whole field","enemy_side":"Opponent side","side":"Own side","react":"Reactive"}
const PartySizes := {"single":"Single","double":"Double","horde":"Horde"}
# DllBattle selects individual scripts by bit. Double battles also use bit 7.
const TrainerAI := {"0":"Random moves","1":"Basic","3":"Basic + Strong","5":"Basic + Expert",
	"7":"Basic + Strong + Expert","256":"Lenient","257":"Basic + Lenient"}
const Stats := ["","atk","def","spa","spd","spe","accuracy","evasion"]
const Conditions := ["","paralysis","sleep","freeze","burn","poison"]
# Canonical project keys are fallback bindings. An explicit serial, including
# zero for custom behavior, always wins. Never infer identity from display text.
const FIELD_SERIAL := {"cut":15,"fly":19,"surf":57,"strength":70,"dig":91,"teleport":100,"waterfall":127,
	"flash":148,"sweet_scent":230,"rock_smash":249,"dive":291}

static func field_bindings(moves: Dictionary) -> void:
	for id in FIELD_SERIAL:
		if moves.has(id) and not moves[id].has("serial"):
			moves[id] = moves[id].duplicate()
			moves[id].serial = FIELD_SERIAL[id]

const Limits := {"routine":419,"serial":722,"flinch":100,"critical":6,"hits":102,"ailment":255,"flags":65535}
const Defaults := {
	0:"Custom / standard",7:"Self-destruct",8:"Dream drain",9:"Mirror last move",25:"Clear all stages",26:"Bide",27:"Rampage",
	28:"Force switch",30:"Adopt move type",32:"Recover",33:"Bad poison",34:"Scatter coins",35:"Light Screen",36:"Random status",
	37:"Rest",38:"One-hit KO",40:"Half current HP",41:"40 damage",42:"Binding",45:"Crash on miss",46:"Mist",47:"Focus Energy",
	49:"Confuse",57:"Transform",65:"Reflect",79:"Substitute",80:"Recharge",81:"Rage",82:"Mimic",83:"Metronome",84:"Leech Seed",
	85:"No effect",86:"Disable",87:"Level damage",88:"Variable level damage",89:"Physical counter",90:"Encore",91:"Pain Split",
	94:"Lock on",95:"Sketch",97:"Sleep Talk",98:"Destiny Bond",99:"Flail",100:"Cut PP",101:"Nonlethal",104:"Three rising hits",
	105:"Steal item",106:"Trap",107:"Nightmare",109:"Curse",111:"Protect",112:"Spikes",114:"Perish Song",115:"Sandstorm",
	116:"Endure",117:"Rollout",119:"Fury Cutter",120:"Attract",121:"Friendship power",124:"Safeguard",126:"Magnitude",
	127:"Baton Pass",128:"Pursuit",129:"Spin away hazards",130:"20 damage",132:"Weather recovery",135:"Hidden Power",136:"Rain",
	137:"Sun",142:"Belly Drum",143:"Psych Up",144:"Special counter",148:"Delayed strike",151:"Solar charge",153:"Flee",
	155:"Fly",158:"First-turn flinch",160:"Stockpile",161:"Spit Up",162:"Swallow",164:"Hail",165:"Torment",169:"Facade",
	170:"Focus Punch",172:"Redirect",174:"Charge",175:"Taunt",176:"Helping Hand",177:"Swap items",178:"Copy ability",179:"Wish",
	180:"Assist",181:"Ingrain",183:"Magic Coat",184:"Recycle",185:"Revenge",186:"Break screens",187:"Yawn",188:"Knock Off",
	189:"Endeavor",190:"HP-scaled eruption",191:"Skill Swap",192:"Imprison",193:"Refresh",194:"Grudge",195:"Snatch",
	196:"Heavy target",201:"Mud Sport",203:"Weather Ball",210:"Water Sport",214:"Roost",215:"Gravity",219:"Gyro Ball",
	220:"Healing Wish",221:"Brine",223:"Feint",225:"Tailwind",226:"Random stat boost",227:"Metal Burst",228:"Pivot",
	230:"Payback",231:"Assurance",232:"Embargo",233:"Fling",234:"Psycho Shift",235:"Trump Card",236:"Heal Block",
	238:"Power Trick",239:"Suppress ability",240:"Lucky Chant",241:"Me First",242:"Copycat",243:"Power Swap",244:"Guard Swap",
	245:"Punishment",246:"Last Resort",248:"Sucker Punch",249:"Toxic Spikes",250:"Heart Swap",251:"Aqua Ring",252:"Magnet Rise",
	255:"Dive",256:"Dig",258:"Defog",259:"Trick Room",266:"Stealth Rock",270:"Lunar Dance",272:"Vanish",278:"Wide Guard",
	279:"Guard Split",280:"Power Split",281:"Wonder Room",282:"Use physical defense",283:"Venoshock",285:"Telekinesis",
	286:"Magic Room",287:"Ground target",288:"Always critical",289:"Splash to adjacent foes",291:"Heavy user",293:"Electro Ball",
	294:"Soak",297:"Foul Play",299:"Pass ability",300:"After You",301:"Round",302:"Echoed Voice",303:"Ignore defenses",
	304:"Clear target stages",305:"Stored Power",306:"Quick Guard",307:"Ally Switch",308:"Shell Smash",309:"Heal Pulse",310:"Hex",
	311:"Sky Drop",313:"Damaging forced switch",314:"Burn berry",315:"Quash",316:"Growth",317:"Acrobatics",318:"Reflect Type",
	319:"Retaliate",320:"Final Gambit",323:"Bestow",324:"Water pledge",325:"Fire pledge",326:"Grass pledge",337:"Dual-type attack",
	339:"Rototiller",340:"Sticky Web",341:"KO boost",342:"Add Ghost type",344:"Ion Deluge",346:"Parting Shot",347:"Invert stages",
	349:"Crafty Shield",350:"Flower Shield",351:"Grassy Terrain",352:"Misty Terrain",353:"Electrify",354:"Fairy Lock",
	355:"King's Shield",361:"Spiky Shield",363:"Venom Drench",365:"Geomancy",367:"Happy Hour",368:"Electric Terrain",
	372:"Ground flying targets",373:"Trap on hit",375:"Add Grass type",376:"Mat Block",377:"Powder",379:"Freeze-Dry"
}

static func advanced(maps: Dictionary,species: Dictionary,trainers: Dictionary,moves: Dictionary,items: Dictionary) -> bool:
	for item in items.values():
		if item.get("element",""): return true
	for m in maps.values():
		for e in m.get("encounters",[]):
			if e.get("formation","single")!="single": return true
	for t in trainers.values():
		if t.has("ai") or not t.get("bag",[]).is_empty() or t.get("triple",false) or t.get("double",false) or t.party.any(func(p): return p.get("held","")!=""): return true
	for p in species.values():
		if p.get("mega","") or p.get("song_form","") or not p.get("egg",[]).is_empty(): return true
	for m in moves.values():
		if m.has("presentation") or m.has("aim") or m.has("changes") or m.has("sure"): return true
		for k in Limits:
			if m.has(k): return true
	return false

# Keep powered-only serials and unimplemented routine numbers out of the standalone reader.
static func regular(serial: int, routine: int) -> bool:
	return (serial <= 621 or (serial >= 659 and serial <= 694) or (serial >= 704 and serial <= 718) or (serial >= 720 and serial <= 722)) and (routine <= 411 or routine == 419)

# ORF1 extends MFX1 with a 256-square atlas, a camera track and sampled
# transforms. Primary pages use the release sequence of a two-turn move.
const RUBY := 0x3146524f
const RELEASE := {13:760,19:761,76:762,91:763,130:765,143:766,291:772,340:777,467:780,507:781,553:786,554:787,566:790,601:791}

static func valid_presentation(b: PackedByteArray, serial: int = -1, alternate: bool = false) -> bool:
	if b.size()<32800 or b.size()>393216 or b.decode_u32(0)!=0x3158464d: return false
	var frames:=b.decode_u32(4)
	var count:=b.decode_u32(8)
	var verts:=b.decode_u32(12)
	var indices:=b.decode_u32(16)
	var samples:=b.decode_u32(20)
	if frames<2 or frames>360 or count>512 or verts>65535 or indices>65535 or samples>144000: return false
	if b.decode_u32(24)<1 or b.decode_u32(24)>=frames: return false
	var ruby:=b.decode_u32(28)==RUBY
	if not ruby and not count: return false
	var at:=131104 if ruby else 32800
	var tiles:=16
	var keys:=0
	var faces:=at+count*20+verts*8
	var stop:=faces+((indices*2+3)&~3)+((samples+3)&~3)
	match b.decode_u32(28):
		0:
			if stop!=b.size(): return false
		RUBY:
			if stop+16+8*frames>b.size(): return false
			var sequence:=b.decode_u32(stop)
			var grid:=b.decode_u32(stop+4)
			keys=b.decode_u32(stop+8)
			var move:=b.decode_u32(stop+12)
			if move<1 or move>621 or (serial!=-1 and serial!=move): return false
			if alternate and not RELEASE.has(move): return false
			if sequence!=(119+move if alternate else RELEASE.get(move,119+move)): return false
			if grid not in [4,8,16] or stop+16+8*frames+20*keys!=b.size(): return false
			tiles=grid*grid
		0x31465450:
			if stop+84844!=b.size(): return false
			var digest:=HashingContext.new()
			digest.start(HashingContext.HASH_SHA256)
			digest.update(b.slice(stop))
			if digest.finish().hex_encode()!="af5e64706c57f421fdaa3ad72378eadf4e1cec970130a18107a5eac6f12b016c": return false
		_:
			return false
	for k in count:
		var length:=b.decode_u16(at+10)
		if b.decode_u16(at)>=b.decode_u16(at+2) or b.decode_u16(at+2)>frames: return false
		if b.decode_u16(at+4)>=tiles or b.decode_u16(at+6)>3 or b.decode_u16(at+14)>400: return false
		if length%3 or b.decode_u16(at+8)+length>indices: return false
		if ruby: keys-=b.decode_u16(at+2)-b.decode_u16(at)
		at+=20
	if keys!=0: return false
	for k in indices:
		if b.decode_u16(faces+k*2)>=verts: return false
	return true

# Exact transitions from the first release to the directional beam pages.
# Neither another custom animation nor a changed charge track is replaceable.
const BEAM_UPDATES := {
	58:["b7a3f41587f6d7f42692d21a98fd7156f95c7e8405b01747dc669e86665c2ad9","4352ac857393c2dcebe6779a1f923adda8acb08b62630beeb09025aec0ce90dc"],
	63:["021eb74808392b1b1453f9493a4fe269a1b4dae5213eb3022be72f2dc9d9c3ce","b01809345cf6d69c2c310c21ef4e69e1756d911c342d125d4d58a6c1a15b6322"],
	76:["4f8a493629ec180fd20e6a31b57a28cbf92ee482e4bd4f6aeebefe231ee5ac02","6937e74071ccd9f2439d5d35025d6836d6dbd165093f1843017a92e5319ba322"],
}

static func beam_upgrade(old: Dictionary, row: Dictionary) -> bool:
	var serial:=int(old.get("serial",0))
	if not BEAM_UPDATES.has(serial) or int(row.get("serial",0))!=serial: return false
	if not old.get("presentation") is String or not row.get("presentation") is String: return false
	if old.get("alternate")!=row.get("alternate"): return false
	return old.presentation.sha256_text()==BEAM_UPDATES[serial][0] and row.presentation.sha256_text()==BEAM_UPDATES[serial][1]

# Existing gameplay data always wins, including user-defined IDs and stats.
static func attach_effects(old: Dictionary, row: Dictionary) -> bool:
	if not row.has("presentation"): return false
	if old.has("presentation") or old.has("alternate"):
		if not beam_upgrade(old,row): return false
		var upgraded:=old.duplicate()
		upgraded.presentation=row.presentation
		return upgraded==row
	var copy:=row.duplicate()
	copy.erase("presentation")
	copy.erase("alternate")
	var serial:=int(old.get("serial",0))
	return copy==old and serial>=1 and serial<=621

# Only replace the original, unmodified presentation on an otherwise identical record.
static func field_upgrade(key: String, old: Dictionary, row: Dictionary) -> bool:
	if key!="move_678" or not old.get("presentation") is String or not row.get("presentation") is String: return false
	if old.presentation.sha256_text()!="9cd05b2320e7621037cfee92bb6e4d3f8cc3ef3a50a408688a48224738bdb2b1": return false
	if row.presentation.sha256_text()!="c487b0acef8ab426b4d996e4a6108938977aeb7ae18527d6abe0a944a1249a18": return false
	var copy:=old.duplicate()
	copy.presentation=row.presentation
	return copy==row

static func valid(row: Dictionary) -> bool:
	if row.has("alternate") and not row.has("presentation"): return false
	for key in ["presentation","alternate"]:
		var payload = row.get(key,"")
		if not payload is String or payload.length() > 524288: return false
	if not Targets.has(row.get("aim","select")) or not row.get("sure",false) is bool: return false
	for key in Limits:
		var n=row.get(key,0)
		if not (n is float or n is int) or n!=floor(n) or n<0 or n>Limits[key]: return false
	if not regular(int(row.get("serial",0)),int(row.get("routine",0))): return false
	if not int(row.get("hits",0)) in [0,34,51,82,102]: return false
	var changes=row.get("changes",[])
	if not changes is Array or changes.size()>3: return false
	for c in changes:
		if not c is Array or c.size()!=3: return false
		for n in c:
			if not (n is float or n is int) or n!=floor(n): return false
		if c[0]<1 or c[0]>8 or abs(c[1])>6 or c[2]<1 or c[2]>100: return false
	return true

static func write(move: Dictionary, word: Callable) -> void:
	for key in Limits: word.call(move.get(key,0))
	var aim := "self" if move.get("skill","") in ["guard","recover","rain","sun","hail","sand"] or (move.category=="status" and move.get("self",false)) else "select"
	word.call(Targets.keys().find(move.get("aim",aim)))
	word.call(int(move.get("sure",false)))
	var changes: Array=move.get("changes",[])
	word.call(changes.size())
	for change in changes:
		for v in change: word.call(v)

static func decode(b: PackedByteArray, id: int, title: String) -> Dictionary:
	var recoil := b.decode_s8(18)
	var status := int(b[8])
	var row := {"name":title,"type":preload("battle_data.gd").CARD_TYPES[b[0]],"category":["status","physical","special"][b[2]],
		"power":b[3],"pp":b[5],"accuracy":clampi(b[4],1,100),"sure":b[4]==101,"priority":b.decode_s8(6),
		"serial":id,"routine":b.decode_u16(16),"hits":b[7],"critical":b[14],"flinch":b[15],"flags":b.decode_u16(32),
		"ailment":status,"contact":bool(b[32]&1),"aim":Targets.keys()[b[20]],"chance":maxi(1,b[10]) if b[10] else 100}
	if status>0 and status<6: row.status=Conditions[status]
	if recoil<0: row.recoil=-recoil/100.0
	if recoil>0: row.drain=recoil/100.0
	if b[1]==7: row.self=true
	var changes := []
	for i in 3:
		if b[21+i]: changes.append([b[21+i],b.decode_s8(24+i),b[27+i] if b[27+i] else 100])
	if changes.size()==1 and changes[0][0]<8 and not status:
		row.stage=Stats[changes[0][0]]
		row.change=changes[0][1]
		row.chance=changes[0][2]
	elif not changes.is_empty(): row.changes=changes
	return row

static func from_image(path: String) -> Dictionary:
	var source:=FileAccess.open(path,FileAccess.READ)
	var reader:=preload("ctr_image.gd").new()
	if not source or not reader._scan(source): return {"error":reader.error if reader.error else "Choose an accessible Rev 2 image."}
	var file: Array=reader.files.get("a/1/8/9",[])
	if file.size()!=2 or file[1]!=24972: return {"error":"Unexpected move archive."}
	source.seek(reader._data+file[0])
	var raw:=source.get_buffer(file[1])
	if raw.size()!=file[1] or raw.decode_u32(16)!=84 or raw.decode_u16(84)!=0x4457 or raw.decode_u16(86)!=622:
		return {"error":"Unsupported move record layout."}
	var card:=preload("pokemon_card.gd").new()
	var error:=card.read(path,reader._records)
	if error: return {"error":error}
	var result:={}
	for id in range(1,622):
		var p:=84+raw.decode_u32(88+4*id)
		if p!=84+2496+36*id or p+36>raw.size() or raw[p]>=18 or raw[p+2]>2 or raw[p+20]>=Targets.size():
			return {"error":"Check the original image. Invalid move %d."%id}
		var move:=decode(raw.slice(p,p+36),id,card.tables.moves[str(id)])
		if not valid(move): return {"error":"Unsupported move profile %d."%id}
		result["move_%03d"%id]=move
	return result

# Only a data table is read. No script files, asset paths or project settings
# from the pack are opened. Validate each effect before touching the project.
static func from_pack(path: String,existing: Dictionary) -> Dictionary:
	var input:=FileAccess.open(path,FileAccess.READ)
	if not input or input.get_length()>67108864: return {"error":"Choose a readable move pack up to 64 MiB."}
	var rows=JSON.parse_string(input.get_as_text())
	if not rows is Dictionary or rows.is_empty() or rows.size()>1024: return {"error":"Invalid move pack."}
	var serials:={}
	var result:={}
	for key in existing:
		var n:=int(existing[key].get("serial",0))
		if n: serials[n]=null if serials.has(n) else key
	for key in rows:
		var row=rows[key]
		if not row is Dictionary or not valid(row) or not row.has("presentation"): return {"error":"Invalid move profile in pack."}
		var n:=int(row.get("serial",0))
		if n<1 or key!="move_%03d"%n: return {"error":"Invalid move ID in pack."}
		var ruby:=false
		for part in ["presentation","alternate"]:
			if not row.has(part): continue
			var bytes:=Marshalls.base64_to_raw(row[part]).decompress_dynamic(393216,FileAccess.COMPRESSION_DEFLATE)
			if not valid_presentation(bytes,n,part=="alternate"): return {"error":"Invalid animation in %s."%key}
			if part=="presentation": ruby=bytes.decode_u32(28)==RUBY
			elif ruby!=(bytes.decode_u32(28)==RUBY): return {"error":"Mismatched alternate in %s."%key}
		if ruby and RELEASE.has(n)!=row.has("alternate"): return {"error":"Incomplete two-turn animation in %s."%key}
		var dest=serials.get(n,key)
		if dest==null or (dest!=key and not ruby): return {"error":"Move %d has conflicting project IDs."%n}
		if existing.has(dest) and existing[dest]!=row:
			if ruby and int(existing[dest].get("serial",0))==n:
				var merged: Dictionary=existing[dest].duplicate()
				for part in ["presentation","alternate"]:
					if merged.has(part) and merged[part]!=row.get(part) and not beam_upgrade(merged,row): return {"error":"Custom animation in %s. Resolve the conflict before importing."%dest}
					if row.has(part): merged[part]=row[part]
				row=merged
			elif not field_upgrade(key,existing[dest],row): return {"error":"Conflicting move entry %s."%dest}
		if result.has(dest): return {"error":"Duplicate move binding %s."%dest}
		result[dest]=row
	return result
