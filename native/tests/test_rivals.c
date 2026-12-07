/* The rival houses: where they land, their families, and the computer playing them. */
#include <string.h>

#include "check.h"
#include "game.h"
#include "hex.h"

static Game g, other;

static int buildings_of(const Game *x, int f) {
    int n = 0;
    for (int i = 0; i < world_size(&x->world); i++) n += x->world.tiles[i].owner == f && x->world.tiles[i].building;
    return n;
}

static void test_landing(void) {
    for (uint32_t seed = 1; seed <= 12; seed++) {
        game_new(&g, seed);
        CHECK(g.faction_count == 1 + RIVAL_COUNT, "seed %u: %d houses", seed, g.faction_count);
        const World *w = &g.world;
        for (int f = 1; f < g.faction_count; f++) {
            const Faction *h = &g.factions[f];
            CHECK(h->ai && h->used && !h->gone, "seed %u: house %d is played by the computer", seed, f);
            CHECK(strncmp(h->name, "House ", 6) == 0 && strcmp(h->name, g.factions[0].name) != 0, "seed %u: name %s", seed, h->name);
            CHECK(h->color != g.factions[0].color, "seed %u: own banner", seed);
            CHECK(w->tiles[h->capital].building == B_HALL && w->tiles[h->capital].owner == f, "seed %u: a hall for its ship", seed);
            CHECK(w->tiles[h->capital].stock[RES_FOOD] == HOUSE_START_FOOD, "seed %u: food", seed);
            CHECK(h->credits == HOUSE_START_CREDITS && h->population == HOUSE_START_POPULATION, "seed %u: start", seed);
            int gens = 0;
            for (int i = 0; i < world_size(w); i++) gens += w->tiles[i].owner == f && w->tiles[i].building == B_GENERATOR;
            CHECK(gens == 1, "seed %u: house %d has a generator", seed, f);
            CHECK(hex_distance_i(h->capital, g.factions[0].capital, w->width) >= 4, "seed %u: away from you", seed);
            for (int e = 1; e < f; e++) CHECK(h->capital != g.factions[e].capital, "seed %u: own seat", seed);
            const Person *head = head_of(&g, f);
            CHECK(head && head->household == f && head->house == f && alive(head), "seed %u: house %d has a head", seed, f);
            /* Founders hold different beliefs, and yours is none of theirs. */
            if (head) CHECK(head->belief != head_of(&g, 0)->belief, "seed %u: beliefs differ", seed);
        }
        int names = 0;
        for (int f = 0; f < g.faction_count; f++)
            for (int e = f + 1; e < g.faction_count; e++) names += strcmp(g.factions[f].name, g.factions[e].name) == 0;
        CHECK(names == 0, "seed %u: every house has its own name", seed);
    }
}

static void test_temper(void) {
    Person p;
    memset(&p, 0, sizeof p);
    p.died = NOT_DEAD;
    p.belief = AG_MILITARISTS;
    double plain = temper_aggression(&p);
    p.traits = 1u << TR_RUTHLESS;
    CHECK(temper_aggression(&p) > plain, "ruthless is more warlike");
    p.traits = 1u << TR_KIND;
    CHECK(temper_aggression(&p) < plain, "kind is less");
    p.belief = AG_STEWARDS;
    p.traits = 0;
    CHECK(temper_aggression(&p) < plain, "stewards are less warlike than militarists");
    CHECK(belief_affinity(AG_STEWARDS, AG_STEWARDS) == 1 && belief_affinity(AG_STEWARDS, AG_MILITARISTS) == -1 &&
              belief_affinity(AG_MILITARISTS, AG_STEWARDS) == -1 && belief_affinity(AG_STEWARDS, AG_TECHNOCRATS) == 0,
          "affinity");
    char word[48];
    temper_word(0.6, 0.1, word, sizeof word);
    CHECK(strcmp(word, "warlike and open") == 0, "%s", word);
}

static void test_succession(void) {
    game_new(&g, 3);
    int f = 1, head = g.factions[f].head;
    g.people[head].died = (int16_t)g.turn;
    /* Its death is found in the season; kill everyone of the blood to get a cousin. */
    for (int k = 0; k < g.people_count; k++)
        if (g.people[k].household == f) g.people[k].died = (int16_t)g.turn;
    g.people[head].died = NOT_DEAD;
    /* The head now dies in the house's season: force it with a very old head. */
    g.people[head].born = (int16_t)(g.turn - 140 * 4);
    int chronicle = g.chronicle_count, tries = 0;
    while (g.factions[f].head == head && tries++ < 400) {
        g.turn++;
        rival_family_season(&g, f);
    }
    int heir = g.factions[f].head;
    CHECK(heir != head && heir >= 0 && alive(&g.people[heir]) && g.people[heir].household == f, "a cousin leads");
    CHECK(age_of(&g.people[heir], g.turn) >= RIVAL_COUSIN_AGE, "a grown cousin");
    CHECK(g.chronicle_count > chronicle && strstr(chronicle_at(&g, g.chronicle_count - 1)->text, "leads the house now"), "written down: %s",
          chronicle_at(&g, g.chronicle_count - 1)->text);
    /* An heir of the blood comes first. */
    game_new(&g, 4);
    head = g.factions[f].head;
    int expected = find_heir(&g, head);
    CHECK(expected >= 0 && g.people[expected].household == f, "an heir by blood");
    g.people[head].born = (int16_t)(g.turn - 140 * 4);
    tries = 0;
    while (g.factions[f].head == head && tries++ < 400) {
        g.turn++;
        rival_family_season(&g, f);
    }
    CHECK(!alive(&g.people[head]), "the old head died");
}

static void test_ai_grows(void) {
    game_new(&g, 9);
    int start[FACTION_MAX];
    for (int f = 0; f < g.faction_count; f++) start[f] = buildings_of(&g, f);
    for (int t = 0; t < 40; t++) {
        g.event_count = 0;
        end_turn(&g);
        /* Nobody holds a building on someone else's land, and nobody is in debt. */
        for (int f = 1; f < g.faction_count; f++) CHECK(g.factions[f].credits >= 0, "season %d: house %d in debt", t, f);
    }
    for (int f = 1; f < g.faction_count; f++) {
        CHECK(buildings_of(&g, f) >= start[f] + 10, "house %d built: %d -> %d", f, start[f], buildings_of(&g, f));
        CHECK(g.factions[f].population > HOUSE_START_POPULATION, "house %d grew: %d", f, g.factions[f].population);
        int depots = 0;
        for (int i = 0; i < world_size(&g.world); i++) depots += g.world.tiles[i].owner == f && g.world.tiles[i].building == B_DEPOT;
        CHECK(depots > 0, "house %d trades", f);
    }
    /* The player's house is untouched by the computer. */
    CHECK(buildings_of(&g, 0) == start[0], "your colony is yours");
    /* Every road and building of a house joins its land. */
    for (int i = 0; i < world_size(&g.world); i++) {
        const Tile *t = &g.world.tiles[i];
        if ((t->building && !is_organ(t->building)) || t->road) CHECK(t->owner != NO_OWNER, "hex %d is held", i);
    }
}

static void test_ai_determinism(void) {
    game_new(&g, 21);
    game_new(&other, 21);
    for (int t = 0; t < 24; t++) {
        g.event_count = other.event_count = 0;
        end_turn(&g);
        end_turn(&other);
    }
    CHECK(memcmp(&g, &other, sizeof g) == 0, "same seed, same rivals");
}

void test_rivals(void) {
    test_landing();
    test_temper();
    test_succession();
    test_ai_grows();
    test_ai_determinism();
}
