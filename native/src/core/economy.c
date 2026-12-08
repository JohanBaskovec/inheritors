/* The season's work: networks, production, the market and the population.
 * The same code runs the real season and forecasts it for the screen, so
 * the forecast can't disagree with what happens. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

#define MINUS "\xe2\x88\x92"

static const char *say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static const char *say(const char *fmt, ...) {
    static char why[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(why, sizeof why, fmt, ap);
    va_end(ap);
    return why;
}

/* --- Networks and sites ----------------------------------------------------------- */

static int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* A faction's tiles, in order. Every day runs every house's economy, so
 * the map is walked once for all of them rather than again and again. */
static int owned_by(const Game *g, int f, int *out) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++)
        if (g->world.tiles[i].owner == f) out[n++] = i;
    return n;
}

static void networks_of(const Game *g, int f, Production *p, const int *own, int owned, bool planned) {
    const World *w = &g->world;
    int n = world_size(w);
    static int stack[MAP_MAX_TILES], buildings[MAP_MAX_TILES];
    memset(p->net_of, 0xff, sizeof(int16_t) * n);
    memset(p->site_of, 0xff, sizeof(int16_t) * n);
    memset(p->pools, 0, sizeof p->pools);
    p->net_count = 0;
    p->site_count = 0;
    for (int o = 0; o < owned; o++) {
        int start = own[o];
        const Tile *st = &w->tiles[start];
        if (!st->building || p->net_of[start] >= 0) continue;
        if (p->net_count == NET_MAX) break;
        int k = p->net_count++;
        Net *net = &p->nets[k];
        memset(net, 0, sizeof *net);
        net->capacity = FREIGHT_UNLIMITED;
        int sp = 0, nb_count = 0;
        stack[sp++] = start;
        p->net_of[start] = (int16_t)k;
        while (sp) {
            int i = stack[--sp];
            const Tile *t = &w->tiles[i];
            if (t->building) buildings[nb_count++] = i;
            else {
                net->roads++;
                net->capacity = imin(net->capacity, ROADS[t->road].capacity);
            }
            int nb[6], m = hex_neighbors(i, w->width, w->height, nb);
            for (int j = 0; j < m; j++) {
                const Tile *u = &w->tiles[nb[j]];
                /* A road still being laid links nothing yet. */
                if (p->net_of[nb[j]] < 0 && u->owner == f && (u->building || (u->road && (planned || tile_job(u) != JOB_ROAD)))) {
                    p->net_of[nb[j]] = (int16_t)k;
                    stack[sp++] = nb[j];
                }
            }
        }
        /* Sites: buildings that touch, each found from its lowest tile. */
        qsort(buildings, nb_count, sizeof(int), cmp_int);
        net->first_site = p->site_count;
        for (int b = 0; b < nb_count; b++) {
            int s0 = buildings[b];
            if (p->site_of[s0] >= 0 || p->site_count == SITE_MAX) continue;
            int s = p->site_count++;
            p->site_net[s] = k;
            p->site_first[s] = s0;
            int msp = 0;
            stack[msp++] = s0;
            p->site_of[s0] = (int16_t)s;
            while (msp) {
                int i = stack[--msp];
                int nb[6], m = hex_neighbors(i, w->width, w->height, nb);
                for (int j = 0; j < m; j++) {
                    int q = nb[j];
                    if (p->site_of[q] < 0 && p->net_of[q] == k && w->tiles[q].building) {
                        p->site_of[q] = (int16_t)s;
                        stack[msp++] = q;
                    }
                }
            }
        }
        net->site_count = p->site_count - net->first_site;
    }
}

void find_networks(const Game *g, int f, Production *p) {
    static int own[MAP_MAX_TILES];
    networks_of(g, f, p, own, owned_by(g, f, own), false);
}

/* The same, counting roads still being laid: how a planner sees its land. */
void find_planned_networks(const Game *g, int f, Production *p) {
    static int own[MAP_MAX_TILES];
    networks_of(g, f, p, own, owned_by(g, f, own), true);
}

/* --- Goods inside a network during a day ------------------------------------------- */

/* Goods are counted in fractions now that they move a day at a time. Sums
 * of fractions drift by a hair, so stores are snapped to billionths, and
 * whole numbers stay whole; a quarter's sums are rounded with a hair to spare. */
#define EPS 1e-9
static double snap(double x) { return js_round(x * 1e9) / 1e9; }
static int whole(double x) { return (int)js_round(x + (x >= 0 ? 1e-6 : -1e-6)); }

double net_total(const Production *p, int k, int r) {
    if (r == RES_POWER) return p->nets[k].power;
    double sum = 0;
    for (int s = p->nets[k].first_site; s < p->nets[k].first_site + p->nets[k].site_count; s++) sum += p->pools[s][r];
    return sum;
}

static double remote(const Production *p, int site, int r) { return net_total(p, p->site_net[site], r) - p->pools[site][r]; }

static double freight_left(const Production *p, int k) { return p->nets[k].capacity - p->nets[k].freight_used; }

/* How much of a good a building at `site` can get right now, counting freight. */
static double reachable(const Production *p, int site, int r) { return p->pools[site][r] + fmin(remote(p, site, r), freight_left(p, p->site_net[site])); }

/* Why these inputs can't be met at a site; false if they can. Needs are
 * shown as a quarter's worth, stores as they are. */
static bool cannot_supply(const Production *p, int site, const double *inputs, char *why, size_t n) {
    const Net *net = &p->nets[p->site_net[site]];
    double freight = 0;
    int first_remote = -1;
    for (int r = 0; r < RES_COUNT; r++) {
        double need = inputs[r];
        if (need <= 0) continue;
        if (r == RES_POWER) {
            if (need > net->power + EPS) {
                snprintf(why, n, "needs %d power, has %d", (int)js_round(need / p->scale), (int)floor(net->power / p->scale + 1e-6));
                return true;
            }
            continue;
        }
        double local = p->pools[site][r];
        double all = local + remote(p, site, r);
        if (need > all + EPS) {
            snprintf(why, n, "needs %d %s, has %d", (int)js_round(need / p->scale), RESOURCES[r].lower, (int)floor(all + 1e-6));
            return true;
        }
        if (need > local + EPS) {
            freight += need - local;
            if (first_remote < 0) first_remote = r;
        }
    }
    if (first_remote >= 0 && freight > freight_left(p, p->site_net[site]) + EPS) {
        snprintf(why, n, "needs %d %s, roads full (%d on site)", (int)js_round(inputs[first_remote] / p->scale), RESOURCES[first_remote].lower,
                 (int)floor(p->pools[site][first_remote] + 1e-6));
        return true;
    }
    return false;
}

/* Takes goods for a site: its own first, then other sites by road. */
static void take(Production *p, int site, int r, double n) {
    Net *net = &p->nets[p->site_net[site]];
    if (r == RES_POWER) {
        net->power -= n;
        return;
    }
    double local = fmin(p->pools[site][r], n);
    p->pools[site][r] -= local;
    double rest = n - local;
    if (rest > EPS) net->freight_used += rest;
    for (int s = net->first_site; s < net->first_site + net->site_count && rest > EPS; s++) {
        if (s == site) continue;
        double t = fmin(p->pools[s][r], rest);
        p->pools[s][r] -= t;
        rest -= t;
    }
}

static void put(Production *p, int site, int r, double n) {
    if (n <= 0) return;
    if (r == RES_POWER) p->nets[p->site_net[site]].power += n;
    else p->pools[site][r] += n;
}

/* --- Production ---------------------------------------------------------------------- */

static const Game *sort_game;
static int by_priority(const void *a, const void *b) {
    int i = *(const int *)a, j = *(const int *)b;
    int d = sort_game->world.tiles[i].building - sort_game->world.tiles[j].building;
    return d ? d : i - j;
}

static void stop(Production *p, const Game *g, int i, const char *reason) {
    p->state[i] = ST_STOPPED;
    if (p->stop_count < SITE_MAX) {
        Stop *s = &p->stops[p->stop_count];
        s->index = i;
        s->building = g->world.tiles[i].building;
        snprintf(s->reason, sizeof s->reason, "%s", reason);
        p->stop_of[i] = (int16_t)p->stop_count++;
    }
}

static void produce_of(const Game *g, int f, Production *p, double scale, const int *own, int owned) {
    const World *w = &g->world;
    const Faction *h = &g->factions[f];
    int n = world_size(w);
    static int order[MAP_MAX_TILES];
    p->faction = f;
    p->scale = scale;
    networks_of(g, f, p, own, owned, false);
    /* Roads carry their freight over time: a day's share of a quarter's. */
    for (int k = 0; k < p->net_count; k++)
        if (p->nets[k].capacity < FREIGHT_UNLIMITED) p->nets[k].capacity *= scale;
    memset(p->state, 0, (size_t)n);
    memset(p->stop_of, 0xff, sizeof(int16_t) * n);
    p->stop_count = 0;
    p->depot_count = 0;
    memset(p->produced, 0, sizeof p->produced);
    memset(p->consumed, 0, sizeof p->consumed);
    p->pollution = 0;
    int count = 0;
    for (int o = 0; o < owned; o++) {
        int i = own[o];
        const Tile *t = &w->tiles[i];
        if (t->building) order[count++] = i;
        if (p->site_of[i] >= 0) {
            for (int r = 0; r < RES_COUNT; r++) p->pools[p->site_of[i]][r] += t->stock[r];
        }
    }
    /* Unhappy colonists strike, so fewer of them work. */
    p->striking = h->mood < COL_STRIKE_MOOD;
    p->colonist_workers = p->striking ? (int)floor(h->population * COL_STRIKE_WORKFORCE) : h->population;
    /* Hired Vael work too, for wages, needing no food or housing. */
    p->workers = p->colonist_workers + (f == g->player ? hired_workers(g) : 0);
    p->employed = 0;

    /* 1. Buildings run in priority order (power and food first, trade depots
     * last). One takes its crew and inputs only if it can run: one that stops
     * takes nothing, and what it would have used goes to the next. Recipes are
     * a quarter's; the day's share of them is made. */
    sort_game = g;
    qsort(order, count, sizeof(int), by_priority);
    char why[REPORT_REASON];
    for (int k = 0; k < count; k++) {
        int i = order[k];
        const Tile *t = &w->tiles[i];
        if (!finished(t)) {
            p->state[i] = ST_BUILDING;
            continue;
        }
        if (t->paused) {
            p->state[i] = ST_PAUSED;
            continue;
        }
        if (t->held || (g->unit_count && occupier_at(g, i) >= 0)) {
            stop(p, g, i, t->held ? "Occupied by the enemy" : "Enemy soldiers are occupying it");
            continue;
        }
        const char *withheld = harvest_blocked(g, i);
        if (withheld) {
            stop(p, g, i, withheld);
            continue;
        }
        const BuildingDef *def = &BUILDINGS[t->building];
        Recipe rc;
        recipe_at(g, i, &rc);
        if (p->employed + rc.crew > p->workers) {
            snprintf(why, sizeof why, "needs %d crew, %d free", rc.crew, p->workers - p->employed);
            stop(p, g, i, why);
            continue;
        }
        if (def->housing) {
            p->employed += rc.crew;
            p->state[i] = ST_RUNNING;
            continue;
        }
        double in[RES_COUNT];
        for (int r = 0; r < RES_COUNT; r++) in[r] = rc.inputs[r] * scale;
        int site = p->site_of[i];
        Net *net = &p->nets[p->site_net[site]];
        if (cannot_supply(p, site, in, why, sizeof why)) {
            stop(p, g, i, why);
            continue;
        }
        p->employed += rc.crew;
        for (int r = 0; r < RES_COUNT; r++) {
            if (in[r] > 0) {
                take(p, site, r, in[r]);
                net->used[r] += in[r];
                if (!def->trade_capacity) p->consumed[r] += in[r];
            }
            if (def->trade_capacity) continue;
            double out = rc.outputs[r] * scale;
            put(p, site, r, out);
            p->produced[r] += out;
            net->made[r] += out;
        }
        p->pollution += rc.pollution * scale;
        p->state[i] = ST_RUNNING;
        /* Depots trade later in the day, with what is left. */
        if (def->trade_capacity && p->depot_count < DEPOT_MAX) {
            p->depots[p->depot_count].tile = i;
            p->depots[p->depot_count].capacity = rc.trade_capacity * scale;
            p->depot_count++;
        }
    }

    /* 2. Colonists, then soldiers, eat from wherever food is, fullest store first. They walk: no freight. */
    p->ration_needed = units_of(g, f, UNIT_TROOP) * TROOP_FOOD * scale;
    p->ration_eaten = 0;
    p->food_needed = h->population * COL_FOOD_EACH * scale;
    p->food_eaten = 0;
    static int sites[SITE_MAX];
    for (int s = 0; s < p->site_count; s++) sites[s] = s;
    /* A stable sort by food, most first. */
    for (int a = 1; a < p->site_count; a++) {
        int s = sites[a], b = a - 1;
        while (b >= 0 && p->pools[sites[b]][RES_FOOD] < p->pools[s][RES_FOOD]) {
            sites[b + 1] = sites[b];
            b--;
        }
        sites[b + 1] = s;
    }
    for (int k = 0; k < p->site_count && p->food_eaten < p->food_needed - EPS; k++) {
        double *pool = &p->pools[sites[k]][RES_FOOD];
        double bite = fmin(*pool, p->food_needed - p->food_eaten);
        if (bite > 0) {
            *pool -= bite;
            p->food_eaten += bite;
        }
    }
    for (int k = 0; k < p->site_count && p->ration_eaten < p->ration_needed - EPS; k++) {
        double *pool = &p->pools[sites[k]][RES_FOOD];
        double bite = fmin(*pool, p->ration_needed - p->ration_eaten);
        if (bite > 0) {
            *pool -= bite;
            p->ration_eaten += bite;
        }
    }
    p->consumed[RES_FOOD] += p->ration_eaten + p->food_eaten;
}

void produce(const Game *g, int f, Production *p, double scale) {
    static int own[MAP_MAX_TILES];
    produce_of(g, f, p, scale, own, owned_by(g, f, own));
}

double spare_near(const Game *g, const Production *p, int index, int r) {
    const World *w = &g->world;
    int tiles[7], nets[7], n = 0;
    int m = hex_neighbors(index, w->width, w->height, tiles);
    tiles[m++] = index;
    for (int k = 0; k < m; k++) {
        int i = tiles[k];
        if (w->tiles[i].owner != p->faction || p->net_of[i] < 0) continue;
        bool seen = false;
        for (int j = 0; j < n; j++) seen |= nets[j] == p->net_of[i];
        if (!seen) nets[n++] = p->net_of[i];
    }
    double sum = 0;
    for (int j = 0; j < n; j++) sum += net_total(p, nets[j], r);
    return sum;
}

/* --- The market ---------------------------------------------------------------------- */

int trade_price(const Market *m, int r) { return imax(1, (int)js_round(m->prices[r])); }

/* What a house gets for one unit: its head's trade skill, less the federation's trade tax on members. */
int sell_price(const Game *g, int f, int market_price) {
    HouseEffects e;
    house_effects(g, f, &e);
    double tax = g->factions[f].member ? LAW_TAX_RATE[g->laws[LAW_TAX]] : 0;
    return (int)js_round(market_price * e.sell_factor * (1 - tax));
}

int buy_price(const Game *g, int f, int market_price) {
    HouseEffects e;
    house_effects(g, f, &e);
    return imax(1, (int)js_round(market_price * e.buy_factor));
}

OrderSide default_side(const Market *m, int r, bool buy) {
    int price = trade_price(m, r);
    if (!buy) return (OrderSide){true, imax(1, (int)floor(price * MARKET_SELL_BELOW)), 0, 0};
    return (OrderSide){true, (int)ceil(price * MARKET_BUY_ABOVE), 0, 20};
}

/* Units traded: a sale pushes the price down, a purchase up, at once. */
static void nudge(Market *m, int r, int dir, double units) {
    double p = m->prices[r] * (1 + dir * MARKET_IMPACT * units / RESOURCES[r].volume);
    m->prices[r] = p > 1 ? p : 1;
}

double balance_price(int r, double made, double used) {
    double base = RESOURCES[r].base_price, volume = RESOURCES[r].volume;
    double p = base * pow((volume + used) / (volume + made), MARKET_ELASTICITY);
    if (p < base * MARKET_FLOOR) p = base * MARKET_FLOOR;
    if (p > base * MARKET_CEILING) p = base * MARKET_CEILING;
    return p;
}

void preview_sale(const Game *g, int f, int r, int units, int limit, int *sold, int *credits, int *after) {
    Market m = g->market;
    *sold = 0;
    *credits = 0;
    while (*sold < units && trade_price(&m, r) >= limit) {
        *credits += sell_price(g, f, trade_price(&m, r));
        nudge(&m, r, -1, 1);
        (*sold)++;
    }
    *after = trade_price(&m, r);
}

void earn(Faction *h, double credits) {
    h->purse += credits;
    double whole = floor(h->purse + EPS);
    h->credits += (int)whole;
    h->purse -= whole;
    if (h->purse < 0) h->purse = 0;
}

static double wealth(const Faction *h) { return h->credits + h->purse; }

/* A faction at the market for one half of the day. */
typedef struct {
    int f;
    int dock_count;
    struct {
        int tile;
        double capacity;
    } docks[DEPOT_MAX];
    /* Selling: its networks after the day's work. */
    Production *p;
    double held[RES_COUNT];
    double count[RES_COUNT];
    TradeLine ledger[RES_COUNT];
} Desk;

/* A faction's depots at the start of the day: every one built and not paused. */
static void buying_desk(const Game *g, int f, Desk *d, double scale, const int *own, int owned) {
    memset(d, 0, sizeof *d);
    d->f = f;
    for (int o = 0; o < owned; o++) {
        int i = own[o];
        const Tile *t = &g->world.tiles[i];
        for (int r = 0; r < RES_COUNT; r++) d->held[r] += t->stock[r];
        if (finished(t) && BUILDINGS[t->building].trade_capacity && !t->paused && d->dock_count < DEPOT_MAX) {
            Recipe rc;
            recipe_at(g, i, &rc);
            d->docks[d->dock_count].tile = i;
            d->docks[d->dock_count].capacity = rc.trade_capacity * scale;
            d->dock_count++;
        }
    }
}

static double dock_room(const Desk *d) {
    double room = 0;
    for (int k = 0; k < d->dock_count; k++) room += d->docks[k].capacity;
    return room;
}

/* Puts goods bought into the depots; returns how many fit. */
static double receive(Game *g, Desk *d, int r, double n) {
    double moved = 0;
    for (int k = 0; k < d->dock_count; k++) {
        double q = fmin(n - moved, d->docks[k].capacity);
        if (q <= EPS) continue;
        double *s = &g->world.tiles[d->docks[k].tile].stock[r];
        *s = snap(*s + q);
        d->docks[k].capacity -= q;
        moved += q;
    }
    d->held[r] += moved;
    return moved;
}

/* Takes goods out through depots that can reach them; returns how many. */
static double ship(Desk *d, int r, double n) {
    double moved = 0;
    for (int k = 0; k < d->dock_count; k++) {
        int site = d->p->site_of[d->docks[k].tile];
        double q = fmin(fmin(n - moved, d->docks[k].capacity), reachable(d->p, site, r));
        if (q <= EPS) continue;
        take(d->p, site, r, q);
        d->docks[k].capacity -= q;
        moved += q;
    }
    d->held[r] -= moved;
    return moved;
}

static void record(Desk *d, int r, double amount, double credits) {
    d->ledger[r].amount += amount;
    d->ledger[r].credits += credits;
}

/* Depots trade in lots of at most one unit, the houses taking turns. */
#define LOT 1.0
typedef bool (*TradeOne)(Game *g, Desk *d, int r, const OrderSide *o, double most);

static bool buy_one(Game *g, Desk *d, int r, const OrderSide *o, double most) {
    int market = trade_price(&g->market, r);
    if (market > o->limit || d->held[r] >= o->stock - EPS) return false;
    Faction *h = &g->factions[d->f];
    int pay = buy_price(g, d->f, market);
    double q = fmin(fmin(LOT, most), fmin(o->stock - d->held[r], dock_room(d)));
    q = fmin(q, wealth(h) / pay);
    if (q <= EPS) return false;
    q = receive(g, d, r, q);
    if (q <= EPS) return false;
    earn(h, -pay * q);
    record(d, r, -q, -pay * q);
    nudge(&g->market, r, 1, q);
    d->count[r] += q;
    return true;
}

static bool sell_one(Game *g, Desk *d, int r, const OrderSide *o, double most) {
    int market = trade_price(&g->market, r);
    if (market < o->limit || d->held[r] <= o->stock + EPS) return false;
    double q = ship(d, r, fmin(fmin(LOT, most), d->held[r] - o->stock));
    if (q <= EPS) return false;
    int get = sell_price(g, d->f, market);
    earn(&g->factions[d->f], get * q);
    record(d, r, q, get * q);
    nudge(&g->market, r, -1, q);
    d->count[r] += q;
    return true;
}

/* Your contracts of one kind through your depots, a day's share of each:
 * purchases arrive with the market's buying, before anyone works;
 * deliveries go out before the market's selling. What moved is counted
 * toward the quarter, when shortfalls are settled. With `forecast`, only
 * goods and credits move, and the purchases are recorded with the market's. */
static void deliver(Game *g, Desk *d, bool supply, double scale, bool forecast) {
    Faction *h = &g->factions[d->f];
    for (int k = 0; k < g->contract_count; k++) {
        Contract *c = &g->contracts[k];
        if (c->supply != supply) continue;
        double due = c->amount * scale, moved, credits;
        if (supply) {
            moved = ship(d, c->res, due);
            credits = moved * c->price;
        } else {
            moved = receive(g, d, c->res, fmin(due, wealth(h) / c->price));
            credits = -moved * c->price;
        }
        earn(h, credits);
        if (forecast) {
            if (!supply) record(d, c->res, -moved, credits);
            continue;
        }
        c->due_q += due;
        c->moved_q += moved;
        c->credits_q += credits;
    }
}

static const OrderSide *side_of(const Game *g, int f, int r, bool buy) {
    const MarketOrder *o = &g->factions[f].orders[r];
    const OrderSide *s = buy ? &o->buy : &o->sell;
    return s->on ? s : NULL;
}

/* The factions take turns, a lot of one good each, starting with a different
 * faction each day, so nobody gets better prices for going first. An order's
 * most per quarter is shared out over the days. */
static void round_robin(Game *g, Desk *desks, int nd, bool buy, TradeOne one, double scale) {
    if (!nd) return;
    int start = g->day % nd;
    bool open[FACTION_MAX][RES_COUNT];
    for (int k = 0; k < nd; k++) {
        for (int r = 0; r < RES_COUNT; r++) open[k][r] = res_traded(r) && side_of(g, desks[k].f, r, buy);
    }
    bool moved = true;
    while (moved) {
        moved = false;
        for (int j = 0; j < nd; j++) {
            int k = (start + j) % nd;
            Desk *d = &desks[k];
            for (int r = 0; r < RES_COUNT; r++) {
                if (!open[k][r]) continue;
                const OrderSide *o = side_of(g, d->f, r, buy);
                double most = o->per_season ? o->per_season * scale - d->count[r] : LOT;
                if (most <= EPS || !one(g, d, r, o, most)) {
                    open[k][r] = false;
                    continue;
                }
                moved = true;
            }
        }
    }
}

/* Every day prices drift toward the balance set by what the houses make and
 * use (a quarter's worth, averaged over about the last quarter), on top of
 * the jolt every trade gives them. A point of history is kept each month. */
static void drift_prices(Game *g, const double *made, const double *used, double scale) {
    Market *m = &g->market;
    double close = 1 - pow(1 - MARKET_SMOOTHING, scale);
    Date d = date_of(g->day);
    bool month = d.mday == 1;
    bool full = m->history_len == MARKET_HISTORY;
    for (int r = 0; r < RES_COUNT; r++) {
        if (!res_traded(r)) continue;
        m->made[r] += (made[r] / scale - m->made[r]) * scale;
        m->used[r] += (used[r] / scale - m->used[r]) * scale;
        double target = balance_price(r, m->made[r], m->used[r] + m->spent[r]);
        double price = m->prices[r] + (target - m->prices[r]) * close;
        m->prices[r] = price > 1 ? price : 1;
        if (!month) continue;
        if (full) memmove(&m->history[r][0], &m->history[r][1], sizeof(float) * (MARKET_HISTORY - 1));
        m->history[r][full ? MARKET_HISTORY - 1 : m->history_len] = (float)(js_round(m->prices[r] * 10) / 10);
    }
    if (month && !full) m->history_len++;
}

/* --- Forecast -------------------------------------------------------------------------- */

void forecast(const Game *g, Forecast *out, Game *scratch) {
    int f = g->player;
    double s = day_share(g);
    memcpy(scratch, g, sizeof *g);
    /* Purchases arrive before anyone works, so the day is forecast with them. */
    static Desk desk;
    static int own[MAP_MAX_TILES];
    int owned = owned_by(scratch, f, own);
    buying_desk(scratch, f, &desk, s, own, owned);
    deliver(scratch, &desk, false, s, true);
    round_robin(scratch, &desk, 1, true, buy_one, s);
    produce_of(scratch, f, &out->p, s, own, owned);
    total_stock(g, f, out->stock_now);
    double now[RES_COUNT] = {0}, after[RES_COUNT] = {0};
    for (int i = 0; i < world_size(&g->world); i++)
        if (g->world.tiles[i].owner == f)
            for (int r = 0; r < RES_COUNT; r++) now[r] += g->world.tiles[i].stock[r];
    for (int k = 0; k < out->p.site_count; k++) {
        for (int r = 0; r < RES_COUNT; r++) {
            if (RESOURCES[r].storable) after[r] += fmin(out->p.pools[k][r], STORAGE_CAP);
        }
    }
    /* A day's change, as a quarter's at that rate. */
    for (int r = 0; r < RES_COUNT; r++) {
        out->net[r] = RESOURCES[r].storable ? (int)js_round((after[r] - now[r]) / s) : 0;
        out->stock_after[r] = (int)floor(after[r] + 1e-6);
        out->made[r] = (int)js_round(out->p.produced[r] / s);
        out->used[r] = (int)js_round(out->p.consumed[r] / s);
        out->bought[r].amount = desk.ledger[r].amount / s;
        out->bought[r].credits = desk.ledger[r].credits / s;
    }
    out->power = 0;
    for (int k = 0; k < out->p.net_count; k++) out->power += (int)floor(out->p.nets[k].power / s + 1e-6);
    out->idle = imax(0, out->p.workers - out->p.employed);
}

/* --- Instant trades -------------------------------------------------------------------- */

/* Buying and selling at once, as many as asked at the moving price: goods
 * come from any store a trade depot reaches and go into the depots' stores. */
static int depot_sites(const Game *g, int f, Production *p, int sites[SITE_MAX]) {
    find_networks(g, f, p);
    bool reached[NET_MAX] = {false};
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner == f && finished(t) && BUILDINGS[t->building].trade_capacity && !t->paused && p->net_of[i] >= 0) reached[p->net_of[i]] = true;
    }
    for (int s = 0; s < p->site_count; s++)
        if (reached[p->site_net[s]]) sites[n++] = s;
    return n;
}

/* An instant trade: the unit moves the price first, then is paid for at
 * the new price, with haste's cost on top. A sale never pays more than a
 * purchase at the same price, so buying and selling back always loses. */
static int instant_price(const Game *g, Market *m, int r, bool buy) {
    nudge(m, r, buy ? 1 : -1, 1);
    int price = trade_price(m, r);
    if (buy) return (int)ceil(price * (1 + MARKET_HASTE));
    double tax = player_c(g)->member ? LAW_TAX_RATE[g->laws[LAW_TAX]] : 0;
    return (int)floor(price * (1 - MARKET_HASTE) * (1 - tax));
}

int trade_total(const Game *g, int r, int units, bool buy) {
    Market m = g->market;
    int total = 0;
    for (int k = 0; k < units; k++) total += instant_price(g, &m, r, buy);
    return total;
}

const char *can_trade(const Game *g, int r, int units, bool buy) {
    if (!res_traded(r)) return "Not traded";
    if (units <= 0) return "Nothing to trade";
    static Production p;
    static int sites[SITE_MAX];
    int f = g->player;
    int n = depot_sites(g, f, &p, sites);
    if (!n) return "Needs a working trade depot";
    if (buy) {
        double room = 0;
        for (int k = 0; k < n; k++) room += fmax(0, STORAGE_CAP - g->world.tiles[p.site_first[sites[k]]].stock[r]);
        if (room < units - EPS) return say("Room for only %d in your depots' stores", (int)floor(room + 1e-6));
        double cost = trade_total(g, r, units, true);
        if (wealth(player_c(g)) < cost - EPS) return say("Costs %d credits, you have %d", (int)ceil(cost - 1e-6), player_c(g)->credits);
        return NULL;
    }
    double held = 0;
    for (int i = 0; i < world_size(&g->world); i++) {
        int s = p.site_of[i];
        if (s < 0 || g->world.tiles[i].owner != f) continue;
        for (int k = 0; k < n; k++)
            if (sites[k] == s) held += g->world.tiles[i].stock[r];
    }
    if (held < units - EPS) return say("Your depots reach only %d", (int)floor(held + 1e-6));
    return NULL;
}

const char *do_trade(Game *g, int r, int units, bool buy) {
    const char *why = can_trade(g, r, units, buy);
    if (why) return why;
    static Production p;
    static int sites[SITE_MAX];
    int f = g->player;
    Faction *h = player(g);
    int n = depot_sites(g, f, &p, sites);
    /* Counted in the quarter's report with the orders' trades. */
    TradeLine *line = buy ? &g->ledger[f].bought[r] : &g->ledger[f].sold[r];
    for (int u = 0; u < units; u++) {
        if (buy) {
            /* Into the emptiest store first. */
            int best = -1;
            for (int k = 0; k < n; k++) {
                const Tile *t = &g->world.tiles[p.site_first[sites[k]]];
                if (t->stock[r] <= STORAGE_CAP - 1 + EPS && (best < 0 || t->stock[r] < g->world.tiles[best].stock[r])) best = p.site_first[sites[k]];
            }
            if (best < 0) break;
            g->world.tiles[best].stock[r] = snap(g->world.tiles[best].stock[r] + 1);
            int pay = instant_price(g, &g->market, r, true);
            earn(h, -pay);
            line->amount -= 1, line->credits -= pay;
        } else {
            /* From the fullest store first. */
            int best = -1;
            for (int i = 0; i < world_size(&g->world); i++) {
                int s = p.site_of[i];
                if (s < 0 || g->world.tiles[i].owner != f || g->world.tiles[i].stock[r] <= EPS) continue;
                bool ok = false;
                for (int k = 0; k < n; k++) ok |= sites[k] == s;
                if (ok && (best < 0 || g->world.tiles[i].stock[r] > g->world.tiles[best].stock[r])) best = i;
            }
            if (best < 0) break;
            double left = 1;
            /* A unit may be spread over several stores. */
            while (left > EPS && best >= 0) {
                double q = fmin(left, g->world.tiles[best].stock[r]);
                g->world.tiles[best].stock[r] = snap(g->world.tiles[best].stock[r] - q);
                left -= q;
                if (left <= EPS) break;
                best = -1;
                for (int i = 0; i < world_size(&g->world); i++) {
                    int s = p.site_of[i];
                    if (s < 0 || g->world.tiles[i].owner != f || g->world.tiles[i].stock[r] <= EPS) continue;
                    for (int k = 0; k < n; k++)
                        if (sites[k] == s) best = i;
                }
            }
            int get = instant_price(g, &g->market, r, false);
            earn(h, get);
            line->amount += 1, line->credits += get;
        }
    }
    return NULL;
}

/* --- The day's work ---------------------------------------------------------------------- */

static void blank_report(const Game *g, int f, SeasonReport *rep) {
    const Faction *h = &g->factions[f];
    memset(rep, 0, sizeof *rep);
    rep->turn = g->turn;
    rep->credits_before = rep->credits_after = h->credits;
    rep->finished_count = h->built_count;
    memcpy(rep->finished, h->built, sizeof h->built);
    rep->colonists.before = rep->colonists.after = h->population;
    rep->colonists.mood = h->mood;
}

static void reason(SeasonReport *rep, const char *fmt, ...) {
    if (rep->colonists.reason_count >= 4) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(rep->colonists.reasons[rep->colonists.reason_count++], 40, fmt, ap);
    va_end(ap);
}

/* The rest of a faction's day after the market's selling: leftovers are
 * stored at each site (up to the cap, the rest wasted), and the day goes
 * into the quarter's ledger. */
static void finish_day(Game *g, Production *p, const Desk *buying, const Desk *selling) {
    int f = p->faction;
    Faction *h = &g->factions[f];
    Ledger *l = &g->ledger[f];
    World *w = &g->world;
    for (int s = 0; s < p->site_count; s++) {
        Tile *t = &w->tiles[p->site_first[s]];
        for (int r = 0; r < RES_COUNT; r++) {
            double left = p->pools[s][r];
            if (left <= EPS || !RESOURCES[r].storable) continue;
            double kept = fmin(left, STORAGE_CAP);
            t->stock[r] = snap(kept);
            l->wasted[r] += left - kept;
        }
    }
    for (int r = 0; r < RES_COUNT; r++) {
        l->produced[r] += p->produced[r];
        l->consumed[r] += p->consumed[r];
        l->bought[r].amount += buying->ledger[r].amount;
        l->bought[r].credits += buying->ledger[r].credits;
        l->sold[r].amount += selling->ledger[r].amount;
        l->sold[r].credits += selling->ledger[r].credits;
    }
    l->food_needed += p->food_needed;
    l->food_eaten += p->food_eaten;
    l->pollution += p->pollution;
    l->days++;
    h->month_needed += p->food_needed;
    h->month_eaten += p->food_eaten;
    h->month_pollution += p->pollution;
    h->month_days++;
    /* What the other houses know of its hands, for deals. */
    h->idle = imax(0, p->workers - p->employed);
    h->hungry = p->ration_eaten < p->ration_needed - EPS;
    h->short_handed = false;
    for (int s = 0; s < p->stop_count; s++) h->short_handed |= strstr(p->stops[s].reason, "crew") != NULL;
}

/* The houses with a colony: yours first (the Weave keeps none). */
static int colony_factions(const Game *g, int *fids) {
    int nd = 0;
    if (!weave_campaign(g) && !g->factions[g->player].gone) fids[nd++] = g->player;
    for (int f = 0; f < g->faction_count; f++) {
        if (f != g->player && g->factions[f].used && !g->factions[f].gone) fids[nd++] = f;
    }
    return nd;
}

/* Every house's day on the one market: buy orders are filled (the houses
 * taking turns, a lot at a time), every house works, sell orders are
 * filled, then each house stores its leftovers. Last, prices drift toward
 * the balance set by what the houses made and used. */
void economy_day(Game *g) {
    int fids[FACTION_MAX];
    int nd = colony_factions(g, fids);
    if (!nd) return;
    /* Wars drive up demand for alloy and parts. */
    memset(g->market.spent, 0, sizeof g->market.spent);
    bool war = false;
    for (int k = 0; k < WAR_MAX && !weave_campaign(g); k++) war |= g->wars[k].on;
    if (war) {
        g->market.spent[RES_ALLOY] += (int)js_round(RESOURCES[RES_ALLOY].volume * WAR_DEMAND);
        g->market.spent[RES_PARTS] += (int)js_round(RESOURCES[RES_PARTS].volume * WAR_DEMAND);
    }
    double s = day_share(g);
    Desk *buying = calloc(nd, sizeof(Desk));
    Desk *selling = calloc(nd, sizeof(Desk));
    Production *work = malloc(sizeof(Production) * nd);
    static int own[FACTION_MAX][MAP_MAX_TILES];
    int owned[FACTION_MAX] = {0}, slot[FACTION_MAX];
    for (int f = 0; f < FACTION_MAX; f++) slot[f] = -1;
    for (int k = 0; k < nd; k++) slot[fids[k]] = k;
    for (int i = 0; i < world_size(&g->world); i++) {
        int o = g->world.tiles[i].owner;
        if (o >= 0 && o < FACTION_MAX && slot[o] >= 0) own[slot[o]][owned[slot[o]]++] = i;
    }
    for (int k = 0; k < nd; k++) buying_desk(g, fids[k], &buying[k], s, own[k], owned[k]);
    bool contracts = fids[0] == g->player;
    if (contracts) deliver(g, &buying[0], false, s, false);
    round_robin(g, buying, nd, true, buy_one, s);
    for (int k = 0; k < nd; k++) {
        int f = fids[k];
        Production *p = &work[k];
        produce_of(g, f, p, s, own[k], owned[k]);
        for (int o = 0; o < owned[k]; o++) memset(g->world.tiles[own[k][o]].stock, 0, sizeof g->world.tiles[0].stock);
        /* What the depots already moved today, buying, they can't move again. */
        Desk *d = &selling[k];
        d->f = f;
        d->p = p;
        for (int j = 0; j < p->depot_count; j++) {
            int tile = p->depots[j].tile;
            double used = 0;
            for (int b = 0; b < buying[k].dock_count; b++) {
                if (buying[k].docks[b].tile != tile) continue;
                Recipe rc;
                recipe_at(g, tile, &rc);
                used = rc.trade_capacity * s - buying[k].docks[b].capacity;
            }
            d->docks[d->dock_count].tile = tile;
            d->docks[d->dock_count].capacity = fmax(0, p->depots[j].capacity - used);
            d->dock_count++;
        }
        for (int r = 0; r < RES_COUNT; r++) {
            if (!res_traded(r)) continue;
            for (int n = 0; n < p->net_count; n++) d->held[r] += net_total(p, n, r);
        }
    }
    if (contracts) deliver(g, &selling[0], true, s, false);
    round_robin(g, selling, nd, false, sell_one, s);
    double made[RES_COUNT] = {0}, used[RES_COUNT] = {0};
    for (int k = 0; k < nd; k++) {
        for (int r = 0; r < RES_COUNT; r++) {
            made[r] += work[k].produced[r];
            used[r] += work[k].consumed[r];
        }
        finish_day(g, &work[k], &buying[k], &selling[k]);
    }
    drift_prices(g, made, used, s);
    free(buying);
    free(selling);
    free(work);
}

/* What the report says of a house's colony: its quarter's ledger, and how things stand today. */
static void colony_report(Game *g, int f, SeasonReport *rep) {
    static Production p;
    Ledger *l = &g->ledger[f];
    for (int r = 0; r < RES_COUNT; r++) {
        rep->produced[r] = whole(l->produced[r]);
        rep->consumed[r] = whole(l->consumed[r]);
        rep->wasted[r] = whole(l->wasted[r]);
        rep->bought[r] = l->bought[r];
        rep->sold[r] = l->sold[r];
    }
    rep->pollution = whole(l->pollution);
    /* How things stand today: what has stopped, how full the roads are. */
    produce(g, f, &p, day_share(g));
    for (int s = 0; s < p.stop_count && rep->stopped_count < REPORT_STOPS; s++) rep->stopped[rep->stopped_count++] = p.stops[s];
    for (int n = 0; n < p.net_count && rep->freight_count < REPORT_FREIGHT; n++) {
        if (!p.nets[n].roads) continue;
        rep->freight[rep->freight_count].roads = p.nets[n].roads;
        rep->freight[rep->freight_count].used = (int)js_round(p.nets[n].freight_used / p.scale);
        rep->freight[rep->freight_count].capacity = (int)js_round(p.nets[n].capacity / p.scale);
        rep->freight_count++;
    }
    rep->colonists.food_needed = (int)ceil(l->food_needed - 1e-6);
    rep->colonists.food_eaten = whole(l->food_eaten);
    rep->colonists.workers = p.workers;
    rep->colonists.employed = p.employed;
    rep->colonists.striking = p.striking;
    rep->colonists.after = g->factions[f].population;
    rep->colonists.mood = g->factions[f].mood;
}

/* A house's colony moves, from how well it ate over the time gone by, `share`
 * of a quarter: its mood drifts toward what its lot deserves (halfway in a
 * quarter), the hungry and the unhappy leave, a fed and content colony with
 * homes to spare grows, and now and then survivors of the lost expedition
 * arrive. Over a quarter it is what the turn-based game did at a season's
 * end; a month is a third of it, with chance deciding the fractions. */
static void colony_moves(Game *g, int f, double needed, double eaten, double share, SeasonReport *rep) {
    static Production p;
    Faction *h = &g->factions[f];
    if (rep) rep->colonists.reason_count = 0;
    produce(g, f, &p, day_share(g));
    int pop = h->population;
    int homes = housing(g, f);
    double shortfall = needed - eaten > 0.5 * share ? needed - eaten : 0;
    int target = COL_MOOD_BASE;
    if (needed > 0 && shortfall > 0) {
        int hit = (int)js_round(COL_MOOD_HUNGRY * shortfall / needed);
        target -= hit;
        if (rep) reason(rep, "hungry " MINUS "%d", hit);
    } else {
        target += COL_MOOD_FED;
        if (rep) reason(rep, "well fed +%d", COL_MOOD_FED);
    }
    if (pop > homes) {
        target -= COL_MOOD_CROWDED;
        if (rep) reason(rep, "crowded " MINUS "%d", COL_MOOD_CROWDED);
    }
    if (pop > 0 && (double)(p.colonist_workers - imax(0, p.employed)) / pop > COL_IDLE_SHARE) {
        target -= COL_MOOD_IDLE;
        if (rep) reason(rep, "not enough work " MINUS "%d", COL_MOOD_IDLE);
    }
    int fear = f == g->player ? touched_mood(g) : 0;
    if (fear) {
        target -= fear;
        if (rep) reason(rep, "fear of the Touched " MINUS "%d", fear);
    }
    /* Your colonists fear for their own while your house is at war. */
    if (f == g->player && !weave_campaign(g) && wars_of(g, f)) {
        target += WAR_MOOD;
        if (rep) reason(rep, "at war " MINUS "%d", -WAR_MOOD);
    }
    HouseEffects fx;
    house_effects(g, f, &fx);
    if (fx.mood) {
        const Person *lead = head_of(g, f);
        target += fx.mood;
        if (rep) reason(rep, "%s's manner %s%d", lead ? lead->name : "The head", fx.mood > 0 ? "+" : MINUS, abs(fx.mood));
    }
    int mood;
    if (share >= 1) mood = (int)js_round(h->mood + (target - h->mood) / 2.0);
    else {
        int gap = target - h->mood, step = (int)js_round(gap * (1 - pow(0.5, share)));
        if (!step && gap) step = gap > 0 ? 1 : -1;
        mood = h->mood + step;
    }
    h->mood = imin(100, imax(0, mood));

    int left = 0;
    if (shortfall > 0) left += (int)ceil(shortfall / COL_FOOD_EACH * COL_STARVE_LOSS);
    if (h->mood < COL_LEAVE_MOOD && (share >= 1 || game_rand(g) < share)) left += 1;
    left = imin(left, pop);
    /* A month short of food holds births back for a quarter, as a hungry quarter did. */
    h->fed_months = shortfall > 0 ? 0 : (int8_t)imin(COL_FED_MONTHS, h->fed_months + 1);
    int born = 0;
    if (shortfall == 0 && (share >= 1 || h->fed_months >= COL_FED_MONTHS) && h->mood >= COL_GROWTH_MOOD && pop > 0 && pop < homes) {
        double x = fmax(1, pop * COL_GROWTH_RATE) * share;
        born = (int)floor(x + 1e-9);
        if (share < 1 && game_rand(g) < x - born) born++;
        born = imin(homes - pop, born);
    }
    int arrived = game_rand(g) < COL_POD_CHANCE * share ? COL_POD_SIZE : 0;
    h->population = pop - left + born + arrived;
    if (!rep) return;
    rep->colonists.born += born;
    rep->colonists.arrived += arrived;
    rep->colonists.left += left;
    rep->colonists.after = h->population;
    rep->colonists.mood = h->mood;
}

/* The Weave campaign's quarter for every house: its ledger becomes its report, and its colony moves. */
static void colonies_quarter(Game *g, SeasonReport *reports) {
    int fids[FACTION_MAX];
    int nd = colony_factions(g, fids);
    for (int k = 0; k < nd; k++) {
        int f = fids[k];
        Faction *h = &g->factions[f];
        Ledger *l = &g->ledger[f];
        colony_report(g, f, &reports[k]);
        colony_moves(g, f, l->food_needed, l->food_eaten, 1, &reports[k]);
        h->pollution += reports[k].pollution;
        h->last_pollution = reports[k].pollution;
        memset(l, 0, sizeof *l);
    }
}

/* A house's month: its colony moves on what it ate (yours into the quarter's report). */
static void colony_month(Game *g, int f) {
    Faction *h = &g->factions[f];
    if (h->month_days) colony_moves(g, f, h->month_needed, h->month_eaten, h->month_days / QUARTER_DAYS, f == g->player ? &g->draft : NULL);
    h->pollution += whole(h->month_pollution);
    h->smoke += h->month_pollution;
    h->month_needed = h->month_eaten = h->month_pollution = 0;
    h->month_days = 0;
}

void newcomer_season(Game *g) {
    for (int f = 0; f < g->faction_count; f++)
        if (f != g->player && g->factions[f].used && !g->factions[f].gone) ai_moves(g, f);
    SeasonReport *reports = calloc(FACTION_MAX, sizeof(SeasonReport));
    int k = 0;
    for (int f = 0; f < g->faction_count; f++)
        if (f != g->player && g->factions[f].used && !g->factions[f].gone) blank_report(g, f, &reports[k++]);
    memset(g->market.spent, 0, sizeof g->market.spent);
    colonies_quarter(g, reports);
    for (int f = 0; f < g->faction_count; f++) g->factions[f].built_count = 0;
    free(reports);
}

/* The news written as the quarter went by heads its report, with your colony's
 * comings and goings, your contracts' settlements and the influence gained;
 * the next quarter's draft starts empty. */
static void take_draft(Game *g, SeasonReport *rep) {
    SeasonReport *d = &g->draft;
#define TAKE(list, count)                                                           \
    for (int i = 0; i < d->count && rep->count < REPORT_NEWS; i++) memcpy(rep->list[rep->count++], d->list[i], NEWS_LEN);
    TAKE(family, family_count)
    TAKE(politics, politics_count)
    TAKE(war, war_count)
    TAKE(clans, clans_count)
    TAKE(weave, weave_count)
#undef TAKE
    rep->new_offers += d->new_offers;
    rep->influence += d->influence;
    for (int i = 0; i < d->contract_count && rep->contract_count < CONTRACT_MAX; i++) rep->contracts[rep->contract_count++] = d->contracts[i];
    rep->credits_before = d->credits_before;
    rep->colonists.before = d->colonists.before;
    rep->colonists.born = d->colonists.born;
    rep->colonists.arrived = d->colonists.arrived;
    rep->colonists.left = d->colonists.left;
    rep->colonists.reason_count = d->colonists.reason_count;
    memcpy(rep->colonists.reasons, d->colonists.reasons, sizeof d->colonists.reasons);
    memset(d, 0, sizeof *d);
    d->credits_before = player(g)->credits;
    d->colonists.before = player(g)->population;
}

/* Every three months, a report of the quarter: only a summary now, as what
 * it tells of came on days of its own. */
static void quarter_report(Game *g) {
    SeasonReport *rep = calloc(1, sizeof *rep);
    blank_report(g, g->player, rep);
    if (!player_c(g)->gone) colony_report(g, g->player, rep);
    take_draft(g, rep);
    for (int r = 0; r < RES_COUNT; r++) {
        rep->price[r] = trade_price(&g->market, r);
        rep->price_change[r] = rep->price[r] - g->market.quarter_price[r];
        g->market.quarter_price[r] = rep->price[r];
    }
    rep->credits_after = player(g)->credits;
    g->turn += 1;
    for (int f = 0; f < g->faction_count; f++) {
        g->factions[f].built_count = 0;
        memset(&g->ledger[f], 0, sizeof g->ledger[f]);
    }
    g->report = *rep;
    g->has_report = true;
    fog_look(g);
    free(rep);
}

/* A contract settles every quarter from the day it was taken: its shortfall is paid for, and the house remembers. */
static void settle_contract(Game *g, Contract *c, SeasonReport *rep) {
    Faction *h = player(g);
    ContractLine line = {.id = c->id, .house = c->house, .supply = c->supply, .res = c->res};
    line.due = (int16_t)whole(c->due_q);
    line.moved = (int16_t)whole(c->moved_q);
    line.credits = whole(c->credits_q);
    double short_ = c->due_q - c->moved_q;
    if (short_ > 0.5) {
        line.penalty = imin(h->credits, (int)ceil(short_ * c->price * CONTRACT_SHORT_PENALTY - 1e-6));
        h->credits -= line.penalty;
        shift_opinion(g, c->house, g->player, CONTRACT_OPINION_SHORT);
    } else {
        shift_opinion(g, c->house, g->player, CONTRACT_OPINION_KEPT);
    }
    if (--c->left <= 0) {
        line.completed = true;
        shift_opinion(g, c->house, g->player, CONTRACT_OPINION_COMPLETED);
    }
    c->due_q = c->moved_q = c->credits_q = 0;
    if (rep->contract_count < CONTRACT_MAX) rep->contracts[rep->contract_count++] = line;
}

/* Whether something that comes once a quarter, counted from `since`, comes today. */
static bool quarter_from(const Game *g, int since) { return g->day > since && (g->day - since) % QUARTER_CYCLE == 0; }

/* What once came all at once at a season's end, each on a day of its own:
 * - each house's colony at the end of every month;
 * - each house's court, troops' pay and quarter with the council every 91 days on its own day (yours with your robots' wear);
 * - each agreement, war and contract every 91 days from the day it began;
 * - each Vael clan every 91 days on its own day;
 * - the Weave on the 21st of March, June, September and December (its own turn in March), and the mystery after it. */
static void seasons_day(Game *g) {
    SeasonReport *rep = &g->draft;
    bool month_end = date_of(g->day + 1).mday == 1;
    int cycle = g->day % QUARTER_CYCLE;
    for (int f = 0; f < g->faction_count && !g->over; f++) {
        Faction *h = &g->factions[f];
        if (!h->used) continue;
        if (h->gone) {
            if (cycle == h->think_day) court_house(g, f, rep);
            continue;
        }
        if (month_end) colony_month(g, f);
        if (cycle != h->think_day) continue;
        pay_units(g, f, f == g->player ? rep : NULL);
        court_house(g, f, rep);
        politics_house(g, f, rep);
        kin_warm(g, f);
        if (f == g->player && h->head >= 0) robot_season(g, rep);
    }
    if (g->over) return;
    for (int k = 0; k < DEAL_MAX; k++) deal_day(g, &g->deals[k], g->deals[k].on && quarter_from(g, g->deals[k].since), rep);
    for (int k = 0; k < WAR_MAX && !g->over; k++)
        if (g->wars[k].on && quarter_from(g, g->wars[k].since)) war_quarter(g, &g->wars[k], rep);
    bool settled = false;
    for (int k = 0; k < g->contract_count; k++)
        if (quarter_from(g, g->contracts[k].since)) settle_contract(g, &g->contracts[k], rep), settled = true;
    if (settled) end_contracts(g);
    for (int c = 0; c < g->clan_count && !g->over; c++)
        if (cycle == (CLAN_DAY + c * CLAN_DAY_SPREAD) % QUARTER_CYCLE) clan_quarter(g, c, rep);
    if (date_of(g->day + 1).mday == 1) refresh_seekers(g);
    Date d = date_of(g->day);
    if (d.mday == WEAVE_SEASON_MDAY && d.month % 3 == 2 && !g->over) {
        for (int f = 0; f < g->faction_count; f++) {
            Faction *h = &g->factions[f];
            h->last_pollution = whole(h->smoke);
            h->smoke = 0;
        }
        weave_season(g, rep);
        mystery_season(g, rep);
    }
}

/* What falls on its own day: deaths, births and birthdays as they come; offers and cards; the council on its date. */
static void people_day(Game *g) {
    if (weave_campaign(g)) {
        newcomer_families_day(g);
        return;
    }
    for (int f = 0; f < g->faction_count && !g->over; f++) {
        if (!g->factions[f].used || g->factions[f].gone) continue;
        if (f == g->player) family_day(g, &g->draft);
        else rival_family_day(g, f);
    }
    if (g->over) return;
    clan_families_day(g, &g->draft);
    court_day(g, &g->draft);
    /* Offers and cards come on any day. */
    g->draft.new_offers += refresh_offers(g);
    roll_random_event(g);
    council_day(g, &g->draft);
}

bool advance_day(Game *g) {
    if (g->over) return false;
    /* Work finished today is in use today. */
    work_day(g);
    units_day(g);
    economy_day(g);
    people_day(g);
    if (!weave_campaign(g) && !g->over) {
        houses_day(g, &g->draft);
        seasons_day(g);
    }
    g->day++;
    Date d = date_of(g->day);
    if (d.mday != 1 || d.month % 3) return false;
    if (weave_campaign(g)) weave_quarter(g);
    else quarter_report(g);
    return true;
}

void end_turn(Game *g) {
    int turn = g->turn;
    while (!g->over && (g->turn == turn || (weave_campaign(g) && g->turn % 4)))
        if (!advance_day(g) && g->over) break;
}
