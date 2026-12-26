# Verification report

ptasm 0.3.4, from source commit `143d5984ca32`, verified 2026-12-25.

Written by `scripts/verify.sh --release` (`scripts/verification-report.py`)
only once every check below has passed; `docs/VERIFICATION.md` says what
each one is. Don't edit it by hand.

## Tests, by build

| Build | Tests run | Passed | Failed |
|---|---|---|---|
| `test` | 193 | 193 | 0 |
| `asan` | 177 | 177 | 0 |
| `release` | 187 | 187 | 0 |

## Requirements

- **Tool requirements:** 23 (`docs/REQUIREMENTS.md`), each refined by SPEC's areas.
- **Architecture:** 20 elements, 5 interfaces (`docs/ARCHITECTURE.md` §10), every source file one element's.
- **SPEC's requirements:** 420: 415 pass, 5 inspection.

## Coverage

The test suite's coverage of `src/` (clang's source-based coverage; no gate):

| regions | functions | lines | branches |
|---|---|---|---|
| 92.84% | 98.93% | 91.93% | 82.97% |

## Analysis

- **clang-tidy:** no warnings, the baseline's (`scripts/clang-tidy-baseline.txt`), which may only go down.
- **Static analysis** (clang's analyzer on `src/`): no findings.
- **Fuzzing:** both harnesses (`tests/fuzz/`), 60 s each, after replaying every kept input: no findings.
- **Golden files:** unchanged.

## Tools

| Tool | Version |
|---|---|
| ptasm | ptasm 0.3.4 |
| Python | 3.14.4 |
| platform | Linux-7.0.0-43-generic-x86_64-with-glibc2.43 |
| CMAKE_CXX_COMPILER | /usr/bin/c++: c++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0 |
| CMAKE_COMMAND | /usr/bin/cmake: cmake version 4.2.3 |
| PTASM_CLANG | clang: Ubuntu clang version 21.1.8 (6ubuntu1) |
| PTASM_GDB | gdb-multiarch: GNU gdb (Ubuntu 17.1-2ubuntu1) 17.1 |
| PTASM_GROFF | groff: GNU groff version 1.23.0 |
| PTASM_LD | ld: GNU ld (GNU Binutils for Ubuntu) 2.46 |
| PTASM_LINK_CC | cc: cc (Ubuntu 15.2.0-16ubuntu1) 15.2.0 |
| PTASM_LLD | ld.lld: Ubuntu LLD 21.1.8 (compatible with GNU linkers) |
| PTASM_LLDB | lldb: lldb version 21.1.8 |
| PTASM_LLVM_DWARFDUMP | llvm-dwarfdump: Ubuntu LLVM version 21.1.8 |
| PTASM_LLVM_MC | llvm-mc: Ubuntu LLVM version 21.1.8 |
| PTASM_LLVM_NM | llvm-nm: llvm-nm, compatible with GNU nm |
| PTASM_LLVM_OBJCOPY | llvm-objcopy: llvm-objcopy, compatible with GNU objcopy |
| PTASM_LLVM_OBJDUMP | llvm-objdump: Ubuntu LLVM version 21.1.8 |
| PTASM_LLVM_READELF | llvm-readelf: Ubuntu LLVM version 21.1.8 |
| PTASM_OBJDUMP | objdump: GNU objdump (GNU Binutils for Ubuntu) 2.46 |
| PTASM_OR1K_AS | or1k-elf-as: GNU assembler (2.46-3ubuntu2+1.0.13build1) 2.46 |
| PTASM_OR1K_GCC | or1k-elf-gcc: or1k-elf-gcc (GCC 15.2.0-7ubuntu1 Debian 1.0.11) 15.2.0 |
| PTASM_OR1K_GDB | or1k-elf-gdb: GNU gdb (GDB) 17.1 |
| PTASM_OR1K_LD | or1k-elf-ld: GNU ld (2.46-3ubuntu2+1.0.13build1) 2.46 |
| PTASM_OR1K_OBJCOPY | or1k-elf-objcopy: GNU objcopy (2.46-3ubuntu2+1.0.13build1) 2.46 |
| PTASM_OR1K_OBJDUMP | or1k-elf-objdump: GNU objdump (2.46-3ubuntu2+1.0.13build1) 2.46 |
| PTASM_QEMU_DECODETREE | decodetree.py: (a file the tests read) |
| PTASM_QEMU_OR1K | qemu-or1k: qemu-or1k version 11.1.50 (v11.1.0-3334-g56afd82bd4) |
| PTASM_QEMU_OR1K_DECODE | insns.decode: (a file the tests read) |
| PTASM_QEMU_RISCV32 | qemu-riscv32: qemu-riscv32 version 11.1.50 (v11.1.0-3334-g56afd82bd4) |
| PTASM_QEMU_RISCV_DECODE16 | insn16.decode: (a file the tests read) |
| PTASM_QEMU_SYSTEM_OR1K | qemu-system-or1k: QEMU emulator version 11.1.50 (v11.1.0-3334-g56afd82bd4) |
| PTASM_QEMU_SYSTEM_RISCV32 | qemu-system-riscv32: QEMU emulator version 11.1.50 (v11.1.0-3334-g56afd82bd4) |
| PTASM_READELF | readelf: GNU readelf (GNU Binutils for Ubuntu) 2.46 |
| PTASM_RISCV_AS | riscv64-unknown-elf-as: GNU assembler (2.45.50.20251209-1ubuntu1+7build1) 2.45.50.20251209 |
| PTASM_RISCV_GCC | riscv64-unknown-elf-gcc: riscv64-unknown-elf-gcc (14.2.0+19) 14.2.0 |
| PTASM_RISCV_LD | riscv64-unknown-elf-ld: GNU ld (2.45.50.20251209-1ubuntu1+7build1) 2.45.50.20251209 |
| PTASM_RISCV_OBJCOPY | riscv64-unknown-elf-objcopy: GNU objcopy (2.45.50.20251209-1ubuntu1+7build1) 2.45.50.20251209 |
| PTASM_RISCV_OBJDUMP | riscv64-unknown-elf-objdump: GNU objdump (2.45.50.20251209-1ubuntu1+7build1) 2.45.50.20251209 |
| PTASM_VALGRIND | valgrind: valgrind-3.26.0 |
