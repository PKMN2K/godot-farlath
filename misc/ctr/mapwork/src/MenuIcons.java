// SPDX-License-Identifier: GPL-3.0-only
package ctrmap.setup;

import static ctrmap.setup.MapCard.le;
import static ctrmap.setup.MapChanges.check;

import java.awt.image.BufferedImage;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.*;

/**
 * OR Rev 2 a/0/9/1. One indexed pose per BCLIM, moved by the game's UI.
 */
final class MenuIcons {
	static final int SIDE = 30, WIDE = 48, FRAMES = 8;
	static final int SIZE = 16 + 151 * FRAMES * SIDE * SIDE * 4;
	static final int WIDE_SIZE = 16 + 151 * FRAMES * WIDE * WIDE * 4;
	private final int side, cell;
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
		side = bytes.length == WIDE_SIZE ? WIDE : SIDE;
		cell = side * side * 4;
		check((bytes.length == SIZE || bytes.length == WIDE_SIZE) && h.getInt() == 0x31494d4b && h.getInt() == 151 &&
						h.getInt() == side && h.getInt() == FRAMES,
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
	// Reserve transparent index zero. Prefer frequent colors while keeping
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
	boolean wide() {
		return side == WIDE;
	}
	private static int[] nativePalette(ByteBuffer b) throws IOException {
		int n = b.getShort(2) & 65535;
		check(n > 1 && n <= 256, "Invalid source palette.");
		int[] palette = new int[Math.max(17, n)];
		for (int j = 1; j < palette.length; ++j)
			palette[j] = (b.getShort(4 + 2 * Math.min(j, n - 1)) & 65535) | 1;
		return palette;
	}
	private static int argb(int color) {
		int value = 0xff000000;
		for (int channel = 0; channel < 3; ++channel) {
			int v = (color >> (11 - channel * 5)) & 31;
			value |= ((v << 3) | (v >> 2)) << (16 - channel * 8);
		}
		return value;
	}
	private int packed(int p) {
		return ((sheets[p] & 248) << 8) | ((sheets[p + 1] & 248) << 3) | ((sheets[p + 2] & 248) >> 2) | 1;
	}
	// Match all eight standalone frames against the same source as the card.
	// For ordinary duplicate slots use the first palette exactly once.
	void match(int member, byte[] raw) throws IOException {
		int number = species(member);
		if (seen.get(number))
			return;
		check(wide(), "Palette matching requires a 48-pixel bank.");
		original(member, raw);
		int[] palette = nativePalette(le(raw));
		int start = 16 + (number - 1) * cell * FRAMES;
		for (int frame = 0; frame < FRAMES; ++frame) {
			boolean visible = false;
			for (int p = start; p < start + cell; p += 4) {
				if ((sheets[p + 3] & 255) < 104) {
					Arrays.fill(sheets, p, p + 4, (byte)0);
					continue;
				}
				visible = true;
				int rgb = argb(palette[nearest(packed(p), palette, palette.length)]);
				sheets[p] = (byte)(rgb >> 16);
				sheets[p + 1] = (byte)(rgb >> 8);
				sheets[p + 2] = (byte)rgb;
				sheets[p + 3] = (byte)255;
			}
			check(visible, "Invisible menu frame for species " + number);
			start += cell;
		}
		seen.set(number);
	}
	private static UiTexture original(int member, byte[] raw) throws IOException {
		UiTexture canvas = new UiTexture(raw, 0, raw.length);
		check(species(member) > 0 && canvas.w == 40 && canvas.h == 30 && canvas.fmt == 7 &&
						le(raw).getShort(0) == 2 && raw.length == 4136,
				"Unexpected party icon " + member);
		return canvas;
	}
	byte[] write(int member, byte[] raw) throws IOException {
		int number = species(member), offset = 16 + (number - 1) * cell * FRAMES;
		UiTexture canvas = original(member, raw);
		ByteBuffer b = le(raw);
		Map<Integer, Integer> histogram = new TreeMap<>();
		int[] pixels = new int[side * side];
		for (int i = 0; i < pixels.length; i++) {
			int p = offset + i * 4;
			if ((sheets[p + 3] & 255) < 104)
				continue;
			pixels[i] = packed(p);
			histogram.merge(pixels[i], 1, Integer::sum);
		}
		check(!histogram.isEmpty(), "Invisible party icon " + number);
		if (wide()) {
			seen.set(number);
			return wideTexture(raw, pixels, nativePalette(b));
		}
		int[] palette = colors(histogram);
		Arrays.fill(raw, 0, raw.length - 40, (byte)0);
		b.putShort((short)2).putShort((short)palette.length);
		for (int c : palette)
			b.putShort((short)c);
		// A palette with more than 16 entries selects byte indices. Centre old
		// 30-pixel cells on their original 40 × 30 canvas.
		for (int i = 0; i < pixels.length; i++) {
			if (pixels[i] == 0)
				continue;
			int x = (canvas.w - side) / 2 + i % side, y = i / side;
			raw[b.position() + canvas.morton(x, y)] = (byte)nearest(pixels[i], palette, palette.length);
		}
		seen.set(number);
		return raw;
	}
	// Keep the 0x1028 native slot and scratch buffer. The game expands a
	// dictionary of 16-bit words before binding the BCLIM. ETC1A4 uses
	// exactly 4096 bytes on the padded 64 x 64 canvas, including alpha.
	private static byte[] wideTexture(byte[] raw, int[] pixels, int[] palette) throws IOException {
		ByteBuffer b = le(raw);
		int end = raw.length - 40;
		Arrays.fill(raw, 0, end, (byte)0);
		b.putShort(end + 28, (short)WIDE).putShort(end + 30, (short)WIDE).putInt(end + 32, 11);
		UiTexture canvas = new UiTexture(raw, 0, raw.length);
		BufferedImage image = new BufferedImage(WIDE, WIDE, BufferedImage.TYPE_INT_ARGB);
		for (int i = 0; i < pixels.length; ++i) {
			if (pixels[i] == 0)
				continue;
			int rgb = palette[nearest(pixels[i], palette, palette.length)];
			image.setRGB(i % WIDE, i / WIDE, argb(rgb));
		}
		canvas.replace(image);
		int[] words = new int[end / 2];
		Map<Integer, Integer> rank = new TreeMap<>();
		for (int i = 0; i < words.length; ++i) {
			int word = b.getShort(i * 2) & 65535;
			words[i] = word;
			// Preserve every transparency mask and the low half of each
			// header (partition and modifier bits). At most 16 + 144 words.
			int weight = switch (i % 8) {
				case 4, 5 -> 1;
				case 7 -> 4096;
				default -> 1 << 20;
			};
			rank.merge(word, weight, Integer::sum);
		}
		List<Integer> ordered = new ArrayList<>(rank.keySet());
		ordered.sort(Comparator.comparingInt(rank::get).reversed());
		int size = Math.max(17, Math.min(256, ordered.size()));
		Arrays.fill(raw, 0, end, (byte)0);
		b.putShort((short)2).putShort((short)size);
		Map<Integer, Integer> ids = new HashMap<>();
		for (int i = 0; i < size; i++) {
			int word = i < ordered.size() ? ordered.get(i) : 0;
			b.putShort((short)word);
			ids.putIfAbsent(word, i);
		}
		for (int i = 0; i < words.length; ++i) {
			Integer index = ids.get(words[i]);
			if (index == null) {
				check(i % 8 == 4 || i % 8 == 5 || i % 8 == 7, "Party icon lost its alpha or ETC header.");
				index = nearestWord(words[i], ordered, i % 8 == 7);
			}
			b.put(index.byteValue());
		}
		return raw;
	}
	private static int nearestWord(int word, List<Integer> dictionary, boolean redGreen) {
		int result = 0, best = Integer.MAX_VALUE;
		for (int i = 0; i < 256; ++i) {
			int candidate = dictionary.get(i);
			int error = Integer.bitCount(word ^ candidate);
			if (redGreen) {
				error = 0;
				for (int shift = 0; shift <= 12; shift += 4) {
					int delta = ((word >> shift) & 15) - ((candidate >> shift) & 15);
					error += delta * delta;
				}
			}
			if (error < best) {
				best = error;
				result = i;
			}
		}
		return result;
	}
}
