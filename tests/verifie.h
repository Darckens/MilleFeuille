#pragma once

#include <cstdio>

inline int rates = 0;

#define VERIFIE(condition)                                                                         \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            printf("ligne %d : %s\n", __LINE__, #condition);                                       \
            rates++;                                                                               \
        }                                                                                          \
    } while (0)

inline int bilan()
{
    if (rates)
        printf("%d vérifications ratées\n", rates);
    return rates != 0;
}
