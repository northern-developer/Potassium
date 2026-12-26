# 0.3:E7: The assembler's interface: its command line and machine files

**Status:** Completed (2026-12-04) -- A1, T1, A3, A2 and A4

## Goal

ptasm's command line safe to use in a build that must not change unseen: no silent
default that assembles for the wrong CPU, and every default a build relies on stated
where the build can see it.

## Tickets

- T1: Settings: a default for every option -- Completed (2026-12-03) -- the user's design (0.2:E14.T6's command-line questionnaire), agreed in a grilling session of four rounds, built
- E7.T73: libptasm's API documentation: a front page, its name, every shared header -- Completed (2026-12-22) -- a front page, the name libptasm, the shared headers, paths from the source tree
- E7.T74: Every libptasm type in the ptasm namespace -- Assigned (2026-12-24) -- for 0.3.5: every type moved in one change

## Where it stands (2026-12-04)

Done, each committed after `scripts/verify.sh` and lint of the changed C++, in this
order: A1 (`ba11caa`; the shipped machine files say `"format": 1` in `f471618`), T1
(`5a3897d`), A3 (`402835a`), A2 (`9e5e71a`), A4 (added and built 2026-12-04). E7 is
complete. Nothing pushed; 0.3.1 isn't released.

Next: 0.3.1 goes on with E1.T1, the system layer, designed with the user
(2026-12-04); its Ticket has the decisions and the order of work.

Not yet recorded elsewhere:
- A run that changes the settings (`--<option>-default`, `-default-clear`) or shows
  them (`--show-defaults`) prints its problems as plain text on stderr, not through
  the diagnostics, so `--diagnostics-format` doesn't apply to it; a run that assembles
  reports the settings file's problems through the diagnostics. Consistent enough for
  0.3.1; for 0.6's review of the command line.
- `--defsym` given twice is a `system` problem, so it now reads `fatal error:` (A3's
  record says why).
- The `-default` forms are hidden from `--help`'s option list and described once in
  its footer (T1's decision 10); the man page's SETTINGS section is SPEC §1.1.

## Addenda

### A1: A machine file's format version

**Status:** Completed (2026-12-03) -- `"format": N`, checked before the file's other keys

- **Type:** change
- **Requirements:** SPEC-MF-94 (added); SPEC-MF-14 (changed)
- **Verified by:** test_machine_file
- **Released in:** 0.3.1

A top-level `"format": N`, optional until 1.0, so a file written for a later ptasm says
"needs ptasm X or later" rather than failing on its new keys one by one (an unknown key
stays an error, the user, 2026-12-02). The numbering is settled with 0.6:E1.T1's review of
the language.

Built (2026-12-03): a whole number from 1; this ptasm reads format 1
(`kMachineFileFormat`). Each file's own, like `$schema`: checked as each file is read,
an included file's at that file, before its includes and keys, and then dropped, so the
machine as loaded (and its identity hash) never holds it. A later format, or a value
that isn't a whole number from 1, is a fatal problem. `cpu_schema.json` allows 1 only,
so an editor with an older schema flags a later file too. Not a key of a model. The
shipped machine files don't write it yet; optional until 1.0.

### A2: `.option push` and `.option pop`

**Status:** Completed (2026-12-04) -- `push` saves `pic`'s state, `pop` restores it

- **Type:** change
- **Requirements:** SPEC-DIR-47 (added); SPEC-DIR-34 (changed)
- **Verified by:** test_elf
- **Released in:** 0.3.1

GNU as's and llvm-mc's RISC-V `.option push` saves the options in force (`pic`, and
`relax`, which ptasm doesn't use) and `.option pop` restores them, so code can switch to
position-independent code for a block and back. ptasm reads `.option pic` and `.option
nopic` from their line on (SPEC-DIR-33), and they toggle `isPic()` as the source changes
them; `push` and `pop` are an error today. The specification:

- `.option push`: the state of `.option pic`/`nopic` (and the accepted `norelax`) is
  pushed on a stack; nothing else changes.
- `.option pop`: the last pushed state is restored, so `isPic()` reads it from the next
  line; a `pop` with nothing pushed is an error, as in GNU as.
- An unpopped `push` at the end of the source is no error (GNU as's behaviour, to check
  against both references).
- Tests: a `push`, `.option pic`, `la`, `pop`, `la` sequence against GNU as and llvm-mc's
  relocations; `pop` without `push`.

Built (2026-12-04): checked first against GNU as 2.45.50 (`riscv64-unknown-elf-as`) and
llvm-mc 20: both accept an unpopped `push` silently, and both reject a `pop` with nothing
pushed with the same words, ".option pop with no .option push", which ptasm uses too.
A new `directive::OptionStack` (push or pop) beside `directive::Pic`; the Assembler keeps
the pushed states, so `--pic` is what a `push` saves when the source hasn't set one. The
`.option` error now lists `push` and `pop`. Checked through the CLI: the `push`/`pic`/`la`/
`pop`/`la` sequence gives llvm-mc's relocations (GOT_HI20, then PCREL_HI20).

### A3: Fatal, error and warning in the code

**Status:** Completed (2026-12-03) -- the levels, their RFC 5424 numbers, notes and `--fatal-warnings`

- **Type:** change
- **Requirements:** SPEC-DIAG-14, SPEC-DIAG-15, SPEC-CLI-42 (added); SPEC-DIAG-1, SPEC-DIAG-6, SPEC-DIAG-8, SPEC-DIAG-11, SPEC-DIAG-12, SPEC-DIAG-13, SPEC-CLI-36, SPEC-CLI-38 (changed)
- **Verified by:** test_diagnostics; test_cli; test_source; test_errors; test_encoding; test_examples; cli-options; cli-errors-block-output
- **Released in:** 0.3.1

SPEC-DIAG-13 (0.2.5) defines the three levels; this makes the code say them:
- **`--fatal-warnings`**, GNU as's name: any warning is an error, nothing is written, the
  run exits 1. With `-w` it is a command-line error naming both (they contradict). A
  candidate default for 0.3's settings file (T1).
- **The text format** writes GCC's `fatal error:` for a fatal problem (now `error:`).
- **JSON and SARIF** name the level: JSON's `severity` `fatal`; SARIF's `level` stays
  `error` (its levels are error, warning, note), the kind in a property.
- **The Syslog protocol's severities** (RFC 5424, the user, 2026-12-02), numbered in
  every format, so a log collector reads ptasm's messages as it reads any other:

  | RFC 5424 | Severity | ptasm's level |
  |---|---|---|
  | 2 | Critical | fatal error |
  | 3 | Error | error |
  | 4 | Warning | warning |
  | 5 | Notice | notice: new, a normal but noteworthy condition that doesn't change the output (a candidate: a settings default used, T1) |

  0, 1, 6 and 7 (Emergency, Alert, Informational, Debug) aren't used; whether `-v`'s
  trace becomes 6 or 7 was part of the design (below). JSON gains the number beside its
  `severity`; SARIF keeps its own levels (error, warning, note), notice as `note`; the
  text format's words stay GCC's.
- A fatal problem always exits 1, `-w` or not; no per-warning switches.
- The safety manual names `--fatal-warnings` for a qualified build (AoU-9).

**The notice level** (the user, 2026-12-03, a grilling session after T1's):
- **A notice is GCC's `note:`**: information explaining another message, never
  changing the output. Text writes `note:` (no number: GCC's words only); JSON's
  `severity` is `notice`; SARIF's `level` is `note`. Every JSON message carries
  `"syslog": N` (2 fatal, 3 error, 4 warning, 5 notice), and every SARIF result the same
  key in its `properties`.
- **A note follows the message it explains**, in its sorted place; it has no category of
  its own, isn't counted in the summary line, and never changes the exit status, with
  or without `-w` or `--fatal-warnings`.
- **The first notes:** `first defined here` for a duplicate label or an `.EQU`
  redefinition; `MOV accepts: ...`, moved out of the error's text; `included from
  a.asm:3`, one per level of `.include`. The golden files regenerated through the CLI.
- **Unchanged:** T1's default-used message stays one warning; `-v` stays plain debug
  output outside the diagnostics, so RFC 5424's 0, 1, 6 and 7 stay unused.

Built (2026-12-03): `Level` (fatal 2, error 3, warning 4, note 5) replaces the
error-or-warning flag; the `fatal` and `system` categories are fatal, as SPEC §9.1's
table already said. A note is attached to the message it explains
(`Diagnostics::note`), and an included file's line gets its `included from` notes when
messages are flushed, from the `.include` line each file was read at
(`SourceMap::includedAt`). Under `--fatal-warnings` a warning becomes an error marked
` [--fatal-warnings]`, as GCC marks `[-Werror]`. A `--defsym` given twice is a `system`
problem, so it now reads `fatal error:`; the run does stop with nothing written, as a
fatal problem's does.

### A4: A machine file's source extensions

**Status:** Completed (2026-12-04) -- `syntaxes.<syntax>.extensions`; RV32I and OR1K read `.s` as Intel

- **Type:** change
- **Requirements:** SPEC-MF-95 (added); SPEC-CLI-8, SPEC-SRC-2 (changed)
- **Verified by:** test_cli
- **Released in:** 0.3.1

Without `-s`, a `.s` file is read as AT&T and anything else as Intel (SPEC-CLI-8). That
suits x86, but RISC-V's and OR1K's GNU syntax (`lw a1, 4(a0)`, `l.lwz r3, 4(r4)`) is what
ptasm reads as `intel`, so their compilers' `.s` output needs `-s intel` today. Decided
with the user (2026-12-04):

- **Where:** an optional `extensions` list under each syntax in the machine file's
  `syntaxes` block, without the dot: RV32I and OR1K give `"intel": { "extensions":
  ["s", "asm"] }`. An extension listed under two syntaxes is an error in the machine file.
- **Precedence:** `-s` (but `auto`), then the settings file's `syntax` default, then the
  machine file's extensions, then today's rule, which still applies to an extension the
  machine file doesn't name, and to a machine file without the key.
- **Case-sensitive**, as GCC: `.S` (a source for the C preprocessor) and `.s` are
  different extensions; a machine file lists `S` only if it wants it.
- The syntax is chosen today before the machine is loaded (`resolveSyntax` in
  `src/cli/Cli.cpp`); the machine's extensions move that choice after loading.
- Tests: RV32I's `.s` read as Intel without `-s`; `-s att` and the settings default still
  beat it; an extension under two syntaxes; an unnamed extension keeps today's rule.

Built (2026-12-04): `SyntaxTables::extensions` (extension to syntax), read from each
syntax's `extensions`; one listed under both is a problem where the second is read, so
an included file's list and the including file's must agree. `Options::syntaxGiven` is
set by `-s` or the settings file's `syntax` (but `auto`); `sourceSyntax` then chooses,
and `main` calls it once the machine is loaded. The settings file applies only without
`-m` (T1), so its `syntax` beats the machine's only there. The tests that pass
`-s intel` for GCC's output keep it: still right, and independent of the machine file.
