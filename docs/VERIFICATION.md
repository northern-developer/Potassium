# Verification

How ptasm is verified: the levels of testing, the tiers each change and
each release must pass, the tools, and the rules that keep the work's
quality. Automotive SPICE's SWE.4 to SWE.6 and SUP.1 ask for this; each
release's results are its verification report,
`docs/qualification/VERIFICATION-REPORT.md`. The commands are in
`docs/GETTING_STARTED.md`; every test, by name, is in its "What `ctest`
runs".

## 1. Levels

| Level | What is checked | How |
|---|---|---|
| **Units** (SWE.4) | Each element of the architecture (`docs/ARCHITECTURE.md` §10) on its own: the command line, the machine-file loader and grammar, the semantics, the source parser, the encoder, each writer, the diagnostics | doctest suites, `tests/test_*.cpp`, one per area, through one harness; a writer is tested from a hand-built BOM |
| **Integration** (SWE.5) | The elements together, as the `ptasm` binary, and its output with other tools | the scripted checks in `tests/cmake/`: the real CLI's exit codes and outputs; every form and compiler output against GNU as or llvm-mc, object for object; disassembler round trips; objects linked with GNU ld or lld and run, natively or under QEMU; programs debugged with LLDB under QEMU and Renode; the semantics run by a tester and under QEMU; each `abi` block against GCC; `ptbsp`'s files for each shipped board: its linker script recorded and linked by GNU ld and lld, its start-up code and trap entry assembled by ptasm and run under QEMU from reset (start-up, `main` in assembly and C, interrupts, traps, exit codes), each check seen failing before the change it checks |
| **The requirements** (SWE.6) | ptasm against its specification | every statement of `docs/SPEC.md` carries an ID its tests cite, or is marked as checked by inspection; each tool requirement (`docs/REQUIREMENTS.md`) is refined by SPEC's areas. `spec-trace` fails the build if any is untested or the trace (`docs/qualification/TRACE.md`) is out of date. In a user's own setup, the validation kit (`scripts/validate.py`) reports each requirement passed, failed or not run there. |

Which tests are registered depends on the tools a build finds (a test
needing QEMU isn't registered without it). The verification report lists
any SPEC requirement whose tests didn't run on the release's machine.

## 2. Tiers

| Tier | When | What must pass |
|---|---|---|
| **Loop** | while changing code | the affected tests (`ctest --preset test -R <name>`) |
| **Commit** | every change | `scripts/verify.sh`, cheapest first, so a failure shows within minutes: the repository's file checks (the plan, the trace, the change record, the generated files: ctest's `static` label, no build); clang-tidy on the C++ files changed against `HEAD` (or `--base REV`), its warnings no more than the baseline; when a public header (`include/ptasm/`) changed, the API documentation built with every declaration documented; every test under the `test` preset; the tests under `asan` (AddressSanitizer and UndefinedBehaviorSanitizer): every one by default, or one label's (`--asan-label doctest`, the unit suites, for a setup that chooses it); no golden file changed unless the change means to |
| **Release** | every release | `scripts/verify.sh --release`: the commit tier, with every `asan` test; clang-tidy on everything, no more warnings than the baseline (`scripts/clang-tidy-baseline.txt`, empty); an `-O2` build's tests, with every example under Valgrind, determinism and ELF lint, and the randomized and round-trip tests with a fresh seed; coverage; clang's static analyzer on `src/`, no findings; fuzzing, no findings. Then the verification report. |

The public repository also runs a **public check** on every push to a
branch, every pull request and every release tag
(`.github/workflows/ci.yml`): the `test` preset built with Ubuntu's GCC
and CMake, and its tests. Tests whose tools that machine lacks (the
cross toolchains, QEMU, Renode, Valgrind) aren't registered there; it
shows that ptasm builds and passes what can run anywhere, and doesn't
replace the release tier.

A release is published only from a tree that passed the release tier
(the release procedure, with signed tags: `docs/GETTING_STARTED.md`,
"Verifying a release").

## 3. Tools

- **Sanitizers**: AddressSanitizer and UndefinedBehaviorSanitizer on
  every commit (the `asan` preset: every test, or at least the unit
  suites) and on every test at release; Valgrind's memcheck on every
  example at release.
- **References**: GNU as and llvm-mc for encodings and objects; GNU
  objdump and llvm-objdump for round trips; GNU ld and lld for linking;
  QEMU and Renode to run and debug; LLDB; GCC and clang for compiler
  output and calling conventions. Their versions are in each
  verification report, and `docs/qualification/TOOLS.md` says which
  checks which.
- **Coverage**: clang's source-based coverage of `src/` by the test
  suite, reported at each release with no gate: it aims new tests.
- **Static analysis**: clang-tidy with ptasm's checks on every file at
  each release (`verify.sh --tidy`), and on the C++ files each change
  touches, before any build of the tests (`verify.sh`); clang's static
  analyzer on `src/` at release; and CodeQL's `security-extended`
  queries on the public repository, on each push to `main`, each pull
  request and weekly (`.github/workflows/codeql.yml`), its findings in
  the repository's code scanning.
- **Fuzzing**: libFuzzer harnesses for the source parser and the
  machine-file loader (`tests/fuzz/`), with every kept input replayed
  first; a finding becomes a regression input.
- **Determinism and ELF lint**: each example assembled twice must give
  the same bytes (SPEC-OUT-14); each ELF object must read cleanly with
  `readelf`.

## 4. Quality assurance

The rules every change follows (`CONTRIBUTING.md`; SUP.1):

- **Design first.** A change to a grammar, the core data model or
  anything else load-bearing is written up and agreed before any code;
  the plan's Ticket records the design and its decisions.
- **Specified, then traced.** A change in behaviour updates
  `docs/SPEC.md` in the same change, with requirement IDs its tests
  cite; a new source file is placed in an architecture element.
- **Tested.** A change adds a test that fails without it; a stated
  expectation (a message, a byte sequence) is asserted directly, and a
  golden file is regenerated only through the real command line.
- **Recorded.** A change that alters output for a source the last
  release accepted is listed under "Output changes" in `CHANGELOG.md`; a
  fix of a defect in a published release adds its entry to
  `docs/KNOWN_DEFECTS.md`.
- **Kept true.** `docs/DESIGN.md` and `docs/ARCHITECTURE.md` are read
  against the code before each release, and as a whole in each V.R's
  first release (`ROADMAP.md`).

**Not yet:** no independent review of each change is recorded. Design
changes are agreed before code, but the review of a change against these
rules is the developer's own. Automotive SPICE's capability level 2 asks
for reviewed work products; it is a gap, stated here rather than
claimed.

## 5. The verification report

`scripts/verify.sh --release` writes it last, only once every check has
passed (`scripts/verification-report.py`), and it goes into the
release's commit:

- ptasm's version and the source commit verified;
- each build's tests: run, passed, failed;
- the requirements: tool requirements, architecture elements, and SPEC's
  requirements passed, by inspection or not run on that machine;
- coverage of `src/`: regions, functions, lines, branches;
- clang-tidy's warnings, the static analyzer's and fuzzing's results;
- every tool's version, from the release build.

## 6. Limits

- **MemorySanitizer** isn't run: it needs an instrumented C++ library.
- **ThreadSanitizer** has a preset but nothing to check: ptasm has no
  threads.
- **Mutation testing** was tried and dropped: its tool used too much
  memory on this project's machine (plan 0.2:E9.T3).
- **Coverage** has no gate.
- **The references are the tests' oracles.** Where ptasm and a
  reference assembler agree on a wrong encoding, the tests can't see it;
  the round trips through an independent disassembler and running the
  code under QEMU are the further checks (`docs/SAFETY_MANUAL.md`).
