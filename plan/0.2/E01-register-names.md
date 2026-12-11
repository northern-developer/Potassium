# 0.2:E1: Register names and operand sizes

**Status:** Assigned

**Track:** core

## Goal

CPU-specific register names (`RAX`, `SP`) from the cpu.json, with one grammar for every CPU, and choosing an instruction's form by the size of its operands. Recheck every Ticket when this Epic is implemented: it changes how operands are parsed and classified.

## Tickets

- T1: Register names from the cpu.json -- Completed (0.2.1), 2026-11-18.
- T2: Choosing a form by operand size -- Completed (0.2.3), 2026-11-21. Design agreed with the user 2026-11-20 (see Design); clang's AMD64 output, its census, assembles and matches llvm-mc (E2.T1). Forms chosen by a constant's value (x86's shift by 1) followed, as `imm=N` value words (2026-11-21).

## Addenda

### A1: A better register display layout

**Status:** Completed (0.2.4), 2026-12-01 -- polish

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.4

`-I` and the CPU header list registers as T1 decided: `PC(RIP), R0(AH, AL, AX, EAX), R1(), ...`.

**Done:** the general registers keep that order and grouping, wrapped
at 80 columns under the first entry. Each register space (A5) gets
lines of its own, by index in hex, padded to the space's widest:
`Space csr: 0x001(fflags), 0x002(frm), ...`; OR1K's `Space spr:`. A
register's names stay together on one line. SPEC §6.2.

### A2: Registers as operands of their own

**Status:** Completed (0.2.3), 2026-11-23 -- design agreed with the user 2026-11-21 (below), for E1.T2's AMD64.json; named registers and error forms done 2026-11-21 (`Mode::named`, `Encoder::matchForm`'s ranking, `Encoding::error`; tests against llvm-mc's bytes in `test_encoding.cpp`). Register classes and tied operands moved to A6.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_encoding
- **Released in:** 0.2.3

A specific register as an operand (`SHL r, CL`, `IN AL, DX`, accumulator-only short forms), register classes, and tied operands.

**Design.** Of two ways -- a register's name as
a word in a pattern, or a condition on a form (`"when": "op1.reg1 ==
4"`) -- the name, provided every machine file could be built with it.
Checked that day against every shipped and private machine file and
the survey of existing CPUs: AMD64's and I386's accumulator forms,
`%rsp`/`%r12` needing a SIB byte, `%rbp`/`%r13` a zero `disp8`, shifts by
`%cl`; RISC-V's compressed `sp` forms; a special register as a move's
operand. Two needs a name alone doesn't meet, so it comes with two
rules:

1. **A form naming a register beats every general form for that
   register**; among the named forms, the smallest wins. So `(%rsp)`
   never takes the general ModRM form, and an accumulator also lists
   its general encoding by name (`rax, imm8`), keeping `addq $8, %rax`
   at 4 bytes, as llvm-mc writes it.
2. **A form may be `{"error": "message"}`**: a register that isn't
   allowed there (`%rsp` as an index) is reported at the line, rather
   than encoded wrongly.

Not met by either, and not a register's: MSP430's constant generator
(`#4` encoded as a register, by value), on the wish list.

Written: `"reg64, cl"`, `"[rsp|r12 + imm8]:64, reg64"` -- a name from the
register list (or `R<n>`) where a word goes, alternatives with `|` as
for any word.

### A3: `u_char` to `std::uint8_t`

**Status:** Completed (0.2.1), 2026-11-17: 73 uses in 18 files (the
19th, `ElfWriter.cpp`, lost its last one in 0.1.3); `<sys/types.h>`
dropped from the 16 that included it for `u_char`.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.1

ptasm uses BSD's `u_char` from `<sys/types.h>` for bytes: 73 uses in 19
files, `Bom.h` among them. `std::uint8_t` everywhere, and
`<sys/types.h>` dropped where nothing else needs it. The same type, so
no change in behavior. Left over from 0.1.3's clang-tidy clean-up.

### A4: Even register pairs

**Status:** Dropped (2026-11-23) -- moved to the wish list, for a SPARC target

An operand that names one register but means two, the even one and the
next: SPARC's `ldd`/`std` (`%o0` means `%o0:%o1`), and the like. The
register list marks which registers may start a pair; a pattern that
takes a pair rejects an odd one.

### A5: Registers outside the general ones as operands

**Status:** Completed (0.2.4), 2026-11-30 -- the design below, decided by the user 2026-11-30; for 0.2.4; from the survey of existing CPUs, 2026-11-17

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.4

After E5.T1's `space`/`index` entries: such a register's name as an
operand where the instruction takes its number, as OR1K's
`l.mfspr r3, r0, SR` (SR's index ORed with `rA`) and RISC-V's
`csrr a0, mstatus`.

**The references (2026-11-30).** GNU as and llvm-mc agree on RISC-V's
CSRs: a CSR's name in a CSR operand is that CSR, even when a label has
the same name; an absolute symbol or a number is its index too
(`csrr a0, 0x300`); a CSR's name anywhere else is an error (`addi a0,
a0, mstatus`); and a CSR's name may be a label (`mstatus:`). They differ
on whether Zicsr is in RV32I: llvm-mc's riscv32 takes `csrr` with no
flag, GNU as only with `-march=rv32i_zicsr` (or `-misa-spec=2.2`). OR1K's
GNU as has no SPR names (`l.mfspr r3, r0, SR` is "unresolved
expression"), and llvm-mc has no OR1K; there, the names are ptasm's.

**Design.**

1. **A form names the space**: the space's name is a word, a number
   word that is written as the name of a register in that space, and
   whose number is its `index`. With `|` (E2.A5's lists): `l.mfspr`
   takes `"reg, reg, imm|spr"`, a number or an SPR's name; RISC-V's
   `CSRRS` `"reg, imm|csr, reg"`. A name that is both a register's and
   a space's is an error in the machine file.
2. **Not reserved**: unlike a general register's (E1.T1 decision 2), a
   name in a space may be a label or a value. It is the register only
   where the instruction (or pseudo-instruction) has a form taking that
   space at that position; anywhere else it is a symbol, as in both
   references. (`addi a0, a0, mstatus` is then a symbol `mstatus`, left
   to the linker, where both references reject it.)
3. **Zicsr is a model**: RV32I.json gains a `zicsr` model (the CSR
   instructions, their pseudo-instructions and the CSRs), applied by
   default (`defaultModel`), so `-m RV32I` takes `csrr` as llvm-mc does,
   and a file can still apply the globals alone for a pure RV32I.

**Done (2026-11-30).**

- The loader reads a space's name in a form as a number word marked
  with its space (`Mode::spaces`); matching is strict both ways, so a
  space's word takes only a register's name and `imm` only a number.
  Before a line is sized, a bare name that is a register of a space the
  mnemonic (or its pseudo-instruction) takes at that position becomes
  that register's index (`Assembler::nameSpaceRegisters`); the parser
  no longer reserves those names.
- OR1K: `l.mfspr`/`l.mtspr` take `imm|spr`. Its GNU as has no SPR names,
  so the random test defines each name it uses with `.set` for GNU as
  (both then read the same number).
- RV32I: the `zicsr` model. The CSR list is the 442 names GNU as and
  llvm-mc both accept, each at the same number in both, found by
  assembling every name either disassembler prints with each assembler.
  They differ on 13 (docs/cpus/RV32I.md); ptasm takes neither side's
  extras. `csrw csr, uimm` is `csrwi` in both, so `CSRRW`, `CSRRS` and
  `CSRRC` have the immediate encoding as a second form, which `CSRW`
  and the others expand to. The ISA tests now run GNU as with
  `-march=rv32i_zicsr`; GCC's comparisons stay at `rv32i`.
- The test scripts read a machine file as ptasm loads it (`--dump-machine`;
  the harness's `readJson` through `readMachineFile`), so a model's
  instructions are tested too.

### A6: Register classes and tied operands

**Status:** Dropped (2026-11-23) -- moved to 0.4:E1.A5, where its writer is.

The rest of A2's scope. **Register classes**: named sets of registers a
form takes (x86's `GR8`/`GR32`, RISC-V C's `x8`-`x15`), beyond a word's
width and the named registers A2 built. **Tied operands**: a
two-address form whose destination is also a source (x86's `add %ebx,
%eax`, `eax += ebx`), which LLVM's writer needs as `$dst = $src1`
(worked out from the semantics' roles where it can be). Neither changes
what ptasm assembles today; both are for the writers (0.3, 0.4).
