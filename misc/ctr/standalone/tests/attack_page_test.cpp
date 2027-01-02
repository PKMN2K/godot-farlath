/**************************************************************************/
/*  attack_page_test.cpp                                                  */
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

#include "../battle_frame.h"
#include "../move_presentation.h"

#include <cassert>
#include <cstring>
#include <initializer_list>

static void test_particle_diagonals() {
	// Project all four corners independently as a reference. Test an
	// off-axis camera and a non-square sprite with both depth modes.
	const float right = .96f, sn = -.28f, elevation = .6f, cs = .8f;
	const ParticleFrame plane = ParticleFrame::rotation({ .37f, -1.29f, .08f });
	const ParticleFrame instance = ParticleFrame::rotation({ -.57f, 1.61f, .73f });
	const ParticleVector center = { 1.137f, .095f, -.43f };
	auto check = [](ParticleVector a, ParticleVector b) {
		assert(a.x == b.x && a.y == b.y && a.z == b.z);
	};
	for (float roll : { 0.f, .6f, -1.5707963f, 3.14f }) {
		const float ca = cosf(roll), sa = sinf(roll);
		for (float rx : { .0001f, .43f, 4.71f }) {
			const float ry = .253f;
			const ParticleDiagonals quad(rx, ry, ca, sa);
			ParticleVector flat[4], tilted[4];
			quad.tilted(tilted, center, plane, instance, sn, right);
			for (float bias : { 0.f, .025f }) {
				quad.billboard(flat, center, right, sn, elevation, cs, bias);
				for (int n = 0; n < 4; ++n) {
					float x = n == 1 || n == 2 ? rx : -rx, y = n < 2 ? -ry : ry;
					float dx = x * ca - y * sa, dy = x * sa + y * ca;
					check(flat[n], { center.x + right * dx - sn * elevation * dy + sn * cs * bias, center.y + cs * dy + elevation * bias, center.z - sn * dx - right * elevation * dy + right * cs * bias });
					ParticleVector d = instance.apply(plane.apply({ dx, dy, 0 }));
					check(tilted[n], { center.x + right * d.x + sn * d.z, center.y + d.y, center.z - sn * d.x + right * d.z });
				}
			}
		}
	}
}

static void test_particle_windows() {
	auto check = [](auto &particles) {
		ParticleWindow window;
		window.seek(particles, 0, 1);
		assert(!window.first && !window.end);
		// A launch before the cue, a burst and a gap before the final
		// launch. A second recipient samples the same fractional tick.
		const int starts[] = { -2, 0, 0, 3, 12 };
		const int lives[] = { 3, 4, 4, 6, 1 };
		for (unsigned j = 0; j < 5; ++j) {
			particles[j].born = starts[j];
			particles[j].life = lives[j];
		}
		for (int pass = 0; pass < 2; ++pass) {
			window = {};
			if (pass) {
				// Reuse the page address and let one of the burst particles
				// expire before its older neighbor. Keep the original IDs.
				particles[2].life = 2;
			}
			for (int tick : { 0, 0, 1, 2, 3, 4, 8, 9, 12, 13, 359, 2, 8, 1, 0, 12 }) {
				for (float fraction : { 0.f, .5f, .999f }) {
					float time = tick + fraction;
					window.seek(particles, 5, int(time));
					assert(window.first <= window.end && window.end <= 5);
					assert(window.ordered == (pass == 0));
					for (unsigned j = 0; j < 5; ++j) {
						bool included = j >= window.first && j < window.end;
						assert((included && (window.ordered || particles[j].live(time))) == particles[j].live(time));
					}
				}
			}
		}
	};
	ParticleBirth births[5] = {};
	ParticleLaunch launches[5] = {};
	check(births);
	check(launches);
}

static void test_particle_quads() {
	ParticleQuads table;
	table.init();
	const int limit = ParticleQuads::COUNT;
	const int corners[] = { 0, 1, 2, 0, 2, 3 };
	for (int count : { 0, 1, limit - 1, limit, limit + 1, 2 * limit, 3 * limit + 5 }) {
		// A previous mesh can put the base beyond 16-bit absolute indices.
		const int base = 70001;
		int first = base, end = base + 4 * count, expanded = 0;
		while (first < end) {
			int batch = ParticleQuads::batch(end - first);
			assert(batch > 0 && batch <= limit && first + 4 * batch <= end);
			for (int i = 0; i < 6 * batch; ++i) {
				int vertex = first + table.indices[i];
				assert(vertex == base + 4 * (expanded / 6) + corners[expanded % 6]);
				++expanded;
			}
			first += 4 * batch;
		}
		assert(expanded == count * 6);
	}
	assert(ParticleQuads::batch(0) == 0);
}

static void test_particle_paths() {
	float c = 1, s = 0;
	const ParticleVector toward_eye = { 0, 0, 1 };
	assert(!toward_eye.alignment({}, 4, true, c, s));
	assert(!ParticleVector{}.alignment({ 3, 4, 0 }, 4, false, c, s));
	assert(c == 1 && s == 0);
	assert(toward_eye.alignment({ 3, 4, 0 }, 4, false, c, s));
	assert(fabsf(c - .6f) < 1e-6f && fabsf(s - .8f) < 1e-6f);
	assert(toward_eye.alignment({ 3, 4, 0 }, 4, true, c, s));
	assert(fabsf(c - .8f) < 1e-6f && fabsf(s + .6f) < 1e-6f);

	const ParticleLaunch b = { 0, 255, 128, 0, 0, { 1, 0, 2 }, { 0, 1, 0 } };
	ParticleOrbitSteps orbit;
	for (float drag : { 0.f, .75f, 1.f }) {
		ParticleSteps steps;
		const ParticleMotion motion = { drag, { .25f, 0, .5f } };
		const ParticleOrbit axis = { 0, 0, 1, 1.57079632679f };
		orbit.reset(axis.rate);
		ParticleVector p = { 1, 0, 2 }, v = { 0, 1, 0 };
		// A 90 degree orbit gives a direct reference without trigonometry.
		for (int tick = 0; tick < 255; ++tick) {
			ParticleVector next = { -p.y + v.x, p.x + v.y, p.z + v.z };
			ParticleVector speed = ParticleVector::velocity(b, motion, steps.at(tick, drag));
			assert(fabsf(speed.x - v.x) < .0001f && fabsf(speed.y - v.y) < .0001f && fabsf(speed.z - v.z) < .0001f);
			for (float part : { 0.f, .5f }) {
				const float age = tick + part;
				auto sample = orbit.position(age, axis, b, motion, steps.at(age, drag));
				assert(fabsf(sample.x - (p.x + part * (next.x - p.x))) < .002f);
				assert(fabsf(sample.y - (p.y + part * (next.y - p.y))) < .002f);
				assert(fabsf(sample.z - (p.z + part * (next.z - p.z))) < .002f);
			}
			p = next;
			v = { v.x * drag + .25f, v.y * drag, v.z * drag + .5f };
		}
		auto first = orbit.position(.5f, axis, b, motion, steps.at(.5f, drag));
		assert(fabsf(first.x - .5f) < 1e-6f && first.y == 1 && first.z == 2);
	}
}

static void test_attack_sockets() {
	AttackSocket pair = { 36863, 0, 0, 0, 0 };
	assert(pair.valid(36864, 256));
	assert(!pair.valid(36863, 256));
	pair.first = pair.second;
	assert(!pair.valid(36864, 256));
	pair.second = 36864;
	assert(!pair.valid(36864, 256));
	pair.second = 2;
	pair.z = 1;
	assert(!pair.valid(36864, 256));
	AttackSocket joint = { 255, AttackSocket::JOINT, -1, .5f, 1 };
	assert(joint.valid(3, 256));
	assert(!joint.valid(3, 255));
	joint.x = 100001;
	assert(!joint.valid(3, 256));
	joint.x = __builtin_nanf("");
	assert(!joint.valid(3, 256));
}

static void test_trails() {
	MoveCue cue = {};
	cue.role = 3;
	cue.scale = 2;
	cue.start = 20;
	cue.end = 31;
	cue.group = (12 << 8) | 1;
	AttackSample at;
	auto trail = AttackTrail::for_cue(cue);
	assert(trail.count == 7 && trail.spacing > 1.5f && trail.spacing < 1.6f);
	assert(!trail.sample({ 19, .75f }, cue, 0, at));
	assert(trail.sample({ 20, 0 }, cue, 0, at) && at.frame == 0 && at.fraction == 0);
	assert(!trail.sample({ 20, .75f }, cue, 1, at));
	assert(trail.sample({ 30, .5f }, cue, 6, at) && at.frame == 1);
	assert(!trail.sample({ 30, .5f }, cue, 7, at));
	assert(!trail.sample({ 31, 0 }, cue, 0, at));
	// A short lifetime limits the count even when the cue runs for longer.
	cue.group = (2 << 8) | 2;
	trail = AttackTrail::for_cue(cue);
	assert(trail.count == 4 && trail.spacing == .5f);
	for (int fps : { 30, 40, 60 }) {
		for (int tick = 0; tick < fps; ++tick) {
			auto now = AttackSample::at(20.f + tick * 30.f / fps, 70);
			for (unsigned n = 0; n < trail.count; ++n) {
				bool emitted = trail.sample(now, cue, n, at);
				assert(emitted == (now.frame < cue.end && tick * 60 >= int(n) * fps));
				if (emitted) {
					assert(at.frame < 11 && (at.frame != 10 || at.fraction == 0));
				}
			}
		}
	}
	cue.end = cue.start + 1;
	cue.group = 0xff01;
	assert(AttackTrail::for_cue(cue).count == 1);
	cue.end = 90;
	cue.group = 0;
	assert(AttackTrail::for_cue(cue).count == 1);
	cue.group = 0xffff;
	assert(AttackTrail::for_cue(cue).count == 7);
	cue.scale = 256;
	assert(AttackTrail::for_cue(cue).count == 1);
	cue.scale = 2;
	cue.count = 3;
	assert(AttackTrail::for_cue(cue).count == 1);
	cue.count = 0;
	cue.role = 1;
	assert(AttackTrail::for_cue(cue).count == 1);
}

static void test_particle_rolls() {
	static ParticleRollCache rolls;
	float c, s;
	rolls.sample(0, 0, c, s);
	assert(c == 1 && s == 0);
	// Reuse, a changed cue angle, a different page occupying the same
	// slot and a backwards seek must all reproduce the exact axes.
	for (float angle : { 1.25f, 1.25f, -3.75f, 0.f, .5f, 1.25f }) {
		rolls.sample(17, angle, c, s);
		assert(c == cosf(angle) && s == sinf(angle));
	}
	rolls.sample(17 + ParticleRollCache::SLOTS, 6.f, c, s);
	assert(c == cosf(6.f) && s == sinf(6.f));
	rolls.sample(17, 1.25f, c, s);
	assert(c == cosf(1.25f) && s == sinf(1.25f));
}

static void test_particle_motion() {
	// Independent per-tick reference. No dropped render frame or other
	// particle in the run should change the result, even at zero drag.
	for (float drag : { 0.f, .1f, .75f, .98f, .99999f, 1.f }) {
		ParticleMotion motion = { drag, { .01f, -.02f, .003f } };
		ParticleLaunch launch = { -3, 255, 128, 0, 0, { .4f, -.5f, 1.f }, { -.31f, .1f, .07f } };
		ParticleSteps steps;
		double positions[256][3], velocity[3];
		for (int i = 0; i < 3; ++i) {
			positions[0][i] = launch.origin[i];
			velocity[i] = launch.velocity[i];
		}
		for (int tick = 0; tick < 255; ++tick) {
			for (int i = 0; i < 3; ++i) {
				positions[tick + 1][i] = positions[tick][i] + velocity[i];
				velocity[i] = velocity[i] * drag + motion.force[i];
			}
		}
		for (int rate : { 30, 40, 60 }) {
			for (int frame = 255 * rate / 30 - 1; frame >= 0; --frame) {
				float age = frame * 30.f / rate;
				const auto w = steps.at(age, drag);
				int tick = int(age);
				for (int i = 0; i < 3; ++i) {
					double x = positions[tick][i] + (age - tick) * (positions[tick + 1][i] - positions[tick][i]);
					double error = launch.position(i, w, motion) - x;
					assert(error > -.002 && error < .002);
				}
			}
		}
	}
	alignas(4) static uint8_t data[134000];
	auto &fx = *reinterpret_cast<MovePresentation *>(data);
	fx.magic = 0x3158464d;
	fx.reserved = MovePresentation::MOTION;
	fx.frames = 30;
	fx.impact = 5;
	fx.count = 1;
	*const_cast<MoveCue *>(fx.cues()) = { 2, 24, 0, 1, 0, 0, 0, 0, 0x4d090064 };
	*const_cast<AttackTrack *>(fx.track()) = { 152, 8, 22, 33 };
	auto &run = *const_cast<ParticleRun *>(fx.runs());
	run.enabled = ParticleRun::ATTACHED;
	run.count = 2;
	auto &m = *const_cast<ParticleMotion *>(fx.motions());
	m = { .75f, { 0, -.15f, 0 } };
	auto *b = const_cast<ParticleLaunch *>(fx.launches());
	b[0] = { -2, 12, 128, 0, 0, {}, { 1, 2, 3 } };
	b[1] = { 4, 9, 100, 0, 0, {}, {} };
	const unsigned bytes = reinterpret_cast<const uint8_t *>(b + 2) - data;
	assert(fx.moving() && fx.curved() && fx.valid(bytes));
	run.enabled |= ParticleRun::DIMENSIONS;
	assert(!fx.valid(bytes)); // ORF4 cannot reinterpret the old key pairs.
	fx.reserved = MovePresentation::DIMENSIONS;
	assert(fx.moving() && fx.dimensions() && fx.valid(bytes) && run.sized() && !run.field());
	AttackCueList list;
	auto contacts = [&](unsigned frame) { return list.prepare(fx, { frame, .5f }, 1); };
	assert(!contacts(1).repeat && contacts(2).repeat && !contacts(24).repeat);
	assert(!contacts(15).repeat && !list.count); // Expired before the cue ends.
	assert(contacts(14).repeat && list.count == 1);
	assert(contacts(2).surface && !contacts(2).muzzle);
	run.enabled = ParticleRun::FIELD | ParticleRun::DIMENSIONS;
	assert(fx.valid(bytes) && run.field());
	assert(!contacts(2).repeat && !contacts(2).surface && !contacts(2).muzzle);
	for (unsigned flag : { 4u, 7u, 8u, 9u, 0xffffu }) {
		run.enabled = flag;
		assert(!fx.valid(bytes));
	}
	run.enabled = ParticleRun::ATTACHED | ParticleRun::DIMENSIONS;
	auto &curve = *const_cast<ParticleCurves *>(fx.curves());
	curve.mask = ParticleCurves::SAMPLED_SIZE;
	curve.series = { 2 * sizeof(ParticleLaunch), 3, ParticleSizeTrack::LIFE };
	auto *keys = reinterpret_cast<ParticleSize *>(data + bytes);
	keys[0] = { 0, 1 };
	keys[1] = { 1, .5f };
	keys[2] = { .5f, 0 };
	const unsigned extended = bytes + 3 * sizeof(ParticleSize);
	assert(!fx.valid(extended)); // The new directory requires ORF6.
	fx.reserved = MovePresentation::SAMPLED_SIZES;
	assert(fx.valid(extended) && !fx.valid(bytes) && !fx.valid(extended - 1) && !fx.valid(extended + 4));
	assert(curve.series.sample(b, 9, 0).x == 0 && curve.series.sample(b, 9, 1).y == 0);
	assert(curve.series.sample(b, 9, .25f).y == .75f && curve.series.sample(b, 9, .75f).x == .75f);
	assert(curve.series.sample(b, 9, .5f).x == 1 && curve.series.sample(b, 9, .5f).y == .5f);
	curve.series.clock = ParticleSizeTrack::AGE;
	assert(fx.valid(extended));
	assert(curve.series.sample(b, .5f, .1f).y == .75f);
	assert(curve.series.sample(b, 1, .1f).x == 1);
	assert(curve.series.sample(b, 1.5f, .1f).x == .75f);
	assert(curve.series.sample(b, 2, .1f).y == 0 && curve.series.sample(b, 200, .1f).x == .5f);
	curve.series.clock = 5;
	assert(fx.valid(extended));
	assert(curve.series.sample(b, 1.25f, .1f).x == .5f);
	assert(curve.series.sample(b, 2.5f, .1f).x == 1);
	assert(curve.series.sample(b, 3.75f, .1f).y == .25f);
	assert(curve.series.sample(b, 5, .1f).x == 0 && curve.series.sample(b, 5, .1f).y == 1);
	assert(curve.series.sample(b, 11.25f, .8f).x == .5f);
	for (unsigned clock : { 129u, 256u, 0xffffffffu }) {
		curve.series.clock = clock;
		assert(!fx.valid(extended));
	}
	curve.series.clock = ParticleSizeTrack::LIFE;
	curve.mask |= ParticleCurves::SIZE;
	assert(!fx.valid(extended));
	curve.mask = ParticleCurves::SAMPLED_SIZE;
	for (unsigned offset : { 0u, 4u, 65u, 0xffffffffu }) {
		curve.series.offset = offset;
		assert(!fx.valid(extended));
	}
	curve.series.offset = 2 * sizeof(ParticleLaunch);
	for (unsigned count : { 0u, 1u, 2u, 4u, 65u, 0xffffffffu }) {
		curve.series.count = count;
		assert(!fx.valid(extended));
	}
	curve.series.count = 3;
	keys[2].x = __builtin_nanf("");
	assert(!fx.valid(extended));
	keys[2].x = .5f;
	// ORF7 can overlay both channels on a cue that already has ORF6 rows.
	const unsigned start = extended - (bytes - 2 * sizeof(ParticleLaunch));
	const unsigned full = extended + 8 * sizeof(float);
	auto *values = reinterpret_cast<float *>(data + extended);
	values[0] = 0;
	values[1] = 2;
	values[2] = values[7] = 1;
	curve.mask |= ParticleCurves::PAINT;
	curve.fade = { start, 2, ParticleClock::AGE };
	curve.rgb = { start + 8, 2, ParticleClock::LIFE };
	assert(!fx.valid(full));
	fx.reserved = MovePresentation::SAMPLED_COLORS;
	assert(fx.valid(full) && !fx.valid(full - 1) && !fx.valid(full + 4));
	assert(curve.sampled_opacity(b, .25f, 0) == .5f && curve.sampled_opacity(b, 3, 0) == 1);
	assert(curve.sampled_tint(0x70ffffff, b, 4, .5f, 0) == 0x70800080);
	assert(curve.sampled_tint(0x70ffffff, b, 4, 1, 0) == 0x700000ff);
	curve.rgb.clock = ParticleClock::PALETTE;
	ParticleEnvelope burst = {};
	// A one-tick sampled track uses the actual age, even when several
	// particles share it. A launch-specific palette stays outside the burst.
	burst.update(0, 1, .25f, 0x70ffffff, run, &curve, b);
	assert(burst.alpha == 56 && burst.width == 16 && burst.height == 24);
	assert(burst.rgba == 0x70ffffff);
	unsigned seen = 0;
	for (unsigned j = 0; j < 24; ++j) {
		uint32_t tint = curve.sampled_tint(burst.rgba, b, burst.age, burst.phase, j);
		assert(tint == curve.sampled_tint(0x70ffffff, b, 9, .95f, j));
		assert(tint == 0x70ff0000 || tint == 0x700000ff);
		seen |= tint;
	}
	assert(seen == 0x70ff00ff);
	curve.rgb.clock = 128 + 7;
	assert(fx.valid(full));
	for (unsigned j = 0; j < 12; ++j) {
		assert(curve.rgb.position(.5f, .1f, j) == curve.rgb.position(7.5f, .4f, j));
	}
	curve.rgb.clock = 256;
	assert(!fx.valid(full));
	curve.rgb.clock = 4;
	assert(curve.rgb.position(4, .25f, 0) == 0 && curve.rgb.position(2, .1f, 0) == .5f);
	for (unsigned bit : { 1u, 4u, 64u }) {
		curve.mask |= bit;
		assert(!fx.valid(full));
		curve.mask &= ~bit;
	}
	curve.fade.clock = 129;
	assert(!fx.valid(full));
	curve.fade.clock = 0;
	curve.rgb.offset = start;
	assert(!fx.valid(full));
	curve.rgb.offset = start + 8;
	for (float bad : { -1.f, 3.f, __builtin_nanf("") }) {
		values[7] = bad;
		assert(!fx.valid(full));
	}
	values[7] = 1;
	// A rotation record follows both earlier tails. Angles accumulate
	// independently of presentation speed and drawing order.
	auto *turn = reinterpret_cast<ParticleRotation *>(data + full);
	auto *angles = reinterpret_cast<float *>(turn + 1);
	*turn = { 0, 2, ParticleRotation::CHOICE, 1.25f, 0 };
	angles[0] = .5f;
	angles[1] = -.75f;
	const unsigned rotated = full + sizeof(*turn) + 8;
	run.enabled |= ParticleRun::ROTATING;
	run.turn_offset = (reinterpret_cast<uint8_t *>(turn) - reinterpret_cast<uint8_t *>(b)) / 4;
	assert(!fx.valid(rotated));
	fx.reserved = MovePresentation::ROTATION;
	assert(fx.valid(rotated) && run.turn(b) == turn);
	assert(!fx.valid(rotated - 1) && !fx.valid(rotated + 4) && !fx.valid(full));
	unsigned kinds = 0;
	for (unsigned j = 0; j < 32; ++j) {
		float speed = turn->rotation(1, j) - 1.25f;
		assert(speed == .5f || speed == -.75f);
		kinds |= speed < 0 ? 1 : 2;
		assert(turn->rotation(7.5f, j) == 1.25f + speed * 7.5f);
		assert(turn->rotation(.25f, j) == 1.25f + speed * .25f);
	}
	assert(kinds == 3);
	--run.turn_offset;
	assert(!fx.valid(rotated));
	run.turn_offset += 2;
	assert(!fx.valid(rotated));
	--run.turn_offset;
	turn->cue = 1;
	assert(!fx.valid(rotated));
	turn->cue = 0;
	turn->spread = 1.25f;
	assert(!fx.valid(rotated));
	turn->spread = 0;
	turn->mode = ParticleRotation::CYCLE;
	assert(!fx.valid(rotated)); // Mismatched lifetime.
	b[0].life = b[1].life = 2;
	b[0].born = 0;
	assert(fx.valid(rotated));
	assert(turn->rotation(1.5f, 4) == 1.125f && turn->rotation(.5f, 4) == 1.5f);
	assert(turn->rotation(2, 4) == .5f && turn->rotation(0, 4) == 1.25f);
	angles[1] = __builtin_nanf("");
	assert(!fx.valid(rotated));
	angles[1] = 9;
	assert(!fx.valid(rotated));
	turn->mode = ParticleRotation::FIXED;
	assert(!fx.valid(rotated));
	turn->count = 1;
	assert(fx.valid(rotated - 4));
	turn->spread = .5f;
	float start_roll = turn->rotation(0, 1);
	assert(start_roll >= .625f && start_roll <= 1.875f);
	assert(turn->rotation(3, 1) == start_roll + 1.5f);
	// Inserting the orbit directory must preserve all three relative offsets.
	const auto at = reinterpret_cast<uint8_t *>(b);
	const unsigned tail = rotated - 4 - (at - data);
	const unsigned length = rotated - 4 + sizeof(ParticleOrbit);
	std::memmove(at + sizeof(ParticleOrbit), at, tail);
	fx.reserved = MovePresentation::PATHS;
	auto &orbit = *const_cast<ParticleOrbit *>(fx.orbits());
	orbit = {};
	assert(!fx.valid(length));
	orbit = { 0, 1, 0, -.25f };
	assert(fx.valid(length) && !fx.valid(length - 1) && !fx.valid(length + 1));
	// ORFA offsets are relative to the new launch base, including older tracks.
	auto *launch = at + sizeof(ParticleOrbit);
	std::memmove(launch + 4, launch, tail);
	fx.reserved = MovePresentation::POSES;
	auto &offset = *reinterpret_cast<uint32_t *>(launch);
	offset = tail;
	auto *pose = reinterpret_cast<ParticlePose *>(launch + 4 + tail);
	*pose = { 0, 1, ParticleRotation::FIXED, { 1.57079633f, 0 }, {}, {}, { 2, 1, 1 }, 1 };
	auto *rates = reinterpret_cast<float *>(pose + 1);
	rates[0] = 0;
	rates[1] = 1.57079633f;
	auto *scales = reinterpret_cast<ParticleVector *>(rates + 2);
	scales[0] = { -2, 3, 1 };
	const unsigned posed = length + 4 + pose->bytes();
	assert(fx.valid(posed) && fx.pose(0) == pose);
	assert(!fx.valid(posed - 1) && !fx.valid(posed + 1));
	assert(fabsf(pose->plane(0, 0).up.z - 1) < 1e-6f);
	// A 90-degree pitch with opposite yaw increments must produce
	// opposing normals, not two coincident horizontal planes.
	assert(fabsf(pose->plane(1, 0).forward.x - 1) < 1e-6f);
	assert(fabsf(pose->plane(.5f, 0).right.y - .70710678f) < 1e-6f);
	rates[1] = -rates[1];
	assert(fabsf(pose->plane(1, 0).forward.x + 1) < 1e-6f);
	assert(fabsf(pose->plane(0, 0).forward.y + 1) < 1e-6f);
	++offset;
	assert(!fx.valid(posed));
	--offset;
	run.enabled |= ParticleRun::VELOCITY;
	assert(!fx.valid(posed));
	run.enabled &= ~ParticleRun::VELOCITY;
	orbit.rate = 0;
	orbit.y = 0;
	assert(!fx.valid(posed));
	orbit = { 0, 1, 0, -.25f };
	rates[1] = __builtin_nanf("");
	assert(!fx.valid(posed));
	rates[1] = .25f;
	pose->mode = ParticleRotation::FRAME;
	assert(!fx.valid(posed));
	pose->mode = ParticleRotation::FIXED;
	pose->scales = 0x40000001u;
	assert(!pose->valid(0, pose->scales, posed));
	pose->scales = 2;
	scales[1] = { 2, 1, 3 };
	assert(!fx.valid(posed + sizeof(ParticleVector)));
	pose->scales = 22;
	assert(fx.valid(length + 4 + pose->bytes()));
	const auto frame = ParticleFrame::rotation({ 0, 0, 1.57079633f });
	const float point[] = { -1, 4, 3 };
	const auto local = pose->unscale(frame, point);
	assert(fabsf(local.x - 2) < 1e-6f && fabsf(local.y - 1) < 1e-6f);
	const auto world = pose->transform(frame, local, .5f);
	assert(fabsf(world.x + 2) < 1e-6f && fabsf(world.y) < 1e-6f && fabsf(world.z - 6) < 1e-6f);
	// Add the ORFB directory without invalidating any earlier offsets.
	auto *cycle_slot = launch + 4;
	const unsigned before_cycle = tail + pose->bytes();
	std::memmove(cycle_slot + 4, cycle_slot, before_cycle);
	fx.reserved = MovePresentation::CYCLES;
	auto &cycle_offset = *reinterpret_cast<uint32_t *>(cycle_slot);
	cycle_offset = before_cycle;
	auto *cycle = reinterpret_cast<ParticleCycle *>(cycle_slot + 4 + before_cycle);
	*cycle = { 0, 4, ParticleClock::LIFE, 4, 3, 7 };
	auto *cells = reinterpret_cast<uint8_t *>(cycle + 1);
	cells[0] = 3;
	cells[1] = 0;
	cells[2] = cells[3] = 1;
	*const_cast<ParticleVector *>(cycle->base()) = {};
	auto *angles3d = const_cast<EmitterAngle *>(cycle->angles());
	angles3d[0] = { -1, -1, { 0, -1, 0 } };
	angles3d[1] = { 0, 6, { 0, 11, 0 } };
	angles3d[2] = { 3, 5, { 0, 17, 0 } };
	const unsigned cycled = length + 8 + before_cycle - tail + cycle->bytes();
	assert(fx.valid(cycled) && fx.cycle(0) == cycle && fx.pose(0)->scales == 22);
	assert(!fx.valid(cycled - 1) && !fx.valid(cycled + 1));
	assert(cycle->orientation(6).y == 17 && cycle->orientation(4).y == 11);
	assert(cycle->orientation(.5f).y == 0 && cycle->orientation(0).y == -1);
	assert(!cycle->per_launch());
	assert(cycle->tile(0, 9, 0) == 10 && cycle->tile(3, 9, 0) == 7 && cycle->tile(6, 9, 0) == 8);
	cycle->clock = ParticleClock::AGE;
	assert(!cycle->per_launch());
	assert(cycle->tile(1.9f, 9, 0) == 7 && cycle->tile(8, 9, 0) == 8);
	cycle->clock = 6;
	assert(!cycle->per_launch());
	assert(cycle->tile(6, 9, 0) == 10 && cycle->tile(2, 9, 0) == 7);
	for (unsigned j = 0; j < 32; ++j) {
		cycle->clock = ParticleClock::AGE + 6;
		assert(cycle->per_launch());
		assert(cycle->tile(0, 9, j) == cycle->tile(6, 9, j));
		cycle->clock = ParticleClock::PALETTE;
		assert(cycle->per_launch());
		assert(cycle->tile(0, 9, j) == cycle->tile(3.5f, 9, j));
	}
	++cycle_offset;
	assert(!fx.valid(cycled));
	--cycle_offset;
	cells[1] = 4;
	assert(!fx.valid(cycled));
	cells[1] = 0;
	cycle->first = 61;
	assert(!fx.valid(cycled));
	cycle->first = 7;
	angles3d[2].start = -1;
	assert(!fx.valid(cycled));
	angles3d[2].start = 3;
	angles3d[2].goal.z = __builtin_nanf("");
	assert(!fx.valid(cycled));
	angles3d[2].goal.z = 0;
	auto *uv_slot = cycle_slot + 4;
	const unsigned before_uv = before_cycle + cycle->bytes();
	std::memmove(uv_slot + 4, uv_slot, before_uv);
	fx.reserved = MovePresentation::TEXTURE;
	auto &uv_offset = *reinterpret_cast<uint32_t *>(uv_slot);
	uv_offset = before_uv;
	auto *uv = reinterpret_cast<ParticleUV *>(uv_slot + 4 + before_uv);
	*uv = { 0, { 2, ParticleClock::AGE }, { 0, 0 }, { 2, ParticleClock::LIFE }, { 0, 0, .25f, -1, 0 } };
	float samples[] = { 1.5f, 0, -1.5f, 0, 0, 8 };
	std::memcpy(uv + 1, samples, sizeof(samples));
	const unsigned textured = cycled + 4 + uv->bytes();
	assert(fx.valid(textured) && fx.uv(0) == uv && fx.cycle(0)->count == 4);
	assert(!fx.valid(textured - 1) && !fx.valid(textured + 1));
	auto sampled_uv = uv->sample(.5f, 4, 0);
	assert(sampled_uv.x == 0 && sampled_uv.angle == 1 && sampled_uv.sx == .25f && sampled_uv.sy == -1);
	auto strip = uv->sample(0, 4, 0);
	unsigned pieces = 0;
	strip.polygons(false, false, true, [&](const ParticleUVFrame::Vertex *v, unsigned n) {
		assert(n == 4 && v[0].u == 0 && v[1].u == .25f && v[0].v == 1 && v[2].v == 0);
		++pieces;
	});
	assert(pieces == 1);
	uv->offset.clock = ParticleClock::PALETTE;
	for (unsigned i = 0; i < 16; ++i) {
		assert(uv->sample(0, 4, i).x == uv->sample(3.5f, 4, i).x);
	}
	uv->scale.clock = 1;
	assert(!fx.valid(textured));
	uv->scale.clock = 0;
	++uv_offset;
	assert(!fx.valid(textured));
	--uv_offset;
	uv->initial[0] = __builtin_nanf("");
	assert(!fx.valid(textured));
	uv->initial[0] = 0;
	const_cast<float *>(uv->rows())[5] = 17;
	assert(!fx.valid(textured));
	std::memmove(uv_slot, uv_slot + 4, before_uv);
	std::memmove(cycle_slot, cycle_slot + 4, before_cycle);
	fx.reserved = MovePresentation::POSES;
	scales[21].z = __builtin_nanf("");
	assert(!fx.valid(length + 4 + pose->bytes()));
	std::memmove(launch, launch + 4, tail);
	fx.reserved = MovePresentation::PATHS;
	run.enabled |= ParticleRun::VELOCITY;
	assert(fx.valid(length) && run.facing() == ParticleRun::VELOCITY);
	run.enabled |= ParticleRun::DISPLACEMENT;
	assert(!fx.valid(length));
	run.enabled &= ~ParticleRun::VELOCITY;
	assert(fx.valid(length));
	orbit.y = .8f;
	assert(!fx.valid(length));
	orbit = { 1, 0, 0, __builtin_nanf("") };
	assert(!fx.valid(length));
	orbit = {};
	assert(fx.valid(length));
	run.enabled &= ~ParticleRun::DISPLACEMENT;
	fx.reserved = MovePresentation::ROTATION;
	std::memmove(at, at + sizeof(ParticleOrbit), tail);
	assert(fx.valid(rotated - 4));
	run.enabled &= ~ParticleRun::ROTATING;
	assert(!fx.valid(full));
	run.spin = 0;
	b[0].born = -2;
	b[0].life = 12;
	b[1].life = 9;
	fx.reserved = MovePresentation::SAMPLED_COLORS;
	curve.mask = ParticleCurves::SAMPLED_SIZE;
	curve.opacity = {};
	curve.color = {};
	assert(!fx.valid(extended)); // An ORF7 page needs at least one color or fade track.
	fx.reserved = MovePresentation::SAMPLED_SIZES;
	assert(fx.valid(extended));
	run.enabled = ParticleRun::ATTACHED;
	assert(!fx.valid(extended));
	curve = {};
	assert(!fx.valid(bytes));
	fx.reserved = MovePresentation::DIMENSIONS;
	assert(fx.valid(bytes)); // Unsupported size sources keep the original keys.
	fx.reserved = MovePresentation::MOTION;
	AttackSample halfway{ 0, .5f };
	assert(ParticleRun::radius(halfway, 512, 1536, 128, 32) == .5f);
	assert(ParticleRun::radius(halfway, 512, 1536, 64, 16) == .125f);
	assert(ParticleRun::radius(halfway, uint16_t(-512), 512, 128, 32) == 0.f);
	assert(ParticleRun::radius(halfway, uint16_t(-1024), uint16_t(-512), 128, 32) == -.375f);
	assert(ParticleRun::near_opacity(.25f, .25f) == 0);
	assert(ParticleRun::near_opacity(.375f, .25f) == .5f);
	assert(ParticleRun::near_opacity(.5f, .25f) == 1);
	for (int n = 1; n <= 100; ++n) {
		assert(ParticleRun::near_opacity(n * .01f, .23f) >= ParticleRun::near_opacity((n - 1) * .01f, .23f));
	}
	for (unsigned n = 0; n < bytes; ++n) {
		assert(!fx.valid(n));
	}
	assert(!fx.valid(bytes + 1) && !fx.valid(bytes + sizeof(ParticleLaunch)));
	m.drag = 1.01f;
	assert(!fx.valid(bytes));
	m.drag = 0;
	m.force[1] = __builtin_nanf("");
	assert(!fx.valid(bytes));
	m.force[1] = 0;
	b[1].velocity[2] = __builtin_inff();
	assert(!fx.valid(bytes));
	b[1].velocity[2] = 0;
	b[1].reserved = 1;
	assert(!fx.valid(bytes));
	b[1].reserved = 0;
	b[1].born = -3;
	assert(!fx.valid(bytes));
	b[1].born = 3;
	assert(fx.valid(bytes));
}

static void test_native_curves() {
	constexpr unsigned size = sizeof(MovePresentation) + 131072 + sizeof(MoveCue) + sizeof(AttackTrack) +
			30 * sizeof(AttackView) + 22 * sizeof(AttackKey) + sizeof(ParticleRun) + sizeof(ParticleCurves) + sizeof(ParticleBirth);
	alignas(4) static uint8_t data[size];
	auto &fx = *reinterpret_cast<MovePresentation *>(data);
	fx.magic = 0x3158464d;
	fx.reserved = MovePresentation::CURVES;
	fx.frames = 30;
	fx.impact = 5;
	fx.count = 1;
	auto &cue = *const_cast<MoveCue *>(fx.cues());
	cue = { 2, 24, 0, 1, 0, 0, 0, 0, 0x4d090064 };
	*const_cast<AttackTrack *>(fx.track()) = { 152, 8, 22, 33 };
	auto &run = *const_cast<ParticleRun *>(fx.runs());
	run.enabled = ParticleRun::FIELD;
	run.count = 1;
	auto &tracks = *const_cast<ParticleCurves *>(fx.curves());
	tracks.mask = 7;
	tracks.opacity = { .015625f, .03125f, { { 0, 1, 64, 0, 0 } } };
	tracks.size = { .5f, .5f, { { 0, 10, 20, -20, 20 }, { -2, 0, 4, 2, -1 } } };
	tracks.color = { .25f, .75f, { { 0, 1, 4, -4, 4 }, { 1, .5f, -2, 2, -1 }, { 0, 0, 0, 0, 0 } } };
	auto *b = const_cast<ParticleBirth *>(fx.births());
	assert(reinterpret_cast<const uint8_t *>(b) == data + size - sizeof(ParticleBirth));
	*b = { 2, 16, 128, {}, 0 };
	const unsigned bytes = reinterpret_cast<const uint8_t *>(b + 1) - data;
	assert(fx.valid(bytes) && fx.curved() && fx.ruby() && fx.particles());
	assert(!fx.valid(bytes - 4) && !fx.valid(bytes - sizeof(ParticleCurves)));
	assert(tracks.opacity.sample(.0078125f) == .5f);
	assert(tracks.opacity.sample(.015625f) == 1 && tracks.opacity.sample(.03125f) == 0);
	assert(tracks.size.sample(.5f, 0) == 10 && tracks.size.sample(.25f, 1) == -1);
	assert(tracks.tint(0x38ffffff, .25f) == 0x38ff8000);
	assert(tracks.tint(0x38ffffff, 1.f) == 0x3800ff00);
	ParticleEnvelope burst = {};
	assert(!burst.matches(0, 16));
	burst.update(-2, 16, 2, 0x38ffffff, run, &tracks, nullptr);
	assert(burst.matches(-2, 16) && !burst.matches(-2, 8) && !burst.matches(-1, 16));
	assert(burst.age == 4 && burst.phase == .25f && burst.width == 160 && burst.height == -32);
	assert(burst.rgba == 0x38ff8000 && !burst.alpha);
	burst.update(0, 16, .125f, 0x38ffffff, run, &tracks, nullptr);
	assert(burst.alpha == 28);
	ParticleRun legacy = {};
	legacy.alpha[3] = 200;
	legacy.sx[4] = 64;
	legacy.sy[3] = 16;
	burst.update(0, 1, 0, 0xffffffff, legacy, nullptr, nullptr);
	assert(burst.width == 32 && burst.height == 8 && burst.alpha == 100);
	for (unsigned rate : { 30u, 40u, 60u }) {
		float t = (rate * 2 / 5) * 30.f / rate;
		assert(tracks.tint(0x38ffffff, (t - b->born) / b->life) == 0x38ff8000);
	}
	tracks.mask = 3;
	assert(tracks.tint(0xf1314177, .25f) == 0xf1314177);
	tracks.mask = 8;
	assert(!fx.valid(bytes));
	tracks.mask = 1;
	tracks.size.rise_end = .75f;
	assert(!fx.valid(bytes));
	tracks.size.rise_end = 0.f;
	tracks.color.values[2].fall = __builtin_nanf("");
	assert(!fx.valid(bytes));
	tracks.color.values[2].fall = 0;
	cue.role = 3;
	cue.scale = 256;
	run = {};
	assert(!fx.valid(bytes - sizeof(*b)));
	tracks = {};
	assert(fx.valid(bytes - sizeof(*b)));
}

static void test_active_cues() {
	alignas(4) static uint8_t page[134000];
	auto &fx = *reinterpret_cast<MovePresentation *>(page);
	fx = { 0x3158464d, 8, 4, 0, 0, 0, 1, MovePresentation::PARTICLES };
	auto *cue = const_cast<MoveCue *>(fx.cues());
	*const_cast<AttackTrack *>(fx.track()) = { 152, 4, 26, 33 };
	auto *run = const_cast<ParticleRun *>(fx.runs());
	auto *birth = const_cast<ParticleBirth *>(fx.births());
	for (unsigned i = 0; i < 4; ++i) {
		cue[i] = { 0, 8, 0, 1, 0, 0, 1, 0, 0x4d010012 };
		run[i].first = i;
		run[i].count = 1;
		run[i].enabled = ParticleRun::ATTACHED;
		birth[i] = { 0, 8, 128, {}, 0 };
	}
	cue[0].start = 6;
	run[2].enabled = ParticleRun::FIELD;
	birth[1].born = 2;
	birth[1].life = 1;
	assert(fx.valid(reinterpret_cast<const uint8_t *>(birth + 4) - page));

	AttackCueList list;
	assert(list.prepare(fx, { 1, .99f }, 1).repeat);
	assert(list.size(true) == 2 && list.size(false) == 1);
	assert(list.entry(true, 0).index == 2 && list.entry(true, 0).key == 10);
	assert(list.entry(false, 0).index == 3 && list.entry(false, 0).key == 18);
	list.prepare(fx, { 2, 0 }, 1);
	assert(list.count == 3 && list.repeated == 2);
	assert(list.entry(false, 0).key == 2 && list.entry(false, 1).key == 18);
	list.prepare(fx, { 3, 0 }, 1);
	assert(list.count == 2 && list.repeated == 1);
	list.prepare(fx, { 2, .5f }, 1);
	assert(list.repeated == 2);
	// A new page decoded at the same address must reset the live range.
	birth[1].born = 4;
	list.prepare(fx, { 2, .5f }, 2);
	assert(list.repeated == 1 && list.entry(false, 0).index == 3);
}

static void test_particle_pages() {
	alignas(4) static uint8_t data[132000];
	auto &fx = *reinterpret_cast<MovePresentation *>(data);
	fx.magic = 0x3158464d;
	fx.reserved = MovePresentation::PARTICLES;
	fx.frames = 30;
	fx.impact = 5;
	fx.count = 1;
	auto &cue = *const_cast<MoveCue *>(fx.cues());
	cue = { 2, 24, 0, 1, 0, 0, 0, 0, 0x4d090064 };
	*const_cast<AttackTrack *>(fx.track()) = { 152, 8, 22, 33 };
	auto &run = *const_cast<ParticleRun *>(fx.runs());
	run.enabled = 1;
	run.count = 2;
	auto *b = const_cast<ParticleBirth *>(fx.births());
	b[0] = { -1, 5, 128, { { -512, 0, 0 }, { 0, 512, 0 }, { 512, 0, 0 } }, 0 };
	b[1] = { 2, 7, 128, {}, 0 };
	unsigned size = reinterpret_cast<const uint8_t *>(b + 2) - data;
	assert(fx.valid(size) && fx.ruby() && fx.particles());
	assert(!fx.valid(size - 4) && !fx.valid(size + 4));
	assert(!fx.valid(size - 2 * sizeof(ParticleBirth) - 1));
	assert(b[0].position(0, 0) == -1 && b[0].position(1, .5f) == 1 && b[0].position(0, 1) == 1);
	for (unsigned rate : { 30u, 40u, 60u }) {
		for (unsigned frame = 0; frame < rate; ++frame) {
			float t = frame * 30.f / rate;
			unsigned live = b[0].live(t) + b[1].live(t);
			assert(live == unsigned(frame * 30 < rate * 4) + unsigned(frame * 30 >= rate * 2 && frame * 30 < rate * 9));
		}
	}
	run.enabled = ParticleRun::FIELD;
	assert(fx.valid(size));
	run.enabled = 3;
	assert(!fx.valid(size));
	run.enabled = ParticleRun::ATTACHED;
	run.first = 1;
	assert(!fx.valid(size));
	run.first = 0;
	b[1].born = 22;
	assert(!fx.valid(size));
	b[1].born = -2;
	assert(!fx.valid(size));
	b[1].born = 2;
	b[1].life = 0;
	assert(!fx.valid(size));
	b[1].life = 7;
	run.count = 65535;
	assert(!fx.valid(size));
	run.count = 2;
	cue.role = 3;
	cue.scale = 256;
	assert(!fx.valid(size));
	run = {};
	assert(fx.valid(size - 2 * sizeof(ParticleBirth)));
	fx.reserved = MovePresentation::RUBY;
	assert(!fx.valid(size) && fx.valid(size - 2 * sizeof(ParticleBirth) - sizeof(ParticleRun)));
}

static void check_entry_choices() {
	EntryChoices<3> choices = {};
	// Cross-method weights are not comparable. A high-weight surf row
	// stays behind the two grass formations while walking.
	choices.offer({ 303, 0, 1, 100, false });
	choices.offer({ 302, 0, 1, 51, true });
	choices.offer({ 302, 303, 2, 49, true });
	assert(choices.size == 3 && choices.rows[0].first == 302);
	assert(choices.rows[1].guest == 303 && !choices.rows[2].local);
	// A repeated level row must not crowd out the rare guest. A horde
	// is distinct from a double even when both reference the same art.
	choices.offer({ 302, 0, 1, 40, true });
	choices.offer({ 302, 303, 5, 49, true });
	assert(choices.rows[1].count == 2 && choices.rows[2].count == 5);
	choices.offer({ 304, 0, 1, 49, true });
	assert(choices.rows[2].count == 5);
	choices.offer({ 302, 303, 5, 60, true });
	assert(choices.rows[0].count == 5 && choices.rows[1].count == 1 && choices.rows[2].count == 2);
	choices.offer({ 305, 0, 1, 90, true });
	assert(choices.rows[0].first == 305 && choices.rows[2].first == 302 && choices.rows[2].count == 1);
	// A local copy may outrank a larger weight from another method.
	EntryChoices<1> single = {};
	single.offer({ 307, 0, 1, 100, false });
	single.offer({ 307, 0, 1, 1, true });
	single.offer({ 308, 0, 1, 200, false });
	assert(single.size == 1 && single.rows[0].first == 307 && single.rows[0].local);
}

static void check_entry_roster() {
	EntryRoster<8> predicted = {};
	predicted.add(0, 301, false);
	predicted.add(3, 302, false);
	EntryRoster<8> actual = predicted;
	assert(actual.common(predicted) == 8);
	// An unpredicted guest preserves both completed mesh ranges.
	actual.add(4, 303, false);
	assert(actual.common(predicted) == 4);
	actual.add(5, 302, true);
	assert(actual.ids[5] == 0 && actual.variants[3] == 3);
	assert(actual.common(predicted) == 3);
	actual.add(6, 301, false);
	assert(!actual.ids[6] && actual.variants[0] == 1);
	actual.add(7, 301, true);
	assert(!actual.ids[7] && actual.common(predicted) == 0);
	EntryRoster<8> swapped = {};
	swapped.add(0, 302, false);
	swapped.add(3, 301, false);
	assert(swapped.common(predicted) == 0);
	// The actual roster can be in a different order or omit a trainer.
	assert(predicted.covers(swapped, 4));
	assert(!predicted.covers(swapped, 3));
	assert(!predicted.covers(actual, 8));
	predicted.append(303, false);
	assert(predicted.ids[4] == 303);
	EntryRoster<8> pair = {};
	pair.add(0, 301, false);
	pair.add(3, 303, false);
	assert(!predicted.covers(pair, 4));
	assert(predicted.covers(pair, 5));
	assert(predicted.covers(swapped, 4)); // No wait for a speculative guest.
	pair.add(7, 303, true);
	assert(!predicted.covers(pair, 5)); // A regular bank cannot serve a shiny.
	predicted.append(303, true);
	assert(predicted.covers(pair, 5) && !predicted.ids[5]);
	predicted.append(304, false);
	predicted.append(305, false);
	predicted.append(306, false);
	predicted.append(307, false);
	assert(predicted.ids[7] == 306 && !predicted.contains(307, 1));
	predicted.append(304, true);
	assert(predicted.contains(304, 3));
}

static void check_entry_reads() {
	check_entry_choices();
	check_entry_roster();
	assert(EntryStream::window(EntryStream::LIMIT * 2) == EntryStream::LIMIT);
	assert(EntryStream::window(7) == 7);
	EntryStream stream{};
	uint8_t value = 0;
	const uint64_t start = (1ull << 33) - 4;
	assert(!stream.read(start, &value, 1));
	assert(!stream.allocate(start, 0));
	assert(!stream.allocate(start, EntryStream::LIMIT + 1));
	assert(!stream.allocate(UINT64_MAX - 3, 8));
	assert(stream.allocate(start, 8));
	assert(stream.available(start - 1) == 0 && stream.available(start) == 8);
	assert(stream.available(start + 7) == 1 && stream.available(start + 8) == 0);
	assert(stream.available(UINT64_MAX) == 0);
	assert(!stream.allocate(0, 8));
	for (unsigned i = 0; i < 8; ++i) {
		stream.data[i] = uint8_t(i + 1);
	}
	assert(stream.read(start, &value, 1) && value == 1);
	assert(stream.read(start + 7, &value, 1) && value == 8);
	assert(!stream.read(start - 1, &value, 1));
	assert(!stream.read(start + 8, &value, 1));
	assert(!stream.read(start + 7, &value, 2));
	assert(!stream.read(UINT64_MAX, &value, 1));
	assert(!stream.read(start, &value, 9));
	assert(value == 8);
	stream.clear();
	assert(!stream.read(start, &value, 1));
	assert(stream.allocate(1, 17));
	stream.clear();
}

static void check_uv_clipping() {
	for (bool scroll : { false, true }) {
		for (unsigned flips = 0; flips < 4; ++flips) {
			const bool flip_x = flips & 1;
			const bool flip_y = flips & 2;
			float area = 0;
			unsigned pieces = 0;
			ParticleUVFrame frame = { .25f, -.25f, 1, 1, 0 };
			if (!scroll) {
				frame = { 0, 0, 1, 1, .785398163f };
			}
			frame.polygons(flip_x, flip_y, scroll, [&](const ParticleUVFrame::Vertex *v, unsigned n) {
				assert(n >= 3 && n <= 8);
				for (unsigned j = 0; j < n; ++j) {
					const auto &a = v[j], &b = v[(j + 1) % n];
					assert(a.u >= 0 && a.u <= 1 && a.v >= 0 && a.v <= 1);
					assert(a.x >= 0 && a.x <= 1 && a.y >= 0 && a.y <= 1);
					if (scroll) {
						// Wrapping can shift each coordinate by exactly one tile.
						float du = (flip_x ? 1 - a.x : a.x) - .25f - a.u;
						float dv = (flip_y ? 1 - a.y : a.y) - .25f - a.v;
						assert(du == 0 || du == -1);
						assert(dv == 0 || dv == -1);
					}
					area += (a.x * b.y - b.x * a.y) * .5f;
				}
				++pieces;
			});
			assert(pieces == (scroll ? 4u : 1u));
			assert(fabsf(area - (scroll ? 1.f : .828427125f)) < .00001f);
		}
	}
}

static void check_attack_corners() {
	// Same UV and joint, then a joint seam, a bucket collision,
	// and a repeated point after the collision.
	const uint16_t faces[] = { 1, 1, 1, 1, 257, 1, 1, 2 };
	struct {
		AttackSkeleton rig;
		uint8_t indices[8];
	} model = { {}, { 0, 0, 1, 1, 1, 1, 1, 1 } };
	model.rig.joints = 2;
	model.rig.corners = 8;
	AttackCorners rigid(faces, nullptr), skinned(faces, &model.rig);
	const unsigned a[] = { 0, 0, 0, 0, 4, 5, 5, 7 };
	const unsigned b[] = { 0, 0, 2, 2, 4, 5, 5, 7 };
	for (unsigned i = 0; i < 8; ++i) {
		assert(rigid.source(i) == a[i]);
		assert(skinned.source(i) == b[i]);
	}
	// A second instance must compute its own transform even for
	// identical geometry. Blend IDs split seams just like joint IDs.
	model.rig.joints = 1;
	model.rig.blends = 2;
	AttackCorners blended(faces, &model.rig);
	for (unsigned i = 0; i < 8; ++i) {
		assert(blended.source(i) == b[i]);
	}
}

static void check_attack_mesh_index() {
	static AttackMeshIndex mesh = {};
	struct {
		AttackSkeleton rig;
		uint8_t ids[99];
	} model = {};
	model.rig.corners = 99;
	model.rig.joints = 2;
	uint16_t faces[99];
	for (unsigned i = 0; i < 99; ++i) {
		faces[i] = (i % 5 == 0) ? 257 : (i % 3);
		model.ids[i] = (i / 6) & 1;
	}
	// A joint seam and hash collisions must survive expansion in order.
	// The next range starts at an odd element and has its own vertex base.
	for (int pass = 0; pass < 2; ++pass) {
		auto range = mesh.append(faces, 99, &model.rig);
		assert(range.first == pass * 99 && range.count > 1 && range.count < 99);
		assert(range.offset == pass * range.count);
		for (unsigned j = 0; j < 99; ++j) {
			unsigned local = mesh.elements[range.first + j];
			assert(local < range.count);
			unsigned source = mesh.sources[range.offset + local];
			assert(source <= j && faces[source] == faces[j] && model.ids[source] == model.ids[j]);
		}
		model.rig.joints = 1;
		model.rig.blends = 2;
	}

	// Neither a fallback nor a partially filled range consumes capacity.
	mesh.used = AttackMeshIndex::ELEMENTS - 99;
	mesh.points = AttackMeshIndex::SOURCES - 1;
	assert(!mesh.append(faces, 99, nullptr).count);
	assert(mesh.used == AttackMeshIndex::ELEMENTS - 99 && mesh.points == AttackMeshIndex::SOURCES - 1);
	mesh.points = 0;
	assert(!mesh.append(faces, 3, nullptr).count);
	assert(mesh.append(faces, 99, nullptr).count);
	assert(mesh.used == AttackMeshIndex::ELEMENTS && !mesh.append(faces, 99, nullptr).count);
	mesh.used = mesh.points = 0;
	for (unsigned i = 0; i < 99; ++i) {
		faces[i] = i;
	}
	assert(!mesh.append(faces, 99, nullptr).count && !mesh.used && !mesh.points);
}

static void check_attack_cache() {
	AttackCache cache = {};
	// Two different moves, including a bank offset beyond 4 GiB.
	const AttackPage a{ 4, 236800 }, b{ (uint64_t(1) << 32) + 4, 151424 };
	assert(cache.find(a) < 0 && cache.find({}) < 0);
	unsigned i = cache.reserve(a.length);
	cache.commit(i, a);
	assert(cache.find(a) == int(i) && cache.find({ a.offset, a.length - 4 }) < 0);
	const unsigned j = cache.reserve(b.length);
	assert(i != j);
	cache.commit(j, b);
	assert(cache.find(b) == int(j) && cache.find(a) == int(i));
	// Protect the last hit, even if the replacement fails validation.
	const AttackPage fit{ 17, MovePresentation::LINKED_LIMIT - a.length };
	assert(cache.reserve(fit.length) == j);
	assert(cache.find(b) < 0 && cache.find(fit) < 0 && cache.find(a) == int(i));
	cache.commit(j, fit);
	assert(cache.find(fit) == int(j) && cache.find(a) == int(i));
	assert(cache.reserve(fit.length + 4) == j);
	assert(cache.find(a) < 0 && cache.find(fit) < 0);
	const AttackPage full{ 0, MovePresentation::LINKED_LIMIT };
	cache.commit(cache.reserve(full.length), full);
	assert(cache.find(full) >= 0);
	cache.reserve(a.length);
	assert(cache.find(full) < 0);
}

static void check_attack_prefetch() {
	// The two directions put the pending page at opposite buffer ends.
	static uint8_t bytes[MovePresentation::LINKED_LIMIT];
	const AttackPage surf{ 32, 236800 }, scratch{ (uint64_t(1) << 32) + 8, 151424 };
	for (unsigned slot : { 0u, 1u }) {
		AttackCache cache = {};
		cache.commit(slot, surf);
		auto *live = cache.address(bytes, slot, surf.length);
		auto *dst = cache.address(bytes, slot ^ 1, scratch.length);
		memset(live, 0x55, surf.length);
		memset(dst, 0, scratch.length);
		unsigned copied = 0;
		auto read = [&](uint64_t at, uint8_t *to, unsigned count) {
			assert(at == scratch.offset + copied && to == dst + copied);
			assert(count && count <= 6144 && copied + count <= scratch.length);
			memset(to, 0x33, count);
			copied += count;
			return true;
		};
		// Neither the current page nor an unrelated live pointer is eligible.
		cache.prefetch(bytes, live, surf, read);
		cache.prefetch(bytes, dst, scratch, read);
		cache.prefetch(bytes, live, { 4, MovePresentation::LINKED_LIMIT + 4 }, read);
		assert(!copied && !cache.pending.length);
		cache.prefetch(bytes, live, scratch, read);
		assert(copied && copied < scratch.length);
		// An interrupted transfer can only resume from successful reads.
		cache.prefetch(bytes, live, scratch, [](uint64_t, uint8_t *to, unsigned) {
			*to = 0x99;
			return false;
		});
		assert(cache.received == copied && cache.find(scratch) < 0);
		for (unsigned i = 0; i < 40; ++i) {
			cache.prefetch(bytes, live, scratch, read);
		}
		assert(copied == scratch.length && cache.received == copied);
		assert(cache.pending.matches(scratch) && !cache.pending.matches({ scratch.offset, scratch.length - 4 }));
		assert(cache.find(scratch) < 0 && cache.find(surf) == int(slot));
		for (unsigned k = 0; k < surf.length; ++k) {
			assert(live[k] == 0x55);
		}
		for (unsigned k = 0; k < scratch.length; ++k) {
			assert(dst[k] == 0x33);
		}
		// Reserving a different move discards the hint before any write.
		assert(cache.reserve(131136) == (slot ^ 1));
		assert(!cache.pending.length && !cache.received);
		cache.commit(slot ^ 1, scratch);
		cache.prefetch(bytes, dst, surf, read);
		assert(cache.recent == (slot ^ 1) && !cache.pending.length);
		assert(cache.find(surf) == int(slot));
	}
}

static void check_oversized_prefetch() {
	static uint8_t bytes[MovePresentation::LINKED_LIMIT];
	const AttackPage surf{ 32, 236800 }, quake{ (uint64_t(1) << 32) + 8, 314432 };
	const AttackPage small{ 64, MovePresentation::LINKED_LIMIT - surf.length };
	for (unsigned slot : { 0u, 1u }) {
		AttackCache cache = {};
		cache.commit(slot ^ 1, small);
		cache.commit(slot, surf);
		auto *live = cache.address(bytes, slot, surf.length);
		memset(live, 0x55, surf.length);
		unsigned copied = 0;
		auto read = [&](uint64_t at, uint8_t *to, unsigned count) {
			assert(at == quake.offset + copied && to == cache.extra + copied);
			assert(count && count <= 6144 && copied + count <= quake.length);
			memset(to, 0x33, count);
			copied += count;
			return true;
		};
		// A failed allocation must neither retry every scene nor evict
		// the other validated page. On demand the full buffer still works.
		cache.prefetch(bytes, live, quake, read, [](size_t) -> void * { return nullptr; });
		cache.prefetch(bytes, live, quake, read);
		assert(cache.tried_extra && !cache.extra && !copied && !cache.pending.length);
		assert(cache.find(small) == int(slot ^ 1) && cache.find(surf) == int(slot));
		assert(cache.reserve(quake.length) == (slot ^ 1));
		assert(cache.find(surf) < 0);
		cache.reset();

		cache.commit(slot, surf);
		// Change the prediction after starting a small transfer. Only
		// successful reads into the new slot count toward the prefix.
		cache.prefetch(bytes, live, small, [](uint64_t, uint8_t *, unsigned) { return true; });
		assert(!cache.tried_extra && cache.received);
		cache.prefetch(bytes, live, quake, [](uint64_t, uint8_t *, unsigned) { return false; });
		assert(cache.extra && !cache.received && cache.pending.matches(quake));
		for (unsigned i = 0; i < 60; ++i) {
			cache.prefetch(bytes, live, quake, read);
		}
		assert(copied == quake.length && cache.received == copied);
		assert(cache.find(quake) < 0 && cache.find(surf) == int(slot));
		assert(cache.reserve(quake.length) == (slot ^ 1));
		auto *next = cache.address(bytes, slot ^ 1, quake.length);
		assert(next == cache.extra);
		for (unsigned k = 0; k < quake.length; ++k) {
			assert(next[k] == 0x33);
		}
		for (unsigned k = 0; k < surf.length; ++k) {
			assert(live[k] == 0x55);
		}
		cache.commit(slot ^ 1, quake);
		cache.prefetch(bytes, next, surf, read);
		assert(!cache.pending.length && cache.find(surf) == int(slot) && cache.find(quake) == int(slot ^ 1));
		// While the extra slot is live, a maximum-size page fits in
		// the original buffer and its first block cannot corrupt audio.
		cache.prefetch(bytes, next, { 128, MovePresentation::LINKED_LIMIT }, [](uint64_t, uint8_t *to, unsigned n) {
			assert(to == bytes);
			memset(to, 0, n);
			return true;
		});
		assert(next[0] == 0x33 && cache.find(surf) < 0 && cache.find(quake) == int(slot ^ 1));
		cache.reset();
		assert(!cache.extra && !cache.tried_extra && !cache.received && !cache.pending.length && cache.find(quake) < 0);
	}
}

static void check_battle_pose_cache() {
	BattlePoseCache cache;
	int keys[17] = {};
	const float values[] = { 1, 2, 3, 4, 5, 6 };
	auto *clip = cache.acquire(keys, 301, 3);
	assert(clip && !clip->pair(299, 300, 3));
	clip->store(299, 300, 3, values);
	assert(!clip->pair(299, 300, 3));
	clip->store(300, 301, 3, values + 3);
	assert(cache.acquire(keys, 301, 3) == clip);
	assert(!memcmp(clip->pair(299, 300, 3), values, sizeof(values)));
	assert(clip->pair(300, 300, 3)[2] == 6);
	assert(!clip->pair(298, 299, 3));
	assert(!cache.acquire(keys + 1, 302, 3));
	assert(!cache.acquire(keys + 1, 301, 256 * 12));
	for (int i = 1; i < 16; ++i) {
		auto *other = cache.acquire(keys + i, 301, 3);
		assert(other && !other->pair(299, 300, 3));
	}
	assert(!cache.acquire(keys + 16, 2, 3));
	cache.clear();
	assert(!cache.used && !cache.acquire(keys, 301, 3)->pair(299, 300, 3));
	cache.clear();
}

static void check_pose_reads() {
	// The first hit has no idle pose to carry over. Even five targets
	// reacting together need only the interpolation pair per rig.
	for (int capacity : { 4, 8, 16 }) {
		PoseRead hit(0, 21, capacity, false, true);
		assert(hit.from == 0 && hit.end == 2);
		PoseRead next(1, 21, capacity, true, true);
		assert(next.from == 2 && next.end == 4);
		PoseRead rewind(0, 21, capacity, false, true);
		assert(rewind.from == 0 && rewind.end == 2);
		for (int first = 0; first < 21; ++first) {
			for (bool overlap : { false, true }) {
				PoseRead read(first, 21, capacity, overlap, true);
				assert(read.from == first + int(overlap));
				assert(read.end <= 21 && read.end - first <= capacity);
				assert(read.end >= read.from && read.end - read.from <= 2);
				assert(read.end >= first + (first < 20 ? 2 : 1));
			}
		}
		// Field animations still use the full window.
		PoseRead field(2, 21, capacity, false, false);
		assert(field.from == 2 && field.end == 2 + capacity);
	}
}

static void check_attack_plates() {
	AttackPanel panel = {};
	uint16_t lcd[3] = {};
	for (uint64_t strike : { 12u, 14u }) {
		assert(panel.update(lcd, strike, false) == AttackPanel::FULL);
		assert(panel.update(lcd + 1, strike, false) == AttackPanel::FULL);
		assert(panel.update(lcd, strike, false) == AttackPanel::PROGRESS);
		assert(panel.update(lcd + 1, strike, false) == AttackPanel::PROGRESS);
		// A repeated buffer cannot mark the other one as updated.
		assert(panel.update(lcd, strike, true) == AttackPanel::ADD_RESULT);
		assert(panel.update(lcd, strike, true) == AttackPanel::PROGRESS);
		assert(panel.update(lcd + 1, strike, true) == AttackPanel::ADD_RESULT);
		assert(panel.update(lcd + 1, strike, true) == AttackPanel::PROGRESS);
	}
	// A fresh buffer needs the entire panel even on the impact frame.
	assert(panel.update(lcd + 2, 14, true) == AttackPanel::FULL);
	assert(panel.update(lcd + 2, 14, true) == AttackPanel::PROGRESS);
	assert(panel.update(lcd, 14, true) == AttackPanel::FULL);
	assert(panel.update(lcd, 14, false) == AttackPanel::FULL);
	assert(panel.update(lcd, 15, true) == AttackPanel::FULL);
	AttackPlates<8> plates = {};
	int health[8] = { 72, 30, -1, 41, 18, -1, -1, -1 };
	assert(!plates.reuse(9, false, health));
	assert(plates.reuse(9, false, health));
	// A status-only result must redraw even with identical HP.
	assert(!plates.reuse(9, true, health));
	assert(plates.reuse(9, true, health));
	health[1] = 29;
	assert(!plates.reuse(9, true, health));
	health[4] = -1;
	assert(!plates.reuse(9, true, health));
	assert(!plates.reuse(10, true, health));
	assert(plates.reuse(10, true, health));
	plates.valid = false;
	assert(!plates.reuse(10, true, health));

	// Compare every texel against the full LCD conversion, including
	// padding, empty columns, partial gauges and the transparent key.
	static uint16_t src[400 * 240], texture[512 * 256], reference[512 * 256];
	for (unsigned step = 0; step < 3; ++step) {
		for (unsigned x = 0; x < 400; ++x) {
			for (unsigned y = 0; y < 240; ++y) {
				unsigned i = x * 240 + 239 - y;
				unsigned v = 255 - y;
				unsigned j = (v & ~7u) * 512 + (x & ~7u) * 8;
				for (unsigned bit = 0; bit < 3; ++bit) {
					j |= ((x >> bit) & 1) << (2 * bit);
					j |= ((v >> bit) & 1) << (2 * bit + 1);
				}
				bool draw = step == 0 || (step == 1 && (y < 45 || y >= 195) && x % 11);
				src[i] = draw ? uint16_t(i * 269 + 1) : 0;
				reference[j] = rgba5551(src[i]);
			}
		}
		pack_hud(texture, src);
		assert(!memcmp(texture, reference, sizeof(texture)));
	}
}

static void check_pose_corners() {
	struct Corner {
		struct {
			float x, y, z;
		} p;
		unsigned rgba;
		float u;
	};
	Corner rest[7] = {};
	uint64_t weights[] = { 1, 1, 1, 2, 2, 2, 2 };
	rest[1].u = .75f;
	rest[2].rgba = 42;
	rest[5].p.x = rest[6].p.x = -1.f / 1024;
	uint16_t source[7];
	index_pose_corners(source, rest, weights, 7, true);
	assert(source[0] == 0 && source[1] == 0 && source[2] == 2);
	assert(source[3] == 3 && source[4] == 3 && source[5] == 5 && source[6] == 5);
	index_pose_corners(source, rest, weights, 7, false);
	assert(source[2] == 0 && source[3] == 3);

	// GPU indices must preserve UVs as well as colors and skinning.
	uint16_t indices[7];
	assert(index_battler(indices, source, rest, weights, 7) == 5);
	const uint16_t expected[] = { 0, 1, 2, 3, 3, 5, 5 };
	const uint16_t unique[] = { 0, 1, 2, 3, 5 };
	assert(!memcmp(indices, expected, sizeof(expected)));
	assert(!memcmp(source, unique, sizeof(unique)));
	// Find an exact match behind two distinct vertices in one bucket.
	weights[4] = 1;
	assert(index_battler(indices, source, rest, weights, 7) == 5);
	assert(indices[4] == 0 && indices[6] == 5);
}

static void check_capped_triple_clock() {
	alignas(4) static uint8_t page[132000];
	auto &fx = *reinterpret_cast<MovePresentation *>(page);
	// Expected offsets are in display refreshes, independent of the
	// clock's interval decisions. The last image never interpolates.
	struct Trial {
		unsigned serial, sequence, frames, impact, begin, end, images;
	};
	const Trial trials[] = {
		{ 57, 176, 100, 60, 116, 146, 128 },
		{ 89, 208, 110, 70, 132, 204, 134 },
		{ 126, 245, 130, 97, 186, 234, 165 },
		{ 284, 403, 110, 50, 96, 108, 144 },
		{ 323, 442, 109, 40, 78, 84, 144 },
		{ 449, 568, 170, 106, 210, 216, 225 },
		{ 523, 642, 85, 10, 84, 162, 100 },
		{ 540, 659, 145, 91, 174, 210, 187 },
	};
	AttackClock clock = {};
	for (const Trial &trial : trials) {
		fx = { 0x3158464d, trial.frames, 0, 0, 0, 0, trial.impact, MovePresentation::RUBY };
		auto &track = *const_cast<AttackTrack *>(fx.track());
		track = { trial.sequence, 4, 0, trial.serial };
		const unsigned duration = 2 * trial.frames;
		for (unsigned skew : { 0u, 3u, 17u, 1000u }) {
			clock.restart(100);
			clock.first_scene(100 + skew, 4);
			clock.pace_triple(fx, true);
			assert(clock.paced && clock.capped);
			unsigned refresh = 0, scenes = 0, source = 0;
			for (unsigned tick = 0; tick < duration; ++tick) {
				const bool whole = (tick >= trial.begin && tick < trial.end) || tick >= duration - 2;
				if (whole ? tick % 2 != 0 : tick % 3 == 1) {
					continue;
				}
				assert(refresh == tick);
				for (unsigned poll = 0; poll < 2; ++poll) {
					const unsigned delay = (tick % 7 == 0) ? skew : 0;
					assert(!clock.advance(100 + tick * 2 + delay + poll, 4, fx.frames));
					AttackSample pose = clock.sample(fx.frames);
					assert(pose.frame == tick / 2 && pose.fraction == .5f * (tick & 1));
					assert((pose.frame >= fx.impact) == (tick >= 2 * trial.impact));
				}
				if (clock.frame == source) {
					++source;
				}
				clock.presented(fx);
				refresh += clock.two_refreshes ? 2 : 1;
				++scenes;
			}
			assert(source == trial.frames && scenes == trial.images && refresh == duration);
			assert(clock.advance(100 + duration * 2 + skew, 4, fx.frames));
			assert(clock.frame == trial.frames && clock.fraction == 0);
		}
		clock.restart(0);
		clock.pace_triple(fx, false);
		assert(!clock.paced && !clock.capped && !clock.two_refreshes);
		for (auto field : { &track.serial, &track.sequence, &fx.impact, &fx.frames, &fx.reserved }) {
			uint32_t saved = *field;
			*field = 0;
			clock.pace_triple(fx, true);
			assert(!clock.paced);
			*field = saved;
		}
	}
}

static void check_source_clock() {
	// Every lane layout uses the same 30 Hz path, including edited moves.
	// No sequence lookup, fractional key or credit for an input-only poll.
	AttackClock clock = {};
	for (unsigned length : { 1u, 3u, 54u, 85u, 100u, 109u, 110u, 130u, 145u, 170u, 311u }) {
		MovePresentation fx = { 0x3158464d, length, 0, 0, 0, 0, length / 2, MovePresentation::RUBY };
		for (unsigned delay : { 0u, 3u, 1000u }) {
			clock.restart(100);
			clock.first_scene(100 + delay, 4);
			clock.pace_source(fx);
			for (unsigned i = 0; i < length; ++i) {
				for (unsigned poll = 0; poll < 3; ++poll) {
					assert(!clock.advance(100 + i * 4 + delay + poll, 4, length));
					AttackSample pose = clock.sample(length);
					assert(pose.frame == i && pose.fraction == 0.f);
					assert(clock.progress(length) == float(i) / length);
				}
				clock.presented(fx);
				assert(clock.two_refreshes && clock.limit == i + 1 && clock.limit_fraction == 0.f);
			}
			assert(clock.advance(100 + length * 4, 4, length));
			assert(clock.progress(length) == 1.f);
		}
	}
	clock.restart(0);
	assert(!clock.paced && !clock.capped && !clock.two_refreshes);
}

static void check_synchronoise_clock() {
	alignas(4) static uint8_t page[132000];
	auto &fx = *reinterpret_cast<MovePresentation *>(page);
	fx = { 0x3158464d, 85, 0, 0, 0, 0, 26, MovePresentation::RUBY };
	auto &track = *const_cast<AttackTrack *>(fx.track());
	track = { 604, 4, 0, 485 };
	AttackClock clock = {};
	for (bool capped : { false, true }) {
		for (unsigned skew : { 0u, 1u, 9u, 1000u }) {
			clock.restart(100);
			assert(!clock.paced && !clock.two_refreshes);
			clock.pace_triple(fx, capped);
			assert(clock.paced);
			clock.first_scene(100 + skew, 4);
			unsigned count = 0, source = 0;
			for (unsigned tick = 0; tick < 170; ++tick) {
				if (tick == 1 || (tick > 50 && (tick & 1)) || (capped && tick < 50 && tick % 3 == 1)) {
					continue;
				}
				// Held refreshes cannot release a second sample.
				for (unsigned poll = 0; poll < 2; ++poll) {
					assert(!clock.advance(100 + tick * 2 + skew + poll, 4, fx.frames));
					AttackSample pose = clock.sample(fx.frames);
					assert(pose.frame == tick / 2 && pose.fraction == .5f * (tick & 1));
					assert((pose.frame >= fx.impact) == (tick >= 52));
				}
				if (clock.frame == source) {
					++source;
				}
				clock.presented(fx);
				assert(clock.two_refreshes == (tick == 0 || tick >= 50 || (capped && tick % 3 == 0)));
				++count;
			}
			assert(source == 85 && count == (capped ? 93 : 109));
			assert(clock.advance(440 + skew, 4, fx.frames) && clock.progress(fx.frames) == 1);
		}
	}
	// Unrelated sequences and custom timing stay on the normal clock.
	clock.restart(100);
	track.sequence = 176;
	clock.pace_triple(fx, false);
	assert(!clock.paced);
	track.sequence = 604;
	fx.impact = 27;
	clock.pace_triple(fx, false);
	assert(!clock.paced);
}

static void check_attack_clock() {
	alignas(4) static uint8_t page[132000];
	auto &fx = *reinterpret_cast<MovePresentation *>(page);
	fx = { 0x3158464d, 54, 2, 0, 0, 0, 25, MovePresentation::RUBY };
	auto cues = const_cast<MoveCue *>(fx.cues());
	cues[0].start = 33;
	cues[0].end = 34;
	cues[1].start = 20;
	cues[1].end = 50;
	// A single camera key changes focus, then cuts back.
	const_cast<AttackView *>(fx.camera())[12].focus = 2;
	AttackClock clock = {};
	const uint64_t origin = (uint64_t(1) << 48) + 17;
	// Slow first draws can consume at most one source frame. A normal
	// first draw keeps subframe timing and a held input stays on zero.
	for (unsigned setup : { 2u, 4u, 23u }) {
		clock.restart(origin);
		assert(!clock.advance(origin + setup, 4, fx.frames) && clock.frame == 0);
		clock.first_scene(origin + setup, 4);
		assert(clock.origin == origin);
		clock.presented(fx);
		assert(!clock.advance(origin + setup, 4, fx.frames));
		assert(clock.frame == (setup >= 4 ? 1u : 0u));
		assert(clock.fraction == (setup >= 4 ? 0.f : .5f));
		clock.presented(fx);
		clock.first_scene(origin + 100, 4);
		assert(!clock.advance(origin + setup + 2, 4, fx.frames));
		assert(clock.frame == 1 && clock.fraction == (setup >= 4 ? .5f : 0.f));
	}
	for (unsigned rate : { 30u, 40u, 60u }) {
		clock.restart(origin);
		for (unsigned i = 0; i < 54 * rate / 30; ++i) {
			unsigned tick = i * 120 / rate;
			assert(!clock.advance(origin + tick, 4, fx.frames));
			AttackSample t = clock.sample(fx.frames);
			assert(t.frame == tick / 4);
			assert(t.fraction == (t.frame == 53 ? 0.0f : float(tick % 4) / 4));
			assert((t.frame >= fx.impact) == (tick >= 4 * fx.impact));
			clock.presented(fx);
		}
		assert(clock.advance(origin + 216, 4, fx.frames));
		assert(clock.progress(fx.frames) == 1);
	}
	// Even a stall longer than the page must submit the entire sequence.
	// Input-only ticks cannot consume the next pose or finish early.
	clock.restart(origin);
	assert(!clock.advance(origin - 1, 4, fx.frames));
	for (unsigned expected = 0; expected < fx.frames; ++expected) {
		for (unsigned hold = 0; hold < 3; ++hold) {
			assert(!clock.advance(origin + 1000 + hold + 3 * expected, 4, fx.frames));
			assert(clock.frame == expected && clock.fraction == 0);
		}
		clock.presented(fx);
	}
	assert(clock.advance(origin + 1200, 4, fx.frames));
	// Keep a single clock across a missed render and catch up on spare
	// refreshes. Another advance without a draw must use the same ceiling.
	clock.restart(origin);
	for (unsigned tick : { 0u, 2u, 11u, 12u, 14u, 16u }) {
		assert(!clock.advance(origin + tick, 4, fx.frames));
		if (tick == 11) {
			assert(clock.frame == 1 && clock.fraction == .5f);
			assert(!clock.advance(origin + 12, 4, fx.frames));
			assert(clock.frame == 1 && clock.fraction == .5f);
		}
		if (tick == 12) {
			assert(clock.frame == 2 && clock.fraction == .5f);
		}
		if (tick >= 14) {
			assert(clock.frame == tick / 4 && clock.fraction == float(tick % 4) / 4);
		}
		clock.presented(fx);
	}
	clock.restart(origin + 1030);
	assert(clock.progress(fx.frames) == 0 && !clock.limit);
	fx.frames = 1;
	fx.impact = fx.count = 0;
	assert(!clock.advance(origin + 1050, 4, fx.frames));
	clock.presented(fx);
	assert(clock.advance(origin + 1050, 4, fx.frames));
}

static void check_mesh_uv() {
	alignas(4) static uint8_t page[132000];
	auto &fx = *reinterpret_cast<MovePresentation *>(page);
	fx = { 0x3158464d, 3, 1, 1, 3, 0, 1, MovePresentation::RUBY | MovePresentation::MESH };
	auto &cue = *const_cast<MoveCue *>(fx.cues());
	cue = { 0, 3, 0, 0, 0, 3, 1, 0, 0 };
	*const_cast<AttackTrack *>(fx.track()) = { 152, 4, 3, 33 };
	uint32_t *table = const_cast<uint32_t *>(fx.mesh_table());
	table[0] = 36;
	table[1] = 8;
	auto &track = *const_cast<MeshUV *>(fx.mesh_uv(0));
	track = { 0, 1, 3, 10, 0, 8192, 4096, { 2048, -2048 } };
	MeshUV::Pair pairs[] = { { 0, 0 }, { 2048, 1024 }, { 4096, 0 } };
	memcpy(&track + 1, pairs, sizeof(pairs));
	unsigned size = reinterpret_cast<const uint8_t *>(fx.runs()) - page;
	assert(fx.valid(size) && !fx.particles() && fx.matches(33, false));
	assert(!fx.valid(size - 1) && !fx.valid(size + 4) && !fx.valid(size - 36));
	assert(!track.combiner());
	track.flags = 8;
	assert(!fx.valid(size));
	table[0] += sizeof(AttackCombiner);
	auto &program = *const_cast<AttackCombiner *>(track.combiner());
	program.update = 0x100;
	program.alpha = 0x61;
	program.stages[0] = { 0x0e230ee3, 0x160200, 1, 0xff004080 };
	unsigned extended = size + sizeof(program);
	assert(fx.valid(extended) && !fx.valid(extended - 4));
	assert(track.sample({ 1, .5f }).u == .25f);
	program.alpha = 0x62;
	assert(!fx.valid(extended));
	program.alpha = 0x10;
	program.update = 0x80;
	assert(!fx.valid(extended));
	program.update = 0x800;
	for (unsigned shift : { 0u, 4u, 8u, 12u, 16u, 20u, 24u, 28u }) {
		program.stages[5].sources = 4u << shift;
		assert(!fx.valid(extended));
	}
	program.stages[5] = { 0, 0x100, 0, 0 };
	assert(!fx.valid(extended));
	program.stages[5] = { 0, 0, 0x10, 0 };
	assert(!fx.valid(extended));
	program.stages[5] = {};
	assert(fx.valid(extended));
	track.flags = 0;
	assert(!fx.valid(extended));
	table[0] -= sizeof(program);
	assert(fx.valid(size));
	MoveVertex point = { 0, 0, 0, 255, 0, { 1, 255, 0 } };
	auto initial = track.sample({ 0, .75f });
	assert(initial.x(point) == 3 && initial.y(point) == -.5f);
	auto mid = track.sample({ 1, .5f });
	assert(mid.x(point) == 3.5f && mid.y(point) == -1.125f);
	assert(track.sample({ 9, 0 }).u == 1);
	track.flags = 3;
	assert(track.sample({ 3, .5f }).u == 0 && track.sample({ 3, .5f }).v == .125f);
	track.flags = 0;
	for (unsigned pos : { 0u, 4u, 8u, 10u, 12u, 14u, 15u, 17u, 19u }) {
		uint8_t &byte = reinterpret_cast<uint8_t *>(table)[pos];
		byte ^= 255;
		assert(!fx.valid(size));
		byte ^= 255;
	}
	cue.count = 0;
	assert(!fx.valid(size));
	cue.count = 3;
	assert(fx.valid(size));
	static uint16_t atlas[256 * 256], tile[64 * 64];
	for (unsigned j = 0; j < 256 * 256; ++j) {
		atlas[j] = j;
	}
	for (unsigned grid : { 4u, 8u, 16u }) {
		unsigned blocks = 32 / grid;
		for (unsigned k = 0; k < grid * grid; ++k) {
			MeshUV::copy_tile(tile, atlas, grid, k);
			// Check the logical texel coordinates against full-sheet memory,
			// independently of the cache's block-row calculation.
			unsigned side = 8 * blocks;
			auto address = [](unsigned x, unsigned y, unsigned width) {
				unsigned at = 64 * ((y / 8) * (width / 8) + x / 8);
				for (unsigned bit = 0; bit < 3; ++bit) {
					at |= ((x >> bit) & 1) << (2 * bit);
					at |= ((y >> bit) & 1) << (2 * bit + 1);
				}
				return at;
			};
			for (unsigned y = 0; y < side; ++y) {
				for (unsigned x = 0; x < side; ++x) {
					unsigned index = address(k % grid * side + x, 255 - (k / grid * side + y), 256);
					assert(tile[address(x, side - 1 - y, side)] == atlas[index]);
				}
			}
		}
	}
}

static void check_attack_skeleton() {
	alignas(4) static uint8_t page[132000];
	auto &fx = *reinterpret_cast<MovePresentation *>(page);
	fx = { 0x3158464d, 2, 1, 1, 3, 0, 1, MovePresentation::RUBY | MovePresentation::SKELETON };
	auto &cue = *const_cast<MoveCue *>(fx.cues());
	cue = { 0, 2, 0, 0, 0, 3, 1, 0, 0 };
	*const_cast<AttackTrack *>(fx.track()) = { 152, 4, 2, 33 };
	uint32_t *table = const_cast<uint32_t *>(fx.skeleton_table());
	table[1] = 8;
	auto &s = *const_cast<AttackSkeleton *>(fx.skeleton(0));
	s = { 0, 3, 4, 2, 2, 1, 12, 0 };
	table[0] = 8 + s.bytes();
	auto &w = *const_cast<AttackSkeleton::Weight *>(s.weights());
	w = { { 0, 1, 0, 0 }, { 25, 75, 0, 0 } };
	auto *clock = const_cast<uint16_t *>(s.clock());
	clock[1] = clock[3] = 1;
	auto *keys = const_cast<AttackSkeleton::Matrix *>(s.matrices());
	for (unsigned i = 0; i < 4; ++i) {
		keys[i].value[0] = keys[i].value[5] = keys[i].value[10] = 4096;
	}
	keys[3].value[3] = 4096;
	unsigned size = reinterpret_cast<const uint8_t *>(fx.runs()) - page;
	assert(fx.valid(size) && !fx.particles() && !fx.meshed());
	assert(!fx.valid(size - 1) && !fx.valid(size + 4));
	AttackPose pose;
	MoveVertex point = { 1, 2, 3, 0, 0, {} };
	for (int tick = 7; tick >= 0; --tick) {
		pose.sample(s, { unsigned(tick / 4), (tick % 4) * .25f });
		auto p = pose.apply(s, 0, point);
		float t = tick == 7 || tick % 4 == 2 ? 1.f : (tick % 2) * .5f;
		assert(p.x == 1 + 87 * t && p.y == 2 && p.z == 3);
	}
	for (unsigned pos : { 0u, 4u, 8u, 10u, 12u, 14u, 16u, 17u, 18u, 19u, 20u, 24u, 28u, 32u, 38u }) {
		uint8_t &byte = reinterpret_cast<uint8_t *>(table)[pos];
		byte ^= 128;
		assert(!fx.valid(size));
		byte ^= 128;
	}
	s.blends = 0;
	table[0] = 8 + s.bytes();
	memset(const_cast<uint16_t *>(s.clock()), 0, 8);
	assert(fx.valid(size - 8));
	const_cast<uint8_t *>(s.indices())[1] = 2;
	assert(!fx.valid(size - 8));
}

static void check_particle_links() {
	alignas(4) static uint8_t page[132000];
	auto &fx = *reinterpret_cast<MovePresentation *>(page);
	fx = { 0x3158464d, 5, 3, 1, 3, 0, 1, MovePresentation::PARTICLES | MovePresentation::LINKS };
	MoveCue *c = const_cast<MoveCue *>(fx.cues());
	c[0] = { 0, 5, 0, 2, 0, 3, 1, 0, 12 };
	c[1] = c[2] = { 1, 5, 0, 1, 0, 0, 1, 0, 0x4d010012 };
	*const_cast<AttackTrack *>(fx.track()) = { 152, 4, 13, 33 };
	uint16_t *table = const_cast<uint16_t *>(fx.link_table());
	table[2] = table[3] = 8;
	auto &r = *const_cast<ParticleLink *>(fx.link(1));
	r = { 1, 2, 0, 0, 3, 4 };
	table[0] = 8 + r.bytes();
	auto *run = const_cast<ParticleRun *>(fx.runs());
	run[1].enabled = run[2].enabled = ParticleRun::ATTACHED;
	unsigned size = reinterpret_cast<const uint8_t *>(run + 3) - page;
	assert(fx.valid(size) && !fx.link(0) && fx.link(2) == &r);
	AttackCueList list;
	auto contacts = [&](unsigned frame) { return list.prepare(fx, { frame, 0 }, 1); };
	assert(contacts(1).repeat && !contacts(1).muzzle);
	// Empty emitters do not request a second draw or a muzzle projection.
	c[0].role = 0;
	c[1].role = 2;
	c[1].scale = 2;
	auto empty = contacts(3);
	assert(!empty.repeat && !empty.muzzle && list.count == 1);
	// An emitter on a shared model becomes target-specific on release.
	run[1].count = run[2].first = 1;
	*const_cast<ParticleBirth *>(fx.births()) = { 0, 4, 128, {}, 0 };
	assert(fx.valid(size + sizeof(ParticleBirth)));
	assert(!list.prepare(fx, { 2, .5f }, 2).repeat);
	auto released = list.prepare(fx, { 3, 0 }, 2);
	assert(released.repeat && released.muzzle && !released.surface);
	assert(list.count == 2 && list.repeated == 1 && list.entry(false, 0).index == 1);
	run[1].count = run[2].first = 0;
	c[0].role = 2;
	c[1] = c[2];
	assert(!fx.valid(size - 1) && !fx.valid(size + 1));
	auto *pivot = const_cast<ParticleLink::Pivot *>(r.pivots());
	for (int i = 0; i < 4; ++i) {
		pivot[i] = { int16_t(-2048 * i), 1024, int16_t(512 * i) };
	}
	for (int i = 8; i >= -1; --i) {
		ParticleVector p = r.sample(i * .25f);
		float t = i < 0 ? 0 : i > 6 ? 3
									: .5f * i;
		assert(p.x == -t && p.y == .5f && p.z == t * .25f);
	}
	for (unsigned i = 0; i < 10; ++i) {
		table[i] ^= 128;
		assert(!fx.valid(size));
		table[i] ^= 128;
	}
	run[1].enabled = ParticleRun::FIELD;
	assert(!fx.valid(size));
	run[1].enabled = ParticleRun::ATTACHED;
	c[2].rgb++;
	assert(!fx.valid(size));
	c[2].rgb--;
	r.end = 1;
	assert(!fx.valid(size));
	r.end = 5;
	r.samples = 1;
	table[0] = 8 + r.bytes();
	memset(const_cast<ParticleRun *>(fx.runs()), 0, 3 * sizeof(ParticleRun));
	run = const_cast<ParticleRun *>(fx.runs());
	run[1].enabled = run[2].enabled = ParticleRun::ATTACHED;
	assert(fx.valid(size - 16) && r.sample(1.5f).x == 0);
	fx.reserved = MovePresentation::RUBY | MovePresentation::LINKS;
	assert(!fx.valid(size - 16));
}

int main() {
	check_entry_reads();
	check_particle_links();
	check_attack_skeleton();
	check_capped_triple_clock();
	check_source_clock();
	check_synchronoise_clock();
	check_attack_clock();
	check_attack_corners();
	check_attack_mesh_index();
	check_attack_cache();
	check_attack_prefetch();
	check_oversized_prefetch();
	check_battle_pose_cache();
	check_pose_reads();
	check_attack_plates();
	check_pose_corners();
	check_mesh_uv();
	check_uv_clipping();
	test_particle_rolls();
	test_particle_motion();
	test_native_curves();
	test_active_cues();
	test_particle_pages();
	test_attack_sockets();
	test_particle_diagonals();
	test_particle_windows();
	test_particle_quads();
	test_particle_paths();
	test_trails();
	alignas(4) static uint8_t data[393216];
	auto &fx = *reinterpret_cast<MovePresentation *>(data);
	fx.magic = 0x3158464d;
	fx.reserved = MovePresentation::RUBY;
	fx.frames = 2;
	fx.impact = 1;
	fx.count = 1;
	auto &cue = *const_cast<MoveCue *>(fx.cues());
	cue.end = 2;
	cue.tile = 63;
	auto &h = *const_cast<AttackTrack *>(fx.track());
	h = { 152, 8, 2, 33 };
	const unsigned size = 131104 + 20 + 16 + 16 + 40;
	assert(fx.valid(size) && fx.matches(33, false));
	assert(!fx.matches(33, true) && !fx.matches(34, false));
	assert(!fx.valid(size - 4) && !fx.valid(size + 4) && !fx.valid(32800));
	h.grid = 4;
	assert(!fx.valid(size));
	h.grid = 8;
	h.keys = 0xffffffff;
	assert(!fx.valid(size));
	h = { 762, 8, 2, 76 };
	assert(fx.valid(size) && fx.matches(76, false) && !fx.matches(76, true));
	h.sequence = 195;
	assert(fx.matches(76, true) && !fx.matches(76, false));
	cue.end = 1;
	assert(!fx.valid(size));
	cue.end = 2;
	for (unsigned mode = 0; mode <= 255; ++mode) {
		cue.rgb = 0x4d000027 | (mode << 16);
		assert(fx.valid(size) == (mode == 0 || (mode >= 1 && mode <= 5) || (mode >= 9 && mode <= 13)));
	}
	for (unsigned mode = 0; mode <= 255; ++mode) {
		cue.rgb = 0x4e000027 | (mode << 16);
		cue.count = 3;
		assert(cue.mesh_material() && cue.material() == mode && (cue.rgb & 65535) == 39);
		assert(cue.valid_material() == (mode >= 1 && mode <= 4));
		cue.count = 0;
		assert(!cue.valid_material());
	}
	cue.rgb = 0x4d0a0027;
	cue.count = 3;
	assert(!cue.valid_material());
	cue.count = 0;
	AttackSample sample = AttackSample::at(12.75f, 24);
	assert(sample.frame == 12 && sample.mix(-32, 32) == 16);
	assert(sample.rotation(6273, 10) > 6.28f && sample.rotation(10, 6273) < 0);
	assert(sample.tint(0x0000ff00, 0xff00ff00) == 0xbf00ff00);
	assert(AttackSample::at(24, 24).frame == 23 && AttackSample::at(24, 24).fraction == 0);
	assert(attack_hp_progress(.5f, 70, 45) == 0 && attack_hp_progress(.9f, 70, 45) == 1);
	assert(attack_hp_progress(.75f, 2, 1) == .5f);
	AttackHits hits = {};
	for (int i = 0; i < 7; ++i) {
		hits.record(40 - 2 * i);
	}
	assert(hits.count == 6 && hits.hp[5] == 30);
	// A camera-only page must carry no keys.
	fx.count = 0;
	*const_cast<AttackTrack *>(fx.track()) = { 269, 4, 0, 150 };
	assert(fx.valid(131136) && fx.matches(150, false));
	// Physical directory entries and their footers must agree, including
	// cases where the same move has four legal alternatives.
	unsigned cases = 0;
	for (unsigned serial = 1; serial <= 621; serial++) {
		for (unsigned seq = 1; seq <= 975; seq++) {
			if (!attack_variant(serial, seq)) {
				continue;
			}
			cases++;
			auto &track = *const_cast<AttackTrack *>(fx.track());
			track.serial = serial;
			track.sequence = seq;
			assert(fx.valid(131136) && fx.matches(serial, false, seq));
			assert(!fx.matches(serial, true, seq) && !fx.matches(serial, false));
			assert(!fx.matches(serial + 1, false, seq) && !fx.matches(serial, false, seq + 1));
		}
	}
	assert(cases == 25);
	const unsigned weather[] = { 0, 776, 773, 774, 775, 0 };
	for (int i = 0; i < 6; i++) {
		assert(elemental_sequence(311, weather_ball_type(i)) == weather[i]);
	}
	assert(elemental_sequence(546, 2) == 782 && elemental_sequence(546, 3) == 783);
	assert(elemental_sequence(546, 1) == 784 && elemental_sequence(546, 5) == 785);
	assert(!elemental_sequence(546, 12) && !elemental_sequence(311, 3));
	assert(!elemental_sequence(449, 1) && !weather_ball_type(-1));
	return 0;
}
