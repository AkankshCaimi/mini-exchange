# make        build everything
# make test   run every test
# make tsan   run the two-thread test under ThreadSanitizer
# make broken show ThreadSanitizer catching a deliberately broken queue
# make bench  run the benchmark 10 times, report median and spread

CXX      ?= c++
CXXFLAGS := -std=c++20 -O2 -g -Wall -Wextra -Wpedantic -Iinclude -I. -pthread
TSAN     := -fsanitize=thread
RUNS     ?= 10

HEADERS := $(wildcard include/*.hpp experiments/*.hpp tests/*.hpp)
TESTS   := $(patsubst tests/%.cpp,build/%,$(wildcard tests/*_test.cpp))
BENCHES := $(patsubst bench/%.cpp,build/%,$(wildcard bench/*_bench.cpp))

.PHONY: all test tsan broken bench clean
all: $(TESTS) $(BENCHES)

build/%: tests/%.cpp $(HEADERS) Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

build/%: bench/%.cpp $(HEADERS) Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

build/tsan/%: tests/%.cpp $(HEADERS) Makefile
	@mkdir -p build/tsan
	$(CXX) $(CXXFLAGS) $(TSAN) $< -o $@

# ipc_test starts these two programs.
build/ipc_test: build/ipc_sender build/ipc_receiver

test: $(TESTS)
	@for t in $(TESTS); do echo "== $$t"; $$t || exit 1; done

tsan: build/tsan/queue_stress_test
	$< 1000000

broken: build/tsan/broken_queue
	@if $< 1000000 > build/broken.log 2>&1; \
	then echo "the broken queue was NOT caught"; exit 1; \
	else grep -m1 -E "WARNING: ThreadSanitizer|FAIL" build/broken.log; \
	     echo "the broken queue was caught, as it should be (build/broken.log)"; fi

bench: $(BENCHES)
	@for b in $(BENCHES); do scripts/bench.sh $$b $(RUNS); done

clean:
	rm -rf build
