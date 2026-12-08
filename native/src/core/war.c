/* Armies and war between any two factions (src/sim/war.ts and
 * federation.ts in the TypeScript game). A war has two sides, each led by
 * the faction that started it or was attacked, with allies who joined. Each
 * season every army sent out fights a siege battle at the enemy holding it
 * marched on, and armies left at home may raid. Members of the federation
 * never fight each other: a house leaves it first. */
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

bool in_truce(const Game *g, int a, int b) { return g->truce[a][b] > g->turn; }

static void add_score(War *w, int f, int n) { w->score = imax(-100, imin(100, w->score + ((w->defenders >> f) & 1 ? -n : n))); }

/* --- Armies --------------------------------------------------------------------------------- */

const Person *commander_of(const Game *g, int f) {
    int c = g->factions[f].army.commander;
    return c >= 0 && c < g->people_count && alive(&g->people[c]) ? &g->people[c] : NULL;
}

static double command(const Game *g, int f) {
    const Person *c = commander_of(g, f);
    double minister = war_minister_bonus(g, f);
    if (!c) return 1 + minister;
    int s[SKILL_COUNT];
    effective_skills(c, s);
    return 1 + s[SK_WAR] * COMMAND_PER_WAR + minister;
}

double field_strength(const Game *g, int f) {
    const Army *a = &g->factions[f].army;
    /* Your allied clans fight beside your army. */
    return (a->troops + a->drones * DRONE_STRENGTH + (f == g->player ? ally_strength(g) : 0)) * command(g, f);
}

double home_strength(const Game *g, int f) {
    const Army *a = &g->factions[f].army;
    return a->target < 0 ? field_strength(g, f) : a->drones * DRONE_STRENGTH;
}

double defence_at(const Game *g, int index) {
    int owner = g->world.tiles[index].owner;
    if (owner < 0) return 0;
    return home_strength(g, owner) * (seat_like(g, index) ? HALL_DEFENCE : DEFENCE);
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

/* Recruits join the batch in training, which joins the army a training's length after the last of them. */
void train_troops(Army *a, int n) {
    if (n <= 0) return;
    a->recruits += n;
    a->recruit_days = RECRUIT_DAYS;
}

const char *can_recruit(const Game *g, int n) {
    const Faction *me = player_c(g);
    if (n <= 0) return "Nobody to recruit";
    if (me->credits < n * TROOP_CREDITS) return say("Costs %d credits, you have %d", n * TROOP_CREDITS, me->credits);
    if (me->population - n < 1) return "Not enough colonists";
    return NULL;
}

const char *do_recruit(Game *g, int n) {
    const char *e = can_recruit(g, n);
    if (e) return e;
    Faction *me = player(g);
    me->credits -= n * TROOP_CREDITS;
    me->population -= n;
    train_troops(&me->army, n);
    return NULL;
}

const char *can_build_drones(const Game *g, int n) {
    const Faction *me = player_c(g);
    if (n <= 0) return "No drones to build";
    if (me->credits < n * DRONE_CREDITS) return say("Costs %d credits, you have %d", n * DRONE_CREDITS, me->credits);
    int stock[RES_COUNT];
    total_stock(g, g->player, stock);
    if (stock[RES_PARTS] < n * DRONE_PARTS) return say("Needs %d machine parts, you have %d", n * DRONE_PARTS, stock[RES_PARTS]);
    return NULL;
}

const char *do_build_drones(Game *g, int n) {
    const char *e = can_build_drones(g, n);
    if (e) return e;
    player(g)->credits -= n * DRONE_CREDITS;
    double parts = n * DRONE_PARTS;
    for (int i = 0; i < world_size(&g->world) && parts > 1e-9; i++) {
        Tile *t = &g->world.tiles[i];
        if (t->owner != g->player) continue;
        double take = fmin(parts, t->stock[RES_PARTS]);
        t->stock[RES_PARTS] -= take;
        parts -= take;
    }
    Army *a = &player(g)->army;
    a->new_drones += n;
    a->drone_days = DRONE_DAYS;
    return NULL;
}

const char *do_disband(Game *g, bool drones, int n) {
    Army *a = &player(g)->army;
    int *have = drones ? &a->drones : &a->troops;
    if (n <= 0 || *have < n) return say("You have %d %s", *have, drones ? "drones" : "troops");
    *have -= n;
    if (!drones) player(g)->population += n;
    if (a->troops + a->drones == 0) a->target = -1, a->siege = 0;
    return NULL;
}

bool can_command(const Game *g, int who) {
    if (who < 0 || who >= g->people_count) return false;
    const Person *c = &g->people[who];
    return alive(c) && c->household == g->player && age_of(c, g->turn) >= ADULT_AGE && (c->fate != FATE_ROBOT || g->laws[LAW_UNDYING] != UNDYING_NONE);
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
               .defender = (int8_t)defender, .since = g->turn};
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

int wins_to_take(const Game *g, int index) { return seat_like(g, index) ? HALL_SIEGE_WINS : SIEGE_WINS; }

const char *can_declare_war(const Game *g, int f) {
    if (f == g->player || !in_play(g, f)) return "No such house";
    if (war_between_c(g, g->player, f)) return "Already at war";
    if (in_truce(g, g->player, f)) {
        int until = g->truce[g->player][f];
        char when[48];
        date_text(quarter_day(until), when, sizeof when);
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

/* --- Sieges ------------------------------------------------------------------------------------ */

const char *can_besiege(const Game *g, int index) {
    if (index < 0 || index >= world_size(&g->world)) return "Not an enemy holding";
    const Tile *t = &g->world.tiles[index];
    if (t->owner < 0 || t->owner == g->player || !t->building) return "Not an enemy holding";
    if (!war_between_c(g, g->player, t->owner)) return say("You are not at war with %s", g->factions[t->owner].name);
    const Army *a = &player_c(g)->army;
    if (a->troops + a->drones == 0) return "You have no army";
    if (a->target == index) return "Already besieging it";
    return NULL;
}

const char *do_besiege(Game *g, int index) {
    const char *e = can_besiege(g, index);
    if (e) return e;
    player(g)->army.target = index;
    player(g)->army.siege = 0;
    return NULL;
}

const char *do_recall(Game *g) {
    Army *a = &player(g)->army;
    if (a->target < 0) return "The army is already home";
    a->target = -1, a->siege = 0;
    return NULL;
}

/* --- Peace ------------------------------------------------------------------------------------- */

bool peace_terms(const Game *g, int f, PeaceTerms *out) {
    const War *w = war_between_c(g, g->player, f);
    if (!w) return false;
    int seasons = g->turn - w->since, score = score_for(w, g->player);
    int leader = opponent_of(w, g->player);
    out->white = score >= 0 || (score >= WHITE_PEACE_SCORE && seasons >= WHITE_PEACE_AFTER);
    out->tribute = score >= TRIBUTE_SCORE ? (int)js_round(imax(0, g->factions[leader].credits) * TRIBUTE_SHARE) : -1;
    out->yield_cost = DEMAND_TRIBUTE;
    out->whole = w->attacker == g->player || w->defender == g->player;
    return true;
}

/* An army whose target is no longer an enemy's comes home. */
static void home_if_no_foe(Game *g, int f) {
    Army *a = &g->factions[f].army;
    if (a->target < 0) return;
    int owner = g->world.tiles[a->target].owner;
    if (owner < 0 || !(enemies_of(g, f) >> owner & 1)) a->target = -1, a->siege = 0;
}

static void end_war(Game *g, War *w, const char *how, SeasonReport *rep) {
    w->on = false;
    for (int a = 0; a < g->faction_count; a++) {
        if (!(w->attackers >> a & 1)) continue;
        for (int d = 0; d < g->faction_count; d++) {
            if (!(w->defenders >> d & 1)) continue;
            g->truce[a][d] = g->truce[d][a] = (int16_t)(g->turn + TRUCE_SEASONS);
            shift_opinion(g, a, d, PEACE_OPINION);
            shift_opinion(g, d, a, PEACE_OPINION);
        }
    }
    for (int f = 0; f < g->faction_count; f++)
        if (in_war(w, f)) home_if_no_foe(g, f);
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
        g->truce[f][x] = g->truce[x][f] = (int16_t)(g->turn + TRUCE_SEASONS);
        shift_opinion(g, x, f, PEACE_OPINION);
    }
    home_if_no_foe(g, f);
    add_chronicle(g, "%s made a separate peace with %s: %s.", name_of(g, f, true), g->factions[leader].name, how);
}

void end_war_with(Game *g, int f, int credits) {
    War *w = war_between(g, g->player, f);
    if (!w) return;
    int leader = opponent_of(w, g->player);
    Faction *r = &g->factions[leader];
    if (credits > 0) player(g)->credits += imin(credits, imax(0, r->credits));
    r->credits = imax(0, r->credits - credits);
    char how[96];
    if (credits > 0) snprintf(how, sizeof how, "%s paid %d credits", r->name, credits);
    else if (credits < 0) snprintf(how, sizeof how, "you paid %d credits", -credits);
    else snprintf(how, sizeof how, "neither side gained");
    if (w->attacker == g->player || w->defender == g->player) end_war(g, w, how, NULL);
    else withdraw(g, w, g->player, how);
}

const char *do_make_peace(Game *g, int f, int terms) {
    PeaceTerms t;
    if (!peace_terms(g, f, &t)) return "Not at war with them";
    if (terms == PEACE_WHITE && !t.white) return "They think they can still win";
    if (terms == PEACE_TRIBUTE && t.tribute < 0) return "They won't pay until the war goes better for you";
    if (terms == PEACE_YIELD && player_c(g)->credits < t.yield_cost) return say("Costs %d credits, you have %d", t.yield_cost, player_c(g)->credits);
    if (terms == PEACE_YIELD) player(g)->credits -= t.yield_cost;
    end_war_with(g, f, terms == PEACE_TRIBUTE ? t.tribute : terms == PEACE_YIELD ? -t.yield_cost : 0);
    return NULL;
}

/* --- The federation ------------------------------------------------------------------------------ */

static void leave(Game *g, int f, const char *why, SeasonReport *rep) {
    g->factions[f].member = false;
    g->factions[f].left_turn = g->turn;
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
    int since = g->turn - g->factions[f].left_turn;
    if (since < REJOIN_AFTER) return say("The members want %d quarters of peace first: %d to go", REJOIN_AFTER, REJOIN_AFTER - since);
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
        player(g)->left_turn = g->turn;
        add_chronicle(g, "The council turned your house away, %d seats to %d.", as, fs);
    }
    return NULL;
}

/* --- Battles ------------------------------------------------------------------------------------- */

static double loss_share(Game *g, double lo, double hi) { return lo + game_rand(g) * (hi - lo); }
static double luck(Game *g) { return 1 + WAR_LUCK * (game_rand(g) * 2 - 1); }

static void lose_army(Game *g, int f, double share) {
    Army *a = &g->factions[f].army;
    a->troops -= (int)js_round(a->troops * share);
    a->drones -= (int)js_round(a->drones * share);
}

static void commander_risk(Game *g, int f, bool lost, SeasonReport *rep) {
    const Person *c = commander_of(g, f);
    if (!c) return;
    if (game_rand(g) >= (lost ? COMMANDER_DEATH_IF_LOST : COMMANDER_DEATH)) return;
    int id = g->factions[f].army.commander;
    char name[48];
    full_name(g, c, name, sizeof name);
    g->people[id].died = (int16_t)g->turn;
    g->factions[f].army.commander = -1;
    /* A computer house's commander may hold a post too. */
    if (g->people[id].post) release_post(g, id);
    if (f == g->player) {
        news(rep, "%s fell in battle.", name);
        handle_death(g, id, rep);
    } else {
        add_chronicle(g, "%s of %s fell in battle.", name, g->factions[f].name);
        news(rep, "%s of %s fell in battle.", name, g->factions[f].name);
        rival_head_died(g, f, id);
    }
}

/* A house that lost its seat moves it to another of its buildings; with none left it is gone. */
static void reseat(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    int hall = -1, any = -1;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner != f || !t->building) continue;
        if (any < 0) any = i;
        if (hall < 0 && t->building == B_HALL) hall = i;
    }
    if (hall >= 0 || any >= 0) {
        h->capital = hall >= 0 ? hall : any;
        return;
    }
    if (f == g->player) {
        g->over = true;
        snprintf(g->over_reason, sizeof g->over_reason, "Your last building fell. The house is broken.");
        add_chronicle(g, "The house was broken in war.");
        return;
    }
    h->gone = true;
    h->population = 0;
    h->army.troops = h->army.drones = 0;
    h->army.target = -1;
    h->member = false;
    for (int i = 0; i < world_size(&g->world); i++) {
        Tile *t = &g->world.tiles[i];
        if (t->owner == f) t->owner = NO_OWNER, t->road = ROAD_NONE;
    }
    for (int k = 0; k < WAR_MAX; k++) {
        War *w = &g->wars[k];
        if (!w->on || !in_war(w, f)) continue;
        if (w->attacker == f || w->defender == f) {
            char how[64];
            snprintf(how, sizeof how, "%s is no more", h->name);
            end_war(g, w, how, rep);
        } else {
            w->attackers &= (uint8_t)~BIT(f);
            w->defenders &= (uint8_t)~BIT(f);
        }
    }
    add_chronicle(g, "%s lost its last holding and is no more.", h->name);
    news(rep, "%s lost its last holding and is no more.", h->name);
}

/* A holding falls to f: the building and its hex are its own now, and it takes loot. */
static void capture(Game *g, War *w, int f, int index, SeasonReport *rep) {
    Tile *t = &g->world.tiles[index];
    int loser = t->owner, kind = t->building;
    t->owner = (int8_t)f;
    t->tier = TIER_MANUAL;
    t->road = ROAD_NONE;
    t->paused = 0;
    memset(t->stock, 0, sizeof t->stock);
    Faction *r = &g->factions[loser];
    bool seat = kind == B_HALL || r->capital == index;
    add_score(w, f, seat ? SCORE_HALL_CAPTURE : SCORE_CAPTURE);
    int loot = (int)js_round(imax(0, r->credits) * (seat ? HALL_LOOT_SHARE : LOOT_SHARE));
    r->credits -= loot;
    g->factions[f].credits += loot;
    for (int x = 0; x < g->faction_count; x++)
        if (g->factions[x].army.target == index) g->factions[x].army.target = -1, g->factions[x].army.siege = 0;
    char line[NEWS_LEN];
    char tail[48] = "";
    if (loot) snprintf(tail, sizeof tail, " and %d credits of loot", loot);
    snprintf(line, sizeof line, "%s took %s's %s%s.", name_of(g, f, true), name_of(g, loser, false), building_lower(kind), tail);
    add_chronicle(g, "%s", line);
    news(rep, "%s", line);
    if (r->capital == index) reseat(g, loser, rep);
}

static void siege_battle(Game *g, War *w, int f, SeasonReport *rep) {
    Army *a = &g->factions[f].army;
    int index = a->target, owner = g->world.tiles[index].owner, kind = g->world.tiles[index].building;
    bool loudly = f == g->player || owner == g->player;
    double attack = field_strength(g, f) * luck(g);
    double hold = defence_at(g, index) * luck(g);
    bool won = attack > hold;
    const Army *def = &g->factions[owner].army;
    int need = wins_to_take(g, index);
    if (won) {
        lose_army(g, f, def->troops + def->drones ? loss_share(g, WINNER_LOSS_LO, WINNER_LOSS_HI) : 0);
        if (def->target < 0) lose_army(g, owner, loss_share(g, LOSER_LOSS_LO, LOSER_LOSS_HI));
        a->siege++;
        add_score(w, f, SCORE_BATTLE_WON);
        if (loudly)
            news(rep, "Siege of %s's %s by %s: a victory for the attackers (%d of %d).", name_of(g, owner, false), building_lower(kind), name_of(g, f, false),
                 imin(a->siege, need), need);
        if (a->siege >= need) capture(g, w, f, index, rep);
    } else {
        lose_army(g, f, loss_share(g, LOSER_LOSS_LO, LOSER_LOSS_HI));
        if (def->target < 0) lose_army(g, owner, loss_share(g, WINNER_LOSS_LO, WINNER_LOSS_HI));
        add_score(w, f, SCORE_BATTLE_LOST);
        if (loudly) news(rep, "Siege of %s's %s by %s: the attackers were thrown back.", name_of(g, owner, false), building_lower(kind), name_of(g, f, false));
    }
    commander_risk(g, f, !won, rep);
}

/* An army at home strikes one of an enemy's buildings near it and burns it, unless the guard drives it off.
   Halls and the seat are spared: only a siege takes those, so a raid never breaks a house. */
static void raid(Game *g, War *w, int f, int victim, SeasonReport *rep) {
    const World *wd = &g->world;
    const Faction *h = &g->factions[f];
    int from = h->capital >= 0 && wd->tiles[h->capital].owner == f ? h->capital : -1;
    for (int i = 0; i < world_size(wd) && from < 0; i++)
        if (wd->tiles[i].owner == f && wd->tiles[i].building) from = i;
    if (from < 0) from = g->factions[victim].capital;
    int best[3] = {-1, -1, -1}, dist[3] = {1 << 30, 1 << 30, 1 << 30};
    for (int i = 0; i < world_size(wd); i++) {
        const Tile *t = &wd->tiles[i];
        if (!t->building || t->owner != victim || t->building == B_HALL || i == g->factions[victim].capital) continue;
        int d = hex_distance_i(i, from, wd->width);
        for (int k = 0; k < 3; k++) {
            if (d >= dist[k]) continue;
            for (int m = 2; m > k; m--) best[m] = best[m - 1], dist[m] = dist[m - 1];
            best[k] = i, dist[k] = d;
            break;
        }
    }
    int n = (best[0] >= 0) + (best[1] >= 0) + (best[2] >= 0);
    if (!n) return;
    int target = best[imin(n - 1, (int)(game_rand(g) * n))];
    int kind = wd->tiles[target].building;
    double home = home_strength(g, victim);
    bool guard_home = g->factions[victim].army.target < 0;
    double guard = home * DEFENCE * luck(g);
    double strike = field_strength(g, f) * luck(g);
    bool repelled = guard >= strike;
    bool loudly = f == g->player || victim == g->player;
    if (repelled) {
        lose_army(g, f, loss_share(g, LOSER_LOSS_LO, LOSER_LOSS_HI));
        if (home > 0) lose_army(g, victim, loss_share(g, WINNER_LOSS_LO, WINNER_LOSS_HI) * (guard_home ? 1 : 0.5));
        add_score(w, f, -SCORE_RAID_REPELLED);
        if (loudly) news(rep, "%s raided %s's %s; the guards drove them off.", name_of(g, f, true), name_of(g, victim, false), building_lower(kind));
    } else {
        lose_army(g, f, loss_share(g, WINNER_LOSS_LO, WINNER_LOSS_HI));
        if (home > 0) lose_army(g, victim, loss_share(g, LOSER_LOSS_LO, LOSER_LOSS_HI) * (guard_home ? 1 : 0.5));
        Tile *t = &g->world.tiles[target];
        t->building = B_NONE;
        t->tier = TIER_MANUAL;
        t->paused = 0;
        memset(t->stock, 0, sizeof t->stock);
        add_score(w, f, -SCORE_RAID_LOST);
        Faction *v = &g->factions[victim];
        v->mood = imax(0, v->mood - 5);
        if (loudly) {
            add_chronicle(g, "%s raided and burned %s's %s.", name_of(g, f, true), name_of(g, victim, false), building_lower(kind));
            news(rep, "%s raided and burned %s's %s.", name_of(g, f, true), name_of(g, victim, false), building_lower(kind));
        }
    }
    if (guard_home && home > 0) commander_risk(g, victim, !repelled, rep);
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
    if (score >= OFFER_SCORE) {
        int tribute = (int)js_round(imax(0, r->credits) * TRIBUTE_SHARE);
        snprintf(title, sizeof title, "%s sues for peace", r->name);
        snprintf(text, sizeof text, "Beaten, %s offers %d credits to end the war.", r->name, tribute);
        PendingEvent *e = war_card(g, foe, title, text);
        if (!e) return;
        Choice *c = card_choice(e, "Accept", NULL);
        c->effects[c->effect_count++] = (Effect){.kind = EF_PEACE, .who = (int16_t)foe, .amount = tribute};
        card_choice(e, "Fight on", "The war goes on");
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

static void settle(Game *g, War *w, SeasonReport *rep) {
    int seasons = g->turn - w->since;
    char how[96];
    if (w->score >= OFFER_SCORE) {
        int n = pay_tribute(g, w->defender, w->attacker);
        snprintf(how, sizeof how, "%s paid %d credits", name_of(g, w->defender, true), n);
        end_war(g, w, how, rep);
    } else if (w->score <= DEMAND_SCORE) {
        int n = pay_tribute(g, w->attacker, w->defender);
        snprintf(how, sizeof how, "%s paid %d credits", name_of(g, w->attacker, true), n);
        end_war(g, w, how, rep);
    } else if (seasons >= AI_PEACE_AFTER && abs(w->score) < TRIBUTE_SCORE) end_war(g, w, "neither side gained", rep);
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

/* The enemy holding a house's army should march on, or -1 to stay home. */
static int pick_target(const Game *g, int f) {
    uint8_t foes = enemies_of(g, f);
    if (!foes) return -1;
    const World *w = &g->world;
    int home = g->factions[f].capital >= 0 ? g->factions[f].capital : 0;
    double strength = field_strength(g, f);
    if (strength <= 0) return -1;
    int best = -1, best_score = -(1 << 30);
    for (int i = 0; i < world_size(w); i++) {
        const Tile *t = &w->tiles[i];
        if (t->owner < 0 || !t->building || !(foes >> t->owner & 1)) continue;
        if (strength < defence_at(g, i) * AI_MARCH_AT) continue;
        /* The nearest, and above all a rare find it covets. */
        int score = -hex_distance_i(i, home, w->width) + (rare_good(g, i) >= 0 ? 6 : 0) + (t->building == B_HALL ? -2 : 0);
        if (score > best_score) best_score = score, best = i;
    }
    return best;
}

/* The best warrior of a house's family takes its army. */
static void pick_commander(Game *g, int f) {
    if (commander_of(g, f)) return;
    int best = -1, best_war = -1;
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (!alive(c) || c->household != f) continue;
        int age = age_of(c, g->turn);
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

static void ai_war(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    if (wars_of(g, f)) {
        pick_commander(g, f);
        int target = pick_target(g, f);
        if (target != h->army.target) h->army.target = target, h->army.siege = 0;
        return;
    }
    h->army.target = -1;
    /* Out of the federation and at peace: ask to come back, unless its head wants war. */
    if (!h->member && !rejoin_blocked(g, f) && aggression(g, f) < 0.5) {
        if (readmit_waiting(g, f)) return;
        Motion m = readmit_motion(g, f);
        if (put_to_council(g, &m, rep)) rejoin_federation(g, f, rep);
        else h->left_turn = g->turn;
        return;
    }
    if (h->army.troops < AI_WAR_MIN_TROOPS) return;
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
        /* Its allies' armies count for it and the target's against it; a marriage between the houses stays its hand. */
        if (field_strength(g, f) + aid_for(g, f) * 0.5 < fmax(2, home_strength(g, target) + aid_for(g, target)) * AI_WAR_STRENGTH) continue;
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
            snprintf(text, sizeof text, "%s marches with %d troops, for %s. Raise troops, build drones, or buy peace.", h->name, h->army.troops, reasons);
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

/* Your troops' pay. Unpaid troops go home; unpaid drones are left to rust. */
static void pay_army(Game *g, SeasonReport *rep) {
    Faction *me = player(g);
    Army *a = &me->army;
    int upkeep = a->troops * TROOP_UPKEEP + a->drones * DRONE_UPKEEP;
    if (!upkeep) return;
    if (me->credits >= upkeep) {
        me->credits -= upkeep;
        return;
    }
    int deserters = (upkeep - me->credits + TROOP_UPKEEP - 1) / TROOP_UPKEEP;
    int left = imin(a->troops, deserters);
    a->troops -= left;
    me->population += left;
    if (left < deserters) a->drones = imax(0, a->drones - (deserters - left));
    me->credits = 0;
    news(rep, "Unpaid, %d troops went home.", left);
}

/* The computer's houses keep troops by their temper, and pay them. */
void house_troops(Game *g, int f) {
    Faction *r = &g->factions[f];
    Army *a = &r->army;
    r->credits -= a->troops * RIVAL_TROOP_UPKEEP;
    int target = (int)js_round(troop_target(g, f) * (wars_of(g, f) ? AI_AT_WAR_TROOPS : 1));
    int keep = imax(RIVAL_KEEP_COLONISTS, (int)ceil((r->population + a->troops) * RIVAL_WORK_SHARE));
    if (a->troops < target && r->credits > RIVAL_RECRUIT_ABOVE) {
        int n = imax(0, imin(imin(3, target - a->troops - a->recruits), r->population - keep));
        train_troops(a, n);
        r->population -= n;
        r->credits -= n * TROOP_CREDITS;
    }
    if (r->credits < 0) {
        /* Broke houses send troops home. */
        int n = imin(a->troops, (-r->credits + TROOP_CREDITS - 1) / TROOP_CREDITS);
        a->troops -= n;
        r->population += n;
        r->credits += n * TROOP_CREDITS;
    }
}

void war_season(Game *g, SeasonReport *rep) {
    /* Played by the computer, your house keeps its troops as the others do. */
    if (!player_c(g)->ai) pay_army(g, rep);
    Army *mine = &player(g)->army;
    if (mine->troops + mine->drones == 0) mine->target = -1;
    for (int f = 0; f < g->faction_count; f++)
        if ((f != g->player || g->factions[f].ai) && in_play(g, f)) house_troops(g, f);
    for (int f = 0; f < g->faction_count; f++)
        if (in_play(g, f) && g->factions[f].ai) ai_war(g, f, rep);
    for (int k = 0; k < WAR_MAX; k++) {
        War *w = &g->wars[k];
        if (!w->on) continue;
        /* Attackers fight first, then defenders. */
        for (int side = 0; side < 2 && w->on; side++) {
            uint8_t mask = side ? w->defenders : w->attackers;
            for (int f = 0; f < g->faction_count && w->on; f++) {
                if (!(mask >> f & 1) || !in_play(g, f)) continue;
                int t = g->factions[f].army.target;
                if (t >= 0 && g->world.tiles[t].building && g->world.tiles[t].owner >= 0 && (foes_in(w, f) >> g->world.tiles[t].owner & 1))
                    siege_battle(g, w, f, rep);
                if (g->over) return;
            }
        }
        if (!w->on) continue;
        /* Armies left at home may raid. */
        for (int f = 0; f < g->faction_count && w->on; f++) {
            const Faction *h = &g->factions[f];
            if (!in_war(w, f) || !h->ai || !in_play(g, f) || h->army.target >= 0 || h->army.troops < RAID_MIN_TROOPS) continue;
            if (game_rand(g) >= RAID_CHANCE_LO + (RAID_CHANCE_HI - RAID_CHANCE_LO) * aggression(g, f)) continue;
            int foes[FACTION_MAX], n = 0;
            for (int x = 0; x < g->faction_count; x++)
                if ((foes_in(w, f) >> x & 1) && in_play(g, x)) foes[n++] = x;
            if (n) raid(g, w, f, foes[imin(n - 1, (int)(game_rand(g) * n))], rep);
            if (g->over) return;
        }
        if (!w->on) continue;
        if (in_war(w, g->player) && !player_c(g)->ai) player_terms(g, w);
        else settle(g, w, rep);
    }
    if (wars_of(g, g->player)) player(g)->mood = imax(0, player(g)->mood + WAR_MOOD);
}
