# 0.4:E1: LLVM

**Status:** Completed -- its open items continue in 0.4:E22

## Goal

An LLVM backend from the same machine file, first by hand, then generated.

Moved from 0.2:E7 (2026-11-17), its Addenda keeping their numbers.

## Addenda

### A1: A hand-written LLVM backend

**Status:** Completed (2026-11-17) -- done earlier, before 0.2, for
OR1K: the LLVM 6 OpenRISC backend, ported to LLVM 20, its output
matching GNU binutils (64 of 64 cases at `-O2` and `-O2 -fPIC`).

- **Type:** change
- **Requirements:** none: research before the plan, outside ptasm
- **Verified by:** inspection
- **Released in:** not released: done before 0.2, outside ptasm, as the reference a generated one must match

C and C++, with inline assembly. The reference the generated backend
(A2) must match, and its output can now run on the OR1K emulators
(0.3).
