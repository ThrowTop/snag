#pragma once

#include <cstdio>

inline int failures = 0;

#define CHECK(condition)                                                     \
    do {                                                                     \
        if (!(condition)) {                                                  \
            std::printf("%s:%d: %s\n", __FILE_NAME__, __LINE__, #condition); \
            ++failures;                                                      \
        }                                                                    \
    } while (false)

void testDraw();
void testOutput();
void testRead();
void testSettings();
void testUi();
