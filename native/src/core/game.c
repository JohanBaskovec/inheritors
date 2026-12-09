/* Setting up a campaign, and the rules about land, sight and the ground. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "hex.h"
#include "util.h"

/* --- The calendar ------------------------------------------------------------ */

const char *const MONTH_NAMES[12] = {"January", "February", "March",     "April",   "May",      "June",
                                     "July",    "August",   "September", "October", "November", "December"};
static const int MONTH_DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

Date date_of(int day) {
    if (day < 0) day = 0;
    Date d = {day / DAYS_PER_YEAR + 1, 0, 0};
    int rest = day % DAYS_PER_YEAR;
    while (rest >= MONTH_DAYS[d.month]) rest -= MONTH_DAYS[d.month++];
    d.mday = rest + 1;
    return d;
}

void date_text(int day, char *out, size_t n) {
    Date d = date_of(day);
    snprintf(out, n, "%d %s, year %d", d.mday, MONTH_NAMES[d.month], d.year);
}

double day_share(const Game *g) {
    Date d = date_of(g->day);
    int q = (d.year - 1) * 4 + d.month / 3;
    return 1.0 / (quarter_day(q + 1) - quarter_day(q));
}

void quarter_text(int turn, char *out, size_t n) {
    if (turn < 0) turn = 0;
    snprintf(out, n, "%s to %s, year %d", MONTH_NAMES[turn % 4 * 3], MONTH_NAMES[turn % 4 * 3 + 2], year_of(turn));
}

void span_text(int days, char *out, size_t n) {
    if (days < 0) days = 0;
    int months = (int)floor(days * 12.0 / DAYS_PER_YEAR + 0.5), years = (days + DAYS_PER_YEAR / 2) / DAYS_PER_YEAR;
    if (days < 60) snprintf(out, n, "%d day%s", days, days == 1 ? "" : "s");
    else if (months < 24 || months % 12) snprintf(out, n, "%d months", months);
    else snprintf(out, n, "%d years", years);
}

int quarter_day(int turn) {
    static const int START[4] = {0, 90, 181, 273}; /* 1 January, 1 April, 1 July, 1 October */
    if (turn < 0) turn = 0;
    return turn / 4 * DAYS_PER_YEAR + START[turn % 4];
}

double game_rand(Game *g) {
    Rng r = {g->rng};
    double v = rng_next(&r);
    g->rng = r.state;
    return v;
}

/* --- What lies in the ground ------------------------------------------------- */

/* Smooth noise for richness, so rich and poor ground come in patches. */
static void patches(uint32_t seed, int width, int height, double *out) {
    Rng rng = rng_make(seed ^ 0x51edu);
    const int cell = 3;
    int gw = (int)ceil(width / (double)cell) + 2;
    int gh = (int)ceil(height / (double)cell) + 2;
    double *grid = malloc(sizeof(double) * gw * gh);
    for (int k = 0; k < gw * gh; k++) grid[k] = rng_next(&rng);
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < width; col++) {
            double x = (col + 0.5 * (row & 1)) / cell;
            double y = (row * 0.866) / cell;
            int x0 = (int)floor(x), y0 = (int)floor(y);
            double tx = x - x0, ty = y - y0;
#define G(a, b) grid[(b) * gw + (a)]
            out[row * width + col] = (G(x0, y0) * (1 - tx) + G(x0 + 1, y0) * tx) * (1 - ty) +
                                     (G(x0, y0 + 1) * (1 - tx) + G(x0 + 1, y0 + 1) * tx) * ty;
#undef G
        }
    }
    free(grid);
}

static bool near_any(const World *w, int i, const int *avoid, int n, int r) {
    for (int k = 0; k < n; k++) {
        if (avoid[k] >= 0 && hex_distance_i(i, avoid[k], w->width) <= r) return true;
    }
    return false;
}

void place_deposits(World *w, const int *avoid, int avoid_count) {
    int n = world_size(w);
    double *rich = malloc(sizeof(double) * n);
    patches(w->seed, w->width, w->height, rich);
    for (int i = 0; i < n; i++) {
        Tile *t = &w->tiles[i];
        if (t->terrain == TERRAIN_FOREST) continue;
        if (rich[i] > RICH_ABOVE) t->rich = RICH_RICH;
        /* Every house lands on fair ground: none of it poor. */
        else if (rich[i] < POOR_BELOW && !near_any(w, i, avoid, avoid_count, LAND_START_RADIUS)) t->rich = RICH_POOR;
    }
    free(rich);
    Rng rng = rng_make(w->seed ^ 0x7a11u);
    double scale = (double)n / (48 * 32);
    int *options = malloc(sizeof(int) * n);
    for (int kind = RARE_CRYSTAL; kind < RARE_COUNT; kind++) {
        const RareDef *def = &RARES[kind];
        int count = 0;
        for (int i = 0; i < n; i++) {
            const Tile *t = &w->tiles[i];
            if ((def->terrain & TBIT(t->terrain)) && !t->rare && !t->building && !near_any(w, i, avoid, avoid_count, 2)) options[count++] = i;
        }
        int want = (int)js_round(def->count * scale);
        if (want < 1) want = 1;
        for (int k = 0; k < want && count; k++) {
            int pick = (int)floor(rng_next(&rng) * count);
            w->tiles[options[pick]].rare = (uint8_t)kind;
            memmove(&options[pick], &options[pick + 1], sizeof(int) * (count - pick - 1));
            count--;
        }
    }
    free(options);
}

int rare_good(const Game *g, int index) {
    int r = g->world.tiles[index].rare;
    return r ? RARES[r].resource : -1;
}

/* --- A new campaign ------------------------------------------------------------ */

/* A house lands: `ship` (the player's generator, a rival's hall) on its seat, the land around it claimed. */
static void new_house(Game *g, int f, const char *name, uint32_t color, bool ai, int seat, int ship) {
    Faction *h = &g->factions[f];
    memset(h, 0, sizeof *h);
    h->used = true;
    snprintf(h->name, NAME_LEN, "%s", name);
    h->color = color;
    h->ai = ai;
    h->credits = HOUSE_START_CREDITS;
    h->population = HOUSE_START_POPULATION;
    h->mood = HOUSE_START_MOOD;
    h->capital = seat;
    h->head = -1;
    h->influence = INFLUENCE_START;
    h->member = true;
    h->army.target = -1;
    h->think_day = (int16_t)(1 + f * AI_THINK_SPREAD % (AI_THINK_DAYS - 1));
    /* Every house starts out selling its alloy, whatever the price. */
    h->orders[RES_ALLOY].sell = (OrderSide){true, 1, 0, 0};
    if (f >= g->faction_count) g->faction_count = f + 1;
    World *w = &g->world;
    /* The landed ships: a generator and the food they brought. */
    w->tiles[seat].building = (uint8_t)ship;
    w->tiles[seat].owner = (int8_t)f;
    w->tiles[seat].stock[RES_FOOD] = HOUSE_START_FOOD;
    /* The open land around the landing is the house's, and the ships surveyed it. */
    for (int i = 0; i < world_size(w); i++) {
        if (hex_distance_i(i, seat, w->width) > LAND_START_RADIUS) continue;
        w->tiles[i].surveyed |= (uint8_t)(1u << f);
        if (w->tiles[i].owner == NO_OWNER && w->tiles[i].terrain != TERRAIN_FOREST) w->tiles[i].owner = (int8_t)f;
    }
}

static void shuffle(Game *g, int *list, int n) {
    for (int k = n - 1; k > 0; k--) {
        int j = (int)floor(game_rand(g) * (k + 1));
        int t = list[k];
        list[k] = list[j];
        list[j] = t;
    }
}

/* Open, unforested, unclaimed hexes within 4 of a seat: room to grow. */
static int open_around(const Game *g, int i) {
    const World *w = &g->world;
    int n = 0;
    for (int k = 0; k < world_size(w); k++) {
        const Tile *t = &w->tiles[k];
        if (t->terrain != TERRAIN_FOREST && t->owner == NO_OWNER && hex_distance_i(i, k, w->width) <= 4) n++;
    }
    return n;
}

/* A seat for a rival house: plains away from everyone, with room to grow. The spacing relaxes until one fits. */
static int rival_seat(Game *g, const int *seats, int count) {
    const World *w = &g->world;
    static const int SPACING[5][2] = {{12, 10}, {9, 8}, {6, 5}, {4, 3}, {2, 1}};
    static int options[MAP_MAX_TILES];
    for (int s = 0; s < 5; s++) {
        int from_you = SPACING[s][0], from_others = SPACING[s][1], n = 0;
        for (int i = 0; i < world_size(w); i++) {
            const Tile *t = &w->tiles[i];
            int col = i % w->width, row = i / w->width;
            if (t->terrain != TERRAIN_PLAINS || t->building || t->road || t->owner != NO_OWNER) continue;
            if (col < 1 || row < 1 || col > w->width - 2 || row > w->height - 2) continue;
            if (hex_distance_i(i, g->factions[g->player].capital, w->width) < from_you) continue;
            bool close = false;
            for (int k = 0; k < count && !close; k++) close = hex_distance_i(i, seats[k], w->width) < from_others;
            if (close) continue;
            if (open_around(g, i) < RIVAL_OPEN_AROUND_SEAT * (from_others >= 5 ? 1 : 0.5)) continue;
            options[n++] = i;
        }
        if (n) return options[(int)floor(game_rand(g) * n) % n];
    }
    return -1;
}

/* The four rival houses: each lands like you, with a hall for its ship, a generator, and a founding family. */
static void new_rivals(Game *g, const int *names, const int *beliefs, const int *colors) {
    World *w = &g->world;
    int seats[RIVAL_COUNT], count = 0;
    static uint8_t keep[MAP_MAX_TILES];
    for (int k = 0; k < RIVAL_COUNT; k++) {
        int f = g->faction_count;
        int seat = rival_seat(g, seats, count);
        if (seat < 0) continue;
        seats[count++] = seat;
        /* The same ground you landed on, leaving held land and forest alone. */
        for (int i = 0; i < world_size(w); i++) {
            const Tile *t = &w->tiles[i];
            keep[i] = t->owner != NO_OWNER || t->building || t->road || t->terrain == TERRAIN_FOREST;
        }
        world_prepare_landing(w, seat, keep);
        char name[NAME_LEN];
        snprintf(name, sizeof name, "House %s", HOUSE_NAMES[names[k + 1]]);
        /* Claim the open land first, so the generator lands on the house's own ground. */
        new_house(g, f, name, HOUSE_COLORS[colors[k]], true, seat, B_HALL);
        int nb[6], m = hex_neighbors(seat, w->width, w->height, nb);
        for (int j = 0; j < m; j++) {
            Tile *t = &w->tiles[nb[j]];
            if (t->building || t->road || t->owner != f || !building_fits(B_GENERATOR, t->terrain)) continue;
            t->building = B_GENERATOR;
            t->tier = TIER_MANUAL;
            break;
        }
        found_family(g, f, beliefs[k]);
        /* Among houses, they land with half the soldiers their head wants and train the rest as they grow. */
        int n = (int)js_round((RIVAL_START_TROOPS + temper_aggression(head_of(g, f)) * RIVAL_TROOPS_PER_AGGRESSION) * RIVAL_LANDED_TROOP_SHARE);
        for (int k = 0; k < n; k++) spawn_unit(g, f, UNIT_TROOP, seat);
    }
}

void game_new(Game *g, uint32_t seed) { game_new_campaign(g, seed, CAMPAIGN_HOUSE); }

/* Playing the Weave: the Weave is the first faction, with no land, family or colony of its own. */
static void new_weave_faction(Game *g) {
    Faction *h = &g->factions[0];
    memset(h, 0, sizeof *h);
    h->used = true;
    snprintf(h->name, NAME_LEN, "The Weave");
    h->color = 0x3fd0c9;
    /* Where the newcomers' first ships came down: the houses land away from it, the heart far from it. */
    h->capital = g->world.landing;
    h->head = -1;
    h->army.target = -1;
    g->faction_count = 1;
}

void game_new_campaign(Game *g, uint32_t seed, int campaign) {
    memset(g, 0, sizeof *g);
    world_generate(&g->world, seed, MAP_WIDTH, MAP_HEIGHT);
    g->campaign = (int8_t)campaign;
    g->rng = seed ^ 0x9e3779b9u;
    g->player = 0;
    g->proposal_law = -1;
    g->play.threat_house = -1;
    g->play.goal_turn = -1;
    bool weave = campaign == CAMPAIGN_WEAVE;
    /* The Weave held this land before the newcomers came down. */
    if (weave) world_plant_forests(&g->world, WP_FOREST_THRESHOLD);
    /* The houses of the campaign: names, beliefs and banners, shuffled. */
    int names[HOUSE_NAME_COUNT], beliefs[AGENDA_COUNT], colors[HOUSE_COLOR_COUNT];
    for (int k = 0; k < HOUSE_NAME_COUNT; k++) names[k] = k;
    for (int k = 0; k < AGENDA_COUNT; k++) beliefs[k] = k;
    for (int k = 0; k < HOUSE_COLOR_COUNT; k++) colors[k] = k;
    shuffle(g, names, HOUSE_NAME_COUNT);
    shuffle(g, beliefs, AGENDA_COUNT);
    shuffle(g, colors, HOUSE_COLOR_COUNT);
    char name[NAME_LEN];
    if (weave) new_weave_faction(g);
    else {
        snprintf(name, sizeof name, "House %s", HOUSE_NAMES[names[0]]);
        new_house(g, 0, name, 0xffb347, false, g->world.landing, B_GENERATOR);
        /* Your founding head holds a belief none of the rivals' founders do. */
        found_family(g, 0, beliefs[RIVAL_COUNT % AGENDA_COUNT]);
        const Person *h = head_of(g, 0);
        char head[48];
        full_name(g, h, head, sizeof head);
        add_chronicle(g, "%s landed on %s with the family and %d colonists.", head, g->world.planet, HOUSE_START_POPULATION);
    }
    int rival_beliefs[RIVAL_COUNT], rival_colors[RIVAL_COUNT];
    for (int k = 0; k < RIVAL_COUNT; k++) rival_beliefs[k] = beliefs[k % AGENDA_COUNT], rival_colors[k] = colors[k % HOUSE_COLOR_COUNT];
    new_rivals(g, names, rival_beliefs, rival_colors);
    /* Against the Weave, the houses land with all the troops their heads want. */
    if (weave)
        for (int f = 1; f < g->faction_count; f++) {
            int n = (int)js_round(RIVAL_START_TROOPS + temper_aggression(head_of(g, f)) * RIVAL_TROOPS_PER_AGGRESSION) - units_of(g, f, UNIT_TROOP);
            for (int k = 0; k < n; k++) spawn_unit(g, f, UNIT_TROOP, g->factions[f].capital);
        }
    int seats[FACTION_MAX];
    for (int f = 0; f < g->faction_count; f++) seats[f] = g->factions[f].capital;
    place_deposits(&g->world, seats, g->faction_count);
    for (int r = 0; r < RES_COUNT; r++) {
        if (!res_traded(r)) continue;
        g->market.prices[r] = RESOURCES[r].base_price;
        g->market.history[r][0] = (float)RESOURCES[r].base_price;
    }
    g->market.history_len = 1;
    new_clans(g);
    new_weave(g);
    new_mystery(g);
    if (weave) {
        setup_weave_campaign(g);
        add_chronicle(g, "Ships came down out of the sky, and strangers began to cut the forest.");
    } else refresh_seekers(g);
    g->draft.credits_before = player(g)->credits;
    g->draft.colonists.before = player(g)->population;
    fog_look(g);
}

/* --- Land and sight ------------------------------------------------------------ */

void reveal_area(Game *g, int f, int index, int radius) {
    World *w = &g->world;
    for (int i = 0; i < world_size(w); i++) {
        /* Surveyed ground is also seen: a survey never charts a hex the map still hides. */
        if (hex_distance_i(i, index, w->width) <= radius) w->tiles[i].surveyed |= (uint8_t)(1u << f), w->tiles[i].explored |= (uint8_t)(1u << f);
    }
}

/* The capital, if still held, and every outpost: where claims are priced from. */
static int centres(const Game *g, int f, int *out) {
    const World *w = &g->world;
    int n = 0, cap = g->factions[f].capital;
    if (cap >= 0 && w->tiles[cap].owner == f) out[n++] = cap;
    for (int i = 0; i < world_size(w) && n < 64; i++) {
        if (w->tiles[i].building == B_OUTPOST && w->tiles[i].owner == f) out[n++] = i;
    }
    return n;
}

int centre_distance(const Game *g, int index, int f) {
    int c[64];
    int n = centres(g, f, c), best = 0;
    for (int k = 0; k < n; k++) {
        int d = hex_distance_i(index, c[k], g->world.width);
        if (k == 0 || d < best) best = d;
    }
    return best;
}

int claim_price(const Game *g, int index, int f) {
    int hexes = centre_distance(g, index, f);
    /* From an outpost with a governor, each hex costs half. */
    int ruled[COURT_MAX], n = governed(g, f, ruled, COURT_MAX);
    for (int k = 0; k < n; k++) hexes = imin(hexes, (hex_distance_i(index, ruled[k], g->world.width) + 1) / 2);
    return LAND_CLAIM_BASE + LAND_CLAIM_PER_HEX * hexes;
}

int claim_cost(const Game *g, int index, int f) {
    return g->world.tiles[index].owner == f ? 0 : claim_price(g, index, f);
}

void fog_visible(const Game *g, int f, uint8_t *out) {
    const World *w = &g->world;
    int n = world_size(w);
    static int8_t range[MAP_MAX_TILES];
    static int queue[LAND_CENTRE_SIGHT + 1][MAP_MAX_TILES];
    int qlen[LAND_CENTRE_SIGHT + 1] = {0};
    const int top = LAND_CENTRE_SIGHT > LAND_SIGHT ? LAND_CENTRE_SIGHT : LAND_SIGHT;
    memset(range, -1, (size_t)n);
#define SEED(i, r)                         \
    do {                                   \
        if (range[i] < (r)) {              \
            range[i] = (int8_t)(r);        \
            queue[r][qlen[r]++] = (i);     \
        }                                  \
    } while (0)
    for (int i = 0; i < n; i++) {
        if (w->tiles[i].owner == f) SEED(i, LAND_SIGHT);
    }
    int c[64];
    int nc = centres(g, f, c);
    for (int k = 0; k < nc; k++) SEED(c[k], LAND_CENTRE_SIGHT);
    /* Spies see around the seats they hide in. */
    int court[COURT_MAX], m = courtiers(g, f, court);
    for (int k = 0; k < m; k++) {
        const Person *spy = &g->people[court[k]];
        int seat = spy->post == POST_SPY ? g->factions[spy->post_arg].capital : -1;
        if (seat >= 0) SEED(seat, LAND_CENTRE_SIGHT);
    }
    /* Units see around them. */
    for (int u = 0; u < g->unit_count; u++)
        if (g->units[u].used && g->units[u].owner == f) SEED(g->units[u].at, UNIT_SIGHT);
    for (int r = top; r > 0; r--) {
        for (int q = 0; q < qlen[r]; q++) {
            int i = queue[r][q];
            if (range[i] != r) continue;
            int nb[6], m = hex_neighbors(i, w->width, w->height, nb);
            for (int k = 0; k < m; k++) SEED(nb[k], r - 1);
        }
    }
#undef SEED
    for (int i = 0; i < n; i++) out[i] = range[i] >= 0;
}

void fog_look(Game *g) {
    static uint8_t vis[MAP_MAX_TILES];
    for (int f = 0; f < g->faction_count; f++) {
        if (!g->factions[f].used || g->factions[f].gone) continue;
        fog_visible(g, f, vis);
        for (int i = 0; i < world_size(&g->world); i++) {
            if (vis[i]) g->world.tiles[i].explored |= (uint8_t)(1u << f);
        }
    }
}

/* --- What buildings need and make ------------------------------------------------- */

static bool draws_on_ground(int b) { return b == B_MINE || b == B_PURIFIER || b == B_HYDROPONICS || b == B_EXTRACTOR; }

void recipe_for(const Game *g, int index, int building, int tier, int owner, Recipe *out) {
    const World *w = &g->world;
    const Tile *tile = &w->tiles[index];
    const BuildingDef *def = &BUILDINGS[building];
    /* With automation banned, automated buildings run as mechanized. */
    if (tier == TIER_AUTOMATED && g->laws[LAW_ROBOTICS] == ROBOTICS_BANNED) tier = TIER_MECHANIZED;
    const TierDef *t = &TIERS[def->upgradable ? tier : TIER_MANUAL];
    memset(out, 0, sizeof *out);
    double richness = 1;
    if (draws_on_ground(building) && tile->rich == RICH_POOR) richness = RICH_POOR_FACTOR;
    if (draws_on_ground(building) && tile->rich == RICH_RICH) richness = RICH_RICH_FACTOR;
    int rare = def->deposit ? rare_good(g, index) : -1;
    bool ground_matters = building == B_GENERATOR || building == B_HYDROPONICS || building == B_PURIFIER || building == B_MINE;
    for (int r = 0; r < RES_COUNT; r++) {
        int need = def->inputs[r];
        if (need) out->inputs[r] = (int)js_round(need * (r == RES_POWER ? t->power : t->output));
        int base = r == rare ? EXTRACTOR_OUTPUT : def->outputs[r];
        int ground = base + (ground_matters ? terrain_yield(tile->terrain, building, r) : 0);
        if (ground <= 0) continue;
        int make = (int)js_round((ground > 0 ? ground : 0) * richness);
        if (make) out->outputs[r] = (int)js_round(make * t->output);
    }
    out->inputs[RES_PARTS] += t->upkeep_parts;
    if (def->bonus_neighbor) {
        int nb[6], m = hex_neighbors(index, w->width, w->height, nb), count = 0;
        for (int k = 0; k < m; k++) count += w->tiles[nb[k]].building == def->bonus_neighbor && w->tiles[nb[k]].owner == owner;
        if (count > def->bonus_max) count = def->bonus_max;
        for (int r = 0; r < RES_COUNT; r++) {
            int extra = def->bonus[r] * count;
            out->bonus[r] = extra;
            out->outputs[r] += extra;
        }
    }
    out->crew = (int)ceil(def->crew * t->crew);
    /* A director gets more out of a building with fewer hands. */
    int director = owner >= 0 && tile->owner == owner && tile->building == building ? director_at(g, index) : -1;
    if (director >= 0) {
        int s[SKILL_COUNT];
        effective_skills(&g->people[director], s);
        double share = s[SK_INDUSTRY] * DIRECTOR_PER_INDUSTRY;
        for (int r = 0; r < RES_COUNT; r++)
            if (out->outputs[r]) out->outputs[r] += imax(1, (int)js_round(out->outputs[r] * share));
        if (out->crew > 1) out->crew -= 1;
    }
    out->trade_capacity = (int)js_round(def->trade_capacity * t->output);
    out->pollution = t->pollution;
}

void recipe_at(const Game *g, int index, Recipe *out) {
    const Tile *t = &g->world.tiles[index];
    recipe_for(g, index, t->building, t->tier, t->owner, out);
}

int housing(const Game *g, int f) {
    int homes = HOUSE_BASE_HOUSING;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (finished(t) && t->owner == f) homes += BUILDINGS[t->building].housing;
    }
    return homes;
}

/* --- Work that takes days ------------------------------------------------------------- */

int tile_job(const Tile *t) {
    switch (t->job) {
    case JOB_BUILD:
    case JOB_UPGRADE: return t->building && !is_organ(t->building) ? t->job : JOB_NONE;
    case JOB_ROAD: return t->road ? t->job : JOB_NONE;
    case JOB_RAIL: return t->road && ROADS[t->road].upgrades_to ? t->job : JOB_NONE;
    case JOB_CLEAR:
    case JOB_BURN: return t->terrain == TERRAIN_FOREST ? t->job : JOB_NONE;
    default: return JOB_NONE;
    }
}

bool finished(const Tile *t) { return t->building && tile_job(t) != JOB_BUILD; }

int build_days(int building) { return BUILD_DAYS_BASE + (int)js_round(BUILDINGS[building].cost * BUILD_DAYS_PER_CREDIT); }

void start_job(Tile *t, int job, int by, int days) {
    t->job = (uint8_t)job;
    t->job_by = (int8_t)by;
    t->job_days = t->job_left = (uint16_t)imax(1, days);
}

void end_job(Tile *t) {
    t->job = JOB_NONE;
    t->job_by = NO_OWNER;
    t->job_left = t->job_days = 0;
}

static void finish_job(Game *g, Tile *t, int job) {
    end_job(t);
    switch (job) {
    case JOB_BUILD: {
        Faction *h = t->owner >= 0 && t->owner < g->faction_count ? &g->factions[t->owner] : NULL;
        if (h && h->built_count < BUILT_MAX) h->built[h->built_count++] = t->building;
        break;
    }
    case JOB_UPGRADE:
        if (t->tier + 1 < TIER_COUNT) t->tier++;
        break;
    case JOB_RAIL: t->road = (uint8_t)ROADS[t->road].upgrades_to; break;
    case JOB_CLEAR:
    case JOB_BURN:
        t->terrain = TERRAIN_PLAINS;
        if (is_organ(t->building)) t->building = B_NONE, t->tier = TIER_MANUAL;
        memset(t->stock, 0, sizeof t->stock);
        break;
    default: break;
    }
}

void work_day(Game *g) {
    for (int i = 0; i < world_size(&g->world); i++) {
        Tile *t = &g->world.tiles[i];
        if (!t->job) continue;
        int job = tile_job(t);
        if (!job) end_job(t);
        else if (t->job_left > 1) t->job_left--;
        else finish_job(g, t, job);
    }
}

void total_stock(const Game *g, int f, int out[RES_COUNT]) {
    double sum[RES_COUNT] = {0};
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner != f) continue;
        for (int r = 0; r < RES_COUNT; r++) sum[r] += t->stock[r];
    }
    /* Whole units only: fractions still arriving don't count yet. */
    for (int r = 0; r < RES_COUNT; r++) out[r] = (int)floor(sum[r] + 1e-6);
}
