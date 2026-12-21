#include "huffman/dut.hpp"
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <vector>

using u64 = std::uint64_t;

struct HostMem {
    std::map<u64, u64> words;
    std::vector<u64> read_addrs;
    static u64 read(void* p, u64 addr) {
        auto* s = static_cast<HostMem*>(p);
        s->read_addrs.push_back(addr);
        return s->words.count(addr) ? s->words[addr] : 0;
    }
    static void write(void* p, u64 addr, u64 val) {
        static_cast<HostMem*>(p)->words[addr] = val;
    }
};

int main() {
    huffman::Dut dut("build/bug3.vcd");
    bool fail = false;

    // 1. Проверка DMA обучения TableBuilder (0x300)
    {
        HostMem mem;
        dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);
        const u64 trainBase = 0x20030000ULL;
        mem.words[trainBase]     = 0x6162616361626164ULL; // слово по целевому адресу
        mem.words[trainBase + 8] = 0x7a7a7a7a7a7a7a7aULL; // соседнее слово по +8

        dut.write64(0x00, 1);
        dut.write64(0x00, 0);
        for (int i = 0; i < 2000 && dut.read64(0x08) != 0; ++i) dut.tick(1);

        dut.write64(0x320, trainBase);
        dut.write64(0x328, 1);
        dut.write64(0x358, 63);
        dut.write64(0x300, 3);

        for (int i = 0; i < 2000; ++i) {
            if (dut.read64(0x308) == 0 && dut.read64(0x08) == 0) break;
            dut.tick(1);
        }

        const u64 got_addr = mem.read_addrs.empty() ? 0 : mem.read_addrs[0];
        std::cout << "[BUG3] DMA 0x300 (0x320=0x" << std::hex << trainBase
                  << "): first RD addr=0x" << got_addr << " exp=0x" << trainBase << std::dec << "\n";
        if (got_addr != trainBase) fail = true;
    }

    // 2. Проверка входного DMA Codec (0x200)
    {
        HostMem mem;
        dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);
        const u64 inBase = 0x20010000ULL;
        mem.words[inBase]     = 0x6162616361626164ULL;
        mem.words[inBase + 8] = 0x1122334455667788ULL;

        dut.write64(0x18, 0x20001000ULL);
        dut.write64(0x20, 1);
        dut.write64(0x140, 0x20020000ULL);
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

        const u64 got_addr = mem.read_addrs.empty() ? 0 : mem.read_addrs[0];
        std::cout << "[BUG3] DMA 0x200 (0x220=0x" << std::hex << inBase
                  << "): first RD addr=0x" << got_addr << " exp=0x" << inBase << std::dec << "\n";
        if (got_addr != inBase) fail = true;
    }

    return fail ? 1 : 0;
}