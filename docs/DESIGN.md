# ptasm design

What ptasm is for, the ideas it is built on, and how its parts fit
together, for anyone using it or describing a CPU for it. For the exact
rules, see `docs/SPEC.md`; for writing a machine file step by step,
`docs/USERS_GUIDE.md`; for the code, `docs/ARCHITECTURE.md`.

## 1. Purpose

ptasm ("potassium") is an assembler for CPUs that don't have one yet:
an invented teaching CPU, a CPU being designed, or a real one being
studied. The instruction set is data, not code: one JSON file (a
*machine file*, or *machine file*) describes a CPU, and the same assembler
serves every CPU described that way.

It is the first of a planned set of tools sharing that one description
(`ROADMAP.md`, Goals): the assembler (this); `ptsim`, which writes QEMU
and Renode CPU models; `ptbsp`, which writes board support and runtimes
(its first version, from 0.3.1: linker scripts, start-up code and trap
entry);
`ptllvm`, which writes an LLVM backend; and a Ghidra processor module.
So the machine file is designed to say what a CPU *is* and what each
instruction *does*, not just how an assembler should encode it.

LLVM is the toolchain these tools are built for and tested against
(clang, Rust and LLVM's other front ends, through `ptllvm`'s backend);
GCC and GNU binutils are an independent oracle, checked against but
not targeted.

## 2. Principles

1. **The CPU is data.** Adding a CPU means writing a machine file, never
   changing ptasm. Anything a real CPU needs that the format can't say
   is a gap in the format, closed for every CPU at once.
2. **No silent errors.** A value that doesn't fit its field, an address
   outside the CPU's address space or the output format's, an encoding
   the format can't hold: each is an error with its line, and a run
   with any error writes no output at all. A wrong byte is worse than
   no byte.
3. **Familiar source.** Source looks like what GNU `as` (GAS) and MASM
   users already write: Intel or AT&T syntax, or a CPU's own syntax as
   GAS writes it (RISC-V's `sw ra, 12(sp)`); GAS's directive names and
   behavior, as compilers write them; MASM-style listings. Where GNU as
   and llvm-mc agree, ptasm follows them; where ptasm differs, it says
   so. The aim is many CPUs, each with the best match among a few
   syntaxes, not every CPU's syntax to the letter: `docs/cpus/README.md`
   lists the differences.
4. **Real outputs, checked by real tools.** ELF objects link with `ld`
   and `ld.lld` and read with `objdump` and `readelf`; for the real
   targets (AMD64, i386, MSP430, RV32I, OpenRISC 1000), GCC's and
   clang's output assembles to the same object GNU as or llvm-mc
   makes, and programs are linked and run where an emulator or the host
   can run them.
5. **One concept, one word.** The same term means the same thing in the
   docs, the code and the messages (`docs/SPEC.md` §12, the glossary).

## 3. The model

A source line goes through five ideas on its way to bytes:

```
source line ──► operands ──► modes ──► form ──► encoding ──► bytes
"MOV R1, [R2 + 4]"           reg, [reg + imm]    format + fields
```

1. **Operands**, as written: `R1` and `[R2 + 4]`. Intel and AT&T
   spellings of the same operand become the same thing; AT&T's operand
   order is reversed into Intel order first.
2. **Modes**: each operand's shape, independent of the CPU -- `reg`,
   `imm`, `[reg + imm]`, `[pc + imm]`, a scaled index, and so on. A
   number is also classified: a constant (`imm`), an address in the
   line's own section (`local`), or an address in another section or
   an external symbol (`reloc`), which in an ELF object the linker
   fills in.
3. **Form**: the line's modes in order, `"reg, [reg + imm]"`. This is
   the key a machine file's encodings are looked up by, together with the
   mnemonic.
4. **Encoding**: the machine file's answer for that mnemonic and form: a
   *format* (the instruction's layout, as an ISA manual draws it) and
   what fills each *field* in it -- a constant, a value the instruction
   sets (its opcode), or a part of an operand.
5. **Bytes**: the fields written into the format, in the CPU's byte
   order, plus *relocations* for any field the linker must finish.

Because modes are the same for every CPU, a machine file never parses
source, and a source file never names a field. A register is written
`R<n>` or by its name in the machine file's register list (`rax`, `a0`,
`r9`); both are the same register.

## 4. The machine file

A machine file (a *machine file*) has three parts:

- **What the CPU is**: `description` (address width, byte order, the
  general registers, where PC-relative distances count from), the
  register list (`registers`: names, widths, parts of registers,
  register spaces such as OR1K's SPRs and RISC-V's CSRs, flags), and,
  optionally, `elf` (the ELF machine, class, relocation types, header
  flags, build attributes) and `abi` (the calling convention).
- **How its instructions are encoded**: `fields`, `formats`, `modes`,
  `operandSets`, `modeSets` and `instructions`, with `syntaxes` for the
  directives whose meaning differs by CPU and `nops` for padding. A
  *mode set* describes a family of instructions that share encodings
  and differ only in their opcode, so a regular ISA is a few families,
  not hundreds of rules; an irregular instruction lists its own `forms`.
  A *pseudo-instruction* (`becomes`) is written as the instructions it
  expands to.
- **What its instructions do**: each instruction's *semantics*
  (`sem`), in a small notation of micro-operations, from which ptasm
  works out facts every tool needs: the registers read and written, the
  control flow, loads and stores. The assembler doesn't need them; the
  other tools do, and ptasm checks them when the file loads.

A file may build on others: `include` reads other machine files first,
`replace` changes what they gave, and *models* (`models`,
`defaultModel`, `--model`) name variants of one CPU, such as RISC-V's
extensions. The system and board layers, what an emulator and board
support need beyond the instruction set, come with 0.3.

The file is checked completely when it loads: every name it refers to
exists, every bit of every instruction form is filled exactly once,
every constant fits, every semantics parses. A broken machine file is
reported before any source is read. `machines/machine_schema.json` checks
its structure too.

## 5. Source, sections and symbols

- **Syntaxes, one language.** Intel, AT&T and a CPU's own syntax
  differ only in how an instruction's operands are written;
  directives, labels, data and comments are shared.
- **Compiler output** is read as GNU as reads it: GAS's expressions,
  sections with flags, `.type` and `.size`, `.cfi_*` unwind
  directives, `.include`, position-independent code (`.option pic`,
  the GOT), build attributes.
- **Sections** follow GAS: `.TEXT`/`.DATA`/`.BSS`/`.SECTION` open named
  sections, each with its own location counter, laid out after any
  absolute content; `.ORG` starts an absolute section at a fixed
  address, for flat images and ROMs.
- **Symbols**: labels, constants (`N .EQU v`, fixed; `.SET`, and GAS's
  `.equ N, v`, redefinable, seen at that point in the file, as in GAS),
  `.GLOBAL` and `.EXTERN`.
  Labels may be used before they're defined.

## 6. Outputs

| Format | For |
|---|---|
| `bin` | A flat memory image: ROMs, simulators, boot code. |
| `hex`, `srec` | Intel HEX and Motorola S-records, for programmers and loaders; 32-bit addresses. |
| `elf` | A relocatable object, 32- or 64-bit, either byte order, for `ld`/`ld.lld`; the only format that can leave symbols to a linker. With `-g`, DWARF 5 line information; from `.cfi_*`, unwind tables. |
| listing (`-l`) | Every line with its address and bytes, then the sections and symbols, as MASM prints them. |

Every format is written from the same finished build (the *BOM*), so
they always agree on addresses and bytes. Each format with room for it
(ELF's `.comment` and DWARF producer, the S-record header, the listing)
names what made it: ptasm's version and commit, the machine, its model
and a hash of the machine as loaded; `--no-ident` leaves it out.

## 7. Diagnostics

Every message has a file, a line where there is one, and a category
that sets its level (`docs/SPEC.md` §9): *fatal* (ptasm can't go on
with that input), *error* (reported, and the run goes on to find the
rest) or *warning* (the output is still written). A run reports every
problem it finds, sorted, then writes nothing if any is fatal or an
error, and exits 1; as text, JSON or SARIF (`--diagnostics-format`).
`-w` turns machine file problems and missing encodings into warnings while a
machine file is being written, so a partial CPU can still be tried; a run
that left something out that way exits 2, never 0.

## 8. What ptasm is not (yet)

- Not a linker: `-f elf` leaves linking to `ld`.
- No source macros (`.macro`, `.rept`).
- No linker relaxation, and no TLS model but local-exec
  (`docs/SPEC.md` §11, with the other known limitations).
- `.ORG` and `.ALIGN` can't refer forward; values are at most 64 bits.
- GCC's `-g` line directives (`.file N`, `.loc`) aren't read: ptasm
  writes its own line information with `-g`.

## 9. Where to read next

| To | Read |
|---|---|
| see what ptasm must do, requirement by requirement | `docs/REQUIREMENTS.md`, then `docs/SPEC.md` |
| use the command line, directives, operand syntax | `docs/SPEC.md` §1-5 |
| describe a CPU | `docs/USERS_GUIDE.md`, then `docs/SPEC.md` §6-7 |
| see a real target | `docs/cpus/` and `machines/` |
| build and test ptasm | `docs/GETTING_STARTED.md` |
| change ptasm | `docs/ARCHITECTURE.md` |
| use ptasm where a tool must be qualified | `docs/SAFETY_MANUAL.md`, `docs/qualification/` |
