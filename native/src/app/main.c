/* Inheritors, native: the colony with SDL3. SDL's main callbacks run the
 * same way on desktop, Android and the web. */
#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

#ifdef SDL_PLATFORM_EMSCRIPTEN
#include <emscripten.h>
#endif

#include "app.h"
#include "hex.h"
#include "sfx.h"
#include "theme.h"

/* --- Saves ------------------------------------------------------------------ */

/* A save is the game as it lies in memory, and the start of its season.
 * Saves from another version or build are dropped, never patched. */
#define SAVE_MAGIC 0x31484e49u /* "INH1" */

typedef struct {
    uint32_t magic, version, game_size, reserved;
} SaveHeader;

static char *save_path(void) {
#ifdef SDL_PLATFORM_EMSCRIPTEN
    return SDL_strdup("/save/colony.sav");
#else
    char *dir = SDL_GetPrefPath("Inheritors", "Inheritors");
    if (!dir) return NULL;
    char *out = NULL;
    SDL_asprintf(&out, "%scolony.sav", dir);
    SDL_free(dir);
    return out;
#endif
}

static bool no_save;

/* --- Settings: sound and vibration, kept apart from the save ------------------- */

static char *settings_path(void) {
#ifdef SDL_PLATFORM_EMSCRIPTEN
    return SDL_strdup("/save/settings.txt");
#else
    char *dir = SDL_GetPrefPath("Inheritors", "Inheritors");
    if (!dir) return NULL;
    char *out = NULL;
    SDL_asprintf(&out, "%ssettings.txt", dir);
    SDL_free(dir);
    return out;
#endif
}

void app_save_settings(void) {
    if (no_save) return;
    char *path = settings_path();
    if (!path) return;
    SDL_IOStream *io = SDL_IOFromFile(path, "wb");
    if (io) {
        SDL_IOprintf(io, "sound=%d\nvibration=%d\n", feel_settings.sound, feel_settings.vibration);
        SDL_CloseIO(io);
    }
    SDL_free(path);
#ifdef SDL_PLATFORM_EMSCRIPTEN
    EM_ASM(FS.syncfs(false, function(err) { if (err) console.warn("settings sync", err); }););
#endif
}

static void load_settings(void) {
    char *path = settings_path();
    if (!path) return;
    size_t len = 0;
    char *text = SDL_LoadFile(path, &len);
    SDL_free(path);
    if (!text) return;
    if (SDL_strstr(text, "sound=0")) feel_settings.sound = false;
    if (SDL_strstr(text, "vibration=0")) feel_settings.vibration = false;
    SDL_free(text);
}

void app_save(App *a) {
    if (no_save || !a->loaded) return;
    char *path = save_path();
    if (!path) return;
    SaveHeader h = {SAVE_MAGIC, SAVE_VERSION, (uint32_t)sizeof(Game), 0};
    SDL_IOStream *io = SDL_IOFromFile(path, "wb");
    if (io) {
        bool ok = SDL_WriteIO(io, &h, sizeof h) == sizeof h && SDL_WriteIO(io, a->game, sizeof(Game)) == sizeof(Game) &&
                  SDL_WriteIO(io, a->turn_start, sizeof(Game)) == sizeof(Game);
        if (!SDL_CloseIO(io) || !ok) SDL_Log("Couldn't save to %s: %s", path, SDL_GetError());
    }
    SDL_free(path);
#ifdef SDL_PLATFORM_EMSCRIPTEN
    EM_ASM(FS.syncfs(false, function(err) { if (err) console.warn("save sync", err); }););
#endif
}

static bool load(App *a) {
    char *path = save_path();
    if (!path) return false;
    bool ok = false;
    SDL_IOStream *io = SDL_IOFromFile(path, "rb");
    SDL_free(path);
    if (!io) return false;
    SaveHeader h;
    if (SDL_ReadIO(io, &h, sizeof h) == sizeof h && h.magic == SAVE_MAGIC && h.version == SAVE_VERSION && h.game_size == sizeof(Game)) {
        ok = SDL_ReadIO(io, a->scratch, sizeof(Game)) == sizeof(Game) && SDL_ReadIO(io, a->turn_start, sizeof(Game)) == sizeof(Game);
        if (ok) memcpy(a->game, a->scratch, sizeof(Game));
    }
    SDL_CloseIO(io);
    return ok;
}

/* --- Setting up ---------------------------------------------------------------- */

uint32_t app_fresh_seed(void) {
    uint64_t t = SDL_GetPerformanceCounter() ^ SDL_GetTicksNS();
    uint32_t s = (uint32_t)(t ^ (t >> 32));
    return s ? s : 1;
}

static void start(App *a) {
    a->undo_count = 0;
    a->selected = -1;
    app_command(a, -1);
    a->market_open = -1;
    a->show_report = a->show_menu = false;
    a->show_events = a->game->event_count > 0;
    a->person = -1;
    a->house = -1;
    a->post_for = -1;
    a->clan = -1;
    a->show_weave = false;
    a->cancel_ask = -1;
    a->opening = OPENING_NONE;
    a->float_count = 0;
    a->last_card = a->game->event_count ? a->game->events[0].id : -1;
    a->toast[0] = 0;
    a->running = false;
    memcpy(a->turn_start, a->game, sizeof(Game));
    mapview_center_on(&a->map, &a->game->world, a->game->factions[a->game->player].capital);
    app_refresh(a);
    a->dirty = true;
}

void app_new_campaign(App *a, uint32_t seed, int campaign) {
    game_new_campaign(a->game, seed, campaign);
    start(a);
}

void app_new_game(App *a, uint32_t seed) {
    app_new_campaign(a, seed, CAMPAIGN_HOUSE);
    /* A new campaign opens on the choice of side; a house shows its family, then the introduction. */
    a->opening = OPENING_SIDE;
}

/* Debug: a few seasons of a small colony, to look at the screens. */
static void demo(App *a) {
    Game *g = a->game;
    int me = g->player;
    static const int ORDER[] = {B_HYDROPONICS, B_PURIFIER, B_HABITAT, B_MINE, B_DEPOT, B_SMELTER};
    for (size_t k = 0; k < sizeof ORDER / sizeof ORDER[0]; k++) {
        int best = -1, best_d = 1 << 30;
        for (int i = 0; i < world_size(&g->world); i++) {
            if (can_build(g, i, ORDER[k], me)) continue;
            int d = hex_distance_i(i, player(g)->capital, g->world.width);
            if (d < best_d) best = i, best_d = d;
        }
        if (best >= 0) do_build(g, best, ORDER[k], me);
    }
    MarketOrder o = player(g)->orders[RES_ORE];
    o.sell = default_side(&g->market, RES_ORE, false);
    do_set_order(g, RES_ORE, o, me);
    for (int t = 0; t < 3; t++) end_turn(g);
    /* Work under way, to show: a generator going up and a road being laid near the seat. */
    int jobs[3] = {B_GENERATOR, B_BARRACKS, -1};
    for (int k = 0; k < 3; k++) {
        int best = -1, best_d = 1 << 30;
        for (int i = 0; i < world_size(&g->world); i++) {
            if (jobs[k] >= 0 ? can_build(g, i, jobs[k], me) != NULL : can_build_road(g, i, me) != NULL) continue;
            int d = hex_distance_i(i, player(g)->capital, g->world.width);
            if (d < best_d) best = i, best_d = d;
        }
        if (best >= 0 && jobs[k] >= 0) do_build(g, best, jobs[k], me);
        else if (best >= 0) do_build_road(g, best, me);
    }
    for (int k = 0; k < 2; k++) spawn_unit(g, me, UNIT_TROOP, player(g)->capital);
    start(a);
}

/* Debug: lets the family live some years, answering each card with the first choice the house can afford. */
static void live_years(App *a, int years) {
    Game *g = a->game;
    /* Playing the Weave, a turn is already a year. */
    for (int end = g->turn + years * 4; g->turn < end && !g->over;) {
        while (g->event_count) {
            int pick = 0;
            while (pick < g->events[0].choice_count - 1 && choice_blocked(g, pick)) pick++;
            if (resolve_event(g, pick)) g->event_count = 0;
        }
        end_turn(g);
    }
    start(a);
}

/* Debug: N days pass, cards answered as live_years does. */
static void live_days(App *a, int days) {
    Game *g = a->game;
    for (int k = 0; k < days && !g->over; k++) {
        while (g->event_count) {
            int pick = 0;
            while (pick < g->events[0].choice_count - 1 && choice_blocked(g, pick)) pick++;
            if (resolve_event(g, pick)) g->event_count = 0;
        }
        advance_day(g);
    }
    start(a);
}

void app_focus(App *a, int index) {
    mapview_center_on(&a->map, &a->game->world, index);
    mapview_pan(&a->map, &a->game->world, 0, -a->height * 0.2f);
}

/* Slides the map so a hex isn't hidden under the sheet that opens for it. */
static void keep_above_sheet(App *a, int index) {
    float x, y;
    mapview_screen_of(&a->map, &a->game->world, index, a->width, a->height, &x, &y);
    float limit = a->height * 0.4f;
    if (y > limit) mapview_pan(&a->map, &a->game->world, 0, limit * 0.75f - y);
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

/* --- Web debugging: what tests in a browser can see ---------------------------------- */

#ifdef SDL_PLATFORM_EMSCRIPTEN
static App *the_app;

/* The buttons on screen as JSON, in CSS pixels: [action, arg, enabled, x, y, w, h]. */
EMSCRIPTEN_KEEPALIVE const char *inh_buttons(void) {
    static char out[32768];
    App *a = the_app;
    float d = a->density > 0 ? a->density : 1;
    int n = snprintf(out, sizeof out, "[");
    for (int k = 0; k < a->ui.last_button_count && n < (int)sizeof out - 96; k++) {
        const UiButton *b = &a->ui.last_buttons[k];
        Clay_ElementData e = Clay_GetElementData(b->id);
        if (!e.found) continue;
        n += snprintf(out + n, sizeof out - n, "%s[%d,%d,%d,%.0f,%.0f,%.0f,%.0f]", n > 1 ? "," : "", b->action, b->arg, b->enabled,
                      e.boundingBox.x / d, e.boundingBox.y / d, e.boundingBox.width / d, e.boundingBox.height / d);
    }
    snprintf(out + n, sizeof out - n, "]");
    return out;
}

static float sheet_scroll(void) {
    static const char *SHEETS[] = {"Sheet", "Industry", "Market", "Report", "MenuSheet", "Family", "Person", "Event", "Over", "Houses", "House", "Setup", "Intro", "UnitSheet"};
    for (int k = 0; k < (int)(sizeof SHEETS / sizeof SHEETS[0]); k++) {
        Clay_ScrollContainerData d = Clay_GetScrollContainerData(Clay_GetElementId((Clay_String){.length = (int32_t)strlen(SHEETS[k]), .chars = SHEETS[k]}));
        if (d.found) return d.scrollPosition->y;
    }
    return 0;
}

/* The game in a few numbers, as JSON. */
EMSCRIPTEN_KEEPALIVE const char *inh_state(void) {
    static char out[1024];
    App *a = the_app;
    const Game *g = a->game;
    int buildings = 0;
    for (int i = 0; i < world_size(&g->world); i++) buildings += g->world.tiles[i].owner == g->player && g->world.tiles[i].building;
    int wars = 0, score = 0;
    for (int w = 0; w < WAR_MAX; w++)
        if (g->wars[w].on && in_war(&g->wars[w], g->player)) wars++, score = score_for(&g->wars[w], g->player);
    int fled, absorbed, pacts, total;
    answered(g, &fled, &absorbed, &pacts, &total);
    snprintf(out, sizeof out,
             "{\"day\":%d,\"running\":%d,\"speed\":%d,\"turn\":%d,\"credits\":%d,\"population\":%d,\"buildings\":%d,\"selected\":%d,\"tab\":%d,\"report\":%d,\"undo\":%d,"
             "\"seed\":%u,\"loaded\":%d,\"down\":%d,\"scroll\":%.0f,\"events\":%d,\"showing_events\":%d,\"person\":%d,\"over\":%d,"
             "\"people\":%d,\"head\":%d,\"house\":%d,\"influence\":%d,\"proposal\":%d,\"laws\":\"%d%d%d%d%d\",\"member\":%d,\"troops\":%d,\"target\":%d,\"training\":%d,\"wars\":%d,\"score\":%d,\"opening\":%d,\"offers\":%d,\"contracts\":%d,\"offer_id\":%d,\"sound\":%d,\"vibration\":%d,\"campaign\":%d,\"answered\":%d,\"forest\":%d,\"threat\":%d,\"outcome\":%d,\"unit\":%d,\"unit_to\":%d,\"toast\":\"%.80s\"}",
             g->day, a->running, a->speed + 1, g->turn, player_c(g)->credits, player_c(g)->population, buildings, a->selected, a->tab, a->show_report, a->undo_count,
             g->world.seed, a->loaded, a->down, sheet_scroll(), g->event_count, a->show_events, a->person, g->over, g->people_count,
             player_c(g)->head, a->house, player_c(g)->influence, g->proposal_law, g->laws[0], g->laws[1], g->laws[2], g->laws[3], g->laws[4],
             player_c(g)->member, units_of(g, g->player, -1), player_c(g)->army.target, training_of(g, g->player, -1), wars, score, a->opening, g->offer_count, g->contract_count, g->offer_count ? g->offers[0].id : -1, feel_settings.sound, feel_settings.vibration, g->campaign, fled + absorbed + pacts, forest_count(g), g->play.threat_house, g->play.outcome, a->unit, a->unit >= 0 ? g->units[a->unit].to : -1, a->toast);
    return out;
}
#endif

/* --- SDL callbacks ----------------------------------------------------------------- */

SDL_AppResult SDL_AppInit(void **state, int argc, char *argv[]) {
    SDL_SetAppMetadata("Inheritors", "0.2", "io.github.johanbaskovec.inheritors");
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
#ifdef SDL_PLATFORM_EMSCRIPTEN
    the_app = a;
#endif
    a->game = SDL_calloc(1, sizeof(Game));
    a->scratch = SDL_calloc(1, sizeof(Game));
    a->turn_start = SDL_calloc(1, sizeof(Game));
    a->before = SDL_calloc(1, sizeof(Game));
    a->fc = SDL_calloc(1, sizeof(Forecast));
    a->routes = SDL_calloc(1, sizeof(Routes));
    if (!a->game || !a->scratch || !a->turn_start || !a->fc || !a->before || !a->routes) return SDL_APP_FAILURE;

    // On the web the shell's CSS sizes the canvas to the page; SDL follows it.
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef SDL_PLATFORM_EMSCRIPTEN
    /* Ask for GL now: if the renderer has to recreate the window, SDL leaves an
       inline 1px size on the canvas and stops following the CSS. */
    flags |= SDL_WINDOW_OPENGL;
#endif
    int win_w = 1024, win_h = 720;
    for (int k = 1; k + 1 < argc; k++)
        if (SDL_strcmp(argv[k], "--size") == 0) sscanf(argv[k + 1], "%dx%d", &win_w, &win_h);
    if (!SDL_CreateWindowAndRenderer("Inheritors", win_w, win_h, flags, &a->window, &a->renderer)) {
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
    bool want_aim = false, want_gun = false, want_survey = false;
    int select = -1, tab = TAB_WORLD, market = -1, person = -1, house = -1, war = -1, occupy = 0, deal = -1, kill = -1, years = 0, event_def = -1, event_subject = -1, choose = -1, post = -1, clan = -1, mystery = 0, ending = 0;
    bool want_robot = false, want_contracts = false;
    int opening = 0, burst = -1, side = 0, days = 0, speed = 0, unit = -1, unit_to = -1, unit_days = 0;
    bool want_demo = false, want_report = false, want_menu = false, want_court = false, want_weave = false, want_commune = false;
    for (int k = 1; k < argc; k++) {
        const char *next = k + 1 < argc ? argv[k + 1] : "";
        if (SDL_strcmp(argv[k], "--seed") == 0) seed = (uint32_t)SDL_strtoul(next, NULL, 10);
        else if (SDL_strcmp(argv[k], "--select") == 0) select = SDL_strcmp(next, "capital") == 0 ? -2 : SDL_strcmp(next, "barracks") == 0 ? -3 : SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--tab") == 0) tab = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--market") == 0) market = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--screenshot") == 0) a->screenshot = next;
        else if (SDL_strcmp(argv[k], "--demo") == 0) want_demo = true;
        else if (SDL_strcmp(argv[k], "--report") == 0) want_report = true;
        else if (SDL_strcmp(argv[k], "--menu") == 0) want_menu = true;
        else if (SDL_strcmp(argv[k], "--nosave") == 0) no_save = true;
        else if (SDL_strcmp(argv[k], "--choose") == 0) choose = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--person") == 0) person = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--house") == 0) house = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--kill") == 0) kill = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--unit") == 0) {
            /* I, I:H or I:H:D: command your unit I, send it to hex H, let D days pass. */
            unit = SDL_atoi(next);
            const char *c = SDL_strchr(next, ':');
            if (c) unit_to = SDL_atoi(c + 1), c = SDL_strchr(c + 1, ':');
            if (c) unit_days = SDL_atoi(c + 1);
        }
        else if (SDL_strcmp(argv[k], "--war") == 0) war = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--occupy") == 0) occupy = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--aim") == 0) want_aim = true;
        else if (SDL_strcmp(argv[k], "--survey") == 0) want_survey = true;
        else if (SDL_strcmp(argv[k], "--gun") == 0) want_gun = true;
        else if (SDL_strcmp(argv[k], "--deal") == 0) deal = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--court") == 0) want_court = true;
        else if (SDL_strcmp(argv[k], "--clan") == 0) clan = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--weave") == 0) want_weave = true;
        else if (SDL_strcmp(argv[k], "--contracts") == 0) want_contracts = true;
        else if (SDL_strcmp(argv[k], "--opening") == 0) opening = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--burst") == 0) burst = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--side") == 0) side = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--commune") == 0) want_commune = true;
        else if (SDL_strcmp(argv[k], "--robot") == 0) want_robot = true;
        else if (SDL_strcmp(argv[k], "--mystery") == 0) mystery = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--ending") == 0) ending = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--post") == 0) post = SDL_strcmp(next, "seeker") == 0 ? -2 : SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--years") == 0) years = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--days") == 0) days = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--speed") == 0) speed = SDL_atoi(next);
        else if (SDL_strcmp(argv[k], "--event") == 0) sscanf(next, "%d:%d", &event_def, &event_subject);
    }
    /* Looking at a set scene: the real save is neither read nor written. */
    if (seed || want_demo || years || days || a->screenshot) no_save = true;

    app_new_game(a, seed ? seed : app_fresh_seed());
    if (no_save) a->opening = OPENING_NONE;
    if (side == 1) app_new_campaign(a, a->game->world.seed, CAMPAIGN_WEAVE);
#ifdef SDL_PLATFORM_EMSCRIPTEN
    /* The save lives in IndexedDB: read it in before the first move. */
    if (!no_save) {
        EM_ASM(FS.mkdir('/save'); FS.mount(IDBFS, {}, '/save');
               FS.syncfs(true, function(err) { if (err) console.warn("save load", err); Module.inhSaveReady = 1; }););
    } else {
        a->loaded = true;
    }
#else
    if (!no_save && load(a)) start(a);
    if (!no_save) load_settings();
    a->loaded = true;
#endif
    if (want_demo) demo(a);
    if (years > 0) live_years(a, years);
    if (days > 0) live_days(a, days);
    if (war > 0 && war < a->game->faction_count) {
        /* Leave the federation, raise soldiers, see the enemy's seat and declare war, to look at a war. */
        Game *g = a->game;
        do_leave_federation(g);
        int n = player(g)->population - 1 < 20 ? player(g)->population - 1 : 20;
        for (int k = 0; k < n; k++)
            if (spawn_unit(g, g->player, UNIT_TROOP, player(g)->capital) >= 0) player(g)->population--;
        for (int i = 0; i < world_size(&g->world); i++)
            if (hex_distance_i(i, g->factions[war].capital, g->world.width) <= 2) g->world.tiles[i].explored |= (uint8_t)(1u << g->player);
        do_declare_war(g, war);
        g->event_count = 0;
        /* With --occupy N: your side occupies their N holdings nearest your seat; a soldier of yours stands on the first, under command. */
        for (int k = 0; k < occupy; k++) {
            int best = -1, bd = 1 << 30;
            for (int i = 0; i < world_size(&g->world); i++) {
                const Tile *t = &g->world.tiles[i];
                int d = hex_distance_i(i, player(g)->capital, g->world.width);
                if (t->owner == war && t->building && !t->held && !seat_like(g, i) && d < bd) bd = d, best = i;
            }
            if (best < 0) break;
            occupy_holding(g, g->player, best);
            g->world.tiles[best].explored |= (uint8_t)(1u << g->player);
            if (k == 0) {
                int v = unit_at(g, best);
                if (v >= 0 && g->units[v].owner != g->player) kill_unit(g, v, -1);
                int u = unit_at(g, best) < 0 ? spawn_unit(g, g->player, UNIT_TROOP, best) : -1;
                if (u >= 0) {
                    g->units[u].at = (int16_t)best;
                    app_refresh(a);
                    app_command(a, u);
                    app_focus(a, best);
                }
            }
        }
    }
    if (deal > 0 && deal < a->game->faction_count) {
        /* House F proposes an alliance on a card. */
        a->game->event_count = 0;
        offer_card(a->game, deal, &(Offer){.kind = OFFER_ALLIANCE});
        start(a);
    }
    if (want_court) {
        /* A notable as minister of their best area, a family member as envoy to the first rival, another notable as a spy in the second. */
        Game *g = a->game;
        player(g)->credits += 500;
        int list[PEOPLE_MAX], n = seekers(g, list);
        if (n) {
            int s[SKILL_COUNT], best = 0;
            effective_skills(&g->people[list[0]], s);
            for (int k = 1; k < SKILL_COUNT; k++)
                if (s[k] > s[best]) best = k;
            do_appoint(g, list[0], (Post){POST_MINISTER, (int16_t)best});
        }
        int fam[PEOPLE_MAX], nf = free_family(g, g->player, fam);
        if (nf && g->faction_count > 1) do_appoint(g, fam[0], (Post){POST_ENVOY, 1});
        n = seekers(g, list);
        if (n && g->faction_count > 2) do_appoint(g, list[0], (Post){POST_SPY, 2});
        start(a);
    }
    if (kill >= 0 && kill < a->game->people_count && alive(&a->game->people[kill])) {
        a->game->people[kill].died = a->game->day;
        handle_death(a->game, kill, NULL);
        start(a);
    }
    if (want_commune) {
        /* The head hears the Weave, and communes with it. */
        Game *g = a->game;
        if (player(g)->head >= 0) g->people[player(g)->head].traits |= 1u << TR_TOUCHED;
        g->weave.communed_day = NEVER_DAY;
        g->event_count = 0;
        do_commune(g);
        start(a);
    }
    if (want_robot) {
        /* The head dies and comes back in a robot body that keeps the house. */
        Game *g = a->game;
        int h = player(g)->head;
        player(g)->credits += robot_cost(g);
        g->world.tiles[player(g)->capital].stock[RES_PARTS] += ROBOT_PARTS + 8;
        g->people[h].died = g->day;
        g->event_count = 0;
        handle_death(g, h, NULL);
        resolve_event(g, 2);
        start(a);
    }
    if (mystery >= 1 && mystery <= 4) {
        /* The mystery jumps to a chapter, its card waiting; from the heart on, the heart is found. */
        Game *g = a->game;
        g->event_count = 0;
        g->mystery.chapter = (int8_t)(mystery - 1);
        g->mystery.since = g->day - MYSTERY_HEART_DAY;
        if (mystery >= 3) g->mystery.heart_from = 0;
        if (mystery == 2) g->weave.communed_day = g->day;
        if (mystery == 4) {
            g->mystery.heart = -1;
            g->mystery.chapter = 2;
            mystery_season(g, NULL);
            g->event_count = 0;
            g->mystery.since = g->day - MYSTERY_HEART_DAY;
        }
        mystery_season(g, NULL);
        start(a);
    }
    if (ending >= 1 && ending < ENDING_COUNT) {
        Game *g = a->game;
        g->event_count = 0;
        g->mystery.heart_from = 0;
        g->mystery.chapter = 2;
        g->mystery.since = g->day - MYSTERY_HEART_DAY;
        mystery_season(g, NULL);
        g->event_count = 0;
        apply_ending(g, ending);
        start(a);
    }
    if (event_def > EV_FATE && event_def < EV_COUNT) {
        queue_event(a->game, event_def, event_subject);
        start(a);
    }
    if (choose >= 0 && a->game->event_count) {
        resolve_event(a->game, choose);
        start(a);
    }
    if (select == -2) select = player(a->game)->capital;
    for (int i = 0; select == -3 && i < world_size(&a->game->world); i++)
        if (a->game->world.tiles[i].building == B_BARRACKS && a->game->world.tiles[i].owner == a->game->player) select = i;
    if (select >= 0 && select < world_size(&a->game->world)) {
        a->selected = select;
        app_focus(a, select);
        if (want_survey) app_press(a, A_SURVEY, 0);
    }
    a->tab = tab >= 0 && tab < TAB_COUNT ? tab : TAB_WORLD;
    a->market_open = market;
    a->show_report = want_report && (weave_campaign(a->game) ? a->game->play.has_log : a->game->has_report);
    a->show_menu = want_menu;
    a->person = person >= 0 && person < a->game->people_count ? person : -1;
    a->house = house > 0 && house < a->game->faction_count ? house : -1;
    if (post == -2) {
        int list[PEOPLE_MAX];
        post = seekers(a->game, list) ? list[0] : -1;
    }
    a->post_for = post >= 0 && post < a->game->people_count ? post : -1;
    /* Debug: a clan's card, its village seen. */
    if (clan_alive(a->game, clan)) {
        Game *g = a->game;
        for (int i = 0; i < world_size(&g->world); i++)
            if (hex_distance_i(i, g->clans[clan].village, g->world.width) <= 1) g->world.tiles[i].explored |= (uint8_t)(1u << g->player);
        a->clan = clan;
    }
    a->show_weave = want_weave;
    if (unit >= 0) {
        /* Debug: your unit I (counting yours only) under command, sent to a hex, some days on. */
        Game *g = a->game;
        int u = -1;
        for (int k = 0, n = 0; k < g->unit_count && u < 0; k++)
            if (g->units[k].used && g->units[k].owner == g->player && n++ == unit) u = k;
        if (u >= 0 && unit_to >= 0) {
            const char *e = do_order(g, u, unit_to);
            if (e) SDL_Log("--unit: %s", e);
        }
        for (int d = 0; d < unit_days && !g->over; d++) {
            advance_day(g);
            g->event_count = 0;
        }
        /* Units fall and the list closes up: find yours again. */
        u = -1;
        for (int k = 0, n = 0; k < g->unit_count && u < 0; k++)
            if (g->units[k].used && g->units[k].owner == g->player && n++ == unit) u = k;
        app_refresh(a);
        app_command(a, u);
        if (a->unit >= 0) app_focus(a, g->units[a->unit].at);
    }
    if (want_gun && a->unit >= 0) {
        /* Debug (with a unit under command): a gun of yours beside it, under command with it. */
        Game *g = a->game;
        int v = spawn_unit(g, g->player, UNIT_GUN, g->units[a->unit].at);
        if (v >= 0) a->picked[v] = 1;
        app_refresh(a);
    }
    if (want_aim && a->unit >= 0 && war >= 0) {
        /* Debug (with --war F and a unit under command): a dug-in soldier of theirs beside yours, the attack's odds shown. */
        Game *g = a->game;
        int at = g->units[a->unit].at, nb[6], n = hex_neighbors(at, g->world.width, g->world.height, nb);
        for (int k = 0; k < n && a->aim < 0; k++) {
            if (unit_at(g, nb[k]) >= 0 || clan_at(g, nb[k]) >= 0) continue;
            int v = spawn_unit(g, war, UNIT_TROOP, nb[k]);
            if (v < 0) break;
            g->units[v].at = (int16_t)nb[k], g->units[v].still = FORTIFY_DAYS;
            app_refresh(a);
            a->aim = nb[k];
        }
    }
    if (want_contracts) {
        /* Seasons pass until a house offers a contract; you take it, and another offer waits. */
        Game *g = a->game;
        for (int t = 0; t < 40 && !g->contract_count; t++) {
            end_turn(g);
            g->event_count = 0;
            if (g->offer_count) accept_offer(g, g->offers[0].id);
        }
        for (int t = 0; t < 40 && !g->offer_count; t++) {
            end_turn(g);
            g->event_count = 0;
        }
        start(a);
        a->tab = TAB_MARKET;
    }
    if (burst >= 0 && burst <= FX_PULSE) {
        /* An effect at your seat, a quarter of a second in, with credits rising. */
        int cap = player(a->game)->capital;
        mapview_burst(&a->map, cap, burst, 0);
        a->map.fx[a->map.fx_count - 1].start -= 250;
        app_float(a, cap, "+50\xc2\xa2", COLOR_AMBER);
        a->floats[a->float_count - 1].start -= 300;
    }
    if (opening >= OPENING_SETUP && opening <= OPENING_WEAVE_INTRO) a->opening = opening;
    /* Debug: the clock running at speed N (1 to 5). */
    if (speed > 0) {
        app_set_speed(a, speed - 1);
        app_set_running(a, true);
    }
    if (a->person >= 0 || a->house >= 0 || a->post_for >= 0 || a->clan >= 0 || a->show_weave || a->show_report || tab != TAB_WORLD || select >= 0) a->show_events = false;
    a->last_ticks = SDL_GetTicks();
    return SDL_APP_CONTINUE;
}

static int finger_slot(App *a, SDL_FingerID id) {
    for (int k = 0; k < a->fingers; k++)
        if (a->finger_id[k] == id) return k;
    return -1;
}

/* Keeps frames coming for a while: scrolling glides on after a fling. */
static void animate(App *a, Uint64 ms) {
    Uint64 until = SDL_GetTicks() + ms;
    if (until > a->animate_until) a->animate_until = until;
    a->dirty = true;
}

static bool back(App *a) {
    if (a->toast[0]) a->toast[0] = 0;
    else if (a->show_menu) a->show_menu = false;
    else if (a->show_report) a->show_report = false;
    else if (a->show_events && a->game->event_count) a->show_events = false;
    else if (a->post_for >= 0) a->post_for = -1;
    else if (a->person >= 0) a->person = -1;
    else if (a->house >= 0) a->house = -1;
    else if (a->clan >= 0) a->clan = -1;
    else if (a->show_weave) a->show_weave = false;
    else if (a->tab != TAB_WORLD) a->tab = TAB_WORLD;
    else if (a->unit >= 0) app_command(a, -1);
    else if (a->selected >= 0) a->selected = -1;
    else return false;
    a->dirty = true;
    return true;
}

/* The button pressed when the pointer went down, by what it does. */
static int pressed_action = A_NONE, pressed_arg;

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
    case SDL_EVENT_RENDER_TARGETS_RESET:
    case SDL_EVENT_RENDER_DEVICE_RESET:
        portrait_forget();
        a->dirty = true;
        break;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_USER:
        a->dirty = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (e->button.button != SDL_BUTTON_LEFT) break;
        /* Browsers let audio start only from a gesture. */
        sfx_unlock();
        Clay_SetPointerState((Clay_Vector2){e->button.x, e->button.y}, true);
        a->down = true;
        a->dragged = false;
        a->on_ui = ui_pointer_on_panel(&a->ui);
        const UiButton *b = a->on_ui ? ui_button_under_pointer(&a->ui) : NULL;
        pressed_action = b && b->enabled ? b->action : A_NONE;
        pressed_arg = b ? b->arg : 0;
        a->down_x = a->last_x = e->button.x;
        a->down_y = a->last_y = e->button.y;
        a->dirty = true;
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
        Clay_SetPointerState((Clay_Vector2){e->motion.x, e->motion.y}, a->down);
        if (a->down && a->fingers < 2) {
            if (SDL_fabsf(e->motion.x - a->down_x) > tap_slop || SDL_fabsf(e->motion.y - a->down_y) > tap_slop) a->dragged = true;
            if (a->dragged && !a->on_ui) mapview_pan(&a->map, &a->game->world, e->motion.x - a->last_x, e->motion.y - a->last_y);
        }
        a->last_x = e->motion.x;
        a->last_y = e->motion.y;
        a->dirty = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (e->button.button != SDL_BUTTON_LEFT || !a->down) break;
        Clay_SetPointerState((Clay_Vector2){e->button.x, e->button.y}, false);
        a->down = false;
        if (a->on_ui) {
            const UiButton *b = ui_button_under_pointer(&a->ui);
            if (!a->dragged && pressed_action != A_NONE && b && b->enabled && b->action == pressed_action && b->arg == pressed_arg)
                app_press(a, b->action, b->arg);
            /* A fling keeps scrolling for a moment. */
            if (a->dragged) animate(a, 1500);
        } else if (!a->dragged) {
            int tile = mapview_pick(&a->map, &a->game->world, e->button.x, e->button.y, a->width, a->height);
            a->toast[0] = 0;
            if (app_map_tap(a, tile)) {
                /* Units under command were sent, or taken command of. */
            } else {
                if (tile >= 0 && tile != a->selected) sfx_play(SND_TAP, 0);
                a->selected = tile == a->selected ? -1 : tile;
                if (a->selected >= 0) {
                    keep_above_sheet(a, a->selected);
                    a->tab = TAB_WORLD;
                    a->show_report = a->show_menu = false;
                }
            }
        }
        pressed_action = A_NONE;
        a->dirty = true;
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        float x = e->wheel.mouse_x, y = e->wheel.mouse_y;
        Clay_SetPointerState((Clay_Vector2){x, y}, a->down);
        if (ui_pointer_on_panel(&a->ui)) {
            a->scroll_dy += e->wheel.y * 5 * a->ui.scale; /* Clay scrolls ten pixels per unit */
            animate(a, 300);
        } else {
            mapview_zoom_at(&a->map, &a->game->world, SDL_expf(e->wheel.y * 0.15f), x, y, a->width, a->height);
        }
        a->dirty = true;
        break;
    }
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
                mapview_zoom_at(&a->map, &a->game->world, after / before, (np.x + q.x) / 2, (np.y + q.y) / 2, a->width, a->height);
                mapview_pan(&a->map, &a->game->world, (np.x - p.x) / 2, (np.y - p.y) / 2);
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
            if (!back(a)) return SDL_APP_SUCCESS;
        } else if (e->key.key == SDLK_Z && (e->key.mod & SDL_KMOD_CTRL)) {
            app_press(a, A_UNDO, 0);
            a->dirty = true;
        } else if (e->key.key == SDLK_SPACE) {
            /* The clock, as in other strategy games: space stops and starts it, 1 to 5 or + and - set its speed. */
            app_press(a, A_PLAY, 0);
            a->dirty = true;
        } else if (e->key.key >= SDLK_1 && e->key.key < SDLK_1 + SPEED_COUNT) {
            app_press(a, A_SPEED, (int)(e->key.key - SDLK_1));
            a->dirty = true;
        } else if (e->key.key == SDLK_EQUALS || e->key.key == SDLK_PLUS || e->key.key == SDLK_KP_PLUS) {
            app_press(a, A_SPEED, a->speed + 1);
            a->dirty = true;
        } else if (e->key.key == SDLK_MINUS || e->key.key == SDLK_KP_MINUS) {
            app_press(a, A_SPEED, a->speed - 1);
            a->dirty = true;
        }
        break;
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        /* Time doesn't pass while the game is put away. */
        app_set_running(a, false);
        app_save(a);
        break;
    default:
        break;
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *state) {
    App *a = state;
    Uint64 now = SDL_GetTicks();
#ifdef SDL_PLATFORM_EMSCRIPTEN
    if (!a->loaded && EM_ASM_INT(return Module.inhSaveReady | 0)) {
        if (load(a)) start(a);
        load_settings();
        a->loaded = true;
        a->dirty = true;
    }
#endif
    /* The days due pass; while the clock runs, wake for the next one. */
    if (app_clock(a, now)) a->dirty = true;
    app_clock_wake(a, now);
    /* Effects on the map and rising numbers keep the frames coming. */
    Uint64 busy = mapview_busy_until(&a->map);
    for (int k = 0; k < a->float_count; k++) busy = SDL_max(busy, a->floats[k].start + 1400);
    bool animating = now < a->animate_until || now < busy;
    if (!a->dirty && !animating) return SDL_APP_CONTINUE;
    a->dirty = false;
    float dt = (float)(now - a->last_ticks) / 1000.0f;
    if (dt > 0.1f) dt = 0.1f;
    a->last_ticks = now;
    /* Drags over the UI scroll it; the wheel adds to that. */
    Clay_UpdateScrollContainers(a->on_ui && a->down, (Clay_Vector2){0, a->scroll_dy}, dt);
    a->scroll_dy = 0;

    SDL_FColor bg = RGB(COLOR_BG);
    SDL_SetRenderDrawColorFloat(a->renderer, bg.r, bg.g, bg.b, 1);
    SDL_RenderClear(a->renderer);
    mapview_draw(&a->map, a->renderer, a->game, a->visible, &a->fc->p, a->selected, a->routes, a->picked, a->width, a->height);
    app_layout(a);
    Clay_RenderCommandArray cmds = ui_end(&a->ui);
    if (a->screenshot) {
        /* Lay out again so text measurement and hover settle, then save. */
        app_layout(a);
        cmds = ui_end(&a->ui);
        SDL_RenderClear(a->renderer);
        mapview_draw(&a->map, a->renderer, a->game, a->visible, &a->fc->p, a->selected, a->routes, a->picked, a->width, a->height);
        ui_draw(&a->ui, cmds);
        SDL_Surface *shot = SDL_RenderReadPixels(a->renderer, NULL);
        if (shot) {
            SDL_SavePNG(shot, a->screenshot);
            SDL_DestroySurface(shot);
        }
        return SDL_APP_SUCCESS;
    }
    ui_draw(&a->ui, cmds);
    SDL_RenderPresent(a->renderer);
    /* While something moves, wake again for the next frame. */
    if (SDL_GetTicks() < a->animate_until) {
        SDL_Event wake = {.type = SDL_EVENT_USER};
        SDL_PushEvent(&wake);
    }
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *state, SDL_AppResult result) {
    App *a = state;
    if (!a) return;
    mapview_free(&a->map);
    sfx_quit();
    portrait_forget();
    ui_free(&a->ui);
    for (int k = 0; k < UNDO_MAX; k++) SDL_free(a->undo[k]);
    SDL_free(a->game);
    SDL_free(a->scratch);
    SDL_free(a->turn_start);
    SDL_free(a->fc);
    SDL_free(a);
}
