#!/usr/bin/env python3
"""Bake attack mesh color keys and blend modes from a private V3 pack."""

import argparse
import base64
import csv
import hashlib
import json
import math
import struct
import zlib
from functools import lru_cache
from pathlib import Path

from attack_mesh import bound_surfaces, sources

# Cue, model resource, first frame, frame count, blend mode, reserved, keys.
HEADER = struct.Struct("<4H2BH")
BLENDS = {0x76760000: 1, 0x16160000: 2, 0x16160202: 3, 0x01010000: 4}
LABELS = ("", "Alpha", "Add", "Reverse subtract", "Replace")
COLUMNS = (
    "Sequence", "Move", "Cue", "Model", "Surface", "Clip", "First frame", "Frames",
    "Delay", "Repeat", "Blend", "Color source", "Animated", "Keys", "Visible keys",
)


def modulation(surface):
    # Only take colors from simple multiply stages. Other combiners may
    # interpolate multiple constants and cannot be reduced to one tint.
    tev = surface.tev
    stages = tev["stages"]
    if len(stages) < 2:
        raise ValueError("Incomplete material stages")
    if stages[0][:3] == [0x03030330, 0, 0x10001] and stages[1][:3] == [0x0FEF0FEF, 0, 0x10001]:
        if (tev["constants"] >> 4) & 15 != 1:
            raise ValueError("Unexpected constant selector")
        return 2  # Constant 1
    if stages[0][:3] == [0x0E300E31, 0, 0x10001]:
        return 9  # Diffuse
    return 0


def channel(x):
    if not math.isfinite(x) or x < 0 or x > 1:
        raise ValueError("Material channel outside [0, 1]")
    return int(x * 255 + 0.5)


def colors(base, track, samples, delay, repeat, duration):
    if len(base) != 4 or not 1 <= samples <= 360 or not 0 <= delay < duration <= 360 or repeat not in (0, 1):
        raise ValueError("Invalid material timing")
    if track is None:
        return [bytes(map(channel, base))]
    if len(track.axes) != 4 or any(track.step):
        raise ValueError("Expected continuous RGBA")
    for axis in track.axes:
        if axis is not None and len(axis) not in (1, samples):
            raise ValueError("Wrong material channel length")
    result = []
    for frame in range(duration):
        if frame < delay:
            rgba = base
        else:
            t = frame - delay
            t = t % (samples - 1) if repeat and samples > 1 else min(t, samples - 1)
            rgba = [
                fallback if axis is None else axis[t % len(axis)]
                for fallback, axis in zip(base, track.axes)
            ]
        r, g, b, a = map(channel, rgba)
        result.append(bytes((r, g, b, a)))
    return result


def bake(page, timelines, clip, surfaces, blend, label, report):
    packet = bytearray()
    for seq, i, start, end, model, tile, surface, motions, _, _ in bound_surfaces(page, timelines, surfaces):
        matches = []
        for delay, number, loop in motions:
            animation = clip(number)
            tracks = [t for t in animation.tracks if t.material == surface.name]
            if tracks and delay < end - start:
                matches.append((delay, number, loop, animation.samples, tracks))
        if not matches:
            continue
        if len(matches) != 1:
            raise ValueError(f"Multiple material clocks on sequence {seq}, cue {i}")
        delay, number, loop, samples, tracks = matches[0]
        # Unit-zero offsets are handled by attack_mesh. Color and texture
        # animation on the same surface must use the same command clock.
        target = modulation(surface)
        paint = [t for t in tracks if t.target != 21]
        if len(paint) > 1 or (paint and (not target or paint[0].target != target)):
            raise ValueError(f"Unmapped material channel on sequence {seq}, cue {i}")
        base = surface.colors[target] if target else (1, 1, 1, 1)
        rgba = colors(base, paint[0] if paint else None, samples, delay, loop, end - start)
        mode = blend(model, surface.name)
        packet.extend(HEADER.pack(i, model, start, end - start, mode, 0, len(rgba)))
        packet.extend(b"".join(rgba))
        report.append((
            seq, label, i, model, surface.name, number, start, end - start, delay, loop,
            LABELS[mode], {0: "Texture", 2: "Constant 1", 9: "Diffuse"}[target],
            int(bool(paint)), len(rgba), sum(key[3] != 0 for key in rgba),
        ))
    return bytes(packet)


def convert(root, reader):
    folder = root / "Source/OmegaRuby"
    banks = folder / "Banks"
    timelines = json.loads((folder / "Attack-cues.json").read_text("utf-8"))
    moves = json.loads((root / "MTE/moves.json").read_text("utf-8"))
    clip, surfaces = sources(banks, reader)
    from oras_bch import read_assets, read_pica

    @lru_cache(maxsize=128)
    def modes(number):
        bank = read_assets.H3D((banks / f"Models/{number:04}.bch").read_bytes())
        (at,) = bank.entries(0)
        result = {}
        for entry in bank.array(at + 0x34, 44, 4096):
            name = bank.name(entry + 40)
            params = bank.uint(entry)
            frag, _, _ = read_pica.registers(bank.data, params + 0xC8)
            if name in result:
                raise ValueError(f"Duplicate material {name} on model {number}")
            result[name] = frag.get(0x101)
        return result

    def blend(number, name):
        word = modes(number)[name]
        if word not in BLENDS:
            raise ValueError(f"Unsupported blend on model {number}, surface {name}")
        return BLENDS[word]

    output, report = {}, []
    for row in moves.values():
        for part, modestring in row.get("surface_modes", {}).items():
            text = row[part] if part in row else row["variants"][part]
            digest = hashlib.sha256(text.encode("ascii")).hexdigest()
            if digest != modestring[:64]:
                raise ValueError("Move page changed since export")
            page = zlib.decompress(base64.b64decode(text, validate=True))
            packet = bake(page, timelines, clip, surfaces, blend, row["name"], report)
            if packet:
                output[digest] = base64.b64encode(packet).decode("ascii")
    return json.dumps(output, sort_keys=True, separators=(",", ":")).encode("ascii"), report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pack", type=Path)
    parser.add_argument("--reader", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    data, rows = convert(args.pack, args.reader)
    args.out.write_bytes(data)
    if args.report:
        with args.report.open("w", newline="", encoding="utf-8") as stream:
            csv.writer(stream).writerows([COLUMNS, *rows])
    print(len({r[0] for r in rows}), "pages,", len(rows), "surfaces,", hashlib.sha256(data).hexdigest())
