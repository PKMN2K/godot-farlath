"""Synthetic command, joint and packet checks for attack attachments."""

import struct
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import attack_links as links


def attach(group, name):
    return [group, *struct.unpack("<8I", name.encode().ljust(32, b"\0")), 0, 0, 0]


def bone(name, x):
    return SimpleNamespace(name=name, parent=-1, translation=(x, 0, 0), rotation=(0, 0, 0), scale=(1, 1, 1))


class AttachmentTest(unittest.TestCase):
    def test_reused_slots(self):
        timeline = [
            (0, 9, 0, 1, 43, [15, 0, 0]),
            (0, 9, 0, 2, 43, [15, 0, 0]),
            (0, 0, 0, 2, 56, attach(4, "right")),
            (0, 0, 0, 1, 56, attach(3, "left")),
            (2, 2, 0, 1, 56, attach(0xFFFFFFFF, "")),
            (3, 9, 0, 1, 43, [15, 0, 0]),
            (3, 3, 0, 1, 56, attach(5, "again")),
        ]
        _, emitters = links.bindings(timeline)
        self.assertEqual([(e.parent, e.name, e.detach) for e in emitters[15]], [(3, "left", 2), (4, "right", 0), (5, "again", 0)])
        with self.assertRaises(ValueError):
            links.bindings([timeline[0], timeline[4]])

    def test_prefix(self):
        model = SimpleNamespace(name="wall", bones=[bone("root", 0), bone("panel_1", 1), bone("panel_2", 1)])
        instance = links.Model(2, 8, 7)
        xyz, joint = links.joint_positions(model, "panel", instance, None)
        self.assertEqual(joint, "panel_1")
        np.testing.assert_array_equal(xyz[:, 0], np.ones(12))
        model.bones[2] = bone("panel_2", 3)
        for name in ("panel", "unknown"):
            with self.assertRaises(ValueError):
                links.joint_positions(model, name, instance, None)
        self.assertEqual(links.joint_positions(model, "wall", instance, None)[1], "root")
        model.bones[1] = bone("panel", 1)
        self.assertEqual(links.joint_positions(model, "panel", instance, None)[1], "panel")

    def test_shifted_first_birth(self):
        # The second model spawns on the first one's first particle frame.
        # The emitter order is authoritative even when another start is closer.
        timeline = []
        page = bytearray(131104)
        struct.pack_into("<I", page, 8, 4)
        for n in (0, 1):
            timeline.extend([
                (n, 6, n, 0, 63, [10]),
                (n, n, n, 0, 80, [55, 0, 1]),
                (n, 6, n, 0, 43, [23]),
                (n, n, n, 0, 56, attach(n, "pivot")),
            ])
            page.extend(struct.pack("<8HI", n, 6, 0, 2, 0, 3, 1, 0, 10))
            page.extend(struct.pack("<8HI", n + 1, 6, 0, 1, 0, 0, 1, 0, 23))
        page.extend(struct.pack("<I", 17))
        model = SimpleNamespace(name="effect", bones=[bone("root", 0), bone("pivot", 0)])
        matrices = np.tile(np.eye(4), (5, 1, 1))
        matrices[:, 0, 3] = [0, 1, 2, 3, 4]
        report = []
        packet = links.bake(
            page, {"17": (6, timeline)}, lambda _: (model, np.eye(4), 1),
            lambda _: {"pivot": matrices}, lambda _: 1, "test", report,
        )
        self.assertEqual([row[5] for row in report], [0, 2])
        size, _, first, _, second, pad = struct.unpack_from("<6H", packet)
        self.assertEqual((size, first, pad), (len(packet), 12, 0))
        self.assertEqual(links.HEADER.unpack_from(packet, second), (3, 1, 2, 11, 6, 8))
        self.assertEqual(struct.unpack_from("<h", packet, first + 12)[0], 4096)
        self.assertEqual(struct.unpack_from("<h", packet, first + 24)[0], 0)

    def test_pack(self):
        record = links.encode(2, 3, 1, 5, 10, np.tile([-1, 0.5, 0.25], (8, 1)))
        self.assertEqual(len(record), 20)
        self.assertEqual(struct.unpack_from("<6H3h", record), (2, 3, 1, 5, 10, 1, -2048, 1024, 512))
        for value in (16, -17, np.inf, np.nan):
            with self.assertRaises(ValueError):
                links.encode(2, 3, 1, 5, 10, np.array([[0, value, 0]]))


if __name__ == "__main__":
    unittest.main()
