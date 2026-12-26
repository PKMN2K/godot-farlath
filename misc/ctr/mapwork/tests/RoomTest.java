// SPDX-License-Identifier: GPL-3.0-only
package ctrmap.setup;

import java.io.IOException;
import java.nio.file.*;

import ctrmap.BlenderTiles;
import ctrmap.MapLayout;
import ctrmap.SingleDoor;
import ctrmap.SingleDoor.Place;
import ctrmap.formats.tilemap.TilePalette;
import ctrmap.formats.zone.ZoneEntities.Warp;

/**
 * Pass the scratch directory written by fieldkit/tests/room_test.gd.
 */
public final class RoomTest {
	private static void check(boolean ok, String reason) {
		if (!ok)
			throw new AssertionError(reason);
	}
	private static void reject(Path input, Path layouts, String base) throws Exception {
		try {
			RoomLayout.read(input, layouts, base);
			throw new AssertionError("Invalid input was accepted");
		} catch (IOException expected) {
			// Keep a malformed plan away from the zone writer.
		}
	}
	private static void singleDoors() throws IOException {
		byte[] nextRegion = new byte[4 + 40 * 40 * 4];
		check(SingleDoor.blockExit(nextRegion, 41, 40), "Add a south collision edge");
		check(nextRegion[8] == 33 && nextRegion[11] == 1 && nextRegion[7] == 0 && nextRegion[12] == 0, "Local collision coordinate");
		check(!SingleDoor.blockExit(nextRegion, 41, 40), "Keep existing wall");
		Warp exit = new Warp();
		exit.faceDirection = 0;
		exit.transitionType = 2;
		exit.x = 41 * 18 + 9;
		exit.y = 39 * 18 + 9;
		byte[] painted = new byte[nextRegion.length];
		SingleDoor.preserveExit(exit, 1, 1, nextRegion, painted);
		check(painted[8] == 33 && painted[11] == 1, "Repaint across a seam");
		exit.y = 40 * 18 + 9;
		painted[8] = 33;
		nextRegion[8] = 32;
		nextRegion[11] = 0;
		SingleDoor.preserveExit(exit, 1, 1, nextRegion, painted);
		check(painted[8] == 32 && painted[11] == 0, "Keep exit walkable");
		check(SingleDoor.mat(Place.ROOM, Place.ROOM) < 0, "Stairs");
		check(SingleDoor.mat(Place.OUTSIDE, Place.OTHER) < 0, "Caves");
		check(SingleDoor.mat(Place.OUTSIDE, Place.OUTSIDE) < 0, "Routes");
		check(SingleDoor.role(-1, 0) < 0 && SingleDoor.role(-1, 1) < 0, "Ordinary warp");
		for (int i = 0; i < 2; i++) {
			int mat = i == 0 ? SingleDoor.mat(Place.ROOM, Place.OUTSIDE) : SingleDoor.mat(Place.OUTSIDE, Place.ROOM);
			check(SingleDoor.role(mat, i) == 1 && SingleDoor.role(mat, 1 - i) == 0, "Connection order");
			Warp warp = new Warp();
			warp.targetZone = 90;
			warp.targetWarpId = 2;
			warp.x = 99;
			warp.y = 81;
			warp.z = 18;
			byte[] tile = new byte[] { 5, 1, 2, 3, 4, 6 };
			SingleDoor.configure(warp, tile, 1, i == 1);
			check(warp.targetZone == 90 && warp.targetWarpId == 2 && warp.x == 99 && warp.y == 81 && warp.z == 18, "Keep endpoints");
			check(warp.faceDirection == 1 - i && warp.transitionType == 3 - i, "Door and mat facing");
			check(java.util.Arrays.equals(tile, new byte[] { 5, (byte)(33 - i), 0, 0, (byte)(1 - i), 6 }), "Write only the selected tile");
		}
	}
	public static void main(String[] args) throws Exception {
		singleDoors();
		Path root = Path.of(args[0]).toAbsolutePath(), layouts = root.resolve("layouts");
		System.setProperty("mte.layouts", layouts.toString());
		Path packet = root.resolve("MapWork/rooms-1.tsv");
		MapLayout room = RoomLayout.read(packet, layouts, "-");
		check(room.ground[5][5] == TilePalette.INDOOR, "Indoor movement");
		check(((BlenderTiles.Brush)room.at(5, 5).e).solid, "Solid desk");
		check(!((BlenderTiles.Brush)room.at(7, 6).e).solid, "Open staircase");
		check(room.at(5, 13).e.name.contains("low"), "Foreground wall");
		check(room.at(5, 3).e.name.contains("Window"), "Mounted window");
		Path file = layouts.resolve("test.p3l");
		room.write(file);
		check(MapLayout.read(file).same(room), "Round trip");
		MapLayout base = new MapLayout(40, 40);
		base.ground[0][0] = TilePalette.PATH;
		base.write(file);
		room = RoomLayout.read(packet, layouts, "test.p3l");
		check(room.ground[0][0] == TilePalette.PATH && room.at(5, 5) != null && MapLayout.read(file).same(base), "Read-only base");
		Path tunnel = root.resolve("MapWork/rooms-2.tsv");
		MapLayout cave = RoomLayout.read(tunnel, layouts, "-");
		check(cave.width == 80 && cave.cell(1, 0).surface[6][2] != null && cave.ground[6][42] == TilePalette.CAVE, "Multi-region tunnel");
		check(cave.ground[10][6] == TilePalette.WALKWAY && cave.ground[10][5] == TilePalette.WATER, "Bridge and underground water");
		check(((BlenderTiles.Brush)cave.at(13, 5).e).solid, "Solid ledge");
		cave.write(file);
		check(MapLayout.read(file).same(cave), "Cave round trip");
		reject(packet, layouts, "test.p3l");
		reject(packet, layouts, "../test.p3l");
		Path invalid = root.resolve("invalid.tsv");
		Files.writeString(invalid, Files.readString(packet).stripTrailing() + "\n" + Files.readAllLines(packet).get(1) + "\n");
		reject(invalid, layouts, "-");
		Files.writeString(invalid, "MTER1\t40\t40\t1\n40\t0\t0\t-\n");
		reject(invalid, layouts, "-");
		System.out.println("Native room layouts, cave movement and input checks passed.");
	}
}
