/* The court (src/sim/court.ts in the TypeScript game): people a house sets to
 * work for it. Family members serve for nothing; colony notables, looking for
 * a place, ask a wage and may walk out if poorly paid or poorly led. Ministers
 * run an area in place of the head, directors run a building, governors an
 * outpost, envoys sit at another house's court and spies hide in it. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "util.h"

const char *const POST_NAMES[POST_KINDS] = {"", "Minister", "Director", "Governor", "Envoy", "Spy", "Commander"};
const char *const POST_TEXT[POST_KINDS] = {
    "",
    "Runs one area for the house in place of its head.",
    "Manages one building: more output, a smaller crew.",
    "Runs an outpost: claims priced from it cost half per hex, and it brings influence.",
    "Lives at another house's court: it warms to you, and you hear what it plans.",
    "Planted in another house: you see around its seat, your schemes against it go better, and the spy may be caught.",
    "Leads one soldier or drone in the field: each point of war skill makes it stronger, and a commander may fall when it is killed.",
};
const char *const MINISTRIES[SKILL_COUNT] = {"industry", "the treasury", "diplomacy", "war", "science", "intelligence"};

/* How much a computer house cares about each ministry. */
static const double AI_AREA_WEIGHT[SKILL_COUNT] = {1.2, 1.2, 0.5, 0.4, 0.8, 0.3};
/* Loyalty from a courtier's own nature, and from the head's manner. */
static const struct {
    int trait, amount;
} LOYALTY_TRAITS[] = {{TR_CONTENT, 10}, {TR_KIND, 5}, {TR_AMBITIOUS, -12}, {TR_GREEDY, -8}, {TR_PARANOID, -5}},
  HEAD_TRAITS[] = {{TR_CHARISMATIC, 10}, {TR_KIND, 6}, {TR_GENEROUS, 6}, {TR_PARANOID, -10}, {TR_RUTHLESS, -6}, {TR_GREEDY, -4}};

static bool valid_faction(const Game *g, int f) { return f >= 0 && f < g->faction_count && g->factions[f].used; }

bool has_court(const Game *g, int f) { return valid_faction(g, f) && !g->factions[f].gone; }

static bool serves(const Game *g, int who, int f) {
    if (who < 0 || who >= g->people_count) return false;
    const Person *c = &g->people[who];
    return alive(c) && c->employer == f && c->post != POST_NONE;
}

int courtiers(const Game *g, int f, int *out) {
    if (!valid_faction(g, f)) return 0;
    const Faction *h = &g->factions[f];
    int n = 0;
    for (int k = 0; k < h->court_count; k++)
        if (serves(g, h->court[k], f)) out[n++] = h->court[k];
    return n;
}

bool in_family(const Game *g, int who, int f) { return f >= 0 && g->people[who].household == f; }

int seekers(const Game *g, int *out) {
    int n = 0;
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (c->seeking >= 0 && alive(c) && c->employer < 0) out[n++] = k;
    }
    return n;
}

static bool free_to_serve(const Game *g, int who, int f) {
    const Person *c = &g->people[who];
    const Faction *h = &g->factions[f];
    bool body = c->fate == FATE_NONE || (c->fate == FATE_ROBOT && g->laws[LAW_UNDYING] != UNDYING_NONE);
    return c->household == f && alive(c) && body && who != h->head && c->post == POST_NONE &&
           age_of(c, g->day) >= ADULT_AGE;
}

int free_family(const Game *g, int f, int *out) {
    int n = 0;
    if (!valid_faction(g, f)) return 0;
    for (int k = 0; k < g->people_count; k++)
        if (free_to_serve(g, k, f)) out[n++] = k;
    return n;
}

int post_skill(Post p) {
    switch (p.kind) {
    case POST_MINISTER: return p.arg;
    case POST_DIRECTOR: return SK_INDUSTRY;
    case POST_SPY: return SK_INTRIGUE;
    case POST_COMMANDER: return SK_WAR;
    default: return SK_DIPLOMACY;
    }
}

int skill_at(const Person *c, Post p) {
    int s[SKILL_COUNT];
    effective_skills(c, s);
    return s[post_skill(p)];
}

int fair_wage(const Person *c) {
    int s[SKILL_COUNT], best = 0;
    effective_skills(c, s);
    for (int k = 0; k < SKILL_COUNT; k++) best = imax(best, s[k]);
    return (int)js_round(WAGE_BASE + WAGE_PER_SKILL * best);
}

int wage_of(const Game *g, int who) {
    const Person *c = &g->people[who];
    if (c->employer < 0 || in_family(g, who, c->employer)) return 0;
    return c->wage;
}

int wage_bill(const Game *g, int f) {
    int list[COURT_MAX], n = courtiers(g, f, list), bill = 0;
    for (int k = 0; k < n; k++) bill += wage_of(g, list[k]);
    return bill;
}

void post_name(const Game *g, Post p, char *out, int n) {
    switch (p.kind) {
    case POST_MINISTER: snprintf(out, n, "Minister of %s", p.arg >= 0 && p.arg < SKILL_COUNT ? MINISTRIES[p.arg] : "nothing"); break;
    case POST_DIRECTOR:
    case POST_GOVERNOR: {
        int b = p.arg >= 0 && p.arg < world_size(&g->world) ? g->world.tiles[p.arg].building : B_NONE;
        char what[32];
        snprintf(what, sizeof what, "%s", b ? BUILDINGS[b].name : p.kind == POST_GOVERNOR ? "outpost" : "building");
        for (char *s = what; *s; s++)
            if (*s >= 'A' && *s <= 'Z') *s = (char)(*s + 32);
        snprintf(out, n, "%s of the %s", POST_NAMES[p.kind], what);
        break;
    }
    case POST_ENVOY:
    case POST_SPY: {
        const char *h = valid_faction(g, p.arg) ? g->factions[p.arg].name : "a lost house";
        snprintf(out, n, "%s %s %s", POST_NAMES[p.kind], p.kind == POST_ENVOY ? "to" : "in", h);
        break;
    }
    case POST_COMMANDER: {
        const Unit *x = p.arg >= 0 && p.arg < g->unit_count && g->units[p.arg].used ? &g->units[p.arg] : NULL;
        if (!x) snprintf(out, n, "Commander of a lost unit");
        else snprintf(out, n, "Commander of a %s at hex %d, %d", x->kind == UNIT_DRONE ? "drone" : "soldier", x->at % g->world.width, x->at / g->world.width);
        break;
    }
    default: snprintf(out, n, "No post"); break;
    }
}

static bool same_post(Post a, Post b) { return a.kind == b.kind && a.arg == b.arg; }

int holder_of(const Game *g, int f, Post p) {
    int list[COURT_MAX], n = courtiers(g, f, list);
    for (int k = 0; k < n; k++)
        if (same_post(post_of(&g->people[list[k]]), p)) return list[k];
    return -1;
}

const char *post_block(const Game *g, int f, Post p) {
    switch (p.kind) {
    case POST_MINISTER: return p.arg >= 0 && p.arg < SKILL_COUNT ? NULL : "No such ministry";
    case POST_DIRECTOR: {
        if (p.arg < 0 || p.arg >= world_size(&g->world)) return "Not one of your buildings";
        const Tile *t = &g->world.tiles[p.arg];
        if (t->owner != f || !t->building) return "Not one of your buildings";
        if (t->building == B_OUTPOST || t->building == B_HALL) return "Halls and outposts take a governor";
        if (t->building == B_HABITAT) return "Homes need no director";
        return NULL;
    }
    case POST_GOVERNOR: {
        if (p.arg < 0 || p.arg >= world_size(&g->world)) return "Not one of your outposts";
        const Tile *t = &g->world.tiles[p.arg];
        return t->owner == f && t->building == B_OUTPOST ? NULL : "Not one of your outposts";
    }
    case POST_ENVOY:
    case POST_SPY:
        if (!valid_faction(g, p.arg) || g->factions[p.arg].gone || p.arg == f) return "No such house";
        return NULL;
    case POST_COMMANDER:
        return p.arg >= 0 && p.arg < g->unit_count && g->units[p.arg].used && g->units[p.arg].owner == f ? NULL : "Not one of your units";
    default: return "No such post";
    }
}

int all_posts(const Game *g, int f, Post *out, int max) {
    int n = 0;
    for (int s = 0; s < SKILL_COUNT && n < max; s++) out[n++] = (Post){POST_MINISTER, (int16_t)s};
    for (int i = 0; i < world_size(&g->world) && n < max; i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner != f || !t->building) continue;
        if (t->building == B_OUTPOST) out[n++] = (Post){POST_GOVERNOR, (int16_t)i};
        else if (t->building != B_HALL && t->building != B_HABITAT) out[n++] = (Post){POST_DIRECTOR, (int16_t)i};
    }
    for (int x = 0; x < g->faction_count; x++) {
        if (x == f || !has_court(g, x)) continue;
        if (n < max) out[n++] = (Post){POST_ENVOY, (int16_t)x};
        if (n < max) out[n++] = (Post){POST_SPY, (int16_t)x};
    }
    for (int u = 0; u < g->unit_count && n < max; u++)
        if (g->units[u].used && g->units[u].owner == f) out[n++] = (Post){POST_COMMANDER, (int16_t)u};
    return n;
}

int open_posts(const Game *g, int f, Post *out, int max) {
    Post all[MAP_MAX_TILES / 4];
    int n = all_posts(g, f, all, (int)(sizeof all / sizeof all[0])), m = 0;
    for (int k = 0; k < n && m < max; k++)
        if (holder_of(g, f, all[k]) < 0) out[m++] = all[k];
    return m;
}

const char *can_appoint(const Game *g, int f, int who, Post p) {
    static char why[96];
    if (!has_court(g, f)) return "No court to appoint to";
    if (who < 0 || who >= g->people_count || !alive(&g->people[who])) return "No one by that name";
    const char *block = post_block(g, f, p);
    if (block) return block;
    const Person *c = &g->people[who];
    bool mine = serves(g, who, f);
    if (!mine && !free_to_serve(g, who, f) && !(c->seeking >= 0 && c->employer < 0)) {
        if (c->employer >= 0 && c->post) {
            snprintf(why, sizeof why, "Serves %s", g->factions[c->employer].name);
            return why;
        }
        return "Not free to serve";
    }
    int holder = holder_of(g, f, p);
    if (holder == who) return "Already holds that post";
    if (holder >= 0) {
        snprintf(why, sizeof why, "%s holds that post", g->people[holder].name);
        return why;
    }
    int court[COURT_MAX];
    if (!mine && courtiers(g, f, court) >= COURT_MAX) return "Your court is full";
    if (!mine && !in_family(g, who, f) && g->factions[f].credits < fair_wage(c)) {
        snprintf(why, sizeof why, "Asks %d credits a quarter, you have %d", fair_wage(c), g->factions[f].credits);
        return why;
    }
    return NULL;
}

static void drop_from_court(Game *g, int f, int who) {
    Faction *h = &g->factions[f];
    int m = 0;
    for (int k = 0; k < h->court_count; k++)
        if (h->court[k] != who) h->court[m++] = h->court[k];
    h->court_count = m;
}

void appoint_in(Game *g, int f, int who, Post p) {
    Person *c = &g->people[who];
    if (c->employer != f) {
        if (c->employer >= 0) drop_from_court(g, c->employer, who);
        c->employer = (int8_t)f;
        c->seeking = -1;
        if (!in_family(g, who, f)) {
            c->wage = (int16_t)fair_wage(c);
            c->loyalty = LOYALTY_START;
        }
    }
    c->post = p.kind;
    c->post_arg = p.arg;
    if (p.kind == POST_COMMANDER) g->units[p.arg].leader = (int16_t)who;
    /* The list keeps those who left or died until the court's day: they make room now. */
    Faction *h = &g->factions[f];
    int m = 0;
    for (int k = 0; k < h->court_count; k++)
        if (h->court[k] != who && serves(g, h->court[k], f)) h->court[m++] = h->court[k];
    h->court_count = m;
    if (h->court_count < COURT_MAX) h->court[h->court_count++] = (int16_t)who;
}

void release_post(Game *g, int who) {
    Person *c = &g->people[who];
    int f = c->employer;
    if (c->post == POST_COMMANDER && c->post_arg >= 0 && c->post_arg < UNIT_MAX && g->units[c->post_arg].leader == who) g->units[c->post_arg].leader = -1;
    bool family = f >= 0 && in_family(g, who, f);
    if (f >= 0) drop_from_court(g, f, who);
    c->post = POST_NONE;
    c->post_arg = 0;
    c->employer = -1;
    c->wage = 0;
    c->loyalty = 0;
    if (!family && alive(c) && c->household < 0) c->seeking = g->day;
}

const char *do_appoint(Game *g, int who, Post p) {
    const char *why = can_appoint(g, g->player, who, p);
    if (why) return why;
    appoint_in(g, g->player, who, p);
    /* A spy's eyes open at once. */
    if (p.kind == POST_SPY) fog_look(g);
    return NULL;
}

const char *do_dismiss(Game *g, int who) {
    if (!serves(g, who, g->player)) return "Not at your court";
    release_post(g, who);
    return NULL;
}

/* --- What the court does ------------------------------------------------------------------- */

static int find_post(const Game *g, int f, int kind, int arg) {
    if (!valid_faction(g, f) || !g->factions[f].court_count) return -1;
    return holder_of(g, f, (Post){(uint8_t)kind, (int16_t)arg});
}

int minister_of(const Game *g, int f, int skill) { return find_post(g, f, POST_MINISTER, skill); }

void with_ministers(const Game *g, int f, int skills[SKILL_COUNT]) {
    int list[COURT_MAX], n = courtiers(g, f, list);
    for (int k = 0; k < n; k++) {
        const Person *c = &g->people[list[k]];
        if (c->post != POST_MINISTER) continue;
        int s[SKILL_COUNT], area = c->post_arg;
        effective_skills(c, s);
        int run = imin(MAX_SKILL, s[area] + (int)floor(skills[area] * HEAD_SHARE));
        skills[area] = imax(skills[area], run);
    }
}

int director_at(const Game *g, int index) { return find_post(g, g->world.tiles[index].owner, POST_DIRECTOR, index); }

int governed(const Game *g, int f, int *out, int max) {
    int list[COURT_MAX], n = courtiers(g, f, list), m = 0;
    for (int k = 0; k < n && m < max; k++) {
        const Person *c = &g->people[list[k]];
        if (c->post == POST_GOVERNOR && g->world.tiles[c->post_arg].owner == f) out[m++] = c->post_arg;
    }
    return m;
}

int governor_influence(const Game *g, int f) {
    int list[COURT_MAX], n = courtiers(g, f, list), total = 0;
    for (int k = 0; k < n; k++) {
        const Person *c = &g->people[list[k]];
        if (c->post != POST_GOVERNOR) continue;
        int s[SKILL_COUNT];
        effective_skills(c, s);
        total += imax(1, s[SK_DIPLOMACY] / GOVERNOR_INFLUENCE_PER);
    }
    return total;
}

int agent_in(const Game *g, int f, int kind, int target) { return find_post(g, f, kind, target); }

int counter_intrigue(const Game *g, int f) {
    int m = minister_of(g, f, SK_INTRIGUE);
    if (m < 0) return 0;
    int s[SKILL_COUNT];
    effective_skills(&g->people[m], s);
    return s[SK_INTRIGUE];
}

int spy_scheme_bonus(const Game *g, int f, int target) {
    int spy = agent_in(g, f, POST_SPY, target), bonus = 0;
    if (spy >= 0) bonus = skill_at(&g->people[spy], (Post){POST_SPY, (int16_t)target}) * SPY_SCHEME_PER_INTRIGUE;
    return bonus - counter_intrigue(g, target) * COUNTER_SCHEME;
}

static double cunning(const Game *g, int f) {
    const Person *h = head_of(g, f);
    return h && alive(h) ? temper_cunning(h) : 0;
}

static double aggression(const Game *g, int f) {
    const Person *h = head_of(g, f);
    return h && alive(h) ? temper_aggression(h) : 0;
}

double caught_chance(const Game *g, int spy) {
    const Person *c = &g->people[spy];
    int target = c->post_arg, s[SKILL_COUNT];
    effective_skills(c, s);
    double p = SPY_CAUGHT - s[SK_INTRIGUE] * SPY_CAUGHT_PER_INTRIGUE + cunning(g, target) * SPY_CAUGHT_CUNNING + counter_intrigue(g, target) * COUNTER_CAUGHT;
    return fmax(SPY_CAUGHT_MIN, p);
}

double war_minister_bonus(const Game *g, int f) {
    int m = minister_of(g, f, SK_WAR);
    if (m < 0) return 0;
    int s[SKILL_COUNT];
    effective_skills(&g->people[m], s);
    return s[SK_WAR] * WAR_PER_POINT;
}

/* --- Loyalty ---------------------------------------------------------------------------------- */

int loyalty_target(const Game *g, int who, int f, bool unpaid) {
    const Person *c = &g->people[who];
    double t = LOYALTY_BASE;
    for (size_t k = 0; k < sizeof LOYALTY_TRAITS / sizeof LOYALTY_TRAITS[0]; k++)
        if (has_trait(c, LOYALTY_TRAITS[k].trait)) t += LOYALTY_TRAITS[k].amount;
    const Person *head = head_of(g, f);
    if (head && alive(head)) {
        int s[SKILL_COUNT];
        effective_skills(head, s);
        t += (s[SK_DIPLOMACY] - 5) * LOYALTY_PER_DIPLOMACY;
        for (size_t k = 0; k < sizeof HEAD_TRAITS / sizeof HEAD_TRAITS[0]; k++)
            if (has_trait(head, HEAD_TRAITS[k].trait)) t += HEAD_TRAITS[k].amount;
    }
    double fair = fair_wage(c);
    t += (wage_of(g, who) - fair) / fair * 50;
    if (unpaid) t += LOYALTY_UNPAID;
    return (int)fmax(0, fmin(100, t));
}

const char *loyalty_word(const Game *g, int who) {
    const Person *c = &g->people[who];
    if (c->employer < 0 || in_family(g, who, c->employer)) return "family";
    int n = c->loyalty;
    if (n >= 75) return "devoted";
    if (n >= 55) return "loyal";
    if (n >= 40) return "restless";
    if (n >= QUIT_BELOW) return "disloyal";
    return "about to leave";
}

/* --- The season -------------------------------------------------------------------------------- */

static void news(SeasonReport *rep, const char *line) {
    if (rep && rep->family_count < REPORT_NEWS) snprintf(rep->family[rep->family_count++], NEWS_LEN, "%s", line);
}

static void lower_post(const Game *g, Post p, char *out, int n) {
    post_name(g, p, out, n);
    if (out[0] >= 'A' && out[0] <= 'Z') out[0] = (char)(out[0] + 32);
}

/* Drops posts that no longer make sense: a building lost, a house gone, a family member who now leads. */
static void check_posts(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    int m = 0;
    for (int k = 0; k < h->court_count; k++) {
        int who = h->court[k];
        if (serves(g, who, f)) h->court[m++] = (int16_t)who;
        else if (who >= 0 && who < g->people_count && g->people[who].employer == f) {
            /* The dead hold no post. */
            Person *c = &g->people[who];
            c->post = POST_NONE, c->employer = -1, c->wage = 0, c->loyalty = 0;
        }
    }
    h->court_count = m;
    int list[COURT_MAX], n = courtiers(g, f, list);
    for (int k = 0; k < n; k++) {
        int who = list[k];
        bool leads = who == h->head;
        if (!leads && !post_block(g, f, post_of(&g->people[who]))) continue;
        if (f == g->player && !leads) {
            char name[48], post[64], line[NEWS_LEN];
            full_name(g, &g->people[who], name, sizeof name);
            lower_post(g, post_of(&g->people[who]), post, sizeof post);
            snprintf(line, sizeof line, "%s lost their post as %s.", name, post);
            news(rep, line);
        }
        release_post(g, who);
    }
}

static void court_of(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    check_posts(g, f, rep);
    bool yours = f == g->player;
    int bill = wage_bill(g, f);
    bool unpaid = bill > 0 && h->credits < bill;
    char line[NEWS_LEN], name[48], post[64];
    if (bill) {
        h->credits -= imin(bill, imax(0, h->credits));
        if (yours) {
            if (unpaid) snprintf(line, sizeof line, "Your court went unpaid this quarter.");
            else snprintf(line, sizeof line, "You paid your court %d credits.", bill);
            news(rep, line);
        }
    }
    int list[COURT_MAX], n = courtiers(g, f, list);
    for (int k = 0; k < n; k++) {
        int who = list[k];
        Person *c = &g->people[who];
        Post p = post_of(c);
        bool family = in_family(g, who, f);
        full_name(g, c, name, sizeof name);
        lower_post(g, p, post, sizeof post);
        if (p.kind == POST_ENVOY) {
            int gain = ENVOY_OPINION + skill_at(c, p) / ENVOY_PER;
            if (opinion_of(g, p.arg, f) < ENVOY_CAP) shift_opinion(g, p.arg, f, gain);
        }
        if (p.kind == POST_SPY && game_rand(g) < caught_chance(g, who)) {
            int target = p.arg;
            shift_opinion(g, target, f, SPY_CAUGHT_OPINION);
            snprintf(line, sizeof line, "%s, a spy for %s, was caught at the court of %s.", name, yours ? "your house" : h->name, g->factions[target].name);
            if (yours || target == g->player) {
                news(rep, line);
                add_chronicle(g, "%s", line);
            }
            if (yours) g->grievances |= (uint8_t)(1u << target);
            if (target == g->player) g->claims |= (uint8_t)(1u << f);
            /* Caught spies are sent home in disgrace: family come back, notables are finished. */
            release_post(g, who);
            g->people[who].seeking = -1;
            continue;
        }
        if (family) continue;
        /* Loyalty drifts toward what their pay and the head's manner deserve. */
        int target = loyalty_target(g, who, f, unpaid);
        c->loyalty = (int8_t)js_round(c->loyalty + (target - c->loyalty) * LOYALTY_DRIFT);
        if (c->loyalty < QUIT_BELOW && game_rand(g) < QUIT_CHANCE) {
            if (yours) {
                snprintf(line, sizeof line, "%s left your court: %s is empty.", name, post);
                news(rep, line);
            }
            release_post(g, who);
            continue;
        }
        bool wants = has_trait(c, TR_AMBITIOUS) || has_trait(c, TR_GREEDY);
        if (yours && !h->ai && wants && c->loyalty < RAISE_BELOW && game_rand(g) < RAISE_CHANCE) {
            bool open = false;
            for (int e = 0; e < g->event_count; e++) open |= g->events[e].def == EV_RAISE;
            if (!open) queue_event(g, EV_RAISE, who);
        }
    }
}

/* Whether anyone keeps a spy at f's court. */
static bool spied_by(const Game *g, int f) {
    for (int x = 0; x < g->faction_count; x++)
        if (x != f && agent_in(g, x, POST_SPY, f) >= 0) return true;
    return false;
}

/* What a post is worth to a computer house, given who would fill it. */
static double post_value(const Game *g, int f, int who, Post p) {
    const Person *c = &g->people[who];
    int skill = skill_at(c, p);
    switch (p.kind) {
    case POST_MINISTER: {
        int base[SKILL_COUNT] = {0};
        const Person *head = head_of(g, f);
        if (head && alive(head)) effective_skills(head, base);
        int area = p.arg, run = imin(MAX_SKILL, skill + (int)floor(base[area] * HEAD_SHARE));
        double weight = AI_AREA_WEIGHT[area];
        if (area == SK_WAR) weight += aggression(g, f) * 1.5;
        if (area == SK_INTRIGUE && spied_by(g, f)) weight += 1;
        return run - base[area] >= AI_MINISTER_GAIN ? (run - base[area]) * 2 * weight : 0;
    }
    case POST_DIRECTOR: {
        const Tile *t = &g->world.tiles[p.arg];
        const BuildingDef *def = &BUILDINGS[t->building];
        bool makes = def->deposit;
        for (int r = 0; r < RES_COUNT; r++) makes |= def->outputs[r] > 0;
        return skill >= 6 && makes && !t->paused ? skill * 0.8 : 0;
    }
    case POST_GOVERNOR: return skill >= 4 ? 6 + skill * 0.5 : 0;
    case POST_ENVOY: {
        /* Peaceable houses send envoys to those who dislike them; warlike ones don't bother. */
        int o = opinion_of(g, p.arg, f);
        return aggression(g, f) < 0.5 && o < -10 && o > -60 ? 4 + skill * 0.4 : 0;
    }
    case POST_SPY: {
        double sly = cunning(g, f);
        return sly >= 0.4 && opinion_of(g, f, p.arg) < 0 ? sly * 10 + skill * 0.4 : 0;
    }
    default: return 0;
    }
}

/* A computer house fills a post now and then: family first (they cost nothing),
 * notables if it can spare the wage; and it may lure away another house's restless minister. */
void court_day(Game *g, SeasonReport *rep) {
    for (int f = 0; f < g->faction_count; f++) {
        if (!g->factions[f].used || g->factions[f].gone) continue;
        int list[COURT_MAX], n = courtiers(g, f, list);
        for (int k = 0; k < n; k++) {
            int who = list[k];
            Person *c = &g->people[who];
            /* Outsiders grow old and die like anyone; family members die with their family. */
            if (in_family(g, who, f) || game_rand(g) >= yearly_death_chance(c, age_of(c, g->day)) / DAYS_PER_YEAR) continue;
            c->died = g->day;
            if (f == g->player) {
                char name[48], post[64], line[NEWS_LEN];
                full_name(g, c, name, sizeof name);
                lower_post(g, post_of(c), post, sizeof post);
                snprintf(line, sizeof line, "%s, your %s, died.", name, post);
                news(rep, line);
                add_chronicle(g, "%s", line);
            }
            release_post(g, who);
        }
    }
}

void ai_court(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    int bill = wage_bill(g, f);
    int list[COURT_MAX], n = courtiers(g, f, list), paid = 0;
    for (int k = 0; k < n; k++) paid += !in_family(g, list[k], f);
    /* Short of money: the least useful paid courtier goes. */
    if (bill && h->credits < bill * AI_FIRE_SEASONS) {
        int worst = -1;
        double low = 0;
        for (int k = 0; k < n; k++) {
            int who = list[k];
            if (in_family(g, who, f)) continue;
            double v = post_value(g, f, who, post_of(&g->people[who])) / imax(1, wage_of(g, who));
            if (worst < 0 || v < low) worst = who, low = v;
        }
        if (worst >= 0) release_post(g, worst);
        return;
    }
    if (game_rand(g) > 0.35 || h->court_count >= COURT_MAX) return;
    int room = AI_MINISTERS_MIN + imax(0, h->credits - AI_HIRE_MARGIN) / 800;
    bool can_pay = !wars_of(g, f) && paid < imin(AI_MINISTERS_MAX, room) && h->credits > AI_HIRE_MARGIN + (bill + 25) * AI_WAGE_SEASONS;
    static Post posts[MAP_MAX_TILES / 4];
    int np = open_posts(g, f, posts, (int)(sizeof posts / sizeof posts[0]));
    int pool[PEOPLE_MAX], m = free_family(g, f, pool);
    if (can_pay) m += seekers(g, pool + m);
    int best = -1;
    Post best_post = {0};
    double best_v = 0;
    for (int k = 0; k < m; k++) {
        bool family = in_family(g, pool[k], f);
        for (int j = 0; j < np; j++) {
            double v = post_value(g, f, pool[k], posts[j]);
            if (!v) continue;
            if (!family) v -= fair_wage(&g->people[pool[k]]) * 0.15;
            if (v > 0 && (best < 0 || v > best_v)) best = pool[k], best_post = posts[j], best_v = v;
        }
    }
    if (best >= 0) {
        appoint_in(g, f, best, best_post);
        return;
    }
    if (!can_pay) return;
    /* Lure: a restless minister elsewhere, offered more. */
    for (int x = 0; x < g->faction_count; x++) {
        if (x == f || !has_court(g, x)) continue;
        int theirs[COURT_MAX], t = courtiers(g, x, theirs);
        for (int k = 0; k < t; k++) {
            int who = theirs[k];
            Person *c = &g->people[who];
            if (in_family(g, who, x) || c->loyalty >= LURE_BELOW) continue;
            Post p = post_of(c);
            if (p.kind != POST_MINISTER || holder_of(g, f, p) >= 0) continue;
            if (post_value(g, f, who, p) <= 0 || game_rand(g) > LURE_CHANCE) continue;
            int wage = (int)js_round(wage_of(g, who) * LURE_WAGE);
            if (x == g->player) {
                char name[48], post[64], line[NEWS_LEN];
                full_name(g, c, name, sizeof name);
                lower_post(g, p, post, sizeof post);
                snprintf(line, sizeof line, "%s, your %s, was lured away by %s for %d credits a quarter.", name, post, h->name, wage);
                news(rep, line);
            }
            release_post(g, who);
            appoint_in(g, f, who, p);
            g->people[who].wage = (int16_t)wage;
            return;
        }
    }
}

/* Notables no one needs any more: their slot can hold a new one. */
static void forgotten(const Game *g, uint8_t *free_slot) {
    uint8_t kept[PEOPLE_MAX] = {0};
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (c->spouse >= 0) kept[c->spouse] = 1;
        for (int j = 0; j < 2; j++)
            if (c->parents[j] >= 0) kept[c->parents[j]] = 1;
    }
    for (int f = 0; f < g->faction_count; f++) {
        if (g->factions[f].head >= 0) kept[g->factions[f].head] = 1;
    }
    for (int e = 0; e < g->event_count; e++) {
        const PendingEvent *x = &g->events[e];
        if (x->subject >= 0 && x->subject < PEOPLE_MAX) kept[x->subject] = 1;
        if (x->heir >= 0 && x->heir < PEOPLE_MAX) kept[x->heir] = 1;
        for (int c = 0; c < x->choice_count; c++)
            for (int j = 0; j < x->choices[c].effect_count; j++) {
                int who = x->choices[c].effects[j].who;
                if (who >= 0 && who < PEOPLE_MAX) kept[who] = 1;
            }
    }
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        free_slot[k] = c->notable && c->employer < 0 && c->seeking < 0 && c->household < 0 && !kept[k];
    }
}

void refresh_seekers(Game *g) {
    int list[PEOPLE_MAX], n = seekers(g, list);
    for (int k = 0; k < n; k++)
        if (g->day - g->people[list[k]].seeking >= SEEKER_DAYS) g->people[list[k]].seeking = -1;
    n = seekers(g, list);
    if (n >= SEEKERS) return;
    uint8_t free_slot[PEOPLE_MAX];
    forgotten(g, free_slot);
    int slot = 0, count = g->people_count;
    for (; n < SEEKERS; n++) {
        Person c;
        make_notable(g, SEEKER_AGE_MIN + (int)floor(game_rand(g) * (SEEKER_AGE_MAX - SEEKER_AGE_MIN + 1)), &c);
        c.seeking = g->day;
        while (slot < count && !free_slot[slot]) slot++;
        if (slot < count) g->people[slot++] = c;
        else if (add_person(g, &c) < 0) return;
    }
}

void court_house(Game *g, int f, SeasonReport *rep) {
    Faction *h = &g->factions[f];
    if (!h->used) return;
    if (h->gone) {
        int list[COURT_MAX], n = courtiers(g, f, list);
        for (int k = 0; k < n; k++) release_post(g, list[k]);
        return;
    }
    court_of(g, f, rep);
}

void court_season(Game *g, SeasonReport *rep) {
    for (int f = 0; f < g->faction_count; f++) court_house(g, f, rep);
    refresh_seekers(g);
}
