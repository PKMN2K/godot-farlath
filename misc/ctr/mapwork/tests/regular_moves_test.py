# SPDX-License-Identifier: MIT
"""Public tests contain no extracted rows, sequences, modules or images."""

import struct
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from mapwork import regular_moves as moves


class RegularMovesTest(unittest.TestCase):
    def setUp(self):
        self.entry = struct.pack("<6H", 1, 1, 2, 5, 65535, 65535)
        header = b"CRAG" + b"\0" * 24
        self.archive = moves.rebuild(header, [self.entry] * 826)

    def test_psychic_background(self):
        template = bytearray(0x13980)
        template[128:131] = b"BCH"
        struct.pack_into("<I", template, 148, 0x3B80)
        # Alternate the two ETC modes, also exercising a texture with no alpha.
        template[0x3C00:0xB400] = (b"12345678" + bytes.fromhex("ab87cd1202688090")) * (0x7800 // 16)
        rows = [b"unchanged"] * 158
        rows[154] = moves.framed(template)
        raw = moves.rebuild(self.archive, rows)
        result = moves.members(moves.psychic_field(raw))
        self.assertEqual(result[:-1], rows)
        bg = moves.inflate_field(result[-1])
        self.assertEqual(bg[:0x3C00], template[:0x3C00])
        self.assertEqual(bg[0xB400:], template[0xB400:])
        self.assertNotEqual(bg, template)
        for i in range(0x3C00, 0xB400, 8):
            color = 0x4C00 <= i < 0x5400 or i % 16 == 8
            if color:
                self.assertEqual(bg[i : i + 4], template[i : i + 4])
                self.assertEqual(bg[i + 4], template[i + 4] & 0xFD)
            else:
                self.assertEqual(bg[i : i + 8], template[i : i + 8])

    def test_field_geometry(self):
        # Only synthetic headers, public engine dimensions and sentinel colors.
        template = bytearray(0x13980)
        struct.pack_into("<4s5I", template, 0, b"BG\x04\0", 128, 0x12F00, 0x13180, 0x13700, 0x13980)
        struct.pack_into("<III", template, 128 + 20, 0x3B80, 0x12480, 0x12480)
        struct.pack_into("<I", template, 128 + 52, 0x9DC)
        for cmd in (0x39C0, 0x39F0, 0x3A20):
            struct.pack_into("<I", template, 128 + cmd, 0x1800)
        for i, cmd in enumerate((0x30C0, 0x3280, 0x3440, 0x35F0, 0x37A0)):
            ref = ((39 if i == 1 else 40) << 25) | ((cmd - 0x2240) // 4)
            struct.pack_into("<I", template, 128 + 0x12480 + 4 * i, ref)
        for i in range(8):
            struct.pack_into("<f", template, 0x13180 + 0x254 + 60 * i, 600)
        field = bytearray(84844)
        struct.pack_into("<4sIII", field, 0, b"PTF1", 750, 6, 7)
        field[17024:21120] = b"x" * 4096
        rows = [b"original"] * 158
        rows[154] = moves.framed(template)
        raw = moves.rebuild(b"CRAG" + bytes(24), rows)
        result = moves.members(moves.psychic_field(raw, field))
        self.assertEqual(result[:-1], rows)
        bg = moves.inflate_field(result[-1])
        self.assertEqual(moves.word(bg, 20), len(bg))
        self.assertEqual(bg[0x3C00:0x4C00], field[17024:21120])
        self.assertEqual(moves.word(bg, 128 + 0x3288), 1680)
        self.assertEqual(moves.word(bg, 128 + 0x3448), 900)
        for bad in (field[:-4], bytearray(len(field))):
            with self.assertRaises(ValueError):
                moves.psychic_field(raw, bad)
        struct.pack_into("<H", field, 29312 + 261 * 40, 261)
        with self.assertRaises(ValueError):
            moves.psychic_field(raw, field)

    def test_psychic_transition(self):
        rows = {113: bytearray(530), 1001: bytearray(312)}
        struct.pack_into("<I", rows[113], 458, 5)
        struct.pack_into("<I", rows[1001], 134, 2131)
        seq = moves.psychic_sequence(rows)
        self.assertEqual(moves.word(seq, 164), 2131)
        self.assertEqual(moves.word(seq, 320), 6)
        self.assertEqual(moves.word(rows[113], 458), 5)
        struct.pack_into("<I", rows[1001], 134, 0)
        with self.assertRaises(ValueError):
            moves.psychic_sequence(rows)

    def test_all_regular_ids(self):
        self.assertEqual(len(moves.IDS), 54)
        self.assertTrue(set(moves.EVENTS) <= set(moves.IDS))
        for number in range(622, 729):
            option = [f"252:5:{number}"]
            if number not in moves.IDS:
                with self.assertRaises(ValueError):
                    moves.learnset(self.archive, option)
                continue
            changed = moves.members(moves.learnset(self.archive, option))
            new = self.entry[:-4] + struct.pack("<HH", number, 5) + self.entry[-4:]
            self.assertEqual(changed.pop(252), new)
            self.assertEqual(changed, [self.entry] * 825)

    def test_reject_conflicts_and_bad_inputs(self):
        for bad in ("0:1:659", "826:5:710", "1:0:663", "1:101:663", "1:5:719", "1:1:669", "1:1"):
            with self.assertRaises(ValueError):
                moves.learnset(self.archive, ["1:5:669", bad])
        with self.assertRaises(ValueError):
            moves.members(self.archive[:-4])
        with self.assertRaises(ValueError):
            moves.battle_module(bytes(1024), {}, b"")
        with TemporaryDirectory() as temp:
            root = Path(temp)
            with self.assertRaises(ValueError):
                moves.build(root / "missing", root, root, [])

    def test_particle_channels(self):
        packet = bytearray(158)
        for offset, opcode in ((16, 43), (42, 47), (80, 52)):
            struct.pack_into("<IIHHH", packet, offset, 55, 60, 10, 0, opcode)
        struct.pack_into("<IIHHH", packet, 106, 55, 59, 10, 0, 52)
        struct.pack_into("<IIHHH", packet, 132, 55, 60, 2, 0, 52)
        fixed = moves.reuse_channels(packet, (16,))
        self.assertEqual([i for i in range(len(packet)) if fixed[i] != packet[i]], [24, 50, 88, 114])
        self.assertEqual([fixed[i] for i in (24, 50, 88, 114)], [0, 0, 0, 0])
        with self.assertRaises(ValueError):
            moves.reuse_channels(fixed, (16,))

    def test_patch_scope(self):
        patch = moves.code_patch()
        self.assertEqual(patch[:5], b"PATCH")
        self.assertEqual(patch[-3:], b"EOF")
        self.assertEqual(len(patch), 53)
        offsets = set()
        for pos in range(5, 50, 9):
            offsets.add(int.from_bytes(patch[pos : pos + 3], "big"))
            self.assertEqual(patch[pos + 3 : pos + 9], b"\0\4" + struct.pack("<I", 723))
        self.assertEqual(len(offsets), 5)
        self.assertTrue(all(x % 4 == 0 and 0 <= x < 0x479604 for x in offsets))

    def test_terrain_assignments(self):
        rows = [bytes([i % 256]) * 80 for i in range(826)]
        raw = moves.rebuild(b"CRAG" + bytes(24), rows + [b"".join(rows)])
        result = moves.members(moves.terrain_slots(raw, ["255:1:226", "255:3:229"], ["255:1:882", "825:3:879"]))
        self.assertEqual(result[-1], b"".join(result[:-1]))
        self.assertEqual(result[255][24:27], bytes([226, 255, 229]))
        self.assertEqual(struct.unpack_from("<H", result[255], 12)[0], 882)
        self.assertEqual(struct.unpack_from("<H", result[825], 16)[0], 879)
        self.assertEqual(result[:255], rows[:255])
        self.assertEqual(result[256:825], rows[256:825])
        for bad in ("826:1:226", "1:0:228", "0:2:229", "1:3:230"):
            with self.assertRaises(ValueError):
                moves.terrain_slots(raw, [bad], [])
        for bad_items in (["255:1:880"], ["2:2:881", "2:2:882"]):
            with self.assertRaises(ValueError):
                moves.terrain_slots(raw, [], bad_items)

    def test_terrain_items(self):
        original = [bytes([i % 256]) * 36 for i in range(776)]
        data = moves.rebuild(b"CRAG" + bytes(24), original)
        expanded = moves.members(moves.terrain_items(data))
        self.assertEqual(expanded[:776], original)
        self.assertEqual(len(expanded), 885)
        self.assertEqual([i for i in range(776, 885) if any(expanded[i])], [879, 881, 882, 883, 884])
        with self.assertRaises(ValueError):
            moves.terrain_items(moves.rebuild(data, original[:-1]))

    def test_damage_traps_share_thousand_waves(self):
        for move in (662, 677):
            self.assertEqual(moves.EVENTS[move], 615)

    def test_extension_descriptor_boundaries(self):
        code = bytes(32)
        descriptor = struct.pack("<HHI", 659, 153, moves.NATIVE_START + 4)

        def blob(row, count=1):
            return struct.pack("<4sIII", b"KCE1", len(code), moves.NATIVE_START, count) + code + row

        self.assertEqual(moves.parse_events(blob(descriptor))[2], {659: {153: moves.NATIVE_START + 4}})
        for move, event, address in (
            (695, 1, 0x200),
            (660, 1, 0x200),
            (659, 0, 0x200),
            (659, 40, 0x201),
            (659, 40, moves.NATIVE_START + len(code)),
        ):
            with self.assertRaises(ValueError):
                moves.parse_events(blob(struct.pack("<HHI", move, event, address)))
        with self.assertRaises(ValueError):
            moves.parse_events(blob(descriptor * 2, 2))
        with self.assertRaises(ValueError):
            moves.parse_events(blob(descriptor)[:-1])
        with self.assertRaises(ValueError):
            moves.link_events(bytearray(10), blob(descriptor), 0)

    def test_texture_quantization(self):
        pixels = bytes(range(256)) + bytes((0, 17, 34, 255))
        packed = moves.rgba4(pixels)
        self.assertEqual(packed[-2:], bytes((0x10, 0xF2)))
        self.assertEqual(len(packed) * 2, len(pixels))
        for j, value in enumerate(pixels):
            nibble = (packed[j // 2] >> (4 * (j % 2))) & 15
            self.assertLessEqual(abs(17 * nibble - value), 8)
        with self.assertRaises(ValueError):
            moves.rgba4(b"abc")
        with self.assertRaises(ValueError):
            moves.compact_core_model(b"BCH\0" + bytes(100))

    def test_reuse_finished_model_channels(self):
        packet = bytearray(1700)
        offsets = iter(moves.MODEL_CUES[1031][1])
        expected = bytearray(packet)
        events = (
            (27, 63, (63, 80, 67, 73, 73)),
            (32, 68, (63, 80, 67, 73, 73)),
            (50, 101, (63, 67, 73, 73)),
            (70, 101, (63, 80, 67, 73)),
            (100, 124, (63, 80, 67, 73)),
        )
        for group, (start, end, commands) in enumerate(events):
            for cmd in commands:
                p = next(offsets)
                span = end if cmd == 63 else start
                for data, slot in ((packet, group), (expected, group % 4)):
                    struct.pack_into("<IIHHHI", data, p, start, span, slot, 0, cmd, 500 + group)
        self.assertEqual(moves.fit_models(packet, 1031), expected)
        for p, frame in ((414 + 4, 100), (670 + 4, 64), (1386, 63)):
            bad = bytearray(packet)
            struct.pack_into("<I", bad, p, frame)
            with self.assertRaises(ValueError):
                moves.fit_models(bad, 1031)

    def test_core_charge_to_impact(self):
        events = (
            (22, 181, 1055, (63, 67, 73)),
            (110, 180, 1056, (63, 80, 67, 73)),
            (165, 181, 1053, (63, 80, 67, 73)),
            (180, 268, 1054, (63, 67, 73)),
            (180, 268, 1058, (63, 80, 67, 73)),
            (180, 230, 1057, (63, 80, 67, 73, 73)),
        )
        offsets = iter(moves.MODEL_CUES[1010][1])
        packet = bytearray(1700)
        expected = bytearray(packet)
        for group, (start, end, model, commands) in enumerate(events):
            for cmd in commands:
                p = next(offsets)
                last = end if cmd == 63 else start
                stop = 179 if group < 2 and cmd == 63 else last
                struct.pack_into("<IIHHHI", packet, p, start, last, group, 0, cmd, model)
                struct.pack_into("<IIHHHI", expected, p, start, stop, group % 4, 0, cmd, model)
        self.assertEqual(moves.fit_models(packet, 1010), expected)
        for p in (218, 524, 1342):
            bad = bytearray(packet)
            struct.pack_into("<I", bad, p, 179)
            with self.assertRaises(ValueError):
                moves.fit_models(bad, 1010)

    def test_head_surface_mask(self):
        raw = 9600
        model = bytearray(1129332)
        model[:4] = b"BCH\0"
        struct.pack_into("<II", model, 16, 4096, raw)
        struct.pack_into("<HH", model, 4096, 256, 128)
        model[raw : raw + 4] = bytes((0, 145, 30, 12))
        end = raw + 256 * 128 * 4
        result = moves.mind_blown_surface(model)
        self.assertEqual(result[:raw], model[:raw])
        self.assertEqual(result[raw:end:4], bytes([255]) * (256 * 128))
        for channel in (1, 2, 3):
            self.assertEqual(result[raw + channel : end : 4], model[raw + channel : end : 4])
        self.assertEqual(result[end:], model[end:])
        model[4096 + 24] = 4
        with self.assertRaises(ValueError):
            moves.mind_blown_surface(model)

    def test_mind_blown_head_variant(self):
        packet = bytearray(838)
        for i, offset in enumerate(moves.MODEL_CUES[1041][1]):
            group, cue = divmod(i, 3)
            cmd = (63, 67, 73)[cue]
            resource = 1084 + group if cmd == 63 else 1
            struct.pack_into("<IIHHHI", packet, offset, 26, 46 if cue == 0 else 26, group, 0, cmd, resource)
        normal = moves.fit_models(packet, 1041)
        shiny = moves.fit_models(packet, 1042)
        self.assertEqual(len(normal), 736)
        self.assertEqual(moves.word(normal, 270), 1084)
        self.assertEqual(moves.word(shiny, 270), 1085)
        self.assertEqual(normal[:270] + normal[274:], shiny[:270] + shiny[274:])
        self.assertEqual(shiny[358:], packet[460:])

    def test_model_groups_and_command_guards(self):
        lengths = {63: 38, 67: 38, 73: 26, 80: 26}
        packet = bytearray(838)
        for i, offset in enumerate(moves.MODEL_CUES[1041][1]):
            struct.pack_into("<HHH", packet, offset + 8, i // 3, 0, (63, 67, 73)[i % 3])
        reduced = moves.fit_models(packet, 1041)
        self.assertEqual(len(reduced), len(packet) - sum(lengths[cmd] for cmd in (63, 67, 73)))
        self.assertEqual(reduced, packet[:358] + packet[460:])
        for pos in (366, 370):
            bad = bytearray(packet)
            bad[pos] = 0xFF
            with self.assertRaises(ValueError):
                moves.fit_models(bad, 1041)
        with self.assertRaises(ValueError):
            moves.fit_models(packet[:-400], 1041)

    def test_battle_text_extension(self):
        original = struct.pack("<HHIIIIIHH4s", 1, 1, 16, 0, 16, 16, 12, 2, 9, b"abcd")
        extra = struct.pack("<HHIHH4s", 1, 1, 0, 2, 0, b"efgh")
        out = moves.extend_messages(original, extra)
        self.assertEqual(struct.unpack_from("<HHIII", out), (1, 2, 28, 0, 16))
        self.assertEqual(struct.unpack_from("<IHHIHH", out, 20), (20, 2, 9, 24, 2, 0))
        self.assertEqual(out[36:], b"abcdefgh")
        for bad in (extra[:-1], extra[1:], bytes(8)):
            with self.assertRaises(ValueError):
                moves.extend_messages(original, bad)
