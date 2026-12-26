// SPDX-License-Identifier: GPL-3.0-only
package ctrmap;

import java.io.IOException;

import ctrmap.formats.containers.AD;
import ctrmap.formats.containers.GR;
import ctrmap.formats.h3d.BuildingCatalog;
import ctrmap.formats.propdata.*;
import ctrmap.formats.tilemap.TilePalette;
import ctrmap.formats.zone.ZoneEntities.Warp;
import ctrmap.gamedef.ArchiveType;

/**
 * Native field events. The exterior prop is registered by MapPainter.
 */
public final class SingleDoor {
	private SingleDoor() {}

	public enum Place { OUTSIDE,
		ROOM,
		OTHER }

	public static int mat(Place a, Place b) {
		if (a == Place.OUTSIDE && b == Place.ROOM)
			return 1;
		if (b == Place.OUTSIDE && a == Place.ROOM)
			return 0;
		return -1;
	}

	public static int role(int mat, int side) {
		return mat < 0 ? -1 : (mat == side ? 1 : 0);
	}

	// OR Rev 2 pairs an exterior push door with a walkable interior
	// threshold. Keep the author's position, height and destination.
	public static void configure(Warp warp, byte[] tiles, int at, boolean mat) {
		warp.faceDirection = mat ? 0 : 1;
		warp.transitionType = mat ? 2 : 3;
		int[] tile = mat ? new int[] { 0x20, 0, 0, 0 } : TilePalette.DOOR.tuple;
		for (int i = 0; i < 4; i++)
			tiles[at + i] = (byte)tile[i];
	}

	// A native push exit needs a collision edge beyond the walkable mat.
	// Tile coordinates can cross a 40 by 40 region boundary.
	public static boolean blockExit(byte[] ground, int x, int y) throws IOException {
		int at = 4 + ((y % 40) * 40 + x % 40) * 4;
		if (ground == null || at + 4 > ground.length)
			throw new IOException("Missing floor behind the exit.");
		if ((ground[at] & 1) != 0)
			return false;
		for (int i = 0; i < 4; i++)
			ground[at + i] = (byte)TilePalette.DOOR.tuple[i];
		return true;
	}

	// Compiling a painted layout regenerates movement data. Carry forward
	// only the active mat and its existing edge, even across region seams.
	public static void preserveExit(Warp warp, int cx, int cy, byte[] old, byte[] painted) {
		if (warp.faceDirection != 0 || warp.transitionType != 2 || warp.w != 1 || warp.h != 1 || warp.x < 0 || warp.y < 0 || old == null)
			return;
		int x = warp.x / 18 - cx * 40, y = warp.y / 18 - cy * 40;
		if (x < 0 || x >= 40 || y < -1 || y > 40)
			return;
		int at = 4 + 4 * (y * 40 + x);
		if (y >= 0 && y < 40 && at + 4 <= old.length && (old[at] & 1) == 0)
			System.arraycopy(old, at, painted, at, 4);
		if (y < 39 && at + 164 <= old.length && (old[at + 160] & 1) != 0)
			System.arraycopy(old, at + 160, painted, at + 160, 4);
		if (y > 0 && (painted[at - 160] & 1) != 0)
			throw new IllegalStateException("Keep the tile north of the indoor exit clear.");
	}

	// Reuse the area's registered house door, including its native open and
	// close callbacks. Do not copy a model, replace an existing prop, or
	// change a shared area's registry. No donor exists on some blank maps.
	public static void attach(WorkspaceSession ws, MasterTable table, int zone, GR gr, Warp door) throws IOException {
		GRPropData region = new GRPropData(gr);
		if (region.unreadable != null)
			throw new IOException(region.unreadable);
		for (GRProp p : region.props)
			if (Math.abs(p.x - door.x) < 9 && Math.abs(p.z - door.y) < 9 && Math.abs(p.y - door.z) < 9)
				return;
		int area = table.id(ZoneResource.AREA, zone);
		AD container = new AD(ws.getWorkspaceFile(ArchiveType.AREA_DATA, area), ws);
		ADPropRegistry registry = new ADPropRegistry(container);
		PropDatabase db = PropDatabase.get(ws);
		if (db == null)
			return;
		for (BuildingCatalog.Entry house : BuildingCatalog.entries()) {
			if (!"HOUSE".equals(house.kind) || !house.enterable())
				continue;
			PropDatabase.PropModel model = MapPainter.doorPropModel(db, house.doorProp);
			if (model == null)
				continue;
			for (var entry : registry.entries.values()) {
				if (entry.model != model.modelIndex || entry.eventScr1 != 1)
					continue;
				GRProp panel = new GRProp();
				panel.uid = entry.reference;
				panel.x = door.x;
				panel.y = door.z;
				panel.z = door.y;
				region.props.add(panel);
				region.write();
				return;
			}
		}
	}
}
