// The exchange: matches one trader's orders until told to stop.
// Usage: exchange <name>

#include <cstdio>
#include <exception>

#include "exit_codes.hpp"
#include "fast_engine.hpp"
#include "protocol.hpp"
#include "serve.hpp"

int main(int argc, char** argv) try {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <name>\n", argv[0]);
        return kBadUsageOrSystemError;
    }
    FastEngine engine(kExchangeLimits);
    ConnectionToTrader trader(argv[1]);
    if (!serve(engine, trader)) {
        std::printf("  exchange: the trader died\n");
        return kOtherProgramDied;
    }
    std::printf("  exchange: stopped, as asked\n");
    return kOk;
} catch (const std::exception& error) {
    std::printf("  exchange: %s\n", error.what());
    return kBadUsageOrSystemError;
}
