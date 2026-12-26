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

void test_wait_with_other_program() {
    run("keeps waiting while the other program is alive", [] {
        int attempts = 0;
        CHECK(spin_while_alive([&] { return ++attempts == 5000; }, [] { return true; }));
        CHECK(attempts == 5000);
    });
    run("gives up once the other program has died", [] {
        CHECK(!spin_while_alive([] { return false; }, [] { return false; }));
    });
    run("takes a message sent just before the other program died", [] {
        bool sent = false;
        const auto dies_after_sending = [&] {
            sent = true;
            return false;
        };
        CHECK(spin_while_alive([&] { return sent; }, dies_after_sending));
    });
}

int main() {
    test_wait_with_other_program();
    test_wait<0>("yield after every failed try");
    test_wait<kSpinsBeforeYield>("spin, then yield");
    test_wait<kNeverYield>("spin only");
    return finish();
}
