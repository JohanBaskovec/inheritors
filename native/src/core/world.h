#ifndef INH_WORLD_H
#define INH_WORLD_H

#include <stdint.h>

#include "config.h"
#include "data.h"
#include "rng.h"

#define NO_OWNER (-1)

/* One hex of the planet. Plain data, so a whole world copies with memcpy. */
/* Work on a hex takes days: a building going up, an upgrade, a road, rail, a forest cut or burned. */
typedef enum { JOB_NONE, JOB_BUILD, JOB_UPGRADE, JOB_ROAD, JOB_RAIL, JOB_CLEAR, JOB_BURN, JOB_COUNT } JobId;

typedef struct {
    uint8_t terrain;  /* TerrainId */
    uint8_t building; /* BuildingId, B_NONE if empty */
    uint8_t tier;     /* TierId */
    uint8_t road;     /* RoadId */
    int8_t owner;     /* faction index, or NO_OWNER */
    uint8_t paused;   /* switched off: no crew, no inputs, no output */
    uint8_t rich;     /* Richness, hidden until surveyed */
    uint8_t rare;     /* RareId, hidden until surveyed */
    uint8_t surveyed; /* one bit per faction */
    uint8_t explored; /* one bit per faction: seen at least once */
    uint8_t held;     /* the faction (plus one) whose units occupy this holding in war; 0 if none */
    /* Work under way here (JobId), by whom, and its days left of how many. */
    uint8_t job;
    int8_t job_by;
    uint16_t job_left, job_days;
    /* Goods stored here: each site keeps its leftovers on its first building. */
    double stock[RES_COUNT]; /* fractional: goods arrive a day at a time */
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

/* The Weave's forests over the plains, where smooth noise passes `threshold`, clear of the landing. */
void world_plant_forests(World *w, double threshold);

/* Makes a hex fit to land on (open neighbours, rock and ice in reach), leaving hexes marked in `keep` alone. */
void world_prepare_landing(World *w, int at, const uint8_t *keep);

/* The steps, exposed for tests. */
void generate_terrain(uint32_t seed, int width, int height, uint8_t *out);
void planet_name(uint32_t seed, char *out, int size);

#endif
