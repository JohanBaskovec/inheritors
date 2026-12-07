#ifndef INH_RNG_H
#define INH_RNG_H

#include <stdint.h>

/* Small seeded PRNG (mulberry32). The same seed always gives the same sequence.
 * The state is a plain number so it can live inside the game state. */
typedef struct {
    uint32_t state;
} Rng;

Rng rng_make(uint32_t seed);
/* A number in [0, 1), advancing the generator. */
double rng_next(Rng *r);
/* An integer in [0, n). */
int rng_below(Rng *r, int n);

#endif
