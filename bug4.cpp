#include "huffman/dut.hpp"
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>

using u64 = std::uint64_t;

struct HostMem {
    std::map<u64, u64> words;
    static u64 read(void* p, u64 addr) {
        auto* s = static_cast<HostMem*>(p);
        return s->words.count(addr) ? s->words[addr] : 0;
    }
    static void write(void* p, u64 addr, u64 val) {
        static_cast<HostMem*>(p)->words[addr] = val;
    }
};

int main() {
    huffman::Dut dut("build/bug4.vcd");
    bool fail = false;

    // 1. Кодирование "abacabad" с внешней таблицей (обход BUG-03 через inBase + 8)
    HostMem mem;
    dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);

    const u64 encBase = 0x20001000ULL;
    const u64 inBase  = 0x20010000ULL;
    const u64 outBase = 0x20020000ULL;

    mem.words[encBase + 8 * 'a'] = (1ULL << 58) | 0b0ULL;
    mem.words[encBase + 8 * 'b'] = (2ULL << 58) | 0b10ULL;
    mem.words[encBase + 8 * 'c'] = (3ULL << 58) | 0b110ULL;
    mem.words[encBase + 8 * 'd'] = (3ULL << 58) | 0b111ULL;
    mem.words[inBase + 8] = 0x6162616361626164ULL;

    dut.write64(0x18, encBase);
    dut.write64(0x20, 1); // encode
    dut.write64(0x140, outBase);
    dut.write64(0x148, 8);
    dut.write64(0x100, 3);
    dut.write64(0x220, inBase);
    dut.write64(0x228, 1);
    dut.write64(0x258, 63);
    dut.write64(0x200, 3);

    for (int i = 0; i < 2000; ++i) {
        if (dut.read64(0x108) == 0 && dut.read64(0x208) == 0) break;
        dut.tick(1);
    }

    const u64 got  = mem.words[outBase];
    const u64 exp  = 0x4c9c000000000000ULL;
    const u64 bcnt = dut.read64(0x138);
    std::cout << "[BUG4] ENCODE 'abacabad': got=0x" << std::hex << std::setw(16) << std::setfill('0') << got
              << " exp=0x" << exp << " out_bcnt=" << std::dec << bcnt << " (exp=13)\n";
    if (got != exp) fail = true;

    return fail ? 1 : 0;
}