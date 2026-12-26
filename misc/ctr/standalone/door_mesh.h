/**************************************************************************/
/*  door_mesh.h                                                           */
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

#ifndef DOOR_MESH_H
#define DOOR_MESH_H
#include <math.h>

// Match the rigid door assembly in an imported building, in tile units.
// A pair of full-height vertical edges alone is insufficient (windows,
// posts). Require a distinct, matching closure behind the moving panel.
// No model IDs, triangle numbers or CPU pointers survive a map change.
struct DoorMesh {
	int first, end, back, after;
	float left, right, rear, front, height, center, depth;
	struct Bounds {
		float l, r, b, t, z, f;
	};
	template <class Vertex>
	static Bounds triangle(const Vertex *p, int i, float scale) {
		auto a = p[i].p, b = p[i + 1].p, c = p[i + 2].p;
		return { scale * fminf(a.x, fminf(b.x, c.x)), scale * fmaxf(a.x, fmaxf(b.x, c.x)),
			scale * fminf(a.y, fminf(b.y, c.y)), scale * fmaxf(a.y, fmaxf(b.y, c.y)),
			scale * fminf(a.z, fminf(b.z, c.z)), scale * fmaxf(a.z, fmaxf(b.z, c.z)) };
	}
	static bool edge(Bounds q) {
		return q.l == q.r && q.b < .21f && q.t >= 1.75f && q.t <= 3.4f && q.f - q.z >= .035f && q.f - q.z < .32f;
	}
	bool part(Bounds q) const {
		return q.l >= left - .005f && q.r <= right + .005f && q.z >= rear - .04f && q.f <= front + .3f && q.t <= 3.45f && q.b >= -.08f;
	}
	bool cover(Bounds q, float plane) const {
		return q.z == plane && q.f == plane && q.l >= left - .12f && q.r <= right + .12f && q.b >= -.08f && q.t <= height + .14f;
	}
	template <class Vertex>
	bool closure(const Vertex *p, int n, float scale) {
		for (int i = 0; i < n;) {
			if (i == first) {
				i = end;
				continue;
			}
			auto q = triangle(p, i, scale);
			int start = i;
			i += 3;
			if (q.z >= rear - .006f || q.z < rear - .90f || !cover(q, q.z)) {
				continue;
			}
			while (i < n && i != first) {
				auto b = triangle(p, i, scale);
				if (!cover(b, q.z)) {
					break;
				}
				q.l = fminf(q.l, b.l);
				q.r = fmaxf(q.r, b.r);
				q.b = fminf(q.b, b.b);
				q.t = fmaxf(q.t, b.t);
				i += 3;
			}
			if (i - start >= 6 && q.l <= left + .02f && q.r >= right - .02f && q.b <= .16f && q.t >= height - .10f) {
				back = start;
				after = i;
				return true;
			}
		}
		return false;
	}
	template <class Vertex>
	bool find(const Vertex *p, int n, float scale, float x, float z) {
		if (n < 24 || n % 3) {
			return false;
		}
		float distance = 1.f;
		bool found = false;
		for (int i = 0; i + 2 < n; i += 3) {
			auto a = triangle(p, i, scale);
			if (!edge(a) || fabsf(x + a.l) > 2.15f || z + a.z > .1f || z + a.z < -3.5f) {
				continue;
			}
			for (int j = i + 3; j + 2 < n && j - i <= 3 * 256; j += 3) {
				auto b = triangle(p, j, scale);
				float width = fabsf(a.l - b.l);
				if (!edge(b) || width < 1.02f || width > 2.1f || a.z != b.z || a.f != b.f || a.t != b.t || a.b != b.b) {
					continue;
				}
				DoorMesh m = {};
				m.left = fminf(a.l, b.l);
				m.right = fmaxf(a.l, b.l);
				m.front = a.f;
				m.rear = a.z;
				m.center = x + (a.l + b.l) * .5f;
				if (fabsf(m.center) >= distance) {
					continue;
				}
				m.first = i;
				m.end = i + 3;
				while (m.first && m.part(triangle(p, m.first - 3, scale))) {
					m.first -= 3;
				}
				while (m.end < n && m.part(triangle(p, m.end, scale))) {
					m.end += 3;
				}
				if (m.end <= j || m.end - m.first < 18) {
					continue;
				}
				for (int k = m.first; k < m.end; k += 3) {
					auto v = triangle(p, k, scale);
					m.height = fmaxf(m.height, v.t);
					m.rear = fminf(m.rear, v.z);
				}
				m.depth = -(z + m.rear);
				if (!m.closure(p, n, scale)) {
					continue;
				}
				distance = fabsf(m.center);
				*this = m;
				found = true;
				break;
			}
		}
		return found;
	}
};
#endif // DOOR_MESH_H
