/* Diplomacy: gifts, agreements, pacts at war, marriages between houses, and the computer's deals. */
#include <string.h>

#include "check.h"
#include "unit_fixtures.h"
#include "game.h"

static Game g;

static void answer_all(Game *x) {
    while (x->event_count) {
        int p = 0;
        while (p < x->events[0].choice_count && choice_blocked(x, p)) p++;
        if (p == x->events[0].choice_count) {
            x->event_count = 0;
            break;
        }
        resolve_event(x, p);
    }
}

static int deals_of(const Game *x, int kind) {
    int n = 0;
    for (int k = 0; k < DEAL_MAX; k++) n += x->deals[k].on && x->deals[k].kind == kind;
    return n;
}

/* An unmarried grown member of f's household, of the given sex, who is neither its head nor heir; or -1. */
static int single(Game *x, int f, int sex) {
    int head = x->factions[f].head, heir = head >= 0 ? find_heir(x, head) : -1;
    for (int k = 0; k < x->people_count; k++) {
        Person *c = &x->people[k];
        int age = age_of(c, x->day);
        if (c->household != f || !alive(c) || c->sex != sex || k == head || k == heir || age < 18 || age > 50) continue;
        if (c->spouse >= 0 && alive(&x->people[c->spouse])) continue;
        return k;
    }
    return -1;
}

static void test_gifts_and_trade(void) {
    game_new(&g, 11);
    int to = 1;
    int before = opinion_of(&g, to, 0), credits = player(&g)->credits, theirs = g.factions[to].credits;
    Offer gift = {.kind = OFFER_GIFT, .credits = GIFT_LARGE};
    CHECK(do_offer(&g, to, &gift) == NULL, "a gift");
    CHECK(player(&g)->credits == credits - GIFT_LARGE && g.factions[to].credits == theirs + GIFT_LARGE, "credits change hands");
    CHECK(opinion_of(&g, to, 0) == before + GIFT_CAP, "they like you more: %d -> %d", before, opinion_of(&g, to, 0));
    CHECK(strstr(g.offer_answer[to], "agreed") != NULL, "answered: %s", g.offer_answer[to]);
    Offer trade = {.kind = OFFER_TRADE};
    CHECK(can_offer(&g, to, &trade) != NULL, "one offer a season");
    g.day = quarter_day(++g.turn);
    g.opinion[to][0] = 50;
    CHECK(do_offer(&g, to, &trade) == NULL && deal_between(&g, 0, to, DEAL_TRADE), "trading now");
    CHECK(can_offer(&g, to, &trade) != NULL, "not twice");
    g.day = quarter_day(++g.turn);
    CHECK(offer_block(&g, 0, to, &trade) != NULL, "already trading");
    credits = player(&g)->credits;
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    diplomacy_season(&g, &rep);
    CHECK(player(&g)->credits >= credits + TRADE_INCOME, "trade pays");
    /* It runs its course. */
    for (int t = 0; t < TRADE_DAYS / 91 + 2; t++) g.day = quarter_day(++g.turn), diplomacy_season(&g, &rep);
    CHECK(!deal_between(&g, 0, to, DEAL_TRADE), "the agreement ran out");
    /* A cold house refuses. */
    g.day = quarter_day(++g.turn);
    g.opinion[2][0] = -100;
    CHECK(do_offer(&g, 2, &trade) == NULL && !deal_between(&g, 0, 2, DEAL_TRADE), "refused");
    CHECK(strstr(g.offer_answer[2], "refused") != NULL, "they say why: %s", g.offer_answer[2]);
    char hint[64];
    answer_hint(&g, 2, &trade, hint, sizeof hint);
    CHECK(strstr(hint, "Unlikely") != NULL, "you can tell: %s", hint);
}

static void test_workers(void) {
    game_new(&g, 12);
    int to = 1;
    player(&g)->population = 20;
    g.factions[to].short_handed = true;
    int mine = player(&g)->population, theirs = g.factions[to].population;
    Offer lend = {.kind = OFFER_WORKERS, .give = true};
    CHECK(do_offer(&g, to, &lend) == NULL && deal_between(&g, 0, to, DEAL_WORKERS), "lent: %s", g.offer_answer[to]);
    CHECK(player(&g)->population == mine - LENT_WORKERS && g.factions[to].population == theirs + LENT_WORKERS, "the workers moved");
    int credits = player(&g)->credits;
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    g.day = quarter_day(++g.turn);
    diplomacy_season(&g, &rep);
    CHECK(player(&g)->credits >= credits + LENT_WORKERS * WORKER_PAY, "they pay for them");
    const Deal *d = deal_between(&g, 0, to, DEAL_WORKERS);
    CHECK(d != NULL, "still lent");
    if (d) CHECK(do_cancel_deal(&g, d->id) == NULL, "ended");
    CHECK(player(&g)->population == mine, "the workers came home");
    /* A house with hands enough won't borrow. */
    g.day = quarter_day(++g.turn);
    g.factions[2].short_handed = false;
    g.opinion[2][0] = 0;
    CHECK(do_offer(&g, 2, &lend) == NULL && !deal_between(&g, 0, 2, DEAL_WORKERS), "they have hands enough");
}

static void test_pacts(void) {
    game_new(&g, 13);
    int ally = 1, enemy = 2;
    g.opinion[ally][0] = 100;
    Offer alliance = {.kind = OFFER_ALLIANCE};
    CHECK(do_offer(&g, ally, &alliance) == NULL && deal_between(&g, 0, ally, DEAL_ALLIANCE), "allies: %s", g.offer_answer[ally]);
    CHECK(pledged(&g, 0, ally) && (defenders_of(&g, 0) >> ally & 1) && (defended_by(&g, ally) >> 0 & 1), "bound to each other");
    CHECK(aid_for(&g, 0) > 0 || field_strength(&g, ally) == 0, "an ally's army counts");
    /* An outsider attacks your ally: your pact calls you to arms on a card. */
    g.factions[enemy].member = false;
    g.event_count = 0;
    int opinion_before = opinion_of(&g, ally, 0);
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    g.wars[0] = (War){.on = true, .id = ++g.next_war_id, .attackers = 1u << enemy, .defenders = 1u << ally, .attacker = (int8_t)enemy, .defender = (int8_t)ally,
                      .since = g.day};
    pacts_at_war(&g, &g.wars[0], &rep);
    const War *w = war_between_c(&g, enemy, ally);
    CHECK(w != NULL, "the enemy attacked your ally");
    if (w) {
        int card = -1;
        for (int k = 0; k < g.event_count; k++)
            if (g.events[k].def == EV_CALL) card = k;
        CHECK(card >= 0, "you are called to arms");
        if (card >= 0) {
            PendingEvent e = g.events[card];
            g.events[0] = e;
            g.event_count = 1;
            CHECK(resolve_event(&g, 0) == NULL, "kept faith");
            w = war_between_c(&g, enemy, ally);
            CHECK(w && (w->defenders >> 0 & 1), "you stand with your ally");
            CHECK(opinion_of(&g, ally, 0) >= opinion_before, "they remember it");
        }
    }
    /* Breaking a pact by war. */
    game_new(&g, 14);
    g.opinion[ally][0] = 100;
    do_offer(&g, ally, &alliance);
    CHECK(deal_between(&g, 0, ally, DEAL_ALLIANCE) != NULL, "allied again");
    do_leave_federation(&g);
    g.event_count = 0;
    int other_before = opinion_of(&g, 3, 0);
    CHECK(do_declare_war(&g, ally) == NULL, "war on your ally");
    CHECK(!deal_between(&g, 0, ally, DEAL_ALLIANCE), "the pact is broken");
    CHECK(opinion_of(&g, 3, 0) <= other_before + BETRAYAL_OTHERS, "every house hears of it");
    /* Protection needs strength. */
    game_new(&g, 15);
    Offer protect = {.kind = OFFER_PROTECTION, .give = true};
    CHECK(offer_block(&g, 0, 1, &protect) != NULL, "you have no army to protect them with");
    set_units(&g, 0, -1, 60);
    CHECK(offer_block(&g, 0, 1, &protect) == NULL, "now you do");
}

static void test_marriage(void) {
    for (unsigned seed = 20; seed < 60; seed++) {
        game_new(&g, seed);
        /* Grow the children up. */
        g.turn = 40;
        g.day = quarter_day(40);
        for (int to = 1; to < g.faction_count; to++)
            for (int sex = 0; sex < 2; sex++) {
                int a = single(&g, 0, sex), b = single(&g, to, 1 - sex);
                if (a < 0 || b < 0) continue;
                g.opinion[to][0] = 50;
                Offer o = {.kind = OFFER_MARRIAGE, .who = (int16_t)a, .spouse = (int16_t)b};
                CHECK(offer_block(&g, 0, to, &o) == NULL, "a match: %s", offer_block(&g, 0, to, &o));
                CHECK(do_offer(&g, to, &o) == NULL, "proposed");
                CHECK(g.people[a].spouse == b && g.people[b].spouse == a, "married: %s", g.offer_answer[to]);
                CHECK(g.people[b].household == 0 && g.people[b].house == to, "the spouse joins your house, of their blood");
                CHECK(kin(&g, 0, to), "the houses are kin");
                /* Their head is not to be had. */
                int head = g.factions[to].head;
                Offer bad = {.kind = OFFER_MARRIAGE, .who = (int16_t)a, .spouse = (int16_t)head};
                char why[96];
                CHECK(offer_block(&g, 0, to, &bad) != NULL || offer_answer(&g, 0, to, &bad, why, sizeof why) < 0, "no head in marriage");
                return;
            }
    }
    CHECK(false, "no seed had a match to test");
}

/* The computer's houses deal among themselves, and every agreement stays sound. */
static void test_years(void) {
    int trade = 0, pacts = 0, workers = 0, matches = 0;
    for (unsigned seed = 1; seed <= 6; seed++) {
        game_new(&g, seed);
        player(&g)->ai = true;
        int start = g.people_count;
        for (int t = 0; t < 4 * 25 && !g.over; t++) {
            end_turn(&g);
            answer_all(&g);
            for (int k = 0; k < DEAL_MAX; k++) {
                const Deal *d = &g.deals[k];
                if (!d->on) continue;
                CHECK(d->a != d->b && !g.factions[d->a].gone && !g.factions[d->b].gone, "a deal between two houses in play");
                CHECK(!war_between_c(&g, d->a, d->b), "no deal between houses at war");
                CHECK(d->until < 0 || d->until >= g.day, "no deal outlives its term");
            }
            trade += deals_of(&g, DEAL_TRADE) > 0;
            workers += deals_of(&g, DEAL_WORKERS) > 0;
            pacts += deals_of(&g, DEAL_ALLIANCE) + deals_of(&g, DEAL_PROTECTION) > 0;
        }
        for (int k = start; k < g.people_count; k++) (void)k;
        for (int k = 0; k < g.people_count; k++) {
            const Person *c = &g.people[k];
            if (c->house >= 0 && c->household >= 0 && c->house != c->household && c->spouse >= 0 && g.people[c->spouse].house == c->household) matches++;
        }
        for (int f = 0; f < g.faction_count; f++) CHECK(g.factions[f].population >= 0, "no house below zero colonists");
    }
    CHECK(trade > 0, "trade agreements happen");
    printf("  diplomacy over 6 maps x 25 years: seasons with trade %d, workers %d, pacts %d; marriages between houses %d\n", trade, workers, pacts, matches);
}

void test_diplomacy(void) {
    test_gifts_and_trade();
    test_workers();
    test_pacts();
    test_marriage();
    test_years();
}
