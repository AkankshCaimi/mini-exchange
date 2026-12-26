# make        build everything
# make test   run every test
# make bench  run the benchmark 10 times, report median and spread

CXX      ?= c++
CXXFLAGS := -std=c++20 -O2 -g -Wall -Wextra -Wpedantic -Iinclude -I. -pthread
RUNS     ?= 10

HEADERS := $(wildcard include/*.hpp experiments/*.hpp tests/*.hpp)
TESTS   := $(patsubst tests/%.cpp,build/%,$(wildcard tests/*_test.cpp))
BENCHES := $(patsubst bench/%.cpp,build/%,$(wildcard bench/*_bench.cpp))

.PHONY: all test bench clean
all: $(TESTS) $(BENCHES)

build/%: tests/%.cpp $(HEADERS) Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

build/%: bench/%.cpp $(HEADERS) Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

test: $(TESTS)
	@for t in $(TESTS); do echo "== $$t"; $$t || exit 1; done

bench: $(BENCHES)
	@for b in $(BENCHES); do scripts/bench.sh $$b $(RUNS); done

clean:
	rm -rf build
