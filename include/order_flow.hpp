#pragma once

// Random orders and cancels that are the same on every machine for a given
// seed, so any failure can be repeated.

#include <cstdint>
#include <random>
#include <vector>

#include "order.hpp"

struct Event {
    enum class Kind : std::uint8_t { add, cancel } kind;
    Order order;  // for a cancel, only the id counts
};

inline constexpr Price kLowestPrice = 1;
inline constexpr Price kHighestPrice = 10'000;

inline Limits limits_for(std::size_t events) {
    return {.lowest_price = kLowestPrice, .highest_price = kHighestPrice, .max_orders = events};
}

// A price that wanders, orders within 50 ticks of it, and about as many cancels
// as orders. With_mistakes adds some orders that must be refused.
inline std::vector<Event> make_flow(std::uint64_t seed, std::size_t count, bool with_mistakes) {
    // The standard fixes what mt19937_64 returns, but not what its distributions
    // do with it, so use the raw numbers.
    std::mt19937_64 random(seed);
    const auto below = [&](std::uint64_t limit) { return random() % limit; };

    std::vector<Event> events;
    events.reserve(count);
    Price middle = (kLowestPrice + kHighestPrice) / 2;
    OrderId next_id = 0;
    while (events.size() < count) {
        if (below(10) == 0) {
            middle += static_cast<Price>(below(3)) - 1;
            if (middle < kLowestPrice + 100) middle = kLowestPrice + 100;
            if (middle > kHighestPrice - 100) middle = kHighestPrice - 100;
        }
        if (next_id > 0 && below(2) == 0) {
            // Any of the last 1,000 ids: some are waiting, some already gone.
            const OrderId reach = next_id < 1000 ? next_id : 1000;
            events.push_back({Event::Kind::cancel, {next_id - 1 - below(reach), 0, 0, Side::buy}});
            continue;
        }
        const Side side = below(2) == 0 ? Side::buy : Side::sell;
        // From 10 ticks past the middle, which trades, to 40 ticks away from it.
        const Price away = static_cast<Price>(below(51)) - 10;
        Order order{next_id, side == Side::buy ? middle - away : middle + away,
                    static_cast<Quantity>(1 + below(100)), side};
        if (with_mistakes && below(50) == 0) {
            switch (below(3)) {
                case 0: order.price = below(2) == 0 ? kLowestPrice - 1 : kHighestPrice + 1; break;
                case 1: order.quantity = 0; break;
                case 2: order.id = next_id > 0 ? next_id - 1 : count; break;
            }
        } else {
            ++next_id;
        }
        events.push_back({Event::Kind::add, order});
    }
    return events;
}
