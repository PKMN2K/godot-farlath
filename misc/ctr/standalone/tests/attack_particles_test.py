"""Synthetic checks for the private attack-bank converter. No art required."""

import math
import random
import struct
import sys
import unittest
from collections import Counter
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import attack_mesh as mesh
import attack_particles as fx


class ParticleTest(unittest.TestCase):
    def test_mesh_material_clock(self):
        timeline = [
            (3, 33, 2, 0, 63, [341]),
            (3, 3, 2, 0, 82, [342, 1]),
            (3, 8, 2, 0, 123, [342]),
            (5, 5, 2, 0, 137, [344, 0]),
            (6, 8, 2, 1, 63, [343]),
            (6, 6, 2, 1, 82, [345, 0]),
            (9, 9, 2, 0, 137, [345, 0]),
        ]
        linked = mesh.bindings(timeline)
        self.assertEqual(linked[3, 341], [[(0, 342, 1)]])
        self.assertEqual(linked[3, 342], [[(2, 344, 0)]])
        self.assertEqual(linked[6, 343], [[(0, 345, 0)]])

    def test_mesh_surface_mapping(self):
        surface = SimpleNamespace(uv=(0, 1, 2, 0, -0.25, 0.5), wrap=(0, 3), name="wave")
        clip = SimpleNamespace(samples=2)
        track = SimpleNamespace(target=21, material="wave", step=(False, True), axes=(None, (0.25, -0.75)))
        data = mesh.encode(3, 4, 1, surface, clip, track)
        self.assertEqual(mesh.HEADER.unpack_from(data), (3, 4, 2, 12, 5, 4096, 8192, -1024, 2048))
        self.assertEqual(struct.unpack_from("<4h", data, 16), (-1024, 1024, -1024, -3072))
        for value in (math.nan, math.inf, -9, 8):
            track.axes = ((value,), None)
            with self.assertRaises(ValueError):
                mesh.encode(3, 4, 1, surface, clip, track)

    def test_uv_pairs(self):
        raw = bytearray(96)
        struct.pack_into("<13I", raw, 12, 12, 0, 0, 0, 52, 2, 2, 2, 2, 12, 4, 8, 0x101)
        struct.pack_into("<4fIfII", raw, 64, 1.5, 0, -1.5, -0.25, 0x40000000, 1, 8, 0)
        self.assertEqual(fx.read_uv(raw, 0, 5), (2, 8, raw[64:80]))
        struct.pack_into("<I", raw, 80, 0x20000000)
        self.assertEqual(fx.read_uv(raw, 0, 6), (2, fx.PALETTE, raw[64:80]))
        for pos in (12, 24, 32, 36, 48, 56, 60):
            bad = raw.copy()
            bad[pos] ^= 1
            with self.assertRaises(ValueError):
                fx.read_uv(bad, 0, 5)
        for value in (math.nan, -math.inf, 17):
            struct.pack_into("<f", raw, 72, value)
            with self.assertRaises(ValueError):
                fx.read_uv(raw, 0, 5)

    def test_single_uv_scale_and_staggered_repeat(self):
        raw = bytearray(88)
        struct.pack_into("<13I", raw, 12, 12, 0, 0, 0, 44, 1, 2, 2, 2, 12, 2, 8, 0x101)
        struct.pack_into("<2fIfII", raw, 64, -0.5, 1.0, 0x40000000, 0, 126, 1)
        self.assertEqual(fx.read_uv(raw, 0, 6), (1, fx.SIZE_AGE + 126, raw[64:72]))
        # Staggering a period of 127 would collide with the palette clock.
        struct.pack_into("<I", raw, 80, 127)
        with self.assertRaises(ValueError):
            fx.read_uv(raw, 0, 6)

    def test_uv_angle_and_empty_tracks(self):
        raw = bytearray(84)
        struct.pack_into("<I", raw, 12, 8)
        self.assertIsNone(fx.read_uv(raw, 0, 7))
        struct.pack_into("<I", raw, 24, 32)
        struct.pack_into("<If", raw, 56, 0x20000000, 1)
        self.assertIsNone(fx.read_uv(raw, 0, 7))
        with self.assertRaises(ValueError):
            fx.read_uv(raw[:63], 0, 7)
        struct.pack_into("<9I", raw, 24, 48, 3, 1, 1, 1, 12, 3, 8, 1)
        struct.pack_into("<3fIf", raw, 60, 0, math.pi, math.tau, 0x80000000, 2)
        self.assertEqual(fx.read_uv(raw, 0, 7), (3, fx.SIZE_LIFE, raw[60:72]))
        with self.assertRaises(ValueError):
            fx.read_uv(raw[:79], 0, 7)

    def test_uv_layout(self):
        base = {5: (0, 0), 6: (0.25, -1), 7: (0,)}
        counters = Counter()
        self.assertFalse(fx.encode_uv(1, base, {}, 5, counters))
        offsets = struct.pack("<4f", 1.5, 0, -1.5, 0)
        angles = struct.pack("<2f", 0, 8)
        tracks = {7: (2, fx.SIZE_LIFE, angles), 5: (2, fx.PALETTE, offsets)}
        data = fx.encode_uv(1, base, tracks, 5, counters)
        self.assertEqual(data[:8], bytes([1, 0, 2, 255, 0, 0, 2, 0]))
        self.assertEqual(data[8:], struct.pack("<5f", 0, 0, 0.25, -1, 0) + offsets + angles)
        self.assertEqual(counters["uv_launches"], 5)
        base[6] = (math.nan, 0)
        with self.assertRaises(ValueError):
            fx.encode_uv(1, base, tracks, 5, counters)

    def test_sheet_clock(self):
        raw = bytearray(96)
        struct.pack_into("<14I", raw, 12, 16, 4, 1, 0, 0, 48, 3, 1, 1, 1, 12, 3, 8, 1)
        struct.pack_into("<3fIfII", raw, 68, 3, 2, 2, 0x40000000, 2, 8, 1)
        self.assertEqual(fx.read_sheet(raw, 0), (4, 136, bytes([3, 2, 2])))
        struct.pack_into("<I", raw, 80, 0x80000000)
        self.assertEqual(fx.read_sheet(raw, 0)[1], fx.SIZE_LIFE)
        struct.pack_into("<I", raw, 80, 0x20000000)
        self.assertEqual(fx.read_sheet(raw, 0)[1], fx.PALETTE)
        struct.pack_into("<I", raw, 32, 0)
        struct.pack_into("<f", raw, 68, 5)
        self.assertEqual(fx.read_sheet(raw, 0), (4, fx.SIZE_AGE, bytes([1, 2, 2])))
        for bad in [-1, 1.5, math.inf, math.nan]:
            struct.pack_into("<f", raw, 68, bad)
            with self.assertRaises(ValueError):
                fx.read_sheet(raw, 0)
        with self.assertRaises(ValueError):
            fx.read_sheet(raw[:70], 0)

    def test_constant_sheet(self):
        raw = bytearray(72)
        struct.pack_into("<6I", raw, 12, 16, 1, 4, 0, 0, 32)
        struct.pack_into("<I", raw, 64, 0x80000000)
        self.assertEqual(fx.read_sheet(raw, 0), (4, fx.SIZE_AGE, bytes([0])))
        struct.pack_into("<f", raw, 68, 1)
        with self.assertRaises(ValueError):
            fx.read_sheet(raw, 0)

    def test_emitter_angles(self):
        def degrees(y):
            return struct.unpack("<3I", struct.pack("<3f", 0, y, 0))

        timeline = [
            (10, 50, 2, 0, 43, [8]),
            (10, 50, 2, 1, 43, [8]),
            (10, 10, 2, 0, 53, degrees(180)),
            (10, 30, 2, 1, 53, degrees(-720)),
            (15, 50, 2, 0, 53, degrees(900)),
            (51, 53, 2, 0, 53, degrees(123)),
        ]
        first, second = fx.instance_tracks(timeline, 53, True)
        self.assertEqual(fx.emitter_angles(first, 13, 47, True), [(-3, -3, 0, 0, 0), (2, 37, 0, math.tau * 2, 0)])
        self.assertEqual(fx.emitter_angles(second, 10, 50, False), [(0, 20, 0, -math.tau * 2, 0)])
        self.assertFalse(fx.emitter_angles(first, 10, 13, False))
        with self.assertRaises(ValueError):
            fx.instance_tracks(timeline + [(16, 15, 2, 0, 53, degrees(0))], 53, True)

    def test_cycle_packet(self):
        sheet = (4, fx.SIZE_LIFE, bytes([3, 0, 1]))
        keys = [(0, 2, 0, 0.5, 1)]
        counters = Counter()
        record = fx.encode_cycle(1, sheet, [8, 9, 10, 11, 8], 4, fx.ZERO, keys, 5, counters)
        self.assertEqual(record[:12], bytes([1, 0, 3, 0, 4, 1, 8, 0, 3, 0, 1, 0]))
        self.assertEqual(struct.unpack_from("<hh3f", record, 24), keys[0])
        self.assertEqual(counters["cycle_launches"], 5)
        for tiles in [[13, 14], [1, 2, 4]]:
            with self.assertRaises(ValueError):
                fx.encode_cycle(1, sheet, tiles, 4, fx.ZERO, [], 1, counters)

    def test_orbit_scales(self):
        axis = (0, 1, 0)
        uniform = (2, 3, 2)
        self.assertEqual(fx.orbit_scales(axis, uniform, [(0, 0, uniform)], 0, 2), [])
        self.assertEqual(fx.orbit_scales((1, 0, 0), uniform, [(0, 0, uniform)], 0, 2), [uniform])
        mirrored = (-2, 3, 2)
        self.assertEqual(fx.orbit_scales(axis, uniform, [(0, 0, mirrored)], 1, 3), [mirrored])
        keys = [(2, 4, mirrored), (1, 1, uniform)]
        self.assertEqual(fx.orbit_scales(axis, uniform, keys, 2, 5), [uniform, (0, 3, 2), mirrored])
        with self.assertRaises(ValueError):
            fx.orbit_scales(axis, fx.ONE, [(0, 0, (1, 1, math.inf))], 0, 2)

    def test_particle_poses(self):
        node = SimpleNamespace(
            pitch=(fx.CHOOSE_RATE, [0.5, -0.25]),
            yaw=(fx.CHOOSE_RATE, [0.75, 1.0]),
            tilt=(0, 1),
            tilt_spread=(0.5, 0.25),
            facing=0,
            spin=0,
            axis=(0, 0, 1),
        )
        counters = Counter()

        def encode():
            return fx.encode_pose(3, node, fx.ZERO, fx.ONE, [], 0, 6, 12, counters)

        header = fx.POSE.pack(3, 2, fx.CHOOSE_RATE, 0, 1, 0.5, 0.25, *fx.ZERO, *fx.ONE, 0)
        self.assertEqual(encode(), header + struct.pack("<4f", 0.5, -0.25, 0.75, 1))
        self.assertEqual(counters["tumbling_launches"], 12)
        node.facing = 1
        self.assertEqual(encode(), b"")
        node.facing = 0
        node.yaw = fx.FIXED_RATE, [0]
        with self.assertRaises(ValueError):
            encode()
        node.pitch = node.yaw
        self.assertEqual(len(encode()), fx.POSE.size + 8)
        node.tilt = (0, 0)
        self.assertEqual(encode(), b"")
        node.tilt = (0, math.nan)
        with self.assertRaises(ValueError):
            encode()

    def test_particle_paths(self):
        record = fx.encode_path(7, 2, (0, 100, 0), -0.25, (math.pi / 2, 0, 0))
        index, mode, reserved, x, y, z, rate = fx.PATH_CUE.unpack(record)
        self.assertEqual((index, mode, reserved, rate), (7, 2, 0, -0.25))
        self.assertAlmostEqual(x, 0)
        self.assertAlmostEqual(y, 0)
        self.assertAlmostEqual(z, 1)
        self.assertEqual(fx.encode_path(0, 1, fx.ZERO, 0, fx.ZERO), bytes([0, 0, 1]) + bytes(17))
        for mode, axis, rate in [
            (0, fx.ZERO, 0),
            (3, fx.ONE, 1),
            (2, fx.ZERO, 1),
            (1, fx.ONE, math.nan),
            (2, (0, math.nan, 1), 0.5),
        ]:
            with self.assertRaises(ValueError):
                fx.encode_path(0, mode, axis, rate, fx.ZERO)

    def test_child_orbit(self):
        # A child inherits its parent's position after the rotation and drift.
        args = ((2, 0, 9), (1, 0, 1), (0, 1, 0), 0.5, (0, 0, 1), math.pi / 2)
        for age, expected in enumerate([(2, 0, 9), (1, 2, 10), (-1.5, 2, 10.5)]):
            for actual, value in zip(fx.orbit_point(*args, age), expected):
                self.assertAlmostEqual(actual, value)

    def test_dimension_instances(self):
        def command(t, end, lane, action, value):
            args = [value] if action == 43 else struct.unpack("<3I", struct.pack("<3f", value, -value, 1))
            return (t, end, 7, lane, action, args)

        events = [
            command(2, 9, 0, 43, 4),
            command(2, 9, 1, 43, 4),
            command(2, 2, 0, 52, 2),
            command(3, 7, 0, 52, 6),
            command(5, 7, 0, 52, 0),
            command(6, 6, 1, 52, 3),
        ]
        left, right = [t[-1] for t in fx.dimension_tracks(events)]
        self.assertEqual([fx.instance_scale(left, t)[0] for t in range(2, 9)], [2, 2, 3, 4, 2, 0, 0])
        self.assertEqual(fx.instance_scale(right, 5), (1, 1))
        self.assertEqual(fx.instance_scale(right, 6), (3, -3))
        with self.assertRaises(ValueError):
            fx.dimension_tracks(events + [command(7, 9, 0, 52, math.nan)])

    def test_dimension_runs(self):
        stats = fx.collections.Counter()
        keys = [(4, 4, (2, -1)), (6, 6, (0, 1))]
        data = fx.encode_dimensions((25, 50), keys, 4, 9, stats)
        self.assertEqual(struct.unpack("<HHhhHhh", data), (2, 2, 512, -512, 3, 0, 512))
        self.assertEqual(fx.encode_dimensions(None, [], 0, 4, stats), bytes(2))
        self.assertEqual(fx.encode_dimensions((1, 1), None, 0, 4, stats), bytes(2))
        self.assertEqual(fx.encode_dimensions((4000, 1), [], 0, 4, stats), bytes(2))
        curve = [0, 1] + [0.5] * 10
        data = fx.encode_dimensions(None, [], 1, 3, stats, curve)
        self.assertEqual(struct.unpack("<H12fHhh", data), (0x8001, *curve, 2, 1024, 1024))
        with self.assertRaises(ValueError):
            fx.encode_dimensions((math.inf, 0), [], 0, 4, stats)

    def test_sampled_sizes(self):
        data = bytearray(92)
        struct.pack_into("<I3f", data, 12, 16, 2, 2, 2)
        struct.pack_into("<8I", data, 36, 2, 3, 3, 3, 12, 6, 8, 0x10101)
        struct.pack_into("<6f", data, 68, 0, 25, 1, 50, 100, 2)
        series = fx.read_size_samples(data, 0, 1)
        self.assertEqual(series, ([(0, 0.25), (0.5, 1)], fx.SIZE_AGE))
        stats = fx.collections.Counter()
        packed = fx.encode_dimensions((100, 100), [], 1, 5, stats, series=series)
        self.assertEqual(struct.unpack("<HH4fHhh", packed), (0x4001, 0x8002, 0, 0.25, 0.5, 1, 4, 1024, 1024))
        struct.pack_into("<6f", data, 68, 0, 0.25, 1, 0.5, 1, 2)
        self.assertEqual(fx.read_size_samples(data, 0, 8), series)
        with self.assertRaises(ValueError):
            fx.read_size_samples(data[:-1], 0, 8)
        with self.assertRaises(ValueError):
            fx.encode_dimensions((100, 100), [], 1, 5, stats, [0] * 12, series)
        for offset in (12, 28, 36, 48, 52, 56, 60, 64, 68, 84):
            bad = data.copy()
            struct.pack_into("<I", bad, offset, 0x7FC00000)
            with self.assertRaises(ValueError):
                fx.read_size_samples(bad, 0, 1)

    def test_sample_clocks(self):
        data = bytearray(104)
        struct.pack_into("<I", data, 12, 16)
        struct.pack_into("<9I", data, 32, 72, 3, 3, 3, 3, 12, 9, 8, 0x10101)
        struct.pack_into("<9f", data, 68, 0, 1, 1, 1, 2, 1, 0.5, 0, 1)
        life = data + struct.pack("<If", 0x80000000, 2)
        loop = data + struct.pack("<IfII", 0x40000000, 2, 7, 0)
        for raw, expected in [(life, fx.SIZE_LIFE), (loop, 7)]:
            series = fx.read_size_samples(raw, 0, 8)
            self.assertEqual(series, ([(0, 1), (1, 2), (0.5, 0)], expected))
            packed = fx.encode_dimensions((50, 25), [], 0, 3, fx.collections.Counter(), series=series)
            self.assertEqual(struct.unpack_from("<HBB", packed), (0x4001, 3, expected))
            self.assertEqual(struct.unpack_from("<Hhh", packed, 28), (3, 512, 256))
            with self.assertRaises(ValueError):
                fx.read_size_samples(raw, 0, 1)
            with self.assertRaises(ValueError):
                fx.read_size_samples(raw[:-1], 0, 8)
        for offset, value in [
            (32, 68),
            (32, 76),
            (104, 0x20000000),
            (108, 0),
            (108, 0x7FC00000),
            (112, 0),
            (112, fx.SIZE_AGE),
            (116, 1),
        ]:
            bad = loop.copy()
            struct.pack_into("<I", bad, offset, value)
            with self.assertRaises(ValueError):
                fx.read_size_samples(bad, 0, 8)

    def test_paint_tables(self):
        def packet(channels, samples, timing=b""):
            desc = 16 + channels * 4
            data = bytearray(desc + 40)
            struct.pack_into("<I", data, 12, desc - 12)
            offset = 36 + len(samples) * 4 if timing else 0
            struct.pack_into(
                "<9I",
                data,
                desc + 4,
                offset,
                len(samples) // channels,
                channels,
                channels,
                channels,
                12,
                len(samples),
                8,
                1 if channels == 1 else 0x10101,
            )
            return data + struct.pack("<%df" % len(samples), *samples) + timing

        fade = packet(1, [0, 0.25, 2])
        rgb = packet(3, [1, 0, 0, 0, 0.5, 1], struct.pack("<If", 0x20000000, 1))
        paint = {3: fx.read_paint_samples(rgb, 0, 3), 4: fx.read_paint_samples(fade, 0, 4)}
        expected = struct.pack("<HBB3fHBB6f", 8, 3, 128, 0, 0.25, 2, 9, 2, 255, 1, 0, 0, 0, 0.5, 1)
        self.assertEqual(fx.encode_paint(4, {}, paint), expected)
        with self.assertRaises(ValueError):
            fx.encode_paint(4, {4: []}, paint)
        blank = bytearray(64)
        struct.pack_into("<I", blank, 12, 16)
        self.assertIsNone(fx.read_paint_samples(blank, 0, 3))
        for raw, slot in [
            (fade[:-1], 4),
            (rgb[:-1], 3),
            (packet(1, [1, -1]), 4),
            (packet(1, [0, float("nan")]), 4),
            (packet(3, [0] * 387), 3),
            (packet(1, [0, 1], struct.pack("<If", 0x20000000, 1)), 4),
        ]:
            with self.assertRaises(ValueError):
                fx.read_paint_samples(raw, 0, slot)
        for phase in (0, 1):
            track = packet(3, [1] * 9, struct.pack("<IfII", 0x40000000, 2, 7, phase))
            self.assertEqual(fx.read_paint_samples(track, 0, 3)[:2], (3, 7 + 128 * phase))

    def test_rotation_samples(self):
        # Starting at zero, advance by the row at each 30 Hz tick.
        self.assertEqual(fx.rotation_samples([1, -2], fx.SIZE_AGE, 4), (fx.FRAME_RATE, [1, -1, -3, -5]))
        self.assertEqual(fx.rotation_samples([1, -1], fx.SIZE_LIFE, 4), (fx.LIFE_RATE, [1, 1.5, 1.5, 1]))
        self.assertEqual(fx.rotation_samples([0, 2], 2, 5), (fx.CYCLE_RATE, [0, 1, 1, 2, 2]))
        self.assertEqual(fx.rotation_samples([-1, 2], fx.PALETTE, 5), (fx.CHOOSE_RATE, [-1, 2]))
        self.assertEqual(fx.rotation_samples([0.25], fx.PALETTE, 5), (fx.FIXED_RATE, [0.25]))
        for values, clock, life in [([], 0, 1), ([0], 129, 5), ([math.nan], 128, 4), ([1], 0, 256), ([1], 1, 0)]:
            with self.assertRaises(ValueError):
                fx.rotation_samples(values, clock, life)

    def test_rotation_descriptor(self):
        data = bytearray(64)
        struct.pack_into("<I3f", data, 12, 16, 1, 2, -0.5)
        self.assertEqual(fx.read_rotation(data, 0, 4), (fx.FIXED_RATE, [-0.5]))
        struct.pack_into("<I", data, 32, 32)
        self.assertEqual(fx.read_rotation(data + struct.pack("<If", 0x80000000, 0), 0, 4), (fx.FIXED_RATE, [-0.5]))
        with self.assertRaises(ValueError):
            fx.read_rotation(data, 0, 4)
        data.extend(bytes(28))
        struct.pack_into("<9I", data, 32, 60, 2, 3, 3, 3, 12, 6, 8, 0x10101)
        struct.pack_into("<6f", data, 68, 6, 5, -1, 4, 3, 2)
        data.extend(struct.pack("<If", 0x20000000, 1))
        self.assertEqual(fx.read_rotation(data, 0, 4), (fx.CHOOSE_RATE, [-1.0, 2.0]))
        for pos in [12, 28, 32, 40, 48, 52, 60, 64, 76, 88, 96]:
            bad = data.copy()
            struct.pack_into("<f", bad, pos, math.nan)
            with self.assertRaises(ValueError):
                fx.read_rotation(bad, 0, 4)

    def test_rotation_record(self):
        turn = fx.rotation_samples([1, -1], 2, 4)
        record = fx.encode_rotation(4, 1.5, 0.125, turn)
        self.assertEqual(struct.unpack("<HBBff4f", record), (4, 4, 3, 1.5, 0.125, 1, 1, 2, 2))
        for angle, spread in [(math.inf, 0), (0, -1), (1, math.nan), (1, 2)]:
            with self.assertRaises(ValueError):
                fx.encode_rotation(1, angle, spread, turn)

    def test_motion_vectors(self):
        self.assertEqual((fx.MOTION.size, fx.LAUNCH.size), (16, 32))
        # Rotate the scaled vector before suppressing travel along the
        # projectile axis. The target and the field retain all three axes.
        args = ((1, 2, 3), (2, 3, 4), (0, math.pi / 2, 0))
        for role in (0, 1, 3):
            x, y, z = fx.motion_vector(*args, role)
            self.assertAlmostEqual(x, 0.12)
            self.assertAlmostEqual(y, 0.06)
            self.assertAlmostEqual(z, 0 if role == 3 else -0.02)
        for value in (math.inf, math.nan, 500000):
            with self.assertRaises(ValueError):
                fx.motion_vector((value, 0, 0), fx.ONE, fx.ZERO, 0)

    def test_launch_and_clock(self):
        # Preserve a child born before the cue. Drop expired and late ones.
        class TestBank:
            class Emitter:
                drag = 0.5
                force = (0, -5, 0)
                tracks = {}
                spin = 0
                alpha = [1.0] * 8
                sizes = [1.0] * 16
                run = fx.Node.run

            nodes = {"drop": Emitter()}
            emitters = {}

            def simulate(self, duration, seed, starts=None):
                return {"drop": [(t, 4, 120, ((100, 0, 0), fx.ZERO, fx.ZERO), -123, (0, 25, 0)) for t in (-4, -2, 8)]}

        page = bytearray(131124)
        struct.pack_into("<I", page, 8, 1)
        struct.pack_into("<8HI", page, 131104, 2, 10, 0, 1, 0, 0, 0, 0, 11)
        motion = bytearray()
        payload = fx.bake_page(page, {11: TestBank()}, [], fx.collections.Counter(), bytearray(), motion)
        self.assertEqual(len(motion), 48)
        self.assertAlmostEqual(fx.MOTION.unpack_from(motion)[2], -0.05)
        self.assertEqual(fx.LAUNCH.unpack_from(motion, 16), (-2, 4, 120, -123, 0, 1, 0, 0, 0, 0.25, 0))
        self.assertEqual(payload[32:36], motion[16:20])
        self.assertEqual(payload[-2:], motion[20:22])

    def test_native_curves(self):
        # A short flash is already gone by the second legacy sample.
        data = bytearray(84)
        struct.pack_into("<II5i", data, 16, 1024, 2048, 0, 65536, 64 << 16, 0, 0)
        opacity = fx.read_curve(data, 0, 4)
        self.assertEqual(fx.sampled(opacity, 0), [0.0] * 8)
        struct.pack_into("<II15f", data, 16, 0, 65536, *range(15))
        size = fx.read_curve(data, 0, 8)
        color = fx.read_curve(data, 0, 3)
        raw = fx.encode_curves({3: color, 4: opacity, 8: size})
        self.assertEqual(len(raw), 148)
        self.assertEqual(struct.unpack_from("<I", raw)[0], 7)
        self.assertEqual(struct.unpack_from("<7f", raw, 4), (1 / 64, 1 / 32, 0, 1, 64, 0, 0))
        self.assertEqual(struct.unpack_from("<12f", raw, 32), (0, 1, 0, 3, 6, 9, 12, 1, 4, 7, 10, 13))
        self.assertEqual(struct.unpack_from("<5f", raw, 128), (2, 5, 8, 11, 14))
        self.assertEqual(fx.encode_curves({}), bytes(148))

    def test_invalid_curves(self):
        data = bytearray(84)
        for start, end in [(65537, 65537), (1, 0)]:
            struct.pack_into("<II", data, 16, start, end)
            with self.assertRaises(ValueError):
                fx.read_curve(data, 0, 4)
        for bad in (math.nan, math.inf, -1025):
            struct.pack_into("<2If", data, 16, 0, 0, bad)
            with self.assertRaises(ValueError):
                fx.read_curve(data, 0, 3)

    def test_bursts_and_window(self):
        data = bytearray(260)
        struct.pack_into("<ffIfIII", data, 192, 2.5, 0, 3, 0, 0, 10, 2)
        self.assertEqual(list(fx.bursts(data, 0, 40, random.Random(1))), [(2, 2), (5, 3), (8, 2), (11, 3)])
        self.assertEqual(list(fx.bursts(data, 0, 8, random.Random(1))), [(2, 2), (5, 3)])

    def test_child_clock(self):
        data = bytearray(64)
        struct.pack_into("<I", data, 24, 8)
        for kind, result in [(128, [0]), (64, [10])]:
            struct.pack_into("<I", data, 32, kind << 24)
            self.assertEqual(list(fx.child_times(data, 0, 10)), result)
        struct.pack_into("<IIII", data, 32, 16 << 24, 3, 99, 2)
        self.assertEqual(list(fx.child_times(data, 0, 10)), [3, 5, 7, 9])
        struct.pack_into("<IffI", data, 32, 32 << 24, 0.25, 0.75, 2)
        self.assertEqual(list(fx.child_times(data, 0, 12)), [3, 5, 7, 9])

    def test_ring_and_box(self):
        data = bytearray(40)
        struct.pack_into("<I4x4f2fB", data, 0, 32 << 24, 1, math.tau, 0, 0, 2, 3, 1)
        rng = random.Random(5)
        ring = [fx.volume(data, 0, i, 8, rng) for i in range(8)]
        self.assertEqual(len(set(ring)), 8)
        for x, y, z in ring:
            self.assertEqual(y, 0)
            self.assertAlmostEqual((x / 2) ** 2 + (z / 3) ** 2, 1)
        struct.pack_into("<I4x4f", data, 0, 128 << 24, 0, 2, 3, 5)
        points = [fx.volume(data, 0, i, 64, rng) for i in range(64)]
        for axis, limit in enumerate((2, 3, 5)):
            self.assertTrue(all(abs(p[axis]) <= limit for p in points))
            self.assertEqual({p[axis] < 0 for p in points}, {False, True})

    def test_field_frame(self):
        # An absolute placement followed by a battler-local placement must
        # produce one field run and one attached run, in that order.
        sequence = [(0, 50, 0, 0, 43, [2]), (0, 0, 0, 0, 45, []), (5, 50, 0, 0, 43, [3]), (5, 5, 0, 0, 47, [])]
        self.assertEqual([row[4] for row in fx.timeline_transforms(sequence)], [True, False])
        self.assertEqual((fx.RUN.size, fx.SPAWN.size), (32, 24))


if __name__ == "__main__":
    unittest.main()
