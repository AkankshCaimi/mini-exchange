#pragma once

// Connects two programs through two queues in shared memory, one each way.
// One program creates the connection and the other joins it. They may start in
// either order.

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>

#include "presence.hpp"
#include "shared_memory.hpp"
#include "spsc_queue.hpp"
#include "wait.hpp"

// The memory both programs share.
template <typename ToCreator, typename ToJoiner, std::size_t Capacity>
struct SharedQueues {
    SpscQueue<ToCreator, Capacity> to_creator;
    SpscQueue<ToJoiner, Capacity> to_joiner;
    std::atomic<std::uint32_t> joined{0};
};

template <Role Mine, typename ToCreator, typename ToJoiner, std::size_t Capacity>
class Connection {
    static constexpr bool kCreator = Mine == Role::creator;

public:
    using Outgoing = std::conditional_t<kCreator, ToJoiner, ToCreator>;
    using Incoming = std::conditional_t<kCreator, ToCreator, ToJoiner>;

    // Waits for the other program to start.
    explicit Connection(const std::string& name) : presence_(name, Mine), memory_(connect(name)) {
        // The creator announces itself only now, so a program that sees it
        // running knows that the memory is new and ready.
        presence_.announce();
        if constexpr (kCreator) {
            wait_for([&] { return memory_->joined.load(std::memory_order_acquire) == 1; });
        } else {
            memory_->joined.store(1, std::memory_order_release);
        }
    }

    // Returns false at once if the queue is full.
    bool try_send(const Outgoing& item) { return outgoing().try_push(item); }

    // Returns false at once if there is no message.
    bool try_receive(Incoming& item) { return incoming().try_pop(item); }

    // Waits for room. Returns false if the other program has died.
    bool send(const Outgoing& item) {
        return spin_while_alive([&] { return try_send(item); }, [&] { return other_is_running(); });
    }

    // Waits for a message. Returns false if the other program has died and every
    // message it sent has been received.
    bool receive(Incoming& item) {
        return spin_while_alive([&] { return try_receive(item); },
                                [&] { return other_is_running(); });
    }

    bool other_is_running() const { return presence_.other_is_running(); }

private:
    using Shared = SharedQueues<ToCreator, ToJoiner, Capacity>;

    auto& outgoing() {
        if constexpr (kCreator) {
            return memory_->to_joiner;
        } else {
            return memory_->to_creator;
        }
    }
    auto& incoming() {
        if constexpr (kCreator) {
            return memory_->to_creator;
        } else {
            return memory_->to_joiner;
        }
    }

    SharedMemory<Shared> connect(const std::string& name) {
        if constexpr (kCreator) {
            // Creating replaces any memory with this name, so check first that
            // it isn't in use.
            if (presence_.is_running(Role::creator)) {
                throw std::runtime_error(name + " is already in use");
            }
            return SharedMemory<Shared>::create(name);
        } else {
            wait_for([&] { return other_is_running(); });
            return SharedMemory<Shared>::open(name);
        }
    }

    // Starting up isn't urgent, so sleep between tries, and give up in the end.
    template <typename Ready>
    static void wait_for(Ready ready) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!ready()) {
            if (std::chrono::steady_clock::now() > deadline) {
                throw std::runtime_error("the other program did not start");
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    Presence presence_;
    SharedMemory<Shared> memory_;
};
