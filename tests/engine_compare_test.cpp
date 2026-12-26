// Runs both engines on the same random orders. Every answer and every trade
// must match, and so must the orders left waiting.
// Usage: engine_compare_test [events per seed] [first seed]

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "fast_engine.hpp"
#include "simple_engine.hpp"
#include "tests/check.hpp"
#include "tests/order_flow.hpp"

// Returns true if the engines agree throughout.
bool agree(std::uint64_t seed, std::size_t count) {
    const std::vector<Event> events = make_flow(seed, count, true);
    const Limits limits = limits_for(count);
    SimpleEngine simple(limits);
    FastEngine fast(limits);

    std::uint64_t adds = 0, refused = 0, cancels = 0, cancelled = 0, trades = 0;
    std::vector<Trade> simple_trades, fast_trades;
    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto& [kind, order] = events[i];
        const auto differ = [&](const char* what) {
            std::printf("  seed %" PRIu64 ", event %zu, order %" PRIu64 ": %s differ\n", seed, i,
                        order.id, what);
            return false;
        };

        if (kind == Event::Kind::cancel) {
            const bool found = simple.cancel(order.id);
            if (fast.cancel(order.id) != found) return differ("cancel answers");
            ++cancels;
            cancelled += found;
        } else {
            simple_trades.clear();
            fast_trades.clear();
            const AddResult result =
                simple.add(order, [&](const Trade& trade) { simple_trades.push_back(trade); });
            const AddResult fast_result =
                fast.add(order, [&](const Trade& trade) { fast_trades.push_back(trade); });
            if (fast_result != result) return differ("add answers");
            if (fast_trades != simple_trades) return differ("trades");
            ++adds;
            refused += result != AddResult::accepted;
            trades += simple_trades.size();
        }

        if (simple.best_buy() != fast.best_buy()) return differ("best buy prices");
        if (simple.best_sell() != fast.best_sell()) return differ("best sell prices");
        if (simple.best_buy() && simple.best_sell() && *simple.best_buy() >= *simple.best_sell()) {
            std::printf("  a buy and a sell that should have traded are both waiting\n");
            return false;
        }
        // Checking every price is slow, so do it now and then, and at the end.
        if (i % 50'000 == 0 || i + 1 == events.size()) {
            for (Price price = kLowestPrice; price <= kHighestPrice; ++price) {
                if (simple.quantity_at(price) != fast.quantity_at(price)) {
                    return differ("waiting quantities");
                }
            }
        }
    }
    std::printf("  seed %" PRIu64 ": %" PRIu64 " orders (%" PRIu64 " refused), %" PRIu64
                " cancels (%" PRIu64 " found), %" PRIu64 " trades, all the same\n",
                seed, adds, refused, cancels, cancelled, trades);
    // A flow that never traded or cancelled would prove nothing.
    return trades > 0 && cancelled > 0 && refused > 0;
}

int main(int argc, char** argv) {
    // Half the events are orders, so this is 1 million orders a seed.
    const std::size_t count = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 2'000'000;
    const std::uint64_t first = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 1;
    run("both engines give the same answers and trades", [&] {
        for (std::uint64_t seed = first; seed < first + 3; ++seed) CHECK(agree(seed, count));
    });
    return finish();
}
