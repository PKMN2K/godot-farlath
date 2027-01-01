/**************************************************************************/
/*  summary_view_test.cpp                                                 */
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

#include "../summary_view.h"

#include <cassert>
#include <initializer_list>

struct Vertex {
	struct {
		float x, y, z;
	} p;
};

static void check(const Vertex *model, int n, int strip) {
	SummaryView view;
	view.fit(model, n, strip);
	float left = 400, right = 0, low = 240, high = 0;
	for (int i = 0; i < n; ++i) {
		auto p = model[i].p;
		float z = sinf(view.yaw) * p.x + cosf(view.yaw) * p.z;
		float forward = z * cosf(view.pitch) + p.y * sinf(view.pitch);
		float scale = view.lens * 120 / (view.distance - forward);
		float x = 200 * (1 - view.horizontal) + scale * (cosf(view.yaw) * p.x - sinf(view.yaw) * p.z);
		float y = 120 * (1 - view.vertical) - scale * (cosf(view.pitch) * p.y - sinf(view.pitch) * z);
		assert(x >= 50 && x <= 350 && y >= strip + 9 && y <= 181);
		left = fminf(left, x);
		right = fmaxf(right, x);
		low = fminf(low, y);
		high = fmaxf(high, y);
	}
	assert(view.top == strip && view.foot_y <= 180 && view.foot_y > strip);
	assert(view.foot_x >= left - 1 && view.foot_x <= right + 1);
	assert(view.radius >= 23 && view.radius <= 75);
	assert(fabsf(left + right - 400) < .01f);
	assert(fabsf(low + high - strip - 190) < .01f);
	assert(right - left >= 297 || high - low >= 169 - strip);
}

int main() {
	const Vertex tall[] = { { { .12f, -.02f, .2f } }, { { -.06f, .98f, .08f } }, { { -.24f, .57f, -.35f } } };
	const Vertex wide[] = { { { -.52f, 0, .4f } }, { { .48f, .08f, -.5f } }, { { -.2f, .18f, 0 } } };
	for (int strip : { 0, 45, 63 }) {
		check(tall, 3, strip);
		check(wide, 3, strip);
		// Holes left by a shared pose must never affect framing or shadow.
		const Vertex shared[] = { wide[0], wide[1], { { 70, -20, 0 } }, wide[2] };
		const uint16_t indices[] = { 0, 1, 0, 3 };
		SummaryView expected, actual;
		expected.fit(wide, 3, strip);
		actual.fit(shared, 4, strip, indices);
		assert(expected.lens == actual.lens && expected.vertical == actual.vertical && expected.horizontal == actual.horizontal);
		assert(expected.foot_x == actual.foot_x && expected.foot_y == actual.foot_y && expected.radius == actual.radius);
	}
	return 0;
}
