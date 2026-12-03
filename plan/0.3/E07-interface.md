# 0.3:E7: The assembler's interface: its command line and machine files

**Status:** Assigned (2026-12-02) -- from SPEC's formalisation with the user (0.2:E14.T6)

## Goal

ptasm's command line safe to use in a build that must not change unseen: no silent
default that assembles for the wrong CPU, and every default a build relies on stated
where the build can see it.

## Tickets

- T1: Settings: a default for every option -- Assigned (2026-12-02) -- the user's design (0.2:E14.T6's command-line questionnaire); a design conversation before code; for 0.3.1

## Addenda

### A1: A machine file's format version

**Status:** Assigned (2026-12-02) -- the user, for 0.3.1 (0.2:E14.T6's machine-file questionnaire)

A top-level `"format": N`, optional until 1.0, so a file written for a later ptasm says
"needs ptasm X or later" rather than failing on its new keys one by one (an unknown key
stays an error, the user, 2026-12-02). The numbering is settled with 0.6:E1.T1's review of
the language.

### A2: `.option push` and `.option pop`

**Status:** Assigned (2026-12-02) -- the user, for 0.3 (0.2:E14.T6, grilling session 2)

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

### A3: Fatal, error and warning in the code

**Status:** Assigned (2026-12-02) -- the user, for 0.3.1 (0.2:E14.T6, grilling session 3)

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
  trace becomes 6 or 7 is part of the design. JSON gains the number beside its
  `severity`; SARIF keeps its own levels (error, warning, note), notice as `note`; the
  text format's words stay GCC's.
- A fatal problem always exits 1, `-w` or not; no per-warning switches.
- The safety manual names `--fatal-warnings` for a qualified build (AoU-9).
