/* The Vael: villages, families, what the clans think and do, and what you can do with them. */
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "unit_fixtures.h"
#include "config.h"
#include "game.h"
#include "hex.h"

static Game g;

/* A seed whose map has at least `n` clans. */
static void with_clans(unsigned seed, int n) {
    for (;; seed++) {
        game_new(&g, seed);
        if (g.clan_count >= n) return;
    }
}

static void test_villages(void) {
    int maps_with = 0;
    for (unsigned seed = 1; seed <= 12; seed++) {
        game_new(&g, seed);
        CHECK(g.clan_count <= CLAN_MAX, "at most %d clans", CLAN_MAX);
        maps_with += g.clan_count >= CLAN_COUNT_MIN;
        for (int c = 0; c < g.clan_count; c++) {
            const Clan *k = &g.clans[c];
            const Tile *t = &g.world.tiles[k->village];
            CHECK(t->terrain == TERRAIN_FOREST && t->owner == NO_OWNER && !t->building, "a village deep in the forest");
            for (int f = 0; f < g.faction_count; f++)
                CHECK(hex_distance_i(k->village, g.factions[f].capital, g.world.width) >= CLAN_CLEAR_OF_SEATS, "away from the seats");
            for (int o = 0; o < c; o++) CHECK(hex_distance_i(k->village, g.clans[o].village, g.world.width) >= CLAN_APART, "apart");
            CHECK(k->people >= CLAN_PEOPLE_MIN && k->people <= CLAN_PEOPLE_MAX, "people");
            const Person *h = &g.people[k->head];
            CHECK(alive(h) && clan_of(h) == c && h->household == CLAN_HOUSE(c), "a leader of the clan");
            CHECK(has_trait(h, TR_TOUCHED) && h->belief >= 0 && h->belief < WAY_COUNT, "Touched, with a way");
            CHECK(h->spouse >= 0 && clan_of(&g.people[h->spouse]) == c, "and a partner");
            CHECK(clan_at(&g, k->village) == c && village_block(&g, k->village) != NULL, "nothing may go on a village");
            CHECK(strcmp(k->name, g.clans[(c + 1) % g.clan_count].name) != 0 || g.clan_count == 1, "names differ");
        }
    }
    CHECK(maps_with >= 10, "most maps have clans: %d of 12", maps_with);
}

static void test_dealings(void) {
    with_clans(5, 2);
    int c = 0, you = g.player;
    Faction *me = player(&g);
    me->credits = 1000;
    /* Gifts: once a season. */
    CHECK(do_clan_gift(&g, c) == NULL && clan_opinion(&g, c, you) == CLAN_GIFT_OPINION && me->credits == 1000 - CLAN_GIFT_COST, "a gift");
    CHECK(can_clan_gift(&g, c) != NULL, "one a season");
    /* Trade: biomass and medicine each season, paid for. */
    CHECK(do_clan_trade(&g, c, true) == NULL, "trade");
    g.clans[c].opinion[you] = -5;
    CHECK(can_clan_trade(&g, c) != NULL, "only with friends");
    g.clans[c].opinion[you] = 10;
    /* Hiring: friends only, a share of the village. */
    CHECK(can_hire(&g, c, 1) != NULL, "not friends enough to work for you");
    g.clans[c].opinion[you] = 40;
    int most = max_hire(&g, c);
    CHECK(can_hire(&g, c, most + 1) != NULL && do_hire(&g, c, most) == NULL && hired_workers(&g) == most, "hired %d", most);
    Production p;
    produce(&g, you, &p, 1.0);
    CHECK(p.workers == p.colonist_workers + most, "they work: %d of %d", p.workers, p.colonist_workers);
    int stock[RES_COUNT];
    total_stock(&g, you, stock);
    int biomass = stock[RES_BIOMASS], credits = me->credits, cost = clan_trade_cost(&g);
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    clan_season(&g, &rep);
    total_stock(&g, you, stock);
    CHECK(stock[RES_BIOMASS] == biomass + CLAN_TRADE_BIOMASS, "biomass arrives");
    CHECK(me->credits == credits - cost - most * CLAN_WAGE, "trade and wages paid: %d -> %d", credits, me->credits);
    /* Unhappy, they walk back to the forest. */
    g.clans[c].opinion[you] = -20;
    clan_season(&g, &rep);
    CHECK(hired_workers(&g) == 0 && !g.clans[c].trade, "they left, and stopped trading");

    /* An alliance needs a Touched voice and close friends. */
    g.clans[c].opinion[you] = 60;
    CHECK(can_ally(&g, c) != NULL && strstr(can_ally(&g, c), "Touched"), "no voice");
    g.people[me->head].traits |= 1u << TR_TOUCHED;
    double before = field_strength(&g, you);
    CHECK(do_ally(&g, c) == NULL && g.clans[c].allied, "allies");
    CHECK(field_strength(&g, you) > before, "they fight beside you");
    g.clans[c].opinion[you] = CLAN_ALLY_KEEP - 5;
    clan_season(&g, &rep);
    CHECK(!g.clans[c].allied, "an alliance needs friendship to hold");
}

static void test_protection_and_displacement(void) {
    with_clans(9, 2);
    int c = 0, you = g.player, v = g.clans[c].village;
    int around[6], n = hex_neighbors(v, g.world.width, g.world.height, around);
    /* Stewards like it, the land-hungry don't. */
    CHECK(do_protect(&g, c, true) == NULL && g.clans[c].guarded && clan_opinion(&g, c, you) == CLAN_PROTECT_OPINION, "protected");
    CHECK(village_block(&g, around[0]) != NULL && can_claim(&g, around[0], you) != NULL, "its land is kept clear");
    CHECK(can_displace(&g, c) != NULL, "lift protection first");
    CHECK(do_protect(&g, c, false) == NULL && village_block(&g, around[0]) == NULL, "lifted");
    /* Buildings next to it rule protection out. */
    g.world.tiles[around[0]].building = B_HARVESTER;
    CHECK(can_protect(&g, c) != NULL, "too late to protect");
    g.world.tiles[around[0]].building = B_NONE;
    (void)n;

    /* Driving them out takes troops; the others never forget. */
    set_units(&g, you, -1, 1);
    CHECK(can_displace(&g, c) != NULL, "too few troops");
    set_units(&g, you, -1, 0);
    for (int k = 0; k < 40; k++) spawn_unit(&g, you, UNIT_TROOP, v);
    CHECK(can_displace(&g, c) == NULL, "soldiers around the village");
    int stock[RES_COUNT];
    total_stock(&g, you, stock);
    int medicine = stock[RES_MEDICINE];
    double other = clan_opinion(&g, 1, you);
    CHECK(do_displace(&g, c) == NULL, "driven out");
    CHECK(!clan_alive(&g, c) && g.world.tiles[v].terrain == TERRAIN_PLAINS && clan_at(&g, v) < 0, "the village is gone");
    CHECK(clan_opinion(&g, 1, you) == other - CLAN_DISPLACE_OTHERS, "the other clans turn on you");
    total_stock(&g, you, stock);
    CHECK(stock[RES_MEDICINE] == medicine + CLAN_LOOT_MEDICINE, "loot");
}

/* A building of `f` with food in store, within reach of village c. */
static int stores_near(int c, int f) {
    for (int i = 0; i < world_size(&g.world); i++) {
        Tile *t = &g.world.tiles[i];
        int d = hex_distance_i(i, g.clans[c].village, g.world.width);
        if (d < 3 || d > CLAN_RAID_REACH || t->owner != NO_OWNER || t->building || t->terrain == TERRAIN_FOREST) continue;
        t->owner = (int8_t)f;
        t->building = B_HYDROPONICS;
        t->stock[RES_FOOD] = 100;
        return i;
    }
    return -1;
}

static void test_raids(void) {
    with_clans(3, 1);
    int c = 0, you = g.player;
    g.people[g.clans[c].head].belief = WAY_RAIDERS;
    g.clans[c].opinion[you] = -100;
    for (int f = 0; f < g.faction_count; f++) g.clans[c].opinion[f] = f == you ? -100 : 80;
    int at = stores_near(c, you);
    CHECK(at >= 0, "stores in reach");
    set_units(&g, you, -1, 0);
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    for (int k = 0; k < 20 && g.world.tiles[at].stock[RES_FOOD] == 100; k++) {
        g.day = quarter_day(++g.turn);
        clan_season(&g, &rep);
        g.clans[c].opinion[you] = -100;
    }
    CHECK(g.world.tiles[at].stock[RES_FOOD] < 100 && rep.clans_count == 0 + rep.clans_count, "raided: %f food left", g.world.tiles[at].stock[RES_FOOD]);
    CHECK(g.clans[c].regard[you] < 0, "you think less of them");

    /* A computer house raided into hatred, warlike and strong, drives them out. */
    with_clans(3, 1);
    int f = 1;
    g.clans[c].regard[f] = -100;
    set_units(&g, f, -1, 60);
    g.factions[f].army.target = -1;
    Person *head = &g.people[g.factions[f].head];
    head->skills[SK_WAR] = 20;
    head->traits |= 1u << TR_RUTHLESS | 1u << TR_AMBITIOUS;
    if (temper_aggression(head) >= CLAN_RETALIATE_AGGRESSION) {
        clan_season(&g, &rep);
        CHECK(!clan_alive(&g, c), "driven out by %s", g.factions[f].name);
    }
}

static void test_opinion_drift(void) {
    with_clans(7, 1);
    int c = 0, you = g.player;
    /* Your buildings near the village trouble them. */
    int around[6], n = hex_neighbors(g.clans[c].village, g.world.width, g.world.height, around);
    for (int k = 0; k < n && k < 2; k++) {
        g.world.tiles[around[k]].owner = (int8_t)you;
        g.world.tiles[around[k]].building = B_HARVESTER;
    }
    CHECK(clan_near_buildings(&g, c, you) == 2, "two buildings near");
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    clan_season(&g, &rep);
    CHECK(clan_opinion(&g, c, you) <= -2 + 0.01, "they cool: %.1f", clan_opinion(&g, c, you));
}

static void test_generations(void) {
    for (unsigned seed = 1; seed <= 4; seed++) {
        game_new(&g, seed);
        SeasonReport rep;
        memset(&rep, 0, sizeof rep);
        for (int day = 1; day <= 200 * 91; day++) {
            g.day = day;
            clan_families_day(&g, &rep);
            if (day % 91) continue;
            memset(&rep, 0, sizeof rep);
            g.day = quarter_day(++g.turn);
            clan_season(&g, &rep);
        }
        for (int c = 0; c < g.clan_count; c++) {
            if (!clan_alive(&g, c)) continue;
            const Person *h = &g.people[g.clans[c].head];
            CHECK(alive(h) && clan_of(h) == c, "fifty years on, %s has a living leader", g.clans[c].name);
        }
        int born = 0;
        for (int k = 0; k < g.people_count; k++) {
            const Person *x = &g.people[k];
            if (clan_of(x) < 0 || x->born <= 0) continue;
            born++;
            CHECK(has_trait(x, TR_TOUCHED) && x->belief >= 0 && x->belief < WAY_COUNT, "born Vael");
        }
        CHECK(born > 0 || g.clan_count == 0, "children were born in the villages");
        CHECK(g.people_count < PEOPLE_MAX - 50, "the book has room: %d", g.people_count);
    }
}

static void test_cards(void) {
    with_clans(11, 1);
    int c = 0, you = g.player;
    set_units(&g, you, -1, 5);
    g.event_count = 0;
    PendingEvent *e = queue_event(&g, EV_CLAN_BEASTS, c);
    CHECK(e && e->choice_count == 3, "beasts");
    CHECK(resolve_event(&g, 0) == NULL && clan_opinion(&g, c, you) == 20 && units_of(&g, you, UNIT_TROOP) == 3, "troops sent");
    set_units(&g, you, -1, 1);
    queue_event(&g, EV_CLAN_BEASTS, c);
    CHECK(choice_blocked(&g, 0) != NULL, "too few troops");
    g.event_count = 0;

    /* The elder's pupil comes back Touched: a voice for an alliance. */
    e = queue_event(&g, EV_CLAN_TEACHER, c);
    int pupil = e->heir;
    CHECK(pupil >= 0 && !has_trait(&g.people[pupil], TR_TOUCHED), "a pupil");
    CHECK(resolve_event(&g, 0) == NULL && has_trait(&g.people[pupil], TR_TOUCHED) && voices(&g) >= 1, "Touched");

    /* A raid card from a clan you never met shows you their village. */
    g.world.tiles[g.clans[c].village].explored = 0;
    CHECK(!clan_known(&g, c), "unknown");
    queue_event(&g, EV_CLAN_RAID, c);
    CHECK(clan_known(&g, c), "now you know where they live");
    g.event_count = 0;

    /* The cards come up on their own. */
    int seen[EV_COUNT] = {0};
    for (unsigned seed = 1; seed <= 8; seed++) {
        game_new(&g, seed);
        for (int k = 0; k < g.clan_count; k++) g.clans[k].opinion[g.player] = k % 2 ? 50 : -60;
        player(&g)->mood = 50;
        for (int t = 0; t < 120; t++) {
            g.event_count = 0;
            roll_random_event(&g);
            if (g.event_count) seen[g.events[0].def]++;
        }
    }
    CHECK(seen[EV_CLAN_RAID] && seen[EV_CLAN_HEALERS], "clan cards: raid %d, beasts %d, teacher %d, healers %d", seen[EV_CLAN_RAID], seen[EV_CLAN_BEASTS],
          seen[EV_CLAN_TEACHER], seen[EV_CLAN_HEALERS]);
}

/* Whole games with the computer playing you: the clans live, trade, raid and are sometimes driven out. */
static void test_years(void) {
    int clans = 0, left = 0, gone = 0, raided = 0, most_people = 0, leaders = 0;
    double friendliest = -100, coldest = 100;
    for (unsigned seed = 1; seed <= 6; seed++) {
        game_new(&g, seed);
        player(&g)->ai = true;
        int16_t heads[CLAN_MAX];
        for (int c = 0; c < g.clan_count; c++) heads[c] = g.clans[c].head;
        for (int t = 0; t < 4 * 25 && !g.over; t++) {
            end_turn(&g);
            g.event_count = 0;
            for (int c = 0; c < g.clan_count; c++) {
                if (clan_alive(&g, c) && g.clans[c].head != heads[c]) leaders++, heads[c] = g.clans[c].head;
                if (within(&g, g.clans[c].raid_day, 1)) raided++;
            }
            if (g.people_count > most_people) most_people = g.people_count;
        }
        clans += g.clan_count;
        for (int c = 0; c < g.clan_count; c++) {
            if (!clan_alive(&g, c)) {
                gone++;
                continue;
            }
            left++;
            CHECK(alive(&g.people[g.clans[c].head]), "a living leader");
            for (int f = 0; f < g.faction_count; f++) {
                if (f == g.player) continue;
                double o = clan_opinion(&g, c, f);
                if (o > friendliest) friendliest = o;
                if (o < coldest) coldest = o;
            }
        }
    }
    CHECK(most_people < PEOPLE_MAX - 50, "the book has room: %d", most_people);
    printf("  clans over 6 maps x 25 years: %d villages, %d left, %d driven out; %d raids, %d new leaders; opinion of houses %.0f to %.0f; most people %d\n", clans,
           left, gone, raided, leaders, coldest, friendliest, most_people);
}

void test_clans(void) {
    test_villages();
    test_dealings();
    test_protection_and_displacement();
    test_raids();
    test_opinion_drift();
    test_generations();
    test_cards();
    test_years();
}
