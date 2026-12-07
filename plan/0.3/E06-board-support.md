# 0.3:E6: Board support (`ptbsp`)

**Status:** Completed (2026-12-06) -- moved forward from 0.5:E1 by the user: the parts that need no compiler; T1-T4 built 2026-12-04 to 2026-12-06, `ptbsp`'s first version

## Goal

`ptbsp`'s first version: from a processor and a board (the system and board layers,
E1.T1 and E1.T3) it writes, in assembly that ptasm assembles, everything a program needs
to start on that board. 0.3's emulators need it before any compiler exists (0.4): a test
program and a generated board must agree on the memory map and the reset sequence, and
written once from the same files, they can't drift apart.

`ptbsp` is a writer of its own beside `ptasm`, `ptsim` and `ptllvm`, sharing `libptasm`
(statically linked), and writes source files a project builds. It lives in this repo
(`src/ptbsp/`), with its own ARCH element and ctest label, and its specification in
`docs/SPEC-ptbsp.md` (0.3's design pass, E8.T1).

## Tickets

- T1: The linker script -- Completed (2026-12-04) -- design agreed 2026-12-04 (Q59-Q68); built in 3 steps the same day (estimate 1.5 days, actual 1); `ptbsp BOARD -o DIR` and its `link.ld` for both boards, linked by GNU ld and ld.lld
- T2: Start-up code -- Completed (2026-12-05) -- design agreed 2026-12-05 (Q1-Q12); built in 6 steps the same day (estimate 2-2.5 days, actual 1; steps 2 and 3 by smaller-model helpers, reviewed); `$` in names, `.weak`, the reset entry, `start.asm` for OR1K and RV32I, run on QEMU from reset with mains in assembly and C
- T3: The vector table and trap entry -- Completed (2026-12-06) -- design agreed 2026-12-05 (Q1-Q12); built in 4 steps (estimate 1.5-2 days, actual 1; steps 3 and 4 by smaller-model helpers, reviewed); `board.inc`, a trap entry for OR1K and RV32I, and on QEMU a timer interrupt, an unhandled trap, a syscall and a handler in C on each
- T4: `ptbsp`'s qualification -- Completed (2026-12-06) -- design agreed 2026-12-06 (Q1-Q6); built in 4 steps the same day (estimate 1.5-2 days, actual 0.5); the `_exit` status clamped to the code's width, REQ-20 split into REQ-20 to REQ-22, UC5 with B1-B6 and AoU-15 and AoU-16, and the validation kit's `--board`

## What it writes

- **The linker script**, from the board's memory map (`memory.x` for Rust comes with
  0.5);
- **start-up code:** the reset entry, the stack, clearing `.bss`, copying `.data`, then a
  call to `main` and a stop the emulator sees;
- **the interrupt vector table and trap entry**, from the system file's exceptions:
  registers saved by the ABI's rules, a handler called by name, a weak default.

OR1K first, then RV32I, each on QEMU's existing boards described by a board file
(0.3.1), then on the generated QEMU and Renode boards (0.3.2, 0.3.3).

## Done when

An assembly program, assembled by ptasm with `ptbsp`'s output and linked, runs on QEMU's
board for OR1K and RV32I with no hand-written start-up or linker script, and an
interrupt reaches its handler.

What needs a compiler (a C library's port layer, `setjmp` and a context switch, the Rust
runtime crate) stays in 0.5, the runtimes. Which C library, if any (newlib, picolibc, or
none), is a design conversation at the end of 0.3.1, written up as a 0.5 Ticket.
