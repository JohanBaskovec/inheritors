/* The Weave (src/sim/weave.ts, spores.ts and weaveAI.ts in the TypeScript
 * game): the planet's one living mind. It regards every house apart: hurt by
 * pollution, by buildings at its forest's edge and by axes, easing when left
 * alone. Once a year it takes a turn of its own, spending biomass and spores
 * on forest, organs, overgrowth, storms, whispers and pacts. Its spores drift
 * over the colony: breathed long enough, they make people Touched. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

static void news(SeasonReport *rep, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void news(SeasonReport *rep, const char *fmt, ...) {
    if (!rep || rep->weave_count >= REPORT_NEWS) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(rep->weave[rep->weave_count++], NEWS_LEN, fmt, ap);
    va_end(ap);
}

static const char *say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static const char *say(const char *fmt, ...) {
    static char why[96];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(why, sizeof why, fmt, ap);
    va_end(ap);
    return why;
}

static bool is_house(const Game *g, int f) { return f >= 0 && f < FACTION_MAX && f < g->faction_count && g->factions[f].used && !g->factions[f].gone; }
static bool ai_house(const Game *g, int f) { return f != g->player && is_house(g, f); }
static double clamp100(double n) { return fmax(-100, fmin(100, n)); }
static double round1(double n) { return js_round(n * 10) / 10; }
static bool is_forest(const Game *g, int i) { return g->world.tiles[i].terrain == TERRAIN_FOREST; }
static bool near(const Game *g, int a, int b, int r) { return hex_distance_i(a, b, g->world.width) <= r; }
static bool seen(const Game *g, int i) { return (g->world.tiles[i].explored >> g->player) & 1; }
static int tiles(const Game *g) { return world_size(&g->world); }
static int rand_int(Game *g, int n) { return n > 0 ? (int)floor(game_rand(g) * n) % n : 0; }
/* What a storm or an overgrowth costs a house: a share of its credits, up to a cap. */
static int loss(int credits, int cap) { return imin(cap, (int)floor(imax(0, credits) * 0.25)); }

/* --- What it is ----------------------------------------------------------------------------- */

void new_weave(Game *g) {
    Weave *w = &g->weave;
    memset(w, 0, sizeof *w);
    w->initial_forests = forest_count(g);
    w->communed_day = w->called_day = NEVER_DAY;
    /* It starts warmer toward houses whose heads believe in stewardship. */
    for (int f = 0; f < g->faction_count; f++)
        if (ai_house(g, f) && agenda_of(g, f) == AG_STEWARDS) w->regard[f] = WEAVE_STEWARD_START;
}

int forest_count(const Game *g) {
    int n = 0;
    for (int i = 0; i < tiles(g); i++) n += is_forest(g, i);
    return n;
}

int weave_health(const Game *g) {
    if (g->weave.initial_forests <= 0) return 100;
    return imin(100, (int)js_round(100.0 * forest_count(g) / g->weave.initial_forests));
}

double weave_regard(const Game *g, int f) { return f >= 0 && f < FACTION_MAX ? g->weave.regard[f] : 0; }

void shift_weave(Game *g, int f, double amount) {
    if (f < 0 || f >= FACTION_MAX) return;
    g->weave.regard[f] = clamp100(g->weave.regard[f] + amount);
    if (amount < 0) g->weave.memory[f] -= amount;
}

bool weave_pact(const Game *g, int f) { return f >= 0 && f < FACTION_MAX && g->weave.pact_until[f] > g->day; }

const char *weave_mood(double r) {
    if (r <= -60) return "furious";
    if (r <= -25) return "hostile";
    if (r < -5) return "restless";
    if (r <= 5) return "watchful";
    if (r < 25) return "calm";
    if (r < 60) return "welcoming";
    return "kindred";
}

const char *spore_stage(double exposure) {
    if (exposure >= SPORES_TOUCHED_AT) return "the Touched walk among you";
    if (exposure >= SPORES_WHISPERS_AT) return "whispers";
    if (exposure >= SPORES_DREAMS_AT) return "strange dreams";
    return "clean air";
}

/* Buildings that live beside its forest without troubling it. */
static bool gentle(int b) { return b == B_HARVESTER || b == B_BIOLAB || is_organ(b); }

bool at_forest_edge(const Game *g, int index) {
    int nb[6], n = hex_neighbors(index, g->world.width, g->world.height, nb);
    for (int k = 0; k < n; k++)
        if (is_forest(g, nb[k])) return true;
    return false;
}

int edge_buildings(const Game *g, int f, int *out) {
    int n = 0;
    for (int i = 0; i < tiles(g); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner != f || !t->building || gentle(t->building) || !at_forest_edge(g, i)) continue;
        if (out) out[n] = i;
        n++;
    }
    return n;
}

double season_harm(int pollution, int edge) {
    return fmin(WEAVE_MAX_POLLUTION_HARM, pollution * WEAVE_HARM_PER_POLLUTION) + fmin(WEAVE_MAX_EDGE_HARM, edge * WEAVE_HARM_PER_NEIGHBOUR);
}

double building_harm(const Game *g, int index) {
    const Tile *t = &g->world.tiles[index];
    if (!t->building || is_organ(t->building)) return 0;
    Recipe rc;
    recipe_at(g, index, &rc);
    return rc.pollution * WEAVE_HARM_PER_POLLUTION + (!gentle(t->building) && at_forest_edge(g, index) ? WEAVE_HARM_PER_NEIGHBOUR : 0);
}

const char *harvest_blocked(const Game *g, int index) {
    const Tile *t = &g->world.tiles[index];
    if (t->building != B_HARVESTER || !is_house(g, t->owner)) return NULL;
    if (weave_dead(g)) return "the Weave is dead; nothing grows";
    return weave_regard(g, t->owner) < WEAVE_HARVEST_MIN ? "the Weave withholds its growth" : NULL;
}

int organs(const Game *g, int kind, int *out) {
    int n = 0;
    for (int i = 0; i < tiles(g); i++) {
        const Tile *t = &g->world.tiles[i];
        if (!is_organ(t->building) || (kind && t->building != kind) || !is_forest(g, i) || t->owner != NO_OWNER) continue;
        if (out) out[n] = i;
        n++;
    }
    return n;
}

int organ_cap(const Game *g) { return imin(WEAVE_ORGANS_MAX, WEAVE_ORGANS_BASE + g->day / DAYS_PER_YEAR / WEAVE_ORGANS_EVERY); }

static bool near_holding(const Game *g, int i, int f, int r) {
    for (int h = 0; h < tiles(g); h++)
        if (g->world.tiles[h].owner == f && g->world.tiles[h].building && near(g, i, h, r)) return true;
    return false;
}

int towers_near(const Game *g, int f) {
    static int list[MAP_MAX_TILES];
    int n = organs(g, B_SPORE_TOWER, list), count = 0;
    for (int k = 0; k < n; k++) count += near_holding(g, list[k], f, WEAVE_TOWER_RADIUS);
    return imin(WEAVE_TOWERS_PER_HOUSE, count);
}

static int dens_near(const Game *g, int index) {
    static int list[MAP_MAX_TILES];
    int n = organs(g, B_DEN, list), count = 0;
    for (int k = 0; k < n; k++) count += near(g, list[k], index, WEAVE_DEN_RADIUS);
    return count;
}

bool den_reach(const Game *g, int index) { return is_forest(g, index) && dens_near(g, index) > 0; }

bool creatures_hunt(const Game *g, int f, int index) {
    if (weave_dead(g) || !is_house(g, f) || weave_pact(g, f) || weave_regard(g, f) >= WEAVE_CREATURES_AT) return false;
    return den_reach(g, index);
}

void weave_battle(Game *g, int f, int index) {
    if (!weave_dead(g) && is_house(g, f) && is_forest(g, index)) shift_weave(g, f, -WEAVE_BATTLE_HARM);
}

/* --- Axes and fire ------------------------------------------------------------------------- */

void clans_hear_clearing(Game *g, int index, int f, bool anywhere) {
    for (int c = 0; c < g->clan_count; c++) {
        if (!clan_alive(g, c)) continue;
        if (near(g, index, g->clans[c].village, CLAN_NEAR_RADIUS)) shift_clan(g, c, f, -CLAN_CLEAR_NEAR);
        else if (anywhere) shift_clan(g, c, f, -CLAN_CLEAR_ANYWHERE);
    }
}

void break_pact(Game *g, int f) {
    if (!weave_pact(g, f)) return;
    g->weave.pact_until[f] = 0;
    shift_weave(g, f, -SPORES_PACT_BREAK);
    if (f == g->player) add_chronicle(g, "Your house broke its pact with the Weave.");
    else add_chronicle(g, "%s broke its pact with the Weave.", g->factions[f].name);
}

const char *can_clear(const Game *g, int index, bool burn) {
    if (index < 0 || index >= tiles(g)) return "Not forest";
    const Tile *t = &g->world.tiles[index];
    if (t->terrain != TERRAIN_FOREST) return "Not forest";
    if (!seen(g, index)) return "Unexplored";
    if (t->owner != NO_OWNER && t->owner != g->player) return say("Held by %s", g->factions[t->owner].name);
    if (t->building && !is_organ(t->building)) return "Remove the building first";
    if (tile_job(t) == JOB_CLEAR || tile_job(t) == JOB_BURN) return tile_job(t) == JOB_BURN ? "Already burning" : "Already being cleared";
    if (index == g->mystery.heart && !g->mystery.ending) return "The heart of the Weave is not cut down with axes";
    const char *village = village_block(g, index);
    if (village) return village;
    int cost = burn ? WEAVE_BURN_COST : WEAVE_CLEAR_COST;
    if (player_c(g)->credits < cost) return say("Costs %d credits, you have %d", cost, player_c(g)->credits);
    return NULL;
}

const char *do_clear(Game *g, int index, bool burn) {
    const char *why = can_clear(g, index, burn);
    if (why) return why;
    int you = g->player;
    Faction *me = player(g);
    Tile *t = &g->world.tiles[index];
    break_pact(g, you);
    clans_hear_clearing(g, index, you, true);
    bool organ = is_organ(t->building);
    /* The forest falls when the work is done (fire is quick); the Weave feels it from the first blow. */
    start_job(t, burn ? JOB_BURN : JOB_CLEAR, you, burn ? WEAVE_BURN_DAYS : WEAVE_CLEAR_DAYS);
    me->credits -= burn ? WEAVE_BURN_COST : WEAVE_CLEAR_COST;
    bool first_fire = burn && g->weave.memory[you] < 1;
    /* Cutting down one of its organs hurts it twice over. */
    shift_weave(g, you, -(burn ? WEAVE_BURN_HARM : WEAVE_CLEAR_HARM) * (organ ? 2 : 1));
    if (burn) me->pollution += WEAVE_BURN_POLLUTION;
    if (first_fire) add_chronicle(g, "Your house burned the Weave's forest for the first time.");
    return NULL;
}

void raze(Game *g, int index) {
    Tile *t = &g->world.tiles[index];
    t->building = B_NONE;
    t->tier = TIER_MANUAL;
    t->paused = 0;
    memset(t->stock, 0, sizeof t->stock);
}

/* --- Spores ---------------------------------------------------------------------------------- */

double exposure_gain(const Game *g) {
    if (weave_dead(g)) return 0;
    double gain = 0;
    for (int i = 0; i < tiles(g); i++) {
        const Tile *t = &g->world.tiles[i];
        if (!t->building || t->owner != g->player || t->paused) continue;
        Recipe rc;
        recipe_at(g, i, &rc);
        if (t->building == B_HARVESTER) gain += rc.crew * SPORES_PER_HARVESTER_CREW;
        else if (rc.crew && at_forest_edge(g, i)) gain += rc.crew * SPORES_PER_EDGE_CREW;
    }
    gain += towers_near(g, g->player) * WEAVE_TOWER_EXPOSURE;
    /* Hired Vael take the forest jobs; the spores are nothing new to them. */
    return fmax(0, gain - hired_workers(g) * CLAN_SPORES_PER_HIRED);
}

int mask_cost(const Game *g) {
    const Weave *w = &g->weave;
    return (w->masks ? (int)ceil(player_c(g)->population * SPORES_MASK_COST) : 0) + (w->family_masks ? SPORES_FAMILY_MASK_COST : 0);
}

void do_masks(Game *g, bool family, bool on) {
    if (family) g->weave.family_masks = on;
    else g->weave.masks = on;
}

int touched_mood(const Game *g) { return (int)js_round(g->weave.touched_colonists * SPORES_MOOD_PER_TOUCHED); }

static bool breathes(const Game *g, int k) {
    const Person *c = &g->people[k];
    return c->household == g->player && alive(c) && c->fate == FATE_NONE;
}

int touched_voice(const Game *g) {
    for (int k = 0; k < g->people_count; k++)
        if (breathes(g, k) && has_trait(&g->people[k], TR_TOUCHED)) return k;
    return -1;
}

static void spore_season(Game *g, SeasonReport *rep) {
    Weave *w = &g->weave;
    Faction *me = player(g);
    int cost = mask_cost(g);
    if (cost) {
        if (me->credits >= cost) me->credits -= cost;
        else {
            w->masks = w->family_masks = false;
            news(rep, "There was no money for masks; the filters came off.");
        }
    }
    double raw = exposure_gain(g);
    double gain = raw * (w->masks ? SPORES_MASK_SHARE : 1);
    w->exposure = fmax(0, fmin(100, round1(w->exposure + gain - SPORES_DECAY)));

    int most = (int)floor(me->population * SPORES_TOUCHED_SHARE_MAX);
    if (w->exposure >= SPORES_TOUCHED_AT && w->touched_colonists < most && game_rand(g) < SPORES_TOUCH_CHANCE) {
        w->touched_colonists++;
        if (w->touched_colonists == 1) {
            news(rep, "A colonist has begun to speak for the forest. The Touched are among you.");
            add_chronicle(g, "The first of your colonists became Touched.");
        } else news(rep, "Another colonist has become Touched.");
    }
    w->touched_colonists = imin(w->touched_colonists, me->population);
    /* The Touched bring the Weave closer. */
    if (w->touched_colonists) shift_weave(g, g->player, w->touched_colonists * SPORES_REGARD_PER_TOUCHED);

    double family = w->family_masks ? 0 : raw * SPORES_FAMILY_SHARE + (w->exposure >= SPORES_WHISPERS_AT ? 1 : 0);
    for (int k = 0; k < g->people_count; k++) {
        Person *c = &g->people[k];
        if (!breathes(g, k) || has_trait(c, TR_TOUCHED)) continue;
        c->exposure = (float)fmax(0, fmin(SPORES_PERSON_TOUCHED_AT, round1(c->exposure + family - (w->family_masks ? SPORES_DECAY : 0))));
        if (c->exposure < SPORES_PERSON_TOUCHED_AT) continue;
        give_trait(&c->traits, TR_TOUCHED);
        char name[48];
        full_name(g, c, name, sizeof name);
        add_chronicle(g, "%s became Touched: the Weave speaks through %s now.", name, c->sex == SEX_F ? "her" : "him");
        news(rep, "%s has become Touched: the Weave speaks through %s now.", name, c->sex == SEX_F ? "her" : "him");
    }
}

/* --- Communion ----------------------------------------------------------------------------- */

const char *can_commune(const Game *g) {
    if (weave_dead(g)) return "The Weave is silent";
    if (touched_voice(g) < 0) return "Needs a Touched member of the family";
    if (g->day - g->weave.communed_day < SPORES_COMMUNE_EVERY) return "The Weave thinks slowly: once a year";
    for (int k = 0; k < g->event_count; k++)
        if (g->events[k].def == EV_COMMUNE) return "A communion is already under way";
    if (g->event_count >= EVENT_QUEUE) return "Too many matters are waiting";
    return NULL;
}

static Choice *add_choice(PendingEvent *e, const char *label) {
    Choice *c = &e->choices[e->choice_count++];
    snprintf(c->label, sizeof c->label, "%.47s", label);
    return c;
}

static void add_effect(Choice *c, Effect x) {
    if (c->effect_count < CHOICE_EFFECTS) c->effects[c->effect_count++] = x;
}

/* A Touched member of the family sinks into the spores and the Weave answers:
 * pacts, offerings and requests, each with its cost. `opening` when it called. */
static void communion_card(Game *g, const char *opening) {
    int voice = touched_voice(g);
    if (voice < 0) return;
    PendingEvent *e = queue_event(g, EV_COMMUNE, voice);
    if (!e) return;
    Weave *w = &g->weave;
    int you = g->player;
    w->communed_day = g->day;
    double r = weave_regard(g, you);
    snprintf(e->title, sizeof e->title, "Communion");
    const char *memory = w->memory[you] < 20 ? "barely knows your house" : w->memory[you] < 80 ? "remembers every cut your house has made" : "remembers your house as a fire that walks";
    snprintf(e->text, sizeof e->text, "%s%s%s, %d, sinks into the spores. The Weave is %s (%d), its forest at %d%%. It %s.", opening ? opening : "", opening ? " " : "",
             g->people[voice].name, age_of(&g->people[voice], g->day), weave_mood(r), (int)js_round(r), weave_health(g), memory);
    if (!weave_pact(g, you)) {
        Choice *c = add_choice(e, "Swear the pact of the green");
        add_effect(c, (Effect){.kind = EF_WEAVE, .amount = SPORES_PACT_GAIN});
        add_effect(c, (Effect){.kind = EF_PACT, .amount = SPORES_PACT_DAYS});
        snprintf(c->note, sizeof c->note, "Promise not to clear or burn its forest for %d years; breaking it costs %d regard", SPORES_PACT_DAYS / DAYS_PER_YEAR, SPORES_PACT_BREAK);
    }
    static int edge[MAP_MAX_TILES];
    int n = edge_buildings(g, you, edge);
    if (n) {
        int i = edge[rand_int(g, n)];
        char label[64], lower[24];
        snprintf(lower, sizeof lower, "%s", BUILDINGS[g->world.tiles[i].building].name);
        lower[0] = (char)(lower[0] >= 'A' && lower[0] <= 'Z' ? lower[0] + 32 : lower[0]);
        snprintf(label, sizeof label, "Tear down the %s at its edge", lower);
        Choice *c = add_choice(e, label);
        add_effect(c, (Effect){.kind = EF_DESTROY, .who = (int16_t)i});
        add_effect(c, (Effect){.kind = EF_WEAVE, .amount = SPORES_MOVE_GAIN});
    }
    int stock[RES_COUNT];
    total_stock(g, you, stock);
    Choice *give = add_choice(e, "Return biomass to the soil");
    add_effect(give, (Effect){.kind = EF_GOODS, .what = RES_BIOMASS, .amount = -SPORES_OFFERING_BIOMASS});
    add_effect(give, (Effect){.kind = EF_WEAVE, .amount = SPORES_OFFERING_GAIN});
    if (stock[RES_BIOMASS] < SPORES_OFFERING_BIOMASS)
        snprintf(give->locked, sizeof give->locked, "Needs %d biomass in store, you have %d", SPORES_OFFERING_BIOMASS, stock[RES_BIOMASS]);
    Choice *ask = add_choice(e, "Ask for its gifts");
    add_effect(ask, (Effect){.kind = EF_GOODS, .what = RES_BIOMASS, .amount = 15});
    add_effect(ask, (Effect){.kind = EF_GOODS, .what = RES_MEDICINE, .amount = 4});
    add_effect(ask, (Effect){.kind = EF_WEAVE, .amount = -SPORES_GIFTS_COST});
    if (r < SPORES_GIFTS_MIN) snprintf(ask->locked, sizeof ask->locked, "It gives nothing to those it does not trust");
    Choice *listen = add_choice(e, "Only listen");
    snprintf(listen->note, sizeof listen->note, "Nothing is promised");
}

const char *do_commune(Game *g) {
    const char *why = can_commune(g);
    if (why) return why;
    communion_card(g, NULL);
    return NULL;
}

/* --- The computer's houses and the forest ---------------------------------------------------- */

/* A house cuts a forest hex: an organ there dies, dens nearby bite, and the Weave and the Vael remember. */
static void cut(Game *g, int f, int i) {
    Tile *t = &g->world.tiles[i];
    t->terrain = TERRAIN_PLAINS;
    if (is_organ(t->building)) t->building = B_NONE;
    if (dens_near(g, i)) kill_units(g, f, UNIT_TROOP, WEAVE_DEN_LOSSES, i);
    shift_weave(g, f, -WEAVE_CLEAR_HARM);
    clans_hear_clearing(g, i, f, false);
}

/* A computer-run house out of land, or at war with the forest, cuts into it. */
static void house_cuts(Game *g, int f, SeasonReport *rep);

/* Your house never cuts on its own, even played by the computer. */
void ai_forest(Game *g, int f, SeasonReport *rep) {
    if (!weave_dead(g) && ai_house(g, f)) house_cuts(g, f, rep);
}

static void house_cuts(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    if (weave_pact(g, f) || g->weave.touched[f] >= WEAVE_TOUCHED_GENTLE || agenda_of(g, f) == AG_STEWARDS) return;
    if (h->credits < WEAVE_CLEAR_ABOVE + WEAVE_AI_CLEAR_COST) return;
    bool angry = weave_regard(g, f) <= WEAVE_OVERGROW_AT;
    double chance = WEAVE_CLEAR_CHANCE + temper_aggression(head_of(g, f)) * WEAVE_CLEAR_PER_AGGRESSION + (angry ? 0.05 : 0);
    if (game_rand(g) >= chance) return;
    bool short_of_land = !ai_room_to_grow(g, f);
    if (!short_of_land && !angry) return;
    int best = -1;
    double top = -INFINITY;
    for (int i = 0; i < tiles(g); i++) {
        const Tile *t = &g->world.tiles[i];
        if (!is_forest(g, i) || t->owner != NO_OWNER || clan_at(g, i) >= 0 || i == g->mystery.heart) continue;
        int nb[6], n = hex_neighbors(i, g->world.width, g->world.height, nb);
        bool edge = false;
        for (int k = 0; k < n && !edge; k++) edge = g->world.tiles[nb[k]].owner == f;
        if (!edge) continue;
        double score = (t->building ? -1 : 0) + game_rand(g) * 0.5;
        if (score > top) top = score, best = i;
    }
    if (best < 0) return;
    cut(g, f, best);
    if (short_of_land) g->world.tiles[best].owner = (int8_t)f;
    h->credits -= WEAVE_AI_CLEAR_COST;
    if (seen(g, best)) news(rep, "%s %s.", h->name, short_of_land ? "cut down the forest at its edge to build" : "burned the forest at its edge");
}

/* --- Its year ------------------------------------------------------------------------------- */

static void touched_year(Game *g) {
    for (int f = 0; f < g->faction_count; f++)
        if (ai_house(g, f)) g->weave.touched[f] = fmax(0, fmin(100, round1(g->weave.touched[f] + towers_near(g, f) * WEAVE_TOWER_TOUCHED - WEAVE_TOUCHED_DECAY)));
}

/* Houses it hates answer as their heads would: the peaceable and the stewards make offerings; the warlike burn (house_cuts). */
static void offerings(Game *g, SeasonReport *rep) {
    for (int f = 0; f < g->faction_count; f++) {
        Faction *h = &g->factions[f];
        if (!ai_house(g, f) || weave_regard(g, f) > WEAVE_STORM_AT || h->credits < WEAVE_OFFERING_ABOVE) continue;
        if (agenda_of(g, f) != AG_STEWARDS && temper_aggression(head_of(g, f)) >= WEAVE_OFFERING_AGGRESSION) continue;
        h->credits -= WEAVE_OFFERING_COST;
        shift_weave(g, f, WEAVE_OFFERING_GAIN);
        if (h->capital >= 0 && seen(g, h->capital)) news(rep, "%s made offerings at the forest's edge to calm the Weave.", h->name);
    }
}

static void pacts(Game *g, SeasonReport *rep) {
    Weave *w = &g->weave;
    for (int f = 0; f < g->faction_count; f++) {
        if (!is_house(g, f) || !w->pact_until[f] || w->pact_until[f] > g->day) continue;
        w->pact_until[f] = 0;
        if (f == g->player) news(rep, "Your pact with the Weave has run out.");
        else news(rep, "The pact between the Weave and %s has run out.", g->factions[f].name);
    }
    for (int f = 0; f < g->faction_count; f++) {
        if (!ai_house(g, f)) continue;
        Faction *h = &g->factions[f];
        if (weave_pact(g, f)) {
            h->credits += WEAVE_PACT_GIFT;
            continue;
        }
        double r = weave_regard(g, f);
        bool willing = agenda_of(g, f) == AG_STEWARDS || w->touched[f] >= 30 || r >= 70;
        if (r < WEAVE_PACT_AT || !willing || w->spores < WEAVE_PACT_COST) continue;
        w->spores -= WEAVE_PACT_COST;
        w->pact_until[f] = g->day + WEAVE_PACT_DAYS;
        news(rep, "%s has sworn a pact with the Weave: it will not cut the forest, and the forest feeds it.", h->name);
        add_chronicle(g, "%s swore a pact with the Weave.", h->name);
    }
}

/* When it has something to say and you have a voice that hears it, it calls you to communion. */
static void call_you(Game *g) {
    Weave *w = &g->weave;
    int you = g->player;
    if (g->day - w->called_day < WEAVE_CALL_EVERY || can_commune(g)) return;
    double r = weave_regard(g, you);
    bool warm = r >= WEAVE_FRIENDLY_AT && !weave_pact(g, you);
    bool angry = r <= WEAVE_HOSTILE_AT && edge_buildings(g, you, NULL) > 0;
    if (!warm && !angry) return;
    w->called_day = g->day;
    communion_card(g, warm ? "The Weave reaches for your house: it wants something from you, and has something to give."
                           : "The Weave reaches for your house in anger. It wants your buildings gone from its edge.");
}

/* The house it hates most, at or below `below`, other than `spared`, or -1. */
static int most_hated(const Game *g, double below, int spared, bool need_targets);

/* What a house holds that its creatures can reach: works at the forest's edge
 * that trouble it, outlying ones, never a seat nor what keeps a house's people
 * alive. The most automated first: they poison it most. */
static int overgrow_targets(const Game *g, int f, int *out) {
    static int edge[MAP_MAX_TILES];
    int n = edge_buildings(g, f, edge), count = 0, worst = -1;
    int seat = g->factions[f].capital;
    for (int k = 0; k < n; k++) {
        int i = edge[k], b = g->world.tiles[i].building;
        if (i == seat || b == B_HALL || b == B_HABITAT || b == B_HYDROPONICS || b == B_PURIFIER || b == B_GENERATOR) continue;
        /* Touching at most one other building or road of the house: taking it never cuts a network in two. */
        int nb[6], m = hex_neighbors(i, g->world.width, g->world.height, nb), links = 0;
        for (int j = 0; j < m; j++) {
            const Tile *u = &g->world.tiles[nb[j]];
            links += u->owner == f && (u->building || u->road);
        }
        if (links > 1) continue;
        int tier = g->world.tiles[i].tier;
        if (tier > worst) worst = tier, count = 0;
        if (tier == worst) {
            if (out) out[count] = i;
            count++;
        }
    }
    return count;
}

static int most_hated(const Game *g, double below, int spared, bool need_targets) {
    int best = -1;
    for (int f = 0; f < g->faction_count; f++) {
        if (!is_house(g, f) || f == spared || weave_regard(g, f) > below || weave_pact(g, f)) continue;
        if (need_targets && !overgrow_targets(g, f, NULL)) continue;
        if (best < 0 || weave_regard(g, f) < weave_regard(g, best)) best = f;
    }
    return best;
}

static int creature_strength(const Game *g, int index) { return WEAVE_OVERGROW_BASE + dens_near(g, index) * WEAVE_DEN_STRENGTH; }

static int edge_guard(const Game *g, int index) {
    int owner = g->world.tiles[index].owner;
    return is_house(g, owner) ? imax(WEAVE_MIN_DEFENCE, (int)js_round(units_near(g, owner, index, 3) * WEAVE_HOLDING_DEFENCE)) : 0;
}

/* Forest an organ could grow on. */
static bool organ_spot(const Game *g, int i) {
    const Tile *t = &g->world.tiles[i];
    return is_forest(g, i) && !t->building && t->owner == NO_OWNER && clan_at(g, i) < 0 && i != g->mystery.heart;
}

static void grow_organ(Game *g, int i, int kind) {
    Tile *t = &g->world.tiles[i];
    t->building = (uint8_t)kind;
    t->tier = TIER_MANUAL;
    memset(t->stock, 0, sizeof t->stock);
    g->weave.biomass -= BUILDINGS[kind].cost;
}

static int pick_target(Game *g, const int *targets, int n) {
    int best = targets[0];
    double top = -INFINITY;
    for (int k = 0; k < n; k++) {
        double s = creature_strength(g, targets[k]) - edge_guard(g, targets[k]) + game_rand(g) * 0.5;
        if (s > top) top = s, best = targets[k];
    }
    return best;
}

static void overgrowth(Game *g, SeasonReport *rep) {
    Weave *w = &g->weave;
    int you = g->player;
    int enemy = most_hated(g, WEAVE_OVERGROW_AT, -1, true);
    if (enemy < 0) return;
    static int targets[MAP_MAX_TILES];
    int n = overgrow_targets(g, enemy, targets);
    int target = pick_target(g, targets, n);
    /* Too strong for its creatures: it grows a den at the holding's edge first. */
    if (creature_strength(g, target) * 1.25 <= edge_guard(g, target) || !dens_near(g, target)) {
        int spot = -1;
        double top = -INFINITY;
        for (int i = 0; i < tiles(g); i++) {
            if (!organ_spot(g, i)) continue;
            int beside = 0, reach = 0;
            for (int k = 0; k < n; k++) beside += near(g, i, targets[k], 1), reach += near(g, i, targets[k], WEAVE_DEN_RADIUS);
            if (!beside) continue;
            double s = reach + game_rand(g) * 0.5;
            if (s > top) top = s, spot = i;
        }
        if (spot >= 0 && w->biomass >= BUILDINGS[B_DEN].cost + WEAVE_OVERGROW_COST) {
            grow_organ(g, spot, B_DEN);
            if (enemy == you) news(rep, "Something is growing in the forest at the edge of your land: a creature den.");
            else if (seen(g, spot)) news(rep, "Something is growing in the forest at the edge of %s's land: a creature den.", g->factions[enemy].name);
            target = pick_target(g, targets, n);
        }
    }
    if (w->biomass < WEAVE_OVERGROW_COST) return;
    w->biomass -= WEAVE_OVERGROW_COST;
    Tile *t = &g->world.tiles[target];
    Faction *h = &g->factions[enemy];
    char what[32];
    snprintf(what, sizeof what, "%s", BUILDINGS[t->building].name);
    if (what[0] >= 'A' && what[0] <= 'Z') what[0] = (char)(what[0] + 32);
    kill_units(g, enemy, UNIT_TROOP, 1, target);
    if (creature_strength(g, target) * (0.75 + game_rand(g) * 0.5) > edge_guard(g, target)) {
        raze(g, target);
        t->road = ROAD_NONE;
        t->owner = NO_OWNER;
        t->terrain = TERRAIN_FOREST;
        h->credits -= loss(h->credits, WEAVE_OVERGROW_WEALTH);
        if (enemy == you) {
            news(rep, "The Weave's roots and creatures overgrew your %s. The hex is forest again.", what);
            add_chronicle(g, "The Weave overgrew a %s of your house.", what);
        } else {
            if (seen(g, target)) news(rep, "The Weave overgrew %s's %s.", h->name, what);
            add_chronicle(g, "The Weave overgrew a %s of %s.", what, h->name);
        }
    } else if (enemy == you) news(rep, "The Weave's creatures came for your %s; your troops beat them back, losing one of their own.", what);
    else if (seen(g, target)) news(rep, "%s beat back the Weave's creatures at its %s.", h->name, what);
}

/* A spore storm on the house it hates most. Returns that house, or -1. */
static int storm(Game *g, SeasonReport *rep, int spared) {
    Weave *w = &g->weave;
    int enemy = most_hated(g, WEAVE_STORM_AT, spared, false);
    if (enemy < 0 || w->spores < WEAVE_STORM_COST) return -1;
    w->spores -= WEAVE_STORM_COST;
    Faction *h = &g->factions[enemy];
    h->credits -= loss(h->credits, WEAVE_STORM_WEALTH);
    kill_share(g, enemy, UNIT_TROOP, WEAVE_STORM_TROOPS);
    if (enemy == g->player) {
        w->exposure = fmin(100, w->exposure + SPORES_STORM_EXPOSURE);
        news(rep, "A spore storm rolled out of the forest over your land: work stopped, troops fell sick, and everyone breathed the spores (exposure +%d).",
             SPORES_STORM_EXPOSURE);
    } else if (h->capital >= 0 && seen(g, h->capital)) news(rep, "A spore storm rolled out of the forest over %s's land.", h->name);
    return enemy;
}

/* Whispers to the two houses it likes best: a gift of the forest, and their people grow Touched. */
static void whispers(Game *g, SeasonReport *rep) {
    Weave *w = &g->weave;
    int friends[FACTION_MAX], n = 0;
    for (int f = 0; f < g->faction_count; f++)
        if (is_house(g, f) && weave_regard(g, f) >= WEAVE_WHISPER_AT) friends[n++] = f;
    for (int a = 1; a < n; a++)
        for (int b = a; b > 0 && weave_regard(g, friends[b]) > weave_regard(g, friends[b - 1]); b--) {
            int t = friends[b];
            friends[b] = friends[b - 1], friends[b - 1] = t;
        }
    for (int k = 0; k < imin(n, 2); k++) {
        int f = friends[k];
        if (w->spores < WEAVE_WHISPER_COST) return;
        w->spores -= WEAVE_WHISPER_COST;
        if (f == g->player) {
            w->exposure = fmin(100, w->exposure + WEAVE_WHISPER_EXPOSURE);
            char line[NEWS_LEN] = "The forest whispers to your colonists in their sleep.";
            bool any = false;
            for (int o = 0; o < g->faction_count; o++) {
                if (!ai_house(g, o) || fabs(weave_regard(g, o)) < 25) continue;
                size_t len = strlen(line);
                snprintf(line + len, sizeof line - len, "%s%s toward %s", any ? ", " : " It is ", weave_mood(weave_regard(g, o)), g->factions[o].name);
                any = true;
            }
            if (any && strlen(line) + 1 < sizeof line) strcat(line, ".");
            news(rep, "%s", line);
        } else {
            g->factions[f].credits += WEAVE_WHISPER_GIFT;
            w->touched[f] = fmin(100, w->touched[f] + WEAVE_WHISPER_TOUCHED);
        }
    }
}

static void grow_organs(Game *g) {
    Weave *w = &g->weave;
    if (organs(g, B_NONE, NULL) >= organ_cap(g)) return;
    int kind = organs(g, B_SPORE_TOWER, NULL) <= organs(g, B_DIGESTER, NULL) ? B_SPORE_TOWER : B_DIGESTER;
    if (w->biomass < BUILDINGS[kind].cost + WEAVE_RESERVE) return;
    static int held[MAP_MAX_TILES], grown[MAP_MAX_TILES];
    int nh = 0, ng = organs(g, B_NONE, grown);
    for (int i = 0; i < tiles(g); i++)
        if (is_house(g, g->world.tiles[i].owner) && g->world.tiles[i].building) held[nh++] = i;
    int spot = -1;
    double top = -INFINITY;
    for (int i = 0; i < tiles(g); i++) {
        if (!organ_spot(g, i)) continue;
        double s;
        if (kind == B_SPORE_TOWER) {
            /* Where its spores reach the most holdings, of houses it loves or hates alike. */
            int reach = 0;
            bool crowded = false;
            for (int k = 0; k < nh; k++) reach += near(g, i, held[k], WEAVE_TOWER_RADIUS);
            for (int k = 0; k < ng && !crowded; k++) crowded = near(g, i, grown[k], 1);
            s = reach - (crowded ? 2 : 0);
        } else {
            /* Deep in the forest, away from everyone. */
            int nb[6], m = hex_neighbors(i, g->world.width, g->world.height, nb), wood = 0, close = 0;
            for (int k = 0; k < m; k++) wood += is_forest(g, nb[k]);
            for (int k = 0; k < nh; k++) close += near(g, i, held[k], 3);
            s = wood - close;
        }
        s += game_rand(g) * 0.5;
        if (s > top) top = s, spot = i;
    }
    if (spot >= 0) grow_organ(g, spot, kind);
}

static bool claimed(const Tile *t) { return t->owner != NO_OWNER || t->building || t->road; }

static void grow_forest(Game *g, SeasonReport *rep) {
    Weave *w = &g->weave;
    int grown = 0, last = -1;
    while (grown < WEAVE_GROW_MAX && w->biomass >= WEAVE_GROW_COST + WEAVE_RESERVE) {
        int spot = -1;
        double top = -INFINITY;
        for (int i = 0; i < tiles(g); i++) {
            const Tile *t = &g->world.tiles[i];
            if (t->terrain != TERRAIN_PLAINS || claimed(t) || clan_at(g, i) >= 0) continue;
            int nb[6], m = hex_neighbors(i, g->world.width, g->world.height, nb), wood = 0;
            bool taken = false;
            for (int k = 0; k < m; k++) wood += is_forest(g, nb[k]), taken |= claimed(&g->world.tiles[nb[k]]);
            if (taken || !wood) continue;
            double s = wood + game_rand(g) * 0.5;
            if (s > top) top = s, spot = i;
        }
        if (spot < 0) break;
        g->world.tiles[spot].terrain = TERRAIN_FOREST;
        w->biomass -= WEAVE_GROW_COST;
        grown++, last = spot;
    }
    if (grown && seen(g, last)) news(rep, "The Weave grew its forest into open land.");
}

static void weave_year(Game *g, SeasonReport *rep) {
    Weave *w = &g->weave;
    int alive_clans = 0;
    for (int c = 0; c < g->clan_count; c++) alive_clans += clan_alive(g, c);
    w->biomass += (int)floor(forest_count(g) * WEAVE_BIOMASS_PER_FOREST + organs(g, B_DIGESTER, NULL) * WEAVE_BIOMASS_PER_DIGESTER);
    w->spores = imin(WEAVE_SPORES_CAP, w->spores + WEAVE_SPORES_BASE + organs(g, B_SPORE_TOWER, NULL) * WEAVE_SPORES_PER_TOWER + alive_clans * WEAVE_SPORES_PER_CLAN);
    touched_year(g);
    offerings(g, rep);
    pacts(g, rep);
    call_you(g);
    /* A young Weave grows its first organs before it fights. */
    if (organs(g, B_NONE, NULL) < WEAVE_ORGANS_BASE) grow_organs(g);
    overgrowth(g, rep);
    if (w->biomass >= WEAVE_SECOND_OVERGROW) overgrowth(g, rep);
    int struck = storm(g, rep, -1);
    if (struck >= 0 && w->spores >= WEAVE_SECOND_STORM) storm(g, rep, struck);
    whispers(g, rep);
    grow_organs(g);
    grow_forest(g, rep);
}

/* --- The season -------------------------------------------------------------------------------- */

void weave_season(Game *g, SeasonReport *rep) {
    if (weave_dead(g)) return;
    Weave *w = &g->weave;
    int you = g->player;
    int health = weave_health(g);
    /* Every house: hurt by its smoke and its buildings at the edge, easing when it leaves the forest be. */
    for (int f = 0; f < g->faction_count; f++) {
        if (!is_house(g, f)) continue;
        double before = w->regard[f];
        double harm = season_harm(g->factions[f].last_pollution, edge_buildings(g, f, NULL)) + (health < WEAVE_DESPERATE_HEALTH ? WEAVE_DESPERATE_HARM : 0);
        shift_weave(g, f, -harm);
        double r = w->regard[f] + (f == you ? 0 : w->touched[f] * WEAVE_REGARD_PER_TOUCHED);
        double cap = weave_pact(g, f) ? 100 : WEAVE_CALM_CAP;
        if (r < cap) r = fmin(cap, r + WEAVE_CALM);
        w->regard[f] = round1(clamp100(r));
        if (f == you) w->last_change = round1(w->regard[f] - before);
    }
    /* Its forest creeps into empty land while it is healthy. */
    if (health >= WEAVE_SPREAD_HEALTH) {
        int spread = 0, last = -1;
        for (int i = 0; i < tiles(g) && spread < WEAVE_SPREAD_MAX; i++) {
            if (!is_forest(g, i) || game_rand(g) >= WEAVE_SPREAD_CHANCE) continue;
            int nb[6], m = hex_neighbors(i, g->world.width, g->world.height, nb), open[6], no = 0;
            for (int k = 0; k < m; k++) {
                const Tile *t = &g->world.tiles[nb[k]];
                if (t->terrain == TERRAIN_PLAINS && !claimed(t) && clan_at(g, nb[k]) < 0) open[no++] = nb[k];
            }
            if (!no) continue;
            last = open[rand_int(g, no)];
            g->world.tiles[last].terrain = TERRAIN_FOREST;
            spread++;
        }
        if (spread && seen(g, last)) news(rep, "The Weave's forest crept into a new hex.");
    }
    /* It thinks slowly: once a year, each spring, it takes its turn. */
    if (date_of(g->day).month < 3) weave_year(g, rep);
    spore_season(g, rep);
}
