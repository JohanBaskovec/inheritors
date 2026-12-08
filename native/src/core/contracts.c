/* Contracts (src/sim/contracts.ts in the TypeScript game): the other houses
 * offer you fixed-price deals, to supply a good each season or to sell you
 * one. Deliveries go through your trade depots in the season (economy.c);
 * falling short costs credits and goodwill, and so does walking away. */
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "game.h"
#include "util.h"

/* The goods each belief wants most, first first. */
static const int WANTS[AGENDA_COUNT][3] = {
    [AG_INDUSTRIALISTS] = {RES_ALLOY, RES_PARTS, RES_ORE},  [AG_STEWARDS] = {RES_FOOD, RES_WATER, RES_ALLOY},
    [AG_TECHNOCRATS] = {RES_PARTS, RES_ALLOY, RES_FOOD},    [AG_MILITARISTS] = {RES_ORE, RES_WATER, RES_FOOD},
    [AG_MERCHANTS] = {RES_FOOD, RES_PARTS, RES_WATER},      [AG_TRADITIONALISTS] = {RES_FOOD, RES_ORE, RES_ALLOY},
};

/* Units a season, by good. */
static void amounts(int res, int *lo, int *hi) {
    switch (res) {
    case RES_ORE: *lo = 6, *hi = 12; break;
    case RES_ALLOY: *lo = 3, *hi = 8; break;
    case RES_PARTS: *lo = 1, *hi = 2; break;
    case RES_WATER: *lo = 6, *hi = 12; break;
    default: *lo = 4, *hi = 10; break;
    }
}

static const int DURATIONS[3] = {8, 12, 20};

static double between(Game *g, double lo, double hi) { return lo + (hi - lo) * game_rand(g); }

static bool house_open(const Game *g, int f) { return f != g->player && f < g->faction_count && g->factions[f].used && !g->factions[f].gone; }

int refresh_offers(Game *g) {
    int kept = 0;
    for (int k = 0; k < g->offer_count; k++)
        if (g->offers[k].expires > g->day && house_open(g, g->offers[k].house)) g->offers[kept++] = g->offers[k];
    g->offer_count = kept;
    /* A house that is gone takes its contracts with it. */
    kept = 0;
    for (int k = 0; k < g->contract_count; k++)
        if (house_open(g, g->contracts[k].house)) g->contracts[kept++] = g->contracts[k];
    g->contract_count = kept;
    if (g->day < CONTRACT_FIRST_DAY || g->offer_count >= CONTRACT_OFFERS) return 0;
    HouseEffects e;
    house_effects(g, g->player, &e);
    /* A quarter's chance, spread over its days. */
    if (game_rand(g) * QUARTER_DAYS >= CONTRACT_OFFER_CHANCE + e.skills[SK_DIPLOMACY] * CONTRACT_OFFER_PER_DIPLOMACY) return 0;
    int houses[FACTION_MAX], n = 0;
    for (int f = 0; f < g->faction_count; f++)
        if (house_open(g, f)) houses[n++] = f;
    if (!n) return 0;
    int house = houses[(int)(game_rand(g) * n) % n];
    /* Its first wants, most often. */
    const int *wants = WANTS[agenda_of(g, house)];
    double a = game_rand(g), b = game_rand(g);
    int res = wants[imin((int)(a * b * 3), 2)];
    bool supply = game_rand(g) < CONTRACT_SUPPLY_SHARE;
    int lo, hi;
    amounts(res, &lo, &hi);
    int amount = (int)js_round(between(g, lo, hi));
    int seasons = DURATIONS[(int)(game_rand(g) * 3) % 3];
    double factor = supply ? between(g, CONTRACT_SUPPLY_LOW, CONTRACT_SUPPLY_HIGH) : between(g, CONTRACT_PURCHASE_LOW, CONTRACT_PURCHASE_HIGH);
    int price = imax(1, (int)js_round(trade_price(&g->market, res) * factor));
    g->offers[g->offer_count++] = (Contract){
        .id = (int16_t)g->next_contract_id++,
        .house = (int8_t)house,
        .supply = supply,
        .res = (int8_t)res,
        .amount = (int16_t)amount,
        .price = (int16_t)price,
        .seasons = (int16_t)seasons,
        .left = (int16_t)seasons,
        .expires = g->day + CONTRACT_OFFER_DAYS,
    };
    return 1;
}

static int find(const Contract *list, int n, int id) {
    for (int k = 0; k < n; k++)
        if (list[k].id == id) return k;
    return -1;
}

const char *can_accept_offer(const Game *g, int id) {
    if (find(g->offers, g->offer_count, id) < 0) return "That offer is no longer open";
    if (g->contract_count >= CONTRACT_MAX) return "You hold as many contracts as you can keep";
    return NULL;
}

const char *accept_offer(Game *g, int id) {
    const char *no = can_accept_offer(g, id);
    if (no) return no;
    int k = find(g->offers, g->offer_count, id);
    g->offers[k].since = g->day;
    g->contracts[g->contract_count++] = g->offers[k];
    g->offers[k] = g->offers[--g->offer_count];
    return NULL;
}

const char *decline_offer(Game *g, int id) {
    int k = find(g->offers, g->offer_count, id);
    if (k < 0) return "That offer is no longer open";
    g->offers[k] = g->offers[--g->offer_count];
    return NULL;
}

int cancel_fee(const Contract *c) { return c->amount * c->price * CONTRACT_CANCEL_SEASONS; }

const char *can_cancel_contract(const Game *g, int id) {
    static char why[80];
    int k = find(g->contracts, g->contract_count, id);
    if (k < 0) return "No such contract";
    int fee = cancel_fee(&g->contracts[k]);
    if (player_c(g)->credits < fee) {
        snprintf(why, sizeof why, "Cancelling costs %d credits, you have %d", fee, player_c(g)->credits);
        return why;
    }
    return NULL;
}

const char *cancel_contract(Game *g, int id) {
    const char *no = can_cancel_contract(g, id);
    if (no) return no;
    int k = find(g->contracts, g->contract_count, id);
    Contract c = g->contracts[k];
    player(g)->credits -= cancel_fee(&c);
    memmove(&g->contracts[k], &g->contracts[k + 1], sizeof(Contract) * (size_t)(g->contract_count - k - 1));
    g->contract_count--;
    shift_opinion(g, c.house, g->player, CONTRACT_OPINION_CANCELLED);
    return NULL;
}

void end_contracts(Game *g) {
    int kept = 0;
    for (int k = 0; k < g->contract_count; k++)
        if (g->contracts[k].left > 0) g->contracts[kept++] = g->contracts[k];
    g->contract_count = kept;
}

const ContractLine *last_delivery(const Game *g, int id) {
    for (int k = g->draft.contract_count - 1; k >= 0; k--)
        if (g->draft.contracts[k].id == id) return &g->draft.contracts[k];
    if (!g->has_report) return NULL;
    for (int k = g->report.contract_count - 1; k >= 0; k--)
        if (g->report.contracts[k].id == id) return &g->report.contracts[k];
    return NULL;
}

int contract_due_day(const Game *g, const Contract *c) {
    int gone = g->day - c->since;
    return g->day + (gone <= 0 ? QUARTER_CYCLE - gone : (QUARTER_CYCLE - gone % QUARTER_CYCLE) % QUARTER_CYCLE);
}
