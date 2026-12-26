// The trader: sends random orders and cancels, and checks every answer against
// its own copy of the simple engine.
//
// Usage: trader <name> <requests> [steady | flood | busy]
//   steady  read answers as they come (the default)
//   flood   send in bursts without reading, so that the queues fill up
//   busy    keep sending until killed, for testing

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <string>
#include <vector>

#include "exit_codes.hpp"
#include "order_flow.hpp"
#include "protocol.hpp"
#include "simple_engine.hpp"

class Trader {
public:
    explicit Trader(const std::string& name) : exchange_(name) {}

    // Never waits. If the queue is full, the order is refused here and now.
    void send(const Event& event) {
        if (exchange_.try_send(request_for(event))) {
            unanswered_.push_back(event);
        } else {
            ++refused_when_full_;
        }
    }

    // Waits until at most this many requests are unanswered. Returns kOk, or
    // what went wrong.
    ExitCode read_until(std::size_t unanswered) {
        Reply reply{};
        while (unanswered_.size() > unanswered) {
            if (!exchange_.receive(reply)) {
                std::printf("  trader: the exchange died\n");
                return kOtherProgramDied;
            }
            if (!is_final(reply)) {
                trades_.push_back({reply.waiting, reply.id, reply.price, reply.quantity});
            } else if (!is_right(unanswered_.front(), reply)) {
                std::printf("  trader: wrong answer to order %" PRIu64 "\n", reply.id);
                return kWrongAnswer;
            } else {
                unanswered_.pop_front();
                total_trades_ += trades_.size();
                trades_.clear();
                ++answered_;
            }
        }
        return kOk;
    }

    ExitCode stop() {
        Reply reply{};
        // Everything has been answered, so there is room for this.
        if (!exchange_.try_send({0, 0, 0, Side::buy, RequestKind::stop}) ||
            !exchange_.receive(reply)) {
            return kOtherProgramDied;
        }
        return reply.kind == ReplyKind::stopped ? kOk : kWrongAnswer;
    }

    void print_totals() const {
        std::printf("  trader: %" PRIu64 " answers, all right, with %" PRIu64 " trades; %" PRIu64
                    " refused because the queue was full\n",
                    answered_, total_trades_, refused_when_full_);
    }
    std::uint64_t refused_when_full() const { return refused_when_full_; }
    std::uint64_t trades() const { return total_trades_; }

private:
    // Gives the request to our own engine, and compares.
    bool is_right(const Event& event, const Reply& reply) {
        if (reply.id != event.order.id) return false;
        if (event.kind == Event::Kind::cancel) {
            const bool found = expected_.cancel(event.order.id);
            return trades_.empty() &&
                   reply.kind == (found ? ReplyKind::cancelled : ReplyKind::not_waiting);
        }
        std::vector<Trade> trades;
        const AddResult result =
            expected_.add(event.order, [&](const Trade& trade) { trades.push_back(trade); });
        return trades == trades_ && reply.reason == result &&
               reply.kind ==
                   (result == AddResult::accepted ? ReplyKind::added : ReplyKind::refused);
    }

    ConnectionToExchange exchange_;
    SimpleEngine expected_{kExchangeLimits};
    std::deque<Event> unanswered_;  // sent, oldest first
    std::vector<Trade> trades_;     // for the oldest unanswered order
    std::uint64_t answered_ = 0;
    std::uint64_t total_trades_ = 0;
    std::uint64_t refused_when_full_ = 0;
};

int main(int argc, char** argv) try {
    const std::string mode = argc > 3 ? argv[3] : "steady";
    if (argc < 3 || (mode != "steady" && mode != "flood" && mode != "busy")) {
        std::fprintf(stderr, "usage: %s <name> <requests> [steady | flood | busy]\n", argv[0]);
        return kBadUsageOrSystemError;
    }
    const std::vector<Event> events = make_flow(1, std::strtoull(argv[2], nullptr, 10), true);
    Trader trader(argv[1]);

    if (mode == "busy") {
        const Event cancel{Event::Kind::cancel, {0, 0, 0, Side::buy}};
        while (true) {
            trader.send(cancel);
            if (const ExitCode result = trader.read_until(100); result != kOk) return result;
        }
    }

    // Steady stays well below what the queue holds, so nothing is refused. A
    // flood sends far more than both queues can hold before reading anything.
    const std::size_t burst = mode == "flood" ? 5 * kQueueSize : 1;
    const std::size_t unanswered = mode == "flood" ? 0 : kQueueSize / 4;
    for (std::size_t i = 0; i < events.size(); ++i) {
        trader.send(events[i]);
        if ((i + 1) % burst != 0) continue;
        if (const ExitCode result = trader.read_until(unanswered); result != kOk) return result;
    }
    if (const ExitCode result = trader.read_until(0); result != kOk) return result;
    if (const ExitCode result = trader.stop(); result != kOk) return result;
    trader.print_totals();

    // Without trades, or refusals in a flood, the run proved nothing.
    const bool flooded = trader.refused_when_full() > 0;
    return trader.trades() > 0 && flooded == (mode == "flood") ? kOk : kWrongAnswer;
} catch (const std::exception& error) {
    std::printf("  trader: %s\n", error.what());
    return kBadUsageOrSystemError;
}
