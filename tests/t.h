/* t.h - minimal unit-test helpers. Each test file is its own program: it
 * returns 0 if every CHECK passed, 1 otherwise, and prints what failed. */
#ifndef TV_TEST_H
#define TV_TEST_H

#include <stdio.h>

static int t_failures;
static int t_checks;

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        t_checks++;                                                                                                    \
        if (!(cond)) {                                                                                                 \
            t_failures++;                                                                                              \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                     \
        }                                                                                                              \
    } while (0)

#define T_DONE()                                                                                                       \
    do {                                                                                                               \
        printf("%d checks, %d failed\n", t_checks, t_failures);                                                        \
        return t_failures ? 1 : 0;                                                                                     \
    } while (0)

#endif
