/* Diplomacy between any two houses: gifts, trade agreements, lent workers,
 * alliances, protection and marriages. The computer's houses make and answer
 * offers by the same rules as you. (Envoys and spies come with the court.) */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "util.h"

#define BIT(f) ((uint8_t)(1u << (f)))
#define MINUS "\xe2\x88\x92"

static bool party(const Deal *d, int f) { return d->on && (d->a == f || d->b == f); }
static int other(const Deal *d, int f) { return d->a == f ? d->b : d->a; }

static const char *name_of(const Game *g, int f, bool capital) {
    if (f == g->player) return capital ? "Your house" : "your house";
    return g->factions[f].name;
}

static double aggression(const Game *g, int f) {
    const Person *h = head_of(g, f);
    return h ? temper_aggression(h) : 0;
}

static void politics_news(SeasonReport *rep, const char *line) {
    if (!rep || rep->politics_count >= REPORT_NEWS) return;
    snprintf(rep->politics[rep->politics_count++], NEWS_LEN, "%s", line);
}

static const char *say(const char *fmt, ...) {
    static char out[4][128];
    static int k;
    k = (k + 1) % 4;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out[k], sizeof out[k], fmt, ap);
    va_end(ap);
    return out[k];
}

bool deals_with(const Game *g, int f) { return f >= 0 && f < g->faction_count && g->factions[f].used && !g->factions[f].gone; }

const Deal *deal_between(const Game *g, int a, int b, int kind) {
    for (int k = 0; k < DEAL_MAX; k++) {
        const Deal *d = &g->deals[k];
        if (d->kind == kind && party(d, a) && party(d, b)) return d;
    }
    return NULL;
}

const Deal *deal_by_id(const Game *g, int id) {
    for (int k = 0; k < DEAL_MAX; k++)
        if (g->deals[k].on && g->deals[k].id == id) return &g->deals[k];
    return NULL;
}

bool pledged(const Game *g, int a, int b) { return deal_between(g, a, b, DEAL_ALLIANCE) || deal_between(g, a, b, DEAL_PROTECTION); }

uint8_t defenders_of(const Game *g, int f) {
    uint8_t out = 0;
    for (int k = 0; k < DEAL_MAX; k++) {
        const Deal *d = &g->deals[k];
        if (d->kind == DEAL_ALLIANCE && party(d, f)) out |= BIT(other(d, f));
        else if (d->kind == DEAL_PROTECTION && d->on && d->b == f) out |= BIT(d->a);
    }
    return out;
}

uint8_t defended_by(const Game *g, int f) {
    uint8_t out = 0;
    for (int k = 0; k < DEAL_MAX; k++) {
        const Deal *d = &g->deals[k];
        if (d->kind == DEAL_ALLIANCE && party(d, f)) out |= BIT(other(d, f));
        else if (d->kind == DEAL_PROTECTION && d->on && d->a == f) out |= BIT(d->b);
    }
    return out;
}

static int bits(uint8_t m) {
    int n = 0;
    for (; m; m &= (uint8_t)(m - 1)) n++;
    return n;
}

bool kin(const Game *g, int a, int b) {
    for (int k = 0; k < g->people_count; k++) {
        const Person *c = &g->people[k];
        if (!alive(c) || c->spouse < 0 || !alive(&g->people[c->spouse])) continue;
        if ((c->household == a && c->house == b) || (c->household == b && c->house == a)) return true;
    }
    return false;
}

/* A house's strongest foe: one at war with it, or that hates it, by strength. */
static double threat(const Game *g, int f) {
    double worst = 0;
    for (int x = 0; x < g->faction_count; x++) {
        if (x == f || !deals_with(g, x)) continue;
        if (war_between_c(g, x, f) || opinion_of(g, x, f) <= HOSTILE_AT) worst = fmax(worst, field_strength(g, x));
    }
    return worst;
}

static bool foe(const Game *g, int a, int x) { return war_between_c(g, a, x) || opinion_of(g, a, x) <= HOSTILE_AT; }

/* Foes the two share: houses at war with or hated by both. */
static bool shared_foe(const Game *g, int a, int b) {
    for (int x = 0; x < g->faction_count; x++)
        if (x != a && x != b && deals_with(g, x) && foe(g, a, x) && foe(g, b, x)) return true;
    return false;
}

static bool wed_block(const Game *g, const Person *c, const char **why) {
    if (c->spouse >= 0 && alive(&g->people[c->spouse])) return *why = say("%s is married", c->name), true;
    int age = age_of(c, g->day);
    if (age < ADULT_AGE + 2) return *why = say("%s is too young", c->name), true;
    if (age > ROBOT_MATCH_AGE && c->fate != FATE_ROBOT) return *why = say("%s is past the age of matches", c->name), true;
    return false;
}

const char *offer_block(const Game *g, int from, int to, const Offer *o) {
    if (!deals_with(g, from) || !deals_with(g, to) || from == to) return "They do not deal with you";
    if (war_between_c(g, from, to)) return "You are at war";
    const Faction *f = &g->factions[from];
    switch (o->kind) {
    case OFFER_GIFT: return f->credits < o->credits ? say("Costs %d credits, you have %d", o->credits, f->credits) : NULL;
    case OFFER_TRADE: return deal_between(g, from, to, DEAL_TRADE) ? "Already trading" : NULL;
    case OFFER_WORKERS: {
        if (deal_between(g, from, to, DEAL_WORKERS)) return "Workers are already lent between you";
        int lender = o->give ? from : to, borrower = o->give ? to : from;
        if (g->factions[lender].population < LENT_WORKERS + 4) return o->give ? "You have too few colonists" : "They have too few colonists";
        if (g->factions[borrower].credits < LENT_WORKERS * WORKER_PAY * 2) return o->give ? "They cannot pay" : "You cannot pay";
        return NULL;
    }
    case OFFER_ALLIANCE:
        if (deal_between(g, from, to, DEAL_ALLIANCE)) return "Already allies";
        if (deal_between(g, from, to, DEAL_PROTECTION)) return "One of you already protects the other";
        return NULL;
    case OFFER_PROTECTION: {
        if (pledged(g, from, to)) return "Already bound to each other";
        int protector = o->give ? from : to, ward = o->give ? to : from;
        for (int k = 0; k < DEAL_MAX; k++)
            if (g->deals[k].on && g->deals[k].kind == DEAL_PROTECTION && g->deals[k].b == ward)
                return ward == g->player ? "You already have a protector" : say("%s already has a protector", g->factions[ward].name);
        if (field_strength(g, protector) < fmax(1, field_strength(g, ward)) * PROTECTOR_STRENGTH)
            return o->give ? "Your army is not strong enough to protect them" : "Their army is not strong enough to protect you";
        return NULL;
    }
    case OFFER_MARRIAGE: {
        if (o->who < 0 || o->who >= g->people_count || o->spouse < 0 || o->spouse >= g->people_count) return "No such person";
        const Person *a = &g->people[o->who], *b = &g->people[o->spouse];
        if (!alive(a) || !alive(b)) return "No such person";
        if (a->household != from || b->household != to) return "Not of the two houses";
        const char *why;
        if (wed_block(g, a, &why) || wed_block(g, b, &why)) return why;
        if (a->sex == b->sex) return "The colony's registry weds a man and a woman";
        return NULL;
    }
    default: return "No such offer";
    }
}

static void reason(char *why, int n, const char *text) {
    if (!why) return;
    int len = (int)strlen(why);
    snprintf(why + len, n - len, "%s%s", len ? "; " : "", text);
}

int offer_answer(const Game *g, int from, int to, const Offer *o, char *why, int n) {
    if (why) why[0] = 0;
    int score = opinion_of(g, to, from);
    if (agent_in(g, from, POST_ENVOY, to) >= 0) score += ENVOY_ANSWER, reason(why, n, "your envoy speaks for you");
    switch (o->kind) {
    case OFFER_GIFT: reason(why, n, "a gift is always welcome"); return 100;
    case OFFER_TRADE:
        score += ANSWER_TRADE;
        if (agenda_of(g, to) == AG_MERCHANTS) score += ANSWER_MERCHANTS, reason(why, n, "merchants love a trade deal");
        break;
    case OFFER_WORKERS:
        if (o->give) {
            bool need = g->factions[to].short_handed;
            score += need ? ANSWER_WORKERS_NEEDED : ANSWER_WORKERS_NOT_NEEDED;
            reason(why, n, need ? "they are short of hands" : "they have hands enough");
        } else {
            bool spare = g->factions[to].idle >= LENT_WORKERS;
            score += spare ? ANSWER_WORKERS_SPARE : ANSWER_WORKERS_NOT_NEEDED;
            reason(why, n, spare ? "they have idle colonists" : "they need all their colonists");
        }
        break;
    case OFFER_ALLIANCE:
        score += ANSWER_ALLIANCE - (int)(aggression(g, to) * 10);
        if (shared_foe(g, from, to)) score += ANSWER_SHARED_FOE, reason(why, n, "you share a foe");
        if (bits(defended_by(g, to)) >= AI_MAX_ALLIANCES) score -= 100, reason(why, n, "they are bound to enough houses already");
        break;
    case OFFER_PROTECTION:
        if (o->give) {
            /* Asked to accept a protector, and pay for it. */
            score += ANSWER_PROTECT_ASK;
            if (threat(g, to) > field_strength(g, to)) score += ANSWER_PROTECT_THREAT, reason(why, n, "they feel threatened");
            else reason(why, n, "they feel safe enough");
        } else {
            /* Asked to protect: the tribute against the risk. */
            score += ANSWER_PROTECT_OFFER + (int)(aggression(g, to) * 10);
            if (wars_of(g, from)) score -= 30, reason(why, n, "you are at war");
        }
        break;
    case OFFER_MARRIAGE: {
        score += ANSWER_MARRIAGE;
        int head = g->factions[to].head, heir = head >= 0 ? find_heir(g, head) : -1;
        if (o->spouse == head || o->spouse == heir) score -= 200, reason(why, n, "they will not give up their head or heir");
        break;
    }
    default: break;
    }
    if (score < 0 && why && !why[0]) reason(why, n, "they do not think well enough of you");
    return score;
}

void answer_hint(const Game *g, int to, const Offer *o, char *out, int n) {
    char why[160];
    int score = offer_answer(g, g->player, to, o, why, sizeof why);
    /* An envoy or a spy at their court knows. */
    if (agent_in(g, g->player, POST_ENVOY, to) >= 0 || agent_in(g, g->player, POST_SPY, to) >= 0) {
        if (why[0]) snprintf(out, n, "They will %s (%s)", score >= 0 ? "agree" : "refuse", why);
        else snprintf(out, n, "They will %s", score >= 0 ? "agree" : "refuse");
    } else if (score >= 25) snprintf(out, n, "Likely to agree");
    else if (score <= -25) snprintf(out, n, "Unlikely to agree");
    else snprintf(out, n, "Hard to say: an envoy or a spy would know");
}

void wed(Game *g, int a, int b) {
    if (g->people[b].post) release_post(g, b);
    /* Marrying one of a house's blood into yours gives you a claim on it. */
    int house = g->people[b].house;
    if (g->people[a].household == g->player && house >= 0 && house != g->player) g->claims |= (uint8_t)(1u << house);
    for (int f = 0; f < g->faction_count; f++)
        if (g->factions[f].army.commander == b) g->factions[f].army.commander = -1;
    g->people[a].spouse = (int16_t)b;
    g->people[b].spouse = (int16_t)a;
    g->people[b].household = g->people[a].household;
}

static Deal *add_deal(Game *g, int kind, int a, int b, int until, int workers) {
    for (int k = 0; k < DEAL_MAX; k++) {
        Deal *d = &g->deals[k];
        if (d->on) continue;
        *d = (Deal){.on = true, .kind = (uint8_t)kind, .a = (int8_t)a, .b = (int8_t)b, .workers = (int8_t)workers, .id = ++g->next_deal_id,
                    .since = g->day, .until = until};
        return d;
    }
    return NULL;
}

void make_deal(Game *g, int from, int to, const Offer *o, char *line, int n) {
    char buf[NEWS_LEN];
    if (!line) line = buf, n = sizeof buf;
    line[0] = 0;
    switch (o->kind) {
    case OFFER_GIFT:
        g->factions[from].credits -= o->credits;
        g->factions[to].credits += o->credits;
        shift_opinion(g, to, from, imin(GIFT_CAP, (int)js_round(o->credits / 10.0 * GIFT_PER_10)));
        snprintf(line, n, "%s sent %s a gift of %d credits.", name_of(g, from, true), name_of(g, to, false), o->credits);
        break;
    case OFFER_TRADE:
        add_deal(g, DEAL_TRADE, from, to, g->day + TRADE_DAYS, 0);
        snprintf(line, n, "%s and %s began to trade, for %d years.", name_of(g, from, true), name_of(g, to, false), TRADE_DAYS / DAYS_PER_YEAR);
        break;
    case OFFER_WORKERS: {
        int lender = o->give ? from : to, borrower = o->give ? to : from;
        if (!add_deal(g, DEAL_WORKERS, lender, borrower, g->day + LENT_DAYS, LENT_WORKERS)) break;
        g->factions[lender].population -= LENT_WORKERS;
        g->factions[borrower].population += LENT_WORKERS;
        snprintf(line, n, "%s lent %s %d workers for %d years.", name_of(g, lender, true), name_of(g, borrower, false), LENT_WORKERS, LENT_DAYS / DAYS_PER_YEAR);
        break;
    }
    case OFFER_ALLIANCE:
        add_deal(g, DEAL_ALLIANCE, from, to, -1, 0);
        snprintf(line, n, "%s and %s are allies now.", name_of(g, from, true), name_of(g, to, false));
        break;
    case OFFER_PROTECTION: {
        int protector = o->give ? from : to, ward = o->give ? to : from;
        add_deal(g, DEAL_PROTECTION, protector, ward, -1, 0);
        snprintf(line, n, "%s took %s under its protection, for %d credits a quarter.", name_of(g, protector, true), name_of(g, ward, false), PROTECTION_TRIBUTE);
        break;
    }
    case OFFER_MARRIAGE: {
        wed(g, o->who, o->spouse);
        shift_opinion(g, to, from, WEDDING_OPINION);
        shift_opinion(g, from, to, WEDDING_OPINION);
        char a[48], b[48];
        full_name(g, &g->people[o->who], a, sizeof a);
        /* The spouse keeps the name of the blood. */
        full_name(g, &g->people[o->spouse], b, sizeof b);
        snprintf(line, n, "%s of %s married %s of %s.", a, name_of(g, from, false), b, name_of(g, to, false));
        break;
    }
    default: break;
    }
    if (o->kind != OFFER_GIFT) {
        shift_opinion(g, to, from, DEAL_OPINION);
        shift_opinion(g, from, to, DEAL_OPINION);
    }
    if (line[0] && (from == g->player || to == g->player || o->kind == OFFER_ALLIANCE || o->kind == OFFER_MARRIAGE)) add_chronicle(g, "%s", line);
}

void end_deal(Game *g, int id) {
    for (int k = 0; k < DEAL_MAX; k++) {
        Deal *d = &g->deals[k];
        if (!d->on || d->id != id) continue;
        d->on = false;
        if (d->kind == DEAL_WORKERS && d->workers) {
            int back = imin(d->workers, g->factions[d->b].population);
            g->factions[d->b].population -= back;
            if (!g->factions[d->a].gone) g->factions[d->a].population += back;
        }
    }
}

const char *can_offer(const Game *g, int to, const Offer *o) {
    if (to < 0 || to >= g->faction_count) return "No such house";
    if (within(g, g->offered[to], OFFER_WAIT_DAYS)) {
        static char why[112];
        char when[40];
        date_text(wait_ends(g->offered[to], OFFER_WAIT_DAYS), when, sizeof when);
        snprintf(why, sizeof why, "One offer to a house in three months: the next from %s", when);
        return why;
    }
    return offer_block(g, g->player, to, o);
}

const char *do_offer(Game *g, int to, const Offer *o) {
    const char *e = can_offer(g, to, o);
    if (e) return e;
    char why[128], line[NEWS_LEN - 16];
    int score = offer_answer(g, g->player, to, o, why, sizeof why);
    if (score >= 0) {
        make_deal(g, g->player, to, o, line, sizeof line);
        snprintf(g->offer_answer[to], NEWS_LEN, "They agreed. %s", line);
    } else {
        snprintf(g->offer_answer[to], NEWS_LEN, "They refused: %s.", why);
    }
    g->offered[to] = g->day + 1;
    return NULL;
}

const char *deal_name(int kind) {
    switch (kind) {
    case DEAL_TRADE: return "trade agreement";
    case DEAL_WORKERS: return "loan of workers";
    case DEAL_ALLIANCE: return "alliance";
    default: return "protection pact";
    }
}

const char *do_cancel_deal(Game *g, int id) {
    const Deal *d = deal_by_id(g, id);
    if (!d || !party(d, g->player)) return "No such agreement";
    int o = other(d, g->player), kind = d->kind;
    if (kind == DEAL_ALLIANCE || kind == DEAL_PROTECTION) shift_opinion(g, o, g->player, CANCEL_PACT_OPINION);
    end_deal(g, id);
    add_chronicle(g, "Your house ended its %s with %s.", deal_name(kind), g->factions[o].name);
    return NULL;
}

void deal_line(const Game *g, const Deal *d, int f, char *out, int n) {
    const char *o = g->factions[other(d, f)].name;
    char left[48] = "";
    if (d->until >= 0) {
        char span[32];
        span_text(d->until - g->day, span, sizeof span);
        snprintf(left, sizeof left, ", %s left", span);
    }
    switch (d->kind) {
    case DEAL_TRADE: snprintf(out, n, "Trading with %s: +%d credits a quarter%s", o, TRADE_INCOME, left); break;
    case DEAL_WORKERS:
        if (d->a == f) snprintf(out, n, "%d workers lent to %s: +%d credits a quarter%s", d->workers, o, d->workers * WORKER_PAY, left);
        else snprintf(out, n, "%d workers borrowed from %s: " MINUS "%d credits a quarter%s", d->workers, o, d->workers * WORKER_PAY, left);
        break;
    case DEAL_ALLIANCE: snprintf(out, n, "Allied with %s: each defends the other", o); break;
    default:
        if (d->a == f) snprintf(out, n, "Protecting %s: +%d credits a quarter, and you defend them", o, PROTECTION_TRIBUTE);
        else snprintf(out, n, "Protected by %s: " MINUS "%d credits a quarter, and they defend you", o, PROTECTION_TRIBUTE);
        break;
    }
}

/* --- War ------------------------------------------------------------------------------------- */

static void war_news(SeasonReport *rep, const char *line) {
    if (!rep || rep->war_count >= REPORT_NEWS) return;
    snprintf(rep->war[rep->war_count++], NEWS_LEN, "%s", line);
}

static bool card_open(const Game *g, int def) {
    for (int k = 0; k < g->event_count; k++)
        if (g->events[k].def == def) return true;
    return false;
}

/* Your ally or ward is attacked, or your ally goes to war: a card. */
static void ally_card(Game *g, const War *w, int friend_, int enemy, bool defending, const Deal *d) {
    PendingEvent *e = queue_event(g, EV_CALL, g->factions[friend_].head);
    if (!e) return;
    e->motion.subject = (int8_t)friend_;
    const char *fn = g->factions[friend_].name, *en = g->factions[enemy].name;
    if (defending) {
        snprintf(e->title, sizeof e->title, "%s is attacked", fn);
        snprintf(e->text, sizeof e->text, "%s has attacked %s. Your pact binds you to defend them; break it, and every house will hear of it.", en, fn);
    } else {
        snprintf(e->title, sizeof e->title, "%s goes to war", fn);
        snprintf(e->text, sizeof e->text, "Your ally %s has declared war on %s and asks you to join them.", fn, en);
    }
    Choice *yes = &e->choices[e->choice_count++];
    snprintf(yes->label, sizeof yes->label, "%s", defending ? "Keep faith" : "Join them");
    yes->effects[yes->effect_count++] = (Effect){.kind = EF_JOIN_SIDE, .what = defending ? 0 : 1, .amount = w->id};
    yes->effects[yes->effect_count++] = (Effect){.kind = EF_OPINION, .who = (int16_t)friend_, .amount = ANSWERED_OPINION};
    Choice *no = &e->choices[e->choice_count++];
    if (d) {
        snprintf(no->label, sizeof no->label, "Break the pact");
        no->effects[no->effect_count++] = (Effect){.kind = EF_OPINION, .who = (int16_t)friend_, .amount = REFUSED_CALL};
        no->effects[no->effect_count++] = (Effect){.kind = EF_END_DEAL, .amount = d->id};
    } else {
        snprintf(no->label, sizeof no->label, "Stay out of it");
        no->effects[no->effect_count++] = (Effect){.kind = EF_OPINION, .who = (int16_t)friend_, .amount = -10};
    }
}

static War *war_with_id(Game *g, int id) {
    for (int k = 0; k < WAR_MAX; k++)
        if (g->wars[k].on && g->wars[k].id == id) return &g->wars[k];
    return NULL;
}

void join_war_side(Game *g, int war_id, int f, bool attackers) {
    War *w = war_with_id(g, war_id);
    if (!w || in_war(w, f) || !deals_with(g, f)) return;
    if (attackers) w->attackers |= BIT(f);
    else w->defenders |= BIT(f);
    int leader = attackers ? w->attacker : w->defender;
    shift_opinion(g, leader, f, ANSWERED_OPINION);
    uint8_t foes = attackers ? w->defenders : w->attackers;
    for (int x = 0; x < g->faction_count; x++)
        if (foes >> x & 1) shift_opinion(g, x, f, WAR_OPINION / 2);
    /* No agreement survives with the side it now fights. */
    for (int k = 0; k < DEAL_MAX; k++) {
        const Deal *d = &g->deals[k];
        if (d->on && party(d, f) && (foes >> other(d, f) & 1)) end_deal(g, d->id);
    }
    add_chronicle(g, "%s joined the war against %s.", name_of(g, f, true), g->factions[attackers ? w->defender : w->attacker].name);
}

void pacts_at_war(Game *g, War *w, SeasonReport *rep) {
    int attacker = w->attacker, defender = w->defender, id = w->id;
    char line[NEWS_LEN];
    for (int k = 0; k < DEAL_MAX; k++) {
        Deal *d = &g->deals[k];
        if (!party(d, attacker) || !party(d, defender)) continue;
        int kind = d->kind;
        end_deal(g, d->id);
        if (kind != DEAL_ALLIANCE && kind != DEAL_PROTECTION) continue;
        shift_opinion(g, defender, attacker, BETRAYAL_OPINION);
        for (int x = 0; x < g->faction_count; x++)
            if (x != attacker && x != defender) shift_opinion(g, x, attacker, BETRAYAL_OTHERS);
        snprintf(line, sizeof line, "%s broke its %s with %s to make war on it.", name_of(g, attacker, true), deal_name(kind), name_of(g, defender, false));
        war_news(rep, line);
        add_chronicle(g, "%s", line);
    }
    for (int x = 0; x < g->faction_count; x++) {
        w = war_with_id(g, id);
        if (!w) return;
        bool member_bound = g->factions[x].member && g->factions[attacker].member;
        if (!(defenders_of(g, defender) >> x & 1) || in_war(w, x) || member_bound || war_between_c(g, x, attacker) || !deals_with(g, x)) continue;
        if (x == g->player && !player_c(g)->ai) {
            const Deal *d = deal_between(g, x, defender, DEAL_ALLIANCE);
            if (!d) d = deal_between(g, x, defender, DEAL_PROTECTION);
            ally_card(g, w, defender, attacker, true, d);
            continue;
        }
        join_war_side(g, id, x, false);
        snprintf(line, sizeof line, "%s kept faith and stands with %s.", name_of(g, x, true), name_of(g, defender, false));
        war_news(rep, line);
    }
    for (int k = 0; k < DEAL_MAX; k++) {
        const Deal *d = &g->deals[k];
        w = war_with_id(g, id);
        if (!w) return;
        if (d->kind != DEAL_ALLIANCE || !party(d, attacker)) continue;
        int x = other(d, attacker);
        bool member_bound = g->factions[x].member && g->factions[defender].member;
        if (in_war(w, x) || member_bound || war_between_c(g, x, defender) || !deals_with(g, x)) continue;
        if (x == g->player && !player_c(g)->ai) {
            ally_card(g, w, attacker, defender, false, NULL);
            continue;
        }
        if (game_rand(g) < 0.3 + aggression(g, x) * 0.5) {
            join_war_side(g, id, x, true);
            snprintf(line, sizeof line, "%s joined its ally %s in the war.", name_of(g, x, true), name_of(g, attacker, false));
            war_news(rep, line);
        }
    }
}

double aid_for(const Game *g, int f) {
    double n = 0;
    uint8_t m = defenders_of(g, f);
    for (int x = 0; x < g->faction_count; x++)
        if (m >> x & 1 && deals_with(g, x)) n += field_strength(g, x) * 0.5;
    return n;
}

/* --- The season ------------------------------------------------------------------------------ */

/* A house puts an offer to you on a card. */
void offer_card(Game *g, int from, const Offer *o) {
    const Faction *f = &g->factions[from];
    PendingEvent *e = queue_event(g, EV_DEAL, f->head);
    if (!e) return;
    e->motion.subject = (int8_t)from;
    snprintf(e->title, sizeof e->title, "An offer from %s", f->name);
    switch (o->kind) {
    case OFFER_TRADE:
        snprintf(e->text, sizeof e->text, "%s proposes a trade agreement: %d credits a quarter to each house for %d years.", f->name, TRADE_INCOME, TRADE_DAYS / DAYS_PER_YEAR);
        break;
    case OFFER_ALLIANCE:
        snprintf(e->text, sizeof e->text, "%s proposes an alliance: each house defends the other when attacked, and may call the other to its wars.", f->name);
        break;
    case OFFER_PROTECTION:
        if (o->give) snprintf(e->text, sizeof e->text, "%s offers its protection: they defend you when attacked, for %d credits a quarter.", f->name, PROTECTION_TRIBUTE);
        else snprintf(e->text, sizeof e->text, "%s asks for your protection: %d credits a quarter to you, and you defend them when attacked.", f->name, PROTECTION_TRIBUTE);
        break;
    case OFFER_WORKERS:
        if (o->give)
            snprintf(e->text, sizeof e->text, "%s offers to lend you %d workers for %d years, at %d credits each a quarter.", f->name, LENT_WORKERS, LENT_DAYS / DAYS_PER_YEAR, WORKER_PAY);
        else
            snprintf(e->text, sizeof e->text, "%s asks to borrow %d of your colonists for %d years, paying %d credits each a quarter.", f->name, LENT_WORKERS, LENT_DAYS / DAYS_PER_YEAR,
                     WORKER_PAY);
        break;
    default: snprintf(e->text, sizeof e->text, "%s makes an offer.", f->name); break;
    }
    Choice *yes = &e->choices[e->choice_count++];
    snprintf(yes->label, sizeof yes->label, "Agree");
    yes->effects[yes->effect_count++] = (Effect){.kind = EF_DEAL, .who = (int16_t)from, .what = o->kind, .amount = o->give};
    Choice *no = &e->choices[e->choice_count++];
    snprintf(no->label, sizeof no->label, "Decline");
    no->effects[no->effect_count++] = (Effect){.kind = EF_OPINION, .who = (int16_t)from, .amount = -3};
}

typedef struct {
    int to;
    Offer offer;
    int weight;
} Want;

/* A computer-run house looks for one deal a season, now and then. */
static void ai_diplomacy(Game *g, int f, SeasonReport *rep) {
    if (game_rand(g) >= AI_DEAL_CHANCE) return;
    Want wants[FACTION_MAX * 6];
    int n = 0;
    double strength = field_strength(g, f);
    int trading = 0;
    for (int k = 0; k < DEAL_MAX; k++) trading += g->deals[k].kind == DEAL_TRADE && party(&g->deals[k], f);
    int max_trade = AI_MAX_TRADE + (agenda_of(g, f) == AG_MERCHANTS);
    for (int o = 0; o < g->faction_count; o++) {
        if (o == f || !deals_with(g, o) || war_between_c(g, f, o)) continue;
        int fond = opinion_of(g, f, o);
        if (fond >= TRADE_WANT && trading < max_trade) wants[n++] = (Want){o, {.kind = OFFER_TRADE}, 1};
        if (fond >= AI_ALLIANCE_OPINION && bits(defended_by(g, f)) < AI_MAX_ALLIANCES)
            wants[n++] = (Want){o, {.kind = OFFER_ALLIANCE}, shared_foe(g, f, o) ? 3 : 1};
        if (fond >= 0 && threat(g, f) > strength * AI_THREATENED && field_strength(g, o) > strength * PROTECTOR_STRENGTH)
            wants[n++] = (Want){o, {.kind = OFFER_PROTECTION, .give = false}, 3};
        if (g->factions[f].short_handed && g->factions[o].idle >= LENT_WORKERS && fond >= -10) wants[n++] = (Want){o, {.kind = OFFER_WORKERS, .give = false}, 2};
        if (g->factions[f].idle >= LENT_WORKERS + 2 && g->factions[o].short_handed && fond >= -10) wants[n++] = (Want){o, {.kind = OFFER_WORKERS, .give = true}, 2};
        if (opinion_of(g, o, f) <= HOSTILE_AT && aggression(g, f) < 0.4 && g->factions[f].credits > AI_GIFT_ABOVE && field_strength(g, o) > strength)
            wants[n++] = (Want){o, {.kind = OFFER_GIFT, .credits = GIFT_LARGE}, 2};
    }
    int open = 0, total = 0;
    for (int k = 0; k < n; k++)
        if (!offer_block(g, f, wants[k].to, &wants[k].offer)) wants[open++] = wants[k], total += wants[k].weight;
    if (!open) return;
    double roll = game_rand(g) * total;
    Want *pick = &wants[open - 1];
    for (int k = 0; k < open; k++)
        if ((roll -= wants[k].weight) < 0) {
            pick = &wants[k];
            break;
        }
    char line[NEWS_LEN];
    if (pick->to == g->player) {
        if (player_c(g)->ai) {
            if (offer_answer(g, f, pick->to, &pick->offer, NULL, 0) >= 0) make_deal(g, f, pick->to, &pick->offer, NULL, 0);
            return;
        }
        if (pick->offer.kind == OFFER_GIFT) {
            make_deal(g, f, pick->to, &pick->offer, line, sizeof line);
            politics_news(rep, line);
            return;
        }
        if (game_rand(g) < AI_DEAL_TO_PLAYER && !card_open(g, EV_DEAL)) offer_card(g, f, &pick->offer);
        return;
    }
    if (offer_answer(g, f, pick->to, &pick->offer, NULL, 0) >= 0) make_deal(g, f, pick->to, &pick->offer, NULL, 0);
}

void deal_day(Game *g, Deal *d, bool pays, SeasonReport *rep) {
    if (!d->on) return;
    char line[NEWS_LEN];
    Faction *a = &g->factions[d->a], *b = &g->factions[d->b];
    bool yours = d->a == g->player || d->b == g->player;
    if (a->gone || b->gone) {
        end_deal(g, d->id);
        return;
    }
    if (pays) {
        if (d->kind == DEAL_TRADE) {
            a->credits += TRADE_INCOME;
            b->credits += TRADE_INCOME;
        } else if (d->kind == DEAL_WORKERS) {
            int pay = d->workers * WORKER_PAY;
            if (b->credits < pay) {
                end_deal(g, d->id);
                shift_opinion(g, d->a, d->b, -10);
                if (yours) {
                    if (d->b == g->player) snprintf(line, sizeof line, "You could not pay for the lent workers; they went home.");
                    else snprintf(line, sizeof line, "%s could not pay for the lent workers; they went home.", b->name);
                    politics_news(rep, line);
                }
                return;
            }
            b->credits -= pay;
            a->credits += pay;
        } else if (d->kind == DEAL_PROTECTION) {
            if (b->credits < PROTECTION_TRIBUTE) {
                end_deal(g, d->id);
                shift_opinion(g, d->a, d->b, -15);
                if (yours) {
                    snprintf(line, sizeof line, "%s could not pay %s its tribute: the protection is over.", name_of(g, d->b, true), name_of(g, d->a, false));
                    politics_news(rep, line);
                }
                return;
            }
            b->credits -= PROTECTION_TRIBUTE;
            a->credits += PROTECTION_TRIBUTE;
            shift_opinion(g, d->a, d->b, PACT_OPINION);
            shift_opinion(g, d->b, d->a, PACT_OPINION);
        } else {
            shift_opinion(g, d->a, d->b, PACT_OPINION);
            shift_opinion(g, d->b, d->a, PACT_OPINION);
        }
    }
    if (d->until >= 0 && g->day >= d->until) {
        int kind = d->kind, o = other(d, g->player);
        end_deal(g, d->id);
        if (yours) {
            snprintf(line, sizeof line, "Your %s with %s has run its course.", deal_name(kind), g->factions[o].name);
            politics_news(rep, line);
        }
    }
}

void diplomacy_season(Game *g, SeasonReport *rep) {
    for (int k = 0; k < DEAL_MAX; k++) deal_day(g, &g->deals[k], true, rep);
    /* Houses joined by marriage warm to each other. */
    for (int x = 0; x < g->faction_count; x++)
        for (int y = x + 1; y < g->faction_count; y++)
            if (deals_with(g, x) && deals_with(g, y) && kin(g, x, y)) {
                shift_opinion(g, x, y, KIN_OPINION);
                shift_opinion(g, y, x, KIN_OPINION);
            }
}

void kin_warm(Game *g, int f) {
    if (!deals_with(g, f)) return;
    for (int y = 0; y < g->faction_count; y++)
        if (y != f && deals_with(g, y) && kin(g, f, y)) shift_opinion(g, f, y, KIN_OPINION);
}

void ai_deals(Game *g, int f, SeasonReport *rep) {
    if (deals_with(g, f)) ai_diplomacy(g, f, rep);
}

int house_match(Game *g, int f, int who) {
    if (game_rand(g) >= HOUSE_MATCH_CHANCE) return -1;
    int options[64], n = 0;
    for (int o = 0; o < g->faction_count; o++) {
        if (o == f || !deals_with(g, o) || !g->factions[o].ai || opinion_of(g, f, o) < 10) continue;
        for (int k = 0; k < g->people_count && n < 64; k++) {
            if (g->people[k].household != o || !alive(&g->people[k])) continue;
            Offer offer = {.kind = OFFER_MARRIAGE, .who = (int16_t)who, .spouse = (int16_t)k};
            if (offer_block(g, f, o, &offer) || offer_answer(g, f, o, &offer, NULL, 0) < 0) continue;
            options[n++] = k;
        }
    }
    return n ? options[(int)(game_rand(g) * n)] : -1;
}
