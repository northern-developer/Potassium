# 0.2:E2: Real compiler input

**Status:** Assigned

## Goal

Assemble what compilers write: GCC's directives and pseudo-instructions, fuller expressions, and the relocations shared libraries need.

## Tickets

- T1: GAS input -- assemble real compiler output -- Completed (0.2.3), 2026-11-22 -- design agreed with the user 2026-11-20 (see Design); the done-when met 2026-11-21 (step 3), `.eh_frame` compared too since E4.T3.
- T2: A CPU's own assembly syntax -- Completed (0.2.3), 2026-11-22 -- designed and agreed 2026-11-21 (below), worked together with E3.T1. Every done-when point met; the backtrace with LLDB under QEMU, not GDB (below).

## Addenda

### A1: Multiplication and parentheses in expressions

**Status:** Completed (0.2.3), 2026-11-21: `formula`, as the user decided (below).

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

Needs the cpu.json to say what a NOP is.

### A4: Addressing-mode decidability

**Status:** Dropped (2026-11-23) -- moved to the wish list

Whether equivalent Intel and AT&T operands always map to the same mode; fixed if a real case appears.

### A5: GOT access to shared-library data

**Status:** Assigned -- for 0.2.4

`R_X86_64_GOTPCREL`: a PIE can't reach a library variable through `PC32` or `PLT32`.

Also from the survey of existing CPUs, 2026-11-17: in position-independent code, a machine file can name
the relocation that replaces each ordinary one (SPARC's `elf.pic`), so
the same source assembles for PIC with `-fPIC`'s relocations.

### A6: `--defsym NAME=value`

**Status:** Completed (0.1.3), 2026-11-16: `--defsym` (repeatable); defining the name again in the source, as a label, `.EQU` or `.SET`, is "'X' is already defined by --defsym"; the same name twice, or a register name, is an error. Tests in `test_cli.cpp` and `test_errors.cpp`

Define a constant from the command line, as GAS's `--defsym` and NASM's `-D` do. The value is a number only, so the grammar is untouched; it defines a constant as `.EQU` does, seen in every pass; the same name defined again in the source is an error ("'X' is already defined by --defsym").

### A7: `.INCLUDE`

**Status:** Completed (0.2.3), 2026-11-22 -- for 0.2.3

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
