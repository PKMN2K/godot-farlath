/* SPDX-License-Identifier: MIT */
/* File offsets within a single, verified English Rev 2 module. */
SECTIONS {
 . = 0xd78c8;
 .text : {init.o(.text) native.o(.text*) *(.rodata*)}
 /DISCARD/ : { *(.ARM.ex*) *(.comment*) }
}
var = 0x712c8;
set = 0x6b278;
pokemon = 0x59658;
weather = 0x507a0;
effect = 0x6f920;
queue = 0x6d4ec;
stat = 0x7a594;
status = 0x735fc;
has = 0x75a14;
flag = 0x51394;
mul = 0x517cc;
ratio = 0x51c3c;
raw_stat = 0x7a51c;
contact = 0x4a8;
hit = 0x5040c;
same_side = 0x50ef0;
reflect = 0xbba0c;
light = 0xbe708;
dead = 0x647d8;
moved = 0x51160;
category = 0x840;
terrain = 0x501f8;
remove_event = 0x51b14;
redirect = 0xc411c;
read_field = 0x4a0;
post_action = 0x20518;
perform_action = 0x1b9d8;
remaining_pp = 0x6f85c;
first = 0x51d08;
next = 0x51cb8;
message_init = 0x51c1c;
message_arg = 0x51be4;
