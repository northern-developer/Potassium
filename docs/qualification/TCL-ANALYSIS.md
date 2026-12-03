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
