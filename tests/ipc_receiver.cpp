// Checks numbered messages from ipc_sender, a separate program.
// Usage: ipc_receiver <name> <messages> [milliseconds to pause before reading]

#include <chrono>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <thread>

#include "connection.hpp"
#include "tests/ipc_exit_codes.hpp"
#include "tests/message.hpp"

int main(int argc, char** argv) try {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <name> <messages> [pause in ms]\n", argv[0]);
        return kBadUsageOrSystemError;
    }
    const std::uint64_t count = std::strtoull(argv[2], nullptr, 10);
    const int pause = argc > 3 ? std::atoi(argv[3]) : 0;
    auto connection = Connection<Message, 1024>::create(argv[1]);
    std::this_thread::sleep_for(std::chrono::milliseconds(pause));

    Message message{};
    for (std::uint64_t i = 0; i < count; ++i) {
        if (!connection.receive(message)) {
            std::printf("  receiver: the sender died after I received %" PRIu64 " messages\n", i);
            return kOtherProgramDied;
        }
        if (!is_whole(message) || message.words[0] != i) {
            std::printf("  receiver: message %" PRIu64 " was damaged or out of order\n", i);
            return kDamagedMessage;
        }
    }
    std::printf("  receiver: %" PRIu64 " messages, all whole and in order\n", count);
    return kOk;
} catch (const std::exception& error) {
    std::printf("  receiver: %s\n", error.what());
    return kBadUsageOrSystemError;
}
