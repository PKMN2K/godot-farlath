// SPDX-License-Identifier: GPL-3.0-only
package ctrmap.setup;

import static ctrmap.setup.MapChanges.check;

import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;

/**
 * Private Azahar check. Never distribute the resulting game archives.
 */
public final class MenuIconCheck {
	public static void main(String[] args) throws Exception {
		if (args.length != 3)
			throw new IllegalArgumentException("Expected a local Rev 2 card, icons-only Rev 2 theme and new mod directory.");
		try (MapCard card = new MapCard(Path.of(args[0]), false)) {
			byte[] archive = UiCard.iconOverlay(card, Path.of(args[1]));
			check(archive != null, "Missing party icon archive.");
			Path root = Files.createDirectory(Path.of(args[2])).resolve("romfs");
			for (String name : new String[] { "a/0/0/2", "a/0/0/5", "a/0/9/1" }) {
				byte[] data = card.archives.get(name).replacement;
				if (data == null)
					continue;
				Path out = root.resolve(name);
				Files.createDirectories(out.getParent());
				Files.write(out, data, StandardOpenOption.CREATE_NEW);
				System.out.println("Wrote " + out);
			}
		}
	}
}
