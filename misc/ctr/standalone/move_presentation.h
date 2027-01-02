/**************************************************************************/
/*  move_presentation.h                                                   */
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

#ifndef MOVE_PRESENTATION_H
#define MOVE_PRESENTATION_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <initializer_list>
static inline bool regular_move(int id, int routine) {
	return (id >= 0 && (id <= 621 || (id >= 659 && id <= 694) || (id >= 704 && id <= 718) || (id >= 720 && id <= 722))) && ((routine >= 0 && routine <= 411) || routine == 419);
}
// Use the same bound for page validation and the two DSP playback buffers.
static constexpr unsigned ATTACK_SAMPLE_LIMIT = 144000;
static constexpr unsigned ATTACK_SAMPLE_RATE = 12000;
// Optional resident battle rig descriptors. A pair references two mesh
// corners after skinning. A joint stores its normalized bind-space pivot.
struct AttackSocket {
	enum { MOUTH = 0x100,
		CONTACT = 0x200,
		JOINT = 0xffff };
	uint16_t first, second;
	float x, y, z;
	bool valid(unsigned vertices, unsigned bones) const {
		if (second == JOINT) {
			return first < bones && x >= -100000 && x <= 100000 && y >= -100000 && y <= 100000 && z >= -100000 && z <= 100000;
		}
		return first < vertices && second < vertices && first != second && x == 0 && y == 0 && z == 0;
	}
};
static_assert(sizeof(AttackSocket) == 16, "Attack socket layout");
struct MoveCue {
	uint16_t start, end, tile, role, first, count, group, scale;
	uint32_t rgb;
	// ORF1 keeps the original resource number in the low 16 bits.
	// 0x4d identifies a particle mode, 0x4e an animated mesh blend.
	// Keep the low word intact for the original bank number.
	bool mesh_material() const { return (rgb >> 24) == 0x4e; }
	unsigned material() const { return (rgb >> 24) == 0x4d || mesh_material() ? (rgb >> 16) & 255 : 0; }
	bool valid_material() const {
		unsigned mode = material();
		if (mesh_material()) {
			return count && mode >= 1 && mode <= 4;
		}
		return !mode || (!count && mode <= 13 && (mode & 7) >= 1 && (mode & 7) <= 5);
	}
};
struct MoveVertex {
	int8_t x, y, z;
	uint8_t u, v, pad[3];
};
// ORF1 appends camera samples, then one contiguous run per active cue.
// Position is in thousandths of a world unit, angles in milliradians.
// Scales and the user-to-target interpolation fraction use 12 fractional bits.
struct AttackTrack {
	uint32_t sequence, grid, keys, serial;
};
struct AttackView {
	int16_t x, y, focus, strength;
};
struct AttackKey {
	int16_t x, y, z, roll;
	uint16_t sx, sy, link, yaw;
	uint32_t rgba;
};
static_assert(sizeof(AttackTrack) == 16 && sizeof(AttackView) == 8 && sizeof(AttackKey) == 20, "ORF1 layout");
// A 30 Hz sample can land between two display refreshes. Interpolate
// continuous attributes only. The last sample never reads the next run.
struct AttackSample {
	unsigned frame;
	float fraction;

	static AttackSample at(float time, unsigned frames) {
		if (time <= 0) {
			return { 0, 0 };
		}
		if (time >= frames - 1) {
			return { frames - 1, 0 };
		}
		unsigned index = unsigned(time);
		return { index, time - index };
	}
	float mix(int a, int b) const { return a + fraction * (b - a); }
	float rotation(int a, int b) const {
		int delta = b - a;
		if (delta > 3142 || delta < -3142) {
			delta %= 6283;
			if (delta > 3142) {
				delta -= 6283;
			} else if (delta < -3142) {
				delta += 6283;
			}
		}
		return (a + fraction * delta) * .001f;
	}
	uint32_t tint(uint32_t a, uint32_t b) const {
		if (a == b || fraction == 0) {
			return a;
		}
		uint32_t color = 0;
		for (unsigned bit = 0; bit < 32; bit += 8) {
			color |= uint32_t(mix((a >> bit) & 255, (b >> bit) & 255) + .5f) << bit;
		}
		return color;
	}
};
// ORF2 stores independent births on the same 30 Hz timeline as the
// authored cue. Coordinates are start, halfway and end positions in
// 1/512 of an attack-local unit. No per-frame allocation or battle RNG.
struct ParticleBirth {
	int16_t born;
	uint8_t life, scale;
	int16_t path[3][3], roll;

	bool live(float frame) const { return frame >= born && frame < born + life; }
	float position(unsigned axis, float t) const {
		float a = path[0][axis], b = path[1][axis], c = path[2][axis];
		return (a + t * (c - a + (1.f - t) * (4 * b - 2 * (a + c)))) / 512.f;
	}
};
// ORF4 keeps the emitter's drag and force separate from each launch.
// All three vectors have already been rotated and scaled into cue space.
struct ParticleMotion {
	float drag, force[3];

	static bool bounded(float x) { return x >= -4096.f && x <= 4096.f; }
	bool valid(bool enabled) const {
		return drag >= 0 && drag <= 1 && bounded(force[0]) && bounded(force[1]) && bounded(force[2]) &&
				(enabled || (!drag && !force[0] && !force[1] && !force[2]));
	}
};
struct ParticleWeights {
	float speed, force;
};
// One scratch table per active emitter. All its particles share the same
// coefficients. Reconstruct only the ticks visited by this draw, so a
// seek, frame skip or second target never advances simulation state.
struct ParticleSteps {
	ParticleWeights ticks[256];
	unsigned last = 0;

	ParticleSteps() { ticks[0] = { 0, 0 }; }
	ParticleWeights at(float age, float drag) {
		// A live particle is strictly younger than its 8-bit lifetime.
		unsigned i = unsigned(age);
		float fraction = age - i;
		if (drag == 1.f) {
			return { age, i * (.5f * (i - 1.f) + fraction) };
		}
		while (last <= i) {
			const ParticleWeights prev = ticks[last];
			ticks[++last] = { 1.f + drag * prev.speed, prev.force + prev.speed };
		}
		const ParticleWeights a = ticks[i], b = ticks[i + 1];
		return { a.speed + fraction * (b.speed - a.speed), a.force + fraction * a.speed };
	}
};
struct ParticleLaunch {
	int16_t born;
	uint8_t life, scale;
	int16_t roll;
	uint16_t reserved;
	float origin[3], velocity[3];

	bool live(float frame) const { return frame >= born && frame < born + life; }
	bool valid() const {
		for (unsigned axis = 0; axis < 3; ++axis) {
			if (!ParticleMotion::bounded(origin[axis]) || !ParticleMotion::bounded(velocity[axis])) {
				return false;
			}
		}
		return !reserved;
	}
	float position(unsigned axis, ParticleWeights w, const ParticleMotion &motion) const {
		return origin[axis] + velocity[axis] * w.speed + motion.force[axis] * w.force;
	}
};
static_assert(sizeof(ParticleMotion) == 16 && sizeof(ParticleLaunch) == 32, "ORF4 motion layout");

// Launches are sorted by birth. Once a launch expires it cannot return
// until a rewind. Keep original indices for random sampling and anchors.
struct ParticleWindow {
	uint16_t first = 0, end = 0;
	int16_t tick = -1;
	bool ordered = true;

	template <typename Particle>
	void seek(const Particle *particles, unsigned count, int now) {
		if (tick == now) {
			return;
		}
		if (now < tick) {
			*this = {};
		}
		tick = now;
		auto expiry = [&](unsigned j) { return particles[j].born + particles[j].life; };
		while (end < count && particles[end].born <= now) {
			// Custom emitters can mix lifetimes. A younger particle may
			// disappear before an older one, leaving a hole in the range.
			if (end && expiry(end) < expiry(end - 1)) {
				ordered = false;
			}
			++end;
		}
		while (first < end && expiry(first) <= now) {
			++first;
		}
	}
};

// ORF9 rotates the position around a unit axis before each translation.
// Roll around a sprite's own center is a separate operation.
struct ParticleOrbit {
	float x, y, z, rate;

	bool valid() const {
		const float length2 = x * x + y * y + z * z;
		return rate ? rate >= -8 && rate <= 8 && fabsf(length2 - 1) <= .0001f : !x && !y && !z;
	}
};
static_assert(sizeof(ParticleOrbit) == 16, "ORF9 orbit layout");

struct ParticleVector {
	float x, y, z;
	// In camera space, a positive z component points toward the eye.
	// Differentiate (x / depth, y / depth) without dividing near the camera.
	bool alignment(ParticleVector center, float depth, bool vertical, float &ca, float &sa) const {
		const float u = x * depth + center.x * z;
		const float v = y * depth + center.y * z;
		const float length2 = u * u + v * v;
		if (length2 <= 1e-12f + 1e-8f * z * z * depth * depth) {
			return false; // Stationary or head-on. Retain the authored sprite roll.
		}
		const float inv = 1.f / sqrtf(length2);
		ca = (vertical ? v : u) * inv;
		sa = (vertical ? -u : v) * inv;
		return true;
	}

	static ParticleVector velocity(const ParticleLaunch &b, const ParticleMotion &m, ParticleWeights w) {
		// 1 + (drag - 1) * sum(drag^k) gives the remaining launch speed.
		float scale = 1 + (m.drag - 1) * w.speed;
		auto component = [&](unsigned i) { return b.velocity[i] * scale + m.force[i] * w.speed; };
		return { component(0), component(1), component(2) };
	}
};

// A shared recurrence avoids replaying every tick for every sprite.
// On the plane normal to the axis, each coefficient has a cosine and
// sine part. Parallel motion uses the ordinary ParticleSteps weights.
struct ParticleOrbitSteps {
	struct Pair {
		float c, s;
		Pair advance(Pair turn, float drift) const {
			return { c * turn.c - s * turn.s + drift, c * turn.s + s * turn.c };
		}
		Pair mix(Pair b, float fraction) const {
			return { c + fraction * (b.c - c), s + fraction * (b.s - s) };
		}
	};
	struct Step {
		Pair start, speed, force;
	};
	Step ticks[256];
	Pair turn;
	float decay, sum;
	unsigned last;

	void reset(float rate) {
		last = 0;
		ticks[0] = { { 1, 0 }, {}, {} };
		turn = { cosf(rate), sinf(rate) };
		decay = 1;
		sum = 0;
	}
	ParticleVector position(float age, const ParticleOrbit &axis, const ParticleLaunch &b,
			const ParticleMotion &m, ParticleWeights w) {
		unsigned tick = unsigned(age);
		while (last <= tick) {
			const Step &p = ticks[last];
			ticks[++last] = { p.start.advance(turn, 0), p.speed.advance(turn, decay), p.force.advance(turn, sum) };
			sum += decay;
			decay *= m.drag;
		}
		const Step &a = ticks[tick], &next = ticks[tick + 1];
		const float fraction = age - tick;
		const Pair start = a.start.mix(next.start, fraction);
		const Pair speed = a.speed.mix(next.speed, fraction);
		const Pair force = a.force.mix(next.force, fraction);
		// Rodrigues' formula applied to the three weighted inputs.
		float c[3], s[3], along = 0;
		const float normal[] = { axis.x, axis.y, axis.z };
		for (unsigned i = 0; i < 3; ++i) {
			c[i] = start.c * b.origin[i] + speed.c * b.velocity[i] + force.c * m.force[i];
			s[i] = start.s * b.origin[i] + speed.s * b.velocity[i] + force.s * m.force[i];
			along += normal[i] * (b.position(i, w, m) - c[i]);
		}
		return { c[0] + along * axis.x + axis.y * s[2] - axis.z * s[1],
			c[1] + along * axis.y + axis.z * s[0] - axis.x * s[2],
			c[2] + along * axis.z + axis.x * s[1] - axis.y * s[0] };
	}
};

// ORF8 keeps one record for each sprite cue with authored roll or spin.
// Rates are radians per source tick. Variable tracks store the unwrapped
// angle after each tick, so a skipped frame never skips a rotation.
struct ParticleRotation {
	enum { FIXED,
		CHOICE,
		FRAME,
		CYCLE,
		LIFE };
	uint16_t cue;
	uint8_t count, mode;
	float angle, spread;

	const float *values() const { return reinterpret_cast<const float *>(this + 1); }
	bool valid(unsigned index, unsigned available) const {
		return valid_track(index, available, values());
	}
	bool valid_track(unsigned index, unsigned available, const float *track) const {
		if (cue != index || !count || count > available || mode > LIFE ||
				(mode == FIXED && count != 1) || (mode == CHOICE && (count < 2 || count > 128)) ||
				!(angle >= -8 && angle <= 8 && spread >= 0 && spread <= 1)) {
			return false;
		}
		float prior = 0;
		for (unsigned i = 0; i < count; ++i) {
			float value = track[i], delta = value - prior;
			if (!(delta >= -8.001f && delta <= 8.001f)) {
				return false;
			}
			if (mode >= FRAME) {
				prior = value;
			}
		}
		return true;
	}
	float rotation(float age, unsigned launch) const {
		return sample(age, launch, values(), 0);
	}
	float sample(float age, unsigned launch, const float *v, uint32_t salt) const {
		// Separate bits for the starting angle and the per-launch rate.
		// Neither the animation clock nor battle RNG affects these draws.
		uint32_t bits = (launch + 1) * 0x9e3779b9u;
		bits ^= bits >> 16;
		bits *= 0x85ebca6bu;
		bits ^= bits >> 13;
		// Choose one XYZ rate vector. Vary each starting angle independently.
		const uint32_t seed = salt ? (bits ^ salt) * salt + (bits >> 16) : bits;
		const float jitter = float(seed & 65535u) * (1.f / 32768.f) - 1.f;
		const float initial = angle * (1.f + jitter * spread);
		if (age <= 0) {
			return initial;
		}
		if (mode <= CHOICE) {
			unsigned row = mode == FIXED ? 0 : ((bits >> 16) * count) >> 16;
			return initial + age * v[row];
		}
		if (age >= count) {
			return initial + v[count - 1];
		}
		unsigned i = unsigned(age);
		float prior = i ? v[i - 1] : 0;
		return initial + prior + (age - i) * (v[i] - prior);
	}
};
static_assert(sizeof(ParticleRotation) == 12, "ORF8 rotation header");

// A plain sprite has four unique corners. Rebase each draw on the
// first vertex of its batch, even when the scene stream exceeds 64K.
struct ParticleQuads {
	static constexpr int COUNT = 2048;
	uint16_t indices[COUNT * 6];

	void init() {
		for (int i = 0; i < COUNT; ++i) {
			uint16_t *q = indices + i * 6;
			q[0] = q[3] = i * 4;
			q[1] = i * 4 + 1;
			q[2] = q[4] = i * 4 + 2;
			q[5] = i * 4 + 3;
		}
	}

	static int batch(int vertices) {
		return vertices > COUNT * 4 ? COUNT : vertices / 4;
	}
};
static_assert(ParticleQuads::COUNT * 4 <= 65536, "Particle index overflow");

// A fixed random starting angle can persist for dozens of frames.
// Index by launch for locality, but compare the final angle so a new
// page, an animated emitter or a collision cannot reuse the wrong axes.
struct ParticleRollCache {
	static constexpr unsigned SLOTS = 2048;
	struct Entry {
		float angle, cosine, sine;
	};
	Entry entries[SLOTS] = {};

	void sample(unsigned launch, float angle, float &cosine, float &sine) {
		if (angle == 0.f) {
			cosine = 1.f;
			sine = 0.f;
			return;
		}
		Entry &entry = entries[launch % SLOTS];
		if (entry.angle != angle) {
			entry = { angle, cosf(angle), sinf(angle) };
		}
		cosine = entry.cosine;
		sine = entry.sine;
	}
};

// Axes of the local frame after X, Y and Z rotations, matching the converter.
struct ParticleFrame {
	ParticleVector right, up, forward;

	static ParticleFrame rotation(ParticleVector angles) {
		float sx = sinf(angles.x), cx = cosf(angles.x);
		float sy = sinf(angles.y), cy = cosf(angles.y);
		float sz = sinf(angles.z), cz = cosf(angles.z);
		return { { cz * cy, sz * cy, -sy },
			{ cz * sy * sx - sz * cx, sz * sy * sx + cz * cx, cy * sx },
			{ cz * sy * cx + sz * sx, sz * sy * cx - cz * sx, cy * cx } };
	}
	ParticleVector apply(ParticleVector p) const {
		return { right.x * p.x + up.x * p.y + forward.x * p.z,
			right.y * p.x + up.y * p.y + forward.y * p.z,
			right.z * p.x + up.z * p.y + forward.z * p.z };
	}
	ParticleVector inverse(ParticleVector p) const {
		auto dot = [&](ParticleVector v) { return v.x * p.x + v.y * p.y + v.z * p.z; };
		return { dot(right), dot(up), dot(forward) };
	}
};

// A rolled sprite is symmetric about its center. Project two offsets
// and negate them for the opposite corners, before adding the center.
// Keep the original addition order so clipping and depth stay stable.
struct ParticleDiagonals {
	ParticleVector offset[2];

	ParticleDiagonals(float rx, float ry, float ca, float sa) {
		float xc = rx * ca, xs = rx * sa, yc = ry * ca, ys = ry * sa;
		offset[0] = { ys - xc, -xs - yc, 0 };
		offset[1] = { xc + ys, xs - yc, 0 };
	}

	template <typename Point>
	void billboard(Point (&out)[4], Point center, float right, float sn, float elevation, float cs, float bias) const {
		float bx = sn * cs * bias, by = elevation * bias, bz = right * cs * bias;
		for (unsigned n = 0; n < 2; ++n) {
			float x = offset[n].x, y = offset[n].y;
			float xx = right * x, zx = sn * x;
			float xy = sn * elevation * y, yy = cs * y, zy = right * elevation * y;
			out[n] = { center.x + xx - xy + bx, center.y + yy + by, center.z - zx - zy + bz };
			out[n + 2] = { center.x - xx + xy + bx, center.y - yy + by, center.z + zx + zy + bz };
		}
	}

	template <typename Point>
	void tilted(Point (&out)[4], Point center, const ParticleFrame &plane, const ParticleFrame &instance, float sn, float cs) const {
		for (unsigned n = 0; n < 2; ++n) {
			ParticleVector d = instance.apply(plane.apply(offset[n]));
			float xx = cs * d.x, xz = sn * d.z, zx = sn * d.x, zz = cs * d.z;
			out[n] = { center.x + xx + xz, center.y + d.y, center.z - zx + zz };
			out[n + 2] = { center.x - xx - xz, center.y - d.y, center.z + zx - zz };
		}
	}
};

// ORFA appends pitch and yaw tracks and optional XYZ instance scales.
// The two angle tracks share a particle clock. Scale uses the cue clock.
struct ParticlePose {
	uint16_t cue;
	uint8_t count, mode;
	float angle[2], spread[2];
	ParticleVector instance, base_scale;
	uint32_t scales;

	const float *rates() const { return reinterpret_cast<const float *>(this + 1); }
	const ParticleVector *rows() const { return reinterpret_cast<const ParticleVector *>(rates() + count * 2); }
	unsigned bytes() const { return sizeof(*this) + 8 * count + sizeof(ParticleVector) * scales; }
	ParticleRotation track(unsigned i) const { return { cue, count, mode, angle[i], spread[i] }; }
	bool valid(unsigned index, unsigned length, unsigned available) const {
		if (cue != index || (!count && (!scales || mode || angle[0] || angle[1] || spread[0] || spread[1]))) {
			return false;
		}
		if (scales > available / sizeof(ParticleVector) || (scales > 1 && scales != length)) {
			return false;
		}
		if (available < bytes() || !(fabsf(instance.x) <= 16 && fabsf(instance.y) <= 16 && fabsf(instance.z) <= 16)) {
			return false;
		}
		for (float s : { base_scale.x, base_scale.y, base_scale.z }) {
			if (!(s >= .01f && s <= 12)) {
				return false;
			}
		}
		for (unsigned i = 0; count && i < 2; ++i) {
			if (!track(i).valid_track(index, count, rates() + i * count)) {
				return false;
			}
		}
		for (unsigned i = 0; i < scales; ++i) {
			ParticleVector v = rows()[i];
			if (!(fabsf(v.x) <= 128 && fabsf(v.y) <= 128 && fabsf(v.z) <= 128)) {
				return false;
			}
		}
		return true;
	}
	ParticleFrame plane(float age, unsigned launch) const {
		float pitch = track(0).sample(age, launch, rates(), 0x68bc21ebu);
		float yaw = track(1).sample(age, launch, rates() + count, 0x02e5be93u);
		// Particle axes are local. In particular, turning around local Y
		// must still change the normal of a plane pitched by 90 degrees.
		float sx = sinf(pitch), cx = cosf(pitch);
		float sy = sinf(yaw), cy = cosf(yaw);
		return { { cy, sx * sy, -cx * sy },
			{ 0, cx, sx },
			{ sy, -sx * cy, cx * cy } };
	}
	ParticleVector scale_at(float time) const {
		const AttackSample t = AttackSample::at(time, scales);
		ParticleVector a = rows()[t.frame];
		if (!t.fraction) {
			return a;
		}
		ParticleVector b = rows()[t.frame + 1];
		return { a.x + t.fraction * (b.x - a.x), a.y + t.fraction * (b.y - a.y), a.z + t.fraction * (b.z - a.z) };
	}
	ParticleVector unscale(const ParticleFrame &frame, const float *v) const {
		ParticleVector p = frame.inverse({ v[0], v[1], v[2] });
		return { p.x / base_scale.x, p.y / base_scale.y, p.z / base_scale.z };
	}
	ParticleVector transform(const ParticleFrame &frame, ParticleVector p, float time) const {
		ParticleVector s = scale_at(time);
		return frame.apply({ p.x * s.x, p.y * s.y, p.z * s.z });
	}
};
static_assert(sizeof(ParticlePose) == 48 && sizeof(ParticleVector) == 12, "ORFA particle pose layout");

struct ParticleRun {
	uint16_t first, count;
	uint8_t alpha[8], sx[8], sy[8];
	union {
		int16_t spin;
		uint16_t turn_offset; // 32-bit words from the first launch on rotating cues.
	};
	enum { ATTACHED = 1,
		FIELD = 2,
		DIMENSIONS = 4,
		ROTATING = 8,
		VELOCITY = 16,
		DISPLACEMENT = 32 };
	uint16_t enabled;

	bool field() const { return enabled & FIELD; }
	bool sized() const { return enabled & DIMENSIONS; }
	bool rotating() const { return enabled & ROTATING; }
	unsigned facing() const { return enabled & (VELOCITY | DISPLACEMENT); }
	const ParticleRotation *turn(const ParticleLaunch *base) const {
		return reinterpret_cast<const ParticleRotation *>(reinterpret_cast<const uint8_t *>(base) + 4u * turn_offset);
	}
	bool valid_mode(bool dimensions, bool rotation = false, bool paths = false) const {
		unsigned mode = dimensions ? enabled & ~DIMENSIONS : enabled;
		if (rotation && sized() && count) {
			mode &= ~ROTATING;
			if (paths && (facing() == VELOCITY || facing() == DISPLACEMENT)) {
				mode &= ~facing();
			}
		}
		return mode == ATTACHED || mode == FIELD;
	}

	// ORF5 stores signed full extents in Q10. One launch multiplier
	// (Q7) and one life curve (scaled by 32) turn them into half extents.
	static float radius(AttackSample sample, uint16_t first, uint16_t second, unsigned scale, float curve) {
		return sample.mix(int16_t(first), int16_t(second)) * scale * curve * (0.5f / (1024.f * 128.f * 32.f));
	}

	static float near_opacity(float depth, float plane) {
		if (depth <= plane) {
			return 0.f;
		}
		if (depth >= plane * 2.f) {
			return 1.f;
		}
		float t = (depth - plane) / plane;
		return t * t * (3.f - 2.f * t);
	}

	static float sample(const uint8_t *curve, float t) {
		float x = t * 7.f;
		unsigned i = x < 0 ? 0 : x >= 7 ? 6
										: unsigned(x);
		return curve[i] + (curve[i + 1] - curve[i]) * (x - i);
	}
};
static_assert(sizeof(ParticleRun) == 32 && sizeof(ParticleBirth) == 24, "ORF2 layout");

// ORF3 inserts the native piecewise functions between the run directory
// and the unchanged births. Each channel has a start, plateau, two slopes
// and a final intercept. No division is needed for zero-duration segments.
template <unsigned Channels>
struct ParticleCurve {
	float rise_end, fall_start;
	struct Channel {
		float start, plateau, rise, fall, intercept;

		bool valid() const {
			for (float value : { start, plateau, rise, fall, intercept }) {
				if (!(value >= -1024.f && value <= 1024.f)) {
					return false;
				}
			}
			return true;
		}
	} values[Channels];

	bool valid() const {
		if (!(0 <= rise_end && rise_end <= fall_start && fall_start <= 1)) {
			return false;
		}
		for (const Channel &v : values) {
			if (!v.valid()) {
				return false;
			}
		}
		return true;
	}
	float sample(float phase, unsigned channel = 0) const {
		const Channel &v = values[channel];
		if (phase < rise_end) {
			return v.start + phase * v.rise;
		}
		return phase < fall_start ? v.plateau : v.intercept + phase * v.fall;
	}
};

// ORF6 places variable-length XY tracks after all launches. The offset
// is relative to the first launch and never a pointer into another page.
struct ParticleSize {
	float x, y;
	bool valid() const { return x >= 0 && x <= 64 && y >= 0 && y <= 64; }
};

// Shared by ORF6 size tracks and ORF7 opacity and RGB tracks.
// A per-launch palette selection must stay stable between draw calls.
// Derive it from the launch index without advancing the battle RNG.
struct ParticleClock {
	enum : uint32_t { LIFE = 0,
		AGE = 128,
		PALETTE = 255 };
	static float row(unsigned clock, unsigned count, float age, float phase, unsigned launch) {
		if (clock == AGE) {
			return age;
		}
		if (clock == LIFE) {
			return phase * (count - 1);
		}
		if (clock > AGE) {
			uint32_t pick = (launch + 1) * 2654435769u;
			pick ^= pick >> 16;
			if (clock == PALETTE) {
				return float(pick % count);
			}
			clock -= AGE;
			age += float(pick % clock);
		}
		return (fmodf(age, float(clock)) / float(clock)) * (count - 1);
	}
};

// ORFB uses the particle clock for discrete atlas cells and the cue
// clock for emitter orientation. Times are relative to the cue start.
struct EmitterAngle {
	int16_t start, end;
	ParticleVector goal;
};

struct ParticleCycle {
	uint16_t cue;
	uint8_t count, clock, cells, keys;
	uint16_t first;
	const uint8_t *rows() const { return reinterpret_cast<const uint8_t *>(this + 1); }
	unsigned padded() const { return (count + 3u) & ~3u; }
	const ParticleVector *base() const { return reinterpret_cast<const ParticleVector *>(rows() + padded()); }
	const EmitterAngle *angles() const { return reinterpret_cast<const EmitterAngle *>(base() + 1); }
	unsigned bytes() const { return sizeof(*this) + padded() + (keys ? sizeof(ParticleVector) + keys * sizeof(EmitterAngle) : 0); }
	bool valid(unsigned index, unsigned tiles, unsigned available) const {
		if (cue != index || (!count && !keys) || count > 128 || keys > 32 || bytes() > available) {
			return false;
		}
		if (count) {
			if ((cells != 2 && cells != 4 && cells != 8) || first + cells > tiles || (count == 1 && clock != ParticleClock::AGE)) {
				return false;
			}
			for (unsigned j = 0; j < padded(); ++j) {
				if (j < count ? rows()[j] >= cells : rows()[j] != 0) {
					return false;
				}
			}
		} else if (clock || cells || first) {
			return false;
		}
		auto bounded = [](ParticleVector v) { return fabsf(v.x) <= 64 && fabsf(v.y) <= 64 && fabsf(v.z) <= 64; };
		if (keys && !bounded(*base())) {
			return false;
		}
		int previous = -360;
		for (unsigned j = 0; j < keys; ++j) {
			const EmitterAngle &k = angles()[j];
			if (k.start < previous || k.end < k.start || k.end > 360 || !bounded(k.goal)) {
				return false;
			}
			previous = k.start;
		}
		return true;
	}
	bool per_launch() const { return clock > ParticleClock::AGE; }
	unsigned tile(float age, unsigned life, unsigned launch) const {
		// Multiply first to keep exact lifetime boundaries on their tick.
		float t = clock == ParticleClock::LIFE ? age * (count - 1) / life : ParticleClock::row(clock, count, age, 0, launch);
		unsigned row = t <= 0 ? 0 : t >= count ? count - 1
											   : unsigned(t);
		return first + rows()[row];
	}
	ParticleVector orientation(float time) const {
		ParticleVector value = {};
		for (unsigned j = 0; j < keys; ++j) {
			const EmitterAngle &k = angles()[j];
			if (time < k.start) {
				break;
			}
			// A later command interrupts a ramp at the value reached on
			// that tick. Do not wrap multi-turn angles to the shortest arc.
			float tick = j + 1 < keys ? fminf(time, angles()[j + 1].start) : time;
			if (tick >= k.end) {
				value = k.goal;
			} else {
				float u = (tick - k.start) / (k.end - k.start);
				value.x += u * (k.goal.x - value.x);
				value.y += u * (k.goal.y - value.y);
				value.z += u * (k.goal.z - value.z);
			}
		}
		return value;
	}
};
static_assert(sizeof(EmitterAngle) == 16 && sizeof(ParticleCycle) == 8, "ORFB sheet and orientation layout");

// ORFC samples texture coordinates on particle time. Offsets are in
// units of the unscaled sprite. The texture pivot is the cell center.
struct ParticleUVFrame {
	float x, y, sx, sy, angle;
	struct Vertex {
		float x, y, u, v;
	};
	// Clip in texture space and interpolate the matching point on the
	// original quad. A clipped convex quad has at most eight vertices.
	static unsigned clip(const Vertex *in, unsigned count, Vertex *out, bool vertical, float edge, float sign) {
		if (!count) {
			return 0;
		}
		unsigned n = 0;
		Vertex a = in[count - 1];
		float da = sign * ((vertical ? a.v : a.u) - edge);
		for (unsigned j = 0; j < count; ++j) {
			Vertex b = in[j];
			float db = sign * ((vertical ? b.v : b.u) - edge);
			if ((da < 0 && db > 0) || (da > 0 && db < 0)) {
				float t = da / (da - db);
				out[n++] = { a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), vertical ? a.u + t * (b.u - a.u) : edge, vertical ? edge : a.v + t * (b.v - a.v) };
			}
			if (db >= 0) {
				out[n++] = b;
			}
			a = b;
			da = db;
		}
		return n;
	}
	template <class Draw>
	void polygons(bool flip_x, bool flip_y, bool scroll, Draw draw) const {
		const float c = cosf(angle), s = sinf(angle);
		float u0 = .5f - sx * x, v0 = .5f + sy * y;
		// A scrolling sprite can cross a repeat boundary. Wrap locally,
		// since wrapping the entire atlas would expose unrelated tiles.
		if (scroll) {
			u0 -= floorf(u0);
			v0 -= floorf(v0);
		}
		Vertex quad[4];
		float left = u0, right = u0, low = v0, high = v0;
		for (int n = 0; n < 4; ++n) {
			float px = n == 1 || n == 2 ? 1.f : 0.f, py = n >= 2 ? 1.f : 0.f;
			float a = (px - .5f) * (flip_x ? -1.f : 1.f);
			float b = (py - .5f) * (flip_y ? -1.f : 1.f);
			float u = u0 + sx * (c * a + s * b);
			float v = v0 + sy * (c * b - s * a);
			quad[n] = { px, py, u, v };
			left = fminf(left, u);
			right = fmaxf(right, u);
			low = fminf(low, v);
			high = fmaxf(high, v);
		}
		if (left >= 0 && right <= 1 && low >= 0 && high <= 1) {
			draw(quad, 4);
			return;
		}
		// The scrolling tracks span at most two cells on either axis.
		// Rotated cutouts stay within the original sprite's footprint.
		const int first_x = scroll && left < 0 ? -1 : 0;
		const int first_y = scroll && low < 0 ? -1 : 0;
		const int last_x = scroll && right > 1 ? 1 : 0;
		const int last_y = scroll && high > 1 ? 1 : 0;
		for (int j = first_y; j <= last_y; ++j) {
			for (int i = first_x; i <= last_x; ++i) {
				Vertex a[8], b[8];
				unsigned n = clip(quad, 4, a, false, i, 1);
				n = clip(a, n, b, false, i + 1, -1);
				n = clip(b, n, a, true, j, 1);
				n = clip(a, n, b, true, j + 1, -1);
				if (n < 3) {
					continue;
				}
				for (unsigned k = 0; k < n; ++k) {
					b[k].u = fminf(1, fmaxf(0, b[k].u - i));
					b[k].v = fminf(1, fmaxf(0, b[k].v - j));
				}
				draw(b, n);
			}
		}
	}
};

struct ParticleUV {
	struct Track {
		uint8_t count, clock;
	};
	uint16_t cue;
	Track offset, scale, angle;
	float initial[5];
	const float *rows() const { return reinterpret_cast<const float *>(this + 1); }
	unsigned samples() const { return 2u * (offset.count + scale.count) + angle.count; }
	unsigned bytes() const { return sizeof(*this) + sizeof(float) * samples(); }
	bool valid(unsigned index, unsigned available) const {
		if (cue != index || !samples() || bytes() > available) {
			return false;
		}
		for (Track track : { offset, scale, angle }) {
			if (track.count > 128 || (!track.count && track.clock)) {
				return false;
			}
		}
		for (float value : initial) {
			if (!(fabsf(value) <= 16)) {
				return false;
			}
		}
		for (unsigned i = 0; i < samples(); ++i) {
			if (!(fabsf(rows()[i]) <= 16)) {
				return false;
			}
		}
		return true;
	}
	ParticleUVFrame sample(float age, unsigned life, unsigned launch) const {
		const float *p = rows();
		auto read = [&](Track track, float &a, float *b) {
			if (!track.count) {
				return;
			}
			const unsigned width = b ? 2 : 1;
			const float t = ParticleClock::row(track.clock, track.count, age, age / life, launch);
			const float row = fmaxf(0, fminf(track.count - 1, t));
			const unsigned i = unsigned(row);
			const unsigned k = i + 1 < track.count ? i + 1 : i;
			auto value = [&](unsigned axis) {
				float first = p[i * width + axis];
				return first + (row - i) * (p[k * width + axis] - first);
			};
			a = value(0);
			if (b) {
				*b = value(1);
			}
			p += track.count * width;
		};
		ParticleUVFrame frame = { initial[0], initial[1], initial[2], initial[3], initial[4] };
		read(offset, frame.x, &frame.y);
		read(scale, frame.sx, &frame.sy);
		read(angle, frame.angle, nullptr);
		return frame;
	}
};
static_assert(sizeof(ParticleUV) == 28, "ORFC texture transform layout");

struct ParticleSizeTrack {
	enum : uint32_t { LIFE = ParticleClock::LIFE,
		AGE = ParticleClock::AGE };
	uint32_t offset, count, clock;
	bool valid() const { return count >= 2 && count <= 64 && clock <= AGE; }
	const ParticleSize *data(const ParticleLaunch *base) const {
		return reinterpret_cast<const ParticleSize *>(reinterpret_cast<const uint8_t *>(base) + offset);
	}
	ParticleSize sample(const ParticleLaunch *base, float age, float phase) const {
		const ParticleSize *keys = data(base);
		const float t = ParticleClock::row(clock, count, age, phase, 0);
		if (t <= 0) {
			return keys[0];
		}
		if (t >= count - 1) {
			return keys[count - 1];
		}
		unsigned i = unsigned(t);
		const ParticleSize &a = keys[i], &b = keys[i + 1];
		return { a.x + (b.x - a.x) * (t - i), a.y + (b.y - a.y) * (t - i) };
	}
};
static_assert(sizeof(ParticleSize) == 8, "ORF6 size sample layout");

// ORF7 stores original float samples after the optional ORF6 size rows.
// Descriptors reuse the space of the corresponding piecewise curve.
template <unsigned Channels>
struct ParticlePaintTrack {
	uint32_t offset, count, clock;
	bool valid() const {
		return count >= 2 && count <= 128 && clock <= (Channels == 3 ? ParticleClock::PALETTE : ParticleClock::AGE);
	}
	const float *data(const ParticleLaunch *base) const {
		return reinterpret_cast<const float *>(reinterpret_cast<const uint8_t *>(base) + offset);
	}
	bool consume(const ParticleLaunch *base, unsigned &at, unsigned bytes) const {
		const unsigned values = count * Channels;
		if (offset != at || at > bytes || values > (bytes - at) / sizeof(float)) {
			return false;
		}
		const float *v = data(base);
		for (unsigned j = 0; j < values; ++j) {
			if (!(v[j] >= 0 && v[j] <= 2)) {
				return false;
			}
		}
		at += values * sizeof(float);
		return true;
	}
	float position(float age, float phase, unsigned launch) const {
		return ParticleClock::row(clock, count, age, phase, launch);
	}
	float sample(const ParticleLaunch *base, float t, unsigned channel = 0) const {
		const float *v = data(base) + channel;
		if (t <= 0) {
			return v[0];
		}
		if (t >= count - 1) {
			return v[(count - 1) * Channels];
		}
		unsigned i = unsigned(t);
		v += i * Channels;
		return v[0] + (v[Channels] - v[0]) * (t - i);
	}
};

struct ParticleCurves {
	enum { ALPHA = 1,
		SIZE = 2,
		COLOR = 4,
		SAMPLED_SIZE = 8,
		SAMPLED_ALPHA = 16,
		SAMPLED_RGB = 32,
		PAINT = SAMPLED_ALPHA | SAMPLED_RGB };
	uint32_t mask;
	union {
		ParticleCurve<1> opacity;
		ParticlePaintTrack<1> fade;
	};
	union {
		ParticleCurve<2> size;
		ParticleSizeTrack series;
	};
	union {
		ParticleCurve<3> color;
		ParticlePaintTrack<3> rgb;
	};

	bool valid() const {
		if (mask > 63 || (mask & SAMPLED_ALPHA ? (mask & ALPHA) || !fade.valid() : !opacity.valid()) ||
				(mask & SAMPLED_RGB ? (mask & COLOR) || !rgb.valid() : !color.valid())) {
			return false;
		}
		return mask & SAMPLED_SIZE ? !(mask & SIZE) && series.valid() : size.valid();
	}
	static float clamp_channel(float value) {
		return value <= 0 ? 0 : value >= 1 ? 1
										   : value;
	}
	float sampled_opacity(const ParticleLaunch *base, float age, float phase) const {
		return clamp_channel(fade.sample(base, fade.position(age, phase, 0)));
	}
	uint32_t sampled_tint(uint32_t rgba, const ParticleLaunch *base, float age, float phase, unsigned launch) const {
		const float t = rgb.position(age, phase, launch);
		uint32_t result = 0;
		for (unsigned ch = 0; ch < 3; ++ch) {
			result = (result << 8) | unsigned(255.f * clamp_channel(rgb.sample(base, t, ch)) + .5f);
		}
		return (rgba & 0xff000000u) | result;
	}
	// A keyed color replaces the clustered RGB approximation. The original
	// cue still controls its overall fade. Static tints survive unchanged.
	uint32_t tint(uint32_t rgba, float phase) const {
		if (!(mask & COLOR)) {
			return rgba;
		}
		uint32_t rgb = 0;
		for (unsigned ch = 0; ch < 3; ++ch) {
			rgb = (rgb << 8) | unsigned(255.f * clamp_channel(color.sample(phase, ch)) + .5f);
		}
		return (rgba & 0xff000000u) | rgb;
	}
};
static_assert(sizeof(ParticleCurves) == 148, "ORF3 curve layout");

// Consecutive launches in a burst often share both clocks. Keep just
// the last envelope, local to this emitter and this draw. Per-launch
// palette, orientation, scale and motion remain independent.
struct ParticleEnvelope {
	int born = 0;
	unsigned life = 0;
	float age, phase, width, height;
	uint32_t rgba;
	unsigned alpha;

	bool matches(int birth, unsigned lifetime) const {
		return life == lifetime && born == birth;
	}
	void update(int birth, unsigned lifetime, float time, uint32_t tint, const ParticleRun &run,
			const ParticleCurves *curves, const ParticleLaunch *launches) {
		born = birth;
		life = lifetime;
		age = time - born;
		phase = age / life;
		// Legacy one-frame envelopes use the midpoint. Sampled tracks have their own clocks.
		const float t = life == 1 ? .5f : phase;
		const unsigned mask = curves ? curves->mask : 0;
		const float opacity = mask & ParticleCurves::SAMPLED_ALPHA ? 255.f * curves->sampled_opacity(launches, age, phase)
				: mask & ParticleCurves::ALPHA					   ? 255.f * ParticleCurves::clamp_channel(curves->opacity.sample(t))
																   : ParticleRun::sample(run.alpha, t);
		if (mask & ParticleCurves::SAMPLED_SIZE) {
			const ParticleSize size = curves->series.sample(launches, age, phase);
			width = 32.f * size.x;
			height = 32.f * size.y;
		} else if (mask & ParticleCurves::SIZE) {
			width = 32.f * curves->size.sample(t, 0);
			height = 32.f * curves->size.sample(t, 1);
		} else {
			width = ParticleRun::sample(run.sx, t);
			height = ParticleRun::sample(run.sy, t);
		}
		rgba = mask & ParticleCurves::COLOR ? curves->tint(tint, t) : tint;
		alpha = unsigned(((rgba >> 24) * opacity) / 255.f + .5f);
	}
};

// Sample the history of a travelling sprite on the same 30 Hz clock
// as its head. The packed group gives density and lifetime. Spread at
// most seven samples over the visible run to keep the same vertex budget.
struct AttackTrail {
	unsigned count;
	float spacing;

	static AttackTrail for_cue(const MoveCue &cue) {
		if (cue.role != 3 || cue.count || cue.scale == 256 || cue.start >= cue.end) {
			return { 1, 0 };
		}
		unsigned density = cue.group & 255, life = cue.group >> 8;
		unsigned duration = cue.end - cue.start;
		unsigned window = life < duration ? life : duration;
		unsigned samples = density * window;
		if (samples < 2) {
			return { 1, 0 };
		}
		if (samples > 7) {
			samples = 7;
		}
		return { samples, float(window) / samples };
	}

	bool sample(AttackSample now, const MoveCue &cue, unsigned index, AttackSample &out) const {
		if (index >= count || now.frame < cue.start || now.frame >= cue.end) {
			return false;
		}
		float time = now.frame - cue.start + now.fraction - index * spacing;
		if (time < 0) {
			return false;
		}
		out = AttackSample::at(time, cue.end - cue.start);
		return true;
	}
};
// The simulation resolves a whole action before presenting it. Preserve
// the individual HP endpoints, including hits absorbed by a substitute.
struct AttackHits {
	int count;
	int hp[6];
	void record(int value) {
		if (count < 6) {
			hp[count++] = value;
		}
	}
};
static inline float attack_hp_progress(float progress, unsigned frames, unsigned impact) {
	float elapsed = progress * frames - impact;
	float duration = frames - impact < 12 ? float(frames - impact) : 12.f;
	return elapsed <= 0 ? 0 : elapsed >= duration ? 1
												  : elapsed / duration;
}
// Keep the conditional page directory in sync with move_profiles.gd.
// A page for one move must never be reachable through another move.
static inline bool attack_variant(unsigned serial, unsigned sequence) {
	switch (serial) {
		case 117:
			return sequence == 764;
		case 120:
			return sequence == 109;
		case 153:
			return sequence == 767;
		case 174:
			return sequence == 768;
		case 248:
			return sequence == 769;
		case 266:
			return sequence == 974;
		case 280:
			return sequence == 770;
		case 289:
			return sequence == 771;
		case 311:
			return sequence == 773 || sequence == 774 || sequence == 775 || sequence == 776;
		case 343:
			return sequence == 778;
		case 353:
			return sequence == 779;
		case 509:
			return sequence == 102;
		case 525:
			return sequence == 103;
		case 546:
			return sequence == 782 || sequence == 783 || sequence == 784 || sequence == 785;
		case 558:
			return sequence == 788;
		case 559:
			return sequence == 789;
		case 607:
			return sequence == 975;
		case 611:
			return sequence == 88;
		case 620:
			return sequence == 792;
		default:
			return false;
	}
}
static inline int weather_ball_type(int weather) {
	// Weather IDs use the engine's rain, sun, hail, sand order.
	static const int types[] = { 0, 2, 1, 5, 12 };
	return unsigned(weather) < 5 ? types[weather] : 0;
}
static inline unsigned elemental_sequence(int serial, int type) {
	switch (type) {
		case 1:
			return serial == 311 ? 773 : serial == 546 ? 784
													   : 0;
		case 2:
			return serial == 311 ? 776 : serial == 546 ? 782
													   : 0;
		case 3:
			return serial == 546 ? 783 : 0;
		case 5:
			return serial == 311 ? 774 : serial == 546 ? 785
													   : 0;
		case 12:
			return serial == 311 ? 775 : 0;
		default:
			return 0;
	}
}
// Native PICA texture environment. These attack surfaces use unit zero,
// no stage scaling, and a zero alpha reference. Reject unrecognized
// inputs before a page can reach the command buffer.
struct AttackCombiner {
	uint32_t buffer;
	uint16_t update, alpha;
	struct Stage {
		uint32_t sources, operands, functions, color;
	};
	Stage stages[6];

	bool valid() const {
		if ((alpha != 0x10 && alpha != 0x61) || (update != 0 && update != 0x100 && update != 0x800)) {
			return false;
		}
		for (const Stage &s : stages) {
			if (s.sources & 0xf000f000) {
				return false;
			}
			for (unsigned shift = 0; shift < 28; shift += 4) {
				unsigned source = (s.sources >> shift) & 15;
				if (source > 3 && source < 13) {
					return false;
				}
			}
			unsigned op = s.operands, fn = s.functions;
			if (op != 0 && op != 8 && op != 0x200 && op != 0x142200 && op != 0x160200 && op != 0x162200) {
				return false;
			}
			if (fn != 0 && fn != 1 && fn != 4 && fn != 8 && fn != 9 && fn != 0x10000 && fn != 0x10001 && fn != 0x40001) {
				return false;
			}
		}
		return true;
	}
};
static_assert(sizeof(AttackCombiner) == 104, "PICA attack combiner layout");

// Mesh coordinates use the model clock, independent of particle launches.
// Scale and translation are signed Q12. Offsets precede the material scale.
struct MeshUV {
	uint16_t cue, delay, frames;
	uint8_t wrap, flags;
	int16_t sx, sy;
	struct Pair {
		int16_t u, v;
	};
	Pair initial;
	struct Mapping {
		float sx, sy, u, v;
		float x(const MoveVertex &point) const { return sx * (point.u / 255.f + int8_t(point.pad[0]) - u); }
		float y(const MoveVertex &point) const { return sy * (point.v / 255.f + int8_t(point.pad[1]) - v); }
	};
	// Atlas cells count down from the top, while PICA stores block rows
	// bottom first. Copy the selected cell in its native Morton order.
	static void copy_tile(uint16_t *dst, const uint16_t *atlas, unsigned grid, unsigned tile) {
		unsigned blocks = 32 / grid;
		unsigned row = grid - 1 - tile / grid;
		for (unsigned y = 0; y < blocks; ++y) {
			unsigned block = (row * blocks + y) * 32 + tile % grid * blocks;
			memcpy(dst + y * blocks * 64, atlas + block * 64, blocks * 64 * sizeof(uint16_t));
		}
	}
	unsigned uv_bytes() const { return sizeof(*this) + frames * sizeof(Pair); }
	unsigned bytes() const { return uv_bytes() + ((flags & 8) ? sizeof(AttackCombiner) : 0); }
	const AttackCombiner *combiner() const {
		return (flags & 8) ? reinterpret_cast<const AttackCombiner *>(reinterpret_cast<const uint8_t *>(this) + uv_bytes()) : nullptr;
	}
	Mapping sample(AttackSample age) const {
		Mapping result = { sx / 4096.f, sy / 4096.f, initial.u / 4096.f, initial.v / 4096.f };
		if (age.frame < delay) {
			return result;
		}
		const Pair *keys = reinterpret_cast<const Pair *>(this + 1);
		unsigned t = age.frame - delay;
		// The last key is the authored endpoint. Repeating tracks start
		// the next interval at key zero without a second endpoint hold.
		if ((flags & 1) && frames > 1) {
			t %= frames - 1;
		} else if (t >= frames) {
			t = frames - 1;
		}
		const Pair &a = keys[t], &b = keys[t + 1 < frames ? t + 1 : t];
		result.u = ((flags & 2) ? a.u : age.mix(a.u, b.u)) / 4096.f;
		result.v = ((flags & 4) ? a.v : age.mix(a.v, b.v)) / 4096.f;
		return result;
	}
};
static_assert(sizeof(MeshUV) == 16 && sizeof(MeshUV::Pair) == 4, "Mesh material layout");

// GF1 poses are sampled twice per source frame. The clock indexes
// distinct palettes so loops and long holds need no repeated matrices.
struct AttackSkeleton {
	uint16_t cue, corners, ticks, poses;
	uint8_t joints, blends, precision, reserved;
	struct Weight {
		uint8_t bone[4], percent[4];
	};
	struct Matrix {
		int16_t value[12];
	};
	unsigned ids() const { return blends || joints > 1 ? (unsigned(corners) + 3) & ~3u : 0; }
	const uint8_t *indices() const { return reinterpret_cast<const uint8_t *>(this + 1); }
	const Weight *weights() const { return reinterpret_cast<const Weight *>(indices() + ids()); }
	const uint16_t *clock() const { return reinterpret_cast<const uint16_t *>(weights() + blends); }
	const Matrix *matrices() const { return reinterpret_cast<const Matrix *>(clock() + ticks); }
	unsigned bytes() const {
		return sizeof(*this) + ids() + blends * sizeof(Weight) + ticks * 2 + poses * joints * sizeof(Matrix);
	}
	bool valid(unsigned available, unsigned index, const MoveCue &c) const {
		if (cue != index || !corners || corners != c.count || c.start >= c.end || ticks != 2 * (c.end - c.start) || ticks > 720) {
			return false;
		}
		if (!poses || poses > ticks || !joints || joints > 32 || blends > 64 || precision < 5 || precision > 14 || reserved || bytes() > available) {
			return false;
		}
		if (ids()) {
			for (unsigned i = 0; i < corners; ++i) {
				if (indices()[i] >= (blends ? blends : joints)) {
					return false;
				}
			}
		}
		for (unsigned i = 0; i < blends; ++i) {
			const Weight &w = weights()[i];
			unsigned sum = 0;
			for (unsigned j = 0; j < 4; ++j) {
				if (w.bone[j] >= joints) {
					return false;
				}
				sum += w.percent[j];
			}
			if (sum != 100) {
				return false;
			}
		}
		for (unsigned i = 0; i < ticks; ++i) {
			if (clock()[i] >= poses) {
				return false;
			}
		}
		return true;
	}
};
static_assert(sizeof(AttackSkeleton) == 12 && sizeof(AttackSkeleton::Matrix) == 24, "Attack joint layout");

// A triangle list can reference the same point many times. A point
// includes the UV, but the rig can assign a different joint or blend
// to each corner. Only share finished vertices inside one instance.
struct AttackCorners {
	uint16_t recent[256];
	const uint16_t *faces;
	const uint8_t *joints;

	AttackCorners(const uint16_t *indices, const AttackSkeleton *rig) :
			faces(indices), joints(rig && rig->ids() ? rig->indices() : nullptr) {
		memset(recent, 0xff, sizeof(recent));
	}
	unsigned source(unsigned corner) {
		unsigned face = faces[corner];
		uint16_t &entry = recent[face & 255];
		unsigned prev = entry;
		if (prev != UINT16_MAX && faces[prev] == face && (!joints || joints[prev] == joints[corner])) {
			return prev;
		}
		entry = corner;
		return corner;
	}
};

struct AttackPose {
	struct Position {
		float x, y, z;
	};
	struct Transform {
		float m[12];
		float row(const MoveVertex &v, unsigned k) const {
			return m[k] * v.x + m[k + 1] * v.y + m[k + 2] * v.z + m[k + 3] * 116.f;
		}
		Position apply(const MoveVertex &v) const { return { row(v, 0), row(v, 4), row(v, 8) }; }
	};
	Transform palette[32];
	// Stateless sampling also works for trails, rewinds and spread targets.
	void sample(const AttackSkeleton &s, AttackSample age) {
		unsigned tick = age.frame * 2 + (age.fraction >= .5f);
		float fraction = age.fraction * 2 - (age.fraction >= .5f);
		if (tick >= unsigned(s.ticks - 1)) {
			tick = s.ticks - 1;
			fraction = 0;
		}
		const AttackSkeleton::Matrix *a = s.matrices() + s.clock()[tick] * s.joints;
		const AttackSkeleton::Matrix *b = fraction ? s.matrices() + s.clock()[tick + 1] * s.joints : a;
		float scale = 1.f / (1u << s.precision);
		for (unsigned i = 0; i < s.joints; ++i) {
			for (unsigned k = 0; k < 12; ++k) {
				int first = a[i].value[k];
				palette[i].m[k] = (first + fraction * (b[i].value[k] - first)) * scale;
			}
		}
	}
	Position apply(const AttackSkeleton &s, unsigned corner, const MoveVertex &v) const {
		unsigned id = s.ids() ? s.indices()[corner] : 0;
		if (!s.blends) {
			return palette[id].apply(v);
		}
		const AttackSkeleton::Weight &w = s.weights()[id];
		Position p = {};
		for (unsigned j = 0; j < 4; ++j) {
			if (w.percent[j]) {
				Position q = palette[w.bone[j]].apply(v);
				float weight = .01f * w.percent[j];
				p.x += weight * q.x;
				p.y += weight * q.y;
				p.z += weight * q.z;
			}
		}
		return p;
	}
};

// One record per emitter instance. Every sprite node in the instance
// shares a model key range and a joint path in normalized model space.
struct ParticleLink {
	uint16_t first, width, model, key, end, samples;
	struct Pivot {
		int16_t x, y, z;
	};
	unsigned bytes() const { return sizeof(*this) + ((samples * sizeof(Pivot) + 3) & ~3u); }
	const Pivot *pivots() const { return reinterpret_cast<const Pivot *>(this + 1); }
	ParticleVector sample(float age) const {
		AttackSample k = AttackSample::at(age * 2, samples);
		const Pivot &a = pivots()[k.frame];
		const Pivot &b = k.frame + 1 < samples ? pivots()[k.frame + 1] : a;
		return { k.mix(a.x, b.x) / 2048.f, k.mix(a.y, b.y) / 2048.f, k.mix(a.z, b.z) / 2048.f };
	}
};
static_assert(sizeof(ParticleLink) == 12 && sizeof(ParticleLink::Pivot) == 6, "Particle attachment layout");

// Read-only, word-aligned MFX1. All arrays are bounds-checked before the
// battle renderer or audio mixer can retain a pointer into an inline or streamed page.
struct MovePresentation {
	uint32_t magic, frames, count, vertices, indices, samples, impact, reserved;
	static constexpr unsigned MAX_CUES = 512;
	static constexpr uint32_t RUBY = 0x3146524f;
	static constexpr uint32_t PARTICLES = 0x3246524f;
	static constexpr uint32_t CURVES = 0x3346524f;
	static constexpr uint32_t MOTION = 0x3446524f;
	static constexpr uint32_t DIMENSIONS = 0x3546524f;
	static constexpr uint32_t SAMPLED_SIZES = 0x3646524f;
	static constexpr uint32_t SAMPLED_COLORS = 0x3746524f;
	static constexpr uint32_t ROTATION = 0x3846524f;
	static constexpr uint32_t PATHS = 0x3946524f;
	static constexpr uint32_t POSES = 0x4146524f;
	static constexpr uint32_t CYCLES = 0x4246524f;
	static constexpr uint32_t TEXTURE = 0x4346524f;
	static constexpr uint32_t MESH = 0x80000000;
	// Only compiled skeletal pages use the extra 64 KiB. Keep the
	// original 384 KiB boundary for all other presentation formats.
	static constexpr unsigned SKELETAL_LIMIT = 448 * 1024;
	static constexpr uint32_t SKELETON = 0x00800000;
	static constexpr unsigned LINKED_LIMIT = 452 * 1024;
	static constexpr uint32_t LINKS = 0x00008000;
	uint32_t format() const { return reserved & ~(MESH | SKELETON | LINKS); }
	bool linked() const { return reserved & LINKS; }
	bool skeletal() const { return reserved & SKELETON; }
	bool meshed() const { return reserved & MESH; }
	bool textured() const { return format() == TEXTURE; }
	bool cycled() const { return format() == CYCLES || textured(); }
	bool posed() const { return format() == POSES || cycled(); }
	bool paths() const { return format() == PATHS || posed(); }
	bool rotated() const { return format() == ROTATION || paths(); }
	bool sampled() const { return format() == SAMPLED_SIZES || format() == SAMPLED_COLORS || rotated(); }
	bool dimensions() const { return format() == DIMENSIONS || sampled(); }
	bool moving() const { return format() == MOTION || dimensions(); }
	bool curved() const { return format() == CURVES || moving(); }
	bool particles() const { return format() == PARTICLES || curved(); }
	bool ruby() const { return format() == RUBY || particles(); }
	unsigned atlas_bytes() const { return ruby() ? 131072 : 32768; }
	const uint8_t *atlas() const { return reinterpret_cast<const uint8_t *>(this + 1); }
	const MoveCue *cues() const { return reinterpret_cast<const MoveCue *>(atlas() + atlas_bytes()); }
	const MoveVertex *points() const { return reinterpret_cast<const MoveVertex *>(cues() + count); }
	const uint16_t *faces() const { return reinterpret_cast<const uint16_t *>(points() + vertices); }
	const int8_t *audio() const { return reinterpret_cast<const int8_t *>(faces() + ((indices + 1) & ~1u)); }
	const AttackTrack *track() const { return reinterpret_cast<const AttackTrack *>(audio() + ((samples + 3) & ~3u)); }
	const AttackView *camera() const { return reinterpret_cast<const AttackView *>(track() + 1); }
	const AttackKey *keys() const { return reinterpret_cast<const AttackKey *>(camera() + frames); }
	const uint32_t *mesh_table() const { return reinterpret_cast<const uint32_t *>(keys() + track()->keys); }
	const MeshUV *mesh_uv(unsigned i) const {
		if (!meshed() || !mesh_table()[1 + i]) {
			return nullptr;
		}
		return reinterpret_cast<const MeshUV *>(reinterpret_cast<const uint8_t *>(mesh_table()) + mesh_table()[1 + i]);
	}
	bool valid_mesh(unsigned available) const {
		const unsigned header = 4 + 4 * count;
		if (available < header) {
			return false;
		}
		const uint32_t *table = mesh_table();
		unsigned size = table[0], pos = header;
		if (size > available || size <= header) {
			return false;
		}
		for (unsigned i = 0; i < count; ++i) {
			if (!table[1 + i]) {
				continue;
			}
			const MoveCue &c = cues()[i];
			if (table[1 + i] != pos || size - pos < sizeof(MeshUV) || !c.count || c.start >= c.end) {
				return false;
			}
			const MeshUV *m = mesh_uv(i);
			if (m->cue != i || m->delay >= c.end - c.start || !m->frames || m->frames > 360 || m->wrap > 15 || m->flags > 15 || m->sx <= 0 || m->sy <= 0 || m->bytes() > size - pos) {
				return false;
			}
			if (m->combiner() && !m->combiner()->valid()) {
				return false;
			}
			pos += m->bytes();
		}
		return pos == size;
	}
	const uint32_t *skeleton_table() const { return mesh_table() + (meshed() ? mesh_table()[0] / 4 : 0); }
	const AttackSkeleton *skeleton(unsigned i) const {
		if (!skeletal() || !skeleton_table()[i + 1]) {
			return nullptr;
		}
		return reinterpret_cast<const AttackSkeleton *>(reinterpret_cast<const uint8_t *>(skeleton_table()) + skeleton_table()[i + 1]);
	}
	bool valid_skeleton(unsigned available) const {
		unsigned pos = 4 + 4 * count;
		if (available < pos) {
			return false;
		}
		const uint32_t *table = skeleton_table();
		unsigned size = table[0];
		if (size > available || size <= pos) {
			return false;
		}
		for (unsigned i = 0; i < count; ++i) {
			if (!table[i + 1]) {
				continue;
			}
			if (table[i + 1] != pos || size - pos < sizeof(AttackSkeleton)) {
				return false;
			}
			const AttackSkeleton *s = skeleton(i);
			if (!s->valid(size - pos, i, cues()[i])) {
				return false;
			}
			pos += s->bytes();
		}
		return pos == size;
	}
	const uint16_t *link_table() const {
		return reinterpret_cast<const uint16_t *>(skeleton_table() + (skeletal() ? skeleton_table()[0] / 4 : 0));
	}
	const ParticleLink *link(unsigned i) const {
		if (!linked() || !link_table()[i + 1]) {
			return nullptr;
		}
		return reinterpret_cast<const ParticleLink *>(link_table() + link_table()[i + 1] / 2);
	}
	// Only active, non-field cues need recipient-specific geometry.
	// A linked emitter follows the role of its model until release.
	bool per_target(unsigned i, unsigned frame) const {
		const ParticleLink *attachment = link(i);
		unsigned role = cues()[attachment && frame < attachment->end ? attachment->model : i].role;
		return role && !(particles() && runs()[i].field());
	}
	bool valid_links(unsigned available) const {
		unsigned pos = (2 * (count + 1) + 3) & ~3u;
		if (!particles() || available < pos) {
			return false;
		}
		const uint16_t *table = link_table();
		unsigned size = table[0];
		if (size <= pos || size > available || (!(count & 1) && table[count + 1])) {
			return false;
		}
		for (unsigned i = 0; i < count;) {
			if (!table[i + 1]) {
				++i;
				continue;
			}
			if (table[i + 1] != pos || size - pos < sizeof(ParticleLink)) {
				return false;
			}
			const ParticleLink &r = *link(i);
			if (r.first != i || !r.width || r.width > count - i || r.model >= count || r.bytes() > size - pos) {
				return false;
			}
			const MoveCue &emitter = cues()[i], &parent = cues()[r.model];
			if (!parent.count || parent.start > emitter.start || emitter.start >= r.end || r.end > emitter.end ||
					r.end > parent.end || (r.samples != 1 && r.samples != 2 * (r.end - emitter.start))) {
				return false;
			}
			unsigned key = 0;
			for (unsigned j = 0; j < r.model; ++j) {
				if (cues()[j].end <= cues()[j].start) {
					return false;
				}
				key += cues()[j].end - cues()[j].start;
			}
			if (key != r.key || key + parent.end - parent.start > track()->keys) {
				return false;
			}
			for (unsigned j = 0; j < r.width; ++j) {
				const MoveCue &c = cues()[i + j];
				if (table[i + j + 1] != pos || c.count || c.role == 3 || c.start != emitter.start ||
						c.end != emitter.end || (c.rgb & 65535) != (emitter.rgb & 65535)) {
					return false;
				}
			}
			pos += r.bytes();
			i += r.width;
		}
		return pos == size;
	}
	const ParticleRun *runs() const {
		return reinterpret_cast<const ParticleRun *>(link_table() + (linked() ? link_table()[0] / 2 : 0));
	}
	const ParticleCurves *curves() const { return reinterpret_cast<const ParticleCurves *>(runs() + count); }
	const ParticleBirth *births() const {
		return curved() ? reinterpret_cast<const ParticleBirth *>(curves() + count) : reinterpret_cast<const ParticleBirth *>(runs() + count);
	}

	const ParticleMotion *motions() const { return reinterpret_cast<const ParticleMotion *>(curves() + count); }
	const ParticleOrbit *orbits() const { return reinterpret_cast<const ParticleOrbit *>(motions() + count); }
	const uint32_t *pose_offsets() const { return reinterpret_cast<const uint32_t *>(orbits() + count); }
	const ParticlePose *pose(unsigned i) const {
		if (!posed() || !pose_offsets()[i]) {
			return nullptr;
		}
		return reinterpret_cast<const ParticlePose *>(reinterpret_cast<const uint8_t *>(launches()) + pose_offsets()[i]);
	}
	const uint32_t *cycle_offsets() const { return pose_offsets() + count; }
	const ParticleCycle *cycle(unsigned i) const {
		if (!cycled() || !cycle_offsets()[i]) {
			return nullptr;
		}
		return reinterpret_cast<const ParticleCycle *>(reinterpret_cast<const uint8_t *>(launches()) + cycle_offsets()[i]);
	}
	const uint32_t *uv_offsets() const { return cycle_offsets() + count; }
	const ParticleUV *uv(unsigned i) const {
		if (!textured() || !uv_offsets()[i]) {
			return nullptr;
		}
		return reinterpret_cast<const ParticleUV *>(reinterpret_cast<const uint8_t *>(launches()) + uv_offsets()[i]);
	}
	const ParticleLaunch *launches() const {
		if (textured()) {
			return reinterpret_cast<const ParticleLaunch *>(uv_offsets() + count);
		}
		if (cycled()) {
			return reinterpret_cast<const ParticleLaunch *>(cycle_offsets() + count);
		}
		if (posed()) {
			return reinterpret_cast<const ParticleLaunch *>(pose_offsets() + count);
		}
		return paths() ? reinterpret_cast<const ParticleLaunch *>(orbits() + count) : reinterpret_cast<const ParticleLaunch *>(motions() + count);
	}

	bool valid_particles(unsigned bytes) const {
		const unsigned header = count * (sizeof(ParticleRun) + (curved() ? sizeof(ParticleCurves) : 0) + (moving() ? sizeof(ParticleMotion) : 0) + (paths() ? sizeof(ParticleOrbit) : 0) + (posed() ? sizeof(uint32_t) : 0) + (cycled() ? sizeof(uint32_t) : 0) + (textured() ? sizeof(uint32_t) : 0));
		bool has_path = false;
		if (!count || bytes < header) {
			return false;
		}
		bytes -= header;
		unsigned stride = moving() ? sizeof(ParticleLaunch) : sizeof(ParticleBirth);
		unsigned total = bytes / stride, next = 0;
		if (!sampled() && bytes % stride) {
			return false;
		}
		for (unsigned i = 0; i < count; ++i) {
			const MoveCue &cue = cues()[i];
			const ParticleRun &run = runs()[i];
			if (paths()) {
				const ParticleOrbit &orbit = orbits()[i];
				if (!orbit.valid() || (orbit.rate && (!run.sized() || !run.rotating() || !run.count))) {
					return false;
				}
				has_path |= orbit.rate != 0 || run.facing() != 0;
			}
			if (moving() && !motions()[i].valid(run.enabled != 0)) {
				return false;
			}
			if (curved() && (!curves()[i].valid() || (!run.enabled && curves()[i].mask))) {
				return false;
			}
			if (curved() && (curves()[i].mask & ParticleCurves::SAMPLED_SIZE) && (!sampled() || !run.sized())) {
				return false;
			}
			if (curved() && (curves()[i].mask & ParticleCurves::PAINT) && ((format() != SAMPLED_COLORS && !rotated()) || !run.sized())) {
				return false;
			}
			if (cue.count || (cue.role == 3 && cue.scale == 256)) {
				if (run.enabled || run.first || run.count) {
					return false;
				}
				continue;
			}
			if ((run.field() && link(i)) || !run.valid_mode(dimensions(), rotated(), paths()) || !cue.material() || run.first != next || run.count > total - next) {
				return false;
			}
			int previous = -256;
			for (unsigned j = 0; j < run.count; ++j) {
				auto valid_clock = [&](const auto &b) {
					if (!b.life || !b.scale || b.born < previous || b.born + b.life <= 0 || b.born >= cue.end - cue.start) {
						return false;
					}
					previous = b.born;
					return true;
				};
				if (moving() ? !launches()[next].valid() || !valid_clock(launches()[next]) : !valid_clock(births()[next])) {
					return false;
				}
				++next;
			}
		}
		if (!sampled()) {
			return next == total;
		}
		// All launch ranges are now known. Require an exact, non-overlapping
		// tail in cue order before any series can reach the renderer.
		unsigned at = next * stride;
		if (format() == PATHS ? !has_path : at == bytes) {
			return false;
		}
		for (unsigned i = 0; i < count; ++i) {
			if (!(curves()[i].mask & ParticleCurves::SAMPLED_SIZE)) {
				continue;
			}
			const ParticleSizeTrack &track = curves()[i].series;
			if (track.offset != at || track.count > (bytes - at) / sizeof(ParticleSize)) {
				return false;
			}
			const ParticleSize *data = track.data(launches());
			for (unsigned j = 0; j < track.count; ++j) {
				if (!data[j].valid()) {
					return false;
				}
			}
			at += track.count * sizeof(ParticleSize);
		}
		if (format() == SAMPLED_COLORS || rotated()) {
			// Each cue contributes opacity before RGB. No aliasing or gaps.
			const unsigned begin = at;
			for (unsigned i = 0; i < count; ++i) {
				const ParticleCurves &c = curves()[i];
				if ((c.mask & ParticleCurves::SAMPLED_ALPHA) && !c.fade.consume(launches(), at, bytes)) {
					return false;
				}
				if ((c.mask & ParticleCurves::SAMPLED_RGB) && !c.rgb.consume(launches(), at, bytes)) {
					return false;
				}
			}
			if (format() == SAMPLED_COLORS && at == begin) {
				return false;
			}
		}
		if (rotated()) {
			const unsigned begin = at;
			for (unsigned i = 0; i < count; ++i) {
				const ParticleRun &run = runs()[i];
				if (!run.rotating()) {
					continue;
				}
				if (4u * run.turn_offset != at || bytes - at < sizeof(ParticleRotation)) {
					return false;
				}
				const ParticleRotation *turn = run.turn(launches());
				at += sizeof(ParticleRotation);
				if (!turn->valid(i, (bytes - at) / sizeof(float))) {
					return false;
				}
				if (turn->mode >= ParticleRotation::FRAME) {
					for (unsigned j = run.first; j < run.first + run.count; ++j) {
						if (launches()[j].life != turn->count) {
							return false;
						}
					}
				}
				at += turn->count * sizeof(float);
			}
			if (format() == ROTATION && at == begin) {
				return false;
			}
		}
		if (posed()) {
			const unsigned begin = at;
			for (unsigned i = 0; i < count; ++i) {
				if (!pose_offsets()[i]) {
					continue;
				}
				const ParticleRun &run = runs()[i];
				if (!run.sized() || !run.count || pose_offsets()[i] != at || bytes - at < sizeof(ParticlePose)) {
					return false;
				}
				const ParticlePose *p = pose(i);
				if (!p->valid(i, cues()[i].end - cues()[i].start, bytes - at) || (p->count && run.facing()) || (p->scales && !orbits()[i].rate)) {
					return false;
				}
				if (p->mode >= ParticleRotation::FRAME) {
					for (unsigned j = run.first; j < run.first + run.count; ++j) {
						if (launches()[j].life != p->count) {
							return false;
						}
					}
				}
				at += p->bytes();
			}
			if (format() == POSES && at == begin) {
				return false;
			}
		}
		if (cycled()) {
			const unsigned begin = at;
			for (unsigned i = 0; i < count; ++i) {
				if (!cycle_offsets()[i]) {
					continue;
				}
				const ParticleRun &run = runs()[i];
				if (!run.sized() || !run.count || cycle_offsets()[i] != at || bytes - at < sizeof(ParticleCycle)) {
					return false;
				}
				const ParticleCycle *c = cycle(i);
				if (!c->valid(i, track()->grid * track()->grid, bytes - at)) {
					return false;
				}
				at += c->bytes();
			}
			if (format() == CYCLES && at == begin) {
				return false;
			}
		}
		if (textured()) {
			const unsigned begin = at;
			for (unsigned i = 0; i < count; ++i) {
				if (!uv_offsets()[i]) {
					continue;
				}
				const ParticleRun &run = runs()[i];
				if (!run.sized() || !run.count || uv_offsets()[i] != at || bytes - at < sizeof(ParticleUV)) {
					return false;
				}
				const ParticleUV *transform = uv(i);
				if (!transform->valid(i, bytes - at)) {
					return false;
				}
				at += transform->bytes();
			}
			if (at == begin) {
				return false;
			}
		}
		return at == bytes;
	}
	bool matches(unsigned serial, bool charge, unsigned variant = 0) const {
		if (variant) {
			return ruby() && !charge && attack_variant(serial, variant) && track()->serial == serial && track()->sequence == variant;
		}
		if (!ruby()) {
			return true;
		}
		if (track()->serial != serial) {
			return false;
		}
		// Keep in sync with move_profiles.gd RELEASE. A strike and charge
		// share a move number, so validating the number alone is insufficient.
		static const uint16_t pairs[][2] = { { 13, 760 }, { 19, 761 }, { 76, 762 }, { 91, 763 }, { 130, 765 }, { 143, 766 }, { 291, 772 }, { 340, 777 }, { 467, 780 }, { 507, 781 }, { 553, 786 }, { 554, 787 }, { 566, 790 }, { 601, 791 } };
		for (const auto &pair : pairs) {
			if (pair[0] == serial) {
				return track()->sequence == (charge ? serial + 119 : pair[1]);
			}
		}
		return !charge && track()->sequence == serial + 119;
	}
	// Imported Mind Blown stores both head palettes as matching mesh runs.
	// Recognize the pair only after valid() has checked the complete buffer.
	bool paired_heads() const {
		if (count < 8) {
			return false;
		}
		for (unsigned i = 0; i < 4; ++i) {
			const MoveCue &a = cues()[i], &b = cues()[i + 4];
			if (!a.count || a.role || b.role || a.count != b.count || a.start != b.start || a.end != b.end ||
					a.group != b.group || a.scale != b.scale || a.first == b.first || (i ? a.tile != b.tile : a.tile == b.tile)) {
				return false;
			}
		}
		return true;
	}
	static constexpr uint32_t FIELD = 0x31465450;
	static constexpr unsigned FIELD_BYTES = 84844;
	const uint8_t *terrain() const {
		return reserved == FIELD ? reinterpret_cast<const uint8_t *>(audio()) + ((samples + 3) & ~3u) : nullptr;
	}
	// PTF1 is an optional fixed-layout appendix to the existing animation.
	// The texture pages precede seven independent indexed triangle lists.
	static bool valid_field(const uint8_t *data) {
		const uint32_t *h = reinterpret_cast<const uint32_t *>(data);
		if (h[0] != FIELD || h[1] != 750 || h[2] != 6 || h[3] != 7) {
			return false;
		}
		for (int i = 4; i < 22; ++i) {
			if (int32_t(h[i]) < -32 || int32_t(h[i]) > 32) {
				return false;
			}
		}
		const uint8_t *mesh = data + 29312;
		for (int k = 0; k < 7; ++k) {
			static const int points[] = { 261, 301, 151, 122, 41, 301, 4 };
			static const int faces[] = { 900, 1140, 540, 240, 180, 1140, 6 };
			for (int j = 0; j < points[k]; ++j, mesh += 40) {
				const uint32_t *v = reinterpret_cast<const uint32_t *>(mesh);
				for (int c = 0; c < 9; ++c) {
					// Reject infinities, NaNs and values beyond the field volume.
					if ((v[c] & 0x7fffffffu) > (c < 3 ? 0x45000000u : 0x42000000u)) {
						return false;
					}
				}
			}
			const uint16_t *index = reinterpret_cast<const uint16_t *>(mesh);
			for (int j = 0; j < faces[k]; ++j) {
				if (index[j] >= points[k]) {
					return false;
				}
			}
			mesh += 2 * faces[k];
		}
		return mesh == data + FIELD_BYTES;
	}
	bool valid(unsigned size) const {
		if (size < 32800 || size > (skeletal() ? (linked() ? LINKED_LIMIT : SKELETAL_LIMIT) : 393216) || magic != 0x3158464d || frames < 2 || frames > 360 || (!count && !ruby()) || count > MAX_CUES || vertices > 65535 || indices > 65535 || samples > ATTACK_SAMPLE_LIMIT || !impact || impact >= frames || (reserved && reserved != FIELD && !ruby())) {
			return false;
		}
		unsigned payload = 32 + atlas_bytes() + count * 20 + vertices * 8 + ((indices * 2 + 3) & ~3u) + ((samples + 3) & ~3u);
		unsigned tiles = 16, remaining = 0;
		if (ruby()) {
			payload += sizeof(AttackTrack) + frames * sizeof(AttackView);
			if (payload > size) {
				return false;
			}
			const AttackTrack &h = *track();
			if (!h.serial || h.serial > 621 || (h.grid != 4 && h.grid != 8 && h.grid != 16) || h.keys > (size - payload) / sizeof(AttackKey)) {
				return false;
			}
			unsigned extra = size - payload - h.keys * sizeof(AttackKey);
			if (meshed()) {
				if (!valid_mesh(extra)) {
					return false;
				}
				extra -= mesh_table()[0];
			}
			if (skeletal()) {
				if (!valid_skeleton(extra)) {
					return false;
				}
				extra -= skeleton_table()[0];
			}
			if (linked()) {
				if (!valid_links(extra)) {
					return false;
				}
				extra -= link_table()[0];
			}
			if (particles() ? !valid_particles(extra) : extra != 0) {
				return false;
			}
			tiles = h.grid * h.grid;
			remaining = h.keys;
		} else if (size != payload + (reserved == FIELD ? FIELD_BYTES : 0)) {
			return false;
		}
		if (reserved == FIELD && !valid_field(terrain())) {
			return false;
		}
		for (unsigned k = 0; k < count; k++) {
			const MoveCue &c = cues()[k];
			if (c.start >= c.end || c.end > frames || c.tile >= tiles || c.role > 3 || c.scale > 400 || c.count % 3 || c.first + c.count > indices) {
				return false;
			}
			if (ruby()) {
				unsigned duration = c.end - c.start;
				if (duration > remaining || !c.valid_material()) {
					return false;
				}
				remaining -= duration;
			}
		}
		if (remaining) {
			return false;
		}
		for (unsigned k = 0; k < indices; k++) {
			if (faces()[k] >= vertices) {
				return false;
			}
		}
		return true;
	}
};
static_assert(sizeof(MovePresentation) == 32 && sizeof(MoveCue) == 20 && sizeof(MoveVertex) == 8, "MFX1 layout");

// Build both passes in authored order while finding the required sockets.
// Only the first recipient draws shared cues. Positions are still sampled
// separately for each target, including after a linked emitter releases.
struct AttackCueList {
	struct Entry {
		uint16_t index, key;
	};
	static_assert(MovePresentation::LINKED_LIMIT / sizeof(AttackKey) <= 65535, "Attack cue key offset");
	struct Contacts {
		bool repeat, surface, muzzle;
	};
	Entry entries[MovePresentation::MAX_CUES];
	uint16_t repeats[MovePresentation::MAX_CUES];
	ParticleWindow windows[MovePresentation::MAX_CUES];
	unsigned count = 0, repeated = 0;
	const MovePresentation *page = nullptr;
	unsigned generation = 0;

	unsigned size(bool first) const { return first ? count : repeated; }
	Entry entry(bool first, unsigned n) const { return entries[first ? n : repeats[n]]; }

	Contacts prepare(const MovePresentation &fx, AttackSample now, unsigned serial) {
		// Decoding another page can reuse the same address and frame.
		if (page != &fx || generation != serial) {
			page = &fx;
			generation = serial;
			for (unsigned i = 0; i < fx.count; ++i) {
				windows[i] = {};
			}
		}
		count = repeated = 0;
		Contacts need = {};
		const ParticleRun *runs = fx.particles() ? fx.runs() : nullptr;
		unsigned offset = 0;
		for (unsigned i = 0; i < fx.count; ++i) {
			const MoveCue &cue = fx.cues()[i];
			const unsigned key = offset;
			offset += cue.end - cue.start;
			if (now.frame < cue.start || now.frame >= cue.end) {
				continue;
			}
			if (runs && runs[i].enabled) {
				const ParticleRun &run = runs[i];
				ParticleWindow &window = windows[i];
				int tick = int(now.frame - cue.start + now.fraction);
				if (fx.moving()) {
					window.seek(fx.launches() + run.first, run.count, tick);
				} else {
					window.seek(fx.births() + run.first, run.count, tick);
				}
				// An empty emitter must not split adjacent material batches.
				if (window.first == window.end) {
					continue;
				}
			}
			entries[count++] = { uint16_t(i), uint16_t(key) };
			if (runs && runs[i].field()) {
				continue;
			}
			if (fx.per_target(i, now.frame)) {
				repeats[repeated++] = count - 1;
			}
			need.surface |= (cue.material() & 8) != 0;
			need.muzzle |= !cue.count && cue.material() && (cue.scale == 2 || cue.scale == 256) && cue.role != 1;
		}
		need.repeat = repeated != 0;
		return need;
	}
};

// Reuse only topology across frames. A source corner identifies both a
// point (including UVs) and its joint or blend. Each instance still computes
// its own pose, attachment, texture transform and tint.
struct AttackMeshIndex {
	static constexpr unsigned ELEMENTS = 20480, SOURCES = 8192;
	struct Range {
		uint16_t first, offset, count;
	};
	uint16_t elements[ELEMENTS];
	uint16_t sources[SOURCES];
	Range ranges[MovePresentation::MAX_CUES];
	unsigned used, points;

	Range append(const uint16_t *faces, unsigned count, const AttackSkeleton *rig) {
		// Small meshes can share an existing triangle batch. Keep the
		// same path for custom pages that exceed either pool.
		if (count < 96 || count > ELEMENTS - used) {
			return {};
		}
		AttackCorners corners(faces, rig);
		unsigned n = 0;
		for (unsigned j = 0; j < count; ++j) {
			unsigned prev = corners.source(j);
			if (prev != j) {
				elements[used + j] = elements[used + prev];
			} else {
				if (points + n == SOURCES) {
					return {};
				}
				sources[points + n] = j;
				elements[used + j] = n++;
			}
		}
		if (n == count) {
			return {};
		}
		Range range = { uint16_t(used), uint16_t(points), uint16_t(n) };
		used += count;
		points += n;
		return range;
	}

	void prepare(const MovePresentation &fx) {
		used = points = 0;
		for (unsigned i = 0; i < fx.count; ++i) {
			const MoveCue &cue = fx.cues()[i];
			ranges[i] = append(fx.faces() + cue.first, cue.count, fx.skeleton(i));
		}
	}
};

// Keep the last two validated pages at opposite ends of the same
// decode buffer when they fit. A large page can still use the full
// allocation. Offsets and lengths come from the immutable directory.
struct AttackPage {
	uint64_t offset;
	uint32_t length;

	bool matches(AttackPage other) const {
		return length && length == other.length && offset == other.offset;
	}
};

struct AttackCache {
	AttackPage slots[2];
	unsigned recent;
	// An unvalidated prefix lives opposite the current page. It is
	// deliberately invisible to find(), even when fully transferred.
	AttackPage pending;
	unsigned received;

	// Only oversized pairs need more space. Keep the live page at its
	// original address until the mixer and renderer are done with it.
	uint8_t *extra;
	unsigned extra_slot;
	bool tried_extra;

	void reset() {
		free(extra);
		*this = {};
	}

	uint8_t *address(uint8_t *buffer, unsigned slot, unsigned length) const {
		if (extra && slot == extra_slot) {
			return extra;
		}
		return buffer + (slot ? MovePresentation::LINKED_LIMIT - length : 0);
	}

	int find(AttackPage page) {
		for (unsigned i = 0; i < 2; ++i) {
			if (slots[i].matches(page)) {
				recent = i;
				return i;
			}
		}
		return -1;
	}
	// Invalidate overlapping bytes before I/O. A failed read or validation
	// must never leave a partially overwritten page available for reuse.
	unsigned reserve(unsigned length) {
		pending = {};
		received = 0;
		unsigned index = recent ^ 1;
		slots[index] = {};
		if (!extra && slots[recent].length > MovePresentation::LINKED_LIMIT - length) {
			slots[recent] = {};
		}
		return index;
	}
	// Stream at most one short block per available scene. Never evict
	// the live audio or animation, or promote a speculative page.
	template <class Read>
	void prefetch(uint8_t *buffer, const void *active, AttackPage page, Read read, void *(*allocate)(size_t) = malloc) {
		const AttackPage &live = slots[recent];
		if (!live.length || !page.length || page.length > MovePresentation::LINKED_LIMIT ||
				active != address(buffer, recent, live.length) || live.matches(page) || slots[recent ^ 1].matches(page)) {
			return;
		}
		if (!extra && page.length > MovePresentation::LINKED_LIMIT - live.length) {
			// Try once per battle. Low memory leaves both cached pages
			// intact and falls back to the normal on-demand load.
			if (tried_extra) {
				return;
			}
			tried_extra = true;
			extra = static_cast<uint8_t *>(allocate(MovePresentation::LINKED_LIMIT));
			if (!extra) {
				return;
			}
			extra_slot = recent ^ 1;
		}
		if (!pending.matches(page)) {
			reserve(page.length);
			pending = page;
		}
		if (received == page.length) {
			return;
		}
		constexpr unsigned block = 6 * 1024;
		unsigned left = page.length - received;
		unsigned n = left < block ? left : block;
		uint8_t *dst = address(buffer, recent ^ 1, page.length);
		if (read(page.offset + received, dst + received, n)) {
			received += n;
		}
	}
	void commit(unsigned index, AttackPage page) {
		slots[index] = page;
		recent = index;
	}
};

// motion_clock counts hardware ticks multiplied by the source rate (30).
// Each submitted scene releases one more source frame. Input-only refreshes
// cannot spend that credit. A late draw uses the spare interpolated updates
// to catch up without dropping a pose, a camera key or a particle sample.
struct AttackClock {
	uint64_t origin, timeline;
	unsigned frame, limit;
	unsigned dense_begin, dense_end;
	float fraction, limit_fraction;
	bool paced, capped, two_refreshes;

	void restart(uint64_t now) {
		origin = timeline = now;
		frame = limit = 0;
		fraction = limit_fraction = 0;
		paced = capped = two_refreshes = false;
	}
	// Initial pose reads and atlas uploads can take longer than a
	// whole source frame. Do not spend that excess before frame zero
	// is submitted. Keep the strike identifier stable for both LCDs.
	void first_scene(uint64_t now, unsigned ticks) {
		if (!limit && now > origin && now - origin > ticks) {
			timeline = now - ticks;
		}
	}
	// The global 30 FPS mode presents one whole key per pair of LCD
	// refreshes for every attack, regardless of move ID or lane count.
	void pace_source(const MovePresentation &fx) {
		paced = capped = true;
		dense_begin = 0;
		dense_end = fx.frames;
	}
	// Choose once after the first draw. Custom timelines and other
	// attacks keep the wall-clock sampler.
	void pace_triple(const MovePresentation &fx, bool limit_fps) {
		// Half-open source frame ranges that need the full 30 Hz budget.
		// Bulldoze needs this later, as the ground wave spreads.
		struct Profile {
			unsigned serial, sequence, frames, impact, begin, end;
		};
		static constexpr Profile profiles[] = {
			{ 57, 176, 100, 60, 58, 73 }, // Surf
			{ 89, 208, 110, 70, 66, 102 }, // Earthquake
			{ 126, 245, 130, 97, 93, 117 }, // Fire Blast
			{ 284, 403, 110, 50, 48, 54 }, // Eruption
			{ 323, 442, 109, 40, 39, 42 }, // Water Spout
			{ 449, 568, 170, 106, 105, 108 }, // Judgment
			{ 485, 604, 85, 26, 25, 85 }, // Synchronoise
			{ 523, 642, 85, 10, 42, 81 }, // Bulldoze
			{ 540, 659, 145, 91, 87, 105 }, // Psystrike
		};
		paced = capped = false;
		const AttackTrack *track = fx.ruby() ? fx.track() : nullptr;
		if (!track || (!limit_fps && track->sequence != 604)) {
			return;
		}
		for (const Profile &profile : profiles) {
			if (track->serial == profile.serial && track->sequence == profile.sequence && fx.frames == profile.frames && fx.impact == profile.impact) {
				paced = true;
				capped = limit_fps;
				dense_begin = profile.begin;
				dense_end = profile.end;
				return;
			}
		}
	}
	bool advance(uint64_t now, unsigned ticks, unsigned length) {
		if (paced) {
			frame = limit;
			fraction = limit_fraction;
			return frame >= length;
		}
		uint64_t elapsed = now > timeline ? now - timeline : 0;
		uint64_t due = elapsed / ticks;
		if (due > limit) {
			frame = limit;
			fraction = limit_fraction;
		} else {
			frame = unsigned(due);
			fraction = float(elapsed % ticks) / ticks;
			if (frame == limit && fraction > limit_fraction) {
				fraction = limit_fraction;
			}
		}
		return frame >= length;
	}
	void presented(const MovePresentation &fx) {
		if (paced) {
			// One tick is half a source frame. Reserve two refreshes for
			// launch and for each pose in a dense part of the move.
			// Outside it the 40 FPS cap presents twice per three ticks.
			unsigned tick = 2 * frame + unsigned(fraction != 0);
			// The last pose has no next key. Present it once for a full
			// source interval instead of submitting a duplicate half pose.
			const bool dense = frame >= dense_begin && frame < dense_end;
			two_refreshes = !tick || dense || frame + 1 == fx.frames || (capped && tick % 3 == 0);
			tick += two_refreshes ? 2 : 1;
			limit = tick / 2;
			limit_fraction = tick & 1 ? .5f : 0.f;
			return;
		}
		limit = frame + 1;
		// Never advance more than one pose, even across a fractional
		// sample. The final pose has no following key to interpolate.
		limit_fraction = limit < fx.frames ? fraction : 0;
	}
	AttackSample sample(unsigned length) const {
		return frame + 1 < length ? AttackSample{ frame, fraction } : AttackSample{ length - 1, 0 };
	}
	float progress(unsigned length) const {
		return frame >= length ? 1.f : (frame + fraction) / length;
	}
};
#endif // MOVE_PRESENTATION_H
