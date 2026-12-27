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
extern uint terrain(Battle), airborne(Battle, uint), hidden_turn(Battle, uint), duration(uint), held(Battle, uint);
extern u8 *effect(Battle, uint, uint);
extern void queue(Battle, u8 *);
#define HANDLER(name) void name(void *record, Battle b, uint user)
#define H(p, n) (*(u16 *)((p) + (n)))
// Event variable 2 selects the acting slot in preflight and type events.
// During damage and status processing 3 is the user and 4 is the current target.
// Variables 5 and 6..11 describe the affected battlers after target selection.
// HP uses fields 13 and 14. Stats 8..12 are ordered Atk, Def, SpA, SpD, Spe.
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
	uint x = raw_stat(a, 12), y = raw_stat(t, 12);
	u8 *e = effect(b, 16, user);
	H(e, 12) = x;
	e[14] = target;
	e[15] |= 16;
	queue(b, e);
	e = effect(b, 16, user);
	H(e, 12) = y;
	e[14] = user;
	e[15] |= 16;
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
		if (target < 24 && status(pokemon(b, target)) == 4 && (var(5) > 1 || stat(pokemon(b, target), 17) != 19)) {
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
	// The engine processes the stage change (including Contrary and
	// Hyper Cutter). Drain uses Attack sampled before that change.
	if (held(b, user) == 296) {
		attack = attack * 13 / 10;
	}
	if (stat(p, 17) == 64) {
		if (stat(pokemon(b, user), 17) != 98) {
			e = effect(b, 6, user);
			H(e, 4) = attack;
			e[6] = user;
			e[7] &= ~1;
			queue(b, e);
		}
	} else {
		heal(b, user, user, attack);
	}
}
HANDLER(bunker) {
	if (var(4) == user && contact(var(18), 0) && var(3) < 24) {
		ail(b, user, var(3), 5);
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
	// Effect 14 assigns absolute stages. Apply the thief's active ability
	// to the incoming boosts only. The target loses all positive stages.
	uint ability = stat(a, 17);
	int multiplier = ability == 86 ? 2 : (ability == 126 ? -1 : 1);
	u8 *e = effect(b, 14, user);
	e[4] = user;
	for (int i = 0; i < 7; i++) {
		int gain = t[260 + i] > 6 ? t[260 + i] - 6 : 0;
		int v = a[260 + i] + gain * multiplier;
		e[5 + i] = v < 0 ? 0 : (v > 12 ? 12 : v);
	}
	queue(b, e);
	e = effect(b, 14, user);
	e[4] = target;
	for (int i = 0; i < 7; i++) {
		e[5 + i] = t[260 + i] < 6 ? t[260 + i] : 6;
	}
	queue(b, e);
}
// Store independent end times for Veil and each ordinary screen. Let the
// original screen handler apply the stronger of the two only once. The
// side slot owns the event, so switching cannot reset a timer. Removing a
// screen (e.g. Psychic Fangs) discards both end times with the event.
typedef struct {
	uint *record;
	uint timer, elapsed, count;
} SideSlot;
extern SideSlot *side_slots(void);
extern uint *add_side(uint, uint, uint);
#define VEIL_TAG 0x4b4356
uint *register_screen(uint side, uint kind, uint timer, u8 *packet) {
	if (kind > 1 || side > 1 || (timer & 7) != 2) {
		return add_side(side, kind, timer);
	}
	SideSlot *slot = side_slots() + 17 * side + kind;
	uint is_veil = (*(uint *)(packet + 12) >> 8) == VEIL_TAG;
	uint turns = (timer >> 3) & 63;
	if (!slot->record) {
		uint *event = add_side(side, kind, timer);
		if (is_veil && event) {
			event[7] = VEIL_TAG;
			event[8] = 0;
			event[9] = turns;
		}
		return event;
	}
	// Scratch words 0..2 are free on the two stock damage callbacks.
	// Word 6 stores the original side duration.
	uint *event = slot->record;
	if (event[7] != VEIL_TAG) {
		if (!is_veil) {
			return add_side(side, kind, timer);
		}
		event[7] = VEIL_TAG;
		event[8] = (slot->timer >> 3) & 63;
		event[9] = 0;
	}
	if (event[8 + is_veil] > slot->elapsed) {
		return 0;
	}
	for (uint i = 8; i <= 9; i++) {
		event[i] = event[i] > slot->elapsed ? event[i] - slot->elapsed : 0;
	}
	event[8 + is_veil] = turns;
	slot->elapsed = 0;
	slot->timer = duration(event[8] > event[9] ? event[8] : event[9]);
	event[13] = slot->timer;
	return event;
}
extern void message_init(u8 *, uint, uint), message_arg(u8 *, uint);
HANDLER(veil) {
	if (var(3) != user || weather(b) != 3) {
		return;
	}
	uint side = user >= 12;
	for (uint kind = 0; kind < 2; kind++) {
		u8 *e = effect(b, 25, user);
		e[4] = kind;
		*(uint *)(e + 8) = duration(5);
		// Effect 25 reads only the low byte at offset 12 for the side.
		*(uint *)(e + 12) = side | (VEIL_TAG << 8);
		message_init(e + 16, 1, kind ? 134 : 130);
		message_arg(e + 16, side);
		queue(b, e);
	}
}
#define EXT(name) void name(void *record, Battle b, uint user, uint *ctx)
extern void remove_event(void *), redirect(void *, Battle, uint, uint *);

// A retained event also needs a queued battle action. Otherwise the
// engine can skip its animation even when the callback takes effect.
static void announce(Battle b, uint user, uint label, uint subject) {
	u8 *e = effect(b, 3, user);
	message_init(e + 4, 2, label);
	message_arg(e + 4, subject);
	queue(b, e);
}
// The turn picker registers event 21 before the first attack. Retain the
// record until this user's action starts, or turn cleanup if interrupted.
EXT(beak_ready) {
	if (var(2) == user && var(18) == 690) {
		ctx[2] = 1;
		ctx[6] = 1;
		announce(b, user, 1262, user);
	}
}
EXT(beak_contact) {
	uint source = var(3);
	if (ctx[6] && var(4) == user && source < 24 && source != user && !var(71) && contact(var(18), 0)) {
		ail(b, user, source, 4);
	}
}
EXT(beak_end) {
	if (var(3) == user) {
		ctx[6] = 0;
		ctx[2] = 0;
	}
}
// Select the Gen 7 terrain using the native Grassy, Misty, Electric and
// Psychic field IDs. Ability IDs 226..229 and seed IDs 881..884 share order.
static uint terrain_id(uint index) {
	return index == 0 ? 3 : index == 1 ? 4
			: index == 2			   ? 2
									   : 1;
}
HANDLER(surge) {
	uint id = H((u8 *)record, 0x38);
	if (id < 226 || id > 229 || user >= 24 || var(2) != user) {
		return;
	}
	uint field = terrain_id(id - 226);
	Mon p = pokemon(b, user);
	if (terrain(b) == field || !p || dead(p) || stat(p, 17) != id) {
		return;
	}
	u8 *e = effect(b, 28, user);
	e[4] = 10;
	e[5] = field;
	*(uint *)(e + 8) = duration(held(b, user) == 879 ? 8 : 5);
	if (field == 4) {
		message_init(e + 12, 2, 1253);
		message_arg(e + 12, user);
	} else {
		message_init(e + 12, 1, 203 + field * 2);
	}
	queue(b, e);
}
extern void mark_item(void *), use_item(Battle, uint, uint);
extern uint can_change(Mon, uint, int);
static uint seed_stat(uint id) {
	return id == 881 || id == 884 ? 2 : 4;
}
// Ask the item engine to consume the seed. It owns item loss, Unburden
// and the subsequent activation event (123), including during a switch.
HANDLER(seed_check) {
	uint id = H((u8 *)record, 0x38);
	if (user >= 24 || var(2) != user || id < 881 || id > 884 || terrain(b) != terrain_id(id - 881) || held(b, user) != id) {
		return;
	}
	Mon p = pokemon(b, user);
	if (!p || dead(p) || !can_change(p, seed_stat(id), stat(p, 17) == 126 ? -1 : 1)) {
		return;
	}
	mark_item(record);
	use_item(b, 0, user);
}
HANDLER(seed_boost) {
	uint id = H((u8 *)record, 0x38);
	if (var(2) != user || id < 881 || id > 884) {
		return;
	}
	u8 *e = effect(b, 13, user);
	e[4] = seed_stat(id);
	e[12] = user;
	e[22] = 1;
	e[23] = 1;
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
// A party ID can still resolve to a healthy battler after a switch.
// Ask the same position resolver as native targeting. Only 0..5 are on
// the field. Keep the timer alive so the normal end-turn cleanup runs.
extern uint field_position(void *, void *, uint);
EXT(spot_redirect) {
	uint target = ctx[1];
	if (!ctx[6] || target >= 24) {
		return;
	}
	void **battle = b;
	if (field_position(battle[1], battle[2], target) >= 6 || dead(pokemon(b, target))) {
		ctx[1] = 24;
		return;
	}
	redirect(record, b, target, ctx);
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
// Use the actual terrain slot. Native effect 28 with field 10 replaces the
// previous terrain, owns the timer and registers the field callbacks once.
uint field_duration(Battle b) {
	return duration(held(b, var(3)) == 879 ? 8 : 5);
}
EXT(psychic) {
	if (var(3) != user || terrain(b) == 4) {
		return;
	}
	u8 *e = effect(b, 28, user);
	e[4] = 10;
	e[5] = 4;
	*(uint *)(e + 8) = field_duration(b);
	message_init(e + 12, 2, 1253);
	message_arg(e + 12, user);
	queue(b, e);
}
// The same two queries used by Grassy, Misty and Electric Terrain include
// Gravity, Ingrain, Smack Down, suppressed abilities and airborne turns.
static int affected(Battle b, uint slot) {
	return slot < 24 && !airborne(b, slot) && !hidden_turn(b, slot);
}
EXT(psychic_power) {
	if (var(22) == 13 && affected(b, var(3))) {
		mul(50, 6144);
	}
}
HANDLER(flower) {
	if (var(3) == user && terrain(b) == 1) {
		set(54, 2730);
	}
}
static int fixed_ability(uint ability) {
	switch (ability) {
		case 121:
		case 176:
		case 197:
		case 208:
		case 209:
		case 210:
		case 211:
		case 213:
		case 225:
			return 1;
		default:
			return 0;
	}
}
HANDLER(core) {
	if (var(3) != user) {
		return;
	}
	for (uint k = 0; k < var(5) && k < 6; k++) {
		uint t = var(6 + k);
		if (t < 24 && moved(pokemon(b, t), 1) && !dead(pokemon(b, t)) && !fixed_ability(stat(pokemon(b, t), 17))) {
			ail(b, user, t, 16);
		}
	}
}
// Volatile 15 is Heal Block. The low three bits hold its active state.
static int heal_blocked(Mon p) {
	return (*(uint *)(p + 0x1c + 4 * 15) & 7) != 0;
}
HANDLER(puff) {
	if (var(3) != user || var(4) >= 24) {
		return;
	}
	uint t = var(4);
	if (same_side(t, user)) {
		Mon recipient = pokemon(b, t);
		// Never allow the damage path to run for a partner.
		set(65, 1);
		uint ability = stat(recipient, 17);
		uint attacker = stat(pokemon(b, user), 17);
		if ((ability == 140 || ability == 171) && attacker != 104 && attacker != 163 && attacker != 164) {
			return;
		}
		if (!heal_blocked(pokemon(b, user)) && !heal_blocked(recipient)) {
			heal(b, user, t, ratio(recipient, 2));
		}
	}
}
extern uint read_field(uint, uint);
extern uint living_targets(void *layout, void *roster, uint filter, u8 *slots);

// Correct only AI choices of single-target damage. The native resolver
// returns party slots, while commands store field positions. In triples
// the two sides occupy alternating positions, even after a wing shifts.
uint trainer_target(void **plan, uint move, uint selected, Mon actor) {
	u8 *layout = plan[0];
	void *roster = plan[2];
	uint format = (*(u8 **)(layout + 16))[1];
	if ((format != 1 && format != 2) || !move || move == 676 || !category(move)) {
		return selected;
	}
	uint aim = read_field(move, 27);
	if (aim != 0 && aim != 3) {
		return selected;
	}
	uint source = field_position(layout, roster, actor[25]);
	if (source >= 6) {
		return selected;
	}
	// Native filters 1 and 6 enumerate only live opposing positions,
	// respectively within normal reach or anywhere for long-range moves.
	uint filter = format == 2 && contact(move, 11) ? 6 : 1;
	u8 slots[12];
	uint count = living_targets(layout, roster, source | (filter << 8), slots);
	uint fallback = 10;
	for (uint i = 0; i < count && i < 3; i++) {
		if (slots[i] >= 24) {
			continue;
		}
		uint pos = field_position(layout, roster, slots[i]);
		if (pos >= 6 || !((source ^ pos) & 1)) {
			continue;
		}
		if (pos == selected) {
			return selected;
		}
		if (fallback == 10 || pos / 2 == 1) {
			fallback = pos;
		}
	}
	// With no opponent in range leave the engine its empty-target sentinel.
	// Replacements and attention effects are still resolved on execution.
	return fallback;
}
HANDLER(photon) {
	if (var(2) != user) {
		return;
	}
	Mon p = pokemon(b, user);
	if (stat(p, 8) > stat(p, 10)) {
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
// Gen 7 applies the same healing flag and full-HP check to the action
// queue and to Psychic Terrain. The stock Prankster callback still
// supplies its own turn-order boost.
static int added_priority(Battle b, uint user, uint move) {
	Mon p = pokemon(b, user);
	uint ability = stat(p, 17);
	if (ability == 205 && contact(move, 12)) {
		return 3;
	}
	if (ability == 177 && var(22) == 2 && stat(p, 13) == stat(p, 14)) {
		return 1;
	}
	return 0;
}
HANDLER(priority_order) {
	if (user < 24 && var(3) == user) {
		int boost = added_priority(b, user, var(18));
		if (boost) {
			set(25, var(25) + boost);
		}
	}
}
// A move selector can resolve to a different move before the terrain
// event. Use the attacker's command, never the previous turn's move alone.
static uint selected_move(Battle b, Mon user) {
	u8 *order = (u8 *)b + 0x10bc;
	uint count = *((u8 *)b + 0x108c);
	if (count > 6) {
		return ~0u;
	}
	for (uint i = 0; i < count; i++, order += 16) {
		if (*(Mon *)order == user && (order[4] & 15) == 1) {
			return order[5] | (order[6] << 8);
		}
	}
	return 0;
}
static uint terrain_action(Battle b, Mon actor, uint resolved) {
	uint move = selected_move(b, actor);
	switch (move) {
		case 118: // Metronome
		case 119: // Mirror Move
		case 214: // Sleep Talk
		case 267: // Nature Power
		case 274: // Assist
		case 382: // Me First
		case 383: // Copycat
			return move;
		default:
			return resolved;
	}
}
EXT(psychic_guard) {
	if (var(3) >= 24 || var(4) >= 24 || same_side(var(3), var(4))) {
		return;
	}
	uint m = var(18);
	// Side and field effects bypass the individual protection check.
	uint aim = read_field(m, 27);
	if (aim == 10 || aim == 11 || aim == 12 || (aim == 8 && m != 195 && m != 563 && m != 579)) {
		return;
	}
	Mon actor = pokemon(b, var(3));
	m = terrain_action(b, actor, m);
	int priority = (signed char)read_field(m, 6);
	uint ability = stat(actor, 17);
	if (ability == 158 && category(m) == 0) {
		priority++;
	}
	priority += added_priority(b, var(3), m);
	if (priority > 0 && affected(b, var(4))) {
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
static int preselected(Battle b, Mon t) {
	// Reuse the turn picker list (pointer, packed command, 8 bytes
	// of ordering data). The list still includes completed actions.
	if (moved(t, 1)) {
		return 0;
	}
	uint move = selected_move(b, t);
	return move == ~0u || move == 117 || move == 264 || move == 690 || move == 704;
}
static uint repeat_move(Battle b, Mon t) {
	// Native forced-action slots 25 and 26 cover multi-turn attacks.
	// The airborne and recharge flags also prohibit a second command.
	if (!t || dead(t) || (t[0x80] & 7) || (t[0x84] & 7) || (t[0x16a] & 0x10) || (t[0x169] & 0x78) || preselected(b, t)) {
		return 0;
	}
	uint m = H(t, 0x162);
	if (!m || m > 722 || (m >= 622 && m <= 658) || (m >= 695 && m <= 703) || m == 719 || !remaining_pp(t, m)) {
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
		case 588:
		case 601:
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
	Mon target = pokemon(b, t);
	uint repeat = repeat_move(b, target);
	if (!repeat) {
		return;
	}
	ctx[6] = 1;
	ctx[1] = 1 + t;
	ctx[2] = repeat;
	ctx[3] = target[0x15e] & 15;
	ctx[4] = (uint)target;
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
		uint *state = (uint *)(r + 0x1c);
		uint id = state[1] - 1;
		uint original = state[2], position = state[3];
		Mon recipient = (Mon)state[4];
		remove_event(r);
		if (id >= 24 || id == actor[25]) {
			return;
		}
		Mon target = pokemon(b, id);
		if (!target || target != recipient) {
			return;
		}
		uint m = repeat_move(b, target);
		if (!m || m != original) {
			return;
		}
		// The command addresses a position. Let the engine resolve
		// replacements, absent foes and redirection at execution time.
		uint command = 1 | (position << 4) | (m << 8);
		perform_action(b, target, &command, stat(target, 12), (signed char)read_field(m, 6));
		return;
	}
}
extern uint apply_field(Battle, u8 *);
// The stock per-action item check only visits the acting battler. Ask
// every matching active holder to recheck its item on a field change,
// in native event order. Effect 34 schedules a normal event 156 check.
uint apply_terrain(Battle b, u8 *packet) {
	uint field = packet[5];
	uint is_terrain = packet[4] == 10;
	uint result = apply_field(b, packet);
	if (!result || !is_terrain || field < 1 || field > 4) {
		return result;
	}
	uint slots[6], order[6], count = 0;
	for (uint slot = 0; slot < 24 && count < 6; slot++) {
		u8 *entry = first(5, slot);
		if (!entry) {
			continue;
		}
		uint id = H(entry, 0x38);
		if (id < 881 || id > 884 || terrain_id(id - 881) != field) {
			continue;
		}
		uint speed = *(uint *)(entry + 0x14);
		uint pos = count++;
		while (pos > 0 && order[pos - 1] < speed) {
			order[pos] = order[pos - 1];
			slots[pos] = slots[pos - 1];
			pos--;
		}
		order[pos] = speed;
		slots[pos] = slot;
	}
	for (uint i = 0; i < count; i++) {
		u8 *e = effect(b, 34, slots[i]);
		e[4] = slots[i];
		e[5] = 7;
		queue(b, e);
	}
	return result;
}
