// Every way of waiting must keep trying until it succeeds, and then stop.

#include "tests/check.hpp"
#include "wait.hpp"

template <int SpinsBeforeYield>
void test_wait(const char* name) {
    run(name, [] {
        for (int needed : {1, 2, 999, 1000, 1001, 2500}) {
            int attempts = 0;
            spin_until<SpinsBeforeYield>([&] { return ++attempts == needed; });
            CHECK(attempts == needed);
        }
    });
}

int main() {
    test_wait<0>("yield after every failed try");
    test_wait<kSpinsBeforeYield>("spin, then yield");
    test_wait<kNeverYield>("spin only");
    return finish();
}
