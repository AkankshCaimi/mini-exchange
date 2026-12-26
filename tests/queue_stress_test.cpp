// Two threads, many messages: all must arrive whole, once, and in order.
// Usage: queue_stress_test [messages]   (default 100 million for the final queue)

#include <cinttypes>
#include <cstdio>
#include <cstdlib>

#include "experiments/basic_queue.hpp"
#include "experiments/cached_queue.hpp"
#include "mutex_queue.hpp"
#include "spsc_queue.hpp"
#include "tests/check.hpp"
#include "tests/transfer.hpp"

template <typename Queue>
void stress(const char* name, std::uint64_t count) {
    run(name, [&] {
        const TransferResult result = transfer<Queue>(count);
        std::printf("  %" PRIu64 " messages: %" PRIu64 " torn, %" PRIu64
                    " out of order, %" PRIu64 " left over\n",
                    count, result.torn, result.out_of_order, result.left_over);
        CHECK(result.ok());
    });
}

int main(int argc, char** argv) {
    const std::uint64_t full = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 100'000'000;
    if (full == 0) {
        std::fprintf(stderr, "usage: %s [messages]\n", argv[0]);
        return 2;
    }
    const std::uint64_t shorter = full < 10'000'000 ? full : 10'000'000;

    stress<SpscQueue<Message, 1024>>("lock-free, final", full);
    // Two slots keep the queue flipping between full and empty.
    stress<SpscQueue<Message, 2>>("lock-free, final, two slots", shorter);
    stress<CachedQueue<Message, 1024>>("lock-free, cached positions", shorter);
    stress<BasicQueue<Message, 1024>>("lock-free, basic", shorter);
    stress<MutexQueue<Message, 1024>>("mutex", shorter);
    return finish();
}
