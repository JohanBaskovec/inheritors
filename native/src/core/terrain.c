#include "terrain.h"

const TerrainDef TERRAIN[TERRAIN_COUNT] = {
    [TERRAIN_PLAINS] = {"Plains", "Flat ground. Most buildings go here."},
    [TERRAIN_HIGHLANDS] = {"Highlands", "High, windswept ground. Generators catch the wind; crops grow poorly."},
    [TERRAIN_DUST] = {"Dust flats", "Dry, open and bright. Generators make the most of the sun; nothing grows."},
    [TERRAIN_MARSH] = {"Marsh", "Wet, soft ground. Crops thrive and water is easy to draw, but heavy industry sinks."},
    [TERRAIN_TUNDRA] = {"Tundra", "Cold ground over permafrost. Purifiers can thaw it for water; crops struggle."},
    [TERRAIN_VOLCANIC] = {"Volcanic ground", "Warm, cracked rock. Generators tap the heat below; mines find thin ore."},
    [TERRAIN_CRATER] = {"Crater", "An old impact scar. Mines dig out the metal it left behind; rare finds turn up here."},
    [TERRAIN_ROCK] = {"Rock", "Ore deposits. Mines and outposts only."},
    [TERRAIN_ICE] = {"Ice", "Frozen water. Purifiers and outposts only."},
    [TERRAIN_FOREST] = {"Weave forest",
                        "Glowing stalks and caps: the body of the Weave. Harvesters can gather from it; clearing or burning it hurts the Weave."},
};
