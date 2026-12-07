#ifndef INH_CHECK_H
#define INH_CHECK_H

#include <stdio.h>

/* No framework: each check prints on failure, and the run fails if any did. */
extern int failures;
extern int checks;
#define CHECK(cond, ...)                                              \
    do {                                                              \
        checks++;                                                     \
        if (!(cond)) {                                                \
            failures++;                                               \
            fprintf(stderr, "%s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                             \
            fputc('\n', stderr);                                      \
        }                                                             \
    } while (0)

#endif
