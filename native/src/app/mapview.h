#ifndef INH_MAPVIEW_H
#define INH_MAPVIEW_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "game.h"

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
/* Draws the planet as the player knows it: `visible` marks what they see
 * now; `prod` (the forecast) marks buildings that will stop. */
void mapview_draw(MapView *m, SDL_Renderer *r, const Game *g, const uint8_t *visible, const Production *prod, int selected, int width,
                  int height);

#endif
