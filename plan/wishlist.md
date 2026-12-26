# Wish list

Work not yet placed in any V.R. Items are unnumbered; one gets a number
when it moves into an Epic.

- **MSP430's full instruction set**: the constant generator
  (exact-value forms), word-offset jumps, the autoincrement mode
  (`[R12]+` / `(%R12)+`), and the rest of the instruction set, compared
  with clang's objects.

- **ARMv6-M, left out of 0.3:E5**:
  - `BL`'s full 16 MiB range (0.3:E5 has 4 MiB): two offset bits are stored XORed with the
    sign, which needs a new key on a field's pieces (G3). ARMv7-M's `B.W` needs it too;
  - position-independent (`-fPIC`) and execute-only (`-mexecute-only`) code: their
    relocations (G11);
  - C++ unwind tables, `.ARM.exidx`, from `.fnstart` and `.save` (G15).

- **Macros** (`.MACRO`/`.ENDM`): a whole Epic, and a grammar design.
- **GCC's `-g` line directives** (the user, 2026-12-02, 0.2:E14.T6): `.file N "name"`
  and `.loc`, read into the DWARF line table as GNU as builds it from them, so a C
  program assembled by ptasm is debugged by its C lines under QEMU and Renode. Until
  then they are a clear error (0.2.5). A grammar change: `.file` takes a number
  before its string.
  The machine file's psABI code sequences (GOT setup, TLS access) could
  then be offered as ready-made macros.
- **Instruction-set states**, designed alongside
  0.2:E5.T2's models: a second instruction set inside one chip, switched at run time and in
  source, as ARM's Thumb (`BX`, `.thumb`, ELF's symbol bit 0 and
  `$a`/`$t` mapping symbols), MIPS16 and microMIPS, and x86's
  `.code16`/`.code32`/`.code64`. Not a model (which chip) but a state
  (which instruction set this code is in): `states`, a third kind of
  container beside models, chosen by a source directive, a namespace
  like a model, with a `defaultState`; a model lists the states its
  chip has. A state may change instruction size, alignment and default
  widths; a model never changes width. Its linker part, interworking
  (an ARM call to a Thumb function through `BLX` or a veneer, with
  relocations such as `R_ARM_THM_CALL`), would join 0.2:E12.
- **SPARC-class features** (from the survey of existing CPUs,
  2026-11-17): register windows, and delayed writes to state registers
  (hazard NOPs). No assembler effect; for an emulator of such a CPU.
- **Reserved bits that must be zero, and bits that don't matter**
  (2026-11-19): `unused` says only that a bit isn't a field. Encoding
  writes 0 either way, but a decoder must match a must-be-zero bit and
  ignore a don't-care one (QEMU's decodetree `0` and `-`; TableGen's
  `Inst{n} = 0` and `?`), each range classified from the CPU's
  machine-code table. Literal `bytes` forms hide this too (RV32I's
  `ECALL`, `EBREAK`, `FENCE`). E5.T1's tester decodes `unused` as
  don't-care; a generated QEMU decoder needs the split.
- **Later vocabularies and models**: floating point, SMP, OR1K's MAC
  family, scheduling models for a compiler.
- **Equivalent encodings**: `becomes` on an
  entry that has an encoding of its own, meaning "this encoding does
  exactly what that sequence does" (RVC's `C.LI` = `ADDI rd, x0, imm`);
  0.2:E5.T1's `becomes` is written to keep this possible. It would give:
  - **compressed and short forms from one rule**: RISC-V's C extension,
    ARM's Thumb-style forms, MSP430's constant generator, x86's short
    immediates, chosen by ptasm when the operands fit;
  - **semantics written once**: the short form takes them from the
    sequence, so they can't disagree;
  - **one concept** for pseudo-instructions and alternative encodings,
    told apart by whether the entry has an encoding;
  - **a disassembler that prints the short form's meaning** and a
    QEMU decoder that maps both encodings onto one translation.

  It needs a policy first: compress whenever the operands fit, or
  match GNU as exactly (which compresses only some spellings), likely
  a machine-file default with a command-line override.
- **A disassembler from the same tables**: the tables already work in
  both directions; also the strongest test oracle (0.2:E9.T1), and a step
  towards the QEMU and LLVM goals.
- **A GDB port, generated from the machine file**: BFD and opcodes
  for the ELF machine number and the disassembler, and a gdbarch
  module (registers, unwinding, breakpoints), for CPUs stock GDB
  doesn't know. LLDB (0.4:E1.A3) is the intended debugger; this is
  for later.
- **Relaxation**: re-laying out until instruction sizes settle, so a
  pseudo-instruction's expansion (0.2:E5.T1) or a branch's form can
  depend on a value only known after layout. Today a size is fixed in
  pass 1.
- **`.org` to a value defined later, as llvm-mc resolves it** (the
  user, 2026-11-21): GNU as warns and takes 0, llvm-mc resolves it;
  ptasm keeps it an error until then. It would be laid out after the
  symbols are known, as relaxation lays out.
- **Temporaries named `tmp0`, `tmp1`, ...**:
  in place of the semantics vocabulary's `t0`, `t1`, ..., which RISC-V's
  ABI names `t0`-`t6` clash with (today the loader reports the clash,
  0.2:E2.T2). A `.equ` or variable can't appear in `becomes`, so only a
  CPU with a register named like `tmp0` could clash then.
- **GCC's AMD64 output**: AMD64's
  reference is clang's output (0.2:E2.T1), and GCC's stops ptasm at
  three things today: `endbr64` (CET's branch-target marker, which GCC
  writes at every function's entry and AMD64.json doesn't list),
  `.string` (GAS's NUL-terminated string, ptasm's `.ASCIZ`), and `.` as
  the current address in an expression (`.size f, .-f`; the lexer reads
  `.-` as no token). Each would follow GNU as and llvm-mc where they
  agree.
- **Importing other descriptions into a machine file**, possible formats to look into -- how common and useful
  each is:
  - **riscv-opcodes text tables**: an ultra-simple line grammar, with
    exact bit-slice syntax (`31..25=0`); widely adopted by FPGA and ASIC
    teams. It describes only the encoding bitfields (no micro-op
    semantics or register ABI names). The best first choice: it would
    scaffold most of a machine file's encodings in seconds.
  - **QEMU decodetree (`.decode`)**: supports multi-width instructions
    (16- and 32-bit) and named field and argument sets cleanly; a
    slightly richer syntax (`%field`, `@format`, `&args`) needing a
    two-pass parser. A good second choice, for variable-length CISC or
    compressed instruction sets.
- **A ptasm studio**: a validator with a web
  front end for writing machine files -- an editor, validator and
  tester, with some auto-completion and helpers. Possibly a task for
  another developer.
  - **A machine-file linter** (the user, 2026-12-02, 0.2:E14.T6): doubtful but legal
    content, reported as advice rather than as the assembler's warnings: a field no format
    uses, a format no instruction uses, a mode set with one member, an alias that shadows
    nothing. The assembler keeps every machine-file problem an error (`-w` aside).
  - **Instruction-format diagrams** (tried 2026-12-02, 0.2:E13.A8): each
    form's bit layout drawn from `--dump-forms` as a Graphviz HTML-like
    table (bit numbers above, each field's width proportional to its
    bits, fixed bits' values shown), which Doxygen embeds from a `\dot`
    block as inline SVG. A prototype draws RV32I's ADD, BEQ and JAL
    correctly, split immediates included (BEQ's offset as `[12]`,
    `[10:5]`, `[4:1]`, `[11]`, with a line saying how they assemble).
    Limits: a table, so no arrows from pieces to the value's bits; 1-bit
    pieces need short labels; HTML output only. Alternatives that draw
    bitfields natively (WaveDrom's, Mermaid's packet diagram) Doxygen
    can't render without pre-rendered SVGs or a script.
- **Editor support**: a syntax-highlighting grammar, later a language
  server.

- **macOS and Windows**: not targets yet, but will be someday: build and test there, and bring CI back for all three.

- **Addressing-mode decidability** (from 0.2:E2.A4, 2026-11-23): whether
  equivalent Intel and AT&T operands always map to the same mode; fixed
  if a real case appears.
- **Literals wider than 64 bits** (from 0.2:E3.A4, 2026-11-23):
  recommended against -- nothing needs it, and it would redo how every
  value is stored.
- **Even register pairs** (from 0.2:E1.A4, 2026-11-23), for a SPARC
  target: an operand that names one register but means two, the even
  one and the next (SPARC's `ldd`/`std`, `%o0` meaning `%o0:%o1`); the
  register list marks which registers may start a pair, and a pattern
  that takes a pair rejects an odd one.
- **A local `.comm` at the end of `.bss`, as GNU as places it** (found
  in 0.2:E2.A5, 2026-11-24; wish-listed by the user, 2026-12-01). GCC
  writes a zero-initialised `static` as `.local x` + `.comm x,4,4`.
  llvm-mc (and ptasm) allocate it in `.bss` at that line; GNU as (x86,
  RISC-V and OR1K alike) after everything else in `.bss`, so OR1K's and
  RV32I's GCC output with such a static differs from GNU as's object in
  the symbols' offsets in `.bss` (it links and runs the same). A
  possible fix: an `elf` key, like `padSections` and `defaultSections`,
  set in RV32I.json and OR1K.json.
- **A round trip that reads compiler output** (from 0.2:E13.T3,
  2026-12-02): `tests/isa_roundtrip.py` reads plain instruction sources
  only: no syntax option, and no operand left to a linker. Reading a
  user's compiler output needs both, comparing a relocated operand by
  its relocation. It would give I386 and MSP430, which have no
  reference assembler, an independent check of real programs, and the
  CPUs with one a second check besides the reference comparison.
- **A kernel demo, in its own repository** (2026-12-01): a small MISRA C:2012
  kernel on RV32I, built by clang, ptasm and `ld.lld`, run under QEMU's `sifive_e`
  (FE310), with its own plan in the same V.R.m.E.T style. Its prerequisite, RV32I's
  privileged instructions, is 0.2:E3.A14 (done). In order, sizes in working days:
  - D1, the repository and build (1): ptasm's reference and round-trip checks run on
    the kernel's own objects;
  - D2, the kernel (4-6): 2-3 tasks, a CLINT timer tick, PMP regions per task, a
    watchdog (the FE310's AON watchdog if QEMU models it, else a software one);
  - D3, tests under QEMU (2): tasks run, a PMP violation traps, the watchdog fires on a
    hung task, checked from the UART by a script;
  - D4, the evidence set (2): requirements with IDs, a traced test report, a MISRA
    compliance summary with its deviations (cppcheck's MISRA addon);
  - D5, the same tests under Renode (2), on its HiFive1 platform, if it models PMP and
    the watchdog;
  - D6, patch and verify (3-4): a planted bug fixed in the binary with OFRAK, its
    PatchMaker calling ptasm as its assembler, then D3's and D5's tests pass;
  - D7, a Rust `no_std` variant (3-5), under the same tests;
  - D8, CAN-FD over IP, later, on a platform with a CAN controller;
  - D9, under ptsim (1), once 0.3 exports RV32I.json as QEMU and Renode resources: a
    ptsim acceptance test too.

  MISRA C first, Rust second, sharing the tests (recommended). Open decisions: the
  repository's name and location; installing OFRAK (Renode is installed now, 0.2:E11);
  buying the MISRA rule texts (optional); confirming C first. Each ptasm gap the demo
  finds becomes a ptasm Ticket (XS).

- **A VHDL route for the RTL checks** (the user, 2026-12-24, 0.3:E20.T94; high priority,
  before 1.0.1): GHDL, or GHDL's Yosys plugin to Verilog then Verilator, so VHDL cores can
  be tested: LEON3 (SPARC V8, delay slots and windows, GPL-2.0), Microwatt (POWER,
  CC-BY-4.0) and NEORV32 (RISC-V, BSD-3-Clause).
- **LEON3 as a delay-slot RTL reference with every tool** (0.3:E20.T94, 2026-12-24): when
  SPARC has a machine file and the VHDL route exists.
- **VeeR EL2 as a third RISC-V RTL reference** (0.3:E20.T94, 2026-12-24): Apache-2.0,
  `exec.log` traces each instruction with its register writes; needs Verilator 5.

- **Bochs as a target** (the user, 2026-12-24, 0.3:E20.T94): a writer for the Bochs x86
  emulator's CPU model, beside QEMU and Renode.

- **New ISAs with strong open cores** (0.3:E20.T94, the user, 2026-12-24): SPARC V8
  (LEON3), POWER (Microwatt), 68000 (fx68k), MIPS I (aoR3000), each needing a machine file
  first; 0.3:E20.T101 selected SPARC V8. LoongArch32 Reduced
  (openLA500, Verilog, MulanPSL-2.0) also, from that report.

- **Renode's MSP430X faults, checked before telling Renode** (the user, 2026-12-24, from
  0.3:E20.T98): a spike on Renode's newest release and its source's head confirms each
  departure from TI's manual (SXT, RRC/RRA, the flags of XOR, BIT, DADD, SUB/SUBC/CMP, byte
  adds) is still there and isn't ours (our program, our reading of the manual, our
  harness); then an upstream report, the user's to send.

## Dropped

- **MASM as a third Intel convention** -- out of scope.

- **A wide cross-check of every tool's output** (the user, 2026-12-06, 0.3:E6.T4): later,
  a full overlapping set of tests across GCC, LLVM, QEMU, Renode's C models and Renode's
  HDL/RTL models, using vendors' prebuilt tools as well as our own builds; cross-checked
  as widely as possible, over several CPUs where that is needed to bridge every oracle,
  aiming at two or more oracles per test.
