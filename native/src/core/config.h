#ifndef INH_CONFIG_H
#define INH_CONFIG_H

/* Balance numbers and map layout. Starting points to tune, as in the
 * TypeScript game's src/data files. */

#define MAP_WIDTH 48
#define MAP_HEIGHT 32
/* Room for bigger planets later without changing the save layout. */
#define MAP_MAX_TILES (96 * 64)

/* Thresholds apply to smooth noise between 0 and 1. */
#define MAP_ICE 0.97
#define MAP_TUNDRA 0.87
#define MAP_ROCK 0.7
#define MAP_HIGHLANDS 0.62
#define MAP_VOLCANIC 0.75
#define MAP_VOLCANIC_ELEVATION 0.5
#define MAP_MARSH 0.63
#define MAP_MARSH_ELEVATION 0.48
#define MAP_DUST 0.37
#define MAP_HEXES_PER_CRATER 160
#define MAP_CRATER_SPREAD 0.45

/* Terrain guaranteed near a landing site: at least `min` hexes within `radius`. */
#define LANDING_ROCK_MIN 3
#define LANDING_ROCK_RADIUS 3
#define LANDING_ICE_MIN 2
#define LANDING_ICE_RADIUS 4

/* The Weave's forest: noise above this on plains, kept clear of the landing. */
#define WEAVE_FOREST_THRESHOLD 0.63
#define WEAVE_FOREST_CLEAR_OF_LANDING 3

#endif
