// Sends numbered messages to ipc_receiver, a separate program.
// Usage: ipc_sender <name> <messages>

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <exception>

#include "connection.hpp"
#include "tests/ipc_exit_codes.hpp"
#include "tests/message.hpp"

int main(int argc, char** argv) try {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <name> <messages>\n", argv[0]);
        return kBadUsageOrSystemError;
    }
    const std::uint64_t count = std::strtoull(argv[2], nullptr, 10);
    auto connection = Connection<Message, 1024>::join(argv[1]);
    for (std::uint64_t i = 0; i < count; ++i) {
        if (!connection.send(make<Message>(i))) {
            std::printf("  sender: the receiver died after I sent %" PRIu64 " messages\n", i);
            return kOtherProgramDied;
        }
    }
    return kOk;
} catch (const std::exception& error) {
    std::printf("  sender: %s\n", error.what());
    return kBadUsageOrSystemError;
}
