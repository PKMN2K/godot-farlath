/**************************************************************************/
/*  trainer_skin.h                                                        */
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

#ifndef TRAINER_SKIN_H
#define TRAINER_SKIN_H

static BattlePoseCache battle_poses;

// One small window per active lane keeps interpolated poses contiguous
// even when two consecutive samples straddle a content boundary.
static const float *pose_window(int id, int slot, int first) {
	// Keep the existing 48 KiB per lane. Large rigs cache fewer samples,
	// including the next sample needed for interpolation across a page.
	enum { WINDOW = 16,
		WINDOW_JOINTS = 1024 };
	_Static_assert(WINDOW_JOINTS >= TRAINER_BONES * 2, "Two poses must fit in a window.");
	typedef struct {
		const TrainerClip *clip;
		int first, end;
		float values[WINDOW_JOINTS * 12];
	} Window;
	static Window windows[LANES];
	static int next;
	const TrainerMotion *rig = motions + id;
	const TrainerClip *clip = rig->slot + slot;
	int stride = rig->bones * 12;
	if (clip->matrices) {
		return clip->matrices + first * stride;
	}
	if ((!paged_world && id <= art_count) || !rig->weights) {
		return NULL;
	}
	int second = min2(clip->samples - 1, first + 1);
	BattlePoseCache::Clip *saved = nullptr;
	if (mode == BATTLE && arena_active && fight.foes == 3 && (slot == PET_IDLE || slot == PET_ALT || slot == PET_HIT || (slot >= PET_SPECIAL && slot < PET_SPECIAL + 3))) {
		saved = battle_poses.acquire(clip, clip->samples, stride);
		if (saved) {
			if (const float *pair = saved->pair(first, second, stride)) {
				return pair;
			}
		}
	}
	const float *overlap = nullptr;
	for (int i = 0; i < LANES; i++) {
		const Window *w = windows + i;
		if (w->clip == clip && first >= w->first && first < w->end) {
			overlap = w->values + (first - w->first) * stride;
			if (second < w->end) {
				return overlap;
			}
		}
	}
	Window *w = windows + next;
	next = (next + 1) % LANES;
	w->clip = NULL;
	w->first = first;
	const int capacity = min2(WINDOW, WINDOW_JOINTS / rig->bones);
	// Bound field refills as well as battler reads at 30 FPS. An idle
	// or walk page can otherwise consume the next paired presentation.
	const PoseRead read(first, clip->samples, capacity, overlap != nullptr, mode == BATTLE || render_fps == 30);
	w->end = read.end;
	if (overlap) {
		memmove(w->values, overlap, stride * sizeof(float));
	}
	float *dst = w->values + (read.from - first) * stride;
	int n = (read.end - read.from) * stride;
	if (!stream_read(partner_data[id].clip[slot] + read.from * stride * sizeof(float), dst, n * sizeof(float))) {
		return NULL;
	}
	// IEEE-754 magnitudes compare in unsigned order. Check both signs,
	// infinities and NaNs without two floating point compares per value.
	for (int i = 0; i < n; i++) {
		uint32_t bits;
		memcpy(&bits, dst + i, sizeof(bits));
		if ((bits & 0x7fffffff) > 0x47c35000u) { // 100000.f
			stream_error = true;
			return NULL;
		}
	}
	if (saved) {
		saved->store(first, w->end, stride, w->values);
	}
	w->clip = clip;
	return w->values;
}

// Resolve while the exact interpolated palette and corners are both live.
// Cache in model space so two lanes sharing a pose keep their own transforms.
static Point posed_socket(const AttackSocket &socket, const WorldVertex *vertices, const float *palette, const Mesh *mesh = nullptr) {
	if (socket.second != AttackSocket::JOINT) {
		const Point &a = vertices[mesh ? mesh->corner(socket.first) : socket.first].p;
		const Point &b = vertices[mesh ? mesh->corner(socket.second) : socket.second].p;
		return pt((a.x + b.x) * .5f, (a.y + b.y) * .5f, (a.z + b.z) * .5f);
	}
	const float *m = palette + 12 * socket.first;
	return pt(m[0] * socket.x + m[1] * socket.y + m[2] * socket.z + m[3],
			m[4] * socket.x + m[5] * socket.y + m[6] * socket.z + m[7],
			m[8] * socket.x + m[9] * socket.y + m[10] * socket.z + m[11]);
}

// Skin into the dynamic end of the frame buffer. Actors sharing a mesh can
// play different actions without writing into the immutable rest vertices.
static int skin_vertices(int id, int slot, float sample) {
	static float palette[TRAINER_BONES * 12];
	const Mesh *mesh = meshes + id;
	const TrainerMotion *rig = motions + id;
	const TrainerClip *clip = rig->slot + slot;
	if (!clip->samples || !(sample >= 0)) {
		return -1;
	}
	// Reuse a model-space vertex range for identical poses in this frame.
	// Scene transforms still belong to individual lanes.
	if (mode == BATTLE) {
		for (int i = 0; i < skin_count; i++) {
			const SkinRange *cached = &frame_skins[i];
			if (cached->clip == clip && cached->sample == sample) {
				return cached->start;
			}
		}
	}
	if (cursor3d + mesh->n > vertexLimit) {
		return -1;
	}
	int first = min2((int)sample, clip->samples - 1), second = min2(first + 1, clip->samples - 1);
	float t = sample - first;
	const float *a = pose_window(id, slot, first);
	if (!a) {
		return -1;
	}
	const float *b = a + (second - first) * rig->bones * 12;
	for (int i = 0; i < rig->bones * 12; i++) {
		palette[i] = a[i] + (b[i] - a[i]) * t;
	}
	// The entire range already fits. Publish the cursor once, after
	// writing all corners, instead of updating global state per vertex.
	int start = cursor3d;
	const WorldVertex *rest = stream + mesh->start;
	WorldVertex *out = stream + start;
	const uint16_t *source = mesh->pose_source;
	int count = mesh->indices ? mesh->unique : mesh->n;
	for (int k = 0; k < count; k++) {
		int i = mesh->indices ? source[k] : k;
		const WorldVertex *src = rest + i;
		if (!mesh->indices && source && source[i] != i) {
			const WorldVertex &posed = out[source[i]];
			// Keep UVs and unlit face colors per corner. Material effect
			// colors are applied to the expanded range below, as usual.
			out[i] = { posed.p, src->u, src->v, mesh->normals ? posed.rgba : src->rgba };
			continue;
		}
		const Influence *skin = rig->weights + i;
		Point p = src->p, q = { 0 };
		Point normal = { 0 }, posed = { 0 };
		if (mesh->normals) {
			normal = read_vector(src->rgba);
		}
		// Rigid corners dominate the idle poses during the wind-up. A
		// validated full weight leaves no other joint to accumulate.
		if (skin->weight[0] == 255) {
			const float *m = palette + skin->joint[0] * 12;
			q.x = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
			q.y = m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7];
			q.z = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
			if (mesh->normals) {
				posed.x = m[0] * normal.x + m[1] * normal.y + m[2] * normal.z;
				posed.y = m[4] * normal.x + m[5] * normal.y + m[6] * normal.z;
				posed.z = m[8] * normal.x + m[9] * normal.y + m[10] * normal.z;
			}
		} else {
			for (int j = 0; j < 4; j++) {
				if (!skin->weight[j]) {
					continue;
				}
				const float *m = palette + skin->joint[j] * 12;
				float w = skin->weight[j] * (1.f / 255.f);
				q.x += w * (m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3]);
				q.y += w * (m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7]);
				q.z += w * (m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]);
				if (mesh->normals) {
					// Skin the extrusion as a direction, without translation.
					posed.x += w * (m[0] * normal.x + m[1] * normal.y + m[2] * normal.z);
					posed.y += w * (m[4] * normal.x + m[5] * normal.y + m[6] * normal.z);
					posed.z += w * (m[8] * normal.x + m[9] * normal.y + m[10] * normal.z);
				}
				// Validated weights sum to 255. A rigid vertex is done.
				if (skin->weight[j] == 255) {
					break;
				}
			}
		}
		uint32_t color = src->rgba;
		if (mesh->normals) {
			color = (ink_vector(posed) & 0xffffff) | (src->rgba & 0xff000000);
		}
		out[i] = { q, src->u, src->v, color };
	}
	cursor3d += mesh->n;
	if (id < ART_SLOTS && Battler::active[id]) {
		const Battler::View &view = Battler::active[id]->view;
		int first = 0;
		for (unsigned i = 0; i < view.h->surfaces; ++i) {
			int end = first + view.surfaces[i].count;
			if (view.surfaces[i].flags & Battler::EFFECT) {
				for (int j = first; j < end; ++j) {
					stream[start + j].rgba = view.corners[j].color;
				}
			}
			first = end;
		}
	}
	if (mode == BATTLE && skin_count < LANES) {
		SkinRange &range = frame_skins[skin_count++];
		range = { clip, sample, start, {}, {} };
		if (rig->mouth) {
			range.mouth = posed_socket(*rig->mouth, stream + start, palette, mesh);
		}
		if (rig->contact) {
			range.contact = posed_socket(*rig->contact, stream + start, palette, mesh);
		}
	}
	return start;
}

static bool draw_skinned(int id, int slot, float sample, float x, float y, float z, float angle, float size) {
	int start = skin_vertices(id, slot, sample);
	if (start < 0) {
		return false;
	}
	if (id == player && mode != BATTLE && travel == 3) {
		bike_transform(x, y, z, angle, size, .245f);
	} else {
		transform(x, y, z, angle, size);
	}
	draw_model(id, start, x, y, z, size);
	return true;
}
#endif // TRAINER_SKIN_H
