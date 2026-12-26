// Single-threaded behaviour of every queue: order, full, empty, wrap-around.

#include "experiments/basic_queue.hpp"
#include "experiments/cached_queue.hpp"
#include "mutex_queue.hpp"
#include "spsc_queue.hpp"
#include "tests/check.hpp"

template <typename Queue>
void test_queue(const char* name) {
    std::printf("-- %s\n", name);

    run("a new queue is empty", [] {
        Queue queue;
        int out = -1;
        CHECK(!queue.try_pop(out));
        CHECK(out == -1);
    });

    run("messages come out in the order they went in", [] {
        Queue queue;
        CHECK(queue.try_push(1));
        CHECK(queue.try_push(2));
        int out = 0;
        CHECK(queue.try_pop(out) && out == 1);
        CHECK(queue.try_pop(out) && out == 2);
        CHECK(!queue.try_pop(out));
    });

    run("every slot is usable, and a full queue refuses more", [] {
        Queue queue;
        for (int i = 0; i < 4; ++i) CHECK(queue.try_push(i));
        CHECK(!queue.try_push(99));
        int out = -1;
        CHECK(queue.try_pop(out) && out == 0);
        CHECK(queue.try_push(4));
        CHECK(!queue.try_push(99));
        for (int i = 1; i <= 4; ++i) CHECK(queue.try_pop(out) && out == i);
        CHECK(!queue.try_pop(out));
    });

    run("order survives wrapping round many times", [] {
        Queue queue;
        int out = -1;
        for (int i = 0; i < 1000; ++i) {
            CHECK(queue.try_push(2 * i));
            CHECK(queue.try_push(2 * i + 1));
            CHECK(queue.try_pop(out) && out == 2 * i);
            CHECK(queue.try_pop(out) && out == 2 * i + 1);
        }
    });
}

int main() {
    test_queue<MutexQueue<int, 4>>("mutex");
    test_queue<BasicQueue<int, 4>>("lock-free, basic");
    test_queue<CachedQueue<int, 4>>("lock-free, cached positions");
    test_queue<SpscQueue<int, 4>>("lock-free, final");
    return finish();
}
