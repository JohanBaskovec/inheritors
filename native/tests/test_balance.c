/* The balance check (tests/balance.test.ts in the TypeScript game): guard
 * rails, not exact targets. The computer plays every house, yours included,
 * for 100 seasons (25 years) on 12 maps, each with its own drawn houses and
 * families, with wars, leavers, courts, the Vael and the Weave. Cards for
 * your house go unanswered, as they do for the TypeScript game's computer. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "config.h"
#include "game.h"

#define SEEDS 12
#define SEASONS 100

typedef struct {
    unsigned seed;
    bool over;
    int turn;
    int houses; /* faction count at the start */
    bool used[FACTION_MAX];
    int lowest[FACTION_MAX];
    bool warred[FACTION_MAX];
    int land_before[FACTION_MAX], land_after[FACTION_MAX];
    int population[FACTION_MAX];
    bool gone[FACTION_MAX];
    int player;
    double low[RES_COUNT], high[RES_COUNT], end_share[RES_COUNT];
    double held; /* share of the planet held by houses at the end */
    char over_reason[160];
} Run;

static Game g;

static int land_of(int f) {
    int n = 0;
    for (int i = 0; i < world_size(&g.world); i++) n += g.world.tiles[i].owner == f;
    return n;
}

static void play(unsigned seed, Run *r) {
    memset(r, 0, sizeof *r);
    game_new(&g, seed);
    r->seed = seed;
    r->player = g.player;
    r->houses = g.faction_count;
    player(&g)->ai = true;
    for (int f = 0; f < g.faction_count; f++) {
        r->used[f] = g.factions[f].used && !g.factions[f].gone;
        r->lowest[f] = 1 << 30;
        r->land_before[f] = land_of(f);
    }
    for (int res = 0; res < RES_COUNT; res++) r->low[res] = 1e9, r->high[res] = 0;
    for (int k = 0; k < SEASONS && !g.over; k++) {
        end_turn(&g);
        g.event_count = 0;
        for (int w = 0; w < WAR_MAX; w++) {
            if (!g.wars[w].on) continue;
            for (int f = 0; f < g.faction_count; f++)
                if (in_war(&g.wars[w], f)) r->warred[f] = true;
        }
        for (int f = 0; f < g.faction_count; f++)
            if (r->used[f] && g.factions[f].population < r->lowest[f]) r->lowest[f] = g.factions[f].population;
        for (int res = 0; res < RES_COUNT; res++) {
            if (!res_traded(res)) continue;
            double share = g.market.prices[res] / RESOURCES[res].base_price;
            if (share < r->low[res]) r->low[res] = share;
            if (share > r->high[res]) r->high[res] = share;
        }
    }
    r->over = g.over;
    r->turn = g.turn;
    snprintf(r->over_reason, sizeof r->over_reason, "%s", g.over_reason);
    int held = 0;
    for (int i = 0; i < world_size(&g.world); i++) {
        int o = g.world.tiles[i].owner;
        held += o >= 0 && o < g.faction_count && r->used[o];
    }
    r->held = (double)held / world_size(&g.world);
    for (int f = 0; f < g.faction_count; f++) {
        r->land_after[f] = land_of(f);
        r->population[f] = g.factions[f].population;
        r->gone[f] = g.factions[f].gone;
    }
    for (int res = 0; res < RES_COUNT; res++)
        if (res_traded(res)) r->end_share[res] = g.market.prices[res] / RESOURCES[res].base_price;
}

static int any_war(const Run *r) {
    for (int f = 0; f < r->houses; f++)
        if (r->used[f] && r->warred[f]) return 1;
    return 0;
}

static double gap(const Run *r) {
    int most = 0, least = 1 << 30;
    for (int f = 0; f < r->houses; f++) {
        if (!r->used[f] || r->gone[f]) continue;
        if (r->population[f] > most) most = r->population[f];
        if (r->population[f] < least) least = r->population[f];
    }
    return (double)most / (least > 1 ? least : 1);
}

static int by_value(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

void test_balance(void) {
    static Run runs[SEEDS];
    for (int s = 0; s < SEEDS; s++) play((unsigned)(s + 1), &runs[s]);

    /* Every map plays the whole span. */
    for (int s = 0; s < SEEDS; s++) CHECK(!runs[s].over && runs[s].turn == SEASONS, "seed %u: over at turn %d: %s", runs[s].seed, runs[s].turn, runs[s].over_reason);

    /* No house collapses below its starting colonists without a war, and every one grows. */
    for (int s = 0; s < SEEDS; s++) {
        const Run *r = &runs[s];
        for (int f = 0; f < r->houses; f++) {
            if (!r->used[f] || r->warred[f]) continue;
            CHECK(r->lowest[f] >= HOUSE_START_POPULATION, "seed %u house %d: lowest %d", r->seed, f, r->lowest[f]);
            CHECK(r->population[f] >= HOUSE_START_POPULATION * 3, "seed %u house %d: %d colonists at the end", r->seed, f, r->population[f]);
        }
    }

    /* Prices stay within sane bounds, and the goods every house makes still sell for something. */
    for (int s = 0; s < SEEDS; s++) {
        const Run *r = &runs[s];
        for (int res = 0; res < RES_COUNT; res++) {
            if (!res_traded(res)) continue;
            CHECK(r->low[res] >= 0.15, "seed %u %s low %.2f", r->seed, RESOURCES[res].lower, r->low[res]);
            CHECK(r->high[res] <= 5, "seed %u %s high %.2f", r->seed, RESOURCES[res].lower, r->high[res]);
        }
        const int staple[] = {RES_ORE, RES_ALLOY, RES_FOOD, RES_WATER};
        for (int k = 0; k < 4; k++) CHECK(r->end_share[staple[k]] >= 0.3, "seed %u %s at the end %.2f", r->seed, RESOURCES[staple[k]].lower, r->end_share[staple[k]]);
    }

    /* Land gets claimed: every house spreads by half again without a war, and a good part of the planet is held. */
    for (int s = 0; s < SEEDS; s++) {
        const Run *r = &runs[s];
        for (int f = 0; f < r->houses; f++)
            if (r->used[f] && !r->gone[f] && !r->warred[f]) CHECK(r->land_after[f] > r->land_before[f] * 1.5, "seed %u house %d: land %d -> %d", r->seed, f, r->land_before[f], r->land_after[f]);
        CHECK(r->held > 0.15, "seed %u: %.0f%% held", r->seed, r->held * 100);
    }

    /* Wars break out on some maps but not all, and no house is gone without a war. */
    int with_war = 0;
    for (int s = 0; s < SEEDS; s++) with_war += any_war(&runs[s]);
    CHECK(with_war >= 2 && with_war <= SEEDS - 2, "%d of %d maps saw war", with_war, SEEDS);
    for (int s = 0; s < SEEDS; s++)
        for (int f = 0; f < runs[s].houses; f++)
            if (runs[s].used[f] && runs[s].gone[f]) CHECK(runs[s].warred[f], "seed %u house %d gone without a war", runs[s].seed, f);

    /* The gap between the biggest and smallest house stays narrow. */
    double gaps[SEEDS];
    char all[256] = "";
    for (int s = 0; s < SEEDS; s++) {
        gaps[s] = gap(&runs[s]);
        snprintf(all + strlen(all), sizeof all - strlen(all), " %.1f", gaps[s]);
    }
    /* One map in a few dozen runs past 7 even in the turn-based economy, from small differences early on. */
    for (int s = 0; s < SEEDS; s++)
        if (!any_war(&runs[s])) CHECK(gaps[s] < 8, "seed %u: gap %.1f without a war", runs[s].seed, gaps[s]);
    qsort(gaps, SEEDS, sizeof gaps[0], by_value);
    CHECK(gaps[SEEDS / 2] < 4.5, "median gap %.1f, all%s", gaps[SEEDS / 2], all);

    /* Your house, played by the same planner, keeps pace with the rivals. */
    double yours = 0, theirs = 0;
    int n = 0;
    for (int s = 0; s < SEEDS; s++) {
        const Run *r = &runs[s];
        yours += r->population[r->player];
        for (int f = 0; f < r->houses; f++)
            if (r->used[f] && f != r->player) theirs += r->population[f], n++;
    }
    yours /= SEEDS;
    theirs /= n ? n : 1;
    CHECK(yours > theirs * 0.75, "yours %.1f, theirs %.1f", yours, theirs);

    int lowest = 1 << 30, most = 0;
    double cheapest = 1e9, dearest = 0;
    for (int s = 0; s < SEEDS; s++) {
        for (int f = 0; f < runs[s].houses; f++) {
            if (!runs[s].used[f] || runs[s].gone[f]) continue;
            if (runs[s].population[f] < lowest) lowest = runs[s].population[f];
            if (runs[s].population[f] > most) most = runs[s].population[f];
        }
        for (int res = 0; res < RES_COUNT; res++) {
            if (!res_traded(res)) continue;
            if (runs[s].low[res] < cheapest) cheapest = runs[s].low[res];
            if (runs[s].high[res] > dearest) dearest = runs[s].high[res];
        }
    }
    if (getenv("INH_BALANCE_DETAIL"))
        for (int s = 0; s < SEEDS; s++) {
            const Run *r = &runs[s];
            printf("    seed %2u: war %d gap %5.1f held %2.0f%% |", r->seed, any_war(r), gap(r), r->held * 100);
            for (int f = 0; f < r->houses; f++)
                if (r->used[f]) printf(" %s%d:%d(%d>%d)", r->warred[f] ? "*" : "", f, r->population[f], r->land_before[f], r->land_after[f]);
            printf("\n");
        }
    printf("  balance over %d maps x 25 years: colonists %d to %d at the end, yours %.0f vs theirs %.0f; %d maps with war; median gap %.1f; prices %.2f to %.2f "
           "of base\n",
           SEEDS, lowest, most, yours, theirs, with_war, gaps[SEEDS / 2], cheapest, dearest);
}
