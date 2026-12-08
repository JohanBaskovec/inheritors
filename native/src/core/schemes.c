/* Schemes against other houses (src/sim/schemes.ts and src/data/schemes.ts in
 * the TypeScript game). Odds rise with the head's skill (intrigue, diplomacy
 * for gifts) and a spy at the target's court, and fall against a cunning or
 * paranoid head or one with a minister of intelligence. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "util.h"

const SchemeDef SCHEMES[SCHEME_COUNT] = {
    [SCHEME_GIFTS] = {"Send gifts", "Fine alloy, rare seeds and flattering letters. Opinion +10.", 100, 0, 100, 0, SK_DIPLOMACY, 0, 0, false},
    [SCHEME_RUMOURS] = {"Spread rumours", "A scandal costs them a council seat for a year.", 0, 8, 60, 25, SK_INTRIGUE, 15, 0, false},
    [SCHEME_SABOTAGE] = {"Sabotage their works", "Wrecked machines cost them 400 credits and a quarter of their troops.", 100, 12, 55, 35, SK_INTRIGUE, 25, 3, true},
    [SCHEME_ACCIDENT] = {"Arrange an accident", "Their head of house dies. The heir takes over.", 300, 25, 30, 50, SK_INTRIGUE, 50, 10, true},
};

static int clamp_chance(double n) { return imax(SCHEME_MIN_CHANCE, imin(SCHEME_MAX_CHANCE, (int)js_round(n))); }

static double roll(Game *g) { return js_round(game_rand(g) * 1000) / 1000; }

SchemeOdds scheme_odds(const Game *g, int scheme, int f) {
    const SchemeDef *s = &SCHEMES[scheme];
    if (s->success >= 100) return (SchemeOdds){100, 0, 0};
    HouseEffects fx;
    house_effects(g, g->player, &fx);
    int skill = fx.skills[s->skill];
    const Person *target = head_of(g, f);
    double cunning = target && alive(target) ? temper_cunning(target) : 0;
    double success = s->success + skill * SCHEME_PER_SKILL - cunning * SCHEME_CUNNING_TARGET + spy_scheme_bonus(g, g->player, f);
    if (target && alive(target) && has_trait(target, TR_PARANOID)) success -= SCHEME_PARANOID_TARGET;
    int discovery = s->discovery - skill * SCHEME_DISCOVERY_PER_SKILL;
    return (SchemeOdds){clamp_chance(success), clamp_chance(discovery), clamp_chance(discovery + SCHEME_DISCOVERY_ON_FAILURE)};
}

const char *can_scheme(const Game *g, int scheme, int f) {
    static char why[80];
    if (scheme < 0 || scheme >= SCHEME_COUNT || f < 0 || f >= g->faction_count || f == g->player || !g->factions[f].used || g->factions[f].gone)
        return "No such scheme";
    if (g->schemed[f] == g->turn + 1) return "Already plotting against them this quarter";
    for (int k = 0; k < g->event_count; k++)
        if (g->events[k].def == EV_SCHEME) return "Another plan is waiting for your word";
    if (g->event_count >= EVENT_QUEUE) return "Too many matters are waiting";
    const SchemeDef *s = &SCHEMES[scheme];
    if (player_c(g)->credits < s->credits) {
        snprintf(why, sizeof why, "Costs %d credits, you have %d", s->credits, player_c(g)->credits);
        return why;
    }
    if (player_c(g)->influence < s->influence) {
        snprintf(why, sizeof why, "Needs %d influence, you have %d", s->influence, player_c(g)->influence);
        return why;
    }
    return NULL;
}

static void add(Choice *c, Effect x) {
    if (c->effect_count < CHOICE_EFFECTS) c->effects[c->effect_count++] = x;
}

const char *do_scheme(Game *g, int scheme, int f) {
    const char *why = can_scheme(g, scheme, f);
    if (why) return why;
    const SchemeDef *s = &SCHEMES[scheme];
    SchemeOdds odds = scheme_odds(g, scheme, f);
    g->schemed[f] = (int16_t)(g->turn + 1);
    PendingEvent *e = queue_event(g, EV_SCHEME, f);
    if (!e) return "Too many matters are waiting";
    /* The card goes to the front: it is your own plan, answered now. */
    if (g->event_count > 1) {
        PendingEvent mine = *e;
        memmove(g->events + 1, g->events, sizeof(PendingEvent) * (g->event_count - 1));
        g->events[0] = mine;
        e = &g->events[0];
    }
    const char *house = g->factions[f].name;
    snprintf(e->title, sizeof e->title, "%s", s->name);
    snprintf(e->text, sizeof e->text, "%s Target: %s.", s->description, house);
    Choice *go = &e->choices[e->choice_count++];
    snprintf(go->label, sizeof go->label, "%s", odds.success >= 100 ? "Send them" : "Go ahead");
    if (s->credits) add(go, (Effect){.kind = EF_CREDITS, .amount = -s->credits});
    if (s->influence) add(go, (Effect){.kind = EF_INFLUENCE, .amount = -s->influence});
    uint8_t works = odds.success >= 100 ? BRANCH_ALWAYS : BRANCH_SUCCESS;
    switch (scheme) {
    case SCHEME_GIFTS: add(go, (Effect){.kind = EF_OPINION, .branch = works, .who = (int16_t)f, .amount = SCHEME_GIFT_OPINION}); break;
    case SCHEME_RUMOURS: add(go, (Effect){.kind = EF_RIVAL, .branch = works, .who = (int16_t)f, .what = RIVAL_SCANDAL, .amount = RUMOUR_SEASONS}); break;
    case SCHEME_SABOTAGE:
        add(go, (Effect){.kind = EF_RIVAL, .branch = works, .who = (int16_t)f, .what = RIVAL_WEALTH, .amount = -SABOTAGE_WEALTH});
        add(go, (Effect){.kind = EF_RIVAL, .branch = works, .who = (int16_t)f, .what = RIVAL_TROOPS, .amount = SABOTAGE_TROOPS});
        break;
    default: add(go, (Effect){.kind = EF_RIVAL, .branch = works, .who = (int16_t)f, .what = RIVAL_KILL_HEAD}); break;
    }
    if (odds.success < 100) {
        go->percent = odds.success;
        go->roll = roll(g);
        go->exposed[0] = odds.discovery;
        go->exposed[1] = odds.discovery_on_failure;
        go->roll2 = roll(g);
        add(go, (Effect){.kind = EF_EXPOSED, .branch = BRANCH_EXPOSED, .who = (int16_t)f, .what = (int16_t)scheme});
        snprintf(go->success, sizeof go->success, "it works");
        snprintf(go->failure, sizeof go->failure, "it fails");
        char others[32] = "";
        if (s->exposed_others) snprintf(others, sizeof others, ", others " "\xe2\x88\x92" "%d", s->exposed_others);
        snprintf(go->note, sizeof go->note, "Found out: %d%% if it works, %d%% if not (%s opinion " "\xe2\x88\x92" "%d%s%s)", odds.discovery, odds.discovery_on_failure,
                 house, s->exposed_opinion, others, s->exposed_claim ? ", and they gain a claim on you" : "");
    }
    Choice *off = &e->choices[e->choice_count++];
    snprintf(off->label, sizeof off->label, "Call it off");
    snprintf(off->note, sizeof off->note, "Nothing happens");
    return NULL;
}
