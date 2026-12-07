#ifndef INH_UTIL_H
#define INH_UTIL_H

#include <math.h>

/* Rounds as JavaScript's Math.round does (halves toward +infinity), so
 * numbers come out as in the TypeScript game. */
static inline double js_round(double x) { return floor(x + 0.5); }

static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }

#endif
