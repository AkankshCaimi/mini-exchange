#pragma once

// Blocking push and pop for any queue. A queue that knows how to sleep does so;
// a lock-free queue is retried in a loop.

#include <thread>

// Tells the processor that this is a waiting loop.
inline void cpu_relax() {
#if defined(__x86_64__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    __asm__ __volatile__("yield");
#endif
}

// How many failed tries before letting another thread run. bench/wait_bench.cpp
// compares other values.
inline constexpr int kSpinsBeforeYield = 1000;
inline constexpr int kNeverYield = -1;

// Spins, because sleeping and waking costs far more than a message does. After
// a while it lets other threads run: without a core reserved for each thread,
// the waiting thread could be holding up the one it is waiting for.
template <int SpinsBeforeYield = kSpinsBeforeYield, typename Try>
void spin_until(Try attempt) {
    int spins = 0;
    while (!attempt()) {
        if constexpr (SpinsBeforeYield == kNeverYield) {
            cpu_relax();
        } else if (spins < SpinsBeforeYield) {
            ++spins;
            cpu_relax();
        } else {
            std::this_thread::yield();
            spins = 0;
        }
    }
}

template <int SpinsBeforeYield = kSpinsBeforeYield, typename Queue, typename T>
void push(Queue& queue, const T& item) {
    if constexpr (requires { queue.push(item); }) {
        queue.push(item);
    } else {
        spin_until<SpinsBeforeYield>([&] { return queue.try_push(item); });
    }
}

template <int SpinsBeforeYield = kSpinsBeforeYield, typename Queue, typename T>
void pop(Queue& queue, T& item) {
    if constexpr (requires { queue.pop(item); }) {
        queue.pop(item);
    } else {
        spin_until<SpinsBeforeYield>([&] { return queue.try_pop(item); });
    }
}
