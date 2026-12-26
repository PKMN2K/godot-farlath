/**************************************************************************/
/*  native.c                                                              */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

// SPDX-License-Identifier: MIT
// Event callbacks for the English Rev 2 battle module. All calls are module-relative.
// A move event receives the event record, battle, owner slot and persistent scratch.
// The engine owns each queued effect and applies it after the event returns.
extern unsigned raw_stat(unsigned char *, unsigned);
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int uint;
typedef u8 *Mon;
typedef void *Battle;
extern uint var(uint);
extern void set(uint, uint), mul(uint, uint);
extern Mon pokemon(Battle, uint);
extern uint weather(Battle), stat(Mon, uint), status(Mon), has(Mon, uint), flag(Mon, uint), ratio(Mon, uint);
extern u8 *effect(Battle, uint, uint);
extern void queue(Battle, u8 *);
#define HANDLER(name) void name(void *record, Battle b, uint user)
#define H(p, n) (*(u16 *)((p) + (n)))
// Event variable 2 selects the acting slot in preflight and type events.
// During damage and status processing 3 is the user and 4 is the current target.
// Variables 5 and 6..11 describe the affected battlers after target selection.
// HP uses fields 13 and 14. Stats 8..12 are ordered Atk, Def, Spe, SpA, SpD.
HANDLER(shore) {
	if (var(3) == user) {
		set(0x36, weather(b) == 4 ? 2730 : 2048);
	}
}
HANDLER(dance) {
	if (var(2) == user) {
		Mon p = pokemon(b, user);
		if (p && p[0x100] < 18) {
			set(0x16, p[0x100]);
		}
	}
}
HANDLER(memory) {
	if (var(2) == user) {
		Mon p = pokemon(b, user);
		if (p) {
			uint item = H(p, 0x12);
			if (item >= 904 && item <= 920) {
				set(0x16, item - 903);
			}
		}
	}
}
// Effect 16 writes the selected raw stat without copying either stage.
HANDLER(speed) {
	if (var(3) != user) {
		return;
	}
	uint target = var(6);
	if (target == user || target > 23) {
		return;
	}
	Mon a = pokemon(b, user), t = pokemon(b, target);
	uint x = raw_stat(a, 10), y = raw_stat(t, 10);
	u8 *e = effect(b, 16, user);
	H(e, 8) = x;
	e[14] = target;
	e[15] |= 4;
	queue(b, e);
	e = effect(b, 16, user);
	H(e, 8) = y;
	e[14] = user;
	e[15] |= 4;
	queue(b, e);
}
HANDLER(blown) {
	if (var(3) != user) {
		return;
	}
	Mon a = pokemon(b, user);
	u8 *e = effect(b, 6, user);
	H(e, 4) = (stat(a, 14) + 1) >> 1;
	e[6] = user;
	e[7] &= ~1;
	queue(b, e);
}
extern uint contact(uint, uint), hit(Mon, uint, uint, u8 *), same_side(uint, uint), dead(Mon), moved(Mon, uint), category(uint);
extern void reflect(void *, Battle, uint, void *), light(void *, Battle, uint, void *);
static void clear(Battle b, uint source, uint target, uint condition) {
	u8 *e = effect(b, 10, source);
	e[4] = condition;
	e[5] = target;
	e[17] = 1;
	queue(b, e);
}
static void heal(Battle b, uint source, uint target, uint amount) {
	Mon p = pokemon(b, target);
	uint missing = stat(p, 14) - stat(p, 13);
	if (!missing || dead(p)) {
		return;
	}
	u8 *e = effect(b, 4, source);
	H(e, 4) = amount < missing ? amount : missing;
	e[6] = target;
	queue(b, e);
}
static void ail(Battle b, uint source, uint target, uint condition) {
	u8 *e = effect(b, 11, source);
	H(e, 4) = condition;
	*(uint *)(e + 8) = 1;
	e[15] = target;
	queue(b, e);
}
HANDLER(aria) {
	if (var(3) != user) {
		return;
	}
	for (uint n = 0; n < var(5) && n < 6; n++) {
		uint target = var(6 + n);
		if (target < 24 && status(pokemon(b, target)) == 4) {
			clear(b, user, target, 4);
		}
	}
}
HANDLER(purify) {
	if (var(3) != user) {
		return;
	}
	uint target = var(6);
	if (target >= 24) {
		return;
	}
	uint illness = status(pokemon(b, target));
	if (!illness) {
		return;
	}
	clear(b, user, target, illness);
	heal(b, user, user, ratio(pokemon(b, user), 2));
}
HANDLER(sap) {
	if (var(3) != user) {
		return;
	}
	uint target = var(6);
	if (target >= 24) {
		return;
	}
	Mon p = pokemon(b, target);
	if (!stat(p, 1)) {
		return;
	}
	uint attack = stat(p, 8);
	u8 *e = effect(b, 13, user);
	e[4] = 1;
	e[12] = target;
	e[22] = 1;
	e[23] = 255;
	queue(b, e);
	heal(b, user, user, attack);
}
HANDLER(bunker) {
	if (var(4) == user && contact(var(18), 0) && var(3) < 24) {
		ail(b, user, var(3), 5);
	}
}
HANDLER(beak) {
	if (var(2) != user) {
		return;
	}
	u8 h[8] __attribute__((aligned(4)));
	Mon p = pokemon(b, user);
	for (uint n = 0; n < 6 && hit(p, 0, n, h); n++) {
		uint attacker = h[5];
		if (attacker < 24 && contact(H(h, 0), 0) && !same_side(user, attacker)) {
			ail(b, user, attacker, 4);
		}
	}
}
HANDLER(require_fire) {
	if (var(2) == user && !has(pokemon(b, user), 9)) {
		set(35, 31);
	}
}
HANDLER(burn) {
	if (var(3) != user) {
		return;
	}
	Mon p = pokemon(b, user);
	uint x = p[0x100], y = p[0x101];
	if (x != 9 && y != 9) {
		return;
	}
	uint t = x != 9 ? x : y != 9 ? y
								 : 18;
	u8 *e = effect(b, 19, user);
	e[6] = user;
	H(e, 4) = 0x4800 | t | (t << 5);
	queue(b, e);
}
HANDLER(steal) {
	if (var(3) != user || var(4) >= 24) {
		return;
	}
	uint target = var(4);
	Mon a = pokemon(b, user), t = pokemon(b, target);
	int change = 0;
	for (int i = 0; i < 7; i++) {
		if (t[260 + i] > 6) {
			change++;
		}
	}
	if (!change) {
		return;
	}
	u8 *e = effect(b, 14, user);
	e[4] = user;
	for (int i = 0; i < 7; i++) {
		uint v = a[260 + i] + (t[260 + i] > 6 ? t[260 + i] - 6 : 0);
		e[5 + i] = v < 12 ? v : 12;
	}
	queue(b, e);
	e = effect(b, 14, user);
	e[4] = target;
	for (int i = 0; i < 7; i++) {
		e[5 + i] = t[260 + i] < 6 ? t[260 + i] : 6;
	}
	queue(b, e);
}
void veil(void *r, Battle b, uint user, void *ctx) {
	if (weather(b) == 3) {
		reflect(r, b, user, ctx);
		light(r, b, user, ctx);
	}
}
#define EXT(name) void name(void *record, Battle b, uint user, uint *ctx)
extern void remove_event(void *), redirect(void *, Battle, uint, uint *);
extern uint terrain(Battle);
// A retained event also needs a queued battle action. Otherwise the
// engine can skip its animation even when the callback takes effect.
extern void message_init(u8 *, uint, uint), message_arg(u8 *, uint);
static void announce(Battle b, uint user, uint label, uint subject) {
	u8 *e = effect(b, 3, user);
	message_init(e + 4, 2, label);
	message_arg(e + 4, subject);
	queue(b, e);
}
EXT(spotlight) {
	if (var(3) == user && var(6) < 24) {
		ctx[1] = var(6);
		ctx[6] = 1;
		ctx[2] = 1;
		announce(b, user, 0x29E, ctx[1]);
		set(83, 0);
	}
}
EXT(spot_redirect) {
	if (ctx[6] && ctx[1] < 24 && !dead(pokemon(b, ctx[1]))) {
		redirect(record, b, ctx[1], ctx);
	}
}
// Scratch word 6 keeps the event registered across the move cleanup.
// The end-turn broadcast uses slot 31. Individual slot notifications do not tick it.
EXT(expire) {
	if (var(2) == 31 && ctx[6] && ctx[2] && !--ctx[2]) {
		remove_event(record);
	}
}
EXT(laser) {
	if (var(3) == user) {
		ctx[6] = 1;
		ctx[2] = 2;
		announce(b, user, 1256, user);
		set(83, 0);
	}
}
EXT(critical) {
	if (ctx[6] && var(3) == user) {
		set(45, 3);
	}
}
EXT(psychic) {
	if (var(3) == user) {
		ctx[6] = 1;
		ctx[2] = 5;
		announce(b, user, 1253, user);
		set(83, 0);
	}
}
static int grounded(Mon p) {
	return !has(p, 2) && stat(p, 17) != 26;
}
EXT(psychic_power) {
	if (!ctx[6] || var(3) >= 24 || var(22) != 13) {
		return;
	}
	if (grounded(pokemon(b, var(3)))) {
		mul(50, 6144);
	}
}
HANDLER(flower) {
	if (var(3) == user && terrain(b) == 1) {
		set(54, 2730);
	}
}
HANDLER(core) {
	if (var(3) != user) {
		return;
	}
	for (uint k = 0; k < var(5) && k < 6; k++) {
		uint t = var(6 + k);
		if (t < 24 && moved(pokemon(b, t), 1) && !dead(pokemon(b, t))) {
			ail(b, user, t, 16);
		}
	}
}
HANDLER(puff) {
	if (var(3) != user || var(4) >= 24) {
		return;
	}
	uint t = var(4);
	if (same_side(t, user)) {
		set(65, 1);
		heal(b, user, t, ratio(pokemon(b, t), 2));
	}
}
extern uint read_field(uint, uint);
HANDLER(photon) {
	if (var(2) != user) {
		return;
	}
	Mon p = pokemon(b, user);
	if (stat(p, 8) > stat(p, 11)) {
		set(27, 1);
	}
}
HANDLER(tantrum) {
	if (var(3) != user) {
		return;
	}
	Mon p = pokemon(b, user);
	if (H(p, 0x160) && !H(p, 0x15c)) {
		set(49, 2 * var(49));
	}
}
EXT(quiet) {
	if (var(3) == user && var(5) > 0 && var(6) < 24) {
		ctx[1] = var(6);
		ctx[2] = 2;
		ctx[6] = 1;
	}
}
EXT(silence) {
	if (ctx[6] && ctx[1] == var(2) && contact(var(18), 8)) {
		set(35, 31);
	}
}
EXT(psychic_guard) {
	if (!ctx[6] || var(3) >= 24 || var(4) >= 24 || same_side(var(3), var(4))) {
		return;
	}
	if ((signed char)read_field(var(18), 6) > 0 && grounded(pokemon(b, var(4)))) {
		set(65, 1);
	}
}
extern uint remaining_pp(Mon, uint);
extern u8 *first(uint, uint), *next(u8 *);
extern void post_action(Battle, uint), perform_action(Battle, Mon, uint *, uint, int);
// Reject copy and random selectors, windups, charge turns and recursive orders.
// The eight recharge moves belong to WD routine 80. Check their IDs explicitly
// because the field accessor used for priority does not return the WD row.
// The action must still be equipped with PP when it executes.
static uint repeat_move(Mon t) {
	uint m = H(t, 0x162);
	if (!m || m > 722 || dead(t) || !remaining_pp(t, m)) {
		return 0;
	}
	switch (m) {
		case 13:
		case 19:
		case 63:
		case 76:
		case 91:
		case 102:
		case 117:
		case 118:
		case 119:
		case 130:
		case 143:
		case 144:
		case 165:
		case 166:
		case 214:
		case 264:
		case 267:
		case 274:
		case 291:
		case 307:
		case 308:
		case 338:
		case 340:
		case 382:
		case 383:
		case 416:
		case 439:
		case 448:
		case 459:
		case 467:
		case 507:
		case 553:
		case 554:
		case 566:
		case 669:
		case 689:
		case 690:
		case 704:
		case 711:
			return 0;
	}
	return m;
}
EXT(instruct) {
	if (var(3) != user || var(6) >= 24 || var(6) == user) {
		return;
	}
	uint t = var(6);
	if (!repeat_move(pokemon(b, t))) {
		return;
	}
	ctx[6] = 1;
	ctx[1] = 1 + t;
	announce(b, user, 1259, t);
	set(83, 0);
}
// Re-enter the normal resolver only after the first action has unwound.
// Remove the pending event before the new action can dispatch any callbacks.
void finish_instruct(Battle b, uint move, Mon actor) {
	post_action(b, move);
	for (u8 *r = first(0, actor[25]); r; r = next(r)) {
		if (H(r, 0x38) != 689) {
			continue;
		}
		uint id = *(uint *)(r + 0x20) - 1;
		remove_event(r);
		if (id >= 24 || id == actor[25]) {
			return;
		}
		Mon target = pokemon(b, id);
		if (!target) {
			return;
		}
		uint m = repeat_move(target);
		if (!m) {
			return;
		}
		uint command = 1 | ((target[0x15e] & 15) << 4) | (m << 8);
		perform_action(b, target, &command, stat(target, 10), (signed char)read_field(m, 6));
		return;
	}
}
