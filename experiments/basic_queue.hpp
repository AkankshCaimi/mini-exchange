#pragma once

// Step 1 towards include/spsc_queue.hpp: correct, but not yet fast.
// Exactly one thread may push and exactly one other thread may pop.
//
// The two memory orders are parameters only so that tests/broken_queue.cpp can
// weaken them to relaxed and show what goes wrong.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

template <typename T, std::size_t Capacity,
          std::memory_order Observe = std::memory_order_acquire,
          std::memory_order Publish = std::memory_order_release>
class BasicQueue {
    static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0,
                  "Capacity must be a power of two");

public:
    bool try_push(const T& item) {
        const std::uint64_t tail = tail_.load(std::memory_order_relaxed);
        if (tail - head_.load(Observe) == Capacity) return false;
        slots_[tail & (Capacity - 1)] = item;
        tail_.store(tail + 1, Publish);
        return true;
    }

    bool try_pop(T& item) {
        const std::uint64_t head = head_.load(std::memory_order_relaxed);
        if (head == tail_.load(Observe)) return false;
        item = slots_[head & (Capacity - 1)];
        head_.store(head + 1, Publish);
        return true;
    }

private:
    std::atomic<std::uint64_t> head_{0};  // messages popped so far
    std::atomic<std::uint64_t> tail_{0};  // messages pushed so far
    std::array<T, Capacity> slots_{};
};
