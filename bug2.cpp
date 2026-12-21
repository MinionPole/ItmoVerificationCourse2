#include "huffman/dut.hpp"
#include <cstdint>
#include <iomanip>
#include <iostream>

using u64 = std::uint64_t;

int main() {
    huffman::Dut dut("build/bug2.vcd");
    bool fail = false;

    u64 first_diff = ~u64(0), last_diff = 0, diff_cnt = 0;

    // 1. Записываем уникальное слово в каждую из 8192 ячеек внутренней RAM
    for (u64 off = 0; off < 0x10000; off += 8) {
        dut.write64(0x10000000ULL + off, 0xa5a5000000000000ULL | off);
    }

    // 2. Перечитываем все 8192 ячейки и находим точные границы битого участка
    for (u64 off = 0; off < 0x10000; off += 8) {
        const u64 addr = 0x10000000ULL + off;
        const u64 exp  = 0xa5a5000000000000ULL | off;
        const u64 got  = dut.read64(addr);
        if (got != exp) {
            if (first_diff == ~u64(0)) first_diff = addr;
            last_diff = addr;
            diff_cnt++;
            fail = true;
        }
    }

    // 3. Делаем 4 наглядных контрольных чтения на границах (они же попадут в конец bug2.vcd!)
    std::cout << "[BUG2] RAM 0x10000ff8 (before): got=0x" << std::hex << dut.read64(0x10000ff8ULL)
              << " exp=0xa5a5000000000ff8\n";
    std::cout << "[BUG2] RAM 0x10001000 (inside): got=0x" << std::hex << dut.read64(0x10001000ULL)
              << " exp=0xa5a5000000001000\n";
    std::cout << "[BUG2] RAM 0x100017f8 (inside): got=0x" << std::hex << dut.read64(0x100017f8ULL)
              << " exp=0xa5a50000000017f8\n";
    std::cout << "[BUG2] RAM 0x10001800 (after):  got=0x" << std::hex << dut.read64(0x10001800ULL)
              << " exp=0xa5a5000000001800\n";
    std::cout << "[BUG2] diff range: 0x" << std::hex << first_diff << "..0x" << last_diff
              << " count=" << std::dec << diff_cnt << "\n";

    return fail ? 1 : 0;
}