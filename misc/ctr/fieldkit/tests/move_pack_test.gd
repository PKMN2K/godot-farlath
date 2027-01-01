extends SceneTree
## Optional private fixture. Pass the additions pack's MTE/moves.json,
## or --particles and the full version 3 attack pack's MTE/moves.json.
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

func _check_omega() -> void:
	# One two-frame cue, no audio or geometry. The final track has exactly
	# two 20-byte keys after the 16-byte header and two camera keys.
	var packet:=PackedByteArray()
	var tail:=131104+20
	packet.resize(tail+16+16+40)
	packet.encode_u32(0,0x3158464d)
	packet.encode_u32(4,2)
	packet.encode_u32(8,1)
	packet.encode_u32(24,1)
	packet.encode_u32(28,Profiles.RUBY)
	packet.encode_u16(131106,2)
	packet.encode_u16(131108,63)
	packet.encode_u32(tail,152)
	packet.encode_u32(tail+4,8)
	packet.encode_u32(tail+8,2)
	packet.encode_u32(tail+12,33)
	assert(Profiles.valid_presentation(packet,33))
	assert(not Profiles.valid_presentation(packet,34))
	assert(not Profiles.valid_presentation(packet,33,true))
	assert(not Profiles.valid_presentation(packet.slice(0,-4),33))
	for offset in [131106,131108,tail,tail+4,tail+8,tail+12]:
		var broken:=packet.duplicate()
		broken.encode_u16(offset,0xffff)
		assert(not Profiles.valid_presentation(broken,33))
	# A two-key material on one triangle. Patch one signed tile pair
	# and keep the data following the keys unchanged.
	var modeled:=packet.slice(0,tail)
	modeled.encode_u32(12,1)
	modeled.encode_u32(16,3)
	modeled.encode_u16(131114,3)
	modeled.resize(tail+16)
	modeled.append_array(packet.slice(tail))
	# Two independent material samples on the original fade envelope.
	var mesh_painted:=modeled.duplicate()
	mesh_painted.encode_u32(mesh_painted.size()-24,0x80ffffff)
	mesh_painted.encode_u32(mesh_painted.size()-4,0xfa4080ff)
	var mesh_unpainted:=mesh_painted.duplicate()
	var mesh_paint:=PackedByteArray([0,0,0,0,0,0,2,0,2,0,2,0,10,25,30,255,255,128,220,0])
	assert(Profiles.apply_materials(mesh_painted,mesh_paint))
	assert(mesh_painted.size()==modeled.size() and mesh_painted.decode_u32(131120)==0x4e020000)
	assert(mesh_painted.decode_u32(mesh_painted.size()-24)==0x800a191e and mesh_painted.decode_u32(mesh_painted.size()-4)==0x004040dc)
	assert(not Profiles.apply_materials(mesh_painted,mesh_paint))
	for index in [0,2,4,6,8,9,10]:
		var mesh_invalid:=mesh_paint.duplicate()
		mesh_invalid[index]^=32
		assert(not Profiles.apply_materials(mesh_unpainted,mesh_invalid))
	var mesh_twice:=mesh_paint.duplicate()
	mesh_twice.append_array(mesh_paint)
	assert(not Profiles.apply_materials(mesh_unpainted,mesh_twice))
	assert(not Profiles.apply_materials(mesh_unpainted,mesh_paint.slice(0,-1)))
	assert(not Profiles.apply_materials(packet,mesh_paint))
	assert(mesh_unpainted.decode_u32(131120)==0 and mesh_unpainted.decode_u32(mesh_unpainted.size()-4)==0xfa4080ff)
	var mesh_flat:=mesh_paint.slice(0,16)
	mesh_flat.encode_u16(10,1)
	assert(Profiles.apply_materials(mesh_unpainted,mesh_flat) and mesh_unpainted.decode_u32(mesh_unpainted.size()-4)==0xfa030d1e)
	var mesh_start:=modeled.size()
	modeled.append_array(PackedByteArray([7,6,5,4]))
	var mesh_packet:=PackedByteArray()
	mesh_packet.resize(32)
	mesh_packet.encode_u16(0,1)
	mesh_packet.encode_u16(2,1)
	mesh_packet.encode_s8(6,-1)
	mesh_packet.encode_s8(7,2)
	mesh_packet.encode_u16(12,2)
	mesh_packet[14]=10
	mesh_packet[15]=1
	mesh_packet.encode_s16(16,4096)
	mesh_packet.encode_s16(18,8192)
	mesh_packet.encode_s16(28,-2048)
	var meshed:=modeled.duplicate()
	assert(Profiles.apply_mesh(meshed,mesh_start,mesh_packet))
	assert(meshed.decode_u32(28)==(Profiles.RUBY|Profiles.MESH_FLAG))
	assert(meshed.decode_s8(tail+5)==-1 and meshed[tail+6]==2)
	assert(meshed.decode_u32(mesh_start)==32 and meshed.decode_u32(mesh_start+4)==8)
	assert(meshed.slice(mesh_start+8,mesh_start+32)==mesh_packet.slice(8))
	assert(meshed.slice(mesh_start+32)==modeled.slice(mesh_start))
	assert(not Profiles.apply_mesh(meshed,mesh_start,mesh_packet))
	for offset in [0,2,4,7,8,10,12,14,15,17,19]:
		var broken:=mesh_packet.duplicate()
		broken[offset]^=128
		var original:=modeled.duplicate()
		assert(not Profiles.apply_mesh(original,mesh_start,broken) and original==modeled)
	assert(not Profiles.apply_mesh(modeled,mesh_start,mesh_packet.slice(0,-1)))
	assert(not Profiles.apply_mesh(packet,packet.size(),mesh_packet))
	# An optional six-stage program follows the last UV sample.
	var program:=mesh_packet.duplicate()
	program[15]|=8
	program.resize(32+104)
	program.encode_u16(36,0x100)
	program.encode_u16(38,0x61)
	program.encode_u32(40,0x0e230ee3)
	program.encode_u32(44,0x160200)
	program.encode_u32(48,0x40001)
	program.encode_u32(132,0xff800080)
	var combined:=modeled.duplicate()
	assert(Profiles.apply_mesh(combined,mesh_start,program))
	assert(combined.decode_u32(mesh_start)==136 and combined.slice(mesh_start+8,mesh_start+136)==program.slice(8))
	assert(combined.slice(mesh_start+136)==modeled.slice(mesh_start))
	for offset in [15,36,38,40,44,48,120,124,128]:
		var broken:=program.duplicate()
		broken[offset]^=8 if offset==15 else 0x77
		var original:=modeled.duplicate()
		assert(not Profiles.apply_mesh(original,mesh_start,broken) and original==modeled)
	assert(not Profiles.apply_mesh(modeled,mesh_start,program.slice(0,-4)))
	# One weighted triangle and four half-frame samples after a UV section.
	var joint_packet:=PackedByteArray()
	joint_packet.resize(88)
	joint_packet.encode_u32(0,88)
	joint_packet.encode_u32(4,8)
	joint_packet.encode_u16(10,3)
	joint_packet.encode_u16(12,4)
	joint_packet.encode_u16(14,1)
	joint_packet[16]=2
	joint_packet[17]=1
	joint_packet[18]=14
	joint_packet[25]=1
	joint_packet[28]=60
	joint_packet[29]=40
	var rig_start:=mesh_start+32
	var rigged:=meshed.duplicate()
	assert(Profiles.apply_skeleton(rigged,rig_start,joint_packet))
	assert(rigged.decode_u32(28)==(Profiles.RUBY|Profiles.MESH_FLAG|Profiles.SKELETON_FLAG))
	assert(rigged.slice(rig_start,rig_start+88)==joint_packet)
	assert(rigged.slice(rig_start+88)==modeled.slice(mesh_start))
	assert(not Profiles.apply_skeleton(rigged,rig_start,joint_packet))
	assert(not Profiles.apply_skeleton(meshed,rig_start,joint_packet.slice(0,-1)))
	for offset in [0,4,8,10,12,14,16,17,18,19,20,24,28,32,38]:
		var broken:=joint_packet.duplicate()
		broken[offset]^=128
		var original:=meshed.duplicate()
		assert(not Profiles.apply_skeleton(original,rig_start,broken) and original==meshed)
	# Two particle nodes share one two-frame path after the model cue.
	var linked:=modeled.slice(0,tail)
	linked.encode_u32(8,3)
	linked.encode_u32(28,Profiles.PARTICLES)
	linked.append_array(packet.slice(131104,tail))
	linked.append_array(packet.slice(131104,tail))
	linked.append_array(modeled.slice(tail,mesh_start))
	linked.resize(linked.size()+80)
	var link_start:=linked.size()
	linked.resize(link_start+3*Profiles.RUN_BYTES)
	for index in [1,2]: linked.encode_u16(link_start+index*Profiles.RUN_BYTES+30,1)
	var link_packet:=PackedByteArray([44,0,0,0,8,0,8,0,1,0,2,0,0,0,0,0,2,0,4,0])
	link_packet.resize(44)
	for offset in [0,2,4,6,8,10,12,14,16,18]:
		var broken:=link_packet.duplicate()
		broken[offset]^=128
		var original:=linked.duplicate()
		assert(not Profiles.apply_links(original,link_start,broken) and original==linked)
	var attached:=linked.duplicate()
	assert(Profiles.apply_links(attached,link_start,link_packet))
	assert(attached.slice(link_start,link_start+44)==link_packet and attached.slice(link_start+44)==linked.slice(link_start))
	assert(not Profiles.apply_links(attached,link_start,link_packet))
	assert(not Profiles.apply_links(linked,link_start,link_packet.slice(0,-1)))
	var path:="user://omega-import-%d.json"%OS.get_process_id()
	var row:={"serial":33,"power":50,"presentation":Marshalls.raw_to_base64(packet.compress(FileAccess.COMPRESSION_DEFLATE))}
	var file:=FileAccess.open(path,FileAccess.WRITE)
	file.store_string(JSON.stringify({"move_033":row}))
	file.close()
	var existing:={"my_tackle":{"serial":33,"power":49,"name":"Tackle"}}
	var upgraded:=Profiles.from_pack(path,existing)
	assert(upgraded.has("my_tackle") and upgraded.my_tackle.power==49)
	assert(Profiles.attach_effects(existing.my_tackle,upgraded.my_tackle))
	assert(not existing.my_tackle.has("presentation"))
	assert(Profiles.from_pack(path,upgraded)==upgraded)
	var surfaces:=row.duplicate()
	surfaces.surface_modes={"presentation":row.presentation.sha256_text()+"0a"}
	assert(Profiles.valid(surfaces) and Profiles.attach_effects(row,surfaces))
	assert(not Profiles.attach_effects(surfaces,row))
	var compiled:=packet.duplicate()
	assert(Profiles.apply_surface_modes(surfaces,"presentation",compiled))
	assert(compiled.decode_u16(131104+18)==0x4d0a and packet.decode_u16(131104+18)==0)
	# Matching pages get static emitter RGB only. Preserve both key alphas.
	var plain:=packet.duplicate()
	plain.encode_u32(plain.size()-24,0x24ffffff)
	plain.encode_u32(plain.size()-4,0xdbffffff)
	var sample:={"presentation":Marshalls.raw_to_base64(plain.compress(FileAccess.COMPRESSION_DEFLATE))}
	var digest: String=sample.presentation.sha256_text()
	sample.surface_modes={"presentation":digest+"01"}
	var tinted:=plain.duplicate()
	var palette:={}
	palette[digest]="ee8431"
	assert(Profiles.apply_surface_modes(sample,"presentation",tinted,palette))
	assert(tinted.decode_u32(tinted.size()-24)==0x24ee8431 and tinted.decode_u32(tinted.size()-4)==0xdbee8431)
	# A compiled particle run applies only to this exact source. Keep the
	# stored packet and the material-only compiler path byte-compatible.
	var births:=PackedByteArray()
	births.resize(Profiles.RUN_BYTES+Profiles.BIRTH_BYTES)
	births.encode_u16(2,1)
	births.encode_u16(30,1)
	births[34]=8
	births[35]=128
	var tracks:={}
	tracks[digest]=Marshalls.raw_to_base64(births)
	var enhanced_page:=plain.duplicate()
	assert(Profiles.apply_surface_modes(sample,"presentation",enhanced_page,palette,tracks))
	assert(enhanced_page.decode_u32(28)==Profiles.PARTICLES and enhanced_page.slice(tinted.size())==births)
	assert(plain.decode_u32(28)==Profiles.RUBY and tinted.decode_u32(28)==Profiles.RUBY)
	assert(not Profiles.append_particles(enhanced_page,births))
	var curves:=PackedByteArray()
	curves.resize(Profiles.CURVE_BYTES)
	curves.encode_u32(0,7)
	curves.encode_float(4,0.01)
	curves.encode_float(8,0.25)
	var keyed:=plain.duplicate()
	var table:={}
	table[digest]=Marshalls.raw_to_base64(curves)
	assert(Profiles.apply_surface_modes(sample,"presentation",keyed,palette,tracks,table))
	assert(keyed.decode_u32(28)==Profiles.CURVES)
	assert(keyed.slice(tinted.size())==births.slice(0,32)+curves+births.slice(32))
	var motion:=PackedByteArray()
	motion.resize(Profiles.MOTION_BYTES+Profiles.LAUNCH_BYTES)
	motion.encode_float(0,0.75)
	motion.encode_float(8,-0.015)
	motion.encode_u32(16,births.decode_u32(32))
	motion.encode_float(36,0.05)
	var moving:=plain.duplicate()
	var motions:={}
	motions[digest]=Marshalls.raw_to_base64(motion)
	assert(Profiles.apply_surface_modes(sample,"presentation",moving,palette,tracks,table,motions))
	assert(moving.decode_u32(28)==Profiles.MOTION)
	assert(moving.slice(tinted.size())==births.slice(0,32)+curves+motion)
	var sizes:=PackedByteArray()
	sizes.resize(8)
	sizes.encode_u16(0,1)
	sizes.encode_u16(2,2)
	sizes.encode_s16(4,-512)
	sizes.encode_s16(6,1024)
	var sized:=moving.duplicate()
	assert(Profiles.apply_sizes(sized,plain.size(),sizes))
	assert(sized.size()==moving.size() and sized.decode_u32(28)==Profiles.DIMENSIONS)
	assert(sized.decode_u16(plain.size()+30)==5)
	for key in [plain.size()-32,plain.size()-12]:
		assert(sized.decode_s16(key)==-512 and sized.decode_s16(key+2)==1024)
	assert(sized.slice(plain.size()+32)==moving.slice(plain.size()+32))
	for bad in [sizes.slice(0,7),sizes+sizes,sizes.slice(0,2),PackedByteArray([0,0]),PackedByteArray([1,0,0,0,0,0,0,0])]:
		var prior:=moving.duplicate()
		assert(not Profiles.apply_sizes(prior,plain.size(),bad) and prior==moving)
	var constant:=tinted.duplicate()
	assert(Profiles.append_particles(constant,births,PackedByteArray(),motion))
	assert(constant.size()==moving.size() and constant.decode_u32(tinted.size()+32)==0)
	var sampled:=PackedByteArray()
	sampled.resize(20)
	sampled.encode_u16(0,0x4001)
	sampled.encode_u16(2,2)
	sampled.encode_float(8,0.5)
	sampled.encode_float(12,1.0)
	sampled.append_array(sizes.slice(2))
	var series:=constant.duplicate()
	assert(Profiles.apply_sizes(series,plain.size(),sampled))
	assert(series.decode_u32(28)==Profiles.SAMPLED_SIZES and series.size()==constant.size()+16)
	assert(series.decode_u32(plain.size()+32)==8)
	assert(series.decode_u32(plain.size()+64)==Profiles.LAUNCH_BYTES and series.decode_u32(plain.size()+68)==2)
	assert(series.slice(constant.size())==sampled.slice(4,20))
	assert(not Profiles.apply_sizes(moving.duplicate(),plain.size(),sampled))
	var paint:=PackedByteArray()
	paint.resize(40)
	paint[2]=2
	paint[3]=128
	paint.encode_float(8,0.75)
	paint[12]=1
	paint[14]=2
	paint[15]=255
	paint.encode_float(16,1.0)
	paint.encode_float(36,1.0)
	var painted:=series.duplicate()
	assert(Profiles.apply_colors(painted,plain.size(),paint))
	assert(painted.decode_u32(28)==Profiles.SAMPLED_COLORS and painted.size()==series.size()+32)
	# Rotation must also work over static dimensions and sampled sizes.
	var rotation:=PackedByteArray()
	rotation.resize(44)
	rotation[2]=8
	rotation[3]=3
	rotation.encode_float(4,-1.5)
	rotation.encode_float(8,0.25)
	for j in 8: rotation.encode_float(12+4*j,(j+1)*0.125)
	for input in [sized,series,painted]:
		var rotated: PackedByteArray=input.duplicate()
		assert(Profiles.apply_rotation(rotated,plain.size(),rotation))
		assert(rotated.decode_u32(28)==Profiles.ROTATION and rotated.decode_u16(plain.size()+30)==13)
		var offset:=rotated.decode_u16(plain.size()+28)*4
		assert(offset+plain.size()+Profiles.RUN_BYTES+Profiles.CURVE_BYTES+Profiles.MOTION_BYTES==input.size())
		assert(rotated.slice(input.size())==rotation and not Profiles.apply_rotation(rotated,plain.size(),rotation))
		var path_packet:=PackedByteArray()
		path_packet.resize(40)
		path_packet[0]=1
		path_packet[2]=1
		path_packet[6]=2
		path_packet.encode_float(12,1.0)
		path_packet.encode_float(20,-0.25)
		path_packet.encode_float(28,2.5)
		var orbital:=rotated.duplicate()
		assert(Profiles.apply_paths(orbital,plain.size(),path_packet))
		assert(orbital.decode_u32(28)==Profiles.PATHS and orbital.decode_u16(plain.size()+30)==45)
		var axis:=plain.size()+Profiles.RUN_BYTES+Profiles.CURVE_BYTES+Profiles.MOTION_BYTES
		assert(orbital.slice(axis,axis+16)==path_packet.slice(8,24))
		assert(orbital.decode_float(axis+24)==2.5 and orbital.slice(axis+16+offset)==rotation)
		assert(not Profiles.apply_paths(orbital,plain.size(),path_packet))
		for pos in [0,2,4,6,7,8,20,24,28]:
			var bad:=path_packet.duplicate()
			if pos<8 or pos==24: bad[pos]=4
			else: bad.encode_float(pos,NAN)
			var original:=rotated.duplicate()
			assert(not Profiles.apply_paths(original,plain.size(),bad) and original==rotated)
	# A pose can add an orbit directory or reuse an existing one. Prior
	# relative offsets and all sample bytes must survive the insertion.
	var tilt:=PackedByteArray()
	tilt.resize(56)
	tilt[2]=1
	tilt.encode_float(4,1.5)
	tilt.encode_float(48,-0.5)
	for k in 3: tilt.encode_float(32+4*k,1.0)
	for page in [sized,painted]:
		var oriented: PackedByteArray=page.duplicate()
		assert(Profiles.apply_poses(oriented,plain.size(),tilt))
		var pose_base:=plain.size()+Profiles.RUN_BYTES+Profiles.CURVE_BYTES+Profiles.MOTION_BYTES
		assert(oriented.decode_u32(28)==Profiles.POSES and oriented.size()==page.size()+76)
		assert(oriented.decode_u32(pose_base+16)==page.size()-pose_base)
		assert(oriented.slice(pose_base+20,page.size()+20)==page.slice(pose_base))
		assert(oriented.slice(page.size()+20)==tilt and not Profiles.apply_poses(oriented,plain.size(),tilt))
	for k in [0,2,3,4,12,20,32,44,48]:
		var invalid_pose:=tilt.duplicate()
		if k<4: invalid_pose[k]=7
		else: invalid_pose.encode_float(k,NAN)
		var original:=painted.duplicate()
		assert(not Profiles.apply_poses(original,plain.size(),invalid_pose) and original==painted)
	for bad in [tilt+tilt,tilt.slice(0,55),PackedByteArray()]:
		var original:=painted.duplicate()
		assert(not Profiles.apply_poses(original,plain.size(),bad) and original==painted)
	var sheet:=PackedByteArray([0,0,3,0,2,0,1,0,1,0,0,0])
	var cycled:=painted.duplicate()
	assert(Profiles.apply_cycles(cycled,plain.size(),sheet))
	assert(cycled.size()==painted.size()+36 and cycled.decode_u32(28)==Profiles.CYCLES)
	assert(cycled.slice(cycled.size()-12)==sheet and not Profiles.apply_cycles(cycled,plain.size(),sheet))
	for k in [0,2,4,5,7,8,11]:
		var broken:=sheet.duplicate()
		broken[k]=255
		var original:=painted.duplicate()
		assert(not Profiles.apply_cycles(original,plain.size(),broken) and original==painted)
	var uv:=PackedByteArray()
	uv.resize(44)
	uv[2]=2
	uv[3]=255
	uv.encode_float(16,0.25)
	uv.encode_float(20,1.0)
	uv.encode_float(28,-1.5)
	uv.encode_float(36,1.5)
	for page in [painted,cycled]:
		var result: PackedByteArray=page.duplicate()
		assert(Profiles.apply_cycles(result,plain.size(),uv,true))
		assert(result.decode_u32(28)==Profiles.TEXTURE and result.slice(result.size()-44)==uv)
		assert(not Profiles.apply_cycles(result,plain.size(),uv,true))
		for k in [0,2,5,8,28]:
			var broken:=uv.duplicate()
			if k<8: broken[k]=255
			else: broken.encode_float(k,NAN)
			var original: PackedByteArray=page.duplicate()
			assert(not Profiles.apply_cycles(original,plain.size(),broken,true) and original==page)
		for bad in [uv+uv,uv.slice(0,43),PackedByteArray()]:
			assert(not Profiles.apply_cycles(page.duplicate(),plain.size(),bad,true))
	var angles:=PackedByteArray()
	angles.resize(36)
	angles[5]=1
	angles.encode_s16(20,-2)
	angles.encode_s16(22,4)
	angles.encode_float(28,12.0)
	assert(Profiles.apply_cycles(painted.duplicate(),plain.size(),angles))
	for k in [8,20,32]:
		var broken:=angles.duplicate()
		if k==20: broken.encode_s16(20,6)
		else: broken.encode_float(k,NAN)
		assert(not Profiles.apply_cycles(painted.duplicate(),plain.size(),broken))
	var velocity:=PackedByteArray()
	velocity.resize(24)
	velocity[0]=1
	velocity[6]=1
	var simple:=sized.duplicate()
	assert(Profiles.apply_paths(simple,plain.size(),velocity) and simple[plain.size()+30]==21)
	assert(not Profiles.apply_poses(simple,plain.size(),tilt))
	assert(not Profiles.apply_paths(moving.duplicate(),plain.size(),velocity))
	assert(not Profiles.apply_rotation(moving.duplicate(),plain.size(),rotation))
	for bad in [rotation+rotation,rotation.slice(0,43),rotation.slice(0,4),PackedByteArray()]:
		var original:=painted.duplicate()
		assert(not Profiles.apply_rotation(original,plain.size(),bad) and original==painted)
	for pos in [0,2,3,4,8,16]:
		var invalid_turn:=rotation.duplicate()
		if pos<4: invalid_turn[pos]=7
		else: invalid_turn.encode_float(pos,NAN)
		var original:=painted.duplicate()
		assert(not Profiles.apply_rotation(original,plain.size(),invalid_turn) and original==painted)
	var directory:=plain.size()+Profiles.RUN_BYTES
	assert(painted.decode_u32(directory)==56)
	assert(painted.decode_u32(directory+4)==Profiles.LAUNCH_BYTES+16)
	assert(painted.decode_u32(directory+80)==Profiles.LAUNCH_BYTES+24)
	assert(painted.decode_u32(directory+88)==255)
	assert(painted.slice(series.size())==paint.slice(4,12)+paint.slice(16))
	assert(not Profiles.apply_colors(sized.duplicate(),plain.size(),paint))
	assert(not Profiles.apply_colors(painted,plain.size(),paint))
	for invalid in [paint.slice(0,39),paint.slice(0,12)+paint,paint.slice(12)+paint.slice(0,12),PackedByteArray()]:
		var before:=series.duplicate()
		assert(not Profiles.apply_colors(before,plain.size(),invalid) and before==series)
	for change in [[2,1],[3,129],[12,3],[14,129],[8,NAN],[36,-0.1],[16,2.1]]:
		var bad:=paint.duplicate()
		if change[0] in [2,3,12,14]: bad[change[0]]=change[1]
		else: bad.encode_float(change[0],change[1])
		var before:=series.duplicate()
		assert(not Profiles.apply_colors(before,plain.size(),bad) and before==series)
	for clock in [0,7,Profiles.SIZE_AGE]:
		var timed:=sampled.duplicate()
		timed[3]=clock
		var page:=constant.duplicate()
		assert(Profiles.apply_sizes(page,plain.size(),timed))
		assert(page.decode_u32(plain.size()+68)==2 and page.decode_u32(plain.size()+72)==clock)
		assert(page.slice(constant.size())==sampled.slice(4,20))
	for change in [[0,0xc001],[2,1],[2,65],[2,0x8102],[2,0xff02],[4,NAN],[12,-0.01],[16,65.0]]:
		var bad:=sampled.duplicate()
		if change[0]<4: bad.encode_u16(change[0],change[1])
		else: bad.encode_float(change[0],change[1])
		var unmodified:=constant.duplicate()
		assert(not Profiles.apply_sizes(unmodified,plain.size(),bad) and unmodified==constant)
	var absolute:=PackedByteArray()
	absolute.resize(50)
	absolute.encode_u16(0,0x8001)
	absolute.encode_float(6,1.0)
	absolute.encode_float(10,0.375)
	absolute.append_array(sizes.slice(2))
	var life:=constant.duplicate()
	assert(Profiles.apply_sizes(life,plain.size(),absolute))
	assert(life.decode_u32(plain.size()+32)==2)
	assert(life.decode_float(plain.size()+32+32+8)==0.375)
	assert(not Profiles.apply_sizes(moving.duplicate(),plain.size(),absolute))
	for i in [2,6,10,46]:
		var invalid:=absolute.duplicate()
		invalid.encode_float(i,NAN)
		var unmodified:=constant.duplicate()
		assert(not Profiles.apply_sizes(unmodified,plain.size(),invalid) and unmodified==constant)
	for bad in [[0,1.1],[0,-0.1],[0,NAN],[8,INF],[24,-4097.0],[44,NAN]]:
		var invalid:=motion.duplicate()
		invalid.encode_float(bad[0],bad[1])
		var prior:=tinted.duplicate()
		assert(not Profiles.append_particles(prior,births,curves,invalid) and prior==tinted)
	for offset in [16,18,19,20,22]:
		var invalid:=motion.duplicate()
		invalid[offset]+=1
		assert(not Profiles.append_particles(tinted.duplicate(),births,curves,invalid))
	assert(not Profiles.append_particles(tinted.duplicate(),births,curves,motion.slice(4)))
	assert(not Profiles.append_particles(tinted.duplicate(),births,curves,motion+motion))
	for bad in [[0,8],[4,0.5],[32,-1.0],[80,INF],[144,NAN],[12,1025.0]]:
		var invalid:=curves.duplicate()
		if bad[0]==0: invalid.encode_u32(0,bad[1])
		else: invalid.encode_float(bad[0],bad[1])
		var prior:=tinted.duplicate()
		assert(not Profiles.append_particles(prior,births,invalid) and prior==tinted)
	assert(not Profiles.append_particles(tinted.duplicate(),births,curves.slice(4)))
	assert(not Profiles.append_particles(tinted.duplicate(),births,curves+curves))
	var field:=births.duplicate()
	field.encode_u16(30,2)
	assert(Profiles.append_particles(tinted.duplicate(),field))
	for i in [0,2,30,32,34,35]:
		var broken:=births.duplicate()
		broken[i]=0 if broken[i] else 2
		var prior:=tinted.duplicate()
		assert(not Profiles.append_particles(prior,broken) and prior==tinted)
	var custom:=plain.duplicate()
	assert(Profiles.apply_surface_modes(sample,"presentation",custom,{"different":"001122"},{"other":"invalid"}))
	assert(custom.decode_u32(custom.size()-4)==0xdbffffff)
	assert(not Profiles.apply_tints(tinted,"ee8431"))
	assert(not Profiles.apply_tints(plain,"123"))
	assert(not Profiles.apply_tints(plain,"gg0000"))
	assert(not Profiles.apply_tints(plain.slice(0,-1),"ee8431"))
	for invalid in ["00","07","0e","0a0a","80"]:
		surfaces.surface_modes.presentation=row.presentation.sha256_text()+invalid
		assert(not Profiles.apply_surface_modes(surfaces,"presentation",packet))
	surfaces.surface_modes.presentation="changed".sha256_text()+"0a"
	assert(not Profiles.apply_surface_modes(surfaces,"presentation",packet))
	surfaces.surface_modes={"776":"unexpected"}
	assert(not Profiles.valid(surfaces))
	var weather:=packet.duplicate()
	weather.encode_u32(tail+12,311)
	weather.encode_u32(tail,776)
	assert(Profiles.valid_presentation(weather,311,false,776))
	assert(not Profiles.valid_presentation(weather,311,false,775))
	assert(not Profiles.valid_presentation(weather,311,true,776))
	assert(not Profiles.valid_presentation(weather,311))
	var rain:=Marshalls.raw_to_base64(weather.compress(FileAccess.COMPRESSION_DEFLATE))
	weather.encode_u32(tail,430)
	var normal:=Marshalls.raw_to_base64(weather.compress(FileAccess.COMPRESSION_DEFLATE))
	var base:={"serial":311,"presentation":normal}
	var added:=base.duplicate()
	added.variants={"776":rain}
	assert(Profiles.valid(added) and Profiles.attach_effects(base,added))
	assert(not Profiles.attach_effects(added,base))
	assert(not Profiles.valid({"serial":311,"presentation":normal,"variants":{"0776":rain}}))
	assert(not Profiles.valid({"serial":311,"presentation":normal,"variants":{"782":rain}}))
	var test_path:="user://weather-%d.json"%OS.get_process_id()
	for variant in ["776","775"]:
		added.variants={variant:rain}
		var test_file:=FileAccess.open(test_path,FileAccess.WRITE)
		test_file.store_string(JSON.stringify({"move_311":added}))
		test_file.close()
		var result:=Profiles.from_pack(test_path,{"ball":base})
		assert(result.has("ball") if variant=="776" else result.has("error"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(test_path))
	existing.my_tackle.presentation="custom"
	assert(Profiles.from_pack(path,existing).has("error"))
	existing.second={"serial":33}
	assert(Profiles.from_pack(path,existing).has("error"))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))

func _check_particle_pack(path: String) -> void:
	var rows: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	assert(rows.size()==621)
	var particles_path := OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_PARTICLES)
	assert(FileAccess.get_sha256(particles_path)==Profiles.PARTICLE_DIGEST)
	var particles: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(particles_path))
	assert(particles.size()==643)
	var curves: Dictionary={}
	var path_curves:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_CURVES)
	if FileAccess.file_exists(path_curves):
		assert(FileAccess.get_sha256(path_curves)==Profiles.CURVE_DIGEST)
		curves=JSON.parse_string(FileAccess.get_file_as_string(path_curves))
		assert(curves.size()==640)
	var motions: Dictionary={}
	var path_motion:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_MOTION)
	if FileAccess.file_exists(path_motion):
		assert(not curves.is_empty() and FileAccess.get_sha256(path_motion)==Profiles.MOTION_DIGEST)
		motions=JSON.parse_string(FileAccess.get_file_as_string(path_motion))
		assert(motions.size()==643)
	var sizes: Dictionary={}
	var path_sizes:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_SIZES)
	if FileAccess.file_exists(path_sizes):
		assert(FileAccess.get_sha256(path_sizes)==Profiles.SIZE_DIGEST)
		sizes=JSON.parse_string(FileAccess.get_file_as_string(path_sizes))
		assert(sizes.size()==643)
	var colors: Dictionary={}
	var path_colors:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_COLORS)
	if FileAccess.file_exists(path_colors):
		assert(not sizes.is_empty() and FileAccess.get_sha256(path_colors)==Profiles.COLORS_DIGEST)
		colors=JSON.parse_string(FileAccess.get_file_as_string(path_colors))
		assert(colors.size()==68)
	var rotations: Dictionary={}
	var path_rotation:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_ROTATION)
	if FileAccess.file_exists(path_rotation):
		assert(not colors.is_empty() and FileAccess.get_sha256(path_rotation)==Profiles.ROTATION_DIGEST)
		rotations=JSON.parse_string(FileAccess.get_file_as_string(path_rotation))
		assert(rotations.size()==548)
	var paths: Dictionary={}
	var path_file:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_PATHS)
	if FileAccess.file_exists(path_file):
		assert(not rotations.is_empty() and FileAccess.get_sha256(path_file)==Profiles.PATHS_DIGEST)
		paths=JSON.parse_string(FileAccess.get_file_as_string(path_file))
		assert(paths.size()==500)
	var poses: Dictionary={}
	var pose_file:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_POSES)
	if FileAccess.file_exists(pose_file):
		assert(not paths.is_empty() and FileAccess.get_sha256(pose_file)==Profiles.POSES_DIGEST)
		poses=JSON.parse_string(FileAccess.get_file_as_string(pose_file))
		assert(poses.size()==261)
	var plane_cues:=0
	var cycles: Dictionary={}
	var cycle_file:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_CYCLES)
	if FileAccess.file_exists(cycle_file):
		assert(not poses.is_empty() and FileAccess.get_sha256(cycle_file)==Profiles.CYCLES_DIGEST)
		cycles=JSON.parse_string(FileAccess.get_file_as_string(cycle_file))
		assert(cycles.size()==233)
	var uv_tracks: Dictionary={}
	var uv_file:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_UV)
	if FileAccess.file_exists(uv_file):
		assert(not cycles.is_empty() and FileAccess.get_sha256(uv_file)==Profiles.UV_DIGEST)
		uv_tracks=JSON.parse_string(FileAccess.get_file_as_string(uv_file))
		assert(uv_tracks.size()==70)
	var materials: Dictionary={}
	var material_file:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_MATERIALS)
	if FileAccess.file_exists(material_file):
		assert(FileAccess.get_sha256(material_file)==Profiles.MATERIAL_DIGEST)
		materials=JSON.parse_string(FileAccess.get_file_as_string(material_file))
		assert(materials.size()==77)
	var blends:=[0,0,0,0,0]
	var painted_frames:=0
	var animated_surfaces:=0
	var mesh_tracks: Dictionary={}
	var combined:=false
	var programs:=0
	var program_pages:=0
	var mesh_file:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_MESH)
	if FileAccess.file_exists(mesh_file):
		combined=FileAccess.get_sha256(mesh_file)==Profiles.COMBINER_DIGEST
		assert(combined or FileAccess.get_sha256(mesh_file)==Profiles.MESH_DIGEST)
		mesh_tracks=JSON.parse_string(FileAccess.get_file_as_string(mesh_file))
		assert(mesh_tracks.size()==76)
	var skeletons: Dictionary={}
	var joint_file:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_SKELETON)
	if FileAccess.file_exists(joint_file):
		assert(FileAccess.get_sha256(joint_file)==Profiles.SKELETON_DIGEST)
		skeletons=JSON.parse_string(FileAccess.get_file_as_string(joint_file))
		assert(skeletons.size()==58)
	var links: Dictionary={}
	var link_file:=OS.get_environment("MTE_CTR_HOME").path_join(Profiles.ATTACK_LINKS)
	if not skeletons.is_empty() and FileAccess.file_exists(link_file):
		assert(FileAccess.get_sha256(link_file)==Profiles.LINKS_DIGEST)
		links=JSON.parse_string(FileAccess.get_file_as_string(link_file))
		assert(links.size()==32)
	var link_bytes:=0
	var link_cues:=0
	var joint_cues:=0
	var joint_bytes:=0
	var mesh_cues:=0
	var mesh_bytes:=0
	var uv_cues:=0
	var uv_launches:=0
	var sheet_cues:=0
	var angle_cues:=0
	var cycle_births:=0
	var pose_births:=0
	var scaled_orbits:=0
	var animated_orbits:=0
	var path_cues:=0
	var path_births:=0
	var orbit_cues:=0
	var facing_modes:=[0,0,0]
	var rotation_pages:=0
	var rotation_cues:=0
	var rotation_births:=0
	var rotation_modes:=[0,0,0,0,0]
	var paint_pages:=0
	var paint_cues:=0
	var paint_births:=0
	var rgb_tracks:=0
	var fade_tracks:=0
	var sampled_pages:=0
	var sampled_cues:=0
	var sampled_births:=0
	var clock_counts:=[0,0,0]
	var clock_births:=[0,0,0]
	var sized_cues:=0
	var sized_births:=0
	var curved:=0
	var animated:=0
	var checked:=0
	var births:=0
	var largest:=0
	for row in rows.values():
		for part in row.get("surface_modes",{}):
			var text: String = row[part] if part in ["presentation","alternate"] else row.variants[part]
			var bytes:=Marshalls.base64_to_raw(text).decompress_dynamic(393216,FileAccess.COMPRESSION_DEFLATE)
			var seq:=int(part) if part.is_valid_int() else 0
			assert(Profiles.valid_presentation(bytes,int(row.serial),part=="alternate",seq))
			var start:=bytes.size()
			assert(Profiles.apply_surface_modes(row,part,bytes,{},particles,curves,motions,sizes,colors,rotations,paths,poses,cycles,uv_tracks,mesh_tracks,skeletons,links,materials))
			if materials.has(text.sha256_text()):
				var table:=Marshalls.base64_to_raw(materials[text.sha256_text()])
				var cursor:=0
				while cursor<table.size():
					var cue:=131104+20*table.decode_u16(cursor)
					var mode:=table[cursor+8]
					assert(bytes.decode_u16(cue+18)==0x4e00+mode)
					assert(bytes.decode_u16(cue+16)==table.decode_u16(cursor+2))
					blends[mode]+=1
					painted_frames+=table.decode_u16(cursor+6)
					var samples:=table.decode_u16(cursor+10)
					if samples>1: animated_surfaces+=1
					cursor+=12+4*samples
			assert(bool(bytes.decode_u32(28)&Profiles.MESH_FLAG)==mesh_tracks.has(text.sha256_text()))
			if bytes.decode_u32(28)&Profiles.MESH_FLAG:
				var packet:=Marshalls.base64_to_raw(mesh_tracks[text.sha256_text()])
				var section:=bytes.decode_u32(start)
				assert(section==4*bytes.decode_u32(8)+packet.size()-4*packet.decode_u16(0))
				var prior_programs:=programs
				var offset:=4+4*bytes.decode_u32(8)
				for i in bytes.decode_u32(8):
					var record:=bytes.decode_u32(start+4+4*i)
					if not record: continue
					assert(offset==record)
					offset+=16+4*bytes.decode_u16(start+record+4)
					if bytes[start+record+7]&8:
						assert(combined and Profiles.valid_combiner(bytes,start+offset))
						offset+=Profiles.COMBINER_BYTES
						programs+=1
				assert(offset==section)
				if programs>prior_programs: program_pages+=1
				mesh_cues+=packet.decode_u16(2)
				mesh_bytes+=section
				start+=section
				bytes.encode_u32(28,bytes.decode_u32(28)&~Profiles.MESH_FLAG)
			assert(bool(bytes.decode_u32(28)&Profiles.SKELETON_FLAG)==skeletons.has(text.sha256_text()))
			if bytes.decode_u32(28)&Profiles.SKELETON_FLAG:
				var rig:=Marshalls.base64_to_raw(skeletons[text.sha256_text()])
				assert(bytes.slice(start,start+rig.size())==rig)
				for i in bytes.decode_u32(8):
					if rig.decode_u32(4+4*i): joint_cues+=1
				joint_bytes+=rig.size()
				start+=rig.size()
				bytes.encode_u32(28,bytes.decode_u32(28)&~Profiles.SKELETON_FLAG)
			assert(bool(bytes.decode_u32(28)&Profiles.LINKS_FLAG)==links.has(text.sha256_text()))
			if bytes.decode_u32(28)&Profiles.LINKS_FLAG:
				var packet:=Marshalls.base64_to_raw(links[text.sha256_text()])
				assert(bytes.slice(start,start+packet.size())==packet)
				for i in bytes.decode_u32(8):
					if packet.decode_u16(2+2*i): link_cues+=1
				link_bytes+=packet.size()
				start+=packet.size()
				bytes.encode_u32(28,bytes.decode_u32(28)&~Profiles.LINKS_FLAG)
			var keyed:=curves.has(text.sha256_text())
			var format:=Profiles.MOTION if not motions.is_empty() else (Profiles.CURVES if keyed else Profiles.PARTICLES)
			var textured:=bytes.decode_u32(28)==Profiles.TEXTURE
			assert(textured==uv_tracks.has(text.sha256_text()))
			var cycled:=textured or bytes.decode_u32(28)==Profiles.CYCLES
			if not textured: assert(cycled==cycles.has(text.sha256_text()))
			var posed:=cycled or bytes.decode_u32(28)==Profiles.POSES
			if not cycled: assert(posed==poses.has(text.sha256_text()))
			var directed:=posed or bytes.decode_u32(28)==Profiles.PATHS
			if not posed: assert(directed==paths.has(text.sha256_text()))
			var rotated:=rotations.has(text.sha256_text())
			var painted:=colors.has(text.sha256_text())
			if not directed: assert(rotated==(bytes.decode_u32(28)==Profiles.ROTATION))
			if rotated: rotation_pages+=1
			var sampled:=bytes.decode_u32(28)==Profiles.SAMPLED_SIZES
			var prior_sizes:=sampled_cues
			if painted:
				assert(directed or rotated or bytes.decode_u32(28)==Profiles.SAMPLED_COLORS)
				paint_pages+=1
			elif not sampled and not rotated and not directed:
				assert(bytes.decode_u32(28)==(Profiles.DIMENSIONS if not sizes.is_empty() else format))
			if keyed: curved+=1
			var count:=bytes.decode_u32(8)
			var orbit_base:=start+count*(Profiles.RUN_BYTES+Profiles.CURVE_BYTES+Profiles.MOTION_BYTES)
			var pose_base:=orbit_base+(count*Profiles.ORBIT_BYTES if directed else 0)
			var cycle_base:=pose_base+(count*4 if posed else 0)
			var uv_base:=cycle_base+(count*4 if cycled else 0)
			var launch_base:=uv_base+(count*4 if textured else 0)
			for i in count:
				if textured and bytes.decode_u32(uv_base+4*i):
					var entry:=launch_base+bytes.decode_u32(uv_base+4*i)
					assert(bytes.decode_u16(entry)==i)
					uv_cues+=1
					uv_launches+=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
				if cycled and bytes.decode_u32(cycle_base+4*i):
					var entry:=launch_base+bytes.decode_u32(cycle_base+4*i)
					assert(bytes.decode_u16(entry)==i)
					cycle_births+=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
					if bytes[entry+2]: sheet_cues+=1
					if bytes[entry+5]: angle_cues+=1
				if posed and bytes.decode_u32(pose_base+4*i):
					var entry:=launch_base+bytes.decode_u32(pose_base+4*i)
					assert(bytes.decode_u16(entry)==i)
					pose_births+=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
					if bytes[entry+2]: plane_cues+=1
					var steps:=bytes.decode_u32(entry+44)
					if steps: scaled_orbits+=1
					if steps>1: animated_orbits+=1
				if directed:
					var mode:=bytes.decode_u16(start+i*Profiles.RUN_BYTES+30)>>4
					var orbit:=bytes.decode_float(orbit_base+i*Profiles.ORBIT_BYTES+12)!=0
					facing_modes[mode]+=1
					if orbit: orbit_cues+=1
					if mode or orbit:
						path_cues+=1
						path_births+=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
				if bytes.decode_u16(start+i*Profiles.RUN_BYTES+30)&4:
					sized_cues+=1
					sized_births+=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
				births+=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
				if bytes.decode_u16(start+i*Profiles.RUN_BYTES+30)&8:
					assert(rotated)
					rotation_cues+=1
					rotation_births+=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
					var offset:=bytes.decode_u16(start+i*Profiles.RUN_BYTES+28)*4
					var record:=launch_base+offset
					assert(bytes.decode_u16(record)==i)
					rotation_modes[bytes[record+3]]+=1
				if keyed or sampled or painted or rotated or directed:
					var mask:=bytes.decode_u32(start+count*Profiles.RUN_BYTES+i*Profiles.CURVE_BYTES)
					if mask: animated+=1
					if mask&48:
						assert(painted)
						paint_cues+=1
						paint_births+=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
						if mask&16: fade_tracks+=1
						if mask&32: rgb_tracks+=1
					if mask&8:
						assert((sampled or painted or rotated or directed) and not mask&2)
						sampled_cues+=1
						var launches:=bytes.decode_u16(start+i*Profiles.RUN_BYTES+2)
						var clock:=bytes.decode_u32(start+count*Profiles.RUN_BYTES+i*Profiles.CURVE_BYTES+40)
						assert(clock<=Profiles.SIZE_AGE)
						var mode:=0 if clock==Profiles.SIZE_AGE else (1 if clock else 2)
						clock_counts[mode]+=1
						clock_births[mode]+=launches
						sampled_births+=launches
			if sampled_cues>prior_sizes: sampled_pages+=1
			checked+=1
			largest=maxi(largest,bytes.size())
	assert(checked==643 and births==178708)
	if not materials.is_empty():
		assert(blends==[0,64,131,3,10] and painted_frames==10071 and animated_surfaces==7)
		print("Verified 208 mesh materials and seven surfaces with animated color in 10071 existing keys.")
	if not links.is_empty():
		assert(link_cues==243 and link_bytes==12288)
		print("Verified 243 linked particle cues in %d bytes." % link_bytes)
	if not skeletons.is_empty():
		assert(joint_cues==145 and joint_bytes==888804)
		print("Verified 145 skeletal cues in %d bytes." % joint_bytes)
	if not mesh_tracks.is_empty():
		assert(programs==(173 if combined else 0) and program_pages==(72 if combined else 0))
		assert(mesh_cues==206 and mesh_bytes==36444+programs*Profiles.COMBINER_BYTES)
		if combined: print("Verified 173 six-stage material programs across 72 pages.")
		print("Verified 206 mesh tracks in %d bytes." % mesh_bytes)
	if curves.is_empty(): assert(largest==361352)
	else:
		if not sizes.is_empty():
			assert(sized_cues==8522 and sized_births==births)
			assert(sampled_pages==175 and sampled_cues==359 and sampled_births==4837)
			assert(clock_counts==[256,99,4] and clock_births==[3128,1643,66])
			print("Verified dimensions for %d cues and %d launches." % [sized_cues,sized_births])
		if not colors.is_empty():
			assert(paint_pages==68 and paint_cues==190 and paint_births==6386)
			assert(rgb_tracks==126 and fade_tracks==68)
			print("Verified 126 RGB and 68 opacity tracks for 6386 launches.")
		assert(curved==640 and animated==(7857 if sizes.is_empty() else (7917 if colors.is_empty() else 7947)))
		if not rotations.is_empty():
			assert(rotation_pages==548 and rotation_cues==3147 and rotation_births==77549)
			assert(rotation_modes==[2502,524,88,16,17])
			print("Verified 3147 rotation records across 77549 launches.")
		if not paths.is_empty():
			assert(path_cues==2366 and path_births==75368 and orbit_cues==498)
			assert(facing_modes[1]==884 and facing_modes[2]==1190)
			if not poses.is_empty():
				assert(plane_cues==1040 and pose_births==19220)
				if not uv_tracks.is_empty():
					assert(uv_cues==164 and uv_launches==4627)
					print("Verified UV tracks on 164 cues with 4627 launches.")
				if not cycles.is_empty():
					assert(sheet_cues==1431 and angle_cues==294 and cycle_births==50439)
					var expected:=374432 if mesh_tracks.is_empty() else 379272
					if not skeletons.is_empty(): expected+=78732
					if not links.is_empty(): expected+=4812
					assert(largest==expected and largest<=Profiles.LINKED_LIMIT)
					print("Verified 1431 texture sheets and 294 animated emitter rotations.")
				else: assert(largest==374184)
				assert(scaled_orbits==119 and animated_orbits==112)
				print("Verified 1040 tilted planes and 119 orbit scale tracks.")
			else: assert(largest==373992)
			print("Verified 2366 particle paths across 75368 launches.")
		else:
			assert(largest==(366384 if motions.is_empty() else (373256 if rotations.is_empty() else 373448)))
		if not motions.is_empty(): print("Verified motion on 643 pages. Largest page uses %d bytes." % largest)
		print("Verified %d curve pages and %d animated cues." % [curved,animated])
	print("Verified %d particle pages and %d births." % [checked,births])

func _initialize() -> void:
	_check_omega()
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
	if args.size()==2 and args[0]=="--particles":
		_check_particle_pack(args[1])
	elif args.size():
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
