#ifndef INH_PORTRAIT_H
#define INH_PORTRAIT_H

/* Portraits drawn from a character's genes, as in the web game's
 * src/ui/portrait.ts: face, skin, hair and eyes in layers, hair greying and
 * lines with age, children smaller, uploaded minds as teal holograms and the
 * undying in metal. */

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t genes[5];
    uint8_t sex;
    uint8_t age;
    bool holo;      /* an uploaded mind */
    bool gone;      /* dead: drawn grey and faded */
    bool own_house; /* clothes in the house's colour */
    bool vael;      /* lichen-patterned skin, eyes lit by the spores */
    bool metal;     /* the undying: a metal version of their old face */
} Portrait;

/* Draws a round portrait filling `box`. Portraits are drawn once into a
 * texture and kept, so drawing the same one again is cheap. */
void portrait_draw(SDL_Renderer *r, SDL_FRect box, const Portrait *p);
/* Drops the kept textures (when the renderer goes away). */
void portrait_forget(void);

#endif
