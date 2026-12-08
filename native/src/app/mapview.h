#ifndef INH_MAPVIEW_H
#define INH_MAPVIEW_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "game.h"

/* Effects played on a hex: what was built, razed, grown or cut. */
enum { FX_BUILD, FX_UPGRADE, FX_DEMOLISH, FX_ROAD, FX_GROW, FX_ORGAN, FX_CLEAR, FX_BURN, FX_OVERGROW, FX_CAPTURE, FX_PULSE };
#define FX_MAX 24
#define FX_PARTICLES 32
enum { P_DOT, P_LEAF, P_SMOKE };
typedef struct {
    /* In world units from the hex centre, per second, per second squared. */
    float x, y, vx, vy, size, gravity, spin, wobble, alpha;
    uint32_t color;
    uint8_t shape;
} Particle;
typedef struct {
    int kind, index, dur, n;
    Uint64 start;
    uint32_t color;
    Particle p[FX_PARTICLES];
} MapEffect;

/* The way each unit is going, from the hex after the one it stands on; worked out when the game changes. */
#define ROUTE_MAX 96
typedef struct {
    int16_t len[UNIT_MAX];
    int16_t path[UNIT_MAX][ROUTE_MAX];
} Routes;

/* The planet on screen: a camera over the hex map, drawn in one batch. */
typedef struct {
    /* Camera centre in world units, and pixels per world unit. */
    double cx, cy, scale;
    /* Pixels per point on this screen, so zoom limits feel the same everywhere. */
    float ui_scale;
    /* Vertex and index buffers, reused every frame. */
    SDL_Vertex *verts;
    int *indices;
    int vcap, icap;
    MapEffect fx[FX_MAX];
    int fx_count;
    /* A shake for heavy blows, and the sweep of light when a season passes. */
    Uint64 shake_start, flash_start;
    bool shake_hard;
} MapView;

void mapview_init(MapView *m, float ui_scale);
void mapview_free(MapView *m);
void mapview_center_on(MapView *m, const World *w, int index);
void mapview_pan(MapView *m, const World *w, float dx_px, float dy_px);
void mapview_zoom_at(MapView *m, const World *w, double factor, float px, float py, int width, int height);
/* Where a tile's centre is on screen, in pixels. */
void mapview_screen_of(const MapView *m, const World *w, int index, int width, int height, float *x, float *y);
/* The tile under a pixel, or -1. */
int mapview_pick(const MapView *m, const World *w, float px, float py, int width, int height);
/* Plays an effect on a hex; color 0 for the effect's own. */
void mapview_burst(MapView *m, int index, int kind, uint32_t color);
void mapview_shake(MapView *m, bool hard);
void mapview_flash(MapView *m);
/* Until when the map has something moving, in SDL ticks. */
Uint64 mapview_busy_until(const MapView *m);
/* Draws the planet as the player knows it: `visible` marks what they see
 * now; `prod` (the forecast) marks buildings that will stop. */
void mapview_draw(MapView *m, SDL_Renderer *r, const Game *g, const uint8_t *visible, const Production *prod, int selected, const Routes *routes,
                  const uint8_t *picked, int width, int height);

#endif
