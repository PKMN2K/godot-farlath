# Standalone Nintendo 3DS runtime

Build the ARM11 program from the repository root with Arm GNU Embedded 13.2, newlib, the matching C++ headers, GNU Make, Git, Python 3, host C and C++17 compilers, curl, sha256sum and tar installed.

```sh
make -j2 -C misc/ctr/standalone
export MTE_CTR_HOME="$PWD/misc/ctr/standalone/build"
```

The default build fetches the Lua 5.4.8 revision pinned in `lua.mk` and builds both the ARM interpreter and `build/mte-lua` for the editor host. Run `make -C misc/ctr/standalone lua-checks` to check the interpreter without an ARM toolchain. For Windows packaging add the `build/mte-lua.exe` target using MinGW-w64. See the [Lua license](lua.txt) and [script guide](../mapwork/README.md#global-scripts-and-lua).

Scripted worlds have an optional little-endian MTL1 source packet after any frame-rate tag, before UI data. Games with no enabled source omit the packet. The compiler and runtime use the same record order. For private testing, add the two scripts from the guide to an existing project, build both CIA modes with gameplay-check, confirm the reward only fires once and verify slot 10 after saving and continuing in each mode.

The ARM toolchain needs its C++ front end. The standalone game compiles `game.cpp` and its included headers as GNU C++20 without exceptions, RTTI or thread-safe local static initialization. The `play` entry keeps the C interface to the launcher. Startup, libctru and citro3d retain their SDK languages. Both packages run the same game executable. The editor and project compiler run on the host.

The first build stages the libctru revision pinned in `dual_runtime/setup.py`. The build downloads and verifies the pinned citro3d and picasso sources, assembles `field.v.pica` on the host and links the shader and renderer into the 3DS program. See [the citro3d license](citro3d.txt). Set `CROSS` to an absolute tool prefix if arm-none-eabi-gcc is outside PATH. The Makefile reuses dual_runtime's startup code and build directory. Avoid concurrent builds of those two targets. Put a trusted Project_CTR makerom 0.19 executable named `makerom` (Windows uses `makerom.exe`) beside `mte.elf`. Put the matching host executable from [Epicpkmn11/bannertool v1.2.2](https://github.com/Epicpkmn11/bannertool/releases/tag/v1.2.2) there too. Name it `bannertool` on Linux or `bannertool.exe` on Windows. The Windows editor also ships the matching Lua helper in its ctr directory. The same directory is used for builds with a diagnostic mte.elf. See [HOME Menu artwork](../mapwork/README.md#home-menu-banner-and-icons).

```sh
godot --headless --path misc/ctr/fieldkit --import
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- new /tmp/cove "Lantern Cove"
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- cia /tmp/cove/project.mteproj /tmp/cove.cia
```

### Standalone frame rate

New projects target 30 FPS. Existing projects keep their saved selection. To switch an existing project, choose **Game Settings → General → Frame rate → 30 FPS (default)**, save settings and rebuild both CIA modes with matching editor and ARM programs. The ROM hack and save format are unchanged.

The optional four-byte `MT30` or `MT40` tag follows the 36-byte MTEZ header in both CIA modes, before Lua, UI or world records. Untagged projects retain the original up-to-60 FPS behavior. The compiler checks the selected executable for `MTE-OR-FPS30/1` before packaging a 30 FPS game.

At 30 FPS the field, menus, dialogue and battles share a two-refresh presentation interval on both LCDs. An early draw queues a paired swap. Input and audio still run on the intervening refresh. A draw that already crossed VBlank consumes that interval. A busy scene may still run below target. Reuse indexed corners for animated field meshes within a fixed budget and cache the static lower-screen panels. Map tiles, party state, counters and markers remain live.

For a field check, record both LCDs losslessly at 60 Hz without frame blending. Walk in a straight line on level ground with no running, menu, NPC overlap, changing HUD or camera cut. Use the lower map to count completed steps. The retail field measurement below gives seven ticks per tile. Check the upper image changes every two refreshes and map updates every 14. The example uses a 400 × 480 stacked capture with the lower LCD centered and two walks of six and eight tiles. Adjust the zero-based, end-exclusive windows for each recording. Include the full first and last steps.

```sh
ffmpeg -i capture.mkv -vf crop=400:240:0:0 -fps_mode passthrough -f framemd5 upper.md5
ffmpeg -i capture.mkv -vf crop=320:240:40:240 -fps_mode passthrough -f framemd5 lower.md5
python3 tests/field_frames.py upper.md5 lower.md5 --walk 270 390 6 --walk 406 559 8
```

At 30 FPS the runtime uses the refresh between paired draws to prepare the lead, the nearest unbeaten trainer and a bounded set of wild formations. Rank up to eight distinct combinations of primary art, guest art and formation size. Give priority to land encounters on foot, surf or seaweed on the water, and the selected rod during fishing. Within each priority class, higher individual row weights come first and ties keep table order. Duplicate levels for one combination consume a single candidate. This is a loading heuristic. The encounter generator still applies its own habitat, ability and weight rules and consumes the same random rolls.

Preparation continues through DexNav, rod selection and fishing. An active DexNav search can supply the pending member and its regular or shiny bank. Keep shared meshes, include the first available ally for a double, and skip a formation if adding it would exceed the available lanes or 300,000 static vertices. After the primary wild formation, the remaining candidates share an 8 MiB allowance for additional material packets. A failed read discards the unfinished member while leaving the completed prefix available. The first field tick after closing DexNav counts the stationary closing image toward an immediate D-pad turn. A neutral tick consumes this allowance. Tile travel still takes seven walking poses.

Once the encounter is known, match completed meshes by art ID and required regular or shiny texture banks, independently of lane order. A battle with all required models ready starts immediately, even during an unrelated speculative read. Retire unused meshes after the field draw completes. Keep a required in-flight read when the predicted set covers the actual roster. Other changes reuse the fully prepared matching prefix.

A low-priority worker opens, reads and closes independent RomFS handles. It validates Large content banks without evicting foreground handles. Texture uploads can span several 3 MiB read windows. The render thread builds at most 2,400 faces and copies at most 2 MiB of texture data per preparation step. For a cold entry the field camera pushes in while the roster finishes loading. Battle input, cries and send-out timing start at the cut. A failed preparation or a wait of 120 game updates returns control to the ordinary loader, so slow media, memory pressure and larger lineups can still pause.

For the Willow Ford check, walk the six and eight tiles above, challenge Blue, dismiss the dialogue and release the button. Let both send-outs finish and wait at Fight. Use the same inputs for Standard and Large. The lower screen must show both progress bars at full length, then a stable command panel. The upper screen must advance every two refreshes across the dialogue, both camera cuts and the first command frames. Check the lossless captures before editing a review video.

```sh
python3 tests/field_frames.py upper.md5 lower.md5 --walk 270 390 6 --walk 406 559 8 --entry 570 830
```

In Azahar 2127.1.1 each build showed 98 walking images in 196 refreshes and 49 send-out images in 98 refreshes. The longest unchanged upper image in the matched entry window [616, 766) fell from 16 refreshes to two. This checks cadence for this single trainer encounter. Inspect the terrain, characters, move effects and other encounters separately.

#### Wild entries at 30 FPS

Use a private Willow Ford copy with a fixed 100% grass encounter rate for these checks. Keep Blue with Skimper nearby so the trainer and grass share one model. Lead with Kotora. Test a single Skimper after five steps, then a double encounter with Gorochu as the wild guest outside the trainer roster. For the early single, open DexNav, close it and step immediately into adjacent tall grass. Verify that the scanner keeps the prepared models and that the encounter cuts directly to the first send-out. Change only the private encounter table, grass positions and guest assignment for these tests. Leave input released throughout both send-outs.

Capture both displays and extract the hashes as above. Begin the window after the turn to face the grass and before the step that triggers the encounter. End it after at least ten refreshes of the command menu. The test checks the upper image through the approach and any camera movement. On the lower screen it checks both progress bars through the cut to Fight. The map can remain stationary during the camera movement. Adjust the bounds for the recording.

```sh
python3 tests/field_frames.py wild-upper.md5 wild-lower.md5 --wild 334 554
python3 tests/field_frames.py early-upper.md5 early-lower.md5 --wild 322 554 --fight-by 432
python3 tests/field_frames.py pair-upper.md5 pair-lower.md5 --wild 334 615 --pair --fight-by 514
```

The optional `--fight-by` argument checks the first stable command panel against a zero-based 60 Hz refresh deadline. Use identical launch and input timings. The Azahar 2127.1.1 checks used libretro joypad inputs A [140,147), X [174,180), B [228,234). For the early case use Select [270,277), B [312,315), Left [314,351). For the pair use Left [320,409). In the final captures both early games reached Fight at 431, compared with 481 and 480 previously. The pair reached Fight at 489 and 490, compared with 580 and 576. Both displays kept the full progress sequence of 49 single or 46 double battle frames. The upper display changed every two refreshes throughout the checked entry windows. Media speed and other lineups can still affect the fallback path.

#### Alternate wild formations

Use the same private copy and matched launch inputs. Keep Kotora in front and Blue with Skimper near the grass. Use a fixed grass rate of 100% for these tests only. Put a weight-100 surfing Skimper row before a weight-25 grass row. Try a single Gorochu on the first step after DexNav and then a Skimper double or horde with Gorochu as the guest after five steps. In a separate run use two grass rows with weights 51 for a single Skimper and 49 for the guest pair. Check the chosen formation in both recordings before comparing timings. Keep the original single, guest pair and trainer cases as controls.

For a multi-step walk, `--ready-cut` checks that the first send-out replaces the next expected map update exactly 14 refreshes after the previous marker. A smooth loading camera still fails this check. For first-step singles, measure the interval from DexNav closing and use the absolute deadline. The expected intervals are 18 refreshes from closing to the first send-out and 98 from the first send-out to Fight. Doubles and hordes use 92 refreshes for the two send-outs.

```sh
python3 tests/field_frames.py upper.md5 lower.md5 --wild 334 635 --pair --ready-cut --fight-by 490
python3 tests/field_frames.py upper.md5 lower.md5 --wild 322 600 --fight-by 432
```

At the optional 40 FPS cap Citro3D counts two out of every three VBlanks. The game samples that counter after input and audio. If it has not advanced, `PLAY_HOLD` keeps both front buffers visible and waits for the next VBlank without drawing or swapping. A late frame draws once with the latest state. The launcher still waits once per loop.

### Imported ground

Each map cell still uses four bytes. The first byte selects the artwork. IDs 1–6 are the original ground types and IDs 7–11 remain details. Additional ground meshes use material tags 6–11 to record their underlying type in the order lawn, path, sand, stone, water and bridge. The loader records that type separately for movement, shoreline checks, battle rules and minimap colors. The compiler includes only painted variants and tracks their resident textures per map. See [Paint a terrain library](../fieldkit/mte/README.md#paint-a-terrain-library).

### Kanto party icons

The protected project pack is `CustomAssets/GFX/UI/Party/Kanto/KC-Notebook-151.zip`. Extract it privately. In **UI Artwork**, choose **Import theme…**, select the matching file, then choose **Save artwork**. This merges the notebook and icon assignments into the project's `data/ui.mteui`. Existing projects stay unchanged until import.

| Project | File in the pack | Rendering |
| --- | --- | --- |
| New from 3DS, Omega Ruby Rev 2 | `MTE/KC-Notebook-151-Rev2.mteui` | The game controls selection motion. Its indexed 40 × 30 icon slots store one pose. |
| Standalone, standard and large CIA | `MTE/KC-Notebook-151-Standalone.mteui` | A 30 × 30 icon loops through eight frames at 100 ms each while selected. Other rows show frame zero. |

To keep a different UI, use **Party icons…** and choose the extracted `Party30` folder. The importer expects one numbered 120 × 60 transparent PNG sheet for each ID from 001 through 151. Standalone can also read the matching `Rest256` folder beside it for larger static portraits. Assign National Pokédex numbers in the project. Where a number is absent, the importer can match standard species names. Regional forms retain their own artwork. A shiny partner keeps its original large portrait.

#### 48 × 48 party icons

For the Gen 8 Kanto set, extract `CustomAssets/GFX/UI/Party/Kanto/KC-Menu-Icons-Gen8-48.zip` privately. In **UI Artwork → Import theme…**, choose the theme in `MTE/` ending in `-Rev2` for the ROM hack, `-Standalone` for palette-matched CIA builds or `-Original` for CIA builds with the source colors. Choose **Save artwork** and rebuild. The standalone themes include Garnet’s portraits. Export a backup before replacing custom portraits.

**UI Artwork → Party icons…** also accepts a complete folder of 151 transparent stills or 192 × 96 sheets. Number each PNG from `001-name.png` to `151-name.png`. A still on a 48 × 48 canvas keeps its placement. For a different canvas up to 256 × 256 the importer trims transparent margins and centers the visible pixels. Visible art larger than 48 × 48 is rejected. A still repeats unchanged for eight frames. A sheet contains four columns and two rows in playback order. Keep 30-pixel and 48-pixel banks separate.

On standalone, choose **Icon colors…** and select the source Omega Ruby Rev 2 image to match the 151 entries to their species palettes. This changes the small icons only. Save the artwork to keep the result. Standalone streams eight RGBA frames per species and keeps six sheets in memory. The native card builder matches frame zero automatically, keeps the game's selection motion, and reflows the field party list, battle party list and two battle dialogs. It uses ETC1A4 in the original 4,136-byte slots. Compression can shift colors. Other compact lists retain their own display sizes.

Wide banks need a current `mte.elf`. Projects with the notebook also need the current `mte-notebook-icons.elf` in the installed CTR tools directory. Old builds ignore the wide bank size or reject the project. The new editor checks for a compatible installed runtime.

The included standalone theme carries the reviewed ARM notebook component. To combine an older field notebook theme with a new bank, install the icon-aware notebook runtime separately. From a source checkout with a working 3DS toolchain and a private CTR tools folder, run the following command using the extracted `Runtime/field.patch` from `KC-Notebook-Layout.zip`.

```sh
python3 misc/ctr/standalone/tools/build_notebook_icons.py /private/Runtime/field.patch "$MTE_CTR_HOME"
```

The helper checks the patch digest, builds in a temporary directory and installs `mte-notebook-icons.elf` beside the stock runtime. The editor accepts only known embedded components. Keep the extracted artwork and notebook runtime private.

To create an icons-only theme, run the command for the desired target with a new output filename.

```sh
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- menu-icons /private/Party30 /private/standalone.mteui
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- menu-icons-rev2 /private/Party30 /private/rev2.mteui
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- menu-icons /private/Party48 /private/standalone48.mteui /private/ruby.3ds
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- menu-icons-rev2 /private/Party48 /private/rev2-48.mteui
```

The standalone builder writes a small species directory and streams the bank after audio in either CIA mode. The runtime caches six sheets and one optional resting portrait. For 30-pixel sheets Rev 2 converts the first frame to RGB5A1 with indexed transparency in `a/0/9/1`. The lookup preserves alternate members and updates 158 regular entries across 151 species. Keep the original game and modified images out of Git.

Run `bash misc/ctr/mapwork/check_editor.sh` for archive, mapping, cache and timing tests. For a private Rev 2 overlay check, compile `mapwork/tests/MenuIconCheck.java` against the rebuilt MapWorkshop JAR and its dependencies. Run `ctrmap.setup.MenuIconCheck` with the original card, an icons-only Rev 2 theme and a new private mod directory. Compare the party list and action panel with the full card build. On both CIA modes use the private checks below and confirm that moving between duplicate species resets the loop, that unseen DexNav entries stay hidden and that party names and HP fit at native resolution.

### Forced switches and held items

Roar and Whirlwind distinguish a wild single encounter from a trainer battle, wild pair or horde. An eligible single encounter ends. A lower-level user fails in that encounter. A wild pair keeps its original format after one opponent faints. In trainer battles a forced replacement is chosen from living reserves. Assign Red Card as a Hold item using its English name. A surviving holder can force the attacker out after a hit. Eject Button switches the holder. Thief and Knock Off resolve before checking those items.

Check both CIA sizes with a third party member. Use Spotlight on the other ally before the opposing Roar and check which member is forced out. Give the reserve a matching terrain Seed. Repeat with no living reserve and with Suction Cups. On a separate team, test U-turn into Red Card, then into Eject Button. The outgoing battler's item and stat changes must stay separate from the replacement's.

### Omega Ruby attack presentations

Use **Moves → Import moves…** in a standalone project and select the extracted
`MTE/moves.json` from the private Omega Ruby attack pack. The image importer
by itself reads battle properties. The move pack also provides effects. An
existing move with the same serial keeps its project ID, stats and learnsets.
Conflicting presentations or ambiguous serials stop the import before a write.
The regular move expansion can be installed alongside the original profiles.

Both CIA modes require an `MTE-OR-ATTACK/3` runtime for the material update.
Reimport the pack to attach material settings to existing pages. Update
`mte.elf` and the notebook program together, then rebuild each CIA.
ORF1 extends MFX1 with an RGBA4 atlas, cue tracks and camera samples.
Bit 30 of the size word selects the asset stream. Bit 29 on the primary
page adds a directory after the release and charge descriptors. Its first
word gives the entry count (1 to 4), with bit 8 reserved for the optional
alternate camera. Each entry stores the sequence number and page length.
The stream follows the same order. Inline effects, older streamed projects
and the Psychic Terrain appendix keep their original layout.

The optional `surface_modes` table uses the primary or alternate field name
or a decimal variant ID. Each entry contains the SHA-256 of that page's
base64 text, followed by one hex byte per cue. A mesh has code zero.
Particle codes 1 through 5 select alpha, additive, reverse subtraction,
replacement and multiplication. Bit 3 enables the opaque scene depth test.
The compiler puts 0x4d and the mode byte above the original resource ID.
No page grows. The source packet stays unchanged. Older packets keep
their original alpha blending when no table is present.

At display rates above 30 Hz, positions, size, tint, rotation and continuous
camera motion interpolate between source samples. Sheet frames and camera
cuts remain discrete. Multi-hit attacks reuse the loaded page per landed hit
and display the HP recorded by the battle engine at each impact. Playback
never calls the damage routine or spends additional PP.

Attack audio uses the player's own DSP firmware at `/3ds/dspfirm.cdc`.
Two DSP voices can overlap when a sound outlasts a page. These voices
require 288,000 bytes of linear memory in a game with move audio. When
that allocation fails, attacks use the queued software mixer. The private
notebook build applies the same mute setting to both playback paths.

The editor validates each `variants` key against its move number and page
footer. Known earlier pages can be upgraded without overwriting edits to
move statistics. Resolving a conflicting custom animation requires an
explicit project edit. The player reads only the selected page. Deferred
effects keep the target position and move identity, so changing the active
page cannot overwrite a pending hit. Missing optional effects fall back
to the original main presentation or skip the extra phase.

For a private check, import the 621 profiles, then import again after
renaming a move. Verify both builds with Weather Ball before and after
Rain Dance, a drive, a charge turn and a delayed hit after switching.
With the additional 54 moves installed, `make regular-checks` also checks
the full 660-page pack on ARM, including the move and sequence in each page.
Keep that diagnostic program separate from the editor runtime.

Install the pack’s `mte-attack-tints.json` beside `mte.elf`. The
compiler uses that file to restore static emitter colors on 246 matching
pages. Each update preserves alpha, animated colors and geometry.
A missing palette keeps the original pack colors. A changed palette
stops the build with a reinstall message. To regenerate it from your
extracted private pack, run `python Update/Tools/emitters.py .` from
the pack root. The script writes the file in the current directory.

### Attack particle timing and distribution

Install `mte-attack-particles.json` from the private update with the
palette, matching editor scripts and both ARM programs. Rebuild Standard
and Large to apply the change. Existing version 3 move data can stay in
the project. When a table is absent or a custom page has a different
digest, that page keeps the earlier renderer. A damaged table or a
runtime missing `MTE-OR-PARTICLES/1` stops the build.

The editor appends timed particle runs to matching ORF1 pages in the
compiled game only. Each ORF2 page keeps the original keys, camera,
audio and textures. An emitter run uses 32 bytes. A particle uses 24
bytes for its timing, scale, rotation and three positions. The largest
page in the private pack uses 361,352 bytes of the 393,216-byte buffer.
The added data takes 4,577,856 bytes in the stream.

Both standalone builds scan the attack cues once per scene. The first
recipient draws the full active list. Later recipients draw only the
target-specific entries, in the same order. A linked emitter follows
the model until release. Empty emitters request no sockets and leave
adjacent draws with matching materials in the same batch.

Both standalone builds track the first surviving particle and the next
unborn particle for each cue. All targets share those bounds, including
at fractional frames. If lifetimes put expiry times out of order, the
renderer also checks each particle inside the range. Rewinding a cue or
loading a page resets the range. Original launch indices preserve the
random samples and attachment points.

Particles that face their direction of travel share the attachment and
drag samples for each burst. Each particle still uses its own launch
vector to compute its position and heading.

The renderer rotates two offsets for each rectangular particle. The
opposite offsets have the same length and point the other way. Both
standalone builds apply this symmetry before adding the center position
and depth bias. Tilted sprites still test all four corner depths, and
texture clipping and mirroring still use the original corner order.

The 3DS renderer writes the four corners of each plain particle once.
An index buffer draws the same two triangles in the original order.
Batches of up to 2,048 sprites share a 24 KiB table, with a new vertex
base for each batch. Clipped texture polygons, meshes and beam strips
keep their triangle lists. If allocating the table would dip into the
2 MiB reserve, the renderer keeps the six-vertex path for plain sprites.

Both standalone builds also index attack meshes. For example, Surf's
wave still draws 684 triangles in its original order, but it writes 434
vertices per instance instead of 2,052. Each page upload rebuilds the
corner lookup, including when the stream reuses an address. A point can
be shared only with the same UV and joint or blend ID. The renderer
resamples the pose, attachment, tint and UV transform for every instance.

The optional mesh buffer holds up to 20,480 indices and 8,192 source
corners. It keeps the same 2 MiB reserve as the particle buffer. Small
meshes (under 96 corners), meshes without repeats and any range that
does not fit use the original triangle path. Update both ARM programs
and rebuild the games. No move reimport or new data tables are required.

The offline converter samples the emitter volume, burst cadence and
particle lifetime from the private bank. Child particles start at the
parent position when the trigger fires. Field effects use the arena
center once per attack. Attached effects follow the existing launch
and target points. Continuous beam strips use the original beam path.
The seeded distributions repeat across builds without consuming battle
randomness. Positions between the three samples are approximate.
ORF2 interpolates size and opacity between eight samples. Very long lifetimes are limited
to 255 ticks and all particles stop at the cue boundary. The legacy
renderer still uses up to seven trail samples per travelling sprite.

### Particle size, fade and color

Install `mte-attack-curves.json` alongside the particle table and use
the matching editor and two ARM programs. Rebuild each standalone game.
The compiler requires the particle table and the `MTE-OR-CURVES/1`
runtime marker for curved pages. To compare with the earlier renderer,
move the UV, cycle, pose, path, rotation, color, size, motion and curve tables out of the tools directory
and rebuild.

On a matching page with animation curves, ORF3 inserts a 148-byte
record per cue after the run table and before the unchanged births.
The mask selects opacity, horizontal and vertical size, and RGB.
Each group stores two transition times and five coefficients per
channel. The renderer samples them at the age of each particle.
A keyed color replaces the cluster RGB while the cue still controls
the overall fade. Signed sizes mirror the sprite. Channels without
curves retain their previous behavior. Camera clipping and the
existing estimates for emitter position and scale still apply.

In the 660-page pack, 640 pages use curves for 7,857 cues. Three
retain ORF2 and 17 retain ORF1. Curves add 1,335,108 bytes to the
stream. The largest page uses 366,384 of the available 393,216 bytes.

To reproduce the private tables and run the optional fixture test, set
`PACK` to the extracted version 3 pack root and `MTE_CTR_HOME` to the
private tools directory. Run these commands from the repository root.

```sh
python3 misc/ctr/standalone/tools/attack_particles.py "$PACK" \
    --out "$MTE_CTR_HOME/mte-attack-particles.json" \
    --curves-out "$MTE_CTR_HOME/mte-attack-curves.json"
godot --headless --path misc/ctr/fieldkit --script res://tests/move_pack_test.gd -- --particles "$PACK/MTE/moves.json"
```

In the private `regular-checks` battle, press R and Start for Water Gun.
Hold Y as well for Ice Beam, Left for Bubble Beam, Right for Flamethrower
or Up for Blizzard. Add Down for Shadow Ball, B for Overheat or A for
Draco Meteor. Check that a double battle has one snow field and a
separate hit at each affected target. Keep generated data and test
images outside source control.

Follow Me and Hold Hands keep their regular camera by default. Set
`alternate_camera` to true on either move in `data/moves.json` to use its
other camera track. The original trigger for those two cameras is unverified.

### Particle motion

For both Standard and Large, install `mte-attack-motion.json` beside the
particle, tint and curve tables. Update both ARM programs and the editor,
then rebuild. The compiler checks the table digest, the original birth
schedule and the `MTE-OR-MOTION/1` marker. Move the UV, cycle, pose, path, rotation, color, size and motion
files aside and rebuild to compare against the previous curved pages.

ORF4 stores a 16-byte drag and acceleration record per cue after the
curves. Each 32-byte launch replaces the three sampled positions with an
origin and velocity. Birth time, lifetime, scale and roll stay the same.
The particle moves by its current velocity on each 30 Hz source tick.
Then the emitter applies drag to velocity and adds acceleration.
The draw pass interpolates between ticks and shares coefficients within
one cue. Seeking or rendering a second target needs no persistent state.
This covers constant drag and acceleration. The existing attachment and
scale estimates, clipping, lifetime limit and cue boundaries still apply.

The version 3 pack uses motion on 643 of 660 pages. The three pages
without keyed curves have empty curve records. The other 17 pages
keep ORF1. The change adds 1,574,984 bytes across the attack pages.
The largest uses 373,256 of 393,216 bytes. To regenerate all three
private particle tables from the repository root, run

```sh
python3 misc/ctr/standalone/tools/attack_particles.py "$PACK" \
    --out "$MTE_CTR_HOME/mte-attack-particles.json" \
    --curves-out "$MTE_CTR_HOME/mte-attack-curves.json" \
    --motion-out "$MTE_CTR_HOME/mte-attack-motion.json"
godot --headless --path misc/ctr/fieldkit --script res://tests/move_pack_test.gd -- --particles "$PACK/MTE/moves.json"
```

In a private `regular-checks` build with the pack installed, press Select
at the results screen to play the nine seeded trials. Compare Razor Leaf,
Waterfall, Flame Charge and Overheat in singles, Eruption, Origin Pulse
and Land's Wrath in doubles, then Draco Meteor and Eruption in triples.
The normal games do not include these test controls.

The compiler also recognizes the legacy animated Bulbasaur GLB by its
file digest. For its two vine chains the original export stored each
segment's stretch as a local scale. The stretch moves the next pivot,
but does not scale the axes of the next segment. The compiler bakes
this correction into the pose data for both package formats. Other
exports keep ordinary glTF scale inheritance. The camera still fits
the actual posed model.

### Particle dimensions and camera distance

Install `mte-attack-sizes.json` with the particle, curve, motion and tint
tables, both ARM programs and the matching editor scripts. Rebuild both
Standard and Large. Projects that already contain the version 3 animations
keep their move data. Move the UV, cycle, pose, path, rotation, color and size files aside and rebuild to compare
with ORF4. A mismatch between the table and the editor, a missing motion
table or a runtime without `MTE-OR-SIZES/3` stops the build.

Regenerate the tables from a private pack with this command.

```sh
python3 misc/ctr/standalone/tools/attack_particles.py "$PACK" \
    --out "$MTE_CTR_HOME/mte-attack-particles.json" \
    --curves-out "$MTE_CTR_HOME/mte-attack-curves.json" \
    --motion-out "$MTE_CTR_HOME/mte-attack-motion.json" \
    --sizes-out "$MTE_CTR_HOME/mte-attack-sizes.json" \
    --colors-out "$MTE_CTR_HOME/mte-attack-colors.json" \
    --rotation-out "$MTE_CTR_HOME/mte-attack-rotation.json" \
    --paths-out "$MTE_CTR_HOME/mte-attack-paths.json" \
    --poses-out "$MTE_CTR_HOME/mte-attack-poses.json" \
    --cycles-out "$MTE_CTR_HOME/mte-attack-cycles.json" \
    --uv-out "$MTE_CTR_HOME/mte-attack-uv.json"
```

Static node dimensions come from property 1 or the base vector in the
randomized size command. Slot 1 absolute life curves supply dimensions
directly on 107 cues. The converter tracks command 52 scale setters and
linear ramps per group and lane. It converts 100 source units to one
world unit, matching particle displacement. The instance scale follows
the cue clock. Each particle retains its own age and random multiplier.
This avoids a second application of the old cluster size envelope.

The private table stores one run count per cue, followed by spans of
length, width and height. Bit 15 of the count supplies a 48-byte absolute
size curve before the spans. Zero leaves the cue unchanged. ORF5 reuses
the ORF4 layout. Bit 2 of the run flags selects signed Q10 full dimensions
in the existing key pair. The other bits keep their attachment and field
meanings. The compiler checks that spans cover the entire cue before
replacing any keys.

### Sampled particle sizes

Command `0x800001` can store a list of XYZ samples. For sprites the
converter reads both X and Y at every sample, including zero. Slot 1
contains absolute dimensions, converted to world units. Slot 8 multiplies
the existing base dimensions. Interpolate adjacent pairs using the
particle's own time since launch, including fractional frames. The
sample table, unlike the older opacity envelope, has three clocks.

- Without a descriptor, advance one row per source frame. Hold the
  final pair when the particle outlives the table.
- With descriptor `0x40000000`, repeat every P frames. The row is
  `(age mod P) / P * (N - 1)`. Each particle starts its own cycle.
  The pack uses periods of 3–20 frames with no random start offset.
- With descriptor `0x80000000`, the row is `age / life * (N - 1)`.

Here N is the row count. Both explicit descriptors must specify N - 1
as their endpoint. Reject unknown clocks, unsupported offsets and
malformed tables instead of silently falling back to a constant size.

Bit 14 of the private run count prefixes a row count byte, a clock byte
and 2–64 pairs of 32-bit floats. Bits 14 and 15 cannot both be set.
The clock is 0 for lifetime, 1–127 for a repeat period and 128 for
elapsed frames. Existing ORF6 pages have a zero in the clock word.
With the sizes table alone, ORF6 appends the pairs in cue order after
all launches on 175 pages.
Curve mask bit 3 repurposes three words of the size curve for the byte
offset from the first launch, row count and clock. The ARM reader checks
the complete tail before drawing. The other 468 particle pages remain
ORF5 and the 17 pages without particles remain ORF1. The 5,538 pairs
occupy 44,304 bytes in total. The largest page still uses 373,256 of
the available 393,216 bytes.

The renderer clips sized quads to the viewport at their projected size.
For alpha, additive and reverse-subtractive sprites it fades the final
near-plane interval. Replacement and multiply modes retain their blend
rules. The conversion and fade are standalone rendering choices. There
are 8,522 sized particle cues and 178,708 launches on 643 pages. The
sample tables supply 38 absolute and 321 multiplier tracks for 4,837
launches. Of those tracks, 256 use elapsed frames, 99 repeat and four
scale to the particle lifetime. All 346 launches without a base size now
have dimensions. Mesh and beam drawing stay on their existing paths.

Run the private pack test above with all tables, then remove UV, cycles, poses, paths,
rotation, colors and sizes one at a time, testing after each change.
In Azahar, press Select after the diagnostic totals and check the spray
layers in Waterfall, the changing flame sizes in Overheat, and the
spread of Eruption on both double and triple fields.

For sampled sizes, hold L and press Select at the diagnostic results
screen. In singles, check the fading sparks of Pound and Pay Day, the
different horizontal and vertical growth in Leech Seed, and the smoke
in Fire Fang and Avalanche. Doubles cover Blizzard, Rock Slide and Heat
Wave. Triples finish with the expanding ring of Explosion. Repeat on both
CIA modes. Use a separate trainer encounter in the production games to
check normal selection and playback.

Hold R and press Select at the results screen to test timed samples.
In singles, check Charge, Hidden Power, Spore, Seismic Toss and Psychic.
Psychic's two groups of rings repeat every 13 frames. In doubles, check
Air Cutter, Wide Guard and Parabolic Charge. In triples, check Dragon
Ascent. Hidden Power, Wide Guard and both Dragon Ascent sequences have
lifetime tracks. The preview plays the regular Dragon Ascent sequence.

### Sampled particle color and opacity

Install `mte-attack-colors.json` with the five earlier attack tables,
matching editor scripts and both ARM programs. Standard and Large require
`MTE-OR-COLORS/1` when the table is present. Rebuild each game. To
compare with the size timing update, move the UV, cycle, pose, path, rotation and color files aside
and rebuild. The converter requires `--sizes-out` with `--colors-out`.

The converter reads RGB samples from slot 3 and opacity from slot 4.
The six empty color descriptors in Ice Beam keep their existing tint.
Each populated track uses elapsed frames, a repeat period or lifetime
as in the size table. RGB also supports a staggered cycle (clock 129–254,
period equal to the clock minus 128) and a fixed palette choice (255).
The launch index selects the starting offset or palette row for the
particle's entire life, including its trail. This keeps battle randomness
independent of drawing. The sequence of random choices can differ from
the original game. Interpolate before clamping, then combine the sampled
opacity with the cue's overall fade.

Each private record begins with a little-endian 16-bit key, then one byte
each for row count and clock. The key is twice the zero-based cue index
plus one for RGB. Records are strictly ordered. Each holds 2–128 rows of
one or three 32-bit floats. ORF7 appends these samples after the launches
and any ORF6 size pairs. Curve mask bits 4 and 5 select sampled opacity
and RGB respectively. The matching curve's first three words store byte
offset from the first launch, row count and clock. The reader rejects
overlaps, gaps, conflicting curve flags and invalid samples.

The pack has 126 RGB and 68 opacity tracks on 190 cues across 62 moves.
They cover 6,386 launches and add 118,216 bytes. The largest page remains
373,256 bytes. Without UV, cycles, poses, paths or rotation there are 68 ORF7, 147 ORF6, 428 ORF5 and
17 ORF1 pages.

In Azahar, hold L and R and press Select on the diagnostic results
screen. Check Psybeam, Ice Beam, Aurora Beam, Spore and Cosmic Power
in singles, Razor Leaf, Heat Wave and Disarming Voice in doubles, and
Diamond Storm in triples. In the release builds, select Aurora Beam in
a trainer battle and check the color changes along the beam.

### Particle rotation

Install `mte-attack-rotation.json` beside the six earlier attack tables
with the matching editor scripts and both ARM programs. The converter
uses `--rotation-out` with `--colors-out`. Standard and Large check for
`MTE-OR-ROTATION/1`. Rebuild both games. To compare with the color update,
move the UV, cycle, pose, path and rotation files out of the tools directory and rebuild.

Slot 2 supplies the starting roll, its variation and the angular rate
around the sprite's local Z axis. A fixed angle stays fixed. A randomized
angle uses the base angle times one plus the signed variation. A particle
can have a constant rate or choose one from a list at launch. The launch
index supplies stable choices without consuming battle randomness. The
order of these choices can differ from the source game.

For changing rates the converter samples the frame, cycle or lifetime
clock at each 30 Hz tick. It adds that tick's rate to the accumulated
angle. Interpolating between unwrapped totals preserves direction across
full turns and allows seeking without replaying earlier frames. The
renderer adds the result to the cue rotation. Slot 0 controls position,
so it no longer spins a sprite. See the path update below for orbital
displacement and alignment to travel direction.

ORF8 appends records in cue order after any size and color samples. Run
flag bit 3 changes the spin field into an unsigned offset in 32-bit words
from the first launch. Each record starts with a 16-bit cue index, an
8-bit count and an 8-bit mode, then the base angle and variation as floats.
Modes 0 and 1 store a fixed rate or a list of rates in radians per tick.
Modes 2, 3 and 4 store one accumulated angle per tick of life for elapsed,
repeating and lifetime clocks. The reader checks offsets, record lengths,
values and launch lifetimes before drawing.

The Rev 2 pack has 3,147 corrected cues for 77,549 launches across 518
moves. Of those, 1,168 cues have spin rates for 27,936 launches. Rotation
adds 76,956 bytes. Without UV, cycles, poses or paths the largest page uses 373,448 bytes. There
are 548 ORF8, 2 ORF7, 22 ORF6, 71 ORF5 and 17 ORF1 pages.

In Azahar, hold Start and press Select at the diagnostic results screen.
Singles cover Leaf Storm, Charm, Metal Sound, Giga Drain and Aeroblast.
Doubles cover Relic Song, Rock Slide and Petal Blizzard. Triples finish
with Explosion. Check the opposing ring directions in Aeroblast, the
ten-frame cycle in Charm and the notes in Relic Song. Select Leaf Storm
in a trainer battle in each production build.

### Particle paths and direction

Install `mte-attack-paths.json` alongside the seven earlier tables.
Both ARM programs need `MTE-OR-PATHS/1`. Rebuild Standard and Large.
Removing the UV, cycle, pose and path files and rebuilding restores the rotation
update. To regenerate the tables, use the command under particle dimensions.

Slot 0 command `0x10000000` rotates the position about a normalized axis
before each velocity step. Child emissions inherit the moving parent's
position. The converter records corrections for 8,962 child launches.
On the ARM, all particles in a cue share a table of orbit coefficients.
Perpendicular motion advances by the signed angle and then by the current
drift. Motion along the axis uses the existing drag and force weights.
The renderer interpolates between ticks and reconstructs the same path
after a frame skip, camera cut or change of recipient.

Slot 2 command `0x80000` selects velocity (mode 0) or the change in
position over the preceding tick (mode 1). At birth, use the first
segment. The second mode includes the cue path, projectile travel and
orbit. Project the direction in the current camera with perspective
and align one fixed sprite axis, chosen from the cue's midpoint dimensions.
A stationary or head-on particle keeps its authored roll. This approximates
orientation on camera-facing sprites. Other sprites can use the tilted
planes described below.

ORF9 inserts one 16-byte orbit record per cue between the motion directory
and the launches. The four floats hold XYZ and radians per tick, all zero
for a cue with no orbit. Bits 4 and 5 of the run flags are mutually exclusive
and select velocity and displacement respectively. Size, color and rotation
offsets still refer to the first launch. The private packet starts with two
16-bit counts. Each 20-byte cue entry stores a 16-bit index, facing byte
(0, 1 or 2), zero byte and orbit. Each 16-byte child entry stores a 32-bit
launch index followed by three floats replacing the launch origin.

In the Rev 2 pack, 2,366 cues across 473 moves schedule 75,368 launches.
There are 884 velocity cues, 1,190 displacement cues and 498 orbits.
An orbit can also have a direction rule. The largest page uses 373,992
of 393,216 bytes. Without UV, cycles or poses there are 500 ORF9, 112 ORF8, 1 ORF7,
9 ORF6, 21 ORF5 and 17 ORF1 pages.

In Azahar, hold X and press Select on the diagnostic results screen.
Check Flame Wheel, Hydro Pump, Power Gem, Giga Drain and Drill Run in
singles. Check Aurora Beam, Twister and Air Cutter in doubles and Water
Spout in triples. In both release games, try Giga Drain in a trainer
battle and follow the moving lights and their trails.

### Particle tilt, tumbling and scaled orbits

Install `mte-attack-poses.json` with the eight earlier tables. Both ARM
programs need `MTE-OR-POSES/1`. Rebuild Standard and Large. To compare
against the path release, remove the UV, cycle and pose tables and rebuild. The
converter command under particle dimensions generates both tables.

For sprites without a direction rule, slot 2 supplies starting pitch and
yaw, their variation and the angular increments. Pick one XYZ rate row
per launch and vary each starting angle independently. Sample accumulated
angles on the particle clock, including fractional ticks. Roll the four
corners in the sprite plane. Apply yaw before pitch so a particle pitched
by 90 degrees can still turn about its own Y axis. Then apply the starting
emitter orientation and battle direction. Project each corner at its
own depth. Sprites without tilt retain the camera-facing path.

For an orbit, a nonuniform scale across the turning plane can turn a
circle into an ellipse. Undo the baked transform on the start, velocity
and force. Rotate the particle in emitter space before adding drift.
Apply signed XYZ scale from command 52 on the cue clock, then rotate the
result into the scene. A constant scale needs no extra rows when applying
it before or after the orbit gives the same result.

ORFA adds a 32-bit byte offset per cue after the ORF9 orbit directory.
Zero skips a cue. Other offsets are relative to the first launch. Records
follow the roll tracks in cue order. Each 48-byte header contains a
16-bit cue index, byte count per angle track, byte clock mode, two angles,
two spreads, XYZ instance angles, XYZ base scales and a 32-bit scale row
count. The ten floating-point fields use binary32. The pitch track comes
first, then yaw, then zero, one or a full cue of XYZ scale rows. Values
are binary32. Both angle tracks use the ORF8 clock modes. The editor and
runtime reject invalid lengths, nonfinite samples and conflicting flags.

Across 241 Rev 2 moves, 1,040 cues tilt 16,522 launches, including
198 cues with 5,226 tumbling launches. Another 119 cues scale 2,698
orbiting launches, with 112 animated scales. The new data adds 151,876
bytes across 261 pages. The largest page uses 374,184 of 393,216 bytes.
Without UV or cycles there are 261 ORFA, 266 ORF9, 93 ORF8, 1 ORF7, 7 ORF6, 15 ORF5
and 17 ORF1 pages.

In Azahar, hold Y and press Select at the diagnostic results screen.
Check Gyro Ball, Retaliate, Grass Pledge, Dragon Dance and V-create in
singles. Check Blast Burn, Hurricane and Land’s Wrath in doubles and
Petal Blizzard in triples. Try Gyro Ball in a trainer battle in both
release games.

### Particle texture timing and emitter rotation

Install `mte-attack-cycles.json` alongside the nine earlier tables. Both
ARM programs need `MTE-OR-CYCLES/1`. Rebuild Standard and Large. To compare
against the tumbling release, move the UV and cycle tables out of the tools
directory and rebuild. Restore both and rebuild to enable both effects.

Each particle chooses an atlas cell from the slot 5 sheet track. The
converter checks the cue's atlas run against the sheet dimensions.
It keeps repeated and reversed samples and wraps whole cell numbers
on a second pass through the sheet. An empty lifetime track ending at
zero holds the first cell. Age, lifetime and repeating tracks start
when that particle launches. Staggered loops use a stable phase per
launch. A random selection stays fixed for that particle's lifetime.

Command 53 supplies XYZ angles for one emitter group and lane. Evaluate
the keys on the cue clock. An instantaneous setter takes effect on its
own tick. A later key interrupts a linear ramp at the angle reached on
that tick. Preserve signed full turns and factor out target facing once.
Remove the baked orientation before applying the current rotation to
motion and tilted planes. For displacement facing, evaluate the previous
sample with its own orientation.

ORFB adds a 32-bit offset per cue after the ORFA pose directory. Missing
orbit and pose directories are zero-filled. A nonzero offset is relative
to the first launch. Records follow the earlier samples in cue order.
Each eight-byte header holds a 16-bit cue index, four bytes for row count,
clock, cell count and key count, then a 16-bit first tile. Up to 128 byte
indices follow, padded with zeros to a four-byte boundary. If there are
rotation keys, the baked XYZ angles precede up to 32 keys. Each key
holds signed 16-bit start and end ticks relative to the cue, then the
target XYZ angles. All angles are binary32 radians.

Across 214 Rev 2 moves, 1,431 sheet cues cover 43,653 launches and
294 animated rotations cover 10,086 launches. Some cues use both.
The combined update covers 1,650 cues and 50,439 launches on 233
pages, adding 65,700 bytes. The largest page uses 374,432 of 393,216
bytes. Without the UV table there are 233 ORFB, 103 ORFA, 203 ORF9,
82 ORF8, 1 ORF7, 7 ORF6, 14 ORF5 and 17 ORF1 pages.

In Azahar, hold X and Y and press Select at the diagnostic results
screen. Check Flame Wheel, Sing, Volt Switch, Gyro Ball and Fire Blast
in singles, Surf, Hurricane and Discharge in doubles and Petal Blizzard
in triples. Try Flame Wheel against a trainer in both release games.
The deterministic choices and linear ramps are approximations. Exact
retail random draws and mesh effects remain outside this check.

### Particle texture scrolling, scaling and rotation

Install `mte-attack-uv.json` with the ten earlier tables. Both ARM
programs need `MTE-OR-UV/1`. Rebuild Standard and Large. To compare
with the previous release, move just the UV table out of the tools
directory and rebuild. Restore the table and rebuild to enable it.

The converter reads offset pairs from slot 5, signed scale pairs from
slot 6 and angles in radians from slot 7. The slot 5 offset command is
distinct from the sheet selector. An empty channel leaves its starting
property intact. Each channel uses its own particle clock. A choice is
fixed at launch. Timed values interpolate between adjacent samples,
preserving negative scales and angles beyond a full turn.

The renderer maps the four corners to coordinates relative to the tile
center. It applies inverse rotation, offset and signed scale in texture
space. Scrolling at a tile boundary splits the sprite into polygons
and wraps each piece within the same tile. Rotated cutouts clip to the
source tile. Interpolate positions on the original plane and keep the
half-texel inset on every edge to avoid sampling neighboring images.

ORFC adds a 32-bit offset per cue after the ORFB cycle directory. Zero
skips the cue. Other offsets are relative to the first launch. Records
follow the earlier tracks in cue order. Each 28-byte header contains
a 16-bit cue index, three byte pairs for row counts and clocks, and
five binary32 starting values in offset, scale and angle order. Up to
128 rows per channel follow in the same order. Offsets and scales have
two binary32 values per row. Angles have one.

The Rev 2 pack uses 32 offset tracks, 27 scale tracks and 116 angle
tracks across 164 cues and 4,627 launches. The extra 29,992 bytes are
spread over 70 moves. The largest page still uses 374,432 of 393,216
bytes. The eleven tables yield 70 ORFC, 207 ORFB, 93 ORFA, 177 ORF9,
76 ORF8, 1 ORF7, 7 ORF6, 12 ORF5 and 17 ORF1 pages.

In Azahar, hold L and X and press Select at the diagnostic results
screen. Check Thunder Punch, Water Gun, Conversion, Psywave and
X-Scissor in singles, Sludge Wave, Blizzard and Magnitude in doubles,
and Discharge in triples. In a trainer battle, check the individual
lightning bolts in Thunder Punch. These checks cover sprite tracks.
Retail random sequences and particle wrap modes need separate
verification. Mesh material checks are described below.

### Animated textures on attack meshes

Install `mte-attack-mesh.json`, the matching editor scripts and both
`MTE-OR-MESH/1` programs from the protected move pack. Rebuild both
CIA modes. Matching version 3 projects keep their existing animations
and move data. The mesh table is optional and independent of the
particle tables. Removing it before a rebuild restores static meshes.

To regenerate the table, use NumPy and the `oras_bch` directory from
the `oras-bch` branch of Blender ORAS. Point the first argument at the
private pack directory containing `Source` and `MTE`.

```sh
python3 tools/attack_mesh.py /path/to/pack \
    --reader /path/to/scripts/startup/bl_operators/oras_bch \
    --out "$MTE_CTR_HOME/mte-attack-mesh.json" --combiners
```

The converter matches each material to the model, start frame, command
group, lane and ordered triangle coordinates. Regular and grouped
models keep separate clocks. Each unit-zero translation uses the source
scale, wrap settings and sampled material curve. A delayed track uses
the starting offset until its cue fires. Repeating tracks wrap at the
final key. Other tracks hold the last sample. A surface without a
matching track retains its original coordinates.

Bit 31 of the page format marks a mesh section between the cue keys
and particle runs. Particle offsets keep their previous origin. The
section starts with its byte length followed by one 32-bit offset per
cue relative to the section. Zero skips that cue. Each record stores
the 16-bit cue, delay and sample count, a wrap byte, a flags byte and
four signed Q12 values for scale and initial offset. Each sample adds
a pair of signed Q12 offsets. Flags 0, 1 and 2 select repeat, stepped U
and stepped V. Vertex bytes 5 and 6 store signed tile offsets to recover
coordinates that crossed a cell boundary.

Animated surfaces share up to four isolated RGBA4 tiles per page.
Filtering stays inside the selected tile, including on repeating and
mirrored axes. If a tile cannot be allocated the original atlas is
still usable. The Rev 2 pack needs at most four tiles on any one page.
The UV data adds 36,444 bytes across 206 surfaces on 76 pages for 74
moves. The texture programs below add another 17,992 bytes. Omit
`--combiners` to regenerate the original UV table for older builds.

In Azahar, hold R and X and press Select at the diagnostic results
screen. Watch Scratch, Ice Punch, Light Screen, Shadow Claw and Hyper
Beam in singles, Twister, Muddy Water and Leaf Tornado in doubles,
then Surf in triples. Check that the ice highlight scrolls separately
from the ice and that the screen layers start after the mesh appears.
These checks cover the unit-zero offsets on the existing geometry.

### Color and blending on animated attack meshes

Install `mte-attack-materials.json` with the matching editor scripts
and both `MTE-OR-SURFACE/1` runtimes. Rebuild Standard and Large from
the existing version 3 project. The table is optional. Removing it
before a rebuild keeps the original colors and blending. The runtime
also corrects the texture lookup whenever the mesh UV table is present.
Atlas cells are numbered from the top, while the GPU stores block rows
from the bottom. The runtime reverses the cell row and preserves the
8×8 block order within each cell. Previously 180 of 206 isolated cells
had no visible texels and the other 26 sampled different artwork.

Use the same private pack and Blender ORAS reader as for mesh offsets.

```sh
python3 tools/attack_materials.py /path/to/pack \
    --reader /path/to/scripts/startup/bl_operators/oras_bch \
    --out "$MTE_CTR_HOME/mte-attack-materials.json" --report Materials.csv
python3 tests/attack_materials_test.py
```

Each page digest identifies an ordered list of records. The first
four little-endian 16-bit fields give the cue, model, start and duration.
A blend byte and a reserved zero byte precede the 16-bit sample count.
One RGBA multiplier applies throughout a static track. Animated tracks
have one multiplier per frame. Until the material starts, the converter
uses the base color. Nonrepeating clips hold the last key. Repeating
clips skip the duplicate endpoint.

The compiler validates all records before applying them. It multiplies
each existing color and opacity key, preserving the cue's own fade.
The high word of the cue stores `0x4e00 | mode`. Modes 1 through 4
select alpha blending, addition, reverse subtraction and replacement.
The low word retains the model number. No additional page or runtime
buffer space is required.

The Rev 2 pack specifies blends for 208 animated surfaces on 77 pages
across 75 moves. Simple diffuse and constant multipliers cover 35
surfaces. The other 173 use the texture stages below. Six animated
color tracks drive seven surfaces. The two High Jump Kick domes share
a delayed fade. The five Hyperspace Fury streaks use separate opacity
curves.

On the diagnostic results screen, hold L, R and Y and press Select.
Check High Jump Kick and Hyperspace Fury in singles, doubles and
triples. The sequence also shows Ice Punch and Shadow Claw in singles
and Muddy Water in doubles. The diagnostic uses a fixed accuracy roll
for High Jump Kick so the impact plays in each formation.

### Texture stages and attack timing

Rebuild both CIA modes with the extended mesh table, the material
table and the two `MTE-OR-COMBINERS/1` ARM programs. The editor
accepts either approved mesh digest and checks for the new runtime
when exporting the extended table. Existing version 3 projects can
keep their imported moves.

Bit 3 of the UV flags appends a 104-byte little-endian program after
the last offset pair. It contains a 32-bit buffer color, 16-bit buffer
update mask and 16-bit alpha test, followed by six stages with four
32-bit words each for inputs, operands, operations and constant color.
All six stages use unit scale. The reader checks the complete record
before using it. Separate programs on the same texture can apply
different color channels, masks and intermediate results. The GPU
returns to ordinary modulation and the scene alpha test after each
draw. The simpler diffuse and constant tracks already contribute to
the RGBA keys and must only be applied once.

The extended table covers 173 surfaces on 72 pages for 70 moves.
The largest page still needs 462,816 of 462,848 bytes. The standalone
renderer uses the existing RGBA4 atlas. It substitutes vertex color
for the white diffuse lighting input on barrier surfaces. This pass
does not reproduce the entire lighting pipeline of the original game.

The runtime keeps the two most recent validated attack pages at opposite
ends of the existing 452 KiB buffer when they fit. For example, Surf and
Scratch share the buffer. A larger move can still use the full space.
The loader invalidates overlapping entries before reading and checks
the move, charge and variant on every use. Replaying a cached page
still starts a new strike, including its sound and damage display.

While one move plays, the runtime can read the next queued strike in
blocks of up to 6 KiB after scenes that reused the HP overlay. A
paced two-refresh draw under a render cap has up to 25 ms for drawing
before this transfer. Other draws retain the 13 ms cutoff. The
loader avoids launch, impact and the final two
source frames. Charging moves and variants keep the normal loading path.

When both pages cannot fit together, the runtime tries once per battle
to allocate a second 452 KiB buffer on the CPU heap. The current page
stays in place. The two slots can then alternate even for maximum-size
moves. The extra space is released at battle end. If allocation fails,
the next move loads on demand using the original buffer.

The transfer is a hint. Battle logic still selects the move and
applies effects on the attacker's turn. Only a matching offset and
length can reuse the bytes. The loader reads any missing tail and
checks the complete page before exposing it to the renderer or mixer.

Each instance of an attack mesh reuses the transformed vertex when
two corners reference the same point and joint or blend. Its point
index includes the UV coordinates. A different instance, trail sample
or recipient always starts with an empty lookup table.

Only active cues request a surface or muzzle projection. A shared
field effect draws once, even when five lanes take damage. A linked
emitter follows its model's target rules until the release frame.
The hit mask and every lane's reaction still use the battle result.

The two 128 × 32 HP plate backgrounds use 16 KiB of static storage in
native LCD order. Each lane draws its own text, status and gauges
after the background, including on the first frame of a reaction.

Each play and repeated strike starts a new 30 Hz clock after the move
loads. Initial pose and texture preparation can use at most one frame
of playback time. The integer frame drives effects, results and camera.
Fractional ticks interpolate poses within that interval. Each submitted
scene lets the clock advance by at most one source frame, including
the fractional part of the sample. A held refresh still polls input
but cannot release another frame. After a slow draw the renderer can
catch up by using spare refreshes for whole poses. If drawing stays
below 30 scenes per second, the attack takes longer. Every source
frame still gets a scene, including the impact and final pose.

During attacks, the upper screen can reuse its HP and status overlay
until the displayed HP, occupied lanes or result visibility change.
Each new strike and each scene change invalidates the overlay. All HUD
uploads use the same tiled converter, including the return to commands.
It clears old coverage before writing occupied tiles. The touch screen
draws the full attack panel once per back buffer. At impact it writes
the result into the blank line on each buffer as that buffer comes up.
The progress bar and move effects update on every submitted scene.

For animated battlers the runtime can allocate a two-byte lookup per
triangle corner. With two more bytes per corner in GPU memory it can
pose and draw shared vertices by index. Position, skin weights, joints,
UVs and packed normal or color must match exactly. Surface order and
attack attachment points stay unchanged. Emitter meshes and systems
without enough free GPU memory use expanded triangles. They still reuse
skinning calculations when the first lookup fits. If neither table
fits, the renderer poses each corner independently.

Streamed clips use the existing 48 KiB per lane. Throughout battle,
each refill reads at most two new samples. Starting a reaction needs
both samples for interpolation. A sequential refill can keep the last
validated sample and read two more. This bounds the work when several
targets start reacting together. Outside battle a window can still
hold up to 16 samples, depending on the rig.

On the regular-checks results screen hold L, R and X and press Select.
The diagnostic runs Scratch, Needle Arm, Hyper Beam and Ice Punch in
singles, Light Screen, Frost Breath and Muddy Water in doubles, then
Shadow Claw and Surf in triples. It uses a fixed hit roll for this
preview. After Surf, read `/mte-attack-frames.csv` on the SD card.
Each row identifies an application update with a submitted scene, its
sequence, side size, zero-based source frame, impact frame and result
visibility. This log excludes held updates. Compare it to a recording
to measure display timing. The separate half-frame checks exercise
all 56,589 source frames across 660 pages.

For the center-lane triple trials, hold L, R and Start on the same
results screen and press Select. The opponent in the middle uses Surf,
Fire Blast, Synchronoise, Bulldoze, Eruption, Earthquake, Psystrike,
Water Spout and Judgment in separate battles. For Synchronoise the
diagnostic gives the player's team a shared type with the user so
all five nearby battlers qualify. This only affects that trial.

```sh
python3 tests/center_frames.py mte-center-frames.csv
```

The check requires 1,044 ordered source frames, three lanes per side
and a visible result starting at the specified impact frame of each
move. These are submissions. Measure display holds separately using
the lossless capture procedure below.

At 30 FPS all lane counts and edited timelines use one whole source
frame per presentation. Expect 1,044 submissions across the nine
original trials, zero interpolation fractions and 2,088 refreshes
of attack playback when the target is met. Surf has 100 submissions
and Synchronoise has 85. The first visible results should occur at
refresh offsets 120 and 52 respectively.

At the optional 40 FPS cap, triple Surf (move 57, sequence 176)
uses 128 submissions in 200 display refreshes. The 100-frame page
with impact on frame 60 uses two of every three refreshes before
frame 58 and from frame 73 onward. During the change to hit poses
and the breaking wave, each source frame lasts two refreshes.
Expect the result at offset 120. The game keeps the usual clock
for Surf at 60 FPS and for other battle sizes or edited
timelines at 40 FPS. The triple-battle pose cache can reuse hit clips
within its existing 2 MiB limit.

The following original triple attacks also use fixed intervals at
the 40 FPS cap. The ranges are inclusive source frame numbers.
Within the range and on the final pose, allow two 60 Hz refreshes
per source frame. Elsewhere present twice every three refreshes.
Check result offsets from the first image, starting at zero.

| Move | Sequence | Frames at 30 Hz | Images | Result offset | Duration in refreshes |
| --- | ---: | --- | ---: | ---: | ---: |
| Earthquake | 208 | 66–101 | 134 | 140 | 220 |
| Fire Blast | 245 | 93–116 | 165 | 194 | 260 |
| Eruption | 403 | 48–53 | 144 | 100 | 220 |
| Water Spout | 442 | 39–41 | 144 | 80 | 218 |
| Judgment | 568 | 105–107 | 225 | 212 | 340 |
| Bulldoze | 642 | 42–80 | 100 | 20 | 170 |
| Psystrike | 659 | 87–104 | 187 | 182 | 290 |

Bulldoze shows its result before the large ground wave. During
testing, check the wave separately from the first result. For
each attack the move ID, sequence, source length and impact must
all match. Other timelines keep elapsed-time sampling.

Both streamed CIA builds share one rig for identical animated
GLB assignments, including their rendering settings. Each species
keeps its own size and camera profile. Check a trainer with multiple
species using one binding, then repeat with separate overrides.

Triple Synchronoise (move 485, sequence 604) uses a fixed schedule
in both builds for the 85-frame attack with impact on frame 26.
Frame zero lasts two refreshes. Frames 1 through 24 each have a
half-frame sample at 60 FPS. The wave plays frames 25
through 84 at 30 Hz. Expect 109 submissions in 170 refreshes, with
the result visible at offset 52. The optional 40 FPS cap uses two
of every three windup refreshes for 93 submissions in the same time.
Regenerate the diagnostic log for this check. The checker compares
each Frame and FractionQ16 pair against the schedule for the logged
cap. Supply the upper-screen hashes and windows to check every hold.

For a playback comparison, use the same project, emulator clock and
camera settings for both builds. Count unique source frame numbers
within each sequence. Count a repeated sample only once, even if the
interpolated pose changes. Require a consecutive sequence
from zero through the last frame. Check the result at impact. Time
the attack message separately in the dual-screen recording. A higher
sample count alone does not establish the correct playback speed.

At 60 Hz, the nominal window for Surf is 200 refreshes. Check all 100
frames, the first visible result on frame 60 and how long the final
image stays up. For a release check, repeat Surf in a trainer triple
battle with another move between uses. Compare the same team and inputs
in both builds. When two consecutive messages are identical, separate
the moves at the progress bar reset. Include the time spent waiting for
the next scene in the measured window.

For the fixed-hit trial, record both displays losslessly at 60 Hz.
Use the first refresh with the Surf message as START and the first
refresh after it as END. Both are zero-based indexes into the recording.
For a native 400 by 480 recording with the upper screen first, run
these commands from the standalone directory.

```sh
ffmpeg -i capture.mkv -vf crop=400:240:0:0,format=bgr0 -fps_mode passthrough -f framemd5 upper.md5
python3 tests/surf_capture.py mte-attack-frames.csv upper.md5 START END
```

The check pairs the changes in the upper image with submitted scenes.
It rejects ambiguous counts, missing frames, mistimed results and any
single image held for over two refreshes on frames 58 through 61.
The touch screen must stay out of the hash because the progress bar
could change while the upper image is stationary.

For the center-lane recording, use the same FFmpeg command. Add
`--hashes upper.md5` to the center_frames.py command, followed by nine
`--window START END` pairs in the trial order above. Each window starts
on the first refresh with that move message and ends just after its
last refresh. Include all gaps between battles in the recording.
The check matches upper-screen changes to submissions, allows two
refreshes of variation in total move duration and rejects any image
that lasts more than two refreshes. Use the unedited 60 Hz capture.

In a separate release recording, check the first transition from
Surf to Scratch after launching the game. Include both moves in full.
Use the same upper-screen hash command. START is the first Surf
refresh, SWITCH the first Scratch refresh and STOP the first refresh
after Scratch. Check the message and the progress bar on the lower
screen to find all three boundaries.

```sh
python3 tests/surf_capture.py upper.md5 START SWITCH --scratch-end STOP
```

Repeat with Surf followed directly by Earthquake to exercise a pair
that exceeds the shared buffer. Use the first Earthquake refresh as
SWITCH and the first refresh after Earthquake as STOP.

```sh
python3 tests/surf_capture.py upper.md5 START SWITCH --earthquake-end STOP
```

Stress the particle renderer with three consecutive Surfs followed by
three Bulldozes. In a private trainer test, let the three opponents
survive the waves and act second. Mark the start of each additional
Surf and each following move on the first refresh when the progress
bar resets. STOP is the first refresh after the last move.

```sh
python3 tests/surf_capture.py upper.md5 SURF1 BULL1 --surf-reset SURF2 SURF3 --bulldoze-end BULL2 BULL3 STOP
```

Use `--eruption-end`, `--fire-blast-end` or `--synchronoise-end` in the
same way. For Fire Blast use three confirmed hits. For Synchronoise
the targets must share a type with the attacker. Include all three
exclusive end offsets after `--synchronoise-end`. The checker requires
the exact sequence of one- and two-refresh holds for Synchronoise.
Use `--psystrike-end`, `--water-spout-end` or `--judgment-end` for those moves.
Add `--cap 40` to check every interval for the fixed schedules above.
Use `--cap 30` for one two-refresh hold per source frame.
Keep recording at 60 Hz. The 60 FPS option allows two refreshes of
variation around the nominal duration for moves other than
Synchronoise. The checker rejects a hold over two refreshes anywhere in
the turn, including a repeated upper image across a move boundary
even if the lower message changes.

When the last attack returns to the command menu, also check its final
image up to the first refresh of the next turn. The Fight button now
mirrors its finished left half over the solid background before the
label and cursor are drawn. The control test compares this with a
second, flipped texture draw, including transparent edges.

### Skeletal motion for attack models

Install `mte-attack-skeleton.json` with the matching editor scripts and
both `MTE-OR-SKELETON/1` ARM programs from the protected attack pack.
Rebuild Standard and Large. Existing V3 projects can keep their moves.
The optional joint table works with or without mesh texture motion.
Removing the joint table and rebuilding restores the fixed geometry.

Use NumPy and the same Blender ORAS reader as the mesh converter.
Run the following commands from the standalone directory with your
private version 3 attack pack.

```sh
python3 tools/attack_skeleton.py /path/to/pack \
    --reader /path/to/scripts/startup/bl_operators/oras_bch \
    --out "$MTE_CTR_HOME/mte-attack-skeleton.json" --report Skeleton.csv
python3 tests/attack_skeleton_test.py
```

The converter binds model commands and motion changes within their
own group and lane. It matches surfaces by ordered triangle UVs, checks
the vertex positions and keeps the original material order for repeated
layers. It samples GF1 at half-frame intervals, composes the hierarchy
and applies inverse bind transforms only to weighted models. The five
frame turn in Horn Drill provides a check for the conversion from
tangents per second to frame units. A delayed cue holds its first pose.
A new motion on a live model takes over on its own start frame, as in
Ice Burn. Loops use the final key as the end of the interval.

Bit 23 marks the skeletal section after the optional UV section and
before the particle runs. A byte length and a relative 32-bit offset
per cue precede the records. A zero offset skips a cue. Each record
stores four 16-bit counts or indices (cue, corners, half frames, poses)
and four bytes (joint count, blend count, fractional bits, zero).
Multiple joints use a byte per triangle corner, padded to a word.
Weighted corners select a blend of four joint indices and four integer
percentages. A 16-bit pose index for each half frame selects a palette
of signed 3 by 4 fixed-point matrices. The renderer transforms local
vertices before applying the existing attack placement and materials.
It samples by cue age so trails and spread targets can seek independently.

The table adds 888,804 bytes across 145 cues for 58 moves. Hyperspace
Fury uses 458,004 bytes with mesh and joint tables. Skeletal pages
without particle attachments retain their 448 KiB limit. Pages
without skeletal data retain the 384 KiB limit.

On the diagnostic results screen hold R and Y and press Select. Check
Bite, Guillotine, Swords Dance, Horn Drill and Frenzy Plant in singles.
Check Muddy Water, Earthquake and Magnitude in doubles, then Surf in
triples. Both screens should remain visible. This checks motion on
the existing effect meshes.

### Particle attachments to attack models

Install `mte-attack-links.json` alongside the matching particle and
skeletal tables. Use the editor scripts and both `MTE-OR-LINKS/1` ARM
programs from the same update. Rebuild Standard and Large. Removing
the links table and rebuilding restores the previous particle placement.
The editor skips attachments if the particle or skeletal table is absent.

To regenerate the table, use the private version 3 attack pack, NumPy
and the same Blender ORAS reader used for skeletal motion.

```sh
python3 tools/attack_links.py /path/to/pack \
    --reader /path/to/scripts/startup/bl_operators/oras_bch \
    --out "$MTE_CTR_HOME/mte-attack-links.json" --report Links.csv
python3 tests/attack_links_test.py
```

Command 56 binds the current emitter in a group and lane to a model
group and a named pivot. A group of 0xffffffff releases the emitter.
Repeated emitter banks follow source order because the first particle
can appear one frame late. For Ancient Power this keeps each of the
five particle groups on its own rock. The converter prefers exact
joint names and rejects ambiguous prefixes with different positions.
It samples the parent model's motion clock every half frame. Static
local pivots need one sample and still follow the model as it moves.

Bit 15 marks the attachment section after any mesh and skeletal data
and before the particle runs. A 16-bit byte length and one 16-bit
relative offset per cue precede the word-aligned records. A zero offset
skips a cue. Nodes from one emitter share six 16-bit fields for first
cue, cue count, parent cue, first parent key, exclusive stop frame and
sample count. Each sample contains three signed coordinates with 11
fractional bits in normalized model space. Model placement, scale and
rotation move the pivot. The original particle paths and sprite axes
remain in effect. At release, placement returns to the cue's own path.

The 32 affected pages add 12,288 bytes in total. Hyperspace Fury uses
462,816 bytes of the 452 KiB shared buffer. On the diagnostic results
screen hold L and Y and press Select. Check Ancient Power, Kinesis,
Swords Dance, Withdraw and Leaf Blade in singles, then Rock Tomb,
Power Gem and Storm Throw in doubles and Hyperspace Fury in triples.
Use the texture and timing preview above to inspect material stages
and compare the timing of results with the source cues.

### Animated attack attachments

Install matching editor scripts and both ARM runtimes, then rebuild
Standard or Large. Existing move pages and animated GLBs can stay in the
project. In **Assets → Game artwork**, enable **Use battle animations**
for each rigged battler. Older builds and models without a usable attachment
keep the existing mesh estimate.

For a rig with a `Jaw` directly under `Head`, the compiler looks for a
forward, central jaw vertex and a nearby head vertex just above it. The
renderer uses the midpoint of those two animated vertices for launch
cues 2 and 256. This is an estimate for rigs with unusual anatomy. Check
the result while the mouth opens. To override it, include a joint named
`AttackMouth` in the exported skeleton and place its pivot at the intended
origin. An optional `AttackContact` joint sets the center for body effects
and incoming hits. Joint names are case sensitive.

Each attachment adds 16 resident bytes per model. Bits 8 and 9 of the
battle clip count mark the mouth and contact records in that order.
The pose cache resolves both before applying each lane's position, scale
and facing. The external weight and animation streams keep their layout.
The editor checks for `MTE-OR-ANCHOR/1` when a model has a record.

In the private diagnostic, press R for a single battle or A for a double.
Hold B when entering the battle to swap the two species.
At the command menu, use R + Start for Water Gun or R + Y + Start for
Ice Beam. Check that the launch flash and beam track the moving face.
Repeat with a second instance of the same battler in another lane.

### Terrain and environment moves

Open **World → Zone Manager → Map Properties → Environment** and set
**Move environment** to choose the rules for Secret Power, Nature Power
and Camouflage. The map keeps its battle background. Both standalone
formats use this setting. Install the matching editor and runtimes before
building maps with an override. Older maps default to **Automatic**.

An active terrain takes priority, even for an airborne user. Underwater
maps use Water. Marsh also covers water in that habitat. Elsewhere,
water tiles, wild Surf and fishing encounters take priority over a map
override. A land trainer battle ignores the last wild encounter method.

Automatic uses the Beach, Cavern, Indoor and Snowfield backgrounds for
sand, cave, plain and snow respectively. On Meadow it uses grass for lawn
and tall grass, sand for sand and stone, and plain for paths and bridges.

| Move environment | Nature Power | Camouflage | Secret Power animation | Possible effect |
| --- | --- | --- | --- | --- |
| Plain or building | Tri Attack | Normal | Body Slam | Paralysis |
| Grass or forest, Grassy Terrain | Energy Ball | Grass | Needle Arm | Sleep |
| Sand or rock | Earth Power | Ground | Mud-Slap | Accuracy −1 |
| Cave | Power Gem | Rock | Rock Throw | Flinch |
| Water | Hydro Pump | Water | Water Pulse | Attack −1 |
| Snow | Frost Breath | Ice | Avalanche | Freeze |
| Ice cave | Ice Beam | Ice | Ice Shard | Freeze |
| Volcano | Lava Plume | Fire | Incinerate | Burn |
| Burial ground | Shadow Ball | Ghost | Shadow Sneak | Flinch |
| Sky or Sky Pillar | Air Slash | Flying | Gust | Speed −1 |
| Space | Draco Meteor | Dragon | Swift | Flinch |
| Marsh | Mud Bomb | Ground | Mud Shot | Speed −1 |
| Encore (special) | Encore | Normal | Last Resort | Flinch |
| Electric Terrain | Thunderbolt | Electric | Thunder Shock | Paralysis |
| Misty Terrain | Moonblast | Fairy | Fairy Wind | Special Attack −1 |
| Psychic Terrain (expansion) | Psychic | Psychic | Confusion | Speed −1 |

The Encore option reproduces an extra row in the Rev 2 move tables.
Its original location is unconfirmed. Only an explicit selection uses it.

Secret Power keeps its own type, damage and PP. The default secondary
chance is 30%. Serene Grace doubles the chance. The pledge rainbow
leaves it unchanged. The attack falls back to Secret Power's page if the
animation is absent. Repeating the same terrain costs PP and fails,
preserving the timer. Changing terrain starts a new timer.

For a private playback check with the full pack, open a battle with R,
A or Y in the diagnostic below. Use Select at the command menu for the
opponent's Secret Power, R + Select for Nature Power and R + Start
for Water Gun. With Volcano selected, check for Incinerate on one target
and Lava Plume on adjacent battlers. Press L to set Electric Terrain and
try Select again. Expect Thunder Shock's animation with Secret Power's damage.
The automatic checks force secondary effects on a temporary profile to
test outcomes, then restore the original chance before manual playback.

### Regular move interactions in Azahar

Use the 621 original profiles and the 54 regular additions from the protected move pack. The battle engine uses the English ability and held-item names below. The project can choose its own internal keys. Create the item with the Hold effect and leave the generic hold parameter unset. Assign abilities to species and items to trainers or inventory as needed. Loading the move book leaves those assignments unchanged.

| Ability | Held item | Stat |
| --- | --- | --- |
| Electric Surge | Electric Seed | Defense |
| Grassy Surge | Grassy Seed | Defense |
| Misty Surge | Misty Seed | Special Defense |
| Psychic Surge | Psychic Seed | Special Defense |

Terrain Extender increases the duration when the holder creates terrain. Eject Button uses a living reserve after a damaging hit. The transfer checks cover Trick, Switcheroo, Bestow, Thief and Recycle. The redirection checks cover Spotlight, Follow Me, Rage Powder, Lightning Rod and Storm Drain. Test with a second active ally and a reserve. Check single-target and spread moves separately.

For the private ARM tests, run `make -C misc/ctr/standalone regular-checks`. Put makerom, bannertool and mte-lua next to the diagnostic mte.elf in build/regular-checks. Set MTE_CTR_HOME to that directory, then run the private gameplay check below using a separate trainer project containing all 675 moves. Use a test copy without the optional field notebook program so the builder selects the diagnostic ELF. Retain the assigned terrain, characters, party artwork and UI images. Open both outputs in separate Azahar profiles. The on-screen total includes catalog checks, stat bounds and interaction assertions. The count includes each assertion in each scenario.

The diagnostics check the priority of moves called by Nature Power and Copycat in singles, doubles and triples. The original action supplies priority while the called move supplies its targets and damage. Instruct starts a separate action for the instructed battler. After the checks pass, press R for a single, A for a double or Y for a triple. At the command menu, press Start to run the opponent’s Pollen Puff through the turn renderer.

For production, switch MTE_CTR_HOME back to build and use the regular mte.elf. For a project combining the notebook with regular move presentations, install the updated mte-notebook-icons.elf in the same directory. The builder prefers that program over the embedded field program when it is available. An older embedded program can otherwise omit these fixes.

### Private UI gameplay checks

Standalone gameplay tests use actual Omega Ruby Rev 2 field materials and props by default. This applies to the field, trainer introductions and battle stages. An ordinary project build and a new empty project keep the author’s settings.

Use a private copy of your standalone trainer battle project with your own custom or Omega Ruby artwork. Assign images or models to the hero, trainers and their parties, and starters. Use a new output directory outside the project. Set `MTE_CTR_HOME` to the rebuilt tools above and `MTE_MAP_HOME` to MapWorkshop when reading a game image.

```sh
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- gameplay-check \
  "$PROJECT/project.mteproj" "$OUTPUT" "$RUBY_IMAGE"
```

Supply an unmodified, readable 2 GiB Omega Ruby Rev 2 image or set `MTE_OR_RUBY_IMAGE`. The test restores the checkpoint into `$OUTPUT/test` before changing anything. It fills missing UI base slots from the image, preserves prior edits, rejects unmodified editor guides, and saves the terrain to the copied project. For future runs pass the copied project with a fresh output directory and omit the image. The copy must have all eleven verified brushes and the required UI. The compatibility script `res://tests/ui_gameplay_test.gd` runs the same code. Keep the output directory private, including both CIAs.

MapWorkshop reads the AD texture packs and GR field models from AREA_DATA and FIELD_DATA. The importer uses the original lawn, soil, sand, paving, water and bridge textures over the painted ground. It keeps the native tree crown and trunk together, and selects rock, fence, flower and tall grass geometry from the field meshes. These are field assets on the project's own grid and battle stage. The test preserves event positions, collision rules, encounters and battle cameras. Special bike tracks, overlays and lighting still use the standalone renderer.

The test and both compilers check each slot against the imported MTB1 file digest. The native reader accepts terrain tag 4 only on the complete set of eleven slots. It uses the existing RGB565 mesh layout. The memory monitor and both streaming modes keep the full set available when a battle uses scenery absent from the active page.

For a private regression check, run again without a source image using the saved test copy, then swap the lawn and path bindings on a disposable copy. Both builds must reject the swap. Check for green grass, textured rock tops, flowers above their leaves and tree trunks below their crowns. Check the ground and scenery during the trainer introduction, camera orbit and attacks.

Boot each output in a separate Azahar profile. Check Party, its gauges and trainer card, the Pokédex title, Bag, dialog, then a trainer battle. Check command taps, move PP, the HP change after a hit and both displays. Save lossless native 400 × 480 captures of the idle single battle with Fight selected, the 320 × 240 screen centered below and no screen gap. For the original Ruby battle PNGs, run the following comparison.

```sh
godot --headless --path misc/ctr/fieldkit --script res://tests/ui_capture_test.gd -- \
  --arena "$OUTPUT/test/data/ui.mteui" "$OUTPUT/standard.png" "$OUTPUT/large.png"
```

Use `--arena` for current projects with the player's HP at lower left. Omit it for earlier single battles with the player's HP at lower right.

The comparison uses opaque pixels in the original command art and HP labels, allowing for framebuffer color precision. It checks both sides of Fight, including the lower edge where the weather line used to cross. It does not assess animation, dynamic text or the complete game layout. Review those in the emulator.

### Watercolor character checks

Build both CIA modes with the player, NPC and partner GLBs unmarked. **Watercolor and ink** should already be selected under **Assets → Game artwork**. Confirm the result matches explicit watercolor. On a private copy, uncheck one assignment, save, reopen and confirm only that model uses standard lighting. Compare the same mesh, camera and lighting with the option off and on. Check the portrait on the touch screen, smooth painted highlights, dark contour, transitions between body parts and the animated silhouette from both sides. Let the single battle command menu idle for at least 15 seconds to see the reverse angle and close-up. Keep the terrain, interface and other models unchanged for comparison.

The optional art tag 5 retains the face and influence counts. The paint atlas shares regions by material and prioritizes the most used surfaces within 512 × 512 pixels. Each UV word stores a nine-bit texel index and seven bits of an octahedral normal. The ARM renderer rotates the extrusion with the joint pose, draws the original texture without the old face darkening and draws a second pass of the expanded back faces. Width varies with surface direction and camera distance. This approximates ink at handheld resolution. It does not execute Blender materials or import custom line pressure. Build with the matching runtime and editor.

### Compiler inputs

The standard compiler reads the active project's six data tables and referenced art. It constructs an SMDH with the project title, publisher and icon, an application descriptor and a one-file RomFS. The ARM code parses the versioned world in memory. Lengths, strings and mesh buffers are four-byte aligned. Update the magic in both game.cpp and independent_build.gd when changing that layout. The 20 MiB limit covers the resident prefix. MTE6 prefixes each map with ten words for permissions, environment, pins, encounter rate, transition actions and return destination, followed by group, entry and exit text. Map conditions and each species’ evolution paths follow the map table. It stores texture pixels in RGB565 with zero reserved for transparency. Meshes keep their three coordinates, UVs and face lighting. Rebuild earlier standalone checkpoints with a matched compiler and runtime.

### Streaming and memory checks

Both CIA modes use the little-endian MTEZ header. Its 36 bytes contain the magic, eight-byte build ID, 64-bit stream and audio lengths, 32-bit resident length and 32-bit storage mode. Mode 0 appends the stream to world.bin in a single RomFS, up to 1.5 GiB including 1 GiB of IMA audio. Mode 1 uses secondary NCCHs and PCM. The runtime also recognizes earlier unpaged worlds and MTEL.

The resident prefix includes battle tables, map metadata, event kinds and references, evolution rules and indexes. The stream contains audio, partners, field art, map pages and trainer weights and poses, in order. The ARM reader checks the final offset and validates page contents when fetched. The three-page cache keeps the current map and the first two unique outgoing warp targets. The renderer keeps current terrain and actor meshes, reuses shared resources on transitions, and reads at most two new pose samples per refill in battle or up to 16 outside battle.

**Build → Memory Usage Monitor…** measures the same compiler output without rendering audio or packaging a CIA. The CLI prints the report as JSON on the last line. Page sizes exclude allocator overhead. Texture estimates include power-of-two rounding and exclude the engine's fixed buffers.

```sh
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- memory /tmp/cove/project.mteproj
```

For an ARM diagnostic, run `make -C misc/ctr/standalone stream-checks`, put makerom and bannertool next to the resulting `build/stream-checks/mte.elf` and point `MTE_CTR_HOME` there for the test build only. Build either CIA with a project containing at least four linked maps and different scenery and trainers. Install in a separate Azahar profile. The diagnostic visits every map forward and backward, verifies page eviction, texture and weight residency and vertex counts, then displays the peak page bytes for comparison with the monitor.

### Standalone map capacity

Both MTEZ storage modes support 1–4,096 maps. A map can have 256 × 256 cells, 1,024 events and 128 encounters. The 20 MiB resident limit still applies to the directory and game data. Each resident event index uses one word for its kind and reference. Its full 48-byte ARM record lives beside the streamed page until eviction. The atlas groups 64 consecutive maps per page. UI numbers start at 1. Internal map indices start at 0.

An optional MTEO marker after the stream header enables 1,024-wide event references and a separate directory of up to 4,096 placed models. Each map page adds two counts, up to 256 eight-byte palette entries and one four-byte record per placement sorted by row. The footprint extends from the upper-left anchor by 1–64 tiles in each direction. Dimensions store the size minus one. Bits 12–15 and 16–19 retain the original low bits of width and depth. Bits 21–22 and 23–24 extend them to six bits. Bit 20 marks a solid rectangle and bit 25 marks a custom mask. The compiler writes blocked tiles into the existing collision grid and preserves the original ground rules on open tiles. The loader checks bounds, overlap and solid rectangles. Old placements require no conversion.

The camera searches back by the deepest footprint on the current map. Large or masked scenery stays visible when the anchor leaves the view. The depth buffer lets an arch or overhang hide the part of the player behind it. Open collision cells allow movement under the mesh. Keep the actual underside above the trainer’s head. Only the current map holds scenery meshes and textures in graphics memory. Models with identical textures share one sheet. The memory monitor counts each sheet once per map and each used mesh once regardless of placement count.

To check an overhang in Azahar, use a private player with separate Idle and Walk actions and a masked arch on a flat path. Place the anchor outside the initial camera view. Approach the open cells, pass under the span and continue north. Compare native captures of the approach, crossing and exit. The feet should alternate on the approach. As the span crosses the player on screen it should hide the head first, then the body. The head should emerge first on the far side. Check a solid pillar beside the opening. On a map with cycling enabled, mount from the atlas and dismount again. The bike and riding pose should appear and disappear together. Repeat the crossing in both CIA modes.

Run `make -C misc/ctr/standalone scenery-checks` for the full-capacity diagnostic. Supply a private project with 4,096 placed models distributed across 16 or more maps, including a map with 256 distinct models and a map with 1,024 events. Stage makerom and bannertool in `build/scenery-checks` and set `MTE_CTR_HOME` to that directory for the diagnostic only. Use a disposable Azahar profile because the diagnostic writes a save. Verify **Scenery passed** after both traversals for each CIA format. Use the ordinary runtime for releases.

Keep existing map and event order when extending a game. If no map exceeds 256 events, projects through 64 maps still write the 202,396-byte save. Larger projects read the earlier formats and write a 461,468-byte checksummed save with visited bits, pickup and story flags and upper bytes for partner met locations. A project with more than 256 events on any map writes the atlas save plus 192 bytes per map through the last expanded map and a second checksum. Existing saves load with missing high event flags clear. The project and installation IDs must match. Keep a backup for downgrades.

To test the boundary, use a new directory and a separate Azahar profile. The fixture includes a chain of real warp events and landing sites at both ends.

```sh
godot --headless --path misc/ctr/fieldkit --script res://tests/world_capacity_test.gd -- /tmp/linked
make -C misc/ctr/standalone capacity-checks
```

Place makerom and bannertool alongside `build/capacity-checks/mte.elf` and point `MTE_CTR_HOME` at that directory only for diagnostic builds. Build and install the linked world using each CIA option in turn. The diagnostic crosses all 4,095 forward doors, checks page eviction and visited bits, saves at map 4,096, reloads, then uses the atlas and Fly in both directions. Verify the pass message on the upper screen and the last map on the lower screen. Ship the ordinary `build/mte.elf`.

### Large standalone CIA

Use **Build → Build large .cia…** in Studio or run the following command with a new filename on a filesystem that supports large files.

```sh
godot --headless --path misc/ctr/fieldkit --script res://mte/ctr_cli.gd -- large-cia /tmp/cove/project.mteproj /tmp/cove-large.cia
```

Install the complete file in Azahar. This is an unsigned homebrew CIA with the same project and title IDs as the standard build. Use a separate profile when testing. A single file of 4 GiB or more will not fit on FAT32. No retail keys or source images are required.

The first NCCH contains the executable and resident world. Secondary NCCHs contain consecutive 128 MiB slices of 24 kHz mono 16-bit PCM and streamed game data, up to 128 slices (16 GiB). Each RomFS has a single stream.bin with an MTEP identifier, build ID, one-based index and payload length. The runtime checks the identity and length before using each archive. Only offsets inside a slice are narrowed to 32 bits. The editor stages one slice at a time with makerom, joins the contents with bounded memory and writes the CIA size, TMD content hashes and hash tree. The TMD signature is cleared after replacing placeholders. Content hashes check data integrity independently of signatures.

Run the first test for a 128 MiB boundary. The second puts a sprite across 4 GiB and can use up to 9 GiB of temporary disk space. Both tests use generated data, check the monitor against the packed header, verify the audio and split sprite against the inputs and check every content hash. The last command checks either kind of existing CIA.

```sh
python3 misc/ctr/standalone/tests/large_cia.py
python3 misc/ctr/standalone/tests/large_cia.py --over-4-gib
python3 misc/ctr/standalone/tests/large_cia.py --verify /tmp/cove-large.cia
```

### Standalone model limits

Each GLB can contain up to 12,288 triangles across 16 surfaces. Animated models use one armature with up to 256 bones and four joint weights per vertex. Existing smaller models keep their file format. Use matching editor and standalone 3DS runtime builds for rigs over 128 bones. Joint indices run from 0 to 255. Each active lane keeps 48 KiB of streamed poses, enough for eight samples at 128 bones or four at 256.

The 100,000-triangle active scene budget still applies. The compiler counts the seven largest partner meshes along with field geometry. Test the busiest scene with the full team and check texture and world memory separately.

### Rendering and battle tests

The upper display uses citro3d and a PICA200 vertex program for perspective, texture mapping and depth testing in the field and in battles. The runtime reuses imported meshes, batches small terrain tiles and generates the default characters and scenery in 3D. The editor thumbnail and lower LCD remain 2D. An assigned image is a flat surface. Use GLB or a converted mesh for volume. Hold L or R to orbit and tap the partner portrait for the next camera angle. L and R together reset north.

MTE6 stores a type count followed by each display name and a row of half-unit multipliers padded to four bytes. The first 18 type IDs keep their original roles. Moves, natures and abilities follow. Species refer to the three ability slots and specify the initial slot and nature. In the save, the two bytes that used to be padding now hold the individual nature and ability slot. Old zero-filled records select the first nature and primary slot. Keep the compiler, MapWorkshop and ARM runtime from the same release.

To build the battle test, run `godot --headless --path misc/ctr/fieldkit --script res://tests/battle_database_test.gd -- /tmp/battle.cia` from the repository root. In Azahar, press L to check the starter's Sound type, Driven nature, Resonance ability, the Attack boost and Defense penalty. Talk to the Scout and use Nudge. The opposing ability blocks the attack despite a 2× chart entry.

### Standalone field actions

See [field controls and project rules](../fieldkit/mte/README.md#field-actions-in-standalone-games) for badges, equipment IDs, scripts, travel surfaces and mount setup. The builder writes optional field metadata after trainer actions and before audio. It uses the existing map and event indices. A warp with range 257 packs its inclusive local tile bounds into its two unused sight words. The two upper path tags in the water byte select an east-west or north-south deck. Player slots 16–18 cover the Acro tricks and 19–25 cover rider variants. NPC slot 4 holds Walk.

Both CIA builders start from the standalone C++20 program linked with the ARM toolchain, libctru and citro3d. After packaging, the builder opens the final ExeFS, allows only the program, icon and banner, expands the compressed program and compares every byte with the page-aligned load segments of the local mte.elf. This checks the packaged program against the installed runtime. Build that runtime from trusted source. Imported graphics and sound remain separate project data.

To run the field regression harness, use `make parity-checks` and point MTE_CTR_HOME at build/parity-checks with makerom and bannertool available there. Use gameplay-check on a disposable private project and install each CIA into its own Azahar profile. It writes a test save and displays the failing source line or the number of checks passed. The production build excludes this harness.

The fixture uses the private Lantern Quay map order with home, garden, courtyard and a fourth deep water map. Keep the original art, terrain, props, events and UI. Bind each default equipment ID and badge with one in stock. The first two species learn the first move and then Surf at level 3. Give the second home encounter row the Old Rod method and the starter species. Enable flight, landing and escape to the garden from home. Enable landing in the garden. Widen the garden return zone to [11,12,14,13]. Bind a custom Surf model to the starter with seat height 0.53. Use these local field objects in the test copy.

~~~json
{
  "start": [
    ["bridge_ew",3,6,4], ["cut",14,4], ["rock_smash",15,4],
    ["strength",17,4], ["waterfall",2,15,11], ["dive",3,12,"deep",1,1]
  ],
  "deep": [["surface",1,1,"start",3,12]]
}
~~~

### Standalone defaults regression

Build `make defaults-checks` here. Use the same private gameplay procedure with `MTE_CTR_HOME` pointing to `build/defaults-checks` and a new save profile for each output. The harness writes and reloads saves, simulates field and battle inputs, and displays its totals and first failing line on the lower screen. Never ship this diagnostic ELF.

Start from the Lantern Quay fixture above. Keep the map and event order. Give the first trainer two partners. Use Nudge, Surf, Dive, Sweet Scent, Rock Smash, Dig, Teleport and Flash in move table order, with Dive in the third learned slot. Supply two 100-step Repels, an unowned `exp_share` and seven badges. Use the home map with escape to the garden, a normal grass table, an ordinary Surf table and a Rock Smash table. Enable darkness and set all three zone chances to 100 with one available item drop. Mark tiles (2,1) to (5,1) on the deep map as seaweed and provide that encounter table. See [the authoring options](../fieldkit/mte/README.md#standalone-field-and-battle-defaults).

The optional MFA3 block follows the MFA1 field records. It carries project overrides, eleven progression conditions, fifteen item slots (−1 for missing items) and sparse per-map settings. Explicit chance and drop-list flags distinguish scripted zeros from omitted keys. The runtime also reads MFA2 records as explicit overrides. Rebuilding the source project lets omitted settings inherit the new defaults. The loader keeps the defaults when no policy block is present. The lower ten bits of an event's range keep the old range and proximity data. Two bits select its layer and bit 12 opts a healer out of checkpoint updates. Existing save sizes stay fixed. The extended field version and Repel counter hold the new state, with zero reserved for legacy values.

The checks also exhaust all three Rock Smash outcomes through the field confirmation, test the puzzle bypass and missing rewards, enumerate 1,500 weighted item tickets and check all four fossils. They exercise manual search on steps 49 and 50, immediate recharge after a win, passive checks, animation expiry, both extremes of the movement delay and contact during a submerged interval.

### Field motion and battle framing

The standalone runtime implements the following behavior in C. The reference was an English Omega Ruby Rev 2 image (CTR-P-ECRA). Module offsets are relative to the unmodified RomFS file. Executable offsets are relative to the start of the decompressed ExeFS .code. Only public packaging and editor checks use sample data. Use the private gameplay procedure above for emulator runs.

| Behavior | Reference | Standalone implementation |
| --- | --- | --- |
| Walking and running | `DllField.cro` movement routines around `0x77a24` and `0x77b20`. Float values at `0x77ca0`, `0x77cac` and `0x77c98` give 18 units per tile, 18/7 per walking tick and 4.5 per running tick. | `field_motion.h` advances the player at 30 Hz. A full D-pad step takes seven ticks on foot or four when running. A short directional tap can turn the player in place. |
| Circle Pad and tracking | Southern Island movement traces in Azahar. After a partial stick movement the player can stop between cells. D-pad input brings the player back to center. The camera closes 15% of the initial tracking gap per tick. | The stick moves in a continuous direction, with a slow band at low pressure. Raw pad calibration and later camera acceleration are fitted to the traces. Collision, tile entry, saves and encounter checks use standalone map cells. |
| Field projection | Area archive `a/0/1/4`, members 8 and 17, camera records in the fourth area section. A Route 110 trace confirmed a 30° vertical field of view and 40.74° downward pitch. | Four selectable endpoints, a view-plane offset and 15- or 30-tick transitions. Standard uses distance 254.45 and offset 15.85, both divided by 18. The editor retains manual orbit and preset selection. |
| Command framing | `DllBattle.cro` around `0x3ce60` and `0x5cbc4` selects the largest active class on each side. The branches at `0x3cf44`, `0x3d1e4` and `0x3d75c` select singles, doubles and hordes. | `battle_camera.h` selects eye and aim positions for nine singles and nine doubles combinations at 30°. One standalone stage unit equals 100 battle units. Hordes use two views based on opponent size. Their positions and model caps fit the five target labels. |
| Battle entrances and idle shots | Wild and trainer view matrices in Azahar. The wild reveal uses a 39.89° lens, the banked send-out uses 35.23° and the first idle sweep uses 24.70°. | The renderer adapts the sampled angles to the model and message duration. Idle singles cycle from the command view through an orbit and a close-up. Input restores command framing. Custom trainer clips, throws and registration keep their own staging. |

For imported creature meshes the standalone camera can pull back along the view direction. The singles command shot, wild reveal and idle shots use the mesh height and horizontal radius to keep the silhouette inside the screen. This adjustment preserves the sampled angles and lens. The camera retains the size of a defeated combatant through the impact and faint animation. The fit is a standalone adaptation. Check for overlap with the HP panels separately.

To compare an independent trace, count one simulation tick per two 60 Hz video callbacks. For a view matrix with rotation R and translation t, recover the eye as −Rᵀt. In the Brawly single battle the small/medium command camera was at (155, 79, 386), aimed at (−47, 42, 0). In the Mossdeep double battle the large/medium camera was at (276, 420, 729), aimed at (−70, 55, 0). The field and multi ARM diagnostics below check the corresponding angles. Passing the local image to the multi test also checks selected module literals before building the diagnostic. The regular build needs no reference image.

### Steering, bikes and Surf

The following results come from isolated ARM routines on level ground. The standalone runtime implements the measured rules in C at 30 Hz with 18 field units per tile. For example, turning right from forward on the Mach Bike changes the visible direction by 27° and the velocity direction by 72° in the first tick. The resulting velocity is (8.559508, 2.781155) in the horizontal plane.

| Action | Rev 2 offsets | Measured rule |
| --- | --- | --- |
| Circle Pad | .code 0x3e31a4, 0x3e2a94, 0x3ddcd8 | Sneaking ranges from 18/112 to 18/14 units per tick. Walking ranges from 1 to 18/7. Facing follows 30% of a turn, course follows 80%. On land a turn over 120° snaps to the target. |
| Mach and Acro | DllField.cro 0x46a7c and 0x4673c, .code 0x3e0cdc and 0x3e0b60 | The bikes travel at 9 and 6.6 units per tick. Lean is capped at 10°. Mach release at 0x3e21f0 keeps 75% of the previous speed until the cutoff near 0.7875. |
| Acro tricks | DllField.cro 0x4ac74, 0x4b00c, 0x49648, 0x49244 | An eight-tick in-place or forward hop, a 14-tick side step with ten ticks of travel, and a 14-tick turn. Cubic fits to the distance and angle samples keep the error below 0.001 field units and 0.001 degrees. |
| Surf | .code 0x3e0e94, 0x3df65c, 0x3e0460 | Acceleration adds up to 1.5 units per tick. Releasing removes 1 per tick. States 4, 7, 8 and 10 cap speed at 5, states 11/12/14 at 3.5, state 13 at 5.4 and state 9 at 9. |
| Surf species | DllField.cro 0x2d2b0, command table 0x141fe4, handlers 0xa2810, 0xa612c, 0xa6b0c and 0x750fc | Default, Kyogre, Sharpedo and Wailmer select commands 4, 13, 14 and 15. Their motion states are 7, 8, 9 and 10. Only Sharpedo reaches 9. |
| Rail steering | .code 0x303560, 0x303574, 0x3e0b80, 0x3e0cfc and DllField.cro 0x64c28, 0x64cc4 | Attribute 0x6d constrains X and 0x6e constrains Z. Both bike routines align facing and course immediately. Acro side steps check the landing axis at 0x49594 and 0x495d0. |
| Muddy slopes | .code 0x303860 and 0x2f15e4, DllField.cro 0x2219c, 0x481cc, 0x4a1e8, 0x4a514 and 0x4aa54 | Attributes 0x69–0x6c produce direction IDs 3, 2, 0 and 1. Mode 1 and action 2 bypass the slip when the heading differs from downhill by more than two octants. Slip step durations are four ticks on foot and two while cycling, in either facing. |
| Slow Surf | .code 0x3e2b24 | Target speed ranges from 18/112 to 1.9 with processed pressure. A difference over 0.4 closes by 20% each tick. |

For a local reference check with Python and Unicorn 2 installed, run the following from the repository root. The script verifies the input digests before running the routines and never writes the inputs. The application, CI and Windows tools do not use this script.

~~~sh
python3 misc/ctr/standalone/tests/travel_reference.py /path/to/decompressed.code /path/to/DllField.cro
~~~

The probe supplies a species number in place of the party getter, resolves the four CRO handlers and measures the resulting motion caps. For slopes it supplies the facing ID and executes the angle comparison and branch. It also checks the bike response to both rail tags. The original collision system, model setup and complete event scripts are outside the probe.

Standalone stores these six tags in the existing cell detail byte, separate from art IDs 7–11. The painter uses uphill arrows. From eastward slip to southward slip, the tags in ascending order correspond to left, right, down and up arrows. The two rail tags follow in north–south and east–west order. The painter rejects blocked landings and conflicting placements. Ground art remains independent.

The Acro-only entry rule, centering, one-cell hop targets, climb input, 9-unit speed check and art are standalone adaptations. Slopes use a flat underlying map with a marked surface. The slip sequence follows the direction until clear ground, preserving a backwards slide when facing uphill. The original event also distinguishes forward and backward travel in DllFieldEventSlopeSlip.cro at 0x674. The controls, pad thresholds, hop height and 12-tick shoreline crossing remain approximations. Each new tile triggers one arrival. In-place hops, turns and blocked attempts leave the step count unchanged.

MTEC and MTEB are optional prefixes before the world version, in that order. The compiler omits each prefix when all species use its default. For each active prefix a word follows the species name in the same order. MTEC encodes Standard, Slow, Swift or Fast as 0 through 3. MTEB encodes Small, Medium or Large as 0 through 2. Old worlds use Standard and Small. The player animation slots 5 through 8 are Mach Bike, Acro Bike, Surf and Acro hop. Existing slots and NPCs retain their indices.

The saved cell and rider select the occupied surface. The high half of the version word stores the registered item mask. A checksummed puzzle tail records removed obstacles, pushed boulders and Strength for the current area. Older saves remain readable. Field save version 1 covers walking and Surf. Versions 2 and 3 record Mach and Acro bikes in the same checksummed layout. Version 4 plus the zero-based species index identifies a non-lead Surf user or a rider under a bridge. Loading validates party membership and the terrain, resets fractional offsets and speed, and honors current map permissions. A rail requires a valid Acro Bike save.

The runtime does not execute retail map scripts, replicate every horde camera condition or reproduce every battle animation. Encounter, battle and capture calculations are independent implementations.

### Wild encounter pacing

The standalone runtime measures distance in completed eligible tile entries. New maps start with step-based encounters. Each habitat has a selectable curve in [Map Properties](../fieldkit/mte/README.md#tune-wild-encounters-in-standalone). Old maps keep their fixed percentage and three protected steps. Neither the counter nor the current habitat is part of a save.

| Omega Ruby USA Rev 2 reference | Measured behavior |
| --- | --- |
| DllField.cro 0x7dfe8, 0xf308c | Attributes and zone header indices select the gain, period, cap and protected step count. Five distinct curves cover the observed land and Surf entries. |
| .code 0x302770, 0x302834, 0x30298c and 0x3e4778 | A fresh surface starts at 1. Progress on step n is n minus 1. After battle, suppress steps through the grace count, then use n minus that count. Add one gain per full period and clamp to the cap. |
| DllField.cro 0x9a86c and 0x7dcb4–0x7ddc8 | Lead abilities 35, 71 and 99 double the base. Abilities 1, 73 and 95 halve it. Held item 224 or 320 takes two thirds of the unmodified base. The command multiplier then truncates to an integer. Bike commands 1 and 2 use 80%, Surf commands 4, 13, 14 and 15 use 30% or 20% according to the movement query at 0x7c030. |
| DllField.cro 0x8b4a0–0x8b4f4 and archive a/0/1/3 | All 74 horde-enabled zone records have a horde rate of 10. A separate flag can add 10. The branch selects the horde pool on rolls strictly below the threshold. |
| DllField.cro 0x7dba4, 0x9aa88 and 0xf37f0 | Land weights are nine 10s, then 5, 4, 1. Water uses 50, 30, 15, 4, 1. Each rod and the horde table use 60, 35, 5. |

From the repository root, run the measurement with Python and Unicorn 2. The zone archive is optional. All inputs are local, read-only and digest checked. The probe executes the ARM branches with controlled tile, movement, lead, held item and random inputs.

~~~sh
python3 misc/ctr/standalone/tests/encounter_reference.py /path/to/decompressed.code /path/to/DllField.cro /path/to/a/0/1/3
~~~

Standalone maps use their painted habitat boundaries and map transitions in place of retail tile flags. The curve labels and default assignments are editor choices. Light Surf input selects the reduced command multiplier. Map authors control the horde rate directly, including any desired bonus. The runtime uses its existing generator and does not model every retail story, weather or external power modifier. DexNav, door and trainer triggers keep priority. Fishing bypasses the step counter.

The map word at the fixed-rate position keeps 0 through 100 for older maps. With bit 7 set, bits 0–6 encode the horde share and bits 8–10, 11–13 and 14–16 select grass, cave and Surf curves respectively. Reject invalid rates, unknown curve indices and reserved high bits. The current runtime reads both encodings. Use the updated runtime to build projects with the new settings.

Pass `--pacing` after both output paths to the production field test for Fernbank Trail. Go left into grass, north to Echo Cavern, or south to Surf. Dewling’s Ripple doubles encounter rates. Mosskit’s Canopy halves them. The Trail charm uses the held-item rule. To exercise the horde boundary, set the trail’s horde chance to 100 in a copy and compare with zero.

### Wild generation and DexNav

The standalone editor appends the wild event and six actions to the existing ability format. See [lead ability presets](../fieldkit/mte/README.md#choose-which-wild-pokémon-appear). No rule is inferred from a display name. The runtime resolves the lead once, chooses the habitat pool and row, rolls each member’s level and compares the strongest against the suppression thresholds. Only an accepted group enters battle. DexNav generates the pending member once. The catch path transfers the surviving member’s gender, item and nature into the existing save records.

Run the reference checks with Unicorn and your locally extracted USA Rev 2 files. Both inputs are hash checked. The probe executes the indicated ARM regions, supplying synthetic rows, type lookups and RNG results at call boundaries.

~~~sh
python3 misc/ctr/standalone/tests/generation_reference.py /path/to/decompressed.code /path/to/DllField.cro
~~~

| File-relative offsets | Observations used in standalone |
| --- | --- |
| DllField.cro 0x9a86c, 0x9aae4, 0x9ab98 | Lead ability flags, both type slots and one matching ticket per group member |
| DllField.cro 0x9ad4c, 0x9adb4, 0x9ae10, 0x9af4c, 0x9afb0, 0x9b000 | Level caps, horde hidden slot, gender preference and rejection thresholds |
| DllField.cro 0xe5b88, 0xe5bc0, 0xe5c70 | Nature override, item fallback, guaranteed and cumulative held-item branches |
| Decompressed .code 0x302590 and 0x302600 | Counter rollover, fifth encounter and 4% bonus for ordinary searches |
| DllField.cro 0x7d864, 0xe5680, 0xe5734, 0xe577c | Target levels, chain increments, hidden ability, independent perfect IV rolls from three to one, egg move and item overrides |
| DllField.cro 0xe5874 | Fractional shiny threshold per 10,000, four extra draws for a bonus and five or ten extra on encounters 50 or 100 |

#### DexNav clocks and Rock Smash

Run this optional comparison with Python, Unicorn 2, a host C++20 compiler and your unmodified local files. It checks input hashes, executes isolated ARM decisions, reads the shared event branches and measures effect tracks. The only code compiled by the host comparison is the standalone timing header and its small test driver.

~~~sh
python3 misc/ctr/standalone/tests/dexnav_reference.py /path/to/decompressed.code \
    "$ROMFS/DllField.cro" "$ROMFS/DllFieldEventContactEncount.cro" \
    "$ROMFS/a/0/1/3" "$ROMFS/a/0/2/9" "$ROMFS/a/2/6/7" "$ROMFS/a/2/6/8"
~~~

| File-relative measurement | Decision |
| --- | --- |
| .code 0x13470, 0x30230c, 0x3e4758 and 0x30251c | Walk 50 steps to recharge. Each 20 steps without a signal, a draw below 50 out of 100 passes the passive gate. A matching request spends the charge before placement. |
| DllFieldEventContactEncount.cro 0x504 and 0x5d4, .code 0x30253c | Encounter results 1 and 5 advance the chain and restore the charge. |
| DllField.cro 0x7bc40, 0x7c4d0, 0x7b648 and 0xf1028 | Stationary signals use 7, 6, 5, 4 or 3 cycles at chain lengths 0, 1, 2, 3 or 4 and above. The last animation request of the last cycle ends tracking. |
| DllField.cro 0x7b204 and 0x7b580, .code 0x3025c8 | Moving signals use 6, 5, 4, 3 or 2 cycles. Dwell lasts 91, 81, 71, 61 or 21 field updates. Entry and departure animations take additional time. The hidden interval lasts 31 through 60 updates. Both comparisons are strict. |
| a/2/6/7 and a/2/6/8 | The first match for each national number defines the timing. The C++ profiles group species by total cycle lengths, entry and final animation lengths, stops per route and ripple frequency. The comparison checks numbers 0 through 9999. |
| DllField.cro 0x5bb88 and 0x4cc40, a/0/2/9 member 46 | A single three-way choice leads to a battle, an item or neither. Regular rewards split at 60 and 90 out of 100. Version 27 selects the four Omega Ruby fossils. |
| a/0/1/3, encounter record byte 4 | Nine zones select regular rewards and nine select fossils. All others use no rewards when explicitly mapped. |

The game advances tracking on the existing 30 Hz field clock. The editor maps project Pokédex numbers to the measured timings. On custom terrain, movement uses the game's reachable cells and the closest matching effect timings for grass, soil, sand and water. The comparison covers the counters and effect lengths. Exact frame synchronization with the original renderer, matching movement coordinates and scripted story encounters are outside this check. See [Rock Smash rewards](../fieldkit/mte/README.md#rock-smash-rewards) for the item IDs and zone options.

Standalone keeps its own random generator, editable species defaults, map habitats, double formations and search controls. A DexNav target available only as a horde primary can still be searched in standalone. The project does not simulate every external field modifier, special search state or personality-generation step. The probes compare specific decisions and distributions. They do not reproduce an entire cartridge RNG stream.

Pass `--generation` after the two output paths to the production field test. In Willow Trail, step left and catch a Mosskit with an Ace orb. The demo’s custom Ripple always prefers Grass, raises levels and copies the lead’s nature. The two item slots both contain Trail fruit. Check for a level 9 Jolly Mosskit holding that fruit in the party before and after saving and loading. Existing projects keep their assigned ability rules.

### Fishing

The standalone build uses a separate weighted table per rod. Legacy `fish` rows select the Old Rod. The other keys are `good_rod` and `super_rod`. Bits 16–17 of the encounter word select the rod (0, 1 or 2) when the low two bits are 3. Bits 2–3 still encode formation and bits 4–15 encode the optional guest. Fishing remains a single habitat for battle and capture effects.

| Omega Ruby USA Rev 2 reference | Observation |
| --- | --- |
| DllFieldEventFishing.cro 0x1400, 0x15d4, 0x17e0 and 0x1688 | Wait for 30, 45, 60, 75, 90, 105 or 120 field ticks. A bite permits 10, 25, 40, 55 or 60 ticks to react. |
| DllFieldEventFishing.cro 0x17fc and DllField.cro 0x97e60–0x97eb4 | Rods use columns 5–7. All 68 fishing zones in a/0/1/3 store 50 for each rod. Subtract one, add bonuses and accept rolls strictly below the rate out of 100. |
| .code 0xe7ca8 and DllFieldEventFishing.cro 0xb0c–0xc54 | Add 20 points from 04:00 through 10:59 and 18:00 through 19:59. Each qualifying neighbor of the float adds 20, excluding the direction back to the angler. |
| DllField.cro 0x9a858 and 0x7dcb4 | Abilities 21 and 60 double the result for fishing. Cap at 100. Assign the Suction Cups / Sticky Hold preset to reproduce this in standalone. |
| DllField.cro 0x7df40, 0xe5b30 and DllFieldEventFishing.cro 0xe58, 0x1190 | Each prior hook adds two personality checks, capped at 20 links. Count the current hook after generating the encounter. A failed cast breaks the chain. |

Run the local measurement with Unicorn 2 and the same revision as the travel check. The fourth input is optional. The probe verifies file digests, supplies controlled rolls, hours, ability and terrain inputs, then executes the relevant ARM branches.

~~~sh
python3 misc/ctr/standalone/tests/fishing_reference.py /path/to/decompressed.code /path/to/DllField.cro /path/to/DllFieldEventFishing.cro /path/to/a/0/1/3
~~~

Standalone maps offer owned rods with matching encounter rows when the selected mount permits fishing. The float uses two open water tiles ahead or one in shallow water. Blocked or dry cardinal neighbors stand in for the original terrain queries. The 12-tick cast, lower-screen prompts, 3D prop placement and player action slots 9–11 are local choices. The timers use a 30 Hz field clock starting the response window at the visible cue. Extra shiny checks use the existing 1-in-4096 generator on the primary encounter. Changing rods and fleeing preserve the chain. Leaving the tile, starting a trainer battle, canceling, missing or reloading resets it. The chain is temporary.

For a playable fishing test pass `--fishing` after the two output paths to `field_battle_test.gd` with the production runtime. At Reedwater Pier, press A then X and pick a rod. The lead ability and the rock at the starting spot guarantee a bite. Hook a Good Rod encounter, catch it or run, then try a Super Rod from the same position. Check the chain counter, early and late inputs and fishing while surfing.

### Standalone field and battle checks

MTE9 adds move effects, item parameters, per-species training, wild items, regional numbers, Pokédex text and one habitat ID per encounter row. A presence word after evolution data indicates whether a motion block follows. The compiler still emits MTE6, MTE7 or MTE8 for projects that only need those features. Keep the wire indices in `field_rules.gd` and `field_data.h` synchronized.

The first six partners travel together. A checksummed save extension stores each partner’s IVs, EVs and four learned moves, where and how it was caught, the seen species, Repel steps and Exp. Share. Older party saves recover the level-based moves and use 15 IVs and zero EVs. The original single-partner format reconstructs the collection and starts with full PP. Keep a copy before updating. Older runtimes cannot load a newly written save. Keep move, item, species, event and map indices stable.

From the repository root, build the normal runtime first and place makerom and bannertool alongside it. Then run the following commands. The optional final argument to the editor test is your own Rev 2 image for a read-only profile check.

```sh
export MTE_CTR_HOME="$PWD/misc/ctr/standalone/build"
godot --headless --path misc/ctr/fieldkit --script res://tests/field_battle_test.gd -- /tmp/trail.mtepack /tmp/trail.cia
make -C misc/ctr/standalone field-checks
cp "$MTE_CTR_HOME/makerom" "$MTE_CTR_HOME/bannertool" "$MTE_CTR_HOME/field-checks/"
MTE_CTR_HOME="$MTE_CTR_HOME/field-checks" godot --headless --path misc/ctr/fieldkit --script res://tests/field_battle_test.gd -- /tmp/checks.mtepack /tmp/checks.cia
```

Use a fresh Azahar profile with both displays visible. The diagnostic image runs the ARM checks at boot and writes a test save to its emulated SD card. The production target excludes the checks. In the playable image step left, choose Bag and throw a Flash orb on turn one. Check the registration, level gain and move choice. Save and load. Face the water below the start and choose Surf or Fish, or face right to challenge the Scout. For a movement test without random encounters, pass `--travel` as the third user argument to the playable field test instead of an image. For the dedicated rail and slope course, pass `--terrain` to the playable build. Walk north for a slip, ride north on Mach for a climb or go west on Acro to reach the parallel rails. Fish for a Mosskit to try a faster Surf user. Use the usual encounter rate for the ARM diagnostic. The habitat and item controls are covered in the [Studio guide](../fieldkit/mte/README.md#standalone-encounters-and-battles).

The formulas are independent implementations. See the [Generation VI and VII capture reference](https://www.dragonflycave.com/mechanics/gen-vi-vii-capturing/) for shake and critical rolls. This runtime uses floating-point capture modifiers and a subset of the original game’s bonuses. It does not reproduce every rounding boundary or the original RNG.

### Standalone trainer decisions

The trainer form exposes seven profiles. The runtime adds bit 7 for doubles. The optional MTEA trainer word uses bit 0 for format, bits 1–9 for the profile and bit 16 to signal four following one-based item IDs. Zero means an empty slot. Original words 0 and 1 have no item list. A specific profile or nonempty bag selects MTEA even in a singles project. Classic singles use the shared scoring rules and retain their previous replacement sequence. Wild encounters keep their own selection logic.

The following read-only check needs Unicorn 2 and four unmodified local Omega Ruby USA Rev 2 files. Run it from the repository root. The script verifies the inputs by SHA-256. None of those files are required to build a game.

```sh
python3 misc/ctr/standalone/tests/trainer_reference.py "$CODE" "$ROMFS/DllBattle.cro" "$ROMFS/a/0/0/7" "$ROMFS/a/0/3/6"
```

| Evidence in this revision | Standalone behavior |
| --- | --- |
| Trainer archive, 949 records after the placeholder. Four 16-bit bag slots at offset 8 and a 32-bit rule mask at 16. | Author a profile and up to four HP or status remedies. The probe counts the 12 observed masks including doubles. |
| DllBattle offsets 0xa8d90, 0xa89b8 and 0xa911c. The native selector initializes 40 cells, dispatches by bit, excludes ally scores below 100 and draws among the highest eligible pairs. | `trainer_score.h` scores legal move and target pairs from 100. Predictions use the standalone damage functions without spending PP or activating battle events. |
| ExeFS offsets 0x405bb4, 0x406190 and 0x403308. The probe loads the local scripts and answers native queries with controlled HP, target, matchup, damage and random inputs. | Selected penalties and random thresholds for immunity, recovery, status, stage caps, knockout, priority, opening turns, ally support and lenient play. The probe also checks a separate script outside the selectable profiles. |
| DllBattle offsets 0x6ea8, 0x6f44, 0x7154 and 0xdb267. | Medicine comes before switches. The party gates are 6, 4, 2 and 1. A quarter of maximum HP is rounded down. Each slot can be committed to one active member. |
| DllBattle offsets 0x5df4, 0xa5fc, 0xa6d0, 0xcbe0 and 0xe130. | Reserve availability, final Perish Song turn, ineffective attacks, Encore and resistance to the previous hit. A reserve is generated once, retains its HP, status, PP and held item, and cannot occupy both lanes. |

The probe checks specific branches and script outputs. The game runs independent C rules and its own random generator. The remaining move and ability exceptions, special trainer scripts, exact damage prediction and non-medicine trainer items are outside this pass. The arena diagnostic covers selection, reservation and execution with the imported move records. Its two-case sweep of each move exercises execution and does not certify every scoring branch.

For a playable check, use the production runtime and makerom. Press A, face right, and speak to Scout. Choose Soft tap. The two opening attacks cannot hit your partner. Scout can switch before Soft tap lands. Choose Ripple to see Scout spend a Tonic. The switch and damage rolls can vary between runs.

```sh
godot --headless --path misc/ctr/fieldkit --script res://tests/field_battle_test.gd -- /tmp/scout.mtepack /tmp/scout.cia --trainer-ai
```

For a private art comparison, append paths to two self-contained GLBs, optionally followed by physical and special impact PNGs. The first model replaces the lead and the second replaces both opposing bodies. The test keeps the same names, type matchups and AI. Use separate outputs and keep the resulting checkpoint and game local. Inspect the entrance, impact, HP display and medicine message on both screens in Azahar. Both runs take fresh random draws.

Artwork tags 0 and 1 retain the original RGB565 format. Tags 2 and 3 are image-only RGBA4 impact textures for physical and special hits. Their sprites use the rendered mesh height and average vertex position with the current combatant rotation and translation. Each target gets a separate effect. The banked trainer entrance allows clearance for the imported mesh. This framing adjustment, particle timing, tint and motion are renderer choices. Importing a texture does not reproduce a retail effect sequence.

### Groups, DexNav and move profiles

For [regional forms](../fieldkit/mte/README.md#regional-forms), the compiler places an optional `MTEF` tag after any camera tag and before the MTEA or MTEX version. Immediately after the species count it writes one row per record. Each row contains six 32-bit words (base index, form number, hatchling index, one-based required item or zero, two egg groups) followed by the origin string. Species indices are zero-based. Form zero is the base. Files without links or offspring rules omit the tag. The save stores each individual species index. Discovery is independent of capture. The Pokédex paginates visible entries in form order, starting with the base if seen. Unseen records contribute zero pages.

Both CIA modes accept up to 1,200 species and form records. Keep existing record order when expanding a project. The runtime reads the original 512-slot and new 1,200-slot save formats by their header IDs, including the map, puzzle and Lua extensions. It writes the original layout when both the database and roster fit 512 slots. Wider saves require the current runtime. The last discovery and defeat words each contain 16 valid bits. Bit 15 in the travel word extends the Surf rider index for high slots.

Run `bash mapwork/check_editor.sh` from `misc/ctr` to check editing, round trips, grouping, browsing, inheritance and the Lua hook. For a private cartridge test, run `godot --headless --path fieldkit --script res://tests/regional_card_test.gd -- ORIGINAL.3ds NEW-OUTPUT.3ds` with the matching MapWorkshop and your own unmodified Rev 2 source. Keep both images private.

MTEA extends the MTE9 layout for standalone projects with group battles, Mega forms, extra move properties, egg moves or specialized equipment. Each encounter word uses bits 0–1 for habitat, 2–3 for formation and 4–15 for a one-based last-slot species ID. The upper word extends the fishing tag to other rods, seaweed, breakable rocks and deep sand. Zero repeats the primary species. Keep the move field order in `move_profiles.gd` synchronized with `game.cpp`. Unmodified basic projects retain their earlier battle layouts. The save reader accepts the earlier checksums and initializes missing search counters to zero.

The production game uses `arena.h` for active positions and reserves, `turns.h` for planning and action order, and `move_effects.h` for effects and end-of-turn processing. Live field positions are separate from party order. A temporary form or copied moveset must never overwrite the underlying party record. See the [setup and controls](../fieldkit/mte/README.md#double-battles-hordes-and-search).

From the repository root, use the normal runtime and makerom for the playable sample. Build the diagnostic in a separate directory. Set `LOCAL_IMAGE` to your own unencrypted English Rev 2 image only for the private catalog test.

```sh
export MTE_CTR_HOME="$PWD/misc/ctr/standalone/build"
godot --headless --path misc/ctr/fieldkit --script res://tests/multi_battle_test.gd -- /tmp/reef.mtepack /tmp/reef.cia
make -C misc/ctr/standalone multi-checks
cp "$MTE_CTR_HOME/makerom" "$MTE_CTR_HOME/bannertool" "$MTE_CTR_HOME/multi-checks/"
MTE_CTR_HOME="$MTE_CTR_HOME/multi-checks" godot --headless --path misc/ctr/fieldkit --script res://tests/multi_battle_test.gd -- /tmp/private.mtepack /tmp/private.cia "$LOCAL_IMAGE"
```

Use a fresh Azahar profile and both displays for each test. In the playable sample, walk one tile left. Toggle Mega Evolution and use Echo wave to isolate the guest. Throw a Prism. Walk back to the right and talk to the Scout with your new teammate. Start a separate save to try Select and track a hidden encounter.

The private diagnostic writes a test save at boot. It runs targeted checks of scanner state, capture, trainer replacements, Mega eligibility and specific effect outcomes. It also exercises every imported move in a double and a horde, checking PP where applicable, selected damage and stage results, legal HP and stat bounds, and cleanup of transient state. A pass establishes execution coverage for 621 move records across 361 effect IDs. Cartridge-equivalent behavior in every matchup would require separate comparison tests. Keep the private checkpoint, game and source image out of releases.

### Standalone ability checks

Without MTEA or MTE9 features, a project with trainer or partner animations uses MTE8. Without them, advanced rules and contact moves use MTE7. Older projects keep the MTE6 layout. All three formats use the same save layout. MTE7 adds one contact word to each move and a rule count to each ability. Each rule uses an eight-byte header followed by four bytes per test and effect. The compiler and loader validate counts, enum values, event restrictions and arguments. See the [visual editor and rule language](../fieldkit/mte/README.md#advanced-abilities-in-standalone-projects).

From the repository root, build the normal ARM application and place makerom beside it as described above. Use fresh output paths for both tests. The diagnostic target writes a separate runtime under `build/checks`.

```sh
export MTE_CTR_HOME="$PWD/misc/ctr/standalone/build"
godot --headless --path misc/ctr/fieldkit --script res://tests/ability_rules_test.gd -- /tmp/Ability-Lab.cia /tmp/Ability-Lab.mtepack
make -C misc/ctr/standalone ability-checks
cp "$MTE_CTR_HOME/makerom" "$MTE_CTR_HOME/bannertool" "$MTE_CTR_HOME/checks/"
MTE_CTR_HOME="$MTE_CTR_HOME/checks" godot --headless --path misc/ctr/fieldkit --script res://tests/ability_rules_test.gd -- /tmp/Ability-Checks.cia
```

In Azahar use both displays. The diagnostic image reports the result of the ARM checks at startup. In the playable Ability Lab, start a new game and face the Scout below the player. Press A to battle. Storm Guard starts rain and Wild Signal sets Grassy terrain in response. Nudge triggers Storm Guard’s two contact effects, raising the holder’s Attack and paralyzing the attacker. Restart and try Ripple to see the same battle without contact. The fixture uses a guaranteed activation for testing. The Static Charge preset uses 30%.

### Evolution checks

The compiler writes typed conditions and validates map, move, item, species and event references. The 3DS reader checks them again before play. Gender, friendship, held items, move counts, wins and defeated opponents travel with each partner. Quest objectives use existing trainer and pickup state. Talking to an NPC or reading a sign records a story flag. Previous save formats are migrated on load. Back up a save before updating.

The [editor guide](../fieldkit/mte/README.md#custom-evolutions) documents conditions and controls. For ROM-free gameplay checks, set MTE_CTR_HOME to the new build and run the following with an empty output folder.

```sh
godot --headless --path misc/ctr/fieldkit --script res://tests/evolution_test.gd -- /path/to/output
```

The fixtures share a test identity. Use a fresh Azahar profile for each and display both screens. For the battle cases start a new game, press A beside the Scout and use Nudge. The All case checks eight conditions together. The blocked case must keep Dewling at level 6. For the Cord case open the Bag and use the Linking Cord, then save and restart to verify the evolved partner. For the flag case walk one tile right and interact with the sign.

The project ID and title ID persist through checkpoints. The runtime checks both before restoring progress. A game update should preserve record order, event order and map coordinates because the save uses numeric indexes. For story changes that would invalidate progress, give the test build a separate identity. Back up the emulator profile before testing changes.

Run `bash misc/ctr/mapwork/check_editor.sh` for authoring tests. Install the test CIA in Azahar to check gameplay on both displays. No original game file, system keys, desktop game export or save from another game is needed. Refer to the [editor guide](../fieldkit/mte/README.md#build-a-standalone-game) for controls, supported project data and limits.

## Comparing behavior on two screens

Use observed inputs and screen output for comparisons. Keep the standalone build independent of game files, executable code, game assets and reference saves. A matching sequence verifies only that behavior.

- In an earlier dual-screen trainer battle recording the command screen led to a three-move picker. Four readings of its three PP counters at frames 39,960, 40,320, 40,680 and 41,040 were (35, 40, 25), (34, 40, 25), (33, 40, 25) and (32, 40, 25).
- To repeat the check, make a separate project with three moves at level 1, in that order of PP. Give the first move power 8 and accuracy 100. Place a trainer beside the player with a low-power partner that can take three hits. In Azahar open Fight, read the counters, choose the first move, wait for both actions and reopen Fight. Repeat for three turns. Only the selected counter should decrease. In a separate test, set its PP to 1 and verify that trying to reuse it while other moves remain costs no turn.
- Set up a test strip of tall grass with a single encounter entry. Test a Normal physical attack against a Ghost / Grass target. The hit should cost PP and leave HP unchanged. Use a higher-priority damaging move that inflicts sleep with 100% chance. Check the condition label, capture a weakened opponent, open the party and switch leads. Save, restart and reload to check the captured partner's condition, level and remaining HP.
- Try a separate project with a sloped GLB floor and distinct objects. Orbit and change height to inspect the visible faces, the player's contact with the floor and foreground occlusion. A 2D paint swatch is insufficient to verify the installable game.

## Sound and dual-screen output

Both framebuffers are required. The runtime streams assigned music and mixes cries and effects from the project image at 24 kHz. A project with no audio needs no DSP firmware. For audio setup and assignments see [the sound guide](../fieldkit/mte/README.md#add-a-cry-or-music).

The MUA2 audio extension assigns one-based clip IDs by bank. Music uses 1–2,048, cries use 2,049–6,144, effects use 6,145–10,240 and fanfares use 10,241–11,264. Zero denotes an empty reference. The compiler stores each assigned clip's playback parameters and either a new stream or an earlier clip with the same rendered samples. MTEZ stores the byte count for both audio formats. Legacy standard builds use an MUA2 footer and legacy large builds use MTEL.

Each IMA ADPCM block has a signed little-endian initial sample, a step index, a zero byte and up to 508 bytes of low-nibble-first codes. Full blocks hold 1,017 samples. The final block omits padding. Each of four voices caches two decoded blocks for arbitrary loop points. The mixer feeds four 1,024-sample buffers to NDSP during gameplay. Use the matching compiler and runtime together.

### Startup audio

In **Assets → Music & cries → Opening music**, assign Music tracks for the opening, title and New Game introduction as needed. These are optional MUA2 rules of kind 4, target 0, with slots 0, 1 and 2. An assignment requires a runtime with `MTE-STARTUP-AUDIO/1`. For themes with an embedded field program, rebuild the installed notebook runtime too. Projects without the rules keep the previous startup flow.

The opening plays the full recording once over the cover or starting scene. Both CIA modes queue at most four 800-sample blocks during startup. At natural completion the player waits for the last queued block. Skipping clears the DSP queue and starts the title cue at sample zero. Title and introduction tracks use the assigned loop settings. The first map selects its own music even with **Keep previous music** enabled. The custom Garnet movie launcher is separate from this cover sequence.

Run `res://tests/audio_test.gd` in Fieldkit to check both audio table formats. For a private gameplay check, assign distinct recordings to all three slots and the starting map. Use a project with introduction text. Enable looping on the opening recording, set **Keep previous music** on the map, then build both CIA modes. In each Azahar profile check the following.

1. Allow the opening to end, including the final partial buffer. The title should play once the opening finishes.
2. Reboot and skip with A, Start or touch. Hold the input. Only the title should open and its cue should replace the opening.
3. Choose New Game and advance the introduction. Check both transitions against the recordings.
4. Save in the field and reboot. Skip and use Continue. Listen for the saved map cue without a replay of the introduction.

To exercise every slot with distinct synthetic files, run the following with a new output directory and the runtime set up as above.

```sh
godot --headless --path misc/ctr/fieldkit --script res://tests/sound_banks_test.gd -- /path/to/output
```

Run banks.cia in Azahar with both screens and your DSP firmware. Start a game. The 440 Hz intro should play once, followed by the 660 Hz loop. Press A at the bell, dismiss the message, face right and immediately challenge the Scout. The 1,200 Hz effect, 1,600 Hz fanfare and 2,000 Hz cry should overlap the music. Each sound uses the last slot of its bank.

## Trainer actions

Use [Characters → Trainer animations](../fieldkit/mte/README.md#edit-trainer-animations) with a rigged GLB. MTE8 adds one block between evolution paths and audio. Each animated art ID has a bone count, a clip count, four joint indices and four normalized byte weights per corner. Each clip records its slot, sample count and a 3×4 floating-point skin matrix per joint and sample. The compiler converts parent-local P3A samples using the skin’s inverse binds and the same normalization as the renderer. The ARM loader checks bounds, joint references, slot IDs, weight sums and finite transforms.

Standalone player slots 12–14 hold the Surf versions of cast, wait and bite. Slot 15 holds Sneak. For player slots 9–14 only, bit 8 of the slot word indicates an optional rod grip track. The matrices are followed by one normalized XYZ float triple per sample. Unflagged clips keep the original layout. Bike attachment offsets are baked into the skin matrices and require no separate track. Rebuild from the project with the matching compiler and ARM runtime.

### Standalone partner motion

Assign embedded clips from [Game artwork](../fieldkit/mte/README.md#test-battle-artwork). The compiler writes the same skin block for trainer P3A and partner GLB actions. Only an enabled `species:` binding sets the `animated` flag in the project. Art IDs are role-specific. A partner requires slot 1, accepts the listed battle slots and cannot contain a rod track. Older projects leave this flag unset. Rebuild with the matching runtime.

#### Animated 3D summaries

In either standalone CIA, open Pokémon and select a party member. The upper screen draws its assigned battler. Press R to switch between Stats and Moves without restarting the idle, or use the D-pad to change the selected member. With a party icon bank installed, the small icons remain in the strip above the model.

For each species, assign a rigged GLB in **Assets → Game artwork**. Turn on **Use battle animations** and save the assignment. The model needs an **01 Idle** action. If present, the second idle follows three primary loops. The summary uses its own animation clock, the partner's shiny flag and the same skeletal and material tracks as battle. Static meshes keep their authored pose. A portrait-only assignment keeps its image. The notebook and standard runtimes accept the same project data.

Rebuild the CIA after updating the editor and the runtime. A notebook project with species models needs the matching installed `mte-notebook-icons.elf` even if its theme embeds an older ARM program. Use the notebook build instructions above. The compiler checks for the summary capability before packaging the game.

For a private regression pass, follow **Private UI gameplay checks** with a saved party containing both a tall and a wide battler. Try both CIA storage modes and both UI layouts. Check that the camera stays fixed while the joints move, that page changes preserve the pose, and that switching members changes the model, name and stats together. Open the trainer card, return to the field and enter battle to check texture reuse. The host test in `tests/summary_view_test.cpp` checks framing with both strip sizes and with no strip.

#### Animated battler materials

Use the matching Windows editor and ARM runtime. Extract the battler pack and assign its GLB under **Assets → Game artwork**. Select **Use battle animations**, save the assignment and rebuild either standalone CIA. Reassign older copies of a GLB to pick up a regenerated model. The game selects the palette from each combatant's shiny flag. It can show both colors of one species in the same battle. Touch-screen portraits use a separate static atlas for each palette.

The optional `MTE_battler_materials` extension stores a binary buffer view inside the GLB. Standard viewers can still display the fallback mesh and skeletal clips. Viewers that support `KHR_materials_variants` can select **Shiny** for the main color maps. Those viewers and editor thumbnails do not play the MTE texture animations. A third-party GLB round trip may strip the extension.

To regenerate one model, install Python 3, NumPy and Pillow. Use the extracted pack directory and the `oras_bch` reader folder from Blender ORAS. Keep a backup of the input.

```sh
python tools/battler_materials.py "/path/to/pack" updated.glb --reader "/path/to/oras_bch"
```

The exporter reads the matching GLB in `MTE/`, the working BCH in `ORAS/` and the original model and both texture banks in `ORAS/Source/`. Preserve the mesh, material and triangle order across the GLB and the working BCH. The exporter checks the source positions. A model with changed topology needs a matching base export first.

The editor verifies the payload digest, surface names, triangle counts and clip lengths. In both MTEZ modes the partner flags indicate skeletal data (1), a BMT1 or BMT2 packet (2) and an alternate portrait atlas (4). Flags 0 and 1 retain their previous layout. The packet follows the portrait data and precedes joint weights. Only the active battlers need resident material tables. Texture banks load on demand.

BMT1 stores per-corner coordinates and color, three texture units per surface, native texture data, render state and sampled UV offsets. The game uses the pose clock and holds each 30 Hz expression key until the next sample. A missing track keeps the material's base offset. Slot 8 is preserved for editing and excluded from battle playback. The renderer uses the project's lighting and ink, the exported texture stages and stencil volumes, and camera-facing quads for smoke emitters. Special geometry, particle motion and lighting can differ from the original game.

The exporter reads the signed red, green and blue lighting tables from the source model for surfaces with a third-unit normal map. It writes one set per surface, including parts that become visible only during an attack. For a custom model with a separate matching source, pass `--lighting-reference` and the path to that source. A missing table on an older model keeps that surface on the DOT3 lighting path. Re-export and reassign older GLBs to use their native tables. The game reads these maps in model space, so a generic glTF viewer that expects tangent-space normal maps will show different lighting.

For a model that changes visible meshes during a clip, add `--battle original.pb` with the matching original battle archive. BMT2 records the visibility of each animated surface separately from UV offsets. Meshes that share a material can have different visibility. Each clip starts with the model’s default visibility and the renderer holds the latest key on the pose clock. The portrait uses the default visibility for both texture banks. Save the original PB for later exports. Re-exporting a BMT2 file requires that input. Install the matching editor and runtime together before using these models. Older BMT1 packets still load.

Run the public checks from the repository root. For a private storage comparison, pass `-- /path/to/check-project` to the Godot command with only regenerated battler GLBs in its `models/` folder. The test compares the descriptors and payload bytes written in both modes.

```sh
c++ -std=c++17 misc/ctr/standalone/tests/battler_packet_test.cpp -o /tmp/battler-test
/tmp/battler-test
godot --headless --path misc/ctr/fieldkit --script res://tests/battler_materials_test.gd
```

For gameplay checks, follow the private procedure above. In both modes inspect the face during idle, an attack and a hit. Check that smoke leaves the face visible, flame stays attached through the pose and no stencil mask covers the touch-screen portrait. Compare a regular and shiny member of the same species, then return to the field to check that the texture state resets.

#### Motion measurements

To repeat the reference measurements, install Unicorn 2 and point the following command at your own decompressed USA Rev 2 ExeFS code, battle module and model GARC. The script reads one compressed bank at a time.

```sh
python3 tests/creature_reference.py /path/to/code.bin /path/to/DllBattle.cro /path/to/a/0/0/8
```

| Observed in Omega Ruby | Standalone use |
| --- | --- |
| Member zero maps a species to its first model index. Member `8 + 8 * index` contains a PB directory after LZ11 decompression. Its first section has 29 entries for a populated bank. | The builder uses action numbers from the supplied GLB rigs. It leaves the rest record and unsupported auxiliary slots out. |
| `DllBattle.cro` at `0x2d2b4` dispatches a model action. ExeFS at `0x36fbfc` calls `0x37281c`. At `0x372858` the caller adds two to a zero-based action before the directory lookup at `0x2adb24`. A missing entry returns zero. | Partner slot 1 corresponds to action zero. The probe runs that ARM lookup 28,942 times across 998 populated banks, including a past-end request for each. Ten more records have empty directories. |
| The idle branch at `0x638d8` selects a speed by status. The healthy branch calls the HP classifier at ExeFS `0x255cc0`. The probe checks 6,216 combinations of HP and status. | Frozen partners pause. Other major conditions and HP at or below one fifth halve idle speed. Each lane keeps its fractional time when speed changes. Attacks, damage and faint actions keep their own timing. |

| GLB slot group | Populated banks per slot | End frames for species 25 | End frames for species 150 |
| --- | --- | --- | --- |
| 1, 2 | 998, 516 | 34, 32 | 90, 90 |
| 4, 5, 6, 7 | 676, 676, 676, 320 | 15, 12, 20, — | 15, 20, 25, — |
| 9, 10, 11 | 927, 122, 6 | 55, 60, — | 40, —, — |
| 13, 14, 15 | 977, 174, 47 | 54, 55, — | 60, 60, 50 |
| 17, 18 | 997, 947 | 20, 48 | 20, 50 |

The role labels come from the supplied rigs. Standalone picks available variants by turn and hit index, plays the second idle after three main cycles and fits other actions to the existing battle beats. These timing choices are adaptations. The probe does not reconstruct the retail move scripts, all camera cues, material animations or particle systems.

The renderer measures each single send-out from the skinned vertices and reuses that range for drawing. Scenery on the camera side of stage center is culled so a wider orbit cannot pass behind a rock or tree. Identical poses in the same frame share vertices across lanes. Each participant has an independent action and transform. The rest mesh remains available if the frame runs out of dynamic vertices.

For an asset test, assign a skinned player with hand joints, a different skinned trainer, two skinned species with different silhouettes and both hit textures. Use a separate save. Keep the source art local and capture both screens in Azahar.

| Replay | Inspect |
| --- | --- |
| Circle Pad below and above 56%, then B and the D-pad | Sneak, Walk, Run, return to center and camera follow |
| Mach slope and Acro rail hop | Slide on foot, climb at speed, hands on bars throughout the hop and landing |
| Shore and Surf fishing | Rod grip, seated wait, bite, missed window, successful hook and encounter |
| Trainer and wild battles | Both entrance actions, reveal, idle camera, impact placement and silhouettes |
| Partner motion | Landing headroom, both attack categories, a repeated hit, low HP, frozen idle and a full faint before withdrawal |
| Hordes and doubles | Identical idle poses, one immune target during a spread hit, replacement form, and separate hit reactions |
| DexNav and capture | Search marker, tracked encounter, registration, party details and reload |

Repeat with the optional slots empty to check older projects. These replays cover presentation. The ARM checks exercise the encounter and battle rules independently.

The runtime blends adjacent 30 fps samples and skins the visible trainer geometry into the per-frame vertex stream. Shared meshes retain their original rest vertices. Movement uses two steps per cycle. Entrance actions are skippable and battle commands remain paused during the introduction.

Run the headless motion test with no arguments for an automatically generated two-bone fixture. The optional sample mode expects a skinned GLB with actions named Stand, Stride, Sprint and Greeting, then two unused output names for a checkpoint and CIA. The test prints the rig workspace for the optional Java companion test.

### Omega Ruby battle dimensions and camera

Standard and Large both use the same model-space dimensions. The normalized
mesh and joint tracks stay together for precision. The compiler stores the
original span, multiplied by the model's adjusted-to-reference height ratio,
in stage units. The runtime restores this span in battle. The 3D summary
continues to fit the selected partner into the summary window.

In **Pokémon → Stats & abilities → Battle model**, leave Camera on Automatic
and heights at zero to read the model's settings. Changing Camera only changes
the view. An explicit reference height recalibrates the mesh and requests a
fresh automatic adjustment unless a battle height is supplied. Settings are
per form. An existing explicit Small, Medium or Large selection is preserved.
Older compiled worlds and flat sprites retain their preset sizes.

Plain glTF uses meters. Legacy MTE battler exports and Blender ORAS exports
use centimeters. A GLB can provide a top-level extras object like this one.

```json
{"extras":{"MTE_OR_battle":{"cm_per_unit":1,"cm_height":200,"cm_adjust_height":130,"camera_class":1}}}
```

The material converter accepts `--battle-config` pointing to the eighth
member of the matching model group from a local Rev 2 archive. It reads a
raw or compressed configuration. The model record takes precedence over
measurement. When no height is supplied, MTE measures the transformed
upright mesh in centimeters. For a long-bodied model with a native length
reference, carry that reference in the GLB. Never interpret the entire tail
as standing height.

In the Rev 2 model setup near 0x46F754, a positive adjusted height wins.
Otherwise the adjustment is the integer part of h divided by (0.01 h)
to the power 0.43. The automatic camera class is Small below 80 cm,
Medium from 80 through 179 cm and Large from 180 cm. The model record
can override any class. The camera still uses the largest active class
on each side, including switches and form changes.

The optional MTBS header replaces the previous camera marker in worlds
with GLB partners. Each species receives a class word and an unsigned
16.16 span, from 1/65536 through 64 stage units. A zero span selects the
legacy path for a sprite. Use matching runtime binaries. The framing guard
samples the idle pose at its start and midpoint when a mesh becomes
resident. It can move the camera back to clear the HP plates. Crowded
formations use one shared multiplier to preserve the relative sizes.
These guards accommodate custom models and HUD positions.

Run `res://tests/battle_scale_test.gd` headlessly for the public checks.
An optional private folder argument with a models subdirectory reports
measured values for authored GLBs. Run the dual-screen gameplay check
above to verify actual Standard and Large output.
