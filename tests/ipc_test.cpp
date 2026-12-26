// Runs the sender and receiver as two separate programs, and checks what each
// does when all goes well and when the other is killed.
// Usage: ipc_test [messages]   (default 100 million)

#include <unistd.h>

#include <string>

#include "exit_codes.hpp"
#include "tests/check.hpp"
#include "tests/processes.hpp"

int main(int argc, char** argv) {
    const std::string count = argc > 1 ? argv[1] : "100000000";
    const std::string forever = "1000000000000";
    const std::string folder = folder_of(argv[0]);
    const std::string sender = folder + "ipc_sender";
    const std::string receiver = folder + "ipc_receiver";
    // Names stay short: macOS allows about 30 characters.
    const std::string name = "mx-test-" + std::to_string(getpid());

    run("every message crosses between two programs", [&] {
        const pid_t receiving = start(receiver, {name, count});
        const pid_t sending = start(sender, {name, count});
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    run("it works again under the same name", [&] {
        const pid_t receiving = start(receiver, {name, "1000"});
        const pid_t sending = start(sender, {name, "1000"});
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    run("the receiver notices that the sender was killed", [&] {
        const pid_t receiving = start(receiver, {name, forever});
        const pid_t sending = start(sender, {name, forever});
        let_it_run();
        kill(sending, SIGKILL);
        CHECK(finish_of(receiving) == kOtherProgramDied);
        finish_of(sending);
    });

    run("the sender notices that the receiver was killed", [&] {
        const pid_t receiving = start(receiver, {name, forever});
        const pid_t sending = start(sender, {name, forever});
        let_it_run();
        kill(receiving, SIGKILL);
        CHECK(finish_of(sending) == kOtherProgramDied);
        finish_of(receiving);
    });

    run("a killed receiver leaves nothing that breaks the next run", [&] {
        const pid_t receiving = start(receiver, {name, "1000"});
        const pid_t sending = start(sender, {name, "1000"});
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    run("messages sent before the sender exits are still delivered", [&] {
        // All 1,000 fit in the queue, and the receiver waits half a second
        // before reading, so the sender has gone by then.
        const pid_t receiving = start(receiver, {name, "1000", "500"});
        const pid_t sending = start(sender, {name, "1000"});
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    run("a second receiver is refused, and doesn't disturb the first", [&] {
        const pid_t receiving = start(receiver, {name, "1000"});
        let_it_run();
        CHECK(finish_of(start(receiver, {name, "1000"})) == kBadUsageOrSystemError);
        const pid_t sending = start(sender, {name, "1000"});
        CHECK(finish_of(sending) == kOk);
        CHECK(finish_of(receiving) == kOk);
    });

    unlink(("/tmp/" + name + ".lock").c_str());
    return finish();
}
