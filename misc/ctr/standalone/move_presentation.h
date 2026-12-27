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
// ORF1 appends camera samples, then one contiguous run per active cue.
// Position is in thousandths of a world unit, angles in milliradians.
// Scales and the user-to-target interpolation fraction use 12 fractional bits.
struct AttackTrack {
	uint32_t sequence, grid, keys, serial;
};
struct AttackView {
	int16_t x, y, focus, strength;
};
struct AttackKey {
	int16_t x, y, z, roll;
	uint16_t sx, sy, link, yaw;
	uint32_t rgba;
};
static_assert(sizeof(AttackTrack) == 16 && sizeof(AttackView) == 8 && sizeof(AttackKey) == 20, "ORF1 layout");
// Read-only, word-aligned MFX1. All arrays are bounds-checked before the
// battle renderer or audio mixer can retain a pointer into an inline or streamed page.
struct MovePresentation {
	uint32_t magic, frames, count, vertices, indices, samples, impact, reserved;
	static constexpr uint32_t RUBY = 0x3146524f;
	bool ruby() const { return reserved == RUBY; }
	unsigned atlas_bytes() const { return ruby() ? 131072 : 32768; }
	const uint8_t *atlas() const { return reinterpret_cast<const uint8_t *>(this + 1); }
	const MoveCue *cues() const { return reinterpret_cast<const MoveCue *>(atlas() + atlas_bytes()); }
	const MoveVertex *points() const { return reinterpret_cast<const MoveVertex *>(cues() + count); }
	const uint16_t *faces() const { return reinterpret_cast<const uint16_t *>(points() + vertices); }
	const int8_t *audio() const { return reinterpret_cast<const int8_t *>(faces() + ((indices + 1) & ~1u)); }
	const AttackTrack *track() const { return reinterpret_cast<const AttackTrack *>(audio() + ((samples + 3) & ~3u)); }
	const AttackView *camera() const { return reinterpret_cast<const AttackView *>(track() + 1); }
	const AttackKey *keys() const { return reinterpret_cast<const AttackKey *>(camera() + frames); }
	bool matches(unsigned serial, bool charge) const {
		if (!ruby()) {
			return true;
		}
		if (track()->serial != serial) {
			return false;
		}
		// Keep in sync with move_profiles.gd RELEASE. A strike and charge
		// share a move number, so validating the number alone is insufficient.
		static const uint16_t pairs[][2] = { { 13, 760 }, { 19, 761 }, { 76, 762 }, { 91, 763 }, { 130, 765 }, { 143, 766 }, { 291, 772 }, { 340, 777 }, { 467, 780 }, { 507, 781 }, { 553, 786 }, { 554, 787 }, { 566, 790 }, { 601, 791 } };
		for (const auto &pair : pairs) {
			if (pair[0] == serial) {
				return track()->sequence == (charge ? serial + 119 : pair[1]);
			}
		}
		return !charge && track()->sequence == serial + 119;
	}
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
		if (size < 32800 || size > 393216 || magic != 0x3158464d || frames < 2 || frames > 360 || (!count && !ruby()) || count > 512 || vertices > 65535 || indices > 65535 || samples > 144000 || !impact || impact >= frames || (reserved && reserved != FIELD && !ruby())) {
			return false;
		}
		unsigned payload = 32 + atlas_bytes() + count * 20 + vertices * 8 + ((indices * 2 + 3) & ~3u) + ((samples + 3) & ~3u);
		unsigned tiles = 16, remaining = 0;
		if (ruby()) {
			payload += sizeof(AttackTrack) + frames * sizeof(AttackView);
			if (payload > size) {
				return false;
			}
			const AttackTrack &h = *track();
			if (!h.serial || h.serial > 621 || (h.grid != 4 && h.grid != 8 && h.grid != 16) || h.keys > (size - payload) / sizeof(AttackKey) || payload + h.keys * sizeof(AttackKey) != size) {
				return false;
			}
			tiles = h.grid * h.grid;
			remaining = h.keys;
		} else if (size != payload + (reserved == FIELD ? FIELD_BYTES : 0)) {
			return false;
		}
		if (reserved == FIELD && !valid_field(terrain())) {
			return false;
		}
		for (unsigned k = 0; k < count; k++) {
			const MoveCue &c = cues()[k];
			if (c.start >= c.end || c.end > frames || c.tile >= tiles || c.role > 3 || c.scale > 400 || c.count % 3 || c.first + c.count > indices) {
				return false;
			}
			if (ruby()) {
				unsigned duration = c.end - c.start;
				if (duration > remaining) {
					return false;
				}
				remaining -= duration;
			}
		}
		if (remaining) {
			return false;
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
