/**************************************************************************/
/*  move_presentation.h                                                   */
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

#ifndef MOVE_PRESENTATION_H
#define MOVE_PRESENTATION_H
#include <stdint.h>
static inline bool regular_move(int id, int routine) {
	return (id >= 0 && (id <= 621 || (id >= 659 && id <= 694) || (id >= 704 && id <= 718) || (id >= 720 && id <= 722))) && ((routine >= 0 && routine <= 411) || routine == 419);
}
struct MoveCue {
	uint16_t start, end, tile, role, first, count, group, scale;
	uint32_t rgb;
};
struct MoveVertex {
	int8_t x, y, z;
	uint8_t u, v, pad[3];
};
// Read-only, word-aligned MFX1. All arrays are bounds-checked before the
// battle renderer or audio mixer can retain a pointer into the resident world.
struct MovePresentation {
	uint32_t magic, frames, count, vertices, indices, samples, impact, reserved;
	const uint8_t *atlas() const { return reinterpret_cast<const uint8_t *>(this + 1); }
	const MoveCue *cues() const { return reinterpret_cast<const MoveCue *>(atlas() + 32768); }
	const MoveVertex *points() const { return reinterpret_cast<const MoveVertex *>(cues() + count); }
	const uint16_t *faces() const { return reinterpret_cast<const uint16_t *>(points() + vertices); }
	const int8_t *audio() const { return reinterpret_cast<const int8_t *>(faces() + ((indices + 1) & ~1u)); }
	// Imported Mind Blown stores both head palettes as matching mesh runs.
	// Recognize the pair only after valid() has checked the complete buffer.
	bool paired_heads() const {
		if (count < 8) {
			return false;
		}
		for (unsigned i = 0; i < 4; ++i) {
			const MoveCue &a = cues()[i], &b = cues()[i + 4];
			if (!a.count || a.role || b.role || a.count != b.count || a.start != b.start || a.end != b.end ||
					a.group != b.group || a.scale != b.scale || a.first == b.first || (i ? a.tile != b.tile : a.tile == b.tile)) {
				return false;
			}
		}
		return true;
	}
	static constexpr uint32_t FIELD = 0x31465450;
	static constexpr unsigned FIELD_BYTES = 84844;
	const uint8_t *terrain() const {
		return reserved == FIELD ? reinterpret_cast<const uint8_t *>(audio()) + ((samples + 3) & ~3u) : nullptr;
	}
	// PTF1 is an optional fixed-layout appendix to the existing animation.
	// The texture pages precede seven independent indexed triangle lists.
	static bool valid_field(const uint8_t *data) {
		const uint32_t *h = reinterpret_cast<const uint32_t *>(data);
		if (h[0] != FIELD || h[1] != 750 || h[2] != 6 || h[3] != 7) {
			return false;
		}
		for (int i = 4; i < 22; ++i) {
			if (int32_t(h[i]) < -32 || int32_t(h[i]) > 32) {
				return false;
			}
		}
		const uint8_t *mesh = data + 29312;
		for (int k = 0; k < 7; ++k) {
			static const int points[] = { 261, 301, 151, 122, 41, 301, 4 };
			static const int faces[] = { 900, 1140, 540, 240, 180, 1140, 6 };
			for (int j = 0; j < points[k]; ++j, mesh += 40) {
				const uint32_t *v = reinterpret_cast<const uint32_t *>(mesh);
				for (int c = 0; c < 9; ++c) {
					// Reject infinities, NaNs and values beyond the field volume.
					if ((v[c] & 0x7fffffffu) > (c < 3 ? 0x45000000u : 0x42000000u)) {
						return false;
					}
				}
			}
			const uint16_t *index = reinterpret_cast<const uint16_t *>(mesh);
			for (int j = 0; j < faces[k]; ++j) {
				if (index[j] >= points[k]) {
					return false;
				}
			}
			mesh += 2 * faces[k];
		}
		return mesh == data + FIELD_BYTES;
	}
	bool valid(unsigned size) const {
		if (size < 32800 || size > 393216 || magic != 0x3158464d || frames < 2 || frames > 360 || !count || count > 512 || vertices > 65535 || indices > 65535 || samples > 144000 || !impact || impact >= frames || (reserved && reserved != FIELD)) {
			return false;
		}
		if (size != 32800 + count * 20 + vertices * 8 + ((indices * 2 + 3) & ~3u) + ((samples + 3) & ~3u) + (reserved ? FIELD_BYTES : 0)) {
			return false;
		}
		if (reserved && !valid_field(terrain())) {
			return false;
		}
		for (unsigned k = 0; k < count; k++) {
			const MoveCue &c = cues()[k];
			if (c.start >= c.end || c.end > frames || c.tile > 15 || c.role > 3 || c.scale > 400 || c.count % 3 || c.first + c.count > indices) {
				return false;
			}
		}
		for (unsigned k = 0; k < indices; k++) {
			if (faces()[k] >= vertices) {
				return false;
			}
		}
		return true;
	}
};
static_assert(sizeof(MovePresentation) == 32 && sizeof(MoveCue) == 20 && sizeof(MoveVertex) == 8, "MFX1 layout");
#endif // MOVE_PRESENTATION_H
