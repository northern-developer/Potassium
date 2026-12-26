# Tool requirements

What ptasm must do for the people who use it, above the detail of
`docs/SPEC.md`: Automotive SPICE's software requirements (SWE.1), from
which SPEC's requirements are refined. Each requirement here names what
refines it: SPEC areas (SPEC's sections, `SPEC-<AREA>-<n>`), or single
SPEC requirements, and every SPEC requirement is under at least one. `scripts/trace.py` checks both
and lists them in `docs/qualification/TRACE.md`, so a requirement here
is verified by the tests of the SPEC requirements below it.

Each requirement opens with its ID, `[REQ-<n>]`, never reused or
renumbered; one taken out is listed under "Retired requirement IDs".
**From** says where it comes from: `docs/DESIGN.md`'s purpose and
principles, and the use cases of the tool classification
(`docs/qualification/TCL-ANALYSIS.md`, UC1 to UC5).

## The CPU as data

### REQ-1: Any CPU, from a file

[REQ-1] ptasm assembles for a CPU described in a machine file, with no
change to ptasm itself: the CPU's registers, instruction formats,
fields and encodings are data, and anything a CPU needs that the file
can't say is a gap in the format, closed for every CPU at once.

- **Refined by:** `MF`, `ENC`
- **From:** DESIGN §1, principle 1; UC3

### REQ-2: A machine file checked before it is used

[REQ-2] A machine file is checked completely when it loads, before any
source is read: every name it uses exists, every bit of every
instruction form is filled exactly once, every value fits. A broken
file is reported, with the key each problem belongs to, and nothing is
assembled with it.

- **Refined by:** `MF`, `DIAG`
- **From:** DESIGN §4, principle 2; UC3 (the review of a custom CPU's file)

### REQ-3: A CPU family in one place

[REQ-3] A machine file can build on others and hold named variants of
one CPU, so an instruction set and its extensions, or a family of
chips, are each described once.

- **Refined by:** `MF`
- **From:** DESIGN §4

### REQ-4: What each instruction does, for the other tools

[REQ-4] A machine file can say what each instruction does, in a
notation ptasm checks when the file loads, and ptasm works out from it
what other tools need: the registers read and written, the control
flow, the loads and stores. It gives all of it, as loaded, to the tools
that generate emulators, compilers and debuggers from the same file.
Beside it, a system file and a board file give, checked against it,
what those tools need beyond the instructions: exceptions and privilege,
and a board's memory map, devices and interrupts.

- **Refined by:** `SEM`, `SYS`, `BRD`, `OUT`, `CLI`
- **From:** DESIGN §1, §4

### REQ-5: Pseudo-instructions

[REQ-5] A machine file can define a mnemonic as the instructions it
becomes, choosing among alternatives by what is known of its operands,
as the CPU's own assembler does.

- **Refined by:** `SEM`
- **From:** DESIGN §4; UC1 (compiler output uses them)

## The source

### REQ-6: Familiar source

[REQ-6] ptasm reads source in Intel syntax, AT&T syntax, or the CPU's
own syntax as GNU as writes it, with GNU as's names, numbers and
expressions; where GNU as and llvm-mc agree, ptasm reads as they do.

- **Refined by:** `SRC`, `EXPR`
- **From:** DESIGN principle 3

### REQ-7: Compiler output, unmodified

[REQ-7] The assembly a C compiler writes for a CPU ptasm ships
assembles unmodified, with the directives compilers write, into the
object the CPU's reference assembler makes from it, except where SPEC
states a deviation.

- **Refined by:** `DIR`, `ELF`
- **From:** DESIGN principle 4; UC1

### REQ-8: Sections and symbols as GNU as has them

[REQ-8] Sections, their layout, labels, constants and the visibility
of symbols follow GNU as, so objects link with standard tools as GNU
as's do.

- **Refined by:** `SEC`, `SRC`
- **From:** DESIGN §5

## The output

### REQ-9: No silent errors

[REQ-9] A value that doesn't fit its field, an address outside the
CPU's address space or the output format's, an encoding the format
can't hold: each is an error with its line, never a truncated or
guessed value.

- **Refined by:** `ENC`, `DIAG`
- **From:** DESIGN principle 2; M1 to M3 of the tool classification

### REQ-10: Encodings settled before they are written

[REQ-10] Labels may be used before they are defined; each line's
encoding, its size and its reach are settled before any byte is
written, the smallest that holds its operands, as GNU as and llvm-mc
choose.

- **Refined by:** `ENC`
- **From:** DESIGN §5; UC1

### REQ-11: Images for programmers, loaders and ROMs

[REQ-11] ptasm writes a flat binary, Intel HEX and Motorola S-records,
each holding exactly the bytes at the addresses assembled.

- **Refined by:** `OUT`
- **From:** DESIGN §6

### REQ-12: Objects for standard linkers

[REQ-12] ptasm writes ELF relocatable objects, 32- or 64-bit, either
byte order, with the relocation types of the CPU's ELF ABI, which GNU
ld and lld link and which binutils and LLVM's tools read.

- **Refined by:** `ELF`
- **From:** DESIGN principle 4, §6; UC1

### REQ-13: Debugging and unwinding

[REQ-13] An ELF object can carry DWARF line information, so a debugger
steps through the source, and the unwind tables compilers ask for, so
a debugger or runtime walks the stack.

- **Refined by:** `ELF`, `DIR`
- **From:** DESIGN §6

### REQ-14: A listing for review

[REQ-14] ptasm can list every line with its address and bytes, then the
sections and symbols, for a person to read.

- **Refined by:** `LST`
- **From:** DESIGN §6; UC4

### REQ-15: The same input, the same output, and its maker named

[REQ-15] The same input and options give the same bytes, in every
format, run after run; an ELF object names the ptasm that made it,
unless told not to.

- **Refined by:** `OUT`, `ELF`, `CLI`
- **From:** DESIGN principle 4; the safety manual's determinism; UC1
  and UC2 (finding unintended change)

## Using it

### REQ-16: Every problem reported, and nothing written after an error

[REQ-16] A run reports every problem it finds, each with its file and
line where there is one, as text or in a form tools read, and writes no
output at all if any is an error, with an exit status that says so.

- **Refined by:** `DIAG`
- **From:** DESIGN §7, principle 2; M6 of the tool classification

### REQ-17: A command line for builds

[REQ-17] ptasm's command line selects the machine, the formats and the
options a build needs, finds an installed machine file by name, and can
name every file a run read, for the build to track.

- **Refined by:** `CLI`
- **From:** DESIGN §8 (linking is the build's, with standard tools);
  UC1, UC2; the safety manual's assumptions on the build (`AoU-9`)

### REQ-18: Views of a machine file for its review

[REQ-18] ptasm shows, without assembling anything, every form a machine
file accepts, where each was defined, what each instruction does, and
the file as loaded, so a person can review it against the CPU's
manual.

- **Refined by:** `CLI`, `OUT`
- **From:** UC3, UC4; the user's guide, "Reviewing a machine file for a
  custom CPU"

### REQ-19: Its limits stated

[REQ-19] What ptasm can't do, among the things its users would expect
of an assembler, is stated, so it is never found only by a wrong
result.

- **Refined by:** `LIM`
- **From:** DESIGN §8; the known defects

### REQ-20: Board support from the same files

[REQ-20] From a board file and the processor it names, a second tool,
`ptbsp`, writes what a program needs to start on that board, reading the
machine, system and board files as ptasm checks them, so a program and
the board it runs on can't disagree on the memory map or the reset
sequence; first among its files, the linker script: every section in the
board's load region, the reset entry and fixed vectors at their
addresses.

- **Refined by:** `SPEC-BSP-1`, `SPEC-BSP-2`, `SPEC-BSP-3`, `SPEC-BSP-4`, `SPEC-BSP-5`, `SPEC-BSP-6`, `SPEC-BSP-11`, `SPEC-BSP-12`, `SPEC-BSP-13`
- **From:** DESIGN §1; UC5; plan 0.3:E6

### REQ-21: Start-up code from the board

[REQ-21] `ptbsp` writes the start-up code, in assembly ptasm assembles:
from reset to `main` (the stack, `.data` copied, `.bss` cleared), and an
`_exit` that ends the run with `main`'s status on the board's stop
device, a failure never reading as a pass; and the board's constants,
for the start-up code and the program alike.

- **Refined by:** `SPEC-BSP-7`, `SPEC-BSP-8`
- **From:** DESIGN §1; UC5; plan 0.3:E6.T2, E6.T4

### REQ-22: A trap entry from the system file

[REQ-22] `ptbsp` writes the trap entry, from the system file's
exceptions and the machine file's ABI: every exception and interrupt
reaches a handler the program names, with the registers the ABI says a
function may change saved and restored around it, and a default handler
that ends the run with which trap it was.

- **Refined by:** `SPEC-BSP-9`, `SPEC-BSP-10`
- **From:** DESIGN §1; UC5; plan 0.3:E6.T3

### REQ-23: An emulator's decoder from the same file

[REQ-23] From a machine file, a third tool, `ptsim`, writes an
emulator's decoder for the CPU it describes, reading the file as ptasm
checks it, so the emulator decodes every instruction ptasm encodes as
that instruction: one pattern per instruction, each bit fixed, reserved
(must be zero, or doesn't matter) or an operand's, as the file says; and
nothing written when the file can't be decoded that way. It writes the
emulator's translator and CPU state from the file's semantics and
register list, so a program runs on the emulator as the semantics say,
its exceptions, privilege and special registers from the system file,
the emulator's board from a board file, and the registers as a debugger
sees them from the file's `debug.gdb`.

- **Refined by:** `SPEC-SIM-1`, `SPEC-SIM-2`, `SPEC-SIM-3`, `SPEC-SIM-4`, `SPEC-SIM-5`, `SPEC-SIM-6`, `SPEC-SIM-7`, `SPEC-SIM-8`, `SPEC-SIM-9`, `SPEC-SIM-10`, `SPEC-SIM-11`, `SPEC-SIM-12`, `SPEC-SIM-13`, `SPEC-SIM-14`, `SPEC-SIM-15`, `SPEC-SIM-16`, `SPEC-SIM-17`, `SPEC-SIM-18`, `SPEC-SIM-19`, `SPEC-SIM-20`, `SPEC-SIM-21`, `SPEC-SIM-22`, `SPEC-SIM-23`, `SPEC-SIM-24`, `SPEC-SIM-25`, `SPEC-SIM-26`
- **From:** DESIGN §1; plan 0.3:E18.T57, 0.3:E18.T58, 0.3:E18.T59, 0.3:E18.T60, 0.3:E19.T25

## Retired requirement IDs

None yet.
