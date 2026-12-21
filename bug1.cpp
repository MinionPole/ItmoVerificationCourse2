#include "huffman/dut.hpp"
#include <cstdint>
#include <iomanip>
#include <iostream>

using u64 = std::uint64_t;

int main() {
    huffman::Dut dut("build/bug1.vcd");
    bool fail = false;

    const u64 after_reset = dut.read64(0x28);
    std::cout << "[BUG1] CSR 0x28 after reset: got=0x" << std::hex << after_reset << " exp=0x0\n";
    if (after_reset != 0x0ULL) fail = true;

    for (u64 val : {0x0ULL, 0x8ULL, 0x2000ULL, 0x20002000ULL}) {
        dut.write64(0x28, val);
        const u64 got = dut.read64(0x28);
        std::cout << "[BUG1] write64(0x28, 0x" << std::hex << val << ") -> read64(0x28)=0x"
                  << got << " (exp=0x" << val << ", xor=0x" << (val ^ got) << ")\n";
        if (got != val) fail = true;
    }

    // Контрольная проверка соседнего CSR 0x18 (encodeTableBase)
    dut.write64(0x18, 0x20002000ULL);
    const u64 ctrl = dut.read64(0x18);
    std::cout << "[BUG1] control CSR 0x18: got=0x" << std::hex << ctrl << " exp=0x20002000\n";
    if (ctrl != 0x20002000ULL) fail = true;

    return fail ? 1 : 0;
}