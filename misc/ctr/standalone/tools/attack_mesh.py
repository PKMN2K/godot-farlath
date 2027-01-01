#!/usr/bin/env python3
"""Bake unit-zero mesh offsets from a private Omega Ruby attack pack.

Pass --reader with the oras_bch directory from Blender ORAS. This uses
the standalone H3D reader and NumPy without starting the Blender UI.
"""

import argparse
import base64
import hashlib
import json
import math
import struct
import sys
import types
import zlib
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path

HEADER = struct.Struct("<HHHBB4h")
PAIR = struct.Struct("<2h")


# The high flag follows the existing U/V step bits. Each extended
# record ends with a buffer, the update mask, alpha test and six
# texture environment stages. All scale fields in this bank are zero.
COMBINE = 8
PROGRAM = struct.Struct("<IHH24I")


def combiner(surface):
    tev = surface.tev
    stages = tev["stages"]
    if len(stages) != 6 or any(len(s) != 5 or s[4] for s in stages):
        raise ValueError("Unexpected attack combiner layout")
    # These simple multiply stages already have their static and
    # animated multipliers in the per-frame RGBA keys.
    if stages[0][:3] == [0x0E300E31, 0, 0x10001]:
        return b""
    if stages[0][:3] == [0x03030330, 0, 0x10001] and stages[1][:3] == [0x0FEF0FEF, 0, 0x10001]:
        return b""
    if tev["alpha"] not in (0x10, 0x61) or tev["update"] not in (0, 0x100, 0x800):
        raise ValueError("Unsupported attack combiner state")
    words = []
    for src, op, fn, color, _ in stages:
        if src & ~0x0FFF0FFF or any(((src >> n) & 15) not in (0, 1, 2, 3, 13, 14, 15) for n in (0, 4, 8, 16, 20, 24)):
            raise ValueError("Unsupported texture input")
        if op not in (0, 8, 0x200, 0x142200, 0x160200, 0x162200) or fn not in (
            0,
            1,
            4,
            8,
            9,
            0x10000,
            0x10001,
            0x40001,
        ):
            raise ValueError("Unsupported attack combiner operation")
        words.extend((src, op, fn, color))
    return PROGRAM.pack(tev["buffer"], tev["update"], tev["alpha"], *words)


def fixed(value):
    if not math.isfinite(value) or not -8 <= value < 8:
        raise ValueError("Mesh material transform out of range")
    result = round(value * 4096)
    if result >= 32768:
        raise ValueError("Mesh transform exceeds signed Q12")
    return result


def encode(index, delay, loop, surface, clip, track, program=b""):
    mode, sx, sy, angle, u, v = surface.uv[:6]
    s, t = surface.wrap[:2]
    if mode or angle or min(s, t) < 0 or max(s, t) > 3 or min(sx, sy) <= 0:
        raise ValueError("Unsupported mesh mapping")
    if loop not in (0, 1) or not 0 <= delay < 360 or not 1 <= clip.samples <= 360:
        raise ValueError("Invalid mesh clock")
    if track.target != 21 or track.material != surface.name or len(track.axes) != 2:
        raise ValueError("Wrong mesh material")
    if not fixed(sx) or not fixed(sy):
        raise ValueError("Mesh scale below Q12 precision")
    flags = loop | (COMBINE if program else 0)
    values = []
    for j, axis in enumerate(track.axes):
        if axis is None:
            axis = ((u, v)[j],)
        if len(axis) not in (1, clip.samples):
            raise ValueError("Invalid mesh animation length")
        if track.step[j]:
            flags |= 2 << j
        values.append([fixed(x) for x in axis])
    header = HEADER.pack(index, delay, clip.samples, s | (t << 2), flags, fixed(sx), fixed(sy), fixed(u), fixed(v))
    return (
        header + b"".join(PAIR.pack(*(axis[i % len(axis)] for axis in values)) for i in range(clip.samples)) + program
    )


def bindings(timeline):
    # Normal and grouped model commands have independent slots. A later
    # spawn can reuse a slot while an earlier copy is still visible.
    active = {}
    groups = defaultdict(list)
    for start, end, group, lane, command, args in timeline:
        if command in (63, 123):
            item = []
            groups[start, args[0]].append(item)
            active[group, lane, 82 if command == 63 else 137] = (start, end, item)
        elif command in (82, 137):
            entry = active.get((group, lane, command))
            if entry and entry[0] <= start <= entry[1]:
                entry[2].append((start - entry[0], *args))
    return groups


def sources(folder, reader):
    import numpy as np

    package = types.ModuleType("oras_bch")
    package.__path__ = [str(reader)]
    sys.modules["oras_bch"] = package
    from oras_bch import material_anim, read_assets

    def load(kind, number):
        return read_assets.H3D((folder / kind / f"{number:04}.bch").read_bytes())

    @lru_cache(maxsize=128)
    def clip(number):
        (result,) = material_anim.clips(load("Materials", number))
        return result

    @lru_cache(maxsize=128)
    def surfaces(number):
        bank = load("Models", number)
        (at,) = bank.entries(0)
        model = bank.model(at)
        result = defaultdict(list)
        for i, surface in enumerate(model.materials):
            parts = [
                mesh.attributes[4][triangles.ravel(), :2]
                for mesh in model.meshes
                if mesh.material == i
                for triangles, _, _ in mesh.parts
            ]
            if not parts:
                continue
            uv = np.vstack(parts)
            if not np.isfinite(uv).all() or np.abs(uv).max() > 16:
                raise ValueError("Invalid source texture coordinates")
            # Match the V3 page's ordered triangle corners, including its
            # tolerance for values at the edge of a normalized cell.
            unit = np.where((uv < -0.001) | (uv > 1.001), uv % 1, uv.clip(0, 1))
            signature = np.rint(unit * 255).astype("u1").tobytes()
            result[signature].append((surface, np.rint(uv - unit).astype("i1")))
        return result

    return clip, surfaces


def bound_surfaces(page, timelines, surfaces):
    _, _, count, vertices, indices, audio, _, _ = struct.unpack_from("<8I", page)
    points = 131104 + 20 * count
    faces = points + 8 * vertices
    footer = faces + ((2 * indices + 3) & ~3) + ((audio + 3) & ~3)
    sequence = struct.unpack_from("<I", page, footer)[0]
    links = bindings(timelines[str(sequence)][1])
    seen = Counter()
    for i in range(count):
        start, end, tile, _, first, length, _, _, model = struct.unpack_from("<8HI", page, 131104 + 20 * i)
        slots = links.get((start, model))
        if not length or not slots or not any(slots):
            continue
        corners = struct.unpack_from(f"<{length}H", page, faces + first * 2)
        signature = b"".join(page[points + 8 * j + 3 : points + 8 * j + 5] for j in corners)
        candidates = surfaces(model).get(signature)
        if not candidates:
            raise ValueError(f"Unmatched mesh on sequence {sequence}, cue {i}")
        # Several layers can have identical UVs. Keep the source surface
        # order within each spawn and the spawn order within the timeline.
        key = start, model, signature
        spawn, layer = divmod(seen[key], len(candidates))
        seen[key] += 1
        surface, offsets = candidates[layer]
        if spawn >= len(slots):
            raise ValueError(f"Unexpected mesh instance on sequence {sequence}, cue {i}")
        yield sequence, i, start, end, model, tile, surface, slots[spawn], corners, offsets


def bake(page, timelines, clip, surfaces, report, combiners=False):
    records = []
    shifts = {}
    for sequence, i, start, end, model, tile, surface, motions, corners, offsets in bound_surfaces(
        page, timelines, surfaces
    ):
        for delay, number, loop in motions:
            animation = clip(number)
            track = next((x for x in animation.tracks if x.target == 21 and x.material == surface.name), None)
            if track is None or delay >= end - start:
                continue
            program = combiner(surface) if combiners else b""
            records.append(encode(i, delay, loop, surface, animation, track, program))
            for vertex, pair in zip(corners, offsets):
                shift = tuple(map(int, pair))
                if shifts.setdefault(vertex, shift) != shift:
                    raise ValueError("Incompatible UV seams on shared vertices")
            report.append(
                (sequence, i, model, surface.name, tile, number, delay, animation.samples, loop, *surface.wrap[:2])
            )
            break
    if not records:
        return b""
    fixes = [struct.pack("<Hbb", j, u, v) for j, (u, v) in sorted(shifts.items()) if u or v]
    return struct.pack("<HH", len(fixes), len(records)) + b"".join(fixes + records)


def convert(root, reader, combiners=False):
    source = root / "Source/OmegaRuby"
    timelines = json.loads((source / "Attack-cues.json").read_text("utf-8"))
    moves = json.loads((root / "MTE/moves.json").read_text("utf-8"))
    clip, surfaces = sources(source / "Banks", reader)
    output, report = {}, []
    for row in moves.values():
        for part, modes in row.get("surface_modes", {}).items():
            text = row[part] if part in row else row["variants"][part]
            digest = hashlib.sha256(text.encode("ascii")).hexdigest()
            if digest != modes[:64]:
                raise ValueError("Move page changed since export")
            page = zlib.decompress(base64.b64decode(text, validate=True))
            packet = bake(page, timelines, clip, surfaces, report, combiners)
            if packet:
                output[digest] = base64.b64encode(packet).decode("ascii")
    return json.dumps(output, sort_keys=True, separators=(",", ":")).encode("ascii"), report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pack", type=Path)
    parser.add_argument("--reader", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--combiners", action="store_true", help="include MTE-OR-COMBINERS/1 texture stages")
    args = parser.parse_args()
    data, rows = convert(args.pack, args.reader, args.combiners)
    args.out.write_bytes(data)
    print(len({row[0] for row in rows}), "pages,", len(rows), "mesh tracks,", hashlib.sha256(data).hexdigest())
