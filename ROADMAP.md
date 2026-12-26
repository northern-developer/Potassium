# Roadmap

Where ptasm is going and how its work is organized. The plan itself --
every release's Epics, Tickets and Addenda -- is in `plan/`.

## Goals

Retargetable tools for compiler design and testing, sharing one source
of truth: the machine file (`machines/<CPU>.json`).

1. **An assembler** for custom CPUs, in Intel and AT&T syntax -- ptasm
   itself. Release 0.1.
2. **A QEMU CPU model**, first written by hand, then generated from the
   machine file (`plan/0.3/E01-qemu.md`).
3. **An LLVM backend**, first by hand, then generated
   (`plan/0.4/E01-llvm.md`).
4. **A Renode CPU model**, generated from the same machine file
   (`plan/0.3/E02-renode.md`).
5. **A Ghidra processor module**, generated from the same machine file,
   for disassembly and then decompiling (`plan/0.3/E04-ghidra.md`).

**The tools**: `ptasm`, the assembler; `ptsim`,
which writes the QEMU and Renode CPU models (0.3); and `ptllvm`, which
writes the LLVM backend (0.4); and `ptbsp`, which writes board support
for a cpu and board pair: start-up code, linker scripts and vectors
(0.3), then the runtimes: a C library's port layer or none, a Rust
runtime crate (0.5). All four
share `libptasm`, which reads and checks the machine file, linked
statically. The writers produce source files, not binaries: separate
projects build LLVM, and QEMU and Renode, from them, and a further
project uses the built tools to compile and test a Rust `no_std`
embedded system for a custom CPU.

**The toolchain**: LLVM is what the tools are
built for and tested against: through `ptllvm`'s backend, clang, Rust
and LLVM's other front ends compile for a machine file's CPU. GCC and
GNU binutils are an independent oracle, a second implementation the
tools are checked against.

Programs for any of these CPUs should be debuggable under QEMU and
Renode: through their GDB servers, with LLDB as the intended debugger
(it reuses the LLVM backend) and a GDB port on the wish list. No design
choice should rule this out.

A prototype CPU drives the work; the goals are reached for it first, and
for any CPU the machine file can describe.

## Releases

What is released when; each release's README has the detail.

| Release | What | State |
|---|---|---|
| 0.1.1-0.1.3 | The assembler: Intel and AT&T syntax, ELF, listings, debug lines | published |
| 0.2.1-0.2.4 | The machine file in layers, semantics, compiler input (GCC and clang's output) | published; 0.2.4 on 2026-12-01 |
| **0.2.5** | **The documentation release**, the end of 0.2: everything tool qualification needs (0.2:E13), the API documentation (E13.A8), RV32I's privileged instructions (E3.A14), the work products by Automotive SPICE 4.0 (E14) | published 2026-12-03 |
| 0.3.1 | The layers: 0.3's design pass, the command line's settings, the machine file's system and board layers, and board support (`ptbsp`'s start-up code, linker scripts, vectors) | published 2026-12-07 |
| 0.3.2 | The plan and its checks: work IDs unique per project, every C++ target linted | published 2026-12-11 |
| 0.3.3 | The generated QEMU model | published 2026-12-23 |
| 0.3.4 | Renode; RISC-V's Ibex as the first CPU checked three ways | published 2026-12-26 |
| 0.3.5 | The Ghidra processor module; ARMv6-M | planned |
| 0.4 | The LLVM backend (`ptllvm`) | planned |
| 0.5 | The runtimes: a C library's port layer, a Rust runtime crate (`ptbsp`) | planned |
| 0.6 | The documentation and how-tos, before 1.0 | planned |

## Where things are

| | |
|---|---|
| `plan/0.1/README.md` | Release 0.1, finished with 0.1.3: its goal and every Epic and Ticket, with status. |
| `plan/0.2/README.md` | The current release, 0.2: the machine file and the assembler; 0.2.1 is its first, 0.2.5 its last. |
| `plan/0.3/README.md` | The emulators, QEMU and Renode, board support, and Ghidra. |
| `plan/0.4/README.md` | The compiler: LLVM. |
| `plan/0.5/README.md` | The runtimes: `ptbsp`'s C and Rust layers. |
| `plan/0.6/README.md` | The documentation and how-tos, before 1.0. |
| `plan/wishlist.md` | Work not yet placed in any release. |
| `docs/SPEC.md` | What ptasm does today. |
| `docs/DESIGN.md`, `docs/ARCHITECTURE.md` | Why it is built that way. |

Run `scripts/update-tracker.py` after adding or changing a plan file:
it regenerates each release's table, and `ctest` checks it
(`ticket-tracker-in-sync`). `docs/GETTING_STARTED.md` describes adding
work.

**Publishing**: parts of `plan/` are published with each release, after
a clean-up that decides what goes out.

## Numbering

Work is numbered **V.R.m.E.T** -- Version, Revision, minor, Epic,
Ticket; older plans add **A**, an Addendum.

- **The levels**: an **Epic** describes a goal;
  a **Ticket** describes a bounded change or addition, sized XS to L.
  Older plans also have **Addenda**, housekeeping too small for a
  Ticket, on an Epic; small work is now an XS Ticket, and the open
  Addenda became Tickets.
- **Releases are V.R.m.** V.R is an intended release; m numbers its
  published bug-fix and errata releases. An m is a subset of the next
  V.R's Epics: each m records which Epics it holds, and may mark
  specific Tickets as intended for it.
- **Epic and Ticket numbers are unique in the project**: one list of Epic numbers and one of Ticket numbers,
  across every V.R, each new number after the highest ever used. A
  Ticket keeps its number if it moves to another Epic. Version starts
  at 0, Revision and m at 1.
- **Work is tracked as V.R:E.T**, the heading's form
  (`# 0.3:E18.T44: ...`). Completed items keep the IDs they were done
  under, Addenda included (`0.3:E9.A1`): the history doesn't change.
  An open item renumbered on 2026-12-10 keeps its old ID in a
  `**Was:**` line, and the old ID still names it. The m is used only
  in release numbers, never in work IDs: a fix in an errata release is
  still work in its V.R.
- **Shorten within a context.** An open item's number is enough on its
  own: `E18`, `T44`, or `E18.T44` to show its Epic.
- **Track and process.** An Epic's `**Track:**` line names its line of
  work (core, export-targets, docs, release); its Tickets share it. A
  release's README carries its `**Process:**` level: `lite` for 0.1,
  `full` from 0.2, where every completed item carries the change
  record below. A level never goes down.
- **Files**: `plan/<V.R>/`, side by
  side for every V.R, past or future. `plan/0.1/README.md` describes all
  of 0.1.1's Epics; `README-02.md` adds 0.1.2's delta, and so on. One
  file per Epic (`E01-<name>.md`, its goal, Ticket links and Epic-level
  Addenda), its Tickets in `E01/` (`T44-<name>.md`, by the Ticket's
  number). `plan/wishlist.md` holds uncategorized items, unnumbered
  until placed. Numbers in file names are zero-padded; in text they
  aren't, and the level letter is always written (`E18.T44`,
  `E9.A1`).
- **Issues and errata**: issues go in a file named
  for its V.R and m like the READMEs (kept with the project, not yet
  published), with a running number; a Ticket for a non-trivial
  issue cites it. A fix lives with what it fixes (the Epic or Ticket in
  its own V.R), cross-referencing the current V.R's E.T it was ported
  to or backported from. A `README-0m.md` gives the prior state,
  flattened, then the delta.
- **The documents kept true**:
  `docs/DESIGN.md` and `docs/ARCHITECTURE.md` are read against the
  code before every release is published (0.2.5's E14.T1 found both
  had drifted).
- **The design pass**: each V.R's first
  release (V.R.1) opens with a documented design pass, the V.R's E1
  (0.3's is E8): a survey of the plan against the documents and the
  code, a design review with the user, and its decisions recorded,
  setting each V.R.m's themes and sizes. Design is mini research:
  planned only as deep as is prudent, each Ticket's detail settled when
  its release opens. The sizes are estimated in days from the last
  V.R's pace, and the actual recorded at each publish.
- **Status**: no status in file names. Each file's
  `**Status:**` line takes one of Unassigned, Assigned, In progress,
  Completed (with the release that shipped it: "Completed (0.1.1)") or
  Dropped (with the reason), optionally followed by a date and a note;
  the generated V.R README tables show them. From 0.2, a completed item
  also lists its type, requirements, tests and release, which
  `scripts/records.py` gathers into the change record
  (`docs/qualification/CHANGES.md`).
- **Ports**: both V.Rs mark a port or backport. Unless it is a big task,
  one end is the full Ticket (or Epic) and the other just an XS Ticket
  that cross-references it.

## Naming

`ptasm` is a **P**ro**t**otype **As**se**m**bler for custom CPUs,
pronounced "potassium". `ptas` (an AT&T-syntax assembler) and `ptcpu`
(emulation) were planned as sibling projects; AT&T syntax became part
of ptasm (0.1:E3.T1), and emulation is `ptsim`'s, beside `ptllvm` and
`ptbsp`, all on `libptasm` (2026-11-17). Names checked for collisions:
`ptlib` is taken (PTLib, `libpt`), and `ptllm` would read as a language
model.
