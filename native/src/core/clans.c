/* The Vael (src/sim/clans.ts and src/data/clans.ts in the TypeScript game):
 * native clans who have lived with the Weave's spores for millennia, every
 * one of them Touched. Each village has a leader, a family and a way of life,
 * the leader's: it warms to houses that leave its forest alone and cools
 * toward those that build close, trades, raids weak neighbours, and can be
 * befriended, hired, allied, protected or driven out. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

const VaelWay VAEL_WAYS[WAY_COUNT] = {
    [WAY_REVERENT] = {"Reverent", "Keepers of the Weave: they bless those who spare its forest and turn on those who cut it.", 0.35, 0.3, 0.3, 2, 1},
    [WAY_TRADERS] = {"Traders", "They carry biomass and medicine to any house that deals fairly with them.", 0.1, 0, 1, 1, 1},
    [WAY_WARY] = {"Wary", "They keep to the deep forest, slow to trust anyone and hard to drive out.", 0.15, 0.1, 0.2, 1, 2},
    [WAY_RAIDERS] = {"Raiders", "They take what they want from the stores of weak neighbours.", 0.7, 1, 0.2, 0.7, 1.2},
};

#define CLAN_NAME_COUNT 8
static const char *const CLAN_NAMES[CLAN_NAME_COUNT] = {"Tallroot", "Ashen Hollow", "the Murmur", "Glimmerfen", "Deepcap", "the Still Water", "Mossward", "the Long Shade"};
static const char *const CLAN_LEADERS[CLAN_NAME_COUNT] = {"Oru", "Sefi", "Anwe", "Tolo", "Imri", "Kasse", "Vehn", "Ulla"};
#define VAEL_NAME_COUNT 36
/* One name each, no family name. */
static const char *const VAEL_NAMES[VAEL_NAME_COUNT] = {
    "Oru", "Sefi", "Anwe", "Tolo", "Imri", "Kasse", "Vehn", "Ulla", "Esk", "Lio", "Maru", "Tesse", "Hollin", "Ree", "Sabe", "Ondo", "Yeva", "Kell",
    "Amri", "Tuvi", "Nesh", "Ilo", "Fen", "Wero", "Saal", "Pim", "Ruun", "Ashe", "Dov", "Keela", "Mosse", "Tarn", "Ivi", "Lune", "Bram", "Ode",
};

static int rand_int(Game *g, int n) { return n > 0 ? (int)floor(game_rand(g) * n) % n : 0; }
static double clamp_opinion(double n) { return fmax(-100, fmin(100, js_round(n * 10) / 10)); }

static void news(SeasonReport *rep, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static void news(SeasonReport *rep, const char *fmt, ...) {
    if (!rep || rep->clans_count >= REPORT_NEWS) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(rep->clans[rep->clans_count++], NEWS_LEN, fmt, ap);
    va_end(ap);
}

static bool is_house(const Game *g, int f) { return f >= 0 && f < g->faction_count && g->factions[f].used && !g->factions[f].gone; }

/* --- Who they are -------------------------------------------------------------------------- */

bool clan_known(const Game *g, int c) { return clan_alive(g, c) && (g->world.tiles[g->clans[c].village].explored >> g->player & 1); }

int clan_at(const Game *g, int index) {
    for (int c = 0; c < g->clan_count; c++)
        if (clan_alive(g, c) && g->clans[c].village == index) return c;
    return -1;
}

const char *village_block(const Game *g, int index) {
    static char why[64];
    int here = clan_at(g, index);
    if (here >= 0) {
        snprintf(why, sizeof why, "The village of %s", g->clans[here].name);
        return why;
    }
    for (int c = 0; c < g->clan_count; c++) {
        if (!clan_alive(g, c) || !g->clans[c].guarded || hex_distance_i(index, g->clans[c].village, g->world.width) != 1) continue;
        snprintf(why, sizeof why, "Protected land of %s", g->clans[c].name);
        return why;
    }
    return NULL;
}

const char *clan_title(const Game *g, int c) {
    static char out[24];
    snprintf(out, sizeof out, "%s", g->clans[c].name);
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
    return out;
}

int clan_way(const Game *g, int c) {
    int h = g->clans[c].head;
    int w = h >= 0 ? g->people[h].belief : 0;
    return w >= 0 && w < WAY_COUNT ? w : 0;
}

double clan_aggression(const Game *g, int c) {
    double a = VAEL_WAYS[clan_way(g, c)].aggression;
    int h = g->clans[c].head;
    if (h >= 0) {
        const Person *head = &g->people[h];
        int s[SKILL_COUNT];
        effective_skills(head, s);
        a += s[SK_WAR] * TEMPER.per_war;
        for (int t = 0; t < TRAIT_COUNT; t++)
            if (has_trait(head, t)) a += TEMPER.aggression[t];
    }
    return fmax(0, fmin(1, a));
}

int clan_warriors(const Game *g, int c) { return (int)js_round(g->clans[c].people * CLAN_WARRIOR_SHARE); }

double clan_opinion(const Game *g, int c, int f) { return f >= 0 && f < FACTION_MAX ? g->clans[c].opinion[f] : 0; }

void shift_clan(Game *g, int c, int f, double delta) {
    if (f >= 0 && f < FACTION_MAX) g->clans[c].opinion[f] = clamp_opinion(g->clans[c].opinion[f] + delta);
}

static void shift_regard(Game *g, int c, int f, int delta) {
    if (f >= 0 && f < FACTION_MAX) g->clans[c].regard[f] = (int8_t)imax(-100, imin(100, g->clans[c].regard[f] + delta));
}

int clan_near_buildings(const Game *g, int c, int f) {
    const World *w = &g->world;
    int n = 0;
    for (int i = 0; i < world_size(w); i++)
        if (w->tiles[i].building && w->tiles[i].owner == f && hex_distance_i(i, g->clans[c].village, w->width) <= CLAN_NEAR_RADIUS) n++;
    return n;
}

int hired_workers(const Game *g) {
    int n = 0;
    for (int c = 0; c < g->clan_count; c++)
        if (clan_alive(g, c)) n += g->clans[c].hired;
    return n;
}

int clan_wages(const Game *g) { return hired_workers(g) * CLAN_WAGE; }

int ally_strength(const Game *g) {
    int n = 0;
    for (int c = 0; c < g->clan_count; c++)
        if (clan_alive(g, c) && g->clans[c].allied) n += (int)js_round(g->clans[c].people * CLAN_ALLY_STRENGTH);
    return n;
}

int max_hire(const Game *g, int c) { return imax(1, (int)floor(g->clans[c].people * CLAN_HIRE_SHARE)); }

int clan_trade_cost(const Game *g) {
    const double *p = g->market.prices;
    return (int)js_round((p[RES_BIOMASS] * CLAN_TRADE_BIOMASS + p[RES_MEDICINE] * CLAN_TRADE_MEDICINE) * CLAN_TRADE_PRICE_SHARE);
}

int voices(const Game *g) {
    int n = 0;
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        n += c->household == g->player && alive(c) && c->fate == FATE_NONE && has_trait(c, TR_TOUCHED);
    }
    return n;
}

/* --- Their people ------------------------------------------------------------------------------ */

static int random_way(Game *g) { return rand_int(g, WAY_COUNT); }

/* A Vael person, named in their own tongue and Touched from birth. */
static int vael(Game *g, int c, int age, int way, int sex) {
    Person p;
    memset(&p, 0, sizeof p);
    p.died = NOT_DEAD;
    p.parents[0] = p.parents[1] = NOBODY;
    p.spouse = NOBODY;
    p.employer = -1;
    p.seeking = -1;
    p.education = -1;
    p.house = p.household = (int8_t)CLAN_HOUSE(c);
    p.sex = (uint8_t)(sex >= 0 ? sex : game_rand(g) < 0.5 ? SEX_F : SEX_M);
    snprintf(p.name, sizeof p.name, "%s", VAEL_NAMES[rand_int(g, VAEL_NAME_COUNT)]);
    p.born = g->day - age * DAYS_PER_YEAR - rand_int(g, DAYS_PER_YEAR);
    for (int s = 0; s < SKILL_COUNT; s++) p.skills[s] = (int8_t)(1 + rand_int(g, 6));
    give_trait(&p.traits, rand_int(g, TRAIT_RANDOM));
    give_trait(&p.traits, TR_TOUCHED);
    p.belief = (int8_t)way;
    p.educated = age >= ADULT_AGE;
    for (int k = 0; k < GENE_COUNT; k++) p.genes[k] = (uint8_t)rand_int(g, GENE_RANGES[k]);
    return add_person(g, &p);
}

static bool leader_taken(const Game *g, const char *name) {
    for (int c = 0; c < g->clan_count; c++)
        if (clan_alive(g, c) && g->clans[c].head >= 0 && strcmp(g->people[g->clans[c].head].name, name) == 0) return true;
    return false;
}

/* A clan's founding family: a leader of its way, a partner, and children. Returns the leader. */
static int clan_family(Game *g, int c, int way) {
    int head = vael(g, c, 30 + rand_int(g, 25), way, -1);
    if (head < 0) return -1;
    Person *h = &g->people[head];
    h->skills[SK_WAR] = (int8_t)imin(MAX_SKILL, h->skills[SK_WAR] + rand_int(g, 6));
    const char *free[CLAN_NAME_COUNT];
    int nf = 0;
    for (int k = 0; k < CLAN_NAME_COUNT; k++)
        if (!leader_taken(g, CLAN_LEADERS[k])) free[nf++] = CLAN_LEADERS[k];
    snprintf(h->name, sizeof h->name, "%s", nf ? free[rand_int(g, nf)] : CLAN_LEADERS[rand_int(g, CLAN_NAME_COUNT)]);
    int head_age = age_of(h, g->day);
    int partner = vael(g, c, imax(20, head_age - 4 + rand_int(g, 8)), game_rand(g) < 0.7 ? way : random_way(g), h->sex == SEX_F ? SEX_M : SEX_F);
    if (partner < 0) return head;
    g->people[head].spouse = (int16_t)partner;
    g->people[partner].spouse = (int16_t)head;
    int kids = 1 + rand_int(g, 3);
    for (int k = 0; k < kids; k++) {
        int age = imax(1, age_of(&g->people[partner], g->day) - 20 - rand_int(g, 10));
        int child = vael(g, c, age, game_rand(g) < 0.75 ? way : g->people[partner].belief, -1);
        if (child < 0) break;
        g->people[child].parents[0] = (int16_t)head;
        g->people[child].parents[1] = (int16_t)partner;
    }
    return head;
}

void new_clans(Game *g) {
    const World *w = &g->world;
    int n = world_size(w);
    static int spots[MAP_MAX_TILES];
    int count = 0;
    for (int i = 0; i < n; i++) {
        const Tile *t = &w->tiles[i];
        if (t->terrain != TERRAIN_FOREST || t->building || t->owner != NO_OWNER) continue;
        bool near_seat = false;
        for (int f = 0; f < g->faction_count; f++)
            near_seat |= g->factions[f].capital >= 0 && hex_distance_i(i, g->factions[f].capital, w->width) < CLAN_CLEAR_OF_SEATS;
        if (near_seat) continue;
        int around[6], na = hex_neighbors(i, w->width, w->height, around), forest = 0;
        for (int k = 0; k < na; k++) forest += w->tiles[around[k]].terrain == TERRAIN_FOREST;
        if (forest >= CLAN_FOREST_AROUND) spots[count++] = i;
    }
    int names[CLAN_NAME_COUNT], nn = CLAN_NAME_COUNT;
    for (int k = 0; k < nn; k++) names[k] = k;
    int want = CLAN_COUNT_MIN + rand_int(g, CLAN_MAX - CLAN_COUNT_MIN + 1);
    g->clan_count = 0;
    while (g->clan_count < want && count > 0) {
        int pick = rand_int(g, count), village = spots[pick];
        spots[pick] = spots[--count];
        bool crowded = false;
        for (int c = 0; c < g->clan_count; c++) crowded |= hex_distance_i(village, g->clans[c].village, w->width) < CLAN_APART;
        if (crowded) continue;
        int c = g->clan_count++;
        Clan *k = &g->clans[c];
        memset(k, 0, sizeof *k);
        k->used = true;
        k->village = (int16_t)village;
        k->gift_day = k->raid_day = 0;
        int head = clan_family(g, c, random_way(g));
        k->head = (int16_t)head;
        int name = rand_int(g, nn);
        snprintf(k->name, sizeof k->name, "%s", CLAN_NAMES[names[name]]);
        names[name] = names[--nn];
        k->people = CLAN_PEOPLE_MIN + rand_int(g, CLAN_PEOPLE_MAX - CLAN_PEOPLE_MIN + 1);
    }
}

/* A Vael child's way: mostly the parent of the blood's, sometimes the other's, now and then their own. */
static int inherit_way(Game *g, const Person *child) {
    int a = child->parents[0], b = child->parents[1];
    int blood = a >= 0 ? g->people[a].belief : random_way(g);
    int other = b >= 0 && clan_of(&g->people[b]) >= 0 ? g->people[b].belief : -1;
    double r = game_rand(g);
    if (r < TEMPER.from_blood) return blood;
    if (r < TEMPER.from_blood + TEMPER.from_other && other >= 0) return other;
    return random_way(g);
}

static void lower(const char *s, char *out, int n) {
    snprintf(out, n, "%s", s);
    for (char *c = out; *c; c++) *c = (char)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c);
}

static int in_clan(const Game *g, int c, int k) { return g->people[k].household == CLAN_HOUSE(c) && alive(&g->people[k]); }

/* The old die and the leader's heir takes over (the clan then acts as the new
 * leader does); children are born and grow up, and the grown marry within the clan. */
static void clan_family_day(Game *g, int c, SeasonReport *rep) {
    Clan *k = &g->clans[c];
    int way = clan_way(g, c);
    int count = g->people_count;
    for (int p = 0; p < count; p++) {
        if (!in_clan(g, c, p)) continue;
        Person *x = &g->people[p];
        if (game_rand(g) >= yearly_death_chance(x, age_of(x, g->day)) / DAYS_PER_YEAR) continue;
        x->died = g->day;
        if (p != k->head) continue;
        int heir = find_heir(g, p);
        if (heir >= 0 && clan_of(&g->people[heir]) != c) heir = -1;
        if (heir < 0) {
            /* The eldest grown member, else a new family. */
            for (int q = 0; q < g->people_count; q++)
                if (in_clan(g, c, q) && age_of(&g->people[q], g->day) >= ADULT_AGE && (heir < 0 || g->people[q].born < g->people[heir].born)) heir = q;
        }
        if (heir < 0) heir = clan_family(g, c, way);
        if (heir < 0) continue;
        k->head = (int16_t)heir;
        int now = clan_way(g, c);
        char line[NEWS_LEN], was[16], is[16];
        lower(VAEL_WAYS[way].name, was, sizeof was);
        lower(VAEL_WAYS[now].name, is, sizeof is);
        if (now != way)
            snprintf(line, sizeof line, "%s of %s has died. %s leads the clan now, and they are %s, not %s.", x->name, k->name, g->people[heir].name, is, was);
        else snprintf(line, sizeof line, "%s of %s has died. %s leads the clan now.", x->name, k->name, g->people[heir].name);
        if (clan_known(g, c)) news(rep, "%s", line);
        way = now;
    }
    int before = g->people_count;
    household_births(g, CLAN_HOUSE(c));
    for (int p = before; p < g->people_count; p++) {
        Person *x = &g->people[p];
        snprintf(x->name, sizeof x->name, "%s", VAEL_NAMES[rand_int(g, VAEL_NAME_COUNT)]);
        give_trait(&x->traits, TR_TOUCHED);
        x->belief = (int8_t)inherit_way(g, x);
    }
    count = g->people_count;
    for (int p = 0; p < count; p++) {
        if (!in_clan(g, c, p)) continue;
        Person *x = &g->people[p];
        int age = age_of(x, g->day);
        if (age >= ADULT_AGE) x->educated = true;
        if (age < ADULT_AGE + 2 || age > 45 || (x->spouse >= 0 && alive(&g->people[x->spouse])) || game_rand(g) * QUARTER_DAYS >= CLAN_MATCH_CHANCE) continue;
        int partner = vael(g, c, imax(ADULT_AGE + 2, age - 3 + rand_int(g, 6)), game_rand(g) < 0.6 ? x->belief : random_way(g), x->sex == SEX_F ? SEX_M : SEX_F);
        if (partner < 0) return;
        g->people[partner].spouse = (int16_t)p;
        g->people[p].spouse = (int16_t)partner;
    }
}

void clan_families_day(Game *g, SeasonReport *rep) {
    for (int c = 0; c < g->clan_count; c++)
        if (clan_alive(g, c)) clan_family_day(g, c, rep);
}

/* --- Among the houses ----------------------------------------------------------------------------- */

void drive_out(Game *g, int c, int f) {
    Clan *k = &g->clans[c];
    k->gone = true;
    k->trade = k->allied = k->guarded = false;
    k->hired = 0;
    g->world.tiles[k->village].terrain = TERRAIN_PLAINS;
    /* The Weave never forgets it. */
    shift_weave(g, f, -CLAN_DISPLACE_WEAVE);
    for (int o = 0; o < g->clan_count; o++)
        if (o != c && clan_alive(g, o)) shift_clan(g, o, f, -CLAN_DISPLACE_OTHERS);
    for (int p = 0; p < g->people_count; p++)
        if (g->people[p].household == CLAN_HOUSE(c)) g->people[p].household = -1;
    if (f == g->player) add_chronicle(g, "The house drove %s from their village. The forest there was cut down.", k->name);
    else add_chronicle(g, "%s drove %s from their village. The forest there was cut down.", g->factions[f].name, k->name);
}

/* What a raid carries off: food and goods from the stores nearest the village. */
static void carry_off(Game *g, int c, int f, char *what, int n) {
    const World *w = &g->world;
    static int order[MAP_MAX_TILES];
    int count = 0;
    for (int i = 0; i < world_size(w); i++)
        if (w->tiles[i].building && w->tiles[i].owner == f && hex_distance_i(i, g->clans[c].village, w->width) <= CLAN_RAID_REACH) order[count++] = i;
    /* Nearest first, then by index. */
    for (int a = 1; a < count; a++)
        for (int b = a; b > 0; b--) {
            int da = hex_distance_i(order[b], g->clans[c].village, w->width), db = hex_distance_i(order[b - 1], g->clans[c].village, w->width);
            if (da > db || (da == db && order[b] > order[b - 1])) break;
            int t = order[b];
            order[b] = order[b - 1], order[b - 1] = t;
        }
    static const int GOODS[] = {RES_FOOD, RES_BIOMASS, RES_MEDICINE, RES_PARTS, RES_ALLOY};
    int taken[RES_COUNT] = {0}, left = CLAN_RAID_TAKE;
    for (int j = 0; j < count && left > 0; j++) {
        double *stock = g->world.tiles[order[j]].stock;
        for (int r = 0; r < 5 && left > 0; r++) {
            int take = imin(left, stock[GOODS[r]]);
            if (take <= 0) continue;
            stock[GOODS[r]] -= take;
            taken[GOODS[r]] += take;
            left -= take;
        }
    }
    what[0] = 0;
    for (int r = 0; r < 5; r++) {
        if (!taken[GOODS[r]]) continue;
        size_t len = strlen(what);
        snprintf(what + len, n - len, "%s%d %s", len ? ", " : "", taken[GOODS[r]], RESOURCES[GOODS[r]].lower);
    }
    if (!what[0]) snprintf(what, n, "nothing worth taking");
}

/* A clan's season among the houses, as its leader would have it. */
static void clan_life(Game *g, int c, SeasonReport *rep) {
    Clan *k = &g->clans[c];
    const VaelWay *way = &VAEL_WAYS[clan_way(g, c)];
    int you = g->player;
    /* Every other house: buildings near the village trouble the clan, the more so if reverent. */
    for (int f = 0; f < g->faction_count; f++) {
        if (f == you || !is_house(g, f)) continue;
        int near = clan_near_buildings(g, c, f);
        shift_clan(g, c, f, weave_regard(g, f) * CLAN_WEAVE_SHARE - near * CLAN_PER_NEAR_BUILDING * way->reverence + (near ? 0 : 0.2));
    }
    if (g->day / QUARTER_CYCLE % CLAN_GROW_EVERY == 0 && k->people < CLAN_PEOPLE_CAP) k->people++;
    /* Trade with the computer's houses that think well of them. */
    if (way->trade > 0 && game_rand(g) < way->trade) {
        int partners[FACTION_MAX], np = 0;
        for (int f = 0; f < g->faction_count; f++)
            if (f != you && is_house(g, f) && g->factions[f].ai && clan_opinion(g, c, f) >= 0 && g->factions[f].capital >= 0) partners[np++] = f;
        for (int a = 1; a < np; a++)
            for (int b = a; b > 0 && clan_opinion(g, c, partners[b]) > clan_opinion(g, c, partners[b - 1]); b--) {
                int t = partners[b];
                partners[b] = partners[b - 1], partners[b - 1] = t;
            }
        for (int j = 0; j < imin(np, CLAN_TRADE_PARTNERS); j++) {
            Faction *h = &g->factions[partners[j]];
            int cost = clan_trade_cost(g);
            if (h->credits < cost * 4) continue;
            h->credits -= cost;
            double *stock = g->world.tiles[h->capital].stock;
            stock[RES_BIOMASS] += CLAN_TRADE_BIOMASS;
            stock[RES_MEDICINE] += CLAN_TRADE_MEDICINE;
            shift_clan(g, c, partners[j], CLAN_TRADE_OPINION);
        }
    }
    /* A house the clan has raided into hatred, with the army and the temper for it, drives the clan out. */
    for (int f = 0; f < g->faction_count; f++) {
        Faction *h = &g->factions[f];
        if (f == you || !is_house(g, f) || !h->ai || wars_of(g, f)) continue;
        if (k->regard[f] > CLAN_RETALIATE_HATRED || temper_aggression(head_of(g, f)) < CLAN_RETALIATE_AGGRESSION) continue;
        if (field_strength(g, f) < fmax(3, clan_warriors(g, c) * way->defence) * CLAN_RETALIATE_STRENGTH) continue;
        bool known = clan_known(g, c);
        drive_out(g, c, f);
        if (known) news(rep, "%s drove %s from their village after one raid too many.", h->name, k->name);
        return;
    }
    if (within(g, k->raid_day, CLAN_RAID_WAIT)) return;
    /* Raids: on a house it doesn't like, the weakest within reach. */
    double temper = clan_aggression(g, c);
    int target = -1;
    double weakest = INFINITY;
    for (int f = 0; f < g->faction_count; f++) {
        if (!is_house(g, f)) continue;
        bool reach = false;
        for (int i = 0; i < world_size(&g->world) && !reach; i++)
            reach = g->world.tiles[i].building && g->world.tiles[i].owner == f && hex_distance_i(i, k->village, g->world.width) <= CLAN_RAID_REACH;
        if (!reach) continue;
        double fond = clan_opinion(g, c, f);
        double chance = CLAN_RAID_CHANCE * way->raid + (fond <= CLAN_HOSTILE_AT ? CLAN_RAID_HATRED * temper : 0);
        if (fond >= CLAN_FRIENDLY_AT || game_rand(g) >= chance) continue;
        /* Its soldiers near enough to come to the guard. */
        double guard = strength_near(g, f, k->village, CLAN_RAID_REACH + 2);
        if (guard < weakest) weakest = guard, target = f;
    }
    if (target < 0) return;
    k->raid_day = g->day + 1;
    bool yours = target == you;
    if (weakest >= clan_warriors(g, c) * CLAN_RAID_REPEL) {
        k->people = imax(4, k->people - 1);
        shift_regard(g, c, target, CLAN_RAID_ANGER / 2);
        if (yours) news(rep, "Warriors of %s raided your stores by night and were driven off.", k->name);
        return;
    }
    char what[96];
    carry_off(g, c, target, what, sizeof what);
    shift_regard(g, c, target, CLAN_RAID_ANGER);
    if (yours) {
        news(rep, "Warriors of %s raided your stores and carried off %s.", k->name, what);
        add_chronicle(g, "Warriors of %s raided the house's stores and carried off %s.", k->name, what);
    }
}

void clan_quarter(Game *g, int c, SeasonReport *rep) {
    if (!clan_alive(g, c)) return;
    Faction *me = player(g);
    int you = g->player;
    {
        Clan *k = &g->clans[c];
        double delta = weave_regard(g, you) * CLAN_WEAVE_SHARE - clan_near_buildings(g, c, you) * CLAN_PER_NEAR_BUILDING;
        if (k->guarded) delta += CLAN_PROTECT_GROWTH;
        /* Allies and protected villages bring the Weave closer. */
        if (k->allied) shift_weave(g, you, CLAN_ALLY_WEAVE);
        if (k->guarded) shift_weave(g, you, CLAN_PROTECT_WEAVE);
        if (k->trade) {
            int cost = clan_trade_cost(g);
            if (clan_opinion(g, c, you) < CLAN_TRADE_MIN - 10) {
                k->trade = false;
                news(rep, "%s will no longer trade with you.", clan_title(g, c));
            } else if (me->credits < cost) {
                k->trade = false;
                news(rep, "There was no money to pay %s; the trade stopped.", k->name);
            } else {
                me->credits -= cost;
                int at = me->capital >= 0 && g->world.tiles[me->capital].owner == you ? me->capital : -1;
                for (int i = 0; i < world_size(&g->world) && at < 0; i++)
                    if (g->world.tiles[i].building && g->world.tiles[i].owner == you) at = i;
                if (at >= 0) {
                    g->world.tiles[at].stock[RES_BIOMASS] += CLAN_TRADE_BIOMASS;
                    g->world.tiles[at].stock[RES_MEDICINE] += CLAN_TRADE_MEDICINE;
                }
                delta += CLAN_TRADE_OPINION;
            }
        }
        if (k->hired) {
            int pay = k->hired * CLAN_WAGE;
            if (clan_opinion(g, c, you) < 0 || me->credits < pay) {
                news(rep, "The %d Vael from %s walked back to the forest.", k->hired, k->name);
                k->hired = 0;
            } else me->credits -= pay;
        }
        if (k->allied && clan_opinion(g, c, you) < CLAN_ALLY_KEEP) {
            k->allied = false;
            news(rep, "%s has broken its alliance with your house.", clan_title(g, c));
            add_chronicle(g, "%s broke its alliance with the house.", clan_title(g, c));
        }
        shift_clan(g, c, you, delta);
        /* The houses' memory of a clan fades, a little each season. */
        for (int f = 0; f < FACTION_MAX; f++) k->regard[f] = (int8_t)(k->regard[f] > 0 ? k->regard[f] - 1 : k->regard[f] < 0 ? k->regard[f] + 1 : 0);
    }
    if (clan_alive(g, c)) clan_life(g, c, rep);
}

void clan_season(Game *g, SeasonReport *rep) {
    for (int c = 0; c < g->clan_count; c++) clan_quarter(g, c, rep);
}

/* --- What you can do ------------------------------------------------------------------------------ */

static const char *say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static const char *say(const char *fmt, ...) {
    static char why[96];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(why, sizeof why, fmt, ap);
    va_end(ap);
    return why;
}

/* Houses whose heads care for the natives, and those who want their land. */
static void house_mood(Game *g, int belief, int amount) {
    for (int f = 0; f < g->faction_count; f++)
        if (f != g->player && is_house(g, f) && agenda_of(g, f) == belief) shift_opinion(g, f, g->player, amount);
}

const char *can_clan_gift(const Game *g, int c) {
    if (!clan_alive(g, c)) return "That clan is gone";
    if (within(g, g->clans[c].gift_day, CLAN_GIFT_WAIT)) return "One gift to a clan in three months";
    if (player_c(g)->credits < CLAN_GIFT_COST) return say("Costs %d credits, you have %d", CLAN_GIFT_COST, player_c(g)->credits);
    return NULL;
}

const char *do_clan_gift(Game *g, int c) {
    const char *why = can_clan_gift(g, c);
    if (why) return why;
    player(g)->credits -= CLAN_GIFT_COST;
    g->clans[c].gift_day = g->day + 1;
    shift_clan(g, c, g->player, CLAN_GIFT_OPINION);
    return NULL;
}

const char *can_clan_trade(const Game *g, int c) {
    if (!clan_alive(g, c)) return "That clan is gone";
    if (clan_opinion(g, c, g->player) < CLAN_TRADE_MIN) return say("They trade only with friends (opinion %d+)", CLAN_TRADE_MIN);
    return NULL;
}

const char *do_clan_trade(Game *g, int c, bool on) {
    const char *why = on ? can_clan_trade(g, c) : clan_alive(g, c) ? NULL : "That clan is gone";
    if (why) return why;
    g->clans[c].trade = on;
    return NULL;
}

const char *can_hire(const Game *g, int c, int n) {
    if (!clan_alive(g, c)) return "That clan is gone";
    const Clan *k = &g->clans[c];
    if (n < 0) return k->hired + n < 0 ? "None hired" : NULL;
    if (clan_opinion(g, c, g->player) < CLAN_HIRE_MIN) return say("They work only for friends (opinion %d+)", CLAN_HIRE_MIN);
    if (k->hired + n > max_hire(g, c)) return say("At most %d of them will leave the village", max_hire(g, c));
    return NULL;
}

const char *do_hire(Game *g, int c, int n) {
    const char *why = can_hire(g, c, n);
    if (why) return why;
    g->clans[c].hired += n;
    return NULL;
}

const char *can_ally(const Game *g, int c) {
    if (!clan_alive(g, c)) return "That clan is gone";
    if (g->clans[c].allied) return "Already allies";
    if (!voices(g)) return "Needs a Touched member of the family to speak for you";
    if (clan_opinion(g, c, g->player) < CLAN_ALLY_MIN) return say("They ally only with close friends (opinion %d+)", CLAN_ALLY_MIN);
    return NULL;
}

const char *do_ally(Game *g, int c) {
    const char *why = can_ally(g, c);
    if (why) return why;
    g->clans[c].allied = true;
    add_chronicle(g, "The house became allies of %s, a Vael clan.", g->clans[c].name);
    return NULL;
}

const char *can_protect(const Game *g, int c) {
    if (!clan_alive(g, c)) return "That clan is gone";
    if (g->clans[c].guarded) return NULL;
    int around[6], n = hex_neighbors(g->clans[c].village, g->world.width, g->world.height, around);
    for (int k = 0; k < n; k++)
        if (g->world.tiles[around[k]].building || g->world.tiles[around[k]].road) return "Buildings or roads already stand next to the village";
    return NULL;
}

const char *do_protect(Game *g, int c, bool on) {
    const char *why = on ? can_protect(g, c) : clan_alive(g, c) ? NULL : "That clan is gone";
    if (why) return why;
    Clan *k = &g->clans[c];
    if (on == k->guarded) return NULL;
    k->guarded = on;
    if (on) {
        shift_clan(g, c, g->player, CLAN_PROTECT_OPINION);
        house_mood(g, AG_STEWARDS, 10);
        house_mood(g, AG_INDUSTRIALISTS, -5);
        add_chronicle(g, "The house took the village of %s under its protection.", k->name);
    } else {
        shift_clan(g, c, g->player, -CLAN_UNPROTECT_OPINION);
        house_mood(g, AG_STEWARDS, -10);
    }
    return NULL;
}

static int displace_troops(const Game *g, int c) {
    return imax(CLAN_DISPLACE_TROOPS, (int)ceil(clan_warriors(g, c) * VAEL_WAYS[clan_way(g, c)].defence));
}

const char *can_displace(const Game *g, int c) {
    if (!clan_alive(g, c)) return "That clan is gone";
    int need = displace_troops(g, c), have = units_near(g, g->player, g->clans[c].village, CLAN_DISPLACE_REACH);
    if (have < need) return say("Needs %d of your units within %d hexes of the village, you have %d", need, CLAN_DISPLACE_REACH, have);
    if (g->clans[c].guarded) return "Lift your protection first";
    return NULL;
}

const char *do_displace(Game *g, int c) {
    const char *why = can_displace(g, c);
    if (why) return why;
    int village = g->clans[c].village;
    drive_out(g, c, g->player);
    /* What the village held goes to the nearest of your stores. */
    int at = -1, best = 1 << 30;
    for (int i = 0; i < world_size(&g->world); i++) {
        if (!g->world.tiles[i].building || g->world.tiles[i].owner != g->player) continue;
        int d = hex_distance_i(i, village, g->world.width);
        if (d < best) best = d, at = i;
    }
    if (at >= 0) {
        g->world.tiles[at].stock[RES_BIOMASS] += CLAN_LOOT_BIOMASS;
        g->world.tiles[at].stock[RES_MEDICINE] += CLAN_LOOT_MEDICINE;
    }
    house_mood(g, AG_STEWARDS, -25);
    house_mood(g, AG_INDUSTRIALISTS, 10);
    return NULL;
}
