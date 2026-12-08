#include "terrain.h"

const TerrainDef TERRAIN[TERRAIN_COUNT] = {
    [TERRAIN_PLAINS] = {"Plains", "Flat ground. Most buildings go here.", 4, 1},
    [TERRAIN_HIGHLANDS] = {"Highlands", "High, windswept ground. Generators catch the wind; crops grow poorly.", 6, 1.25},
    [TERRAIN_DUST] = {"Dust flats", "Dry, open and bright. Generators make the most of the sun; nothing grows.", 4, 1},
    [TERRAIN_MARSH] = {"Marsh", "Wet, soft ground. Crops thrive and water is easy to draw, but heavy industry sinks.", 6, 0.9},
    [TERRAIN_TUNDRA] = {"Tundra", "Cold ground over permafrost. Purifiers can thaw it for water; crops struggle.", 5, 1},
    [TERRAIN_VOLCANIC] = {"Volcanic ground", "Warm, cracked rock. Generators tap the heat below; mines find thin ore.", 6, 1.25},
    [TERRAIN_CRATER] = {"Crater", "An old impact scar. Mines dig out the metal it left behind; rare finds turn up here.", 5, 1.1},
    [TERRAIN_ROCK] = {"Rock", "Ore deposits. Mines and outposts only.", 6, 1.25},
    [TERRAIN_ICE] = {"Ice", "Frozen water. Purifiers and outposts only.", 6, 1},
    [TERRAIN_FOREST] = {"Weave forest",
                        "Glowing stalks and caps: the body of the Weave. Harvesters can gather from it; clearing or burning it hurts the Weave.", 8, 1.5},
};
