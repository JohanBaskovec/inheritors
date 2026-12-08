/* The undying (src/sim/undying.ts in the TypeScript game): the dead who come
 * back in robot bodies. A body needs machine parts every season and wears
 * out without them; the law of the undying says whether they may lead a
 * house, command an army or inherit. */
#include <stdio.h>

#include "config.h"
#include "game.h"
#include "util.h"

static void report_news(SeasonReport *rep, const char *line) {
    if (rep && rep->family_count < REPORT_NEWS) snprintf(rep->family[rep->family_count++], NEWS_LEN, "%s", line);
}

int robot_count(const Game *g) {
    int n = 0;
    for (int k = 0; k < g->people_count; k++) n += g->people[k].household == g->player && is_robot(&g->people[k]);
    return n;
}

int robot_cost(const Game *g) {
    return (int)js_round(ROBOT_CREDITS * (g->laws[LAW_ROBOTICS] == ROBOTICS_LICENSED ? ROBOT_LICENSED_FACTOR : 1));
}

const char *robot_blocked(const Game *g) {
    if (g->laws[LAW_ROBOTICS] == ROBOTICS_BANNED) return "The council has banned robotics";
    if (g->laws[LAW_UNDYING] == UNDYING_NONE) return "The council has stripped the undying of all rights";
    return NULL;
}

bool undying_may_lead(const Game *g) { return g->laws[LAW_UNDYING] == UNDYING_FULL; }

int parts_in_store(const Game *g) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++)
        if (g->world.tiles[i].owner == g->player) n += g->world.tiles[i].stock[RES_PARTS];
    return n;
}

/* Takes up to n machine parts from any of your stores; returns how many it found. */
static int take_parts(Game *g, int n) {
    int taken = 0;
    for (int i = 0; i < world_size(&g->world) && taken < n; i++) {
        Tile *t = &g->world.tiles[i];
        if (t->owner != g->player) continue;
        int take = imin(t->stock[RES_PARTS], n - taken);
        if (take <= 0) continue;
        t->stock[RES_PARTS] -= take;
        taken += take;
    }
    return taken;
}

int step_down(Game *g) {
    Faction *me = player(g);
    if (me->head < 0) return -1;
    int heir = find_heir(g, me->head);
    if (heir < 0) return -1;
    char name[48], heir_name[48];
    full_name(g, &g->people[me->head], name, sizeof name);
    full_name(g, &g->people[heir], heir_name, sizeof heir_name);
    me->head = heir;
    if (g->people[heir].post) release_post(g, heir);
    add_chronicle(g, "%s handed the house to %s, %d.", name, heir_name, age_of(&g->people[heir], g->day));
    return heir;
}

void enforce_undying(Game *g) {
    Faction *me = player(g);
    if (me->head >= 0 && is_robot(&g->people[me->head]) && !undying_may_lead(g)) step_down(g);
    /* Without rights, robot bodies lead no units. */
    for (int u = 0; u < g->unit_count && g->laws[LAW_UNDYING] == UNDYING_NONE; u++)
        if (g->units[u].used && leader_of(g, &g->units[u]) && is_robot(&g->people[g->units[u].leader])) release_post(g, g->units[u].leader);
}

void robot_season(Game *g, SeasonReport *rep) {
    int count = g->people_count;
    for (int k = 0; k < count && !g->over; k++) {
        Person *c = &g->people[k];
        if (c->household != g->player || !is_robot(c)) continue;
        bool fed = take_parts(g, ROBOT_PARTS_PER_SEASON) >= ROBOT_PARTS_PER_SEASON;
        c->wear = (uint8_t)imin(ROBOT_FAIL_AT, c->wear + (fed ? ROBOT_WEAR : ROBOT_WEAR_UNFED));
        char line[NEWS_LEN];
        if (!fed) {
            snprintf(line, sizeof line, "There were no machine parts for %s's body. It is wearing out (%d%%).", c->name, c->wear);
            report_news(rep, line);
        }
        if (c->wear < ROBOT_FAIL_AT) continue;
        char name[48];
        full_name(g, c, name, sizeof name);
        snprintf(line, sizeof line, "The robot body of %s has failed.", name);
        report_news(rep, line);
        c->died = g->day;
        handle_death(g, k, rep);
    }
}
