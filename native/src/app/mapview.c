#include "mapview.h"

#include <math.h>
#include <stdlib.h>

#include "hex.h"
#include "terrain.h"
#include "theme.h"

/* Hex radius in world units, as in the web game. */
#define R 28.0
#define MIN_ZOOM 0.15
#define MAX_ZOOM 2.6

/* Fill and edge colour of each terrain. */
static const unsigned TERRAIN_COLORS[TERRAIN_COUNT][2] = {
    [TERRAIN_PLAINS] = {0x161d24, 0x26313b},   [TERRAIN_HIGHLANDS] = {0x1d1f27, 0x363a49},
    [TERRAIN_DUST] = {0x272116, 0x463b27},     [TERRAIN_MARSH] = {0x1a1d14, 0x383f29},
    [TERRAIN_TUNDRA] = {0x1b232a, 0x3a4853},   [TERRAIN_VOLCANIC] = {0x261413, 0x55271f},
    [TERRAIN_CRATER] = {0x201d1b, 0x433d37},   [TERRAIN_ROCK] = {0x2a2420, 0x4b4037},
    [TERRAIN_ICE] = {0x16283a, 0x3b5d78},      [TERRAIN_FOREST] = {0x0c2624, 0x1f5a55},
};

/* Corner k of a pointy-top hex, as a unit vector. */
static float CORNER_X[6], CORNER_Y[6];

void mapview_init(MapView *m, float ui_scale) {
    for (int k = 0; k < 6; k++) {
        double a = (SDL_PI_D / 180.0) * (60 * k - 30);
        CORNER_X[k] = (float)cos(a);
        CORNER_Y[k] = (float)sin(a);
    }
    m->ui_scale = ui_scale;
    m->scale = 0.9 * ui_scale;
    m->cx = m->cy = 0;
}

void mapview_free(MapView *m) {
    free(m->verts);
    free(m->indices);
    m->verts = NULL;
    m->indices = NULL;
    m->vcap = m->icap = 0;
}

static void clamp_camera(MapView *m, const World *w) {
    double ox = -R * sqrt(3.0) * 0.5, oy = -R;
    double mw = R * sqrt(3.0) * (w->width + 0.5), mh = R * 1.5 * (w->height - 1) + 2 * R;
    m->cx = fmin(fmax(m->cx, ox), ox + mw);
    m->cy = fmin(fmax(m->cy, oy), oy + mh);
}

void mapview_center_on(MapView *m, const World *w, int index) {
    hex_center(hex_coord(index, w->width), R, &m->cx, &m->cy);
    clamp_camera(m, w);
}

void mapview_pan(MapView *m, const World *w, float dx, float dy) {
    m->cx -= dx / m->scale;
    m->cy -= dy / m->scale;
    clamp_camera(m, w);
}

static void to_world(const MapView *m, float px, float py, int width, int height, double *x, double *y) {
    *x = (px - width / 2.0) / m->scale + m->cx;
    *y = (py - height / 2.0) / m->scale + m->cy;
}

void mapview_zoom_at(MapView *m, const World *w, double factor, float px, float py, int width, int height) {
    double bx, by, ax, ay;
    to_world(m, px, py, width, height, &bx, &by);
    double lo = MIN_ZOOM * m->ui_scale, hi = MAX_ZOOM * m->ui_scale;
    m->scale = fmin(hi, fmax(lo, m->scale * factor));
    to_world(m, px, py, width, height, &ax, &ay);
    m->cx += bx - ax;
    m->cy += by - ay;
    clamp_camera(m, w);
}

int mapview_pick(const MapView *m, const World *w, float px, float py, int width, int height) {
    double x, y;
    to_world(m, px, py, width, height, &x, &y);
    Coord c = hex_at(x, y, R);
    if (c.col < 0 || c.row < 0 || c.col >= w->width || c.row >= w->height) return -1;
    return hex_index(c, w->width);
}

/* --- One batch of triangles --------------------------------------------- */

typedef struct {
    MapView *m;
    int nv, ni;
} Batch;

static void reserve(Batch *b, int verts, int indices) {
    MapView *m = b->m;
    if (b->nv + verts > m->vcap) {
        m->vcap = (b->nv + verts) * 2;
        m->verts = realloc(m->verts, sizeof(SDL_Vertex) * m->vcap);
    }
    if (b->ni + indices > m->icap) {
        m->icap = (b->ni + indices) * 2;
        m->indices = realloc(m->indices, sizeof(int) * m->icap);
    }
}

static void hexagon(Batch *b, float x, float y, float radius, SDL_FColor color) {
    reserve(b, 6, 12);
    int base = b->nv;
    for (int k = 0; k < 6; k++) {
        b->m->verts[b->nv++] = (SDL_Vertex){{x + radius * CORNER_X[k], y + radius * CORNER_Y[k]}, color, {0, 0}};
    }
    static const int FAN[12] = {0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5};
    for (int k = 0; k < 12; k++) b->m->indices[b->ni++] = base + FAN[k];
}

/* A ring between two radii: an outline of any thickness. */
static void ring(Batch *b, float x, float y, float outer, float inner, SDL_FColor color) {
    reserve(b, 12, 36);
    int base = b->nv;
    for (int k = 0; k < 6; k++) {
        b->m->verts[b->nv++] = (SDL_Vertex){{x + outer * CORNER_X[k], y + outer * CORNER_Y[k]}, color, {0, 0}};
        b->m->verts[b->nv++] = (SDL_Vertex){{x + inner * CORNER_X[k], y + inner * CORNER_Y[k]}, color, {0, 0}};
    }
    for (int k = 0; k < 6; k++) {
        int o0 = base + 2 * k, i0 = o0 + 1, o1 = base + 2 * ((k + 1) % 6), i1 = o1 + 1;
        int quad[6] = {o0, o1, i1, o0, i1, i0};
        for (int j = 0; j < 6; j++) b->m->indices[b->ni++] = quad[j];
    }
}

/* A stable pseudo-random number in [0, 1) for decorations. */
static float jitter(int i, int k) {
    uint32_t h = (uint32_t)i * 2654435761u ^ (uint32_t)(k + 1) * 40503u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return (h & 0xffff) / 65536.0f;
}

void mapview_draw(MapView *m, SDL_Renderer *r, const World *w, int selected, int width, int height) {
    Batch b = {m, 0, 0};
    float s = (float)m->scale;
    float half_w = width / 2.0f, half_h = height / 2.0f;
    int n = world_size(w);
    for (int i = 0; i < n; i++) {
        double wx, wy;
        hex_center(hex_coord(i, w->width), R, &wx, &wy);
        float x = (float)((wx - m->cx) * s + half_w), y = (float)((wy - m->cy) * s + half_h);
        float rad = (float)R * s;
        if (x < -rad || y < -rad || x > width + rad || y > height + rad) continue;
        uint8_t t = w->tiles[i].terrain;
        /* The edge colour shows as a thin ring around the fill. */
        hexagon(&b, x, y, (float)(R - 0.2) * s, RGB(TERRAIN_COLORS[t][1]));
        hexagon(&b, x, y, (float)(R - 1.4) * s, RGB(TERRAIN_COLORS[t][0]));
        if (m->scale < 0.45 * m->ui_scale) continue;
        if (t == TERRAIN_FOREST) {
            /* Glowing caps. */
            for (int k = 0; k < 4; k++) {
                float dx = (jitter(i, k) - 0.5f) * (float)R * 1.1f, dy = (jitter(i, k + 7) - 0.5f) * (float)R * 1.0f;
                hexagon(&b, x + dx * s, y + dy * s, (2.0f + 1.5f * jitter(i, k + 3)) * s, RGBA(COLOR_TEAL, 0.55f));
            }
        } else if (t == TERRAIN_DUST) {
            for (int k = 0; k < 6; k++) {
                float dx = (jitter(i, k) - 0.5f) * (float)R * 1.2f, dy = (jitter(i, k + 6) - 0.5f) * (float)R * 1.1f;
                hexagon(&b, x + dx * s, y + dy * s, 1.1f * s, RGBA(0xc8aa6e, 0.22f));
            }
        } else if (t == TERRAIN_CRATER) {
            ring(&b, x, y, (float)R * 0.55f * s, (float)R * 0.42f * s, RGBA(0x6b6158, 0.6f));
        } else if (t == TERRAIN_ICE) {
            hexagon(&b, x - 5 * s, y - 4 * s, 3.0f * s, RGBA(0xcfe6f5, 0.18f));
        }
    }
    /* The landing site, and the selected hex. */
    double lx, ly;
    hex_center(hex_coord(w->landing, w->width), R, &lx, &ly);
    float x = (float)((lx - m->cx) * s + half_w), y = (float)((ly - m->cy) * s + half_h);
    ring(&b, x, y, (float)(R - 1.5) * s, (float)(R - 4.0) * s, RGBA(COLOR_AMBER, 0.85f));
    hexagon(&b, x, y, 6.0f * s, RGB(COLOR_AMBER));
    if (selected >= 0) {
        double sx, sy;
        hex_center(hex_coord(selected, w->width), R, &sx, &sy);
        x = (float)((sx - m->cx) * s + half_w);
        y = (float)((sy - m->cy) * s + half_h);
        float thick = fmaxf(2.5f * s, 2.0f * m->ui_scale);
        ring(&b, x, y, (float)R * s + thick * 0.5f, (float)R * s - thick * 0.5f, RGB(COLOR_SELECT));
    }
    SDL_RenderGeometry(r, NULL, m->verts, b.nv, m->indices, b.ni);
}
