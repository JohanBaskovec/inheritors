/* The federation's council, influence and what the houses think of each
 * other (src/sim/council.ts, relations.ts and the politics half of
 * rivals.ts in the TypeScript game). Every member sits on the council with
 * seats from its wealth, land and influence; each 1 March it votes on one
 * change to the colony's laws, put by you or by the house with the most
 * influence to spend. Leaving the federation, readmission and calls to war
 * come with the wars. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "util.h"

static void news(SeasonReport *rep, const char *fmt, ...);

static int clamp100(int n) { return imax(-100, imin(100, n)); }

static bool in_play(const Game *g, int f) { return f >= 0 && f < g->faction_count && g->factions[f].used && !g->factions[f].gone; }

/* --- Opinion ------------------------------------------------------------------------------ */

int opinion_of(const Game *g, int from, int to) {
    if (from == to) return 0;
    const Person *a = head_of(g, from), *b = head_of(g, to);
    int lean = a && b ? BELIEF_LEAN * belief_affinity(a->belief, b->belief) : 0;
    return clamp100(g->opinion[from][to] + lean);
}

void shift_opinion(Game *g, int from, int to, int delta) {
    if (from == to || !delta || from < 0 || to < 0 || from >= FACTION_MAX || to >= FACTION_MAX) return;
    g->opinion[from][to] = (int8_t)clamp100(g->opinion[from][to] + delta);
}

const char *opinion_word(int n) {
    if (n >= 40) return "friendly";
    if (n >= 10) return "warm";
    if (n > -10) return "neutral";
    if (n > -40) return "cold";
    return "hostile";
}

void opinion_on_succession(Game *g, int f) {
    for (int to = 0; to < g->faction_count; to++) g->opinion[f][to] = (int8_t)js_round(g->opinion[f][to] * OPINION_KEPT_ON_SUCCESSION);
}

/* --- Seats and influence ------------------------------------------------------------------ */

static int halls_taken(const Game *g, int f) {
    int n = 0;
    for (int i = 0; i < world_size(&g->world); i++) n += g->world.tiles[i].owner == f && g->world.tiles[i].building == B_HALL && i != g->factions[f].capital;
    return n;
}

int seats_of(const Game *g, int f) {
    if (!in_play(g, f) || !g->factions[f].member) return 0;
    const Faction *h = &g->factions[f];
    int land = 0;
    for (int i = 0; i < world_size(&g->world); i++) land += g->world.tiles[i].owner == f;
    int n = 1 + imax(0, h->credits) / CREDITS_PER_SEAT + land / LAND_PER_SEAT + imax(0, h->influence) / INFLUENCE_PER_SEAT + halls_taken(g, f) -
            (h->scandal > 0 ? SCANDAL_SEATS : 0);
    return imax(1, imin(SEAT_CAP, n));
}

int total_seats(const Game *g) {
    int n = 0;
    for (int f = 0; f < g->faction_count; f++) n += seats_of(g, f);
    return n;
}

int influence_income(const Game *g, int f) {
    int diplomacy = 0;
    if (head_of(g, f)) {
        HouseEffects e;
        house_effects(g, f, &e);
        diplomacy = e.skills[SK_DIPLOMACY];
    }
    return INFLUENCE_BASE + diplomacy / INFLUENCE_PER_DIPLOMACY + halls_taken(g, f) * INFLUENCE_PER_HALL + governor_influence(g, f);
}

int law_preference(const Game *g, int f, int law, int option) {
    if (law < 0 || law >= LAW_COUNT || option < 0 || option >= LAW_OPTIONS) return 0;
    return AGENDAS[agenda_of(g, f)].laws[law][option];
}

int next_session(int day) {
    int d = imax(day, 0) / DAYS_PER_YEAR * DAYS_PER_YEAR + SESSION_YEAR_DAY;
    if (d < day) d += DAYS_PER_YEAR;
    return imax(d, DAYS_PER_YEAR + SESSION_YEAR_DAY);
}

/* --- Motions ------------------------------------------------------------------------------- */

static void vote_of(int score, int8_t *vote, bool *wavering) {
    *vote = score > 0 ? VOTE_FOR : score < 0 ? VOTE_AGAINST : VOTE_ABSTAIN;
    *wavering = abs(score) < WAVER_BELOW;
}

/* Whether you sit at the council table yourself. */
static bool sitting(const Game *g) { return player_c(g)->member && !player_c(g)->ai; }

/* How each member other than you will vote. */
static Motion make_motion(Game *g, int law, int option, int proposer) {
    Motion m;
    memset(&m, 0, sizeof m);
    m.law = (int8_t)law, m.option = (int8_t)option, m.proposer = (int8_t)proposer;
    int current = g->laws[law];
    for (int f = 0; f < g->faction_count; f++) {
        if (f == g->player || !in_play(g, f) || !g->factions[f].member) continue;
        int score = (law_preference(g, f, law, option) - law_preference(g, f, law, current)) * 10 + (int)js_round(game_rand(g) * 8 - 4);
        /* Friends of the one proposing lean its way, rivals against. */
        score += (int)js_round(opinion_of(g, f, proposer) / 5.0);
        if (proposer == f) score = 100;
        m.votes[f].seats = (int8_t)seats_of(g, f);
        vote_of(score, &m.votes[f].vote, &m.votes[f].wavering);
    }
    m.player_seats = (int8_t)(sitting(g) ? seats_of(g, g->player) : 0);
    return m;
}

void tally_motion(const Motion *m, int yours, bool lobby, int *for_seats, int *against_seats) {
    *for_seats = yours == VOTE_FOR ? m->player_seats : 0;
    *against_seats = yours == VOTE_AGAINST ? m->player_seats : 0;
    for (int f = 0; f < FACTION_MAX; f++) {
        if (!m->votes[f].seats) continue;
        int vote = lobby && m->votes[f].wavering && f != m->proposer && yours != VOTE_ABSTAIN ? yours : m->votes[f].vote;
        if (vote == VOTE_FOR) *for_seats += m->votes[f].seats;
        if (vote == VOTE_AGAINST) *against_seats += m->votes[f].seats;
    }
}

static void lower_first(char *s) {
    if (s[0] >= 'A' && s[0] <= 'Z') s[0] = (char)(s[0] + 32);
}

static void add_motion_choice(Game *g, PendingEvent *e, const char *label, int yours, bool lobby) {
    const Motion *m = &e->motion;
    Choice *c = &e->choices[e->choice_count++];
    snprintf(c->label, sizeof c->label, "%s", label);
    int fs, as;
    tally_motion(m, yours, lobby, &fs, &as);
    if (lobby) c->effects[c->effect_count++] = (Effect){.kind = EF_INFLUENCE, .amount = -LOBBY_COST};
    if (fs <= as) {
        snprintf(c->note, sizeof c->note, "Fails %d seats to %d: nothing changes", fs, as);
    } else if (m->kind == MOTION_READMIT) {
        c->effects[c->effect_count++] = (Effect){.kind = EF_READMIT, .who = m->subject};
        snprintf(c->note, sizeof c->note, "Passes %d seats to %d: %s sits on the council again", fs, as, g->factions[m->subject].name);
    } else if (m->kind == MOTION_WAR) {
        c->effects[c->effect_count++] = (Effect){.kind = EF_JOIN_WAR, .amount = m->war};
        snprintf(c->note, sizeof c->note, "Passes %d seats to %d: every member goes to war", fs, as);
    } else {
        c->effects[c->effect_count++] = (Effect){.kind = EF_LAW, .what = m->law, .amount = m->option};
        char law[32], option[32];
        snprintf(law, sizeof law, "%s", LAWS[m->law].name);
        snprintf(option, sizeof option, "%s", LAWS[m->law].options[m->option].name);
        lower_first(law), lower_first(option);
        snprintf(c->note, sizeof c->note, "Passes %d seats to %d: %s becomes %s", fs, as, law, option);
    }
    if (m->kind != MOTION_LAW) return;
    if (yours == VOTE_ABSTAIN) return;
    int current = g->laws[m->law];
    for (int f = 0; f < g->faction_count && c->effect_count < CHOICE_EFFECTS; f++) {
        if (f == g->player || !in_play(g, f)) continue;
        if (f == m->proposer) {
            c->effects[c->effect_count++] = (Effect){.kind = EF_OPINION, .who = (int16_t)f, .amount = yours == VOTE_FOR ? OPINION_PROPOSER : -OPINION_PROPOSER};
            continue;
        }
        int care = law_preference(g, f, m->law, m->option) - law_preference(g, f, m->law, current);
        if (abs(care) >= 2) {
            bool with_them = (care > 0) == (yours == VOTE_FOR);
            c->effects[c->effect_count++] = (Effect){.kind = EF_OPINION, .who = (int16_t)f, .amount = with_them ? OPINION_CARES : -OPINION_CARES};
        }
    }
}

/* Lobbying is offered only where it would move seats. */
static void lobby_options(const Motion *m, bool *lobby_for, bool *lobby_against) {
    int f0, a0, f1, a1;
    tally_motion(m, VOTE_FOR, false, &f0, &a0);
    tally_motion(m, VOTE_FOR, true, &f1, &a1);
    *lobby_for = f1 != f0;
    tally_motion(m, VOTE_AGAINST, false, &f0, &a0);
    tally_motion(m, VOTE_AGAINST, true, &f1, &a1);
    *lobby_against = a1 != a0;
}

static void motion_card(Game *g, const Motion *m) {
    PendingEvent *e = queue_event(g, EV_COUNCIL, -1);
    if (!e) return;
    e->motion = *m;
    snprintf(e->title, sizeof e->title, "The council meets");
    if (m->kind != MOTION_LAW) {
        const char *name = g->factions[m->subject].name;
        e->subject = head_of(g, m->subject) ? g->factions[m->subject].head : -1;
        if (m->kind == MOTION_READMIT)
            snprintf(e->text, sizeof e->text, "%s left the federation and asks to come back. If the members agree, it sits on the council again and may not fight any member.", name);
        else
            snprintf(e->text, sizeof e->text, "%s was attacked by an outsider and asks the federation to go to war as one. If the motion passes, every member joins the war, you included.", name);
        add_motion_choice(g, e, "Vote for", VOTE_FOR, false);
        add_motion_choice(g, e, "Vote against", VOTE_AGAINST, false);
        add_motion_choice(g, e, "Abstain", VOTE_ABSTAIN, false);
        return;
    }
    const LawDef *law = &LAWS[m->law];
    char name[32], now[32], to[32];
    snprintf(name, sizeof name, "%s", law->name);
    lower_first(name);
    snprintf(now, sizeof now, "%s", law->options[g->laws[m->law]].name);
    snprintf(to, sizeof to, "%s", law->options[m->option].name);
    lower_first(now), lower_first(to);
    char who[64];
    if (m->proposer == g->player) snprintf(who, sizeof who, "You propose");
    else snprintf(who, sizeof who, "%s proposes", g->factions[m->proposer].name);
    snprintf(e->text, sizeof e->text, "%s to change %s from %s to %s. %s", who, name, now, to, law->options[m->option].effect);
    bool lobby_for, lobby_against;
    lobby_options(m, &lobby_for, &lobby_against);
    if (m->proposer == g->player) {
        add_motion_choice(g, e, "Call the vote", VOTE_FOR, false);
        if (lobby_for) add_motion_choice(g, e, "Lobby the waverers, then vote", VOTE_FOR, true);
        Choice *c = &e->choices[e->choice_count++];
        snprintf(c->label, sizeof c->label, "Withdraw the motion");
        snprintf(c->note, sizeof c->note, "Nothing changes");
    } else {
        add_motion_choice(g, e, "Vote for", VOTE_FOR, false);
        if (lobby_for) add_motion_choice(g, e, "Lobby the waverers, vote for", VOTE_FOR, true);
        add_motion_choice(g, e, "Vote against", VOTE_AGAINST, false);
        if (lobby_against) add_motion_choice(g, e, "Lobby the waverers, vote against", VOTE_AGAINST, true);
        add_motion_choice(g, e, "Abstain", VOTE_ABSTAIN, false);
    }
}

static double aggression_of(const Game *g, int f) {
    const Person *h = head_of(g, f);
    return h ? temper_aggression(h) : 0;
}

Motion readmit_motion(const Game *g, int f) {
    Motion m;
    memset(&m, 0, sizeof m);
    m.kind = MOTION_READMIT, m.subject = (int8_t)f, m.proposer = (int8_t)f;
    for (int v = 0; v < g->faction_count; v++) {
        if (v == f || v == g->player || !in_play(g, v) || !g->factions[v].member) continue;
        m.votes[v].seats = (int8_t)seats_of(g, v);
        vote_of(opinion_of(g, v, f) + 1, &m.votes[v].vote, &m.votes[v].wavering);
    }
    m.player_seats = (int8_t)(sitting(g) && f != g->player ? seats_of(g, g->player) : 0);
    return m;
}

Motion war_motion(const Game *g, const War *w) {
    Motion m;
    memset(&m, 0, sizeof m);
    m.kind = MOTION_WAR, m.subject = w->defender, m.proposer = w->defender, m.war = (int16_t)w->id;
    for (int v = 0; v < g->faction_count; v++) {
        if (v == g->player || !in_play(g, v) || !g->factions[v].member) continue;
        m.votes[v].seats = (int8_t)seats_of(g, v);
        if (v == w->defender) {
            m.votes[v].vote = VOTE_FOR;
            continue;
        }
        double score = opinion_of(g, v, w->defender) - opinion_of(g, v, w->attacker) / 2.0 + aggression_of(g, v) * CALL_AGGRESSION + CALL_BIAS -
                       (in_truce(g, v, w->attacker) ? 30 : 0);
        vote_of((int)js_round(score), &m.votes[v].vote, &m.votes[v].wavering);
    }
    m.player_seats = (int8_t)(sitting(g) && !in_war(w, g->player) ? seats_of(g, g->player) : 0);
    return m;
}

bool put_to_council(Game *g, const Motion *m, SeasonReport *rep) {
    char what[96];
    if (m->kind == MOTION_READMIT) snprintf(what, sizeof what, "letting %s back into the federation", g->factions[m->subject].name);
    else snprintf(what, sizeof what, "going to war for %s", g->factions[m->subject].name);
    if (sitting(g) && m->player_seats > 0) {
        motion_card(g, m);
        news(rep, "The council meets on %s.", what);
        return false;
    }
    int fs, as;
    tally_motion(m, VOTE_ABSTAIN, false, &fs, &as);
    news(rep, "The council voted on %s: %s, %d seats to %d.", what, fs > as ? "passed" : "failed", fs, as);
    return fs > as;
}

/* The change a house would most like to make, if any. */
static bool wish(const Game *g, int f, int *law_out, int *option_out) {
    int best = 0;
    for (int law = 0; law < LAW_COUNT; law++) {
        /* The undying trouble the council only once your family has a robot body. */
        if (law == LAW_UNDYING && !robot_count(g)) continue;
        int current = law_preference(g, f, law, g->laws[law]);
        for (int o = 0; o < LAWS[law].option_count; o++) {
            int gain = law_preference(g, f, law, o) - current;
            if (gain > best) best = gain, *law_out = law, *option_out = o;
        }
    }
    return best > 0;
}

/* --- The season ---------------------------------------------------------------------------- */

static void news(SeasonReport *rep, const char *fmt, ...) {
    if (!rep || rep->politics_count >= REPORT_NEWS) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(rep->politics[rep->politics_count++], NEWS_LEN, fmt, ap);
    va_end(ap);
}

static void motion_title(const Motion *m, char *out, int n) { snprintf(out, n, "%s: %s", LAWS[m->law].name, LAWS[m->law].options[m->option].name); }

static void council_session(Game *g, SeasonReport *rep) {
    if (!player_c(g)->member) g->proposal_law = -1;
    Motion m;
    bool have = false;
    if (g->proposal_law >= 0) {
        m = make_motion(g, g->proposal_law, g->proposal_option, g->player);
        g->proposal_law = -1;
        have = true;
    } else {
        /* The house with the most influence to spend puts what its head believes in to the vote. */
        int order[FACTION_MAX], n = 0;
        for (int f = 0; f < g->faction_count; f++)
            if (f != g->player && in_play(g, f) && g->factions[f].member && g->factions[f].influence >= AI_PROPOSE_ABOVE) order[n++] = f;
        for (int a = 1; a < n; a++)
            for (int b = a; b > 0 && g->factions[order[b]].influence > g->factions[order[b - 1]].influence; b--) {
                int t = order[b];
                order[b] = order[b - 1], order[b - 1] = t;
            }
        for (int k = 0; k < n && !have; k++) {
            int law, option;
            if (!wish(g, order[k], &law, &option)) continue;
            m = make_motion(g, law, option, order[k]);
            g->factions[order[k]].influence -= PROPOSE_COST;
            have = true;
        }
    }
    if (!have) {
        news(rep, "The council met; no one proposed a change.");
        return;
    }
    char title[64];
    motion_title(&m, title, sizeof title);
    if (!sitting(g)) {
        /* Without you at the table, the members vote among themselves. */
        int fs, as;
        tally_motion(&m, VOTE_ABSTAIN, false, &fs, &as);
        if (fs > as) g->laws[m.law] = m.option;
        news(rep, "The council voted on %s: %s, %d seats to %d.", title, fs > as ? "passed" : "failed", fs, as);
        return;
    }
    motion_card(g, &m);
    news(rep, "The council meets on %s.", title);
}

void council_day(Game *g, SeasonReport *rep) {
    if (g->day == next_session(g->day)) council_session(g, rep);
}

void politics_season(Game *g, SeasonReport *rep) {
    int before = player_c(g)->influence;
    /* The council pays out the trade tax by seats. */
    int dividend = LAW_DIVIDEND_PER_SEAT[g->laws[LAW_TAX]];
    for (int f = 0; f < g->faction_count; f++) {
        if (!in_play(g, f)) continue;
        Faction *h = &g->factions[f];
        int paid = dividend * seats_of(g, f);
        h->credits += paid;
        if (paid && f == g->player) news(rep, "The council paid you %d credits from the trade tax.", paid);
        if (h->scandal > 0) h->scandal--;
        h->influence = imin(INFLUENCE_MAX, h->influence + influence_income(g, f));
    }
    /* What happened between houses fades, a little each season. */
    for (int a = 0; a < FACTION_MAX; a++)
        for (int b = 0; b < FACTION_MAX; b++) {
            int8_t *o = &g->opinion[a][b];
            *o = (int8_t)(*o > 0 ? *o - 1 : *o < 0 ? *o + 1 : 0);
        }
    if (rep) rep->influence = player_c(g)->influence - before;
}

/* --- Your motions -------------------------------------------------------------------------- */

const char *can_propose(const Game *g, int law, int option) {
    static char why[64];
    if (law < 0 || law >= LAW_COUNT || option < 0 || option >= LAWS[law].option_count) return "No such law";
    if (g->laws[law] == option) return "Already the law";
    if (!player_c(g)->member) return "Only members of the federation sit on its council";
    if (g->proposal_law >= 0) return "You already have a motion before the council";
    if (player_c(g)->influence < PROPOSE_COST) {
        snprintf(why, sizeof why, "Needs %d influence, you have %d", PROPOSE_COST, player_c(g)->influence);
        return why;
    }
    return NULL;
}

const char *do_propose(Game *g, int law, int option) {
    const char *why = can_propose(g, law, option);
    if (why) return why;
    player(g)->influence -= PROPOSE_COST;
    g->proposal_law = (int8_t)law, g->proposal_option = (int8_t)option;
    return NULL;
}
