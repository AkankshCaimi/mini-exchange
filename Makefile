# make        build everything
# make run    run the exchange and a trader together
# make test   run every test
# make tsan   run the two-thread test under ThreadSanitizer
# make asan   run the engine tests with memory and undefined behaviour checks
# make broken show ThreadSanitizer catching a deliberately broken queue
# make bench  run the benchmark 10 times, report median and spread

CXX      ?= c++
CXXFLAGS := -std=c++20 -O2 -g -Wall -Wextra -Wpedantic -Iinclude -I. -pthread
TSAN     := -fsanitize=thread
ASAN     := -fsanitize=address,undefined -fno-sanitize-recover=all
RUNS     ?= 10

HEADERS := $(wildcard include/*.hpp experiments/*.hpp tests/*.hpp)
TESTS   := $(patsubst tests/%.cpp,build/%,$(wildcard tests/*_test.cpp))
PROGRAMS := $(patsubst src/%.cpp,build/%,$(wildcard src/*.cpp))
BENCHES := $(patsubst bench/%.cpp,build/%,$(wildcard bench/*_bench.cpp))

.PHONY: all run test tsan asan broken bench clean
all: $(PROGRAMS) $(TESTS) $(BENCHES)

build/%: tests/%.cpp $(HEADERS) Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

build/%: src/%.cpp $(HEADERS) Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

build/%: bench/%.cpp $(HEADERS) Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

build/tsan/%: tests/%.cpp $(HEADERS) Makefile
	@mkdir -p build/tsan
	$(CXX) $(CXXFLAGS) $(TSAN) $< -o $@

build/asan/%: tests/%.cpp $(HEADERS) Makefile
	@mkdir -p build/asan
	$(CXX) $(CXXFLAGS) $(ASAN) $< -o $@

# These tests start other programs.
build/exchange_test: build/exchange build/trader
build/ipc_test: build/ipc_sender build/ipc_receiver

run: build/exchange build/trader
	build/exchange mini-exchange & build/trader mini-exchange 2000000; result=$$?; wait; exit $$result

test: $(TESTS)
	@for t in $(TESTS); do echo "== $$t"; $$t || exit 1; done

tsan: build/tsan/queue_stress_test
	$< 1000000

asan: build/asan/engine_test build/asan/engine_compare_test
	build/asan/engine_test
	build/asan/engine_compare_test 200000

# If ThreadSanitizer misses this queue, a clean "make tsan" means nothing.
broken: build/tsan/broken_queue
	@$< 1000000 > build/broken.log 2>&1; \
	if grep -m1 "WARNING: ThreadSanitizer: data race" build/broken.log; \
	then echo "the broken queue was caught, as it should be (build/broken.log)"; \
	else echo "ThreadSanitizer did NOT catch the broken queue"; exit 1; fi

bench: $(BENCHES)
	@for b in $(BENCHES); do scripts/bench.sh $$b $(RUNS); done

clean:
	rm -rf build
