/* Armies and war: barracks, units on the map, moving, battles, occupying holdings, declaring, the
 * federation, peace, and the computer's wars. */
#include <math.h>
#include <string.h>

#include "check.h"
#include "game.h"
#include "hex.h"
#include "unit_fixtures.h"

static Game g;

static int building_of(const Game *x, int f, int kind) {
    for (int i = 0; i < world_size(&x->world); i++)
        if (x->world.tiles[i].owner == f && x->world.tiles[i].building && (kind < 0 || x->world.tiles[i].building == kind) && i != x->factions[f].capital)
            return i;
    return -1;
}

static void answer_all(Game *x) {
    while (x->event_count) {
        int p = 0;
        while (p < x->events[0].choice_count && choice_blocked(x, p)) p++;
        if (p == x->events[0].choice_count) {
            x->event_count = 0;
            break;
        }
        resolve_event(x, p);
    }
}

/* Open, empty plains: no owner, building, road, village or unit. */
static bool open_plain(const Game *x, int i) {
    const Tile *t = &x->world.tiles[i];
    return t->owner == NO_OWNER && !t->building && !t->road && t->terrain == TERRAIN_PLAINS && clan_at(x, i) < 0 && unit_at(x, i) < 0;
}

/* An open plain with a row of open plains east of it, `len` long; or -1. */
static int open_row(const Game *x, int len) {
    const World *w = &x->world;
    for (int i = 0; i < world_size(w); i++) {
        int c = i % w->width, ok = c + len < w->width;
        for (int k = 0; k <= len && ok; k++) ok = open_plain(x, i + k);
        if (ok) return i;
    }
    return -1;
}

/* A finished barracks of f on an empty hex of its own land; its index. */
static int give_barracks(Game *x, int f) {
    for (int i = 0; i < world_size(&x->world); i++) {
        Tile *t = &x->world.tiles[i];
        if (t->owner != f || t->building || t->road || i == x->factions[f].capital || !building_fits(B_BARRACKS, t->terrain)) continue;
        t->building = B_BARRACKS;
        return i;
    }
    return -1;
}

static void days(Game *x, int n) {
    for (int d = 0; d < n; d++) units_day(x);
}

static void at_war(Game *x, int foe) {
    do_leave_federation(x);
    x->event_count = 0;
    do_declare_war(x, foe);
    answer_all(x);
}

static void test_barracks(void) {
    game_new(&g, 4);
    CHECK(units_of(&g, 0, -1) == 0 && player(&g)->army.target == -1, "you land without an army");
    for (int f = 1; f < g.faction_count; f++) CHECK(units_of(&g, f, UNIT_TROOP) > 0, "house %d lands with soldiers", f);
    for (int k = 0; k < WAR_MAX; k++) CHECK(!g.wars[k].on, "no wars yet");
    CHECK(can_train(&g, player(&g)->capital, UNIT_TROOP, 0) != NULL, "soldiers train only at a barracks");
    int b = give_barracks(&g, 0);
    CHECK(b >= 0, "a barracks");
    player(&g)->credits = 1000;
    int credits = player(&g)->credits, pop = player(&g)->population;
    CHECK(do_train(&g, b, UNIT_TROOP, 0) == NULL && do_train(&g, b, UNIT_TROOP, 0) == NULL, "two in training");
    CHECK(training_of(&g, 0, UNIT_TROOP) == 2 && player(&g)->population == pop - 2 && player(&g)->credits == credits - 2 * TROOP_CREDITS,
          "soldiers are colonists, trained first");
    int left;
    CHECK(queue_at(&g, b, &left) == 2 && left == RECRUIT_DAYS, "the queue: %d days left", left);
    days(&g, RECRUIT_DAYS - 1);
    CHECK(units_of(&g, 0, UNIT_TROOP) == 0, "still training");
    days(&g, 1);
    CHECK(units_of(&g, 0, UNIT_TROOP) == 1 && training_of(&g, 0, UNIT_TROOP) == 1, "one at a time");
    int u = unit_at(&g, b);
    if (u < 0)
        for (int k = 0; k < g.unit_count; k++)
            if (g.units[k].used && g.units[k].owner == 0) u = k;
    CHECK(u >= 0 && hex_distance_i(g.units[u].at, b, g.world.width) <= 1, "it steps out beside the barracks");
    days(&g, RECRUIT_DAYS);
    CHECK(units_of(&g, 0, UNIT_TROOP) == 2 && !training_of(&g, 0, -1), "both trained");
    /* Drones take machine parts; the queue has a limit. */
    CHECK(can_train(&g, b, UNIT_DRONE, 0) != NULL, "drones need machine parts");
    g.world.tiles[player(&g)->capital].stock[RES_PARTS] = 10;
    CHECK(do_train(&g, b, UNIT_DRONE, 0) == NULL, "a drone being built");
    CHECK(g.world.tiles[player(&g)->capital].stock[RES_PARTS] == 10 - DRONE_PARTS, "parts used");
    for (int k = 1; k < BARRACKS_QUEUE; k++) do_train(&g, b, UNIT_TROOP, 0);
    CHECK(queue_at(&g, b, NULL) == BARRACKS_QUEUE && can_train(&g, b, UNIT_TROOP, 0) != NULL, "a full barracks");
    days(&g, DRONE_DAYS);
    CHECK(units_of(&g, 0, UNIT_DRONE) == 1, "the drone is out");
    /* Lose the barracks and its trainees go home. */
    pop = player(&g)->population;
    int queued = training_of(&g, 0, UNIT_TROOP);
    g.world.tiles[b].building = B_NONE;
    days(&g, 1);
    CHECK(!training_of(&g, 0, -1) && player(&g)->population == pop + queued, "trainees back to work");
    /* Disbanding sends a soldier home. */
    pop = player(&g)->population;
    for (int k = 0; k < g.unit_count; k++)
        if (g.units[k].used && g.units[k].owner == 0 && g.units[k].kind == UNIT_TROOP) {
            CHECK(do_disband_unit(&g, k) == NULL, "disbanded");
            break;
        }
    CHECK(units_of(&g, 0, UNIT_TROOP) == 1 && player(&g)->population == pop + 1, "a soldier goes home");
    double before = field_strength(&g, 0);
    /* A grown member of the family commands a unit: a post at court, its war skill the unit's strength. */
    int fam[PEOPLE_MAX], nf = free_family(&g, 0, fam), led = -1;
    for (int k = 0; k < g.unit_count && led < 0; k++)
        if (g.units[k].used && g.units[k].owner == 0) led = k;
    CHECK(nf > 0 && led >= 0, "someone to lead, something to lead");
    double alone = unit_strength(&g, &g.units[led]);
    CHECK(!do_appoint(&g, fam[0], (Post){POST_COMMANDER, (int16_t)led}), "appointed: %s", do_appoint(&g, fam[0], (Post){POST_COMMANDER, (int16_t)led}));
    CHECK(g.units[led].leader == fam[0] && leader_of(&g, &g.units[led]) == &g.people[fam[0]], "leads it");
    int sk[SKILL_COUNT];
    effective_skills(&g.people[fam[0]], sk);
    CHECK(fabs(unit_strength(&g, &g.units[led]) - alone * (1 + (sk[SK_WAR] * COMMAND_PER_WAR) / command_of(&g, 0))) < 1e-9, "war %d: strength %.3f from %.3f", sk[SK_WAR], unit_strength(&g, &g.units[led]), alone);
    CHECK(field_strength(&g, 0) >= before, "a commander adds strength");
    CHECK(can_appoint(&g, 0, player(&g)->head, (Post){POST_COMMANDER, (int16_t)led}) != NULL, "the head rules, and leads no unit");
    /* Pay: soldiers and drones cost credits each season. */
    credits = player(&g)->credits;
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    war_season(&g, &rep);
    CHECK(player(&g)->credits == credits - TROOP_UPKEEP - DRONE_UPKEEP, "paid the army");
    player(&g)->credits = 0;
    war_season(&g, &rep);
    CHECK(units_of(&g, 0, UNIT_TROOP) == 0, "unpaid soldiers go home");
    CHECK(g.people[fam[0]].post == POST_NONE || g.units[led].used, "a commander's post ends with the unit");
}

static void test_moving(void) {
    game_new(&g, 5);
    int a = open_row(&g, 4);
    CHECK(a >= 0, "open plains");
    int u = spawn_unit(&g, 0, UNIT_TROOP, a);
    CHECK(u >= 0 && g.units[u].at == a, "a soldier on the plain");
    int per = (TERRAIN[TERRAIN_PLAINS].move + 1) / 2;
    CHECK(route_days(&g, u, a + 4) == (4 * TERRAIN[TERRAIN_PLAINS].move + 1) / 2, "four hexes: %d days", route_days(&g, u, a + 4));
    CHECK(do_order(&g, u, a + 4) == NULL && g.units[u].to == a + 4, "sent");
    days(&g, per - 1);
    CHECK(g.units[u].at == a, "a step takes days");
    days(&g, 1);
    CHECK(g.units[u].at == a + 1, "one step");
    days(&g, 3 * per);
    CHECK(g.units[u].at == a + 4 && g.units[u].to < 0, "there");
    /* Roads are quicker, rail quicker still. */
    for (int k = 0; k <= 4; k++) g.world.tiles[a + k].road = ROAD_ROAD;
    CHECK(do_order(&g, u, a) == NULL, "back");
    days(&g, 4 * MOVE_ROAD / 2);
    CHECK(g.units[u].at == a, "by road: a hex a day");
    for (int k = 0; k <= 4; k++) g.world.tiles[a + k].road = ROAD_RAIL;
    do_order(&g, u, a + 4);
    days(&g, 2);
    CHECK(g.units[u].at == a + 4, "by rail: two a day");
    /* One to a hex: a second sent to the same place stops beside it. */
    int v = spawn_unit(&g, 0, UNIT_TROOP, a);
    CHECK(v >= 0 && v != u, "a second soldier");
    do_order(&g, v, a + 4);
    days(&g, 10);
    CHECK(g.units[v].at != a + 4 && g.units[v].to < 0 && hex_distance_i(g.units[v].at, a + 4, g.world.width) == 1, "it stops beside its friend");
    /* Sent together, they spread out around the hex. */
    int group[5] = {u, v};
    for (int k = 2; k < 5; k++) group[k] = spawn_unit(&g, 0, UNIT_TROOP, a);
    CHECK(do_order_group(&g, group, 5, a + 2) == 5, "five sent");
    for (int k = 0; k < 5; k++)
        for (int j = k + 1; j < 5; j++) CHECK(g.units[group[k]].to != g.units[group[j]].to || g.units[group[k]].to < 0, "each to its own hex");
    days(&g, 20);
    for (int k = 0; k < 5; k++) CHECK(hex_distance_i(g.units[group[k]].at, a + 2, g.world.width) <= 2, "gathered round");
    for (int k = 0; k < g.unit_count; k++)
        for (int j = k + 1; j < g.unit_count; j++) CHECK(!g.units[k].used || !g.units[j].used || g.units[k].at != g.units[j].at, "one to a hex");
    /* Where they may not go. */
    int theirs = building_of(&g, 1, -1);
    CHECK(theirs >= 0 && can_order(&g, u, theirs) != NULL, "another house's land, at peace");
    if (g.clan_count) CHECK(can_order(&g, u, g.clans[0].village) != NULL, "a village");
}

static void test_battle(void) {
    game_new(&g, 6);
    int foe = 2;
    at_war(&g, foe);
    const War *w = war_between_c(&g, 0, foe);
    CHECK(w != NULL, "at war");
    set_units(&g, foe, -1, 0);
    int a = open_row(&g, 4);
    int them = spawn_unit(&g, foe, UNIT_TROOP, a + 4);
    int mine[3];
    for (int k = 0; k < 3; k++) mine[k] = spawn_unit(&g, 0, UNIT_TROOP, a);
    CHECK(them >= 0 && g.units[them].at == a + 4, "theirs on the plain");
    CHECK(do_order_group(&g, mine, 3, a + 4) == 3, "three sent against it");
    for (int k = 0; k < 3; k++) CHECK(g.units[mine[k]].to == a + 4, "all go for it");
    int score = score_for(w, 0);
    for (int d = 0; d < 60 && units_of(&g, foe, -1); d++) units_day(&g);
    CHECK(!units_of(&g, foe, -1), "it fell after days of fighting");
    CHECK(units_of(&g, 0, -1) >= 1, "three beat one");
    CHECK(score_for(w, 0) >= score + SCORE_KILL, "the war goes your way: %d", score_for(w, 0));
    /* The wounded heal at home. */
    int u = -1;
    for (int k = 0; k < g.unit_count; k++)
        if (g.units[k].used && g.units[k].owner == 0) u = k;
    g.units[u].hp = 50;
    days(&g, 1);
    CHECK(g.units[u].hp == 50 + UNIT_HEAL_AWAY, "slowly away from home: %d", g.units[u].hp);
}

/* Standing still a unit digs in; an attack's odds come from imagined battles and change nothing. */
static void test_odds(void) {
    game_new(&g, 6);
    int foe = 2;
    at_war(&g, foe);
    set_units(&g, foe, -1, 0);
    set_units(&g, 0, -1, 0);
    int a = open_row(&g, 4);
    int them = spawn_unit(&g, foe, UNIT_TROOP, a + 4);
    CHECK(them >= 0 && !fortified(&g.units[them]), "fresh on the plain");
    double before = unit_defence(&g, &g.units[them]);
    days(&g, FORTIFY_DAYS);
    CHECK(fortified(&g.units[them]), "dug in after %d days: %d", FORTIFY_DAYS, g.units[them].still);
    CHECK(fabs(unit_defence(&g, &g.units[them]) - before * FORTIFY_DEFENCE) < 1e-9, "and holds better");
    int mine[3];
    for (int k = 0; k < 3; k++) mine[k] = spawn_unit(&g, 0, UNIT_TROOP, a);
    uint32_t rng = g.rng;
    Odds one = attack_odds(&g, mine, 1, them), three = attack_odds(&g, mine, 3, them);
    CHECK(g.rng == rng, "imagining changes nothing");
    CHECK(one.chance < 0.5, "one against one dug in: %.2f", one.chance);
    CHECK(three.chance > 0.9 && three.days > 0 && three.hurt > 0, "three against one: %.2f in %.1f days, %.0f health", three.chance, three.days, three.hurt);
    CHECK(three.attack > one.attack && fabs(one.defence - three.defence) < 1e-9, "strength against strength");
    /* Marching undoes it. */
    CHECK(!do_order(&g, mine[0], a + 2), "one goes forward");
    days(&g, 1);
    CHECK(!g.units[mine[0]].still, "on the move, not dug in");
    /* The fight goes as the odds said, more or less. */
    CHECK(do_order_group(&g, mine, 3, a + 4) == 3, "all three attack");
    int d = 0;
    while (g.units[them].used && d < 60) days(&g, 1), d++;
    CHECK(!g.units[them].used, "it fell in %d days", d);
}

static int unit_on(Game *x, int f, int at);

/* A gun, built with alloy, strikes from two hexes away without being struck back, holds a hex poorly and occupies nothing. */
static void test_guns(void) {
    game_new(&g, 6);
    int foe = 2;
    at_war(&g, foe);
    set_units(&g, foe, -1, 0);
    set_units(&g, 0, -1, 0);
    int b = give_barracks(&g, 0);
    CHECK(b >= 0, "a barracks");
    g.factions[0].credits = 1000;
    for (int i = 0; i < world_size(&g.world); i++)
        if (g.world.tiles[i].owner == 0) g.world.tiles[i].stock[RES_ALLOY] = 0;
    CHECK(can_train(&g, b, UNIT_GUN, 0) && strstr(can_train(&g, b, UNIT_GUN, 0), "alloy"), "needs alloy: %s", can_train(&g, b, UNIT_GUN, 0));
    g.world.tiles[g.factions[0].capital].stock[RES_ALLOY] = GUN_ALLOY;
    CHECK(!do_train(&g, b, UNIT_GUN, 0), "built with alloy");
    CHECK(g.world.tiles[g.factions[0].capital].stock[RES_ALLOY] == 0 && g.factions[0].credits == 1000 - GUN_CREDITS, "paid for");
    days(&g, GUN_DAYS);
    CHECK(units_of(&g, 0, UNIT_GUN) == 1, "out in %d days", GUN_DAYS);
    set_units(&g, 0, -1, 0);
    int a = open_row(&g, 4);
    int gun = spawn_unit(&g, 0, UNIT_GUN, a), them = spawn_unit(&g, foe, UNIT_TROOP, a + 2);
    CHECK(g.units[gun].at == a && g.units[them].at == a + 2, "two hexes apart");
    CHECK(fabs(unit_defence(&g, &g.units[gun]) - TERRAIN[g.world.tiles[a].terrain].defence * GUN_DEFENCE) < 1e-9, "it holds a hex poorly");
    int list[1] = {gun};
    Odds o = attack_odds(&g, list, 1, them);
    CHECK(o.chance > 0.99 && o.hurt == 0, "from afar it can't lose: %.2f, %.0f", o.chance, o.hurt);
    CHECK(!do_order(&g, gun, a + 2), "sent at it");
    days(&g, 1);
    CHECK(g.units[gun].foe == them && g.units[gun].at == a, "it fires from where it stands");
    int d = 0;
    while (g.units[them].used && d < 60) days(&g, 1), d++;
    CHECK(!g.units[them].used && g.units[gun].hp == UNIT_HP, "it fell in %d days; the gun untouched: %d", d, g.units[gun].hp);
    /* Guns don't occupy. */
    int target = building_of(&g, foe, -1);
    g.units[gun].at = (int16_t)target, g.units[gun].to = -1, g.units[gun].foe = -1;
    CHECK(occupy_aim(&g, &g.units[gun]) == 0, "it holds no ground");
}

/* Soldiers eat what the colonists leave; without food they weaken, and at last go home to eat. */
static void test_rations(void) {
    game_new(&g, 6);
    set_units(&g, 0, -1, 0);
    int cap = g.factions[0].capital;
    for (int k = 0; k < 4; k++) spawn_unit(&g, 0, UNIT_TROOP, cap);
    spawn_unit(&g, 0, UNIT_DRONE, cap);
    static Production p;
    double scale = 1.0 / QUARTER_DAYS;
    produce(&g, 0, &p, scale);
    CHECK(fabs(p.ration_needed - 4 * TROOP_FOOD * scale) < 1e-9, "four soldiers eat, the drone doesn't: %.4f", p.ration_needed);
    CHECK(fabs(p.ration_eaten - p.ration_needed) < 1e-9, "fed from the stores");
    economy_day(&g);
    CHECK(!g.factions[0].hungry, "not hungry");
    for (int i = 0; i < world_size(&g.world); i++)
        if (g.world.tiles[i].owner == 0) g.world.tiles[i].stock[RES_FOOD] = 0;
    produce(&g, 0, &p, scale);
    CHECK(p.ration_eaten == 0 && p.ration_needed > 0, "nothing to eat");
    g.factions[0].hungry = true;
    int u = -1;
    for (int k = 0; k < g.unit_count && u < 0; k++)
        if (g.units[k].used && g.units[k].owner == 0 && g.units[k].kind == UNIT_TROOP) u = k;
    int drone = -1;
    for (int k = 0; k < g.unit_count && drone < 0; k++)
        if (g.units[k].used && g.units[k].owner == 0 && g.units[k].kind == UNIT_DRONE) drone = k;
    g.units[drone].hp = 50;
    days(&g, 1);
    CHECK(g.units[u].hp == UNIT_HP - UNIT_HUNGER, "a hungry soldier weakens: %d", g.units[u].hp);
    CHECK(g.units[drone].hp > 50, "a drone doesn't eat, and heals");
    int pop = g.factions[0].population;
    days(&g, UNIT_HP / UNIT_HUNGER);
    CHECK(units_of(&g, 0, UNIT_TROOP) == 0 && g.factions[0].population == pop + 4, "they went home to eat: %d left, %d colonists", units_of(&g, 0, UNIT_TROOP),
          g.factions[0].population);
    CHECK(units_of(&g, 0, UNIT_DRONE) == 1, "the drone stays");
}

/* An enemy unit's zone of control: stepping into it ends the day, slipping through it is slow. */
static void test_zones(void) {
    game_new(&g, 6);
    int foe = 2;
    at_war(&g, foe);
    set_units(&g, foe, -1, 0);
    set_units(&g, 0, -1, 0);
    const World *w = &g.world;
    int a = open_row(&g, 4), by = -1;
    /* A hex off the row beside both a+1 and a+2. */
    int nb[6], n = hex_neighbors(a + 1, w->width, w->height, nb);
    for (int k = 0; k < n && by < 0; k++)
        if (nb[k] / w->width != a / w->width && hex_distance_i(nb[k], a + 2, w->width) == 1 && open_plain(&g, nb[k])) by = nb[k];
    CHECK(by >= 0, "a hex beside the row");
    if (by < 0) return;
    int them = unit_on(&g, foe, by);
    CHECK(them >= 0, "theirs beside the row");
    CHECK(enemy_zone(&g, 0, a + 1) && enemy_zone(&g, 0, a + 2) && !enemy_zone(&g, 0, a + 4), "its zone");
    CHECK(!enemy_zone(&g, foe, a + 1), "not to its own side");
    int u = unit_on(&g, 0, a + 1);
    CHECK(!do_order(&g, u, a + 2), "yours slips past it");
    days(&g, 1);
    CHECK(g.units[u].next == a + 2 && g.units[u].cost == 2 * step_cost(&g, a + 1, a + 2), "twice as slow: %d", g.units[u].cost);
    /* On a road, it would cover a hex a day; stepping into the zone it stops for the day. */
    set_units(&g, 0, -1, 0);
    for (int k = 0; k <= 4; k++) g.world.tiles[a + k].road = ROAD_RAIL;
    u = unit_on(&g, 0, a);
    CHECK(!do_order(&g, u, a + 4), "along the rail");
    days(&g, 1);
    CHECK(g.units[u].at == a + 1, "stopped beside it: at %d, not %d", g.units[u].at - a, 2);
}

/* An empty, unowned forest hex beside another, the first holding a den; the second, or -1. */
static int den_beside(Game *x) {
    const World *w = &x->world;
    for (int i = 0; i < world_size(w); i++) {
        const Tile *t = &w->tiles[i];
        if (t->terrain != TERRAIN_FOREST || t->owner != NO_OWNER || t->building || clan_at(x, i) >= 0 || unit_at(x, i) >= 0) continue;
        int nb[6], n = hex_neighbors(i, w->width, w->height, nb);
        for (int k = 0; k < n; k++) {
            const Tile *s = &w->tiles[nb[k]];
            if (s->terrain != TERRAIN_FOREST || s->owner != NO_OWNER || s->building || clan_at(x, nb[k]) >= 0 || unit_at(x, nb[k]) >= 0) continue;
            x->world.tiles[i].building = B_DEN;
            return nb[k];
        }
    }
    return -1;
}

/* A unit of f put down on hex `at`. */
static int unit_on(Game *x, int f, int at) {
    int u = spawn_unit(x, f, UNIT_TROOP, at);
    if (u >= 0) x->units[u].at = (int16_t)at;
    return u;
}

/* The Weave fights: blood spilled in its forest angers it, and its creatures hunt units that linger near its dens. */
static void test_weave_fights(void) {
    game_new(&g, 6);
    set_units(&g, 0, -1, 0);
    int at = den_beside(&g);
    CHECK(at >= 0, "a den in the forest");
    if (at < 0) return;
    CHECK(den_reach(&g, at), "within its reach");
    int u = unit_on(&g, 0, at);
    CHECK(u >= 0 && g.units[u].at == at, "your soldier beside it");
    g.weave.regard[0] = 0;
    CHECK(!creatures_hunt(&g, 0, at), "it only watches those it doesn't mind");
    days(&g, 30);
    CHECK(g.units[u].used && g.units[u].hp == UNIT_HP && !g.units[u].lurk, "untouched: %d", g.units[u].hp);
    g.weave.regard[0] = -30;
    CHECK(creatures_hunt(&g, 0, at), "hostile, it hunts");
    days(&g, WEAVE_LINGER_DAYS);
    CHECK(g.units[u].hp == UNIT_HP && g.units[u].lurk == WEAVE_LINGER_DAYS, "not at once: lurk %d", g.units[u].lurk);
    int d = 0;
    while (g.units[u].used && d < 120) days(&g, 1), d++;
    CHECK(!g.units[u].used, "the creatures killed it in %d days", d);
    const ChronicleEntry *last = chronicle_at(&g, g.chronicle_count - 1);
    CHECK(last && strstr(last->text, "creatures"), "the chronicle tells it: %s", last ? last->text : "");
    /* A pact holds them back. */
    g.weave.pact_until[0] = g.day + 400;
    u = unit_on(&g, 0, at);
    days(&g, 30);
    CHECK(g.units[u].used && g.units[u].hp == UNIT_HP, "a pact keeps them off: %d", g.units[u].hp);
    g.weave.pact_until[0] = 0;
    set_units(&g, 0, -1, 0);
    /* Fighting in the forest angers it, on both sides. */
    int foe = 2;
    at_war(&g, foe);
    set_units(&g, foe, -1, 0);
    g.weave.regard[0] = g.weave.regard[foe] = 0;
    int nb[6], n = hex_neighbors(at, g.world.width, g.world.height, nb), there = -1;
    for (int k = 0; k < n && there < 0; k++)
        if (!g.world.tiles[nb[k]].building && unit_at(&g, nb[k]) < 0 && clan_at(&g, nb[k]) < 0) there = nb[k];
    CHECK(there >= 0, "room beside it");
    if (there < 0) return;
    int mine = unit_on(&g, 0, there), them = unit_on(&g, foe, at);
    CHECK(mine >= 0 && them >= 0, "two units face each other");
    CHECK(!do_order(&g, mine, at), "yours attacks theirs in the forest");
    days(&g, 3);
    CHECK(g.units[mine].foe == them || !g.units[them].used, "they fight");
    CHECK(weave_regard(&g, 0) <= -WEAVE_BATTLE_HARM + 1e-9, "it thinks less of you: %.2f", weave_regard(&g, 0));
    CHECK(weave_regard(&g, foe) <= -WEAVE_BATTLE_HARM + 1e-9, "and of them: %.2f", weave_regard(&g, foe));
}

/* Standing on an enemy holding occupies it: it stops working, counts for the war, and peace can cede it. */
static void test_occupation(void) {
    game_new(&g, 6);
    int foe = 2;
    at_war(&g, foe);
    set_units(&g, foe, -1, 0);
    int target = building_of(&g, foe, -1);
    CHECK(target >= 0 && !seat_like(&g, target), "an enemy building");
    int kind = g.world.tiles[target].building;
    int u = spawn_unit(&g, 0, UNIT_TROOP, target);
    CHECK(u >= 0, "a soldier");
    if (g.units[u].at != target) do_order(&g, u, target);
    for (int d = 0; d < 30 && g.units[u].at != target; d++) units_day(&g);
    CHECK(g.units[u].at == target, "standing on it");
    units_day(&g);
    CHECK(occupier_at(&g, target) == u && occupy_aim(&g, &g.units[u]) == 1, "occupying it");
    War *w = (War *)war_between_c(&g, 0, foe);
    int before = score_for(w, 0);
    for (int d = 0; d < OCCUPY_DAYS && !g.world.tiles[target].held; d++) units_day(&g);
    const Tile *t = &g.world.tiles[target];
    CHECK(t->held == 1 && t->owner == foe && t->building == kind, "occupied, still theirs: held %d, owner %d", t->held, t->owner);
    CHECK(score_for(w, 0) == before + SCORE_OCCUPY, "the war goes your way: %d", score_for(w, 0));
    CHECK(held_holdings(&g, 0, foe) == 1, "one holding occupied");
    units_day(&g);
    CHECK(t->held == 1 && occupier_at(&g, target) < 0, "nothing more to do there");
    PeaceTerms pt;
    peace_terms(&g, foe, &pt);
    CHECK(pt.cede == 1 && pt.cede_ok == (score_for(w, 0) >= CEDE_SCORE), "they would cede it at +%d: %d", CEDE_SCORE, pt.cede_ok);
    w->score = w->attackers & 1 ? CEDE_SCORE : -CEDE_SCORE;
    peace_terms(&g, foe, &pt);
    CHECK(pt.cede_ok, "ceding at +%d", CEDE_SCORE);
    int land = 0;
    for (int i = 0; i < world_size(&g.world); i++) land += g.world.tiles[i].owner == 0;
    CHECK(!do_make_peace(&g, foe, PEACE_CEDE), "peace on those terms");
    CHECK(t->owner == 0 && !t->held && t->building == kind, "the holding is yours: owner %d", t->owner);
    int now = 0;
    for (int i = 0; i < world_size(&g.world); i++) now += g.world.tiles[i].owner == 0;
    CHECK(now > land, "with land: %d hexes, were %d", now, land);
    CHECK(!war_between_c(&g, 0, foe), "the war is over");

    /* Freed: the owner stands on its occupied holding; white peace hands back the rest. */
    game_new(&g, 6);
    at_war(&g, foe);
    set_units(&g, foe, -1, 0);
    target = building_of(&g, foe, -1);
    w = (War *)war_between_c(&g, 0, foe);
    int score0 = w->score;
    occupy_holding(&g, 0, target);
    CHECK(g.world.tiles[target].held == 1 && w->score != score0, "occupied");
    int v = spawn_unit(&g, foe, UNIT_TROOP, target);
    if (g.units[v].at != target) do_order(&g, v, target);
    for (int d = 0; d < 30 && g.units[v].at != target; d++) units_day(&g);
    units_day(&g);
    CHECK(occupy_aim(&g, &g.units[v]) == -1, "freeing it");
    for (int d = 0; d < OCCUPY_DAYS + 2 && g.world.tiles[target].held; d++) units_day(&g);
    CHECK(!g.world.tiles[target].held && w->score == score0, "freed: score %d, was %d", w->score, score0);
    occupy_holding(&g, 0, target);
    end_war_with(&g, foe, 0, 0);
    CHECK(!g.world.tiles[target].held && g.world.tiles[target].owner == foe, "white peace hands it back");

    /* Razed: the building is gone, the land stays theirs, and they think worse of you. */
    game_new(&g, 6);
    at_war(&g, foe);
    set_units(&g, foe, -1, 0);
    target = building_of(&g, foe, -1);
    u = spawn_unit(&g, 0, UNIT_TROOP, target);
    if (g.units[u].at != target) do_order(&g, u, target);
    for (int d = 0; d < 30 && g.units[u].at != target; d++) units_day(&g);
    CHECK(can_raze(&g, u) != NULL, "not before it is occupied: %s", can_raze(&g, u));
    occupy_holding(&g, 0, target);
    CHECK(!can_raze(&g, u), "razing: %s", can_raze(&g, u));
    w = (War *)war_between_c(&g, 0, foe);
    int s1 = score_for(w, 0), o1 = opinion_of(&g, foe, 0), other = foe == 1 ? 3 : 1, p1 = opinion_of(&g, other, 0);
    CHECK(!do_raze(&g, u) && g.units[u].raze, "ordered to raze");
    CHECK(work_need(&g, &g.units[u]) == RAZE_DAYS, "razing takes %d days", RAZE_DAYS);
    for (int d = 0; d < RAZE_DAYS + 1 && g.world.tiles[target].building; d++) units_day(&g);
    t = &g.world.tiles[target];
    CHECK(!t->building && !t->held && t->owner == foe, "razed: building %d, owner %d", t->building, t->owner);
    CHECK(score_for(w, 0) == s1 + SCORE_RAZE, "score %d, was %d", score_for(w, 0), s1);
    CHECK(opinion_of(&g, foe, 0) <= o1 + RAZE_OPINION + 1 && opinion_of(&g, other, 0) < p1, "they think worse of you: %d, others %d", opinion_of(&g, foe, 0) - o1, opinion_of(&g, other, 0) - p1);
    CHECK(!g.units[u].raze, "done");
    CHECK(can_raze(&g, u) != NULL, "nothing left to raze");
    int seat2 = g.factions[foe].capital;
    occupy_holding(&g, 0, seat2);
    int s2 = spawn_unit(&g, 0, UNIT_TROOP, seat2);
    if (s2 >= 0 && g.units[s2].at == seat2) CHECK(do_raze(&g, s2) != NULL, "a seat can't be razed");

    /* The seat takes longer, can't be ceded, and the house lives on. */
    game_new(&g, 6);
    at_war(&g, foe);
    set_units(&g, foe, -1, 0);
    int seat = g.factions[foe].capital;
    CHECK(occupy_need(&g, seat) == OCCUPY_DAYS_SEAT, "a seat takes %d days", OCCUPY_DAYS_SEAT);
    int group[3];
    for (int k = 0; k < 3; k++) group[k] = spawn_unit(&g, 0, UNIT_TROOP, seat);
    do_order_group(&g, group, 3, seat);
    int d = 0;
    for (; d < 200 && !g.world.tiles[seat].held; d++) units_day(&g);
    CHECK(g.world.tiles[seat].held == 1 && !g.factions[foe].gone, "the seat is occupied, the house lives");
    CHECK(d < OCCUPY_DAYS_SEAT, "friends beside it hurry the occupying: %d days", d);
    int others = 0;
    for (int i = 0; i < world_size(&g.world); i++) others += i != seat && g.world.tiles[i].held == 1 && g.world.tiles[i].owner == foe;
    CHECK(held_holdings(&g, 0, foe) == others, "a seat is never ceded: %d of %d", held_holdings(&g, 0, foe), others + 1);
}

static void test_declaring(void) {
    game_new(&g, 5);
    int foe = 1;
    const char *why = can_declare_war(&g, foe);
    CHECK(why && strstr(why, "federation"), "members never fight: %s", why ? why : "allowed");
    int before = g.opinion[2][0];
    CHECK(do_leave_federation(&g) == NULL && !player(&g)->member, "you left");
    CHECK(g.opinion[2][0] == before + LEAVE_OPINION, "members think less of you");
    CHECK(seats_of(&g, 0) == 0, "no seat outside");
    CHECK(can_declare_war(&g, foe) == NULL, "free to fight now");
    g.event_count = 0;
    CHECK(do_declare_war(&g, foe) == NULL, "war");
    const War *w = war_between_c(&g, 0, foe);
    CHECK(w && w->attacker == 0 && w->defender == foe && score_for(w, 0) == 0, "the war is on");
    CHECK(opinion_of(&g, foe, 0) <= WAR_OPINION, "they hate you for it: %d", opinion_of(&g, foe, 0));
    CHECK(wars_of(&g, 0) == 1 && (enemies_of(&g, 0) >> foe & 1), "at war with them");
    /* The members may have joined on the defender's side, by council vote. */
    for (int f = 1; f < g.faction_count; f++)
        if (f != foe && in_war(w, f)) CHECK((w->defenders >> f & 1) && g.factions[f].member, "member %d joined the defence", f);
    CHECK(can_declare_war(&g, foe) != NULL, "not twice");
    /* Under the law of claims, members need a claim; under the open law, influence. */
    game_new(&g, 5);
    g.factions[0].member = g.factions[1].member = true;
    g.factions[1].member = false;
    why = can_declare_war(&g, 1);
    CHECK(why && strstr(why, "claim"), "claims only: %s", why ? why : "allowed");
    g.claims = 1u << 1;
    CHECK(can_declare_war(&g, 1) == NULL, "a claim allows it");
    g.claims = 0;
    g.laws[LAW_WAR] = WAR_OPEN;
    g.factions[0].influence = 5;
    why = can_declare_war(&g, 1);
    CHECK(why && strstr(why, "influence"), "costs influence: %s", why ? why : "allowed");
    g.factions[0].influence = 30;
    CHECK(do_declare_war(&g, 1) == NULL && g.factions[0].influence == 30 - NO_CLAIM_INFLUENCE, "paid in influence");
}

static void test_peace(void) {
    game_new(&g, 7);
    int foe = 3;
    at_war(&g, foe);
    /* A soldier on their land walks home when peace comes. */
    int theirs = -1;
    for (int i = 0; i < world_size(&g.world) && theirs < 0; i++)
        if (g.world.tiles[i].owner == foe && !g.world.tiles[i].building && unit_at(&g, i) < 0 && clan_at(&g, i) < 0) theirs = i;
    int u = theirs >= 0 ? spawn_unit(&g, 0, UNIT_TROOP, theirs) : -1;
    CHECK(u >= 0 && g.world.tiles[g.units[u].at].owner == foe, "a soldier on their land");
    PeaceTerms t;
    CHECK(peace_terms(&g, foe, &t) && t.white && t.tribute < 0 && t.whole, "white peace at an even score");
    CHECK(do_make_peace(&g, foe, PEACE_TRIBUTE) != NULL, "no tribute yet");
    CHECK(do_make_peace(&g, foe, PEACE_WHITE) == NULL && !war_between_c(&g, 0, foe), "peace");
    CHECK(in_truce(&g, 0, foe) && can_declare_war(&g, foe) != NULL, "a truce follows");
    CHECK(u >= 0 && g.units[u].to >= 0 && g.world.tiles[g.units[u].to].owner == 0, "it heads home");
    for (int d = 0; d < 200 && g.units[u].to >= 0; d++) units_day(&g);
    CHECK(g.world.tiles[g.units[u].at].owner == 0, "home");
    /* Winning, they pay. */
    game_new(&g, 7);
    at_war(&g, foe);
    war_between(&g, 0, foe)->score = TRIBUTE_SCORE + 5;
    g.factions[foe].credits = 1000;
    int credits = player(&g)->credits;
    CHECK(peace_terms(&g, foe, &t) && t.tribute == 250, "tribute offered: %d", t.tribute);
    CHECK(do_make_peace(&g, foe, PEACE_TRIBUTE) == NULL && player(&g)->credits == credits + 250, "tribute paid");
    /* Losing badly, they demand it on a card. */
    game_new(&g, 7);
    at_war(&g, foe);
    g.event_count = 0;
    war_between(&g, 0, foe)->score = -80;
    set_units(&g, foe, -1, 0);
    war_season(&g, NULL);
    bool card = false;
    for (int k = 0; k < g.event_count; k++) card |= g.events[k].def == EV_WAR && strstr(g.events[k].title, "demands");
    CHECK(card, "a demand for tribute");
}

static void test_federation(void) {
    game_new(&g, 8);
    do_leave_federation(&g);
    const char *why = rejoin_blocked(&g, 0);
    CHECK(why && strstr(why, "peace first"), "too soon: %s", why ? why : "allowed");
    g.day += REJOIN_AFTER;
    CHECK(rejoin_blocked(&g, 0) == NULL, "after a spell of peace");
    for (int f = 1; f < g.faction_count; f++) g.opinion[f][0] = 60;
    CHECK(do_ask_rejoin(&g) == NULL && player(&g)->member, "welcomed back by friends");
    do_leave_federation(&g);
    g.day += REJOIN_AFTER;
    for (int f = 1; f < g.faction_count; f++) g.opinion[f][0] = -80;
    do_ask_rejoin(&g);
    CHECK(!player(&g)->member && player(&g)->left_day == g.day, "turned away, wait again");
}

static void test_ai_war(void) {
    /* A strong house that hates a weak neighbour goes to war, leaving the federation if it must,
     * and marches on it. */
    int started = 0, marched = 0;
    for (uint32_t seed = 1; seed <= 4; seed++) {
        game_new(&g, seed);
        int a = 1, b = 2;
        set_units(&g, a, -1, 40);
        set_units(&g, b, -1, 0);
        for (int t = 0; t < 120 && !war_between_c(&g, a, b); t++) {
            g.day = quarter_day(++g.turn);
            if (units_of(&g, a, -1) < 40) set_units(&g, a, -1, 40);
            g.factions[a].credits = 5000;
            g.opinion[a][b] = -100;
            ai_war(&g, a, NULL);
            war_season(&g, NULL);
            g.event_count = 0;
        }
        const War *w = war_between_c(&g, a, b);
        if (!w) continue;
        started++;
        CHECK(w->attacker == a || w->defender == a, "seed %u: its own war", seed);
        if (w->attacker == a && g.factions[b].member) CHECK(!g.factions[a].member, "seed %u: it left the federation to fight a member", seed);
        /* At war, its units march on what it can take. */
        set_units(&g, b, -1, 0);
        int near = 1 << 30;
        for (int d = 0; d < 120 && war_between_c(&g, a, b); d++, g.day++) units_day(&g);
        for (int u = 0; u < g.unit_count; u++)
            if (g.units[u].used && g.units[u].owner == a)
                for (int i = 0; i < world_size(&g.world); i++)
                    if (g.world.tiles[i].owner == b && g.world.tiles[i].building) {
                        int dd = hex_distance_i(g.units[u].at, i, g.world.width);
                        if (dd < near) near = dd;
                    }
        marched += near <= 2 || !war_between_c(&g, a, b) || g.factions[b].gone;
    }
    CHECK(started >= 2, "hatred and strength lead to war: %d of 4", started);
    CHECK(marched >= 1, "its units march on the enemy: %d of %d", marched, started);
}

static void test_years(void) {
    /* Decades of play: wars come and go, armies are trained and paid, and the books stay straight. */
    int barracks = 0;
    for (uint32_t seed = 3; seed <= 11; seed += 4) {
        game_new(&g, seed);
        for (int t = 0; t < 120 && !g.over; t++) {
            end_turn(&g);
            answer_all(&g);
            for (int f = 0; f < g.faction_count; f++)
                if (f != g.player && !g.factions[f].gone && g.factions[f].used)
                    CHECK(g.factions[f].credits >= 0 || units_of(&g, f, UNIT_TROOP) == 0, "seed %u: house %d pays its soldiers", seed, f);
            static uint8_t seen[MAP_MAX_TILES];
            memset(seen, 0, sizeof seen);
            for (int u = 0; u < g.unit_count; u++) {
                const Unit *x = &g.units[u];
                if (!x->used) continue;
                int o = x->owner;
                CHECK(o >= 0 && o < g.faction_count && !g.factions[o].gone, "seed %u: unit %d has a house", seed, u);
                CHECK(x->hp > 0 && x->hp <= UNIT_HP, "seed %u: unit %d's health %d", seed, u, x->hp);
                CHECK(!seen[x->at], "seed %u: one unit to hex %d", seed, x->at);
                CHECK(clan_at(&g, x->at) < 0, "seed %u: no unit in a village", seed);
                seen[x->at] = 1;
            }
            for (int k = 0; k < WAR_MAX; k++) {
                const War *w = &g.wars[k];
                if (!w->on) continue;
                CHECK((w->attackers >> w->attacker & 1) && (w->defenders >> w->defender & 1), "seed %u: leaders on their sides", seed);
                CHECK(!(w->attackers & w->defenders), "seed %u: nobody on both sides", seed);
                CHECK(!(g.factions[w->attacker].member && g.factions[w->defender].member), "seed %u: members never fight each other", seed);
            }
            for (int i = 0; i < world_size(&g.world); i++) {
                int o = g.world.tiles[i].owner;
                if (g.world.tiles[i].building && !is_organ(g.world.tiles[i].building)) CHECK(o >= 0 && !g.factions[o].gone, "seed %u: hex %d is held", seed, i);
            }
        }
        for (int f = 1; f < g.faction_count; f++) barracks += building_of(&g, f, B_BARRACKS) >= 0;
    }
    CHECK(barracks >= 2, "the computer's houses build barracks: %d", barracks);
}

/* Your seat is a generator, not a hall: it still stands behind a hall's walls. */
static void test_seat(void) {
    game_new(&g, 3749085903u);
    int seat = player(&g)->capital;
    CHECK(g.world.tiles[seat].building != B_HALL && seat_like(&g, seat), "your seat counts as a hall");
    CHECK(occupy_need(&g, seat) == OCCUPY_DAYS_SEAT, "it takes a hall's time to occupy");
    do_leave_federation(&g);
    do_declare_war(&g, 1);
    answer_all(&g);
    for (int t = 0; t < 12 && !g.over; t++) {
        end_turn(&g);
        answer_all(&g);
        if (!g.over) CHECK(g.world.tiles[seat].owner == 0 && g.world.tiles[seat].building, "the seat stands until taken");
    }
    if (g.over) CHECK(g.world.tiles[seat].owner != 0, "the game ends only when the seat falls");
}

void test_war(void) {
    test_barracks();
    test_moving();
    test_battle();
    test_occupation();
    test_declaring();
    test_seat();
    test_peace();
    test_odds();
    test_zones();
    test_rations();
    test_guns();
    test_weave_fights();
    test_federation();
    test_ai_war();
    test_years();
}
