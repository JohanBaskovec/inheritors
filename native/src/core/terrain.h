#ifndef INH_TERRAIN_H
#define INH_TERRAIN_H

typedef enum {
    TERRAIN_PLAINS,
    TERRAIN_HIGHLANDS,
    TERRAIN_DUST,
    TERRAIN_MARSH,
    TERRAIN_TUNDRA,
    TERRAIN_VOLCANIC,
    TERRAIN_CRATER,
    TERRAIN_ROCK,
    TERRAIN_ICE,
    TERRAIN_FOREST,
    TERRAIN_COUNT
} TerrainId;

typedef struct {
    const char *name;
    const char *description;
    /* Half-days for a unit to step onto it off the roads, and how much it helps a defender. */
    int move;
    double defence;
} TerrainDef;

extern const TerrainDef TERRAIN[TERRAIN_COUNT];

#endif
