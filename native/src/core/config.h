#ifndef INH_CONFIG_H
#define INH_CONFIG_H

/* Balance numbers and map layout. Starting points to tune, as in the
 * TypeScript game's src/data files. */

#define MAP_WIDTH 48
#define MAP_HEIGHT 32
/* Room for bigger planets later without changing the save layout. */
#define MAP_MAX_TILES (64 * 48)

/* Thresholds apply to smooth noise between 0 and 1. */
#define MAP_ICE 0.97
#define MAP_TUNDRA 0.87
#define MAP_ROCK 0.7
#define MAP_HIGHLANDS 0.62
#define MAP_VOLCANIC 0.75
#define MAP_VOLCANIC_ELEVATION 0.5
#define MAP_MARSH 0.63
#define MAP_MARSH_ELEVATION 0.48
#define MAP_DUST 0.37
#define MAP_HEXES_PER_CRATER 160
#define MAP_CRATER_SPREAD 0.45

/* Terrain guaranteed near a landing site: at least `min` hexes within `radius`. */
#define LANDING_ROCK_MIN 3
#define LANDING_ROCK_RADIUS 3
#define LANDING_ICE_MIN 2
#define LANDING_ICE_RADIUS 4

/* The Weave's forest: noise above this on plains, kept clear of the landing. */
#define WEAVE_FOREST_THRESHOLD 0.63
#define WEAVE_FOREST_CLEAR_OF_LANDING 3

/* --- The colony ------------------------------------------------------------ */

/* Leftover goods kept per good at each site (a group of touching buildings). */
#define STORAGE_CAP 50
/* Share of the build cost returned on demolish. */
#define DEMOLISH_REFUND 0.5
/* Building takes days: a base, and more for dearer buildings (on their base cost). */
#define BUILD_DAYS_BASE 15
#define BUILD_DAYS_PER_CREDIT 0.2

/* A house at the start of a campaign. */
#define HOUSE_START_CREDITS 600
#define HOUSE_START_FOOD 30
#define HOUSE_START_POPULATION 8
#define HOUSE_START_MOOD 60
/* Homes in the landed ships, before any habitat is built. */
#define HOUSE_BASE_HOUSING 10

/* Colonists: how they eat, grow, work and feel. */
#define COL_FOOD_EACH 0.5        /* food per colonist per season, total rounded up */
#define TROOP_FOOD 0.5            /* food per soldier per season, from what the colonists leave */
#define UNIT_HUNGER 2             /* hit points a hungry soldier loses a day, instead of healing */
#define COL_MOOD_BASE 55         /* mood drifts halfway to its target each season */
#define COL_MOOD_FED 10
#define COL_MOOD_HUNGRY 40       /* scaled by the share left hungry */
#define COL_MOOD_CROWDED 25
#define COL_MOOD_IDLE 10         /* when more than COL_IDLE_SHARE have no work */
#define COL_IDLE_SHARE 0.3
#define COL_STRIKE_MOOD 35       /* below it only COL_STRIKE_WORKFORCE of them work */
#define COL_STRIKE_WORKFORCE 0.75
#define COL_LEAVE_MOOD 20        /* below it one colonist leaves each season */
#define COL_STARVE_LOSS 0.25     /* share of the hungry who leave or die */
#define COL_GROWTH_MOOD 50       /* births need food for all, this mood, and free homes */
#define COL_GROWTH_RATE 0.03
#define COL_FED_MONTHS 3         /* months in a row fed before a colony grows */
#define COL_POD_CHANCE 0.04      /* a survivor pod from the lost expedition */
#define COL_POD_SIZE 3

/* The colony market. Each unit traded moves the price by IMPACT / volume. */
#define MARKET_IMPACT 0.3
#define MARKET_ELASTICITY 0.8    /* how strongly balance follows use over making */
#define MARKET_SMOOTHING 0.5     /* share of the gap to balance closed over a quarter, a little each day */
#define MARKET_FLOOR 0.2         /* balance stays within these multiples of base */
#define MARKET_CEILING 5.0
#define MARKET_HISTORY 40        /* months of price history kept */
#define MARKET_SELL_BELOW 0.75   /* a new order from the screen */
#define MARKET_BUY_ABOVE 1.25
#define MARKET_HASTE 0.05        /* trading at once costs this much more, or pays this much less, with no edge from your head */

/* Land claims and sight. */
#define LAND_START_RADIUS 2
#define LAND_CLAIM_BASE 5
#define LAND_CLAIM_PER_HEX 3
#define LAND_SIGHT 3
#define LAND_CENTRE_SIGHT 5

/* What lies in the ground. */
#define RICH_POOR_FACTOR 0.75
#define RICH_RICH_FACTOR 1.5
#define RICH_ABOVE 0.6
#define POOR_BELOW 0.4
#define EXTRACTOR_OUTPUT 2
#define SURVEY_COST 25
#define SURVEY_RADIUS 1
#define SALVAGE_COST 40
#define SALVAGE_CREDITS 250
#define SALVAGE_PARTS 3

/* The dynasty (src/data/dynasty.ts). */
#define ADULT_AGE 16
#define FOUND_HEAD_AGE_MIN 38
#define FOUND_HEAD_AGE_MAX 52
#define FOUND_SPOUSE_GAP 6
#define FOUND_CHILDREN_MIN 2
#define FOUND_CHILDREN_MAX 4
#define FOUND_CHILD_AGE_MIN 3
#define FOUND_CHILD_AGE_MAX 17
#define FOUND_HEAD_FOCUS 4
#define QUARTER_DAYS 91.25   /* a quarter's chances are spread over its days */
#define QUARTER_CYCLE 91     /* what comes once a quarter comes every this many days, each on a day of its own */
#define CLAN_DAY 20          /* clan c's day, counted in QUARTER_CYCLE: CLAN_DAY + c * CLAN_DAY_SPREAD */
#define CLAN_DAY_SPREAD 23
#define WEAVE_SEASON_MDAY 21 /* the Weave's season: the 21st of March, June, September and December */
#define BIRTH_CHANCE 0.05     /* a quarter, while the younger partner is of age */
#define BIRTH_SLOWDOWN 3      /* children before births get rarer */
#define BIRTH_SLOW_FACTOR 0.35
#define FERTILE_UP_TO 43
#define GROWTH_CHANCE 0.5     /* each birthday from 16 to 50: one skill grows */
#define GROWTH_UNTIL 50
#define MAX_SKILL 20
#define UPLOAD_COST 250
#define BUILD_DISCOUNT_PER_INDUSTRY 0.02
#define BUILD_DISCOUNT_MAX 0.3
#define PRICE_EDGE_PER_TRADE 0.01
#define PRICE_EDGE_MAX 0.2
#define UPGRADE_DISCOUNT_PER_SCIENCE 0.03
#define UPGRADE_DISCOUNT_MAX 0.4
#define EDUCATION_SKILL 4
#define EDUCATION_TRAIT_PERCENT 25
#define MATCHMAKER_FEE 20

/* --- The rival houses ----------------------------------------------------------------- */

#define RIVAL_COUNT 4
/* Open, unforested hexes a seat needs within 4 (of 61), so it has room to grow. */
#define RIVAL_OPEN_AROUND_SEAT 30
/* Rival children are schooled at home: this much on one skill. */
#define RIVAL_SCHOOLING 3
/* A grown child of a rival house marries each season with this chance. */
#define RIVAL_MATCH_CHANCE 0.08
/* An heir found nowhere: a cousin of this age or a little older. */
#define RIVAL_COUSIN_AGE 25

/* --- How the computer plays a house (starting points to tune) --------------------------- */

#define AI_RESERVE 60            /* credits always kept back */
#define AI_THINK_DAYS 91         /* a computer house makes its plans once in this many days, */
#define AI_BUILD_DAYS 30         /* builds once a month, */
#define AI_ORDER_DAYS 7          /* and looks over its market orders once a week */
#define AI_THINK_SPREAD 37       /* each on a day of its own: house f on day 1 + f * this (counted in AI_THINK_DAYS - 1) */
#define AI_FREIGHT_FULL 0.9      /* share of a network's freight in use before it lays rail and adds depots */
#define AI_BUILDS_PER_SEASON 4   /* most buildings placed in a season */
#define AI_MAX_ROAD 6            /* longest road laid to reach a new building */
#define AI_STRANDED_GOODS 8      /* goods for sale piled at a site without a depot before one is built there */
#define AI_SPARE_START 3         /* spare power kept before growing */
#define AI_FOOD_TO_SELL 8        /* a house that sells food grows this much past what its colonists eat */
#define AI_FOOD_SEASONS_KEPT 2   /* seasons of meals kept before selling food */
#define AI_SELL_FLOOR 0.5        /* sells no lower than this share of the base price */
#define AI_BUY_CEILING 1.5       /* buys no higher than this share */
#define AI_ALLOY_KEPT 6          /* alloy kept for its fabricators */
#define AI_PARTS_WEIGHT 3        /* one machine part counts as this many alloy when choosing what to grow */
#define AI_UPGRADE_FROM 12       /* mechanizes only once it has this many buildings */
#define AI_UPGRADE_MARGIN 300    /* credits kept beyond an upgrade's price */
#define AI_PARTS_FOR_UPGRADE 2   /* machine parts kept (or bought) for the next upgrade */
#define AI_OUTPOST_AT 5          /* land this far from every centre: an outpost at the far edge */
#define AI_OUTPOST_MARGIN 100
#define AI_RICH_WORTH 2          /* known rich ground is worth this many hexes of road (poor ground costs as many) */
#define AI_SURVEY_REACH 3
#define AI_SURVEY_MARGIN 150
#define AI_EXTRACTOR_MARGIN 100
#define RANDOM_EVENT_CHANCE 0.3

/* --- Influence and the council (src/data/politics.ts) -------------------------------------- */

#define INFLUENCE_START 5
#define INFLUENCE_BASE 1
#define INFLUENCE_PER_DIPLOMACY 5 /* one more a season per this many points of the head's diplomacy */
#define INFLUENCE_PER_HALL 1      /* a season, for each hall taken from another house */
#define INFLUENCE_MAX 50
#define SEAT_CAP 8
#define CREDITS_PER_SEAT 1500
#define LAND_PER_SEAT 40
#define INFLUENCE_PER_SEAT 15
#define SCANDAL_SEATS 1
#define SESSION_YEAR_DAY 59     /* the council meets on 1 March, every year from year 2 */
#define PROPOSE_COST 10
#define LOBBY_COST 6
#define AI_PROPOSE_ABOVE 10     /* a house proposes once it can spend this much influence */
#define WAVER_BELOW 8           /* votes this close to undecided can be lobbied */
#define OPINION_PROPOSER 5      /* voting with or against the house that proposed */
#define OPINION_CARES 3         /* ...or a house that cares strongly about the law */
#define BELIEF_LEAN 15          /* how far shared or opposed beliefs move one head's view of another house */
#define OPINION_KEPT_ON_SUCCESSION 0.5

/* The federation: leaving and coming back. */
#define LEAVE_OPINION (-20)       /* every member's opinion of a house that leaves */
#define REJOIN_AFTER 730          /* days out, at peace with every member, before asking back (two years) */
#define ANSWERED_OPINION 15       /* the attacked member's opinion of one that joins its war */
#define CALL_AGGRESSION 30        /* a member's vote on a call to arms leans with its aggression times this */
#define CALL_BIAS (-10)

/* --- Armies and war (src/data/war.ts) ---------------------------------------------------------- */

#define TROOP_CREDITS 30
#define TROOP_UPKEEP 3
#define DRONE_CREDITS 60
#define DRONE_PARTS 2
#define DRONE_UPKEEP 2
#define RECRUIT_DAYS 30           /* a barracks trains a soldier this long */
#define DRONE_DAYS 45             /* and builds a drone this long */
#define DRONE_STRENGTH 1.5
#define GUN_CREDITS 90            /* artillery: a gun built at a barracks... */
#define GUN_ALLOY 4
#define GUN_DAYS 60
#define GUN_UPKEEP 3
#define GUN_STRENGTH 1.6          /* ...strikes hard... */
#define GUN_DEFENCE 0.5           /* ...holds a hex poorly... */
#define GUN_RANGE 2               /* ...and fires from this far without being struck back */
#define AI_GUN_SHARE 4            /* a computer house at war keeps a gun for every this many soldiers */
#define COMMAND_PER_WAR 0.05      /* a unit's strength per point of its commander's war skill */
#define DEFENCE 1.25              /* a unit defending its own building */
#define HALL_DEFENCE 1.5          /* ...its house's seat or a hall */
#define FORTIFY_DAYS 5            /* days a unit stands still before it has dug in... */
#define FORTIFY_DEFENCE 1.25      /* ...and how much that helps it hold its hex */
#define ODDS_RUNS 200             /* battles imagined to give an attack's odds */
#define WAR_LUCK 0.25             /* each day's blows are scaled by up to this much either way */
#define COMMANDER_DEATH 0.4       /* a commander's risk of falling when an enemy kills their unit */
#define AI_COMMANDERS 3           /* a computer house at war gives this many units a commander from its family */

/* Units on the map: one soldier or drone each, one to a hex. */
#define UNIT_MAX 320
#define UNIT_HP 100
#define BARRACKS_QUEUE 5          /* soldiers and drones waiting at one barracks */
#define TRAIN_MAX 64
#define UNIT_SIGHT 2
#define MOVE_ROAD 2               /* half-days to step along a road (terrain costs are in TERRAIN) */
#define MOVE_RAIL 1
#define MOVE_WAIT 3               /* days a unit waits behind a friend before it finds another way */
#define BATTLE_DAMAGE 12          /* hit points a day each side deals at even odds */
#define WOUNDED_STRENGTH 0.5      /* a unit's strength near death, against 1 unhurt */
#define UNIT_HEAL_HOME 4          /* hit points a day out of battle, on its own land */
#define UNIT_HEAL_AWAY 1
#define OCCUPY_DAYS 20            /* days a unit stands on an enemy building to occupy it, or on its own to free it */
#define OCCUPY_DAYS_SEAT 60       /* ...a hall or the house's seat */
#define OCCUPY_HELPERS 2          /* friendly units beside it speed the occupying, up to this many */
#define NO_CLAIM_INFLUENCE 20     /* declaring war without a claim, under the open law */
#define NO_CLAIM_OPINION (-10)
#define WAR_OPINION (-50)         /* opinion of the house that declares war on you */
#define PEACE_OPINION 10
#define TRUCE_DAYS 730            /* two years */
#define SCORE_KILL 4              /* a unit of the other side killed */
#define SCORE_OCCUPY 12           /* a holding occupied; freed, it counts back */
#define SCORE_OCCUPY_SEAT 30      /* ...a hall or the house's seat */
#define CEDE_SCORE 20             /* a house losing by this much cedes the holdings you occupy */
#define RAZE_DAYS 10              /* days a unit works to raze a holding its side occupies */
#define SCORE_RAZE 6
#define RAZE_OPINION (-15)        /* what the owner thinks of the house that razed its holding */
#define RAZE_OPINION_ALL (-3)     /* ...and every other house */
#define AI_RAZE_TEMPER 0.6        /* a computer house razes what it occupies when its head is at least this warlike */
#define WAR_MOOD (-2)             /* colonist mood each season you are at war */
#define WAR_DEMAND 0.3            /* wartime demand for alloy and parts, as a share of market volume */
#define WHITE_PEACE_SCORE (-10)
#define WHITE_PEACE_AFTER 548     /* days of war: eighteen months */
#define TRIBUTE_SCORE 40
#define TRIBUTE_SHARE 0.25
#define OFFER_SCORE 50            /* a house losing this badly offers terms; winning this well, demands them */
#define DEMAND_SCORE (-50)
#define DEMAND_TRIBUTE 300
#define LOOT_SHARE 0.15           /* of the owner's treasury, when a holding is occupied; its hall */
#define HALL_LOOT_SHARE 0.3

/* How the computer's houses make war. */
#define AI_DECLARE_CHANCE 0.08    /* a season, at aggression 1 with one reason */
#define AI_WAR_STRENGTH 1.6       /* its army against the target's, before it dares */
#define AI_WAR_MIN_TROOPS 6
#define AI_WAR_REACH 4            /* the target's land within this many hexes of its own */
#define AI_HATRED (-40)           /* hatred enough to be a reason on its own */
#define AI_MARCH_AT 0.9           /* marches on a holding when its army is this share of the units guarding it */
#define AI_UNIT_DAYS 3            /* its units get new orders this often */
#define AI_HOME_GUARD 0.3         /* share of its units kept home at war */
#define AI_TROOP_FOOD_STOCK 15    /* food a computer house keeps, beyond a quarter of its soldiers' rations, before it raises more */
#define AI_TROOP_FOOD_LOW 5       /* ...and below which, at peace, it sends a quarter of them back to work */
#define AI_RETREAT_HP 35          /* a unit this hurt goes home to heal */
#define AI_GUARD_REACH 2          /* enemy units this near its buildings are driven off */
#define AI_PEACE_AFTER 1095       /* days (three years): wars between other factions end in white peace after this, if no one is winning */
#define AI_AT_WAR_TROOPS 1.5
/* Rival troops. */
#define RIVAL_KEEP_COLONISTS 8    /* kept at work, whatever troops it wants */
#define RIVAL_WORK_SHARE 0.6
#define RIVAL_START_TROOPS 8
#define RIVAL_TROOPS_PER_AGGRESSION 12
#define RIVAL_LANDED_TROOP_SHARE 0.5
#define RIVAL_FULL_TROOPS_AT 12   /* buildings before it wants its full troops */
#define RIVAL_TROOP_UPKEEP 2
#define RIVAL_RECRUIT_ABOVE 600
#define RIVAL_BARRACKS_ABOVE 300   /* credits past its reserve before it builds a barracks */

/* Diplomacy between houses. */
#define GIFT_PER_10 1              /* opinion per 10 credits given */
#define GIFT_CAP 30
#define GIFT_SMALL 100
#define GIFT_LARGE 300
#define TRADE_DAYS 1460            /* four years */
#define TRADE_INCOME 12            /* to each house, a season */
#define AI_MAX_TRADE 2             /* trade partners a computer house keeps; merchants one more */
#define TRADE_WANT 10              /* opinion a computer house needs to want trade */
#define LENT_WORKERS 4
#define LENT_DAYS 730              /* two years */
#define OFFER_WAIT_DAYS 90         /* between your offers to one house */
#define SCHEME_WAIT_DAYS 90        /* between your plots against one house */
#define WORKER_PAY 6               /* a season, for each lent worker */
#define PACT_OPINION 1             /* warmth a season of an alliance or protection */
#define PROTECTION_TRIBUTE 25
#define PROTECTOR_STRENGTH 1.5     /* times the protected's strength */
#define WEDDING_OPINION 20
#define KIN_OPINION 1
#define KIN_WAR 0.5                /* kin go to war with each other this much less readily */
#define DEAL_OPINION 3             /* both sides warm on any agreement */
#define BETRAYAL_OPINION (-40)
#define BETRAYAL_OTHERS (-10)
#define REFUSED_CALL (-25)
#define CANCEL_PACT_OPINION (-15)
/* How houses weigh offers, added to their opinion of the one asking. */
#define ANSWER_TRADE 10
#define ANSWER_MERCHANTS 15
#define ANSWER_ALLIANCE (-35)
#define ANSWER_SHARED_FOE 25
#define ANSWER_PROTECT_ASK (-10)
#define ANSWER_PROTECT_THREAT 30
#define ANSWER_PROTECT_OFFER 15
#define ANSWER_WORKERS_NEEDED 30
#define ANSWER_WORKERS_NOT_NEEDED (-40)
#define ANSWER_WORKERS_SPARE 20
#define ANSWER_MARRIAGE 5
/* The computer's offers. */
#define AI_DEAL_CHANCE 0.25
#define AI_DEAL_TO_PLAYER 0.4
#define AI_MAX_ALLIANCES 2
#define AI_ALLIANCE_OPINION 35
#define AI_THREATENED 2            /* asks for protection when the worst foe fields this times its strength */
#define AI_GIFT_ABOVE 1500
#define HOUSE_MATCH_CHANCE 0.4     /* of rival matches made with a friendly house's family */
#define HOSTILE_AT (-30)           /* opinion that makes a house a foe */

/* The court: family and colony notables set to work for a house. */
#define COURT_MAX 24               /* posts held at one court */
#define SEEKERS 6                  /* notables looking for a place at any time */
#define SEEKER_DAYS 730            /* looking for a place before one gives up: two years */
#define SEEKER_AGE_MIN 22
#define SEEKER_AGE_MAX 55
#define SEEKER_FOCUS 6             /* points added to a notable's one strong skill */
#define WAGE_BASE 4                /* a notable's wage a season, plus this per point of their best skill: */
#define WAGE_PER_SKILL 1.5
#define HEAD_SHARE (1.0 / 3)       /* with a minister, an area runs on the minister's skill plus this share of the head's */
#define DIRECTOR_PER_INDUSTRY 0.02 /* share of a building's output added per point of its director's industry; and one crew saved */
#define GOVERNOR_INFLUENCE_PER 5   /* a governor: influence a season per this much diplomacy, at least one */
#define ENVOY_OPINION 1            /* an envoy: opinion a season, plus one per ENVOY_PER diplomacy, up to ENVOY_CAP */
#define ENVOY_PER 7
#define ENVOY_CAP 60
#define ENVOY_ANSWER 15            /* an envoy speaks for you when you put an offer */
#define SPY_SCHEME_PER_INTRIGUE 1  /* a spy: scheme odds per point of intrigue */
#define SPY_CAUGHT 0.08            /* chance a season of being caught, less per point of intrigue, more against a cunning house */
#define SPY_CAUGHT_PER_INTRIGUE 0.004
#define SPY_CAUGHT_CUNNING 0.08
#define SPY_CAUGHT_MIN 0.02
#define COUNTER_CAUGHT 0.004       /* the target's minister of intelligence, per point of intrigue */
#define COUNTER_SCHEME 1
#define SPY_CAUGHT_OPINION (-25)
#define WAR_PER_POINT 0.01         /* army strength per point of a minister of war's skill */
#define LOYALTY_BASE 58
#define LOYALTY_START 60
#define LOYALTY_DRIFT 0.25
#define LOYALTY_PER_DIPLOMACY 2    /* the head's manner, per point of diplomacy over 5 */
#define LOYALTY_UNPAID (-15)
#define QUIT_BELOW 25
#define QUIT_CHANCE 0.15
#define RAISE_BELOW 55             /* the ambitious and greedy ask for more, now and then, when loyalty is lowish */
#define RAISE_CHANCE 0.06
#define RAISE_SHARE 0.5
#define RAISE_LOYALTY 20
#define REFUSE_LOYALTY (-15)
#define AI_HIRE_MARGIN 900         /* credits a computer house keeps beyond what it spends on a court */
#define AI_WAGE_SEASONS 12         /* seasons of wages it keeps in hand before hiring */
#define AI_FIRE_SEASONS 3          /* and below which it lets notables go */
#define AI_MINISTERS_MIN 1
#define AI_MINISTERS_MAX 4
#define AI_MINISTER_GAIN 3
#define LURE_BELOW 40              /* courtiers this disloyal can be lured away */
#define LURE_WAGE 1.3
#define LURE_CHANCE 0.1

/* Schemes against other houses: odds from the head's skill, less against a cunning or paranoid head. */
#define SCHEME_PER_SKILL 2           /* percent success per point of the head's skill */
#define SCHEME_DISCOVERY_PER_SKILL 1 /* percent less chance of being found out per point */
#define SCHEME_DISCOVERY_ON_FAILURE 20
#define SCHEME_PARANOID_TARGET 15
#define SCHEME_CUNNING_TARGET 15     /* percent less success at a cunning of 1 */
#define SCHEME_MIN_CHANCE 5
#define SCHEME_MAX_CHANCE 95
#define RUMOUR_DAYS 365            /* a scandal lasts a year */
#define SABOTAGE_WEALTH 400
#define SABOTAGE_TROOPS 25           /* percent of their troops */
#define SCHEME_GIFT_OPINION 10
#define PROOF_OPINION 3              /* other houses, when you prove a house wronged you */

/* The Vael: native clans in the Weave's forests (src/data/clans.ts). */
#define CLAN_MAX 4
#define CLAN_COUNT_MIN 2             /* villages per map, at most CLAN_MAX */
#define CLAN_CLEAR_OF_SEATS 5        /* hexes from any house's seat */
#define CLAN_APART 4
#define CLAN_FOREST_AROUND 3         /* forest neighbours a village needs */
#define CLAN_PEOPLE_MIN 10
#define CLAN_PEOPLE_MAX 18
#define CLAN_PER_NEAR_BUILDING 1     /* opinion lost a season for each building near the village */
#define CLAN_NEAR_RADIUS 2
#define CLAN_GIFT_COST 50
#define CLAN_GIFT_OPINION 12
#define CLAN_TRADE_MIN 0             /* they trade only at this opinion or better */
#define CLAN_TRADE_BIOMASS 4
#define CLAN_TRADE_MEDICINE 1
#define CLAN_TRADE_PRICE_SHARE 0.6
#define CLAN_TRADE_OPINION 1
#define CLAN_HIRE_MIN 20
#define CLAN_HIRE_SHARE 0.25
#define CLAN_WAGE 5                  /* credits a season for each hired Vael, who need no food or housing */
#define CLAN_ALLY_MIN 50
#define CLAN_ALLY_KEEP 25
#define CLAN_ALLY_STRENGTH 0.3       /* troops an ally brings, per person of the clan */
#define CLAN_PROTECT_OPINION 15
#define CLAN_PROTECT_GROWTH 0.5      /* opinion a season while protected */
#define CLAN_UNPROTECT_OPINION 20
#define CLAN_DISPLACE_TROOPS 6
#define CLAN_DISPLACE_OTHERS 30      /* every other clan's opinion of a house that drives one out */
#define CLAN_LOOT_BIOMASS 20
#define CLAN_LOOT_MEDICINE 6
#define CLAN_HOSTILE_AT (-40)
#define CLAN_FRIENDLY_AT 30
#define CLAN_WARRIOR_SHARE 0.3
#define CLAN_RAID_REACH 6
#define CLAN_DISPLACE_REACH 3     /* your units within this of a village can drive the clan out */
#define CLAN_RAID_CHANCE 0.2         /* times the way's raid */
#define CLAN_RAID_HATRED 0.25        /* more against a house it hates, times its aggression */
#define CLAN_RAID_TAKE 15
#define CLAN_RAID_REPEL 1.2          /* a home guard this many times its warriors drives a raid off */
#define CLAN_RAID_ANGER (-20)        /* the raided house's opinion of the clan */
#define CLAN_TRADE_PARTNERS 2
#define CLAN_RETALIATE_STRENGTH 1.5
#define CLAN_RETALIATE_AGGRESSION 0.3
#define CLAN_RETALIATE_HATRED (-40)
#define CLAN_GROW_EVERY 6
#define CLAN_RAID_WAIT 90          /* days between a clan's raids */
#define CLAN_GIFT_WAIT 90          /* days between your gifts to a clan */
#define CLAN_PEOPLE_CAP 30
#define CLAN_MATCH_CHANCE 0.08

#define CLAN_WEAVE_SHARE 0.04        /* a season's opinion of a house, per point of the Weave's regard for it */
#define CLAN_CLEAR_NEAR 10           /* opinion lost when a house clears forest near the village... */
#define CLAN_CLEAR_ANYWHERE 2        /* ...or anywhere (your clearing only: the clans hear of it) */
#define CLAN_ALLY_WEAVE 0.2          /* the Weave's regard a season, for each clan allied to you */
#define CLAN_PROTECT_WEAVE 0.1       /* ...and for each village you protect */
#define CLAN_DISPLACE_WEAVE 20
#define CLAN_SPORES_PER_HIRED 1      /* hired Vael take the forest jobs: exposure they spare your colony */

/* The Weave: the planet's single living mind (src/data/weave.ts). It regards
 * every house apart, from -100 to 100. */
#define WEAVE_CALM 0.8               /* regard a season when left alone... */
#define WEAVE_CALM_CAP 40            /* ...up to this, or 100 under a pact */
#define WEAVE_HARM_PER_POLLUTION 0.15
#define WEAVE_HARM_PER_NEIGHBOUR 0.25 /* per building at its forest's edge */
#define WEAVE_MAX_POLLUTION_HARM 2
#define WEAVE_MAX_EDGE_HARM 1.5
#define WEAVE_DESPERATE_HEALTH 30    /* below this share of its forest left, it lashes out */
#define WEAVE_DESPERATE_HARM 0.5
#define WEAVE_CLEAR_COST 40
#define WEAVE_CLEAR_HARM 8
#define WEAVE_BURN_COST 5
#define WEAVE_BURN_HARM 15
#define WEAVE_BURN_POLLUTION 3
#define WEAVE_CLEAR_DAYS 20          /* felling a forest hex by hand */
#define WEAVE_BURN_DAYS 3
#define WEAVE_HARVEST_MIN (-20)      /* harvesters stop below this regard */
#define WEAVE_SPREAD_HEALTH 40
#define WEAVE_SPREAD_CHANCE 0.006
#define WEAVE_SPREAD_MAX 1
#define WEAVE_HOSTILE_AT (-25)
#define WEAVE_DANGEROUS_AT (-50)
#define WEAVE_FRIENDLY_AT 25

/* Spores (src/data/weave.ts SPORES). */
#define SPORES_PER_EDGE_CREW 0.5
#define SPORES_PER_HARVESTER_CREW 1.5
#define SPORES_DECAY 1
#define SPORES_MASK_SHARE 0.2
#define SPORES_MASK_COST 0.5         /* credits a season per colonist */
#define SPORES_FAMILY_SHARE 0.6
#define SPORES_FAMILY_MASK_COST 10
#define SPORES_DREAMS_AT 25
#define SPORES_WHISPERS_AT 50
#define SPORES_TOUCHED_AT 75
#define SPORES_TOUCH_CHANCE 0.35
#define SPORES_TOUCHED_SHARE_MAX 0.34
#define SPORES_REGARD_PER_TOUCHED 0.1
#define SPORES_MOOD_PER_TOUCHED 0.2
#define SPORES_STORM_EXPOSURE 12
#define SPORES_PERSON_TOUCHED_AT 100
#define SPORES_COMMUNE_EVERY 365   /* days between communions */
#define SPORES_PACT_DAYS 730       /* the pact of the green: two years */
#define SPORES_PACT_GAIN 15
#define SPORES_PACT_BREAK 30
#define SPORES_OFFERING_BIOMASS 10
#define SPORES_OFFERING_GAIN 8
#define SPORES_GIFTS_MIN 10
#define SPORES_GIFTS_COST 5
#define SPORES_MOVE_GAIN 12

/* The Weave's own turn, once a year (src/data/weave.ts WEAVE_AI). */
#define WEAVE_BIOMASS_PER_FOREST 0.25
#define WEAVE_BIOMASS_PER_DIGESTER 6
#define WEAVE_SPORES_BASE 1
#define WEAVE_SPORES_PER_TOWER 2
#define WEAVE_SPORES_PER_CLAN 1
#define WEAVE_SPORES_CAP 40
#define WEAVE_RESERVE 20
#define WEAVE_GROW_COST 20
#define WEAVE_GROW_MAX 1
#define WEAVE_ORGANS_BASE 2
#define WEAVE_ORGANS_EVERY 2         /* years */
#define WEAVE_ORGANS_MAX 10
#define WEAVE_TOWER_RADIUS 3
#define WEAVE_TOWERS_PER_HOUSE 3
#define WEAVE_TOWER_EXPOSURE 0.5
#define WEAVE_TOWER_TOUCHED 3
#define WEAVE_TOUCHED_DECAY 2
#define WEAVE_TOUCHED_GENTLE 50
#define WEAVE_REGARD_PER_TOUCHED 0.03
#define WEAVE_SECOND_OVERGROW 300
#define WEAVE_SECOND_STORM 20
#define WEAVE_OVERGROW_AT (-50)
#define WEAVE_OVERGROW_COST 30
#define WEAVE_OVERGROW_BASE 3
#define WEAVE_DEN_STRENGTH 6
#define WEAVE_DEN_RADIUS 2
#define WEAVE_HOLDING_DEFENCE 0.25
#define WEAVE_MIN_DEFENCE 2
#define WEAVE_OVERGROW_WEALTH 100
#define WEAVE_STORM_AT (-25)
#define WEAVE_STORM_COST 6
#define WEAVE_STORM_WEALTH 150
#define WEAVE_STORM_TROOPS 0.15
#define WEAVE_WHISPER_AT 25
#define WEAVE_WHISPER_COST 4
#define WEAVE_WHISPER_GIFT 40
#define WEAVE_WHISPER_TOUCHED 5
#define WEAVE_WHISPER_EXPOSURE 3
#define WEAVE_PACT_AT 50
#define WEAVE_PACT_COST 10
#define WEAVE_PACT_DAYS 1460
#define WEAVE_PACT_GIFT 60
#define WEAVE_STEWARD_START 10
#define WEAVE_CLEAR_CHANCE 0.03      /* a season, for a house short of land or at war with the forest... */
#define WEAVE_CLEAR_PER_AGGRESSION 0.08 /* ...plus its head's aggression times this */
#define WEAVE_AI_CLEAR_COST 60
#define WEAVE_CLEAR_ABOVE 300
#define WEAVE_DEN_LOSSES 2
#define WEAVE_BATTLE_HARM 0.25       /* regard each house loses for each blow struck a day on a forest hex */
#define WEAVE_CREATURES_AT (-5)      /* below this regard its creatures hunt a house's units near its dens */
#define WEAVE_LINGER_DAYS 5          /* days a unit may stand near a den before they come */
#define WEAVE_CREATURE_CHANCE 0.35   /* a day, once they do */
#define WEAVE_CREATURE_DAMAGE 14     /* hit points a strike takes, give or take the luck of battle */
#define WEAVE_OFFERING_COST 100
#define WEAVE_OFFERING_ABOVE 400
#define WEAVE_OFFERING_GAIN 10
#define WEAVE_OFFERING_AGGRESSION 0.35
#define WEAVE_CALL_EVERY 365        /* days */

/* --- The undying (src/data/undying.ts) --- */
#define ROBOT_CREDITS 1200
#define ROBOT_LICENSED_FACTOR 1.5
#define ROBOT_PARTS 12
#define ROBOT_PARTS_PER_SEASON 1
#define ROBOT_WEAR 1          /* a season, fed */
#define ROBOT_WEAR_UNFED 8    /* a season, without parts */
#define ROBOT_FAIL_AT 100
#define ROBOT_IMPATIENT_AGE 30 /* heirs this old grow impatient with an undying head */
#define ROBOT_PATIENCE_COST 150
#define ROBOT_REFUSE_INFLUENCE 5
#define ROBOT_REFUSE_OPINION 4
#define ROBOT_RESTORE_COST 80
#define ROBOT_RESTORE_WEAR 15
#define ROBOT_SUITOR_AGE 28    /* the undying court the young */
#define ROBOT_MATCH_AGE 50     /* past this, only the undying find matches */

/* --- The mystery (src/data/mystery.ts) --- */
#define MYSTERY_DREAMS_BY 1825    /* day: chapter 1 begins by the start of year 6 at the latest */
#define MYSTERY_VOICE_AFTER 365   /* days after the dreams */
#define MYSTERY_VOICE_TOUCHED 3   /* Touched colonists, or a communion */
#define MYSTERY_HEART_DAY 3650    /* the heart is found from year 11 */
#define MYSTERY_HEART_AFTER 730   /* days after the voice */
#define MYSTERY_ATONEMENT_AT 60   /* memory of harm: partnership below, atonement below the reckoning */
#define MYSTERY_RECKONING_AT 150
#define MYSTERY_RECKONING_HARM 0.5
#define MYSTERY_CHOICE_AFTER 730  /* days after the heart */
#define MYSTERY_ASK_AGAIN 365     /* days */
#define MYSTERY_COVENANT_REGARD 40
#define MYSTERY_COVENANT_REGARD_RECKONING 60
#define MYSTERY_COVENANT_FLOOR 60
#define MYSTERY_FIRE_TROOPS 12
#define MYSTERY_FIRE_CREDITS 400
#define MYSTERY_FIRE_MEMORY 200
#define MYSTERY_FIRE_CLANS 50
#define MYSTERY_FIRE_STEWARDS 30
#define MYSTERY_WITHER 2          /* forest hexes a season after the last fire */
#define MYSTERY_DREAM_SPORES 50
#define MYSTERY_DREAM_REGARD 40
#define MYSTERY_DREAM_OPINION 20

/* --- Contracts (src/data/contracts.ts) --------------------------------------------------------- */

#define CONTRACT_OFFER_CHANCE 0.3     /* a season, while fewer than CONTRACT_OFFERS are open */
#define CONTRACT_OFFER_PER_DIPLOMACY 0.02
#define CONTRACT_FIRST_DAY 273        /* no offers before 1 October of the first year, so the first months stay simple */
#define CONTRACT_OFFER_DAYS 182       /* an offer stays open half a year */
#define CONTRACT_SUPPLY_SHARE 0.7     /* offers where you supply; the rest, you buy */
#define CONTRACT_SUPPLY_LOW 1.05      /* fixed price as a share of the market price when offered */
#define CONTRACT_SUPPLY_HIGH 1.3
#define CONTRACT_PURCHASE_LOW 0.75
#define CONTRACT_PURCHASE_HIGH 0.95
#define CONTRACT_SHORT_PENALTY 0.5    /* per unit short, as a share of the price */
#define CONTRACT_CANCEL_SEASONS 2     /* cancelling costs this many seasons of its value */
#define CONTRACT_OPINION_KEPT 1
#define CONTRACT_OPINION_SHORT (-5)
#define CONTRACT_OPINION_COMPLETED 5
#define CONTRACT_OPINION_CANCELLED (-15)

/* --- Playing the Weave (src/data/weavePlay.ts): one turn is a year ----------------- */
#define WP_YEARS 40
/* The Weave held this land before the newcomers came: forest over more of the plains. */
#define WP_FOREST_THRESHOLD 0.52
#define WP_START_BIOMASS 120
#define WP_START_SPORES 6
/* Income each year. */
#define WP_BIOMASS_PER_FOREST 1.0
#define WP_BIOMASS_PER_LOBE 0.5
#define WP_BIOMASS_PER_DIGESTER 6
#define WP_SPORES_BASE 1
#define WP_SPORES_PER_TOWER 2
#define WP_SPORES_PER_CLAN 1
#define WP_SPORES_PER_ABSORBED 2
#define WP_SPORES_CAP 60
/* Growing into open plains beside the forest. */
#define WP_GROW_COST 20
/* Spore towers make the newcomers Touched, and frighten them. */
#define WP_TOWER_RADIUS 3
#define WP_TOWER_TOUCHED 3
#define WP_TOWERS_PER_HOUSE 3
#define WP_TOWER_FEAR 2
#define WP_EDGE_TOUCHED 1
#define WP_TOUCHED_DECAY 2
/* Technocrats wear filters. */
#define WP_FILTER_SHARE 0.5
#define WP_ABSORBED_AT 100
/* Overgrowing: creatures from dens nearby against the house's troops. */
#define WP_OVERGROW_COST 30
#define WP_OVERGROW_BASE 3
#define WP_DEN_STRENGTH 6
#define WP_DEN_RADIUS 2
#define WP_HOLDING_DEFENCE 0.25
#define WP_HALL_DEFENCE 1.0
#define WP_MIN_DEFENCE 2
#define WP_OVERGROW_WEALTH 100
#define WP_OVERGROW_FEAR 20
#define WP_REPELLED_FEAR 5
#define WP_REPELLED_TRUST (-5)
/* Spore storms, dreams and pacts. */
#define WP_STORM_COST 6
#define WP_STORM_WEALTH 150
#define WP_STORM_TROOPS 0.15
#define WP_STORM_FEAR 15
#define WP_STORM_TOUCHED 10
#define WP_STORM_TRUST (-10)
#define WP_WHISPER_COST 4
#define WP_WHISPER_TRUST 12
#define WP_WHISPER_TOUCHED 3
#define WP_PACT_COST 10
#define WP_PACT_TRUST 60
/* The heart: its own guard, dens near it and the clans. */
#define WP_HEART_DEFENCE 8
#define WP_HEART_PER_CLAN 2
/* Lobes cut off from the heart may break away. */
#define WP_LOBE_BREAK_SIZE 3
#define WP_LOBE_BREAK_CHANCE 0.25
/* The newcomers: out of land, a house that doesn't fear or trust the Weave cuts into the forest. */
#define WP_EXPAND_CHANCE 0.55
#define WP_CLEAR_COST 60
#define WP_CLEAR_TRUST 40      /* trusting houses don't cut */
#define WP_BURN_TRUST 20       /* militarists burn below this trust */
#define WP_BURN_FEAR 60        /* any house this frightened burns, if it distrusts */
#define WP_FLEE_FEAR 60
#define WP_POLLUTION_CHANCE 0.12
#define WP_DEN_LOSSES 2
#define WP_MARCH_FEAR 50
#define WP_MARCH_FROM_YEAR 8
#define WP_MILITARIST_TRUST 10
#define WP_MARCH_TROOPS 15
#define WP_MARCH_CHANCE 0.5
#define WP_MARCH_FAIL_FEAR 20
#define WP_FEAR_DECAY 5
#define WP_TRUST_DRIFT 3
/* Lost when the forest is this small a share of where it began. */
#define WP_LOSE_FOREST_SHARE 0.1

#endif
