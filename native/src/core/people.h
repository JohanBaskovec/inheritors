#ifndef INH_PEOPLE_H
#define INH_PEOPLE_H

/* The dynasty's content: skills, traits, names and teachers, as in the
 * TypeScript game's src/data/traits.ts, dynasty.ts and names.ts. */

#include <stdbool.h>
#include <stdint.h>

typedef enum { SK_INDUSTRY, SK_TRADE, SK_DIPLOMACY, SK_WAR, SK_SCIENCE, SK_INTRIGUE, SKILL_COUNT } SkillId;

typedef struct {
    const char *name;
    const char *lower;
    const char *effect;
} SkillDef;

extern const SkillDef SKILLS[SKILL_COUNT];

typedef enum {
    TR_SHREWD,
    TR_AMBITIOUS,
    TR_CONTENT,
    TR_GREEDY,
    TR_GENEROUS,
    TR_BRILLIANT,
    TR_KIND,
    TR_RUTHLESS,
    TR_PARANOID,
    TR_CHARISMATIC,
    TR_CAUTIOUS,
    TR_LAZY,
    TR_ROBUST,
    TR_SICKLY,
    /* Gained only through play. */
    TR_TOUCHED,
    TR_RESENTFUL,
    TR_DIVERGED,
    TRAIT_COUNT,
    TRAIT_RANDOM = TR_TOUCHED /* traits below this can be handed out at random */
} TraitId;

#define TRAIT_NONE (-1)

typedef struct {
    const char *name;
    const char *description;
    /* Added to whoever has it. */
    int skills[SKILL_COUNT];
    /* Colonist mood while this character heads the house. */
    int mood;
    /* Multiplies the yearly chance of death; 0 means 1. */
    double mortality;
    /* Chance a child inherits it from a parent who has it. */
    double inherit;
    int opposite;
} TraitDef;

extern const TraitDef TRAITS[TRAIT_COUNT];

/* Guardians a child can be taught by at 16. */
typedef struct {
    const char *label;
    const char *name;
    int skill;
    int trait;
} EducationDef;

#define EDUCATION_COUNT 6
extern const EducationDef EDUCATION[EDUCATION_COUNT];

#define NAMES_PER_SEX 30
extern const char *const NAMES[2][NAMES_PER_SEX];
#define HOUSE_NAME_COUNT 40
extern const char *const HOUSE_NAMES[HOUSE_NAME_COUNT];

/* --- Beliefs: what a character thinks the colony should be ---------------------------------- */

/* A line of production a house builds its colony around. */
enum { PROD_ALLOY, PROD_PARTS, PROD_FOOD, PROD_COUNT };

/* The colony's laws, voted on by the council; option 0 is in force when a campaign starts. */
typedef enum { LAW_TAX, LAW_ROBOTICS, LAW_AI, LAW_UNDYING, LAW_WAR, LAW_COUNT } LawId;
#define LAW_OPTIONS 3
enum { TAX_NONE, TAX_TITHE, TAX_LEVY };
enum { ROBOTICS_FREE, ROBOTICS_LICENSED, ROBOTICS_BANNED };
enum { AI_ADVISORS, AI_RESTRICTED, AI_BANNED };
enum { UNDYING_FULL, UNDYING_LIMITED, UNDYING_NONE };
enum { WAR_CLAIMS, WAR_OPEN };

typedef struct {
    const char *name;
    int option_count;
    struct {
        const char *name;
        const char *effect;
    } options[LAW_OPTIONS];
} LawDef;
extern const LawDef LAWS[LAW_COUNT];
/* What the options do, as numbers. */
extern const double LAW_TAX_RATE[LAW_OPTIONS];
extern const int LAW_DIVIDEND_PER_SEAT[LAW_OPTIONS];
extern const double LAW_UPGRADE_FACTOR[LAW_OPTIONS];
extern const double LAW_ADVISOR_SHARE[LAW_OPTIONS];

typedef enum { AG_INDUSTRIALISTS, AG_STEWARDS, AG_TECHNOCRATS, AG_MILITARISTS, AG_MERCHANTS, AG_TRADITIONALISTS, AGENDA_COUNT } AgendaId;

typedef struct {
    const char *name;
    const char *text;
    /* Only a lean: the head's traits and skills do most of the work. */
    double aggression, cunning;
    int focus[PROD_COUNT];
    int focus_count;
    /* Beliefs it can't stand, as a bit mask. */
    unsigned opposed;
    /* How much it likes each option of each law. */
    int8_t laws[LAW_COUNT][LAW_OPTIONS];
} AgendaDef;

extern const AgendaDef AGENDAS[AGENDA_COUNT];

/* A house's temper, from its head: the belief's lean, traits, and the war and intrigue skills. */
typedef struct {
    double aggression[TRAIT_COUNT], cunning[TRAIT_COUNT];
    double per_war, per_intrigue;
    /* Children take a parent's belief: the parent of the blood's, else the other's, else their own. */
    double from_blood, from_other;
} TemperDef;
extern const TemperDef TEMPER;

#define HOUSE_COLOR_COUNT 8
extern const unsigned HOUSE_COLORS[HOUSE_COLOR_COUNT];

/* Looks: how many of each gene there are. */
enum { GENE_SKIN, GENE_HAIR, GENE_STYLE, GENE_FACE, GENE_EYES, GENE_COUNT };
extern const int GENE_RANGES[GENE_COUNT];

#endif
