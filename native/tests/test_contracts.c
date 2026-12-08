/* Contracts: offers from the other houses, deliveries through your depots,
 * shortfalls, completion and walking away. */
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

static Game g, twin;

/* A depot beside your seat, so goods can move. */
static void give_depot(void) {
    int cap = player(&g)->capital, nb[6], n = hex_neighbors(cap, g.world.width, g.world.height, nb);
    for (int k = 0; k < n; k++) {
        Tile *t = &g.world.tiles[nb[k]];
        int tt = t->terrain;
        if (t->owner != g.player || t->building || !(tt == TERRAIN_PLAINS || tt == TERRAIN_HIGHLANDS || tt == TERRAIN_DUST || tt == TERRAIN_TUNDRA)) continue;
        t->building = B_DEPOT;
        return;
    }
}

static int rival(void) {
    for (int f = 0; f < g.faction_count; f++)
        if (f != g.player && g.factions[f].used && !g.factions[f].gone) return f;
    return -1;
}

/* A held contract, falling due every QUARTER_CYCLE days. It is taken on the first of April,
 * so that its first full cycle ends on the last day of that 91-day quarter. */
static void add_contract(int house, bool supply, int res, int amount, int price, int left) {
    if (g.day < quarter_day(1)) g.day = quarter_day(++g.turn);
    g.contracts[g.contract_count++] = (Contract){.since = g.day - 1, .id = (int16_t)g.next_contract_id++, .house = (int8_t)house, .supply = supply, .res = (int8_t)res, .amount = (int16_t)amount, .price = (int16_t)price, .seasons = (int16_t)left, .left = (int16_t)left};
}

/* Whether a shift in opinion is the one expected; the season's fading can take a point off it. */
static bool about(int shift, int expected) { return expected >= 0 ? shift <= expected && shift >= expected - 1 : shift >= expected && shift <= expected + 1; }

/* What a house thinks of you after a season with the contract, against the same season without it. */
static int opinion_shift(int house) {
    twin = g;
    twin.contract_count = 0;
    end_turn(&g);
    end_turn(&twin);
    return g.opinion[house][g.player] - twin.opinion[house][twin.player];
}

static void test_offers(void) {
    int seen = 0, supply = 0;
    for (unsigned seed = 1; seed <= 6; seed++) {
        game_new(&g, seed);
        for (int t = 0; t < 40; t++) {
            int before = g.offer_count;
            end_turn(&g);
            g.event_count = 0;
            CHECK(g.offer_count <= CONTRACT_OFFERS, "seed %u: %d offers open", seed, g.offer_count);
            if (g.day < CONTRACT_FIRST_DAY) CHECK(g.offer_count == 0, "seed %u: an offer on day %d", seed, g.day);
            if (g.offer_count <= before) continue;
            const Contract *o = &g.offers[g.offer_count - 1];
            seen++;
            supply += o->supply;
            CHECK(o->house != g.player && g.factions[o->house].used, "seed %u: offer from house %d", seed, o->house);
            CHECK(o->amount >= 1 && o->amount <= 12 && o->price >= 1, "seed %u: %d at %d", seed, o->amount, o->price);
            CHECK(o->seasons == 8 || o->seasons == 12 || o->seasons == 20, "seed %u: %d seasons", seed, o->seasons);
            CHECK(o->expires > g.day && o->expires <= g.day + CONTRACT_OFFER_DAYS, "seed %u: expires %d on day %d", seed, o->expires, g.day);
            CHECK(g.report.new_offers >= g.offer_count - before, "seed %u: report counts %d new offers", seed, g.report.new_offers);
        }
        /* Offers lapse unanswered. */
        for (int k = 0; k < g.offer_count; k++) CHECK(g.offers[k].expires > g.day, "seed %u: a lapsed offer still open", seed);
    }
    CHECK(seen >= 20, "%d offers in 240 seasons", seen);
    CHECK(supply * 2 > seen, "%d of %d offers to supply", supply, seen);

    /* Accept and decline. */
    game_new(&g, 2);
    while (g.offer_count < 2 && g.turn < 60) {
        end_turn(&g);
        g.event_count = 0;
    }
    CHECK(g.offer_count == 2, "two offers by turn %d", g.turn);
    int a = g.offers[0].id, b = g.offers[1].id;
    Contract first = g.offers[0];
    CHECK(!accept_offer(&g, a), "accepting");
    CHECK(g.contract_count == 1 && g.contracts[0].id == a && g.contracts[0].amount == first.amount, "the contract is held");
    CHECK(accept_offer(&g, a) != NULL, "an offer is accepted once");
    CHECK(!decline_offer(&g, b) && g.offer_count == 0, "declining");
}

static void test_deliveries(void) {
    game_new(&g, 4);
    g.event_count = 0;
    give_depot();
    int house = rival(), cap = player(&g)->capital;
    g.world.tiles[cap].stock[RES_ORE] = 30;
    add_contract(house, true, RES_ORE, 5, 20, 8);
    int credits = player(&g)->credits;
    int shift = opinion_shift(house);
    const ContractLine *l = last_delivery(&g, g.contracts[0].id);
    CHECK(l && l->moved == 5 && l->credits == 100 && !l->penalty && !l->completed, "supplied %d for %d", l ? l->moved : -1, l ? l->credits : -1);
    CHECK(g.contracts[0].left == 7, "%d seasons left", g.contracts[0].left);
    CHECK(about(shift, CONTRACT_OPINION_KEPT) && shift >= 0, "kept: opinion %+d", shift);
    CHECK(player(&g)->credits - twin.factions[g.player].credits == 100, "paid %d more than without", player(&g)->credits - twin.factions[g.player].credits);
    (void)credits;

    /* Short: nothing to send. */
    game_new(&g, 4);
    g.event_count = 0;
    give_depot();
    add_contract(house, true, RES_PARTS, 2, 50, 8);
    shift = opinion_shift(house);
    l = last_delivery(&g, g.contracts[0].id);
    CHECK(l && l->moved == 0 && l->penalty == 50, "short: moved %d, penalty %d", l ? l->moved : -1, l ? l->penalty : -1);
    CHECK(about(shift, CONTRACT_OPINION_SHORT), "short: opinion %+d", shift);

    /* A purchase arrives on its day, and is paid for. */
    game_new(&g, 4);
    g.event_count = 0;
    give_depot();
    add_contract(house, false, RES_FOOD, 6, 10, 1);
    Forecast fc;
    static Game scratch;
    forecast(&g, &fc, &scratch);
    CHECK(fabs(fc.bought[RES_FOOD].amount + 6) < 1e-6 && fabs(fc.bought[RES_FOOD].credits + 60) < 1e-6, "forecast buys %f for %f", fc.bought[RES_FOOD].amount, fc.bought[RES_FOOD].credits);
    shift = opinion_shift(house);
    l = &g.report.contracts[0];
    CHECK(g.report.contract_count == 1 && l->moved == 6 && l->credits == -60, "bought %d for %d", l->moved, l->credits);
    /* Its last season: kept and completed, then gone. */
    CHECK(l->completed && g.contract_count == 0, "completed, %d held", g.contract_count);
    CHECK(about(shift, CONTRACT_OPINION_KEPT + CONTRACT_OPINION_COMPLETED), "completed: opinion %+d", shift);
    end_turn(&g);
    CHECK(g.report.contract_count == 0, "no deliveries after the end");
}

static void test_cancel(void) {
    game_new(&g, 5);
    g.event_count = 0;
    int house = rival();
    add_contract(house, true, RES_ALLOY, 4, 25, 12);
    int id = g.contracts[0].id;
    CHECK(cancel_fee(&g.contracts[0]) == 4 * 25 * CONTRACT_CANCEL_SEASONS, "fee %d", cancel_fee(&g.contracts[0]));
    player(&g)->credits = 10;
    CHECK(can_cancel_contract(&g, id) != NULL, "cancelling needs the fee");
    player(&g)->credits = 1000;
    int before = g.opinion[house][g.player];
    CHECK(!cancel_contract(&g, id), "cancelling");
    CHECK(player(&g)->credits == 800 && g.contract_count == 0, "%d credits, %d held", player(&g)->credits, g.contract_count);
    CHECK(g.opinion[house][g.player] == imax(-100, before + CONTRACT_OPINION_CANCELLED), "opinion %d -> %d", before, g.opinion[house][g.player]);

    /* A house that is gone takes its contracts and offers with it. */
    add_contract(house, true, RES_ALLOY, 4, 25, 12);
    g.offers[g.offer_count++] = (Contract){.id = 99, .house = (int8_t)house, .supply = true, .res = RES_ORE, .amount = 5, .price = 10, .seasons = 8, .left = 8, .expires = g.day + CONTRACT_OFFER_DAYS};
    g.factions[house].gone = true;
    refresh_offers(&g);
    for (int k = 0; k < g.offer_count; k++) CHECK(g.offers[k].house != house, "an offer from a house that is gone");
    CHECK(g.contract_count == 0, "%d contracts with a house that is gone", g.contract_count);
}

void test_contracts(void) {
    test_offers();
    test_deliveries();
    test_cancel();
}
