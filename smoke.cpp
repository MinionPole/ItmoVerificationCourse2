#include "huffman/dut.hpp"
#include <exception>
#include <iostream>
int main() {
    try {
        huffman::Dut dut("build/smoke.vcd");
        dut.write64(0x10000000, 0x0123456789abcdefULL);
        const auto actual = dut.read64(0x10000000);
        if (actual != 0x0123456789abcdefULL) {
            std::cerr << "RAM mismatch: " << std::hex << actual << '\n'; return 1;
        }
        std::cout << "MVP passed, cycles=" << dut.cycles() << '\n';
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
