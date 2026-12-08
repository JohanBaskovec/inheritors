/* The computer's hand for a house (src/sim/ai.ts in the TypeScript game). It
 * plays with the same actions as the player (build, roads, rail, claims,
 * surveys, upgrades, market orders) and reads only what the house can read:
 * its own buildings and stores, and the map it can see. Each season, before
 * the colony works, it fixes what is short (power, food, homes, trade) and
 * then grows the lines of production its head's belief favours. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "hex.h"
#include "util.h"

/* What a house's buildings would make and use if every one ran, and the crew they need. */
typedef struct {
    int made[RES_COUNT], used[RES_COUNT];
    int crew, trade;
} Plan;

static void work_out_plan(const Game *g, int f, Plan *p) {
    memset(p, 0, sizeof *p);
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (!t->building || t->owner != f || t->paused) continue;
        Recipe rc;
        recipe_at(g, i, &rc);
        p->crew += rc.crew;
        p->trade += rc.trade_capacity;
        for (int r = 0; r < RES_COUNT; r++) p->made[r] += rc.outputs[r], p->used[r] += rc.inputs[r];
    }
}

static int spare(const Plan *p, int r) { return p->made[r] - p->used[r]; }

static int product_good(int x) { return x == PROD_ALLOY ? RES_ALLOY : x == PROD_PARTS ? RES_PARTS : RES_FOOD; }

/* The next building one line of production needs. */
static bool in_reach(Game *g, int f, int b);

/* The next building one line of production needs. A house with no ice or marsh in reach farms on bought water. */
static int next_for(Game *g, int f, int product, const Plan *p) {
    switch (product) {
    case PROD_ALLOY: return spare(p, RES_ORE) < BUILDINGS[B_SMELTER].inputs[RES_ORE] ? B_MINE : B_SMELTER;
    case PROD_PARTS: return spare(p, RES_ALLOY) < BUILDINGS[B_FABRICATOR].inputs[RES_ALLOY] ? next_for(g, f, PROD_ALLOY, p) : B_FABRICATOR;
    default: return spare(p, RES_WATER) < BUILDINGS[B_HYDROPONICS].inputs[RES_WATER] && in_reach(g, f, B_PURIFIER) ? B_PURIFIER : B_HYDROPONICS;
    }
}

/* Credits a house keeps back. (Troop pay joins it with the armies.) */
static int reserve_of(const Game *g, int f) {
    (void)g, (void)f;
    return AI_RESERVE;
}

/* Homes once every habitat going up is done: the house plans with what it has started. */
static int planned_homes(const Game *g, int f) {
    int homes = HOUSE_BASE_HOUSING;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->building && t->owner == f) homes += BUILDINGS[t->building].housing;
    }
    return homes;
}

static int meals(const Game *g, int f) { return (int)ceil(g->factions[f].population * COL_FOOD_EACH); }

static int count_owned(const Game *g, int f, int b) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++) n += g->world.tiles[i].owner == f && g->world.tiles[i].building == b;
    return n;
}

static int holdings(const Game *g, int f) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++) n += g->world.tiles[i].owner == f && g->world.tiles[i].building;
    return n;
}

/* --- Placing a building ------------------------------------------------------------------- */

/* Work space for one search, too big for the stack. */
static Production net_work;
static int16_t prev_of[MAP_MAX_TILES], roads_to[MAP_MAX_TILES];
static uint8_t seen[MAP_MAX_TILES], in_from[MAP_MAX_TILES], sight[MAP_MAX_TILES];
static int queue_[MAP_MAX_TILES];

typedef struct {
    const int *from; /* start here instead of the main network */
    int from_count;
    int max_road;
    int budget;
    bool use_budget;
    bool probe; /* only ask whether there is room */
} PlaceOpts;

/* How a hex suits a building, as hexes of road it is worth: known rich ground counts for, known poor against. */
static int ground_value(const Game *g, int i, int b, int f) {
    const Tile *t = &g->world.tiles[i];
    bool on_ground = b == B_MINE || b == B_PURIFIER || b == B_HYDROPONICS || b == B_EXTRACTOR;
    if (!on_ground || t->rich == RICH_NORMAL || !knows(g, i, f)) return 0;
    return t->rich == RICH_RICH ? AI_RICH_WORTH : -AI_RICH_WORTH;
}

static bool fits(const Game *g, int n, int b, int f) {
    if (!building_fits(b, g->world.tiles[n].terrain)) return false;
    return !BUILDINGS[b].deposit || (rare_good(g, n) >= 0 && knows(g, n, f));
}

/*
 * Builds next to the faction's main network, laying roads toward the ground it
 * needs and claiming the land on the way. Searches outward over its own empty
 * land and open land it may claim, never through another faction's hexes or
 * forest. Of the hexes that fit it takes the nearest, unless known rich ground
 * lies a little farther. Returns whether it built (or, probing, could).
 */
static bool place(Game *g, int f, int b, PlaceOpts o) {
    const World *w = &g->world;
    const Faction *h = &g->factions[f];
    int n = world_size(w);
    memset(in_from, 0, (size_t)n);
    int qn = 0;
    if (o.from) {
        for (int k = 0; k < o.from_count; k++) in_from[o.from[k]] = 1;
    } else {
        find_planned_networks(g, f, &net_work);
        if (!net_work.net_count) return false;
        int main = h->capital >= 0 ? net_work.net_of[h->capital] : -1;
        if (main < 0) main = 0;
        for (int i = 0; i < n; i++)
            if (net_work.net_of[i] == main) in_from[i] = 1;
    }
    int budget = o.use_budget ? o.budget : h->credits - reserve_of(g, f);
    int max_road = o.max_road > 0 ? o.max_road : o.max_road < 0 ? 0 : AI_MAX_ROAD;
    fog_visible(g, f, sight);
    memset(seen, 0, (size_t)n);
    for (int i = 0; i < n; i++)
        if (in_from[i]) seen[i] = 1, queue_[qn++] = i, roads_to[i] = -1;
    int best = -1, best_score = -(1 << 30), nearest = 1 << 30;
    for (int q = 0; q < qn; q++) {
        int i = queue_[q];
        int here = roads_to[i];
        /* Past the nearest fit by more than rich ground is worth: stop looking. */
        if (here + 1 > imin(max_road, nearest + AI_RICH_WORTH)) break;
        int nb[6], m = hex_neighbors(i, w->width, w->height, nb);
        for (int k = 0; k < m; k++) {
            int x = nb[k];
            const Tile *t = &w->tiles[x];
            if (seen[x] || !sight[x] || t->building || t->road || (t->owner != NO_OWNER && t->owner != f) || t->terrain == TERRAIN_FOREST) continue;
            seen[x] = 1;
            prev_of[x] = (int16_t)i;
            roads_to[x] = (int16_t)(here + 1);
            if (fits(g, x, b, f)) {
                nearest = imin(nearest, here + 1);
                int score = ground_value(g, x, b, f) - (here + 1);
                if (score > best_score) best_score = score, best = x;
            }
            queue_[qn++] = x;
        }
    }
    if (best < 0) return false;
    /* The road out from the network, nearest hex first, so each claim touches land already held. */
    int path[MAP_MAX_TILES / 4], len = 0;
    for (int p = prev_of[best]; !in_from[p] && len < (int)(sizeof path / sizeof path[0]); p = prev_of[p]) path[len++] = p;
    int cost = build_cost(g, b, f) + len * road_cost(g, ROAD_ROAD, f) + claim_cost(g, best, f);
    for (int k = 0; k < len; k++) cost += claim_cost(g, path[k], f);
    if (budget < cost) return false;
    if (o.probe) return true;
    for (int k = len - 1; k >= 0; k--)
        if (do_build_road(g, path[k], f)) return false;
    return do_build(g, best, b, f) == NULL;
}

static bool in_reach(Game *g, int f, int b) { return place(g, f, b, (PlaceOpts){.probe = true, .use_budget = true, .budget = 1 << 30}); }

bool ai_room_to_grow(Game *g, int f) { return in_reach(g, f, B_HABITAT); }

/* --- What it wants ------------------------------------------------------------------------- */

/* A good selling below what a house would take for it. */
static bool glutted(const Game *g, int r) { return g->market.prices[r] < RESOURCES[r].base_price * AI_SELL_FLOOR; }

/* Its belief's lines of production that it can build here; food if none. */
static int lines_of(Game *g, int f, const Plan *p, int *out) {
    const AgendaDef *a = &AGENDAS[agenda_of(g, f)];
    int n = 0;
    for (int k = 0; k < a->focus_count; k++) {
        int x = a->focus[k];
        if (x == PROD_FOOD || p->made[product_good(x)] > 0 || in_reach(g, f, next_for(g, f, x, p))) out[n++] = x;
    }
    if (!n) out[n++] = PROD_FOOD;
    return n;
}

static bool focus_has(const Game *g, int f, int x) {
    const AgendaDef *a = &AGENDAS[agenda_of(g, f)];
    for (int k = 0; k < a->focus_count; k++)
        if (a->focus[k] == x) return true;
    return false;
}

typedef struct {
    int list[B_COUNT];
    int n;
} Wants;

static void want(Wants *w, int b) {
    for (int k = 0; k < w->n; k++)
        if (w->list[k] == b) return;
    w->list[w->n++] = b;
}

/* What the colony wants built, most pressing first. Food is always the last resort. */
static void wants(Game *g, int f, Wants *out) {
    const Faction *h = &g->factions[f];
    Plan p;
    work_out_plan(g, f, &p);
    out->n = 0;
    int homes = planned_homes(g, f);
    int food_need = meals(g, f);
    int free_crew = h->population - p.crew;
    int focus[PROD_COUNT];
    int nf = lines_of(g, f, &p, focus);
    if (spare(&p, RES_POWER) < 0) want(out, B_GENERATOR);
    if (!count_owned(g, f, B_DEPOT)) want(out, B_DEPOT);
    /* One working line of its first product before anything else. */
    int first = focus[0];
    if (first != PROD_FOOD && !p.made[product_good(first)]) want(out, next_for(g, f, first, &p));
    /* Feed everyone, then grow. Farms are crewed first, so a hungry house builds one even when its industry is short of hands. */
    if (p.made[RES_FOOD] < food_need || (first == PROD_FOOD && p.made[RES_FOOD] < food_need + AI_FOOD_TO_SELL && free_crew >= 1)) want(out, next_for(g, f, PROD_FOOD, &p));
    /* Alloy that won't sell, while machine parts do: a fabricator makes something of it. */
    if (glutted(g, RES_ALLOY) && !glutted(g, RES_PARTS) && spare(&p, RES_ALLOY) >= BUILDINGS[B_FABRICATOR].inputs[RES_ALLOY] && free_crew >= BUILDINGS[B_FABRICATOR].crew)
        want(out, B_FABRICATOR);
    /* Births need everyone fed, from farms or stores, and free homes. */
    int stock[RES_COUNT];
    total_stock(g, f, stock);
    bool fed = p.made[RES_FOOD] >= food_need || stock[RES_FOOD] >= food_need * AI_FOOD_SEASONS_KEPT;
    /* A habitat's worth of free homes, so births never wait for walls. */
    if (h->population > homes - BUILDINGS[B_HABITAT].housing && fed) want(out, B_HABITAT);
    /* Enough depots for what it sells and buys: water bought fills a depot that its goods then can't leave by. */
    int trade = p.made[RES_ALLOY] - p.used[RES_ALLOY] + p.made[RES_PARTS] + imax(0, spare(&p, RES_FOOD) - food_need) + imax(0, -spare(&p, RES_WATER)) +
                imax(0, spare(&p, RES_ORE));
    if (trade > p.trade && free_crew >= BUILDINGS[B_DEPOT].crew) want(out, B_DEPOT);
    if (free_crew < 2) return;
    if (spare(&p, RES_POWER) < AI_SPARE_START) want(out, B_GENERATOR);
    /* Somewhere to train its soldiers, once it has credits to pay them. */
    if (!count_owned(g, f, B_BARRACKS) && h->credits > reserve_of(g, f) + RIVAL_BARRACKS_ABOVE) want(out, B_BARRACKS);
    /* A rare deposit it has found, in reach: worked before anything else grows. */
    bool deposit = false;
    for (int i = 0; i < world_size(&g->world) && !deposit; i++) {
        const Tile *t = &g->world.tiles[i];
        deposit = !t->building && rare_good(g, i) >= 0 && knows(g, i, f) && (t->owner == NO_OWNER || t->owner == f);
    }
    if (deposit && h->credits >= reserve_of(g, f) + build_cost(g, B_EXTRACTOR, f) + AI_EXTRACTOR_MARGIN && in_reach(g, f, B_EXTRACTOR)) want(out, B_EXTRACTOR);
    /* Grow its products in turn, the one it has least of first. */
    int amount[PROD_COUNT];
    for (int k = 0; k < nf; k++) {
        int x = focus[k];
        amount[k] = x == PROD_FOOD ? spare(&p, RES_FOOD) - food_need : p.made[product_good(x)] * (x == PROD_PARTS ? AI_PARTS_WEIGHT : 1);
    }
    for (int a = 0; a < nf; a++)
        for (int b = a + 1; b < nf; b++)
            if (amount[b] < amount[a]) {
                int t = amount[a];
                amount[a] = amount[b], amount[b] = t;
                t = focus[a];
                focus[a] = focus[b], focus[b] = t;
            }
    /* A glutted good, selling below what it would take for it, is not worth more of. */
    for (int k = 0; k < nf; k++)
        if (!glutted(g, product_good(focus[k]))) want(out, next_for(g, f, focus[k], &p));
    want(out, next_for(g, f, PROD_FOOD, &p));
}

bool ai_land_short(Game *g, int f) {
    Wants w;
    wants(g, f, &w);
    if (!w.n) return false;
    for (int k = 0; k < w.n; k++)
        if (in_reach(g, f, w.list[k])) return false;
    return true;
}

/* --- Upgrades -------------------------------------------------------------------------------- */

static bool mechanized(int b) {
    return b == B_SMELTER || b == B_FABRICATOR || b == B_MINE || b == B_HYDROPONICS || b == B_PURIFIER || b == B_GENERATOR;
}

/* The building worth mechanizing next (most crew saved), if the house has the credits to spare; else -1. */
static int wants_upgrade(const Game *g, int f) {
    Plan p;
    work_out_plan(g, f, &p);
    bool crew_bound = g->factions[f].population <= p.crew;
    if (holdings(g, f) < AI_UPGRADE_FROM && !crew_bound) return -1;
    int best = -1;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner != f || !t->building || t->tier != TIER_MANUAL || !mechanized(t->building) || tile_job(t)) continue;
        if (best < 0 || BUILDINGS[t->building].crew > BUILDINGS[g->world.tiles[best].building].crew) best = i;
    }
    if (best < 0) return -1;
    int credits, parts;
    if (!upgrade_cost(g, best, &credits, &parts)) return -1;
    int parts_cost = focus_has(g, f, PROD_PARTS) ? 0 : parts * trade_price(&g->market, RES_PARTS);
    return g->factions[f].credits >= reserve_of(g, f) + credits + parts_cost + AI_UPGRADE_MARGIN ? best : -1;
}

static void upgrade_step(Game *g, int f) {
    int i = wants_upgrade(g, f);
    if (i < 0 || can_upgrade(g, i, f)) return;
    Plan p;
    work_out_plan(g, f, &p);
    if (spare(&p, RES_POWER) < BUILDINGS[g->world.tiles[i].building].inputs[RES_POWER]) return;
    do_upgrade(g, i, f);
}

/* --- Market orders --------------------------------------------------------------------------- */

static MarketOrder sell_order(int r, int keep) {
    MarketOrder o = {0};
    o.sell = (OrderSide){true, imax(1, (int)js_round(RESOURCES[r].base_price * AI_SELL_FLOOR)), 0, keep};
    return o;
}

static MarketOrder buy_order(int r, int up_to) {
    MarketOrder o = {0};
    o.buy = (OrderSide){true, (int)js_round(RESOURCES[r].base_price * AI_BUY_CEILING), 0, up_to};
    return o;
}

/* Sell what it makes for sale, keep what it needs, buy what it lacks. */
static void set_orders(Game *g, int f, const Plan *p) {
    MarketOrder want_[RES_COUNT];
    memset(want_, 0, sizeof want_);
    int focus[PROD_COUNT];
    int nf = lines_of(g, f, p, focus);
    bool parts_line = false;
    for (int k = 0; k < nf; k++) parts_line |= focus[k] == PROD_PARTS;
    /* Raw goods beyond a couple of seasons of what its own buildings use are for sale,
     * so a store that runs over (its users stalled) is never wasted. */
    int raw[2] = {RES_ORE, RES_WATER};
    for (int k = 0; k < 2; k++)
        if (p->made[raw[k]]) want_[raw[k]] = sell_order(raw[k], p->used[raw[k]] * AI_FOOD_SEASONS_KEPT);
    /* Farms with more thirst than its purifiers quench drink bought water. */
    if (spare(p, RES_WATER) < 0) want_[RES_WATER] = buy_order(RES_WATER, p->used[RES_WATER] * AI_FOOD_SEASONS_KEPT);
    want_[RES_ALLOY] = sell_order(RES_ALLOY, parts_line && p->used[RES_ALLOY] > 0 ? AI_ALLOY_KEPT : 0);
    if (parts_line) {
        want_[RES_PARTS] = sell_order(RES_PARTS, AI_PARTS_FOR_UPGRADE);
    } else {
        /* Machine parts for mechanizing, up to what one upgrade takes. */
        int i = wants_upgrade(g, f), have = 0;
        if (i >= 0) {
            find_networks(g, f, &net_work);
            int net = net_work.net_of[i];
            for (int j = 0; j < world_size(&g->world) && net >= 0; j++)
                if (net_work.net_of[j] == net) have += g->world.tiles[j].stock[RES_PARTS];
        }
        if (i >= 0 && have < AI_PARTS_FOR_UPGRADE) want_[RES_PARTS] = buy_order(RES_PARTS, AI_PARTS_FOR_UPGRADE);
    }
    /* Surplus food is sold past a few seasons of meals; a house that can't feed itself buys. */
    int m = meals(g, f);
    want_[RES_FOOD] = p->made[RES_FOOD] < m ? buy_order(RES_FOOD, m * AI_FOOD_SEASONS_KEPT) : sell_order(RES_FOOD, m * AI_FOOD_SEASONS_KEPT);
    /* Hungry, without the credits for its next farm (a generator first if power is short): buying half its shortfall, it saves for one. */
    int farm = spare(p, RES_POWER) < 0 ? B_GENERATOR : next_for(g, f, PROD_FOOD, p);
    if (p->made[RES_FOOD] < m && !place(g, f, farm, (PlaceOpts){.probe = true, .use_budget = true, .budget = g->factions[f].credits}))
        want_[RES_FOOD].buy.per_season = imax(1, (m - p->made[RES_FOOD]) / 2);
    /* Rare goods it digs up are all for sale. */
    int rare[3] = {RES_CRYSTAL, RES_HELIUM3, RES_RARE_EARTHS};
    for (int k = 0; k < 3; k++)
        if (p->made[rare[k]]) want_[rare[k]] = sell_order(rare[k], 0);
    for (int r = 0; r < RES_COUNT; r++) {
        if (!res_traded(r)) continue;
        if (memcmp(&g->factions[f].orders[r], &want_[r], sizeof want_[r]) != 0) do_set_order(g, r, want_[r], f);
    }
}

/* --- Roads that ran full ------------------------------------------------------------------------ */

static bool for_sale(int r) { return r == RES_ALLOY || r == RES_PARTS || r == RES_FOOD; }

/* Where its roads are close to running full this season: rail on them, and a depot for goods stranded behind them. */
/* Goods for sale piled at a site. */
static int site_goods(const Game *g, const Production *p, int s) {
    int goods = 0;
    for (int i = 0; i < world_size(&g->world); i++)
        if (p->site_of[i] == s)
            for (int r = 0; r < RES_COUNT; r++)
                if (for_sale(r)) goods += g->world.tiles[i].stock[r];
    return goods;
}

static void freight_step(Game *g, int f) {
    static Production p;
    produce(g, f, &p, 1.0);
    for (int k = 0; k < p.net_count; k++) {
        const Net *net = &p.nets[k];
        if (!net->roads || net->freight_used < net->capacity * AI_FREIGHT_FULL) continue;
        for (int i = 0; i < world_size(&g->world); i++)
            if (p.net_of[i] == k && g->world.tiles[i].road == ROAD_ROAD) do_upgrade_road(g, i, f);
        if (net->site_count < 2) continue;
        /* A site holding goods for sale that no depot there can ship. */
        for (int s = net->first_site; s < net->first_site + net->site_count; s++) {
            int members[64], n = 0, goods = 0;
            bool depot = false;
            for (int i = 0; i < world_size(&g->world) && n < 64; i++) {
                if (p.site_of[i] != s) continue;
                members[n++] = i;
                depot |= g->world.tiles[i].building == B_DEPOT;
                for (int r = 0; r < RES_COUNT; r++)
                    if (for_sale(r)) goods += g->world.tiles[i].stock[r];
            }
            if (depot || goods < AI_STRANDED_GOODS) continue;
            /* Without it nothing sells: worth the reserve. */
            int credits = g->factions[f].credits;
            if (place(g, f, B_DEPOT, (PlaceOpts){.from = members, .from_count = n, .max_road = -1, .use_budget = true, .budget = credits})) return;
            /* Too poor for another: moves a depot on this network from fewer goods to these. */
            for (int i = 0; i < world_size(&g->world); i++) {
                const Tile *t = &g->world.tiles[i];
                if (p.net_of[i] != k || t->owner != f || t->building != B_DEPOT || !finished(t) || can_demolish(g, i, f)) continue;
                if (site_goods(g, &p, p.site_of[i]) * 2 >= goods) continue;
                int budget = credits + demolish_refund(g, i);
                if (!place(g, f, B_DEPOT, (PlaceOpts){.from = members, .from_count = n, .max_road = -1, .use_budget = true, .budget = budget, .probe = true})) break;
                do_demolish(g, i, f);
                place(g, f, B_DEPOT, (PlaceOpts){.from = members, .from_count = n, .max_road = -1, .use_budget = true, .budget = budget});
                break;
            }
            return;
        }
    }
}

/* --- Land: outposts, surveys, wrecks ------------------------------------------------------------- */

/* Hexes within `reach` of its land. */
static int near_land(const Game *g, int f, int reach, int *out) {
    const World *w = &g->world;
    static int8_t dist[MAP_MAX_TILES];
    int n = world_size(w), qn = 0;
    memset(dist, -1, (size_t)n);
    for (int i = 0; i < n; i++)
        if (w->tiles[i].owner == f) dist[i] = 0, out[qn++] = i;
    for (int q = 0; q < qn; q++) {
        int i = out[q];
        if (dist[i] >= reach) continue;
        int nb[6], m = hex_neighbors(i, w->width, w->height, nb);
        for (int k = 0; k < m; k++)
            if (dist[nb[k]] < 0) dist[nb[k]] = (int8_t)(dist[i] + 1), out[qn++] = nb[k];
    }
    return qn;
}

/* Surveys the unknown ground nearest its centres, one hex a season, when it has credits to spare. */
static void survey_step(Game *g, int f) {
    if (g->factions[f].credits < reserve_of(g, f) + SURVEY_COST + AI_SURVEY_MARGIN) return;
    static int near[MAP_MAX_TILES];
    int n = near_land(g, f, AI_SURVEY_REACH, near);
    fog_visible(g, f, sight);
    int best = -1, best_d = 1 << 30;
    for (int k = 0; k < n; k++) {
        int i = near[k];
        if (g->world.tiles[i].terrain == TERRAIN_FOREST || knows(g, i, f) || !sight[i]) continue;
        int d = centre_distance(g, i, f);
        if (d < best_d || (d == best_d && i < best)) best = i, best_d = d;
    }
    if (best >= 0) do_survey(g, best, f);
}

/* Strips a wreck it has found on or next to its land. */
static void salvage_step(Game *g, int f) {
    static int near[MAP_MAX_TILES];
    int n = near_land(g, f, 1, near);
    for (int k = 0; k < n; k++) {
        int i = near[k];
        Tile *t = &g->world.tiles[i];
        if (t->rare != RARE_WRECK || !knows(g, i, f)) continue;
        int spare_ = g->factions[f].credits - reserve_of(g, f);
        if (t->owner != f && spare_ >= claim_price(g, i, f) + SALVAGE_COST) do_claim(g, i, f);
        if (t->owner == f && g->factions[f].credits - reserve_of(g, f) >= SALVAGE_COST) do_salvage(g, i, f);
    }
}

/* Its land stretching far from every centre: an outpost on its farthest empty hex, so claims there come cheap. */
static void outpost_step(Game *g, int f) {
    if (g->factions[f].credits < reserve_of(g, f) + build_cost(g, B_OUTPOST, f) + AI_OUTPOST_MARGIN) return;
    int best = -1, far = AI_OUTPOST_AT - 1;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner != f || t->building || t->road || !building_fits(B_OUTPOST, t->terrain)) continue;
        int d = centre_distance(g, i, f);
        if (d > far) far = d, best = i;
    }
    if (best >= 0) do_build(g, best, B_OUTPOST, f);
}

/* --- Its own day ---------------------------------------------------------------------------------- */

void ai_think(Game *g, int f, SeasonReport *rep) {
    ai_court(g, f, rep);
    ai_deals(g, f, rep);
    if (!g->over) ai_war(g, f, rep);
    ai_forest(g, f, rep);
}

void houses_day(Game *g, SeasonReport *rep) {
    for (int f = 0; f < g->faction_count && !g->over; f++) {
        const Faction *h = &g->factions[f];
        if (!h->used || !h->ai || h->gone) continue;
        /* It builds once a month, and settles its court, its dealings and war once a quarter, each on a day of its own. */
        if (g->day % AI_BUILD_DAYS == h->think_day % AI_BUILD_DAYS) ai_moves(g, f);
        if (h->gone) continue;
        if (g->day % AI_THINK_DAYS == h->think_day) ai_think(g, f, rep);
        /* Its standing orders it looks over every week, as its credits and stores change. */
        else if ((g->day + f) % AI_ORDER_DAYS == 0 && h->population > 0) {
            Plan p;
            work_out_plan(g, f, &p);
            set_orders(g, f, &p);
        }
    }
}

/* --- The season's moves ------------------------------------------------------------------------- */

void ai_moves(Game *g, int f) {
    Faction *h = &g->factions[f];
    if (!h->used || h->gone || h->population <= 0) return;
    Plan p;
    work_out_plan(g, f, &p);
    set_orders(g, f, &p);
    freight_step(g, f);
    /* Short of power, everything stalls: a generator first, from the reserve if need be. */
    work_out_plan(g, f, &p);
    if (spare(&p, RES_POWER) < 0) place(g, f, B_GENERATOR, (PlaceOpts){.use_budget = true, .budget = h->credits});
    /* Hungry colonists come before any credits kept back. */
    work_out_plan(g, f, &p);
    if (p.made[RES_FOOD] < meals(g, f)) place(g, f, next_for(g, f, PROD_FOOD, &p), (PlaceOpts){.use_budget = true, .budget = h->credits});
    bool blocked[B_COUNT] = {false};
    for (int tries = 0; tries < AI_BUILDS_PER_SEASON; tries++) {
        Wants w;
        wants(g, f, &w);
        work_out_plan(g, f, &p);
        int power = spare(&p, RES_POWER);
        bool placed = false;
        for (int k = 0; k < w.n && !placed; k++) {
            /* Power first for anything that would go without it. */
            int b = w.list[k] != B_GENERATOR && power < BUILDINGS[w.list[k]].inputs[RES_POWER] ? B_GENERATOR : w.list[k];
            if (blocked[b]) continue;
            if (place(g, f, b, (PlaceOpts){0})) placed = true;
            else blocked[b] = true;
        }
        if (!placed) break;
    }
    outpost_step(g, f);
    survey_step(g, f);
    salvage_step(g, f);
    upgrade_step(g, f);
}
