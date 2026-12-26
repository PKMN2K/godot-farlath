# SPDX-License-Identifier: MIT
"""Exercise linked ARM code against a small synthetic battle ABI. Requires Unicorn 2."""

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
    UC_ARM_REG_R6,
    UC_ARM_REG_SP,
)

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import regular_moves as builder  # noqa: E402

REGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3]
BASE = 0x100000
END = 0x300000
RECORD = 0x210000
CTX = RECORD + 28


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
        self.stats = {13: 40, 14: 101, 1: 6, 8: 90, 10: 35, 11: 80, 17: 1}
        self.responses = {0x507A0: 4, 0x501F8: 1, 0x735FC: 4, 0x4A8: 1, 0x51160: 1, 0x6F85C: 3, 0x4A0: 0}
        self.actions = []
        self.called = []
        self.parameters = []
        self.modifiers = []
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
        elif addr == 0x59658:
            self.assertLess(b, 24)
            result = mon(b)
        elif addr == 0x7A594:
            result = self.stats[b]
        elif addr == 0x7A51C:
            result = 40 if a == mon(0) else 100
        elif addr == 0x75A14:
            result = int(b in uc.mem_read(a + 256, 2))
        elif addr == 0x51C3C:
            result = self.stats[14] // b
        elif addr == 0x50EF0:
            result = int((a < 12) == (b < 12))
        elif addr == 0x6F920:
            result = 0x240000 + 256 * len(self.actions)
            self.parameters.append((b, c))
        elif addr == 0x6D4EC:
            self.actions.append(bytes(uc.mem_read(b, 48)))
        elif addr == 0x51D08:
            result = RECORD
        elif addr == 0x1B9D8:
            self.command = (b, int.from_bytes(uc.mem_read(c, 4), "little"))
        elif addr == 0x5040C and c == 0:
            uc.mem_write(d, bytes([33, 0, 0, 0, 0, 12, 0, 0]))
            result = 1
        elif addr in self.responses:
            result = self.responses[addr]
        elif addr not in (0x51C1C, 0x51BE4, 0x647D8, 0x51B14, 0x51CB8, 0x20518, 0x5040C, 0xBBA0C, 0xBE708, 0xC411C):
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

    def test_climate_and_veil(self):
        self.event(659, 153)
        self.assertEqual(self.variables[54], 2730)
        self.event(694, 173)
        self.assertNotIn(0xBBA0C, self.called)
        self.responses[0x507A0] = 3
        self.event(659, 153)
        self.assertEqual(self.variables[54], 2048)
        self.event(694, 173)
        self.assertEqual(self.called[-2:], [0xBBA0C, 0xBE708])
        self.event(666, 153)
        self.assertEqual(self.variables[54], 2730)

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

    def test_conditions(self):
        self.variables[4] = 0
        self.variables[3] = 12
        self.event(661, 177)
        self.responses[0x4A8] = 0
        self.event(661, 177)
        self.responses[0x4A8] = 1
        self.variables[3] = 0
        self.event(690, 31)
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
        self.stats[8] = self.stats[11]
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
        self.assertEqual([(e[8], e[14]) for e in self.actions], [(40, 12), (100, 0)])
        self.cpu.mem_write(mon(12) + 260, bytes([8, 4, 7]))
        self.event(712, 60)
        self.assertEqual(self.actions[-2][5:8], bytes([8, 6, 7]))
        self.assertEqual(self.actions[-1][5:8], bytes([6, 4, 6]))
        self.event(707, 60)
        self.assertEqual(self.variables[49], 75)
        self.cpu.mem_write(mon(0) + 0x160, bytes([1]))
        self.event(707, 60)
        self.assertEqual(self.variables[49], 150)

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

    def test_instruct(self):
        self.cpu.mem_write(RECORD + 56, struct.pack("<H", 689))
        for move in (63, 307, 308, 338, 416, 439, 459, 711, 669, 689, 690, 704):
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
