"""Synthetic checks for the private attack-bank converter. No art required."""

import math
import random
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import attack_particles as fx


class ParticleTest(unittest.TestCase):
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
