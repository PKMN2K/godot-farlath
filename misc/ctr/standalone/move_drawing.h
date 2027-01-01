/**************************************************************************/
/*  move_drawing.h                                                        */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#ifndef MOVE_DRAWING_H
#define MOVE_DRAWING_H
#include <type_traits>

static C3D_Tex move_texture;
static ParticleQuads *particle_quads;
static AttackMeshIndex *attack_meshes;
static const MovePresentation *uploaded_move;
// Give the sampler a single tile so a scrolling triangle can cross a
// repeat seam without filtering in a neighboring cell. Share identical
// tiles across instances and recipients for the current page generation.
static struct {
	unsigned tile, wrap;
	C3D_Tex image;
} mesh_images[4];
static unsigned mesh_image_count;
static void clear_mesh_images() {
	while (mesh_image_count) {
		C3D_TexDelete(&mesh_images[--mesh_image_count].image);
	}
}
static C3D_Tex *mesh_image(unsigned tile, unsigned wrap) {
	for (unsigned i = 0; i < mesh_image_count; ++i) {
		if (mesh_images[i].tile == tile && mesh_images[i].wrap == wrap) {
			return &mesh_images[i].image;
		}
	}
	return nullptr;
}
static void prepare_mesh_images(const MovePresentation &fx) {
	clear_mesh_images();
	if (!fx.meshed()) {
		return;
	}
	unsigned grid = fx.track()->grid;
	for (unsigned i = 0; i < fx.count; ++i) {
		const MeshUV *track = fx.mesh_uv(i);
		unsigned tile = fx.cues()[i].tile;
		if (!track || mesh_image(tile, track->wrap)) {
			continue;
		}
		if (mesh_image_count == sizeof(mesh_images) / sizeof(*mesh_images)) {
			break;
		}
		auto &entry = mesh_images[mesh_image_count];
		if (!textureInit(&entry.image, 256 / grid, 256 / grid, 1, GPU_RGBA4)) {
			break;
		}
		entry.tile = tile;
		entry.wrap = track->wrap;
		MeshUV::copy_tile(static_cast<uint16_t *>(entry.image.data), static_cast<const uint16_t *>(move_texture.data), grid, tile);
		C3D_TexSetWrap(&entry.image, GPU_TEXTURE_WRAP_PARAM(entry.wrap & 3), GPU_TEXTURE_WRAP_PARAM(entry.wrap >> 2));
		C3D_TexFlush(&entry.image);
		++mesh_image_count;
	}
}
static void release_move_texture() {
	if (attack_meshes) {
		linearFree(attack_meshes);
		attack_meshes = nullptr;
	}
	if (particle_quads) {
		linearFree(particle_quads);
		particle_quads = nullptr;
	}
	clear_mesh_images();
	if (uploaded_move) {
		C3D_TexDelete(&move_texture);
		uploaded_move = nullptr;
	}
}
static Point move_offset(Point p, float dx, float dy, float dz) {
	return pt(p.x + camRight * dx - camSin * camElev * dy + camSin * camCos * dz, p.y + camCos * dy + camElev * dz, p.z - camSin * dx - camRight * camElev * dy + camRight * camCos * dz);
}
static void prepare_move_atlas(uint16_t *dest, const MovePresentation *fx) {
	memcpy(dest, fx->atlas(), fx->atlas_bytes());
	if (fx != mind_blown_heads) {
		return;
	}
	// The face colour uses the source alpha channel as a mask. Restore
	// surface opacity on both RGBA4 tiles, preserving the RGB nibbles.
	for (unsigned index = 0; index < 8; index += 4) {
		unsigned tile = fx->cues()[index].tile;
		for (unsigned row = 0; row < 4; ++row) {
			// Each 32x32 tile spans four rows of four swizzled 8x8 blocks.
			unsigned block = (tile / 4 * 4 + row) * 16 + tile % 4 * 4;
			for (unsigned i = 0; i < 256; ++i) {
				dest[block * 64 + i] |= 15;
			}
		}
	}
}
static bool visible_move_cue(const MovePresentation *fx, unsigned index, bool shiny) {
	// Shared explosion particles follow the two four-mesh heads.
	return fx != mind_blown_heads || index >= 8 || (index >= 4) == shiny;
}
// A directional light strip uses the same camera-facing width at both
// endpoints. Compute its perpendicular after perspective division so an
// oblique shot stays aligned as the camera follows the action.
static void draw_beam(Point source, Point target, float u, float v, float w, float width, uint32_t color) {
	float d0 = fmaxf(.25f, view_depth(source.x, source.y, source.z));
	float d1 = fmaxf(.25f, view_depth(target.x, target.y, target.z));
	Point delta = pt((target.x - camX) / d1 - (source.x - camX) / d0, (target.y - camY) / d1 - (source.y - camY) / d0, (target.z - camZ) / d1 - (source.z - camZ) / d0);
	float x = camRight * delta.x - camSin * delta.z;
	float y = camCos * delta.y - camElev * (camSin * delta.x + camRight * delta.z);
	float length = sqrtf(x * x + y * y);
	if (length < .0001f) {
		return;
	}
	for (int layer = 0; layer < 2 && cursor3d + 6 <= vertexLimit; ++layer) {
		float size = (layer ? .34f : 1.f) * fminf(.22f, fmaxf(width, .08f));
		float dx = -y * size / length, dy = x * size / length;
		float r0 = 2 * d0 / (d0 + d1), r1 = 2 * d1 / (d0 + d1);
		Point strip[] = { move_offset(source, -dx * r0, -dy * r0, .02f), move_offset(source, dx * r0, dy * r0, .02f), move_offset(target, dx * r1, dy * r1, .02f), move_offset(target, -dx * r1, -dy * r1, .02f) };
		static const int order[] = { 0, 1, 2, 0, 2, 3 };
		for (int k : order) {
			vertex(strip[k], u + ((k == 1 || k == 2) ? w : 0), v + (k < 2 ? 0 : w), layer ? color | 0xffffff : color);
		}
	}
}

// A single atlas can switch blend factors many times in one sequence.
// The game draws attack meshes without the battler light table. Use
// the incoming vertex color for the white diffuse input on barriers.
// Other stages retain their source operands, including the previous
// color buffer. Never leave the effect state on subsequent particles.
static void attack_combiner(const AttackCombiner *program) {
	for (int i = 0; i < 6; ++i) {
		C3D_TexEnv *env = C3D_GetTexEnv(i);
		C3D_TexEnvInit(env);
		if (program) {
			const auto &stage = program->stages[i];
			env->srcRgb = stage.sources & 0xfff;
			if (env->srcRgb == 0xf1f && stage.functions == 1) {
				C3D_TexEnvSrc(env, C3D_RGB, GPU_PREVIOUS, GPU_PRIMARY_COLOR);
			}
			env->srcAlpha = stage.sources >> 16;
			env->opAll = stage.operands;
			env->funcRgb = stage.functions & 15;
			env->funcAlpha = stage.functions >> 16;
			env->color = stage.color;
		} else if (!i) {
			C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR);
			C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
		}
	}
	C3D_TexEnvBufUpdate(C3D_RGB, program ? (program->update >> 8) & 15 : 0);
	C3D_TexEnvBufUpdate(C3D_Alpha, 0);
	C3D_TexEnvBufColor(program ? program->buffer : 0);
	C3D_AlphaTest(!program || (program->alpha & 1), GPU_GREATER, program ? 0 : 10);
}

static void attack_material(unsigned mode) {
	GPU_BLENDEQUATION equation = GPU_BLEND_ADD;
	GPU_BLENDFACTOR source = GPU_SRC_ALPHA, target = GPU_ONE_MINUS_SRC_ALPHA;
	switch (mode & 7) {
		case 2:
			target = GPU_ONE;
			break;
		case 3:
			equation = GPU_BLEND_REVERSE_SUBTRACT;
			target = GPU_ONE;
			break;
		case 4:
			source = GPU_ONE;
			target = GPU_ZERO;
			break;
		case 5:
			source = GPU_DST_COLOR;
			target = GPU_ZERO;
			break;
	}
	C3D_AlphaBlend(equation, GPU_BLEND_ADD, source, target, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
	// This renderer uses reversed depth. Sprites test against the opaque
	// scene when requested but never mask later translucent layers.
	C3D_DepthTest(true, mode & 8 ? GPU_GREATER : GPU_ALWAYS, GPU_WRITE_COLOR);
}

static void draw_indexed_attack(int begin, int count, const uint16_t *indices) {
	C3D_BufInfo buffers;
	BufInfo_Init(&buffers);
	BufInfo_Add(&buffers, stream + begin, sizeof(WorldVertex), 3, 0x210);
	BufInfo_Add(&buffers, &stream[begin].rgba, sizeof(WorldVertex), 1, 3);
	C3D_SetBufInfo(&buffers);
	C3D_DrawElements(GPU_TRIANGLES, count, C3D_UNSIGNED_SHORT, indices);
}

// Submit adjacent runs together without sorting translucent particles.
static void draw_particle_batch(int begin, unsigned mode, bool indexed, C3D_Tex *image = &move_texture) {
	if (cursor3d == begin) {
		return;
	}
	attack_material(mode);
	if (!indexed) {
		sendBatch(begin, image);
		return;
	}
	C3D_TexBind(0, image);
	while (begin < cursor3d) {
		int quads = ParticleQuads::batch(cursor3d - begin);
		draw_indexed_attack(begin, quads * 6, particle_quads->indices);
		begin += quads * 4;
	}
	C3D_SetBufInfo(&default_stream);
}

struct AttackAnchor {
	Point center, surface, muzzle;
};
static ParticleVector particle_view(Point d) {
	const float forward = camSin * d.x + camRight * d.z;
	return { camRight * d.x - camSin * d.z, camCos * d.y - camElev * forward, camCos * forward + camElev * d.y };
}

// Mesh corners and emitter pivots use the same roll, nonuniform scale,
// yaw and camera-dependent size limit. The billboard keeps its own axes.
struct AttackModelFrame {
	Point center;
	float rx, ry, cy, sy, cr, sr;
	AttackModelFrame(Point p, float x, float y, float yaw, float roll) :
			center(p), rx(x), ry(y), cy(cosf(yaw)), sy(sinf(yaw)), cr(cosf(roll)), sr(sinf(roll)) {}
	Point apply(float px, float py, float pz) const {
		float x = (px * cr - py * sr) * rx / 116, y = (py * cr + px * sr) * ry / 116, z = pz * rx / 116;
		return pt(center.x + x * cy + z * sy, center.y + y, center.z + z * cy - x * sy);
	}
};
static float attack_scale(Point p, float sx, float sy, bool model) {
	float depth = fmaxf(.1f, view_depth(p.x, p.y, p.z) - .25f);
	float cap = depth * (model ? .48f : .32f) / fmaxf(.2f, cameraLens);
	return fminf(1.f / 4096, cap / fmaxf(1.f, fmaxf(sx, sy)));
}
static Point emitter_pivot(const MovePresentation &fx, const ParticleLink &link, float frame,
		AttackAnchor source, AttackAnchor target, float heading, float sn, float cs) {
	const MoveCue &model = fx.cues()[link.model];
	const unsigned length = model.end - model.start;
	AttackSample s = AttackSample::at(frame - model.start, length);
	const AttackKey &a = fx.keys()[link.key + s.frame];
	const AttackKey &b = s.frame + 1 < length ? fx.keys()[link.key + s.frame + 1] : a;
	Point p = between(source.center, target.center, unit(s.mix(a.link, b.link) / 4096.f));
	float dx = s.mix(a.x, b.x) * .001f, dy = s.mix(a.y, b.y) * .001f, dz = s.mix(a.z, b.z) * .001f;
	p = pt(p.x + cs * dx + sn * dz, p.y + dy, p.z - sn * dx + cs * dz);
	float sx = s.mix(a.sx, b.sx), sy = s.mix(a.sy, b.sy);
	float scale = attack_scale(p, sx, sy, true);
	AttackModelFrame transform(p, sx * scale, sy * scale, s.rotation(a.yaw, b.yaw) + heading, s.rotation(a.roll, b.roll));
	float age = model.start + s.frame + s.fraction - fx.cues()[link.first].start;
	ParticleVector v = link.sample(age);
	return transform.apply(116.f * v.x, 116.f * v.y, 116.f * v.z);
}

// One 24 KiB table for both particle formats. Drawing is serial.
static ParticleRollCache particle_rolls;
static ParticleWindow particle_windows[MovePresentation::MAX_CUES];

// The stream is sorted by birth within a cue. The trajectory and the
// sprite's envelope have separate clocks from the move camera and audio.
template <typename Particle>
static void draw_emitter(const Particle *particles, const MovePresentation &fx, unsigned i, AttackSample now, const AttackKey *keys,
		AttackAnchor source, AttackAnchor target, float heading, float sn, float cs, bool indexed) {
	const MoveCue &cue = fx.cues()[i];
	const ParticleRun &run = fx.runs()[i];
	particles += run.first;
	const float time = now.frame - cue.start + now.fraction;
	// Birth and expiry are integral, even when rendering a fractional
	// sample. Every recipient of this cue shares the same live range.
	ParticleWindow &window = particle_windows[i];
	window.seek(particles, run.count, int(time));
	if (window.first == window.end) {
		return;
	}
	const ParticleCurves *curves = fx.curved() ? fx.curves() + i : nullptr;
	const ParticleLaunch *launches = fx.moving() ? fx.launches() : nullptr;
	const ParticleRotation *turn = run.rotating() ? run.turn(launches) : nullptr;
	const bool sampled_rgb = curves && (curves->mask & ParticleCurves::SAMPLED_RGB);
	unsigned length = cue.end - cue.start;
	unsigned grid = fx.track()->grid;
	float side = 1.f / grid, w = side - 1.f / 256;
	bool depth_test = cue.material() & 8;
	Point from = depth_test ? source.surface : source.center;
	if ((cue.scale == 2 || cue.scale == 256) && cue.role != 1) {
		from = source.muzzle;
	}
	Point to = depth_test ? target.surface : target.center;
	// Field coordinates are relative to the center line. Positive Z points
	// towards the attacking team. A second recipient must not turn the
	// whole weather system or spawn another copy of it.
	if (run.field()) {
		from = to = pt(0.f, 0.f, 0.f);
		sn = 0.f;
		cs = source.center.z < 0 ? -1.f : 1.f;
	}
	ParticleSteps steps;
	// The emitter draw is serial. Keep the 6 KiB scratch buffer off the ARM stack.
	static ParticleOrbitSteps orbit_steps;
	const ParticleUV *texture = fx.uv(i);
	const ParticleCycle *cycle = fx.cycle(i);
	const bool animated = cycle && cycle->keys;
	const bool cycling = cycle && cycle->count;
	const bool individual_tile = cycling && cycle->per_launch();
	const bool fixed_roll = turn && turn->mode == ParticleRotation::FIXED && turn->values()[0] == 0.f;
	const ParticlePose *pose = fx.pose(i);
	const bool tilted = pose && pose->count;
	const bool scaled = pose && pose->scales;
	ParticleFrame instance = {};
	ParticleMotion local_motion = {};
	ParticleOrbit local_orbit = {};
	const ParticleOrbit *orbit = fx.paths() && fx.orbits()[i].rate ? fx.orbits() + i : nullptr;
	if (animated || pose) {
		instance = ParticleFrame::rotation(animated ? *cycle->base() : pose->instance);
	}
	const ParticleVector angles = animated ? cycle->orientation(time) : ParticleVector{};
	const ParticleFrame current_frame = animated ? ParticleFrame::rotation(angles) : instance;
	// Motion vectors already contain the baked rotation. Replace it once.
	// Displacement-facing particles also need the prior emitter orientation.
	auto oriented = [&](ParticleVector offset, float tick) {
		if (!animated) {
			return offset;
		}
		const ParticleVector local = instance.inverse(offset);
		return tick == time ? current_frame.apply(local) : ParticleFrame::rotation(cycle->orientation(tick)).apply(local);
	};
	if (scaled) {
		// The motion bake already applied the instance transform. Undo it
		// before turning the particle, then apply this tick's scale once.
		ParticleVector axis = instance.inverse({ orbit->x, orbit->y, orbit->z });
		local_orbit = { axis.x, axis.y, axis.z, orbit->rate };
		orbit = &local_orbit;
		const ParticleMotion &m = fx.motions()[i];
		ParticleVector force = pose->unscale(instance, m.force);
		local_motion = { m.drag, { force.x, force.y, force.z } };
	}
	if (orbit) {
		orbit_steps.reset(orbit->rate);
	}
	// Pick one axis for the cue so a changing aspect ratio never flips it by 90 degrees.
	const AttackKey &middle = keys[length / 2];
	const bool vertical = abs(int16_t(middle.sy)) >= abs(int16_t(middle.sx));
	const ParticleLink *link = fx.link(i);
	// Placement follows the absolute command clock, independent of each
	// particle's age. Command 56 releases back to the ordinary cue path.
	struct Placement {
		Point anchor;
		ParticleVector shift;
	};
	auto placement = [&](AttackSample s, float tick) -> Placement {
		if (link && tick >= 0 && tick < link->end - cue.start) {
			return { emitter_pivot(fx, *link, cue.start + tick, source, target, heading, sn, cs), {} };
		}
		const AttackKey &k = keys[s.frame];
		const AttackKey &l = s.frame + 1 < length ? keys[s.frame + 1] : k;
		return { between(from, to, unit(s.mix(k.link, l.link) / 4096.f)),
			{ s.mix(k.x, l.x) * .001f, s.mix(k.y, l.y) * .001f, s.mix(k.z, l.z) * .001f } };
	};
	auto place = [&](const Placement &origin, ParticleVector offset) {
		const Point &anchor = origin.anchor;
		float dx = origin.shift.x + offset.x, dy = origin.shift.y + offset.y, dz = origin.shift.z + offset.z;
		return pt(anchor.x + cs * dx + sn * dz, anchor.y + dy, anchor.z - sn * dx + cs * dz);
	};
	// The trajectory parameters are shared by every launch in a run.
	const ParticleMotion *trajectory = fx.moving() ? (scaled ? &local_motion : fx.motions() + i) : nullptr;
	const AttackSample stamp = AttackSample::at(time, length);
	const AttackKey &k = keys[stamp.frame];
	const AttackKey &l = stamp.frame + 1 < length ? keys[stamp.frame + 1] : k;
	float local = time;
	AttackSample sample = stamp;
	Placement origin = placement(stamp, time);
	ParticleEnvelope envelope = {};
	ParticleWeights weights = {};
	struct Endpoint {
		Placement origin;
		ParticleWeights weights;
	};
	Endpoint previous = {}, next_tick = {};
	float u = 0, v = 0;
	auto select_tile = [&](unsigned tile) {
		u = (tile % grid) * side + .5f / 256;
		v = (tile / grid) * side + .5f / 256;
	};
	for (unsigned j = window.first; j < window.end && cursor3d + (indexed ? 4 : 6) <= vertexLimit; ++j) {
		const Particle &particle = particles[j];
		if (!window.ordered && !particle.live(time)) {
			continue;
		}
		const bool new_burst = !envelope.matches(particle.born, particle.life);
		if (new_burst) {
			// Projectile keys advance from the first birth, while instance
			// dimensions and attachments stay on the command clock.
			if (cue.role == 3) {
				local = time - particle.born + particles[0].born;
				sample = AttackSample::at(local, length);
				origin = placement(sample, time);
			}
			const AttackKey &key = keys[sample.frame];
			const AttackKey &next = sample.frame + 1 < length ? keys[sample.frame + 1] : key;
			envelope.update(particle.born, particle.life, time, sample.tint(key.rgba, next.rgba), run, curves, launches);
			// Age and lifetime clocks agree throughout the burst. Palette
			// choices and random start offsets still need the launch index.
			if (!individual_tile) {
				select_tile(cycling ? cycle->tile(envelope.age, particle.life, run.first + j) : key.yaw);
			}
		}
		const AttackKey &key = keys[sample.frame];
		const AttackKey &next = sample.frame + 1 < length ? keys[sample.frame + 1] : key;
		unsigned alpha = envelope.alpha;
		float width = envelope.width, height = envelope.height;
		if (!alpha || !width || !height || key.yaw >= grid * grid) {
			continue;
		}
		const float age = envelope.age, phase = envelope.phase;
		const uint32_t rgba = sampled_rgb ? curves->sampled_tint(envelope.rgba, launches, age, phase, run.first + j) : envelope.rgba;
		Point p, direction = {};
		if constexpr (std::is_same_v<Particle, ParticleLaunch>) {
			const ParticleMotion &motion = *trajectory;
			if (new_burst) {
				weights = steps.at(envelope.age, motion.drag);
				if (run.facing() == ParticleRun::DISPLACEMENT) {
					// Share the attachment and drag samples within a burst.
					// Individual particles still use their own launch vectors.
					auto endpoint = [&](float at) -> Endpoint {
						float delta = at - envelope.age;
						return { placement(AttackSample::at(local + delta, length), time + delta), steps.at(at, motion.drag) };
					};
					if (envelope.age > 0) {
						previous = endpoint(envelope.age < 1 ? 0 : envelope.age - 1);
					}
					if (envelope.age < 1) {
						next_tick = endpoint(1);
					}
				}
			}
			ParticleLaunch local_launch;
			if (scaled) {
				ParticleVector a = pose->unscale(instance, particle.origin);
				ParticleVector v = pose->unscale(instance, particle.velocity);
				local_launch = { particle.born, particle.life, particle.scale, 0, 0, { a.x, a.y, a.z }, { v.x, v.y, v.z } };
			}
			const ParticleLaunch &launch = scaled ? local_launch : particle;
			auto position = [&](float at, const Placement &at_origin, ParticleWeights at_weights) {
				ParticleVector offset = orbit ? orbit_steps.position(at, *orbit, launch, motion, at_weights)
											  : ParticleVector{ particle.position(0, at_weights, motion), particle.position(1, at_weights, motion), particle.position(2, at_weights, motion) };
				if (scaled) {
					offset = pose->transform(instance, offset, time + (at - age));
				}
				return place(at_origin, oriented(offset, time + (at - age)));
			};
			p = position(age, origin, weights);
			if (run.facing() == ParticleRun::VELOCITY) {
				ParticleVector v = ParticleVector::velocity(launch, motion, weights);
				if (scaled) {
					v = pose->transform(instance, v, time);
				}
				v = oriented(v, time);
				direction = pt(cs * v.x + sn * v.z, v.y, cs * v.z - sn * v.x);
			} else if (run.facing() == ParticleRun::DISPLACEMENT) {
				// Sample both endpoints in this camera and attachment frame. Birth
				// uses the first segment, never a point before the particle existed.
				Point last = age == 0 ? p : position(age < 1 ? 0 : age - 1, previous.origin, previous.weights);
				Point current = age < 1 ? position(1, next_tick.origin, next_tick.weights) : p;
				direction = pt(current.x - last.x, current.y - last.y, current.z - last.z);
			}
		} else {
			p = place(origin, { particle.position(0, phase), particle.position(1, phase), particle.position(2, phase) });
		}
		float depth = view_depth(p.x, p.y, p.z);
		float rx, ry;
		if (run.sized()) {
			rx = ParticleRun::radius(stamp, k.sx, l.sx, particle.scale, width);
			ry = ParticleRun::radius(stamp, k.sy, l.sy, particle.scale, height);
			if (!rx || !ry) {
				continue;
			}
			width = rx;
			height = ry;
			rx = fabsf(rx);
			ry = fabsf(ry);
			if (!tilted && depth - (depth_test ? .025f : 0.f) <= CAMERA_NEAR) {
				continue;
			}
		} else {
			// Legacy keys describe a whole cluster, including its envelope.
			if (depth < .28f) {
				continue;
			}
			float scale = particle.scale * (.46f / (128.f * 32.f * 4096.f));
			rx = sample.mix(key.sx, next.sx) * scale * fabsf(width);
			ry = sample.mix(key.sy, next.sy) * scale * fabsf(height);
			if (rx <= 0 || ry <= 0) {
				continue;
			}
			float cap = .32f * (depth - .25f) / fmaxf(.2f, cameraLens);
			float shrink = fminf(1.f, cap / fmaxf(rx, ry));
			rx *= shrink;
			ry *= shrink;
		}
		float ca, sa;
		if (!run.facing() || !particle_view(direction).alignment(particle_view(pt(p.x - camX, p.y - camY, p.z - camZ)), depth, vertical, ca, sa)) {
			const float roll = turn ? turn->rotation(age, run.first + j) : (particle.roll + age * run.spin) * .001f;
			// A tilted plane inherits the instance rotation in world space.
			float a = roll;
			if (!tilted) {
				a += animated ? angles.z : sample.rotation(key.roll, next.roll);
			}
			if (fixed_roll) {
				particle_rolls.sample(run.first + j, a, ca, sa);
			} else if (a == 0.f) {
				ca = 1.f;
				sa = 0.f;
			} else {
				ca = cosf(a);
				sa = sinf(a);
			}
		}
		if (individual_tile) {
			select_tile(cycle->tile(age, particle.life, run.first + j));
		}
		Point corners[4];
		float bias = depth_test ? .025f : 0.f;
		float far_depth = depth - bias;
		if (tilted) {
			// Roll in the particle plane, tilt in emitter space and finally
			// turn with the attack. Each corner has its own depth.
			ParticleFrame plane = pose->plane(age, run.first + j);
			Point center = move_offset(p, 0, 0, bias);
			for (int n = 0; n < 4; ++n) {
				float x = n == 1 || n == 2 ? rx : -rx, y = n < 2 ? -ry : ry;
				ParticleVector d = current_frame.apply(plane.apply({ x * ca - y * sa, x * sa + y * ca, 0 }));
				Point corner = pt(center.x + cs * d.x + sn * d.z, center.y + d.y, center.z - sn * d.x + cs * d.z);
				corners[n] = corner;
				far_depth = fmaxf(far_depth, view_depth(corner.x, corner.y, corner.z));
			}
			if (far_depth <= CAMERA_NEAR) {
				continue;
			}
		} else {
			for (int n = 0; n < 4; ++n) {
				float x = n == 1 || n == 2 ? rx : -rx, y = n < 2 ? -ry : ry;
				corners[n] = move_offset(p, x * ca - y * sa, x * sa + y * ca, bias);
			}
		}
		// Let the GPU clip a partially visible plane. Only the first
		// three blend modes use source alpha.
		if (run.sized() && (cue.material() & 7) <= 3 && far_depth < CAMERA_NEAR * 2.f) {
			alpha = unsigned(alpha * ParticleRun::near_opacity(far_depth, CAMERA_NEAR) + .5f);
			if (!alpha) {
				continue;
			}
		}
		uint32_t color = (ink(rgba) & 0xffffff) | (alpha << 24);
		if (texture) {
			ParticleUVFrame frame = texture->sample(age, particle.life, run.first + j);
			frame.polygons(width < 0, height < 0, texture->offset.count != 0, [&](const ParticleUVFrame::Vertex *poly, unsigned n) {
				if (cursor3d + int(3 * (n - 2)) > vertexLimit) {
					return;
				}
				auto emit = [&](ParticleUVFrame::Vertex q) {
					const Point a = corners[0], b = corners[1], d = corners[3];
					auto interpolate = [&](float origin, float right, float top) { return origin + (right - origin) * q.x + (top - origin) * q.y; };
					Point pos = pt(interpolate(a.x, b.x, d.x), interpolate(a.y, b.y, d.y), interpolate(a.z, b.z, d.z));
					vertex(pos, u + q.u * w, v + q.v * w, color);
				};
				for (unsigned k = 2; k < n; ++k) {
					emit(poly[0]);
					emit(poly[k - 1]);
					emit(poly[k]);
				}
			});
			continue;
		}
		const float left = width < 0 ? u + w : u, right = width < 0 ? u : u + w;
		const float top = height < 0 ? v + w : v, bottom = height < 0 ? v : v + w;
		vertex(corners[0], left, top, color);
		vertex(corners[1], right, top, color);
		vertex(corners[2], right, bottom, color);
		if (!indexed) {
			vertex(corners[0], left, top, color);
			vertex(corners[2], right, bottom, color);
		}
		vertex(corners[3], left, bottom, color);
	}
}

// Positions are relative to the two active attachment points, so the same
// page can play on either side and on any number of affected lanes.
static void draw_attack(const MovePresentation &fx, AttackSample now, AttackAnchor source, AttackAnchor target, bool first) {
	unsigned frame = now.frame;
	int begin = cursor3d;
	unsigned mode = 0;
	bool indexed = false;
	auto select_batch = [&](unsigned material, bool quads) {
		if (material != mode || indexed != quads) {
			draw_particle_batch(begin, mode, indexed);
			begin = cursor3d;
			mode = material;
			indexed = quads;
		}
	};
	float heading = atan2f(target.center.x - source.center.x, target.center.z - source.center.z);
	float sn = sinf(heading), cs = cosf(heading);
	unsigned grid = fx.track()->grid;
	float side = 1.f / grid;
	const AttackKey *run = fx.keys();
	for (unsigned i = 0; i < fx.count; ++i) {
		const MoveCue &cue = fx.cues()[i];
		const AttackKey *base = run;
		run += cue.end - cue.start;
		if (frame < cue.start || frame >= cue.end) {
			continue;
		}
		if (!first && !fx.per_target(i, frame)) {
			continue;
		}
		if (fx.particles() && fx.runs()[i].enabled) {
			// A UV transform may split a sprite into clipped polygons.
			select_batch(cue.material(), particle_quads && !fx.uv(i));
			if (fx.moving()) {
				draw_emitter(fx.launches(), fx, i, now, base, source, target, heading, sn, cs, indexed);
			} else {
				draw_emitter(fx.births(), fx, i, now, base, source, target, heading, sn, cs, indexed);
			}
			continue;
		}
		const AttackTrail history = AttackTrail::for_cue(cue);
		Point previous = {};
		for (unsigned trail = 0; trail < history.count; ++trail) {
			AttackSample sample;
			if (!history.sample(now, cue, trail, sample)) {
				break;
			}
			const AttackKey &key = base[sample.frame];
			const AttackKey &next = sample.frame + 1 < unsigned(cue.end - cue.start) ? base[sample.frame + 1] : key;
			uint32_t rgba = sample.tint(key.rgba, next.rgba);
			float sx = sample.mix(key.sx, next.sx), sy = sample.mix(key.sy, next.sy);
			if (!(rgba >> 24) || !sx || !sy) {
				continue;
			}
			// Billboards use the rotation word for the current frame of the
			// texture sheet. Models use it for their rotation about the Y axis.
			unsigned tile = cue.count ? cue.tile : key.yaw;
			if (tile >= grid * grid) {
				continue;
			}
			float u = (tile % grid) * side + .5f / 256, v = (tile / grid) * side + .5f / 256, w = side - 1.f / 256;
			select_batch(cue.material(), false);
			uint32_t color = (ink(rgba) & 0xffffff) | (rgba & 0xff000000);
			float link = unit(sample.mix(key.link, next.link) / 4096.f);
			Point from = (mode & 8) ? source.surface : source.center;
			// The launch point follows the same part of the rig through a
			// lunge. Continuous strips and their moving fronts stay together.
			if (!cue.count && mode && (cue.scale == 2 || cue.scale == 256) && cue.role != 1) {
				from = source.muzzle;
			}
			Point to = (mode & 8) ? target.surface : target.center;
			Point p = between(from, to, link);
			// Keep authored offsets in the attacker's local coordinate system.
			float dx = sample.mix(key.x, next.x) * .001f, dy = sample.mix(key.y, next.y) * .001f, dz = sample.mix(key.z, next.z) * .001f;
			p = pt(p.x + cs * dx + sn * dz, p.y + dy, p.z - sn * dx + cs * dz);
			// Do not pile up translucent copies when the head stops at the target.
			if (trail && p.x == previous.x && p.y == previous.y && p.z == previous.z) {
				continue;
			}
			previous = p;
			float mult = attack_scale(p, sx, sy, cue.count != 0);
			float rx = sx * mult, ry = sy * mult;
			// Attachment 256 is a continuous beam, distinct from the
			// individual particles that travel along the same path.
			if (!cue.count && cue.role == 3 && cue.scale == 256) {
				draw_beam(from, p, u, v, w, rx, color);
				continue;
			}
			float roll = sample.rotation(key.roll, next.roll);
			float age = sample.frame + sample.fraction;
			if (cue.count) {
				const auto mesh = attack_meshes ? attack_meshes->ranges[i] : AttackMeshIndex::Range{};
				const int size = mesh.count ? mesh.count : cue.count;
				if (cursor3d + size > vertexLimit) {
					continue;
				}
				const AttackSkeleton *skeleton = fx.skeleton(i);
				AttackPose pose;
				if (skeleton) {
					pose.sample(*skeleton, sample);
				}
				const MeshUV *track = fx.mesh_uv(i);
				C3D_Tex *image = track ? mesh_image(tile, track->wrap) : nullptr;
				MeshUV::Mapping mapping = {};
				const AttackCombiner *program = track ? track->combiner() : nullptr;
				if (image || program || mesh.count) {
					draw_particle_batch(begin, mode, indexed);
					begin = cursor3d;
					if (image) {
						mapping = track->sample(sample);
					}
					if (program) {
						attack_combiner(program);
					}
					if (mesh.count) {
						attack_material(mode);
						C3D_TexBind(0, image ? image : &move_texture);
					}
				}
				int instances = bound(cue.group & 255, 1, 6);
				for (int instance = 0; instance < instances && cursor3d + size <= vertexLimit; instance++) {
					float angle = instance * TAU / instances, radius = instances > 1 ? .5f * unit(age / float(max2(1, cue.group >> 8))) : 0;
					Point center = pt(p.x + radius * cosf(angle), p.y, p.z + radius * sinf(angle));
					AttackModelFrame transform(center, rx, ry, sample.rotation(key.yaw, next.yaw) + heading + angle, roll);
					const uint16_t *faces = fx.faces() + cue.first;
					auto emit_corner = [&](unsigned j) {
						const MoveVertex &q = fx.points()[faces[j]];
						AttackPose::Position posed = { float(q.x), float(q.y), float(q.z) };
						if (skeleton) {
							posed = pose.apply(*skeleton, j, q);
						}
						Point pos = transform.apply(posed.x, posed.y, posed.z);
						if (image) {
							vertex(move_offset(pos, 0, 0, .12f), mapping.x(q), mapping.y(q), color);
						} else {
							vertex(move_offset(pos, 0, 0, .12f), u + w * q.u / 255, v + w * q.v / 255, color);
						}
					};
					const int start = cursor3d;
					if (mesh.count) {
						for (unsigned j = 0; j < mesh.count; ++j) {
							emit_corner(attack_meshes->sources[mesh.offset + j]);
						}
						draw_indexed_attack(start, cue.count, attack_meshes->elements + mesh.first);
					} else {
						AttackCorners corners(faces, skeleton);
						for (unsigned j = 0; j < cue.count; ++j) {
							unsigned prev = corners.source(j);
							if (prev == j) {
								emit_corner(j);
							} else {
								stream[cursor3d++] = stream[start + prev];
							}
						}
					}
				}
				if (image || program || mesh.count) {
					if (mesh.count) {
						C3D_SetBufInfo(&default_stream);
					} else {
						draw_particle_batch(begin, mode, indexed, image ? image : &move_texture);
					}
					if (program) {
						attack_combiner(nullptr);
					}
					begin = cursor3d;
				}
				continue;
			}
			int amount = bound(cue.group & 255, 1, 9), life = max2(1, cue.group >> 8);
			if (cue.role == 3) {
				amount = 1; // The history loop already placed these particles.
			}
			static const int order[] = { 0, 1, 2, 0, 2, 3 };
			for (int j = 0; j < amount && cursor3d + 6 <= vertexLimit; ++j) {
				float t = age / life + j / float(amount);
				t -= floorf(t);
				float spin = TAU * (j / float(amount) + .097f * (i % 11) + .12f * t);
				float drift = j ? (.38f + 1.55f * t) : 0;
				float scale = j ? .42f : 1.f;
				if (cue.role == 3) {
					scale = .60f - trail * .047f;
				}
				float a = roll + (amount > 1 ? spin : 0), ca = cosf(a), sa = sinf(a);
				float x = cosf(spin) * drift * rx, y = sinf(spin) * drift * ry;
				Point corners[4];
				for (int n = 0; n < 4; ++n) {
					float ox = (n == 1 || n == 2 ? rx : -rx) * scale, oy = (n < 2 ? -ry : ry) * scale;
					corners[n] = move_offset(p, x + ox * ca - oy * sa, y + ox * sa + oy * ca, (mode & 8 ? .025f : .32f) + (j + trail) * .006f);
				}
				for (int n : order) {
					vertex(corners[n], u + (n == 1 || n == 2 ? w : 0), v + (n < 2 ? 0 : w), color);
				}
			}
		}
	}
	draw_particle_batch(begin, mode, indexed);
}

static void draw_move(const MovePresentation *fx, float u, AttackAnchor source, AttackAnchor target, bool first) {
	static unsigned uploaded_generation;
	if (fx != uploaded_move || (fx->ruby() && uploaded_generation != attack_generation)) {
		unsigned side = fx->ruby() ? 256 : 128;
		// The old page may have been evicted or partly overwritten.
		if (uploaded_move && move_texture.width != side) {
			release_move_texture();
		}
		if (!uploaded_move && !textureInit(&move_texture, side, side, 1, GPU_RGBA4)) {
			return;
		}
		uploaded_generation = attack_generation;
		prepare_move_atlas(static_cast<uint16_t *>(move_texture.data), fx);
		C3D_TexFlush(&move_texture);
		prepare_mesh_images(*fx);
		// Keep the same reserve as indexed battlers. If memory is tight,
		// emit the original six triangle vertices instead.
		if (fx->ruby() && fx->particles() && !particle_quads && linearSpaceFree() >= (2u << 20) + sizeof(ParticleQuads)) {
			particle_quads = static_cast<ParticleQuads *>(linearAlloc(sizeof(ParticleQuads)));
			if (particle_quads) {
				particle_quads->init();
				GSPGPU_FlushDataCache(particle_quads, sizeof(ParticleQuads));
			}
		}
		if (fx->ruby() && fx->indices) {
			if (!attack_meshes && linearSpaceFree() >= (2u << 20) + sizeof(AttackMeshIndex)) {
				attack_meshes = static_cast<AttackMeshIndex *>(linearAlloc(sizeof(AttackMeshIndex)));
			}
			if (attack_meshes) {
				attack_meshes->prepare(*fx);
				if (attack_meshes->used) {
					GSPGPU_FlushDataCache(attack_meshes->elements, attack_meshes->used * sizeof(uint16_t));
				}
			}
		}
		if (fx->particles()) {
			// The page decoder can replace data at the same address.
			for (unsigned i = 0; i < fx->count; ++i) {
				particle_windows[i] = {};
			}
		}
		uploaded_move = fx;
	}
	float frame = u * fx->frames;
	int begin = cursor3d;
	transform(0, 0, 0, 0, 1);
	if (fx->ruby()) {
		draw_attack(*fx, attack_clock.sample(fx->frames), source, target, first);
	} else {
		Point from = source.center, to = target.center;
		for (unsigned k = 0; k < fx->count; k++) {
			const MoveCue &c = fx->cues()[k];
			if (frame < c.start || frame >= c.end || (!first && (c.role == 0 || c.role == 3)) || !visible_move_cue(fx, k, shiny_move_user)) {
				continue;
			}
			float t = (frame - c.start) / (c.end - c.start), s = sinf(.5f * TAU * t);
			float f = c.role == 0 ? 0.f : c.role == 2 ? unit(t * 1.4f)
					: c.role == 3					  ? .5f
													  : 1.f;
			Point p = pt(from.x + f * (to.x - from.x), from.y + f * (to.y - from.y) + (c.role == 2 ? .18f * s : 0), from.z + f * (to.z - from.z));
			float x = ((c.tile % 4) * 32 + .5f) / 128, y = ((c.tile / 4) * 32 + .5f) / 128, w = 31.f / 128;
			// Cap screen coverage on the close camera and reduce repeated soft layers.
			float depth = fmaxf(.1f, view_depth(p.x, p.y, p.z) - .38f);
			float cap = depth * (c.count ? .38f : c.role == 3 ? .45f
															  : .26f) /
					fmaxf(.2f, cameraLens);
			float r = fminf(cap, c.scale * (c.count ? .0059f : .0053f)) * (.68f + .32f * s);
			uint32_t color = (ink(c.rgb) & 0xffffff) | (uint32_t((c.count ? 248 : c.role == 3 ? 46
																							  : 155) *
																unit(s * 3))
															   << 24);
			if (c.count) {
				if (cursor3d + c.count > vertexLimit) {
					continue;
				}
				float angle = c.role == 2 ? 0 : TAU * (.18f * t + .12f * (c.group % 5));
				float ca = cosf(angle), sa = sinf(angle);
				for (int j = 0; j < c.count; j++) {
					const MoveVertex &q = fx->points()[fx->faces()[c.first + j]];
					Point v = move_offset(p, (q.x * ca + q.z * sa) * r / 116, q.y * r / 116, .24f + (q.z * ca - q.x * sa) * r / 116);
					vertex(v, x + w * q.u / 255, y + w * q.v / 255, color);
				}
			} else {
				int amount = c.role == 3 ? 1 : bound(c.group >> 8, 1, 4);
				static const int order[] = { 0, 1, 2, 0, 2, 3 };
				for (int j = 0; j < amount && cursor3d + 6 <= vertexLimit; j++) {
					float a = TAU * (j / (float)amount + .127f * (c.group % 13) + .27f * t), radius = j ? r * (.15f + t) : 0.f;
					float dx = cosf(a) * radius, dy = sinf(a) * radius, sz = r * (j ? .48f : 1.f) * (.45f + .55f * s);
					Point corners[4];
					for (int n = 0; n < 4; n++) {
						corners[n] = move_offset(p, dx + (n == 1 || n == 2 ? sz : -sz), dy + (n < 2 ? -sz : sz), .32f + j * .012f);
					}
					for (int n : order) {
						vertex(corners[n], x + (n == 1 || n == 2 ? w : 0), y + (n < 2 ? 0 : w), color);
					}
				}
			}
		}
	}
	if (cursor3d > begin) {
		C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
		if (!fx->ruby()) {
			C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);
			sendBatch(begin, &move_texture);
		}
		C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
	}
}
#endif // MOVE_DRAWING_H
