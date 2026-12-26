// Time each engine takes to handle one order or cancel, on the same 1 million
// random events. Events are timed 1,000 at a time, because Apple silicon's clock
// moves in steps of about 42 ns.
//
// Prints the typical batch, and the slow one that 99% of batches beat, both as
// the average time for one event. A single slow event inside a batch is hidden.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "fast_engine.hpp"
#include "simple_engine.hpp"
#include "tests/order_flow.hpp"

template <typename Engine>
std::uint64_t measure(const std::string& name, const std::vector<Event>& events) {
    constexpr std::size_t kBatchSize = 1000;
    Engine engine(limits_for(events.size()));
    std::vector<double> nanoseconds;
    nanoseconds.reserve(events.size() / kBatchSize);
    std::uint64_t traded = 0;

    for (std::size_t first = 0; first < events.size(); first += kBatchSize) {
        const auto start = std::chrono::steady_clock::now();
        for (std::size_t i = first; i < first + kBatchSize; ++i) {
            const auto& [kind, order] = events[i];
            if (kind == Event::Kind::cancel) {
                engine.cancel(order.id);
            } else {
                engine.add(order, [&](const Trade& trade) { traded += trade.quantity; });
            }
        }
        const std::chrono::duration<double, std::nano> elapsed =
            std::chrono::steady_clock::now() - start;
        nanoseconds.push_back(elapsed.count() / kBatchSize);
    }
    std::sort(nanoseconds.begin(), nanoseconds.end());
    std::printf("%s %.2f ns\n", name.c_str(), nanoseconds[nanoseconds.size() / 2]);
    std::printf("%s-99%% %.2f ns\n", name.c_str(), nanoseconds[nanoseconds.size() * 99 / 100]);
    return traded;
}

int main() {
    const std::vector<Event> events = make_flow(1, 1'000'000, false);
    // Comparing the totals also stops the compiler from skipping the work.
    if (measure<SimpleEngine>("simple", events) != measure<FastEngine>("fast", events)) {
        std::fprintf(stderr, "the engines traded different amounts\n");
        return 1;
    }
}
