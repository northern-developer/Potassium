# 0.3:E4: Ghidra

**Status:** Assigned (2026-12-02) -- approved by the user; after E1 and E2

**Track:** export-targets

## Goal

A Ghidra processor module generated from the machine file, beside the QEMU, Renode and
LLVM writers: the writer lives in ptasm, its tests in a
repository beside it, and Ghidra's own processor modules are never read into a machine
file, only used as a checking oracle. Export, not import.

It comes after the emulators because it needs the same semantics and system data
(E1.T1) for its later steps.

## Scope, in steps

1. **Disassembly:** the module's files (`.slaspec`, `.cspec`, `.pspec`, `.ldefs`,
   `.opinion`, `Module.manifest`) from the forms, the register list, the ABI and the ELF
   block. Checked on OR1K and RV32I, a compiler's program and an every-form program
   each, against `objdump -d` (`-M no-aliases` for RISC-V), with a control that must
   fail. A prototype of this step matched objdump on every instruction of both.
2. **Aliases:** constructors from the `becomes` pseudo-instructions, so Ghidra prints
   `mv` and `ret` as objdump does; RISC-V's `fence` sets by name (`iorw`), a print rule
   that also lets ptasm read them.
3. **Flow:** `delayslot(1)`, calls, branches and returns from the semantics' facts.
4. **P-code:** the semantics as P-code, checked through Ghidra's emulator on the
   programs QEMU and Renode run.

Its tool name is decided with its design.
