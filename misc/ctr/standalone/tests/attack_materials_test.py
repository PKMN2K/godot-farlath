"""Synthetic mesh material clocks, channel mappings and packet checks."""

import struct
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import attack_materials as materials
import attack_mesh as mesh


def track(target=9):
    return SimpleNamespace(target=target, material="dome", axes=[None, (0.5,), None, (1, 0.5, 0)], step=[False] * 4)


class CombinerTest(unittest.TestCase):
    def setUp(self):
        self.stages = [[0x0E230EE3, 0x160200, 1, 0xFF008040 + i, 0] for i in range(6)]
        self.surface = SimpleNamespace(
            name="dome",
            uv=(0, 1, 2, 0, 0, 0),
            wrap=(1, 3),
            tev={"stages": self.stages, "alpha": 0x61, "buffer": 0x12345678, "update": 0x800},
        )

    def test_native_words(self):
        data = mesh.combiner(self.surface)
        self.assertEqual(len(data), 104)
        self.assertEqual(struct.unpack_from("<IHH", data), (0x12345678, 0x800, 0x61))
        for i, stage in enumerate(self.stages):
            self.assertEqual(struct.unpack_from("<4I", data, 8 + 16 * i), tuple(stage[:4]))

    def test_preserve_uv_packet(self):
        args = (
            2,
            0,
            1,
            self.surface,
            SimpleNamespace(samples=3),
            SimpleNamespace(target=21, material="dome", axes=[None, (1, 0, 1)], step=[True, False]),
        )
        old = bytearray(mesh.encode(*args))
        self.assertEqual((len(old), old[7]), (28, 3))
        old[7] |= 8
        program = mesh.combiner(self.surface)
        self.assertEqual(mesh.encode(*args, program), old + program)

    def test_baked_modulation_is_applied_once(self):
        self.stages[0][:3] = [0x0E300E31, 0, 0x10001]
        self.assertEqual(mesh.combiner(self.surface), b"")
        self.stages[0][:3] = [0x03030330, 0, 0x10001]
        self.stages[1][:3] = [0x0FEF0FEF, 0, 0x10001]
        self.assertEqual(mesh.combiner(self.surface), b"")

    def test_reject_unsupported_state(self):
        for field, value in [(0, 0x40), (0, 0xF000), (1, 2), (2, 15), (4, 1)]:
            saved = self.stages[5][field]
            self.stages[5][field] = value
            with self.assertRaises(ValueError):
                mesh.combiner(self.surface)
            self.stages[5][field] = saved
        for key, value in [("alpha", 0x60), ("update", 0x200), ("stages", self.stages[:5])]:
            with patch.dict(self.surface.tev, {key: value}), self.assertRaises(ValueError):
                mesh.combiner(self.surface)


class MaterialsTest(unittest.TestCase):
    def setUp(self):
        self.base = (0.25, 1, 0, 1)
        self.surface = SimpleNamespace(
            name="dome",
            colors={9: self.base},
            tev={"stages": [[0x0E300E31, 0, 0x10001], []], "constants": 0},
        )

    def test_delayed_fade_holds_last_sample(self):
        keys = materials.colors(self.base, track(), 3, 2, 0, 7)
        self.assertEqual(keys[:2], [bytes([64, 255, 0, 255])] * 2)
        self.assertEqual(keys[2:], [bytes([64, 128, 0, a]) for a in (255, 128, 0, 0, 0)])

    def test_repeat_excludes_duplicate_last_frame(self):
        keys = materials.colors(self.base, track(), 3, 0, 1, 5)
        self.assertEqual([k[3] for k in keys], [255, 128, 255, 128, 255])
        self.assertEqual(materials.colors(self.base, None, 1, 0, 1, 5), [bytes([64, 255, 0, 255])])
        t = track()
        t.axes[-1] = (0.5,)
        keys = materials.colors(self.base, t, 1, 0, 1, 3)
        self.assertEqual(keys, [bytes([64, 128, 0, 128])] * 3)

    def test_invalid_input(self):
        for v in (-0.1, 1.1, float("nan"), float("inf")):
            with self.assertRaises(ValueError):
                materials.channel(v)
        for args in ((0, 0, 0, 3), (3, -1, 0, 3), (3, 3, 0, 3), (3, 1, 2, 3), (2, 0, 0, 3)):
            with self.assertRaises(ValueError):
                materials.colors(self.base, track(), *args)
        t = track()
        t.step[-1] = True
        with self.assertRaises(ValueError):
            materials.colors(self.base, t, 3, 0, 0, 3)

    def test_color_sources(self):
        self.assertEqual(materials.modulation(self.surface), 9)
        self.surface.tev["stages"] = [[0x03030330, 0, 0x10001], [0x0FEF0FEF, 0, 0x10001]]
        with self.assertRaises(ValueError):
            materials.modulation(self.surface)
        self.surface.tev["constants"] = 0x10
        self.assertEqual(materials.modulation(self.surface), 2)
        self.surface.tev["stages"][0][2] = 0
        self.assertEqual(materials.modulation(self.surface), 0)

    def packet(self, tracks, motions=((1, 12, 0),)):
        self.report = []
        clip = SimpleNamespace(tracks=tracks, samples=3)
        binding = (7, 2, 5, 9, 17, 0, self.surface, motions, [], [])
        with patch.object(materials, "bound_surfaces", return_value=[binding]):
            return materials.bake(None, None, lambda n: clip, None, lambda n, m: 2, "Test", self.report)

    def test_uv_and_color_share_a_clock(self):
        packet = self.packet([track(21), track()])
        self.assertEqual(materials.HEADER.unpack_from(packet), (2, 17, 5, 4, 2, 0, 4))
        self.assertEqual(list(packet[15::4]), [255, 255, 128, 0])
        self.assertEqual(self.report[0][-3:], (1, 4, 3))
        self.assertEqual(len(self.packet([track(21)])), materials.HEADER.size + 4)

    def test_unmatched_clips_and_bad_bindings(self):
        t = track()
        t.material = "other"
        self.assertEqual(self.packet([t]), b"")
        self.assertEqual(self.packet([track()], ((4, 12, 0),)), b"")
        for tracks in ([track(2)], [track(), track()]):
            with self.assertRaises(ValueError):
                self.packet(tracks)
        with self.assertRaises(ValueError):
            self.packet([track()], ((1, 12, 0), (2, 13, 0)))


if __name__ == "__main__":
    unittest.main()
