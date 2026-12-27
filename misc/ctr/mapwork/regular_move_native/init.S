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

@ Branch here from the field descriptor selector. Preserve the original
@ comparison for stock terrains. The existing literal is relocated by CRO.
.org 0x40
.global field_table
field_table:
 cmp r1,#4
 beq 1f
 cmp r1,#1
 b 0xc4ddc
1:
 mov r2,#2
 str r2,[r0]
 adr r2,dispatch
 ldr ip,=0xc4e24-0xd78c8
 ldr r0,[r2,ip]
 add r0,r0,#0x8c00
 add r0,r0,#0xc8
 bx lr
.ltorg

@ Extend Bulletproof's projectile list without replacing its other entries.
.org 0x80
.global projectile
projectile:
 cmp r0,#676
 moveq r0,#1
 bxeq lr
 adr r1,dispatch
 ldr ip,=0xad1ac-0xd78c8
 ldr r1,[r1,ip]
 b 0xad1a4
.ltorg

@ Each stock lookup has two additional values for local environments.
@ Override only the fourth terrain. Otherwise replay the displaced compare.
.org 0xa0
.global camouflage
camouflage:
 cmp r0,#4
 moveq r4,#13
 beq 0xbabb4
 cmp r0,#6
 b 0xbab70

.org 0xc0
.global nature_power
nature_power:
 cmp r0,#4
 moveq r4,#94
 beq 0xbff50
 cmp r0,#6
 b 0xbfe6c

.org 0xe0
.global secret_power
secret_power:
 cmp r0,#4
 moveq r4,#1
 moveq r5,#5
 beq 0xc47f4
 cmp r0,#1
 b 0xc47ac

@ Grassy, Misty and Electric Terrain hold the battle in r6.
.org 0x100
.global terrain_timer
terrain_timer:
 mov r0,r6
 b field_duration

@ Effect 25 still has its original packet in r5 at the side registration call.
.org 0x120
.global screen_hook
screen_hook:
 mov r3,r5
 b register_screen
.global side_slots
side_slots:
 adr r0,dispatch
 ldr r1,=0xb5a98-0xd78c8
 ldr r0,[r0,r1]
 bx lr
.ltorg

@ The move, item and ability registries are independent. For each new
@ four-ID range, pass the real ID and a shared descriptor to the original
@ registration routine. Leave ordinary searches unchanged.
.macro registry id,base,descriptor,site
 mov r4,#0
 ldr ip,=\id
 sub ip,r5,ip
 cmp ip,#3
 bhi \site+4
 ldr ip,=\descriptor-\base
 add r8,r8,ip
 b \site+16
 .ltorg
.endm
.org 0x160
.global surge_registry
surge_registry:
 cmp r5,#205
 beq triage_registry
 registry 226,0xdf308,0xe66a0,0x6d2b8
.org 0x190
 registry 881,0xdd9e8,0xe66a8,0xae6f0
.org 0x1c0
 registry 881,0xdd9e8,0xe66a8,0xb4aa8
.org 0x1f0
 registry 881,0xdd9e8,0xe66a8,0xb4b98

@ A normal descriptor returns the event count and a pointer to its rows.
.org 0x220
.global surge_descriptor
surge_descriptor:
 mov r1,#2
 str r1,[r0]
 add r0,r8,#16
 bx lr
.org 0x230
.global seed_descriptor
seed_descriptor:
 mov r1,#4
 str r1,[r0]
 add r0,r8,#24
 bx lr
.org 0x240
 b surge
 b seed_check
 b seed_boost
.global field_changed
field_changed:
 b apply_terrain

@ The two damage-stat selectors and the damage event builder pass the
@ active move in r3. Read its resolved category only for Photon Geyser.
.org 0x250
.global resolved_category
resolved_category:
 sub ip,r0,#720
 cmp ip,#2
 ldrbeq r0,[r3,#7]
 bxeq lr
 b 0x840

@ Store the category before the stock history writer copies all eight
@ bytes. Offset 7 is padding after the flag at offset 6. Leave other moves
@ unchanged. The two stock callers keep the move in fp and r5 respectively.
.org 0x264
.global record_category_fp
record_category_fp:
 mov ip,fp
 b record_category
.org 0x26c
.global record_category_r5
record_category_r5:
 mov ip,r5
record_category:
 ldrh r2,[r1]
 sub r2,r2,#720
 cmp r2,#2
 ldrbeq r2,[ip,#7]
 orreq r2,r2,#0xa0
 strbeq r2,[r1,#7]
 b 0x75c30

@ Counter and Mirror Coat filter prior hits by damage category. Preserve
@ the category at impact even if stages change before the reaction.
.org 0x28c
.global previous_category
previous_category:
 sub ip,r0,#720
 cmp ip,#2
 bne 0x840
 ldrb ip,[r5,#7]
 cmp ip,#0xa1
 moveq r0,#1
 bxeq lr
 b 0x840

@ The target menu passes the local party index in r6. Use the same
@ party accessor as Curse, and the normal opponent-only menu (aim 3).
.org 0x2b0
.global pollen_menu
pollen_menu:
 cmp r0,#676
 bne 0x4a0
 push {r4,lr}
 ldr r0,[r4,#0x14]
 ldr r1,[r0]
 ldr r1,[r1,#0x44]
 blx r1
 mov r1,r6
 bl 0x62410
 cmp r0,#0
 ldrne r0,[r0,#0x58]
 tst r0,#7
 bne pollen_foes
 b pollen_partner
pollen_foes:
 mov r0,#3
 pop {r4,pc}

@ The stock Heal Block check runs after selection and before PP use.
@ The caller keeps the chosen field position in its saved r4. Even and
@ odd positions belong to the player and opponent respectively.
.org 0x2f0
.global pollen_action
pollen_action:
 cmp r0,#676
 bne 0x4a8
 ldr r1,[sp,#0x1c]
 cmp r1,#6
 movhs r0,#0
 bxhs lr
 ldrb r0,[r4,#0x19]
 cmp r0,#12
 eorhs r1,r1,#1
 and r0,r1,#1
 eor r0,r0,#1
 bx lr

@ Let the field dispatcher play just the one new system sequence.
@ Keep the factory range check for every other system event.
.org 0x320
.global field_sequence
field_sequence:
 sub ip,r1,#1000
 cmp ip,#1
 beq 0x5c434
 cmp r1,#976
 b 0x5c414

@ Positions 0 and 2 are the local pair. Reuse the same active-position
@ lookup as the target screen. A third local lane requires individual
@ checks at resolution, so never hide an eligible third partner.
pollen_partner:
 mov r1,#4
 bl local_target
 cmp r0,#0
 bne pollen_normal
 mov r1,#0
 bl local_target
 cmp r0,#0
 ldrne r0,[r0,#0x58]
 tst r0,#7
 bne pollen_foes
 mov r1,#2
 bl local_target
 cmp r0,#0
 ldrne r0,[r0,#0x58]
 tst r0,#7
 bne pollen_foes
pollen_normal:
 mov r0,#0
 pop {r4,pc}
local_target:
 ldr r0,[r4,#0x14]
 ldr ip,[r0]
 ldr pc,[ip,#0x40]

@ Ability 205 has a single move-order callback. The original Gale Wings
@ event also enters this handler, using its stock registration.
.org 0x3c0
triage_registry:
 mov r4,#0
 ldr ip,=0xe66e0-0xdf308
 add r8,r8,ip
 b 0x6d2c8
 .ltorg
.org 0x3e0
.global triage_descriptor
triage_descriptor:
 mov r1,#1
 str r1,[r0]
 add r0,r8,#8
 bx lr
.global order_hook
order_hook:
 b priority_order
