/**************************************************************************/
/*  arena.h                                                               */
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

#ifndef ARENA_H
#define ARENA_H

// The active positions are independent of party order. Commands refer to a
// position so switching redirects a queued attack to the incoming partner.
enum { LANES = 8,
	FOES = 3,
	TRANSFORM_BEAT = 40,
	AFTER_MOVE,
	AFTER_ROUND,
	NEXT_SEND };
enum { SELECT_ONE,
	SELF_OR_ALLY,
	ALLY_ONLY,
	ONE_FOE,
	ALL_OTHER,
	ALL_FOES,
	WHOLE_TEAM,
	SELF_ONLY,
	EVERYONE,
	RANDOM_FOE,
	WHOLE_FIELD,
	FOE_FIELD,
	OWN_FIELD,
	REACTIVE };
enum { STRIKE,
	CHANGE,
	MEDICATE,
	CAPSULE_USE,
	RUN_AWAY,
	SHIFT_CENTER,
	PASS };
typedef struct {
	int actor, kind, slot, target, priority, speed, tie;
	bool mega;
} Choice;
typedef struct {
	Partner p;
	int index, base, held, spent, gender, age, stage[8], before;
	ActivationLimits limits;
	int focus_pos, last, chosen, used, last_hit, source, received, physical, last_type, streak, guard, guard_streak, charge, charging, locked, lock_aim, turns;
	int sleep_next, confusion, perish, heal_block, encore, encore_id, disabled, disable_id, taunt, bind, embargo, levitate, telekinesis, sub, focus, stock, seed, curse, attracted, trap;
	int delayed, wish, heal, damage_later, rollout, bide, taken, rampage, uproar, charge_boost;
	int silence, laser_focus, binding_move, binding_source;
	bool shell_hit, failed;
	int old_move, old_pp, temporary, weight, carrier;
	bool done, flinch, helping, endure, destiny, grudge, root, ring, nightmare, torment, imprison, identified, grounded, minimized, curled, consumed, transformed, rage, magic_coat, snatch, powder, electrified, roost, redirect_powder, spotlight, vanished;
	int redirect;
	Partner original;
} Unit;
typedef struct {
	int spikes, toxic, web, rock, reflect, screen, veil, mist, tailwind, lucky, swamp, sea, rainbow, retaliate, pledge;
	int aurora;
	bool mega, wide, quick, crafty, mat, happy;
} TeamSide;
typedef struct {
	Unit u[LANES];
	// Future strikes follow the targeted position through switches and shifts.
	int future_move[LANES], future_source[LANES], fusion;
	struct Effect {
		int move, user, recipients;
		unsigned sequence;
	};
	// A future strike and a binding tick can both be due in every lane.
	Effect effects[2 * LANES];
	int effect_count, next_effect;
	int strike, prior_condition[LANES];
	AttackHits hits[LANES];
	TeamSide side[2];
	Choice order[LANES], plan[FOES];
	int players, foes, next, owner, actor, hit, mega_slot, mega_form, mega_enemy, total, current, dead, replace, swap, selected_move, targets[6], count;
	int trick, gravity, magic, wonder, water, mud, lock, echo, last, bonus, heal_wish[LANES], round, switch_after;
	Partner bench[6];
	int bench_held[6], bench_gender[6], initial_held[6];
	int spent_item[2][6];
	unsigned sent, used_bag;
	int last_damage_type[LANES];
	ActivationLimits memory[6];
	bool offered, horde, ion, requested, post, retreat, has_damage, echoed;
} Arena;
static Arena fight;
static Unit *unit_at(int pos) {
	return fight.u + pos;
}
static int team_of(int pos) {
	return pos >= FOES;
}
static int start_of(int side) {
	return side ? FOES : 0;
}
static int end_of(int side) {
	return side ? FOES + fight.foes : fight.players;
}
static bool alive(int i) {
	return i >= 0 && i < LANES && fight.u[i].p.hp > 0;
}
static int living(int side) {
	int n = 0;
	for (int i = start_of(side); i < end_of(side); i++) {
		n += alive(i);
	}
	return n;
}
static int choose_live(int side, bool random) {
	int pick = -1, n = 0;
	for (int i = start_of(side); i < end_of(side); i++) {
		if (alive(i)) {
			if (!random) {
				return i;
			}
			if (!roll(++n)) {
				pick = i;
			}
		}
	}
	return pick;
}
// Rank zero is screen left on both sides. A horde has no range limit.
static bool adjacent(int from, int to) {
	int a = from - start_of(team_of(from)), b = to - start_of(team_of(to));
	return fight.foes != 3 || (a - b <= 1 && b - a <= 1);
}
static bool in_range(int from, int to, const Move *m) {
	return adjacent(from, to) || (m->flags & 0x800);
}
static bool active_partner(int index) {
	for (int k = 0; k < fight.players; k++) {
		if (fight.u[k].index == index) {
			return true;
		}
	}
	return false;
}
static int reserve(int avoid) {
	for (int i = 0; i < team_size(); i++) {
		if (i != avoid && !active_partner(i) && roster.team[i].hp) {
			return i;
		}
	}
	return -1;
}
static int agent_speed(int pos) {
	Unit *a = unit_at(pos);
	return stat_value(&a->p, 5, a->stage[5]) * (fight.side[team_of(pos)].tailwind ? 2 : 1) / (fight.side[team_of(pos)].swamp ? 4 : 1);
}
static void focus_pair(int a, int b) {
	swap_defenses = fight.wonder;
	int pair[] = { a, b };
	for (int k = 0; k < 2; k++) {
		Unit *u = unit_at(pair[k]);
		duo[k] = &u->p;
		lua_side[k] = team_of(pair[k]);
		gear[k] = &u->held;
		no_items[k] = fight.magic || u->embargo;
		memcpy(stages[k], u->stage, sizeof u->stage);
	}
	party_limits[0] = unit_at(a)->limits;
	rival_limits = unit_at(b)->limits;
}
static void release_pair(int a, int b) {
	for (int k = 0; k < 2; k++) {
		Unit *u = unit_at(k ? b : a);
		if (!k || a != b) {
			memcpy(u->stage, stages[k], sizeof u->stage);
			u->limits = k ? rival_limits : party_limits[0];
		}
		swap_defenses = false;
		duo[k] = NULL;
		lua_side[k] = k;
		gear[k] = NULL;
	}
}
static bool named_ability(const Unit *u, Text name) {
	return !strcmp(ability_of(&u->p)->name, name);
}
static int effective_weather() {
	if (!battle_weather || (!arena_active && mode != BATTLE)) {
		return battle_weather;
	}
	for (int i = 0; i < (arena_active ? LANES : 2); ++i) {
		const Partner *p = arena_active ? &unit_at(i)->p : battler(i);
		if (p->hp) {
			Text ability = ability_of(p)->name;
			if (!strcmp(ability, "Air Lock") || !strcmp(ability, "Cloud Nine")) {
				return 0;
			}
		}
	}
	return battle_weather;
}
static bool active_item(const Unit *u, Text name) {
	return u->held && !u->embargo && !fight.magic && !named_ability(u, "Klutz") && items[u->held - 1].effect == HOLD && !strcmp(items[u->held - 1].name, name);
}
// Project item slots are local. Use the same English names as the ability checks.
static void spend_held(Unit *u) {
	u->spent = u->held;
	u->held = 0;
}
static void check_terrain_seed(Unit *u) {
	static const Text seeds[] = { "Electric Seed", "Grassy Seed", "Misty Seed", "Psychic Seed" };
	if (!u->p.hp || battle_terrain < 7 || battle_terrain > 10 || !active_item(u, seeds[battle_terrain - 7])) {
		return;
	}
	// Terrain Seeds work in the air. Keep the item if the stat cannot change.
	int stat = battle_terrain <= 8 ? 2 : 4;
	int delta = named_ability(u, "Contrary") ? -1 : named_ability(u, "Simple") ? 2
																			   : 1;
	int next = bound(u->stage[stat] + delta, -6, 6);
	if (next == u->stage[stat]) {
		return;
	}
	u->stage[stat] = next;
	spend_held(u);
	snprintf(detail_line, sizeof detail_line, "%.18s used %.18s.", species[u->p.id].name, items[u->spent - 1].name);
}
static void check_active_seeds() {
	for (int i = 0; i < LANES; ++i) {
		if (alive(i)) {
			check_terrain_seed(unit_at(i));
		}
	}
}
static void change_climate(int weather_kind, int terrain, int source = -1);
static void entry_terrain(int pos) {
	static const Text names[] = { "Electric Surge", "Grassy Surge", "Misty Surge", "Psychic Surge" };
	for (int i = 0; i < 4; i++) {
		if (named_ability(unit_at(pos), names[i])) {
			if (battle_terrain != 7 + i) {
				change_climate(-1, 7 + i, pos);
			}
			break;
		}
	}
}
static void arena_event(int pos, int event) {
	int other = choose_live(!team_of(pos), false);
	if (other < 0 || !alive(pos)) {
		return;
	}
	int previous = battle_terrain;
	focus_pair(pos, other);
	trigger_ability(0, event);
	release_pair(pos, other);
	// Apply held-item changes after the temporary ability pair has written back.
	if (previous != battle_terrain) {
		if (active_item(unit_at(pos), "Terrain Extender")) {
			terrain_left = 8;
		}
		check_active_seeds();
	}
	if (event == AE_ENTER) {
		entry_terrain(pos);
		check_terrain_seed(unit_at(pos));
	}
}
static int item_kind(const Unit *u) {
	return !u->held || u->embargo || fight.magic || items[u->held - 1].effect != HOLD ? 0 : items[u->held - 1].param;
}
static void save_unit(int pos) {
	Unit *u = unit_at(pos);
	if (u->index < 0 || team_of(pos)) {
		return;
	}
	Partner *p = &roster.team[u->index];
	p->hp = min2(ceiling_hp(p), u->p.hp);
	p->condition = u->p.condition;
	p->turns = u->p.turns;
	if (!u->transformed) {
		for (int k = 0; k < 4; k++) {
			if (k + 1 != u->temporary) {
				p->training.known[k] = u->p.training.known[k];
				p->pp[k] = u->p.pp[k];
			} else {
				p->pp[k] = u->old_pp;
			}
		}
	} else {
		memcpy(p->pp, u->original.pp, sizeof p->pp);
	}
	journey.partners[u->index].held = u->held;
	fight.spent_item[0][u->index] = u->spent;
	fight.memory[u->index] = u->limits;
}
static void save_team(void) {
	for (int i = 0; i < fight.players; i++) {
		save_unit(i);
	}
}
static void update_team(void) {
	for (int i = 0; i < fight.players; i++) {
		Unit *u = unit_at(i);
		if (u->index < 0) {
			continue;
		}
		Partner *p = roster.team + u->index;
		u->p.hp = p->hp;
		u->p.condition = p->condition;
		u->p.turns = p->turns;
		u->p.level = p->level;
		u->p.xp = p->xp;
		if (!u->transformed) {
			memcpy(u->p.training.ev, p->training.ev, 6);
			for (int j = 0; j < 4; j++) {
				if (j + 1 != u->temporary) {
					u->p.training.known[j] = p->training.known[j];
					u->p.pp[j] = p->pp[j];
				}
			}
		}
	}
}
static void field_unit(int i, Partner p, int index, int held) {
	Unit *u = unit_at(i);
	fight.last_damage_type[i] = -1;
	*u = (Unit){ .p = p, .index = index, .base = p.id, .held = held, .before = p.hp, .last = -1, .chosen = -1, .last_hit = -1, .source = -1, .last_type = -1, .seed = -1, .attracted = -1, .weight = species[p.id].weight, .carrier = -1, .original = p };
	u->spent = fight.spent_item[team_of(i)][index];
	if (!team_of(i)) {
		participants |= 1 << index;
		u->gender = journey.partners[index].gender;
		u->limits = fight.memory[index];
		u->limits.used[AL_ENTRY] = 0;
		if (fight.mega_slot == index) {
			u->p.base_hp = species[u->base].hp;
			u->weight = species[fight.mega_form].weight;
			u->p.id = fight.mega_form;
			u->p.slot = 0;
		}
	}
}
static int opponent_reserve(void) {
	if (trainer_id < 0) {
		return -1;
	}
	int returning = -1;
	for (int j = 0; j < trainers[trainer_id].n; j++) {
		if (fight.bench[j].hp) {
			if (!(fight.sent & (1u << j))) {
				return j;
			}
			if (returning < 0) {
				returning = j;
			}
		}
	}
	return returning;
}
static void clear_links(int pos) {
	for (int i = 0; i < LANES; i++) {
		if (fight.u[i].attracted == pos) {
			fight.u[i].attracted = -1;
		}
		if (fight.u[i].trap == pos + 1) {
			fight.u[i].trap = 0;
		}
	}
}
static void deploy_index(int i, int index) {
	Unit *u = unit_at(i);
	int delayed = u->delayed, amount = u->damage_later, wish = u->wish, heal = u->heal;
	if (alive(i)) {
		arena_event(i, AE_LEAVE);
		Partner p = u->transformed ? u->original : u->p;
		p.id = u->base;
		p.slot = u->original.slot;
		p.hp = u->p.hp;
		p.condition = u->p.condition;
		p.turns = p.condition == BAD_POISON ? 0 : u->p.turns;
		p.base_hp = p.changed_ability = 0;
		memset(p.type_override, 0, sizeof p.type_override);
		memset(p.battle_stats, 0, sizeof p.battle_stats);
		if (u->temporary) {
			p.training.known[u->temporary - 1] = u->old_move;
			p.pp[u->temporary - 1] = u->old_pp;
		}
		fight.bench[u->index] = p;
		fight.bench_held[u->index] = u->held;
		fight.spent_item[1][u->index] = u->spent;
		fight.bench_gender[u->index] = u->gender;
	}
	if (!(fight.sent & (1u << index))) {
		fight.sent |= 1u << index;
		fight.next++;
	}
	clear_links(i);
	field_unit(i, fight.bench[index], index, fight.bench_held[index]);
	u->gender = fight.bench_gender[index];
	fight.bench[index].hp = 0;
	if (fight.mega_enemy == index) {
		u->p.base_hp = species[u->base].hp;
		u->p.id = species[u->base].mega - 1;
		u->p.slot = 0;
		u->weight = species[u->p.id].weight;
	}
	u->delayed = delayed;
	u->damage_later = amount;
	u->wish = wish;
	u->heal = heal;
	if (fight.heal_wish[i]) {
		if (fight.heal_wish[i] == 270) {
			restore_partner(&u->p);
		} else {
			u->p.condition = u->p.turns = 0;
			u->p.hp = ceiling_hp(&u->p);
		}
		fight.heal_wish[i] = 0;
	}
	sight(u->base);
}
static void deploy_foe(int i) {
	int index = opponent_reserve();
	if (index >= 0) {
		deploy_index(i, index);
	}
}
static bool can_mega(int i) {
	if (!alive(i) || fight.side[team_of(i)].mega) {
		return false;
	}
	Unit *u = unit_at(i);
	Species *s = species + u->base;
	if (u->transformed || !s->mega || (s->stone && s->stone != u->held) || (s->mega_move && !knows(&u->p, s->mega_move - 1))) {
		return false;
	}
	if (team_of(i)) {
		return trainer_id >= 0;
	}
	for (int j = 0; j < i; ++j) {
		if (alive(j) && fight.plan[j].mega) {
			return false;
		}
	}
	return !s->key_stone || game.stock[s->key_stone - 1];
}
static void transform_mega(int i) {
	Unit *u = unit_at(i);
	fight.side[team_of(i)].mega = true;
	u->p.base_hp = species[u->base].hp;
	u->p.id = species[u->base].mega - 1;
	u->p.slot = 0;
	u->p.changed_ability = 0;
	u->weight = species[u->p.id].weight;
	memset(u->p.type_override, 0, sizeof u->p.type_override);
	if (!team_of(i)) {
		fight.mega_slot = u->index;
		fight.mega_form = u->p.id;
	} else {
		fight.mega_enemy = u->index;
	}
	sight(u->p.id);
	fight.actor = i;
	fight.hit = 0;
	snprintf(feedback, sizeof feedback, "%.22s Mega Evolved!", species[u->base].name);
	snprintf(detail_line, sizeof detail_line, "%s", species[u->p.id].name);
	u->limits.used[AL_ENTRY] = 0;
	arena_event(i, AE_ENTER);
	play_clip(&call, cry[u->p.id], false);
	beat(TRANSFORM_BEAT, 1270);
}
static void arena_snapshot(void) {
	hp_snapshot();
	fight.strike = 0;
	memset(fight.hits, 0, sizeof fight.hits);
	fight.hit = 0;
	fight.actor = -1;
	for (int k = 0; k < LANES; k++) {
		fight.u[k].before = fight.u[k].p.hp;
		fight.prior_condition[k] = fight.u[k].p.condition;
	}
}
static void start_arena(int idx, int level, const WildPlan *plan) {
	bool pairs = trainer_id < 0 ? wild_group == 1 : trainers[trainer_id].pairs;
	memset(&fight, 0, sizeof fight);
	for (int i = 0; i < LANES; i++) {
		fight.u[i].index = -1;
	}
	fight.horde = trainer_id < 0 && wild_group == 2;
	fight.mega_slot = fight.mega_enemy = fight.last = fight.switch_after = -1;
	fight.players = 1;
	fight.foes = fight.horde ? 5 : (trainer_id >= 0 && trainers[trainer_id].triples) ? 3
			: pairs																	 ? 2
																					 : 1;
	// Build each trainer member once. Reserve evaluation must never reroll
	// natures, stats, gender or abilities when a switch is chosen.
	if (trainer_id >= 0) {
		const Trainer *t = trainers + trainer_id;
		for (int i = 0; i < t->n; i++) {
			const Member *m = t->party + i;
			fight.bench[i] = new_member(m->id, m->level);
			fight.bench_gender[i] = wild_gender(m->id, 0);
			fight.bench_held[i] = m->held;
		}
		enemy = fight.bench[0];
	} else {
		enemy = new_member(idx, level);
	}
	mode = BATTLE;
	menu = COMMAND;
	option = move_index = escapes = 0;
	memset(stages, 0, sizeof stages);
	memset(party_limits, 0, sizeof party_limits);
	field_until = ability_until[0] = ability_until[1] = 0;
	for (int i = 0; i < team_size(); i++) {
		journey.partners[i].pending = 0;
		fight.initial_held[i] = journey.partners[i].held;
	}
	battle_intro(true);
	prepare_opponent(plan);
	battle_weather = weather[game.map];
	battle_terrain = tile_terrain();
	arena_active = true;
	field_unit(0, lead, 0, journey.partners[0].held);
	if (fight.foes == 3) {
		fight.players = 3;
	}
	for (int i = 1; !fight.horde && i < fight.foes; ++i) {
		int next = reserve(-1);
		if (next < 0) {
			break;
		}
		fight.players = fight.foes;
		field_unit(i, roster.team[next], next, journey.partners[next].held);
	}
	for (int i = 0; i < fight.foes; i++) {
		if (trainer_id >= 0) {
			deploy_foe(FOES + i);
		} else {
			int id = i == fight.foes - 1 && i && wild_guest >= 0 ? wild_guest : idx;
			Partner p = i ? new_member(id, plan ? plan->levels[i] : level) : enemy;
			int held = enemy_held, gender = enemy_gender;
			if (i) {
				wild_member(&p, plan, i, &held, &gender);
			}
			field_unit(FOES + i, p, i, held);
			fight.u[FOES + i].gender = gender;
			observed(id);
		}
	}
	enemy = fight.u[FOES].p;
	if (fight.horde) {
		feedback_line("A wild horde appeared!");
	} else if (fight.foes == 3) {
		feedback_line("A triple battle begins!");
	} else if (pairs) {
		feedback_line(trainer_id < 0 ? "A wild pair appeared!" : "A double battle begins!");
	} else if (search.hidden) {
		snprintf(feedback, sizeof feedback, "DexNav found %.24s!", species[idx].name);
	}
	// Resolve simultaneous entry in Speed order. Each terrain can trigger Seeds
	// before the next entrant replaces it.
	int entrants[LANES], count = 0;
	for (int i = 0; i < LANES; i++) {
		if (!alive(i)) {
			continue;
		}
		int j = count++;
		while (j && agent_speed(entrants[j - 1]) < agent_speed(i)) {
			entrants[j] = entrants[j - 1];
			--j;
		}
		entrants[j] = i;
	}
	for (int i = 0; i < count; ++i) {
		arena_event(entrants[i], AE_ENTER);
	}
	arena_snapshot();
}
static void stage_change(Unit *u, int stat, int delta, bool ignore = false) {
	if (stat == 8) {
		for (int k = 1; k <= 5; k++) {
			stage_change(u, k, delta, ignore);
		}
		return;
	}
	if (stat > 0 && stat < 8) {
		if (!ignore) {
			if (named_ability(u, "Contrary")) {
				delta = -delta;
			} else if (named_ability(u, "Simple")) {
				delta *= 2;
			}
		}
		u->stage[stat] = bound(u->stage[stat] + delta, -6, 6);
	}
}
static bool uproar_active(void) {
	for (int j = 0; j < LANES; j++) {
		if (alive(j) && unit_at(j)->uproar) {
			return true;
		}
	}
	return false;
}
static void set_condition(int i, int cond) {
	if (cond == SLEEPING && uproar_active()) {
		return;
	}
	Unit *u = unit_at(i);
	if (set_status(&u->p, cond)) {
		arena_event(i, AE_STATUS);
	}
}
static void hurt_unit(Unit *u, int hp) {
	u->p.hp = max2(0, u->p.hp - max2(1, hp));
}
static void heal_unit(Unit *u, int hp) {
	if (u->p.hp && !u->heal_block) {
		u->p.hp = min2(ceiling_hp(&u->p), u->p.hp + max2(1, hp));
	}
}
static void enter_hazards(int pos) {
	Unit *u = unit_at(pos);
	TeamSide *s = &fight.side[team_of(pos)];
	int hp = ceiling_hp(&u->p);
	if (s->rock) {
		hurt_unit(u, hp * effectiveness(12, &u->p) / 32);
	}
	if (!has_type(&u->p, 9) || fight.gravity) {
		if (s->spikes) {
			hurt_unit(u, hp / (int[]){ 1, 8, 6, 4 }[s->spikes]);
		}
		if (s->toxic) {
			if (has_type(&u->p, 7)) {
				s->toxic = 0;
			} else {
				set_condition(pos, s->toxic > 1 ? BAD_POISON : POISONED);
			}
		}
		if (s->web) {
			stage_change(u, 5, -1);
		}
	}
	if (alive(pos)) {
		arena_event(pos, AE_ENTER);
	}
}
static void switch_to(int pos, int index, bool baton) {
	Unit *u = unit_at(pos);
	int old[8], sub = u->sub, wish = u->wish, heal = u->heal, delayed = u->delayed, amount = u->damage_later;
	memcpy(old, u->stage, sizeof old);
	if (alive(pos)) {
		arena_event(pos, AE_LEAVE);
	}
	if (u->p.condition == BAD_POISON) {
		u->p.turns = 0;
	}
	save_unit(pos);
	clear_links(pos);
	field_unit(pos, roster.team[index], index, journey.partners[index].held);
	u->wish = wish;
	u->heal = heal;
	u->delayed = delayed;
	u->damage_later = amount;
	if (baton) {
		memcpy(u->stage, old, sizeof old);
		u->sub = sub;
	}
	if (fight.heal_wish[pos]) {
		if (fight.heal_wish[pos] == 270) {
			restore_partner(&u->p);
		} else {
			u->p.condition = u->p.turns = 0;
			u->p.hp = ceiling_hp(&u->p);
		}
		fight.heal_wish[pos] = 0;
	}
	enter_hazards(pos);
	fight.actor = pos;
	u->before = u->p.hp;
	play_clip(&call, cry[u->p.id], false);
	snprintf(feedback, sizeof feedback, "Go, %.26s!", species[u->p.id].name);
}
static bool trapped(int pos) {
	Unit *u = unit_at(pos);
	return !has_type(&u->p, 13) && (u->bind || u->trap || u->root || fight.lock);
}
// Shed Shell permits a party switch without removing the trap. Escape
// attempts such as running or Teleport still check trapped() directly.
static bool switch_blocked(int pos) {
	return trapped(pos) && !active_item(unit_at(pos), "Shed Shell");
}
static void announce(const char *text) {
	snprintf(detail_line, sizeof detail_line, "%s", text);
}
static void use_attack(int pos, int slot, int target, int depth);
static bool can_pick(int pos, int slot);
// Shift is movement, not a withdrawal. Future attacks and wishes belong
// to the position. Committed actors and battler-specific links move with them.
static void exchange_positions(int pos, int mid) {
	auto moved = [=](int slot) { return slot == pos ? mid : slot == mid ? pos
																		: slot; };
	Unit *a = unit_at(pos), *b = unit_at(mid);
	Unit tmp = *a;
	*a = *b;
	*b = tmp;
	b->wish = a->wish;
	b->heal = a->heal;
	b->delayed = a->delayed;
	b->damage_later = a->damage_later;
	a->wish = tmp.wish;
	a->heal = tmp.heal;
	a->delayed = tmp.delayed;
	a->damage_later = tmp.damage_later;
	int type = fight.last_damage_type[pos];
	fight.last_damage_type[pos] = fight.last_damage_type[mid];
	fight.last_damage_type[mid] = type;
	if (!!(fight.dead & (1 << mid)) != !!(fight.dead & (1 << pos))) {
		fight.dead ^= (1 << mid) | (1 << pos);
	}
	for (int i = 0; i < fight.total; ++i) {
		Choice &c = fight.order[i];
		if (c.kind == STRIKE && c.actor == c.target && c.slot >= 0) {
			c.target = moved(c.target);
		}
		c.actor = moved(c.actor);
	}
	for (int i = 0; i < LANES; ++i) {
		Unit *u = unit_at(i);
		u->trap = moved(u->trap - 1) + 1;
		u->attracted = moved(u->attracted);
		u->carrier = moved(u->carrier);
		u->focus_pos = moved(u->focus_pos - 1) + 1;
		u->source = moved(u->source);
	}
	fight.actor = mid;
}
#include "move_effects.h"
#include "turns.h"

#endif // ARENA_H
