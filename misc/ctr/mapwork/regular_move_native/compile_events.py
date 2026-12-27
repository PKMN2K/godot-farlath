# SPDX-License-Identifier: MIT
"""Compile the position-independent move callbacks with Arm GNU Toolchain 13.2.Rel1."""

import hashlib
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

SOURCE = Path(__file__).resolve().parent
BASE = 0xD78C8


def compile_events():
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)

        def run(name, *args):
            return subprocess.check_output(["arm-none-eabi-" + name, *args], cwd=root, text=True)

        run("as", "-march=armv6k", SOURCE / "init.S", "-o", "init.o")
        run(
            "gcc",
            "-march=armv6k",
            "-marm",
            "-ffreestanding",
            "-Os",
            "-Wall",
            "-Werror",
            "-fno-jump-tables",
            "-fno-tree-switch-conversion",
            "-fno-unwind-tables",
            "-c",
            SOURCE / "native.c",
            "-o",
            "native.o",
        )
        run("ld", "-T", SOURCE / "native.ld", "init.o", "native.o", "-o", "native.elf")
        run("objcopy", "-O", "binary", "native.elf", "native.bin")
        syms = {
            row[2]: int(row[0], 16)
            for line in run("nm", "native.elf").splitlines()
            if len(row := line.split()) == 3 and row[1] == "T"
        }
        code = (root / "native.bin").read_bytes()
    entries = {
        "dispatch": 0,
        "field_table": 0x40,
        "projectile": 0x80,
        "camouflage": 0xA0,
        "nature_power": 0xC0,
        "secret_power": 0xE0,
        "terrain_timer": 0x100,
        "screen_hook": 0x120,
        "surge_registry": 0x160,
        "surge_descriptor": 0x220,
        "seed_descriptor": 0x230,
        "field_changed": 0x24C,
        "resolved_category": 0x250,
        "record_category_fp": 0x264,
        "record_category_r5": 0x26C,
        "previous_category": 0x28C,
        "pollen_menu": 0x2B0,
        "pollen_action": 0x2F0,
        "field_sequence": 0x320,
        "triage_descriptor": 0x3E0,
        "order_hook": 0x3F0,
        "trainer_hook": 0x3F4,
        "trainer_query": 0x410,
    }
    if any(syms[name] != BASE + offset for name, offset in entries.items()):
        raise ValueError("Unexpected entry address")
    table = bytearray()
    for line in (SOURCE / "events.lst").read_text(encoding="ascii").splitlines():
        number, *events = line.split()
        for event in events:
            kind, target = event.split(":")
            address = syms[target] if target in syms else int(target, 16)
            table.extend(struct.pack("<HHI", int(number), int(kind), address))
    return struct.pack("<4sIII", b"KCE1", len(code), syms["after_move"], len(table) // 8) + code + table


if __name__ == "__main__":
    blob = compile_events()
    Path(sys.argv[1]).write_bytes(blob)
    print(hashlib.sha256(blob).hexdigest())
