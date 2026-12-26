extends RefCounted
## Optional 30-pixel party icon sheets. Store the cells in playback order
## so an ARM client can load one species with a single stream read.
const ENTRY := "party-icons.kmi"
const PORTRAIT_ENTRY := "party-portraits.rgba"
const PORTRAIT := 88
const PORTRAIT_BYTES := 4 * PORTRAIT * PORTRAIT * 151
const MAGIC := 0x31494d4b # KMI1
const COUNT := 151
const SIDE := 30
const FRAMES := 8
const CELL := SIDE * SIDE * 4
const LENGTH := COUNT * FRAMES * CELL

# Project row order is independent of National Pokédex order.
const NAMES := [
	"bulbasaur", "ivysaur", "venusaur", "charmander", "charmeleon", "charizard", "squirtle", "wartortle", "blastoise",
	"caterpie", "metapod", "butterfree", "weedle", "kakuna", "beedrill", "pidgey", "pidgeotto", "pidgeot",
	"rattata", "raticate", "spearow", "fearow", "ekans", "arbok", "pikachu", "raichu", "sandshrew",
	"sandslash", "nidoranf", "nidorina", "nidoqueen", "nidoranm", "nidorino", "nidoking", "clefairy", "clefable",
	"vulpix", "ninetales", "jigglypuff", "wigglytuff", "zubat", "golbat", "oddish", "gloom", "vileplume",
	"paras", "parasect", "venonat", "venomoth", "diglett", "dugtrio", "meowth", "persian", "psyduck",
	"golduck", "mankey", "primeape", "growlithe", "arcanine", "poliwag", "poliwhirl", "poliwrath", "abra",
	"kadabra", "alakazam", "machop", "machoke", "machamp", "bellsprout", "weepinbell", "victreebel", "tentacool",
	"tentacruel", "geodude", "graveler", "golem", "ponyta", "rapidash", "slowpoke", "slowbro", "magnemite",
	"magneton", "farfetchd", "doduo", "dodrio", "seel", "dewgong", "grimer", "muk", "shellder",
	"cloyster", "gastly", "haunter", "gengar", "onix", "drowzee", "hypno", "krabby", "kingler",
	"voltorb", "electrode", "exeggcute", "exeggutor", "cubone", "marowak", "hitmonlee", "hitmonchan", "lickitung",
	"koffing", "weezing", "rhyhorn", "rhydon", "chansey", "tangela", "kangaskhan", "horsea", "seadra",
	"goldeen", "seaking", "staryu", "starmie", "mrmime", "scyther", "jynx", "electabuzz", "magmar",
	"pinsir", "tauros", "magikarp", "gyarados", "lapras", "ditto", "eevee", "vaporeon", "jolteon",
	"flareon", "porygon", "omanyte", "omastar", "kabuto", "kabutops", "aerodactyl", "snorlax", "articuno",
	"zapdos", "moltres", "dratini", "dragonair", "dragonite", "mewtwo", "mew",
]

static func valid(bytes: PackedByteArray) -> bool:
	return bytes.size()==16+LENGTH and bytes.decode_u32(0)==MAGIC and bytes.decode_u32(4)==COUNT and bytes.decode_u32(8)==SIDE and bytes.decode_u32(12)==FRAMES

static func pack(folder: String) -> PackedByteArray:
	var paths := {}
	var directory := DirAccess.open(folder)
	if not directory: return PackedByteArray()
	for name in directory.get_files():
		if name.get_extension().to_lower()!="png": continue
		var number := name.left(3).to_int()
		if number<1 or number>COUNT or not name.begins_with("%03d-"%number) or paths.has(number) or directory.is_link(name):
			return PackedByteArray()
		paths[number] = folder.path_join(name)
	if paths.size()!=COUNT: return PackedByteArray()
	var output := StreamPeerBuffer.new()
	for n in [MAGIC,COUNT,SIDE,FRAMES]: output.put_u32(n)
	for n in range(1,COUNT+1):
		var f := FileAccess.open(paths[n],FileAccess.READ)
		if not f or f.get_length()<33 or f.get_length()>524288: return PackedByteArray()
		var png := f.get_buffer(f.get_length())
		if png.slice(16,24).hex_encode()!="000000780000003c": return PackedByteArray()
		var sheet := Image.new()
		if sheet.load_png_from_buffer(png)!=OK or sheet.get_size()!=Vector2i(4*SIDE,2*SIDE): return PackedByteArray()
		sheet.convert(Image.FORMAT_RGBA8)
		for frame in FRAMES:
			var cell := sheet.get_region(Rect2i((frame%4)*SIDE,(frame>>2)*SIDE,SIDE,SIDE))
			if not cell.get_used_rect().has_area() or cell.detect_alpha()==Image.ALPHA_NONE:
				return PackedByteArray()
			output.put_data(cell.get_data())
	return output.data_array

# Optional high-resolution menu poses use the approved Blender rest renders.
# Use one uniform scale for both axes. The battle GLB may be in a bind pose.
static func portraits(folder: String) -> PackedByteArray:
	var out := StreamPeerBuffer.new()
	var root := folder.trim_suffix("/").get_base_dir().path_join("Rest256")
	var dir := DirAccess.open(root)
	var sheets := DirAccess.open(folder)
	if not dir or not sheets or sheets.is_link("../Rest256"): return PackedByteArray()
	var files := sheets.get_files()
	files.sort()
	var number := 0
	for name in files:
		if name.get_extension().to_lower()!="png": continue
		number+=1
		if not name.begins_with("%03d-"%number) or dir.is_link(name): return PackedByteArray()
		var f := FileAccess.open(root.path_join(name),FileAccess.READ)
		if not f or f.get_length()<33 or f.get_length()>524288: return PackedByteArray()
		var png := f.get_buffer(f.get_length())
		if png.slice(16,24).hex_encode()!="0000010000000100": return PackedByteArray()
		var im := Image.new()
		if im.load_png_from_buffer(png)!=OK or im.get_size()!=Vector2i(256,256): return PackedByteArray()
		im.convert(Image.FORMAT_RGBA8)
		var bounds := im.get_used_rect()
		if not bounds.has_area(): return PackedByteArray()
		var pose := im.get_region(bounds)
		var ratio := float(PORTRAIT-4)/maxi(bounds.size.x,bounds.size.y)
		pose.fix_alpha_edges()
		pose.resize(maxi(1,roundi(bounds.size.x*ratio)),maxi(1,roundi(bounds.size.y*ratio)),Image.INTERPOLATE_LANCZOS)
		var dest := Image.create(PORTRAIT,PORTRAIT,false,Image.FORMAT_RGBA8)
		dest.blit_rect(pose,Rect2i(Vector2i.ZERO,pose.get_size()),Vector2i((PORTRAIT-pose.get_width())>>1,(PORTRAIT-pose.get_height())>>1))
		out.put_data(dest.get_data())
	return out.data_array if number==COUNT else PackedByteArray()

static func number(id: String, species: Dictionary, dex: Dictionary) -> int:
	var record: Dictionary = species[id]
	if record.has("regional"): return 0
	var index := int(dex.get(id,{}).get("number",0))
	if index!=0: return index if index>0 and index<=COUNT else 0
	var name := str(record.name).to_lower().replace("♀","f").replace("♂","m")
	for skip in [" ",".","-","'","’"]: name = name.replace(skip,"")
	return NAMES.find(name)+1
