# SPDX-License-Identifier: MIT
"""Exercise linked ARM code against a small synthetic battle ABI. Requires Unicorn 2."""

import importlib
import struct
import sys
import unittest
from pathlib import Path

from compile_events import compile_events
from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_ARM, Uc
from unicorn.arm_const import (
    UC_ARM_REG_LR,
    UC_ARM_REG_PC,
    UC_ARM_REG_R0,
    UC_ARM_REG_R1,
    UC_ARM_REG_R2,
    UC_ARM_REG_R3,
    UC_ARM_REG_R4,
    UC_ARM_REG_R5,
    UC_ARM_REG_R6,
    UC_ARM_REG_SP,
)

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
builder = importlib.import_module("regular_moves")

REGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3]
BASE = 0x100000
END = 0x300000
RECORD = 0x210000
CTX = RECORD + 28
SIDES = 0x250000


def mon(slot):
    return 0x220000 + slot * 0x400


class Callbacks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        blob = builder.verified(compile_events(), builder.EVENT_SHA256, "callbacks")
        cls.payload, cls.finish, cls.events = builder.parse_events(blob)

    def setUp(self):
        self.cpu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        self.cpu.mem_map(BASE, 0x210000)
        self.cpu.mem_write(BASE + builder.NATIVE_START, self.payload)
        self.cpu.hook_add(UC_HOOK_CODE, self.stub)
        self.variables = {2: 0, 3: 0, 4: 12, 5: 1, 6: 12, 18: 33, 22: 13, 49: 75}
        self.stats = {13: 40, 14: 101, 1: 6, 8: 90, 10: 80, 11: 120, 12: 35, 17: 1}
        self.abilities = {}
        self.categories = {}
        self.positions = {0: 0, 1: 1, 12: 3, 13: 4}
        self.redirected = []
        self.cpu.mem_write(0x200004, struct.pack("<II", 0x201000, 0x202000))
        self.responses = {0x507A0: 4, 0x501F8: 1, 0x735FC: 4, 0x4A8: 1, 0x51160: 1, 0x6F85C: 3, 0x4A0: 0}
        self.responses.update({0x5086C: 0, 0x4F94C: 0, 0x4F834: 0, 0x840: 1})
        self.responses.update({0x51290: 0, 0x512B4: 0, 0x78478: 1})
        self.actions = []
        self.called = []
        self.parameters = []
        self.modifiers = []
        self.items = {}
        self.responses[0x258A0] = 1
        self.cpu.mem_write(mon(0) + 0x100, bytes([9, 9]))
        self.cpu.mem_write(mon(12) + 0x100, bytes([10, 10]))
        for slot in (0, 12):
            self.cpu.mem_write(mon(slot) + 260, bytes([6] * 7))

    def stub(self, uc, address, size, unused):
        addr = address - BASE
        if builder.NATIVE_START <= addr < builder.NATIVE_START + len(self.payload):
            return
        a, b, c, d = [uc.reg_read(r) for r in REGS]
        self.called.append(addr)
        result = 0
        if addr == 0x712C8:
            result = self.variables.get(a, 0)
        elif addr == 0x6B278:
            self.variables[a] = b
        elif addr == 0x517CC:
            self.modifiers.append((a, b))
        elif addr == 0x7923C:
            self.assertEqual((a, b), (0x201000, 0x202000))
            self.enumerated = c
            if self.foes:
                uc.mem_write(d, bytes(self.foes))
            result = len(self.foes)
        elif addr == 0x792FC:
            self.assertEqual((a, b), (0x201000, 0x202000))
            result = self.positions.get(c, 10)
        elif addr == 0xC411C:
            self.redirected.append(c)
        elif addr == 0x59658:
            self.assertLess(b, 24)
            result = mon(b)
        elif addr == 0x840:
            result = self.categories.get(a, self.responses[addr])
        elif addr == 0x7A594:
            result = self.abilities.get(a, self.stats[b]) if b == 17 else self.stats[b]
        elif addr == 0x7A51C:
            self.assertEqual(b, 12)
            result = 40 if a == mon(0) else 100
        elif addr == 0x75A14:
            result = int(b in uc.mem_read(a + 256, 2))
        elif addr == 0x50784:
            result = a * 8 + 2
        elif addr == 0x51C3C:
            result = self.stats[14] // b
        elif addr == 0x50EF0:
            result = int((a < 12) == (b < 12))
        elif addr == 0x6F920:
            result = 0x240000 + 256 * len(self.actions)
            self.parameters.append((b, c))
        elif addr == 0x6D4EC:
            self.actions.append(bytes(uc.mem_read(b, 48)))
        elif addr == 0xB5960:
            index = 17 * a + b
            slot = SIDES + index * 16
            if int.from_bytes(uc.mem_read(slot, 4), "little") == 0:
                result = 0x260000 + index * 128
                uc.mem_write(result, bytes(128))
                uc.mem_write(slot, struct.pack("<4I", result, c, 0, 1))
        elif addr == 0x51D08:
            result = self.items.get(b, 0) if a == 5 else RECORD
        elif addr == 0x1B9D8:
            self.assertEqual(d, self.stats[12])
            self.command = (b, int.from_bytes(uc.mem_read(c, 4), "little"))
        elif addr == 0x5040C and c == 0:
            uc.mem_write(d, bytes([33, 0, 0, 0, 0, 12, 0, 0]))
            result = 1
        elif addr == 0x4A0 and b == 27:
            result = getattr(self, "aim", 0)
        elif addr in self.responses:
            result = self.responses[addr]
        elif addr not in (0x51C1C, 0x51BE4, 0x647D8, 0x51B14, 0x51CB8, 0x20518, 0x5040C):
            raise AssertionError(hex(addr))
        uc.reg_write(REGS[0], result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def execute(self, addr, *args):
        for reg, value in zip(REGS, args):
            self.cpu.reg_write(reg, value)
        self.cpu.reg_write(UC_ARM_REG_SP, 0x2F0000)
        self.cpu.reg_write(UC_ARM_REG_LR, END)
        self.cpu.emu_start(BASE + addr, END, count=1500)
        self.assertEqual(self.cpu.reg_read(UC_ARM_REG_PC), END)
        self.assertEqual(self.cpu.reg_read(UC_ARM_REG_SP), 0x2F0000)

    def event(self, move, kind):
        self.execute(self.events[move][kind], RECORD, 0x200000, 0, CTX)

    def test_trainer_target(self):
        self.cpu.mem_write(0x200000, struct.pack("<III", 0x201000, 0, 0x202000))
        self.cpu.mem_write(0x201010, struct.pack("<I", 0x204000))
        self.positions = {12: 1, 13: 3, 14: 5, 0: 0, 1: 2, 2: 4}
        self.categories[270] = 0
        self.responses[0x4A8] = 0

        def select(chosen, move=33, actor=12, style=2, aim=0):
            self.enumerated = None
            self.aim = aim
            self.cpu.mem_write(0x204001, bytes([style]))
            self.cpu.mem_write(mon(actor) + 25, bytes([actor]))
            self.execute(builder.NATIVE_START + 0x410, 0x200000, move, chosen, mon(actor))
            return self.cpu.reg_read(REGS[0])

        self.foes = [2, 1]
        self.assertEqual(select(4), 4)
        self.assertEqual(select(3), 2)
        self.assertEqual(self.enumerated, 0x101)
        self.assertEqual(select(0), 2)
        self.assertEqual(select(5, aim=3), 2)
        self.foes = [1, 0]
        self.assertEqual(select(3, style=1), 2)
        self.assertEqual(select(0, style=1), 0)
        self.foes = [0, 1, 2]
        self.responses[0x4A8] = 1
        self.assertEqual(select(0, 332), 0)
        self.assertEqual(self.enumerated, 0x601)
        self.foes = [13, 14]
        self.assertEqual(select(2, actor=0), 3)
        self.foes = [12, 13, 255]
        self.assertEqual(select(3), 10)
        self.foes = []
        self.assertEqual(select(3), 10)
        for kwargs in (
            dict(style=0),
            dict(style=4),
            dict(move=0),
            dict(move=270),
            dict(move=676),
            dict(aim=8),
            dict(aim=10),
        ):
            self.assertEqual(select(3, **kwargs), 3)
            self.assertIsNone(self.enumerated)

    def test_climate_and_veil(self):
        self.event(659, 153)
        self.assertEqual(self.variables[54], 2730)
        self.event(694, 173)
        self.assertEqual(self.actions, [])
        self.responses[0x507A0] = 3
        self.event(659, 153)
        self.assertEqual(self.variables[54], 2048)
        self.event(694, 173)
        self.assertEqual(self.parameters, [(25, 0), (25, 0)])
        self.assertEqual([(a[4], a[8], a[12]) for a in self.actions], [(0, 42, 0), (1, 42, 0)])
        self.event(666, 153)
        self.assertEqual(self.variables[54], 2730)

    def test_screen_overlap(self):
        self.cpu.mem_write(BASE + 0xB5A98, struct.pack("<I", SIDES))
        self.responses[0x507A0] = 3
        self.event(694, 173)

        def cast(kind, veil, turns=5, side=0):
            self.cpu.mem_write(0x270000, self.actions[kind] if veil else bytes(48))
            self.cpu.reg_write(UC_ARM_REG_R5, 0x270000)
            self.execute(builder.NATIVE_START + 0x120, side, kind, turns * 8 + 2)
            return self.cpu.reg_read(UC_ARM_REG_R0)

        def tick(turns):
            self.cpu.mem_write(SIDES + 8, struct.pack("<I", turns))

        def read_record(event):
            return struct.unpack("<II", self.cpu.mem_read(event + 32, 8))

        normal = cast(0, False, 8)
        self.assertTrue(normal)
        tick(1)
        self.assertEqual(cast(0, True), normal)
        self.assertEqual(read_record(normal), (7, 5))
        self.assertEqual(self.cpu.mem_read(SIDES + 4, 1)[0], 58)
        self.assertEqual(cast(0, True), 0)
        self.assertEqual(cast(0, False), 0)
        second = cast(1, True)
        self.assertEqual(read_record(second), (0, 5))
        self.assertEqual(cast(1, False, 8), second)
        self.assertEqual(read_record(second), (8, 5))
        tick(5)
        self.assertEqual(cast(0, True), normal)
        self.assertEqual(read_record(normal), (2, 5))
        self.assertEqual(self.cpu.mem_read(SIDES + 4, 1)[0], 42)
        self.assertNotEqual(cast(0, True, 5, 1), normal)
        self.cpu.mem_write(SIDES, bytes(16))
        self.assertTrue(cast(0, True))
        self.assertEqual(read_record(normal), (0, 5))

    def test_health(self):
        self.event(720, 140)
        self.event(685, 172)
        self.event(668, 172)
        self.assertEqual(self.parameters, [(6, 0), (10, 0), (4, 0), (13, 0), (4, 0)])
        self.assertEqual([self.actions[i][4] for i in (0, 1, 2, 4)], [51, 4, 50, 61])
        self.assertEqual(self.actions[3][23], 255)
        self.stats[1] = 0
        self.responses[0x735FC] = 0
        self.event(668, 172)
        self.event(685, 172)
        self.assertEqual(len(self.actions), 5)
        self.event(676, 46)
        self.assertEqual(len(self.actions), 5)
        self.variables[4] = 1
        self.event(676, 46)
        self.assertEqual(self.actions[-1][6], 1)
        self.assertEqual(self.variables[65], 1)

    def test_strength_sap_drain(self):
        self.stats[8] = 30
        self.responses[0x4F834] = 296
        self.event(668, 172)
        self.assertEqual(self.parameters[-1], (4, 0))
        self.assertEqual(self.actions[-1][4], 39)
        self.abilities[mon(12)] = 64
        self.event(668, 172)
        self.assertEqual(self.parameters[-1], (6, 0))
        self.assertEqual(self.actions[-1][4:7], bytes([39, 0, 0]))
        self.abilities[mon(0)] = 98
        self.event(668, 172)
        self.assertEqual(self.parameters[-1], (13, 0))
        self.assertEqual(len(self.actions), 5)

    def test_terrain_branches(self):
        for offset, old, new, value in (
            (0xA0, 0xBAB70, 0xBABB4, 13),
            (0xC0, 0xBFE6C, 0xBFF50, 94),
            (0xE0, 0xC47AC, 0xC47F4, 1),
        ):
            for field in range(6):
                self.cpu.reg_write(UC_ARM_REG_R0, field)
                self.cpu.reg_write(UC_ARM_REG_R4, 99)
                end = BASE + (new if field == 4 else old)
                self.cpu.emu_start(BASE + builder.NATIVE_START + offset, end, count=8)
                self.assertEqual(self.cpu.reg_read(UC_ARM_REG_PC), end)
                self.assertEqual(self.cpu.reg_read(UC_ARM_REG_R4), value if field == 4 else 99)
                if field == 4 and offset == 0xE0:
                    self.assertEqual(self.cpu.reg_read(UC_ARM_REG_R5), 5)
        for item, turns in ((0, 5), (879, 8)):
            self.responses[0x4F834] = item
            self.cpu.reg_write(UC_ARM_REG_R6, 0x200000)
            self.execute(builder.NATIVE_START + 0x100)
            self.assertEqual(self.cpu.reg_read(UC_ARM_REG_R0), turns * 8 + 2)

    def test_conditions(self):
        self.variables[4] = 0
        self.variables[3] = 12
        self.event(661, 177)
        self.responses[0x4A8] = 0
        self.event(661, 177)
        self.responses[0x4A8] = 1
        self.cpu.mem_write(CTX + 24, bytes([1]))
        self.event(690, 83)
        self.variables[3] = 0
        self.event(664, 140)
        self.event(687, 140)
        self.assertEqual([e[4] for e in self.actions], [5, 4, 4, 16])
        self.responses[0x51160] = 0
        self.event(687, 140)
        self.assertEqual(len(self.actions), 4)

    def test_types_and_category(self):
        self.event(686, 40)
        self.assertEqual(self.variables[22], 9)
        for item in range(904, 921):
            self.cpu.mem_write(mon(0) + 18, struct.pack("<H", item))
            self.event(718, 40)
            self.assertEqual(self.variables[22], item - 903)
        self.event(722, 40)
        self.assertEqual(self.variables[27], 1)
        self.stats[8] = self.stats[10]
        self.variables[27] = 2
        self.event(722, 40)
        self.assertEqual(self.variables[27], 2)
        self.event(682, 31)
        self.assertNotIn(35, self.variables)
        self.event(682, 140)
        self.assertEqual(self.actions[-1][4] & 31, 18)
        self.cpu.mem_write(mon(0) + 256, bytes([10, 10]))
        self.event(682, 31)
        self.assertEqual(self.variables[35], 31)

    def test_stats(self):
        self.event(683, 172)
        self.assertEqual([(e[12], e[14], e[15]) for e in self.actions], [(40, 12, 16), (100, 0, 16)])
        self.cpu.mem_write(mon(12) + 260, bytes([8, 4, 7]))
        self.event(712, 60)
        self.assertEqual(self.actions[-2][5:8], bytes([8, 6, 7]))
        self.assertEqual(self.actions[-1][5:8], bytes([6, 4, 6]))
        self.event(707, 60)
        self.assertEqual(self.variables[49], 75)
        self.cpu.mem_write(mon(0) + 0x160, bytes([1]))
        self.event(707, 60)
        self.assertEqual(self.variables[49], 150)

    def test_photon_category(self):
        for attack, special, defense in ((50, 40, 100), (49, 50, 10), (80, 80, 10)):
            self.stats.update({8: attack, 10: special, 11: defense})
            self.variables[27] = 2
            self.event(722, 40)
            self.assertEqual(self.variables[27], 1 if attack > special else 2)

    def test_spectral_thief_ability_and_limits(self):
        # The native stage fields use six for neutral. Only positive deltas
        # transfer, including when the thief is already at a limit.
        source = bytes([10, 1, 6, 12, 0, 9, 3])
        target = bytes([8, 8, 5, 7, 11, 6, 9])
        for ability, multiplier in ((1, 1), (86, 2), (126, -1)):
            self.actions.clear()
            self.abilities.update({mon(0): ability, mon(12): 29})
            self.cpu.mem_write(mon(0) + 260, source)
            self.cpu.mem_write(mon(12) + 260, target)
            self.event(712, 60)
            expect = bytes(min(12, max(0, a + max(0, b - 6) * multiplier)) for a, b in zip(source, target))
            self.assertEqual(len(self.actions), 2)
            self.assertEqual(self.actions[0][4:12], bytes([0]) + expect)
            self.assertEqual(self.actions[1][4:12], bytes([12, 6, 6, 5, 6, 6, 6, 6]))

    def test_spectral_thief_no_boosts(self):
        self.cpu.mem_write(mon(12) + 260, bytes([0, 6, 2, 5, 6, 6, 6]))
        self.event(712, 60)
        self.assertEqual(self.actions, [])

    def test_spotlight_after_withdrawal(self):
        # Ally 1 draws the first Roar. It is still healthy on the bench.
        self.variables.update({6: 1, 18: 671})
        self.event(671, 172)
        self.variables.update({3: 12, 4: 0, 18: 46})
        self.event(671, 43)
        self.assertEqual(self.redirected, [1])
        # Reserve 2 takes its place. Neither should draw the next Roar.
        self.positions.pop(1)
        self.positions[2] = 1
        self.variables.update({3: 13, 4: 0})
        self.event(671, 43)
        self.assertEqual(self.redirected, [1])
        self.assertEqual(self.variables[4], 0)
        self.positions[1] = 1
        self.positions.pop(2)
        self.event(671, 43)
        self.assertEqual(self.redirected, [1])
        self.variables[2] = 31
        self.event(671, 127)
        self.assertEqual(self.called.count(0x51B14), 1)

    def test_spotlight_field_positions(self):
        self.variables[6] = 13
        for pos in range(11):
            self.positions[13] = pos
            self.event(671, 172)
            self.redirected.clear()
            self.event(671, 43)
            self.assertEqual(self.redirected, [13] if pos < 6 else [], pos)
        self.positions[13] = 4
        self.event(671, 172)
        self.responses[0x647D8] = 1
        self.event(671, 43)
        self.assertEqual(self.redirected, [])

    def test_retained_events(self):
        self.event(673, 172)
        self.event(673, 59)
        self.assertEqual(self.variables[45], 3)
        self.variables[2] = 31
        self.event(673, 127)
        self.assertNotIn(0x51B14, self.called)
        self.event(673, 127)
        self.assertTrue(0x51B14 in self.called)
        self.event(671, 172)
        self.event(671, 43)
        self.assertTrue(0xC411C in self.called)
        self.event(675, 140)
        self.variables[2] = 12
        self.event(675, 31)
        self.assertEqual(self.variables[35], 31)
        self.event(678, 170)
        self.event(678, 61)
        self.assertEqual(self.modifiers, [(50, 6144)])
        self.responses[0x4A0] = 1
        self.event(678, 46)
        self.assertEqual(self.variables[65], 1)

    def test_terrain_and_replacement(self):
        self.event(678, 170)
        self.assertEqual(self.parameters, [(28, 0)])
        self.assertEqual(self.actions[0][4:6], bytes([10, 4]))
        self.assertEqual(self.actions[0][8], 42)
        self.responses[0x501F8] = 4
        self.event(678, 170)
        self.assertEqual(len(self.actions), 1)
        self.responses[0x501F8] = 3
        self.responses[0x4F834] = 879
        self.event(678, 170)
        self.assertEqual(self.actions[-1][8], 66)
        self.assertEqual(len(self.actions), 2)

    def test_terrain_grounding_and_priority(self):
        self.responses[0x4A0] = 1
        for query in (0x5086C, 0x4F94C):
            self.responses[query] = 1
            self.event(678, 46)
            self.event(678, 61)
            self.assertNotIn(65, self.variables)
            self.assertEqual(self.modifiers, [])
            self.responses[query] = 0
        self.variables[4] = 1
        self.event(678, 46)
        self.assertNotIn(65, self.variables)
        self.variables[4] = 12
        self.responses[0x4A0] = 0
        self.event(678, 46)
        self.assertNotIn(65, self.variables)
        self.stats[17] = 158
        self.responses[0x840] = 0
        self.event(678, 46)
        self.assertEqual(self.variables.pop(65), 1)
        self.stats[17] = 177
        self.variables[22] = 2
        self.event(678, 46)
        self.assertNotIn(65, self.variables)
        self.stats[13] = 101
        self.event(678, 46)
        self.assertEqual(self.variables[65], 1)

    def test_prankster_called_attacks(self):
        self.stats[17] = 158
        self.variables[18] = 94
        self.responses[0x4A8] = 0
        self.cpu.mem_write(0x20108C, bytes([2]))
        self.cpu.mem_write(0x2010BC, struct.pack("<II", mon(1), (267 << 8) | 1))
        for selection in (118, 119, 214, 267, 274, 382, 383):
            self.categories[selection] = 0
            self.cpu.mem_write(0x2010CC, struct.pack("<II", mon(0), (selection << 8) | 1))
            self.event(678, 46)
            self.assertEqual(self.variables.pop(65, 0), 1)
            for airborne in (0x5086C, 0x4F94C):
                self.responses[airborne] = 1
                self.event(678, 46)
                self.assertNotIn(65, self.variables)
                self.responses[airborne] = 0
            self.stats[17] = 1
            self.event(678, 46)
            self.assertNotIn(65, self.variables)
            self.stats[17] = 158
        # No inheritance from an old turn, an ally, a switch or Instruct.
        self.cpu.mem_write(mon(0) + 0x162, struct.pack("<H", 267))
        self.categories[689] = 0
        for cmd in (0, (267 << 8) | 2, (689 << 8) | 1, (94 << 8) | 1):
            self.cpu.mem_write(0x2010CC, struct.pack("<II", mon(0), cmd))
            self.event(678, 46)
            self.assertNotIn(65, self.variables)
        self.cpu.mem_write(0x20108C, bytes([7]))
        self.event(678, 46)
        self.assertNotIn(65, self.variables)

    def test_order_matches_terrain(self):
        self.variables.update({18: 202, 25: 0})
        for ability, hp, flying, healing, expected in (
            (177, 101, 2, 0, 1),
            (177, 100, 2, 0, 0),
            (177, 101, 13, 0, 0),
            (205, 90, 13, 1, 3),
            (205, 90, 13, 0, 0),
        ):
            self.stats.update({17: ability, 13: hp, 14: 101})
            self.variables.update({22: flying, 25: 0})
            self.responses[0x4A8] = healing
            self.execute(builder.NATIVE_START + 0x3F0, RECORD, 0x200000, 1)
            self.assertEqual(self.variables[25], 0)
            self.execute(builder.NATIVE_START + 0x3F0, RECORD, 0x200000, 0)
            self.assertEqual(self.variables[25], expected)
            self.event(678, 46)
            self.assertEqual(self.variables.pop(65, 0), int(expected > 0))

    def test_pollen_ability_bypass(self):
        self.variables[4] = 1
        for immunity in (140, 171):
            self.abilities[mon(1)] = immunity
            for source in (1, 104, 163, 164):
                self.abilities[mon(0)] = source
                self.actions.clear()
                self.event(676, 46)
                self.assertEqual(self.variables.pop(65), 1)
                self.assertEqual(len(self.actions), int(source != 1))

    def test_priority_targets(self):
        self.stats[17] = 205
        self.variables[18] = 202
        self.event(678, 46)
        self.assertEqual(self.variables.pop(65), 1)
        self.responses[0x4A8] = 0
        self.event(678, 46)
        self.assertNotIn(65, self.variables)
        self.stats[17] = 158
        self.responses[0x840] = 0
        for self.aim in (8, 10, 11, 12):
            self.event(678, 46)
            self.assertNotIn(65, self.variables)
        self.aim = 8
        for self.variables[18] in (195, 563, 579):
            self.event(678, 46)
            self.assertEqual(self.variables.pop(65), 1)

    def test_multiple_targets(self):
        self.stats[17] = 19
        self.event(664, 140)
        self.assertEqual(self.actions, [])
        self.variables.update({5: 3, 6: 1, 7: 12, 8: 13})
        self.event(664, 140)
        self.assertEqual([a[5] for a in self.actions], [1, 12, 13])
        self.event(687, 140)
        self.assertEqual([a[15] for a in self.actions[3:]], [1, 12, 13])
        for ability in (121, 176, 197, 208, 209, 210, 211, 213, 225):
            self.stats[17] = ability
            self.event(687, 140)
        self.assertEqual(len(self.actions), 6)

    def test_pollen_puff(self):
        self.variables[4] = 1
        for ability in (140, 171):
            self.stats[17] = ability
            self.event(676, 46)
            self.assertEqual(self.actions, [])
        self.stats[17] = 1
        self.event(676, 46)
        self.assertEqual(self.actions[0][6], 1)
        self.assertEqual(self.actions[0][4], 50)

    def test_pollen_puff_heal_block(self):
        for slot in (0, 1):
            self.variables[4] = 1
            self.cpu.mem_write(mon(slot) + 0x58, bytes([42]))
            self.event(676, 46)
            self.assertEqual(self.variables.pop(65), 1)
            self.assertEqual(self.actions, [])
            self.variables[4] = 12
            self.event(676, 46)
            self.assertNotIn(65, self.variables)
            self.cpu.mem_write(mon(slot) + 0x58, bytes([0]))
        self.variables[4] = 1
        self.stats[13] = 101
        self.event(676, 46)
        self.assertEqual(self.variables.pop(65), 1)
        self.assertEqual(self.actions, [])

    def test_charge_window(self):
        self.variables.update({2: 0, 3: 12, 4: 0, 18: 690})
        self.event(690, 21)
        self.assertEqual(self.parameters, [(3, 0)])
        self.variables[18] = 252
        self.event(690, 83)
        self.assertEqual((self.actions[-1][4], self.actions[-1][15]), (4, 12))
        self.variables[71] = 1
        self.event(690, 83)
        self.variables[71] = 0
        self.responses[0x4A8] = 0
        self.event(690, 83)
        self.responses[0x4A8] = 1
        self.event(690, 3)
        self.variables[3] = 1
        self.event(690, 83)
        self.assertEqual(self.actions[-1][15], 1)
        self.variables[3] = 0
        self.event(690, 3)
        self.variables[3] = 12
        self.event(690, 83)
        self.assertEqual(len(self.actions), 3)

    def test_surge(self):
        for offset, field in enumerate((3, 4, 2, 1)):
            self.stats[17] = 226 + offset
            self.cpu.mem_write(RECORD + 56, struct.pack("<H", self.stats[17]))
            for present in range(5):
                self.responses[0x501F8] = present
                for item in (0, 879):
                    self.responses[0x4F834] = item
                    before = len(self.actions)
                    self.execute(builder.NATIVE_START + 0x240, RECORD, 0x200000, 0, CTX)
                    self.assertEqual(len(self.actions), before + int(present != field))
                    if present != field:
                        self.assertEqual(self.actions[-1][4:6], bytes([10, field]))
                        self.assertEqual(self.actions[-1][8], 66 if item else 42)
        self.stats[17] = 0
        self.responses[0x501F8] = 0
        before = len(self.actions)
        self.execute(builder.NATIVE_START + 0x240, RECORD, 0x200000, 0, CTX)
        self.assertEqual(len(self.actions), before)

    def test_competing_surges(self):
        self.abilities = {mon(0): 226, mon(12): 229}
        self.responses[0x501F8] = 0
        for active in (0, 12):
            self.variables[2] = active
            for slot in (0, 12):
                self.cpu.mem_write(RECORD + 56, struct.pack("<H", self.abilities[mon(slot)]))
                self.execute(builder.NATIVE_START + 0x240, RECORD, 0x200000, slot, CTX)
                if self.actions:
                    self.responses[0x501F8] = self.actions[-1][5]
        self.assertEqual(self.parameters, [(28, 0), (28, 12)])
        self.assertEqual([action[5] for action in self.actions], [3, 1])

    def test_terrain_items(self):
        for offset, field in enumerate((3, 4, 2, 1)):
            item = 881 + offset
            self.cpu.mem_write(RECORD + 56, struct.pack("<H", item))
            for other in range(5):
                self.responses[0x501F8] = other
                for held in (0, item):
                    self.responses[0x4F834] = held
                    for can in (0, 1):
                        self.responses[0x78478] = can
                        self.called.clear()
                        self.execute(builder.NATIVE_START + 0x244, RECORD, 0x200000, 0, CTX)
                        self.assertEqual(self.called.count(0x51290), int(bool(held and can and other == field)))
            self.execute(builder.NATIVE_START + 0x248, RECORD, 0x200000, 0, CTX)
            self.assertEqual(self.parameters[-1], (13, 0))
            self.assertEqual(self.actions[-1][4], 2 if offset in (0, 3) else 4)
            self.assertEqual(self.actions[-1][22:24], bytes([1, 1]))

    def test_terrain_change_both_sides(self):
        packet = 0x280000

        def change(kind, field):
            self.cpu.mem_write(packet + 4, bytes([kind, field]))
            self.execute(builder.NATIVE_START + 0x24C, 0x200000, packet)
            self.assertEqual(self.cpu.reg_read(UC_ARM_REG_R0), self.responses[0x258A0])

        for slot, item, speed in ((0, 881, 25), (1, 882, 35), (12, 881, 83), (13, 879, 120)):
            entry = RECORD + slot * 128
            self.items[slot] = entry
            self.cpu.mem_write(entry + 56, struct.pack("<H", item))
            self.cpu.mem_write(entry + 20, struct.pack("<I", speed))
        for kind, field in ((2, 3), (10, 0), (10, 5), (10, 1)):
            change(kind, field)
        self.responses[0x258A0] = 0
        change(10, 3)
        self.assertEqual(self.parameters, [])
        self.responses[0x258A0] = 1
        change(10, 3)
        change(10, 4)
        self.assertEqual(self.parameters, [(34, 12), (34, 0), (34, 1)])
        self.assertEqual([e[4:6] for e in self.actions], [bytes([slot, 7]) for slot in (12, 0, 1)])

    def test_instruct_forced_actions(self):
        t = mon(12)
        self.cpu.mem_write(t + 0x162, struct.pack("<H", 33))
        for off, value in ((0x80, 2), (0x84, 1), (0x16A, 16), (0x169, 8), (0x169, 32)):
            self.cpu.mem_write(t + off, bytes([value]))
            self.event(689, 172)
            self.cpu.mem_write(t + off, bytes(1))
        self.responses[0x51160] = 0
        self.cpu.mem_write(0x20108C, bytes([1]))
        for m in (117, 264, 690, 704):
            self.cpu.mem_write(0x2010BC, struct.pack("<II", t, (m << 8) | 1))
            self.event(689, 172)
        self.assertFalse(self.actions)
        self.responses[0x51160] = 1
        self.event(689, 172)
        self.assertEqual(len(self.actions), 1)

    def test_instruct_recheck(self):
        self.cpu.reg_write(UC_ARM_REG_R6, mon(0))
        self.cpu.mem_write(RECORD + 56, struct.pack("<H", 689))
        self.cpu.mem_write(mon(12) + 0x162, struct.pack("<H", 33))
        self.cpu.mem_write(mon(12) + 0x15E, bytes([3]))
        self.event(689, 172)
        saved = bytes(self.cpu.mem_read(CTX, 28))
        for pp, move in ((0, 33), (1, 34), (1, 689)):
            self.cpu.mem_write(CTX, saved)
            self.responses[0x6F85C] = pp
            self.cpu.mem_write(mon(12) + 0x162, struct.pack("<H", move))
            self.execute(self.finish, 0x200000, 689, mon(0))
            self.assertNotIn(0x1B9D8, self.called)
        self.cpu.mem_write(mon(12) + 0x162, struct.pack("<H", 33))
        # A battle slot can refer to a different party member after a switch.
        self.cpu.mem_write(CTX, saved)
        self.cpu.mem_write(CTX + 16, struct.pack("<I", mon(13)))
        self.execute(self.finish, 0x200000, 689, mon(0))
        self.assertNotIn(0x1B9D8, self.called)
        self.cpu.mem_write(CTX, saved)
        self.cpu.mem_write(mon(12) + 0x15E, bytes([1]))
        self.execute(self.finish, 0x200000, 689, mon(0))
        self.assertEqual(self.command, (mon(12), (33 << 8) | 0x31))

    def test_instruct(self):
        self.cpu.mem_write(RECORD + 56, struct.pack("<H", 689))
        for move in (
            0,
            588,
            601,
            622,
            658,
            695,
            703,
            719,
            723,
            63,
            307,
            308,
            338,
            416,
            439,
            459,
            711,
            669,
            689,
            690,
            704,
        ):
            self.cpu.mem_write(mon(12) + 0x162, struct.pack("<H", move))
            self.event(689, 172)
            self.assertNotIn(83, self.variables)
        self.assertEqual(self.actions, [])
        self.cpu.mem_write(mon(12) + 0x162, struct.pack("<H", 33))
        self.event(689, 172)
        self.cpu.reg_write(UC_ARM_REG_R6, mon(0))
        self.execute(self.finish, 0x200000, 689, mon(0))
        self.assertEqual(self.command, (mon(12), 33 * 256 + 1))
        self.assertLess(self.called.index(0x51B14), self.called.index(0x1B9D8))


if __name__ == "__main__":
    unittest.main()
