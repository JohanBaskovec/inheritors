#include "people.h"

const SkillDef SKILLS[SKILL_COUNT] = {
    [SK_INDUSTRY] = {"Industry", "industry", "cheaper buildings and roads"},
    [SK_TRADE] = {"Trade", "trade", "better market prices"},
    [SK_DIPLOMACY] = {"Diplomacy", "diplomacy", "warmer houses"},
    [SK_WAR] = {"War", "war", "stronger armies"},
    [SK_SCIENCE] = {"Science", "science", "cheaper automation upgrades"},
    [SK_INTRIGUE] = {"Intrigue", "intrigue", "better schemes and spies"},
};

#define S(i, t, d, w, s, g) {[SK_INDUSTRY] = i, [SK_TRADE] = t, [SK_DIPLOMACY] = d, [SK_WAR] = w, [SK_SCIENCE] = s, [SK_INTRIGUE] = g}

const TraitDef TRAITS[TRAIT_COUNT] = {
    [TR_SHREWD] = {"Shrewd", "Reads people and prices.", S(0, 2, 1, 0, 0, 1), 0, 0, 0.15, TRAIT_NONE},
    [TR_AMBITIOUS] = {"Ambitious", "Wants more, always.", S(2, 0, 0, 1, 0, 0), -3, 0, 0.1, TR_CONTENT},
    [TR_CONTENT] = {"Content", "Happy with what the house has.", S(-1, 0, 0, 0, 0, 0), 3, 0, 0.1, TR_AMBITIOUS},
    [TR_GREEDY] = {"Greedy", "Counts every credit twice.", S(0, 3, -2, 0, 0, 0), 0, 0, 0.1, TR_GENEROUS},
    [TR_GENEROUS] = {"Generous", "Gives freely, is loved for it.", S(0, -1, 2, 0, 0, 0), 3, 0, 0.1, TR_GREEDY},
    [TR_BRILLIANT] = {"Brilliant", "A rare mind.", S(1, 0, 0, 0, 3, 0), 0, 0, 0.3, TRAIT_NONE},
    [TR_KIND] = {"Kind", "Cares for the colonists.", S(0, 0, 2, 0, 0, 0), 5, 0, 0.1, TR_RUTHLESS},
    [TR_RUTHLESS] = {"Ruthless", "Gets results, whatever the cost.", S(1, 0, 0, 2, 0, 0), -5, 0, 0.1, TR_KIND},
    [TR_PARANOID] = {"Paranoid", "Trusts no one.", S(0, 0, -2, 1, 0, 2), 0, 0, 0.1, TRAIT_NONE},
    [TR_CHARISMATIC] = {"Charismatic", "People listen.", S(0, 0, 3, 0, 0, 0), 2, 0, 0.25, TRAIT_NONE},
    [TR_CAUTIOUS] = {"Cautious", "Measures twice.", S(1, 0, 0, 0, 0, 0), 0, 0.8, 0.1, TRAIT_NONE},
    [TR_LAZY] = {"Lazy", "Tomorrow will do.", S(-2, 0, 0, 0, -1, 0), 0, 0, 0.1, TRAIT_NONE},
    [TR_ROBUST] = {"Robust", "Rarely ill.", S(0, 0, 0, 0, 0, 0), 0, 0.5, 0.35, TR_SICKLY},
    [TR_SICKLY] = {"Sickly", "Often ill.", S(0, 0, 0, 0, 0, 0), 0, 2, 0.3, TR_ROBUST},
    [TR_TOUCHED] = {"Touched", "Hears the Weave through the spores. Can speak with it, but is never quite alone.", S(0, 0, 1, 0, 1, 0), 0, 0,
                    0.15, TRAIT_NONE},
    [TR_RESENTFUL] = {"Resentful", "Was made to wait for what was theirs.", S(0, 0, -1, 0, 0, 0), -2, 0, 0, TRAIT_NONE},
    [TR_DIVERGED] = {"Diverged", "A mind that has drifted from the person it was copied from.", S(0, 0, -1, 0, 1, 0), 0, 0, 0, TRAIT_NONE},
};

const EducationDef EDUCATION[EDUCATION_COUNT] = {
    {"An engineer", "engineer", SK_INDUSTRY, TR_CAUTIOUS},   {"A merchant", "merchant", SK_TRADE, TR_SHREWD},
    {"A diplomat", "diplomat", SK_DIPLOMACY, TR_CHARISMATIC}, {"A soldier", "soldier", SK_WAR, TR_RUTHLESS},
    {"A scholar", "scholar", SK_SCIENCE, TR_BRILLIANT},       {"A spymaster", "spymaster", SK_INTRIGUE, TR_PARANOID},
};

const char *const NAMES[2][NAMES_PER_SEX] = {
    {"Mara", "Sela", "Ines", "Yara", "Noor", "Kaia", "Lena", "Amara", "Tove", "Ilse", "Rhea", "Suri", "Zofia", "Mina", "Elin",
     "Aiko", "Dara", "Freya", "Hana", "Juno", "Leila", "Nadia", "Oona", "Priya", "Runa", "Talia", "Vera", "Wren", "Ada", "Mei"},
    {"Tomas", "Ilan", "Ivo", "Kofi", "Aren", "Bram", "Cyrus", "Dmitri", "Emil", "Felix", "Goran", "Hugo", "Idris", "Jonas", "Kenji",
     "Luca", "Matteo", "Niko", "Omar", "Pavel", "Rafael", "Soren", "Teo", "Umar", "Viktor", "Yusuf", "Zane", "Anton", "Elias", "Ravi"},
};

const char *const HOUSE_NAMES[HOUSE_NAME_COUNT] = {
    "Varga",  "Okafor", "Lindqvist", "Sato",     "Demir", "Achebe", "Moreau",  "Kowalski", "Haddad", "Ferreira",
    "Novak",  "Ishikawa", "Mbeki",   "Rasmussen", "Castellanos", "Volkov", "Adeyemi", "Nakamura", "Petrov", "Halvorsen",
    "Marchetti", "Szabo", "Brennan", "Takeda",   "Kaur",  "Zielinski", "Duarte", "Abara",   "Lund",   "Mwangi",
    "Rios",   "Kessler", "Toivonen", "Okoro",    "Varela", "Hayashi", "Quist",  "Oyelaran", "Celik", "Aldana",
};

const int GENE_RANGES[GENE_COUNT] = {[GENE_SKIN] = 6, [GENE_HAIR] = 7, [GENE_STYLE] = 5, [GENE_FACE] = 4, [GENE_EYES] = 4};

#define OPP(x) (1u << (x))

const AgendaDef AGENDAS[AGENDA_COUNT] = {
    [AG_INDUSTRIALISTS] = {"Industrialists", "Wants free markets and free machines.", 0.3, 0.4, {PROD_ALLOY, PROD_PARTS}, 2, OPP(AG_STEWARDS), {{2, 0, -2}, {2, -1, -2}, {1, 0, 0}, {1, 0, 0}, {1, 0}}},
    [AG_STEWARDS] = {"Stewards", "Wants a careful colony: fewer machines, no wars of choice.", 0.12, 0.2, {PROD_FOOD, PROD_ALLOY}, 2,
                     OPP(AG_INDUSTRIALISTS) | OPP(AG_MILITARISTS), {{0, 1, 0}, {-1, 2, 1}, {0, 1, 0}, {0, 2, 1}, {2, -2}}},
    [AG_TECHNOCRATS] = {"Technocrats", "Wants machines and minds set free.", 0.2, 0.5, {PROD_ALLOY, PROD_PARTS}, 2, OPP(AG_TRADITIONALISTS), {{0, 1, 0}, {2, 0, -2}, {2, 0, -2}, {2, 0, -2}, {0, 0}}},
    [AG_MILITARISTS] = {"Militarists", "Wants a strong council treasury and the right to fight.", 0.6, 0.3, {PROD_ALLOY}, 1,
                        OPP(AG_MERCHANTS) | OPP(AG_STEWARDS), {{-1, 0, 1}, {0, 1, 0}, {0, 0, 1}, {0, 2, 0}, {-1, 2}}},
    [AG_MERCHANTS] = {"Merchants", "Wants low taxes, open trade and peace that keeps it flowing.", 0.17, 0.55, {PROD_FOOD, PROD_PARTS}, 2,
                      OPP(AG_MILITARISTS), {{2, -1, -2}, {1, 0, 0}, {1, 0, 0}, {0, 0, 0}, {1, -1}}},
    [AG_TRADITIONALISTS] = {"Traditionalists", "Wants the dead left dead and the living in charge.", 0.35, 0.3, {PROD_ALLOY, PROD_FOOD}, 2,
                            OPP(AG_TECHNOCRATS), {{0, 2, 0}, {0, 1, 0}, {-1, 0, 2}, {-2, 0, 2}, {0, 0}}},
};

const LawDef LAWS[LAW_COUNT] = {
    [LAW_TAX] = {"Trade tax", 3,
                 {{"No tax", "Market sales are untaxed."},
                  {"Tithe", "10% of market sales go to the council, which pays each house 6 credits a quarter per seat."},
                  {"Heavy levy", "20% of market sales go to the council, which pays each house 12 credits a quarter per seat."}}},
    [LAW_ROBOTICS] = {"Robotics", 3,
                      {{"Free", "Automation is unrestricted."},
                       {"Licensed", "Automation upgrades cost 50% more credits."},
                       {"Banned", "No automated buildings: they run as mechanized."}}},
    [LAW_AI] = {"Rights of AIs", 3,
                {{"Advisors", "Uploaded minds advise with half their skills."},
                 {"Restricted", "Uploaded minds advise with a quarter of their skills."},
                 {"Banned", "No uploads; uploaded minds fall silent."}}},
    [LAW_UNDYING] = {"Rights of the undying", 3,
                     {{"Full rights", "Robot-bodied ancestors may lead a house, command armies and marry."},
                      {"Limited", "The undying may not lead a house: a robot head hands power to the heir."},
                      {"None", "No new robot bodies; the undying may not lead a house or command armies."}}},
    [LAW_WAR] = {"Right of war", 2,
                 {{"Claims only", "A house may only declare war where it holds a claim."},
                  {"Open", "Any house may declare war, at a cost in influence and goodwill."}}},
};
const double LAW_TAX_RATE[LAW_OPTIONS] = {0, 0.1, 0.2};
const int LAW_DIVIDEND_PER_SEAT[LAW_OPTIONS] = {0, 6, 12};
const double LAW_UPGRADE_FACTOR[LAW_OPTIONS] = {1, 1.5, 1};
const double LAW_ADVISOR_SHARE[LAW_OPTIONS] = {0.5, 0.25, 0};

const TemperDef TEMPER = {
    .aggression = {[TR_RUTHLESS] = 0.2, [TR_AMBITIOUS] = 0.15, [TR_PARANOID] = 0.1, [TR_KIND] = -0.15, [TR_CONTENT] = -0.1, [TR_CAUTIOUS] = -0.1,
                   [TR_GENEROUS] = -0.05},
    .cunning = {[TR_SHREWD] = 0.1, [TR_PARANOID] = 0.1, [TR_GREEDY] = 0.05, [TR_AMBITIOUS] = 0.05, [TR_KIND] = -0.1, [TR_GENEROUS] = -0.05,
                [TR_CHARISMATIC] = 0.05},
    .per_war = 0.015,
    .per_intrigue = 0.025,
    .from_blood = 0.7,
    .from_other = 0.2,
};

/* Banner colours for rival houses: none close to your amber or the Weave's teal. */
const unsigned HOUSE_COLORS[HOUSE_COLOR_COUNT] = {0x3e9d6a, 0x5b82c9, 0xc95b63, 0x9b6bd1, 0xd08a3c, 0xc9c35b, 0xd16bb0, 0x7a8a99};
