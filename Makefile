CXX ?= g++
CXXFLAGS := -std=c++17 -O0 -g -Wall -Wextra
.PHONY: all run doctor clean
all: build/smoke
build/smoke: smoke.cpp include/huffman/dut.hpp lib/libhuffman_dut.so
	mkdir -p build
	$(CXX) $(CXXFLAGS) -Iinclude $< -Llib -lhuffman_dut -Wl,-rpath,'$$ORIGIN/../lib' -pthread -o $@
run: build/smoke
	./build/smoke
doctor:
	python3 scripts/check_environment.py
clean:
	rm -rf build
