#ifndef INH_WORLD_H
#define INH_WORLD_H

#include <stdint.h>

#include "config.h"
#include "rng.h"

/* One hex of the planet. Plain data, so a whole world copies with memcpy. */
typedef struct {
    uint8_t terrain; /* TerrainId */
} Tile;

typedef struct {
    uint32_t seed;
    int width, height;
    /* Where the player's house came down. */
    int landing;
    char planet[24];
    Tile tiles[MAP_MAX_TILES];
} World;

static inline int world_size(const World *w) { return w->width * w->height; }

/* A new planet, all of it from the seed. */
void world_generate(World *w, uint32_t seed, int width, int height);

/* The steps, exposed for tests. */
void generate_terrain(uint32_t seed, int width, int height, uint8_t *out);
void planet_name(uint32_t seed, char *out, int size);

#endif
