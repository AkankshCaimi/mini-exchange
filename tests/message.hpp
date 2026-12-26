#pragma once

#include <array>
#include <cstdint>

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

// Folds all the differences together rather than branching on each word.
inline bool is_whole(const Message& message) {
    std::uint64_t difference = 0;
    for (std::uint64_t word : message.words) difference |= word ^ message.words[0];
    return difference == 0;
}
