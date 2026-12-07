#ifndef INH_THEME_H
#define INH_THEME_H

#include <SDL3/SDL.h>

/* Colours, from the web game's palette. */
#define RGB(hex) ((SDL_FColor){((hex) >> 16 & 0xff) / 255.0f, ((hex) >> 8 & 0xff) / 255.0f, ((hex) & 0xff) / 255.0f, 1.0f})
#define RGBA(hex, a) ((SDL_FColor){((hex) >> 16 & 0xff) / 255.0f, ((hex) >> 8 & 0xff) / 255.0f, ((hex) & 0xff) / 255.0f, (a)})

#define COLOR_BG 0x06090d
#define COLOR_PANEL 0x10151c
#define COLOR_PANEL_EDGE 0x232b36
#define COLOR_TEXT 0xe8e4dc
#define COLOR_MUTED 0x8a93a0
#define COLOR_AMBER 0xffb347
#define COLOR_TEAL 0x3fd0c9
#define COLOR_VAEL 0x9be8c4
#define COLOR_WEAVE 0xb57cf0
#define COLOR_SELECT 0xf4f1ea
#define COLOR_BUTTON 0x1b222c
#define COLOR_BUTTON_HOVER 0x26303d

#endif
