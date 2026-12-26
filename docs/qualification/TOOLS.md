# The tools ptasm is built and checked with

ptasm is designed to support qualification as a software tool under ISO
26262-8 clause 11; it is not itself certified. This report lists every
tool and component that goes into ptasm or into the checks of its
output: its version, its use, whether an error in it could reach ptasm's
output, and how such an error would be caught. A partner qualifying
ptasm records their own versions in place of these: the validation kit,
`scripts/validate.py`, prints them.

The versions are those that ran 0.3.4's release check (`scripts/verify.sh
--release`, 2026-12-25) on Ubuntu, x86-64. The components built into
ptasm are also in the software bill of materials,
[`sbom.cdx.json`](sbom.cdx.json) (CycloneDX 1.6), generated from the
build files by `scripts/gen-sbom.py`; `ctest` checks it is current
(`sbom-in-sync`).

## How an error is caught

ptasm's output is checked against tools that don't share its code:

- **Reference assemblers**: the same source through GNU as or llvm-mc,
  compared byte for byte, section by section, relocation by relocation
  (`isa-*`, `compiler-*`, `tests/compiler/compare_elf.py`).
- **Round trips**: ptasm's object decoded by a disassembler and
  compared with the source (`roundtrip-*`, `tests/isa_roundtrip.py`).
- **Programs run**: objects linked and run under QEMU, or debugged
  under LLDB (`link-*`, `semantics-qemu-*`, `debug-lldb-*`).
- **Recorded output**: golden files for every example, regenerated only
  through the command line (`test_examples`).
- **Determinism**: every example assembled twice in every format, the
  outputs compared (`example-checks-*`).

So an error in a component built into ptasm, or in the compiler that
builds it, shows as a difference from the reference, wherever the CPU
has one. The shipped CPUs have these:

| CPU | Reference assembler | Round trip | Run |
|---|---|---|---|
| AMD64 | llvm-mc: every form, and clang's output | -- | linked and run (PIE, shared library) |
| RV32I | GNU as: every form, and GCC's output; llvm-mc: the M and C extensions and Ibex | GNU objdump | QEMU; Sail; LLDB under QEMU and Renode |
| OR1K | GNU as: every form, and GCC's output | GNU objdump | QEMU |
| I386 | -- | GNU objdump | linked and run; ao486's RTL and Bochs |
| MSP430 | -- | llvm-objdump | linked; openMSP430's RTL and Renode |

A custom CPU has none of these; the safety manual (plan 0.2:E13.T1)
says where error detection comes from instead.

`ptbsp`'s files are checked by building and running them on the
shipped boards, with the tools under "Checking ptasm":

| Board | Linker script | Run |
|---|---|---|
| `riscv-virt` (RV32I) | recorded (golden), linked by GNU ld and ld.lld, each section's place read back | QEMU's `virt` from reset: start-up, `main` in assembly and C (clang), a timer interrupt, an unhandled trap, a syscall, a C handler, exit codes; the assembly programs in Renode |
| `or1k-virt` (OR1K) | recorded, linked by GNU ld (ld.lld has no OR1K) | QEMU's `virt` from reset: as RV32I's, C by GCC for OpenRISC 1000 |

An error in QEMU's model of a board could hide one in `ptbsp`'s files
that the hardware would show; the safety manual's AoU-16 asks for the
item's own tests on the target.

`ptsim`'s OR1K decoder is checked against QEMU's own (its source tree's
`target/or1k/insns.decode`, read by its `scripts/decodetree.py`): every
word ptasm writes for the OR1K examples and the semantics programs
decodes to the same instruction under both. The two are written apart:
QEMU's by its developers, `ptsim`'s from ptasm's machine file.

The whole target `ptsim` writes, `or1ka`, is built in QEMU at the same
commit beside QEMU's own `or1k` (`ptsim-qemu-model`, at release and with
`PTASM_QEMU_MODEL`): the OR1K semantics programs and a C program compiled
by GCC, at `-O0` and `-O2`, run on both and on the semantics tester, and
the registers, flags and stores must be equal, but for the differences
the check lists, each with the Ticket that removes it. Where QEMU's own
`or1k` departs from the architecture manual (`l.sub`'s overflow, a
refused SPR access, a misaligned access), a program for each shows it:
`or1ka` must give the manual's results, and `or1k` must depart in
exactly the registers the check lists. RV32I's, `riscv32a`, is built and
checked the same way beside QEMU's `riscv32`, whose CPU is the bare
RV32I with only what `RV32I.system.json` and the board's model describe (M,
C, Zicsr, Zifencei, supervisor and user modes, PMP, privileged spec 1.12);
and `riscv32ibex`, the `ibex` model's, beside QEMU's `lowrisc-ibex`.

`ptsim`'s Renode CPU, `riscva`, is built with Renode's own tlib and runs
every RV32I program beside Renode's `RiscV32` and `riscv32a`
(`ptsim-renode-stock`): the registers and stores must be equal, but for the
differences the check lists, each with its reason.

Sail, the formal specification RISC-V publishes, runs the same programs
(`ptsim-sail`). Two CPUs' own RTL runs ptasm's output under Verilator,
compared after each instruction: openMSP430's (`rtl-msp430`) and ao486's
(`rtl-i386`). None of these shares code with ptasm.

The generated targets' debugger hooks (plan 0.3:E18.T18) are checked in
the same run, beside QEMU's own: through GDB's remote protocol, the
target description holds the machine file's `debug.gdb` feature with the
same registers in the same order as QEMU's own, and each reads and
writes; then the same session (the PC and a register written, the
registers shown, a breakpoint, a step) prints the same on both, in GDB
for OpenRISC 1000 on `or1ka` and in LLDB on `riscv32a`, but for OR1K's
`ppc`, which `or1ka` keeps without updating it (plan 0.3:E18.T63).

An error in a reference tool can't change ptasm's output, but it can
hide an error in ptasm if both are wrong the same way. Each CPU has one
reference assembler; for RV32I and OR1K, the disassembler of the round
trip comes from the same GNU Binutils, and shares its opcode tables, so
the round trip is independent of ptasm but not of the reference.

## Built into ptasm

An error in any of these can reach the output.

| Component | Version | Use | Caught by |
|---|---|---|---|
| ANTLR 4 C++ runtime | 4.13.2 | parses the source and the machine file's patterns | reference assemblers, golden files, fuzzing |
| ANTLR-generated parsers | from ANTLR 4.13.2 | committed as source in `src/grammar/generated/`; the build warns when a grammar changed since they were generated | as above |
| nlohmann/json | 3.12.0 | reads machine files | the machine-file tests (`test_machine_file`), the schema check (`cpu-json-schema`), fuzzing; any misread encoding shows in the reference comparisons |
| CLI11 | 2.7.2 | the command line | `test_cli`, `cli-*` |
| C++ standard library | the compiler's (libstdc++ from GCC 15.2.0) | containers, strings, streams | all of the above |

## Building ptasm

| Tool | Version | Use | Could reach the output | Caught by |
|---|---|---|---|---|
| GCC (`c++`) | 15.2.0 | builds the `test`, `asan` and `release` presets | yes: a miscompilation | every check above runs on the binary it built; the same checks pass on clang's build (`coverage`) |
| clang | 21.1.8 | builds the `coverage` and `fuzz` presets | yes | as above, on GCC's build |
| CMake | 4.2.3 (3.24 at least) | the build | yes, in principle: wrong flags or files | the checks above; `ptasm --version` |
| Ninja | 1.13.2 | runs the build | as CMake | as CMake |
| CPM.cmake | 0.43.2 | fetches the packages | yes: a wrong package | pinned versions; CPM's own file by SHA-256 |
| stlab cpp-library | 5.7.0 | CMake project setup | as CMake | as CMake |
| Java and the ANTLR 4.13.2 tool | any Java 11+; the jar by SHA-256 | regenerates the parsers when a grammar changes (`regen-parser`), never in a normal build | yes: through the generated parsers | as for those |

## Checking ptasm

Errors in these can't change ptasm's output; they could let a wrong
output pass, or fail a right one.

| Tool | Version | Use |
|---|---|---|
| GNU Binutils (`ld`, `objdump`, `readelf`) | 2.46 | linking AMD64 and I386; the I386 round trip; ELF lint |
| GNU Binutils for OpenRISC 1000 (`or1k-elf-*`) | 2.46 | the OR1K reference; linking; the OR1K round trip |
| GCC for OpenRISC 1000 | 15.2.0 | compiler output for the OR1K checks |
| GNU Binutils for RISC-V (`riscv64-unknown-elf-*`) | 2.45.50 (20251209) | the RV32I reference; linking; the RV32I round trip |
| GCC for RISC-V | 14.2.0 | compiler output for the RV32I checks |
| LLVM: clang, `llvm-mc`, `llvm-objdump`, `llvm-nm`, `llvm-dwarfdump`, `ld.lld` | 21.1.8 | the AMD64 reference and its compiler output; linking MSP430 and its round trip; checking debug information |
| LLDB | 21.1.8 | debugging ptasm's objects under QEMU and Renode; `riscv32a`'s debugger hooks |
| GDB for OpenRISC 1000 (`or1k-elf-gdb`) | 17.1, built from GNU's signed source (with GMP 6.3.0 and MPFR 4.2.2) | `or1ka`'s debugger hooks, beside QEMU's `or1k` |
| QEMU (user and system, RISC-V 32 and OpenRISC 1000) | 11.1 (a development build, v11.1.0-3334) | running linked programs; the semantics cross-check; its source tree (commit `56afd82`), for `ptsim`'s decoder checks and its `or1ka` build |
| Renode | 1.17.0 | debugging under a second emulator; the board programs; building and running `ptsim`'s Renode CPU |
| Sail's RISC-V model (`sail_riscv_sim`) | 0.17.1 | RV32I's semantics programs on the formal specification |
| Verilator | 5.054 | runs the two CPUs' RTL below |
| openMSP430 | commit `92c883a` | MSP430's RTL reference |
| ao486 (the MiSTer project's) | commit `7619c26` | I386's RTL reference |
| Bochs, as ao486's author changed it | commit `df6eba1` | I386's second reference |
| Python | 3.14.4 | the test scripts (standard library only) |
| doctest | 2.5.3 | the unit tests |
| Valgrind | 3.26.0 | memory errors while assembling (release checks) |
| clang-tidy, the clang static analyzer, libFuzzer, `llvm-cov` | 21.1.8 | lint, static analysis, fuzzing and coverage of ptasm's own code |
| groff | 1.23.0 | checks the man page |

A check whose tool isn't found when the build is configured isn't
registered at all: compare `ctest -N`'s list with a full one before
relying on a run.
