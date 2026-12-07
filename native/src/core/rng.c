#include "rng.h"

Rng rng_make(uint32_t seed) {
    Rng r = {seed};
    return r;
}

double rng_next(Rng *r) {
    uint32_t a = r->state + 0x6d2b79f5u;
    uint32_t t = a;
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    r->state = a;
    return (double)(t ^ (t >> 14)) / 4294967296.0;
}

int rng_below(Rng *r, int n) {
    return (int)(rng_next(r) * n);
}
