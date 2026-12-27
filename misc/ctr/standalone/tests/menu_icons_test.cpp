/**************************************************************************/
/*  menu_icons_test.cpp                                                   */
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

#include <cassert>
#include <cstdint>
#include <cstring>

static int reads;
static unsigned frame_size;
static bool readable = true;

static bool stream_read(uint64_t at, void *dst, unsigned size) {
	if (size == 88 * 88 * 4) {
		assert(at == 9000 + 151 * 8 * frame_size + 150 * size);
		memset(dst, 151, size);
		return readable;
	}
	assert(at >= 9000 && size == 8 * frame_size && (at - 9000) % size == 0);
	reads++;
	if (!readable) {
		return false;
	}
	for (unsigned i = 0; i < 8; ++i) {
		auto *cell = static_cast<uint8_t *>(dst) + frame_size * i;
		memset(cell, i, frame_size);
		cell[0] = (at - 9000) / size + 1;
	}
	return true;
}

#include "../menu_icons.h"

static void check_bank(unsigned width) {
	using namespace MenuIcons;
	reads = 0;
	frame_size = width * width * 4;
	const unsigned length = COUNT * CYCLE * frame_size;
	clear();
	assert(!number(0));
	assert(!configure(length + 1));
	assert(configure(length) && side == width && !portraits && bytes == length);
	const uint8_t ids[] = { 151, 0, 1, 1 };
	numbers = ids;
	entries = 4;
	base = 9000;
	assert(!number(-1) && number(0) == 151 && !number(1) && number(2) == 1 && !number(4));
	assert(!portrait(151));
	assert(configure(length + COUNT * STILL) && portraits && side == width && bytes == length);
	assert(portrait(151)[STILL - 1] == 151 && !portrait(152));
	assert(!cell(0, 0) && !cell(152, 0) && !cell(1, 8));
	for (int dex = 1; dex <= 151; ++dex) {
		for (unsigned phase = 0; phase < 8; ++phase) {
			auto *p = cell(dex, phase);
			assert(p && p[0] == dex && p[frame_size - 1] == phase);
		}
	}
	assert(reads == 151);
	for (int dex = 146; dex <= 151; ++dex) {
		assert(cell(dex, 0)[0] == dex);
	}
	assert(reads == 151);
	readable = false;
	assert(!cell(25, 0));
	readable = true;
	assert(cell(25, 0)[0] == 25);

	// The same species in another slot must start a fresh idle loop.
	for (unsigned i = 0; i <= 8; ++i) {
		assert(cursor.sample(3, 2, 1, 100 + i, 4000 + i * 100) == i % 8);
	}
	assert(cursor.sample(3, 3, 1, 109, 4900) == 0);
	assert(cursor.sample(3, 3, 1, 110, 4999) == 0);
	assert(cursor.sample(3, 3, 1, 111, 5000) == 1);
	assert(cursor.sample(3, 3, 1, 113, 5100) == 0);
	assert(cursor.sample(4, 3, 1, 114, 5200) == 0);
	assert(cursor.sample(4, 3, 2, 115, UINT32_MAX - 49) == 0);
	assert(cursor.sample(4, 3, 2, 116, 50) == 1);
	clear();
	assert(!number(0) && side == SIDE && !portraits);
	assert(configure(length) && cell(25, 0) && reads == 154);
}

int main() {
	static_assert(MenuIcons::LENGTH == 4348800);
	static_assert(MenuIcons::WIDE_LENGTH == 11132928);
	check_bank(30);
	check_bank(48);
	check_bank(30);
}
