# RV32I target notes

`machines/RV32I.json` is RISC-V's 32-bit base integer instruction set,
RV32I, with three models applied by default through `bare-metal`:
Zicsr (`zicsr`, plan 0.2:E1.A5), Zifencei (`zifencei`) and the
privileged instructions (`priv`, plan 0.2:E3.A14). The M extension is a
model of its own, `m` (plan 0.3:E20.T28), which the default leaves out:
`--model virt` is `bare-metal` with `m`, what QEMU's `virt` CPU has of
them, and `riscv-virt.board.json` names it. No A, F, D or C extension. It
was built for 0.1:E7.T1. It is linked with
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
Intel syntax: `sw ra, 12(sp)`, `lw a0, %lo(x)(a1)`, `(a1)` as `0(a1)`. A
`.s` file is read so without `-s` (`syntaxes.intel.extensions`, plan
0.3:E7.A4).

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
| a `.dword`/`.QUAD` slot (`syntaxes.gas.dword`: 64) | `R_RISCV_64` (2), from `"addr64"` |
| a slot's `A - B`, A and B in different sections | `R_RISCV_ADD8`..`ADD64` (33-36) against A, then `R_RISCV_SUB8`..`SUB64` (37-40) against B, at the slot: `"add8"`..`"sub64"` (plan 0.2:E3.A12), as GNU as and llvm-mc write them |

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
(`.Ltmp<n>`), as GNU ld requires. `%got_pcrel_hi(x)` is the distance to
`x`'s GOT entry, always the linker's, and pairs with `%pcrel_lo` the
same way: `1: auipc a0, %got_pcrel_hi(x)`, `lw a0, %pcrel_lo(1b)(a0)`.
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
| `CALL label`, `CALL label@plt` | `AUIPC R1, 0; JALR R1, [R1 + 0]` under one `R_RISCV_CALL_PLT` (19, `"sequence:call"`); `@plt` changes nothing, as GNU as and llvm-mc read it |
| `TAIL label` | `AUIPC R6, 0; JALR R0, [R6 + 0]`, the same |
| `ADD rd, rs, tp, %tprel_add(sym)` | `ADD rd, rs, tp`, the marker relocated against `sym` (local-exec TLS, plan 0.2:E3.A11); `maxOperands` is 4 for it |
| `LLA rd, label`, `LA` | `1: AUIPC rd, %pcrel_hi(label); ADDI rd, rd, %pcrel_lo(1b)`. Of a constant known in pass 1, `LI`'s instructions (`when: constant(sym)`), as GNU as and llvm-mc write it |
| `LA rd, label` after `.option pic` (or with `--pic`) | `1: AUIPC rd, %got_pcrel_hi(label); LW rd, [rd + %pcrel_lo(1b)]`: through the GOT (`when: isPic()`, plan 0.2:E2.A5), as GNU as and llvm-mc write it; `.option nopic` goes back |
| `LW rd, label`, `LB LH LBU LHU` | `1: AUIPC rd, %pcrel_hi(label); LW rd, [rd + %pcrel_lo(1b)]` |
| `SW rs, label, rt`, `SB SH` | `1: AUIPC rt, %pcrel_hi(label); SW rs, [rt + %pcrel_lo(1b)]` |
| `BGT rs, rt, label`, `BLE`, `BGTU`, `BLEU` | `BLT rt, rs, label`, `BGE`, `BLTU`, `BGEU`: the operands swapped, as GNU as |

**Zicsr** (the `zicsr` model, plan 0.2:E1.A5) is RISC-V's CSR access.
llvm-mc's riscv32 takes it with no flag; GNU as needs `-march=..._zicsr`
(or `-misa-spec=2.2`). `--model RV32I` applies the globals alone, a
pure RV32I (SPEC §6.1); `--model zicsr` adds only the CSR instructions.

**The privileged instructions and Zifencei** (the `priv` and
`zifencei` models, plan 0.2:E3.A14), which a bare-metal kernel's own
sources need (clang writes `mret` for an interrupt handler):

| ptasm | is |
|---|---|
| `MRET`, `SRET` | `0x30200073`, `0x10200073`: return from a machine- or supervisor-mode trap |
| `WFI` | `0x10500073`: wait for an interrupt |
| `FENCE.I` | `0x0000100F`: make earlier stores visible to instruction fetch |

`MRET`'s and `SRET`'s semantics are the privileged spec's, on
`mstatus`'s fields (`sstatus` being a view of them); `priv`, the current
mode, is a hidden register. `MRET`, run only in machine mode
(`"privileged": "machine"`): `if(setcc(mstatus.MPP, 3, ne),
set(mstatus.MPRV, 0)); set(PC, mepc); set(priv, mstatus.MPP);
set(mstatus.MIE, mstatus.MPIE); set(mstatus.MPIE, 1); set(mstatus.MPP,
0)`. `SRET`, from supervisor mode up, and illegal in supervisor mode when
`mstatus.TSR` is set: `set(PC, sepc); set(priv, mstatus.SPP)`, then the
same for `SIE`, `SPIE` and `SPP`, and `MPRV` cleared. Both are `"flow":
"eret"` (0.3:E1.T2). `WFI` stays a helper: its user-mode rule depends on
an implementation's time limit.

`RV32I.system.json` (0.3:E1.T1) follows the privileged spec where it
decides, and QEMU and Ibex where it leaves a choice: reset in machine
mode, `misa` 0x40000100 (RV32I; `virt` and `ibex` have their own) and
read-only, every other register 0;
`ecall`'s cause 8, 9 or 11 by the mode; `mepc` the instruction itself;
`mtval` the instruction's bits for an illegal instruction, the PC for
`ebreak` (Ibex writes 0), 0 for `ecall`. A misaligned load or store
doesn't trap (QEMU's default CPU has `zicclsm`; Ibex splits the access);
the spec leaves it to the implementation. A CSR's access is its
address's (bits 9:8 the lowest mode, 11:10 = 3 read-only); an address
with no CSR is an illegal instruction. Its interrupt inputs
(0.3:E1.T3) are the machine and supervisor software, timer and external
interrupts, causes 3, 7, 11 and 1, 5, 9, with `mcause.Interrupt` set,
taken in the spec's order (MEI, MSI, MTI, SEI, SSI, STI), each enabled
in `mie` and pending in `mip`, whose `MSIP`, `MTIP` and `MEIP` are
read-only (the devices set them, as the privileged spec has it); an
interrupt is taken below machine mode always, and in it with
`mstatus.MIE` set (`privilege.interruptEnable`, plan 0.3:E18.T63).
`mstatus.MPP` and `mtvec.MODE` are WARL: written a value they don't
name, they keep their own (QEMU drops the whole `mtvec` write instead:
`tests/semantics/rv32i-known/`). `mtvec`'s vectored mode isn't described
yet. The file gives no reset address, which RISC-V leaves to the
implementation: the board gives it (`"reset"`, plan 0.3:E18.T64), and
`riscv-virt` resets at `ram`, `0x80000000`. QEMU's own `virt` resets at
`0x1000`, a ROM that jumps there with `a0` the hart (0), `a1` the device
tree and `a2` a firmware-information pointer; `riscv32a` starts at
`0x80000000` directly, so `a1` and `a2` are 0 there, and a debugger's
first stop is `0x80000000`. ptbsp's start-up code reads none of them. `riscv-virt.board.json` (SPEC §6.13) describes QEMU's riscv `virt`
machine in part, with the `virt` model: RAM at `0x80000000`, the
test device at `0x100000`, the CLINT (timer and software interrupts),
the PLIC, and a 16550 at `0x10000000` on PLIC line 10. Its `debug.gdb` is GDB's
`org.gnu.gdb.riscv.cpu` (`zero` to `t6`, then `pc`, as QEMU's
`riscv-32bit-cpu.xml`), architecture `riscv:rv32` (plan 0.3:E18.T18).
`ptsim` writes RV32I
as QEMU's `riscv32a`, checked beside QEMU's `riscv32` run as `-cpu
rv32i,m=true,zicsr=true,zifencei=true,s=true,u=true,pmp=true,priv_spec=v1.12.0`,
the bare RV32I with only what the board's model and the system file describe (plan
0.3:E18.T24); the CLINT and PLIC are left out of its board until the
CPU has interrupt inputs. GNU as needs
`-march=..._zifencei` for `fence.i`; llvm-mc `-mattr=+zifencei`; both
take the privileged ones with no flag.

| ptasm | is |
|---|---|
| `CSRRW rd, csr, rs`, `CSRRS`, `CSRRC` | the I-format with funct3 1, 2, 3 and the CSR's number in bits 31-20; with a number for `rs`, `CSRRWI`'s encoding, as both references read it |
| `CSRRWI rd, csr, uimm`, `CSRRSI`, `CSRRCI` | funct3 5, 6, 7, the 5-bit `uimm` in `rs1`'s place |
| `CSRR rd, csr` | `CSRRS rd, csr, R0` |
| `CSRW csr, rs`, `CSRS`, `CSRC` | `CSRRW R0, csr, rs`, ...; with a number, `CSRRWI R0, csr, uimm` (`csrw mstatus, 8` is `csrwi`) |
| `CSRWI csr, uimm`, `CSRSI`, `CSRCI` | `CSRRWI R0, csr, uimm`, ... |
| `RDCYCLE rd`, `RDTIME`, `RDINSTRET` and their `H` halves | `CSRRS rd, 0xc00, R0` (`0xc01`, `0xc02`; `0xc80`-`0xc82`) |

A CSR is written by number or by name (`"reg, imm|csr, reg"`, SPEC
§6.5): the model's register list has the 442 names that GNU as and
llvm-mc both take, each at the same number in both (2026-11-30). They
differ on 13: GNU as alone takes the N extension's user CSRs, since
removed from the spec (`ustatus`, `uie`, `utvec`, `uscratch`, `uepc`,
`ucause`, `utval`, `uip`, `sedeleg`, `sideleg`), and llvm-mc alone its
deprecated aliases (`mbadaddr`, `sbadaddr`, `sptbr`); ptasm takes
neither. A CSR's name is the CSR only in a CSR operand and may be a
label (`time:`), as in both. The semantics reach a CSR as `reg(csr,
csr)` in the space `csr` of 12-bit addresses, and `number(rs1)` and
`number(rd)` say when there is no write or no read (plan 0.3:E1.T1):
`csrrs` and `csrrc` write only when `rs1` isn't x0 (their `i` forms
when `zimm` isn't 0), `csrrw` reads only when `rd` isn't x0.

**Multiply and divide** (the `m` model, plan 0.3:E20.T28): the R format
with opcode `0x33` and `funct7` 1, `reg, reg, reg`.

| funct3 | ptasm | `rd` is |
|---|---|---|
| 0 | `MUL` | the product's low 32 bits |
| 1, 2, 3 | `MULH`, `MULHSU`, `MULHU` | its high 32 bits: `rs1` and `rs2` signed; `rs1` signed, `rs2` unsigned; both unsigned |
| 4, 5 | `DIV`, `DIVU` | the quotient, rounded toward zero |
| 6, 7 | `REM`, `REMU` | the remainder, with the dividend's sign for `REM` |

Nothing traps. By zero, `DIV` and `DIVU` give all ones and `REM` and
`REMU` the dividend; the one signed overflow, `0x80000000` by -1, gives
`DIV` the dividend and `REM` 0. The semantics test both with `select`
before dividing (SPEC-SEM-4). `-m RV32I` alone stays without them:
`--model virt`, `--model m` (M without the CSR and privileged
instructions) or the board adds them. GNU as needs `-march=rv32im`,
llvm-mc `-mattr=+m`; GNU as writes the arch string
`rv32i2p1_m2p0_zmmul1p0` for it, which ptasm writes only from the
source's `.attribute arch`. `misa` says M only under `virt` and
`ibex`, whose values are their own in `RV32I.system.json`.

**Compressed instructions** (the `c` model, plan 0.3:E20.T29): each RV32C
instruction but the floating-point ones, written directly
(`c.addi a0, 1`, `c.lw a0, 4(a1)`, `c.beqz a0, label`), with GNU as's and
llvm-mc's bytes and limits; its objects have `EF_RISCV_RVC`. ptasm refuses
an odd jump target (`c.jal .+3`), where both of those drop the odd byte.
With the model on, a base instruction is compressed wherever llvm-mc does
it (`.option norvc` turns that off), and a jump to another file's symbol is
the 32-bit one. `virt` has `c`, so `ptsim`'s target for the board runs
them. Its `misa` is `0x40141104`: I, M, C, and supervisor and user modes, as
QEMU's own CPU for the board gives.

**Ibex** (`--model ibex`, plan 0.3:E20.T30): lowRISC's Ibex, RV32IMC with
Zicsr, Zifencei and the machine-mode privileged instructions. It has no
`SRET`, and only the CSRs of its documentation (`doc/03_reference/
cs_registers.rst`, commit `35c95d7`): another CSR's name is an error, and
its number traps as an illegal instruction in `ptsim` and the tester.
Beside the standard CSRs it has `cpuctrlsts` (0x7C0), `secureseed`
(0x7C1) and `mnval` (0xFC0); `mshwm` and `mshwmb`, of CHERIoT only, are
left out. Under `ptsim`, the system file's `models` gives its reset
values: `misa` 0x40101104 (from its RTL; the document gives none),
`mstatus` 0x80, `mtvec` 1, `marchid` 0x16, `tdata1` 0x28001000 and `dcsr`
0x40000003 (SPEC-SYS-7: `--model ibex`'s entry, and no other model's). The
models `csr-instructions` and `priv-instructions` are building blocks for
other models: they have no CSRs, and `priv-instructions` doesn't load alone.
Its optional extensions (B, the PMP's detail) and its RTL are not covered.

What `ptsim`'s model doesn't do as Ibex does: it has supervisor mode's
fields of `mstatus`, `mie` and `mip`, and the mode itself; `mtvec` takes
any base and mode, where Ibex's is always vectored with a 256-byte-aligned
base; Ibex's fast interrupts (`mie` and `mip` bits 16 to 30) aren't there.

**Where QEMU's `lowrisc-ibex` differs** from the document, which the model
follows (found by reading every CSR number in machine mode, and by the
programs):

| CSRs | Ibex's document | QEMU |
|---|---|---|
| `menvcfg`, `mstatush`, `menvcfgh`, `pmpcfg4`-`15`, `pmpaddr16`-`63`, `tinfo`, `time`, `timeh`, `mconfigptr` | not listed | read |
| `scontext`, `mnscratch`, `mnepc`, `mncause`, `mnstatus`, `mseccfgh`, `mscontext`, `cpuctrlsts`, `secureseed`, `mnval` | listed | trap |
| `mhpmcounter19`-`31`, their `h` halves, `hpmcounter19`-`31` and their `h` halves | listed | trap |
| `misa` | 0x40101104 | 0x40901104 |
| `marchid`, `mstatus`, `mtvec` at reset | 0x16, 0x80, 1 | 0x2A, 0, 0 |

`dcsr`, `dpc` and `dscratch0`/`1` trap under QEMU outside debug mode, as
on Ibex.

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
  limits, and every model's, against GNU as
  (`-march=rv32i_zicsr_zifencei`, `isa-rv32i`) and llvm-mc
  (`-mattr=+zicsr,+zifencei`, `isa-rv32i-llvm-mc`).
- `tests/fixtures/RV32I-m.asm`: the M extension, against both for
  `rv32im` (`isa-rv32i-m`, `isa-rv32i-m-llvm-mc`);
  `tests/semantics/rv32i/m.asm` runs its results, the edge cases
  included.
- `tests/fixtures/RV32I-ibex.asm`: Ibex's instructions and CSRs, against
  both for `rv32imc_zicsr_zifencei` (`isa-rv32i-ibex-as`,
  `isa-rv32i-ibex-llvm-mc`). `tests/semantics/rv32i-ibex/` runs on the
  tester and QEMU's `lowrisc-ibex`, `rv32i-ibex-known/` on the
  tester, where `lowrisc-ibex` departs from the document. With
  `-DPTASM_QEMU_MODEL=ON`, `ptsim-qemu-model` also builds `riscv32ibex`,
  `ptsim`'s target for `--model ibex` on the `riscv-virt` board: it agrees
  with the tester on both folders, and `lowrisc-ibex` differs on
  `ibex-csrs.asm` only, in the registers the check lists. It runs no
  debugger or interrupt check on Ibex, and Renode and Sail don't run its
  programs.

## 5. Known gaps

- A local `.comm` (GCC's zero-initialised `static`) is allocated in
  `.bss` at its line, as llvm-mc does; GNU as puts it after the rest of
  `.bss`, so an object with one differs from GNU as's in the symbols'
  `.bss` offsets (it links and runs the same; SPEC §11, the wish list).
- Position-independent thread-local code (`la.tls.gd`, `-fPIC`'s
  general-dynamic TLS) isn't there: local-exec only.
- `la` of a constant under `.option pic` differs between the references
  (SPEC §6.11): one known in pass 1 is `li`'s instructions, as llvm-mc
  writes it (GNU as goes through the GOT); one defined later goes
  through the GOT, as GNU as writes it.
- GNU as rejects `la`, `lw rd, label` and `sw rs, label, rt` with `x0`
  for the address register; llvm-mc and ptasm accept them.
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

- `ctest`'s `gcc-pic-rv32i-*`: GCC's `-fPIC` output for the survey and
  `tests/compiler/pic.c` (`.option pic`'s `la`, `call f@plt`) against GNU
  as's objects, and linked, the executables; `link-pic-rv32i`: GCC's
  `-fPIC` code for `tests/link/program.c`, assembled by ptasm, linked
  statically and run under QEMU, as GCC's own object is. `link-pic-or1k`
  is the same for OR1K.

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
  linked by GNU ld, and the executables must match; the objects must
  match too (`--local-as-section`), but for `calls`', whose `-O0` `lla`
  of a function in its own section GNU as relocates and ptasm, as
  llvm-mc, resolves.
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
