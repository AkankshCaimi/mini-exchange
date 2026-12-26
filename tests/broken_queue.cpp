// The basic queue with acquire and release weakened to relaxed. Nothing now
// stops a position becoming visible before the message it announces.
//
// Expected to fail. ARM really does reorder these, so messages arrive damaged.
// x86 hardware doesn't reorder two stores, so there it rarely shows. In either
// case ThreadSanitizer should report a data race.

#include <cinttypes>
#include <cstdio>
#include <cstdlib>

#include "experiments/basic_queue.hpp"
#include "tests/transfer.hpp"

template <typename T>
using Broken = BasicQueue<T, 1024, std::memory_order_relaxed, std::memory_order_relaxed>;

template <typename T>
bool arrives_intact(const char* name, std::uint64_t count) {
    const TransferResult result = transfer<Broken<T>, T>(count);
    std::printf("%s: %" PRIu64 " messages, %" PRIu64 " torn, %" PRIu64 " out of order\n", name,
                count, result.torn, result.out_of_order);
    return result.ok();
}

int main(int argc, char** argv) {
    const std::uint64_t count = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 100'000'000;
    const bool messages_ok = arrives_intact<Message>("64 bytes", count);
    const bool numbers_ok = arrives_intact<std::uint64_t>("8 bytes", count);
    return messages_ok && numbers_ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
