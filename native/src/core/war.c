/* War between any two factions (src/sim/war.ts and federation.ts in the
 * TypeScript game). A war has two sides, each led by the faction that started
 * it or was attacked, with allies who joined. The fighting is done by units on
 * the map (units.c): this file starts wars, keeps their score, makes peace and
 * runs the federation, and lets the computer's houses choose their wars.
 * Members of the federation never fight each other: a house leaves it first. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "hex.h"
#include "util.h"

#define BIT(f) ((uint8_t)(1u << (f)))

static bool in_play(const Game *g, int f) { return f >= 0 && f < g->faction_count && g->factions[f].used && !g->factions[f].gone; }

static void news(SeasonReport *rep, const char *fmt, ...) {
    if (!rep || rep->war_count >= REPORT_NEWS) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(rep->war[rep->war_count++], NEWS_LEN, fmt, ap);
    va_end(ap);
}

/* "your house" or "House Volkov" */
static const char *name_of(const Game *g, int f, bool capital) {
    if (f == g->player) return capital ? "Your house" : "your house";
    return g->factions[f].name;
}

static double aggression(const Game *g, int f) {
    const Person *h = head_of(g, f);
    return h ? temper_aggression(h) : 0;
}

static int buildings(const Game *g, int f) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++) n += g->world.tiles[i].owner == f && g->world.tiles[i].building;
    return n;
}

static int lower(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static const char *building_lower(int b) {
    static char out[4][32];
    static int k;
    k = (k + 1) % 4;
    snprintf(out[k], sizeof out[k], "%s", BUILDINGS[b].name);
    out[k][0] = (char)lower(out[k][0]);
    return out[k];
}

/* --- Who fights whom ------------------------------------------------------------------------ */

const War *war_between_c(const Game *g, int a, int b) {
    for (int k = 0; k < WAR_MAX; k++) {
        const War *w = &g->wars[k];
        if (w->on && (foes_in(w, a) >> b & 1)) return w;
    }
    return NULL;
}

War *war_between(Game *g, int a, int b) { return (War *)war_between_c(g, a, b); }

static War *war_by_id(Game *g, int id) {
    for (int k = 0; k < WAR_MAX; k++)
        if (g->wars[k].on && g->wars[k].id == id) return &g->wars[k];
    return NULL;
}

int wars_of(const Game *g, int f) {
    int n = 0;
    for (int k = 0; k < WAR_MAX; k++) n += g->wars[k].on && in_war(&g->wars[k], f);
    return n;
}

uint8_t enemies_of(const Game *g, int f) {
    uint8_t out = 0;
    for (int k = 0; k < WAR_MAX; k++)
        if (g->wars[k].on) out |= foes_in(&g->wars[k], f);
    return out;
}

bool in_truce(const Game *g, int a, int b) { return g->truce[a][b] > g->day; }

static void add_score(War *w, int f, int n) { w->score = imax(-100, imin(100, w->score + ((w->defenders >> f) & 1 ? -n : n))); }

/* Occupied holdings: counted, ceded at peace, or handed back (below). */
static int count_held(const Game *g, uint8_t winners, uint8_t losers);
static int cede_held(Game *g, uint8_t winners, uint8_t losers);
static void release_held(Game *g, uint8_t a, uint8_t b);

/* --- Armies --------------------------------------------------------------------------------- */

const Person *commander_of(const Game *g, int f) {
    int c = g->factions[f].army.commander;
    return c >= 0 && c < g->people_count && alive(&g->people[c]) ? &g->people[c] : NULL;
}

double command_of(const Game *g, int f) {
    const Person *c = commander_of(g, f);
    double minister = war_minister_bonus(g, f);
    if (!c) return 1 + minister;
    int s[SKILL_COUNT];
    effective_skills(c, s);
    return 1 + s[SK_WAR] * COMMAND_PER_WAR + minister;
}

double field_strength(const Game *g, int f) {
    /* Your allied clans count beside your army, in the eyes of others. */
    return army_strength(g, f) + (f == g->player ? ally_strength(g) * command_of(g, f) : 0);
}

int troop_target(const Game *g, int f) {
    double grown = fmin(1, buildings(g, f) / (double)RIVAL_FULL_TROOPS_AT);
    return (int)js_round((RIVAL_START_TROOPS + aggression(g, f) * RIVAL_TROOPS_PER_AGGRESSION) * grown);
}

static char why_buf[128];
static const char *say(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(why_buf, sizeof why_buf, fmt, ap);
    va_end(ap);
    return why_buf;
}

bool can_command(const Game *g, int who) {
    if (who < 0 || who >= g->people_count) return false;
    const Person *c = &g->people[who];
    return alive(c) && c->household == g->player && age_of(c, g->day) >= ADULT_AGE && (c->fate != FATE_ROBOT || g->laws[LAW_UNDYING] != UNDYING_NONE);
}

const char *do_set_commander(Game *g, int who) {
    if (who >= 0 && !can_command(g, who)) return "They cannot lead the army";
    /* Leading the army is a post of its own. */
    if (who >= 0 && g->people[who].post) release_post(g, who);
    player(g)->army.commander = who;
    return NULL;
}

/* --- Going to war ---------------------------------------------------------------------------- */

void federation_joins(Game *g, int war_id, SeasonReport *rep) {
    War *w = war_by_id(g, war_id);
    if (!w) return;
    for (int f = 0; f < g->faction_count; f++)
        if (in_play(g, f) && g->factions[f].member && (w->attackers >> f & 1)) return;
    for (int f = 0; f < g->faction_count; f++) {
        if (!in_play(g, f) || !g->factions[f].member || in_war(w, f)) continue;
        join_war_side(g, war_id, f, false);
        if (f != g->player) news(rep, "%s goes to war for %s, as the council voted.", g->factions[f].name, name_of(g, w->defender, false));
    }
}

/* Starts a war: the defender's opinion of the attacker sinks, and a member attacked by an outsider calls the federation to arms. */
static War *start_war(Game *g, int attacker, int defender, SeasonReport *rep) {
    War *w = NULL;
    for (int k = 0; k < WAR_MAX && !w; k++)
        if (!g->wars[k].on) w = &g->wars[k];
    if (!w) return NULL;
    *w = (War){.on = true, .id = ++g->next_war_id, .attackers = BIT(attacker), .defenders = BIT(defender), .attacker = (int8_t)attacker,
               .defender = (int8_t)defender, .since = g->day};
    if (defender == g->player) g->grievances &= (uint8_t)~BIT(attacker);
    int now = opinion_of(g, defender, attacker);
    shift_opinion(g, defender, attacker, WAR_OPINION - imax(WAR_OPINION, now));
    add_chronicle(g, "%s declared war on %s.", name_of(g, attacker, true), name_of(g, defender, false));
    news(rep, "%s declared war on %s.", name_of(g, attacker, true), name_of(g, defender, false));
    if (g->factions[defender].member && !g->factions[attacker].member) {
        Motion m = war_motion(g, w);
        int id = w->id;
        if (put_to_council(g, &m, rep)) federation_joins(g, id, rep);
    }
    /* Pacts between the two break; allies and protectors come in. */
    int id = w->id;
    pacts_at_war(g, w, rep);
    return war_by_id(g, id);
}

bool seat_like(const Game *g, int index) {
    const Tile *t = &g->world.tiles[index];
    return t->building == B_HALL || (t->owner != NO_OWNER && g->factions[t->owner].capital == index);
}


const char *can_declare_war(const Game *g, int f) {
    if (f == g->player || !in_play(g, f)) return "No such house";
    if (war_between_c(g, g->player, f)) return "Already at war";
    if (in_truce(g, g->player, f)) {
        int until = g->truce[g->player][f];
        char when[48];
        date_text(until, when, sizeof when);
        return say("A truce holds until %s", when);
    }
    if (player_c(g)->member && g->factions[f].member) return "Members of the federation never fight each other: leave it first";
    if (g->claims >> f & 1) return NULL;
    /* Outside the federation, its law of war doesn't bind you. */
    if (!player_c(g)->member) return NULL;
    if (g->laws[LAW_WAR] != WAR_OPEN) return "You need a claim on them (the law allows wars on claims only)";
    if (player_c(g)->influence < NO_CLAIM_INFLUENCE)
        return say("Without a claim, war costs %d influence; you have %d", NO_CLAIM_INFLUENCE, player_c(g)->influence);
    return NULL;
}

const char *do_declare_war(Game *g, int f) {
    const char *e = can_declare_war(g, f);
    if (e) return e;
    if (g->claims >> f & 1) g->claims &= (uint8_t)~BIT(f);
    else if (player(g)->member) {
        player(g)->influence -= NO_CLAIM_INFLUENCE;
        for (int h = 0; h < g->faction_count; h++)
            if (h != f && h != g->player) shift_opinion(g, h, g->player, NO_CLAIM_OPINION);
    }
    if (!start_war(g, g->player, f, NULL)) return "Too many wars already";
    return NULL;
}

/* --- Peace ------------------------------------------------------------------------------------- */

bool peace_terms(const Game *g, int f, PeaceTerms *out) {
    const War *w = war_between_c(g, g->player, f);
    if (!w) return false;
    int days = g->day - w->since, score = score_for(w, g->player);
    int leader = opponent_of(w, g->player);
    out->white = score >= 0 || (score >= WHITE_PEACE_SCORE && days >= WHITE_PEACE_AFTER);
    out->tribute = score >= TRIBUTE_SCORE ? (int)js_round(imax(0, g->factions[leader].credits) * TRIBUTE_SHARE) : -1;
    out->yield_cost = DEMAND_TRIBUTE;
    out->whole = w->attacker == g->player || w->defender == g->player;
    uint8_t mine = out->whole ? ((w->attackers >> g->player & 1) ? w->attackers : w->defenders) : (uint8_t)BIT(g->player), theirs = foes_in(w, g->player);
    out->cede = count_held(g, mine, theirs);
    out->cede_ok = out->cede > 0 && score >= CEDE_SCORE;
    out->lose = count_held(g, theirs, mine);
    return true;
}

static void end_war(Game *g, War *w, const char *how, SeasonReport *rep) {
    w->on = false;
    for (int a = 0; a < g->faction_count; a++) {
        if (!(w->attackers >> a & 1)) continue;
        for (int d = 0; d < g->faction_count; d++) {
            if (!(w->defenders >> d & 1)) continue;
            g->truce[a][d] = g->truce[d][a] = g->day + TRUCE_DAYS;
            shift_opinion(g, a, d, PEACE_OPINION);
            shift_opinion(g, d, a, PEACE_OPINION);
        }
    }
    release_held(g, w->attackers, w->defenders);
    for (int f = 0; f < g->faction_count; f++)
        if (in_war(w, f)) units_home(g, f);
    add_chronicle(g, "Peace between %s and %s: %s.", name_of(g, w->attacker, true), name_of(g, w->defender, false), how);
    news(rep, "Peace between %s and %s: %s.", name_of(g, w->attacker, true), name_of(g, w->defender, false), how);
}

/* One faction leaves a war it doesn't lead, with a truce toward the other side. */
static void withdraw(Game *g, War *w, int f, const char *how) {
    uint8_t foes = foes_in(w, f);
    int leader = opponent_of(w, f);
    w->attackers &= (uint8_t)~BIT(f);
    w->defenders &= (uint8_t)~BIT(f);
    for (int x = 0; x < g->faction_count; x++) {
        if (!(foes >> x & 1)) continue;
        g->truce[f][x] = g->truce[x][f] = g->day + TRUCE_DAYS;
        shift_opinion(g, x, f, PEACE_OPINION);
    }
    release_held(g, (uint8_t)BIT(f), foes);
    units_home(g, f);
    for (int x = 0; x < g->faction_count; x++)
        if (foes >> x & 1) units_home(g, x);
    add_chronicle(g, "%s made a separate peace with %s: %s.", name_of(g, f, true), g->factions[leader].name, how);
}

void end_war_with(Game *g, int f, int credits, int cede) {
    War *w = war_between(g, g->player, f);
    if (!w) return;
    int leader = opponent_of(w, g->player);
    Faction *r = &g->factions[leader];
    if (credits > 0) player(g)->credits += imin(credits, imax(0, r->credits));
    r->credits = imax(0, r->credits - credits);
    bool whole = w->attacker == g->player || w->defender == g->player;
    uint8_t mine = whole ? ((w->attackers >> g->player & 1) ? w->attackers : w->defenders) : (uint8_t)BIT(g->player), theirs = foes_in(w, g->player);
    int ceded = cede > 0 ? cede_held(g, mine, theirs) : cede < 0 ? cede_held(g, theirs, mine) : 0;
    char how[128], land[48] = "";
    if (ceded) snprintf(land, sizeof land, "%s%d holding%s", credits ? " and " : "", ceded, ceded == 1 ? "" : "s");
    if (credits > 0) snprintf(how, sizeof how, "%s gave %d credits%s", r->name, credits, land);
    else if (credits < 0) snprintf(how, sizeof how, "you gave %d credits%s", -credits, land);
    else if (ceded) snprintf(how, sizeof how, "%s ceded %s", cede > 0 ? r->name : "you", land);
    else snprintf(how, sizeof how, "neither side gained");
    if (w->attacker == g->player || w->defender == g->player) end_war(g, w, how, NULL);
    else withdraw(g, w, g->player, how);
}

const char *do_make_peace(Game *g, int f, int terms) {
    PeaceTerms t;
    if (!peace_terms(g, f, &t)) return "Not at war with them";
    if (terms == PEACE_WHITE && !t.white) return "They think they can still win";
    if (terms == PEACE_TRIBUTE && t.tribute < 0) return "They won't pay until the war goes better for you";
    if (terms == PEACE_CEDE && !t.cede) return "Your side occupies none of their holdings";
    if (terms == PEACE_CEDE && !t.cede_ok) return say("They cede what you occupy once the score is +%d", CEDE_SCORE);
    if (terms == PEACE_YIELD && player_c(g)->credits < t.yield_cost) return say("Costs %d credits, you have %d", t.yield_cost, player_c(g)->credits);
    if (terms == PEACE_YIELD) player(g)->credits -= t.yield_cost;
    end_war_with(g, f, terms == PEACE_TRIBUTE ? t.tribute : terms == PEACE_YIELD ? -t.yield_cost : 0, terms == PEACE_CEDE ? 1 : 0);
    return NULL;
}

/* --- The federation ------------------------------------------------------------------------------ */

static void leave(Game *g, int f, const char *why, SeasonReport *rep) {
    g->factions[f].member = false;
    g->factions[f].left_day = g->day;
    for (int m = 0; m < g->faction_count; m++)
        if (in_play(g, m) && g->factions[m].member) shift_opinion(g, m, f, LEAVE_OPINION);
    char line[NEWS_LEN];
    snprintf(line, sizeof line, "%s left the federation%s%s.", name_of(g, f, true), why ? ", " : "", why ? why : "");
    add_chronicle(g, "%s", line);
    news(rep, "%s", line);
}

const char *can_leave_federation(const Game *g) {
    if (!player_c(g)->member) return "Your house is not in the federation";
    for (int k = 0; k < g->event_count; k++)
        if (g->events[k].def == EV_COUNCIL) return "Not while the council is sitting";
    return NULL;
}

const char *do_leave_federation(Game *g) {
    const char *e = can_leave_federation(g);
    if (e) return e;
    leave(g, g->player, NULL, NULL);
    g->proposal_law = -1;
    return NULL;
}

const char *rejoin_blocked(const Game *g, int f) {
    if (!in_play(g, f)) return "Not a house";
    if (g->factions[f].member) return "Already a member";
    for (int k = 0; k < WAR_MAX; k++) {
        const War *w = &g->wars[k];
        if (!w->on || !in_war(w, f)) continue;
        for (int x = 0; x < g->faction_count; x++)
            if (x != f && in_war(w, x) && in_play(g, x) && g->factions[x].member) return "At war with a member";
    }
    int since = g->day - g->factions[f].left_day;
    if (since < REJOIN_AFTER) {
        char span[32];
        span_text(REJOIN_AFTER - since, span, sizeof span);
        return say("The members want two years of peace first: %s to go", span);
    }
    return NULL;
}

void rejoin_federation(Game *g, int f, SeasonReport *rep) {
    g->factions[f].member = true;
    add_chronicle(g, "%s was welcomed back into the federation.", name_of(g, f, true));
    news(rep, "%s was welcomed back into the federation.", name_of(g, f, true));
}

const char *do_ask_rejoin(Game *g) {
    const char *e = rejoin_blocked(g, g->player);
    if (e) return e;
    Motion m = readmit_motion(g, g->player);
    int fs, as;
    tally_motion(&m, VOTE_ABSTAIN, false, &fs, &as);
    if (fs > as) rejoin_federation(g, g->player, NULL);
    else {
        player(g)->left_day = g->day;
        add_chronicle(g, "The council turned your house away, %d seats to %d.", as, fs);
    }
    return NULL;
}

/* --- Battles ------------------------------------------------------------------------------------- */

void commander_risk(Game *g, int f) {
    const Person *c = commander_of(g, f);
    if (!c || game_rand(g) >= COMMANDER_DEATH) return;
    int id = g->factions[f].army.commander;
    char name[48];
    full_name(g, c, name, sizeof name);
    g->people[id].died = g->day;
    g->factions[f].army.commander = -1;
    /* A computer house's commander may hold a post too. */
    if (g->people[id].post) release_post(g, id);
    if (f == g->player) {
        add_chronicle(g, "%s fell in battle.", name);
        handle_death(g, id, NULL);
    } else {
        add_chronicle(g, "%s of %s fell in battle.", name, g->factions[f].name);
        rival_head_died(g, f, id);
    }
}

/* --- Occupation ------------------------------------------------------------------------------------ */

static int occupier_of(const Tile *t) { return t->held ? t->held - 1 : -1; }

/* The report of whoever plays: news of a war it fights. */
static SeasonReport *report_for(Game *g, const War *w) { return w && in_war(w, g->player) ? &g->draft : NULL; }

void occupy_holding(Game *g, int f, int index) {
    Tile *t = &g->world.tiles[index];
    int owner = t->owner;
    War *w = owner >= 0 ? war_between(g, f, owner) : NULL;
    if (!w) return;
    bool seat = seat_like(g, index);
    t->held = (uint8_t)(f + 1);
    add_score(w, f, seat ? SCORE_OCCUPY_SEAT : SCORE_OCCUPY);
    Faction *r = &g->factions[owner];
    int loot = (int)js_round(imax(0, r->credits) * (seat ? HALL_LOOT_SHARE : LOOT_SHARE));
    r->credits -= loot;
    g->factions[f].credits += loot;
    char line[NEWS_LEN], tail[48] = "";
    if (loot) snprintf(tail, sizeof tail, ", taking %d credits of loot", loot);
    snprintf(line, sizeof line, "%s occupied %s's %s%s.", name_of(g, f, true), name_of(g, owner, false), building_lower(t->building), tail);
    add_chronicle(g, "%s", line);
    news(report_for(g, w), "%s", line);
}

void free_holding(Game *g, int f, int index) {
    Tile *t = &g->world.tiles[index];
    int holder = occupier_of(t);
    if (holder < 0) return;
    t->held = 0;
    War *w = war_between(g, f, holder);
    if (!w) return;
    add_score(w, f, seat_like(g, index) ? SCORE_OCCUPY_SEAT : SCORE_OCCUPY);
    char line[NEWS_LEN];
    if (t->owner == f) snprintf(line, sizeof line, "%s freed its %s from %s.", name_of(g, f, true), building_lower(t->building), name_of(g, holder, false));
    else snprintf(line, sizeof line, "%s freed %s's %s from %s.", name_of(g, f, true), name_of(g, t->owner, false), building_lower(t->building), name_of(g, holder, false));
    add_chronicle(g, "%s", line);
    news(report_for(g, w), "%s", line);
}

void raze_holding(Game *g, int f, int index) {
    Tile *t = &g->world.tiles[index];
    int owner = t->owner, kind = t->building;
    if (owner < 0 || !kind) return;
    War *w = war_between(g, f, owner);
    Faction *o = &g->factions[owner];
    for (int b = 0; b < o->built_count && finished(t); b++) {
        if (o->built[b] != kind) continue;
        memmove(&o->built[b], &o->built[b + 1], (size_t)(o->built_count - b - 1));
        o->built_count--;
        break;
    }
    t->building = B_NONE;
    t->paused = 0;
    t->tier = TIER_MANUAL;
    t->held = 0;
    memset(t->stock, 0, sizeof t->stock);
    end_job(t);
    if (w) add_score(w, f, SCORE_RAZE);
    shift_opinion(g, owner, f, RAZE_OPINION);
    for (int x = 0; x < g->faction_count; x++)
        if (x != f && x != owner && in_play(g, x)) shift_opinion(g, x, f, RAZE_OPINION_ALL);
    char line[NEWS_LEN];
    snprintf(line, sizeof line, "%s razed %s's %s.", name_of(g, f, true), name_of(g, owner, false), building_lower(kind));
    add_chronicle(g, "%s", line);
    news(report_for(g, w), "%s", line);
}

/* Holdings of `losers` occupied by `winners`, seats aside. */
static bool cedable(const Game *g, int i, uint8_t winners, uint8_t losers) {
    const Tile *t = &g->world.tiles[i];
    int h = occupier_of(t);
    return h >= 0 && (winners >> h & 1) && t->owner >= 0 && (losers >> t->owner & 1) && !seat_like(g, i);
}

static int count_held(const Game *g, uint8_t winners, uint8_t losers) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++) n += cedable(g, i, winners, losers);
    return n;
}

int held_holdings(const Game *g, int holder, int owner) { return count_held(g, (uint8_t)BIT(holder), (uint8_t)BIT(owner)); }

/* Peace cedes each holding the winners occupy to the house that occupies it, with its owner's
 * empty land beside it; returns how many holdings changed hands. */
static int cede_held(Game *g, uint8_t winners, uint8_t losers) {
    World *wd = &g->world;
    static int8_t to[MAP_MAX_TILES];
    int size = world_size(wd), n = 0;
    memset(to, -1, (size_t)size);
    for (int i = 0; i < size; i++) {
        if (!cedable(g, i, winners, losers)) continue;
        const Tile *t = &wd->tiles[i];
        int h = occupier_of(t);
        to[i] = (int8_t)h;
        n++;
        int nb[6], m = hex_neighbors(i, wd->width, wd->height, nb);
        for (int k = 0; k < m; k++) {
            const Tile *u = &wd->tiles[nb[k]];
            if (u->owner == t->owner && !u->building && !u->job && g->factions[t->owner].capital != nb[k] && to[nb[k]] < 0) to[nb[k]] = (int8_t)h;
        }
    }
    for (int i = 0; i < size; i++) {
        if (to[i] < 0) continue;
        Tile *t = &wd->tiles[i];
        t->owner = to[i];
        t->held = 0;
        t->paused = 0;
        if (t->job) t->job_by = to[i];
        t->explored |= (uint8_t)BIT(to[i]);
        t->surveyed |= (uint8_t)BIT(to[i]);
    }
    return n;
}

/* At peace again, holdings occupied across the two sides go back to their owners. */
static void release_held(Game *g, uint8_t a, uint8_t b) {
    for (int i = 0; i < world_size(&g->world); i++) {
        Tile *t = &g->world.tiles[i];
        int h = occupier_of(t), o = t->owner;
        if (h < 0) continue;
        if (o < 0 || ((a >> h & 1) && (b >> o & 1)) || ((b >> h & 1) && (a >> o & 1))) t->held = 0;
    }
}

/* --- Terms ----------------------------------------------------------------------------------------- */

static PendingEvent *war_card(Game *g, int foe, const char *title, const char *text) {
    PendingEvent *e = queue_event(g, EV_WAR, g->factions[foe].head);
    if (!e) return NULL;
    e->motion.subject = (int8_t)foe;
    snprintf(e->title, sizeof e->title, "%s", title);
    snprintf(e->text, sizeof e->text, "%s", text);
    return e;
}

static Choice *card_choice(PendingEvent *e, const char *label, const char *note) {
    Choice *c = &e->choices[e->choice_count++];
    snprintf(c->label, sizeof c->label, "%s", label);
    if (note) snprintf(c->note, sizeof c->note, "%s", note);
    return c;
}

static bool card_waiting(const Game *g, int foe) {
    for (int k = 0; k < g->event_count; k++)
        if (g->events[k].def == EV_WAR && g->events[k].motion.subject == foe) return true;
    return false;
}

/* The other side's leader offers or demands terms on a card. */
static void player_terms(Game *g, War *w) {
    int foe = opponent_of(w, g->player);
    const Faction *r = &g->factions[foe];
    int score = score_for(w, g->player);
    if (card_waiting(g, foe)) return;
    char title[64], text[160];
    PeaceTerms t;
    peace_terms(g, foe, &t);
    if (score >= OFFER_SCORE) {
        int tribute = (int)js_round(imax(0, r->credits) * TRIBUTE_SHARE);
        snprintf(title, sizeof title, "%s sues for peace", r->name);
        if (t.cede) snprintf(text, sizeof text, "Beaten, %s offers %d credits and the %d holding%s your side occupies to end the war.", r->name, tribute, t.cede, t.cede == 1 ? "" : "s");
        else snprintf(text, sizeof text, "Beaten, %s offers %d credits to end the war.", r->name, tribute);
        PendingEvent *e = war_card(g, foe, title, text);
        if (!e) return;
        Choice *c = card_choice(e, "Accept", NULL);
        c->effects[c->effect_count++] = (Effect){.kind = EF_PEACE, .who = (int16_t)foe, .what = (int16_t)(t.cede ? 1 : 0), .amount = tribute};
        card_choice(e, "Fight on", "The war goes on");
    } else if (score <= DEMAND_SCORE && t.lose) {
        snprintf(title, sizeof title, "%s demands your land", r->name);
        snprintf(text, sizeof text, "Winning, %s will end the war if you cede the %d holding%s its side occupies, with your empty land beside them.", r->name, t.lose, t.lose == 1 ? "" : "s");
        PendingEvent *e = war_card(g, foe, title, text);
        if (!e) return;
        Choice *c = card_choice(e, "Cede them", NULL);
        c->effects[c->effect_count++] = (Effect){.kind = EF_PEACE, .who = (int16_t)foe, .what = -1};
        card_choice(e, "Refuse", "The war goes on");
    } else if (score <= DEMAND_SCORE) {
        snprintf(title, sizeof title, "%s demands tribute", r->name);
        snprintf(text, sizeof text, "Winning, %s will end the war for %d credits.", r->name, DEMAND_TRIBUTE);
        PendingEvent *e = war_card(g, foe, title, text);
        if (!e) return;
        Choice *c = card_choice(e, "Pay", NULL);
        c->effects[c->effect_count++] = (Effect){.kind = EF_CREDITS, .amount = -DEMAND_TRIBUTE};
        c->effects[c->effect_count++] = (Effect){.kind = EF_PEACE, .who = (int16_t)foe, .amount = -DEMAND_TRIBUTE};
        card_choice(e, "Refuse", "The war goes on");
    }
}

/* Wars run by the computer on both sides settle themselves: tribute when one side wins, white peace when it drags on. */
static int pay_tribute(Game *g, int from, int to) {
    int n = (int)js_round(imax(0, g->factions[from].credits) * TRIBUTE_SHARE);
    g->factions[from].credits -= n;
    g->factions[to].credits += n;
    return n;
}

/* "House Sato paid 40 credits and ceded 2 holdings" */
static void terms_text(const Game *g, int loser, int paid, int land, char *out, int n) {
    char what[48] = "";
    if (land) snprintf(what, sizeof what, "%s%d holding%s", paid ? " and ceded " : " ceded ", land, land == 1 ? "" : "s");
    if (paid) snprintf(out, (size_t)n, "%s paid %d credits%s", name_of(g, loser, true), paid, what);
    else if (land) snprintf(out, (size_t)n, "%s%s", name_of(g, loser, true), what);
    else snprintf(out, (size_t)n, "%s yielded", name_of(g, loser, true));
}

static void settle(Game *g, War *w, SeasonReport *rep) {
    int days = g->day - w->since;
    char how[96];
    if (w->score >= OFFER_SCORE) {
        int n = pay_tribute(g, w->defender, w->attacker), land = cede_held(g, w->attackers, w->defenders);
        terms_text(g, w->defender, n, land, how, sizeof how);
        end_war(g, w, how, rep);
    } else if (w->score <= DEMAND_SCORE) {
        int n = pay_tribute(g, w->attacker, w->defender), land = cede_held(g, w->defenders, w->attackers);
        terms_text(g, w->attacker, n, land, how, sizeof how);
        end_war(g, w, how, rep);
    } else if (days >= AI_PEACE_AFTER && abs(w->score) < TRIBUTE_SCORE) end_war(g, w, "neither side gained", rep);
}

/* --- The computer's wars ----------------------------------------------------------------------------- */

/* Owners of the land within `reach` hexes of a faction's own, as a bit mask. */
static uint8_t neighbours(const Game *g, int f, int reach) {
    const World *w = &g->world;
    int n = world_size(w);
    static int16_t dist[MAP_MAX_TILES];
    static int queue[MAP_MAX_TILES];
    int qn = 0;
    for (int i = 0; i < n; i++) {
        dist[i] = -1;
        if (w->tiles[i].owner == f) dist[i] = 0, queue[qn++] = i;
    }
    uint8_t out = 0;
    for (int q = 0; q < qn; q++) {
        int i = queue[q], o = w->tiles[i].owner;
        if (o >= 0 && o != f) out |= BIT(o);
        if (dist[i] >= reach) continue;
        int nb[6], m = hex_neighbors(i, w->width, w->height, nb);
        for (int k = 0; k < m; k++) {
            if (dist[nb[k]] >= 0) continue;
            dist[nb[k]] = (int16_t)(dist[i] + 1);
            queue[qn++] = nb[k];
        }
    }
    return out;
}

int reasons_for_war(Game *g, int f, int target, char *out, int n) {
    const char *why[4];
    int k = 0;
    bool rare = false;
    for (int i = 0; i < world_size(&g->world) && !rare; i++)
        rare = g->world.tiles[i].owner == target && rare_good(g, i) >= 0 && knows(g, i, f);
    if (rare) why[k++] = "a rare find on their land";
    if (opinion_of(g, f, target) <= AI_HATRED) why[k++] = "hatred";
    if (target == g->player && (g->grievances >> f & 1)) why[k++] = "a claim on you";
    if (!ai_room_to_grow(g, f)) why[k++] = "no room to grow";
    if (out && n) {
        out[0] = 0;
        for (int j = 0; j < k; j++) snprintf(out + strlen(out), (size_t)n - strlen(out), "%s%s", j ? " and " : "", why[j]);
    }
    return k;
}

/* The best warrior of a house's family takes its army. */
static void pick_commander(Game *g, int f) {
    if (commander_of(g, f)) return;
    int best = -1, best_war = -1;
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (!alive(c) || c->household != f) continue;
        int age = age_of(c, g->day);
        if (age < ADULT_AGE || age > 65) continue;
        int s[SKILL_COUNT];
        effective_skills(c, s);
        if (s[SK_WAR] > best_war) best_war = s[SK_WAR], best = k;
    }
    g->factions[f].army.commander = best;
}

static bool readmit_waiting(const Game *g, int f) {
    for (int k = 0; k < g->event_count; k++)
        if (g->events[k].def == EV_COUNCIL && g->events[k].motion.kind == MOTION_READMIT && g->events[k].motion.subject == f) return true;
    return false;
}

void ai_war(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    /* At war, its units do the fighting (ai_units). */
    if (wars_of(g, f)) {
        pick_commander(g, f);
        return;
    }
    /* Out of the federation and at peace: ask to come back, unless its head wants war. */
    if (!h->member && !rejoin_blocked(g, f) && aggression(g, f) < 0.5) {
        if (readmit_waiting(g, f)) return;
        Motion m = readmit_motion(g, f);
        if (put_to_council(g, &m, rep)) rejoin_federation(g, f, rep);
        else h->left_day = g->day;
        return;
    }
    if (units_of(g, f, -1) < AI_WAR_MIN_TROOPS) return;
    double temper = aggression(g, f);
    uint8_t candidates = neighbours(g, f, AI_WAR_REACH);
    for (int x = 0; x < g->faction_count; x++)
        if (x != f && opinion_of(g, f, x) <= AI_HATRED) candidates |= BIT(x);
    if (g->grievances >> f & 1) candidates |= BIT(g->player);
    for (int target = 0; target < g->faction_count; target++) {
        if (target == f || !(candidates >> target & 1) || !in_play(g, target) || in_truce(g, f, target) || pledged(g, f, target)) continue;
        char reasons[160];
        int n = reasons_for_war(g, f, target, reasons, sizeof reasons);
        if (!n) continue;
        /* Its allies' armies count for it and the target's against it, behind its walls; a marriage between the houses stays its hand. */
        if (field_strength(g, f) + aid_for(g, f) * 0.5 < fmax(2, army_strength(g, target) * DEFENCE + aid_for(g, target)) * AI_WAR_STRENGTH) continue;
        if (game_rand(g) >= AI_DECLARE_CHANCE * temper * n * (kin(g, f, target) ? KIN_WAR : 1)) continue;
        if (h->member && g->factions[target].member) {
            char why[96];
            snprintf(why, sizeof why, "to make war on %s", name_of(g, target, false));
            leave(g, f, why, rep);
        }
        if (!start_war(g, f, target, rep)) return;
        if (target == g->player && !player_c(g)->ai) {
            char title[64], text[300];
            snprintf(title, sizeof title, "%s declares war", h->name);
            snprintf(text, sizeof text, "%s goes to war with %d soldiers and drones, for %s. Train soldiers at your barracks, or buy peace.", h->name,
                     units_of(g, f, -1), reasons);
            PendingEvent *e = war_card(g, f, title, text);
            if (e) {
                card_choice(e, "To arms", "Manage the war from the Houses tab");
                Choice *c = card_choice(e, "Buy peace at once", NULL);
                c->effects[c->effect_count++] = (Effect){.kind = EF_CREDITS, .amount = -DEMAND_TRIBUTE};
                c->effects[c->effect_count++] = (Effect){.kind = EF_PEACE, .who = (int16_t)f, .amount = -DEMAND_TRIBUTE};
            }
        }
        return;
    }
}

/* --- The season ---------------------------------------------------------------------------------------- */

void war_season(Game *g, SeasonReport *rep) {
    for (int f = 0; f < g->faction_count; f++)
        if (in_play(g, f)) pay_units(g, f, f == g->player ? rep : NULL);
    for (int k = 0; k < WAR_MAX; k++) war_quarter(g, &g->wars[k], rep);
    if (wars_of(g, g->player)) player(g)->mood = imax(0, player(g)->mood + WAR_MOOD);
}

void war_quarter(Game *g, War *w, SeasonReport *rep) {
    if (!w->on) return;
    if (in_war(w, g->player) && !player_c(g)->ai) player_terms(g, w);
    else settle(g, w, rep);
}
