# ptasm specification

`ptasm` (a **P**ro**t**otype **As**se**m**bler for custom CPUs, pronounced
"potassium") is a table-driven cross-assembler. The instruction set is not
built in: a JSON file (a *machine file*) describes each target CPU's encodings,
and one assembler serves every target. This document specifies ptasm's
behavior as it stands. `plan/` tracks planned changes;
`docs/USERS_GUIDE.md` is the shorter guide for machine file authors.

Contents: 1 Command line · 2 Source language · 3 Operands and
expressions · 4 Directives · 5 Sections and addresses · 6 The machine file
format · 7 Encoding · 8 Output formats · 9 Diagnostics · 10 Internals ·
11 Known limitations · 12 Glossary

---

## 1. Command line

```
ptasm [options] source
ptasm -I [-m machine]
ptasm --list-machines
```

[SPEC-CLI-32] The man page, `docs/ptasm.1`, is this section, written by
`scripts/gen-man.py` (plan 0.2:E4.A8) and installed with the binary.

| Option | Meaning | Default |
|---|---|---|
| [SPEC-CLI-1] `source` | Source file to assemble. | required (except `-I`) |
| [SPEC-CLI-2] `-m`, `--machine` | machine file: a bare name is looked up as `<name>.json` (`.json` appended if missing) in `$PTASM_MACHINES`, then the installed `share/ptasm/machines` beside the binary's `bin/`, then, in a development build only, the source tree's `machines/` (a release build, the `release` preset, leaves that folder out, so its binaries hold no path of the machine that built them); the first folder that has it wins. Anything containing `/`, or absolute, is used as a path. `ptasm-settings` names the settings file, never a machine. | required, unless the settings file gives a default (§1.1) |
| [SPEC-CLI-3] `--model NAME` | Apply the machine file's model `NAME` in place of its `defaultModel` (§6.1); the file's `cpuName` applies its globals alone. An instruction from a model not applied is then unknown, as with GCC's and LLVM's `-mcpu`. A name that is neither a model nor the `cpuName` is an error; `--model default` is the `defaultModel` itself. | the file's `defaultModel` |
| [SPEC-CLI-4] `-f`, `--format` | `bin`, `hex`, `srec` or `elf` (§8). | required to assemble, unless the settings file gives a default (§1.1) |
| [SPEC-CLI-5] `-o`, `--output` | Output file; `-` for stdout. | the source path with its extension replaced: `.bin`, `.hex`, `.srec`, or `.o` for `elf` |
| [SPEC-CLI-6] `-l`, `--list [path]` | Also write a listing (§8.5) to `path`, or to stdout if no path is given or it is `-`. | off |
| [SPEC-CLI-7] `--org N` | Start address (decimal or `0x` hex). Overrides every `.ORG` in the source; `--no-org` undoes a default (§1.1). | 0 |
| [SPEC-CLI-8] `-s`, `--syntax` | `intel`, `att`, or `auto`, from the extension (§2.1). | the settings file's `syntax`; else the machine file's syntax for the source's extension (`syntaxes`, §6; plan 0.3:E7.A4); else `att` if the source ends in `.s`, `intel` otherwise |
| [SPEC-CLI-9] `-w`, `--warn` | Downgrade machine file problems and "no encoding rule" errors to warnings (§9.2); what they are about is left out of the output, and the run exits 2. `--no-warn` undoes a default (§1.1). | off |
| [SPEC-CLI-10] `--diagnostics-format text\|json\|sarif` | How warnings and errors are written (§9.3): GCC-style text, JSON (one object per line) or one SARIF 2.1.0 log. | `text` |
| [SPEC-CLI-11] `-v`, `--verbose` | Print the CPU header, internal trace output, a summary of the effective settings and `Done.`. Never changes what counts as an error. `--no-verbose` undoes a default (§1.1). | off |
| [SPEC-CLI-12] `-I`, `--isa` | Print the machine file's CPU header and every supported mnemonic/operand combination, then each pseudo-instruction form, marked, with its alternatives' sizes (`LI reg, imm  -> becomes: 4, 4 or 8 bytes`), then exit. | — |
| [SPEC-CLI-13] `--semantics` | With `-I`: each form, then its semantics and what ptasm works out from them (§6.9), or "no semantics". | off |
| [SPEC-CLI-14] `--origins` | With `-I`: each form with the machine file (and model) that defined its instruction, and every file that changed or removed it; then the instructions a later file or model removed (§6.1). | off |
| [SPEC-CLI-15] `--dump-machine` | Print `-m`'s machine file as ptasm loaded and checked it: includes merged, its model applied, as JSON. Then exit; no source needed. | -- |
| [SPEC-CLI-43] `--check-system` | Check `-m`'s system file, `<CPU>.system.json` beside the machine file, against it (§6.12, plan 0.3:E1.T1). Then exit; no source needed. | -- |
| [SPEC-CLI-44] `--check-board BOARD` | Check a board file against its processor's machine and system files and the device catalogue, all beside it (§6.13, plan 0.3:E1.T3). A bare name is `<name>.board.json`, looked up as `-m`'s are; anything with a `/`, or ending `.json`, is a path. The board names its processor, so `-m` is an error with it. Then exit; no source needed. | -- |
| [SPEC-CLI-16] `--dump-forms` | Print every instruction form as ptasm expanded it, as JSON: its size, each field's placement and build, its fixed values, which operand part fills each field, its semantics and delay slot; with the description, the register list and the `abi` block. What the semantics tester decodes from. Then exit; no source needed. | -- |
| [SPEC-CLI-17] `--tidy-machine FILE` | Print the machine file `FILE` (a bare name as for `-m`, or a path) tidied, then exit; no source needed. Every operand pattern is in its standard spelling (§6.5's untidy-spelling warning), at the top level, in `replace` and in each model; keys keep their order, and each value is on one line when it fits 100 columns, else one member per line. Only `FILE` itself: its includes are neither read nor merged. A file at schema version 1 is printed at 2 (SPEC-MF-94); another kind's file is refused, naming the option for it. The file is never changed: redirect stdout to keep the result. | -- |
| [SPEC-CLI-45] `--tidy-system FILE`, `--tidy-board FILE` | Print a system file (a CPU's bare name, looked up as `<name>.system.json` as `-m`'s are, or a path), or a board file (a bare name as for `--check-board`, or a path) or the device catalogue (its path), at schema version 2 and laid out as `--tidy-machine` lays out a machine file, then exit; no source needed. A file at version 1 is rewritten: `"kind"` and `"schemaVersion"` for `"format"`, and each key version 2 renamed (SPEC-SYS-1, SPEC-SYS-3, SPEC-BRD-1, SPEC-BRD-3, SPEC-BRD-4, SPEC-BRD-6) in its new spelling, in the place of the old. Another kind's file is refused, naming the option for it. The file is never changed. | -- |
| [SPEC-CLI-18] `-p`, `--pad` | `-f bin` only: zero-fill from address 0 up to the lowest section address. `--no-pad` undoes a default (§1.1). | off |
| [SPEC-CLI-19] `-g` | `-f elf` only (with another format it is an error): add DWARF 5 source-line information (§8.4), so a debugger can map addresses to source lines. `-g0`, GCC's, undoes a default (§1.1). | off |
| [SPEC-CLI-20] `--defsym NAME=value` | Define a constant, as `NAME .EQU value` would before the first line (§2.4). `value` is a decimal or `0x` number, optionally negative; `NAME` is spelled as in the source and can't be a register (`R<n>`, `PC`, `RIP`, or a name in the CPU's register list). Repeatable; the same name twice is an error. `--no-defsym` undoes a default (§1.1). | -- |
| [SPEC-CLI-21] `--no-ident` | Leave ptasm's identity (§8) out of every output: ELF's `.comment`, the S-record header, the listing's first line; `-g`'s producer is then `ptasm <version>`. So the output can be compared with GNU as's or llvm-mc's, which name no assembler, or with a golden file. `--ident` undoes a default (§1.1). | off: the identity is written |
| [SPEC-CLI-22] `--pic` | Position-independent code from the first line, as `.option pic` (§4.3) sets it, until a `.option nopic`: a pseudo-instruction's `isPic()` alternative (§6.11) is taken, RISC-V's `la` through the GOT. GNU as's `-fpic`, llvm-mc's `-position-independent` (plan 0.2:E2.A5). `--no-pic` undoes a default (§1.1). | off |
| [SPEC-CLI-23] `--include-dir DIR` | Where `.include` (§4.3) looks for a file after the current directory, in the order given; GNU as's `-I`, which is `--isa` here. Repeatable. `--no-include-dir` undoes a default (§1.1). | -- |
| [SPEC-CLI-24] `-MD` | Also write a make rule naming the files the run read: `output: source machine-file included-machine-files... included-sources...` (the machine file's `include`s, §6.1; then each file `.include` read, §4.3), spaces and `#` escaped with `\`, `$` as `$$`. Written only when the output is. `--no-MD` undoes a default (§1.1). | off |
| [SPEC-CLI-25] `-MF path` | With `-MD`: the rule's file; `-` for stdout. Without `-MD` it is an error, and `-MD` with `-o -` needs it. | the output's path with its extension replaced by `.d` |
| [SPEC-CLI-26] `--list-machines` | Print each folder a bare `-m` name is looked up in, in order (`$PTASM_MACHINES` if set, the installed folder, the source tree's in a development build), marked "(not found)" if missing, then the machine files in it (those with a `cpuName`, after their includes are merged, §6.1), each with its `cpuName`; a name an earlier folder already has is marked "(shadowed by ...)". Then exit; no source needed. | -- |
| [SPEC-CLI-42] `--fatal-warnings` | Every warning is an error: nothing is written and the run exits 1 (§9.1). With `-w` it is an error. `--no-fatal-warnings` undoes a default (§1.1). | off |
| `--no-settings` | Read no settings file, as when `-m` is given (§1.1). | off |
| `--show-defaults` | Print the settings file a run without `-m` reads, its hash and each default, then exit (§1.1). | -- |
| `--OPTION-default VALUE`, `--OPTION-default-clear` | Set or remove an option's default in the settings file, print the settings, then exit (§1.1). | -- |
| [SPEC-CLI-27] `-h`, `--help` | Usage. | — |
| [SPEC-CLI-28] `--version` | Print `ptasm` and its version (e.g. `ptasm 0.1.3`), then exit. | — |

[SPEC-CLI-29] A successful run prints nothing (unless `-v`) and exits 0. [SPEC-CLI-30] A run with any
error writes no output file (neither `-o` nor `-l`) and exits 1 (§9). [SPEC-CLI-33] A run
under `-w` that left out a line or a machine-file entry writes its output and exits 2, so
a build can't take it as a success; with nothing left out, `-w` changes nothing.
[SPEC-CLI-31] Outputs sent to stdout (`-`) come in a fixed order: the object, the
listing, the make rule, then `-v`'s summary.

### 1.1 Settings

[SPEC-CLI-34] There is no silent target (plan 0.3:E7.T1): a run without `-m` and with no default machine is an error, and so is a run that assembles without `-f` and with no default format. A run with `-m` therefore gives `-f` too.

[SPEC-CLI-35] A run without `-m` takes a default for each option it leaves out from `ptasm-settings.json`, the settings file, in the first folder of `-m`'s lookup that has one (`$PTASM_MACHINES`, the installed folder, the source tree's), read whole, never merged. A run with `-m`, or `--no-settings`, reads no settings file. `-I`, `--dump-machine`, `--dump-forms` and `--check-system` take only the machine and the model; `--check-board`, `--list-machines`, `--tidy-machine`, `--show-defaults`, `--version` and `-h` read no settings.

[SPEC-CLI-36] The file is JSON: `{ "kind": "settings", "schemaVersion": 2, "defaults": { "machine": "RV32I", "format": "elf" } }`, checked by `machines/settings_schema.json`. A default is written as its option takes it: a string, `true` for a yes/no option, a list of strings for `defsym` and `include-dir`. The options that may have one: `machine`, `model`, `format`, `syntax`, `org`, `pad`, `pic`, `g`, `no-ident`, `warn`, `fatal-warnings`, `diagnostics-format`, `verbose`, `MD`, `defsym`, `include-dir`.

[SPEC-CLI-37] Each default a run uses is a warning at the settings file: `ptasm-settings.json: warning: default used, as the command line has no -m: -f elf`.

[SPEC-CLI-38] The command line beats the settings: an option given, or its opposite (`--no-org`, `--no-pad`, `--no-pic`, `-g0`, `--ident`, `--no-warn`, `--no-fatal-warnings`, `--no-verbose`, `--no-MD`, `--no-defsym`, `--no-include-dir`; `--syntax auto`, `--model default`), leaves its default unused, and a list given replaces the default's. An option given twice, or with its opposite, is an error; `--defsym` and `--include-dir` are lists, built by repeating them.

[SPEC-CLI-39] `--OPTION-default VALUE` sets an option's default (a yes/no option takes `on`; a list is set from the form's repeats) and `--OPTION-default-clear` removes it, a list's whole. They change the settings file in use, or create one in `$PTASM_MACHINES` (an error if it isn't set), never the installed folder's; a value the option would refuse is an error. Such a run assembles nothing (a source is an error), prints the new settings as `--show-defaults` does, and exits; the file is removed when no default is left.

[SPEC-CLI-40] `--show-defaults` prints the settings file's path, the first 16 hex digits of its SHA-256 and each default, or that no folder has one.

[SPEC-CLI-41] A settings file that can't be used is a fatal problem at that file, naming the key: JSON that doesn't parse, a key written twice, an unknown key or option, a value of the wrong kind or one the option refuses, or a `"kind"` or `"schemaVersion"` SPEC-MF-94 refuses (a version-1 file, its `"format"`, among them).

## 2. Source language

### 2.1 Syntax variants

One grammar (`src/grammar/ptasm.g4`) has two entry points, chosen once per
file:

- [SPEC-SRC-1] **Intel** (default): `MNEMONIC dst, src1, src2, ...`; registers bare
  (`R3`), memory operands in brackets (`[R3 + 4]`).
- [SPEC-SRC-2] **AT&T** (`-s att`, or a `.s` file unless the machine file reads it otherwise, SPEC-MF-95): `mnemonic src, ..., dst`;
  registers `%R3`, immediates `$5`, memory `disp(%R3)`. Operands are
  reversed into Intel order before encoding, so one machine file serves both.

[SPEC-SRC-3] Everything except the instruction line (directives, labels, data,
comments) is shared by both variants.

### 2.2 Lines

[SPEC-SRC-4] Every line ends with a newline, except that the last may end at the end of
the file. [SPEC-SRC-5] A line is one of:

| Form | Example |
|---|---|
| empty, or a comment only | `; note` |
| instruction, optionally labelled | `loop: ADD R1, 1` |
| label alone | `start:` |
| labelled or unlabelled data directive (§4.2, `.SPACE`) | `msg: .ASCII "hi"` |
| other directive (no label) | `.ORG 0x100` |
| constant definition | `WIDTH .EQU 8`, `N .SET 1` |

[SPEC-SRC-6] Any line may be indented, a labelled one too (`  y: ADD R1, 1`): the `:`
is what marks a label.
[SPEC-SRC-7] A comment starts with `;`, `--` or `#` and runs to the end of the line.

### 2.3 Lexical rules

- [SPEC-SRC-8] **Case**: keywords, directive names, register names and mnemonics are
  case-insensitive (mnemonics are upper-cased before lookup).
- [SPEC-SRC-9] **Names**: `[_A-Za-z][_A-Za-z0-9.$]*`, or the same after a `.`
  (`.LBB0_2`, `.L.str.1`, as compilers write local labels). A line
  starting with a dotted name is a label when a `:` follows it, else a
  directive (§4.3). A `$` may be anywhere but first (`__global_pointer$`,
  RISC-V's linker symbol), in both syntaxes, so AT&T's `$a$b` is the
  address of `a$b`. GNU as's RISC-V names may also start with `$`;
  ptasm's can't, and the error says so (plan 0.3:E6.T2).
- [SPEC-SRC-10] **Registers**: `R` followed by decimal digits, `R0` to `R<regCount-1>`,
  on every CPU (§6.2); and the names in the machine file's register
  list (§6.2), case-insensitive (`RAX`, `rax`). `PC` names the program
  counter on every CPU, and a list entry with the `pc` role (AMD64's
  `RIP`) names it too. [SPEC-SRC-11] A register's name can't be a label, a constant
  (`.EQU`, `.SET`, `--defsym`) or a `.GLOBAL`/`.EXTERN` symbol, and a
  register isn't a value (`.QUAD RAX`, `.EQU RAX + 1`, `RAX + 2` as an
  operand are errors). [SPEC-SRC-12] A register in a space (`SR`, `mstatus`; §6.2) is
  the exception (plan 0.2:E1.A5): its name is the register only as a
  whole operand where the instruction has a form taking its space
  (§6.5); anywhere else it is a name like any other, so `time:` and
  `.set mie, 4` are allowed, as in GNU as and llvm-mc.
- [SPEC-SRC-13] **Numbers**: decimal (`42`) or hexadecimal with `0x` (`0x2A`); always
  non-negative magnitudes, parsed as unsigned 64-bit and stored as
  `int64_t` two's complement. A literal over 64 bits is an error.
- [SPEC-SRC-14] **Strings**: `"..."`, with GAS's escapes: `\n`, `\t`, `\r`, `\b`,
  `\f`, `\v`, `\a`, `\"`, `\\`, `\NNN` (octal, one to three digits;
  `\0` is NUL) and `\xHH`; any other escaped character is itself.

### 2.4 Symbols

- [SPEC-SRC-15] A **label** (`name:`) is an address in its section (§5). Defining the
  same name twice is an error.
- [SPEC-SRC-16] A **numbered label** (`1:`, as GNU as writes it, plan 0.2:E3.T1) may
  be defined any number of times: `1b` names the nearest `1:` at or
  before its line, `1f` the next one after it (`07:` is `7:`). A `1b`
  with none before is "'1b': no label 1 before it", a `1f` with none
  after "'1f': no label 1 after it". It is a local label, in ELF only
  when a relocation must name it (§8.4).
- [SPEC-SRC-17] A **constant** (`name .EQU expr`, or GAS's `.equ name, expr`) is a
  plain number. Redefining one is an error, except that a name GAS's comma
  form `.equ` defines more than once is a redefinable constant (below) from
  its first definition on, as GNU as and llvm-mc read it. A name a
  constant uses may be defined later, as GNU as and llvm-mc allow (plan
  0.2:E2.A2): it is worked out once its names are known, and one that
  depends on itself is an error.
  [SPEC-SRC-18] A constant naming labels (`.equ SIZE, end - start`) follows the layout,
  worked out again whenever relaxation moves them. [SPEC-SRC-19] `--defsym NAME=value` defines one from the
  command line (§1); defining that name again in the source, as any kind
  of name, is the error "'NAME' is already defined by --defsym".
- [SPEC-SRC-20] A **redefinable constant** (`name .SET expr`, GAS's `.set name, expr`, or GAS's `.equ name, expr` written more than once) may be set again; a use
  sees the value of the nearest `.SET` of that name above it in the
  file (a `.SET`'s own expression included: `N .SET N + 1`). [SPEC-SRC-21] A use
  before the first `.SET` is an error, and a name can't be both a
  `.SET` constant and a label or `.EQU` constant. [SPEC-SRC-22] It is not exported
  to ELF.
- [SPEC-SRC-23] An **external** (`.EXTERN name`) is defined in another object file;
  only `-f elf` can leave it for a linker (§8.4).
- [SPEC-SRC-24] **Case folding**: in Intel syntax, symbol names are case-insensitive
  (`Start` and `START` are one symbol); in AT&T syntax they are
  case-sensitive. ELF output always uses the spelling from the
  definition.
- [SPEC-SRC-25] **A name used but never defined** by an instruction or a data item
  is external, as GAS and llvm-mc make it: `-f
  elf` writes it as an undefined global symbol, for a linker; `bin`,
  `hex` and `srec`, which link the file into an image themselves, report
  "undefined symbol 'name'; only -f elf can leave it for a linker". An
  undefined `.L` name (a local label) is an error in every format, and
  so is any undefined name where a value is needed while reading
  (`.EQU`, `.SET`, `.ORG`, `.ALIGN`, `.SPACE`, `.size`).

## 3. Operands and expressions

### 3.1 Expressions

[SPEC-EXPR-1] An expression is GNU as's (plan 0.2:E2.A1), as GNU as and llvm-mc both
read it: numbers and names, parentheses, the unary `-` `+` `~` `!`, and
these operators, by level, highest first, each level left to right (not
C's order):

| Level | Operators |
|---|---|
| 1 | `*` `/` `%` `<<` `>>` |
| 2 | `\|` `&` `^` `!` (or not: `a \| ~b`) |
| 3 | `+` `-` `==` `!=` `<>` `<` `>` `<=` `>=` |
| 4 | `&&` `\|\|` |

[SPEC-EXPR-2] `.` is the address of the line it is on (`.size f, .-f`). So `2+3*4-1` is 13, `1+2<<3` 17 and `8|1&2` 0. [SPEC-EXPR-3] Values are 64 bits,
wrapping; `/` and `%` round toward zero; `>>` is a logical shift
(`-16>>2` is `0x3ffffffffffffffc`); a comparison is -1 when true, 0
when false; `&&`, `||` and the unary `!` give 1 or 0.

[SPEC-EXPR-4] **Terms and formulas.** An operand is still a sum of **terms**, each a
number or a name, added or subtracted: a minus covers what it is
written before, through parentheses (`-(a - b)` is `-a + b`). [SPEC-EXPR-5] Any other
part is a **formula**: a value computed with the operators, a
constant, worked out once its names are known, as a `.EQU` naming a
later name is (§2.4); `.equ N, M*2` and `addq $N*40, %rax` may come
before `M` and `N`. [SPEC-EXPR-6] A label may appear in a formula only in a
difference that cancels (`(end - start)*2`), which follows the layout
as relaxation moves the labels; anywhere else it must be a term of its
own (`msg + 2*3`, `(msg + 4)`), as GNU as and llvm-mc require. [SPEC-EXPR-7] A
register can't be in a formula. [SPEC-EXPR-8] Division by zero is an error, as in
llvm-mc (GNU as gives 1), and so is a shift by 64 or more, or less
than 0 (GNU as warns, and llvm-mc takes the count modulo 64).

[SPEC-EXPR-9] In an Intel address a term may be a formula above level 3, or any
formula in parentheses: `[rbp - 2*4]`, `[rbp + N*4]` (N not a register,
so not a scaled index), `[rbp + (1+2)*4]`. A `.EQU` name counts as a
number.

[SPEC-EXPR-10] **Address parts.** Wherever an operand's number may appear, it may be
one part of an address instead, written `PART(expr)`: `PART` is a name
with an optional `%` in front, kept as written but in lower case.
RISC-V writes `%hi(msg)` and `%lo(msg)`, OR1K `hi(msg)`, `ha(msg)` and
`lo(msg)`. A part is the whole number: `%lo(msg) + 4` is a syntax error
(write `%lo(msg + 4)`), and so is a part in a directive (`.LONG
%lo(msg)`). Which parts exist, and what each takes, is up to the
machine file's forms (§6.5) and fields (§6.3); a part a mnemonic has no
form for is the usual "no form" error. In Intel syntax: `LUI R10,
%hi(msg)`, `SW R11, [R10 + %lo(msg)]`. In AT&T: `$%hi(msg)`,
`%lo(msg)(%R10)`.

[SPEC-EXPR-11] Two parts may be a pair (plan 0.2:E3.T1): RISC-V's `%pcrel_lo` names
the label of the `auipc` holding the matching `%pcrel_hi`, not the
address itself -- `1: auipc a0, %pcrel_hi(msg)` then `addi a0, a0,
%pcrel_lo(1b)` or `lw a1, %pcrel_lo(1b)(a0)` -- as the machine file's
field `parts` says (§6.3).

[SPEC-EXPR-12] A part may instead be written after the symbol, `sym@PART` (plan
0.2:E2.T1, decision 6), kept as `@part` in lower case: `call
sink@PLT`, `movq x@GOTPCREL(%rip), %rax`, Intel `[rip +
x@GOTPCREL]`. A form takes it as `@plt(reloc)`; its ELF relocation type
is `elf.relocations`' `"pcrel32:@plt"` (no fallback to the plain type),
and it is always the linker's, even to a label in the same section, as
GNU as and llvm-mc write it.

### 3.2 Intel operand forms

[SPEC-EXPR-13] Each written operand's shape gives its addressing mode (§6.5), which
is what a machine file encodes by. `imm` below becomes `local` or `reloc`
when the expression is an address (§6.5).

| Operand | Mode | Internal `ArgType` |
|---|---|---|
| `R3`, `RBX` (a register) | `reg` | `reg` |
| `[R3]` | `[reg]` | `registerIndirect` |
| `expr` | `imm` | `immediate` |
| `[expr]` | `[imm]` | `direct` |
| `[R3 ± expr]` | `[reg + imm]` | `indexed` |
| `[[R3 ± expr]]` | `[[reg + imm]]` | `indexedIndirect` |
| [SPEC-EXPR-14] `[PC ± expr]`, `[RIP ± expr]` (the program counter) | `[pc + imm]` | `relative` (a constant is the displacement itself, `[RIP + 5]` as GNU as and llvm-mc read `5(%rip)`; a label is its distance from the PC) |
| `[[PC ± expr]]` | `[[pc + imm]]` | `relativeIndirect` |
| `expr(R3)`, `(R3)` | `[reg + imm]`, `(R3)` as `0(R3)` | `indexed` |
| `part(sym)(R3)` (`%lo(x)(a0)`, `lo(x)(r3)`) | `[reg + part(imm)]` | `indexed` |

[SPEC-EXPR-15] GNU as's base-and-displacement shape (plan 0.2:E2.T2), as RISC-V and
OR1K write it, is one of Intel syntax's for every CPU: `sw ra,
12(sp)` is `SW R1, [R2 + 12]`. Only a register inside the parentheses
makes it one: `lo(x)` stays OR1K's address part of `x`, and `(x)` the
value `x`.

[SPEC-EXPR-16] Inside brackets the terms may come in any order (`[4 + RBX]`,
`[msg + RIP]`), and each takes the sign before it (`[R2 - 4 + 8]` is
R2 + 4); which term is a register sets the mode. A second register is
an index, with a scale either side of it or none (`[rdi + rcx*4 + 8]`,
`[rdi + 4*rcx]`, `[rdi + rcx]`): the mode `[reg + reg * imm + imm]`, or
`[reg + reg * imm]` with no displacement, as AT&T's. A register can't
be subtracted; a third register, `[[reg]]` and `[[expr]]` are errors.

### 3.3 AT&T operand forms

[SPEC-EXPR-17] AT&T's operands, by shape:

| Operand | Mode |
|---|---|
| `%R3`, `%rbx` (a register) | `reg` |
| `(%R3)` | `[reg]` |
| [SPEC-EXPR-18] `*%R3` | `reg`: a jump's or call's target is the register's value, as GAS and llvm-mc read it (`*` before a memory operand keeps it memory) |
| `$expr` | `imm` |
| `expr` (bare) | `[imm]`; but `imm`, the target itself, where that is what a call or jump takes (below) |
| `disp(%R3)` | `[reg + imm]` |
| `disp(%PC)`, `disp(%rip)` (the program counter) | `[pc + imm]` |
| `disp(%Rb, %Ri, s)` | `[reg + reg * imm + imm]`: registers base then index, numbers displacement then scale `s` |
| `(%Rb, %Ri, s)`, `(%Rb, %Ri)` | `[reg + reg * imm]`: no displacement (the scale is then the operand's only number); no scale is 1 |

[SPEC-EXPR-19] A displacement may start with `-` (`-4(%R5)`, `-0x10(%R5)`); as in a bracketed Intel form, it applies to the expression's first term.

[SPEC-EXPR-20] As in GAS, a bare operand is a memory reference (`mov f, %eax` loads
from `f`) except as the target of a call or jump (`call f`, `je f`).
ptasm reads it as memory first; if the instruction has no such form,
and the bare number would fill a field marked `"target": "call"` or
`"jump"` (§6.3), it is the target instead.

### 3.4 Operand positions

After parsing, a line's operands are a list of `Operand`, each
carrying its ArgType, register number, expression and *position*.
[SPEC-EXPR-21] Positions count operands in Intel order: the first Intel operand is
`op1` in a machine file, the next `op2`, and so on. In AT&T source that is
reversed: the **last** written operand is `op1`, the one before it
`op2` (`mov 4(%R2), %R1` is `MOV R1, [R2 + 4]`: `op1` = `R1`). A
position is not a hardware direction. A scaled-index AT&T operand is
held as two `Operand` entries with the same position. [SPEC-EXPR-22] The
number of written operands is limited by the machine file's `maxOperands`
(§6.1).

## 4. Directives

### 4.1 Program structure

| Directive | Effect |
|---|---|
| [SPEC-DIR-1] `.ORG expr` | Start a new absolute section at address `expr` (§5): MASM's meaning, not GNU as's `.org`, which moves the location within the current section. Ignored for the address (but still starts a section) when `--org` is given. |
| [SPEC-DIR-2] `name .EQU expr` | Define a constant (§2.4). |
| [SPEC-DIR-3] `name .SET expr` | Define or redefine a constant (§2.4). |
| [SPEC-DIR-4] `.GLOBAL name` / `.GLOBL name` | Make a symbol visible to other object files (ELF `STB_GLOBAL`). |
| [SPEC-DIR-5] `.EXTERN name` | Declare a symbol defined elsewhere (§2.4). |
| [SPEC-DIR-6] `.ALIGN n` | Pad with zero bytes to a multiple of `n` (> 0), or of 2 to the power `n` where the machine file's `syntaxes.gas.align` is `power` (RISC-V's port), measured from the section's start in a named section, or absolutely in an absolute section. Records it as the section's alignment. |
| [SPEC-DIR-7] `.SECTION name` | Switch to the named section (§5); `name` may be dotted (`.rodata`). |
| [SPEC-DIR-8] `.TEXT`, `.DATA`, `.BSS` | Shorthand for `.SECTION .text` / `.data` / `.bss`. |

### 4.2 Data

| Directive | Emits |
|---|---|
| [SPEC-DIR-9] `.BYTE expr, ...` | One byte per item: a number from -128 to 255, or an expression with a label (a 1-byte slot, as for `.WORD`). |
| [SPEC-DIR-10] `.ASCII "text"` | The string's bytes. |
| [SPEC-DIR-11] `.ASCIZ "text"`, `.STRING "text"` | The string's bytes plus a terminating `0`. |
| [SPEC-DIR-12] `.WORD expr, ...` | 2 bytes per item, in `description.byteOrder`, or the machine file's `syntaxes.gas.word` (4 on RISC-V and OR1K, as their GNU as ports read `.word`; §6.5). |
| [SPEC-DIR-13] `.SHORT expr, ...` / `.HALF expr, ...` | 2 bytes per item. |
| [SPEC-DIR-14] `.LONG expr, ...` / `.INT expr, ...` | 4 bytes per item. |
| [SPEC-DIR-15] `.QUAD expr, ...` | 8 bytes per item. |
| [SPEC-DIR-16] `.dword expr, ...` | The machine file's `syntaxes.gas.dword` bits per item (64 on RISC-V, as its GNU as and llvm-mc read `.dword`; §6.5, plan 0.2:E3.A12). Without that key it is an unknown directive, as in x86's assemblers, where a dword is 4 bytes. |
| [SPEC-DIR-17] `.ADDR expr, ...` / `.dc.a expr, ...` | An address per item: `description.addressBits` rounded up to a power of two bytes (16 -> 2, 24 -> 4, 64 -> 8). |
| [SPEC-DIR-18] `.SPACE expr[, fill]` / `.ZERO expr` | `expr` (>= 0) zero bytes; reserved, not stored, in `.bss`. With `fill` (plan 0.2:E2.A9), that many bytes of its low byte, as GNU as and llvm-mc write it: `.space 2, 0x1ff` is `ff ff`, `.space 2, -200` is `38 38`, without GNU as's warning. The fill is a constant (a label is an error, as in llvm-mc) and is ignored in `.bss`, as both ignore it. |

[SPEC-DIR-19] `.WORD`/`.LONG`/`.QUAD`/`.ADDR` (and `.BYTE`, `.HALF`) items are expressions (§3.1): numbers,
constants, labels (forward references allowed) and `.EXTERN` symbols.
[SPEC-DIR-20] A value must fit its slot under the field rule (§6.3): the bits dropped
are all 0s, or for a negative value the kept top bit and all above it
are 1s (`.WORD 0xFFFF` and `.WORD 0 - 1` fit, `.WORD 0x12345` is an
error). [SPEC-DIR-21] A `.ADDR` value must also lie in `0 .. 2^addressBits - 1`. [SPEC-DIR-22] In
`-f elf`, an item holding a label becomes an `addr` relocation of the
slot's width (§8.4). [SPEC-DIR-23] Data directives may be labelled
(`buf: .SPACE 64`).

### 4.3 GAS's directives (compiler output)

What compilers write beyond the directives above (plan 0.2:E2.T1),
as GAS and llvm-mc read it. Arguments are separated by commas; one may
be a string, an `@type`, a `%register` or an expression. [SPEC-DIR-24] Any other
dotted directive is the error "unknown directive '.name'".

| Directive | Effect |
|---|---|
| [SPEC-DIR-25] `.section name, "flags", @type, entsize` | As `.SECTION` (§4.1), the name dotted, plain or quoted (`".note.GNU-stack"`), then optionally its ELF flags (`a` alloc, `w` write, `x` code, `M` merge, `S` strings; others are errors), its type (`@progbits`, `@nobits`, `@note`) and a mergeable section's entry size. A section given flags is kept even when empty, and its ELF type and flags are these, not the name's (§8.4). |
| [SPEC-DIR-26] `.p2align n[, fill[, max]]` | As `.ALIGN 2^n` (n from 0 to 62); with `fill`, padding of that byte rather than zeros; with `max`, no padding at all if it would take more than `max` bytes. `.balign n[, fill[, max]]` is the same with `n` itself. |
| [SPEC-DIR-27] `.type name, @function` | The symbol's ELF type: `@function`, `@object` or `@notype` (`%function` and `"function"` too). Without one, a label is `STT_NOTYPE`, as GNU as and llvm-mc write it. |
| [SPEC-DIR-28] `.size name, expr` | The symbol's ELF size, evaluated after layout, so it may subtract labels (`.Lfunc_end0 - main`). |
| [SPEC-DIR-29] `.local name, ...` | The names are local (with `.comm`, below). |
| [SPEC-DIR-48] `.weak name, ...` | The names are weak (an ELF `STB_WEAK` symbol), defined or not, even if nothing refers to one (as llvm-mc writes it). With `.globl`, in either order, the name is weak (as GNU as); with `.local`, either order, an error at the later line (as llvm-mc): "'NAME' can't be both .weak and .local". |
| [SPEC-DIR-30] `.comm name, size[, align]` | A common symbol of `size` bytes: a linker allocates it, unless the name is `.local`, when it is allocated here, in `.bss`, aligned, and is a local `STT_OBJECT` symbol of that size (as GNU as and llvm-mc type it). |
| [SPEC-DIR-31] a machine file's flag directive (`.nodelay` on OR1K) | Sets that flag in the ELF header's `e_flags` (`elf.flags`, §6.2, plan 0.2:E4.A11); takes nothing. |
| [SPEC-DIR-32] `.attribute tag, value` | A build attribute (plan 0.2:E2.T2): the tag by its name in the machine file's `elf.attributes` (§6.2) or its number, the value a number or a string. Written as GNU as writes them (§8.4). |
| [SPEC-DIR-33] `.option pic`, `.option nopic` | Position-independent code from this line on, or not (plan 0.2:E2.A5): what a pseudo-instruction's `isPic()` tests (§6.11), as RISC-V's GNU as and llvm-mc read it; GCC's `-fPIC` output starts with `.option pic`. |
| [SPEC-DIR-34] `.option norelax` | Accepted: ptasm asks for no linker relaxation anyway. Any other `.option` than these, `rvc`, `norvc`, `push` and `pop` is an error. |
| [SPEC-DIR-47] `.option push`, `.option pop` | `push` saves the state of `.option pic`/`nopic` (`--pic`'s, if the source hasn't set one) and of `.option rvc`/`norvc`; `pop` restores the last state saved, from the next line (plan 0.3:E7.A2), as GNU as and llvm-mc read them. A `pop` with nothing saved is the error ".option pop with no .option push", their words; a `push` never popped is not an error. |
| [SPEC-DIR-49] `.option norvc`, `.option rvc` | Where compressed forms are on (SPEC-MF-100, RV32I's model `c`), `norvc` writes each following instruction as its 32-bit form, and `rvc` compresses again, the default. A compressed instruction written as such stays compressed. `.option rvc` with no compressed forms is an error. |
| [SPEC-DIR-35] `.set name, . + 0` | GCC's anchors: a label at this point, as GNU as makes it, so it may be used before. |
| [SPEC-DIR-36] `.include "file"` | The file's lines, read in place after this one (plan 0.2:E2.A7), as GNU as and llvm-mc read them: the path as written, from the current directory, then in each `--include-dir` (§1) in order -- never from the including file's directory. An included file may include others; one that includes itself, or one not found, is an error at the `.include` line. Messages name the included file and its own line (§9.1), the listing shows its lines after the `.include`, and with `-g` the line table names it (§8.4). |
| [SPEC-DIR-37] `.file "name"` | An ELF `STT_FILE` symbol. DWARF's numbered `.file 1 "name"` and `.loc`, which GCC's and clang's `-g` write, aren't read yet: a line holding either is the error "GCC's -g line directives (.file N, .loc) aren't read". |
| [SPEC-DIR-38] `.ident "text"` | A line of the ELF `.comment` section, before ptasm's own (§8.4). |
| [SPEC-DIR-39] `.intel_syntax noprefix`, `.att_syntax` | Accepted in a file already read in that syntax; in the other, an error (the syntax is chosen before reading). |
| [SPEC-DIR-40] `.cfi_startproc`, `.cfi_endproc` | A function's unwind information (plan 0.2:E4.T3): a frame from here to `.cfi_endproc`, in the same section. The CIE comes from the machine file's `abi` (§6.10); one that can't give it is an error. |
| [SPEC-DIR-41] `.cfi_def_cfa reg, offset`, `.cfi_def_cfa_offset offset`, `.cfi_def_cfa_register reg` | The CFA from here on. The offset is 0 or more. |
| [SPEC-DIR-42] `.cfi_offset reg, offset` | `reg` is saved at CFA + `offset` (a multiple of the data alignment). |
| [SPEC-DIR-43] `.cfi_restore reg`, `.cfi_remember_state`, `.cfi_restore_state` | `reg`'s rule back to the CIE's; the rules saved and restored. |
| [SPEC-DIR-44] `.cfi_sections .eh_frame, .debug_frame` | Where the frames go: `.eh_frame` (the default, as GNU as and llvm-mc), `.debug_frame`, or both. |
| [SPEC-DIR-45] `.addrsig`, `.addrsig_sym name` | Accepted and ignored: they only feed a linker's identical-code folding. |

[SPEC-DIR-46] A `.cfi_*` register is a register's name (`%rbp`, `ra`, `R1`), its
DWARF number its entry's `dwarf` (§6.1), or a DWARF number written as
one (`.cfi_offset 9, -4`). A name with no DWARF number (`%eax` on
AMD64) is an error, as in GNU as. Each rule takes effect at the line
after it. Only the directives compilers write are read; another
`.cfi_*` (`.cfi_escape`, `.cfi_personality`, ...) is an error.

## 5. Sections and addresses

Assembled lines go into **sections**; every section becomes one ELF
section or address range in the output. A section is either *absolute*
(unnamed, or started by `.ORG`) or *named*.

- [SPEC-SEC-1] **Absolute sections** hold absolute addresses. The file starts in one
  unnamed section at the origin (0, or `--org`). Each `.ORG` starts a new
  absolute section at its address (reusing the current section if it is
  still empty -- no lines and no labels).
  [SPEC-SEC-2] Lines before any section directive are `.text`'s, as GNU as and
  llvm-mc read them: `.text` resumes that first section (unless a
  `.ORG` started it), which keeps its address at the origin, rather than
  starting a second one.
- [SPEC-SEC-3] **Named sections** (`.SECTION`, `.TEXT`, `.DATA`, `.BSS`) each have
  their own address counter starting at 0, as in GAS. Reopening a section
  resumes where it left off; there is one section per name. If the
  current section is empty when a section is opened, it becomes that one.
- [SPEC-SEC-4] **Layout**: once the whole file is parsed, named sections are placed
  in order of first appearance, starting after the highest address used
  by the absolute sections (or at the origin if there are none), each
  start rounded up to that section's alignment. Labels in a named section
  then hold their final addresses, so `-f bin`/`hex`/`srec` see real
  addresses while ELF output stays section-relative.
- [SPEC-SEC-5] **`.bss`** (or `.bss.<anything>`) holds only `.SPACE`, `.ALIGN` and
  zeros (`.quad 0`, as clang writes and GNU as and llvm-mc take: reserved
  space); any other bytes there are an error.
- [SPEC-SEC-6] **Alignment padding in code** (a section of instructions, or one
  `.section` gives the `x` flag): with no fill byte, NOPs, when the
  machine file lists them (`"nops"`, a NOP of each length from 1 byte):
  the longest that fits, repeatedly, as llvm-mc pads (plan 0.2:E2.A3).
  Elsewhere, or with a fill, the fill byte or zeros.
- [SPEC-SEC-7] **Naming of absolute sections** (for ELF and the listing): they are
  named by what they hold -- `.text`
  if any instruction, `.data` if only data, `.bss` if only reserved
  space. When there are several of a kind, or an explicit section
  already has the name, they are numbered in creation order: `ORG_0`,
  `ORG_1`, ..., `DATA_0`, ..., `BSS_0`, .... Empty sections are dropped.

## 6. The machine file format

[SPEC-MF-1] A machine file (a machine file, in `machines/`) is a JSON object describing
one CPU: what it is (`description`), its ELF settings (`elf`), and how
its instructions are encoded (fields, formats, modes, operand
sets, mode sets, instructions). `machines/machine_schema.json` is its JSON
Schema, checked against every file in `machines/` by the test suite; ptasm
itself checks everything the schema can't (every cross-reference, and
that every instruction form fills every bit of its layout exactly
once). Unknown keys are errors.

### 6.1 Top level

| Key | Meaning |
|---|---|
| [SPEC-MF-2] `$schema` | The schema an editor checks the file against (`./machine_schema.json`, or a URL). Optional; a string. |
| [SPEC-MF-94] `kind`, `schemaVersion` | What file this is, `"machine"`, and the schema version it is written in, `2` (plan 0.3:E18.T62; every format file has the two: `"system"`, `"board"`, `"devices"`, `"settings"`). Optional until 1.0. Checked before any other key, and a problem is fatal, with nothing else in the file reported: a version-1 file (a `"format"` key, or a key version 2 renamed: the system file's `"cpu"`, the board's `"processor"`), `written in machine file version 1; ptasm V reads "kind": "machine", "schemaVersion": 2` with the keys renamed and the `--tidy-*` option that rewrites it; another `"kind"`; a `"schemaVersion"` that isn't 2; and a later one, `written in machine file version N; ptasm V reads version 2 and earlier, so it needs a later ptasm`. Each file's own, like `$schema`: an included file's is checked at that file, and the merged file has neither. |
| [SPEC-MF-3] `cpuName` | Display name. Shown everywhere as `<cpuName> eMachine:<N>` (§6.2, `elf.eMachine`; 0 without an `elf` block). |
| [SPEC-MF-4] `maxOperands` | Most operands an instruction may be written with, 2-9. Optional, default 3. |
| [SPEC-MF-5] `description` | The CPU itself (§6.2). Required. |
| `elf` | What `-f elf` needs (§6.2). Optional. |
| [SPEC-MF-96] `spaces` | The register spaces, each by its name with its addresses' width: `"spaces": { "spr": { "bits": 16 } }` (plan 0.3:E1.T1). Required for every space a register's `space` or a form names: an undeclared one is an error, so a misspelt name can't make a new space. A name is a letter, then letters, digits and `_`; `bits` 1 to 64; a register's `index` must fit it. Declared in the file, not in a model. |
| `registers` | The register list: names for the registers (below §6.2). Optional. |
| `fields` | Named fields (§6.3). Required. |
| `formats` | Named instruction layouts (§6.4). |
| `modes` | Values an addressing mode contributes (§6.5). |
| `operandSets` | Named groups of modes (§6.5). |
| `modeSets` | Families of instructions that share encodings (§6.6). |
| `instructions` | The instructions, by mnemonic (§6.7). Required. |
| `semSets` | Shared semantics, by name (§6.9). Optional. |
| `helpers` | Operations the semantics can't express, declared (§6.9). Optional. |
| `abi` | The calling convention, for a compiler and a debugger (§6.10). Optional. |
| [SPEC-MF-98] `debug` | What debuggers need: `gdb`, GDB's target description, `{"feature": its name, "registers": [...], "architecture": GDB's name for the CPU}` (`architecture` optional: `"or1k"`, `"riscv:rv32"`, which a debugger takes the CPU by), the registers in GDB's order (plan 0.3:E18.T18). Each is a name, a register-list name, a general register (`R<n>`) or `pc`; or `{"name": GDB's name, "register": the one it reads}`, which may also be a register the system file knows (§6.12), checked when the system file is: OR1K's `{"name": "npc", "register": "PC"}`. A name not known, or listed twice, is an error. `ptsim` writes the target description from it. Optional. |
| `include` | The machine files this one builds on (below). Optional. |
| `replace` | Changes to what the included files give (below). Optional. |
| `models` | Named variants, each a container (below). Optional. |
| [SPEC-MF-6] `defaultModel` | The model applied: one of `models`, or the `cpuName` for the file's globals alone. Required with `models`. |

[SPEC-MF-7] **Building on other files.** A machine file may list, in `include`,
files it builds on: an instruction set and its extensions (RV32I, then
RV32IMC), or an architecture and its wider successor. Each path is
relative to the including file's folder. They are merged into one
file, which is then checked as a whole, as above:

- [SPEC-MF-8] **Order**: the included files first, in list order, then the file
  itself. A file included twice (two parts that both include a base) is
  read once; a file that includes itself, directly or not, is an error.
- [SPEC-MF-9] **Adding** is free: a key the includes don't have is added, and
  objects (`fields`, `instructions`, an instruction's forms) merge key by
  key, so a file adds instructions, fields or forms by naming them.
  Writing an inherited value again, unchanged, is allowed.
- [SPEC-MF-10] **Changing** an inherited value needs `replace`: an object shaped like
  the file, holding only the changes. A value inside it replaces the
  inherited one; `null` removes the inherited key (an instruction a
  superset lacks). A value written plainly that differs from the
  inherited one is an error that says so, and so is a value written
  both plainly and in `replace`, or a `replace` of something not
  inherited. A list or a single value (`addressBits`) changes only as a
  whole.
- [SPEC-MF-11] **Two includes** may give the same key: objects merge, the same value
  twice is fine, and different values are an error naming both files,
  unless this file sets it in `replace`.
- [SPEC-MF-12] **`cpuName` is inherited** like any other value, so a superset
  replaces it: `{ "include": ["RV32I.json"], "replace": { "cpuName": "RV32IM" }, ... }`.
- [SPEC-MF-13] **A fragment** is a file with no `cpuName` after its includes are
  merged: it is only ever included. `-m` rejects it, and
  `--list-machines` doesn't list it.
- [SPEC-MF-14] Each file's `$schema`, `kind` and `schemaVersion` are its own. A problem is reported at the file
  that wrote the value it is about (`lib/base.json: error: field
  'dst': ...`), or, for a check of the merged whole, at the file that
  defines the field, instruction or section it names.

```json
{
  "$schema": "./machine_schema.json",
  "include": ["RV32I.json"],
  "replace": { "cpuName": "RV32IM", "instructions": { "FENCE.I": null } },
  "instructions": { "MUL": { ... }, "DIV": { ... } }
}
```

[SPEC-MF-15] **Models.** Everything outside `models` is the file's *globals*, which
every model has. A model is a named container holding what a variant
adds or changes: `fields`, `formats`, `modes`, `operandSets`,
`modeSets` and `instructions`, its own `replace` (changing the
globals), and `base`, the models it builds on. Anything else, such as
`description` or `elf`, belongs to the file, so a model never changes
the CPU's width or ELF settings. The file may say which models imply
which `e_flags` flags (`elf.flags`' `model`, §6.2).

```json
"models": {
  "m":          { "instructions": { "MUL": { ... }, "DIV": { ... } } },
  "c":          { "formats": { "ci": { ... } }, "instructions": { "C.LI": { ... } } },
  "sifive-e31": { "base": ["m", "c"] }
},
"defaultModel": "sifive-e31"
```

- [SPEC-MF-16] **One model is applied**: `--model NAME` if given, else `defaultModel`,
  which every file with models names; either may be the `cpuName`, for
  the globals alone. Its bases
  come first, depth first, each once, then the model itself, by the
  rules for includes: it adds freely, changes a global only in its
  `replace`, and two bases that disagree are an error. A base that
  doesn't exist, or bases that loop, are errors.
- [SPEC-MF-17; inspection] **Extensions and chips are both models**: an extension (`m`, `c`)
  holds instructions; a chip (`sifive-e31`) names the extensions it
  has as its bases.
- [SPEC-MF-18] **Models are inherited and merged by name** like any other key: a file
  including another gets its globals and its models, and can add to an
  inherited model by naming it, change one in `replace`, or remove one
  with `null`.
- [SPEC-MF-19] A problem inside a model is reported as `model 'm': ...`, at the file
  that wrote it. `-I --origins` shows each instruction's file and model;
  `--dump-machine` shows the file with its model applied.

### 6.2 `description` and `elf`

```json
"description": { "regCount": 8, "addressBits": 64, "byteOrder": "little", "relOffset": "after" },
"elf": { "eMachine": 62, "elfClass": 64,
         "relocations": { "addr32": 10, "addr64": 1, "pcrel32": 2, "pcrel32:call": 4,
                          "pcrel32:jump": 4 } }
```

`description`:

| Key | Meaning |
|---|---|
| [SPEC-MF-20] `regCount` | Registers `R0` to `R<regCount-1>` exist; a higher register number is an error. Required (0 for a CPU with no `R#` registers). |
| [SPEC-MF-21] `regBits` | The general registers' width in bits, 1-64. Optional; a register-list entry without `bits` has this width. |
| [SPEC-MF-22] `addressBits` | Width of an address, 1-64. Required. Every byte must lie in `0 .. 2^addressBits - 1` (a zero-size line, e.g. a label, may be at `2^addressBits`), else an error on the first line in each section outside it. Also sets the listing's address width and `.ADDR`'s. |
| [SPEC-MF-23] `byteOrder` | `"little"` or `"big"`. Required. The order of bytes in `.WORD`/`.LONG`/`.QUAD` and in an instruction built from fields (§7.1), and of every field of an ELF object (§8.4). |
| [SPEC-MF-24] `relOffset` | Where a `pcrel` distance counts from: `"before"`, the instruction's own address (OpenRISC, RISC-V), or `"after"`, the next instruction's (x86, MIPS). Required when any field is `pcrel`; otherwise ignored. |
`elf`, optional; with it, `elfClass` and `relocations` are required:

| Key | Meaning |
|---|---|
| [SPEC-MF-25] `eMachine` | ELF `e_machine`. Optional, default 0 (`EM_NONE`). See the User's Guide for the choices an invented CPU has. |
| [SPEC-MF-26] `elfClass` | 32 or 64: `ELFCLASS32` or `ELFCLASS64` output. Required. |
| [SPEC-MF-27] `relocationFormat` | `"rela"` (default: `SHT_RELA`, addends in the entries, relocated fields zeroed) or `"rel"` (`SHT_REL`, each addend written into its relocated field, as i386 and 32-bit ARM use). Optional. |
| [SPEC-MF-28] `globalJumps` | A jump or branch (a field with `"target": "jump"`) to a `.GLOBAL` label in its own section: `"relocate"` (default), as GAS does for OR1K and RISC-V, or `"resolve"`, as GAS does for x86 (§8.4). Optional. |
| [SPEC-MF-29] `padSections` | Each section's size padded with zeros to its alignment, as OR1K's GNU as writes it (plan 0.2:E2.T2). Optional, default false. |
| [SPEC-MF-30] `defaultSections` | An empty `.text`, `.data` and `.bss` written where the source has none, as GNU as writes them (llvm-mc doesn't; for a source with no section at all, it writes an empty `.text`, and so does ptasm without this key, §8.4). Optional, default false; RV32I and OR1K, whose reference is GNU as, set it. |
| [SPEC-MF-31] `gotRelocations` | The relocation types through the GOT (plan 0.2:E2.A5): `[20]`, RISC-V's `R_RISCV_GOT_HI20`; AMD64's `[41, 42]`, `R_X86_64_GOTPCRELX` and `REX_GOTPCRELX`. A relocation of such a type is always written, even to a label in its own section, and against that symbol itself, even a local one, never its section's (§8.4), as GNU as and llvm-mc write them. Optional; OR1K's GNU as writes its GOT's against a local label's section, so OR1K lists none. |
| [SPEC-MF-32] `flags` | `e_flags` (plan 0.2:E4.A11): each flag by name, `{"value": 1, "directive": ".nodelay", "model": "c"}`, `directive` and `model` optional. The header's `e_flags` is the OR of every flag with neither, every flag whose directive the source writes, anywhere in it, once or more (OR1K's `"EF_OR1K_NODELAY": {"value": 1, "directive": ".nodelay"}`, as GNU as sets it), and every flag whose model is applied, as a base or as the model itself (§6.1; `"EF_RISCV_RVC": {"value": 1, "model": "c"}`). The directive takes nothing; a `model` the file doesn't have is an error. Optional; without it, `e_flags` is 0. |
| [SPEC-MF-33] `mappingSymbols` | `{"code": "$x", "suffixAttribute": "arch"}`: a local `STT_NOTYPE` symbol at each code section's first instruction, named `code` followed by the string of the `.attribute` named `suffixAttribute` if one was given (RISC-V's GNU as's `$xrv32i2p1`). Optional. |
| [SPEC-MF-34] `attributes` | GNU as's build attributes (`.attribute`, §4.3): `section` (RISC-V's `".riscv.attributes"`), `type` (its ELF type, `SHT_RISCV_ATTRIBUTES` 0x70000003), `vendor` (`"riscv"`) and `tags`, each tag's number by its name (`"arch": 5`, `"stack_align": 4`). Optional; without it `.attribute` is an error. |
| [SPEC-MF-35] `relocations` | ELF relocation type by field kind and width (§8.4), or `sequence:<name>` for a pseudo-instruction's whole expansion (§6.11): `addr` / `pcrel`, optionally with the width (`pcrel32`, tried before `pcrel`) and, for a field whose `target` is `call` or `jump`, `:call`/`:jump` (`pcrel32:call`, tried first); for a `signed` `addr` field, `:signed` (`addr32:signed`, with no fallback to `addr32`); or `add`/`sub` with a width (`add32`, `sub32`): a label difference in data as a pair (§8.4). Required. |

[SPEC-MF-36] `-f elf` needs the `elf` block; without it, it is an error.

[SPEC-MF-37] **The register list** (`registers`) gives the registers names; a CPU
without one is written with `R0`... only, as before. Each key is a
name: a letter, then letters, digits and `_`, case-insensitive. `R<n>`
always names general register n and `PC` the program counter, on every
CPU, so neither can be a list name except `PC` with `"role": "pc"`.
The value is the register's number (`"BX": 3`), or an object:

| Key | Meaning |
|---|---|
| [SPEC-MF-38] `number` | The general register, below `regCount`. Several names may share one. An entry named `R<n>` (any case) describes general register n itself, so its number is n: `"r0": {"number": 0, "const": 0}`. |
| [SPEC-MF-39] `bits` | Its width; `regBits` if not given. |
| [SPEC-MF-40] `role` | `pc`, `sp`, `link` or `flags`. A `pc` entry may have no number (AMD64's `RIP`). |
| [SPEC-MF-41] `const` | It reads as this value (RISC-V's `x0`). |
| [SPEC-MF-42] `space`, `index` | A register outside the general ones, in a declared space (`spaces`, §6.1), in place of `number`: `"SR": {"space": "spr", "index": 17}`. A form names the space to take one by name (§6.5); a register can't be named as a space is. |
| [SPEC-MF-43] `parent`, `lsb`, `writes` | A part of another register: which, where its lowest bit is in it, and what writing the part does to the rest, `merge` (kept: `AX`, `AL`, `AH`) or `zeroExtend` (cleared: AMD64's `EAX` in `RAX`). |
| [SPEC-MF-44] `alias` | Another name for the register it names, with all of that register's values, and no other keys: `"a0": {"alias": "x10"}`. |
| [SPEC-MF-45] `dwarf` | Its DWARF register number, as LLVM numbers it, for `.cfi_*` (§4.3). Default: its `number`, for a whole general register (`bits` absent or `regBits`, no `parent`, no `space`); none for a part of one or a register in a space. AMD64's are written: `rsp` is number 4 but DWARF 7. |
| [SPEC-MF-46] `flags` | A flags register's flags, each by its bit: `"SR": {"number": 2, "role": "flags", "flags": {"C": 0, "Z": 1, "N": 2, "V": 8}}`. Each bit is inside the register's width; a flag's name is no register's, and no other register's flag. Semantics use flags by name (§6.9). |

```json
"registers": {
  "EAX": 0, "ECX": 1,
  "AX": { "number": 0, "bits": 16, "parent": "EAX", "lsb": 0, "writes": "merge" },
  "AH": { "number": 4, "bits": 8,  "parent": "EAX", "lsb": 8, "writes": "merge" },
  "EIP": { "role": "pc", "bits": 32 }
}
```

[SPEC-MF-47] The list merges like any other keyed object (§6.1): a file building on
another adds registers, changes one in `replace`, or removes one with
`null`; a model may add registers, but not change them. `-I` shows
the list by family, the program counter first:
`Registers: PC(EIP), R0(AH, AL, AX, EAX), R1(ECX), ...`, wrapped at 80
columns; then each register space on lines of its own, by index in
hex: `Space csr: 0x001(fflags), 0x002(frm), ...`. `-I --origins` shows
where each register came from.

### 6.3 Fields

A field is a run of instruction bits and the rule (`build`) that fills
them.

| Key | Meaning |
|---|---|
| [SPEC-MF-48] `build` | `con`, `set`, or an operand kind: `reg`, `imm`, `addr`, `pcrel`, `scl`. |
| [SPEC-MF-99] `class` | A `reg` field's register class (plan 0.3:E20.T29): a name in the top-level `classes`, an object of name to a list of general registers (by any of their names, or `R<n>`); a model may add `classes`. Only a register of the class fits, else an error names the class and its registers; the field holds the low bits of the register's number, so no two of the class may share them. `--dump-forms` gives the field's `class`. |
| [SPEC-MF-100] `same`, `nonzero` | `same`, on an instruction with `operands` (as for `becomes`), `format`, `set` and `from`: an encoded form that means what another instruction does, written as `becomes` text (`"ADDI rd, rd, imm"`); a list's first entry gives the semantics. They are the base form's, each of its fields renamed to this form's field for that operand, or to the constant; `pc.next` uses this form's size. A memory operand is one of `operands` (`at:[reg + imm]`, or `at:[x2 + imm]` for one fixed register), used whole (`"LW rd, at"`); a register the form names is that constant. Brackets in `same` (`"JALR R0, [rs1 + 0]"`) match the base's memory form. `forms` adds further forms, each with its own `sem`, which `same` leaves alone (RISC-V's `c.nop 1`). An instruction matching one of a form's `same` entries is written as that form: the same mnemonic, a name used twice the same operand, a constant equal, each register in its class, each number fitting its field, no `nonzero` or `hint` field 0; an operation that commutes matches either way round, and of two forms the one with fewer fixed operands wins. A number is what is known on that line (a literal, an earlier `.equ`, a pseudo-instruction's `%hi` or `%lo` of one). As llvm-mc: GNU as compresses less, by spelling. A jump or branch is compressed only to a bare label of its section that it reaches; to anything else (a number, `label+2`, `.+4`, a global label, another file) it takes the 32-bit form. One written compressed takes the 32-bit form for a label it can't reach, and keeps a number. No instruction of a pseudo-instruction's sequence that one relocation covers (`call`, `tail`) is compressed. Code alignment then pads as llvm-mc does. This needs no linker relaxation. `hint`, on such a form or an override, lists the operand fields that, at 0, make it a HINT: it assembles when written and decodes; `--dump-forms` gives it. On an `imm` field, `"unsigned": true` takes no negative number (`"signed": false` means what leaving `signed` out does: either reading fits, §6.3; both `signed` and `unsigned` true is a load error), and `signedFrom`, on a signed one, is a width N: the operand is 0 to 2^N - 1 and must equal the field's value sign-extended to N bits (RISC-V's `c.lui`). `nonzero` lists `reg` and `imm` fields that must not be 0: a line giving 0 is an error; `--dump-forms` lists them, and `ptsim` refuses such a form for now. |
| [SPEC-MF-49] `bits` | Width, 1-64. |
| [SPEC-MF-50] `lsb` | The instruction bit holding the field's least significant bit (§7.1). |
| [SPEC-MF-51] `valueLsb` | The first bit of the value taken into the field. Optional, default 0. |
| [SPEC-MF-52] `pieces` | Instead of `bits`/`lsb`/`valueLsb`: a list of such pieces, all filled from one value (e.g. RISC-V's scattered branch offset). No value bit may be taken twice. |
| [SPEC-MF-53] `value` | `con` only: the constant. |
| [SPEC-MF-54] `signed` | An `imm` or `addr` field the CPU sign-extends (AMD64's REX.W `imm32`): `true` makes its value fit as two's complement only (`0x80000000` doesn't fit 32 bits), and an `addr` field's relocation `addr<W>:signed` (§8.4). Optional, default `false`. |
| [SPEC-MF-55] `target` | A `pcrel` field's operand: `"data"` (the default), `"call"` (a call's target) or `"jump"` (a jump's or branch's). Picks the relocation type; with `elf.globalJumps: "resolve"`, a `jump` to a `.GLOBAL` label in the same section is resolved rather than relocated (§8.4). The target is each form's: worked out from its semantics when it has them (§6.9), else the instruction's `target`, else the field's. A field `target` that a form's semantics contradict is an error: leave it off. |
| [SPEC-MF-56] `round` | An `imm`, `addr` or `pcrel` field taking a high address part whose low part the CPU sign-extends (RISC-V's `%hi` and `%pcrel_hi`, OR1K's `ha`): `true` adds half the unit of its lowest taken bit (`valueLsb`) first, `(x + 0x800) >> 12` for `"valueLsb": 12`. Optional, default `false`. |
| [SPEC-MF-57] `marker` | `true`: an `addr` field with a `relocation` and no bits (plan 0.2:E3.A11), so no `bits`, `lsb` or `pieces`. Its operand is only relocated, by the field's type at the instruction, as a marker relocation is: RISC-V's `%tprel_add(sym)`, `add a5, a5, tp, %tprel_add(x)`'s fourth operand. Optional. |
| [SPEC-MF-58] `distance` | `true`: a `pcrel` field whose constant operand is the distance itself, not a target address (plan 0.2:E2.A5): OR1K's `l.jal 8` jumps 8 bytes on, as its GNU as reads it (GCC's position-independent code finds its own address so). A label, or a constant `[pc + imm]`'s word, is read as without it. Optional, default `false` (RISC-V's GNU as reads `jal x0, 8` as the address 8). |
| [SPEC-MF-59] `relocation` | An `addr` or `pcrel` field's own ELF relocation type, an integer, for when the `elf.relocations` lookup by kind and width can't tell this field's layout from another's (RISC-V's `R_RISCV_LO12_I` and `LO12_S`). The relocation then covers the whole instruction (§8.4). Optional. |
| [SPEC-MF-60] `parts` | An `addr` or `pcrel` field's address parts that relocate by a type of their own (plan 0.2:E3.T1, E2.A5): `{"%pcrel_lo": {"relocation": 24, "pairedWith": ["%pcrel_hi", "%got_pcrel_hi"]}}`, OR1K's `{"plt": {"relocation": 15}}` on its jump field, AMD64's `{"@gotpcrel": {"relocation": 41}}` on `call`'s. With `pairedWith`, a part or a list of them, the part's operand is the label of an instruction in its section whose operand has one of those parts, else an error; the field takes that instruction's distance when it was resolved, else 0 and a relocation of this type against the label itself, addend 0 (§8.4). Optional. |

| `build` | Filled by |
|---|---|
| `con` | its own `value`, always. |
| `set` | a value the instruction (or its mode set) supplies with `"set"`. |
| `reg` | an operand's register number. |
| `imm` | an operand's number, as is: a constant. |
| `addr` | an operand's number that is an address: written as is; in ELF, an absolute relocation. |
| `pcrel` | an operand's number minus the PC: the instruction's own address, or the next instruction's (`description.relOffset`, §6.2); in ELF, a PC-relative relocation when the operand is `reloc` (§6.5), or a `.GLOBAL` label, unless a `jump` with `elf.globalJumps: "resolve"` (§8.4). |
| [SPEC-MF-61] `scl` | log2 of an operand's number, which must be 1, 2, 4 or 8 (x86 SIB scale). |

[SPEC-MF-62] Every value -- `value`, `set` values, operand numbers -- may be written
`"0b0101"`, `"0x10"` or as a non-negative integer, and must fit its
field: the bits a field drops must be all 0s, or (for a negative
operand number) the kept top bit and every bit above it all 1s.
Anything else is an error, never a silent cut. [SPEC-MF-63] A `pcrel` distance is
always signed: an 8-bit field holds -128 .. 127, never 128 .. 255.

[SPEC-MF-64] An address part (§3.1) is the exception, since dropping the other
part's bits is the point: the field takes its bits with the normal
options (`%hi` is `"bits": 20, "valueLsb": 12`, `"round": true`; `%lo`
is `"bits": 12, "signed": true`, or the same in `pieces`), and the
check is that the whole address fits `description.addressBits` (as signed
or unsigned) instead -- `%hi(0x100000000) isn't a 32-bit address`.

[SPEC-MF-65] **An optional byte** (plan 0.2:E1.T2). A `con` field within one byte
may be `"optional": true` (x86's REX, `0100` in its top four bits). A
form with one is written without that byte, the bits after it moved
down, when every other bit of the byte would be 0 -- unless a register
operand's list entry `"requires"` that field (`"sil": {"number": 6,
"bits": 8, "requires": "rex"}`). Only constants, `set` values and
register numbers may lie in that byte, so the choice is made in pass 1
and an instruction's size never changes later. A register field's
pieces may put a bit there (REX.B, the fourth bit of a ModRM register).

### 6.4 Formats

A format is a whole instruction layout, as an ISA manual draws one:

```json
"formats": {
  "two": { "size": 2, "fields": ["opcode", "mode", "dir", "src", "dst"] },
  "one": { "size": 2, "fields": ["opcode", "mode", "dst"], "zeros": ["6-5"], "ignored": ["4-3"] }
}
```

[SPEC-MF-66] `size` is in bytes; `zeros` and `ignored` list reserved bit ranges,
high-low, that nothing may fill. Every bit of the format belongs to
exactly one field (piece) or reserved range -- no gaps, no overlaps.

[SPEC-MF-97] Both kinds of reserved bit are written as 0; they differ for a
decoder, as the CPU's manual (its machine-code table) says. A `zeros` bit
must be 0: an encoding with it set is another instruction, or none (QEMU's
decodetree `0`, TableGen's `Inst{n} = 0`). An `ignored` bit doesn't matter:
any value decodes the same (decodetree `-`, TableGen `?`). `unused`, the
older key, is read as `zeros`.

### 6.5 Operand modes, `modes` and `operandSets`

[SPEC-MF-67] Each operand of a source line has a *mode*, written the way the
operand looks, and a line's *form* is its operands' modes joined by
`", "` in position order (§3.4): `""` (no operands), `"reg"`,
`"reg, [reg + imm]"`. The words are `reg`, `pc`, and one of three for a
number:

| Word | The number is |
|---|---|
| `imm` | a constant: numbers, `.EQU`/`.SET` names, label differences that cancel (`end - start`) |
| `local` | an address in the line's own section |
| `reloc` | an address in another section, or an `.EXTERN` |

[SPEC-MF-68] The modes (§3.2, §3.3): `reg`, `[reg]`, `imm`, `[imm]`, `[reg + imm]`,
`[[reg + imm]]`, `[pc + imm]`, `[[pc + imm]]` and the scaled index
`[reg + reg * imm + imm]` (registers: base, index; numbers:
displacement, then scale), each with `local`/`reloc` in place of the
displacement's `imm` when it is an address. [SPEC-MF-69] A number word may be
wrapped in an address part (§3.1): `"reg, %hi(local)"`,
`"reg, [reg + %lo(reloc)]"`, `"reg, ha(imm)"`; that form takes only
that part, and a plain number takes only forms without one. [SPEC-MF-70] A key may list
alternatives with `|`, expanded when the file loads:
`"reg, imm|local|reloc"` is three forms with one encoding. A list may
mix plain words and parts (plan 0.2:E2.A5): `"target:imm|local|reloc|@plt(local|reloc)"`
is five, RISC-V's `call` with or without `@plt`; a part in a part is a
syntax error. [SPEC-MF-71] A `local` operand with no `local` form uses the `reloc` one.

[SPEC-MF-72] **Widths** (plan 0.2:E1.T2). A word may carry a width in bits: `reg32`
is a 32-bit register, `imm8` a constant that fits 8 bits as the field it
fills reads it (signed if the field is: `-128 .. 127`), and a memory
operand the width of what it addresses after its brackets:
`"[reg + imm8]:32, imm8"`. A plain word or bracket takes any width, so
a machine file without widths is read as before. A register's width is
its list entry's `bits` (else `description.regBits`); a memory
operand's comes from Intel's `dword ptr`, an AT&T alias's `memory`, the
AT&T suffix, or else the line's register operands when they agree
(`syntaxes`, below). A number is sized only when pass 1 knows it as a
constant (a number, an `.EQU` or `.SET` defined before); a label never
is. [SPEC-MF-73] When a machine file names any width, a line's form is matched
against the instruction's forms: an exact word class before the `local`
-> `reloc` fallback, then the smallest encoding, then the form naming
the most widths -- as GNU as and llvm-mc choose (`addq $8, %rcx` takes
`reg64, imm8`, 4 bytes; `addq $1000, %rcx` `reg64, imm`, 7).

[SPEC-MF-74] Patterns are read with `src/grammar/ptasmMachine.g4`, which skips
spaces: `"reg,imm"` and `"reg, imm"` are one form. ptasm uses each
pattern in its standard spelling (`", "` between operands, `" + "` and
`" * "` inside brackets, nothing around `|` or inside an address part's
parentheses) and warns when the file writes one otherwise (`'reg,imm' is
spelled untidily; read as 'reg, imm' (ptasm --tidy-machine prints the
file tidied)`); it never rewrites the file. [SPEC-MF-75] A
pattern that doesn't parse is an error giving the column.

[SPEC-MF-76] **A named register** (plan 0.2:E1.A2). Where a register word goes, a
pattern may name one register: `"reg64, cl"`, `"rax, imm"`,
`"[rsp|r12 + imm8]:32, imm8"` (a name in the register list, or `R<n>`;
any other word is an error when the file loads). It matches only that
register, by number and width. A form naming the line's register beats
every general form for it, whatever their sizes, and among the named
forms the smallest wins; so an accumulator's short form is listed with
its general encoding by name too (`"rax, imm8"`), and `addq $8, %rax`
keeps the 4-byte form. [SPEC-MF-77] A form may instead be `{"error": "message"}`:
taken only when no real form fits, it reports `MNEMONIC: message` at the
line -- a register that can't be used there, rather than one encoded
wrongly.

[SPEC-MF-78] **A value word** (plan 0.2:E1.T2): `imm=N` takes the constant N only
(`"reg32, imm=1"`, x86's shift by 1); it is ranked as a named register
is, beating the general forms, and needn't be encoded.

[SPEC-MF-79] **A register space** (plan 0.2:E1.A5). A space's name (§6.2's `space`)
is a number word written as the name of a register in that space, its
number the register's `index`: OR1K's `l.mfspr` takes `"reg, reg,
imm|spr"`, a number or an SPR's name (`l.mfspr r3, r0, SR` is SPR 17);
RV32I's `CSRRS` `"reg, imm|csr, reg"`. The word stands alone in its
operand (no brackets, address part or width), takes only such a name
(a number needs `imm`), and is a number to `from` (`op2.num1`) and the
semantics. In the source, a name is that register only where the
instruction, or the pseudo-instruction, has such a form at its position;
there it wins over a label or constant of the same name, as a CSR's
does in GNU as and llvm-mc.

**`syntaxes`** gives each source syntax's width words and the source
files it reads, and GNU as's directives whose meaning is the target's:

```json
"syntaxes": {
  "att": { "suffixes": { "b": 8, "w": 16, "l": 32, "q": 64 },
           "aliases": { "cqto": "CQO", "movslq": { "as": "MOVSXD", "memory": 32 } } },
  "intel": { "widths": { "byte": 8, "word": 16, "dword": 32, "qword": 64 } },
  "gas": { "word": 32, "align": "power", "dword": 64 }
}
```

[SPEC-MF-95] `att.extensions` and `intel.extensions` list the source files
read in that syntax when neither `-s` nor the settings file gives one
(SPEC-CLI-8; plan 0.3:E7.A4): each a file extension without the dot,
case-sensitive (`s` isn't `S`, as GCC tells them apart). An extension
listed under both syntaxes, or written with a dot or a path separator,
is an error. An extension a machine file doesn't list keeps the rule
without one: `.s` is AT&T, anything else Intel. RISC-V's and OR1K's give
`"intel": { "extensions": ["s", "asm"] }`, since their GNU as syntax is
what ptasm reads as Intel.

[SPEC-MF-80] `gas.word` is `.WORD`'s width in bits (16, the default, 32 or 64);
`gas.align` is `bytes` (the default) or `power`, `.ALIGN`'s argument
(plan 0.2:E2.T2). RISC-V's GNU as reads `.word` as 4 bytes and `.align
2` as 4 bytes; OR1K's `.word` as 4 bytes and `.align 4` as 4 bytes.
They are the same directives as ptasm's own `.WORD` and `.ALIGN`.
`gas.dword` is `.dword`'s width in bits (16, 32 or 64; plan
0.2:E3.A12): RISC-V's 64. Without it `.dword` is an unknown directive,
as in x86's GNU as and llvm-mc.

[SPEC-MF-81] An AT&T mnemonic is looked up as written, then as an alias, then with a
suffix taken off (`movl` is `MOV` at 32 bits), whose width must be one
of the register operands' if the line has any (`addl $1, %rax` is an
error; `shlq %cl, %rax` isn't). Intel writes a memory operand's width
before it, `dword ptr [rbp - 4]` (`ptr` is a keyword); a word the table
doesn't have is an error.

[SPEC-MF-82] `modes` gives the `set` values a mode contributes (e.g. its mode
bits): `"[reg]": { "mode": 1 }`. `operandSets` names groups of modes,
which may include other sets: `"mem": ["[reg]", "[imm]", ...]`,
`"any": ["reg", "imm", "mem"]`.

### 6.6 `modeSets`

A mode set is a family of instructions that share their encodings:

```json
"reg_any": {
  "formats": { "reg": "two", "[reg]": "two", "default": "two_imm" },
  "set": { "dir": 0 },
  "op1": { "reg1": "dst", "num1": "imm16" },
  "op2": { "reg1": "src", "num1": "imm16" },
  "patterns": {
    "reg, any": { "modeFrom": "op2", "set": { "dir": 0 } },
    "mem, reg": { "modeFrom": "op1", "set": { "dir": 1 },
                  "formats": { "default": "two_abs_dst" } } } }
```

- [SPEC-MF-83] `opN` maps operand N's parts to fields: `reg1`, `reg2` (registers, in
  order) and `num1`, `num2` (numbers; for a scaled index `num1` is the
  displacement, `num2` the scale). A part fills its field only when the
  operand's mode has it.
- [SPEC-MF-84] `patterns` are the forms the family accepts, each a sequence of
  operand sets or modes; a pattern stands for every combination and is
  tested, not expanded, when a line is matched. Two patterns producing
  the same form are an error.
- [SPEC-MF-85] `modeFrom` names the operand whose mode supplies the `modes` values
  and picks the format from `formats` (by that mode, else `"default"`);
  a pattern's `formats` and `set` override the family's.
- [SPEC-MF-86] `sem`, `semArgs` (§6.9) and `delaySlot` (§6.10) given here apply to
  every instruction of the family that doesn't give its own.
- [SPEC-MF-87] A mode with no register or number for a field picks a format that
  claims those bits reserved (`zeros`).

### 6.7 `instructions`

```json
"PUSH": { "modeSet": "any", "set": { "opcode": "0b010000" } },
"POP":  { "modeSet": "any", "set": { "opcode": "0b010001" }, "remove": ["imm"] },
"BZ":   { "modeSet": "target", "set": { "opcode": "0b111000" }, "only": ["[reg]", "[pc + imm]"] }
```

| Key | Meaning |
|---|---|
| `modeSet` | The family whose patterns and encodings the instruction takes. |
| [SPEC-MF-88] `set` | Values for `set` fields (its opcode, ...); they win over the family's and the modes'. |
| [SPEC-MF-89] `only` / `remove` | Patterns limiting its forms; an entry that matches none of the family's forms is an error. |
| [SPEC-MF-90] `forms` | Explicit encodings by form, which win over the family's: `format` (or an inline `size`/`fields`/`zeros`/`ignored`), `set`, `from` (field -> operand part, `"op2.num1"`), or `bytes` (a fixed byte sequence, `"0x0F 0x05"`); and the form's own `sem`/`semArgs` (§6.9). |
| `sem`, `semArgs` | What the instruction does, and the text of its `{placeholders}` (§6.9). A mode set may also give a `sem`, a template its instructions fill. |
| `delaySlot` | How many instructions after it run before its jump takes effect (§6.10). |
| `operands`, `becomes` | A pseudo-instruction: its operands, each named, and the real instructions it is assembled as (§6.11). |

[SPEC-MF-91] Mnemonics are case-insensitive. When the file loads, every
instruction form is built and checked: each field of its format is
filled exactly once (its constant, a `set` value or an operand part);
every register and number the form's operands have lands in a field;
every value fits. [SPEC-MF-92; inspection] `scripts/migrate-cpu-json.py` converts a machine file
written in the old `rules` format (each rule becomes an explicit form).

### 6.8 Problems

[SPEC-MF-93] Every problem found while loading a machine file is reported with the key,
field, format, mode set or instruction (and form) it belongs to. It is
an error unless `-w` is given, in which case assembly continues. An
unreadable file or invalid JSON is always an error.

### 6.9 Semantics

[SPEC-SEM-1] What an instruction does, in micro-ops: optional, for the writers
(an emulator, a compiler) and the semantics tester; the assembler
doesn't use it, and a machine file without semantics loads as before.

```json
"semSets": { "alu": "set(rd, {op}(rs1, rs2))" },
"modeSets": { "branch": { ..., "sem": "if(setcc(rs1, rs2, {cc}), set(PC, b_off))" } },
"instructions": {
  "ADD": { "modeSet": "r", "set": {...}, "sem": "alu", "semArgs": { "op": "add" } },
  "BEQ": { "modeSet": "branch", "set": {...}, "semArgs": { "cc": "eq" } },
  "LW":  { "modeSet": "load", "set": {...}, "sem": "set(rd, load.s32(add(rs1, i_imm)))" },
  "JAL": { "forms": {...}, "sem": "set(rd, pc.next); set(PC, j_off)" },
  "LUI": { "forms": { "reg, imm": { ..., "sem": "set(rd, shl(u_imm, 12))" },
                      "reg, %hi(imm|local|reloc)": { ..., "sem": "set(rd, u_hi)" } } }
}
```

[SPEC-SEM-2] **Where it comes from.** A form's semantics are its own `sem`, else
its instruction's, else its mode set's. A `sem` is a string, or the
name of a `semSets` entry. Its `{placeholders}` are filled from
`semArgs`, merged from the mode set, the instruction and the form (the
more specific winning); every placeholder must be filled, and every
`semArgs` entry at or below the `sem`'s level must fill one.

[SPEC-SEM-3] **Notation.** Statements separated by `;`, each a call; an empty
string does nothing.

| Statement | Meaning |
|---|---|
| `set(X, v)` | Write `v` to `X`: a register field of the form, a register, a flag, a temporary, `PC`, or `reg(space, a)`. |
| `if(c, s, ...)` | Run the statements when `c` is 1. Only side effects: a write to `PC` or `reg(...)`, a store, a trap, a helper; a conditional data write is `set(X, select(c, a, X))`. |
| `store.N(a, v)` | Store `v`'s low N bits (8, 16, 32 or 64) at address `a`. |
| `fence()`, `halt()` | A memory barrier; stop. |
| `trap(name)`, `trap(name, code)` | Raise the named trap (`syscall`, `breakpoint`, `illegal`, `divide`, ...). |
| `helper(name, args...)` | Call a declared helper (below). |

| Value | Meaning |
|---|---|
| a field name (`rd`, `i_imm`, `b_off`) | The form's operand: a register's value, or the number **as the assembler writes it**: a pc-relative field is the target address, not the encoded distance. |
| a register-list name, `R<n>`, a flag | That register or flag (case-insensitive). |
| `reg(space, a)` | The register at address `a` of a declared space (SPEC-SEM-28). |
| `number(f)` | The number of the register a register field `f` encodes, not its value (SPEC-SEM-29). |
| `PC`, `pc.next` | This instruction's address; the address after it and its delay slot. |
| `$n`, `ea(n)` | Operand n's value, and its address when it is in memory, whatever its addressing mode (below). |
| [SPEC-SEM-5] `t0`, `t1`, ... | Temporaries, local to the instruction; set before they are read. A name that is also a register's (RISC-V's `t0`-`t6`) is an error (plan 0.2:E2.T2): use another number. |
| `5`, `-1`, `0x7F` | Numbers. |

[SPEC-SEM-4] Operations. "Defined when" is the condition under which
the result is defined; outside it, a program's behaviour is the CPU's,
and a semantics must test the condition first (as RISC-V's division by
zero does with `select`). **(ours)** marks an operation ptasm adds to
the operations LLVM and QEMU's TCG share.

| Operation | Meaning | Defined when |
|---|---|---|
| `add sub mul(a, b)` | Wrapping arithmetic. | always |
| `neg(a)` **(ours)** | `0 - a`. | always |
| `mulhs mulhu(a, b)`, `mulhsu(a, b)` **(ours)** | The high half of the product: signed, unsigned, signed by unsigned. | always |
| `sdiv srem(a, b)` | Signed quotient (toward zero) and remainder. | `b` not 0, and not the most negative value divided by -1 |
| `udiv urem(a, b)` | Unsigned quotient and remainder. | `b` not 0 |
| `smin smax umin umax(a, b)`, `abs(a)` | Minimum, maximum, absolute value. | always |
| `and or xor(a, b)` | Bitwise. | always |
| `not(a)`, `andn orn xnor(a, b)` **(ours)** | `xor(a, -1)`; `a AND NOT b`, `a OR NOT b`, `NOT (a XOR b)`. | always |
| `shl srl sra rotl rotr(a, n)` | Shift left, logical and arithmetic right; rotate. | `n` below the width |
| `fshl fshr(a, b, n)` | Funnel shift: the pair `a:b` shifted, one half kept. | `n` below the width |
| `setcc(a, b, cc)` | 1 if the comparison holds, else 0; `cc` one of `eq ne lt le gt ge ult ule ugt uge`. | always |
| `select(c, a, b)` | `a` if `c` is 1, else `b`. | `c` 0 or 1 |
| `sext.N zext.N(a)`, `trunc.N(a)` | Sign- or zero-extend from the low N bits; keep the low N bits. The width is required. | always |
| `extract(a, lsb, bits)`, `deposit(a, v, lsb, bits)` **(ours)** | A bit field's value; `a` with the field replaced by `v`. | the field inside the value |
| `ctlz cttz(a)`, `ctpop(a)` | Leading and trailing zeros (the width when `a` is 0); bits set. | always |
| `bswap(a)`, `bitreverse(a)` | Bytes reversed; bits reversed. | `bswap`: a width of whole bytes |
| `load.uN load.sN(a)` | The N-bit value at address `a`, zero- or sign-extended; N one of 8, 16, 32, 64. | `a` an address |
| `uaddo saddo(a, b)` | Unsigned and signed overflow of `a + b`: 0 or 1. | always |
| `usubo(a, b)`, `ssubo(a, b)` | The borrow of `a - b`; its signed overflow. | always |
| `ncarry.sub(a, b)` **(ours)** | NOT the borrow (ARM's and MSP430's carry after a subtraction). | always |
| `uaddo_carry saddo_carry usubo_carry ssubo_carry(a, b, cin)` | The same, with a carry or borrow in. | `cin` 0 or 1 |
| `umulo smulo(a, b)` | Unsigned and signed overflow of `a * b`. | always |
| `zero(a)`, `sign(a)` | 1 if `a` is 0; 1 if its top bit is set. | always |
| `parity(a)`, `halfcarry.add halfcarry.sub(a, b)` **(ours)** | x86's PF (even parity of the low byte); the carry out of bit 3 (x86's AF, Z80's and AVR's H). | always |

[SPEC-SEM-6] Any operation may give a width as a suffix, `rotr.17(x, n)`; values
are otherwise the register width.

[SPEC-SEM-7] **Reads see the state before the instruction**: every value is computed
from the registers and memory as they were when it started, so the order
of the writes doesn't matter, and a carry in reads the old carry.
Temporaries are the exception: a temporary is read after it is set.
An exception's condition is a read like any other: "overflow, then
trap" recomputes the overflow, `if(and(OVE, saddo(rA, rB)),
trap(range))`, rather than reading the `OV` the instruction sets.

[SPEC-SEM-8] **What is worked out.** From each form's semantics, ptasm works out
the facts the writers need, and shows them with `-I --semantics` and
`--dump-forms`:

| Fact | Worked out from |
|---|---|
| `uses`, `defs` | The registers and flags it reads and writes, other than its operand fields and `PC`, and a helper's declared ones. |
| `roles` | Each operand field's: a register field written (`dst`), read (`src`) or both (`srcdst`); a number field that becomes `PC` (`target`), is inside a load's or store's address (`address`), or otherwise a `value`. |
| `flow` | `call` if it writes `PC` and gives a register the return address (`pc.next` or `PC`); else `branch` if the write to `PC` is under `if`; `return` if `PC` comes from the `abi` link register; `jump` for another write to `PC`; `trap` for a trap with no write to `PC`; `eret`, written, for a return from an exception (SPEC-SEM-32). `indirect` when the target comes from a register; `link`, the field or register given the return address. A call through a link field (RV32I's `JAL rd`) is a jump when the field is the zero register, and a jump to the link register a return (OR1K's `l.jr r9`): writers decide those per use. |
| `loads`, `stores` | Each `load.*` and `store.*`, with its width and extension. |
| `sideEffects` | A trap, `halt`, `fence`, a helper declared with side effects, or a write to a register in a space or a hidden one, or to its field (`SR` or `mstatus.MIE`, not just a flag). |
| `commutes` | Two register fields only read that may swap with every result the same (the operations `add`, `and`, `or`, `xor`, the carries ... being symmetric). |
| `move` | `reg` or `imm`: the semantics are one copy into a register field. |
| `target` | A pcrel field that becomes `PC`: `call` for a call, else `jump`. |

[SPEC-SEM-9] An instruction may write `target`, `commutes` (two fields, or `false`),
`sideEffects` or `flow`: plainly, the value must agree with what is worked
out (`flow`'s `eret` refining a `jump`); inside `replace`, it wins, as an override of the worked-out fact:

```json
"replace": { "instructions": { "ADD": { "commutes": false } } }
```

Such a `replace` may name a fact no file wrote. Without semantics,
the plain value is the fact (RV32I's pseudo-instruction `J` has
`"target": "jump"`).

[SPEC-SEM-10] **Helpers**: an operation the vocabulary can't express (a block move,
waiting for an interrupt) is a helper, written by hand in each writer and
declared once with what it reads and writes:

```json
"helpers": { "wfi": { "uses": [], "defs": [], "sideEffects": true } }
```

[SPEC-SEM-28] **A register by its address** (plan 0.3:E1.T1): `reg(space, a)` is
the register at address `a` of the space `space` (§6.1's `spaces`), a
value and `set`'s destination, so an instruction whose register is
computed when it runs needs no helper: OR1K's `l.mfspr` is `set(rD,
reg(spr, or(rA, k16_plain)))`, `l.mtspr` `set(reg(spr, or(rA, mtspr_k)),
rB)`. Its first argument names a declared space; a constant address
must fit the space's `bits`, and a computed one is cut to them, as the
hardware decodes it. A write to one is a side effect (§6.9's facts). Two
register.

[SPEC-SEM-29] **A register field's number** (plan 0.3:E1.T1): `number(f)` is the
number of the register the field `f` encodes, for an instruction whose
meaning depends on which register it names, not on its value: RISC-V's
`csrrs` writes its CSR only when `rs1` isn't x0, so it is `set(rd,
reg(csr, csr)); if(setcc(number(rs1), 0, ne), set(reg(csr, csr),
or(reg(csr, csr), rs1)))`, and `csrrw` reads it only when `rd` isn't,
`set(rd, select(setcc(number(rd), 0, ne), reg(csr, csr), rd))` (only the
chosen arm of `select` is read). `f` is a register field of the form; naming its
number doesn't read the register.

[SPEC-SEM-31] **Hidden registers, fields and `privileged`** (plan 0.3:E1.T1):
a register with `"hidden": true` (and no `number`, `space` or `role`) is
state with no assembler name and no address, such as RISC-V's current
privilege mode, `priv`: only the semantics and the system file reach it;
writing it is a side effect. `R.F` names field `F` of the named register
`R` (`set(mstatus.MIE, mstatus.MPIE)`); ptasm checks `R`, and
`--check-system` checks that the system file gives `F` (§6.12). A write
to a field reads its register too, keeping its other bits. On a mode
set, instruction or form, `"privileged"` names the lowest mode (of the
system file's `privilege.modes`) that may run it, or is `true` for the
highest; below it, the instruction raises `privilege.violation`.
`--dump-forms` gives it on each form, and `"hidden"` on each register.

[SPEC-SEM-32] **`eret`** (plan 0.3:E1.T2): a return from an exception
reads as a jump through a register (`set(PC, mepc)`), as `jr` does, so an
instruction says it plainly with `"flow": "eret"`, accepted where `jump`
is worked out and an error elsewhere. A writer reads it: a debugger
doesn't step into it as a call or return, QEMU ends its block there.
OR1K's `l.rfe` and RV32I's `MRET` and `SRET` are. `if(...)` may guard a
write to a register in a space, a hidden register, or a field of either,
each a side effect: `MRET` clears `mstatus.MPRV` only when returning
below machine mode.

[SPEC-SEM-11] **What ptasm checks** when it loads the file, reporting each problem at
the column of the `sem`, under the file that wrote it:
the grammar; that each operation exists, with its number of arguments
and its width; that every name is a field of each form the `sem`
applies to, a register, a flag, a temporary set before, `PC` or
`pc.next`; that only a register field, a register, a flag, a temporary
or `PC` is written, and nothing twice (except `PC` under `if`); that
`if` guards only side effects; that a helper is declared and its
`uses`/`defs` name fields, registers or flags.

[SPEC-SEM-12] **Operands with several addressing modes**: `$n` is operand n's value
and `ea(n)` its address, so one `sem` serves every form of an
instruction whose operands take several modes (`set(rd, $2)` for `MOV
rd, src`). In each form they become the form's own fields: in `reg`
mode `$n` is the register (and `set($n, v)` writes it), in `imm` the
number, in a memory mode `ea(n)` is the address and `$n` the word
there, `load.u<regBits>(ea(n))` (and `set($n, v)` a store). `reg`,
`imm`, `[reg]`, `[imm]`, `[reg + imm]` and `[reg + reg]` are worked out;
any other mode an instruction uses with `$n` or `ea(n)` is written in
`operandSemantics`, in the mode's parts (`reg1`, `reg2`, `num1`,
`num2`):

```json
"operandSemantics": { "[[reg + imm]]": { "ea": "load.u16(add(reg1, num1))" } }
```

`value` may be given too, where the operand's value isn't the word at
its address. TESTCPU-0's `ZMV`, `ZST` and `ZLEA` are the examples,
run by the tester (`tests/semantics/testcpu-0/`).

### 6.10 `abi` and `delaySlot`

[SPEC-SEM-13] **`delaySlot`**, on a mode set or an instruction (the instruction's
wins): how many instructions after a jump run before it takes effect,
0 to 8; OR1K's jumps and branches have 1. An instruction with
semantics and a delay slot must write `PC`. `pc.next` (§6.9) is the
address after the instruction and its delay slot, so OR1K's `l.jal`
links `set(R9, pc.next)` = its address + 8.

[SPEC-SEM-14] **`abi`**: the calling convention, for a compiler and a debugger;
ptasm checks it, and reads `stack`, `link` and `unwind` for `.cfi_*`'s
CIE (§4.3). Registers are register-list names or `R<n>`. Every key is
optional.

| Key | Meaning |
|---|---|
| `stack` | `register` (required), `grows` (`down`/`up`), `align` (a power of two, at calls), `redZone` (bytes below the stack pointer a leaf may use), `minFrame`. |
| `link` | The return-address register. |
| `frame` | `register` (the frame pointer), `order` (the frame's parts from its top: `lr`, `fp`, `calleeSaved`, `locals`, `outgoing`), `calleeSaved` (`ascending`/`descending` save order), `points` (`cfa`: the frame pointer holds the stack pointer at entry; `bottom`). |
| `threadPointer`, `got` | The TLS pointer; the GOT pointer (reserved only in position-independent code). |
| `globalPointer` | `register` and `symbol`: what startup code sets for linker relaxation (RISC-V `__global_pointer$`). |
| `args` | `registers`, in order; `pair` (`consecutive`/`even`: where a 64-bit argument's two registers start), `variadicPair` (the same for an unnamed one), `splitPair` (whether a pair may be split between the last register and the stack), `variadic` (`registers`/`stack`: where unnamed arguments go), `aggregates` (`reference`/`value`) with `aggregateValueMax` (bytes passed by value), `stackBase`, `homeSlots`, `pairStackAlign`. |
| `returns` | `registers`; `sret`: a struct returned through memory, its `pointer` register, the one the callee `returned` it in, and `above` (larger structs only; smaller ones in `registers`). |
| `calleeSaved` | The registers a function preserves. Any other is the caller's to save. |
| `eh` | `dataRegs`: the exception-handling data registers (GCC's `__builtin_eh_return_data_regno`). |
| `vaList` | `pointer` or `struct`. |
| `types` | C types: `char short int long longLong pointer float double longDouble`, each `{size, align, signed}` (`align` defaults to `size`); `sizeT` and `wcharT`, C type names. |
| `breakpoint` | The instruction a debugger writes for a software breakpoint (RV32I `EBREAK`). |
| [SPEC-SEM-16] `unwind` | The frame description's facts (plan 0.2:E4.T3), each worked out when left out: `cfa` (the CFA register at entry; default `stack.register`), `cfaOffset` (its offset; default 0 with `link`, else the address size, the return address pushed), `returnColumn` (the register whose column holds the return address; default `link`, else the pc), `returnAt` (where the return address is saved at entry, below the CFA; default none with `link`, else the address size), `codeAlign` (default 1, as LLVM's), `dataAlign` (default the address size, negative for a stack growing `down`). Registers by name, their DWARF numbers their `dwarf` (§6.1). |

```json
"abi": {
  "stack": { "register": "R2", "grows": "down", "align": 16, "redZone": 0 },
  "link": "R1",
  "args": { "registers": ["R10", "R11", "R12", "R13", "R14", "R15", "R16", "R17"],
            "pair": "consecutive", "variadicPair": "even", "splitPair": true, "variadic": "registers",
            "aggregates": "reference", "aggregateValueMax": 8 },
  "returns": { "registers": ["R10", "R11"], "sret": { "pointer": "R10", "above": 8 } },
  "types": { "char": { "size": 1, "signed": false }, "longLong": { "size": 8 }, "sizeT": "unsigned int" },
  "breakpoint": "EBREAK"
}
```

[SPEC-SEM-15] `tests/abi/check-abi.py` checks a block against the CPU's GCC (ctest
label `abi`), and lists what it can't probe.

[SPEC-SEM-17] **The semantics tester**, `tests/semantics/ptsem.py` (ctest label
`semantics`), runs programs from a machine file's micro-ops: ptasm
assembles each (`-f srec`), and the tester decodes it from
`--dump-forms` and executes it from the start address (the S-record
start, or the lowest address) to the `abi` breakpoint, a `halt()` or a
step limit, then checks the program's `; expect: R10 = 5` and
`; expect: mem32[0x100] = 5` comments. A shift by the width or more,
an undefined value (a division by zero) written or tested, an
instruction that doesn't decode, or two mnemonics with the same bits
are failures. A program that needs a model other than the machine
file's default names it in a comment, `; model: virt`, and is assembled
and decoded with `--model` (plan 0.3:E20.T28). Forms of one instruction with the same bits (`LUI`'s
`imm` and `%hi`) are all run, and must agree. [SPEC-SEM-18] `tests/semantics/qemu_check.py`
runs the same programs under QEMU's system emulator and compares every
register, the flags and every byte stored with the tester's (ctest
label `qemu`): the check a tester of the machine file against itself
can't make. It runs them on a board file's board (§6.13; `riscv-virt`,
`or1k-virt`), at the base of its `load` region. A program that places itself with `.ORG` (exception
handlers at their vectors) names its first address in a comment,
`; org: 0x100`, and is assembled without `--org`.

[SPEC-SEM-30] **Exceptions in the tester** (plan 0.3:E1.T1): with a system file
beside the machine file (§6.12), which `--check-system` must pass first,
the registers start at their reset values and exceptions are taken as it
says. A `trap(name)`, a word that doesn't decode (`decode`), a misaligned
load or store (`memory.misaligned`), a `reg(...)` access above the
current mode or to a space's unlisted address that traps, and a
`privileged` instruction above it (`privilege.violation`) raise theirs, precisely: nothing the
instruction wrote is kept. Entry saves each `entry.save` register from
the state before it (the PC as the exception's `pc` says, or the jump's
address in a delay slot; the address as its `address` says), then applies
`entry.set`, then sets the delay-slot flag (1 in a delay slot, else 0),
then jumps to the vector. A fixed field, a read-only field, a read-only
register and an ignored address keep their value on every write. Of the
registers' `effects` (SPEC-SYS-3; plan 0.3:E18.T63), the tester follows
those that don't depend on time: `jump` (the next instruction is the
value written), `levelStatus` (a write changes nothing) and `warl`;
interrupts and timers are checked under QEMU (SPEC-SIM-23). Without a
system file, a `trap` fails the program.

### 6.11 Pseudo-instructions: `becomes`

A pseudo-instruction is an `instructions` entry with `operands` and
`becomes` in place of an encoding (`modeSet`, `forms`) and `sem`:

```json
"MV":  { "operands": "rd:reg, rs:reg", "becomes": "ADDI rd, rs, 0" },
"RET": { "operands": "", "becomes": "JALR R0, R1, 0" },
"LI":  { "operands": "rd:reg, value:imm",
         "becomes": [ { "when": "fits(value, 12)", "do": "ADDI rd, R0, value" },
                      { "do": "LUI rd, %hi(value); ADDI rd, rd, %lo(value)" } ] }
```

- [SPEC-SEM-19] `operands` is an operand pattern (§6.5) with every operand named;
  a line must match one of its forms.
- [SPEC-SEM-20] `becomes` is assembly text, in Intel order whatever the source's
  syntax, instructions separated by `;`. Each operand of it is a named
  operand, the line's as written (given an address part if wrapped in
  one, `%hi(value)`); a register (`R0`, or a register-list name); a
  number (maybe in an address part); or a memory operand whose register
  is a named register operand or a fixed register (or `pc`) and whose
  numbers, added or subtracted, are named number operands or constants
  (`[rs - off]`, `[rs + %lo(value)]`). An operand that is memory, or a
  register in one form and a number in another, can only be used whole.
  Arithmetic on an operand at depth 0 (`value + 4`) and an index
  register's scale aren't supported. Or
  it is a list of alternatives tried in order: `when` is `fits(name,
  bits)` (a signed value of that many bits) or `fitsu(name, bits)` (an
  unsigned one), of the operand or of an address part of it,
  `fitsu(%lo(value), 0)`: the bits that part keeps, as the field it is
  placed in keeps them in the expansion that uses it (only 0 fits in 0
  bits); or `constant(name)`, the operand a number pass 1 knows, not an
  address (plan 0.2:E3.A13); or `isPic()`, position-independent code
  (plan 0.2:E2.A5): true from a `.option pic` (§4.3) until a `.option
  nopic`, and from the first line with `--pic` (§1). The last
  alternative has no `when`. Since a test of an operand passes only on
  a known constant, an alternative with one applies only to the forms
  where its operand is `imm`, and needs instructions for those forms
  only; `isPic()` tests no operand, so its alternative applies to, and
  needs instructions for, every form. RISC-V's `LA` under `isPic()` is
  `1: AUIPC rd, %got_pcrel_hi(sym); LW rd, [rd + %pcrel_lo(1b)]`, after
  its constant alternatives: a constant pass 1 knows is still `LI`'s
  instructions, as llvm-mc writes it (GNU as goes through the GOT), and
  one defined later goes through the GOT, as GNU as writes it (llvm-mc's
  is a `%got_pcrel_hi` it leaves unrelocated). Also: RISC-V's `LLA` (`imm|local|reloc`)
  is `LI`'s instructions for a constant, as GNU as and llvm-mc write it,
  and the `%pcrel_hi`/`%pcrel_lo` pair for an address or a constant
  defined later. RV32I's `LI` so matches GNU
  as: `ADDI` when the value fits 12 bits, `LUI` alone when its low part
  is 0, else both.
- [SPEC-SEM-21] The choice is made in pass 1: a `when` is tested only on a value pass
  1 knows (numbers, and `.EQU` constants defined before); otherwise the
  last alternative is used, so the line's size never changes. `isPic()`
  is the state at that line, set by the `.option` lines before it.
- [SPEC-SEM-22] An expansion uses real instructions only, never another
  pseudo-instruction. An entry with both an encoding and `becomes` is
  an error (kept for equivalent encodings, the wish list).
- [SPEC-SEM-23] Each expansion is compiled when the file loads into a **macro**:
  real instructions whose operands are bound to the line's. Every
  instruction of it must have a form for every form the
  pseudo-instruction accepts (as the encoder chooses it: `local`, else
  `reloc`), or the file doesn't load: `"becomes" 'ADDI rd, R0, v' has no
  form for ZZ 'reg, local' (ADDI 'reg, reg, local')`. A line is then
  built from its macro, without parsing the expansion's text.
- [SPEC-SEM-24] Each instruction of an expansion is its own statement, on the line's
  number: errors name the line, the listing prints the source once with
  a row for each further instruction, and `-v` shows the real
  instructions. `-I --semantics` and `--dump-forms` list the
  pseudo-instructions and their expansions, and for each form, each
  instruction's real form and what fills each of its fields, in
  `from`'s notation: `ADDI 'reg, reg, %lo(imm)' i_imm <- %lo(op2.num1),
  rd <- op1.reg1, rs1 <- op1.reg1` (`--dump-forms`: each alternative's
  `steps`, each with its `mnemonic` and, per form, its `form` and
  `fields`); `-I` lists each form with its alternatives' sizes:
  `LI reg, imm  -> becomes: 4, 4 or 8 bytes`.

[SPEC-SEM-25] **One relocation for a sequence** (plan 0.2:E3.T1): an alternative may
name a relocation for its whole expansion, against one of its operands,
recorded at the first instruction with no field cleared; the linker
fills the sequence. RISC-V's `call` and `tail` are `AUIPC` + `JALR` under
one `R_RISCV_CALL_PLT`, as GNU as writes them:

```json
"CALL": { "operands": "target:imm|local|reloc",
          "becomes": { "do": "AUIPC R1, 0; JALR R1, [R1 + 0]",
                       "relocation": { "type": "sequence:call", "of": "target" } } }
```

The type is `elf.relocations`' key `"sequence:<name>"` (`"sequence:call":
19`). The relocation is written whatever the target, even a label in
the same section, as GNU as writes it.

[SPEC-SEM-26] **A form written as others** (plan 0.2:E2.T2): one form of a real
instruction may be `{"becomes": ...}` alone, its operands named `op1`,
`op2`, ... by position. RISC-V's `jalr rs` is `jalr ra, 0(rs)`:

```json
"JALR": { "modeSet": "i", "forms": { "reg, [reg + imm]": { ... },
                                     "reg": { "becomes": "JALR R1, [op1 + 0]" } } }
```

A line of that form expands; the instruction's other forms encode as
usual, and the expansion may use them. One such form per instruction.

[SPEC-SEM-27] **Numbered labels in an expansion** (plan 0.2:E3.T1): a step may carry
a numbered label, and another step name it `1b` or `1f`, as in the
source (§2.4). Each expansion places a label of its own there, which
only its own steps can name: a `1b` written after an `lla` still means
the source's `1:`. RISC-V's `lla` and `la`, and its loads and stores of
a symbol, are `%pcrel_hi`/`%pcrel_lo` pairs, as GNU as and llvm-mc
expand them:

```json
"LLA": { "operands": "rd:reg, sym:local|reloc",
         "becomes": "1: AUIPC rd, %pcrel_hi(sym); ADDI rd, rd, %pcrel_lo(1b)" },
"LW":  { "forms": { "reg, local|reloc": {
           "becomes": "1: AUIPC op1, %pcrel_hi(op2); LW op1, [op1 + %pcrel_lo(1b)]" } }, ... },
"SW":  { "forms": { "reg, local|reloc, reg": {
           "becomes": "1: AUIPC op3, %pcrel_hi(op2); SW op1, [op3 + %pcrel_lo(1b)]" } }, ... }
```

### 6.12 The system file

What an emulator needs beyond the instruction set is in a second file
beside the machine file, `<CPU>.system.json` (plan 0.3:E1.T1). ptasm
assembles without it; `machines/system_schema.json` gives its structure.

[SPEC-SYS-1] **The file and its check.** `ptasm -m <CPU> --check-system`
loads the machine file, then reads `<CPU>.system.json` from the same
folder and checks every name in it against the machine file, reporting each
problem as an error at the system file; it exits 0 when there is none.
The top level holds `"machine"` (required: the machine file's name as `-m`
gives it, `"OR1K"`), `"kind"` (`"system"`) and `"schemaVersion"` (2;
SPEC-MF-94), `exceptions`, `interrupts`,
`registers`, `privilege`, `spaces`, `entry`, `memory` and `models`; any other key is
an error. A number may be written as a JSON number or a string, `"0x100"`,
or a size, `"64K"`, as in the board file.

[SPEC-SYS-2] **`exceptions`**: each exception by name, with its
`number` (unique), `vector` (where it starts), `priority` (1 is taken
first), `pc` (`"this"` or `"next"`: the PC it saves), `address`
(what it saves as the address: `"data"`, `"fetch"`, `"instruction"`, its
bits, `"zero"`, or `"none"`, nothing written) and `raisedBy`,
a list of what raises it: `trap` (a `trap(name)` in the semantics),
`decode` (an encoding with no instruction), `privilege` (an access
above the current mode), `access` (a register space's unlisted
address), `memory` (a fault or misaligned access) and `interrupt`. Each
`trap(name)` of the machine file's semantics must be an exception listing
`trap`; each exception another part of the file names must list what
names it there. An exception raised only by `interrupt` may have no
`number`: each interrupt raising it then gives its own (SPEC-SYS-9).

[SPEC-SYS-3] **`registers`**: a register of the machine file by its name,
or one only the system file knows, which gives its `space` (one the cpu
file declares), its `index` there and, optionally, its `bits` (default
`regBits`). A machine file's register may not give those three. Each may
have `fields` (each `{"bits": width, "lsb": lowest}` inside the
register, `lsb` 0 unless given, as a machine file's fields are written,
with optional named `values`, `access` and `fixed`, the value it always
reads; a field named as one of the machine file's flags must be that flag's
bit), `effects` (what a write does, from the catalogue below),
`privilege` (`{"read": mode, "write": mode}`, the lowest mode allowed),
`access` (`"r"`: a write leaves it unchanged; `"rw"`, the default) and `reset`, its value after
reset, which must fit it. `"PC": {"reset": address}` gives the reset
vector, and nothing else about PC. A register the machine file's `debug.gdb`
reads (SPEC-MF-98) that the machine file doesn't know must be one of these.
The catalogue of effects (plan 0.3:E18.T63), each defined once for every
writer:
- `jump`: a write sends the next instruction to the value written, and
  ends any delay slot (OR1K's `NPC`).
- `modeChange` and `interruptRecheck`: the next instruction runs in the
  mode the write leaves, and an interrupt the write lets through is
  taken before it.
- `levelStatus`: the register's bits are its interrupt lines' levels; a
  write changes nothing (OR1K's `PICSR`, as the architecture manual and
  mor1kx have it).
- `warl`: a field with named `values` written a value it doesn't name
  keeps its own; the rest of the write is taken.
- `timerControl`: the register is a timer's count, or holds its fields
  (SPEC-SYS-9's `timer`).
- `previousPc`: the register reads the address of the instruction run
  before (OR1K's `PPC`).
- `zeroClears`, `powerDown`, `tlbChange` and `cacheBlock` are named but
  not yet defined: a writer refuses them.

[SPEC-SYS-4] **`privilege`**: `mode`, the register or field holding
the current mode (`"SR.SM"`); `modes`, each mode's name and its value
there, all different and fitting it; `violation`, the exception an
access above the current mode raises; and, optionally,
`interruptEnable`, each mode in which an interrupt is taken only with a
one-bit field set (RISC-V's `{"machine": "mstatus.MIE"}`): below that
mode one always is (plan 0.3:E18.T63). A register's `privilege` names one
of `modes`, and needs this `privilege` block.

[SPEC-SYS-5] **`spaces`**: for a space the machine file declares, what an
address with no register does: `"unlisted": "ignore"` (a write does
nothing, a read gives 0) or `{"trap": exception}`; or
`"accessFromAddress": "riscv"`, each register's access given by its
address as RISC-V's CSRs are.

[SPEC-SYS-6] **`entry`**: what taking any exception does. `save`: each
register or field by what it gets (`"pc"`, `"address"`, `"number"`, the
exception's number or the interrupt's, `"interrupt"`, 1 when an interrupt
is taken and 0 otherwise, for a one-bit field, or a register's or field's
value before entry); `set`: each register or field (`"SR.SM"`) by the value it
gets, which must fit it; `delaySlot`: `{"flag": field, "pc": "jump"}`,
the one-bit field set when the exception is taken in a delay slot, the
jump's address then being the PC saved.

[SPEC-SYS-7] **`memory` and `models`**: `"memory": {"misaligned":
"allow"}` (the default), or `{"trap": exception}` for a CPU that traps a
misaligned access, or `{"load": ..., "store": ...}`, each of those, when
a load and a store raise different exceptions. `models`, by the machine file's model names, may give
each model its own `reset` values (by register) and `memory`. Only the
applied model's entry counts (`--model`, a board's `model`, else the
file's `defaultModel`): its `reset` replaces the register's own value, and
its `memory` the file's. A base model's entry isn't inherited.

[SPEC-SYS-8] **RISC-V's forms**: an exception's `vector` may be a
register or field, read in place (`"mtvec.BASE"`: mtvec with its low two
bits clear); its `number` may be one for each mode it is raised in
(`{"user": 8, "supervisor": 9, "machine": 11}`), each a mode of
`privilege`. `--check-system` also checks the machine file's names the
system file defines: each `privileged` mode, and each `R.F` its
semantics name (SPEC-SEM-31). A `hidden` register of the machine file may be
listed under `registers` for its `reset`, `fields` and `access`.

[SPEC-SYS-9] **`interrupts`**: the CPU's interrupt inputs by name, the
names a board file wires devices to (plan 0.3:E1.T3). Each has `raises`,
an exception listing `interrupt` in its `raisedBy`; `pending`, the
register or field showing it pending; `enable`, a list of the registers
or fields each of which must be set for it to be taken (the rule a mode
adds, such as RISC-V's `mstatus.MIE`, is `privilege.interruptEnable`'s,
SPEC-SYS-4); and,
optionally, `number`, the number saved for it in place of its
exception's, unique among the interrupts (RISC-V numbers its interrupts
apart from its exceptions: `machine_timer` is 7, with `mcause.Interrupt`
set); `priority`, among interrupts pending together, 1 first; and
`lines`, an input with that many lines, as OR1K's PIC has 32. Without
`lines`, `pending` and each `enable` are one bit; with it, a whole
register among them has a bit for each line, line *n* at bit *n*.
An input without `lines` may have a `timer`, a timer in the CPU raising
it (plan 0.3:E18.T63): `{"count", "compare", "mode", "enable"}`.
`count`, a register, counts at the board's `clockHz`; when its low bits
(as many as `compare` has) equal `compare`, a register or field, with
`enable`, one bit, set, the match sets `pending`. `mode` is a field whose
named values are `disabled`, `restart` (the count starts again from 0 at
a match), `oneShot` (it stops at a match) and `continuous` (it counts
on); a write changing it to `disabled` stops the count, to another
starts it. A write of 0 to `pending` clears it; a write of 1 leaves it as
it was. OR1K's `tick` is its tick timer: `TTCR` compared with `TTMR.TP`,
`TTMR.M` and `TTMR.IE`.

### 6.13 The board file and the device catalogue

A board is a processor, its memory map and its devices, in a third file,
`<board>.board.json`, beside its processor's machine and system files;
each device is an instance of a type in the device catalogue,
`devices.json`, in the same folder (plan 0.3:E1.T3). Both hold facts
only, in ptasm's own terms: a type's one outside name is its devicetree
`compatible`, and each writer (QEMU's board, Renode's platform) keeps its
own translation from a type to its model, reporting by name a type it
has none for. `machines/board_schema.json` and
`machines/devices_schema.json` give their structure. A number may be a
JSON number or a string, `"0x100"`; a size or a property may also be
written `"64K"`, `"128M"` or `"1G"` (powers of 1024).

[SPEC-BRD-1] **The file and its check.** `ptasm --check-board BOARD`
(SPEC-CLI-44) reads the board file, then, beside it, the machine file
its `"machine"` names (`"RV32I"`: `RV32I.json`, loaded with the
board's `"model"`, if it gives one), that file's system file and
`devices.json`, and checks every name in the board against them,
reporting each problem as an error at the file it is in; it exits 0
when there is none. The top level holds `"machine"` (required),
`"kind"` (`"board"`) and `"schemaVersion"` (2; SPEC-MF-94), `"model"` (a model of the machine file), `"cpus"` (1,
the only count this ptasm describes), `"clockHz"`, `memory`, `devices`
(both required), `console`, `stop` and `load`; any other key is an
error.

[SPEC-BRD-2] **`memory`**: each region by name, with its `base`, an
address of the processor's `addressBits`, its `size`, the bytes it has
as the board is run, and its `kind`, `"ram"`, `"rom"` or `"flash"`. A
linker script's `MEMORY` takes the names.

[SPEC-BRD-3] **`devices`**: each instance by name, with its `type`, one
of the catalogue's, and its `base`; optionally its own `size` and
`scale` (the type's otherwise), `properties`, values for its type's
properties, overriding their defaults (a property the type hasn't is an
error), and `byteOrder`, `"little"` or `"big"`, the order of its
registers' bytes, the processor's otherwise. No region or device may
share an address with another, nor run past the end of the address
space. A board lists the devices something uses; what it leaves out is
absent, not an error.

[SPEC-BRD-4] **Interrupts**: a device's `interrupts` gives where each of its
type's outputs goes, by the output's name, each `{"to": receiver,
"line": n}`; a type with one output may give that object itself. The
receiver is another device of the board, whose type receives `lines`,
or `"cpu.<input>"`, an input of the processor's system file's
`interrupts` (SPEC-SYS-9). A receiver with lines needs a `line` below
their count; one without, none. An output left out is not connected.

[SPEC-BRD-5] **Roles**: `"console"`, the device text goes out on;
`"stop"`, the device a run ends with, whose type has a writable register
with named values `pass` and `fail`; and `"load"`, a `"ram"` region,
the one a program is linked and loaded into. The entry point isn't the
board's: the system file's reset vector and the program's entry give it.
Where the system file gives no reset vector (RISC-V leaves it to the
implementation), the board may: `"reset"`, a region's name (its base) or
an address inside one of its regions (plan 0.3:E18.T64), as QEMU's
boards set their CPU's. It is an error where the system file gives one:
each CPU's reset vector has one source. `riscv-virt` resets at `ram`.

[SPEC-BRD-6] **The device catalogue**: `"kind"` (`"devices"`), `"schemaVersion"` (2; SPEC-MF-94) and `devices`,
each type by name, with `compatible` (required), `size` (required, the
bytes an instance takes by default), `scale` (the distance between
registers one offset apart, 1 by default), `registers`, `outputs` (its
interrupt outputs, each named once), `lines` (the interrupt lines it
receives, numbered from 0) and `properties` (each property's default value).
A register has its `offset`, `bits` (8, 16, 32 or 64), `access` (`"r"`,
`"w"` or `"rw"`), optionally `count` and `stride` (an array, `stride`
bytes apart, before the scale) and `values`, named values that fit it.
Every register must end inside the type's `size`.

[SPEC-BRD-7] **`exitCode`**: a register may give `"exitCode": {"shift":
N}`, N from 0 to its bits less one: the exit status is written at bit N,
above the register's `fail` value, as `(status << N) | fail` (a stop
device's finisher). Anything else is a problem.

## 7. Encoding

### 7.1 Bit placement

[SPEC-ENC-1] Instruction bytes start as zeros. A field (or each piece of one)
writes `bits` bits of its value, starting at value bit `valueLsb`, to
instruction bits `lsb .. lsb+bits-1`, where instruction bit `b` is bit
`b % 8` (0 = least significant) of byte `b / 8`: the instruction is
one little-endian number. [SPEC-ENC-2] With `description.byteOrder` `"big"` the
instruction's bytes are then stored in reverse, most significant first
(as GAS does), so a multi-byte field is in the CPU's byte order either
way. [SPEC-ENC-3] A form's fixed `bytes` are stored as written.

### 7.2 Passes

1. [SPEC-ENC-4] Parse the file; record lines into sections with their addresses and
   sizes. A line's size comes from its form's format (or the data's
   length). A name not yet defined counts as a label in the line's own
   section while sizing.
2. [SPEC-ENC-5] **Relax branches** (plan 0.2:E3.T2), for a machine file whose forms
   name widths (§6.5) -- the only kind with forms of one instruction
   that differ by reach: each section is laid out again from its start
   (labels and alignment padding move with it), and each line naming a
   label takes its form again: one whose pc-relative field doesn't reach
   a label of its own section is passed over, as is one smaller than the
   line already is. Repeated until no line grows -- the smallest layout,
   as GNU as and llvm-mc find (`je` to 127 bytes ahead stays `rel8`, 128
   takes `rel32`). A name found external then (§2.4) takes its form too.
3. [SPEC-ENC-6] Lay out named sections (§5).
4. [SPEC-ENC-7] Resolve every operand expression (labels, constants, externals) and
   decide its relocation (§8.4).
5. [SPEC-ENC-8; inspection] Work out each line's form again, with the same reach rule, and encode
   its fields (§7.1). If the form now found has a different size than
   the one sized before, that is an error.

[SPEC-ENC-9] So labels may be used before they are defined, except inside `.ORG`
and `.ALIGN`, which are evaluated while parsing (GNU as and llvm-mc
refuse a later value in `.align` too; `.org`'s is on the wish list). [SPEC-ENC-10] A
`.SPACE` whose size names something defined later is sized by the
re-layout of step 2, which then runs for every machine file; a
constant not known in pass 1 is taken at its smallest form there and
grows, as llvm-mc's are (`addq $N, %rax` with `N` 5 defined later takes the
8-bit immediate).

## 8. Output formats

[SPEC-OUT-14] Every format is deterministic: the same source, machine
file, options and ptasm build give the same bytes, run after run,
with no time, host or user in them. With `-g`, the working directory
counts too: the DWARF names it as the compilation's directory, as GNU
as's does.

[SPEC-OUT-15] **ptasm's identity.** Every format with room for text
names the ptasm that made it and the machine it was made for, unless
`--no-ident` (§1):

```
ptasm 0.2.5 (g6b626a0c1d2e); machine RV32I (model bare-metal) sha256:3f9a1c2e5b7d9f01
```

ptasm's version; the commit its source was at when it was built
(`g` and 12 hex digits; outside git, the release its source tree's `RELEASE` file names, else `unknown`); the
machine's `cpuName`; the model applied, when the file has models
(§6.1); and the first 16 hex digits of the SHA-256 of the machine as
loaded, its includes merged and its model applied: of `ptasm
--dump-machine`'s output, so `ptasm --dump-machine -m <machine> |
sha256sum` shows it. It goes in ELF's `.comment` and, with `-g`, the
DWARF producer (§8.4), the S-record `S0` header (§8.3) and the
listing's first line (§8.5); not in `bin` or `hex`, which have no room
for it outside the bytes a device loads.

### 8.1 `bin`

[SPEC-OUT-1] A flat memory image starting at the lowest section address (address 0
with `-p`). Gaps between sections are zero-filled; `.bss` is zero-filled.

### 8.2 `hex`

[SPEC-OUT-2] Intel HEX (I32HEX): one data record (type 00) per line that has bytes,
then an end-of-file record (type 01). A data record holds at most 255
bytes and never crosses a 64 KiB boundary; a longer line is split. [SPEC-OUT-3] Above
0xFFFF, an extended linear address record (type 04) gives the upper 16
bits each time they change, so a file below 0x10000 is plain I8HEX.
[SPEC-OUT-4] Addresses are 32-bit: a line with bytes above 0xFFFFFFFF is an error.

### 8.3 `srec`

[SPEC-OUT-5] Motorola S-record: an `S0` header holding ptasm's identity (§8;
empty with `--no-ident`), one data record per line that
has bytes (at most 250 bytes; a longer line is split), then the
terminator. [SPEC-OUT-6] The file's highest address picks one width for every
record: `S1`/`S9` (16-bit) up to 0xFFFF, `S2`/`S8` (24-bit) up to
0xFFFFFF, else `S3`/`S7` (32-bit). [SPEC-OUT-7] A line with bytes above 0xFFFFFFFF is
an error.

### 8.4 `elf`

[SPEC-ELF-1] A relocatable object (`ET_REL`) in the CPU's byte order (`ELFDATA2LSB`
or `ELFDATA2MSB`, from `description.byteOrder`: every header, symbol and
relocation field, as well as the section bytes), of the class
`elf.elfClass` gives (32 or 64 bits; one writer, `ElfWriter`,
which plans the layout once and writes it with that class's
structures in that byte order), `e_machine` and `e_flags` from
the machine file (§6.2: `elf.eMachine`, `elf.flags`). Relocation sections are `SHT_RELA` (`.rela<name>`)
or, with `elf.relocationFormat: "rel"`, `SHT_REL` (`.rel<name>`), each
flagged `SHF_INFO_LINK` (its `sh_info` names the section it relocates),
as GNU as and llvm-mc flag them (plan 0.2:E4.A12).

[SPEC-ELF-2] An empty source (nothing in it, only `.text`, or only a flag directive
such as `.nodelay`) is still a valid object, as GNU as and llvm-mc
write it (plan 0.2:E4.A13): the header, the symbol and string tables,
and `elf.defaultSections`' empty `.text`, `.data` and `.bss` (GNU as's),
or without it an empty `.text` (llvm-mc's).

- [SPEC-ELF-3] **Sections**: one per section of §5, named as there. Type and flags
  are `.section`'s when it gives them (§4.3), with its entry size;
  otherwise they follow the
  name: `.text*` executable, `.data*` writable, `.rodata*` read-only,
  `.bss*` writable `SHT_NOBITS` (no file bytes), `.tdata*` and `.tbss*`
  the same with `SHF_TLS` (thread-local storage, plan 0.2:E3.A11; flag
  `T` in `.section`); any other name is treated as code. [SPEC-ELF-4] `.ident`'s lines, then
  ptasm's identity (§8; unless `--no-ident`), make a `.comment` section (merged
  strings, entry size 1: a NUL, then each line NUL-terminated); with
  `--no-ident` and no `.ident` there is none, as GNU as writes it. [SPEC-ELF-5] `sh_addralign` is the section's largest `.ALIGN`. [SPEC-ELF-6] An
  absolute section (unnamed, or started by `.ORG`) has its address in
  `sh_addr`, so `objdump`/`readelf` show where `bin` puts it; a named
  section's `sh_addr` is 0. Linkers place sections themselves and
  don't use it: a linked program is placed by its linker script, not by
  `.ORG`.
- [SPEC-ELF-7] **Symbols**: `.file`'s `STT_FILE` symbol first; every label
  (section-relative value), every constant (`SHN_ABS`), every common
  symbol (`SHN_COMMON`, global, its value the alignment), and every
  referenced external (`SHN_UNDEF`, global); `.GLOBAL` symbols are
  global, the rest local. Each has `.type`'s type and `.size`'s size
  (§4.3); a label in a thread-local section is `STT_TLS`, whatever its
  `.type`, as GNU as and llvm-mc write it. [SPEC-ELF-8] A local label named `.L...` is left out, as GAS and llvm-mc do,
  unless a relocation must name it (below). [SPEC-ELF-9] A label ptasm places itself
  (a numbered label's, a `becomes` step's) is named `.Ltmp0`, `.Ltmp1`,
  ... there, as llvm-mc names its own. [SPEC-ELF-30] A `.weak` symbol is `STB_WEAK`, among
  the globals after the locals; one never defined here is `SHN_UNDEF`.
- [SPEC-ELF-10] **Relocations** (`SHT_RELA`, one `.rela.<section>` per section that
  needs them): an operand that is exactly one address label (or
  `.EXTERN` symbol) plus or minus constants becomes one relocation
  against that symbol, the constants folded into the addend. A label
  that isn't global is named by its section's `STT_SECTION` symbol
  instead, its offset added to the addend, as GAS and llvm-mc write it
  -- except a label in a mergeable section (`M`) with a non-zero addend
  (`leaq .L.str(%rip)`'s -4), which keeps its own symbol, as llvm-mc
  does, since a linker merging the section may move what it marks. [SPEC-ELF-11] Its type
  comes from the field's kind and width (`elf.relocations`, §6.2):
  an `addr` field gets `addr` (a `signed` one `addr...:signed`, and
  no type at all is an error, never the zero-extending `addr...`), a data slot (§4) `addr` of its width
  (`.QUAD msg`: `addr64`), a `pcrel` field `pcrel`, or with
  `"target": "call"`/`"jump"` `pcrel...:call`/`pcrel...:jump`. [SPEC-ELF-12] A
  `.GLOBAL` label may be bound elsewhere at link time, so a `pcrel`
  reference to it relocates even from its own section. A `jump` to it
  does too, unless the machine file says `elf.globalJumps: "resolve"`,
  as GAS does for x86 (AMD64, I386; MSP430 for now, below). [SPEC-ELF-13] A field with its own `relocation` type (§6.3) is
  relocated as RISC-V and OR1K relocations are, by the whole
  instruction: `r_offset` is the instruction's address, the type is
  the field's, and only the field's bits are cleared (the opcode and
  registers stay); this needs `SHT_RELA`. That is also how a split or
  unaligned field can be relocated at all. [SPEC-ELF-14] ELF measures a PC-relative
  relocation from the field itself, so a `pcrel` addend also holds the
  distance from the field to the CPU's PC (`description.relOffset`): -4 for
  x86's `call rel32`. [SPEC-ELF-15] A constant in a `pcrel` field
  (`CALL 0x1000`) becomes a `pcrel` relocation against no symbol
  (index 0) with the address as its addend, as GAS does. [SPEC-ELF-16] In a data
  item, `A - B` with B a label of the item's own section and A one
  elsewhere (a jump table's `.long .LBB2_1-.LJTI2_0`) is a `pcrel`
  relocation against A, the addend the slot's distance from B, as GAS
  and llvm-mc write it. [SPEC-ELF-17] With `elf.relocations` giving `add` and `sub`
  types of the slot's width (RISC-V's `add8`..`add64`, `sub8`..`sub64`),
  any data item `A - B` with A and B in different sections, or either
  undefined, is a pair at the slot instead, as GNU as and llvm-mc
  write RISC-V's (plan 0.2:E3.A12): `add` against A, the constants its
  addend, then `sub` against B, addend 0 (`.word .L4-.L3`, GCC's
  `-mcmodel=medany` jump tables: `R_RISCV_ADD32`, `R_RISCV_SUB32`); a
  pair needs `SHT_RELA`. Within one section `A - B` is still a
  constant, as llvm-mc writes it (GNU as writes a pair there too, for
  its relaxing linker). [SPEC-ELF-18] Any other operand with two or more address
  labels, or a subtracted one, is an error in `-f elf`.
- [SPEC-ELF-19] **Thread-local variables** (plan 0.2:E3.A11): a relocation against
  a symbol in a thread-local section names that symbol, even a local
  one, never the section symbol, as GNU as and llvm-mc write it: the
  linker works out its offset from the thread pointer by it.
- [SPEC-ELF-20] **Through the GOT** (plan 0.2:E2.A5): a relocation of a type in
  `elf.gotRelocations` (§6.2) is written whatever its target and names
  that symbol, even a local one (`.Lx@GOTPCREL` is against `.Lx`, kept
  in the symbol table): the linker makes one GOT entry per symbol.
  `call *x@GOTPCREL(%rip)` (clang's `-fno-plt`) is AMD64's
  `R_X86_64_GOTPCRELX`, `movq x@GOTPCREL(%rip), %rax` its
  `REX_GOTPCRELX`, as llvm-mc writes them.
- [SPEC-ELF-21] **Paired parts** (plan 0.2:E3.T1): a `%pcrel_lo` (§6.3 `parts`) whose
  `%pcrel_hi` (or `%got_pcrel_hi`) was relocated is relocated against the `auipc`'s label
  itself, which is then kept in the symbol table, never against the
  section symbol: GNU ld finds the `%pcrel_hi` by that symbol, and
  rejects a section symbol with an addend ("%pcrel_lo section symbol
  with an addend"). Where llvm-mc resolves the pair -- a label in the
  same section, not global -- so does ptasm, and neither part is
  relocated; GNU as relocates both. A `%pcrel_lo` may come before its
  `%pcrel_hi`, as both take it: a section's lines are encoded, then each
  such `%pcrel_lo` again.
- [SPEC-ELF-22] **Not in other formats**: an external symbol's value is unknown, so
  using one -- `.EXTERN`, or used and never defined (§2.4) -- with
  `bin`/`hex`/`srec` is an error.
- [SPEC-ELF-23] **PIE warning** (ELF64 only): an absolute relocation narrower than an
  address (`description.addressBits`), or one in a code section, can't be
  patched by a position-independent executable's loader, so it's a
  warning at its line -- `'msg' is a 32-bit absolute address; a PIE
  can't load it here (link with -no-pie, or use a PC-relative form)`.
  Output is still written (the object links with `-no-pie`). ELFCLASS32
  targets never warn: MSP430 and TESTCPU-0 have no PIE, and i386 PIE code
  (through the GOT) isn't something ptasm writes.
- [SPEC-ELF-24] **Debug information** (`-g`): DWARF 5, 32-bit format, as GNU as writes
  it for an assembly source, after the other sections, none loaded:
  - `.debug_info`: one compile unit -- the source's name as given, the
    directory it was assembled in, the producer (ptasm's identity, §8;
    `ptasm <version>` with `--no-ident`), the
    language `DW_LANG_Mips_Assembler`, its line table, and its code: one
    code section as `DW_AT_low_pc`/`DW_AT_high_pc`, more as
    `DW_AT_ranges` into `.debug_rnglists`;
  - `.debug_abbrev`, for it;
  - `.debug_line`: one sequence per code section, a row for each
    instruction (its address and source line); data and padding have no
    rows. The source is file 0, and again file 1, which the line
    program uses; each file `.include` read follows, from file 2, and a
    row of one names it (`DW_LNS_set_file`) with its own line;
  - `.debug_aranges`: each code section's range;
  - `.debug_rnglists` when there is more than one code section.

  [SPEC-ELF-25] The addresses and the offsets between debug sections are relocations
  against section symbols (`STT_SECTION`), of the type `addr32` for an
  offset and `addr<N>` for an address, `N` being `description.addressBits`
  rounded up to 16, 32 or 64 (`elf.relocations`, §6.2); a machine file
  without them can't take `-g`, and says so. [SPEC-ELF-26] A source with no
  instructions in a code section gets no debug sections.
- [SPEC-ELF-27] **A known deviation from GNU as** (plan 0.2:E2.T2): RISC-V's port
  relocates against a local label itself (`greeting + 0`, keeping the
  label in the symbol table), for its linker's relaxation, and llvm-mc's
  does too (a `%pcrel_hi`'s `msg + 0`); ptasm, which asks for no
  relaxation, relocates against the section symbol (`.rodata + 0`), as
  for every CPU. The objects link and run the same (`link-rv32i`,
  `gcc-medany-rv32i-*`).
- [SPEC-ELF-28] **Build attributes** (`.attribute`): the machine file's
  `elf.attributes` section, as GNU as writes it: `A`, then one vendor
  subsection holding a file subsection (tag 1), each led by its 32-bit
  length in the CPU's byte order, then the attributes sorted by tag,
  a number as ULEB128 and a string NUL-terminated. A number 0, the
  default, is left out, as GNU as leaves it (llvm-mc writes it).
- [SPEC-ELF-29] **Unwind information** (`.cfi_*`, §4.3), with or without `-g`, laid
  out as llvm-mc writes it: one CIE, then an FDE per frame, each padded
  with `DW_CFA_nop`. `.eh_frame` (loaded, `SHT_X86_64_UNWIND` on x86-64,
  else `SHT_PROGBITS`; augmentation `zR`, FDE pointers PC-relative
  `sdata4`, relocated by `pcrel32`), entries padded to 4 bytes and the
  last to the address size; `.debug_frame` (DWARF 4's CIE, version 4,
  with address and segment sizes; its pointers `addr32` to the CIE and
  `addr<N>` to the code), entries padded to the address size. A frame's
  section must be relocatable with those types, else it is an error.
  The other formats leave unwind information out.

### 8.5 Listing (`-l`)

[SPEC-LST-1] MASM-style: ptasm's identity (§8) and a blank line, unless
`--no-ident`; then every source line in order, then two tables.

- [SPEC-LST-2] **Columns:** address, bytes, source. Addresses have no `0x` and use the
  target's address width (`description.addressBits`: 4 hex digits for 16
  bits); hex is upper case. The bytes column is as wide as the file's
  longest instruction; a line whose bytes fit is listed on one row.
  [SPEC-LST-3] Longer data is listed as its source row with no bytes, then rows of
  bytes, each with its own address: 16 bytes to a row, in four-byte
  words separated by two spaces (fewer words if the address is too wide
  for 16 to fit 80 columns).
- [SPEC-LST-4] **Symbol rows**, indented 9 spaces, under the line that sets them:
  `COUNT =0003` for an absolute value (a `.EQU`/`.SET` constant, a label
  in an absolute section); `msg (.data)+0000` for a label in a named
  section (its section and signed offset). Every `.SET` gets one.
- [SPEC-LST-5] **Section ends:** `; end of .text: next free 0110` whenever the
  listing leaves a section, and at the end.
- [SPEC-LST-6] **Segments and Groups:** name (dot-padded), size (`16 Bit`), length,
  alignment (`BYTE`/`WORD`/`DWORD`/`PARA` or the number) and class
  (`'CODE'`, `'DATA'`, `'BSS'`).
- [SPEC-LST-7] **Symbols:** name, type (`ADDR` for a label, `NUMBER` for a
  constant), value, attribute (`EQU`, `SET` -- with the last value --,
  the directive a data label marks such as `ASCII`, or a code label's
  section). Names print as defined.

### 8.6 The machine as JSON (`--dump-forms`)

What the other tools read in place of linking `libptasm` (§1,
`--dump-forms`): one JSON object.

[SPEC-OUT-8] **Top level:** `cpuName`; `description`, with §6.2's keys
(`regCount`, `regBits`, `addressBits`, `byteOrder`, `relOffset`); `abi`,
the block as the machine file gives it (§6.10), `null` without one;
`registers`; `spaces`, §6.1's (`{}` without any); `forms`; `pseudos`.

[SPEC-OUT-9] **`registers`:** the register list (§6.1), one object per name,
in name order, an alias resolved to its register: `name`; `number` (a
general register) or `space` and `index`; `bits`, its width
(`description.regBits` where the entry gives none); `dwarf`, its DWARF
number, where it has one (§6.1); for a part of another register,
`parent`, `lsb` and `writes`; and, where the entry has them, `role`,
`const` and `flags`.

[SPEC-OUT-10] **`forms`:** one object per instruction form, as expanded
(§6.6, §6.7): `mnemonic`, `form` (§12, *form*), `size` in bytes,
`delaySlot` (§6.10), `semantics` (§6.9, in ptasm's standard spelling;
`null` without), `facts`, and either `fields`, `set` and `operands`,
or, for a form the machine file gives as fixed `bytes` (§6.7), `bytes`.
A form with `nonzero` fields (SPEC-MF-100) lists them as `nonzero`.

[SPEC-OUT-11] **A form's fields:** `fields` maps each field of its
format to its `build` (§6.3), `signed`, `pieces` (each `bits`, `lsb`,
`valueLsb`: where the field's bits go) and, for a `con` field, its
`value`; `set` maps each `set` field to its value; `operands` maps each
field an operand fills to the operand and part that fill it
(`"op1.reg1"`, `"op3.num1"`).

[SPEC-OUT-12] **`facts`:** what is worked out from the semantics (§6.9):
`uses`, `defs`, `roles`, `flow`, `indirect` (the target comes from a
register), `link` (the field or register given the return address),
`loads`, `stores`, `sideEffects`, `commutes`, `move`, and `targets`
(each pcrel field that becomes `PC`, with `call` or `jump`).

[SPEC-OUT-13] **`pseudos`:** each pseudo-instruction (§6.11) by mnemonic:
its `operands` (their names), its `forms`, and `becomes`, its
alternatives in order, each with `do` (the lines as written) and
`steps` (each instruction it expands to: its `mnemonic`, and for each
form the step may take, which operand fills each field).

## 9. Diagnostics

### 9.1 Format and exit status

[SPEC-DIAG-1] All warnings and errors go to stderr:

```
file:line[:column]: fatal error|error|warning|note: message
```

[SPEC-DIAG-2] A line of a file `.include` read (§4.3) is named by that file and its
own line. [SPEC-DIAG-3] Problems in the machine file use the machine file's path (or `-m name (path)`)
with no line; problems with no file use `ptasm`. [SPEC-DIAG-4] Assembly continues
after an error so a run reports everything, with no limit on how many, then prints
`ptasm: N error(s)[, M warning(s)]; no output written.` and exits 1
without creating any output file.

[SPEC-DIAG-5] Messages are printed together once the run ends (or fails), sorted:
those with no source line -- the machine file's and `ptasm`'s -- first, in
the order they were found, then the source's by line and column; two on
the same line and column keep the order they were found in.

[SPEC-DIAG-6] Each message has a category, which decides its level:

| Category | What | Level |
|---|---|---|
| `syntax` | the source doesn't parse | error |
| `source` | any other problem in the source | error |
| `encoding` | a line the machine file can't encode | error; warning with `-w` |
| `config` | a problem in the machine file | error; warning with `-w` |
| `fatal` | a machine file or settings file that can't be used at all (unreadable, not valid JSON) | fatal |
| `system` | not tied to either file's content (a file that can't be read or written) | fatal |
| `advice` | output is still right, but may not be what's wanted (the PIE warning) | warning |
| `configAdvice` | a machine file's warning (an untidily spelled pattern, no `eMachine`) | warning |
| `settings` | a default the settings file gave a run without `-m` (§1.1) | warning |

[SPEC-DIAG-13] **The levels** (plan 0.2:E14.T6):
- **Fatal**: ptasm can't go on with that input; nothing is written, and
  the run exits 1. `-w` never changes a fatal problem.
- **Error**: reported, and the run goes on to find every other problem,
  but writes nothing and exits 1.
- **Warning**: reported, and the output is written; the run exits 0, or
  2 when `-w` left something out (§1).

Each level is one of the Syslog protocol's severities (RFC 5424, plan
0.3:E7.A3): fatal 2 (Critical), error 3, warning 4, and a note 5
(Notice); 0, 1, 6 and 7 aren't used. The text format writes GCC's words,
`fatal error:`, `error:`, `warning:` and `note:`, with no number; JSON and
SARIF carry the number (§9.3).

[SPEC-DIAG-14] **Notes** (GCC's `note:`): information explaining the
message just before it, never changing the output. A note follows its
message, at that message's place unless it names its own; it isn't
counted in the summary line and never changes the exit status. The
notes ptasm writes:
- `'NAME' is first defined here`, at the first definition, after a
  label, `.EQU` or `.SET` defined again;
- `MNEMONIC accepts: FORMS`, after a line whose form the instruction
  doesn't have (§9.2);
- `included from FILE:LINE`, at an included file, after a message about
  one of its lines: one per `.include` on the way, innermost first
  (§4.3).

[SPEC-DIAG-15] **`--fatal-warnings`** (GNU as's option): every warning
is an error, marked ` [--fatal-warnings]`, so nothing is written and the
run exits 1; notes stay notes. With `-w`, its own or a default's, it is
a command-line error. A qualified build passes it (the safety manual's
AoU-9).

### 9.2 What is reported

[SPEC-DIAG-7] Always errors:

- syntax errors (with column);
- undefined symbol; `.EXTERN` symbol where its value is needed (in
  `.EQU`/`.ORG`/`.ALIGN`/`.SPACE`, or in non-ELF output); duplicate label;
  `.EQU` redefinition; `.SET` use before its first definition, or a name
  that is both `.SET` and a label or `.EQU`;
- too many operands (`maxOperands`); register number out of range
  (in any operand, including memory operands); invalid register number;
- a value that doesn't fit its field (§6.3);
- a form whose size changed between sizing and encoding (§7.2);
- number over 64 bits; `.ALIGN` <= 0; `.SPACE` < 0; bytes other than
  `.SPACE`/`.ALIGN` in `.bss`;
- relative offset out of range for its field; SIB scale not 1/2/4/8;
- `-f elf` problems: operand that can't be one relocation; a relocated
  field that is split or isn't byte-aligned (unless it names its own
  relocation type); a machine file with no `elf` block;
- `-f hex`/`-f srec`: an address above 0xFFFFFFFF;
- unreadable or missing input file, unwritable output file.

[SPEC-DIAG-8] Errors, or warnings under `-w`:

- every machine file problem (§6.8), including a missing relocation type;
- a line whose form the instruction doesn't have (`MOV has no 'imm,
  reg' form`, then a note, `MOV accepts: ...`, with the accepted forms
  folded into the `|` shorthand, §9.1), or an unknown mnemonic (`'ZZZ' isn't an instruction
  of <cpuName> eMachine:<N>`).

[SPEC-DIAG-9] Always warnings (output is written):

- `-f elf`, ELF64: an absolute relocation a PIE can't load (§8.4).
- a machine file's operand pattern spelled untidily (§6.5): read in
  its standard spelling, with the warning naming it;
- `-f elf` for a machine with no `elf.eMachine`: its objects are
  EM_NONE, which GNU ld and objdump won't take.

### 9.3 Machine-readable diagnostics (`--diagnostics-format`)

[SPEC-DIAG-10] The same messages, in the same order, for IDEs and CI annotations, still
on stderr; the exit status is unchanged and the text summary line is
left out.

- [SPEC-DIAG-11] **`json`**: one object per line, as each message is printed:
  `{"file":"a.asm","line":3,"column":5,"severity":"error","message":"..."}`.
  `file` is the source, the machine file's path, or absent for a message
  about neither; `line` and `column` are absent when not known;
  `severity` is `fatal`, `error`, `warning` or `notice` (a note), and
  `syslog` its RFC 5424 number (§9.1): `{..., "severity": "error", "syslog": 3, ...}`.
- [SPEC-DIAG-12] **`sarif`**: one SARIF 2.1.0 log when the run ends, even a run with
  no messages (`"results": []`): tool `ptasm` and its version, then a
  result per message and per note with its `level` (`error` for a fatal
  problem or an error, `warning`, `note`), `properties` naming its
  `severity` and `syslog` number as JSON does, text and,
  when it has a file, a location (`uri`: a relative path as given, an
  absolute one as `file://`, percent-encoded; `startLine`,
  `startColumn`).

## 10. Internals

How ptasm is built -- the pipeline, the data model, and where each kind
of change goes -- is in `docs/ARCHITECTURE.md`; the build every writer
reads is in `docs/BOM.md`. Testing is in `docs/GETTING_STARTED.md`.

## 11. Known limitations

- [SPEC-LIM-1] A difference of labels in two sections is an error in `-f elf`,
  except a jump table's `A - B` with B in the item's own section, and
  any `A - B` for a machine file with `add`/`sub` relocations (RISC-V,
  §8.4); within one section it is a constant.
- [SPEC-LIM-2] `.ORG` and `.ALIGN` can't refer forward (`.EQU` and `.SPACE` can,
  §2.4): their value is needed while reading.
- [SPEC-LIM-3; inspection] No linker-relaxation markers (`R_RISCV_RELAX`, E12).
- [SPEC-LIM-4] No TLS models but local-exec: initial-exec's
  `%tls_ie_pcrel_hi` and the dynamic ones' `%tls_gd_pcrel_hi` are
  errors, so GCC's `-fPIC` thread-local code (`la.tls.gd`) doesn't
  assemble.
- [SPEC-LIM-5] Values and fields are at most 64 bits.
- [SPEC-LIM-6] A local `.comm` (GCC's zero-initialised `static`: `.local x`, `.comm
  x,4,4`) is allocated in `.bss` at its line, as llvm-mc does; GNU as
  allocates it after the rest of `.bss`, so the symbols' offsets in
  `.bss` differ from GNU as's object (it links the same). On the wish
  list.
- [SPEC-LIM-7] `hex` and `srec` hold 32-bit addresses at most; a higher address is
  an error.
- [SPEC-LIM-8] A relocated field must be one piece that starts and ends on a byte
  boundary, unless it names its own relocation type (§6.3), which
  relocates the whole instruction.

## 12. Glossary

One concept, one word, in this document, the code and the messages.

| Term | Meaning |
|---|---|
| **absolute section** | A section with fixed addresses: the unnamed one the file starts in, or one started by `.ORG` (§5). |
| **addressing mode**, **mode** | The shape of one operand: `reg`, `imm`, `[reg + imm]`, `[[pc + local]]`, ... (§3.2, §6.5). |
| **BOM** | The finished build every writer reads: the machine, sections, lines, relocations and symbols (`docs/BOM.md`). |
| **build kind** | How a field's bits are filled: `con`, `set`, `reg`, `imm`, `addr`, `pcrel`, `scl` (§6.3). |
| **machine file** | The file describing one target CPU (§6); a machine file. |
| **description** | A machine file's block saying what the CPU is: registers, address width, byte order, PC rule (§6.2); `Description` in the code. |
| **data slot** | One value of a `.WORD`/`.LONG`/`.QUAD`/`.ADDR` line, of that directive's width (§4). |
| **directive** | A source line that tells the assembler something (`.ORG`, `.EQU`, `.SECTION`, ...) rather than being an instruction (§4). |
| **encoding** | How one form of one instruction becomes bits: its format, its `set` values and which operand fills which field (§6.7). |
| **expression** | One or more terms added or subtracted (§3.1); an operand's number. |
| **field** | A named run of bits in an instruction (§6.3). |
| **form** | An instruction's operand modes in order, joined by `", "`: `""`, `"reg, [reg + imm]"`. An encoding is looked up by mnemonic and form (§6.5). |
| **format** | A whole instruction layout: a size and every field, some bits possibly unused (§6.4). |
| **immediate** | The addressing mode of a constant operand (`imm`); not any expression. |
| **label** | A name for the location counter's value where it's defined. |
| **location counter** | The current address (GAS's `.`): where the next line goes. Each section has its own. |
| **elf** | A machine file's optional block of ELF settings: `e_machine`, class, relocation format and types (§6.2); `Elf` in the code. |
| **machine** | A target CPU as a machine file describes it, in `machines/` and chosen with `-m`; in the code, `Machine` is everything but the encodings: `cpuName`, `Description` and `Elf` (§6). |
| **mnemonic** | An instruction's name as written (`MOV`); not its numeric opcode. |
| **mode set** (family) | A group of instructions sharing their encodings, differing in `set` values (§6.6). |
| **named section** | A section opened by `.SECTION`/`.TEXT`/`.DATA`/`.BSS`, laid out after the absolute content (§5). |
| **opcode** | The numeric bits that select an instruction (usually a `con` or `set` field); not its name. |
| **operand** | One comma-separated part of an instruction as written; `op1`, `op2`, ... count them in Intel order (§3.4). An AT&T scaled index is one operand with two parts. |
| **pcrel** | A field holding a distance from the PC, measured as `description.relOffset` says (§6.2). |
| **register indirect** | The mode `[reg]`: the value at the address a register holds. |
| **relative indirect** | The mode `[[pc + imm]]`: the value at the address stored at PC + offset. |
| **relocation** | A field or data slot the linker fills in, because its value depends on where a symbol ends up (§8.4). |
| **section** | A contiguous run of lines with its own location counter; absolute or named (§5). |
| **statement** | One source line's content: a label, a directive, an instruction or data. |
| **symbol** | A name with a value: a label, an `.EQU`/`.SET` constant, or an `.EXTERN` name. |
| **term** | One added or subtracted part of an expression: a number or a name (§3.1). |
| **writer** | The code producing one output format from the BOM (§8). |
| **fact** | What ptasm works out from a form's semantics: registers used and defined, operand roles, control flow, loads and stores, side effects (§6.9). |
| **layer** | One of the machine file's levels: the machine file today; the system and board files planned (§6.1). |
| **model** | A named variant of a CPU inside its machine file, chosen by `defaultModel` or `--model` (§6.1). |
| **pseudo-instruction** | A mnemonic the machine file defines as the instructions it becomes (`becomes`, §6.11). |
| **register list** | A machine file's `registers`: names for its registers, their widths, roles and spaces (§6.1). |
| **semantics** | What an instruction does, written in the machine file as micro-operations (`sem`, §6.9). |

## 13. Retired requirement IDs

A requirement ID is never reused. One taken out of the sections above
is listed here with what replaced it, so a record that cites it still
finds it. None yet.
