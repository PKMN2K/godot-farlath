/**************************************************************************/
/*  move_effects.h                                                        */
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

#ifndef MOVE_EFFECTS_H
#define MOVE_EFFECTS_H

// The local profile reader supplies an effect identifier and independent
// hit, type, priority, stage, status, drain, recoil and targeting fields.
static int move_rule(const Move *m) {
	if (m == &fallback) {
		return 254;
	}
	if (m->routine) {
		return m->routine;
	}
	static const int effects[] = { 0, 17, 43, 101, 111, 32, 29, 33, 136, 137, 115, 164 };
	return effects[m->skill];
}
static int serial_index(int serial) {
	for (int i = 0; i < num_moves; i++) {
		if (moves[i].serial == serial) {
			return i;
		}
	}
	return -1;
}
// A later phase stores its identity, never a pointer into the shared page.
static void queue_effect(int id, int pos, int recipients, unsigned sequence) {
	if (!recipients || unsigned(pos) >= LANES || fight.effect_count >= 2 * LANES || !find_variant(id, sequence)) {
		return;
	}
	fight.effects[fight.effect_count++] = { id, pos, recipients, sequence };
}
static bool is_berry(int held) {
	if (!held) {
		return false;
	}
	int k = items[held - 1].param;
	return items[held - 1].effect == HOLD && (k == ORAN || k == SITRUS || k == LUM);
}
static bool ignores_defender(const Unit *u) {
	return named_ability(u, "Mold Breaker") || named_ability(u, "Teravolt") || named_ability(u, "Turboblaze");
}
static bool sticky(const Unit *user, const Unit *target) {
	return target->p.hp && target->held && named_ability(target, "Sticky Hold") && !ignores_defender(user);
}
static bool protected_item(Unit *u) {
	return u->held && u->held == species[u->base].stone;
}
static void clear_hazards(TeamSide *s) {
	s->rock = s->web = s->spikes = s->toxic = 0;
}
static int boosts(Unit *u) {
	int n = 0;
	for (int i = 1; i <= 7; i++) {
		n += max2(0, u->stage[i]);
	}
	return n;
}
static void set_type(Unit *u, int type) {
	u->p.type_override[0] = type + 1;
	u->p.type_override[1] = u->p.type_override[2] = 0;
}
static void mix_type(Unit *u, int type) {
	if (has_type(&u->p, type)) {
		return;
	}
	int a = type_at(&u->p, 0), b = type_at(&u->p, 1);
	u->p.type_override[0] = a + 1;
	u->p.type_override[1] = b + 1;
	u->p.type_override[2] = type + 1;
}
static bool on_ground(const Unit *u, bool ignore = false) {
	if (fight.gravity || u->grounded || u->root || active_item(u, "Iron Ball")) {
		return true;
	}
	return !u->levitate && !u->telekinesis && !active_item(u, "Air Balloon") &&
			(ignore || !named_ability(u, "Levitate")) && (!has_type(&u->p, 9) || u->roost);
}
static bool terrain_grounded(const Partner *p) {
	if (arena_active) {
		for (const Unit &u : fight.u) {
			if (&u.p == p) {
				return on_ground(&u);
			}
		}
	}
	return !has_type(p, 9) && strcmp(ability_of(p)->name, "Levitate") != 0;
}
// Heal Block can start between target selection and the user's action.
// Only the user loses the ally target. A blocked recipient costs PP and rejects the heal at resolution.
static bool puff_restricted(int pos, int target, const Move &m) {
	return m.routine == 393 && target >= 0 && target < LANES && team_of(pos) == team_of(target) &&
			unit_at(pos)->heal_block;
}

static int move_priority(const Unit *u, const Move *m) {
	if (m->category == 2 && named_ability(u, "Prankster")) {
		return m->priority + 1;
	}
	if (m->type == 9 && u->p.hp == ceiling_hp(&u->p) && named_ability(u, "Gale Wings")) {
		return m->priority + 1;
	}
	if ((m->flags & 0x1000) && named_ability(u, "Triage")) {
		return m->priority + 3;
	}
	return m->priority;
}
// Effects removable by Sheer Force or Shield Dust.
static bool regular_secondary(const Move *m) {
	if (m->routine == 197) { // Secret Power
		return true;
	}
	switch (m->serial) {
		case 662:
		case 664:
		case 675:
		case 677:
		case 679:
		case 680:
		case 688:
		case 708:
		case 710:
		case 716:
			return true;
		default:
			return false;
	}
}
static int effect_multiplier(int pos, int rule) {
	bool grace = named_ability(unit_at(pos), "Serene Grace");
	// Secret Power benefits from Serene Grace, never the pledge rainbow.
	bool rainbow = rule != 197 && fight.side[team_of(pos)].rainbow != 0;
	// The pledge rainbow and Serene Grace do not stack on flinch chances.
	return grace && rainbow && rule != 31 ? 4 : (grace || rainbow ? 2 : 1);
}
static void rearrange(int target, bool early) {
	for (int j = fight.current; j < fight.total; j++) {
		if (fight.order[j].actor == target) {
			Choice c = fight.order[j];
			if (early) {
				for (int k = j; k > fight.current; k--) {
					fight.order[k] = fight.order[k - 1];
				}
				fight.order[fight.current] = c;
			} else {
				for (int k = j; k + 1 < fight.total; k++) {
					fight.order[k] = fight.order[k + 1];
				}
				fight.order[fight.total - 1] = c;
			}
			break;
		}
	}
}
static int actor_ability(const Unit *u) {
	const Ability *a = ability_of(&u->p);
	return u->p.changed_ability < 0 ? -1 : (int)(a - abilities) + 1;
}
static int by_ability_name(Text name) {
	for (int i = 0; i < num_abilities; i++) {
		if (!strcmp(name, abilities[i].name)) {
			return i + 1;
		}
	}
	return -1;
}
static void clear_status(Unit *u) {
	u->p.condition = u->p.turns = 0;
	u->nightmare = false;
}
static int terrain_move_kind(int rule) {
	switch (rule) {
		case 368:
			return 7;
		case 351:
			return 8;
		case 352:
			return 9;
		case 394:
			return 10;
		default:
			return -1;
	}
}

// Move serials are stable across project imports. The terrain effect
// overrides the encounter environment, even for an airborne user.
struct EnvironmentMoves {
	int nature, camouflage, visual;
	int condition = 0, lower = 0;
	bool flinch = false;
};
static MoveEnvironment map_environment(const Map &map, int terrain) {
	using Env = MoveEnvironment;
	// An underwater trainer can stand on a non-water tile. Never reuse
	// the previous wild encounter's method during a trainer battle.
	if (areas[game.map].underwater) {
		return Env::Water;
	}
	if (map.move_environment == Env::Marsh) {
		return Env::Marsh;
	}
	if (terrain == 4 || (trainer_id < 0 && (wild_kind == SURF || wild_kind == FISH))) {
		return Env::Water;
	}
	if (map.move_environment != Env::Auto) {
		return map.move_environment;
	}
	switch (map.backdrop) {
		case 1:
			return Env::Sand;
		case 2:
			return Env::Cave;
		case 3:
			return Env::Plain;
		case 4:
			return Env::Snow;
	}
	// Meadows may include paths, sand, rocky ground and bridges.
	if (terrain == 2 || terrain == 3) {
		return Env::Sand;
	}
	return terrain == 0 || terrain == 6 ? Env::Grass : Env::Plain;
}
static EnvironmentMoves current_environment() {
	using Env = MoveEnvironment;
	switch (battle_terrain) {
		case 7:
			return { 85, ELECTRIC_TYPE, 84, PARALYZED };
		case 8:
			return { 412, 4, 302, SLEEPING };
		case 9:
			return { 585, 17, 584, 0, 3 };
		case 10:
			return { 94, 10, 93, 0, 5 };
	}
	switch (map_environment(maps[game.map], battle_terrain)) {
		case Env::Grass:
			return { 412, 4, 302, SLEEPING };
		case Env::Sand:
			return { 414, 8, 189, 0, 6 };
		case Env::Cave:
			return { 408, 12, 88, 0, 0, true };
		case Env::Water:
			return { 56, 2, 352, 0, 1 };
		case Env::Snow:
			return { 524, ICE_TYPE, 419, FROZEN };
		case Env::Ice:
			return { 58, ICE_TYPE, 420, FROZEN };
		case Env::Volcano:
			return { 436, FIRE_TYPE, 510, BURNED };
		case Env::Burial:
			return { 247, 13, 425, 0, 0, true };
		case Env::Sky:
			return { 403, 9, 16, 0, 5 };
		case Env::Space:
			return { 434, 14, 129, 0, 0, true };
		case Env::Marsh:
			return { 426, 8, 341, 0, 5 };
		// Rev 2 has a distinct Encore row. No stock map is assumed to use it.
		case Env::Encore:
			return { 227, 0, 387, 0, 0, true };
		default:
			return { 161, 0, 34, PARALYZED };
	}
}
static bool can_camouflage(const Unit *u) {
	return !named_ability(u, "Multitype") && !named_ability(u, "RKS System") &&
			(type_at(&u->p, 0) != current_environment().camouflage || type_at(&u->p, 1) >= 0 || type_at(&u->p, 2) >= 0);
}
// Change only this action's copy. Reuse the ordinary status, stat and
// flinch checks, retaining the project's configured secondary chance.
static int prepare_secret_power(Move &move, EnvironmentMoves env) {
	move.condition = env.condition;
	move.stage = env.lower;
	move.change = env.lower ? -1 : 0;
	move.flinch = env.flinch ? move.chance : 0;
	return env.visual;
}
static int weather_move_kind(int rule) {
	switch (rule) {
		case 115:
			return 4;
		case 136:
			return 1;
		case 137:
			return 2;
		case 164:
			return 3;
		default:
			return -1;
	}
}
static void change_climate(int weather_kind, int terrain, int source) {
	if (weather_kind >= 0) {
		battle_weather = weather_kind;
		weather_left = 5;
		if (alive(source)) {
			const Unit *u = unit_at(source);
			weather_left = weather_duration(weather_kind, &u->p, u->held, fight.magic || u->embargo);
		}
	} else {
		if (terrain == battle_terrain && terrain >= 7) {
			return;
		}
		battle_terrain = terrain;
		terrain_left = alive(source) && active_item(unit_at(source), "Terrain Extender") ? 8 : 5;
	}
	for (int i = 0; i < LANES; i++) {
		arena_event(i, weather_kind >= 0 ? AE_WEATHER : AE_TERRAIN);
	}
	announce(weather_kind >= 0 ? weather_names[battle_weather] : terrain_names[battle_terrain]);
	if (weather_kind < 0) {
		check_active_seeds();
	}
}
static bool can_leave(int pos) {
	return team_of(pos) ? opponent_reserve() >= 0 : reserve(-1) >= 0;
}
// A forced change chooses among living reserves on the target's own side.
// Ordinary switches and Eject Button still use the usual party selection.
static void force_out(int target) {
	int choices[6], count = 0;
	if (team_of(target)) {
		if (trainer_id < 0) {
			return;
		}
		for (int i = 0; i < trainers[trainer_id].n; ++i) {
			if (fight.bench[i].hp) {
				choices[count++] = i;
			}
		}
	} else {
		for (int i = 0; i < team_size(); ++i) {
			if (!active_partner(i) && roster.team[i].hp) {
				choices[count++] = i;
			}
		}
	}
	if (!count) {
		return;
	}
	int index = choices[count == 1 ? 0 : roll(count)];
	if (team_of(target)) {
		deploy_index(target, index);
		enter_hazards(target);
	} else {
		switch_to(target, index, false);
	}
	unit_at(target)->done = true;
}
static bool single_wild_battle() {
	// Losing a participant must not turn a pair or horde into a single.
	return trainer_id < 0 && fight.foes == 1;
}
static bool displace(int pos, int target, bool card) {
	Unit *u = unit_at(target);
	if (!alive(target) || u->root || (named_ability(u, "Suction Cups") && (card || !ignores_defender(unit_at(pos))))) {
		return false;
	}
	if (single_wild_battle()) {
		if (!card && unit_at(pos)->p.level < u->p.level) {
			return false;
		}
		fight.retreat = true;
	} else {
		if (!can_leave(target)) {
			return false;
		}
		force_out(target);
	}
	return true;
}
static void switch_attack(int pos, bool baton) {
	if (!can_leave(pos)) {
		return;
	}
	if (team_of(pos)) {
		deploy_foe(pos);
		enter_hazards(pos);
		unit_at(pos)->done = true;
	} else {
		fight.switch_after = pos;
		fight.swap = baton;
	}
}
static void copy_stats(Unit *a, Unit *b, int effect) {
	for (int i = 1; i < 8; i++) {
		if (effect == 243 && i != 1 && i != 3) {
			continue;
		}
		if (effect == 244 && i != 2 && i != 4) {
			continue;
		}
		int temp = a->stage[i];
		a->stage[i] = b->stage[i];
		if (effect != 143) {
			b->stage[i] = temp;
		}
	}
}
static void share_stat(Unit *a, Unit *b, int stat) {
	int x = stat_value(&a->p, stat, 0), y = stat_value(&b->p, stat, 0);
	a->p.battle_stats[stat] = b->p.battle_stats[stat] = (x + y) / 2;
}
static void berry(Unit *a, int held) {
	if (!is_berry(held)) {
		return;
	}
	a->consumed = true;
	switch (items[held - 1].param) {
		case LUM:
			clear_status(a);
			a->confusion = 0;
			break;
		case ORAN:
			heal_unit(a, 10);
			break;
		case SITRUS:
			heal_unit(a, ceiling_hp(&a->p) / 4);
			break;
	}
}
// These effects use the current turn, party positions or held item. None of
// the transient state belongs in a saved party record.
static bool bypasses_ability(const Move *m) {
	return !m->called && (m->routine == 410 || m->serial == 722);
}
static bool permanent_ability(const Partner *p) {
	static const char *const names[] = { "Multitype", "Stance Change", "Schooling", "Shields Down", "Battle Bond", "Power Construct", "Comatose", "RKS System", "Disguise" };
	for (const char *name : names) {
		if (!strcmp(ability_of(p)->name, name)) {
			return true;
		}
	}
	return false;
}
static void consume_fire(Partner *p) {
	int types[3] = {}, count = 0;
	for (int j = 0; j < 3; j++) {
		int t = type_at(p, j);
		if (t >= 0 && t != FIRE_TYPE) {
			types[count++] = t + 1;
		}
	}
	// A negative first entry represents a typeless user. Zero would restore its species type.
	if (!count) {
		types[0] = -1;
	}
	memcpy(p->type_override, types, sizeof types);
}
static int raw_speed(Partner p) {
	p.condition = HEALTHY;
	p.changed_ability = -1;
	return stat_value(&p, 5, 0);
}
static void draw_attention(Unit *u, bool powder, bool spotlight = false) {
	if (u->redirect && (!spotlight || u->spotlight)) {
		return;
	}
	int order = 0;
	for (int k = 0; k < LANES; ++k) {
		order = max2(order, unit_at(k)->redirect);
	}
	u->redirect = order + 1;
	u->redirect_powder = powder;
	u->spotlight = spotlight;
}
static void field_effect(int pos, int target, int effect, const Move *m, int slot) {
	Unit *a = unit_at(pos), *b = unit_at(target);
	Partner *p = &a->p, *d = &b->p;
	int side = team_of(pos), hp = ceiling_hp(p), other = ceiling_hp(d);
	TeamSide *own = fight.side + side, *opp = fight.side + !side;
	int tmp;
	switch (effect) {
		case 25:
			for (int i = 0; i < LANES; i++) {
				memset(fight.u[i].stage, 0, sizeof a->stage);
			}
			break;
		case 30:
			set_type(a, technique(p, 0)->type);
			break;
		case 32:
		case 214:
			heal_unit(a, hp / 2);
			a->roost = effect == 214;
			break;
		case 35:
			own->screen = active_item(a, "Light Clay") ? 8 : 5;
			break;
		case 37:
			if (p->hp < hp && !a->heal_block && !uproar_active() && p->condition != SLEEPING) {
				int prior = p->condition, remaining = p->turns;
				clear_status(a);
				if (set_status(p, SLEEPING)) {
					p->turns = 2;
					p->hp = hp;
				} else {
					p->condition = prior;
					p->turns = remaining;
				}
			}
			break;
		case 46:
			own->mist = 5;
			break;
		case 47:
			a->focus = 2;
			break;
		case 57:
			if (!a->transformed && !b->transformed && !b->sub) {
				a->original = *p;
				p->base_hp = species[a->base].hp;
				for (int k = 1; k < 6; k++) {
					p->battle_stats[k] = stat_value(d, k, 0);
				}
				a->transformed = true;
				p->id = d->id;
				p->slot = d->slot;
				p->changed_ability = d->changed_ability;
				memcpy(p->type_override, d->type_override, sizeof p->type_override);
				memcpy(a->stage, b->stage, sizeof a->stage);
				memcpy(p->training.known, d->training.known, sizeof p->training.known);
				for (int i = 0; i < slots(p); i++) {
					p->pp[i] = min2(5, technique(p, i)->pp);
				}
			}
			break;
		case 65:
			own->reflect = active_item(a, "Light Clay") ? 8 : 5;
			break;
		case 79:
			if (!a->sub && p->hp > hp / 4) {
				a->sub = max2(1, hp / 4);
				p->hp -= a->sub;
			}
			break;
		case 82:
		case 95:
			if (slot >= 0 && b->last >= 0 && !knows(p, b->last)) {
				if (effect == 82) {
					a->temporary = slot + 1;
					a->old_move = p->training.known[slot];
					a->old_pp = p->pp[slot];
				}
				teach(p, slot, b->last);
				if (effect == 82) {
					p->pp[slot] = min2(5, p->pp[slot]);
				}
			}
			break;
		case 84:
			if (!has_type(d, 4)) {
				b->seed = pos;
			}
			break;
		case 85:
		case 369:
		case 370:
			announce(effect == 85 ? "Nothing happened." : "The team celebrated!");
			break;
		case 86:
			if (b->last >= 0) {
				b->disabled = 4;
				b->disable_id = b->last;
			}
			break;
		case 90:
			if (b->last >= 0) {
				b->encore = 3;
				b->encore_id = b->last;
			}
			break;
		case 91:
			tmp = (p->hp + d->hp) / 2;
			p->hp = min2(hp, tmp);
			d->hp = min2(other, tmp);
			break;
		case 93:
			if (a->last_type >= 0 && a->last_type < num_types) {
				for (int k = 0; k < num_types; k++) {
					if (matchup[a->last_type][k] < 2 && !has_type(p, k)) {
						set_type(a, k);
						break;
					}
				}
			}
			break;
		case 94:
			a->focus_pos = target + 1;
			break;
		case 98:
			a->destiny = true;
			break;
		case 100:
			for (int k = 0; k < slots(d); k++) {
				if (technique(d, k) - moves == b->last) {
					d->pp[k] = max2(0, d->pp[k] - 4);
				}
			}
			break;
		case 102:
			if (!side) {
				for (int k = 0; k < team_size(); k++) {
					roster.team[k].condition = roster.team[k].turns = 0;
				}
			}
			for (int k = start_of(side); k < end_of(side); k++) {
				clear_status(unit_at(k));
			}
			break;
		case 106:
			b->trap = pos + 1;
			break;
		case 107:
			b->nightmare = d->condition == SLEEPING;
			break;
		case 108:
			a->minimized = true;
			break;
		case 109:
			if (has_type(p, 13)) {
				hurt_unit(a, hp / 2);
				b->curse = 1;
			} else {
				stage_change(a, 1, 1);
				stage_change(a, 2, 1);
				stage_change(a, 5, -1);
			}
			break;
		case 383:
		case 111:
		case 116:
		case 355:
		case 361: {
			int odds = 1;
			for (int i = 0; i < a->guard_streak; i++) {
				odds *= 3;
			}
			if (!roll(odds)) {
				a->guard_streak = min2(6, a->guard_streak + 1);
				a->endure = effect == 116;
				a->guard = a->endure ? 0 : effect;
				announce("Ready to defend.");
			} else {
				a->guard_streak = 0;
				announce("Protection failed.");
			}
			break;
		}
		case 112:
			opp->spikes = min2(3, opp->spikes + 1);
			break;
		case 113:
		case 216:
			b->identified = true;
			break;
		case 114:
			if (!b->perish) {
				b->perish = 4;
			}
			break;
		case 115:
		case 136:
		case 137:
		case 164:
			change_climate(weather_move_kind(effect), 0, pos);
			break;
		case 120:
			if (a->gender < 2 && b->gender < 2 && a->gender != b->gender) {
				b->attracted = pos;
			}
			break;
		case 124:
			own->veil = 5;
			break;
		case 127:
			switch_attack(pos, true);
			break;
		case 132:
			heal_unit(a, effective_weather() == 2 ? hp * 2 / 3 : effective_weather() ? hp / 4
																					 : hp / 2);
			break;
		case 142:
			if (p->hp > hp / 2) {
				p->hp -= hp / 2;
				a->stage[1] = 6;
			}
			break;
		case 143:
		case 243:
		case 244:
		case 250:
			copy_stats(a, b, effect);
			break;
		case 153:
			if (trainer_id < 0 && !trapped(pos)) {
				fight.retreat = true;
			}
			break;
		case 156:
			a->curled = true;
			break;
		case 160:
			if (a->stock < 3) {
				a->stock++;
				stage_change(a, 2, 1);
				stage_change(a, 4, 1);
			}
			break;
		case 162:
			if (a->stock) {
				heal_unit(a, hp >> (3 - a->stock));
				stage_change(a, 2, -a->stock);
				stage_change(a, 4, -a->stock);
				a->stock = 0;
			}
			break;
		case 165:
			b->torment = true;
			break;
		case 168:
			p->hp = 0;
			break;
		case 172:
			draw_attention(a, m->serial == 476);
			break;
		case 174:
			a->charge_boost = 2;
			break;
		case 175:
			b->taunt = 3;
			break;
		case 176:
			b->helping = true;
			break;
		case 177:
			if (!protected_item(a) && !protected_item(b)) {
				tmp = a->held;
				a->held = b->held;
				b->held = tmp;
				check_terrain_seed(a);
				check_terrain_seed(b);
			}
			break;
		case 178:
			p->changed_ability = actor_ability(b);
			break;
		case 179:
			a->wish = 2;
			a->heal = hp / 2;
			break;
		case 181:
			a->root = true;
			break;
		case 183:
			a->magic_coat = true;
			break;
		case 184:
			if (!a->held) {
				a->held = a->spent;
				a->spent = 0;
				check_terrain_seed(a);
			}
			break;
		case 187:
			if (!d->condition) {
				b->sleep_next = 2;
			}
			break;
		case 191:
			tmp = actor_ability(a);
			p->changed_ability = actor_ability(b);
			d->changed_ability = tmp;
			break;
		case 192:
			a->imprison = true;
			break;
		case 193:
			if (p->condition != SLEEPING && p->condition != FROZEN) {
				clear_status(a);
			}
			break;
		case 194:
			a->grudge = true;
			break;
		case 195:
			a->snatch = true;
			break;
		case 201:
			fight.mud = 5;
			break;
		case 210:
			fight.water = 5;
			break;
		case 213:
			set_type(a, current_environment().camouflage);
			break;
		case 215:
			fight.gravity = 5;
			break;
		case 220:
		case 270:
			if (can_leave(pos)) {
				fight.heal_wish[pos] = effect;
				p->hp = 0;
			}
			break;
		case 225:
			own->tailwind = 4;
			break;
		case 226:
			stage_change(b, 1 + roll(7), 2);
			break;
		case 232:
			b->embargo = 5;
			break;
		case 234:
			if (set_status(d, p->condition)) {
				clear_status(a);
			}
			break;
		case 236:
			b->heal_block = 5;
			break;
		case 238:
			tmp = stat_value(p, 1, 0);
			p->battle_stats[1] = stat_value(p, 2, 0);
			p->battle_stats[2] = tmp;
			break;
		case 239:
			d->changed_ability = -1;
			break;
		case 240:
			own->lucky = 5;
			break;
		case 247:
			d->changed_ability = by_ability_name("Insomnia");
			if (d->condition == SLEEPING) {
				clear_status(b);
			}
			break;
		case 249:
			opp->toxic = min2(2, opp->toxic + 1);
			break;
		case 251:
			a->ring = true;
			break;
		case 252:
			if (!fight.gravity) {
				a->levitate = 5;
			}
			break;
		case 258:
			stage_change(b, 7, -1);
			clear_hazards(opp);
			clear_hazards(own);
			opp->screen = opp->reflect = opp->mist = opp->veil = opp->aurora = 0;
			break;
		case 259:
			fight.trick = fight.trick ? 0 : 5;
			break;
		case 266:
			opp->rock = 1;
			break;
		case 278:
			own->wide = true;
			break;
		case 279:
			share_stat(a, b, 2);
			share_stat(a, b, 4);
			break;
		case 280:
			share_stat(a, b, 1);
			share_stat(a, b, 3);
			break;
		case 281:
			fight.wonder = fight.wonder ? 0 : 5;
			break;
		case 284:
			if (a->stage[5] < 6) {
				a->weight = max2(1, a->weight - 1000);
			}
			break;
		case 285:
			if (!fight.gravity) {
				b->telekinesis = 3;
			}
			break;
		case 286:
			fight.magic = fight.magic ? 0 : 5;
			if (!fight.magic) {
				check_active_seeds();
			}
			break;
		case 294:
			set_type(b, 2);
			break;
		case 298:
			d->changed_ability = by_ability_name("Simple");
			break;
		case 299:
			d->changed_ability = actor_ability(a);
			break;
		case 300:
		case 315:
			rearrange(target, effect == 300);
			break;
		case 306:
			own->quick = true;
			break;
		case 307: {
			int opposite = start_of(side) + end_of(side) - 1 - pos;
			if (!fight.horde && opposite != pos && alive(opposite)) {
				exchange_positions(pos, opposite);
			}
			break;
		}
		case 308:
			for (int i = 1; i <= 5; i++) {
				stage_change(a, i, i == 2 || i == 4 ? -1 : 2);
			}
			break;
		case 309:
			heal_unit(b, other / 2);
			break;
		case 318:
			for (int k = 0; k < 3; k++) {
				p->type_override[k] = type_at(d, k) + 1;
			}
			break;
		case 323:
			if (!b->held && !protected_item(a)) {
				b->held = a->held;
				a->held = 0;
				check_terrain_seed(b);
			}
			break;
		case 340:
			opp->web = 1;
			break;
		case 381:
			heal_unit(a, effective_weather() == 4 ? hp * 2 / 3 : (hp + 1) / 2);
			break;
		case 386:
			heal_unit(b, battle_terrain == 8 ? other * 2 / 3 : (other + 1) / 2);
			break;
		case 387: {
			int restored = stat_value(d, 1, b->stage[1]);
			if (active_item(a, "Big Root")) {
				restored = restored * 13 / 10;
			}
			if (named_ability(b, "Liquid Ooze")) {
				if (!named_ability(a, "Magic Guard")) {
					hurt_unit(a, restored);
				}
			} else {
				heal_unit(a, restored);
			}
		} break;
		case 388:
			draw_attention(b, false, true);
			break;
		case 390:
			a->laser_focus = 2;
			break;
		case 398:
			tmp = raw_speed(*p);
			p->battle_stats[5] = raw_speed(*d);
			d->battle_stats[5] = tmp;
			break;
		case 399:
			clear_status(b);
			heal_unit(a, (hp + 1) / 2);
			break;
		case 406:
			own->aurora = active_item(a, "Light Clay") ? 8 : 5;
			break;
		case 342:
		case 375:
			mix_type(b, effect == 342 ? 13 : 4);
			break;
		case 344:
			fight.ion = true;
			break;
		case 346:
			switch_attack(pos, false);
			break;
		case 347:
			for (int k = 1; k <= 7; k++) {
				b->stage[k] = -b->stage[k];
			}
			break;
		case 349:
			own->crafty = true;
			break;
		case 351:
		case 352:
		case 368:
		case 394:
			change_climate(-1, terrain_move_kind(effect), pos);
			break;
		case 353:
			b->electrified = true;
			break;
		case 354:
			fight.lock = 2;
			break;
		case 365:
			if (!m->changes) {
				stage_change(a, 3, 2);
				stage_change(a, 4, 2);
				stage_change(a, 5, 2);
			}
			break;
		case 367:
			own->happy = true;
			break;
		case 376:
			if (!a->age) {
				own->mat = true;
			}
			break;
		case 377:
			b->powder = true;
			break;
	}
}

static bool switching_out(int target) {
	for (int k = 0; k < fight.total; k++) {
		if (fight.order[k].actor == target && fight.order[k].kind == CHANGE) {
			return true;
		}
	}
	return false;
}
// Resolve before Pressure, redirection, accuracy and immunity checks. The
// damage calculation and the effects selector must agree on the element.
static int move_element(const Unit *user, const Move &move) {
	if (move.serial == 311) {
		int type = weather_ball_type(effective_weather());
		if (type) {
			return type;
		}
	}
	if (move.serial == 546 && user->held) {
		const Item &item = items[user->held - 1];
		if (!strcmp(item.name, "Douse Drive")) {
			return 2;
		}
		if (!strcmp(item.name, "Shock Drive")) {
			return ELECTRIC_TYPE;
		}
		if (!strcmp(item.name, "Burn Drive")) {
			return FIRE_TYPE;
		}
		if (!strcmp(item.name, "Chill Drive")) {
			return ICE_TYPE;
		}
	}
	if ((move.routine == 268 || move.serial == 718) && user->held && items[user->held - 1].element) {
		return items[user->held - 1].element - 1;
	}
	return move.type;
}
// Beat Up counts party members in roster order. Active battlers have
// newer state than their bench copies. Skip the same members when
// selecting each contributor's base Attack as when counting strikes.
static int beat_up_members(int pos, int hit = -1) {
	int side = team_of(pos);
	int size = side ? (trainer_id < 0 ? 1 : trainers[trainer_id].n) : team_size();
	int count = 0;
	for (int i = 0; i < size; ++i) {
		const Partner *member = side ? &fight.bench[i] : &roster.team[i];
		for (int j = start_of(side); j < end_of(side); ++j) {
			if (unit_at(j)->index == i) {
				member = &unit_at(j)->p;
				break;
			}
		}
		if (member->hp && (!member->condition || i == unit_at(pos)->index)) {
			if (count == hit) {
				return member->id;
			}
			++count;
		}
	}
	return hit < 0 ? count : unit_at(pos)->p.id;
}
static int modified_power(int pos, int target, int rule, Move *m, int hit) {
	Unit *a = unit_at(pos), *b = unit_at(target);
	Partner *p = &a->p, *d = &b->p;
	int level = p->level, maxhp = ceiling_hp(p), other = ceiling_hp(d), base = m->power;
	int speed = agent_speed(pos), def_speed = max2(1, agent_speed(target));
	int affection = team_of(pos) ? 70 : journey.partners[a->index].friendship;
	int temp;
	switch (rule) {
		case 26:
			return a->taken * 2;
		case 38:
			return level < d->level ? 0 : d->hp;
		case 40:
			return max2(1, d->hp / 2);
		case 41:
			return 40;
		case 87:
			return level;
		case 88:
			return max2(1, level * (50 + roll(101)) / 100);
		case 89:
		case 144:
		case 227:
			if (!a->received || (rule == 89 && !a->physical) || (rule == 144 && a->physical)) {
				return 0;
			}
			return rule == 227 ? a->received * 3 / 2 : a->received * 2;
		case 99:
			temp = 48 * p->hp / maxhp;
			base = temp < 2 ? 200 : temp < 5 ? 150
					: temp < 10				 ? 100
					: temp < 17				 ? 80
					: temp < 33				 ? 40
											 : 20;
			break;
		case 104:
			base = 10 * (hit + 1);
			break;
		case 117:
			base <<= min2(4, a->rollout);
			if (a->curled) {
				base *= 2;
			}
			break;
		case 119:
			base = min2(160, base << min2(2, a->streak));
			break;
		case 121:
		case 123:
			base = max2(1, (rule == 121 ? affection : 255 - affection) * 2 / 5);
			break;
		case 122:
			temp = roll(10);
			if (temp >= 8) {
				heal_unit(b, other / 4);
				return 0;
			}
			base = temp < 4 ? 40 : temp < 7 ? 80
											: 120;
			break;
		case 126:
			temp = roll(100);
			base = temp < 5 ? 10 : temp < 15 ? 30
					: temp < 35				 ? 50
					: temp < 65				 ? 70
					: temp < 85				 ? 90
					: temp < 95				 ? 110
											 : 150;
			break;
		case 128:
			if (switching_out(target)) {
				base *= 2;
			}
			break;
		case 130:
			return 20;
		case 135: {
			int bits = 0;
			for (int j = 0; j < 6; j++) {
				bits |= (p->training.iv[(int[]){ 0, 1, 2, 5, 3, 4 }[j]] & 1) << j;
			}
			m->type = (int[]){ 6, 9, 7, 8, 12, 11, 13, 16, 1, 2, 4, 3, 10, 5, 14, 15 }[bits * 15 / 63];
			break;
		}
		case 146:
		case 149:
			if (b->charging == 155 || b->charging == 263 || b->charging == 311) {
				base *= 2;
			}
			break;
		case 147:
			if (b->charging == 256) {
				base *= 2;
			}
			break;
		case 150:
			if (b->minimized) {
				base *= 2;
			}
			break;
		case 151:
			if (effective_weather() && effective_weather() != 2) {
				base /= 2;
			}
			break;
		case 154:
			base = 5 + species[beat_up_members(pos, hit)].atk / 10;
			break;
		case 161:
			base = a->stock * 100;
			if (!base) {
				return 0;
			}
			break;
		case 169:
			if (p->condition >= PARALYZED && p->condition != FROZEN) {
				base *= 2;
			}
			break;
		case 171:
			if (d->condition == PARALYZED) {
				base *= 2;
			}
			break;
		case 185:
			if (a->received) {
				base *= 2;
			}
			break;
		case 188:
			if (b->held && !protected_item(b)) {
				base = base * 3 / 2;
			}
			break;
		case 189:
			return max2(0, d->hp - p->hp);
		case 190:
			base = max2(1, base * p->hp / maxhp);
			break;
		case 196:
			base = b->weight < 100 ? 20 : b->weight < 250 ? 40
					: b->weight < 500					  ? 60
					: b->weight < 1000					  ? 80
					: b->weight < 2000					  ? 100
														  : 120;
			break;
		case 203:
			if (int type = weather_ball_type(effective_weather())) {
				if (m->serial != 311) {
					m->type = type;
				}
				base *= 2;
			}
			break;
		case 217:
			if (d->condition == SLEEPING) {
				base *= 2;
			}
			break;
		case 219:
			base = min2(150, 25 * def_speed / max2(1, speed) + 1);
			break;
		case 221:
			if (d->hp * 2 <= other) {
				base *= 2;
			}
			break;
		case 222:
			if (!is_berry(a->held)) {
				return 0;
			}
			base = 80;
			m->type = items[a->held - 1].param == LUM ? 9 : items[a->held - 1].param == SITRUS ? 10
																							   : 7;
			break;
		case 230:
			if (b->done) {
				base *= 2;
			}
			break;
		case 231:
			if (b->received) {
				base *= 2;
			}
			break;
		case 233:
			if (!a->held || protected_item(a)) {
				return 0;
			}
			base = is_berry(a->held) ? 10 : 60;
			break;
		case 235:
			base = (int[]){ 200, 80, 60, 50, 40 }[min2(4, p->pp[max2(0, a->turns)])];
			break;
		case 237:
			base = 1 + 120 * d->hp / other;
			break;
		case 245:
			base = min2(200, 60 + 20 * boosts(b));
			break;
		case 257:
		case 261:
			if (b->charging == 255) {
				base *= 2;
			}
			break;
		case 268:
			if (m->serial != 546) {
				m->type = move_element(a, *m);
			}
			break;
		case 283:
			if (d->condition >= POISONED) {
				base *= 2;
			}
			break;
		case 291:
			temp = a->weight / max2(1, b->weight);
			base = temp >= 5 ? 120 : temp == 4 ? 100
					: temp == 3				   ? 80
					: temp == 2				   ? 60
											   : 40;
			break;
		case 293:
			temp = speed / def_speed;
			base = temp >= 4 ? 150 : temp == 3 ? 120
					: temp == 2				   ? 80
					: temp == 1				   ? 60
											   : 40;
			break;
		case 301:
			if (fight.round) {
				base *= 2;
			}
			break;
		case 302:
			base = min2(200, 40 * (1 + fight.echo));
			break;
		case 305:
			base = 20 + 20 * boosts(a);
			break;
		case 310:
			if (d->condition) {
				base *= 2;
			}
			break;
		case 317:
			if (!a->held) {
				base *= 2;
			}
			break;
		case 319:
			if (fight.side[team_of(pos)].retaliate) {
				base *= 2;
			}
			break;
		case 320:
			return p->hp;
		case 324:
		case 325:
		case 326: {
			TeamSide *s = fight.side + team_of(pos), *e = fight.side + !team_of(pos);
			if (s->pledge && s->pledge != rule) {
				base = 150;
				int sum = s->pledge + rule;
				if (sum == 649) {
					m->type = 2;
					s->rainbow = 4;
				}
				if (sum == 650) {
					m->type = 4;
					e->swamp = 4;
				}
				if (sum == 651) {
					m->type = 1;
					e->sea = 4;
				}
			}
			s->pledge = 0;
			break;
		}
		case 335:
		case 336:
			if (fight.fusion == 671 - rule) {
				base *= 2;
			}
			break;
	}
	if (a->helping) {
		base = base * 3 / 2;
	}
	if (a->charge_boost && m->type == 3) {
		base *= 2;
	}
	if ((fight.water && m->type == 1) || (fight.mud && m->type == 3)) {
		base /= 3;
	}
	if (battle_terrain == 8 && (rule == 147 || rule == 126 || m->serial == 523) && on_ground(b)) {
		base /= 2;
	}
	// Terrain and Sheer Force modify base power before the level and Defense terms.
	int modifier = 4096;
	if (((battle_terrain == 7 && m->type == ELECTRIC_TYPE) || (battle_terrain == 8 && m->type == 4) || (battle_terrain == 10 && m->type == 10)) && on_ground(a)) {
		modifier = 6144;
	}
	if (battle_terrain == 9 && m->type == 14 && on_ground(b)) {
		modifier = 2048;
	}
	if (regular_secondary(m) && named_ability(a, "Sheer Force")) {
		modifier = (modifier * 5325 + 2048) / 4096;
	}
	m->power = bound((base * modifier + 2047) / 4096, 1, 9999);
	return -1;
}
static int hit_factor(int pos, int target, const Move *m, int rule) {
	Unit *b = unit_at(target);
	int type = m->type;
	if (type < 0) {
		return 4;
	}
	const Ability *ab = ability_of(&b->p);
	bool bypass = bypasses_ability(m) || ignores_defender(unit_at(pos));
	if (!bypass && ab->argument == type && (ab->effect == TYPE_IMMUNITY || (ab->effect == TYPE_RESIST && ab->percent == 100))) {
		return 0;
	}
	if (type == 8 && !on_ground(b, bypass) && rule != 372) {
		return 0;
	}
	int factor = 4;
	for (int k = 0; k < 3; k++) {
		int dt = type_at(&b->p, k);
		if (dt < 0) {
			continue;
		}
		int x = matchup[type][dt];
		if (dt == 9 && ((type == 8 && (rule == 372 || on_ground(b))) || b->roost)) {
			x = 2;
		}
		if (dt == 2 && rule == 379) {
			x = 4;
		}
		if (!x && b->identified && (dt == 13 || dt == 15)) {
			x = 2;
		}
		factor = factor * x / 2;
		if (rule == 337) {
			factor = factor * matchup[9][dt] / 2;
		}
	}
	if (factor <= 4 && named_ability(b, "Wonder Guard") && !bypass) {
		return 0;
	}
	return factor;
}
static void stat_effects(int pos, int target, const Move *m, int rule) {
	Unit *a = unit_at(pos), *b = unit_at(target);
	bool self = m->self || pos == target;
	Unit *recipient = self ? a : b;
	if (!recipient->p.hp) {
		return;
	}
	TeamSide *side = fight.side + team_of(target);
	int mult = effect_multiplier(pos, rule);
	if (!self && side->mist && team_of(pos) != team_of(target)) {
		return;
	}
	int count = m->changes + (m->stage != 0);
	int check = roll(100);
	for (int j = 0; j < count; j++) {
		int stat = j < m->changes ? m->extra[j][0] : m->stage;
		int delta = j < m->changes ? m->extra[j][1] : m->change;
		int chance = j < m->changes ? m->extra[j][2] : m->chance;
		if (rule == 316 && effective_weather() == 2) {
			delta *= 2;
		}
		if (check < chance * mult) {
			bool ignore = !self && ignores_defender(a);
			if (delta < 0 && !self && !ignore && (named_ability(recipient, "Clear Body") || named_ability(recipient, "White Smoke") || (stat == 1 && named_ability(recipient, "Hyper Cutter")) || (stat == 2 && named_ability(recipient, "Big Pecks")) || (stat == 6 && named_ability(recipient, "Keen Eye")))) {
				continue;
			}
			if (delta < 0 && !self && named_ability(recipient, "Full Metal Body")) {
				continue;
			}
			int before = stat < 8 ? recipient->stage[stat] : 0;
			stage_change(recipient, stat, delta, ignore);
			if (!self && stat < 8 && team_of(pos) != team_of(target) && recipient->stage[stat] < before) {
				if (named_ability(recipient, "Defiant")) {
					stage_change(recipient, 1, 2);
				}
				if (named_ability(recipient, "Competitive")) {
					stage_change(recipient, 3, 2);
				}
			}
			if (m->category == 2) {
				announce(delta > 0 ? "Stats rose." : "Stats fell.");
			}
		}
	}
}
static void apply_secondary(int pos, int target, int rule, const Move *m, int slot) {
	Unit *a = unit_at(pos), *b = unit_at(target);
	Partner *d = &b->p;
	TeamSide *team = fight.side + team_of(target);
	if (rule == 339 && (!has_type(d, 4) || !on_ground(b))) {
		return;
	}
	if (rule == 350 && !has_type(d, 4)) {
		return;
	}
	if ((rule == 366 || rule == 391) && strcmp(ability_of(d)->name, "Plus") && strcmp(ability_of(d)->name, "Minus")) {
		return;
	}
	if (rule == 363 && d->condition < POISONED) {
		return;
	}
	if (rule == 265 && (a->gender == 2 || b->gender == 2 || a->gender == b->gender)) {
		return;
	}
	if (m->category == 2) {
		field_effect(pos, target, rule, m, slot);
	}
	stat_effects(pos, target, m, rule);
	if (!d->hp) {
		if (rule == 341) {
			stage_change(a, 1, 2);
		}
		// Switching, stealing, berry and hazard effects can follow a knockout.
		if (rule != 105 && rule != 129 && rule != 188 && rule != 224 && rule != 228 && rule != 289 && rule != 314) {
			return;
		}
	}
	int chance = m->chance * effect_multiplier(pos, rule);
	if (!team->veil || pos == target) {
		int cond = rule == 33 || rule == 202 ? BAD_POISON : m->condition;
		if (rule == 36) {
			cond = (int[]){ BURNED, PARALYZED, FROZEN }[roll(3)];
		}
		if (cond && !(cond == SLEEPING && uproar_active()) && roll(100) < chance) {
			Unit *r = m->self ? a : b;
			if (set_status(&r->p, cond)) {
				arena_event(m->self ? pos : target, AE_STATUS);
				announce(conditions[cond]);
			} else if (m->category == 2) {
				announce("It had no effect.");
			}
		}
		if ((m->ailment == 6 || rule == 49 || rule == 118 || rule == 166 || rule == 199) && !b->confusion && roll(100) < chance) {
			b->confusion = 2 + roll(4);
			announce("Confused!");
		}
	}
	const int flinch_chance = m->flinch * effect_multiplier(pos, rule == 197 ? rule : 31);
	if (!b->done && (rule == 158 || roll(100) < flinch_chance) && (!named_ability(b, "Inner Focus") || ignores_defender(a))) {
		b->flinch = true;
	}
	switch (rule) {
		case 42:
		case 261:
			b->bind = 4 + roll(2);
			b->binding_move = m->serial == 611 ? serial_index(611) : -1;
			b->binding_source = pos;
			break;
		case 81:
			a->rage = true;
			break;
		case 105:
			if (!a->held && !protected_item(b) && !sticky(a, b)) {
				a->held = b->held;
				b->held = 0;
				check_terrain_seed(a);
			}
			break;
		case 129:
			a->bind = 0;
			a->seed = -1;
			clear_hazards(fight.side + team_of(pos));
			break;
		case 171:
		case 217:
			if (d->condition == (rule == 171 ? PARALYZED : SLEEPING)) {
				clear_status(b);
			}
			break;
		case 188:
			if (!protected_item(b) && !sticky(a, b)) {
				b->held = 0;
			}
			break;
		case 224:
			if (is_berry(b->held)) {
				berry(a, b->held);
				b->held = 0;
			}
			break;
		case 228:
			// Switch only after checking the hit target for an Eject Button.
			break;
		case 233:
			berry(b, a->held);
			break;

		case 287:
		case 372:
			b->grounded = true;
			b->levitate = b->telekinesis = 0;
			break;
		case 289: {
			for (int other = start_of(team_of(target)); other < end_of(team_of(target)); ++other) {
				if (target != other && alive(other) && adjacent(target, other)) {
					hurt_unit(unit_at(other), ceiling_hp(&unit_at(other)->p) / 16);
				}
			}
			break;
		}
		case 304:
			memset(b->stage, 0, sizeof b->stage);
			break;
		case 314:
			if (is_berry(b->held)) {
				b->held = 0;
			}
			break;

		case 385:
			if (d->condition == BURNED) {
				clear_status(b);
			}
			break;
		case 392:
			b->silence = 2;
			break;
		case 401:
			if (b->done && !permanent_ability(d)) {
				d->changed_ability = -1;
			}
			break;
		case 384:
		case 373:
			b->trap = pos + 1;
			break;
	}
}
static bool draws_element(const Unit *u, int type);
static bool can_connect(int pos, int target, int rule, const Move *m, const Move *caller = nullptr) {
	Unit *a = unit_at(pos), *b = unit_at(target);
	if (pos == target) {
		return true;
	}
	TeamSide *def = &fight.side[team_of(target)];
	// Nature Power and Copycat inherit the calling action's priority.
	// Aim, type and contact still belong to the move being executed.
	const Move *action = caller ? caller : m;
	int priority = move_priority(a, action);
	bool enemy = team_of(pos) != team_of(target);
	bool ignore = ignores_defender(a) || bypasses_ability(m);
	bool direct = m->aim != WHOLE_FIELD && m->aim != FOE_FIELD && m->aim != OWN_FIELD && (m->aim != EVERYONE || rule == 339 || rule == 350 || rule == 114);
	if (enemy && direct && priority > 0 && battle_terrain == 10 && on_ground(b)) {
		announce("Psychic Terrain blocked it.");
		return false;
	}
	if (enemy && direct && named_ability(a, "Prankster") && action->category == 2 && has_type(&b->p, 15) && !(m->flags & 16 && (b->magic_coat || (!ignore && named_ability(b, "Magic Bounce"))))) {
		return false;
	}
	if (enemy && direct && priority > 0 && !ignore) {
		for (int i = start_of(team_of(target)); i < end_of(team_of(target)); ++i) {
			if (alive(i) && (named_ability(unit_at(i), "Dazzling") || named_ability(unit_at(i), "Queenly Majesty"))) {
				return false;
			}
		}
	}
	if (!ignore && (((m->flags & 0x100) && named_ability(b, "Soundproof")) || (rule == 393 && named_ability(b, "Bulletproof")) || (!enemy && m->category != 2 && named_ability(b, "Telepathy")))) {
		return false;
	}
	bool bypass = rule == 223 || rule == 272 || rule == 359;
	if (bypass) {
		b->guard = 0;
		def->wide = def->quick = def->crafty = def->mat = false;
	}
	if ((rule != 28 && b->guard && (b->guard != 355 || m->category != 2)) || (def->wide && m->category != 2 && (m->aim == ALL_FOES || m->aim == ALL_OTHER)) ||
			(def->quick && priority > 0) || (def->crafty && m->category == 2) || (def->mat && m->category != 2)) {
		if (m->contact && b->guard == 355) {
			stage_change(a, 1, -2);
		}
		if (m->contact && b->guard == 383 && !fight.side[team_of(pos)].veil) {
			set_condition(pos, POISONED);
		}
		if (m->contact && b->guard == 361) {
			hurt_unit(a, ceiling_hp(&a->p) / 8);
		}
		announce("Protected!");
		return false;
	}
	if (!ignores_defender(a) && !bypasses_ability(m) && draws_element(b, m->type)) {
		stage_change(b, 3, 1);
		announce(ability_of(&b->p)->name);
		return false;
	}
	if (a->focus_pos == target + 1) {
		a->focus_pos = 0;
		return true;
	}
	if (b->vanished) {
		if (b->charging == 256) {
			return rule == 147 || rule == 126;
		}
		if (b->charging == 255) {
			return rule == 257 || rule == 261;
		}
		if (b->charging == 272) {
			return false;
		}
		if (!(rule == 146 || rule == 149 || rule == 152 || rule == 207 || rule == 287 || rule == 333)) {
			return false;
		}
	}
	if (m->category == 2 && b->sub && rule != 28 && !(m->flags & 0x100) && !named_ability(a, "Infiltrator")) {
		return false;
	}
	if (m->category == 2 && (m->serial == 86 || m->serial == 92) && !effectiveness(m->type, &b->p)) {
		return false;
	}
	if (has_type(&b->p, 4) && (m->serial == 77 || m->serial == 78 || m->serial == 79 || m->serial == 147 || m->serial == 178 || rule == 377)) {
		return false;
	}
	if (rule == 28 || m->sure || m->skill == SWIFT || rule == 17 || (rule == 33 && has_type(&a->p, 7)) || b->telekinesis || (b->minimized && rule == 150)) {
		return true;
	}
	if ((rule == 152 || rule == 333) && effective_weather() == 1) {
		return true;
	}
	if (rule == 260 && effective_weather() == 3) {
		return true;
	}
	int stage = bound(a->stage[6] - (b->identified || m->serial == 663 ? 0 : b->stage[7]), -6, 6);
	int accuracy = (rule == 152 || rule == 333) && effective_weather() == 2 ? 50 : m->accuracy;
	if (fight.gravity) {
		accuracy = accuracy * 5 / 3;
	}
	return roll(100) < (rule == 38 ? accuracy + a->p.level - b->p.level : accuracy * (3 + max2(0, stage)) / (3 + max2(0, -stage)));
}
static int one_hit(int pos, int target, Move m, int rule, int hit, bool spread, int slot) {
	Unit *a = unit_at(pos), *b = unit_at(target);
	Partner *p = &a->p, *d = &b->p;
	int fixed = modified_power(pos, target, rule, &m, hit);
	int match = hit_factor(pos, target, &m, rule);
	if (!match || !fixed) {
		announce("It had no effect.");
		return 0;
	}
	if (rule == 409) {
		for (int k = 1; k <= 7; k++) {
			if (b->stage[k] > 0) {
				stage_change(a, k, b->stage[k]);
				b->stage[k] = 0;
			}
		}
	}
	const int saved_ability = d->changed_ability;
	if (bypasses_ability(&m) || ignores_defender(a)) {
		d->changed_ability = -1;
	}
	int crit_stage = m.crit + a->focus + (rule == 43 && !m.crit);
	bool crit = fixed < 0 && !fight.side[team_of(target)].lucky && ability_of(d)->effect != CRIT_GUARD && (rule == 288 || a->laser_focus || crit_stage >= 3 || !roll((int[]){ 16, 8, 2 }[crit_stage]));
	focus_pair(pos, target);
	if (rule == 303) {
		stages[1][2] = stages[1][4] = 0;
	}
	if (rule == 297) {
		stages[0][1] = stages[1][1];
	}
	int amount = fixed > 0 ? fixed : damage(0, &m, match, crit, 85 + roll(16));
	if (fixed < 0) {
		if (spread) {
			amount = max2(1, amount * 3 / 4);
		}
		TeamSide *def = fight.side + team_of(target);
		if (rule == 186) {
			def->screen = def->reflect = def->aurora = 0;
		}
		if (!crit && !named_ability(a, "Infiltrator") && (def->aurora || (m.category == 1 ? def->screen : def->reflect))) {
			amount = max2(1, living(team_of(target)) > 1 ? amount * 2 / 3 : amount / 2);
		}
		if (rule == 169 && p->condition == BURNED) {
			amount *= 2;
		}
		amount = ability_event(0, AE_OUTGOING, &m, match, crit, amount);
		amount = ability_event(1, AE_INCOMING, &m, match, crit, amount);
	}
	if (bypasses_ability(&m) || ignores_defender(a)) {
		d->changed_ability = saved_ability;
	}
	if (rule == 303) {
		stages[1][2] = b->stage[2];
		stages[1][4] = b->stage[4];
	}
	if (rule == 297) {
		stages[0][1] = a->stage[1];
	}
	if (rule == 148) {
		if (!b->delayed) {
			b->delayed = 3;
			b->damage_later = amount;
		}
		release_pair(pos, target);
		announce("A future strike was set.");
		return 0;
	}
	if (b->sub && !(m.flags & 0x100) && rule != 409 && !named_ability(a, "Infiltrator")) {
		int dealt = min2(amount, b->sub);
		b->sub -= dealt;
		release_pair(pos, target);
		announce("The substitute took the hit.");
		return dealt;
	}
	if (d->hp <= amount && (rule == 101 || b->endure || (item_kind(b) == SASH && d->hp == ceiling_hp(d)))) {
		if (rule != 101 && !b->endure) {
			b->spent = b->held;
			b->held = 0;
		}
		amount = d->hp - 1;
	}
	int lost = min2(amount, d->hp), old = d->hp;
	d->hp -= lost;
	if (lost) {
		if (active_item(b, "Air Balloon")) {
			spend_held(b);
		}
		b->received = lost;
		b->taken += lost;
		b->source = pos;
		b->physical = m.category == 0;
		if (b->physical && team_of(pos) != team_of(target)) {
			b->shell_hit = true;
		}

		b->last_type = m.type;
		if (team_of(pos) != team_of(target)) {
			fight.last_damage_type[target] = m.type;
		}
		b->last_hit = a->chosen;
		if (b->rage) {
			stages[1][1] = min2(6, stages[1][1] + 1);
		}
		if (d->condition == FROZEN && (m.type == 1 || m.serial == 503)) {
			clear_status(b);
		}
		RuleChain fresh = {};
		hp_response(1, old, &fresh);
		ability_event(0, AE_HIT, &m, match, crit, lost);
		ability_event(1, AE_HURT, &m, match, crit, lost);
		if (!d->hp) {
			ability_event(0, AE_KO, &m, match, crit, lost);
			if (b->destiny) {
				p->hp = 0;
			}
			if (b->grudge && slot >= 0 && slot < 4) {
				p->pp[slot] = 0;
			}
		}
		if (m.drain) {
			heal_unit(a, (lost * m.drain + 2048) / 4096);
		}
		int held = b->held;
		held_response(1, false);
		if (held && !b->held) {
			b->spent = held;
			b->consumed = is_berry(held);
		}
	}
	release_pair(pos, target);
	if (lost && m.contact && !b->done && b->chosen >= 0 && moves[b->chosen].routine == 403 && !fight.side[team_of(pos)].veil) {
		set_condition(pos, BURNED);
	}
	if (crit) {
		announce("Critical hit!");
	} else if (match > 4) {
		announce("Super effective!");
	} else if (match < 4) {
		announce("Not very effective.");
	}
	return lost;
}

static bool charging_move(int rule) {
	switch (rule) {
		case 151:
			return effective_weather() != 2;
		case 39:
		case 75:
		case 145:
		case 155:
		case 255:
		case 256:
		case 263:
		case 272:
		case 311:
		case 331:
		case 332:
		case 365:
			return true;
		default:
			return false;
	}
}
static int called_move(int pos, int target, int rule) {
	Unit *u = unit_at(pos), *v = unit_at(target);
	int selected = -1, n = 0;
	switch (rule) {
		case 9:
			return u->last_hit;
		case 242:
			return fight.last;
		case 241:
			return v->done || v->chosen < 0 || moves[v->chosen].category == 2 ? -1 : v->chosen;
		case 173:
			return serial_index(current_environment().nature);
		case 83:
			for (int j = 0; j < num_moves; j++) {
				if (!knows(&u->p, j) && moves[j].routine != 254 && !roll(++n)) {
					selected = j;
				}
			}
			break;
		case 97:
		case 180:
			for (int j = 0; j < (rule == 97 ? 1 : team_of(pos) ? 0
															   : team_size());
					j++) {
				if (rule == 180 && j == u->index) {
					continue;
				}
				Partner *p = rule == 97 ? &u->p : roster.team + j;
				for (int k = 0; k < slots(p); k++) {
					const Move *candidate = technique(p, k);
					if (candidate->routine != rule && !charging_move(candidate->routine) && !roll(++n)) {
						selected = candidate - moves;
					}
				}
			}
			break;
		default:
			return -2;
	}
	return selected;
}
static bool draws_element(const Unit *u, int type) {
	return (type == ELECTRIC_TYPE && named_ability(u, "Lightning Rod")) || (type == 2 && named_ability(u, "Storm Drain"));
}
static int redirect_target(int pos, int dst, const Move *m) {
	Unit *user = unit_at(pos);
	int side = team_of(pos);
	int center = -1;
	// A center of attention draws opposing single-target attacks first.
	// A replacement never inherits a departing battler's attention.
	if (dst >= 0) {
		for (int k = start_of(!side); k < end_of(!side); ++k) {
			Unit *u = unit_at(k);
			if (!alive(k) || !u->redirect || !in_range(pos, k, m) || alive(u->carrier)) {
				continue;
			}
			if (u->redirect_powder && (has_type(&user->p, 4) || named_ability(user, "Overcoat") || active_item(user, "Safety Goggles"))) {
				continue;
			}
			if (center < 0 || (u->spotlight != unit_at(center)->spotlight ? u->spotlight : u->redirect < unit_at(center)->redirect)) {
				center = k;
			}
		}
	}
	if (center >= 0) {
		return center;
	}
	if (dst < 0 || bypasses_ability(m) || ignores_defender(user) || draws_element(unit_at(dst), m->type)) {
		return dst;
	}
	int fastest = -1;
	for (int k = 0; k < LANES; ++k) {
		if (k != pos && alive(k) && in_range(pos, k, m) && draws_element(unit_at(k), m->type) && (fastest < 0 || agent_speed(k) > agent_speed(fastest))) {
			fastest = k;
		}
	}
	return fastest >= 0 ? fastest : dst;
}
static int pick_opponent(int pos, const Move *m) {
	int side = !team_of(pos), dst = -1, count = 0;
	for (int k = start_of(side); k < end_of(side); ++k) {
		if (alive(k) && in_range(pos, k, m) && !roll(++count)) {
			dst = k;
		}
	}
	return dst;
}
static int target_mask(int pos, int dst, const Move *m, int rule) {
	int side = team_of(pos), mask = 0;
	switch (m->aim) {
		case ALL_OTHER:
		case ALL_FOES:
		case EVERYONE:
			for (int k = 0; k < LANES; k++) {
				if (alive(k) && (m->aim == EVERYONE || in_range(pos, k, m)) && (m->aim == EVERYONE || (m->aim == ALL_OTHER ? k != pos : team_of(k) != side))) {
					mask |= 1 << k;
				}
			}
			return mask;
		case SELF_ONLY:
		case WHOLE_TEAM:
		case OWN_FIELD:
		case WHOLE_FIELD:
			return 1 << pos;
		case ALLY_ONLY:
			return alive(dst) && in_range(pos, dst, m) && dst != pos && team_of(dst) == side ? 1 << dst : 0;
		case SELF_OR_ALLY:
			return alive(dst) && in_range(pos, dst, m) && team_of(dst) == side ? 1 << dst : 0;
		case FOE_FIELD:
			dst = choose_live(!side, false);
			break;
		case REACTIVE:
			if (rule == 109 && !has_type(&unit_at(pos)->p, 13)) {
				return 1 << pos;
			}
		// fall through
		case RANDOM_FOE:
			dst = pick_opponent(pos, m);
			break;
		default:
			if (rule == 89 || rule == 144 || rule == 227 || rule == 26) {
				return alive(dst) && team_of(dst) != side ? 1 << dst : 0;
			}
			if (fight.foes == 3 && alive(dst) && (dst == pos || !in_range(pos, dst, m))) {
				return 0;
			}
			if (!alive(dst) || dst == pos || (m->aim == ONE_FOE && team_of(dst) == side)) {
				dst = pick_opponent(pos, m);
			}
			break;
	}
	if (m->aim != FOE_FIELD && m->aim != REACTIVE) {
		dst = redirect_target(pos, dst, m);
	}
	return dst < 0 ? 0 : 1 << dst;
}
// A second charging turn and moves called indirectly do not pay again.
// Instruct is the exception. The recipient spends PP from its own slot.
static void spend_move_pp(int pos, int slot, int target, Move m) {
	Unit *u = unit_at(pos);
	int cost = 1;
	if (m.serial == 686) {
		m.type = max2(0, type_at(&u->p, 0));
	}
	m.type = move_element(u, m);
	if (u->electrified || (fight.ion && !m.type)) {
		m.type = ELECTRIC_TYPE;
	}
	bool all = m.aim == ALL_FOES || m.aim == ALL_OTHER || m.aim == EVERYONE || m.aim == WHOLE_FIELD ||
			m.serial == 191 || m.serial == 390 || m.serial == 446 || m.serial == 286 || m.serial == 289;
	int dst = -1;
	if (!all && (m.aim == SELECT_ONE || m.aim == ONE_FOE)) {
		dst = redirect_target(pos, target, &m);
	}
	int side = !team_of(pos);
	for (int i = start_of(side); i < end_of(side); ++i) {
		if ((all || i == dst) && ((m.aim != ALL_FOES && m.aim != ALL_OTHER) || in_range(pos, i, &m)) && alive(i) && named_ability(unit_at(i), "Pressure")) {
			++cost;
		}
	}
	u->p.pp[slot] = max2(0, u->p.pp[slot] - cost);
}
static int hit_total(int pos, const Move *m, int rule) {
	if (m->hits == 34 || rule == 44 || rule == 77) {
		return 2;
	}
	if (m->hits == 51 || rule == 104) {
		return 3;
	}
	if (m->hits == 82 || rule == 29) {
		if (named_ability(unit_at(pos), "Skill Link")) {
			return 5;
		}
		return (int[]){ 2, 2, 2, 3, 3, 3, 4, 5 }[roll(8)];
	}
	if (rule == 154 || m->hits == 102) {
		return beat_up_members(pos);
	}
	return 1;
}
static bool prevented(Unit *a, int rule) {
	Partner *p = &a->p;
	if (a->flinch) {
		announce("Flinched!");
		return true;
	}
	if (alive(a->carrier) && unit_at(a->carrier)->charging == 311) {
		announce("Held in the air!");
		return true;
	}
	if (p->condition == FROZEN && (rule == 125 || rule == 253 || (a->chosen >= 0 && (moves[a->chosen].flags & 1024)))) {
		clear_status(a);
	}
	if ((rule == 92 || rule == 97) && p->condition == SLEEPING && p->turns) {
		p->turns--;
	} else if (!can_move(p)) {
		announce(conditions[p->condition]);
		return true;
	}
	if ((rule == 92 || rule == 97) && p->condition != SLEEPING) {
		announce("It only works asleep.");
		return true;
	}
	if (a->confusion && --a->confusion && roll(2)) {
		int atk = stat_value(p, 1, a->stage[1]), def = stat_value(p, 2, a->stage[2]);
		hurt_unit(a, (2 * p->level / 5 + 2) * 40 * atk / def / 50 + 2);
		announce("Hurt itself in confusion!");
		return true;
	}
	if (alive(a->attracted) && roll(2)) {
		announce("Immobilized by love!");
		return true;
	}
	return false;
}
static void cancel_sequence(Unit *a) {
	a->locked = a->charging = a->rampage = a->bide = a->rollout = a->uproar = 0;
	a->vanished = false;
}
static void perform_arena_move(int pos, int slot, int target, int id, int depth, const Move *caller = nullptr) {
	Unit *a = unit_at(pos);
	Partner *p = &a->p;
	Move m = id < 0 ? fallback : moves[id];
	// Instruct starts a separate action. Only a move invoked in place of
	// its caller loses its move-specific ability bypass.
	m.called = caller != nullptr;
	int rule = id < 0 ? 254 : move_rule(moves + id);
	if (!alive(target)) {
		if (fight.foes == 3 && (m.aim == SELECT_ONE || m.aim == ONE_FOE)) {
			target = pick_opponent(pos, &m);
		} else {
			target = choose_live(!team_of(pos), true);
		}
	}
	if (target < 0) {
		return;
	}
	Unit *b = unit_at(target);
	if (!depth) {
		if (a->charge) {
			a->charge = 0;
			feedback_line("Must recharge!");
			return;
		}
		if (prevented(a, rule)) {
			cancel_sequence(a);
			return;
		}
		if (slot >= 0 && !a->locked) {
			if (!can_pick(pos, slot) || puff_restricted(pos, target, m)) {
				announce("The move was blocked.");
				return;
			}
			spend_move_pp(pos, slot, target, m);
			a->used |= 1 << slot;
			if (!team_of(pos)) {
				record_move(a->index, id);
			}
		}
		a->streak = a->last == id ? a->streak + 1 : 0;
		a->last = id;
		a->turns = slot;
		if (rule != 81) {
			a->rage = false;
		}
		a->lock_aim = target;
		a->destiny = a->grudge = false;
		if (rule != 111 && rule != 116 && rule != 355 && rule != 361 && rule != 383) {
			a->guard_streak = 0;
		}
	}
	a->chosen = id;
	snprintf(feedback, sizeof feedback, "%.19s used %.19s!", species[p->id].name, m.name);
	lua_power(m, id, p, team_of(pos));
	int call_id = called_move(pos, target, rule);
	if (call_id != -2) {
		if (call_id < 0 || call_id == id || depth >= 2) {
			announce("The move failed.");
			return;
		}
		perform_arena_move(pos, slot, target, call_id, depth + 1, caller ? caller : &m);
		return;
	}
	if (depth && id != a->last && a->last >= 0 && moves[a->last].routine == 241) {
		m.power = m.power * 3 / 2;
	}
	// Trick and Switcheroo spend PP but cannot trade items for a wild user.
	if (rule == 177 && trainer_id < 0 && team_of(pos)) {
		announce("The move failed.");
		return;
	}
	// Repeating the active weather or terrain costs PP without restarting its timer or animation.
	if (weather_move_kind(rule) == battle_weather || (battle_terrain >= 7 && terrain_move_kind(rule) == battle_terrain) ||
			(rule == 382 && a->age) || (rule == 397 && !has_type(p, FIRE_TYPE)) ||
			(rule == 406 && (effective_weather() != 3 || fight.side[team_of(pos)].aurora)) || (rule == 407 && !a->shell_hit) ||
			(a->silence && (m.flags & 0x100))) {
		announce("The move failed.");
		return;
	}
	if (rule == 408 && a->failed) {
		m.power *= 2;
	}
	if (rule == 400) {
		m.type = max2(0, type_at(p, 0));
	}
	if (m.serial == 722) {
		// Compare staged stats before ability multipliers. The damage
		// calculation still uses the attacker's active ability.
		Partner base = *p;
		base.changed_ability = -1;
		m.category = stat_value(&base, 1, a->stage[1]) > stat_value(&base, 3, a->stage[3]) ? 0 : 1;
	}
	m.type = move_element(a, m);
	if ((rule == 8 && b->p.condition != SLEEPING) || (rule == 158 && a->age) || (rule == 170 && a->received) ||
			(rule == 248 && (b->done || b->chosen < 0 || moves[b->chosen].category == 2)) || (rule == 338 && !a->consumed) ||
			(rule == 246 && (slots(p) < 2 || a->used != (1 << slots(p)) - 1)) || (fight.gravity && (rule == 155 || rule == 263 || rule == 311 || rule == 45))) {
		announce("The move failed.");
		return;
	}
	if (rule == 254) {
		m.type = -1;
	}
	if (a->electrified || (fight.ion && m.type == 0)) {
		m.type = 3;
	}
	if (a->powder && m.type == 1) {
		hurt_unit(a, ceiling_hp(p) / 4);
		announce("Powder exploded!");
		return;
	}
	if ((m.flags & 32) && m.category == 2) {
		for (int j = 0; j < LANES; j++) {
			if (j != pos && alive(j) && unit_at(j)->snatch) {
				unit_at(j)->snatch = false;
				if (rule == 213 && !can_camouflage(unit_at(j))) {
					announce("The move failed.");
					return;
				}
				apply_secondary(j, j, rule, &m, -1);
				int snatch = serial_index(289);
				if (const MovePresentation *page = load_attack(snatch, false, 771)) {
					active_presentation = page;
					fight.actor = j;
					fight.hit = 1 << pos;
					move_hits = 1;
					last_category = 2;
					shiny_move_user = unit_at(j)->p.training.shiny;
				}
				announce("The move was snatched!");
				return;
			}
		}
	}
	if (rule == 213 && !can_camouflage(a)) {
		announce("The move failed.");
		return;
	}
	if (!depth && slot >= 0) {
		if (a->charging) {
			a->charging = a->locked = 0;
			a->vanished = false;
			b->carrier = -1;
		} else if (rule != 311 && charging_move(rule) && active_item(a, "Power Herb")) {
			// Skip the charge turn except Sky Drop. A sunny Solar Beam
			// already bypasses charging and does not consume the item.
			spend_held(a);
			if (rule == 145) {
				stage_change(a, 2, 1);
			}
		} else if (charging_move(rule)) {
			if (rule == 311) {
				if (b->weight >= 2000 || b->sub) {
					announce("Cannot lift the target.");
					return;
				}
				b->carrier = pos;
			}
			a->charging = rule;
			a->locked = slot + 1;
			a->vanished = rule == 155 || rule == 255 || rule == 256 || rule == 263 || rule == 272 || rule == 311;
			if (rule == 145) {
				stage_change(a, 2, 1);
			}
			if (!m.alternate) {
				m.alternate = load_attack(id, true);
			}
			if (m.alternate) {
				last_category = 2;
				active_presentation = m.alternate;
				move_hits = 1;
				fight.hit |= 1 << pos;
			}
			announce("Charging up!");
			return;
		}
		if (rule == 26) {
			if (!a->bide) {
				a->taken = 0;
				a->bide = 2;
				a->locked = slot + 1;
			} else {
				a->bide--;
			}
			if (a->bide) {
				if (const MovePresentation *page = load_attack(id, false)) {
					active_presentation = page;
					fight.hit = 1 << pos;
					move_hits = 1;
					last_category = 2;
					shiny_move_user = p->training.shiny;
				}
				announce("Storing energy!");
				return;
			}
			a->locked = 0;
			m.aim = ONE_FOE;
		}
		if (rule == 27 || rule == 159) {
			if (!a->rampage) {
				a->rampage = rule == 159 ? 3 : 2 + roll(2);
			}
			if (rule == 159) {
				a->uproar = a->rampage;
				for (int i = 0; i < LANES; i++) {
					if (alive(i) && unit_at(i)->p.condition == SLEEPING) {
						clear_status(unit_at(i));
					}
				}
			}
			if (--a->rampage) {
				a->locked = slot + 1;
			} else {
				a->locked = 0;
				if (rule == 27) {
					a->confusion = 2 + roll(4);
				}
			}
		}
	}
	if (rule == 89 || rule == 144 || rule == 227 || rule == 26) {
		if (alive(a->source)) {
			target = a->source;
		}
		m.aim = ONE_FOE;
	}
	if (rule == 366 || rule == 391) {
		m.aim = EVERYONE;
	}
	if (rule == 301 || (rule >= 324 && rule <= 326 && !fight.side[team_of(pos)].pledge)) {
		for (int i = fight.current; i < fight.total; i++) {
			int other = fight.order[i].actor;
			Unit *ally = unit_at(other);
			if (other == pos || team_of(other) != team_of(pos) || !alive(other) || ally->chosen < 0 || ally->done) {
				continue;
			}
			int next = moves[ally->chosen].routine;
			if (rule == 301) {
				if (next == 301) {
					rearrange(other, true);
				}
			} else if (next >= 324 && next <= 326 && next != rule) {
				fight.side[team_of(pos)].pledge = rule;
				rearrange(other, true);
				announce("Waiting for a combined attack.");
				return;
			}
		}
	}
	int eject = -1, card = -1;
	if (rule == 307 && (fight.horde || (fight.foes == 3 && pos == start_of(team_of(pos)) + 1) || !alive(start_of(team_of(pos)) + end_of(team_of(pos)) - 1 - pos) || fight.foes == 1)) {
		announce("The move failed.");
		return;
	}
	unsigned variant = elemental_sequence(m.serial, m.type);
	switch (m.serial) {
		case 117:
			if (rule == 26) {
				variant = 764;
			}
			break;
		case 174:
			if (has_type(p, 13)) {
				variant = 768;
			}
			break;
		case 558:
			if (fight.fusion == 336) {
				variant = 788;
			}
			break;
		case 559:
			if (fight.fusion == 335) {
				variant = 789;
			}
			break;
		case 620:
			if (species[a->base].number == 384 && species[a->base].mega == p->id + 1) {
				variant = 792;
			}
			break;
	}
	const int secret_visual = rule == 197 ? prepare_secret_power(m, current_environment()) : 0;
	int mask = target_mask(pos, target, &m, rule);
	if (rule == 366 || rule == 391) {
		for (int i = 0; i < LANES; i++) {
			if (team_of(i) != team_of(pos)) {
				mask &= ~(1 << i);
			}
		}
	}
	bool spread = (mask & (mask - 1)) != 0;
	int damage_sum = 0, success = 0;
	focus_pair(pos, target);
	ability_event(0, AE_BEFORE, &m, 0, false, 0);
	release_pair(pos, target);
	last_type = m.type;
	last_category = m.category;
	flash_side = 1;
	for (int j = 0; j < LANES && alive(pos); j++) {
		if (!(mask & (1 << j)) || !alive(j)) {
			continue;
		}
		Unit *d = unit_at(j);
		if (rule == 292 && !has_type(&d->p, type_at(p, 0)) && (type_at(p, 1) < 0 || !has_type(&d->p, type_at(p, 1)))) {
			continue;
		}
		if (!can_connect(pos, j, rule, &m, caller)) {
			if (!detail_line[0]) {
				announce("It missed!");
			}
			continue;
		}
		if (rule == 28) {
			bool reflect = (d->magic_coat || (named_ability(d, "Magic Bounce") && !ignores_defender(a))) && (m.flags & 16);
			int source = reflect ? j : pos, dest = reflect ? pos : j;
			if (m.serial == 46 && named_ability(unit_at(dest), "Soundproof") && !ignores_defender(unit_at(source))) {
				announce("Soundproof!");
			} else if (displace(source, dest, false)) {
				fight.hit |= 1 << dest;
				success++;
			} else {
				announce("The move failed.");
			}
			continue;
		}
		if (rule == 402) {
			// Reuse the instructed battler's prior slot and target, without replanning the round.
			int other = d->last, k = d->turns;
			if (depth || d->charge || d->locked || d->charging || other < 0 || k < 0 || k >= slots(&d->p) ||
					technique(&d->p, k) != moves + other || !can_pick(j, k) || puff_restricted(j, d->lock_aim, moves[other]) || moves[other].routine == 402 || moves[other].routine == 80 ||
					moves[other].routine == 403 || moves[other].routine == 407 || moves[other].routine == 170 || charging_move(moves[other].routine)) {
				continue;
			}
			int queued = d->chosen;
			spend_move_pp(j, k, d->lock_aim, moves[other]);
			d->used |= 1 << k;
			if (!team_of(j)) {
				record_move(d->index, other);
			}
			fight.actor = j;
			perform_arena_move(j, k, d->lock_aim, other, depth + 1);
			d->chosen = queued;
			return;
		}
		if (rule == 393 && team_of(j) == team_of(pos)) {
			last_category = 2;
			if (m.alternate) {
				m.presentation = m.alternate;
			}
			if (d->p.hp >= ceiling_hp(&d->p) || a->heal_block || d->heal_block || (d->sub && !named_ability(a, "Infiltrator"))) {
				continue;
			}
			heal_unit(d, (ceiling_hp(&d->p) + 1) / 2);
			fight.hit |= 1 << j;
			success++;
			continue;
		}
		if ((rule == 177 && ((!a->held && !d->held) || sticky(a, d) || protected_item(a) || protected_item(d) || d->sub)) ||
				(rule == 323 && (!a->held || d->held || protected_item(a)))) {
			continue;
		}
		if ((rule == 381 && p->hp >= ceiling_hp(p)) || (rule == 386 && (d->heal_block || d->p.hp >= ceiling_hp(&d->p))) || (rule == 390 && a->laser_focus) || (rule == 399 && !d->p.condition) || (rule == 387 && d->stage[1] <= -6) ||
				(rule == 391 && strcmp(ability_of(&d->p)->name, "Plus") && strcmp(ability_of(&d->p)->name, "Minus"))) {
			continue;
		}
		if (m.category == 2) {
			if ((d->magic_coat || (named_ability(d, "Magic Bounce") && !ignores_defender(a))) && j != pos && (m.flags & 16)) {
				apply_secondary(j, pos, rule, &m, -1);
				announce("Reflected!");
			} else {
				apply_secondary(pos, j, rule, &m, slot);
			}
			fight.hit |= 1 << j;
			success++;
			continue;
		}
		// Brick Break removes the screens during damage. Covet transfers
		// the item during the secondary step. Snapshot the original target.
		const TeamSide &side = fight.side[team_of(j)];
		bool barrier = m.serial == 280 && (side.screen || side.reflect || side.aurora);
		bool covet = m.serial == 343 && !a->held && d->held;
		if (rule == 148 && d->delayed) {
			announce("A future strike is already set.");
			continue;
		}
		int hp_before = d->p.hp;
		int hits = hit_total(pos, &m, rule), landed = 0;
		bool sub = d->sub != 0;
		for (int k = 0; k < hits && alive(pos) && alive(j); k++) {
			if (rule == 104 && k && !named_ability(a, "Skill Link") && !can_connect(pos, j, rule, &m, caller)) {
				break;
			}
			int loss = one_hit(pos, j, m, rule, k, spread, slot);
			if (!loss) {
				break;
			}
			damage_sum += loss;
			fight.hits[j].record(d->p.hp);
			landed++;
		}
		if (rule == 148 && d->delayed) {
			// A successful cast schedules damage without counting as a hit.
			fight.future_move[j] = id;
			fight.future_source[j] = pos;
			fight.hit |= 1 << j;
			success++;
			last_category = 2;
			continue;
		}
		if (landed) {
			if (barrier) {
				variant = 770;
			}
			fight.hit |= 1 << j;
			move_hits = max2(move_hits, landed);
			success++;
			bool suppressed = regular_secondary(&m) && (named_ability(a, "Sheer Force") || (named_ability(d, "Shield Dust") && !ignores_defender(a) && !(rule == 385 && spread)));
			if (!suppressed && (!sub || (m.flags & 0x100) || rule == 228 || rule == 129 || m.self || named_ability(a, "Infiltrator")) && !(rule == 404 && success > 1)) {
				apply_secondary(pos, j, rule, &m, slot);
			}
			if (covet && !d->held) {
				variant = 778;
			}
			// Resolve Dragon Tail and Circle Throw before consulting a held
			// item. Never test the replacement's held item for the previous hit.
			if (j == pos || !alive(j) || d->p.hp >= hp_before) {
				continue;
			}
			if (rule == 313 && !sub && alive(pos) && displace(pos, j, false)) {
				if (!fight.retreat && (m.serial == 509 || m.serial == 525)) {
					queue_effect(id, pos, 1 << j, m.serial == 509 ? 102 : 103);
				}
				continue;
			}
			// Knock Off and Thief have already resolved. A substitute alone
			// cannot trigger a switch. Compare the speed of eligible holders.
			if (active_item(d, "Eject Button") && can_leave(j) && (eject < 0 || agent_speed(j) > agent_speed(eject))) {
				eject = j;
			} else if (active_item(d, "Red Card") && can_leave(pos) && (card < 0 || agent_speed(j) > agent_speed(card))) {
				card = j;
			}
		}
	}
	if (success) {
		if (rule == 397) {
			consume_fire(p);
		}
		if (m.serial == 721) {
			fight.ion = true;
		}
		// Resolve the move actually used (including calls and reflected
		// moves) only after accuracy, protection and target checks.
		if (!m.presentation) {
			// Borrow only the animation. Never spend the donor move's PP
			// or apply its type, damage, targets or secondary effects.
			if (secret_visual && m.serial == 290) {
				m.presentation = load_attack(serial_index(secret_visual), false);
			}
			if (!m.presentation) {
				m.presentation = load_attack(id, false, find_variant(id, variant) ? variant : 0);
			}
		}
		if (m.serial == 120 || m.serial == 153) {
			queue_effect(id, pos, fight.hit, m.serial == 120 ? 109 : 767);
		}
		if (m.presentation) {
			active_presentation = m.presentation;
			// Capture the user before recoil or a forced switch can change the lane.
			shiny_move_user = p->training.shiny;
			if (!move_hits) {
				move_hits = 1;
			}
		}
	}
	if (rule == 419 && strcmp(ability_of(p)->name, "Magic Guard")) {
		hurt_unit(a, (ceiling_hp(p) + 1) / 2);
	}
	if (rule == 7 || (rule == 320 && success)) {
		p->hp = 0;
	}
	if (!success && rule == 45) {
		hurt_unit(a, ceiling_hp(p) / 2);
	}
	if (!success) {
		a->streak = 0;
	}
	if (success) {
		if (rule == 329 && alive(pos) && !a->transformed && species[a->base].song_form) {
			p->base_hp = species[a->base].hp;
			p->id = p->id == a->base ? species[a->base].song_form - 1 : a->base;
			a->weight = species[p->id].weight;
			sight(p->id);
			announce("Changed form!");
		}
		if (rule == 34 && !team_of(pos)) {
			fight.bonus += 5 * p->level;
		}
		if (rule == 80) {
			a->charge = 1;
		}
		if (rule == 161) {
			stage_change(a, 2, -a->stock);
			stage_change(a, 4, -a->stock);
			a->stock = 0;
		}
		if (rule == 222 || rule == 233) {
			a->spent = a->held;
			a->held = 0;
		}
		if (rule == 254) {
			hurt_unit(a, ceiling_hp(p) / 4);
		} else if (m.recoil && damage_sum) {
			hurt_unit(a, (damage_sum * m.recoil + 2048) / 4096);
		}
		if (rule == 301) {
			fight.round = 1;
		}
		if (rule == 302 && !fight.echoed) {
			fight.echoed = true;
			fight.echo = min2(4, fight.echo + 1);
		}
	}
	if (rule == 117 && !depth) {
		if (success && ++a->rollout < 5) {
			a->locked = slot + 1;
		} else {
			a->locked = a->rollout = 0;
		}
	}
	if (m.type == 3) {
		a->charge_boost = 0;
	}

	fight.fusion = success && (rule == 335 || rule == 336) ? rule : 0;
	fight.last = id;
	if (spread && success > 0) {
		snprintf(detail_line, sizeof detail_line, "%d targets affected.", success);
	}
	if (!success && !detail_line[0]) {
		announce("No target was hit.");
	}
	if (move_hits > 1) {
		snprintf(detail_line, sizeof detail_line, "Hit %d times!", move_hits);
	}
	// Finish recoil and bookkeeping on the original attacker. Only then
	// can a replacement occupy that position and receive its entry effects.
	if (eject >= 0) {
		spend_held(unit_at(eject));
		switch_attack(eject, false);
	} else if (card >= 0 && alive(pos)) {
		spend_held(unit_at(card));
		if (!displace(card, pos, true)) {
			announce("Red Card had no effect.");
		}
	} else if (success && rule == 228 && alive(pos)) {
		switch_attack(pos, false);
	}
}
static void use_attack(int pos, int slot, int target, int depth) {
	Unit *a = unit_at(pos);
	move_hits = 0;
	active_presentation = nullptr;
	detail_line[0] = 0;
	snprintf(feedback, sizeof feedback, "%.18s couldn't move!", species[a->p.id].name);
	int id = slot < 0 ? -1 : (int)(technique(&a->p, slot) - moves);
	int original = a->index;
	perform_arena_move(pos, slot, target, id, depth);
	if (a->index == original) {
		a->failed = !fight.hit && !a->charging;
	}
}
static void tick_down(int *counter) {
	if (*counter > 0) {
		--*counter;
	}
}
static void arena_residual(void) {
	fight.has_damage = false;
	feedback_line("End of turn");
	detail_line[0] = 0;
	for (int i = 0; i < LANES; i++) {
		if (alive(i)) {
			Unit *u = unit_at(i);
			Partner *p = &u->p;
			int hp = ceiling_hp(p), old = p->hp;
			int peer = choose_live(!team_of(i), false);
			if ((effective_weather() == 4 && !has_type(p, 8) && !has_type(p, 12) && !has_type(p, 16)) || (effective_weather() == 3 && !has_type(p, ICE_TYPE))) {
				hurt_unit(u, hp / 16);
			}
			if (battle_terrain == 8 && on_ground(u)) {
				heal_unit(u, hp / 16);
			}
			if (u->delayed && !--u->delayed) {
				int move = fight.future_move[i];
				if (alive(i) && unsigned(move) < unsigned(num_moves)) {
					queue_effect(move, fight.future_source[i], 1 << i, moves[move].serial == 248 ? 769 : 779);
				}
				hurt_unit(u, u->damage_later);
			}
			if (u->wish && !--u->wish) {
				heal_unit(u, u->heal);
			}
			if (u->root) {
				heal_unit(u, hp / 16);
			}
			if (u->ring) {
				heal_unit(u, hp / 16);
			}
			if (alive(u->seed)) {
				int prev = p->hp;
				hurt_unit(u, hp / 8);
				if (prev > p->hp) {
					heal_unit(unit_at(u->seed), prev - p->hp);
				}
			}
			if (u->bind) {
				if (alive(i)) {
					queue_effect(u->binding_move, u->binding_source, 1 << i, 88);
				}
				hurt_unit(u, hp / 8);
				u->bind--;
			}
			if (u->curse) {
				hurt_unit(u, hp / 4);
			}
			if (u->nightmare && p->condition == SLEEPING) {
				hurt_unit(u, hp / 4);
			}
			if (fight.side[team_of(i)].sea && !has_type(p, 1)) {
				hurt_unit(u, hp / 8);
			}
			if (p->condition == BURNED || p->condition == POISONED) {
				hurt_unit(u, hp / 8);
			}
			if (p->condition == BAD_POISON) {
				p->turns = min2(15, p->turns + 1);
				hurt_unit(u, hp * p->turns / 16);
			}
			if (u->sleep_next && !--u->sleep_next) {
				set_condition(i, SLEEPING);
			}
			if (u->perish && !--u->perish) {
				p->hp = 0;
			}
			if (peer >= 0) {
				focus_pair(i, peer);
				RuleChain fresh = {};
				hp_response(0, old, &fresh);
				int held = u->held;
				held_response(0, true);
				held_response(0, false);
				if (held && !u->held) {
					u->spent = held;
					u->consumed = is_berry(held);
				}
				if (p->hp) {
					trigger_ability(0, AE_END);
				}
				release_pair(i, peer);
			}
			int *timers[] = { &u->silence, &u->laser_focus, &u->encore, &u->disabled, &u->taunt, &u->embargo, &u->levitate, &u->telekinesis, &u->heal_block, &u->charge_boost, &u->uproar };
			for (unsigned k = 0; k < sizeof timers / sizeof *timers; k++) {
				tick_down(timers[k]);
			}
			u->age++;
			if (old != p->hp) {
				fight.has_damage = true;
				fight.hit |= 1 << i;
			}
		}
	}
	for (int k = 0; k < 2; k++) {
		TeamSide *s = fight.side + k;
		int *timers[] = { &s->aurora, &s->mist, &s->screen, &s->reflect, &s->veil, &s->tailwind, &s->lucky, &s->rainbow, &s->swamp, &s->sea, &s->retaliate };
		for (unsigned j = 0; j < sizeof timers / sizeof *timers; j++) {
			tick_down(timers[j]);
		}
	}
	tick_down(&fight.trick);
	tick_down(&fight.wonder);
	tick_down(&fight.gravity);
	tick_down(&fight.magic);
	check_active_seeds();
	tick_down(&fight.water);
	tick_down(&fight.mud);
	tick_down(&fight.lock);
	fight.round = 0;
	if (!fight.echoed) {
		fight.echo = 0;
	}
	fight.echoed = false;
	if (weather_left && !--weather_left) {
		change_climate(weather[game.map], 0);
		weather_left = 0;
		fight.has_damage = true;
	}
	if (terrain_left && !--terrain_left) {
		change_climate(-1, tile_terrain());
		terrain_left = 0;
		fight.has_damage = true;
	}
}

#endif // MOVE_EFFECTS_H
