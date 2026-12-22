# 0.3:E18: QEMU

**Status:** Assigned

**Track:** export-targets

## Goal

The open items of 0.3:E1, under a number unique in the project; its goal and history stay there.

## Tickets

- E18.T44: The system layer -- In progress (2026-12-04) -- step 2's spaces, `reg()` and `number()` built; step 3's system file, its loader and OR1K's file built; the tester takes exceptions from it, checked against QEMU; RISC-V's system file (step 4) built and checked against QEMU: the recorded steps are done; "Done when" waits on the generated QEMU model (A3)
- E18.T16: A prototype CPU target as a backend -- Assigned
- E18.T17: A generated QEMU CPU model -- Completed (2026-12-13) -- the design round: a new target, `or1ka`, beside QEMU's own as the oracle; split into T20, T57-T60, T18, T19 and T24
- E18.T18: Debugging through QEMU's GDB server -- Completed (2026-12-21) -- debug.gdb in OR1K and RV32I; ptsim writes the target description; GDB and LLDB see or1ka and riscv32a as QEMU's own
- E18.T19: The reference tools' known differences -- Completed (2026-12-19) -- QEMU's three departures from the OR1K manual each have a program; or1ka gives the manual's results, and the check requires or1k to depart in exactly the listed registers
- E18.T20: Must-be-zero and don't-care bits -- Completed (2026-12-18) -- `zeros` and `ignored` in formats and forms, `unused` read as `zeros`; OR1K's ranges `ignored`, MSP430's `zeros`
- E18.T21: Atomics in the vocabulary -- Assigned -- moved from 0.2:E5.A5, where its writer is
- E18.T22: Delay-slot annulment -- Assigned -- moved from 0.2:E5.A6, where its writer is
- E18.T23: Misaligned access per model -- Assigned -- moved from 0.2:E5.A7, where its writer is
- E18.T24: RV32I and OR1K as TCG -- Completed (2026-12-19) -- riscv32a builds beside riscv32; the three-way check passes for OR1K and RV32I on all four emulators
- E18.T57: ptsim and the generated decoder -- Completed (2026-12-19) -- `ptsim qemu` writes OR1K's `insns.decode`; QEMU's decodetree reads it, and it decodes every example word as QEMU's own does; no OR1K or RV32I form is written as bytes
- E18.T58: The generated translator and CPU state -- Completed (2026-12-19) -- ptsim writes the translator and CPU state; with T60's build the OR1K semantics programs and GCC's output agree on or1ka, stock or1k and the tester, but for exceptions (T59)
- E18.T59: Exceptions, SPRs and privilege from the system file -- Completed (2026-12-21) -- exceptions, privilege and the SPRs from the system file, all programs agreeing three ways; interrupts and the SPRs' side effects are 0.3:E18.T63
- E18.T60: or1ka in QEMU's build, its board and the three-way check -- Completed (2026-12-19) -- or1ka builds beside or1k in one QEMU at 56afd82, with its board; ctest -L qemu-model runs the three-way check at release
- E18.T62: The interface, software and testing design review before 0.3.3's release -- Completed (2026-12-22) -- every finding decided and done: F1-F9, F11-F13; F10 is in E5 and E20, where its CPUs are added
- E18.T63: Interrupts and the SPRs' side effects in the generated targets -- Completed (2026-12-21) -- interrupts, the tick timer, the effects, a CLINT and PLIC of ptsim's own; the tester follows jump, levelStatus, warl
- E18.T64: The board sets the CPU's reset address -- Completed (2026-12-21) -- the board's "reset"; riscv32a starts at riscv-virt's RAM, as QEMU's own virt reaches it
- E18.T69: Man pages for ptbsp and ptsim, and installing register_qemu.py -- Unassigned

