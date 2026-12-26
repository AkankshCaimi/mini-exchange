#pragma once

// The whole test framework: name a test, check things, get a non-zero exit
// code if anything failed. Unlike assert(), it also works in optimised builds.

#include <cstdio>
#include <cstdlib>

inline int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (false)

template <typename Test>
void run(const char* name, Test test) {
    const int before = failures;
    test();
    std::printf("%s %s\n", failures == before ? "ok  " : "FAIL", name);
}

inline int finish() { return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE; }
