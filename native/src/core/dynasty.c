/* The family: founding, aging, death, births, coming of age and succession,
 * and what the head of the house does for the colony (src/sim/dynasty.ts,
 * family.ts and people.ts in the TypeScript game). */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "util.h"

/* Yearly chance of death by age (upper bound of the band), checked each season. */
static const struct {
    int up_to;
    double chance;
} MORTALITY[] = {{5, 0.01}, {45, 0.004}, {55, 0.012}, {65, 0.025}, {75, 0.06}, {85, 0.14}, {200, 0.3}};

static int rand_int(Game *g, int n) { return n > 0 ? (int)floor(game_rand(g) * n) % n : 0; }

/* --- Who is who ----------------------------------------------------------------------- */

int age_of(const Person *c, int turn) {
    int until = alive(c) ? turn : c->died;
    return (int)floor((until - c->born) / 4.0);
}

const char *family_name(const Game *g, int house) {
    if (house < 0 || house >= g->faction_count) return "";
    const char *n = g->factions[house].name;
    return strncmp(n, "House ", 6) == 0 ? n + 6 : n;
}

void full_name(const Game *g, const Person *c, char *out, int n) {
    const char *family = family_name(g, c->house);
    if (family[0]) snprintf(out, n, "%s %s", c->name, family);
    else snprintf(out, n, "%s", c->name);
}

const Person *head_of(const Game *g, int f) {
    int h = g->factions[f].head;
    return h >= 0 && h < g->people_count ? &g->people[h] : NULL;
}

void effective_skills(const Person *c, int out[SKILL_COUNT]) {
    for (int s = 0; s < SKILL_COUNT; s++) out[s] = c->skills[s];
    for (int t = 0; t < TRAIT_COUNT; t++)
        if (has_trait(c, t))
            for (int s = 0; s < SKILL_COUNT; s++) out[s] += TRAITS[t].skills[s];
    for (int s = 0; s < SKILL_COUNT; s++) out[s] = imax(0, imin(MAX_SKILL, out[s]));
}

void house_effects(const Game *g, int f, HouseEffects *e) {
    memset(e, 0, sizeof *e);
    const Person *h = head_of(g, f);
    if (h && alive(h)) {
        effective_skills(h, e->skills);
        for (int t = 0; t < TRAIT_COUNT; t++)
            if (has_trait(h, t)) e->mood += TRAITS[t].mood;
        /* Uploaded ancestors advise with a share of their skills, as the council's law allows. */
        for (int k = 0; k < g->people_count; k++) {
            const Person *a = &g->people[k];
            if (a->household != f || a->fate != FATE_UPLOADED) continue;
            int as[SKILL_COUNT];
            effective_skills(a, as);
            for (int s = 0; s < SKILL_COUNT; s++) e->skills[s] += (int)floor(as[s] * LAW_ADVISOR_SHARE[g->laws[LAW_AI]]);
        }
    }
    with_ministers(g, f, e->skills);
    double trade = fmin(PRICE_EDGE_MAX, e->skills[SK_TRADE] * PRICE_EDGE_PER_TRADE);
    e->build_factor = 1 - fmin(BUILD_DISCOUNT_MAX, e->skills[SK_INDUSTRY] * BUILD_DISCOUNT_PER_INDUSTRY);
    e->sell_factor = 1 + trade;
    e->buy_factor = 1 - trade;
    e->upgrade_factor = (1 - fmin(UPGRADE_DISCOUNT_MAX, e->skills[SK_SCIENCE] * UPGRADE_DISCOUNT_PER_SCIENCE)) * LAW_UPGRADE_FACTOR[g->laws[LAW_ROBOTICS]];
}

/* --- The chronicle ---------------------------------------------------------------------- */

void add_chronicle(Game *g, const char *fmt, ...) {
    int slot;
    if (g->chronicle_count < CHRONICLE_MAX) {
        slot = (g->chronicle_start + g->chronicle_count++) % CHRONICLE_MAX;
    } else {
        slot = g->chronicle_start;
        g->chronicle_start = (g->chronicle_start + 1) % CHRONICLE_MAX;
    }
    ChronicleEntry *e = &g->chronicle[slot];
    e->turn = g->turn;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(e->text, sizeof e->text, fmt, ap);
    va_end(ap);
}

const ChronicleEntry *chronicle_at(const Game *g, int k) { return &g->chronicle[(g->chronicle_start + k) % CHRONICLE_MAX]; }

static void news(SeasonReport *rep, const char *line) {
    if (rep && rep->family_count < REPORT_NEWS) snprintf(rep->family[rep->family_count++], NEWS_LEN, "%s", line);
}

/* --- New people ------------------------------------------------------------------------------ */

static void add_trait(uint32_t *traits, int t) {
    int opposite = TRAITS[t].opposite;
    if ((*traits >> t) & 1) return;
    if (opposite != TRAIT_NONE && ((*traits >> opposite) & 1)) return;
    *traits |= 1u << t;
}

static bool name_taken(const Game *g, const char *name, int household) {
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (c->household == household && alive(c) && strcmp(c->name, name) == 0) return true;
    }
    return false;
}

/* A given name nobody living in the household has. */
static void free_name(Game *g, int sex, int household, char *out) {
    const char *pool[NAMES_PER_SEX];
    int n = 0;
    for (int k = 0; k < NAMES_PER_SEX; k++)
        if (!name_taken(g, NAMES[sex][k], household)) pool[n++] = NAMES[sex][k];
    const char *pick = n ? pool[rand_int(g, n)] : NAMES[sex][rand_int(g, NAMES_PER_SEX)];
    snprintf(out, 16, "%s", pick);
}

static void random_genes(Game *g, uint8_t *genes) {
    for (int k = 0; k < GENE_COUNT; k++) genes[k] = (uint8_t)rand_int(g, GENE_RANGES[k]);
}

static void blank_person(Person *c) {
    memset(c, 0, sizeof *c);
    c->died = NOT_DEAD;
    c->parents[0] = c->parents[1] = NOBODY;
    c->spouse = NOBODY;
    c->household = -1;
    c->education = -1;
    c->belief = 0;
    c->employer = -1;
    c->seeking = -1;
}

static int random_belief(Game *g) { return rand_int(g, AGENDA_COUNT); }

/* A child's belief: mostly the parent of the blood's, sometimes the other's, now and then their own. */
static int inherit_belief(Game *g, int blood, int other) {
    double r = game_rand(g);
    if (r < TEMPER.from_blood) return blood;
    if (r < TEMPER.from_blood + TEMPER.from_other) return other;
    return random_belief(g);
}

/* Adds a person; returns their index, or -1 if the book is full. */
int add_person(Game *g, const Person *c) {
    if (g->people_count >= PEOPLE_MAX) return -1;
    g->people[g->people_count] = *c;
    return g->people_count++;
}

/* A possible spouse for `c` from the colony's notable families: specialists. */
static void make_suitor(Game *g, const Person *c, Person *out) {
    blank_person(out);
    out->sex = c->sex == SEX_F ? SEX_M : SEX_F;
    /* The undying court the young. */
    int own = c->fate == FATE_ROBOT ? ROBOT_SUITOR_AGE : age_of(c, g->turn);
    int age = imax(ADULT_AGE, own - 4 + rand_int(g, 9));
    int picks = 1 + rand_int(g, 2);
    for (int k = 0; k < picks; k++) add_trait(&out->traits, rand_int(g, TRAIT_RANDOM));
    for (int s = 0; s < SKILL_COUNT; s++) out->skills[s] = (int8_t)(1 + rand_int(g, 6));
    out->skills[rand_int(g, SKILL_COUNT)] += 5;
    free_name(g, out->sex, c->household, out->name);
    out->belief = (int8_t)random_belief(g);
    out->house = HOUSE_COLONY;
    out->born = (int16_t)(g->turn - age * 4 - rand_int(g, 4));
    out->educated = true;
    random_genes(g, out->genes);
}

void suitor_for(Game *g, int who, Person *out) { make_suitor(g, &g->people[who], out); }

void make_notable(Game *g, int age, Person *out) {
    blank_person(out);
    out->sex = game_rand(g) < 0.5 ? SEX_F : SEX_M;
    int picks = 1 + rand_int(g, 2);
    for (int k = 0; k < picks; k++) add_trait(&out->traits, rand_int(g, TRAIT_RANDOM));
    double grown = fmin(1, age / 30.0);
    for (int s = 0; s < SKILL_COUNT; s++) out->skills[s] = (int8_t)js_round((2 + rand_int(g, 7)) * grown);
    int focus = rand_int(g, SKILL_COUNT);
    out->skills[focus] = (int8_t)imin(MAX_SKILL, out->skills[focus] + SEEKER_FOCUS);
    free_name(g, out->sex, -1, out->name);
    out->house = HOUSE_COLONY;
    out->born = (int16_t)(g->turn - age * 4 - rand_int(g, 4));
    out->belief = (int8_t)random_belief(g);
    out->educated = true;
    out->notable = true;
    random_genes(g, out->genes);
}

/* A newborn: inherited looks and some inherited traits. `a` is the parent of the blood. */
static void make_child(Game *g, const Person *a, const Person *b, int house, Person *out) {
    blank_person(out);
    out->sex = game_rand(g) < 0.5 ? SEX_F : SEX_M;
    const Person *parents[2] = {a, b};
    for (int p = 0; p < 2; p++)
        for (int t = 0; t < TRAIT_COUNT; t++)
            if (has_trait(parents[p], t) && game_rand(g) < TRAITS[t].inherit) add_trait(&out->traits, t);
    for (int s = 0; s < SKILL_COUNT; s++) out->skills[s] = (int8_t)((a->skills[s] + b->skills[s]) / 6 + rand_int(g, 2));
    free_name(g, out->sex, house, out->name);
    out->belief = (int8_t)inherit_belief(g, a->belief, b->belief);
    out->house = (int8_t)house;
    out->born = (int16_t)g->turn;
    for (int k = 0; k < GENE_COUNT; k++) {
        if (game_rand(g) < 0.08) out->genes[k] = (uint8_t)rand_int(g, GENE_RANGES[k]);
        else out->genes[k] = game_rand(g) < 0.5 ? a->genes[k] : b->genes[k];
    }
}

/* --- A founding family ---------------------------------------------------------------------- */

typedef struct {
    int sex, age;
    uint32_t traits;
    int skills[SKILL_COUNT];
    bool educated;
    int belief;
    char name[16];
} Founder;

static void founder_traits(Game *g, int n, uint32_t *out) {
    int count = 0;
    *out = 0;
    for (int k = 0; k < n * 3 && count < n; k++) {
        uint32_t before = *out;
        add_trait(out, rand_int(g, TRAIT_RANDOM));
        if (*out != before) count++;
    }
}

static void founder_skills(Game *g, int age, int focus, int *out) {
    double grown = fmin(1, age / 30.0);
    for (int s = 0; s < SKILL_COUNT; s++) out[s] = (int)js_round((2 + rand_int(g, 6)) * grown);
    if (focus) out[rand_int(g, SKILL_COUNT)] += focus;
}

static void founder_name(Game *g, Founder *all, int count, int sex, char *out) {
    const char *pool[NAMES_PER_SEX];
    int n = 0;
    for (int k = 0; k < NAMES_PER_SEX; k++) {
        bool used = false;
        for (int j = 0; j < count; j++) used |= strcmp(all[j].name, NAMES[sex][k]) == 0;
        if (!used) pool[n++] = NAMES[sex][k];
    }
    snprintf(out, 16, "%s", pool[rand_int(g, n)]);
}

static int between(Game *g, int lo, int hi) { return lo + rand_int(g, hi - lo + 1); }

void found_family(Game *g, int f, int belief) {
    Founder m[2 + FOUND_CHILDREN_MAX];
    memset(m, 0, sizeof m);
    int head_sex = game_rand(g) < 0.5 ? SEX_F : SEX_M;
    int head_belief = belief >= 0 ? belief : random_belief(g);
    int spouse_belief = game_rand(g) < 0.6 ? head_belief : random_belief(g);
    int head_age = between(g, FOUND_HEAD_AGE_MIN, FOUND_HEAD_AGE_MAX);
    int spouse_age = imax(ADULT_AGE + 10, head_age - FOUND_SPOUSE_GAP + rand_int(g, FOUND_SPOUSE_GAP * 2 + 1));
    m[0] = (Founder){.sex = head_sex, .age = head_age, .educated = true, .belief = head_belief};
    founder_name(g, m, 0, head_sex, m[0].name);
    founder_traits(g, 2, &m[0].traits);
    founder_skills(g, head_age, FOUND_HEAD_FOCUS, m[0].skills);
    m[1] = (Founder){.sex = 1 - head_sex, .age = spouse_age, .educated = true, .belief = spouse_belief};
    founder_name(g, m, 1, m[1].sex, m[1].name);
    founder_traits(g, 2, &m[1].traits);
    founder_skills(g, spouse_age, 0, m[1].skills);
    int youngest = imin(head_age, spouse_age) - 20;
    int children = between(g, FOUND_CHILDREN_MIN, FOUND_CHILDREN_MAX);
    int ages[FOUND_CHILDREN_MAX];
    for (int k = 0; k < children; k++) ages[k] = imin(youngest, between(g, FOUND_CHILD_AGE_MIN, FOUND_CHILD_AGE_MAX));
    /* Eldest first. */
    for (int a = 0; a < children; a++)
        for (int b = a + 1; b < children; b++)
            if (ages[b] > ages[a]) {
                int t = ages[a];
                ages[a] = ages[b];
                ages[b] = t;
            }
    for (int k = 0; k < children; k++) {
        Founder *c = &m[2 + k];
        c->sex = game_rand(g) < 0.5 ? SEX_F : SEX_M;
        c->age = ages[k];
        founder_name(g, m, 2 + k, c->sex, c->name);
        founder_traits(g, game_rand(g) < 0.5 ? 1 : 0, &c->traits);
        founder_skills(g, ages[k], 0, c->skills);
        c->educated = ages[k] >= ADULT_AGE;
        c->belief = inherit_belief(g, head_belief, spouse_belief);
    }
    int first = g->people_count;
    for (int k = 0; k < 2 + children; k++) {
        Person p;
        blank_person(&p);
        snprintf(p.name, sizeof p.name, "%s", m[k].name);
        p.sex = (uint8_t)m[k].sex;
        p.house = (int8_t)f;
        p.household = (int8_t)f;
        /* Birthdays spread over the year. */
        p.born = (int16_t)(-m[k].age * 4 - (1 + rand_int(g, 3)));
        p.traits = m[k].traits;
        for (int s = 0; s < SKILL_COUNT; s++) p.skills[s] = (int8_t)m[k].skills[s];
        p.educated = m[k].educated;
        p.belief = (int8_t)m[k].belief;
        random_genes(g, p.genes);
        if (k == 0) p.spouse = (int16_t)(first + 1);
        if (k == 1) p.spouse = (int16_t)first;
        if (k >= 2) p.parents[0] = (int16_t)first, p.parents[1] = (int16_t)(first + 1);
        add_person(g, &p);
    }
    g->factions[f].head = first;
}

static void matches(Game *g, int f);

/* --- Succession --------------------------------------------------------------------------------- */

static bool may_inherit(const Game *g, int k, int household) {
    const Person *c = &g->people[k];
    /* The undying inherit only where the law gives them full rights. */
    return alive(c) && c->household == household && (c->fate != FATE_ROBOT || g->laws[LAW_UNDYING] == UNDYING_FULL);
}

/* The first living heir down `id`'s line: eldest child first, an eldest who died passing the claim to their own. */
static int line_of(const Game *g, int id, int household, uint8_t *seen) {
    for (;;) {
        /* Children of id not yet seen, eldest first. */
        int best = -1;
        for (int k = 0; k < g->people_count; k++) {
            const Person *c = &g->people[k];
            if (seen[k] || (c->parents[0] != id && c->parents[1] != id)) continue;
            if (best < 0 || c->born < g->people[best].born) best = k;
        }
        if (best < 0) return -1;
        seen[best] = 1;
        if (may_inherit(g, best, household)) return best;
        int deeper = line_of(g, best, household, seen);
        if (deeper >= 0) return deeper;
    }
}

int find_heir(const Game *g, int dead_id) {
    const Person *dead = &g->people[dead_id];
    int household = dead->household != -1 && dead->household != HOUSE_COLONY ? dead->household : g->player;
    uint8_t seen[PEOPLE_MAX] = {0};
    seen[dead_id] = 1;
    int direct = line_of(g, dead_id, household, seen);
    if (direct >= 0) return direct;
    for (int p = 0; p < 2; p++) {
        if (dead->parents[p] < 0) continue;
        int sibling = line_of(g, dead->parents[p], household, seen);
        if (sibling >= 0) return sibling;
    }
    /* Anyone else of the blood, eldest first. */
    int best = -1;
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (k == dead_id || !may_inherit(g, k, household) || c->house != household) continue;
        if (best < 0 || c->born < g->people[best].born) best = k;
    }
    return best;
}

/* The card asking what becomes of the dead: let go, uploaded, or a robot body. */
static void fate_event(Game *g, int who, int heir) {
    PendingEvent *e = queue_event(g, EV_FATE, who);
    if (!e) return;
    const Person *c = &g->people[who];
    char name[48], heir_name[48];
    full_name(g, c, name, sizeof name);
    const char *her = c->sex == SEX_F ? "her" : "him";
    const char *hers = c->sex == SEX_F ? "her" : "his";
    int age = age_of(c, g->turn);
    e->heir = heir;
    if (heir >= 0) {
        full_name(g, &g->people[heir], heir_name, sizeof heir_name);
        snprintf(e->title, sizeof e->title, "Succession");
        snprintf(e->text, sizeof e->text, "%s has died at %d. %s, %d, now leads the house. What becomes of %s?", name, age, heir_name,
                 age_of(&g->people[heir], g->turn), c->name);
    } else {
        snprintf(e->title, sizeof e->title, "%s has died", c->name);
        snprintf(e->text, sizeof e->text, "%s has died at %d. What becomes of %s?", name, age, her);
    }
    Choice *let = &e->choices[e->choice_count++];
    snprintf(let->label, sizeof let->label, "Let %s go", her);
    let->effects[let->effect_count++] = (Effect){.kind = EF_FATE, .who = (int16_t)who, .what = FATE_GONE};
    snprintf(let->note, sizeof let->note, "Remembered in the chronicle");
    Choice *up = &e->choices[e->choice_count++];
    snprintf(up->label, sizeof up->label, "Upload the mind");
    up->effects[up->effect_count++] = (Effect){.kind = EF_CREDITS, .amount = -UPLOAD_COST};
    up->effects[up->effect_count++] = (Effect){.kind = EF_FATE, .who = (int16_t)who, .what = FATE_UPLOADED};
    snprintf(up->note, sizeof up->note, "Advises the house with half of %s skills", hers);
    /* A robot body: alive again. A head may keep the house while the undying may lead. */
    int cost = robot_cost(g);
    const char *locked = robot_blocked(g);
    for (int lead = heir >= 0 && undying_may_lead(g) ? 1 : 0; lead >= 0; lead--) {
        Choice *r = &e->choices[e->choice_count++];
        snprintf(r->label, sizeof r->label, "%s", lead ? "A robot body, and keep the house" : heir >= 0 ? "A robot body; the heir leads" : "A robot body");
        r->effects[r->effect_count++] = (Effect){.kind = EF_CREDITS, .amount = -cost};
        r->effects[r->effect_count++] = (Effect){.kind = EF_GOODS, .what = RES_PARTS, .amount = -ROBOT_PARTS};
        r->effects[r->effect_count++] = (Effect){.kind = EF_FATE, .who = (int16_t)who, .what = FATE_ROBOT, .amount = lead};
        if (lead) snprintf(r->note, sizeof r->note, "The heir must wait. Heirs resent the undying");
        else snprintf(r->note, sizeof r->note, "Needs %d machine part a season, or the body wears out", ROBOT_PARTS_PER_SEASON);
        if (locked) snprintf(r->locked, sizeof r->locked, "%s", locked);
    }
}

void handle_death(Game *g, int who, SeasonReport *rep) {
    Person *c = &g->people[who];
    /* A robot body that fails or is shut down: the fate card comes again. */
    if (c->fate == FATE_ROBOT) c->fate = FATE_NONE, c->wear = 0;
    char name[48], line[NEWS_LEN];
    full_name(g, c, name, sizeof name);
    int age = age_of(c, g->turn);
    snprintf(line, sizeof line, "%s died at %d.", name, age);
    add_chronicle(g, "%s", line);
    news(rep, line);
    Faction *house = player(g);
    if (who == house->head) {
        int heir = find_heir(g, who);
        if (heir < 0) {
            g->over = true;
            snprintf(g->over_reason, sizeof g->over_reason, "%s died with no heir. The line has ended.", name);
            add_chronicle(g, "The family line has ended.");
            return;
        }
        house->head = heir;
        if (g->people[heir].post) release_post(g, heir);
        char heir_name[48];
        full_name(g, &g->people[heir], heir_name, sizeof heir_name);
        add_chronicle(g, "%s became head of the house at %d.", heir_name, age_of(&g->people[heir], g->turn));
        snprintf(line, sizeof line, "%s is the new head of the house.", heir_name);
        news(rep, line);
        fate_event(g, who, heir);
    } else if (age >= ADULT_AGE) {
        fate_event(g, who, -1);
    }
}

/* --- The season -------------------------------------------------------------------------------------- */

double yearly_death_chance(const Person *c, int age) {
    int n = (int)(sizeof MORTALITY / sizeof MORTALITY[0]);
    double chance = MORTALITY[n - 1].chance;
    for (int k = 0; k < n; k++)
        if (age <= MORTALITY[k].up_to) {
            chance = MORTALITY[k].chance;
            break;
        }
    for (int t = 0; t < TRAIT_COUNT; t++)
        if (has_trait(c, t) && TRAITS[t].mortality > 0) chance *= TRAITS[t].mortality;
    return chance;
}

static bool in_household(const Person *c, int f) { return c->household == f && alive(c); }

static void births(Game *g, int f, SeasonReport *rep) {
    int count = g->people_count;
    for (int k = 0; k < count; k++) {
        Person *c = &g->people[k];
        if (!in_household(c, f) || c->spouse < 0) continue;
        Person *spouse = &g->people[c->spouse];
        /* Each couple once. */
        if (!alive(spouse) || (spouse->household == f && c->spouse < k)) continue;
        int younger = imin(age_of(c, g->turn), age_of(spouse, g->turn));
        if (younger < ADULT_AGE || younger > FERTILE_UP_TO) continue;
        int kids = 0;
        for (int j = 0; j < g->people_count; j++) {
            const Person *x = &g->people[j];
            bool of_c = x->parents[0] == k || x->parents[1] == k, of_s = x->parents[0] == c->spouse || x->parents[1] == c->spouse;
            kids += of_c && of_s;
        }
        double chance = BIRTH_CHANCE * (kids >= BIRTH_SLOWDOWN ? BIRTH_SLOW_FACTOR : 1);
        if (game_rand(g) >= chance) continue;
        /* Children carry the house name of whichever parent is of the blood. */
        const Person *blood = c->house == f ? c : spouse->house == f ? spouse : c;
        const Person *other = blood == c ? spouse : c;
        Person child;
        make_child(g, blood, other, f, &child);
        child.parents[0] = (int16_t)(blood - g->people);
        child.parents[1] = (int16_t)(other - g->people);
        child.household = (int8_t)f;
        int id = add_person(g, &child);
        if (id < 0) return;
        c = &g->people[k];
        if (f != g->player) continue;
        char name[48], line[NEWS_LEN];
        full_name(g, &g->people[id], name, sizeof name);
        snprintf(line, sizeof line, "%s was born to %s and %s.", name, c->name, g->people[c->spouse].name);
        add_chronicle(g, "%s", line);
        news(rep, line);
    }
}

void household_births(Game *g, int f) { births(g, f, NULL); }

void give_trait(uint32_t *traits, int t) { add_trait(traits, t); }

void family_season(Game *g, SeasonReport *rep) {
    int f = g->player;
    if (g->factions[f].head < 0) return;
    /* Robot bodies wear out; the undying do not die of age. */
    robot_season(g, rep);
    if (g->over) return;
    int count = g->people_count;
    for (int k = 0; k < count; k++) {
        Person *c = &g->people[k];
        if (!in_household(c, f) || is_robot(c)) continue;
        if (game_rand(g) < yearly_death_chance(c, age_of(c, g->turn)) / 4) {
            c->died = (int16_t)g->turn;
            handle_death(g, k, rep);
            if (g->over) return;
        }
    }
    births(g, f, rep);
    /* Birthdays: skills grow, and children of age choose a teacher. */
    count = g->people_count;
    for (int k = 0; k < count; k++) {
        Person *c = &g->people[k];
        if (!in_household(c, f) || g->turn <= c->born || (g->turn - c->born) % 4 != 0) continue;
        int age = age_of(c, g->turn);
        if (age > ADULT_AGE && age <= GROWTH_UNTIL && game_rand(g) < GROWTH_CHANCE) {
            int s = rand_int(g, SKILL_COUNT);
            c->skills[s] = (int8_t)imin(MAX_SKILL, c->skills[s] + 1);
        }
        if (age == ADULT_AGE && !c->educated) {
            if (!g->factions[f].ai) {
                queue_event(g, EV_EDUCATION, k);
                continue;
            }
            /* Played by the computer, your house schools its children as the others do. */
            c->educated = true;
            int s = rand_int(g, SKILL_COUNT);
            c->skills[s] = (int8_t)imin(MAX_SKILL, c->skills[s] + RIVAL_SCHOOLING);
        }
    }
    if (g->factions[f].ai) matches(g, f);
}

/* --- What a house is like: its head's belief and temper ------------------------------------------ */

int agenda_of(const Game *g, int f) {
    const Person *h = head_of(g, f);
    return h ? h->belief : 0;
}

static double clamp01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

double temper_aggression(const Person *c) {
    if (!c) return 0.2;
    int s[SKILL_COUNT];
    effective_skills(c, s);
    double a = AGENDAS[c->belief].aggression + s[SK_WAR] * TEMPER.per_war;
    for (int t = 0; t < TRAIT_COUNT; t++)
        if (has_trait(c, t)) a += TEMPER.aggression[t];
    return clamp01(a - 0.1);
}

double temper_cunning(const Person *c) {
    if (!c) return 0.2;
    int s[SKILL_COUNT];
    effective_skills(c, s);
    double a = AGENDAS[c->belief].cunning + s[SK_INTRIGUE] * TEMPER.per_intrigue;
    for (int t = 0; t < TRAIT_COUNT; t++)
        if (has_trait(c, t)) a += TEMPER.cunning[t];
    return clamp01(a - 0.1);
}

void temper_word(double aggression, double cunning, char *out, int n) {
    const char *war = aggression >= 0.55 ? "warlike" : aggression >= 0.3 ? "watchful" : "peaceable";
    const char *plot = cunning >= 0.55 ? "scheming" : cunning >= 0.3 ? "guarded" : "open";
    snprintf(out, n, "%s and %s", war, plot);
}

int belief_affinity(int a, int b) {
    if (a < 0 || b < 0) return 0;
    if (a == b) return 1;
    return (AGENDAS[a].opposed >> b & 1) || (AGENDAS[b].opposed >> a & 1) ? -1 : 0;
}

/* --- The rival houses' families ------------------------------------------------------------------- */

/* A rival head has died (already marked): the heir by blood leads, or a cousin if the line is empty. */
static void succeed(Game *g, int f, int dead) {
    Faction *house = &g->factions[f];
    int heir = find_heir(g, dead);
    if (heir < 0) {
        Person cousin;
        blank_person(&cousin);
        cousin.sex = game_rand(g) < 0.5 ? SEX_F : SEX_M;
        int age = RIVAL_COUSIN_AGE + rand_int(g, 20);
        free_name(g, cousin.sex, f, cousin.name);
        cousin.house = (int8_t)f;
        cousin.household = (int8_t)f;
        cousin.born = (int16_t)(g->turn - age * 4 - rand_int(g, 4));
        for (int k = 0; k < 2; k++) add_trait(&cousin.traits, rand_int(g, TRAIT_RANDOM));
        for (int s = 0; s < SKILL_COUNT; s++) cousin.skills[s] = (int8_t)(2 + rand_int(g, 6));
        cousin.educated = true;
        cousin.belief = (int8_t)random_belief(g);
        random_genes(g, cousin.genes);
        heir = add_person(g, &cousin);
        if (heir < 0) return;
    }
    house->head = heir;
    if (g->people[heir].post) release_post(g, heir);
    /* A house's memory fades with the head who held it. */
    opinion_on_succession(g, f);
    const Person *d = &g->people[dead], *h = &g->people[heir];
    char dname[48], hname[48], temper[48], turn[96];
    full_name(g, d, dname, sizeof dname);
    full_name(g, h, hname, sizeof hname);
    temper_word(temper_aggression(h), temper_cunning(h), temper, sizeof temper);
    char now[24], before[24];
    snprintf(now, sizeof now, "%s", AGENDAS[h->belief].name);
    snprintf(before, sizeof before, "%s", AGENDAS[d->belief].name);
    now[0] = (char)(now[0] + 32), before[0] = (char)(before[0] + 32);
    if (d->belief == h->belief) snprintf(turn, sizeof turn, "%s keeps to the %s", h->name, now);
    else snprintf(turn, sizeof turn, "%s is of the %s, not the %s", h->name, now, before);
    add_chronicle(g, "%s of %s died at %d. %s leads the house now: %s, %s.", dname, house->name, age_of(d, g->turn), hname, turn, temper);
}

/* Grown children of the blood marry, mostly into the colony's notable families, now and then into a friendly house's. */
static void matches(Game *g, int f) {
    int count = g->people_count;
    for (int k = 0; k < count; k++) {
        Person *c = &g->people[k];
        int age = age_of(c, g->turn);
        if (!in_household(c, f) || c->house != f || age < ADULT_AGE + 2 || age > 45) continue;
        if (c->spouse >= 0 && alive(&g->people[c->spouse])) continue;
        if (game_rand(g) >= RIVAL_MATCH_CHANCE) continue;
        int match = house_match(g, f, k);
        if (match >= 0) {
            Offer o = {.kind = OFFER_MARRIAGE, .who = (int16_t)k, .spouse = (int16_t)match};
            make_deal(g, f, g->people[match].household, &o, NULL, 0);
            continue;
        }
        Person spouse;
        make_suitor(g, c, &spouse);
        spouse.household = (int8_t)f;
        spouse.spouse = (int16_t)k;
        int id = add_person(g, &spouse);
        if (id < 0) return;
        g->people[k].spouse = (int16_t)id;
    }
}

void rival_head_died(Game *g, int f, int dead) {
    if (f >= 0 && f < g->faction_count && g->factions[f].head == dead) succeed(g, f, dead);
}

void rival_family_season(Game *g, int f) {
    Faction *house = &g->factions[f];
    if (!house->used || house->gone || house->head < 0) return;
    int count = g->people_count;
    for (int k = 0; k < count; k++) {
        Person *c = &g->people[k];
        if (!in_household(c, f)) continue;
        if (game_rand(g) < yearly_death_chance(c, age_of(c, g->turn)) / 4) {
            c->died = (int16_t)g->turn;
            if (k == house->head) succeed(g, f, k);
        }
    }
    births(g, f, NULL);
    count = g->people_count;
    for (int k = 0; k < count; k++) {
        Person *c = &g->people[k];
        if (!in_household(c, f) || g->turn <= c->born || (g->turn - c->born) % 4 != 0) continue;
        int age = age_of(c, g->turn);
        if (age > ADULT_AGE && age <= GROWTH_UNTIL && game_rand(g) < GROWTH_CHANCE) {
            int s = rand_int(g, SKILL_COUNT);
            c->skills[s] = (int8_t)imin(MAX_SKILL, c->skills[s] + 1);
        }
        /* Schooled at home, in what the house prizes. */
        if (age == ADULT_AGE && !c->educated) {
            c->educated = true;
            int s = rand_int(g, SKILL_COUNT);
            c->skills[s] = (int8_t)imin(MAX_SKILL, c->skills[s] + RIVAL_SCHOOLING);
        }
    }
    matches(g, f);
}
