"""Source-independent GF1 timing and skinning checks. Run with NumPy installed."""

import math
import struct
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import attack_skeleton as sk


class SkeletonTest(unittest.TestCase):
    def test_full_turn(self):
        # A five-frame rotation with equal endpoint velocities must never reverse.
        speed = 30 * math.tau / 5
        samples = sk.curve([0, 5], [0, math.tau], [speed, speed])
        np.testing.assert_allclose(samples, np.linspace(0, math.tau, 11))
        with self.assertRaises(ValueError):
            sk.curve([0, 2, 2], [0, 0, 1])

    def test_gf1(self):
        # An aligned name terminator needs another word before the poses.
        data = bytearray(struct.pack("<4I", 2, 16, 88, 0))
        data.extend(bytes([2, 0, 0, 0, 1]) + b"ab\0" + bytes(4))
        for height in (3, 5):
            data.extend(struct.pack("<7f", 0, height, 0, 0, 0, 0, 1))
        data.extend(bytes(4))
        codes = [0, 0, 1, 1, 1, 6, 5, 0, 1, 1]
        data.extend(struct.pack("<HH", len(codes), 2))
        data.extend(sum(v << (3 * i) for i, v in enumerate(codes)).to_bytes(6, "little"))
        data.extend(bytes([1, 1]) + struct.pack("<4f", 0, 4, 2, 5))
        struct.pack_into("<I", data, 12, len(data))
        matrices = sk.motion(data)["ab"]
        np.testing.assert_allclose(matrices[:, 0, 3], [0, 2, 4, 3, 2])
        np.testing.assert_allclose(matrices[:, 1, 3], 8)
        for offset in (0, 8, 12, 18, 24, 88):
            broken = data.copy()
            broken[offset] ^= 128
            with self.assertRaises(ValueError):
                sk.motion(broken)

    def test_lane_and_slot(self):
        timeline = [
            (5, 20, 0, 1, 63, [42]),
            (5, 20, 0, 2, 63, [42]),
            (6, 6, 0, 2, 80, [13, 0, 1]),
            (7, 7, 0, 1, 80, [14, 0, 0]),
            (11, 11, 0, 1, 80, [15, 0, 0]),
        ]
        linked = sk.bindings(timeline)
        self.assertEqual(linked[5, 20, 42], [[(2, 14, 0), (6, 15, 0)], [(1, 13, 1)]])
        with self.assertRaises(ValueError):
            sk.bindings(timeline + [(20, 20, 0, 1, 80, [16, 0, 0])])

    def test_clock(self):
        def load(n):
            matrices = np.tile(np.eye(4), (5, 1, 1))
            matrices[:, 0, 3] = np.arange(5) + n
            return {"root": matrices}

        poses = sk.timeline_matrices(["root"], [(1, 1, 1), (4, 10, 0)], 14, load)
        np.testing.assert_array_equal(poses[:, 0, 0, 3], [1, 1, 1, 2, 3, 4, 1, 2, 10, 11, 12, 13, 14, 14])

    def test_weights(self):
        attrs = {7: np.array([[1, 0]]), 8: np.array([[0.38, 0.62]])}
        parts = [(attrs, [0, 0, 0], [4, 7], 1)]
        bones, ids, weights = sk.influences(parts)
        self.assertEqual((bones, ids), ([4, 7], bytes(3)))
        self.assertEqual(list(weights), [bytes([1, 0, 0, 0, 38, 62, 0, 0])])
        attrs[8][0, 0] = 0.12
        with self.assertRaises(ValueError):
            sk.influences(parts)

    def test_inverse_bind(self):
        root = SimpleNamespace(parent=-1, translation=(1, 2, 0), rotation=(0, 0, math.pi / 2), scale=(1, 1, 1))
        child = SimpleNamespace(parent=0, translation=(2, 0, 0), rotation=(0, 0, 0), scale=(1, 1, 1))
        inv = sk.inverse_bind([root, child])
        np.testing.assert_allclose(inv[1] @ [1, 5, 0, 1], [1, 0, 0, 1], atol=1e-7)


if __name__ == "__main__":
    unittest.main()
