// SPDX-License-Identifier: GPL-3.0-only
package ctrmap.setup;

import static ctrmap.setup.MapCard.le;
import static ctrmap.setup.MapChanges.check;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.*;

/**
 * OR Rev 2 a/0/9/1. One indexed pose per BCLIM, moved by the game's UI.
 */
final class MenuIcons {
	static final int SIDE = 30, CELL = SIDE * SIDE * 4, SIZE = 16 + 151 * 8 * CELL;
	static final String ENTRY = "party-icons.kmi";

	// Archive slots are not National Dex numbers. Retain duplicate ordinary
	// members. Zero skips the egg, Mega, costume and other alternate slots.
	private static final int[] DEX = {
		0, 1, 2, 0, 3, 4, 5, 0, 6, 0, 7, 8,
		0, 9, 10, 11, 12, 13, 14, 0, 15, 16, 17, 0,
		18, 19, 20, 21, 22, 23, 24, 0, 0, 0, 0, 0,
		0, 25, 0, 0, 26, 27, 28, 29, 30, 31, 32, 33,
		34, 35, 35, 36, 36, 37, 38, 39, 39, 40, 40, 41,
		42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53,
		54, 55, 56, 57, 58, 59, 60, 61, 61, 62, 62, 63,
		64, 0, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74,
		75, 76, 77, 78, 79, 0, 80, 81, 82, 83, 84, 85,
		86, 87, 88, 89, 90, 91, 92, 93, 0, 94, 95, 96,
		97, 98, 99, 99, 100, 101, 102, 103, 104, 105, 106, 107,
		108, 109, 110, 111, 112, 113, 114, 0, 115, 116, 117, 118,
		119, 120, 121, 122, 123, 124, 125, 126, 0, 127, 128, 129,
		0, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140,
		141, 0, 142, 143, 144, 145, 146, 147, 148, 149, 0, 0,
		150, 151
	};
	private final byte[] sheets;
	private final BitSet seen = new BitSet();

	MenuIcons(byte[] bytes) throws IOException {
		ByteBuffer h = le(bytes);
		check(bytes.length == SIZE && h.getInt() == 0x31494d4b && h.getInt() == 151 &&
						h.getInt() == SIDE && h.getInt() == 8,
				"Invalid KMI1 icon bank.");
		sheets = bytes;
	}
	static int species(int member) {
		return member >= 0 && member < DEX.length ? DEX[member] : 0;
	}
	void verify() throws IOException {
		check(seen.cardinality() == 151, "Incomplete Kanto icon archive.");
	}
	private static int distance(int a, int b) {
		int r = (a >> 11) - (b >> 11), g = ((a >> 6) & 31) - ((b >> 6) & 31);
		int blue = ((a >> 1) & 31) - ((b >> 1) & 31);
		return 2 * r * r + 3 * g * g + 2 * blue * blue;
	}
	private static int nearest(int color, int[] palette, int size) {
		int index = 1;
		for (int i = 2; i < size; i++)
			if (distance(color, palette[i]) < distance(color, palette[index]))
				index = i;
		return index;
	}
	// Reserve transparent index zero. Prefer frequent colours while keeping
	// small, high-contrast features such as eyes and outlines.
	private static int[] colors(Map<Integer, Integer> histogram) {
		int[] palette = new int[23];
		for (int i = 1; i < palette.length; i++) {
			int best = -1;
			for (var entry : histogram.entrySet()) {
				int c = entry.getKey(), count = entry.getValue();
				int score = i == 1 ? count : distance(c, palette[nearest(c, palette, i)]) * (10 + Math.min(count, 50));
				if (score > best) {
					palette[i] = c;
					best = score;
				}
			}
		}
		return palette;
	}
	void write(int member, byte[] raw) throws IOException {
		int number = species(member), offset = 16 + (number - 1) * CELL * 8;
		UiTexture canvas = new UiTexture(raw, 0, raw.length);
		ByteBuffer b = le(raw);
		check(number > 0 && canvas.w == 40 && canvas.h == 30 && canvas.fmt == 7 &&
						b.getShort(0) == 2 && raw.length == 4136,
				"Unexpected party icon " + member);
		Map<Integer, Integer> histogram = new TreeMap<>();
		int[] pixels = new int[SIDE * SIDE];
		for (int i = 0; i < pixels.length; i++) {
			int p = offset + i * 4;
			if ((sheets[p + 3] & 255) < 104)
				continue;
			pixels[i] = ((sheets[p] & 248) << 8) | ((sheets[p + 1] & 248) << 3) | ((sheets[p + 2] & 248) >> 2) | 1;
			histogram.merge(pixels[i], 1, Integer::sum);
		}
		check(!histogram.isEmpty(), "Invisible party icon " + number);
		int[] palette = colors(histogram);
		Arrays.fill(raw, 0, raw.length - 40, (byte)0);
		b.putShort((short)2).putShort((short)palette.length);
		for (int c : palette)
			b.putShort((short)c);
		// A palette with more than 16 entries selects byte indices. Keep the
		// original 40x30 canvas, with five transparent pixels on either side.
		for (int i = 0; i < pixels.length; i++) {
			if (pixels[i] == 0)
				continue;
			int x = 5 + i % SIDE, y = i / SIDE;
			raw[b.position() + canvas.morton(x, y)] = (byte)nearest(pixels[i], palette, palette.length);
		}
		seen.set(number);
	}
}
