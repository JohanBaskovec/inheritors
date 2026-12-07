/* The mystery of the Weave (src/sim/mystery.ts in the TypeScript game):
 * chapters that unfold over the campaign, each opening with a card, and the
 * ending they lead to. What the Weave remembers of your house decides what it
 * asks of you. An ending doesn't end the campaign; it changes it. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>

#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

const char *const CHAPTERS[5] = {"Before", "Dreams", "The voice", "The heart", "The choice"};

const struct EndingDef ENDINGS[ENDING_COUNT] = {
    [ENDING_NONE] = {"", ""},
    [ENDING_COVENANT] = {"The covenant", "Your house and the Weave made a covenant. Its forests are open to you; its memory now holds a partner, not a wound."},
    [ENDING_LAST_FIRE] = {"The last fire", "Your house burned the heart of the Weave. The forests are dying, the spores have gone quiet, and the world is yours alone."},
    [ENDING_GREEN_DREAM] = {"The green dream",
                            "Your house breathed with the Weave until there was no line between them. The Touched lead now, and the other houses are afraid."},
};

static const char *say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static const char *say(const char *fmt, ...) {
    static char why[64];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(why, sizeof why, fmt, ap);
    va_end(ap);
    return why;
}

static void news(SeasonReport *rep, const char *line) {
    if (rep && rep->weave_count < REPORT_NEWS) snprintf(rep->weave[rep->weave_count++], NEWS_LEN, "%s", line);
}

void new_mystery(Game *g) {
    g->mystery = (Mystery){.chapter = 0, .path = PATH_NONE, .ending = ENDING_NONE, .since = 0, .ending_turn = -1, .heart = -1};
}

int path_for(double memory) {
    if (memory >= MYSTERY_RECKONING_AT) return PATH_RECKONING;
    if (memory >= MYSTERY_ATONEMENT_AT) return PATH_ATONEMENT;
    return PATH_PARTNERSHIP;
}

/* The bare forest hex farthest from your landing site: where its heart lies. */
static int find_heart(const Game *g) {
    int best = -1, far = -1, land = player_c(g)->capital;
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (t->terrain != TERRAIN_FOREST || t->building || clan_at(g, i) >= 0) continue;
        int d = hex_distance_i(land, i, g->world.width);
        if (d > far) best = i, far = d;
    }
    return best;
}

static bool chapter_open(const Game *g) {
    for (int k = 0; k < g->event_count; k++)
        if (g->events[k].def >= EV_DREAMS && g->events[k].def <= EV_CHOICE) return true;
    return false;
}

static void begin(Game *g, int chapter, int def, SeasonReport *rep) {
    /* A full queue holds the chapter back a season. */
    if (g->event_count >= EVENT_QUEUE) return;
    news(rep, "Something stirs in the Weave.");
    g->mystery.chapter = (int8_t)chapter;
    g->mystery.since = (int16_t)g->turn;
    queue_event(g, def, -1);
}

static bool touched_family(const Game *g) {
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (c->household == g->player && alive(c) && has_trait(c, TR_TOUCHED)) return true;
    }
    return false;
}

void mystery_season(Game *g, SeasonReport *rep) {
    Mystery *m = &g->mystery;
    if (g->over) return;
    if (m->ending) {
        if (!weave_dead(g)) return;
        /* After the last fire the dead forest crumbles. */
        int withered = 0;
        for (int i = 0; i < world_size(&g->world) && withered < MYSTERY_WITHER; i++) {
            Tile *t = &g->world.tiles[i];
            if (t->terrain != TERRAIN_FOREST || t->building || clan_at(g, i) >= 0) continue;
            t->terrain = TERRAIN_PLAINS;
            withered++;
        }
        if (withered) news(rep, "More of the dead forest crumbled to grey plains.");
        return;
    }
    /* A reckoning: its patience thins each season. */
    if (m->path == PATH_RECKONING) g->weave.regard[g->player] = fmax(-100, g->weave.regard[g->player] - MYSTERY_RECKONING_HARM);
    if (chapter_open(g)) return;
    int since = g->turn - m->since;
    switch (m->chapter) {
    case 0:
        if (g->weave.exposure >= SPORES_DREAMS_AT || touched_family(g) || g->turn >= MYSTERY_DREAMS_BY) begin(g, 1, EV_DREAMS, rep);
        break;
    case 1:
        if (since >= MYSTERY_VOICE_AFTER && (g->weave.communed_turn >= 0 || g->weave.touched_colonists >= MYSTERY_VOICE_TOUCHED)) begin(g, 2, EV_VOICE, rep);
        break;
    case 2:
        if (g->turn >= MYSTERY_HEART_TURN && since >= MYSTERY_HEART_AFTER && g->event_count < EVENT_QUEUE) {
            m->heart = (int16_t)find_heart(g);
            /* The Touched lead your surveyors to it. */
            if (m->heart >= 0) g->world.tiles[m->heart].explored |= (uint8_t)(1u << g->player);
            m->path = (int8_t)path_for(g->weave.memory[g->player]);
            begin(g, 3, EV_HEART, rep);
        }
        break;
    case 3:
        if (since >= MYSTERY_CHOICE_AFTER) begin(g, 4, EV_CHOICE, rep);
        break;
    default:
        /* Walking away: it asks again a year later. */
        if (since >= MYSTERY_ASK_AGAIN) begin(g, 4, EV_CHOICE, rep);
        break;
    }
}

const char *covenant_blocked(const Game *g) {
    int need = g->mystery.path == PATH_RECKONING ? MYSTERY_COVENANT_REGARD_RECKONING : MYSTERY_COVENANT_REGARD;
    double regard = weave_regard(g, g->player);
    if (regard < need) return say("The Weave must trust you first (%d+, now %d)", need, (int)js_round(regard));
    if (touched_voice(g) < 0) return "Needs a Touched member of the family to speak it";
    return NULL;
}

const char *dream_blocked(const Game *g) {
    if (g->weave.exposure < MYSTERY_DREAM_SPORES)
        return say("The colony must breathe deeper first (spores %d%%+, now %d%%)", MYSTERY_DREAM_SPORES, (int)js_round(g->weave.exposure));
    return NULL;
}

void apply_ending(Game *g, int ending) {
    Mystery *m = &g->mystery;
    if (m->ending || ending <= ENDING_NONE || ending >= ENDING_COUNT) return;
    m->ending = (int8_t)ending;
    m->ending_turn = (int16_t)g->turn;
    Weave *w = &g->weave;
    int you = g->player;
    if (ending == ENDING_COVENANT) {
        w->regard[you] = fmax(w->regard[you], MYSTERY_COVENANT_FLOOR);
        /* A lasting pact: clearing forest still breaks it. */
        w->pact_until[you] = (int16_t)(g->turn + 1000);
    } else if (ending == ENDING_LAST_FIRE) {
        if (m->heart >= 0) g->world.tiles[m->heart].terrain = TERRAIN_PLAINS;
        /* Its organs die with it. */
        for (int i = 0; i < world_size(&g->world); i++)
            if (is_organ(g->world.tiles[i].building)) g->world.tiles[i].building = B_NONE;
        for (int f = 0; f < FACTION_MAX; f++) w->regard[f] = 0, w->pact_until[f] = 0, w->touched[f] = 0;
        w->memory[you] += MYSTERY_FIRE_MEMORY;
        w->exposure = 0;
        w->touched_colonists = 0;
        w->masks = w->family_masks = false;
        for (int c = 0; c < g->clan_count; c++)
            if (clan_alive(g, c)) shift_clan(g, c, you, -MYSTERY_FIRE_CLANS);
        for (int f = 0; f < g->faction_count; f++)
            if (f != you && g->factions[f].used && !g->factions[f].gone && agenda_of(g, f) == AG_STEWARDS) shift_opinion(g, f, you, -MYSTERY_FIRE_STEWARDS);
    } else if (ending == ENDING_GREEN_DREAM) {
        for (int k = 0; k < g->people_count; k++) {
            Person *c = &g->people[k];
            if (c->household == you && alive(c) && c->fate != FATE_ROBOT) give_trait(&c->traits, TR_TOUCHED);
        }
        w->touched_colonists = imax(w->touched_colonists, (int)floor(player_c(g)->population * SPORES_TOUCHED_SHARE_MAX));
        w->masks = w->family_masks = false;
        w->regard[you] = fmin(100, w->regard[you] + MYSTERY_DREAM_REGARD);
        for (int f = 0; f < g->faction_count; f++)
            if (f != you && g->factions[f].used && !g->factions[f].gone) shift_opinion(g, f, you, -MYSTERY_DREAM_OPINION);
    }
    add_chronicle(g, "%s. %s", ENDINGS[ending].name, ENDINGS[ending].text);
}
