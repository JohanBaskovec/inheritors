/* What the player sees and taps: the top bar, the hex panel, the Industry
 * and Market tabs and the season report. Laid out with Clay every frame
 * from the game as it stands. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "hex.h"
#include "sfx.h"
#include "util.h"
#include "theme.h"

#define MINUS "\xe2\x88\x92"
#define DOT " \xc2\xb7 "
#define ARROW " \xe2\x86\x92 "

#define COLOR_GOOD 0x6fcf7f
#define COLOR_BAD 0xff6b6b

static Clay_Color cc(unsigned hex, float alpha) {
    return (Clay_Color){(float)(hex >> 16 & 0xff), (float)(hex >> 8 & 0xff), (float)(hex & 0xff), alpha * 255};
}

static void text(Ui *ui, Clay_String s, int font, unsigned color) {
    CLAY_TEXT(s, CLAY_TEXT_CONFIG({.fontId = (uint16_t)font, .textColor = cc(color, 1)}));
}

/* Text that never wraps. */
static void chip(Ui *ui, Clay_String s, int font, unsigned color) {
    CLAY_TEXT(s, CLAY_TEXT_CONFIG({.fontId = (uint16_t)font, .textColor = cc(color, 1), .wrapMode = CLAY_TEXT_WRAP_NONE}));
}

/* A signed number with a real minus sign. */
static const char *signed_num(Ui *ui, int n) {
    Clay_String s = n < 0 ? ui_str(ui, MINUS "%d", -n) : ui_str(ui, "+%d", n);
    return s.chars;
}

enum { BTN_NORMAL, BTN_PRIMARY, BTN_DANGER, BTN_QUIET };

static void button(App *a, Clay_String label, int action, int arg, bool enabled, int style) {
    Ui *ui = &a->ui;
    float s = ui->scale;
    /* Tighter on a phone. */
    uint16_t pad = ui_px(ui, a->width < 560 * s ? 10 : 14);
    Clay_ElementId id = ui_add_button(ui, action, arg, enabled);
    unsigned bg = style == BTN_PRIMARY ? COLOR_AMBER : style == BTN_DANGER ? 0x3a1d20 : COLOR_BUTTON;
    unsigned fg = style == BTN_PRIMARY ? 0x1a1206 : style == BTN_DANGER ? 0xffb4b4 : COLOR_TEXT;
    bool hover = enabled && Clay_PointerOver(id);
    float alpha = enabled ? 1 : 0.45f;
    CLAY({.id = id,
          .layout = {.sizing = {.width = CLAY_SIZING_FIT(44 * s, 4000 * s), .height = CLAY_SIZING_FIT(40 * s, 400 * s)},
                     .padding = {pad, pad, ui_px(ui, 8), ui_px(ui, 8)},
                     .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = cc(hover && style != BTN_PRIMARY ? COLOR_BUTTON_HOVER : bg, alpha * (style == BTN_QUIET ? 0 : 1)),
          .cornerRadius = CLAY_CORNER_RADIUS(8 * s),
          .border = {.color = cc(style == BTN_PRIMARY ? COLOR_AMBER : COLOR_PANEL_EDGE, alpha), .width = {1, 1, 1, 1, 0}}}) {
        CLAY_TEXT(label, CLAY_TEXT_CONFIG({.fontId = style == BTN_PRIMARY ? FONT_BOLD : FONT_BODY, .textColor = cc(fg, alpha)}));
    }
}

static void gap(Ui *ui, float points) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(1), CLAY_SIZING_FIXED(ui_px(ui, points))}}}) {}
}

/* "14 March, year 3" */
static Clay_String date_str(Ui *ui, int day) {
    char b[48];
    date_text(day, b, sizeof b);
    return ui_str(ui, "%s", b);
}

/* "40 days", "6 months", "2 years" */
static Clay_String span_str(Ui *ui, int days) {
    char b[32];
    span_text(days, b, sizeof b);
    return ui_str(ui, "%s", b);
}

/* "January to March, year 3" */
static Clay_String quarter_str(Ui *ui, int turn) {
    char b[64];
    quarter_text(turn, b, sizeof b);
    return ui_str(ui, "%s", b);
}

static void divider(Ui *ui) {
    CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1)}}, .backgroundColor = cc(COLOR_PANEL_EDGE, 1)}) {}
}

static void heading(Ui *ui, const char *s) {
    gap(ui, 4);
    text(ui, ui_str(ui, "%s", s), FONT_BOLD, COLOR_AMBER);
}

/* A label on the left and a value on the right. */
static void row2(Ui *ui, Clay_String left, Clay_String right, unsigned right_color) {
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8)}}) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, left, FONT_BODY, COLOR_TEXT); }
        text(ui, right, FONT_BODY, right_color);
    }
}

/* --- Amounts as words ----------------------------------------------------------- */

/* "2 power, 4 ore" from an amounts array; empty if none. */
static int amounts(char *out, size_t n, const int *am, bool skip_power) {
    out[0] = 0;
    int count = 0;
    for (int r = 0; r < RES_COUNT; r++) {
        if (!am[r] || (skip_power && r == RES_POWER)) continue;
        size_t len = strlen(out);
        snprintf(out + len, n - len, "%s%d %s", count ? ", " : "", am[r], RESOURCES[r].lower);
        count++;
    }
    return count;
}

/* --- The top bar ------------------------------------------------------------------ */

static void weave_top_bar(App *a, int top);

/* The top bar's buttons: the menu; undo while the clock is stopped, its speed while it runs; and the clock. */
static void clock_buttons(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    button(a, CLAY_STRING("Menu"), A_MENU, 0, true, BTN_QUIET);
    if (a->running) button(a, ui_str(ui, "%d\xc3\x97", a->speed + 1), A_SPEED, (a->speed + 1) % SPEED_COUNT, true, BTN_NORMAL);
    else button(a, CLAY_STRING("Undo"), A_UNDO, 0, a->undo_count > 0, BTN_NORMAL);
    if (g->over) button(a, weave_campaign(g) ? CLAY_STRING("The Weave is dead") : CLAY_STRING("Game over"), A_PLAY, 0, false, BTN_PRIMARY);
    else if (g->event_count) button(a, ui_str(ui, "Decide (%d)", g->event_count), A_PLAY, 0, true, BTN_PRIMARY);
    else if (a->running) button(a, CLAY_STRING("\xe2\x80\x96"), A_PLAY, 0, true, BTN_NORMAL); /* pause */
    else button(a, CLAY_STRING("\xe2\x96\xb6"), A_PLAY, 0, true, BTN_PRIMARY);              /* play */
}

/* Under the date: whether the clock runs. */
static Clay_String clock_state(App *a) {
    return a->running ? ui_str(&a->ui, "speed %d", a->speed + 1) : CLAY_STRING("stopped");
}

static void top_bar(App *a, int top) {
    if (weave_campaign(a->game)) {
        weave_top_bar(a, top);
        return;
    }
    Ui *ui = &a->ui;
    Game *g = a->game;
    Faction *me = player(g);
    Forecast *fc = a->fc;
    Clay_ElementId id = CLAY_ID("TopBar");
    ui_add_panel(ui, id);
    CLAY({.id = id,
          .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                     .layoutDirection = CLAY_TOP_TO_BOTTOM,
                     .padding = {ui_px(ui, 14), ui_px(ui, 14), (uint16_t)(top + ui_px(ui, 8)), ui_px(ui, 8)},
                     .childGap = ui_px(ui, 6)},
          .backgroundColor = cc(COLOR_PANEL, 0.97f)}) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                chip(ui, date_str(ui, g->day), FONT_TITLE, COLOR_AMBER);
                chip(ui, ui_str(ui, "%s" DOT "%s", g->world.planet, clock_state(a).chars), FONT_SMALL, COLOR_MUTED);
            }
            clock_buttons(a);
        }
        int homes = housing(g, g->player);
        int food = fc->stock_now[RES_FOOD], food_net = fc->net[RES_FOOD];
        int power = fc->power;
        /* Two rows of figures on a narrow screen, one on a wide one. */
        bool narrow = a->width < 560 * ui->scale;
        for (int line = 0; line < (narrow ? 2 : 1); line++)
            CLAY({.layout = {.childGap = ui_px(ui, 14), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
                if (line == 0) {
                    chip(ui, ui_str(ui, "%d credits", me->credits), FONT_BOLD, COLOR_AMBER);
                    CLAY({.layout = {.childGap = ui_px(ui, 4)}}) {
                        chip(ui, ui_str(ui, "%d/%d colonists", me->population, homes), FONT_BODY, me->population > homes ? COLOR_BAD : COLOR_TEXT);
                        chip(ui, ui_str(ui, "(%d free)", fc->idle), FONT_BODY, COLOR_GOOD);
                    }
                }
                if (line == 1 || !narrow) {
                    CLAY({.layout = {.childGap = ui_px(ui, 4)}}) {
                        chip(ui, ui_str(ui, "%d food", food), FONT_BODY, COLOR_TEXT);
                        chip(ui, ui_str(ui, "(%s)", signed_num(ui, food_net)), FONT_BODY, food_net < 0 ? COLOR_BAD : COLOR_GOOD);
                    }
                    chip(ui, ui_str(ui, "%d spare power", power), FONT_BODY, power > 0 ? COLOR_MUTED : 0xffcf7a);
                }
            }
        char goods[256];
        int stock[RES_COUNT];
        memcpy(stock, fc->stock_now, sizeof stock);
        stock[RES_FOOD] = 0;
        if (amounts(goods, sizeof goods, stock, true)) text(ui, ui_str(ui, "In store: %s", goods), FONT_SMALL, COLOR_MUTED);
    }
}

/* --- The bottom navigation --------------------------------------------------------- */

static void bottom_nav(App *a, int bottom) {
    Ui *ui = &a->ui;
    static const char *NAMES[TAB_COUNT] = {"World", "Industry", "Market", "Family", "Houses"};
    static const char *WEAVE_NAMES[WTAB_COUNT] = {"World", "Newcomers", "The Weave"};
    bool weave = weave_campaign(a->game);
    int count = weave ? WTAB_COUNT : TAB_COUNT;
    Clay_ElementId id = CLAY_ID("Nav");
    ui_add_panel(ui, id);
    CLAY({.id = id,
          .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .padding = {ui_px(ui, 6), ui_px(ui, 6), ui_px(ui, 4), (uint16_t)(bottom + ui_px(ui, 4))}},
          .backgroundColor = cc(COLOR_PANEL, 0.97f),
          .border = {.color = cc(COLOR_PANEL_EDGE, 1), .width = {0, 0, 1, 0, 0}}}) {
        for (int t = 0; t < count; t++) {
            Clay_ElementId bid = ui_add_button(ui, A_TAB, t, true);
            bool on = a->tab == t && !a->show_report;
            CLAY({.id = bid,
                  .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(ui_px(ui, 48))},
                             .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
                  .backgroundColor = cc(COLOR_BUTTON_HOVER, Clay_PointerOver(bid) ? 0.6f : 0),
                  .cornerRadius = CLAY_CORNER_RADIUS(8 * ui->scale)}) {
                text(ui, ui_str(ui, "%s", weave ? WEAVE_NAMES[t] : NAMES[t]), on ? FONT_BOLD : FONT_BODY, on ? (weave ? COLOR_TEAL : COLOR_AMBER) : COLOR_MUTED);
            }
        }
    }
}

/* --- A sheet: a rounded panel that scrolls ------------------------------------------- */

#define SHEET_BEGIN(a, name, max_h)                                                                                          \
    Clay_ElementId sheet_id__ = CLAY_ID(name);                                                                              \
    ui_add_panel(&(a)->ui, sheet_id__);                                                                                     \
    CLAY({.id = sheet_id__,                                                                                                  \
          .layout = {.sizing = {CLAY_SIZING_GROW(0, 600 * (a)->ui.scale), CLAY_SIZING_FIT(0, (max_h))},                     \
                     .layoutDirection = CLAY_TOP_TO_BOTTOM},                                                                \
          .backgroundColor = cc(COLOR_PANEL, 0.98f),                                                                         \
          .cornerRadius = CLAY_CORNER_RADIUS(14 * (a)->ui.scale),                                                            \
          .border = {.color = cc(COLOR_PANEL_EDGE, 1), .width = {1, 1, 1, 1, 0}},                                            \
          .clip = {.vertical = true, .childOffset = ui_scroll_of(&(a)->ui, sheet_id__)}})                                    \
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},                                                               \
                     .layoutDirection = CLAY_TOP_TO_BOTTOM,                                                                 \
                     .padding = CLAY_PADDING_ALL(ui_px(&(a)->ui, 16)),                                                       \
                     .childGap = ui_px(&(a)->ui, 8)}})

/* --- The hex panel ------------------------------------------------------------------- */

static const char *richness_word(int rich) { return rich == RICH_RICH ? "rich ground" : rich == RICH_POOR ? "poor ground" : "normal ground"; }

static const char *person_name(App *a, const Person *c);

static const char *plural(App *a, int n, const char *word);

/* Work under way on a hex: what it is and how far along. */
static const char *job_label(const Game *g, const Tile *t) {
    switch (tile_job(t)) {
    case JOB_BUILD: return "Being built";
    case JOB_UPGRADE: return t->tier + 1 < TIER_COUNT ? TIERS[t->tier + 1].name : "Upgrading";
    case JOB_ROAD: return "Road being laid";
    case JOB_RAIL: return "Rail being laid";
    case JOB_CLEAR: return "Being cleared";
    case JOB_BURN: return "Burning";
    default: (void)g; return NULL;
    }
}

static void job_progress(App *a, int i) {
    Ui *ui = &a->ui;
    const Tile *t = &a->game->world.tiles[i];
    const char *what = job_label(a->game, t);
    if (!what) return;
    int days = t->job_days ? t->job_days : 1, done = days - t->job_left;
    float share = done / (float)days;
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
        text(ui, ui_str(ui, "%s%s", what, tile_job(t) == JOB_UPGRADE ? " under way" : ""), FONT_BOLD, COLOR_AMBER);
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(ui_px(ui, 8))}},
              .backgroundColor = cc(COLOR_BUTTON, 1),
              .cornerRadius = CLAY_CORNER_RADIUS(4 * ui->scale)}) {
            if (share > 0)
                CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(share > 1 ? 1 : share), CLAY_SIZING_GROW(0)}},
                      .backgroundColor = cc(COLOR_AMBER, 1),
                      .cornerRadius = CLAY_CORNER_RADIUS(4 * ui->scale)}) {}
        }
        text(ui, ui_str(ui, "%d of %d days", done, days), FONT_SMALL, COLOR_MUTED);
    }
}

static void building_card(App *a, int i) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Tile *t = &g->world.tiles[i];
    const Production *p = &a->fc->p;
    const BuildingDef *def = &BUILDINGS[t->building];
    Recipe rc;
    recipe_at(g, i, &rc);
    char buf[256];
    if (def->upgradable) text(ui, ui_str(ui, "%s tier", TIERS[t->tier].name), FONT_SMALL, COLOR_MUTED);
    job_progress(a, i);
    if (tile_job(t) == JOB_BUILD) text(ui, CLAY_STRING("Makes nothing and houses no one until it is finished."), FONT_SMALL, COLOR_MUTED);
    else if (tile_job(t) == JOB_UPGRADE) text(ui, CLAY_STRING("Runs at its old tier until the work is done."), FONT_SMALL, COLOR_MUTED);
    if (t->owner == g->player) {
        if (p->state[i] == ST_STOPPED && p->stop_of[i] >= 0)
            text(ui, ui_str(ui, "Stopped: %s", p->stops[p->stop_of[i]].reason), FONT_BOLD, COLOR_BAD);
        else if (p->state[i] == ST_PAUSED)
            text(ui, CLAY_STRING("Paused: no crew, no inputs, makes nothing"), FONT_BODY, COLOR_MUTED);
        else if (p->state[i] == ST_RUNNING && !def->housing && !(t->building == B_OUTPOST))
            text(ui, CLAY_STRING("Running"), FONT_BODY, COLOR_GOOD);
    }
    /* Needs and makes. */
    char needs[160], makes[160];
    int ni = amounts(needs, sizeof needs, rc.inputs, false), no = amounts(makes, sizeof makes, rc.outputs, false);
    buf[0] = 0;
    if (rc.crew) snprintf(buf, sizeof buf, "Crew %d", rc.crew);
    if (ni) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "%sUses %s per quarter", buf[0] ? DOT : "", needs);
    if (buf[0]) text(ui, ui_str(ui, "%s", buf), FONT_BODY, COLOR_TEXT);
    if (no) {
        int bonus = 0;
        for (int r = 0; r < RES_COUNT; r++) bonus += rc.bonus[r];
        text(ui, ui_str(ui, "Makes %s per quarter%s", makes, bonus ? " (with neighbours)" : ""), FONT_BODY, COLOR_TEXT);
    }
    if (def->housing) text(ui, ui_str(ui, "Homes for %d colonists", def->housing), FONT_BODY, COLOR_TEXT);
    if (rc.trade_capacity) text(ui, ui_str(ui, "Trades up to %d goods per quarter by your market orders", rc.trade_capacity), FONT_BODY, COLOR_TEXT);
    if (rc.pollution) text(ui, ui_str(ui, "Pollution %d per quarter", rc.pollution), FONT_SMALL, COLOR_MUTED);
    if (is_organ(t->building)) text(ui, ui_str(ui, "%s", def->description), FONT_BODY, COLOR_WEAVE);
    else if (t->owner == g->player && at_forest_edge(g, i) && t->building != B_HARVESTER && t->building != B_BIOLAB)
        text(ui, CLAY_STRING("Stands at the forest's edge: it troubles the Weave every quarter."), FONT_SMALL, COLOR_WEAVE);
    if (t->owner == g->player && (t->building == B_HARVESTER || (rc.crew && at_forest_edge(g, i))))
        text(ui, CLAY_STRING("Its crew breathes the Weave's spores."), FONT_SMALL, COLOR_WEAVE);
    int director = director_at(g, i);
    if (director >= 0)
        text(ui, ui_str(ui, "Run by %s, its director: more output, one hand fewer", person_name(a, &g->people[director])), FONT_SMALL, COLOR_TEAL);
    if (t->building == B_OUTPOST) {
        int gov = agent_in(g, t->owner, POST_GOVERNOR, i);
        if (gov >= 0) text(ui, ui_str(ui, "Governed by %s: claims from here cost half per hex", person_name(a, &g->people[gov])), FONT_SMALL, COLOR_TEAL);
    }
    /* Its network. */
    if (t->owner == g->player && p->net_of[i] >= 0) {
        const Net *net = &p->nets[p->net_of[i]];
        /* Today's work, as a quarter at that rate. */
        double q = 1 / p->scale;
        int made = (int)js_round(net->made[RES_POWER] * q), used = (int)js_round(net->used[RES_POWER] * q);
        text(ui, ui_str(ui, "Network power: %d spare (%d made, %d used) per quarter", (int)floor(net->power * q + 1e-6), made, used), FONT_SMALL, COLOR_MUTED);
        /* What is stored now. */
        double held[RES_COUNT] = {0};
        for (int j = 0; j < world_size(&g->world); j++)
            if (p->net_of[j] == p->net_of[i])
                for (int r = 0; r < RES_COUNT; r++) held[r] += g->world.tiles[j].stock[r];
        int now[RES_COUNT];
        for (int r = 0; r < RES_COUNT; r++) now[r] = (int)floor(held[r] + 1e-6);
        if (amounts(buf, sizeof buf, now, true)) text(ui, ui_str(ui, "Stored in this network: %s", buf), FONT_SMALL, COLOR_MUTED);
        if (net->roads)
            text(ui, ui_str(ui, "Roads carry %d of %d goods a quarter at today's rate", (int)js_round(net->freight_used * q), (int)js_round(net->capacity * q)), FONT_SMALL,
                 COLOR_MUTED);
    }
    if (t->owner != g->player) return;
    CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {0, 0, ui_px(ui, 4), 0}}}) {
        int credits, parts;
        if (tile_job(t) != JOB_BUILD && upgrade_cost(g, i, &credits, &parts)) {
            const char *e = can_upgrade(g, i, g->player);
            button(a, ui_str(ui, "%s: %d cr, %d parts" DOT "%d days", TIERS[t->tier + 1].name, credits, parts, TIERS[t->tier + 1].upgrade_days), A_UPGRADE, 0, !e,
                   BTN_NORMAL);
        }
        if (!can_pause(g, i, g->player)) button(a, t->paused ? CLAY_STRING("Resume") : CLAY_STRING("Pause"), t->paused ? A_RESUME : A_PAUSE, 0, true, BTN_NORMAL);
        button(a, ui_str(ui, "Demolish (+%d)", demolish_refund(g, i)), A_DEMOLISH, 0, true, BTN_DANGER);
    }
    if (tile_job(t) != JOB_BUILD && upgrade_cost(g, i, &(int){0}, &(int){0})) {
        const char *e = can_upgrade(g, i, g->player);
        if (e) text(ui, ui_str(ui, "%s", e), FONT_SMALL, COLOR_MUTED);
    }
}

/* One building that could go on the selected hex. */
static void build_option(App *a, int i, int b) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Production *p = &a->fc->p;
    const char *why = can_build(g, i, b, g->player);
    Recipe rc;
    recipe_for(g, i, b, TIER_MANUAL, g->player, &rc);
    int price = build_price(g, i, b, g->player);
    float s = ui->scale;
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                     .layoutDirection = CLAY_TOP_TO_BOTTOM,
                     .padding = CLAY_PADDING_ALL(ui_px(ui, 10)),
                     .childGap = ui_px(ui, 4)},
          .backgroundColor = cc(0x161c24, 1),
          .cornerRadius = CLAY_CORNER_RADIUS(10 * s)}) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                text(ui, ui_str(ui, "%s", BUILDINGS[b].name), FONT_BOLD, COLOR_TEXT);
                text(ui, ui_str(ui, "%s", BUILDINGS[b].description), FONT_SMALL, COLOR_MUTED);
            }
            button(a, ui_str(ui, "Build %d", price), A_BUILD, b, !why, BTN_NORMAL);
        }
        /* Needs beside what it would find where it stands. */
        char line[384];
        line[0] = 0;
        bool short_any = false;
        CLAY({.layout = {.childGap = ui_px(ui, 4)}}) {
            if (rc.crew) {
                bool lack = rc.crew > a->fc->idle;
                short_any |= lack;
                text(ui, ui_str(ui, "Crew %d (%d free)", rc.crew, a->fc->idle), FONT_SMALL, lack ? COLOR_BAD : COLOR_MUTED);
            }
        }
        for (int r = 0; r < RES_COUNT; r++) {
            if (!rc.inputs[r]) continue;
            /* Spare power at today's rate for a quarter; goods in store nearby. */
            double near = spare_near(g, p, i, r);
            int have = (int)floor((r == RES_POWER ? near / p->scale : near) + 1e-6);
            bool lack = have < rc.inputs[r];
            short_any |= lack;
            text(ui, ui_str(ui, "Uses %d %s per quarter (%d available%s)", rc.inputs[r], RESOURCES[r].lower, have, lack ? "!" : ""), FONT_SMALL,
                 lack ? COLOR_BAD : COLOR_MUTED);
        }
        char makes[160];
        if (amounts(makes, sizeof makes, rc.outputs, false)) text(ui, ui_str(ui, "Makes %s per quarter", makes), FONT_SMALL, COLOR_GOOD);
        if (BUILDINGS[b].housing) text(ui, ui_str(ui, "Homes for %d", BUILDINGS[b].housing), FONT_SMALL, COLOR_GOOD);
        text(ui, ui_str(ui, "Takes %d days to build", build_days(b)), FONT_SMALL, COLOR_MUTED);
        if (short_any && !why) text(ui, CLAY_STRING("Would not run as things stand"), FONT_SMALL, COLOR_BAD);
        if (why && strncmp(why, "Costs", 5) == 0) text(ui, ui_str(ui, "%s", why), FONT_SMALL, COLOR_BAD);
        (void)line;
    }
}

static const char *unit_word(int kind) { return UNIT_DEFS[kind].name; }

/* What a unit is doing, in a few words. */
static const char *unit_doing(App *a, int u) {
    Ui *ui = &a->ui;
    const Game *g = a->game;
    const Unit *x = &g->units[u];
    const Tile *t = &g->world.tiles[x->at];
    if (x->foe >= 0 && g->units[x->foe].used) {
        const Unit *v = &g->units[x->foe];
        return ui_str(ui, "Fighting %s's %s (health %d)", g->factions[v->owner].name, unit_word(v->kind), v->hp).chars;
    }
    if (x->raze)
        return ui_str(ui, "Razing %s's %s: %d of %d days", g->factions[t->owner].name, BUILDINGS[t->building].name, x->occupying, RAZE_DAYS).chars;
    if (x->occupying > 0 && occupy_aim(g, x) > 0)
        return ui_str(ui, "Occupying %s's %s: %d of %d days", g->factions[t->owner].name, BUILDINGS[t->building].name, x->occupying, occupy_need(g, x->at)).chars;
    if (x->occupying > 0)
        return ui_str(ui, "Freeing the %s from %s: %d of %d days", BUILDINGS[t->building].name, g->factions[t->held - 1].name, x->occupying, occupy_need(g, x->at)).chars;
    if (t->held == x->owner + 1 && x->to < 0) return ui_str(ui, "Holding %s's %s", g->factions[t->owner].name, BUILDINGS[t->building].name).chars;
    if (x->to >= 0) {
        Coord c = hex_coord(x->to, g->world.width);
        int days = route_days(g, u, x->to);
        int v = unit_at(g, x->to);
        bool attack = v >= 0 && g->units[v].owner != x->owner;
        if (days < 0) return ui_str(ui, "Trying to reach hex %d, %d: the way is blocked", c.col, c.row).chars;
        return ui_str(ui, "%s hex %d, %d: %s%s", attack ? "Marching to attack at" : "Marching to", c.col, c.row, plural(a, days > 0 ? days : 1, "day"),
                      enemy_zone(g, x->owner, x->at) ? " or more, slowed by the enemy beside it" : "")
            .chars;
    }
    if (t->owner == x->owner)
        return fortified(x) ? "Dug in and on guard: it fights any enemy that steps onto your land beside it" : "On guard: it fights any enemy that steps onto your land beside it";
    return fortified(x) ? "Dug in, holding its ground" : "Holding its ground";
}

/* Units on a hex, and a holding occupied or being occupied. */
static void unit_lines(App *a, int i) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int me = g->player, u = unit_at(g, i);
    const Tile *t = &g->world.tiles[i];
    if (u >= 0 && (a->visible[i] || g->units[u].owner == me)) {
        const Unit *x = &g->units[u];
        bool mine = x->owner == me, foe = !mine && (enemies_of(g, me) >> x->owner & 1);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                text(ui, ui_str(ui, "%s %s here" DOT "health %d", mine ? "Your" : ui_str(ui, "%s's", g->factions[x->owner].name).chars, unit_word(x->kind), x->hp),
                     FONT_BOLD, mine ? COLOR_AMBER : foe ? COLOR_BAD : COLOR_TEXT);
                text(ui, ui_str(ui, "%s", unit_doing(a, u)), FONT_SMALL, COLOR_MUTED);
            }
            if (mine) button(a, CLAY_STRING("Command"), A_UNIT, u, true, BTN_PRIMARY);
        }
    }
    int taker = occupier_at(g, i), holder = t->held ? t->held - 1 : -1;
    bool seat = seat_like(g, i);
    if (taker >= 0 && t->owner == me && occupy_aim(g, &g->units[taker]) > 0) {
        const Unit *x = &g->units[taker];
        text(ui, ui_str(ui, "%s's %s is occupying it: %d of %d days. It makes nothing meanwhile. Drive it off!", g->factions[x->owner].name, unit_word(x->kind), x->occupying,
                        occupy_need(g, i)),
             FONT_BODY, COLOR_BAD);
    } else if (holder >= 0 && t->owner == me) {
        text(ui, ui_str(ui, "Occupied by %s: it makes nothing for you.%s Stand one of your units on it for %d days to free it.", g->factions[holder].name,
                        seat ? "" : " Peace could cede it to them, with your empty land beside it.", occupy_need(g, i)),
             FONT_BODY, COLOR_BAD);
    } else if (holder == me) {
        text(ui, ui_str(ui, "Occupied by you: it makes nothing for %s.%s", g->factions[t->owner].name,
                        seat ? " A seat is never ceded, but holding it weighs on the war." : " Demand it at peace, from the Houses tab, and it is yours with the empty land beside it; or command the unit on it to raze it."),
             FONT_BODY, COLOR_GOOD);
    } else if (holder >= 0 && t->owner >= 0) {
        text(ui, ui_str(ui, "Occupied by %s.", g->factions[holder].name), FONT_BODY, COLOR_MUTED);
    } else if (t->building && t->owner >= 0 && t->owner != me && war_between_c(g, me, t->owner) && taker < 0) {
        text(ui, ui_str(ui, "At war with you. Stand one of your units on it for %d days to occupy it, fewer with your units beside it. Land changes hands only at peace.", occupy_need(g, i)),
             FONT_BODY, COLOR_TEXT);
    }
}

/* A barracks of yours: what it is training, and what it could. */
static void barracks_section(App *a, int i) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int me = g->player;
    divider(ui);
    heading(ui, "Training");
    int k = 0;
    for (int e = 0; e < g->training_count; e++) {
        const Training *x = &g->training[e];
        if (x->at != i) continue;
        int full = UNIT_DEFS[x->kind].days;
        if (k == 0) text(ui, ui_str(ui, "A %s, ready in %s", unit_word(x->kind), plural(a, x->left, "day")), FONT_BODY, COLOR_AMBER);
        else text(ui, ui_str(ui, "Then a %s, %s", unit_word(x->kind), plural(a, full, "day")), FONT_SMALL, COLOR_MUTED);
        k++;
    }
    if (!k) text(ui, CLAY_STRING("Nothing in training."), FONT_SMALL, COLOR_MUTED);
    /* can_train's reasons share one buffer: keep a copy of each. */
    char whys[UNIT_KINDS][96];
    const char *why[UNIT_KINDS];
    for (int k = 0; k < UNIT_KINDS; k++) {
        const char *e = can_train(g, i, k, me);
        why[k] = e ? (snprintf(whys[k], sizeof whys[k], "%s", e), whys[k]) : NULL;
    }
    CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {0, 0, ui_px(ui, 4), 0}}}) {
        for (int k = 0; k < UNIT_KINDS; k++) {
            const UnitDef *d = &UNIT_DEFS[k];
            button(a,
                   d->good >= 0 ? ui_str(ui, "%s: %d cr, %d %s" DOT "%d days", d->title, d->credits, d->amount, d->good == RES_PARTS ? "parts" : d->good_word, d->days)
                                : ui_str(ui, "%s: %d cr" DOT "%d days", d->title, d->credits, d->days),
                   A_TRAIN, k, !why[k], BTN_NORMAL);
        }
    }
    for (int k = 0; k < UNIT_KINDS; k++) {
        bool same = false;
        for (int j = 0; j < k; j++) same |= why[j] && why[k] && !strcmp(why[j], why[k]);
        if (why[k] && !same && !(k == 0 && strstr(why[k], "built"))) text(ui, ui_str(ui, "%s: %s.", UNIT_DEFS[k].title, why[k]), FONT_SMALL, COLOR_MUTED);
    }
    text(ui, ui_str(ui, "One at a time, up to %d waiting. A soldier is a colonist taken from work, %d credits and %.1f food a quarter from what the colonists leave; a drone is %.1f times as strong, %d credits a quarter and no food; a gun strikes at %.1f from up to %d hexes away without being struck back, but holds its hex at half strength and can't occupy, %d credits a quarter. Each steps out beside the barracks.",
                    BARRACKS_QUEUE, TROOP_UPKEEP, TROOP_FOOD, DRONE_STRENGTH, DRONE_UPKEEP, GUN_STRENGTH, GUN_RANGE, GUN_UPKEEP),
         FONT_SMALL, COLOR_MUTED);
}

/* The odds of the attack the units under command are pointed at, before it is ordered. */
static void attack_card(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int v = unit_at(g, a->aim);
    if (v < 0) return;
    static int list[UNIT_MAX];
    int n = 0;
    for (int k = 0; k < g->unit_count; k++)
        if (a->picked[k] && g->units[k].used && g->units[k].owner == g->player) list[n++] = k;
    if (!n) return;
    const Unit *t = &g->units[v];
    Odds o = attack_odds(g, list, n, v);
    int pct = (int)js_round(o.chance * 100);
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 4), .padding = CLAY_PADDING_ALL(ui_px(ui, 10))},
          .backgroundColor = cc(COLOR_BAD, 0.12f),
          .cornerRadius = CLAY_CORNER_RADIUS(8 * ui->scale)}) {
        text(ui, ui_str(ui, "Attack %s's %s (health %d)?", g->factions[t->owner].name, unit_word(t->kind), t->hp), FONT_BOLD, COLOR_TEXT);
        const Tile *h = &g->world.tiles[t->at];
        double ground = TERRAIN[h->terrain].defence;
        bool walls = h->building && h->owner == t->owner;
        text(ui,
             ui_str(ui, "Your strength %.1f against its %.1f: %s%s%s%s.", o.attack, o.defence, ground != 1 ? ui_str(ui, "\xc3\x97%.2f on %s", ground, TERRAIN[h->terrain].name).chars : "on open ground",
                    walls ? ui_str(ui, ", \xc3\x97%.2f %s", seat_like(g, t->at) ? HALL_DEFENCE : DEFENCE, seat_like(g, t->at) ? "at its seat" : "behind walls").chars : "",
                    fortified(t) ? ui_str(ui, ", \xc3\x97%.2f dug in", FORTIFY_DEFENCE).chars : "", ""),
             FONT_SMALL, COLOR_MUTED);
        text(ui,
             pct >= 50 ? ui_str(ui, "It should fall: %d%% of battles like this are won, in about %s, costing you about %d health%s.", pct, plural(a, (int)js_round(o.days), "day"),
                                (int)js_round(o.hurt), o.lost >= 0.5 ? ui_str(ui, " and %.0f %s", o.lost, o.lost >= 1.5 ? "units" : "unit").chars : "")
                       : ui_str(ui, "Risky: only %d%% of battles like this are won. You would lose about %.0f of your %d.", pct, o.lost, n),
             FONT_BODY, pct >= 70 ? COLOR_GOOD : pct >= 40 ? COLOR_AMBER : COLOR_BAD);
        text(ui, CLAY_STRING("Each day's blows carry a quarter's luck either way, and others may join the fight."), FONT_SMALL, COLOR_MUTED);
        CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {0, 0, ui_px(ui, 4), 0}}}) {
            button(a, n == 1 ? CLAY_STRING("Attack") : ui_str(ui, "Attack with %d", n), A_SEND, a->aim, true, BTN_DANGER);
            button(a, CLAY_STRING("Cancel"), A_AIM_CANCEL, 0, true, BTN_NORMAL);
        }
    }
}

/* The units under your command. */
static void unit_sheet(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int u = a->unit, n = 0, troops = 0, guns = 0, hp = 0;
    for (int k = 0; k < g->unit_count; k++)
        if (a->picked[k] && g->units[k].used) n++, troops += g->units[k].kind == UNIT_TROOP, guns += g->units[k].kind == UNIT_GUN, hp += g->units[k].hp;
    const Unit *x = &g->units[u];
    int near = 0, razable = 0;
    for (int k = 0; k < g->unit_count; k++) {
        near += g->units[k].used && g->units[k].owner == g->player && !a->picked[k] && hex_distance_i(g->units[k].at, x->at, g->world.width) <= 3;
        razable += a->picked[k] && g->units[k].used && !g->units[k].raze && !can_raze(g, k);
    }
    SHEET_BEGIN(a, "UnitSheet", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                if (n == 1) {
                    text(ui, ui_str(ui, "%s", UNIT_DEFS[x->kind].title), FONT_TITLE, COLOR_TEXT);
                    text(ui, ui_str(ui, "Health %d of %d" DOT "strength %.1f" DOT "defence \xc3\x97%.2f%s", x->hp, UNIT_HP, unit_strength(g, x), unit_defence(g, x),
                                    fortified(x) ? ", dug in" : ui_str(ui, ", digs in after %s standing still", plural(a, FORTIFY_DAYS - x->still, "day")).chars),
                         FONT_SMALL, COLOR_MUTED);
                } else {
                    text(ui, ui_str(ui, "%d units", n), FONT_TITLE, COLOR_TEXT);
                    text(ui, ui_str(ui, "%s, %s" DOT "health %d on average", plural(a, troops, "soldier"),
                                    guns ? (n - troops - guns ? ui_str(ui, "%s, %s", plural(a, n - troops - guns, "drone"), plural(a, guns, "gun")).chars : plural(a, guns, "gun"))
                                         : plural(a, n - troops, "drone"),
                                    hp / (n ? n : 1)),
                             FONT_SMALL,
                         COLOR_MUTED);
                }
            }
            button(a, CLAY_STRING("Close"), A_UNIT_CLOSE, 0, true, BTN_NORMAL);
        }
        if (a->aim >= 0) attack_card(a);
        if (troops && g->factions[g->player].hungry)
            text(ui, ui_str(ui, "Hungry: your stores have no food for your soldiers. They lose %d health a day instead of healing.", UNIT_HUNGER), FONT_BODY, COLOR_BAD);
        text(ui, ui_str(ui, "%s", unit_doing(a, u)), FONT_BODY, x->foe >= 0 ? COLOR_BAD : x->to >= 0 ? COLOR_AMBER : COLOR_TEXT);
        if (creatures_hunt(g, x->owner, x->at))
            text(ui,
                 x->lurk > WEAVE_LINGER_DAYS ? CLAY_STRING("The Weave's creatures are attacking it. Move it away from the den.")
                                             : ui_str(ui, "A creature den is near, and the Weave is hostile to you: its creatures attack after %s here.",
                                                      plural(a, WEAVE_LINGER_DAYS + 1 - x->lurk, "more day")),
                 FONT_SMALL, COLOR_BAD);
        else if (den_reach(g, x->at))
            text(ui, CLAY_STRING("A creature den is near. Its creatures leave your units alone while the Weave isn't hostile to you."), FONT_SMALL, COLOR_MUTED);
        if (x->foe >= 0 && g->world.tiles[g->units[x->foe].at].terrain == TERRAIN_FOREST)
            text(ui, CLAY_STRING("Fighting in the forest angers the Weave, on both sides."), FONT_SMALL, COLOR_AMBER);
        text(ui, ui_str(ui, "Tap a hex to send %s there, an enemy unit to see the odds of attacking it. Roads and rail are quicker than open ground; forest is slowest. Stepping next to an enemy unit ends the day's march, and slipping past it is slow.", n == 1 ? "it" : "them"),
             FONT_SMALL, COLOR_MUTED);
        CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {0, 0, ui_px(ui, 4), 0}}}) {
            if (near) button(a, ui_str(ui, "Add %d nearby", near), A_NEARBY, 0, true, BTN_NORMAL);
            button(a, CLAY_STRING("Halt"), A_HALT, 0, true, BTN_NORMAL);
            if (razable) button(a, CLAY_STRING("Raze"), A_RAZE, 0, true, BTN_DANGER);
            button(a, CLAY_STRING("Show the hex"), A_GOTO, x->at, true, BTN_QUIET);
            button(a, n == 1 ? CLAY_STRING("Disband") : ui_str(ui, "Disband %d", n), A_DISBAND, 0, true, BTN_DANGER);
        }
        if (n == 1) {
            const Person *c = leader_of(g, x);
            if (c) {
                int s[SKILL_COUNT];
                effective_skills(c, s);
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
                    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) {
                        text(ui, ui_str(ui, "Led by %s: war %d, +%d%% strength. A commander may fall when the unit is killed.", c->name, s[SK_WAR], (int)(s[SK_WAR] * COMMAND_PER_WAR * 100 + 0.5)),
                             FONT_SMALL, COLOR_TEXT);
                    }
                    button(a, CLAY_STRING("Relieve"), A_DISMISS, x->leader, true, BTN_QUIET);
                }
            } else {
                int fam[PEOPLE_MAX], nf = free_family(g, g->player, fam);
                /* The best warriors first. */
                for (int i = 1; i < nf; i++)
                    for (int j = i; j > 0; j--) {
                        int sa[SKILL_COUNT], sb[SKILL_COUNT];
                        effective_skills(&g->people[fam[j]], sa);
                        effective_skills(&g->people[fam[j - 1]], sb);
                        if (sa[SK_WAR] <= sb[SK_WAR]) break;
                        int t = fam[j];
                        fam[j] = fam[j - 1], fam[j - 1] = t;
                    }
                if (nf) {
                    text(ui, CLAY_STRING("No commander. A grown member of the family can lead it, each point of war skill adding strength:"), FONT_SMALL, COLOR_MUTED);
                    CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {0, 0, ui_px(ui, 2), 0}}}) {
                        for (int k = 0; k < nf && k < 3; k++) {
                            int s[SKILL_COUNT];
                            effective_skills(&g->people[fam[k]], s);
                            button(a, ui_str(ui, "%s" DOT "war %d", g->people[fam[k]].name, s[SK_WAR]), A_COMMANDER, fam[k], true, BTN_NORMAL);
                        }
                    }
                } else {
                    text(ui, CLAY_STRING("No commander, and no one in the family free to lead it."), FONT_SMALL, COLOR_MUTED);
                }
            }
        }
        if (razable)
            text(ui, ui_str(ui, "Razing takes %d days: the building is gone for good, its land stays theirs. War score +%d; they think %d less of you, every other house %d less.",
                            RAZE_DAYS, SCORE_RAZE, -RAZE_OPINION, -RAZE_OPINION_ALL),
                 FONT_SMALL, COLOR_MUTED);
        if (troops) text(ui, CLAY_STRING("Disbanded soldiers go back to work as colonists."), FONT_SMALL, COLOR_MUTED);
    }
}

static void hex_sheet(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int i = a->selected, me = g->player;
    const Tile *t = &g->world.tiles[i];
    Coord c = hex_coord(i, g->world.width);
    bool explored = (t->explored >> me) & 1, sees = a->visible[i], known = knows(g, i, me);
    SHEET_BEGIN(a, "Sheet", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                const char *title = !explored ? "Unexplored" : t->building ? BUILDINGS[t->building].name : clan_at(g, i) >= 0 ? "Vael village" : TERRAIN[t->terrain].name;
                text(ui, ui_str(ui, "%s", title), FONT_TITLE, COLOR_TEXT);
                if (explored) {
                    const char *ground = known ? richness_word(t->rich) : "not surveyed";
                    bool ground_matters = t->terrain != TERRAIN_FOREST;
                    char where[96] = "";
                    if (t->building || clan_at(g, i) >= 0) snprintf(where, sizeof where, "%s", TERRAIN[t->terrain].name);
                    if (ground_matters) snprintf(where + strlen(where), sizeof where - strlen(where), "%s%s", where[0] ? DOT : "", ground);
                    text(ui, ui_str(ui, "%s%shex %d, %d", where, where[0] ? DOT : "", c.col, c.row), FONT_SMALL, COLOR_MUTED);
                }
            }
            button(a, CLAY_STRING("Close"), A_CLOSE_SHEET, 0, true, BTN_NORMAL);
        }
        if (!explored) {
            text(ui, CLAY_STRING("Nobody from your house has seen this land. Claim land or build an outpost nearer to it."), FONT_BODY, COLOR_MUTED);
        } else {
            if (!sees) text(ui, CLAY_STRING("Out of sight: this is how it looked when last seen."), FONT_SMALL, COLOR_MUTED);
            int village = clan_at(g, i);
            if (village >= 0) {
                const Clan *k = &g->clans[village];
                int o = (int)SDL_round(clan_opinion(g, village, me));
                text(ui, ui_str(ui, "The village of %s, a Vael clan: %d people under %s, %s.", k->name, k->people, k->head >= 0 ? g->people[k->head].name : "no one",
                                VAEL_WAYS[clan_way(g, village)].name),
                     FONT_BODY, COLOR_VAEL);
                CLAY({.layout = {.childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
                    button(a, CLAY_STRING("Meet them"), A_CLAN, village, true, BTN_NORMAL);
                    text(ui, ui_str(ui, "%s %s", opinion_word(o), signed_num(ui, o)), FONT_SMALL, o >= 10 ? COLOR_GOOD : o <= -10 ? COLOR_BAD : COLOR_MUTED);
                }
            } else if (!t->building) text(ui, ui_str(ui, "%s", TERRAIN[t->terrain].description), FONT_BODY, COLOR_TEXT);
            if (t->terrain != TERRAIN_FOREST && village < 0) {
                if (!known)
                    text(ui, ui_str(ui, "Not surveyed: a survey (%d credits) shows how rich the ground is here and around it, and whether anything rare lies under it.", SURVEY_COST),
                         FONT_SMALL, COLOR_MUTED);
                else if (t->rich == RICH_RICH)
                    text(ui, ui_str(ui, "Rich ground: mines, purifiers, hydroponics and extractors here make %d%% more.", (int)SDL_round((RICH_RICH_FACTOR - 1) * 100)), FONT_SMALL,
                         COLOR_AMBER);
                else if (t->rich == RICH_POOR)
                    text(ui, ui_str(ui, "Poor ground: mines, purifiers, hydroponics and extractors here make %d%% less.", (int)SDL_round((1 - RICH_POOR_FACTOR) * 100)), FONT_SMALL,
                         COLOR_MUTED);
                else text(ui, CLAY_STRING("Ordinary ground."), FONT_SMALL, COLOR_MUTED);
            }
            if (t->rare && known) {
                text(ui, ui_str(ui, "%s: %s", RARES[t->rare].name, RARES[t->rare].description), FONT_BODY, 0x9ff3ff);
            }
            if (t->owner == me) text(ui, CLAY_STRING("Your land"), FONT_SMALL, COLOR_AMBER);
            else if (t->owner != NO_OWNER)
                CLAY({.layout = {.childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
                    text(ui, CLAY_STRING("Held by"), FONT_SMALL, COLOR_MUTED);
                    button(a, ui_str(ui, "%s", g->factions[t->owner].name), A_HOUSE, t->owner, true, BTN_NORMAL);
                }
            unit_lines(a, i);
            if (t->building) building_card(a, i);
            if (t->building == B_BARRACKS && t->owner == me && finished(t)) barracks_section(a, i);
            if (t->road) {
                divider(ui);
                text(ui, ui_str(ui, "%s" DOT "carries %d goods per quarter between sites", ROADS[t->road].name, ROADS[t->road].capacity), FONT_BODY,
                     COLOR_TEXT);
                if (tile_job(t) == JOB_ROAD || tile_job(t) == JOB_RAIL) job_progress(a, i);
                if (tile_job(t) == JOB_ROAD) text(ui, CLAY_STRING("It links sites already; goods move along it once it is done."), FONT_SMALL, COLOR_MUTED);
                if (t->owner == me) {
                    CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
                        if (ROADS[t->road].upgrades_to) {
                            int to = ROADS[t->road].upgrades_to;
                            button(a, ui_str(ui, "%s: %d cr" DOT "%d days", ROADS[to].name, ROADS[to].cost, ROADS[to].days), A_UPGRADE_ROAD, 0, !can_upgrade_road(g, i, me), BTN_NORMAL);
                        }
                        button(a, ui_str(ui, "Demolish (+%d)", demolish_refund(g, i)), A_DEMOLISH, 0, true, BTN_DANGER);
                    }
                }
            }
            /* Land, roads, surveys and wrecks. */
            bool can_road = !can_build_road(g, i, me), can_sur = !can_survey(g, i, me), can_cl = t->owner != me && !can_claim(g, i, me);
            bool wreck = t->rare == RARE_WRECK && known;
            if (can_road || can_sur || can_cl || wreck) {
                CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {0, 0, ui_px(ui, 4), 0}}}) {
                    if (can_cl) button(a, ui_str(ui, "Claim: %d", claim_price(g, i, me)), A_CLAIM, 0, true, BTN_NORMAL);
                    if (can_road) button(a, ui_str(ui, "Road: %d" DOT "%d days", road_price(g, i, me), ROADS[ROAD_ROAD].days), A_ROAD, 0, true, BTN_NORMAL);
                    if (can_sur) button(a, ui_str(ui, "Survey: %d", SURVEY_COST), A_SURVEY, 0, true, BTN_NORMAL);
                    if (wreck) button(a, ui_str(ui, "Salvage: %d", SALVAGE_COST), A_SALVAGE, 0, !can_salvage(g, i, me), BTN_NORMAL);
                }
            }
            if (t->owner != me && t->owner == NO_OWNER) {
                const char *why = can_claim(g, i, me);
                if (why && strcmp(why, "Must touch your land") == 0) text(ui, CLAY_STRING("Too far: land you claim must touch your own."), FONT_SMALL, COLOR_MUTED);
            }
            /* Cutting the forest down. */
            if (t->terrain == TERRAIN_FOREST && clan_at(g, i) < 0 && (t->owner == me || t->owner == NO_OWNER) && (!t->building || is_organ(t->building))) {
                const char *why_clear = can_clear(g, i, false), *why_burn = can_clear(g, i, true);
                bool organ = is_organ(t->building);
                divider(ui);
                bool heart = i == g->mystery.heart && !g->mystery.ending;
                heading(ui, heart ? "The heart of the Weave" : "The Weave's forest");
                if (heart) text(ui, CLAY_STRING("Under this forest lies the Weave's heart, a root mass the size of a mountain, glowing with slow thought."), FONT_BODY, COLOR_WEAVE);
                if (!heart) CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
                    button(a, ui_str(ui, "Clear: %d" DOT "%d days", WEAVE_CLEAR_COST, WEAVE_CLEAR_DAYS), A_CLEAR, 0, !why_clear, BTN_NORMAL);
                    button(a, ui_str(ui, "Burn: %d" DOT "%d days", WEAVE_BURN_COST, WEAVE_BURN_DAYS), A_CLEAR, 1, !why_burn, BTN_DANGER);
                }
                if (!heart) text(ui, ui_str(ui, "Leaves open plains. Clearing hurts the Weave by %d, burning by %d and pollutes%s. Every Vael clan hears of it%s.",
                                WEAVE_CLEAR_HARM * (organ ? 2 : 1), WEAVE_BURN_HARM * (organ ? 2 : 1), organ ? "; one of its organs, twice over" : "",
                                weave_pact(g, me) ? ", and it breaks your pact" : ""),
                     FONT_SMALL, COLOR_MUTED);
                if (why_clear && strncmp(why_clear, "Costs", 5)) text(ui, ui_str(ui, "%s.", why_clear), FONT_SMALL, COLOR_MUTED);
            }
            /* What could be built here. */
            if (!t->building && (t->owner == me || t->owner == NO_OWNER)) {
                bool any = false;
                for (int b = 1; b < B_COUNT; b++) {
                    if (!BUILDINGS[b].buildable || !building_fits(b, t->terrain)) continue;
                    if (BUILDINGS[b].deposit && (rare_good(g, i) < 0 || !known)) continue;
                    const char *why = can_build(g, i, b, me);
                    if (why && strncmp(why, "Costs", 5) != 0) {
                        if (!any && strcmp(why, "Must touch your land") != 0) {
                            /* Shown once below. */
                        }
                        continue;
                    }
                    if (!any) {
                        divider(ui);
                        heading(ui, t->owner == me ? "Build" : "Claim and build");
                    }
                    any = true;
                    build_option(a, i, b);
                }
            }
        }
    }
}

/* --- Industry --------------------------------------------------------------------------- */

static void industry(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    Forecast *fc = a->fc;
    const Production *p = &fc->p;
    SHEET_BEGIN(a, "Industry", max_h) {
        text(ui, CLAY_STRING("Today's work"), FONT_TITLE, COLOR_TEXT);
        text(ui, CLAY_STRING("Work goes on every day. Figures are a quarter at today's rates, before trade."), FONT_SMALL, COLOR_MUTED);
        row2(ui, CLAY_STRING("Workers"), ui_str(ui, "%d of %d at work, %d free", p->employed, p->workers, fc->idle), COLOR_TEXT);
        if (p->striking) text(ui, CLAY_STRING("Your colonists are striking: only three in four will work."), FONT_BODY, COLOR_BAD);
        int needed = (int)ceil(p->food_needed / p->scale - 1e-6), eaten = (int)js_round(p->food_eaten / p->scale);
        row2(ui, CLAY_STRING("Food"), ui_str(ui, "%d needed, %d eaten a quarter", needed, eaten), p->food_eaten < p->food_needed - 1e-9 ? COLOR_BAD : COLOR_TEXT);
        row2(ui, CLAY_STRING("Pollution"), ui_str(ui, "%d a quarter", (int)js_round(p->pollution / p->scale)), COLOR_TEXT);
        divider(ui);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, CLAY_STRING("Good"), FONT_SMALL, COLOR_MUTED); }
            static const char *COLS[4] = {"Stock", "Made", "Used", "Net"};
            for (int k = 0; k < 4; k++)
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_FIXED(ui_px(ui, 52))}, .childAlignment = {.x = CLAY_ALIGN_X_RIGHT}}}) {
                    text(ui, ui_str(ui, "%s", COLS[k]), FONT_SMALL, COLOR_MUTED);
                }
        }
        for (int r = 0; r < RES_COUNT; r++) {
            int made = fc->made[r], used = fc->used[r], stock = fc->stock_now[r], net = r == RES_POWER ? made - used : fc->net[r];
            if (!made && !used && !stock) continue;
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", RESOURCES[r].name), FONT_BODY, COLOR_TEXT); }
                int vals[4] = {stock, made, used, net};
                for (int k = 0; k < 4; k++)
                    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_FIXED(ui_px(ui, 52))}, .childAlignment = {.x = CLAY_ALIGN_X_RIGHT}}}) {
                        if (k == 0 && r == RES_POWER) text(ui, CLAY_STRING("-"), FONT_BODY, COLOR_MUTED);
                        else if (k == 3) text(ui, ui_str(ui, "%s", signed_num(ui, vals[k])), FONT_BODY, vals[k] < 0 ? COLOR_BAD : vals[k] > 0 ? COLOR_GOOD : COLOR_MUTED);
                        else text(ui, ui_str(ui, "%d", vals[k]), FONT_BODY, COLOR_TEXT);
                    }
            }
        }
        divider(ui);
        heading(ui, "Buildings");
        int count = 0;
        for (int i = 0; i < world_size(&g->world); i++) {
            const Tile *t = &g->world.tiles[i];
            if (t->owner != g->player || !t->building) continue;
            count++;
            Clay_ElementId bid = ui_add_button(ui, A_GOTO, i, true);
            Coord c = hex_coord(i, g->world.width);
            unsigned color = tile_job(t) ? COLOR_AMBER : p->state[i] == ST_STOPPED ? COLOR_BAD : p->state[i] == ST_PAUSED ? COLOR_MUTED : COLOR_GOOD;
            const char *state = tile_job(t) == JOB_BUILD     ? ui_str(ui, "being built, %s left", plural(a, t->job_left, "day")).chars
                                : tile_job(t) == JOB_UPGRADE ? ui_str(ui, "upgrading, %s left", plural(a, t->job_left, "day")).chars
                                : p->state[i] == ST_STOPPED && p->stop_of[i] >= 0 ? p->stops[p->stop_of[i]].reason
                                : p->state[i] == ST_PAUSED                     ? "paused"
                                                                               : "running";
            CLAY({.id = bid,
                  .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                             .padding = {ui_px(ui, 8), ui_px(ui, 8), ui_px(ui, 8), ui_px(ui, 8)},
                             .childGap = ui_px(ui, 8),
                             .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
                  .backgroundColor = cc(Clay_PointerOver(bid) ? COLOR_BUTTON_HOVER : 0x161c24, 1),
                  .cornerRadius = CLAY_CORNER_RADIUS(8 * ui->scale)}) {
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                    text(ui, ui_str(ui, "%s%s", BUILDINGS[t->building].name, t->tier ? (t->tier == 1 ? " (mechanized)" : " (automated)") : ""), FONT_BODY,
                         COLOR_TEXT);
                    text(ui, ui_str(ui, "%s" DOT "hex %d, %d", TERRAIN[t->terrain].name, c.col, c.row), FONT_SMALL, COLOR_MUTED);
                }
                text(ui, ui_str(ui, "%s", state), FONT_SMALL, color);
            }
        }
        if (!count) text(ui, CLAY_STRING("No buildings yet."), FONT_BODY, COLOR_MUTED);
    }
}

/* --- Market ------------------------------------------------------------------------------- */

static void stepper(App *a, const char *label, const char *value, int res, int buy, int field) {
    Ui *ui = &a->ui;
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", label), FONT_BODY, COLOR_TEXT); }
        button(a, CLAY_STRING(MINUS), A_ORDER, ORDER_ARG(res, buy, field, 0), true, BTN_NORMAL);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_FIXED(ui_px(ui, 64))}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}}}) {
            text(ui, ui_str(ui, "%s", value), FONT_BOLD, COLOR_TEXT);
        }
        button(a, CLAY_STRING("+"), A_ORDER, ORDER_ARG(res, buy, field, 1), true, BTN_NORMAL);
    }
}

/* Buying and selling at once, at the moving price. */
static void trade_now(App *a, int r) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    static const int LOTS[2] = {1, 10};
    text(ui, CLAY_STRING("Trade now"), FONT_BOLD, COLOR_AMBER);
    const char *why = NULL;
    for (int buy = 1; buy >= 0; buy--)
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            for (int k = 0; k < 2; k++) {
                int n = LOTS[k];
                const char *e = can_trade(g, r, n, buy);
                if (e && k == 0 && !why) why = ui_str(ui, "%s", e).chars;
                button(a, ui_str(ui, "%s %d (%d cr)", buy ? "Buy" : "Sell", n, trade_total(g, r, n, buy)), A_TRADE, TRADE_ARG(r, buy, n), !e, buy ? BTN_NORMAL : BTN_PRIMARY);
            }
        }
    if (why) text(ui, ui_str(ui, "%s", why), FONT_SMALL, COLOR_MUTED);
    else text(ui, CLAY_STRING("Through your trade depots, at once. Every unit moves the price."), FONT_SMALL, COLOR_MUTED);
}

static void order_editor(App *a, int r) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const MarketOrder *o = &player(g)->orders[r];
    trade_now(a, r);
    divider(ui);
    for (int buy = 0; buy < 2; buy++) {
        const OrderSide *s = buy ? &o->buy : &o->sell;
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) {
                text(ui, ui_str(ui, "%s", buy ? "Buy order" : "Sell order"), FONT_BOLD, s->on ? COLOR_AMBER : COLOR_MUTED);
            }
            button(a, s->on ? CLAY_STRING("On") : CLAY_STRING("Off"), A_ORDER, ORDER_ARG(r, buy, OF_ON, 2), true, s->on ? BTN_PRIMARY : BTN_NORMAL);
        }
        if (!s->on) continue;
        char per[24];
        if (s->per_season) snprintf(per, sizeof per, "%d", s->per_season);
        else snprintf(per, sizeof per, "any");
        stepper(a, buy ? "Pay at most" : "Sell at least at", ui_str(ui, "%d", s->limit).chars, r, buy, OF_LIMIT);
        stepper(a, buy ? "Buy up to a store of" : "Always keep", ui_str(ui, "%d", s->stock).chars, r, buy, OF_STOCK);
        stepper(a, "Most per quarter", per, r, buy, OF_PER);
        if (!buy) {
            int sold, credits, after, held = a->fc->stock_after[r];
            int units = held - s->stock;
            if (s->per_season && units > s->per_season) units = s->per_season;
            preview_sale(g, g->player, r, units > 0 ? units : 0, s->limit, &sold, &credits, &after);
            text(ui,
                 sold ? ui_str(ui, "Sells your store above what you keep as it comes in: about %d now for %d credits (price to %d), if your depots can move them", sold, credits, after)
                      : CLAY_STRING("Nothing to sell at that price now"),
                 FONT_SMALL, COLOR_MUTED);
        } else if (js_round(a->fc->bought[r].amount)) {
            text(ui, ui_str(ui, "Buying about %d a quarter for %d credits, a little each day", (int)js_round(-a->fc->bought[r].amount), (int)js_round(-a->fc->bought[r].credits)),
                 FONT_SMALL, COLOR_MUTED);
        }
    }
    bool depot = false;
    for (int i = 0; i < world_size(&g->world) && !depot; i++)
        depot = g->world.tiles[i].owner == g->player && g->world.tiles[i].building == B_DEPOT;
    if (!depot) text(ui, CLAY_STRING("Orders are carried out by trade depots. Build one to trade."), FONT_SMALL, COLOR_BAD);
}

/* --- Contracts ------------------------------------------------------------------------------- */

static const char *plural(App *a, int n, const char *word);

static const char *contract_terms(App *a, const Contract *c) {
    int market = trade_price(&a->game->market, c->res);
    return ui_str(&a->ui, "%s %d %s every %d days at %d credits (market %d).", c->supply ? "Deliver" : "Receive", c->amount, RESOURCES[c->res].lower, QUARTER_CYCLE, c->price, market)
        .chars;
}

static void active_contract(App *a, const Contract *c);

static void contract_box(App *a, const Contract *c, bool offer) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Faction *h = &g->factions[c->house];
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 6), .padding = CLAY_PADDING_ALL(ui_px(ui, 10))},
          .backgroundColor = cc(offer ? 0x1a212b : 0x161c24, 1),
          .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale),
          .border = {.color = cc(h->color, 0.8f), .width = {3, 0, 0, 0, 0}}}) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8)}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", h->name), FONT_BOLD, h->color); }
            if (offer) {
                int o = opinion_of(g, c->house, g->player);
                char until[48];
                date_text(c->expires, until, sizeof until);
                text(ui, ui_str(ui, "%s" DOT "open until %s", opinion_word(o), until), FONT_SMALL, COLOR_MUTED);
            } else {
                char due[48];
                date_text(contract_due_day(g, c), due, sizeof due);
                text(ui, ui_str(ui, "%s left" DOT "next due %s", plural(a, c->left, "settlement"), due), FONT_SMALL, COLOR_MUTED);
            }
        }
        text(ui, ui_str(ui, "%s%s", contract_terms(a, c), offer ? ui_str(ui, " %s.", plural(a, c->seasons, "settlement")).chars : ""), FONT_BODY, COLOR_TEXT);
        int penalty = (int)ceil(c->price * CONTRACT_SHORT_PENALTY);
        if (offer) {
            const char *good = RESOURCES[c->res].lower;
            int made = g->has_report ? g->report.produced[c->res] : 0, used = g->has_report ? g->report.consumed[c->res] : 0;
            text(ui, ui_str(ui, "Last quarter you made %d %s and used %d; you hold %d.", made, good, used, a->fc->stock_now[c->res]), FONT_SMALL, COLOR_MUTED);
            text(ui,
                 c->supply ? ui_str(ui, "Delivered a little each day through your trade depots, after the day's work and before your sell orders; settled every %d days from the day you accept. Each unit short costs %d credits and %s's goodwill.", QUARTER_CYCLE, penalty, h->name)
                           : ui_str(ui, "Arrives a little each day at your trade depots, before your buy orders, in time to use; settled every %d days from the day you accept. Each unit you can't take costs %d credits and goodwill.", QUARTER_CYCLE, penalty),
                 FONT_SMALL, COLOR_MUTED);
            const char *no = can_accept_offer(g, c->id);
            CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
                button(a, CLAY_STRING("Decline"), A_CONTRACT, CONTRACT_ARG(c->id, CT_DECLINE), true, BTN_NORMAL);
                button(a, CLAY_STRING("Accept"), A_CONTRACT, CONTRACT_ARG(c->id, CT_ACCEPT), !no, BTN_PRIMARY);
            }
            if (no) text(ui, ui_str(ui, "%s.", no), FONT_SMALL, COLOR_BAD);
        } else {
            active_contract(a, c);
        }
    }
}

/* An active contract: last season, and walking away. Inside its box. */
static void active_contract(App *a, const Contract *c) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Faction *h = &g->factions[c->house];
    const ContractLine *l = last_delivery(g, c->id);
    if (l)
        text(ui, ui_str(ui, "Last settled: %d of %d%s.", l->moved, l->due, l->penalty ? ui_str(ui, ", penalty %d credits", l->penalty).chars : ""), FONT_SMALL,
             l->moved < l->due ? COLOR_BAD : COLOR_MUTED);
    int fee = cancel_fee(c);
    if (a->cancel_ask == c->id) {
        text(ui, ui_str(ui, "Cancel? It costs %d credits and %s's goodwill.", fee, h->name), FONT_BODY, COLOR_BAD);
        const char *no = can_cancel_contract(g, c->id);
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, CLAY_STRING("Keep it"), A_CONTRACT, CONTRACT_ARG(c->id, CT_CANCEL_ASK), true, BTN_NORMAL);
            button(a, ui_str(ui, "Cancel (" MINUS "%d credits)", fee), A_CONTRACT, CONTRACT_ARG(c->id, CT_CANCEL), !no, BTN_DANGER);
        }
        if (no) text(ui, ui_str(ui, "%s.", no), FONT_SMALL, COLOR_BAD);
    } else {
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("Cancel contract"), A_CONTRACT, CONTRACT_ARG(c->id, CT_CANCEL_ASK), true, BTN_DANGER); }
    }
}

static void contracts_section(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    text(ui, CLAY_STRING("Contracts"), FONT_TITLE, COLOR_TEXT);
    if (!g->offer_count && !g->contract_count)
        text(ui, CLAY_STRING("The other houses will offer fixed-price deals here: steady income, but breaking them costs money and goodwill."), FONT_SMALL, COLOR_MUTED);
    if (g->offer_count) heading(ui, "Offers");
    for (int k = 0; k < g->offer_count; k++) contract_box(a, &g->offers[k], true);
    if (g->contract_count) heading(ui, "Active");
    for (int k = 0; k < g->contract_count; k++) contract_box(a, &g->contracts[k], false);
}

static void market(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Market *m = &g->market;
    SHEET_BEGIN(a, "Market", max_h) {
        text(ui, CLAY_STRING("Colony market"), FONT_TITLE, COLOR_TEXT);
        text(ui, CLAY_STRING("Trade at once, or leave standing orders: depots buy each morning and sell each evening. Every unit moves the price, and prices drift back day by day."),
             FONT_SMALL, COLOR_MUTED);
        contracts_section(a);
        divider(ui);
        text(ui, CLAY_STRING("Goods"), FONT_TITLE, COLOR_TEXT);
        for (int r = 0; r < RES_COUNT; r++) {
            if (!res_traded(r)) continue;
            int price = trade_price(m, r);
            int prev = m->history_len >= 2 ? (int)(m->history[r][m->history_len - 2] + 0.5f) : price;
            const MarketOrder *o = &player(g)->orders[r];
            Clay_ElementId bid = ui_add_button(ui, A_MARKET_OPEN, r, true);
            bool open = a->market_open == r;
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 8),
                             .padding = CLAY_PADDING_ALL(ui_px(ui, 10))},
                  .backgroundColor = cc(open ? 0x1a212b : 0x161c24, 1),
                  .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale)}) {
                CLAY({.id = bid, .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 10), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
                    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                        text(ui, ui_str(ui, "%s", RESOURCES[r].name), FONT_BOLD, COLOR_TEXT);
                        char orders[64] = "";
                        if (o->sell.on) snprintf(orders, sizeof orders, "selling at %d+", o->sell.limit);
                        if (o->buy.on) snprintf(orders + strlen(orders), sizeof orders - strlen(orders), "%sbuying up to %d", orders[0] ? DOT : "", o->buy.limit);
                        text(ui, ui_str(ui, "%d in store%s%s", a->fc->stock_now[r], orders[0] ? DOT : "", orders), FONT_SMALL, COLOR_MUTED);
                    }
                    UiChart *chart = ui_add_chart(ui);
                    if (chart) {
                        int n = m->history_len < UI_CHART_POINTS ? m->history_len : UI_CHART_POINTS;
                        memcpy(chart->values, &m->history[r][m->history_len - n], sizeof(float) * n);
                        chart->count = n;
                        chart->color = cc(price >= RESOURCES[r].base_price ? COLOR_GOOD : 0xff9f6b, 1);
                        CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(ui_px(ui, 70)), CLAY_SIZING_FIXED(ui_px(ui, 28))}}, .custom = {.customData = chart}}) {}
                    }
                    CLAY({.layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM, .childAlignment = {.x = CLAY_ALIGN_X_RIGHT},
                                     .sizing = {.width = CLAY_SIZING_FIXED(ui_px(ui, 56))}}}) {
                        text(ui, ui_str(ui, "%d", price), FONT_BOLD, COLOR_AMBER);
                        int d = price - prev;
                        text(ui, d ? ui_str(ui, "%s", signed_num(ui, d)) : CLAY_STRING("="), FONT_SMALL, d > 0 ? COLOR_GOOD : d < 0 ? COLOR_BAD : COLOR_MUTED);
                    }
                }
                if (open) order_editor(a, r);
            }
        }
    }
}

/* --- The season report ----------------------------------------------------------------------- */

static void report(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const SeasonReport *r = &g->report;
    char buf[512];
    SHEET_BEGIN(a, "Report", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                text(ui, quarter_str(ui, r->turn), FONT_TITLE, COLOR_AMBER);
                text(ui, CLAY_STRING("How the quarter went"), FONT_SMALL, COLOR_MUTED);
            }
            button(a, CLAY_STRING("Continue"), A_REPORT_CLOSE, 0, true, BTN_PRIMARY);
        }
        int delta = r->credits_after - r->credits_before;
        row2(ui, CLAY_STRING("Credits"), ui_str(ui, "%d" ARROW "%d (%s)", r->credits_before, r->credits_after, signed_num(ui, delta)),
             delta < 0 ? COLOR_BAD : COLOR_GOOD);
        if (r->finished_count) {
            buf[0] = 0;
            for (int k = 0; k < r->finished_count; k++)
                snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "%s%s", k ? ", " : "", BUILDINGS[r->finished[k]].name);
            row2(ui, CLAY_STRING("Finished"), ui_str(ui, "%s", buf), COLOR_TEXT);
        }
        int made[RES_COUNT];
        memcpy(made, r->produced, sizeof made);
        made[RES_POWER] = 0;
        if (amounts(buf, sizeof buf, made, true)) text(ui, ui_str(ui, "Made %s.", buf), FONT_BODY, COLOR_TEXT);
        int used[RES_COUNT];
        memcpy(used, r->consumed, sizeof used);
        used[RES_POWER] = 0;
        if (amounts(buf, sizeof buf, used, true)) text(ui, ui_str(ui, "Used %s.", buf), FONT_BODY, COLOR_MUTED);
        for (int k = 0; k < RES_COUNT; k++) {
            if (js_round(r->sold[k].amount))
                text(ui, ui_str(ui, "Sold %d %s for %d credits.", (int)js_round(r->sold[k].amount), RESOURCES[k].lower, (int)js_round(r->sold[k].credits)), FONT_BODY, COLOR_GOOD);
            if (js_round(r->bought[k].amount))
                text(ui, ui_str(ui, "Bought %d %s for %d credits.", (int)js_round(-r->bought[k].amount), RESOURCES[k].lower, (int)js_round(-r->bought[k].credits)), FONT_BODY, COLOR_TEXT);
        }
        for (int k = 0; k < r->contract_count; k++) {
            const ContractLine *l = &r->contracts[k];
            const char *house = g->factions[l->house].name, *good = RESOURCES[l->res].lower;
            Clay_String line = l->supply ? ui_str(ui, "Delivered %d of %d %s to %s", l->moved, l->due, good, house)
                                         : ui_str(ui, "Received %d of %d %s from %s", l->moved, l->due, good, house);
            if (l->moved) line = ui_str(ui, "%s for %d credits", line.chars, l->supply ? l->credits : -l->credits);
            text(ui, ui_str(ui, "%s%s%s.", line.chars, l->penalty ? ui_str(ui, ", penalty %d", l->penalty).chars : "", l->completed ? "; the contract is complete" : ""),
                 FONT_BODY, l->moved < l->due ? COLOR_BAD : COLOR_TEXT);
        }
        if (r->new_offers) text(ui, ui_str(ui, "%s a contract (Market tab).", r->new_offers == 1 ? "A house offers you" : "Houses offer you"), FONT_BODY, COLOR_AMBER);
        if (amounts(buf, sizeof buf, r->wasted, true)) text(ui, ui_str(ui, "Stores full, lost %s.", buf), FONT_BODY, COLOR_BAD);
        for (int k = 0; k < r->stopped_count; k++)
            text(ui, ui_str(ui, "%s stopped: %s.", BUILDINGS[r->stopped[k].building].name, r->stopped[k].reason), FONT_BODY, COLOR_BAD);
        if (r->family_count) {
            divider(ui);
            heading(ui, "The family");
            for (int k = 0; k < r->family_count; k++) text(ui, ui_str(ui, "%s", r->family[k]), FONT_BODY, COLOR_TEXT);
        }
        if (r->war_count) {
            divider(ui);
            heading(ui, "War");
            for (int k = 0; k < r->war_count; k++) text(ui, ui_str(ui, "%s", r->war[k]), FONT_BODY, COLOR_TEXT);
        }
        if (r->politics_count || r->influence) {
            divider(ui);
            heading(ui, "The council and the houses");
            for (int k = 0; k < r->politics_count; k++) text(ui, ui_str(ui, "%s", r->politics[k]), FONT_BODY, COLOR_TEXT);
            if (r->influence) row2(ui, CLAY_STRING("Influence"), ui_str(ui, "%s, now %d", signed_num(ui, r->influence), g->factions[g->player].influence), COLOR_TEXT);
        }
        double change = g->weave.last_change;
        /* Calm alone warms it a little each season: worth a line only when something more moved it. */
        bool moved = change >= 1.5 || change <= -0.5;
        if (r->weave_count || moved) {
            divider(ui);
            heading(ui, "The Weave");
            for (int k = 0; k < r->weave_count; k++) text(ui, ui_str(ui, "%s", r->weave[k]), FONT_BODY, COLOR_TEXT);
            if (moved)
                text(ui, ui_str(ui, "It is %s, %s.", weave_mood(weave_regard(g, g->player)), change > 0 ? "warming to you" : "turning against you"), FONT_BODY,
                     change > 0 ? COLOR_GOOD : COLOR_BAD);
        }
        if (r->clans_count) {
            divider(ui);
            heading(ui, "The Vael");
            for (int k = 0; k < r->clans_count; k++) text(ui, ui_str(ui, "%s", r->clans[k]), FONT_BODY, COLOR_TEXT);
        }
        divider(ui);
        heading(ui, "Colonists");
        const typeof(r->colonists) *c = &r->colonists;
        row2(ui, CLAY_STRING("Population"), ui_str(ui, "%d" ARROW "%d", c->before, c->after), c->after < c->before ? COLOR_BAD : COLOR_TEXT);
        if (c->born) text(ui, ui_str(ui, "%d born.", c->born), FONT_BODY, COLOR_GOOD);
        if (c->arrived) text(ui, ui_str(ui, "A survivor pod from the lost expedition came down: %d joined the colony.", c->arrived), FONT_BODY, COLOR_GOOD);
        if (c->left) text(ui, ui_str(ui, "%d left or died.", c->left), FONT_BODY, COLOR_BAD);
        if (c->food_eaten < c->food_needed) text(ui, ui_str(ui, "Hungry: %d food for %d needed.", c->food_eaten, c->food_needed), FONT_BODY, COLOR_BAD);
        buf[0] = 0;
        for (int k = 0; k < c->reason_count; k++) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "%s%s", k ? ", " : "", c->reasons[k]);
        row2(ui, CLAY_STRING("Mood"), ui_str(ui, "%d (%s)", c->mood, buf), c->mood < COL_STRIKE_MOOD ? COLOR_BAD : COLOR_TEXT);
        if (c->striking) text(ui, CLAY_STRING("Colonists struck this quarter."), FONT_BODY, COLOR_BAD);
        for (int k = 0; k < r->freight_count; k++)
            text(ui, ui_str(ui, "Roads carried %d of %d goods.", r->freight[k].used, r->freight[k].capacity), FONT_SMALL, COLOR_MUTED);
        divider(ui);
        heading(ui, "Prices next quarter");
        for (int k = 0; k < RES_COUNT; k++) {
            if (!res_traded(k)) continue;
            int d = r->price_change[k];
            row2(ui, ui_str(ui, "%s", RESOURCES[k].name), d ? ui_str(ui, "%d (%s)", r->price[k], signed_num(ui, d)) : ui_str(ui, "%d", r->price[k]),
                 d > 0 ? COLOR_GOOD : d < 0 ? COLOR_BAD : COLOR_TEXT);
        }
    }
}

static void menu(App *a, float max_h) {
    Ui *ui = &a->ui;
    SHEET_BEGIN(a, "MenuSheet", max_h) {
        text(ui, CLAY_STRING("Menu"), FONT_TITLE, COLOR_TEXT);
        bool weave = weave_campaign(a->game);
        text(ui, ui_str(ui, "Planet %s, seed %u. Your %s is saved after every move.", a->game->world.planet, a->game->world.seed, weave ? "campaign" : "colony"), FONT_SMALL,
             COLOR_MUTED);
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, feel_settings.sound ? CLAY_STRING("Sound: on") : CLAY_STRING("Sound: off"), A_SOUND, 0, true, BTN_NORMAL);
            button(a, feel_settings.vibration ? CLAY_STRING("Vibration: on") : CLAY_STRING("Vibration: off"), A_VIBRATION, 0, true, BTN_NORMAL);
        }
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            if (weave ? a->game->play.has_log : a->game->has_report) button(a, CLAY_STRING("Last report"), A_REPORT_OPEN, 0, true, BTN_NORMAL);
        }
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, CLAY_STRING("New campaign"), A_NEW_GAME, 0, true, BTN_DANGER);
            button(a, CLAY_STRING("Close"), A_MENU_CLOSE, 0, true, BTN_NORMAL);
        }
        text(ui, CLAY_STRING("A new campaign begins on a new planet, as a house or as the Weave; this one is lost."), FONT_SMALL, COLOR_MUTED);
#ifdef __EMSCRIPTEN__
        divider(ui);
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, CLAY_STRING("Android app"), A_LINK, 1, true, BTN_NORMAL);
            button(a, CLAY_STRING("Classic version"), A_LINK, 0, true, BTN_NORMAL);
        }
        text(ui, CLAY_STRING("The classic version is the game as it was before this one, with its own saves."), FONT_SMALL, COLOR_MUTED);
#endif
    }
}

/* --- The family ------------------------------------------------------------------------------ */

static void portrait_of(App *a, const Person *c, float size) {
    Ui *ui = &a->ui;
    UiPortrait *up = ui_add_portrait(ui);
    Clay_Sizing sz = {CLAY_SIZING_FIXED(ui_px(ui, size)), CLAY_SIZING_FIXED(ui_px(ui, size))};
    if (!up) {
        CLAY({.layout = {.sizing = sz}}) {}
        return;
    }
    memcpy(up->p.genes, c->genes, sizeof up->p.genes);
    up->p.sex = c->sex;
    int age = age_of(c, a->game->turn);
    up->p.age = (uint8_t)(age < 0 ? 0 : age > 255 ? 255 : age);
    up->p.holo = c->fate == FATE_UPLOADED;
    up->p.gone = !alive(c) && !up->p.holo;
    up->p.own_house = c->house == a->game->player;
    up->p.vael = clan_of(c) >= 0;
    up->p.metal = is_robot(c);
    CLAY({.layout = {.sizing = sz}, .custom = {.customData = up}}) {}
}

static const char *person_name(App *a, const Person *c) {
    char name[48];
    full_name(a->game, c, name, sizeof name);
    return ui_str(&a->ui, "%s", name).chars;
}

/* "52 · head of the house · married to Ilan · engineer" */
static const char *subtitle(App *a, int id) {
    const Game *g = a->game;
    const Person *c = &g->people[id];
    int age = age_of(c, g->day);
    if (!alive(c)) return ui_str(&a->ui, "%s at %d", c->fate == FATE_UPLOADED ? "Uploaded mind" : "Died", age).chars;
    char out[192];
    snprintf(out, sizeof out, "%d", age);
    if (is_robot(c)) snprintf(out + strlen(out), sizeof out - strlen(out), DOT "robot body, worn %d%%", c->wear);
    if (c->household >= 0 && id == g->factions[c->household].head) snprintf(out + strlen(out), sizeof out - strlen(out), DOT "head of the house");
    int clan = clan_of(c);
    if (clan >= 0 && clan_alive(g, clan) && id == g->clans[clan].head) snprintf(out + strlen(out), sizeof out - strlen(out), DOT "leader of the clan");
    if (c->spouse >= 0) {
        const Person *s = &g->people[c->spouse];
        snprintf(out + strlen(out), sizeof out - strlen(out), DOT "%s %s", alive(s) ? "married to" : "widowed by", s->name);
    }
    if (c->education >= 0) snprintf(out + strlen(out), sizeof out - strlen(out), DOT "%s", EDUCATION[c->education].name);
    char belief[24];
    snprintf(belief, sizeof belief, "%s", clan >= 0 ? VAEL_WAYS[c->belief % WAY_COUNT].name : AGENDAS[c->belief].name);
    belief[0] = (char)(belief[0] + 32);
    snprintf(out + strlen(out), sizeof out - strlen(out), DOT "%s", belief);
    return ui_str(&a->ui, "%s", out).chars;
}

static const char *trait_list(App *a, const Person *c) {
    char out[192] = "";
    for (int t = 0; t < TRAIT_COUNT; t++)
        if (has_trait(c, t)) snprintf(out + strlen(out), sizeof out - strlen(out), "%s%s", out[0] ? ", " : "", TRAITS[t].name);
    return ui_str(&a->ui, "%s", out).chars;
}

/* A tappable row: portrait, name, and a line about them. */
static void person_row(App *a, int id, const char *note) {
    Ui *ui = &a->ui;
    const Person *c = &a->game->people[id];
    Clay_ElementId bid = ui_add_button(ui, A_PERSON, id, true);
    CLAY({.id = bid,
          .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                     .padding = CLAY_PADDING_ALL(ui_px(ui, 6)),
                     .childGap = ui_px(ui, 10),
                     .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = cc(COLOR_BUTTON_HOVER, Clay_PointerOver(bid) ? 0.6f : 0),
          .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale)}) {
        portrait_of(a, c, 48);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
            text(ui, ui_str(ui, "%s", person_name(a, c)), FONT_BOLD, COLOR_TEXT);
            text(ui, ui_str(ui, "%s", note ? note : subtitle(a, id)), FONT_SMALL, COLOR_MUTED);
            const char *traits = trait_list(a, c);
            if (traits[0]) text(ui, ui_str(ui, "%s", traits), FONT_SMALL, COLOR_MUTED);
        }
    }
}

static void skill_bars(App *a, const int *skills) {
    Ui *ui = &a->ui;
    for (int s = 0; s < SKILL_COUNT; s++) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_FIXED(ui_px(ui, 84))}}}) { text(ui, ui_str(ui, "%s", SKILLS[s].name), FONT_SMALL, COLOR_MUTED); }
            CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(ui_px(ui, 8))}},
                  .backgroundColor = cc(COLOR_BUTTON, 1),
                  .cornerRadius = CLAY_CORNER_RADIUS(4 * ui->scale)}) {
                float share = skills[s] / (float)MAX_SKILL;
                if (share > 0)
                    CLAY({.layout = {.sizing = {CLAY_SIZING_PERCENT(share > 1 ? 1 : share), CLAY_SIZING_GROW(0)}},
                          .backgroundColor = cc(COLOR_AMBER, 1),
                          .cornerRadius = CLAY_CORNER_RADIUS(4 * ui->scale)}) {}
            }
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_FIXED(ui_px(ui, 24))}, .childAlignment = {.x = CLAY_ALIGN_X_RIGHT}}}) {
                text(ui, ui_str(ui, "%d", skills[s]), FONT_BOLD, COLOR_TEXT);
            }
        }
    }
}

/* --- The court ------------------------------------------------------------------------------ */

static const char *plural(App *a, int n, const char *word);
static void option_button(App *a, int action, int arg, const char *name, const char *cost, const char *detail, const char *why);

static const char *post_lower(App *a, Post p) {
    char name[96];
    post_name(a->game, p, name, sizeof name);
    if (name[0] >= 'A' && name[0] <= 'Z') name[0] = (char)(name[0] + 32);
    return ui_str(&a->ui, "%s", name).chars;
}

static const char *best_skill_text(App *a, const Person *c) {
    int s[SKILL_COUNT], best = 0;
    effective_skills(c, s);
    for (int k = 1; k < SKILL_COUNT; k++)
        if (s[k] > s[best]) best = k;
    return ui_str(&a->ui, "%s %d", SKILLS[best].name, s[best]).chars;
}

static bool in_list(const int *list, int n, int who) {
    for (int k = 0; k < n; k++)
        if (list[k] == who) return true;
    return false;
}

/* Whether you could give this person a post now: free family, or a notable looking for a place. */
static bool free_for_you(const Game *g, int who) {
    const Person *c = &g->people[who];
    if (c->seeking >= 0 && c->employer < 0 && alive(c)) return true;
    int fam[PEOPLE_MAX], n = free_family(g, g->player, fam);
    return in_list(fam, n, who);
}

/* "Minister of the treasury · 12 cr a quarter · loyal" */
static const char *courtier_note(App *a, int who) {
    const Game *g = a->game;
    const Person *c = &g->people[who];
    char post[96];
    post_name(g, post_of(c), post, sizeof post);
    if (in_family(g, who, c->employer)) return ui_str(&a->ui, "%s" DOT "family, unpaid", post).chars;
    return ui_str(&a->ui, "%s" DOT "%d cr a quarter" DOT "%s", post, wage_of(g, who), loyalty_word(g, who)).chars;
}

static void court_section(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    heading(ui, "Court");
    text(ui, CLAY_STRING("Ministers run an area in place of the head; directors run a building and governors an outpost; envoys and spies go to the other houses. "
                         "Family serve for nothing, notables ask a wage."),
         FONT_SMALL, COLOR_MUTED);
    int list[COURT_MAX], n = courtiers(g, g->player, list);
    for (int k = 0; k < n; k++) {
        int who = list[k];
        person_row(a, who, courtier_note(a, who));
        CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {ui_px(ui, 64), 0, 0, ui_px(ui, 4)}}}) {
            button(a, CLAY_STRING("Change post"), A_POST_PICK, who, true, BTN_QUIET);
            button(a, in_family(g, who, g->player) ? CLAY_STRING("Step down") : CLAY_STRING("Dismiss"), A_DISMISS, who, true, BTN_QUIET);
        }
    }
    if (!n) text(ui, CLAY_STRING("No one holds a post yet."), FONT_BODY, COLOR_MUTED);
    int bill = wage_bill(g, g->player);
    if (bill) text(ui, ui_str(ui, "Wages: %d credits a quarter. Unpaid or underpaid, notables grow restless and leave.", bill), FONT_SMALL, COLOR_AMBER);
    int fam[PEOPLE_MAX], nf = free_family(g, g->player, fam);
    if (nf) {
        heading(ui, "Family free to serve");
        for (int k = 0; k < nf; k++) {
            const Person *c = &g->people[fam[k]];
            option_button(a, A_POST_PICK, fam[k], ui_str(ui, "%s", person_name(a, c)).chars, "unpaid",
                          ui_str(ui, "%d" DOT "best at %s. Choose a post.", age_of(c, g->day), best_skill_text(a, c)).chars, NULL);
        }
    }
    int seek[PEOPLE_MAX], ns = seekers(g, seek);
    heading(ui, "Notables looking for a place");
    for (int k = 0; k < ns; k++) {
        const Person *c = &g->people[seek[k]];
        int left = SEEKER_DAYS - (g->day - c->seeking);
        char span[32];
        span_text(left, span, sizeof span);
        person_row(a, seek[k],
                   ui_str(ui, "%d" DOT "best at %s" DOT "asks %d cr a quarter" DOT "%s", age_of(c, g->day), best_skill_text(a, c), fair_wage(c),
                          left <= 30 ? "leaves soon" : ui_str(ui, "%s left", span).chars)
                       .chars);
        CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {ui_px(ui, 64), 0, 0, ui_px(ui, 4)}}}) {
            button(a, CLAY_STRING("Choose a post"), A_POST_PICK, seek[k], true, BTN_QUIET);
        }
    }
    if (!ns) text(ui, CLAY_STRING("No one is looking for a place this quarter."), FONT_BODY, COLOR_MUTED);
}

/* A post a person could take, with what it does for you. */
static const char *post_detail(App *a, int who, Post p) {
    const Game *g = a->game;
    switch (p.kind) {
    case POST_ENVOY: return ui_str(&a->ui, "%s They think %s of you.", POST_TEXT[p.kind], signed_num(&a->ui, opinion_of(g, p.arg, g->player))).chars;
    case POST_SPY: {
        /* The chance as it would be with this spy in place. */
        Game *x = a->scratch;
        memcpy(x, g, sizeof *x);
        appoint_in(x, x->player, who, p);
        return ui_str(&a->ui, "%s %d%% a quarter to be caught.", POST_TEXT[p.kind], (int)(caught_chance(x, who) * 100 + 0.5)).chars;
    }
    case POST_MINISTER: {
        HouseEffects now;
        house_effects(g, g->player, &now);
        int s[SKILL_COUNT];
        effective_skills(&g->people[who], s);
        int run = s[p.arg] + (int)(now.skills[p.arg] * HEAD_SHARE);
        if (run > MAX_SKILL) run = MAX_SKILL;
        if (run > now.skills[p.arg])
            return ui_str(&a->ui, "Your house's %s goes from %d to %d. %s", SKILLS[p.arg].lower, now.skills[p.arg], run, SKILLS[p.arg].effect).chars;
        return ui_str(&a->ui, "No better than your house's %s now (%d).", SKILLS[p.arg].lower, now.skills[p.arg]).chars;
    }
    default: return POST_TEXT[p.kind];
    }
}

static void post_picker(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int who = a->post_for;
    const Person *c = &g->people[who];
    SHEET_BEGIN(a, "Posts", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 12), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            portrait_of(a, c, 56);
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                text(ui, ui_str(ui, "A post for %s", c->name), FONT_TITLE, COLOR_TEXT);
                bool family = c->household == g->player;
                if (c->employer == g->player && c->post) text(ui, ui_str(ui, "Now %s", post_lower(a, post_of(c))), FONT_SMALL, COLOR_MUTED);
                else if (family) text(ui, CLAY_STRING("Family serve for nothing."), FONT_SMALL, COLOR_MUTED);
                else text(ui, ui_str(ui, "Asks %d credits a quarter.", fair_wage(c)), FONT_SMALL, COLOR_AMBER);
            }
            button(a, CLAY_STRING("Close"), A_POST_CLOSE, 0, true, BTN_NORMAL);
        }
        static Post posts[MAP_MAX_TILES / 4];
        int n = open_posts(g, g->player, posts, (int)(sizeof posts / sizeof posts[0]));
        /* Best suited first. */
        int skill[MAP_MAX_TILES / 4];
        for (int k = 0; k < n; k++) skill[k] = skill_at(c, posts[k]);
        for (int x = 1; x < n; x++)
            for (int y = x; y > 0 && skill[y] > skill[y - 1]; y--) {
                Post tp = posts[y];
                posts[y] = posts[y - 1], posts[y - 1] = tp;
                int ts = skill[y];
                skill[y] = skill[y - 1], skill[y - 1] = ts;
            }
        int shown = 0;
        for (int k = 0; k < n && shown < 40; k++, shown++) {
            char name[96];
            post_name(g, posts[k], name, sizeof name);
            option_button(a, A_APPOINT, posts[k].kind * 65536 + posts[k].arg, name, ui_str(ui, "%s %d", SKILLS[post_skill(posts[k])].name, skill[k]).chars,
                          post_detail(a, who, posts[k]), can_appoint(g, g->player, who, posts[k]));
        }
        if (!n) text(ui, CLAY_STRING("Every post is filled."), FONT_BODY, COLOR_MUTED);
    }
}

static int percent_of(double f) { return (int)(f < 0 ? -f * 100 + 0.5 : f * 100 + 0.5); }

static void family(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int lead = player(g)->head;
    SHEET_BEGIN(a, "Family", max_h) {
        if (lead >= 0) {
            const Person *h = &g->people[lead];
            heading(ui, "Head of the house");
            Clay_ElementId bid = ui_add_button(ui, A_PERSON, lead, true);
            CLAY({.id = bid,
                  .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 14), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
                  .backgroundColor = cc(COLOR_BUTTON_HOVER, Clay_PointerOver(bid) ? 0.6f : 0),
                  .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale)}) {
                portrait_of(a, h, 88);
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 4)}}) {
                    text(ui, ui_str(ui, "%s", person_name(a, h)), FONT_TITLE, COLOR_TEXT);
                    text(ui, ui_str(ui, "%s", subtitle(a, lead)), FONT_SMALL, COLOR_MUTED);
                    const char *traits = trait_list(a, h);
                    text(ui, ui_str(ui, "%s", traits[0] ? traits : "No traits"), FONT_BODY, COLOR_TEXT);
                }
            }
            HouseEffects fx;
            house_effects(g, g->player, &fx);
            skill_bars(a, fx.skills);
            bool advisors = false;
            for (int k = 0; k < g->people_count; k++) advisors |= g->people[k].household == g->player && g->people[k].fate == FATE_UPLOADED;
            if (advisors) text(ui, CLAY_STRING("Skills include half of each uploaded ancestor's."), FONT_SMALL, COLOR_TEAL);
            bool ministers = false;
            for (int s = 0; s < SKILL_COUNT; s++) ministers |= minister_of(g, g->player, s) >= 0;
            if (ministers) text(ui, CLAY_STRING("Where a minister serves, the area runs on the minister's skill and a third of the head's."), FONT_SMALL, COLOR_TEAL);
            heading(ui, "Effect on the colony");
            int lines = 0;
            if (fx.build_factor < 1) lines++, text(ui, ui_str(ui, "Buildings and roads %d%% cheaper", percent_of(1 - fx.build_factor)), FONT_BODY, COLOR_TEXT);
            if (fx.sell_factor > 1)
                lines++, text(ui, ui_str(ui, "Market sales +%d%%, purchases " MINUS "%d%%", percent_of(fx.sell_factor - 1), percent_of(1 - fx.buy_factor)), FONT_BODY,
                              COLOR_TEXT);
            if (fx.upgrade_factor < 1) lines++, text(ui, ui_str(ui, "Automation upgrades %d%% cheaper", percent_of(1 - fx.upgrade_factor)), FONT_BODY, COLOR_TEXT);
            if (fx.mood) lines++, text(ui, ui_str(ui, "Colonist mood %s", signed_num(ui, fx.mood)), FONT_BODY, COLOR_TEXT);
            if (!lines) text(ui, CLAY_STRING("None yet."), FONT_BODY, COLOR_MUTED);
            int heir = find_heir(g, lead);
            if (heir >= 0) text(ui, ui_str(ui, "Heir: %s, %d.", person_name(a, &g->people[heir]), age_of(&g->people[heir], g->day)), FONT_BODY, COLOR_MUTED);
            else text(ui, CLAY_STRING("No heir! If the head dies, the line ends."), FONT_BOLD, COLOR_BAD);
            divider(ui);
        }
        heading(ui, "Family");
        /* Eldest first. */
        int order[PEOPLE_MAX], n = 0;
        for (int k = 0; k < g->people_count; k++)
            if (k != lead && g->people[k].household == g->player && alive(&g->people[k])) order[n++] = k;
        for (int x = 1; x < n; x++)
            for (int y = x; y > 0 && g->people[order[y]].born < g->people[order[y - 1]].born; y--) {
                int t = order[y];
                order[y] = order[y - 1];
                order[y - 1] = t;
            }
        for (int k = 0; k < n; k++) person_row(a, order[k], NULL);
        if (!n) text(ui, CLAY_STRING("No one else is left."), FONT_BODY, COLOR_MUTED);
        text(ui, ui_str(ui, "Children come of age at %d and choose a teacher. Adults can marry into the colony's notable families.", ADULT_AGE), FONT_SMALL,
             COLOR_MUTED);
        divider(ui);
        court_section(a);
        /* The dead, most recent first. */
        n = 0;
        for (int k = 0; k < g->people_count; k++)
            if (g->people[k].household == g->player && !alive(&g->people[k])) order[n++] = k;
        for (int x = 1; x < n; x++)
            for (int y = x; y > 0 && g->people[order[y]].died > g->people[order[y - 1]].died; y--) {
                int t = order[y];
                order[y] = order[y - 1];
                order[y - 1] = t;
            }
        if (n) {
            divider(ui);
            heading(ui, "Ancestors");
            for (int k = 0; k < n; k++) person_row(a, order[k], NULL);
        }
        divider(ui);
        heading(ui, "Chronicle");
        int shown = 0;
        for (int k = g->chronicle_count - 1; k >= 0 && shown < 40; k--, shown++) {
            const ChronicleEntry *e = chronicle_at(g, k);
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                text(ui, date_str(ui, e->day), FONT_SMALL, COLOR_MUTED);
                text(ui, ui_str(ui, "%s", e->text), FONT_BODY, COLOR_TEXT);
            }
        }
    }
}

static void character(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int id = a->person;
    const Person *c = &g->people[id];
    SHEET_BEGIN(a, "Person", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 14), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            portrait_of(a, c, 96);
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 4)}}) {
                text(ui, ui_str(ui, "%s", person_name(a, c)), FONT_TITLE, COLOR_TEXT);
                text(ui, ui_str(ui, "%s", subtitle(a, id)), FONT_SMALL, COLOR_MUTED);
                if (c->house == HOUSE_COLONY) text(ui, CLAY_STRING("Born to the colony"), FONT_SMALL, COLOR_MUTED);
                if (clan_of(c) >= 0) text(ui, ui_str(ui, "Vael, of %s%s", g->clans[clan_of(c)].name, g->clans[clan_of(c)].gone ? ", driven from its village" : ""), FONT_SMALL, COLOR_VAEL);
                if (c->household >= 0 && c->household != g->player)
                    text(ui, ui_str(ui, "Of %s", g->factions[c->household].name), FONT_SMALL, g->factions[c->household].color);
            }
            button(a, CLAY_STRING("Close"), A_PERSON_CLOSE, 0, true, BTN_NORMAL);
        }
        /* The court. */
        if (alive(c) && c->employer >= 0 && c->post) {
            if (c->employer == g->player) text(ui, ui_str(ui, "At your court: %s", courtier_note(a, id)), FONT_BODY, COLOR_TEAL);
            else text(ui, ui_str(ui, "Serves %s: %s", g->factions[c->employer].name, post_lower(a, post_of(c))), FONT_BODY, g->factions[c->employer].color);
        } else if (alive(c) && c->seeking >= 0) {
            text(ui, ui_str(ui, "Looking for a place at court: asks %d credits a quarter.", fair_wage(c)), FONT_BODY, COLOR_AMBER);
        }
        if (alive(c) && (free_for_you(g, id) || (c->employer == g->player && c->post))) {
            bool mine = c->employer == g->player && c->post;
            CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
                button(a, mine ? CLAY_STRING("Change post") : CLAY_STRING("Give a post"), A_POST_PICK, id, true, BTN_NORMAL);
                if (mine) button(a, in_family(g, id, g->player) ? CLAY_STRING("Step down") : CLAY_STRING("Dismiss"), A_DISMISS, id, true, BTN_NORMAL);
            }
        }
        if (alive(c) && c->household == g->player && c->fate == FATE_NONE && !has_trait(c, TR_TOUCHED) && c->exposure >= 1)
            text(ui, ui_str(ui, "Spores breathed: %d of %d. At %d the Weave speaks through them.", (int)c->exposure, SPORES_PERSON_TOUCHED_AT, SPORES_PERSON_TOUCHED_AT),
                 FONT_SMALL, COLOR_WEAVE);
        if (is_robot(c))
            text(ui, ui_str(ui, "In a robot body, worn %d%%. It takes %d machine part a quarter (%d in store); without one it wears %d%% a quarter, and at %d%% it fails.", c->wear,
                            ROBOT_PARTS_PER_SEASON, parts_in_store(g), ROBOT_WEAR_UNFED, ROBOT_FAIL_AT),
                 FONT_SMALL, COLOR_AMBER);
        heading(ui, "Traits");
        int traits = 0;
        for (int t = 0; t < TRAIT_COUNT; t++) {
            if (!has_trait(c, t)) continue;
            traits++;
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
                text(ui, ui_str(ui, "%s" DOT "%s", TRAITS[t].name, TRAITS[t].description), FONT_BODY, COLOR_TEXT);
            }
        }
        if (!traits) text(ui, CLAY_STRING("None"), FONT_BODY, COLOR_MUTED);
        heading(ui, "Skills");
        int skills[SKILL_COUNT];
        effective_skills(c, skills);
        skill_bars(a, skills);
        if (c->fate == FATE_UPLOADED) text(ui, CLAY_STRING("Advises the head of the house with half of these skills."), FONT_BODY, COLOR_TEAL);
        if (alive(c) && c->household == g->player) {
            const char *why = can_seek_match(g, id);
            bool show = !why || (strcmp(why, "Already married") && strcmp(why, "Too young to marry") && strcmp(why, "Past the age of matches"));
            if (show) {
                CLAY({.layout = {.childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
                    button(a, ui_str(ui, "Find a match" DOT "%d cr", MATCHMAKER_FEE), A_MATCH, id, !why, BTN_NORMAL);
                }
                if (why) text(ui, ui_str(ui, "%s", why), FONT_SMALL, COLOR_MUTED);
                else text(ui, CLAY_STRING("A matchmaker finds a specialist from the colony's notable families. You can still say no."), FONT_SMALL, COLOR_MUTED);
            }
        }
        /* Kin. */
        bool any = c->spouse >= 0 || c->parents[0] >= 0 || c->parents[1] >= 0;
        for (int k = 0; k < g->people_count && !any; k++) any = g->people[k].parents[0] == id || g->people[k].parents[1] == id;
        if (any) {
            heading(ui, "Kin");
            for (int p = 0; p < 2; p++)
                if (c->parents[p] >= 0)
                    person_row(a, c->parents[p], ui_str(ui, "%s" DOT "%s", g->people[c->parents[p]].sex == SEX_F ? "Mother" : "Father", subtitle(a, c->parents[p])).chars);
            if (c->spouse >= 0)
                person_row(a, c->spouse, ui_str(ui, "%s" DOT "%s", g->people[c->spouse].sex == SEX_F ? "Wife" : "Husband", subtitle(a, c->spouse)).chars);
            for (int k = 0; k < g->people_count; k++)
                if (g->people[k].parents[0] == id || g->people[k].parents[1] == id)
                    person_row(a, k, ui_str(ui, "%s" DOT "%s", g->people[k].sex == SEX_F ? "Daughter" : "Son", subtitle(a, k)).chars);
        }
    }
}

/* A choice on a card: what it is, everything it does, and why it can't be taken. */
static void choice_button(App *a, int k) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const PendingEvent *e = &g->events[0];
    const Choice *c = &e->choices[k];
    const char *why = choice_blocked(g, k);
    char lines[320];
    describe_choice(g, e, c, lines, sizeof lines);
    Clay_ElementId id = ui_add_button(ui, A_CHOOSE, k, !why);
    float alpha = why ? 0.5f : 1;
    CLAY({.id = id,
          .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                     .layoutDirection = CLAY_TOP_TO_BOTTOM,
                     .padding = {ui_px(ui, 14), ui_px(ui, 14), ui_px(ui, 10), ui_px(ui, 10)},
                     .childGap = ui_px(ui, 3)},
          .backgroundColor = cc(!why && Clay_PointerOver(id) ? COLOR_BUTTON_HOVER : COLOR_BUTTON, alpha),
          .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale),
          .border = {.color = cc(COLOR_PANEL_EDGE, alpha), .width = {1, 1, 1, 1, 0}}}) {
        CLAY_TEXT(ui_str(ui, "%s", c->label), CLAY_TEXT_CONFIG({.fontId = FONT_BOLD, .textColor = cc(COLOR_TEXT, alpha)}));
        if (lines[0]) CLAY_TEXT(ui_str(ui, "%s", lines), CLAY_TEXT_CONFIG({.fontId = FONT_SMALL, .textColor = cc(COLOR_MUTED, alpha)}));
        if (why) text(ui, ui_str(ui, "%s", why), FONT_SMALL, COLOR_BAD);
    }
}

static bool about_a_person(int def) {
    return def == EV_FATE || def == EV_EDUCATION || def == EV_ILLNESS || def == EV_PROPOSAL || def == EV_PRODIGY || def == EV_ANCESTOR || def == EV_WAR || def == EV_DEAL ||
           def == EV_CALL || def == EV_COMMUNE || def == EV_TOUCHED_VISION;
}

static void portrait_with_name(App *a, const Person *c, float size, bool bold) {
    Ui *ui = &a->ui;
    CLAY({.layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 4), .childAlignment = {.x = CLAY_ALIGN_X_CENTER}}}) {
        portrait_of(a, c, size);
        text(ui, ui_str(ui, "%s", c->name), bold ? FONT_BOLD : FONT_SMALL, bold ? COLOR_TEXT : COLOR_MUTED);
    }
}

/* How each member will vote on a motion, before you have your say. */
static void council_votes(App *a, const Motion *m) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    static const char *VOTE[] = {"against", "abstains", "for"};
    for (int f = 0; f < FACTION_MAX; f++) {
        if (!m->votes[f].seats) continue;
        int v = m->votes[f].vote;
        bool w = m->votes[f].wavering && f != m->proposer;
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", g->factions[f].name), FONT_SMALL, g->factions[f].color); }
            text(ui, ui_str(ui, "%d seat%s" DOT "%s%s", m->votes[f].seats, m->votes[f].seats == 1 ? "" : "s", VOTE[v + 1], w ? ", wavering" : ""), FONT_SMALL,
                 v > 0 ? COLOR_GOOD : v < 0 ? COLOR_BAD : COLOR_MUTED);
        }
    }
    if (m->player_seats) text(ui, ui_str(ui, "Your house has %d seat%s.", m->player_seats, m->player_seats == 1 ? "" : "s"), FONT_SMALL, COLOR_MUTED);
}

static void event_card(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const PendingEvent *e = &g->events[0];
    const Person *subject = e->subject >= 0 && e->subject < g->people_count && about_a_person(e->def) ? &g->people[e->subject] : NULL;
    /* A clan's card shows its leader; an elder's offer, the pupil. */
    bool from_clan = e->def >= EV_CLAN_RAID && e->def <= EV_CLAN_HEALERS && e->subject >= 0 && e->subject < g->clan_count;
    if (from_clan) subject = e->def == EV_CLAN_TEACHER && e->heir >= 0 ? &g->people[e->heir] : g->clans[e->subject].head >= 0 ? &g->people[g->clans[e->subject].head] : NULL;
    SHEET_BEGIN(a, "Event", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                if (g->event_count > 1) text(ui, ui_str(ui, "%d matters wait for you", g->event_count), FONT_SMALL, COLOR_MUTED);
                text(ui, ui_str(ui, "%s", e->title), FONT_TITLE, COLOR_AMBER);
            }
            button(a, CLAY_STRING("Later"), A_EVENTS_CLOSE, 0, true, BTN_QUIET);
        }
        if (subject) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 14), .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}}}) {
                if (from_clan) {
                    portrait_with_name(a, subject, 72, true);
                } else if (e->heir >= 0) {
                    portrait_with_name(a, subject, 64, false);
                    text(ui, CLAY_STRING("\xe2\x86\x92"), FONT_TITLE, COLOR_MUTED);
                    portrait_with_name(a, &g->people[e->heir], 80, true);
                } else if (e->def == EV_PROPOSAL) {
                    portrait_with_name(a, subject, 64, true);
                    text(ui, CLAY_STRING("&"), FONT_TITLE, COLOR_MUTED);
                    portrait_with_name(a, &e->suitor, 64, true);
                } else {
                    portrait_of(a, subject, 72);
                }
            }
        }
        text(ui, ui_str(ui, "%s", e->text), FONT_BODY, COLOR_TEXT);
        if (e->heir >= 0 && !from_clan) {
            const Person *h = &g->people[e->heir];
            const char *traits = trait_list(a, h);
            text(ui, ui_str(ui, "%s, %d", h->name, age_of(h, g->day)), FONT_BOLD, COLOR_TEXT);
            text(ui, ui_str(ui, "%s", traits[0] ? traits : "No traits yet"), FONT_SMALL, COLOR_MUTED);
        }
        if (e->def == EV_PROPOSAL) {
            int skills[SKILL_COUNT];
            effective_skills(&e->suitor, skills);
            char buf[160] = "";
            for (int s = 0; s < SKILL_COUNT; s++) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "%s%s %d", s ? DOT : "", SKILLS[s].name, skills[s]);
            text(ui, ui_str(ui, "%s", buf), FONT_SMALL, COLOR_MUTED);
        }
        if (e->def == EV_COUNCIL) council_votes(a, &e->motion);
        for (int k = 0; k < e->choice_count; k++) choice_button(a, k);
    }
}

static void game_over(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    bool weave = weave_campaign(g);
    SHEET_BEGIN(a, "Over", max_h) {
        text(ui, weave ? CLAY_STRING("The Weave is dead") : CLAY_STRING("The end of the house"), FONT_TITLE, weave ? COLOR_TEAL : COLOR_AMBER);
        text(ui, ui_str(ui, "%s", g->over_reason), FONT_BODY, COLOR_TEXT);
        if (weave) text(ui, ui_str(ui, "The Weave endured the newcomers %d years.", years_played(g)), FONT_BODY, COLOR_MUTED);
        else text(ui, ui_str(ui, "The house lasted %d years and ended with %d credits.", g->turn / 4, player_c(g)->credits), FONT_BODY, COLOR_MUTED);
        heading(ui, "Last pages of the chronicle");
        for (int k = g->chronicle_count > 8 ? g->chronicle_count - 8 : 0; k < g->chronicle_count; k++)
            text(ui, ui_str(ui, "%s", chronicle_at(g, k)->text), FONT_BODY, COLOR_TEXT);
        for (int k = 0; k < g->people_count; k++)
            if (g->people[k].household == g->player && g->people[k].fate == FATE_UPLOADED) {
                text(ui, ui_str(ui, "%s still hums in the archive, advising no one.", person_name(a, &g->people[k])), FONT_BODY, COLOR_TEAL);
                break;
            }
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("New campaign"), A_NEW_GAME, 0, true, BTN_PRIMARY); }
    }
}

/* --- The other houses ------------------------------------------------------------------------- */

static const char *wealth_word(int credits) {
    return credits >= 4000 ? "flush" : credits >= 2500 ? "rich" : credits >= 1200 ? "steady" : credits >= 400 ? "tight" : "poor";
}

static int buildings_of(const Game *g, int f) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++) n += g->world.tiles[i].owner == f && g->world.tiles[i].building;
    return n;
}

static const char *agenda_lower(App *a, int belief) {
    Clay_String s = ui_str(&a->ui, "%s", AGENDAS[belief].name);
    ((char *)s.chars)[0] = (char)(s.chars[0] + 32);
    return s.chars;
}

/* A stat: a big value over a small label. */
static void stat(App *a, const char *value, const char *label) {
    Ui *ui = &a->ui;
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .padding = CLAY_PADDING_ALL(ui_px(ui, 8))},
          .backgroundColor = cc(COLOR_BUTTON, 1),
          .cornerRadius = CLAY_CORNER_RADIUS(8 * ui->scale)}) {
        chip(ui, ui_str(ui, "%s", value), FONT_BOLD, COLOR_TEXT);
        chip(ui, ui_str(ui, "%s", label), FONT_SMALL, COLOR_MUTED);
    }
}

/* "Backed by Volkov, Takeda. Opposed by Ferreira." */
static const char *supporters(App *a, int law, int option) {
    Game *g = a->game;
    char fans[160] = "", foes[160] = "";
    for (int f = 0; f < g->faction_count; f++) {
        if (f == g->player || !g->factions[f].used || g->factions[f].gone) continue;
        int p = law_preference(g, f, law, option);
        const char *name = g->factions[f].name + (strncmp(g->factions[f].name, "House ", 6) == 0 ? 6 : 0);
        char *to = p > 0 ? fans : p < 0 ? foes : NULL;
        if (to) snprintf(to + strlen(to), 160 - strlen(to), "%s%s", to[0] ? ", " : "", name);
    }
    return ui_str(&a->ui, "%s%s%s%s%s%s", fans[0] ? "Backed by " : "", fans, fans[0] ? ". " : "", foes[0] ? "Opposed by " : "", foes, foes[0] ? "." : "").chars;
}

static void council(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Faction *me = player_c(g);
    text(ui, CLAY_STRING("The council"), FONT_TITLE, COLOR_TEXT);
    int session = next_session(g->day);
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
        stat(a, ui_str(ui, "%d/%d", seats_of(g, g->player), total_seats(g)).chars, "your seats");
        stat(a, ui_str(ui, "%d (+%d)", me->influence, influence_income(g, g->player)).chars, "influence");
        stat(a, date_str(ui, session).chars, "next session");
    }
    text(ui, ui_str(ui, "Seats come from credits, land and influence (up to %d). Every 1 March the council votes on one law. Proposing a change costs %d influence; lobbying wavering houses during a vote costs %d.", SEAT_CAP, PROPOSE_COST, LOBBY_COST), FONT_SMALL, COLOR_MUTED);
    if (!me->member)
        text(ui, CLAY_STRING("Outside the federation, your house has no seat on the council and cannot propose laws."), FONT_SMALL, COLOR_AMBER);
    else if (g->proposal_law >= 0)
        text(ui, ui_str(ui, "Your motion at the next session: %s: %s.", LAWS[g->proposal_law].name, LAWS[g->proposal_law].options[g->proposal_option].name), FONT_BODY, COLOR_AMBER);
    else if (me->influence < PROPOSE_COST)
        text(ui, ui_str(ui, "You need %d influence to propose a change; you have %d.", PROPOSE_COST, me->influence), FONT_SMALL, COLOR_MUTED);
    for (int l = 0; l < LAW_COUNT; l++) {
        const LawDef *law = &LAWS[l];
        int now = g->laws[l];
        gap(ui, 4);
        text(ui, ui_str(ui, "%s", law->name), FONT_BOLD, COLOR_TEXT);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            for (int o = 0; o < law->option_count; o++) {
                if (o == now) button(a, ui_str(ui, "%s", law->options[o].name), A_NONE, 0, true, BTN_PRIMARY);
                else button(a, ui_str(ui, "%s", law->options[o].name), A_PROPOSE, l * 4 + o, !can_propose(g, l, o), BTN_NORMAL);
            }
        }
        text(ui, ui_str(ui, "%s %s", law->options[now].effect, supporters(a, l, now)), FONT_SMALL, COLOR_MUTED);
    }
}

static const char *plural(App *a, int n, const char *word) { return ui_str(&a->ui, "%d %s%s", n, word, n == 1 ? "" : "s").chars; }

static void army_panel(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int me = g->player;
    int troops = units_of(g, me, UNIT_TROOP), drones = units_of(g, me, UNIT_DRONE), guns = units_of(g, me, UNIT_GUN), training = training_of(g, me, -1);
    text(ui, CLAY_STRING("Your army"), FONT_TITLE, COLOR_TEXT);
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
        stat(a, ui_str(ui, "%d", troops).chars, "soldiers");
        stat(a, ui_str(ui, "%d", drones).chars, "drones");
        if (guns) stat(a, ui_str(ui, "%d", guns).chars, "guns");
        stat(a, ui_str(ui, "%.0f", field_strength(g, me)).chars, "strength");
    }
    char leaders[256] = "";
    int nled = 0;
    for (int u = 0; u < g->unit_count; u++) {
        const Person *c = g->units[u].used && g->units[u].owner == me ? leader_of(g, &g->units[u]) : NULL;
        if (!c) continue;
        int s[SKILL_COUNT];
        effective_skills(c, s);
        if (nled++ < 4) snprintf(leaders + strlen(leaders), sizeof leaders - strlen(leaders), "%s%s (war %d)", leaders[0] ? ", " : "", c->name, s[SK_WAR]);
    }
    if (nled) text(ui, ui_str(ui, "Commanders: %s%s.", leaders, nled > 4 ? ui_str(ui, " and %d more", nled - 4).chars : ""), FONT_BODY, COLOR_TEXT);
    if (g->factions[g->player].hungry && units_of(g, g->player, UNIT_TROOP))
        text(ui, ui_str(ui, "Your soldiers are hungry: there is no food in your stores. Each loses %d health a day instead of healing, and leaves the ranks when it has none left.", UNIT_HUNGER),
             FONT_BODY, COLOR_BAD);
    else if (troops + drones) text(ui, CLAY_STRING("No unit has a commander. Command a unit and choose one from your family on its sheet: their war skill makes it stronger."), FONT_SMALL, COLOR_MUTED);
    int barracks = -1, n_barracks = 0;
    for (int i = 0; i < world_size(&g->world); i++)
        if (g->world.tiles[i].building == B_BARRACKS && g->world.tiles[i].owner == me) n_barracks++, barracks = barracks < 0 ? i : barracks;
    if (training) text(ui, ui_str(ui, "In training at your barracks: %d.", training), FONT_BODY, COLOR_AMBER);
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6), .layoutDirection = CLAY_LEFT_TO_RIGHT}}) {
        if (troops + drones) button(a, CLAY_STRING("Command them all"), A_UNIT, -2, true, BTN_NORMAL);
        if (barracks >= 0) button(a, n_barracks == 1 ? CLAY_STRING("Barracks") : ui_str(ui, "Barracks (%d)", n_barracks), A_GOTO, barracks, true, BTN_NORMAL);
    }
    if (barracks < 0) text(ui, CLAY_STRING("Build a barracks on your land to train soldiers and drones."), FONT_SMALL, COLOR_MUTED);
    text(ui, ui_str(ui, "Each unit stands on a hex of its own. Tap one to command it, then tap where it should go. Soldiers cost %d credits a quarter, drones %d: %d a quarter now.",
                    TROOP_UPKEEP, DRONE_UPKEEP, troops * TROOP_UPKEEP + drones * DRONE_UPKEEP),
         FONT_SMALL, COLOR_MUTED);
}

static const char *side_names(App *a, uint8_t mask, int but) {
    Game *g = a->game;
    char out[160] = "";
    for (int f = 0; f < g->faction_count; f++) {
        if (!(mask >> f & 1) || f == but) continue;
        snprintf(out + strlen(out), sizeof out - strlen(out), "%s%s", out[0] ? ", " : "", f == g->player ? "you" : g->factions[f].name);
    }
    return ui_str(&a->ui, "%s", out).chars;
}

static void war_rows(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int me = g->player;
    bool any = false, others = false;
    for (int k = 0; k < WAR_MAX; k++) any |= g->wars[k].on && in_war(&g->wars[k], me), others |= g->wars[k].on && !in_war(&g->wars[k], me);
    if (!any && !others) return;
    divider(ui);
    text(ui, CLAY_STRING("Wars"), FONT_TITLE, COLOR_TEXT);
    for (int k = 0; k < WAR_MAX; k++) {
        const War *w = &g->wars[k];
        if (!w->on || !in_war(w, me)) continue;
        int foe = opponent_of(w, me), score = score_for(w, me), days = g->day - w->since;
        const char *how = w->attacker == me ? "your war" : w->defender == me ? "they attacked" : "you joined";
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            text(ui, ui_str(ui, "%s", g->factions[foe].name), FONT_BOLD, g->factions[foe].color);
            text(ui, ui_str(ui, DOT "%s" DOT "%s", how, span_str(ui, days).chars), FONT_SMALL, COLOR_MUTED);
        }
        uint8_t mine = (w->attackers >> me & 1) ? w->attackers : w->defenders, theirs = foes_in(w, me);
        const char *allies = side_names(a, mine, me), *foes = side_names(a, theirs, foe);
        if (allies[0] || foes[0])
            text(ui, ui_str(ui, "%s%s%s%s%s", allies[0] ? "With you: " : "", allies, allies[0] ? ". " : "", foes[0] ? "With them: " : "", foes[0] ? foes : ""), FONT_SMALL, COLOR_MUTED);
        text(ui, ui_str(ui, "War score %s. Occupying their holdings and winning battles raise it; losing units and holdings lowers it.", signed_num(ui, score)), FONT_SMALL,
             score > 0 ? COLOR_GOOD : score < 0 ? COLOR_BAD : COLOR_MUTED);
        PeaceTerms t;
        peace_terms(g, foe, &t);
        if (!t.whole) text(ui, CLAY_STRING("You don't lead this war: peace is a separate peace, and the war goes on without you."), FONT_SMALL, COLOR_MUTED);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            button(a, CLAY_STRING("Offer peace"), A_PEACE, foe * 4 + PEACE_WHITE, t.white, BTN_NORMAL);
            if (t.cede) button(a, ui_str(ui, "Demand %s", plural(a, t.cede, "holding")), A_PEACE, foe * 4 + PEACE_CEDE, t.cede_ok, BTN_NORMAL);
            if (t.tribute >= 0) button(a, ui_str(ui, "Demand %d cr", t.tribute), A_PEACE, foe * 4 + PEACE_TRIBUTE, true, BTN_NORMAL);
            button(a, ui_str(ui, "Pay %d cr", t.yield_cost), A_PEACE, foe * 4 + PEACE_YIELD, player_c(g)->credits >= t.yield_cost, BTN_DANGER);
        }
        if (!t.white) text(ui, ui_str(ui, "They think they can still win; they would take white peace once the score is even, or after %s of war not far behind.", span_str(ui, WHITE_PEACE_AFTER).chars), FONT_SMALL, COLOR_MUTED);
        if (t.tribute < 0) text(ui, ui_str(ui, "They pay tribute once the score is +%d.", TRIBUTE_SCORE), FONT_SMALL, COLOR_MUTED);
        if (t.cede)
            text(ui, ui_str(ui, "Your side occupies %s of theirs: %s, with their empty land beside %s.", plural(a, t.cede, "holding"),
                            t.cede_ok ? ui_str(ui, "they would cede %s", t.cede == 1 ? "it" : "them").chars : ui_str(ui, "they cede %s once the score is +%d", t.cede == 1 ? "it" : "them", CEDE_SCORE).chars,
                            t.cede == 1 ? "it" : "them"),
                 FONT_SMALL, COLOR_MUTED);
        if (t.lose) text(ui, ui_str(ui, "They occupy %s of yours. White peace hands them back; losing badly, you may have to cede them.", plural(a, t.lose, "holding")), FONT_SMALL, COLOR_BAD);
        gap(ui, 4);
    }
    if (others) {
        text(ui, CLAY_STRING("Elsewhere on the planet"), FONT_BOLD, COLOR_TEXT);
        for (int k = 0; k < WAR_MAX; k++) {
            const War *w = &g->wars[k];
            if (!w->on || in_war(w, me)) continue;
            text(ui, ui_str(ui, "%s against %s, %s; %s.", side_names(a, w->attackers, -1), side_names(a, w->defenders, -1), span_str(ui, g->day - w->since).chars,
                            w->score > 20 ? "the attackers are winning" : w->score < -20 ? "the defenders are winning" : "neither side is winning"),
                 FONT_SMALL, COLOR_MUTED);
        }
    }
}

static void federation_panel(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    bool inside = player_c(g)->member;
    divider(ui);
    text(ui, CLAY_STRING("The federation"), FONT_TITLE, COLOR_TEXT);
    char members[200] = "";
    for (int f = 0; f < g->faction_count; f++)
        if (g->factions[f].used && !g->factions[f].gone && g->factions[f].member)
            snprintf(members + strlen(members), sizeof members - strlen(members), "%s%s", members[0] ? ", " : "", f == g->player ? "you" : g->factions[f].name);
    text(ui, ui_str(ui, "The founding houses' democratic alliance: its members sit on the council, share its taxes and laws, and never fight each other. Members: %s.", members[0] ? members : "none"),
         FONT_SMALL, COLOR_MUTED);
    for (int f = 0; f < g->faction_count; f++)
        if (f != g->player && g->factions[f].used && !g->factions[f].gone && !g->factions[f].member)
            text(ui, ui_str(ui, "%s has left the federation: it may fight anyone, and anyone may fight it.", g->factions[f].name), FONT_SMALL, COLOR_BAD);
    if (inside) {
        const char *why = can_leave_federation(g);
        CLAY({.layout = {.childGap = ui_px(ui, 6)}}) { button(a, CLAY_STRING("Leave the federation"), A_LEAVE_FEDERATION, 0, !why, BTN_DANGER); }
        text(ui, ui_str(ui, "Leaving frees you to fight its members, but costs your council seats, its tax share and %d opinion with every member.", -LEAVE_OPINION), FONT_SMALL, COLOR_MUTED);
    } else {
        const char *why = rejoin_blocked(g, g->player);
        CLAY({.layout = {.childGap = ui_px(ui, 6)}}) { button(a, CLAY_STRING("Ask to come back"), A_REJOIN, 0, !why, BTN_NORMAL); }
        text(ui, ui_str(ui, "Outside the federation you have no seat and pay no trade tax, and its law of war doesn't bind you. You may ask to come back after %s at peace with every member, if most members think well of you.%s%s%s", span_str(ui, REJOIN_AFTER).chars, why ? " " : "", why ? why : "", why ? "." : ""),
             FONT_SMALL, COLOR_MUTED);
    }
}

static const char *clan_tags(App *a, int c) {
    const Clan *k = &a->game->clans[c];
    char out[96] = "";
    if (k->allied) snprintf(out + strlen(out), sizeof out - strlen(out), "%sallies", out[0] ? DOT : "");
    if (k->guarded) snprintf(out + strlen(out), sizeof out - strlen(out), "%sprotected", out[0] ? DOT : "");
    if (k->trade) snprintf(out + strlen(out), sizeof out - strlen(out), "%strading", out[0] ? DOT : "");
    if (k->hired) snprintf(out + strlen(out), sizeof out - strlen(out), "%s%d working for you", out[0] ? DOT : "", k->hired);
    return ui_str(&a->ui, "%s", out).chars;
}

static bool hears_weave(const Game *g) { return voices(g) > 0 || g->weave.touched_colonists > 0; }

static const char *weave_trend(const Game *g) {
    double d = g->weave.last_change;
    return d > 0.3 ? "warming to you" : d < -0.3 ? "turning against you" : "unchanged";
}

/* The Weave on the Houses tab: a line that opens its card. */
static void weave_row(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    double r = weave_regard(g, g->player);
    divider(ui);
    Clay_ElementId bid = ui_add_button(ui, A_WEAVE, 0, true);
    CLAY({.id = bid,
          .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .padding = CLAY_PADDING_ALL(ui_px(ui, 8)), .childGap = ui_px(ui, 10), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = cc(COLOR_BUTTON_HOVER, Clay_PointerOver(bid) ? 0.6f : 0),
          .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale),
          .border = {.color = cc(COLOR_WEAVE, 0.8f), .width = {3, 0, 0, 0, 0}}}) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, CLAY_STRING("The Weave"), FONT_TITLE, COLOR_WEAVE); }
                if (weave_dead(g)) text(ui, CLAY_STRING("dead"), FONT_SMALL, COLOR_MUTED);
                else if (hears_weave(g)) text(ui, ui_str(ui, "%s %s", weave_mood(r), signed_num(ui, (int)SDL_round(r))), FONT_SMALL, r >= 10 ? COLOR_GOOD : r <= -10 ? COLOR_BAD : COLOR_MUTED);
                else text(ui, ui_str(ui, "%s", weave_mood(r)), FONT_SMALL, r >= 10 ? COLOR_GOOD : r <= -10 ? COLOR_BAD : COLOR_MUTED);
            }
            if (weave_dead(g)) text(ui, ui_str(ui, "Dead since the last fire" DOT "forest %d%%", weave_health(g)), FONT_SMALL, COLOR_MUTED);
            else text(ui, ui_str(ui, "The planet's one mind" DOT "%s" DOT "forest %d%%" DOT "spores %d%%", weave_trend(g), weave_health(g), (int)g->weave.exposure), FONT_SMALL,
                 COLOR_MUTED);
            if (g->mystery.chapter && !g->mystery.ending) text(ui, ui_str(ui, "The mystery" DOT "chapter %d: %s", g->mystery.chapter, CHAPTERS[g->mystery.chapter]), FONT_SMALL, COLOR_WEAVE);
            if (weave_pact(g, g->player)) text(ui, CLAY_STRING("Bound by the pact of the green"), FONT_SMALL, COLOR_TEAL);
        }
    }
}

/* The mystery of the Weave on its card: the chapter, what it asks and, from the heart on, what each ending needs. */
static void mystery_section(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Mystery *m = &g->mystery;
    if (m->chapter == 0 && !m->ending) return;
    heading(ui, "The mystery");
    if (m->ending) {
        text(ui, ui_str(ui, "%s, %s", ENDINGS[m->ending].name, date_str(ui, m->ending_day).chars), FONT_BODY, COLOR_WEAVE);
        text(ui, ui_str(ui, "%s", ENDINGS[m->ending].text), FONT_BODY, COLOR_TEXT);
        if (m->ending == ENDING_COVENANT) text(ui, CLAY_STRING("The covenant holds as a lasting pact; clearing or burning forest still breaks it."), FONT_SMALL, COLOR_MUTED);
        return;
    }
    text(ui, ui_str(ui, "Chapter %d of 4: %s", m->chapter, CHAPTERS[m->chapter]), FONT_BODY, COLOR_WEAVE);
    if (m->chapter == 1) {
        text(ui, CLAY_STRING("Every colonist dreamed the same dream. Something vast has turned its attention toward your house."), FONT_BODY, COLOR_TEXT);
        text(ui, ui_str(ui, "It will speak in words once it has a voice: a communion, or %d Touched colonists.", MYSTERY_VOICE_TOUCHED), FONT_SMALL, COLOR_MUTED);
        return;
    }
    if (m->chapter == 2) {
        text(ui, CLAY_STRING("Through the Touched, the Weave has spoken: one mind under the whole continent. It asked what your house is."), FONT_BODY, COLOR_TEXT);
        int when = SDL_max(m->heart_from, m->since + MYSTERY_HEART_AFTER);
        text(ui, ui_str(ui, "The Touched are searching for something under the forest. They expect to find it by %s.", date_str(ui, when).chars), FONT_SMALL,
             COLOR_MUTED);
        return;
    }
    const char *wants = m->path == PATH_PARTNERSHIP ? "It wants a partner: a house that speaks with a Touched voice and keeps its trust."
                        : m->path == PATH_ATONEMENT ? "It remembers every cut. It wants amends before it binds itself to you."
                                                    : "It remembers your house as a fire that walks. It means to overgrow you, and each quarter its patience thins.";
    text(ui, ui_str(ui, "%s", wants), FONT_BODY, COLOR_TEXT);
    int when = m->since + (m->chapter == 3 ? MYSTERY_CHOICE_AFTER : MYSTERY_ASK_AGAIN);
    text(ui, ui_str(ui, "It will ask for your answer on %s.", date_str(ui, when).chars), FONT_SMALL, COLOR_MUTED);
    if (m->heart >= 0) CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("Show the heart"), A_GOTO, m->heart, true, BTN_NORMAL); }
    const char *cov = covenant_blocked(g), *dream = dream_blocked(g);
    int need = m->path == PATH_RECKONING ? MYSTERY_COVENANT_REGARD_RECKONING : MYSTERY_COVENANT_REGARD;
    text(ui, ui_str(ui, "The covenant: its trust at %d or more and a Touched voice in the family. A lasting pact.%s", need, cov ? "" : " Within reach."), FONT_SMALL,
         cov ? COLOR_MUTED : COLOR_GOOD);
    text(ui, ui_str(ui, "The last fire: %d troops and %d credits to burn the heart. The Weave dies: no more spores or harvests, and its forest crumbles.",
                    MYSTERY_FIRE_TROOPS, MYSTERY_FIRE_CREDITS),
         FONT_SMALL, COLOR_MUTED);
    text(ui, ui_str(ui, "The green dream: the colony breathing %d%% spores or more. The whole family becomes Touched.%s", MYSTERY_DREAM_SPORES, dream ? "" : " Within reach."),
         FONT_SMALL, dream ? COLOR_MUTED : COLOR_GOOD);
}

/* The Weave's card: its mood, its year, the spores and communion. */
static void weave_card(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int you = g->player;
    const Weave *w = &g->weave;
    double r = weave_regard(g, you);
    bool hears = hears_weave(g);
    SHEET_BEGIN(a, "Weave", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                text(ui, CLAY_STRING("The Weave"), FONT_TITLE, COLOR_WEAVE);
                text(ui, CLAY_STRING("The planet's one living mind"), FONT_SMALL, COLOR_MUTED);
            }
            button(a, CLAY_STRING("Close"), A_WEAVE_CLOSE, 0, true, BTN_NORMAL);
        }
        if (weave_dead(g)) {
            text(ui, CLAY_STRING("The Weave is dead. Its spores have gone quiet, nothing grows for the harvesters, and the dead forest crumbles to grey plains, a little more each quarter."),
                 FONT_BODY, COLOR_TEXT);
            stat(a, ui_str(ui, "%d", forest_count(g)).chars, "forest hexes left");
            mystery_section(a);
        } else {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            stat(a, weave_mood(r), hears ? ui_str(ui, "%s" DOT "%s", signed_num(ui, (int)SDL_round(r)), weave_trend(g)).chars : weave_trend(g));
            stat(a, ui_str(ui, "%d%%", weave_health(g)).chars, ui_str(ui, "health" DOT "%d forest hexes", forest_count(g)).chars);
        }
        int edge = edge_buildings(g, you, NULL), harvesters = 0;
        for (int i = 0; i < world_size(&g->world); i++) harvesters += g->world.tiles[i].building == B_HARVESTER && g->world.tiles[i].owner == you;
        text(ui, ui_str(ui, "Pollution last quarter: %d. Automation pollutes; the Weave feels it.", player_c(g)->last_pollution), FONT_BODY, COLOR_TEXT);
        if (edge) text(ui, ui_str(ui, "%s of yours stand at the forest's edge, a constant irritation. Harvesters and bio-labs don't count.", plural(a, edge, "building")), FONT_BODY, COLOR_TEXT);
        else text(ui, CLAY_STRING("None of your buildings stand at the forest's edge. Harvesters and bio-labs don't count."), FONT_BODY, COLOR_TEXT);
        text(ui, ui_str(ui, "Left alone, it calms a little each quarter, up to %s. Clearing a hex costs %d credits and hurts it; burning costs %d and hurts it more.",
                        weave_mood(WEAVE_CALM_CAP), WEAVE_CLEAR_COST, WEAVE_BURN_COST),
             FONT_BODY, COLOR_TEXT);
        if (harvesters)
            text(ui, r < WEAVE_HARVEST_MIN ? CLAY_STRING("Your harvesters stand idle: the Weave withholds its growth.")
                                           : ui_str(ui, "Your %s gather while it tolerates you.", plural(a, harvesters, "harvester")),
                 FONT_BODY, r < WEAVE_HARVEST_MIN ? COLOR_BAD : COLOR_TEXT);
        if (hears) text(ui, ui_str(ui, "It is one mind, and it never forgets. Through the Touched you hear it plainly: it holds %d harms against your house.", (int)SDL_round(w->memory[you])), FONT_SMALL, COLOR_MUTED);
        else text(ui, CLAY_STRING("It is one mind, and it never forgets what your house has done. Without the Touched, you read its mood only from the outside."), FONT_SMALL, COLOR_MUTED);
        mystery_section(a);

        heading(ui, "Its year");
        text(ui, ui_str(ui, "Each spring the Weave takes its turn, as a house does. It grows forest and organs with biomass, and spends spores on storms and whispers. A house it hates (%d or worse) gets spore storms. Below %d its creatures overgrow that house's works at the forest's edge, never its seat or what keeps its people alive, the most automated first. Houses it likes (+%d or better) hear its whispers and receive its gifts.",
                        WEAVE_STORM_AT, WEAVE_OVERGROW_AT, WEAVE_WHISPER_AT),
             FONT_SMALL, COLOR_MUTED);
        int seen[3] = {0};
        for (int i = 0; i < world_size(&g->world); i++) {
            const Tile *t = &g->world.tiles[i];
            if (is_organ(t->building) && t->owner == NO_OWNER && (t->explored >> you & 1)) seen[t->building - B_SPORE_TOWER]++;
        }
        if (seen[0] + seen[1] + seen[2])
            text(ui, ui_str(ui, "Organs you have seen: %s, %s, %s.", plural(a, seen[0], "spore tower"), plural(a, seen[1], "digester"), plural(a, seen[2], "creature den")), FONT_BODY,
                 COLOR_TEXT);
        else text(ui, CLAY_STRING("You have seen none of its organs yet."), FONT_BODY, COLOR_MUTED);
        char others[320] = "", bound[160] = "";
        for (int f = 0; f < g->faction_count; f++) {
            if (f == you || !g->factions[f].used || g->factions[f].gone) continue;
            snprintf(others + strlen(others), sizeof others - strlen(others), "%s%s toward %s", others[0] ? ", " : "", weave_mood(weave_regard(g, f)), g->factions[f].name);
            if (weave_pact(g, f)) snprintf(bound + strlen(bound), sizeof bound - strlen(bound), "%s%s", bound[0] ? ", " : "", g->factions[f].name);
        }
        if (bound[0]) text(ui, ui_str(ui, "Bound by pacts with it: %s.", bound), FONT_BODY, COLOR_TEXT);
        if (hears && others[0]) text(ui, ui_str(ui, "The Touched say it is %s.", others), FONT_BODY, COLOR_TEXT);
        else text(ui, CLAY_STRING("Without the Touched, you can only guess how it regards the other houses."), FONT_SMALL, COLOR_MUTED);

        heading(ui, "Spores");
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            stat(a, ui_str(ui, "%d%%", (int)w->exposure).chars, spore_stage(w->exposure));
            stat(a, ui_str(ui, "%d", w->touched_colonists).chars, "Touched colonists");
        }
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, w->masks ? CLAY_STRING("Colony masks: on") : CLAY_STRING("Colony masks: off"), A_MASKS, w->masks ? 0 : 1, true, w->masks ? BTN_PRIMARY : BTN_NORMAL);
            button(a, w->family_masks ? CLAY_STRING("Family masks: on") : CLAY_STRING("Family masks: off"), A_MASKS, 2 + (w->family_masks ? 0 : 1), true,
                   w->family_masks ? BTN_PRIMARY : BTN_NORMAL);
        }
        int cost = mask_cost(g);
        text(ui, ui_str(ui, "Harvesters and crews at the forest's edge breathe the most: %.1f this quarter. Colony masks cut it to a fifth for %d cr a quarter; family masks cost %d. A family member who breathes enough becomes Touched, and only the Touched can speak with the Weave.%s",
                        exposure_gain(g), (int)SDL_ceil(player_c(g)->population * SPORES_MASK_COST), SPORES_FAMILY_MASK_COST,
                        cost ? ui_str(ui, " You pay %d cr a quarter.", cost).chars : ""),
             FONT_SMALL, COLOR_MUTED);
        if (w->touched_colonists) text(ui, ui_str(ui, "The other colonists fear the Touched: mood " MINUS "%d.", touched_mood(g)), FONT_SMALL, COLOR_BAD);
        char breathing[320] = "";
        for (int k = 0; k < g->people_count; k++) {
            const Person *c = &g->people[k];
            if (c->household != you || !alive(c) || c->fate != FATE_NONE || has_trait(c, TR_TOUCHED)) continue;
            snprintf(breathing + strlen(breathing), sizeof breathing - strlen(breathing), "%s%s %d%%", breathing[0] ? ", " : "", c->name, (int)c->exposure);
        }
        if (breathing[0]) text(ui, ui_str(ui, "Family exposure: %s.", breathing), FONT_SMALL, COLOR_MUTED);

        heading(ui, "Communion");
        char voices_list[200] = "";
        int nv = 0;
        for (int k = 0; k < g->people_count; k++) {
            const Person *c = &g->people[k];
            if (c->household != you || !alive(c) || c->fate != FATE_NONE || !has_trait(c, TR_TOUCHED)) continue;
            snprintf(voices_list + strlen(voices_list), sizeof voices_list - strlen(voices_list), "%s%s", nv++ ? ", " : "", c->name);
        }
        if (nv) text(ui, ui_str(ui, "%s %s the Weave.", voices_list, nv > 1 ? "hear" : "hears"), FONT_BODY, COLOR_TEXT);
        else text(ui, CLAY_STRING("No one in the family hears it yet."), FONT_BODY, COLOR_MUTED);
        if (weave_pact(g, you))
            text(ui, ui_str(ui, "The pact of the green holds until %s. Clearing or burning forest breaks it.", date_str(ui, w->pact_until[you]).chars),
                 FONT_BODY, COLOR_TEAL);
        const char *why = can_commune(g);
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("Commune with the Weave"), A_COMMUNE, 0, !why, BTN_PRIMARY); }
        if (why) text(ui, ui_str(ui, "%s.", why), FONT_SMALL, COLOR_MUTED);
        else text(ui, CLAY_STRING("Through a Touched voice it answers: pacts, offerings and requests, each with its cost."), FONT_SMALL, COLOR_MUTED);
        }
    }
}

/* The Vael villages you have seen, on the Houses tab. */
static void clans_section(App *a) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int known = 0, unseen = 0;
    for (int c = 0; c < g->clan_count; c++) known += clan_known(g, c), unseen += clan_alive(g, c) && !clan_known(g, c);
    divider(ui);
    text(ui, CLAY_STRING("The Vael"), FONT_TITLE, COLOR_TEXT);
    text(ui, CLAY_STRING("Natives of the Weave's forests, tall and slow, with lichen-patterned skin and eyes lit faintly by the spores. Each clan acts as its leader does: they warm to houses that spare their forest, trade, raid the weak and remember who drove their kin out."),
         FONT_SMALL, COLOR_MUTED);
    for (int c = 0; c < g->clan_count; c++) {
        if (!clan_known(g, c)) continue;
        const Clan *k = &g->clans[c];
        const Person *lead = k->head >= 0 ? &g->people[k->head] : NULL;
        int o = (int)SDL_round(clan_opinion(g, c, g->player));
        Clay_ElementId bid = ui_add_button(ui, A_CLAN, c, true);
        CLAY({.id = bid,
              .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .padding = CLAY_PADDING_ALL(ui_px(ui, 8)), .childGap = ui_px(ui, 10), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = cc(COLOR_BUTTON_HOVER, Clay_PointerOver(bid) ? 0.6f : 0),
              .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale),
              .border = {.color = cc(COLOR_VAEL, 0.8f), .width = {3, 0, 0, 0, 0}}}) {
            if (lead) portrait_of(a, lead, 52);
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
                    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", clan_title(g, c)), FONT_BOLD, COLOR_VAEL); }
                    text(ui, ui_str(ui, "%s %s", opinion_word(o), signed_num(ui, o)), FONT_SMALL, o >= 10 ? COLOR_GOOD : o <= -10 ? COLOR_BAD : COLOR_MUTED);
                }
                text(ui, ui_str(ui, "%s" DOT "%s" DOT "%d people" DOT "%d warriors", lead ? lead->name : "No leader", VAEL_WAYS[clan_way(g, c)].name, k->people,
                                clan_warriors(g, c)),
                     FONT_SMALL, COLOR_MUTED);
                const char *tags = clan_tags(a, c);
                if (tags[0]) text(ui, ui_str(ui, "%s", tags), FONT_SMALL, COLOR_TEAL);
            }
        }
    }
    if (!known) text(ui, CLAY_STRING("Nobody from your house has found a Vael village yet. They live deep in the forest, away from the landing sites."), FONT_BODY, COLOR_MUTED);
    else if (unseen) text(ui, CLAY_STRING("Other villages lie unseen in the forest."), FONT_SMALL, COLOR_MUTED);
}

static void houses(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    SHEET_BEGIN(a, "Houses", max_h) {
        council(a);
        divider(ui);
        army_panel(a);
        war_rows(a);
        federation_panel(a);
        divider(ui);
        text(ui, CLAY_STRING("The founding houses"), FONT_TITLE, COLOR_TEXT);
        text(ui, CLAY_STRING("Four rival houses landed with yours. Each builds, trades and grows by the same rules, and acts as its head does: what it stands for and how readily it arms or schemes come from who leads it."), FONT_SMALL, COLOR_MUTED);
        for (int f = 0; f < g->faction_count; f++) {
            if (f == g->player || !g->factions[f].used || g->factions[f].gone) continue;
            const Faction *h = &g->factions[f];
            const Person *lead = head_of(g, f);
            int o = opinion_of(g, f, g->player);
            Clay_ElementId bid = ui_add_button(ui, A_HOUSE, f, true);
            CLAY({.id = bid,
                  .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .padding = CLAY_PADDING_ALL(ui_px(ui, 8)), .childGap = ui_px(ui, 10), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
                  .backgroundColor = cc(COLOR_BUTTON_HOVER, Clay_PointerOver(bid) ? 0.6f : 0),
                  .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale),
                  .border = {.color = cc(h->color, 0.8f), .width = {3, 0, 0, 0, 0}}}) {
                if (lead) portrait_of(a, lead, 52);
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
                        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", h->name), FONT_BOLD, h->color); }
                        if (war_between_c(g, g->player, f)) text(ui, CLAY_STRING("at war"), FONT_BOLD, COLOR_BAD);
                        else if (deal_between(g, g->player, f, DEAL_ALLIANCE)) text(ui, CLAY_STRING("ally"), FONT_BOLD, COLOR_TEAL);
                        else if (deal_between(g, g->player, f, DEAL_PROTECTION)) text(ui, CLAY_STRING("pact"), FONT_BOLD, COLOR_TEAL);
                        else if (deal_between(g, g->player, f, DEAL_TRADE)) text(ui, CLAY_STRING("trading"), FONT_SMALL, COLOR_TEAL);
                        if (g->claims >> f & 1) text(ui, CLAY_STRING("claim"), FONT_SMALL, COLOR_AMBER);
                        text(ui, ui_str(ui, "%s %s", opinion_word(o), signed_num(ui, o)), FONT_SMALL, o >= 10 ? COLOR_GOOD : o <= -10 ? COLOR_BAD : COLOR_MUTED);
                    }
                    if (lead) {
                        char temper[48];
                        temper_word(temper_aggression(lead), temper_cunning(lead), temper, sizeof temper);
                        text(ui, ui_str(ui, "%s" DOT "%s" DOT "%s", lead->name, AGENDAS[lead->belief].name, temper), FONT_SMALL, COLOR_MUTED);
                    }
                    int seats = seats_of(g, f);
                    text(ui, ui_str(ui, "%d colonists" DOT "%d buildings" DOT "%s" DOT "%d soldiers" DOT "%s", h->population, buildings_of(g, f), wealth_word(h->credits),
                                    units_of(g, f, UNIT_TROOP), h->member ? plural(a, seats, "seat") : "outside the federation"),
                         FONT_SMALL, COLOR_MUTED);
                }
            }
        }
        weave_row(a);
        clans_section(a);
    }
}

/* The offers on a house card, in order: A_OFFER's arg is house * 16 + index. */
static const struct {
    Offer offer;
    const char *name;
} OFFERS[] = {
    {{.kind = OFFER_GIFT, .credits = GIFT_SMALL}, "Send a gift of 100"},
    {{.kind = OFFER_GIFT, .credits = GIFT_LARGE}, "Send a gift of 300"},
    {{.kind = OFFER_TRADE}, "Trade agreement"},
    {{.kind = OFFER_WORKERS, .give = true}, "Lend 4 workers"},
    {{.kind = OFFER_WORKERS, .give = false}, "Borrow 4 workers"},
    {{.kind = OFFER_ALLIANCE}, "Alliance"},
    {{.kind = OFFER_PROTECTION, .give = true}, "Offer protection"},
    {{.kind = OFFER_PROTECTION, .give = false}, "Ask for protection"},
};
#define OFFER_COUNT ((int)(sizeof OFFERS / sizeof OFFERS[0]))

static void offer_detail(const Offer *o, char *cost, int nc, char *detail, int nd) {
    switch (o->kind) {
    case OFFER_GIFT:
        snprintf(cost, nc, "%d cr", o->credits);
        snprintf(detail, nd, "Their opinion of you rises by %d.", (o->credits / 10 * GIFT_PER_10 < GIFT_CAP ? o->credits / 10 * GIFT_PER_10 : GIFT_CAP));
        break;
    case OFFER_TRADE:
        snprintf(cost, nc, "%d years", TRADE_DAYS / DAYS_PER_YEAR);
        snprintf(detail, nd, "Both houses earn %d credits a quarter.", TRADE_INCOME);
        break;
    case OFFER_WORKERS:
        if (o->give) snprintf(cost, nc, "%d years", LENT_DAYS / DAYS_PER_YEAR), snprintf(detail, nd, "They pay %d credits a quarter for each.", WORKER_PAY);
        else snprintf(cost, nc, "%d cr a quarter", LENT_WORKERS * WORKER_PAY), snprintf(detail, nd, "For %d years.", LENT_DAYS / DAYS_PER_YEAR);
        break;
    case OFFER_ALLIANCE:
        snprintf(cost, nc, "until broken");
        snprintf(detail, nd, "Each defends the other when attacked; either may call the other to its wars. Breaking it by war is remembered.");
        break;
    default:
        if (o->give) snprintf(cost, nc, "+%d cr a quarter", PROTECTION_TRIBUTE), snprintf(detail, nd, "They pay you tribute; you defend them when attacked.");
        else snprintf(cost, nc, "%d cr a quarter", PROTECTION_TRIBUTE), snprintf(detail, nd, "You pay tribute; they defend you when attacked.");
        break;
    }
}

/* A button with a name, a cost, what it does and why it can't be done. */
static void option_button(App *a, int action, int arg, const char *name, const char *cost, const char *detail, const char *why) {
    Ui *ui = &a->ui;
    Clay_ElementId id = ui_add_button(ui, action, arg, !why);
    float alpha = why ? 0.5f : 1;
    CLAY({.id = id,
          .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                     .layoutDirection = CLAY_TOP_TO_BOTTOM,
                     .padding = {ui_px(ui, 14), ui_px(ui, 14), ui_px(ui, 10), ui_px(ui, 10)},
                     .childGap = ui_px(ui, 3)},
          .backgroundColor = cc(!why && Clay_PointerOver(id) ? COLOR_BUTTON_HOVER : COLOR_BUTTON, alpha),
          .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale),
          .border = {.color = cc(COLOR_PANEL_EDGE, alpha), .width = {1, 1, 1, 1, 0}}}) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8)}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) {
                CLAY_TEXT(ui_str(ui, "%s", name), CLAY_TEXT_CONFIG({.fontId = FONT_BOLD, .textColor = cc(COLOR_TEXT, alpha)}));
            }
            if (cost && cost[0]) CLAY_TEXT(ui_str(ui, "%s", cost), CLAY_TEXT_CONFIG({.fontId = FONT_SMALL, .textColor = cc(COLOR_AMBER, alpha)}));
        }
        if (detail && detail[0]) CLAY_TEXT(ui_str(ui, "%s", detail), CLAY_TEXT_CONFIG({.fontId = FONT_SMALL, .textColor = cc(COLOR_MUTED, alpha)}));
        if (why) text(ui, ui_str(ui, "%s", why), FONT_SMALL, COLOR_BAD);
    }
}

static bool free_to_wed(const Game *g, const Person *c) {
    int age = age_of(c, g->day);
    return alive(c) && !(c->spouse >= 0 && alive(&g->people[c->spouse])) && age >= ADULT_AGE + 2 && (age <= ROBOT_MATCH_AGE || is_robot(c));
}

/* Offers you can put to a house, roughly how it would answer, matches, and your agreements with it. */
static void diplomacy_section(App *a, int f) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    heading(ui, "Diplomacy");
    if (within(g, g->offered[f], OFFER_WAIT_DAYS)) text(ui, ui_str(ui, "%s", g->offer_answer[f]), FONT_BODY, COLOR_AMBER);
    for (int k = 0; k < DEAL_MAX; k++) {
        const Deal *d = &g->deals[k];
        if (!d->on || !((d->a == g->player && d->b == f) || (d->b == g->player && d->a == f))) continue;
        char line[160];
        deal_line(g, d, g->player, line, sizeof line);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", line), FONT_BODY, COLOR_TEAL); }
            button(a, CLAY_STRING("End"), A_END_DEAL, d->id, true, BTN_QUIET);
        }
    }
    if (kin(g, g->player, f)) text(ui, CLAY_STRING("Your houses are joined by marriage: kin warm to each other, and are slow to fight."), FONT_SMALL, COLOR_GOOD);
    if (within(g, g->offered[f], OFFER_WAIT_DAYS)) {
        char when[40];
        date_text(wait_ends(g->offered[f], OFFER_WAIT_DAYS), when, sizeof when);
        text(ui, ui_str(ui, "One offer to a house in three months: put the next to them from %s.", when), FONT_SMALL, COLOR_MUTED);
        return;
    }
    for (int k = 0; k < OFFER_COUNT; k++) {
        char cost[32], detail[400], hint[200];
        offer_detail(&OFFERS[k].offer, cost, sizeof cost, detail, sizeof detail);
        const char *why = can_offer(g, f, &OFFERS[k].offer);
        if (!why && OFFERS[k].offer.kind != OFFER_GIFT) {
            answer_hint(g, f, &OFFERS[k].offer, hint, sizeof hint);
            snprintf(detail + strlen(detail), sizeof detail - strlen(detail), " %s.", hint);
        }
        option_button(a, A_OFFER, f * 16 + k, OFFERS[k].name, cost, detail, why);
    }
    /* Matches: your unmarried grown family with theirs; theirs joins your house. */
    int shown = 0;
    for (int x = 0; x < g->people_count && shown < 6; x++) {
        const Person *mine = &g->people[x];
        if (mine->household != g->player || !free_to_wed(g, mine)) continue;
        for (int y = 0; y < g->people_count && shown < 6; y++) {
            const Person *theirs = &g->people[y];
            if (theirs->household != f || theirs->sex == mine->sex || !free_to_wed(g, theirs)) continue;
            if (!shown) text(ui, CLAY_STRING("Matches: the spouse joins your house. Kin warm to each other and are slow to fight."), FONT_SMALL, COLOR_MUTED);
            Offer o = {.kind = OFFER_MARRIAGE, .who = (int16_t)x, .spouse = (int16_t)y};
            const char *why = can_offer(g, f, &o);
            char name[48], hint[200] = "", detail[300];
            full_name(g, theirs, name, sizeof name);
            if (!why) answer_hint(g, f, &o, hint, sizeof hint);
            snprintf(detail, sizeof detail, "%s, %d, with %s, %d.%s%s", mine->name, age_of(mine, g->day), name, age_of(theirs, g->day), hint[0] ? " " : "", hint);
            if (hint[0]) snprintf(detail + strlen(detail), sizeof detail - strlen(detail), ".");
            option_button(a, A_OFFER_MATCH, f * 1000000 + x * 1000 + y, ui_str(ui, "Propose: %s & %s", mine->name, theirs->name).chars, "", detail, why);
            shown++;
        }
    }
}

/* Plots against a house: the cost, the odds, and why one can't be laid now. */
static void schemes_section(App *a, int f) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    heading(ui, "Schemes");
    for (int k = 0; k < SCHEME_COUNT; k++) {
        const SchemeDef *s = &SCHEMES[k];
        SchemeOdds o = scheme_odds(g, k, f);
        char cost[48] = "", detail[300];
        if (s->credits) snprintf(cost, sizeof cost, "%d cr", s->credits);
        if (s->influence) snprintf(cost + strlen(cost), sizeof cost - strlen(cost), "%s%d influence", cost[0] ? DOT : "", s->influence);
        if (o.success >= 100) snprintf(detail, sizeof detail, "%s Always works.", s->description);
        else
            snprintf(detail, sizeof detail, "%s %d%% to work" DOT "%d" "\xe2\x80\x93" "%d%% to be found out. Can't be undone.", s->description, o.success, o.discovery,
                     o.discovery_on_failure);
        option_button(a, A_SCHEME, f * 16 + k, s->name, cost, detail, can_scheme(g, k, f));
    }
    if (agent_in(g, g->player, POST_SPY, f) >= 0) text(ui, CLAY_STRING("Your spy at their court makes these go better."), FONT_SMALL, COLOR_TEAL);
}

/* What your envoy and spy at a house's court tell you. */
static void word_from_your_people(App *a, int f) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int envoy = agent_in(g, g->player, POST_ENVOY, f), spy = agent_in(g, g->player, POST_SPY, f);
    if (envoy < 0 && spy < 0) return;
    heading(ui, "Word from your people");
    if (envoy >= 0) {
        char plans[600] = "", views[400] = "";
        for (int x = 0; x < g->faction_count; x++) {
            if (x == f || !g->factions[x].used || g->factions[x].gone) continue;
            char why[200];
            if (reasons_for_war(g, f, x, why, sizeof why))
                snprintf(plans + strlen(plans), sizeof plans - strlen(plans), "%sthey have cause against %s (%s)", plans[0] ? "; " : "",
                         x == g->player ? "you" : g->factions[x].name, why);
            snprintf(views + strlen(views), sizeof views - strlen(views), "%s%s %s", views[0] ? ", " : "", x == g->player ? "you" : g->factions[x].name,
                     signed_num(ui, opinion_of(g, f, x)));
        }
        text(ui, ui_str(ui, "%s, your envoy: %s.", g->people[envoy].name, plans[0] ? plans : "they have no cause for war against anyone"), FONT_BODY, COLOR_TEXT);
        text(ui, ui_str(ui, "What they think of the others: %s.", views), FONT_SMALL, COLOR_MUTED);
    }
    if (spy >= 0) {
        char agents[300] = "";
        int court[COURT_MAX], nc = courtiers(g, f, court);
        for (int k = 0; k < nc; k++) {
            const Person *c = &g->people[court[k]];
            if (c->post != POST_SPY) continue;
            snprintf(agents + strlen(agents), sizeof agents - strlen(agents), "%s%s", agents[0] ? ", " : "", c->post_arg == g->player ? "your house" : g->factions[c->post_arg].name);
        }
        text(ui, ui_str(ui, "%s, your spy: %d credits in their treasury; %s%s. You see around their seat.", g->people[spy].name, g->factions[f].credits,
                        agents[0] ? "they keep spies in " : "they keep no spies", agents),
             FONT_BODY, COLOR_TEXT);
    }
}

static void house_card(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int f = a->house;
    const Faction *h = &g->factions[f];
    const Person *lead = head_of(g, f);
    SHEET_BEGIN(a, "House", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", h->name), FONT_TITLE, h->color); }
            button(a, CLAY_STRING("Close"), A_HOUSE_CLOSE, 0, true, BTN_NORMAL);
        }
        if (lead) {
            const AgendaDef *ag = &AGENDAS[lead->belief];
            char temper[48];
            temper_word(temper_aggression(lead), temper_cunning(lead), temper, sizeof temper);
            Clay_String want = ui_str(ui, "%s", ag->text);
            ((char *)want.chars)[0] = (char)(want.chars[0] + 32);
            text(ui, ui_str(ui, "%s, as its head is: %s Under %s the house is %s.", ag->name, want.chars, lead->name, temper), FONT_BODY, COLOR_TEXT);
            int you = head_of(g, g->player) ? head_of(g, g->player)->belief : -1;
            int aff = belief_affinity(lead->belief, you);
            if (aff > 0) text(ui, CLAY_STRING("Its head shares your head's belief."), FONT_SMALL, COLOR_GOOD);
            if (aff < 0) text(ui, CLAY_STRING("Its head's belief is opposed to your head's."), FONT_SMALL, COLOR_BAD);
        }
        int o = opinion_of(g, f, g->player);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            stat(a, opinion_word(o), ui_str(ui, "opinion %s", signed_num(ui, o)).chars);
            stat(a, ui_str(ui, "%d", seats_of(g, f)).chars, "council seats");
            stat(a, wealth_word(h->credits), "treasury");
        }
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            stat(a, ui_str(ui, "%d", h->population).chars, "colonists");
            stat(a, ui_str(ui, "%d", buildings_of(g, f)).chars, "buildings");
            stat(a, ui_str(ui, "%d", h->mood).chars, "mood");
        }
        /* What it lives on. */
        int focus_line[3], nf = 0;
        if (lead)
            for (int k = 0; k < AGENDAS[lead->belief].focus_count; k++) focus_line[nf++] = AGENDAS[lead->belief].focus[k];
        static const char *PRODUCT[PROD_COUNT] = {"alloy", "machine parts", "food"};
        if (nf) text(ui, ui_str(ui, "Builds its colony around %s%s%s.", PRODUCT[focus_line[0]], nf > 1 ? " and " : "", nf > 1 ? PRODUCT[focus_line[1]] : ""), FONT_SMALL, COLOR_MUTED);
        /* Its army, and war or peace with you. */
        text(ui, ui_str(ui, "%s, %s%s: strength %.0f against your %.0f.%s", plural(a, units_of(g, f, UNIT_TROOP), "soldier"), plural(a, units_of(g, f, UNIT_DRONE), "drone"),
                        units_of(g, f, UNIT_GUN) ? ui_str(ui, ", %s", plural(a, units_of(g, f, UNIT_GUN), "gun")).chars : "",
                        army_strength(g, f), field_strength(g, g->player), h->member ? "" : " It has left the federation."),
             FONT_SMALL, COLOR_MUTED);
        const War *w = war_between_c(g, g->player, f);
        if (w) {
            text(ui, ui_str(ui, "At war with you: score %s. Make peace from the Houses tab; lay sieges from the map.", signed_num(ui, score_for(w, g->player))), FONT_BODY, COLOR_BAD);
        } else {
            const char *why = can_declare_war(g, f);
            CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("Declare war"), A_DECLARE, f, !why, BTN_DANGER); }
            if (why) text(ui, ui_str(ui, "%s.", why), FONT_SMALL, COLOR_MUTED);
            else if (pledged(g, g->player, f))
                text(ui, ui_str(ui, "War breaks your pact with them: they would think %d less of you, and every other house %d less.", -BETRAYAL_OPINION, -BETRAYAL_OTHERS),
                     FONT_SMALL, COLOR_BAD);
            else if (!(g->claims >> f & 1) && player_c(g)->member)
                text(ui, ui_str(ui, "Without a claim this costs %d influence, and every other house thinks %d less of you.", NO_CLAIM_INFLUENCE, -NO_CLAIM_OPINION), FONT_SMALL, COLOR_MUTED);
        }
        if ((g->world.tiles[h->capital].explored >> g->player) & 1)
            CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("Show on map"), A_GOTO, h->capital, true, BTN_NORMAL); }
        else text(ui, CLAY_STRING("Nobody from your house has seen its seat yet."), FONT_SMALL, COLOR_MUTED);
        if (g->claims >> f & 1) text(ui, ui_str(ui, "You hold a claim on %s: a just cause for war.", h->name), FONT_BODY, COLOR_GOOD);
        if (g->grievances >> f & 1) text(ui, ui_str(ui, "%s holds a claim on you.", h->name), FONT_BODY, COLOR_BAD);
        if (h->scandal_until > g->day) {
            char when[40];
            date_text(h->scandal_until, when, sizeof when);
            text(ui, ui_str(ui, "Disgraced by scandal: one seat fewer until %s.", when), FONT_SMALL, COLOR_AMBER);
        }
        if (!w) diplomacy_section(a, f);
        schemes_section(a, f);
        heading(ui, "Family");
        int heir = lead ? find_heir(g, h->head) : -1;
        if (lead) person_row(a, h->head, ui_str(ui, "Head of the house" DOT "%d" DOT "%s", age_of(lead, g->day), agenda_lower(a, lead->belief)).chars);
        if (heir >= 0) person_row(a, heir, ui_str(ui, "Heir" DOT "%d" DOT "%s", age_of(&g->people[heir], g->day), agenda_lower(a, g->people[heir].belief)).chars);
        int order[PEOPLE_MAX], n = 0;
        for (int k = 0; k < g->people_count; k++)
            if (k != h->head && k != heir && g->people[k].household == f && alive(&g->people[k])) order[n++] = k;
        for (int x = 1; x < n; x++)
            for (int y = x; y > 0 && g->people[order[y]].born < g->people[order[y - 1]].born; y--) {
                int t = order[y];
                order[y] = order[y - 1], order[y - 1] = t;
            }
        for (int k = 0; k < n; k++) {
            const Person *c = &g->people[order[k]];
            const char *role = lead && order[k] == lead->spouse ? "Spouse of the head" : c->house == f ? "Of the blood" : "Married in";
            person_row(a, order[k], ui_str(ui, "%s" DOT "%d" DOT "%s", role, age_of(c, g->day), agenda_lower(a, c->belief)).chars);
        }
        int court[COURT_MAX], nc = courtiers(g, f, court);
        if (nc) {
            heading(ui, "Their court");
            for (int k = 0; k < nc; k++) {
                char post[96];
                post_name(g, post_of(&g->people[court[k]]), post, sizeof post);
                person_row(a, court[k], ui_str(ui, "%s", post).chars);
            }
        }
        word_from_your_people(a, f);
    }
}

/* A Vael clan: who leads it, what it thinks of you and the other houses, and what you can do. */
static void clan_card(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int c = a->clan, you = g->player;
    const Clan *k = &g->clans[c];
    const VaelWay *way = &VAEL_WAYS[clan_way(g, c)];
    const Person *lead = k->head >= 0 ? &g->people[k->head] : NULL;
    SHEET_BEGIN(a, "Clan", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                text(ui, ui_str(ui, "%s", clan_title(g, c)), FONT_TITLE, COLOR_VAEL);
                text(ui, CLAY_STRING("A Vael clan"), FONT_SMALL, COLOR_MUTED);
            }
            button(a, CLAY_STRING("Close"), A_CLAN_CLOSE, 0, true, BTN_NORMAL);
        }
        Clay_String why = ui_str(ui, "%s", way->text);
        ((char *)why.chars)[0] = (char)(why.chars[0] + 32);
        if (lead) text(ui, ui_str(ui, "%s, like their leader %s: %s", way->name, lead->name, why.chars), FONT_BODY, COLOR_TEXT);
        int o = (int)SDL_round(clan_opinion(g, c, you));
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            stat(a, opinion_word(o), ui_str(ui, "opinion %s", signed_num(ui, o)).chars);
            stat(a, ui_str(ui, "%d", k->people).chars, "people");
            stat(a, ui_str(ui, "%d", clan_warriors(g, c)).chars, "warriors");
        }
        const char *tags = clan_tags(a, c);
        if (tags[0]) text(ui, ui_str(ui, "With you: %s.", tags), FONT_SMALL, COLOR_TEAL);
        int near = clan_near_buildings(g, c, you);
        if (near)
            text(ui, ui_str(ui, "%s of yours within %d hexes of the village trouble them: " MINUS "%d opinion a quarter.", plural(a, near, "building"), CLAN_NEAR_RADIUS,
                            near * CLAN_PER_NEAR_BUILDING),
                 FONT_SMALL, COLOR_BAD);
        else text(ui, ui_str(ui, "None of your buildings stand within %d hexes of the village.", CLAN_NEAR_RADIUS), FONT_SMALL, COLOR_MUTED);
        if (o <= CLAN_HOSTILE_AT) text(ui, CLAY_STRING("They are hostile: expect raids on your stores within their reach."), FONT_SMALL, COLOR_BAD);
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("Show on map"), A_GOTO, k->village, true, BTN_NORMAL); }

        heading(ui, "Dealings");
        option_button(a, A_CLAN_ACT, c * 16 + CA_GIFT, "Send a gift", ui_str(ui, "%d cr", CLAN_GIFT_COST).chars,
                      ui_str(ui, "Tools, cloth and salt. Opinion +%d; once a quarter.", CLAN_GIFT_OPINION).chars, can_clan_gift(g, c));
        int cost = clan_trade_cost(g);
        if (k->trade)
            option_button(a, A_CLAN_ACT, c * 16 + CA_STOP_TRADE, "Stop trading", NULL,
                          ui_str(ui, "Now: %d biomass and %d medicine a quarter for %d credits.", CLAN_TRADE_BIOMASS, CLAN_TRADE_MEDICINE, cost).chars, NULL);
        else
            option_button(a, A_CLAN_ACT, c * 16 + CA_TRADE, "Trade with them", ui_str(ui, "%d cr a quarter", cost).chars,
                          ui_str(ui, "%d biomass and %d medicine each quarter at %d%% of the market price. Opinion +%d a quarter while it lasts.", CLAN_TRADE_BIOMASS,
                                 CLAN_TRADE_MEDICINE, (int)(CLAN_TRADE_PRICE_SHARE * 100), CLAN_TRADE_OPINION)
                              .chars,
                          can_clan_trade(g, c));
        option_button(a, A_CLAN_ACT, c * 16 + CA_HIRE, "Hire one of them", ui_str(ui, "%d cr a quarter", CLAN_WAGE).chars,
                      ui_str(ui, "Hired Vael work in your buildings for wages, needing no food or housing; they walk home if unpaid or unhappy. %d of %d hired.", k->hired,
                             max_hire(g, c))
                          .chars,
                      can_hire(g, c, 1));
        if (k->hired) option_button(a, A_CLAN_ACT, c * 16 + CA_LET_GO, "Let one go home", NULL, NULL, NULL);
        if (!k->allied)
            option_button(a, A_CLAN_ACT, c * 16 + CA_ALLY, "Alliance", NULL,
                          ui_str(ui, "%d of their warriors fight beside your army. Needs a Touched member of the family to speak for you and opinion %d; it breaks below %d.",
                                 (int)SDL_round(k->people * CLAN_ALLY_STRENGTH), CLAN_ALLY_MIN, CLAN_ALLY_KEEP)
                              .chars,
                          can_ally(g, c));
        if (k->guarded)
            option_button(a, A_CLAN_ACT, c * 16 + CA_UNPROTECT, "Lift your protection", NULL,
                          ui_str(ui, "Opinion " MINUS "%d; the stewards think less of you.", CLAN_UNPROTECT_OPINION).chars, NULL);
        else
            option_button(a, A_CLAN_ACT, c * 16 + CA_PROTECT, "Protect the village", NULL,
                          ui_str(ui, "Nobody may build, pave or claim land next to it. Opinion +%d, and a little more each quarter; stewards approve, industrialists don't.",
                                 CLAN_PROTECT_OPINION)
                              .chars,
                          can_protect(g, c));
        option_button(a, A_CLAN_ACT, c * 16 + CA_DISPLACE, "Drive them out", NULL,
                      ui_str(ui, "Your army takes the village and the forest there is cut down: +%d biomass, +%d medicine. Every other clan thinks %d less of you; stewards are appalled. Can't be undone.",
                             CLAN_LOOT_BIOMASS, CLAN_LOOT_MEDICINE, CLAN_DISPLACE_OTHERS)
                          .chars,
                      can_displace(g, c));

        char views[300] = "";
        for (int f = 0; f < g->faction_count; f++) {
            if (f == you || !g->factions[f].used || g->factions[f].gone) continue;
            snprintf(views + strlen(views), sizeof views - strlen(views), "%s%s %s", views[0] ? ", " : "", g->factions[f].name,
                     signed_num(ui, (int)SDL_round(clan_opinion(g, c, f))));
        }
        if (views[0]) text(ui, ui_str(ui, "What they think of the other houses: %s.", views), FONT_SMALL, COLOR_MUTED);

        heading(ui, "Their family");
        if (lead) person_row(a, k->head, ui_str(ui, "Leader" DOT "%d" DOT "%s", age_of(lead, g->day), way->name).chars);
        int order[PEOPLE_MAX], n = 0;
        for (int p = 0; p < g->people_count; p++)
            if (p != k->head && g->people[p].household == CLAN_HOUSE(c) && alive(&g->people[p])) order[n++] = p;
        for (int x = 1; x < n; x++)
            for (int y = x; y > 0 && g->people[order[y]].born < g->people[order[y - 1]].born; y--) {
                int t = order[y];
                order[y] = order[y - 1], order[y - 1] = t;
            }
        for (int j = 0; j < n; j++) {
            const Person *x = &g->people[order[j]];
            const char *role = lead && order[j] == lead->spouse ? "Partner of the leader" : age_of(x, g->day) < ADULT_AGE ? "Child" : "Of the clan";
            person_row(a, order[j], ui_str(ui, "%s" DOT "%d" DOT "%s", role, age_of(x, g->day), VAEL_WAYS[x->belief % WAY_COUNT].name).chars);
        }
    }
}

/* --- The whole screen --------------------------------------------------------------------- */

/* --- A new campaign --------------------------------------------------------------------------- */

/* "Wants free markets." as "wants free markets." */
static const char *lower_first(App *a, const char *s) {
    Clay_String out = ui_str(&a->ui, "%s", s);
    char *c = (char *)out.chars;
    if (c[0] >= 'A' && c[0] <= 'Z') c[0] = (char)(c[0] + 32);
    return out.chars;
}

/* Your house, family and rivals for this campaign, made from its seed: reroll for others. */
static void setup_screen(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Faction *me = player_c(g);
    SHEET_BEGIN(a, "Setup", max_h) {
        text(ui, ui_str(ui, "%s", me->name), FONT_TITLE, COLOR_AMBER);
        text(ui, ui_str(ui, "Bound for %s, a world of glowing forests.", g->world.planet), FONT_SMALL, COLOR_MUTED);
        heading(ui, "Your family");
        if (me->head >= 0) {
            const Person *h = &g->people[me->head];
            /* Its two best skills. */
            int best = 0, second = 1;
            if (h->skills[second] > h->skills[best]) best = 1, second = 0;
            for (int s = 2; s < SKILL_COUNT; s++) {
                if (h->skills[s] > h->skills[best]) second = best, best = s;
                else if (h->skills[s] > h->skills[second]) second = s;
            }
            const char *traits = trait_list(a, h);
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 12), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
                portrait_of(a, h, 72);
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                    text(ui, ui_str(ui, "%s, %d", person_name(a, h), age_of(h, g->day)), FONT_BOLD, COLOR_TEXT);
                    text(ui,
                         ui_str(ui, "Head of the house. %s%sbest at %s %d, %s %d. Of the %s: %s", traits[0] ? traits : "", traits[0] ? "; " : "",
                                lower_first(a, SKILLS[best].name), h->skills[best], lower_first(a, SKILLS[second].name), h->skills[second],
                                agenda_lower(a, h->belief), lower_first(a, AGENDAS[h->belief].text)),
                         FONT_SMALL, COLOR_MUTED);
                }
            }
        }
        for (int k = 0; k < g->people_count; k++) {
            const Person *c = &g->people[k];
            if (c->household != g->player || !alive(c) || k == me->head) continue;
            const char *traits = trait_list(a, c);
            bool spouse = me->head >= 0 && g->people[me->head].spouse == k;
            text(ui, ui_str(ui, "%s, %d%s%s%s", c->name, age_of(c, g->day), spouse ? " (spouse)" : "", traits[0] ? DOT : "", traits), FONT_BODY, COLOR_TEXT);
        }
        heading(ui, "The other houses");
        for (int f = 0; f < g->faction_count; f++) {
            if (f == g->player || !g->factions[f].used || g->factions[f].gone) continue;
            const Faction *h = &g->factions[f];
            const Person *lead = head_of(g, f);
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .padding = {ui_px(ui, 8), 0, 0, 0}},
                  .border = {.color = cc(h->color, 0.8f), .width = {3, 0, 0, 0, 0}}}) {
                text(ui, ui_str(ui, "%s", h->name), FONT_BOLD, h->color);
                if (lead) {
                    char temper[48];
                    temper_word(temper_aggression(lead), temper_cunning(lead), temper, sizeof temper);
                    text(ui, ui_str(ui, "Led by %s, %s" DOT "%s: %s", lead->name, temper, AGENDAS[lead->belief].name, lower_first(a, AGENDAS[lead->belief].text)), FONT_SMALL,
                         COLOR_MUTED);
                }
            }
        }
        text(ui, CLAY_STRING("Reroll for another house, family, rivals and planet."), FONT_SMALL, COLOR_MUTED);
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, CLAY_STRING("Reroll"), A_REROLL, 0, true, BTN_NORMAL);
            button(a, CLAY_STRING("Begin"), A_SETUP_BEGIN, 0, true, BTN_PRIMARY);
        }
    }
}

static void bullet(Ui *ui, Clay_String s) {
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8)}}) {
        text(ui, CLAY_STRING("\xe2\x80\xa2"), FONT_BODY, COLOR_AMBER);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, s, FONT_BODY, COLOR_TEXT); }
    }
}

static void intro_screen(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Faction *me = player_c(g);
    SHEET_BEGIN(a, "Intro", max_h) {
        text(ui, CLAY_STRING("Inheritors"), FONT_TITLE, COLOR_TEXT);
        text(ui, date_str(ui, g->day), FONT_SMALL, COLOR_MUTED);
        text(ui, CLAY_STRING("Forty ships warped into an uncharted region of space to claim new worlds. The jump succeeded. The signal home never answered."), FONT_BOLD,
             COLOR_TEXT);
        text(ui,
             ui_str(ui, "%s has landed on %s, a world of glowing forests, with %d colonists, %d credits, %d food and one generator. No reinforcements, no orders: what you build is all there will be.",
                    me->name, g->world.planet, HOUSE_START_POPULATION, HOUSE_START_CREDITS, HOUSE_START_FOOD),
             FONT_BODY, COLOR_TEXT);
        heading(ui, "Getting started");
        bullet(ui, CLAY_STRING("Start with income: a mine on rock, a smelter and a trade depot to sell alloy. Without income you will run dry."));
        bullet(ui, ui_str(ui, "Then food: your %d food lasts a few months. A purifier on ice makes water; hydroponics turns it into food. You can also buy food in the Market.",
                          HOUSE_START_FOOD));
        bullet(ui, CLAY_STRING("Buildings that touch share goods and power. Roads link distant ones. Every building needs a crew."));
        bullet(ui, CLAY_STRING("Later: fabricators make machine parts to automate buildings, and habitats house more colonists."));
        if (me->head >= 0)
            bullet(ui, ui_str(ui, "You are %s. Your skills and traits shape the colony; when you die, your heir takes over. Meet the family in the Family tab.",
                              person_name(a, &g->people[me->head])));
        bullet(ui, CLAY_STRING("The glowing forests are one living thing, the Weave. Pollution and buildings at its edge anger it; clearing or burning it wounds it, and it remembers."));
        char names[160] = "";
        int n = 0;
        for (int f = 0; f < g->faction_count; f++)
            if (f != g->player && g->factions[f].used && !g->factions[f].gone)
                snprintf(names + strlen(names), sizeof names - strlen(names), "%s%s", n++ ? ", " : "", g->factions[f].name);
        bullet(ui, ui_str(ui, "%d other houses share the planet and the council: %s. The Houses tab holds the laws, your army, your schemes and the Weave.", n, names));
        bullet(ui, CLAY_STRING("There is no last turn: play as long as your line lasts. Grow rich, hold the council, outlast the other houses, or make peace with the planet."));
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("Begin"), A_INTRO_CLOSE, 0, true, BTN_PRIMARY); }
    }
}

/* --- Playing the Weave ------------------------------------------------------------------------ */

/* A warning in a box: a march on the heart. */
static void warn_box(App *a, const char *s) {
    Ui *ui = &a->ui;
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .padding = {ui_px(ui, 12), ui_px(ui, 12), ui_px(ui, 8), ui_px(ui, 8)}},
          .backgroundColor = cc(0x2a1616, 0.95f),
          .cornerRadius = CLAY_CORNER_RADIUS(10 * ui->scale),
          .border = {.color = cc(COLOR_BAD, 0.7f), .width = {1, 1, 1, 1, 0}}}) {
        text(ui, ui_str(ui, "%s", s), FONT_BODY, COLOR_TEXT);
    }
}

static const char *threat_line(App *a) {
    const Game *g = a->game;
    int f = g->play.threat_house;
    if (f < 0) return NULL;
    return ui_str(&a->ui, "%s is marching on your heart with %d troops. They arrive at the end of this year. Your heart's defence: %d.", g->factions[f].name,
                  units_of(g, f, UNIT_TROOP), heart_defence(g))
        .chars;
}

static void weave_top_bar(App *a, int top) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Faction *me = player_c(g);
    int biomass, spores, fled, absorbed, pacts, total;
    weave_income(g, &biomass, &spores);
    answered(g, &fled, &absorbed, &pacts, &total);
    int health = weave_health(g), years = years_played(g);
    Clay_ElementId id = CLAY_ID("TopBar");
    ui_add_panel(ui, id);
    CLAY({.id = id,
          .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                     .layoutDirection = CLAY_TOP_TO_BOTTOM,
                     .padding = {ui_px(ui, 14), ui_px(ui, 14), (uint16_t)(top + ui_px(ui, 8)), ui_px(ui, 8)},
                     .childGap = ui_px(ui, 6)},
          .backgroundColor = cc(COLOR_PANEL, 0.97f)}) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                chip(ui, date_str(ui, g->day), FONT_TITLE, COLOR_TEAL);
                chip(ui, ui_str(ui, "The Weave of %s" DOT "%s", g->world.planet, clock_state(a).chars), FONT_SMALL, COLOR_MUTED);
            }
            clock_buttons(a);
        }
        bool narrow = a->width < 560 * ui->scale;
        for (int line = 0; line < (narrow ? 2 : 1); line++)
            CLAY({.layout = {.childGap = ui_px(ui, 14), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
                if (line == 0) {
                    CLAY({.layout = {.childGap = ui_px(ui, 4)}}) {
                        chip(ui, ui_str(ui, "%d biomass", me->credits), FONT_BOLD, COLOR_TEAL);
                        chip(ui, ui_str(ui, "(+%d)", biomass), FONT_BODY, COLOR_GOOD);
                    }
                    CLAY({.layout = {.childGap = ui_px(ui, 4)}}) {
                        chip(ui, ui_str(ui, "%d spores", me->influence), FONT_BODY, COLOR_TEXT);
                        chip(ui, ui_str(ui, "(+%d)", spores), FONT_BODY, COLOR_GOOD);
                    }
                }
                if (line == 1 || !narrow) {
                    chip(ui, ui_str(ui, "%d%% forest", health), FONT_BODY, health < 40 ? COLOR_BAD : COLOR_TEXT);
                    chip(ui, ui_str(ui, "%d/%d answered", fled + absorbed + pacts, total), FONT_BODY, COLOR_TEXT);
                    if (g->play.threat_house >= 0) chip(ui, CLAY_STRING("A march on the heart!"), FONT_BOLD, COLOR_BAD);
                }
            }
        text(ui,
             g->play.outcome == OUTCOME_ANSWERED ? CLAY_STRING("The newcomers are answered. The campaign goes on.")
             : g->play.outcome == OUTCOME_ENDURED ? CLAY_STRING("The Weave has endured. The campaign goes on.")
                                                  : ui_str(ui, "Answer the newcomers" DOT "%d years left", imax(0, WP_YEARS - years)),
             FONT_SMALL, COLOR_MUTED);
    }
}

static void weave_hex_sheet(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int i = a->selected;
    const Tile *t = &g->world.tiles[i];
    Coord c = hex_coord(i, g->world.width);
    int clan = clan_at(g, i), owner = t->owner;
    bool held = owner != NO_OWNER && owner != g->player && !g->factions[owner].gone;
    const char *title = held ? ui_str(ui, "%s: %s", g->factions[owner].name, t->building ? lower_first(a, BUILDINGS[t->building].name) : "land").chars
                        : i == g->mystery.heart ? "The heart"
                        : clan >= 0             ? ui_str(ui, "Village of %s", g->clans[clan].name).chars
                        : t->building           ? BUILDINGS[t->building].name
                        : t->terrain == TERRAIN_FOREST ? "Your forest"
                                                       : TERRAIN[t->terrain].name;
    SHEET_BEGIN(a, "Sheet", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = ui_px(ui, 2)}}) {
                text(ui, ui_str(ui, "%s", title), FONT_TITLE, held ? g->factions[owner].color : COLOR_TEXT);
                text(ui, ui_str(ui, "%s" DOT "hex %d, %d", TERRAIN[t->terrain].name, c.col, c.row), FONT_SMALL, COLOR_MUTED);
            }
            button(a, CLAY_STRING("Close"), A_CLOSE_SHEET, 0, true, BTN_NORMAL);
        }
        if (held) {
            const Person *lead = head_of(g, owner);
            const char *stand = standing(g, owner);
            text(ui, ui_str(ui, "%s, led by %s. %c%s.", AGENDAS[agenda_of(g, owner)].name, lead ? person_name(a, lead) : "no one", stand[0] - 32, stand + 1), FONT_SMALL,
                 COLOR_MUTED);
            text(ui,
                 ui_str(ui, "Touched %d%%" DOT "fear %d" DOT "trust %d" DOT "%d troops.", (int)js_round(g->weave.touched[owner]), (int)js_round(g->play.fear[owner]),
                        (int)js_round(g->play.trust[owner]), units_of(g, owner, UNIT_TROOP)),
                 FONT_BODY, COLOR_TEXT);
            option_button(a, A_OVERGROW, 0, "Overgrow it", ui_str(ui, "%d biomass", WP_OVERGROW_COST).chars,
                          ui_str(ui, "Roots and creatures (strength %d, more from dens within %d) against %d defenders: %d%% chance. Taken, it becomes forest.%s Can't be undone.",
                                 overgrow_strength(g, i), WP_DEN_RADIUS, holding_defence(g, i), overgrow_odds(g, i),
                                 t->building == B_HALL ? ui_str(ui, " A frightened house (fear %d+) that loses its hall flees.", WP_FLEE_FEAR).chars : "")
                              .chars,
                          can_overgrow(g, i));
        } else if (i == g->mystery.heart) {
            text(ui, CLAY_STRING("A root mass the size of a mountain, glowing with slow thought. If the newcomers burn it, the Weave dies."), FONT_BODY, COLOR_TEXT);
            text(ui,
                 ui_str(ui, "Defence %d: %d, +%d for each creature den within %d hexes, +%d for each Vael clan.", heart_defence(g), WP_HEART_DEFENCE, WP_DEN_STRENGTH,
                        WP_DEN_RADIUS, WP_HEART_PER_CLAN),
                 FONT_SMALL, COLOR_MUTED);
            const char *th = threat_line(a);
            if (th) warn_box(a, th);
        } else if (clan >= 0) {
            const Clan *k = &g->clans[clan];
            text(ui,
                 ui_str(ui, "%d Vael, led by %s. Every one of them is Touched: your hands among the stalks. Each clan brings %d spore a year and guards your heart.", k->people,
                        k->head >= 0 ? g->people[k->head].name : "no one", WP_SPORES_PER_CLAN),
                 FONT_BODY, COLOR_TEXT);
        } else if (t->terrain == TERRAIN_FOREST) {
            static uint8_t joined[MAP_MAX_TILES];
            weave_core(g, joined);
            bool wild = g->play.wild[i];
            text(ui,
                 wild ? CLAY_STRING("This lobe broke away and grew its own will. Reach it with your forest again and it rejoins you.")
                 : joined[i] ? CLAY_STRING("Joined to your heart through the forest.")
                             : ui_str(ui, "Cut off from your heart: it yields half, and a lobe of %d+ hexes without a spore tower may break away.", WP_LOBE_BREAK_SIZE),
                 FONT_SMALL, COLOR_MUTED);
            if (t->building) text(ui, ui_str(ui, "%s", BUILDINGS[t->building].description), FONT_BODY, COLOR_TEXT);
            else if (!wild) {
                heading(ui, "Grow an organ");
                static const int ORGANS[3] = {B_SPORE_TOWER, B_DIGESTER, B_DEN};
                for (int k = 0; k < 3; k++)
                    option_button(a, A_ORGAN, ORGANS[k], BUILDINGS[ORGANS[k]].name, ui_str(ui, "%d biomass", BUILDINGS[ORGANS[k]].cost).chars,
                                  BUILDINGS[ORGANS[k]].description, can_grow_organ(g, i, ORGANS[k]));
            }
        } else if (t->terrain == TERRAIN_PLAINS) {
            text(ui, CLAY_STRING("Open ground the newcomers want."), FONT_SMALL, COLOR_MUTED);
            option_button(a, A_GROW, 0, "Grow into it", ui_str(ui, "%d biomass", WP_GROW_COST).chars,
                          "The forest spreads here. Join cut-off lobes back to your heart, or hem the newcomers in.", can_grow(g, i));
        } else {
            text(ui, CLAY_STRING("The Weave cannot grow here."), FONT_SMALL, COLOR_MUTED);
        }
    }
}

static int holdings_of(const Game *g, int f, int *hall) {
    int n = 0;
    *hall = -1;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->owner != f || !t->building) continue;
        n++;
        if (t->building == B_HALL) *hall = i;
    }
    return n;
}

static void newcomers(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int fled, absorbed, pacts, total;
    answered(g, &fled, &absorbed, &pacts, &total);
    SHEET_BEGIN(a, "Newcomers", max_h) {
        text(ui, CLAY_STRING("The newcomers"), FONT_TITLE, COLOR_TEAL);
        text(ui,
             ui_str(ui, "Answer every house to win: drive it off (overgrow its hall once it fears you), absorb it (its colonists all Touched), or bind it with a pact. You have answered %d of %d.",
                    fled + absorbed + pacts, total),
             FONT_SMALL, COLOR_MUTED);
        const char *th = threat_line(a);
        if (th) warn_box(a, th);
        for (int f = 0; f < g->faction_count; f++) {
            if (f == g->player || !g->factions[f].used) continue;
            const Faction *h = &g->factions[f];
            const Person *lead = head_of(g, f);
            int hall, n = holdings_of(g, f, &hall);
            divider(ui);
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM, .padding = {ui_px(ui, 10), 0, 0, 0}, .childGap = ui_px(ui, 6)},
                  .border = {.color = cc(h->color, 0.8f), .width = {3, 0, 0, 0, 0}}}) {
                CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8)}}) {
                    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}}) { text(ui, ui_str(ui, "%s", h->name), FONT_BOLD, h->color); }
                    text(ui, ui_str(ui, "%s", standing(g, f)), FONT_SMALL, COLOR_MUTED);
                }
                text(ui,
                     h->gone ? ui_str(ui, "%s. Its ships wait in orbit.", AGENDAS[agenda_of(g, f)].name)
                             : ui_str(ui, "%s, led by %s. %d holdings, %d troops.", AGENDAS[agenda_of(g, f)].name, lead ? person_name(a, lead) : "no one", n, units_of(g, f, UNIT_TROOP)),
                     FONT_SMALL, COLOR_MUTED);
                if (!h->gone) {
                    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
                        stat(a, ui_str(ui, "%d%%", (int)js_round(g->weave.touched[f])).chars, "Touched");
                        stat(a, ui_str(ui, "%d", (int)js_round(g->play.fear[f])).chars, "fear");
                        stat(a, ui_str(ui, "%d", (int)js_round(g->play.trust[f])).chars, "trust");
                        stat(a, g->play.pact[f] ? "yes" : "no", "pact");
                    }
                }
                if (newcomer(g, f)) {
                    option_button(a, A_STORM, f, "Spore storm", ui_str(ui, "%d spores", WP_STORM_COST).chars,
                                  ui_str(ui, "They lose %d wealth and %d%% of their troops. Fear +%d, Touched +%d, trust %d.", WP_STORM_WEALTH, (int)(WP_STORM_TROOPS * 100),
                                         WP_STORM_FEAR, WP_STORM_TOUCHED, WP_STORM_TRUST)
                                      .chars,
                                  can_storm(g, f));
                    option_button(a, A_WHISPER, f, "Send dreams", ui_str(ui, "%d spores", WP_WHISPER_COST).chars,
                                  ui_str(ui, "Whisper to their heirs in their sleep. Trust +%d, Touched +%d. Trust fades by %d a year.", WP_WHISPER_TRUST, WP_WHISPER_TOUCHED,
                                         WP_TRUST_DRIFT)
                                      .chars,
                                  can_whisper(g, f));
                    if (!g->play.pact[f])
                        option_button(a, A_PACT, f, "Offer a pact", ui_str(ui, "%d spores", WP_PACT_COST).chars,
                                      "They swear never to cut your forest again, and count as answered.", can_offer_pact(g, f));
                }
                if (hall >= 0) button(a, CLAY_STRING("Show their hall"), A_GOTO, hall, true, BTN_NORMAL);
            }
        }
    }
}

static void weave_body(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int trees = forest_count(g), joined = weave_core(g, NULL), biomass, spores;
    weave_income(g, &biomass, &spores);
    static int16_t label[MAP_MAX_TILES];
    static int sizes[64];
    int lobes = weave_lobes(g, label, sizes, 64), wild = 0;
    for (int i = 0; i < world_size(&g->world); i++) wild += g->play.wild[i];
    int heart = g->mystery.heart;
    SHEET_BEGIN(a, "Body", max_h) {
        text(ui, CLAY_STRING("The Weave"), FONT_TITLE, COLOR_TEAL);
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            stat(a, ui_str(ui, "%d", trees).chars, ui_str(ui, "forest hexes (%d%%)", weave_health(g)).chars);
            stat(a, ui_str(ui, "%d", joined).chars, "joined to the heart");
        }
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 6)}}) {
            stat(a, ui_str(ui, "+%d", biomass).chars, "biomass a year");
            stat(a, ui_str(ui, "+%d", spores).chars, "spores a year");
        }
        text(ui,
             ui_str(ui, "Every forest hex joined to the heart yields %d biomass a year; cut-off lobes yield half. Below %d%% of your first forest, the Weave dies.",
                    (int)WP_BIOMASS_PER_FOREST, (int)(WP_LOSE_FOREST_SHARE * 100)),
             FONT_SMALL, COLOR_MUTED);
        if (lobes) {
            char list[160] = "";
            for (int k = 0; k < lobes && k < 64; k++) snprintf(list + strlen(list), sizeof list - strlen(list), "%s%d", k ? ", " : "", sizes[k]);
            text(ui,
                 ui_str(ui, "%d cut-off %s: %s hexes. Grow forest to join them back, or a spore tower keeps a lobe loyal.", lobes, lobes == 1 ? "lobe" : "lobes", list),
                 FONT_BODY, COLOR_TEXT);
        }
        if (wild) text(ui, ui_str(ui, "%d hexes broke away and follow their own will.", wild), FONT_SMALL, COLOR_MUTED);
        heading(ui, "Organs");
        text(ui,
             ui_str(ui, "%d spore towers, %d digesting stalks, %d creature dens. Tap a forest hex to grow one.", live_organs(g, B_SPORE_TOWER, NULL),
                    live_organs(g, B_DIGESTER, NULL), live_organs(g, B_DEN, NULL)),
             FONT_BODY, COLOR_TEXT);
        heading(ui, "The heart");
        text(ui, ui_str(ui, "Defence %d.", heart_defence(g)), FONT_BODY, COLOR_TEXT);
        const char *th = threat_line(a);
        if (th) warn_box(a, th);
        if (heart >= 0) button(a, CLAY_STRING("Show the heart"), A_GOTO, heart, true, BTN_NORMAL);
        heading(ui, "Memory");
        text(ui, ui_str(ui, "Year %d of the newcomers. The Weave remembers:", years_played(g) + 1), FONT_SMALL, COLOR_MUTED);
        for (int k = g->chronicle_count - 1; k >= 0 && k >= g->chronicle_count - 12; k--) text(ui, ui_str(ui, "%s", chronicle_at(g, k)->text), FONT_BODY, COLOR_TEXT);
    }
}

static void weave_report(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    static const char *TITLES[WLOG_COUNT] = {"The Weave", "Spores among the newcomers", "The newcomers"};
    static const char *WARN[] = {"march", "burned", "cleared", "killed", "broken away"};
    SHEET_BEGIN(a, "Report", max_h) {
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .childGap = ui_px(ui, 8), .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}}}) {
            CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
                text(ui, ui_str(ui, "Year %d report", years_played(g)), FONT_TITLE, COLOR_TEAL);
                text(ui, CLAY_STRING("How the year went"), FONT_SMALL, COLOR_MUTED);
            }
            button(a, ui_str(ui, "Into year %d", years_played(g) + 1), A_REPORT_CLOSE, 0, true, BTN_PRIMARY);
        }
        for (int s = 0; s < WLOG_COUNT; s++) {
            if (!g->play.log_count[s]) continue;
            heading(ui, TITLES[s]);
            for (int k = 0; k < g->play.log_count[s]; k++) {
                const char *line = g->play.log[s][k];
                bool warn = false;
                for (size_t w = 0; w < sizeof WARN / sizeof WARN[0]; w++) warn |= strstr(line, WARN[w]) != NULL;
                text(ui, ui_str(ui, "%s", line), FONT_BODY, warn ? 0xffcf7a : COLOR_TEXT);
            }
        }
        const char *th = threat_line(a);
        if (th) warn_box(a, th);
    }
}

static void side_screen(App *a, float max_h) {
    Ui *ui = &a->ui;
    SHEET_BEGIN(a, "Side", max_h) {
        text(ui, CLAY_STRING("Inheritors"), FONT_TITLE, COLOR_TEXT);
        text(ui, CLAY_STRING("Forty ships warped into an uncharted region of space. On one world, the forests are a single living mind."), FONT_BOLD, COLOR_TEXT);
        heading(ui, "Choose your side");
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
            text(ui, CLAY_STRING("A house"), FONT_BOLD, COLOR_AMBER);
            text(ui, CLAY_STRING("Lead a family corporation across generations: build industry, trade, scheme on the council, and face a planet that remembers."), FONT_BODY,
                 COLOR_TEXT);
        }
        CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
            text(ui, CLAY_STRING("The Weave"), FONT_BOLD, COLOR_TEAL);
            text(ui, CLAY_STRING("Be the planet. Grow, think in years, and answer the newcomers who cut your forests: absorb them, drive them off, or make peace."), FONT_BODY,
                 COLOR_TEXT);
        }
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, CLAY_STRING("A house"), A_SIDE, 0, true, BTN_PRIMARY);
            button(a, CLAY_STRING("The Weave"), A_SIDE, 1, true, BTN_NORMAL);
        }
    }
}

static void weave_intro_screen(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    int houses = 0;
    for (int f = 0; f < g->faction_count; f++) houses += f != g->player && g->factions[f].used;
    SHEET_BEGIN(a, "WeaveIntro", max_h) {
        text(ui, CLAY_STRING("The Weave"), FONT_TITLE, COLOR_TEAL);
        text(ui, CLAY_STRING("For an age you were the only mind on this continent. Then fire fell out of the sky, and strangers began to cut."), FONT_BOLD, COLOR_TEXT);
        heading(ui, "How the Weave plays");
        bullet(ui, CLAY_STRING("One turn is a year. Your forest feeds you biomass; your spores carry your will. Keep the forest joined to your heart."));
        bullet(ui, CLAY_STRING("Tap open plains next to your forest to grow into them. Tap your forest to grow organs: spore towers, digesting stalks, creature dens."));
        bullet(ui, ui_str(ui, "%d houses have landed. Each year they build, clear your forest, and pollute. Some will march on your heart: dens near it are its guard.", houses));
        bullet(ui, CLAY_STRING("Answer every house to win: overgrow its holdings until it flees, make its colonists Touched until it is yours, or send dreams until it trusts you enough for a pact."));
        bullet(ui, ui_str(ui, "Cut-off lobes of forest may break away and follow their own will. If your heart burns, or your forest falls below %d%%, the Weave dies.",
                          (int)(WP_LOSE_FOREST_SHARE * 100)));
        bullet(ui, ui_str(ui, "You have %d years.", WP_YEARS));
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) { button(a, CLAY_STRING("Begin"), A_INTRO_CLOSE, 0, true, BTN_PRIMARY); }
    }
}

void app_layout(App *a) {
    Ui *ui = &a->ui;
    SDL_Rect safe = {0, 0, 0, 0};
    int top = 0, bottom = 0;
    if (SDL_GetWindowSafeArea(a->window, &safe)) {
        int wh = 0;
        SDL_GetWindowSize(a->window, NULL, &wh);
        top = (int)(safe.y * a->density);
        bottom = (int)((wh - safe.y - safe.h) * a->density);
    }
    ui_begin(ui, a->width, a->height);
    CLAY({.id = CLAY_ID("Root"), .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}, .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
        top_bar(a, top);
        /* Room for sheets: the screen less the bars, roughly. */
        float room = a->height - ui_px(ui, 230) - top - bottom;
        CLAY({.id = CLAY_ID("Middle"),
              .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                         .layoutDirection = CLAY_TOP_TO_BOTTOM,
                         .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_BOTTOM},
                         .padding = CLAY_PADDING_ALL(ui_px(ui, 8)),
                         .childGap = ui_px(ui, 8)}}) {
            if (a->toast[0]) {
                Clay_ElementId tid = ui_add_button(ui, A_TOAST_CLOSE, 0, true);
                ui_add_panel(ui, tid);
                CLAY({.id = tid,
                      .layout = {.sizing = {.width = CLAY_SIZING_FIT(0, 560 * ui->scale)}, .padding = {ui_px(ui, 14), ui_px(ui, 14), ui_px(ui, 10), ui_px(ui, 10)}},
                      .backgroundColor = cc(0x2a2216, 0.97f),
                      .cornerRadius = CLAY_CORNER_RADIUS(12 * ui->scale),
                      .border = {.color = cc(COLOR_AMBER, 0.6f), .width = {1, 1, 1, 1, 0}}}) {
                    text(ui, ui_str(ui, "%s", a->toast), FONT_BODY, COLOR_TEXT);
                }
            }
            bool weave = weave_campaign(a->game);
            if (a->opening == OPENING_SIDE) side_screen(a, room);
            else if (a->opening == OPENING_SETUP) setup_screen(a, room);
            else if (a->opening == OPENING_INTRO) intro_screen(a, room);
            else if (a->opening == OPENING_WEAVE_INTRO) weave_intro_screen(a, room);
            else if (a->show_menu) menu(a, room);
            else if (a->game->over) game_over(a, room);
            else if (a->show_report && weave) weave_report(a, room);
            else if (a->show_report) report(a, room);
            else if (weave && a->tab == WTAB_NEWCOMERS) newcomers(a, room);
            else if (weave && a->tab == WTAB_BODY) weave_body(a, room);
            else if (weave && a->selected >= 0) weave_hex_sheet(a, room * 0.62f);
            else if (weave && !a->toast[0]) {
                CLAY({.layout = {.padding = {ui_px(ui, 14), ui_px(ui, 14), ui_px(ui, 8), ui_px(ui, 8)}},
                      .backgroundColor = cc(COLOR_PANEL, 0.85f),
                      .cornerRadius = CLAY_CORNER_RADIUS(16 * ui->scale)}) {
                    text(ui, CLAY_STRING("Tap open plains to grow, your forest to grow organs, a house's land to overgrow it."), FONT_SMALL, COLOR_MUTED);
                }
            } else if (weave) {
                /* A toast is showing; nothing else. */
            }
            else if (a->show_events && a->game->event_count) event_card(a, room);
            else if (a->post_for >= 0 && a->post_for < a->game->people_count) post_picker(a, room);
            else if (a->person >= 0 && a->person < a->game->people_count) character(a, room);
            else if (a->house >= 0 && a->house < a->game->faction_count) house_card(a, room);
            else if (clan_alive(a->game, a->clan)) clan_card(a, room);
            else if (a->show_weave) weave_card(a, room);
            else if (a->tab == TAB_FAMILY) family(a, room);
            else if (a->tab == TAB_HOUSES) houses(a, room);
            else if (a->tab == TAB_INDUSTRY) industry(a, room);
            else if (a->tab == TAB_MARKET) market(a, room);
            else if (a->unit >= 0) unit_sheet(a, room * 0.5f);
            else if (a->selected >= 0) hex_sheet(a, room * 0.62f);
            else if (!a->toast[0]) {
                CLAY({.layout = {.padding = {ui_px(ui, 14), ui_px(ui, 14), ui_px(ui, 8), ui_px(ui, 8)}},
                      .backgroundColor = cc(COLOR_PANEL, 0.85f),
                      .cornerRadius = CLAY_CORNER_RADIUS(16 * ui->scale)}) {
                    text(ui, CLAY_STRING("Tap a hex to build. Drag to pan, pinch or scroll to zoom."), FONT_SMALL, COLOR_MUTED);
                }
            }
        }
        bottom_nav(a, bottom);
        /* Numbers rising from hexes, over the map. */
        Uint64 now = SDL_GetTicks();
        for (int k = 0; k < a->float_count; k++) {
            float t = (float)(now - a->floats[k].start) / 1400.0f;
            if (t >= 1) continue;
            float x, y;
            mapview_screen_of(&a->map, &a->game->world, a->floats[k].index, a->width, a->height, &x, &y);
            y -= (float)(28 * 0.6 * a->map.scale) + 26 * ui->scale * SDL_sqrtf(t);
            float w = 140 * ui->scale;
            CLAY({.layout = {.sizing = {CLAY_SIZING_FIXED(w), CLAY_SIZING_FIT(0)}, .childAlignment = {.x = CLAY_ALIGN_X_CENTER}},
                  .floating = {.attachTo = CLAY_ATTACH_TO_ROOT, .offset = {x - w / 2, y - 12 * ui->scale}, .zIndex = 5,
                               .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH}}) {
                CLAY_TEXT(ui_str(ui, "%s", a->floats[k].text),
                          CLAY_TEXT_CONFIG({.fontId = FONT_BOLD, .textColor = cc(a->floats[k].color, SDL_min(1.0f, (1 - t) * 1.6f)), .wrapMode = CLAY_TEXT_WRAP_NONE}));
            }
        }
    }
}

/* --- Taps ----------------------------------------------------------------------------------- */

static void push_undo(App *a) {
    if (a->undo_count == UNDO_MAX) {
        Game *oldest = a->undo[0];
        memmove(a->undo, a->undo + 1, sizeof(Game *) * (UNDO_MAX - 1));
        a->undo[UNDO_MAX - 1] = oldest;
        a->undo_count--;
    }
    if (!a->undo[a->undo_count]) a->undo[a->undo_count] = SDL_malloc(sizeof(Game));
    memcpy(a->undo[a->undo_count++], a->game, sizeof(Game));
}

/* Runs a move: kept (and undoable) if allowed, otherwise the reason is shown. */
static void move(App *a, const char *(*fn)(Game *, int, int), int index) {
    push_undo(a);
    const char *e = fn(a->game, index, a->game->player);
    if (e) {
        a->undo_count--;
        snprintf(a->toast, sizeof a->toast, "%s", e);
        return;
    }
    a->toast[0] = 0;
    app_refresh(a);
    app_save(a);
}

static const char *pause_move(Game *g, int i, int f) { return do_set_paused(g, i, true, f); }
static const char *resume_move(Game *g, int i, int f) { return do_set_paused(g, i, false, f); }

static void order_step(App *a, int arg) {
    Game *g = a->game;
    int r = arg >> 6, buy = (arg >> 5) & 1, field = (arg >> 2) & 7, up = arg & 3;
    MarketOrder o = player(g)->orders[r];
    OrderSide *s = buy ? &o.buy : &o.sell;
    int dir = up == 1 ? 1 : -1;
    int price = trade_price(&g->market, r);
    int step = price >= 40 ? (int)(price * 0.05 + 0.5) : 1;
    if (field == OF_ON) {
        if (s->on) s->on = false;
        else *s = default_side(&g->market, r, buy);
    } else if (field == OF_LIMIT) {
        s->limit += dir * step;
    } else if (field == OF_STOCK) {
        s->stock += dir * 5;
    } else {
        s->per_season += dir;
    }
    push_undo(a);
    do_set_order(g, r, o, g->player);
    app_refresh(a);
    app_save(a);
}

static void press(App *a, int action, int arg);

/* A press, and how it felt: what changed is heard and seen, a refusal buzzes. */
void app_press(App *a, int action, int arg) {
    Game *g = a->game;
    memcpy(a->before, g, sizeof *g);
    char toast[sizeof a->toast];
    memcpy(toast, a->toast, sizeof toast);
    int tab = a->tab;
    press(a, action, arg);
    bool changed = memcmp(a->before, g, sizeof *g) != 0;
    if (action == A_UNDO) {
        if (changed) {
            sfx_play(SND_UNDO, 0);
            sfx_vibrate((const int[]){10}, 1);
        }
    } else if (action == A_PLAY || action == A_SPEED) {
        sfx_play(SND_TAP, 0);
    } else if (action == A_NEW_GAME || action == A_REROLL) {
        sfx_play(SND_CHOOSE, 0);
    } else if (changed) {
        app_feel(a, a->before, action, arg);
    } else if (a->toast[0] && strcmp(a->toast, toast)) {
        sfx_play(SND_ERROR, 0);
        sfx_vibrate((const int[]){10, 30, 10}, 3);
    } else if (action == A_TAB && a->tab != tab) {
        sfx_play(SND_TAP, 0);
    }
    /* A new card waiting is announced. */
    if (g->event_count && a->show_events && g->events[0].id != a->last_card) {
        a->last_card = g->events[0].id;
        sfx_play(SND_CARD, 0.15f);
    }
}

static void press(App *a, int action, int arg) {
    Game *g = a->game;
    int i = a->selected;
    /* The opening screens come first. */
    if (a->opening != OPENING_NONE && action != A_REROLL && action != A_SETUP_BEGIN && action != A_INTRO_CLOSE && action != A_SIDE) return;
    switch (action) {
    case A_TAB:
        a->tab = arg;
        a->show_report = a->show_menu = a->show_events = a->show_weave = false;
        a->person = a->house = a->post_for = a->clan = -1;
        break;
    case A_PLAY:
        a->show_menu = false;
        a->toast[0] = 0;
        if (g->over) break;
        /* Cards first: the clock waits for them. */
        if (g->event_count) {
            a->show_events = true;
            a->show_report = false;
            break;
        }
        app_set_running(a, !a->running);
        break;
    case A_SPEED: app_set_speed(a, arg); break;
    case A_CHOOSE: {
        if (!g->event_count || arg < 0 || arg >= g->events[0].choice_count) break;
        /* An answer that rolls dice shows how they fell: it can't be taken back. */
        bool chance = g->events[0].choices[arg].percent > 0;
        push_undo(a);
        const char *e = resolve_event(g, arg);
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
            break;
        }
        if (chance) {
            a->undo_count = 0;
            memcpy(a->turn_start, g, sizeof *g);
        }
        a->toast[0] = 0;
        a->show_events = g->event_count > 0;
        app_refresh(a);
        app_save(a);
        break;
    }
    case A_EVENTS_CLOSE: a->show_events = false; break;
    case A_PERSON:
        a->person = arg;
        a->show_events = false;
        break;
    case A_PERSON_CLOSE: a->person = -1; break;
    case A_HOUSE:
        a->house = arg;
        a->person = -1;
        a->show_events = false;
        break;
    case A_HOUSE_CLOSE: a->house = -1; break;
    case A_CLAN:
        a->clan = arg;
        a->person = a->house = -1;
        a->show_events = false;
        break;
    case A_CLAN_CLOSE: a->clan = -1; break;
    case A_WEAVE:
        a->show_weave = true;
        a->person = a->house = a->clan = -1;
        a->show_events = false;
        break;
    case A_WEAVE_CLOSE: a->show_weave = false; break;
    case A_MASKS:
        push_undo(a);
        do_masks(g, arg >= 2, arg % 2 == 1);
        app_refresh(a);
        app_save(a);
        break;
    case A_CLEAR:
    case A_COMMUNE: {
        push_undo(a);
        const char *e = action == A_CLEAR ? do_clear(g, i, arg == 1) : do_commune(g);
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
            break;
        }
        a->toast[0] = 0;
        if (action == A_COMMUNE) {
            a->show_weave = false;
            a->show_events = true;
        }
        app_refresh(a);
        app_save(a);
        break;
    }
    case A_POST_PICK:
        a->post_for = arg;
        a->show_events = false;
        break;
    case A_POST_CLOSE: a->post_for = -1; break;
    case A_UNIT:
        a->tab = TAB_WORLD;
        a->person = a->house = a->clan = -1;
        a->show_weave = a->show_report = a->show_menu = false;
        if (arg == -2) {
            /* All your units. */
            app_command(a, -1);
            for (int k = 0; k < g->unit_count; k++)
                if (g->units[k].used && g->units[k].owner == g->player) {
                    if (a->unit < 0) a->unit = k;
                    a->picked[k] = 1;
                }
        } else {
            app_command(a, arg);
        }
        a->selected = -1;
        if (a->unit >= 0) app_focus(a, g->units[a->unit].at);
        break;
    case A_UNIT_CLOSE: app_command(a, -1); break;
    case A_AIM_CANCEL: a->aim = -1; break;
    case A_NEARBY:
        if (a->unit >= 0)
            for (int k = 0; k < g->unit_count; k++)
                if (g->units[k].used && g->units[k].owner == g->player && hex_distance_i(g->units[k].at, g->units[a->unit].at, g->world.width) <= 3) a->picked[k] = 1;
        break;
    case A_TRAIN:
    case A_SEND:
    case A_HALT:
    case A_RAZE:
    case A_DISBAND:
    case A_COMMANDER:
    case A_DECLARE:
    case A_PEACE:
    case A_LEAVE_FEDERATION:
    case A_REJOIN:
    case A_OFFER:
    case A_OFFER_MATCH:
    case A_END_DEAL:
    case A_APPOINT:
    case A_DISMISS:
    case A_SCHEME:
    case A_CLAN_ACT: {
        push_undo(a);
        const char *e = NULL;
        switch (action) {
        case A_TRAIN: e = do_train(g, i, arg, g->player); break;
        case A_SEND: {
            static int list[UNIT_MAX];
            int n = 0;
            for (int k = 0; k < g->unit_count; k++)
                if (a->picked[k] && g->units[k].used && g->units[k].owner == g->player) list[n++] = k;
            a->aim = -1;
            if (n == 1) e = do_order(g, list[0], arg);
            else if (n && !do_order_group(g, list, n, arg)) e = can_order(g, list[0], arg);
            break;
        }
        case A_HALT:
            for (int k = 0; k < g->unit_count; k++)
                if (a->picked[k] && g->units[k].used && g->units[k].owner == g->player) do_halt(g, k);
            break;
        case A_RAZE:
            for (int k = 0; k < g->unit_count; k++)
                if (a->picked[k] && g->units[k].used && g->units[k].owner == g->player) do_raze(g, k);
            break;
        case A_DISBAND:
            for (int k = 0; k < g->unit_count; k++)
                if (a->picked[k] && g->units[k].used && g->units[k].owner == g->player) do_disband_unit(g, k);
            app_command(a, -1);
            break;
        case A_COMMANDER: e = a->unit >= 0 ? do_appoint(g, arg, (Post){POST_COMMANDER, (int16_t)a->unit}) : "No unit under command"; break;
        case A_DECLARE: e = do_declare_war(g, arg); break;
        case A_PEACE: e = do_make_peace(g, arg / 4, arg % 4); break;
        case A_LEAVE_FEDERATION: e = do_leave_federation(g); break;
        case A_REJOIN: e = do_ask_rejoin(g); break;
        case A_OFFER: e = arg % 16 < OFFER_COUNT ? do_offer(g, arg / 16, &OFFERS[arg % 16].offer) : "No such offer"; break;
        case A_OFFER_MATCH: {
            Offer o = {.kind = OFFER_MARRIAGE, .who = (int16_t)(arg / 1000 % 1000), .spouse = (int16_t)(arg % 1000)};
            e = do_offer(g, arg / 1000000, &o);
            break;
        }
        case A_END_DEAL: e = do_cancel_deal(g, arg); break;
        case A_APPOINT: e = a->post_for >= 0 ? do_appoint(g, a->post_for, (Post){(uint8_t)(arg / 65536), (int16_t)(arg % 65536)}) : "No one to appoint"; break;
        case A_DISMISS: e = do_dismiss(g, arg); break;
        case A_SCHEME: e = do_scheme(g, arg % 16, arg / 16); break;
        case A_CLAN_ACT: {
            int c = arg / 16;
            switch (arg % 16) {
            case CA_GIFT: e = do_clan_gift(g, c); break;
            case CA_TRADE: e = do_clan_trade(g, c, true); break;
            case CA_STOP_TRADE: e = do_clan_trade(g, c, false); break;
            case CA_HIRE: e = do_hire(g, c, 1); break;
            case CA_LET_GO: e = do_hire(g, c, -1); break;
            case CA_ALLY: e = do_ally(g, c); break;
            case CA_PROTECT: e = do_protect(g, c, true); break;
            case CA_UNPROTECT: e = do_protect(g, c, false); break;
            case CA_DISPLACE:
                e = do_displace(g, c);
                if (!e) a->clan = -1;
                break;
            default: e = "No such dealing";
            }
            break;
        }
        }
        if (!e && action == A_APPOINT) a->post_for = -1;
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
            break;
        }
        a->toast[0] = 0;
        /* A declaration may bring a council card; show it. A clan's dealings bring none. */
        if (g->event_count && action != A_CLAN_ACT) a->show_events = true;
        app_refresh(a);
        app_save(a);
        break;
    }
    case A_PROPOSE: {
        push_undo(a);
        const char *e = do_propose(g, arg / 4, arg % 4);
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
            break;
        }
        a->toast[0] = 0;
        app_refresh(a);
        app_save(a);
        break;
    }
    case A_MATCH: {
        push_undo(a);
        const char *e = do_seek_match(g, arg);
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
            break;
        }
        a->person = -1;
        a->show_events = true;
        a->toast[0] = 0;
        app_refresh(a);
        app_save(a);
        break;
    }
    case A_UNDO:
        if (a->undo_count) {
            memcpy(g, a->undo[--a->undo_count], sizeof *g);
            a->toast[0] = 0;
            app_refresh(a);
            app_save(a);
        }
        break;
    case A_CLOSE_SHEET:
        a->selected = -1;
        break;
    case A_BUILD: {
        push_undo(a);
        const char *e = do_build(g, i, arg, g->player);
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
        } else {
            a->toast[0] = 0;
            app_refresh(a);
            app_save(a);
        }
        break;
    }
    case A_ROAD: move(a, do_build_road, i); break;
    case A_UPGRADE_ROAD: move(a, do_upgrade_road, i); break;
    case A_UPGRADE: move(a, do_upgrade, i); break;
    case A_PAUSE: move(a, pause_move, i); break;
    case A_RESUME: move(a, resume_move, i); break;
    case A_DEMOLISH: move(a, do_demolish, i); break;
    case A_SURVEY: {
        /* Say what the survey found among the hexes it newly charted. */
        static uint8_t knew[MAP_MAX_TILES];
        int n = world_size(&g->world);
        for (int k = 0; k < n; k++) knew[k] = knows(g, k, g->player);
        move(a, do_survey, i);
        if (a->toast[0]) break;
        int charted = 0, rich = 0, poor = 0, finds = 0;
        char found[96] = "";
        for (int k = 0; k < n; k++) {
            if (knew[k] || !knows(g, k, g->player)) continue;
            const Tile *t = &g->world.tiles[k];
            charted++;
            if (t->terrain != TERRAIN_FOREST) rich += t->rich == RICH_RICH, poor += t->rich == RICH_POOR;
            if (t->rare && finds++ < 2) snprintf(found + strlen(found), sizeof found - strlen(found), "%s%s", found[0] ? " and " : "", RARES[t->rare].name);
        }
        snprintf(a->toast, sizeof a->toast, "Surveyed %d hexes: %d rich, %d poor%s%s.", charted, rich, poor, finds ? ", and found " : ", nothing rare", found);
        break;
    }
    case A_CLAIM: move(a, do_claim, i); break;
    case A_SALVAGE: {
        int before = player(g)->salvaged;
        move(a, do_salvage, i);
        if (player(g)->salvaged > before) {
            snprintf(a->toast, sizeof a->toast, "Salvage crews stripped the wreck: %d credits and %d machine parts. %s", SALVAGE_CREDITS - SALVAGE_COST,
                     SALVAGE_PARTS, WRECK_LORE[(player(g)->salvaged - 1) % WRECK_LORE_COUNT]);
        }
        break;
    }
    case A_REPORT_CLOSE:
        a->show_report = false;
        a->show_events = g->event_count > 0;
        break;
    case A_REPORT_OPEN:
        a->show_report = true;
        a->show_menu = false;
        break;
    case A_GOTO:
        a->tab = TAB_WORLD;
        a->person = a->house = a->clan = -1;
        a->show_weave = false;
        app_command(a, -1);
        a->selected = arg;
        app_focus(a, arg);
        break;
    case A_MARKET_OPEN: a->market_open = a->market_open == arg ? -1 : arg; break;
    case A_ORDER: order_step(a, arg); break;
    case A_TRADE: {
        push_undo(a);
        const char *e = do_trade(g, arg >> 16, arg & 0x7fff, (arg >> 15) & 1);
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
            break;
        }
        app_refresh(a);
        app_save(a);
        break;
    }
    case A_MENU: a->show_menu = !a->show_menu; break;
    case A_MENU_CLOSE: a->show_menu = false; break;
    case A_NEW_GAME:
        app_new_game(a, app_fresh_seed());
        app_save(a);
        break;
    case A_TOAST_CLOSE: a->toast[0] = 0; break;
    case A_CONTRACT: {
        int id = arg / 4, act = arg % 4;
        if (act == CT_CANCEL_ASK) {
            a->cancel_ask = a->cancel_ask == id ? -1 : id;
            break;
        }
        push_undo(a);
        const char *e = act == CT_ACCEPT ? accept_offer(g, id) : act == CT_DECLINE ? decline_offer(g, id) : cancel_contract(g, id);
        a->cancel_ask = -1;
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
            break;
        }
        app_refresh(a);
        app_save(a);
        break;
    }
    case A_REROLL:
        app_new_game(a, app_fresh_seed());
        a->opening = OPENING_SETUP;
        app_save(a);
        break;
    case A_SIDE:
        if (arg == 1) {
            app_new_campaign(a, g->world.seed, CAMPAIGN_WEAVE);
            a->opening = OPENING_WEAVE_INTRO;
        } else a->opening = OPENING_SETUP;
        app_save(a);
        break;
    case A_GROW:
    case A_ORGAN:
    case A_OVERGROW:
    case A_STORM:
    case A_WHISPER:
    case A_PACT: {
        if (!weave_campaign(g)) break;
        push_undo(a);
        bool won = false;
        const char *e = action == A_GROW      ? (i >= 0 ? do_grow(g, i) : "No hex")
                        : action == A_ORGAN   ? (i >= 0 ? do_grow_organ(g, i, arg) : "No hex")
                        : action == A_OVERGROW ? (i >= 0 ? do_overgrow(g, i, &won) : "No hex")
                        : action == A_STORM   ? do_storm(g, arg)
                        : action == A_WHISPER ? do_whisper(g, arg)
                                              : do_offer_pact(g, arg);
        if (e) {
            a->undo_count--;
            snprintf(a->toast, sizeof a->toast, "%s", e);
            break;
        }
        a->toast[0] = 0;
        if (action == A_OVERGROW) {
            /* The creatures' luck shows how they fared: it can't be taken back. */
            a->undo_count = 0;
            memcpy(a->turn_start, g, sizeof *g);
            if (!won) snprintf(a->toast, sizeof a->toast, "The house beat back your creatures.");
            if (g->world.tiles[i].owner == NO_OWNER) a->selected = i;
        }
        app_refresh(a);
        app_save(a);
        break;
    }
    case A_SETUP_BEGIN: a->opening = OPENING_INTRO; break;
    case A_SOUND:
        feel_settings.sound = !feel_settings.sound;
        app_save_settings();
        if (feel_settings.sound) sfx_play(SND_CHOOSE, 0);
        break;
    case A_VIBRATION:
        feel_settings.vibration = !feel_settings.vibration;
        app_save_settings();
        if (feel_settings.vibration) sfx_vibrate((const int[]){20}, 1);
        break;
    case A_INTRO_CLOSE: a->opening = OPENING_NONE; break;
    case A_LINK: SDL_OpenURL(arg ? "https://github.com/JohanBaskovec/inheritors/releases/tag/android-latest" : "classic/"); break;
    default: break;
    }
}

void app_refresh(App *a) {
    Game *g = a->game;
    if (weave_campaign(g)) {
        /* The Weave sees everything; what broke away from it is dim. */
        for (int i = 0; i < world_size(&g->world); i++) a->visible[i] = !g->play.wild[i];
        memset(a->fc, 0, sizeof *a->fc);
        return;
    }
    forecast(g, a->fc, a->scratch);
    fog_visible(g, g->player, a->visible);
    /* Units under command that fell are let go; the way each of yours is going. */
    if (a->unit >= 0 && (a->unit >= g->unit_count || !g->units[a->unit].used || g->units[a->unit].owner != g->player)) {
        int keep = -1;
        for (int k = 0; k < g->unit_count && keep < 0; k++)
            if (a->picked[k] && g->units[k].used && g->units[k].owner == g->player) keep = k;
        a->unit = keep;
    }
    for (int k = 0; k < UNIT_MAX; k++)
        if (a->picked[k] && (k >= g->unit_count || !g->units[k].used || g->units[k].owner != g->player)) a->picked[k] = 0;
    if (a->aim >= 0) {
        int v = unit_at(g, a->aim);
        if (a->unit < 0 || v < 0 || !(enemies_of(g, g->player) >> g->units[v].owner & 1)) a->aim = -1;
    }
    for (int k = 0; k < UNIT_MAX; k++) {
        a->routes->len[k] = 0;
        if (k >= g->unit_count || !g->units[k].used || g->units[k].owner != g->player || g->units[k].to < 0) continue;
        int n = unit_route(g, k, g->units[k].to, a->routes->path[k], ROUTE_MAX);
        a->routes->len[k] = (int16_t)(n < 0 ? 0 : n < ROUTE_MAX ? n : ROUTE_MAX);
    }
}

void app_command(App *a, int unit) {
    memset(a->picked, 0, sizeof a->picked);
    a->unit = -1, a->aim = -1;
    const Game *g = a->game;
    if (unit < 0 || unit >= g->unit_count || !g->units[unit].used || g->units[unit].owner != g->player) return;
    a->unit = unit;
    a->picked[unit] = 1;
}

bool app_map_tap(App *a, int tile) {
    Game *g = a->game;
    if (tile < 0 || weave_campaign(g) || g->over) return false;
    int u = unit_at(g, tile);
    bool mine = u >= 0 && g->units[u].owner == g->player;
    if (a->unit >= 0) {
        /* Tapping one under command lets go, and shows its hex. */
        if (mine && a->picked[u]) {
            app_command(a, -1);
            return false;
        }
        /* Another of yours: command it instead. */
        if (mine) {
            app_command(a, u);
            sfx_play(SND_TAP, 0);
            return true;
        }
        /* An enemy unit: the odds first; a second tap, or Attack, sends them. */
        if (u >= 0 && !mine && a->visible[tile] && (enemies_of(g, g->player) >> g->units[u].owner & 1) && a->aim != tile) {
            a->aim = tile;
            sfx_play(SND_TAP, 0);
            return true;
        }
        app_press(a, A_SEND, tile);
        if (!a->toast[0]) sfx_play(SND_TAP, 0);
        return true;
    }
    if (!mine) return false;
    app_command(a, u);
    a->selected = -1;
    a->tab = TAB_WORLD;
    a->show_report = a->show_menu = false;
    sfx_play(SND_TAP, 0);
    return true;
}
