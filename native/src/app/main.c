/* Inheritors, native: the planet map with SDL3. SDL's main callbacks run the
 * same way on desktop, Android and the web. */
#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdlib.h>

#include "mapview.h"
#include "terrain.h"
#include "hex.h"
#include "theme.h"
#include "ui.h"
#include "world.h"

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Ui ui;
    MapView map;
    World world;
    int selected;
    int width, height; /* pixels */
    float density;     /* pixels per window point */
    bool dirty;
    /* Debug: save the first frame to this file and quit. */
    const char *screenshot;

    /* One pointer (mouse, or the first finger): pan, tap, press buttons. */
    bool down, on_ui, dragged;
    float down_x, down_y, last_x, last_y;
    /* Two fingers: pinch to zoom. */
    int fingers;
    SDL_FingerID finger_id[2];
    SDL_FPoint finger[2];
} App;

static Clay_Color cc(unsigned hex, float alpha) {
    return (Clay_Color){(float)(hex >> 16 & 0xff), (float)(hex >> 8 & 0xff), (float)(hex & 0xff), alpha * 255};
}

static uint32_t fresh_seed(void) {
    uint64_t t = SDL_GetPerformanceCounter() ^ SDL_GetTicksNS();
    uint32_t s = (uint32_t)(t ^ (t >> 32));
    return s ? s : 1;
}

static void new_planet(App *a, uint32_t seed) {
    world_generate(&a->world, seed, MAP_WIDTH, MAP_HEIGHT);
    a->selected = -1;
    mapview_center_on(&a->map, &a->world, a->world.landing);
    a->dirty = true;
}

static void update_size(App *a) {
    SDL_GetRenderOutputSize(a->renderer, &a->width, &a->height);
    a->density = SDL_GetWindowPixelDensity(a->window);
    float scale = SDL_GetWindowDisplayScale(a->window);
    if (scale <= 0) scale = 1;
    ui_set_scale(&a->ui, scale);
    a->map.ui_scale = scale;
    a->dirty = true;
}

/* --- The screen ----------------------------------------------------------- */

static const Clay_ElementId *ui_regions(int *n) {
    static Clay_ElementId ids[3];
    ids[0] = CLAY_ID("TopBar");
    ids[1] = CLAY_ID("Sheet");
    ids[2] = CLAY_ID("Hint");
    *n = 3;
    return ids;
}

static void button(Ui *ui, Clay_ElementId id, Clay_String label) {
    float s = ui->scale;
    CLAY({.id = id,
          .layout = {.padding = {ui_px(ui, 14), ui_px(ui, 14), ui_px(ui, 9), ui_px(ui, 9)}},
          .backgroundColor = Clay_Hovered() ? cc(COLOR_BUTTON_HOVER, 1) : cc(COLOR_BUTTON, 1),
          .cornerRadius = CLAY_CORNER_RADIUS(8 * s),
          .border = {.color = cc(COLOR_PANEL_EDGE, 1), .width = {1, 1, 1, 1, 0}}}) {
        CLAY_TEXT(label, CLAY_TEXT_CONFIG({.fontId = FONT_BODY, .textColor = cc(COLOR_TEXT, 1)}));
    }
}

static void layout(App *a) {
    Ui *ui = &a->ui;
    float s = ui->scale;
    SDL_Rect safe = {0, 0, 0, 0};
    int top = 0, bottom = 0;
    if (SDL_GetWindowSafeArea(a->window, &safe)) {
        int wh = 0;
        SDL_GetWindowSize(a->window, NULL, &wh);
        top = (int)(safe.y * a->density);
        bottom = (int)((wh - safe.y - safe.h) * a->density);
    }
    ui_begin(ui, a->width, a->height);
    CLAY({.id = CLAY_ID("Root"),
          .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                     .layoutDirection = CLAY_TOP_TO_BOTTOM,
                     .padding = {0, 0, (uint16_t)top, (uint16_t)bottom}}}) {
        CLAY({.id = CLAY_ID("TopBar"),
              .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                         .padding = {ui_px(ui, 16), ui_px(ui, 16), ui_px(ui, 10), ui_px(ui, 10)},
                         .childGap = ui_px(ui, 12),
                         .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = cc(COLOR_PANEL, 0.96f)}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                CLAY_TEXT(ui_str(ui, "%s", a->world.planet), CLAY_TEXT_CONFIG({.fontId = FONT_TITLE, .textColor = cc(COLOR_AMBER, 1)}));
                CLAY_TEXT(ui_str(ui, "Seed %u \xc2\xb7 native preview", a->world.seed),
                          CLAY_TEXT_CONFIG({.fontId = FONT_SMALL, .textColor = cc(COLOR_MUTED, 1)}));
            }
            button(ui, CLAY_ID("NewPlanet"), CLAY_STRING("New planet"));
        }
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}}}) {}
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                         .childAlignment = {.x = CLAY_ALIGN_X_CENTER},
                         .padding = {ui_px(ui, 10), ui_px(ui, 10), 0, ui_px(ui, 10)}}}) {
            if (a->selected >= 0) {
                const World *w = &a->world;
                uint8_t t = w->tiles[a->selected].terrain;
                Coord c = hex_coord(a->selected, w->width);
                int dist = hex_distance_i(a->selected, w->landing, w->width);
                CLAY({.id = CLAY_ID("Sheet"),
                      .layout = {.sizing = {.width = CLAY_SIZING_GROW(0, 560 * s)},
                                 .layoutDirection = CLAY_TOP_TO_BOTTOM,
                                 .padding = CLAY_PADDING_ALL(ui_px(ui, 16)),
                                 .childGap = ui_px(ui, 8)},
                      .backgroundColor = cc(COLOR_PANEL, 0.97f),
                      .cornerRadius = CLAY_CORNER_RADIUS(14 * s),
                      .border = {.color = cc(COLOR_PANEL_EDGE, 1), .width = {1, 1, 1, 1, 0}}}) {
                    CLAY_TEXT(ui_str(ui, "%s", TERRAIN[t].name), CLAY_TEXT_CONFIG({.fontId = FONT_TITLE, .textColor = cc(COLOR_TEXT, 1)}));
                    CLAY_TEXT(a->selected == w->landing ? CLAY_STRING("Your landing site.")
                                                        : ui_str(ui, "Hex %d, %d \xc2\xb7 %d hexes from your landing site", c.col, c.row, dist),
                              CLAY_TEXT_CONFIG({.fontId = FONT_SMALL, .textColor = cc(COLOR_MUTED, 1)}));
                    CLAY_TEXT(ui_str(ui, "%s", TERRAIN[t].description), CLAY_TEXT_CONFIG({.fontId = FONT_BODY, .textColor = cc(COLOR_TEXT, 1)}));
                    CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {0, 0, ui_px(ui, 6), 0}}}) {
                        button(ui, CLAY_ID("ToLanding"), CLAY_STRING("Landing site"));
                        button(ui, CLAY_ID("Close"), CLAY_STRING("Close"));
                    }
                }
            } else {
                CLAY({.id = CLAY_ID("Hint"),
                      .layout = {.padding = {ui_px(ui, 14), ui_px(ui, 14), ui_px(ui, 8), ui_px(ui, 8)}},
                      .backgroundColor = cc(COLOR_PANEL, 0.85f),
                      .cornerRadius = CLAY_CORNER_RADIUS(16 * s)}) {
                    CLAY_TEXT(CLAY_STRING("Drag to pan, pinch or scroll to zoom, tap a hex"),
                              CLAY_TEXT_CONFIG({.fontId = FONT_SMALL, .textColor = cc(COLOR_MUTED, 1)}));
                }
            }
        }
    }
}

static void press(App *a, Clay_ElementId id) {
    if (id.id == CLAY_ID("NewPlanet").id) new_planet(a, fresh_seed());
    else if (id.id == CLAY_ID("ToLanding").id) mapview_center_on(&a->map, &a->world, a->world.landing);
    else if (id.id == CLAY_ID("Close").id) a->selected = -1;
}

static bool button_under_pointer(Clay_ElementId *out) {
    Clay_ElementId buttons[3] = {CLAY_ID("NewPlanet"), CLAY_ID("ToLanding"), CLAY_ID("Close")};
    for (int k = 0; k < 3; k++) {
        if (Clay_PointerOver(buttons[k])) {
            *out = buttons[k];
            return true;
        }
    }
    return false;
}

/* --- SDL callbacks ---------------------------------------------------------- */

SDL_AppResult SDL_AppInit(void **state, int argc, char *argv[]) {
    SDL_SetAppMetadata("Inheritors", "0.1", "io.github.johanbaskovec.inheritors");
#ifndef SDL_PLATFORM_EMSCRIPTEN
    /* Sleep until something happens; the browser paces frames itself. */
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, "waitevent");
#endif
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    App *a = SDL_calloc(1, sizeof(App));
    *state = a;
    // On the web the shell's CSS sizes the canvas to the page; SDL follows it.
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef SDL_PLATFORM_EMSCRIPTEN
    /* Ask for GL now: if the renderer has to recreate the window, SDL leaves an
       inline 1px size on the canvas and stops following the CSS. */
    flags |= SDL_WINDOW_OPENGL;
#endif
    if (!SDL_CreateWindowAndRenderer("Inheritors", 1024, 720, flags, &a->window, &a->renderer)) {
        SDL_Log("SDL_CreateWindowAndRenderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    SDL_SetRenderVSync(a->renderer, 1);
    SDL_SetRenderDrawBlendMode(a->renderer, SDL_BLENDMODE_BLEND);
    float scale = SDL_GetWindowDisplayScale(a->window);
    if (scale <= 0) scale = 1;
    if (!ui_init(&a->ui, a->renderer, scale)) {
        SDL_Log("UI: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    mapview_init(&a->map, scale);
    update_size(a);
    uint32_t seed = 0;
    int select = -1;
    for (int k = 1; k + 1 < argc; k++) {
        if (SDL_strcmp(argv[k], "--seed") == 0) seed = (uint32_t)SDL_strtoul(argv[k + 1], NULL, 10);
        if (SDL_strcmp(argv[k], "--select") == 0) select = SDL_atoi(argv[k + 1]);
        if (SDL_strcmp(argv[k], "--screenshot") == 0) a->screenshot = argv[k + 1];
    }
    new_planet(a, seed ? seed : fresh_seed());
    if (select >= 0 && select < world_size(&a->world)) a->selected = select;
    return SDL_APP_CONTINUE;
}

static int finger_slot(App *a, SDL_FingerID id) {
    for (int k = 0; k < a->fingers; k++)
        if (a->finger_id[k] == id) return k;
    return -1;
}

SDL_AppResult SDL_AppEvent(void *state, SDL_Event *e) {
    App *a = state;
    SDL_ConvertEventToRenderCoordinates(a->renderer, e);
    float tap_slop = 8 * a->ui.scale;
    switch (e->type) {
    case SDL_EVENT_QUIT:
        return SDL_APP_SUCCESS;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
        update_size(a);
        break;
    case SDL_EVENT_WINDOW_EXPOSED:
        a->dirty = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e->button.button != SDL_BUTTON_LEFT) break;
        int n;
        const Clay_ElementId *regions = ui_regions(&n);
        Clay_SetPointerState((Clay_Vector2){e->button.x, e->button.y}, true);
        a->down = true;
        a->dragged = false;
        a->on_ui = ui_pointer_over_any(regions, n);
        a->ui.has_pressed = a->on_ui && button_under_pointer(&a->ui.pressed);
        a->down_x = a->last_x = e->button.x;
        a->down_y = a->last_y = e->button.y;
        a->dirty = true;
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
        Clay_SetPointerState((Clay_Vector2){e->motion.x, e->motion.y}, a->down);
        if (a->down && !a->on_ui && a->fingers < 2) {
            if (SDL_fabsf(e->motion.x - a->down_x) > tap_slop || SDL_fabsf(e->motion.y - a->down_y) > tap_slop) a->dragged = true;
            if (a->dragged) mapview_pan(&a->map, &a->world, e->motion.x - a->last_x, e->motion.y - a->last_y);
        }
        a->last_x = e->motion.x;
        a->last_y = e->motion.y;
        a->dirty = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e->button.button != SDL_BUTTON_LEFT || !a->down) break;
        Clay_SetPointerState((Clay_Vector2){e->button.x, e->button.y}, false);
        Clay_ElementId under;
        if (a->on_ui) {
            if (a->ui.has_pressed && button_under_pointer(&under) && under.id == a->ui.pressed.id) press(a, under);
        } else if (!a->dragged) {
            int tile = mapview_pick(&a->map, &a->world, e->button.x, e->button.y, a->width, a->height);
            a->selected = tile == a->selected ? -1 : tile;
        }
        a->down = false;
        a->ui.has_pressed = false;
        a->dirty = true;
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        mapview_zoom_at(&a->map, &a->world, SDL_expf(e->wheel.y * 0.15f), e->wheel.mouse_x, e->wheel.mouse_y, a->width, a->height);
        a->dirty = true;
        break;
    case SDL_EVENT_FINGER_DOWN:
        if (a->fingers < 2 && finger_slot(a, e->tfinger.fingerID) < 0) {
            a->finger_id[a->fingers] = e->tfinger.fingerID;
            a->finger[a->fingers] = (SDL_FPoint){e->tfinger.x, e->tfinger.y};
            a->fingers++;
            /* A second finger turns the gesture into a pinch, never a tap. */
            if (a->fingers == 2) a->dragged = true;
        }
        break;
    case SDL_EVENT_FINGER_MOTION: {
        int k = finger_slot(a, e->tfinger.fingerID);
        if (k < 0) break;
        if (a->fingers == 2 && !a->on_ui) {
            SDL_FPoint p = a->finger[k], q = a->finger[1 - k], np = {e->tfinger.x, e->tfinger.y};
            float before = SDL_sqrtf((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y));
            float after = SDL_sqrtf((np.x - q.x) * (np.x - q.x) + (np.y - q.y) * (np.y - q.y));
            if (before > 1 && after > 1) {
                mapview_zoom_at(&a->map, &a->world, after / before, (np.x + q.x) / 2, (np.y + q.y) / 2, a->width, a->height);
                mapview_pan(&a->map, &a->world, (np.x - p.x) / 2, (np.y - p.y) / 2);
            }
            a->dirty = true;
        }
        a->finger[k] = (SDL_FPoint){e->tfinger.x, e->tfinger.y};
        break;
    }
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED: {
        int k = finger_slot(a, e->tfinger.fingerID);
        if (k < 0) break;
        a->finger_id[k] = a->finger_id[a->fingers - 1];
        a->finger[k] = a->finger[a->fingers - 1];
        a->fingers--;
        break;
    }
    case SDL_EVENT_KEY_DOWN:
        if (e->key.key == SDLK_ESCAPE || e->key.key == SDLK_AC_BACK) {
            if (a->selected >= 0) a->selected = -1;
            else return SDL_APP_SUCCESS;
            a->dirty = true;
        }
        break;
    default:
        break;
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *state) {
    App *a = state;
    if (!a->dirty) return SDL_APP_CONTINUE;
    a->dirty = false;
    SDL_FColor bg = RGB(COLOR_BG);
    SDL_SetRenderDrawColorFloat(a->renderer, bg.r, bg.g, bg.b, 1);
    SDL_RenderClear(a->renderer);
    mapview_draw(&a->map, a->renderer, &a->world, a->selected, a->width, a->height);
    layout(a);
    ui_draw(&a->ui, ui_end(&a->ui));
    if (a->screenshot) {
        /* Lay out twice so hover and text measurement settle, then save. */
        SDL_Surface *shot = SDL_RenderReadPixels(a->renderer, NULL);
        if (shot) {
            SDL_SavePNG(shot, a->screenshot);
            SDL_DestroySurface(shot);
        }
        return SDL_APP_SUCCESS;
    }
    SDL_RenderPresent(a->renderer);
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *state, SDL_AppResult result) {
    App *a = state;
    if (!a) return;
    mapview_free(&a->map);
    ui_free(&a->ui);
    SDL_free(a);
}
