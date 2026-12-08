/* Schemes, claims, and the other houses' cards: gifts, insults, smears and fires. */
#include <string.h>

#include "check.h"
#include "unit_fixtures.h"
#include "game.h"

static Game g;

/* Plans a scheme and answers it with the dice set: works or not, found out or not. */
static const char *run(int scheme, int f, bool works, bool found) {
    g.event_count = 0;
    const char *e = do_scheme(&g, scheme, f);
    if (e) return e;
    Choice *go = &g.events[0].choices[0];
    if (go->percent) {
        go->roll = works ? 0 : 0.999;
        go->roll2 = found ? 0 : 0.999;
    }
    return resolve_event(&g, 0);
}

static void test_odds(void) {
    game_new(&g, 41);
    int f = 1;
    CHECK(scheme_odds(&g, SCHEME_GIFTS, f).success == 100, "gifts always arrive");
    SchemeOdds o = scheme_odds(&g, SCHEME_ACCIDENT, f);
    CHECK(o.success >= SCHEME_MIN_CHANCE && o.success <= SCHEME_MAX_CHANCE, "within bounds: %d", o.success);
    CHECK(o.discovery_on_failure >= o.discovery, "failing is more often found out");
    /* A spy at their court helps. */
    int list[PEOPLE_MAX];
    seekers(&g, list);
    int spy = list[0];
    g.people[spy].skills[SK_INTRIGUE] = 15;
    player(&g)->credits = 1000;
    CHECK(do_appoint(&g, spy, (Post){POST_SPY, (int16_t)f}) == NULL, "a spy");
    SchemeOdds with = scheme_odds(&g, SCHEME_ACCIDENT, f);
    CHECK(with.success > o.success || with.success == SCHEME_MAX_CHANCE, "the spy helps: %d -> %d", o.success, with.success);
    /* A paranoid head is harder to fool. */
    Person *head = &g.people[g.factions[f].head];
    uint32_t traits = head->traits;
    head->traits = traits & ~(1u << TR_PARANOID);
    int trusting = scheme_odds(&g, SCHEME_RUMOURS, f).success;
    head->traits = traits | 1u << TR_PARANOID;
    CHECK(scheme_odds(&g, SCHEME_RUMOURS, f).success < trusting || trusting == SCHEME_MIN_CHANCE, "paranoid is harder");
    head->traits = traits;
}

static void test_schemes_run(void) {
    game_new(&g, 42);
    int f = 1;
    player(&g)->credits = 2000;
    player(&g)->influence = 200;
    int before = opinion_of(&g, f, 0), credits = player(&g)->credits;
    CHECK(run(SCHEME_GIFTS, f, true, false) == NULL, "gifts sent");
    CHECK(opinion_of(&g, f, 0) == before + SCHEME_GIFT_OPINION && player(&g)->credits == credits - 100, "they warm, you pay");
    CHECK(can_scheme(&g, SCHEME_RUMOURS, f) != NULL, "one plot a season against a house");
    CHECK(can_scheme(&g, SCHEME_RUMOURS, 2) == NULL, "another house is fair game");

    /* Rumours that work unseen: a scandal. */
    g.day = quarter_day(++g.turn);
    before = opinion_of(&g, f, 0);
    CHECK(run(SCHEME_RUMOURS, f, true, false) == NULL, "rumours");
    CHECK(g.factions[f].scandal_until == g.day + RUMOUR_DAYS && opinion_of(&g, f, 0) == before, "a scandal, and no one the wiser");

    /* Sabotage that fails and is found out: they are angry and hold a claim on you. */
    g.day = quarter_day(++g.turn);
    g.factions[f].credits = 1000;
    set_units(&g, f, -1, 20);
    before = opinion_of(&g, f, 0);
    int other = opinion_of(&g, 2, 0);
    CHECK(run(SCHEME_SABOTAGE, f, false, true) == NULL, "sabotage");
    CHECK(g.factions[f].credits == 1000 && units_of(&g, f, UNIT_TROOP) == 20, "it failed");
    CHECK(opinion_of(&g, f, 0) < before && opinion_of(&g, 2, 0) < other, "found out: %d -> %d", before, opinion_of(&g, f, 0));
    CHECK(g.grievances >> f & 1, "they hold a claim on you");
    /* Sabotage that works. */
    g.day = quarter_day(++g.turn);
    CHECK(run(SCHEME_SABOTAGE, f, true, false) == NULL, "sabotage again");
    CHECK(g.factions[f].credits == 1000 - SABOTAGE_WEALTH && units_of(&g, f, UNIT_TROOP) == 15, "wrecked: %d credits, %d troops", g.factions[f].credits,
          units_of(&g, f, UNIT_TROOP));

    /* An accident: the heir takes over. */
    g.day = quarter_day(++g.turn);
    int head = g.factions[f].head;
    CHECK(run(SCHEME_ACCIDENT, f, true, false) == NULL, "an accident");
    CHECK(!alive(&g.people[head]) && g.factions[f].head != head && g.factions[f].head >= 0, "a new head");

    /* Called off: nothing happens, but the season's plot is spent. */
    g.day = quarter_day(++g.turn);
    credits = player(&g)->credits;
    g.event_count = 0;
    CHECK(do_scheme(&g, SCHEME_SABOTAGE, 2) == NULL && resolve_event(&g, 1) == NULL, "called off");
    CHECK(player(&g)->credits == credits && can_scheme(&g, SCHEME_RUMOURS, 2) != NULL, "nothing paid, nothing more this season");
    /* You can't plot what you can't pay for. */
    g.day = quarter_day(++g.turn);
    player(&g)->credits = 0;
    CHECK(can_scheme(&g, SCHEME_ACCIDENT, 2) != NULL, "too poor");
}

static void test_house_cards(void) {
    game_new(&g, 43);
    int f = 2;
    /* A fire: investigating may bring proof, and a claim. */
    int at = player(&g)->capital, stock[RES_COUNT];
    g.world.tiles[at].stock[RES_ALLOY] = 30;
    total_stock(&g, 0, stock);
    int alloy = stock[RES_ALLOY];
    g.event_count = 0;
    PendingEvent *e = queue_event(&g, EV_ARSON, f);
    CHECK(e && e->choice_count == 2, "a fire");
    e->choices[0].roll = 0;
    int other = opinion_of(&g, 1, 0);
    CHECK(resolve_event(&g, 0) == NULL, "investigated");
    total_stock(&g, 0, stock);
    CHECK(stock[RES_ALLOY] < alloy, "the alloy burned: %d -> %d", alloy, stock[RES_ALLOY]);
    CHECK(g.claims >> f & 1, "proof: a claim on them");
    CHECK(opinion_of(&g, 1, 0) > other, "the others side with you");
    CHECK(can_declare_war(&g, f) == NULL || strstr(can_declare_war(&g, f), "claim") == NULL, "a just cause for war");

    /* Paying back a smear: a scandal for them. */
    queue_event(&g, EV_SMEAR, f);
    player(&g)->influence = 20;
    CHECK(resolve_event(&g, 2) == NULL && g.factions[f].scandal_until == g.day + RUMOUR_DAYS, "a scandal");
    /* A gift returned honours them. */
    int before = opinion_of(&g, 1, 0);
    queue_event(&g, EV_GIFT, 1);
    CHECK(resolve_event(&g, 1) == NULL && opinion_of(&g, 1, 0) == before + 10, "honoured");
    /* Over the years the cards come up on their own. */
    int seen[EV_COUNT] = {0};
    for (unsigned seed = 1; seed <= 8; seed++) {
        game_new(&g, seed);
        for (int k = 1; k < g.faction_count; k++) g.opinion[k][0] = (int8_t)(k % 2 ? 40 : -60);
        for (int t = 0; t < 120 * 91; t++) {
            g.event_count = 0;
            roll_random_event(&g);
            if (g.event_count) seen[g.events[0].def]++;
        }
    }
    CHECK(seen[EV_GIFT] && seen[EV_INSULT] && seen[EV_SMEAR], "houses send cards: gift %d, insult %d, smear %d, arson %d", seen[EV_GIFT], seen[EV_INSULT],
          seen[EV_SMEAR], seen[EV_ARSON]);
}

static void test_marriage_claim(void) {
    for (unsigned seed = 20; seed < 60; seed++) {
        game_new(&g, seed);
        g.turn = 40;
        g.day = quarter_day(40);
        for (int to = 1; to < g.faction_count; to++)
            for (int a = 0; a < g.people_count; a++) {
                const Person *x = &g.people[a];
                if (x->household != 0 || a == g.factions[0].head || !alive(x) || age_of(x, g.day) < 18 || age_of(x, g.day) > 50 || x->spouse >= 0) continue;
                for (int b = 0; b < g.people_count; b++) {
                    Offer o = {.kind = OFFER_MARRIAGE, .who = (int16_t)a, .spouse = (int16_t)b};
                    if (g.people[b].household != to || offer_block(&g, 0, to, &o)) continue;
                    g.opinion[to][0] = 60;
                    if (offer_answer(&g, 0, to, &o, NULL, 0) < 0) continue;
                    CHECK(!(g.claims >> to & 1), "no claim before");
                    CHECK(do_offer(&g, to, &o) == NULL && g.people[a].spouse == b, "married");
                    CHECK(g.claims >> to & 1, "a marriage gives a claim on their house");
                    return;
                }
            }
    }
    CHECK(false, "no seed had a match");
}

void test_schemes(void) {
    test_odds();
    test_schemes_run();
    test_house_cards();
    test_marriage_claim();
}
