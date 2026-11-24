# RV32I target notes

`machines/RV32I.json` is RISC-V's 32-bit base integer instruction set,
RV32I, and nothing else: no M, A, F, D, C or Zicsr extension, and not
Zifencei's `FENCE.I`. It was built for 0.1:E7.T1. It is linked with
`tests/link/main.c`, run under QEMU, and checked against GCC's own
object for `tests/link/program.c`.

---

## 1. References

- *The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA*,
  the "RV32I Base Integer Instruction Set" chapter
  (<https://github.com/riscv/riscv-isa-manual>): the R, I, S, B, U and
  J formats, the opcode map, and `FENCE`, `ECALL` and `EBREAK`.
- RISC-V ISA Doc's per-instruction encoding tables, "RV32I, RV64I
  Instructions" (<https://msyksphinz-self.github.io/riscv-isadoc/html/rvi.html>).
- The RISC-V ELF psABI: the relocation types and `%hi`/`%lo`.
- GNU as for RISC-V: operand syntax and the pseudo-instructions GCC
  writes.

## 2. Machine

32 registers, `R0`-`R31`. `R0` reads as zero (its register-list entry,
`x0`, has `"const": 0`, which the semantics use); the assembler treats
it like any register. 32-bit addresses, little-endian, 32-bit instructions.
`relOffset` is `"before"`: a branch or jump offset counts from the
instruction itself. Offsets are in half-words: the low bit isn't stored,
and an odd distance is an error.

The register list names them as GNU as does (plan 0.2:E2.T2): `x0`-`x31`,
and the ABI names as aliases -- `zero` `ra` `sp` `gp` `tp` `t0`-`t2`
`s0`/`fp` `s1` `a0`-`a7` `s2`-`s11` `t3`-`t6` -- so none of them can be a
label. `R<n>` is register n as on every CPU. GNU as's syntax is read in
Intel syntax: `sw ra, 12(sp)`, `lw a0, %lo(x)(a1)`, `(a1)` as `0(a1)`.

GNU as's RISC-V directives (`syntaxes.gas`): `.word` is 4 bytes, `.align
n` 2 to the power n. `.attribute` writes `.riscv.attributes` as GNU as
does (`elf.attributes` gives its tags: `stack_align` 4, `arch` 5,
`unaligned_access` 6, `priv_spec` 8, `priv_spec_minor` 10,
`priv_spec_revision` 12, the ones this GNU as knows); `.option nopic` is
accepted.

ELF: `ELFCLASS32`, `e_machine` 243 (`EM_RISCV`), `e_flags` 0 (the ilp32
soft-float ABI, as GCC writes for `-mabi=ilp32`), RELA. Each relocated
field names its own type (SPEC §6.3 `"relocation"`), and the relocation
covers the whole instruction:

| Field | Type |
|---|---|
| `u_hi` (`LUI`'s `%hi`) | `R_RISCV_HI20` (26) |
| `u_pcrel_hi` (`AUIPC`'s `%pcrel_hi`) | `R_RISCV_PCREL_HI20` (23) |
| `u_hi` with `%tprel_hi`; `i_imm`, `s_imm` with `%tprel_lo` | `R_RISCV_TPREL_HI20` (29); `TPREL_LO12_I` (30), `TPREL_LO12_S` (31) |
| `tprel_add` (`ADD`'s fourth operand, a `marker`) | `R_RISCV_TPREL_ADD` (32) |
| `i_imm` (I format, `%lo`; `%pcrel_lo`) | `R_RISCV_LO12_I` (27); `R_RISCV_PCREL_LO12_I` (24) |
| `s_imm` (S format, `%lo`; `%pcrel_lo`) | `R_RISCV_LO12_S` (28); `R_RISCV_PCREL_LO12_S` (25) |
| `b_off` (branches) | `R_RISCV_BRANCH` (16) |
| `j_off` (`JAL`, `J`) | `R_RISCV_JAL` (17) |
| a `.LONG` slot | `R_RISCV_32` (1), from `"addr32"` |

ptasm never asks for linker relaxation (`R_RISCV_RELAX`).

Unwind information (`.cfi_*`, plan 0.2:E4.T3): the CIE follows from
`abi` -- the CFA `R2` at offset 0, the return address in `R1`'s column
(1), code alignment 1 and data alignment -4, as llvm-mc writes them --
and DWARF numbers are register numbers. `.eh_frame`'s pointer to the
code is `R_RISCV_32_PCREL` (57, `"pcrel32"`). The frame bytes are
llvm-mc's (`-mattr=-relax`) for the same function (`test_frames.cpp`).

## 3. Instructions

Every RV32I instruction, in mode sets by format:

| Format | ptasm forms | Instructions |
|---|---|---|
| R | `reg, reg, reg` | `ADD SUB SLL SLT SLTU XOR SRL SRA OR AND` |
| I | `reg, reg, imm`, `reg, reg, %lo(...)`, `reg, reg, %pcrel_lo(label)` | `ADDI SLTI SLTIU XORI ORI ANDI`; `JALR` |
| I (shift) | `reg, reg, imm` (0-31) | `SLLI SRLI SRAI` |
| I (load) | `reg, [reg + imm]`, `reg, [reg + %lo(...)]`, `reg, [reg + %pcrel_lo(label)]` | `LB LH LW LBU LHU`; `JALR` also takes `reg, [reg + imm]` |
| S | `reg, [reg + imm]`, `reg, [reg + %lo(...)]`, `reg, [reg + %pcrel_lo(label)]` | `SB SH SW` |
| B | `reg, reg, label` | `BEQ BNE BLT BGE BLTU BGEU` |
| U | `reg, imm` (the upper 20 bits), `LUI reg, %hi(...)` and `AUIPC reg, %pcrel_hi(...)` | `LUI AUIPC` |
| J | `reg, label` | `JAL` |
| fixed | (no operands); `FENCE` also `imm, imm` | `FENCE ECALL EBREAK` |

`%hi(x)` is `(x + 0x800) >> 12`, rounded because `%lo(x)` is
sign-extended. `%lo(...)` takes `imm`, `local` or `reloc`.
`%pcrel_hi(x)` is the same of `x`'s distance from the `AUIPC`, and
`%pcrel_lo(1b)` names the label of that `AUIPC` (`"parts"`,
`"pairedWith"`, SPEC §6.3), as GNU as writes them: `1: auipc a0,
%pcrel_hi(msg)`, `addi a0, a0, %pcrel_lo(1b)`. To a label in the same
section, not global, the pair is resolved, as llvm-mc resolves it;
otherwise both are relocated, the `%pcrel_lo` against the label itself
(`.Ltmp<n>`), as GNU ld requires.
`FENCE pred, succ` takes the two 4-bit sets as numbers (i = 8, o = 4,
r = 2, w = 1): GAS's `fence rw, io` is `FENCE 3, 12`. A bare `FENCE` is
`fence iorw, iorw`.

The pseudo-instructions GCC writes are written as what they assemble
to (`becomes`, SPEC §6.11):

| ptasm | is |
|---|---|
| `NOP` | `ADDI R0, R0, 0` |
| `MV rd, rs` | `ADDI rd, rs, 0` |
| `LI rd, imm` | `ADDI rd, R0, imm` when it fits 12 bits; `LUI rd, %hi(imm)` alone when its low 12 bits are 0; else both, with `ADDI rd, rd, %lo(imm)`: as GNU as |
| `J label` | `JAL R0, label` |
| `JR rs` | `JALR R0, rs, 0` |
| `RET` | `JALR R0, R1, 0` |
| `JALR rs` | `JALR R1, [rs + 0]` (a form of `JALR` written as another) |
| `CALL label` | `AUIPC R1, 0; JALR R1, [R1 + 0]` under one `R_RISCV_CALL_PLT` (19, `"sequence:call"`) |
| `TAIL label` | `AUIPC R6, 0; JALR R0, [R6 + 0]`, the same |
| `ADD rd, rs, tp, %tprel_add(sym)` | `ADD rd, rs, tp`, the marker relocated against `sym` (local-exec TLS, plan 0.2:E3.A11); `maxOperands` is 4 for it |
| `LLA rd, label`, `LA` | `1: AUIPC rd, %pcrel_hi(label); ADDI rd, rd, %pcrel_lo(1b)`; `la` as GNU as writes it without PIC (`.option nopic`). Of a constant known in pass 1, `LI`'s instructions (`when: constant(sym)`), as GNU as and llvm-mc write it |
| `LW rd, label`, `LB LH LBU LHU` | `1: AUIPC rd, %pcrel_hi(label); LW rd, [rd + %pcrel_lo(1b)]` |
| `SW rs, label, rt`, `SB SH` | `1: AUIPC rt, %pcrel_hi(label); SW rs, [rt + %pcrel_lo(1b)]` |
| `BGT rs, rt, label`, `BLE`, `BGTU`, `BLEU` | `BLT rt, rs, label`, `BGE`, `BLTU`, `BGEU`: the operands swapped, as GNU as |

**Semantics** (SPEC §6.9): every instruction has them, mostly as mode
set templates filled by `semArgs`; `LUI` has one per form. `ECALL` and
`EBREAK` trap (`syscall`, `breakpoint`). The `abi` block (SPEC §6.10)
is the ilp32 calling convention, `EBREAK` its breakpoint.

GCC's `call` is `auipc` + `jalr` under one `R_RISCV_CALL_PLT`. The
examples write `JAL R1, label` instead, which reaches +/-1 MiB.

## 4. Examples

- `examples/RV32I.asm`: `tests/link/program.c` as GCC 14 compiles it
  (`-march=rv32i -mabi=ilp32 -O1`), with each hand edit marked
  `; ptasm:`: register numbers, `call` as `JAL`, `.LC` labels renamed,
  `.sbss` as `.BSS` and `.srodata` as `.rodata` (ptasm types a section
  by its name).
- `examples/RV32I-negative.asm`: a branch to an `.EXTERN` label
  (`R_RISCV_BRANCH`) and `FENCE`'s numeric form, plus two errors that
  need `-w`: an M-extension mnemonic, and `%lo` where `LUI` takes `%hi`.
- `tests/fixtures/RV32I-all.asm`: every instruction form, at its field
  limits.

## 5. Known gaps

- `la` is never the GOT's (`.option pic`, `%got_pcrel_hi`).
- GNU as rejects `la`, `lw rd, label` and `sw rs, label, rt` with `x0`
  for the address register; llvm-mc and ptasm accept them.
- A label difference in data (`.word .L4-.L3`, GCC's `-mcmodel=medany`
  jump tables) is one `R_RISCV_32_PCREL` where GNU as and llvm-mc
  write an `R_RISCV_ADD32`/`SUB32` pair; it links the same (plan
  0.2:E3.A12).
- A known deviation from GNU as (SPEC §8.4): its RISC-V port relocates
  against local labels themselves, ptasm against the section symbol.
  Otherwise GCC's output for the survey matches GNU as's object
  (`-mno-relax`), checked by `gcc-survey-rv32i-*`: the mapping symbol
  `$xrv32i2p1` (`elf.mappingSymbols`), the empty `.data` and `.bss`
  (`elf.defaultSections`). GNU as writes `.riscv.attributes` and the
  mapping symbol's arch from `-march` even without `.attribute`; ptasm
  has no `-march`, and only `.attribute arch` (which GCC writes) gives
  them.
- `FENCE` takes numbers, not GAS's letters.

## 6. How it's tested

- `ctest`'s `gcc-survey-rv32i-*` and `gcc-unwind-rv32i`
  (`tests/cmake/gcc_reference.cmake`): GCC's output for the survey's C
  files, assembled unmodified by ptasm and by GNU as (`-mno-relax`), the
  objects compared (`compare_elf.py --local-as-section`); with
  `-fasynchronous-unwind-tables`, `.eh_frame` left out and the frames
  checked by `llvm-dwarfdump --verify`.
- `ctest`'s `gcc-tls-rv32i` (plan 0.2:E3.A11): `tests/compiler/tls.c`'s
  thread-local variables, GCC's local-exec code (`lui %tprel_hi`, `add
  %tprel_add`, `lw %tprel_lo`) and `.tbss`/`.tdata`, at -O0 and -O2:
  ptasm's object is GNU as's, strictly (no `--local-as-section`).
- `ctest`'s `gcc-medany-rv32i-*` (plan 0.2:E3.T1): the same files for
  `-mcmodel=medany`, whose `lla`, `lw rd, sym` and jump tables are
  `%pcrel_hi`/`%pcrel_lo` pairs and label differences. Both objects are
  linked by GNU ld, and the executables must match.
- `ctest`'s `debug-lldb-backtrace-qemu` (`tests/debug/calls.asm`): LLDB,
  stopped in a leaf function under QEMU, backtraces through its caller
  to `_start` by ptasm's `.eh_frame`. LLDB unwinds only an object with
  `.riscv.attributes` (`.attribute arch`, which GCC writes).

- `ctest`'s `isa-rv32i` (`tests/cmake/isa_reference.cmake`):
  `tests/fixtures/RV32I-all.asm` is assembled by ptasm, and by
  `riscv64-unknown-elf-as -march=rv32i` after a mechanical rewrite
  (`[rA + I]` to `I(rA)`, `rN` to `xN`). The `.text` bytes must be
  identical.
- `ctest`'s `link-rv32i` (`tests/cmake/link_check.cmake` mode `rv32i`): GCC's
  `-S` output is regenerated, and the example must follow it
  instruction by instruction (GCC's `call` counts as `jal`). The example
  is assembled with `-f elf`, and `tests/link/main.c` is compiled
  freestanding (Linux `ecall`s: 64 write, 93 exit). Both are linked with
  GNU ld (`elf32lriscv`, `--no-relax`) and run under `qemu-riscv32`.
  GCC's own object must print the same.
- Unit tests use `tests/fixtures/address-parts-cpu.json`, RV32I's
  `LUI`/`ADDI`/`SW`, for the address parts and whole-instruction
  relocations, in both syntaxes.
- `ctest`'s `semantics-rv32i` and `semantics-qemu-rv32i`: the programs
  in `tests/semantics/rv32i/` run from RV32I's micro-ops, and agree with
  `qemu-system-riscv32`; `abi-rv32i`: the `abi` block against
  `riscv64-unknown-elf-gcc`; `perf-scaling-rv32i` (release): the
  assembler's cost grows linearly with the source.

The link and instruction tests are registered only when the tools are
found. `qemu-riscv32` is found through the `PTASM_QEMU_DIR` cache
variable (a QEMU build folder), else `PATH`.
