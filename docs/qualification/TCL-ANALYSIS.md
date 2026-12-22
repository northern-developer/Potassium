# Tool classification: a starting point

A tool classification for ptasm under ISO 26262-8 clause 11.4: its use
cases, the tool impact (TI) and tool error detection (TD) of each, and
the tool confidence level (TCL) they give. It is a starting point for
the organisation using ptasm, who owns the classification: copy it,
keep the use cases that apply, and fill in each `[user: ...]`. ptasm is
designed to support qualification; it is not certified. It is at 0.x,
for evaluation and early adoption: its format and outputs may change
until 1.0 (`docs/SAFETY_MANUAL.md`, "Intended use").

The terms are the standard's: TI1 where a malfunction of the tool can't
introduce or miss an error in the item, else TI2; TD1 high confidence
that a malfunction, or its wrong output, is prevented or detected; TD2
medium; TD3 otherwise. The standard gives the TCL from TI and TD; this
analysis doesn't repeat its tables.

The assumptions of use (`AoU-<n>`) are in `docs/SAFETY_MANUAL.md`; the
references each shipped CPU is checked against are in
`docs/qualification/TOOLS.md`.

## What can go wrong

ptasm's malfunctions that could reach an item, by what they change:

| # | Malfunction | Example |
|---|---|---|
| M1 | An instruction encoded wrongly | a wrong opcode, register field or immediate |
| M2 | A wrong relocation | a missing one (`KD-5`), a wrong type, symbol or addend |
| M3 | Wrong data | a data directive's value or width |
| M4 | A wrong symbol or section | a symbol's type, binding or value (`KD-8`); a section split or misplaced (`KD-11`) |
| M5 | Output that doesn't match the source's intent while matching its text | a machine file that describes the CPU wrongly (a custom CPU) |
| M6 | An output left from an earlier run used as this run's | the build ignores ptasm's exit status (`AoU-9`) |

## Use cases

### UC1: A shipped CPU, with the validation kit on the user's own objects

The source is assembled for a CPU ptasm ships, and every object of the
item's build goes through the validation kit (`AoU-8`).

- **TI**: TI2. ptasm's output becomes the item's software.
- **TD for M1 to M4, a CPU with a reference assembler** (AMD64: llvm-mc;
  RV32I and OR1K: GNU as): the kit compares each whole object with the
  reference's, section by section, byte by byte, relocation by
  relocation and symbol by symbol: a candidate for **TD1**. Caveats to
  weigh: the reference is the same assembler ptasm's own tests compare
  with; and where ptasm differs from it on purpose (SPEC §8.4's known
  deviation, §11's local `.comm`), the comparison allows only those
  differences.
- **TD for M1, a CPU without one** (I386, MSP430): the round trip
  decodes every instruction with an independent disassembler and
  compares it with the source; it reads plain instruction sources only,
  and doesn't check M2 to M4. Those are detected, if at all, by linking
  and the item's own tests on the target. `[user: the TD those give]`
- **M5**: doesn't apply; the shipped machine files are checked against
  their references (TOOLS.md).
- **M6**: prevented by `AoU-9`.
- **TCL**: TCL1 if TD1 is accepted for every malfunction that applies;
  otherwise as the weakest TD gives. `[user: the conclusion]`

### UC2: A shipped CPU, without the validation kit

As UC1, but the objects aren't checked independently.

- **TI**: TI2.
- **TD**: from the item's own verification on the target only:
  `[user: TD2 or TD3, by how much of the code its tests exercise]`.
- **TCL**: TCL2 or TCL3. Qualification is then needed (below).

### UC3: A custom CPU

The machine file is written for a CPU ptasm doesn't ship.

- **TI**: TI2.
- **TD for M1 to M4**: no independent disassembler exists, and a
  decoder built from the same machine file shares its errors. Detection
  comes from the review of the machine file and tests on the hardware
  or its RTL model (the safety manual, "Custom CPUs").
  `[user: the TD those give]`
- **M5**: the review of the machine file against the CPU's
  specification (`AoU-5`) is the only measure.
- **TCL**: usually TCL2 or TCL3. `[user: the conclusion]`

### UC4: The listing, `-I`, `--dump-forms`: reading only

ptasm's listing or its views of a machine file are read by a person
(a review, a debugging session); nothing ptasm prints this way goes
into the item.

- **TI**: TI1 where nothing in the item depends on what was read;
  `[user: else TI2, with the review's own checks as TD]`.
- **TCL**: TCL1 for TI1.

## ptbsp's output

`ptbsp`, ptasm's board-support tool, writes source files a program
builds: `link.ld` (the linker script), `start.asm` (the reset entry,
start-up code and trap entry, assembled by ptasm) and `board.inc` (the
board's constants), from a board file and its processor's machine and
system files (`docs/SPEC-ptbsp.md`).

### What can go wrong

| # | Malfunction | Example |
|---|---|---|
| B1 | A wrong memory map | a section placed outside the board's load region, or the stack at the wrong top |
| B2 | A misplaced reset entry or vector | reset that doesn't reach `_start`; an exception's slot at the wrong address |
| B3 | Wrong start-up | the stack pointer not set; `.data` not copied, or `.bss` not cleared, in full |
| B4 | A wrong trap entry | a register the ABI lets a function change not saved or restored; the wrong handler called |
| B5 | Wrong device addresses | a constant in `board.inc` that isn't the device register's address |
| B6 | A board file that describes the board wrongly | a memory region, device address or interrupt line that isn't the hardware's |

### UC5: ptbsp's output in the item

The files `ptbsp` writes are built into the item, kept as written
(`AoU-15`).

- **TI**: TI2. The files become the item's software.
- **TD for B1 to B5, a shipped board** (`riscv-virt`, `or1k-virt`) and its
  shipped processor: `ptbsp`'s own tests in the user's setup (`AoU-2`),
  reported by requirement, REQ-20 to REQ-22, by the validation kit; the
  kit's checks of the user's board (`--board`): the files written twice
  and compared, the layout after linking with the user's linker (every
  section in the load region, the reset entry and each fixed vector at
  its address), and a run on QEMU's model of the board from reset to
  `main`, through a timer interrupt, to `_exit`; and the item's own tests
  on the target, from reset (`AoU-16`). `[user: the TD those give]`
- **TD for B1 to B5, a board the user writes**: as above, but QEMU models
  only the shipped boards, so the run is "not available"; the item's
  tests on the target carry the rest (`AoU-16`). `[user: the TD those
  give]`
- **B6**: `ptbsp` and `ptasm --check-board` check that a board file's
  names and wiring agree with its processor and the device catalogue,
  not that the file matches the hardware; only the item's tests on the
  target detect a board file that is consistent but wrong (`AoU-16`).
  `[user: the TD that gives]`
- **Stale output**: prevented by `AoU-15` (regenerated by `ptbsp`, never
  edited, recorded with its inputs and version) and `AoU-9`.
- **TCL**: `[user: the conclusion]`

## ptsim: a tool that checks

`ptsim` writes an emulator's model of a CPU from its machine file (a
QEMU target: its decoder, translator and CPU state;
`docs/SPEC-ptsim.md`). Nothing it writes is built into the item: the
model runs the item's software, so a person or a test can see what the
software does on the CPU the machine file describes. ptasm's own tests
run the same programs on `ptsim`'s OR1K model, on QEMU's own and on the
semantics tester, and compare the results (`ptsim-qemu-model`).

| # | Malfunction | What it can do |
|---|---|---|
| S1 | The model runs an instruction otherwise than the machine file's semantics say | a test of the item's software on the model passes where the CPU would fail it, or fails where it would pass |
| S2 | The model follows a machine file that describes the CPU wrongly | as S1: the model agrees with the file, not the CPU (M5) |

### UC6: the item's software tested on ptsim's model

- **TI**: TI2 when the model's runs are evidence that the item's software
  is right; TI1 when nothing is concluded from them.
- **TD for S1**: the three-way comparison above, for the shipped OR1K
  machine file and its programs; the item's own tests on the target
  (`AoU-16`). `[user: the TD those give]`
- **TD for S2**: only the item's tests on the target (`AoU-16`).
  `[user: the TD that gives]`
- **TCL**: `[user: the conclusion]`

## Toward qualification, for TCL2 or TCL3

The standard's methods (clause 11.4.6), with what ptasm provides for
each:

- **Validation of the software tool**: ptasm's test suite, run on the
  binary in use (`AoU-2`); the validation kit (`scripts/validate.py`) for
  the user's own setup, its report by requirement; the known defects
  (`docs/KNOWN_DEFECTS.md`); the specification (`docs/SPEC.md`), each of
  whose requirements traces to its tests (`docs/qualification/TRACE.md`).
- **Evaluation of the tool development process**: the plan
  (`plan/`, published with each release), the change record
  (`CHANGELOG.md`), the test tiers (`docs/GETTING_STARTED.md`): unit
  and reference tests, AddressSanitizer and UndefinedBehaviorSanitizer,
  Valgrind, determinism, clang-tidy with no findings, static analysis,
  fuzzing and coverage on every release.
- **Increased confidence from use**: not claimed; ptasm is young.
- **Development in accordance with a safety standard**: not claimed.

`[user: the methods chosen, by the item's ASIL]`
