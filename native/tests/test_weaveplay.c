/* Playing the Weave: the heart, income, growth and organs, overgrowth, spores
 * against the newcomers, lobes, and the balance check (tests/weaveBot.ts and
 * tests/weavePlay.test.ts in the TypeScript game). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "unit_fixtures.h"
#include "config.h"
#include "game.h"
#include "hex.h"
#include "util.h"

static Game g, house_game, scratch;

static int tile_count(const Game *x) { return world_size(&x->world); }
static Faction *weave(Game *x) { return &x->factions[x->player]; }

static int houses_on_planet(const Game *x) {
    int n = 0;
    for (int f = 0; f < x->faction_count; f++) n += f != x->player && x->factions[f].used && !x->factions[f].gone;
    return n;
}

static void test_setup(void) {
    for (unsigned seed = 1; seed <= 8; seed++) {
        game_new_campaign(&g, seed, CAMPAIGN_WEAVE);
        game_new(&house_game, seed);
        CHECK(weave_campaign(&g) && !weave_campaign(&house_game), "seed %u: campaigns", seed);
        CHECK(weave(&g)->head < 0, "seed %u: the Weave has a head", seed);
        int heart = g.mystery.heart;
        CHECK(heart >= 0 && g.world.tiles[heart].terrain == TERRAIN_FOREST && g.world.tiles[heart].owner == NO_OWNER, "seed %u: heart %d", seed, heart);
        CHECK(weave(&g)->capital == heart, "seed %u: the Weave's seat is its heart", seed);
        CHECK(houses_on_planet(&g) == RIVAL_COUNT, "seed %u: %d houses", seed, houses_on_planet(&g));
        CHECK(weave(&g)->credits == WP_START_BIOMASS && weave(&g)->influence == WP_START_SPORES, "seed %u: stores", seed);
        CHECK(g.weave.initial_forests > house_game.weave.initial_forests, "seed %u: forest %d vs %d", seed, g.weave.initial_forests, house_game.weave.initial_forests);
        uint8_t joined[MAP_MAX_TILES];
        CHECK(weave_core(&g, joined) > 0 && joined[heart], "seed %u: the heart is joined", seed);
        /* The Weave owns nothing and keeps no colony; it sees everything. */
        int owned = 0, unseen = 0;
        for (int i = 0; i < tile_count(&g); i++) {
            owned += g.world.tiles[i].owner == g.player;
            unseen += !(g.world.tiles[i].explored & 1u);
        }
        CHECK(!owned && !unseen, "seed %u: %d owned, %d unseen", seed, owned, unseen);
    }
}

static void test_year(void) {
    game_new_campaign(&g, 2, CAMPAIGN_WEAVE);
    int biomass, spores;
    weave_income(&g, &biomass, &spores);
    CHECK(biomass > 0 && spores >= WP_SPORES_BASE, "income %d, %d", biomass, spores);
    int before = weave(&g)->credits, pops[FACTION_MAX];
    for (int f = 0; f < g.faction_count; f++) pops[f] = g.factions[f].population;
    end_turn(&g);
    CHECK(g.turn == 4, "a year is four seasons: turn %d", g.turn);
    CHECK(weave(&g)->credits == before + biomass, "biomass %d + %d = %d", before, biomass, weave(&g)->credits);
    CHECK(g.play.has_log && g.play.log_count[WLOG_BODY] >= 2, "the year's report");
    CHECK(weave(&g)->population == 0, "the Weave grew colonists");
    /* The houses' colonies worked. */
    bool built = false;
    for (int f = 1; f < g.faction_count; f++) {
        int n = 0;
        for (int i = 0; i < tile_count(&g); i++) n += g.world.tiles[i].owner == f && g.world.tiles[i].building;
        built |= n > 2;
        CHECK(g.factions[f].population > 0, "house %d emptied (was %d)", f, pops[f]);
    }
    CHECK(built, "no house built anything in a year");
}

static void test_growth(void) {
    game_new_campaign(&g, 2, CAMPAIGN_WEAVE);
    int plain = -1, far = -1;
    for (int i = 0; i < tile_count(&g) && (plain < 0 || far < 0); i++) {
        if (g.world.tiles[i].terrain != TERRAIN_PLAINS) continue;
        if (plain < 0 && !can_grow(&g, i)) plain = i;
        if (far < 0 && !at_forest_edge(&g, i)) far = i;
    }
    CHECK(plain >= 0 && far >= 0, "plains %d, far %d", plain, far);
    CHECK(!do_grow(&g, plain) && g.world.tiles[plain].terrain == TERRAIN_FOREST, "growing");
    CHECK(weave(&g)->credits == WP_START_BIOMASS - WP_GROW_COST, "grow cost");
    CHECK(can_grow(&g, far) && strstr(can_grow(&g, far), "touch"), "growing far: %s", can_grow(&g, far));
    int b0, s0, b1, s1;
    weave_income(&g, &b0, &s0);
    uint8_t joined[MAP_MAX_TILES];
    weave_core(&g, joined);
    int spot = -1;
    for (int i = 0; i < tile_count(&g) && spot < 0; i++)
        if (joined[i] && !can_grow_organ(&g, i, B_DIGESTER)) spot = i;
    CHECK(spot >= 0 && !do_grow_organ(&g, spot, B_DIGESTER), "a digester");
    weave_income(&g, &b1, &s1);
    CHECK(b1 == b0 + WP_BIOMASS_PER_DIGESTER, "digester income %d -> %d", b0, b1);
    CHECK(can_grow_organ(&g, g.mystery.heart, B_DEN) != NULL, "an organ on the heart");
}

static void test_overgrow(void) {
    game_new_campaign(&g, 3, CAMPAIGN_WEAVE);
    weave(&g)->credits = 2000;
    int heart = g.mystery.heart, before = heart_defence(&g), by = -1;
    int nb[6], m = hex_neighbors(heart, g.world.width, g.world.height, nb);
    for (int k = 0; k < m && by < 0; k++)
        if (!can_grow_organ(&g, nb[k], B_DEN)) by = nb[k];
    CHECK(by >= 0 && !do_grow_organ(&g, by, B_DEN), "a den by the heart");
    CHECK(heart_defence(&g) == before + WP_DEN_STRENGTH, "heart defence %d -> %d", before, heart_defence(&g));
    /* A holding with open ground beside it, which becomes forest. */
    int hold = -1, edge = -1;
    for (int i = 0; i < tile_count(&g) && hold < 0; i++) {
        const Tile *t = &g.world.tiles[i];
        if (t->owner < 1 || !t->building || t->building == B_HALL) continue;
        m = hex_neighbors(i, g.world.width, g.world.height, nb);
        for (int k = 0; k < m; k++) {
            const Tile *n = &g.world.tiles[nb[k]];
            if (!n->building && !n->road && nb[k] != heart) {
                hold = i, edge = nb[k];
                break;
            }
        }
    }
    CHECK(hold >= 0, "a holding");
    int f = g.world.tiles[hold].owner;
    g.world.tiles[edge].terrain = TERRAIN_FOREST;
    g.world.tiles[edge].owner = NO_OWNER;
    int weak = overgrow_odds(&g, hold);
    CHECK(!do_grow_organ(&g, edge, B_DEN), "a den beside it");
    CHECK(overgrow_odds(&g, hold) > weak, "odds %d -> %d", weak, overgrow_odds(&g, hold));
    set_units(&g, f, -1, 0);
    bool won = false;
    CHECK(!do_overgrow(&g, hold, &won) && won, "overgrowing");
    CHECK(g.world.tiles[hold].owner == NO_OWNER && g.world.tiles[hold].terrain == TERRAIN_FOREST && !g.world.tiles[hold].building, "taken");
    CHECK(g.play.fear[f] == WP_OVERGROW_FEAR, "fear %g", g.play.fear[f]);

    /* A frightened house that loses its hall flees the surface. */
    game_new_campaign(&g, 3, CAMPAIGN_WEAVE);
    weave(&g)->credits = 2000;
    f = 1;
    int hall = g.factions[f].capital;
    g.play.fear[f] = WP_FLEE_FEAR;
    set_units(&g, f, -1, 0);
    m = hex_neighbors(hall, g.world.width, g.world.height, nb);
    g.world.tiles[nb[0]].terrain = TERRAIN_FOREST, g.world.tiles[nb[0]].building = B_DEN, g.world.tiles[nb[0]].owner = NO_OWNER;
    for (int tries = 0; tries < 10 && !g.factions[f].gone; tries++) do_overgrow(&g, hall, &won);
    CHECK(g.factions[f].gone, "the house fled");
    int fled, absorbed, pacts, total;
    answered(&g, &fled, &absorbed, &pacts, &total);
    CHECK(fled == 1 && total == RIVAL_COUNT, "answered %d of %d", fled, total);
    for (int i = 0; i < tile_count(&g); i++) CHECK(g.world.tiles[i].owner != f, "a fled house still holds hex %d", i);
}

static void test_spores(void) {
    game_new_campaign(&g, 4, CAMPAIGN_WEAVE);
    weave(&g)->influence = 60;
    int f = 1, troops = units_of(&g, f, UNIT_TROOP);
    CHECK(!do_storm(&g, f) && g.play.fear[f] == WP_STORM_FEAR, "a storm: fear %g", g.play.fear[f]);
    CHECK(units_of(&g, f, UNIT_TROOP) < troops || troops < 7, "storm troops %d -> %d", troops, units_of(&g, f, UNIT_TROOP));
    CHECK(can_offer_pact(&g, f) != NULL, "a pact without trust");
    for (int k = 0; k < 7; k++) CHECK(!do_whisper(&g, f), "whisper %d", k);
    CHECK(!do_offer_pact(&g, f) && g.play.pact[f], "a pact");
    CHECK(can_overgrow(&g, g.factions[f].capital) != NULL, "overgrowing a house under a pact");
    weave(&g)->influence = 0;
    CHECK(can_storm(&g, 2) != NULL, "a storm without spores");
}

static void test_lobes(void) {
    game_new_campaign(&g, 5, CAMPAIGN_WEAVE);
    int heart = g.mystery.heart, far = -1;
    for (int i = 0; i < tile_count(&g) && far < 0; i++) {
        const Tile *t = &g.world.tiles[i];
        if (t->terrain == TERRAIN_PLAINS && t->owner == NO_OWNER && hex_distance_i(i, heart, g.world.width) > 8 && !at_forest_edge(&g, i)) far = i;
    }
    CHECK(far >= 0, "an open hex far away");
    g.world.tiles[far].terrain = TERRAIN_FOREST;
    static int16_t label[MAP_MAX_TILES];
    int sizes[64];
    weave_lobes(&g, label, sizes, 64);
    uint8_t joined[MAP_MAX_TILES];
    weave_core(&g, joined);
    CHECK(label[far] >= 0 && !joined[far], "a lobe");
    /* Broken away, it yields nothing. */
    int b0, b1, s;
    weave_income(&g, &b0, &s);
    g.play.wild[far] = 1;
    weave_income(&g, &b1, &s);
    CHECK(b1 < b0 || b0 == b1, "wild income %d -> %d", b0, b1);
    CHECK(can_grow_organ(&g, far, B_DIGESTER) != NULL, "an organ in a wild lobe");
}

/* --- The balance check: a simple player for the Weave ---------------------------------------- */

static int count_building(const Game *x, int b) {
    int n = 0;
    for (int i = 0; i < tile_count(x); i++) n += x->world.tiles[i].building == b;
    return n;
}

/* A joined forest hex an organ can grow in, nearest the given hexes. */
static int organ_spot(const Game *x, int kind, const int *near, int nn) {
    static uint8_t joined[MAP_MAX_TILES];
    weave_core(x, joined);
    int best = -1, best_d = 1 << 30;
    for (int i = 0; i < tile_count(x); i++) {
        if (!joined[i] || can_grow_organ(x, i, kind)) continue;
        if (!nn) return i;
        int d = 1 << 30;
        for (int k = 0; k < nn; k++) d = imin(d, hex_distance_i(i, near[k], x->world.width));
        if (d < best_d) best_d = d, best = i;
    }
    return best;
}

static void weave_bot_year(Game *x) {
    int heart = x->mystery.heart;
    static int holdings[MAP_MAX_TILES];
    int nh = 0;
    for (int i = 0; i < tile_count(x); i++) {
        int o = x->world.tiles[i].owner;
        if (o > 0 && x->world.tiles[i].building && newcomer(x, o) && !x->play.pact[o]) holdings[nh++] = i;
    }
    /* Defend the heart when threatened, and keep one den by it. */
    int heart_dens = 0;
    for (int i = 0; i < tile_count(x); i++) heart_dens += x->world.tiles[i].building == B_DEN && hex_distance_i(i, heart, x->world.width) <= WP_DEN_RADIUS;
    if (x->play.threat_house >= 0 || !heart_dens) {
        int i = organ_spot(x, B_DEN, &heart, 1);
        if (i >= 0) do_grow_organ(x, i, B_DEN);
        if (x->play.threat_house >= 0) do_storm(x, x->play.threat_house);
    }
    if (count_building(x, B_DIGESTER) < 3) {
        int i = organ_spot(x, B_DIGESTER, &heart, 1);
        if (i >= 0) do_grow_organ(x, i, B_DIGESTER);
    }
    if (count_building(x, B_SPORE_TOWER) < 4 && nh) {
        int i = organ_spot(x, B_SPORE_TOWER, holdings, nh);
        if (i >= 0) do_grow_organ(x, i, B_SPORE_TOWER);
    }
    /* Overgrow holdings with good odds. */
    for (int k = 0; k < nh; k++)
        if (!can_overgrow(x, holdings[k]) && overgrow_odds(x, holdings[k]) >= 70) do_overgrow(x, holdings[k], NULL);
    /* Spores: pacts, then dreams. */
    for (int f = 0; f < x->faction_count; f++) {
        if (!newcomer(x, f)) continue;
        if (!can_offer_pact(x, f)) do_offer_pact(x, f);
        else if (!x->play.pact[f] && x->play.trust[f] < WP_PACT_TRUST && weave(x)->influence >= WP_WHISPER_COST + 4) do_whisper(x, f);
    }
    /* Grow into open plains beside the forest joined to the heart, a few a year. */
    static uint8_t joined[MAP_MAX_TILES];
    int grown = 0;
    for (int i = 0; i < tile_count(x) && grown < 3 && weave(x)->credits > 120; i++) {
        if (can_grow(x, i)) continue;
        weave_core(x, joined);
        int nb[6], m = hex_neighbors(i, x->world.width, x->world.height, nb);
        bool touch = false;
        for (int k = 0; k < m; k++) touch |= joined[nb[k]];
        if (touch && !do_grow(x, i)) grown++;
    }
    end_turn(x);
}

static void play_weave(Game *x, bool active) {
    for (int y = 0; y < WP_YEARS && !x->over; y++) {
        if (active) weave_bot_year(x);
        else end_turn(x);
    }
}

static void test_balance(void) {
    bool detail = getenv("INH_BALANCE_DETAIL") != NULL;
    int passive_wins = 0, active_wins = 0, active_losses = 0;
    for (unsigned seed = 1; seed <= 12; seed++) {
        game_new_campaign(&scratch, seed, CAMPAIGN_WEAVE);
        play_weave(&scratch, false);
        bool pw = scratch.play.outcome == OUTCOME_ANSWERED;
        passive_wins += pw;
        int f0, a0, p0, t0;
        answered(&scratch, &f0, &a0, &p0, &t0);
        int forest0 = weave_health(&scratch);
        bool lost0 = scratch.over;
        game_new_campaign(&g, seed, CAMPAIGN_WEAVE);
        play_weave(&g, true);
        bool won = g.play.outcome == OUTCOME_ANSWERED;
        active_wins += won;
        active_losses += g.over;
        if (detail) {
            int fl, ab, pa, to;
            answered(&g, &fl, &ab, &pa, &to);
            printf("seed %2u passive: %s, %d fled %d absorbed %d pacts, forest %d%% | active: %s year %d, %d fled %d absorbed %d pacts, forest %d%%, biomass %d%s\n", seed,
                   pw ? "won" : lost0 ? "lost" : "endured", f0, a0, p0, forest0, won ? "won" : g.over ? "lost" : "endured", won ? g.play.goal_turn / 4 : years_played(&g), fl, ab, pa,
                   weave_health(&g), weave(&g)->credits, g.over ? g.over_reason : "");
        }
    }
    if (detail) printf("passive wins %d; active wins %d, losses %d\n", passive_wins, active_wins, active_losses);
    CHECK(passive_wins <= 3, "a Weave that does nothing answered the newcomers on %d of 12 maps", passive_wins);
    CHECK(active_wins >= 6, "a Weave that plays answered them on only %d of 12 maps", active_wins);
    CHECK(active_losses <= 3, "a Weave that plays died on %d of 12 maps", active_losses);
}

void test_weaveplay(void) {
    test_setup();
    test_year();
    test_growth();
    test_overgrow();
    test_spores();
    test_lobes();
    test_balance();
}
