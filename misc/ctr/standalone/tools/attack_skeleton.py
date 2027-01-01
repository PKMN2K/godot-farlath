#!/usr/bin/env python3
"""Compile GF1 attack joints for the version 3 Omega Ruby presentation pages."""

import argparse
import base64
import csv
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

import numpy as np

HEADER = struct.Struct("<4H4B")
COLUMNS = ("Sequence", "Cue", "Model", "Material", "Motions", "Delays", "Repeat", "Ticks", "Poses", "Bones", "Blends")


def curve(times, values, tangents=None):
    """Evaluate at half frames. GF1 slopes are per second, key times are at 30 Hz."""
    if times[0] or any(a >= b for a, b in zip(times, times[1:])):
        raise ValueError("Unordered GF1 keys")
    t = np.asarray(times, dtype=float)
    x = np.arange(2 * times[-1] + 1) * 0.5
    if tangents is None:
        return np.interp(x, t, values)
    i = np.searchsorted(t, x, side="right").clip(1, len(t) - 1) - 1
    span = t[i + 1] - t[i]
    u = (x - t[i]) / span
    v = np.asarray(values, dtype=float)
    d = np.asarray(tangents, dtype=float) / 30
    change = (v[i + 1] - v[i]) * u * u * (3 - 2 * u)
    return v[i] + change + span * u * (1 - u) * ((1 - u) * d[i] - u * d[i + 1])


def channels(data, joints):
    count, end = struct.unpack_from("<HH", data)
    if not 2 <= count <= 2 + 9 * joints or not 0 < end <= 255:
        raise ValueError("Invalid attack motion length")
    at = 4 + 3 * ((count + 7) // 8)
    mask = int.from_bytes(data[4:at], "little")
    if mask & 63:
        raise ValueError("Unexpected motion prefix")
    codes = [(mask >> (3 * i)) & 7 for i in range(2, count)]
    keys = []
    for code in codes:
        if code in (6, 7):
            n = data[at]
            keys.append((0, *struct.unpack_from(f"<{n}B", data, at + 1), end))
            at += n + 1
    at = (at + 3) & ~3
    tables = iter(keys)
    axes = []
    for code in codes:
        if code == 1:
            if len(axes) % 3:
                raise ValueError("Misaligned motion channel")
            axes.extend([None] * 3)
        elif code < 5:
            axes.append((0, None, math.pi / 2, math.pi, -math.pi / 2)[code])
        elif code == 5:
            axes.append(struct.unpack_from("<f", data, at)[0])
            at += 4
        else:
            times = next(tables)
            values = np.frombuffer(data, "<f4", len(times) * (code - 5), at)
            at += values.nbytes
            axes.append(curve(times, values[::2], values[1::2]) if code == 7 else curve(times, values))
    if at != len(data) or len(axes) > joints * 9:
        raise ValueError("Unexpected motion payload")
    return end * 2 + 1, axes + [None] * (9 * joints - len(axes))


def rotation(angles):
    x, y, z = angles
    sx, sy, sz = np.sin([x, y, z])
    cx, cy, cz = np.cos([x, y, z])
    rows = [
        [cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz],
        [cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz],
        [-sy, sx * cy, cx * cy],
    ]
    return np.array(rows).transpose(2, 0, 1)


def rest_rotation(q):
    x, y, z, w = q
    cross = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    norm = np.dot(q, q)
    if not 0.999 < norm < 1.001:
        raise ValueError("Invalid GF1 joint orientation")
    return np.eye(3) + (2 / norm) * (w * cross + cross @ cross)


def motion(data):
    count, start, keys, end = struct.unpack_from("<4I", data)
    if count != 2 or start != 16 or not start < keys < end == len(data):
        raise ValueError("Expected a single GF1 attack clip")
    n = data[start]
    if not 1 <= n <= 64:
        raise ValueError("Unexpected motion skeleton")
    parents = [-1] + [data[start + 2 + 3 * i] for i in range(n - 1)]
    names = ["Origin"]
    at = start + 2 + 3 * (n - 1)
    for _ in range(n - 1):
        stop = data.index(0, at, keys)
        names.append(data[at:stop].decode("ascii"))
        at = stop + 1
    # The attack bank terminates the name list even if the final name
    # already ended on a word boundary. Four bytes follow the rest poses.
    base = (at + 4) & ~3
    if base + 28 * n + 4 != keys or len(set(names)) != n or any(data[at:base]):
        raise ValueError("Invalid attack skeleton layout")
    ticks, axes = channels(data[keys:], n)
    world = {}
    for i, (parent, name) in enumerate(zip(parents, names)):
        if parent >= i or not name:
            raise ValueError("Invalid attack joint hierarchy")
        rest = struct.unpack_from("<7f", data, base + 28 * i)
        line = axes[9 * i : 9 * i + 9]
        matrix = np.tile(np.eye(4), (ticks, 1, 1))
        if line[3] is None:
            matrix[:, :3, :3] = rest_rotation(rest[3:])
        else:
            matrix[:, :3, :3] = rotation([np.broadcast_to(v, ticks) for v in line[3:6]])
        for axis in range(3):
            if line[6 + axis] is not None:
                matrix[:, :3, axis] *= np.asarray(line[6 + axis]).reshape(-1, 1)
            matrix[:, axis, 3] = rest[axis] if line[axis] is None else line[axis]
        world[name] = world[names[parent]] @ matrix if parent >= 0 else matrix
    return world


def bindings(timeline):
    active = {}
    models = defaultdict(list)
    for start, end, group, lane, op, args in timeline:
        if op == 63:
            track = []
            models[start, end, args[0]].append(track)
            active[group, lane] = start, end, track
        elif op == 80:
            first, last, track = active[group, lane]
            number, slot, loop = args
            if slot or loop not in (0, 1) or not first <= start < last or (track and start <= track[-1][0] + first):
                raise ValueError("Unsupported skeletal cue")
            track.append((start - first, number, loop))
    return models


def timeline_matrices(names, track, ticks, load):
    result = np.empty((ticks, len(names), 4, 4))
    for i, (delay, number, loop) in enumerate(track):
        clip = load(number)
        stop = min(ticks, track[i + 1][0] * 2) if i + 1 < len(track) else ticks
        start = 2 * delay if i else 0
        keys = np.stack([clip[name] for name in names], axis=1)
        time = np.maximum(0, np.arange(start, stop) - 2 * delay)
        result[start:stop] = keys[time % (len(keys) - 1) if loop else time.clip(max=len(keys) - 1)]
    return result


def surfaces(model):
    # Match the existing page's ordered triangle corners. Each surface can
    # contain several palettes. Identical UVs retain material order.
    parts = defaultdict(list)
    points = []
    for mesh in model.meshes:
        for triangles, palette, kind in mesh.parts:
            corners = triangles.ravel()
            parts[mesh.material].append((mesh.attributes, corners, palette, kind))
            points.append(mesh.attributes[0][corners, :3])
    source = np.vstack(points)
    center = (source.max(axis=0) + source.min(axis=0)) / 2
    radius = np.ptp(source, axis=0).max() / 2
    if not np.isfinite(source).all() or radius <= 0:
        raise ValueError("Invalid model dimensions")
    unit = np.eye(4)
    unit[:3, :3] *= radius
    unit[:3, 3] = center
    groups = defaultdict(list)
    for i in sorted(parts):
        uv = np.vstack([attr[4][corners, :2] for attr, corners, _, _ in parts[i]])
        uv = np.where((uv < -0.001) | (uv > 1.001), uv % 1, uv.clip(0, 1))
        groups[np.rint(uv * 255).astype("u1").tobytes()].append((i, parts[i]))
    return unit, groups


def inverse_bind(bones):
    world = []
    for bone in bones:
        local = np.eye(4)
        local[:3, :3] = rotation(np.array(bone.rotation)[:, None])[0] * bone.scale
        local[:3, 3] = bone.translation
        world.append(world[bone.parent] @ local if bone.parent >= 0 else local)
    return np.linalg.inv(world)


def influences(parts):
    joints = sorted({j for _, _, palette, _ in parts for j in palette})
    ids = {j: i for i, j in enumerate(joints)}
    indices = bytearray()
    blends = {}
    for attrs, corners, palette, kind in parts:
        if kind == 2 and len(palette) == 1:
            indices.extend(bytes([ids[palette[0]]]) * len(corners))
        elif kind == 1 and len(parts) == 1:
            # Both weighted attack models store exact hundredths.
            for v in corners:
                weights = np.rint(attrs[8][v] * 100)
                if len(weights) > 4 or sum(weights) != 100 or not np.allclose(attrs[8][v], weights / 100):
                    raise ValueError("Unsupported attack weights")
                entry = bytearray(8)
                for j, (local, weight) in enumerate(zip(attrs[7][v], weights)):
                    if weight:
                        entry[j] = ids[palette[int(local)]]
                        entry[4 + j] = int(weight)
                indices.append(blends.setdefault(bytes(entry), len(blends)))
        else:
            raise ValueError("Unsupported attack joint palette")
    return joints, indices, blends


def encode(cue, ticks, unit, model, parts, track, load):
    joints, indices, blends = influences(parts)
    if not 1 <= len(joints) <= 32 or len(blends) > 64:
        raise ValueError("Attack pose exceeds the renderer palette")
    names = [model.bones[j].name for j in joints]
    poses = timeline_matrices(names, track, ticks, load)
    if blends:
        poses = poses @ inverse_bind(model.bones)[joints]
    # Rigid vertices in BCH already use the owning bone's local basis.
    # Conjugate by the V3 page normalization once for the entire clip.
    matrices = (np.linalg.inv(unit) @ poses @ unit)[:, :, :3, :]
    if not np.isfinite(matrices).all():
        raise ValueError("Invalid joint transform")
    precision = 14
    while precision >= 5 and np.max(np.abs(matrices)) * (1 << precision) > 32767:
        precision -= 1
    if precision < 5:
        raise ValueError("Attack transform out of range")
    packed = np.rint(matrices * (1 << precision)).astype("<i2")
    unique = {}
    clock = []
    for pose in packed:
        clock.append(unique.setdefault(pose.tobytes(), len(unique)))
    header = HEADER.pack(cue, len(indices), ticks, len(unique), len(joints), len(blends), precision, 0)
    if not blends and len(joints) == 1:
        indices.clear()
    indices.extend(bytes(-len(indices) % 4))
    return header + indices + b"".join(blends) + struct.pack(f"<{ticks}H", *clock) + b"".join(unique)


def bake(page, timelines, load_model, load_clip, report):
    _, _, count, vertices, indices, audio, _, _ = struct.unpack_from("<8I", page)
    points = 131104 + 20 * count
    faces = points + 8 * vertices
    footer = faces + ((2 * indices + 3) & ~3) + ((audio + 3) & ~3)
    sequence = struct.unpack_from("<I", page, footer)[0]
    links = bindings(timelines[str(sequence)][1])
    seen = Counter()
    records = []
    directory = [0] * (count + 1)
    offset = len(directory) * 4
    for i in range(count):
        start, end, _, _, first, length, _, _, number = struct.unpack_from("<8HI", page, 131104 + 20 * i)
        slots = links.get((start, end, number))
        if not length or not slots or not any(slots):
            continue
        model, unit, groups = load_model(number)
        corners = np.frombuffer(page, "<u2", length, faces + first * 2)
        data = np.frombuffer(page, "i1", vertices * 8, points).reshape(-1, 8)[corners]
        signature = data[:, 3:5].tobytes()
        candidates = groups.get(signature)
        if not candidates:
            raise ValueError("Missing surface for skeletal attack")
        key = (start, end, number, signature)
        slot, layer = divmod(seen[key], len(candidates))
        seen[key] += 1
        material, parts = candidates[layer]
        track = slots[slot]
        if not track:
            continue
        raw = np.vstack([attrs[0][tri, :3] for attrs, tri, _, _ in parts])
        if np.max(np.abs(116 * (raw - unit[:3, 3]) / unit[0, 0] - data[:, :3])) > 0.501:
            raise ValueError("Stale skeletal vertex mapping")
        block = encode(i, 2 * (end - start), unit, model, parts, track, load_clip)
        directory[i + 1] = offset
        offset += len(block)
        records.append(block)
        _, _, ticks, unique, joints, blends, _, _ = HEADER.unpack_from(block)
        cues = [" ".join(str(v) for v in column) for column in zip(*track)]
        report.append((sequence, i, number, material, cues[1], cues[0], cues[2], ticks, unique, joints, blends))
    if not records:
        return b""
    directory[0] = offset
    return struct.pack(f"<{len(directory)}I", *directory) + b"".join(records)


def convert(root, reader):
    package = types.ModuleType("oras_bch")
    package.__path__ = [str(reader)]
    sys.modules["oras_bch"] = package
    from oras_bch import read_assets

    source = root / "Source/OmegaRuby"
    timelines = json.loads((source / "Attack-cues.json").read_text("utf-8"))
    moves = json.loads((root / "MTE/moves.json").read_text("utf-8"))

    @lru_cache(maxsize=64)
    def load_model(number):
        bank = read_assets.H3D((source / f"Banks/Models/{number:04}.bch").read_bytes())
        (at,) = bank.entries(0)
        model = bank.model(at)
        return model, *surfaces(model)

    @lru_cache(maxsize=64)
    def load_clip(number):
        return motion((source / f"Banks/Motions/{number:04}.motion").read_bytes())

    output, report = {}, []
    for row in moves.values():
        for part, modes in row.get("surface_modes", {}).items():
            text = row[part] if part in row else row["variants"][part]
            digest = hashlib.sha256(text.encode("ascii")).hexdigest()
            if digest != modes[:64]:
                raise ValueError("Move page changed since export")
            page = zlib.decompress(base64.b64decode(text, validate=True))
            packet = bake(page, timelines, load_model, load_clip, report)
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
    print(len({row[0] for row in rows}), "pages,", len(rows), "skeletal cues,", hashlib.sha256(data).hexdigest())
