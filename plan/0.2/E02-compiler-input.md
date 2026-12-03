# 0.2:E2: Real compiler input

**Status:** Completed (0.2.4), 2026-11-30 -- T1, T2 and every Addendum done but A4 (moved to the wish list)

## Goal

Assemble what compilers write: GCC's directives and pseudo-instructions, fuller expressions, and the relocations shared libraries need.

## Tickets

- T1: GAS input -- assemble real compiler output -- Completed (0.2.3), 2026-11-22 -- design agreed with the user 2026-11-20 (see Design); the done-when met 2026-11-21 (step 3), `.eh_frame` compared too since E4.T3.
- T2: A CPU's own assembly syntax -- Completed (0.2.3), 2026-11-22 -- designed and agreed 2026-11-21 (below), worked together with E3.T1. Every done-when point met; the backtrace with LLDB under QEMU, not GDB (below).

## Addenda

### A1: Multiplication and parentheses in expressions

**Status:** Completed (0.2.3), 2026-11-21: `formula`, as the user decided (below).

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_errors
- **Released in:** 0.2.3

**Tested (2026-11-21), GNU as 2.46 (x86-64) and llvm-mc 21: they agree**
on every case: `2*3+4` 10, `(2+3)*4` 20, `10/3` 3, `-10/3` -3 (toward
zero), `7%3` 1, `1<<4` 16, `256>>2` 64, `6^3` 5, `~0` -1, `-(5)` -5,
`(end-start)*2` a constant -- and GNU as's precedence, not C's:
`* / % << >>` highest, then `| & ^ !`, then `+ -` (and the comparisons),
then `&& ||`, each level left to right (`2+3*4-1` 13, `1+2<<3` 17,
`8|1&2` 0). So ptasm follows it (the user's rule).

**Decided:** option 1 of the two put to them --
a term may carry a computed part, evaluated when its names are known; a
label may still appear only additively -- under **a new name, so a CPU's
writer knows what they are getting**: **`formula`** (approved by the user
2026-11-21) -- a value computed with operators,
evaluated once its names are known.

**Tested further (2026-11-21), both again agreeing** but where noted:
comparisons are -1 when true (`1==1`, `2<3`, `1+2==3`), `1<2==1` 0 (left
to right); `&&`, `||` and unary `!` give 1/0; `>>` is logical (`-16>>2`
is `0x3ffffffffffffffc`); binary `!` is or-not (`5!2` -3); `-7/2` -3,
`-7%2` -1, `7%-2` 1; `- -16` 16; `(msg+4)` an address (a relocation),
`(msg+4)-msg` 4, `msg*2` an error in both. **They differ** on division
by zero (GNU as 1, llvm-mc an error) and on shifts by 64 or more or a
negative count (GNU as warns, llvm-mc takes the count modulo 64): ptasm
makes both errors. And llvm-mc's Intel parser drops the scale of a
constant defined later (`[rbp + N*4]`, `N` 3 after it: `rbp+3`), where
GNU as and ptasm take 12 -- with a 32-bit displacement in GNU as, an
8-bit one in ptasm, which sizes forward constants as llvm-mc does
(E2.A2).

**What was built.** The source grammar's `expression` is GNU as's, its
levels as alternatives in order; Intel's `addressTerm` takes an
`addressFormula` (levels 1-2, or parentheses). `AsmParser::collectTerms`
keeps a top-level sum of names and numbers as the operand's terms,
flipping signs through `-` and parentheses; any other part becomes a
`Formula` tree, defined as a constant (`formula@N`, a name no source
can write) by a `.EQU` statement just before the line, once per parse
node. That reuses E2.A2's deferred constants: a formula is worked out
at once, after pass 1 when it names something later, and again at each
reflow when it names labels (`Assembler::formulaValue`, which counts
each section's labels so only a cancelling difference passes). `Term`
and the Bom are unchanged; `getBom` drops the formulas' constants, so
no output shows them. Tests: `tests/compiler/formulas.s` (AT&T, data,
immediates, displacements, later names, relaxation) and
`formulas-intel.s`, against llvm-mc; the errors and the forward scale in
`test_errors.cpp`.

### A2: Forward references in `.EQU`/`.ORG`/`.ALIGN`/`.SPACE`

**Status:** Completed (0.2.3), 2026-11-21: `.equ` and `.space` deferred, as the user decided (below); `.org` stays an error (the wish list), `.align` one too (as both assemblers).

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** compiler-deferred-amd64; test_errors
- **Released in:** 0.2.3

**Tested (2026-11-21), GNU as 2.46 and llvm-mc 21:** `.equ N, M+1` before
`M` is defined: both 6; `.equ SIZE, end-start` before the labels: both 3;
`.space N` before `N`: both allow it; `.balign A` before `A`: both an
error (as ptasm is). They differ on `.org P` before `P`: GNU as warns
"symbol undefined; zero assumed", llvm-mc resolves it -- put to the user.
So ptasm is to allow a forward reference in `.equ` and `.space`, keep it
an error in `.align`/`.p2align`/`.balign`, and wait on `.org`.

**Decided:** both, as recommended: `.equ`
evaluated once its names are known; a `.space` whose size isn't known in
pass 1 sized by the re-layout, which then runs for every machine file
whenever such a line exists. `.org` to a later value stays an error;
llvm-mc's reading is on the wish list. And generally: **the static
values were pre-relaxation features; where a value can be handled
deferred now, it should be.**

**What was built (2026-11-21).** `Assembler::run(Equ)` defers a constant
naming something unknown (`SymbolTable::markDeferred`, a placeholder 0 so
it is a constant to every check), resolved in rounds after pass 1
(`resolveLater`; one depending on itself is an error); a constant naming
labels is re-evaluated at each reflow and after the sections are placed
(`reevaluateLayoutEqus`) -- which also fixes `SIZE .EQU end - start`
going stale when relaxation moved `end`. A deferred `.space` is placed
empty with a rule (`PaddingRule::space`) the reflow sizes, and makes
relaxation run whatever the machine file (alignment padding after it
kept, even empty, to follow). Constants: pass 1 leaves a deferred one
unknown (`constantSum`); relaxation's first pass gives such a line its
smallest form (`Reach::optimistic`), later passes the values as the
layout now gives them (`constantsNow`, label differences included), so
sizes then only grow -- as llvm-mc's do, where GNU as takes the large
form (they differ; llvm-mc is the reference for clang's output, decision
2). The grammar reads GAS's `.equ name, expr` and `.set name, expr`.
Tests: `tests/compiler/deferred.s` against llvm-mc
(`compiler-deferred-amd64`); SAP-1's deferred `.SPACE` and a cycle
(`test_errors.cpp`).

### A3: `.ALIGN` padding with NOPs

**Status:** Completed (0.2.3), 2026-11-21: a machine file's `"nops"`, a
NOP of each length from 1 byte (AMD64's measured from llvm-mc 21: one
instruction up to 15 bytes, then the longest and the rest);
`.p2align`/`.ALIGN` with no fill pads a code section with the longest
that fits, repeatedly, as llvm-mc does (the user's rule: follow GNU as
and llvm-mc where they agree -- both pad code with NOPs). Also then:
zeros in `.bss` are reserved space, and a `.p2align` fill of 0 is.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.3

Needs the cpu.json to say what a NOP is.

### A4: Addressing-mode decidability

**Status:** Dropped (2026-11-23) -- moved to the wish list

Whether equivalent Intel and AT&T operands always map to the same mode; fixed if a real case appears.

### A5: GOT access to shared-library data

**Status:** Completed (0.2.4), 2026-11-25 -- for 0.2.4

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** link-pic-or1k; link-pic-rv32i; link-shared-amd64
- **Released in:** 0.2.4

`R_X86_64_GOTPCREL`: a PIE can't reach a library variable through `PC32` or `PLT32`.

Also from the survey of existing CPUs, 2026-11-17: in position-independent code, a machine file can name
the relocation that replaces each ordinary one (SPARC's `elf.pic`), so
the same source assembles for PIC with `-fPIC`'s relocations.

**Done (2026-11-24):** tested first with both assemblers on each CPU;
they agree that a relocation through the GOT is written even to a label
in its own section and names the symbol itself, even a local one
(`.Lx@GOTPCREL`, `%got_pcrel_hi(.Lx)`: `.Lx`, not `.text + off`), which
ptasm didn't do; that is `elf.gotRelocations` (RISC-V `[20]`, AMD64
`[41, 42]`). OR1K's GNU as, its only reference, writes its GOT's
against a local label's section, so OR1K lists none.

- AMD64: clang's `-fPIC` and `-fPIE` output already matched llvm-mc's;
  `-fno-plt` writes `call *x@GOTPCREL(%rip)`, and there was no `call`
  or `jmp` through memory at all. Now every memory shape (`ff /2`, `ff
  /4`), and the GOT form's own field takes `@gotpcrel` as
  `R_X86_64_GOTPCRELX` (41; `movq`'s is `REX_GOTPCRELX`, 42): a field
  part on a `pcrel` field (`parts` was `addr`-only). Tests:
  `compiler-pic-*`, `compiler-noplt-*` (the survey plus `pic.c`, AT&T
  and Intel), the forms test's new lines, and `link-shared-amd64`:
  clang's `-fPIC` and `-fPIC -fno-plt` code for `tests/link/program.c`,
  AT&T and Intel, assembled by ptasm, linked into a shared library that
  a PIE loads, and run, as the C compiler's own object is.
  - Where the two references stand on `@GOTPCREL` (GNU as 2.46, llvm-mc
    21). They agree: `movq` into any register, `addq`, `cmpq` and `testq`
    are `REX_GOTPCRELX` (42); `movl`, `call *` and `jmp *` are
    `GOTPCRELX` (41); `.long x@GOTPCREL` is `GOTPCREL` (9). They differ
    where clang never writes it: `leaq x@GOTPCREL(%rip)` (GNU as 9,
    llvm-mc 42), `pushq x@GOTPCREL(%rip)` (GNU as 41, llvm-mc 9),
    `x@GOTPCREL+4(%rip)` (GNU as 42, llvm-mc 9, both addend 0), `.quad
    x@GOTPCREL` (GNU as `GOTPCREL64`, llvm-mc an error). AMD64.json has
    only the forms clang writes (`movq`, `call *`, `jmp *`); the others
    the two agree on are known gaps (docs/cpus/AMD64.md).
  - The type of a `call *`/`jmp *` through the GOT could instead be an
    `elf.relocations` key by the field's target (`pcrel32:call:@gotpcrel`).
    It isn't, because the field is the memory operand's displacement, not
    the call's target, so `target: call` would misstate it; a part on its
    own field says what it is.
- OR1K: GCC's `-fPIC` parts as field parts, each with GNU as's type
  (`gotpchi` 12, `gotpclo` 13, `got` 14, `plt` 15, `gotoffhi` 16,
  `gotofflo` 17 and, in a store, 40, `gotoffha` 36), on every instruction
  GNU as takes them on (a store only `gotofflo`). GCC finds the GOT with
  `l.jal 8`, which OR1K's GNU as reads as a distance (`0x04000002`, no
  relocation) where ptasm read an address; RISC-V's GNU as reads `jal
  x0, 8` as the address 8 (llvm-mc as a distance), so it is a field key,
  `"distance": true` on `n26`. `plt(x)` to a label in its own section is
  resolved, as GNU as resolves it. `gotha`/`gotlo` (`-mcmodel=large`) left
  out. Test: `gcc-pic-or1k-*` (the survey plus `pic.c`).
- RV32I: `auipc rd, %got_pcrel_hi(x)` (clang's form) with `%pcrel_lo`
  paired to it: `pairedWith` may now list parts.
- RISC-V's `.option pic`: GCC's `-fPIC` starts with it, and after it GNU
  as and llvm-mc both make `la` the GOT's (`auipc` `%got_pcrel_hi` +
  `lw`); `.option nopic` goes back; GNU as's `-fpic` and llvm-mc's
  `-position-independent` set it from the start. How should the machine
  file say it? A `when` condition, `isPic()`, which any CPU's file may
  use as it chooses, set by `.option pic`/`nopic` and a `--pic` flag
  (the user, 2026-11-25: "Would a 'when' statement with a isPic allow
  the cpu dev to design for it?", then `--pic` chosen).
  **Done:** `.option pic`/`nopic` is a directive statement that pass 1
  applies in order, so a line's choice (and size) is fixed there;
  `isPic()` tests no operand, so its alternative applies to every form.
  RV32I's `LA` takes it after its constant alternatives. The references
  differ on `la` of a constant under PIC: a constant pass 1 knows is
  `li`'s instructions (llvm-mc's; GNU as goes through the GOT); one
  defined later goes through the GOT against `*ABS*` (GNU as's; llvm-mc
  leaves its `%got_pcrel_hi` unrelocated). GCC never writes either.
- RISC-V's `call f@plt`/`tail f@plt`, which both read as `call f`: an
  operand pattern's list may mix words and parts (the user, 2026-11-25:
  "Mix a part in a list"): `target:imm|local|reloc|@plt(local|reloc)`,
  one rule in `ptasmMachine.g4` (`patternWord` a list of `wordChoice`s);
  the expansion of `|` treats a part as one choice.
- Tests: `gcc-pic-rv32i-*` (GCC's `-fPIC` for the survey and `pic.c`
  against GNU as's objects, and linked, the executables; `calls`' objects
  differ only by E3.T1's known `lla` difference), `link-pic-rv32i` and
  `link-pic-or1k` (GCC's `-fPIC` code for `tests/link/program.c`,
  assembled by ptasm, linked statically and run under QEMU), unit tests.
  GCC's `-fPIC` thread-local code (general-dynamic, `la.tls.gd`) stays out:
  local-exec only (E3.A11).
- The SPARC-style `elf.pic` map has no CPU here that needs it: AMD64's
  and OR1K's sources name the GOT themselves, and RISC-V's `la` changes
  instruction, not only relocation.
- Found on the way, not PIC: `.local x` + `.comm x,4,4`, which GCC writes
  for a zero-initialised static, is allocated at its line by llvm-mc (and
  ptasm) but at the end of `.bss` by GNU as; OR1K's GCC `-O0` output so
  differs. `pic.c` initialises its static, to keep this test to PIC.

**Follow-ups.** Two findings of this work:
code before any section directive follows GNU as and llvm-mc (`.text`
resumes the file's first section; SPEC §5), and a local `.comm`'s
place in `.bss` (GNU as's end of `.bss`, llvm-mc's and ptasm's line) is
on the wish list and in SPEC §11's known limitations.

### A6: `--defsym NAME=value`

**Status:** Completed (0.1.3), 2026-11-16: `--defsym` (repeatable); defining the name again in the source, as a label, `.EQU` or `.SET`, is "'X' is already defined by --defsym"; the same name twice, or a register name, is an error. Tests in `test_cli.cpp` and `test_errors.cpp`

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_cli; test_errors
- **Released in:** 0.1.3

Define a constant from the command line, as GAS's `--defsym` and NASM's `-D` do. The value is a number only, so the grammar is untouched; it defines a constant as `.EQU` does, seen in every pass; the same name defined again in the source is an error ("'X' is already defined by --defsym").

### A7: `.INCLUDE`

**Status:** Completed (0.2.3), 2026-11-22 -- for 0.2.3

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_source
- **Released in:** 0.2.3

Read another source file in place; diagnostics name the included file and line.

**Done:** tested with GNU as and llvm-mc first; they agree: the path as
written from the current directory, then each `-I` directory in order,
never the including file's own directory; a missing file is an error at
the `.include` line, and messages name the included file and its line.
ptasm's flag is `--include-dir DIR` (`-I` is `--isa`). `.include` lines
are spliced in before parsing (`expandIncludes`, `SourceMap`: each
line's file and line), the `.include` line kept as a directive that
does nothing, so the listing shows it with the included lines after.
Diagnostics translate a line through the map when printing; `-g`'s line
table names each included file (`DW_LNS_set_file`, checked by
`llvm-dwarfdump --verify`); `-MD` lists them. The map travels with the
Assembler, the Diagnostics and the writer's `DebugSource`, not the Bom.
A file including itself is an error. `test_source.cpp`,
`tests/fixtures/include/`.

### A8: A faster source parser

**Status:** Completed (0.2.3), 2026-11-20: the SLL half; 400 blocks of
the scaling test's code take 1.02 s, from 3.61 s, with identical output.
Its first half was superseded by E5.T4 (`becomes` compiled into macros)
the same day.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.3

Found by the release test `perf-scaling-rv32i` (0.2.2): ptasm is
linear, but slow per line, about 1.5 million instructions a line, 86%
of it in the ANTLR parse; 1,300 RV32I lines take 1.0 s, 0.35 s without
pseudo-instructions, because each pseudo-instruction line builds a new
lexer and parser for its expansion. Approved, both:

1. ~~Each expansion parsed once, as one stream before the source~~:
   superseded by E5.T4, under which expansions aren't parsed during
   assembly at all.
2. **ANTLR's two-stage prediction**: parse with `PredictionMode::SLL`
   first, falling back to `LL` only on a syntax error.

Measured with `tests/perf/scaling.py`.

### A9: `.space size, fill`

**Status:** Completed (0.2.3), 2026-11-22 -- found during E4.T3

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_source
- **Released in:** 0.2.3

**Done:** tested with GNU as and llvm-mc (x86-64). Both write the
fill's low byte (`0x1ff` is `ff`, -200 is `38`, 256 is `00`), a size 0
writes nothing, and a fill in `.bss` is ignored; GNU as warns where it
truncates or ignores, llvm-mc doesn't, so ptasm doesn't. A label as the
fill: GNU as takes it, llvm-mc refuses it ("expected absolute
expression"), so ptasm refuses it. A nonzero fill makes bytes; a size
known only later keeps its fill (`PaddingRule::fill`). SPEC §4.2;
`test_source.cpp`.

GNU as and llvm-mc take an optional fill byte, `.space 70, 0x90`;
ptasm's grammar has `.SPACE size` only, so it is a syntax error. Accept
the fill as both do, after testing their edge cases (a fill above 255,
a negative one) and following them where they agree, and document it
in SPEC §4.2.
