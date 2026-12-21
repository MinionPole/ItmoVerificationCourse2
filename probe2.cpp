#include "huffman/dut.hpp"
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <vector>

using u64 = std::uint64_t;

struct MemOp {
    bool is_write;
    u64 addr;
    u64 val;
    u64 cycle;
};

struct HostMem {
    std::map<u64, u64> words;
    std::vector<MemOp> log;
    huffman::Dut* dut = nullptr;

    static u64 read(void* p, u64 addr) {
        auto* self = static_cast<HostMem*>(p);
        u64 val = 0;
        auto it = self->words.find(addr);
        if (it != self->words.end()) val = it->second;
        self->log.push_back({false, addr, val, self->dut ? self->dut->cycles() : 0});
        return val;
    }
    static void write(void* p, u64 addr, u64 val) {
        auto* self = static_cast<HostMem*>(p);
        self->words[addr] = val;
        self->log.push_back({true, addr, val, self->dut ? self->dut->cycles() : 0});
    }
    void dump(const char* title) const {
        std::cout << "--- " << title << " (" << log.size() << " ops) ---\n";
        for (size_t i = 0; i < log.size() && i < 40; ++i) {
            std::cout << "  [" << std::setw(4) << log[i].cycle << "] "
                      << (log[i].is_write ? "WR" : "RD")
                      << " addr=0x" << std::hex << log[i].addr
                      << " val=0x" << std::setw(16) << std::setfill('0') << log[i].val
                      << std::setfill(' ') << std::dec << "\n";
        }
    }
};

int main() {
    std::cout << "=== A. CSR 0x28 BIT BEHAVIOR ===\n";
    {
        huffman::Dut dut;
        for (u64 v : {u64(0x0), u64(0x8), u64(0x10), u64(0x18), u64(0x2000), u64(0x2008), u64(0xfffffffffffffff8ULL)}) {
            dut.write64(0x28, v);
            std::cout << "  wr=0x" << std::hex << v << " -> rd=0x" << dut.read64(0x28)
                      << " (xor=0x" << (v ^ dut.read64(0x28)) << ")" << std::dec << "\n";
        }
    }

    std::cout << "\n=== B. INTERNAL RAM DIFF RANGE ===\n";
    {
        huffman::Dut dut;
        u64 first = ~u64(0), last = 0, cnt = 0;
        for (u64 off = 0; off < 0x10000; off += 8) {
            dut.write64(0x10000000ULL + off, 0xdeadbeef00000000ULL | off);
        }
        for (u64 off = 0; off < 0x10000; off += 8) {
            u64 exp = 0xdeadbeef00000000ULL | off;
            u64 got = dut.read64(0x10000000ULL + off);
            if (got != exp) {
                if (first == ~u64(0)) first = 0x10000000ULL + off;
                last = 0x10000000ULL + off;
                cnt++;
            }
        }
        std::cout << "  first=0x" << std::hex << first << " last=0x" << last
                  << " count=" << std::dec << cnt << "\n";
        // Check if writing to 0x10001000 actually aliases to another address!
        for (u64 off = 0; off < 0x10000; off += 8) dut.write64(0x10000000ULL + off, 0);
        dut.write64(0x10001000ULL, 0x1122334455667788ULL);
        for (u64 off = 0; off < 0x10000; off += 8) {
            u64 v = dut.read64(0x10000000ULL + off);
            if (v != 0)
                std::cout << "  ALIAS! wr(0x10001000) appeared at 0x" << std::hex << (0x10000000ULL + off)
                          << " val=0x" << v << std::dec << "\n";
        }
    }

    std::cout << "\n=== C. ENCODE TRACE ===\n";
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
        mem.words[inBase] = 0x6162616361626164ULL;

        dut.write64(0x18, encBase);
        dut.write64(0x20, 1);
        dut.write64(0x140, outBase);
        dut.write64(0x148, 8);
        dut.write64(0x100, 3);
        dut.write64(0x220, inBase);
        dut.write64(0x228, 1);
        dut.write64(0x258, 63);
        dut.write64(0x200, 3);
        for (int i = 0; i < 300; ++i) dut.tick(1);
        mem.dump("ENCODE");
    }

    std::cout << "\n=== D. TABLE BUILDER TRACE ===\n";
    {
        huffman::Dut dut;
        HostMem mem;
        mem.dut = &dut;
        dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);
        const u64 trainBase = 0x20030000ULL;
        mem.words[trainBase] = 0x6162616361626164ULL;
        std::cout << "  after hw reset: 0x08=" << dut.read64(0x08) << "\n";
        dut.write64(0x00, 1);
        dut.tick(2);
        std::cout << "  during sw reset=1: 0x08=" << dut.read64(0x08) << "\n";
        dut.write64(0x00, 0);
        for (int i = 0; i < 200; ++i) {
            dut.tick(1);
            if (i % 50 == 49)
                std::cout << "  after sw reset +" << (i + 1) << " cyc: 0x08=" << dut.read64(0x08) << "\n";
        }
        dut.write64(0x320, trainBase);
        dut.write64(0x328, 1);
        dut.write64(0x358, 63);
        dut.write64(0x300, 3);
        for (int i = 0; i < 600; ++i) dut.tick(1);
        std::cout << "  after TB run: 0x08=" << dut.read64(0x08)
                  << " 0x308=" << dut.read64(0x308)
                  << " root(0x10)=" << dut.read64(0x10) << "\n";
        mem.dump("TB");
    }
    return 0;
}
