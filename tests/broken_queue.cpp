// The basic queue with acquire and release weakened to relaxed. Nothing now
// stops a position becoming visible before the message it announces.
//
// Expected to fail. x86 hardware rarely shows the damage, because it doesn't
// reorder stores with other stores; ARM may. ThreadSanitizer reports the data
// race on both.

#include <cinttypes>
#include <cstdio>
#include <cstdlib>

#include "experiments/basic_queue.hpp"
#include "tests/transfer.hpp"

int main(int argc, char** argv) {
    const std::uint64_t count = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 100'000'000;
    using Broken =
        BasicQueue<Message, 1024, std::memory_order_relaxed, std::memory_order_relaxed>;
    const TransferResult result = transfer<Broken>(count);
    std::printf("%" PRIu64 " messages: %" PRIu64 " torn, %" PRIu64 " out of order\n", count,
                result.torn, result.out_of_order);
    return result.ok() ? EXIT_SUCCESS : EXIT_FAILURE;
}
