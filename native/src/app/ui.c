#define CLAY_IMPLEMENTATION
#include "ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

/* Point sizes of each font. */
static const struct {
    const char *file;
    float size;
} FONT_SPECS[FONT_COUNT] = {
    [FONT_BODY] = {"Inter-Regular.ttf", 15},
    [FONT_SMALL] = {"Inter-Regular.ttf", 13},
    [FONT_TITLE] = {"Inter-SemiBold.ttf", 18},
};

static char *asset_path(const char *name) {
    char *out = NULL;
#ifdef SDL_PLATFORM_ANDROID
    /* Android reads relative paths from the APK's assets. */
    SDL_asprintf(&out, "fonts/%s", name);
#else
    const char *base = SDL_GetBasePath();
    SDL_asprintf(&out, "%sassets/fonts/%s", base ? base : "", name);
#endif
    return out;
}

static Clay_Dimensions measure(Clay_StringSlice text, Clay_TextElementConfig *config, void *user) {
    Ui *ui = user;
    int w = 0, h = 0;
    TTF_Font *font = ui->fonts[config->fontId];
    if (text.length) TTF_GetStringSize(font, text.chars, (size_t)text.length, &w, &h);
    return (Clay_Dimensions){(float)w, (float)TTF_GetFontHeight(font)};
}

static void clay_error(Clay_ErrorData e) {
    SDL_Log("clay: %.*s", (int)e.errorText.length, e.errorText.chars);
}

static bool open_fonts(Ui *ui) {
    for (int k = 0; k < FONT_COUNT; k++) {
        if (ui->fonts[k]) TTF_CloseFont(ui->fonts[k]);
        char *path = asset_path(FONT_SPECS[k].file);
        ui->fonts[k] = TTF_OpenFont(path, FONT_SPECS[k].size * ui->scale);
        if (!ui->fonts[k]) SDL_Log("Couldn't open %s: %s", path, SDL_GetError());
        SDL_free(path);
        if (!ui->fonts[k]) return false;
    }
    return true;
}

bool ui_init(Ui *ui, SDL_Renderer *r, float scale) {
    SDL_zerop(ui);
    ui->renderer = r;
    ui->scale = scale;
    if (!TTF_Init()) return false;
    ui->engine = TTF_CreateRendererTextEngine(r);
    if (!ui->engine || !open_fonts(ui)) return false;
    uint32_t size = Clay_MinMemorySize();
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(size, malloc(size));
    Clay_Initialize(arena, (Clay_Dimensions){800, 600}, (Clay_ErrorHandler){clay_error, NULL});
    Clay_SetMeasureTextFunction(measure, ui);
    return true;
}

void ui_set_scale(Ui *ui, float scale) {
    if (scale == ui->scale) return;
    ui->scale = scale;
    open_fonts(ui);
    Clay_ResetMeasureTextCache();
}

void ui_free(Ui *ui) {
    for (int k = 0; k < FONT_COUNT; k++)
        if (ui->fonts[k]) TTF_CloseFont(ui->fonts[k]);
    if (ui->engine) TTF_DestroyRendererTextEngine(ui->engine);
    TTF_Quit();
}

void ui_begin(Ui *ui, int width, int height) {
    ui->frame_used = 0;
    Clay_SetLayoutDimensions((Clay_Dimensions){(float)width, (float)height});
    Clay_BeginLayout();
}

Clay_String ui_str(Ui *ui, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int room = (int)sizeof ui->frame - ui->frame_used;
    int n = vsnprintf(ui->frame + ui->frame_used, room, fmt, ap);
    va_end(ap);
    if (n < 0) n = 0;
    if (n >= room) n = room - 1;
    Clay_String s = {.isStaticallyAllocated = false, .length = n, .chars = ui->frame + ui->frame_used};
    ui->frame_used += n + 1;
    return s;
}

Clay_RenderCommandArray ui_end(Ui *ui) {
    return Clay_EndLayout();
}

bool ui_pointer_over_any(const Clay_ElementId *ids, int n) {
    for (int k = 0; k < n; k++)
        if (Clay_PointerOver(ids[k])) return true;
    return false;
}

/* --- Drawing ------------------------------------------------------------ */

static SDL_FColor fcolor(Clay_Color c) { return (SDL_FColor){c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f}; }

#define CORNER_STEPS 6
#define OUTLINE_POINTS (4 * (CORNER_STEPS + 1))

/* Points around a rounded rectangle, clockwise from the top left. */
static void outline(SDL_FRect b, Clay_CornerRadius cr, SDL_FPoint *out) {
    float radii[4] = {cr.topLeft, cr.topRight, cr.bottomRight, cr.bottomLeft};
    float cx[4] = {b.x, b.x + b.w, b.x + b.w, b.x}, cy[4] = {b.y, b.y, b.y + b.h, b.y + b.h};
    float sx[4] = {1, -1, -1, 1}, sy[4] = {1, 1, -1, -1};
    float start[4] = {180, 270, 0, 90};
    int p = 0;
    for (int k = 0; k < 4; k++) {
        float rad = SDL_max(0, SDL_min(radii[k], SDL_min(b.w, b.h) / 2));
        float ox = cx[k] + sx[k] * rad, oy = cy[k] + sy[k] * rad;
        for (int j = 0; j <= CORNER_STEPS; j++) {
            float a = (start[k] + 90.0f * j / CORNER_STEPS) * SDL_PI_F / 180.0f;
            out[p++] = (SDL_FPoint){ox + SDL_cosf(a) * rad, oy + SDL_sinf(a) * rad};
        }
    }
}

static void fill_rect(SDL_Renderer *r, SDL_FRect b, Clay_CornerRadius cr, SDL_FColor c) {
    SDL_FPoint pts[OUTLINE_POINTS];
    outline(b, cr, pts);
    SDL_Vertex v[OUTLINE_POINTS + 1];
    int idx[OUTLINE_POINTS * 3];
    v[0] = (SDL_Vertex){{b.x + b.w / 2, b.y + b.h / 2}, c, {0, 0}};
    for (int k = 0; k < OUTLINE_POINTS; k++) {
        v[k + 1] = (SDL_Vertex){pts[k], c, {0, 0}};
        idx[3 * k] = 0;
        idx[3 * k + 1] = k + 1;
        idx[3 * k + 2] = (k + 1) % OUTLINE_POINTS + 1;
    }
    SDL_RenderGeometry(r, NULL, v, OUTLINE_POINTS + 1, idx, OUTLINE_POINTS * 3);
}

static void stroke_rect(SDL_Renderer *r, SDL_FRect b, Clay_CornerRadius cr, float width, SDL_FColor c) {
    SDL_FPoint outer[OUTLINE_POINTS], inner[OUTLINE_POINTS];
    outline(b, cr, outer);
    SDL_FRect in = {b.x + width, b.y + width, b.w - 2 * width, b.h - 2 * width};
    Clay_CornerRadius icr = {SDL_max(cr.topLeft - width, 0), SDL_max(cr.topRight - width, 0), SDL_max(cr.bottomLeft - width, 0),
                             SDL_max(cr.bottomRight - width, 0)};
    outline(in, icr, inner);
    SDL_Vertex v[OUTLINE_POINTS * 2];
    int idx[OUTLINE_POINTS * 6];
    for (int k = 0; k < OUTLINE_POINTS; k++) {
        v[2 * k] = (SDL_Vertex){outer[k], c, {0, 0}};
        v[2 * k + 1] = (SDL_Vertex){inner[k], c, {0, 0}};
        int o0 = 2 * k, i0 = o0 + 1, o1 = 2 * ((k + 1) % OUTLINE_POINTS), i1 = o1 + 1;
        int q[6] = {o0, o1, i1, o0, i1, i0};
        for (int j = 0; j < 6; j++) idx[6 * k + j] = q[j];
    }
    SDL_RenderGeometry(r, NULL, v, OUTLINE_POINTS * 2, idx, OUTLINE_POINTS * 6);
}

void ui_draw(Ui *ui, Clay_RenderCommandArray cmds) {
    SDL_Renderer *r = ui->renderer;
    for (int32_t k = 0; k < cmds.length; k++) {
        Clay_RenderCommand *c = Clay_RenderCommandArray_Get(&cmds, k);
        Clay_BoundingBox bb = c->boundingBox;
        SDL_FRect rect = {bb.x, bb.y, bb.width, bb.height};
        switch (c->commandType) {
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
            fill_rect(r, rect, c->renderData.rectangle.cornerRadius, fcolor(c->renderData.rectangle.backgroundColor));
            break;
        case CLAY_RENDER_COMMAND_TYPE_BORDER: {
            Clay_BorderRenderData *bd = &c->renderData.border;
            stroke_rect(r, rect, bd->cornerRadius, bd->width.top, fcolor(bd->color));
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_TEXT: {
            Clay_TextRenderData *t = &c->renderData.text;
            TTF_Text *text = TTF_CreateText(ui->engine, ui->fonts[t->fontId], t->stringContents.chars, (size_t)t->stringContents.length);
            if (text) {
                SDL_FColor col = fcolor(t->textColor);
                TTF_SetTextColorFloat(text, col.r, col.g, col.b, col.a);
                TTF_DrawRendererText(text, SDL_roundf(bb.x), SDL_roundf(bb.y));
                TTF_DestroyText(text);
            }
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
            SDL_Rect clip = {(int)bb.x, (int)bb.y, (int)bb.width, (int)bb.height};
            SDL_SetRenderClipRect(r, &clip);
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END:
            SDL_SetRenderClipRect(r, NULL);
            break;
        default:
            break;
        }
    }
}
