/* Portraits from genes. The shapes are the web game's SVG paths, flattened
 * into polygons and filled by ear clipping into a texture, which is then
 * drawn as a circle. */
#include "portrait.h"

#include <stdlib.h>
#include <string.h>

static const unsigned SKIN[] = {0xf1d3bc, 0xe0b48f, 0xc68e63, 0xa26a43, 0x7a4b2c, 0x563321};
static const unsigned VAEL_SKIN[] = {0x9fb3a0, 0x8fa69a, 0x7b9488, 0x6a8a7e, 0xa8b8a6, 0x5f7d72};
static const unsigned HAIR[] = {0x1d1712, 0x3b2416, 0x6b4226, 0xa8723c, 0xd6b06a, 0x8c2f1c, 0x2c3e57};
#define TEAL 0x3fd0c9

static const char *const FACES[4] = {
    "M30 44 Q30 18 50 18 Q70 18 70 44 Q70 70 50 74 Q30 70 30 44Z",
    "M28 45 Q28 19 50 19 Q72 19 72 45 Q72 68 50 71 Q28 68 28 45Z",
    "M32 42 Q32 16 50 16 Q68 16 68 42 Q68 72 50 76 Q32 72 32 42Z",
    "M30 40 Q30 18 50 18 Q70 18 70 40 L69 60 Q64 72 50 73 Q36 72 31 60Z",
};

/* --- Drawing in the 100x100 box of the SVG ------------------------------------------------- */

typedef struct {
    SDL_Renderer *r;
    float ox, oy, k; /* screen = o + point * k */
    bool grey;       /* the dead: everything in greys */
} Pen;

static SDL_FColor color(const Pen *pen, unsigned hex, float alpha) {
    float r = (hex >> 16 & 0xff) / 255.0f, g = (hex >> 8 & 0xff) / 255.0f, b = (hex & 0xff) / 255.0f;
    if (pen->grey) r = g = b = 0.299f * r + 0.587f * g + 0.114f * b;
    return (SDL_FColor){r, g, b, alpha};
}

static unsigned mix(unsigned a, unsigned b, float t) {
    unsigned out = 0;
    for (int s = 16; s >= 0; s -= 8) {
        float x = (float)(a >> s & 0xff), y = (float)(b >> s & 0xff);
        out |= (unsigned)SDL_lroundf(x + (y - x) * t) << s;
    }
    return out;
}

static SDL_FPoint at(const Pen *pen, float x, float y) { return (SDL_FPoint){pen->ox + x * pen->k, pen->oy + y * pen->k}; }

#define POLY_MAX 256

/* Fills a simple polygon by ear clipping. */
static void fill_poly(const Pen *pen, const SDL_FPoint *in, int n, SDL_FColor c) {
    SDL_FPoint p[POLY_MAX];
    int m = 0;
    for (int k = 0; k < n && m < POLY_MAX; k++)
        if (!m || SDL_fabsf(in[k].x - p[m - 1].x) > 1e-3f || SDL_fabsf(in[k].y - p[m - 1].y) > 1e-3f) p[m++] = in[k];
    while (m > 1 && SDL_fabsf(p[0].x - p[m - 1].x) < 1e-3f && SDL_fabsf(p[0].y - p[m - 1].y) < 1e-3f) m--;
    if (m < 3) return;
    float area = 0;
    for (int k = 0; k < m; k++) area += p[k].x * p[(k + 1) % m].y - p[(k + 1) % m].x * p[k].y;
    float sign = area > 0 ? 1.0f : -1.0f;
    int idx[POLY_MAX], left = m;
    for (int k = 0; k < m; k++) idx[k] = k;
    SDL_Vertex v[POLY_MAX];
    for (int k = 0; k < m; k++) v[k] = (SDL_Vertex){at(pen, p[k].x, p[k].y), c, {0, 0}};
    int tris[POLY_MAX * 3], nt = 0;
    int guard = 0;
    for (int i = 0; left > 3 && guard < left * 2;) {
        int a = idx[(i + left - 1) % left], b = idx[i % left], d = idx[(i + 1) % left];
        float cross = (p[b].x - p[a].x) * (p[d].y - p[a].y) - (p[b].y - p[a].y) * (p[d].x - p[a].x);
        bool ear = cross * sign > 0;
        for (int j = 0; ear && j < left; j++) {
            int q = idx[j];
            if (q == a || q == b || q == d) continue;
            float d1 = (p[b].x - p[a].x) * (p[q].y - p[a].y) - (p[b].y - p[a].y) * (p[q].x - p[a].x);
            float d2 = (p[d].x - p[b].x) * (p[q].y - p[b].y) - (p[d].y - p[b].y) * (p[q].x - p[b].x);
            float d3 = (p[a].x - p[d].x) * (p[q].y - p[d].y) - (p[a].y - p[d].y) * (p[q].x - p[d].x);
            if (d1 * sign >= 0 && d2 * sign >= 0 && d3 * sign >= 0) ear = false;
        }
        if (ear) {
            tris[nt++] = a, tris[nt++] = b, tris[nt++] = d;
            memmove(idx + i % left, idx + i % left + 1, sizeof(int) * (left - i % left - 1));
            left--;
            guard = 0;
            i = i % left;
        } else {
            i = (i + 1) % left;
            guard++;
        }
    }
    /* What is left (a triangle, or a bad shape): a fan. */
    for (int k = 1; k + 1 < left; k++) tris[nt++] = idx[0], tris[nt++] = idx[k], tris[nt++] = idx[k + 1];
    SDL_RenderGeometry(pen->r, NULL, v, m, tris, nt);
}

static void disc(const Pen *pen, float cx, float cy, float rx, float ry, SDL_FColor c) {
    enum { N = 24 };
    SDL_Vertex v[N + 1];
    int idx[N * 3];
    v[0] = (SDL_Vertex){at(pen, cx, cy), c, {0, 0}};
    for (int k = 0; k < N; k++) {
        float a = k * 2 * SDL_PI_F / N;
        v[k + 1] = (SDL_Vertex){at(pen, cx + SDL_cosf(a) * rx, cy + SDL_sinf(a) * ry), c, {0, 0}};
        idx[3 * k] = 0, idx[3 * k + 1] = k + 1, idx[3 * k + 2] = (k + 1) % N + 1;
    }
    SDL_RenderGeometry(pen->r, NULL, v, N + 1, idx, N * 3);
}

/* A line through points, `width` wide, with round joins and ends. */
static void stroke_poly(const Pen *pen, const SDL_FPoint *p, int n, bool closed, float width, SDL_FColor c) {
    int segs = closed ? n : n - 1;
    for (int k = 0; k < segs; k++) {
        SDL_FPoint a = at(pen, p[k].x, p[k].y), b = at(pen, p[(k + 1) % n].x, p[(k + 1) % n].y);
        float dx = b.x - a.x, dy = b.y - a.y, len = SDL_sqrtf(dx * dx + dy * dy);
        if (len < 1e-4f) continue;
        float h = width * pen->k / 2, nx = -dy / len * h, ny = dx / len * h;
        SDL_Vertex v[4] = {{{a.x + nx, a.y + ny}, c, {0, 0}}, {{b.x + nx, b.y + ny}, c, {0, 0}},
                           {{b.x - nx, b.y - ny}, c, {0, 0}}, {{a.x - nx, a.y - ny}, c, {0, 0}}};
        int idx[6] = {0, 1, 2, 0, 2, 3};
        SDL_RenderGeometry(pen->r, NULL, v, 4, idx, 6);
    }
    for (int k = 0; k < n; k++) disc(pen, p[k].x, p[k].y, width / 2, width / 2, c);
}

/* --- SVG paths ------------------------------------------------------------------------------- */

/* Calls back with each subpath of an SVG path (M, L, H, V, Q and Z, either case). */
typedef void (*SubpathFn)(const Pen *, const SDL_FPoint *, int, bool closed, void *);

static bool number(const char **s, float *out) {
    while (**s == ' ' || **s == ',') (*s)++;
    char *end;
    float v = SDL_strtod(*s, &end) ;
    if (end == *s) return false;
    *s = end;
    *out = v;
    return true;
}

static void walk_path(const Pen *pen, const char *d, SubpathFn fn, void *user) {
    SDL_FPoint pts[POLY_MAX];
    int n = 0;
    float x = 0, y = 0, sx = 0, sy = 0;
    char cmd = 0;
    const char *s = d;
    for (;;) {
        while (*s == ' ' || *s == ',') s++;
        if (!*s) break;
        if (SDL_isalpha(*s)) cmd = *s++;
        bool rel = SDL_islower(cmd);
        float a, b, c, e;
        switch (SDL_toupper(cmd)) {
        case 'M':
            if (!number(&s, &a) || !number(&s, &b)) return;
            if (n > 1) fn(pen, pts, n, false, user);
            x = rel ? x + a : a, y = rel ? y + b : b;
            sx = x, sy = y;
            n = 0;
            pts[n++] = (SDL_FPoint){x, y};
            cmd = rel ? 'l' : 'L'; /* more pairs are lines */
            break;
        case 'L':
            if (!number(&s, &a) || !number(&s, &b)) return;
            x = rel ? x + a : a, y = rel ? y + b : b;
            if (n < POLY_MAX) pts[n++] = (SDL_FPoint){x, y};
            break;
        case 'H':
            if (!number(&s, &a)) return;
            x = rel ? x + a : a;
            if (n < POLY_MAX) pts[n++] = (SDL_FPoint){x, y};
            break;
        case 'V':
            if (!number(&s, &a)) return;
            y = rel ? y + a : a;
            if (n < POLY_MAX) pts[n++] = (SDL_FPoint){x, y};
            break;
        case 'Q': {
            if (!number(&s, &a) || !number(&s, &b) || !number(&s, &c) || !number(&s, &e)) return;
            float cx = rel ? x + a : a, cy = rel ? y + b : b, ex = rel ? x + c : c, ey = rel ? y + e : e;
            for (int k = 1; k <= 10 && n < POLY_MAX; k++) {
                float t = k / 10.0f, u = 1 - t;
                pts[n++] = (SDL_FPoint){u * u * x + 2 * u * t * cx + t * t * ex, u * u * y + 2 * u * t * cy + t * t * ey};
            }
            x = ex, y = ey;
            break;
        }
        case 'Z':
            if (n > 1) fn(pen, pts, n, true, user);
            n = 0;
            x = sx, y = sy;
            break;
        default: return;
        }
    }
    if (n > 1) fn(pen, pts, n, false, user);
}

typedef struct {
    SDL_FColor fill;
    bool filled;
    float width;
    SDL_FColor stroke;
} Style;

static void draw_subpath(const Pen *pen, const SDL_FPoint *p, int n, bool closed, void *user) {
    const Style *st = user;
    if (st->filled) fill_poly(pen, p, n, st->fill);
    if (st->width > 0) stroke_poly(pen, p, n, closed, st->width, st->stroke);
}

static void path(const Pen *pen, const char *d, Style st) { walk_path(pen, d, draw_subpath, &st); }

/* --- The portrait ------------------------------------------------------------------------------ */

static void draw_into(const Pen *base, const Portrait *p) {
    Pen pen = *base;
    bool holo = p->holo;
    int age = p->age;
    float grey_t = age >= 70 ? 0.85f : age >= 55 ? 0.45f : 0;
    bool metal = p->metal && !holo;
    unsigned skin_hex = metal ? 0x8794a1 : p->vael ? VAEL_SKIN[p->genes[0] % 6] : SKIN[p->genes[0] % 6];
    unsigned hair_hex = metal ? 0x55606b : mix(HAIR[p->genes[1] % 7], 0xcfcfcf, grey_t);
    unsigned cloth_hex = p->own_house ? 0xa8732f : 0x5d6670;
    SDL_FColor ink = holo ? color(&pen, TEAL, 1) : metal ? color(&pen, 0xffb347, 1) : color(&pen, 0x1a1410, 1);
    SDL_FColor eyes = p->vael && !holo && !metal ? color(&pen, 0xb8ffe0, 1) : ink;
    if (p->vael) cloth_hex = 0x3f5a4a;
    SDL_FColor teal = color(&pen, TEAL, 1);
    /* Holograms: outlines only. */
    Style skin = holo ? (Style){.width = 1.4f, .stroke = teal} : (Style){.fill = color(&pen, skin_hex, 1), .filled = true};
    Style hair = holo ? (Style){.width = 1.4f, .stroke = teal} : (Style){.fill = color(&pen, hair_hex, 1), .filled = true};
    Style cloth = holo ? (Style){.width = 1.4f, .stroke = teal} : (Style){.fill = color(&pen, cloth_hex, 1), .filled = true};

    SDL_FColor bg = color(&pen, holo ? 0x071a1c : 0x151d26, 1);
    SDL_FRect all = {pen.ox, pen.oy, 100 * pen.k, 100 * pen.k};
    SDL_SetRenderDrawColorFloat(pen.r, bg.r, bg.g, bg.b, 1);
    SDL_RenderFillRect(pen.r, &all);

    /* Children are smaller, lower in the frame. */
    float scale = age < 16 ? 0.72f + age * 0.0175f : 1;
    float shift = (1 - scale) * 50;
    pen.ox += shift * pen.k;
    pen.oy += shift * 1.6f * pen.k;
    pen.k *= scale;

    int style = p->genes[2] % 5;
    bool f = p->sex == 0;
    const char *front = NULL;
    switch (style) {
    case 0: front = "M29 40 Q28 14 50 13 Q72 14 71 40 Q66 26 50 25 Q34 26 29 40Z"; break;
    case 1: front = "M28 44 Q26 12 52 12 Q74 14 72 42 Q70 28 60 24 Q46 30 32 30 Q29 36 28 44Z"; break;
    case 2: front = "M31 36 Q32 17 50 17 Q68 17 69 36 Q60 24 50 24 Q40 24 31 36Z"; break;
    case 3:
        path(&pen, f ? "M25 44 Q22 12 50 11 Q78 12 75 44 L77 84 L23 84Z" : "M26 44 Q24 13 50 12 Q76 13 74 44 L74 66 L26 66Z", hair);
        front = "M28 42 Q28 13 50 13 Q72 13 72 42 Q66 24 50 23 Q34 24 28 42Z";
        break;
    default:
        if (holo) path(&pen, "M58 12 Q58 4 50 4 Q42 4 42 12 Q42 20 50 20 Q58 20 58 12Z", hair);
        else disc(&pen, 50, 12, 8, 8, hair.fill);
        front = "M29 40 Q29 15 50 15 Q71 15 71 40 Q64 24 50 23 Q36 24 29 40Z";
        break;
    }
    path(&pen, "M12 100 Q16 78 50 76 Q84 78 88 100Z", cloth);
    path(&pen, "M44 64 H56 V78 H44Z", skin);
    path(&pen, FACES[p->genes[3] % 4], skin);
    Style front_style = hair;
    if (style == 2 && !holo) front_style.fill.a = 0.65f;
    path(&pen, front, front_style);

    /* The Vael: lichen across the brow and cheeks. */
    if (p->vael && !holo && !metal) {
        SDL_FColor lichen = color(&pen, mix(skin_hex, 0xd9e8c8, 0.45f), 0.8f);
        disc(&pen, 36, 52, 3.2f, 2.2f, lichen);
        disc(&pen, 64, 53, 2.6f, 2.0f, lichen);
        disc(&pen, 46, 33, 3.6f, 1.6f, lichen);
        disc(&pen, 57, 31, 2.0f, 1.3f, lichen);
    }
    switch (p->genes[4] % 4) {
    case 0:
        disc(&pen, 41, 44, 2.6f, 2.6f, eyes);
        disc(&pen, 59, 44, 2.6f, 2.6f, eyes);
        break;
    case 1:
        disc(&pen, 41, 44, 3.6f, 2, eyes);
        disc(&pen, 59, 44, 3.6f, 2, eyes);
        break;
    case 2: path(&pen, "M37 44 h8 M55 44 h8", (Style){.width = 2.2f, .stroke = eyes}); break;
    default: path(&pen, "M37 45 Q41 41 45 45 Q41 47 37 45Z M55 45 Q59 41 63 45 Q59 47 55 45Z", (Style){.fill = eyes, .filled = true}); break;
    }
    path(&pen, "M44 60 Q50 63 56 60", (Style){.width = 1.6f, .stroke = ink});
    if (metal) {
        /* Seams in the plating. */
        path(&pen, "M50 24 V44 M33 50 h6 M61 50 h6", (Style){.width = 1, .stroke = color(&pen, 0x5b6670, 1)});
    } else if (age >= 45) {
        SDL_FColor line = holo ? teal : (SDL_FColor){0, 0, 0, 0.25f};
        path(&pen, age >= 65 ? "M36 52 q2 3 0 6 M64 52 q-2 3 0 6 M40 31 h20" : "M36 52 q2 3 0 6 M64 52 q-2 3 0 6", (Style){.width = 1, .stroke = line});
    }
    if (holo) {
        SDL_FColor scan = color(base, TEAL, 0.25f);
        SDL_SetRenderDrawColorFloat(pen.r, scan.r, scan.g, scan.b, scan.a);
        for (int k = 0; k < 12; k++) {
            SDL_FRect line = {base->ox, base->oy + (k * 8 + 2) * base->k, 100 * base->k, 1.2f * base->k};
            SDL_RenderFillRect(pen.r, &line);
        }
    }
}

/* --- Kept textures ------------------------------------------------------------------------- */

#define KEPT 64

static struct {
    SDL_Texture *tex;
    Portrait key;
    int size;
    Uint64 used;
} kept[KEPT];
static Uint64 clock_;

void portrait_forget(void) {
    for (int k = 0; k < KEPT; k++) {
        if (kept[k].tex) SDL_DestroyTexture(kept[k].tex);
        kept[k].tex = NULL;
    }
}

static bool same(const Portrait *a, const Portrait *b) {
    return memcmp(a->genes, b->genes, sizeof a->genes) == 0 && a->sex == b->sex && a->age == b->age && a->holo == b->holo && a->gone == b->gone &&
           a->own_house == b->own_house && a->vael == b->vael && a->metal == b->metal;
}

static SDL_Texture *texture_for(SDL_Renderer *r, const Portrait *p, int size) {
    int slot = -1;
    for (int k = 0; k < KEPT; k++)
        if (kept[k].tex && kept[k].size == size && same(&kept[k].key, p)) {
            kept[k].used = ++clock_;
            return kept[k].tex;
        }
    for (int k = 0; k < KEPT; k++)
        if (slot < 0 || !kept[k].tex || kept[k].used < kept[slot].used) {
            slot = k;
            if (!kept[k].tex) break;
        }
    if (kept[slot].tex) SDL_DestroyTexture(kept[slot].tex);
    kept[slot].tex = NULL;
    SDL_Texture *tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, size, size);
    if (!tex) return NULL;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_Texture *before = SDL_GetRenderTarget(r);
    SDL_SetRenderTarget(r, tex);
    SDL_SetRenderClipRect(r, NULL);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    Pen pen = {r, 0, 0, size / 100.0f, p->gone};
    draw_into(&pen, p);
    SDL_SetRenderTarget(r, before);
    kept[slot].tex = tex;
    kept[slot].key = *p;
    kept[slot].size = size;
    kept[slot].used = ++clock_;
    return tex;
}

void portrait_draw(SDL_Renderer *r, SDL_FRect box, const Portrait *p) {
    float d = SDL_min(box.w, box.h);
    if (d < 2) return;
    int size = ((int)SDL_ceilf(d) + 15) / 16 * 16;
    if (size > 256) size = 256;
    /* Drawing into a texture loses the clip rect: keep it. */
    SDL_Rect clip;
    bool clipped = SDL_RenderClipEnabled(r) && SDL_GetRenderClipRect(r, &clip);
    SDL_Texture *tex = texture_for(r, p, size);
    if (clipped) SDL_SetRenderClipRect(r, &clip);
    else SDL_SetRenderClipRect(r, NULL);
    float cx = box.x + box.w / 2, cy = box.y + box.h / 2, rad = d / 2;
    enum { N = 48 };
    SDL_FColor white = {1, 1, 1, p->gone ? 0.7f : 1};
    if (tex) {
        SDL_Vertex v[N + 1];
        int idx[N * 3];
        v[0] = (SDL_Vertex){{cx, cy}, white, {0.5f, 0.5f}};
        for (int k = 0; k < N; k++) {
            float a = k * 2 * SDL_PI_F / N, c = SDL_cosf(a), s = SDL_sinf(a);
            v[k + 1] = (SDL_Vertex){{cx + c * rad, cy + s * rad}, white, {0.5f + c * 0.5f, 0.5f + s * 0.5f}};
            idx[3 * k] = 0, idx[3 * k + 1] = k + 1, idx[3 * k + 2] = (k + 1) % N + 1;
        }
        SDL_RenderGeometry(r, tex, v, N + 1, idx, N * 3);
    }
    /* A thin ring: teal for minds, brass for the undying. */
    SDL_FColor ring = p->holo ? (SDL_FColor){0.25f, 0.82f, 0.79f, 1} : p->metal ? (SDL_FColor){0.75f, 0.55f, 0.3f, 1} : (SDL_FColor){0.14f, 0.17f, 0.21f, 1};
    float w = SDL_max(1.0f, d / 48);
    SDL_Vertex v[N * 2];
    int idx[N * 6];
    for (int k = 0; k < N; k++) {
        float a = k * 2 * SDL_PI_F / N, c = SDL_cosf(a), s = SDL_sinf(a);
        v[2 * k] = (SDL_Vertex){{cx + c * rad, cy + s * rad}, ring, {0, 0}};
        v[2 * k + 1] = (SDL_Vertex){{cx + c * (rad - w), cy + s * (rad - w)}, ring, {0, 0}};
        int o0 = 2 * k, i0 = o0 + 1, o1 = 2 * ((k + 1) % N), i1 = o1 + 1;
        int q[6] = {o0, o1, i1, o0, i1, i0};
        for (int j = 0; j < 6; j++) idx[6 * k + j] = q[j];
    }
    SDL_RenderGeometry(r, NULL, v, N * 2, idx, N * 6);
}
