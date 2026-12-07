#ifndef INH_GAME_H
#define INH_GAME_H

/* A whole campaign: the planet, every faction, the market and the season.
 * Plain data with fixed-size arrays, so a game copies with memcpy (undo,
 * forecasts, the computer's look-ahead) and saves as it is. */

#include <stdbool.h>
#include <stdint.h>

#include "people.h"
#include "world.h"

/* Bump when Game changes shape: older saves are then dropped. */
#define SAVE_VERSION 4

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
    int amount;
    int credits;
} TradeLine;

typedef struct {
    int index;
    uint8_t building;
    char reason[REPORT_REASON];
} Stop;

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
} SeasonReport;

/* A player in the world. Every faction of a kind runs the same rules; the
 * player's is just the one whose orders come from the screen. */
typedef struct {
    bool used;
    char name[NAME_LEN];
    uint32_t color; /* 0xRRGGBB */
    bool ai;
    bool gone;
    int credits;
    int population;
    int mood; /* 0 to 100 */
    int pollution;
    /* Tile index of its seat. */
    int capital;
    MarketOrder orders[RES_COUNT];
    /* Buildings placed this turn, reported as finished when it ends. */
    uint8_t built[BUILT_MAX];
    int built_count;
    int salvaged;
    /* The person who heads it, or -1. */
    int head;
    /* The political currency: proposing laws, lobbying. */
    int influence;
    /* Sits on the federation's council. */
    bool member;
    /* Seasons left of a scandal, which costs a council seat. */
    int scandal;
} Faction;

/* --- People ------------------------------------------------------------------- */

#define PEOPLE_MAX 800
#define NOBODY (-1)
#define NOT_DEAD (-32768)
/* Whose blood: a faction index, or the colony's notable families. */
#define HOUSE_COLONY (-2)

enum { FATE_NONE, FATE_GONE, FATE_UPLOADED };
enum { SEX_F, SEX_M };

/* A person, by index in Game.people; nobody is ever removed. */
typedef struct {
    char name[16];
    uint8_t sex;
    uint8_t fate;
    int8_t house;     /* faction of the blood, or HOUSE_COLONY */
    int8_t household; /* faction whose household they belong to, or -1 */
    int16_t born;     /* turn of birth, negative before landing */
    int16_t died;     /* NOT_DEAD while alive */
    uint32_t traits;  /* bit per TraitId */
    int8_t skills[SKILL_COUNT];
    int16_t parents[2];
    int16_t spouse;
    bool educated;
    /* What they believe the colony should be (an AgendaId). */
    int8_t belief;
    int8_t education; /* EDUCATION index, or -1 */
    uint8_t genes[GENE_COUNT];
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
    EF_FATE,       /* who, fate */
    EF_DIE,        /* who */
    EF_MARRY,      /* who: weds the card's suitor */
    EF_CHRONICLE,  /* the choice's note goes into the chronicle */
    EF_INFLUENCE,  /* amount */
    EF_OPINION,    /* who (a faction): its opinion of you, by amount */
    EF_LAW,        /* what (a law) becomes option `amount` */
};

/* Effects can depend on the choice's roll. */
enum { BRANCH_ALWAYS, BRANCH_SUCCESS, BRANCH_FAILURE };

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
    /* Shown with the effects. */
    char note[96];
} Choice;

enum { EV_FATE, EV_EDUCATION, EV_ILLNESS, EV_PROPOSAL, EV_STRIKE, EV_FESTIVAL, EV_PRODIGY, EV_INVENTOR, EV_ANCESTOR, EV_COUNCIL, EV_COUNT };

/* A motion before the council and how every member will vote. */
enum { VOTE_AGAINST = -1, VOTE_ABSTAIN = 0, VOTE_FOR = 1 };
typedef struct {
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

#define EVENT_QUEUE 6
#define CHRONICLE_MAX 160
#define CHRONICLE_LEN 160

typedef struct {
    int turn;
    char text[CHRONICLE_LEN];
} ChronicleEntry;

typedef struct {
    /* Current price of each good (fractional; trades use the rounded value). */
    double prices[RES_COUNT];
    /* The last seasons' prices, oldest first. */
    float history[RES_COUNT][MARKET_HISTORY];
    int history_len;
    /* What every faction made and used last season: what prices drift toward. */
    int made[RES_COUNT], used[RES_COUNT];
    /* Goods used up this season outside production, such as parts for upgrades. */
    int spent[RES_COUNT];
} Market;

typedef struct {
    World world;
    uint32_t rng;
    /* Seasons played; 0 is spring of year 1. */
    int turn;
    /* The faction played from the screen. */
    int player;
    int faction_count;
    Faction factions[FACTION_MAX];
    Market market;
    /* The player's last season. */
    SeasonReport report;
    bool has_report;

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
} Game;

/* --- Setting up ----------------------------------------------------------- */

void game_new(Game *g, uint32_t seed);
/* Lays richness and rare finds into the map; none near `avoid` (landing sites). */
void place_deposits(World *w, const int *avoid, int avoid_count);
/* A number in [0, 1) from the game's own dice. */
double game_rand(Game *g);

static inline Faction *player(Game *g) { return &g->factions[g->player]; }
static inline const Faction *player_c(const Game *g) { return &g->factions[g->player]; }

const char *season_name(int turn);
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
int housing(const Game *g, int f);

/* --- The season's work -------------------------------------------------------- */

#define NET_MAX 256
#define SITE_MAX 1024
#define DEPOT_MAX 64
#define FREIGHT_UNLIMITED (1 << 29)

enum { ST_NONE, ST_RUNNING, ST_PAUSED, ST_STOPPED };

/* A network: buildings next to each other or joined by roads. Goods and
 * power move inside it and not between networks. Its sites are groups of
 * touching buildings; goods moving between sites use road freight. */
typedef struct {
    int first_site, site_count;
    int roads;
    int capacity;
    int power;
    int freight_used;
    int made[RES_COUNT], used[RES_COUNT];
} Net;

/* One faction's working season: the same code runs it and forecasts it. */
typedef struct {
    int faction;
    int16_t net_of[MAP_MAX_TILES];  /* network of a building or road tile, or -1 */
    int16_t site_of[MAP_MAX_TILES]; /* site of a building, or -1 */
    int net_count;
    Net nets[NET_MAX];
    int site_count;
    int site_net[SITE_MAX];
    int site_first[SITE_MAX]; /* where the site keeps its goods */
    int pools[SITE_MAX][RES_COUNT];
    /* Each building's state, and why it stopped (index into stops). */
    uint8_t state[MAP_MAX_TILES];
    int16_t stop_of[MAP_MAX_TILES];
    int stop_count;
    Stop stops[SITE_MAX];
    /* Working trade depots and how much each can move. */
    int depot_count;
    struct {
        int tile, capacity;
    } depots[DEPOT_MAX];
    int workers, colonist_workers, employed;
    bool striking;
    int produced[RES_COUNT], consumed[RES_COUNT];
    int pollution;
    int food_needed, food_eaten;
} Production;

/* Groups the faction's buildings and roads into networks and sites. */
void find_networks(const Game *g, int f, Production *p);
/* The working part of a season. Reads the game and changes nothing. */
void produce(const Game *g, int f, Production *p);
/* How much of a good a network holds now (power: spare). */
int net_total(const Production *p, int net, int r);

/* What the coming season looks like if the turn ended now. */
typedef struct {
    Production p;
    int idle;
    int stock_now[RES_COUNT], stock_after[RES_COUNT], net[RES_COUNT];
    /* What buy orders bring in at the start of the season. */
    TradeLine bought[RES_COUNT];
} Forecast;

/* Forecasts the player's season. `scratch` is a game-sized workspace. */
void forecast(const Game *g, Forecast *out, Game *scratch);
/* Spare power or goods in the networks a building on this hex would join. */
int spare_near(const Game *g, const Production *p, int index, int r);
/* Goods stored by a faction across all its land. */
void total_stock(const Game *g, int f, int out[RES_COUNT]);

/* --- The market --------------------------------------------------------------- */

/* The price the next unit trades at. */
int trade_price(const Market *m, int r);
int sell_price(const Game *g, int f, int market_price);
int buy_price(const Game *g, int f, int market_price);
/* A new side of an order from the screen: its limit a little either side of today's price. */
OrderSide default_side(const Market *m, int r, bool buy);
double balance_price(int r, int made, int used);
/* What selling up to `units` would bring if the faction sold alone, down to `limit`. */
void preview_sale(const Game *g, int f, int r, int units, int limit, int *sold, int *credits, int *after);

/* --- The turn ------------------------------------------------------------------- */

/* Runs one season in place. */
void end_turn(Game *g);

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
int age_of(const Person *c, int turn);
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

/* Deaths, births and birthdays for the player's family; news goes into the report. */
void family_season(Game *g, SeasonReport *rep);
/* Announces a family death, settles succession and asks what becomes of an adult. */
void handle_death(Game *g, int who, SeasonReport *rep);
/* Adds a person; returns their index, or -1 if the book is full. */
int add_person(Game *g, const Person *c);
/* A possible spouse for a family member, from the colony's notable families. */
void suitor_for(Game *g, int who, Person *out);

/* What a house stands for: its head's belief (an AgendaId). */
int agenda_of(const Game *g, int f);
/* 0 to 1: how readily a character's house arms, and schemes, under them. */
double temper_aggression(const Person *c);
double temper_cunning(const Person *c);
/* "warlike and scheming" */
void temper_word(double aggression, double cunning, char *out, int n);
/* How two beliefs sit together: 1 shared, -1 opposed, 0 otherwise. */
int belief_affinity(int a, int b);
/* Deaths and succession, births, schooling and marriages in a rival house. */
void rival_family_season(Game *g, int f);

/* --- The computer's houses (ai.c) ----------------------------------------------------------- */

/* A house's moves for the season, made with the same actions as the player's. */
void ai_moves(Game *g, int f);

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
/* Turn of the next council session. */
int next_session(int turn);
/* Why you can't put this change to the council now, or NULL. */
const char *can_propose(const Game *g, int law, int option);
const char *do_propose(Game *g, int law, int option);
/* Opinion drifts, influence and dividends, then the council's spring session. News goes into the report. */
void politics_season(Game *g, SeasonReport *rep);
/* Seats for and against with your vote and, when lobbying, the waverers on your side. */
void tally_motion(const Motion *m, int yours, bool lobby, int *for_seats, int *against_seats);
/* A house's memory of you on a new head: half kept, coloured by the new head's belief. */
void opinion_on_succession(Game *g, int f);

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

#endif
