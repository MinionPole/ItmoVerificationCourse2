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
    void dump(const char* name) {
        std::cout << "--- " << name << " (" << log.size() << " ops) ---\n";
        for (auto& [w, a, v, c] : log)
            std::cout << "  [" << std::setw(4) << c << "] " << (w ? "WR" : "RD")
                      << " addr=0x" << std::hex << a << " val=0x" << std::setw(16) << std::setfill('0') << v
                      << std::setfill(' ') << std::dec << "\n";
    }
};

int main() {
    std::cout << "=== 1. FULL LOG ENCODE (HOST TABLES) ===\n";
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
        for (int i = 0; i < 500; ++i) {
            if (dut.read64(0x108) == 0 && dut.read64(0x208) == 0) break;
            dut.tick(1);
        }
        mem.dump("ENCODE");
    }

    std::cout << "\n=== 2. FULL LOG DECODE (HOST TABLES) ===\n";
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
        for (int i = 0; i < 500; ++i) {
            if (dut.read64(0x108) == 0 && dut.read64(0x208) == 0) break;
            dut.tick(1);
        }
        std::cout << "  dma108=" << dut.read64(0x108) << " dma208=" << dut.read64(0x208)
                  << " codec_busy=" << dut.read64(0x38) << " queue=" << dut.read64(0x40) << "\n";
        mem.dump("DECODE");
    }
    return 0;
}