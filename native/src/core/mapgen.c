#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hex.h"
#include "terrain.h"
#include "world.h"

/* Smooth value noise: random values on a coarse lattice, blended between. */
static void value_noise(Rng *rng, int width, int height, double cell, double *out) {
    int gw = (int)ceil(width / cell) + 2;
    int gh = (int)ceil(height / cell) + 2;
    double *grid = malloc(sizeof(double) * gw * gh);
    for (int i = 0; i < gw * gh; i++) grid[i] = rng_next(rng);
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < width; col++) {
            double x = (col + 0.5 * (row & 1)) / cell;
            double y = (row * 0.866) / cell;
            int x0 = (int)floor(x), y0 = (int)floor(y);
            double tx = x - x0, ty = y - y0;
            tx = tx * tx * (3 - 2 * tx);
            ty = ty * ty * (3 - 2 * ty);
#define G(a, b) grid[(b) * gw + (a)]
            double top = G(x0, y0) * (1 - tx) + G(x0 + 1, y0) * tx;
            double bottom = G(x0, y0 + 1) * (1 - tx) + G(x0 + 1, y0 + 1) * tx;
#undef G
            out[row * width + col] = top * (1 - ty) + bottom * ty;
        }
    }
    free(grid);
}

/* Blends two noise fields of different grain. */
static void layered(Rng *rng, int width, int height, double coarse, double fine, double *out) {
    int n = width * height;
    double *b = malloc(sizeof(double) * n);
    value_noise(rng, width, height, coarse, out);
    value_noise(rng, width, height, fine, b);
    for (int i = 0; i < n; i++) out[i] = out[i] * 0.65 + b[i] * 0.35;
    free(b);
}

/*
 * Lays out the planet: cold poles of ice and tundra, high ground and rock
 * where the land rises, volcanic ground at hot spots, marsh in wet lowlands,
 * dust flats where it is dry, and old craters scattered across it all.
 */
void generate_terrain(uint32_t seed, int width, int height, uint8_t *out) {
    Rng rng = rng_make(seed);
    int n = width * height;
    double scale = fmax(1.0, fmin(width, height) / 14.0);
    double *elev = malloc(sizeof(double) * n), *moist = malloc(sizeof(double) * n);
    double *heat = malloc(sizeof(double) * n), *ice = malloc(sizeof(double) * n);
    layered(&rng, width, height, 5 * scale, 2, elev);
    layered(&rng, width, height, 4 * scale, 2, moist);
    value_noise(&rng, width, height, 2 * scale, heat);
    value_noise(&rng, width, height, 3, ice);
    for (int i = 0; i < n; i++) {
        int row = i / width;
        /* Ice gathers near the top and bottom edges, like polar caps. */
        double edge = fabs(row - (height - 1) / 2.0) / ((height - 1) / 2.0);
        double cold = edge * 0.75 + ice[i] * 0.45;
        double e = elev[i];
        uint8_t t;
        if (cold > MAP_ICE) t = TERRAIN_ICE;
        else if (e > MAP_ROCK) t = TERRAIN_ROCK;
        else if (heat[i] > MAP_VOLCANIC && e > MAP_VOLCANIC_ELEVATION) t = TERRAIN_VOLCANIC;
        else if (cold > MAP_TUNDRA) t = TERRAIN_TUNDRA;
        else if (e > MAP_HIGHLANDS) t = TERRAIN_HIGHLANDS;
        else if (moist[i] > MAP_MARSH && e < MAP_MARSH_ELEVATION) t = TERRAIN_MARSH;
        else if (moist[i] < MAP_DUST) t = TERRAIN_DUST;
        else t = TERRAIN_PLAINS;
        out[i] = t;
    }
    /* Craters: round scars, each a hex and some of its neighbours. */
    int craters = (int)lround((double)n / MAP_HEXES_PER_CRATER);
    for (int k = 0; k < craters; k++) {
        int at = (int)floor(rng_next(&rng) * n);
        if (out[at] == TERRAIN_ICE) continue;
        out[at] = TERRAIN_CRATER;
        int nb[6];
        int m = hex_neighbors(at, width, height, nb);
        for (int j = 0; j < m; j++)
            if (out[nb[j]] != TERRAIN_ICE && rng_next(&rng) < MAP_CRATER_SPREAD) out[nb[j]] = TERRAIN_CRATER;
    }
    free(elev);
    free(moist);
    free(heat);
    free(ice);
}

static int count_near(const uint8_t *terrain, int n, int width, int at, uint8_t t, int radius) {
    int count = 0;
    for (int j = 0; j < n; j++)
        if (terrain[j] == t && hex_distance_i(at, j, width) <= radius) count++;
    return count;
}

/*
 * Makes a landing site fit to land on: its neighbours buildable plains, and
 * rock and ice within reach, at distance 2 or more so there's room to build.
 * Plains are turned first, then other open ground.
 */
static void prepare_landing(uint8_t *terrain, int at, int width, int height, const uint8_t *keep) {
    int n = width * height, nb[6];
    int m = hex_neighbors(at, width, height, nb);
    for (int j = 0; j < m; j++)
        if (!keep || !keep[nb[j]]) terrain[nb[j]] = TERRAIN_PLAINS;
    const struct {
        uint8_t terrain;
        int min, radius;
    } needs[2] = {{TERRAIN_ROCK, LANDING_ROCK_MIN, LANDING_ROCK_RADIUS}, {TERRAIN_ICE, LANDING_ICE_MIN, LANDING_ICE_RADIUS}};
    for (int k = 0; k < 2; k++) {
        int count = count_near(terrain, n, width, at, needs[k].terrain, needs[k].radius);
        for (int pass = 0; pass < 2; pass++) {
            for (int d = 2; d <= needs[k].radius && count < needs[k].min; d++) {
                for (int j = 0; j < n && count < needs[k].min; j++) {
                    uint8_t t = terrain[j];
                    int open = pass == 0 ? t == TERRAIN_PLAINS : (t != TERRAIN_FOREST && t != TERRAIN_ROCK && t != TERRAIN_ICE);
                    if (open && t != needs[k].terrain && hex_distance_i(at, j, width) == d && (!keep || !keep[j])) {
                        terrain[j] = needs[k].terrain;
                        count++;
                    }
                }
            }
        }
    }
}

/* Picks a plains hex near the centre with rock and ice close by. */
static int place_landing(uint8_t *terrain, int width, int height) {
    int n = width * height;
    Coord centre = {width / 2, height / 2};
    int best = -1;
    int best_score = 1 << 30;
    for (int i = 0; i < n; i++) {
        if (terrain[i] != TERRAIN_PLAINS) continue;
        int score = hex_distance(hex_coord(i, width), centre) * 2;
        int rock = count_near(terrain, n, width, i, TERRAIN_ROCK, LANDING_ROCK_RADIUS);
        int ice = count_near(terrain, n, width, i, TERRAIN_ICE, LANDING_ICE_RADIUS);
        score -= rock < LANDING_ROCK_MIN ? rock : LANDING_ROCK_MIN;
        score -= ice < LANDING_ICE_MIN ? ice : LANDING_ICE_MIN;
        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }
    if (best < 0) {
        best = hex_index(centre, width);
        terrain[best] = TERRAIN_PLAINS;
    }
    prepare_landing(terrain, best, width, height, NULL);
    return best;
}

/* The Weave's forests: smooth noise over plains, kept clear of the landing. */
void world_plant_forests(World *w, double threshold) {
    int n = world_size(w);
    double *noise = malloc(sizeof(double) * n);
    Rng rng = rng_make(w->seed ^ 0x5eed5eedu);
    value_noise(&rng, w->width, w->height, 3, noise);
    for (int i = 0; i < n; i++) {
        if (w->tiles[i].terrain != TERRAIN_PLAINS || noise[i] <= threshold) continue;
        if (hex_distance_i(i, w->landing, w->width) < WEAVE_FOREST_CLEAR_OF_LANDING) continue;
        w->tiles[i].terrain = TERRAIN_FOREST;
    }
    free(noise);
}

static const char *NAME_FIRST[] = {"Ve", "Ka", "Or", "Tal", "Mir", "Sen", "Ash", "Ul", "Dra", "Ny", "Cor", "Hes"};
static const char *NAME_MIDDLE[] = {"", "", "ra", "lo", "ven", "thi", "ma", "sca"};
static const char *NAME_LAST[] = {"ris", "dun", "thra", "nos", "ka", "lia", "mor", "vel", "ion", "eth"};
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* A name for the planet, from the seed alone so the rest of the map is untouched. */
void planet_name(uint32_t seed, char *out, int size) {
    Rng r = rng_make(seed ^ 0x9a1eu);
    const char *a = NAME_FIRST[rng_below(&r, COUNT(NAME_FIRST))];
    const char *b = NAME_MIDDLE[rng_below(&r, COUNT(NAME_MIDDLE))];
    const char *c = NAME_LAST[rng_below(&r, COUNT(NAME_LAST))];
    snprintf(out, size, "%s%s%s", a, b, c);
}

void world_generate(World *w, uint32_t seed, int width, int height) {
    memset(w, 0, sizeof(*w));
    w->seed = seed;
    w->width = width;
    w->height = height;
    uint8_t *terrain = malloc((size_t)width * height);
    generate_terrain(seed, width, height, terrain);
    w->landing = place_landing(terrain, width, height);
    for (int i = 0; i < width * height; i++) {
        w->tiles[i].terrain = terrain[i];
        w->tiles[i].owner = NO_OWNER;
    }
    free(terrain);
    world_plant_forests(w, WEAVE_FOREST_THRESHOLD);
    planet_name(seed, w->planet, sizeof w->planet);
}

void world_prepare_landing(World *w, int at, const uint8_t *keep) {
    static uint8_t terrain[MAP_MAX_TILES];
    int n = world_size(w);
    for (int i = 0; i < n; i++) terrain[i] = w->tiles[i].terrain;
    prepare_landing(terrain, at, w->width, w->height, keep);
    for (int i = 0; i < n; i++) w->tiles[i].terrain = terrain[i];
}
