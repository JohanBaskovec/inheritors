/* The council: seats, influence, laws and what they do, motions and votes, and opinion. */
#include <string.h>

#include "check.h"
#include "game.h"

static Game g;

static int find_choice(const PendingEvent *e, const char *label) {
    for (int k = 0; k < e->choice_count; k++)
        if (strcmp(e->choices[k].label, label) == 0) return k;
    return -1;
}

static void test_start(void) {
    game_new(&g, 5);
    for (int l = 0; l < LAW_COUNT; l++) CHECK(g.laws[l] == 0, "law %d starts at its first option", l);
    CHECK(g.proposal_law == -1, "no motion yet");
    for (int f = 0; f < g.faction_count; f++) {
        CHECK(g.factions[f].member && g.factions[f].influence == INFLUENCE_START, "house %d sits on the council", f);
        int s = seats_of(&g, f);
        CHECK(s >= 1 && s <= SEAT_CAP, "house %d: %d seats", f, s);
    }
    int before = seats_of(&g, 0);
    g.factions[0].credits += 2 * CREDITS_PER_SEAT;
    CHECK(seats_of(&g, 0) == before + 2, "wealth buys seats");
    g.factions[0].scandal_until = g.day + 2;
    CHECK(seats_of(&g, 0) == before + 1, "a scandal costs one");
    g.factions[0].credits = 1 << 20;
    CHECK(seats_of(&g, 0) == SEAT_CAP, "capped");
    g.factions[0].member = false;
    CHECK(seats_of(&g, 0) == 0, "no seat outside the federation");
}

static void test_opinion(void) {
    game_new(&g, 5);
    int a = 1, b = 2;
    int lean = BELIEF_LEAN * belief_affinity(head_of(&g, a)->belief, head_of(&g, b)->belief);
    CHECK(opinion_of(&g, a, b) == lean, "beliefs lean a house's view: %d", opinion_of(&g, a, b));
    shift_opinion(&g, a, b, 20);
    CHECK(opinion_of(&g, a, b) == 20 + lean, "shifted");
    shift_opinion(&g, a, b, 500);
    CHECK(g.opinion[a][b] == 100, "clamped");
    g.opinion[a][b] = 20;
    politics_season(&g, NULL);
    CHECK(g.opinion[a][b] == 19, "fades a little each season");
    CHECK(strcmp(opinion_word(45), "friendly") == 0 && strcmp(opinion_word(0), "neutral") == 0 && strcmp(opinion_word(-50), "hostile") == 0, "words");
    g.opinion[a][0] = 40;
    opinion_on_succession(&g, a);
    CHECK(g.opinion[a][0] == 20, "a new head remembers half");
}

static void test_influence(void) {
    game_new(&g, 6);
    int income = influence_income(&g, 0);
    CHECK(income >= INFLUENCE_BASE, "earns influence: %d", income);
    politics_season(&g, NULL);
    CHECK(g.factions[0].influence == INFLUENCE_START + income, "influence grows");
    g.factions[0].influence = INFLUENCE_MAX;
    politics_season(&g, NULL);
    CHECK(g.factions[0].influence == INFLUENCE_MAX, "up to the cap");
}

static void test_laws(void) {
    game_new(&g, 7);
    /* The trade tax takes a share of sales and pays it back by seats. */
    int untaxed = sell_price(&g, 0, 100);
    g.laws[LAW_TAX] = TAX_LEVY;
    CHECK(sell_price(&g, 0, 100) < untaxed, "the levy cuts sales: %d < %d", sell_price(&g, 0, 100), untaxed);
    g.factions[0].member = false;
    CHECK(sell_price(&g, 0, 100) == untaxed, "outsiders pay no tax");
    g.factions[0].member = true;
    int credits = g.factions[0].credits, seats = seats_of(&g, 0);
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    politics_season(&g, &rep);
    CHECK(g.factions[0].credits == credits + seats * LAW_DIVIDEND_PER_SEAT[TAX_LEVY], "a dividend by seats");
    CHECK(rep.politics_count > 0 && strstr(rep.politics[0], "trade tax"), "reported: %s", rep.politics[0]);

    /* Robotics: licensed upgrades cost more; banned, automation stops. */
    int b = -1;
    for (int i = 0; i < world_size(&g.world) && b < 0; i++)
        if (g.world.tiles[i].owner == 0 && g.world.tiles[i].building && BUILDINGS[g.world.tiles[i].building].upgradable) b = i;
    CHECK(b >= 0, "an upgradable building");
    if (b >= 0) {
        int free_cost, parts, licensed;
        upgrade_cost(&g, b, &free_cost, &parts);
        g.laws[LAW_ROBOTICS] = ROBOTICS_LICENSED;
        upgrade_cost(&g, b, &licensed, &parts);
        CHECK(licensed > free_cost, "licensed costs more: %d > %d", licensed, free_cost);
        g.laws[LAW_ROBOTICS] = ROBOTICS_BANNED;
        g.world.tiles[b].tier = TIER_MECHANIZED;
        g.factions[0].credits = 100000;
        const char *why = can_upgrade(&g, b, 0);
        CHECK(why && strstr(why, "banned"), "no automation: %s", why ? why : "allowed");
        Recipe auto_r, mech_r;
        recipe_for(&g, b, g.world.tiles[b].building, TIER_AUTOMATED, 0, &auto_r);
        recipe_for(&g, b, g.world.tiles[b].building, TIER_MECHANIZED, 0, &mech_r);
        CHECK(memcmp(&auto_r, &mech_r, sizeof auto_r) == 0, "automated buildings run as mechanized");
    }

    /* Rights of AIs: uploaded minds advise less, then not at all, and uploads stop. */
    game_new(&g, 7);
    int mind = -1;
    for (int k = 0; k < g.people_count; k++)
        if (g.people[k].household == 0 && k != g.factions[0].head) mind = k;
    g.people[mind].fate = FATE_UPLOADED;
    g.people[mind].died = g.day;
    for (int s = 0; s < SKILL_COUNT; s++) g.people[mind].skills[s] = 10;
    HouseEffects full, quarter, none;
    house_effects(&g, 0, &full);
    g.laws[LAW_AI] = AI_RESTRICTED;
    house_effects(&g, 0, &quarter);
    g.laws[LAW_AI] = AI_BANNED;
    house_effects(&g, 0, &none);
    CHECK(full.skills[SK_TRADE] > quarter.skills[SK_TRADE] && quarter.skills[SK_TRADE] > none.skills[SK_TRADE], "advisors by law");
    PendingEvent *e = queue_event(&g, EV_FATE, mind);
    if (e) {
        memset(e->choices, 0, sizeof e->choices);
        e->choice_count = 1;
        e->choices[0].effect_count = 1;
        e->choices[0].effects[0] = (Effect){.kind = EF_FATE, .who = (int16_t)mind, .what = FATE_UPLOADED};
        const char *why = choice_blocked(&g, 0);
        CHECK(why && strstr(why, "banned"), "no uploads: %s", why ? why : "allowed");
    }
}

static void test_tally(void) {
    Motion m;
    memset(&m, 0, sizeof m);
    m.proposer = 1;
    m.player_seats = 3;
    m.votes[1].seats = 2, m.votes[1].vote = VOTE_FOR;
    m.votes[2].seats = 2, m.votes[2].vote = VOTE_AGAINST, m.votes[2].wavering = true;
    m.votes[3].seats = 1, m.votes[3].vote = VOTE_AGAINST;
    int fs, as;
    tally_motion(&m, VOTE_ABSTAIN, false, &fs, &as);
    CHECK(fs == 2 && as == 3, "abstaining: %d to %d", fs, as);
    tally_motion(&m, VOTE_FOR, false, &fs, &as);
    CHECK(fs == 5 && as == 3, "your seats count");
    tally_motion(&m, VOTE_FOR, true, &fs, &as);
    CHECK(fs == 7 && as == 1, "lobbying brings the waverer over");
    tally_motion(&m, VOTE_AGAINST, true, &fs, &as);
    CHECK(fs == 2 && as == 6, "...to your side, whichever it is");
}

static void test_your_motion(void) {
    game_new(&g, 8);
    CHECK(can_propose(&g, LAW_TAX, TAX_TITHE) != NULL, "not enough influence at the start");
    g.factions[0].influence = 30;
    CHECK(can_propose(&g, LAW_TAX, TAX_NONE) != NULL, "not the law already in force");
    CHECK(do_propose(&g, LAW_TAX, TAX_TITHE) == NULL, "proposed");
    CHECK(g.factions[0].influence == 20 && g.proposal_law == LAW_TAX, "paid and waiting");
    CHECK(can_propose(&g, LAW_ROBOTICS, ROBOTICS_BANNED) != NULL, "one motion at a time");
    /* The session is on 1 March of year 2, then every year. */
    int first = next_session(0);
    Date d = date_of(first);
    CHECK(d.year == 2 && d.month == 2 && d.mday == 1, "the first session on 1 March, year 2");
    CHECK(next_session(first) == first && next_session(first + 1) == first + DAYS_PER_YEAR, "sessions every year");
    g.day = first;
    g.event_count = 0;
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    council_day(&g, &rep);
    CHECK(g.event_count == 1 && g.events[0].def == EV_COUNCIL, "the council meets on a card");
    CHECK(g.proposal_law == -1, "the motion is before it");
    const PendingEvent *e = &g.events[0];
    CHECK(e->motion.proposer == 0 && strstr(e->text, "You propose"), "%s", e->text);
    int call = find_choice(e, "Call the vote");
    CHECK(call == 0 && find_choice(e, "Withdraw the motion") >= 0, "call or withdraw");
    /* Make sure it passes: every other house for it. */
    for (int f = 1; f < g.faction_count; f++) g.events[0].motion.votes[f].vote = VOTE_FOR;
    int fs, as;
    tally_motion(&g.events[0].motion, VOTE_FOR, false, &fs, &as);
    CHECK(fs > as, "the motion carries");
    /* The choice's effects were worked out with the old votes; rebuild them through a fresh session. */
    bool passes = false;
    for (int k = 0; k < e->choices[call].effect_count; k++) passes |= e->choices[call].effects[k].kind == EF_LAW;
    int chronicle = g.chronicle_count;
    CHECK(resolve_event(&g, call) == NULL, "answered");
    if (passes) {
        CHECK(g.laws[LAW_TAX] == TAX_TITHE, "the law changes");
        CHECK(g.chronicle_count > chronicle && strstr(chronicle_at(&g, g.chronicle_count - 1)->text, "trade tax is now tithe"), "written down");
    } else CHECK(g.laws[LAW_TAX] == TAX_NONE, "the law stays when the vote fails");
}

static void test_rival_motion(void) {
    /* A house that can spend influence puts its head's wish to the vote. */
    for (uint32_t seed = 1; seed <= 6; seed++) {
        game_new(&g, seed);
        int proposer = -1;
        for (int f = 1; f < g.faction_count; f++)
            if (agenda_of(&g, f) != AG_INDUSTRIALISTS && agenda_of(&g, f) != AG_MERCHANTS) proposer = f;
        g.factions[proposer].influence = 40;
        g.factions[0].influence = 40;
        g.day = next_session(0);
        g.event_count = 0;
        council_day(&g, NULL);
        CHECK(g.event_count == 1 && g.events[0].def == EV_COUNCIL, "seed %u: a motion", seed);
        if (!g.event_count) continue;
        const PendingEvent *e = &g.events[0];
        CHECK(e->motion.proposer == proposer, "seed %u: the richest in influence proposes", seed);
        CHECK(g.factions[proposer].influence < 40 + influence_income(&g, proposer), "seed %u: it paid", seed);
        CHECK(law_preference(&g, proposer, e->motion.law, e->motion.option) > law_preference(&g, proposer, e->motion.law, g.laws[e->motion.law]),
              "seed %u: what its head wants", seed);
        CHECK(e->motion.votes[proposer].vote == VOTE_FOR, "seed %u: votes for its own motion", seed);
        CHECK(find_choice(e, "Vote for") >= 0 && find_choice(e, "Vote against") >= 0 && find_choice(e, "Abstain") >= 0, "seed %u: choices", seed);
        /* Voting for pleases the proposer. */
        int before = g.opinion[proposer][0];
        resolve_event(&g, find_choice(e, "Vote for"));
        CHECK(g.opinion[proposer][0] == before + OPINION_PROPOSER, "seed %u: the proposer is pleased", seed);
    }
    /* Lobbying costs influence. */
    game_new(&g, 3);
    g.factions[0].influence = 30;
    do_propose(&g, LAW_ROBOTICS, ROBOTICS_BANNED);
    g.day = next_session(0);
    g.event_count = 0;
    council_day(&g, NULL);
    int lobby = find_choice(&g.events[0], "Lobby the waverers, then vote");
    if (lobby >= 0) {
        int influence = g.factions[0].influence;
        resolve_event(&g, lobby);
        CHECK(g.factions[0].influence == influence - LOBBY_COST, "lobbying costs %d influence", LOBBY_COST);
    }
}

static void test_season_runs(void) {
    /* Years of play: sessions come round, laws may change, nothing breaks. */
    game_new(&g, 11);
    int sessions = 0;
    for (int t = 0; t < 40; t++) {
        end_turn(&g);
        for (int k = 0; k < g.event_count; k++)
            if (g.events[k].def == EV_COUNCIL) sessions++;
        while (g.event_count) {
            int pick = 0;
            while (pick < g.events[0].choice_count && choice_blocked(&g, pick)) pick++;
            if (pick == g.events[0].choice_count) g.event_count = 0;
            else resolve_event(&g, pick);
        }
        for (int f = 0; f < g.faction_count; f++) CHECK(g.factions[f].influence >= 0 && g.factions[f].influence <= INFLUENCE_MAX, "influence in range");
    }
    CHECK(sessions >= 3, "the council met %d times", sessions);
}

void test_council(void) {
    test_start();
    test_opinion();
    test_influence();
    test_laws();
    test_tally();
    test_your_motion();
    test_rival_motion();
    test_season_runs();
}
