#include "mapview.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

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

/* A round band from twelve o'clock, clockwise, a share of the way round: work done. */
static void arc(Batch *b, float x, float y, float outer, float inner, float share, SDL_FColor color) {
    if (share <= 0) return;
    if (share > 1) share = 1;
    int steps = 4 + (int)(share * 36);
    reserve(b, 2 * (steps + 1), 6 * steps);
    int base = b->nv;
    for (int k = 0; k <= steps; k++) {
        double a = -SDL_PI_D / 2 + 2 * SDL_PI_D * share * k / steps;
        float c = (float)cos(a), s = (float)sin(a);
        b->m->verts[b->nv++] = (SDL_Vertex){{x + outer * c, y + outer * s}, color, {0, 0}};
        b->m->verts[b->nv++] = (SDL_Vertex){{x + inner * c, y + inner * s}, color, {0, 0}};
    }
    for (int k = 0; k < steps; k++) {
        int o0 = base + 2 * k, i0 = o0 + 1, o1 = o0 + 2, i1 = o0 + 3;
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
    case B_BARRACKS:
        /* A shield with a chevron. */
        rect(p, -0.7f, -0.85f, 0.7f, 0.2f, C(0xb9434a));
        tri(p, -0.7f, 0.2f, 0.7f, 0.2f, 0, 0.95f, C(0xb9434a));
        tri(p, -0.45f, -0.1f, 0, -0.55f, 0.45f, -0.1f, C(0xf4f1ea));
        tri(p, -0.45f, 0.15f, 0, -0.3f, 0.45f, 0.15f, C(0xb9434a));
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

/* --- Effects (src/ui/mapView.ts in the TypeScript game) ------------------------------------------ */

static uint32_t fx_seed = 0x2545f491u;
static float rnd(float a, float b) {
    fx_seed = fx_seed * 1664525u + 1013904223u;
    return a + (b - a) * (float)(fx_seed >> 8) / (float)(1 << 24);
}

static void add(MapEffect *e, Particle p) {
    if (e->n < FX_PARTICLES) e->p[e->n++] = p;
}

/* n particles flying out in all directions. */
static void spray(MapEffect *e, int n, const uint32_t *colors, int nc, float v0, float v1, float gravity, float s0, float s1, float up, float alpha, uint8_t shape) {
    for (int k = 0; k < n; k++) {
        float a = rnd(0, 2 * SDL_PI_F), v = rnd(v0, v1);
        add(e, (Particle){.x = rnd(-6, 6), .y = rnd(-6, 6), .vx = SDL_cosf(a) * v, .vy = SDL_sinf(a) * v - up, .size = rnd(s0, s1), .gravity = gravity,
                          .color = colors[(int)rnd(0, (float)nc) % nc], .alpha = alpha, .shape = shape});
    }
}

#define SPRAY(e, n, cols, ...) spray(e, n, cols, (int)(sizeof cols / sizeof cols[0]), __VA_ARGS__)

void mapview_burst(MapView *m, int index, int kind, uint32_t color) {
    if (index < 0) return;
    if (m->fx_count == FX_MAX) memmove(m->fx, m->fx + 1, sizeof(MapEffect) * (FX_MAX - 1)), m->fx_count--;
    MapEffect *e = &m->fx[m->fx_count++];
    *e = (MapEffect){.kind = kind, .index = index, .start = SDL_GetTicks(), .color = color ? color : COLOR_AMBER};
    const float r = (float)R;
    static const uint32_t DUST[] = {0x8a7a66, 0xb59a72, 0x5b4d40}, GOLD[] = {COLOR_AMBER, 0xfff1c9}, RUBBLE[] = {COLOR_AMBER, 0x5b4d40, 0x2a2420, 0x8a7a66},
                          GREY[] = {0x787878}, SOOT[] = {0x464646}, ROAD[] = {0x8a7a66, 0x5b4d40}, ORGAN[] = {COLOR_TEAL, 0xb8fff9, 0x7ff3ec},
                          CLOD[] = {0x5b4d40, 0x8a7a66, COLOR_AMBER}, SPORE[] = {COLOR_TEAL, 0x7ff3ec};
    switch (kind) {
    case FX_BUILD: e->dur = 900, SPRAY(e, 14, DUST, 30, 90, 160, 1.5f, 3.5f, 40, 1, P_DOT); break;
    case FX_UPGRADE: e->dur = 1000, SPRAY(e, 16, GOLD, 20, 70, -30, 1, 2.2f, 30, 1, P_DOT); break;
    case FX_DEMOLISH:
        e->dur = 1200;
        SPRAY(e, 22, RUBBLE, 60, 160, 260, 2, 4.5f, 60, 1, P_DOT);
        SPRAY(e, 8, GREY, 5, 20, -15, 6, 10, 0, 0.5f, P_SMOKE);
        break;
    case FX_ROAD: e->dur = 600, SPRAY(e, 8, ROAD, 20, 50, 120, 1.2f, 2.5f, 20, 1, P_DOT); break;
    case FX_GROW:
        e->color = color ? color : COLOR_TEAL, e->dur = 1600;
        for (int k = 0; k < 16; k++)
            add(e, (Particle){.x = rnd(-r * 0.7f, r * 0.7f), .y = rnd(-r * 0.5f, r * 0.6f), .vy = rnd(-28, -12), .size = rnd(1.2f, 2.6f),
                              .color = rnd(0, 1) < 0.5f ? COLOR_TEAL : 0xb8fff9, .wobble = rnd(4, 9), .alpha = 1});
        break;
    case FX_ORGAN: e->color = color ? color : COLOR_TEAL, e->dur = 1400, SPRAY(e, 18, ORGAN, 15, 50, -20, 1.2f, 2.8f, 10, 1, P_DOT); break;
    case FX_CLEAR:
        e->color = color ? color : COLOR_TEAL, e->dur = 1500;
        for (int k = 0; k < 12; k++)
            add(e, (Particle){.x = rnd(-r * 0.6f, r * 0.6f), .y = rnd(-r * 0.6f, 0), .vx = rnd(-20, 20), .vy = rnd(-30, -5), .size = rnd(2.5f, 4),
                              .color = rnd(0, 1) < 0.6f ? 0x2f8f88 : COLOR_TEAL, .gravity = 70, .spin = rnd(-6, 6), .alpha = 1, .shape = P_LEAF});
        break;
    case FX_BURN:
        e->color = color ? color : 0xff7a2f, e->dur = 1800;
        for (int k = 0; k < 24; k++)
            add(e, (Particle){.x = rnd(-r * 0.6f, r * 0.6f), .y = rnd(-r * 0.4f, r * 0.5f), .vx = rnd(-10, 10), .vy = rnd(-60, -25), .size = rnd(1, 2.4f),
                              .color = rnd(0, 1) < 0.5f ? 0xffb347 : 0xff5a2f, .gravity = -10, .wobble = rnd(3, 8), .alpha = 1});
        SPRAY(e, 8, SOOT, 5, 15, -25, 7, 12, 0, 0.45f, P_SMOKE);
        break;
    case FX_OVERGROW:
        e->color = color ? color : COLOR_TEAL, e->dur = 1500;
        SPRAY(e, 14, CLOD, 50, 120, 200, 2, 4, 40, 1, P_DOT);
        SPRAY(e, 14, SPORE, 10, 40, -20, 1.2f, 2.6f, 0, 1, P_DOT);
        break;
    case FX_CAPTURE: {
        const uint32_t cols[] = {e->color, 0xffffff};
        e->dur = 1300, SPRAY(e, 18, cols, 40, 110, 120, 1.5f, 3, 50, 1, P_DOT);
        break;
    }
    default: e->dur = 900; break;
    }
}

void mapview_shake(MapView *m, bool hard) {
    m->shake_start = SDL_GetTicks();
    m->shake_hard = hard;
}

void mapview_flash(MapView *m) { m->flash_start = SDL_GetTicks(); }

#define SHAKE_MS(m) ((m)->shake_hard ? 380 : 240)
#define FLASH_MS 700

Uint64 mapview_busy_until(const MapView *m) {
    Uint64 until = 0;
    for (int k = 0; k < m->fx_count; k++) until = SDL_max(until, m->fx[k].start + (Uint64)m->fx[k].dur);
    if (m->shake_start) until = SDL_max(until, m->shake_start + SHAKE_MS(m));
    if (m->flash_start) until = SDL_max(until, m->flash_start + FLASH_MS);
    return until;
}

/* A round outline. */
static void circle(Batch *b, float x, float y, float radius, float width, SDL_FColor c) {
    enum { N = 28 };
    reserve(b, 2 * N, 6 * N);
    int base = b->nv;
    for (int k = 0; k < N; k++) {
        float a = k * 2 * SDL_PI_F / N, cx = SDL_cosf(a), sy = SDL_sinf(a);
        b->m->verts[b->nv++] = (SDL_Vertex){{x + cx * (radius + width / 2), y + sy * (radius + width / 2)}, c, {0, 0}};
        b->m->verts[b->nv++] = (SDL_Vertex){{x + cx * fmaxf(0, radius - width / 2), y + sy * fmaxf(0, radius - width / 2)}, c, {0, 0}};
    }
    for (int k = 0; k < N; k++) {
        int o0 = base + 2 * k, i0 = o0 + 1, o1 = base + 2 * ((k + 1) % N), i1 = o1 + 1;
        int quad[6] = {o0, o1, i1, o0, i1, i0};
        for (int j = 0; j < 6; j++) b->m->indices[b->ni++] = quad[j];
    }
}

static void draw_effects(Batch *b, MapView *m, const World *w, int width, int height) {
    Uint64 now = SDL_GetTicks();
    int kept = 0;
    for (int k = 0; k < m->fx_count; k++)
        if (now < m->fx[k].start + (Uint64)m->fx[k].dur) m->fx[kept++] = m->fx[k];
    m->fx_count = kept;
    float s = (float)m->scale;
    for (int k = 0; k < m->fx_count; k++) {
        MapEffect *e = &m->fx[k];
        float x, y;
        tile_screen(m, w, e->index, width, height, &x, &y);
        float age = (float)(now - e->start), t = age / (float)e->dur, sec = age / 1000.0f, fadev = 1 - t;
        float flash = fmaxf(0, 1 - t * 3);
        if (flash > 0) hexagon(b, x, y, (float)(R - 1) * s, RGBA(e->color, flash * (e->kind == FX_BURN ? 0.5f : 0.35f)));
        if (e->kind == FX_OVERGROW) {
            circle(b, x, y, (float)R * s * (1.6f - 1.4f * fminf(1, t * 1.3f)), 3 * s, RGBA(e->color, fadev));
        } else if (e->kind != FX_CLEAR && e->kind != FX_BURN) {
            int rings = e->kind == FX_UPGRADE || e->kind == FX_ORGAN || e->kind == FX_PULSE ? 2 : 1;
            for (int j = 0; j < rings; j++) {
                float tk = fminf(1, fmaxf(0, t * 1.4f - j * 0.25f));
                if (tk <= 0 || tk >= 1) continue;
                circle(b, x, y, (float)R * s * (0.3f + 1.2f * tk), (2.5f * (1 - tk) + 0.5f) * s, RGBA(e->color, 1 - tk));
            }
        }
        for (int j = 0; j < e->n; j++) {
            const Particle *p = &e->p[j];
            float px = p->x + p->vx * sec + (p->wobble ? SDL_sinf(sec * 6 + p->size * 10) * p->wobble : 0);
            float py = p->y + p->vy * sec + 0.5f * p->gravity * sec * sec;
            Pen pen = {b, x + px * s, y + py * s, s};
            SDL_FColor c = RGBA(p->color, p->alpha * fadev);
            if (p->shape == P_LEAF) {
                float a = p->spin * sec, ca = SDL_cosf(a), sa = SDL_sinf(a), pts[16];
                for (int q = 0; q < 8; q++) {
                    float u = q * 2 * SDL_PI_F / 8, ex = SDL_cosf(u) * p->size, ey = SDL_sinf(u) * p->size * 0.45f;
                    pts[2 * q] = ex * ca - ey * sa, pts[2 * q + 1] = ex * sa + ey * ca;
                }
                poly(&pen, pts, 8, c);
            } else {
                disc(&pen, 0, 0, p->size * (p->shape == P_SMOKE ? 1 + t : 1), c);
            }
        }
    }
    /* The season passes: a warm light from the middle that fades out. */
    if (m->flash_start && now < m->flash_start + FLASH_MS) {
        float a = 1 - (float)(now - m->flash_start) / FLASH_MS;
        enum { N = 32 };
        float cx = width * 0.5f, cy = height * 0.55f, radius = SDL_sqrtf((float)width * width + (float)height * height) * 0.75f;
        reserve(b, N + 1, 3 * N);
        int base = b->nv;
        b->m->verts[b->nv++] = (SDL_Vertex){{cx, cy}, RGBA(COLOR_AMBER, 0.18f * a), {0, 0}};
        for (int k = 0; k < N; k++) {
            float u = k * 2 * SDL_PI_F / N;
            b->m->verts[b->nv++] = (SDL_Vertex){{cx + SDL_cosf(u) * radius, cy + SDL_sinf(u) * radius}, RGBA(0x06090d, 0.55f * a), {0, 0}};
        }
        for (int k = 0; k < N; k++) {
            b->m->indices[b->ni++] = base;
            b->m->indices[b->ni++] = base + 1 + k;
            b->m->indices[b->ni++] = base + 1 + (k + 1) % N;
        }
    }
}

/* How far the shake throws the map now, in pixels. */
/* Where a unit stands on screen: partway to the next hex while stepping; below a building's disc. */
static void unit_spot(const MapView *m, const Game *g, const Unit *x, int width, int height, float s, float *px, float *py) {
    const World *w = &g->world;
    tile_screen(m, w, x->at, width, height, px, py);
    if (x->next >= 0 && x->cost) {
        float nx, ny, f = x->step / (float)x->cost;
        tile_screen(m, w, x->next, width, height, &nx, &ny);
        *px += (nx - *px) * f, *py += (ny - *py) * f;
    } else if (w->tiles[x->at].building || clan_at(g, x->at) >= 0) {
        *px += (float)R * 0.42f * s, *py += (float)R * 0.42f * s;
    }
}

static void shake_offset(const MapView *m, float *dx, float *dy) {
    *dx = *dy = 0;
    if (!m->shake_start) return;
    float t = (float)(SDL_GetTicks() - m->shake_start) / SHAKE_MS(m);
    if (t >= 1) return;
    float u = m->ui_scale, amp = (m->shake_hard ? 5.0f : 2.0f) * u * (1 - t);
    *dx = SDL_sinf(t * 2 * SDL_PI_F * (m->shake_hard ? 4.5f : 2)) * amp;
    *dy = m->shake_hard ? SDL_sinf(t * 2 * SDL_PI_F * 3.5f + 1) * amp * 0.4f : 0;
}

void mapview_draw(MapView *m, SDL_Renderer *r, const Game *g, const uint8_t *visible, const Production *prod, int selected, const Routes *routes,
                  const uint8_t *picked, int width, int height) {
    float shx, shy;
    shake_offset(m, &shx, &shy);
    double keep_x = m->cx, keep_y = m->cy;
    m->cx -= shx / m->scale, m->cy -= shy / m->scale;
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
        /* Surveyed ground: rich as three small peaks in gold, poor as three dips in brown. */
        if (t->rich != RICH_NORMAL && t->terrain != TERRAIN_FOREST && knows(g, i, me) && detail) {
            SDL_FColor c = t->rich == RICH_RICH ? RGBA(0xe9c46a, 0.95f) : RGBA(0xa08c78, 0.95f);
            float u = (float)R * s, lw = fmaxf(1.5f, u * 0.05f), h = u * 0.09f, by = y + u * 0.6f;
            for (int k = -1; k <= 1; k++) {
                float bx = x + k * u * 0.2f, dy = t->rich == RICH_RICH ? -h : h;
                line_px(&b, bx - h, by - dy, bx, by + dy, lw, c);
                line_px(&b, bx, by + dy, bx + h, by - dy, lw, c);
            }
        }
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
        /* Work under way, where you can see it: a ring that fills as the days pass. */
        int job = (t->owner == me || visible[i]) ? tile_job(t) : JOB_NONE;
        float done = job ? 1.0f - t->job_left / (float)(t->job_days ? t->job_days : 1) : 0;
        float u = (float)R * 0.36f * s;
        if (job && !t->building) {
            /* Roads being laid and forest being felled: a small ring at the hex's heart. */
            uint32_t col = job == JOB_BURN ? 0xff7a3d : job == JOB_CLEAR ? 0xd8c27a : COLOR_AMBER;
            disc(&(Pen){&b, x, y, u}, 0, 0, 0.95f, RGBA(0x0b0f14, 0.8f));
            ring(&b, x, y, u * 0.9f, u * 0.62f, RGBA(0xffffff, 0.12f));
            arc(&b, x, y, u * 0.9f, u * 0.62f, done, RGB(col));
        } else if (job == JOB_BURN || job == JOB_CLEAR) {
            /* An organ being cut down: the same ring round it. */
            arc(&b, x, y, u * 2.0f, u * 1.72f, done, RGB(job == JOB_BURN ? 0xff7a3d : 0xd8c27a));
        }
        if (!t->building) continue;
        Pen p = {&b, x, y, u};
        bool paused = t->paused, stopped = t->owner == me && prod && prod->state[i] == ST_STOPPED;
        bool building = job == JOB_BUILD;
        disc(&p, 0, 0, 1.6f, fade(faction_color(g, t->owner), building ? 0.45f : 0.9f));
        disc(&p, 0, 0, 1.42f, RGBA(0x0b0f14, 0.92f));
        if (job == JOB_BUILD || job == JOB_UPGRADE) {
            ring(&b, x, y, u * 2.0f, u * 1.72f, RGBA(0xffffff, 0.14f));
            arc(&b, x, y, u * 2.0f, u * 1.72f, done, RGB(COLOR_AMBER));
        }
        if (!detail) continue;
        building_icon(&p, t->building, t->rare, paused || building ? 0.4f : 1.0f);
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
    /* Occupied holdings: a flag in the occupier's colours at the hex's corner. */
    for (int i = 0; i < world_size(w); i++) {
        const Tile *t = &w->tiles[i];
        if (!t->held || !on_screen[i] || !(visible[i] || t->owner == me || t->held - 1 == me)) continue;
        float x0, y0;
        tile_screen(m, w, i, width, height, &x0, &y0);
        Pen p = {&b, x0, y0, (float)R * 0.36f * s};
        uint32_t col = g->factions[t->held - 1].color;
        rect(&p, 0.85f, -2.7f, 1.2f, -0.5f, RGB(0x0b1612));
        tri(&p, 1.2f, -2.7f, 2.8f, -2.05f, 1.2f, -1.4f, RGB(col));
    }
    /* Holdings being occupied: a ring filling round the building, red when it is yours, orange when razed; otherwise in the house's colours. */
    for (int u = 0; u < g->unit_count; u++) {
        const Unit *x = &g->units[u];
        if (!x->used || x->occupying <= 0 || !on_screen[x->at] || !(visible[x->at] || x->owner == me)) continue;
        float x0, y0;
        tile_screen(m, w, x->at, width, height, &x0, &y0);
        float uu = (float)R * 0.36f * s;
        bool mine = w->tiles[x->at].owner == me;
        uint32_t col = x->raze ? 0xff8a3d : mine && occupy_aim(g, x) > 0 ? 0xe0525a : g->factions[x->owner].color;
        ring(&b, x0, y0, uu * 2.25f, uu * 1.95f, RGBA(0xffffff, 0.12f));
        arc(&b, x0, y0, uu * 2.25f, uu * 1.95f, x->occupying / (float)work_need(g, x), RGB(col));
    }
    /* Where your units are going: a line along the way, an arrowhead at its end. */
    if (routes)
        for (int u = 0; u < g->unit_count; u++) {
            const Unit *x = &g->units[u];
            int len = routes->len[u];
            if (!x->used || x->owner != me || len <= 0) continue;
            bool lit = picked && picked[u];
            SDL_FColor c = lit ? RGB(0xf4f1ea) : RGBA(0xf4f1ea, 0.35f);
            float lw = SDL_max((lit ? 2.6f : 1.8f) * s, lit ? 2.0f * m->ui_scale : 1.2f * m->ui_scale);
            float px, py;
            unit_spot(m, g, x, width, height, s, &px, &py);
            for (int k = 0; k < len; k++) {
                float qx, qy;
                tile_screen(m, w, routes->path[u][k], width, height, &qx, &qy);
                if (k == len - 1) {
                    /* Stop short of the centre and point at it. */
                    float dx = qx - px, dy = qy - py, d = SDL_sqrtf(dx * dx + dy * dy);
                    if (d < 1) break;
                    dx /= d, dy /= d;
                    float head = SDL_max(7.0f * s, 5.0f * m->ui_scale);
                    float ex = qx - dx * head * 0.4f, ey = qy - dy * head * 0.4f;
                    line_px(&b, px, py, ex - dx * head, ey - dy * head, lw, c);
                    Pen pen = {&b, 0, 0, 1};
                    tri(&pen, ex + dx * head * 0.4f, ey + dy * head * 0.4f, ex - dx * head - dy * head * 0.6f, ey - dy * head + dx * head * 0.6f,
                        ex - dx * head + dy * head * 0.6f, ey - dy * head - dx * head * 0.6f, c);
                } else {
                    line_px(&b, px, py, qx, qy, lw, c);
                    disc(&(Pen){&b, qx, qy, 1}, 0, 0, lw * 0.5f, c);
                }
                px = qx, py = qy;
            }
        }
    /* Units: a token in their house's colour, a figure for a soldier, a diamond for a drone. */
    for (int u = 0; u < g->unit_count; u++) {
        const Unit *x = &g->units[u];
        if (!x->used || !on_screen[x->at] || !(x->owner == me || visible[x->at])) continue;
        float ux, uy;
        unit_spot(m, g, x, width, height, s, &ux, &uy);
        float uu = (float)R * 0.3f * s;
        Pen p = {&b, ux, uy, uu};
        bool lit = picked && picked[u];
        SDL_FColor col = faction_color(g, x->owner);
        if (lit) disc(&p, 0, 0, 1.55f, RGB(COLOR_SELECT));
        if (x->foe >= 0) disc(&p, 0, 0, lit ? 1.4f : 1.5f, RGB(0xe0525a));
        disc(&p, 0, 0, 1.25f, col);
        disc(&p, 0, 0, 1.05f, RGBA(0x0b0f14, 0.9f));
        if (detail) {
            if (x->kind == UNIT_DRONE) {
                float dia[8] = {0, -0.75f, 0.6f, 0, 0, 0.75f, -0.6f, 0};
                poly(&p, dia, 4, col);
                disc(&p, 0, 0, 0.22f, RGBA(0x0b0f14, 0.9f));
            } else if (x->kind == UNIT_GUN) {
                /* A barrel raised on two wheels. */
                float barrel[8] = {-0.62f, 0.12f, 0.5f, -0.58f, 0.66f, -0.36f, -0.46f, 0.34f};
                poly(&p, barrel, 4, col);
                disc(&p, -0.32f, 0.5f, 0.24f, col);
                disc(&p, 0.22f, 0.5f, 0.24f, col);
            } else {
                disc(&p, 0, -0.42f, 0.24f, col);
                tri(&p, -0.45f, 0.62f, 0.45f, 0.62f, 0, -0.18f, col);
            }
        }
        if (x->hp < UNIT_HP) {
            float hw = 1.1f, share = x->hp / (float)UNIT_HP;
            rect(&p, -hw, 1.38f, hw, 1.62f, RGBA(0x0b0f14, 0.9f));
            rect(&p, -hw, 1.38f, -hw + 2 * hw * share, 1.62f, RGB(share > 0.5f ? 0x5fd38a : share > 0.25f ? COLOR_AMBER : 0xe0525a));
        }
    }
    if (selected >= 0) {
        float x, y;
        tile_screen(m, w, selected, width, height, &x, &y);
        float thick = fmaxf(2.5f * s, 2.0f * m->ui_scale);
        ring(&b, x, y, (float)R * s + thick * 0.5f, (float)R * s - thick * 0.5f, RGB(COLOR_SELECT));
    }
    draw_effects(&b, m, w, width, height);
    SDL_RenderGeometry(r, NULL, m->verts, b.nv, m->indices, b.ni);
    m->cx = keep_x, m->cy = keep_y;
}
