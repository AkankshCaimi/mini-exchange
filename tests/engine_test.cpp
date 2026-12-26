// The rules of matching, checked on small examples against both engines.

#include <optional>
#include <vector>

#include "fast_engine.hpp"
#include "simple_engine.hpp"
#include "tests/check.hpp"

constexpr Limits kLimits{.lowest_price = 1, .highest_price = 200, .max_orders = 1000};

// An engine plus the trades it has made.
template <typename Engine>
struct Exchange {
    Engine engine{kLimits};
    std::vector<Trade> trades;

    AddResult buy(OrderId id, Price price, Quantity quantity) {
        return add({id, price, quantity, Side::buy});
    }
    AddResult sell(OrderId id, Price price, Quantity quantity) {
        return add({id, price, quantity, Side::sell});
    }
    AddResult add(const Order& order) {
        return engine.add(order, [this](const Trade& trade) { trades.push_back(trade); });
    }
};

template <typename Engine>
void test_engine(const char* name) {
    using Exchange = Exchange<Engine>;
    using Trades = std::vector<Trade>;
    std::printf("-- %s\n", name);

    run("an order with nobody to trade with waits", [] {
        Exchange x;
        CHECK(!x.engine.best_buy() && !x.engine.best_sell());
        CHECK(x.buy(0, 100, 10) == AddResult::accepted);
        CHECK(x.sell(1, 101, 5) == AddResult::accepted);
        CHECK(x.trades.empty());
        CHECK(x.engine.best_buy() == 100 && x.engine.best_sell() == 101);
        CHECK(x.engine.quantity_at(100) == 10 && x.engine.quantity_at(101) == 5);
    });

    run("orders trade at the waiting order's price", [] {
        Exchange x;
        x.sell(0, 100, 10);
        x.buy(1, 105, 10);
        CHECK((x.trades == Trades{{0, 1, 100, 10}}));
        CHECK(!x.engine.best_buy() && !x.engine.best_sell());
    });

    run("the best price trades first, whatever the arrival order", [] {
        Exchange x;
        x.sell(0, 102, 1);
        x.sell(1, 100, 1);
        x.sell(2, 101, 1);
        x.buy(3, 102, 3);
        CHECK((x.trades == Trades{{1, 3, 100, 1}, {2, 3, 101, 1}, {0, 3, 102, 1}}));

        Exchange y;
        y.buy(0, 98, 1);
        y.buy(1, 100, 1);
        y.buy(2, 99, 1);
        y.sell(3, 98, 3);
        CHECK((y.trades == Trades{{1, 3, 100, 1}, {2, 3, 99, 1}, {0, 3, 98, 1}}));
    });

    run("at one price, the oldest order trades first", [] {
        Exchange x;
        x.buy(0, 100, 1);
        x.buy(1, 100, 1);
        x.buy(2, 100, 1);
        x.sell(3, 100, 2);
        CHECK((x.trades == Trades{{0, 3, 100, 1}, {1, 3, 100, 1}}));
        CHECK(x.engine.quantity_at(100) == 1);
    });

    run("a partly filled waiting order keeps its place", [] {
        Exchange x;
        x.buy(0, 100, 10);
        x.buy(1, 100, 10);
        x.sell(2, 100, 4);
        x.sell(3, 100, 8);
        CHECK((x.trades == Trades{{0, 2, 100, 4}, {0, 3, 100, 6}, {1, 3, 100, 2}}));
        CHECK(x.engine.quantity_at(100) == 8);
    });

    run("what's left of an incoming order waits at its own price", [] {
        Exchange x;
        x.sell(0, 100, 3);
        x.sell(1, 103, 5);
        x.buy(2, 102, 10);
        CHECK((x.trades == Trades{{0, 2, 100, 3}}));
        CHECK(x.engine.best_buy() == 102 && x.engine.quantity_at(102) == 7);
        CHECK(x.engine.best_sell() == 103);
    });

    run("a cancelled order never trades, wherever it was in the line", [] {
        for (OrderId cancelled : {0, 1, 2}) {
            Exchange x;
            for (OrderId id : {0, 1, 2}) x.sell(id, 100, 1);
            CHECK(x.engine.cancel(cancelled));
            CHECK(x.engine.quantity_at(100) == 2);
            x.buy(3, 100, 5);
            CHECK(x.trades.size() == 2);
            for (const Trade& trade : x.trades) CHECK(trade.waiting != cancelled);
            CHECK(x.engine.best_buy() == 100 && x.engine.quantity_at(100) == 3);
        }
    });

    run("cancelling the last order at the best price moves to the next price", [] {
        Exchange x;
        x.buy(0, 5, 1);
        x.buy(1, 100, 1);
        x.sell(2, 101, 1);
        x.sell(3, 199, 1);
        CHECK(x.engine.cancel(1) && x.engine.best_buy() == 5);
        CHECK(x.engine.cancel(2) && x.engine.best_sell() == 199);
        CHECK(x.engine.cancel(0) && !x.engine.best_buy());
        CHECK(x.engine.cancel(3) && !x.engine.best_sell());
    });

    run("only a waiting order can be cancelled", [] {
        Exchange x;
        CHECK(!x.engine.cancel(0));        // never sent
        CHECK(!x.engine.cancel(1000000));  // not a possible id
        x.buy(0, 100, 1);
        CHECK(x.engine.cancel(0));
        CHECK(!x.engine.cancel(0));  // already cancelled
        x.buy(1, 100, 1);
        x.sell(2, 100, 1);
        CHECK(!x.engine.cancel(1));  // filled while waiting
        CHECK(!x.engine.cancel(2));  // filled on arrival
    });

    run("bad orders are refused and change nothing", [] {
        Exchange x;
        x.sell(5, 100, 1);
        CHECK(x.buy(6, 0, 1) == AddResult::bad_price);
        CHECK(x.buy(6, 201, 1) == AddResult::bad_price);
        CHECK(x.buy(6, 100, 0) == AddResult::bad_quantity);
        CHECK(x.buy(5, 100, 1) == AddResult::bad_id);     // used
        CHECK(x.buy(4, 100, 1) == AddResult::bad_id);     // goes backwards
        CHECK(x.buy(1000, 100, 1) == AddResult::bad_id);  // too high
        CHECK(x.trades.empty() && !x.engine.best_buy() && x.engine.best_sell() == 100);
        CHECK(x.buy(6, 100, 1) == AddResult::accepted);
        CHECK(x.trades.size() == 1);
    });

    run("the lowest and highest prices work", [] {
        Exchange x;
        x.buy(0, 1, 1);
        x.sell(1, 200, 1);
        CHECK(x.engine.best_buy() == 1 && x.engine.best_sell() == 200);
        x.sell(2, 1, 1);
        x.buy(3, 200, 1);
        CHECK((x.trades == Trades{{0, 2, 1, 1}, {1, 3, 200, 1}}));
        CHECK(!x.engine.best_buy() && !x.engine.best_sell());
    });
}

int main() {
    test_engine<SimpleEngine>("simple");
    test_engine<FastEngine>("fast");
    return finish();
}
