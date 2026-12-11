# 0.2:E14: The work products, by Automotive SPICE 4.0

**Status:** Completed for 0.2.5 (2026-12-02) -- approved by the user the same day; every Ticket and Addendum done, A7 and A8 added from the standards' clause lists

## Goal

The rest of 0.2.5's goal, "generate or create all the required specification and
documentation": beyond E13's tool-qualification set, the
documents Automotive SPICE 4.0's processes expect of a software project (SWE.1-6,
SUP.1, SUP.8-10, MAN.3), toward capability level 2; IEC 61508-3's T3 where it can;
ISO/SAE 21434 second. Eclipse S-CORE is the model for how such documents are kept in an
open-source project. Everything is public in `docs/`; each document says what it covers
and never claims compliance.

The build order: T1 first, so later documents build on true text; then T2, A1, T3, the
process documents (A2-A5), T5 and A6; T6 after T1, with the user; T4 last, once the
documents exist. The detailed design (SWE.3) is E13.A8, Doxygen.

## Tickets

- T1: The documents checked against the code -- Completed (2026-12-02) -- every document read against the code, its findings fixed or recorded; SPEC §7-8 left to their tests
- T2: Tool requirements, above SPEC -- Completed (2026-12-02) -- `docs/REQUIREMENTS.md`, REQ-1 to REQ-19; verify.sh passed
- T3: The verification strategy and report -- Completed (2026-12-02) -- `docs/VERIFICATION.md` and the report's generator; verify.sh passed; the first report comes with 0.2.5's release run
- T4: The compliance map -- Completed (2026-12-02) -- `docs/qualification/COMPLIANCE.md`, from the standards' clause lists; `scripts/compliance.py` (`compliance-map`)
- T5: The change record -- Completed (2026-12-02) -- the fields on every closed item of 0.2, `scripts/records.py`, `docs/qualification/CHANGES.md`
- T6: SPEC formalised with the user -- Completed (2026-12-02) -- five questionnaires and three grilling sessions with the user; their 0.2.5 changes made, the rest planned in 0.3:E7

## Addenda

### A1: The architecture traced

**Status:** Completed (2026-12-02) -- ARCHITECTURE §10: 13 elements, 5 interfaces;
`trace.py` checks every SPEC area implemented, every path existing, and every file
under `src/` (but the generated parsers) and `include/ptasm/` one element's source or
an interface's definition; 6 new self-tests. The last check goes past the plan: a new
source file fails `spec-trace` until ARCHITECTURE names it, so §2's drift found by
E14.T1 can't recur unseen.

- **Type:** change
- **Requirements:** ARCH-1 to ARCH-18 (added)
- **Verified by:** spec-trace; trace-self-test
- **Released in:** 0.2.5

SWE.2: `ARCHITECTURE.md`'s elements (the passes, the writers, the machine-file loader)
and interfaces get IDs (`ARCH-<n>`), each naming the SPEC areas it implements and its
source folders; `trace.py` checks that every SPEC area has an element and every element
a folder. Its dynamic behaviour (the passes) is already described.

### A2: Configuration management

**Status:** Completed (2026-12-02) -- `docs/CONFIGURATION.md`: version control, versions, baselines, branches, dependencies (doctest's found to come through stlab/cpp-library).

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

SUP.8: `docs/CONFIGURATION.md`: what is under version control (sources, machine files,
the generated parser checked by hash, golden files, documents), versions V.R.m,
baselines (signed release tags), the public part of the release procedure, branches (a
release finished on its own branch, merged one way), the build's pinned dependencies,
the SBOM.

### A3: Problem resolution and change requests

**Status:** Completed (2026-12-02) -- `docs/PROCESS.md` §1-2: a problem's path and a change's; problems classified by KNOWN_DEFECTS' kinds.

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

SUP.9 and SUP.10: a defect's path (a report through `SECURITY.md` or an issue, its entry,
the fix, `KNOWN_DEFECTS.md`, "Output changes") and a change's (a request, a plan item,
a design first where load-bearing, SPEC's IDs, the trace, the change record, T5), in
`docs/PROCESS.md`, which CONTRIBUTING points to.

### A4: Project management mapped

**Status:** Completed (2026-12-02) -- `docs/PROCESS.md` §3: MAN.3's asks against the plan, and the two level-2 gaps (no actual effort, no independent review).

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

MAN.3: a section of `docs/PROCESS.md` saying the plan is the project's management
record (releases, Epics, Tickets, status, dates), and what capability level 2 would add:
planned against actual effort (estimates exist, actuals don't) and independent reviews
of work products. Said plainly, as a gap, not claimed.

### A5: A cybersecurity note

**Status:** Completed (2026-12-02) -- `docs/qualification/CYBERSECURITY.md`: inputs and outputs, the attack surface (found while writing it: both kinds of include follow absolute paths and `..`, so a crafted input can read any file the user can, stated with the advice), the supply chain, vulnerability handling.

- **Type:** change
- **Requirements:** none: documents and checks only, no behaviour of ptasm
- **Verified by:** inspection
- **Released in:** 0.2.5

ISO/SAE 21434: `docs/qualification/CYBERSECURITY.md`: ptasm's attack surface (untrusted
source and machine files: fuzzed, sanitized), its supply chain (the SBOM, pinned
dependencies, signed tags) and vulnerability handling (`SECURITY.md`).

### A6: The identity string in every format

**Status:** Completed (2026-12-02) -- as proposed; in every format with room for it, so not `bin`, nor `hex`, which has no record for text. `src/cli/Identity.cpp` (SHA-256 of `--dump-machine`'s output; the commit read at configure time, CMake configuring again when HEAD moves); `ident-rv32i`, `ident-testcpu-0` build the expected text independently, CMake's own SHA-256 checking ptasm's

- **Type:** change
- **Requirements:** SPEC-OUT-15 (added); SPEC-CLI-21, SPEC-ELF-4, SPEC-ELF-24, SPEC-OUT-5, SPEC-OUT-14, SPEC-LST-1 (changed)
- **Verified by:** ident-rv32i; ident-testcpu-0; test_cli
- **Released in:** 0.2.5

`ptasm 0.2.5 (g<commit>); machine RV32I (model zicsr) sha256:<hash>`: the commit read at
configure time (`unknown` outside git); the hash, 16 hex digits, of the machine as
loaded (`--dump-machine`'s JSON: includes merged, the model applied). In ELF `.comment`
and the DWARF producer with `-g`, the S-record S0 header and the listing's first line;
nothing in Intel HEX or `bin`, whose bytes a programmer loads. `--no-ident` leaves it
out everywhere. No time or host name, so the output stays deterministic; the reference
comparisons keep passing `--no-ident`.

### A7: The safety manual's and the known defects' IDs checked

**Status:** Completed (2026-12-02) -- approved by the user, from the standards' clause lists; 5 new self-tests

- **Type:** change
- **Requirements:** none: a check of the documents' IDs, no behaviour of ptasm
- **Verified by:** spec-trace; trace-self-test
- **Released in:** 0.2.5

`trace.py` checks `AoU-n` (`docs/SAFETY_MANUAL.md`) and `KD-n` (`docs/KNOWN_DEFECTS.md`) as
it checks SPEC's: each defined once in its own document, every citation in the documents,
scripts and CHANGELOG resolving, a retired AoU listed under "Retired assumptions", none
reused. An outside documentation checker isn't the tool: it can't be a ptasm ctest.

### A8: The validation kit's report as S-CORE's Tool Verification Report

**Status:** Completed (2026-12-02) -- approved by the user, from the standards' clause lists; the self-test checks each section and the unresolved defects by version

- **Type:** change
- **Requirements:** none: the kit's report, no behaviour of ptasm
- **Verified by:** validate-kit
- **Released in:** 0.2.5

`validate.py`'s report takes the shape of Eclipse S-CORE's Tool Verification Report
template (Apache-2.0): a header (status, tool version, TCL, safety and security
affected), the tool's inputs and outputs, its installation and integration, a
safety-evaluation table per use case and a security one, the result, and the optional
qualification part (requirements and tests, unresolved tool bugs), which the kit already
produces. The use-case and security tables come pre-filled from `TCL-ANALYSIS.md` and
`CYBERSECURITY.md`, marked for the integrator to adjust. S-CORE's TCL is LOW or HIGH
where ISO 26262 has TCL1 to TCL3: the report says which it means.
