#!/usr/bin/env python3
"""Bind command 56 particle groups to the model instances on Omega Ruby V3 pages."""

import argparse
import base64
import csv
import hashlib
import json
import struct
import sys
import types
import zlib
from collections import defaultdict, deque
from dataclasses import dataclass, field
from functools import lru_cache
from pathlib import Path

import numpy as np

import attack_skeleton as rig
from attack_particles import Bank

HEADER = struct.Struct("<6H")
COLUMNS = (
    "Sequence", "Move", "First cue", "Cues", "Emitter", "Parent cue", "Model", "Group",
    "Joint", "Resolved joint", "Start", "Stop", "Detached", "Samples",
)


@dataclass
class Model:
    start: int
    end: int
    number: int
    track: list = field(default_factory=list)
    cue: int = -1


@dataclass
class Emitter:
    start: int
    end: int
    number: int
    parent: int = -1
    name: str = ""
    detach: int = 0


def bindings(timeline):
    models, emitters = defaultdict(list), defaultdict(deque)
    active, live = {}, {}
    for start, end, group, lane, cmd, args in timeline:
        slot = group, lane
        if cmd == 63:
            item = Model(start, end, args[0])
            active[slot] = item
            models[group].append(item)
        elif cmd == 80:
            item = active[slot]
            number, channel, loop = args
            if channel or loop not in (0, 1) or not item.start <= start < item.end:
                raise ValueError("Invalid model clock")
            item.track.append((start - item.start, number, loop))
        elif cmd == 43:
            emitter = Emitter(start, end, args[0])
            emitters[args[0]].append(emitter)
            live[slot] = emitter
        elif cmd == 56:
            emitter = live[slot]
            if len(args) != 12 or any(args[9:]) or not emitter.start <= start < emitter.end:
                raise ValueError("Invalid particle attachment")
            if args[0] == 0xFFFFFFFF:
                if not emitter.name or emitter.detach or start <= emitter.start:
                    raise ValueError("Unpaired particle release")
                emitter.detach = start
            else:
                name = struct.pack("<8I", *args[1:9]).split(b"\0")[0].decode("ascii")
                if not name or emitter.name or start != emitter.start:
                    raise ValueError("Unsupported particle attachment")
                emitter.parent, emitter.name = args[0], name
    return models, emitters


def joint_positions(model, name, instance, load_clip):
    # Command strings can identify a whole model or a fixed-length prefix.
    # An exact bone always wins (e.g. the two sword nodes in Leaf Blade).
    names = [b.name for b in model.bones]
    if name in names:
        matches = [names.index(name)]
    elif model.name.startswith(name):
        matches = [0]
    else:
        matches = [i for i, n in enumerate(names) if n.startswith(name)]
    if not matches:
        raise ValueError(f"Unknown attachment {name} in {model.name}")
    ticks = 2 * (instance.end - instance.start)
    if instance.track and matches != [0]:
        matrices = rig.timeline_matrices([names[j] for j in matches], instance.track, ticks, load_clip)
        xyz = matrices[:, :, :3, 3]
    else:
        rest = np.linalg.inv(rig.inverse_bind(model.bones))[matches, :3, 3]
        xyz = np.broadcast_to(rest, (ticks, len(matches), 3))
    # Both Light Screen layers have the same pivot. Never choose between
    # similarly named bones whose positions actually differ.
    if not np.allclose(xyz, xyz[:, :1], rtol=0, atol=1e-6):
        raise ValueError(f"Ambiguous attachment {name} in {model.name}")
    return xyz[:, 0], names[matches[0]]


def assign_models(models, cues, load_model):
    # Only the first camera lane of a group is present on a V3 page.
    # Different groups can share model ID, start and end, but not a cue.
    slots = defaultdict(deque)
    for i, (start, end, _, _, _, length, _, _, number) in enumerate(cues):
        if length:
            slots[start, end, number].append(i)
    for instances in models.values():
        seen = set()
        for item in instances:
            key = item.start, item.end, item.number
            if key in seen or not slots[key]:
                continue
            seen.add(key)
            _, _, layers = load_model(item.number)
            if len(slots[key]) < layers:
                raise ValueError("Incomplete attack model")
            item.cue = slots[key][0]
            for _ in range(layers):
                slots[key].popleft()


def encode(first, width, parent, key, stop, positions):
    if not len(positions) or not np.isfinite(positions).all():
        raise ValueError("Missing attachment samples")
    xyz = np.rint(positions * 2048)
    if xyz.min() < -32768 or xyz.max() > 32767:
        raise ValueError("Attachment outside Q11 range")
    if np.all(xyz == xyz[0]):
        xyz = xyz[:1]
    data = xyz.astype("<i2").tobytes()
    return HEADER.pack(first, width, parent, key, stop, len(xyz)) + data + bytes(-len(data) % 4)


def bake(page, timelines, load_model, load_clip, width_of, label, report):
    _, _, count, vertices, indices, audio, _, _ = struct.unpack_from("<8I", page)
    base = 131104 + 20 * count + 8 * vertices + ((indices * 2 + 3) & ~3) + ((audio + 3) & ~3)
    sequence = struct.unpack_from("<I", page, base)[0]
    timeline = timelines[str(sequence)][1]
    if not any(cmd[4] == 56 for cmd in timeline):
        return b""
    models, emitters = bindings(timeline)
    cues = [struct.unpack_from("<8HI", page, 131104 + i * 20) for i in range(count)]
    keys = [0]
    for cue in cues:
        keys.append(keys[-1] + cue[1] - cue[0])
    assign_models(models, cues, load_model)
    directory = [0] * ((count + 2) & ~1)
    offset = len(directory) * 2
    records = []
    i = 0
    while i < count:
        start, end, _, _, _, geometry, _, _, number = cues[i]
        if geometry:
            i += 1
            continue
        # V3 shifts first births by up to a frame. Taking the nearest
        # start instead of bank order swaps adjacent rocks in Ancient Power.
        width = width_of(number)
        first = i
        i += width
        if not width or i > count or not emitters[number] or any(c[5] or c[8] != number for c in cues[first:i]):
            raise ValueError(f"Incomplete emitter {number} on {sequence}")
        emitter = emitters[number].popleft()
        if not emitter.name:
            continue
        if start - emitter.start not in (0, 1) or end != emitter.end or any(c[:2] != (start, end) for c in cues[first:i]):
            raise ValueError(f"Stale emitter clock on {sequence}")
        stop = emitter.detach or end
        parents = [m for m in models[emitter.parent] if m.cue >= 0 and m.start <= start < stop <= m.end]
        if len(parents) != 1:
            raise ValueError(f"Missing or ambiguous parent on {sequence}, cue {first}")
        parent = parents[0]
        model, unit, _ = load_model(parent.number)
        xyz, joint = joint_positions(model, emitter.name, parent, load_clip)
        begin = 2 * (start - parent.start)
        xyz = xyz[begin : begin + 2 * (stop - start)]
        record = encode(first, width, parent.cue, keys[parent.cue], stop, (xyz - unit[:3, 3]) / unit[0, 0])
        directory[first + 1 : i + 1] = [offset] * width
        offset += len(record)
        records.append(record)
        report.append((
            sequence, label, first, width, number, parent.cue, parent.number, emitter.parent,
            emitter.name, joint, start, stop, int(bool(emitter.detach)), HEADER.unpack_from(record)[5],
        ))
    if any(e.name for queue in emitters.values() for e in queue) or offset > 65535:
        raise ValueError(f"Unmatched attachment or oversized section on {sequence}")
    directory[0] = offset
    return struct.pack(f"<{len(directory)}H", *directory) + b"".join(records)


def convert(root, reader):
    package = types.ModuleType("oras_bch")
    package.__path__ = [str(reader)]
    sys.modules["oras_bch"] = package
    from oras_bch import read_assets

    source = root / "Source/OmegaRuby"
    banks = source / "Banks"
    timelines = json.loads((source / "Attack-cues.json").read_text("utf-8"))
    moves = json.loads((root / "MTE/moves.json").read_text("utf-8"))

    @lru_cache(maxsize=64)
    def load_model(number):
        bank = read_assets.H3D((banks / f"Models/{number:04}.bch").read_bytes())
        (at,) = bank.entries(0)
        model = bank.model(at)
        unit, layers = rig.surfaces(model)
        return model, unit, sum(map(len, layers.values()))

    @lru_cache(maxsize=64)
    def load_clip(number):
        return rig.motion((banks / f"Motions/{number:04}.motion").read_bytes())

    @lru_cache(maxsize=256)
    def width_of(number):
        return len(Bank((banks / f"Emitters/{number:04}.bcres").read_bytes()).nodes)

    output, report = {}, []
    for row in moves.values():
        for part, modes in row.get("surface_modes", {}).items():
            text = row[part] if part in row else row["variants"][part]
            digest = hashlib.sha256(text.encode("ascii")).hexdigest()
            if digest != modes[:64]:
                raise ValueError("Move page changed since export")
            page = zlib.decompress(base64.b64decode(text, validate=True))
            packet = bake(page, timelines, load_model, load_clip, width_of, row["name"], report)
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
    print(len({r[0] for r in rows}), "pages,", len(rows), "emitters,", sum(r[3] for r in rows), "cues,", hashlib.sha256(data).hexdigest())
