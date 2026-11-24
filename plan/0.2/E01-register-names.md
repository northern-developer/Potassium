# 0.2:E1: Register names and operand sizes

**Status:** Assigned

## Goal

CPU-specific register names (`RAX`, `SP`) from the cpu.json, with one grammar for every CPU, and choosing an instruction's form by the size of its operands. Recheck every Ticket when this Epic is implemented: it changes how operands are parsed and classified.

## Tickets

- T1: Register names from the cpu.json -- Completed (0.2.1), 2026-11-18.
- T2: Choosing a form by operand size -- Completed (0.2.3), 2026-11-21. Design agreed with the user 2026-11-20 (see Design); clang's AMD64 output, its census, assembles and matches llvm-mc (E2.T1). Forms chosen by a constant's value (x86's shift by 1) followed, as `imm=N` value words (2026-11-21).

## Addenda

### A1: A better register display layout

**Status:** Assigned -- polish, after 0.2.4

`-I` and the CPU header list registers as T1 decided: `PC(RIP), R0(AH, AL, AX, EAX), R1(), ...`.

### A2: Registers as operands of their own

**Status:** Completed (0.2.3), 2026-11-23 -- design agreed with the user 2026-11-21 (below), for E1.T2's AMD64.json; named registers and error forms done 2026-11-21 (`Mode::named`, `Encoder::matchForm`'s ranking, `Encoding::error`; tests against llvm-mc's bytes in `test_encoding.cpp`). Register classes and tied operands moved to A6.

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

**Status:** Assigned -- for 0.2.4; from the survey of existing CPUs, 2026-11-17

After E5.T1's `space`/`index` entries: such a register's name as an
operand where the instruction takes its number, as OR1K's
`l.mfspr r3, r0, SR` (SR's index ORed with `rA`) and RISC-V's
`csrr a0, mstatus`.

### A6: Register classes and tied operands

**Status:** Dropped (2026-11-23) -- moved to 0.4:E1.A5, where its writer is.

The rest of A2's scope. **Register classes**: named sets of registers a
form takes (x86's `GR8`/`GR32`, RISC-V C's `x8`-`x15`), beyond a word's
width and the named registers A2 built. **Tied operands**: a
two-address form whose destination is also a source (x86's `add %ebx,
%eax`, `eax += ebx`), which LLVM's writer needs as `$dst = $src1`
(worked out from the semantics' roles where it can be). Neither changes
what ptasm assembles today; both are for the writers (0.3, 0.4).
