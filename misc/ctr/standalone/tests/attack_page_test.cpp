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

#include "../move_presentation.h"

#include <cassert>

int main() {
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
