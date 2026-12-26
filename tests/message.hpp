#pragma once

#include <array>
#include <cstdint>

// Eight copies of one number. If a reader ever sees a half-written message,
// the copies disagree.
struct Message {
    std::array<std::uint64_t, 8> words;
};
static_assert(sizeof(Message) == 64);

template <typename T>
T make(std::uint64_t number);

template <>
inline Message make<Message>(std::uint64_t number) {
    Message message;
    message.words.fill(number);
    return message;
}

inline std::uint64_t number_of(const Message& message) { return message.words[0]; }

// Folds all the differences together rather than branching on each word.
inline bool is_whole(const Message& message) {
    std::uint64_t difference = 0;
    for (std::uint64_t word : message.words) difference |= word ^ message.words[0];
    return difference == 0;
}

// A message can also be a single number. Apple's ThreadSanitizer doesn't check
// memory that is copied as a block, which is how a Message is copied, so it
// can't see a race on one. It does see a race on a single number.
template <>
inline std::uint64_t make<std::uint64_t>(std::uint64_t number) {
    return number;
}
inline std::uint64_t number_of(std::uint64_t message) { return message; }
inline bool is_whole(std::uint64_t) { return true; }
