#ifndef INH_UI_H
#define INH_UI_H

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <stdbool.h>

#include "clay.h"

/* Fonts the UI uses, by Clay font id. */
enum { FONT_BODY, FONT_SMALL, FONT_TITLE, FONT_COUNT };

typedef struct {
    SDL_Renderer *renderer;
    TTF_TextEngine *engine;
    TTF_Font *fonts[FONT_COUNT];
    float scale;
    /* Strings built this frame live here until it is drawn. */
    char frame[16384];
    int frame_used;
    /* The button pressed down, until it is released. */
    Clay_ElementId pressed;
    bool has_pressed;
} Ui;

bool ui_init(Ui *ui, SDL_Renderer *r, float scale);
void ui_set_scale(Ui *ui, float scale);
void ui_free(Ui *ui);

/* Building a frame. */
void ui_begin(Ui *ui, int width, int height);
Clay_String ui_str(Ui *ui, const char *fmt, ...);
Clay_RenderCommandArray ui_end(Ui *ui);
void ui_draw(Ui *ui, Clay_RenderCommandArray cmds);

/* Pointer input: true if the UI took it, so the map should not. */
bool ui_pointer_over_any(const Clay_ElementId *ids, int n);

/* Scaled sizes. */
static inline uint16_t ui_px(const Ui *ui, float points) { return (uint16_t)(points * ui->scale + 0.5f); }

#endif
