// Throughput of each queue between two threads, one line each: name,
// value, unit. scripts/bench.sh repeats this and summarises.
//
// The whole run is timed, not single messages, so clock resolution (about 42 ns
// on Apple silicon) doesn't matter.

#include <cstdio>
#include <cstdlib>

#include "experiments/basic_queue.hpp"
#include "experiments/cached_queue.hpp"
#include "mutex_queue.hpp"
#include "spsc_queue.hpp"
#include "tests/transfer.hpp"

template <typename Queue>
void measure(const char* name) {
    constexpr std::uint64_t kMessages = 10'000'000;
    const TransferResult result = transfer<Queue>(kMessages);
    if (!result.ok()) {
        std::fprintf(stderr, "%s lost or damaged messages\n", name);
        std::exit(EXIT_FAILURE);
    }
    std::printf("%s %.2f million/s\n", name, kMessages / result.seconds / 1e6);
}

int main() {
    measure<MutexQueue<Message, 1024>>("mutex");
    measure<BasicQueue<Message, 1024>>("basic");
    measure<CachedQueue<Message, 1024>>("cached");
    measure<SpscQueue<Message, 1024>>("final");
}
