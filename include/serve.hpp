#pragma once

#include "protocol.hpp"

// Answers requests one at a time until told to stop. Returns false if the trader
// died first.
//
// If the trader is slow to read, this waits: a reply is never dropped. That
// can't lock up both programs, because the trader never waits to send.
template <typename Engine, typename Connection>
bool serve(Engine& engine, Connection& trader) {
    Request request{};
    while (trader.receive(request)) {
        Reply reply{};
        reply.id = request.id;
        switch (request.kind) {
            case RequestKind::add: {
                bool alive = true;
                const Order order{request.id, request.price, request.quantity, request.side};
                const AddResult result = engine.add(order, [&](const Trade& trade) {
                    Reply traded{};
                    traded.id = trade.incoming;
                    traded.waiting = trade.waiting;
                    traded.price = trade.price;
                    traded.quantity = trade.quantity;
                    traded.kind = ReplyKind::traded;
                    alive = alive && trader.send(traded);
                });
                if (!alive) return false;
                reply.kind = result == AddResult::accepted ? ReplyKind::added : ReplyKind::refused;
                reply.reason = result;
                break;
            }
            case RequestKind::cancel:
                reply.kind =
                    engine.cancel(request.id) ? ReplyKind::cancelled : ReplyKind::not_waiting;
                break;
            case RequestKind::stop:
                reply.kind = ReplyKind::stopped;
                break;
        }
        if (!trader.send(reply)) return false;
        if (request.kind == RequestKind::stop) return true;
    }
    return false;
}
