#ifndef INH_GAME_H
#define INH_GAME_H

/* A whole campaign: the planet, every faction, the market and the season.
 * Plain data with fixed-size arrays, so a game copies with memcpy (undo,
 * forecasts, the computer's look-ahead) and saves as it is. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "people.h"
#include "world.h"

/* Bump when Game changes shape: older saves are then dropped. */
#define SAVE_VERSION 28

#define FACTION_MAX 8
#define NAME_LEN 32
#define BUILT_MAX 32
#define REPORT_STOPS 32
#define REPORT_REASON 64
#define REPORT_FREIGHT 8
#define REPORT_NEWS 12
#define NEWS_LEN 160

/* One side of a standing market order, carried out by trade depots each
 * season: buying before anyone works, selling after. */
typedef struct {
    bool on;
    /* Buying: the highest market price it pays. Selling: the lowest it sells at. */
    int limit;
    /* Most units traded in a season; 0 for no limit. */
    int per_season;
    /* Buying: stop once this many are in store. Selling: keep at least this many. */
    int stock;
} OrderSide;

typedef struct {
    OrderSide buy, sell;
} MarketOrder;

typedef struct {
    double amount;
    double credits;
} TradeLine;

typedef struct {
    int index;
    uint8_t building;
    char reason[REPORT_REASON];
} Stop;

/* A fixed-price deal another house offers you: you supply a good each
 * season, or buy it, through your trade depots. */
#define CONTRACT_MAX 12
#define CONTRACT_OFFERS 2
typedef struct {
    int16_t id;
    int8_t house;
    bool supply;
    int8_t res;
    int16_t amount, price, seasons, left;
    /* An offer: the day it is withdrawn. Taken: the day it began, settled every QUARTER_CYCLE days from it. */
    int32_t expires, since;
    /* This quarter so far: due, moved and paid, a day's share at a time. */
    double due_q, moved_q, credits_q;
} Contract;

/* How a contract went this season. */
typedef struct {
    int16_t id;
    int8_t house;
    bool supply, completed;
    int8_t res;
    int16_t due, moved;
    int credits, penalty;
} ContractLine;

/* What a season did, for one faction. */
typedef struct {
    int turn;
    int credits_before, credits_after;
    uint8_t finished[BUILT_MAX];
    int finished_count;
    int produced[RES_COUNT], consumed[RES_COUNT], wasted[RES_COUNT];
    TradeLine bought[RES_COUNT], sold[RES_COUNT];
    Stop stopped[REPORT_STOPS];
    int stopped_count;
    /* Prices for next season, and the change from this one. */
    int price[RES_COUNT], price_change[RES_COUNT];
    struct {
        int before, after, born, arrived, left;
        int food_needed, food_eaten, workers, employed;
        bool striking;
        int mood;
        /* Mood reasons, e.g. "well fed +10". */
        char reasons[4][40];
        int reason_count;
    } colonists;
    int pollution;
    struct {
        int roads, used, capacity;
    } freight[REPORT_FREIGHT];
    int freight_count;
    /* The family's season: deaths, births, a new head. */
    char family[REPORT_NEWS][NEWS_LEN];
    int family_count;
    /* The council and the other houses. */
    char politics[REPORT_NEWS][NEWS_LEN];
    int politics_count;
    int influence;
    /* Battles, raids, wars begun and ended. */
    char war[REPORT_NEWS][NEWS_LEN];
    int war_count;
    /* The Vael clans you know of. */
    char clans[REPORT_NEWS][NEWS_LEN];
    int clans_count;
    /* The Weave and the spores. */
    char weave[REPORT_NEWS][NEWS_LEN];
    int weave_count;
    /* Your contracts, and new offers made. */
    ContractLine contracts[CONTRACT_MAX];
    int contract_count;
    int new_offers;
} SeasonReport;

/* A faction's quarter so far, a day at a time: what its report will say. */
typedef struct {
    double produced[RES_COUNT], consumed[RES_COUNT], wasted[RES_COUNT];
    TradeLine bought[RES_COUNT], sold[RES_COUNT];
    double food_needed, food_eaten, pollution;
    int days;
} Ledger;

/* A faction's army is its units on the map (Game.units); this is what it holds as a whole. */
typedef struct {
    /* The enemy holding a computer house's units march on, or -1. */
    int target;
} Army;

/* A unit on the map: one soldier (a colonist taken from work) or one drone,
 * one to a hex (units.c). It walks a step at a time toward where it was sent,
 * fights an enemy unit it was sent against, and takes an enemy building it
 * stands on. */
enum { UNIT_TROOP, UNIT_DRONE, UNIT_GUN, UNIT_KINDS };
/* What each kind of unit costs, takes to make, and does (units.c). */
typedef struct {
    const char *name, *title;
    int credits, good, amount, days, upkeep;
    const char *good_word; /* the good it is built with, in a sentence */
    double strength, defence;
    int range; /* hexes it strikes from; beyond 1, without being struck back */
} UnitDef;
extern const UnitDef UNIT_DEFS[UNIT_KINDS];
typedef struct {
    bool used;
    int8_t owner;
    uint8_t kind;
    uint8_t hp;
    /* Where it stands, where it was sent (-1: nowhere), and the hex it is stepping onto (-1: none). */
    int16_t at, to, next;
    /* Half-days into that step, and the step's length. */
    uint8_t step, cost;
    /* Days it has waited behind a friend. */
    uint8_t wait;
    /* The enemy unit it attacks, or -1. */
    int16_t foe;
    /* Days it has stood on the holding it is occupying, or freeing from the enemy. */
    int16_t occupying;
    /* Ordered to raze the occupied holding it stands on; the days of work are counted in `occupying`. */
    uint8_t raze;
    /* The person leading it (their post: commander of this unit), or -1. */
    int16_t leader;
    /* Days it has stood in the Weave's forest near a den while the Weave hunts its house's units. */
    uint8_t lurk;
    /* Days it has stood still, not marching or attacking: from FORTIFY_DAYS it has dug in. */
    uint8_t still;
} Unit;

/* A soldier or drone in training at a barracks, in order: each barracks works on its first. */
typedef struct {
    int16_t at;
    int8_t owner;
    uint8_t kind;
    int16_t left;
} Training;

/* A player in the world. Every faction of a kind runs the same rules; the
 * player's is just the one whose orders come from the screen. */
typedef struct {
    bool used;
    char name[NAME_LEN];
    uint32_t color; /* 0xRRGGBB */
    bool ai;
    bool gone;
    int credits;
    /* Fractions of a credit from trading a day at a time, below one. */
    double purse;
    int population;
    int mood; /* 0 to 100 */
    int pollution;
    /* What its buildings put out last season: what the Weave weighs. */
    int last_pollution;
    /* Tile index of its seat. */
    int capital;
    MarketOrder orders[RES_COUNT];
    /* Buildings placed this turn, reported as finished when it ends. */
    uint8_t built[BUILT_MAX];
    int built_count;
    int16_t think_day; /* a computer house makes its plans when the day, counted in AI_THINK_DAYS, comes to this; every house pays and settles its court then */
    /* The month so far, for the colony's monthly moves: food needed and eaten, smoke, days. */
    double month_needed, month_eaten, month_pollution;
    int month_days;
    /* Months in a row its colony has been fed, up to COL_FED_MONTHS. */
    int8_t fed_months;
    /* Smoke since the Weave's last season, which becomes last_pollution when it comes. */
    double smoke;
    int salvaged;
    /* The person who heads it, or -1. */
    int head;
    /* The political currency: proposing laws, lobbying. */
    int influence;
    /* Sits on the federation's council. */
    bool member;
    /* The day a scandal, which costs a council seat, is forgotten. */
    int scandal_until;
    Army army;
    /* When it last left the federation, or was turned away. */
    int left_day;
    /* Last season: colonists with no work, and whether buildings stood idle for want of crews. */
    int idle;
    bool short_handed;
    /* Its soldiers found no food today. */
    bool hungry;
    /* The people holding posts at its court. */
    int16_t court[COURT_MAX];
    int court_count;
} Faction;

/* --- People ------------------------------------------------------------------- */

#define PEOPLE_MAX 800
#define NOBODY (-1)
#define NOT_DEAD INT32_MIN
/* Whose blood: a faction index, or the colony's notable families, or a Vael clan's (CLAN_HOUSE). */
#define HOUSE_COLONY (-2)
#define CLAN_HOUSE(c) (-3 - (c))

/* After death: let go, uploaded as an AI advisor, or back in a robot body (alive again). */
enum { FATE_NONE, FATE_GONE, FATE_UPLOADED, FATE_ROBOT };
enum { SEX_F, SEX_M };

/* A person, by index in Game.people; nobody is ever removed. */
typedef struct {
    char name[16];
    uint8_t sex;
    uint8_t fate;
    /* Robot bodies only: 0 to 100, failing at 100. */
    uint8_t wear;
    int8_t house;     /* faction of the blood, or HOUSE_COLONY */
    int8_t household; /* faction whose household they belong to, or -1 */
    int32_t born;     /* day of birth, negative before landing */
    int32_t died;     /* day of death, NOT_DEAD while alive */
    uint32_t traits;  /* bit per TraitId */
    int8_t skills[SKILL_COUNT];
    int16_t parents[2];
    int16_t spouse;
    bool educated;
    /* What they believe the colony should be (an AgendaId). */
    int8_t belief;
    int8_t education; /* EDUCATION index, or -1 */
    uint8_t genes[GENE_COUNT];
    /* The court: the faction they serve (-1) and their post; a notable's wage and loyalty. */
    int8_t employer;
    uint8_t post;     /* PostKind */
    int16_t post_arg; /* minister: a skill; director and governor: a tile; envoy and spy: a faction */
    int16_t wage;
    int8_t loyalty;
    /* One of the colony's notables, and the day they began looking for a place (-1: not looking). */
    bool notable;
    int32_t seeking;
    /* Spores breathed, 0 to 100: at 100 they become Touched. */
    float exposure;
} Person;

static inline bool has_trait(const Person *c, int t) { return (c->traits >> t) & 1; }
static inline bool alive(const Person *c) { return c->died == NOT_DEAD; }

/* --- Event cards ----------------------------------------------------------------- */

/* What a choice does. Effects are data so a card can show them before the
 * player picks; random outcomes are rolled when the card is made. */
enum {
    EF_CREDITS,    /* amount */
    EF_MOOD,       /* amount */
    EF_GOODS,      /* res, amount */
    EF_SKILL,      /* who, skill, amount */
    EF_TRAIT,      /* who, trait */
    EF_EDUCATE,    /* who, path */
    EF_FATE,       /* who, fate; amount 1: a robot body that keeps the house */
    EF_DIE,        /* who */
    EF_MARRY,      /* who: weds the card's suitor */
    EF_CHRONICLE,  /* the choice's note goes into the chronicle */
    EF_INFLUENCE,  /* amount */
    EF_OPINION,    /* who (a faction): its opinion of you, by amount */
    EF_LAW,        /* what (a law) becomes option `amount` */
    EF_PEACE,      /* who (a faction): your war with it ends; amount: credits it pays you (negative: you pay) */
    EF_READMIT,    /* who (a faction) is let back into the federation */
    EF_JOIN_WAR,   /* amount: the war every member joins */
    EF_DEAL,       /* who (a faction) and you agree: what (an OfferKind), amount (1: they give) */
    EF_END_DEAL,   /* amount: the deal's id */
    EF_JOIN_SIDE,  /* amount: a war's id; what: 1 to join the attackers, 0 the defenders */
    EF_COURTIER,   /* who (a person at your court), what: COURTIER_WAGE (becomes amount), COURTIER_LOYALTY (by amount) or COURTIER_DISMISS */
    EF_CLAIM,      /* who (a faction); what 1: you gain a claim on it, 0: it gains one on you */
    EF_RIVAL,      /* who (a faction), what: RIVAL_SCANDAL (seasons), RIVAL_WEALTH (credits), RIVAL_TROOPS (percent lost) or RIVAL_KILL_HEAD */
    EF_EXPOSED,    /* who (a faction) finds out your scheme `what` */
    EF_PROOF,      /* who (a faction) is proved to have wronged you: a claim on it, and the others side with you */
    EF_CLAN,       /* who (a clan): its opinion of you, by amount */
    EF_TROOPS,     /* amount */
    EF_WEAVE,      /* the Weave's regard for you, by amount */
    EF_CLEAR,      /* who (a tile): its forest is cleared; amount: harm the Weave remembers */
    EF_DESTROY,    /* who (a tile): its building is lost */
    EF_PACT,       /* amount: seasons of a pact with the Weave */
    EF_SPORES,     /* amount: the colony's spore exposure */
    EF_WEAR,       /* who (a robot): wear on the body, by amount */
    EF_HEAD,       /* who: now leads the house */
    EF_ENDING,     /* what: an ending of the mystery */
};
enum { RIVAL_SCANDAL, RIVAL_WEALTH, RIVAL_TROOPS, RIVAL_KILL_HEAD };

enum { COURTIER_WAGE, COURTIER_LOYALTY, COURTIER_DISMISS };

/* Effects can depend on the choice's roll, and on a second roll: being found out. */
enum { BRANCH_ALWAYS, BRANCH_SUCCESS, BRANCH_FAILURE, BRANCH_EXPOSED };

typedef struct {
    uint8_t kind;
    uint8_t branch;
    int16_t who;
    int16_t what; /* skill, trait, resource, path or fate */
    int32_t amount;
} Effect;

#define CHOICE_EFFECTS 6
#define EVENT_CHOICES 6

typedef struct {
    char label[48];
    Effect effects[CHOICE_EFFECTS];
    int effect_count;
    /* A chance: success if roll < percent / 100. 0: none. */
    int percent;
    double roll;
    char success[64], failure[64];
    /* Found out: percent if it works and if it fails, against a second roll. */
    int exposed[2];
    double roll2;
    /* Shown with the effects. */
    char note[160];
    /* Why it can't be chosen, if it can't. */
    char locked[64];
} Choice;

enum { EV_FATE, EV_EDUCATION, EV_ILLNESS, EV_PROPOSAL, EV_STRIKE, EV_FESTIVAL, EV_PRODIGY, EV_INVENTOR, EV_ANCESTOR, EV_COUNCIL, EV_WAR, EV_DEAL, EV_CALL, EV_RAISE, EV_SCHEME, EV_GIFT, EV_INSULT, EV_SMEAR, EV_ARSON, EV_CLAN_RAID, EV_CLAN_BEASTS, EV_CLAN_TEACHER, EV_CLAN_HEALERS,
       EV_COMMUNE, EV_SPORE_STORM, EV_TOXIC_BLOOM, EV_CREATURES, EV_BLIGHT, EV_WEAVE_GIFT, EV_HEALING_SPORES, EV_FOREST_RECEDES, EV_TOUCHED_VISION,
       EV_HEIR_IMPATIENT, EV_MIND_GLITCH, EV_DREAMS, EV_VOICE, EV_HEART, EV_CHOICE, EV_COUNT };

/* A motion before the council and how every member will vote: a change of law,
 * letting a house back into the federation, or going to war as one. */
enum { VOTE_AGAINST = -1, VOTE_ABSTAIN = 0, VOTE_FOR = 1 };
enum { MOTION_LAW, MOTION_READMIT, MOTION_WAR };
typedef struct {
    uint8_t kind;
    /* Readmission: the house asking. War: the member attacked. */
    int8_t subject;
    /* War: the war's id. */
    int16_t war;
    int8_t law, option;
    /* The faction proposing it. */
    int8_t proposer;
    int8_t player_seats;
    struct {
        int8_t vote;
        bool wavering;
        int8_t seats; /* 0: not voting */
    } votes[FACTION_MAX];
} Motion;

typedef struct {
    int id;
    int def;
    int subject;
    /* Succession: the new head. */
    int heir;
    char title[64];
    char text[360];
    Choice choices[EVENT_CHOICES];
    int choice_count;
    /* A proposal's suitor, who joins the family if accepted. */
    Person suitor;
    /* The council's motion. */
    Motion motion;
} PendingEvent;

/* A war: two sides, each led by the faction that started it or was attacked, with allies who joined. */
#define WAR_MAX 8
typedef struct {
    bool on;
    int id;
    /* Bit per faction on each side; the leaders are on their side too. */
    uint8_t attackers, defenders;
    int8_t attacker, defender;
    int since;
    /* How the war goes for the attackers, -100 to 100. */
    int score;
} War;

/* An agreement between two houses. */
enum { DEAL_TRADE, DEAL_WORKERS, DEAL_ALLIANCE, DEAL_PROTECTION };
#define DEAL_MAX 24
typedef struct {
    bool on;
    uint8_t kind;
    /* Trade and alliance: the two houses. Workers: a lends to b. Protection: a protects b. */
    int8_t a, b;
    int8_t workers;
    int id;
    int32_t since;
    /* The day it runs out, or -1: until broken. */
    int32_t until;
} Deal;

/* What one house puts to another. */
enum { OFFER_GIFT, OFFER_TRADE, OFFER_WORKERS, OFFER_ALLIANCE, OFFER_PROTECTION, OFFER_MARRIAGE };
typedef struct {
    uint8_t kind;
    /* Workers: the one asking lends (else it borrows). Protection: the one asking protects (else it asks to be protected). */
    bool give;
    int credits;
    /* Marriage: `who` of the house asking weds `spouse` of the other, who joins the asking house. */
    int16_t who, spouse;
} Offer;

#define EVENT_QUEUE 6
#define CHRONICLE_MAX 160
#define CHRONICLE_LEN 160

typedef struct {
    int day;
    char text[CHRONICLE_LEN];
} ChronicleEntry;

typedef struct {
    /* Current price of each good (fractional; trades use the rounded value). */
    double prices[RES_COUNT];
    /* The last seasons' prices, oldest first. */
    float history[RES_COUNT][MARKET_HISTORY];
    int history_len;
    /* What every faction makes and uses, a quarter's worth, averaged over
     * about the last quarter: what prices drift toward. */
    double made[RES_COUNT], used[RES_COUNT];
    /* Goods used up this quarter outside production, such as parts for upgrades. */
    int spent[RES_COUNT];
    /* Prices when the quarter began, for its report. */
    int quarter_price[RES_COUNT];
} Market;

/* A Vael clan and its village. Its people are Persons of its household
 * (CLAN_HOUSE); its leader's belief is its way, a VaelWay. */
typedef struct {
    bool used, gone;
    char name[24];
    int16_t village;
    int16_t head;
    /* Everyone in the village, not just the family the book follows. */
    int people;
    /* What it thinks of each house, -100 to 100; and what each house thinks of it. */
    double opinion[FACTION_MAX];
    int8_t regard[FACTION_MAX];
    bool trade, allied, guarded;
    /* Vael working for you. */
    int hired;
    /* The day plus one of your last gift and of its last raid (0: never). */
    int32_t gift_day, raid_day;
} Clan;

/* The Weave: the planet's one living mind. It regards every house apart,
 * takes a turn of its own once a year, and its spores change those who breathe them. */
typedef struct {
    /* How it regards each house, -100 to 100; and the harm each has done it. */
    double regard[FACTION_MAX];
    double memory[FACTION_MAX];
    /* The day a house's pact with it runs out (0: none). */
    int32_t pact_until[FACTION_MAX];
    /* The computer's houses: how far the spores have changed their people, 0 to 100. */
    double touched[FACTION_MAX];
    int initial_forests;
    /* Your regard's change last season. */
    double last_change;
    int32_t communed_day, called_day;
    /* What it spends on its turn. */
    int biomass, spores;
    /* Your colony: spores breathed (0 to 100), colonists Touched, and masks. */
    double exposure;
    int touched_colonists;
    bool masks, family_masks;
} Weave;

/* The mystery of the Weave: chapters that unfold over the campaign, and the ending they lead to. */
enum { PATH_NONE, PATH_PARTNERSHIP, PATH_ATONEMENT, PATH_RECKONING };
enum { ENDING_NONE, ENDING_COVENANT, ENDING_LAST_FIRE, ENDING_GREEN_DREAM, ENDING_COUNT };
typedef struct {
    /* 0 before it begins, then 1 dreams, 2 the voice, 3 the heart, 4 the choice. */
    int8_t chapter;
    /* What it will ask, set when the heart is found. */
    int8_t path;
    int8_t ending;
    /* The day the chapter began; the day of the ending (-1: none); the first day the heart can be found. */
    int32_t since, ending_day, heart_from;
    /* The hex of its heart, or -1. */
    int16_t heart;
} Mystery;

/* Which side the campaign is played from. */
enum { CAMPAIGN_HOUSE, CAMPAIGN_WEAVE };
/* How a Weave campaign came out: every house answered, or forty years endured. */
enum { OUTCOME_NONE, OUTCOME_ANSWERED, OUTCOME_ENDURED };
/* The year's report, playing the Weave: its body, spores among the newcomers, the newcomers. */
enum { WLOG_BODY, WLOG_TOUCHED, WLOG_HOUSES, WLOG_COUNT };

/* Playing the Weave (weaveplay.c): what each house of newcomers feels toward
 * it (how Touched its people are is Weave.touched), lobes of forest that broke
 * away, a march on the heart and the year's report. */
typedef struct {
    double fear[FACTION_MAX], trust[FACTION_MAX];
    bool pact[FACTION_MAX], absorbed[FACTION_MAX];
    /* A house marching on the heart, and the turn it arrives; house -1 when none. */
    int8_t threat_house;
    int16_t threat_turn;
    /* The turn every house was answered, or -1; and how the campaign came out. */
    int16_t goal_turn;
    int8_t outcome;
    /* Forest that broke away from the heart and follows its own will. */
    uint8_t wild[MAP_MAX_TILES];
    /* The last full year's report (log), and the year being written (draft). */
    char log[WLOG_COUNT][REPORT_NEWS][NEWS_LEN];
    int log_count[WLOG_COUNT];
    char draft[WLOG_COUNT][REPORT_NEWS][NEWS_LEN];
    int draft_count[WLOG_COUNT];
    bool has_log;
} WeavePlay;

typedef struct {
    World world;
    uint32_t rng;
    /* Days since landing; day 0 is 1 January of year 1 (see the calendar below). */
    int day;
    /* Quarters played: the rules that still run every three months, until
     * each moves to its own time (stage 6 of the port plan). */
    int turn;
    /* The faction played from the screen. */
    int player;
    int faction_count;
    Faction factions[FACTION_MAX];
    Market market;
    /* The player's last season. */
    SeasonReport report;
    bool has_report;
    /* The news of the quarter so far, written as it happens and moved into the report when the quarter ends. */
    SeasonReport draft;
    /* Every faction's quarter so far. */
    Ledger ledger[FACTION_MAX];

    Person people[PEOPLE_MAX];
    int people_count;
    /* Waiting cards, oldest first: they stop the game until answered. */
    PendingEvent events[EVENT_QUEUE];
    int event_count;
    int next_event_id;
    /* Oldest first, as a ring. */
    ChronicleEntry chronicle[CHRONICLE_MAX];
    int chronicle_start, chronicle_count;
    bool over;
    char over_reason[160];

    /* The option in force for each law. */
    int8_t laws[LAW_COUNT];
    /* What each faction thinks of each other one, before beliefs lean it: [from][to], -100 to 100. */
    int8_t opinion[FACTION_MAX][FACTION_MAX];
    /* Your motion for the next session, or law -1. */
    int8_t proposal_law, proposal_option;

    War wars[WAR_MAX];
    int next_war_id;
    /* The day a truce between two factions lasts until. */
    int32_t truce[FACTION_MAX][FACTION_MAX];
    /* Houses (bit per faction) you hold a claim on, and that hold one on you. */
    uint8_t claims, grievances;

    Deal deals[DEAL_MAX];
    int next_deal_id;
    /* Your last offer to each house: the day plus one (0: never), and how it was answered. */
    int32_t offered[FACTION_MAX];
    char offer_answer[FACTION_MAX][NEWS_LEN];
    /* The day plus one you last plotted against each house (0: never). */
    int32_t schemed[FACTION_MAX];
    Clan clans[CLAN_MAX];
    int clan_count;
    Weave weave;
    Mystery mystery;
    Contract contracts[CONTRACT_MAX];
    int contract_count;
    Contract offers[CONTRACT_OFFERS];
    int offer_count;
    int next_contract_id;
    /* CAMPAIGN_HOUSE, or CAMPAIGN_WEAVE: then the player is the Weave, and `play` holds its campaign. */
    int8_t campaign;
    WeavePlay play;
    /* Units on the map (unit_count: how far the table is in use), and training at barracks, in order. */
    Unit units[UNIT_MAX];
    int unit_count;
    Training training[TRAIN_MAX];
    int training_count;
} Game;

/* --- Setting up ----------------------------------------------------------- */

void game_new(Game *g, uint32_t seed);
/* A new campaign played from a side: CAMPAIGN_HOUSE (as game_new) or CAMPAIGN_WEAVE. */
void game_new_campaign(Game *g, uint32_t seed, int campaign);
/* Lays richness and rare finds into the map; none near `avoid` (landing sites). */
void place_deposits(World *w, const int *avoid, int avoid_count);
/* A number in [0, 1) from the game's own dice. */
double game_rand(Game *g);

static inline Faction *player(Game *g) { return &g->factions[g->player]; }
/* A stamp kept as the day plus one (0: never): whether it was set within the last `wait` days, and the day the wait ends. */
static inline bool within(const Game *g, int32_t stamp, int wait) { return stamp && g->day - (stamp - 1) < wait; }
static inline int wait_ends(int32_t stamp, int wait) { return stamp - 1 + wait; }
static inline const Faction *player_c(const Game *g) { return &g->factions[g->player]; }

/* --- The calendar ---------------------------------------------------------------
 * Years of 365 days with the twelve months of old Earth, counted from the
 * landing (1 January, year 1). The game runs a day at a time; what still runs
 * every three months does so on the first of January, April, July and October,
 * and g->turn counts those quarters. */
#define DAYS_PER_YEAR 365
/* A day long before the landing: for "never" in fields kept as days. */
#define NEVER_DAY (-100000)
typedef struct {
    int year, month, mday; /* year from 1, month 0-11, day of the month from 1 */
} Date;
Date date_of(int day);
extern const char *const MONTH_NAMES[12];
/* "14 March, year 3" */
void date_text(int day, char *out, size_t n);
/* The day quarter `turn` begins. */
int quarter_day(int turn);
/* "January to March, year 3" */
void quarter_text(int turn, char *out, size_t n);
/* A span of days in words: "40 days", "6 months", "2 years". */
void span_text(int days, char *out, size_t n);
static inline int year_of(int turn) { return turn / 4 + 1; }

/* --- Land, sight and surveys -------------------------------------------------- */

/* Whether faction f knows what lies in the ground of a hex. */
static inline bool knows(const Game *g, int index, int f) { return (g->world.tiles[index].surveyed >> f) & 1; }
void reveal_area(Game *g, int f, int index, int radius);
/* Fills out[] (one byte per tile) with 1 where faction f sees now. */
void fog_visible(const Game *g, int f, uint8_t *out);
/* Marks what every faction sees now as explored. */
void fog_look(Game *g);

/* Hexes from a tile to the faction's nearest centre (capital or outpost). */
int centre_distance(const Game *g, int index, int f);
int claim_price(const Game *g, int index, int f);
/* The claim a building or road there also costs, if the hex isn't yours yet. */
int claim_cost(const Game *g, int index, int f);

/* --- Buildings ---------------------------------------------------------------- */

/* What a building needs and makes on a hex, with its ground, richness,
 * tier and neighbour bonuses. */
typedef struct {
    int crew;
    int inputs[RES_COUNT];
    int outputs[RES_COUNT];
    /* Of the outputs, how much comes from neighbour bonuses. */
    int bonus[RES_COUNT];
    int trade_capacity;
    int pollution;
} Recipe;

void recipe_for(const Game *g, int index, int building, int tier, int owner, Recipe *out);
void recipe_at(const Game *g, int index, Recipe *out);
/* The rare good an extractor on this hex would make, or -1. */
int rare_good(const Game *g, int index);
/* Homes in a faction's finished habitats. */
int housing(const Game *g, int f);

/* Work under way on a hex (a JobId), or JOB_NONE once it is over or no longer
 * fits what stands there (a building torn down, a forest that burned). */
int tile_job(const Tile *t);
/* A building stands here and is not still going up. */
bool finished(const Tile *t);
/* Days a building takes to put up. */
int build_days(int building);
void start_job(Tile *t, int job, int by, int days);
void end_job(Tile *t);
/* A day's work on every hex. */
void work_day(Game *g);

/* --- The season's work -------------------------------------------------------- */

#define NET_MAX 256
#define SITE_MAX 1024
#define DEPOT_MAX 64
#define FREIGHT_UNLIMITED (1 << 29)

enum { ST_NONE, ST_RUNNING, ST_PAUSED, ST_STOPPED, ST_BUILDING };

/* A network: buildings next to each other or joined by roads. Goods and
 * power move inside it and not between networks. Its sites are groups of
 * touching buildings; goods moving between sites use road freight. */
typedef struct {
    int first_site, site_count;
    int roads;
    double capacity;
    double power;
    double freight_used;
    double made[RES_COUNT], used[RES_COUNT];
} Net;

/* One faction's work for a while (a day in play, a quarter for the
 * computer's plans): the same code runs it and forecasts it. Amounts are a
 * quarter's recipes times `scale`. */
typedef struct {
    int faction;
    double scale;
    int16_t net_of[MAP_MAX_TILES];  /* network of a building or road tile, or -1 */
    int16_t site_of[MAP_MAX_TILES]; /* site of a building, or -1 */
    int net_count;
    Net nets[NET_MAX];
    int site_count;
    int site_net[SITE_MAX];
    int site_first[SITE_MAX]; /* where the site keeps its goods */
    double pools[SITE_MAX][RES_COUNT];
    /* Each building's state, and why it stopped (index into stops). */
    uint8_t state[MAP_MAX_TILES];
    int16_t stop_of[MAP_MAX_TILES];
    int stop_count;
    Stop stops[SITE_MAX];
    /* Working trade depots and how much each can move. */
    int depot_count;
    struct {
        int tile;
        double capacity;
    } depots[DEPOT_MAX];
    int workers, colonist_workers, employed;
    bool striking;
    double produced[RES_COUNT], consumed[RES_COUNT];
    double pollution;
    double food_needed, food_eaten;
    /* The soldiers' rations: they eat before the colonists. */
    double ration_needed, ration_eaten;
} Production;

/* Groups the faction's buildings and roads into networks and sites. */
void find_networks(const Game *g, int f, Production *p);
void find_planned_networks(const Game *g, int f, Production *p);
/* The working part of a while: `scale` 1 for a quarter, day_share for a day. Reads the game and changes nothing. */
void produce(const Game *g, int f, Production *p, double scale);
/* How much of a good a network holds now (power: spare, at the production's scale). */
double net_total(const Production *p, int net, int r);
/* A day's share of the quarter it falls in. */
double day_share(const Game *g);

/* What today looks like, and the quarter at today's rates. */
typedef struct {
    Production p; /* today's work */
    int idle;
    int stock_now[RES_COUNT], stock_after[RES_COUNT];
    /* A quarter at today's rates: change in store, made and used, spare power. */
    int net[RES_COUNT], made[RES_COUNT], used[RES_COUNT], power;
    /* What buy orders bring in, a quarter at today's rate. */
    TradeLine bought[RES_COUNT];
} Forecast;

/* Forecasts the player's day. `scratch` is a game-sized workspace. */
void forecast(const Game *g, Forecast *out, Game *scratch);
/* Spare power or goods in the networks a building on this hex would join (power at the production's scale). */
double spare_near(const Game *g, const Production *p, int index, int r);
/* Goods stored by a faction across all its land. */
void total_stock(const Game *g, int f, int out[RES_COUNT]);

/* --- The market --------------------------------------------------------------- */

/* The price the next unit trades at. */
int trade_price(const Market *m, int r);
int sell_price(const Game *g, int f, int market_price);
int buy_price(const Game *g, int f, int market_price);
/* A new side of an order from the screen: its limit a little either side of today's price. */
OrderSide default_side(const Market *m, int r, bool buy);
double balance_price(int r, double made, double used);
/* Credits in or out, fractions kept in the purse. */
void earn(Faction *h, double credits);
/* Buying or selling at once, a unit at a time at the moving price, through the player's trade depots. */
const char *can_trade(const Game *g, int r, int units, bool buy);
/* What so many units would cost or bring, the price moving with each. */
int trade_total(const Game *g, int r, int units, bool buy);
const char *do_trade(Game *g, int r, int units, bool buy);
/* Every house's day: production, the market, and the ledgers. */
void economy_day(Game *g);
/* What selling up to `units` would bring if the faction sold alone, down to `limit`. */
void preview_sale(const Game *g, int f, int r, int units, int limit, int *sold, int *credits, int *after);

/* --- The turn ------------------------------------------------------------------- */

/* Runs one season in place. */
/* One day passes; on the first day of a quarter the quarterly rules run (true then). */
bool advance_day(Game *g);
/* Runs days to the next turn: the next quarter, or for the Weave the next year. */
void end_turn(Game *g);
/* A season for the houses alone (playing the Weave): their moves, their colonies and the market. */
void newcomer_season(Game *g);

/* --- Actions -------------------------------------------------------------------- */

/* Each can_* returns NULL if the move is allowed, or why not. The
 * matching action does nothing and returns the same reason if refused. */
int build_cost(const Game *g, int building, int f);
int build_price(const Game *g, int index, int building, int f);
const char *can_build(const Game *g, int index, int building, int f);
const char *do_build(Game *g, int index, int building, int f);

int road_price(const Game *g, int index, int f);
/* A road or rail's own cost, after the head's discount. */
int road_cost(const Game *g, int road, int f);
const char *can_build_road(const Game *g, int index, int f);
const char *do_build_road(Game *g, int index, int f);
const char *can_upgrade_road(const Game *g, int index, int f);
const char *do_upgrade_road(Game *g, int index, int f);

/* The next tier's cost; false if none. */
bool upgrade_cost(const Game *g, int index, int *credits, int *parts);
const char *can_upgrade(const Game *g, int index, int f);
const char *do_upgrade(Game *g, int index, int f);

int demolish_refund(const Game *g, int index);
const char *can_demolish(const Game *g, int index, int f);
const char *do_demolish(Game *g, int index, int f);

const char *can_survey(const Game *g, int index, int f);
const char *do_survey(Game *g, int index, int f);
const char *can_salvage(const Game *g, int index, int f);
const char *do_salvage(Game *g, int index, int f);
const char *can_claim(const Game *g, int index, int f);
const char *do_claim(Game *g, int index, int f);
const char *can_pause(const Game *g, int index, int f);
const char *do_set_paused(Game *g, int index, bool paused, int f);
void do_set_order(Game *g, int r, MarketOrder order, int f);

/* --- The dynasty (dynasty.c) ------------------------------------------------------ */

/* Seats a random founding family as faction f's household; its first member heads it. */
void found_family(Game *g, int f, int belief);
int age_of(const Person *c, int day);
/* "Mara Varga": the given name and the house's family name. */
void full_name(const Game *g, const Person *c, char *out, int n);
const char *family_name(const Game *g, int house);
void effective_skills(const Person *c, int out[SKILL_COUNT]);
/* The next head when `dead` dies, or -1. */
int find_heir(const Game *g, int dead);
void add_chronicle(Game *g, const char *fmt, ...);
const ChronicleEntry *chronicle_at(const Game *g, int k);
/* The faction's head, or NULL. */
const Person *head_of(const Game *g, int f);

/* What the head of the house (helped by uploaded ancestors) does for the colony. */
typedef struct {
    int skills[SKILL_COUNT];
    double build_factor, sell_factor, buy_factor, upgrade_factor;
    int mood;
} HouseEffects;
void house_effects(const Game *g, int f, HouseEffects *out);

/* Your family's day: deaths, births and birthdays on their days; news goes into the report. */
void family_day(Game *g, SeasonReport *rep);
/* Robot bodies wear, once a quarter. */
void family_season(Game *g, SeasonReport *rep);
/* Announces a family death, settles succession and asks what becomes of an adult. */
void handle_death(Game *g, int who, SeasonReport *rep);
/* Adds a person; returns their index, or -1 if the book is full. */
int add_person(Game *g, const Person *c);
/* A possible spouse for a family member, from the colony's notable families. */
void suitor_for(Game *g, int who, Person *out);
/* A colony notable of the given age, with one strong skill. */
void make_notable(Game *g, int age, Person *out);
double yearly_death_chance(const Person *c, int age);
/* Births to the couples of a household (a faction's, or a clan's). */
void household_births(Game *g, int f);
/* Adds a trait unless its opposite is there. */
void give_trait(uint32_t *traits, int t);

/* What a house stands for: its head's belief (an AgendaId). */
int agenda_of(const Game *g, int f);
/* 0 to 1: how readily a character's house arms, and schemes, under them. */
double temper_aggression(const Person *c);
double temper_cunning(const Person *c);
/* "warlike and scheming" */
void temper_word(double aggression, double cunning, char *out, int n);
/* How two beliefs sit together: 1 shared, -1 opposed, 0 otherwise. */
int belief_affinity(int a, int b);
/* A rival house's day: deaths and succession, births, schooling and marriages. */
void rival_family_day(Game *g, int f);
/* A rival head has died (already marked) outside the family season: the heir takes over. */
void rival_head_died(Game *g, int f, int dead);

/* --- The computer's houses (ai.c) ----------------------------------------------------------- */

/* A house's moves for the season, made with the same actions as the player's. */
void ai_moves(Game *g, int f);
/* A computer house's plans of the quarter, on its own day: war, its court, its dealings and the forest. */
void ai_think(Game *g, int f, SeasonReport *rep);
/* Each day, the computer's houses whose day it is make their plans. */
void houses_day(Game *g, SeasonReport *rep);
void ai_war(Game *g, int f, SeasonReport *rep);
void ai_court(Game *g, int f, SeasonReport *rep);
void ai_deals(Game *g, int f, SeasonReport *rep);
void ai_forest(Game *g, int f, SeasonReport *rep);
/* Notables at court die on any day, as anyone does. */
void court_day(Game *g, SeasonReport *rep);
/* Whether the house still has somewhere to put a habitat. */
bool ai_room_to_grow(Game *g, int f);
/* Whether the house wants to build and finds no open land in reach for any of it. */
bool ai_land_short(Game *g, int f);

/* --- The council and opinion (council.c) ------------------------------------------------ */

/* What one faction thinks of another: what happened between them, leaned by how their heads' beliefs sit. */
int opinion_of(const Game *g, int from, int to);
void shift_opinion(Game *g, int from, int to, int delta);
/* "friendly", "warm", "neutral", "cold", "hostile" */
const char *opinion_word(int n);
/* Council seats: 1, plus wealth, land and influence, less a scandal; 0 outside the federation. */
int seats_of(const Game *g, int f);
int total_seats(const Game *g);
/* Influence a house earns a season. */
int influence_income(const Game *g, int f);
/* How much a faction's head likes a law's option. */
int law_preference(const Game *g, int f, int law, int option);
/* The day of the next council session, today's included. */
int next_session(int day);
/* The council meets when its day comes. */
void council_day(Game *g, SeasonReport *rep);
/* Why you can't put this change to the council now, or NULL. */
const char *can_propose(const Game *g, int law, int option);
const char *do_propose(Game *g, int law, int option);
/* Each quarter: opinion drifts, influence and dividends. News goes into the report. */
void politics_season(Game *g, SeasonReport *rep);
/* One house's quarter with the council, on its own day: the trade tax paid out, influence, and the opinions it holds fading. */
void politics_house(Game *g, int f, SeasonReport *rep);
/* Seats for and against with your vote and, when lobbying, the waverers on your side. */
void tally_motion(const Motion *m, int yours, bool lobby, int *for_seats, int *against_seats);
/* A house's memory of you on a new head: half kept, coloured by the new head's belief. */
void opinion_on_succession(Game *g, int f);

/* The council's other motions, and putting them: on a card when you sit, among the members otherwise. Returns whether it passed. */
Motion readmit_motion(const Game *g, int f);
Motion war_motion(const Game *g, const War *w);
bool put_to_council(Game *g, const Motion *m, SeasonReport *rep);

/* --- Armies and war (war.c) ----------------------------------------------------------- */

static inline bool in_war(const War *w, int f) { return ((w->attackers | w->defenders) >> f) & 1; }
/* The sides against f, as a bit mask. */
static inline uint8_t foes_in(const War *w, int f) { return (w->attackers >> f) & 1 ? w->defenders : (w->defenders >> f) & 1 ? w->attackers : 0; }
static inline int score_for(const War *w, int f) { return (w->defenders >> f) & 1 ? -w->score : w->score; }
/* The leader of the side against f. */
static inline int opponent_of(const War *w, int f) { return (w->attackers >> f) & 1 ? w->defender : w->attacker; }
/* The war in which two factions face each other, or NULL. */
War *war_between(Game *g, int a, int b);
const War *war_between_c(const Game *g, int a, int b);
int wars_of(const Game *g, int f);
/* Every faction at war with f, as a bit mask. */
uint8_t enemies_of(const Game *g, int f);
bool in_truce(const Game *g, int a, int b);

/* The person leading a unit, or NULL. */
const Person *leader_of(const Game *g, const Unit *x);
/* Every unit's strength scales by its minister of war (this), and by its own commander's war skill. */
double command_of(const Game *g, int f);
/* The strength of all its units, and of its allied clans for the player: what others weigh. */
double field_strength(const Game *g, int f);
/* Soldiers a computer house wants: its head's temper, growing with its colony. */
int troop_target(const Game *g, int f);
/* Halls and a house's seat stand behind stronger walls and take longer to take. */
bool seat_like(const Game *g, int index);
/* f's unit stood long enough on an enemy holding to occupy it, or on its own side's to free it. */
void occupy_holding(Game *g, int f, int index);
void free_holding(Game *g, int f, int index);
/* f's unit razed the occupied holding: the building is gone, its land stays its owner's. */
void raze_holding(Game *g, int f, int index);
/* The holdings of `owner`'s that `holder` occupies, a seat aside: what peace could cede. */
int held_holdings(const Game *g, int holder, int owner);
/* A unit's commander may fall when an enemy, or the Weave's creatures, kill it; `how` ends the chronicle's line. */
void leader_risk(Game *g, int u, const char *how);

/* --- Units (units.c) -------------------------------------------------------- */

/* The unit standing on a hex, or -1. */
int unit_at(const Game *g, int index);
/* Units of f of a kind (-1: every kind), on the map; and in training. */
int units_of(const Game *g, int f, int kind);
int training_of(const Game *g, int f, int kind);
double unit_strength(const Game *g, const Unit *u);
/* How much the ground, walls and digging in help a unit hold its hex (its strength is multiplied by it). */
double unit_defence(const Game *g, const Unit *u);
static inline bool fortified(const Unit *u) { return u->still >= FORTIFY_DAYS; }
/* What an attack by some units on an enemy unit should come to, from battles imagined with the luck of war. */
typedef struct {
    double chance;   /* that the target falls first */
    double days;     /* the fighting lasts, on average, when it does */
    double hurt;     /* health the attackers lose, on average, all together */
    double lost;     /* attackers that fall, on average */
    double attack;   /* the attackers' strength together, and the target's with its defence */
    double defence;
} Odds;
Odds attack_odds(const Game *g, const int *units, int n, int target);
/* Its units' strength, all of them; and those within reach of a hex. */
double army_strength(const Game *g, int f);
double strength_near(const Game *g, int f, int index, int reach);
/* Units of f within reach of a hex. */
int units_near(const Game *g, int f, int index, int reach);
/* Puts a new unit on the free hex nearest `near` that f may stand on. Returns it, or -1. */
int spawn_unit(Game *g, int f, int kind, int near);
/* A unit dies (killer: the faction that killed it, or -1). */
void kill_unit(Game *g, int u, int killer);
/* n units of f of a kind (-1: any) die, the nearest to `near` first (-1: anywhere); or a share of them. */
void kill_units(Game *g, int f, int kind, int n, int near);
void kill_share(Game *g, int f, int kind, double share);
/* Whether f's units may stand on a hex: its own land, open land, or an enemy's. */
bool can_enter(const Game *g, int f, int index);
/* Half-days to step between two neighbouring hexes. */
int step_cost(const Game *g, int from, int to);
/* A hex next to a unit at war with f: its zone of control. Stepping into one ends f's unit's day; stepping
 * from one into another takes twice as long. */
bool enemy_zone(const Game *g, int f, int index);
/* The way a unit would walk to a hex: the hexes after where it stands, `to` last. Returns their count, or -1. */
int unit_route(const Game *g, int u, int to, int16_t *out, int max);
/* Days that route would take, -1 if there is none. */
int route_days(const Game *g, int u, int to);

/* Training at a barracks. */
const char *can_train(const Game *g, int index, int kind, int f);
const char *do_train(Game *g, int index, int kind, int f);
/* Soldiers and drones waiting at a barracks, and the days left on the first (0 if none). */
int queue_at(const Game *g, int index, int *days_left);
/* Credits and machine parts a kind of unit costs. */
int unit_credits(int kind);

/* Orders. */
const char *can_order(const Game *g, int u, int to);
const char *do_order(Game *g, int u, int to);
/* Several units sent to a hex: one onto it, the rest around it. Returns how many were sent. */
int do_order_group(Game *g, const int *units, int n, int to);
void do_halt(Game *g, int u);
/* A soldier goes back to work, a drone is scrapped. */
const char *do_disband_unit(Game *g, int u);
/* Days to occupy a holding (or free it), and the unit at work on it there (-1: none). */
int occupy_need(const Game *g, int index);
int occupier_at(const Game *g, int index);
/* What a unit standing where it is works at: occupying an enemy holding (1), freeing one of its side's (-1), or neither (0). */
int occupy_aim(const Game *g, const Unit *x);
/* Days the work a unit is at takes: occupying, freeing or razing. */
int work_need(const Game *g, const Unit *x);
/* Why unit u can't raze the holding it stands on (it must be one its side occupies, not a seat), or NULL. */
const char *can_raze(const Game *g, int u);
const char *do_raze(Game *g, int u);
/* f's units on land of factions it is no longer at war with walk home. */
void units_home(Game *g, int f);
/* A day for every unit: training, steps, battles, occupying, healing. */
void units_day(Game *g);
/* The quarter's pay: unpaid soldiers go home, unpaid drones rust. Computer houses train what they want. */
void pay_units(Game *g, int f, SeasonReport *rep);
const char *can_declare_war(const Game *g, int f);
const char *do_declare_war(Game *g, int f);

/* What the other side would take to end your war with f now. */
typedef struct {
    bool white;
    int tribute; /* -1: they won't pay yet */
    int yield_cost;
    /* You lead your side: peace ends the war for everyone; otherwise you leave it. */
    bool whole;
    /* Their holdings your side occupies, and whether they would cede them now; yours they occupy, which white peace hands back. */
    int cede;
    bool cede_ok;
    int lose;
} PeaceTerms;
bool peace_terms(const Game *g, int f, PeaceTerms *out);
enum { PEACE_WHITE, PEACE_TRIBUTE, PEACE_YIELD, PEACE_CEDE };
const char *do_make_peace(Game *g, int f, int terms);
/* Ends your war with f; positive credits are tribute to you. */
void end_war_with(Game *g, int f, int credits, int cede);
/* Every member not yet in the war joins the side of the member attacked. */
void federation_joins(Game *g, int war_id, SeasonReport *rep);

/* The federation. */
const char *can_leave_federation(const Game *g);
const char *do_leave_federation(Game *g);
const char *rejoin_blocked(const Game *g, int f);
const char *do_ask_rejoin(Game *g);
void rejoin_federation(Game *g, int f, SeasonReport *rep);

/* Pay, troops, the computer's wars, battles and raids, terms. News goes into the report. */
void war_season(Game *g, SeasonReport *rep);
/* One war's quarter, on the day it began counted in quarters: terms for you, or a settlement between others. */
void war_quarter(Game *g, War *w, SeasonReport *rep);
/* A computer house keeps troops by its temper, and pays them, for one season. */
/* Why a house wants war with another, as a sentence part; empty for none. Returns how many reasons. */
int reasons_for_war(Game *g, int f, int target, char *out, int n);

/* --- Diplomacy (diplomacy.c) ------------------------------------------------------------ */

/* Whether a faction deals with others: houses still in play do. */
bool deals_with(const Game *g, int f);
const Deal *deal_between(const Game *g, int a, int b, int kind);
const Deal *deal_by_id(const Game *g, int id);
/* Allies, or one protecting the other: they stand together in war. */
bool pledged(const Game *g, int a, int b);
/* Who stands by f when attacked (its allies and protector), and whom f must defend (its allies and wards). */
uint8_t defenders_of(const Game *g, int f);
uint8_t defended_by(const Game *g, int f);
/* Houses joined by a living married couple. */
bool kin(const Game *g, int a, int b);
/* Why `from` can't put this offer to `to` at all, or NULL. */
const char *offer_block(const Game *g, int from, int to, const Offer *o);
/* How `to` weighs it: it agrees at 0 or more. Its reasons go into why. */
int offer_answer(const Game *g, int from, int to, const Offer *o, char *why, int n);
/* What you know of how a house would answer. */
void answer_hint(const Game *g, int to, const Offer *o, char *out, int n);
/* Puts an agreed offer into effect; the line says what happened. */
void make_deal(Game *g, int from, int to, const Offer *o, char *line, int n);
void end_deal(Game *g, int id);
/* You put an offer to a house, one a season; it answers at once. */
const char *can_offer(const Game *g, int to, const Offer *o);
const char *do_offer(Game *g, int to, const Offer *o);
/* You end an agreement; ending a pact angers the other side. */
const char *do_cancel_deal(Game *g, int id);
const char *deal_name(int kind);
/* One agreement from f's side: "Trading with House Okafor: +12 credits a quarter, 6 quarters left". */
void deal_line(const Game *g, const Deal *d, int f, char *out, int n);
/* A war has begun: pacts between the two sides break; allies and protectors join. */
void pacts_at_war(Game *g, War *w, SeasonReport *rep);
/* Strength that would come to a house's aid: its allies' and protector's armies, at half weight. */
double aid_for(const Game *g, int f);
/* Payments, warmth and expiry of agreements, kin, and the computer's offers. News goes into the report. */
void diplomacy_season(Game *g, SeasonReport *rep);
/* An agreement's day: it pays every quarter from the day it was made, and ends on its last day. */
void deal_day(Game *g, Deal *d, bool pays, SeasonReport *rep);
/* A house warms to the houses it is joined to by marriage, once a quarter on its day. */
void kin_warm(Game *g, int f);
/* House `from` puts an offer to you on a card. */
void offer_card(Game *g, int from, const Offer *o);
/* A match for a computer house's child with a willing friendly house's member, or -1. */
int house_match(Game *g, int f, int who);
/* Marries two people of different houses: the spouse joins the household of the first. */
void wed(Game *g, int a, int b);
/* Joins a war on one side; used by cards and by pacts. */
void join_war_side(Game *g, int war_id, int f, bool attackers);

/* --- The court (court.c) ------------------------------------------------------------------ */

/* A post: a minister runs an area in place of the head, a director a building, a governor an outpost;
 * an envoy sits at another house's court and a spy hides in it. */
enum { POST_NONE, POST_MINISTER, POST_DIRECTOR, POST_GOVERNOR, POST_ENVOY, POST_SPY, POST_COMMANDER, POST_KINDS };
typedef struct {
    uint8_t kind;
    int16_t arg;
} Post;
extern const char *const POST_NAMES[POST_KINDS];
extern const char *const POST_TEXT[POST_KINDS];
extern const char *const MINISTRIES[SKILL_COUNT];

static inline Post post_of(const Person *c) { return (Post){c->post, c->post_arg}; }
bool has_court(const Game *g, int f);
/* The living people holding posts at f's court; returns how many. */
int courtiers(const Game *g, int f, int *out);
/* Colony notables looking for a place. */
int seekers(const Game *g, int *out);
/* Family members free to serve: grown, not the head, not leading the army, holding no post. */
int free_family(const Game *g, int f, int *out);
bool in_family(const Game *g, int who, int f);
int post_skill(Post p);
int skill_at(const Person *c, Post p);
/* What a notable asks a season. */
int fair_wage(const Person *c);
/* What a courtier is paid a season: nothing for family. */
int wage_of(const Game *g, int who);
int wage_bill(const Game *g, int f);
/* "Minister of the treasury", "Spy in House Okafor". */
void post_name(const Game *g, Post p, char *out, int n);
int holder_of(const Game *g, int f, Post p);
const char *post_block(const Game *g, int f, Post p);
/* The posts f could fill now, open or held, and those open. */
int all_posts(const Game *g, int f, Post *out, int max);
int open_posts(const Game *g, int f, Post *out, int max);
const char *can_appoint(const Game *g, int f, int who, Post p);
void appoint_in(Game *g, int f, int who, Post p);
/* Lets someone go: family step down, notables go back to looking for a place. */
void release_post(Game *g, int who);
const char *do_appoint(Game *g, int who, Post p);
const char *do_dismiss(Game *g, int who);
/* What the court does. */
int minister_of(const Game *g, int f, int skill);
void with_ministers(const Game *g, int f, int skills[SKILL_COUNT]);
int director_at(const Game *g, int index);
int governed(const Game *g, int f, int *out, int max);
int governor_influence(const Game *g, int f);
int agent_in(const Game *g, int f, int kind, int target);
int counter_intrigue(const Game *g, int f);
int spy_scheme_bonus(const Game *g, int f, int target);
double caught_chance(const Game *g, int spy);
double war_minister_bonus(const Game *g, int f);
int loyalty_target(const Game *g, int who, int f, bool unpaid);
/* "devoted", "loyal", "restless", "disloyal", "about to leave"; "family" for family. */
const char *loyalty_word(const Game *g, int who);
/* Wages, envoys, spies, loyalty and the computer's courts; then the notables looking for a place. */
void court_season(Game *g, SeasonReport *rep);
/* One house's court, on its own day once a quarter: wages, loyalty, spies. */
void court_house(Game *g, int f, SeasonReport *rep);
void refresh_seekers(Game *g);

/* --- Schemes (schemes.c) ---------------------------------------------------------------------- */

enum { SCHEME_GIFTS, SCHEME_RUMOURS, SCHEME_SABOTAGE, SCHEME_ACCIDENT, SCHEME_COUNT };
typedef struct {
    const char *name, *description;
    int credits, influence;
    /* Percent before skills; and of being found out, more if it fails. */
    int success, discovery;
    int skill;
    /* Found out: the target's opinion and every other house's fall, and the target may gain a claim on you. */
    int exposed_opinion, exposed_others;
    bool exposed_claim;
} SchemeDef;
extern const SchemeDef SCHEMES[SCHEME_COUNT];
typedef struct {
    int success, discovery, discovery_on_failure;
} SchemeOdds;
SchemeOdds scheme_odds(const Game *g, int scheme, int f);
const char *can_scheme(const Game *g, int scheme, int f);
/* Plans a scheme: a card with the cost, the odds and what being found out costs. The dice are rolled now. */
const char *do_scheme(Game *g, int scheme, int f);

/* --- The Vael (clans.c) ----------------------------------------------------------- */

enum { WAY_REVERENT, WAY_TRADERS, WAY_WARY, WAY_RAIDERS, WAY_COUNT };
typedef struct {
    const char *name;
    const char *text;
    /* 0 to 1: how readily it fights; how readily it raids and trades; how much the forest's fate moves it; how hard it is to drive out. */
    double aggression, raid, trade, reverence, defence;
} VaelWay;
extern const VaelWay VAEL_WAYS[WAY_COUNT];

/* The clan a person belongs to by blood, or -1. */
static inline int clan_of(const Person *c) { return c->house <= CLAN_HOUSE(0) && c->house > CLAN_HOUSE(CLAN_MAX) ? CLAN_HOUSE(0) - c->house : -1; }
/* The villages, deep in the forest, each with a leader, a family and a way of life. */
void new_clans(Game *g);
static inline bool clan_alive(const Game *g, int c) { return c >= 0 && c < g->clan_count && g->clans[c].used && !g->clans[c].gone; }
/* Whether you have seen the village. */
bool clan_known(const Game *g, int c);
/* The clan whose village stands on a hex, or -1. */
int clan_at(const Game *g, int index);
/* Why nothing may be built, paved or claimed here because of a village, or NULL. */
const char *village_block(const Game *g, int index);
int clan_way(const Game *g, int c);
/* The clan's name to start a sentence: "The Murmur". */
const char *clan_title(const Game *g, int c);
double clan_aggression(const Game *g, int c);
int clan_warriors(const Game *g, int c);
/* What a clan thinks of a house. */
double clan_opinion(const Game *g, int c, int f);
void shift_clan(Game *g, int c, int f, double delta);
/* Buildings of a house near the village. */
int clan_near_buildings(const Game *g, int c, int f);
int hired_workers(const Game *g);
int clan_wages(const Game *g);
/* Troops your allied clans bring to a battle. */
int ally_strength(const Game *g);
int max_hire(const Game *g, int c);
/* What a season of a clan's trade costs. */
int clan_trade_cost(const Game *g);
/* Touched members of your family, who can speak for an alliance. */
int voices(const Game *g);
/* Opinion, trade, wages and alliances, then each clan's family and its life among the houses. */
void clan_season(Game *g, SeasonReport *rep);
/* One clan's quarter, on its own day. */
void clan_quarter(Game *g, int c, SeasonReport *rep);
/* The clans' families, each day: the old die and leaders are succeeded, children are born, the grown marry. */
void clan_families_day(Game *g, SeasonReport *rep);
/* A house drives a clan out by force: the village and its forest are gone, and every other clan turns on that house. */
void drive_out(Game *g, int c, int f);

const char *can_clan_gift(const Game *g, int c);
const char *do_clan_gift(Game *g, int c);
const char *can_clan_trade(const Game *g, int c);
const char *do_clan_trade(Game *g, int c, bool on);
/* n hired (negative: let go). */
const char *can_hire(const Game *g, int c, int n);
const char *do_hire(Game *g, int c, int n);
const char *can_ally(const Game *g, int c);
const char *do_ally(Game *g, int c);
const char *can_protect(const Game *g, int c);
const char *do_protect(Game *g, int c, bool on);
const char *can_displace(const Game *g, int c);
const char *do_displace(Game *g, int c);

/* --- The Weave and the spores (weave.c) ---------------------------------------------- */

void new_weave(Game *g);
int forest_count(const Game *g);
/* 0 to 100: how much of its forest the Weave still has. */
int weave_health(const Game *g);
/* How the Weave regards a house, -100 to 100. */
double weave_regard(const Game *g, int f);
/* Changes it; harm is remembered. */
void shift_weave(Game *g, int f, double amount);
bool weave_pact(const Game *g, int f);
/* A forest hex within reach of one of the Weave's dens. */
bool den_reach(const Game *g, int index);
/* The Weave's creatures hunt f's units standing at `index`: near a den, and the Weave ill-disposed to f with no pact. */
bool creatures_hunt(const Game *g, int f, int index);
/* f's units fought a day on hex `index`: if it is forest, the Weave thinks less of f. */
void weave_battle(Game *g, int f, int index);
const char *weave_mood(double regard);
const char *spore_stage(double exposure);
static inline bool is_organ(int b) { return b == B_SPORE_TOWER || b == B_DIGESTER || b == B_DEN; }
/* Whether a hex touches the forest. */
bool at_forest_edge(const Game *g, int index);
/* A house's buildings at the forest's edge that trouble the Weave; fills out[] if given. */
int edge_buildings(const Game *g, int f, int *out);
/* A season's harm from a house's pollution and its buildings at the edge. */
double season_harm(int pollution, int edge);
/* What a building adds to that harm each season, for the hex panel. */
double building_harm(const Game *g, int index);
/* Why a harvester gathers nothing, or NULL. */
const char *harvest_blocked(const Game *g, int index);
/* The Weave's organs, of a kind (B_NONE: all); fills out[] if given. */
int organs(const Game *g, int kind, int *out);
int organ_cap(const Game *g);
/* Spore towers near a house's holdings, up to the most that count. */
int towers_near(const Game *g, int f);

/* Cutting down (or, cheaper and crueller, burning) a hex of forest. */
const char *can_clear(const Game *g, int index, bool burn);
const char *do_clear(Game *g, int index, bool burn);
/* A building is lost to the forest: no refund. */
void raze(Game *g, int index);

/* The spores your colony would breathe this season, before masks. */
double exposure_gain(const Game *g);
int mask_cost(const Game *g);
void do_masks(Game *g, bool family, bool on);
/* Colonists' mood lost to fear of the Touched. */
int touched_mood(const Game *g);
const char *can_commune(const Game *g);
const char *do_commune(Game *g);
/* A house breaks its pact with the Weave. */
void break_pact(Game *g, int f);
/* The clans hear that a house cleared the forest. */
void clans_hear_clearing(Game *g, int index, int f, bool anywhere);

/* The Weave's season: harm, calm and spreading forest; the computer's houses
 * cut into it; once a year its own turn; then the spores. */
void weave_season(Game *g, SeasonReport *rep);

/* The first Touched member of the family who still breathes (robots don't), or -1. */
int touched_voice(const Game *g);

/* --- The undying (undying.c) ------------------------------------------------------- */

static inline bool is_robot(const Person *c) { return c->fate == FATE_ROBOT && c->died == NOT_DEAD; }
/* Living members of your family in robot bodies. */
int robot_count(const Game *g);
/* What a robot body costs now: licensed robotics makes it dearer. */
int robot_cost(const Game *g);
/* Why no robot body can be made now, or NULL. */
const char *robot_blocked(const Game *g);
/* Whether the undying may lead a house. */
bool undying_may_lead(const Game *g);
int parts_in_store(const Game *g);
/* Hands the house to the head's heir. Returns the new head, or -1. */
int step_down(Game *g);
/* After a law changes: the undying give up what they may no longer hold. */
void enforce_undying(Game *g);
/* One season for the robot bodies: fed machine parts, worn, and failing at 100. */
void robot_season(Game *g, SeasonReport *rep);

/* --- The mystery (mystery.c) -------------------------------------------------------- */

extern const char *const CHAPTERS[5];
extern const struct EndingDef {
    const char *name, *text;
} ENDINGS[ENDING_COUNT];
void new_mystery(Game *g);
static inline bool weave_dead(const Game *g) { return g->mystery.ending == ENDING_LAST_FIRE; }
int path_for(double memory);
/* Why an ending can't be chosen, or NULL. */
const char *covenant_blocked(const Game *g);
const char *dream_blocked(const Game *g);
void apply_ending(Game *g, int ending);
/* The next chapter, when its time has come; a reckoning hardens it; after the last fire the forest withers. */
void mystery_season(Game *g, SeasonReport *rep);

/* --- Playing the Weave (weaveplay.c) ------------------------------------------------- */

/* The player is the Weave: biomass is kept in its credits, spores in its influence. A turn is a year. */
static inline bool weave_campaign(const Game *g) { return g->campaign == CAMPAIGN_WEAVE; }
static inline int years_played(const Game *g) { return g->turn / 4; }
/* Sets up the Weave's side of a new campaign: the heart, its stores, what the houses feel. */
void setup_weave_campaign(Game *g);
/* The newcomers' families, each day. */
void newcomer_families_day(Game *g);
/* Forest joined to the heart through forest: marks out[] (if given) and returns how many. */
int weave_core(const Game *g, uint8_t *out);
/* Forest cut off from the heart, not counting what broke away: each hex's lobe in label[] (or -1),
 * each lobe's size in sizes[]; returns how many lobes. */
int weave_lobes(const Game *g, int16_t *label, int *sizes, int max);
/* What the Weave earns a year. */
void weave_income(const Game *g, int *biomass, int *spores);
/* Organs of a kind standing in forest that still listens; fills out[] if given. */
int live_organs(const Game *g, int kind, int *out);
const char *can_grow(const Game *g, int index);
const char *do_grow(Game *g, int index);
const char *can_grow_organ(const Game *g, int index, int kind);
const char *do_grow_organ(Game *g, int index, int kind);
/* Overgrowing a house's hex at the forest's edge: creatures from dens nearby against its troops. */
int overgrow_strength(const Game *g, int index);
int holding_defence(const Game *g, int index);
int heart_defence(const Game *g);
/* Percent chance an overgrowth succeeds. */
int overgrow_odds(const Game *g, int index);
const char *can_overgrow(const Game *g, int index);
/* Sends the creatures; *won says whether the hex was taken. */
const char *do_overgrow(Game *g, int index, bool *won);
/* Spores against a house: a storm, dreams, a pact. */
const char *can_storm(const Game *g, int f);
const char *do_storm(Game *g, int f);
const char *can_whisper(const Game *g, int f);
const char *do_whisper(Game *g, int f);
const char *can_offer_pact(const Game *g, int f);
const char *do_offer_pact(Game *g, int f);
/* A house of newcomers: still on the planet and not yet the Weave's. */
bool newcomer(const Game *g, int f);
/* How the newcomers stand: driven off, absorbed, bound by pacts, of all of them. */
void answered(const Game *g, int *fled, int *absorbed, int *pacts, int *total);
/* Where a house stands with the Weave, in a few words. */
const char *standing(const Game *g, int f);
/* One Weave turn: a year for the Weave, four seasons for the newcomers. */
/* A quarter of the newcomers' year; on the first of January, the Weave's own year too. */
void weave_quarter(Game *g);

/* --- Event cards (events.c) -------------------------------------------------------- */

void roll_random_event(Game *g);
PendingEvent *queue_event(Game *g, int def, int subject);
/* One line for an effect, or empty if it says nothing worth showing. */
void describe_effect(const Game *g, const PendingEvent *e, const Effect *x, char *out, int n);
/* All a choice does, as one line. */
void describe_choice(const Game *g, const PendingEvent *e, const Choice *c, char *out, int n);
const char *choice_blocked(const Game *g, int choice);
/* Answers the first waiting card. */
const char *resolve_event(Game *g, int choice);
const char *can_seek_match(const Game *g, int who);
const char *do_seek_match(Game *g, int who);

/* --- Contracts (contracts.c) ------------------------------------------------------ */

/* Drops lapsed offers, and those of houses that are gone; sometimes a house makes a new one. Returns how many. */
int refresh_offers(Game *g);
const char *can_accept_offer(const Game *g, int id);
const char *accept_offer(Game *g, int id);
const char *decline_offer(Game *g, int id);
/* Walking away: this many seasons of the contract's value. */
int cancel_fee(const Contract *c);
const char *can_cancel_contract(const Game *g, int id);
const char *cancel_contract(Game *g, int id);
/* Drops the contracts that have run their course. */
void end_contracts(Game *g);
/* How a contract went when it was last settled (this quarter or the one before), or NULL. */
const ContractLine *last_delivery(const Game *g, int id);
/* The day a held contract is next settled: every QUARTER_CYCLE days from the day it was taken on, at that day's end. */
int contract_due_day(const Game *g, const Contract *c);

#endif
