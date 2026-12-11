# 0.3:E1: QEMU

**Status:** Completed -- its open items continue in 0.3:E18

## Goal

A QEMU CPU model from the same machine file, first by hand, then generated.

Moved from 0.2:E6 (2026-11-17), its Addenda keeping their numbers.

## Tickets

- T2: Privileged instructions -- Completed (2026-12-04) -- `privileged` built with T1's step 4; `flow: eret` written on OR1K's `l.rfe` and RV32I's `MRET` and `SRET`; SRET has semantics; checked against QEMU
- T3: The board layer -- Completed (2026-12-04) -- design agreed 2026-12-04 (Q38-Q58); built in 4 steps the same day (estimate 2 days, actual 1); the system file's interrupts, board files and the device catalogue, `--check-board`, `riscv-virt` and `or1k-virt`; the QEMU check runs on them

## Addenda

### A2: A hand-written QEMU CPU model and board

**Status:** Completed (2026-11-17) -- done earlier, in the research
before 0.2, for OR1K: QEMU's OpenRISC target and board, built and
checked against the spec, GNU tools and the mor1kx RTL.

- **Type:** change
- **Requirements:** none: research before the plan, outside ptasm
- **Verified by:** inspection
- **Released in:** not released: done before 0.2, outside ptasm, as the reference a generated one must match

The reference the generated model (A3) must match: the same programs
give the same results on both.
