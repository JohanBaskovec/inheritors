#ifndef INH_UNIT_FIXTURES_H
#define INH_UNIT_FIXTURES_H

#include "game.h"

/* Exactly n units of a kind for f (-1 for kind: soldiers, after every unit is gone), standing near
 * its seat, or anywhere on its land once that is crowded. Returns how many it has. */
static inline int set_units(Game *g, int f, int kind, int n) {
    kill_units(g, f, kind, UNIT_MAX, -1);
    if (kind < 0) kind = UNIT_TROOP;
    int have = 0;
    for (int k = 0; k < n; k++) {
        int u = g->factions[f].capital >= 0 ? spawn_unit(g, f, kind, g->factions[f].capital) : -1;
        for (int i = 0; i < world_size(&g->world) && u < 0; i++)
            if (g->world.tiles[i].owner == f) u = spawn_unit(g, f, kind, i);
        have += u >= 0;
    }
    return have;
}

#endif
