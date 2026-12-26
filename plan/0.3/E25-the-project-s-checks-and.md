# 0.3:E25: The project's checks and process

**Status:** In progress (2026-12-11) -- T50 added: the check stages

**Track:** release

## Goal

The project's own checks cover all of its code, and its plan shows what waits on the user
and which tests verify which work: the lint reaches every test target, and plan items and
test names carry what the tools need to find both.

## Tickets

- E25.T48: Lint every test target; show a failed tidy build's log -- Completed (2026-12-11) -- every C++ target linted; a failed clang-tidy build shows its log, kept in `build/clang-tidy/`
- E25.T49: Decisions waiting on the user, and work IDs in test names -- Completed (2026-12-11) -- `**Waits on:**` and work IDs in test names, in GETTING_STARTED; E21.T45 and E18.T17 marked
- E25.T50: Check stages: static checks first, the slowest checks at release -- Completed (2026-12-13) -- `verify.sh` runs the file checks and clang-tidy on the changed C++ first (a lint finding fails in under a minute), then the suites; `--asan-label` selects the ASan tests; `--times` records each step
- E25.T67: One code style, applied once and checked -- Assigned (2026-12-25) -- after T74; 120 columns and the check
- E25.T68: A --lint-only option in verify.sh -- Completed (2026-12-22) -- lint-only: the file checks, clang-tidy and the docs, then stop; in GETTING_STARTED
- E25.T70: Valgrind at the release tier only -- Completed (2026-12-22) -- valgrind-amd64-elf labelled release; verify.sh leaves the label out but at --release
- E25.T71: One ctest entry per test case for the long test binaries -- Dropped (2026-12-25) -- measured: it would save almost nothing
- E25.T72: The compilers ptasm needs, named and checked -- Completed (2026-12-22) -- GCC 13+ or Clang 17+ named; std::format checked at configure

