// Time for a message to go to another program and back, through shared memory
// and through a pair of pipes. Round trips are timed 1,000 at a time, because
// Apple silicon's clock moves in steps of about 42 ns.

#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

#include "connection.hpp"
#include "tests/message.hpp"

constexpr std::uint64_t kBatches = 51;
constexpr std::uint64_t kBatchSize = 1000;

// Two pipes, with the same send and receive as Connection.
class PipePair {
public:
    PipePair() {
        if (pipe(to_child_) == -1 || pipe(to_parent_) == -1) throw_errno("cannot make a pipe");
    }
    void use_as(bool child) {
        in_ = child ? to_child_[0] : to_parent_[0];
        out_ = child ? to_parent_[1] : to_child_[1];
        close(child ? to_child_[1] : to_parent_[1]);
        close(child ? to_parent_[0] : to_child_[0]);
    }
    // Messages are smaller than PIPE_BUF, so each write is all or nothing.
    bool send(const Message& message) {
        return write(out_, &message, sizeof message) == sizeof message;
    }
    bool receive(Message& message) {
        std::size_t got = 0;
        while (got < sizeof message) {
            const ssize_t more =
                read(in_, reinterpret_cast<char*>(&message) + got, sizeof message - got);
            if (more <= 0) return false;
            got += static_cast<std::size_t>(more);
        }
        return true;
    }

private:
    int to_child_[2];
    int to_parent_[2];
    int in_ = -1;
    int out_ = -1;
};

[[noreturn]] void fail(const char* why) {
    std::fprintf(stderr, "ipc_bench: %s\n", why);
    std::exit(EXIT_FAILURE);
}

template <typename Channel>
void echo(Channel& channel) {
    Message message{};
    for (std::uint64_t i = 0; i < kBatches * kBatchSize; ++i) {
        if (!channel.receive(message) || !channel.send(message)) _exit(EXIT_FAILURE);
    }
}

template <typename Channel>
void measure(const char* name, Channel& channel) {
    std::vector<double> nanoseconds;
    std::uint64_t number = 0;
    for (std::uint64_t batch = 0; batch < kBatches; ++batch) {
        const auto start = std::chrono::steady_clock::now();
        for (std::uint64_t i = 0; i < kBatchSize; ++i, ++number) {
            Message reply{};
            if (!channel.send(make<Message>(number)) || !channel.receive(reply)) {
                fail("the other program stopped");
            }
            if (!is_whole(reply) || reply.words[0] != number) fail("wrong reply");
        }
        const std::chrono::duration<double, std::nano> elapsed =
            std::chrono::steady_clock::now() - start;
        nanoseconds.push_back(elapsed.count() / kBatchSize);
    }
    std::sort(nanoseconds.begin(), nanoseconds.end());
    std::printf("%s %.2f ns\n", name, nanoseconds[kBatches / 2]);
    std::fflush(stdout);
}

void wait_for_child() {
    int status = 0;
    if (wait(&status) == -1 || status != 0) fail("the other program failed");
}

int main() try {
    using SharedMemoryChannel = Connection<Message, 1024>;
    const std::string name = "mx-bench-" + std::to_string(getpid());

    if (fork() == 0) {
        auto channel = SharedMemoryChannel::join(name);
        echo(channel);
        _exit(EXIT_SUCCESS);
    }
    {
        auto channel = SharedMemoryChannel::create(name);
        measure("shared-memory", channel);
    }
    wait_for_child();
    unlink(("/tmp/" + name + ".lock").c_str());

    PipePair pipes;
    const bool child = fork() == 0;
    pipes.use_as(child);
    if (child) {
        echo(pipes);
        _exit(EXIT_SUCCESS);
    }
    measure("pipe", pipes);
    wait_for_child();
} catch (const std::exception& error) {
    fail(error.what());
}
