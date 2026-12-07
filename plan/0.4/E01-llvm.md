# 0.4:E1: LLVM

**Status:** Assigned

## Goal

An LLVM backend from the same machine file, first by hand, then generated.

Moved from 0.2:E7 (2026-11-17), its Addenda keeping their numbers.

## Addenda

### A1: A hand-written LLVM backend

**Status:** Completed (2026-11-17) -- done earlier, before 0.2, for
OR1K: the LLVM 6 OpenRISC backend, ported to LLVM 20, its output
matching GNU binutils (64 of 64 cases at `-O2` and `-O2 -fPIC`).

- **Type:** change
- **Requirements:** none: research before the plan, outside ptasm
- **Verified by:** inspection
- **Released in:** not released: done before 0.2, outside ptasm, as the reference a generated one must match

C and C++, with inline assembly. The reference the generated backend
(A2) must match, and its output can now run on the OR1K emulators
(0.3).

### A2: A generated LLVM backend

**Status:** Assigned

### A3: LLDB for a generated backend

**Status:** Assigned (2026-11-16)

LLDB is the intended debugger for custom CPUs (`ROADMAP.md`'s Goals):
it disassembles through the LLVM MC layer, so A2's backend supplies
that part. It still needs an ABI plugin for unwinding, generated from
the machine file's `abi` block, and connects to QEMU's and Renode's
GDB servers (0.3:E1.A4, 0.3:E2.A2). How much LLDB hard-codes per
architecture is to be checked first.

### A4: Clang's identity for a target

**Status:** Assigned (from the survey of existing CPUs, 2026-11-17)

What clang needs to know a target by: its predefined macros
(`__or1k__`), its default model and features, and the target triple's
spelling, from the machine file.

### A5: Register classes and tied operands

**Status:** Assigned -- moved from 0.2:E1.A6, where its writer is

The rest of A2's scope. **Register classes**: named sets of registers a
form takes (x86's `GR8`/`GR32`, RISC-V C's `x8`-`x15`), beyond a word's
width and the named registers A2 built. **Tied operands**: a
two-address form whose destination is also a source (x86's `add %ebx,
%eax`, `eax += ebx`), which LLVM's writer needs as `$dst = $src1`
(worked out from the semantics' roles where it can be). Neither changes
what ptasm assembles today; both are for the writers (0.3, 0.4).

### A6: The ABI's compiler detail

**Status:** Assigned -- moved from 0.2:E5.A4, where its writer is

What a compiler's calling convention needs beyond E5.T1's `abi`
block, each checked against GCC's output: C types' sizes and alignments
(the LLVM data layout, and `rustc`'s target specification), 64-bit
argument pairs (consecutive or even-aligned, split or wholly on the
stack), variadic arguments, aggregates (in registers up to a size, or
by reference), struct return, the stack's argument slots, the frame
layout, the exception-handling data registers and `va_list`. Machine
file content for 0.4's `ptllvm`.

### A7: RV32I and OR1K as TableGen

**Status:** Assigned -- moved from 0.2:E5.A1, where its writer is

From 0.2:E5.A1, whose machine-file half 0.2.2 did: both targets, every
instruction, generated as LLVM TableGen from their machine files and
checked against the hand-written backend (A1) and LLVM's own.

### A8: A register written late

**Status:** Assigned (2026-12-02) -- approved by the user

`writeDelay` on a register-list entry: a register whose new value an instruction sees
only some cycles after the write (SPARC's `%y`), for the backend's hazard recognizer.
With the first machine file that needs it.

### A9: Start-up code generated from the semantics

**Status:** Assigned (2026-12-05) -- the user, 0.3:E6.T2's Q2

`ptbsp`'s start-up code built from the machine file instead of a hand-written
template (`machines/<CPU>.start.asm`, 0.3:E6.T2): each step it needs (an address
built, a word loaded and stored, an immediate added, a compare and branch, a call, a
jump) chosen by its semantics, with the ABI's registers and the delay slots filled.
That is instruction selection, which the generated backend (A2, A7) works out; this
uses it. The hand-written templates are its oracle: the generated code must pass the
same QEMU runs (`ptbsp-run-*`). Facts the files lack today (OR1K's `r0` cleared at
reset, RISC-V's `gp` set with relaxation off) go in the system file first.
