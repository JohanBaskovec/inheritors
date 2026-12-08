/* The court: notables and family in posts, wages and loyalty, what each post does, and the computer's courts. */
#include <string.h>

#include "check.h"
#include "game.h"
#include "hex.h"

static Game g;

static int a_seeker(const Game *x) {
    int list[PEOPLE_MAX], n = seekers(x, list);
    return n ? list[0] : -1;
}

static void season(Game *x) {
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    court_season(x, &rep);
}

static void test_seekers(void) {
    game_new(&g, 31);
    int list[PEOPLE_MAX];
    CHECK(seekers(&g, list) == SEEKERS, "notables look for a place from the start: %d", seekers(&g, list));
    const Person *c = &g.people[list[0]];
    CHECK(c->notable && c->house == HOUSE_COLONY && c->household < 0 && c->employer < 0, "a notable of the colony");
    /* Years go by: the same number look for work, and forgotten notables don't fill the book. */
    for (int t = 0; t < 4 * 60; t++) g.day = quarter_day(++g.turn), refresh_seekers(&g);
    CHECK(seekers(&g, list) == SEEKERS, "still %d looking", SEEKERS);
    CHECK(g.people_count < 120, "old slots are used again: %d people", g.people_count);
}

static void test_minister(void) {
    game_new(&g, 32);
    int who = a_seeker(&g);
    Person *c = &g.people[who];
    int s[SKILL_COUNT];
    effective_skills(c, s);
    int best = 0;
    for (int k = 1; k < SKILL_COUNT; k++)
        if (s[k] > s[best]) best = k;
    HouseEffects before, after;
    house_effects(&g, 0, &before);
    Post p = {POST_MINISTER, (int16_t)best};
    player(&g)->credits = 1000;
    CHECK(do_appoint(&g, who, p) == NULL, "appointed: %s", can_appoint(&g, 0, who, p));
    CHECK(c->employer == 0 && c->seeking < 0 && c->wage == fair_wage(c) && c->loyalty == LOYALTY_START, "at your court, paid fairly");
    CHECK(holder_of(&g, 0, p) == who && minister_of(&g, 0, best) == who, "holds the ministry");
    house_effects(&g, 0, &after);
    CHECK(after.skills[best] >= before.skills[best] && after.skills[best] >= s[best], "the area runs on the minister's skill: %d -> %d", before.skills[best],
          after.skills[best]);
    /* No one else can take that ministry. */
    int other = a_seeker(&g);
    CHECK(can_appoint(&g, 0, other, p) != NULL, "the post is held");
    /* Wages are paid each season. */
    int credits = player(&g)->credits;
    season(&g);
    CHECK(player(&g)->credits == credits - c->wage, "wages paid: %d -> %d", credits, player(&g)->credits);
    /* Let go, a notable looks for a place again. */
    CHECK(do_dismiss(&g, who) == NULL && c->employer < 0 && c->seeking == g.day, "dismissed and looking again");
    CHECK(do_dismiss(&g, who) != NULL, "not at your court any more");
    /* Too poor to pay. */
    player(&g)->credits = 0;
    CHECK(can_appoint(&g, 0, other, p) != NULL, "they ask a wage you can't pay");
    /* Family serve for nothing. */
    int fam[PEOPLE_MAX], n = free_family(&g, 0, fam);
    for (int k = 0; k < n; k++) CHECK(fam[k] != player(&g)->head, "the head serves as head");
    if (n) {
        CHECK(do_appoint(&g, fam[0], p) == NULL, "family appointed with an empty purse");
        CHECK(wage_of(&g, fam[0]) == 0 && strcmp(loyalty_word(&g, fam[0]), "family") == 0, "family take no wage");
    }
}

static int a_building(const Game *x, int f, bool outputs) {
    for (int i = 0; i < world_size(&x->world); i++) {
        const Tile *t = &x->world.tiles[i];
        if (t->owner != f || !t->building || t->building == B_HALL || t->building == B_OUTPOST || t->building == B_HABITAT) continue;
        Recipe r;
        recipe_at(x, i, &r);
        bool makes = false;
        for (int k = 0; k < RES_COUNT; k++) makes |= r.outputs[k] > 0;
        if (makes == outputs && r.crew >= 1) return i;
    }
    return -1;
}

static void test_director_and_governor(void) {
    game_new(&g, 33);
    int at = a_building(&g, 0, true);
    CHECK(at >= 0, "a working building");
    if (at < 0) return;
    Recipe before, after;
    recipe_at(&g, at, &before);
    int who = a_seeker(&g);
    player(&g)->credits = 1000;
    CHECK(do_appoint(&g, who, (Post){POST_DIRECTOR, (int16_t)at}) == NULL, "a director");
    recipe_at(&g, at, &after);
    CHECK(after.crew == (before.crew > 1 ? before.crew - 1 : 1), "one hand fewer: %d -> %d", before.crew, after.crew);
    int more = 0;
    for (int r = 0; r < RES_COUNT; r++) more += after.outputs[r] > before.outputs[r];
    CHECK(more > 0, "more output");
    /* The building goes: so does the post. */
    g.world.tiles[at].building = B_NONE;
    season(&g);
    CHECK(g.people[who].employer < 0 && g.people[who].seeking >= 0, "the post is gone with the building");

    /* A governor: an outpost of yours, far from the seat. */
    int cap = player(&g)->capital, outpost = -1, far = -1;
    for (int i = 0; i < world_size(&g.world) && outpost < 0; i++)
        if (hex_distance_i(i, cap, g.world.width) == 8 && g.world.tiles[i].owner == NO_OWNER) outpost = i;
    CHECK(outpost >= 0, "somewhere for an outpost");
    if (outpost < 0) return;
    for (int i = 0; i < world_size(&g.world) && far < 0; i++)
        if (hex_distance_i(i, outpost, g.world.width) == 4 && hex_distance_i(i, cap, g.world.width) >= 10) far = i;
    g.world.tiles[outpost].owner = 0;
    g.world.tiles[outpost].building = B_OUTPOST;
    int price = far >= 0 ? claim_price(&g, far, 0) : 0, influence = influence_income(&g, 0);
    who = a_seeker(&g);
    CHECK(do_appoint(&g, who, (Post){POST_GOVERNOR, (int16_t)outpost}) == NULL, "a governor");
    if (far >= 0) CHECK(claim_price(&g, far, 0) < price, "claims from the outpost cost less: %d -> %d", price, claim_price(&g, far, 0));
    CHECK(influence_income(&g, 0) > influence, "and it brings influence");
    CHECK(can_appoint(&g, 0, a_seeker(&g), (Post){POST_DIRECTOR, (int16_t)outpost}) != NULL, "an outpost takes a governor, not a director");
}

static void test_envoy_and_spy(void) {
    game_new(&g, 34);
    int to = 1;
    player(&g)->credits = 5000;
    g.opinion[to][0] = -20;
    int before = opinion_of(&g, to, 0);
    Offer trade = {.kind = OFFER_TRADE};
    char hint[160];
    answer_hint(&g, to, &trade, hint, sizeof hint);
    CHECK(strstr(hint, "They will") == NULL, "you can only guess: %s", hint);
    int envoy = a_seeker(&g);
    CHECK(do_appoint(&g, envoy, (Post){POST_ENVOY, (int16_t)to}) == NULL, "an envoy");
    answer_hint(&g, to, &trade, hint, sizeof hint);
    CHECK(strstr(hint, "They will") != NULL && strstr(hint, "envoy") != NULL, "you know: %s", hint);
    for (int t = 0; t < 4; t++) {
        season(&g);
        if (g.people[envoy].employer != 0) do_appoint(&g, envoy, (Post){POST_ENVOY, (int16_t)to});
    }
    CHECK(opinion_of(&g, to, 0) > before, "they warm to you: %d -> %d", before, opinion_of(&g, to, 0));

    /* A spy: you see around their seat, and sooner or later the spy is caught. */
    int target = 2, seat = g.factions[target].capital;
    static uint8_t vis[MAP_MAX_TILES];
    fog_visible(&g, 0, vis);
    CHECK(!vis[seat], "their seat is out of sight");
    int spy = a_seeker(&g);
    g.people[spy].skills[SK_INTRIGUE] = 0;
    CHECK(do_appoint(&g, spy, (Post){POST_SPY, (int16_t)target}) == NULL, "a spy");
    fog_visible(&g, 0, vis);
    CHECK(vis[seat], "your spy sees their seat");
    CHECK(spy_scheme_bonus(&g, 0, target) >= 0, "schemes against them go no worse");
    CHECK(caught_chance(&g, spy) >= SPY_CAUGHT_MIN, "a spy may be caught");
    int was = opinion_of(&g, target, 0);
    bool caught = false;
    for (int t = 0; t < 200 && !caught; t++) {
        g.people[spy].loyalty = 100;
        player(&g)->credits = 5000;
        season(&g);
        caught = g.people[spy].employer < 0;
    }
    CHECK(caught, "caught in the end");
    CHECK(g.people[spy].seeking < 0, "a caught notable is finished");
    CHECK((g.grievances >> target & 1) && opinion_of(&g, target, 0) < was + 10, "they hold it against you");
}

static void test_loyalty(void) {
    game_new(&g, 35);
    int who = a_seeker(&g);
    player(&g)->credits = 100;
    CHECK(do_appoint(&g, who, (Post){POST_MINISTER, SK_TRADE}) == NULL, "appointed");
    int paid = loyalty_target(&g, who, 0, false), unpaid = loyalty_target(&g, who, 0, true);
    CHECK(unpaid < paid, "unpaid wages hurt: %d < %d", unpaid, paid);
    /* A better wage wins them over. */
    g.people[who].wage = (int16_t)(fair_wage(&g.people[who]) * 2);
    CHECK(loyalty_target(&g, who, 0, false) > paid, "paid more, more loyal");
    g.people[who].wage = (int16_t)fair_wage(&g.people[who]);
    /* Underpaid and then unpaid, they walk out. */
    g.people[who].wage = 1;
    bool left = false;
    for (int t = 0; t < 80 && !left; t++) {
        player(&g)->credits = 0;
        player(&g)->head = -1; /* no one to win them over */
        season(&g);
        left = g.people[who].employer < 0;
    }
    CHECK(left, "underpaid, they leave");

    /* A raise, on a card. */
    game_new(&g, 36);
    who = a_seeker(&g);
    player(&g)->credits = 1000;
    do_appoint(&g, who, (Post){POST_MINISTER, SK_INDUSTRY});
    g.event_count = 0;
    PendingEvent *e = queue_event(&g, EV_RAISE, who);
    CHECK(e && e->choice_count == 3, "a raise card");
    int wage = g.people[who].wage, loyalty = g.people[who].loyalty;
    CHECK(resolve_event(&g, 0) == NULL, "paid");
    CHECK(g.people[who].wage > wage && g.people[who].loyalty > loyalty, "a higher wage, a happier minister");
    queue_event(&g, EV_RAISE, who);
    CHECK(resolve_event(&g, 2) == NULL && g.people[who].employer < 0, "let go");
}

/* The computer's courts over the years: they fill posts, and every court stays sound. */
static void test_years(void) {
    int courts = 0, paid = 0, family = 0, spies = 0, envoys = 0, most = 0;
    for (unsigned seed = 1; seed <= 6; seed++) {
        game_new(&g, seed);
        player(&g)->ai = true;
        for (int t = 0; t < 4 * 25 && !g.over; t++) {
            end_turn(&g);
            g.event_count = 0;
            for (int f = 0; f < g.faction_count; f++) {
                int list[COURT_MAX], n = courtiers(&g, f, list);
                CHECK(g.factions[f].court_count <= COURT_MAX && n == g.factions[f].court_count, "the court list is sound");
                for (int k = 0; k < n; k++) {
                    const Person *c = &g.people[list[k]];
                    /* A building lost in this season's war gives up its post next season. */
                    CHECK(!post_block(&g, f, post_of(c)) || c->post != POST_MINISTER, "a post that makes sense");
                    CHECK(list[k] != g.factions[f].head, "the head holds no post");
                }
                courts += n > 0;
                most = n > most ? n : most;
            }
        }
        for (int k = 0; k < g.people_count; k++) {
            const Person *c = &g.people[k];
            if (c->employer < 0 || !c->post || !alive(c)) continue;
            if (in_family(&g, k, c->employer)) family++;
            else paid++;
            spies += c->post == POST_SPY;
            envoys += c->post == POST_ENVOY;
        }
        CHECK(g.people_count < PEOPLE_MAX, "room left in the book: %d", g.people_count);
    }
    CHECK(courts > 0, "the computer's houses keep courts");
    printf("  courts over 6 maps x 25 years: seasons with a court %d, largest %d; at the end %d family and %d notables serving, %d spies, %d envoys\n", courts,
           most, family, paid, spies, envoys);
}

void test_court(void) {
    test_seekers();
    test_minister();
    test_director_and_governor();
    test_envoy_and_spy();
    test_loyalty();
    test_years();
}
