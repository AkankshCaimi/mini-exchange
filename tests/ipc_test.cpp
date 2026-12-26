// Runs the sender and receiver as two separate programs, and checks what each
// does when all goes well and when the other is killed.
// Usage: ipc_test [messages]   (default 100 million)

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#include "tests/check.hpp"
#include "tests/ipc_exit_codes.hpp"

pid_t start(const std::string& program, const std::string& name, const std::string& count,
            const std::string& pause_ms = "0") {
    std::fflush(stdout);
    const pid_t pid = fork();
    if (pid == 0) {
        execl(program.c_str(), program.c_str(), name.c_str(), count.c_str(),
              pause_ms.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }
    return pid;
}

// Returns the exit code, or -1 if the program was killed or took over a minute.
int finish_of(pid_t pid) {
    int status = 0;
    for (int i = 0; i < 6000; ++i) {
        if (waitpid(pid, &status, WNOHANG) == pid) {
            return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::printf("  still running after a minute\n");
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    return -1;
}

int main(int argc, char** argv) {
    const std::string count = argc > 1 ? argv[1] : "100000000";
    const std::string forever = "1000000000000";
    const std::string folder = std::string(argv[0]).substr(0, std::string(argv[0]).rfind('/') + 1);
    const std::string sender = folder + "ipc_sender";
    const std::string receiver = folder + "ipc_receiver";
    // Names stay short: macOS allows about 30 characters.
    const std::string name = "mx-test-" + std::to_string(getpid());
    const auto let_it_run = [] { std::this_thread::sleep_for(std::chrono::milliseconds(300)); };

    run("every message crosses between two programs", [&] {
        const pid_t receiving = start(receiver, name, count);
        const pid_t sending = start(sender, name, count);
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    run("it works again under the same name", [&] {
        const pid_t receiving = start(receiver, name, "1000");
        const pid_t sending = start(sender, name, "1000");
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    run("the receiver notices that the sender was killed", [&] {
        const pid_t receiving = start(receiver, name, forever);
        const pid_t sending = start(sender, name, forever);
        let_it_run();
        kill(sending, SIGKILL);
        CHECK(finish_of(receiving) == kOtherProgramDied);
        finish_of(sending);
    });

    run("the sender notices that the receiver was killed", [&] {
        const pid_t receiving = start(receiver, name, forever);
        const pid_t sending = start(sender, name, forever);
        let_it_run();
        kill(receiving, SIGKILL);
        CHECK(finish_of(sending) == kOtherProgramDied);
        finish_of(receiving);
    });

    run("a killed receiver leaves nothing that breaks the next run", [&] {
        const pid_t receiving = start(receiver, name, "1000");
        const pid_t sending = start(sender, name, "1000");
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    run("messages sent before the sender exits are still delivered", [&] {
        // All 1,000 fit in the queue, and the receiver waits half a second
        // before reading, so the sender has gone by then.
        const pid_t receiving = start(receiver, name, "1000", "500");
        const pid_t sending = start(sender, name, "1000");
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    run("a second receiver under the same name is refused", [&] {
        const pid_t receiving = start(receiver, name, forever);
        const pid_t sending = start(sender, name, forever);
        let_it_run();
        CHECK(finish_of(start(receiver, name, forever)) == kBadUsageOrSystemError);
        // The first pair must be unharmed: still running, until we stop it.
        CHECK(waitpid(receiving, nullptr, WNOHANG) == 0);
        kill(sending, SIGKILL);
        CHECK(finish_of(receiving) == kOtherProgramDied);
        finish_of(sending);
    });
    unlink(("/tmp/" + name + ".lock").c_str());
    return finish();
}
