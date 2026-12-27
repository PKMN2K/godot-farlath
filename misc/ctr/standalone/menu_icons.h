/**************************************************************************/
/*  menu_icons.h                                                          */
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

#ifndef MENU_ICONS_H
#define MENU_ICONS_H

// KMI1 data follows the audio bank. Keep just one sheet per party position
// resident so a selected frame never needs an extra RomFS read.
namespace MenuIcons {
constexpr unsigned BANK_MAGIC = 0x31494d4b;
constexpr unsigned COUNT = 151, SIDE = 30, WIDE = 48, CYCLE = 8;
constexpr unsigned CELL = SIDE * SIDE * 4, SHEET = CYCLE * CELL, LENGTH = COUNT * SHEET;
constexpr unsigned PORTRAIT = 88, STILL = PORTRAIT * PORTRAIT * 4;
constexpr unsigned WIDE_CELL = WIDE * WIDE * 4, WIDE_SHEET = WIDE_CELL * CYCLE, WIDE_LENGTH = COUNT * WIDE_SHEET;
// Link this capability marker with the reader, including in stripped builds.
static const volatile char version[] = "KMI1/48";
static unsigned side = SIDE, bytes = LENGTH;
static bool portraits;

// KMI1 uses the payload length as its discriminator. No change to old projects.
static bool configure(unsigned length) {
	constexpr unsigned poses = COUNT * STILL;
	if (version[0] != 'K' || (length != LENGTH && length != LENGTH + poses && length != WIDE_LENGTH && length != WIDE_LENGTH + poses)) {
		return false;
	}
	bool wide = length == WIDE_LENGTH || length == WIDE_LENGTH + poses;
	side = wide ? WIDE : SIDE;
	bytes = wide ? WIDE_LENGTH : LENGTH;
	portraits = length != bytes;
	return true;
}

static int pose_number;
static uint8_t pose[STILL];
static const uint8_t *numbers;
static int entries;
static uint64_t base;
struct Sheet {
	int number;
	uint8_t pixels[WIDE_SHEET];
};
static Sheet cache[6];
static int hand;

struct Cursor {
	int context, row, species;
	uint32_t last, since;
	unsigned sample(int screen, int slot, int id, uint32_t tick, uint32_t now) {
		if (context != screen || row != slot || species != id || (last != tick && tick - last != 1)) {
			context = screen;
			row = slot;
			species = id;
			since = now;
		}
		last = tick;
		return ((now - since) / 100) % CYCLE;
	}
};
static Cursor cursor;

static void clear() {
	side = SIDE;
	bytes = LENGTH;
	portraits = false;
	pose_number = 0;
	numbers = nullptr;
	entries = 0;
	cursor = {};
	hand = 0;
	for (auto &s : cache) {
		s.number = 0;
	}
}

static int number(int id) {
	return numbers && id >= 0 && id < entries ? numbers[id] : 0;
}

static const uint8_t *portrait(int dex) {
	if (!portraits || dex < 1 || dex > (int)COUNT) {
		return nullptr;
	}
	if (pose_number != dex) {
		pose_number = 0;
		if (!stream_read(base + bytes + (dex - 1) * STILL, pose, STILL)) {
			return nullptr;
		}
		pose_number = dex;
	}
	return pose;
}

static const uint8_t *cell(int dex, unsigned phase) {
	if (dex < 1 || dex > (int)COUNT || phase >= CYCLE) {
		return nullptr;
	}
	const unsigned frame_size = side * side * 4;
	const unsigned sheet_size = frame_size * CYCLE;
	for (const auto &s : cache) {
		if (s.number == dex) {
			return s.pixels + phase * frame_size;
		}
	}
	Sheet &s = cache[hand];
	hand = (hand + 1) % 6;
	s.number = 0;
	if (!stream_read(base + (dex - 1) * sheet_size, s.pixels, sheet_size)) {
		return nullptr;
	}
	s.number = dex;
	return s.pixels + phase * frame_size;
}
} // namespace MenuIcons

#endif // MENU_ICONS_H
