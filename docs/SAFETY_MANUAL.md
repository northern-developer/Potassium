# Safety manual: ptasm's assumptions of use

ptasm is designed to support qualification as a software tool under ISO
26262-8 clause 11. It is not certified, and it is not itself a part of
any safety-related item. Whether, and how, it can be used in a
safety-related development is decided by the organisation using it,
through its own tool classification (the tool confidence level, TCL)
and, where that requires it, qualification.

This manual states the use ptasm is meant for and the conditions under
which its documents and tests apply: its *assumptions of use*. Each has
an ID (`AoU-<n>`), so that a tool classification can cite it; an ID is
never reused or renumbered, and one taken out is listed under "Retired
assumptions" with what replaced it; `ctest` checks that every AoU cited
anywhere in ptasm's documents is defined here (`spec-trace`). The companion documents:

- `docs/SPEC.md`: what ptasm does;
- `docs/qualification/TRACE.md`: each of SPEC's requirements (`SPEC-<AREA>-<n>`)
  and the tests that check it;
- `docs/KNOWN_DEFECTS.md`: what was wrong in each published version;
- `docs/qualification/TOOLS.md`: what ptasm is built and checked with,
  and which reference each shipped CPU is checked against.

## Intended use

ptasm assembles source, written by hand or by a compiler, for a CPU a
machine file describes, into an ELF relocatable object, a flat binary,
Intel HEX or Motorola S-records, with an optional listing. It is an
assembler only: linking, loading and programming a device are other
tools' work, each to be classified on its own. It has two uses:

- **Producing the item's code**: its output becomes the item's software.
  The assumptions below are written for this use.
- **Reviewing**: its listing, `-I` and `--dump-forms` are read by a person
  reviewing a machine file or a program, and nothing ptasm prints this
  way goes into the item. A malfunction of ptasm can't by itself put an
  error into the item then (`docs/qualification/TCL-ANALYSIS.md`, UC4).

**Its maturity.** ptasm is at 0.x: its releases are for evaluation and
early adoption. Until 1.0, the machine-file language may change (it is
reviewed as a whole before 1.0), and any release may change output, each
release's "Output changes" in `CHANGELOG.md` listing how. A production
flow pins one version (AoU-1) and re-evaluates on every change (AoU-3).

**ptbsp.** Its second tool, `ptbsp`, writes a board's linker script,
start-up code, trap entry and constants from a board file
(`docs/SPEC-ptbsp.md`); they are built into the item, and the
assumptions under "ptbsp's output" apply to them
(`docs/qualification/TCL-ANALYSIS.md`, UC5).

Its errors that matter to safety are wrong output that nothing reports:
an instruction encoded wrongly, a wrong relocation, symbol or section.
ptasm's design aims at none being silent: a value, address or encoding
that doesn't fit is an error, and a run with any error writes nothing
(SPEC §9). The assumptions below keep a use of ptasm inside what that
design and its tests cover.

## Assumptions of use

### The version and its build

- **AoU-1: A published version, recorded.** Use a published release,
  built from its tag. Record `ptasm --version` with each build of the
  item (each ELF object, S-record file and listing also names it, with
  the commit and the machine file's hash, unless `--no-ident`: SPEC
  §8), and read `docs/KNOWN_DEFECTS.md` for that version.
- **AoU-2: Built and tested in the user's environment.** Build ptasm
  with a supported compiler and run, on the binary to be used, at least
  the tests that need nothing beyond the build (`ctest -L standalone`)
  and the tests of each CPU used (`ctest -L rv32i`, `-L or1k`, `-L amd64`,
  ...); the whole suite where the tools are there. Check which tests ran:
  a check whose tool wasn't found when the build was configured isn't
  registered (`ctest -N -L rv32i` lists those that are). Keep the test
  log with the version.
- **AoU-3: Re-evaluated on every change of version.** A new version
  can change output (each release's "Output changes" in
  `CHANGELOG.md` lists how); repeat AoU-1 and AoU-2,
  and the output checks of AoU-8, before using it. A custom machine
  file is checked again too: it loads (`ptasm -I -m <file>`), and its
  `--dump-forms` compared with the previous version's shows any change
  in how it is read, which then needs AoU-5's review. A file at an older
  schema version is refused, naming each renamed key; `--tidy-machine`,
  `--tidy-system` and `--tidy-board` print it at the current one, to
  review and record as a new version of the file (AoU-4).

### The machine file

- **AoU-4: The machine file, fixed and recorded.** Use a shipped
  machine file unchanged, or a custom one under configuration
  management. Record every file the run reads: `-MD` writes their names
  (the machine file, its includes and the source's `.include`s). A
  machine file's `include` and a source's `.include` follow any path,
  absolute or with `..`, that the user can read: treat a machine file or
  a source from someone else as code, as
  `docs/qualification/CYBERSECURITY.md` says.
- **AoU-5: A custom machine file is reviewed and tested.** For a CPU
  ptasm doesn't ship, the machine file is the specification of every
  encoding ptasm writes, and no reference assembler checks it. See
  "Custom CPUs" below.
- **AoU-6: The model named explicitly.** A machine file's
  `defaultModel` applies unless `--model` names another, and a file's
  default can change (through `replace` or an include) without the
  command line showing it. For a machine file with models, always pass
  `--model`, naming the model that matches the target core.

### The command line

- **AoU-7: No `-w`.** `-w` turns machine-file problems and "no encoding
  rule" errors into warnings, so a run can write output that the
  machine file doesn't fully support. Never use it in a qualified
  flow. (A run that left something out under `-w` exits 2, so a build
  that checks the exit status stops; SPEC-CLI-33.)
- **AoU-8: The output checked independently.** Required for a claim of
  tool error detection (TD) on ptasm's output; recommended otherwise (a
  classification resting on the item's own tests on the target,
  `TCL-ANALYSIS.md`'s UC2, doesn't need it). Check the objects
  actually built, not only ptasm's tests, with the validation kit,
  `scripts/validate.py --program SOURCE,MACHINE` (see
  `docs/GETTING_STARTED.md`, "Validating ptasm in your setup"). For a
  CPU with a reference assembler (AMD64: llvm-mc; RV32I and OR1K: GNU
  as) it compares the whole object with the reference's: every byte,
  relocation and symbol. For one without (I386, MSP430) it decodes each
  instruction with a disassembler that doesn't share ptasm's code and
  compares it with the source; that round trip reads plain instruction
  sources only, with no operand left to a linker. This check is what an
  error-detection claim (tool error detection, TD) rests on; a check
  the kit reports "not available" is none.
- **AoU-9: Every error stops the build.** ptasm exits 1 and writes
  nothing when it finds a fatal problem or an error (SPEC-DIAG-13); the build system must stop on that
  exit status and must not use an output left by an earlier run.
  Pass `--fatal-warnings`, so that a warning stops the build too (SPEC
  §9.1); where a warning is reviewed and accepted instead, record why.
  An `advice` warning means the output is right but may not be what was
  meant.
- **AoU-10: The options that change the output, explicit and
  deliberate.**
  - `-m` and `-f`: always given. A run with `-m` reads no settings
    file, so no default applies and the recorded command line (AoU-14)
    is the whole of the run's options; a run without `-m` takes defaults
    from `ptasm-settings.json` (SPEC §1.1), which the command line
    doesn't show.
  - `-s`: always given; the default follows the source's extension
    (`.s` is AT&T), and GCC's RISC-V and OR1K output must be read as
    Intel.
  - Addresses: in the source, with `.ORG`; `--org` (which overrides
    every `.ORG`) only for a flat image whose place the source can't
    know; `-p` only when a binary must start at address 0.
  - Position-independent code: from the source's own `.option pic`
    (GCC writes it), `--pic` only where the source can't say it.
  - Compressed code: for a CPU whose model has it (RV32I's `c`, `virt`
    and `ibex`, from 0.3.4), ptasm writes an instruction in its 16-bit form
    where one fits, so an instruction's size isn't fixed by its name. Where
    a size, an offset counted by hand or an instruction to be patched
    matters, write `.option norvc` before it, and check the listing.
  - The identity stays in the output (no `--no-ident`): it names the
    version, commit and machine file each object came from; `--no-ident`
    is for comparing with another assembler or a golden file only.
  - `--defsym` and `--include-dir` may be used: the recorded command
    line (AoU-14) and `-MD` (AoU-4) record them.

### The source

- **AoU-11: Known limitations and differences avoided or checked.**
  SPEC §11 lists what ptasm doesn't do and where its output differs
  from GNU as's while linking the same (a local `.comm`'s offset in
  `.bss`). Code that depends on one of them needs a check of its own.
- **AoU-12: The source and output are as written.** ptasm doesn't check
  that a program is correct, only that it is encoded as written. Its
  errors (a value too large for its field, a branch out of reach, an
  undefined symbol) are about the encoding, never the program's meaning.
  The item's own verification (its reviews and tests on the target)
  covers the program.

### Reporting

- **AoU-13: Defects reported.** Report a suspected defect with the
  version, the machine file, a source that shows it and the output, as
  `SECURITY.md` says: GitHub's issue tracker, or its private
  vulnerability reporting. Fixes of defects that reached
  a release are listed in `docs/KNOWN_DEFECTS.md`.

### Recording

- **AoU-14: Every run's command line recorded.** Keep each ptasm run's
  full command line with the build of the item, beside `-MD`'s list of
  the files it read (AoU-4), so that a run can be reproduced and audited
  exactly; with `-g`, its working directory too, which the debug
  information names.

### ptbsp's output

- **AoU-15: ptbsp's output kept as written.** `link.ld`, `start.asm` and
  `board.inc` are regenerated only by `ptbsp`, from a recorded board file
  and its processor's machine and system files, with `ptbsp --version`
  recorded beside them, all under configuration management with the
  item. A file edited by hand is the user's own code from then on, and
  outside this manual and `ptbsp`'s tests. `board.repl` describes the
  board to Renode, an emulator: it is a test's input, never part of the item.
- **AoU-16: Tested on the target from reset.** The item's own tests run
  on the target, or its RTL or emulator model, from reset: through the
  start-up code to `main`, and taking each exception and interrupt the
  item uses, with its handler's effect checked; as `ptbsp`'s own tests
  do on QEMU for the shipped boards. Only these detect a board file
  that agrees with the processor but not with the hardware. The
  validation kit's `--board` checks the files themselves in your setup
  (`docs/GETTING_STARTED.md`, "Validating ptasm in your setup"); they
  don't replace these tests.

## Retired assumptions

None yet.

## Determinism

The same source, machine file, options and ptasm build give the same
output, byte for byte, in every format (checked by `example-checks-*`;
SPEC-OUT-14). Two builds of one version differ only in the identity they
write (their commit, SPEC §8); with `--no-ident` their output can be
compared directly. With `-g`, assemble in the same directory too: the
debug information names it.
A user can rely on it to find unintended changes: assemble again with a
new version and compare.

## Custom CPUs

ptasm is made for CPUs that no other assembler supports, and for those
the reference checks of the shipped CPUs don't exist: no independent
assembler or disassembler can be compared with, and any decoder built
from the same machine file shares its errors. Error detection has to
come from elsewhere:

- **A review of the machine file** against the CPU's specification:
  every instruction's fields, formats, operand modes and encodings.
  `ptasm -I` lists every form ptasm accepts; `--dump-forms` shows how
  each is encoded, field by field; `--semantics` shows each form's
  micro-operations where the file has them.
- **Tests on the CPU itself**, or on its RTL model: programs assembled
  by ptasm, run, with their results checked. The semantics tester
  (`tests/semantics/ptsem.py`) runs programs from the machine file's
  own micro-operations; it checks the file's consistency, not the
  hardware.
- **An emulator built from the same description** (`ptsim`'s QEMU
  target, from 0.3.3, and Renode CPU, from 0.3.4) shares the machine file too; it becomes
  independent evidence only once checked against the hardware or RTL.
  ptasm's own three-way check compares it with QEMU's own model of the
  same CPU and the semantics tester, which checks the generated model,
  not the CPU. The planned way to check it against the RTL is
  co-simulation: the CPU's RTL run inside Renode on the same programs,
  compared register by register with the emulator (plan 0.3:E19.T27).

The machine file then needs the same configuration management and
review as any other specification of the item. `docs/USERS_GUIDE.md`,
"Reviewing a machine file for a custom CPU", says what to review and
how ptasm's views of the file help.
