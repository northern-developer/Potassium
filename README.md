# ptasm

[![CI](https://github.com/northern-developer/Potassium/actions/workflows/ci.yml/badge.svg)](https://github.com/northern-developer/Potassium/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/northern-developer/Potassium)](https://github.com/northern-developer/Potassium/releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/18520/badge)](https://www.bestpractices.dev/projects/18520)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/northern-developer/Potassium/badge)](https://scorecard.dev/viewer/?uri=github.com/northern-developer/Potassium)

**ptasm** ("potassium") is a prototype, table-driven assembler for
custom CPUs. You describe a CPU in a JSON file -- its registers,
instruction formats and encodings -- and ptasm assembles Intel- or
AT&T-syntax source for it, writing a flat binary, Intel HEX, Motorola
S-records or an ELF object you can link with standard tools.

## Features

- One assembler, any CPU: the target is data (`machines/<CPU>.json`),
  not code. A machine file can build on others (an instruction set
  and its extensions), hold named models of a CPU, and name its
  registers (`RAX`, `a0`) for use in source.
- Intel and AT&T syntax (`.s` sources are AT&T by default), and GNU
  as's own operand shapes and directives for RISC-V and OpenRISC.
- Real compiler output, unmodified: clang's x86-64 assembly makes
  llvm-mc's object, and GCC's RV32I and OpenRISC assembly GNU as's --
  GAS's directives and expressions, `.cfi_*` unwind tables, branch
  relaxation, RISC-V's `call`, `la` and thread-local variables. The
  compilers' output is assembled by the tests each run and compared.
- Output: `bin`, `hex`, `srec` (32-bit addresses), and `elf` (32- and
  64-bit, little- and big-endian, with relocations), plus a listing.
- Source-level debugging: `-g` adds DWARF 5 line information to ELF
  objects (checked in LLDB under QEMU and Renode).
- No silent errors: a value that doesn't fit, an address out of range or
  an encoding the format can't hold is an error, with its line, as
  GCC-style text, JSON or SARIF (`--diagnostics-format`).
- What instructions do, in the machine file: semantics in micro-ops,
  checked when it loads, with what's worked out from them (registers
  read and written, call or branch, loads and stores); a calling
  convention; pseudo-instructions written as what they assemble to.
  RV32I's and OpenRISC's are run by a tester and checked against QEMU,
  their calling conventions against GCC.
- Beside the assembler: `ptbsp` writes a board's linker script and
  start-up code, and `ptsim` writes a QEMU target from the machine file,
  so a CPU's programs run before there is hardware (USERS_GUIDE's
  "Building the target in QEMU").
- Targets included: AMD64, i386, MSP430, RV32I and OpenRISC 1000
  (each checked against GNU or LLVM tools), and SAP-1.

## Building

Needs CMake 3.24+, Ninja and a C++20 compiler with `std::format`: GCC 13
or newer, or Clang 17 or newer (tested: GCC 13 and 15, Clang 21; an older
one stops at configure, saying so). Dependencies are fetched by CPM.

```sh
cmake --preset test
cmake --build --preset test
ctest --preset test
```

## Usage

```sh
ptasm program.asm -m RV32I -f elf -o program.o
ptasm program.s   -m AMD64 -f elf -l          # with a listing to stdout
ptasm program.asm -m RV32I -f elf -g          # with DWARF line information
ptasm -I -m MSP430                            # what the target supports
ptasm --list-machines                         # the machine files -m can find
ptasm -I --origins -m MYCPU                   # where each instruction and register came from
ptasm --version
```

The binary is `build/test/ptasm`; to install it, with the machine files:

```sh
cmake --preset default && cmake --build --preset default
cmake --install build/default --component ptasm --prefix ~/.local
```

A bare `-m` name is looked up in `$PTASM_MACHINES`, then the installed
`share/ptasm/machines`, then, in a development build, the source tree's `machines/`.

## Documentation

- `docs/DESIGN.md` -- what ptasm is for, and the model it's built on.
  Start here.
- `docs/REQUIREMENTS.md` -- what ptasm must do for its users; SPEC
  refines each.
- `docs/SPEC.md` -- the command line, source language, directives,
  the machine file format, output formats and diagnostics. Its command
  line is also the man page, `ptasm.1` (`man ptasm` once installed);
  `ptbsp.1` and `ptsim.1` are those of `docs/SPEC-ptbsp.md` and
  `docs/SPEC-ptsim.md`.
- `docs/USERS_GUIDE.md` -- writing a machine file for your own CPU.
- `docs/cpus/` -- notes on each included target.
- `docs/GETTING_STARTED.md` -- building, testing and contributing;
  `docs/VERIFICATION.md` -- how ptasm is verified, and each release's
  report.
- `docs/ARCHITECTURE.md` -- how the code is organized.
- `ROADMAP.md` and `plan/` -- where ptasm is going, release by release.
- `CHANGELOG.md` -- what changed in each release; `CONTRIBUTING.md` -- how to contribute;
  `docs/PROCESS.md` -- how problems and changes are handled;
  `docs/CONFIGURATION.md` -- versions, releases and dependencies.
- `docs/SAFETY_MANUAL.md`, `docs/KNOWN_DEFECTS.md` and
  `docs/qualification/` -- for qualifying ptasm as a software tool
  (ISO 26262-8 clause 11): its assumptions of use, every defect found
  in a release, the tools it is built and checked with, its bill of
  materials and cybersecurity note, a tool classification to start from, each requirement's
  tests (`TRACE.md`), the change record (`CHANGES.md`), a compliance map (`COMPLIANCE.md`), and a validation kit to run in your own setup
  (`scripts/validate.py`). ptasm is designed to support qualification;
  it is not certified, and at 0.x it is for evaluation and early adoption
  (the safety manual, "Intended use").
- `SECURITY.md` -- how to report a defect or a vulnerability.

## License

MIT; see `LICENSE`. Third-party components are listed in
`THIRD_PARTY_NOTICES.md`.
