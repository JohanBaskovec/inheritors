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

/* --- Networks and sites ----------------------------------------------------------- */

static int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

void find_networks(const Game *g, int f, Production *p) {
    const World *w = &g->world;
    int n = world_size(w);
    static int stack[MAP_MAX_TILES], buildings[MAP_MAX_TILES];
    memset(p->net_of, 0xff, sizeof(int16_t) * n);
    memset(p->site_of, 0xff, sizeof(int16_t) * n);
    memset(p->pools, 0, sizeof p->pools);
    p->net_count = 0;
    p->site_count = 0;
    for (int start = 0; start < n; start++) {
        const Tile *st = &w->tiles[start];
        if (!st->building || st->owner != f || p->net_of[start] >= 0) continue;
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
                if (p->net_of[nb[j]] < 0 && u->owner == f && (u->building || u->road)) {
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

/* --- Goods inside a network during a season ------------------------------------------ */

int net_total(const Production *p, int k, int r) {
    if (r == RES_POWER) return p->nets[k].power;
    int sum = 0;
    for (int s = p->nets[k].first_site; s < p->nets[k].first_site + p->nets[k].site_count; s++) sum += p->pools[s][r];
    return sum;
}

static int remote(const Production *p, int site, int r) {
    return net_total(p, p->site_net[site], r) - p->pools[site][r];
}

static int freight_left(const Production *p, int k) { return p->nets[k].capacity - p->nets[k].freight_used; }

/* How many of a good a building at `site` can get right now, counting freight. */
static int reachable(const Production *p, int site, int r) {
    return p->pools[site][r] + imin(remote(p, site, r), freight_left(p, p->site_net[site]));
}

/* Why these inputs can't be met at a site; false if they can. */
static bool cannot_supply(const Production *p, int site, const int *inputs, char *why, size_t n) {
    const Net *net = &p->nets[p->site_net[site]];
    int freight = 0, first_remote = -1;
    for (int r = 0; r < RES_COUNT; r++) {
        int need = inputs[r];
        if (!need) continue;
        if (r == RES_POWER) {
            if (need > net->power) {
                snprintf(why, n, "needs %d power, has %d", need, net->power);
                return true;
            }
            continue;
        }
        int local = p->pools[site][r];
        int all = local + remote(p, site, r);
        if (need > all) {
            snprintf(why, n, "needs %d %s, has %d", need, RESOURCES[r].lower, all);
            return true;
        }
        if (need > local) {
            freight += need - local;
            if (first_remote < 0) first_remote = r;
        }
    }
    if (first_remote >= 0 && freight > freight_left(p, p->site_net[site])) {
        snprintf(why, n, "needs %d %s, roads full (%d on site)", inputs[first_remote], RESOURCES[first_remote].lower,
                 p->pools[site][first_remote]);
        return true;
    }
    return false;
}

/* Takes goods for a site: its own first, then other sites by road. */
static void take(Production *p, int site, int r, int n) {
    Net *net = &p->nets[p->site_net[site]];
    if (r == RES_POWER) {
        net->power -= n;
        return;
    }
    int local = imin(p->pools[site][r], n);
    p->pools[site][r] -= local;
    int rest = n - local;
    net->freight_used += rest;
    for (int s = net->first_site; s < net->first_site + net->site_count && rest > 0; s++) {
        if (s == site) continue;
        int t = imin(p->pools[s][r], rest);
        p->pools[s][r] -= t;
        rest -= t;
    }
}

static void put(Production *p, int site, int r, int n) {
    if (!n) return;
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

void produce(const Game *g, int f, Production *p) {
    const World *w = &g->world;
    const Faction *h = &g->factions[f];
    int n = world_size(w);
    static int order[MAP_MAX_TILES];
    p->faction = f;
    find_networks(g, f, p);
    memset(p->state, 0, (size_t)n);
    memset(p->stop_of, 0xff, sizeof(int16_t) * n);
    p->stop_count = 0;
    p->depot_count = 0;
    memset(p->produced, 0, sizeof p->produced);
    memset(p->consumed, 0, sizeof p->consumed);
    p->pollution = 0;
    int count = 0;
    for (int i = 0; i < n; i++) {
        const Tile *t = &w->tiles[i];
        if (t->owner != f) continue;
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
     * takes nothing, and what it would have used goes to the next. */
    sort_game = g;
    qsort(order, count, sizeof(int), by_priority);
    char why[REPORT_REASON];
    for (int k = 0; k < count; k++) {
        int i = order[k];
        const Tile *t = &w->tiles[i];
        if (t->paused) {
            p->state[i] = ST_PAUSED;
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
        int site = p->site_of[i];
        Net *net = &p->nets[p->site_net[site]];
        if (cannot_supply(p, site, rc.inputs, why, sizeof why)) {
            stop(p, g, i, why);
            continue;
        }
        p->employed += rc.crew;
        for (int r = 0; r < RES_COUNT; r++) {
            if (rc.inputs[r]) {
                take(p, site, r, rc.inputs[r]);
                net->used[r] += rc.inputs[r];
                if (!def->trade_capacity) p->consumed[r] += rc.inputs[r];
            }
            if (def->trade_capacity) continue;
            put(p, site, r, rc.outputs[r]);
            p->produced[r] += rc.outputs[r];
            net->made[r] += rc.outputs[r];
        }
        p->pollution += rc.pollution;
        p->state[i] = ST_RUNNING;
        /* Depots trade later in the season, with what is left. */
        if (def->trade_capacity && p->depot_count < DEPOT_MAX) {
            p->depots[p->depot_count].tile = i;
            p->depots[p->depot_count].capacity = rc.trade_capacity;
            p->depot_count++;
        }
    }

    /* 2. Colonists eat from wherever food is, fullest store first. They walk: no freight. */
    p->food_needed = (int)ceil(h->population * COL_FOOD_EACH);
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
    for (int k = 0; k < p->site_count && p->food_eaten < p->food_needed; k++) {
        int *pool = &p->pools[sites[k]][RES_FOOD];
        int bite = imin(*pool, p->food_needed - p->food_eaten);
        if (bite > 0) {
            *pool -= bite;
            p->food_eaten += bite;
        }
    }
    p->consumed[RES_FOOD] += p->food_eaten;
}

int spare_near(const Game *g, const Production *p, int index, int r) {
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
    int sum = 0;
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

/* One unit traded: a sale pushes the price down, a purchase up. */
static void nudge(Market *m, int r, int dir) {
    double p = m->prices[r] * (1 + dir * MARKET_IMPACT / RESOURCES[r].volume);
    m->prices[r] = p > 1 ? p : 1;
}

double balance_price(int r, int made, int used) {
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
        nudge(&m, r, -1);
        (*sold)++;
    }
    *after = trade_price(&m, r);
}

/* A faction at the market for one half of the season. */
typedef struct {
    int f;
    int dock_count;
    struct {
        int tile, capacity;
    } docks[DEPOT_MAX];
    /* Selling: its networks after the season's work. */
    Production *p;
    int held[RES_COUNT];
    int count[RES_COUNT];
    TradeLine ledger[RES_COUNT];
} Desk;

/* A faction's depots at the start of the season: every one built and not paused. */
static void buying_desk(const Game *g, int f, Desk *d) {
    memset(d, 0, sizeof *d);
    d->f = f;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner != f) continue;
        for (int r = 0; r < RES_COUNT; r++) d->held[r] += t->stock[r];
        if (t->building && BUILDINGS[t->building].trade_capacity && !t->paused && d->dock_count < DEPOT_MAX) {
            Recipe rc;
            recipe_at(g, i, &rc);
            d->docks[d->dock_count].tile = i;
            d->docks[d->dock_count].capacity = rc.trade_capacity;
            d->dock_count++;
        }
    }
}

/* Puts goods bought into the depots; returns how many fit. */
static int receive(Game *g, Desk *d, int r, int n) {
    int moved = 0;
    for (int k = 0; k < d->dock_count; k++) {
        int q = imin(n - moved, d->docks[k].capacity);
        if (q <= 0) continue;
        g->world.tiles[d->docks[k].tile].stock[r] += q;
        d->docks[k].capacity -= q;
        moved += q;
    }
    d->held[r] += moved;
    return moved;
}

/* Takes goods out through depots that can reach them; returns how many. */
static int ship(Desk *d, int r, int n) {
    int moved = 0;
    for (int k = 0; k < d->dock_count; k++) {
        int site = d->p->site_of[d->docks[k].tile];
        int q = imin(imin(n - moved, d->docks[k].capacity), reachable(d->p, site, r));
        if (q <= 0) continue;
        take(d->p, site, r, q);
        d->docks[k].capacity -= q;
        moved += q;
    }
    d->held[r] -= moved;
    return moved;
}

static void record(Desk *d, int r, int amount, int credits) {
    d->ledger[r].amount += amount;
    d->ledger[r].credits += credits;
}

typedef bool (*TradeOne)(Game *g, Desk *d, int r, const OrderSide *o);

static bool buy_one(Game *g, Desk *d, int r, const OrderSide *o) {
    int market = trade_price(&g->market, r);
    if (market > o->limit || d->held[r] >= o->stock) return false;
    Faction *h = &g->factions[d->f];
    int pay = buy_price(g, d->f, market);
    if (h->credits < pay || !receive(g, d, r, 1)) return false;
    h->credits -= pay;
    record(d, r, -1, -pay);
    nudge(&g->market, r, 1);
    return true;
}

static bool sell_one(Game *g, Desk *d, int r, const OrderSide *o) {
    int market = trade_price(&g->market, r);
    if (market < o->limit || d->held[r] <= o->stock) return false;
    if (!ship(d, r, 1)) return false;
    int get = sell_price(g, d->f, market);
    g->factions[d->f].credits += get;
    record(d, r, 1, get);
    nudge(&g->market, r, -1);
    return true;
}

/* Your contracts of one kind through your depots: purchases arrive with the
 * market's buying, before anyone works; deliveries go out before the
 * market's selling. Without a report (the forecast), only goods and credits move. */
static void deliver(Game *g, Desk *d, bool supply, SeasonReport *rep) {
    Faction *h = &g->factions[d->f];
    for (int k = 0; k < g->contract_count; k++) {
        Contract *c = &g->contracts[k];
        if (c->supply != supply) continue;
        ContractLine line = {.id = c->id, .house = c->house, .supply = c->supply, .res = c->res, .due = c->amount};
        if (supply) {
            line.moved = (int16_t)ship(d, c->res, c->amount);
            line.credits = line.moved * c->price;
        } else {
            line.moved = (int16_t)receive(g, d, c->res, imin(c->amount, h->credits / c->price));
            line.credits = -line.moved * c->price;
        }
        h->credits += line.credits;
        /* The forecast counts purchases with what the market brings in. */
        if (!rep) {
            record(d, c->res, supply ? line.moved : -line.moved, line.credits);
            continue;
        }
        int short_ = c->amount - line.moved;
        if (short_ > 0) {
            line.penalty = imin(h->credits, (int)ceil(short_ * c->price * CONTRACT_SHORT_PENALTY));
            h->credits -= line.penalty;
            shift_opinion(g, c->house, d->f, CONTRACT_OPINION_SHORT);
        } else {
            shift_opinion(g, c->house, d->f, CONTRACT_OPINION_KEPT);
        }
        if (--c->left <= 0) {
            line.completed = true;
            shift_opinion(g, c->house, d->f, CONTRACT_OPINION_COMPLETED);
        }
        if (rep->contract_count < CONTRACT_MAX) rep->contracts[rep->contract_count++] = line;
    }
}

static const OrderSide *side_of(const Game *g, int f, int r, bool buy) {
    const MarketOrder *o = &g->factions[f].orders[r];
    const OrderSide *s = buy ? &o->buy : &o->sell;
    return s->on ? s : NULL;
}

/* The factions take turns, one unit of one good each, starting with a
 * different faction each season, so nobody gets better prices for going first. */
static void round_robin(Game *g, Desk *desks, int nd, bool buy, TradeOne one) {
    if (!nd) return;
    int start = g->turn % nd;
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
                if ((o->per_season && d->count[r] >= o->per_season) || !one(g, d, r, o)) {
                    open[k][r] = false;
                    continue;
                }
                d->count[r]++;
                moved = true;
            }
        }
    }
}

static void settle_prices(Market *m, const int *made, const int *used) {
    bool full = m->history_len == MARKET_HISTORY;
    for (int r = 0; r < RES_COUNT; r++) {
        if (!res_traded(r)) continue;
        int use = used[r] + m->spent[r];
        double target = balance_price(r, made[r], use);
        double price = m->prices[r] + (target - m->prices[r]) * MARKET_SMOOTHING;
        m->prices[r] = price > 1 ? price : 1;
        if (full) memmove(&m->history[r][0], &m->history[r][1], sizeof(float) * (MARKET_HISTORY - 1));
        m->history[r][full ? MARKET_HISTORY - 1 : m->history_len] = (float)(js_round(m->prices[r] * 10) / 10);
        m->made[r] = made[r];
        m->used[r] = use;
    }
    if (!full) m->history_len++;
    memset(m->spent, 0, sizeof m->spent);
}

/* --- Forecast -------------------------------------------------------------------------- */

void forecast(const Game *g, Forecast *out, Game *scratch) {
    int f = g->player;
    memcpy(scratch, g, sizeof *g);
    /* Purchases arrive before anyone works, so the season is forecast with them. */
    static Desk desk;
    buying_desk(scratch, f, &desk);
    deliver(scratch, &desk, false, NULL);
    round_robin(scratch, &desk, 1, true, buy_one);
    produce(scratch, f, &out->p);
    total_stock(g, f, out->stock_now);
    memset(out->stock_after, 0, sizeof out->stock_after);
    for (int s = 0; s < out->p.site_count; s++) {
        for (int r = 0; r < RES_COUNT; r++) {
            if (RESOURCES[r].storable) out->stock_after[r] += imin(out->p.pools[s][r], STORAGE_CAP);
        }
    }
    for (int r = 0; r < RES_COUNT; r++) {
        out->net[r] = RESOURCES[r].storable ? out->stock_after[r] - out->stock_now[r] : 0;
        out->bought[r] = desk.ledger[r];
    }
    out->idle = imax(0, out->p.workers - out->p.employed);
}

/* --- The season -------------------------------------------------------------------------- */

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

/* The rest of a faction's season after the market's selling: leftovers are
 * stored at each site, then the population moves. */
static void finish_season(Game *g, Production *p, SeasonReport *rep) {
    int f = p->faction;
    Faction *h = &g->factions[f];
    World *w = &g->world;
    /* 5. Each site keeps its leftovers on its first building, up to the storage cap. */
    for (int s = 0; s < p->site_count; s++) {
        Tile *t = &w->tiles[p->site_first[s]];
        for (int r = 0; r < RES_COUNT; r++) {
            int left = p->pools[s][r];
            if (left <= 0 || !RESOURCES[r].storable) continue;
            int kept = imin(left, STORAGE_CAP);
            t->stock[r] = kept;
            rep->wasted[r] += left - kept;
        }
    }
    for (int k = 0; k < p->net_count && rep->freight_count < REPORT_FREIGHT; k++) {
        if (!p->nets[k].roads) continue;
        rep->freight[rep->freight_count].roads = p->nets[k].roads;
        rep->freight[rep->freight_count].used = p->nets[k].freight_used;
        rep->freight[rep->freight_count].capacity = p->nets[k].capacity;
        rep->freight_count++;
    }

    /* 6. Population: mood, births, departures and survivor pods. */
    int pop = h->population;
    int homes = housing(g, f);
    int shortfall = p->food_needed - p->food_eaten;
    int target = COL_MOOD_BASE;
    if (p->food_needed > 0 && shortfall > 0) {
        int hit = (int)js_round((double)COL_MOOD_HUNGRY * shortfall / p->food_needed);
        target -= hit;
        reason(rep, "hungry " MINUS "%d", hit);
    } else {
        target += COL_MOOD_FED;
        reason(rep, "well fed +%d", COL_MOOD_FED);
    }
    if (pop > homes) {
        target -= COL_MOOD_CROWDED;
        reason(rep, "crowded " MINUS "%d", COL_MOOD_CROWDED);
    }
    if (pop > 0 && (double)(p->colonist_workers - imax(0, p->employed)) / pop > COL_IDLE_SHARE) {
        target -= COL_MOOD_IDLE;
        reason(rep, "not enough work " MINUS "%d", COL_MOOD_IDLE);
    }
    int fear = f == g->player ? touched_mood(g) : 0;
    if (fear) {
        target -= fear;
        reason(rep, "fear of the Touched " MINUS "%d", fear);
    }
    HouseEffects fx;
    house_effects(g, f, &fx);
    if (fx.mood) {
        const Person *lead = head_of(g, f);
        target += fx.mood;
        reason(rep, "%s's manner %s%d", lead ? lead->name : "The head", fx.mood > 0 ? "+" : MINUS, abs(fx.mood));
    }
    int mood = (int)js_round(h->mood + (target - h->mood) / 2.0);
    h->mood = imin(100, imax(0, mood));

    int left = 0;
    if (shortfall > 0) left += (int)ceil(shortfall / COL_FOOD_EACH * COL_STARVE_LOSS);
    if (h->mood < COL_LEAVE_MOOD) left += 1;
    left = imin(left, pop);
    int born = 0;
    if (shortfall == 0 && h->mood >= COL_GROWTH_MOOD && pop > 0 && pop < homes) {
        born = imin(homes - pop, imax(1, (int)floor(pop * COL_GROWTH_RATE)));
    }
    int arrived = game_rand(g) < COL_POD_CHANCE ? COL_POD_SIZE : 0;
    h->population = pop - left + born + arrived;
    rep->colonists.after = h->population;
    rep->colonists.born = born;
    rep->colonists.arrived = arrived;
    rep->colonists.left = left;
    rep->colonists.food_needed = p->food_needed;
    rep->colonists.food_eaten = p->food_eaten;
    rep->colonists.workers = p->workers;
    rep->colonists.employed = p->employed;
    rep->colonists.striking = p->striking;
    rep->colonists.mood = h->mood;
    h->pollution += rep->pollution;
    h->last_pollution = rep->pollution;
}

/* Every house's season on the one market: buy orders are filled (the houses
 * taking turns, a unit at a time), every house works, sell orders are filled,
 * then each house stores its leftovers and its population moves. Last,
 * prices drift toward the balance set by what the houses made and used. */
static void house_seasons(Game *g, SeasonReport *reports) {
    int fids[FACTION_MAX], nd = 0;
    /* The Weave keeps no colony. */
    if (!weave_campaign(g)) fids[nd++] = g->player;
    for (int f = 0; f < g->faction_count; f++) {
        if (f != g->player && g->factions[f].used && !g->factions[f].gone) fids[nd++] = f;
    }
    if (!nd) return;
    Desk *buying = calloc(nd, sizeof(Desk));
    Desk *selling = calloc(nd, sizeof(Desk));
    Production *work = malloc(sizeof(Production) * nd);
    for (int k = 0; k < nd; k++) buying_desk(g, fids[k], &buying[k]);
    deliver(g, &buying[0], false, &reports[0]);
    round_robin(g, buying, nd, true, buy_one);
    for (int k = 0; k < nd; k++) {
        int f = fids[k];
        Production *p = &work[k];
        SeasonReport *rep = &reports[k];
        produce(g, f, p);
        for (int s = 0; s < p->stop_count && rep->stopped_count < REPORT_STOPS; s++) rep->stopped[rep->stopped_count++] = p->stops[s];
        memcpy(rep->produced, p->produced, sizeof rep->produced);
        memcpy(rep->consumed, p->consumed, sizeof rep->consumed);
        rep->pollution = p->pollution;
        for (int i = 0; i < world_size(&g->world); i++) {
            if (g->world.tiles[i].owner == f) memset(g->world.tiles[i].stock, 0, sizeof g->world.tiles[i].stock);
        }
        /* What the depots already moved this season, buying, they can't move again. */
        Desk *d = &selling[k];
        d->f = f;
        d->p = p;
        for (int j = 0; j < p->depot_count; j++) {
            int tile = p->depots[j].tile, used = 0;
            for (int b = 0; b < buying[k].dock_count; b++) {
                if (buying[k].docks[b].tile != tile) continue;
                Recipe rc;
                recipe_at(g, tile, &rc);
                used = rc.trade_capacity - buying[k].docks[b].capacity;
            }
            d->docks[d->dock_count].tile = tile;
            d->docks[d->dock_count].capacity = imax(0, p->depots[j].capacity - used);
            d->dock_count++;
        }
        for (int r = 0; r < RES_COUNT; r++) {
            if (!res_traded(r)) continue;
            for (int n = 0; n < p->net_count; n++) d->held[r] += net_total(p, n, r);
        }
    }
    deliver(g, &selling[0], true, &reports[0]);
    end_contracts(g);
    round_robin(g, selling, nd, false, sell_one);
    int made[RES_COUNT] = {0}, used[RES_COUNT] = {0};
    for (int k = 0; k < nd; k++) {
        for (int r = 0; r < RES_COUNT; r++) {
            reports[k].bought[r] = buying[k].ledger[r];
            reports[k].sold[r] = selling[k].ledger[r];
            made[r] += work[k].produced[r];
            used[r] += work[k].consumed[r];
        }
        finish_season(g, &work[k], &reports[k]);
        /* What the other houses know of its hands, for deals. */
        Faction *h = &g->factions[fids[k]];
        h->idle = imax(0, work[k].workers - work[k].employed);
        h->short_handed = false;
        for (int s = 0; s < work[k].stop_count; s++) h->short_handed |= strstr(work[k].stops[s].reason, "crew") != NULL;
    }
    settle_prices(&g->market, made, used);
    free(buying);
    free(selling);
    free(work);
}

void newcomer_season(Game *g) {
    for (int f = 0; f < g->faction_count; f++)
        if (f != g->player && g->factions[f].used && !g->factions[f].gone) ai_moves(g, f);
    SeasonReport *reports = calloc(FACTION_MAX, sizeof(SeasonReport));
    int k = 0;
    for (int f = 0; f < g->faction_count; f++)
        if (f != g->player && g->factions[f].used && !g->factions[f].gone) blank_report(g, f, &reports[k++]);
    house_seasons(g, reports);
    for (int f = 0; f < g->faction_count; f++) g->factions[f].built_count = 0;
    free(reports);
}

/* A quarter's rules: what the turn-based game did at the end of a season.
 * Each part moves to its own time in later parts of stage 6. */
static void end_quarter(Game *g) {
    /* The computer's houses make their moves for the season, as you just did (yours too, when the computer plays it). */
    for (int f = 0; f < g->faction_count; f++)
        if (g->factions[f].used && g->factions[f].ai && !g->factions[f].gone) ai_moves(g, f);
    SeasonReport *reports = calloc(FACTION_MAX, sizeof(SeasonReport));
    int before[RES_COUNT];
    for (int r = 0; r < RES_COUNT; r++) before[r] = trade_price(&g->market, r);
    /* The player's report is the first. */
    int k = 0;
    blank_report(g, g->player, &reports[k++]);
    for (int f = 0; f < g->faction_count; f++) {
        if (f != g->player && g->factions[f].used && !g->factions[f].gone) blank_report(g, f, &reports[k++]);
    }
    /* Wars drive up demand for alloy and parts. */
    bool war = false;
    for (int k = 0; k < WAR_MAX; k++) war |= g->wars[k].on;
    if (war) {
        g->market.spent[RES_ALLOY] += (int)js_round(RESOURCES[RES_ALLOY].volume * WAR_DEMAND);
        g->market.spent[RES_PARTS] += (int)js_round(RESOURCES[RES_PARTS].volume * WAR_DEMAND);
    }
    house_seasons(g, reports);
    SeasonReport *rep = &reports[0];
    for (int r = 0; r < RES_COUNT; r++) {
        rep->price[r] = trade_price(&g->market, r);
        rep->price_change[r] = rep->price[r] - before[r];
    }
    rep->credits_after = player(g)->credits;
    g->turn += 1;
    for (int f = 0; f < g->faction_count; f++) g->factions[f].built_count = 0;
    rep->new_offers = refresh_offers(g);
    family_season(g, rep);
    for (int f = 0; f < g->faction_count; f++)
        if (f != g->player) rival_family_season(g, f);
    politics_season(g, rep);
    court_season(g, rep);
    diplomacy_season(g, rep);
    if (!g->over) war_season(g, rep);
    weave_season(g, rep);
    clan_season(g, rep);
    mystery_season(g, rep);
    if (!g->over) roll_random_event(g);
    rep->credits_after = player(g)->credits;
    g->report = *rep;
    g->has_report = true;
    fog_look(g);
    free(reports);
}

bool advance_day(Game *g) {
    if (g->over) return false;
    g->day++;
    Date d = date_of(g->day);
    if (d.mday != 1 || d.month % 3) return false;
    if (weave_campaign(g)) weave_quarter(g);
    else end_quarter(g);
    return true;
}

void end_turn(Game *g) {
    int turn = g->turn;
    while (!g->over && (g->turn == turn || (weave_campaign(g) && g->turn % 4)))
        if (!advance_day(g) && g->over) break;
}
