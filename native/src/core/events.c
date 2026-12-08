/* Event cards (src/data/events.ts and src/sim/events.ts in the TypeScript
 * game). Each card says what happened and offers choices whose effects are
 * shown before the player picks; random outcomes are rolled when the card is
 * made, so a seed always plays out the same. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

#define MINUS "\xe2\x88\x92"

static int rand_int(Game *g, int n) { return n > 0 ? (int)floor(game_rand(g) * n) % n : 0; }
static double roll(Game *g) { return js_round(game_rand(g) * 1000) / 1000; }

static Choice *add_choice(PendingEvent *e, const char *label) {
    Choice *c = &e->choices[e->choice_count++];
    snprintf(c->label, sizeof c->label, "%s", label);
    return c;
}

static void add_effect(Choice *c, Effect x) {
    if (c->effect_count < CHOICE_EFFECTS) c->effects[c->effect_count++] = x;
}

static void traits_text(const Person *c, char *out, int n) {
    out[0] = 0;
    for (int t = 0; t < TRAIT_COUNT; t++) {
        if (!has_trait(c, t)) continue;
        int len = (int)strlen(out);
        snprintf(out + len, n - len, "%s%c%s", len ? ", " : "", TRAITS[t].name[0] + ('a' - 'A'), TRAITS[t].name + 1);
    }
    if (!out[0]) snprintf(out, n, "unremarkable");
}

static int best_skill(const Person *c) {
    int s[SKILL_COUNT], best = 0;
    effective_skills(c, s);
    for (int k = 1; k < SKILL_COUNT; k++)
        if (s[k] > s[best]) best = k;
    return best;
}

static bool family_member(const Game *g, int k) {
    const Person *c = &g->people[k];
    return c->household == g->player && alive(c);
}

/* --- The cards ---------------------------------------------------------------------- */

static void make_education(Game *g, PendingEvent *e) {
    const Person *c = &g->people[e->subject];
    char name[48];
    full_name(g, c, name, sizeof name);
    snprintf(e->title, sizeof e->title, "%s comes of age", c->name);
    snprintf(e->text, sizeof e->text, "%s turns %d. Who will teach %s?", name, ADULT_AGE, c->sex == SEX_F ? "her" : "him");
    for (int k = 0; k < EDUCATION_COUNT; k++) {
        const EducationDef *d = &EDUCATION[k];
        Choice *ch = add_choice(e, d->label);
        add_effect(ch, (Effect){.kind = EF_EDUCATE, .who = (int16_t)e->subject, .what = (int16_t)k});
        add_effect(ch, (Effect){.kind = EF_SKILL, .who = (int16_t)e->subject, .what = (int16_t)d->skill, .amount = EDUCATION_SKILL});
        add_effect(ch, (Effect){.kind = EF_TRAIT, .branch = BRANCH_SUCCESS, .who = (int16_t)e->subject, .what = (int16_t)d->trait});
        ch->percent = EDUCATION_TRAIT_PERCENT;
        ch->roll = roll(g);
        char trait[24];
        snprintf(trait, sizeof trait, "%s", TRAITS[d->trait].name);
        trait[0] = (char)(trait[0] + ('a' - 'A'));
        snprintf(ch->success, sizeof ch->success, "%s becomes %s", c->name, trait);
        snprintf(ch->failure, sizeof ch->failure, "no new trait");
    }
}

static void make_illness(Game *g, PendingEvent *e) {
    const Person *c = &g->people[e->subject];
    char name[48];
    full_name(g, c, name, sizeof name);
    double r = roll(g);
    int age = age_of(c, g->day);
    int doctors = age > 70 ? 75 : 95, rest = age > 70 ? 45 : 75;
    snprintf(e->title, sizeof e->title, "%s falls ill", c->name);
    snprintf(e->text, sizeof e->text, "A fever has taken %s, %d. The colony's doctors are few and expensive.", name, age);
    int percents[2] = {doctors, rest};
    const char *labels[2] = {"Hire the best doctors", "Rest and hope"};
    for (int k = 0; k < 2; k++) {
        Choice *ch = add_choice(e, labels[k]);
        if (k == 0) add_effect(ch, (Effect){.kind = EF_CREDITS, .amount = -150});
        add_effect(ch, (Effect){.kind = EF_DIE, .branch = BRANCH_FAILURE, .who = (int16_t)e->subject});
        ch->percent = percents[k];
        ch->roll = r;
        snprintf(ch->success, sizeof ch->success, "%s recovers", c->name);
        snprintf(ch->failure, sizeof ch->failure, "%s dies", c->name);
    }
}

static void make_proposal(Game *g, PendingEvent *e) {
    const Person *c = &g->people[e->subject];
    suitor_for(g, e->subject, &e->suitor);
    char name[48], traits[96];
    full_name(g, c, name, sizeof name);
    traits_text(&e->suitor, traits, sizeof traits);
    snprintf(e->title, sizeof e->title, "A match in the colony");
    snprintf(e->text, sizeof e->text,
             "One of the colony's notable families proposes %s, %d, %s, as a spouse for %s. The colony's best are specialists: a "
             "match brings their gifts into the house.",
             e->suitor.name, age_of(&e->suitor, g->day), traits, name);
    Choice *yes = add_choice(e, "Accept the match");
    add_effect(yes, (Effect){.kind = EF_MARRY, .who = (int16_t)e->subject});
    Choice *no = add_choice(e, "Decline politely");
    snprintf(no->note, sizeof no->note, "Nothing changes");
}

static void make_strike(Game *g, PendingEvent *e) {
    (void)g;
    snprintf(e->title, sizeof e->title, "Miners demand better pay");
    snprintf(e->text, sizeof e->text, "The mine crews put down their tools. They want a share of what the alloy sells for.");
    Choice *pay = add_choice(e, "Pay them");
    add_effect(pay, (Effect){.kind = EF_CREDITS, .amount = -120});
    add_effect(pay, (Effect){.kind = EF_MOOD, .amount = 12});
    Choice *refuse = add_choice(e, "Refuse");
    add_effect(refuse, (Effect){.kind = EF_MOOD, .amount = -12});
}

static void make_festival(Game *g, PendingEvent *e) {
    (void)g;
    snprintf(e->title, sizeof e->title, "A harvest festival");
    snprintf(e->text, sizeof e->text, "The colonists ask to hold a feast under the alien sky.");
    Choice *hold = add_choice(e, "Hold the festival");
    add_effect(hold, (Effect){.kind = EF_GOODS, .what = RES_FOOD, .amount = -15});
    add_effect(hold, (Effect){.kind = EF_MOOD, .amount = 15});
    Choice *save = add_choice(e, "Save the food");
    add_effect(save, (Effect){.kind = EF_MOOD, .amount = -3});
}

static void make_prodigy(Game *g, PendingEvent *e) {
    const Person *c = &g->people[e->subject];
    static const int SOME[4] = {SK_INDUSTRY, SK_TRADE, SK_DIPLOMACY, SK_SCIENCE};
    int skill = game_rand(g) < 0.5 ? best_skill(c) : SOME[rand_int(g, 4)];
    snprintf(e->title, sizeof e->title, "%s shows promise", c->name);
    snprintf(e->text, sizeof e->text, "%s, %d, has a gift for %s. A tutor from the colony could nurture it.", c->name, age_of(c, g->day),
             SKILLS[skill].lower);
    Choice *tutor = add_choice(e, "Hire a tutor");
    add_effect(tutor, (Effect){.kind = EF_CREDITS, .amount = -60});
    add_effect(tutor, (Effect){.kind = EF_SKILL, .who = (int16_t)e->subject, .what = (int16_t)skill, .amount = 2});
    Choice *play = add_choice(e, "Let them play");
    snprintf(play->note, sizeof play->note, "Nothing changes");
}

static void make_inventor(Game *g, PendingEvent *e) {
    snprintf(e->title, sizeof e->title, "A colonist with ideas");
    snprintf(e->text, sizeof e->text,
             "A smelter hand has sketched a better furnace on the back of a ration card. She asks to work for the house directly.");
    Choice *take = add_choice(e, "Take her on");
    add_effect(take, (Effect){.kind = EF_CREDITS, .amount = -80});
    add_effect(take, (Effect){.kind = EF_SKILL, .who = (int16_t)player(g)->head, .what = SK_INDUSTRY, .amount = 1});
    Choice *back = add_choice(e, "Send her back to work");
    add_effect(back, (Effect){.kind = EF_MOOD, .amount = -2});
}

static void make_ancestor(Game *g, PendingEvent *e) {
    const Person *a = &g->people[e->subject];
    char name[48];
    full_name(g, a, name, sizeof name);
    snprintf(e->title, sizeof e->title, "%s wants more", a->name);
    snprintf(e->text, sizeof e->text,
             "The uploaded mind of %s complains that its servers run hot and slow. \"I gave this house my life. Give me memory.\"", name);
    Choice *buy = add_choice(e, "Buy more processing power");
    add_effect(buy, (Effect){.kind = EF_CREDITS, .amount = -70});
    Choice *no = add_choice(e, "Refuse");
    add_effect(no, (Effect){.kind = EF_SKILL, .who = (int16_t)e->subject, .what = (int16_t)best_skill(a), .amount = -1});
    snprintf(no->note, sizeof no->note, "%s's mind degrades a little", a->name);
}

/* --- The other houses ------------------------------------------------------------------------ */

static void make_gift(Game *g, PendingEvent *e) {
    int f = e->subject;
    const char *h = g->factions[f].name;
    snprintf(e->title, sizeof e->title, "A gift from %s", h);
    snprintf(e->text, sizeof e->text, "%s sends a crate of credit chips \"in friendship\". Accepting puts you in their debt; returning it honours them.", h);
    Choice *take = add_choice(e, "Accept the gift");
    add_effect(take, (Effect){.kind = EF_CREDITS, .amount = 100});
    add_effect(take, (Effect){.kind = EF_OPINION, .who = (int16_t)f, .amount = 3});
    Choice *back = add_choice(e, "Return it with thanks");
    add_effect(back, (Effect){.kind = EF_OPINION, .who = (int16_t)f, .amount = 10});
}

static void make_insult(Game *g, PendingEvent *e) {
    int f = e->subject;
    const char *h = g->factions[f].name;
    snprintf(e->title, sizeof e->title, "%s mocks your house", h);
    snprintf(e->text, sizeof e->text, "At the council table, %s calls your family \"squatters with a generator\".", h);
    Choice *pay = add_choice(e, "Send compensation for old grievances");
    add_effect(pay, (Effect){.kind = EF_CREDITS, .amount = -100});
    add_effect(pay, (Effect){.kind = EF_OPINION, .who = (int16_t)f, .amount = 15});
    Choice *answer = add_choice(e, "Answer in kind");
    add_effect(answer, (Effect){.kind = EF_OPINION, .who = (int16_t)f, .amount = -5});
    add_effect(answer, (Effect){.kind = EF_MOOD, .amount = 4});
}

static void make_smear(Game *g, PendingEvent *e) {
    int f = e->subject;
    snprintf(e->title, sizeof e->title, "Whispers in the colony");
    snprintf(e->text, sizeof e->text, "Agents of %s are telling the colonists your family hoards food while they go hungry.", g->factions[f].name);
    Choice *feast = add_choice(e, "Answer with a feast");
    add_effect(feast, (Effect){.kind = EF_CREDITS, .amount = -60});
    add_effect(feast, (Effect){.kind = EF_MOOD, .amount = 4});
    Choice *ignore = add_choice(e, "Ignore it");
    add_effect(ignore, (Effect){.kind = EF_MOOD, .amount = -8});
    Choice *back = add_choice(e, "Pay them back in kind");
    add_effect(back, (Effect){.kind = EF_INFLUENCE, .amount = -8});
    add_effect(back, (Effect){.kind = EF_RIVAL, .who = (int16_t)f, .what = RIVAL_SCANDAL, .amount = RUMOUR_DAYS});
    add_effect(back, (Effect){.kind = EF_OPINION, .who = (int16_t)f, .amount = -10});
}

/* The fire takes a third of the good you hold most of. */
static void make_arson(Game *g, PendingEvent *e) {
    int f = e->subject;
    int stock[RES_COUNT], res = 0;
    total_stock(g, g->player, stock);
    for (int r = 1; r < RES_COUNT; r++)
        if (stock[r] > stock[res]) res = r;
    int lost = imax(1, (int)js_round(stock[res] / 3.0));
    const char *h = g->factions[f].name;
    snprintf(e->title, sizeof e->title, "Fire in the stores");
    snprintf(e->text, sizeof e->text, "A fire has burned %d %s in your stores. The guards saw a %s badge in the smoke.", lost, RESOURCES[res].lower, h);
    Effect burn = {.kind = EF_GOODS, .what = (int16_t)res, .amount = -lost};
    Choice *look = add_choice(e, "Investigate");
    add_effect(look, burn);
    add_effect(look, (Effect){.kind = EF_CREDITS, .amount = -40});
    add_effect(look, (Effect){.kind = EF_PROOF, .branch = BRANCH_SUCCESS, .who = (int16_t)f});
    look->percent = 50;
    look->roll = roll(g);
    snprintf(look->success, sizeof look->success, "proof: a claim on %s", h);
    snprintf(look->failure, sizeof look->failure, "the trail goes cold");
    Choice *move_on = add_choice(e, "Rebuild and move on");
    add_effect(move_on, burn);
}

static void make_none(Game *g, PendingEvent *e) { (void)g, (void)e; }

/* --- The Vael ------------------------------------------------------------------------------ */

/* A card from a clan shows you where its village is. */
static void reveal_village(Game *g, int c) {
    World *w = &g->world;
    for (int i = 0; i < world_size(w); i++)
        if (hex_distance_i(i, g->clans[c].village, w->width) <= 1) w->tiles[i].explored |= (uint8_t)(1u << g->player);
}

static const char *clan_leader(const Game *g, int c) { return g->clans[c].head >= 0 ? g->people[g->clans[c].head].name : "their leader"; }

static void make_clan_raid(Game *g, PendingEvent *e) {
    int c = e->subject;
    reveal_village(g, c);
    int stock[RES_COUNT];
    total_stock(g, g->player, stock);
    int taken = imin(stock[RES_FOOD], CLAN_RAID_TAKE);
    int odds = imin(85, 40 + units_of(g, g->player, -1) * 5);
    const char *name = g->clans[c].name;
    snprintf(e->title, sizeof e->title, "Raiders from %s", name);
    snprintf(e->text, sizeof e->text, "Vael from %s came out of the forest at night and are carrying off your stores. Their leader %s has sent no word.", name,
             clan_leader(g, c));
    Choice *fight = add_choice(e, "Drive them off");
    add_effect(fight, (Effect){.kind = EF_TROOPS, .amount = -1});
    add_effect(fight, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = -5});
    add_effect(fight, (Effect){.kind = EF_GOODS, .branch = BRANCH_FAILURE, .what = RES_FOOD, .amount = -taken});
    fight->percent = odds;
    fight->roll = roll(g);
    snprintf(fight->success, sizeof fight->success, "they flee empty-handed");
    snprintf(fight->failure, sizeof fight->failure, "they get away with %d food", taken);
    Choice *pay = add_choice(e, "Pay them to leave");
    add_effect(pay, (Effect){.kind = EF_CREDITS, .amount = -80});
    add_effect(pay, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = 8});
    Choice *let = add_choice(e, "Let them take it");
    add_effect(let, (Effect){.kind = EF_GOODS, .what = RES_FOOD, .amount = -taken});
    add_effect(let, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = 3});
}

static void make_clan_beasts(Game *g, PendingEvent *e) {
    int c = e->subject;
    reveal_village(g, c);
    const char *name = g->clans[c].name;
    snprintf(e->title, sizeof e->title, "%s asks for help", clan_title(g, c));
    snprintf(e->text, sizeof e->text, "Beasts the Weave did not grow are hunting near the village of %s. %s asks whether your house will stand with them.", name,
             clan_leader(g, c));
    Choice *troops = add_choice(e, "Send troops");
    add_effect(troops, (Effect){.kind = EF_TROOPS, .amount = -2});
    add_effect(troops, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = 20});
    Choice *arms = add_choice(e, "Send weapons");
    add_effect(arms, (Effect){.kind = EF_CREDITS, .amount = -70});
    add_effect(arms, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = 10});
    Choice *no = add_choice(e, "It is not our fight");
    add_effect(no, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = -10});
}

static bool young_member(const Game *g, int k) {
    int age = age_of(&g->people[k], g->day);
    return family_member(g, k) && g->people[k].fate == FATE_NONE && age >= 10 && age < 30 && !has_trait(&g->people[k], TR_TOUCHED);
}

/* An elder takes a young member of the family into the forest: they come back
 * Touched, which (until the spores are ported) is how a family finds a voice for an alliance. */
static void make_clan_teacher(Game *g, PendingEvent *e) {
    int c = e->subject;
    reveal_village(g, c);
    int list[PEOPLE_MAX], n = 0;
    for (int k = 0; k < g->people_count; k++)
        if (young_member(g, k)) list[n++] = k;
    int pupil = n ? list[rand_int(g, n)] : player(g)->head;
    e->heir = pupil;
    const char *name = g->clans[c].name, *who = g->people[pupil].name;
    snprintf(e->title, sizeof e->title, "An elder of %s", name);
    snprintf(e->text, sizeof e->text, "An elder of %s offers to take %s into the forest for three months, to learn how the Vael live with the Weave. They will come back changed.",
             name, who);
    Choice *go = add_choice(e, "Let them go");
    add_effect(go, (Effect){.kind = EF_SKILL, .who = (int16_t)pupil, .what = SK_SCIENCE, .amount = 1});
    add_effect(go, (Effect){.kind = EF_SKILL, .who = (int16_t)pupil, .what = SK_DIPLOMACY, .amount = 1});
    add_effect(go, (Effect){.kind = EF_TRAIT, .who = (int16_t)pupil, .what = TR_TOUCHED});
    add_effect(go, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = 10});
    Choice *no = add_choice(e, "Thank them, and refuse");
    add_effect(no, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = -3});
}

static void make_clan_healers(Game *g, PendingEvent *e) {
    int c = e->subject;
    reveal_village(g, c);
    snprintf(e->title, sizeof e->title, "Healers from %s", g->clans[c].name);
    snprintf(e->text, sizeof e->text, "%s has sent healers with baskets of glowing caps. \"For your sick,\" they say. \"The forest offers.\"", clan_leader(g, c));
    Choice *welcome = add_choice(e, "Welcome them");
    add_effect(welcome, (Effect){.kind = EF_MOOD, .amount = 6});
    add_effect(welcome, (Effect){.kind = EF_GOODS, .what = RES_MEDICINE, .amount = 3});
    add_effect(welcome, (Effect){.kind = EF_CLAN, .who = (int16_t)c, .amount = 5});
    Choice *only = add_choice(e, "Accept the medicine only");
    add_effect(only, (Effect){.kind = EF_GOODS, .what = RES_MEDICINE, .amount = 3});
}

/* --- The Weave ------------------------------------------------------------------------------ */

static void building_lower(const Game *g, int index, char *out, int n) {
    snprintf(out, n, "%s", BUILDINGS[g->world.tiles[index].building].name);
    if (out[0] >= 'A' && out[0] <= 'Z') out[0] = (char)(out[0] + 32);
}

static void make_spore_storm(Game *g, PendingEvent *e) {
    (void)g;
    snprintf(e->title, sizeof e->title, "A spore storm");
    snprintf(e->text, sizeof e->text, "The forest exhales. A glittering fog rolls over the colony, and the colonists cough and dream strange dreams.");
    add_effect(add_choice(e, "Seal the habitats"), (Effect){.kind = EF_CREDITS, .amount = -60});
    Choice *ride = add_choice(e, "Ride it out");
    add_effect(ride, (Effect){.kind = EF_MOOD, .amount = -8});
    add_effect(ride, (Effect){.kind = EF_SPORES, .amount = SPORES_STORM_EXPOSURE});
}

/* A forest hex next to a tile, or -1. */
static int forest_beside(const Game *g, int index) {
    int nb[6], n = hex_neighbors(index, g->world.width, g->world.height, nb);
    for (int k = 0; k < n; k++)
        if (g->world.tiles[nb[k]].terrain == TERRAIN_FOREST && clan_at(g, nb[k]) < 0) return nb[k];
    return -1;
}

static void make_toxic_bloom(Game *g, PendingEvent *e) {
    char name[32], label[48];
    building_lower(g, e->subject, name, sizeof name);
    snprintf(e->title, sizeof e->title, "A toxic bloom");
    snprintf(e->text, sizeof e->text, "Caps the size of doors have burst from the forest beside your %s, weeping something that eats metal.", name);
    Choice *burn = add_choice(e, "Burn back the bloom");
    add_effect(burn, (Effect){.kind = EF_CREDITS, .amount = -20});
    add_effect(burn, (Effect){.kind = EF_CLEAR, .who = (int16_t)forest_beside(g, e->subject), .amount = WEAVE_BURN_HARM});
    snprintf(label, sizeof label, "Abandon the %s", name);
    add_effect(add_choice(e, label), (Effect){.kind = EF_DESTROY, .who = (int16_t)e->subject});
}

static void make_creatures(Game *g, PendingEvent *e) {
    char name[32];
    building_lower(g, e->subject, name, sizeof name);
    snprintf(e->title, sizeof e->title, "Grown beasts");
    snprintf(e->text, sizeof e->text, "Things the forest grew in a single night, all claws and glowing gills, are tearing at your %s.", name);
    Choice *troops = add_choice(e, "Send the troops");
    add_effect(troops, (Effect){.kind = EF_TROOPS, .amount = -2});
    add_effect(troops, (Effect){.kind = EF_WEAVE, .amount = -3});
    Choice *hunters = add_choice(e, "Hire hunters");
    add_effect(hunters, (Effect){.kind = EF_CREDITS, .amount = -150});
    add_effect(hunters, (Effect){.kind = EF_WEAVE, .amount = -3});
    add_effect(add_choice(e, "Let it fall"), (Effect){.kind = EF_DESTROY, .who = (int16_t)e->subject});
}

static void make_blight(Game *g, PendingEvent *e) {
    int stock[RES_COUNT];
    total_stock(g, g->player, stock);
    snprintf(e->title, sizeof e->title, "Blight in the vats");
    snprintf(e->text, sizeof e->text, "Grey threads are spreading through the hydroponic racks. The spores got in.");
    add_effect(add_choice(e, "Burn the infected stock"), (Effect){.kind = EF_GOODS, .what = RES_FOOD, .amount = -(int)js_round(stock[RES_FOOD] / 2.0)});
    Choice *buy = add_choice(e, "Buy fungicide");
    add_effect(buy, (Effect){.kind = EF_CREDITS, .amount = -80});
    add_effect(buy, (Effect){.kind = EF_WEAVE, .amount = -2});
}

static void make_weave_gift(Game *g, PendingEvent *e) {
    (void)g;
    snprintf(e->title, sizeof e->title, "Gifts at the forest edge");
    snprintf(e->text, sizeof e->text, "At dawn the harvest crews find bundles of soft, glowing flesh laid out in rows where the forest meets your land.");
    add_effect(add_choice(e, "Take them"), (Effect){.kind = EF_GOODS, .what = RES_BIOMASS, .amount = 12});
    add_effect(add_choice(e, "Leave them where they lie"), (Effect){.kind = EF_WEAVE, .amount = 4});
}

static void make_healing_spores(Game *g, PendingEvent *e) {
    (void)g;
    snprintf(e->title, sizeof e->title, "A gentle bloom");
    snprintf(e->text, sizeof e->text, "A warm wind carries a sweet-smelling dust over the colony. Old aches fade; people sleep well.");
    add_effect(add_choice(e, "Breathe deep"), (Effect){.kind = EF_MOOD, .amount = 6});
}

static void make_forest_recedes(Game *g, PendingEvent *e) {
    (void)g;
    snprintf(e->title, sizeof e->title, "The forest draws back");
    snprintf(e->text, sizeof e->text, "Overnight, the stalks beside your buildings have withered back into the soil, leaving clean ground. An offering?");
    add_effect(add_choice(e, "Build on it"), (Effect){.kind = EF_CLEAR, .who = (int16_t)e->subject, .amount = 0});
    add_effect(add_choice(e, "Let it grow back"), (Effect){.kind = EF_WEAVE, .amount = 3});
}

static void make_touched_vision(Game *g, PendingEvent *e) {
    const Person *c = &g->people[e->subject];
    char name[48];
    full_name(g, c, name, sizeof name);
    snprintf(e->title, sizeof e->title, "%s walks into the forest", c->name);
    snprintf(e->text, sizeof e->text, "%s was found at dawn among the glowing stalks, eyes open, humming. \"It wants to show me something,\" %s says.", name,
             c->sex == SEX_F ? "she" : "he");
    Choice *listen = add_choice(e, "Let them listen");
    add_effect(listen, (Effect){.kind = EF_WEAVE, .amount = 4});
    add_effect(listen, (Effect){.kind = EF_SKILL, .who = (int16_t)e->subject, .what = SK_SCIENCE, .amount = 1});
    Choice *keep = add_choice(e, "Keep them from the forest");
    add_effect(keep, (Effect){.kind = EF_CREDITS, .amount = -40});
    add_effect(keep, (Effect){.kind = EF_WEAVE, .amount = -2});
}

/* --- The undying ------------------------------------------------------------------------------ */

/* The heir of an undying head asks for the house. */
static void make_heir_impatient(Game *g, PendingEvent *e) {
    const Person *heir = &g->people[e->subject];
    const Person *lead = &g->people[player(g)->head];
    bool again = has_trait(heir, TR_RESENTFUL);
    int age = age_of(heir, g->day);
    snprintf(e->title, sizeof e->title, "The heir waits");
    if (again)
        snprintf(e->text, sizeof e->text, "%s is %d and no longer hides it: \"You died. The house is mine.\" The other houses are watching.", heir->name, age);
    else
        snprintf(e->text, sizeof e->text, "%s, %d, asks %s when the house will pass on. %s's metal face shows nothing.", heir->name, age, lead->name, lead->name);
    char label[48];
    snprintf(label, sizeof label, "%s steps down", lead->name);
    add_effect(add_choice(e, label), (Effect){.kind = EF_HEAD, .who = (int16_t)e->subject});
    add_effect(add_choice(e, "Buy their patience"), (Effect){.kind = EF_CREDITS, .amount = -ROBOT_PATIENCE_COST});
    Choice *no = add_choice(e, "Refuse");
    if (!again) {
        add_effect(no, (Effect){.kind = EF_TRAIT, .who = (int16_t)e->subject, .what = TR_RESENTFUL});
        return;
    }
    add_effect(no, (Effect){.kind = EF_INFLUENCE, .amount = -ROBOT_REFUSE_INFLUENCE});
    for (int f = 0; f < g->faction_count; f++)
        if (f != g->player && g->factions[f].used && !g->factions[f].gone) add_effect(no, (Effect){.kind = EF_OPINION, .who = (int16_t)f, .amount = -ROBOT_REFUSE_OPINION});
}

/* An uploaded mind or a robot body glitches. */
static void make_mind_glitch(Game *g, PendingEvent *e) {
    const Person *c = &g->people[e->subject];
    bool robot = c->fate == FATE_ROBOT;
    const char *she = c->sex == SEX_F ? "she" : "he";
    snprintf(e->title, sizeof e->title, "%s glitches", c->name);
    if (robot)
        snprintf(e->text, sizeof e->text, "%s's body froze mid-sentence for an hour. When it moved again, %s called the servants by the names of people long dead.", c->name, she);
    else
        snprintf(e->text, sizeof e->text, "The uploaded mind of %s gave advice no one could follow, then insisted it was a different year.", c->name);
    Choice *restore = add_choice(e, "Restore from a backup");
    add_effect(restore, (Effect){.kind = EF_CREDITS, .amount = -ROBOT_RESTORE_COST});
    if (robot) {
        add_effect(restore, (Effect){.kind = EF_WEAR, .who = (int16_t)e->subject, .amount = -ROBOT_RESTORE_WEAR});
        snprintf(restore->note, sizeof restore->note, "The body is serviced too: wear " MINUS "%d", ROBOT_RESTORE_WEAR);
    } else {
        snprintf(restore->note, sizeof restore->note, "Some recent memories are lost");
    }
    Choice *run = add_choice(e, "Let it run");
    run->percent = 50;
    run->roll = roll(g);
    add_effect(run, (Effect){.kind = EF_TRAIT, .branch = BRANCH_FAILURE, .who = (int16_t)e->subject, .what = TR_DIVERGED});
    snprintf(run->success, sizeof run->success, "it settles");
    snprintf(run->failure, sizeof run->failure, "%s diverges from who %s was", c->name, she);
    Choice *off = add_choice(e, "Shut it down");
    if (robot) {
        add_effect(off, (Effect){.kind = EF_DIE, .who = (int16_t)e->subject});
    } else {
        add_effect(off, (Effect){.kind = EF_FATE, .who = (int16_t)e->subject, .what = FATE_GONE});
        snprintf(off->note, sizeof off->note, "The advisor falls silent for good");
    }
}

/* --- The mystery of the Weave: each chapter opens with a card ------------------------------ */

static void make_dreams(Game *g, PendingEvent *e) {
    bool kind = g->weave.memory[g->player] < 30;
    snprintf(e->title, sizeof e->title, "Dreams");
    snprintf(e->text, sizeof e->text, "%s",
             kind ? "Every colonist woke from the same dream: a forest singing in a language with no words, and a slow, enormous attention turning toward the landing site."
                  : "Every colonist woke from the same dream: the forest burning, and something vast counting each stalk that fell. In the dream, it knew the name of your house.");
    Choice *record = add_choice(e, "Record the dreams");
    if (player(g)->head >= 0) add_effect(record, (Effect){.kind = EF_SKILL, .who = (int16_t)player(g)->head, .what = SK_SCIENCE, .amount = 1});
    snprintf(record->note, sizeof record->note, "Your scholars begin a dream archive");
    Choice *calm = add_choice(e, "Hand out sedatives");
    add_effect(calm, (Effect){.kind = EF_CREDITS, .amount = -40});
    add_effect(calm, (Effect){.kind = EF_MOOD, .amount = 3});
}

static void make_voice(Game *g, PendingEvent *e) {
    int voice = touched_voice(g);
    snprintf(e->title, sizeof e->title, "The voice");
    snprintf(e->text, sizeof e->text,
             "Through %s, the Weave speaks in words for the first time. It is one mind, under the whole continent. It remembers your ship coming down: "
             "\"a burning seed\". It asks what your house is.",
             voice >= 0 ? g->people[voice].name : "a Touched colonist");
    add_effect(add_choice(e, "\"We are here to stay\""), (Effect){.kind = EF_WEAVE, .amount = -3});
    add_effect(add_choice(e, "\"We came to learn\""), (Effect){.kind = EF_WEAVE, .amount = 3});
    snprintf(add_choice(e, "Say nothing")->note, sizeof e->choices[0].note, "It waits");
}

static void make_heart(Game *g, PendingEvent *e) {
    const Mystery *m = &g->mystery;
    char wants[160];
    if (m->path == PATH_PARTNERSHIP) snprintf(wants, sizeof wants, "It wants a partner: a house that speaks with a Touched voice and keeps its trust.");
    else if (m->path == PATH_ATONEMENT)
        snprintf(wants, sizeof wants, "It remembers every cut. It wants amends: earn back its trust (%d) before it binds itself to you.", MYSTERY_COVENANT_REGARD);
    else snprintf(wants, sizeof wants, "It remembers your house as a fire that walks. It means to overgrow you, and each quarter its patience thins.");
    snprintf(e->title, sizeof e->title, "The heart");
    snprintf(e->text, sizeof e->text, "%s, the Touched have found the heart of the Weave: a root mass the size of a mountain, glowing with slow thought. %s In two years it will ask for your answer.",
             m->heart < 0 ? "Under the ash of the forests you cleared" : "Deep under the farthest forest", wants);
    add_effect(add_choice(e, "Promise to answer"), (Effect){.kind = EF_WEAVE, .amount = 2});
    snprintf(add_choice(e, "Mark it on the map")->note, sizeof e->choices[0].note, "Your surveyors chart the way to the heart");
}

static void make_choice(Game *g, PendingEvent *e) {
    const Mystery *m = &g->mystery;
    snprintf(e->title, sizeof e->title, "The choice");
    snprintf(e->text, sizeof e->text, "The Weave is asking. %s What will your house be to it?",
             m->path == PATH_RECKONING ? "It has all but run out of patience." : "It has waited a long time for this.");
    const char *why;
    Choice *cov = add_choice(e, "Make the covenant");
    add_effect(cov, (Effect){.kind = EF_ENDING, .what = ENDING_COVENANT});
    if ((why = covenant_blocked(g))) snprintf(cov->locked, sizeof cov->locked, "%s", why);
    Choice *fire = add_choice(e, m->heart >= 0 ? "Burn the heart" : "Let it die");
    if (m->heart >= 0) {
        add_effect(fire, (Effect){.kind = EF_TROOPS, .amount = -MYSTERY_FIRE_TROOPS});
        add_effect(fire, (Effect){.kind = EF_CREDITS, .amount = -MYSTERY_FIRE_CREDITS});
    }
    add_effect(fire, (Effect){.kind = EF_ENDING, .what = ENDING_LAST_FIRE});
    Choice *dream = add_choice(e, "Breathe with it");
    add_effect(dream, (Effect){.kind = EF_ENDING, .what = ENDING_GREEN_DREAM});
    if ((why = dream_blocked(g))) snprintf(dream->locked, sizeof dream->locked, "%s", why);
    snprintf(add_choice(e, "Not yet")->note, sizeof e->choices[0].note, "It will ask again in a year");
}

/* --- Who a random card is about: -1 if it can't happen now, -2 if about no one --------- */

#define ANYONE (-2)
#define CANNOT (-1)

static int pick_from(Game *g, const int *list, int n) { return n ? list[rand_int(g, n)] : CANNOT; }

static int pick_illness(Game *g) {
    /* Older people fall ill more often. */
    int weighted[PEOPLE_MAX * 8], n = 0;
    for (int k = 0; k < g->people_count; k++) {
        if (!family_member(g, k) || is_robot(&g->people[k])) continue;
        int age = age_of(&g->people[k], g->day);
        if (age < 30) continue;
        for (int c = 0; c < imax(1, age / 15) && n < PEOPLE_MAX * 8; c++) weighted[n++] = k;
    }
    return pick_from(g, weighted, n);
}

static int pick_proposal(Game *g) {
    int single[PEOPLE_MAX], n = 0;
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        int age = age_of(c, g->day);
        if (family_member(g, k) && c->spouse < 0 && age >= 18 && age <= 45) single[n++] = k;
    }
    return pick_from(g, single, n);
}

static int count_buildings(const Game *g, int b) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++) n += g->world.tiles[i].owner == g->player && g->world.tiles[i].building == b;
    return n;
}

static int pick_strike(Game *g) { return count_buildings(g, B_MINE) >= 2 && player(g)->population >= 10 ? ANYONE : CANNOT; }

static int pick_festival(Game *g) {
    int stock[RES_COUNT];
    total_stock(g, g->player, stock);
    Date d = date_of(g->day);
    return stock[RES_FOOD] >= 20 && d.month >= 6 && d.month <= 8 ? ANYONE : CANNOT; /* after the summer harvest */
}

static int pick_prodigy(Game *g) {
    int kids[PEOPLE_MAX], n = 0;
    for (int k = 0; k < g->people_count; k++)
        if (family_member(g, k) && !g->people[k].educated && age_of(&g->people[k], g->day) >= 6) kids[n++] = k;
    return pick_from(g, kids, n);
}

static int pick_inventor(Game *g) { return g->day > 2 * DAYS_PER_YEAR && count_buildings(g, B_SMELTER) > 0 ? ANYONE : CANNOT; }

static int pick_ancestor(Game *g) {
    int minds[PEOPLE_MAX], n = 0;
    for (int k = 0; k < g->people_count; k++)
        if (g->people[k].household == g->player && g->people[k].fate == FATE_UPLOADED) minds[n++] = k;
    return pick_from(g, minds, n);
}

/* A notable at your court asks for more. */
static void make_raise(Game *g, PendingEvent *e) {
    int who = e->subject;
    const Person *c = &g->people[who];
    int wage = wage_of(g, who), asked = imax(wage + 2, (int)js_round(wage * (1 + RAISE_SHARE)));
    char name[48], post[64];
    full_name(g, c, name, sizeof name);
    post_name(g, post_of(c), post, sizeof post);
    post[0] = (char)(post[0] + 32);
    snprintf(e->title, sizeof e->title, "%s wants more", c->name);
    snprintf(e->text, sizeof e->text, "%s, your %s, asks for %d credits a quarter instead of %d. Refuse, and they will remember it.", name, post, asked, wage);
    char label[48];
    snprintf(label, sizeof label, "Pay %d a quarter", asked);
    Choice *pay = add_choice(e, label);
    add_effect(pay, (Effect){.kind = EF_COURTIER, .who = (int16_t)who, .what = COURTIER_WAGE, .amount = asked});
    add_effect(pay, (Effect){.kind = EF_COURTIER, .who = (int16_t)who, .what = COURTIER_LOYALTY, .amount = RAISE_LOYALTY});
    Choice *refuse = add_choice(e, "Refuse");
    add_effect(refuse, (Effect){.kind = EF_COURTIER, .who = (int16_t)who, .what = COURTIER_LOYALTY, .amount = REFUSE_LOYALTY});
    Choice *go = add_choice(e, "Let them go");
    add_effect(go, (Effect){.kind = EF_COURTIER, .who = (int16_t)who, .what = COURTIER_DISMISS});
}

/* Houses that think this well of you (or this badly, when `at_most`). */
static int pick_house(Game *g, int opinion, bool at_most, bool schemers) {
    int list[FACTION_MAX], n = 0;
    for (int f = 0; f < g->faction_count; f++) {
        if (f == g->player || !g->factions[f].used || g->factions[f].gone) continue;
        int o = opinion_of(g, f, g->player);
        if (at_most ? o > opinion : o < opinion) continue;
        if (schemers) {
            const Person *h = head_of(g, f);
            if (game_rand(g) >= 0.4 + (h && alive(h) ? temper_cunning(h) : 0)) continue;
        }
        list[n++] = f;
    }
    return pick_from(g, list, n);
}

static int pick_gift(Game *g) { return pick_house(g, 10, false, false); }
static int pick_insult(Game *g) { return pick_house(g, -10, true, false); }
static int pick_smear(Game *g) { return pick_house(g, -20, true, true); }

static int pick_arson(Game *g) {
    int stock[RES_COUNT], total = 0;
    total_stock(g, g->player, stock);
    for (int r = 0; r < RES_COUNT; r++) total += stock[r];
    return total >= 10 ? pick_house(g, -20, true, true) : CANNOT;
}

/* A living clan that thinks of you at least (or at most, when `at_most`) this. */
static int pick_clan(Game *g, int opinion, bool at_most) {
    int list[CLAN_MAX], n = 0;
    for (int c = 0; c < g->clan_count; c++) {
        if (!clan_alive(g, c)) continue;
        double o = clan_opinion(g, c, g->player);
        if (at_most ? o <= opinion : o >= opinion) list[n++] = c;
    }
    return pick_from(g, list, n);
}

static int pick_clan_raid(Game *g) { return pick_clan(g, CLAN_HOSTILE_AT, true); }
static int pick_clan_beasts(Game *g) { return pick_clan(g, CLAN_HOSTILE_AT + 1, false); }

static int pick_clan_teacher(Game *g) {
    bool any = false;
    for (int k = 0; k < g->people_count && !any; k++) any = young_member(g, k);
    return any ? pick_clan(g, CLAN_FRIENDLY_AT, false) : CANNOT;
}

static int pick_clan_healers(Game *g) { return player(g)->mood < 70 ? pick_clan(g, CLAN_FRIENDLY_AT, false) : CANNOT; }

static double your_regard(const Game *g) { return weave_regard(g, g->player); }
static int pick_spore_storm(Game *g) { return your_regard(g) <= WEAVE_HOSTILE_AT ? ANYONE : CANNOT; }

static int pick_edge(Game *g, double at_most) {
    if (your_regard(g) > at_most) return CANNOT;
    static int list[MAP_MAX_TILES];
    int n = edge_buildings(g, g->player, list), ok = 0;
    for (int k = 0; k < n; k++)
        if (forest_beside(g, list[k]) >= 0) list[ok++] = list[k];
    return pick_from(g, list, ok);
}
static int pick_toxic_bloom(Game *g) { return pick_edge(g, WEAVE_HOSTILE_AT); }
static int pick_creatures(Game *g) { return pick_edge(g, WEAVE_DANGEROUS_AT); }

static int pick_blight(Game *g) {
    if (your_regard(g) > WEAVE_HOSTILE_AT || !count_buildings(g, B_HYDROPONICS)) return CANNOT;
    int stock[RES_COUNT];
    total_stock(g, g->player, stock);
    return stock[RES_FOOD] >= 10 ? ANYONE : CANNOT;
}

static int pick_friendly(Game *g) { return your_regard(g) >= WEAVE_FRIENDLY_AT ? ANYONE : CANNOT; }

/* Forest beside any of your buildings. */
static int pick_forest_recedes(Game *g) {
    if (your_regard(g) < WEAVE_FRIENDLY_AT) return CANNOT;
    static int list[MAP_MAX_TILES];
    static uint8_t taken[MAP_MAX_TILES];
    int n = 0;
    memset(taken, 0, sizeof taken);
    for (int i = 0; i < world_size(&g->world); i++) {
        const Tile *t = &g->world.tiles[i];
        if (!t->building || t->owner != g->player) continue;
        int nb[6], m = hex_neighbors(i, g->world.width, g->world.height, nb);
        for (int k = 0; k < m; k++) {
            int x = nb[k];
            if (taken[x] || g->world.tiles[x].terrain != TERRAIN_FOREST || g->world.tiles[x].building || clan_at(g, x) >= 0) continue;
            taken[x] = 1;
            list[n++] = x;
        }
    }
    return pick_from(g, list, n);
}

static int pick_heir_impatient(Game *g) {
    int head = player(g)->head;
    if (head < 0 || !is_robot(&g->people[head])) return CANNOT;
    int heir = find_heir(g, head);
    return heir >= 0 && age_of(&g->people[heir], g->day) >= ROBOT_IMPATIENT_AGE ? heir : CANNOT;
}

/* Old uploads and worn robot bodies glitch more often. */
static int pick_mind_glitch(Game *g) {
    int weighted[PEOPLE_MAX * 2], n = 0;
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (c->household != g->player) continue;
        if (!((c->fate == FATE_UPLOADED && g->laws[LAW_AI] != AI_BANNED) || is_robot(c))) continue;
        for (int w = 0; w < 1 + c->wear / 25 && n < PEOPLE_MAX * 2; w++) weighted[n++] = k;
    }
    return pick_from(g, weighted, n);
}

static int pick_touched_vision(Game *g) {
    int list[PEOPLE_MAX], n = 0;
    for (int k = 0; k < g->people_count; k++)
        if (family_member(g, k) && g->people[k].fate == FATE_NONE && has_trait(&g->people[k], TR_TOUCHED)) list[n++] = k;
    return pick_from(g, list, n);
}

static const struct {
    int weight;
    int (*pick)(Game *);
    void (*make)(Game *, PendingEvent *);
} DEFS[EV_COUNT] = {
    [EV_FATE] = {0, NULL, NULL},
    [EV_EDUCATION] = {0, NULL, make_education},
    [EV_ILLNESS] = {3, pick_illness, make_illness},
    [EV_PROPOSAL] = {3, pick_proposal, make_proposal},
    [EV_STRIKE] = {2, pick_strike, make_strike},
    [EV_FESTIVAL] = {2, pick_festival, make_festival},
    [EV_PRODIGY] = {2, pick_prodigy, make_prodigy},
    [EV_INVENTOR] = {1, pick_inventor, make_inventor},
    [EV_ANCESTOR] = {2, pick_ancestor, make_ancestor},
    [EV_RAISE] = {0, NULL, make_raise},
    [EV_SCHEME] = {0, NULL, make_none},
    [EV_GIFT] = {2, pick_gift, make_gift},
    [EV_INSULT] = {2, pick_insult, make_insult},
    [EV_SMEAR] = {3, pick_smear, make_smear},
    [EV_ARSON] = {2, pick_arson, make_arson},
    [EV_CLAN_RAID] = {3, pick_clan_raid, make_clan_raid},
    [EV_CLAN_BEASTS] = {2, pick_clan_beasts, make_clan_beasts},
    [EV_CLAN_TEACHER] = {2, pick_clan_teacher, make_clan_teacher},
    [EV_CLAN_HEALERS] = {2, pick_clan_healers, make_clan_healers},
    [EV_COMMUNE] = {0, NULL, NULL},
    [EV_SPORE_STORM] = {3, pick_spore_storm, make_spore_storm},
    [EV_TOXIC_BLOOM] = {2, pick_toxic_bloom, make_toxic_bloom},
    [EV_CREATURES] = {2, pick_creatures, make_creatures},
    [EV_BLIGHT] = {2, pick_blight, make_blight},
    [EV_WEAVE_GIFT] = {2, pick_friendly, make_weave_gift},
    [EV_HEALING_SPORES] = {2, pick_friendly, make_healing_spores},
    [EV_FOREST_RECEDES] = {1, pick_forest_recedes, make_forest_recedes},
    [EV_TOUCHED_VISION] = {2, pick_touched_vision, make_touched_vision},
    [EV_HEIR_IMPATIENT] = {4, pick_heir_impatient, make_heir_impatient},
    [EV_MIND_GLITCH] = {2, pick_mind_glitch, make_mind_glitch},
    [EV_DREAMS] = {0, NULL, make_dreams},
    [EV_VOICE] = {0, NULL, make_voice},
    [EV_HEART] = {0, NULL, make_heart},
    [EV_CHOICE] = {0, NULL, make_choice},
};

PendingEvent *queue_event(Game *g, int def, int subject) {
    if (g->event_count >= EVENT_QUEUE) return NULL;
    PendingEvent *e = &g->events[g->event_count++];
    memset(e, 0, sizeof *e);
    e->id = ++g->next_event_id;
    e->def = def;
    e->subject = subject;
    e->heir = -1;
    if (DEFS[def].make) DEFS[def].make(g, e);
    return e;
}

void roll_random_event(Game *g) {
    /* A quarter's chance, spread over its days. */
    if (player(g)->head < 0 || game_rand(g) * QUARTER_DAYS >= RANDOM_EVENT_CHANCE) return;
    int ids[EV_COUNT], subjects[EV_COUNT], weights[EV_COUNT], n = 0, total = 0;
    for (int d = 0; d < EV_COUNT; d++) {
        if (!DEFS[d].weight || !DEFS[d].pick) continue;
        /* After the last fire the Weave sends nothing more. */
        if (weave_dead(g) && d >= EV_SPORE_STORM && d <= EV_TOUCHED_VISION) continue;
        bool open = false;
        for (int k = 0; k < g->event_count; k++) open |= g->events[k].def == d;
        if (open) continue;
        int who = DEFS[d].pick(g);
        if (who == CANNOT) continue;
        ids[n] = d, subjects[n] = who == ANYONE ? -1 : who, weights[n] = DEFS[d].weight;
        total += weights[n++];
    }
    if (!n) return;
    double r = game_rand(g) * total;
    int chosen = n - 1;
    for (int k = 0; k < n; k++) {
        r -= weights[k];
        if (r < 0) {
            chosen = k;
            break;
        }
    }
    queue_event(g, ids[chosen], subjects[chosen]);
}

/* --- What a choice does ------------------------------------------------------------------- */

static const char *who_name(const Game *g, int who) { return who >= 0 && who < g->people_count ? g->people[who].name : "someone"; }

static void signed_text(int n, char *out, int size) {
    if (n < 0) snprintf(out, size, MINUS "%d", -n);
    else snprintf(out, size, "+%d", n);
}

void describe_effect(const Game *g, const PendingEvent *e, const Effect *x, char *out, int n) {
    char s[16];
    signed_text(x->amount, s, sizeof s);
    out[0] = 0;
    switch (x->kind) {
    case EF_CREDITS: snprintf(out, n, "%s credits", s); break;
    case EF_MOOD: snprintf(out, n, "Colonist mood %s", s); break;
    case EF_GOODS: snprintf(out, n, "%s %s", s, RESOURCES[x->what].lower); break;
    case EF_SKILL: snprintf(out, n, "%s: %s %s", who_name(g, x->who), SKILLS[x->what].name, s); break;
    case EF_TRAIT: snprintf(out, n, "%s becomes %s", who_name(g, x->who), TRAITS[x->what].name); break;
    case EF_FATE:
        if (x->what == FATE_UPLOADED) snprintf(out, n, "%s lives on as an AI advisor", who_name(g, x->who));
        else if (x->what == FATE_ROBOT) snprintf(out, n, "%s lives on in a robot body%s", who_name(g, x->who), x->amount ? " and keeps leading the house" : "");
        break;
    case EF_HEAD: snprintf(out, n, "%s leads the house", who_name(g, x->who)); break;
    case EF_ENDING: snprintf(out, n, "Ending: %s", x->what > 0 && x->what < ENDING_COUNT ? ENDINGS[x->what].name : "?"); break;
    case EF_DIE: snprintf(out, n, "%s dies", who_name(g, x->who)); break;
    case EF_MARRY: snprintf(out, n, "%s marries %s", who_name(g, x->who), e ? e->suitor.name : "someone"); break;
    case EF_INFLUENCE: snprintf(out, n, "%s influence", s); break;
    case EF_OPINION: snprintf(out, n, "%s opinion %s", x->who >= 0 && x->who < g->faction_count ? g->factions[x->who].name : "A house", s); break;
    case EF_PEACE:
        if (x->what > 0 && x->amount > 0) snprintf(out, n, "Peace with %s, who cede what you occupy and pay %d credits", g->factions[x->who].name, x->amount);
        else if (x->what > 0) snprintf(out, n, "Peace with %s, who cede what you occupy", g->factions[x->who].name);
        else if (x->what < 0) snprintf(out, n, "Peace with %s; you cede what they occupy", g->factions[x->who].name);
        else if (x->amount > 0) snprintf(out, n, "Peace with %s, who pay %d credits", g->factions[x->who].name, x->amount);
        else snprintf(out, n, "Peace with %s", g->factions[x->who].name);
        break;
    case EF_READMIT: snprintf(out, n, "%s rejoins the federation", g->factions[x->who].name); break;
    case EF_JOIN_WAR: snprintf(out, n, "Every member goes to war"); break;
    case EF_DEAL: {
        const char *h = g->factions[x->who].name;
        switch (x->what) {
        case OFFER_TRADE: snprintf(out, n, "Trade with %s: +%d credits a quarter for %d years", h, TRADE_INCOME, TRADE_DAYS / DAYS_PER_YEAR); break;
        case OFFER_ALLIANCE: snprintf(out, n, "Allied with %s", h); break;
        case OFFER_PROTECTION:
            if (x->amount) snprintf(out, n, "Protected by %s: " MINUS "%d credits a quarter", h, PROTECTION_TRIBUTE);
            else snprintf(out, n, "You protect %s: +%d credits a quarter", h, PROTECTION_TRIBUTE);
            break;
        case OFFER_WORKERS:
            if (x->amount) snprintf(out, n, "+%d workers for %d years, " MINUS "%d credits a quarter", LENT_WORKERS, LENT_DAYS / DAYS_PER_YEAR, LENT_WORKERS * WORKER_PAY);
            else snprintf(out, n, MINUS "%d colonists for %d years, +%d credits a quarter", LENT_WORKERS, LENT_DAYS / DAYS_PER_YEAR, LENT_WORKERS * WORKER_PAY);
            break;
        default: break;
        }
        break;
    }
    case EF_END_DEAL: {
        const Deal *d = deal_by_id(g, x->amount);
        if (d) snprintf(out, n, "Your %s ends", deal_name(d->kind));
        break;
    }
    case EF_JOIN_SIDE: snprintf(out, n, "You join the war"); break;
    case EF_COURTIER:
        if (x->what == COURTIER_WAGE) snprintf(out, n, "%s's wage becomes %d credits a quarter", who_name(g, x->who), x->amount);
        else if (x->what == COURTIER_LOYALTY) snprintf(out, n, "%s's loyalty %s", who_name(g, x->who), s);
        else snprintf(out, n, "%s leaves your court", who_name(g, x->who));
        break;
    case EF_CLAIM:
        if (x->what) snprintf(out, n, "A claim on %s", g->factions[x->who].name);
        else snprintf(out, n, "%s gains a claim on you", g->factions[x->who].name);
        break;
    case EF_RIVAL: {
        const char *h = g->factions[x->who].name;
        if (x->what == RIVAL_KILL_HEAD) snprintf(out, n, "The head of %s dies", h);
        else if (x->what == RIVAL_SCANDAL) snprintf(out, n, "%s loses a council seat for %d quarters", h, x->amount);
        else if (x->what == RIVAL_WEALTH) snprintf(out, n, "%s: %s credits", h, s);
        else snprintf(out, n, "%s: " MINUS "%d%% troops", h, x->amount);
        break;
    }
    case EF_PROOF: snprintf(out, n, "A claim on %s, and the other houses think better of you", g->factions[x->who].name); break;
    case EF_CLAN: snprintf(out, n, "%s opinion %s", x->who >= 0 && x->who < g->clan_count ? clan_title(g, x->who) : "The clan", s); break;
    case EF_TROOPS: snprintf(out, n, "%s troops", s); break;
    case EF_WEAVE: snprintf(out, n, "The Weave %s toward you (%s)", x->amount > 0 ? "warms" : "cools", s); break;
    case EF_CLEAR: snprintf(out, n, "%s", x->amount ? "A forest hex burns (the Weave remembers)" : "A forest hex opens to plains"); break;
    case EF_DESTROY:
        if (x->who >= 0 && x->who < world_size(&g->world) && g->world.tiles[x->who].building) {
            char name[32];
            building_lower(g, x->who, name, sizeof name);
            snprintf(out, n, "Lose the %s", name);
        }
        break;
    case EF_PACT: snprintf(out, n, "A pact for %d quarters", x->amount); break;
    case EF_SPORES: snprintf(out, n, "Spore exposure %s", s); break;
    case EF_LAW: {
        char option[32];
        snprintf(option, sizeof option, "%s", LAWS[x->what].options[x->amount].name);
        if (option[0] >= 'A' && option[0] <= 'Z') option[0] = (char)(option[0] + 32);
        snprintf(out, n, "%s becomes %s", LAWS[x->what].name, option);
        break;
    }
    default: break;
    }
}

void describe_choice(const Game *g, const PendingEvent *e, const Choice *c, char *out, int n) {
    out[0] = 0;
    char line[160];
    /* A council vote leads with its outcome; the law it changes is in that line. */
    bool council = e && e->def == EV_COUNCIL;
    /* ...and so does a readmission or a call to arms, whose effect that line names. */
    if (council && c->note[0]) snprintf(out, n, "%s", c->note);
    for (int k = 0; k < c->effect_count; k++) {
        if (c->effects[k].branch != BRANCH_ALWAYS || (council && (c->effects[k].kind == EF_LAW || c->effects[k].kind == EF_READMIT || c->effects[k].kind == EF_JOIN_WAR))) continue;
        describe_effect(g, e, &c->effects[k], line, sizeof line);
        if (!line[0]) continue;
        int len = (int)strlen(out);
        snprintf(out + len, n - len, "%s%s", len ? " \xc2\xb7 " : "", line);
    }
    if (c->percent) {
        int len = (int)strlen(out);
        snprintf(out + len, n - len, "%s%d%% chance: %s; otherwise %s", len ? " \xc2\xb7 " : "", c->percent, c->success, c->failure);
    }
    if (c->note[0] && !council) {
        int len = (int)strlen(out);
        snprintf(out + len, n - len, "%s%s", len ? " \xc2\xb7 " : "", c->note);
    }
}

const char *choice_blocked(const Game *g, int choice) {
    static char why[96];
    if (!g->event_count || choice < 0 || choice >= g->events[0].choice_count) return "That choice is no longer open";
    const Choice *c = &g->events[0].choices[choice];
    if (c->locked[0]) return c->locked;
    int cost = 0, influence = 0, troops = 0, parts = 0;
    bool upload = false, robot = false;
    for (int k = 0; k < c->effect_count; k++) {
        const Effect *x = &c->effects[k];
        if (x->kind == EF_CREDITS && x->amount < 0) cost -= x->amount;
        if (x->kind == EF_INFLUENCE && x->amount < 0) influence -= x->amount;
        if (x->kind == EF_TROOPS && x->amount < 0) troops -= x->amount;
        upload |= x->kind == EF_FATE && x->what == FATE_UPLOADED;
        robot |= x->kind == EF_FATE && x->what == FATE_ROBOT;
        if (x->kind == EF_GOODS && x->what == RES_PARTS && x->amount < 0) parts -= x->amount;
    }
    if (cost > player_c(g)->credits) {
        snprintf(why, sizeof why, "Costs %d credits, you have %d", cost, player_c(g)->credits);
        return why;
    }
    if (influence > player_c(g)->influence) {
        snprintf(why, sizeof why, "Needs %d influence, you have %d", influence, player_c(g)->influence);
        return why;
    }
    if (troops > units_of(g, g->player, UNIT_TROOP)) {
        snprintf(why, sizeof why, "Needs %d soldiers, you have %d", troops, units_of(g, g->player, UNIT_TROOP));
        return why;
    }
    if (upload && g->laws[LAW_AI] == AI_BANNED) return "The council has banned uploads";
    if (robot && robot_blocked(g)) return robot_blocked(g);
    if (parts && parts_in_store(g) < parts) {
        snprintf(why, sizeof why, "Needs %d machine parts in store, you have %d", parts, parts_in_store(g));
        return why;
    }
    for (int k = 0; k < c->effect_count; k++) {
        const Effect *x = &c->effects[k];
        if (x->kind != EF_DEAL) continue;
        /* The offer is theirs: you are the other side. */
        Offer o = {.kind = (uint8_t)x->what, .give = x->amount != 0};
        const char *e = offer_block(g, x->who, g->player, &o);
        if (e) {
            snprintf(why, sizeof why, "%s", strcmp(e, "You have too few colonists") == 0 ? "They have too few colonists"
                                          : strcmp(e, "They have too few colonists") == 0 ? "You have too few colonists"
                                          : strcmp(e, "You cannot pay") == 0 ? "They cannot pay"
                                          : strcmp(e, "They cannot pay") == 0 ? "You cannot pay" : e);
            return why;
        }
    }
    return NULL;
}

/* Goods from a card arrive at the landing site, or the first building. */
static void add_goods(Game *g, int r, int amount) {
    if (amount < 0) {
        int left = -amount;
        for (int i = 0; i < world_size(&g->world) && left > 0; i++) {
            Tile *t = &g->world.tiles[i];
            if (t->owner != g->player || t->stock[r] <= 0) continue;
            int take = imin(left, t->stock[r]);
            t->stock[r] -= take;
            left -= take;
        }
        return;
    }
    int at = player(g)->capital;
    if (!g->world.tiles[at].building) {
        at = -1;
        for (int i = 0; i < world_size(&g->world) && at < 0; i++)
            if (g->world.tiles[i].building && g->world.tiles[i].owner == g->player) at = i;
    }
    if (at < 0) return;
    double *stock = &g->world.tiles[at].stock[r];
    *stock = fmax(0, *stock + amount);
}

static void apply(Game *g, PendingEvent *e, const Choice *ch) {
    bool success = ch->percent && ch->roll < ch->percent / 100.0;
    Faction *me = player(g);
    for (int k = 0; k < ch->effect_count; k++) {
        const Effect *x = &ch->effects[k];
        if ((x->branch == BRANCH_SUCCESS && !success) || (x->branch == BRANCH_FAILURE && success)) continue;
        if (x->branch == BRANCH_EXPOSED && ch->roll2 >= ch->exposed[success ? 0 : 1] / 100.0) continue;
        Person *c = x->who >= 0 && x->who < g->people_count ? &g->people[x->who] : NULL;
        char name[48];
        switch (x->kind) {
        case EF_CREDITS: me->credits = imax(0, me->credits + x->amount); break;
        case EF_MOOD: me->mood = imax(0, imin(100, me->mood + x->amount)); break;
        case EF_GOODS: add_goods(g, x->what, x->amount); break;
        case EF_SKILL:
            if (c) c->skills[x->what] = (int8_t)imax(0, c->skills[x->what] + x->amount);
            break;
        case EF_TRAIT:
            if (c && !has_trait(c, x->what)) {
                int opposite = TRAITS[x->what].opposite;
                if (opposite != TRAIT_NONE) c->traits &= ~(1u << opposite);
                c->traits |= 1u << x->what;
            }
            break;
        case EF_EDUCATE:
            if (c) c->educated = true, c->education = (int8_t)x->what;
            break;
        case EF_FATE:
            if (c) {
                c->fate = (uint8_t)x->what;
                full_name(g, c, name, sizeof name);
                if (x->what == FATE_UPLOADED) add_chronicle(g, "The mind of %s was uploaded. They advise the house still.", name);
                if (x->what == FATE_ROBOT) {
                    c->died = NOT_DEAD;
                    c->wear = 0;
                    add_chronicle(g, "%s returned in a robot body.", name);
                    if (x->amount && undying_may_lead(g) && c->household == g->player) {
                        me->head = x->who;
                        add_chronicle(g, "%s kept the leadership of the house.", name);
                    }
                }
            }
            break;
        case EF_HEAD:
            if (c && alive(c) && c->household == g->player && me->head != x->who) {
                me->head = x->who;
                if (c->post) release_post(g, x->who);
                if (me->army.commander == x->who) me->army.commander = -1;
                full_name(g, c, name, sizeof name);
                add_chronicle(g, "%s now leads the house.", name);
            }
            break;
        case EF_WEAR:
            if (c && is_robot(c)) c->wear = (uint8_t)imax(0, imin(ROBOT_FAIL_AT, c->wear + x->amount));
            break;
        case EF_ENDING: apply_ending(g, x->what); break;
        case EF_DIE:
            if (c && alive(c)) c->died = g->day;
            break;
        case EF_MARRY:
            if (c && alive(c) && (c->spouse < 0 || !alive(&g->people[c->spouse]))) {
                Person spouse = e->suitor;
                spouse.spouse = x->who;
                spouse.household = c->household;
                int id = add_person(g, &spouse);
                if (id < 0) break;
                c = &g->people[x->who];
                c->spouse = (int16_t)id;
                char other[48];
                full_name(g, c, name, sizeof name);
                full_name(g, &g->people[id], other, sizeof other);
                add_chronicle(g, "%s married %s.", name, other);
            }
            break;
        case EF_PEACE: end_war_with(g, x->who, x->amount, x->what); break;
        case EF_READMIT: rejoin_federation(g, x->who, NULL); break;
        case EF_JOIN_WAR: federation_joins(g, x->amount, NULL); break;
        case EF_DEAL: {
            Offer o = {.kind = (uint8_t)x->what, .give = x->amount != 0};
            if (!offer_block(g, x->who, g->player, &o)) make_deal(g, x->who, g->player, &o, NULL, 0);
            break;
        }
        case EF_END_DEAL: end_deal(g, x->amount); break;
        case EF_JOIN_SIDE: join_war_side(g, x->amount, g->player, x->what != 0); break;
        case EF_COURTIER:
            if (!c || !alive(c) || c->employer != g->player || !c->post) break;
            if (x->what == COURTIER_DISMISS) release_post(g, x->who);
            else if (x->what == COURTIER_WAGE) c->wage = (int16_t)x->amount;
            else if (!in_family(g, x->who, g->player)) c->loyalty = (int8_t)imax(0, imin(100, c->loyalty + x->amount));
            break;
        case EF_INFLUENCE: me->influence = imax(0, me->influence + x->amount); break;
        case EF_CLAIM:
            if (x->what) g->claims |= (uint8_t)(1u << x->who);
            else g->grievances |= (uint8_t)(1u << x->who);
            break;
        case EF_RIVAL: {
            Faction *h = &g->factions[x->who];
            if (h->gone) break;
            if (x->what == RIVAL_SCANDAL) h->scandal_until = imax(h->scandal_until, g->day + x->amount);
            else if (x->what == RIVAL_WEALTH) h->credits = imax(0, h->credits + x->amount);
            else if (x->what == RIVAL_TROOPS) kill_units(g, x->who, UNIT_TROOP, (int)js_round(units_of(g, x->who, UNIT_TROOP) * x->amount / 100.0), h->capital);
            else if (h->head >= 0 && alive(&g->people[h->head])) {
                g->people[h->head].died = g->day;
                rival_head_died(g, x->who, h->head);
            }
            break;
        }
        case EF_EXPOSED: {
            const SchemeDef *sd = &SCHEMES[x->what];
            shift_opinion(g, x->who, g->player, -sd->exposed_opinion);
            for (int f = 0; f < g->faction_count; f++)
                if (f != x->who && f != g->player && sd->exposed_others) shift_opinion(g, f, g->player, -sd->exposed_others);
            if (sd->exposed_claim) g->grievances |= (uint8_t)(1u << x->who);
            add_chronicle(g, "A plot by your house against %s came to light.", g->factions[x->who].name);
            break;
        }
        case EF_PROOF:
            g->claims |= (uint8_t)(1u << x->who);
            for (int f = 0; f < g->faction_count; f++)
                if (f != x->who && f != g->player) shift_opinion(g, f, g->player, PROOF_OPINION);
            add_chronicle(g, "Proof was found that %s burned your stores.", g->factions[x->who].name);
            break;
        case EF_OPINION: shift_opinion(g, x->who, g->player, x->amount); break;
        case EF_CLAN:
            if (clan_alive(g, x->who)) shift_clan(g, x->who, g->player, x->amount);
            break;
        case EF_TROOPS:
            if (x->amount > 0)
                for (int k = 0; k < x->amount; k++) spawn_unit(g, g->player, UNIT_TROOP, me->capital);
            else kill_units(g, g->player, UNIT_TROOP, -x->amount, me->capital);
            break;
        case EF_WEAVE: shift_weave(g, g->player, x->amount); break;
        case EF_CLEAR: {
            if (x->who < 0 || x->who >= world_size(&g->world)) break;
            Tile *t = &g->world.tiles[x->who];
            if (t->terrain != TERRAIN_FOREST) break;
            if (x->amount) break_pact(g, g->player);
            t->terrain = TERRAIN_PLAINS;
            if (is_organ(t->building)) t->building = B_NONE;
            shift_weave(g, g->player, -x->amount);
            break;
        }
        case EF_DESTROY:
            if (x->who >= 0 && x->who < world_size(&g->world) && g->world.tiles[x->who].building && g->world.tiles[x->who].owner == g->player) {
                char what[32];
                building_lower(g, x->who, what, sizeof what);
                add_chronicle(g, "Your %s was lost.", what);
                raze(g, x->who);
            }
            break;
        case EF_PACT:
            g->weave.pact_until[g->player] = g->day + x->amount;
            add_chronicle(g, "Your house swore the pact of the green with the Weave.");
            break;
        case EF_SPORES:
            g->weave.exposure = fmax(0, fmin(100, g->weave.exposure + x->amount));
            if (!g->weave.family_masks)
                for (int k = 0; k < g->people_count; k++)
                    if (family_member(g, k)) g->people[k].exposure = (float)fmin(100, g->people[k].exposure + x->amount / 2.0);
            break;
        case EF_LAW: {
            g->laws[x->what] = (int8_t)x->amount;
            char law[32], option[32];
            snprintf(law, sizeof law, "%s", LAWS[x->what].name);
            snprintf(option, sizeof option, "%s", LAWS[x->what].options[x->amount].name);
            law[0] = (char)(law[0] + 32);
            if (option[0] >= 'A' && option[0] <= 'Z') option[0] = (char)(option[0] + 32);
            add_chronicle(g, "The council voted: %s is now %s.", law, option);
            enforce_undying(g);
            break;
        }
        default: break;
        }
    }
}

const char *resolve_event(Game *g, int choice) {
    const char *why = choice_blocked(g, choice);
    if (why) return why;
    PendingEvent e = g->events[0];
    memmove(g->events, g->events + 1, sizeof(PendingEvent) * (g->event_count - 1));
    g->event_count--;
    bool before[PEOPLE_MAX];
    for (int k = 0; k < g->people_count; k++) before[k] = family_member(g, k);
    apply(g, &e, &e.choices[choice]);
    for (int k = 0; k < g->people_count && !g->over; k++)
        if (k < PEOPLE_MAX && before[k] && !alive(&g->people[k])) handle_death(g, k, NULL);
    return NULL;
}

/* --- A matchmaker -------------------------------------------------------------------------------- */

const char *can_seek_match(const Game *g, int who) {
    static char why[64];
    if (who < 0 || who >= g->people_count || !family_member(g, who)) return "Not a living member of the family";
    const Person *c = &g->people[who];
    if (c->spouse >= 0 && alive(&g->people[c->spouse])) return "Already married";
    int age = age_of(c, g->day);
    if (age < 18) return "Too young to marry";
    if (age > 60 && c->fate != FATE_ROBOT) return "Past the age of matches";
    for (int k = 0; k < g->event_count; k++)
        if (g->events[k].def == EV_PROPOSAL) return "A proposal is already waiting for an answer";
    if (g->event_count >= EVENT_QUEUE) return "Too many matters are waiting";
    if (player_c(g)->credits < MATCHMAKER_FEE) {
        snprintf(why, sizeof why, "The matchmaker charges %d credits", MATCHMAKER_FEE);
        return why;
    }
    return NULL;
}

const char *do_seek_match(Game *g, int who) {
    const char *why = can_seek_match(g, who);
    if (why) return why;
    player(g)->credits -= MATCHMAKER_FEE;
    queue_event(g, EV_PROPOSAL, who);
    return NULL;
}
