// SPDX-License-Identifier: GPL-3.0-only
package ctrmap.setup;

import static ctrmap.setup.MapCard.le;
import static ctrmap.setup.MapChanges.check;

import java.io.IOException;
import java.nio.ByteBuffer;

/**
 * Reflow only the Rev 2 party panels. All offsets are relative to the
 * embedded CLYT or an individual pane, never to a particular GARC packing.
 * Keep the original buttons, parent animation targets, IDs and touch areas.
 */
final class PartyLayout {
	private static final int PIC = 0x31636970, PAN = 0x316e6170, TEXT = 0x31747874;
	private static final int X = 36, Y = 40, WIDTH = 68, HEIGHT = 72;
	private final ByteBuffer b;

	static boolean target(int archive, int member, int sub) {
		return sub == 0 && ((archive == 2 && member == 1) || (archive == 5 && member >= 5 && member <= 7));
	}
	PartyLayout(byte[] raw, int archive, int member) throws IOException {
		b = le(raw);
		int start = -1;
		for (int p = 0; p <= raw.length - 20; p += 4) {
			if (b.getInt(p) == 0x54594c43 && b.getInt(p + 4) == 0x0014feff) {
				check(start < 0, "Ambiguous party layout.");
				start = p;
			}
		}
		check(start >= 0, "Missing party layout.");
		int size = b.getInt(start + 12);
		int expected = archive == 2 ? 0xb078 : member == 5 ? 0x8764
				: member == 6							   ? 0x1d20
														   : 0x1374;
		check(size == expected && size <= raw.length - start, "Unrecognized Rev 2 party layout.");
		b.limit(start + size);
		if (archive == 2) {
			for (int i = 0; i < 6; ++i)
				field(start + 0x44d0 + i * 0x1028);
		} else if (member == 5) {
			for (int i = 0; i < 6; ++i)
				battle(start + 0x3f58 + i * 0xb58, (i & 1) * 6);
		} else {
			int p = start + (member == 6 ? 0xf7c : 0x9d8);
			// Switch and item dialogs. Leave the name and HP bar clear.
			icon(p, PIC);
			move(p, PIC, member == 6 ? -78 : -43, member == 6 ? 10 : -35);
			move(p + 0x80, PIC, member == 6 ? -51 : -14, member == 6 ? 0 : -36);
			if (member == 7) {
				x(p + 0x100, PIC, 26);
				x(p + 0x180, PIC, 0);
				x(p + 0x200, PIC, 26);
				x(p + 0x280, PIC, 26);
			}
		}
	}
	private void icon(int p, int kind) throws IOException {
		check(b.getInt(p) == kind && b.getFloat(p + WIDTH) == 40 && b.getFloat(p + HEIGHT) == 30,
				"Unexpected party icon pane.");
		b.putFloat(p + WIDTH, MenuIcons.WIDE).putFloat(p + HEIGHT, MenuIcons.WIDE);
	}
	private void x(int p, int kind, float x) throws IOException {
		check(b.getInt(p) == kind, "Unexpected party label.");
		b.putFloat(p + X, x);
	}
	private void move(int p, int kind, float x, float y) throws IOException {
		x(p, kind, x);
		b.putFloat(p + Y, y);
	}
	private void field(int p) throws IOException {
		icon(p - 0x54, PAN);
		icon(p, PIC);
		move(p - 0x54, PAN, -54, 0);
		move(p + 0x88, PIC, -23, -8); // held item
		x(p + 0x108, TEXT, 16);
		b.putFloat(p + 0x108 + WIDTH, 88);
		x(p + 0x1b0, TEXT, 68);
		x(p + 0x260, PAN, -2); // level and status
		x(p + 0x4a0, PAN, 23); // bar and hit points
	}
	private void battle(int p, int inset) throws IOException {
		icon(p, PIC);
		move(p, PIC, -55 + inset, 0);
		x(p + 0x80, TEXT, 17 + inset);
		b.putFloat(p + 0x80 + WIDTH, 86);
		x(p + 0x128, TEXT, 66 + inset);
		x(p + 0x1d8, TEXT, -17 + inset);
		x(p + 0x288, TEXT, 4 + inset);
		x(p + 0x33c, PIC, -4 + inset);
		b.putFloat(p + 0x33c + WIDTH, 42);
		x(p + 0x3bc, TEXT, 20 + inset);
		x(p + 0x470, TEXT, 40 + inset);
		x(p + 0x520, TEXT, 60 + inset);
		x(p + 0x5d4, PIC, -21 + inset);
		x(p + 0x654, PIC, 26 + inset);
		x(p + 0x6d4, PIC, inset);
	}
}
