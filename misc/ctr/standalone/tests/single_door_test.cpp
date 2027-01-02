/**************************************************************************/
/*  single_door_test.cpp                                                  */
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

#include "../door_mesh.h"
#include <cassert>
#include <cmath>
#include <cstdint>

// Host fixture for the same motion clock and page swap used on the 3DS.
using Pixel = uint16_t;
enum { KEY_DUP = 1,
	KEY_DRIGHT = 2,
	KEY_DDOWN = 4,
	KEY_DLEFT = 8,
	INDOORS = 1,
	WARP = 3,
	STAIR_LINK = 258,
	SINGLE_DOOR = 8192,
	NORTH_MAT = 16384,
	SYSCLOCK_ARM11 = 100 };
struct circlePosition {
	int dx, dy;
};
struct Event {
	int x, y, range, ref, dx, dy;
	int kind = WARP, sx = 0, sy = 0;
};
struct Map {
	int flags, n;
	Event *events;
};
static Event outside{ 3, 5, SINGLE_DOOR, 1, 7, 8 }, inside{ 7, 9, SINGLE_DOOR, 0, 3, 6 };
static Map maps[] = { { 0, 1, &outside }, { INDOORS, 1, &inside } };
static struct {
	int map, x, y;
} game;
static struct {
	int turn, align, trick;
	float x, z, speed, lean, heading, course, cycle;
	bool moving, sneaking;
	uint64_t stamp;
} walk;
static float orbit;
static uint64_t motion_clock;
static bool stream_error, running, allow = true;
static int face, step, sounds, calls, transfers;
static Pixel top[400 * 240], bottom[320 * 240];
static bool warp_at(const Event *e, int x, int y) {
	return x == e->x && y == e->y;
}
static bool lua_event(int) {
	++calls;
	return allow;
}
static void event_audio(int) {
	++sounds;
}
static void follow_player() {}
static int min2(int a, int b) {
	return a < b ? a : b;
}
static void enter_map(int id, int x, int y, bool first) {
	assert(!first && !top[0] && !bottom[0]);
	if (!stream_error) {
		game = { id, x, y };
	}
	++transfers;
}
#include "../single_door.h"

static void frame(int ticks) {
	motion_clock += ticks * SYSCLOCK_ARM11;
	advance_door();
	if (!door_busy()) {
		return;
	}
	door_pose(.25f, .52f);
	top[0] = bottom[0] = 0xffff;
	present_door(top, bottom);
	assert(top[0] == bottom[0]);
}

static void cross(int key, int target, int x, int y) {
	int count = transfers;
	assert(!door_input(KEY_DRIGHT, {}));
	assert(!door_input(0, { 0, 0 }));
	assert(door_input(key, {}));
	assert(door_busy());
	frame(11);
	assert(top[0] == 0xffff && door_pass.swing == (target ? 1 : 0));
	frame(7);
	assert(top[0] && top[0] != 0xffff);
	frame(4);
	assert(!top[0] && transfers == count && game.map != target);
	frame(1);
	assert(!top[0] && transfers == count + 1 && game.map == target);
	frame(9);
	assert(top[0] == 0xffff && door_busy());
	frame(13);
	assert(!door_busy() && !door_pass.swing && !walk.moving);
	assert(face == (target ? 2 : 0));
	assert(game.x == x && walk.x == x && game.y == y && walk.z == y);
	assert(door_input(key, {}) && !door_busy());
	assert(!door_input(0, {}) && !door_pass.latch);
}

static void geometry() {
	struct Vertex {
		struct {
			float x, y, z;
		} p;
	};
	Vertex v[24] = {};
	auto quad = [&](int i, float x, float z, float x2, float z2) {
		v[i] = v[i + 3] = { { x, 0, z } };
		v[i + 1] = { { x, 2, z } };
		v[i + 2] = v[i + 4] = { { x2, 2, z2 } };
		v[i + 5] = { { x2, 0, z2 } };
	};
	quad(0, -.7f, -.3f, .7f, -.3f);
	quad(6, -.7f, 0, -.7f, .1f);
	quad(12, -.7f, .1f, .7f, .1f);
	quad(18, .7f, 0, .7f, .1f);
	DoorMesh m{};
	assert(m.find(v, 24, 1, 0, -1));
	assert(m.first == 6 && m.end == 24 && m.back == 0 && m.after == 6);
	assert(m.center == 0 && m.right == .7f && m.depth == 1);
	assert(!m.find(v + 6, 18, 1, 0, -1)); // no backing
	assert(!m.find(v, 24, 1, 3, -1)); // other placement
}

static void floor_change(int from, int to) {
	door_pass = {};
	stream_error = false;
	maps[0].flags = INDOORS;
	outside = { 3, 5, STAIR_LINK | (1 << 10), 1, 7, 8, WARP, from, to };
	inside = { 7, 7, STAIR_LINK, 0, 3, 6, WARP, to, from };
	assert(stair_link(outside) && stair_link(inside));
	game = { 0, 3, 5 };
	walk.x = 3;
	walk.z = 5;
	int count = transfers, audio = sounds;
	assert(!door_input(KEY_DRIGHT, {}) && !door_input(KEY_DDOWN, {}));
	assert(door_input(KEY_DUP, {}) && door_busy());
	frame(8);
	assert(top[0] && top[0] != 0xffff && !door_pass.swing && !door_pass.outside());
	if (from) {
		assert((walk.x > 3) == !!(from & 1));
		assert((door_pass.lift > 0) == (from <= 2));
	}
	frame(3);
	assert(!top[0] && transfers == count);
	frame(1);
	assert(!top[0] && transfers == count + 1 && game.map == 1);
	frame(15);
	assert(!door_busy() && walk.x == 7 && walk.z == 8 && !door_pass.lift && face == 0);
	assert(door_input(KEY_DUP, {}) && !door_busy());
	assert(!door_input(0, {}) && !door_pass.latch);
	game.y = 7;
	walk.z = 7;
	assert(door_input(KEY_DUP, {}));
	frame(11);
	frame(1);
	frame(15);
	assert(!door_busy() && game.map == 0 && game.y == 6 && game.x == 3 && sounds == audio + 2);
	assert(transfers == count + 2);
	inside.range = 257;
	assert(!stair_link(inside));
	inside.range = STAIR_LINK;
	inside.kind = 0;
	assert(!stair_link(inside));
}

int main() {
	geometry();
	game = { 0, 3, 5 };
	walk.x = 3;
	walk.z = 5;
	assert(!door_input(KEY_DDOWN, {}));
	allow = false;
	assert(door_input(0, { 0, 156 }) && !door_busy() && !sounds);
	assert(door_input(KEY_DUP, {}) && calls == 1);
	assert(!door_input(0, {}));
	allow = true;
	cross(KEY_DUP, 1, 7, 8);
	walk.z = game.y = 9;
	assert(!door_input(KEY_DUP, {}));
	cross(KEY_DDOWN, 0, 3, 6);
	assert(calls == 3 && sounds == 2 && transfers == 2);
	inside.range |= NORTH_MAT;
	game = { 1, 7, 9 };
	walk.x = 7;
	walk.z = 9;
	assert(!door_input(KEY_DDOWN, {}));
	assert(door_input(KEY_DUP, {}));
	frame(22);
	stream_error = true;
	frame(1);
	assert(!door_busy() && game.map == 1);
	floor_change(1, 3);
	floor_change(2, 4);
	floor_change(0, 0);
	floor_change(3, 1);
	floor_change(4, 2);
}
