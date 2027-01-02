#!/usr/bin/env python3
"""Build the private field notebook in a temporary copy of the matching MTE-OR sources."""

import argparse
import hashlib
import shutil
import subprocess
import tempfile
from pathlib import Path

PATCH_SHA = "9b645ee93474218c6072cefe0d37dbc12a17facc1dac2bfa9c5dc314d303b262"


def build(patch, tools):
    source = Path(__file__).resolve().parents[2]
    original = patch.read_bytes().replace(b"\r\n", b"\n")
    if hashlib.sha256(original).hexdigest() != PATCH_SHA:
        raise ValueError("Expected the approved Runtime/field.patch from KC-Notebook-Layout.")
    text = original.decode("utf-8")
    # The notebook paints its own dialogue frame. Leave the standard
    # background cache available only to projects using the ordinary UI.
    text = text.replace(
        " static void field(void) {\n \tconst Map *m = maps + game.map;\n \tworld_view();",
        " static bool field_particles() {\n"
        "@@ -2194,3 +2231,3 @@\n"
        " static bool use_dialogue_base() {\n"
        "-\treturn render_fps == 30 && mode == MESSAGE && !field_particles();\n"
        "+\treturn !ui_pixels[UI_FIELD_PAGES] && render_fps == 30 && mode == MESSAGE && !field_particles();\n"
        " }",
    )
    # Keep the door preparation in the context. Anchor the palette
    # reset on end_scene so post-render work can change independently.
    text = text.replace(
        " \t\tfield();\n-\t\tnav();",
        " \t\tif (door_busy()) {\n \t\t\tprepare_door();\n \t\t}\n \t\tfield();\n-\t\tnav();",
    ).replace(
        " \tend_scene(upper);\n \treturn 0;\n }",
        " \tend_scene(upper);",
    )
    # Notebook pages also use the shared end_scene and paired LCD swap.
    text = (
        text.replace(" \t\t\tif (limit_fps) {", " \t\t\tif (render_fps == 40) {")
        .replace(
            "+\t\tif (themed && FieldPages::draw()) {\n+\t\t\tend_scene(upper);\n+\t\t\treturn 0;\n+\t\t}",
            "+\t\tif (!themed || !FieldPages::draw()) {",
        )
        .replace(" \t}\n+\tpage_palette = false;", "+\t\t}\n \t}\n+\tpage_palette = false;")
    )
    # Keep the shared move clock intact. The notebook only changes the
    # ordinary ACT delay and the palette immediately before battle().
    text = text.replace(
        " }\n static float progress(void) {\n \treturn beat_length ? fminf(1.f, (float)(clock_ms - beat_start) / beat_length) : 1.f;\n",
        " \tif (playing_attack()) {\n",
    ).replace(
        " \t\tbattle();\n \t} else {",
        " \t\tbattle();\n"
        " \t\tif (playing_attack()) {\n"
        " \t\t\tif (!attack_clock.limit) {\n"
        " \t\t\t\tattack_clock.first_scene(svcGetSystemTick() * 30, SYSCLOCK_ARM11);\n"
        " \t\t\t\tif (paired) {\n"
        " \t\t\t\t\tattack_clock.pace_source(*active_presentation);\n"
        " \t\t\t\t} else if (arena_active && fight.foes == 3) {\n"
        " \t\t\t\t\tattack_clock.pace_triple(*active_presentation, render_fps == 40);\n"
        " \t\t\t\t}\n"
        " \t\t\t}\n"
        " \t\t\tattack_clock.presented(*active_presentation);\n"
        " \t\t}\n"
        " \t} else {",
    )
    # Keep the notebook mute option on the shared mixer. Its original hunk
    # used a fixed block size and a function-local queue index.
    text = text.replace(
        " \t\tint16_t *dst = mix_buffer + next * BLOCK;\n \t\tfor (int j = 0; j < BLOCK; j++) {",
        " \t\tw->nsamples = count;\n \t\tint16_t *dst = mix_buffer + next_wave * BLOCK;\n"
        " \t\tfor (unsigned j = 0; j < count; j++) {",
    ).replace("DSP_FlushDataCache(dst, BLOCK * 2);", "DSP_FlushDataCache(dst, count * 2);")
    # Attack samples bypass the music queue on their own DSP channels.
    # Reuse the same notebook setting when submitting those samples.
    text = text.replace(' #include "sound.h"', '+#define MTE_NOTEBOOK_MUTE page_options[5]\n #include "sound.h"')
    if text.count("+#define MTE_NOTEBOOK_MUTE") != 1:
        raise ValueError("Missing notebook audio option.")
    tools = tools.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="mte-book-") as tmp:
        work = Path(tmp) / "misc/ctr"
        for name in ("standalone", "dual_runtime"):
            shutil.copytree(source / name, work / name, ignore=shutil.ignore_patterns("build", ".git", "__pycache__"))
        subprocess.run(
            ["git", "apply", "--recount", "--whitespace=nowarn", "-"], input=text.encode(), cwd=tmp, check=True
        )
        for name in ("standalone", "dual_runtime"):
            cache = source / name / "build"
            if cache.is_dir():
                shutil.copytree(
                    cache, work / name / "build", ignore=shutil.ignore_patterns("*.elf", "play.o", "*.exe", ".git")
                )
        subprocess.run(["make", "-C", str(work / "standalone"), "all"], check=True)
        with tempfile.TemporaryDirectory(dir=tools) as staging:
            elf = Path(staging) / "mte-notebook-icons.elf"
            shutil.copyfile(work / "standalone/build/mte.elf", elf)
            elf.replace(tools / elf.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("patch", type=Path)
    parser.add_argument("tools", type=Path, help="Private MTE_CTR_HOME with the standard mte.elf")
    args = parser.parse_args()
    build(args.patch, args.tools)
