#pragma once

// Step 2 towards include/spsc_queue.hpp: each side remembers the last position
// it saw for the other side, and looks again only when that isn't enough.
// The positions still share a cache line; the final version separates them.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

template <typename T, std::size_t Capacity>
class CachedQueue {
    static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0,
                  "Capacity must be a power of two");

public:
    bool try_push(const T& item) {
        const std::uint64_t tail = tail_.load(std::memory_order_relaxed);
        if (tail - seen_head_ == Capacity) {
            seen_head_ = head_.load(std::memory_order_acquire);
            if (tail - seen_head_ == Capacity) return false;
        }
        slots_[tail & (Capacity - 1)] = item;
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    bool try_pop(T& item) {
        const std::uint64_t head = head_.load(std::memory_order_relaxed);
        if (head == seen_tail_) {
            seen_tail_ = tail_.load(std::memory_order_acquire);
            if (head == seen_tail_) return false;
        }
        item = slots_[head & (Capacity - 1)];
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

private:
    std::atomic<std::uint64_t> head_{0};
    std::atomic<std::uint64_t> tail_{0};
    std::uint64_t seen_tail_ = 0;  // used only by the popping thread
    std::uint64_t seen_head_ = 0;  // used only by the pushing thread
    std::array<T, Capacity> slots_{};
};
