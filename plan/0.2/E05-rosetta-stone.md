# 0.2:E5: The Rosetta Stone

**Status:** Assigned

## Goal

One well-specified instruction set in all three of the project's planned forms -- cpu.json, LLVM TableGen and QEMU TCG -- with conversions between them.

## Tickets

- T1: Instruction semantics (micro-ops) and an ABI block -- Completed (0.2.2), 2026-11-19. Design agreed 2026-11-16, notation amended 2026-11-17 and 2026-11-18, vocabulary approved 2026-11-19; built in the eight steps below.
- T2: The machine file in layers: compiler target, processor, computer -- In progress (2026-11-18) -- the cpu layer done (`include`, `replace`, models, errors at their file, `--origins`, `--dump-machine`); widening open; the system and board layers with 0.3.
- T3: One grammar for the machine file's small languages -- Completed (0.2.1), 2026-11-18. No Python target was needed: E5.T1's tester reads the semantics in ptasm's standard spelling from `--dump-forms` (2026-11-19), so ptasm's grammar is their one parser.

## Addenda

### A1: RV32I and OR1K in every form

**Status:** Completed (0.2.2), 2026-11-19 -- the machine-file half (E5.T1): both have semantics for every instruction, an `abi` block checked against GCC, and programs checked against QEMU. The TCG half moved to 0.3:E1.A10, the TableGen half to 0.4:E1.A7.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.2

Both targets of E7 of 0.1, expressed as cpu.json, TableGen and TCG.

### A2: `--model NAME`

**Status:** Completed (0.2.4), 2026-12-01 -- polish

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.4

Proposed with E5.T2: by default ptasm accepts
every instruction of a merged machine file; `--model NAME` makes an
instruction outside that model's features an error, as GCC's and
LLVM's `-mcpu` do.

**Done:** `--model NAME` applies that model in place of the file's
`defaultModel` (the `cpuName` for the globals alone), through every
load: assembling, `-I` and `--dump-machine`. An instruction from a
model not applied is then unknown: `ptasm -m RV32I --model RV32I`
rejects `csrr`. A name that is neither a model nor the `cpuName` is an
error listing the file's models. SPEC §1 and §6.1, the man page.

## Constraints

- **Debuggers**: what the machine file adds
  here must also serve debugging under QEMU and Renode, with LLDB as
  the intended debugger. The `abi` block names the stack pointer, frame
  pointer and return-address register that unwinding needs, and the
  machine file names a breakpoint instruction (RV32I's `EBREAK`) for
  software breakpoints. Debugger and DWARF register numbers belong on
  the register list (E1.T1's forward-compatibility notes).

### A3: `libptasm`, the machine file as a library

**Status:** Completed (0.2.1), 2026-11-18: the CMake target
`ptasm-lib` (`libptasm.a`) holds `src/cpu/` and `Diagnostics`, which
depend on nothing else here; `ptasm-core` links it publicly.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.1

Today everything is one static library, `ptasm-core`, under a thin
`ptasm` executable. Split out `libptasm`: what reads and checks the
machine file (its layers, the grammar for its small languages, the
semantics and the facts worked out from them), which `ptasm`, `ptsim`
(0.3) and `ptllvm` (0.4) all link, statically. The assembler and the
object writers stay `ptasm`'s. No change in behavior.

### A4: The ABI's compiler detail

**Status:** Dropped (2026-11-23) -- moved to 0.4:E1.A6, where its writer is.

What a compiler's calling convention needs beyond E5.T1's `abi`
block, each checked against GCC's output: C types' sizes and alignments
(the LLVM data layout, and `rustc`'s target specification), 64-bit
argument pairs (consecutive or even-aligned, split or wholly on the
stack), variadic arguments, aggregates (in registers up to a size, or
by reference), struct return, the stack's argument slots, the frame
layout, the exception-handling data registers and `va_list`. Machine
file content for 0.4's `ptllvm`.

### A5: Atomics in the vocabulary

**Status:** Dropped (2026-11-23) -- moved to 0.3:E1.A7, where its writer is.

Load-linked and store-conditional (OR1K's `l.lwa`/`l.swa`, RISC-V's
`LR`/`SC`) and fences as operations of their own, in place of E5.T1's
helpers for them, so a compiler can lower C11 atomics from the
semantics.

### A6: Delay-slot annulment

**Status:** Dropped (2026-11-23) -- moved to 0.3:E1.A8, where its writer is.

A branch whose delay-slot instruction runs only when it's taken
(SPARC's `be,a`), beside E5.T1's `delaySlot`: written on the
instruction, and in the semantics' control flow.

### A7: Misaligned access per model

**Status:** Dropped (2026-11-23) -- moved to 0.3:E1.A9, where its writer is.

Whether a model traps on a misaligned load or store, or performs it
(slowly or not), on E5.T2's models: a compiler emits misaligned
accesses only where they're fast, and an emulator must trap where the
chip does.

### A8: Pretty-printing a machine file

**Status:** Completed (0.2.4), 2026-12-01 -- polish

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_machine_file
- **Released in:** 0.2.4

`ptasm --tidy-machine FILE`: the file as written, with every pattern and
string in its standard spelling and the JSON laid out one way, to
stdout, never over the file. The loader's untidy-spelling warnings
(E5.T3) then have a fix to point at.

**Layout:** the shipped files' style -- 2-space
indent, keys in the order written, a value on one line when it fits 100
columns.

**Done:** `src/cpu/TidyMachine.cpp`. The patterns rewritten are those
the loader tidies: `modes`' keys, `operandSets`' members, each
`modeSets` entry's `patterns` keys, an instruction's `forms` keys,
`only`, `remove` and a pseudo-instruction's `operands`; at the top
level, in `replace`, and in each model and its `replace`. A pattern
that doesn't parse is left for the loader to report; a key that would
repeat another once tidied is kept as written. The root is always one
member per line. Every shipped file comes back as the same JSON and
tidies to itself (test_machine_file); the warning names the flag.

### A9: Pseudo-instructions in `-I`, checked against GNU as

**Status:** Completed (0.2.3), 2026-11-20: `-I`'s marked rows
(`Cpu.cpp`, `pseudoSizes`); `tests/isa_random.py --pseudos` (the
`Pseudo` class reads `--dump-forms`' bindings and tests, for each
operand's field edges and the line's size), on in
`isa_reference.cmake` only, not in the round trip (its disassembler
names pseudo-instructions its own way). RV32I's seed-1 source has 192
pseudo-instruction lines; a deliberately wrong `LI` (`fits(value, 11)`)
fails at `li r1, -0x800`. Values are written in the signed 32-bit
range, so both assemblers read the same number; none needed skipping.
The comparison's first-difference search, a walk of minutes on
megabytes, is now a binary search, under a second. Originally E5.T4's
point 5, the user, 2026-11-20.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.3

E5.T4 compiles each expansion into a macro and knows each
pseudo-instruction form's size and real forms, but plain `-I` lists
only real forms.

1. `-I` lists each pseudo-instruction form as a row of its own, marked
   (`LI reg, imm  -> becomes`), with its sizes per alternative. That
   changes `-I`'s output, which `tests/isa_random.py` and
   `tests/isa_roundtrip.py` read, so both learn to skip or use the
   marked rows.
2. `tests/isa_random.py` generates random operands for RV32I's
   pseudo-instructions (`LI` at the 12-bit and `%lo` = 0 edges, `MV`,
   `J`, `JR`, `NOP`, `RET`) and compares ptasm's bytes with GNU as's.
   Expected differences, each skipped by name: GNU as's `LI` with a
   value outside 32 bits; `J`'s relaxation if GNU as compresses.

