# 0.3:E3: RISC-V for the Ibex baseline

**Status:** Assigned (2026-12-02) -- approved by the user

## Goal

Ibex, a small open RISC-V core with RTL, as the first CPU checked three ways: the
generated QEMU and Renode models (E1, E2) and its RTL (E2.A3) run the same programs to
the same states. RV32I needs the instruction sets Ibex has, each with semantics.

## Addenda

### A1: The `m` model

**Status:** Assigned (2026-12-02) -- for 0.3.3, with the three-way check (0.3's design pass, E8.T1)

Multiply and divide, with RISC-V's results for division by zero and overflow in the
semantics; checked against GNU as, llvm-mc and QEMU.

### A2: The `c` model

**Status:** Assigned (2026-12-02) -- for 0.3.3, with the three-way check (0.3's design pass, E8.T1)

The 16-bit compressed instructions: their formats (ptasm's format layout already handles
a 16-bit instruction), each one's semantics its base instruction's. Saying "the same as
`addi`" needs a small design: a `sem` naming another instruction's. `EF_RISCV_RVC` from
the model, as SPEC §6.1 already allows.

### A3: The `ibex` model

**Status:** Assigned (2026-12-02) -- for 0.3.3, with the three-way check (0.3's design pass, E8.T1)

`base: [zicsr, m, c]`, with Ibex's own programs and expected states as `; expect:` tests.

### A4: riscv-opcodes as a check

**Status:** Assigned (2026-12-02) -- after E1 and E2

A test that every instruction of ptasm's RISC-V machine files encodes as RISC-V's own
opcode list (`riscv-opcodes`, BSD-3) says. A check, not an import: the list holds
encodings only, no semantics. Its custom-0 to custom-3 opcodes are an example of a
custom extension, in a test repository with demo kernels, once E1's writer exists.
