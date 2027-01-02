/**************************************************************************/
/*  battle_frame.h                                                        */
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

#ifndef BATTLE_FRAME_H
#define BATTLE_FRAME_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Only the top few distinct formations can fit beside the trainer.
// Keep map order on ties and do not let duplicate level rows evict a guest.
template <int N>
struct EntryChoices {
	struct Choice {
		int first, guest, count, weight;
		bool local;

		bool precedes(const Choice &other) const {
			return local != other.local ? local : weight > other.weight;
		}
	};
	Choice rows[N];
	int size;

	void offer(Choice row) {
		for (int i = 0; i < size; ++i) {
			if (rows[i].first == row.first && rows[i].guest == row.guest && rows[i].count == row.count) {
				if (!row.precedes(rows[i])) {
					return;
				}
				for (int j = i + 1; j < size; ++j) {
					rows[j - 1] = rows[j];
				}
				--size;
				break;
			}
		}
		int at = size;
		while (at && row.precedes(rows[at - 1])) {
			if (at < N) {
				rows[at] = rows[at - 1];
			}
			--at;
		}
		if (at < N) {
			rows[at] = row;
			if (size < N) {
				++size;
			}
		}
	}
};

// Keep the battle's lane order. Repeated species share one mesh, but
// a mixed group can need both texture banks and both portraits.
template <int N>
struct EntryRoster {
	int ids[N];
	uint8_t variants[N];

	void add(int lane, int id, bool shiny) {
		if (!id) {
			return;
		}
		for (int i = 0; i < lane; ++i) {
			if (ids[i] == id) {
				lane = i;
				break;
			}
		}
		ids[lane] = id;
		variants[lane] |= shiny ? 2 : 1;
	}
	// Extra field candidates follow the primary roster. Never displace
	// an existing lane or make a second copy of a shared mesh.
	void append(int id, bool shiny) {
		int next = 0;
		for (int i = 0; i < N; ++i) {
			if (id && ids[i] == id) {
				variants[i] |= shiny ? 2 : 1;
				return;
			}
			if (ids[i]) {
				next = i + 1;
			}
		}
		if (next < N) {
			add(next, id, shiny);
		}
	}
	bool contains(int id, unsigned banks, int complete = N) const {
		for (int i = 0; i < complete; ++i) {
			if (id && ids[i] == id && (variants[i] & banks) == banks) {
				return true;
			}
		}
		return false;
	}
	bool covers(const EntryRoster &actual, int complete) const {
		for (int i = 0; i < N; ++i) {
			if (actual.ids[i] && !contains(actual.ids[i], actual.variants[i], complete)) {
				return false;
			}
		}
		return true;
	}
	int common(const EntryRoster &other) const {
		int i = 0;
		while (i < N && ids[i] == other.ids[i] && variants[i] == other.variants[i]) {
			++i;
		}
		return i;
	}
};

// A staged record is readable only after the worker has finished all
// reads. Published data owns its memory until the last texture upload.
struct EntryStream {
	static constexpr unsigned LIMIT = 3u << 20;
	uint8_t *data;
	uint64_t base;
	unsigned length;

	void clear() {
		free(data);
		*this = {};
	}
	bool allocate(uint64_t at, unsigned size) {
		if (data || !size || size > LIMIT || at > UINT64_MAX - size) {
			return false;
		}
		data = static_cast<uint8_t *>(malloc(size));
		if (!data) {
			return false;
		}
		base = at;
		length = size;
		return true;
	}
	static unsigned window(unsigned remaining) {
		return remaining < LIMIT ? remaining : LIMIT;
	}
	unsigned available(uint64_t at) const {
		return data && at >= base && at - base < length ? length - unsigned(at - base) : 0;
	}
	bool read(uint64_t at, void *dst, unsigned bytes) const {
		if (!bytes || bytes > available(at)) {
			return false;
		}
		memcpy(dst, data + unsigned(at - base), bytes);
		return true;
	}
};

// An idle-to-hit transition has no overlap. Keep the first read as
// small as a sequential refill even when every lane changes clip.
// Both samples needed to interpolate the pose must be ready together.
struct PoseRead {
	int from, end;

	PoseRead(int first, int samples, int capacity, bool overlap, bool battle) {
		from = first + int(overlap);
		end = first + capacity;
		if (battle && end > from + 2) {
			end = from + 2;
		}
		if (end > samples) {
			end = samples;
		}
	}
};

// A triple can revisit an idle clip at several offsets as HP changes,
// or use the same attack on consecutive lanes. Keep only samples already
// fetched and validated by the normal streaming path. No eager ROM reads.
struct BattlePoseCache {
	static constexpr unsigned CAPACITY = 2 * 1024 * 1024;
	struct Clip {
		const void *key;
		float *data;
		bool ready[301];

		const float *pair(int first, int second, int stride) const {
			return ready[first] && ready[second] ? data + first * stride : nullptr;
		}
		void store(int first, int end, int stride, const float *src) {
			memcpy(data + first * stride, src, (end - first) * stride * sizeof(float));
			for (int i = first; i < end; ++i) {
				ready[i] = true;
			}
		}
	};
	Clip clips[16] = {};
	unsigned used = 0;

	Clip *acquire(const void *key, unsigned samples, unsigned stride) {
		for (Clip &clip : clips) {
			if (clip.key == key) {
				return clip.data ? &clip : nullptr;
			}
			if (!clip.key) {
				if (!samples || samples > sizeof(clip.ready) / sizeof(bool) || !stride || stride > (CAPACITY - used) / sizeof(float) / samples) {
					return nullptr;
				}
				unsigned bytes = samples * stride * sizeof(float);
				clip.key = key;
				clip.data = static_cast<float *>(malloc(bytes));
				if (!clip.data) {
					return nullptr;
				}
				used += bytes;
				return &clip;
			}
		}
		return nullptr;
	}
	void clear() {
		for (Clip &clip : clips) {
			if (clip.key) {
				free(clip.data);
				clip = {};
			}
		}
		used = 0;
	}
};

// A partner is a triangle list. Adjacent faces can share the work of
// posing a corner even across a UV seam. Store only backward references
// into this mesh. The destination range is new for every sampled pose.
template <class Vertex, class Weights>
static void index_pose_corners(uint16_t *source, const Vertex *rest, const Weights *skin, int count, bool normals) {
	uint16_t recent[4096];
	memset(recent, 0xff, sizeof(recent));
	for (int i = 0; i < count; ++i) {
		const auto &p = rest[i].p;
		// Rest positions are signed coordinates in units of 1/1024.
		// A collision only costs a missed reuse. Compare all skin inputs.
		uint32_t x = int(p.x * 1024), y = int(p.y * 1024), z = int(p.z * 1024);
		uint32_t bucket = ((x * 73856093u) ^ (y * 19349663u) ^ (z * 83492791u)) >> 20;
		unsigned j = recent[bucket];
		if (j != UINT16_MAX && p.x == rest[j].p.x && p.y == rest[j].p.y && p.z == rest[j].p.z &&
				(!normals || rest[i].rgba == rest[j].rgba) && !memcmp(skin + i, skin + j, sizeof(Weights))) {
			source[i] = j;
		} else {
			source[i] = recent[bucket] = i;
		}
	}
}

// Build the GPU triangle list once for an animated partner. Indices
// refer to original corners so the second attribute stream can still
// read the matching bind normal. The scratch links become the compact
// list of corners the CPU must pose. Preserve every UV and color seam.
template <class Vertex, class Weights>
static int index_battler(uint16_t *indices, uint16_t *work, const Vertex *rest, const Weights *skin, int count) {
	uint16_t buckets[4096];
	memset(buckets, 0xff, sizeof(buckets));
	for (int i = 0; i < count; ++i) {
		const auto &p = rest[i].p;
		uint32_t x = int(p.x * 1024), y = int(p.y * 1024), z = int(p.z * 1024);
		unsigned bucket = ((x * 73856093u) ^ (y * 19349663u) ^ (z * 83492791u) ^ (rest[i].rgba * 2654435761u)) >> 20;
		unsigned j = buckets[bucket];
		// Bound lookup cost on meshes with many seams at one point.
		for (int probe = 0; j != UINT16_MAX; ++probe) {
			if (probe == 16) {
				j = UINT16_MAX;
				break;
			}
			if (!memcmp(rest + i, rest + j, sizeof(Vertex)) && !memcmp(skin + i, skin + j, sizeof(Weights))) {
				break;
			}
			j = work[j];
		}
		if (j == UINT16_MAX) {
			work[i] = buckets[bucket];
			buckets[bucket] = j = i;
		}
		indices[i] = j;
	}
	int n = 0;
	for (int i = 0; i < count; ++i) {
		if (indices[i] == i) {
			work[n++] = i;
		}
	}
	return n;
}

static inline uint16_t rgba5551(uint16_t c) {
	return c ? ((c & 0xffc0) | ((c & 31) << 1) | 1) : 0;
}

// The LCD stores columns from bottom to top. Row zero in memory maps
// to row 16 in the padded texture. Walk one column of each 8x8 tile at
// a time, clearing old coverage even when an entire HP bar disappears.
static inline void pack_hud(uint16_t *dst, const uint16_t *src) {
	static constexpr unsigned rows[] = { 0, 2, 8, 10, 32, 34, 40, 42 };
	memset(dst, 0, 512 * 256 * sizeof(uint16_t));
	for (unsigned x = 0; x < 400; ++x) {
		unsigned column = (x & ~7u) * 8 + (x & 1) + 2 * (x & 2) + 4 * (x & 4);
		for (unsigned y = 16; y < 256; y += 8, src += 8) {
			uint32_t words[4];
			memcpy(words, src, sizeof(words));
			if (words[0] | words[1] | words[2] | words[3]) {
				for (unsigned i = 0; i < 8; ++i) {
					dst[y * 512 + column + rows[i]] = rgba5551(src[i]);
				}
			}
		}
	}
}

// The area below the move name is blank until impact. Each back buffer
// can add the result once without repainting the portrait and banner.
struct AttackPanel {
	enum Draw { FULL,
		ADD_RESULT,
		PROGRESS };
	struct Buffer {
		const uint16_t *lcd;
		bool result;
	};
	Buffer buffers[2];
	uint64_t origin;

	Draw update(const uint16_t *lcd, uint64_t start, bool visible) {
		if (origin != start) {
			buffers[0] = buffers[1] = {};
			origin = start;
		}
		for (auto &buffer : buffers) {
			if (buffer.lcd == lcd) {
				if (buffer.result == visible) {
					return PROGRESS;
				}
				buffer.result = visible;
				return visible ? ADD_RESULT : FULL;
			}
		}
		buffers[1] = buffers[0];
		buffers[0] = { lcd, visible };
		return FULL;
	}
};

// Only the displayed HP, the occupied lanes and the result can change
// within an attack beat. Every strike restarts the clock. Other scenes
// invalidate the overlay, even when they use no HUD at all.
template <int N>
struct AttackPlates {
	uint64_t origin;
	int hp[N];
	bool valid, result;

	bool reuse(uint64_t start, bool visible, const int (&values)[N]) {
		if (valid && origin == start && result == visible && !memcmp(hp, values, sizeof(hp))) {
			return true;
		}
		origin = start;
		result = visible;
		memcpy(hp, values, sizeof(hp));
		valid = true;
		return false;
	}
};

#endif // BATTLE_FRAME_H
