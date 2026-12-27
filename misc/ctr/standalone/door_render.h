/**************************************************************************/
/*  door_render.h                                                         */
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

#ifndef DOOR_RENDER_H
#define DOOR_RENDER_H
#include "door_mesh.h"

static DoorMesh active_leaf;
static int active_building = -1;

// Resolve once, after begin_scene has made the correct page resident.
// Bind to a placement, not a model slot shared by identical houses.
static void prepare_door() {
	auto &d = door_pass;
	if (!d.outside()) {
		active_building = -1;
		door_pose(0, 0);
		return;
	}
	const Map &m = maps[game.map];
	if (active_building == -1) {
		active_building = -2;
		active_leaf = {};
		active_leaf.depth = .52f;
		float best = 9.f;
		for (int i = 0; i < m.placement_count; i++) {
			unsigned p = m.placements[i];
			int local = p & 255;
			const ObjectBrush &brush = m.palette[local];
			int w = object_width(brush.descriptor), h = object_depth(brush.descriptor);
			float x = ((p >> 8) & 255) + (w - 1) * .5f - d.street_x;
			float z = (p >> 16) + (h - 1) * .5f - d.street_z;
			if (fabsf(x) > w * .5f + 1 || z > 0 || z < -h * .5f - 4) {
				continue;
			}
			const Mesh &mesh = meshes[model_slot[local]];
			if (mesh.height * brush.scale < 1.75f) {
				continue;
			}
			DoorMesh candidate;
			if (candidate.find(stream + mesh.start, mesh.n, brush.scale, x, z)) {
				float score = fabsf(candidate.center) + .12f * candidate.depth;
				if (score < best) {
					best = score;
					active_leaf = candidate;
					active_building = i;
				}
			}
		}
	}
	door_pose(active_leaf.center, active_leaf.depth);
}

static void draw_building(int id, float x, float y, float z, float scale) {
	const Mesh &mesh = meshes[id];
	const DoorMesh &m = active_leaf;
	int a = m.back, b = m.after, c = m.first, d = m.end;
	if (c < a) {
		a = m.first;
		b = m.end;
		c = m.back;
		d = m.after;
	}
	transform(x, y, z, 0, scale);
	surface_light(mesh.normals, false, .55f);
	draw(mesh.start, a, mesh.tex);
	draw(mesh.start + b, c - b, mesh.tex);
	draw(mesh.start + d, mesh.n - d, mesh.tex);
	float angle = -1.53589f * door_pass.swing;
	float s = sinf(angle), q = 1 - cosf(angle);
	transform(x + m.right * q - m.rear * s, y, z + m.rear * q + m.right * s, angle, scale);
	surface_light(mesh.normals, false, .55f);
	draw(mesh.start + m.first, m.end - m.first, mesh.tex);
	surface_light(false);
}

// An unpainted linked tile gets a complete door of its own. Never put
// a second door over an authored facade, even if it cannot be separated.
static bool bare_threshold(const Map &map, const Event &v) {
	for (int i = 0; i < map.placement_count; i++) {
		unsigned p = map.placements[i];
		int z = p >> 16, x = (p >> 8) & 255;
		if (z > v.y) {
			break;
		}
		unsigned brush = map.palette[p & 255].descriptor;
		if (x <= v.x + 1 && x + object_width(brush) >= v.x && z + object_depth(brush) >= v.y - 2) {
			return false;
		}
	}
	return true;
}

static void plain_door(float x, float y, float z, float swing, int &start) {
	sendBatch(start, &paper);
	int panel = cursor3d;
	box(-.7f, 0, .06f, 1.4f, 2.28f, .12f, 0x925036);
	box(-.7f, 1.25f, .135f, 1.1f, .85f, .035f, 0x613c34);
	box(-.7f, 1.34f, .16f, .94f, .68f, .03f, 0xacd7de);
	box(-.7f, .21f, .15f, 1.08f, .65f, .04f, 0xb46a42);
	puff(-1.19f, 1.05f, .21f, .09f, .09f, .085f, 0xffc961, 2);
	transform(x + .7f, y, z, -1.53589f * swing, 1);
	sendBatch(panel, &paper);
	transform(0, 0, 0, 0, 1);
	start = cursor3d;
	for (int side = -1; side <= 1; side += 2) {
		box(x + side * .78f, y, z, .16f, 2.38f, .27f, 0x704839);
	}
	box(x, y + 2.28f, z, 1.77f, .19f, .32f, 0x915038);
	box(x, y, z, 1.49f, .06f, .38f, 0xe0b07a);
	box(x, y, z - 1.65f, 1.5f, 2.35f, .05f, 0x242238);
	box(x, y, z - .83f, 1.48f, .05f, 1.66f, 0x393242);
}

static void door_threshold(const Event &v, float y, int &start) {
	const auto &d = door_pass;
	if (active_building >= 0 && d.swing && v.x == d.street_x && v.y == d.street_z) {
		float x = v.x + active_leaf.center, lip = v.y - active_leaf.depth;
		float width = fmaxf(2.42f, active_leaf.right - active_leaf.left + .7f);
		box(x, y, lip - 1.72f, width, active_leaf.height + .6f, .04f, 0x242238);
		box(x, y, lip - .87f, width, .065f, 1.76f, 0x393242);
	} else if (!(maps[game.map].flags & INDOORS)) {
		if (bare_threshold(maps[game.map], v)) {
			float swing = (v.x == d.street_x && v.y == d.street_z) ? d.swing : 0;
			plain_door(v.x, y, v.y - .52f, swing, start);
		}
	} else {
		// Leave authored room floors and painted runners alone.
		if (!maps[game.map].placement_count) {
			box(v.x, y + .01f, v.y, 1.5f, .025f, .8f, 0x743933);
			box(v.x, y + .035f, v.y, 1.34f, .01f, .64f, 0xd46a4e);
		}
	}
}
#endif // DOOR_RENDER_H
