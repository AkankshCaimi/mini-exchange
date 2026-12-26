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

#include "presence.hpp"
#include "shared_memory.hpp"
#include "spsc_queue.hpp"
#include "wait.hpp"

template <typename T, std::size_t Capacity>
class Connection {
public:
    // Waits for the other program to join.
    static Connection create(const std::string& name) {
        return Connection(name, Role::creator);
    }

    // Waits for the other program to create the connection.
    static Connection join(const std::string& name) { return Connection(name, Role::joiner); }

    // Waits for room. Returns false if the other program has died.
    bool send(const T& item) {
        SpscQueue<T, Capacity>& queue =
            role_ == Role::creator ? memory_->to_joiner : memory_->to_creator;
        return spin_while_alive([&] { return queue.try_push(item); },
                                [&] { return presence_.other_is_running(); });
    }

    // Waits for a message. Returns false if the other program has died and every
    // message it sent has been received.
    bool receive(T& item) {
        SpscQueue<T, Capacity>& queue =
            role_ == Role::creator ? memory_->to_creator : memory_->to_joiner;
        return spin_while_alive([&] { return queue.try_pop(item); },
                                [&] { return presence_.other_is_running(); });
    }

private:
    struct Layout {
        SpscQueue<T, Capacity> to_creator;
        SpscQueue<T, Capacity> to_joiner;
        std::atomic<std::uint32_t> joined{0};
    };

    Connection(const std::string& name, Role role)
        : role_(role), presence_(name, role), memory_(connect(name)) {
        if (role_ == Role::creator) {
            // Announce only now, so a program that sees us running knows that
            // the memory is new and ready.
            presence_.announce();
            wait_for([&] { return memory_->joined.load(std::memory_order_acquire) == 1; });
        } else {
            presence_.announce();
            memory_->joined.store(1, std::memory_order_release);
        }
    }

    SharedMemory<Layout> connect(const std::string& name) {
        if (role_ == Role::joiner) {
            wait_for([&] { return presence_.other_is_running(); });
            return SharedMemory<Layout>::open(name);
        }
        // Creating replaces any memory with this name, so check first that it
        // isn't in use.
        if (presence_.is_running(Role::creator)) {
            throw std::runtime_error(name + " is already in use");
        }
        return SharedMemory<Layout>::create(name);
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

    Role role_;
    Presence presence_;
    SharedMemory<Layout> memory_;
};
