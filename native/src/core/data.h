#ifndef INH_DATA_H
#define INH_DATA_H

/* The game's content: goods, buildings, automation tiers, roads, deposits.
 * Balance numbers live here and in config.h, as in the TypeScript game's
 * src/data files. */

#include <stdbool.h>
#include <stdint.h>

#include "terrain.h"

typedef enum {
    RES_POWER,
    RES_ORE,
    RES_ALLOY,
    RES_PARTS,
    RES_WATER,
    RES_FOOD,
    RES_BIOMASS,
    RES_MEDICINE,
    RES_CRYSTAL,
    RES_HELIUM3,
    RES_RARE_EARTHS,
    RES_COUNT
} ResourceId;

typedef struct {
    const char *name;
    const char *lower;
    /* Power is a flow: it can't be stored between seasons. */
    bool storable;
    /* Colony market: the price it settles around, and how much the rest of
     * the colony trades each season (a small volume means trades move the
     * price a lot). Volume 0: not traded. */
    int base_price;
    int volume;
} ResourceDef;

extern const ResourceDef RESOURCES[RES_COUNT];
static inline bool res_traded(int r) { return RESOURCES[r].volume > 0; }

/* The order of this list is the order buildings get crews and run each
 * season: power and food first, then each chain from raw goods to finished
 * ones, so goods made earlier can be used later in the same season. */
typedef enum {
    B_NONE,
    B_GENERATOR,
    B_PURIFIER,
    B_HYDROPONICS,
    B_HARVESTER,
    B_MINE,
    B_SMELTER,
    B_FABRICATOR,
    B_BIOLAB,
    B_HABITAT,
    B_DEPOT,
    B_OUTPOST,
    B_BARRACKS,
    B_EXTRACTOR,
    B_HALL,
    /* The Weave's organs: grown on its forest, owned by no house. */
    B_SPORE_TOWER,
    B_DIGESTER,
    B_DEN,
    B_COUNT
} BuildingId;

typedef struct {
    const char *name;
    int cost;
    /* Bit per TerrainId it may stand on. */
    uint16_t terrain;
    /* Colonists needed at the manual tier. */
    int crew;
    int inputs[RES_COUNT];
    int outputs[RES_COUNT];
    int housing;
    /* Goods a trade depot can buy or sell per season, in total. */
    int trade_capacity;
    /* Extra output per neighbouring building of a kind, up to a maximum. */
    int bonus_neighbor;
    int bonus[RES_COUNT];
    int bonus_max;
    /* Must stand on a surveyed rare deposit, whose goods it makes. */
    bool deposit;
    bool upgradable;
    /* A house may build it (a hall is taken, not built). */
    bool buildable;
    const char *description;
} BuildingDef;

extern const BuildingDef BUILDINGS[B_COUNT];

typedef enum { TIER_MANUAL, TIER_MECHANIZED, TIER_AUTOMATED, TIER_COUNT } TierId;

typedef struct {
    const char *name;
    /* Multiplies crew (rounded up), power use, and other inputs and all outputs. */
    double crew, power, output;
    /* Machine parts used up per season to keep it running. */
    int upkeep_parts;
    int pollution;
    /* Cost to upgrade to this tier: a share of the building's price plus parts. */
    double upgrade_cost;
    int upgrade_parts;
    /* Days the upgrade to this tier takes. */
    int upgrade_days;
    const char *description;
} TierDef;

extern const TierDef TIERS[TIER_COUNT];

typedef enum { ROAD_NONE, ROAD_ROAD, ROAD_RAIL, ROAD_COUNT } RoadId;

typedef struct {
    const char *name;
    int cost;
    /* Goods per season a network can move between its sites, if this is its weakest link. */
    int capacity;
    int upgrades_to;
    /* Days it takes to lay (or to upgrade to). */
    int days;
    const char *description;
} RoadDef;

extern const RoadDef ROADS[ROAD_COUNT];

typedef enum { RICH_NORMAL, RICH_POOR, RICH_RICH } Richness;

typedef enum { RARE_NONE, RARE_CRYSTAL, RARE_HELIUM3, RARE_EARTHS, RARE_WRECK, RARE_COUNT } RareId;

typedef struct {
    const char *name;
    uint16_t terrain;
    /* How many on a 48 x 32 map. */
    int count;
    /* What an extractor makes from it; -1 for a wreck. */
    int resource;
    const char *description;
} RareDef;

extern const RareDef RARES[RARE_COUNT];
extern const char *const WRECK_LORE[];
extern const int WRECK_LORE_COUNT;

/* Extra output (or less) a building makes on a terrain, before automation. */
int terrain_yield(int terrain, int building, int resource);

#define TBIT(t) ((uint16_t)(1u << (t)))
static inline bool building_fits(int b, int terrain) { return (BUILDINGS[b].terrain & TBIT(terrain)) != 0; }

#endif
