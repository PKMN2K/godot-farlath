/**************************************************************************/
/*  regular_checks.cpp                                                    */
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

#define play application_play
#include "../game.cpp"
#undef play

// Run against the route built by the private standalone project with the 54 regular additions on the actual ARM runtime.
static int tests_run, problem, additional;
#define REQUIRE(cond)                   \
	do {                                \
		++tests_run;                    \
		if (!(cond)) {                  \
			if (problem && !additional) \
				additional = __LINE__;  \
			if (!problem)               \
				problem = __LINE__;     \
		}                               \
	} while (0)
static int catalog, distinct, now, bad;
static void fixture(int formation) {
	wild_group = formation;
	wild_guest = -1;
	trainer_id = -1;
	party_index = 0;
	reset_search(true);
	roster.count = 3;
	for (int i = 0; i < 3; i++) {
		roster.team[i] = new_member(0, 40);
		init_history(i, 0, rng);
	}
	start_arena(0, 40, NULL);
}
static void cast_move(int pos, int serial, int to) {
	int id = serial_index(serial);
	REQUIRE(id >= 0);
	if (id < 0) {
		return;
	}
	Unit *a = unit_at(pos);
	teach(&a->p, 0, id);
	a->chosen = id;
	arena_snapshot();
	use_attack(pos, 0, to, 0);
}

static void exercise_new() {
	Unit *a = unit_at(0), *b = unit_at(FOES);
	bool seen[420] = {};
	for (int i = 1; i <= 621; i++) {
		int id = serial_index(i);
		REQUIRE(id >= 0 && moves[id].serial == i && !moves[id].presentation);
	}
	for (int i = 622; i <= 728; i++) {
		now = i;
		int id = serial_index(i);
		if (!regular_move(i, 0)) {
			REQUIRE(id < 0);
			continue;
		}
		REQUIRE(id >= 0);
		if (id < 0) {
			return;
		}
		const Move &m = moves[id];
		REQUIRE(m.presentation && m.presentation->count && m.presentation->samples);
		REQUIRE(bool(m.alternate) == (i == 669 || i == 676));
		if (!seen[m.routine]) {
			seen[m.routine] = true;
			distinct++;
		}
		catalog++;
		for (int v = 0; v < 2; v++) {
			fixture(v ? 2 : 1);
			if (v) {
				a->p.hp /= 2;
				b->p.hp /= 2;
				b->p.condition = POISONED;
				b->stage[1] = 2;
				b->done = true;
				a->shell_hit = true;
				a->failed = true;
				battle_weather = 3;
				if (i == 682) {
					set_type(a, FIRE_TYPE);
				}
			}
			cast_move(0, i, FOES);
			REQUIRE(a->p.pp[0] == m.pp - 1);
			if (a->locked && alive(FOES)) {
				use_attack(0, a->locked - 1, FOES, 0);
			}
			arena_residual();
			REQUIRE(!duo[0] && !duo[1]);
			for (int j = 0; j < LANES; j++) {
				if (!alive(j)) {
					continue;
				}
				Unit *r = unit_at(j);
				REQUIRE(r->p.hp <= ceiling_hp(&r->p));
				for (int k = 1; k <= 7; k++) {
					REQUIRE(r->stage[k] >= -6 && r->stage[k] <= 6);
				}
			}
			if (problem && !bad) {
				bad = i;
			}
		}
	}
	REQUIRE(catalog == 54);
	fixture(1);
	a->p.hp = 1;
	battle_weather = 4;
	cast_move(0, 659, FOES);
	REQUIRE(a->p.hp == 1 + ceiling_hp(&a->p) * 2 / 3);
	fixture(1);
	a->age = 1;
	cast_move(0, 660, FOES);
	REQUIRE(!fight.hit);
	fixture(1);
	cast_move(0, 661, FOES);
	REQUIRE(a->guard == 383);
	cast_move(FOES, 660, 0);
	REQUIRE(b->p.condition == POISONED && a->p.hp == a->before);
	fixture(1);
	cast_move(0, 662, FOES);
	REQUIRE(b->trap == 1 && b->p.hp < b->before);
	fixture(1);
	b->p.condition = BURNED;
	cast_move(0, 664, FOES);
	REQUIRE(!b->p.condition);
	fixture(1);
	a->p.hp = 1;
	cast_move(0, 668, FOES);
	REQUIRE(a->p.hp > 1 && b->stage[1] == -1);
	fixture(1);
	battle_weather = 0;
	cast_move(0, 669, FOES);
	REQUIRE(a->locked && active_presentation == moves[serial_index(669)].alternate);
	use_attack(0, 0, FOES, 0);
	REQUIRE(!a->locked && b->p.hp < b->before && active_presentation == moves[serial_index(669)].presentation);
	fixture(1);
	cast_move(0, 672, FOES);
	REQUIRE(b->stage[5] == -1 && b->p.condition == POISONED);
	fixture(1);
	cast_move(0, 673, FOES);
	REQUIRE(a->laser_focus == 2);
	fixture(1);
	cast_move(0, 675, FOES);
	REQUIRE(b->silence == 2);
	teach(&b->p, 0, serial_index(691));
	REQUIRE(!can_pick(FOES, 0));
	fixture(1);
	unit_at(1)->p.hp = 1;
	cast_move(0, 676, 1);
	REQUIRE(unit_at(1)->p.hp > 1 && active_presentation == moves[serial_index(676)].alternate);
	fixture(1);
	cast_move(0, 677, FOES);
	REQUIRE(b->trap == 1);
	fixture(1);
	cast_move(0, 678, FOES);
	REQUIRE(battle_terrain == 10);
	cast_move(FOES, 660, 0);
	REQUIRE(!fight.hit);
	fixture(1);
	set_type(a, FIRE_TYPE);
	cast_move(0, 682, FOES);
	REQUIRE(!has_type(&a->p, FIRE_TYPE));
	fixture(1);
	a->p.battle_stats[5] = 42;
	b->p.battle_stats[5] = 79;
	cast_move(0, 683, FOES);
	REQUIRE(a->p.battle_stats[5] == 79 && b->p.battle_stats[5] == 42);
	fixture(1);
	a->p.hp = 1;
	b->p.condition = POISONED;
	cast_move(0, 685, FOES);
	REQUIRE(!b->p.condition && a->p.hp > 1);
	fixture(1);
	cast_move(FOES, 670, 0);
	int pp = b->p.pp[0];
	cast_move(0, 689, FOES);
	REQUIRE(b->p.pp[0] == pp - 1);
	fixture(1);
	b->chosen = serial_index(690);
	cast_move(0, 660, FOES);
	REQUIRE(a->p.condition == BURNED);
	fixture(1);
	cast_move(0, 691, FOES);
	REQUIRE(a->stage[2] == -1);
	fixture(1);
	battle_weather = 3;
	cast_move(0, 694, FOES);
	REQUIRE(fight.side[0].aurora == 5);
	cast_move(FOES, 706, 0);
	REQUIRE(!fight.side[0].aurora);
	fixture(1);
	cast_move(0, 704, FOES);
	REQUIRE(!fight.hit);
	fixture(1);
	a->shell_hit = true;
	cast_move(0, 704, FOES);
	REQUIRE(b->p.hp < b->before);
	fixture(1);
	cast_move(0, 705, FOES);
	REQUIRE(a->stage[3] == -2);
	fixture(1);
	cast_move(0, 711, FOES);
	REQUIRE(a->charge);
	fixture(1);
	b->stage[1] = 3;
	b->stage[2] = -1;
	cast_move(0, 712, FOES);
	REQUIRE(a->stage[1] == 3 && b->stage[1] == 0 && b->stage[2] == -1);
	fixture(1);
	cast_move(0, 715, FOES);
	REQUIRE(b->stage[1] == -1 && b->stage[3] == -1);
	fixture(1);
	cast_move(0, 720, FOES);
	REQUIRE(a->p.hp == ceiling_hp(&a->p) / 2);
	fixture(1);
	cast_move(0, 721, FOES);
	REQUIRE(fight.ion);
	fixture(1);
	a->stage[1] = 6;
	cast_move(0, 722, FOES);
	REQUIRE(last_category == 0);
	fixture(1);
	a->stage[3] = 6;
	cast_move(0, 722, FOES);
	REQUIRE(last_category == 1);
}
// Use project-local slots. The fixture can run on any private 675-move
// project without changing the user's stored item or ability definitions.
static int local_item(Text name) {
	for (int i = 0; i < num_items; ++i) {
		if (items[i].effect == HOLD && !strcmp(items[i].name, name)) {
			return i + 1;
		}
	}
	REQUIRE(num_items < MAX_ITEMS);
	if (num_items == MAX_ITEMS) {
		return 0;
	}
	items[num_items] = Item{ .name = name, .effect = HOLD };
	return ++num_items;
}
static int local_ability(Text name) {
	int a = by_ability_name(name);
	if (a > 0) {
		return a;
	}
	REQUIRE(num_abilities < MAX_ABILITIES);
	if (num_abilities == MAX_ABILITIES) {
		return 0;
	}
	abilities[num_abilities] = Ability{ .name = name };
	return ++num_abilities;
}
static void exercise_interactions() {
	const int prior_items = num_items, prior_abilities = num_abilities;
	int electric = local_item("Electric Seed"), grassy = local_item("Grassy Seed"), misty = local_item("Misty Seed"), psychic = local_item("Psychic Seed"), extender = local_item("Terrain Extender");
	int klutz = local_ability("Klutz"), sticky_hold = local_ability("Sticky Hold"), contrary = local_ability("Contrary");
	Unit *a = unit_at(0), *ally = unit_at(1), *b = unit_at(FOES), *c = unit_at(FOES + 1);
	const Move *tackle = moves + serial_index(33);
	fixture(1);
	cast_move(0, 671, 1);
	REQUIRE(ally->redirect && !a->redirect);
	cast_move(FOES, 33, 0);
	REQUIRE(a->p.hp == ceiling_hp(&a->p) && ally->p.hp < ceiling_hp(&ally->p));
	cast_move(FOES + 1, 57, 0);
	REQUIRE(a->p.hp < ceiling_hp(&a->p) && ally->p.hp < ally->before);
	// Earlier centers prevail. If one leaves the next center is still eligible.
	fixture(1);
	cast_move(1, 266, 1);
	cast_move(0, 266, 0);
	REQUIRE(target_mask(FOES, 0, tackle, 0) == 2);
	switch_to(1, 2, false);
	REQUIRE(!ally->redirect && target_mask(FOES, 1, tackle, 0) == 1);
	fixture(1);
	cast_move(0, 671, 1);
	switch_to(1, 2, false);
	REQUIRE(ally->index == 2 && target_mask(FOES, 0, tackle, 0) == 1);
	cast_move(FOES, 33, 1);
	REQUIRE(ally->p.hp < ally->before);
	fixture(1);
	cast_move(0, 671, 1);
	ally->p.hp = 0;
	REQUIRE(target_mask(FOES, 0, tackle, 0) == 1);
	fixture(1);
	cast_move(1, 476, 1);
	b->p.changed_ability = local_ability("Overcoat");
	REQUIRE(target_mask(FOES, 0, tackle, 0) == 1);
	REQUIRE(target_mask(FOES + 1, 0, tackle, 0) == 2);
	set_type(c, 4);
	REQUIRE(target_mask(FOES + 1, 0, tackle, 0) == 1);
	fixture(1);
	c->p.changed_ability = local_ability("Lightning Rod");
	cast_move(0, 85, FOES);
	REQUIRE(c->stage[3] == 1 && b->p.hp == b->before && c->p.hp == c->before);
	cast_move(FOES, 266, FOES);
	cast_move(0, 85, FOES + 1);
	REQUIRE(c->stage[3] == 1 && b->p.hp < b->before);
	fixture(1);
	c->p.changed_ability = local_ability("Storm Drain");
	cast_move(0, 55, FOES);
	REQUIRE(c->stage[3] == 1 && b->p.hp == b->before);
	fixture(1);
	cast_move(0, 662, FOES);
	REQUIRE(b->trap == 1);
	switch_to(0, 2, false);
	REQUIRE(!b->trap);
	fixture(1);
	cast_move(0, 678, 0);
	journey.partners[2].held = psychic;
	cast_move(FOES, 46, 0);
	REQUIRE(a->index == 2 && a->stage[4] == 1 && !a->held && a->spent == psychic);
	switch_to(0, 0, false);
	switch_to(0, 2, false);
	REQUIRE(!a->held && a->stage[4] == 0);
	fixture(1);
	cast_move(0, 604, 0);
	journey.partners[2].held = psychic;
	switch_to(1, 2, false);
	REQUIRE(ally->held == psychic && !ally->stage[4]);
	cast_move(0, 678, 0);
	REQUIRE(!ally->held && ally->stage[4] == 1);
	fixture(1);
	a->p.changed_ability = local_ability("Electric Surge");
	a->held = extender;
	b->held = electric;
	b->p.changed_ability = contrary;
	arena_event(0, AE_ENTER);
	REQUIRE(battle_terrain == 7 && terrain_left == 8 && b->stage[2] == -1 && !b->held);
	terrain_left = 3;
	c->p.changed_ability = local_ability("Electric Surge");
	arena_event(FOES + 1, AE_ENTER);
	REQUIRE(terrain_left == 3);
	fixture(1);
	a->held = electric;
	a->p.changed_ability = klutz;
	b->p.changed_ability = local_ability("Electric Surge");
	arena_event(FOES, AE_ENTER);
	REQUIRE(a->held == electric && a->stage[2] == 0);
	cast_move(0, 271, FOES);
	REQUIRE(!a->held && !b->held && b->spent == electric && b->stage[2] == 1);
	fixture(1);
	a->held = misty;
	a->p.changed_ability = klutz;
	b->p.changed_ability = local_ability("Misty Surge");
	arena_event(FOES, AE_ENTER);
	cast_move(0, 415, FOES);
	REQUIRE(!a->held && !b->held && b->spent == misty && b->stage[4] == 1);
	fixture(1);
	a->held = psychic;
	a->p.changed_ability = klutz;
	b->p.changed_ability = local_ability("Psychic Surge");
	arena_event(FOES, AE_ENTER);
	cast_move(0, 516, FOES);
	REQUIRE(!a->held && !b->held && b->spent == psychic && b->stage[4] == 1);
	fixture(1);
	b->held = grassy;
	b->p.changed_ability = klutz;
	a->p.changed_ability = local_ability("Grassy Surge");
	arena_event(0, AE_ENTER);
	cast_move(0, 168, FOES);
	REQUIRE(!a->held && !b->held && a->spent == grassy && a->stage[2] == 1);
	cast_move(0, 278, 0);
	REQUIRE(!a->held && a->stage[2] == 2 && a->spent == grassy);
	fixture(1);
	a->held = electric;
	b->held = grassy;
	b->p.changed_ability = sticky_hold;
	cast_move(0, 415, FOES);
	REQUIRE(a->held == electric && b->held == grassy && !fight.hit);
	a->held = 0;
	cast_move(0, 168, FOES);
	REQUIRE(!a->held && b->held == grassy);
	a->p.changed_ability = local_ability("Mold Breaker");
	cast_move(0, 168, FOES);
	REQUIRE(a->held == grassy && !b->held);
	fixture(1);
	b->held = misty;
	b->stage[4] = 6;
	a->held = misty;
	a->embargo = 1;
	cast_move(0, 581, 0);
	REQUIRE(b->held == misty && a->held == misty);
	arena_residual();
	REQUIRE(b->held == misty && !a->held && a->stage[4] == 1);
	fixture(1);
	fight.magic = 1;
	a->held = psychic;
	a->p.changed_ability = local_ability("Levitate");
	cast_move(0, 678, 0);
	REQUIRE(a->held == psychic);
	arena_residual();
	REQUIRE(!a->held && a->stage[4] == 1);
	// The holder, not the U-turn user, gets the pivot prompt.
	int button = local_item("Eject Button");
	fixture(1);
	a->held = button;
	cast_move(FOES, 369, 0);
	REQUIRE(fight.switch_after == 0 && !a->held && a->spent == button && !fight.swap);
	fixture(1);
	a->held = button;
	a->sub = 100;
	cast_move(FOES, 33, 0);
	REQUIRE(fight.switch_after < 0 && a->held == button);
	fixture(1);
	cast_move(0, 369, FOES);
	REQUIRE(fight.switch_after == 0 && !fight.swap);
	fixture(1);
	a->held = electric;
	cast_move(0, 604, 0);
	REQUIRE(!a->held && a->spent == electric);
	switch_to(0, 2, false);
	REQUIRE(!a->spent);
	switch_to(0, 0, false);
	REQUIRE(!a->held && a->spent == electric && !a->stage[2]);
	cast_move(0, 278, 0);
	REQUIRE(!a->held && a->stage[2] == 1);
	fixture(1);
	cast_move(FOES, 677, 0);
	REQUIRE(trapped(0));
	fight.bench[2] = new_member(0, 40);
	fight.bench_held[2] = grassy;
	cast_move(1, 580, 1);
	deploy_index(FOES, 2);
	enter_hazards(FOES);
	REQUIRE(!trapped(0) && !b->held && b->stage[2] == 1);
	fixture(1);
	cast_move(1, 33, FOES);
	int previous_pp = ally->p.pp[0];
	switch_to(1, 2, false);
	cast_move(0, 689, 1);
	REQUIRE(!fight.hit && ally->last < 0 && roster.team[1].pp[0] == previous_pp);
	fixture(1);
	cast_move(1, 33, FOES);
	previous_pp = ally->p.pp[0];
	cast_move(FOES + 1, 266, FOES + 1);
	cast_move(0, 689, 1);
	REQUIRE(ally->p.pp[0] == previous_pp - 1 && c->p.hp < c->before && b->p.hp == b->before);
	// Keep wild single exits distinct from reserve selection, even when the
	// player has a healthy bench. In a wild pair, the original format matters.
	int card = local_item("Red Card"), cups = local_ability("Suction Cups");
	fixture(0);
	b->p.level = a->p.level - 1;
	cast_move(FOES, 46, 0);
	REQUIRE(!fight.hit && !fight.retreat && a->index == 0);
	fixture(0);
	cast_move(FOES, 46, 0);
	REQUIRE(fight.retreat && a->index == 0);
	fixture(0);
	b->p.level = a->p.level + 1;
	cast_move(0, 18, FOES);
	REQUIRE(!fight.hit && !fight.retreat);
	fixture(0);
	cast_move(0, 18, FOES);
	REQUIRE(fight.retreat);
	fixture(1);
	c->p.hp = 0;
	cast_move(0, 46, FOES);
	REQUIRE(!fight.hit && !fight.retreat);
	b->p.level = a->p.level - 1;
	a->guard = 111;
	cast_move(FOES, 46, 0);
	REQUIRE(!fight.retreat && a->index == 2 && a->done);
	fixture(1);
	a->p.changed_ability = local_ability("Soundproof");
	cast_move(FOES, 46, 0);
	REQUIRE(!fight.hit && a->index == 0);
	a->sub = 15;
	cast_move(FOES, 18, 0);
	REQUIRE(a->index == 2 && !a->sub);
	fixture(1);
	a->p.changed_ability = cups;
	cast_move(FOES, 18, 0);
	REQUIRE(!fight.hit && a->index == 0);
	b->p.changed_ability = local_ability("Mold Breaker");
	cast_move(FOES, 18, 0);
	REQUIRE(a->index == 2);
	fixture(1);
	a->root = 1;
	cast_move(FOES, 46, 0);
	REQUIRE(!fight.hit && a->index == 0);
	fixture(1);
	fight.side[0].crafty = true;
	cast_move(FOES, 46, 0);
	REQUIRE(!fight.hit && a->index == 0);
	fixture(1);
	cast_move(0, 671, 1);
	cast_move(FOES, 46, 0);
	REQUIRE(a->index == 0 && ally->index == 2 && !ally->redirect);
	fixture(1);
	roster.team[2].hp = 0;
	cast_move(FOES, 46, 0);
	REQUIRE(!fight.hit && a->index == 0);
	// Red Card should replace the attacker and suppress a voluntary pivot.
	fixture(1);
	b->held = card;
	journey.partners[2].held = electric;
	cast_move(1, 604, 1);
	cast_move(0, 369, FOES);
	REQUIRE(a->index == 2 && a->done && fight.switch_after < 0 && !fight.retreat);
	REQUIRE(!b->held && b->spent == card && !a->held && a->stage[2] == 1);
	fixture(1);
	b->held = card;
	cast_move(0, 168, FOES);
	REQUIRE(a->held == card && !b->held && !b->spent && a->index == 0);
	fixture(1);
	b->held = card;
	cast_move(0, 282, FOES);
	REQUIRE(!a->held && !b->held && !b->spent && a->index == 0);
	fixture(1);
	b->held = card;
	b->sub = 200;
	cast_move(0, 33, FOES);
	REQUIRE(b->held == card && a->index == 0);
	fixture(1);
	a->held = card;
	cast_move(FOES, 33, 0);
	REQUIRE(a->held == card && !fight.retreat);
	fixture(0);
	b->held = card;
	cast_move(0, 33, FOES);
	REQUIRE(!b->held && b->spent == card && fight.retreat && a->index == 0);
	fixture(1);
	b->held = card;
	roster.team[2].hp = 0;
	cast_move(0, 33, FOES);
	REQUIRE(b->held == card && a->index == 0);
	fixture(1);
	b->held = card;
	a->p.changed_ability = cups;
	cast_move(0, 33, FOES);
	REQUIRE(!b->held && b->spent == card && a->index == 0);
	fixture(1);
	b->held = card;
	b->p.changed_ability = klutz;
	cast_move(0, 33, FOES);
	REQUIRE(b->held == card && a->index == 0);
	fixture(1);
	b->held = c->held = card;
	c->stage[5] = 6;
	cast_move(0, 687, FOES);
	REQUIRE(a->index == 2 && b->held == card && !c->held && c->spent == card);
	// Exercise an actual trainer bench. Replacing a holder must not
	// activate its card against the next member in the same slot.
	Trainer old = trainers[0];
	trainers[0].n = 3;
	trainers[0].pairs = 1;
	for (int k = 0; k < 3; ++k) {
		trainers[0].party[k] = Member{ .id = 0, .level = 40, .held = k == 2 ? psychic : 0 };
	}
	fixture(1);
	trainer_id = 0;
	start_arena(0, 40, NULL);
	cast_move(1, 678, 1);
	b->p.level = 60;
	cast_move(0, 46, FOES);
	REQUIRE(!fight.retreat && b->index == 2 && b->done && b->stage[4] == 1 && b->spent == psychic);
	REQUIRE(fight.bench[0].hp && !fight.bench[2].hp);
	cast_move(0, 18, FOES);
	REQUIRE(b->index == 0 && b->p.level == 60 && fight.bench_held[2] == 0);
	a->held = card;
	cast_move(FOES, 369, 0);
	REQUIRE(!a->held && a->spent == card && b->index == 2 && b->done && b->stage[4] == 0);
	fixture(1);
	trainer_id = 0;
	start_arena(0, 40, NULL);
	b->held = card;
	a->focus_pos = FOES + 1;
	cast_move(0, 525, FOES);
	REQUIRE(b->index == 2 && fight.bench_held[0] == card && !fight.spent_item[1][0] && a->index == 0);
	fixture(1);
	trainer_id = 0;
	start_arena(0, 40, NULL);
	b->held = button;
	b->root = true;
	cast_move(0, 369, FOES);
	REQUIRE(b->index == 2 && fight.spent_item[1][0] == button && fight.switch_after < 0);
	trainers[0] = old;
	trainer_id = -1;
	// Both opponents chose Roar before Spotlight and Follow Me resolved.
	// Once the ally leaves, the other Roar keeps its original target.
	for (int target = 0; target < 2; ++target) {
		fixture(1);
		b->p.changed_ability = local_ability("Psychic Surge");
		arena_event(FOES, AE_ENTER);
		journey.partners[2].held = psychic;
		cast_move(0, 671, 1);
		cast_move(1, 266, 1);
		REQUIRE(ally->redirect && !a->redirect);
		cast_move(FOES, 46, 0);
		REQUIRE(fight.hit == 2 && a->index == 0 && ally->index == 2 && !ally->redirect);
		REQUIRE(ally->stage[4] == 1 && !ally->held && ally->spent == psychic);
		cast_move(FOES + 1, 46, target);
		REQUIRE(fight.hit == (1 << target) && !fight.retreat);
		REQUIRE(unit_at(target)->index == 1 && !unit_at(target)->redirect);
		// Flush active holders to the party before checking persistent item state.
		save_team();
		REQUIRE(!a->redirect && !ally->redirect && !journey.partners[2].held && fight.spent_item[0][2] == psychic);
		REQUIRE(a->index == (target ? 0 : 1) && ally->index == (target ? 1 : 2));
		REQUIRE(a->stage[4] == 0 && ally->stage[4] == (target ? 0 : 1));
	}
	num_items = prior_items;
	num_abilities = prior_abilities;
}

static void verify_multi(void) {
	REQUIRE(advanced && num_species >= 2 && num_moves == 675 && ruby_terrain);
	if (!problem) {
		rng = 304831;
		exercise_new();
		if (!problem) {
			exercise_interactions();
		}
	}
	arena_active = false;
	phase = READY;
	char line[150];
	if (problem) {
		snprintf(line, sizeof line, "Lines %d, %d. Move %d / %d.", problem, additional, bad, now);
	} else {
		snprintf(line, sizeof line, "%d checks passed. %d moves, %d effect IDs. Switch, redirect, transfer.", tests_run, catalog, distinct);
	}
	say(problem ? "Move check failed" : "Move checks passed", line, FIELD);
}
extern "C" int play(Pixel *upper, Pixel *lower, uint32_t held, int tx, int ty) {
	int r = application_play(upper, lower, 0, -1, -1);
	if (frame == 6) {
		verify_multi();
	}
	return r;
}
