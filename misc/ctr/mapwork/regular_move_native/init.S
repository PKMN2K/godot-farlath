@ SPDX-License-Identifier: MIT
@ Existing indices address the retail table. Extensions use count:offset pairs.
.syntax unified
.arm
.text
.global dispatch
dispatch:
 cmp r4,#65536
 addlo r0,sl,r4,lsl #3
 blo 0x6f7fc
 uxth ip,r4
 add r0,sl,ip
 lsr r1,r4,#16
 str r1,[sp,#12]
 b 0x6f808
.global after_move
after_move:
 cmp r1,#688
 bls 0x20518
 sub ip,r1,#688
 cmp ip,#1
 bne 0x20518
 mov r2,r6
 b finish_instruct
