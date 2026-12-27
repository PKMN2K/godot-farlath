extends RefCounted
## Rev 2 dimensions and camera selection. Lengths in the size record are
## centimetres. The vertex stream remains normalized for skinning and menus.
const MAGIC := 0x5342544d # MTBS
const FIXED := 65536
const LIMIT := 64
const EXTRA := "MTE_OR_battle"

static func metadata(doc: Dictionary) -> Variant:
	var extra = doc.get("extras")
	if extra is Dictionary and extra.has(EXTRA):
		return extra[EXTRA]
	var extensions = doc.get("extensions")
	# Original ORAS exports are centimetre meshes. Plain glTF uses metres.
	var oras: bool = extensions is Dictionary and extensions.has("MTE_battler_materials")
	var asset = doc.get("asset")
	if asset is Dictionary and str(asset.get("generator","")).contains("ORAS"):
		oras = true
	return {"cm_per_unit":1.0 if oras else 100.0}

static func camera_class(cm: int) -> int:
	return 0 if cm<80 else (1 if cm<180 else 2)

static func adjusted_height(cm: int) -> int:
	# Match the handheld's single-precision operations and truncation.
	if cm<=0: return 100
	var f := PackedFloat32Array([0.01,0.43,0.0])
	f[2] = cm*f[0]
	f[2] = pow(f[2],f[1])
	f[2] = 1.0/f[2]
	f[2] *= cm
	return maxi(1,int(f[2]))

static func _numeric(n) -> bool:
	return (n is int or n is float) and is_finite(float(n))

static func resolve(size: Vector3, meta, row: Dictionary) -> Dictionary:
	if not meta is Dictionary or not size.is_finite() or size.y<=0.0 or size.x<0.0 or size.z<0.0:
		return {"error":"Check the battle model dimensions."}
	var units = meta.get("cm_per_unit",100.0)
	if not _numeric(units) or units<=0 or units>100000:
		return {"error":"Enter a positive centimetres-per-unit scale."}
	for key in ["cm_height","cm_adjust_height","camera_class"]:
		if meta.has(key):
			var value = meta[key]
			var cap := 2 if key=="camera_class" else 65535
			if not _numeric(value) or value!=int(value) or value<0 or value>cap:
				return {"error":"Invalid battle metadata for "+key+"."}
	var measured := size.y*float(units)
	var base := int(meta.get("cm_height",0))
	if base==0: base = maxi(1,roundi(measured))
	var reference := int(row.get("battle_height_cm",0))
	# A user height calibrates arbitrary model units. Preserve an existing
	# model's height-to-ear, fin or tail ratio when its record supplies one.
	if reference>0:
		units = float(units)*reference/base
	else:
		reference = base
	var adjusted := int(row.get("battle_adjust_cm",0))
	if adjusted==0 and not row.get("battle_height_cm",0):
		adjusted = int(meta.get("cm_adjust_height",0))
	if adjusted==0: adjusted = adjusted_height(reference)
	var camera := int(row.get("battle_size",camera_class(reference) if row.get("battle_height_cm",0) else meta.get("camera_class",camera_class(reference))))
	var span := maxf(size.x,maxf(size.y,size.z))*float(units)*adjusted/(100.0*reference)
	if not is_finite(span) or span<1.0/FIXED or span>LIMIT or camera<0 or camera>2:
		return {"error":"Check the model units, reference height and camera class."}
	return {"span":roundi(span*FIXED),"class":camera,"height":reference,"adjusted":adjusted}
