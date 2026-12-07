/* What the player sees and taps: the top bar, the hex panel, the Industry
 * and Market tabs and the season report. Laid out with Clay every frame
 * from the game as it stands. */
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "hex.h"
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
          .layout = {.sizing = {.height = CLAY_SIZING_FIT(40 * s, 400 * s)},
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

static void top_bar(App *a, int top) {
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
                chip(ui, ui_str(ui, "%s, year %d", season_name(g->turn), year_of(g->turn)), FONT_TITLE, COLOR_AMBER);
                chip(ui, a->width < 560 * ui->scale ? ui_str(ui, "%s", g->world.planet) : ui_str(ui, "%s" DOT "native preview", g->world.planet), FONT_SMALL,
                     COLOR_MUTED);
            }
            button(a, CLAY_STRING("Menu"), A_MENU, 0, true, BTN_QUIET);
            button(a, CLAY_STRING("Undo"), A_UNDO, 0, a->undo_count > 0, BTN_NORMAL);
            button(a, CLAY_STRING("End turn"), A_END_TURN, 0, true, BTN_PRIMARY);
        }
        int homes = housing(g, g->player);
        int food = fc->stock_now[RES_FOOD], food_net = fc->net[RES_FOOD];
        int power = 0;
        for (int k = 0; k < fc->p.net_count; k++) power += fc->p.nets[k].power;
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
    static const char *NAMES[TAB_COUNT] = {"World", "Industry", "Market"};
    Clay_ElementId id = CLAY_ID("Nav");
    ui_add_panel(ui, id);
    CLAY({.id = id,
          .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}, .padding = {ui_px(ui, 6), ui_px(ui, 6), ui_px(ui, 4), (uint16_t)(bottom + ui_px(ui, 4))}},
          .backgroundColor = cc(COLOR_PANEL, 0.97f),
          .border = {.color = cc(COLOR_PANEL_EDGE, 1), .width = {0, 0, 1, 0, 0}}}) {
        for (int t = 0; t < TAB_COUNT; t++) {
            Clay_ElementId bid = ui_add_button(ui, A_TAB, t, true);
            bool on = a->tab == t && !a->show_report;
            CLAY({.id = bid,
                  .layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(ui_px(ui, 48))},
                             .childAlignment = {.x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER}},
                  .backgroundColor = cc(COLOR_BUTTON_HOVER, Clay_PointerOver(bid) ? 0.6f : 0),
                  .cornerRadius = CLAY_CORNER_RADIUS(8 * ui->scale)}) {
                text(ui, ui_str(ui, "%s", NAMES[t]), on ? FONT_BOLD : FONT_BODY, on ? COLOR_AMBER : COLOR_MUTED);
            }
        }
    }
}

/* --- A sheet: a rounded panel that scrolls ------------------------------------------- */

/* How far a scroll container is scrolled, by its id. (Clay_GetScrollOffset
 * goes by layout slot, so a sheet opened where another was would inherit
 * its scroll.) */
static Clay_Vector2 scroll_of(Clay_ElementId id) {
    Clay_ScrollContainerData d = Clay_GetScrollContainerData(id);
    return d.found && d.scrollPosition ? *d.scrollPosition : (Clay_Vector2){0, 0};
}

#define SHEET_BEGIN(a, name, max_h)                                                                                          \
    Clay_ElementId sheet_id__ = CLAY_ID(name);                                                                              \
    ui_add_panel(&(a)->ui, sheet_id__);                                                                                     \
    CLAY({.id = sheet_id__,                                                                                                  \
          .layout = {.sizing = {CLAY_SIZING_GROW(0, 600 * (a)->ui.scale), CLAY_SIZING_FIT(0, (max_h))},                     \
                     .layoutDirection = CLAY_TOP_TO_BOTTOM},                                                                \
          .backgroundColor = cc(COLOR_PANEL, 0.98f),                                                                         \
          .cornerRadius = CLAY_CORNER_RADIUS(14 * (a)->ui.scale),                                                            \
          .border = {.color = cc(COLOR_PANEL_EDGE, 1), .width = {1, 1, 1, 1, 0}},                                            \
          .clip = {.vertical = true, .childOffset = scroll_of(sheet_id__)}})                                                \
    CLAY({.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},                                                               \
                     .layoutDirection = CLAY_TOP_TO_BOTTOM,                                                                 \
                     .padding = CLAY_PADDING_ALL(ui_px(&(a)->ui, 16)),                                                       \
                     .childGap = ui_px(&(a)->ui, 8)}})

/* --- The hex panel ------------------------------------------------------------------- */

static const char *richness_word(int rich) { return rich == RICH_RICH ? "rich ground" : rich == RICH_POOR ? "poor ground" : "normal ground"; }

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
    if (t->owner == g->player) {
        if (p->state[i] == ST_STOPPED && p->stop_of[i] >= 0)
            text(ui, ui_str(ui, "Will stop this season: %s", p->stops[p->stop_of[i]].reason), FONT_BOLD, COLOR_BAD);
        else if (p->state[i] == ST_PAUSED)
            text(ui, CLAY_STRING("Paused: no crew, no inputs, makes nothing"), FONT_BODY, COLOR_MUTED);
        else if (p->state[i] == ST_RUNNING && !def->housing && !(t->building == B_OUTPOST))
            text(ui, CLAY_STRING("Running this season"), FONT_BODY, COLOR_GOOD);
    }
    /* Needs and makes. */
    char needs[160], makes[160];
    int ni = amounts(needs, sizeof needs, rc.inputs, false), no = amounts(makes, sizeof makes, rc.outputs, false);
    buf[0] = 0;
    if (rc.crew) snprintf(buf, sizeof buf, "Crew %d", rc.crew);
    if (ni) snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "%sUses %s per season", buf[0] ? DOT : "", needs);
    if (buf[0]) text(ui, ui_str(ui, "%s", buf), FONT_BODY, COLOR_TEXT);
    if (no) {
        int bonus = 0;
        for (int r = 0; r < RES_COUNT; r++) bonus += rc.bonus[r];
        text(ui, ui_str(ui, "Makes %s per season%s", makes, bonus ? " (with neighbours)" : ""), FONT_BODY, COLOR_TEXT);
    }
    if (def->housing) text(ui, ui_str(ui, "Homes for %d colonists", def->housing), FONT_BODY, COLOR_TEXT);
    if (rc.trade_capacity) text(ui, ui_str(ui, "Trades up to %d goods per season by your market orders", rc.trade_capacity), FONT_BODY, COLOR_TEXT);
    if (rc.pollution) text(ui, ui_str(ui, "Pollution %d per season", rc.pollution), FONT_SMALL, COLOR_MUTED);
    /* Its network. */
    if (t->owner == g->player && p->net_of[i] >= 0) {
        const Net *net = &p->nets[p->net_of[i]];
        int made = net->made[RES_POWER], used = net->used[RES_POWER];
        text(ui, ui_str(ui, "Network power: %d spare (%d made, %d used) per season", net->power, made, used), FONT_SMALL, COLOR_MUTED);
        int stored[RES_COUNT] = {0};
        for (int s = net->first_site; s < net->first_site + net->site_count; s++)
            for (int r = 0; r < RES_COUNT; r++)
                if (RESOURCES[r].storable) stored[r] += g->world.tiles[p->site_first[s]].stock[r];
        /* What is stored now, not after the season. */
        int now[RES_COUNT] = {0};
        for (int j = 0; j < world_size(&g->world); j++)
            if (p->net_of[j] == p->net_of[i])
                for (int r = 0; r < RES_COUNT; r++) now[r] += g->world.tiles[j].stock[r];
        (void)stored;
        if (amounts(buf, sizeof buf, now, true)) text(ui, ui_str(ui, "Stored in this network: %s", buf), FONT_SMALL, COLOR_MUTED);
        if (net->roads) text(ui, ui_str(ui, "Roads carry %d of %d goods this season", net->freight_used, net->capacity), FONT_SMALL, COLOR_MUTED);
    }
    if (t->owner != g->player) return;
    CLAY({.layout = {.childGap = ui_px(ui, 8), .padding = {0, 0, ui_px(ui, 4), 0}}}) {
        int credits, parts;
        if (upgrade_cost(g, i, &credits, &parts)) {
            const char *e = can_upgrade(g, i, g->player);
            button(a, ui_str(ui, "%s: %d cr, %d parts", TIERS[t->tier + 1].name, credits, parts), A_UPGRADE, 0, !e, BTN_NORMAL);
        }
        if (!can_pause(g, i, g->player)) button(a, t->paused ? CLAY_STRING("Resume") : CLAY_STRING("Pause"), t->paused ? A_RESUME : A_PAUSE, 0, true, BTN_NORMAL);
        button(a, ui_str(ui, "Demolish (+%d)", demolish_refund(g, i)), A_DEMOLISH, 0, true, BTN_DANGER);
    }
    if (upgrade_cost(g, i, &(int){0}, &(int){0})) {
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
            int have = spare_near(g, p, i, r);
            bool lack = have < rc.inputs[r];
            short_any |= lack;
            text(ui, ui_str(ui, "Uses %d %s per season (%d available%s)", rc.inputs[r], RESOURCES[r].lower, have, lack ? "!" : ""), FONT_SMALL,
                 lack ? COLOR_BAD : COLOR_MUTED);
        }
        char makes[160];
        if (amounts(makes, sizeof makes, rc.outputs, false)) text(ui, ui_str(ui, "Makes %s per season", makes), FONT_SMALL, COLOR_GOOD);
        if (BUILDINGS[b].housing) text(ui, ui_str(ui, "Homes for %d", BUILDINGS[b].housing), FONT_SMALL, COLOR_GOOD);
        if (short_any && !why) text(ui, CLAY_STRING("Would not run as things stand"), FONT_SMALL, COLOR_BAD);
        if (why && strncmp(why, "Costs", 5) == 0) text(ui, ui_str(ui, "%s", why), FONT_SMALL, COLOR_BAD);
        (void)line;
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
                const char *title = !explored ? "Unexplored" : t->building ? BUILDINGS[t->building].name : TERRAIN[t->terrain].name;
                text(ui, ui_str(ui, "%s", title), FONT_TITLE, COLOR_TEXT);
                if (explored) {
                    const char *ground = known ? richness_word(t->rich) : "not surveyed";
                    bool ground_matters = t->terrain != TERRAIN_FOREST;
                    text(ui, ui_str(ui, "%s%s%s" DOT "hex %d, %d", t->building ? TERRAIN[t->terrain].name : "", t->building && ground_matters ? DOT : "",
                                    ground_matters ? ground : "", c.col, c.row),
                         FONT_SMALL, COLOR_MUTED);
                }
            }
            button(a, CLAY_STRING("Close"), A_CLOSE_SHEET, 0, true, BTN_NORMAL);
        }
        if (!explored) {
            text(ui, CLAY_STRING("Nobody from your house has seen this land. Claim land or build an outpost nearer to it."), FONT_BODY, COLOR_MUTED);
        } else {
            if (!sees) text(ui, CLAY_STRING("Out of sight: this is how it looked when last seen."), FONT_SMALL, COLOR_MUTED);
            if (!t->building) text(ui, ui_str(ui, "%s", TERRAIN[t->terrain].description), FONT_BODY, COLOR_TEXT);
            if (t->rare && known) {
                text(ui, ui_str(ui, "%s: %s", RARES[t->rare].name, RARES[t->rare].description), FONT_BODY, 0x9ff3ff);
            }
            if (t->owner == me) text(ui, CLAY_STRING("Your land"), FONT_SMALL, COLOR_AMBER);
            else if (t->owner != NO_OWNER) text(ui, ui_str(ui, "Held by %s", g->factions[t->owner].name), FONT_SMALL, COLOR_MUTED);
            if (t->building) building_card(a, i);
            if (t->road) {
                divider(ui);
                text(ui, ui_str(ui, "%s" DOT "carries %d goods per season between sites", ROADS[t->road].name, ROADS[t->road].capacity), FONT_BODY,
                     COLOR_TEXT);
                if (t->owner == me) {
                    CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
                        if (ROADS[t->road].upgrades_to) {
                            int to = ROADS[t->road].upgrades_to;
                            button(a, ui_str(ui, "%s: %d cr", ROADS[to].name, ROADS[to].cost), A_UPGRADE_ROAD, 0, !can_upgrade_road(g, i, me), BTN_NORMAL);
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
                    if (can_road) button(a, ui_str(ui, "Road: %d", road_price(g, i, me)), A_ROAD, 0, true, BTN_NORMAL);
                    if (can_sur) button(a, ui_str(ui, "Survey: %d", SURVEY_COST), A_SURVEY, 0, true, BTN_NORMAL);
                    if (wreck) button(a, ui_str(ui, "Salvage: %d", SALVAGE_COST), A_SALVAGE, 0, !can_salvage(g, i, me), BTN_NORMAL);
                }
            }
            if (t->owner != me && t->owner == NO_OWNER) {
                const char *why = can_claim(g, i, me);
                if (why && strcmp(why, "Must touch your land") == 0) text(ui, CLAY_STRING("Too far: land you claim must touch your own."), FONT_SMALL, COLOR_MUTED);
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
        text(ui, CLAY_STRING("This season"), FONT_TITLE, COLOR_TEXT);
        text(ui, CLAY_STRING("What will happen if you end the turn now, before trade."), FONT_SMALL, COLOR_MUTED);
        row2(ui, CLAY_STRING("Workers"), ui_str(ui, "%d of %d at work, %d free", p->employed, p->workers, fc->idle), COLOR_TEXT);
        if (p->striking) text(ui, CLAY_STRING("Your colonists are striking: only three in four will work."), FONT_BODY, COLOR_BAD);
        row2(ui, CLAY_STRING("Food"), ui_str(ui, "%d needed, %d eaten", p->food_needed, p->food_eaten), p->food_eaten < p->food_needed ? COLOR_BAD : COLOR_TEXT);
        row2(ui, CLAY_STRING("Pollution"), ui_str(ui, "%d this season", p->pollution), COLOR_TEXT);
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
            int made = p->produced[r], used = p->consumed[r], stock = fc->stock_now[r], net = r == RES_POWER ? made - used : fc->net[r];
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
            unsigned color = p->state[i] == ST_STOPPED ? COLOR_BAD : p->state[i] == ST_PAUSED ? COLOR_MUTED : COLOR_GOOD;
            const char *state = p->state[i] == ST_STOPPED && p->stop_of[i] >= 0 ? p->stops[p->stop_of[i]].reason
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

static void order_editor(App *a, int r) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const MarketOrder *o = &player(g)->orders[r];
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
        stepper(a, "Most per season", per, r, buy, OF_PER);
        if (!buy) {
            int sold, credits, after, held = a->fc->stock_after[r];
            int units = held - s->stock;
            if (s->per_season && units > s->per_season) units = s->per_season;
            preview_sale(g, g->player, r, units > 0 ? units : 0, s->limit, &sold, &credits, &after);
            text(ui,
                 sold ? ui_str(ui, "Should sell about %d for %d credits (price to %d), if your depots can move them", sold, credits, after)
                      : CLAY_STRING("Nothing to sell at that price this season"),
                 FONT_SMALL, COLOR_MUTED);
        } else if (a->fc->bought[r].amount) {
            text(ui, ui_str(ui, "Should buy %d for %d credits at the start of the season", -a->fc->bought[r].amount, -a->fc->bought[r].credits),
                 FONT_SMALL, COLOR_MUTED);
        }
    }
    bool depot = false;
    for (int i = 0; i < world_size(&g->world) && !depot; i++)
        depot = g->world.tiles[i].owner == g->player && g->world.tiles[i].building == B_DEPOT;
    if (!depot) text(ui, CLAY_STRING("Orders are carried out by trade depots. Build one to trade."), FONT_SMALL, COLOR_BAD);
}

static void market(App *a, float max_h) {
    Ui *ui = &a->ui;
    Game *g = a->game;
    const Market *m = &g->market;
    SHEET_BEGIN(a, "Market", max_h) {
        text(ui, CLAY_STRING("Colony market"), FONT_TITLE, COLOR_TEXT);
        text(ui, CLAY_STRING("Depots buy before anyone works and sell after. Every unit moves the price; prices drift back between seasons."),
             FONT_SMALL, COLOR_MUTED);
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
                text(ui, ui_str(ui, "%s, year %d", season_name(r->turn), year_of(r->turn)), FONT_TITLE, COLOR_AMBER);
                text(ui, CLAY_STRING("How the season went"), FONT_SMALL, COLOR_MUTED);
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
            if (r->sold[k].amount)
                text(ui, ui_str(ui, "Sold %d %s for %d credits.", r->sold[k].amount, RESOURCES[k].lower, r->sold[k].credits), FONT_BODY, COLOR_GOOD);
            if (r->bought[k].amount)
                text(ui, ui_str(ui, "Bought %d %s for %d credits.", -r->bought[k].amount, RESOURCES[k].lower, -r->bought[k].credits), FONT_BODY, COLOR_TEXT);
        }
        if (amounts(buf, sizeof buf, r->wasted, true)) text(ui, ui_str(ui, "Stores full, lost %s.", buf), FONT_BODY, COLOR_BAD);
        for (int k = 0; k < r->stopped_count; k++)
            text(ui, ui_str(ui, "%s stopped: %s.", BUILDINGS[r->stopped[k].building].name, r->stopped[k].reason), FONT_BODY, COLOR_BAD);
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
        if (c->striking) text(ui, CLAY_STRING("Colonists struck this season."), FONT_BODY, COLOR_BAD);
        for (int k = 0; k < r->freight_count; k++)
            text(ui, ui_str(ui, "Roads carried %d of %d goods.", r->freight[k].used, r->freight[k].capacity), FONT_SMALL, COLOR_MUTED);
        divider(ui);
        heading(ui, "Prices next season");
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
        text(ui, ui_str(ui, "Planet %s, seed %u. Your colony is saved after every move.", a->game->world.planet, a->game->world.seed), FONT_SMALL,
             COLOR_MUTED);
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, CLAY_STRING("Reset this season"), A_RESET_TURN, 0, true, BTN_NORMAL);
            if (a->game->has_report) button(a, CLAY_STRING("Last report"), A_REPORT_OPEN, 0, true, BTN_NORMAL);
        }
        CLAY({.layout = {.childGap = ui_px(ui, 8)}}) {
            button(a, CLAY_STRING("New colony"), A_NEW_GAME, 0, true, BTN_DANGER);
            button(a, CLAY_STRING("Close"), A_MENU_CLOSE, 0, true, BTN_NORMAL);
        }
        text(ui, CLAY_STRING("A new colony lands on a new planet; this one is lost."), FONT_SMALL, COLOR_MUTED);
    }
}

/* --- The whole screen --------------------------------------------------------------------- */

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
            if (a->show_menu) menu(a, room);
            else if (a->show_report) report(a, room);
            else if (a->tab == TAB_INDUSTRY) industry(a, room);
            else if (a->tab == TAB_MARKET) market(a, room);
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

void app_press(App *a, int action, int arg) {
    Game *g = a->game;
    int i = a->selected;
    switch (action) {
    case A_TAB:
        a->tab = arg;
        a->show_report = a->show_menu = false;
        break;
    case A_END_TURN:
        end_turn(g);
        a->undo_count = 0;
        memcpy(a->turn_start, g, sizeof *g);
        a->show_report = true;
        a->show_menu = false;
        a->toast[0] = 0;
        app_refresh(a);
        app_save(a);
        break;
    case A_UNDO:
        if (a->undo_count) {
            memcpy(g, a->undo[--a->undo_count], sizeof *g);
            a->toast[0] = 0;
            app_refresh(a);
            app_save(a);
        }
        break;
    case A_RESET_TURN:
        push_undo(a);
        memcpy(g, a->turn_start, sizeof *g);
        a->show_menu = false;
        app_refresh(a);
        app_save(a);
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
    case A_SURVEY: move(a, do_survey, i); break;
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
    case A_REPORT_CLOSE: a->show_report = false; break;
    case A_REPORT_OPEN:
        a->show_report = true;
        a->show_menu = false;
        break;
    case A_GOTO:
        a->tab = TAB_WORLD;
        a->selected = arg;
        app_focus(a, arg);
        break;
    case A_MARKET_OPEN: a->market_open = a->market_open == arg ? -1 : arg; break;
    case A_ORDER: order_step(a, arg); break;
    case A_MENU: a->show_menu = !a->show_menu; break;
    case A_MENU_CLOSE: a->show_menu = false; break;
    case A_NEW_GAME:
        app_new_game(a, app_fresh_seed());
        app_save(a);
        break;
    case A_TOAST_CLOSE: a->toast[0] = 0; break;
    default: break;
    }
}

void app_refresh(App *a) {
    forecast(a->game, a->fc, a->scratch);
    fog_visible(a->game, a->game->player, a->visible);
}
