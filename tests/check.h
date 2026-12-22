#pragma once

#include <cstdio>

inline int failures = 0;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            printf("line %d: %s\n", __LINE__, #condition);                                         \
            failures++;                                                                            \
        }                                                                                          \
    } while (0)

inline int report()
{
    if (failures)
        printf("%d checks failed\n", failures);
    return failures != 0;
}
