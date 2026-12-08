/* What a faction can do during its turn. Every can_* says why not; every
 * do_* changes the game only if allowed. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "hex.h"
#include "util.h"

static char why[128];

static const char *say(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(why, sizeof why, fmt, ap);
    va_end(ap);
    return why;
}

static const char *afford(const Game *g, int f, int cost) {
    int have = g->factions[f].credits;
    return have < cost ? say("Costs %d credits, you have %d", cost, have) : NULL;
}

static const Tile *tile(const Game *g, int i) { return &g->world.tiles[i]; }

/* --- Land ------------------------------------------------------------------------- */

static bool touches_land(const Game *g, int index, int f) {
    int nb[6], m = hex_neighbors(index, g->world.width, g->world.height, nb);
    for (int k = 0; k < m; k++) {
        if (tile(g, nb[k])->owner == f) return true;
    }
    return false;
}

/* Why a faction can't take a hex as its land, or NULL. Doesn't check the price. */
static const char *claim_block(const Game *g, int index, int f) {
    const Tile *t = tile(g, index);
    if (t->owner == f) return "Already yours";
    if (t->owner != NO_OWNER) return say("Held by %s", g->factions[t->owner].name);
    const char *village = village_block(g, index);
    if (village) return village;
    if (is_organ(t->building)) return "One of the Weave's organs grows here";
    if (!touches_land(g, index, f)) return "Must touch your land";
    return NULL;
}

static void take_land(Game *g, int index, int f) {
    g->factions[f].credits -= claim_price(g, index, f);
    g->world.tiles[index].owner = (int8_t)f;
}

/* Why nothing can go on a hex: someone else's, built on, or not land the faction can claim. */
static const char *land_block(const Game *g, int index, int f) {
    const Tile *t = tile(g, index);
    if (t->owner != NO_OWNER && t->owner != f) return say("Held by %s", g->factions[t->owner].name);
    if (t->building) return "Hex already has a building";
    if (t->owner != f) return claim_block(g, index, f);
    return village_block(g, index);
}

const char *can_claim(const Game *g, int index, int f) {
    const char *block = claim_block(g, index, f);
    return block ? block : afford(g, f, claim_price(g, index, f));
}

const char *do_claim(Game *g, int index, int f) {
    const char *e = can_claim(g, index, f);
    if (!e) take_land(g, index, f);
    return e;
}

/* --- Buildings ----------------------------------------------------------------------- */

static double build_factor(const Game *g, int f) {
    HouseEffects e;
    house_effects(g, f, &e);
    return e.build_factor;
}

int build_cost(const Game *g, int building, int f) { return (int)js_round(BUILDINGS[building].cost * build_factor(g, f)); }

int road_cost(const Game *g, int road, int f) { return (int)js_round(ROADS[road].cost * build_factor(g, f)); }

int build_price(const Game *g, int index, int building, int f) {
    return build_cost(g, building, f) + claim_cost(g, index, f);
}

static void terrain_list(int building, char *out, size_t n) {
    const char *names[TERRAIN_COUNT];
    int count = 0;
    for (int t = 0; t < TERRAIN_COUNT; t++) {
        if (building_fits(building, t)) names[count++] = TERRAIN[t].name;
    }
    out[0] = 0;
    for (int k = 0; k < count; k++) {
        char lower[32];
        snprintf(lower, sizeof lower, "%s", names[k]);
        for (char *c = lower; *c; c++) *c = (char)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c);
        size_t len = strlen(out);
        snprintf(out + len, n - len, "%s%s", k == 0 ? "" : k == count - 1 ? " or " : ", ", lower);
    }
}

const char *can_build(const Game *g, int index, int building, int f) {
    const BuildingDef *def = &BUILDINGS[building];
    if (!def->buildable) return "Not available to your faction";
    const char *land = land_block(g, index, f);
    if (land) return land;
    if (!building_fits(building, tile(g, index)->terrain)) {
        char list[160];
        terrain_list(building, list, sizeof list);
        return say("Needs %s", list);
    }
    if (def->deposit && (rare_good(g, index) < 0 || !knows(g, index, f))) return "Needs a surveyed rare deposit";
    return afford(g, f, build_price(g, index, building, f));
}

const char *do_build(Game *g, int index, int building, int f) {
    const char *e = can_build(g, index, building, f);
    if (e) return e;
    Tile *t = &g->world.tiles[index];
    int cost = build_cost(g, building, f);
    if (t->owner != f) take_land(g, index, f);
    t->building = (uint8_t)building;
    t->tier = TIER_MANUAL;
    t->road = ROAD_NONE;
    t->owner = (int8_t)f;
    /* It goes up over days, and counts as finished when it is. */
    start_job(t, JOB_BUILD, f, build_days(building));
    /* Building on it shows what the ground is like. */
    t->surveyed |= (uint8_t)(1u << f);
    g->factions[f].credits -= cost;
    return NULL;
}

/* --- Roads ------------------------------------------------------------------------- */

int road_price(const Game *g, int index, int f) { return road_cost(g, ROAD_ROAD, f) + claim_cost(g, index, f); }

const char *can_build_road(const Game *g, int index, int f) {
    const Tile *t = tile(g, index);
    const char *land = land_block(g, index, f);
    if (land) return land;
    if (t->road) return "Hex already has a road";
    if (t->terrain == TERRAIN_FOREST) return "Clear the forest first";
    return afford(g, f, road_price(g, index, f));
}

const char *do_build_road(Game *g, int index, int f) {
    const char *e = can_build_road(g, index, f);
    if (e) return e;
    if (tile(g, index)->owner != f) take_land(g, index, f);
    g->world.tiles[index].road = ROAD_ROAD;
    start_job(&g->world.tiles[index], JOB_ROAD, f, ROADS[ROAD_ROAD].days);
    g->factions[f].credits -= road_cost(g, ROAD_ROAD, f);
    return NULL;
}

const char *can_upgrade_road(const Game *g, int index, int f) {
    const Tile *t = tile(g, index);
    if (t->owner != f) return "Not yours";
    if (!t->road || !ROADS[t->road].upgrades_to) return "Cannot be upgraded";
    if (tile_job(t)) return "Work is already under way here";
    return afford(g, f, road_cost(g, ROADS[t->road].upgrades_to, f));
}

const char *do_upgrade_road(Game *g, int index, int f) {
    const char *e = can_upgrade_road(g, index, f);
    if (e) return e;
    Tile *t = &g->world.tiles[index];
    int next = ROADS[t->road].upgrades_to;
    /* It carries as a road until the rail is laid. */
    start_job(t, JOB_RAIL, f, ROADS[next].days);
    g->factions[f].credits -= road_cost(g, next, f);
    return NULL;
}

/* --- Automation ----------------------------------------------------------------------- */

bool upgrade_cost(const Game *g, int index, int *credits, int *parts) {
    const Tile *t = tile(g, index);
    if (!t->building || !BUILDINGS[t->building].upgradable || t->tier + 1 >= TIER_COUNT) return false;
    const TierDef *next = &TIERS[t->tier + 1];
    HouseEffects e;
    house_effects(g, t->owner >= 0 ? t->owner : g->player, &e);
    *credits = (int)js_round(BUILDINGS[t->building].cost * next->upgrade_cost * e.upgrade_factor);
    *parts = next->upgrade_parts;
    return true;
}

/* Machine parts stored in the network of a tile. */
static int parts_near(const Game *g, int index, Production *p) {
    find_networks(g, tile(g, index)->owner, p);
    int k = p->net_of[index];
    double sum = 0;
    if (k < 0) return 0;
    for (int i = 0; i < world_size(&g->world); i++) {
        if (p->net_of[i] == k && tile(g, i)->building) sum += tile(g, i)->stock[RES_PARTS];
    }
    return (int)floor(sum + 1e-6);
}

static Production *scratch_production(void) {
    static Production *p;
    if (!p) p = malloc(sizeof *p);
    return p;
}

const char *can_upgrade(const Game *g, int index, int f) {
    if (tile(g, index)->owner != f) return "Not yours";
    if (tile(g, index)->held) return "Occupied by the enemy";
    int credits, parts;
    if (!upgrade_cost(g, index, &credits, &parts)) return "Cannot be upgraded further";
    if (tile_job(tile(g, index))) return tile_job(tile(g, index)) == JOB_BUILD ? "Still being built" : "Already being upgraded";
    if (tile(g, index)->tier + 1 == TIER_AUTOMATED && g->laws[LAW_ROBOTICS] == ROBOTICS_BANNED) return "The council has banned automation";
    const char *e = afford(g, f, credits);
    if (e) return e;
    int have = parts_near(g, index, scratch_production());
    if (have < parts) return say("Needs %d machine parts in this network, has %d", parts, have);
    return NULL;
}

const char *do_upgrade(Game *g, int index, int f) {
    const char *e = can_upgrade(g, index, f);
    if (e) return e;
    int credits = 0, parts = 0;
    upgrade_cost(g, index, &credits, &parts);
    Tile *t = &g->world.tiles[index];
    /* Paid now; it runs as it was until the work is done. */
    start_job(t, JOB_UPGRADE, f, TIERS[t->tier + 1].upgrade_days);
    g->factions[f].credits -= credits;
    Production *p = scratch_production();
    find_networks(g, f, p);
    int k = p->net_of[index];
    double left = parts;
    for (int i = 0; i < world_size(&g->world) && left > 1e-9; i++) {
        Tile *u = &g->world.tiles[i];
        if (p->net_of[i] != k || !u->building) continue;
        double q = fmin(u->stock[RES_PARTS], left);
        u->stock[RES_PARTS] -= q;
        left -= q;
    }
    /* Parts used up count toward what the planet uses, for prices. */
    g->market.spent[RES_PARTS] += parts;
    return NULL;
}

/* --- Demolishing -------------------------------------------------------------------- */

int demolish_refund(const Game *g, int index) {
    const Tile *t = tile(g, index);
    int cost = t->building ? BUILDINGS[t->building].cost : t->road ? ROADS[t->road].cost : 0;
    return (int)floor(cost * DEMOLISH_REFUND);
}

const char *can_demolish(const Game *g, int index, int f) {
    const Tile *t = tile(g, index);
    if (!t->building && !t->road) return "Nothing to demolish";
    if (t->owner != f) return "Not yours";
    if (t->held) return "Occupied by the enemy";
    return NULL;
}

const char *do_demolish(Game *g, int index, int f) {
    const char *e = can_demolish(g, index, f);
    if (e) return e;
    Tile *t = &g->world.tiles[index];
    Faction *h = &g->factions[f];
    h->credits += demolish_refund(g, index);
    if (t->building) {
        /* Goods stored here move to another building of its network. */
        Production *p = scratch_production();
        find_networks(g, f, p);
        int k = p->net_of[index];
        for (int i = 0; i < world_size(&g->world); i++) {
            Tile *u = &g->world.tiles[i];
            if (i == index || p->net_of[i] != k || !u->building) continue;
            for (int r = 0; r < RES_COUNT; r++) u->stock[r] += t->stock[r];
            break;
        }
        for (int b = 0; b < h->built_count && finished(t); b++) {
            if (h->built[b] != t->building) continue;
            memmove(&h->built[b], &h->built[b + 1], (size_t)(h->built_count - b - 1));
            h->built_count--;
            break;
        }
        t->building = B_NONE;
        t->paused = 0;
        t->tier = TIER_MANUAL;
        memset(t->stock, 0, sizeof t->stock);
    } else {
        t->road = ROAD_NONE;
    }
    end_job(t);
    return NULL;
}

/* --- Surveys and wrecks ----------------------------------------------------------------- */

const char *can_survey(const Game *g, int index, int f) {
    static uint8_t vis[MAP_MAX_TILES];
    fog_visible(g, f, vis);
    if (!vis[index]) return "Out of sight";
    bool all = true;
    for (int i = 0; i < world_size(&g->world) && all; i++) {
        if (hex_distance_i(i, index, g->world.width) <= SURVEY_RADIUS && !knows(g, i, f)) all = false;
    }
    if (all) return "Already surveyed";
    return afford(g, f, SURVEY_COST);
}

const char *do_survey(Game *g, int index, int f) {
    const char *e = can_survey(g, index, f);
    if (e) return e;
    g->factions[f].credits -= SURVEY_COST;
    reveal_area(g, f, index, SURVEY_RADIUS);
    return NULL;
}

const char *can_salvage(const Game *g, int index, int f) {
    const Tile *t = tile(g, index);
    if (t->rare != RARE_WRECK || !knows(g, index, f)) return "No known wreck here";
    if (t->owner != f) return "Claim the land first";
    return afford(g, f, SALVAGE_COST);
}

/* Strips a wreck, once: credits, and machine parts stored at the nearest of
 * the faction's buildings. Its story is told by the screen. */
const char *do_salvage(Game *g, int index, int f) {
    const char *e = can_salvage(g, index, f);
    if (e) return e;
    World *w = &g->world;
    Faction *h = &g->factions[f];
    w->tiles[index].rare = RARE_NONE;
    h->credits += SALVAGE_CREDITS - SALVAGE_COST;
    int best = -1, best_d = 0;
    for (int i = 0; i < world_size(w); i++) {
        if (!w->tiles[i].building || w->tiles[i].owner != f) continue;
        int d = hex_distance_i(i, index, w->width);
        if (best < 0 || d < best_d) best = i, best_d = d;
    }
    if (best >= 0) w->tiles[best].stock[RES_PARTS] += SALVAGE_PARTS;
    h->salvaged++;
    return NULL;
}

/* --- Pausing and orders ---------------------------------------------------------------- */

const char *can_pause(const Game *g, int index, int f) {
    const Tile *t = tile(g, index);
    if (!t->building) return "No building here";
    if (t->owner != f) return "Not yours";
    if (!finished(t)) return "Still being built";
    const BuildingDef *def = &BUILDINGS[t->building];
    bool inputs = false;
    for (int r = 0; r < RES_COUNT; r++) inputs |= def->inputs[r] != 0;
    if (def->housing || (!def->crew && !inputs)) return "Nothing to switch off";
    return NULL;
}

const char *do_set_paused(Game *g, int index, bool paused, int f) {
    const char *e = can_pause(g, index, f);
    if (!e) g->world.tiles[index].paused = paused;
    return e;
}

void do_set_order(Game *g, int r, MarketOrder o, int f) {
    OrderSide *sides[2] = {&o.buy, &o.sell};
    for (int k = 0; k < 2; k++) {
        sides[k]->limit = imax(1, sides[k]->limit);
        sides[k]->per_season = imax(0, sides[k]->per_season);
        sides[k]->stock = imax(0, sides[k]->stock);
    }
    /* Selling must ask more than buying pays, or the two sides would trade with each other. */
    if (o.buy.on && o.sell.on && o.sell.limit <= o.buy.limit) o.sell.limit = o.buy.limit + 1;
    g->factions[f].orders[r] = o;
}
