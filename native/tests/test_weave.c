/* The Weave: its regard for each house, axes and fire, spores and the Touched, communion, its yearly turn and its cards. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "unit_fixtures.h"
#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

static Game g;
static SeasonReport rep;

static void season(void) {
    memset(&rep, 0, sizeof rep);
    weave_season(&g, &rep);
}

/* A forest hex no village stands on and no house holds, preferably next to your land. */
static int open_forest(void) {
    int fallback = -1;
    for (int i = 0; i < world_size(&g.world); i++) {
        const Tile *t = &g.world.tiles[i];
        if (t->terrain != TERRAIN_FOREST || t->owner != NO_OWNER || t->building || clan_at(&g, i) >= 0) continue;
        if (fallback < 0) fallback = i;
        int nb[6], n = hex_neighbors(i, g.world.width, g.world.height, nb);
        for (int k = 0; k < n; k++)
            if (g.world.tiles[nb[k]].owner == g.player) return i;
    }
    return fallback;
}

/* An open plains hex next to forest. */
static int edge_plains(void) {
    for (int i = 0; i < world_size(&g.world); i++) {
        const Tile *t = &g.world.tiles[i];
        if (t->terrain == TERRAIN_PLAINS && t->owner == NO_OWNER && !t->building && !t->road && at_forest_edge(&g, i) && clan_at(&g, i) < 0) return i;
    }
    return -1;
}

static void quiet(void) {
    /* Keep the season's other moving parts still. */
    for (int f = 0; f < g.faction_count; f++) g.factions[f].last_pollution = 0;
    g.turn = 1, g.day = quarter_day(g.turn);
}

static void explore_all(void) {
    for (int i = 0; i < world_size(&g.world); i++) g.world.tiles[i].explored = 0xff;
}

static void test_start(void) {
    for (unsigned seed = 1; seed <= 6; seed++) {
        game_new(&g, seed);
        CHECK(g.weave.initial_forests == forest_count(&g) && forest_count(&g) > 20, "seed %u: forests %d", seed, forest_count(&g));
        CHECK(weave_health(&g) == 100, "a whole forest");
        CHECK(weave_regard(&g, g.player) == 0, "it watches you");
        for (int f = 0; f < g.faction_count; f++)
            if (f != g.player) CHECK(weave_regard(&g, f) == (agenda_of(&g, f) == AG_STEWARDS ? WEAVE_STEWARD_START : 0), "warmer toward stewards");
        CHECK(organs(&g, B_NONE, NULL) == 0, "no organs yet");
    }
    CHECK(!strcmp(weave_mood(-70), "furious") && !strcmp(weave_mood(0), "watchful") && !strcmp(weave_mood(70), "kindred"), "moods");
    CHECK(!strcmp(spore_stage(10), "clean air") && !strcmp(spore_stage(80), "the Touched walk among you"), "stages");
}

static void test_harm(void) {
    game_new(&g, 3);
    quiet();
    int you = g.player;
    CHECK(fabs(season_harm(4, 2) - (4 * WEAVE_HARM_PER_POLLUTION + 2 * WEAVE_HARM_PER_NEIGHBOUR)) < 1e-9, "harm adds up");
    CHECK(season_harm(100, 100) == WEAVE_MAX_POLLUTION_HARM + WEAVE_MAX_EDGE_HARM, "and tops out");
    /* Left alone, it calms. */
    season();
    CHECK(fabs(weave_regard(&g, you) - WEAVE_CALM) < 1e-9 && fabs(g.weave.last_change - WEAVE_CALM) < 1e-9, "calm: %.1f", weave_regard(&g, you));
    g.weave.regard[you] = WEAVE_CALM_CAP;
    season();
    CHECK(weave_regard(&g, you) == WEAVE_CALM_CAP, "only so far from calm alone");
    /* A smelter at its edge and smoke. */
    int i = edge_plains();
    CHECK(i >= 0, "a hex at the forest's edge");
    g.world.tiles[i].owner = (int8_t)you;
    g.world.tiles[i].building = B_SMELTER;
    CHECK(edge_buildings(&g, you, NULL) == 1 && building_harm(&g, i) > 0, "it troubles the Weave");
    g.world.tiles[i].building = B_HARVESTER;
    CHECK(edge_buildings(&g, you, NULL) == 0, "a harvester lives gently beside it");
    g.world.tiles[i].building = B_SMELTER;
    g.weave.regard[you] = 0;
    player(&g)->last_pollution = 10;
    season();
    double expect = js_round((0 - season_harm(10, 1) + WEAVE_CALM) * 10) / 10;
    CHECK(fabs(weave_regard(&g, you) - expect) < 1e-9, "hurt: %.1f, expected %.1f", weave_regard(&g, you), expect);
    CHECK(g.weave.memory[you] > 0, "and it remembers");
    /* Under a pact it warms past the calm cap. */
    int other = you == 0 ? 1 : 0;
    g.weave.regard[other] = 60;
    g.factions[other].last_pollution = 0;
    g.weave.pact_until[other] = g.day + 730;
    for (int k = 0; k < g.world.width * g.world.height; k++)
        if (g.world.tiles[k].owner == other && g.world.tiles[k].building && at_forest_edge(&g, k)) g.world.tiles[k].building = B_HARVESTER;
    season();
    CHECK(weave_regard(&g, other) > 60, "a pact warms it further: %.1f", weave_regard(&g, other));
}

static void test_clearing(void) {
    game_new(&g, 4);
    explore_all();
    int you = g.player;
    Faction *me = player(&g);
    me->credits = 1000;
    CHECK(can_clear(&g, me->capital, false) != NULL, "not forest");
    int i = open_forest();
    CHECK(can_clear(&g, i, false) == NULL, "%s", can_clear(&g, i, false));
    CHECK(do_clear(&g, i, false) == NULL && g.world.tiles[i].terrain == TERRAIN_FOREST && tile_job(&g.world.tiles[i]) == JOB_CLEAR, "felling");
    CHECK(strcmp(can_clear(&g, i, true), "Already being cleared") == 0, "once");
    for (int d = 0; d < WEAVE_CLEAR_DAYS; d++) work_day(&g);
    CHECK(g.world.tiles[i].terrain == TERRAIN_PLAINS && !g.world.tiles[i].job, "cleared");
    CHECK(me->credits == 1000 - WEAVE_CLEAR_COST && weave_regard(&g, you) == -WEAVE_CLEAR_HARM && g.weave.memory[you] == WEAVE_CLEAR_HARM, "it costs and hurts");
    CHECK(weave_health(&g) < 100, "a little less forest");
    /* Burning is cheaper and crueller. */
    int pollution = me->pollution;
    i = open_forest();
    CHECK(do_clear(&g, i, true) == NULL, "burning");
    for (int d = 0; d < WEAVE_BURN_DAYS; d++) work_day(&g);
    CHECK(g.world.tiles[i].terrain == TERRAIN_PLAINS, "burned");
    CHECK(weave_regard(&g, you) == -WEAVE_CLEAR_HARM - WEAVE_BURN_HARM && me->pollution == pollution + WEAVE_BURN_POLLUTION, "fire hurts more");
    /* One of its organs, twice over. */
    i = open_forest();
    g.world.tiles[i].building = B_DEN;
    double before = weave_regard(&g, you);
    CHECK(do_clear(&g, i, false) == NULL, "felling an organ");
    for (int d = 0; d < WEAVE_CLEAR_DAYS; d++) work_day(&g);
    CHECK(!g.world.tiles[i].building, "an organ cut down");
    CHECK(weave_regard(&g, you) == before - 2 * WEAVE_CLEAR_HARM, "twice the harm");
    /* Clearing breaks a pact. */
    g.weave.regard[you] = 50;
    g.weave.pact_until[you] = g.day + 730;
    i = open_forest();
    do_clear(&g, i, false);
    CHECK(!weave_pact(&g, you) && weave_regard(&g, you) == 50 - SPORES_PACT_BREAK - WEAVE_CLEAR_HARM, "the pact broken: %.1f", weave_regard(&g, you));
    /* Not a village, nor a harvester's hex, nor without money. */
    if (g.clan_count) CHECK(can_clear(&g, g.clans[0].village, false) != NULL, "a village is not cleared");
    i = open_forest();
    g.world.tiles[i].owner = (int8_t)you;
    g.world.tiles[i].building = B_HARVESTER;
    CHECK(can_clear(&g, i, false) != NULL, "remove the harvester first");
    me->credits = 3;
    CHECK(can_clear(&g, open_forest(), true) != NULL, "fire still costs something");
    /* The clans hear of it. */
    if (g.clan_count) {
        me->credits = 1000;
        double o = clan_opinion(&g, 0, you);
        do_clear(&g, open_forest(), false);
        CHECK(clan_opinion(&g, 0, you) < o, "the Vael hear of it");
    }
}

static void test_harvest(void) {
    game_new(&g, 5);
    int you = g.player;
    int i = open_forest();
    g.world.tiles[i].owner = (int8_t)you;
    g.world.tiles[i].building = B_HARVESTER;
    CHECK(harvest_blocked(&g, i) == NULL, "it tolerates you");
    g.weave.regard[you] = WEAVE_HARVEST_MIN - 1;
    CHECK(harvest_blocked(&g, i) != NULL, "it withholds its growth");
    static Production p;
    produce(&g, you, &p, 1.0);
    CHECK(p.state[i] == ST_STOPPED, "the harvester stands idle");
}

static int family_count(void) {
    int n = 0;
    for (int k = 0; k < g.people_count; k++) n += g.people[k].household == g.player && alive(&g.people[k]);
    return n;
}

static void test_spores(void) {
    game_new(&g, 6);
    quiet();
    int you = g.player;
    Faction *me = player(&g);
    me->credits = 10000;
    CHECK(exposure_gain(&g) == 0, "clean air at the start: %.1f", exposure_gain(&g));
    int i = open_forest();
    g.world.tiles[i].owner = (int8_t)you;
    g.world.tiles[i].building = B_HARVESTER;
    CHECK(exposure_gain(&g) == SPORES_PER_HARVESTER_CREW, "a harvester crew breathes: %.1f", exposure_gain(&g));
    season();
    CHECK(fabs(g.weave.exposure - (SPORES_PER_HARVESTER_CREW - SPORES_DECAY)) < 1e-9, "the colony breathes: %.1f", g.weave.exposure);
    /* Masks cut it, for a price. */
    do_masks(&g, false, true);
    int cost = mask_cost(&g), credits = me->credits;
    CHECK(cost == (int)ceil(me->population * SPORES_MASK_COST), "masks cost %d", cost);
    double before = g.weave.exposure;
    season();
    CHECK(me->credits == credits - cost, "paid");
    CHECK(g.weave.exposure < before + 0.01, "masks: %.1f", g.weave.exposure);
    /* No money: the filters come off. */
    me->credits = 0;
    season();
    CHECK(!g.weave.masks && rep.weave_count > 0, "no money for masks");
    /* The family: at 100 a member becomes Touched. */
    CHECK(family_count() > 0, "a family");
    int k = me->head;
    g.people[k].exposure = 99.5f;
    season();
    CHECK(has_trait(&g.people[k], TR_TOUCHED) && voices(&g) >= 1, "Touched: %.1f", g.people[k].exposure);
    /* Family masks keep them clean. */
    me->credits = 10000;
    do_masks(&g, true, true);
    int other = -1;
    for (int j = 0; j < g.people_count; j++)
        if (j != k && g.people[j].household == you && alive(&g.people[j])) other = j;
    if (other >= 0) {
        g.people[other].exposure = 50;
        season();
        CHECK(g.people[other].exposure < 50, "masked: %.1f", g.people[other].exposure);
    }
    /* Colonists become Touched when the air is thick with spores; the rest fear them. */
    g.weave.exposure = 90;
    do_masks(&g, false, false);
    do_masks(&g, true, false);
    for (int s = 0; s < 40; s++) {
        g.weave.exposure = 90;
        season();
    }
    CHECK(g.weave.touched_colonists > 0 && g.weave.touched_colonists <= (int)floor(me->population * SPORES_TOUCHED_SHARE_MAX), "Touched colonists: %d of %d",
          g.weave.touched_colonists, me->population);
    CHECK(touched_mood(&g) == (int)js_round(g.weave.touched_colonists * SPORES_MOOD_PER_TOUCHED), "fear");
    /* Hired Vael take the forest jobs. */
    if (g.clan_count) {
        g.clans[0].hired = 5;
        CHECK(exposure_gain(&g) < SPORES_PER_HARVESTER_CREW, "hired Vael spare the colony");
    }
}

static void test_communion(void) {
    game_new(&g, 7);
    int you = g.player;
    g.event_count = 0;
    CHECK(can_commune(&g) != NULL, "nobody hears it");
    int k = player(&g)->head;
    g.people[k].traits |= 1u << TR_TOUCHED;
    g.turn = 8, g.day = quarter_day(g.turn);
    CHECK(can_commune(&g) == NULL, "%s", can_commune(&g));
    CHECK(do_commune(&g) == NULL && g.event_count == 1 && g.events[0].def == EV_COMMUNE, "a communion");
    CHECK(can_commune(&g) != NULL, "once a year");
    PendingEvent *e = &g.events[0];
    CHECK(e->subject == k && e->choice_count >= 4, "through %s, %d choices", g.people[k].name, e->choice_count);
    /* Gifts are locked to those it does not trust. */
    int gifts = -1, pact = -1;
    for (int c = 0; c < e->choice_count; c++) {
        if (!strcmp(e->choices[c].label, "Ask for its gifts")) gifts = c;
        if (!strcmp(e->choices[c].label, "Swear the pact of the green")) pact = c;
    }
    CHECK(gifts >= 0 && choice_blocked(&g, gifts) != NULL, "no gifts yet");
    CHECK(pact >= 0 && resolve_event(&g, pact) == NULL, "the pact");
    CHECK(weave_pact(&g, you) && g.weave.pact_until[you] == g.day + SPORES_PACT_DAYS && weave_regard(&g, you) == SPORES_PACT_GAIN, "sworn");
    /* A warm Weave calls you once a year when you have a voice. */
    g.turn = 16, g.day = quarter_day(g.turn);
    g.weave.regard[you] = 40;
    g.weave.pact_until[you] = 0;
    g.factions[you].last_pollution = 0;
    season();
    bool called = false;
    for (int c = 0; c < g.event_count; c++) called |= g.events[c].def == EV_COMMUNE;
    CHECK(called, "it calls you");
}

static void test_year(void) {
    game_new(&g, 8);
    explore_all();
    int you = g.player;
    Faction *me = player(&g);
    /* It grows organs with its biomass. */
    g.turn = 16, g.day = quarter_day(g.turn);
    g.weave.biomass = 500;
    season();
    CHECK(organs(&g, B_NONE, NULL) >= 2 && organs(&g, B_NONE, NULL) <= organ_cap(&g), "organs: %d of %d", organs(&g, B_NONE, NULL), organ_cap(&g));
    for (int i = 0; i < world_size(&g.world); i++)
        if (is_organ(g.world.tiles[i].building)) CHECK(g.world.tiles[i].terrain == TERRAIN_FOREST && g.world.tiles[i].owner == NO_OWNER, "an organ on its forest");
    /* It hates you: storms and overgrowth. */
    int i = edge_plains();
    g.world.tiles[i].owner = (int8_t)you;
    g.world.tiles[i].building = B_SMELTER;
    g.world.tiles[i].tier = TIER_AUTOMATED;
    set_units(&g, you, -1, 0);
    int lost = 0, storms = 0;
    for (int y = 0; y < 8 && !lost; y++) {
        g.turn = 20 + y * 4, g.day = quarter_day(g.turn);
        g.weave.regard[you] = -80;
        for (int f = 0; f < g.faction_count; f++)
            if (f != you) g.weave.regard[f] = 0;
        g.weave.biomass = 400;
        g.weave.spores = 30;
        double exposure = g.weave.exposure;
        me->last_pollution = 0;
        season();
        storms += g.weave.exposure >= exposure + SPORES_STORM_EXPOSURE - SPORES_DECAY - 1;
        lost = g.world.tiles[i].building != B_SMELTER;
    }
    CHECK(storms > 0, "spore storms on you");
    CHECK(lost && g.world.tiles[i].terrain == TERRAIN_FOREST && g.world.tiles[i].owner == NO_OWNER, "your smelter overgrown");
    /* It whispers to houses it likes, and they swear pacts. */
    game_new(&g, 8);
    int other = you == 0 ? 1 : 0;
    g.turn = 16, g.day = quarter_day(g.turn);
    g.weave.regard[other] = 80;
    g.weave.spores = 30;
    int credits = g.factions[other].credits;
    season();
    CHECK(g.factions[other].credits >= credits + WEAVE_WHISPER_GIFT && g.weave.touched[other] > 0, "whispers");
    CHECK(weave_pact(&g, other), "a pact");
}

static void test_house_cuts(void) {
    int cuts = 0;
    for (unsigned seed = 1; seed <= 4; seed++) {
        game_new(&g, seed);
        for (int f = 0; f < g.faction_count; f++)
            if (f != g.player) {
                g.factions[f].credits = 5000;
                g.weave.regard[f] = -70;
                /* Land at the forest's edge. */
                g.world.tiles[edge_plains()].owner = (int8_t)f;
            }
        explore_all();
        for (int s = 1; s < 40; s++) {
            g.turn = s * 4 + 1, g.day = quarter_day(g.turn);
            for (int f = 0; f < g.faction_count; f++)
                if (f != g.player) g.weave.regard[f] = -70;
            season();
            for (int f = 0; f < g.faction_count; f++) ai_forest(&g, f, &rep);
            for (int k = 0; k < rep.weave_count; k++) cuts += strstr(rep.weave[k], "the forest at its edge") != NULL;
        }
    }
    CHECK(cuts > 0, "angry houses cut into the forest");
}

static void test_cards(void) {
    game_new(&g, 9);
    explore_all();
    int you = g.player;
    Faction *me = player(&g);
    me->credits = 1000;
    g.event_count = 0;
    /* A toxic bloom beside your smelter. */
    int i = edge_plains();
    g.world.tiles[i].owner = (int8_t)you;
    g.world.tiles[i].building = B_SMELTER;
    PendingEvent *e = queue_event(&g, EV_TOXIC_BLOOM, i);
    CHECK(e && e->choice_count == 2, "a bloom");
    int forest = forest_count(&g);
    CHECK(resolve_event(&g, 0) == NULL && forest_count(&g) == forest - 1 && weave_regard(&g, you) == -WEAVE_BURN_HARM, "burned back");
    queue_event(&g, EV_CREATURES, i);
    CHECK(resolve_event(&g, 2) == NULL && !g.world.tiles[i].building, "let it fall");
    /* A spore storm ridden out. */
    queue_event(&g, EV_SPORE_STORM, -1);
    CHECK(resolve_event(&g, 1) == NULL && g.weave.exposure == SPORES_STORM_EXPOSURE, "breathed: %.1f", g.weave.exposure);
    /* Gifts left lying. */
    queue_event(&g, EV_WEAVE_GIFT, -1);
    double r = weave_regard(&g, you);
    CHECK(resolve_event(&g, 1) == NULL && weave_regard(&g, you) == r + 4, "left lying");
    /* The cards come up on their own. */
    int seen[EV_COUNT] = {0};
    for (unsigned seed = 1; seed <= 8; seed++) {
        game_new(&g, seed);
        int j = edge_plains();
        g.world.tiles[j].owner = (int8_t)g.player;
        g.world.tiles[j].building = B_HYDROPONICS;
        g.world.tiles[j].stock[RES_FOOD] = 50;
        g.people[player(&g)->head].traits |= 1u << TR_TOUCHED;
        for (int t = 0; t < 120 * 91; t++) {
            g.weave.regard[g.player] = t % 2 ? 60 : -60;
            g.event_count = 0;
            roll_random_event(&g);
            if (g.event_count) seen[g.events[0].def]++;
        }
    }
    CHECK(seen[EV_SPORE_STORM] && seen[EV_TOXIC_BLOOM] && seen[EV_CREATURES] && seen[EV_BLIGHT] && seen[EV_WEAVE_GIFT] && seen[EV_FOREST_RECEDES] &&
              seen[EV_TOUCHED_VISION],
          "Weave cards: storm %d, bloom %d, beasts %d, blight %d, gift %d, healing %d, recedes %d, vision %d", seen[EV_SPORE_STORM], seen[EV_TOXIC_BLOOM],
          seen[EV_CREATURES], seen[EV_BLIGHT], seen[EV_WEAVE_GIFT], seen[EV_HEALING_SPORES], seen[EV_FOREST_RECEDES], seen[EV_TOUCHED_VISION]);
}

/* Whole games with the computer playing every house: the Weave lives through them. */
static void test_years(void) {
    int organs_most = 0, overgrown = 0, pacts = 0, touched = 0;
    double coldest = 100, warmest = -100, health = 100, exposure = 0;
    for (unsigned seed = 1; seed <= 6; seed++) {
        game_new(&g, seed);
        player(&g)->ai = true;
        for (int t = 0; t < 4 * 25 && !g.over; t++) {
            end_turn(&g);
            g.event_count = 0;
            int n = organs(&g, B_NONE, NULL);
            if (n > organs_most) organs_most = n;
            for (int f = 0; f < g.faction_count; f++) pacts += f != g.player && weave_pact(&g, f);
            for (int k = 0; k < g.chronicle_count; k++) {
                const ChronicleEntry *c = chronicle_at(&g, k);
                if (c->day == g.day && strstr(c->text, "The Weave overgrew")) overgrown++;
            }
        }
        for (int f = 0; f < g.faction_count; f++) {
            if (g.factions[f].gone) continue;
            double r = weave_regard(&g, f);
            CHECK(r >= -100 && r <= 100, "regard in range");
            if (r < coldest) coldest = r;
            if (r > warmest) warmest = r;
        }
        if (weave_health(&g) < health) health = weave_health(&g);
        if (g.weave.exposure > exposure) exposure = g.weave.exposure;
        touched += g.weave.touched_colonists;
        /* Dens grow for overgrowth whatever the cap. */
        CHECK(organs(&g, B_SPORE_TOWER, NULL) + organs(&g, B_DIGESTER, NULL) <= organ_cap(&g), "organs within the cap");
    }
    printf("  the Weave over 6 maps x 25 years: regard %.0f to %.0f; least forest %.0f%%; most organs %d; %d overgrown; pact seasons %d; most exposure %.0f; Touched "
           "colonists %d\n",
           coldest, warmest, health, organs_most, overgrown, pacts, exposure, touched);
}

void test_weave(void) {
    test_start();
    test_harm();
    test_clearing();
    test_harvest();
    test_spores();
    test_communion();
    test_year();
    test_house_cuts();
    test_cards();
    test_years();
}
