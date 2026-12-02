# Changelog

Notable changes to ptasm, newest first. Each release's full plan is in
`plan/<V.R>/` (`README.md`, then `README-0m.md` for each later release).
Versions are V.R.m: V.R is a planned release, m its published updates.

## [0.2.4] -- 2026-12-01

### Added
- **`--tidy-machine FILE`** (plan 0.2:E5.A8): prints a machine file
  with every operand pattern in its standard spelling and the JSON laid
  out one way (one line when it fits 100 columns), to stdout; the
  untidy-spelling warning now points at it.
- **A wrapped register display** (plan 0.2:E1.A1): `-I`'s registers
  wrap at 80 columns, and each register space has lines of its own,
  by index in hex (`Space csr: 0x001(fflags), ...`).
- **`--model NAME`** (plan 0.2:E5.A2): applies the machine file's model
  `NAME` in place of its `defaultModel`, or its `cpuName` for the
  globals alone; an instruction from another model is then unknown, as
  with `-mcpu`. `ptasm -m RV32I --model RV32I` leaves out Zicsr.
- **Registers outside the general ones, by name** (plan 0.2:E1.A5): a
  form's word may be a register space's name, a number written as one
  of its registers (`"reg, reg, imm|spr"`). OR1K's `l.mfspr r3, r0, SR`
  and `l.mtspr`; RISC-V's `csrr a0, mstatus`. Such names aren't
  reserved: elsewhere they are ordinary symbols (a label `time:`), as
  in GNU as and llvm-mc.
- **RV32I's Zicsr**, a `zicsr` model applied by default: `CSRRW`,
  `CSRRS`, `CSRRC` and their immediate forms, `csrr`, `csrw`, `csrs`,
  `csrc`, `csrwi`, `csrsi`, `csrci` and `rdcycle`/`rdtime`/`rdinstret`
  (and their `h` halves), with the 442 CSR names GNU as and llvm-mc
  both take; checked against GNU as (`isa-rv32i`, `isa-rv32i-random`).
- **Position-independent code through the GOT** (plan 0.2:E2.A5):
  - AMD64: `call`/`jmp` through memory (`call *8(%rax)`, `jmp *x(%rip)`),
    and `-fno-plt`'s `call *x@GOTPCREL(%rip)` as `R_X86_64_GOTPCRELX`;
    clang's `-fPIC` and `-fPIC -fno-plt` output for the survey matches
    llvm-mc's object (`compiler-pic-*`, `compiler-noplt-*`), and runs
    as a shared library a PIE loads (`link-shared-amd64`).
  - OR1K: GCC's `-fPIC` parts, `gotpchi`, `gotpclo`, `got`, `gotoffhi`,
    `gotoffha`, `gotofflo` and `plt`, each its own relocation type, and
    `l.jal 8` as the distance it is to OR1K's GNU as; GCC's `-fPIC` output
    for the survey matches GNU as's object (`gcc-pic-or1k-*`).
  - RV32I: `auipc rd, %got_pcrel_hi(x)` (`R_RISCV_GOT_HI20`) and its
    `%pcrel_lo`, as clang's `-fPIC` writes them; `.option pic` /
    `.option nopic` and `--pic`, after which `la` goes through the GOT,
    as GNU as and llvm-mc write it; `call f@plt`/`tail f@plt`. GCC's
    `-fPIC` output for the survey matches GNU as (`gcc-pic-rv32i-*`), and
    runs under QEMU, as does OR1K's (`link-pic-rv32i`, `link-pic-or1k`).
  - A pseudo-instruction's `when` may be `isPic()`, and an operand
    pattern's list may mix plain words and parts
    (`imm|local|reloc|@plt(local|reloc)`).
  - The machine file: `parts` on a `pcrel` field too; `pairedWith` may
    list several parts; a `pcrel` field's `distance`; and
    `elf.gotRelocations`, the types that go through the GOT: always
    relocated, against the symbol itself, even a local label
    (`.Lx@GOTPCREL` is against `.Lx`, not `.text`), as GNU as and llvm-mc
    write them.
- **`e_flags` from the machine file** (plan 0.2:E4.A11): `elf.flags`,
  each flag's value and the directive or model that sets it; OR1K's
  `.nodelay` sets `EF_OR1K_NODELAY`, as GNU as does. `compare_elf.py` compares
  `e_machine` and `e_flags` too.
- **Label differences in data as RISC-V's ADD/SUB pairs** (plan
  0.2:E3.A12): `A - B` in a data item, A and B in different sections or
  either undefined, is `R_RISCV_ADD<n>` against A and `R_RISCV_SUB<n>`
  against B, as GNU as and llvm-mc write it, for 8- to 64-bit slots
  (`elf.relocations`' `add<n>`/`sub<n>`). GCC's `-mcmodel=medany` jump
  tables were one `R_RISCV_32_PCREL`, which linked the same; `.half f -
  t` and a difference across two other sections were errors. Within one
  section it is still a constant, as llvm-mc writes it.
- **`.dword`**, where the machine file gives its width
  (`syntaxes.gas.dword`): RV32I's 64 bits, as RISC-V's GNU as and llvm-mc
  read it; `.dword sym` is `R_RISCV_64`. Elsewhere it is still an unknown
  directive, as in x86's assemblers.

### Changed
- Lines before any section directive are `.text`'s, as GNU as and
  llvm-mc read them: a later `.text` resumes that first section instead
  of starting a second one (`ORG_0` and `.text` before).
- `gcc-medany-rv32i-*` compares the objects with GNU as's too, not only
  the linked executables (but `calls`, whose `-O0` `lla` of a function
  in its own section GNU as relocates and ptasm, as llvm-mc, resolves).

### Fixed
- **An empty source writes a valid empty object** (plan 0.2:E4.A13), as
  GNU as and llvm-mc do: `-f elf` wrote a 0-byte file for a source with
  nothing in it (or only `.text`, or only `.nodelay`).
- **The LLDB debug tests no longer time out now and then**: they run
  LLDB without `DEBUGINFOD_URLS`, whose server lookup could outlast the
  session's 30 s.

## [0.2.3] -- 2026-11-24

### Changed
- **`[pc + imm]` with a constant is the displacement itself**
  (`5(%rip)` as GNU as and llvm-mc read it); a label is still its
  distance. It was the address 5.
- **AMD64.json is x86-64's integer instructions as clang writes them**,
  generated by `scripts/gen-amd64.py`: sixteen registers in four widths,
  the REX prefix, every ModRM/SIB memory shape, 8/32/64-bit forms of
  the census's instructions. Every form is checked against llvm-mc's
  bytes (`compiler-forms-amd64`). `examples/AMD64.asm` now writes clang's
  `qword ptr`; its object takes the shorter forms GAS would (`cmp $1`
  with an 8-bit immediate, `mov $14, %rdx` with 32 bits). The AMD64
  disassembler round trip gives way to that comparison.
- **A label without `.type` is `STT_NOTYPE`**, as GAS and llvm-mc write
  it (it was `STT_FUNC`). AMD64's golden object changed accordingly.
- **`*%reg` is the register's value** as a jump's or call's target (it
  was read as `[reg]`), as GAS and llvm-mc read it.
- **A name used but never defined is external**, as GAS and llvm-mc
  make it: an undefined global symbol in `-f elf`, for the linker, and
  an error in `bin`, `hex` and `srec` ("undefined symbol 'x'; only -f
  elf can leave it for a linker"). Compilers never write `.extern`. An
  undefined `.L` name, or one in `.EQU`/`.ORG`/`.ALIGN`/`.SPACE`/`.size`,
  is still an error at once.
- **A relocation against a local label names its section's symbol**,
  the label's offset in the addend, as GAS and llvm-mc write it (in a
  mergeable section with an addend, the label's own symbol stays).
  AMD64's golden object changed accordingly; the linked programs are
  the same.
- **About 6 times faster on source with pseudo-instructions**: 400
  blocks of the scaling test's code take 0.57 s, from 3.61 s in 0.2.2,
  the output identical. The two changes below give 3.5 times and a
  further 1.8 times.
- **The source parses about 3.5 times faster**: ANTLR's fast SLL
  prediction first, its full LL only after a syntax error, so messages
  are unchanged.
- **`becomes` is compiled into macros when the machine file loads**:
  each expansion's instructions are checked against every form of the
  pseudo-instruction then, not when a source first uses one, and a
  pseudo-instruction line is no longer parsed again. Together, 400
  blocks of the scaling test's code assemble in 0.57 s, from 3.61 s.
  `-I --semantics` and `--dump-forms` show each step's real form and
  what fills its fields. An operand inside an expansion's brackets is
  now a register or a number in every form of the pseudo-instruction
  (a memory operand can only be used whole); a depth-0 sum
  (`value + 4`) was never supported and still isn't.

### Added
- **RISC-V thread-local variables** (plan 0.2:E3.A11): GCC's
  local-exec TLS code assembles to GNU as's object (`gcc-tls-rv32i`):
  `%tprel_hi`, `%tprel_lo` and the `%tprel_add` marker on `add` (a new
  field kind, `"marker": true`, relocated with no bits); `.tbss` and
  `.tdata` (`SHF_TLS`, the `T` flag); `STT_TLS` symbols, relocated
  against by their own symbol.
- **A man page, `ptasm.1`** (plan 0.2:E4.A8), installed with the binary:
  written by `scripts/gen-man.py` from SPEC §1, the one place an option
  is described; a test keeps the two the same.
- **`.include "file"`** (plan 0.2:E2.A7), found as GNU as and llvm-mc
  find it: from the current directory, then each `--include-dir DIR`
  (GNU as's `-I`; ptasm's `-I` is `--isa`). Messages name the included
  file and its own line; `-g`'s line table and `-MD` name it too.
- **Relocation sections are flagged `SHF_INFO_LINK`** (plan 0.2:E4.A12),
  as GNU as and llvm-mc flag them; `compare_elf.py` checks it.
  `AMD64.elf.expected` changed accordingly (two flag bytes).
- **`.space size, fill`** (plan 0.2:E2.A9): the fill's low byte, as GNU
  as and llvm-mc write it; ignored in `.bss`, as both ignore it.
- **RISC-V's `lla` and `la`, and loads and stores of a symbol**
  (`lw a5,counter`, `sw a5,counter,a4`), as `%pcrel_hi`/`%pcrel_lo`
  pairs (plan 0.2:E3.T1): what GCC writes for `-mcmodel=medany`. Its
  output for the survey files, linked by GNU ld, makes GNU as's
  executables (`gcc-medany-rv32i-*`); the code is llvm-mc's byte for
  byte, which resolves a pair to a label in the same section where GNU
  as relocates it.
  - **`lla` of a constant** is `li`'s instructions, as both write it
    (plan 0.2:E3.A13): a `becomes` alternative may test
    `constant(name)`, and one with a `when` needs instructions only for
    the forms where its operand is a number.
  - **Numbered labels** in the source, as GNU as writes them: `1:`,
    named `1b` and `1f`; and in a `becomes` expansion, where each
    expansion's label is its own.
  - **A field's `parts`**: an address part's own relocation type and the
    part it pairs with (`"%pcrel_lo": {"relocation": 24, "pairedWith":
    "%pcrel_hi"}`). A `%pcrel_lo` whose `%pcrel_hi` was relocated names
    the `auipc`'s label itself, kept in `.symtab` as llvm-mc names its
    own (`.Ltmp0`), as GNU ld requires; a `pcrel` field may `round`.
- **E2.T2 completed**: GCC's RV32I and OR1K unwind information
  assembles and verifies (`gcc-unwind-*`), and LLDB backtraces through a
  ptasm-assembled RV32I call chain under QEMU (`debug-lldb-backtrace-qemu`).
- **RISC-V's `call` and `tail`** (plan 0.2:E3.T1): a pseudo-instruction's
  alternative may name one relocation for its whole expansion
  (`"relocation": {"type": "sequence:call", "of": "target"}`), so they
  are `AUIPC` + `JALR` under one `R_RISCV_CALL_PLT`, as GNU as writes them.
  GCC's RV32I output for the survey now matches GNU as's objects too
  (`gcc-survey-rv32i-*`, with `compare_elf.py --local-as-section` for the
  documented deviation).
- **GCC's OR1K output matches GNU as's object** (plan 0.2:E2.T2), all
  four survey files at -O0 and -O2 (`gcc-survey-or1k-*`): `l.mul`, and
  the machine file's `elf.padSections` and `elf.defaultSections`. For
  RISC-V, `elf.mappingSymbols` (`$xrv32i2p1`), and `jalr rs` through a
  form written as another instruction (a form-level `becomes`); its
  local-symbol relocations stay a documented deviation from GNU as.
  A semantics temporary named like a register (RISC-V's `t0`) is now an
  error.
- **GNU as's syntax for RISC-V and OR1K, as GCC writes it** (plan
  0.2:E2.T2, steps 1 and 3): `disp(reg)` and `part(sym)(reg)` operands
  in Intel syntax for every CPU; RISC-V's `x` and ABI register names;
  `.` as the current address; `.string`, `.half`, `.zero`;
  `.section .text` and names with `-`; `syntaxes.gas` for `.word`'s
  width and `.align`'s meaning (RISC-V's power of two); `.attribute`
  written as `.riscv.attributes` as GNU as writes it (`elf.attributes`);
  `.option nopic`; GCC's `.set .LANCHOR0, . + 0` anchors; RISC-V's
  `bgt`/`ble`/`bgtu`/`bleu`. A `.local` common is `STT_OBJECT`, as both
  assemblers make it. **RV32I's `.ALIGN n` now means 2 to the power n**,
  and RV32I's and OR1K's `.WORD` is 4 bytes; their examples changed to
  match (`.ALIGN 2`, `.HALF`/`.SHORT`).
- **Formulas** (plan 0.2:E2.A1): expressions are GNU as's -- parentheses,
  `* / % << >> | & ^ !`, the comparisons, `&& ||`, unary `- + ~ !`, with
  GNU as's precedence, as GNU as and llvm-mc agree. A sum of names and
  numbers is an operand's terms as before; any other part is a formula,
  a constant worked out once its names are known (labels only in
  differences, followed through relaxation). Intel addresses take them
  too (`[rbp - 2*4]`). Checked against llvm-mc in both syntaxes
  (`compiler-formulas-amd64`, `compiler-formulas-intel-amd64`). `- -16`
  is now 16, as GNU as reads it; it was an error.
- **Unwind information** (plan 0.2:E4.T3): the `.cfi_*` directives
  compilers write (`startproc`, `endproc`, `def_cfa`, `def_cfa_offset`,
  `def_cfa_register`, `offset`, `restore`, `remember_state`,
  `restore_state`, `sections`) are written as `.eh_frame`, and as
  `.debug_frame` where `.cfi_sections` asks, laid out as llvm-mc writes
  them; clang's AMD64 output now matches llvm-mc's object whole. The
  CIE comes from the machine file's `abi`: a new `unwind` group names
  its facts, each worked out when left out. Register entries take a
  `dwarf` number (default: a whole register's number). Another
  `.cfi_*` is now an error; they were all ignored.
- **Forms by operand width and value range** (plan 0.2:E1.T2): a
  pattern word may carry a width (`reg32`, `imm8`) and a memory operand
  one after its brackets (`[reg + imm8]:32`); a machine file's
  `syntaxes` give AT&T's suffixes and aliases and Intel's `dword ptr`
  words. A line takes the smallest encoding whose widths and value
  ranges fit, as GNU as and llvm-mc do; checked byte for byte against
  llvm-mc on a test machine (`tests/fixtures/widths-cpu.json`).
- **Values known only later** (plan 0.2:E2.A2): a `.equ` (and GAS's
  `.equ name, expr` / `.set name, expr` spelling) may name what is
  defined later, and one naming labels follows the layout; a `.space`
  may take a size defined later; a constant not known in pass 1 starts
  at its smallest form and grows, as llvm-mc's do. Checked against
  llvm-mc (`compiler-deferred-amd64`).
- **A value word, `imm=N`**: a form taking one constant only, ranked as
  a named register; AMD64's shifts by 1 take `D1`, as GNU as and llvm-mc
  write them.
- **Branch relaxation** (plan 0.2:E3.T2): a jump whose short form can't
  reach its target takes the long one, until the layout settles -- the
  smallest layout, as GNU as and llvm-mc find; also a jump to a name
  found external after pass 1. For machine files naming widths (AMD64).
  Checked against llvm-mc (`compiler-relaxation-amd64`).
- **clang's AMD64 output assembles unmodified and matches llvm-mc's
  object** (plan 0.2:E2.T1's goal; `.eh_frame` too, since E4.T3): four C
  files at `-O0` and `-O2 -fno-vectorize -fno-slp-vectorize`, AT&T and
  Intel, compiled by the tests each run (`compiler-survey-*`).
- **Address parts after the symbol**: `sym@PLT`, `sym@GOTPCREL(%rip)`,
  Intel `[rip + sym@GOTPCREL]`, with their own relocation types
  (`"pcrel32:@plt"`; AMD64: `R_X86_64_PLT32`, `R_X86_64_REX_GOTPCRELX`).
- **A jump table's label differences**: `.long .LBB2_1-.LJTI2_0` is a
  PC-relative relocation against the target, as GNU as and llvm-mc
  write it.
- **NOPs as code padding** (plan 0.2:E2.A3): a machine file's `"nops"`;
  `.p2align` with no fill pads code with them, as llvm-mc does.
- **Zeros in `.bss`** (`.quad 0`) are reserved space, as GNU as and
  llvm-mc take them.
- **Scaled indexes without a displacement or scale**: AT&T's
  `(%rdi,%rcx,4)` and `(%rdi,%rcx)`, the mode `[reg + reg * imm]`; Intel's
  `[rdi + rcx*4 + 8]`, `[rdi + 4*rcx]`, `[rdi + rcx]`.
- **An optional byte** (plan 0.2:E1.T2): a `con` field marked
  `"optional"` drops its byte when the rest of it would be 0, unless a
  register `"requires"` it -- x86's REX prefix, checked byte for byte
  against llvm-mc (`tests/fixtures/rex-cpu.json`).
- **A register named in a pattern** (plan 0.2:E1.A2): `"reg64, cl"`,
  `"[rsp + imm8]:32, imm8"`; such a form beats the general ones for that
  register. A form may be `{"error": "message"}`, reported at a line
  that takes it. Checked against llvm-mc's bytes for x86's accumulator
  and `%rsp` forms.
- **GAS's directives, as compilers write them** (plan 0.2:E2.T1, the
  first step): `.section` with a quoted name, flags, type and entry
  size; `.p2align` and `.balign` with a fill and a most; `.type`,
  `.size` (after layout, so `.Lfunc_end0 - main`), `.local`, `.comm`,
  `.file`, `.ident` (a `.comment` section), `.short`; `.intel_syntax
  noprefix`, `.cfi_*` and `.addrsig` accepted. Dotted labels
  (`.LBB0_2:`), left out of `.symtab` as GAS does. GAS's string escapes
  (`\"`, octal, hex). `.BYTE` takes decimal numbers and labels. The ELF
  object writes symbol types and sizes, a FILE symbol, common symbols,
  and the sections' own flags; a test checks ptasm's object against
  llvm-mc's for the same source (`tests/compiler/`).
- **`-I` lists the pseudo-instructions**, each form marked, with its
  alternatives' sizes: `LI reg, imm  -> becomes: 4, 4 or 8 bytes`.
- **The randomized tests compare pseudo-instructions with GNU as**:
  RV32I's `LI` (at the 12-bit and `%lo` = 0 edges and random 32-bit
  values), `MV`, `J`, `JR`, `NOP` and `RET`, byte for byte.

### Fixed
- The listing no longer shows the labels ptasm places itself (`.`'s
  `.Lhere@1`).
- A form's address part may have `_` in its name (`%pcrel_lo`); it was
  read as two words.
- A compiled Python file, committed by mistake with the scaling test,
  is removed.
- A listing named a dotted label's section after the label itself.
- A failing GNU as comparison names the first differing word in under
  a second; on megabytes of output it took minutes.

## [0.2.2] -- 2026-11-20

### Added
- **Instruction semantics** in the machine file: `sem` on an
  instruction, a form or a mode set, in micro-ops
  (`set(rd, add(rs1, rs2)); if(setcc(rs1, rs2, eq), set(PC, b_off))`);
  shared ones in `semSets`, filled from `semArgs`; flags on the
  register list (`"flags": {"C": 0, "Z": 1}`); `helpers` for what the
  micro-ops can't express. ptasm checks them when it loads the file
  (each operation, every name, the writes) and keeps them with each
  form; the assembler's output doesn't change.
- **The `abi` block**: the calling convention a compiler and a debugger
  need (stack, link and frame registers, argument and return
  registers with their pair, variadic and aggregate rules, struct
  return, callee-saved registers, C types, the breakpoint instruction),
  checked when the file loads. RV32I and OR1K have one, checked
  against GCC (ctest label `abi`).
- **`delaySlot`** on a mode set or an instruction; OR1K's jumps and
  branches have 1.
- **RV32I's semantics**, for every instruction, and `x0` in its
  register list, reading as 0.
- **OR1K's semantics**, for every instruction, with its delay slots;
  its register list (`r0` reading as 0; `SR` with the flags `F`, `CY`,
  `OV`; `EPCR`, `ESR`), the helpers for `l.mfspr`/`l.mtspr`, and
  `l.trap`, its breakpoint.
- **MSP430's register list**: `SP`, and `SR` with its flags.
- A register-list entry may be named `R<n>` when it describes register
  n itself (`"r0": {"number": 0, "const": 0}`).
- **`--dump-forms`**: every instruction form as ptasm expanded it, as
  JSON, with its worked-out facts.
- **Facts worked out from the semantics**: registers and flags read and
  written, operand roles, control flow, loads and stores, side effects,
  commutativity, moves, each pc-relative field's call or jump; shown by
  `-I --semantics`. An instruction may write `target`, `commutes` or
  `sideEffects`, agreeing, or override them in `replace`.

- **Pseudo-instructions, `becomes`**: an instruction written as the
  real instructions it is assembled as, in assembly text, with
  alternatives by `fits`/`fitsu` chosen in pass 1. RV32I's `MV`, `LI`,
  `J`, `JR`, `NOP` and `RET` are now written so, with the same bytes;
  `LI` also takes any 32-bit value as GNU as assembles it: `ADDI`,
  `LUI` alone (`fitsu(%lo(value), 0)`), or both. A named operand may
  sit inside a memory operand (`[rs + off]`).
- **`$n` and `ea(n)`**: an operand's value and address, whatever its
  addressing mode, so one `sem` serves every form; the plain modes are
  worked out, others written in `operandSemantics`. TESTCPU-0 gains
  `ZMV`, `ZST`, `ZLEA`, `ZHALT` and the pseudo-instructions `ZPEEK` and
  `ZPOKE` to test them, and `description.regBits`.

- **A scaling test** (release tier, `perf-scaling-rv32i`): 4N blocks
  of code must cost about 4 times N blocks, by callgrind's instruction
  count, so an accidentally quadratic pass is caught.

### Changed
- **A pc-relative field's `target` is each form's**: worked out from
  its semantics where it has them, else the instruction's `target`,
  else the field's. RV32I's `j_off` and `b_off` and OR1K's `n26` no
  longer write it; `JAL` and `l.jal` are now calls. Output is
  unchanged: their fields name their relocation types.
- **The semantics tester** (`tests/semantics/ptsem.py`, ctest label
  `semantics`): programs run from a machine file's micro-ops, decoded
  from ptasm's own forms, checked against their `; expect:` lines; and
  cross-checked under QEMU (`qemu_check.py`, label `qemu`): RV32I's and
  OR1K's programs end in the same state in both.

## [0.2.1] -- 2026-11-18

### Added
- **Machine files that build on others**: `include` lists the files a
  machine file builds on (an instruction set and its extensions), merged
  first; `replace` changes what they give, `null` removing a key. A
  change to an inherited value outside `replace` is an error, as are
  conflicting values from two includes; a file with no `cpuName` is a
  fragment, only included. A problem in an included file is reported at
  that file, and `-MD`'s make rule names every file read.
- **Models**: named variants of a CPU in one machine file, each a
  container of the instructions (and fields, formats...) it adds, its
  own `replace`, and the models it builds on (`base`); `defaultModel`
  names the one applied.
- **`-I --origins`**: each instruction with the file and model that
  defined it, and every file that changed or removed it.
- **`--dump-machine`**: the machine file as ptasm loaded it, includes
  merged and its model applied, as JSON.
- **A register list** in the machine file (`registers`, and
  `description.regBits`): names for the registers, with their numbers,
  widths, roles, constants, parts of other registers (`parent`, `lsb`,
  `writes`), aliases, and registers outside the general ones (`space`,
  `index`); shown by `-I`, and by `-I --origins` with where each came
  from.
- **Register names in source**: `MOV RBX, RDI`, `[RIP + msg]`, `%rax`,
  in any case, from the CPU's register list; `R<n>` and `PC` keep
  working on every CPU. Inside brackets the terms may come in any order
  (`[4 + RBX]`). AMD64 names its registers (`RAX`...`RDI`, `RIP`).
  A register's name can't be a label, a constant or a symbol, and a
  register isn't a value.
- **A grammar for the machine file's strings** (`ptasmMachine.g4`):
  operand patterns are parsed by it, so spacing no longer matters; an
  untidily spaced pattern is a warning, and is read in the standard
  spelling. The same grammar reads semantics, conditions and `becomes`
  text, for what 0.2 builds next.

### Changed
- **`RIP` is AMD64's name**, from its register list, no longer a keyword
  on every CPU; `PC` still is. `TESTCPU-0.s` now writes `%PC`.

### Fixed
- **A plain `cmake -B build`** configures again; the unused `install`
  preset (a CMake package export of ptasm's internal library) is gone.
- **A jump or call to a `.GLOBAL` label in its own section** is
  relocated on OR1K and RV32I, as their GNU assemblers do, so the linker
  can bind the label elsewhere; before, only x86's rule (jumps resolved)
  was applied, to every target, and OR1K's and RV32I's calls weren't
  relocated either. The new `elf.globalJumps` (`"relocate"`, the
  default, or `"resolve"`) says which; AMD64, I386 and, for now, MSP430
  resolve.

## [0.1.3] -- 2026-11-17

### Added
- **`--defsym NAME=value`**: define a constant from the command line, as
  GAS's `--defsym` does.
- **`-MD` and `-MF`**: write a make rule of the files a run read (the
  source and the machine file), as GCC's flags of the same names.
- **`-g`**: DWARF 5 source-line debug information in `-f elf` objects
  (compile unit, line table, address ranges), with the same rows as GNU
  as `-g`, so a debugger can break on and step through source lines.
  MSP430's machine file gains `"addr32": 1` for it.
- **`-` as stdout** for `-o`, `-l` and `-MF`, as GNU tools take it,
  instead of a file named `-`.
- **`--list-machines`**: the machine files a bare `-m` name can find,
  folder by folder in lookup order, each with its CPU's name.
- **`--diagnostics-format=text|json|sarif`**: warnings and errors as
  JSON (one object per line) or a SARIF 2.1.0 log, for IDEs and CI
  annotations, as GCC's `-fdiagnostics-format`.
- **Debugging, end to end**: a `-g` RV32I program debugged in LLDB
  under QEMU and Renode (break on a source line, read registers, step),
  as ctest's `debug` label when the tools are found.
- **Test depth**: randomized encoder tests against GNU as (RV32I, OR1K),
  and round trips through `objdump`/`llvm-objdump` for RV32I, OR1K,
  AMD64, I386 and MSP430.

### Changed
- **Listing**: long data wraps in rows of 16 bytes, as four-byte words,
  instead of rows as wide as the longest instruction.
- **clang-tidy finds nothing**: the baseline
  (`scripts/clang-tidy-baseline.txt`) is empty, so `scripts/verify.sh
  --tidy` fails on any new warning.

## [0.1.2] -- 2026-11-16

### Added
- **Installing**: `cmake --install <build> --component ptasm` installs
  `bin/ptasm`, the machine files (`share/ptasm/machines`) and the
  licenses. A bare `-m` name is looked up in `$PTASM_MACHINES`, then the
  installed folder, then the source tree's `machines/`.
- **`$schema` in machine files**, so editors check and complete them
  against `machines/cpu_schema.json`; every shipped machine file names it.
- **Fuzzing**: two libFuzzer harnesses (source text, and cpu.json text)
  in `tests/fuzz/`, with replay tests of each finding and the seeds;
  `scripts/fuzz.sh` (which also builds and refreshes a local corpus),
  and part of `scripts/verify.sh --release`.
- **A private CPU overlay**: a git-ignored `prototype/` folder of machine
  files, examples and golden files that the build tests.
- `docs/DESIGN.md` and `docs/ARCHITECTURE.md`; `CONTRIBUTING.md`; this
  change log.

### Fixed
- Source that isn't valid UTF-8 is a syntax error at the first bad
  byte's line and column, instead of a message with no position.
- A number too large for a double in a cpu.json (`1e400`) is reported
  as invalid JSON in that file, instead of a message without the file.
- The `default` preset (built without tests) configures again.
- A cpu.json field whose bits can't be placed (a negative `lsb`, say) is
  reported and left out, instead of being written out of bounds while
  the file loads.

### Changed
- Every document checked against the code and rewritten where it had
  drifted.

## [0.1.1] -- 2026-11-10

The first public release.

- A table-driven assembler: each CPU is a JSON machine file
  (`machines/<CPU>.json`) of fields, formats, operand modes and
  encodings, checked completely when it loads.
- Intel and AT&T syntax; GAS-style directives, sections and symbols,
  `.EQU` and `.SET` constants, `.GLOBAL` and `.EXTERN`.
- Output: a flat binary, Intel HEX and Motorola S-records (32-bit
  addresses), ELF relocatable objects (32- and 64-bit, either byte
  order, REL or RELA), and a MASM-style listing.
- No silent errors: a value, address or encoding that doesn't fit is an
  error with its line, and a run with any error writes nothing.
- Targets: AMD64, i386, MSP430, RV32I and OpenRISC 1000, checked against
  GNU or LLVM tools, and linked and run where possible; SAP-1; TESTCPU-0.
