# 0.3:E20: RISC-V for the Ibex baseline

**Status:** Assigned (2026-12-02) -- approved by the user

**Track:** core

**Was:** 0.3:E3

## Goal

Ibex, a small open RISC-V core with RTL, as the first CPU checked three ways: the
generated QEMU and Renode models (E1, E2) and its RTL (E2.A3) run the same programs to
the same states. RV32I needs the instruction sets Ibex has, each with semantics.

**From 0.3:E18.T62's F10:** ptsim promises 16-bit instructions that no CPU it is tested on
has. This Epic adds its CPU to the three-way check, and the set of CPUs ptsim is tested
on, to demo and verify the whole system, is selected then.
Selected (0.3:E20.T88; the user, 2026-12-23): Ibex, then mor1kx (OR1K), then VexRiscv;
Ibex's three ways are E19.T27 and T89, the overnight batch T90, in 0.3.5 after T94's
research session on the CPU test set.

## Tickets

- E20.T28: The `m` model -- Completed (2026-12-24) -- the m and virt models; MUL to REMU as GNU as and llvm-mc, their edge cases on the tester, stock QEMU and riscv32a
- E20.T29: The `c` model -- Completed (2026-12-25) -- 2026-12-25; the commit check passed
- E20.T30: The `ibex` model -- Completed (2026-12-25) -- 2026-12-25
- E20.T31: riscv-opcodes as a check -- Assigned (2026-12-02) -- after E1 and E2
- E20.T88: The CPUs with RTL to check against -- Completed (2026-12-23) -- the CPUs chosen with the user; T27 and T89-T93 written
- E20.T89: Ibex built from its source and run alone under Verilator -- Assigned (2026-12-23) -- for 0.3.5, after T94's research session
- E20.T90: The RTL checks overnight, and a rotating spot check at commit -- Assigned (2026-12-23) -- for 0.3.5, after T94's research session
- E20.T91: mor1kx as OR1K's RTL reference -- Assigned (2026-12-23) -- after Ibex's checks, in a later release
- E20.T92: VexRiscv as a second RISC-V RTL reference -- Assigned (2026-12-23) -- after Ibex's checks, in a later release
- E20.T93: Verilator in the tools, at the version Ibex names -- Completed (2026-12-24) -- Verilator 5.054 in the tools, found as PTASM_VERILATOR; Ibex's simple_system runs on it
- E20.T94: A research session: the optimal CPU test set -- Completed (2026-12-24) -- the session held: Ibex, VexRiscv and mor1kx stay; one Verilator 5; spikes T98-T102 queued
- E20.T96: Mixed instruction widths in ptsim -- Completed (2026-12-25) -- 2026-12-25; ptsim's targets run RV32I with C
- E20.T98: openMSP430 under Verilator 5, a spike -- Completed (2026-12-24) -- openMSP430 runs under Verilator 5 with a per-instruction state; Renode's MSP430X departs from the manual; T103 follows
- E20.T99: ao486 (the MiSTer fork) under Verilator 5, a spike -- Completed (2026-12-24) -- the report merged; ao486 taken as T104
- E20.T100: Oracles for the 8051, or another small old CPU, a search -- Completed (2026-12-24) -- the report merged; the Z80 chosen, its spike T105
- E20.T101: One new ISA for the test set, a selection spike -- Completed (2026-12-24) -- the report merged; SPARC V8 chosen
- E20.T103: openMSP430 as MSP430's RTL reference -- Completed (2026-12-25) -- 2026-12-25; the commit check passed
- E20.T104: ao486 as I386's RTL reference -- Completed (2026-12-25) -- 2026-12-25; the commit check passed
- E20.T105: The Z80 under two assemblers, a simulator and its RTL, a spike -- Completed (2026-12-25) -- 2026-12-25; the report accepted
- E20.T106: Compression: a base instruction written as its C form -- Completed (2026-12-25) -- 2026-12-25; RV32I's base instructions compress as llvm-mc's
- E20.T107: Sail's RISC-V model as a fourth reference, a spike -- Completed (2026-12-25) -- 2026-12-25; Sail works as a fourth reference; adding it is the user's choice
- E20.T110: Sail checks RV32I's semantics programs as a fourth reference -- Completed (2026-12-25) -- 2026-12-25; the commit check passed
- E20.T122: RISC-V's far branches and jal f -- Assigned (2026-12-25) -- for 0.3.5
- E20.T123: RISC-V's missing short forms -- Assigned (2026-12-25) -- for 0.3.5

