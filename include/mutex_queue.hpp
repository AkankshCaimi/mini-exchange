#pragma once

// A fixed-size queue protected by a mutex. It's the simple version that the
// lock-free queue is checked and measured against.

#include <array>
#include <condition_variable>
#include <cstddef>
#include <mutex>

template <typename T, std::size_t Capacity>
class MutexQueue {
public:
    // Waits, asleep, until there is room.
    void push(const T& item) {
        {
            std::unique_lock lock(mutex_);
            not_full_.wait(lock, [this] { return size_ < Capacity; });
            put(item);
        }
        not_empty_.notify_one();
    }

    // Waits, asleep, until there is an item.
    void pop(T& item) {
        {
            std::unique_lock lock(mutex_);
            not_empty_.wait(lock, [this] { return size_ > 0; });
            take(item);
        }
        not_full_.notify_one();
    }

    // Returns false at once if the queue is full.
    bool try_push(const T& item) {
        {
            std::lock_guard lock(mutex_);
            if (size_ == Capacity) return false;
            put(item);
        }
        not_empty_.notify_one();
        return true;
    }

    // Returns false at once if the queue is empty, and leaves item alone.
    bool try_pop(T& item) {
        {
            std::lock_guard lock(mutex_);
            if (size_ == 0) return false;
            take(item);
        }
        not_full_.notify_one();
        return true;
    }

private:
    // Both are called with the mutex held.
    void put(const T& item) {
        slots_[(first_ + size_) % Capacity] = item;
        ++size_;
    }

    void take(T& item) {
        item = slots_[first_];
        first_ = (first_ + 1) % Capacity;
        --size_;
    }

    std::mutex mutex_;
    std::condition_variable not_empty_;
    std::condition_variable not_full_;
    std::size_t first_ = 0;
    std::size_t size_ = 0;
    std::array<T, Capacity> slots_{};
};
