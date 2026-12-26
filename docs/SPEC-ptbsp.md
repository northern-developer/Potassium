# ptbsp: specification

`ptbsp` writes board support: from a board file (SPEC.md §6.13) and the
processor it names, everything a program needs to start on that board,
as files a project builds (plan 0.3:E6). It is a tool of its own beside
`ptasm`, sharing `libptasm`, so it reads the machine, system and board
files exactly as `ptasm` checks them. Its requirements are numbered
`[SPEC-BSP-<n>]`, in the same ID space as SPEC.md's.

## 1. Command line

```
ptbsp --board BOARD -o DIR [--renode-cpu NAME] [--diagnostics-format FORMAT] [--fatal-warnings]
ptbsp --version
ptbsp --help
```

[SPEC-BSP-11] The man page, `docs/ptbsp.1`, is this section, written by
`scripts/gen-man.py` and installed with the binary (plan 0.3:E18.T69).

[SPEC-BSP-1] `ptbsp --board BOARD -o DIR`. `BOARD` is a board file: a bare name
is `<name>.board.json`, looked up in the folders a bare `-m` name is
(`$PTASM_MACHINES`, the installed folder, the source tree's); anything
with a `/`, or ending `.json`, is a path. The board is checked first, as
`ptasm --check-board` checks it (its processor's machine and system files
and `devices.json`, all beside it), and each problem is reported at the
file it is in, as `ptbsp`'s; with any error (a warning too, with
`--fatal-warnings`) nothing is written and the run exits 1. Otherwise `DIR` is made if it isn't there, each file `ptbsp`
writes goes into it under a fixed name, and the run exits 0.

[SPEC-BSP-2] `--version` prints `ptbsp` and its version, the same as
`ptasm`'s, and `-h`/`--help` the usage; each then exits 0. `--board` and
`-o` are both required. `--diagnostics-format` and `--fatal-warnings` are
`ptasm`'s (SPEC-CLI-42, and SPEC.md §9's formats; plan 0.3:E18.T62's N9).
`--renode-cpu NAME` names the Renode CPU class the platform's CPU is,
instead of Renode's own for the processor (SPEC-BSP-12).

## 2. The linker script

`link.ld`, in GNU ld's language, read by GNU ld and ld.lld alike (plan
0.3:E6.T1). It is written from the board (SPEC.md §6.13) and its
processor's system file (§6.12), and names its symbols as picolibc's
linker script does, so picolibc's start-up code and `ptbsp`'s share it.

[SPEC-BSP-3] **Memory**: `ENTRY(_start)`; `MEMORY` holds every region of
the board under its own name, at its base and size, `rwx` for a `ram`
region, `rx` for `rom` and `flash`. Two program headers, `text` (read
and execute) and `data` (read and write), keep code and data apart.

[SPEC-BSP-4] **Sections**, all in the board's `load` region: `.vectors`
(kept), `.text`, `.rodata` (in `text`), then `.data` and `.bss` (in
`data`; `.bss` takes no room in the file). Where the system file's
vectors are fixed addresses (OR1K), `.vectors` is at the lowest of them
and the reset vector, and `.text` at one past the last vector (the
highest plus the smallest distance between two); where they are read
from a register (RISC-V's `mtvec`), `.vectors` is 4-byte aligned, and
comes after `.text.start`, a section of its own, first in the region,
holding the input section `.text.start`, so that `.text`'s `*(.text
.text.*)` doesn't take it. The start-up code's reset entry reaches
`_start` (`ENTRY`) by where the script places it: with fixed vectors,
the input section `.vectors.reset` is the first thing in `.vectors` at
the reset address (the system file's reset PC), and each exception's
`.vectors.<name>` at its vector, in address order, each by `. = offset;`
where its address is above `.vectors`' start (code that outgrows its slot
moves the location counter backwards, which the linkers refuse); with a
register, `_start`
is in `.text.start`, at the load region's base, so the CPU must reset
there: a board whose reset address (the system file's reset PC, else
the board's `reset`) is anywhere else is an error at the board file, and
nothing is written (plan 0.3:E18.T62's F2). `.data` and `.bss` are
8-byte aligned at both ends.

[SPEC-BSP-5] **Symbols**, each `PROVIDE`d, so a program may define its
own: `__stack`, the top of `load`; `__stack_size`, 0x1000; `__data_start`
and `__data_end`, `.data`'s bounds; `__data_source`, its load address;
`__bss_start` and `__bss_end`; `__data_size` and `__bss_size`, their
differences (picolibc's start-up code reads them); `_end` and
`__heap_start`, `.bss`'s end; `__heap_end`, `__stack - __stack_size`. The script fails the link when
`__heap_end` is below `__heap_start`.

[SPEC-BSP-6] **Small data**: where the machine file's `abi` names a
global pointer's symbol (RISC-V's `__global_pointer$`), `.data` starts
with `.sdata`, `.srodata` and their subsections, the symbol 0x800 past
their start, and `.bss` starts with `.sbss`, so the global pointer
reaches both. Elsewhere there are none.

## 3. The start-up code

`start.asm`, assembled by ptasm in Intel syntax (plan 0.3:E6.T2).

[SPEC-BSP-7] `start.asm` is a comment naming the board and the template,
`.include "board.inc"`, then the processor's template, `<CPU>.start.asm`
beside its machine file (installed with it), as it is. `board.inc`, written
beside it, is a comment naming the board and saying not to edit it, then
every `.EQU PTBSP_*` constant ptbsp generates, so a program assembled apart
from `start.asm` may `.include "board.inc"` too; both are assembled with
`--include-dir DIR` (SPEC.md, SPEC-DIR-36). It begins with `.EQU`
constants from the stop device's register (the writable one with `pass`
and `fail` values): `PTBSP_STOP`, its address (the device's base plus
the register's offset times the device's scale); `PTBSP_STOP_PASS` and
`PTBSP_STOP_FAIL`; and, from its `exitCode`, `PTBSP_STOP_SHIFT` and
`PTBSP_STOP_MASK`, the code's width as ones: an exit status's 8 bits, or
fewer where the register has less room above the shift (both 0 without
one); then, for each device on the board, by name,
`PTBSP_<DEVICE>_BASE`, its base, and `PTBSP_<DEVICE>_<REGISTER>` for each
of its type's registers in the catalogue, the register's address (an
array's first): `PTBSP_CLINT_MTIMECMP`. Each name is the board's or the
catalogue's, upper case, with an underscore for any character a name
can't hold (SPEC.md §3). The trap entry's constants (SPEC-BSP-9, SPEC-BSP-10)
follow them, unless the processor has no trap template. A processor with no start-up template gets `link.ld` alone, with a
warning at the template's path, and the run still exits 0.

[SPEC-BSP-8] A template gives a reset entry that reaches `_start`
(SPEC-BSP-4), a global `_start` and a weak `_exit`. `_start` sets the
stack pointer to `__stack`, copies `.data` from `__data_source` a word
at a time unless it is already there, clears `.bss` a word at a time,
calls `main` with argc and argv 0, and passes its result to `_exit`.
`_exit(status)` writes `PTBSP_STOP_PASS` to `PTBSP_STOP` for status 0,
else `(code << PTBSP_STOP_SHIFT) | PTBSP_STOP_FAIL`, then waits, should
the device not stop the run. The code is the status where it fits in
`PTBSP_STOP_MASK`, else `PTBSP_STOP_MASK` itself, all ones, "a non-zero
value out of range": with an 8-bit code, `_exit(0x1200)` and `_exit(256)`
end the run with 255, never with a code whose low bits read as a pass
(a host's exit status keeps 8 bits: QEMU's run of `sifive_test`'s 0x100
exits 0). OR1K's also clears `r0`
first, which the architecture leaves to software; RISC-V's writes `mtvec`
first of all (the trap entry's address, direct mode, so a trap during the
rest of start-up is caught), sets `gp` to `__global_pointer$` (the machine
file's `abi.globalPointer`) with relaxation off, and puts `_start` in
`.text.start`.

## 4. The trap entry

Appended to `start.asm` from the processor's trap template,
`<CPU>.trap.asm` beside its machine file (installed with it), in Intel
syntax (plan 0.3:E6.T3).

[SPEC-BSP-9] After the start-up code, `start.asm` holds the trap entry: a
comment naming the template, a `.weak <name>_handler` for each of
the system file's exceptions with a number of its own (one numbered in
each mode, by each number) and each interrupt giving its own number
(RISC-V's), and in `.rodata` their tables by number, `ptbsp_exceptions`
and `ptbsp_interrupts` (an address each, `.ADDR`, 0 where no exception or
interrupt has the number or the program defines no handler). Where the
vectors are fixed, the template's lines between `; ptbsp: each vector`
and `; ptbsp: end` are written once per exception, in its input section
`.vectors.<name>` (SPEC-BSP-4), after `PTBSP_EXCEPTION .SET <number>`;
then the rest of the template. `board.inc` (SPEC-BSP-7) holds the frame's `.EQU` constants (SPEC-BSP-10),
`PTBSP_EXCEPTION_COUNT` and `PTBSP_INTERRUPT_COUNT` (one past the highest
number in each table; 0 for none). A template's entry saves the frame, calls
the handler by its table with the frame's address as its one argument,
`default_handler` where the table holds 0, then restores the saved PC and
status from the frame (a handler may change them: RISC-V's `ecall` saves
its own address, so a handler that returns past it adds 4), and the
registers, and returns from the exception; handlers run with interrupts
off, as the CPU leaves them, and don't nest. A weak `default_handler`
calls `_exit` with 128 plus the number, 16 more for an interrupt's own
number, so a run without a handler shows which trap it took. A processor
with start-up code but no trap template gets none, with a warning at the
template's path.

[SPEC-BSP-10] **The frame** (constants in `board.inc`, so an assembly or C handler uses
the offsets), on the stack, below the red zone (the
machine file's `abi.stack.redZone`, `PTBSP_RED_ZONE`): word 0 the
exception's number (`PTBSP_FRAME_NUMBER`), word 1 1 when the number is an
interrupt's own (the system file's `entry.save` source `interrupt`), else
0 (`PTBSP_FRAME_INTERRUPT`), word 2 the saved PC (`PTBSP_FRAME_PC`), word
3 the saved status (`PTBSP_FRAME_STATUS`), then `PTBSP_FRAME_R<n>` for
each general register in ascending order that the `abi` block doesn't
have a function preserve, less one that holds a constant and the stack,
global and thread pointers, plus the link register; a word is
`regBits` wide. `PTBSP_FRAME_SIZE` is rounded up to `abi.stack.align`.
OR1K's frame holds 19 registers (`r3`-`r9`, `r11`-`r13`, the odd ones
`r15`-`r31`), 92 bytes; RV32I's 16 (`ra`, `t0`-`t2`, `a0`-`a7`, `t3`-`t6`),
80 bytes, with no red zone. RISC-V's one entry, `mtvec`, reads `mcause` for
the number (bits 30-0) and the interrupt flag (bit 31), and `mepc` and
`mstatus` for the saved PC and status; its interrupts are dispatched by
`ptbsp_interrupts`, its exceptions by `ptbsp_exceptions`.

## 5. The Renode platform

[SPEC-BSP-12] `board.repl`, Renode's platform description for the board,
written beside `link.ld` when Renode has a CPU for the processor: RV32I's
is Renode's `CPU.RiscV32`; any other processor gets no `board.repl`, and no
message. It holds, in this order, each memory region as a
`Memory.MappedMemory` at the region's base and size; each device of the
board, in name order, as its type's Renode peripheral (SPEC-BSP-13) at the
device's base; and the CPU, last: `cpu: CPU.RiscV32 @ sysbus` with `cpuType`
`"rv32i_zicsr_zifencei"` (RV32I, with its `zicsr` and `zifencei`
extensions, the least that runs the board's programs, and `m` and `c` when
the board's model has them: `"rv32imc_zicsr_zifencei"` for `riscv-virt`), the
`PrivilegedArchitecture.Priv1_12` (under which MRET and SRET to a lower mode
clear `mstatus.MPRV`, as under QEMU),
`hartId: 0`, and `timeProvider` the board's CLINT. With `--renode-cpu NAME`
the CPU line is `CPU.NAME` with `cpuType` alone, since Renode refuses a
property a class doesn't have and `ptsim renode`'s class has none of the
others; the rest is the same. A program that needs no interrupt or trap runs
on it as on the stock CPU; that class has no interrupts yet. `NAME` is a
letter or `_`, then letters, digits or `_`; any other is an error.
Interrupts are wired from the board file: a device's output goes to the
receiving device's line, or to the CPU input the system file numbers (RISC-V's
`mcause`: machine external 11), by the numbers the device's `renode.outputs`
gives (SPEC-BSP-13). The stop device, which Renode has no model of, is a
`Python.PythonPeripheral` whose script logs one line when the program writes
its finisher, `ptbsp exit status N`: `N` is 0 for the pass value and the
code written above the fail value's bits for the fail value, as QEMU's
`sifive_test` reads them; a program's end is read from Renode's log
by that line.

[SPEC-BSP-13] A device type's `renode` entry in `devices.json` gives
`type`, the Renode peripheral's class; `outputs`, each interrupt output's
connection (a name or an index); and `props`, each property written under
its name as given. A prop's value may be `$size` (the device's size) or
`$<name>`, one of the device's properties (`timebaseHz`, `lines`, the
board's override included): a name the device doesn't have is never guessed
(below). A value with a line break is written as a triple-quoted string. A
device whose type has no `renode` entry, a wired output with no connection
in it, or a `$<name>` the device doesn't have, is a warning at
`devices.json` that names the device and its type: `board.repl` is not
written, and the other files are (an error, and nothing written, with
`--fatal-warnings`).

## Retired requirement IDs

None yet.
