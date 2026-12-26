# 0.3:E5: ARMv6-M (Thumb)

**Status:** Assigned (2026-12-02) -- approved by the user; 0.3 so that QEMU and Renode run it; 0.3.5, with Ghidra (0.3's design pass, E8.T1; one release on, the user, 2026-12-11)

**Track:** core

## Goal

A machine file for ARMv6-M, the Cortex-M0's Thumb instruction set, checked against GNU as
and llvm-mc, and run under QEMU (`microbit`) and Renode (its Cortex-M0 platforms). A
first CPU with a 16-bit base encoding and a widely used embedded ABI.

**From 0.3:E18.T62's F10:** ptsim promises 16-bit instructions that no CPU it is tested on
has. This Epic adds its CPU to the three-way check, and the set of CPUs ptsim is tested
on, to demo and verify the whole system, is selected then.

## Needs, beyond the file

- **Register-list operands** (`push {r4-r7, lr}`): a grammar and operand-model change,
  so **a design conversation with the user first**;
- literal pools (`ldr r0, =x`, `.ltorg`);
- PC-relative loads from `Align(PC, 4)`;
- ARM's relocations and `.ARM.attributes`.

## Decisions (0.3:E5.T108's eight questions; the user, 2026-12-25)

1. ptasm reads Arm's own syntax, as a third syntax, `arm`: T111, built by T113 to T115.
2. Register lists are a new operand kind: T112, built by T117.
3. Assembling clang's `-S` output of C for `thumbv6m` is part of this Epic.
4. Literal pools (`ldr r0, =x`) are too, after loads from a label.
5. Where GNU as and llvm-mc differ, llvm-mc.
6. `BL` reaches 4 MiB either way, with a clear error beyond. The full 16 MiB is on the
   wish list.
7. `ptsim` runs ordinary code first. Exceptions, `SVC` included, get their own design.
8. Position-independent code, execute-only code and C++ unwind tables are out, on the wish
   list. The unwind directives clang writes for C are accepted, and no table is written.

`MOVS r0, -1` is refused with the `unsigned` key (0.3:E20.T29).

The order of the build: T113; T114, T117 and T118; T119; T115 and T120; T121, the machine
file. The other keys were agreed in T116.

## Tickets

- E5.T102: Arm's DesignStart terms for a download-and-run test -- Completed (2026-12-24) -- the report merged; the agreement held, no Arm RTL reference for now
- E5.T108: ARMv6-M's gap list: what a machine file can't say yet, a spike -- Completed (2026-12-25) -- 2026-12-25; the gaps and eight questions are ready for E05's design conversation
- E5.T111: Arm's own syntax, a design -- Completed (2026-12-25) -- 2026-12-25; the design agreed; built by T113 to T115
- E5.T112: Register-list operands, a design -- Completed (2026-12-25) -- 2026-12-25; the design agreed; built by T117
- E5.T113: The arm source syntax: a third reader -- Assigned (2026-12-25) -- for 0.3.5: the design agreed
- E5.T114: MSP430 in its own syntax -- Assigned (2026-12-25) -- for 0.3.5: the design agreed
- E5.T115: Arm's directives -- Assigned (2026-12-25) -- for 0.3.5: the design agreed
- E5.T116: The Arm machine file's other keys, a design -- Completed (2026-12-25) -- 2026-12-25; the keys agreed; built by T118 and T119
- E5.T117: Register lists -- Assigned (2026-12-25) -- for 0.3.5: the design agreed
- E5.T118: Arm's distances and repeated registers -- Assigned (2026-12-25) -- for 0.3.5: the design agreed
- E5.T119: The Thumb bit, padding in code and the data marker -- Assigned (2026-12-25) -- for 0.3.5: the design agreed
- E5.T120: Literal pools -- Assigned (2026-12-25) -- for 0.3.5: the design agreed
- E5.T121: ARMv6-M's machine file -- Unassigned

