#!/usr/bin/env python3
"""Bake Rev 2 emitter data from a private, extracted MTE-OR attack pack.

Only the compiler uses the resulting table. Each page receives its own
compact list of births and local paths. No asset is embedded in this script.
"""

import argparse
import base64
import collections
import hashlib
import itertools
import json
import math
import random
import re
import struct
import zlib
from pathlib import Path
from typing import Dict

ZERO = (0.0, 0.0, 0.0)
ONE = (1.0, 1.0, 1.0)
RUN = struct.Struct("<HH24BhH")
SPAWN = struct.Struct("<hBB10h")
# ORF4 stores one motion record per cue, then a launch per live birth.
# Velocities, forces and origins are all in attack-local units.
MOTION = struct.Struct("<4f")
LAUNCH = struct.Struct("<hBBhH6f")
MOTION_LIMIT = 4096.0
# Sparse ORF9 cue records, followed by corrected starts for descendants
# of orbiting emitters. Older tables stay byte-identical.
PATH_CUE = struct.Struct("<HBB4f")
CHILD_START = struct.Struct("<I3f")
# One record per cue. The channel groups have 1, 2 and 3 components,
# each with its own pair of transition times and five terms per component.
CURVES = struct.Struct("<I36f")
ALPHA, SIZE, COLOR = 1, 2, 4
CURVE_SLOTS = {4: (ALPHA, 1), 8: (SIZE, 2), 3: (COLOR, 3)}


def word(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def scalar(data, offset):
    return struct.unpack_from("<f", data, offset)[0]


def vector(data, offset):
    return struct.unpack_from("<3f", data, offset)


def pointer(data, offset):
    out = offset + struct.unpack_from("<i", data, offset)[0]
    if not 0 <= out < len(data):
        raise ValueError("Missing emitter reference")
    return out


def name(data, offset):
    at = pointer(data, offset)
    return data[at : data.index(b"\0", at)].decode("ascii")


def find(data, tag):
    return [m.start() for m in re.finditer(tag, data[: word(data, 24) + 20]) if m.start() % 4 == 0]


def commands(data, node, update=False):
    at = node + (56 if update else 48)
    for i in range(word(data, at)):
        q = pointer(data, pointer(data, at + 4) + 4 * i)
        yield word(data, q), word(data, q + 8), q


def add(a, b, weight=1.0):
    return tuple(x + weight * y for x, y in zip(a, b))


def mul(a, b):
    return tuple(x * y for x, y in zip(a, b))


def unit(v):
    length = math.hypot(*v)
    return tuple(x / length for x in v) if length > 1e-6 else ZERO


def rotate(v, angles):
    x, y, z = v
    for axis, angle in enumerate(angles):
        if not angle:
            continue
        c, s = math.cos(angle), math.sin(angle)
        if axis == 0:
            y, z = c * y - s * z, s * y + c * z
        elif axis == 1:
            z, x = c * z - s * x, s * z + c * x
        else:
            x, y = c * x - s * y, s * x + c * y
    return x, y, z


def cone(axis, angle, rng):
    axis = unit(axis)
    if not angle:
        return axis
    x, y, z = axis
    tangent = unit((z, 0, -x)) if abs(y) < 0.999 else (1, 0, 0)
    a, b, c = tangent
    normal = (y * c - z * b, z * a - x * c, x * b - y * a)
    theta = math.tau * rng.random()
    h = rng.uniform(math.cos(angle), 1)
    circle = add(add(ZERO, tangent, math.cos(theta)), normal, math.sin(theta))
    return add(add(ZERO, axis, h), circle, math.sqrt(1 - h * h))


def volume(data, at, index, total, rng):
    """Sample the emitter in local coordinates, before Euler rotation."""
    shape = word(data, at) >> 24
    if shape == 16:  # point
        return ZERO
    inner = max(0, min(1, scalar(data, at + 8)))
    if shape in (8, 128):  # rectangle or box
        sizes = vector(data, at + 12) if shape == 128 else (scalar(data, at + 12), 0, scalar(data, at + 16))
        pos = [rng.uniform(-1, 1) for _ in range(3)]
        if inner:
            j = rng.choice([0, 2] if shape == 8 else [0, 1, 2])
            pos[j] = math.copysign(inner + abs(pos[j]) * (1 - inner), pos[j])
        return mul(pos, sizes)
    if shape not in (4, 32, 64):
        raise ValueError("Unknown source volume")
    length, angle = struct.unpack_from("<ff", data, at + 12)
    flag = at + (32 if shape == 32 else 36)
    angle += length * ((index + 0.5) / total if data[flag] else rng.random())
    x, z = math.cos(angle), math.sin(angle)
    if shape == 4:  # ellipsoid
        y = rng.uniform(-1, 1)
        r = math.sqrt(1 - y * y)
        radius = rng.uniform(inner**3, 1) ** (1 / 3)
        return mul((x * r * radius, y * radius, z * r * radius), vector(data, at + 24))
    radius = math.sqrt(rng.uniform(inner * inner, 1))
    if shape == 32:  # elliptical disc
        return (x * radius * scalar(data, at + 24), 0, z * radius * scalar(data, at + 28))
    return mul((x * radius, rng.uniform(-1, 1), z * radius), vector(data, at + 24))


def fixed(x, scale, lo=-32768, hi=32767):
    return min(hi, max(lo, round(x * scale)))


def read_curve(data, q, slot):
    # CNOD uses signed Q16 for scalar transparency and floats for vectors.
    # Keep both slopes and the final intercept, even for coincident breaks.
    a, b = [word(data, q + i) / 65536 for i in (16, 20)]
    if not 0 <= a <= b <= 1:
        raise ValueError("Invalid particle transition times")
    if slot == 4:
        values = [v / 65536 for v in struct.unpack_from("<5i", data, q + 24)]
    else:
        values = [scalar(data, q + i + ch * 4) for ch in range(CURVE_SLOTS[slot][1]) for i in (24, 36, 48, 60, 72)]
    if not all(-1024 <= v <= 1024 for v in values):
        raise ValueError("Invalid particle curve coefficient")
    return [a, b, *values]


# The clock byte is independent of the row count. Positive values below
# 128 are a period in source frames. Older ORF6 tables used zero.
SIZE_LIFE = 0
SIZE_AGE = 0x80


# ORF7 reuses clocks 0..128. RGB can also select a fixed palette row
# per launch, or repeat with an independently chosen initial phase.
PALETTE = 255


def sample_table(data, q, slot, uv=False):
    lanes = 2 if uv and slot in (5, 6) else 1 if slot in (4, 5, 7) else 3
    header = q + (28 if slot == 5 and not uv else 16 + lanes * 4)
    if q < 0 or header + 36 > len(data) or word(data, q + 12) != header - q - 12 or word(data, header):
        raise ValueError("Invalid particle sample descriptor")
    count, x, y, z, stride, values, offset = struct.unpack_from("<7I", data, header + 8)
    # Six Ice Beam color commands have no rows. Keep their static tint.
    if slot == 3 and data[header : header + 36] == bytes(36):
        return b"", 0, SIZE_AGE
    first = header + 32 + offset
    end = first + values * 4
    limit = 64 if slot in (1, 8) else 128
    minimum = 1 if slot == 2 or uv else 2
    if (
        not minimum <= count <= limit
        or (x, y, z, stride) != (lanes, lanes, lanes, 12)
        or values != lanes * count
        or offset != 8
        or end > len(data)
        or word(data, header + 36) != (1, 0x101, 0x10101)[lanes - 1]
    ):
        raise ValueError("Invalid particle sample table")
    clock = SIZE_AGE
    if word(data, header + 4):
        at = pointer(data, header + 4)
        if slot == 1 or at != end or at + 8 > len(data):
            raise ValueError("Invalid particle timing reference")
        tag, last = struct.unpack_from("<If", data, at)
        if last != count - 1:
            raise ValueError("Invalid particle timing endpoint")
        if tag == 0x80000000:
            clock = SIZE_LIFE
        elif tag == 0x20000000 and (uv or slot in (2, 3, 5)):
            clock = PALETTE
        elif tag == 0x40000000 and at + 16 <= len(data):
            period, stagger = struct.unpack_from("<II", data, at + 8)
            if (
                not 0 < period < SIZE_AGE
                or stagger not in (0, 1)
                or (stagger and ((not uv and slot not in (3, 5)) or period == 127))
            ):
                raise ValueError("Unsupported particle repeat interval or offset")
            clock = period + SIZE_AGE * stagger
        else:
            raise ValueError("Unsupported particle timing descriptor")
    return data[first:end], count, clock


# A slot 2 update adds an angle each tick. Store the accumulated turn at
# the end of each tick for changing rates. This keeps seeks, skipped
# refreshes and drawing a second recipient independent of frame history.
FIXED_RATE, CHOOSE_RATE, FRAME_RATE, CYCLE_RATE, LIFE_RATE = range(5)


def rotation_samples(rates, clock, life):
    if not 1 <= life <= 255 or not 1 <= len(rates) <= 128 or not all(-8 <= v <= 8 for v in rates):
        raise ValueError("Invalid rotation samples")
    if clock == PALETTE:
        return (CHOOSE_RATE if len(rates) > 1 else FIXED_RATE), rates
    if not 0 <= clock <= SIZE_AGE:
        raise ValueError("Unknown rotation clock")
    mode = FRAME_RATE if clock == SIZE_AGE else LIFE_RATE if clock == SIZE_LIFE else CYCLE_RATE
    last = len(rates) - 1
    angles = []
    angle = 0.0
    for age in range(life):
        if clock == SIZE_AGE:
            row = min(age, last)
        elif clock == SIZE_LIFE:
            row = age * last / life
        else:
            row = (age % clock) * last / clock
        i = int(row)
        angle += rates[i] + (rates[min(i + 1, last)] - rates[i]) * (row - i)
        angles.append(angle)
    return mode, angles


def read_rotation(data, q, life, axis=2):
    # A descriptor with zero rows uses the constant XYZ vector. Some
    # banks retain a timing descriptor even though no curve is present.
    header = q + 28
    if q < 0 or header + 36 > len(data) or word(data, q + 12) != 16 or word(data, header):
        raise ValueError("Invalid rotation descriptor")
    if not word(data, header + 8):
        if any(data[header + 8 : header + 36]):
            raise ValueError("Incomplete rotation table")
        if word(data, header + 4):
            at = pointer(data, header + 4)
            if at != header + 36 or at + 8 > len(data):
                raise ValueError("Invalid constant rotation clock")
            tag, last = struct.unpack_from("<If", data, at)
            if (tag, last) not in ((0x80000000, 0), (0x20000000, 1), (0x40000000, 1)):
                raise ValueError("Unknown constant rotation clock")
            if tag == 0x40000000 and (at + 16 > len(data) or not word(data, at + 8) or word(data, at + 12)):
                raise ValueError("Invalid constant rotation interval")
        return rotation_samples([scalar(data, q + 16 + 4 * axis)], PALETTE, life)
    rows, count, clock = sample_table(data, q, 2)
    return rotation_samples([scalar(rows, 12 * i + 4 * axis) for i in range(count)], clock, life)


def encode_rotation(index, angle, spread, turn):
    mode, values = turn
    if not -8 <= angle <= 8 or not 0 <= spread <= 1:
        raise ValueError("Invalid initial particle roll")
    if not any(values):
        mode, values = FIXED_RATE, [0.0]
    return struct.pack("<HBBff", index, len(values), mode, angle, spread) + struct.pack("<%df" % len(values), *values)


def read_size_samples(data, q, slot):
    if slot not in (1, 8):
        raise ValueError("Invalid sampled size slot")
    rows, count, clock = sample_table(data, q, slot)
    scale = 0.01 if slot == 1 else 1.0
    pairs = [tuple(v * scale for v in vector(rows, i * 12)[:2]) for i in range(count)]
    if not all(0 <= v <= 64 for pair in pairs for v in pair):
        raise ValueError("Invalid sampled size")
    return pairs, clock


def read_paint_samples(data, q, slot):
    if slot not in (3, 4):
        raise ValueError("Invalid sampled color or opacity slot")
    rows, count, clock = sample_table(data, q, slot)
    if not rows:
        return None
    if not all(0 <= value <= 2 for (value,) in struct.iter_unpack("<f", rows)):
        raise ValueError("Invalid sampled color or opacity")
    return count, clock, rows


def encode_paint(index, tracks, paint):
    packet = bytearray()
    for slot in (4, 3):
        if slot not in paint:
            continue
        if slot in tracks:
            raise ValueError("Conflicting particle channels")
        count, clock, rows = paint[slot]
        # Sort by cue, then opacity before RGB. Keep the original floats.
        packet.extend(struct.pack("<HBB", 2 * index + int(slot == 3), count, clock))
        packet.extend(rows)
    return packet


def sampled(curve, channel):
    # Retain the exact ORF2 fallback for existing tools and projects.
    a, b = curve[:2]
    start, mid, rise, fall, intercept = curve[2 + 5 * channel : 7 + 5 * channel]
    return [start + rise * t if t < a else mid if t < b else intercept + fall * t for t in (i / 7 for i in range(8))]


def encode_curves(tracks):
    mask = sum(CURVE_SLOTS[slot][0] for slot in tracks)
    values = []
    for slot, (_, channels) in CURVE_SLOTS.items():
        values.extend(tracks.get(slot, [0.0] * (2 + 5 * channels)))
    return CURVES.pack(mask, *values)


def properties(data, n):
    table = pointer(data, n + 44)
    for i in range(word(data, table + 4)):
        q = pointer(data, table + 12 + i * 4)
        if word(data, q) == 0x40000000:
            yield word(data, q + 4), q + 20


def orbit_point(origin, velocity, force, drag, axis, rate, age):
    """Step an orbit only at child births. Rotation precedes translation."""
    c, s = math.cos(rate), math.sin(rate)
    x, y, z = axis
    point = origin
    for _ in range(age):
        a, b, d = point
        cross = (y * d - z * b, z * a - x * d, x * b - y * a)
        along = (1 - c) * (x * a + y * b + z * d)
        point = add(add(add(velocity, point, c), cross, s), axis, along)
        velocity = add(force, velocity, drag)
    return point


def encode_path(index, facing, axis, rate, angles):
    if facing not in (0, 1, 2) or not -8 <= rate <= 8 or not (facing or rate):
        raise ValueError("Invalid particle path mode")
    direction = unit(rotate(axis, angles)) if rate else ZERO
    if rate and not 0.9999 <= math.hypot(*direction) <= 1.0001:
        raise ValueError("Invalid particle orbit axis")
    return PATH_CUE.pack(index, facing, 0, *direction, rate)


def read_sheet(data, q):
    # Slot 5 stores cell numbers, not floating point UV offsets. The last
    # sample can repeat its predecessor, or the table can run in reverse.
    if q < 0 or q + 64 > len(data) or word(data, q + 12) != 16 or word(data, q + 24):
        raise ValueError("Invalid texture sheet descriptor")
    columns, rows = struct.unpack_from("<II", data, q + 16)
    cells = columns * rows
    if cells not in (1, 2, 4, 8):
        raise ValueError("Invalid texture sheet size")
    if not word(data, q + 36):
        # An empty lifetime descriptor with endpoint zero holds cell 0.
        if word(data, q + 28) or any(data[q + 36 : q + 64]) or pointer(data, q + 32) != q + 64:
            raise ValueError("Incomplete texture sheet table")
        if cells == 1:
            return None
        if q + 72 > len(data) or struct.unpack_from("<II", data, q + 64) != (0x80000000, 0):
            raise ValueError("Invalid constant texture clock")
        return cells, SIZE_AGE, bytes(1)
    table, count, clock = sample_table(data, q, 5)
    values = struct.unpack("<%df" % count, table)
    if not all(v.is_integer() and 0 <= v <= 255 for v in values):
        raise ValueError("Invalid texture sheet cell")
    # Some strips repeat their UVs across two passes through the sheet.
    return cells, clock, bytes(int(v) % cells for v in values)


# Slots 5 and 6 contain interleaved UV pairs. Slot 7 contains absolute
# texture angles, in radians. Keep these separate from particle roll.
UV_HEADER = struct.Struct("<H6B5f")


def read_uv(data, q, slot):
    width = 1 if slot == 7 else 2
    header = q + 16 + 4 * width
    if slot not in (5, 6, 7) or q < 0 or header + 36 > len(data) or word(data, q + 12) != header - q - 12:
        raise ValueError("Invalid UV descriptor")
    if not word(data, header + 8):
        # Empty channels leave the initial property alone. Some empty
        # rotation channels still contain a two-choice timing footer.
        if data[header : header + 36] == bytes(36):
            return None
        if (
            slot == 7
            and data[header : header + 36] == struct.pack("<II", 0, 32) + bytes(28)
            and data[header + 36 : header + 44] == struct.pack("<If", 0x20000000, 1.0)
        ):
            return None
        raise ValueError("Invalid empty UV track")
    raw, count, clock = sample_table(data, q, slot, uv=True)
    if not all(abs(value) <= 16 for (value,) in struct.iter_unpack("<f", raw)):
        raise ValueError("Invalid UV sample")
    return count, clock, raw


def encode_uv(index, initial, tracks, number, counters):
    if not tracks:
        return b""
    base = [value for slot in (5, 6, 7) for value in initial[slot]]
    if not all(abs(value) <= 16 for value in base):
        raise ValueError("Invalid initial UV transform")
    header, rows = [], bytearray()
    for slot, label in ((5, "offset"), (6, "scale"), (7, "angle")):
        count, clock, raw = tracks.get(slot, (0, 0, b""))
        header.extend((count, clock))
        if count:
            counters["uv_" + label] += 1
            counters["uv_" + label + "_births"] += number
            rows.extend(raw)
    counters["uv_cues"] += 1
    counters["uv_launches"] += number
    return UV_HEADER.pack(index, *header, *base) + rows


class Node:
    def __init__(self, data, n):
        self.life = word(data, pointer(data, n + 44))
        # An emitter cannot outlive the active page. Three long-lived
        # child nodes in the source exceed the packed life field.
        self.life = min(self.life, 255)
        if not 0 < self.life < 256:
            raise ValueError("Unsupported node life")
        self.dimensions = self.dimension_curve = self.size_samples = None
        self.absolute_samples = False
        self.size_var = self.roll = self.spin = 0
        self.axis = ZERO
        self.facing = 0
        self.initial_roll = self.roll_spread = 0.0
        self.tilt = self.tilt_spread = (0.0, 0.0)
        self.pitch = self.yaw = (FIXED_RATE, [0.0])
        self.turn = self.sheet = None
        self.uv_initial = {5: (0.0, 0.0), 6: (1.0, 1.0), 7: (0.0,)}
        self.uv_tracks = {}
        self.drag = 1
        self.force = ZERO
        self.velocities = []
        self.children = []
        self.tracks = {}
        self.paint = {}
        self.sizes = [1.0] * 16
        self.alpha = [1.0] * 8
        for slot, pos in properties(data, n):
            if slot in (5, 6, 7):
                self.uv_initial[slot] = struct.unpack_from("<f" if slot == 7 else "<2f", data, pos)
            if slot == 1:
                self.dimensions = vector(data, pos)[:2]
            if slot == 2:
                self.tilt = vector(data, pos)[:2]
                self.initial_roll = scalar(data, pos + 8)
            if slot == 4:
                self.alpha = [scalar(data, pos)] * 8
        for tag, slot, q in commands(data, n):
            if (slot, tag) in ((5, 0x400000), (6, 0x400000), (7, 0x800000)):
                self.uv_initial[slot] = struct.unpack_from("<f" if slot == 7 else "<2f", data, q + 12)
            elif slot == 12:
                self.velocities.append((tag, q + 12))
            elif tag == 0x200000 and slot == 1:
                self.dimensions = vector(data, q + 12)[:2]
                self.size_var = scalar(data, q + 24)
            elif tag == 0x100000 and slot == 2:
                self.tilt = vector(data, q + 12)[:2]
                self.tilt_spread = vector(data, q + 24)[:2]
                self.roll = self.initial_roll = scalar(data, q + 20)
                self.roll_spread = scalar(data, q + 32)
        for tag, slot, q in commands(data, n, True):
            if tag == 0x4000000 and slot == 0xFFFFFFFF:
                self.children.append(q)
            elif slot == 12 and tag == 0x80000000:
                self.drag = min(1, max(0, scalar(data, q + 16)))
            elif slot == 12 and tag == 0x20000000:
                self.force = add(self.force, vector(data, q + 20), scalar(data, q + 16))
            elif slot in (1, 8) and tag == 0x800001:
                if self.size_samples is not None:
                    raise ValueError("Duplicate size table")
                self.size_samples = read_size_samples(data, q, slot)
                self.absolute_samples = slot == 1
            elif slot == 1 and tag == 0x100000:
                # Slot 1 can animate the absolute dimensions instead of
                # supplying a constant base for slot 8's multipliers.
                curve = read_curve(data, q, 8)
                self.dimension_curve = curve[:2] + [v * 0.01 for v in curve[2:]]
            elif (slot, tag) in ((3, 0x800001), (4, 0x400001)):
                table = read_paint_samples(data, q, slot)
                if table is not None:
                    if slot in self.paint:
                        raise ValueError("Duplicate sampled particle channel")
                    self.paint[slot] = table
            elif slot == 4 and tag == 0x200000:
                self.tracks[4] = read_curve(data, q, 4)
                self.alpha = sampled(self.tracks[4], 0)
            elif slot in (8, 3) and tag == 0x100000:
                self.tracks[slot] = read_curve(data, q, slot)
                if slot == 8:
                    self.sizes = sampled(self.tracks[8], 0) + sampled(self.tracks[8], 1)
            elif (slot, tag) in ((5, 0x1000000), (6, 0x1000000), (7, 0x400001)):
                uv = read_uv(data, q, slot)
                if uv and (uv[0] > 1 or uv[2] != struct.pack("<f" if slot == 7 else "<2f", *self.uv_initial[slot])):
                    if slot in self.uv_tracks:
                        raise ValueError("Duplicate texture transform")
                    self.uv_tracks[slot] = uv
            elif slot == 5 and tag == 0x40000:
                if self.sheet is not None:
                    raise ValueError("Duplicate texture sheet track")
                self.sheet = read_sheet(data, q)
            elif slot == 2 and tag == 0x800002:
                if self.turn is not None:
                    raise ValueError("Duplicate particle rotation")
                self.turn = read_rotation(data, q, self.life)
                self.pitch = read_rotation(data, q, self.life, 0)
                self.yaw = read_rotation(data, q, self.life, 1)
            elif slot == 0 and tag == 0x10000000:
                if word(data, q + 12) != 20 or word(data, q + 32) or self.axis != ZERO:
                    raise ValueError("Invalid orbit descriptor")
                self.axis = vector(data, q + 20)
                # Retain the old slot 0 approximation only in legacy runs.
                self.spin = scalar(data, q + 16)
            elif slot == 2 and tag == 0x80000:
                mode = word(data, q + 16)
                if word(data, q + 12) != 8 or mode > 1 or word(data, q + 20) or self.facing:
                    raise ValueError("Invalid facing descriptor")
                self.facing = mode + 1  # 1 = velocity, 2 = position delta.
        self.path = [(0, 0)]
        # Coefficients for velocity and acceleration after drag.
        for _ in range(self.life):
            v, a = self.path[-1]
            self.path.append((1 + self.drag * v, v + a))

    def run(self, first, count, field):
        alpha = [fixed(x, 255, 0, 255) for x in self.alpha]
        sizes = [fixed(x, 32, 0, 255) for x in self.sizes]
        return RUN.pack(first, count, *alpha, *sizes, fixed(self.spin, 1000), 2 if field else 1)

    def velocity(self, data, pos, rng):
        v = ZERO
        for tag, q in self.velocities:
            speed = scalar(data, q)
            if tag == 0x40000000:
                direction = cone(vector(data, q + 4), scalar(data, q + 16), rng)
            elif tag == 0x80000000:
                direction = vector(data, q + 4)
            elif tag == 0x20000000:
                direction = unit((pos[0], 0, pos[2]))
            elif tag == 0x8000000:
                direction = unit(pos)
            elif tag == 0x10000000:
                direction = cone((0, 1, 0), math.pi, rng)
            elif tag == 0x80000:
                v = mul(v, (1 + speed * rng.uniform(-1, 1),) * 3)
                continue
            else:
                raise ValueError("Unknown launch velocity")
            v = add(v, direction, speed)
        return v


def bursts(data, p, duration, rng):
    rate, spread, period, jitter, _, window, start = struct.unpack_from("<ffIfIII", data, p + 192)
    frame, carry = start, 0.0
    while frame < min(duration, start + window):
        carry += rate * (1 + spread * rng.uniform(-1, 1))
        amount = math.floor(carry)
        carry -= amount
        if amount:
            yield frame, amount
        frame += max(1, round(period * (1 + jitter * rng.uniform(-1, 1))))


def child_times(data, q, life):
    at = pointer(data, q + 24)
    tag = word(data, at) >> 24
    if tag == 128:
        return [0]
    if tag == 64:
        return [life]
    if tag == 16:
        start, end, stride = struct.unpack_from("<III", data, at + 4)
    elif tag == 32:
        a, b, stride = struct.unpack_from("<ffI", data, at + 4)
        start, end = round(a * life), round(b * life)
    else:
        raise ValueError("Unknown child schedule")
    return range(start, min(life, end) + 1, max(1, stride))


class Bank:
    def __init__(self, data):
        self.data = data
        self.nodes = {}
        for n in find(data, b"CNOD"):
            self.nodes[name(data, n + 8)] = Node(data, n)
        self.emitters = {name(data, p + 180): p for p in find(data, b"PEMT")}
        if not self.nodes or not self.emitters:
            raise ValueError("Empty emitter bank")

    def simulate(self, duration, seed, starts=None):
        data = self.data
        events = {k: [] for k in self.nodes}
        rng = random.Random(seed)

        def emit(key, tick, amount, shape, angles, pos, depth, corrected=None):
            if tick >= duration:
                return
            if depth > 8 or amount > 256 or len(events[key]) + amount > 16384:
                raise ValueError("Invalid particle tree")
            node = self.nodes[key]
            for slot in range(amount):
                local = volume(data, shape, slot, amount, rng)
                origin = add(pos, rotate(local, angles))
                speed = rotate(node.velocity(data, local, rng), angles)
                size = fixed(1 + node.size_var * rng.uniform(-1, 1), 128, 1, 255)
                roll = fixed(rng.uniform(0, node.roll), 1000)

                def point(t):
                    v, a = node.path[t]
                    return add(add(origin, speed, v), node.force, a)

                half, odd = divmod(node.life, 2)
                middle = point(half)
                if odd:
                    middle = mul(add(middle, point(half + 1)), (0.5,) * 3)
                path = (origin, middle, point(node.life))
                start = origin if corrected is None else add(corrected, rotate(local, angles))
                if starts is not None and start != origin:
                    starts[key, len(events[key])] = start
                events[key].append((tick, node.life, size, path, roll, speed))
                for q in node.children:
                    for age in child_times(data, q, node.life):
                        child = None
                        if starts is not None:
                            if node.spin:
                                child = orbit_point(
                                    start, speed, node.force, node.drag, unit(node.axis), node.spin, age
                                )
                            elif corrected is not None:
                                v, a = node.path[age]
                                child = add(add(start, speed, v), node.force, a)
                        emit(
                            name(data, q + 16),
                            tick + age,
                            word(data, q + 28),
                            pointer(data, q + 20),
                            angles,
                            point(age),
                            depth + 1,
                            child,
                        )

        for key, p in self.emitters.items():
            for frame, amount in bursts(data, p, duration, rng):
                emit(key, frame, amount, p + 220, vector(data, p + 56), vector(data, p + 68), 0)
        return events


def timeline_transforms(commands):
    result = []
    current = None
    for start, end, _, _, cmd, args in commands:
        if cmd == 43:
            current = [args[0], start, end, ONE, False, ZERO]
            result.append(current)
        if not current or not current[1] <= start <= current[2]:
            continue
        if cmd == 45 and start == current[1]:
            # Arena-space placement. Command 47 instead follows a battler.
            current[4] = True
        elif cmd == 53 and start == current[1]:
            angles = struct.unpack("<3f", struct.pack("<3I", *args[:3]))
            current[5] = tuple(math.radians(x) for x in angles)
        elif cmd == 52:
            # The page keys still carry the per-frame scale changes.
            values = struct.unpack("<3f", struct.pack("<3I", *args[:3]))
            if max(map(abs, current[3])) < 0.1 or start == current[1]:
                current[3] = values
    return result


def instance_tracks(commands, command, xyz):
    # Commands 52 and 53 address an instance by both indices. Different
    # instances of the same bank can be interleaved in one sequence.
    active, tracks = {}, []
    for start, end, group, lane, cmd, args in commands:
        if cmd == 43:
            track = (args[0], start, end, [])
            tracks.append(track)
            active[group, lane] = track
        elif cmd == command:
            track = active.get((group, lane))
            if not track or not track[1] <= start <= track[2]:
                continue
            values = struct.unpack("<3f", struct.pack("<3I", *args[:3]))
            if not xyz:
                values = values[:2]
            if end < start or not all(math.isfinite(v) for v in values):
                raise ValueError("Invalid emitter transform")
            track[3].append((start, end, values))
    return tracks


def dimension_tracks(commands, xyz=False):
    return instance_tracks(commands, 52, xyz)


def instance_scale(keys, tick):
    # A zero-duration setter takes effect at its own tick. A subsequent
    # ramp begins at the value reached by the preceding one.
    value = ONE if keys and len(keys[0][2]) == 3 else (1.0, 1.0)
    for i, (a, b, goal) in enumerate(keys):
        if tick < a:
            break
        t = min(tick, keys[i + 1][0]) if i + 1 < len(keys) else tick
        if t >= b:
            value = goal
        else:
            value = tuple(x + (y - x) * (t - a) / (b - a) for x, y in zip(value, goal))
    return value


def encode_dimensions(dimensions, keys, begin, stop, counters, curve=None, series=None):
    # The position converter uses 100 source units per world unit.
    # Supply full dimensions, leaving the life curve and random launch
    # multiplier to the renderer. Signed Q10 retains mirror transitions.
    if curve is not None:
        if series is not None:
            raise ValueError("Conflicting particle size curves")
        dimensions = (100, 100)
    if dimensions is None or keys is None:
        counters["fallback_sizes"] += 1
        return b"\0\0"
    if not all(math.isfinite(x) and x > 0 for x in dimensions) or begin >= stop:
        raise ValueError("Invalid base dimensions")
    keys = sorted(keys, key=lambda k: k[0])
    samples = []
    for tick in range(begin, stop):
        scale = instance_scale(keys, tick)
        pair = tuple(round(x * y * 10.24) for x, y in zip(dimensions, scale))
        if not all(-32768 <= x <= 32767 for x in pair):
            counters["oversize"] += 1
            return b"\0\0"
        samples.append(pair)
    runs = [(len(list(items)), *pair) for pair, items in itertools.groupby(samples)]
    counters["sized"] += 1
    counters["animated_sizes"] += int(len(runs) > 1)
    counters["sized_keys"] += len(samples)
    counters["non_square"] += int(any(abs(x) != abs(y) for x, y in samples))
    header = struct.pack("<H", len(runs))
    if curve is not None:
        counters["absolute_sizes"] += 1
        header = struct.pack("<H12f", len(runs) | 0x8000, *curve)
    elif series is not None:
        pairs, clock = series
        if not 2 <= len(pairs) <= 64 or not SIZE_LIFE <= clock <= SIZE_AGE:
            raise ValueError("Invalid size sample count or clock")
        header = struct.pack("<HBB", len(runs) | 0x4000, len(pairs), clock)
        header += b"".join(struct.pack("<ff", *pair) for pair in pairs)
    return header + b"".join(struct.pack("<Hhh", *r) for r in runs)


def motion_vector(value, scale, angles, role):
    result = rotate(mul(value, scale), angles)
    if role == 3:  # The page carries the forward motion between sockets.
        result = result[:2] + (0.0,)
    result = tuple(x * 0.01 for x in result)
    if not all(-MOTION_LIMIT <= x <= MOTION_LIMIT for x in result):
        raise ValueError("Invalid particle motion vector")
    return result


# ORFA records use the existing launch clock for X/Y rotation and the
# instance clock for changes of scale. A zero count omits either channel.
POSE = struct.Struct("<HBB10fI")


def orbit_scales(axis, scale, keys, begin, stop):
    # A fixed scale which commutes with the rotation needs no correction.
    # Otherwise undo the original bake and apply signed XYZ after orbiting.
    keys = sorted(keys, key=lambda k: k[0])
    samples = [instance_scale(keys, tick) if keys else ONE for tick in range(begin, stop)]
    if not all(-128 <= v <= 128 for row in samples for v in row):
        raise ValueError("Invalid orbit scale")
    if all(row == samples[0] for row in samples):
        if samples[0] == scale and all(not axis[i] or scale[i - 1] == scale[i - 2] for i in range(3)):
            return []
        return samples[:1]
    return samples


def encode_pose(index, node, angles, scale, keys, begin, stop, number, counters):
    mode, pitch = node.pitch
    yaw = node.yaw[1]
    moving = any(pitch) or any(yaw)
    plane = not node.facing and (moving or any(node.tilt))
    samples = orbit_scales(node.axis, scale, keys, begin, stop) if node.spin else []
    if not plane and not samples:
        return b""
    if not all(-16 <= a <= 16 for a in angles) or not all(0.01 <= s <= 12 for s in scale):
        raise ValueError("Invalid particle transform")
    initial = spread = (0.0, 0.0)
    if plane:
        initial, spread = node.tilt, node.tilt_spread
        if not all(-8 <= a <= 8 for a in initial) or not all(0 <= s <= 1 for s in spread):
            raise ValueError("Invalid particle tilt")
        if node.yaw[0] != mode or not 1 <= len(pitch) == len(yaw) <= 255:
            raise ValueError("Inconsistent tilt clocks")
        if not moving:
            mode, pitch, yaw = FIXED_RATE, [0.0], [0.0]
        counters["plane_cues"] += 1
        counters["plane_launches"] += number
        if moving:
            counters["tumbling_cues"] += 1
            counters["tumbling_launches"] += number
    else:
        mode, pitch, yaw = FIXED_RATE, [], []
    if samples:
        counters["orbit_scale_cues"] += 1
        counters["orbit_scale_launches"] += number
        counters["animated_orbits"] += int(len(samples) > 1)
    counters["pose_cues"] += 1
    counters["pose_launches"] += number
    header = POSE.pack(index, len(pitch), mode, *initial, *spread, *angles, *scale, len(samples))
    rates = struct.pack("<%df" % (2 * len(pitch)), *pitch, *yaw)
    return header + rates + b"".join(struct.pack("<3f", *row) for row in samples)


# ORFB appends a sparse record per cue. Each record starts with a
# word-aligned list of sheet indices, followed by optional rotation keys.
CYCLE = struct.Struct("<H4BH")
ANGLE_KEY = struct.Struct("<hh3f")


def emitter_angles(track, begin, stop, target):
    if not track:
        return []
    _, origin, _, keys = track
    keys = sorted((key for key in keys if key[0] < stop), key=lambda k: k[0])
    if not keys or all(a == b == origin for a, b, _ in keys):
        return []
    # Preserve full turns. Factor out the target half-turn once, at the
    # starting setter, never at each crossing of 90 degrees.
    offset = 0.0
    if target and keys[0][:2] == (origin, origin) and abs(keys[0][2][1]) > 90:
        offset = math.copysign(180, keys[0][2][1])
    result = []
    for a, b, (x, y, z) in keys:
        angles = tuple(math.radians(v) for v in (x, y - offset, z))
        if not -360 <= a - begin <= b - begin <= 360 or not all(abs(v) <= 64 for v in angles):
            raise ValueError("Invalid emitter angle key")
        result.append((a - begin, b - begin, *angles))
    if len(result) > 32:
        raise ValueError("Too many emitter angle keys")
    return result


def encode_cycle(index, sheet, tiles, grid, angles, keys, number, counters):
    if not sheet and not keys:
        return b""
    cells = clock = first = 0
    rows = b""
    if sheet:
        cells, clock, rows = sheet
        first = tiles[0]
        if first + cells > grid * grid or any(tile != first + j % cells for j, tile in enumerate(tiles)):
            raise ValueError("Texture sheet does not match the cue atlas")
        counters["sheet_cues"] += 1
        counters["sheet_launches"] += number
    header = CYCLE.pack(index, len(rows), clock, cells, len(keys), first)
    record = header + rows + bytes(-len(rows) % 4)
    if keys:
        if not all(abs(v) <= 64 for v in angles):
            raise ValueError("Invalid baked emitter rotation")
        record += struct.pack("<3f", *angles) + b"".join(ANGLE_KEY.pack(*k) for k in keys)
        counters["angle_cues"] += 1
        counters["angle_launches"] += number
    counters["cycle_cues"] += 1
    counters["cycle_launches"] += number
    return record


def bake_page(
    page,
    banks,
    commands,
    counters,
    curves=None,
    motion=None,
    dimensions=None,
    paint=None,
    turns=None,
    paths=None,
    poses=None,
    cycles=None,
    uv=None,
):
    count = word(page, 8)
    cues = [struct.unpack_from("<8HI", page, 131104 + 20 * i) for i in range(count)]
    runs, births = bytearray(), bytearray()
    if curves is not None:
        curves.extend(bytes(count * CURVES.size))
    if motion is not None:
        motion.extend(bytes(count * MOTION.size))
    sequence = timeline_transforms(commands)
    instances = dimension_tracks(commands, xyz=poses is not None) if dimensions is not None else []
    rotations = instance_tracks(commands, 53, True) if cycles is not None else []
    grid = key_base = 0
    if cycles is not None:
        key_base = len(page) - 20 * sum(c[1] - c[0] for c in cues)
        grid = word(page, key_base - word(page, 4) * 8 - 12)
    sizes = [b"\0\0"] * count
    sample_bytes = paint_bytes = 0
    records, corrections = bytearray(), bytearray()
    for rid, group_records in itertools.groupby(enumerate(cues), lambda pair: pair[1][8]):
        group = list(group_records)
        if group[0][1][5]:
            if cycles is not None:
                key_base += 20 * sum(c[1] - c[0] for _, c in group)
            runs.extend(bytes(len(group) * RUN.size))
            continue
        bank = banks[rid]
        width = len(bank.nodes)
        if len(group) % width:
            raise ValueError("Incomplete source node group")
        for off in range(0, len(group), width):
            cluster = group[off : off + width]
            start = min(c[0] for _, c in cluster)
            end = max(c[1] for _, c in cluster)
            options = [
                (abs(start - a) + abs(end - b), a, s, field, angles)
                for k, a, b, s, field, angles in sequence
                if k == rid
            ]
            dist, origin, scale, field, rotation = min(options, default=(0, start, ONE, False, ZERO))
            if dist > 3 or origin > start:
                origin = start
            scale = tuple(min(12, max(0.01, abs(x))) for x in scale)
            if dimensions is not None:
                matches = [(abs(start - a) + abs(end - b), j) for j, (k, a, b, _) in enumerate(instances) if k == rid]
                keys = instances.pop(min(matches)[1])[3] if matches else None
            rotation_track = None
            if cycles is not None:
                options = [(abs(start - a) + abs(end - b), j) for j, (k, a, b, _) in enumerate(rotations) if k == rid]
                if options:
                    rotation_track = rotations.pop(min(options)[1])
            starts = {} if paths is not None else None
            events = bank.simulate(end - origin, (rid << 16) + cluster[0][0], starts)
            for (index, cue), (key, node) in zip(cluster, bank.nodes.items()):
                begin, stop, _, role, _, geometry, _, socket, _ = cue
                if cycles is not None:
                    key_start = key_base
                    key_base += (stop - begin) * 20
                if geometry:
                    raise ValueError("Unexpected geometry in particle bank")
                if role == 3 and socket == 256:
                    runs.extend(bytes(RUN.size))
                    counters["beams"] += 1
                    continue
                if dimensions is not None:
                    if (node.dimension_curve is not None or node.size_samples is not None) and 8 in node.tracks:
                        raise ValueError("Conflicting particle size curves")
                    base = (100, 100) if node.absolute_samples else node.dimensions
                    sizes[index] = encode_dimensions(
                        base, keys, begin, stop, counters, node.dimension_curve, node.size_samples
                    )
                    if sizes[index] != b"\0\0":
                        live_count = sum(
                            dt + origin + life > begin and dt + origin < stop for dt, life, *_ in events[key]
                        )
                        counters["sized_births"] += live_count
                        if node.size_samples is not None:
                            pairs, clock = node.size_samples
                            sample_bytes += 8 * len(pairs)
                            mode = {SIZE_AGE: "age", SIZE_LIFE: "lifetime"}.get(clock, "repeat")
                            counters[mode + "_tracks"] += 1
                            counters[mode + "_births"] += live_count
                            counters["sampled_absolute" if node.absolute_samples else "sampled_scale"] += 1
                            counters["sampled_births"] += live_count
                            counters["new_tracks"] += int(not node.tracks)
                if paint is not None and node.paint:
                    if sizes[index] == b"\0\0":
                        raise ValueError("Missing dimensions for sampled color or opacity")
                    paint.extend(encode_paint(index, node.tracks, node.paint))
                    counters["paint_cues"] += 1
                    counters["new_animated"] += int(
                        not node.tracks and not node.dimension_curve and not node.size_samples
                    )
                    counters["paint_births"] += live_count
                    for slot, (rows, clock, channel) in node.paint.items():
                        paint_bytes += len(channel)
                        label = "sampled_rgb" if slot == 3 else "sampled_alpha"
                        counters[label] += 1
                        counters[label + "_births"] += live_count
                if curves is not None and node.tracks:
                    curves[index * CURVES.size : (index + 1) * CURVES.size] = encode_curves(node.tracks)
                    counters["animated"] += 1
                    for slot in node.tracks:
                        counters[{4: "opacity", 8: "size", 3: "color"}[slot]] += 1
                first = len(births) // SPAWN.size
                counters["root" if key in bank.emitters else "child"] += 1
                # Target-local pages already face the opponent. Factor out
                # their half turn when the sequence explicitly sets yaw.
                angles = rotation
                if not field and role == 1 and abs(rotation[1]) > math.pi / 2:
                    angles = (rotation[0], rotation[1] - math.copysign(math.pi, rotation[1]), rotation[2])
                if motion is not None:
                    if not 0 <= node.drag <= 1:
                        raise ValueError("Invalid particle drag")
                    force = motion_vector(node.force, scale, angles, role)
                    MOTION.pack_into(motion, index * MOTION.size, node.drag, *force)
                for event, (t, life, size, path, roll, speed) in sorted(
                    enumerate(events[key]), key=lambda ev: ev[1][0]
                ):
                    born = t + origin - begin
                    if born + life <= 0 or born >= stop - begin:
                        continue
                    # The page already transports a projectile between the
                    # two sockets. Only apply the transverse spread there.
                    coords = [
                        fixed(0 if role == 3 and axis == 2 else x, 5.12)
                        for point in path
                        for axis, x in enumerate(rotate(mul(point, scale), angles))
                    ]
                    births.extend(SPAWN.pack(born, life, size, *coords, roll))
                    if motion is not None:
                        if starts and (key, event) in starts:
                            revised = motion_vector(starts[key, event], scale, angles, role)
                            corrections.extend(CHILD_START.pack(len(births) // SPAWN.size - 1, *revised))
                            counters["orbit_children"] += 1
                        start_pos = motion_vector(path[0], scale, angles, role)
                        velocity = motion_vector(speed, scale, angles, role)
                        motion.extend(LAUNCH.pack(born, life, size, roll, 0, *start_pos, *velocity))
                        counters["drag_births"] += int(node.drag < 1)
                        counters["force_births"] += int(force != ZERO)
                number = len(births) // SPAWN.size - first
                runs.extend(node.run(first, number, field))
                if paths is not None and number and (node.facing or node.spin):
                    if sizes[index] == b"\0\0":
                        raise ValueError("Missing dimensions for particle paths")
                    records.extend(encode_path(index, node.facing, node.axis, node.spin, angles))
                    counters["path_cues"] += 1
                    counters["path_launches"] += number
                    if node.spin:
                        counters["orbit_cues"] += 1
                        counters["orbit_launches"] += number
                    if node.facing:
                        label = "velocity" if node.facing == 1 else "displacement"
                        counters[label + "_cues"] += 1
                        counters[label + "_launches"] += number
                if poses is not None and number:
                    pose = encode_pose(index, node, angles, scale, keys, begin, stop, number, counters)
                    if pose and sizes[index] == b"\0\0":
                        raise ValueError("Missing dimensions for particle pose")
                    poses.extend(pose)
                if cycles is not None and number:
                    angle_keys = emitter_angles(rotation_track, begin, stop, not field and role == 1)
                    tiles = [word(page, pos + 12) >> 16 for pos in range(key_start, key_base, 20)] if node.sheet else []
                    cycle = encode_cycle(index, node.sheet, tiles, grid, angles, angle_keys, number, counters)
                    if cycle and sizes[index] == b"\0\0":
                        raise ValueError("Missing dimensions for particle cycle")
                    cycles.extend(cycle)
                if uv is not None and number and node.uv_tracks:
                    if sizes[index] == b"\0\0":
                        raise ValueError("Missing dimensions for texture transform")
                    uv.extend(encode_uv(index, node.uv_initial, node.uv_tracks, number, counters))
                if turns is not None and number:
                    turn = node.turn or (FIXED_RATE, [0.0])
                    if node.initial_roll or node.spin or any(turn[1]):
                        if sizes[index] == b"\0\0":
                            raise ValueError("Missing dimensions for particle rotation")
                        record = encode_rotation(index, node.initial_roll, node.roll_spread, turn)
                        turns.extend(record)
                        counters["rotation_cues"] += 1
                        counters["rotation_launches"] += number
                        if any(turn[1]):
                            counters["spin_cues"] += 1
                            counters["spin_launches"] += number
                            counters[("constant", "chosen", "frame", "cyclic", "lifetime")[turn[0]] + "_spin"] += 1
    if dimensions is not None:
        dimensions.extend(b"".join(sizes))
    size = len(page) + len(runs) + len(births)
    if curves is not None:
        if not any(curves):
            curves.clear()
        size += len(curves)
        counters["curve_bytes"] += len(curves)
    if motion is not None:
        # ORF4 replaces the old samples. A blank curve directory retains
        # the unkeyed channels on the three pages with no native curves.
        upgraded = len(page) + len(runs) + count * CURVES.size + len(motion)
        if sample_bytes:
            counters["sampled_pages"] += 1
            counters["sample_bytes"] += sample_bytes
        if paint_bytes:
            counters["paint_pages"] += 1
            counters["paint_bytes"] += paint_bytes
            counters["combined_pages"] += int(sample_bytes > 0)
            upgraded += paint_bytes
        if turns:
            upgraded += len(turns)
            counters["rotation_bytes"] += len(turns)
        if records or corrections:
            if not records:
                raise ValueError("Orphaned child positions")
            paths.extend(struct.pack("<HH", len(records) // PATH_CUE.size, len(corrections) // CHILD_START.size))
            paths.extend(records)
            paths.extend(corrections)
            upgraded += count * 16
        if poses:
            # Pages without an earlier path directory get zeroed orbits.
            added = len(poses) + count * (4 if records else 20)
            counters["pose_bytes"] += added
            upgraded += added
        if cycles:
            added = len(cycles) + count * (4 if poses else 8 if records else 24)
            counters["cycle_bytes"] += added
            upgraded += added
        if uv:
            added = len(uv) + count * (4 if cycles else 8 if poses else 12 if records else 28)
            counters["uv_bytes"] += added
            upgraded += added
        if upgraded + sample_bytes > 393216:
            raise ValueError("Motion page exceeds the standalone attack buffer")
        counters["motion_delta"] += upgraded - size
        counters["max_motion_page"] = max(counters["max_motion_page"], upgraded + sample_bytes)
    if len(runs) != count * RUN.size or size > 393216:
        raise ValueError("Page exceeds the standalone attack buffer")
    counters["births"] += len(births) // SPAWN.size
    counters["max_page"] = max(counters["max_page"], size)
    return bytes(runs + births)


def serialize(table):
    return (json.dumps(table, separators=(",", ":"), sort_keys=True) + "\n").encode("ascii")


def build(
    root,
    curve_table=None,
    motion_table=None,
    dimension_table=None,
    paint_table=None,
    rotation_table=None,
    path_table=None,
    pose_table=None,
    cycle_table=None,
    uv_table=None,
):
    moves = json.loads((root / "MTE/moves.json").read_text("utf-8"))
    commands = json.loads((root / "Source/OmegaRuby/Attack-cues.json").read_text("utf-8"))
    folder = root / "Source/OmegaRuby/Banks/Emitters"
    table, counters = {}, collections.Counter()
    for row in moves.values():
        for part, meta in row.get("surface_modes", {}).items():
            text = row[part] if part in ("presentation", "alternate") else row["variants"][part]
            digest = hashlib.sha256(text.encode("ascii")).hexdigest()
            if digest != meta[:64]:
                raise ValueError("Presentation digest mismatch")
            raw = zlib.decompress(base64.b64decode(text))
            _, _, count, vertices, faces, samples, _, _ = struct.unpack_from("<8I", raw)
            pos = 131104 + count * 20 + vertices * 8 + ((faces * 2 + 3) & ~3) + ((samples + 3) & ~3)
            timeline = commands[str(word(raw, pos))][1]
            ids = {
                word(raw, 131120 + 20 * i) for i in range(count) if raw[131114 + 20 * i : 131116 + 20 * i] == b"\0\0"
            }
            banks = {v: Bank((folder / ("%04d.bcres" % v)).read_bytes()) for v in ids}
            curves = bytearray() if curve_table is not None else None
            motion = bytearray() if motion_table is not None else None
            sizes = bytearray() if dimension_table is not None else None
            paint = bytearray() if paint_table is not None else None
            turns = bytearray() if rotation_table is not None else None
            paths = bytearray() if path_table is not None else None
            poses = bytearray() if pose_table is not None else None
            cycles = bytearray() if cycle_table is not None else None
            uv = bytearray() if uv_table is not None else None
            payload = bake_page(
                raw, banks, timeline, counters, curves, motion, sizes, paint, turns, paths, poses, cycles, uv
            )
            if uv:
                uv_table[digest] = base64.b64encode(uv).decode("ascii")
            if cycles:
                cycle_table[digest] = base64.b64encode(cycles).decode("ascii")
            if poses:
                pose_table[digest] = base64.b64encode(poses).decode("ascii")
            if paths:
                path_table[digest] = base64.b64encode(paths).decode("ascii")
            if turns:
                rotation_table[digest] = base64.b64encode(turns).decode("ascii")
            if paint:
                paint_table[digest] = base64.b64encode(paint).decode("ascii")
            if sizes is not None:
                dimension_table[digest] = base64.b64encode(sizes).decode("ascii")
            if motion is not None:
                motion_table[digest] = base64.b64encode(motion).decode("ascii")
            if curves:
                curve_table[digest] = base64.b64encode(curves).decode("ascii")
            table[digest] = base64.b64encode(payload).decode("ascii")
    print(len(table), "pages", dict(counters))
    return serialize(table)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pack", type=Path)
    parser.add_argument("--out", type=Path, default=Path("mte-attack-particles.json"))
    parser.add_argument("--curves-out", type=Path, help="Also emit per-particle size, opacity and color tracks")
    parser.add_argument("--motion-out", type=Path, help="Also emit launch positions, velocities, drag and forces")
    parser.add_argument("--sizes-out", type=Path, help="Also emit per-instance source dimensions for particle cues")
    parser.add_argument("--colors-out", type=Path, help="Also emit sampled RGB and opacity tracks")
    parser.add_argument("--rotation-out", type=Path, help="Also emit initial sprite rolls and angular rates")
    parser.add_argument("--paths-out", type=Path, help="Also emit particle facing, orbit axes and child positions")
    parser.add_argument("--poses-out", type=Path, help="Also emit tilted planes and signed orbit scale tracks")
    parser.add_argument("--cycles-out", type=Path, help="Also emit sheet clocks and animated emitter rotations")
    parser.add_argument("--uv-out", type=Path, help="Also emit particle texture offsets, scales and angles")
    args = parser.parse_args()
    uv: Dict[str, str] = {}
    cycles: Dict[str, str] = {}
    poses: Dict[str, str] = {}
    trajectories: Dict[str, str] = {}
    rotation: Dict[str, str] = {}
    paint: Dict[str, str] = {}
    sizes: Dict[str, str] = {}
    tracks: Dict[str, str] = {}
    motions: Dict[str, str] = {}
    paths = [
        p.resolve()
        for p in (
            args.out,
            args.curves_out,
            args.motion_out,
            args.sizes_out,
            args.colors_out,
            args.rotation_out,
            args.paths_out,
            args.poses_out,
            args.cycles_out,
            args.uv_out,
        )
        if p
    ]
    if len(set(paths)) != len(paths):
        parser.error("Choose different files for each output")
    if args.motion_out and not args.curves_out:
        parser.error("--motion-out also requires --curves-out")
    if args.sizes_out and not args.motion_out:
        parser.error("--sizes-out also requires --motion-out")
    if args.colors_out and not args.sizes_out:
        parser.error("--colors-out also requires --sizes-out")
    if args.rotation_out and not args.colors_out:
        parser.error("--rotation-out also requires --colors-out")
    if args.paths_out and not args.rotation_out:
        parser.error("--paths-out also requires --rotation-out")
    if args.poses_out and not args.paths_out:
        parser.error("--poses-out also requires --paths-out")
    if args.cycles_out and not args.poses_out:
        parser.error("--cycles-out also requires --poses-out")
    if args.uv_out and not args.cycles_out:
        parser.error("--uv-out also requires --cycles-out")
    content = build(
        args.pack,
        tracks if args.curves_out else None,
        motions if args.motion_out else None,
        sizes if args.sizes_out else None,
        paint if args.colors_out else None,
        rotation if args.rotation_out else None,
        trajectories if args.paths_out else None,
        poses if args.poses_out else None,
        cycles if args.cycles_out else None,
        uv if args.uv_out else None,
    )
    if args.uv_out:
        packet = serialize(uv)
        args.uv_out.write_bytes(packet)
        print(len(uv), "UV pages", hashlib.sha256(packet).hexdigest())
    if args.cycles_out:
        packet = serialize(cycles)
        args.cycles_out.write_bytes(packet)
        print(len(cycles), "cycle pages", hashlib.sha256(packet).hexdigest())
    if args.poses_out:
        packet = serialize(poses)
        args.poses_out.write_bytes(packet)
        print(len(poses), "pose pages", hashlib.sha256(packet).hexdigest())
    if args.paths_out:
        packet = serialize(trajectories)
        args.paths_out.write_bytes(packet)
        print(len(trajectories), "path pages", hashlib.sha256(packet).hexdigest())
    if args.rotation_out:
        records = serialize(rotation)
        args.rotation_out.write_bytes(records)
        print(len(rotation), "rotation pages", hashlib.sha256(records).hexdigest())
    if args.colors_out:
        channels = serialize(paint)
        args.colors_out.write_bytes(channels)
        print(len(paint), "sampled color and opacity pages", hashlib.sha256(channels).hexdigest())
    if args.sizes_out:
        packed = serialize(sizes)
        args.sizes_out.write_bytes(packed)
        print(len(sizes), "dimension pages", hashlib.sha256(packed).hexdigest())
    if args.motion_out:
        motion = serialize(motions)
        args.motion_out.write_bytes(motion)
        print(len(motions), "motion pages", hashlib.sha256(motion).hexdigest())
    if args.curves_out:
        curves = serialize(tracks)
        args.curves_out.write_bytes(curves)
        print(len(tracks), "curve pages", hashlib.sha256(curves).hexdigest())
    args.out.write_bytes(content)
    print(hashlib.sha256(content).hexdigest())
