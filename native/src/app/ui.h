#ifndef INH_UI_H
#define INH_UI_H

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <stdbool.h>

#include "clay.h"
#include "portrait.h"

/* Fonts the UI uses, by Clay font id. */
enum { FONT_BODY, FONT_SMALL, FONT_TITLE, FONT_BOLD, FONT_COUNT };

/* A button laid out this frame: what pressing it does. */
typedef struct {
    Clay_ElementId id;
    int action, arg;
    bool enabled;
} UiButton;

#define UI_BUTTONS 512
#define UI_PANELS 16
#define UI_CHARTS 32
#define UI_CHART_POINTS 40

/* What a custom element draws: its data starts with one of these. */
enum { UI_CUSTOM_CHART = 1, UI_CUSTOM_PORTRAIT };

/* A small line chart drawn into a custom element. */
typedef struct {
    int kind;
    float values[UI_CHART_POINTS];
    int count;
    Clay_Color color;
} UiChart;

typedef struct {
    int kind;
    Portrait p;
} UiPortrait;

#define UI_PORTRAITS 96

typedef struct {
    SDL_Renderer *renderer;
    TTF_TextEngine *engine;
    TTF_Font *fonts[FONT_COUNT];
    float scale;
    /* Strings built this frame live here until it is drawn. */
    char frame[131072];
    int frame_used;
    /* Buttons and solid panels of the frame being built, and of the last
     * one drawn (what the pointer is over). */
    UiButton buttons[UI_BUTTONS], last_buttons[UI_BUTTONS];
    int button_count, last_button_count;
    Clay_ElementId panels[UI_PANELS], last_panels[UI_PANELS];
    int panel_count, last_panel_count;
    /* How far each of the last frame's panels is scrolled, read before the
     * next is laid out: a scroll container's offset has to be given as it is
     * declared, when Clay can't yet say it. */
    Clay_Vector2 scrolls[UI_PANELS];
    UiChart charts[UI_CHARTS];
    int chart_count;
    UiPortrait portraits[UI_PORTRAITS];
    int portrait_count;
} Ui;

bool ui_init(Ui *ui, SDL_Renderer *r, float scale);
void ui_set_scale(Ui *ui, float scale);
void ui_free(Ui *ui);

/* Building a frame. */
void ui_begin(Ui *ui, int width, int height);
Clay_String ui_str(Ui *ui, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
Clay_RenderCommandArray ui_end(Ui *ui);
void ui_draw(Ui *ui, Clay_RenderCommandArray cmds);

/* Registers a button laid out this frame; returns its element id. */
Clay_ElementId ui_add_button(Ui *ui, int action, int arg, bool enabled);
/* Marks an element as solid: pointer input over it is the UI's, not the map's. */
void ui_add_panel(Ui *ui, Clay_ElementId id);
/* How far the panel `id` was scrolled when this frame began. */
Clay_Vector2 ui_scroll_of(const Ui *ui, Clay_ElementId id);
UiChart *ui_add_chart(Ui *ui);
UiPortrait *ui_add_portrait(Ui *ui);

/* What the pointer is over, by the last frame drawn. */
bool ui_pointer_on_panel(const Ui *ui);
const UiButton *ui_button_under_pointer(const Ui *ui);

/* Scaled sizes. */
static inline uint16_t ui_px(const Ui *ui, float points) { return (uint16_t)(points * ui->scale + 0.5f); }

#endif
