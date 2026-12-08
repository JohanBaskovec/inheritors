/* Tests for the simulation core. No framework: each check prints on failure,
 * and the run fails if any did. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/core/hex.h"
#include "../src/core/rng.h"
#include "../src/core/terrain.h"
#include "../src/core/world.h"
#include "map_fixtures.h"

#include "check.h"

int failures = 0;
int checks = 0;
void test_economy(void);
void test_dynasty(void);
void test_rivals(void);
void test_council(void);
void test_war(void);
void test_diplomacy(void);
void test_court(void);
void test_schemes(void);
void test_clans(void);
void test_weave(void);
void test_undying(void);
void test_balance(void);
void test_contracts(void);
void test_weaveplay(void);
void test_calendar(void);

static void test_rng(void) {
    /* The same sequence as the TypeScript game's mulberry32. */
    Rng r = rng_make(42);
    double a = rng_next(&r), b = rng_next(&r), c = rng_next(&r);
    CHECK(fabs(a - 0.601103751920) < 1e-9, "%.12f", a);
    CHECK(fabs(b - 0.448290558998) < 1e-9, "%.12f", b);
    CHECK(fabs(c - 0.852465793490) < 1e-9, "%.12f", c);
    for (int k = 0; k < 1000; k++) {
        int v = rng_below(&r, 7);
        CHECK(v >= 0 && v < 7, "%d", v);
    }
}

static void test_hex(void) {
    int nb[6];
    CHECK(hex_neighbors(0, 10, 10, nb) == 2, "corner has 2 neighbours in odd-r");
    int centre = hex_index((Coord){5, 5}, 10);
    CHECK(hex_neighbors(centre, 10, 10, nb) == 6, "inner hex has 6");
    for (int k = 0; k < 6; k++) CHECK(hex_distance_i(centre, nb[k], 10) == 1, "neighbour %d at distance 1", nb[k]);
    CHECK(hex_distance((Coord){0, 0}, (Coord){3, 0}) == 3, "along a row");
    /* Every hex centre maps back to its hex. */
    for (int i = 0; i < 48 * 32; i++) {
        double x, y;
        Coord c = hex_coord(i, 48);
        hex_center(c, 28, &x, &y);
        Coord back = hex_at(x + 3, y - 4, 28);
        CHECK(back.col == c.col && back.row == c.row, "hex %d came back as %d,%d", i, back.col, back.row);
    }
}

static void test_mapgen_matches_typescript(void) {
    uint8_t terrain[48 * 32];
    for (size_t k = 0; k < sizeof MAP_FIXTURES / sizeof MAP_FIXTURES[0]; k++) {
        const MapFixture *f = &MAP_FIXTURES[k];
        generate_terrain(f->seed, 48, 32, terrain);
        int diff = 0;
        for (int i = 0; i < 48 * 32; i++) diff += terrain[i] != f->terrain[i] - '0';
        CHECK(diff == 0, "seed %u: %d hexes differ", f->seed, diff);
        static World w;
        world_generate(&w, f->seed, 48, 32);
        CHECK(w.landing == f->landing, "seed %u landing %d, expected %d", f->seed, w.landing, f->landing);
        CHECK(strcmp(w.planet, f->planet) == 0, "seed %u planet %s, expected %s", f->seed, w.planet, f->planet);
    }
}

static void test_world(void) {
    static World w, copy;
    for (uint32_t seed = 1; seed <= 20; seed++) {
        world_generate(&w, seed, MAP_WIDTH, MAP_HEIGHT);
        int n = world_size(&w), forest = 0, nb[6];
        CHECK(w.tiles[w.landing].terrain == TERRAIN_PLAINS, "seed %u lands on plains", seed);
        int m = hex_neighbors(w.landing, w.width, w.height, nb);
        for (int j = 0; j < m; j++) CHECK(w.tiles[nb[j]].terrain == TERRAIN_PLAINS, "seed %u landing neighbours are plains", seed);
        int rock = 0, ice = 0;
        for (int i = 0; i < n; i++) {
            int d = hex_distance_i(i, w.landing, w.width);
            if (w.tiles[i].terrain == TERRAIN_FOREST) {
                forest++;
                CHECK(d >= WEAVE_FOREST_CLEAR_OF_LANDING, "seed %u forest at %d too close", seed, i);
            }
            if (w.tiles[i].terrain == TERRAIN_ROCK && d <= LANDING_ROCK_RADIUS) rock++;
            if (w.tiles[i].terrain == TERRAIN_ICE && d <= LANDING_ICE_RADIUS) ice++;
            CHECK(w.tiles[i].terrain < TERRAIN_COUNT, "valid terrain");
        }
        CHECK(rock >= LANDING_ROCK_MIN && ice >= LANDING_ICE_MIN, "seed %u rock %d ice %d near landing", seed, rock, ice);
        CHECK(forest > 50, "seed %u has a forest (%d)", seed, forest);
    }
    /* A world is plain data: a copy is a memcpy, and generating is deterministic. */
    world_generate(&w, 7, MAP_WIDTH, MAP_HEIGHT);
    memcpy(&copy, &w, sizeof w);
    world_generate(&w, 7, MAP_WIDTH, MAP_HEIGHT);
    CHECK(memcmp(&copy, &w, sizeof w) == 0, "same seed, same world");
}

/* With an argument, only the suites whose names contain it run (test_core balance). */
int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } suites[] = {
        {"rng", test_rng},
        {"hex", test_hex},
        {"mapgen_matches_typescript", test_mapgen_matches_typescript},
        {"world", test_world},
        {"economy", test_economy},
        {"dynasty", test_dynasty},
        {"rivals", test_rivals},
        {"council", test_council},
        {"war", test_war},
        {"diplomacy", test_diplomacy},
        {"court", test_court},
        {"schemes", test_schemes},
        {"clans", test_clans},
        {"weave", test_weave},
        {"undying", test_undying},
        {"contracts", test_contracts},
        {"weaveplay", test_weaveplay},
        {"calendar", test_calendar},
        {"balance", test_balance},
    };
    for (size_t k = 0; k < sizeof suites / sizeof suites[0]; k++)
        if (argc < 2 || strstr(suites[k].name, argv[1])) suites[k].run();
    printf("%d checks, %d failed\n", checks, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
