#ifndef INH_APP_H
#define INH_APP_H

#include <SDL3/SDL.h>

#include "game.h"
#include "mapview.h"
#include "ui.h"

enum { TAB_WORLD, TAB_INDUSTRY, TAB_MARKET, TAB_FAMILY, TAB_HOUSES, TAB_COUNT };
/* Playing the Weave, the tabs are fewer. */
enum { WTAB_WORLD, WTAB_NEWCOMERS, WTAB_BODY, WTAB_COUNT };

/* What a button does. */
enum {
    A_NONE,
    A_TAB,
    A_PLAY,          /* starts or stops the clock (or shows the cards waiting) */
    A_UNDO,
    A_CLOSE_SHEET,
    A_BUILD,
    A_ROAD,
    A_UPGRADE_ROAD,
    A_UPGRADE,
    A_PAUSE,
    A_RESUME,
    A_DEMOLISH,
    A_SURVEY,
    A_SALVAGE,
    A_CLAIM,
    A_REPORT_CLOSE,
    A_REPORT_OPEN,
    A_GOTO,
    A_MARKET_OPEN,
    A_ORDER,
    A_MENU,
    A_MENU_CLOSE,
    A_NEW_GAME,
    A_TOAST_CLOSE,
    A_PERSON,
    A_PERSON_CLOSE,
    A_MATCH,
    A_CHOOSE,
    A_EVENTS_CLOSE,
    A_HOUSE,
    A_HOUSE_CLOSE,
    /* arg: law * 4 + option */
    A_PROPOSE,
    A_TRAIN,     /* arg: the kind of unit, at the barracks on the selected hex */
    A_UNIT,      /* arg: one of your units, to take command of */
    A_UNIT_CLOSE,
    A_AIM_CANCEL, /* the attack shown is not ordered */
    A_NEARBY,    /* commands your units near the one commanded too */
    A_HALT,      /* the units commanded stop where they are */
    A_RAZE,      /* the units commanded raze the occupied holdings they stand on */
    A_SEND,      /* arg: a hex to send the units commanded to */
    A_DISBAND,   /* the units commanded go home for good */
    A_COMMANDER, /* arg: a person, to command the unit under command */
    A_DECLARE,   /* arg: faction */
    A_PEACE,     /* arg: faction * 4 + terms */
    A_LEAVE_FEDERATION,
    A_REJOIN,
    A_OFFER,         /* arg: house * 16 + one of the offers on its card */
    A_OFFER_MATCH,   /* arg: house * 1000000 + your member * 1000 + theirs */
    A_END_DEAL,      /* arg: the deal's id */
    A_POST_PICK,     /* arg: a person to give a post to */
    A_POST_CLOSE,
    A_APPOINT,       /* arg: post kind * 65536 + its place; for the person in post_for */
    A_DISMISS,       /* arg: a person at your court */
    A_SCHEME,        /* arg: house * 16 + scheme */
    A_CLAN,          /* arg: a clan whose card to open */
    A_CLAN_CLOSE,
    A_CLAN_ACT,      /* arg: clan * 16 + one of CLAN_ACTS */
    A_WEAVE,         /* opens the Weave's card */
    A_WEAVE_CLOSE,
    A_CLEAR,         /* the selected forest hex; arg 1 to burn it */
    A_MASKS,         /* arg: 2 for the family's (else the colony's), plus 1 to put them on */
    A_COMMUNE,
    A_CONTRACT,      /* arg: contract id * 4 + one of CONTRACT_ACTS */
    A_REROLL,        /* the setup: another house, family, rivals and planet */
    A_SETUP_BEGIN,   /* from the setup to the introduction */
    A_INTRO_CLOSE,
    A_SOUND,         /* turns sound on or off */
    A_VIBRATION,
    A_SIDE,          /* a new campaign's side: 0 a house, 1 the Weave */
    A_GROW,          /* playing the Weave: the forest grows into the selected hex */
    A_ORGAN,         /* arg: the organ to grow in the selected hex */
    A_OVERGROW,      /* the selected house's hex */
    A_STORM,         /* arg: a house */
    A_WHISPER,       /* arg: a house */
    A_PACT,          /* arg: a house */
    A_SPEED,         /* arg: the clock's speed, 0 to SPEED_COUNT - 1 */
    A_LINK,          /* on the web, opens a page: 0 the classic version, 1 the Android test build */
    A_TRADE,         /* buys or sells at once: TRADE_ARG(good, buy, units) */
};

enum { CT_ACCEPT, CT_DECLINE, CT_CANCEL_ASK, CT_CANCEL };
#define CONTRACT_ARG(id, act) ((id) * 4 + (act))

/* What a new campaign shows before play. */
enum { OPENING_NONE, OPENING_SETUP, OPENING_INTRO, OPENING_SIDE, OPENING_WEAVE_INTRO };

/* What you can do with a clan, from its card. */
enum { CA_GIFT, CA_TRADE, CA_STOP_TRADE, CA_HIRE, CA_LET_GO, CA_ALLY, CA_PROTECT, CA_UNPROTECT, CA_DISPLACE };

/* Market order buttons pack the good, side, field and step into one number. */
enum { OF_ON, OF_LIMIT, OF_STOCK, OF_PER };
#define ORDER_ARG(res, buy, field, up) (((res) << 6) | ((buy) << 5) | ((field) << 2) | (up))
#define TRADE_ARG(res, buy, units) (((res) << 16) | ((buy) << 15) | (units))

#define UNDO_MAX 40
#define SPEED_COUNT 5

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Ui ui;
    MapView map;

    Game *game;
    /* Workspace for forecasts. */
    Game *scratch;
    /* Moves made while the clock is stopped can be taken back, until a day passes. */
    Game *undo[UNDO_MAX];
    int undo_count;
    /* The game when the quarter began, to compare with now. */
    Game *turn_start;
    /* The clock: running or stopped, its speed, and when the next day passes (in ticks). */
    bool running;
    int speed;
    Uint64 day_due;
    /* What the quarter will do, and what the player sees now: redone after every move. */
    Forecast *fc;
    uint8_t visible[MAP_MAX_TILES];

    int tab;
    int selected;
    /* Your units under command (picked), the first of them (unit, or -1), and the way each of your units is going. */
    int unit;
    uint8_t picked[UNIT_MAX];
    /* An enemy unit's hex they were pointed at: the attack's odds are shown before it is ordered; or -1. */
    int aim;
    Routes *routes;
    bool show_report, show_menu;
    /* Waiting cards are shown (they can be put off with "Later"). */
    bool show_events;
    /* The character sheet open, or -1. */
    int person;
    /* A house's card open, or -1. */
    int house;
    /* Choosing a post for this person, or -1. */
    int post_for;
    /* A Vael clan's card open, or -1. */
    int clan;
    /* The Weave's card open. */
    bool show_weave;
    int market_open;
    /* A contract you are asked to confirm cancelling, or -1. */
    int cancel_ask;
    int opening;
    /* The game before the move being made, to work out how it should feel. */
    Game *before;
    /* Numbers rising from hexes: credits spent or earned, goodwill won. */
    struct {
        int index;
        Uint64 start;
        uint32_t color;
        char text[24];
    } floats[8];
    int float_count;
    /* The card last announced with a sound. */
    int last_card;
    char toast[320];

    int width, height; /* pixels */
    float density;     /* pixels per window point */
    bool dirty;
    bool loaded;
    /* Debug: save the first frame to this file and quit. */
    const char *screenshot;

    /* One pointer (mouse, or the first finger): pan, tap, press, scroll. */
    bool down, on_ui, dragged;
    float down_x, down_y, last_x, last_y;
    Uint64 last_ticks;
    float scroll_dy;
    /* Keep drawing until then: scrolling glides on. */
    Uint64 animate_until;
    /* Two fingers: pinch to zoom. */
    int fingers;
    SDL_FingerID finger_id[2];
    SDL_FPoint finger[2];
} App;

/* screens.c */
void app_layout(App *a);
void app_press(App *a, int action, int arg);
/* Recomputes what depends on the game after it changed. */
void app_refresh(App *a);
/* Takes command of one of your units (and only it), or of none with -1. */
void app_command(App *a, int unit);
/* A tap on the map with units under command, or on one of your units: true if it was used. */
bool app_map_tap(App *a, int tile);

/* feel.c: sounds, effects on the map, shakes and buzzes for what a move did. */
void app_feel(App *a, const Game *prev, int action, int arg);
void app_work_felt(App *a, const int *where, const uint8_t *jobs, int n, int army_before);
/* A quarter passing: a sweep over the map and a sound for how it went. */
void app_turn_felt(App *a, const Game *prev);

/* clock.c */
const char *app_clock_blocked(const App *a);
void app_set_running(App *a, bool on);
void app_set_speed(App *a, int speed);
/* One day passes. */
void app_day(App *a);
/* Lets the days due by now pass; true if any did. */
bool app_clock(App *a, Uint64 now);
/* Asks to be woken when the next day is due. */
void app_clock_wake(App *a, Uint64 now);
void app_float(App *a, int index, const char *text, uint32_t color);

/* main.c */
void app_save(App *a);
void app_save_settings(void);
void app_new_game(App *a, uint32_t seed);
/* A new campaign from a side, with no opening screens. */
void app_new_campaign(App *a, uint32_t seed, int campaign);
uint32_t app_fresh_seed(void);
/* Centres the map on a hex, a little above the middle so a sheet leaves it in view. */
void app_focus(App *a, int index);

#endif
