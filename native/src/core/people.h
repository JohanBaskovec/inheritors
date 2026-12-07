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

/* Looks: how many of each gene there are. */
enum { GENE_SKIN, GENE_HAIR, GENE_STYLE, GENE_FACE, GENE_EYES, GENE_COUNT };
extern const int GENE_RANGES[GENE_COUNT];

#endif
