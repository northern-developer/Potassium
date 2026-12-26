# ptasm architecture

How ptasm is built, for anyone changing it: the pipeline, the data each
stage hands the next, the rules that keep the stages apart, and where
to make each kind of change. Read `docs/DESIGN.md` first for the model
(operands -> modes -> form -> encoding -> bytes); `docs/SPEC.md` is the
behavior this code must keep. §10 names each element and interface,
`[ARCH-<n>]`, with the SPEC areas it implements and its source.

## 1. The pipeline

```
main
 |-- Cli(argc, argv) --------------------> Options
 |     (without -m: each option left out from the settings file)
 |-- Diagnostics (stderr; -w sets warnOnly; text, JSON or SARIF)
 |-- the settings file's problems: report, stop
 |-- --list-machines, -I, --tidy-machine, --dump-machine/--dump-forms,
 |     --check-system, --check-board: print or check, stop
 |-- loadCpuFile(path, Diagnostics, model) -> LoadedCpu: Cpu + Machine
 |     (its includes merged, the model applied, every form and
 |      semantics built and checked)
 |-- identity(LoadedCpu)                   version, commit, machine, hash
 |-- writer = Options.format->make(WriterSettings, with the identity)
 |-- writer->checkMachine(machine)         can this format take this CPU?
 |-- any error so far: the summary line, stop
 |-- Bom bom{move(machine)}                the Bom owns the Machine
 |-- Assembler(cpu, bom, diagnostics).assemble(sourceText)
 |     |-- GCC's -g line directives reported and blanked
 |     |-- ANTLR parse (src/grammar/ptasm.g4; Intel or AT&T entry rule)
 |     |-- AsmParser: parse tree -> SourceStatements
 |     |-- run the statements:  SymbolTable, Layout   (pass 1: sizes, addresses)
 |     |-- relax: lay out again until no line grows    (pass 2, when needed)
 |     |-- Layout: place the named sections            (pass 3)
 |     |-- OperandClassifier: resolve operands, relocation symbols (pass 4)
 |     `-- Encoder: form lookup, fields -> bytes + relocations      (pass 5)
 |-- writer->check(bom, diagnostics)       what the format can't hold
 |-- if no errors: writer->write(bom, out); the listing likewise;
 |     -MD's make rule (the source, its .includes, every machine file)
 `-- the summary line; exit 1 on any error, 2 when -w left
       something out, else 0
```

Each stage reads the previous one's result and nothing earlier: the
writers never see source text or the machine file's encodings, and the
encoder never sees the command line.

## 2. Folders

| Folder | Holds |
|---|---|
| `src/ptbsp/` | `ptbsp`'s `main`; `LinkerScript` (`link.ld`); `StartCode` (`start.asm` from the processor's templates, with its trap entry; `board.inc`); `RenodePlatform` (`board.repl`, Renode's platform for the board). |
| `src/ptsim/` | `ptsim`'s `main`; `DecodeTree` (`insns.decode`, QEMU's decodetree, one for each instruction width); `QemuTarget`, `Translate` (`translate.c`), `Emulator` (the names in which QEMU and Renode's tlib differ), `RenodeTarget` (the CPU as a tlib target, with its C# class), `CpuFiles` (the CPU state, helpers and build files), `SystemParts` (what the system file gives them: exceptions, reset, access), `InterruptParts` (the interrupt inputs and the timer), `BoardFiles` (QEMU's configuration, the board) and `DeviceFiles` (the board's own device models). |
| `src/cli/` | `main`, `Cli` (command line -> `Options`), `Formats` (the `-f` table: name, extension, writer), `Settings` (the settings file: found, read, checked, written), `Identity` (the identity string, with its SHA-256). |
| `src/cpu/` | `Cpu` and `Machine` (`loadCpuFile`, `loadCpu`); `MachineFile` (`include`, `replace`, models: the files merged into one before it is read); `InstructionSet` (fields, formats, modes, mode sets, instructions, `becomes`; every form built and checked at load), `Form`; `Semantics` (each form's micro-ops, checked, and the facts worked out from them), `Abi`; `MachineGrammar` (the small languages' parser); `FormsJson` (`--dump-forms`), `TidyMachine` (`--tidy-machine`, `--tidy-system`, `--tidy-board`); `FileKind` (each format file's `kind` and `schemaVersion`, checked, and a version-1 file rewritten); `Reading` (what the system and board readers share: unknown keys, numbers). |
| `src/util/` | What every tool shares, each once: `Text` (`upper`, `lower`, `hex`, `ident`, `fill`), `Files` (opening and writing files), the header-only `Bits.h` (`mask`, the address-space check) and `DiagnosticsOptions.h` (`--diagnostics-format` and `--fatal-warnings` for ptbsp and ptsim); `include/ptasm/writers/Labels.h`, which labels the writers hide. |
| `src/assembler/` | `AsmParser`, `GasDirectives` (the directives compilers write, §4.3 of SPEC), `Includes` (`.include`), `Assembler`, `SymbolTable`, `Layout`, `OperandClassifier`, `Encoder`, `Diagnostics`, and the data types (`Bom.h`, `SourceStatement.h`, `SourceMap.h`). |
| `src/writers/` | `ObjectWriter` and one writer per format: `BinWriter`, `RecordWriter` (`IntelHexWriter`, `SRecordWriter`), `ElfWriter` (with `-g`, the DWARF sections `DwarfWriter`'s `buildDwarf` makes, and `.cfi_*`'s frames `buildFrames` makes, `Dwarf.h`), `ListingWriter`. |
| `src/grammar/` | `ptasm.g4` (the source language) and `ptasmMachine.g4` (the small languages inside a machine file's strings: operand patterns, semantics, conditions, `becomes` text), with their committed generated parsers (`generated/`, rebuilt by the `regen-parser` target). |
| `include/ptasm/` | Headers, mirroring `src/`. |
| `machines/` | The machine files `-m` loads, and `machine_schema.json`; a CPU's system file, `<CPU>.system.json`, and `system_schema.json`; the boards, `<board>.board.json`, the device catalogue, `devices.json`, and their schemas; `ptbsp`'s templates, `<CPU>.start.asm` and `<CPU>.trap.asm`; `settings_schema.json`. |
| `tests/` | doctest suites, `tests/cmake/` scripted checks, `fixtures/`, `golden/`, `link/`, `compiler/` (compiler output and its reference comparison), `semantics/`, `abi/`, `debug/` (LLDB sessions), `fuzz/`, `perf/`, `ptbsp/` (its command line, its files linked and run on QEMU from reset), `ptsim/` (its command line, its decoder against QEMU's, the three-way check of its target built in QEMU, its Renode CPU built and compared), `rtl/` (programs compared with a CPU's own RTL). |
| `scripts/` | `verify.sh` (the test tiers), `trace.py` (the requirement, architecture, assumption and defect IDs against the documents and tests), `validate.py` (the validation kit), `verification-report.py` (each release's verification report), `records.py` (the change record), `compliance.py` (the compliance map), `gen-sbom.py`, `gen-man.py`, `update-tracker.py`, `fuzz.sh`; helpers for writing machine files and tests: `gen-amd64.py`, `migrate-cpu-json.py`, `to_att.py`. |

Two static libraries. **`libptasm`** (the CMake target `ptasm-lib`) is
what reads and checks the machine file: `src/cpu/` (with
`MachineGrammar`, over `ptasmMachine.g4`'s parser), `src/util/` and `Diagnostics`.
It depends on nothing else here, so the other tools link it alone:
`ptbsp` and `ptsim` do, and the planned `ptllvm` will. `ptasm-core` is the assembler, the
writers and the command line, on top of it; the `ptasm` executable is
`main` over both.

## 3. Data model

The types every stage shares, from source to output.

- **`SourceStatement`** (`SourceStatement.h`): what `AsmParser` makes of
  one line -- a `Label`, a directive (`Org`, `Equ`, `Set`, `Global`,
  `Extern`, `Section`, `Align`, `Space`, `Cfi`, ...) or a `Statement`.
  Expressions are left unevaluated: a sum of terms, and each formula
  (an operator other than `+`/`-`, plan 0.2:E2.A1) an `Equ` of its own,
  a hidden constant the sum names, before the line.
- **`Statement`** (`Bom.h`): a line that becomes bytes. Its `kind` is a
  variant -- `Instruction` (mnemonic, `Form`, operands), `Data` (slots),
  `Reserve` (zero bytes: `.SPACE`, `.ALIGN` padding), `Bytes` (as
  written: `.BYTE`, strings) --
  under a shared address, size, bytes, line number and relocations. An
  instruction expanded from a pseudo-instruction also records which, and
  its part, k of n (`expansion`).
- **`Operand`**: one written operand, in Intel order -- its `ArgType`,
  register number, expression terms, position (`op1` = 0), address part
  (`%hi`), and after pass 3 its value and relocation symbol.
- **`Form`** (`Form.h`): one `Mode` per operand (bracket depth and its
  `Word`s: `reg`, `imm`, `local`, `reloc`, `pc`, `scale`). Encodings are
  looked up by `(mnemonic, Form)`; the text `"reg, [reg + imm]"` exists
  only in machine files and messages.
- **`Cpu`** (the instruction set with its forms' semantics,
  `maxOperands`) and **`Machine`** (`cpuName`, `Description`, optional
  `Elf`, the register list, `syntaxes`, `nops`, helpers, the `abi`):
  the two halves of a loaded machine file, made by `loadCpuFile` as a
  `LoadedCpu`, which also lists the files read and each definition's
  history (`--origins`). `Cpu` is borrowed const; `Machine` is moved into the
  `Bom`.
- **`Bom`**: the finished build -- the `Machine`, the `Section`s with
  their `Statement`s and relocations, and the symbol tables. It is the
  only thing a writer reads, so a hand-built `Bom` tests any writer.
  `docs/BOM.md` describes it.

## 4. Passes and their invariants

1. **Parse and run statements.** Labels get addresses in their section;
   a pseudo-instruction is expanded into its real instructions, the
   alternative chosen from what is known now (`becomes`, compiled into
   macros when the machine file loads, so nothing is parsed here), each
   its own `Statement` on the line's number; each line gets its size from the
   form found now (an undefined name counts as a local label while
   sizing). `.ORG` and `.ALIGN` evaluate their expressions here, so they
   can't refer forward; a `.EQU` or `.SPACE` naming something later is
   deferred (plan 0.2:E2.A2): the constant resolved after pass 1
   (`Assembler::resolveLater`), the space sized by the re-layout.
2. **Relaxation** (plan 0.2:E3.T2; a machine file naming widths, or one
   with a deferred `.SPACE`).
   Each section is laid out again from its start (`Layout::reflow`:
   lines, labels and their symbols, each `.p2align`'s padding by its
   rule), and each line naming a label takes its form again
   (`Encoder::chooseForm` with a `Reach`: a form whose pcrel field
   doesn't reach a local target, or smaller than the line, is passed
   over), until no line grows. Sizes only grow, so it ends.
3. **Layout.** Named sections are placed after the absolute content, in
   order of first appearance, each aligned. Every label now has its
   final address.
4. **Resolve.** Every operand expression becomes one number and, if it
   is an address the linker must finish, one relocation symbol.
5. **Encode.** The form is looked up again, with the same reach rule;
   **its size must equal the size relaxation left** (pass 1's, for a
   machine file without widths), or it's an error (a size can't change
   after layout). Fields
   are written; relocations are recorded against the field's bytes.

Invariants every change must keep:

- A run with any error writes no output file (`-o` or `-l`).
- Every bit of an instruction form is filled exactly once (checked when
  the machine file loads, not per line).
- A value that doesn't fit its field is an error, never truncated.
- Every golden file is byte-identical unless the change means to alter
  output, and then it's regenerated through the real CLI.

## 5. Boundaries

- **Ownership**: `main` owns `Options`, `Diagnostics`, `Cpu` and `Bom`
  on its stack; everything else borrows them for one call. `Assembler`
  owns `SymbolTable`, `Layout`, `OperandClassifier` and `Encoder` for
  one run and leaves its results in the `Bom`.
- **Who reads what**: `Encoder` reads `const Cpu&` and the `Bom`'s
  `Machine`. Writers read only `const Bom&` (and `Diagnostics&` in
  `check`). Nothing past `main` sees `Options`; a writer gets only the
  settings it needs (`WriterSettings`).
- **Problems** go to `Diagnostics`, with a category that sets their
  severity (`docs/SPEC.md` §9); assembly continues so a run reports
  everything. Messages are sorted and printed once, at the end.
- **CPU knowledge** lives only in `machines/`. No C++ names a target
  CPU; a CPU-specific need becomes a machine file construct.

## 6. Where to make a change

| Change | Touches |
|---|---|
| A new target CPU | A `machines/<CPU>.json`, an example pair in `examples/`, `docs/cpus/<CPU>.md`; no C++. Add a link or ISA check if real tools exist for it. |
| A new directive | `ptasm.g4` (then `regen-parser`), a `SourceStatement` kind or `Statement` data, `AsmParser`, the `Assembler`'s statement run; `docs/SPEC.md` §4. |
| A new field build kind | `Build` in `InstructionSet.h`, its load-time checks, `Encoder`, `machine_schema.json`, `docs/SPEC.md` §6.3. |
| A new addressing mode | `Word`/`Mode` (`Form.h`), the grammar's operand rules, `AsmParser`, `OperandClassifier`; `docs/SPEC.md` §3 and §6.5. |
| A new output format | An `ObjectWriter` subclass (`checkMachine`, `check`, `write`) and one row in `outputFormats()`; `docs/SPEC.md` §8. |
| A new message | `Diagnostics` with the right category; a test in `test_errors.cpp` or `test_diagnostics.cpp`. |

A grammar change, or a change to `Statement` or `Bom`, is a design
change: it is written up (a Ticket) and agreed before code.

**What each writer is to take from the machine file** (plan 0.2:E5.T1;
the writers are 0.3-0.5's, `ptbsp` starting in 0.3): they link `libptasm`, load the file with
`loadCpuFile`, and read each form's `Encoding` (or `--dump-forms`).

| Writer | Takes |
|---|---|
| LLVM MC: TableGen formats, asm parser, encoder, disassembler | `fields`, `formats`, each form's fixed values and operand parts; the register list and its names; `becomes` as `InstAlias` (one instruction) or an asm-parser pseudo; the relocations |
| LLVM instruction selection | each form's semantics as DAG patterns (the operation names are LLVM's); the worked-out facts: `uses`/`defs` (implicit defs, flag clobbers), `flow` (`isBranch`, `isCall`, `isReturn`, `isIndirectBranch`), `loads`/`stores` (`mayLoad`, `mayStore`), `sideEffects`, `commutes`, `move`; operation legality from which operations some form is |
| LLVM calling convention, frame lowering, clang's target info | the `abi` block: argument and return registers with their rules, struct return, callee-saved, the frame, the C types |
| QEMU decoder (decodetree) | `fields`, `formats` and each form's fixed values |
| QEMU TCG translator | each form's semantics, nearly one TCG op per micro-op; `delaySlot`; flags as TCG globals, one per flag; helpers by hand |
| Renode (tlib, from QEMU's TCG) | the TCG translator's output, plus the board |
| Debuggers (GDB servers, LLDB) | the register list with each register's `dwarf` number, the `abi` block's stack, frame and link registers, its `breakpoint` |
| Board support (`ptbsp`) | the system and board layers (0.3), the `abi` block's saved registers |
| Ghidra (a SLEIGH processor module) | the forms and fields, the register list, `becomes` as aliases, the `abi` block; later the semantics as P-code |
| ptasm | encodings, `becomes`, each form's `target` |

## 7. Testing

| Layer | What | Where |
|---|---|---|
| Unit | Parsing, encoding, ELF, errors, the instruction set, the CLI, diagnostics | `tests/test_*.cpp` (doctest) |
| Golden | Each example's output in every format, byte for byte | `tests/golden/`, `test_examples.cpp` |
| CLI | Exit codes, no output on error, AT&T twins equal to Intel | `ctest` scripted checks |
| Real tools | Link with `ld`/`ld.lld` and run (QEMU for RV32I, OR1K); bytes against GNU as and llvm-mc (`isa-*`); disassembler round trips and randomized encodings | `tests/cmake/`, `tests/link/`, `tests/isa_roundtrip.py`, `tests/isa_random.py` |
| Compiler output | GCC's and clang's output assembled and compared object for object with GNU as's or llvm-mc's (`gcc-*`, `compiler-*`) | `tests/compiler/`, `compare_elf.py` |
| Debugging | DWARF line information checked; programs debugged with LLDB under QEMU and Renode | `tests/debug/` |
| Semantics | Programs run from a machine file's micro-ops, and the same under QEMU and, for RV32I, Sail, RISC-V's formal specification; each `abi` block against GCC | `tests/semantics/` (`ptsem.py`, `qemu_check.py`, `sail_check.py`), `tests/abi/check-abi.py` |
| Emulators and RTL | `ptsim`'s QEMU and Renode CPUs against the stock ones; MSP430 and I386 programs against openMSP430 and ao486, instruction by instruction | `tests/ptsim/`, `tests/rtl/` |
| Performance | The assembler's cost grows linearly with its source (release tier) | `tests/perf/scaling.py` |
| Repo | Every machine file against the schema; each release's table against its plan files; every SPEC requirement ID cited by a test, every AoU and KD cited defined; the change record; the compliance map; the SBOM; the man page; the validation kit | `tests/check-cpu-json.py`, `scripts/update-tracker.py`, `scripts/trace.py`, `scripts/records.py`, `scripts/compliance.py`, `scripts/gen-sbom.py`, `scripts/validate.py` |
| Overlay | A private CPU's examples against its golden files, when `prototype/` is linked in | `tests/cmake/prototype_golden.cmake` |
| Tiers | Standard on every change; release-level before a release, then the verification report | `scripts/verify.sh` (`--base`, `--asan-label`, `--tidy`, `--release`), `docs/VERIFICATION.md` |

`ctest -L standalone` runs the tests that need nothing beyond the
build, and `ctest -L <cpu>` (`rv32i`, `amd64`, ...) one CPU's. The
standard tier runs the `test` and `asan` (ASan + UBSan) presets,
the golden check, and Valgrind, determinism and ELF lint on the AMD64
example. The release tier adds an `-O2` build, every example under
those checks, coverage, clang's static analyzer and fuzzing
(`tests/fuzz/`). `docs/GETTING_STARTED.md` has the commands.

## 8. Conventions

- C++20, CMake presets, ANTLR 4; clang-tidy against a baseline
  (`scripts/clang-tidy-baseline.txt`), which may only go down.
- Comments say intent, explain a third party's poor naming, or explain
  genuinely complex logic. History belongs in a Ticket, not the code.
- Names follow the glossary (`docs/SPEC.md` §12) in code, docs and
  messages alike.
- Where things are written down: `docs/SPEC.md`, the behavior as it is;
  `plan/<V.R>/`, the order of work: each Epic, and each Ticket's design
  and decisions; `ROADMAP.md`, the goals and numbering.

## 9. Key decisions

| Decision | Why | Record |
|---|---|---|
| Instructions as data, every form built and checked at load | One assembler for every CPU; a broken machine file fails before any source is read | 0.1:E2.T2 |
| Modes and forms independent of the CPU | A machine file never parses source; Intel and AT&T share every encoding | 0.1:E3.T1, 0.1:E2.T2, 0.1:E6.T7 |
| One source grammar, two entry rules | Directives, labels and data are shared; only instruction lines differ | 0.1:E3.T1 |
| Field kinds (`addr`, `pcrel`, ...) instead of rules per CPU | Relocations and range checks follow from the kind, for every CPU | 0.1:E2.T3 |
| The BOM as the only writer input | Every format agrees; writers are testable alone | 0.1:E4.T1 |
| GAS's section, symbol and relocation behavior | Objects link with standard tools as GAS's would | 0.1:E3.T2, 0.1:E4.T2, 0.1:E2.T3 |
| No output after any error | A wrong byte is worse than none | 0.1:E5.T1, 0.1:E5 |
| Description separate from encodings | The QEMU and LLVM tools will share the description | 0.1:E2.T4, 0.1:E6.T8 |
| One grammar for the machine file's small languages | Operand patterns, semantics, conditions and `becomes` read by one parser, which every tool shares through `libptasm` | 0.2:E5.T3 |
| The machine file in layers (`include`, `replace`, models) | A CPU family's variants share one base; the system and board layers follow the same rules | 0.2:E5.T2 |
| Semantics as ptasm's own micro-ops, facts worked out from them | One description of what an instruction does, from which each tool's form (TCG, LLVM's patterns, P-code) is generated | 0.2:E5.T1 |
| Pseudo-instructions compiled into macros at load | No text is parsed while assembling; every tool sees the same expansion | 0.2:E5.T4 |
| Compiler output read as GNU as reads it, checked against GNU as and llvm-mc | Where the two agree, ptasm follows them; the reference objects are the test | 0.2:E2.T1, 0.2:E2.T2 |

## 10. Elements and interfaces

The software architecture as Automotive SPICE's SWE.2 asks for it: each
element, the SPEC areas it implements and the source that is it; then
the interfaces between elements. Each opens with its ID, `[ARCH-<n>]`,
never reused or renumbered. `scripts/trace.py` checks that every SPEC
area is implemented by an element, that every path named exists, and
that every file under `src/` (but the generated parsers) and
`include/ptasm/` is the source of exactly one element or the
definition of an interface; `docs/qualification/TRACE.md` lists them.

### Elements

#### ARCH-1: Command line

[ARCH-1] Reads the command line into `Options`, with the settings
file's defaults when there is no `-m`, finds the machine file by name,
picks the writer from the format table, runs the pipeline
(§1) and writes the output files and the make rule.

- **Implements:** `CLI`
- **Source:** `src/cli/`, `include/ptasm/cli/`

#### ARCH-2: Diagnostics

[ARCH-2] Collects every problem with its file, line and category,
decides each one's severity, sorts them and prints them once, as text,
JSON or SARIF. It is libptasm's, under `assembler/` only for its history:
ptbsp and ptsim include it too, and moving it would change every include
for a name (plan 0.3:E18.T62's F5).

- **Implements:** `DIAG`
- **Source:** `src/assembler/Diagnostics.cpp`, `include/ptasm/assembler/Diagnostics.h`

#### ARCH-3: Machine-file loader

[ARCH-3] Reads a machine file and its includes, merges them with
`replace` and applies the model; builds every instruction form from
fields, formats, modes and mode sets, and checks the whole file before
any source is read.

- **Implements:** `MF`
- **Source:** `src/cpu/MachineFile.cpp`, `src/cpu/Cpu.cpp`, `src/cpu/InstructionSet.cpp`, `src/cpu/Form.cpp`, `include/ptasm/cpu/MachineFile.h`, `include/ptasm/cpu/InstructionSet.h`, `include/ptasm/cpu/Form.h`, `include/ptasm/cpu/Machine.h`, `include/ptasm/cpu/Problems.h`

#### ARCH-4: Machine-file grammar

[ARCH-4] Parses the small languages inside a machine file's strings:
operand patterns, semantics, conditions, `becomes` text.

- **Implements:** `MF`, `SEM`
- **Source:** `src/grammar/ptasmMachine.g4`, `src/cpu/MachineGrammar.cpp`, `include/ptasm/cpu/MachineGrammar.h`

#### ARCH-5: Semantics and ABI

[ARCH-5] Checks each form's semantics against the vocabulary, works out
its facts, compiles `becomes` into macros, and reads the `abi` block.

- **Implements:** `SEM`
- **Source:** `src/cpu/Semantics.cpp`, `src/cpu/Abi.cpp`, `include/ptasm/cpu/Semantics.h`, `include/ptasm/cpu/Abi.h`

#### ARCH-19: System-file loader

[ARCH-19] Reads a CPU's system file, its registers' fields, access and
reset values, its exceptions and privilege, and checks every name in it
against the loaded machine (plan 0.3:E1.T1).

- **Implements:** `SYS`
- **Source:** `src/cpu/SystemFile.cpp`, `include/ptasm/cpu/SystemFile.h`

#### ARCH-20: Board-file loader

[ARCH-20] Reads the device catalogue and a board file, its memory map,
its devices and where each interrupt goes, and checks every name in it
against the catalogue and its processor's loaded machine and system
file (plan 0.3:E1.T3).

- **Implements:** `BRD`
- **Source:** `src/cpu/BoardFile.cpp`, `include/ptasm/cpu/BoardFile.h`

#### ARCH-21: Machine-file lookup

[ARCH-21] Finds machine and board files by bare name in the machine
folders, and reads a JSON file whole, for every tool that reads them
(plan 0.3:E6.T1).

- **Implements:** `CLI`, `BSP`
- **Source:** `src/cpu/MachineFiles.cpp`, `include/ptasm/cpu/MachineFiles.h`

#### ARCH-24: Shared helpers

[ARCH-24] What more than one part needs, written once (plan 0.3:E18.T62's
F6): text (capitals, hex as C writes it, C identifiers, a template's
`@KEY@` markers), files (why one won't open; writing one), bits (masks,
the address-space check), and what the system and board readers share
(unknown keys; numbers, written the same way in every format file).

- **Implements:** `SYS`, `BRD`, `SIM`, `BSP`
- **Source:** `src/util/Text.cpp`, `src/util/Files.cpp`, `include/ptasm/writers/Labels.h`, `include/ptasm/util/Text.h`, `include/ptasm/util/Files.h`, `include/ptasm/util/Bits.h`, `include/ptasm/util/DiagnosticsOptions.h`, `src/cpu/Reading.cpp`, `src/cpu/Reading.h`

#### ARCH-25: Format file versions

[ARCH-25] Every format file's `"kind"` and `"schemaVersion"`, checked
by each reader before anything else in the file, so a version-1 file
or another kind's is refused with one message; and the rewriting of a
version-1 file at version 2 that the tidy options print (plan
0.3:E18.T62's F4).

- **Implements:** `MF`, `SYS`, `BRD`, `CLI`
- **Source:** `src/cpu/FileKind.cpp`, `include/ptasm/cpu/FileKind.h`

#### ARCH-22: ptbsp

[ARCH-22] `ptbsp`'s command line and its writers: from a checked board,
the files a program needs to start on it (plan 0.3:E6).

- **Implements:** `BSP`
- **Source:** `src/ptbsp/main.cpp`, `src/ptbsp/LinkerScript.cpp`, `src/ptbsp/LinkerScript.h`, `src/ptbsp/StartCode.cpp`, `src/ptbsp/StartCode.h`, `src/ptbsp/RenodePlatform.cpp`, `src/ptbsp/RenodePlatform.h`

#### ARCH-23: ptsim

[ARCH-23] `ptsim`'s command line and its writers: from a checked machine
file, a QEMU target's files: its decoder, `insns.decode` (plan
0.3:E18.T57); its translator, `translate.c`, from each decoded form's
semantics, and its CPU state and helpers (plan 0.3:E18.T58); QEMU's
configuration of it, and a board from a board file (plan 0.3:E18.T60);
with the system file, its exceptions, privilege and special registers
(plan 0.3:E18.T59); its interrupt inputs and timer, and the board's own
device models that QEMU's don't fit, a CLINT and a PLIC (plan
0.3:E18.T63). `ptsim renode` writes the same CPU for Renode's tlib, whose
translator is QEMU's older one (plan 0.3:E19.T25).
`QemuTarget` is what the writers share: the registers, flags, spaces and
exceptions, and the decoder's instructions.

- **Implements:** `SIM`
- **Source:** `src/ptsim/main.cpp`, `src/ptsim/Problem.h`, `src/ptsim/DecodeTree.cpp`, `src/ptsim/DecodeTree.h`, `src/ptsim/QemuTarget.cpp`, `src/ptsim/RenodeTarget.cpp`, `src/ptsim/QemuTarget.h`, `src/ptsim/Translate.cpp`, `src/ptsim/Emulator.cpp`, `src/ptsim/Emulator.h`, `src/ptsim/CpuFiles.cpp`, `src/ptsim/SystemParts.cpp`, `src/ptsim/InterruptParts.cpp`, `src/ptsim/BoardFiles.cpp`, `src/ptsim/DeviceFiles.cpp`

#### ARCH-6: Machine views

[ARCH-6] Writes the loaded machine as JSON for the other tools
(`--dump-forms`), and a machine file in its standard spelling
(`--tidy-machine`).

- **Implements:** `OUT`, `CLI`
- **Source:** `src/cpu/FormsJson.cpp`, `src/cpu/TidyMachine.cpp`, `include/ptasm/cpu/TidyMachine.h`

#### ARCH-7: Source parser

[ARCH-7] Parses the source, in the syntax chosen, into statements,
expressions left unevaluated; reads GNU as's directives and
`.include`d files.

- **Implements:** `SRC`, `EXPR`, `DIR`
- **Source:** `src/grammar/ptasm.g4`, `src/assembler/AsmParser.cpp`, `src/assembler/GasDirectives.cpp`, `src/assembler/Includes.cpp`, `include/ptasm/assembler/AsmParser.h`, `include/ptasm/assembler/SourceMap.h`, `include/ptasm/assembler/Syntax.h`, `include/ptasm/assembler/SyntaxErrorListener.h`

#### ARCH-8: Assembler passes

[ARCH-8] Runs the statements: symbols, sections and their layout,
relaxation, the passes of §4; leaves the finished build in the BOM.

- **Implements:** `SRC`, `SEC`, `ENC`, `DIR`, `LIM`
- **Source:** `src/assembler/Assembler.cpp`, `src/assembler/SymbolTable.cpp`, `src/assembler/Layout.cpp`, `include/ptasm/assembler/Assembler.h`, `include/ptasm/assembler/SymbolTable.h`, `include/ptasm/assembler/Layout.h`

#### ARCH-9: Operand classifier

[ARCH-9] Gives each operand its mode and, once laid out, its value and
the symbol a linker must finish.

- **Implements:** `EXPR`, `ENC`
- **Source:** `src/assembler/OperandClassifier.cpp`, `include/ptasm/assembler/OperandClassifier.h`

#### ARCH-10: Encoder

[ARCH-10] Finds each line's form, checks each value against its field,
and writes the fields and relocations into the line's bytes.

- **Implements:** `ENC`, `LIM`
- **Source:** `src/assembler/Encoder.cpp`, `include/ptasm/assembler/Encoder.h`

#### ARCH-11: Image writers

[ARCH-11] Write the BOM as a flat binary, Intel HEX or S-records, and
define what every writer does (`ObjectWriter`).

- **Implements:** `OUT`, `LIM`
- **Source:** `src/writers/ObjectWriter.cpp`, `src/writers/BinWriter.cpp`, `src/writers/RecordWriter.cpp`, `src/writers/IntelHexWriter.cpp`, `src/writers/SRecordWriter.cpp`, `include/ptasm/writers/ObjectWriter.h`, `include/ptasm/writers/BinWriter.h`, `include/ptasm/writers/RecordWriter.h`, `include/ptasm/writers/IntelHexWriter.h`, `include/ptasm/writers/SRecordWriter.h`

#### ARCH-12: ELF writer

[ARCH-12] Writes the BOM as an ELF relocatable object: sections,
symbols, relocations, DWARF line information and unwind tables.

- **Implements:** `ELF`, `OUT`, `LIM`
- **Source:** `src/writers/ElfWriter.cpp`, `src/writers/DwarfWriter.cpp`, `include/ptasm/writers/ElfWriter.h`, `include/ptasm/writers/Dwarf.h`

#### ARCH-13: Listing writer

[ARCH-13] Writes the BOM as a MASM-style listing.

- **Implements:** `LST`
- **Source:** `src/writers/ListingWriter.cpp`, `include/ptasm/writers/ListingWriter.h`

### Interfaces

#### ARCH-14: Options and writer settings

[ARCH-14] What the command line decided: `Options` for the run, and
only the settings a writer needs, `WriterSettings`.

- **Between:** ARCH-1; ARCH-11, ARCH-12, ARCH-13
- **Defined in:** `include/ptasm/cli/Cli.h`, `include/ptasm/cli/Formats.h`

#### ARCH-15: The loaded machine

[ARCH-15] A machine file as loaded and checked, `LoadedCpu`: the
instruction set (`Cpu`), the CPU itself (`Machine`), the files read and
each definition's history. `libptasm`'s interface for the other tools.

- **Between:** ARCH-3, ARCH-4, ARCH-5; ARCH-1, ARCH-6, ARCH-7, ARCH-8, ARCH-9, ARCH-10
- **Defined in:** `include/ptasm/cpu/Cpu.h`, `include/ptasm/cpu/Machine.h`

#### ARCH-16: Source statements

[ARCH-16] One parsed line each: a label, a directive or a statement,
its expressions unevaluated.

- **Between:** ARCH-7; ARCH-8
- **Defined in:** `include/ptasm/assembler/SourceStatement.h`

#### ARCH-17: The BOM

[ARCH-17] The finished build, the only thing a writer reads
(`docs/BOM.md`).

- **Between:** ARCH-8, ARCH-9, ARCH-10; ARCH-11, ARCH-12, ARCH-13
- **Defined in:** `include/ptasm/assembler/Bom.h`

#### ARCH-18: The machine as JSON

[ARCH-18] The loaded machine for tools that read it rather than link
`libptasm`: the semantics tester today, the writers' converters later
(SPEC §8.6).

- **Between:** ARCH-6; tools outside ptasm
- **Defined in:** `src/cpu/FormsJson.cpp`

### Retired architecture IDs

None yet.
