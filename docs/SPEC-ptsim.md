# ptsim: specification

`ptsim` writes emulator models from a machine file: a QEMU target whose
instructions are the machine file's, so a program can run on the CPU the
file describes (plan 0.3:E18). It is a tool of its own beside `ptasm`,
sharing `libptasm`, so it reads the machine file exactly as `ptasm` checks
it. Its requirements are numbered `[SPEC-SIM-<n>]`, in the same ID space as
SPEC.md's.

Its templates are its own, written for it: nothing of QEMU's or Renode's
source is copied into `ptsim` or into what it writes.
[SPEC-SIM-8; inspection] Each file `ptsim` writes says that it was written by `ptsim`,
carries an `SPDX-License-Identifier: MIT` line, and says that the machine
file it came from keeps its own licence. (MIT is compatible with QEMU's
GPL-2.0, so the files can be built into QEMU.)

## 1. Command line

```
ptsim qemu -m MACHINE [--model NAME] [--board BOARD] -o DIR [options]
ptsim qemu --board BOARD -o DIR [options]
ptsim renode -m MACHINE -o DIR [--name NAME] [--model NAME] [options]
ptsim --version
ptsim --help
```

[SPEC-SIM-24] The man page, `docs/ptsim.1`, is this section, written by
`scripts/gen-man.py` and installed with the binary (plan 0.3:E18.T69).

[SPEC-SIM-1] `ptsim qemu -m MACHINE -o DIR`, or `ptsim qemu --board BOARD
-o DIR`. `MACHINE` is a machine file, found as `ptasm`'s `-m` finds one (a
bare name is `<name>.json` in the machine folders; anything with a `/` is
a path), and `--model NAME` applies one of its models, as `ptasm`'s does.
`--board BOARD`, a board file found as `ptbsp`'s, is checked as `ptbsp`
checks it; it names its machine file (and model), which is `MACHINE` when
`-m` isn't given, and must be `MACHINE` when it is (plan 0.3:E18.T62's
N7); the board's model is applied either way, unless `--model` gives
another. One of the two is needed, and `--model` needs `-m`. The files are
checked first; with any error (a warning too, with `--fatal-warnings`)
nothing is written and the run exits 1. `--diagnostics-format` and
`--fatal-warnings` are `ptasm`'s. Otherwise `DIR`, the target's
folder, is made if it isn't there, each file goes into it under a fixed
name, and the run exits 0.

[SPEC-SIM-9] **The files** are QEMU's `target/<name>/`: `insns.decode`,
`translate.c`, `helper.h`, `helper.c`, `cpu.h`, `cpu.c`, `cpu-param.h`,
`cpu-qom.h`, `meson.build` and `Kconfig`; with them `configs/` and, with
`--board`, `board/` (§5), which go elsewhere in QEMU's tree. `--name NAME` is the target's
name, QEMU's `target/NAME` and `qemu-system-NAME`, from which the files'
C names are made; by default it is the machine file's `cpuName` in lower
case with `a` after it: OR1K's target is `or1ka`. A name is a letter, then
letters, digits or `_`, since C names begin with it; any other, given or by
default, is an error, and nothing is written. The files are made
from templates, each `@KEY@` marker filled once, in one pass; a key two
parts of ptsim both make, a file made twice, or a marker no part fills
is an error, and nothing is written (plan 0.3:E18.T62's F7).

[SPEC-SIM-25] `ptsim renode -m MACHINE -o DIR [--name NAME] [--model NAME]`
writes a Renode target (plan 0.3:E19.T25) from the machine file, found and
modelled as for `qemu`, with `ptasm`'s `--diagnostics-format` and
`--fatal-warnings`. `--name NAME` is tlib's name for it, `arch/NAME` and
`translate-NAME-le.so`; by default it is the machine file's `cpuName` in
lower case with `a` after it, as for `qemu` (RV32I's is `rv32ia`; the tests pass `--name riscva`). `DIR`
gets the files of tlib's `arch/<name>/` (Renode's translation library):
`cpu.h`, `cpu_registers.c`, `cpu_registers.h`, `translate.c`, `helper.c`,
`helper.h`, `op_helper.c`, `arch_callbacks.c`, `arch_callbacks.h`,
`arch_exports.c` and `arch_exports.h`; `insns.decode`, the decoder's
description, which QEMU's `decodetree.py` turns into C when the library is
built; and `<Name>.cs`, the CPU's C# class (`Riscva.cs`), a
`TranslationCPU` whose `Architecture` is the target's name. The class
exposes the registers `R0` to `R31` and `PC`; others, and interrupts, come
later. `ptsim` writes no board and no platform. A machine file `ptsim
renode` can't write for is an error, and nothing is written: one with a
delay slot or a `previousPc` register (not written yet), a big-endian CPU
(its library is built little-endian only for now), or a CPU that isn't 32
bits. The name is as SPEC-SIM-9 has it. `scripts/register_renode.py` puts the files into a Renode
source tree and builds the library; an `arch/NAME` that `ptsim` didn't write,
as Renode's own CPUs' are, stops it with nothing changed.

[SPEC-SIM-2] `--version` prints `ptsim` and its version, the same as
`ptasm`'s, and `-h`/`--help` the usage; each then exits 0. A subcommand
is required, and `qemu`'s `-o`; it missing is a usage error, and `-m` and
`--board` both missing an error (SPEC-SIM-1). A reason ptsim can't write
the target is reported at the file it is in: the machine file, its
system file, the board, or the board's `devices.json` (plan 0.3:E18.T62's
F3).

## 2. The decoder

`insns.decode`, the instruction set in the language of QEMU's decodetree
(`scripts/decodetree.py`), which turns it into the decoder a target's
translator calls (plan 0.3:E18.T57).

[SPEC-SIM-3] **One pattern per instruction**, in mnemonic order, named
as QEMU names its own: the mnemonic in lower case, each character that
isn't a letter or digit as `_` (`l.add` is `l_add`, `FENCE.I` is
`fence_i`). Of an instruction's forms, one whose pattern another of its
forms covers (every bit the other fixes it fixes the same way: bare
`l.nop` under `l.nop imm`) adds nothing; forms that differ otherwise are
an error. A pseudo-instruction has no pattern, and neither has a form
that isn't allowed (`error`).

[SPEC-SIM-4] **Each bit**, from the highest, is the bit its form's
format gives it (SPEC.md §6.4): a constant's or a `set` value's bit as
`0` or `1`; a `zeros` bit `0`; an `ignored` bit `-`; an operand field's
bit part of that field. The bits are written in the format's runs, a
space between a field piece or reserved range and the next.

[SPEC-SIM-5] **An operand field** in one piece whose value starts at bit
0 is written in the pattern by its machine-file name and width (`rD:5`),
`s` before the width when it is signed (`signed`, or a `pcrel` field):
`imm:s16`. Any other is a field of its own, `%name`, defined once before
the patterns, its pieces from the most significant (`%s_imm 25:s7 7:5`);
the pattern names it after its bits, which it writes as `.`. A field
whose value's lowest bit isn't bit 0 (a branch's offset in words) adds
`!function=ex_shift_<n>`, the translator's function that shifts it back
by `n`.

[SPEC-SIM-6] **The header**: a comment naming the machine file and
`ptsim`, the licence lines of SPEC-SIM-8, and the instruction width.
A CPU with two widths has a file for each: the wider as `insns.decode`,
the narrower as `insns16.decode`. Patterns of which one covers another
are a group, the more specific first.

[SPEC-SIM-7] **What can't be decoded is an error**, naming the
instruction and form, and nothing is written: a form written as
`bytes` (its reserved bits aren't known; write it with fields and
reserved ranges), an optional byte, a field whose pieces leave a gap in
its value, or two widths whose length the first halfword doesn't give
(it must hold bits that are all 1 in every 32-bit instruction, one of
which each 16-bit instruction fixes to 0). A `nonzero` field's 0, and a
register outside its field's class, are reserved: the instruction's
translation refuses the word, and the decoder tries a wider pattern of
its group, or calls it illegal. With two widths, only a 32-bit
instruction's second halfword is fetched; an illegal instruction's saved
bits are its own 16 or 32; and `misa`, if the system file has it, says C.

## 3. The translator

`translate.c`: for each of the decoder's patterns, a function that turns
the semantics (SPEC.md §6.9) of the form the pattern was written from into
QEMU's TCG, and the loop that translates a block of instructions (plan
0.3:E18.T58).

[SPEC-SIM-10] **Reads before writes**: each value is computed into a
temporary, reading the registers, flags and memory as they were before
the instruction (SPEC-SEM-7). Then its effects are committed, in this
order: traps, stores, writes to registers and flags, the jump. An effect
under `if` is committed only when the condition, computed with the
values, is 1. An instruction that always traps commits nothing else. A
form without semantics is translated as a word that doesn't decode.

[SPEC-SIM-11] **Values**: an operand field is its register's value, or
the number as the assembler writes it (a `pcrel` field the target
address); `PC` is the instruction's address and `pc.next` the address
after it and its delay slot. Each operation of SPEC-SEM-4 is its TCG
operation at its width. A division whose result isn't defined divides
by 1 instead, so it can't stop QEMU. `reg(space, a)` calls the space's
read or write helper, the address cut to the space's width.

[SPEC-SIM-12] **Jumps**: a write to `PC` sets the target, taken after the
instruction and its `delaySlot` instructions; when QEMU ends the block
before then, the next block takes the delay over. A write to a register
in a space ends the block after the instruction.

[SPEC-SIM-13] **What isn't translated yet is an error**, naming the
instruction and form, and nothing is written: an operation `ptsim`
doesn't translate, or doesn't at the width used (`rotr.17`); `$n` and
`ea(n)`; `halt()`; a `helper(...)` other than `wfi` (nothing: the CPU
has no interrupt inputs to wait for) and `fence_i` (ends the block, so
the next instruction is translated afresh); a target whose registers
aren't 32 bits, or whose instructions aren't 16 or 32; with two
widths, a `previousPc` register. A register's field
(`SR.SM`) is read and written in place, the write committed with the
other register writes.

## 4. The CPU state

[SPEC-SIM-14] **The state** (`cpu.h`): the general registers; the PC; the
jump waiting for its delay slot; each flag, as 0 or 1; each register
outside the general ones (in a space, or hidden), a flags register
holding its other bits. A general register that reads as a constant
(`const`) gives it to every read and keeps it on a write. A reset clears
the state, then sets the system file's reset values (§6).

[SPEC-SIM-15] **A register space** has a read and a write helper: the
register listed at the address is read or written (a flags register
whole: its flags, and its other bits); any other address reads 0, and a
write to it does nothing, unless the system file says otherwise (§6).

[SPEC-SIM-16] **Exceptions**: a word that doesn't decode raises `decode`,
and `trap(name)` its exception. With no system file beside the machine
file, either stops the CPU and logs the exception's name and address;
with one, it is taken as §6 says.

[SPEC-SIM-17] **The CPU**: one model, `any` (`-cpu any`); every address
is its own, with no MMU; GDB's registers are the general ones, then the
PC, then each flags register whole, in the machine file's byte order,
unless the machine file has `debug.gdb` (SPEC-SIM-22).

[SPEC-SIM-22] **The target description** (plan 0.3:E18.T18): with the
machine file's `debug.gdb` (SPEC-MF-98), GDB's registers are its, in its
order, each reading the register it names: a general register, the PC,
or a register kept outside them, a flags register whole. `ptsim` writes
`gdb-xml/<name>-core.xml`, the feature with each register's name, width
and type: `code_ptr` for the PC and the `abi` block's `link`, `data_ptr`
for its `stack`, `frame` and `globalPointer` registers, a flags type for
a flags register (its fields from the system file, else its flags), and
`int` for the rest. QEMU reads it as the CPU's core description
(`gdb_core_xml_file`), and offers it to a debugger (`qXfer:features:read`),
with `debug.gdb`'s `architecture` as its architecture (`gdb_arch_name`).
A `debug.gdb` register `ptsim` doesn't keep whole (a part of another) is
an error.

[SPEC-SIM-26] **Debugging in Renode** (plan 0.3:E19.T26): with the machine
file's `debug.gdb` (SPEC-SIM-22), `<Name>.cs`'s `GDBFeatures` is that
feature, which Renode's GDB server offers a debugger as its `target.xml`
(`qXfer:features:read`): the same feature name, and each register's name,
width and type, in the same order, as the QEMU model's `gdb-xml` file (one
list, `QemuTarget::gdb`, writes both), each with the number the class gives
it (`R0` to `R31` as 0 to 31, the PC as 32); `GDBArchitecture` is
`debug.gdb`'s `architecture`. Without `debug.gdb` the class has no feature
and its architecture is its name. A `debug.gdb` register that is neither a
general register nor the PC is an error: the class has no other. LLDB and GDB
break by line, step, backtrace and read every register by its name on the
generated CPU.

## 5. QEMU's configuration and the board

[SPEC-SIM-18] **The configuration**: `configs/target.mak`, the target's
system emulator (its name, its byte order, its registers' width and, with
`debug.gdb`, its target description's file), and
`configs/devices.mak`, its default devices, which its boards' Kconfig
choose: QEMU's `configs/targets/<name>-softmmu.mak` and
`configs/devices/<name>-softmmu/default.mak` (plan 0.3:E18.T60).

[SPEC-SIM-19] **The board**: with `--board`, `board/` is QEMU's
`hw/<name>/`: a machine named as the board file is (`or1k-virt`), the
target's default, holding the CPU, each memory region (`ram` as RAM,
`rom` and `flash` as ROM) and each device as QEMU's own model of its
type: `ns16550a` as QEMU's memory-mapped 16550 (its `clockHz` over 16 as
the baud base, its scale as the register shift, the board's `console`
on QEMU's first serial port) and `sifive_test` as QEMU's SiFive test
device; with its `Kconfig`, selecting those models, and its
`meson.build`. QEMU's CLINT and PLIC need QEMU's own RISC-V CPU, so a
type whose `compatible` is `riscv,clint0` or `sifive,plic-1.0.0` is
`ptsim`'s own model, written beside the board (`clint.c`, `plic.c`) from
the catalogue's registers and the SiFive specifications (plan
0.3:E18.T63): the CLINT's `msip`, `mtimecmp` and `mtime` (counting at its
`timebaseHz`), its outputs `software` (`msip`'s bit 0) and `timer`
(`mtime` >= `mtimecmp`); the PLIC's lines, a context for each output
with its `enable_`, `threshold_` and `claim_` registers, a line made
pending as it goes high, a claim taking the pending, enabled line of
highest priority above the context's threshold until it is completed.
A device of a type `ptsim` has no model for is an error. Each device's
interrupt is connected as the board says: to one of the CPU's inputs
(SPEC-SIM-23) or to a line of a device made before it, a device that
receives lines being made first. With a timer in the CPU (SPEC-SYS-9),
the CPU's `clock-hz` is the board's `clockHz`, which it then needs; with a
board `reset` (SPEC-BRD-5), the CPU's `reset-pc` is it.

## 6. The system file

With a system file beside the machine file (SPEC §6.12), checked as
`ptasm --check-system` checks it, the target follows it as the semantics
tester does (SPEC-SEM-30; plan 0.3:E18.T59).

[SPEC-SIM-20] **Exceptions** are the system file's, by number. A
`trap(name)`, a word that doesn't decode (as the exception `decode`
raises, the first by priority), a space access above the current mode
(`privilege.violation`), an access to a space's unlisted address that
traps, and a misaligned load or store where `memory.misaligned` traps
raise theirs, precisely: nothing the instruction wrote is kept. Taking
one saves each `entry.save` register or field from the state before (the
PC as the exception's `pc` says, or the jump's address in a delay slot;
the address as its `address` says: the instruction's for `fetch`, the
access's for `data`, the instruction's own bits for `instruction`, 0 for
`zero`, none for `none`), then applies `entry.set`, then
sets the delay-slot flag (1 in a delay slot, else 0), then jumps to the
vector: its own, or the bits of the register its `vectorFrom` names, in
place (RISC-V's `mtvec.BASE`). An exception's `numberByMode` gives its
number by the mode it was raised in (RISC-V's `ECALL`). A `privileged`
instruction raises `privilege.violation` below its mode. A space whose
access comes from the address, as `riscv` (bits 9:8 the lowest mode,
11:10 = 3 read-only), is checked so. Two names at one address are one
register, the last listed. A delay-slot PC other than the jump's, an
exception in a delay slot of more than one instruction, and access from
the address by another rule are errors: `ptsim` doesn't write them yet. An exception
raised by an interrupt (SPEC-SIM-23) saves as its `pc` the instruction
not yet run, and, for an exception with no number of its own, the
interrupt's `number`; `entry.save`'s `interrupt` is 1 then, else 0.

[SPEC-SIM-21] **The registers**: those only the system file knows, in a
space, are kept in the state and listed in their space; reset sets the
PC and each register's reset value; a write, by an instruction, through
a space or on entry, leaves a read-only register and read-only fields
unchanged and fixed fields at their value; each space access is checked
against the mode the register's `privilege` gives, the mode read from
`privilege.mode`. Where the system file gives no reset vector, reset
sets the PC to the CPU's `reset-pc` property, which the board sets
(SPEC-SIM-19; plan 0.3:E18.T64), else 0. A program's write follows the register's `effects`
(SPEC-SYS-3; plan 0.3:E18.T63): `jump` sets the PC and leaves the block;
a write through a space ends its block, which returns to QEMU's loop
with a target that has interrupts, so a mode change or an interrupt now
enabled takes effect before the next instruction (`modeChange`,
`interruptRecheck`); a `levelStatus` register keeps its value; a `warl`
field keeps its own for a value its `values` don't name; a timer's
registers (`timerControl`) count, start and stop it as SPEC-SYS-9 says;
and a `previousPc` register is set, at the end of each block, to its
last instruction's address, as QEMU's own OR1K keeps `PPC`. An effect
`ptsim` doesn't write, or `timerControl` on a register no `timer` names,
is an error.

[SPEC-SIM-23] **Interrupts** (plan 0.3:E18.T63): each of the system
file's interrupt inputs without a `timer` is a named GPIO input of the
CPU (`external`, with a line for each of its `lines`), whose level is its
`pending` bit, or line *n*'s bit of its `pending` register. While any
input is pending, QEMU asks the CPU at each block's end; it takes the
first input, by `priority`, that is pending with each `enable` set (a
whole register of an input with lines as a mask of its pending lines)
and that `privilege.interruptEnable` allows in the current mode, raising
its exception (SPEC-SIM-20). A `timer` (SPEC-SYS-9) is a QEMU timer of
the CPU, on QEMU's virtual clock.
