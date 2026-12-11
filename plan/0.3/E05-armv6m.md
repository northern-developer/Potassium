# 0.3:E5: ARMv6-M (Thumb)

**Status:** Assigned (2026-12-02) -- approved by the user; 0.3 so that QEMU and Renode run it; 0.3.5, with Ghidra (0.3's design pass, E8.T1; one release on, the user, 2026-12-11)

**Track:** core

## Goal

A machine file for ARMv6-M, the Cortex-M0's Thumb instruction set, checked against GNU as
and llvm-mc, and run under QEMU (`microbit`) and Renode (its Cortex-M0 platforms). A
first CPU with a 16-bit base encoding and a widely used embedded ABI.

## Needs, beyond the file

- **Register-list operands** (`push {r4-r7, lr}`): a grammar and operand-model change,
  so **a design conversation with the user first**;
- literal pools (`ldr r0, =x`, `.ltorg`);
- PC-relative loads from `Align(PC, 4)`;
- ARM's relocations and `.ARM.attributes`.
