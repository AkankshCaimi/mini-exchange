#pragma once

// A fixed-size lock-free queue for one producer and one consumer.
// Exactly one thread may push and exactly one other thread may pop.
//
// It holds no pointers and allocates nothing, so the whole object can later be
// placed in memory shared by two programs.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

// Apple M-series cache lines are 128 bytes. x86 lines are usually 64, so 128
// keeps things apart there too.
inline constexpr std::size_t kCacheLine = 128;

template <typename T, std::size_t Capacity>
class SpscQueue {
    static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0,
                  "Capacity must be a power of two");
    static_assert(std::is_trivially_copyable_v<T>,
                  "messages must be plain bytes to cross between programs");
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
                  "a hidden lock would not work between programs");

public:
    // Producer only. Returns false if the queue is full.
    bool try_push(const T& item) {
        // Only this thread writes tail_, so it needs no ordering to read it.
        const std::uint64_t tail = tail_.load(std::memory_order_relaxed);
        if (tail - seen_head_ == Capacity) {
            // Acquire pairs with the release in try_pop: once we see the new
            // head, the consumer has finished reading the slot we will reuse.
            seen_head_ = head_.load(std::memory_order_acquire);
            if (tail - seen_head_ == Capacity) return false;
        }
        slots_[tail & (Capacity - 1)] = item;
        // Release: the slot is written before the consumer can see the new tail.
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    // Consumer only. Returns false if the queue is empty, and leaves item alone.
    bool try_pop(T& item) {
        const std::uint64_t head = head_.load(std::memory_order_relaxed);
        if (head == seen_tail_) {
            // Acquire pairs with the release in try_push: once we see the new
            // tail, the message itself is visible too.
            seen_tail_ = tail_.load(std::memory_order_acquire);
            if (head == seen_tail_) return false;
        }
        item = slots_[head & (Capacity - 1)];
        // Release: we finish reading the slot before the producer can reuse it.
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

private:
    // head_ and tail_ count every message ever popped and pushed. They never
    // wrap back to zero in practice: 64 bits last centuries at a billion
    // messages a second. So full and empty are never confused, and no slot is
    // wasted telling them apart.

    // Written by the consumer.
    alignas(kCacheLine) std::atomic<std::uint64_t> head_{0};
    std::uint64_t seen_tail_ = 0;  // the consumer's last look at tail_

    // Written by the producer.
    alignas(kCacheLine) std::atomic<std::uint64_t> tail_{0};
    std::uint64_t seen_head_ = 0;  // the producer's last look at head_

    alignas(kCacheLine) std::array<T, Capacity> slots_{};
};
