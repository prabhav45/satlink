CXX ?= g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g -Iinclude -fsanitize=address,undefined
LIB = src/packet.cpp src/nodes.cpp src/simulation.cpp
HEADERS = $(wildcard include/*.hpp)

satlink: src/main.cpp $(LIB) $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ src/main.cpp $(LIB)

run_tests: tests/tests.cpp $(LIB) $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ tests/tests.cpp $(LIB)

test: run_tests
	./run_tests

clean:
	rm -rf satlink run_tests *.dSYM

.PHONY: test clean
