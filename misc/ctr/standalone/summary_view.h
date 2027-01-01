/**************************************************************************/
/*  summary_view.h                                                        */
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

#ifndef SUMMARY_VIEW_H
#define SUMMARY_VIEW_H

#include <math.h>
#include <stdint.h>

// Fit the first posed mesh in the space between the party strip and the
// nameplate. Keep this projection fixed through both idles and page changes.
struct SummaryView {
	static constexpr float yaw = .48f, pitch = .09f, distance = 6.f;
	float lens, vertical, horizontal;
	int top, foot_x, foot_y, radius;

	template <typename Vertex>
	void fit(const Vertex *vertices, int count, int strip_bottom, const uint16_t *indices = nullptr) {
		const float s = sinf(yaw), c = cosf(yaw), e = sinf(pitch), h = cosf(pitch);
		float left = 1e6f, right = -1e6f, low = 1e6f, high = -1e6f;
		for (int i = 0; i < count; ++i) {
			const auto &p = vertices[indices ? indices[i] : i].p;
			const float z = s * p.x + c * p.z;
			const float w = distance - h * z - e * p.y;
			const float x = (c * p.x - s * p.z) / w;
			const float y = (h * p.y - e * z) / w;
			left = fminf(left, x);
			right = fmaxf(right, x);
			low = fminf(low, y);
			high = fmaxf(high, y);
		}
		const float bottom = 190.f;
		const float scale = fminf(298.f / fmaxf(.001f, right - left), (bottom - strip_bottom - 20.f) / fmaxf(.001f, high - low));
		lens = scale / 120.f;
		// The 3DS framebuffer is rotated. Clip X points up and Y points left.
		vertical = 1 - (bottom + strip_bottom) / 240.f - (high + low) * .5f * lens;
		horizontal = (right + left) * .3f * lens;
		top = strip_bottom;

		// Center the contact shadow on the lowest part of the silhouette.
		// A long tail can put the feet well away from the bounding-box center.
		float min_x = right, max_x = left;
		for (int i = 0; i < count; ++i) {
			const auto &p = vertices[indices ? indices[i] : i].p;
			const float z = s * p.x + c * p.z;
			const float w = distance - h * z - e * p.y;
			if ((h * p.y - e * z) / w > low + .055f * (high - low)) {
				continue;
			}
			float x = (c * p.x - s * p.z) / w;
			min_x = fminf(min_x, x);
			max_x = fmaxf(max_x, x);
		}
		foot_x = (int)roundf(200 + (min_x + max_x - left - right) * scale * .5f);
		foot_y = (int)roundf((bottom + strip_bottom + (high - low) * scale) * .5f);
		radius = (int)fminf(75.f, fmaxf(23.f, (max_x - min_x) * scale * .6f + 9.f));
	}
};

#endif // SUMMARY_VIEW_H
