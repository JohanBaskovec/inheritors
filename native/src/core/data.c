#include "data.h"

const ResourceDef RESOURCES[RES_COUNT] = {
    [RES_POWER] = {"Power", "power", false, 0, 0},
    [RES_ORE] = {"Ore", "ore", true, 8, 40},
    [RES_ALLOY] = {"Alloy", "alloy", true, 40, 30},
    [RES_PARTS] = {"Machine parts", "machine parts", true, 110, 10},
    [RES_WATER] = {"Water", "water", true, 4, 50},
    [RES_FOOD] = {"Food", "food", true, 12, 40},
    [RES_BIOMASS] = {"Biomass", "biomass", true, 14, 20},
    [RES_MEDICINE] = {"Medicine", "medicine", true, 70, 12},
    /* Rare goods: they will feed high-tier goods and rockets; for now they sell well. */
    [RES_CRYSTAL] = {"Crystal", "crystal", true, 160, 6},
    [RES_HELIUM3] = {"Helium-3", "helium-3", true, 130, 6},
    [RES_RARE_EARTHS] = {"Rare earths", "rare earths", true, 100, 8},
};

#define T(x) TBIT(TERRAIN_##x)
#define OPEN (T(PLAINS) | T(HIGHLANDS) | T(DUST) | T(TUNDRA))
#define ANY_GROUND (T(PLAINS) | T(HIGHLANDS) | T(DUST) | T(MARSH) | T(TUNDRA) | T(VOLCANIC) | T(CRATER) | T(ROCK) | T(ICE))

const BuildingDef BUILDINGS[B_COUNT] = {
    [B_NONE] = {.name = "Nothing"},
    [B_GENERATOR] = {.name = "Generator", .cost = 80, .terrain = OPEN | T(VOLCANIC), .crew = 1,
                     .outputs = {[RES_POWER] = 6}, .upgradable = true, .buildable = true,
                     .description = "Burns reactor fuel from the landing ships."},
    [B_PURIFIER] = {.name = "Purifier", .cost = 70, .terrain = T(ICE) | T(TUNDRA) | T(MARSH), .crew = 1,
                    .inputs = {[RES_POWER] = 2}, .outputs = {[RES_WATER] = 4}, .upgradable = true, .buildable = true,
                    .description = "Melts and filters ice into water."},
    [B_HYDROPONICS] = {.name = "Hydroponics", .cost = 100, .terrain = T(PLAINS) | T(MARSH) | T(HIGHLANDS), .crew = 1,
                       .inputs = {[RES_POWER] = 2, [RES_WATER] = 2}, .outputs = {[RES_FOOD] = 4},
                       .bonus_neighbor = B_PURIFIER, .bonus = {[RES_FOOD] = 1}, .bonus_max = 1,
                       .upgradable = true, .buildable = true,
                       .description = "Grows food under lamps. +1 food next to a purifier."},
    [B_HARVESTER] = {.name = "Harvester", .cost = 60, .terrain = T(FOREST), .crew = 1,
                     .outputs = {[RES_BIOMASS] = 3}, .buildable = true,
                     .description = "Gathers fallen caps and spore-flesh without cutting. Works only while the Weave tolerates you."},
    [B_MINE] = {.name = "Mine", .cost = 50, .terrain = T(ROCK) | T(CRATER) | T(VOLCANIC), .crew = 2,
                .inputs = {[RES_POWER] = 2}, .outputs = {[RES_ORE] = 4},
                .bonus_neighbor = B_MINE, .bonus = {[RES_ORE] = 1}, .bonus_max = 2,
                .upgradable = true, .buildable = true,
                .description = "Digs ore out of rock. +1 ore per neighbouring mine, up to +2."},
    [B_SMELTER] = {.name = "Smelter", .cost = 120, .terrain = OPEN | T(VOLCANIC), .crew = 2,
                   .inputs = {[RES_POWER] = 3, [RES_ORE] = 4}, .outputs = {[RES_ALLOY] = 2},
                   .upgradable = true, .buildable = true, .description = "Turns ore into alloy."},
    [B_FABRICATOR] = {.name = "Fabricator", .cost = 200, .terrain = OPEN, .crew = 3,
                      .inputs = {[RES_POWER] = 3, [RES_ALLOY] = 2}, .outputs = {[RES_PARTS] = 1},
                      .upgradable = true, .buildable = true,
                      .description = "Machines alloy into parts, needed for automation."},
    [B_BIOLAB] = {.name = "Bio-lab", .cost = 150, .terrain = T(PLAINS) | T(MARSH), .crew = 2,
                  .inputs = {[RES_POWER] = 2, [RES_BIOMASS] = 4}, .outputs = {[RES_MEDICINE] = 2},
                  .upgradable = true, .buildable = true, .description = "Distils medicines from Weave biomass."},
    [B_HABITAT] = {.name = "Habitat", .cost = 60, .terrain = OPEN, .housing = 6, .buildable = true,
                   .description = "Homes for 6 colonists."},
    [B_DEPOT] = {.name = "Trade depot", .cost = 60, .terrain = OPEN, .crew = 1, .trade_capacity = 10,
                 .upgradable = true, .buildable = true,
                 .description = "Buys and sells goods on the colony market, following your market orders."},
    [B_OUTPOST] = {.name = "Outpost", .cost = 120, .terrain = ANY_GROUND, .buildable = true,
                   .description = "A claim office far from home. Land near it is priced from here instead of from your capital."},
    [B_BARRACKS] = {.name = "Barracks", .cost = 100, .terrain = OPEN | T(VOLCANIC), .buildable = true,
                    .description = "Trains soldiers and builds drones, one at a time. Each steps out onto the map as a unit of its own."},
    [B_EXTRACTOR] = {.name = "Extractor", .cost = 200, .terrain = ANY_GROUND, .crew = 2,
                     .inputs = {[RES_POWER] = 3}, .deposit = true, .upgradable = true, .buildable = true,
                     .description = "Works a surveyed rare deposit: crystal, helium-3 or rare earths, 2 a quarter."},
    [B_HALL] = {.name = "Hall", .cost = 300, .terrain = T(PLAINS), .housing = 4,
                .description = "The seat of a founding house. Houses 4 colonists. Taken, not built."},
    [B_SPORE_TOWER] = {.name = "Spore tower", .cost = 70, .terrain = T(FOREST),
                       .description = "One of the Weave's organs: +2 spores a year. Colonists within 3 hexes breathe its spores, and the houses' people grow Touched."},
    [B_DIGESTER] = {.name = "Digesting stalks", .cost = 40, .terrain = T(FOREST),
                    .description = "One of the Weave's organs: +6 biomass a year for it."},
    [B_DEN] = {.name = "Creature den", .cost = 80, .terrain = T(FOREST),
               .description = "One of the Weave's organs: grows creatures that overgrow holdings and guard the forest within 2 hexes. Clearing forest next to it costs troops."},
};

const TierDef TIERS[TIER_COUNT] = {
    [TIER_MANUAL] = {"Manual", 1, 1, 1, 0, 0, 0, 0, 0, "Colonist crews. Cheap, but needs workers."},
    [TIER_MECHANIZED] = {"Mechanized", 0.5, 1.5, 1.5, 0, 1, 0.5, 2, 45, "Half the crew, more power, 50% more output."},
    [TIER_AUTOMATED] = {"Automated", 0, 2, 2, 1, 3, 1, 4, 90, "Drones, no crew. Double output, double power, 1 machine part upkeep."},
};

const RoadDef ROADS[ROAD_COUNT] = {
    [ROAD_NONE] = {"None", 0, 0, ROAD_NONE, 0, ""},
    [ROAD_ROAD] = {"Road", 10, 10, ROAD_RAIL, 10, "Links buildings that are not next to each other. Carries 10 goods per quarter."},
    [ROAD_RAIL] = {"Rail", 40, 30, ROAD_NONE, 30, "Carries 30 goods per quarter."},
};

const RareDef RARES[RARE_COUNT] = {
    [RARE_NONE] = {"None", 0, 0, -1, ""},
    [RARE_CRYSTAL] = {"Crystal", T(CRATER) | T(ROCK), 6, RES_CRYSTAL, "Clear, humming crystal from an old impact."},
    [RARE_HELIUM3] = {"Helium-3", T(DUST) | T(ICE), 6, RES_HELIUM3, "Helium-3 trapped in the dust and ice by the solar wind."},
    [RARE_EARTHS] = {"Rare earths", T(VOLCANIC) | T(HIGHLANDS), 6, RES_RARE_EARTHS, "A seam of rare earth metals."},
    [RARE_WRECK] = {"Wreck", ANY_GROUND, 5, -1, "The broken hull of a ship from an earlier, lost expedition."},
};

const char *const WRECK_LORE[] = {
    "The ship's log ends mid-sentence, the day the Weave's spores reached the air filters.",
    "Crew quarters, empty. Someone scratched a map of the forest into the bulkhead, with a circle around its heart.",
    "A cargo hold full of seed vaults, every one of them sprouted and long dead.",
    "The bridge recorder still plays: a captain ordering the forest burned, then, a year later, ordering it left alone.",
    "Their colours are ones no house remembers. Whoever they were, they came long before you.",
};
const int WRECK_LORE_COUNT = sizeof WRECK_LORE / sizeof WRECK_LORE[0];

int terrain_yield(int terrain, int building, int resource) {
    static const struct {
        uint8_t terrain, building, resource;
        int8_t amount;
    } YIELDS[] = {
        /* Wind on the highlands, sun on the dust, heat in volcanic ground. */
        {TERRAIN_HIGHLANDS, B_GENERATOR, RES_POWER, 1},
        {TERRAIN_HIGHLANDS, B_HYDROPONICS, RES_FOOD, -1},
        {TERRAIN_DUST, B_GENERATOR, RES_POWER, 2},
        {TERRAIN_MARSH, B_HYDROPONICS, RES_FOOD, 1},
        {TERRAIN_MARSH, B_PURIFIER, RES_WATER, -1},
        {TERRAIN_TUNDRA, B_PURIFIER, RES_WATER, -1},
        {TERRAIN_VOLCANIC, B_GENERATOR, RES_POWER, 4},
        {TERRAIN_VOLCANIC, B_MINE, RES_ORE, -1},
    };
    for (unsigned k = 0; k < sizeof YIELDS / sizeof YIELDS[0]; k++) {
        if (YIELDS[k].terrain == terrain && YIELDS[k].building == building && YIELDS[k].resource == resource) return YIELDS[k].amount;
    }
    return 0;
}
