#pragma once

// Sends numbered messages from one thread to another and checks each arrival.
// Shared by the stress test and the benchmark, so both check the same thing.

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <thread>

#include "wait.hpp"

// Eight copies of one number. If a reader ever sees a half-written message,
// the copies disagree.
struct Message {
    std::array<std::uint64_t, 8> words;
};
static_assert(sizeof(Message) == 64);

inline Message make_message(std::uint64_t number) {
    Message message;
    message.words.fill(number);
    return message;
}

struct TransferResult {
    std::uint64_t torn = 0;          // copies inside one message disagreed
    std::uint64_t out_of_order = 0;  // whole message, but not the next number
    std::uint64_t left_over = 0;     // still queued after the last one expected
    double seconds = 0;

    bool ok() const { return torn == 0 && out_of_order == 0 && left_over == 0; }
};

template <typename Queue>
TransferResult transfer(std::uint64_t count) {
    // On the heap: the queue holds its slots inline, so it can be large.
    auto queue = std::make_unique<Queue>();
    TransferResult result;

    const auto start = std::chrono::steady_clock::now();
    std::thread producer([&] {
        for (std::uint64_t i = 0; i < count; ++i) push(*queue, make_message(i));
    });

    Message message{};
    for (std::uint64_t i = 0; i < count; ++i) {
        pop(*queue, message);
        // Fold all the differences together rather than branching on each word.
        std::uint64_t difference = 0;
        for (std::uint64_t word : message.words) difference |= word ^ message.words[0];
        if (difference != 0) {
            ++result.torn;
        } else if (message.words[0] != i) {
            ++result.out_of_order;
        }
    }
    result.seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

    producer.join();
    while (queue->try_pop(message)) ++result.left_over;
    return result;
}
