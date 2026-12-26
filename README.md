# Mini Exchange

A small stock exchange in C++20. One program, the trader, sends buy and sell
orders. Another, the exchange, matches them by price, then time. They talk through
two lock-free queues in shared memory.

```
trader  --- orders and cancels --->  [ queue ]  --->  exchange
   ^                                                     |
   '-----------  [ queue ]  <--- trades and answers -----'
```

## Run it

Needs `make` and a C++20 compiler (Apple Clang, Clang or GCC). Nothing to install.

| Command | What it does |
| --- | --- |
| `make run` | Runs the exchange and a trader together. The trader checks 2 million answers |
| `make test` | Unit tests, then 100 million messages between two threads, and between two programs. Then 3 million random orders through both engines, comparing every trade, and the whole exchange, including when it is flooded or killed |
| `make tsan` | The two-thread test under ThreadSanitizer |
| `make asan` | The engine tests with memory and undefined behaviour checks |
| `make broken` | Weakens the queue's memory ordering and shows the race being caught |
| `make bench` | Runs the benchmark 10 times and reports the median and spread |

## Where things are

- `src/`: the exchange and trader programs
- `include/protocol.hpp`, `include/serve.hpp`: what the two programs say to each other
- `include/fast_engine.hpp`: the matching engine, with limit orders and cancels
- `include/simple_engine.hpp`: a plainer engine that it is checked against
- `include/spsc_queue.hpp`: the lock-free queue, one producer and one consumer
- `include/connection.hpp`: joins two programs with a queue each way, and notices if one dies
- `include/shared_memory.hpp`, `include/presence.hpp`: what the connection is built from
- `include/mutex_queue.hpp`: the mutex version it is compared with
- `experiments/`: the two earlier lock-free versions, kept so each speed-up can be measured on its own
- `tests/`, `bench/`, `scripts/`: checks and timing

## Who wrote what

Claude Code wrote the code, tests and scripts in this repository.
