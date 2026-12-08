/* Units on the map: one soldier or one drone each, one to a hex, as in
 * Civilization; sent across the map as in Crusader Kings II, a step at a
 * time, each step taking days by the ground (roads are quicker). A unit sent
 * against an enemy unit fights it, day after day, until one falls or leaves.
 * A unit that stands on an enemy's building long enough occupies it, and one
 * standing on its own side's occupied building frees it. Barracks
 * train them one at a time. The computer's houses give their units orders
 * every few days (ai_units, at the end). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "hex.h"
#include "util.h"

static bool in_play(const Game *g, int f) { return f >= 0 && f < g->faction_count && g->factions[f].used && !g->factions[f].gone; }

static bool foes(const Game *g, int a, int b) { return a >= 0 && b >= 0 && a != b && (enemies_of(g, a) >> b & 1); }

/* --- Counting ------------------------------------------------------------------------------------ */

int unit_at(const Game *g, int index) {
    for (int u = 0; u < g->unit_count; u++)
        if (g->units[u].used && g->units[u].at == index) return u;
    return -1;
}

int units_of(const Game *g, int f, int kind) {
    int n = 0;
    for (int u = 0; u < g->unit_count; u++) n += g->units[u].used && g->units[u].owner == f && (kind < 0 || g->units[u].kind == kind);
    return n;
}

int training_of(const Game *g, int f, int kind) {
    int n = 0;
    for (int k = 0; k < g->training_count; k++) n += g->training[k].owner == f && (kind < 0 || g->training[k].kind == kind);
    return n;
}

double unit_strength(const Game *g, const Unit *u) {
    double base = UNIT_DEFS[u->kind].strength;
    double led = command_of(g, u->owner);
    const Person *c = leader_of(g, u);
    if (c) {
        int s[SKILL_COUNT];
        effective_skills(c, s);
        led += s[SK_WAR] * COMMAND_PER_WAR;
    }
    return base * (WOUNDED_STRENGTH + (1 - WOUNDED_STRENGTH) * u->hp / (double)UNIT_HP) * led;
}

double army_strength(const Game *g, int f) {
    double s = 0;
    for (int u = 0; u < g->unit_count; u++)
        if (g->units[u].used && g->units[u].owner == f) s += unit_strength(g, &g->units[u]);
    return s;
}

double strength_near(const Game *g, int f, int index, int reach) {
    double s = 0;
    for (int u = 0; u < g->unit_count; u++) {
        const Unit *x = &g->units[u];
        if (x->used && x->owner == f && hex_distance_i(x->at, index, g->world.width) <= reach) s += unit_strength(g, x);
    }
    return s;
}

int units_near(const Game *g, int f, int index, int reach) {
    int n = 0;
    for (int u = 0; u < g->unit_count; u++) {
        const Unit *x = &g->units[u];
        n += x->used && x->owner == f && hex_distance_i(x->at, index, g->world.width) <= reach;
    }
    return n;
}

double unit_defence(const Game *g, const Unit *u) {
    const Tile *t = &g->world.tiles[u->at];
    double d = TERRAIN[t->terrain].defence * UNIT_DEFS[u->kind].defence;
    if (t->building && t->owner == u->owner) d *= seat_like(g, u->at) ? HALL_DEFENCE : DEFENCE;
    if (fortified(u)) d *= FORTIFY_DEFENCE;
    return d;
}

/* The luck of an imagined battle: its own little generator, so imagining changes nothing. */
static double odds_rand(uint32_t *s) {
    *s ^= *s << 13, *s ^= *s >> 17, *s ^= *s << 5;
    return (*s >> 8) / 16777216.0;
}

Odds attack_odds(const Game *g, const int *units, int n, int target) {
    Odds o = {0};
    if (n <= 0 || target < 0 || target >= g->unit_count || !g->units[target].used) return o;
    if (n > UNIT_MAX) n = UNIT_MAX;
    Unit v = g->units[target];
    double vdef = unit_defence(g, &v);
    o.defence = unit_strength(g, &v) * vdef;
    for (int k = 0; k < n; k++) o.attack += unit_strength(g, &g->units[units[k]]);
    static double hp[UNIT_MAX];
    uint32_t seed = 0x9e3779b9u ^ (uint32_t)(g->day * 2654435761u) ^ (uint32_t)target;
    int wins = 0;
    double days = 0;
    for (int run = 0; run < ODDS_RUNS; run++) {
        for (int k = 0; k < n; k++) hp[k] = g->units[units[k]].hp;
        double vhp = v.hp;
        int alive = n, d = 0;
        while (vhp > 0 && alive > 0 && d < 120) {
            d++;
            Unit tv = v;
            tv.hp = (uint8_t)(vhp > 0 ? vhp : 0);
            double ds = unit_strength(g, &tv) * vdef, blow = 0;
            /* Guns fire from afar and take no blows back; the others share them. */
            int fighting = 0;
            for (int k = 0; k < n; k++) fighting += hp[k] > 0 && UNIT_DEFS[g->units[units[k]].kind].range <= 1;
            for (int k = 0; k < n; k++) {
                if (hp[k] <= 0) continue;
                Unit ta = g->units[units[k]];
                ta.hp = (uint8_t)hp[k];
                double as = unit_strength(g, &ta);
                blow += BATTLE_DAMAGE * 2 * as / (as + ds) * (1 + WAR_LUCK * (odds_rand(&seed) * 2 - 1));
                if (UNIT_DEFS[ta.kind].range > 1) continue;
                hp[k] -= js_round(BATTLE_DAMAGE * 2 * ds / (as + ds) * (1 + WAR_LUCK * (odds_rand(&seed) * 2 - 1)) / fighting);
                if (hp[k] <= 0) alive--;
            }
            vhp -= js_round(blow);
        }
        if (vhp <= 0) wins++, days += d;
        for (int k = 0; k < n; k++) {
            int start = g->units[units[k]].hp;
            o.hurt += hp[k] > 0 ? start - hp[k] : start;
            o.lost += hp[k] <= 0;
        }
    }
    o.chance = wins / (double)ODDS_RUNS;
    o.days = wins ? days / wins : 0;
    o.hurt /= ODDS_RUNS;
    o.lost /= ODDS_RUNS;
    return o;
}

/* --- Ground ------------------------------------------------------------------------------------------ */

bool can_enter(const Game *g, int f, int index) {
    if (index < 0 || index >= world_size(&g->world) || clan_at(g, index) >= 0) return false;
    int o = g->world.tiles[index].owner;
    return o == NO_OWNER || o == f || foes(g, f, o);
}

static bool road_on(const Tile *t) { return t->road && tile_job(t) != JOB_ROAD; }

int step_cost(const Game *g, int from, int to) {
    const Tile *a = &g->world.tiles[from], *b = &g->world.tiles[to];
    bool pa = road_on(a) || a->building, pb = road_on(b) || b->building;
    if (pa && pb && (road_on(a) || road_on(b))) {
        bool ra = (road_on(a) && a->road == ROAD_RAIL) || a->building, rb = (road_on(b) && b->road == ROAD_RAIL) || b->building;
        return ra && rb && (a->road == ROAD_RAIL || b->road == ROAD_RAIL) ? MOVE_RAIL : MOVE_ROAD;
    }
    return TERRAIN[b->terrain].move;
}

/* Who stands on each hex, and who is stepping onto it. */
static int16_t occ[MAP_MAX_TILES], claim[MAP_MAX_TILES];

bool enemy_zone(const Game *g, int f, int index) {
    int nb[6], n = hex_neighbors(index, g->world.width, g->world.height, nb);
    for (int k = 0; k < n; k++) {
        int v = unit_at(g, nb[k]);
        if (v >= 0 && foes(g, f, g->units[v].owner)) return true;
    }
    return false;
}

/* The same, from who stands where today. */
static bool in_zone(const Game *g, int f, int index) {
    int nb[6], n = hex_neighbors(index, g->world.width, g->world.height, nb);
    for (int k = 0; k < n; k++)
        if (occ[nb[k]] >= 0 && foes(g, f, g->units[occ[nb[k]]].owner)) return true;
    return false;
}

static void look_around(const Game *g) {
    int n = world_size(&g->world);
    memset(occ, 0xff, sizeof(int16_t) * (size_t)n);
    memset(claim, 0xff, sizeof(int16_t) * (size_t)n);
    for (int u = 0; u < g->unit_count; u++) {
        const Unit *x = &g->units[u];
        if (!x->used) continue;
        occ[x->at] = (int16_t)u;
        if (x->next >= 0) claim[x->next] = (int16_t)u;
    }
}

/* --- The way there: the cheapest walk, around what stands in the way ------------------------------ */

static int32_t dist_[MAP_MAX_TILES];
static int16_t prev_[MAP_MAX_TILES];
typedef struct {
    int32_t d;
    int16_t i;
} Node;
static Node heap[MAP_MAX_TILES * 6];

static void push(int *n, int32_t d, int i) {
    int k = (*n)++;
    while (k > 0) {
        int p = (k - 1) / 2;
        if (heap[p].d <= d) break;
        heap[k] = heap[p];
        k = p;
    }
    heap[k] = (Node){d, (int16_t)i};
}

static Node pop(int *n) {
    Node top = heap[0], last = heap[--(*n)];
    int k = 0;
    for (;;) {
        int c = 2 * k + 1;
        if (c >= *n) break;
        if (c + 1 < *n && heap[c + 1].d < heap[c].d) c++;
        if (heap[c].d >= last.d) break;
        heap[k] = heap[c];
        k = c;
    }
    heap[k] = last;
    return top;
}

/* Friends in the way cost a little, as they may move on; with `strict`, they block. Needs look_around. */
static int find_route(const Game *g, int f, int from, int to, bool strict, int16_t *out, int max) {
    const World *w = &g->world;
    int n = world_size(w);
    if (to < 0 || to >= n || from == to || !can_enter(g, f, to)) return -1;
    for (int i = 0; i < n; i++) dist_[i] = INT32_MAX;
    dist_[from] = 0;
    prev_[from] = -1;
    int hn = 0;
    push(&hn, 0, from);
    while (hn) {
        Node x = pop(&hn);
        if (x.d > dist_[x.i]) continue;
        if (x.i == to) break;
        int nb[6], m = hex_neighbors(x.i, w->width, w->height, nb);
        for (int k = 0; k < m; k++) {
            int j = nb[k];
            if (!can_enter(g, f, j)) continue;
            int32_t c = x.d + step_cost(g, x.i, j);
            int o = occ[j];
            if (o >= 0 && j != to) {
                if (g->units[o].owner != f || strict) continue;
                c += 6;
            }
            if (c < dist_[j] && hn < MAP_MAX_TILES * 6) dist_[j] = c, prev_[j] = (int16_t)x.i, push(&hn, c, j);
        }
    }
    if (dist_[to] == INT32_MAX) return -1;
    int len = 0;
    for (int i = to; i != from; i = prev_[i]) len++;
    if (out) {
        int k = len;
        for (int i = to; i != from; i = prev_[i])
            if (--k < max) out[k] = (int16_t)i;
    }
    return len;
}

int unit_route(const Game *g, int u, int to, int16_t *out, int max) {
    const Unit *x = &g->units[u];
    if (!x->used) return -1;
    look_around(g);
    return find_route(g, x->owner, x->at, to, false, out, max);
}

int route_days(const Game *g, int u, int to) {
    static int16_t path[MAP_MAX_TILES];
    int n = unit_route(g, u, to, path, MAP_MAX_TILES);
    if (n < 0) return -1;
    int half = 0, from = g->units[u].at;
    for (int k = 0; k < n; k++) half += step_cost(g, from, path[k]), from = path[k];
    return (half + 1) / 2;
}

/* --- Coming and going ---------------------------------------------------------------------------- */

static int free_slot(Game *g) {
    for (int u = 0; u < g->unit_count; u++)
        if (!g->units[u].used) return u;
    return g->unit_count < UNIT_MAX ? g->unit_count++ : -1;
}

/* The free hex nearest `near` that f may stand on, within `reach`, or -1. */
static int free_hex_near(const Game *g, int f, int near, int reach, bool own_only) {
    const World *w = &g->world;
    static int queue[MAP_MAX_TILES];
    static uint8_t seen[MAP_MAX_TILES];
    memset(seen, 0, (size_t)world_size(w));
    int qn = 0;
    queue[qn++] = near;
    seen[near] = 1;
    for (int q = 0; q < qn; q++) {
        int i = queue[q];
        if (hex_distance_i(i, near, w->width) > reach) break;
        bool ok = can_enter(g, f, i) && occ[i] < 0 && claim[i] < 0 && (!own_only || w->tiles[i].owner == f);
        if (ok) return i;
        int nb[6], m = hex_neighbors(i, w->width, w->height, nb);
        for (int k = 0; k < m; k++)
            if (!seen[nb[k]]) seen[nb[k]] = 1, queue[qn++] = nb[k];
    }
    return -1;
}

int spawn_unit(Game *g, int f, int kind, int near) {
    if (!in_play(g, f) || near < 0) return -1;
    look_around(g);
    int at = free_hex_near(g, f, near, 6, false);
    if (at < 0) return -1;
    int u = free_slot(g);
    if (u < 0) return -1;
    g->units[u] = (Unit){.used = true, .owner = (int8_t)f, .kind = (uint8_t)kind, .hp = UNIT_HP, .at = (int16_t)at, .to = -1, .next = -1, .foe = -1, .leader = -1};
    return u;
}

static void remove_unit(Game *g, int u) {
    /* Its commander's post ends with it. */
    if (leader_of(g, &g->units[u])) release_post(g, g->units[u].leader);
    g->units[u].leader = -1;
    g->units[u].used = false;
    while (g->unit_count > 0 && !g->units[g->unit_count - 1].used) g->unit_count--;
}

void kill_unit(Game *g, int u, int killer) {
    Unit *x = &g->units[u];
    if (!x->used) return;
    int f = x->owner;
    War *w = killer >= 0 ? war_between(g, killer, f) : NULL;
    if (w) w->score = imax(-100, imin(100, w->score + ((w->defenders >> killer) & 1 ? -SCORE_KILL : SCORE_KILL)));
    if (killer >= 0) leader_risk(g, u, "fell in battle");
    remove_unit(g, u);
}

void kill_units(Game *g, int f, int kind, int n, int near) {
    for (; n > 0; n--) {
        int pick = -1, best = 1 << 30;
        for (int u = 0; u < g->unit_count; u++) {
            const Unit *x = &g->units[u];
            if (!x->used || x->owner != f || (kind >= 0 && x->kind != kind)) continue;
            /* The nearest to where it struck, or the most hurt. */
            int score = near >= 0 ? hex_distance_i(x->at, near, g->world.width) : x->hp;
            if (score < best) best = score, pick = u;
        }
        if (pick < 0) return;
        remove_unit(g, pick);
    }
}

void kill_share(Game *g, int f, int kind, double share) {
    int have = units_of(g, f, kind);
    kill_units(g, f, kind, have - (int)floor(have * (1 - share)), -1);
}

/* --- Barracks -------------------------------------------------------------------------------------- */

const UnitDef UNIT_DEFS[UNIT_KINDS] = {
    [UNIT_TROOP] = {"soldier", "Soldier", TROOP_CREDITS, -1, 0, RECRUIT_DAYS, TROOP_UPKEEP, NULL, 1, 1, 1},
    [UNIT_DRONE] = {"drone", "Drone", DRONE_CREDITS, RES_PARTS, DRONE_PARTS, DRONE_DAYS, DRONE_UPKEEP, "machine parts", DRONE_STRENGTH, 1, 1},
    [UNIT_GUN] = {"gun", "Gun", GUN_CREDITS, RES_ALLOY, GUN_ALLOY, GUN_DAYS, GUN_UPKEEP, "alloy", GUN_STRENGTH, GUN_DEFENCE, GUN_RANGE},
};

int unit_credits(int kind) { return UNIT_DEFS[kind].credits; }

int queue_at(const Game *g, int index, int *days_left) {
    int n = 0;
    if (days_left) *days_left = 0;
    for (int k = 0; k < g->training_count; k++) {
        if (g->training[k].at != index) continue;
        if (!n && days_left) *days_left = g->training[k].left;
        n++;
    }
    return n;
}

const char *can_train(const Game *g, int index, int kind, int f) {
    static char why[96];
    if (index < 0 || index >= world_size(&g->world)) return "No barracks there";
    const Tile *t = &g->world.tiles[index];
    if (t->building != B_BARRACKS || t->owner != f) return "No barracks there";
    if (!finished(t)) return "Still being built";
    if (queue_at(g, index, NULL) >= BARRACKS_QUEUE || g->training_count >= TRAIN_MAX) return "The barracks is full";
    const Faction *h = &g->factions[f];
    if (h->credits < unit_credits(kind)) {
        snprintf(why, sizeof why, "Costs %d credits, you have %d", unit_credits(kind), h->credits);
        return why;
    }
    if (kind == UNIT_TROOP && h->population <= 1) return "Not enough colonists";
    const UnitDef *d = &UNIT_DEFS[kind];
    if (d->good >= 0) {
        int stock[RES_COUNT];
        total_stock(g, f, stock);
        if (stock[d->good] < d->amount) {
            snprintf(why, sizeof why, "Needs %d %s, you have %d", d->amount, d->good_word, stock[d->good]);
            return why;
        }
    }
    return NULL;
}

const char *do_train(Game *g, int index, int kind, int f) {
    const char *e = can_train(g, index, kind, f);
    if (e) return e;
    Faction *h = &g->factions[f];
    h->credits -= unit_credits(kind);
    const UnitDef *d = &UNIT_DEFS[kind];
    if (kind == UNIT_TROOP) h->population -= 1;
    if (d->good >= 0) {
        double left = d->amount;
        for (int i = 0; i < world_size(&g->world) && left > 1e-9; i++) {
            Tile *t = &g->world.tiles[i];
            if (t->owner != f) continue;
            double take = fmin(left, t->stock[d->good]);
            t->stock[d->good] -= take;
            left -= take;
        }
    }
    g->training[g->training_count++] = (Training){(int16_t)index, (int8_t)f, (uint8_t)kind, (int16_t)d->days};
    return NULL;
}

/* Each barracks works on its first in line; one lost or taken sends its soldiers home. */
static void train_day(Game *g) {
    int kept = 0;
    for (int k = 0; k < g->training_count; k++) {
        Training e = g->training[k];
        const Tile *t = &g->world.tiles[e.at];
        bool gone = t->building != B_BARRACKS || t->owner != e.owner || !in_play(g, e.owner);
        if (gone) {
            if (e.kind == UNIT_TROOP && in_play(g, e.owner)) g->factions[e.owner].population++;
            continue;
        }
        bool first = true;
        for (int j = 0; j < kept && first; j++) first = g->training[j].at != e.at;
        if (first && finished(t) && !t->held) {
            if (e.left > 1) e.left--;
            else if (spawn_unit(g, e.owner, e.kind, e.at) >= 0) continue;
        }
        g->training[kept++] = e;
    }
    g->training_count = kept;
}

/* --- Orders ---------------------------------------------------------------------------------------- */

/* A unit given a new place to go finishes the step it is on first; halted, it stays. */
static void send(Game *g, int u, int to) {
    Unit *x = &g->units[u];
    x->to = (int16_t)(to == x->at ? -1 : to);
    if (x->to < 0) x->next = -1, x->step = 0;
    x->wait = 0, x->foe = -1, x->occupying = 0, x->raze = 0;
}

const char *can_order(const Game *g, int u, int to) {
    if (u < 0 || u >= g->unit_count || !g->units[u].used || g->units[u].owner != g->player) return "Not your unit";
    const Unit *x = &g->units[u];
    if (to < 0 || to >= world_size(&g->world)) return "Nowhere";
    if (to == x->at) return "It is there already";
    if (clan_at(g, to) >= 0) return "A Vael village: your units keep out";
    if (!can_enter(g, x->owner, to)) return "Another house's land: only war opens it to your units";
    if (unit_route(g, u, to, NULL, 0) < 0) return "No way there";
    return NULL;
}

const char *do_order(Game *g, int u, int to) {
    const char *e = can_order(g, u, to);
    if (e) return e;
    send(g, u, to);
    return NULL;
}

int do_order_group(Game *g, const int *units, int n, int to) {
    if (n <= 0 || to < 0 || to >= world_size(&g->world)) return 0;
    int f = g->units[units[0]].owner;
    look_around(g);
    int foe = occ[to];
    if (foe >= 0 && foes(g, f, g->units[foe].owner)) {
        /* Against an enemy unit: all of them go for it. */
        int sent = 0;
        for (int k = 0; k < n; k++)
            if (g->units[units[k]].used && can_enter(g, f, to)) send(g, units[k], to), sent++;
        return sent;
    }
    /* Otherwise one onto the hex and the rest around it, nearest first. */
    static uint8_t mine[UNIT_MAX], taken[MAP_MAX_TILES];
    memset(mine, 0, sizeof mine);
    memset(taken, 0, (size_t)world_size(&g->world));
    for (int k = 0; k < n; k++) mine[units[k]] = 1;
    for (int u = 0; u < g->unit_count; u++)
        if (g->units[u].used && !mine[u] && g->units[u].to >= 0) taken[g->units[u].to] = 1;
    static bool done[UNIT_MAX];
    memset(done, 0, sizeof done);
    const World *w = &g->world;
    static int queue[MAP_MAX_TILES];
    static uint8_t seen[MAP_MAX_TILES];
    memset(seen, 0, (size_t)world_size(w));
    int qn = 0, sent = 0, left = n;
    queue[qn++] = to;
    seen[to] = 1;
    for (int q = 0; q < qn && left; q++) {
        int i = queue[q];
        if (hex_distance_i(i, to, w->width) > 5) break;
        int o = occ[i];
        bool open = can_enter(g, f, i) && !taken[i] && (o < 0 || mine[o]);
        if (open) {
            int best = -1, bd = 1 << 30;
            for (int k = 0; k < n; k++) {
                int u = units[k];
                if (done[k] || !g->units[u].used) continue;
                int d = hex_distance_i(g->units[u].at, i, w->width);
                if (d < bd) bd = d, best = k;
            }
            if (best >= 0) {
                done[best] = true, left--;
                send(g, units[best], i);
                sent++;
            }
        }
        int nb[6], m = hex_neighbors(i, w->width, w->height, nb);
        for (int k = 0; k < m; k++)
            if (!seen[nb[k]]) seen[nb[k]] = 1, queue[qn++] = nb[k];
    }
    return sent;
}

void do_halt(Game *g, int u) {
    if (u < 0 || u >= g->unit_count || !g->units[u].used) return;
    send(g, u, g->units[u].at);
}

const char *do_disband_unit(Game *g, int u) {
    if (u < 0 || u >= g->unit_count || !g->units[u].used) return "No such unit";
    int f = g->units[u].owner;
    if (g->units[u].kind == UNIT_TROOP) g->factions[f].population++;
    remove_unit(g, u);
    return NULL;
}

int occupy_need(const Game *g, int index) { return seat_like(g, index) ? OCCUPY_DAYS_SEAT : OCCUPY_DAYS; }

int occupier_at(const Game *g, int index) {
    int u = unit_at(g, index);
    return u >= 0 && g->units[u].occupying > 0 ? u : -1;
}

/* Home: the nearest free hex of its own land. */
static void go_home(Game *g, int u) {
    Unit *x = &g->units[u];
    int home = free_hex_near(g, x->owner, x->at, 30, true);
    if (home < 0 && g->factions[x->owner].capital >= 0) home = free_hex_near(g, x->owner, g->factions[x->owner].capital, 8, false);
    if (home >= 0 && home != x->at) send(g, u, home), claim[home] = (int16_t)u;
}

void units_home(Game *g, int f) {
    look_around(g);
    for (int u = 0; u < g->unit_count; u++) {
        Unit *x = &g->units[u];
        if (!x->used || x->owner != f) continue;
        if (x->foe >= 0 && !foes(g, f, g->units[x->foe].owner)) x->foe = -1;
        int o = g->world.tiles[x->at].owner;
        if (o >= 0 && o != f && !foes(g, f, o)) {
            x->occupying = 0;
            go_home(g, u);
        } else if (x->to >= 0 && !can_enter(g, f, x->to)) {
            do_halt(g, u);
        }
    }
}

/* --- The day --------------------------------------------------------------------------------------- */

static void ai_units(Game *g, int f);

static double luck(Game *g) { return 1 + WAR_LUCK * (game_rand(g) * 2 - 1); }

static void battles(Game *g) {
    const World *w = &g->world;
    static double dmg[UNIT_MAX];
    static int8_t hit_by[UNIT_MAX];
    static uint8_t attackers[UNIT_MAX];
    memset(dmg, 0, sizeof dmg);
    memset(attackers, 0, sizeof attackers);
    memset(hit_by, 0xff, sizeof hit_by);
    for (int u = 0; u < g->unit_count; u++) {
        Unit *a = &g->units[u];
        if (!a->used) continue;
        int range = UNIT_DEFS[a->kind].range;
        if (a->foe >= 0) {
            const Unit *v = &g->units[a->foe];
            int d = hex_distance_i(a->at, v->at, w->width);
            if (!v->used || !foes(g, a->owner, v->owner) || d < 1 || d > range) a->foe = -1;
        }
        /* Idle units drive off enemies standing on their house's land within reach: beside them, or a gun's range. */
        if (a->foe < 0 && a->to < 0 && a->next < 0) {
            if (range <= 1) {
                int nb[6], m = hex_neighbors(a->at, w->width, w->height, nb);
                for (int k = 0; k < m && a->foe < 0; k++) {
                    int v = occ[nb[k]];
                    if (v >= 0 && foes(g, a->owner, g->units[v].owner) && w->tiles[nb[k]].owner == a->owner) a->foe = (int16_t)v;
                }
            } else {
                int best = range + 1;
                for (int v = 0; v < g->unit_count; v++) {
                    const Unit *y = &g->units[v];
                    if (!y->used || !foes(g, a->owner, y->owner) || w->tiles[y->at].owner != a->owner) continue;
                    int d = hex_distance_i(a->at, y->at, w->width);
                    if (d >= 1 && d < best) best = d, a->foe = (int16_t)v;
                }
            }
        }
        if (a->foe >= 0) {
            /* Only those beside it share its blows back; a gun firing from afar takes none. */
            if (hex_distance_i(a->at, g->units[a->foe].at, w->width) == 1) attackers[a->foe]++;
            a->next = -1, a->step = 0;
        }
    }
    bool any = false;
    for (int u = 0; u < g->unit_count; u++) {
        const Unit *a = &g->units[u];
        if (!a->used || a->foe < 0) continue;
        const Unit *v = &g->units[a->foe];
        double as = unit_strength(g, a), ds = unit_strength(g, v) * unit_defence(g, v);
        bool afar = hex_distance_i(a->at, v->at, w->width) > 1;
        dmg[a->foe] += BATTLE_DAMAGE * 2 * as / (as + ds) * luck(g);
        if (!afar) dmg[u] += BATTLE_DAMAGE * 2 * ds / (as + ds) * luck(g) / attackers[a->foe];
        hit_by[a->foe] = a->owner;
        if (!afar && hit_by[u] < 0) hit_by[u] = v->owner;
        /* Blood spilled in its forest: the Weave remembers both sides. */
        weave_battle(g, a->owner, v->at);
        weave_battle(g, v->owner, v->at);
        any = true;
    }
    if (!any) return;
    for (int u = 0; u < g->unit_count; u++) {
        Unit *x = &g->units[u];
        if (!x->used || dmg[u] <= 0) continue;
        int hp = x->hp - (int)js_round(dmg[u]);
        if (hp > 0) x->hp = (uint8_t)hp;
        else kill_unit(g, u, hit_by[u]);
    }
    look_around(g);
}

/* Standing still: not marching, stepping or fighting. */
static bool idle(const Unit *x) { return x->to < 0 && x->next < 0 && x->foe < 0; }

/* Each day a unit has two half-days to spend on steps: on rail it covers two hexes, on a road one,
 * on open ground one every two days or more. */
static void steps(Game *g) {
    static int16_t path[MAP_MAX_TILES];
    for (int u = 0; u < g->unit_count; u++) {
        Unit *x = &g->units[u];
        if (!x->used || x->to < 0 || x->foe >= 0) continue;
        int budget = 2;
        while (budget > 0 && x->to >= 0) {
            if (x->at == x->to) {
                x->to = -1;
                break;
            }
            /* A gun sent at an enemy unit fires once it is in range. */
            int aim = occ[x->to], range = UNIT_DEFS[x->kind].range;
            if (range > 1 && aim >= 0 && foes(g, x->owner, g->units[aim].owner) && hex_distance_i(x->at, x->to, g->world.width) <= range && x->next < 0) {
                x->foe = (int16_t)aim;
                break;
            }
            if (x->next < 0) {
                int len = find_route(g, x->owner, x->at, x->to, x->wait >= MOVE_WAIT, path, MAP_MAX_TILES);
                if (len < 0) {
                    /* Blocked for good: it stops, or tries again around friends. */
                    if (x->wait >= MOVE_WAIT * 2) x->to = -1;
                    else x->wait++;
                    break;
                }
                int n = path[0], o = occ[n];
                if (o >= 0 && foes(g, x->owner, g->units[o].owner)) {
                    x->foe = (int16_t)o;
                    break;
                }
                bool swap = o >= 0 && n != x->to && idle(&g->units[o]) && g->units[o].owner == x->owner;
                if ((o >= 0 && !swap) || (claim[n] >= 0 && claim[n] != u)) {
                    if (n == x->to) x->to = -1;
                    else x->wait++;
                    break;
                }
                /* Slipping past an enemy, from beside it to beside it, is slow. */
                int cost = step_cost(g, x->at, n) * (in_zone(g, x->owner, x->at) && in_zone(g, x->owner, n) ? 2 : 1);
                x->next = (int16_t)n, x->cost = (uint8_t)imin(255, cost), x->step = 0, x->wait = 0;
                claim[n] = (int16_t)u;
            }
            int need = x->cost - x->step;
            if (budget < need) {
                x->step = (uint8_t)(x->step + budget);
                break;
            }
            /* Someone in the way: an idle friend swaps places; anyone else holds it up. */
            int o = occ[x->next];
            if (o >= 0 && o != u) {
                Unit *y = &g->units[o];
                if (y->owner != x->owner || !idle(y)) {
                    x->step = (uint8_t)x->cost;
                    break;
                }
                y->at = x->at, y->occupying = 0, y->still = 0;
                occ[x->at] = (int16_t)o;
            } else {
                occ[x->at] = -1;
            }
            budget -= need;
            x->at = x->next;
            occ[x->at] = (int16_t)u;
            claim[x->at] = -1;
            x->next = -1, x->step = 0, x->occupying = 0;
            if (x->at == x->to) x->to = -1;
            /* Stepping next to an enemy ends its day. */
            if (in_zone(g, x->owner, x->at)) break;
        }
    }
}

int occupy_aim(const Game *g, const Unit *x) {
    const Tile *t = &g->world.tiles[x->at];
    if (x->kind == UNIT_GUN) return 0; /* guns don't hold ground */
    if (!t->building || is_organ(t->building) || t->owner < 0) return 0;
    int holder = t->held ? t->held - 1 : -1;
    if (foes(g, x->owner, t->owner)) return holder >= 0 && !foes(g, x->owner, holder) ? 0 : 1;
    return holder >= 0 && foes(g, x->owner, holder) ? -1 : 0;
}

static const char *raze_blocked(const Game *g, const Unit *x) {
    const Tile *t = &g->world.tiles[x->at];
    if (!t->building || is_organ(t->building) || t->owner < 0 || t->owner == x->owner) return "No enemy holding here";
    if (seat_like(g, x->at)) return "A seat or a hall can't be razed";
    if (!t->held || foes(g, x->owner, t->held - 1) || !foes(g, x->owner, t->owner)) return "Occupy it first";
    return NULL;
}

const char *can_raze(const Game *g, int u) {
    if (u < 0 || u >= g->unit_count || !g->units[u].used || g->units[u].owner != g->player) return "Not your unit";
    const Unit *x = &g->units[u];
    if (x->next >= 0 || x->to >= 0) return "It is on the move";
    return raze_blocked(g, x);
}

const char *do_raze(Game *g, int u) {
    const char *e = can_raze(g, u);
    if (e) return e;
    g->units[u].raze = 1;
    g->units[u].occupying = 0;
    return NULL;
}

int work_need(const Game *g, const Unit *x) { return x->raze ? RAZE_DAYS : occupy_need(g, x->at); }

static void occupying(Game *g) {
    const World *w = &g->world;
    for (int u = 0; u < g->unit_count; u++) {
        Unit *x = &g->units[u];
        if (!x->used) continue;
        bool busy = x->next >= 0 || x->foe >= 0;
        if (x->raze && (busy || raze_blocked(g, x))) x->raze = 0, x->occupying = 0;
        int aim = busy ? 0 : x->raze ? 2 : occupy_aim(g, x);
        if (!aim) {
            x->occupying = 0;
            continue;
        }
        int helpers = 0, nb[6], m = hex_neighbors(x->at, w->width, w->height, nb);
        for (int k = 0; k < m; k++) helpers += occ[nb[k]] >= 0 && g->units[occ[nb[k]]].owner == x->owner;
        x->occupying = (int16_t)(x->occupying + 1 + imin(helpers, OCCUPY_HELPERS));
        if (x->occupying >= work_need(g, x)) {
            x->occupying = 0;
            x->raze = 0;
            if (aim == 2) raze_holding(g, x->owner, x->at);
            else if (aim > 0) occupy_holding(g, x->owner, x->at);
            else free_holding(g, x->owner, x->at);
        }
    }
}

/* Standing still, a unit digs in. */
static void digging(Game *g) {
    for (int u = 0; u < g->unit_count; u++) {
        Unit *x = &g->units[u];
        if (!x->used) continue;
        if (!idle(x)) x->still = 0;
        else if (x->still < 255) x->still++;
    }
}

static void healing(Game *g) {
    static uint8_t fighting[UNIT_MAX];
    memset(fighting, 0, sizeof fighting);
    for (int u = 0; u < g->unit_count; u++)
        if (g->units[u].used && g->units[u].foe >= 0) fighting[u] = 1, fighting[g->units[u].foe] = 1;
    for (int u = 0; u < g->unit_count; u++) {
        Unit *x = &g->units[u];
        if (!x->used) continue;
        /* Hungry soldiers weaken; at the end of their strength they go home to eat. */
        if (x->kind == UNIT_TROOP && g->factions[x->owner].hungry) {
            if (x->hp > UNIT_HUNGER) {
                x->hp = (uint8_t)(x->hp - UNIT_HUNGER);
                continue;
            }
            g->factions[x->owner].population++;
            if (x->owner == g->player) add_chronicle(g, "A starving soldier left the ranks to find food.");
            remove_unit(g, u);
            continue;
        }
        if (fighting[u] || x->hp >= UNIT_HP) continue;
        int heal = g->world.tiles[x->at].owner == x->owner ? UNIT_HEAL_HOME : UNIT_HEAL_AWAY;
        x->hp = (uint8_t)imin(UNIT_HP, x->hp + heal);
    }
}

/* The Weave's creatures come for units that linger near its dens while it is ill-disposed to their house. */
static void creatures(Game *g) {
    for (int u = 0; u < g->unit_count; u++) {
        Unit *x = &g->units[u];
        if (!x->used) continue;
        if (!creatures_hunt(g, x->owner, x->at)) {
            x->lurk = 0;
            continue;
        }
        if (x->lurk < 255) x->lurk++;
        if (x->lurk <= WEAVE_LINGER_DAYS || game_rand(g) >= WEAVE_CREATURE_CHANCE) continue;
        int hp = x->hp - (int)js_round(WEAVE_CREATURE_DAMAGE * luck(g));
        if (hp > 0) {
            x->hp = (uint8_t)hp;
            continue;
        }
        int w = g->world.width;
        if (x->owner == g->player) add_chronicle(g, "The Weave's creatures killed your %s at hex %d, %d.", UNIT_DEFS[x->kind].name, x->at % w, x->at / w);
        leader_risk(g, u, "was killed by the Weave's creatures");
        kill_unit(g, u, -1);
    }
}

/* What units see, their houses remember. */
static void explore(Game *g) {
    World *w = &g->world;
    for (int u = 0; u < g->unit_count; u++) {
        const Unit *x = &g->units[u];
        if (!x->used) continue;
        int r0 = x->at / w->width, c0 = x->at % w->width;
        for (int r = r0 - UNIT_SIGHT; r <= r0 + UNIT_SIGHT; r++)
            for (int c = c0 - UNIT_SIGHT - 1; c <= c0 + UNIT_SIGHT + 1; c++) {
                if (r < 0 || r >= w->height || c < 0 || c >= w->width) continue;
                int i = r * w->width + c;
                if (hex_distance_i(i, x->at, w->width) <= UNIT_SIGHT) w->tiles[i].explored |= (uint8_t)(1u << x->owner);
            }
    }
}

void units_day(Game *g) {
    train_day(g);
    if (!g->unit_count) return;
    look_around(g);
    for (int f = 0; f < g->faction_count; f++)
        if (in_play(g, f) && g->factions[f].ai && (g->day + f) % AI_UNIT_DAYS == 0) ai_units(g, f);
    battles(g);
    steps(g);
    occupying(g);
    creatures(g);
    digging(g);
    healing(g);
    explore(g);
}

/* --- Pay --------------------------------------------------------------------------------------------- */

/* The computer's houses train soldiers by their temper at their least busy barracks. */
/* Its stores could hardly feed its soldiers another quarter. */
static bool ai_low_food(const Game *g, int f) {
    int stock[RES_COUNT];
    total_stock(g, f, stock);
    return stock[RES_FOOD] < units_of(g, f, UNIT_TROOP) * TROOP_FOOD + AI_TROOP_FOOD_LOW;
}

static void ai_train(Game *g, int f) {
    Faction *r = &g->factions[f];
    int want = (int)js_round(troop_target(g, f) * (wars_of(g, f) ? AI_AT_WAR_TROOPS : 1));
    int have = units_of(g, f, UNIT_TROOP) + training_of(g, f, UNIT_TROOP);
    int keep = imax(RIVAL_KEEP_COLONISTS, (int)ceil((r->population + have) * RIVAL_WORK_SHARE));
    /* At war it spends what it must; at peace, only what it can spare. It raises no one it can't feed. */
    if (have >= want || r->credits <= (wars_of(g, f) ? TROOP_CREDITS : RIVAL_RECRUIT_ABOVE)) return;
    int stock[RES_COUNT];
    total_stock(g, f, stock);
    if (r->hungry || stock[RES_FOOD] < AI_TROOP_FOOD_STOCK + have * TROOP_FOOD || (r->month_days && r->month_eaten < r->month_needed * 0.98)) return;
    int n = imax(0, imin(imin(3, want - have), r->population - keep));
    for (; n > 0; n--) {
        int best = -1, shortest = 1 << 30;
        for (int i = 0; i < world_size(&g->world); i++) {
            if (can_train(g, i, UNIT_TROOP, f)) continue;
            int q = queue_at(g, i, NULL);
            if (q < shortest) shortest = q, best = i;
        }
        if (best < 0 || do_train(g, best, UNIT_TROOP, f)) return;
    }
}

/* At war, a computer house builds a gun for every few soldiers, if it has the alloy and the credits. */
static void ai_guns(Game *g, int f) {
    int troops = units_of(g, f, UNIT_TROOP) + training_of(g, f, UNIT_TROOP);
    if (!wars_of(g, f) || units_of(g, f, UNIT_GUN) + training_of(g, f, UNIT_GUN) >= troops / AI_GUN_SHARE) return;
    if (g->factions[f].credits < GUN_CREDITS + TROOP_CREDITS) return;
    for (int i = 0; i < world_size(&g->world); i++)
        if (!can_train(g, i, UNIT_GUN, f)) {
            do_train(g, i, UNIT_GUN, f);
            return;
        }
}

void pay_units(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    int troops = units_of(g, f, UNIT_TROOP), drones = units_of(g, f, UNIT_DRONE), guns = units_of(g, f, UNIT_GUN);
    if (h->ai) {
        h->credits -= troops * RIVAL_TROOP_UPKEEP + guns * GUN_UPKEEP;
        ai_train(g, f);
        ai_guns(g, f);
        /* Broke houses send soldiers home to work: in debt, enough to pay it off; at peace, those it could not pay next quarter. */
        troops = units_of(g, f, UNIT_TROOP);
        if (h->credits < 0) {
            int n = imin(troops, (-h->credits + TROOP_CREDITS - 1) / TROOP_CREDITS);
            kill_units(g, f, UNIT_TROOP, n, -1);
            h->population += n;
            h->credits += n * TROOP_CREDITS;
        } else if (!wars_of(g, f) && troops * RIVAL_TROOP_UPKEEP > h->credits) {
            int n = troops - h->credits / RIVAL_TROOP_UPKEEP;
            kill_units(g, f, UNIT_TROOP, n, -1);
            h->population += n;
        } else if (!wars_of(g, f) && (h->hungry || ai_low_food(g, f))) {
            /* Short of food at peace: a quarter of them go back to the fields. */
            int n = (troops + 3) / 4;
            kill_units(g, f, UNIT_TROOP, n, -1);
            h->population += n;
        }
        return;
    }
    int upkeep = troops * TROOP_UPKEEP + drones * DRONE_UPKEEP + guns * GUN_UPKEEP;
    if (!upkeep) return;
    if (h->credits >= upkeep) {
        h->credits -= upkeep;
        return;
    }
    /* Unpaid soldiers go home; unpaid drones are left to rust. */
    int short_by = upkeep - h->credits;
    int deserters = imin(troops, (short_by + TROOP_UPKEEP - 1) / TROOP_UPKEEP);
    kill_units(g, f, UNIT_TROOP, deserters, -1);
    h->population += deserters;
    short_by -= deserters * TROOP_UPKEEP;
    int rusted = imin(drones, (imax(0, short_by) + DRONE_UPKEEP - 1) / DRONE_UPKEEP);
    kill_units(g, f, UNIT_DRONE, rusted, -1);
    short_by -= rusted * DRONE_UPKEEP;
    if (short_by > 0) kill_units(g, f, UNIT_GUN, (short_by + GUN_UPKEEP - 1) / GUN_UPKEEP, -1);
    h->credits = 0;
    if (rep && rep->war_count < REPORT_NEWS && deserters)
        snprintf(rep->war[rep->war_count++], NEWS_LEN, "Unpaid, %d soldier%s went home.", deserters, deserters == 1 ? "" : "s");
}

/* --- The computer's units ------------------------------------------------------------------------------ */

/* The enemy holding its army should march on: the nearest it can beat, above all a rare find; or -1. */
static int pick_target(const Game *g, int f, double strength) {
    uint8_t mask = enemies_of(g, f);
    const World *w = &g->world;
    int home = g->factions[f].capital >= 0 ? g->factions[f].capital : 0;
    int best = -1, best_score = -(1 << 30);
    for (int i = 0; i < world_size(w); i++) {
        const Tile *t = &w->tiles[i];
        if (t->owner < 0 || !t->building || is_organ(t->building) || !(mask >> t->owner & 1)) continue;
        if (t->held && !foes(g, f, t->held - 1)) continue;
        double guard = strength_near(g, t->owner, i, 2) * (seat_like(g, i) ? HALL_DEFENCE : DEFENCE);
        if (strength < guard * AI_MARCH_AT) continue;
        int score = -hex_distance_i(i, home, w->width) + (rare_good(g, i) >= 0 ? 6 : 0) + (seat_like(g, i) ? -2 : 0);
        if (score > best_score) best_score = score, best = i;
    }
    return best;
}

static void ai_units(Game *g, int f) {
    const World *w = &g->world;
    Faction *h = &g->factions[f];
    uint8_t mask = enemies_of(g, f);
    static int mine[UNIT_MAX];
    int n = 0;
    for (int u = 0; u < g->unit_count; u++)
        if (g->units[u].used && g->units[u].owner == f) mine[n++] = u;
    if (!n) return;
    if (!mask) {
        /* At peace: anyone abroad comes home. */
        h->army.target = -1;
        for (int k = 0; k < n; k++) {
            Unit *x = &g->units[mine[k]];
            if (x->to < 0 && w->tiles[x->at].owner != f) go_home(g, mine[k]);
        }
        return;
    }
    static bool busy[UNIT_MAX];
    memset(busy, 0, sizeof busy);
    /* The badly hurt go home to heal, and those idling where the Weave's creatures hunt them leave. */
    for (int k = 0; k < n; k++) {
        Unit *x = &g->units[mine[k]];
        if (x->hp >= AI_RETREAT_HP && !(x->lurk && idle(x))) continue;
        busy[k] = true;
        if (w->tiles[x->at].owner != f && (x->to < 0 || w->tiles[x->to].owner != f)) go_home(g, mine[k]);
    }
    /* Enemies near its buildings: the nearest two go for each. */
    static uint8_t near_own[MAP_MAX_TILES];
    memset(near_own, 0, (size_t)world_size(w));
    for (int i = 0; i < world_size(w); i++) {
        if (w->tiles[i].owner != f || !w->tiles[i].building) continue;
        for (int j = 0; j < world_size(w); j++)
            if (!near_own[j] && abs(j % w->width - i % w->width) <= AI_GUARD_REACH + 1 && hex_distance_i(i, j, w->width) <= AI_GUARD_REACH) near_own[j] = 1;
    }
    for (int v = 0; v < g->unit_count; v++) {
        const Unit *e = &g->units[v];
        if (!e->used || !(mask >> e->owner & 1) || !near_own[e->at]) continue;
        for (int pick = 0; pick < 2; pick++) {
            int best = -1, bd = 1 << 30;
            for (int k = 0; k < n; k++) {
                if (busy[k]) continue;
                int d = hex_distance_i(g->units[mine[k]].at, e->at, w->width);
                if (d < bd) bd = d, best = k;
            }
            if (best < 0) break;
            busy[best] = true;
            Unit *x = &g->units[mine[best]];
            if (x->foe != v && x->to != e->at) send(g, mine[best], e->at);
        }
    }
    /* Its occupied holdings with no enemy on them: the nearest free unit stands on each to free it. */
    for (int i = 0; i < world_size(w); i++) {
        const Tile *t = &w->tiles[i];
        if (t->owner != f || !t->held || !foes(g, f, t->held - 1) || (occ[i] >= 0 && g->units[occ[i]].owner != f)) continue;
        if (occ[i] >= 0) {
            for (int k = 0; k < n; k++)
                if (mine[k] == occ[i]) busy[k] = true;
            continue;
        }
        int best = -1, bd = 1 << 30;
        for (int k = 0; k < n; k++) {
            if (busy[k]) continue;
            int d = hex_distance_i(g->units[mine[k]].at, i, w->width);
            if (d < bd) bd = d, best = k;
        }
        if (best < 0) break;
        busy[best] = true;
        if (g->units[mine[best]].to != i) send(g, mine[best], i);
    }
    /* A warlike head razes what its units occupy, rather than wait for peace to cede it. */
    const Person *head = head_of(g, f);
    if (head && temper_aggression(head) >= AI_RAZE_TEMPER)
        for (int k = 0; k < n; k++) {
            Unit *x = &g->units[mine[k]];
            if (!x->raze && x->to < 0 && x->next < 0 && x->foe < 0 && !raze_blocked(g, x)) x->raze = 1, x->occupying = 0, busy[k] = true;
            else if (x->raze) busy[k] = true;
        }
    /* The rest march, but for a guard kept home, nearest the seat. */
    int home = h->capital >= 0 ? h->capital : g->units[mine[0]].at;
    int free_ = 0;
    for (int k = 0; k < n; k++) free_ += !busy[k];
    int guard = (int)ceil(free_ * AI_HOME_GUARD);
    for (int k = 0; k < guard; k++) {
        int best = -1, bd = 1 << 30;
        for (int j = 0; j < n; j++) {
            if (busy[j]) continue;
            int d = hex_distance_i(g->units[mine[j]].at, home, w->width);
            if (d < bd) bd = d, best = j;
        }
        if (best < 0) break;
        busy[best] = true;
        Unit *x = &g->units[mine[best]];
        if (x->to < 0 && w->tiles[x->at].owner != f) go_home(g, mine[best]);
    }
    double strength = 0;
    for (int k = 0; k < n; k++)
        if (!busy[k]) strength += unit_strength(g, &g->units[mine[k]]);
    int t = h->army.target;
    bool valid = t >= 0 && w->tiles[t].building && w->tiles[t].owner >= 0 && (mask >> w->tiles[t].owner & 1) && !(w->tiles[t].held && !foes(g, f, w->tiles[t].held - 1));
    if (!valid || g->day % 30 == f) h->army.target = t = pick_target(g, f, strength);
    if (t < 0) return;
    static int march[UNIT_MAX];
    int m = 0;
    for (int k = 0; k < n; k++) {
        if (busy[k]) continue;
        const Unit *x = &g->units[mine[k]];
        bool on_way = x->to >= 0 && hex_distance_i(x->to, t, w->width) <= 5;
        bool there = x->to < 0 && hex_distance_i(x->at, t, w->width) <= 3;
        if (!on_way && !there && x->foe < 0) march[m++] = mine[k];
    }
    if (m) do_order_group(g, march, m, t);
    /* Whoever stands beside the target while it is empty steps onto it. */
    look_around(g);
    if (occ[t] < 0 && claim[t] < 0) {
        int best = -1, bd = 1 << 30;
        for (int k = 0; k < n; k++) {
            if (busy[k]) continue;
            const Unit *x = &g->units[mine[k]];
            int d = hex_distance_i(x->at, t, w->width);
            if (x->foe < 0 && x->next < 0 && d < bd) bd = d, best = mine[k];
        }
        if (best >= 0 && g->units[best].to != t) send(g, best, t);
    } else if (occ[t] >= 0 && foes(g, f, g->units[occ[t]].owner)) {
        for (int k = 0; k < n; k++) {
            if (busy[k]) continue;
            Unit *x = &g->units[mine[k]];
            if (x->foe < 0 && hex_distance_i(x->at, t, w->width) == 1) send(g, mine[k], t);
        }
    }
}
