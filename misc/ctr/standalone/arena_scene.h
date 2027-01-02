/**************************************************************************/
/*  arena_scene.h                                                         */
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

#ifndef ARENA_SCENE_H
#define ARENA_SCENE_H
#include "battle_camera.h"
#include "move_drawing.h"

// Read the already skinned range. Project the contact onto the near
// surface along the viewing ray: the sprite remains centered on the
// moving body even when a long model lies along the camera axis.
static AttackAnchor attack_contact(int id, BattlePose pose, float size, float x, float y, float z, float angle, bool surface, bool muzzle_needed) {
	Point contact = contact_point(id, size, x, y, z, angle);
	int art_id = species[id].art;
	const Mesh &mesh = meshes[art_id];
	if (!active_presentation->ruby() || !mesh.n || size <= 0) {
		return { contact, contact, contact };
	}
	int start = mesh.start;
	const SkinRange *skin = NULL;
	const TrainerMotion &rig = motions[art_id];
	if (pose.slot) {
		for (int i = 0; i < skin_count; ++i) {
			const SkinRange &range = frame_skins[i];
			if (range.clip == rig.slot + pose.slot && range.sample == pose.sample) {
				start = range.start;
				skin = &range;
				break;
			}
		}
	}
	float c = size * cosf(angle), s = size * sinf(angle);
	auto world_point = [=](Point p) {
		return pt(x + c * p.x + s * p.z, y + size * p.y, z + c * p.z - s * p.x);
	};
	// Centers on rigged models can use the already posed socket.
	// Projecting a center to the surface also needs the nearest depth.
	bool project = surface || muzzle_needed;
	if (!project && (!pose.slot || (skin && rig.contact))) {
		if (skin && rig.contact) {
			contact = world_point(skin->contact);
		}
		return { contact, contact, contact };
	}
	bool attached = skin && rig.mouth;
	Point sum = {};
	// Legacy models use a fixed front region of the bind pose. Selecting
	// by animated Z would jump between fins, limbs and head mid-turn.
	float front = -1e6f;
	float nearest = camDist + 100;
	int stride = (mesh.n + 255) / 256, count = 0;
	for (int j = 0; j < mesh.n; j += stride) {
		if (muzzle_needed && !attached) {
			const Point &rest = stream[mesh.start + j].p;
			front = fmaxf(front, rest.z - fabsf(rest.x) * .5f);
		}
		const Point &p = stream[start + mesh.corner(j)].p;
		sum.x += p.x;
		sum.y += p.y;
		sum.z += p.z;
		if (project) {
			nearest = fminf(nearest, view_depth(x + c * p.x + s * p.z, y + size * p.y, z + c * p.z - s * p.x));
		}
		++count;
	}
	if (skin && rig.contact) {
		contact = world_point(skin->contact);
	} else if (pose.slot) {
		contact = pt(x + (sum.x * c + sum.z * s) / count, y + sum.y * size / count, z + (sum.z * c - sum.x * s) / count);
	}
	if (!project) {
		return { contact, contact, contact };
	}
	Point muzzle = contact;
	if (attached) {
		muzzle = world_point(skin->mouth);
	} else if (muzzle_needed) {
		Point tip = {};
		int tips = 0;
		for (int j = 0; j < mesh.n; j += stride) {
			const Point &rest = stream[mesh.start + j].p;
			if (rest.z - fabsf(rest.x) * .5f >= front - .08f) {
				const Point &p = stream[start + mesh.corner(j)].p;
				tip.x += p.x;
				tip.y += p.y;
				tip.z += p.z;
				++tips;
			}
		}
		if (tips) {
			muzzle = pt(x + (tip.x * c + tip.z * s) / tips, y + tip.y * size / tips, z + (tip.z * c - tip.x * s) / tips);
		}
	}
	Point eye = move_offset(pt(camX, camY, camZ), 0, 0, camDist);
	auto visible_surface = [eye, nearest](Point point) {
		float depth = fmaxf(.25f, view_depth(point.x, point.y, point.z));
		return between(point, eye, unit(1 - fmaxf(.3f, nearest) / depth));
	};
	return { contact, visible_surface(contact), visible_surface(muzzle) };
}

// Stagger wild groups so all five targets stay visible behind the player.
static void arena_scene(int start, float t, bool field, uint32_t ground) {
	float angle[LANES], x[LANES], y[LANES] = { 0 }, z[LANES], scale[LANES] = { 0 }, u = progress();
	BattlePose poses[LANES] = { 0 };
	float hit = 0;
	if (phase == AFTER_MOVE && move_hits) {
		float steps = unit(u * 1.25f) * move_hits;
		hit = steps - floorf(steps);
		if (active_presentation) {
			hit = attack_phase(u);
		}
	}
	float formation = formation_scale();
	for (int k = 0; k < LANES; k++) {
		Unit *a = unit_at(k);
		bool foe = team_of(k);
		int n = foe ? fight.foes : fight.players;
		Point origin = battle_lane(k);
		x[k] = origin.x;
		z[k] = origin.z;
		angle[k] = lane_angle(k, x[k]);
		if (!lane_on_stage(k) || (!foe && phase == ARRIVE_FOE) || (foe && caught_rewards())) {
			continue;
		}
		float r = n == 5 ? .65f : n == 3 ? .78f
				: n == 2				 ? 1.07f
										 : 1.27f;
		if (!ruby_terrain && !field) {
			disc(x[k], .006f, z[k], r, r * .86f, ink(0xc5e580));
			disc(x[k], .009f, z[k], r * .93f, r * .79f, ink(ground));
		}
		float amount = 1.f;
		poses[k] = lane_motion(k, u);
		if (!poses[k].slot) {
			angle[k] += .08f * sinf(t * .7f + k);
		}
		if (entering_lane(k)) {
			amount = unit(3 * u);
		}
		if (phase == FAINT && fight.actor == k) {
			amount = faint_scale(poses[k], u, 1.64f);
		}
		if (a->vanished) {
			amount = 0;
		}
		if (phase == TRANSFORM_BEAT && fight.actor == k) {
			float glow = sinf(TAU * .5f * u);
			amount = .65f + .35f * u + .32f * glow;
			disc(x[k], .022f, z[k], r * glow, r * glow, ink(0xa8fff8));
			sparks(x[k], .94f, z[k] + .3f, u, 0xf1a7ff);
			sparks(x[k], .55f, z[k] - .1f, unit(u * 1.45f), 0xfcffce);
		}
		if (a->p.training.shiny && (phase == ARRIVE_PLAYER || phase == ARRIVE_FOE)) {
			sparks(x[k], .9f, z[k], u, 0xffdb61);
		}
		scale[k] = amount * body_scale(a->p.id) * formation;
		y[k] = .04f + (poses[k].slot ? 0 : .054f * fabsf(sinf(t + k)));
		displace_battler(k, hit, poses[k], x[k], y[k], z[k]);
		shadow(x[k], .015f, z[k], .45f * scale[k]);
	}
	if (fight.actor >= 0 && hit && !active_presentation) {
		for (int j = 0; j < LANES; j++) {
			if (fight.hit & (1 << j)) {
				int i = fight.actor, id = unit_at(j)->p.id;
				Point from = contact_point(unit_at(i)->p.id, scale[i], x[i], y[i], z[i], angle[i]);
				Point to = contact_point(id, scale[j], x[j], y[j], z[j], angle[j]);
				impact(hit, from, to, model_height(id, scale[j]));
			}
		}
	}
	sendBatch(start, &paper);
	for (int k = 0; k < LANES; k++) {
		if (scale[k] > .01f) {
			companion(unit_at(k)->p.id, unit_at(k)->p.training.shiny, poses[k], x[k], y[k], z[k], angle[k], scale[k]);
		}
	}
	draw_impacts();
	if (phase == AFTER_MOVE && active_presentation && fight.actor >= 0 && fight.actor < LANES && (fight.hit || active_presentation->ruby())) {
		int i = fight.actor;
		const auto need = active_presentation->ruby() ? attack_cues.prepare(*active_presentation, attack_clock.sample(active_presentation->frames), attack_generation) : AttackCueList::Contacts{ true, false, false };
		AttackAnchor source = attack_contact(unit_at(i)->p.id, poses[i], scale[i], x[i], y[i], z[i], angle[i], need.surface, need.muzzle);
		// Field effects may succeed without hitting a particular lane.
		unsigned recipients = fight.hit ? fight.hit : 1u << i;
		bool first = true;
		for (int j = 0; j < LANES; j++) {
			if (!(recipients & (1 << j))) {
				continue;
			}
			AttackAnchor target = attack_contact(unit_at(j)->p.id, poses[j], scale[j], x[j], y[j], z[j], angle[j], need.surface, false);
			draw_move(active_presentation, u, source, target, first);
			if (!need.repeat) {
				break;
			}
			first = false;
		}
	}
}

#endif // ARENA_SCENE_H
