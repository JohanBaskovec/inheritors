/* The clock: the game runs a day at a time, at one of five speeds, and stops
 * itself when something needs the player (a card, a war on them, a death in
 * the family, the end). Moves are made at any time; while the clock is
 * stopped they can be taken back, until the next day passes. */
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "sfx.h"

/* How long a day lasts at each speed, in milliseconds. */
static const int DAY_MS[SPEED_COUNT] = {1000, 500, 250, 100, 20};
/* At the top speed a slow frame doesn't make the game leap ahead. */
#define MAX_DAYS_PER_FRAME 8

static SDL_AtomicInt wake_pending;

static Uint32 wake(void *data, SDL_TimerID id, Uint32 interval) {
    (void)data, (void)id, (void)interval;
    SDL_SetAtomicInt(&wake_pending, 0);
    SDL_Event e = {.type = SDL_EVENT_USER};
    SDL_PushEvent(&e);
    return 0;
}

/* Why the clock can't run now, or NULL. */
const char *app_clock_blocked(const App *a) {
    const Game *g = a->game;
    if (g->over) return "The game is over";
    if (a->opening != OPENING_NONE) return "Not yet";
    if (g->event_count) return "Decide first";
    return NULL;
}

void app_set_running(App *a, bool on) {
    if (on && app_clock_blocked(a)) on = false;
    if (on == a->running) return;
    a->running = on;
    a->day_due = SDL_GetTicks() + (Uint64)DAY_MS[a->speed];
    if (!on) app_save(a);
    a->dirty = true;
}

void app_set_speed(App *a, int speed) {
    if (speed < 0) speed = 0;
    if (speed >= SPEED_COUNT) speed = SPEED_COUNT - 1;
    a->speed = speed;
    a->day_due = SDL_GetTicks() + (Uint64)DAY_MS[speed];
    a->dirty = true;
}

static int wars_against(const Game *g, int f) {
    int n = 0;
    for (int w = 0; w < WAR_MAX; w++) n += g->wars[w].on && in_war(&g->wars[w], f);
    return n;
}

/* Your holdings that enemy units are occupying. */
static int being_taken(const Game *g) {
    int n = 0;
    for (int u = 0; u < g->unit_count; u++) {
        const Unit *x = &g->units[u];
        n += x->used && x->occupying > 0 && g->world.tiles[x->at].owner == g->player && occupy_aim(g, x) > 0;
    }
    return n;
}

/* A quarter's rules ran today: what the end of a turn did. */
static void quarter_passed(App *a, const Game *prev) {
    Game *g = a->game;
    memcpy(a->turn_start, g, sizeof *g);
    app_refresh(a);
    app_turn_felt(a, prev);
    /* Stop for what needs the player. */
    const char *why = NULL;
    if (g->over) why = "";
    else if (g->event_count) why = "", a->show_events = true;
    else if (wars_against(g, g->player) > wars_against(prev, g->player)) why = "War! The clock is stopped.";
    else if (player_c(g)->head != player_c(prev)->head) why = "Your house has a new head. The clock is stopped.";
    else if (weave_campaign(g) && g->play.threat_house >= 0 && prev->play.threat_house < 0) why = "A house marches on the heart! The clock is stopped.";
    if (why) {
        a->running = false;
        snprintf(a->toast, sizeof a->toast, "%s", why);
    } else if (!weave_campaign(g)) {
        char q[64];
        quarter_text(g->turn - 1, q, sizeof q);
        snprintf(a->toast, sizeof a->toast, "The report for %s is in the menu.", q);
    } else if (g->turn % 4 == 0) {
        snprintf(a->toast, sizeof a->toast, "A new year: its report is in the menu.");
    }
    if (g->event_count && g->events[0].id != a->last_card) {
        a->last_card = g->events[0].id;
        sfx_play(SND_CARD, 0.15f);
    }
    app_save(a);
}

void app_day(App *a) {
    Game *g = a->game;
    /* The quarter's rules run on its first day: keep the day before, to see what changed. */
    Date next = date_of(g->day + 1);
    bool quarter = next.mday == 1 && next.month % 3 == 0;
    if (quarter) memcpy(a->before, g, sizeof *g);
    a->undo_count = 0;
    /* Work due to finish today, to be heard when it does. */
    enum { ENDING_MAX = 32 };
    int ending[ENDING_MAX], n = 0;
    uint8_t jobs[ENDING_MAX];
    for (int i = 0; i < world_size(&g->world) && n < ENDING_MAX; i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->job && t->job_left <= 1 && (t->owner == g->player || a->visible[i])) ending[n] = i, jobs[n++] = t->job;
    }
    /* Soldiers and drones due out of a barracks; holdings of yours that enemy units began to take. */
    int army = units_of(g, g->player, -1);
    bool training = false;
    for (int k = 0; k < g->training_count; k++) training |= g->training[k].owner == g->player && g->training[k].left <= 1;
    int taken_before = being_taken(g);
    if (advance_day(g)) quarter_passed(a, a->before);
    if (!g->over && being_taken(g) > taken_before && a->running) {
        a->running = false;
        snprintf(a->toast, sizeof a->toast, "Enemy soldiers are occupying one of your holdings! The clock is stopped.");
        app_save(a);
    }
    if (n || training) app_work_felt(a, ending, jobs, n, army);
    a->dirty = true;
}

bool app_clock(App *a, Uint64 now) {
    if (!a->running) return false;
    if (app_clock_blocked(a)) {
        a->running = false;
        return true;
    }
    int days = 0;
    while (a->running && now >= a->day_due && days < MAX_DAYS_PER_FRAME) {
        app_day(a);
        a->day_due += (Uint64)DAY_MS[a->speed];
        days++;
    }
    /* Fallen behind: carry on from now rather than rush to catch up. */
    if (now >= a->day_due) a->day_due = now + (Uint64)DAY_MS[a->speed];
    /* Stores and prices move every day: the screen follows, once a frame. */
    if (days) app_refresh(a);
    return days > 0;
}

void app_clock_wake(App *a, Uint64 now) {
    if (!a->running || SDL_GetAtomicInt(&wake_pending)) return;
    SDL_SetAtomicInt(&wake_pending, 1);
    Uint64 wait = a->day_due > now ? a->day_due - now : 1;
    if (!SDL_AddTimer((Uint32)wait, wake, NULL)) SDL_SetAtomicInt(&wake_pending, 0);
}
