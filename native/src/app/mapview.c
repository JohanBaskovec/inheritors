#include "mapview.h"

#include <math.h>
#include <stdlib.h>

#include "hex.h"
#include "terrain.h"
#include "theme.h"
#include "game.h"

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

void mapview_screen_of(const MapView *m, const World *w, int index, int width, int height, float *x, float *y) {
    double wx, wy;
    hex_center(hex_coord(index, w->width), R, &wx, &wy);
    *x = (float)((wx - m->cx) * m->scale + width / 2.0);
    *y = (float)((wy - m->cy) * m->scale + height / 2.0);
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

/* --- Shapes, in hex-local units ------------------------------------------- */

typedef struct {
    Batch *b;
    float x, y, u; /* centre and unit, in pixels */
} Pen;

static void tri(Pen *p, float ax, float ay, float bx, float by, float cx, float cy, SDL_FColor c) {
    Batch *b = p->b;
    reserve(b, 3, 3);
    int base = b->nv;
    b->m->verts[b->nv++] = (SDL_Vertex){{p->x + ax * p->u, p->y + ay * p->u}, c, {0, 0}};
    b->m->verts[b->nv++] = (SDL_Vertex){{p->x + bx * p->u, p->y + by * p->u}, c, {0, 0}};
    b->m->verts[b->nv++] = (SDL_Vertex){{p->x + cx * p->u, p->y + cy * p->u}, c, {0, 0}};
    for (int k = 0; k < 3; k++) b->m->indices[b->ni++] = base + k;
}

/* A convex polygon, as a fan. */
static void poly(Pen *p, const float *pts, int n, SDL_FColor c) {
    for (int k = 1; k + 1 < n; k++) tri(p, pts[0], pts[1], pts[2 * k], pts[2 * k + 1], pts[2 * k + 2], pts[2 * k + 3], c);
}

static void rect(Pen *p, float x0, float y0, float x1, float y1, SDL_FColor c) {
    float pts[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
    poly(p, pts, 4, c);
}

static void disc(Pen *p, float cx, float cy, float r, SDL_FColor c) {
    float pts[2 * 16];
    for (int k = 0; k < 16; k++) {
        float a = k * 2 * SDL_PI_F / 16;
        pts[2 * k] = cx + SDL_cosf(a) * r;
        pts[2 * k + 1] = cy + SDL_sinf(a) * r;
    }
    poly(p, pts, 16, c);
}

/* A thick line in pixels. */
static void line_px(Batch *b, float x0, float y0, float x1, float y1, float w, SDL_FColor c) {
    float dx = x1 - x0, dy = y1 - y0, len = SDL_sqrtf(dx * dx + dy * dy);
    if (len < 1e-3f) return;
    float nx = -dy / len * w / 2, ny = dx / len * w / 2;
    reserve(b, 4, 6);
    int base = b->nv;
    SDL_FPoint q[4] = {{x0 + nx, y0 + ny}, {x1 + nx, y1 + ny}, {x1 - nx, y1 - ny}, {x0 - nx, y0 - ny}};
    for (int k = 0; k < 4; k++) b->m->verts[b->nv++] = (SDL_Vertex){q[k], c, {0, 0}};
    int t[6] = {0, 1, 2, 0, 2, 3};
    for (int k = 0; k < 6; k++) b->m->indices[b->ni++] = base + t[k];
}

static SDL_FColor fade(SDL_FColor c, float a) { return (SDL_FColor){c.r, c.g, c.b, c.a * a}; }

static SDL_FColor rare_color(int rare) {
    switch (rare) {
    case RARE_CRYSTAL: return RGB(0x9ff3ff);
    case RARE_HELIUM3: return RGB(0xf3e58a);
    case RARE_EARTHS: return RGB(0xe08ad6);
    default: return RGB(0x9a948c);
    }
}

/* The symbol of each building, drawn in a unit box around the pen. */
static void building_icon(Pen *p, int b, int rare, float alpha) {
    SDL_FColor dark = RGBA(0x0b0f14, alpha);
#define C(hex) RGBA(hex, alpha)
    switch (b) {
    case B_GENERATOR:
        tri(p, 0.3f, -1.0f, -0.6f, 0.15f, 0.05f, 0.15f, C(COLOR_AMBER));
        tri(p, -0.05f, -0.15f, 0.6f, -0.15f, -0.3f, 1.0f, C(COLOR_AMBER));
        break;
    case B_PURIFIER:
        disc(p, 0, 0.3f, 0.55f, C(0x63b4ff));
        tri(p, 0, -0.9f, -0.5f, 0.15f, 0.5f, 0.15f, C(0x63b4ff));
        break;
    case B_HYDROPONICS: {
        float leaf[8] = {0, -0.95f, 0.6f, 0, 0, 0.95f, -0.6f, 0};
        poly(p, leaf, 4, C(0x7fd36e));
        rect(p, -0.06f, -0.5f, 0.06f, 0.95f, dark);
        break;
    }
    case B_HARVESTER:
        disc(p, -0.4f, 0.1f, 0.38f, C(COLOR_TEAL));
        disc(p, 0.35f, -0.25f, 0.45f, C(COLOR_TEAL));
        disc(p, 0.25f, 0.55f, 0.3f, C(COLOR_TEAL));
        break;
    case B_MINE:
        tri(p, -0.95f, 0.75f, 0, -0.85f, 0.95f, 0.75f, C(0xb9ad9b));
        tri(p, -0.3f, 0.75f, 0, 0.2f, 0.3f, 0.75f, dark);
        break;
    case B_SMELTER:
        tri(p, 0, -1.0f, -0.6f, 0.3f, 0.6f, 0.3f, C(0xff8a3d));
        disc(p, 0, 0.3f, 0.6f, C(0xff8a3d));
        disc(p, 0, 0.42f, 0.28f, C(0xffd27a));
        break;
    case B_FABRICATOR:
        for (int k = 0; k < 8; k++) {
            float a = k * SDL_PI_F / 4, cx = SDL_cosf(a) * 0.72f, cy = SDL_sinf(a) * 0.72f;
            disc(p, cx, cy, 0.2f, C(0xc5ccd6));
        }
        disc(p, 0, 0, 0.66f, C(0xc5ccd6));
        disc(p, 0, 0, 0.24f, dark);
        break;
    case B_BIOLAB:
        rect(p, -0.16f, -0.95f, 0.16f, -0.2f, C(0xe07ae0));
        tri(p, -0.75f, 0.85f, 0, -0.35f, 0.75f, 0.85f, C(0xe07ae0));
        break;
    case B_HABITAT:
    case B_HALL: {
        float house[10] = {0, -0.9f, 0.85f, -0.1f, 0.85f, 0.8f, -0.85f, 0.8f, -0.85f, -0.1f};
        poly(p, house, 5, C(b == B_HALL ? COLOR_AMBER : 0xe8e4dc));
        rect(p, -0.2f, 0.25f, 0.2f, 0.8f, dark);
        break;
    }
    case B_DEPOT:
        rect(p, -0.75f, -0.7f, 0.75f, 0.7f, C(0xd9a35a));
        rect(p, -0.75f, -0.08f, 0.75f, 0.08f, dark);
        rect(p, -0.08f, -0.7f, 0.08f, 0.7f, dark);
        break;
    case B_OUTPOST:
        rect(p, -0.5f, -0.95f, -0.32f, 0.95f, C(0xe8e4dc));
        tri(p, -0.32f, -0.95f, 0.8f, -0.55f, -0.32f, -0.15f, C(COLOR_AMBER));
        break;
    case B_EXTRACTOR: {
        float gem[8] = {0, -0.95f, 0.7f, 0, 0, 0.95f, -0.7f, 0};
        poly(p, gem, 4, fade(rare_color(rare), alpha));
        float glint[6] = {0, -0.95f, 0.25f, -0.2f, -0.2f, -0.1f};
        poly(p, glint, 3, RGBA(0xffffff, 0.45f * alpha));
        break;
    }
    case B_SPORE_TOWER:
        rect(p, -0.18f, -0.3f, 0.18f, 0.95f, C(COLOR_WEAVE));
        disc(p, 0, -0.45f, 0.42f, C(COLOR_WEAVE));
        disc(p, -0.55f, -0.85f, 0.14f, C(COLOR_WEAVE));
        disc(p, 0.5f, -0.95f, 0.11f, C(COLOR_WEAVE));
        disc(p, 0.7f, -0.35f, 0.09f, C(COLOR_WEAVE));
        break;
    case B_DIGESTER:
        for (int k = -1; k <= 1; k++) {
            rect(p, k * 0.5f - 0.13f, -0.55f + (k == 0 ? -0.25f : 0), k * 0.5f + 0.13f, 0.9f, C(COLOR_WEAVE));
            disc(p, k * 0.5f, -0.55f + (k == 0 ? -0.25f : 0), 0.2f, C(COLOR_WEAVE));
        }
        break;
    case B_DEN: {
        float mound[10] = {-0.95f, 0.8f, -0.6f, -0.3f, 0, -0.75f, 0.6f, -0.3f, 0.95f, 0.8f};
        poly(p, mound, 5, C(COLOR_WEAVE));
        disc(p, 0, 0.45f, 0.32f, dark);
        disc(p, -0.12f, 0.38f, 0.06f, C(0xff6a5a));
        disc(p, 0.12f, 0.38f, 0.06f, C(0xff6a5a));
        break;
    }
    default:
        disc(p, 0, 0, 0.6f, C(0xe8e4dc));
    }
#undef C
}

static void tile_screen(const MapView *m, const World *w, int i, int width, int height, float *x, float *y) {
    double wx, wy;
    hex_center(hex_coord(i, w->width), R, &wx, &wy);
    *x = (float)((wx - m->cx) * m->scale + width / 2.0);
    *y = (float)((wy - m->cy) * m->scale + height / 2.0);
}

/* The tile across edge k (0 east, then clockwise in steps of 60 degrees), or -1. */
static int across(const World *w, int i, int k) {
    double x, y;
    hex_center(hex_coord(i, w->width), R, &x, &y);
    double a = SDL_PI_D / 3 * k;
    Coord c = hex_at(x + cos(a) * R * sqrt(3.0), y + sin(a) * R * sqrt(3.0), R);
    if (c.col < 0 || c.row < 0 || c.col >= w->width || c.row >= w->height) return -1;
    return hex_index(c, w->width);
}

static SDL_FColor faction_color(const Game *g, int f) {
    /* The Weave's organs belong to no house. */
    if (f < 0 || f >= g->faction_count) return RGB(COLOR_WEAVE);
    uint32_t c = g->factions[f].color;
    return RGB(c);
}

void mapview_draw(MapView *m, SDL_Renderer *r, const Game *g, const uint8_t *visible, const Production *prod, int selected, int width,
                  int height) {
    const World *w = &g->world;
    Batch b = {m, 0, 0};
    float s = (float)m->scale;
    int n = world_size(w), me = g->player;
    bool detail = m->scale >= 0.45 * m->ui_scale;
    static uint8_t on_screen[MAP_MAX_TILES];
    float rad = (float)R * s;
    /* 1. Ground: unexplored hexes are only an outline; remembered ones are dim. */
    for (int i = 0; i < n; i++) {
        float x, y;
        tile_screen(m, w, i, width, height, &x, &y);
        on_screen[i] = !(x < -rad || y < -rad || x > width + rad || y > height + rad);
        if (!on_screen[i]) continue;
        const Tile *t = &w->tiles[i];
        bool explored = (t->explored >> me) & 1, sees = visible[i];
        if (!explored) {
            hexagon(&b, x, y, (float)(R - 0.2) * s, RGB(0x0d1217));
            hexagon(&b, x, y, (float)(R - 1.4) * s, RGB(0x080b0f));
            continue;
        }
        float dim = sees ? 1.0f : 0.5f;
        SDL_FColor edge = RGB(TERRAIN_COLORS[t->terrain][1]), fill = RGB(TERRAIN_COLORS[t->terrain][0]);
        SDL_FColor bg = RGB(COLOR_BG);
        edge = (SDL_FColor){bg.r + (edge.r - bg.r) * dim, bg.g + (edge.g - bg.g) * dim, bg.b + (edge.b - bg.b) * dim, 1};
        fill = (SDL_FColor){bg.r + (fill.r - bg.r) * dim, bg.g + (fill.g - bg.g) * dim, bg.b + (fill.b - bg.b) * dim, 1};
        hexagon(&b, x, y, (float)(R - 0.2) * s, edge);
        hexagon(&b, x, y, (float)(R - 1.4) * s, fill);
        if (t->owner != NO_OWNER) hexagon(&b, x, y, (float)(R - 1.4) * s, fade(faction_color(g, t->owner), 0.07f));
        if (!detail) continue;
        float a = dim;
        if (t->terrain == TERRAIN_FOREST) {
            for (int k = 0; k < 4; k++) {
                float dx = (jitter(i, k) - 0.5f) * (float)R * 1.1f, dy = (jitter(i, k + 7) - 0.5f) * (float)R * 1.0f;
                hexagon(&b, x + dx * s, y + dy * s, (2.0f + 1.5f * jitter(i, k + 3)) * s, RGBA(COLOR_TEAL, 0.55f * a));
            }
        } else if (t->terrain == TERRAIN_DUST) {
            for (int k = 0; k < 6; k++) {
                float dx = (jitter(i, k) - 0.5f) * (float)R * 1.2f, dy = (jitter(i, k + 6) - 0.5f) * (float)R * 1.1f;
                hexagon(&b, x + dx * s, y + dy * s, 1.1f * s, RGBA(0xc8aa6e, 0.22f * a));
            }
        } else if (t->terrain == TERRAIN_CRATER) {
            ring(&b, x, y, (float)R * 0.55f * s, (float)R * 0.42f * s, RGBA(0x6b6158, 0.6f * a));
        } else if (t->terrain == TERRAIN_ICE) {
            hexagon(&b, x - 5 * s, y - 4 * s, 3.0f * s, RGBA(0xcfe6f5, 0.18f * a));
        }
    }
    /* 2. Borders of each faction's land. */
    for (int i = 0; i < n; i++) {
        const Tile *t = &w->tiles[i];
        if (!on_screen[i] || t->owner == NO_OWNER || !((t->explored >> me) & 1)) continue;
        float x, y;
        tile_screen(m, w, i, width, height, &x, &y);
        SDL_FColor c = fade(faction_color(g, t->owner), 0.75f);
        float outer = (float)(R - 1.0) * s, inner = (float)(R - 1.0) * s - SDL_max(2.0f * s, 1.2f * m->ui_scale);
        for (int k = 0; k < 6; k++) {
            int j = across(w, i, k);
            if (j >= 0 && w->tiles[j].owner == t->owner) continue;
            /* Edge k runs from corner k to corner k + 1. */
            int c0 = k, c1 = (k + 1) % 6;
            reserve(&b, 4, 6);
            int base = b.nv;
            SDL_FPoint q[4] = {{x + outer * CORNER_X[c0], y + outer * CORNER_Y[c0]},
                               {x + outer * CORNER_X[c1], y + outer * CORNER_Y[c1]},
                               {x + inner * CORNER_X[c1], y + inner * CORNER_Y[c1]},
                               {x + inner * CORNER_X[c0], y + inner * CORNER_Y[c0]}};
            for (int v = 0; v < 4; v++) m->verts[b.nv++] = (SDL_Vertex){q[v], c, {0, 0}};
            int t6[6] = {0, 1, 2, 0, 2, 3};
            for (int v = 0; v < 6; v++) m->indices[b.ni++] = base + t6[v];
        }
    }
    /* 3. Roads and rail. */
    for (int i = 0; i < n; i++) {
        const Tile *t = &w->tiles[i];
        if (!on_screen[i] || !t->road || !((t->explored >> me) & 1)) continue;
        float x, y;
        tile_screen(m, w, i, width, height, &x, &y);
        SDL_FColor c = t->road == ROAD_RAIL ? RGB(0xb9c2cc) : RGB(0x8a7d6a);
        float lw = SDL_max((t->road == ROAD_RAIL ? 5.0f : 4.0f) * s, 1.5f);
        Pen p = {&b, x, y, 1};
        disc(&p, 0, 0, lw * 0.5f, c);
        for (int k = 0; k < 6; k++) {
            int j = across(w, i, k);
            if (j < 0 || w->tiles[j].owner != t->owner || (!w->tiles[j].road && !w->tiles[j].building)) continue;
            float reach = w->tiles[j].building ? 1.0f : 0.5f;
            double a = SDL_PI_D / 3 * k;
            float ex = x + (float)(cos(a) * R * sqrt(3.0) * reach) * s, ey = y + (float)(sin(a) * R * sqrt(3.0) * reach) * s;
            line_px(&b, x, y, ex, ey, lw, c);
            if (t->road == ROAD_RAIL && detail) line_px(&b, x, y, ex, ey, lw * 0.35f, RGB(0x2a3038));
        }
    }
    /* 4. Rare finds the player knows of, and buildings. */
    for (int i = 0; i < n; i++) {
        const Tile *t = &w->tiles[i];
        if (!on_screen[i] || !((t->explored >> me) & 1)) continue;
        float x, y;
        tile_screen(m, w, i, width, height, &x, &y);
        if (t->rare && knows(g, i, me) && t->building != B_EXTRACTOR) {
            Pen p = {&b, x + (float)R * 0.42f * s, y - (float)R * 0.4f * s, (float)R * 0.17f * s};
            float gem[8] = {0, -1, 0.7f, 0, 0, 1, -0.7f, 0};
            if (t->rare == RARE_WRECK) {
                rect(&p, -1, -0.3f, 0.6f, 0.3f, rare_color(t->rare));
                tri(&p, 0.6f, -0.3f, 1.1f, -0.9f, 0.9f, 0.3f, rare_color(t->rare));
            } else {
                poly(&p, gem, 4, rare_color(t->rare));
            }
        }
        if (!t->building) continue;
        float u = (float)R * 0.36f * s;
        Pen p = {&b, x, y, u};
        bool paused = t->paused, stopped = t->owner == me && prod && prod->state[i] == ST_STOPPED;
        disc(&p, 0, 0, 1.6f, fade(faction_color(g, t->owner), 0.9f));
        disc(&p, 0, 0, 1.42f, RGBA(0x0b0f14, 0.92f));
        if (!detail) continue;
        building_icon(&p, t->building, t->rare, paused ? 0.4f : 1.0f);
        for (int k = 0; k < t->tier; k++) disc(&p, (k - (t->tier - 1) / 2.0f) * 0.5f, 1.95f, 0.2f, RGB(0xf4f1ea));
        if (stopped) {
            disc(&p, 1.2f, -1.2f, 0.62f, RGB(0xe5484d));
            rect(&p, 1.12f, -1.55f, 1.28f, -1.05f, RGB(0xffffff));
            disc(&p, 1.2f, -0.88f, 0.09f, RGB(0xffffff));
        } else if (paused) {
            disc(&p, 1.2f, -1.2f, 0.62f, RGB(0x5b6573));
            rect(&p, 0.98f, -1.48f, 1.12f, -0.92f, RGB(0xffffff));
            rect(&p, 1.28f, -1.48f, 1.42f, -0.92f, RGB(0xffffff));
        }
    }
    /* The Vael villages you have seen: a hut, its ring coloured by what the clan thinks of you. */
    for (int c = 0; c < g->clan_count; c++) {
        if (!clan_known(g, c)) continue;
        int i = g->clans[c].village;
        if (!on_screen[i]) continue;
        float x, y;
        tile_screen(m, w, i, width, height, &x, &y);
        double o = clan_opinion(g, c, me);
        uint32_t mood = o >= CLAN_FRIENDLY_AT ? 0x5fd38a : o <= CLAN_HOSTILE_AT ? 0xe0525a : COLOR_VAEL;
        Pen p = {&b, x, y, (float)R * 0.36f * s};
        disc(&p, 0, 0, 1.6f, RGBA(mood, 0.95f));
        disc(&p, 0, 0, 1.42f, RGBA(0x0b1612, 0.92f));
        if (g->clans[c].guarded) ring(&b, x, y, (float)R * 0.36f * s * 1.95f, (float)R * 0.36f * s * 1.8f, RGBA(COLOR_VAEL, 0.7f));
        if (!detail) continue;
        tri(&p, -1.0f, 0.0f, 0.0f, -1.0f, 1.0f, 0.0f, RGB(COLOR_VAEL));
        rect(&p, -0.65f, 0.0f, 0.65f, 0.75f, RGB(COLOR_VAEL));
        rect(&p, -0.18f, 0.25f, 0.18f, 0.75f, RGB(0x0b1612));
    }
    /* The heart of the Weave, once the Touched have found it: a slow glow under the forest. */
    int heart = g->mystery.heart;
    if (heart >= 0 && on_screen[heart] && !weave_dead(g)) {
        float x, y;
        tile_screen(m, w, heart, width, height, &x, &y);
        Pen p = {&b, x, y, (float)R * 0.36f * s};
        ring(&b, x, y, (float)R * 0.36f * s * 2.1f, (float)R * 0.36f * s * 1.85f, RGBA(COLOR_WEAVE, 0.85f));
        disc(&p, 0, 0, 1.6f, RGBA(COLOR_WEAVE, 0.35f));
        if (detail) {
            disc(&p, -0.42f, -0.25f, 0.55f, RGB(COLOR_WEAVE));
            disc(&p, 0.42f, -0.25f, 0.55f, RGB(COLOR_WEAVE));
            tri(&p, -0.95f, -0.05f, 0.95f, -0.05f, 0, 0.95f, RGB(COLOR_WEAVE));
        }
    }
    /* Sieges you lay, and sieges laid to you: a red ring on the holding. */
    for (int f = 0; f < g->faction_count; f++) {
        int t = g->factions[f].army.target;
        if (t < 0 || g->factions[f].gone || (f != g->player && w->tiles[t].owner != g->player)) continue;
        float x, y;
        tile_screen(m, w, t, width, height, &x, &y);
        float thick = fmaxf(2.0f * s, 1.5f * m->ui_scale);
        ring(&b, x, y, (float)R * s * 0.86f + thick * 0.5f, (float)R * s * 0.86f - thick * 0.5f, RGB(0xe0525a));
    }
    if (selected >= 0) {
        float x, y;
        tile_screen(m, w, selected, width, height, &x, &y);
        float thick = fmaxf(2.5f * s, 2.0f * m->ui_scale);
        ring(&b, x, y, (float)R * s + thick * 0.5f, (float)R * s - thick * 0.5f, RGB(COLOR_SELECT));
    }
    SDL_RenderGeometry(r, NULL, m->verts, b.nv, m->indices, b.ni);
}
