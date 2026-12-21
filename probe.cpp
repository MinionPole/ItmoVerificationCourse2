#include "huffman/dut.hpp"
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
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
};

void hex_line(const std::string& label, u64 got, u64 exp) {
    std::cout << label << ": got=0x" << std::hex << std::setw(16) << std::setfill('0') << got
              << " exp=0x" << std::setw(16) << std::setfill('0') << exp
              << (got == exp ? " [OK]" : " [DIFF]") << std::dec << "\n";
}

int main() {
    std::cout << "=== 1. CSR & RESET ===\n";
    {
        huffman::Dut dut;
        for (u64 a : {0x00ULL, 0x08ULL, 0x10ULL, 0x18ULL, 0x20ULL, 0x28ULL, 0x30ULL, 0x38ULL, 0x40ULL}) {
            std::cout << "CSR[0x" << std::hex << a << "] = 0x" << dut.read64(a) << std::dec << "\n";
        }
        dut.write64(0x18, 0x20001000ULL);
        dut.write64(0x28, 0x20002000ULL);
        dut.write64(0x30, 258ULL);
        dut.write64(0x20, 1ULL);
        hex_line("CSR 0x18 RW", dut.read64(0x18), 0x20001000ULL);
        hex_line("CSR 0x28 RW", dut.read64(0x28), 0x20002000ULL);
        hex_line("CSR 0x30 RW", dut.read64(0x30), 258ULL);
        hex_line("CSR 0x20 RW", dut.read64(0x20), 1ULL);
        dut.write64(0x08, 1ULL);
        hex_line("CSR 0x08 RO", dut.read64(0x08), 0ULL);
    }

    std::cout << "\n=== 2. INTERNAL RAM PATTERNS & BOUNDS ===\n";
    {
        huffman::Dut dut;
        int diffs = 0;
        for (u64 off = 0; off < 0x10000; off += 8) {
            u64 pat = 0xa5a5000000000000ULL ^ (off * 0x0101010101ULL);
            dut.write64(0x10000000ULL + off, pat);
        }
        for (u64 off = 0; off < 0x10000; off += 8) {
            u64 pat = 0xa5a5000000000000ULL ^ (off * 0x0101010101ULL);
            u64 got = dut.read64(0x10000000ULL + off);
            if (got != pat) {
                if (diffs < 8)
                    std::cout << "RAM diff at 0x" << std::hex << (0x10000000ULL + off)
                              << " got=0x" << got << " exp=0x" << pat << std::dec << "\n";
                diffs++;
            }
        }
        std::cout << "Total RAM diffs: " << diffs << "\n";
    }

    std::cout << "\n=== 3. CODEC + DMA WITH HOST TABLES (ENCODE 'abacabad') ===\n";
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
        mem.words[inBase] = 0x6162616361626164ULL; // "abacabad"

        dut.write64(0x18, encBase); // Задать базовый адрес таблицы кодирования (CSR 0x18)
        dut.write64(0x20, 1);       // Включить режим кодирования: 1 = encode, 0 = decode (CSR 0x20)
        dut.write64(0x140, outBase);// Выходной DMA 0x100: адрес в памяти, куда писать результат (+0x40)
        dut.write64(0x148, 8);      // Выходной DMA 0x100: лимит — не более 8 слов по 64 бита (+0x48)
        dut.write64(0x100, 3);      // Выходной DMA 0x100: команда запуска передачи (+0x00)
        dut.write64(0x220, inBase); // Входной DMA 0x200: начальный адрес чтения входных данных (+0x20)
        dut.write64(0x228, 1);      // Входной DMA 0x200: прочитать 1 слово длиной 64 бита (+0x28)
        dut.write64(0x258, 63);     // Входной DMA 0x200: индекс последнего значимого бита = 63 (все 8 байт) (+0x58)
        dut.write64(0x200, 3);      // Входной DMA 0x200: команда запуска передачи (+0x00)

        for (int i = 0; i < 5000; ++i) {
            if (dut.read64(0x108) == 0 && dut.read64(0x208) == 0) break;
            dut.tick(1);
        }
        std::cout << "DMA out status=0x" << std::hex << dut.read64(0x108)
                  << " in status=0x" << dut.read64(0x208)
                  << " codec_busy=" << dut.read64(0x38)
                  << " queue=" << std::dec << dut.read64(0x40)
                  << " out_bcnt=" << dut.read64(0x138) << "\n";
        hex_line("ENC out[0]", mem.words[outBase], 0x4c9c000000000000ULL);
        for (const auto& op : mem.log) {
            if (op.is_write)
                std::cout << "  WR addr=0x" << std::hex << op.addr << " val=0x" << op.val
                          << " cyc=" << std::dec << op.cycle << "\n";
        }
    }

    std::cout << "\n=== 4. CODEC + DMA WITH HOST TABLES (DECODE 'abacabad') ===\n";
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
        mem.words[inBase] = 0x4c9c000000000000ULL;

        dut.write64(0x28, decBase);
        dut.write64(0x30, 258);
        dut.write64(0x20, 0);
        dut.write64(0x140, outBase);
        dut.write64(0x148, 8);
        dut.write64(0x100, 3);
        dut.write64(0x220, inBase);
        dut.write64(0x228, 1);
        dut.write64(0x258, 13);
        dut.write64(0x200, 3);

        for (int i = 0; i < 5000; ++i) {
            if (dut.read64(0x108) == 0 && dut.read64(0x208) == 0) break;
            dut.tick(1);
        }
        std::cout << "DMA out status=0x" << std::hex << dut.read64(0x108)
                  << " in status=0x" << dut.read64(0x208)
                  << " codec_busy=" << dut.read64(0x38)
                  << " queue=" << std::dec << dut.read64(0x40)
                  << " out_bcnt=" << dut.read64(0x138) << "\n";
        hex_line("DEC out[0]", mem.words[outBase], 0x6162616361626164ULL);
    }

    std::cout << "\n=== 5. TABLE BUILDER ('abacabad') ===\n";
    {
        huffman::Dut dut;
        HostMem mem;
        mem.dut = &dut;
        dut.setHostMemory(HostMem::read, HostMem::write, &mem, 0);
        const u64 trainBase = 0x20030000ULL;
        mem.words[trainBase] = 0x6162616361626164ULL;

        dut.write64(0x00, 1);
        dut.write64(0x00, 0);
        for (int i = 0; i < 5000 && dut.read64(0x08) != 0; ++i) dut.tick(1);
        dut.write64(0x320, trainBase);
        dut.write64(0x328, 1);
        dut.write64(0x358, 63);
        dut.write64(0x300, 3);
        for (int i = 0; i < 10000; ++i) {
            if (dut.read64(0x308) == 0 && dut.read64(0x08) == 0) break;
            dut.tick(1);
        }
        u64 root = dut.read64(0x10);
        std::cout << "TB busy=" << dut.read64(0x08) << " dma308=" << dut.read64(0x308)
                  << " root=" << root << "\n";
        for (char c : {'a', 'b', 'c', 'd'}) {
            u64 e = dut.read64(0x1000 + 8 * static_cast<u64>(c));
            std::cout << "enc['" << c << "']: len=" << (e >> 58)
                      << " code=0x" << std::hex << (e & ((1ULL << 58) - 1)) << std::dec << "\n";
        }
        for (u64 n : {u64('a'), u64('b'), u64('c'), u64('d'), u64(256), u64(257), root}) {
            std::cout << "dec[" << n << "] = 0x" << std::hex << std::setw(16) << std::setfill('0')
                      << dut.read64(0x2000 + 8 * n) << std::dec << "\n";
        }
    }
    return 0;
}
