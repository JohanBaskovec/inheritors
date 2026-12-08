/* Tests for the colony economy: land, recipes, networks, production, the
 * market and the season. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../src/core/game.h"
#include "../src/core/hex.h"
#include "../src/core/util.h"
#include "check.h"
#include "deposit_fixtures.h"

static Game g, copy;
static Forecast fc;

/* A test colony: open, normal plains all around the landing, all of it the
 * player's, with the landed generator and no stores but food. */
static int flat(uint32_t seed) {
    game_new(&g, seed);
    g.factions[0].head = NOBODY; /* the bare rules, without the head's skills */
    World *w = &g.world;
    int L = w->landing;
    for (int i = 0; i < world_size(w); i++) {
        if (hex_distance_i(i, L, w->width) > 5) continue;
        Tile *t = &w->tiles[i];
        t->terrain = TERRAIN_PLAINS;
        t->rich = RICH_NORMAL;
        t->rare = RARE_NONE;
        t->owner = 0;
        t->surveyed |= 1;
    }
    return L;
}

/* Days of work pass, with nothing else. */
static void work_days(int n) {
    for (int k = 0; k < n; k++) work_day(&g);
}

static void put_building(int index, int building, int terrain) {
    Tile *t = &g.world.tiles[index];
    t->terrain = (uint8_t)terrain;
    t->building = (uint8_t)building;
    t->owner = 0;
}

static void test_new_game(void) {
    for (uint32_t seed = 1; seed <= 10; seed++) {
        game_new(&g, seed);
        g.factions[0].head = NOBODY; /* the bare rules, without the head's skills */
        const World *w = &g.world;
        int L = w->landing;
        CHECK(w->tiles[L].building == B_GENERATOR && w->tiles[L].owner == 0, "seed %u: the landed generator", seed);
        CHECK(w->tiles[L].stock[RES_FOOD] == HOUSE_START_FOOD, "seed %u: food", seed);
        CHECK(player(&g)->credits == HOUSE_START_CREDITS && player(&g)->population == HOUSE_START_POPULATION, "seed %u: start", seed);
        int rares[RARE_COUNT] = {0};
        for (int i = 0; i < world_size(w); i++) {
            const Tile *t = &w->tiles[i];
            int d = hex_distance_i(i, L, w->width);
            if (d <= LAND_START_RADIUS) {
                CHECK((t->owner == 0) == (t->terrain != TERRAIN_FOREST), "seed %u: start land at %d", seed, i);
                CHECK(t->rich != RICH_POOR, "seed %u: no poor ground at home (%d)", seed, i);
                CHECK(knows(&g, i, 0), "seed %u: surveyed at home", seed);
            } else {
                CHECK(t->owner != 0, "seed %u: the house holds nothing beyond its landing (%d)", seed, i);
            }
            if (t->rare) {
                rares[t->rare]++;
                CHECK(d > 2, "seed %u: rare find %d too near the landing", seed, i);
                CHECK(RARES[t->rare].terrain & TBIT(t->terrain), "seed %u: rare find on its ground", seed);
            }
            if (t->terrain == TERRAIN_FOREST) CHECK(t->rich == RICH_NORMAL, "forest has no richness");
        }
        for (int k = RARE_CRYSTAL; k < RARE_COUNT; k++) CHECK(rares[k] == RARES[k].count, "seed %u: %d of rare %d", seed, rares[k], k);
        CHECK(w->tiles[L].explored & 1, "the landing is explored");
    }
}

static void test_recipes(void) {
    int L = flat(5);
    Recipe r;
    recipe_for(&g, L, B_MINE, TIER_MANUAL, 0, &r);
    CHECK(r.outputs[RES_ORE] == 4 && r.inputs[RES_POWER] == 2 && r.crew == 2, "a plain mine");
    g.world.tiles[L + 1].rich = RICH_RICH;
    recipe_for(&g, L + 1, B_MINE, TIER_MANUAL, 0, &r);
    CHECK(r.outputs[RES_ORE] == 6, "rich ground: %d", r.outputs[RES_ORE]);
    g.world.tiles[L + 1].rich = RICH_POOR;
    recipe_for(&g, L + 1, B_MINE, TIER_MANUAL, 0, &r);
    CHECK(r.outputs[RES_ORE] == 3, "poor ground: %d", r.outputs[RES_ORE]);
    g.world.tiles[L + 1].rich = RICH_NORMAL;
    g.world.tiles[L + 1].terrain = TERRAIN_VOLCANIC;
    recipe_for(&g, L + 1, B_GENERATOR, TIER_MANUAL, 0, &r);
    CHECK(r.outputs[RES_POWER] == 10, "volcanic generator: %d", r.outputs[RES_POWER]);
    recipe_for(&g, L + 1, B_MINE, TIER_MANUAL, 0, &r);
    CHECK(r.outputs[RES_ORE] == 3, "volcanic mine: %d", r.outputs[RES_ORE]);
    /* Tiers: mechanized halves the crew (rounded up), 1.5x power and output. */
    recipe_for(&g, L, B_SMELTER, TIER_MECHANIZED, 0, &r);
    CHECK(r.crew == 1 && r.inputs[RES_POWER] == 5 && r.inputs[RES_ORE] == 6 && r.outputs[RES_ALLOY] == 3 && r.pollution == 1,
          "mechanized smelter crew %d power %d ore %d alloy %d", r.crew, r.inputs[RES_POWER], r.inputs[RES_ORE], r.outputs[RES_ALLOY]);
    recipe_for(&g, L, B_SMELTER, TIER_AUTOMATED, 0, &r);
    CHECK(r.crew == 0 && r.inputs[RES_PARTS] == 1 && r.outputs[RES_ALLOY] == 4 && r.pollution == 3, "automated smelter");
    /* Neighbour bonus: +1 food next to a purifier, but only one counts. */
    put_building(L + 1, B_PURIFIER, TERRAIN_TUNDRA);
    put_building(L - 1, B_PURIFIER, TERRAIN_TUNDRA);
    int nb[6], m = hex_neighbors(L + 1, g.world.width, g.world.height, nb), hydro = -1;
    for (int k = 0; k < m; k++) {
        if (nb[k] != L && !g.world.tiles[nb[k]].building) hydro = nb[k];
    }
    recipe_for(&g, hydro, B_HYDROPONICS, TIER_MANUAL, 0, &r);
    CHECK(r.outputs[RES_FOOD] == 5 && r.bonus[RES_FOOD] == 1, "hydroponics by a purifier: %d", r.outputs[RES_FOOD]);
    CHECK(BUILDINGS[B_DEPOT].trade_capacity == 10, "depot capacity");
    recipe_for(&g, L, B_DEPOT, TIER_MECHANIZED, 0, &r);
    CHECK(r.trade_capacity == 15, "mechanized depot trades 15");
}

/* A generator, a mine and a smelter touching: one site. */
static void test_chain(void) {
    int L = flat(6);
    put_building(L + 1, B_MINE, TERRAIN_ROCK);
    put_building(L + 2, B_SMELTER, TERRAIN_PLAINS);
    produce(&g, 0, &fc.p, 1.0);
    CHECK(fc.p.net_count == 1 && fc.p.site_count == 1, "one network, one site: %d %d", fc.p.net_count, fc.p.site_count);
    CHECK(fc.p.state[L] == ST_RUNNING && fc.p.state[L + 1] == ST_RUNNING && fc.p.state[L + 2] == ST_RUNNING, "all run");
    CHECK(fc.p.produced[RES_ORE] == 4 && fc.p.consumed[RES_ORE] == 4 && fc.p.produced[RES_ALLOY] == 2, "ore into alloy");
    CHECK(fc.p.produced[RES_POWER] == 6 && fc.p.consumed[RES_POWER] == 5 && net_total(&fc.p, 0, RES_POWER) == 1, "power");
    CHECK(fc.p.employed == 5 && fc.p.workers == 8, "crews %d of %d", fc.p.employed, fc.p.workers);
    CHECK(fc.p.food_needed == 4 && fc.p.food_eaten == 4, "colonists eat");
    /* Too few hands: the smelter stops and takes nothing. */
    player(&g)->population = 3;
    produce(&g, 0, &fc.p, 1.0);
    CHECK(fc.p.state[L + 2] == ST_STOPPED && fc.p.stop_count == 1, "smelter stopped");
    CHECK(strcmp(fc.p.stops[0].reason, "needs 2 crew, 0 free") == 0, "reason: %s", fc.p.stops[0].reason);
    CHECK(fc.p.produced[RES_ALLOY] == 0 && net_total(&fc.p, 0, RES_ORE) == 4, "ore left over");
    /* Pausing the mine frees its crew for the smelter, which then lacks ore. */
    player(&g)->population = 8;
    CHECK(do_set_paused(&g, L + 1, true, 0) == NULL, "pause");
    produce(&g, 0, &fc.p, 1.0);
    CHECK(fc.p.state[L + 1] == ST_PAUSED, "paused");
    CHECK(fc.p.state[L + 2] == ST_STOPPED && strcmp(fc.p.stops[0].reason, "needs 4 ore, has 0") == 0, "no ore: %s", fc.p.stops[0].reason);
    CHECK(can_pause(&g, L - 1, 0) != NULL, "nothing to pause on an empty hex");
    /* Not enough power. */
    do_set_paused(&g, L + 1, false, 0);
    do_set_paused(&g, L, true, 0);
    produce(&g, 0, &fc.p, 1.0);
    CHECK(fc.p.state[L + 1] == ST_STOPPED && strcmp(fc.p.stops[0].reason, "needs 2 power, has 0") == 0, "%s", fc.p.stops[0].reason);
}

/* Two sites joined by a road: power is shared, goods pay freight. */
static void test_roads(void) {
    int L = flat(7);
    g.world.tiles[L + 1].road = ROAD_ROAD;
    put_building(L + 2, B_MINE, TERRAIN_ROCK);
    put_building(L - 1, B_SMELTER, TERRAIN_PLAINS);
    produce(&g, 0, &fc.p, 1.0);
    CHECK(fc.p.net_count == 1 && fc.p.site_count == 2, "two sites: %d", fc.p.site_count);
    CHECK(fc.p.nets[0].capacity == 10 && fc.p.nets[0].roads == 1, "road capacity");
    CHECK(fc.p.state[L - 1] == ST_RUNNING && fc.p.nets[0].freight_used == 4, "ore by road: %f", fc.p.nets[0].freight_used);
    /* Without the road, the mine is cut off from power. */
    CHECK(do_demolish(&g, L + 1, 0) == NULL, "demolish road");
    produce(&g, 0, &fc.p, 1.0);
    CHECK(fc.p.net_count == 2 && fc.p.state[L + 2] == ST_STOPPED, "cut off");
    /* Rail carries more. */
    do_build_road(&g, L + 1, 0);
    work_days(ROADS[ROAD_ROAD].days);
    CHECK(do_upgrade_road(&g, L + 1, 0) == NULL && g.world.tiles[L + 1].road == ROAD_ROAD, "rail being laid");
    work_days(ROADS[ROAD_RAIL].days);
    CHECK(g.world.tiles[L + 1].road == ROAD_RAIL && !tile_job(&g.world.tiles[L + 1]), "rail");
    produce(&g, 0, &fc.p, 1.0);
    CHECK(fc.p.nets[0].capacity == 30, "rail capacity");
}

static void test_market(void) {
    game_new(&g, 8);
    g.factions[0].head = NOBODY; /* the bare rules, without the head's skills */
    Market m = g.market;
    CHECK(trade_price(&m, RES_ALLOY) == 40, "alloy at base");
    int sold, credits, after;
    preview_sale(&g, 0, RES_ALLOY, 10, 1, &sold, &credits, &after);
    CHECK(sold == 10 && after == 36, "selling 10 alloy takes about 10%% off: %d", after);
    CHECK(credits > 370 && credits < 400, "credits %d", credits);
    preview_sale(&g, 0, RES_ALLOY, 10, 39, &sold, &credits, &after);
    CHECK(sold == 4, "stops at the limit: %d", sold);
    CHECK(fabs(balance_price(RES_ORE, 10, 10) - 8) < 1e-9, "balance at base when made = used");
    CHECK(balance_price(RES_ORE, 0, 1000) == 8 * MARKET_CEILING, "ceiling");
    CHECK(balance_price(RES_ORE, 1000, 0) == 8 * MARKET_FLOOR, "floor");
    OrderSide s = default_side(&g.market, RES_FOOD, false), b = default_side(&g.market, RES_FOOD, true);
    CHECK(s.limit == 9 && b.limit == 15 && b.stock == 20, "default sides %d %d", s.limit, b.limit);
}

static void test_season(void) {
    int L = flat(9);
    put_building(L + 1, B_MINE, TERRAIN_ROCK);
    put_building(L + 2, B_SMELTER, TERRAIN_PLAINS);
    int nb[6], m = hex_neighbors(L, g.world.width, g.world.height, nb), depot = -1;
    for (int k = 0; k < m && depot < 0; k++) {
        if (!g.world.tiles[nb[k]].building) depot = nb[k];
    }
    put_building(depot, B_DEPOT, TERRAIN_PLAINS);
    int credits = player(&g)->credits;
    end_turn(&g);
    SeasonReport *rep = &g.report;
    CHECK(g.turn == 1 && g.has_report, "a season passed");
    /* The alloy is sold a little each day, as it is made. */
    CHECK(rep->produced[RES_ALLOY] == 2 && fabs(rep->sold[RES_ALLOY].amount - 2) < 1e-6, "alloy sold: %f", rep->sold[RES_ALLOY].amount);
    CHECK(fabs(player(&g)->credits + player(&g)->purse - credits - rep->sold[RES_ALLOY].credits) < 1e-6 && rep->sold[RES_ALLOY].credits >= 78, "paid %f",
          rep->sold[RES_ALLOY].credits);
    CHECK(rep->colonists.food_eaten == 4, "ate");
    int stock[RES_COUNT];
    total_stock(&g, 0, stock);
    CHECK(stock[RES_FOOD] == 26 && stock[RES_ALLOY] == 0, "food %d alloy %d", stock[RES_FOOD], stock[RES_ALLOY]);
    CHECK(g.market.history_len == 4, "a point of history a month: %d", g.market.history_len);
    CHECK(rep->colonists.mood == 63 || rep->colonists.mood == 62, "fed and working: mood %d", rep->colonists.mood);
    /* A buy order brings food in before anyone eats. */
    MarketOrder o = {0};
    o.buy = (OrderSide){true, 100, 5, 40};
    do_set_order(&g, RES_FOOD, o, 0);
    forecast(&g, &fc, &copy);
    CHECK(fabs(fc.bought[RES_FOOD].amount + 5) < 1e-6, "forecast buys 5 food a quarter: %f", fc.bought[RES_FOOD].amount);
    double fb = 0; for (int i = 0; i < world_size(&g.world); i++) if (g.world.tiles[i].owner == 0) fb += g.world.tiles[i].stock[RES_FOOD];
    end_turn(&g);
    double fa = 0; for (int i = 0; i < world_size(&g.world); i++) if (g.world.tiles[i].owner == 0) fa += g.world.tiles[i].stock[RES_FOOD];
    total_stock(&g, 0, stock);
    /* Food is eaten a little each day, so the quarter's count is rounded. */
    CHECK(fabs(g.report.bought[RES_FOOD].amount + 5) < 1e-6 && fabs(fa - fb - 5 + g.report.colonists.food_eaten) <= 0.5 + 1e-6, "bought %f food: %f (was %f, ate %d)",
          g.report.bought[RES_FOOD].amount, fa, fb, g.report.colonists.food_eaten);
    /* Selling must ask more than buying pays. */
    o.sell = (OrderSide){true, 10, 0, 0};
    do_set_order(&g, RES_FOOD, o, 0);
    CHECK(player(&g)->orders[RES_FOOD].sell.limit == 101, "sell above buy");
}

/* The forecast is today's rates: while nothing runs out and the colony stays the same size, the quarter goes as it says. */
static void test_forecast_matches(void) {
    int L = flat(10);
    put_building(L + 1, B_MINE, TERRAIN_ROCK);
    put_building(L + 2, B_SMELTER, TERRAIN_PLAINS);
    for (int season = 0; season < 12; season++) {
        g.world.tiles[L].stock[RES_FOOD] = 40;
        forecast(&g, &fc, &copy);
        int alloy = fc.made[RES_ALLOY], eaten = (int)js_round(fc.p.food_eaten / fc.p.scale);
        end_turn(&g);
        bool same = g.report.colonists.before == g.report.colonists.after;
        CHECK(g.report.produced[RES_ALLOY] == alloy && (!same || g.report.colonists.food_eaten == eaten), "season %d as forecast: alloy %d of %d, ate %d of %d (%f)", season, g.report.produced[RES_ALLOY], alloy, g.report.colonists.food_eaten, eaten, fc.p.food_eaten / fc.p.scale);
    }
}

/* Buying and selling at once, through the depots, at the moving price. */
static void test_instant_trade(void) {
    int L = flat(12);
    CHECK(can_trade(&g, RES_FOOD, 1, false) != NULL, "trading needs a depot");
    int nb[6];
    hex_neighbors(L, g.world.width, g.world.height, nb);
    put_building(nb[0], B_DEPOT, TERRAIN_PLAINS);
    double food = g.world.tiles[L].stock[RES_FOOD];
    int credits = player(&g)->credits, price = trade_price(&g.market, RES_FOOD);
    int cost = trade_total(&g, RES_FOOD, 10, true);
    CHECK(cost > 10 * price, "haste costs more than the price: %d for 10 at %d", cost, price);
    CHECK(!do_trade(&g, RES_FOOD, 10, true), "bought");
    int stock[RES_COUNT];
    total_stock(&g, 0, stock);
    CHECK(stock[RES_FOOD] == (int)food + 10 && player(&g)->credits == credits - cost, "food %d, credits %d", stock[RES_FOOD], player(&g)->credits);
    CHECK(trade_price(&g.market, RES_FOOD) > price, "buying moved the price up");
    /* Selling straight back always loses. */
    int back = trade_total(&g, RES_FOOD, 10, false);
    CHECK(back < cost, "sells for %d, paid %d", back, cost);
    CHECK(!do_trade(&g, RES_FOOD, 10, false), "sold");
    CHECK(player(&g)->credits == credits - cost + back, "credits %d", player(&g)->credits);
    CHECK(fabs(g.ledger[0].bought[RES_FOOD].amount + 10) < 1e-9 && fabs(g.ledger[0].sold[RES_FOOD].credits - back) < 1e-9, "in the quarter's books");
    CHECK(can_trade(&g, RES_FOOD, 1000, false) != NULL, "only what the depots reach");
    player(&g)->credits = 5;
    CHECK(can_trade(&g, RES_FOOD, 10, true) != NULL, "only what you can pay for");
    /* Even for the cheapest goods, selling pays less than buying. */
    for (int r = 0; r < RES_COUNT; r++)
        if (res_traded(r)) CHECK(trade_total(&g, r, 1, false) < trade_total(&g, r, 1, true), "%s: selling pays less than buying", RESOURCES[r].lower);
}

static void test_actions(void) {
    int L = flat(11);
    World *w = &g.world;
    /* Land: claims touch your land and cost more farther out. */
    int far = -1, edge = -1;
    for (int i = 0; i < world_size(w); i++) {
        int d = hex_distance_i(i, L, w->width);
        if (d == 8 && far < 0) far = i;
        if (d == 6 && edge < 0 && w->tiles[i].terrain != TERRAIN_FOREST) edge = i;
    }
    CHECK(strcmp(can_build(&g, far, B_OUTPOST, 0), "Must touch your land") == 0, "far away");
    CHECK(claim_price(&g, edge, 0) == LAND_CLAIM_BASE + 6 * LAND_CLAIM_PER_HEX, "claim price %d", claim_price(&g, edge, 0));
    int credits = player(&g)->credits;
    CHECK(do_claim(&g, edge, 0) == NULL && w->tiles[edge].owner == 0, "claimed");
    CHECK(player(&g)->credits == credits - 23, "paid for the claim");
    CHECK(strcmp(can_claim(&g, edge, 0), "Already yours") == 0, "already");
    /* Buildings: ground, money. */
    CHECK(strstr(can_build(&g, L + 1, B_MINE, 0), "rock") != NULL, "%s", can_build(&g, L + 1, B_MINE, 0));
    CHECK(strcmp(can_build(&g, L, B_HABITAT, 0), "Hex already has a building") == 0, "occupied");
    CHECK(strcmp(can_build(&g, L + 1, B_HALL, 0), "Not available to your faction") == 0, "halls are taken");
    credits = player(&g)->credits;
    CHECK(do_build(&g, L + 1, B_HABITAT, 0) == NULL, "built");
    CHECK(player(&g)->credits == credits - 60 && player(&g)->built_count == 0, "paid");
    /* It goes up over days: no homes until it is done. */
    CHECK(tile_job(&w->tiles[L + 1]) == JOB_BUILD && w->tiles[L + 1].job_left == build_days(B_HABITAT), "going up");
    CHECK(housing(&g, 0) == HOUSE_BASE_HOUSING, "no homes yet");
    work_days(build_days(B_HABITAT) - 1);
    CHECK(housing(&g, 0) == HOUSE_BASE_HOUSING && !finished(&w->tiles[L + 1]), "a day to go");
    work_days(1);
    CHECK(housing(&g, 0) == HOUSE_BASE_HOUSING + 6 && player(&g)->built_count == 1, "housing");
    CHECK(do_demolish(&g, L + 1, 0) == NULL && player(&g)->credits == credits - 30 && player(&g)->built_count == 0, "refund half");
    /* Extractors need a surveyed deposit. */
    w->tiles[L + 1].rare = RARE_CRYSTAL;
    w->tiles[L + 1].surveyed = 0;
    CHECK(strcmp(can_build(&g, L + 1, B_EXTRACTOR, 0), "Needs a surveyed rare deposit") == 0, "unsurveyed");
    CHECK(do_survey(&g, L + 1, 0) == NULL && knows(&g, L + 1, 0), "surveyed");
    CHECK(strcmp(can_survey(&g, L + 1, 0), "Already surveyed") == 0, "already surveyed");
    CHECK(do_build(&g, L + 1, B_EXTRACTOR, 0) == NULL, "extractor");
    Recipe r;
    recipe_at(&g, L + 1, &r);
    CHECK(r.outputs[RES_CRYSTAL] == 2, "makes crystal");
    /* Upgrades need parts in the network. */
    CHECK(strncmp(can_upgrade(&g, L, 0), "Needs 2 machine parts", 21) == 0, "%s", can_upgrade(&g, L, 0));
    w->tiles[L + 1].stock[RES_PARTS] = 3;
    credits = player(&g)->credits;
    CHECK(do_upgrade(&g, L, 0) == NULL && w->tiles[L].tier == TIER_MANUAL && tile_job(&w->tiles[L]) == JOB_UPGRADE, "being mechanized");
    CHECK(player(&g)->credits == credits - 40 && w->tiles[L + 1].stock[RES_PARTS] == 1 && g.market.spent[RES_PARTS] == 2, "paid");
    CHECK(strcmp(can_upgrade(&g, L, 0), "Already being upgraded") == 0, "one upgrade at a time");
    work_days(TIERS[TIER_MECHANIZED].upgrade_days);
    CHECK(w->tiles[L].tier == TIER_MECHANIZED && !tile_job(&w->tiles[L]), "mechanized");
    /* Wrecks. */
    w->tiles[L - 1].rare = RARE_WRECK;
    credits = player(&g)->credits;
    CHECK(do_salvage(&g, L - 1, 0) == NULL && w->tiles[L - 1].rare == RARE_NONE, "salvaged");
    CHECK(player(&g)->credits == credits + SALVAGE_CREDITS - SALVAGE_COST && player(&g)->salvaged == 1, "paid out");
    /* Sight: your land and a bit beyond. */
    static uint8_t vis[MAP_MAX_TILES];
    fog_visible(&g, 0, vis);
    CHECK(vis[L] && vis[edge] && !vis[far + 0] == (hex_distance_i(far, edge, w->width) > LAND_SIGHT), "sight");
}

static void test_determinism(void) {
    game_new(&g, 12);
    g.factions[0].head = NOBODY; /* the bare rules, without the head's skills */
    do_build(&g, g.world.landing + 1, B_HABITAT, 0);
    memcpy(&copy, &g, sizeof g);
    for (int k = 0; k < 20; k++) {
        end_turn(&g);
        end_turn(&copy);
    }
    CHECK(memcmp(&g, &copy, sizeof g) == 0, "same moves, same game");
}

/* Richness and rare finds land where the TypeScript game puts them. */
static void test_deposits_match_typescript(void) {
    for (size_t k = 0; k < sizeof DEPOSIT_FIXTURES / sizeof DEPOSIT_FIXTURES[0]; k++) {
        const DepositFixture *f = &DEPOSIT_FIXTURES[k];
        game_new(&g, f->seed);
        g.factions[0].head = NOBODY; /* the bare rules, without the head's skills */
        CHECK(g.world.landing == f->landing, "seed %u landing", f->seed);
        for (int i = 0; i < world_size(&g.world); i++) {
            g.world.tiles[i].terrain = (uint8_t)(f->terrain[i] - '0');
            g.world.tiles[i].rich = RICH_NORMAL;
            g.world.tiles[i].rare = RARE_NONE;
            /* The fixtures are from before the rival houses landed. */
            if (i != f->landing) g.world.tiles[i].building = B_NONE;
        }
        place_deposits(&g.world, &f->landing, 1);
        int rich = 0, rare = 0;
        for (int i = 0; i < world_size(&g.world); i++) {
            rich += g.world.tiles[i].rich != f->rich[i] - '0';
            rare += g.world.tiles[i].rare != f->rare[i] - '0';
        }
        CHECK(rich == 0 && rare == 0, "seed %u: %d richness and %d rare finds differ", f->seed, rich, rare);
    }
}

void test_economy(void) {
    test_deposits_match_typescript();
    test_new_game();
    test_recipes();
    test_chain();
    test_roads();
    test_market();
    test_season();
    test_forecast_matches();
    test_instant_trade();
    test_actions();
    test_determinism();
}
