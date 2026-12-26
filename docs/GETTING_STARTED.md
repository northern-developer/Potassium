# Getting started

How to build and test `ptasm`, what each of the other docs is for, and
how to add work to the plan.

## Building

This project uses CMake presets (`CMakePresets.json`) -- there's no bare
`cmake ..`/`make` workflow, and no Java/ANTLR install is needed for a
normal build (the generated parser is committed as source under
`src/grammar/generated/`; see "Regenerating the parser," below, for the one
case that does need Java).

The compiler needs C++20 with `std::format`: GCC 13 or newer, or Clang 17
or newer (tested: GCC 13 in the public CI, GCC 15, Clang 21). The first
configure checks it, and an older compiler stops there, saying so.

```sh
cmake --preset test            # configure (first time, or after CMakeLists.txt changes)
cmake --build --preset test    # build
ctest --preset test            # run the test suite
```

Other presets, same two-step `cmake --build --preset <name>` pattern:

| Preset | What it's for |
|---|---|
| `test` | Normal debug build + `doctest`/`ctest` suite. Start here. The compiler's warnings (`-Wall -Wextra -Wpedantic`, on ptasm's own targets only) are errors here (`PTASM_WERROR`). |
| `asan` | Same, instrumented with AddressSanitizer + UndefinedBehaviorSanitizer. Every change in this project gets run under this preset too, not just `test`. |
| `release` | `-O2` (RelWithDebInfo) build with the release-level tests: every example under Valgrind, determinism and ELF lint. Run by `scripts/verify.sh --release`. |
| `coverage` | clang source-based coverage of the test suite; `scripts/verify.sh --release` turns it into `build/coverage/report.txt`. |
| `tsan` | ThreadSanitizer (mutually exclusive with `asan`); ptasm has no threads, so this is for when it does. |
| `clang-tidy` | Builds with `clang-tidy` wired in via `PTASM_CLANG_TIDY`, scoped to this project's own hand-written targets (not the ANTLR-generated code or any fetched dependency -- see `CMakeLists.txt`'s comment on why). |
| `docs` | The API documentation of `libptasm` (the headers the tools share: `include/ptasm/cpu/`, `include/ptasm/util/`, `writers/Labels.h` and `Diagnostics.h`, with `docs/API.md` as its front page) with Doxygen, into `docs/doxygen/` (`docs/index.html` opens it); an undocumented declaration fails it. `verify.sh --release` builds it. |
| `default` | Release build, no tests. |

Running the built binary directly (after `cmake --build --preset test`):

```sh
./build/test/ptasm examples/SAP-1.asm -m machines/SAP-1.json -f bin -o out.bin
./build/test/ptasm --help   # full option reference
```

### Installing

```sh
cmake --preset default && cmake --build --preset default
cmake --install build/default --component ptasm --prefix <prefix>
```

installs `bin/ptasm`, the machine files in `share/ptasm/machines/` and
the licenses in `share/doc/ptasm/`. `--component ptasm` matters: without
it the fetched dependencies install their own headers and libraries too,
which ptasm doesn't need. An installed ptasm finds a bare `-m` name in
its `share/ptasm/machines`; `$PTASM_MACHINES` names a folder searched
first. `install-finds-machines` (a ctest) checks both.

### Fast iteration on a machine file

If you're just iterating on a machine file and don't want to rebuild
the test suite or touch the parser:

```sh
cmake --build --preset test --target run-my-source
```

Builds only the `ptasm` executable and runs it against
`examples/my-source.asm` + `machines/my-cpu.json` -- a dedicated scratch
pair for this purpose. Edit those two files freely; they're also wired
into `ctest` as a golden-file check, so don't leave experimental
breakage sitting in them.

### Regenerating the parser

Needed only after editing a grammar, `src/grammar/ptasm.g4` (the source
language) or `src/grammar/ptasmMachine.g4` (the strings inside a
machine file). Requires a JRE (e.g.
`sudo apt install default-jre-headless`):

```sh
cmake --build --preset test --target regen-parser
```

Writes into `src/grammar/generated/` -- review and commit the diff.
Building without running this after a grammar edit still works, but
prints a CMake warning that the generated parser is stale.

## Testing and golden files

**The standard check for every change is `scripts/verify.sh`.** It
runs the cheapest checks first, so a failure shows within minutes:

1. the repository's file checks, which need no build: the plan's tables,
   the trace, the change record, the generated files (`ctest -L static`);
2. clang-tidy on the C++ files changed against `HEAD`, in the
   `clang-tidy` preset's build (a changed header recompiles, and lints,
   what includes it); it fails if any check's warning count rose above
   `scripts/clang-tidy-baseline.txt`, which is empty, so any warning
   fails;
3. when a file under `include/ptasm/` has uncommitted changes, the API
   documentation (the `docs` preset: Doxygen, every declaration
   documented, warnings as errors); it says so and goes on where Doxygen
   isn't installed;
4. the `test` preset's build and every test;
5. the `asan` preset's build and every test;
6. no file under `tests/golden/` changed.

Options:

- `--lint-only` stops after steps 1 to 3: what the whole check would fail
  on before its builds, in minutes. Run it first, fix what it finds, then
  the whole check; a lint failure then costs minutes, not a whole run.
- `--base REV` lints the C++ changed against REV instead of `HEAD` (a
  branch's changes, say).
- `--asan-label LABEL` runs only the `asan` tests with that label, such
  as `doctest`, the unit suites (about a third of the `asan` time); the
  integration tests then run under `test` only, and under `asan` at
  release.
- `--times FILE` appends each step's time and exit code to FILE, one
  line each: `date,commit,asan,step,seconds,result`.
- `--docs` builds the API documentation even when no header changed.

- `--tidy` lints every file, not only the changed ones.
- `--update-tidy-baseline` rewrites that baseline. Use it after
  deliberately fixing (or accepting) warnings, and commit the result.
- `--allow-golden-changes` skips the golden check, for an intended
  output change after regenerating the golden file (below).
- `--release` then runs the release-level tests, which take several
  minutes: the `release` preset's `-O2` build and its tests, among them
  `example-checks-all`; a coverage report (`build/coverage/report.txt`,
  for aiming new tests, with no gate); and clang's static analyzer on
  `src/` (any finding fails; the tests are left out, since doctest's
  macros give false leaks); and fuzzing, `scripts/fuzz.sh`, for
  `PTASM_FUZZ_SECONDS` (default 60) per harness -- any finding fails.
  It implies `--tidy` and every `asan` test. Once everything has passed, it writes the
  verification report, `docs/qualification/VERIFICATION-REPORT.md`,
  for the release's commit (`docs/VERIFICATION.md`, §5).

**Fuzzing** on its own: `scripts/fuzz.sh [SECONDS]` builds the `fuzz`
preset (clang, libFuzzer, ASan, UBSan) and runs both harnesses in
`tests/fuzz/` (see its README); findings land in `build/fuzz/findings/`.

### What `ctest` runs

**Labels** pick a part of the suite: `ctest -L standalone` runs the
tests that need nothing beyond the build (the doctest suites, the CLI and
identity checks, `machine-file-includes`, `att-twins-match-intel`), and a
CPU's label (`rv32i`, `or1k`, `amd64`, `i386`, `msp430`, `testcpu-0`,
`sap-1`) the tests of that CPU. Together they are the minimum a user runs
on a build (the safety manual, AoU-2). `ctest -L static` runs the checks
of the repository's own files, which need no build (the plan's tables,
the trace, the change record, the generated files); `doctest` labels the
unit suites. Which tests are `standalone` is
reviewed with each release; `CMakeLists.txt` sets the labels, after every
test is registered.

The doctest suites, one per area, all through one harness
(`tests/harness.h`) with test CPUs in `tests/fixtures/`:
`test_examples` (each example against its golden files), `test_source`,
`test_encoding`, `test_elf`, `test_errors`, `test_frames` (unwind
information), `test_instruction_set`, `test_machine_file` (includes,
`replace`, models), `test_semantics` (semantics, facts, `abi`,
`--dump-forms`), `test_cli` and `test_diagnostics`. Then the scripted checks, each
registered only when the tools it needs are found:

| Check | What it proves | Needs |
|---|---|---|
| `cli-errors-block-output` | Exit codes, no output on error, `-w`, missing files | -- |
| `ptbsp-cli` (label `ptbsp`) | `ptbsp`'s command line: a board by name and by path, a board with a problem (reported, nothing written), `--version`, `--help` (`tests/ptbsp/cli.cmake`) | -- |
| `ptsim-cli` (label `ptsim`) | `ptsim`'s command line: a machine file by name and by path, with a board and with another processor's (reported, nothing written), a form written as bytes or semantics it doesn't translate (likewise), `--name`, `--version`, `--help`; the `or1ka` target's files as recorded, `tests/ptsim/golden/or1ka/` (`tests/ptsim/cli.cmake`) | -- |
| `ptsim-decodetree`, `ptsim-decode-qemu` (labels `ptsim`, `qemu`) | The recorded OR1K decoder is read by QEMU's `scripts/decodetree.py`; every word ptasm writes for `examples/OR1K.asm` and the semantics programs decodes to the same instruction under it as under QEMU's own `target/or1k/insns.decode`, or to none under both (`tests/ptsim/decode.cmake`, `decode_check.py`) | a QEMU source tree (`PTASM_QEMU_SOURCE_DIR`, or `PTASM_QEMU_DIR`'s parent) |
| `ptsim-qemu-model` (labels `ptsim`, `qemu-model`; at release, or configured with `-DPTASM_QEMU_MODEL=ON`) | The three-way check: the QEMU source tree copied once into the build folder, `ptsim`'s `or1ka` (with the `or1k-virt` board) and `riscv32a` (with `riscv-virt`) registered beside `or1k` and `riscv32` by `scripts/register_qemu.py`, one QEMU build holding all four; each CPU's semantics programs, and `tests/ptsim/qemu-model/program.c` (GCC, `-O0` and `-O2`) for OR1K, on the semantics tester and both QEMUs, equal but for the differences `tests/ptsim/qemu_model.py` lists; then the debugger hooks, `tests/ptsim/gdb_check.py`, on each pair (GDB's remote protocol; a GDB session on `or1ka` and `or1k` with GDB for OpenRISC 1000, a GDB session and an LLDB session on `riscv32a` and `riscv32`); then the interrupts: ptbsp's timer programs, a UART interrupt on each CPU and RISC-V's software interrupt (`tests/ptbsp/programs/`), linked with ptbsp's start-up code, each ending with exit 0 on both emulators (plan 0.3:E18.T63). Builds QEMU: about 7 minutes the first time with a warm compiler cache (much longer without), under 2 after | a QEMU source tree, as above; GCC for OpenRISC 1000 for its C program; `or1k-elf-gdb` (`PTASM_OR1K_GDB`), a GDB that takes RISC-V (`PTASM_GDB`: `gdb-multiarch`) and LLDB for the sessions; GNU ld for OpenRISC 1000 and for RISC-V for the interrupt programs |
| `ptsim-renode-stock` (labels `ptsim`, `renode`; needs `PTASM_RENODE_SOURCE`, `PTASM_RENODE_PORTABLE` and `-DPTASM_QEMU_MODEL=ON`, and runs after `ptsim-renode-build` and `ptsim-qemu-model`) | The Renode model against the stock models: each RV32I program of `semantics/rv32i/` and `rv32i-known/` runs on the generated `riscva` (the `riscv-virt` board's model, with M), Renode's stock `RiscV32` (privileged spec 1.12) and `ptsim`'s QEMU model `riscv32a`, each read through its GDB server at the program's last PC; the registers and stored bytes must be equal on the three, but for the splits `tests/ptsim/renode_model.py` lists (today: `exceptions.asm`, where the stock CPU keeps `mtval`'s old value on an ECALL from supervisor or user mode). A change to one translator rule fails it first. |
| `ptsim-sail`, `ptsim-sail-plant` (labels `ptsim`, `sail`) | Sail, RISC-V's formal specification, as a fourth reference: each program of `semantics/rv32i/` and `rv32i-known/` runs on the tester and on Sail from the same bytes, and the 32 registers, the PC and every byte stored must agree (`tests/semantics/sail_check.py`, through Sail's GDB server; Sail's default RV32 configuration changed as `tests/semantics/sail-rv32.json` says). The second swaps `SLL`'s operands in a copy of the machine file and passes only when `shifts.asm`, and it alone, differs | Sail 0.17.1 (`sail_riscv_sim`), Python |
| `ptbsp-link-rv32i-lld`, `ptbsp-link-rv32i-gnu`, `ptbsp-link-or1k` (label `ptbsp`) | A program assembled by ptasm, linked with `ptbsp`'s script (RISC-V by ld.lld and GNU ld, OR1K by GNU ld): no warning; each section and symbol where SPEC-ptbsp.md puts it; two segments, code and data; `.bss` takes no room (`tests/ptbsp/link.cmake`) | ld.lld, `riscv64-unknown-elf-ld`, `or1k-elf-ld`, `readelf` |
| `ptbsp-run-or1k`, `ptbsp-run-or1k-exit3`, `ptbsp-run-rv32i`, `ptbsp-run-rv32i-exit3`, `ptbsp-run-rv32i-lld`, `ptbsp-run-or1k-c`, `ptbsp-run-rv32i-c` (labels `ptbsp`, `qemu`) | `ptbsp`'s start-up code and linker script, with a `main` in ptasm assembly, run on QEMU's system emulator from reset (the program loaded with no CPU named): `main` checks `.data` was copied (linked with `--defsym __data_source=source`, so it must be) and `.bss` cleared, refills `.bss` and runs `_start` again; exit status 0; and a `main` returning 3, exit status 3 (`tests/ptbsp/run.cmake`); RV32I linked by GNU ld and ld.lld; the `-c` ones with a `main` in C (`tests/ptbsp/programs/main.c`), built freestanding | `or1k-elf-ld`, `riscv64-unknown-elf-ld`, ld.lld, `qemu-system-or1k`, `qemu-system-riscv32`; for C, `or1k-elf-gcc` and clang with RISC-V |
| `cli-options` | The options only the binary shows: a quiet successful run, `-p` and `--org`, `-v`, `-I` with `--semantics` and `--origins`, `--dump-machine`, `-g` with a format other than `elf` (`tests/cmake/cli_options.cmake`) | -- |
| `ident-rv32i`, `ident-testcpu-0` | ptasm's identity (SPEC §8) in ELF's `.comment`, the S0 header and the listing's first line, built independently from the version, commit, machine and `--dump-machine`'s SHA-256; none in Intel HEX; none anywhere with `--no-ident` | -- |
| `machine-file-includes` | A machine file that includes another assembles the same; `-MD` names both files | -- |
| `att-twins-match-intel` | Each example with an AT&T twin (`.s`, today TESTCPU-0) gives byte-identical output in every format | -- |
| `valgrind-amd64-elf` (label `release`) | The AMD64 example under Valgrind; at release only: `verify.sh` leaves the `release` label out but with `--release` | Valgrind; not under a sanitizer |
| `example-checks-amd64` | The AMD64 example, in every format: determinism and ELF lint (`tests/cmake/example_checks.cmake`) | `readelf` |
| `testcpu0-elf-matches-bin` | TESTCPU-0 as ELFCLASS32: every section's `objdump -s` bytes equal `-f bin` at its address | `objdump` |
| `link-pie-amd64` | The AMD64 example, the program in `tests/link/program.c` as clang compiles it, linked into a PIE with `tests/link/main.c` and run; the C compiler's own object must print the same | x86-64, a C compiler |
| `link-shared-amd64` | clang's position-independent code assembled by ptasm in both syntaxes, linked as a shared library and run: it must print what the C compiler's own object prints | x86-64, a C compiler, clang |
| `link-i386` | The same for i386 (ELFCLASS32, REL), linked with `ld -m elf_i386` | x86-64, clang, GNU ld |
| `link-msp430` | The same for MSP430, linked with `ld.lld`; checks the pointer table of ptasm's object and clang's | clang targeting MSP430, lld |
| `rtl-msp430` (labels `rtl`, `msp430`; needs `-DPTASM_OPENMSP430_SOURCE=` a clone of [openMSP430](https://github.com/olgirard/openmsp430) at `92c883a`, `-DPTASM_VERILATOR=` Verilator 5, Renode and `ld.lld`) | The semantics of `machines/MSP430.json` against its RTL reference: the programs of `tests/rtl/msp430/` run on the semantics tester, openMSP430 under Verilator and Renode's `CPU.MSP430X`; after each instruction the address, SP, C, Z, N, V and R4-R15 are compared, and at the end the data memory. Renode's differences must be exactly those of `renode-known.txt`. | Verilator 5 (with make and a C++ compiler), openMSP430's source, Renode, lld, Python |
| `link-rv32i`, `link-or1k` | The same for RV32I and OpenRISC 1000 against GCC, linked with GNU ld and run under QEMU | the GNU toolchain, QEMU |
| `link-pic-rv32i`, `link-pic-or1k` | The same with GCC's position-independent code (the GOT) | the GNU toolchain, QEMU |
| `isa-rv32i`, `isa-or1k` | Every form in `tests/fixtures/RV32I-all.asm` / `OR1K-class1.asm`, byte for byte against GNU as | the GNU assembler |
| `isa-rv32i-random`, `isa-or1k-random` | Every form `ptasm -I` lists, with random operands, every register in every position and each field's edges (a branch's farthest reach too, up to 1 MiB), byte for byte against GNU as (`tests/isa_random.py`, seed 1). A failure prints its seed and an offset-to-line map | the GNU assembler, Python |
| `isa-rv32i-random-fresh`, `isa-or1k-random-fresh` | The same with a fresh seed each run | the `release` preset |
| `compiler-survey-program`, `-loops`, `-data`, `-calls` (label `compiler`) | clang's own assembly for `tests/link/program.c` and `tests/compiler/*.c`, compiled each run at `-O0` and `-O2 -fno-vectorize -fno-slp-vectorize`, AT&T and Intel, assembled unmodified by ptasm and by llvm-mc: the objects must match in every section, relocation and symbol, `.eh_frame` aside (`tests/cmake/compiler_reference.cmake`, `tests/compiler/compare_elf.py`) | clang, llvm-mc, Python |
| `compiler-forms-amd64`, `compiler-directives-amd64`, `compiler-relaxation-amd64` (label `compiler`) | The same comparison for a line of every AMD64.json form (`scripts/gen-amd64.py --forms`), for GAS's directives and data, and for jumps at the edge of `rel8`'s reach | llvm-mc, Python |
| `compiler-pic-*`, `compiler-noplt-*` (label `compiler`) | The survey's comparison for clang's `-fPIC` output, and `-fPIC -fno-plt`'s calls through the GOT, with `tests/compiler/pic.c` too | clang, llvm-mc, Python |
| `compiler-formulas-amd64`, `compiler-formulas-intel-amd64`, `compiler-frames-amd64`, `compiler-deferred-amd64` (label `compiler`) | The same comparison for GAS's expressions in both syntaxes, `.cfi_*` unwind directives, and values known only after layout | llvm-mc, Python |
| `gcc-survey-rv32i-*`, `gcc-survey-or1k-*` (label `compiler`) | GCC's own assembly for the same C files, assembled unmodified by ptasm and by GNU as: the objects must match (`tests/cmake/gcc_reference.cmake`); RISC-V's GNU as with `-mno-relax` | GCC and GNU as for the CPU, Python |
| `gcc-pic-rv32i-*`, `gcc-pic-or1k-*`, `gcc-medany-rv32i-*`, `gcc-tls-rv32i`, `gcc-unwind-rv32i`, `gcc-unwind-or1k` (label `compiler`) | The same for GCC's position-independent code, RISC-V's `-mcmodel=medany` (linked too: the same executable as GNU as's object), local-exec TLS, and `.eh_frame` from `-fasynchronous-unwind-tables` | GCC and GNU as for the CPU (GNU ld for `medany`; `llvm-dwarfdump` for `unwind`), Python |
| `amd64-json-generated` | `machines/AMD64.json` is what `scripts/gen-amd64.py` writes | Python |
| `man-page-generated`, `man-page-lint`, `man-page-lint-ptbsp`, `man-page-lint-ptsim` | `docs/ptasm.1`, `docs/ptbsp.1` and `docs/ptsim.1` are what `scripts/gen-man.py` writes from SPEC §1, SPEC-ptbsp §1 and SPEC-ptsim §1 (run it after changing an option there), and `groff` reads each without a warning | Python; groff |
| `roundtrip-rv32i`, `-or1k`, `-i386`, `-msp430` | Every instruction of a generated source (`tests/isa_random.py`, seed 1) disassembles as written: mnemonic and operands, compared after each disassembler's own spelling (`tests/isa_roundtrip.py`) | the CPU's `objdump` (`llvm-objdump` for MSP430), Python |
| `roundtrip-rv32i-fixture`, `roundtrip-or1k-fixture` | The same for `RV32I-all.asm` and `OR1K-class1.asm` | the CPU's `objdump`, Python |
| `roundtrip-*-fresh` | The generated round trips with a fresh seed each run | the `release` preset |
| `debug-line-RV32I-all`, `-RV32I-sections`, `-OR1K-class1` | `-g`'s address-to-line rows (and sequence ends) equal GNU as `-g`'s for the same source, after `isa-*`'s rewrite (`tests/debug_line_reference.py`); with `llvm-dwarfdump`, the object also passes `--verify` | the GNU assembler and `objdump`, Python |
| `debug-lldb-backtrace-qemu` (label `debug`) | A backtrace through a call chain by ptasm's `.eh_frame`, in LLDB under QEMU (under Renode, LLDB doesn't unwind past frame 0 even for GNU as's object) | as below, `qemu-system-riscv32` |
| `debug-gdb-qemu`, `debug-gdb-renode`, `debug-gdb-backtrace-qemu` (label `debug`) | The same sessions in GDB (`session.gdb`, `backtrace.gdb`): ptasm's DWARF and `.eh_frame` read by both debuggers | a GDB that takes RISC-V (`PTASM_GDB`: `gdb-multiarch`, or a RISC-V GDB), GNU `ld` for RISC-V, Python; `qemu-system-riscv32` or Renode |
| `debug-lldb-qemu`, `debug-lldb-renode` (label `debug`) | A `-g` RV32I program (`tests/debug/count.asm`), linked at RAM, debugged in LLDB through the emulator's GDB server: a breakpoint by source line, registers, a step to the next line (`tests/debug/debug_session.py`, `session.lldb`) | LLDB, GNU `ld` for RISC-V, Python; `qemu-system-riscv32` or Renode |
| `isa-rv32i-m`, `isa-rv32i-m-llvm-mc` | `tests/fixtures/RV32I-m.asm` (the M extension, `--model virt`): its `.text` bytes are GNU as's and llvm-mc's for `rv32im` | `riscv64-unknown-elf-as` or `llvm-mc`, and `riscv64-unknown-elf-objcopy` |
| `semantics-rv32i`, `semantics-or1k`, `semantics-testcpu-0`, and `-fail` of each (label `semantics`) | The programs in `tests/semantics/<cpu>/` run from the CPU's micro-ops and meet their `; expect:` lines (one that needs another model than the default says `; model: virt`); those in `<cpu>-fail/` must each fail (`tests/semantics/ptsem.py`) | Python |
| `semantics-or1k-known`, `semantics-rv32i-known` (label `semantics`) | The programs in `tests/semantics/or1k-known/` and `rv32i-known/`, where QEMU's own `or1k` departs from the architecture manual, or `riscv32` from the system file's choice (a WARL `mtvec`), meet their `; expect:` lines, the manual's results; `ptsim-qemu-model` runs them on `or1ka`, which must agree, and on `or1k`, which must depart in exactly the registers its list gives | Python |
| `semantics-qemu-rv32i`, `semantics-qemu-or1k` (labels `semantics`, `qemu`) | The same programs at the base of the board file's `load` region (`machines/riscv-virt.board.json`, `or1k-virt`; `--org`; one that places itself with `.ORG` says where in a `; org:` comment), run by the tester and by QEMU's system emulator from the same bytes: every register, the flags and every byte stored must agree (`tests/semantics/qemu_check.py`, through QEMU's GDB server) | `qemu-system-riscv32`, `qemu-system-or1k`, Python |
| `abi-rv32i`, `abi-or1k` (label `abi`) | The machine file's `abi` block against the CPU's GCC: C types, argument, return and callee-saved registers, struct return, exception-handling registers, stack alignment, the breakpoint (`tests/abi/check-abi.py`); it lists what it can't probe | GCC and `objdump` for the CPU, Python |
| `perf-scaling-rv32i` (labels `release`, `perf`) | 4N blocks of RV32I code cost about 4 times N blocks (callgrind's instruction count, the machine file's loading taken off): the assembler stays linear (`tests/perf/scaling.py`) | Valgrind, Python; the `release` preset |
| `debug-info-verifies` | Every example with an `elf` block, assembled with `-g`, passes `llvm-dwarfdump --verify` | `llvm-dwarfdump` |
| `cpu-json-schema` | Every `machines/*.json` against `machines/machine_schema.json`, and each `<CPU>.system.json` against `machines/system_schema.json` (`tests/check-cpu-json.py`) | Python, `jsonschema` |
| `ticket-tracker-in-sync` | Every `plan/<V.R>/README.md` table matches its plan files (`scripts/update-tracker.py --check`) | Python |
| `sbom-in-sync` | `docs/qualification/sbom.cdx.json` is what `scripts/gen-sbom.py` writes | Python |
| `citation-version` | `CITATION.cff` names the version being built | -- |
| `spec-trace`, `trace-self-test` | Every SPEC requirement ID tested or marked inspection, and `TRACE.md` current (below, "Requirement IDs"); then `trace.py`'s own tests | Python |
| `validate-kit` | The validation kit (`scripts/validate.py`, below) on a made-up `ctest` result and on programs of its own | Python |
| `change-record`, `records-self-test` | Every closed plan item names its type, requirements, tests and release, each requirement and test existing, and `docs/qualification/CHANGES.md` current (`scripts/records.py --check`; only where the plan's Ticket files are); then `records.py`'s own tests | Python |
| `test-archive-self-test` | `scripts/test-archive.py`'s parsing and comparison (the script itself runs at release, on the Linux archive: `scripts/test-archive.py ARCHIVE --reference build/test`, with Docker and QEMU) | Python |
| (not a ctest test) `packaging/ci-compiler-build.sh EXPORT_DIR` | The exported tree's `test` preset built in `ubuntu:24.04`, pinned by digest (the CI's GCC 13.3), warnings as errors, before each snapshot and release (run at release, with Docker; exit 1 on a compiler error) | Docker |
| `compliance-map` | Every clause and practice of the compliance map's scope mapped once, and every document it names there (`scripts/compliance.py`) | Python |
| `verification-report-kit` | The verification report (`scripts/verification-report.py`) from a made-up build folder | Python |
| `example-checks-all` | Every example under Valgrind, determinism and ELF lint | the `release` preset |
| `prototype-*` | A private overlay's golden files (below) | the overlay |

To regenerate the AT&T twin after changing its Intel example:
`scripts/to_att.py <in.asm> <out.s> --ptasm <ptasm> --config <machine file>`.
The RISC link tests run their programs under QEMU's user-mode emulators;
if those aren't on `PATH`, point each build folder at a QEMU build once:
`cmake --preset test -DPTASM_QEMU_DIR=<qemu>/build` (and the same for
`asan`). The value stays in that folder's CMake cache. The same folder
gives the debugging tests `qemu-system-riscv32`; Renode is found on
`PATH` or given as its launcher, `-DPTASM_RENODE=<renode>/renode`, and
LLDB as `-DPTASM_LLDB` when it isn't on `PATH`.

`ptsim-sail` needs Sail's RISC-V model, release 0.17.1 and no other: from
<https://github.com/riscv/sail-riscv/releases/tag/0.17.1>, download the
archive for your system (on x86-64 Linux,
`sail-riscv-Linux-x86_64.tar.gz`) and unpack it outside the repository;
nothing is built. Sail is under the BSD two-clause licence; ptasm runs it
and holds no copy of it. Configure finds `sail_riscv_sim` on `PATH`, or
takes it as `-DPTASM_SAIL_RISCV=<sail>/bin/sail_riscv_sim`; without it the
two tests are left out.

The RTL references are simulated by Verilator 5 (v5.054), built from its
source tree with `autoconf`, `./configure` and `make`, not installed.
Configure finds `verilator` on `PATH`, or takes it as
`-DPTASM_VERILATOR=<verilator>/bin/verilator`.

`rtl-i386` (labels `rtl`, `i386`) runs `I386.json`'s output on ao486's RTL
and on Bochs (`docs/cpus/I386.md` §6). Both are downloaded and run, never
copied into ptasm: clone each at its commit and give configure the folders.

```sh
git clone https://github.com/MiSTer-devel/ao486_MiSTer <ao486>
git -C <ao486> checkout 7619c26e306fc575dddeaf9fa69ffb8fe151f230
git clone https://github.com/alfikpl/ao486 <bochs486>
git -C <bochs486> checkout df6eba123654fdf3e3058c6129d605ce1393e0db
cmake --preset test -DPTASM_AO486_SOURCE=<ao486> -DPTASM_BOCHS486_SOURCE=<bochs486>
```

It also needs `make`, g++, `llvm-mc`, `ld.lld`, `llvm-objcopy` and
`llvm-objdump`. Configure says when it leaves the test out.

### Validating ptasm in your setup

`scripts/validate.py` (standard-library Python) checks the ptasm you
built, where you will use it, and writes a Markdown report for a tool
qualification (`docs/SAFETY_MANUAL.md`, AoU-2 and AoU-8), shaped as
Eclipse S-CORE's Tool Verification Report: a header and the safety and
security evaluations pre-filled for you to complete (each `[integrator]`),
then the results below and the known defects this version still has:

```sh
python3 scripts/validate.py --ptasm build/default/ptasm --build build/test \
    --program firmware/main.s,RV32I --program firmware/start.s,RV32I \
    --board firmware/myboard.board.json --out validation.md
```

- **Versions**: ptasm's, and every tool the build found (from its
  `CMakeCache.txt`).
- **Requirements** (`--build`, a configured build with its tests): runs
  its `ctest` and reports each of SPEC's requirements passed, failed or
  not run, by the tests that cite it (`--results` reads an earlier
  run's `ctest --output-junit` file instead).
- **Your programs** (`--program SOURCE,MACHINE[,SYNTAX]`, repeatable):
  each assembled twice and compared (determinism); then compared,
  whole object, with the CPU's reference assembler (AMD64: llvm-mc;
  RV32I and OR1K: GNU as), or, without one, decoded by an independent
  disassembler (I386, MSP430; plain instruction sources only).
- **Your boards** (`--board BOARD[,LINKER]`, repeatable; `--ptbsp`, default
  the `ptbsp` beside `--ptasm`): `ptbsp`'s files for the board, a bare
  name or a path as `ptbsp` takes it (`docs/SPEC-ptbsp.md`): written twice
  and compared (determinism); assembled with the kit's own program for
  the processor and linked by your linker (default: the build's, GNU ld,
  or ld.lld for RV32I), every loaded section checked to be inside the
  board's load region and code at the reset address and each fixed
  vector, or `_start` at the board's `reset` (layout); and, for a board QEMU models (`riscv-virt`,
  `or1k-virt`), run from reset through a timer interrupt to exit 0
  (run). Your own board has no run here: test the item on the target
  (`docs/SAFETY_MANUAL.md`, AoU-16).

A check with no tool here is "not available", never passed.

It exits 1 if anything failed.

### Requirement IDs

Each statement in `docs/SPEC.md` that a test can pass or fail opens with
an ID, `[SPEC-<AREA>-<n>]` (`[SPEC-DIR-12]`): the area is SPEC's section
(`CLI`, `SRC`, `EXPR`, `DIR`, `SEC`, `MF`, `SEM`, `SYS`, `BRD`, `ENC`,
`OUT`, `ELF`, `LST`, `DIAG`, `LIM`), the number the next unused in it.
The other tools' specifications, `docs/SPEC-<tool>.md` (`ptbsp`'s area
`BSP`, `ptsim`'s `SIM`), share the same ID space. An ID is never
reused or renumbered: one taken out of SPEC is listed under "Retired
requirement IDs" with what replaced it. A statement checked by reading
rather than a test is `[SPEC-<AREA>-<n>; inspection]`.

Above SPEC, `docs/REQUIREMENTS.md` holds the tool requirements,
`[REQ-<n>]`, numbered and retired the same way: what ptasm must do for
its users. Each names the SPEC areas that refine it (`- **Refined by:**
`ELF`, ...`), and every SPEC area is under at least one.

A test cites the IDs it checks in a comment on the line above it:
`// SPEC-DIR-12` above a `TEST_CASE`, `# SPEC-DIR-12` above an
`add_test` in `CMakeLists.txt` or in a test script. `scripts/trace.py`
writes the trace table, `docs/qualification/TRACE.md`; rerun it after
changing any of the three. `ctest` checks it (`spec-trace`): every ID
tested or marked inspection, no ID twice, no citation of an ID SPEC
doesn't have, every tool requirement refined by SPEC's areas and every
area under one; every area implemented by one of ARCHITECTURE's
elements (§10, `[ARCH-<n>]`) and every source file one element's; every
`AoU-<n>` and `KD-<n>` cited defined, once, in the safety manual or the
known defects; and the table current. A new source file therefore needs its element in
ARCHITECTURE §10.

### Golden files

Most example tests are **characterization tests**: they diff ptasm's
output against a recorded file in `tests/golden/`, to catch regressions,
not to prove the output right. Where you can state the expected outcome
concretely -- a message, a byte sequence -- assert it directly instead
of adding another golden file.

**Regenerating a golden file** (whenever an example or a writer's output
changes on purpose): run the real CLI, not a hand edit, and match the
exact call the test makes:

- Check in `tests/test_examples.cpp` whether that `TEST_CASE` calls
  `runPipeline`/`runWriter` with `verbose = true`; the output differs
  by verbosity.
- For a verbose trace golden (`runPipeline`), drop the CLI's `Input:`
  line (`grep -v "^Input: "`); the harness never prints it. Warnings
  and errors go to stderr, so they're never part of a stdout golden.
- For a writer golden (`-f bin`/`hex`/`srec`/`elf`, `-l`), add
  `--no-ident` and redirect that output as is: the test's writer names
  no ptasm, so a new version or commit doesn't change the golden file.
- For `ptbsp`'s linker scripts, `ptbsp --board BOARD -o DIR`, then copy
  `DIR/link.ld` to `tests/ptbsp/golden/BOARD.ld`; it names no version.
- For `ptsim`'s target files, `ptsim qemu -m OR1K --board or1k-virt -o
  tests/ptsim/golden/or1ka`: the folder is the golden files, each as
  written; they name no version.

Then run `scripts/verify.sh --allow-golden-changes` -- the `asan` preset
as well as `test`: several real bugs here showed up only under `asan`.

## Verifying a release

From 0.2.5, each release's tag (`v<V.R.m>`) is signed with an SSH key
(git's SSH signing); the tags before it aren't signed. To check one, in
a clone of the published repository:

```sh
git -c gpg.ssh.allowedSignersFile=docs/qualification/allowed_signers tag -v v0.2.5
```

It prints `Good "git" signature for Northern.Developer.45th@gmail.com
with ED25519 key SHA256:Y9YBegujGGHoNWDNT4+i7fSY/S7XKtd0k/fV/KdJqAU`.
`allowed_signers` comes with the same clone, so check that fingerprint
somewhere else too: GitHub marks the tag "Verified" when the key is the
account's signing key.

From 0.3.1, each file of a release's GitHub Release (the archive, the
SBOM, the verification report) has a signature beside it, `<file>.sig`,
made with the same key in the `file` namespace. To check a download, you
need only the Release's files and `allowed_signers`. Fetch `allowed_signers`
from the release's signed tag, not from the Release page beside the file, so
the key and the file don't come from the same place:

```sh
curl -fsSL -o allowed_signers \
    https://raw.githubusercontent.com/northern-developer/Potassium/v<V.R.m>/docs/qualification/allowed_signers
ssh-keygen -Y verify -f allowed_signers \
    -I Northern.Developer.45th@gmail.com -n file \
    -s ptasm-<V.R.m>-linux-x86_64.tar.gz.sig < ptasm-<V.R.m>-linux-x86_64.tar.gz
```

Replace `<V.R.m>` with the release's version. `ssh-keygen` comes with
OpenSSH's client (`openssh-client` on Debian and Ubuntu), which a minimal
system may lack.

It prints `Good "file" signature for Northern.Developer.45th@gmail.com`
with the same key's fingerprint.

**Building the same ptasm again.** Its output is deterministic (the
same input gives the same bytes, `example-checks-*`); the binary itself
isn't checked to be bit for bit the same between machines. To rebuild
the ptasm a release was qualified with: check out the signed tag; use
the compiler and CMake versions in `docs/qualification/TOOLS.md` and the
`default` preset; and keep the dependencies fixed. CPM fetches them
from GitHub by version tag (`CMakeLists.txt`, listed in
`docs/qualification/sbom.cdx.json`), and a tag can be moved: for a
build that must not change, keep the copy the presets fetch into
(`.cache/cpm`, CPM's `CPM_SOURCE_CACHE`) and record its hashes. The ANTLR tool, needed only to regenerate the parsers, is
checked by SHA-256.

## A private CPU overlay

CPUs that use ptasm but aren't part of it can still be tested with it.
Keep their files in a folder outside the project, with `machines/`
(`<CPU>.json`), `examples/` (`<name>.asm` or `.s`; the machine is the
name up to the first `_` or `-`) and `golden/` (`<name>.bin.expected`,
`.hex.expected`, `.srec.expected`, `.listing.expected` for `-l`, and
`<name>.expected.txt` for the `-v` trace), and link it in as
`prototype` -- git ignores it:

```sh
ln -s <your folder> prototype
cmake --preset test                       # finds it; reconfigure after adding files
ctest --preset test -L prototype          # its golden-file checks
cmake --build --preset test --target update-prototype-goldens   # regenerate them
```

Every golden file there is a test, assembled through the real CLI
(`tests/cmake/prototype_golden.cmake`); the release tier also runs its
examples under Valgrind, determinism and ELF lint. Without the link,
nothing changes. `PTASM_PROTOTYPE_DIR` points it elsewhere.

## What the other docs are for

- **`docs/DESIGN.md`** -- what ptasm is for and the model it's built
  on. Start here.
- **`docs/ARCHITECTURE.md`** -- the pipeline, data model, boundaries,
  and where to make each kind of change.
- **`docs/REQUIREMENTS.md`** -- the tool requirements: what ptasm
  must do for its users, each refined by SPEC's areas.
- **`docs/SPEC.md`** -- the specification of ptasm's behavior as it
  stands: CLI, source language, directives, sections, the machine file
  format, encoding, output formats and diagnostics. Update it with any
  behavior change.
- **`docs/SPEC-ptbsp.md`** -- the same for `ptbsp`, the board-support
  tool: its command line and each file it writes.
- **`docs/SPEC-ptsim.md`** -- the same for `ptsim`, which writes
  emulator models: its command line and the QEMU target's files.
- **`docs/VERIFICATION.md`** -- how ptasm is verified: the levels of
  testing, the tiers each change and release must pass, the tools, the
  quality-assurance rules, and each release's verification report.
- **`docs/PROCESS.md`** -- how a problem and a change go from report
  to release, and the plan as the project's management.
- **`docs/CONFIGURATION.md`** -- what a version is made of, how
  versions and releases are fixed, the dependencies.
- **`docs/KNOWN_DEFECTS.md`** -- every defect found in a published
  release: the versions it affects, how to tell and how to avoid it. A
  fix of one adds its entry in the same commit.
- **`docs/SAFETY_MANUAL.md`** -- ptasm's assumptions of use, for
  qualifying it as a software tool (ISO 26262-8 clause 11).
- **`docs/qualification/`** -- for qualifying ptasm as a tool:
  `TOOLS.md`, what ptasm is built and checked with; `TRACE.md`, each
  tool requirement with its SPEC areas, and each SPEC requirement with
  the tests that check it; `TCL-ANALYSIS.md`,
  a tool classification to start from; `CYBERSECURITY.md`, the attack
  surface, supply chain and vulnerability handling; `CHANGES.md`, the
  change record: every change and problem by release; `COMPLIANCE.md`,
  each clause of the standards against the documents that address it,
  listed, not claimed; and `sbom.cdx.json`,
  its bill of materials, generated by `scripts/gen-sbom.py` (rerun it
  when a dependency or the version changes; `ctest` checks it).
- **`docs/USERS_GUIDE.md`** -- writing a machine file target file.
- **`docs/BOM.md`** -- the build every writer reads.
- **`docs/API.md`** -- libptasm's front page in the API documentation (the `docs`
  preset): what it is for and where to start in its headers.
- **`docs/cpus/`** -- per-CPU target notes, one per `machines/<CPU>.json`,
  listed in `docs/cpus/README.md`.
- **`ROADMAP.md`** -- the goals, the numbering of work, and where the
  plan is.
- **`plan/`** -- the plan: one folder per release (`plan/0.1/`), each
  with a `README.md` (its goal and a table of every Epic and Ticket),
  one file per Epic, a folder of Ticket files per Epic. This is the
  first place to look for *why* something is built the way it is.
  `plan/wishlist.md` holds work not yet placed.

## Adding work

The levels (`ROADMAP.md`, Numbering): an **Epic** is a goal, a
**Ticket** a bounded change or addition, from XS (housekeeping, once
an Addendum) to L. Epic and Ticket numbers are unique in the project:
a new one is the highest ever used, plus one.

1. **A Ticket**: create `plan/<V.R>/E<nn>/T<mm>-<short-slug>.md` (at
   least two digits, the next Ticket number in the project) starting
   `# <V.R>:E<n>.T<m>: <short title>`, then a `**Status:**` line, the
   instruction, reference and working notes, and implementation notes
   at the bottom. Link it from the Epic's `## Tickets` list.
2. **An Epic**: create `plan/<V.R>/E<nn>-<short-slug>.md` (the next
   Epic number in the project) starting `# <V.R>:E<n>: <title>`, with a
   `**Status:**` line, a `**Track:**` line and a `## Goal`.
3. Nothing new is an Addendum; the completed ones keep their IDs.
4. Run `scripts/update-tracker.py` to regenerate the release's table --
   never edit it by hand; a status lives only in its own file, as one
   of Unassigned, Assigned, In progress, Completed (with the release)
   or Dropped (with the reason).
5. If the work is a real design decision (anything touching the
   grammar, the assembler's core data model (`Statement`, `Bom`), or
   similar load-bearing structure) rather than a small, additive,
   backward-compatible change, write it up as Assigned with no design
   conversation yet, and have that conversation before writing any
   code: notes captured verbatim, decided and open parts kept apart,
   nothing implemented until agreed.
6. Once work starts, keep its write-up current as you go (what's done,
   what's still open, what was found along the way).
   While an item waits on a decision of the user's, it says so in one
   line after its `**Status:**` (and any `**Track:**` or `**Size:**`):
   `**Waits on:** the user -- the C library's licence`, removed once
   the decision is recorded in the item as "(the user, YYYY-MM-DD)".
   A new test that verifies a Ticket names it as `E<n>.T<m>`: a ctest
   `system-file-E18.T44`, a doctest case `TEST_CASE("E18.T44: the
   system file loads")`, so test results can be traced to the plan.
7. When it's done, list after its `**Status:**` what the change record
   needs, then run `scripts/records.py` (`ctest` checks it,
   `change-record`):

   ```
   - **Type:** change | problem
   - **Requirements:** SPEC-ELF-4 (changed), REQ-3 (added) | none: <why>
   - **Verified by:** test_elf; ident-rv32i | inspection
   - **Released in:** 0.2.5
   ```

   A problem logged in a release's issue log takes its
   `- **Released in**:` line the same way.
