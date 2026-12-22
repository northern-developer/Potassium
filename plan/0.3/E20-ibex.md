# 0.3:E20: RISC-V for the Ibex baseline

**Status:** Assigned (2026-12-02) -- approved by the user

**Track:** core

**Was:** 0.3:E3

## Goal

Ibex, a small open RISC-V core with RTL, as the first CPU checked three ways: the
generated QEMU and Renode models (E1, E2) and its RTL (E2.A3) run the same programs to
the same states. RV32I needs the instruction sets Ibex has, each with semantics.

**From 0.3:E18.T62's F10:** ptsim promises 16-bit instructions that no CPU it is tested on
has. This Epic adds its CPU to the three-way check, and the set of CPUs ptsim is tested
on, to demo and verify the whole system, is selected then.

## Tickets

- E20.T28: The `m` model -- Assigned (2026-12-02) -- for 0.3.4, with the three-way check (0.3's design pass, E8.T1)
- E20.T29: The `c` model -- Assigned (2026-12-02) -- for 0.3.4, with the three-way check (0.3's design pass, E8.T1)
- E20.T30: The `ibex` model -- Assigned (2026-12-02) -- for 0.3.4, with the three-way check (0.3's design pass, E8.T1)
- E20.T31: riscv-opcodes as a check -- Assigned (2026-12-02) -- after E1 and E2

