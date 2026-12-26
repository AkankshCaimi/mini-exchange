#pragma once

// The words both engines use: orders, trades, and which orders are accepted.

#include <cstdint>

// Prices are whole numbers of the smallest price step (ticks), never fractions,
// so two equal prices always compare equal.
using Price = std::int32_t;
using Quantity = std::uint32_t;
using OrderId = std::uint64_t;

enum class Side : std::uint8_t { buy, sell };

// A limit order: trade at this price or better, and leave the rest waiting.
struct Order {
    OrderId id;
    Price price;
    Quantity quantity;
    Side side;
};

// Trades happen at the waiting order's price.
struct Trade {
    OrderId waiting;
    OrderId incoming;
    Price price;
    Quantity quantity;

    bool operator==(const Trade&) const = default;
};

// Fixed before trading starts, so all memory can be reserved up front.
struct Limits {
    Price lowest_price;
    Price highest_price;
    OrderId max_orders;  // ids run from 0 to max_orders - 1
};

enum class AddResult : std::uint8_t { accepted, bad_price, bad_quantity, bad_id };

// next_id is one more than the last accepted id. Ids must go up, which rules out
// duplicates without having to remember every id.
inline AddResult check(const Order& order, const Limits& limits, OrderId next_id) {
    if (order.price < limits.lowest_price || order.price > limits.highest_price) {
        return AddResult::bad_price;
    }
    if (order.quantity == 0) return AddResult::bad_quantity;
    if (order.id < next_id || order.id >= limits.max_orders) return AddResult::bad_id;
    return AddResult::accepted;
}
