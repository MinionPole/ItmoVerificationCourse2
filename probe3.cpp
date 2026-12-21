#include "huffman/dut.hpp"
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <tuple>
#include <vector>

using u64 = std::uint64_t;

struct HostMem {
    std::map<u64, u64> words;
    std::vector<std::tuple<bool, u64, u64, u64>> log;
    huffman::Dut* dut = nullptr;
    static u64 read(void* p, u64 addr) {
        auto* s = static_cast<HostMem*>(p);
        u64 v = s->words.count(addr) ? s->words[addr] : 0;
        s->log.emplace_back(false, addr, v, s->dut ? s->dut->cycles() : 0);
        return v;
    }
    static void write(void* p, u64 addr, u64 val) {
        auto* s = static_cast<HostMem*>(p);
        s->words[addr] = val;
        s->log.emplace_back(true, addr, val, s->dut ? s->dut->cycles() : 0);
    }
};

int main() {
    std::cout << "=== 1. ENCODE WITH +8 WORKAROUND ===\n";
    {
        huffman::Dut dut;
        HostMem mem;
        mem.dut = &dut;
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
        dut.write64(0x20, 1);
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
        std::cout << "  out[0]=0x" << std::hex << std::setw(16) << std::setfill('0') << mem.words[outBase]
                  << " (exp 0x4c9c000000000000) out_bcnt=" << std::dec << dut.read64(0x138) << " (exp 13)\n";
        for (auto& [w, a, v, c] : mem.log)
            if (w) std::cout << "  WR addr=0x" << std::hex << a << " val=0x" << v << std::dec << "\n";
    }

    std::cout << "\n=== 2. DECODE WITH WORKAROUNDS ===\n";
    {
        huffman::Dut dut;
        HostMem mem;
        mem.dut = &dut;
        dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);
        const u64 decBase = 0x20002000ULL;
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

        dut.write64(0x28, decBase ^ 0x8ULL);
        dut.write64(0x30, 258);
        dut.write64(0x20, 0);
        dut.write64(0x140, outBase);
        dut.write64(0x148, 8);
        dut.write64(0x100, 3);
        dut.write64(0x220, inBase);
        dut.write64(0x228, 1);
        dut.write64(0x258, 13);
        dut.write64(0x200, 3);
        for (int i = 0; i < 2000; ++i) {
            if (dut.read64(0x108) == 0 && dut.read64(0x208) == 0) break;
            dut.tick(1);
        }
        std::cout << "  out[0]=0x" << std::hex << std::setw(16) << std::setfill('0') << mem.words[outBase]
                  << " (exp 0x6162616361626164) out_bcnt=" << std::dec << dut.read64(0x138) << " (exp 63)\n";
    }

    std::cout << "\n=== 3. TABLE BUILDER WITH +8 WORKAROUND ===\n";
    {
        huffman::Dut dut;
        HostMem mem;
        mem.dut = &dut;
        dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);
        const u64 trainBase = 0x20030000ULL;
        mem.words[trainBase + 8] = 0x6162616361626164ULL;

        dut.write64(0x00, 1);
        dut.write64(0x00, 0);
        for (int i = 0; i < 2000 && dut.read64(0x08) != 0; ++i) dut.tick(1);
        dut.write64(0x320, trainBase);
        dut.write64(0x328, 1);
        dut.write64(0x358, 63);
        dut.write64(0x300, 3);
        for (int i = 0; i < 5000; ++i) {
            if (dut.read64(0x308) == 0 && dut.read64(0x08) == 0) break;
            dut.tick(1);
        }
        u64 root = dut.read64(0x10);
        std::cout << "  root=" << root << "\n";
        for (char c : {'a', 'b', 'c', 'd'}) {
            u64 e = dut.read64(0x1000 + 8 * u64(c));
            std::cout << "  enc['" << c << "']: len=" << (e >> 58)
                      << " code=0x" << std::hex << (e & ((1ULL << 58) - 1)) << std::dec << "\n";
        }
        for (u64 n : {u64('a'), u64('b'), u64('c'), u64('d'), u64(256), u64(257), root}) {
            std::cout << "  dec[" << n << "] = 0x" << std::hex << std::setw(16) << std::setfill('0')
                      << dut.read64(0x2000 + 8 * n) << std::dec << "\n";
        }
    }
    return 0;
}