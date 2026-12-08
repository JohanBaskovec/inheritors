/* How a move feels (src/ui/feedback.ts in the TypeScript game): the game
 * before and after it are compared, and what changed is made heard and seen.
 * The simulation stays silent; this only reads what changed. */
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "sfx.h"
#include "theme.h"

#define MAX_SOUNDS 2
#define MAX_BURSTS 8

typedef struct {
    SoundId sounds[8];
    int nsounds;
    int burst_at[MAX_BURSTS], burst_kind[MAX_BURSTS], nbursts;
    bool heavy, light;
} Cues;

static void sound(Cues *c, SoundId id) {
    for (int k = 0; k < c->nsounds; k++)
        if (c->sounds[k] == id) return;
    if (c->nsounds < 8) c->sounds[c->nsounds++] = id;
}

static void burst(Cues *c, int index, int kind) {
    if (c->nbursts < MAX_BURSTS) c->burst_at[c->nbursts] = index, c->burst_kind[c->nbursts++] = kind;
}

void app_float(App *a, int index, const char *text, uint32_t color) {
    if (index < 0) return;
    if (a->float_count == 8) memmove(a->floats, a->floats + 1, sizeof a->floats[0] * 7), a->float_count--;
    typeof(a->floats[0]) *f = &a->floats[a->float_count++];
    f->index = index;
    f->start = SDL_GetTicks();
    f->color = color;
    snprintf(f->text, sizeof f->text, "%s", text);
}

static int army_size(const Game *g) { return player_c(g)->army.troops + player_c(g)->army.drones; }

static int wars_on(const Game *g) {
    int n = 0;
    for (int w = 0; w < WAR_MAX; w++) n += g->wars[w].on;
    return n;
}

void app_feel(App *a, const Game *prev, int action, int arg) {
    const Game *next = a->game;
    Cues c = {0};
    int me = next->player;
    /* The map: what was built, razed, grown or cut, where you can see it. */
    for (int i = 0; i < world_size(&next->world); i++) {
        const Tile *x = &prev->world.tiles[i], *y = &next->world.tiles[i];
        if (!a->visible[i]) continue;
        int had = c.nbursts;
        if (x->building != y->building) {
            if (y->building && is_organ(y->building)) {
                sound(&c, SND_ORGAN), burst(&c, i, FX_ORGAN), c.light = true;
            } else if (y->building && !x->building) {
                sound(&c, SND_BUILD), burst(&c, i, FX_BUILD), c.light = true;
            } else if (!y->building) {
                bool overgrown = x->owner != NO_OWNER && y->terrain == TERRAIN_FOREST && x->terrain != TERRAIN_FOREST;
                sound(&c, overgrown ? SND_OVERGROW : SND_DEMOLISH), burst(&c, i, overgrown ? FX_OVERGROW : FX_DEMOLISH), c.heavy = true;
            } else {
                sound(&c, SND_BUILD), burst(&c, i, FX_BUILD);
            }
        } else if (x->paused != y->paused) {
            sound(&c, SND_CHOOSE), burst(&c, i, FX_PULSE);
        } else if (x->tier != y->tier) {
            sound(&c, SND_UPGRADE), burst(&c, i, FX_UPGRADE), c.light = true;
        } else if (!x->job && y->job) {
            /* Work begun that shows nothing yet: an upgrade, felling or burning. */
            sound(&c, y->job == JOB_BURN ? SND_BURN : SND_CHOOSE), burst(&c, i, FX_PULSE);
        }
        if (c.nbursts > had) continue;
        if (x->terrain != y->terrain) {
            if (x->terrain == TERRAIN_FOREST) {
                bool burned = action == A_CLEAR && arg == 1;
                sound(&c, burned ? SND_BURN : SND_CHOP), burst(&c, i, burned ? FX_BURN : FX_CLEAR);
                if (burned) c.heavy = true;
                else c.light = true;
            } else if (y->terrain == TERRAIN_FOREST) {
                if (x->owner != NO_OWNER && x->owner != y->owner) sound(&c, SND_OVERGROW), burst(&c, i, FX_OVERGROW), c.heavy = true;
                else sound(&c, SND_GROW), burst(&c, i, FX_GROW), c.light = true;
            }
        } else if (x->road != y->road && y->road) {
            sound(&c, SND_ROAD), burst(&c, i, FX_ROAD);
        } else if (x->owner == NO_OWNER && y->owner == me && !y->building && !y->road) {
            sound(&c, SND_CHOOSE), burst(&c, i, FX_PULSE);
        } else if (x->owner != y->owner && y->owner != NO_OWNER && x->building && x->building == y->building) {
            burst(&c, i, FX_CAPTURE);
        }
    }
    /* The family. */
    for (int k = 0; k < next->people_count; k++) {
        const Person *p = &next->people[k];
        if (p->household != me) continue;
        if (k >= prev->people_count) {
            if (alive(p)) sound(&c, SND_BIRTH);
            continue;
        }
        const Person *was = &prev->people[k];
        if (alive(was) && !alive(p) && was->household == me) sound(&c, SND_DEATH), c.heavy = true;
        else if (!is_robot(was) && is_robot(p)) sound(&c, SND_ROBOT), c.heavy = true;
    }
    /* Politics and war. */
    if (memcmp(prev->laws, next->laws, sizeof next->laws) || (prev->proposal_law < 0 && next->proposal_law >= 0)) sound(&c, SND_GAVEL);
    if (wars_on(next) > wars_on(prev)) sound(&c, SND_WAR), c.heavy = true;
    else if (wars_on(next) < wars_on(prev)) sound(&c, SND_PEACE);
    if (army_size(next) > army_size(prev)) sound(&c, SND_RECRUIT), c.light = true;
    /* Playing the Weave: spores against the newcomers. */
    if (weave_campaign(next))
        for (int f = 0; f < next->faction_count; f++) {
            int seat = next->factions[f].capital;
            if (!prev->play.pact[f] && next->play.pact[f]) sound(&c, SND_PEACE), burst(&c, seat, FX_PULSE);
            else if (next->play.fear[f] > prev->play.fear[f] && action == A_STORM) sound(&c, SND_STORM), burst(&c, seat, FX_PULSE), c.light = true;
            else if (next->play.trust[f] > prev->play.trust[f]) sound(&c, SND_WHISPER), burst(&c, seat, FX_PULSE);
            else if (next->play.fear[f] > prev->play.fear[f] && action == A_OVERGROW) c.heavy = true;
            else if (next->play.trust[f] < prev->play.trust[f] && action == A_OVERGROW) sound(&c, SND_WAR), c.heavy = true;
        }
    /* The mystery: a chapter opened or an ending chosen on its card. */
    if (next->mystery.chapter > prev->mystery.chapter || next->mystery.ending != prev->mystery.ending) sound(&c, SND_HEARTBEAT), c.heavy |= next->mystery.ending != prev->mystery.ending;
    /* The clans. */
    for (int k = 0; k < next->clan_count && k < prev->clan_count; k++) {
        const Clan *x = &prev->clans[k], *y = &next->clans[k];
        if (!x->used) continue;
        if (!x->gone && y->gone) {
            sound(&c, SND_DEMOLISH), burst(&c, y->village, FX_DEMOLISH), c.heavy = true;
        } else if (!x->allied && y->allied) {
            sound(&c, SND_PEACE), burst(&c, y->village, FX_PULSE);
        } else if ((int)y->opinion[me] > (int)x->opinion[me]) {
            burst(&c, y->village, FX_PULSE);
            char t[16];
            snprintf(t, sizeof t, "+%d", (int)y->opinion[me] - (int)x->opinion[me]);
            app_float(a, y->village, t, 0xf29bd0);
        }
    }
    /* Money spent or earned, shown where you were looking. */
    int spent = player_c(next)->credits - player_c(prev)->credits;
    int where = c.nbursts ? c.burst_at[0] : a->selected;
    if (spent && where >= 0) {
        /* Credits, or the Weave's biomass. */
        char t[24];
        bool weave = weave_campaign(next);
        snprintf(t, sizeof t, "%s%d%s", spent > 0 ? "+" : "\xe2\x88\x92", spent > 0 ? spent : -spent, weave ? "" : "\xc2\xa2");
        app_float(a, where, t, spent > 0 ? (weave ? COLOR_TEAL : COLOR_AMBER) : 0xff8a7a);
    }
    if (spent > 0 && !c.nsounds) sound(&c, SND_COINS);
    if (!c.nsounds && (spent || player_c(next)->influence != player_c(prev)->influence)) sound(&c, SND_CHOOSE);

    for (int k = 0; k < c.nsounds && k < MAX_SOUNDS; k++) sfx_play(c.sounds[k], k * 0.14f);
    for (int k = 0; k < c.nbursts; k++) mapview_burst(&a->map, c.burst_at[k], c.burst_kind[k], 0);
    if (c.heavy) {
        mapview_shake(&a->map, true);
        sfx_vibrate((const int[]){30, 40, 30}, 3);
    } else if (c.light) {
        sfx_vibrate((const int[]){15}, 1);
    }
}

/* Work that finished today: where you can see it, the sound of the job done. */
void app_work_felt(App *a, const int *where, const uint8_t *jobs, int n, int army_before) {
    Cues c = {0};
    const Game *g = a->game;
    for (int k = 0; k < n; k++) {
        int i = where[k];
        if (g->world.tiles[i].job) continue;
        switch (jobs[k]) {
        case JOB_BUILD: sound(&c, SND_BUILD), burst(&c, i, FX_BUILD), c.light = true; break;
        case JOB_UPGRADE: sound(&c, SND_UPGRADE), burst(&c, i, FX_UPGRADE), c.light = true; break;
        case JOB_ROAD:
        case JOB_RAIL: sound(&c, SND_ROAD), burst(&c, i, FX_ROAD); break;
        case JOB_CLEAR: sound(&c, SND_CHOP), burst(&c, i, FX_CLEAR); break;
        case JOB_BURN: sound(&c, SND_BURN), burst(&c, i, FX_BURN); break;
        default: break;
        }
        if (g->world.tiles[i].owner == g->player) app_float(a, i, "Done", COLOR_AMBER);
    }
    if (army_size(g) > army_before) sound(&c, SND_RECRUIT), c.light = true;
    for (int k = 0; k < c.nsounds && k < MAX_SOUNDS; k++) sfx_play(c.sounds[k], k * 0.14f);
    for (int k = 0; k < c.nbursts; k++) mapview_burst(&a->map, c.burst_at[k], c.burst_kind[k], 0);
    if (c.light) sfx_vibrate((const int[]){15}, 1);
}

void app_turn_felt(App *a, const Game *prev) {
    const Game *g = a->game;
    mapview_flash(&a->map);
    if (g->over && !prev->over) {
        sfx_play(SND_GAMEOVER, 0);
        mapview_shake(&a->map, true);
        sfx_vibrate((const int[]){60, 60, 120}, 3);
    } else if (g->play.goal_turn >= 0 && prev->play.goal_turn < 0) {
        sfx_play(SND_GOAL, 0);
        sfx_vibrate((const int[]){20, 40, 20, 40, 60}, 5);
    } else if (weave_campaign(g)) {
        /* The Weave thinks in years: a slow beat. */
        sfx_play(SND_HEARTBEAT, 0);
        sfx_vibrate((const int[]){20}, 1);
        if (g->play.threat_house >= 0 && prev->play.threat_house < 0) sfx_play(SND_WAR, 0.8f);
        return;
    } else {
        sfx_play(SND_TURN, 0);
        sfx_vibrate((const int[]){20}, 1);
    }
    for (int k = 0; k < g->people_count && k < prev->people_count; k++)
        if (g->people[k].household == g->player && alive(&prev->people[k]) && !alive(&g->people[k])) {
            sfx_play(SND_DEATH, 0.5f);
            break;
        }
    /* The Weave's turn: a storm over your land, whispers in the night, a new chapter of the mystery. */
    for (int k = 0; k < g->report.weave_count; k++) {
        const char *line = g->report.weave[k];
        if (strncmp(line, "A spore storm rolled out of the forest over your land", 53) == 0) {
            sfx_play(SND_STORM, 0.3f);
            mapview_shake(&a->map, false);
        } else if (strncmp(line, "The forest whispers", 19) == 0) sfx_play(SND_WHISPER, 0.4f);
    }
    if (g->mystery.chapter > prev->mystery.chapter || g->mystery.ending != prev->mystery.ending) sfx_play(SND_HEARTBEAT, 0.6f);
}
