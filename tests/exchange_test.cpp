// Runs the real exchange and trader programs together. The trader checks every
// answer against the simple engine, and exits with an error if one is wrong.
// Usage: exchange_test [requests]   (default 2 million)

#include <string>

#include "exit_codes.hpp"
#include "tests/check.hpp"
#include "tests/processes.hpp"

int main(int argc, char** argv) {
    const std::string count = argc > 1 ? argv[1] : "2000000";
    const std::string folder = folder_of(argv[0]);
    const std::string exchange = folder + "exchange";
    const std::string trader = folder + "trader";
    const std::string name = "mx-test-" + std::to_string(getpid());

    run("every answer is right", [&] {
        const pid_t serving = start(exchange, {name});
        CHECK(finish_of(start(trader, {name, count})) == kOk);
        CHECK(finish_of(serving) == kOk);
    });

    run("when flooded, orders are refused at once and the rest are still right", [&] {
        const pid_t serving = start(exchange, {name});
        CHECK(finish_of(start(trader, {name, count, "flood"})) == kOk);
        CHECK(finish_of(serving) == kOk);
    });

    run("the exchange notices that the trader was killed", [&] {
        const pid_t serving = start(exchange, {name});
        const pid_t trading = start(trader, {name, "0", "busy"});
        let_it_run();
        kill(trading, SIGKILL);
        CHECK(finish_of(serving) == kOtherProgramDied);
        finish_of(trading);
    });

    run("the trader notices that the exchange was killed", [&] {
        const pid_t serving = start(exchange, {name});
        const pid_t trading = start(trader, {name, "0", "busy"});
        let_it_run();
        kill(serving, SIGKILL);
        CHECK(finish_of(trading) == kOtherProgramDied);
        finish_of(serving);
    });

    unlink(("/tmp/" + name + ".lock").c_str());
    return finish();
}
