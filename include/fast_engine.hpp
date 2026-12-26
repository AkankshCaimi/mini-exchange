#pragma once

// The same matching rules as SimpleEngine, laid out for speed. All memory is
// reserved by the constructor.
//
// - Each price has its own slot in an array, so finding a price is a subtraction.
// - Each order has its own slot too, found by its id, so a cancel never searches.
// - Orders at one price are linked in a line, oldest first, so removing one from
//   the middle only changes its two neighbours.
// - One bit per price says whether anyone is waiting there, so finding the next
//   best price checks 64 prices at a time.

#include <algorithm>
#include <bit>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <vector>

#include "order.hpp"

class FastEngine {
public:
    explicit FastEngine(const Limits& limits) : limits_(limits) {
        if (limits.lowest_price > limits.highest_price) {
            throw std::invalid_argument("the price range is empty");
        }
        if (limits.max_orders >= kNobody) throw std::invalid_argument("too many orders");
        // Level 0 is below every real price and the last level is above, so
        // "no buyers" and "no sellers" are just levels that never trade.
        const std::int64_t prices = std::int64_t{limits.highest_price} - limits.lowest_price + 1;
        no_sellers_ = static_cast<Level>(prices + 1);
        best_buy_ = kNoBuyers;
        best_sell_ = no_sellers_;
        lines_.resize(no_sellers_ + std::size_t{1});
        orders_.resize(limits.max_orders);
        used_.resize(no_sellers_ / 64 + 1);
        // Mark both ends as used, so a search for the next price always stops.
        mark_used(kNoBuyers);
        mark_used(no_sellers_);
    }

    // Trades what it can, calling on_trade(Trade) each time, and leaves the rest
    // waiting.
    template <typename OnTrade>
    AddResult add(const Order& order, OnTrade on_trade) {
        const AddResult result = check(order, limits_, next_id_);
        if (result != AddResult::accepted) return result;
        next_id_ = order.id + 1;

        const Level level = level_of(order.price);
        Quantity left = order.quantity;
        if (order.side == Side::buy) {
            while (left > 0 && best_sell_ <= level) {
                left = trade_at(best_sell_, order.id, left, on_trade);
                if (is_empty(best_sell_)) best_sell_ = next_used_above(best_sell_);
            }
            if (left > 0) {
                join_line(level, order.id, left);
                best_buy_ = std::max(best_buy_, level);
            }
        } else {
            while (left > 0 && best_buy_ >= level) {
                left = trade_at(best_buy_, order.id, left, on_trade);
                if (is_empty(best_buy_)) best_buy_ = next_used_below(best_buy_);
            }
            if (left > 0) {
                join_line(level, order.id, left);
                best_sell_ = std::min(best_sell_, level);
            }
        }
        return AddResult::accepted;
    }

    // Returns false if the order isn't waiting.
    bool cancel(OrderId id) {
        if (id >= limits_.max_orders || orders_[id].quantity == 0) return false;
        const Level level = orders_[id].level;
        leave_line(static_cast<Index>(id));
        orders_[id].quantity = 0;
        if (is_empty(level)) {
            if (level == best_buy_) best_buy_ = next_used_below(level);
            if (level == best_sell_) best_sell_ = next_used_above(level);
        }
        return true;
    }

    std::optional<Price> best_buy() const {
        if (best_buy_ == kNoBuyers) return std::nullopt;
        return price_of(best_buy_);
    }
    std::optional<Price> best_sell() const {
        if (best_sell_ == no_sellers_) return std::nullopt;
        return price_of(best_sell_);
    }

    // The total waiting at a price. Walks the line, so not for use while trading.
    std::uint64_t quantity_at(Price price) const {
        std::uint64_t total = 0;
        for (Index i = lines_[level_of(price)].oldest; i != kNobody; i = orders_[i].newer) {
            total += orders_[i].quantity;
        }
        return total;
    }

private:
    using Level = std::uint32_t;  // a price, counted from the bottom of the range
    using Index = std::uint32_t;  // an order id, known to be small enough

    static constexpr Index kNobody = 0xFFFFFFFF;
    static constexpr Level kNoBuyers = 0;

    // 16 bytes, so four fit in a 64-byte cache line.
    struct WaitingOrder {
        Quantity quantity = 0;  // 0 means it isn't waiting
        Level level = 0;
        Index older = kNobody;
        Index newer = kNobody;
    };
    static_assert(sizeof(WaitingOrder) == 16);

    struct Line {
        Index oldest = kNobody;
        Index newest = kNobody;
    };

    Level level_of(Price price) const {
        return static_cast<Level>(std::int64_t{price} - limits_.lowest_price + 1);
    }
    Price price_of(Level level) const {
        return static_cast<Price>(std::int64_t{limits_.lowest_price} + level - 1);
    }

    // Trades against the line at one price, oldest first. Returns what's left.
    template <typename OnTrade>
    Quantity trade_at(Level level, OrderId incoming, Quantity left, OnTrade& on_trade) {
        while (left > 0 && !is_empty(level)) {
            const Index oldest = lines_[level].oldest;
            WaitingOrder& waiting = orders_[oldest];
            const Quantity traded = std::min(left, waiting.quantity);
            on_trade(Trade{oldest, incoming, price_of(level), traded});
            left -= traded;
            waiting.quantity -= traded;
            if (waiting.quantity == 0) leave_line(oldest);
        }
        return left;
    }

    bool is_empty(Level level) const { return lines_[level].oldest == kNobody; }

    void join_line(Level level, OrderId id, Quantity quantity) {
        const Index index = static_cast<Index>(id);
        Line& line = lines_[level];
        orders_[index] = {quantity, level, line.newest, kNobody};
        if (line.newest == kNobody) {
            line.oldest = index;
            mark_used(level);
        } else {
            orders_[line.newest].newer = index;
        }
        line.newest = index;
    }

    void leave_line(Index index) {
        const WaitingOrder& order = orders_[index];
        Line& line = lines_[order.level];
        (order.older == kNobody ? line.oldest : orders_[order.older].newer) = order.newer;
        (order.newer == kNobody ? line.newest : orders_[order.newer].older) = order.older;
        if (line.oldest == kNobody) mark_unused(order.level);
    }

    void mark_used(Level level) { used_[level / 64] |= std::uint64_t{1} << (level % 64); }
    void mark_unused(Level level) { used_[level / 64] &= ~(std::uint64_t{1} << (level % 64)); }

    // The nearest used level above this one, which must not be the last.
    Level next_used_above(Level level) const {
        const Level start = level + 1;
        std::size_t word = start / 64;
        std::uint64_t bits = used_[word] & (~std::uint64_t{0} << (start % 64));
        while (bits == 0) bits = used_[++word];
        return static_cast<Level>(word * 64 + static_cast<std::size_t>(std::countr_zero(bits)));
    }

    // The nearest used level below this one, which must not be level 0.
    Level next_used_below(Level level) const {
        const Level start = level - 1;
        std::size_t word = start / 64;
        std::uint64_t bits = used_[word] & (~std::uint64_t{0} >> (63 - start % 64));
        while (bits == 0) bits = used_[--word];
        return static_cast<Level>(word * 64 + 63 -
                                  static_cast<std::size_t>(std::countl_zero(bits)));
    }

    Limits limits_;
    OrderId next_id_ = 0;
    Level no_sellers_;
    Level best_buy_;   // kNoBuyers if nobody is buying
    Level best_sell_;  // no_sellers_ if nobody is selling
    std::vector<Line> lines_;            // one per level
    std::vector<WaitingOrder> orders_;   // one per id
    std::vector<std::uint64_t> used_;    // one bit per level
};
