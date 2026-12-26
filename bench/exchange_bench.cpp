// Time from sending an order or cancel to getting its final answer, with the
// exchange running as a separate program.
//
// one-at-a-time   the next request is sent only after the last is answered.
//   -typical      timed 1,000 at a time, so the clock's steps don't matter
//   -50% to -99.9%  timed singly, so on Apple silicon only good to about 42 ns
// 1M/s, 5M/s      requests are due at a steady rate, whether or not the last one
//                 has been answered, as in a real market.
//
// At a steady rate, each request is timed from when it was due, not from when
// it was sent. Otherwise a slow answer would also delay the requests behind it,
// and that delay wouldn't be counted.

#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <string>
#include <vector>

#include "fast_engine.hpp"
#include "order_flow.hpp"
#include "protocol.hpp"
#include "serve.hpp"

using Clock = std::chrono::steady_clock;
using Nanoseconds = std::chrono::duration<double, std::nano>;

[[noreturn]] void fail(const char* why) {
    std::fprintf(stderr, "exchange_bench: %s\n", why);
    std::exit(EXIT_FAILURE);
}

// The value that this share of the sorted times is no greater than.
double percentile(const std::vector<double>& sorted, double share) {
    return sorted[static_cast<std::size_t>(share * static_cast<double>(sorted.size() - 1))];
}

void print(const std::string& name, std::vector<double> times) {
    std::sort(times.begin(), times.end());
    std::printf("%s-50%% %.2f ns\n", name.c_str(), percentile(times, 0.50));
    std::printf("%s-99%% %.2f ns\n", name.c_str(), percentile(times, 0.99));
    std::printf("%s-99.9%% %.2f ns\n", name.c_str(), percentile(times, 0.999));
}

class Bench {
public:
    explicit Bench(const std::string& name) : exchange_(name) {}

    void one_at_a_time_in_batches(std::size_t batches) {
        constexpr std::size_t kBatchSize = 1000;
        std::vector<double> times;
        for (std::size_t batch = 0; batch < batches; ++batch) {
            const auto start = Clock::now();
            for (std::size_t i = 0; i < kBatchSize; ++i) ask(events_[next_++]);
            times.push_back(Nanoseconds(Clock::now() - start).count() / kBatchSize);
        }
        std::sort(times.begin(), times.end());
        std::printf("one-at-a-time-typical %.2f ns\n", percentile(times, 0.50));
    }

    void one_at_a_time(std::size_t count) {
        std::vector<double> times;
        times.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const auto start = Clock::now();
            ask(events_[next_++]);
            times.push_back(Nanoseconds(Clock::now() - start).count());
        }
        print("one-at-a-time", std::move(times));
    }

    void steady_rate(const std::string& name, std::size_t count, double per_second) {
        const Nanoseconds gap(1e9 / per_second);
        std::vector<double> times;
        times.reserve(count);
        std::deque<Clock::time_point> due_times;  // of unanswered requests
        std::size_t sent = 0, refused = 0;
        std::uint64_t idle_checks = 0;
        const auto start = Clock::now();
        while (times.size() + refused < count) {
            if (sent < count) {
                const auto due = start + std::chrono::duration_cast<Clock::duration>(
                                             gap * static_cast<double>(sent));
                if (Clock::now() >= due) {
                    if (exchange_.try_send(request_for(events_[next_++]))) {
                        due_times.push_back(due);
                    } else {
                        ++refused;
                    }
                    ++sent;
                }
            }
            Reply reply{};
            while (exchange_.try_receive(reply)) {
                idle_checks = 0;
                if (!is_final(reply)) continue;
                times.push_back(Nanoseconds(Clock::now() - due_times.front()).count());
                due_times.pop_front();
            }
            if (++idle_checks % 1'000'000 == 0 && !exchange_.other_is_running()) {
                fail("the exchange died");
            }
        }
        std::printf("%s-refused %.2f %%\n", name.c_str(),
                    100.0 * static_cast<double>(refused) / static_cast<double>(count));
        if (!times.empty()) print(name, std::move(times));
    }

    void stop() {
        if (!exchange_.send({0, 0, 0, Side::buy, RequestKind::stop})) fail("the exchange died");
    }

private:
    void ask(const Event& event) {
        Reply reply{};
        if (!exchange_.send(request_for(event))) fail("the exchange died");
        do {
            if (!exchange_.receive(reply)) fail("the exchange died");
        } while (!is_final(reply));
        if (reply.id != event.order.id) fail("wrong answer");
    }

    std::vector<Event> events_ = make_flow(1, 2'000'000, false);
    std::size_t next_ = 0;
    ConnectionToExchange exchange_;
};

int main() try {
    const std::string name = "mx-bench-" + std::to_string(getpid());
    if (fork() == 0) {
        FastEngine engine(kExchangeLimits);
        ConnectionToTrader trader(name);
        _exit(serve(engine, trader) ? EXIT_SUCCESS : EXIT_FAILURE);
    }
    Bench bench(name);
    bench.one_at_a_time_in_batches(200);
    bench.one_at_a_time(200'000);
    bench.steady_rate("1M/s", 500'000, 1e6);
    bench.steady_rate("5M/s", 1'000'000, 5e6);
    bench.stop();
    int status = 0;
    if (wait(&status) == -1 || status != 0) fail("the exchange failed");
    unlink(("/tmp/" + name + ".lock").c_str());
} catch (const std::exception& error) {
    fail(error.what());
}
