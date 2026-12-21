#pragma once
#include <cstdint>
#include <memory>
#include <string>

#if defined(__GNUC__)
#define HUFFMAN_API __attribute__((visibility("default")))
#else
#define HUFFMAN_API
#endif

namespace huffman {
// All addresses are byte addresses; accesses are aligned 64-bit transactions.
// Callbacks are invoked exactly once per completed external-memory transaction.
using HostRead = std::uint64_t (*)(void*, std::uint64_t);
using HostWrite = void (*)(void*, std::uint64_t, std::uint64_t);

class HUFFMAN_API Dut {
public:
    explicit Dut(const std::string& vcd = "");
    ~Dut();
    Dut(const Dut&) = delete;
    Dut& operator=(const Dut&) = delete;
    // Reset consumes cycles; it resets hardware, not the caller's host memory.
    void reset(unsigned cycles = 4);
    void tick(std::uint64_t cycles = 1);
    std::uint64_t read64(std::uint64_t address, std::uint64_t timeout = 100000);
    void write64(std::uint64_t address, std::uint64_t value, std::uint64_t timeout = 100000);
    // Callbacks must not recursively call this Dut. Without callbacks host memory
    // reads return zero and writes are discarded. Latency is measured in cycles.
    void setHostMemory(HostRead read, HostWrite write, void* user, unsigned latency = 0);
    std::uint64_t cycles() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
