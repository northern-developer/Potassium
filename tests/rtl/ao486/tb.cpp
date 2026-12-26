// ao486's core on a 1 MiB memory: the image at 0x1000, a far jump to it at the
// reset vector, an OUT to port 0xF4 ending the run (plan 0.3:E20.T104).
// cpu_export (stubs.v) prints one line of state per instruction.
#include "Vao486.h"
#include "verilated.h"
#include <cstdint>
#include <cstdio>

static uint8_t mem[1 << 20];

int main(int argc, char** argv)
{
    Verilated::commandArgs(argc, argv);
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f || fread(mem + 0x1000, 1, 0xE000, f) == 0)
        return 2;
    fclose(f);
    const uint8_t jmp[] = {0xEA, 0x00, 0x10, 0x00, 0x00}; // ljmp 0:0x1000
    for (int i = 0; i < 5; i++)
        mem[0xFFFF0 + i] = jmp[i];

    Vao486 t;
    t.a20_enable = 1;
    t.cache_disable = 0;
    unsigned rleft = 0;
    uint32_t raddr = 0;
    bool done = false;
    for (uint64_t cycle = 0; cycle < 1000000 && !done; cycle++) {
        t.rst_n = cycle > 10;
        t.clk = 0;
        t.eval();
        t.avm_waitrequest = rleft != 0;
        t.avm_readdatavalid = rleft != 0;
        if (rleft) {
            const uint32_t a = (raddr << 2) & 0xFFFFF;
            t.avm_readdata = mem[a] | mem[a + 1] << 8 | mem[a + 2] << 16 | (uint32_t)mem[a + 3] << 24;
        }
        t.eval();
        const bool rd = t.avm_read && !t.avm_waitrequest;
        // Writes are single beats; burstcount is not valid for them.
        if (t.avm_write && !t.avm_waitrequest) {
            const uint32_t a = (t.avm_address << 2) & 0xFFFFF;
            for (int i = 0; i < 4; i++)
                if (t.avm_byteenable >> i & 1)
                    mem[a + i] = t.avm_writedata >> (8 * i);
        }
        const bool iow = t.io_write_do && !t.io_write_done;
        const bool ior = t.io_read_do && !t.io_read_done;
        const uint32_t port = t.io_write_address;
        const uint32_t next_address = t.avm_address;
        const unsigned burst = t.avm_burstcount;
        t.clk = 1;
        t.eval();
        if (rleft) {
            raddr++;
            rleft--;
        }
        if (rd) {
            raddr = next_address;
            rleft = burst;
        }
        t.io_write_done = iow;
        t.io_read_done = ior;
        t.io_read_data = 0;
        done = iow && t.rst_n && port == 0xF4;
    }
    t.final();
    return done ? 0 : 1;
}
