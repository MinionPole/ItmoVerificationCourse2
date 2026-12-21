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
    std::cout << "=== 1. ENCODE SINGLE SYMBOLS & INTERNAL RAM OUT ===\n";
    for (char sym : {'a', 'b', 'c', 'd', 'z'}) {
        huffman::Dut dut;
        HostMem mem;
        dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);
        const u64 encBase = 0x20001000ULL;
        const u64 inBase  = 0x20010000ULL;
        const u64 outRam  = 0x10000000ULL; // выход во внутреннюю RAM!
        mem.words[encBase + 8 * u64(sym)] = (4ULL << 58) | 0b1011ULL; // len=4, code=0xB
        mem.words[inBase + 8] = (u64(sym) << 56);

        dut.write64(0x18, encBase);
        dut.write64(0x20, 1);
        dut.write64(0x140, outRam);
        dut.write64(0x148, 8);
        dut.write64(0x100, 3);
        dut.write64(0x220, inBase);
        dut.write64(0x228, 1);
        dut.write64(0x258, 7); // 1 байт
        dut.write64(0x200, 3);
        for (int i = 0; i < 500; ++i) {
            if (dut.read64(0x108) == 0 && dut.read64(0x208) == 0) break;
            dut.tick(1);
        }
        std::cout << "  sym='" << sym << "' out=0x" << std::hex << std::setw(16) << std::setfill('0')
                  << dut.read64(outRam) << " bcnt=" << std::dec << dut.read64(0x138) << "\n";
    }

    std::cout << "\n=== 2. DECODE WITH ALIGNED TABLE AT 0x20002008 ===\n";
    {
        huffman::Dut dut;
        HostMem mem;
        dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);
        const u64 decBase = 0x20002008ULL; // write64(0x28, 0x20002000) -> reg=0x20002008
        const u64 inBase  = 0x20010000ULL;
        const u64 outBase = 0x20020000ULL;
        mem.words[decBase + 8 * 'a'] = 0x00000000ffff0061ULL;
        mem.words[decBase + 8 * 'b'] = 0x00000000ffff0062ULL;
        mem.words[decBase + 8 * 'c'] = 0x00000000ffff0063ULL;
        mem.words[decBase + 8 * 'd'] = 0x00000000ffff0064ULL;
        mem.words[decBase + 8 * 256] = 0x0000000000630064ULL;
        mem.words[decBase + 8 * 257] = 0x0000000000620100ULL;
        mem.words[decBase + 8 * 258] = 0x0000000000610101ULL;
        mem.words[inBase + 8] = 0x4c9c000000000000ULL;

        dut.write64(0x28, 0x20002000ULL);
        dut.write64(0x30, 258);
        dut.write64(0x20, 0);
        dut.write64(0x140, outBase);
        dut.write64(0x148, 8);
        dut.write64(0x100, 3);
        dut.write64(0x220, inBase);
        dut.write64(0x228, 1);
        dut.write64(0x258, 13);
        dut.write64(0x200, 3);
        for (int i = 0; i < 500; ++i) {
            if (dut.read64(0x108) == 0 && dut.read64(0x208) == 0) break;
            dut.tick(1);
        }
        std::cout << "  DEC out[0]=0x" << std::hex << std::setw(16) << std::setfill('0') << mem.words[outBase]
                  << " (exp 0x6162616361626164) bcnt=" << std::dec << dut.read64(0x138) << " (exp 63)\n";
    }
    return 0;
}