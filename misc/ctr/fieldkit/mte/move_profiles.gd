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

# Indexed by the source move number, independent of project IDs.
const VARIANTS := {
	117:[764],
	120:[109],
	153:[767],
	174:[768],
	248:[769],
	266:[974],
	280:[770],
	289:[771],
	311:[773, 774, 775, 776],
	343:[778],
	353:[779],
	509:[102],
	525:[103],
	546:[782, 783, 784, 785],
	558:[788],
	559:[789],
	607:[975],
	611:[88],
	620:[792]
}

static func valid_presentation(b: PackedByteArray, serial: int = -1, alternate: bool = false, variant: int = 0) -> bool:
	if b.size()<32800 or b.size()>393216 or b.decode_u32(0)!=0x3158464d: return false
	var frames:=b.decode_u32(4)
	var count:=b.decode_u32(8)
	var verts:=b.decode_u32(12)
	var indices:=b.decode_u32(16)
	var samples:=b.decode_u32(20)
	if frames<2 or frames>360 or count>512 or verts>65535 or indices>65535 or samples>144000: return false
	if b.decode_u32(24)<1 or b.decode_u32(24)>=frames: return false
	var ruby:=b.decode_u32(28)==RUBY
	if not ruby and (variant or not count): return false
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
			if variant:
				if alternate or variant!=sequence or not variant in VARIANTS.get(move,[]): return false
			elif sequence!=(119+move if alternate else RELEASE.get(move,119+move)): return false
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

# Keep the source page unchanged so earlier imports and edited move stats
# remain comparable. Only the compiled stream uses the cue's upper word.
# Optional Rev 2 metadata installed with the protected attack pack. The
# compressed page digest keeps these changes off custom animations.
const ATTACK_TINTS := "mte-attack-tints.json"
const TINT_DIGEST := "0429999269c17b72ff68f460d482cfc0fb796848df442ff4751ca988aa981259"

# The input remains ORF1. ORF2 and ORF3 are only written to the compiled game,
# after the atlas, cues, audio, camera and all pose keys have been checked.
const ATTACK_PARTICLES := "mte-attack-particles.json"
const PARTICLE_DIGEST := "13e5cfae22a4bfad3f3f1c7f4ca4b298bccb8f63e49bd0eeb1c9749d0bb8e14a"
const PARTICLES := 0x3246524f
const ATTACK_CURVES := "mte-attack-curves.json"
const CURVE_DIGEST := "e4d07766e3397835dd43458f51d23bc057b324a4062b7c6323111cc4023aeafb"
const CURVES := 0x3346524f
const CURVE_BYTES := 148
const ATTACK_MOTION := "mte-attack-motion.json"
const MOTION_DIGEST := "3582ed4f064d75ffd27b6fb959a85dc4dcaf265b2dcae54a7f04021699395e3e"
const MOTION := 0x3446524f
const ATTACK_SIZES := "mte-attack-sizes.json"
const SIZE_DIGEST := "e7f3ffcc0c90367df3d3df47c5a8af9834c965fb53c128d595163bfe9bd3779c"
const DIMENSIONS := 0x3546524f
const SAMPLED_SIZES := 0x3646524f
# The clock byte gives lifetime (0), a repeat period (1–127) or elapsed frames (128).
const SIZE_AGE := 128
const ATTACK_COLORS := "mte-attack-colors.json"
const COLORS_DIGEST := "56c23817ec6fb2ae41d24782b15b725365e3db0f59c175f17c4ae9c0b754d401"
const SAMPLED_COLORS := 0x3746524f
const ATTACK_ROTATION := "mte-attack-rotation.json"
const ROTATION_DIGEST := "b3667b4e94b479a8055df6f1e9f3f3e291790ef26f4b4cc733cf29c704e1655b"
const ROTATION := 0x3846524f
const ATTACK_PATHS := "mte-attack-paths.json"
const PATHS_DIGEST := "2556c17b04049f00f2b533d6a73fe6d5fba15428ad07f848c34b010482ee9028"
const PATHS := 0x3946524f
const ORBIT_BYTES := 16
const ATTACK_POSES := "mte-attack-poses.json"
const POSES_DIGEST := "b13ceb1b1c1593a56bea30df2bfdf11f37da708159d84e0a7ce255cdaa46fce6"
const POSES := 0x4146524f
const POSE_HEADER := 48
const ATTACK_CYCLES := "mte-attack-cycles.json"
const CYCLES_DIGEST := "b33b115434370ebba511806ef45a85e824ee372159ec42c5ba38c8bfd78a39ab"
const CYCLES := 0x4246524f
const ATTACK_MATERIALS := "mte-attack-materials.json"
const MATERIAL_DIGEST := "0e7406da09a6c17d5f8673e97c1545d783b6461ff6672e813c70d81a894a8522"
const ATTACK_MESH := "mte-attack-mesh.json"
const COMBINER_DIGEST := "435d6fb0d3b114cec6b72fafca1f7f8f854472202817d34c0594427f1efebf4a"
const COMBINER_BYTES := 104
const MESH_DIGEST := "00d227fd1345a746ff99bb2eededc325e25befd640666ed9ca33509f5e0699a2"
const MESH_FLAG := 0x80000000
const ATTACK_SKELETON := "mte-attack-skeleton.json"
const SKELETON_DIGEST := "4399d8f37a93cb77493d3ee5bce0bb52626fc22befda905514140e1aafb8766a"
const SKELETON_FLAG := 0x00800000
const SKELETAL_LIMIT := 448*1024
const ATTACK_LINKS := "mte-attack-links.json"
const LINKS_DIGEST := "0b628124d94552fa6b8a90de46ee8af692ac6c6b0b049b8692ba282cb8ee5bb0"
const LINKS_FLAG := 0x00008000
const LINKED_LIMIT := 452*1024
const ATTACK_UV := "mte-attack-uv.json"
const UV_DIGEST := "359140e9e15e69c4ac9bc28a2568b9ac7db824f157ae2bc9a052ad6c0f179b80"
const TEXTURE := 0x4346524f
const MOTION_BYTES := 16
const LAUNCH_BYTES := 32
const RUN_BYTES := 32
const BIRTH_BYTES := 24

# The three groups contain 2 time values and 5 coefficients per channel.
# Validate before mutating the animation, just like the ARM page reader.
static func valid_curves(curves: PackedByteArray, at: int, enabled: bool) -> bool:
	var mask:=curves.decode_u32(at)
	if mask>7 or (mask and not enabled): return false
	for offset in [4,32,80]:
		var rise:=curves.decode_float(at+offset)
		var fall:=curves.decode_float(at+offset+4)
		if not (0<=rise and rise<=fall and fall<=1): return false
	for offset in range(4,CURVE_BYTES,4):
		var coefficient:=curves.decode_float(at+offset)
		if not (-1024<=coefficient and coefficient<=1024): return false
	return true

# ORF4 replaces the sampled positions, preserving the exact ORF2 schedule.
# Check the complete packet before touching the caller's page.
static func valid_motion(motion: PackedByteArray, payload: PackedByteArray, count: int) -> bool:
	var pos:=count*RUN_BYTES
	var offset:=count*MOTION_BYTES
	if motion.size()!=offset+(payload.size()-pos)/BIRTH_BYTES*LAUNCH_BYTES: return false
	for i in count:
		var at:=i*MOTION_BYTES
		var drag:=motion.decode_float(at)
		if not (0<=drag and drag<=1): return false
		for axis in [4,8,12]:
			var force:=motion.decode_float(at+axis)
			if not (-4096<=force and force<=4096): return false
		if not payload.decode_u16(i*RUN_BYTES+30) and (motion.decode_u64(at) or motion.decode_u64(at+8)): return false
	while pos<payload.size():
		if motion.decode_u32(offset)!=payload.decode_u32(pos) or motion.decode_s16(offset+4)!=payload.decode_s16(pos+22) or motion.decode_u16(offset+6):
			return false
		for j in range(8,LAUNCH_BYTES,4):
			var value:=motion.decode_float(offset+j)
			if not (-4096<=value and value<=4096): return false
		pos+=BIRTH_BYTES
		offset+=LAUNCH_BYTES
	return true

static func append_particles(bytes: PackedByteArray, payload: PackedByteArray, curves: PackedByteArray=PackedByteArray(), motion: PackedByteArray=PackedByteArray()) -> bool:
	if bytes.size()<131104 or bytes.decode_u32(28)!=RUBY: return false
	var count:=bytes.decode_u32(8)
	var header:=count*RUN_BYTES
	if count<1 or count>512 or bytes.size()<131104+count*20 or payload.size()<header: return false
	if (payload.size()-header)%BIRTH_BYTES: return false
	if not curves.is_empty() and curves.size()!=count*CURVE_BYTES: return false
	if motion.is_empty():
		if bytes.size()+payload.size()+curves.size()>393216: return false
	else:
		if bytes.size()+header+count*CURVE_BYTES+motion.size()>393216 or not valid_motion(motion,payload,count): return false
	var pos:=header
	for i in count:
		var cue:=131104+i*20
		var at:=i*RUN_BYTES
		var flags:=payload.decode_u16(at+30)
		var run:=payload.decode_u16(at+2)
		if not curves.is_empty() and not valid_curves(curves,i*CURVE_BYTES,flags!=0): return false
		if bytes.decode_u16(cue+10) or (bytes.decode_u16(cue+6)==3 and bytes.decode_u16(cue+14)==256):
			if flags or run or payload.decode_u16(at): return false
			continue
		if flags not in [1,2] or bytes[cue+19]!=0x4d or header+payload.decode_u16(at)*BIRTH_BYTES!=pos: return false
		if pos+run*BIRTH_BYTES>payload.size(): return false
		var duration:=bytes.decode_u16(cue+2)-bytes.decode_u16(cue)
		var previous:=-256
		for j in run:
			var birth:=payload.decode_s16(pos)
			var life:=payload[pos+2]
			if not life or not payload[pos+3] or birth<previous or birth+life<=0 or birth>=duration: return false
			previous=birth
			pos+=BIRTH_BYTES
	if pos!=payload.size(): return false
	if not motion.is_empty():
		bytes.append_array(payload.slice(0,header))
		if curves.is_empty():
			var empty:=PackedByteArray()
			empty.resize(count*CURVE_BYTES)
			bytes.append_array(empty)
		else: bytes.append_array(curves)
		bytes.append_array(motion)
		bytes.encode_u32(28,MOTION)
	elif curves.is_empty():
		bytes.append_array(payload)
		bytes.encode_u32(28,PARTICLES)
	else:
		bytes.append_array(payload.slice(0,header))
		bytes.append_array(curves)
		bytes.append_array(payload.slice(header))
		bytes.encode_u32(28,CURVES)
	return true

# ORF5 reuses the existing key pairs. A zero run count leaves a mesh,
# beam or unresolved cue alone. Bit 15 prefixes a two-break size curve.
# Bit 14 stores XY samples after the launches on ORF6 pages only.
# Validate every span before modifying the caller's motion page.
static func apply_sizes(bytes: PackedByteArray, base: int, sizes: PackedByteArray) -> bool:
	if base<131104 or base>bytes.size() or bytes.decode_u32(28)!=MOTION: return false
	var count:=bytes.decode_u32(8)
	var curves:=base+count*RUN_BYTES
	if count<1 or count>512 or curves+count*CURVE_BYTES>bytes.size(): return false
	var start:=131104+20*count+8*bytes.decode_u32(12)+((2*bytes.decode_u32(16)+3)&~3)+((bytes.decode_u32(20)+3)&~3)
	var at:=start+16+8*bytes.decode_u32(4)
	var pos:=0
	var patches:=PackedInt32Array()
	var overlays:=PackedInt32Array()
	var samples:=PackedByteArray()
	var launches:=curves+count*(CURVE_BYTES+MOTION_BYTES)
	for i in count:
		var cue:=131104+i*20
		if cue+20>base or pos+2>sizes.size(): return false
		var frames:=bytes.decode_u16(cue+2)-bytes.decode_u16(cue)
		if frames<=0 or at+frames*20>base: return false
		var header:=sizes.decode_u16(pos)
		pos+=2
		if not header:
			at+=frames*20
			continue
		var flags:=base+i*RUN_BYTES+30
		if bytes.decode_u16(flags) not in [1,2] or bytes.decode_u16(cue+10): return false
		var runs:=header&0x3fff
		var kind:=header&0xc000
		if kind==0xc000: return false
		if not runs or runs>frames: return false
		overlays.append(i)
		overlays.append(kind)
		var curve:=curves+i*CURVE_BYTES
		if kind and bytes.decode_u32(curve)&2: return false
		if kind==0x4000:
			if pos+2>sizes.size() or launches>bytes.size(): return false
			var descriptor:=sizes.decode_u16(pos)
			var n:=descriptor&255
			pos+=2
			if n<2 or n>64 or (descriptor>>8)>SIZE_AGE or pos+n*8>sizes.size(): return false
			if bytes.size()+samples.size()+n*8>393216: return false
			for j in range(pos,pos+n*8,4):
				var value:=sizes.decode_float(j)
				if not (0<=value and value<=64): return false
			overlays.append(bytes.size()+samples.size()-launches)
			overlays.append(descriptor)
			samples.append_array(sizes.slice(pos,pos+n*8))
			pos+=n*8
		else:
			overlays.append(pos)
			overlays.append(0)
		if kind==0x8000:
			if pos+48>sizes.size(): return false
			var rise:=sizes.decode_float(pos)
			var fall:=sizes.decode_float(pos+4)
			if not (0<=rise and rise<=fall and fall<=1): return false
			for j in range(8,48,4):
				var value:=sizes.decode_float(pos+j)
				if not (-1024<=value and value<=1024): return false
			pos+=48
		if pos+6*runs>sizes.size(): return false
		for j in runs:
			var length:=sizes.decode_u16(pos)
			if not length or length>frames: return false
			patches.append(at+8)
			patches.append(pos)
			frames-=length
			at+=length*20
			pos+=6
		if frames: return false
	if pos!=sizes.size() or at!=base or overlays.is_empty(): return false
	for entry in range(0,overlays.size(),4):
		var index:=overlays[entry]
		var flags:=base+index*RUN_BYTES+30
		bytes[flags]|=4
		var kind:=overlays[entry+1]
		var offset:=overlays[entry+2]
		var curve:=curves+index*CURVE_BYTES
		if kind==0x4000:
			bytes[curve]|=8
			bytes.encode_u32(curve+32,offset)
			bytes.encode_u32(curve+36,overlays[entry+3]&255)
			bytes.encode_u32(curve+40,overlays[entry+3]>>8)
		elif kind==0x8000:
			bytes[curve]|=2
			for j in 48: bytes[curve+32+j]=sizes[offset+j]
	for entry in range(0,patches.size(),2):
		var offset:=patches[entry+1]
		var pair:=sizes.decode_u32(offset+2)
		for j in sizes.decode_u16(offset): bytes.encode_u32(patches[entry]+j*20,pair)
	bytes.append_array(samples)
	bytes.encode_u32(28,DIMENSIONS if samples.is_empty() else SAMPLED_SIZES)
	return true

# ORF7 appends opacity and RGB rows after any ORF6 size rows. Check the
# complete packet, including its ordering, before changing the page.
static func apply_colors(bytes: PackedByteArray, base: int, packet: PackedByteArray) -> bool:
	if base<131104 or base>bytes.size() or packet.is_empty(): return false
	if bytes.decode_u32(28) not in [DIMENSIONS,SAMPLED_SIZES]: return false
	var count:=bytes.decode_u32(8)
	var curves:=base+count*RUN_BYTES
	var launches:=curves+count*(CURVE_BYTES+MOTION_BYTES)
	if count<1 or count>512 or launches>bytes.size(): return false
	var pos:=0
	var previous:=-1
	var patches:=PackedInt32Array()
	var samples:=PackedByteArray()
	while pos<packet.size():
		if pos+4>packet.size(): return false
		var key:=packet.decode_u16(pos)
		var index:=key>>1
		var rgb:=key&1
		var rows:=packet[pos+2]
		var clock:=packet[pos+3]
		pos+=4
		if key<=previous or index>=count or rows<2 or rows>128: return false
		if not rgb and clock>SIZE_AGE: return false
		previous=key
		var length:=rows*(12 if rgb else 4)
		if pos+length>packet.size() or bytes.size()+samples.size()+length>393216: return false
		var curve:=curves+index*CURVE_BYTES
		if bytes.decode_u16(base+index*RUN_BYTES+30) not in [5,6]: return false
		if bytes.decode_u32(curve)&(36 if rgb else 17): return false
		for at in range(pos,pos+length,4):
			var value:=packet.decode_float(at)
			if not (0<=value and value<=2): return false
		patches.append(curve)
		patches.append(rgb)
		patches.append(bytes.size()+samples.size()-launches)
		patches.append(rows)
		patches.append(clock)
		samples.append_array(packet.slice(pos,pos+length))
		pos+=length
	for j in range(0,patches.size(),5):
		var curve:=patches[j]
		var rgb:=patches[j+1]
		var at:=curve+(80 if rgb else 4)
		bytes[curve]|=(32 if rgb else 16)
		bytes.encode_u32(at,patches[j+2])
		bytes.encode_u32(at+4,patches[j+3])
		bytes.encode_u32(at+8,patches[j+4])
	bytes.append_array(samples)
	bytes.encode_u32(28,SAMPLED_COLORS)
	return true

# ORF8 appends rotation records after any size and color samples.
# The old spin word becomes an offset in 32-bit words for flagged runs.
# Validate the entire packet before changing flags or appending samples.
static func apply_rotation(bytes: PackedByteArray, base: int, packet: PackedByteArray) -> bool:
	if base<131104 or base>bytes.size() or packet.is_empty() or bytes.size()+packet.size()>393216: return false
	if bytes.decode_u32(28) not in [DIMENSIONS,SAMPLED_SIZES,SAMPLED_COLORS]: return false
	var count:=bytes.decode_u32(8)
	var launches:=base+count*(RUN_BYTES+CURVE_BYTES+MOTION_BYTES)
	if count<1 or count>512 or launches>bytes.size() or (bytes.size()-launches)%4: return false
	var pos:=0
	var previous:=-1
	var patches:=PackedInt32Array()
	while pos<packet.size():
		if pos+12>packet.size(): return false
		var index:=packet.decode_u16(pos)
		var rows:=packet[pos+2]
		var mode:=packet[pos+3]
		var angle:=packet.decode_float(pos+4)
		var spread:=packet.decode_float(pos+8)
		if index<=previous or index>=count or not rows or mode>4: return false
		if (mode==0 and rows!=1) or (mode==1 and (rows<2 or rows>128)): return false
		if not (-8<=angle and angle<=8 and 0<=spread and spread<=1): return false
		var run:=base+index*RUN_BYTES
		var first:=bytes.decode_u16(run)
		var amount:=bytes.decode_u16(run+2)
		if bytes.decode_u16(run+30) not in [5,6] or not amount or launches+(first+amount)*LAUNCH_BYTES>bytes.size(): return false
		if mode>=2:
			for j in range(first,first+amount):
				if bytes[launches+j*LAUNCH_BYTES+2]!=rows: return false
		var offset:=(bytes.size()+pos-launches)>>2
		if offset>65535 or pos+12+4*rows>packet.size(): return false
		patches.append(run)
		patches.append(offset)
		previous=index
		pos+=12
		var prior:=0.0
		for j in rows:
			var value:=packet.decode_float(pos)
			if not (-8.001<=value-prior and value-prior<=8.001): return false
			if mode>=2: prior=value
			pos+=4
	for j in range(0,patches.size(),2):
		var run:=patches[j]
		bytes.encode_u16(run+28,patches[j+1])
		bytes[run+30]|=8
	bytes.append_array(packet)
	bytes.encode_u32(28,ROTATION)
	return true

# ORF9 inserts one orbit per cue immediately before the launches. All
# sample and rotation offsets are relative to the first launch and survive
# this insertion. Validate the whole sparse packet before editing the page.
static func apply_paths(bytes: PackedByteArray, base: int, packet: PackedByteArray) -> bool:
	if base<131104 or base>bytes.size() or packet.size()<4: return false
	if bytes.decode_u32(28) not in [DIMENSIONS,SAMPLED_SIZES,SAMPLED_COLORS,ROTATION]: return false
	var count:=bytes.decode_u32(8)
	var launches:=base+count*(RUN_BYTES+CURVE_BYTES+MOTION_BYTES)
	if count<1 or count>512 or launches>bytes.size() or bytes.size()+count*ORBIT_BYTES>393216: return false
	var cues:=packet.decode_u16(0)
	var children:=packet.decode_u16(2)
	if not cues or cues>count or packet.size()!=4+cues*20+children*16: return false
	var total:=0
	for i in count:
		var run:=base+i*RUN_BYTES
		var births:=bytes.decode_u16(run+2)
		if births and bytes.decode_u16(run)!=total: return false
		total+=births
	if launches+total*LAUNCH_BYTES>bytes.size(): return false
	var previous:=-1
	var orbits:=PackedByteArray()
	orbits.resize(count*ORBIT_BYTES)
	var has_orbit:=false
	for j in cues:
		var pos:=4+j*20
		var index:=packet.decode_u16(pos)
		var facing:=packet[pos+2]
		if index<=previous or index>=count or facing>2 or packet[pos+3]: return false
		var run:=base+index*RUN_BYTES
		var flags:=bytes.decode_u16(run+30)
		if flags not in [5,6,13,14] or not bytes.decode_u16(run+2): return false
		var axis:=Vector3(packet.decode_float(pos+4),packet.decode_float(pos+8),packet.decode_float(pos+12))
		var rate:=packet.decode_float(pos+16)
		if not (-8<=rate and rate<=8) or not axis.is_finite(): return false
		if rate:
			if not flags&8 or absf(axis.length_squared()-1.0)>0.0001: return false
			has_orbit=true
		elif not facing or axis!=Vector3.ZERO: return false
		for b in ORBIT_BYTES: orbits[index*ORBIT_BYTES+b]=packet[pos+4+b]
		previous=index
	if children and not has_orbit: return false
	previous=-1
	var starts:=4+20*cues
	for j in children:
		var pos:=starts+j*16
		var index:=packet.decode_u32(pos)
		if index<=previous or index>=total: return false
		for k in 3:
			var value:=packet.decode_float(pos+4+k*4)
			if not (-4096<=value and value<=4096): return false
		previous=index
	for j in cues:
		var pos:=4+j*20
		bytes[base+packet.decode_u16(pos)*RUN_BYTES+30]|=packet[pos+2]<<4
	for j in children:
		var pos:=starts+j*16
		var dest:=launches+packet.decode_u32(pos)*LAUNCH_BYTES+8
		for b in 12: bytes[dest+b]=packet[pos+4+b]
	var payload:=bytes.slice(launches)
	bytes.resize(launches)
	bytes.append_array(orbits)
	bytes.append_array(payload)
	bytes.encode_u32(28,PATHS)
	return true

# ORFA stores one 32-bit offset per cue after the orbits. The offsets,
# including the older size, paint and rotation offsets, start at launch 0.
# Validate before inserting the directory so a bad packet is atomic.
static func apply_poses(bytes: PackedByteArray, base: int, packet: PackedByteArray) -> bool:
	if base<131104 or base>bytes.size() or packet.is_empty(): return false
	var format:=bytes.decode_u32(28)
	if format not in [DIMENSIONS,SAMPLED_SIZES,SAMPLED_COLORS,ROTATION,PATHS]: return false
	var count:=bytes.decode_u32(8)
	if count<1 or count>512: return false
	var orbits:=base+count*(RUN_BYTES+CURVE_BYTES+MOTION_BYTES)
	var launches:=orbits+(count*ORBIT_BYTES if format==PATHS else 0)
	var padding:=0 if format==PATHS else count*ORBIT_BYTES
	if launches>bytes.size() or (bytes.size()-launches)%4: return false
	if bytes.size()+padding+count*4+packet.size()>393216: return false
	var directory:=PackedByteArray()
	directory.resize(padding+count*4)
	var previous:=-1
	var pos:=0
	while pos<packet.size():
		if pos+POSE_HEADER>packet.size(): return false
		var index:=packet.decode_u16(pos)
		var rows:=packet[pos+2]
		var mode:=packet[pos+3]
		var scales:=packet.decode_u32(pos+44)
		if index<=previous or index>=count or mode>4: return false
		var run:=base+index*RUN_BYTES
		var first:=bytes.decode_u16(run)
		var number:=bytes.decode_u16(run+2)
		var flags:=bytes.decode_u16(run+30)
		if (flags&15) not in [5,6,13,14] or not number or launches+(first+number)*LAUNCH_BYTES>bytes.size(): return false
		if rows:
			if flags>>4 or (mode==0 and rows!=1) or (mode==1 and (rows<2 or rows>128)): return false
			if mode>=2:
				for j in range(first,first+number):
					if bytes[launches+j*LAUNCH_BYTES+2]!=rows: return false
		elif mode or not scales: return false
		if scales:
			var cue:=131104+20*index
			if format!=PATHS or not bytes.decode_float(orbits+index*ORBIT_BYTES+12): return false
			if scales!=1 and scales!=bytes.decode_u16(cue+2)-bytes.decode_u16(cue): return false
		var end:=pos+POSE_HEADER+8*rows+12*scales
		if end>packet.size(): return false
		for k in 10:
			var value:=packet.decode_float(pos+4+4*k)
			if not rows and k<4 and value!=0.0: return false
			if k<2:
				if not (-8<=value and value<=8): return false
			elif k<4:
				if not (0<=value and value<=1): return false
			elif k<7:
				if not (-16<=value and value<=16): return false
			elif not (0.009999999776482582<=value and value<=12): return false
		for axis in 2:
			var prior:=0.0
			for j in rows:
				var angle:=packet.decode_float(pos+POSE_HEADER+4*(axis*rows+j))
				if not (absf(angle-prior)<=8.001): return false
				if mode>=2: prior=angle
		for k in range(pos+POSE_HEADER+8*rows,end,4):
			if not (absf(packet.decode_float(k))<=128): return false
		directory.encode_u32(padding+4*index,bytes.size()-launches+pos)
		previous=index
		pos=end
	var payload:=bytes.slice(launches)
	bytes.resize(launches)
	bytes.append_array(directory)
	bytes.append_array(payload)
	bytes.append_array(packet)
	bytes.encode_u32(28,POSES)
	return true

static func apply_tints(bytes: PackedByteArray, colors: String) -> bool:
	if bytes.size()<131104 or bytes.decode_u32(28)!=RUBY: return false
	var count:=bytes.decode_u32(8)
	if count<1 or count>512 or colors.length()!=count*6: return false
	var cue_end:=131104+20*count
	var start:=cue_end+8*bytes.decode_u32(12)+((2*bytes.decode_u32(16)+3)&~3)+((bytes.decode_u32(20)+3)&~3)
	var at:=start+16+8*bytes.decode_u32(4)
	if at>bytes.size() or not colors.is_valid_hex_number(false): return false
	for i in count:
		var cue:=131104+i*20
		var frames:=bytes.decode_u16(cue+2)-bytes.decode_u16(cue)
		var color:=colors.substr(i*6,6).hex_to_int()
		if frames<1 or at+frames*20>bytes.size(): return false
		if color:
			if bytes.decode_u16(cue+10): return false
			for k in frames:
				var off:=at+k*20+16
				var rgba:=bytes.decode_u32(off)
				if (rgba&0xffffff)!=0xffffff: return false
				bytes.encode_u32(off,(rgba&0xff000000)|color)
		at+=frames*20
	return at==bytes.size()

static func _cycle_end(packet: PackedByteArray, pos: int, tiles: int) -> int:
	var rows:=packet[pos+2]
	var clock:=packet[pos+3]
	var cells:=packet[pos+4]
	var keys:=packet[pos+5]
	var first:=packet.decode_u16(pos+6)
	if rows>128 or keys>32 or not (rows or keys): return -1
	var padded:=(rows+3)&~3
	var at:=pos+8+padded
	var end:=at+(12+16*keys if keys else 0)
	if end>packet.size(): return -1
	if rows:
		if cells not in [2,4,8] or first+cells>tiles or (rows==1 and clock!=SIZE_AGE): return -1
		for j in padded:
			if packet[pos+8+j]>=(cells if j<rows else 1): return -1
	elif clock or cells or first: return -1
	if keys:
		var prior:=-360
		for j in keys+1:
			if j:
				var start:=packet.decode_s16(at)
				var stop:=packet.decode_s16(at+2)
				if start<prior or stop<start or stop>360: return -1
				prior=start
				at+=4
			for axis in 3:
				if not (absf(packet.decode_float(at+axis*4))<=64): return -1
			at+=12
	return end

static func _uv_end(packet: PackedByteArray, pos: int) -> int:
	var samples:=0
	for j in 3:
		var count:=packet[pos+2+j*2]
		if count>128 or (not count and packet[pos+3+j*2]): return -1
		samples+=count*(1 if j==2 else 2)
	var end:=pos+28+4*samples
	if not samples or end>packet.size(): return -1
	for at in range(pos+8,end,4):
		if not (absf(packet.decode_float(at))<=16): return -1
	return end

# ORFB and ORFC use the same sparse cue directory. Fill missing
# directories with zeroes so offsets stay relative to the first launch.
static func apply_cycles(bytes: PackedByteArray, base: int, packet: PackedByteArray, uv:=false) -> bool:
	if base<131104 or base>bytes.size() or packet.is_empty(): return false
	var format:=bytes.decode_u32(28)
	if format!=CYCLES and format not in [DIMENSIONS,SAMPLED_SIZES,SAMPLED_COLORS,ROTATION,PATHS,POSES]: return false
	if format==CYCLES and not uv: return false
	var count:=bytes.decode_u32(8)
	if count<1 or count>512: return false
	var seq:=131104+count*20+bytes.decode_u32(12)*8
	seq+=((bytes.decode_u32(16)*2+3)&~3)+((bytes.decode_u32(20)+3)&~3)
	if seq+16>base: return false
	var grid:=bytes.decode_u32(seq+4)
	if grid not in [4,8,16]: return false
	var prior:=0
	if format==PATHS: prior=ORBIT_BYTES
	if format==POSES: prior=ORBIT_BYTES+4
	if format==CYCLES: prior=ORBIT_BYTES+8
	var padding:=count*(ORBIT_BYTES+(8 if uv else 4)-prior)
	var launches:=base+count*(RUN_BYTES+CURVE_BYTES+MOTION_BYTES+prior)
	if launches>bytes.size() or (bytes.size()-launches)%4: return false
	if bytes.size()+padding+count*4+packet.size()>393216: return false
	var directory:=PackedByteArray()
	directory.resize(padding+count*4)
	var pos:=0
	var previous:=-1
	while pos<packet.size():
		if pos+8>packet.size(): return false
		var index:=packet.decode_u16(pos)
		if index<=previous or index>=count: return false
		var run:=base+index*RUN_BYTES
		if not (bytes.decode_u16(run+30)&4) or not bytes.decode_u16(run+2): return false
		var end:=_uv_end(packet,pos) if uv else _cycle_end(packet,pos,grid*grid)
		if end<0: return false
		directory.encode_u32(padding+index*4,bytes.size()-launches+pos)
		previous=index
		pos=end
	var payload:=bytes.slice(launches)
	bytes.resize(launches)
	bytes.append_array(directory)
	bytes.append_array(payload)
	bytes.append_array(packet)
	bytes.encode_u32(28,TEXTURE if uv else CYCLES)
	return true

# The compiled page already has a color per key. Use that space for the
# material multiplier and preserve the original cue's fade envelope.
static func apply_materials(bytes: PackedByteArray, packet: PackedByteArray) -> bool:
	if bytes.size()<131104 or bytes.decode_u32(28)!=RUBY or packet.is_empty(): return false
	var count:=bytes.decode_u32(8)
	var frames:=bytes.decode_u32(4)
	if count<1 or count>512 or frames<2 or frames>360: return false
	var start:=131104+20*count+8*bytes.decode_u32(12)+((2*bytes.decode_u32(16)+3)&~3)+((bytes.decode_u32(20)+3)&~3)
	var pos:=start+16+8*frames
	if pos>bytes.size() or pos+20*bytes.decode_u32(start+8)!=bytes.size(): return false
	var offsets: Array[int]=[]
	for i in count:
		var cue:=131104+20*i
		var stop:=bytes.decode_u16(cue+2)
		var length:=stop-bytes.decode_u16(cue)
		if length<=0 or stop>frames: return false
		offsets.append(pos)
		pos+=length*20
	if pos!=bytes.size(): return false
	# Validate the whole packet before making any change to a key.
	var at:=0
	var previous:=-1
	while at<packet.size():
		if at+12>packet.size(): return false
		var i:=packet.decode_u16(at)
		if i<=previous or i>=count: return false
		var cue:=131104+20*i
		if not bytes.decode_u16(cue+10) or bytes.decode_u32(cue+16)!=packet.decode_u16(at+2): return false
		if bytes.decode_u16(cue)!=packet.decode_u16(at+4): return false
		var length:=packet.decode_u16(at+6)
		if bytes.decode_u16(cue+2)-bytes.decode_u16(cue)!=length: return false
		if packet[at+8]<1 or packet[at+8]>4 or packet[at+9]: return false
		var samples:=packet.decode_u16(at+10)
		if samples!=1 and samples!=length: return false
		previous=i
		at+=12+4*samples
	if at!=packet.size(): return false
	at=0
	while at<packet.size():
		var i:=packet.decode_u16(at)
		var samples:=packet.decode_u16(at+10)
		bytes.encode_u16(131104+20*i+18,0x4e00|packet[at+8])
		for frame in packet.decode_u16(at+6):
			var dest:=offsets[i]+20*frame+16
			var color:=at+12+4*(frame%samples)
			# Table RGBA, little-endian page 0xAARRGGBB.
			for component in 4:
				var source:=color+(2-component if component<3 else 3)
				bytes[dest+component]=roundi(bytes[dest+component]*packet[source]/255.0)
		at+=12+4*samples
	return true

# Six single-texture PICA stages, each with source, operands, operation
# and constant. Unit 1 and 2 textures are not bound on attack draws.
static func valid_combiner(packet: PackedByteArray, at: int) -> bool:
	if at<0 or at+COMBINER_BYTES>packet.size(): return false
	if packet.decode_u16(at+4) not in [0,0x100,0x800] or packet.decode_u16(at+6) not in [0x10,0x61]: return false
	for stage in range(at+8,at+COMBINER_BYTES,16):
		var sources:=packet.decode_u32(stage)
		if sources&0xf000f000: return false
		for shift in [0,4,8,16,20,24]:
			if ((sources>>shift)&15) not in [0,1,2,3,13,14,15]: return false
		if packet.decode_u32(stage+4) not in [0,8,0x200,0x142200,0x160200,0x162200]: return false
		if packet.decode_u32(stage+8) not in [0,1,4,8,9,0x10000,0x10001,0x40001]: return false
	return true

# A mesh table is independent of the particle format. Put it just after
# the camera and cue keys, leaving all particle offsets relative to runs.
static func apply_mesh(bytes: PackedByteArray, base: int, packet: PackedByteArray) -> bool:
	if base<131104 or base>bytes.size() or base%4 or packet.size()<4 or bytes.decode_u32(28)&MESH_FLAG: return false
	var count:=bytes.decode_u32(8)
	var points:=131104+20*count
	var vertices:=bytes.decode_u32(12)
	var fixes:=packet.decode_u16(0)
	var tracks:=packet.decode_u16(2)
	var begin:=4+fixes*4
	if not count or count>512 or points+vertices*8>base or not tracks or tracks>count or begin>packet.size(): return false
	var size:=4+count*4+packet.size()-begin
	if bytes.size()+size>393216: return false
	var previous:=-1
	for at in range(4,begin,4):
		var j:=packet.decode_u16(at)
		if j<=previous or j>=vertices or absi(packet.decode_s8(at+2))>16 or absi(packet.decode_s8(at+3))>16: return false
		previous=j
	var directory:=PackedByteArray()
	directory.resize(4+count*4)
	directory.encode_u32(0,size)
	previous=-1
	var pos:=begin
	for n in tracks:
		if pos+16>packet.size(): return false
		var i:=packet.decode_u16(pos)
		if i<=previous or i>=count: return false
		var cue:=131104+20*i
		if not bytes.decode_u16(cue+10) or packet.decode_u16(pos+2)>=bytes.decode_u16(cue+2)-bytes.decode_u16(cue): return false
		var samples:=packet.decode_u16(pos+4)
		if not samples or samples>360 or packet[pos+6]>15 or packet[pos+7]>15: return false
		if packet.decode_s16(pos+8)<=0 or packet.decode_s16(pos+10)<=0: return false
		directory.encode_u32(4+i*4,directory.size()+pos-begin)
		var combined:=(packet[pos+7]&8)!=0
		pos+=16+4*samples
		if combined:
			if not valid_combiner(packet,pos): return false
			pos+=COMBINER_BYTES
		previous=i
	if pos!=packet.size(): return false
	# The two signed tile numbers restore the unwrapped UV on each
	# affected vertex. V3 stored only the fractional part.
	for at in range(4,begin,4):
		var point:=points+8*packet.decode_u16(at)
		bytes[point+5]=packet[at+2]
		bytes[point+6]=packet[at+3]
	var runs:=bytes.slice(base)
	bytes.resize(base)
	bytes.append_array(directory)
	bytes.append_array(packet.slice(begin))
	bytes.append_array(runs)
	bytes.encode_u32(28,bytes.decode_u32(28)|MESH_FLAG)
	return true

# Attack joints follow the optional UV section. Validate the complete
# directory before moving the particle data or setting the format bit.
static func apply_skeleton(bytes: PackedByteArray, base: int, packet: PackedByteArray) -> bool:
	if base<131104 or base>bytes.size() or base%4 or bytes.decode_u32(28)&SKELETON_FLAG: return false
	var count:=bytes.decode_u32(8)
	if count<1 or count>512 or base<131104+20*count or bytes.size()+packet.size()>SKELETAL_LIMIT: return false
	var pos:=4+4*count
	if pos>=packet.size() or packet.decode_u32(0)!=packet.size(): return false
	for i in count:
		var offset:=packet.decode_u32(4+4*i)
		if not offset: continue
		if offset!=pos or pos+12>packet.size() or packet.decode_u16(pos)!=i: return false
		var cue:=131104+20*i
		var corners:=packet.decode_u16(pos+2)
		var ticks:=packet.decode_u16(pos+4)
		var poses:=packet.decode_u16(pos+6)
		var joints:=packet[pos+8]
		var blends:=packet[pos+9]
		if corners==0 or corners!=bytes.decode_u16(cue+10): return false
		if ticks!=2*(bytes.decode_u16(cue+2)-bytes.decode_u16(cue)) or ticks>720 or not poses or poses>ticks: return false
		if joints<1 or joints>32 or blends>64 or packet[pos+10]<5 or packet[pos+10]>14 or packet[pos+11]: return false
		pos+=12
		if blends or joints>1:
			if pos+corners>packet.size(): return false
			var limit:=blends if blends else joints
			for j in corners:
				if packet[pos+j]>=limit: return false
			pos+=(corners+3)&~3
		if pos+8*blends+ticks*2+24*joints*poses>packet.size(): return false
		for j in blends:
			var total:=0
			for k in 4:
				if packet[pos+k]>=joints: return false
				total+=packet[pos+4+k]
			if total!=100: return false
			pos+=8
		for j in ticks:
			if packet.decode_u16(pos+2*j)>=poses: return false
		pos+=ticks*2+24*joints*poses
	if pos!=packet.size(): return false
	var runs:=bytes.slice(base)
	bytes.resize(base)
	bytes.append_array(packet)
	bytes.append_array(runs)
	bytes.encode_u32(28,bytes.decode_u32(28)|SKELETON_FLAG)
	return true

# One shared path for all nodes of an emitter. Validate the target model,
# key offset, lifetime and the entire directory before inserting any data.
static func apply_links(bytes: PackedByteArray, base: int, packet: PackedByteArray) -> bool:
	if base<131104 or base>bytes.size() or base%4: return false
	var flags:=bytes.decode_u32(28)
	if flags&LINKS_FLAG or (flags&~(MESH_FLAG|SKELETON_FLAG)) not in [PARTICLES,CURVES,MOTION,DIMENSIONS,SAMPLED_SIZES,SAMPLED_COLORS,ROTATION,PATHS,POSES,CYCLES,TEXTURE]: return false
	var count:=bytes.decode_u32(8)
	var limit:=LINKED_LIMIT if flags&SKELETON_FLAG else 393216
	if count<1 or count>512 or base<131104+20*count or bytes.size()+packet.size()>limit: return false
	if bytes.size()-base<RUN_BYTES*count: return false
	var pos:=(2*(count+1)+3)&~3
	if pos>=packet.size() or packet.decode_u16(0)!=packet.size(): return false
	if count%2==0 and packet.decode_u16(2*count+2): return false
	var keys: Array[int]=[]
	var key:=0
	for i in count:
		keys.append(key)
		var cue:=131104+20*i
		var length:=bytes.decode_u16(cue+2)-bytes.decode_u16(cue)
		if length<=0 or bytes.decode_u16(cue+2)>bytes.decode_u32(4): return false
		key+=length
	var i:=0
	while i<count:
		var offset:=packet.decode_u16(2+2*i)
		if not offset:
			i+=1
			continue
		if offset!=pos or pos+12>packet.size() or packet.decode_u16(pos)!=i: return false
		var width:=packet.decode_u16(pos+2)
		var model:=packet.decode_u16(pos+4)
		var stop:=packet.decode_u16(pos+8)
		var samples:=packet.decode_u16(pos+10)
		if not width or i+width>count or model>=count or packet.decode_u16(pos+6)!=keys[model]: return false
		var parent:=131104+20*model
		var emitter:=131104+20*i
		var start:=bytes.decode_u16(emitter)
		if not bytes.decode_u16(parent+10) or bytes.decode_u16(parent)>start: return false
		if stop<=start or stop>bytes.decode_u16(parent+2) or stop>bytes.decode_u16(emitter+2): return false
		if samples!=1 and samples!=2*(stop-start): return false
		for j in range(i,i+width):
			var cue:=131104+20*j
			if packet.decode_u16(2+2*j)!=pos or bytes.decode_u16(cue+10) or bytes.decode_u16(cue+6)==3: return false
			if bytes.decode_u32(cue)!=bytes.decode_u32(emitter) or bytes.decode_u16(cue+16)!=bytes.decode_u16(emitter+16): return false
			if not (bytes.decode_u16(base+j*RUN_BYTES+30)&1): return false
		pos+=12+((6*samples+3)&~3)
		i+=width
	if pos!=packet.size(): return false
	var runs:=bytes.slice(base)
	bytes.resize(base)
	bytes.append_array(packet)
	bytes.append_array(runs)
	bytes.encode_u32(28,flags|LINKS_FLAG)
	return true

# The first 64 characters bind these modes to one exact compressed page.
static func apply_surface_modes(row: Dictionary, part: String, bytes: PackedByteArray, tints: Dictionary={}, particles: Dictionary={}, curves: Dictionary={}, motions: Dictionary={}, sizes: Dictionary={}, colors: Dictionary={}, rotations: Dictionary={}, paths: Dictionary={}, poses: Dictionary={}, cycles: Dictionary={}, uv_tracks: Dictionary={}, mesh_tracks: Dictionary={}, skeletons: Dictionary={}, links: Dictionary={}, materials: Dictionary={}) -> bool:
	var modes=row.get("surface_modes",{})
	if not modes is Dictionary: return false
	if not modes.has(part): return true
	if bytes.size()<131104 or bytes.decode_u32(28)!=RUBY: return false
	var count:=bytes.decode_u32(8)
	var field=modes[part]
	if not field is String or count<1 or count>512 or field.length()!=64+2*count or 131104+20*count>bytes.size(): return false
	var original=row.get(part) if part in ["presentation","alternate"] else row.get("variants",{}).get(part)
	if not original is String or field.left(64)!=original.sha256_text(): return false
	var flags: PackedByteArray=field.substr(64).hex_decode()
	if flags.size()!=count: return false
	for i in count:
		var at:=131104+i*20
		var mode:=flags[i]
		if bytes.decode_u16(at+18)!=0: return false
		if bytes.decode_u16(at+10):
			if mode: return false
		elif (mode & 7)<1 or (mode & 7)>5 or mode>13: return false
	for i in count:
		if flags[i]: bytes.encode_u16(131104+i*20+18,0x4d00|flags[i])
	var digest: String=field.left(64)
	if tints.has(digest) and not apply_tints(bytes,tints[digest]): return false
	if materials.has(digest) and not apply_materials(bytes,Marshalls.base64_to_raw(materials[digest])): return false
	var base:=bytes.size()
	if particles.has(digest):
		var tracks:=PackedByteArray()
		if curves.has(digest):
			tracks=Marshalls.base64_to_raw(curves[digest])
			if tracks.is_empty(): return false
		var motion:=PackedByteArray()
		if motions.has(digest):
			motion=Marshalls.base64_to_raw(motions[digest])
			if motion.is_empty(): return false
		if not append_particles(bytes,Marshalls.base64_to_raw(particles[digest]),tracks,motion): return false
		if sizes.has(digest) and not apply_sizes(bytes,base,Marshalls.base64_to_raw(sizes[digest])): return false
		if colors.has(digest) and not apply_colors(bytes,base,Marshalls.base64_to_raw(colors[digest])): return false
		if rotations.has(digest) and not apply_rotation(bytes,base,Marshalls.base64_to_raw(rotations[digest])): return false
		if paths.has(digest) and not apply_paths(bytes,base,Marshalls.base64_to_raw(paths[digest])): return false
		if poses.has(digest) and not apply_poses(bytes,base,Marshalls.base64_to_raw(poses[digest])): return false
		if cycles.has(digest) and not apply_cycles(bytes,base,Marshalls.base64_to_raw(cycles[digest])): return false
		if uv_tracks.has(digest) and not apply_cycles(bytes,base,Marshalls.base64_to_raw(uv_tracks[digest]),true): return false
	if mesh_tracks.has(digest):
		if not apply_mesh(bytes,base,Marshalls.base64_to_raw(mesh_tracks[digest])): return false
		base+=bytes.decode_u32(base)
	if skeletons.has(digest):
		if not apply_skeleton(bytes,base,Marshalls.base64_to_raw(skeletons[digest])): return false
		base+=bytes.decode_u32(base)
	if links.has(digest): return apply_links(bytes,base,Marshalls.base64_to_raw(links[digest]))
	return true

# Exact transitions from the first release to the directional beam pages.
# Neither another custom animation nor a changed charge track is replaceable.
const BEAM_UPDATES := {
	58:["b7a3f41587f6d7f42692d21a98fd7156f95c7e8405b01747dc669e86665c2ad9","4352ac857393c2dcebe6779a1f923adda8acb08b62630beeb09025aec0ce90dc"],
	63:["021eb74808392b1b1453f9493a4fe269a1b4dae5213eb3022be72f2dc9d9c3ce","b01809345cf6d69c2c310c21ef4e69e1756d911c342d125d4d58a6c1a15b6322"],
	76:["4f8a493629ec180fd20e6a31b57a28cbf92ee482e4bd4f6aeebefe231ee5ac02","6937e74071ccd9f2439d5d35025d6836d6dbd165093f1843017a92e5319ba322"],
}

# SHA-256 of the concatenated old and new page digests. Negative IDs
# identify charge pages. Restrict replacements to known version pairs.
const SOUND_UPDATES := {
	5:"a556395c827f9778de0cb66805849fa24d81f3c68fb54b2062f2721e514b983c",
	-13:"eb3422a9f6d77a2144d3015356a58e89868fbaa9e5d4b040f092aeeb872a8975",
	16:"472bb8dd514162dfaa6db2cce87ec5d3525f4447d44dab8368fd9c6710528a8f",
	18:"bdbc0b1c6d65e5020cb0ebb28962288ec8afb316dafcf20e8636575c74803c00",
	25:"50b3a294fbe2ea24a4b9b52f7fbdee84e798339d2a93dbc4c4a215e000e3c7dd",
	37:"79671410dbeff2535e25e951a0239ffdd513692e9fda9f49bea87eba9ff54972",
	53:"73463cd6a15001a62ffa9b773cb7f67d28e40a8cc8df21c65a020b3cced6e722",
	56:"efd6b159251b165b03192b474187e56e35b0e3292ca7311dcbff8cbac33bcc65",
	57:"674f5b8058344b2af052998ae301e8534bc390c95b3bdcd2f124bf05f027e5f6",
	63:"72583eed7d6fd04dbffa8c1ea756dad3be079459ebd2eee76dddaabe6f2917fa",
	69:"a8f058f4dfbd8d392c4218068084858dde52ce50a4d7f7503e0bdac89f2fdda2",
	70:"baddd16a69936a2e76b4dda437a04785ddb0b96aeb9683383ff6241d6d74debc",
	71:"9665c8e39f88466153b4468a327ff21e67e7631ae255cfc5afb33b23b81896e2",
	75:"9087e8467ade37d6f3a33dc14e5413f1acd3db44834d22641944852d3acfb003",
	89:"721f23f0399b0519b3b65a94ae70816203d53aee6c4329dac02858fac985e58f",
	91:"2228ee6155590a614cf4e242743acc18623cec0bfe0c1f381e178f963eefb083",
	-91:"736725255ce9b9d30bc775adc9ecd2f532c35b0ea7b462b107da1a29744c85ec",
	96:"194bcb4997d63dc61aa9933450ff1355ad585248101f3608e71fef438a7acc97",
	127:"2f8ca1ba05f37e0202ae74c3ee7f6f7097c245a3cc2b1a380d2e7ef3f70303e2",
	129:"e6c198e201c483aa7b577a6ede290fbf3e6c23b7eba0237b993c130c934b4a92",
	130:"9c3c5c75df9b33120b62a3ede9f43d90d22fb4e447951146e1d5a4862f83f9bd",
	136:"154d42b80622bda7b8f1b339fdd753bec33e95248623fe8819d22d0e8a4efa4b",
	143:"5f53eda0d292fb14b42fdbce625b96061ada3ae57dfd109d08ce17d7e2ff5826",
	148:"67d9f11f6f0123c5dcf0468e1ff60196abdcae4b0dd1a1c1694be3a2fb1696bf",
	151:"4540e6d7bcab6dc228bfa7902fd94e75785b7b8f1e61d248ce4903f6a292d9d6",
	153:"244c8cd892ce0fa0eb80bd5d8a67fc96966ec1accd149ffe1641064f810887a5",
	157:"f1d7e65a30dfa513ca23343653911c8c4dbdbdff3a9e3a0c405115e08e21a2ab",
	159:"13db8a701099b5a337ae67d7b6bce120812aa7375d31d6571fcdc4feaec7efc9",
	161:"e05253e2395d83483723f3d8fbc9ff2dbea69176c537b900d6f6ab7b539386b9",
	166:"88b2f9b4950088216ffb42b13f74c893a15332dfd310cfe23b45e727e910701e",
	169:"bb56af3b16a547dece84a02674ce05c5bb68f5055a0dac52d3261a9fda270f26",
	174:"957b4fe1a07f109124b6f705d56cec45b0897818243e57c89f41dd0223b1f86e",
	175:"586aad14b0e9d8c31f5287e9a30f135376897ca99c7a912ead0c08eab6a438b0",
	177:"b2016a54b288d48ffff37779b365d2f19839a92cc137eb3dfebf7c1d995533bd",
	178:"722a947b5004543f14b9a362da82bf337945cfd7c0441c59fadde5a0c0797567",
	186:"bb2e610fe11db63524953c48a48654a1638dc75f71d012c775772bbe4c64a1c5",
	187:"90e6f530a870ac8c0dfa601b5f31ebdacf2ca443dba0af1e6101cb2d8a03ea49",
	188:"34a2bb4a9af4375072373791740cbcffb7bec1a72811bd9b34573044ea4db61c",
	192:"668e8fe2569bd6ce8b693951775a7249b41612d864e2b1f94d22b992f23ba851",
	195:"df59c7bad7fece465c57b1d4882a1424856ed2da6ffdeedf558cff8dfb3e77c3",
	199:"d1e0bebacebdb5f6181855c242015f2b98617532f371da88b9b4582ee93f8528",
	200:"2bde1e8a88480f52a9c36135dad8a4ee3e54e09f4556bb1805de09ebdc518451",
	201:"1e83270369d0e5e8af1ec712ac6ba08795d8e85247201fa62d3d775feae403b9",
	202:"3f22cb8c1e3307da7dc3ced07da3c66e5182e139173bf0a48d33c9335915c9c4",
	204:"2f4164328ca9a764f36d9d36ccd5f55fb77acab6ed7613272d0e41c51c82a1fd",
	213:"c362735d5076f5e822e5d386c23c0aef6b7ea6851f940114eb4f51e0fbd62aeb",
	215:"5cc897455eecb4312c71fc12e96f17f2d822bf8f1134fb8e9b8930436315b14c",
	218:"98ff117477199c4c8c4efceaa3c166c0188daad44b755538ca8971943b5274bb",
	220:"d2c9cdfc94037b79945e53701b18852a401511236701146536b55e2cb6d55ff8",
	221:"ca232cd9c6a09dfa59008713a3a1f7e399226b7a02eee8bdc3af6b2eb9fee4ac",
	223:"ca07c80865142179f135ee85fc7712cced06452f11f9b7a826639f38f1f84743",
	225:"2ce8f30a88fb407860d6a96bbe515eaf9317a3a2e3b6a319872877db2ddd5c2c",
	228:"6759ce2275fef3e52eea57002efadeaa536a8bb6e4ec1062b54203863ed07348",
	230:"8ea536bed9751a44c9692364887b1a67e329b59135ffaf3cb33885b6a9866aed",
	234:"8e47e7ed0b6b6ef0e8a8b8d8ced57af4f6a114cf9fb459514f09c5c65746936e",
	235:"9edaf4016df6127a0e0ec661d146a0a7619427df60e92b4bc7e579222288d541",
	236:"6bcff031a7f4b522495e53e4ed27e2417dc0a6691b2fc81d672e9e92b8eb9c3d",
	237:"310d01f1374c6d2577cf002334e4b020a50859fc223621dccac2d511a7de5466",
	238:"6525786a88159eaefd3ac26985f2539835610171d1c7d2100af1edd3becc6527",
	239:"de22f8e4edd748a8a00afc00b7ab6027464132bef00f728f9ea4916c2903f87a",
	240:"b4356ea9bbb5053a2083114ffd9c2d83b0cb600940138699b47df00350094f43",
	241:"2dd960aebd7633074848218ddbbb61a96e88e4792bd29a1a5bc078d2f7f5da9a",
	244:"f8192ecbcc57141112df488c674e2ad7c6ce7cac1057dd3fd89a76a3834df0a8",
	245:"26e63decc55240eb59ab1cb5f9d6b28bf381f1feec7235378a3483bbc0b95bb0",
	250:"e00d84408e37fdecac37a6709fea4b1bde50fb0a670be54183efae596dfbb4e1",
	253:"4cedc1aa69db13f255b4df4148faddd1449d3e46e04996463577893605977212",
	258:"58dfe13ba6c88cae26a81f542ff04b355b578d247264bc7197694a43adbff3f9",
	263:"186c760fd09d595255a5f3f5193ec3e019557357c88a0467e1beca294e3b8ce9",
	264:"b6f742cce5f5c27533e763d630f0caaf60bb274d4fd9b2c269497e5b97e3be14",
	268:"46d301b6bebb7810b7f0f17c8aca30d46a61a8f2908876994f0cee13dbdfe4c4",
	283:"685ebbdc33de63a3ad9bf87ac30c8654d7c153b1a0b8ae6d43ac921a5333cbc5",
	284:"54a0ab8219470c7721e7688afb887f487c7073033c68b052d2d8d5f5403561a3",
	295:"e1ff8efc2b4d252c042d649eb7f0c9a73948e1351f4a811798e070a22e1432b2",
	304:"76a6d685fdba32dfd8c2072eb9636aa75cf705138413d0c0790b8d6ed045a6fd",
	308:"5355330c0fc73243bd0c931e43b273929316f1fad8f018c9de83975452e211ee",
	309:"2943fdef68316a64d310acb1a0b41171876d31a82c556e3bbafa83481fe37f31",
	310:"5e9d590cb469521a1b7fba1db1a92209f0e4ef2e20c10b204fef1cd2dee42cea",
	313:"348cac7ffbf64ef0b8ee6753b555aa7eaf663cdf8365722b1236d6b469575992",
	314:"be75551eb8e0dc5af34bf523c0dca85fb0528f4adfcc80efc08dbc1da3a60461",
	318:"e5000aa4db858cdaa356c3f76000c5aee0d72df4172c65ece96b760195799fc7",
	320:"8af748e02d17c45c3529d00d001bc7a918507d298e3034ae9556307fc866b81f",
	322:"7b0fea547080f37bec9ad07176af30b338ab765ac8acb6206137c27bd551622c",
	323:"2b57876e9a8bb9b645c4ab4eaa9438eedca647f4720a882beaee469e8ba94018",
	327:"432a7be3ecd34dd9df04e6444a461f9e34d259e99650a49dd72d222414a5e724",
	328:"e1ca47724667d40be8ff3636332c61f06cd329308238b07d40595b5bd581ab1c",
	330:"e1462b2ba7a63a66bddec84e806dbedd65c057df95bec2abb7ed16e7af5ff40c",
	336:"35700e10f3ecc86b4123d35a3302fc23e7cb0a0d8450f4c57ef2e012064c115f",
	346:"79128c6e9810fb301c7b2f5ae312a40dca7cea9b9150a977061b3c994b6062bf",
	352:"31aa470f94a9b8fb8b5ca54615b23aa0c4a4f04430aaa5084f03c57a39318a5a",
	354:"921c549dad853bc7408c916c3d72442a10ba1b0e36206ca4cf6898fe9d4f8c9b",
	355:"6548ba5ad531dec82cc3d628a926f246fb8e4925ec8562043b49c40f385132a8",
	360:"adb1a71380443bba6fb74549a1f7cc92705ee41cce3f0b546ed56f7217324332",
	361:"3e3fb47dd3d3d5e6136d044b06a54143bbdfec146b1c40b08440d936ee5f3693",
	365:"f562fe6e636b417d4aa528a93c6ab019e79bc77399dc2beb683639870a24a64d",
	366:"eadb9045ff4e133739930f9d34a8ed82dd9aa0e395c99c2d259bb37ecb40013a",
	367:"d351909df6fbdf8b12473c2b267f757c23b9fdf48217e0ce3f386dacbcb9fad9",
	369:"a816f1524a2d117bfab4c39a839b701bf5b84bfec6d1ff70b6135d592805ae79",
	370:"c41474fa5e9c9caf83ff829543da69e22ee540b54f7954baffa56be45d23629a",
	371:"7bcdc87549b1c49e0fa4664d396aba21a3aa8f474536b633ef6a4ff6e9f32ea7",
	375:"dd40ba67de5eaeaf8d9f1d2945f62ea0fb6de4d2fb166944f1a7eee65cedd2c9",
	377:"ce490300065ba6c893cd06208cdad1cccbcf0987e30e650a89f04021efc5edf0",
	381:"6678650809dfc83a7c220b4de85fb0e66bd42bcd2e5775033e05d1893da26237",
	386:"a2966c7481c4ce22231ddebe57b8583c174df0f81ed531e773985a2a7184784e",
	392:"c23531dc9e1e37f0ef2521398cbdae16408003e8da1ab63838ba544f6568d763",
	394:"4f1b21e48d052f145c15f6b0e8cdb8569a0ad2e44a68488f34e75b1d60e5fe75",
	396:"ac0750aa1374dc645ab815bb38733579ee33521434d3754d5fc585fafa5c0039",
	398:"c240b01edec826f718e587b15764f6f49bfc6827cfc634b1b0294b0591c3b6a7",
	399:"411de509bcfb4614d67bbb385883e572869b5bfef66a059d14fe7e32a3be5913",
	402:"ffcaca5803b2a4ad2efdfde521412dfb5c125fcdae8a19676ec54eee5bddf98a",
	403:"e6c9bb939085e744f59b1db950d8f4ee2b40969065037021f100c8b0323afc57",
	405:"c2f15e219b7e686ec0f52160ab026df63c06cfc79ef18ef7f3a628594f652c69",
	406:"6107e0edb5b93e6ae3d89c1fcdec2d6d82f0cc446558cede6b57174c8e647084",
	407:"4f62902f683be5fcf62f95eea58d3511b2fedd411faa3bf3856ffb198eb2f5b4",
	412:"491b6ec11dd7d54a30dbb7eb2a1d269fe06614756b5fd1bca78f62baa69a7abc",
	413:"1be7ff7a36b04e8c4553284e71337481a3e93de4c0194f65347b7360fe0f4799",
	414:"f983451fdf458aa3bf638bdfc3e1503a8e4afc0d2bbcda42d832f22f4b6bf858",
	418:"9474f7b80b8d894b597c7ee19eaaa07727080951a01eaa2b72144461981b7056",
	419:"2247b2d5e3836c8cd0eea57694ff4d909b1e390c01a0db2efe62024891e13b6b",
	428:"498c183113cf21247858851af4e005de099d4e0028b95a96d990f7c5a725d613",
	429:"ccc8c04ebc6e033ff0c30fabb952e88b95f6effa759ed5b054f2f3ae341703de",
	432:"2eec40f959b9ee816a5605b7c803ab63dbf40e34975c82125e73f5821b208a23",
	434:"5d0be69d4069e50d12b384ad6b93f8433d14000b40aea9dc4bd9b356772d1a67",
	438:"9199d20c8538c5a0e8a5e82e44cb4a4f0f73b78b3331e12ca9ac334aaad8dd53",
	439:"64c1c89fdc4e7d7ffb3f630a6335e66b6f28d873579e2311234abf21772e98f9",
	445:"bb1776490d03ada0fa39460bdf2ff6c8185c8bdbcbcea103b292e7095da0874f",
	447:"1ce3bcc16e7592e8235385799e0f8be643df71ae9a57ba6b8b3d8555de84b736",
	449:"454b404dfc2b1a6907de0effd913ab6965169fd6e874021c33757e6f66c2b198",
	450:"ee8d0e1929c714aee04143d96eb22c1fd676a1779466dca9355daee16a1bd3bd",
	451:"cb68bd46d19d479e2b08a52a74856a4fa9b06ef266224dcc126e069d39350de0",
	453:"e48a5fac6b18e9ac244a00d5101b23be8a8c47771758aab575819eca1df46722",
	454:"3a2fd3bab2a2cb3579519c65f5b4b0d010457241dec54da28ae33fd6b8b1b989",
	457:"2ed2ff8366e87cd48167702d17143ed266398ba444def558535683edbb30a91e",
	460:"043f0b8c6ca57f05eceab69003601b90407d54ff03cfcd71c888e108af63101a",
	461:"24109bb98b7e80de43185db764c5de7d22ba8da7f151315efd4363d63c289b77",
	463:"eda43a2aea0b16f845d671f00a7dcb1ba7c9d2f06f9c936436f8b0cca8c04f9f",
	465:"653caf30e0538a53b9687b1bf1bd12d510eb531afab7aeef8ff62d9091e630df",
	466:"d321676246e2620c2ab4f9b0c5f4d98a8da4230e881fd735aa4c7d9e6cb3efc2",
	467:"dd5e19fece6229c287a519f387cde61312df9d7b0f5fe01b403918187c769146",
	474:"725a238a9dca4366d08fbff5ac92dfe72583d3398212966ff6bb82066cb52b05",
	476:"c808d707efc96c2a931c484dc9b36283f091bac65315088f8e27a951f38ef5c3",
	482:"383c94a8364ec63da185e7c91a28aff7b0073e1a3a4b0a2bfba108d13f4df4ca",
	483:"3dab51a3bfde61d7fd3f9a4ae2735df1f6b1665d1a71f8634840831fe6a65a9d",
	486:"8dc8e5c720ee2d225e5a67b5046c0b6be2b8ac072d703337e7637f7eb9dc880b",
	487:"1d6569c3fece02a69326508b1dad0071fe56376524cc3f26b2cdc2b69e5b4a7e",
	488:"1d6160af05699ba7998a9ac82fffbbea0e1e4f03e2a3aec239de13bcfc1c829c",
	489:"f263e4f6544c2855514f1a7684d9d0908f17f38ded53c7bbc4010990f987888b",
	497:"903313d6607b0403cb79ac2ea0842f3dc389fa21857c91dae4f7c0a05fa9fe13",
	502:"c2e4487118b034c331b37a3e572879cc5c60a761b7a4385060ded5f50d53acde",
	503:"d2de6ee2fb4d2ce864406be6f2e44990a11f7da2bf6356a4d88f447d80d912a2",
	505:"df2a96fbd21bee23debe3b68663d09f4f6fd39191dc4fe906b516e3d70eeda35",
	507:"135fb8e6731ab209d0aee49f4c784f01cb06c314719482746e8c0def06cb2b28",
	508:"9cb8da08975c580acfbd32afb766b20a078afcd56fbdb8c46d34c0107b164aff",
	512:"122d9a8de04a16040afc8dcf90801fffcae42239970c21ab368a0c5034b1446d",
	517:"0f2b3b5aea59743677696c7da470cdd0c6042cc94717b258ceee25294879054f",
	522:"e10a7a546278601b8654ed3e07ab09b1409274a7dd999553ed38bd1baa4b0c94",
	529:"23e914e47d71d54762fe122e2bda22d5a025f85394008c929a0442ef5ee7ea8f",
	535:"a2f90534b32b3673bf1743a6c666caa72e90a0c08171fb615497a21568143e3d",
	539:"bb7ba00ea71cc8b2e8735959f2d8fdb3fcead7ba2b520458f71e715dd077bf36",
	540:"9a9c1fb04291f7795b9cb88199a9bd43e3a65791c65fdea536fe2dd4a8e1edf9",
	542:"c2aaa6351438f52c42dc588851a9b178c43011c11e83fdf4d01bded022512b61",
	543:"0f3ccd3ecaa89bb2b82624fd35e154fb493fc745f83e6cd9b7394cb9219d7ad4",
	544:"a820ce4b24405cae0c02c44af3681e5b1a9a59b31f35e5429891f3c6d884d166",
	545:"0a9654dc4788beb368a874679a19abab641237a655aa699d8e0ae948235b658f",
	546:"e820677e3e7e35a7aec172707b49341a52b91080dbd7e19a3143394181c7e293",
	547:"991ab4f0781419e3fc5a6852b5996e68a3fc27ef0fe89c135a6a1718285098ab",
	550:"1f5554d966acd7703fe741dbf282b0888391efe50734473c46c6a9a38e1d4712",
	551:"d9446d2d86666855667a974164d4656f13f03cce6ba12225cde9b7b66967c2ef",
	552:"59c7431228c54a06defeea401b807b24fb5730b2606825541edb5ffed85ff259",
	555:"037c4e1a1125c60262ee38561d6ef671268812884aad9b483cbc031326a28747",
	557:"54aca2176628f7d7f2e7678e8fd623d58d19918466ba67abc0c2d692f2837735",
	558:"af3f8a73d9a52467cc050dfa1a854810f87d150977e65bed0cd1e7733cb174e5",
	563:"821ca7db21f0ee014dbd192d34742e3c32b5a356800f35991a00ebfde044539c",
	568:"6c694d7c06b64eb097b10dfa54b94dde27dc4924f05ecf67214abac736d076ee",
	569:"e35d9962042403aaca24966bbc44c7c92d208cedab7b960d58dcb5996a02e975",
	571:"7277d20578032f50fdd2406ad68c91f05d0fa3068db4c28652e775f3e1c83f39",
	572:"2e0ff38edd6dd86325c7250f47b320cffea6bf0e69602e9294bf171656481eac",
	574:"c3da6302dda64eb5b3527236c9f6356d4cef72a85ad2e7c5951a31e30fb47432",
	579:"e0ad531baaf70bf7f6be07f51c67526d7260f6431629ac3679ee1db6350de862",
	580:"6969b191cb8a12d970c027aa4eb3bec425b7272d23e188ab64b08289f6c5396c",
	583:"08e3d587ab0c52b34735c7026673667400552da858d219b593fb4d116070cd53",
	584:"8d26345422ff92ae116509a491fa5d590187591676b47f6363d1c3f8905a6fc2",
	585:"82e767811846e525eca376a5707f09148ec59ace4e4a9c463c76e4689c691762",
	586:"77b1a179eb42438e98cfb97a0b6881675d6992608f161426272e68a105b26377",
	587:"d49421894503786da1e2eb6b9b640756e51fc6cf1909886d8d76f77f1c407d47",
	590:"30d4fa2e120d537adb7379909c4b03d51ba4296cc936956e87f5bfbbd74643b5",
	591:"645e4b53d142200ae028ea4082771ea81ee5cbf3f80ba2dc53497edc9d76a856",
	592:"7b7435dda84f14a12ff31a92ec68cc187f2f278fdbfac4a343b77e4edbd9636d",
	594:"f2812bf26db388bb6972e23e86bf2be160a4d55d37c28abe39c7d7da6dc9bbbd",
	595:"885a571407d71ff6ec63869f94a924a62659b6a15ab157befe7ce7a0d802084b",
	598:"d37425e6b7eb34fccd3baeb4ac516072b9084f06a0871b93ce42a736dfe596be",
	599:"cef79282ff6463752eb378f9b4ca5f88c6fdd19435ddfa41f5268017a720098f",
	601:"d17f3269c715c6dbf94d84a6b9c38b6c9b14148dca2d88fe6062fdfaa2016bcb",
	-601:"07744180bc3dc71cce8d274c192af25f2ed7d43dc4deaca5099d12bb1d60f94d",
	603:"03eac75aac38c99bb780642da8b4e22fc8012d2f4c742fc3a8f9407f2b6f986b",
	604:"16bfdd22be4ba11ee871deaaad4e0c158ebac886c08e07f94989e2c2dcb00006",
	605:"d46ed476e28996e0759cee2ab8779deaa3261fcf1b05a4c240df36bbabfe3080",
	606:"c278b0f5e537247f540e7b4ffd9089efff8f4405aa2710503f97676180bf5c17",
	607:"8c99bfff7f6b339617ea54b903e53a82b7d3e8c01cefaeed545b1d685100300e",
	611:"535a57e6c286d71cc6b45523aae33e249b541a467ce3a8c3d9efaa2ec195e688",
	613:"74d940f248b49377031ceb22676bc2d0674b3265d27db9d40dd9ee2b2a4bf0d6",
	614:"5379193739a7ac348b108ced0b3a0b4b741debaf425bcdbec6ac5195638f6772",
	615:"58b6e4e4a103db183c6fe156a497888f6161645dc2529d9881f18558aded93cf",
	616:"84858e6a7a29ff588870963b56c3842b0b5372370b4c6030439d495345e84d7d",
	617:"fa3bca755a27065a38da2c41c8bdef866f90afea501e9f1efd94da862fa0f218",
	618:"243f2b2f9dfcb4c3693531c851db5031baab931673dcca8a0fa525843667d69b",
	619:"593f75309831211b22e71e07fe6098d232e76817a26010e82c8bd6ac286f1c77",
	620:"dd1908575a73c05df7650a140671c7e122cf6a1982339eed5aa8bf1dc2ec2fe8",
	621:"1a81e5e2dcf7a03af39aa3f405d142443d1e45e5f17705bcbc9d7e9a9b2dca42"
}

static func page_upgrade(serial: int, part: String, previous, incoming) -> bool:
	if not previous is String or not incoming is String: return false
	var a: String=previous.sha256_text()
	var b: String=incoming.sha256_text()
	if part=="presentation" and BEAM_UPDATES.has(serial):
		var beam: Array=BEAM_UPDATES[serial]
		if a==beam[0]:
			if b==beam[1]: return true
			a=beam[1]
	return SOUND_UPDATES.get(-serial if part=="alternate" else serial)==(a+b).sha256_text()

# Never silently discard a user page or downgrade an imported variant.
static func compatible_pages(old: Dictionary, row: Dictionary) -> bool:
	var serial:=int(old.get("serial",0))
	if serial<1 or serial>621 or serial!=int(row.get("serial",0)): return false
	for key in ["presentation","alternate"]:
		if old.has(key) and old[key]!=row.get(key) and not page_upgrade(serial,key,old[key],row.get(key)):
			return false
	if old.has("surface_modes") and old.surface_modes!=row.get("surface_modes"): return false
	if old.has("variants"):
		if not old.variants is Dictionary or not row.get("variants") is Dictionary: return false
		for key in old.variants:
			if old.variants[key]!=row.variants.get(key): return false
	return true

# Existing gameplay data always wins, including user-defined IDs and stats.
static func attach_effects(old: Dictionary, row: Dictionary) -> bool:
	if not row.has("presentation") or not compatible_pages(old,row): return false
	var upgraded:=old.duplicate()
	for key in ["presentation","alternate","variants","surface_modes"]:
		if row.has(key): upgraded[key]=row[key]
	return upgraded==row

# Only replace the original, unmodified presentation on an otherwise identical record.
static func field_upgrade(key: String, old: Dictionary, row: Dictionary) -> bool:
	if key!="move_678" or not old.get("presentation") is String or not row.get("presentation") is String: return false
	if old.presentation.sha256_text()!="9cd05b2320e7621037cfee92bb6e4d3f8cc3ef3a50a408688a48224738bdb2b1": return false
	if row.presentation.sha256_text()!="c487b0acef8ab426b4d996e4a6108938977aeb7ae18527d6abe0a944a1249a18": return false
	var copy:=old.duplicate()
	copy.presentation=row.presentation
	return copy==row

static func valid(row: Dictionary) -> bool:
	if (row.has("alternate") or row.has("variants")) and not row.has("presentation"): return false
	if row.has("surface_modes"):
		var modes=row.surface_modes
		if not modes is Dictionary or modes.is_empty() or modes.size()>6 or not row.has("presentation"): return false
		for part in modes:
			if not part is String or not modes[part] is String or modes[part].length()>1088: return false
			if part in ["presentation","alternate"]:
				if not row.has(part): return false
			elif not row.get("variants") is Dictionary or not row.variants.has(part): return false
	if row.has("alternate_camera"):
		if not row.alternate_camera is bool or not row.has("variants") or row.get("serial") not in [266,607]: return false
	if row.has("variants"):
		var choices=row.variants
		if not choices is Dictionary or choices.is_empty() or choices.size()>4: return false
		if not (row.get("serial") is int or row.get("serial") is float): return false
		var allowed: Array=VARIANTS.get(int(row.get("serial",0)),[])
		for key in choices:
			if not key is String or str(int(key))!=key or not int(key) in allowed: return false
			if not choices[key] is String or choices[key].length()>524288: return false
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
			if not valid_presentation(bytes,n,part=="alternate") or not apply_surface_modes(row,part,bytes): return {"error":"Invalid animation in %s."%key}
			if part=="presentation": ruby=bytes.decode_u32(28)==RUBY
			elif ruby!=(bytes.decode_u32(28)==RUBY): return {"error":"Mismatched alternate in %s."%key}
		for variant in row.get("variants",{}):
			var page:=Marshalls.base64_to_raw(row.variants[variant]).decompress_dynamic(393216,FileAccess.COMPRESSION_DEFLATE)
			if not ruby or not valid_presentation(page,n,false,int(variant)) or not apply_surface_modes(row,variant,page): return {"error":"Invalid animation variant in %s."%key}
		if ruby and RELEASE.has(n)!=row.has("alternate"): return {"error":"Incomplete two-turn animation in %s."%key}
		var dest=serials.get(n,key)
		if dest==null or (dest!=key and not ruby): return {"error":"Move %d has conflicting project IDs."%n}
		if existing.has(dest) and existing[dest]!=row:
			if ruby and int(existing[dest].get("serial",0))==n:
				var merged: Dictionary=existing[dest].duplicate()
				if not compatible_pages(merged,row): return {"error":"Custom animation in %s. Resolve the conflict before importing."%dest}
				for part in ["presentation","alternate","variants","surface_modes"]:
					if row.has(part): merged[part]=row[part]
				row=merged
			elif not field_upgrade(key,existing[dest],row): return {"error":"Conflicting move entry %s."%dest}
		if result.has(dest): return {"error":"Duplicate move binding %s."%dest}
		result[dest]=row
	return result
