/**************************************************************************/
/*  single_door.h                                                         */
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

#ifndef SINGLE_DOOR_H
#define SINGLE_DOOR_H
// Included after enter_map. Keep only values across a paged map load.

struct DoorPassage {
	enum Phase { IDLE,
		LEAVE,
		BLACK,
		ARRIVE };
	static constexpr int DURATION = 22, FADE = 9;
	Phase phase;
	int tick, target, dx, dy, street_x, street_z, facing;
	bool entering, legacy, latch, stairs;
	int departure, arrival;
	float lift;
	int duration() const {
		return stairs ? (phase == ARRIVE ? 15 : 11) : DURATION;
	}
	float start_x, start_z, swing;
	uint64_t stamp;

	static float ease(float v) {
		v = fminf(1.f, v);
		return v * v * (3 - 2 * v);
	}
	float progress() const {
		float t = float(tick) / duration();
		return phase == LEAVE ? t : 1 - t;
	}
	int gain() const {
		if (phase == IDLE) {
			return 32;
		}
		if (phase == BLACK) {
			return 0;
		}
		int light = phase == LEAVE ? duration() - tick : tick;
		return light >= FADE ? 32 : (32 * light + FADE / 2) / FADE;
	}
	bool outside() const {
		return !stairs && ((phase == LEAVE && entering) || (phase == ARRIVE && !entering));
	}
};
static DoorPassage door_pass;

static bool door_busy() {
	return door_pass.phase != DoorPassage::IDLE;
}
static bool stair_link(const Event &e) {
	return e.kind == WARP && (e.range & 1023) == STAIR_LINK;
}
static int door_approach(const Event &e) {
	if (stair_link(e)) {
		return 2;
	}
	return (maps[game.map].flags & INDOORS) && !(e.range & NORTH_MAT) ? 0 : 2;
}
static void begin_door(int j) {
	const Event &e = maps[game.map].events[j];
	if (!lua_event(j)) {
		door_pass.latch = true;
		door_pass.facing = door_approach(e);
		return;
	}
	event_audio(j);
	auto &d = door_pass;
	d = {};
	d.phase = DoorPassage::LEAVE;
	d.stairs = stair_link(e);
	if (d.stairs) {
		d.departure = e.sx;
		d.arrival = e.sy;
	}
	d.entering = !(maps[game.map].flags & INDOORS);
	d.legacy = e.range & NORTH_MAT;
	d.facing = door_approach(e);
	d.target = e.ref;
	d.dx = e.dx;
	d.dy = e.dy;
	d.street_x = d.entering ? e.x : e.dx;
	d.street_z = d.entering ? e.y : e.dy - 1;
	d.start_x = walk.x;
	d.start_z = walk.z;
	d.stamp = motion_clock;
	walk.turn = walk.align = 0;
	walk.speed = walk.lean = 0;
	walk.stamp = motion_clock;
	running = false;
}

// Crossing a threshold sideways leaves it armed. This also works after
// restoring a save or closing a menu on the tile. Use the field camera axes.
static bool door_input(uint32_t held, circlePosition pad) {
	float x = pad.dx, z = -pad.dy;
	if (x * x + z * z < 156.f * 156.f * .28f * .28f) {
		x = !!(held & KEY_DRIGHT) - !!(held & KEY_DLEFT);
		z = !!(held & KEY_DDOWN) - !!(held & KEY_DUP);
	}
	float c = cosf(orbit), s = sinf(orbit);
	float u = x * c + z * s, v = z * c - x * s;
	int dir = fabsf(v) > fabsf(u) ? (v > 0 ? 0 : 2) : -1;
	if (door_pass.latch) {
		if (dir == door_pass.facing) {
			walk.stamp = motion_clock;
			return true;
		}
		door_pass.latch = false;
	}
	if (dir < 0 || step || walk.trick) {
		return false;
	}
	const Map &m = maps[game.map];
	for (int j = 0; j < m.n; j++) {
		const Event &e = m.events[j];
		if (((e.range & SINGLE_DOOR) || stair_link(e)) && warp_at(&e, game.x, game.y) && dir == door_approach(e)) {
			begin_door(j);
			return true;
		}
	}
	return false;
}

// Run on the 30 Hz motion clock even at 40 or 60 Hz presentation. A map
// swap is allowed only after one fully black frame reached both LCDs.
static void advance_door() {
	auto &d = door_pass;
	if (d.phase == DoorPassage::BLACK) {
		enter_map(d.target, d.dx, d.dy, false);
		if (stream_error || game.map != d.target) {
			d = {};
			return;
		}
		d.phase = DoorPassage::ARRIVE;
		d.stamp = motion_clock;
		d.tick = 0;
	}
	d.tick = min2(d.duration(), (motion_clock - d.stamp) / SYSCLOCK_ARM11);
	d.swing = d.outside() ? DoorPassage::ease(2 * d.progress()) : 0;
	walk.stamp = motion_clock;
}

// Motion stays on the runner and first tread. The destination tile remains
// south of the return trigger and the streamed world swaps only at black.
static void stair_pose() {
	auto &d = door_pass;
	bool leave = d.phase == DoorPassage::LEAVE;
	int side = leave ? d.departure : d.arrival;
	float t = d.progress();
	float turn = side ? DoorPassage::ease(fmaxf(0, (t - (leave ? 0.f : .55f)) / (leave ? 1.f : .45f))) : 0.f;
	float dir = (side & 1) ? 1.f : -1.f;
	float reach = .85f * turn;
	float settle = leave ? 1 - DoorPassage::ease(t * 3) : 0;
	walk.x = game.x + reach * dir + (d.start_x - game.x) * settle;
	walk.z = game.y + (leave ? (d.start_z - game.y) * settle : -DoorPassage::ease(t / (side ? .55f : 1.f)));
	d.lift = (side <= 2 ? .24f : -.11f) * DoorPassage::ease(fmaxf(0, (reach - .41f) / .31f));
	face = leave ? 2 : 0;
	float swivel = DoorPassage::ease(turn * 3.f);
	walk.heading = walk.course = (face - dir * swivel) * 1.57079633f;
	walk.cycle = float(d.tick) / d.duration() * (leave ? 1.f : 1.8f);
	walk.moving = true;
	walk.sneaking = false;
	follow_player();
}

static void door_pose(float offset, float depth) {
	if (door_pass.stairs) {
		stair_pose();
		return;
	}
	const auto &d = door_pass;
	bool leave = d.phase == DoorPassage::LEAVE;
	float v = d.progress();
	float x = game.x, z = game.y;
	if (d.outside()) {
		x += offset * DoorPassage::ease(v / .65f);
		z -= (depth + .38f + !leave) * v;
	} else {
		z += (d.legacy ? -1 : 1) * (leave ? .60f : 1.60f) * v;
	}
	if (leave) {
		float settle = 1 - DoorPassage::ease((1 - v) * 2.5f);
		x += (d.start_x - game.x) * settle;
		z += (d.start_z - game.y) * settle;
	}
	face = leave ? d.facing : (d.entering && !d.legacy ? 2 : 0);
	walk.heading = walk.course = face * 1.57079633f;
	walk.x = x;
	walk.z = z;
	walk.cycle = float(d.tick) / DoorPassage::DURATION * (leave ? 1.f : 1.65f);
	walk.moving = true;
	walk.sneaking = false;
	follow_player();
}

static void fade_door(Pixel *lcd, int n, unsigned gain) {
	if (gain >= 32) {
		return;
	}
	for (int i = 0; i < n; i++) {
		unsigned p = lcd[i];
		lcd[i] = ((((p & 0xf81f) * gain) >> 5) & 0xf81f) | ((((p & 0x7e0) * gain) >> 5) & 0x7e0);
	}
}
static void present_door(Pixel *upper, Pixel *lower) {
	auto &d = door_pass;
	fade_door(upper, 400 * 240, d.gain());
	fade_door(lower, 320 * 240, d.gain());
	if (d.tick != d.duration()) {
		return;
	}
	if (d.phase == DoorPassage::LEAVE) {
		d.phase = DoorPassage::BLACK;
	} else {
		d.phase = DoorPassage::IDLE;
		d.latch = true;
		d.swing = 0;
		walk.cycle = 0;
		walk.moving = false;
		walk.x = game.x;
		walk.z = game.y;
		walk.stamp = motion_clock;
	}
}

#endif // SINGLE_DOOR_H
