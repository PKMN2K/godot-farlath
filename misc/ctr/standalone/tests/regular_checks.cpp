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
static int catalog, distinct, now, bad, ruby_pages;
static void fixture(int formation, int opponent = 0, int lead_species = 0) {
	wild_group = formation;
	wild_guest = -1;
	trainer_id = -1;
	party_index = 0;
	reset_search(true);
	roster.count = 3;
	for (int i = 0; i < 3; i++) {
		roster.team[i] = new_member(lead_species, 40);
		init_history(i, 0, rng);
	}
	start_arena(opponent, 40, NULL);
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

// Only the diagnostic build writes this file. Each row is one active battler
// in a controlled move trial, before residual damage or automatic replacement.
static char result_log[128 * 1024];
static size_t log_size;
static void capture_row(const Move &m, int variant, int lane, const Unit &before) {
	const Unit *u = unit_at(lane);
	const Unit *actor = unit_at(0);
	int len = snprintf(result_log + log_size, sizeof result_log - log_size,
			"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
			m.serial, variant, lane, m.routine, m.power, m.pp, actor->p.pp[0], (fight.hit >> lane) & 1,
			before.p.hp, u->p.hp, max2(0, before.p.hp - u->p.hp), max2(0, u->p.hp - before.p.hp),
			before.p.condition, u->p.condition, u->stage[1] - before.stage[1], u->stage[2] - before.stage[2],
			u->stage[3] - before.stage[3], u->stage[4] - before.stage[4], u->stage[5] - before.stage[5],
			u->stage[6] - before.stage[6], u->stage[7] - before.stage[7], u->flinch, u->trap, u->silence,
			u->laser_focus, u->redirect, u->guard, u->charge, fight.side[team_of(lane)].aurora,
			battle_terrain, fight.ion, u->p.changed_ability < 0, actor->failed);
	if (len > 0 && (size_t)len < sizeof result_log - log_size) {
		log_size += len;
	} else {
		problem = __LINE__;
	}
}
static bool export_results(const char *path = "/mte-regular-checks.csv") {
	Handle h;
	if (FSUSER_OpenFileDirectly(&h, ARCHIVE_SDMC, (FS_Path){ PATH_EMPTY, 1, "" }, (FS_Path){ PATH_ASCII, u32(strlen(path) + 1), path }, FS_OPEN_CREATE | FS_OPEN_WRITE, 0) < 0) {
		return false;
	}
	u32 done = 0;
	bool ok = FSFILE_Write(h, &done, 0, result_log, log_size, FS_WRITE_FLUSH) >= 0 && done == log_size && FSFILE_SetSize(h, log_size) >= 0;
	FSFILE_Close(h);
	return ok;
}

static void exercise_new() {
	log_size = snprintf(result_log, sizeof result_log, "MoveID,Variant,Lane,Routine,BasePower,BasePP,RemainingPP,Hit,HPBefore,HPAfter,HPLost,HPGained,StatusBefore,StatusAfter,AttackDelta,DefenseDelta,SpAtkDelta,SpDefDelta,SpeedDelta,AccuracyDelta,EvasionDelta,Flinch,TrapSource,Silence,LaserFocus,Redirect,Guard,Recharge,AuroraVeil,Terrain,IonDeluge,Suppressed,Failed\n");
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
			Unit before[LANES];
			memcpy(before, fight.u, sizeof before);
			cast_move(0, i, FOES);
			REQUIRE(a->p.pp[0] == m.pp - 1);
			if (a->locked && alive(FOES)) {
				use_attack(0, a->locked - 1, FOES, 0);
			}
			for (int lane = 0; lane < LANES; ++lane) {
				if (before[lane].p.hp) {
					capture_row(m, v, lane, before[lane]);
				}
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
	// Project leads may be immune to poison. Test the protected contact
	// and stat change separately from the defender's status immunity.
	const auto poison_seed = rng;
	for (int type : (int[]){ 0, POISON_TYPE, STEEL_TYPE }) {
		rng = poison_seed;
		fixture(1);
		set_type(b, type);
		cast_move(0, 661, FOES);
		REQUIRE(a->guard == 383);
		cast_move(FOES, 660, 0);
		REQUIRE(b->p.condition == (type ? 0 : POISONED) && a->p.hp == a->before);
		fixture(1);
		set_type(b, type);
		cast_move(0, 672, FOES);
		REQUIRE(b->stage[5] == -1 && b->p.condition == (type ? 0 : POISONED));
	}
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
	// Beak Blast depends on the attacker's type. The project can start
	// with a Fire type, so exercise both outcomes with explicit types.
	const auto contact_seed = rng;
	for (int type : (int[]){ 0, FIRE_TYPE }) {
		rng = contact_seed; // Same damage roll and turn order for both cases.
		fixture(1);
		set_type(a, type);
		b->chosen = serial_index(690);
		cast_move(0, 660, FOES);
		REQUIRE(b->p.hp < b->before);
		REQUIRE(a->p.condition == (type == FIRE_TYPE ? 0 : BURNED));
	}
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
	REQUIRE(mind_blown_heads && mind_blown_heads->count == 11);
	if (mind_blown_heads) {
		static uint16_t atlas[128 * 128];
		prepare_move_atlas(atlas, mind_blown_heads);
		const uint16_t *original = reinterpret_cast<const uint16_t *>(mind_blown_heads->atlas());
		bool exact = true;
		for (unsigned i = 0; i < 128 * 128; ++i) {
			unsigned x = i / 64 % 16, y = i / 1024;
			bool face = x < 4 && y < 8;
			if (atlas[i] != (original[i] | (face ? 15 : 0))) {
				exact = false;
			}
		}
		REQUIRE(exact);
	}
	for (int shiny = 0; shiny < 2; ++shiny) {
		fixture(1);
		a->p.training.shiny = shiny;
		b->p.training.shiny = !shiny;
		cast_move(0, 720, FOES);
		REQUIRE(shiny_move_user == bool(shiny));
		a->p.training.shiny = !shiny;
		REQUIRE(a->p.hp == ceiling_hp(&a->p) / 2);
		REQUIRE(active_presentation && active_presentation == mind_blown_heads);
		if (active_presentation) {
			for (unsigned i = 0; i < active_presentation->count; ++i) {
				bool visible = visible_move_cue(active_presentation, i, shiny_move_user);
				REQUIRE(visible == (i >= 8 || (shiny ? i >= 4 : i < 4)));
			}
		}
		REQUIRE(visible_move_cue(moves[serial_index(713)].presentation, 0, true));
	}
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
	// Start with two non-Grass attackers so Overcoat and the later
	// Grass immunity are tested independently of the project starter.
	set_type(b, 0);
	set_type(c, 0);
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
	// In wild battles only the player's side may initiate a swap.
	const int swaps[] = { 271, 415 };
	for (int formation = 0; formation <= 2; ++formation) {
		for (int swap : swaps) {
			fixture(formation);
			b->held = electric;
			a->held = misty;
			cast_move(FOES, swap, 0);
			REQUIRE(!fight.hit && a->held == misty && b->held == electric);
			REQUIRE(b->p.pp[0] == 9);
			cast_move(0, swap, FOES);
			REQUIRE(fight.hit && a->held == electric && b->held == misty);
		}
	}
	fixture(1);
	b->held = electric;
	cast_move(0, 671, 1);
	cast_move(FOES, 271, 0);
	REQUIRE(!fight.hit && b->held == electric && !ally->held && !a->held);
	cast_move(FOES, 516, 0);
	REQUIRE(!b->held && ally->held == electric && !a->held);
	Trainer saved_trainer = trainers[0];
	trainers[0].n = 2;
	trainers[0].pairs = 1;
	trainers[0].triples = 0;
	for (int k = 0; k < 2; ++k) {
		trainers[0].party[k] = Member{ .id = 0, .level = 40 };
	}
	// Collect two Seeds on one ally, or switch that ally out before the second gift.
	const int seeds[] = { electric, grassy, misty, psychic };
	const char *surges[] = { "Electric Surge", "Grassy Surge", "Misty Surge", "Psychic Surge" };
	const int gifts[] = { 271, 415, 516 };
	for (int k = 0; k < 4; ++k) {
		const int defense = k < 2 ? 2 : 4;
		for (int gift : gifts) {
			for (int leave = 0; leave < 2; ++leave) {
				fixture(1);
				trainer_id = 0;
				start_arena(0, 40, NULL);
				b->p.changed_ability = c->p.changed_ability = klutz;
				a->p.changed_ability = local_ability(surges[k]);
				b->held = c->held = seeds[k];
				arena_event(0, AE_ENTER);
				REQUIRE(b->held == seeds[k] && c->held == seeds[k] && !a->held && !ally->held);
				cast_move(0, 671, 1);
				cast_move(FOES, gift, 0);
				REQUIRE(!b->held && c->held == seeds[k] && !ally->held && !a->held);
				REQUIRE(ally->spent == seeds[k] && ally->stage[defense] == 1 && !a->stage[defense]);
				if (leave) {
					switch_to(1, 2, false);
					REQUIRE(ally->index == 2 && !ally->redirect);
				}
				cast_move(FOES + 1, gift, 0);
				REQUIRE(!c->held && !ally->held && !a->held);
				REQUIRE(ally->stage[defense] == (leave ? 0 : 2) && a->stage[defense] == leave);
			}
		}
	}
	trainers[0] = saved_trainer;
	trainer_id = -1;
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
	// Instruct itself is a single-target move. With Follow Me active the
	// opponent repeats its move instead of forcing our ally to attack.
	int center_pp = c->p.pp[0];
	cast_move(0, 689, 1);
	REQUIRE(ally->p.pp[0] == previous_pp && c->p.pp[0] == center_pp - 1);
	REQUIRE(c->p.hp == c->before && b->p.hp == b->before);
	c->redirect = 0;
	cast_move(0, 689, 1);
	REQUIRE(ally->p.pp[0] == previous_pp - 1 && b->p.hp < b->before && c->p.hp == c->before);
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
	trainers[0].triples = 0;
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

static int check_power(int serial) {
	Move sample = moves[serial_index(serial)];
	REQUIRE(modified_power(0, FOES, move_rule(&sample), &sample, 0) == -1);
	return sample.power;
}

static void exercise_move_data() {
	const int prior_items = num_items, prior_abilities = num_abilities;
	Unit *a = unit_at(0), *ally = unit_at(1), *b = unit_at(FOES), *c = unit_at(FOES + 1);
	const int pressure = local_ability("Pressure"), dust = local_ability("Shield Dust"), simple = local_ability("Simple"), contrary = local_ability("Contrary");
	const int levitate = local_ability("Levitate"), breaker = local_ability("Mold Breaker"), soundproof = local_ability("Soundproof");
	const int herb = local_item("Power Herb"), clay = local_item("Light Clay"), root = local_item("Big Root");
	// Pay the final target's cost once. Save the depleted slot and actual HP.
	fixture(1);
	b->p.changed_ability = pressure;
	cast_move(0, 670, FOES);
	REQUIRE(a->p.pp[0] == 38 && b->p.hp < b->before);
	REQUIRE(b->received == b->before - b->p.hp && b->taken == b->received);
	save_team();
	REQUIRE(roster.team[0].pp[0] == 38);
	a->p.pp[0] = 1;
	b->guard = 111;
	arena_snapshot();
	use_attack(0, 0, FOES, 0);
	REQUIRE(!fight.hit && !a->p.pp[0] && !can_pick(0, 0));
	fixture(1);
	c->p.changed_ability = pressure;
	cast_move(0, 671, FOES + 1);
	REQUIRE(a->p.pp[0] == 13 && c->redirect);
	cast_move(0, 670, FOES);
	REQUIRE(a->p.pp[0] == 38 && b->before == b->p.hp && c->before > c->p.hp);
	fixture(1);
	b->p.changed_ability = c->p.changed_ability = ally->p.changed_ability = pressure;
	cast_move(0, 691, FOES);
	REQUIRE(a->p.pp[0] == 2 && a->stage[2] == -1 && b->p.hp < b->before && c->p.hp < c->before);
	cast_move(0, 678, 0);
	REQUIRE(a->p.pp[0] == 7);
	cast_move(0, 673, 0);
	REQUIRE(a->p.pp[0] == 30 - 1);
	fixture(1);
	b->p.changed_ability = pressure;
	cast_move(0, 669, FOES);
	REQUIRE(a->locked && a->p.pp[0] == 8);
	use_attack(0, 0, FOES, 0);
	REQUIRE(!a->locked && a->p.pp[0] == 8 && b->p.hp < b->before);
	fixture(1);
	b->p.changed_ability = pressure;
	a->held = herb;
	cast_move(0, 669, FOES);
	REQUIRE(!a->held && a->spent == herb && !a->locked && b->p.hp < b->before && a->p.pp[0] == 8);
	fixture(1);
	a->held = herb;
	battle_weather = 2;
	cast_move(0, 669, FOES);
	REQUIRE(a->held == herb && !a->locked && b->p.hp < b->before);
	fixture(1);
	a->p.changed_ability = pressure;
	cast_move(FOES, 670, 0);
	cast_move(0, 689, FOES);
	REQUIRE(b->p.pp[0] == 36);
	// Compare the two distinct chance fields in the compiled profiles.
	for (int serial = 708; serial <= 710; serial += 2) {
		const Move &m = moves[serial_index(serial)];
		REQUIRE(m.changes == 1 && m.extra[0][0] == 2 && m.extra[0][1] == -1 && m.extra[0][2] == 20);
	}
	REQUIRE(moves[serial_index(716)].flinch == 30);
	fixture(1);
	a->p.changed_ability = local_ability("Serene Grace");
	REQUIRE(effect_multiplier(0, 31) == 2 && effect_multiplier(0, 69) == 2);
	fight.side[0].rainbow = 1;
	REQUIRE(effect_multiplier(0, 31) == 2 && effect_multiplier(0, 69) == 4);
	fixture(1);
	// Fire Lash needs a living target for its Defense drop. Give the
	// target Fire resistance and start both trials at full health.
	set_type(b, 2);
	b->p.changed_ability = dust;
	cast_move(0, 680, FOES);
	REQUIRE(b->p.hp < b->before && !b->stage[2]);
	b->p.hp = ceiling_hp(&b->p);
	a->p.changed_ability = breaker;
	cast_move(0, 680, FOES);
	REQUIRE(b->stage[2] == -1);
	fixture(1);
	a->p.changed_ability = local_ability("Sheer Force");
	REQUIRE(check_power(680) == 104 && check_power(670) == 40);
	cast_move(0, 680, FOES);
	REQUIRE(b->p.hp < b->before && !b->stage[2]);
	fixture(1);
	b->p.changed_ability = contrary;
	cast_move(0, 679, FOES);
	REQUIRE(b->stage[1] == 1);
	fixture(1);
	b->p.changed_ability = simple;
	cast_move(0, 715, FOES);
	REQUIRE(b->stage[1] == -2 && b->stage[3] == -2);
	fixture(1);
	b->p.changed_ability = local_ability("Defiant");
	cast_move(0, 679, FOES);
	REQUIRE(b->stage[1] == 1);
	fixture(1);
	b->p.changed_ability = local_ability("Clear Body");
	cast_move(0, 715, FOES);
	REQUIRE(!b->stage[1] && !b->stage[3]);
	fixture(1);
	a->p.changed_ability = contrary;
	cast_move(0, 691, FOES);
	REQUIRE(a->stage[2] == 1);
	// Strength Sap samples Attack before changing it.
	fixture(1);
	a->p.hp = 1;
	a->held = root;
	b->p.battle_stats[1] = 20;
	b->p.changed_ability = local_ability("Hyper Cutter");
	cast_move(0, 668, FOES);
	REQUIRE(a->p.hp == 27 && !b->stage[1]);
	b->p.changed_ability = local_ability("Liquid Ooze");
	cast_move(0, 668, FOES);
	REQUIRE(a->p.hp == 1 && b->stage[1] == -1);
	a->p.changed_ability = local_ability("Magic Guard");
	cast_move(0, 668, FOES);
	REQUIRE(a->p.hp == 1 && b->stage[1] == -2);
	b->stage[1] = -6;
	cast_move(0, 668, FOES);
	REQUIRE(!fight.hit && b->stage[1] == -6);
	fixture(1);
	ally->p.hp = 1;
	ally->p.changed_ability = local_ability("Bulletproof");
	cast_move(0, 676, 1);
	REQUIRE(!fight.hit && ally->p.hp == 1);
	ally->p.changed_ability = local_ability("Telepathy");
	cast_move(0, 676, 1);
	REQUIRE(!fight.hit && ally->p.hp == 1);
	a->p.changed_ability = breaker;
	cast_move(0, 676, 1);
	REQUIRE(fight.hit && ally->p.hp > 1);
	ally->p.hp = 1;
	ally->p.changed_ability = local_ability("Bulletproof");
	cast_move(0, 676, 1);
	REQUIRE(fight.hit && ally->p.hp > 1);
	ally->p.hp = 1;
	ally->p.changed_ability = a->p.changed_ability = 0;
	ally->heal_block = 1;
	cast_move(0, 676, 1);
	REQUIRE(!fight.hit && ally->p.hp == 1 && a->p.pp[0] == moves[serial_index(676)].pp - 1);
	int targets[LANES] = {};
	const Move *puff = moves + serial_index(676);
	REQUIRE(allowed_targets(0, puff, targets) == 3 && targets[0] == 1);
	REQUIRE(allowed_targets(0, moves + serial_index(666), targets) == 2);
	REQUIRE(allowed_targets(0, moves + serial_index(505), targets) == 2);
	ally->heal_block = 0;
	REQUIRE(allowed_targets(0, puff, targets) == 3 && targets[0] == 1);
	a->heal_block = 1;
	REQUIRE(allowed_targets(0, puff, targets) == 2 && targets[0] == FOES);
	// The target was chosen before a faster opponent used Heal Block.
	int pp_before_block = a->p.pp[0];
	arena_snapshot();
	use_attack(0, 0, 1, 0);
	REQUIRE(!fight.hit && a->p.pp[0] == pp_before_block && ally->p.hp == 1);
	b->heal_block = 1;
	REQUIRE(allowed_targets(0, puff, targets) == 2);
	cast_move(0, 676, FOES);
	REQUIRE(b->p.hp < b->before && a->p.pp[0] == puff->pp - 1);
	ally->last = serial_index(676);
	ally->turns = 0;
	ally->lock_aim = 0;
	teach(&ally->p, 0, ally->last);
	cast_move(0, 689, 1);
	// Instruct repeats the move even if only its recipient is blocked.
	REQUIRE(ally->p.pp[0] == puff->pp - 1);
	ally->heal_block = 1;
	ally->last = serial_index(676);
	ally->turns = 0;
	ally->lock_aim = 0;
	teach(&ally->p, 0, ally->last);
	cast_move(0, 689, 1);
	REQUIRE(ally->p.pp[0] == puff->pp);
	fixture(1);
	b->p.changed_ability = soundproof;
	cast_move(0, 691, FOES);
	REQUIRE(b->p.hp == b->before && c->p.hp < c->before);
	fixture(0);
	b->p.condition = BURNED;
	b->p.changed_ability = dust;
	cast_move(0, 664, FOES);
	REQUIRE(b->p.condition == BURNED && b->p.hp < b->before);
	fixture(1);
	b->p.condition = BURNED;
	b->p.changed_ability = dust;
	cast_move(0, 664, FOES);
	REQUIRE(!b->p.condition && b->p.hp < b->before);
	fixture(1);
	b->p.changed_ability = local_ability("Wonder Guard");
	set_type(b, 0);
	cast_move(0, 670, FOES);
	REQUIRE(!fight.hit && b->p.hp == b->before);
	cast_move(0, 722, FOES);
	REQUIRE(b->p.hp < b->before && named_ability(b, "Wonder Guard"));
	fixture(1);
	a->stage[1] = 3;
	a->stage[2] = -1;
	a->stage[6] = 2;
	REQUIRE(check_power(681) == 120);
	battle_terrain = 10;
	REQUIRE(check_power(722) == 150);
	a->p.changed_ability = levitate;
	REQUIRE(check_power(722) == 100);
	fight.gravity = 1;
	REQUIRE(check_power(722) == 150);
	fight.gravity = 0;
	a->p.changed_ability = 0;
	a->held = local_item("Air Balloon");
	REQUIRE(check_power(722) == 100);
	a->held = 0;
	b->p.changed_ability = levitate;
	cast_move(0, 709, FOES);
	REQUIRE(fight.hit && b->p.hp < b->before);
	fight.gravity = 1;
	cast_move(0, 709, FOES);
	REQUIRE(!fight.hit && b->p.hp == b->before);
	fixture(1);
	// Test Misty Terrain's grounding rule on a burn-susceptible target.
	set_type(b, 0);
	battle_terrain = 9;
	REQUIRE(check_power(692) == 45 && !set_status(&b->p, BURNED));
	b->p.changed_ability = levitate;
	REQUIRE(check_power(692) == 90 && set_status(&b->p, BURNED));
	fixture(1);
	a->p.changed_ability = local_ability("Triage");
	REQUIRE(move_priority(a, moves + serial_index(202)) == 3);
	REQUIRE(move_priority(a, moves + serial_index(668)) == 3);
	REQUIRE(move_priority(a, moves + serial_index(676)) == 0);
	cast_move(1, 678, 1);
	REQUIRE(battle_terrain == 10 && terrain_left == 5);
	cast_move(0, 202, FOES);
	REQUIRE(!fight.hit && b->p.hp == b->before);
	cast_move(0, 668, FOES);
	REQUIRE(!fight.hit && !b->stage[1]);
	ally->p.hp = 1;
	cast_move(0, 666, 1);
	REQUIRE(fight.hit && ally->p.hp > 1);
	b->p.changed_ability = levitate;
	cast_move(0, 202, FOES);
	REQUIRE(fight.hit && b->p.hp < b->before);
	a->p.changed_ability = local_ability("Gale Wings");
	REQUIRE(move_priority(a, moves + serial_index(332)) == 1);
	a->p.hp--;
	REQUIRE(move_priority(a, moves + serial_index(332)) == 0);
	for (int turn = 4; turn >= 0; --turn) {
		arena_residual();
		REQUIRE(terrain_left == turn && (battle_terrain == 10) == (turn > 0));
	}
	cast_move(0, 678, 0);
	cast_move(1, 604, 1);
	REQUIRE(battle_terrain == 7 && terrain_left == 5);
	fixture(1);
	a->p.changed_ability = local_ability("Prankster");
	battle_terrain = 10;
	cast_move(0, 715, FOES);
	REQUIRE(!fight.hit && !b->stage[1]);
	b->p.changed_ability = levitate;
	cast_move(0, 715, FOES);
	REQUIRE(fight.hit && b->stage[1] == -1);
	set_type(b, 15);
	cast_move(0, 715, FOES);
	REQUIRE(!fight.hit && b->stage[1] == -1);
	fixture(1);
	c->p.changed_ability = local_ability("Queenly Majesty");
	cast_move(0, 709, FOES);
	REQUIRE(!fight.hit && b->p.hp == b->before);
	fixture(1);
	battle_weather = 3;
	a->held = clay;
	cast_move(0, 694, 0);
	REQUIRE(fight.side[0].aurora == 8 && a->held == clay);
	cast_move(FOES, 706, 0);
	REQUIRE(!fight.side[0].aurora);
	fixture(1);
	b->stage[7] = 6;
	for (int i = 0; i < 16; ++i) {
		REQUIRE(can_connect(0, FOES, 303, moves + serial_index(663)));
	}
	fixture(1);
	const int hp = b->p.hp;
	a->stage[6] = 1; // Test fractional damage without the normal 10% miss chance.
	cast_move(0, 717, FOES);
	REQUIRE(b->p.hp == hp - hp / 2);
	num_items = prior_items;
	num_abilities = prior_abilities;
}

// The two generic formations do not supply a Plus user or any move
// history. Exercise both positive paths without bypassing move selection.
static void exercise_prerequisites() {
	const int was = num_abilities;
	for (int serial = 674; serial <= 689; serial += 15) {
		fixture(1);
		Unit *a = unit_at(0), *b = unit_at(FOES);
		if (serial == 674) {
			a->p.changed_ability = local_ability("Plus");
			unit_at(1)->p.changed_ability = local_ability("Minus");
		} else {
			cast_move(FOES, 670, 0);
		}
		Unit before[LANES];
		memcpy(before, fight.u, sizeof before);
		cast_move(0, serial, FOES);
		const Move &m = moves[serial_index(serial)];
		REQUIRE(fight.hit && !a->failed && a->p.pp[0] == m.pp - 1);
		if (serial == 674) {
			REQUIRE(a->stage[1] == 1 && a->stage[3] == 1 && unit_at(1)->stage[1] == 1 && unit_at(1)->stage[3] == 1);
			REQUIRE(!b->stage[1] && !b->stage[3]);
		} else {
			REQUIRE(b->p.pp[0] + 1 == before[FOES].p.pp[0] && a->p.hp < before[0].p.hp);
		}
		for (int lane = 0; lane < LANES; ++lane) {
			if (before[lane].p.hp) {
				capture_row(m, 2, lane, before[lane]);
			}
		}
	}
	num_abilities = was;
	REQUIRE(export_results());
}

static void exercise_stat_transfer() {
	const int prior_abilities = num_abilities;
	Unit *a = unit_at(0), *b = unit_at(FOES);
	const int simple = local_ability("Simple"), contrary = local_ability("Contrary"), clear = local_ability("Clear Body"), wonder = local_ability("Wonder Guard"), breaker = local_ability("Mold Breaker");
	for (int k = 0; k < 3; ++k) {
		fixture(1);
		a->p.changed_ability = (int[]){ -1, simple, contrary }[k];
		b->p.changed_ability = clear;
		set_type(b, 2);
		b->sub = 32;
		b->stage[1] = 2;
		b->stage[2] = 1;
		b->stage[3] = -2;
		b->stage[4] = 3;
		a->stage[2] = k == 2 ? -6 : 6;
		a->stage[4] = k == 2 ? -5 : 4;
		cast_move(0, 712, FOES);
		const int multiplier = (int[]){ 1, 2, -1 }[k];
		REQUIRE(b->p.hp < b->before && b->sub == 32);
		REQUIRE(a->stage[1] == 2 * multiplier && a->stage[2] == (k == 2 ? -6 : 6));
		REQUIRE(!a->stage[3] && a->stage[4] == (k == 2 ? -6 : 6));
		REQUIRE(!b->stage[1] && !b->stage[2] && b->stage[3] == -2 && !b->stage[4]);
	}
	fixture(1);
	set_type(b, 0);
	b->stage[2] = 2;
	cast_move(0, 712, FOES);
	REQUIRE(!fight.hit && b->stage[2] == 2 && !a->stage[2]);
	for (int serial : (int[]){ 713, 714, 722 }) {
		fixture(1);
		set_type(b, 2);
		b->p.changed_ability = wonder;
		cast_move(0, serial, FOES);
		REQUIRE(b->p.hp < b->before && named_ability(b, "Wonder Guard"));
		fixture(1);
		set_type(b, 2);
		b->p.changed_ability = wonder;
		fight.last = serial_index(serial);
		cast_move(0, 383, FOES);
		REQUIRE(b->p.hp == b->before && !fight.hit && named_ability(b, "Wonder Guard"));
		REQUIRE(a->p.pp[0] == moves[serial_index(383)].pp - 1);
		fight.last = serial_index(serial);
		a->p.changed_ability = breaker;
		cast_move(0, 383, FOES);
		REQUIRE(b->p.hp < b->before && named_ability(b, "Wonder Guard"));
	}
	// Photon Geyser compares the staged stats before any ability multiplier.
	fixture(1);
	int boost = local_ability("Test Attack boost");
	if (boost) {
		Ability saved = abilities[boost - 1];
		abilities[boost - 1] = Ability{ .name = "Test Attack boost", .effect = STAT_BOOST, .argument = 1, .percent = 100 };
		a->p.changed_ability = -1;
		int atk = stat_value(&a->p, 1, 0);
		a->p.battle_stats[3] = atk;
		a->p.changed_ability = boost;
		REQUIRE(stat_value(&a->p, 1, 0) > stat_value(&a->p, 3, 0));
		cast_move(0, 722, FOES);
		REQUIRE(last_category == 1);
		a->stage[1] = 1;
		cast_move(0, 722, FOES + 1);
		REQUIRE(last_category == 0);
		abilities[boost - 1] = saved;
	}
	num_abilities = prior_abilities;
}

static void exercise_trap_switching() {
	const int prior_items = num_items, prior_abilities = num_abilities;
	int shell = local_item("Shed Shell"), klutz = local_ability("Klutz");
	Unit *a = unit_at(0);
	for (int serial : (int[]){ 662, 677 }) {
		for (int mode = 0; mode < 6; ++mode) {
			fixture(1);
			set_type(a, FIRE_TYPE);
			a->p.changed_ability = mode == 2 ? klutz : -1;
			a->held = mode ? shell : 0;
			cast_move(FOES, serial, 0);
			REQUIRE(a->trap == FOES + 1 && a->p.hp > 0);
			if (mode == 3) {
				a->embargo = 2;
			} else if (mode == 4) {
				fight.magic = 2;
			} else if (mode == 5) {
				set_type(a, 13);
				a->held = 0;
			}
			// The item only permits a change of party member. Running and
			// Teleport must still see the trap, including while it is held.
			REQUIRE(trapped(0) == (mode != 5));
			fight.owner = 0;
			phase = READY;
			menu = SWITCH;
			option = 2;
			fight.plan[0].kind = PASS;
			arena_commands(KEY_A, -1, -1);
			bool change = mode == 1 || mode == 5;
			REQUIRE((fight.plan[0].kind == CHANGE) == change);
			if (change) {
				REQUIRE(fight.plan[0].target == 2);
			}
			REQUIRE(a->held == (mode && mode != 5 ? shell : 0));
		}
	}
	// Trading a Shell changes the right to switch immediately. It does
	// not remove the underlying effect or consume the item.
	for (int serial : (int[]){ 662, 677 }) {
		fixture(1);
		set_type(a, FIRE_TYPE);
		a->p.changed_ability = -1;
		Unit *b = unit_at(FOES);
		b->p.changed_ability = -1;
		b->held = shell;
		cast_move(FOES, serial, 0);
		REQUIRE(switch_blocked(0));
		cast_move(0, 271, FOES);
		REQUIRE(trapped(0) && !switch_blocked(0) && a->held == shell && !b->held);
		cast_move(0, 415, FOES);
		REQUIRE(switch_blocked(0) && !a->held && b->held == shell);
		cast_move(0, 369, FOES);
		REQUIRE(fight.switch_after == 0);
	}
	fixture(1);
	Unit *foe = unit_at(FOES);
	foe->p.changed_ability = -1;
	set_type(foe, FIRE_TYPE);
	cast_move(0, 677, FOES);
	REQUIRE(switch_blocked(FOES));
	foe->held = shell;
	REQUIRE(trapped(FOES) && !switch_blocked(FOES));
	switch_to(0, 2, false);
	REQUIRE(!trapped(FOES) && foe->held == shell);
	num_items = prior_items;
	num_abilities = prior_abilities;
}

static void triple_fixture(int opponent = 0) {
	fixture(1);
	roster.count = 4;
	roster.team[3] = new_member(0, 40);
	init_history(3, 0, rng);
	trainer_id = 0;
	trainers[0].n = 4;
	trainers[0].pairs = 0;
	trainers[0].triples = 1;
	for (int i = 0; i < 4; ++i) {
		trainers[0].party[i] = Member{ .id = opponent, .level = 40 };
	}
	start_arena(opponent, 40, NULL);
}
static void exercise_triples() {
	const Trainer prior = trainers[0];
	const int ni = num_items, na = num_abilities;
	const int seed = local_item("Psychic Seed"), klutz = local_ability("Klutz");
	const Move *tackle = moves + serial_index(33), *ace = moves + serial_index(332);
	const Move *puff = moves + serial_index(676), *surf = moves + serial_index(57);
	const Move *pulse = moves + serial_index(505);
	int list[LANES];
	triple_fixture();
	REQUIRE(fight.foes == 3 && fight.players == 3 && opponent_reserve() == 3 && reserve(-1) == 3);
	for (int i = 0; i < 6; ++i) {
		int rank = i % FOES, opposite = start_of(!team_of(i));
		REQUIRE(unit_at(i)->index == rank);
		REQUIRE(allowed_targets(i, tackle, list) == (rank == 1 ? 5 : 3));
		REQUIRE(allowed_targets(i, ace, list) == 5);
		REQUIRE(allowed_targets(i, pulse, list) == 5);
		REQUIRE(allowed_targets(i, puff, list) == (rank == 1 ? 5 : 3));
		int mask = target_mask(i, opposite, surf, move_rule(surf));
		for (int j = 0; j < 6; ++j) {
			bool near = abs(rank - j % FOES) <= 1;
			REQUIRE(bool(mask & (1 << j)) == (near && j != i));
			if (team_of(i) == team_of(j)) {
				continue;
			}
			REQUIRE(target_mask(i, j, ace, 17) == 1 << j);
			REQUIRE((target_mask(i, j, tackle, 0) == (1 << j)) == near);
		}
	}
	for (int edge : (int[]){ 0, 2 }) {
		const int far = 2 - edge, foe = FOES + edge;
		triple_fixture();
		cast_move(edge, 502, edge);
		REQUIRE(unit_at(edge)->index == far && unit_at(far)->index == edge && unit_at(1)->index == 1);
		cast_move(1, 502, 1);
		REQUIRE(!fight.hit && unit_at(1)->index == 1);
		cast_move(edge, 33, FOES + far);
		REQUIRE(!fight.hit && unit_at(edge)->p.pp[0] == tackle->pp - 1);
		REQUIRE(target_mask(edge, FOES + far, tackle, 89) == 1 << (FOES + far));
		cast_move(foe, 33, foe);
		REQUIRE(!fight.hit);
		cast_move(1, 266, 1);
		REQUIRE(target_mask(foe, FOES + 1, tackle, 0) == 2);
		triple_fixture();
		cast_move(1, 481, FOES + 1);
		REQUIRE(unit_at(foe)->p.hp < unit_at(foe)->before && unit_at(FOES + far)->p.hp < unit_at(FOES + far)->before);
		triple_fixture();
		cast_move(1, 481, foe);
		REQUIRE(unit_at(FOES + far)->p.hp == unit_at(FOES + far)->before && unit_at(FOES + 1)->p.hp < unit_at(FOES + 1)->before);
		triple_fixture();
		unit_at(1)->heal_block = 2;
		REQUIRE(allowed_targets(edge, puff, list) == 3 && list[0] == 1);
		REQUIRE(allowed_targets(1, puff, list) == 3);
		unit_at(1)->heal_block = 0;
		unit_at(edge)->heal_block = 2;
		REQUIRE(allowed_targets(1, puff, list) == 5);
		REQUIRE(allowed_targets(edge, puff, list) == 2);
		unit_at(edge)->p.hp = 1;
		cast_move(1, 676, edge);
		REQUIRE(!fight.hit && unit_at(edge)->p.hp == 1 && unit_at(1)->p.pp[0] == puff->pp - 1);
		cast_move(1, 676, FOES + edge);
		REQUIRE(fight.hit && unit_at(FOES + edge)->p.hp < unit_at(FOES + edge)->before);
		cast_move(1, 671, far);
		REQUIRE(target_mask(foe, 1, tackle, 0) == 2);
		REQUIRE(target_mask(foe, 1, ace, 17) == 1 << far);
		cast_move(1, 266, 1);
		REQUIRE(target_mask(foe, edge, tackle, 0) == 2);
		REQUIRE(target_mask(foe, edge, ace, 17) == 1 << far);
		triple_fixture();
		cast_move(1, 266, 1);
		cast_move(1, 671, edge);
		REQUIRE(target_mask(foe, 1, tackle, 0) == 1 << edge);
		switch_to(edge, 3, true);
		REQUIRE(!unit_at(edge)->redirect && target_mask(foe, edge, tackle, 0) == 2);
		triple_fixture();
		unit_at(far)->p.changed_ability = local_ability("Lightning Rod");
		const Move *bolt = moves + serial_index(85);
		REQUIRE(target_mask(foe, 1, bolt, 0) == 2);
		REQUIRE(target_mask(FOES + 1, edge, bolt, 0) == 1 << far);
		for (int j = FOES; j < FOES + 3; ++j) {
			unit_at(j)->p.changed_ability = local_ability("Pressure");
		}
		cast_move(edge, 57, FOES);
		REQUIRE(unit_at(edge)->p.pp[0] == surf->pp - 3);
		REQUIRE(unit_at(FOES + far)->p.hp == unit_at(FOES + far)->before);
		REQUIRE(unit_at(foe)->p.hp < unit_at(foe)->before);
		cast_move(1, 57, FOES);
		REQUIRE(unit_at(1)->p.pp[0] == surf->pp - 4);
		triple_fixture();
		cast_move(edge, 46, foe);
		REQUIRE(unit_at(foe)->index == 3 && fight.bench[edge].hp && !fight.bench[3].hp);
		for (int gift : (int[]){ 271, 415, 516 }) {
			for (int leave = 0; leave < 2; ++leave) {
				triple_fixture();
				unit_at(foe)->p.changed_ability = klutz;
				unit_at(foe)->held = seed;
				cast_move(far, 678, far);
				cast_move(1, 671, edge);
				if (leave) {
					switch_to(edge, 3, false);
				}
				cast_move(foe, gift, 1);
				REQUIRE(!unit_at(foe)->held && !unit_at(edge)->held && !unit_at(1)->held);
				REQUIRE(unit_at(leave ? 1 : edge)->spent == seed);
				REQUIRE(unit_at(1)->stage[4] == leave && unit_at(edge)->stage[4] == 1 - leave);
			}
		}
		triple_fixture();
		fight.plan[1] = Choice{ .actor = 1, .kind = CHANGE, .target = 3 };
		REQUIRE(reserved_actions(2, CHANGE, -1, 3) == 1);
		unit_at(edge)->held = seed;
		unit_at(edge)->wish = 2;
		unit_at(1)->stage[2] = 3;
		unit_at(foe)->trap = edge + 1;
		fight.total = 2;
		fight.order[0] = Choice{ .actor = 1, .kind = STRIKE, .target = foe };
		fight.order[1] = Choice{ .actor = foe, .kind = STRIKE, .target = edge };
		shift_center(edge);
		REQUIRE(unit_at(1)->index == edge && unit_at(1)->held == seed && !unit_at(1)->wish);
		REQUIRE(unit_at(edge)->index == 1 && unit_at(edge)->stage[2] == 3 && unit_at(edge)->wish == 2);
		REQUIRE(unit_at(foe)->trap == 2 && fight.order[0].actor == edge && fight.order[1].target == edge);
		save_team();
		REQUIRE(journey.partners[edge].held == seed);
		triple_fixture();
		for (int k : (int[]){ 1, far, FOES + 1, foe }) {
			unit_at(k)->p.hp = 0;
			fight.dead |= 1 << k;
		}
		center_survivors();
		REQUIRE(alive(1) && alive(FOES + 1) && !alive(edge) && !alive(FOES + far));
	}
	trainers[0] = prior;
	num_items = ni;
	num_abilities = na;
	trainer_id = -1;
}

// A called attack still owes its priority to the original action. Instruct
// starts a fresh action by the recipient and must not transfer Prankster.
static void exercise_called_priority() {
	const int was = num_abilities;
	const int prankster = local_ability("Prankster"), levitate = local_ability("Levitate");
	const int queen = local_ability("Queenly Majesty"), dazzling = local_ability("Dazzling");
	struct Trial {
		int serial, user, terrain, type, ability, guard;
		bool quick, hit;
	};
	// Nature Power calls Psychic on Psychic Terrain and Thunderbolt on
	// Electric Terrain. Copycat repeats Leafage, including against Dark.
	const Trial cases[] = {
		{ 267, -1, 10, 0, -1, 0, false, true },
		{ 267, prankster, 10, 0, -1, 0, false, false },
		{ 267, prankster, 10, 0, levitate, 0, false, true },
		{ 267, prankster, 7, 15, -1, 0, false, false },
		{ 267, -1, 7, 15, -1, 0, false, true },
		{ 383, prankster, 0, 15, -1, 0, false, false },
		{ 383, prankster, 0, 0, -1, queen, false, false },
		{ 383, prankster, 0, 0, -1, dazzling, false, false },
		{ 383, prankster, 0, 0, -1, 0, true, false },
		{ 383, -1, 0, 15, -1, 0, false, true },
		{ 383, prankster, 0, 0, -1, 0, false, true },
		{ 383, prankster, 10, 0, -1, 0, false, false },
	};
	for (int format = 1; format <= 3; ++format) {
		for (const Trial &test : cases) {
			if (format == 3) {
				triple_fixture();
			} else {
				fixture(format - 1);
			}
			const int pos = format == 3 ? 1 : 0, dst = FOES + pos;
			Unit *a = unit_at(pos), *b = unit_at(dst);
			a->p.changed_ability = test.user;
			b->p.changed_ability = test.ability;
			set_type(b, test.type);
			battle_terrain = test.terrain;
			if (test.guard) {
				unit_at(format == 1 ? dst : FOES + 1 - pos)->p.changed_ability = test.guard;
			}
			fight.side[1].quick = test.quick;
			fight.last = serial_index(670);
			const int serial = test.serial;
			cast_move(pos, serial, dst);
			REQUIRE((b->p.hp < b->before) == test.hit);
			REQUIRE(bool(fight.hit & (1 << dst)) == test.hit);
			REQUIRE(a->p.pp[0] == moves[serial_index(serial)].pp - 1);
		}
		if (format > 1) {
			if (format == 3) {
				triple_fixture();
			} else {
				fixture(1);
			}
			unit_at(0)->p.changed_ability = prankster;
			Unit *ally = unit_at(1), *b = unit_at(FOES + 1);
			ally->p.changed_ability = -1;
			set_type(b, 15);
			battle_terrain = 10;
			ally->last = serial_index(670);
			ally->lock_aim = FOES + 1;
			ally->turns = 0;
			teach(&ally->p, 0, ally->last);
			cast_move(0, 689, 1);
			REQUIRE(b->p.hp < b->before && ally->p.pp[0] == moves[serial_index(670)].pp - 1);
		}
	}
	num_abilities = was;
}

static void exercise_ai_targets() {
	const Trainer prior = trainers[0];
	const auto seed = rng;
	triple_fixture();
	trainers[0].ai = 0;
	// The center draws attacks, then a wing shifts with it. Score both
	// before and after the shift, even when attention no longer reaches.
	for (int pass = 0; pass < 3; ++pass) {
		if (pass == 1) {
			cast_move(0, 671, 1);
		} else if (pass == 2) {
			shift_center(0);
		}
		for (int i = FOES; i < end_of(1); ++i) {
			Partner *p = &unit_at(i)->p;
			teach(p, 0, serial_index(33));
			p->training.known[1] = 0;
			for (int j = 0; j < 16; ++j) {
				Choice c = ai_command(i);
				REQUIRE(c.kind == STRIKE && c.slot == 0 && alive(c.target) && !team_of(c.target));
				const Move *m = technique(p, 0);
				REQUIRE(in_range(i, c.target, m));
				int hit = target_mask(i, c.target, m, move_rule(m));
				REQUIRE(hit && !(hit & ~((1 << FOES) - 1)));
			}
		}
	}
	trainer_id = -1;
	for (int i = FOES; i < end_of(1); ++i) {
		Partner *p = &unit_at(i)->p;
		teach(p, 0, serial_index(270));
		teach(p, 1, serial_index(33));
		p->training.known[2] = 0;
		int selected = 0;
		for (int j = 0; j < 32; ++j) {
			Choice c = ai_command(i);
			REQUIRE(c.kind == STRIKE && (c.slot == 0 || c.slot == 1));
			if (c.slot < 0 || c.slot > 1) {
				break;
			}
			selected |= 1 << c.slot;
			REQUIRE(alive(c.target) && c.target != i && in_range(i, c.target, technique(p, c.slot)));
			REQUIRE(team_of(c.target) == (c.slot == 0));
		}
		REQUIRE(selected == 3);
	}
	trainers[0] = prior;
	rng = seed;
}
// Use the full move pack to exercise the selected page, PP and battle
// state together. Force the secondary roll only in this private diagnostic.
static void exercise_environment_moves() {
	const int ability_count = num_abilities, item_count = num_items;
	Map &map = maps[game.map];
	const int backdrop = map.backdrop, habitat = wild_kind;
	const auto environment = map.move_environment;
	const bool submerged = areas[game.map].underwater;
	areas[game.map].underwater = false;
	REQUIRE(!read_environment(&map, 5));
	REQUIRE(!read_environment(&map, unsigned(MoveEnvironment::Count) << 8));
	REQUIRE(!read_environment(&map, 0x10002));
	REQUIRE(map.backdrop == backdrop && map.move_environment == environment);
	const unsigned seed = rng;
	Move &secret = moves[serial_index(290)];
	const int chance = secret.chance;
	REQUIRE(chance == 30);
	secret.chance = 100;
	struct Trial {
		int tile, scene, encounter, visual, nature, type, condition, lower;
		bool flinch;
		int environment = 0;
	};
	const Trial cases[] = {
		{ 0, 0, GRASS, 302, 412, 4, SLEEPING, 0, false },
		{ 1, 0, GRASS, 34, 161, 0, PARALYZED, 0, false },
		{ 2, 0, CAVE, 189, 414, 8, 0, 6, false },
		{ 3, 0, GRASS, 189, 414, 8, 0, 6, false },
		{ 4, 0, SURF, 352, 56, 2, 0, 1, false },
		{ 5, 0, FISH, 352, 56, 2, 0, 1, false },
		{ 6, 0, GRASS, 302, 412, 4, SLEEPING, 0, false },
		{ 0, 1, GRASS, 189, 414, 8, 0, 6, false },
		{ 3, 2, CAVE, 88, 408, 12, 0, 0, true },
		{ 3, 3, GRASS, 34, 161, 0, PARALYZED, 0, false },
		{ 1, 4, GRASS, 419, 524, 5, FROZEN, 0, false },
		// All manual settings use a deliberately unrelated backdrop.
		{ 0, 2, GRASS, 34, 161, 0, PARALYZED, 0, false, 1 },
		{ 1, 3, GRASS, 302, 412, 4, SLEEPING, 0, false, 2 },
		{ 0, 2, GRASS, 189, 414, 8, 0, 6, false, 3 },
		{ 1, 3, CAVE, 88, 408, 12, 0, 0, true, 4 },
		{ 0, 2, GRASS, 352, 56, 2, 0, 1, false, 5 },
		{ 1, 0, GRASS, 419, 524, 5, FROZEN, 0, false, 6 },
		{ 3, 2, CAVE, 420, 58, 5, FROZEN, 0, false, 7 },
		{ 3, 2, CAVE, 510, 436, 1, BURNED, 0, false, 8 },
		{ 3, 2, CAVE, 425, 247, 13, 0, 0, true, 9 },
		{ 3, 2, CAVE, 16, 403, 9, 0, 5, false, 10 },
		{ 3, 2, CAVE, 129, 434, 14, 0, 0, true, 11 },
		{ 4, 1, SURF, 341, 426, 8, 0, 5, false, 12 },
		{ 1, 3, GRASS, 387, 227, 0, 0, 0, true, 13 },
		{ 0, 2, FISH, 352, 56, 2, 0, 1, false, 8 },
		{ 4, 2, GRASS, 352, 56, 2, 0, 1, false, 9 },
		{ 7, 2, CAVE, 84, 85, 3, PARALYZED, 0, false, 7 },
		{ 8, 1, FISH, 302, 412, 4, SLEEPING, 0, false, 8 },
		{ 9, 0, SURF, 584, 585, 17, 0, 3, false, 12 },
		{ 10, 3, GRASS, 93, 94, 10, 0, 5, false, 11 },
	};
	for (const Trial &t : cases) {
		fixture(1, 1);
		REQUIRE(read_environment(&map, t.scene | (t.environment << 8)));
		REQUIRE(map.backdrop == t.scene && int(map.move_environment) == t.environment);
		wild_kind = t.encounter;
		battle_terrain = t.tile;
		battle_weather = 0;
		Unit *a = unit_at(0), *b = unit_at(FOES);
		a->p.changed_ability = b->p.changed_ability = -1;
		set_type(a, 6);
		set_type(b, 0);
		b->p.battle_stats[2] = 500;
		cast_move(0, 290, FOES);
		REQUIRE(fight.hit == (1 << FOES) && b->p.hp < b->before && b->p.hp > 0);
		REQUIRE(active_presentation && active_presentation->matches(t.visual, false));
		REQUIRE(last_type == 0 && last_category == 0 && a->p.pp[0] == secret.pp - 1);
		REQUIRE(b->p.condition == t.condition && b->flinch == t.flinch);
		for (int stat = 1; stat <= 7; ++stat) {
			REQUIRE(b->stage[stat] == (stat == t.lower ? -1 : 0));
		}
		REQUIRE(!secret.stage && !secret.condition && !secret.flinch);
		REQUIRE(called_move(0, FOES, 173) == serial_index(t.nature));
		cast_move(0, 293, 0);
		REQUIRE(fight.hit == 1 && type_at(&a->p, 0) == t.type && type_at(&a->p, 1) < 0);
		cast_move(0, 293, 0);
		REQUIRE(a->failed && !fight.hit && !active_presentation);
	}
	fixture(0, 1);
	map.move_environment = MoveEnvironment::Encore;
	battle_terrain = 1;
	wild_kind = GRASS;
	unit_at(FOES)->last = serial_index(33);
	cast_move(0, 267, FOES);
	REQUIRE(unit_at(FOES)->encore == 3 && unit_at(FOES)->encore_id == serial_index(33));
	REQUIRE(active_presentation && active_presentation->matches(227, false));
	REQUIRE(unit_at(0)->p.pp[0] == moves[serial_index(267)].pp - 1);
	fixture(1, 1);
	map.move_environment = MoveEnvironment::Volcano;
	battle_terrain = 3;
	wild_kind = FISH;
	trainer_id = 0;
	REQUIRE(current_environment().nature == 436);
	areas[game.map].underwater = true;
	REQUIRE(current_environment().nature == 56 && current_environment().visual == 352);
	battle_terrain = 9;
	REQUIRE(current_environment().nature == 585);
	areas[game.map].underwater = false;
	// Nature Power borrows Lava Plume's spread targeting. Secret Power
	// borrows only Incinerate's visuals and remains a single-target hit.
	Trainer prior = trainers[0];
	for (int format = 1; format <= 3; ++format) {
		if (format == 3) {
			triple_fixture(1);
		} else {
			fixture(format - 1, 1);
		}
		const int actor = format == 3 ? 1 : 0;
		wild_kind = GRASS;
		battle_terrain = 3;
		battle_weather = 0;
		int targets = 0;
		for (int j = 0; j < LANES; ++j) {
			if (!alive(j)) {
				continue;
			}
			Unit *u = unit_at(j);
			u->p.changed_ability = -1;
			set_type(u, 0);
			u->p.battle_stats[4] = 500;
			if (j != actor) {
				targets |= 1 << j;
			}
		}
		cast_move(actor, 267, FOES);
		REQUIRE(fight.hit == targets && active_presentation && active_presentation->matches(436, false));
		REQUIRE(unit_at(actor)->p.pp[0] == moves[serial_index(267)].pp - 1);
	}
	trainers[0] = prior;
	fixture(0, 1);
	wild_kind = GRASS;
	battle_terrain = 3;
	unit_at(FOES)->p.changed_ability = -1;
	set_type(unit_at(FOES), FIRE_TYPE);
	cast_move(0, 290, FOES);
	REQUIRE(fight.hit && unit_at(FOES)->p.hp && !unit_at(FOES)->p.condition);
	map.move_environment = MoveEnvironment::Auto;
	map.backdrop = 0;
	fixture(1, 1);
	wild_kind = GRASS;
	battle_terrain = 2;
	Unit *a = unit_at(0), *b = unit_at(FOES);
	a->p.changed_ability = -1;
	b->p.changed_ability = -1;
	set_type(b, 0);
	cast_move(0, 267, FOES);
	REQUIRE(fight.hit == (1 << FOES) && unit_at(1)->p.hp == unit_at(1)->before);
	REQUIRE(active_presentation && active_presentation->matches(414, false));
	REQUIRE(a->p.pp[0] == moves[serial_index(267)].pp - 1);
	fight.side[0].rainbow = 2;
	REQUIRE(effect_multiplier(0, 197) == 1);
	a->p.changed_ability = local_ability("Serene Grace");
	REQUIRE(effect_multiplier(0, 197) == 2);
	for (Text ability : (Text[]){ "Shield Dust", "Keen Eye", "Clear Body" }) {
		fixture(0, 1);
		battle_terrain = 2;
		b->p.changed_ability = local_ability(ability);
		b->p.battle_stats[2] = 500;
		set_type(b, 0);
		cast_move(0, 290, FOES);
		REQUIRE(fight.hit && b->p.hp && !b->stage[6]);
	}
	fixture(0, 1);
	battle_terrain = 4;
	a->p.changed_ability = local_ability("Sheer Force");
	b->p.changed_ability = -1;
	b->p.battle_stats[2] = 500;
	set_type(b, 0);
	REQUIRE(check_power(290) == 91);
	cast_move(0, 290, FOES);
	REQUIRE(fight.hit && b->p.hp && !b->stage[1]);
	a->p.changed_ability = -1;
	set_type(a, 2);
	mix_type(a, 4);
	cast_move(0, 293, 0);
	REQUIRE(fight.hit && type_at(&a->p, 0) == 2 && type_at(&a->p, 2) < 0);
	set_type(a, 0);
	a->p.changed_ability = local_ability("Multitype");
	cast_move(0, 293, 0);
	REQUIRE(!fight.hit && !active_presentation && type_at(&a->p, 0) == 0);
	secret.chance = chance;
	map.backdrop = backdrop;
	map.move_environment = MoveEnvironment::Burial;
	wild_kind = GRASS;
	const int setters[] = { 604, 580, 581, 678 };
	for (int k = 0; k < 4; k++) {
		fixture(1, 1);
		battle_terrain = 1;
		a->held = local_item("Terrain Extender");
		cast_move(0, setters[k], 0);
		REQUIRE(battle_terrain == k + 7 && terrain_left == 8 && active_presentation);
		terrain_left = 2;
		cast_move(0, setters[k], 0);
		REQUIRE(a->failed && !active_presentation && !fight.hit && terrain_left == 2);
		REQUIRE(a->p.pp[0] == moves[serial_index(setters[k])].pp - 1);
		a->embargo = 2;
		cast_move(0, setters[(k + 1) % 4], 0);
		REQUIRE(battle_terrain == 7 + (k + 1) % 4 && terrain_left == 5);
		terrain_left = 1;
		arena_residual();
		REQUIRE(battle_terrain == tile_terrain() && !terrain_left);
		REQUIRE(current_environment().nature == (tile_terrain() == 4 ? 56 : 247));
	}
	map.move_environment = environment;
	areas[game.map].underwater = submerged;
	wild_kind = habitat;
	num_abilities = ability_count;
	num_items = item_count;
	rng = seed;
}
static void exercise_entrance_camera() {
	const float lens = focal_length(35.23f);
	const float pitch = -3.23f * TAU / 360;
	const float rolls[] = { 7.03f, -5.8f, -6.2f };
	for (float degrees : rolls) {
		float bank = degrees * TAU / 360;
		REQUIRE(entrance_pitch(.7f, 3.6f, pitch, bank, lens) == pitch);
		for (int i = 0; i <= 16; ++i) {
			float distance = 1.25f + i * .15f;
			float adjusted = entrance_pitch(.15f, distance, pitch, bank, lens);
			float middle = .15f + (distance - CAMERA_NEAR) * sinf(adjusted);
			float edge = CAMERA_NEAR * cosf(adjusted) / lens;
			float bottom = middle - edge * cosf(bank);
			float roll = edge * sinf(bank) / CAMERA_ASPECT;
			REQUIRE(bottom - roll > 0 && bottom + roll > 0 && adjusted >= pitch);
		}
	}
}

// Check the actual streamed corners and pose cache of the two test partners.
// Old projects without any socket descriptors still run the move trials.
static void exercise_attack_sockets() {
	// Authored joints use the same row-major 3x4 palette as vertices.
	const float matrices[24] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 1, 2, 0, 1, 0, 3, -1, 0, 0, 4 };
	const AttackSocket marker = { 1, AttackSocket::JOINT, .25f, .5f, .75f };
	Point pivot = posed_socket(marker, nullptr, matrices);
	REQUIRE(pivot.x == 2.75f && pivot.y == 3.5f && pivot.z == 3.75f);
	int before = cursor3d, old_mode = mode;
	for (int id = 0; id < 2; ++id) {
		int key = species[id].art;
		const TrainerMotion &rig = motions[key];
		if (!rig.mouth || key <= art_count) {
			continue;
		}
		REQUIRE(prepare_partners(false, id, -1));
		if (problem) {
			break;
		}
		mode = BATTLE;
		skin_count = 0;
		int slot = rig.slot[PET_SPECIAL].samples ? PET_SPECIAL : PET_IDLE;
		float sample = (rig.slot[slot].samples - 1) * .425f;
		int start = skin_vertices(key, slot, sample);
		REQUIRE(start >= 0 && skin_count == 1);
		if (start >= 0 && skin_count == 1) {
			REQUIRE(skin_vertices(key, slot, sample) == start && skin_count == 1);
			Mesh &mesh = meshes[key];
			const Point &p = frame_skins[0].mouth;
			if (rig.mouth->second != AttackSocket::JOINT) {
				const Point &a = stream[start + mesh.corner(rig.mouth->first)].p;
				const Point &b = stream[start + mesh.corner(rig.mouth->second)].p;
				REQUIRE(p.x == (a.x + b.x) * .5f && p.y == (a.y + b.y) * .5f && p.z == (a.z + b.z) * .5f);
			}
			// Compare a fractional sample with the original per-corner
			// path. Bypass the pose cache as well as the corner lookup.
			uint16_t *lookup = mesh.pose_source;
			uint16_t *indices = mesh.indices;
			REQUIRE(lookup);
			SkinRange saved = frame_skins[0];
			int next = cursor3d;
			skin_count = 0;
			mesh.pose_source = nullptr;
			mesh.indices = nullptr;
			int reference = skin_vertices(key, slot, sample);
			mesh.pose_source = lookup;
			mesh.indices = indices;
			bool identical = reference >= 0;
			for (int i = 0; i < mesh.n && identical; ++i) {
				int j = mesh.corner(i);
				identical = j <= i && mesh.corner(j) == j && !memcmp(stream + reference + i, stream + start + j, sizeof(WorldVertex));
			}
			REQUIRE(identical);
			REQUIRE(skin_count == 1 && !memcmp(&saved.mouth, &frame_skins[0].mouth, sizeof(Point)));
			REQUIRE(skin_count == 1 && !memcmp(&saved.contact, &frame_skins[0].contact, sizeof(Point)));
			cursor3d = next;
			frame_skins[0] = saved;
			skin_count = 1;
			int other = skin_vertices(key, slot, 0);
			REQUIRE(other >= 0 && other != start && skin_count == 2);
			REQUIRE(skin_count == 2 && frame_skins[0].sample == sample && frame_skins[1].sample == 0);
		}
		drop_partners();
		skin_count = 0;
		cursor3d = before;
	}
	mode = old_mode;
}

// Check every upgraded page while it is still in the shared stream buffer.
// An emitted particle must be visible only during its own half-open interval.
static int particle_pages, particle_births, curve_pages, curve_cues, color_cues, size_cues, alpha_cues;
static int motion_pages, drag_births, force_births;
static int dimension_pages, sized_cues, sized_births;
static int sampled_pages, sampled_cues, sampled_births;
static int paint_pages, paint_cues, paint_births, sampled_rgb, sampled_alpha;
static int rotation_pages, rotation_cues, rotation_births, rotation_modes[5];
static int path_pages, path_cues, path_births, velocity_cues, delta_cues, orbit_cues;
static int link_pages, link_cues, link_emitters, link_births, link_samples, link_bytes, link_releases;
static int rig_pages, rig_cues, rig_ticks, rig_poses, rig_weights, rig_bytes;
static int combiner_cues, clock_frames;
static int mesh_pages, mesh_tracks, mesh_repeats, mesh_delays, mesh_track_bytes;
static int uv_pages, uv_cues, uv_births, uv_offsets, uv_scales, uv_angles;
static int cycle_pages, sheet_cues, sheet_births, angle_cues, angle_births;
static int pose_pages, pose_cues, pose_births, plane_cues, scaled_orbits, animated_orbits;
static int repeat_cues, repeat_births, lifetime_cues, lifetime_births;
static int surface_modes[5], surface_pages, surface_frames, surface_hidden, surface_tinted;
static void exercise_particle_clock(const MovePresentation *fx) {
	if (fx && fx->ruby()) {
		AttackClock clock = {};
		clock.restart(123);
		bool complete = true;
		for (unsigned tick = 0; tick < 2 * fx->frames; ++tick) {
			complete &= !clock.advance(123 + tick * 500, 1000, fx->frames);
			const AttackSample s = clock.sample(fx->frames);
			complete &= s.frame == tick / 2 && (s.frame >= fx->impact) == (tick >= 2 * fx->impact);
			clock.presented(*fx);
		}
		REQUIRE(complete && clock.advance(123 + fx->frames * 1000, 1000, fx->frames));
		clock_frames += fx->frames;
		unsigned first = 0;
		bool painted = false;
		for (unsigned i = 0; i < fx->count; ++i) {
			const MoveCue &c = fx->cues()[i];
			if (c.mesh_material()) {
				painted = true;
				REQUIRE(c.count && c.material() >= 1 && c.material() <= 4);
				++surface_modes[c.material()];
				for (unsigned j = 0; j < unsigned(c.end - c.start); ++j) {
					const uint32_t rgba = fx->keys()[first + j].rgba;
					++surface_frames;
					surface_hidden += (rgba >> 24) == 0;
					surface_tinted += (rgba & 0xffffff) != 0xffffff;
				}
			}
			first += c.end - c.start;
		}
		surface_pages += painted;
	}
	if (fx && fx->linked()) {
		++link_pages;
		link_bytes += fx->link_table()[0];
		for (unsigned i = 0; i < fx->count; ++i) {
			const ParticleLink *r = fx->link(i);
			if (!r) {
				continue;
			}
			++link_cues;
			link_births += fx->runs()[i].count;
			if (i == r->first) {
				++link_emitters;
				link_samples += r->samples;
				link_releases += r->end < fx->cues()[i].end;
			}
			const auto v = r->sample((r->end - fx->cues()[i].start) * .5f);
			REQUIRE(fabsf(v.x) <= 16 && fabsf(v.y) <= 16 && fabsf(v.z) <= 16);
		}
	}
	if (fx && fx->skeletal()) {
		++rig_pages;
		rig_bytes += fx->skeleton_table()[0];
		for (unsigned i = 0; i < fx->count; ++i) {
			const AttackSkeleton *s = fx->skeleton(i);
			if (!s) {
				continue;
			}
			++rig_cues;
			rig_ticks += s->ticks;
			rig_poses += s->poses;
			rig_weights += s->blends;
			const MoveCue &cue = fx->cues()[i];
			AttackPose pose;
			pose.sample(*s, { unsigned(s->ticks / 4), .5f });
			const auto p = pose.apply(*s, 0, fx->points()[fx->faces()[cue.first]]);
			REQUIRE(fabsf(p.x) < 4096 && fabsf(p.y) < 4096 && fabsf(p.z) < 4096);
		}
	}
	if (fx && fx->meshed()) {
		++mesh_pages;
		mesh_track_bytes += fx->mesh_table()[0];
		for (unsigned i = 0; i < fx->count; ++i) {
			if (const MeshUV *mesh = fx->mesh_uv(i)) {
				// A valid offset alone cannot catch a transparent neighboring row.
				static uint16_t cell[64 * 64];
				const unsigned grid = fx->track()->grid;
				MeshUV::copy_tile(cell, reinterpret_cast<const uint16_t *>(fx->atlas()), grid, fx->cues()[i].tile);
				unsigned texels = 0;
				for (unsigned k = 0; k < 65536 / (grid * grid); ++k) {
					texels += (cell[k] & 15) != 0;
				}
				REQUIRE(texels > 0);
				if (const AttackCombiner *program = mesh->combiner()) {
					REQUIRE(program->valid());
					++combiner_cues;
				}
				++mesh_tracks;
				mesh_repeats += mesh->flags & 1;
				mesh_delays += mesh->delay != 0;
				const MoveCue &cue = fx->cues()[i];
				const MoveVertex &point = fx->points()[fx->faces()[cue.first]];
				const auto mapping = mesh->sample({ mesh->delay, .5f });
				REQUIRE(cue.count && fabsf(mapping.x(point)) <= 200 && fabsf(mapping.y(point)) <= 200);
			}
		}
	}
	if (!fx || !fx->particles()) {
		return;
	}
	++particle_pages;
	int prior_curves = curve_cues;
	motion_pages += fx->moving();
	dimension_pages += fx->dimensions();
	int prior_sizes = sampled_cues;
	int prior_paint = paint_cues;
	int prior_turns = rotation_cues;
	int prior_paths = path_cues;
	int prior_poses = pose_cues;
	int prior_cycles = sheet_cues + angle_cues;
	uv_pages += fx->textured();
	for (unsigned i = 0; i < fx->count; ++i) {
		const ParticleRun &run = fx->runs()[i];
		if (!run.enabled) {
			REQUIRE(fx->cues()[i].count || fx->cues()[i].scale == 256);
			continue;
		}
		if (const ParticleUV *uv = fx->uv(i)) {
			++uv_cues;
			uv_births += run.count;
			uv_offsets += uv->offset.count != 0;
			uv_scales += uv->scale.count != 0;
			uv_angles += uv->angle.count != 0;
			const auto &b = fx->launches()[run.first];
			const ParticleUVFrame frame = uv->sample(b.life * .5f, b.life, run.first);
			bool bounded = true;
			frame.polygons(false, false, uv->offset.count != 0, [&](const ParticleUVFrame::Vertex *poly, unsigned n) {
				for (unsigned j = 0; j < n; ++j) {
					bounded &= poly[j].u >= 0 && poly[j].u <= 1 && poly[j].v >= 0 && poly[j].v <= 1;
				}
			});
			REQUIRE(bounded);
		}
		if (const ParticleCycle *cycle = fx->cycle(i)) {
			if (cycle->count) {
				++sheet_cues;
				sheet_births += run.count;
				const auto &b = fx->launches()[run.first];
				unsigned cell = cycle->tile(b.life - .5f, b.life, run.first);
				REQUIRE(cell >= cycle->first && cell < unsigned(cycle->first + cycle->cells));
			}
			if (cycle->keys) {
				++angle_cues;
				angle_births += run.count;
				ParticleVector a = cycle->orientation(.5f);
				REQUIRE(fabsf(a.x) <= 64 && fabsf(a.y) <= 64 && fabsf(a.z) <= 64);
			}
		}
		if (const ParticlePose *p = fx->pose(i)) {
			++pose_cues;
			pose_births += run.count;
			if (p->count) {
				++plane_cues;
				auto frame = p->plane(.5f, run.first);
				auto v = frame.inverse(frame.right);
				REQUIRE(fabsf(v.x - 1) < .00001f && fabsf(v.y) < .00001f && fabsf(v.z) < .00001f);
			}
			if (p->scales) {
				++scaled_orbits;
				animated_orbits += p->scales > 1;
				REQUIRE(fx->orbits()[i].rate && p->scale_at(0).x == p->rows()[0].x);
			}
		}
		if (fx->paths() && (run.facing() || fx->orbits()[i].rate)) {
			++path_cues;
			path_births += run.count;
			velocity_cues += run.facing() == ParticleRun::VELOCITY;
			delta_cues += run.facing() == ParticleRun::DISPLACEMENT;
			orbit_cues += fx->orbits()[i].rate != 0;
			REQUIRE(run.sized() && run.count && fx->orbits()[i].valid());
		}
		if (run.rotating()) {
			const ParticleRotation *turn = run.turn(fx->launches());
			++rotation_cues;
			rotation_births += run.count;
			++rotation_modes[turn->mode];
			const float initial = turn->rotation(0, run.first);
			const float mid = turn->rotation(.5f, run.first);
			const float end = turn->rotation(1, run.first);
			REQUIRE(turn->cue == i && fabsf(mid - (initial + end) * .5f) < .00001f);
			REQUIRE(mid == turn->rotation(.5f, run.first));
		}
		if (fx->curved()) {
			const ParticleCurves &curves = fx->curves()[i];
			curve_cues += curves.mask != 0;
			alpha_cues += (curves.mask & ParticleCurves::ALPHA) != 0;
			size_cues += (curves.mask & (ParticleCurves::SIZE | ParticleCurves::SAMPLED_SIZE)) != 0;
			if (curves.mask & ParticleCurves::SAMPLED_SIZE) {
				++sampled_cues;
				sampled_births += run.count;
				const ParticleSizeTrack &series = curves.series;
				const ParticleLaunch *base = fx->launches();
				const ParticleSize *keys = series.data(base);
				const auto check = [&](float age, float phase, unsigned index) {
					const ParticleSize size = series.sample(base, age, phase);
					return size.x == keys[index].x && size.y == keys[index].y;
				};
				REQUIRE(check(0, 0, 0) && series.sample(base, .5f, .25f).valid());
				if (series.clock == ParticleSizeTrack::AGE) {
					REQUIRE(check(series.count + 1, .75f, series.count - 1));
				} else if (series.clock == ParticleSizeTrack::LIFE) {
					++lifetime_cues;
					lifetime_births += run.count;
					REQUIRE(check(2, 1, series.count - 1));
				} else {
					++repeat_cues;
					repeat_births += run.count;
					REQUIRE(check(series.clock, .5f, 0) && check(2 * series.clock, .75f, 0));
				}
			}
			if (curves.mask & ParticleCurves::PAINT) {
				++paint_cues;
				paint_births += run.count;
				const ParticleLaunch *base = fx->launches();
				if (curves.mask & ParticleCurves::SAMPLED_ALPHA) {
					++sampled_alpha;
					const float a = curves.sampled_opacity(base, 1.5f, .25f);
					REQUIRE(a >= 0 && a <= 1);
				}
				if (curves.mask & ParticleCurves::SAMPLED_RGB) {
					++sampled_rgb;
					const uint32_t tint = curves.sampled_tint(0x47000000, base, 0.f, 0.f, run.first);
					REQUIRE((tint >> 24) == 0x47);
					if (curves.rgb.clock == ParticleClock::PALETTE) {
						REQUIRE(tint == curves.sampled_tint(0x47000000, base, 2.5f, .75f, run.first));
					}
				}
			}
			color_cues += (curves.mask & ParticleCurves::COLOR) != 0;
			REQUIRE(curves.valid() && (curves.tint(0x47ffffff, .5f) >> 24) == 0x47);
		}
		if (run.sized()) {
			++sized_cues;
			sized_births += run.count;
		}
		particle_births += run.count;
		if (!run.count) {
			continue;
		}
		if (fx->moving()) {
			const ParticleMotion &m = fx->motions()[i];
			drag_births += m.drag < 1 ? run.count : 0;
			force_births += (m.force[0] || m.force[1] || m.force[2]) ? run.count : 0;
			const ParticleLaunch &b = fx->launches()[run.first + run.count - 1];
			REQUIRE(!b.live(b.born - .5f) && b.live(b.born) && b.live(b.born + b.life - .5f) && !b.live(b.born + b.life));
			ParticleSteps steps;
			ParticleWeights w = steps.at(.5f, m.drag);
			REQUIRE(w.speed == .5f && w.force == 0 && b.position(0, w, m) == b.origin[0] + b.velocity[0] * .5f);
			continue;
		}
		const ParticleBirth &b = fx->births()[run.first + run.count - 1];
		REQUIRE(!b.live(b.born - .5f) && b.live(b.born) && b.live(b.born + b.life - .5f) && !b.live(b.born + b.life));
		REQUIRE(b.position(0, .5f) * 512 == b.path[1][0] && b.position(2, 1.f) * 512 == b.path[2][2]);
	}
	cycle_pages += sheet_cues + angle_cues != prior_cycles;
	pose_pages += pose_cues != prior_poses;
	path_pages += path_cues != prior_paths;
	rotation_pages += rotation_cues != prior_turns;
	paint_pages += paint_cues != prior_paint;
	sampled_pages += sampled_cues != prior_sizes;
	curve_pages += curve_cues != prior_curves;
}

// Run these trials only with the full private Omega Ruby pack. Projects
// containing just the base profiles and the 54 additions remain valid.
static void exercise_ruby_attacks() {
	const int weather_move = serial_index(311);
	if (!find_variant(weather_move, 776)) {
		return;
	}
	const int previous_items = num_items;
	int count = 0;
	particle_pages = particle_births = 0;
	motion_pages = drag_births = force_births = 0;
	dimension_pages = sized_cues = sized_births = 0;
	sampled_pages = sampled_cues = sampled_births = 0;
	paint_pages = paint_cues = paint_births = sampled_rgb = sampled_alpha = 0;
	rotation_pages = rotation_cues = rotation_births = 0;
	path_pages = path_cues = path_births = velocity_cues = delta_cues = orbit_cues = 0;
	memset(surface_modes, 0, sizeof(surface_modes));
	surface_pages = surface_frames = surface_hidden = surface_tinted = 0;
	link_pages = link_cues = link_emitters = link_births = link_samples = link_bytes = link_releases = 0;
	rig_pages = rig_cues = rig_ticks = rig_poses = rig_weights = rig_bytes = 0;
	clock_frames = combiner_cues = 0;
	mesh_pages = mesh_tracks = mesh_repeats = mesh_delays = mesh_track_bytes = 0;
	uv_pages = uv_cues = uv_births = uv_offsets = uv_scales = uv_angles = 0;
	cycle_pages = sheet_cues = sheet_births = angle_cues = angle_births = 0;
	pose_pages = pose_cues = pose_births = plane_cues = scaled_orbits = animated_orbits = 0;
	for (int &mode : rotation_modes) {
		mode = 0;
	}
	repeat_cues = repeat_births = lifetime_cues = lifetime_births = 0;
	curve_pages = curve_cues = color_cues = size_cues = alpha_cues = 0;
	for (int serial = 1; serial <= 621; serial++) {
		int id = serial_index(serial);
		REQUIRE(id >= 0);
		if (id < 0) {
			return;
		}
		const MovePresentation *main = load_attack(id, false);
		REQUIRE(main && main->matches(serial, false, attack_camera[id]));
		exercise_particle_clock(main);
		count++;
		if (attack_pages[id][1].length) {
			const MovePresentation *charge = load_attack(id, true);
			REQUIRE(charge && charge->matches(serial, true));
			exercise_particle_clock(charge);
			count++;
		}
		for (const auto &entry : attack_variants[id]) {
			if (!entry.sequence) {
				continue;
			}
			const MovePresentation *fx = load_attack(id, false, entry.sequence);
			REQUIRE(fx && fx->matches(serial, false, entry.sequence));
			exercise_particle_clock(fx);
			count++;
		}
	}
	REQUIRE(count == 660 && clock_frames == 56589 && !stream_error);
	if (problem) {
		return;
	}
	ruby_pages = count;
	if (particle_pages) {
		REQUIRE(particle_pages == 643 && particle_births == 178708);
	}
	if (motion_pages) {
		REQUIRE(motion_pages == 643 && drag_births == 39622 && force_births == 26179);
	}
	if (dimension_pages) {
		REQUIRE(dimension_pages == 643);
		if (sampled_pages) {
			REQUIRE(sampled_pages == 175 && sampled_cues == 359 && sampled_births == 4837);
			REQUIRE(repeat_cues == 99 && repeat_births == 1643);
			REQUIRE(lifetime_cues == 4 && lifetime_births == 66);
			REQUIRE(sized_cues == 8522 && sized_births == particle_births);
		} else {
			REQUIRE(sized_cues == 8484 && sized_births == 178362);
		}
	}
	if (surface_pages) {
		REQUIRE(surface_pages == 77 && surface_modes[1] == 64 && surface_modes[2] == 131);
		REQUIRE(surface_modes[3] == 3 && surface_modes[4] == 10);
		REQUIRE(surface_frames == 10071 && surface_hidden == 327 && surface_tinted == 1477);
	}
	if (link_pages) {
		REQUIRE(link_pages == 32 && link_cues == 243 && link_emitters == 85 && link_releases == 7);
		REQUIRE(link_births == 2973 && link_samples == 1654 && link_bytes == 12288);
	}
	if (rig_pages) {
		REQUIRE(rig_pages == 58 && rig_cues == 145 && rig_bytes == 888804);
		REQUIRE(rig_ticks == 15428 && rig_poses == 8235 && rig_weights == 216);
	}
	if (mesh_pages) {
		REQUIRE(!combiner_cues || combiner_cues == 173);
		REQUIRE(mesh_pages == 76 && mesh_tracks == 206 && mesh_track_bytes == 36444 + combiner_cues * int(sizeof(AttackCombiner)));
		REQUIRE(mesh_repeats == 119 && mesh_delays == 6);
	}
	if (uv_pages) {
		REQUIRE(uv_pages == 70 && uv_cues == 164 && uv_births == 4627);
		REQUIRE(uv_offsets == 32 && uv_scales == 27 && uv_angles == 116);
	}
	if (cycle_pages) {
		REQUIRE(cycle_pages == 233 && sheet_cues == 1431 && sheet_births == 43653);
		REQUIRE(angle_cues == 294 && angle_births == 10086);
	}
	if (pose_pages) {
		REQUIRE(pose_pages == 261 && pose_cues == 1159 && pose_births == 19220);
		REQUIRE(plane_cues == 1040 && scaled_orbits == 119 && animated_orbits == 112);
	}
	if (path_pages) {
		REQUIRE(path_pages == 500 && path_cues == 2366 && path_births == 75368);
		REQUIRE(velocity_cues == 884 && delta_cues == 1190 && orbit_cues == 498);
	}
	if (rotation_pages) {
		REQUIRE(rotation_pages == 548 && rotation_cues == 3147 && rotation_births == 77549);
		REQUIRE(rotation_modes[0] == 2502 && rotation_modes[1] == 524 && rotation_modes[2] == 88 &&
				rotation_modes[3] == 16 && rotation_modes[4] == 17);
	}
	if (paint_pages) {
		REQUIRE(paint_pages == 68 && paint_cues == 190 && paint_births == 6386);
		REQUIRE(sampled_rgb == 126 && sampled_alpha == 68);
	}
	if (curve_pages) {
		REQUIRE(curve_pages == 640 && curve_cues == (paint_pages ? 7947 : sampled_pages ? 7917
																	: dimension_pages	? 7868
																						: 7857));
		REQUIRE(alpha_cues == 6541 && size_cues == (sampled_pages ? 7069 : dimension_pages ? 6710
																						   : 6603) &&
				color_cues == 2926);
	}
	exercise_entrance_camera();
	exercise_attack_sockets();
	if (problem) {
		return;
	}
	exercise_environment_moves();
	// Double Kick spends PP once. Its second presentation must use
	// the first hit's real endpoint and never rerun the damage routine.
	fixture(0, 1);
	cast_move(0, 24, FOES);
	phase = AFTER_MOVE;
	Unit *target = unit_at(FOES);
	int hp = target->p.hp, pp = unit_at(0)->p.pp[0];
	REQUIRE(move_hits == 2 && fight.hits[FOES].count == 2);
	beat(AFTER_MOVE, 1000);
	REQUIRE(!attack_result_visible());
	REQUIRE(arena_hp(FOES, 0) == target->before);
	REQUIRE(arena_hp(FOES, 1) == fight.hits[FOES].hp[0]);
	REQUIRE(replay_strike() && fight.strike == 1);
	REQUIRE(arena_hp(FOES, 0) == fight.hits[FOES].hp[0] && arena_hp(FOES, 1) == hp);
	REQUIRE(!replay_strike() && target->p.hp == hp && unit_at(0)->p.pp[0] == pp);
	REQUIRE(!attack_result_visible());
	// Force every frame late, including the multi-hit transition. Input
	// without a submitted scene cannot consume a second frame.
	const auto &timed = *active_presentation;
	const auto late = attack_clock.origin + uint64_t(timed.frames + 1) * SYSCLOCK_ARM11;
	for (unsigned i = 0; i < timed.frames; ++i) {
		REQUIRE(!attack_clock.advance(late, SYSCLOCK_ARM11, timed.frames));
		REQUIRE(attack_clock.frame == i && attack_result_visible() == (i >= timed.impact));
		attack_clock.presented(timed);
		REQUIRE(attack_clock.advance(late, SYSCLOCK_ARM11, timed.frames) == (i + 1 == timed.frames));
	}
	REQUIRE(attack_clock.frame == timed.frames);
	REQUIRE(attack_result_visible());
	fixture(0, 1);
	int prior_abilities = num_abilities;
	unit_at(0)->p.changed_ability = local_ability("Skill Link");
	REQUIRE(hit_total(0, moves + serial_index(3), 29) == 5);
	REQUIRE(hit_total(0, moves + serial_index(24), 44) == 2);
	num_abilities = prior_abilities;
	fixture(0, 1);
	roster.team[1].condition = PARALYZED;
	roster.team[2].id = 1;
	REQUIRE(beat_up_members(0) == 2 && beat_up_members(0, 1) == 1);
	roster.team[2].hp = 0;
	REQUIRE(beat_up_members(0) == 1);
	auto showing = [](unsigned sequence) {
		return active_presentation && active_presentation->ruby() && active_presentation->track()->sequence == sequence;
	};
	const int weather[] = { 430, 776, 773, 774, 775 };
	for (int i = 0; i < 5; i++) {
		fixture(0, 1);
		battle_weather = i;
		cast_move(0, 311, FOES);
		REQUIRE(showing(weather[i]) && last_type == weather_ball_type(i));
	}
	const int weather_moves[] = { 240, 241, 258, 201 };
	const Text weather_rocks[] = { "Damp Rock", "Heat Rock", "Icy Rock", "Smooth Rock" };
	for (int i = 0; i < 4; ++i) {
		fixture(0, 1);
		battle_weather = 0;
		Unit *user = unit_at(0);
		user->held = local_item(weather_rocks[i]);
		cast_move(0, weather_moves[i], FOES);
		REQUIRE(battle_weather == i + 1 && weather_left == 8 && showing(weather_moves[i] + 119));
		weather_left = 3;
		cast_move(0, weather_moves[i], FOES);
		REQUIRE(user->failed && !active_presentation && !fight.hit && weather_left == 3);
		REQUIRE(user->p.pp[0] + 1 == moves[serial_index(weather_moves[i])].pp);
		battle_weather = 0;
		user->embargo = 2;
		cast_move(0, weather_moves[i], FOES);
		REQUIRE(battle_weather == i + 1 && weather_left == 5);
	}
	const Text suppressors[] = { "Cloud Nine", "Air Lock" };
	for (Text suppressor : suppressors) {
		fixture(1, 1);
		battle_weather = 1;
		weather_left = 4;
		Unit *ally = unit_at(1);
		ally->p.changed_ability = local_ability(suppressor);
		REQUIRE(alive(1) && effective_weather() == 0);
		cast_move(0, 311, FOES);
		REQUIRE(showing(430) && last_type == 0 && battle_weather == 1 && weather_left == 4);
		cast_move(0, 240, FOES);
		REQUIRE(!active_presentation && weather_left == 4);
		ally->p.changed_ability = -1;
		cast_move(0, 311, FOES);
		REQUIRE(showing(776) && last_type == 2 && weather_left == 4);
	}
	num_abilities = prior_abilities;
	const Text drives[] = { "Douse Drive", "Shock Drive", "Burn Drive", "Chill Drive" };
	for (int i = 0; i < 4; i++) {
		fixture(0, 1);
		unit_at(0)->held = local_item(drives[i]);
		cast_move(0, 546, FOES);
		REQUIRE(showing(782 + i));
	}
	fixture(0, 1);
	fight.side[1].reflect = 3;
	cast_move(0, 280, FOES);
	REQUIRE(showing(770) && !fight.side[1].reflect);
	fixture(0, 1);
	unit_at(0)->p.type_override[0] = 14;
	cast_move(0, 174, FOES);
	REQUIRE(showing(768) && unit_at(FOES)->curse);
	fixture(0, 1);
	unit_at(0)->held = 0;
	unit_at(FOES)->held = local_item("Leftovers");
	cast_move(0, 343, FOES);
	REQUIRE(showing(778) && !unit_at(FOES)->held);
	const int future[] = { 248, 353 };
	for (int serial : future) {
		fixture(0, 1);
		Unit *target = unit_at(FOES);
		int hp = target->p.hp;
		cast_move(0, serial, FOES);
		REQUIRE(showing(serial + 119) && target->delayed == 3 && target->p.hp == hp);
		arena_residual();
		arena_residual();
		REQUIRE(target->delayed == 1 && !fight.effect_count);
		arena_residual();
		REQUIRE(!target->delayed && target->p.hp < hp && fight.effect_count == 1);
		REQUIRE(fight.effects[0].sequence == unsigned(serial == 248 ? 769 : 779) && fight.effects[0].recipients == (1 << FOES));
	}
	fixture(0, 1);
	cast_move(0, 153, FOES);
	REQUIRE(showing(272) && fight.effect_count == 1 && fight.effects[0].sequence == 767);
	fixture(0, 1);
	cast_move(0, 611, FOES);
	arena_residual();
	REQUIRE(fight.effect_count == 1 && fight.effects[0].sequence == 88);
	fixture(0, 1);
	cast_move(0, 117, FOES);
	REQUIRE(showing(236) && unit_at(0)->bide == 2);
	unit_at(0)->taken = 8;
	cast_move(0, 117, FOES);
	cast_move(0, 117, FOES);
	REQUIRE(showing(764));
	fixture(0, 1);
	fight.fusion = 336;
	cast_move(0, 558, FOES);
	REQUIRE(showing(788));
	fixture(0, 1);
	fight.fusion = 335;
	cast_move(0, 559, FOES);
	REQUIRE(showing(789));
	num_items = previous_items;
	active_presentation = nullptr;
}
static void verify_multi(void) {
	REQUIRE(advanced && num_species >= 2 && num_moves == 675 && ruby_terrain);
	if (!problem) {
		rng = 304831;
		if (psychic_art) {
			const MovePresentation *packet = moves[serial_index(678)].presentation;
			REQUIRE(packet && packet->terrain() == psychic_art);
			REQUIRE(MovePresentation::valid_field(psychic_art));
			const unsigned length = psychic_art - reinterpret_cast<const uint8_t *>(packet) + MovePresentation::FIELD_BYTES;
			REQUIRE(packet->valid(length));
			REQUIRE(!packet->valid(length - 4) && !packet->valid(length + 4));
		}
		exercise_new();
		if (!problem) {
			exercise_interactions();
			if (!problem) {
				exercise_move_data();
			}
			if (!problem) {
				exercise_prerequisites();
				exercise_stat_transfer();
				exercise_trap_switching();
				exercise_triples();
				exercise_called_priority();
				exercise_ai_targets();
				if (!problem) {
					exercise_ruby_attacks();
				}
			}
		}
	}
	arena_active = false;
	phase = READY;
	char line[150];
	if (problem) {
		snprintf(line, sizeof line, "Lines %d, %d. Move %d / %d.", problem, additional, bad, now);
	} else if (dimension_pages) {
		snprintf(line, sizeof line, "%d checks passed. %d moves, %d pages. %d sized cues.", tests_run, num_moves, ruby_pages, sized_cues);
	} else if (motion_pages) {
		snprintf(line, sizeof line, "%d checks passed. %d moves, %d pages. %d motion paths.", tests_run, num_moves, ruby_pages, particle_births);
	} else if (curve_pages) {
		snprintf(line, sizeof line, "%d checks passed. %d moves, %d pages. %d cues with curves.", tests_run, num_moves, ruby_pages, curve_cues);
	} else if (particle_pages) {
		snprintf(line, sizeof line, "%d checks passed. %d moves, %d pages. %d particle births.", tests_run, num_moves, ruby_pages, particle_births);
	} else if (ruby_pages) {
		snprintf(line, sizeof line, "%d checks passed. %d moves, %d attack pages. Terrain, weather, targeting.", tests_run, num_moves, ruby_pages);
	} else {
		snprintf(line, sizeof line, "%d checks passed. %d moves, %d effect IDs. Switch, redirect, transfer, triples.", tests_run, catalog, distinct);
	}
	say(problem ? "Move check failed" : "Move checks passed", line, FIELD);
}
// Select at the results screen runs the same seeded trials with or
// without the motion table. Use the ordinary arena queue and draw path.
enum class MovePreview { MOTION,
	SIZE,
	TIMING,
	COLOR,
	ROTATION,
	PATHS,
	TUMBLE,
	CYCLES,
	TEXTURE,
	MESH,
	SKELETON,
	LINKS,
	MATERIAL,
	COMBINERS,
	CENTER };
static bool log_frame_timing(MovePreview preview) {
	return preview == MovePreview::COMBINERS || preview == MovePreview::CENTER;
}
static void preview_motion(MovePreview preview) {
	static const struct Trial {
		int serial, lanes;
	} trials[] = { { 75, 1 }, { 127, 1 }, { 488, 1 }, { 315, 1 }, { 284, 2 }, { 618, 2 }, { 616, 2 }, { 434, 3 }, { 284, 3 } };
	// L + Select covers sampled sparks, seeds, smoke and expanding rings.
	static const Trial sampled[] = { { 1, 1 }, { 6, 1 }, { 73, 1 }, { 424, 1 }, { 419, 1 }, { 59, 2 }, { 157, 2 }, { 257, 2 }, { 153, 3 } };
	// R + Select exercises repeating and lifetime-based changes in size.
	static const Trial timed[] = { { 268, 1 }, { 237, 1 }, { 147, 1 }, { 69, 1 }, { 94, 1 }, { 314, 2 }, { 469, 2 }, { 570, 2 }, { 620, 3 } };
	// Both shoulders + Select cover sampled RGB and opacity, including simultaneous tracks.
	static const Trial color[] = { { 60, 1 }, { 58, 1 }, { 62, 1 }, { 147, 1 }, { 322, 1 }, { 75, 2 }, { 257, 2 }, { 574, 2 }, { 591, 3 } };
	// Start + Select covers rotation in singles, doubles and triples.
	static const Trial rotation[] = { { 437, 1 }, { 204, 1 }, { 319, 1 }, { 202, 1 }, { 177, 1 }, { 547, 2 }, { 157, 2 }, { 572, 2 }, { 153, 3 } };
	// X + Select covers velocity, displacement and orbit, including spread moves.
	static const Trial paths[] = { { 172, 1 }, { 56, 1 }, { 408, 1 }, { 202, 1 }, { 529, 1 }, { 62, 2 }, { 239, 2 }, { 314, 2 }, { 323, 3 } };
	// Y + Select checks tilted planes, tumbling leaves and elliptical orbits.
	static const Trial tumble[] = { { 360, 1 }, { 514, 1 }, { 520, 1 }, { 349, 1 }, { 557, 1 }, { 307, 2 }, { 542, 2 }, { 616, 2 }, { 572, 3 } };
	// X + Y + Select covers sheet clocks and animated emitter angles.
	static const Trial cycles[] = { { 172, 1 }, { 47, 1 }, { 521, 1 }, { 360, 1 }, { 126, 1 }, { 57, 2 }, { 542, 2 }, { 435, 2 }, { 572, 3 } };
	// L + X + Select covers scrolling, rotating and mirrored texture coordinates.
	static const Trial texture[] = { { 9, 1 }, { 55, 1 }, { 160, 1 }, { 149, 1 }, { 404, 1 }, { 482, 2 }, { 59, 2 }, { 222, 2 }, { 435, 3 } };
	// R + X + Select checks scrolling mesh surfaces and wrapped texture seams.
	static const Trial mesh[] = { { 10, 1 }, { 8, 1 }, { 113, 1 }, { 421, 1 }, { 63, 1 }, { 239, 2 }, { 330, 2 }, { 536, 2 }, { 57, 3 } };
	// R + Y + Select covers rigid joints, weighted skinning and looping motion.
	static const Trial skeleton[] = { { 44, 1 }, { 12, 1 }, { 14, 1 }, { 32, 1 }, { 338, 1 }, { 330, 2 }, { 89, 2 }, { 222, 2 }, { 57, 3 } };
	// L + Y + Select checks particles attached to moving attack models.
	static const Trial links[] = { { 246, 1 }, { 134, 1 }, { 14, 1 }, { 110, 1 }, { 348, 1 }, { 317, 2 }, { 408, 2 }, { 480, 2 }, { 621, 3 } };
	// L + R + Y + Select covers material colors and animated texture sampling.
	static const Trial material[] = { { 136, 1 }, { 621, 1 }, { 8, 1 }, { 421, 1 }, { 136, 2 }, { 621, 2 }, { 330, 2 }, { 136, 3 }, { 621, 3 } };
	// L + R + X + Select compares texture combinations and hit timing.
	static const Trial combiners[] = { { 10, 1 }, { 302, 1 }, { 63, 1 }, { 8, 1 }, { 113, 2 }, { 524, 2 }, { 330, 2 }, { 421, 3 }, { 57, 3 } };
	// L + R + Start + Select tests dense effects from the middle lane.
	static const Trial center[] = { { 57, 3 }, { 126, 3 }, { 485, 3 }, { 523, 3 }, { 284, 3 }, { 89, 3 }, { 540, 3 }, { 323, 3 }, { 449, 3 } };
	static_assert(sizeof(trials) == sizeof(center));
	static_assert(sizeof(trials) == sizeof(sampled) && sizeof(trials) == sizeof(timed) &&
			sizeof(trials) == sizeof(color) && sizeof(trials) == sizeof(rotation) && sizeof(trials) == sizeof(paths) && sizeof(trials) == sizeof(tumble) && sizeof(trials) == sizeof(cycles) && sizeof(trials) == sizeof(texture) && sizeof(trials) == sizeof(mesh) && sizeof(trials) == sizeof(skeleton) && sizeof(trials) == sizeof(links) && sizeof(trials) == sizeof(material) && sizeof(trials) == sizeof(combiners));
	static unsigned index;
	static enum { BEGIN,
		INTRO,
		PLAYING,
		BETWEEN,
		FINISHED } state;
	static uint32_t since;
	if (state == FINISHED) {
		return;
	}
	const Trial *sets[] = { trials, sampled, timed, color, rotation, paths, tumble, cycles, texture, mesh, skeleton, links, material, combiners, center };
	const auto &test = sets[unsigned(preview)][index];
	if (state == BEGIN) {
		rng = 304831 + test.serial;
		if (test.lanes == 3) {
			triple_fixture(1);
		} else {
			fixture(test.lanes - 1, 1, 0);
		}
		state = INTRO;
	} else if (state == INTRO && phase == READY) {
		if (clock_ms - command_start < 350) {
			return;
		}
		// Do not leave a gap before the preview move on a short learnset.
		const int lane = preview == MovePreview::CENTER ? 1 : 0;
		const int actor = FOES + lane;
		Partner &attacker = unit_at(actor)->p;
		if (preview == MovePreview::CENTER && test.serial == 485) {
			// Synchronoise only hits partners that share a type with the user.
			for (int i = 0; i < FOES; ++i) {
				mix_type(unit_at(i), type_at(&attacker, 0));
			}
		}
		int slot = min2(3, slots(&attacker));
		teach(&attacker, slot, serial_index(test.serial));
		fight.post = false;
		fight.total = fight.current = 0;
		unit_at(actor)->done = false;
		// Use a repeatable hit so the material preview includes the impact.
		if (log_frame_timing(preview) || (preview == MovePreview::MATERIAL && test.serial == 136)) {
			rng = 5;
		}
		queue_action(Choice{ .actor = actor, .kind = STRIKE, .slot = slot, .target = lane });
		arena_next();
		state = PLAYING;
	} else if (state == PLAYING && phase != AFTER_MOVE) {
		state = BETWEEN;
		since = clock_ms;
	} else if (state == BETWEEN && clock_ms - since >= 650) {
		if (++index == sizeof(trials) / sizeof(*trials)) {
			state = FINISHED;
			const char *path = preview == MovePreview::CENTER ? "/mte-center-frames.csv" : "/mte-attack-frames.csv";
			if (log_frame_timing(preview) && !export_results(path)) {
				say("Motion checks", "Frame log failed.", FIELD);
				return;
			}
			say("Motion checks", "Playback complete.", FIELD);
		} else {
			state = BEGIN;
		}
	}
}

extern "C" int play(Pixel *upper, Pixel *lower, uint32_t held, int tx, int ty) {
	// A opens a double, Y a triple and R a single for screen and controller checks.
	static bool interactive, preview;
	static MovePreview selection;
	int r = application_play(upper, lower, interactive ? held : 0, tx, ty);
	if (frame > 30 && !problem && ruby_pages && !interactive && !preview && (held & KEY_SELECT)) {
		if ((held & (KEY_L | KEY_R)) == (KEY_L | KEY_R) && (held & (KEY_START | KEY_X))) {
			selection = held & KEY_START ? MovePreview::CENTER : MovePreview::COMBINERS;
			log_size = snprintf(result_log, sizeof result_log, "Refresh,Sequence,Lanes,Frame,Impact,Visible,FractionQ16,Cap\n");
		} else if ((held & (KEY_L | KEY_R | KEY_Y)) == (KEY_L | KEY_R | KEY_Y)) {
			selection = MovePreview::MATERIAL;
		} else if ((held & (KEY_L | KEY_Y)) == (KEY_L | KEY_Y)) {
			selection = MovePreview::LINKS;
		} else if ((held & (KEY_R | KEY_Y)) == (KEY_R | KEY_Y)) {
			selection = MovePreview::SKELETON;
		} else if ((held & (KEY_R | KEY_X)) == (KEY_R | KEY_X)) {
			selection = MovePreview::MESH;
		} else if ((held & (KEY_L | KEY_X)) == (KEY_L | KEY_X)) {
			selection = MovePreview::TEXTURE;
		} else if ((held & (KEY_X | KEY_Y)) == (KEY_X | KEY_Y)) {
			selection = MovePreview::CYCLES;
		} else if (held & KEY_Y) {
			selection = MovePreview::TUMBLE;
		} else if (held & KEY_X) {
			selection = MovePreview::PATHS;
		} else if (held & KEY_START) {
			selection = MovePreview::ROTATION;
		} else if ((held & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) {
			selection = MovePreview::COLOR;
		} else {
			selection = held & KEY_R ? MovePreview::TIMING : held & KEY_L ? MovePreview::SIZE
																		  : MovePreview::MOTION;
		}
		preview = true;
	}
	if (preview) {
		if (log_frame_timing(selection) && r != PLAY_HOLD && mode == BATTLE && playing_attack()) {
			const auto &page = *active_presentation;
			int len = snprintf(result_log + log_size, sizeof result_log - log_size, "%u,%u,%d,%u,%u,%d,%u,%d\n",
					unsigned(frame), unsigned(page.track()->sequence), fight.foes, attack_clock.frame, unsigned(page.impact), int(attack_result_visible()),
					unsigned(attack_clock.fraction * 65536.f), limit_fps ? 40 : 60);
			if (len <= 0 || size_t(len) >= sizeof result_log - log_size) {
				say("Motion checks", "Frame log full.", FIELD);
				preview = false;
				problem = __LINE__;
				return r;
			}
			log_size += len;
		}
		preview_motion(selection);
		return r;
	}
	if (frame > 30 && !problem && !interactive && (held & (KEY_Y | KEY_R | KEY_A))) {
		// Set the opponent before battle_intro chooses its name and artwork.
		// The active battler and any reserves must inherit that species' data.
		if (held & KEY_Y) {
			triple_fixture(1);
		} else {
			// Hold B at entry to view the other model's face during launch.
			bool swap = held & KEY_B;
			fixture(held & KEY_R ? 0 : 1, swap ? 0 : 1, swap ? 1 : 0);
		}
		for (int k = 0; k < 6; ++k) {
			if (!alive(k)) {
				continue;
			}
			Unit *u = unit_at(k);
			for (int i = 0; i < 4; ++i) {
				teach(&u->p, i, serial_index((int[]){ 671, 676, 678, 33 }[i]));
			}
		}
		interactive = true;
	}
	// Start previews Pollen Puff. Select previews Secret Power in the
	// current environment. Hold R with Select for Nature Power or with
	// Start for Water Gun. Add Y for Ice Beam, Left for Bubble Beam,
	// Up for Blizzard or Right for Flamethrower. Down, B and A preview
	// the per-particle colors in Shadow Ball, Overheat and Draco Meteor.
	if (interactive && arena_active && phase == READY && (held & (KEY_START | KEY_SELECT)) && alive(FOES) && alive(0)) {
		int slot = (held & (KEY_SELECT | KEY_R)) ? 3 : 1;
		if (slot == 3) {
			int serial = held & KEY_START ? 55 : held & KEY_R ? 267
															  : 290;
			if (serial == 55) {
				serial = held & KEY_DOWN ? 247 : held & KEY_B ? 315
						: held & KEY_A						  ? 434
						: held & KEY_Y						  ? 58
						: held & KEY_LEFT					  ? 61
						: held & KEY_UP						  ? 59
						: held & KEY_RIGHT					  ? 53
															  : 55;
			}
			teach(&unit_at(FOES)->p, slot, serial_index(serial));
		}
		fight.post = false;
		fight.total = fight.current = 0;
		unit_at(FOES)->done = false;
		queue_action(Choice{ .actor = FOES, .kind = STRIKE, .slot = slot, .target = 0 });
		arena_next();
	}
	// Visual probes are restricted to the gameplay-check application.
	if (interactive && (held & KEY_X) && battle_terrain != 10) {
		cast_move(0, 678, 0);
	}
	if (interactive && (held & KEY_L) && battle_terrain != 7) {
		cast_move(0, 604, 0);
	}
	if (frame == 6) {
		verify_multi();
	}
	return r;
}
