#pragma once

// A matching engine written to be obviously right, using the standard library.
// The fast engine is checked against it.

#include <algorithm>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>

#include "order.hpp"

class SimpleEngine {
public:
    explicit SimpleEngine(const Limits& limits) : limits_(limits) {}

    // Trades what it can, calling on_trade(Trade) each time, and leaves the rest
    // waiting.
    template <typename OnTrade>
    AddResult add(Order order, OnTrade on_trade) {
        const AddResult result = check(order, limits_, next_id_);
        if (result != AddResult::accepted) return result;
        next_id_ = order.id + 1;

        if (order.side == Side::buy) {
            match(order, sells_, on_trade, [&](Price sell) { return sell <= order.price; });
            if (order.quantity > 0) wait(order, buys_);
        } else {
            match(order, buys_, on_trade, [&](Price buy) { return buy >= order.price; });
            if (order.quantity > 0) wait(order, sells_);
        }
        return AddResult::accepted;
    }

    // Returns false if the order isn't waiting.
    bool cancel(OrderId id) {
        const auto found = waiting_.find(id);
        if (found == waiting_.end()) return false;
        const auto order = found->second;
        if (order->side == Side::buy) {
            remove(order, buys_);
        } else {
            remove(order, sells_);
        }
        return true;
    }

    std::optional<Price> best_buy() const { return best(buys_); }
    std::optional<Price> best_sell() const { return best(sells_); }

    // The total waiting at a price.
    std::uint64_t quantity_at(Price price) const {
        std::uint64_t total = 0;
        if (const auto line = buys_.find(price); line != buys_.end()) {
            for (const Order& order : line->second) total += order.quantity;
        }
        if (const auto line = sells_.find(price); line != sells_.end()) {
            for (const Order& order : line->second) total += order.quantity;
        }
        return total;
    }

private:
    using Line = std::list<Order>;                         // oldest first
    using Buys = std::map<Price, Line, std::greater<>>;    // highest price first
    using Sells = std::map<Price, Line, std::less<>>;      // lowest price first

    template <typename Book, typename OnTrade, typename Acceptable>
    void match(Order& order, Book& book, OnTrade& on_trade, Acceptable acceptable) {
        while (order.quantity > 0 && !book.empty() && acceptable(book.begin()->first)) {
            const auto oldest = book.begin()->second.begin();
            const Quantity traded = std::min(order.quantity, oldest->quantity);
            on_trade(Trade{oldest->id, order.id, oldest->price, traded});
            order.quantity -= traded;
            oldest->quantity -= traded;
            if (oldest->quantity == 0) remove(oldest, book);
        }
    }

    template <typename Book>
    void wait(const Order& order, Book& book) {
        Line& line = book[order.price];
        waiting_[order.id] = line.insert(line.end(), order);
    }

    template <typename Book>
    void remove(Line::iterator order, Book& book) {
        waiting_.erase(order->id);
        const auto line = book.find(order->price);
        line->second.erase(order);
        if (line->second.empty()) book.erase(line);
    }

    template <typename Book>
    static std::optional<Price> best(const Book& book) {
        if (book.empty()) return std::nullopt;
        return book.begin()->first;
    }

    Limits limits_;
    OrderId next_id_ = 0;
    Buys buys_;
    Sells sells_;
    std::unordered_map<OrderId, Line::iterator> waiting_;
};
