# 0.3:E1: QEMU

**Status:** Assigned

## Goal

A QEMU CPU model from the same machine file, first by hand, then generated.

Moved from 0.2:E6 (2026-11-17), its Addenda keeping their numbers.

## Tickets

- T1: The system layer -- Assigned (2026-12-02) -- approved by the user; its design after 0.3's survey
- T2: Privileged instructions -- Assigned (2026-12-02) -- approved by the user; with T1
- T3: The board layer -- Assigned (2026-12-02) -- approved by the user; after T1

## Addenda

### A1: A prototype CPU target as a backend

**Status:** Assigned

### A2: A hand-written QEMU CPU model and board

**Status:** Completed (2026-11-17) -- done earlier, in the research
before 0.2, for OR1K: QEMU's OpenRISC target and board, built and
checked against the spec, GNU tools and the mor1kx RTL.

- **Type:** change
- **Requirements:** none: research before the plan, outside ptasm
- **Verified by:** inspection
- **Released in:** not released: done before 0.2, outside ptasm, as the reference a generated one must match

The reference the generated model (A3) must match: the same programs
give the same results on both.

### A3: A generated QEMU CPU model

**Status:** Assigned

From the machine file's semantics (0.2:E5.T1) and its system and board
layers (0.2:E5.T2).

### A4: Debugging through QEMU's GDB server

**Status:** Assigned (2026-11-16)

The generated model (A3) includes QEMU's debugger hooks: register
count, register read and write, and the target-description XML
(`gdb-xml/<cpu>.xml`), all from the register list; the register
order GDB expects comes from a file-level `debug.gdb` (its feature name
and register order; 2026-12-02), each register's DWARF number from its
`dwarf`. Checked with LLDB
(0.4:E1.A3) for a custom CPU, and with stock GDB for a CPU it already
knows.

### A5: The reference tools' known differences

**Status:** Assigned (from the survey of existing CPUs, 2026-11-17)

Where QEMU or the GNU tools differ from an architecture's spec, the
generated model follows the spec and the tests accept exactly the known
cases: QEMU's OR1K `l.sub` overflow and `l.mulu` carry, and an exception
in a delay slot losing its delay-slot flag; GNU as encoding `l.muldu` as
0xD where the spec has 0xC.

### A6: Must-be-zero and don't-care bits

**Status:** Assigned -- moved from 0.2:E3.A7, where its writer is

`unused` bits today encode as 0 and say nothing more. Split them into
`zeros` (must be zero: a decoder rejects an encoding with them set) and
`ignored` (don't care: any value decodes the same), as QEMU's decoder
and a disassembler need. Both encode as 0 and count toward bit
coverage; `unused` stays, read as `zeros`, so the 0.1 files load.

### A7: Atomics in the vocabulary

**Status:** Assigned -- moved from 0.2:E5.A5, where its writer is

Load-linked and store-conditional (OR1K's `l.lwa`/`l.swa`, RISC-V's
`LR`/`SC`) and fences as operations of their own, in place of E5.T1's
helpers for them, so a compiler can lower C11 atomics from the
semantics.

### A8: Delay-slot annulment

**Status:** Assigned -- moved from 0.2:E5.A6, where its writer is

A branch whose delay-slot instruction runs only when it's taken
(SPARC's `be,a`), beside E5.T1's `delaySlot`: written on the
instruction, and in the semantics' control flow.

### A9: Misaligned access per model

**Status:** Assigned -- moved from 0.2:E5.A7, where its writer is

Whether a model traps on a misaligned load or store, or performs it
(slowly or not), on E5.T2's models: a compiler emits misaligned
accesses only where they're fast, and an emulator must trap where the
chip does.

### A10: RV32I and OR1K as TCG

**Status:** Assigned -- moved from 0.2:E5.A1, where its writer is

From 0.2:E5.A1, whose machine-file half 0.2.2 did: both targets, every
instruction, generated as QEMU's TCG from their machine files and
checked against the hand-written models (A2) and QEMU's own.
