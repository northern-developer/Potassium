# OR1K target notes

`machines/OR1K.json` is OpenRISC 1000, revision 1.4 of the architecture: its
ORBIS32 Class I instructions, the ones every implementation must have.
Class II, ORBIS64, ORFPX32/64 floating point and ORVDX64 vectors are
left out. It is the project's big-endian target (0.1:E7.T2). It is
linked with `tests/link/main.c`, run under QEMU, and checked against
GCC's own object for `tests/link/program.c`; every Class I instruction
is also checked byte for byte against GNU as (`isa-or1k`).

---

## 1. References

- *OpenRISC 1000 Architecture Manual*, revision 1.4
  (`openrisc-arch-1.4-rev0`, published by the OpenRISC project:
  <https://openrisc.io/architecture>): ORBIS32 instruction pages,
  and the §18 machine-code table. The two disagree on 12 instructions'
  class (the `l.sf*i` set, `l.maci`, `l.lwa`); they are Class II
  (E7.T2, question 3).
- binutils' OpenRISC port: GNU as operand syntax (`hi`, `ha`, `lo`) and
  the `R_OR1K_*` relocation types.

## 2. Machine

32 registers, `r0`-`r31`. `r0` is wired to zero: its register-list
entry has `"const": 0`, which the semantics use; the assembler treats
it like any register. `r1` is the stack pointer, `r9` the link
register, and `r3`-`r8` the arguments, with the result in `r11`.
32-bit addresses, **big-endian**, 32-bit instructions. `relOffset` is
`"before"`: a jump or branch offset counts from the instruction itself,
in words (`valueLsb: 2`).

GNU as's syntax is read in Intel syntax (plan 0.2:E2.T2), a `.s` file
too without `-s` (`syntaxes.intel.extensions`, plan 0.3:E7.A4): `l.sw 12(r1),
r9`, `l.lwz r3, lo(x)(r3)`; `.word` is 4 bytes (`syntaxes.gas`), `.align
n` n bytes, as OR1K's GNU as reads them.

`l.j`, `l.jal`, `l.jr`, `l.jalr`, `l.bf` and `l.bnf` have a delay slot
(`"delaySlot": 1` on their mode sets `n` and `jr`): the next
instruction runs before the jump takes effect, and `l.jal`/`l.jalr`
link the address after it, PC + 8. ptasm encodes the slot's
instruction like any other; the source places it, as GCC does.

**Semantics** (plan 0.2:E5.T1): every instruction has them. The
register list adds the special registers they name: `SR` (special
register 17, with its flags `F` 9, `CY` 10 and `OV` 11), `EPCR` (32)
and `ESR` (64), for `l.rfe`. The carry after `l.sub` is the borrow, as
the spec says. `l.mfspr` and `l.mtspr`, whose register is computed at
run time, reach it as `reg(spr, or(rA, K))` (plan 0.3:E1.T1), in the
space `spr` of 16-bit addresses. `l.trap` is the `abi`
block's breakpoint.

`OR1K.system.json` (SPEC §6.12) holds what an emulator needs beyond
that: the exceptions, numbers 2 to 14 at vectors `number << 8`; `SR`'s
fields, with `SR.SM` the mode (user 0, supervisor 1) and `illegal`
raised above it; the SPRs only the system file names (`VR`, `UPR`,
`CPUCFGR`, `NPC`, `PPC`, `EEAR`); entry saving `EPCR`, `ESR` and
`EEAR`, with `SR.DSX` set in a delay slot; reset at `0x100` with `SR`
`0x8001`. An unlisted SPR reads 0 and ignores a write. Its interrupt
inputs (0.3:E1.T3): `tick`, the tick timer (`TTMR`, `TTCR`), enabled by
`SR.TEE` (the manual: "The TTMR[IE] bit is not meant as a mask bit,
SR[TEE] is provided for that purpose"), pending in `TTMR.IP`; and
`external`, the PIC's 32 lines, enabled by `SR.IEE` and `PICMR`, pending
in `PICSR`. Their SPR numbers and `TTMR`'s fields are the same in the
manual, QEMU and mor1kx. The manual lets user mode read `TTCR` when
`SR.SUMRA` is set; the file gives it, like `VR`, supervisor access.

**Interrupts and the SPRs' effects** (plan 0.3:E18.T63): `tick` has a
`timer`: `TTCR` counts at the board's `clockHz` (20 MHz on `or1k-virt`,
as QEMU), compared with `TTMR.TP`, enabled by `TTMR.IE`, `TTMR.M`'s
`restart`, `oneShot` and `continuous` as the manual and QEMU have them.
With both pending, `tick` is taken first (`priority` 1, `external` 2),
as QEMU does; the manual gives both priority 12. A write to `NPC` jumps
there (`jump`); `PICSR`'s bits are the PIC's lines' levels, and a write
changes nothing (`levelStatus`); `PPC` reads the previous instruction's
address (`previousPc`).

**Debugging** (`debug.gdb`, plan 0.3:E18.T18): GDB's `org.gnu.gdb.or1k.group0`,
`r0`-`r31`, `ppc`, `npc` and `sr`, as GDB's `or1k-tdep.c` requires and
QEMU's `or1k-core.xml` has them; `ppc` and `npc` are SPRs the system file
knows, and GDB takes `npc` as the PC, so the file maps it to `PC`. GDB's
architecture is `or1k`.

`or1k-virt.board.json` (SPEC §6.13) describes QEMU's or1k `virt` machine
in part: RAM at 0, a 16550 at `0x90000000` on the PIC's line 2, and the
test device at `0x96000000`, whose `pass` and `fail` writes end a run.

Where the sources differ (the user, 2026-12-04), the file follows the
architecture manual (1.4), checked against QEMU and the mor1kx RTL:

| Point | Manual | QEMU | mor1kx | The file |
|---|---|---|---|---|
| Entry clears `SR.OVE` | no (§6.3 lists DME, IME, SM, IEE, TEE) | no | yes | no |
| A misaligned load or store | alignment exception | never traps | traps | `alignment` |
| An SPR access in user mode | "supervisor mode only", no exception named | `illegal`, EPCR the next instruction | none: reads work, an `SR` write is ignored | `illegal`, EPCR this one |
| `EEAR` on `illegal` | the instruction (Table 6-3; §6.3's list omits it) | the instruction for a word that doesn't decode; the next instruction for a refused SPR access | the last load/store address | the instruction |
| `l.sub`'s `SR.OV` | set on a signed overflow | never set | | set (the semantics' `ssubo`) |
| `l.rfe` in user mode | "Exceptions: None" | `illegal` | runs | runs: not `privileged` (0.3:E1.T2) |
| A write to `PICSR` (level-triggered lines) | no effect (§14.3) | a 1 clears the bit until its line next rises | no effect (`LEVEL`, the default) | no effect: `levelStatus` (0.3:E18.T63) |
| `tick` and `external` pending together | both priority 12 | `tick` first | `external` first | `tick` first (the user, 2026-12-21) |

An SPR access in user mode is in effect implementation-defined.
`l.rfe` is `"flow": "eret"`, a return from an exception (SPEC-SEM-32). The
programs the semantics tests run in QEMU avoid each case that differs;
`tests/semantics/or1k-known/` holds one program for each case QEMU's
`or1k` departs on: `l.sub`'s overflow, a refused SPR access, and a
misaligned load and store (plan 0.3:E18.T19). `ptsim-qemu-model` checks
that `or1k` departs in exactly the listed registers and `or1ka` not at
all.

ELF: `ELFCLASS32`, `ELFDATA2MSB`, `e_machine` 92 (`EM_OPENRISC`),
`e_flags` 0, or `EF_OR1K_NODELAY` (1) when the source writes GNU as's
`.nodelay` (code without delay slots; ptasm assembles it the same, so
only the flag changes; `elf.flags`, plan 0.2:E4.A11), RELA. Each relocated field names its own type, and the
relocation covers the whole instruction:

| Field | Type |
|---|---|
| `ha16` (`l.movhi`'s `ha()`, rounded) | `R_OR1K_AHI16` (35) |
| `hi16` (`l.movhi`'s `hi()`) | `R_OR1K_HI_16_IN_INSN` (5) |
| `imm16`, `k16` (`lo()` in an I or K field) | `R_OR1K_LO_16_IN_INSN` (4) |
| `store_imm` (`lo()` in a store's split field) | `R_OR1K_SLO16` (39) |
| `n26` (`l.j`, `l.jal`, `l.bf`, `l.bnf`) | `R_OR1K_INSN_REL_26` (6) |
| `n26`'s `plt()` | `R_OR1K_PLT26` (15) |
| `hi16`'s `gotpchi()`, `gotoffhi()` | `R_OR1K_GOTPC_HI16` (12), `R_OR1K_GOTOFF_HI16` (16) |
| `ha16`'s `gotoffha()` | `R_OR1K_GOTOFF_AHI16` (36) |
| `imm16`'s, `k16`'s `got()`, `gotpclo()`, `gotofflo()` | `R_OR1K_GOT16` (14), `R_OR1K_GOTPC_LO16` (13), `R_OR1K_GOTOFF_LO16` (17) |
| `store_imm`'s `gotofflo()` | `R_OR1K_GOTOFF_SLO16` (40) |
| a `.LONG` slot | `R_OR1K_32` (1), from `"addr32"` |
| `.eh_frame`'s pointer to the code | `R_OR1K_32_PCREL` (9), from `"pcrel32"` |

Unwind information (`.cfi_*`, plan 0.2:E4.T3): the CIE follows from
`abi` -- the CFA `r1` at offset 0, the return address in `r9`'s column
(9), data alignment -4 -- but for the code alignment, 4 in
`abi.unwind`, as GNU as writes it. The frame bytes are GNU as's for the
same function (`test_frames.cpp`) but for one: GNU as writes the CIE's
rule as `DW_CFA_def_cfa_register r1`, ptasm as `DW_CFA_def_cfa r1, 0`,
the same rule and size (RISC-V's llvm-mc writes the latter).

## 3. Instructions

Mnemonics are written as GCC and the manual write them, `l.addi`;
ptasm reads them, and registers, case-insensitively. Memory operands
are ptasm's: GAS's `lo(x)(r19)` is `[r19 + lo(x)]`, and a store is
`l.sw [r1 + 4], r9`.

All 48 ORBIS32 Class I instructions:

| Kind | ptasm forms | Instructions |
|---|---|---|
| ALU, register-register | `reg, reg, reg` | `l.add l.addc l.sub l.and l.or l.xor l.sll l.srl l.sra` |
| ALU, immediate | `reg, reg, imm`, `reg, reg, lo(...)`, `got()`, `gotpclo()`, `gotofflo()` | `l.addi l.addic l.xori` (I, signed); `l.andi l.ori` (K, unsigned) |
| shift by immediate | `reg, reg, imm` (6 bits) | `l.slli l.srli l.srai` |
| `l.movhi` | `reg, imm`, `reg, hi(...)`, `reg, ha(...)`, `gotpchi()`, `gotoffhi()`, `gotoffha()` | `l.movhi` |
| special-purpose registers | `reg, reg, imm\|spr` | `l.mfspr` (rD, rA, K); `l.mtspr` (rA, rB, K split 5+11). K by number or by an SPR's name (`SR`, `EPCR`, `ESR`; plan 0.2:E1.A5): `l.mfspr r3, r0, SR` is `l.mfspr r3, r0, 17`. OR1K's GNU as has no SPR names (they are ptasm's); write `.set SR, 17` for a source both read alike |
| set flag | `reg, reg` | `l.sfeq l.sfne l.sfgtu l.sfgeu l.sfltu l.sfleu l.sfgts l.sfges l.sflts l.sfles` |
| load | `reg, [reg + imm]`, `reg, [reg + lo(...)]`, `got()`, `gotpclo()`, `gotofflo()` | `l.lwz l.lws l.lhz l.lhs l.lbz l.lbs` |
| store | `[reg + imm], reg`, `[reg + lo(...)], reg`, `gotofflo()` | `l.sw l.sh l.sb` |
| jump, branch | `label`, `plt(label)`, a distance | `l.j l.jal l.bf l.bnf` |
| jump to register | `reg` | `l.jr l.jalr` |
| system | `imm`; `l.nop` also with no operands | `l.nop l.sys`; `l.rfe` (no operands) |

`hi(x)` is `x >> 16`. `ha(x)` is `(x + 0x8000) >> 16`, rounded because
a following `l.addi`'s `lo(x)` is sign-extended. `l.ori`'s `lo(x)` isn't
sign-extended, so it pairs with `hi`.

Position-independent code (GCC's `-fPIC`, plan 0.2:E2.A5) reaches data
through the GOT with the parts above, each its own relocation, as GNU
as writes them: GCC finds the GOT with `l.jal 8` then `l.movhi r17,
gotpchi(_GLOBAL_OFFSET_TABLE_-4)` and `l.ori r17, r17,
gotpclo(_GLOBAL_OFFSET_TABLE_+0)`, then loads `l.lwz r19,
got(x)(r17)`. A number in a jump is the distance itself (`n26`'s
`"distance"`, SPEC §6.3): `l.jal 8` jumps two instructions on, as
OR1K's GNU as reads it. A GOT relocation against a local label is
against its section, as OR1K's GNU as writes it (no
`elf.gotRelocations`). `gotha()`/`gotlo()`, for a GOT beyond 64 KiB,
aren't there: GCC writes them only for `-mcmodel=large`.

## 4. Examples

- `examples/OR1K.asm`: `tests/link/program.c` as GCC 15 compiles it
  (`-O1 -msoft-mul -msoft-div`), with each hand edit marked `; ptasm:`:
  memory operands, `.L` labels renamed, `.LANCHOR0` written as
  `ptasm_calls`, `.short`/`.long` as `.WORD`/`.LONG`. Its `.text` is
  byte-identical to GCC's own object's.
- `examples/OR1K-negative.asm`: `hi()` paired with `l.ori`'s `lo()`, and
  a branch to an `.EXTERN` label. It also has two errors that need
  `-w`: a Class II mnemonic, and `lo()` where `l.movhi` takes `hi` or
  `ha`.

## 5. Known gaps

- A local `.comm` (GCC's zero-initialised `static`) is allocated in
  `.bss` at its line, as llvm-mc does; GNU as puts it after the rest of
  `.bss`, so an object with one differs from GNU as's in the symbols'
  `.bss` offsets (it links and runs the same; SPEC §11, the wish list).
- Class II but `l.mul`, the one GCC writes (`l.div`, `l.cmov`, `l.ext*`, `l.ror`, the `l.sf*i`
  set, `l.lwa`/`l.swa`, `l.mac*`, ...) isn't in `machines/OR1K.json`.
- GCC's output for the survey assembles, and matches GNU as's object,
  with each section padded to its alignment (`elf.padSections`) and an
  empty `.data` and `.bss` (`elf.defaultSections`), as OR1K's GNU as
  writes them.

## 6. How it's tested

- `ctest`'s `gcc-pic-or1k-*` (`tests/cmake/gcc_reference.cmake`): the
  survey's C files and `tests/compiler/pic.c`, compiled with `-fPIC` at
  -O0 and -O2, the objects compared with GNU as's.

- `ctest`'s `gcc-survey-or1k-*` (`tests/cmake/gcc_reference.cmake`): the
  survey's C files compiled by `or1k-elf-gcc` at -O0 and -O2, the output
  assembled unmodified by ptasm and by `or1k-elf-as`, the objects
  compared (`tests/compiler/compare_elf.py`); `gcc-unwind-or1k` the same
  with `-fasynchronous-unwind-tables`, `.eh_frame` left out and checked
  by `llvm-dwarfdump --verify`.

- `ctest`'s `link-or1k` (`tests/cmake/link_check.cmake` mode `or1k`): GCC's
  `-S` output is regenerated, and the example must follow it
  instruction by instruction. The example is assembled with `-f elf`,
  and `tests/link/main.c` is compiled freestanding (Linux system calls:
  `l.sys 1`, number in `r11`, 64 write, 93 exit). Both are linked with
  GNU ld (`elf32or1k`) and run under `qemu-or1k`. GCC's own object must
  print the same.
- `ctest`'s `isa-or1k` (`tests/cmake/isa_reference.cmake`):
  `tests/fixtures/OR1K-class1.asm`, every Class I instruction at its
  field limits, is assembled by ptasm, and by `or1k-elf-as` after a
  mechanical memory-operand rewrite. The `.text` bytes must be identical.
- `test_elf.cpp` reads a big-endian object field by field: the header,
  section headers and a RELA entry.
- `ctest`'s `semantics-or1k`: the programs in `tests/semantics/or1k/`
  run from OR1K's micro-ops, delay slots and flags included, and meet
  their `; expect:` lines; `semantics-or1k-fail`'s must fail.
  The tester takes exceptions from `OR1K.system.json` (SPEC-SEM-30):
  `exceptions.asm` runs `l.sys`, one in a delay slot, `l.rfe`, user
  mode, a privileged SPR read and a word that is no instruction, its
  handlers at their vectors; `privilege.asm` an `l.mtspr` refused in
  user mode, SR's fixed `FO` bit and a write to the read-only VR.
  `semantics-qemu-or1k` runs the same programs in QEMU, which must
  agree; `ptsim-qemu-model` runs them on `or1ka` too (plan 0.3:E18.T59).
- `ctest`'s `abi-or1k`: the `abi` block against `or1k-elf-gcc`.

`isa-or1k` needs `or1k-elf-as` and `or1k-elf-objcopy`. The link test
is registered only when `or1k-elf-gcc`, `or1k-elf-ld` and `qemu-or1k`
are found. QEMU is found through `PTASM_QEMU_DIR`, else `PATH`.
