// What does each way of waiting cost? One thread sends a message, a second
// thread sends it back, and only then does the first send another. So each side
// spends most of its time waiting, unlike in queue_bench.
//
// Prints the typical time there and back. Round trips are timed 1,000 at a time,
// because Apple silicon's clock moves in steps of about 42 ns.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <vector>

#include "experiments/cached_queue.hpp"
#include "mutex_queue.hpp"
#include "spsc_queue.hpp"
#include "tests/transfer.hpp"
#include "wait.hpp"

template <typename Queue, int SpinsBeforeYield>
void measure(const char* name) {
    constexpr std::uint64_t kBatches = 21;
    constexpr std::uint64_t kBatchSize = 1000;
    auto there = std::make_unique<Queue>();
    auto back = std::make_unique<Queue>();

    std::thread echo([&] {
        Message message{};
        for (std::uint64_t i = 0; i < kBatches * kBatchSize; ++i) {
            pop<SpinsBeforeYield>(*there, message);
            push<SpinsBeforeYield>(*back, message);
        }
    });

    bool ok = true;
    std::vector<double> nanoseconds;
    std::uint64_t number = 0;
    for (std::uint64_t batch = 0; batch < kBatches; ++batch) {
        const auto start = std::chrono::steady_clock::now();
        for (std::uint64_t i = 0; i < kBatchSize; ++i, ++number) {
            Message reply{};
            push<SpinsBeforeYield>(*there, make<Message>(number));
            pop<SpinsBeforeYield>(*back, reply);
            ok = ok && reply.words == make<Message>(number).words;
        }
        const std::chrono::duration<double, std::nano> elapsed =
            std::chrono::steady_clock::now() - start;
        nanoseconds.push_back(elapsed.count() / kBatchSize);
    }
    echo.join();

    if (!ok) {
        std::fprintf(stderr, "%s returned the wrong message\n", name);
        std::exit(EXIT_FAILURE);
    }
    std::sort(nanoseconds.begin(), nanoseconds.end());
    std::printf("%s %.2f ns\n", name, nanoseconds[kBatches / 2]);
}

int main() {
    using Fast = SpscQueue<Message, 1024>;
    measure<MutexQueue<Message, 1024>, 0>("sleep");
    measure<Fast, 0>("yield-always");
    measure<Fast, 100>("spin-100");
    measure<Fast, 1000>("spin-1000");
    measure<Fast, 10000>("spin-10000");
    measure<Fast, kNeverYield>("spin-only");
    // The chosen wait, without the 128 bytes between the two positions.
    measure<CachedQueue<Message, 1024>, kSpinsBeforeYield>("unspaced");
}
