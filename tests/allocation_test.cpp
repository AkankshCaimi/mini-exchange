// The fast engine must reserve all its memory before trading starts, because
// asking for memory can take an unpredictable amount of time.

#include <cstdio>
#include <cstdlib>
#include <new>

#include "fast_engine.hpp"
#include "simple_engine.hpp"
#include "tests/check.hpp"
#include "tests/order_flow.hpp"

// Count every request for memory in this program.
long allocations = 0;
void* operator new(std::size_t size) {
    ++allocations;
    if (void* memory = std::malloc(size)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

template <typename Engine>
long allocations_while_trading() {
    const std::vector<Event> events = make_flow(1, 100'000, false);
    Engine engine(limits_for(events.size()));
    std::uint64_t traded = 0;
    const long before = allocations;
    for (const auto& [kind, order] : events) {
        if (kind == Event::Kind::cancel) {
            engine.cancel(order.id);
        } else {
            engine.add(order, [&](const Trade& trade) { traded += trade.quantity; });
        }
    }
    CHECK(traded > 0);
    return allocations - before;
}

int main() {
    run("the fast engine asks for no memory while trading", [] {
        CHECK(allocations_while_trading<FastEngine>() == 0);
    });
    run("the count works: the simple engine does ask for memory", [] {
        CHECK(allocations_while_trading<SimpleEngine>() > 0);
    });
    return finish();
}
