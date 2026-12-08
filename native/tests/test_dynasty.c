/* The family: founding, succession, births, cards and the head's effects. */
#include <stdbool.h>
#include <string.h>

#include "check.h"
#include "game.h"

static Game g, other;

/* A living person with the given age (in years) in the player's household. */
static int add_member(int sex, int age, int parent_a, int parent_b) {
    Person p;
    memset(&p, 0, sizeof p);
    snprintf(p.name, sizeof p.name, "%s", NAMES[sex][g.people_count % NAMES_PER_SEX]);
    p.sex = (uint8_t)sex;
    p.house = 0;
    p.household = 0;
    p.born = g.day - age * DAYS_PER_YEAR;
    p.died = NOT_DEAD;
    p.employer = -1;
    p.seeking = -1;
    p.parents[0] = (int16_t)parent_a;
    p.parents[1] = (int16_t)parent_b;
    p.spouse = NOBODY;
    p.education = -1;
    p.educated = age >= ADULT_AGE;
    return add_person(&g, &p);
}

/* An empty book: just the head and their spouse, no children. */
static void couple(uint32_t seed) {
    game_new(&g, seed);
    g.people_count = 0;
    g.event_count = 0;
    int a = add_member(SEX_F, 40, NOBODY, NOBODY);
    int b = add_member(SEX_M, 41, NOBODY, NOBODY);
    g.people[a].spouse = (int16_t)b;
    g.people[b].spouse = (int16_t)a;
    g.factions[0].head = a;
}

static int count_events(int def) {
    int n = 0;
    for (int k = 0; k < g.event_count; k++) n += g.events[k].def == def;
    return n;
}

static void test_founding(void) {
    for (uint32_t seed = 1; seed <= 20; seed++) {
        game_new(&g, seed);
        const Person *head = head_of(&g, 0);
        CHECK(head && g.factions[0].head == 0, "seed %u: a head", seed);
        if (!head) continue;
        int age = age_of(head, g.day);
        CHECK(age >= FOUND_HEAD_AGE_MIN && age <= FOUND_HEAD_AGE_MAX, "seed %u: head age %d", seed, age);
        CHECK(head->spouse == 1 && g.people[1].spouse == 0 && g.people[1].sex != head->sex, "seed %u: married", seed);
        /* The player's family comes first in the book, the rival houses' after. */
        int fam = 0;
        while (fam < g.people_count && g.people[fam].household == 0) fam++;
        int children = fam - 2;
        CHECK(children >= FOUND_CHILDREN_MIN && children <= FOUND_CHILDREN_MAX, "seed %u: %d children", seed, children);
        for (int k = 2; k < fam; k++) {
            const Person *c = &g.people[k];
            CHECK(c->parents[0] == 0 && c->parents[1] == 1, "seed %u: child %d's parents", seed, k);
            CHECK(age_of(c, g.day) <= age_of(&g.people[1], g.day) - 20 || age_of(c, g.day) <= age - 20, "seed %u: child age", seed);
            if (k > 2) CHECK(age_of(c, g.day) <= age_of(&g.people[k - 1], g.day), "seed %u: eldest first", seed);
            CHECK(c->educated == (age_of(c, g.day) >= ADULT_AGE), "seed %u: education by age", seed);
            for (int j = 0; j < k; j++) CHECK(strcmp(c->name, g.people[j].name) != 0, "seed %u: names differ", seed);
        }
        for (int k = 0; k < g.people_count; k++) {
            const Person *c = &g.people[k];
            if (c->notable) continue;
            CHECK(alive(c) && c->house == c->household && (k < fam) == (c->household == 0), "seed %u: in the house", seed);
            CHECK(c->belief >= 0 && c->belief < AGENDA_COUNT, "seed %u: a belief", seed);
            for (int t = 0; t < TRAIT_COUNT; t++)
                if (has_trait(c, t) && TRAITS[t].opposite != TRAIT_NONE)
                    CHECK(!has_trait(c, TRAITS[t].opposite), "seed %u: no opposite traits", seed);
            for (int x = 0; x < GENE_COUNT; x++) CHECK(c->genes[x] < GENE_RANGES[x], "seed %u: genes", seed);
        }
        CHECK(g.chronicle_count == 1 && strstr(chronicle_at(&g, 0)->text, head->name), "seed %u: the landing is written down", seed);
        CHECK(strncmp(g.factions[0].name, "House ", 6) == 0, "house name %s", g.factions[0].name);
        char name[48];
        full_name(&g, head, name, sizeof name);
        CHECK(strstr(name, family_name(&g, 0)) && !strstr(name, "House"), "full name %s", name);
    }
}

static void test_heirs(void) {
    couple(1);
    int c1 = add_member(SEX_M, 14, 0, 1);  /* eldest */
    int c2 = add_member(SEX_F, 12, 0, 1);
    CHECK(find_heir(&g, 0) == c1, "eldest child: %d", find_heir(&g, 0));
    /* The eldest died, leaving a child: the claim passes down that line. */
    int grandchild = add_member(SEX_F, 1, c1, NOBODY);
    g.people[c1].died = g.day;
    CHECK(find_heir(&g, 0) == grandchild, "grandchild through the eldest: %d", find_heir(&g, 0));
    g.people[grandchild].died = g.day;
    CHECK(find_heir(&g, 0) == c2, "then the next child: %d", find_heir(&g, 0));
    /* No children: siblings through the parents. */
    couple(2);
    int mother = add_member(SEX_F, 70, NOBODY, NOBODY);
    g.people[0].parents[0] = (int16_t)mother;
    int sister = add_member(SEX_F, 35, mother, NOBODY);
    CHECK(find_heir(&g, 0) == sister, "sibling: %d", find_heir(&g, 0));
    /* Only a spouse left: not of the blood, no heir... */
    couple(3);
    g.people[1].house = HOUSE_COLONY;
    CHECK(find_heir(&g, 0) == -1, "a married-in spouse doesn't inherit");
    /* ...unless of the blood. */
    g.people[1].house = 0;
    CHECK(find_heir(&g, 0) == 1, "a cousin of the blood inherits");
    /* Someone who left the household doesn't. */
    couple(4);
    g.people[1].house = HOUSE_COLONY;
    int away = add_member(SEX_M, 20, 0, 1);
    g.people[away].household = 1;
    CHECK(find_heir(&g, 0) == -1, "moved away");
}

static void test_succession(void) {
    couple(5);
    int heir = add_member(SEX_F, 20, 0, 1);
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    g.people[0].died = g.day;
    handle_death(&g, 0, &rep);
    CHECK(g.factions[0].head == heir && !g.over, "heir leads: %d", g.factions[0].head);
    CHECK(rep.family_count == 2, "death and succession in the news: %d", rep.family_count);
    CHECK(g.event_count == 1 && g.events[0].def == EV_FATE && g.events[0].heir == heir, "a fate card");
    CHECK(strcmp(g.events[0].title, "Succession") == 0, "%s", g.events[0].title);
    /* Upload the mind: costs credits, and the mind advises. */
    HouseEffects before, after;
    house_effects(&g, 0, &before);
    int credits = player(&g)->credits;
    g.people[0].skills[SK_INDUSTRY] = 10;
    CHECK(resolve_event(&g, 1) == NULL, "uploaded");
    CHECK(player(&g)->credits == credits - UPLOAD_COST, "paid for the upload");
    CHECK(g.people[0].fate == FATE_UPLOADED && g.event_count == 0, "fate set");
    house_effects(&g, 0, &after);
    CHECK(after.skills[SK_INDUSTRY] >= before.skills[SK_INDUSTRY] + 5 || after.skills[SK_INDUSTRY] == MAX_SKILL + 5,
          "advisor adds half: %d -> %d", before.skills[SK_INDUSTRY], after.skills[SK_INDUSTRY]);
    /* Uploading is refused without the credits. */
    couple(6);
    add_member(SEX_F, 20, 0, 1);
    g.people[1].died = g.day; /* the spouse: not the head */
    handle_death(&g, 1, NULL);
    CHECK(g.factions[0].head == 0 && g.event_count == 1 && g.events[0].heir == -1, "a spouse's death");
    player(&g)->credits = 10;
    CHECK(choice_blocked(&g, 1) != NULL && resolve_event(&g, 1) != NULL && g.event_count == 1, "can't afford to upload");
    CHECK(resolve_event(&g, 0) == NULL && g.people[1].fate == FATE_GONE, "let go");
    /* The line ends. */
    couple(7);
    g.people[1].house = HOUSE_COLONY;
    g.people[0].died = g.day;
    handle_death(&g, 0, NULL);
    CHECK(g.over && strstr(g.over_reason, "line has ended"), "game over: %s", g.over_reason);
    int turn = g.turn;
    end_turn(&g);
    CHECK(g.turn == turn, "no more seasons");
}

static void test_births_and_coming_of_age(void) {
    couple(8);
    g.people[0].born = g.day - 25 * DAYS_PER_YEAR;
    g.people[1].born = g.day - 26 * DAYS_PER_YEAR;
    int born = 0;
    for (int day = 0; day < 10 * DAYS_PER_YEAR && !born; day++) {
        SeasonReport rep;
        memset(&rep, 0, sizeof rep);
        g.day++;
        family_day(&g, &rep);
        born = g.people_count > 2;
        if (born) CHECK(rep.family_count >= 1 && strstr(rep.family[rep.family_count - 1], "was born"), "birth news");
    }
    CHECK(born, "a child within ten years");
    if (born) {
        const Person *c = &g.people[2];
        CHECK(c->parents[0] >= 0 && c->parents[1] >= 0 && c->house == 0 && c->household == 0 && !c->educated, "the child");
    }
    /* At 16 a child gets a teacher card. */
    couple(9);
    int child = add_member(SEX_M, 15, 0, 1);
    g.people[child].born = g.day + 1 - ADULT_AGE * DAYS_PER_YEAR;
    g.day++;
    SeasonReport rep;
    memset(&rep, 0, sizeof rep);
    for (int k = 0; k < 2; k++) g.people[k].born = g.day - 30 * DAYS_PER_YEAR - 1; /* no birthdays, deaths are rare */
    family_day(&g, &rep);
    CHECK(age_of(&g.people[child], g.day) == ADULT_AGE && age_of(&g.people[child], g.day - 1) == ADULT_AGE - 1, "sixteen today");
    CHECK(count_events(EV_EDUCATION) == 1, "a teacher card");
    int e = -1;
    for (int k = 0; k < g.event_count; k++)
        if (g.events[k].def == EV_EDUCATION) e = k;
    if (e == 0) {
        Choice *scholar = &g.events[0].choices[4];
        CHECK(g.events[0].choice_count == EDUCATION_COUNT && scholar->percent == EDUCATION_TRAIT_PERCENT, "six teachers");
        scholar->roll = 0.1; /* force the trait */
        int science = g.people[child].skills[SK_SCIENCE];
        CHECK(resolve_event(&g, 4) == NULL, "taught");
        const Person *c = &g.people[child];
        CHECK(c->educated && c->education == 4, "a scholar");
        CHECK(c->skills[SK_SCIENCE] == science + EDUCATION_SKILL, "science +4");
        CHECK(has_trait(c, TR_BRILLIANT), "the chance came through");
    }
}

static void test_cards(void) {
    /* Illness: the roll decides. */
    couple(10);
    PendingEvent *e = queue_event(&g, EV_ILLNESS, 1);
    CHECK(e && e->choice_count == 2, "illness card");
    e->choices[1].roll = 0.99;
    char text[256];
    describe_choice(&g, e, &e->choices[0], text, sizeof text);
    CHECK(strstr(text, "credits") && strstr(text, "chance"), "described: %s", text);
    CHECK(resolve_event(&g, 1) == NULL && !alive(&g.people[1]), "died of the fever");
    CHECK(count_events(EV_FATE) == 1, "and a fate card");
    couple(10);
    e = queue_event(&g, EV_ILLNESS, 0);
    e->choices[0].roll = 0.5;
    int credits = player(&g)->credits;
    CHECK(resolve_event(&g, 0) == NULL && alive(&g.people[0]) && player(&g)->credits == credits - 150, "the doctors saved her");
    /* The head dies of illness: succession. */
    couple(11);
    int heir = add_member(SEX_M, 18, 0, 1);
    e = queue_event(&g, EV_ILLNESS, 0);
    e->choices[1].roll = 0.99;
    resolve_event(&g, 1);
    CHECK(g.factions[0].head == heir, "succession after an illness");
    /* Proposal: a spouse joins the house. */
    couple(12);
    int single = add_member(SEX_F, 22, 0, 1);
    credits = player(&g)->credits;
    CHECK(can_seek_match(&g, 0) != NULL, "already married");
    CHECK(do_seek_match(&g, single) == NULL && player(&g)->credits == credits - MATCHMAKER_FEE, "a matchmaker");
    CHECK(count_events(EV_PROPOSAL) == 1 && can_seek_match(&g, single) != NULL, "one proposal at a time");
    Person suitor = g.events[0].suitor;
    CHECK(suitor.sex == SEX_M && suitor.house == HOUSE_COLONY && age_of(&suitor, g.day) >= ADULT_AGE, "a suitor");
    int count = g.people_count;
    CHECK(resolve_event(&g, 0) == NULL && g.people_count == count + 1, "accepted");
    CHECK(g.people[single].spouse == count && g.people[count].spouse == single && g.people[count].household == 0, "married");
    /* A festival: food and mood. */
    couple(13);
    int stock[RES_COUNT];
    total_stock(&g, 0, stock);
    int mood = player(&g)->mood;
    queue_event(&g, EV_FESTIVAL, -1);
    resolve_event(&g, 0);
    int after[RES_COUNT];
    total_stock(&g, 0, after);
    CHECK(after[RES_FOOD] == stock[RES_FOOD] - 15 || (stock[RES_FOOD] < 15 && after[RES_FOOD] == 0), "food eaten");
    CHECK(player(&g)->mood == (mood + 15 > 100 ? 100 : mood + 15), "mood up");
    /* The queue has room for six. */
    couple(14);
    for (int k = 0; k < EVENT_QUEUE + 2; k++) queue_event(&g, EV_STRIKE, -1);
    CHECK(g.event_count == EVENT_QUEUE, "queue full");
}

static void test_head_effects(void) {
    couple(15);
    Person *h = &g.people[0];
    memset(h->skills, 0, sizeof h->skills);
    h->traits = 0;
    HouseEffects fx;
    house_effects(&g, 0, &fx);
    CHECK(fx.build_factor == 1 && fx.sell_factor == 1 && fx.buy_factor == 1 && fx.upgrade_factor == 1 && fx.mood == 0, "nothing");
    h->skills[SK_INDUSTRY] = 10;
    h->skills[SK_TRADE] = 10;
    h->traits = 1u << TR_KIND;
    house_effects(&g, 0, &fx);
    CHECK(fx.build_factor > 0.79 && fx.build_factor < 0.81, "industry 10: 20%% off: %f", fx.build_factor);
    CHECK(fx.sell_factor > 1.09 && fx.sell_factor < 1.11, "trade 10: sell 10%% higher");
    CHECK(fx.mood == TRAITS[TR_KIND].mood, "kind head: mood %d", fx.mood);
    h->skills[SK_INDUSTRY] = 20;
    house_effects(&g, 0, &fx);
    CHECK(fx.build_factor > 0.69 && fx.build_factor < 0.71, "capped at 30%%");
    /* Effective skills include traits and stay in range. */
    h->skills[SK_DIPLOMACY] = 19;
    h->traits = 1u << TR_CHARISMATIC;
    int s[SKILL_COUNT];
    effective_skills(h, s);
    CHECK(s[SK_DIPLOMACY] == MAX_SKILL, "clamped: %d", s[SK_DIPLOMACY]);
}

/* Answers the first card with the first choice the house can afford. */
static void answer(Game *x) {
    int pick = 0;
    while (pick < x->events[0].choice_count - 1 && choice_blocked(x, pick)) pick++;
    if (resolve_event(x, pick)) x->event_count--, memmove(x->events, x->events + 1, sizeof x->events[0] * x->event_count);
}

static void test_seasons_run(void) {
    /* A long game without the player: the family lives, dies and carries on, and the same seed plays the same. */
    game_new(&g, 77);
    game_new(&other, 77);
    for (int season = 0; season < 200 && !g.over; season++) {
        while (g.event_count) answer(&g);
        while (other.event_count) answer(&other);
        end_turn(&g);
        end_turn(&other);
    }
    CHECK(memcmp(&g, &other, sizeof g) == 0, "same seed, same family");
    int dead = 0;
    for (int k = 0; k < g.people_count; k++) dead += !alive(&g.people[k]);
    CHECK(dead > 0, "fifty years: someone died");
    CHECK(g.over || alive(head_of(&g, 0)), "a living head or the end");
    CHECK(g.chronicle_count > 3, "a chronicle: %d", g.chronicle_count);
}

void test_dynasty(void) {
    test_founding();
    test_heirs();
    test_succession();
    test_births_and_coming_of_age();
    test_cards();
    test_head_effects();
    test_seasons_run();
}
