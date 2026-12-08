/* Playing the Weave (src/sim/weavePlay.ts in the TypeScript game): the second
 * campaign, played from the planet's side. One turn is a year. The forest
 * joined to the heart feeds the Weave biomass, kept in its credits; spores,
 * kept in its influence, carry its will. The houses of newcomers run their
 * colonies four seasons a year with the house campaign's AI and rules, and
 * cut, burn and pollute the forest; the Weave answers them by driving them
 * off, absorbing them or binding them with pacts. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

static int tiles(const Game *g) { return world_size(&g->world); }
static bool forest(const Game *g, int i) { return g->world.tiles[i].terrain == TERRAIN_FOREST; }
/* Forest that still listens: not broken away. */
static bool listening(const Game *g, int i) { return forest(g, i) && !g->play.wild[i]; }
static double clampd(double n, double lo, double hi) { return fmax(lo, fmin(hi, n)); }
static int rand_int(Game *g, int n) { return n > 0 ? (int)floor(game_rand(g) * n) % n : 0; }

static int village_at(const Game *g, int i) {
    for (int k = 0; k < g->clan_count; k++)
        if (g->clans[k].used && !g->clans[k].gone && g->clans[k].village == i) return k;
    return -1;
}

static int live_clans(const Game *g) {
    int n = 0;
    for (int k = 0; k < g->clan_count; k++) n += g->clans[k].used && !g->clans[k].gone;
    return n;
}

static void wlog(Game *g, int section, const char *fmt, ...) {
    WeavePlay *p = &g->play;
    if (p->draft_count[section] >= REPORT_NEWS) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(p->draft[section][p->draft_count[section]++], NEWS_LEN, fmt, ap);
    va_end(ap);
}

/* A house of newcomers, fled or not. */
static bool house(const Game *g, int f) { return f != g->player && f >= 0 && f < g->faction_count && g->factions[f].used; }
static bool on_planet(const Game *g, int f) { return house(g, f) && !g->factions[f].gone; }
bool newcomer(const Game *g, int f) { return on_planet(g, f) && !g->play.absorbed[f]; }

/* Its works: owned hexes with a building. */
static int holdings(const Game *g, int f, int *out) {
    int n = 0;
    for (int i = 0; i < tiles(g); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner == f && t->building) {
            if (out) out[n] = i;
            n++;
        }
    }
    return n;
}

static bool touches_listening(const Game *g, int i) {
    int nb[6], m = hex_neighbors(i, g->world.width, g->world.height, nb);
    for (int k = 0; k < m; k++)
        if (listening(g, nb[k])) return true;
    return false;
}

/* --- Setting up ------------------------------------------------------------------- */

void setup_weave_campaign(Game *g) {
    const World *w = &g->world;
    int n = tiles(g);
    /* The largest forest. */
    static int16_t group[MAP_MAX_TILES];
    static int queue[MAP_MAX_TILES];
    memset(group, -1, sizeof(int16_t) * (size_t)n);
    int best_group = -1, best_size = 0, groups = 0;
    for (int s = 0; s < n; s++) {
        if (group[s] >= 0 || !forest(g, s)) continue;
        int len = 0;
        queue[len++] = s;
        group[s] = (int16_t)groups;
        for (int q = 0; q < len; q++) {
            int nb[6], m = hex_neighbors(queue[q], w->width, w->height, nb);
            for (int k = 0; k < m; k++)
                if (group[nb[k]] < 0 && forest(g, nb[k])) group[nb[k]] = (int16_t)groups, queue[len++] = nb[k];
        }
        if (len > best_size) best_size = len, best_group = groups;
        groups++;
    }
    /* Its heart lies deep in it, as far from the newcomers' landing as that allows. */
    int land = g->factions[g->player].capital, heart = -1, best = -1;
    for (int i = 0; i < n; i++) {
        if (group[i] != best_group || w->tiles[i].owner != NO_OWNER || village_at(g, i) >= 0) continue;
        int depth = 0;
        for (int j = 0; j < n; j++) depth += forest(g, j) && hex_distance_i(i, j, w->width) <= 2;
        int score = depth * 100 + hex_distance_i(i, land, w->width);
        if (score > best) best = score, heart = i;
    }
    g->mystery.heart = (int16_t)heart;
    Faction *you = &g->factions[g->player];
    if (heart >= 0) you->capital = heart;
    you->credits = WP_START_BIOMASS;
    you->influence = WP_START_SPORES;
    /* One network over the planet, it sees everything. */
    for (int i = 0; i < n; i++) g->world.tiles[i].explored |= (uint8_t)(1u << g->player);
}

/* --- The body ------------------------------------------------------------------------ */

int weave_core(const Game *g, uint8_t *out) {
    static uint8_t mark[MAP_MAX_TILES];
    static int queue[MAP_MAX_TILES];
    uint8_t *joined = out ? out : mark;
    int n = tiles(g), heart = g->mystery.heart;
    memset(joined, 0, (size_t)n);
    if (heart < 0 || !forest(g, heart)) return 0;
    int len = 0;
    queue[len++] = heart;
    joined[heart] = 1;
    for (int q = 0; q < len; q++) {
        int nb[6], m = hex_neighbors(queue[q], g->world.width, g->world.height, nb);
        for (int k = 0; k < m; k++)
            if (!joined[nb[k]] && listening(g, nb[k])) joined[nb[k]] = 1, queue[len++] = nb[k];
    }
    return len;
}

int weave_lobes(const Game *g, int16_t *label, int *sizes, int max) {
    static uint8_t joined[MAP_MAX_TILES];
    static int queue[MAP_MAX_TILES];
    int n = tiles(g), count = 0;
    weave_core(g, joined);
    for (int i = 0; i < n; i++) label[i] = -1;
    for (int s = 0; s < n; s++) {
        if (label[s] >= 0 || joined[s] || !listening(g, s)) continue;
        int len = 0;
        queue[len++] = s;
        label[s] = (int16_t)count;
        for (int q = 0; q < len; q++) {
            int nb[6], m = hex_neighbors(queue[q], g->world.width, g->world.height, nb);
            for (int k = 0; k < m; k++)
                if (label[nb[k]] < 0 && !joined[nb[k]] && listening(g, nb[k])) label[nb[k]] = (int16_t)count, queue[len++] = nb[k];
        }
        if (count < max) sizes[count] = len;
        count++;
    }
    return count;
}

int live_organs(const Game *g, int kind, int *out) {
    int n = 0;
    for (int i = 0; i < tiles(g); i++) {
        if (g->world.tiles[i].building != kind || !listening(g, i)) continue;
        if (out) out[n] = i;
        n++;
    }
    return n;
}

static int absorbed_houses(const Game *g) {
    int n = 0;
    for (int f = 0; f < g->faction_count; f++) n += on_planet(g, f) && g->play.absorbed[f];
    return n;
}

void weave_income(const Game *g, int *biomass, int *spores) {
    static int16_t label[MAP_MAX_TILES];
    int sizes[1], joined = weave_core(g, NULL), cut = 0;
    weave_lobes(g, label, sizes, 0);
    for (int i = 0; i < tiles(g); i++) cut += label[i] >= 0;
    *biomass = (int)floor(joined * WP_BIOMASS_PER_FOREST + cut * WP_BIOMASS_PER_LOBE + live_organs(g, B_DIGESTER, NULL) * WP_BIOMASS_PER_DIGESTER);
    *spores = WP_SPORES_BASE + live_organs(g, B_SPORE_TOWER, NULL) * WP_SPORES_PER_TOWER + live_clans(g) * WP_SPORES_PER_CLAN + absorbed_houses(g) * WP_SPORES_PER_ABSORBED;
}

/* --- Growth and organs ----------------------------------------------------------------- */

static char why[96];

static const char *afford(const Game *g, int cost) {
    int have = g->factions[g->player].credits;
    if (have >= cost) return NULL;
    snprintf(why, sizeof why, "Costs %d biomass, you have %d", cost, have);
    return why;
}

const char *can_grow(const Game *g, int index) {
    const Tile *t = &g->world.tiles[index];
    if (t->terrain != TERRAIN_PLAINS) return "The Weave grows only into open plains";
    if (t->building || t->road) {
        if (t->owner == NO_OWNER) return "Something stands here";
        snprintf(why, sizeof why, "Held by %s", g->factions[t->owner].name);
        return why;
    }
    if (!touches_listening(g, index)) return "Must touch your forest";
    return afford(g, WP_GROW_COST);
}

const char *do_grow(Game *g, int index) {
    const char *no = can_grow(g, index);
    if (no) return no;
    /* Empty land a house has claimed is taken back too. */
    g->world.tiles[index].owner = NO_OWNER;
    g->world.tiles[index].terrain = TERRAIN_FOREST;
    g->factions[g->player].credits -= WP_GROW_COST;
    return NULL;
}

const char *can_grow_organ(const Game *g, int index, int kind) {
    if (!is_organ(kind)) return "Not an organ";
    if (g->play.wild[index]) return "This lobe broke away; it no longer listens";
    const Tile *t = &g->world.tiles[index];
    if (t->terrain != TERRAIN_FOREST) return "Organs grow only in your forest";
    if (index == g->mystery.heart) return "Your heart beats here";
    if (t->building) return "An organ already grows here";
    if (village_at(g, index) >= 0) return "A Vael village stands here";
    return afford(g, BUILDINGS[kind].cost);
}

const char *do_grow_organ(Game *g, int index, int kind) {
    const char *no = can_grow_organ(g, index, kind);
    if (no) return no;
    g->world.tiles[index].building = (uint8_t)kind;
    g->world.tiles[index].tier = TIER_MANUAL;
    g->factions[g->player].credits -= BUILDINGS[kind].cost;
    return NULL;
}

/* --- Against the newcomers ---------------------------------------------------------------- */

static int dens_near(const Game *g, int index) {
    int n = 0;
    for (int i = 0; i < tiles(g); i++)
        n += g->world.tiles[i].building == B_DEN && listening(g, i) && hex_distance_i(i, index, g->world.width) <= WP_DEN_RADIUS;
    return n;
}

int overgrow_strength(const Game *g, int index) { return WP_OVERGROW_BASE + dens_near(g, index) * WP_DEN_STRENGTH; }

int holding_defence(const Game *g, int index) {
    int owner = g->world.tiles[index].owner;
    if (!on_planet(g, owner)) return 0;
    bool hall = g->world.tiles[index].building == B_HALL;
    return imax(WP_MIN_DEFENCE, (int)js_round(units_of(g, owner, UNIT_TROOP) * (hall ? WP_HALL_DEFENCE : WP_HOLDING_DEFENCE)));
}

int heart_defence(const Game *g) {
    int heart = g->mystery.heart;
    return WP_HEART_DEFENCE + (heart < 0 ? 0 : dens_near(g, heart) * WP_DEN_STRENGTH) + live_clans(g) * WP_HEART_PER_CLAN;
}

int overgrow_odds(const Game *g, int index) {
    double a = overgrow_strength(g, index), d = holding_defence(g, index);
    /* a × (0.75 + 0.5u) > d  ⇔  u > (d / a − 0.75) / 0.5 */
    return (int)js_round(clampd(1 - (d / a - 0.75) / 0.5, 0, 1) * 100);
}

const char *can_overgrow(const Game *g, int index) {
    int owner = g->world.tiles[index].owner;
    if (!on_planet(g, owner)) return "No holding here";
    if (g->play.absorbed[owner] || g->play.pact[owner]) return "They live with you now";
    if (!touches_listening(g, index)) return "Must touch your forest";
    return afford(g, WP_OVERGROW_COST);
}

/* A house gives up everything it holds and leaves the surface. */
static void abandon(Game *g, int f) {
    for (int i = 0; i < tiles(g); i++) {
        Tile *t = &g->world.tiles[i];
        if (t->owner != f) continue;
        t->building = B_NONE;
        t->tier = TIER_MANUAL;
        t->road = 0;
        t->paused = 0;
        memset(t->stock, 0, sizeof t->stock);
        t->owner = NO_OWNER;
    }
}

/* A house with nothing left on the surface flees to its ships. */
static bool settle_flight(Game *g, int f) {
    Faction *h = &g->factions[f];
    if (!on_planet(g, f) || holdings(g, f, NULL)) return false;
    abandon(g, f);
    h->gone = true;
    kill_units(g, f, -1, UNIT_MAX, -1);
    g->play.pact[f] = false;
    if (g->play.threat_house == f) g->play.threat_house = -1;
    add_chronicle(g, "%s abandoned the planet's surface. Its people fled to the orbiting ships.", h->name);
    return true;
}

const char *do_overgrow(Game *g, int index, bool *won) {
    const char *no = can_overgrow(g, index);
    if (no) return no;
    Tile *t = &g->world.tiles[index];
    int f = t->owner;
    Faction *h = &g->factions[f];
    WeavePlay *p = &g->play;
    g->factions[g->player].credits -= WP_OVERGROW_COST;
    bool taken = overgrow_strength(g, index) * (0.75 + game_rand(g) * 0.5) > holding_defence(g, index);
    if (won) *won = taken;
    if (!taken) {
        p->fear[f] = clampd(p->fear[f] + WP_REPELLED_FEAR, 0, 100);
        p->trust[f] = clampd(p->trust[f] + WP_REPELLED_TRUST, -100, 100);
        add_chronicle(g, "%s beat back the Weave's creatures.", h->name);
        return NULL;
    }
    bool hall = t->building == B_HALL;
    t->owner = NO_OWNER;
    t->building = B_NONE;
    t->tier = TIER_MANUAL;
    t->road = 0;
    t->paused = 0;
    memset(t->stock, 0, sizeof t->stock);
    t->terrain = TERRAIN_FOREST;
    h->credits = imax(0, h->credits - WP_OVERGROW_WEALTH);
    p->fear[f] = clampd(p->fear[f] + WP_OVERGROW_FEAR, 0, 100);
    kill_units(g, f, UNIT_TROOP, 1, index);
    add_chronicle(g, "The Weave overgrew a %s of %s.", hall ? "hall" : "holding", h->name);
    if (hall && p->fear[f] >= WP_FLEE_FEAR) abandon(g, f);
    else if (hall) {
        /* The house moves its seat to its next holding. */
        static int held[MAP_MAX_TILES];
        int n = holdings(g, f, held);
        if (n) {
            g->world.tiles[held[0]].building = B_HALL;
            g->world.tiles[held[0]].tier = TIER_MANUAL;
            h->capital = held[0];
        }
    }
    settle_flight(g, f);
    return NULL;
}

static const char *spend_spores(const Game *g, int f, int cost) {
    if (!on_planet(g, f)) return "That house is gone";
    if (g->play.absorbed[f]) return "Already part of you";
    int have = g->factions[g->player].influence;
    if (have >= cost) return NULL;
    snprintf(why, sizeof why, "Needs %d spores, you have %d", cost, have);
    return why;
}

const char *can_storm(const Game *g, int f) { return spend_spores(g, f, WP_STORM_COST); }

const char *do_storm(Game *g, int f) {
    const char *no = can_storm(g, f);
    if (no) return no;
    Faction *h = &g->factions[f];
    WeavePlay *p = &g->play;
    g->factions[g->player].influence -= WP_STORM_COST;
    h->credits = imax(0, h->credits - WP_STORM_WEALTH);
    kill_share(g, f, UNIT_TROOP, WP_STORM_TROOPS);
    p->fear[f] = clampd(p->fear[f] + WP_STORM_FEAR, 0, 100);
    g->weave.touched[f] = clampd(g->weave.touched[f] + WP_STORM_TOUCHED, 0, 100);
    p->trust[f] = clampd(p->trust[f] + WP_STORM_TRUST, -100, 100);
    return NULL;
}

const char *can_whisper(const Game *g, int f) { return spend_spores(g, f, WP_WHISPER_COST); }

const char *do_whisper(Game *g, int f) {
    const char *no = can_whisper(g, f);
    if (no) return no;
    g->factions[g->player].influence -= WP_WHISPER_COST;
    g->play.trust[f] = clampd(g->play.trust[f] + WP_WHISPER_TRUST, -100, 100);
    g->weave.touched[f] = clampd(g->weave.touched[f] + WP_WHISPER_TOUCHED, 0, 100);
    return NULL;
}

const char *can_offer_pact(const Game *g, int f) {
    if (!on_planet(g, f)) return "That house is gone";
    if (g->play.absorbed[f]) return "Already part of you";
    if (g->play.pact[f]) return "Already bound by a pact";
    if (g->play.trust[f] < WP_PACT_TRUST) {
        snprintf(why, sizeof why, "They must trust you first (trust %d+, now %d)", WP_PACT_TRUST, (int)js_round(g->play.trust[f]));
        return why;
    }
    return spend_spores(g, f, WP_PACT_COST);
}

const char *do_offer_pact(Game *g, int f) {
    const char *no = can_offer_pact(g, f);
    if (no) return no;
    g->factions[g->player].influence -= WP_PACT_COST;
    g->play.pact[f] = true;
    add_chronicle(g, "%s swore a pact with the Weave: it will not cut the forest again.", g->factions[f].name);
    return NULL;
}

void answered(const Game *g, int *fled, int *absorbed, int *pacts, int *total) {
    *fled = *absorbed = *pacts = *total = 0;
    for (int f = 0; f < g->faction_count; f++) {
        if (!house(g, f)) continue;
        (*total)++;
        if (g->factions[f].gone) (*fled)++;
        else if (g->play.absorbed[f]) (*absorbed)++;
        else if (g->play.pact[f]) (*pacts)++;
    }
}

const char *standing(const Game *g, int f) {
    if (g->factions[f].gone) return "fled the surface";
    if (g->play.absorbed[f]) return "absorbed: part of you now";
    if (g->play.pact[f]) return "bound by a pact";
    return "cutting the forest";
}

/* --- The year ------------------------------------------------------------------------------------ */

/* Cuts or burns a forest hex: its organ dies, and creatures in nearby dens bite. */
static void cut_forest(Game *g, int i, int f) {
    Tile *t = &g->world.tiles[i];
    t->terrain = TERRAIN_PLAINS;
    if (is_organ(t->building)) t->building = B_NONE, t->tier = TIER_MANUAL;
    if (dens_near(g, i)) kill_units(g, f, UNIT_TROOP, WP_DEN_LOSSES, i);
    g->play.wild[i] = 0;
}

/* Forest at a house's edge that it might cut: `bare` leaves organs standing. */
static int forest_edge(const Game *g, int f, bool bare, bool unclaimed, int *out) {
    static uint8_t seen[MAP_MAX_TILES];
    static int held[MAP_MAX_TILES];
    memset(seen, 0, (size_t)tiles(g));
    int n = 0, h = holdings(g, f, held);
    for (int k = 0; k < h; k++) {
        int nb[6], m = hex_neighbors(held[k], g->world.width, g->world.height, nb);
        for (int j = 0; j < m; j++) {
            int i = nb[j];
            const Tile *t = &g->world.tiles[i];
            if (seen[i] || !forest(g, i) || i == g->mystery.heart || village_at(g, i) >= 0) continue;
            if ((bare && t->building) || (unclaimed && t->owner != NO_OWNER)) continue;
            seen[i] = 1;
            out[n++] = i;
        }
    }
    return n;
}

static bool may_clear(const Game *g, int f) {
    const WeavePlay *p = &g->play;
    if (p->pact[f] || p->absorbed[f] || p->trust[f] >= WP_CLEAR_TRUST) return false;
    return agenda_of(g, f) != AG_STEWARDS || p->trust[f] < 0;
}

static void house_year(Game *g, int f) {
    Faction *h = &g->factions[f];
    WeavePlay *p = &g->play;
    static int edge[MAP_MAX_TILES];
    /* Out of open land, a house that doesn't fear or respect the forest cuts into it to build. */
    if (may_clear(g, f) && h->credits >= WP_CLEAR_COST && game_rand(g) < WP_EXPAND_CHANCE && ai_land_short(g, f)) {
        int n = forest_edge(g, f, true, true, edge);
        if (n) {
            int i = edge[rand_int(g, n)];
            cut_forest(g, i, f);
            g->world.tiles[i].owner = (int8_t)f;
            h->credits -= WP_CLEAR_COST;
            wlog(g, WLOG_HOUSES, "%s cleared a forest hex to build.", h->name);
        }
    }
    if (!p->pact[f] && !p->absorbed[f]) {
        /* Burning. */
        if ((agenda_of(g, f) == AG_MILITARISTS && p->trust[f] < WP_BURN_TRUST) || (p->fear[f] >= WP_BURN_FEAR && p->trust[f] < 0)) {
            int n = forest_edge(g, f, false, false, edge);
            if (n) {
                cut_forest(g, edge[rand_int(g, n)], f);
                wlog(g, WLOG_HOUSES, "%s burned the forest at its edge.", h->name);
            }
        }
        /* Runoff from its mines and smelters. */
        static int held[MAP_MAX_TILES];
        int n = holdings(g, f, held);
        for (int k = 0; k < n; k++) {
            int b = g->world.tiles[held[k]].building;
            if ((b != B_MINE && b != B_SMELTER) || game_rand(g) >= WP_POLLUTION_CHANCE) continue;
            int nb[6], m = hex_neighbors(held[k], g->world.width, g->world.height, nb), c = 0;
            for (int j = 0; j < m; j++)
                if (forest(g, nb[j]) && !g->world.tiles[nb[j]].building && village_at(g, nb[j]) < 0 && nb[j] != g->mystery.heart) edge[c++] = nb[j];
            if (!c) continue;
            int i = edge[rand_int(g, c)];
            g->world.tiles[i].terrain = TERRAIN_PLAINS;
            p->wild[i] = 0;
            char name[32];
            snprintf(name, sizeof name, "%s", BUILDINGS[b].name);
            for (char *s = name; *s; s++) *s = (char)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
            wlog(g, WLOG_HOUSES, "Runoff from %s's %s killed a forest hex.", h->name, name);
            break;
        }
    }
    /* Marching on the heart. */
    if (p->threat_house == f && g->turn >= p->threat_turn) {
        p->threat_house = -1;
        double attack = units_of(g, f, UNIT_TROOP) * (0.75 + game_rand(g) * 0.5);
        if (attack > heart_defence(g)) {
            g->over = true;
            snprintf(g->over_reason, sizeof g->over_reason, "%s reached the heart of the Weave and burned it. The forests are dying.", h->name);
            add_chronicle(g, "%s burned the heart of the Weave.", h->name);
            wlog(g, WLOG_HOUSES, "%s burned your heart.", h->name);
            return;
        }
        kill_share(g, f, UNIT_TROOP, 0.5);
        p->fear[f] = clampd(p->fear[f] + WP_MARCH_FAIL_FEAR, 0, 100);
        wlog(g, WLOG_HOUSES, "%s's march on the heart broke against your creatures. Half its troops are lost.", h->name);
        add_chronicle(g, "%s marched on the heart of the Weave and was driven back.", h->name);
    } else if (p->threat_house < 0 && !p->pact[f] && !p->absorbed[f] && units_of(g, f, UNIT_TROOP) >= WP_MARCH_TROOPS && years_played(g) >= WP_MARCH_FROM_YEAR) {
        bool angry = p->fear[f] >= WP_MARCH_FEAR || (agenda_of(g, f) == AG_MILITARISTS && p->trust[f] < WP_MILITARIST_TRUST);
        if (angry && game_rand(g) < WP_MARCH_CHANCE) {
            p->threat_house = (int8_t)f;
            p->threat_turn = (int16_t)(g->turn + 4);
            wlog(g, WLOG_HOUSES, "%s is marching on your heart with %d troops. They arrive next year; your heart's defence is %d.", h->name,
                 units_of(g, f, UNIT_TROOP), heart_defence(g));
        }
    }
    p->fear[f] = clampd(p->fear[f] - WP_FEAR_DECAY, 0, 100);
    if (!p->pact[f]) p->trust[f] = p->trust[f] > 0 ? fmax(0, p->trust[f] - WP_TRUST_DRIFT) : fmin(0, p->trust[f] + WP_TRUST_DRIFT);
}

/* How the newcomers' colonists breathe the spores this year. */
static void touched_year(Game *g) {
    static int towers[MAP_MAX_TILES], held[MAP_MAX_TILES];
    int nt = live_organs(g, B_SPORE_TOWER, towers);
    WeavePlay *p = &g->play;
    for (int f = 0; f < g->faction_count; f++) {
        if (!newcomer(g, f)) continue;
        int nh = holdings(g, f, held), near = 0;
        for (int k = 0; k < nt; k++) {
            bool reach = false;
            for (int j = 0; j < nh && !reach; j++) reach = hex_distance_i(towers[k], held[j], g->world.width) <= WP_TOWER_RADIUS;
            near += reach;
        }
        near = imin(WP_TOWERS_PER_HOUSE, near);
        double gain = near * WP_TOWER_TOUCHED;
        bool edge = false;
        for (int j = 0; j < nh && !edge; j++) edge = at_forest_edge(g, held[j]);
        if (edge) gain += WP_EDGE_TOUCHED;
        if (agenda_of(g, f) == AG_TECHNOCRATS) gain *= WP_FILTER_SHARE;
        p->fear[f] = clampd(p->fear[f] + near * WP_TOWER_FEAR, 0, 100);
        double *t = &g->weave.touched[f];
        *t = clampd(js_round((*t + gain - WP_TOUCHED_DECAY) * 10) / 10, 0, 100);
        if (*t >= WP_ABSORBED_AT) {
            p->absorbed[f] = true;
            p->pact[f] = false;
            if (p->threat_house == f) p->threat_house = -1;
            wlog(g, WLOG_TOUCHED, "%s is Touched, every one of them. It belongs to the Weave now.", g->factions[f].name);
            add_chronicle(g, "%s was absorbed into the Weave.", g->factions[f].name);
        }
    }
}

/* Lobes cut off from the heart may break away; broken lobes rejoin once the forest reaches them again. */
static void lobe_year(Game *g) {
    WeavePlay *p = &g->play;
    int n = tiles(g);
    for (int i = 0; i < n; i++)
        if (!forest(g, i)) p->wild[i] = 0;
    /* Wild forest touching the heart's forest comes back, and the lobe with it. */
    static uint8_t joined[MAP_MAX_TILES];
    weave_core(g, joined);
    bool rejoined = false, changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < n; i++) {
            if (!p->wild[i]) continue;
            int nb[6], m = hex_neighbors(i, g->world.width, g->world.height, nb);
            for (int k = 0; k < m; k++)
                if (joined[nb[k]]) {
                    p->wild[i] = 0;
                    joined[i] = 1;
                    changed = rejoined = true;
                    break;
                }
        }
    }
    if (rejoined) wlog(g, WLOG_BODY, "A lobe that broke away has rejoined you.");
    static int16_t label[MAP_MAX_TILES];
    static int sizes[MAP_MAX_TILES];
    int lobes = weave_lobes(g, label, sizes, MAP_MAX_TILES);
    for (int l = 0; l < lobes; l++) {
        if (sizes[l] < WP_LOBE_BREAK_SIZE) continue;
        bool tower = false;
        for (int i = 0; i < n && !tower; i++) tower = label[i] == l && g->world.tiles[i].building == B_SPORE_TOWER;
        if (tower || game_rand(g) >= WP_LOBE_BREAK_CHANCE) continue;
        for (int i = 0; i < n; i++)
            if (label[i] == l) p->wild[i] = 1;
        wlog(g, WLOG_BODY, "A lobe of %d forest hexes, cut off from your heart, has grown its own will and broken away.", sizes[l]);
        add_chronicle(g, "A lobe of the Weave broke away.");
    }
}

static void outcome(Game *g) {
    WeavePlay *p = &g->play;
    if (forest_count(g) < g->weave.initial_forests * WP_LOSE_FOREST_SHARE) {
        g->over = true;
        snprintf(g->over_reason, sizeof g->over_reason, "The newcomers have cut down almost all of the forest. The Weave is dying.");
        return;
    }
    if (p->outcome) return;
    int fled, absorbed, pacts, total;
    answered(g, &fled, &absorbed, &pacts, &total);
    char text[NEWS_LEN];
    if (fled + absorbed + pacts >= total) {
        p->goal_turn = (int16_t)g->turn;
        p->outcome = OUTCOME_ANSWERED;
        const char *how = absorbed >= fled && absorbed >= pacts ? "absorbed" : fled >= pacts ? "driven off" : "bound by pacts";
        snprintf(text, sizeof text, "Every house is answered: %d driven off, %d absorbed, %d bound by pacts. Mostly %s, the newcomers will never again threaten the Weave.", fled, absorbed, pacts, how);
    } else if (years_played(g) >= WP_YEARS) {
        p->outcome = OUTCOME_ENDURED;
        snprintf(text, sizeof text, "%d years have passed and the heart still beats. The Weave has endured the newcomers, though they are still here.", WP_YEARS);
    } else return;
    add_chronicle(g, "%s", text);
    wlog(g, WLOG_BODY, "%s", text);
}

/* The newcomers' families live day by day; the year's report notes a new head. */
void newcomer_families_day(Game *g) {
    for (int f = 0; f < g->faction_count; f++) {
        if (!on_planet(g, f)) continue;
        int head = g->factions[f].head;
        rival_family_day(g, f);
        if (g->factions[f].head == head) continue;
        const Person *lead = head_of(g, f);
        char name[48] = "no one";
        if (lead) full_name(g, lead, name, sizeof name);
        wlog(g, WLOG_HOUSES, "The head of %s died; %s leads it now.", g->factions[f].name, name);
    }
}

void weave_quarter(Game *g) {
    if (g->over) return;
    WeavePlay *p = &g->play;
    /* The newcomers' quarter: each house makes its moves, its colony works, its family lives. */
    newcomer_season(g);
    g->turn += 1;
    for (int f = 0; f < g->faction_count; f++)
        if (on_planet(g, f)) pay_units(g, f, NULL);
    fog_look(g);
    if (g->turn % 4) return;

    /* The Weave's own year. */
    Faction *you = &g->factions[g->player];
    int biomass, spores;
    weave_income(g, &biomass, &spores);
    you->credits += biomass;
    you->influence = imin(WP_SPORES_CAP, you->influence + spores);
    wlog(g, WLOG_BODY, "You grew %d biomass and %d spores.", biomass, spores);
    touched_year(g);
    for (int f = 0; f < g->faction_count && !g->over; f++)
        if (on_planet(g, f)) house_year(g, f);
    lobe_year(g);
    for (int f = 0; f < g->faction_count; f++)
        if (settle_flight(g, f)) wlog(g, WLOG_HOUSES, "%s has abandoned the planet's surface. Its people fled to the orbiting ships.", g->factions[f].name);
    if (!g->over) outcome(g);
    int trees = forest_count(g);
    wlog(g, WLOG_BODY, "Your forest covers %d hexes (%d%% of where you began).", trees, (int)js_round(100.0 * trees / imax(1, g->weave.initial_forests)));
    /* The year's report is done: show it, and start the next. */
    memcpy(p->log, p->draft, sizeof p->log);
    memcpy(p->log_count, p->draft_count, sizeof p->log_count);
    memset(p->draft_count, 0, sizeof p->draft_count);
    p->has_log = true;
}
