#pragma once

// What the trader and the exchange say to each other.
//
// Every request gets exactly one final reply, in the order the requests were
// sent. An order that trades gets one "traded" reply per trade before that.

#include <cstddef>
#include <cstdint>

#include "connection.hpp"
#include "order.hpp"
#include "order_flow.hpp"

enum class RequestKind : std::uint8_t { add, cancel, stop };

struct alignas(32) Request {
    OrderId id;  // the only field a cancel needs
    Price price;
    Quantity quantity;
    Side side;
    RequestKind kind;
};
static_assert(sizeof(Request) == 32);

enum class ReplyKind : std::uint8_t {
    traded,  // not final: more is coming
    added,
    refused,  // see reason
    cancelled,
    not_waiting,  // nothing to cancel: unknown, already traded or already cancelled
    stopped,
};

struct alignas(32) Reply {
    OrderId id;       // the request this answers
    OrderId waiting;  // traded: the order it traded with
    Price price;      // traded
    Quantity quantity;  // traded
    ReplyKind kind;
    AddResult reason;  // refused
};
static_assert(sizeof(Reply) == 32);

inline Request request_for(const Event& event) {
    const Order& order = event.order;
    return {order.id, order.price, order.quantity, order.side,
            event.kind == Event::Kind::cancel ? RequestKind::cancel : RequestKind::add};
}

inline bool is_final(const Reply& reply) { return reply.kind != ReplyKind::traded; }

// What the exchange accepts in one session.
inline constexpr Limits kExchangeLimits{
    .lowest_price = 1, .highest_price = 10'000, .max_orders = 4'000'000};

// Messages each queue can hold.
inline constexpr std::size_t kQueueSize = 1024;

// The exchange creates the connection, and the trader joins it.
using ConnectionToTrader = Connection<Role::creator, Request, Reply, kQueueSize>;
using ConnectionToExchange = Connection<Role::joiner, Request, Reply, kQueueSize>;
