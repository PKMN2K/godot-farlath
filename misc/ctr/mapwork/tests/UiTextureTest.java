// SPDX-License-Identifier: GPL-3.0-only
package ctrmap.setup;

import static ctrmap.setup.MapChanges.check;

import java.awt.image.BufferedImage;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.Arrays;

/**
 * ROM-free codec round trips with a non-tile-aligned logical canvas.
 */
public final class UiTextureTest {
	private static void reject(UiTexture texture, BufferedImage bad) throws IOException {
		try {
			texture.replace(bad);
		} catch (IOException expected) {
			return;
		}
		throw new AssertionError("Invalid replacement accepted");
	}
	// Verify the same indexed-word expansion performed by the Rev 2 client.
	private static void wideParty() throws IOException {
		byte[] bank = new byte[MenuIcons.WIDE_SIZE];
		ByteBuffer k = MapCard.le(bank);
		k.putInt(0x31494d4b).putInt(151).putInt(48).putInt(8);
		java.util.Random rng = new java.util.Random(7);
		for (int frame = 0; frame < 8; ++frame) {
			for (int i = 0; i < 48 * 48; ++i) {
				k.put((byte)rng.nextInt()).put((byte)rng.nextInt()).put((byte)rng.nextInt());
				k.put((byte)(i == 0 || i == 2303 || rng.nextBoolean() ? 255 : 0));
			}
		}
		byte[] original = new byte[4136];
		ByteBuffer b = MapCard.le(original);
		b.putShort((short)2).putShort((short)16).putShort((short)0);
		for (int i = 1; i < 16; ++i)
			b.putShort((short)(rng.nextInt() | 1));
		b.putInt(4096, 0x4d494c43).putInt(4100, 0x0014feff).putInt(4108, 4136).putInt(4116, 0x67616d69);
		b.putShort(4124, (short)40).putShort(4126, (short)30).putInt(4128, 7).putInt(4132, 4096);
		MenuIcons icons = new MenuIcons(bank);
		byte[] card = icons.write(1, original.clone());
		check(card.length == original.length, "Rev 2 icon exceeded its texture budget.");
		ByteBuffer packed = MapCard.le(card);
		int size = packed.getShort(2) & 65535;
		check(size > 16 && size <= 256, "Invalid dictionary size.");
		byte[] expanded = card.clone();
		ByteBuffer result = MapCard.le(expanded);
		for (int i = 0; i < 2048; ++i) {
			int index = card[4 + size * 2 + i] & 255;
			check(index < size, "Invalid dictionary reference.");
			result.putShort(2 * i, packed.getShort(4 + index * 2));
		}
		UiTexture view = new UiTexture(expanded, 0, expanded.length);
		check(view.w == 48 && view.h == 48 && view.fmt == 11, "Wrong party canvas.");
		BufferedImage output = view.decode();
		for (int i = 0; i < 2304; ++i)
			check((output.getRGB(i % 48, i / 48) >>> 24) == (bank[19 + 4 * i] & 255), "Lost party alpha.");
		new MenuIcons(bank).match(1, original);
		check(Arrays.equals(card, new MenuIcons(bank).write(1, original.clone())), "Palette matching should be idempotent.");
		k.putInt(8, 30);
		try {
			new MenuIcons(bank);
			throw new AssertionError("Accepted a contradictory icon header.");
		} catch (IOException expected) {
			// Payload length and declared side must agree.
		}
		System.out.println("48-pixel party texture, transparency and palette checks passed.");
	}
	public static void main(String[] args) throws Exception {
		wideParty();
		int[] bits = { 8, 8, 8, 16, 0, 16, 24, 16, 16, 32, 4, 8, 4, 4 };
		for (int fmt = 0; fmt < bits.length; fmt++) {
			if (bits[fmt] == 0)
				continue;
			int w = 21, h = 12, size = 32 * 16 * bits[fmt] / 8, base = 23, end = base + size;
			byte[] data = new byte[end + 57];
			ByteBuffer b = MapCard.le(data);
			b.putInt(end, 0x4d494c43).putInt(end + 4, 0x0014feff).putInt(end + 12, size + 40).putInt(end + 20, 0x67616d69).putShort(end + 28, (short)w).putShort(end + 30, (short)h).putInt(end + 32, fmt).putInt(end + 36, size);
			byte[] footer = Arrays.copyOfRange(data, end, data.length);
			UiTexture texture = new UiTexture(data, base, size + 40);
			BufferedImage png = new BufferedImage(w, h, BufferedImage.TYPE_INT_ARGB);
			reject(texture, png);
			reject(texture, new BufferedImage(h, w, BufferedImage.TYPE_INT_RGB));
			boolean opaque = fmt == 0 || fmt == 5 || fmt == 6 || fmt == 10 || fmt == 12;
			boolean onlyAlpha = fmt == 1 || fmt == 13;
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++) {
					int value = x < 8 ? 0x33 : 0xbb;
					if (y >= 8)
						value = 0x77;
					int alpha = opaque || x >= 8 ? 255 : fmt == 7 ? 0
																  : 0x55;
					png.setRGB(x, y, alpha << 24 | value * 0x010101);
				}
			texture.replace(png);
			check(Arrays.equals(footer, Arrays.copyOfRange(data, end, data.length)), "Changed layout footer");
			BufferedImage decoded = texture.decode();
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++) {
					int pixel = decoded.getRGB(x, y), original = png.getRGB(x, y);
					check((pixel >>> 24) == (original >>> 24), "Unexpected alpha in " + fmt);
					if ((pixel >>> 24) == 0)
						continue;
					int expected = onlyAlpha ? 255 : original & 255;
					for (int channel = 0; channel < 3; channel++)
						check(Math.abs(((pixel >> (8 * channel)) & 255) - expected) <= 10, "Incorrect color in " + fmt);
				}
			byte[] copy = data.clone();
			texture.replace(decoded);
			check(Arrays.equals(copy, data), "Unchanged pixels should be lossless for " + fmt);
			if (opaque) {
				png.setRGB(w - 1, h - 1, 0);
				reject(texture, png);
				check(Arrays.equals(copy, data), "Failed validation wrote pixels");
			}
		}
		System.out.println("All 13 supported UI pixel formats passed.");
	}
}
