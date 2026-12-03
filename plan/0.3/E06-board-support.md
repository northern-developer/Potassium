# 0.3:E6: Board support (`ptbsp`)

**Status:** Assigned (2026-12-02) -- moved forward from 0.5:E1 by the user: the parts that need no compiler

## Goal

`ptbsp`'s first version: from a processor and a board (the system and board layers,
E1.T1 and E1.T3) it writes, in assembly that ptasm assembles, everything a program needs
to start on that board. 0.3's emulators need it before any compiler exists (0.4): a test
program and a generated board must agree on the memory map and the reset sequence, and
written once from the same files, they can't drift apart.

`ptbsp` is a writer of its own beside `ptasm`, `ptsim` and `ptllvm`, sharing `libptasm`
(statically linked), and writes source files a project builds.

## What it writes

- **The linker script**, from the board's memory map (`memory.x` for Rust comes with
  0.5);
- **start-up code:** the reset entry, the stack, clearing `.bss`, copying `.data`, then a
  call to `main` and a stop the emulator sees;
- **the interrupt vector table and trap entry**, from the system file's exceptions:
  registers saved by the ABI's rules, a handler called by name, a weak default.

OR1K first, then RV32I (Ibex), each on QEMU's existing boards described by a board file
(0.3.1), then on the generated QEMU and Renode boards (0.3.2, 0.3.3).

## Done when

An assembly program, assembled by ptasm with `ptbsp`'s output and linked, runs on QEMU's
board for OR1K and RV32I with no hand-written start-up or linker script, and an
interrupt reaches its handler.

What needs a compiler (a C library's port layer, `setjmp` and a context switch, the Rust
runtime crate) stays in 0.5, the runtimes.
