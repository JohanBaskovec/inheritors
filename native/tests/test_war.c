/* Armies and war: recruiting, declaring, the federation, sieges, peace, and the computer's wars. */
#include <string.h>

#include "check.h"
#include "game.h"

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

static void test_armies(void) {
    game_new(&g, 4);
    CHECK(player(&g)->army.troops == 0 && player(&g)->army.target == -1 && player(&g)->army.commander == -1, "you land without an army");
    for (int f = 1; f < g.faction_count; f++) CHECK(g.factions[f].army.troops > 0, "house %d lands with troops", f);
    for (int k = 0; k < WAR_MAX; k++) CHECK(!g.wars[k].on, "no wars yet");
    int credits = player(&g)->credits, pop = player(&g)->population;
    CHECK(do_recruit(&g, 3) == NULL, "recruited");
    CHECK(player(&g)->army.troops == 0 && player(&g)->army.recruits == 3 && player(&g)->population == pop - 3 && player(&g)->credits == credits - 3 * TROOP_CREDITS,
          "troops are colonists, trained first");
    for (int d = 0; d < RECRUIT_DAYS - 1; d++) work_day(&g);
    CHECK(player(&g)->army.troops == 0, "still training");
    work_day(&g);
    CHECK(player(&g)->army.troops == 3 && !player(&g)->army.recruits, "trained");
    CHECK(can_recruit(&g, 1000) != NULL, "not more than you can pay or spare");
    CHECK(can_build_drones(&g, 1) != NULL, "drones need machine parts");
    g.world.tiles[player(&g)->capital].stock[RES_PARTS] = 10;
    CHECK(do_build_drones(&g, 2) == NULL && player(&g)->army.new_drones == 2, "drones being built");
    for (int d = 0; d < DRONE_DAYS; d++) work_day(&g);
    CHECK(player(&g)->army.drones == 2, "drones built");
    CHECK(g.world.tiles[player(&g)->capital].stock[RES_PARTS] == 10 - 2 * DRONE_PARTS, "parts used");
    CHECK(do_disband(&g, false, 1) == NULL && player(&g)->army.troops == 2 && player(&g)->population == pop - 2, "a troop goes home");
    double before = field_strength(&g, 0);
    int head = player(&g)->head;
    CHECK(can_command(&g, head) && do_set_commander(&g, head) == NULL, "the head leads");
    CHECK(field_strength(&g, 0) >= before, "a commander adds strength");
    CHECK(home_strength(&g, 0) == field_strength(&g, 0), "home, the army guards it all");
    /* Pay: troops and drones cost credits each season. */
    credits = player(&g)->credits;
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    war_season(&g, &rep);
    CHECK(player(&g)->credits == credits - 2 * TROOP_UPKEEP - 2 * DRONE_UPKEEP, "paid the army");
    player(&g)->credits = 0;
    war_season(&g, &rep);
    CHECK(player(&g)->army.troops == 0, "unpaid troops go home");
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

static void test_sieges(void) {
    game_new(&g, 6);
    int foe = 2;
    do_leave_federation(&g);
    g.event_count = 0;
    do_declare_war(&g, foe);
    int target = building_of(&g, foe, -1);
    CHECK(target >= 0, "an enemy building");
    CHECK(can_besiege(&g, target) != NULL, "no army, no siege");
    player(&g)->army.troops = 400;
    player(&g)->credits = 100000;
    g.factions[foe].army.troops = 0;
    CHECK(do_besiege(&g, target) == NULL && player(&g)->army.target == target, "marching");
    CHECK(home_strength(&g, 0) == 0, "the army is away");
    int kind = g.world.tiles[target].building;
    SeasonReport rep;
    for (int t = 0; t < SIEGE_WINS + 2 && g.world.tiles[target].owner == foe; t++) {
        memset(&rep, 0, sizeof rep);
        g.turn++;
        war_season(&g, &rep);
        answer_all(&g);
    }
    CHECK(g.world.tiles[target].owner == 0 && g.world.tiles[target].building == kind, "the holding fell to you");
    CHECK(player(&g)->army.target == -1, "the army comes home");
    const War *w = war_between_c(&g, 0, foe);
    if (w) CHECK(score_for(w, 0) > 0, "the war goes your way: %d", score_for(w, 0));
    /* Taking the seat moves it; taking everything ends the house. */
    game_new(&g, 6);
    do_leave_federation(&g);
    g.event_count = 0;
    do_declare_war(&g, foe);
    for (int i = 0; i < world_size(&g.world); i++)
        if (g.world.tiles[i].owner == foe && g.world.tiles[i].building && i != g.factions[foe].capital) g.world.tiles[i].building = B_NONE;
    player(&g)->army.troops = 2000;
    player(&g)->credits = 100000;
    g.factions[foe].army.troops = 0;
    do_besiege(&g, g.factions[foe].capital);
    for (int t = 0; t < HALL_SIEGE_WINS + 2 && !g.factions[foe].gone; t++) {
        g.turn++;
        war_season(&g, NULL);
        answer_all(&g);
    }
    CHECK(g.factions[foe].gone && !g.factions[foe].member, "the house is no more");
    CHECK(!war_between_c(&g, 0, foe), "its war ended");
    for (int i = 0; i < world_size(&g.world); i++) CHECK(g.world.tiles[i].owner != foe, "its land is free");
}

static void test_peace(void) {
    game_new(&g, 7);
    int foe = 3;
    do_leave_federation(&g);
    g.event_count = 0;
    do_declare_war(&g, foe);
    PeaceTerms t;
    CHECK(peace_terms(&g, foe, &t) && t.white && t.tribute < 0 && t.whole, "white peace at an even score");
    CHECK(do_make_peace(&g, foe, PEACE_TRIBUTE) != NULL, "no tribute yet");
    CHECK(do_make_peace(&g, foe, PEACE_WHITE) == NULL && !war_between_c(&g, 0, foe), "peace");
    CHECK(in_truce(&g, 0, foe) && can_declare_war(&g, foe) != NULL, "a truce follows");
    /* Winning, they pay. */
    game_new(&g, 7);
    do_leave_federation(&g);
    g.event_count = 0;
    do_declare_war(&g, foe);
    war_between(&g, 0, foe)->score = TRIBUTE_SCORE + 5;
    g.factions[foe].credits = 1000;
    int credits = player(&g)->credits;
    CHECK(peace_terms(&g, foe, &t) && t.tribute == 250, "tribute offered: %d", t.tribute);
    CHECK(do_make_peace(&g, foe, PEACE_TRIBUTE) == NULL && player(&g)->credits == credits + 250, "tribute paid");
    /* Losing badly, they demand it on a card. */
    game_new(&g, 7);
    do_leave_federation(&g);
    g.event_count = 0;
    do_declare_war(&g, foe);
    g.event_count = 0;
    war_between(&g, 0, foe)->score = -80;
    g.factions[foe].army.troops = 0;
    war_season(&g, NULL);
    bool card = false;
    for (int k = 0; k < g.event_count; k++) card |= g.events[k].def == EV_WAR && strstr(g.events[k].title, "demands");
    CHECK(card, "a demand for tribute");
}

static void test_federation(void) {
    game_new(&g, 8);
    do_leave_federation(&g);
    const char *why = rejoin_blocked(&g, 0);
    CHECK(why && strstr(why, "quarters"), "too soon: %s", why ? why : "allowed");
    g.turn += REJOIN_AFTER;
    CHECK(rejoin_blocked(&g, 0) == NULL, "after a spell of peace");
    for (int f = 1; f < g.faction_count; f++) g.opinion[f][0] = 60;
    CHECK(do_ask_rejoin(&g) == NULL && player(&g)->member, "welcomed back by friends");
    do_leave_federation(&g);
    g.turn += REJOIN_AFTER;
    for (int f = 1; f < g.faction_count; f++) g.opinion[f][0] = -80;
    do_ask_rejoin(&g);
    CHECK(!player(&g)->member && player(&g)->left_turn == g.turn, "turned away, wait again");
}

static void test_ai_war(void) {
    /* A strong house that hates a weak neighbour goes to war, leaving the federation if it must. */
    int started = 0;
    for (uint32_t seed = 1; seed <= 4; seed++) {
        game_new(&g, seed);
        int a = 1, b = 2;
        g.opinion[a][b] = -100;
        g.factions[a].army.troops = 200;
        g.factions[a].credits = 5000;
        g.factions[b].army.troops = 0;
        for (int t = 0; t < 120 && !war_between_c(&g, a, b); t++) {
            g.turn++;
            g.factions[a].army.troops = 200;
            g.factions[a].credits = 5000;
            g.opinion[a][b] = -100;
            war_season(&g, NULL);
            g.event_count = 0;
        }
        const War *w = war_between_c(&g, a, b);
        if (!w) continue;
        started++;
        CHECK(w->attacker == a || w->defender == a, "seed %u: its own war", seed);
        if (w->attacker == a && g.factions[b].member) CHECK(!g.factions[a].member, "seed %u: it left the federation to fight a member", seed);
        /* At war, it marches on something it can take. */
        g.factions[a].army.troops = 200;
        g.turn++;
        war_season(&g, NULL);
    }
    CHECK(started >= 2, "hatred and strength lead to war: %d of 4", started);
}

static void test_years(void) {
    /* Decades of play: wars come and go, and the books stay straight. */
    for (uint32_t seed = 3; seed <= 11; seed += 4) {
        game_new(&g, seed);
        for (int t = 0; t < 120 && !g.over; t++) {
            end_turn(&g);
            answer_all(&g);
            for (int f = 0; f < g.faction_count; f++) {
                const Army *a = &g.factions[f].army;
                CHECK(a->troops >= 0 && a->drones >= 0, "seed %u: house %d's army", seed, f);
                if (f != g.player && !g.factions[f].gone) CHECK(g.factions[f].credits >= 0 || a->troops == 0, "seed %u: house %d pays its troops", seed, f);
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
    }
}

/* Your seat is a generator, not a hall: it still stands behind a hall's walls, and raids never burn it. */
static void test_seat(void) {
    game_new(&g, 3749085903u);
    int seat = player(&g)->capital;
    CHECK(g.world.tiles[seat].building != B_HALL && seat_like(&g, seat), "your seat counts as a hall");
    CHECK(wins_to_take(&g, seat) == HALL_SIEGE_WINS, "it takes a hall's battles");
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
    test_armies();
    test_declaring();
    test_sieges();
    test_seat();
    test_peace();
    test_federation();
    test_ai_war();
    test_years();
}
