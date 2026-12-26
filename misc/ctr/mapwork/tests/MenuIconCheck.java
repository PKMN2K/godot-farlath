// SPDX-License-Identifier: GPL-3.0-only
package ctrmap.setup;

import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;

/**
 * Private Azahar check. Never distribute the resulting game archive.
 */
public final class MenuIconCheck {
	public static void main(String[] args) throws Exception {
		if (args.length != 3)
			throw new IllegalArgumentException("Expected a local Rev 2 card, icons-only Rev 2 theme and new mod directory.");
		try (MapCard card = new MapCard(Path.of(args[0]), false)) {
			byte[] archive = UiCard.iconOverlay(card, Path.of(args[1]));
			Path root = Files.createDirectory(Path.of(args[2]));
			Path out = Files.createDirectories(root.resolve("romfs/a/0/9")).resolve("1");
			Files.write(out, archive, StandardOpenOption.CREATE_NEW);
			System.out.println("Wrote " + out + " for 151 species.");
		}
	}
}
