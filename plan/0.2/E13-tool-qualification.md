# 0.2:E13: Support for tool qualification

**Status:** Completed for 0.2.5 (2026-12-02) -- every Addendum and Ticket done, A8 (the API documentation) included, but T4's tool, `isa_random.py` for any machine file, left with 0.3. Approved by the user, 2026-12-01.

## Goal

Everything a partner needs to qualify ptasm as a software tool under
ISO 26262-8 clause 11, written and generated in ptasm itself: what it
does (SPEC with requirement IDs), how it is meant to be used (the safety
manual), what is known to be wrong with it (the known defects), what it
is built from (the tool report), and a way to check it in the partner's
own setup (the validation kit). ptasm's documents say it is *designed to
support* qualification, never that it is certified or compliant; the
standards are cited by clause, never copied.

The goal for 0.2.5: generate or create all of
the specification and documentation this needs. The documents a
partner reads are public, in `docs/`; this plan's Ticket files stay
local.

The build order follows the dependencies: A1 and A2 wait on nothing; T1
needs A1; A3 needs T1; T3 needs T2 and A2.

## Tickets

- T1: The safety manual (assumptions of use) -- Completed (2026-12-01) -- `docs/SAFETY_MANUAL.md`, thirteen assumptions of use
- T2: Requirement IDs in SPEC -- Completed (2026-12-02) -- 325 IDs in 13 areas: 321 tested, 4 by inspection; `spec-trace` checks it.
- T3: The validation kit -- Completed (2026-12-02) -- `scripts/validate.py`, `tests/test_validate.py` (`validate-kit`).
- T4: Custom CPUs: where error detection comes from -- In progress (2026-12-02) -- the guidance done; `isa_random.py` for any machine file left, with 0.3.

## Addenda

### A1: Known defects

**Status:** Completed (2026-12-01) -- eleven defects reached a release: six wrong-output,
one undefined behaviour, two diagnostic, two build. Issues 1-36 were all fixed before
0.1.1; the fixes during 0.2.3's and 0.2.4's work whose code no release had (issue 44,
the listing's labels, `_` in an address part) aren't listed. Their versions were
checked in the published release tags.

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

`docs/KNOWN_DEFECTS.md`: one entry per defect that reached a release:
wrong output (bytes, relocations, symbols) or a diagnostic only, the
versions affected (from the release tags), the fix and a workaround.
Rebuilt from the issue logs, CHANGELOG's "Fixed" sections and git; from
now on, every fix adds an entry. Findings that never reached a release
(lint, sanitizers before a release) are left out.

### A2: The tool report and an SBOM

**Status:** Completed (2026-12-01) -- `TOOLS.md` and a generated CycloneDX SBOM. Writing
it showed that each shipped CPU has one reference assembler, not two, and that RV32I's
and OR1K's round trips share GNU Binutils' opcode tables with their reference: input
for A3 and T3.

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** sbom-in-sync
- **Released in:** 0.2.5

`docs/qualification/TOOLS.md`: the tools ptasm is built and checked
with (the compiler, CMake, ANTLR 4 and its runtime, the CPM packages,
Python, and the reference tools: GNU as, llvm-mc, the disassemblers),
each with its version, its use, whether an error in it could reach
ptasm's output, and how that would be caught. An SBOM (ISO/SAE 21434)
goes with it.

### A3: The TCL analysis

**Status:** Completed (2026-12-01) -- four use cases (a shipped CPU with and without the
round trip, a custom CPU, reading only). The round trip supports TD1 for instruction
encodings only; relocations, data and symbols need detection of their own, which T3
should add (comparing relocations and symbols with the reference on the user's objects).

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

`docs/qualification/TCL-ANALYSIS.md`, a starting point a partner copies
and finishes: tool impact and error detection for a shipped CPU with
the round-trip check run on the partner's own objects (TD1, so TCL1);
the same without it; and a custom CPU (T4).

### A4: Release integrity

**Status:** Completed (2026-12-02) -- tags signed with the existing GitHub SSH key, git's SSH signing; 0.2.5's tag is the first.

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

The public key in `docs/qualification/allowed_signers`; verifying a tag and building
the same ptasm again in `docs/GETTING_STARTED.md`. Signing and verifying were tried in a
scratch repository (2026-12-02). For GitHub's "Verified", the user adds the key to the
account as a signing key.

Signed release tags, how to verify them (`docs/GETTING_STARTED.md`),
and reproducible-build notes: the compiler and flags; the output is
already deterministic (`example-checks-*`).

### A5: ptasm's identity in its output

**Status:** Completed (2026-12-02) -- on by default, `--no-ident` to leave it out.

- **Type:** change
- **Requirements:** SPEC-CLI-21 (added), SPEC-ELF-4 (changed), SPEC-DIR-38 (changed)
- **Verified by:** ident-rv32i; test_elf
- **Released in:** 0.2.5

`ptasm <version>` in every ELF object's `.comment`, so a partner's
configuration management knows which ptasm made each object; on by
default, with `--no-ident` to leave it out, for
comparing objects with GNU as's and llvm-mc's (which add nothing). An
Output change in 0.2.5. The golden files and reference comparisons use
`--no-ident`, so a version change doesn't change them; one test checks
the default against the build's version.

### A6: Changes that alter output, marked

**Status:** Completed (2026-12-02) -- an "Output changes" section first in each release
of `CHANGELOG.md`, back-filled to 0.1.2 from the Fixed and Changed sections and A1.

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

CHANGELOG marks every change that can alter output bytes, apart from
new features and diagnostics, so a partner knows when to re-evaluate
the tool; back-filled for the published releases from A1.

### A7: A defect-reporting channel

**Status:** Completed (2026-12-02) -- `SECURITY.md`: GitHub issues, and GitHub's private vulnerability reporting; no email. The user turns the private reporting on in the repository's settings.

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

`SECURITY.md` and an issue route (ISO/SAE 21434; ASPICE SUP.9).

### A8: API documentation (Doxygen)

**Status:** Completed (2026-12-02) -- moved from 0.6:E1.A3 by the user, for 0.2.5; libptasm's headers only for now

- **Type:** change
- **Requirements:** none: documentation of the code, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

The detailed design as a generated document (Automotive SPICE's SWE.3):
Doxygen for `libptasm`'s public headers, the library the writers link
(`ptsim`, `ptllvm`, `ptbsp`). The `docs` preset exists; a `Doxyfile` is
added, its output generated, not checked in. A header without a comment
on each public declaration fails the build of the `docs` target
(`WARN_AS_ERROR`), so the documents can't drift from the interfaces.

**Done:** the `docs` target is cpp-library's (its Doxyfile template already warns on
undocumented declarations and fails on warnings); `DOCS_OPTIONS` narrows its input to
`include/ptasm/cpu/` and `Diagnostics.h`, libptasm's interface. The 346 declarations
there are documented: most had a plain `//` comment, converted to Doxygen's `///` or
`///<`, the rest written; a `///` block right after a `///<` line needs a blank line
before it, or Doxygen joins them. `verify.sh --release` builds the target. The theme it
fetches (doxygen-awesome-css 2.5.0, MIT) is in the SBOM. The assembler's own headers
(about 500 declarations) are left for later.

**Diagrams** (the user's question, 2026-12-02): Graphviz is installed, so Doxygen can
draw graphs; an instruction format drawn as a Graphviz table, from `--dump-forms`, works
and embeds as inline SVG. Findings in the wish list, under the studio.
