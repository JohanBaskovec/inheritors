/* The undying and the mystery: robot bodies, their upkeep and the law, the
 * impatient heir and glitching minds; the Weave's chapters and endings. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "unit_fixtures.h"
#include "config.h"
#include "game.h"
#include "util.h"

static Game g;
static SeasonReport rep;

static int choice_named(const PendingEvent *e, const char *label) {
    for (int c = 0; c < e->choice_count; c++)
        if (!strcmp(e->choices[c].label, label)) return c;
    return -1;
}

static void give_parts(int n) { g.world.tiles[player(&g)->capital].stock[RES_PARTS] = n; }

/* The head dies and comes back in a robot body that keeps the house. */
static int robot_head(unsigned seed) {
    game_new(&g, seed);
    g.event_count = 0;
    player(&g)->credits = 5000;
    give_parts(40);
    int h = player(&g)->head;
    g.people[h].died = g.day;
    handle_death(&g, h, NULL);
    int keep = choice_named(&g.events[0], "A robot body, and keep the house");
    if (keep < 0 || resolve_event(&g, keep)) return -1;
    return h;
}

static void test_bodies(void) {
    game_new(&g, 3);
    g.event_count = 0;
    player(&g)->credits = 5000;
    give_parts(40);
    int h = player(&g)->head;
    g.people[h].died = g.day;
    handle_death(&g, h, NULL);
    int heir = player(&g)->head;
    CHECK(heir != h && g.event_count == 1 && g.events[0].def == EV_FATE, "succession");
    PendingEvent *e = &g.events[0];
    int keep = choice_named(e, "A robot body, and keep the house"), lead = choice_named(e, "A robot body; the heir leads");
    CHECK(e->choice_count == 4 && keep >= 0 && lead >= 0, "four fates");
    CHECK(choice_blocked(&g, keep) == NULL, "%s", choice_blocked(&g, keep));
    g.world.tiles[player(&g)->capital].stock[RES_PARTS] = 5;
    CHECK(choice_blocked(&g, keep) != NULL && strstr(choice_blocked(&g, keep), "machine parts"), "parts first");
    give_parts(40);
    CHECK(resolve_event(&g, keep) == NULL, "a body");
    Person *c = &g.people[h];
    CHECK(alive(c) && is_robot(c) && c->wear == 0 && player(&g)->head == h, "back, and leading");
    CHECK(player(&g)->credits == 5000 - ROBOT_CREDITS && parts_in_store(&g) == 40 - ROBOT_PARTS, "paid: %d credits, %d parts", player(&g)->credits, parts_in_store(&g));
    CHECK(robot_count(&g) == 1, "one undying");
    /* Upkeep: a part a season, or fast wear without one. */
    memset(&rep, 0, sizeof rep);
    robot_season(&g, &rep);
    CHECK(c->wear == ROBOT_WEAR && parts_in_store(&g) == 40 - ROBOT_PARTS - 1, "fed: wear %d", c->wear);
    give_parts(0);
    robot_season(&g, &rep);
    CHECK(c->wear == ROBOT_WEAR + ROBOT_WEAR_UNFED && rep.family_count == 1, "unfed: wear %d", c->wear);
    /* The undying do not die of age. */
    c->born = g.day - 140 * DAYS_PER_YEAR;
    give_parts(1000);
    for (int t = 0; t < 10 * DAYS_PER_YEAR; t++) {
        c->wear = 0;
        g.event_count = 0;
        g.day++;
        family_day(&g, NULL);
    }
    CHECK(alive(c) && player(&g)->head == h, "140 and still here");
    /* A worn-out body fails: the fate card comes again, and the heir leads. */
    give_parts(0);
    c->wear = ROBOT_FAIL_AT - 1;
    g.event_count = 0;
    memset(&rep, 0, sizeof rep);
    robot_season(&g, &rep);
    CHECK(!alive(c) && c->fate == FATE_NONE && player(&g)->head != h, "failed");
    CHECK(g.event_count == 1 && g.events[0].def == EV_FATE && g.events[0].subject == h, "what becomes of them, again");
    /* The heir-leads body. */
    game_new(&g, 3);
    g.event_count = 0;
    player(&g)->credits = 5000;
    give_parts(40);
    h = player(&g)->head;
    g.people[h].died = g.day;
    handle_death(&g, h, NULL);
    heir = player(&g)->head;
    CHECK(resolve_event(&g, choice_named(&g.events[0], "A robot body; the heir leads")) == NULL && is_robot(&g.people[h]) && player(&g)->head == heir, "heir leads");
}

static void test_law(void) {
    int h = robot_head(4);
    CHECK(h >= 0 && player(&g)->head == h, "robot head");
    /* Under limited rights the undying hand the house on. */
    g.laws[LAW_UNDYING] = UNDYING_LIMITED;
    enforce_undying(&g);
    CHECK(player(&g)->head != h && alive(&g.people[h]), "stepped down");
    CHECK(find_heir(&g, player(&g)->head) != h, "the undying don't inherit under limited rights");
    /* No rights: no new bodies, and no command. */
    int unit = spawn_unit(&g, g.player, UNIT_TROOP, player(&g)->capital);
    CHECK(!do_appoint(&g, h, (Post){POST_COMMANDER, (int16_t)unit}) && g.units[unit].leader == h, "a robot body commands under limited rights");
    g.laws[LAW_UNDYING] = UNDYING_NONE;
    enforce_undying(&g);
    CHECK(g.units[unit].leader == -1 && g.people[h].post == POST_NONE, "no command");
    CHECK(can_appoint(&g, g.player, h, (Post){POST_COMMANDER, (int16_t)unit}) != NULL, "none without rights");
    CHECK(robot_blocked(&g) != NULL, "no new bodies");
    g.laws[LAW_UNDYING] = UNDYING_FULL;
    g.laws[LAW_ROBOTICS] = ROBOTICS_LICENSED;
    CHECK(robot_cost(&g) == 1800, "licensed: %d", robot_cost(&g));
    g.laws[LAW_ROBOTICS] = ROBOTICS_BANNED;
    CHECK(robot_blocked(&g) != NULL, "banned");
    /* A dead head under a ban: the body choice is locked, and keeping the house isn't offered under limited rights. */
    game_new(&g, 4);
    g.event_count = 0;
    g.laws[LAW_UNDYING] = UNDYING_LIMITED;
    int k = player(&g)->head;
    g.people[k].died = g.day;
    handle_death(&g, k, NULL);
    CHECK(g.events[0].choice_count == 3 && choice_named(&g.events[0], "A robot body, and keep the house") < 0, "no keeping the house");
    g.laws[LAW_ROBOTICS] = ROBOTICS_BANNED;
    g.event_count = 0;
    k = player(&g)->head;
    g.people[k].died = g.day;
    handle_death(&g, k, NULL);
    int body = choice_named(&g.events[0], "A robot body; the heir leads");
    CHECK(body >= 0 && g.events[0].choices[body].locked[0], "locked by the ban");
    /* The council takes up the law only once you have a robot body. */
    bool undying_motion = false;
    for (unsigned seed = 1; seed <= 30 && !undying_motion; seed++) {
        if (robot_head(seed) < 0) continue;
        for (int t = 0; t < 4 * 12 && !undying_motion; t++) {
            g.event_count = 0;
            give_parts(10);
            g.people[player(&g)->head].wear = 0;
            end_turn(&g);
            for (int e = 0; e < g.event_count; e++) undying_motion |= g.events[e].def == EV_COUNCIL && g.events[e].motion.law == LAW_UNDYING;
        }
    }
    CHECK(undying_motion, "the undying before the council");
}

static void test_cards(void) {
    int h = robot_head(5);
    int heir = find_heir(&g, h);
    CHECK(h >= 0 && heir >= 0, "a robot head and an heir");
    g.event_count = 0;
    CHECK(queue_event(&g, EV_HEIR_IMPATIENT, heir) && g.events[0].choice_count == 3, "the heir waits");
    CHECK(resolve_event(&g, 2) == NULL && has_trait(&g.people[heir], TR_RESENTFUL), "refused: resentful");
    int influence = player(&g)->influence = 20;
    queue_event(&g, EV_HEIR_IMPATIENT, heir);
    CHECK(resolve_event(&g, 2) == NULL && player(&g)->influence == influence - ROBOT_REFUSE_INFLUENCE, "refused again");
    queue_event(&g, EV_HEIR_IMPATIENT, heir);
    CHECK(resolve_event(&g, 0) == NULL && player(&g)->head == heir && is_robot(&g.people[h]), "stepped down");
    /* A worn body glitches; a backup services it. */
    h = robot_head(5);
    g.event_count = 0;
    g.people[h].wear = 50;
    int credits = player(&g)->credits;
    queue_event(&g, EV_MIND_GLITCH, h);
    CHECK(g.events[0].choice_count == 3 && resolve_event(&g, 0) == NULL, "restore");
    CHECK(g.people[h].wear == 50 - ROBOT_RESTORE_WEAR && player(&g)->credits == credits - ROBOT_RESTORE_COST, "serviced: wear %d", g.people[h].wear);
    queue_event(&g, EV_MIND_GLITCH, h);
    CHECK(resolve_event(&g, 2) == NULL && !alive(&g.people[h]) && player(&g)->head != h, "shut down");
    CHECK(g.event_count == 1 && g.events[0].def == EV_FATE, "the fate card again");
    /* The cards come up on their own. */
    int heirs = 0, glitches = 0;
    for (unsigned seed = 1; seed <= 6; seed++) {
        h = robot_head(seed);
        if (h < 0) continue;
        int x = find_heir(&g, h);
        if (x >= 0) g.people[x].born = g.day - 35 * DAYS_PER_YEAR;
        for (int t = 0; t < 200; t++) {
            g.event_count = 0;
            roll_random_event(&g);
            heirs += g.event_count && g.events[0].def == EV_HEIR_IMPATIENT;
            glitches += g.event_count && g.events[0].def == EV_MIND_GLITCH;
        }
    }
    CHECK(heirs > 0 && glitches > 0, "impatient heirs %d, glitches %d", heirs, glitches);
}

/* Runs the mystery's season until a chapter card waits. */
static bool chapter_card(int def) {
    memset(&rep, 0, sizeof rep);
    mystery_season(&g, &rep);
    return g.event_count && g.events[g.event_count - 1].def == def;
}

static void test_chapters(void) {
    game_new(&g, 6);
    g.event_count = 0;
    g.day = 900;
    mystery_season(&g, NULL);
    CHECK(g.mystery.chapter == 0 && g.event_count == 0, "quiet at first");
    g.day = MYSTERY_DREAMS_BY;
    CHECK(chapter_card(EV_DREAMS) && g.mystery.chapter == 1 && rep.weave_count == 1, "dreams by year 6");
    mystery_season(&g, NULL);
    CHECK(g.event_count == 1, "one chapter at a time");
    CHECK(resolve_event(&g, 0) == NULL, "recorded");
    g.day += MYSTERY_VOICE_AFTER;
    mystery_season(&g, NULL);
    CHECK(g.mystery.chapter == 1, "the voice needs a communion or Touched colonists");
    g.weave.communed_day = g.day;
    CHECK(chapter_card(EV_VOICE) && g.mystery.chapter == 2, "the voice");
    g.event_count = 0;
    g.day = MYSTERY_HEART_DAY;
    CHECK(chapter_card(EV_HEART) && g.mystery.chapter == 3 && g.mystery.path == PATH_PARTNERSHIP, "the heart");
    int heart = g.mystery.heart;
    CHECK(heart >= 0 && g.world.tiles[heart].terrain == TERRAIN_FOREST, "under the forest");
    g.world.tiles[heart].explored = 0xff;
    player(&g)->credits = 1000;
    CHECK(can_clear(&g, heart, false) != NULL && strstr(can_clear(&g, heart, false), "heart"), "not with axes");
    g.event_count = 0;
    g.day += MYSTERY_CHOICE_AFTER;
    CHECK(chapter_card(EV_CHOICE) && g.mystery.chapter == 4, "the choice");
    PendingEvent *e = &g.events[0];
    CHECK(e->choice_count == 4 && choice_blocked(&g, 0) && choice_blocked(&g, 2), "covenant and green dream locked");
    CHECK(resolve_event(&g, 3) == NULL && !g.mystery.ending, "not yet");
    g.day += MYSTERY_ASK_AGAIN - 1;
    mystery_season(&g, NULL);
    CHECK(g.event_count == 0, "it waits a year");
    g.day += 1;
    CHECK(chapter_card(EV_CHOICE), "and asks again");
    /* The covenant: trust and a Touched voice. */
    g.weave.regard[g.player] = 45;
    g.people[player(&g)->head].traits |= 1u << TR_TOUCHED;
    g.event_count = 0;
    queue_event(&g, EV_CHOICE, -1);
    CHECK(choice_blocked(&g, 0) == NULL, "%s", choice_blocked(&g, 0));
    CHECK(resolve_event(&g, 0) == NULL && g.mystery.ending == ENDING_COVENANT, "the covenant");
    CHECK(weave_regard(&g, g.player) >= MYSTERY_COVENANT_FLOOR && weave_pact(&g, g.player), "a lasting pact");
    int day = g.day;
    g.day += 3650;
    CHECK(chapter_card(EV_CHOICE) == false && g.mystery.ending_day == day, "the story is told");
    /* What it remembers decides what it asks. */
    CHECK(path_for(10) == PATH_PARTNERSHIP && path_for(MYSTERY_ATONEMENT_AT) == PATH_ATONEMENT && path_for(MYSTERY_RECKONING_AT) == PATH_RECKONING, "paths");
    game_new(&g, 6);
    g.mystery.chapter = 3;
    g.mystery.path = PATH_RECKONING;
    g.event_count = 0;
    g.weave.regard[g.player] = 10;
    mystery_season(&g, NULL);
    CHECK(weave_regard(&g, g.player) == 10 - MYSTERY_RECKONING_HARM, "a reckoning hardens it");
}

static void test_endings(void) {
    /* The last fire. */
    game_new(&g, 8);
    g.event_count = 0;
    g.mystery.chapter = 4;
    g.mystery.heart = -1;
    for (int i = 0; i < world_size(&g.world) && g.mystery.heart < 0; i++)
        if (g.world.tiles[i].terrain == TERRAIN_FOREST && !g.world.tiles[i].building && clan_at(&g, i) < 0) g.mystery.heart = (int16_t)i;
    int heart = g.mystery.heart;
    player(&g)->credits = 1000;
    set_units(&g, 0, -1, 20);
    queue_event(&g, EV_CHOICE, -1);
    CHECK(choice_named(&g.events[0], "Burn the heart") == 1 && resolve_event(&g, 1) == NULL, "burned");
    CHECK(weave_dead(&g) && player(&g)->credits == 1000 - MYSTERY_FIRE_CREDITS && units_of(&g, 0, UNIT_TROOP) == 20 - MYSTERY_FIRE_TROOPS, "it is dead");
    CHECK(g.world.tiles[heart].terrain == TERRAIN_PLAINS && organs(&g, B_NONE, NULL) == 0, "the heart is ash");
    CHECK(can_commune(&g) != NULL && exposure_gain(&g) == 0, "silent, and no spores");
    int forest = forest_count(&g);
    double regard = weave_regard(&g, g.player);
    memset(&rep, 0, sizeof rep);
    weave_season(&g, &rep);
    mystery_season(&g, &rep);
    CHECK(weave_regard(&g, g.player) == regard && forest_count(&g) == forest - MYSTERY_WITHER, "the forest withers: %d -> %d", forest, forest_count(&g));
    int i = -1;
    for (int k = 0; k < world_size(&g.world) && i < 0; k++)
        if (g.world.tiles[k].owner == g.player && !g.world.tiles[k].building) i = k;
    if (i >= 0) {
        g.world.tiles[i].building = B_HARVESTER;
        CHECK(harvest_blocked(&g, i) != NULL, "nothing grows");
    }
    /* The green dream. */
    game_new(&g, 8);
    g.event_count = 0;
    g.mystery.chapter = 4;
    g.weave.exposure = 60;
    g.weave.masks = true;
    double before = weave_regard(&g, g.player);
    queue_event(&g, EV_CHOICE, -1);
    CHECK(choice_blocked(&g, 2) == NULL && resolve_event(&g, 2) == NULL && g.mystery.ending == ENDING_GREEN_DREAM, "breathing with it");
    int touched = 0, family = 0;
    for (int k = 0; k < g.people_count; k++) {
        const Person *c = &g.people[k];
        if (c->household != g.player || !alive(c)) continue;
        family++;
        touched += has_trait(c, TR_TOUCHED);
    }
    CHECK(touched == family && !g.weave.masks && g.weave.touched_colonists > 0, "all Touched: %d of %d", touched, family);
    CHECK(weave_regard(&g, g.player) == fmin(100, before + MYSTERY_DREAM_REGARD), "it rejoices");
}

/* Whole games: the story unfolds, and the undying keep going. */
static void test_years(void) {
    int chapters[5] = {0}, endings = 0, robots = 0;
    for (unsigned seed = 1; seed <= 6; seed++) {
        game_new(&g, seed);
        player(&g)->ai = true;
        for (int t = 0; t < 4 * 25 && !g.over; t++) {
            end_turn(&g);
            /* Answer the cards with the first choice that can be made. */
            for (int guard = 0; g.event_count && guard < 20; guard++) {
                /* Dead heads come back in robot bodies when they can. */
                int pick = g.events[0].def == EV_FATE ? choice_named(&g.events[0], "A robot body, and keep the house") : -1;
                if (pick >= 0 && choice_blocked(&g, pick)) pick = -1;
                for (int c = 0; c < g.events[0].choice_count && pick < 0; c++)
                    if (!choice_blocked(&g, c)) pick = c;
                if (pick < 0) {
                    memmove(g.events, g.events + 1, sizeof(PendingEvent) * (g.event_count - 1));
                    g.event_count--;
                } else {
                    resolve_event(&g, pick);
                }
            }
            give_parts(20);
            if (player(&g)->credits < 1500) player(&g)->credits = 1500;
        }
        /* A house that fell before year 6 never dreamed. */
        if (g.over && g.day <= MYSTERY_DREAMS_BY) continue;
        chapters[g.mystery.chapter]++;
        endings += g.mystery.ending != ENDING_NONE;
        robots += robot_count(&g);
    }
    CHECK(chapters[0] == 0, "the dreams always come");
    printf("  the mystery over 6 maps x 25 years: chapters reached %d/%d/%d/%d/%d, %d endings; %d robot bodies at the end\n", chapters[0], chapters[1], chapters[2],
           chapters[3], chapters[4], endings, robots);
}

void test_undying(void) {
    test_bodies();
    test_law();
    test_cards();
    test_chapters();
    test_endings();
    test_years();
}
