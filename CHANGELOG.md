# Changelog

Notable changes to ptasm, newest first. Each release's full plan is in
`plan/<V.R>/` (`README.md`, then `README-0m.md` for each later release).
Versions are V.R.m: V.R is a planned release, m its published updates.

**Output changes**, first in each release, lists every change that can
make the same source, machine file and options give different output
(bytes, relocations, symbols, sections) than the version before: what a
user re-checks before moving to that version. Each names the plan item
that made it (`0.2:E13.A5`), whose entry in the change record
(`docs/qualification/CHANGES.md`) is marked so. `KD-<n>` is the defect's
entry in `docs/KNOWN_DEFECTS.md`. Changes to the listing alone are
marked as such; new features that only accept what was an error aren't
listed.

## [0.3.4] -- 2026-12-26

### Output changes
- **Code for a CPU with `c` on gets smaller** (RV32I's `--model c`): a base instruction is written as its compressed form wherever llvm-mc writes one, and code alignment pads as llvm-mc does (`0.3:E20.T106`). `.option norvc` gives the 32-bit forms.

### Added
- **Ibex**: RV32I's model `ibex` (`--model ibex`): RV32IMC with Zicsr, Zifencei and the machine-mode privileged instructions, and only Ibex's CSRs. The models `csr-instructions` and `priv-instructions` hold the instructions without the registers; the other models are as they were. `ptsim` applies a system file's `models`: the applied model's reset values and `memory`, which were checked and then ignored. (0.3:E20.T30)
- **MSP430 semantics, checked against RTL**: the nine instructions of `machines/MSP430.json` have semantics, and `rtl-msp430` (`PTASM_OPENMSP430_SOURCE`, `PTASM_VERILATOR`) compares them instruction by instruction with openMSP430 under Verilator and with Renode's `CPU.MSP430X`, whose one difference on them (`CMP`'s V with the source 0x8000) is listed. `MOV Rd, Rs` encodes as before; the semantics tester takes the encoding with more fixed bits (0.3:E20.T103).
- **I386 checked against RTL**: `rtl-i386` runs ptasm's `I386.json` output on ao486 under Verilator and on Bochs, the state equal after each instruction and the bytes equal to `llvm-mc`'s; configured with `PTASM_AO486_SOURCE` and `PTASM_BOCHS486_SOURCE`. (0.3:E20.T104)
- **RV32I compressed automatically**: with `c` on, a base instruction is written as its 16-bit form wherever llvm-mc writes one; `.option rvc` and `norvc` turn it on and off, and `push` and `pop` save it. Code for the `virt` model, and so the `riscv-virt` board, gets smaller. `BEQZ` and `BNEZ`, also without `c`. (0.3:E20.T106)
- **RV32I's C extension, written directly**: a model `c` with each RV32C instruction but the floating-point ones (`c.addi a0, 1`), as GNU as and llvm-mc write them, and `EF_RISCV_RVC` in its objects. (0.3:E20.T29)
- **`ptsim` takes CPUs with 16- and 32-bit instructions**: a decoder per width, RV32I's `c` among them, reserved words illegal; RV32I's `virt` model now has `c`, and its `misa` names M, C and its supervisor and user modes. (0.3:E20.T96, E19.T124)
- **RV32I's M extension**: a model `m` with `MUL`, `MULH`, `MULHSU`, `MULHU`, `DIV`, `DIVU`, `REM` and `REMU`, with RISC-V's results for division by zero and signed overflow in their semantics; a model `virt` (`bare-metal` and `m`), which `riscv-virt.board.json` now names, so `ptsim`'s target for the board has them. `-m RV32I` alone is unchanged. A semantics program may name its model, `; model: virt`. (0.3:E20.T28)
- **Register classes in machine files**: `classes` names lists of general registers, and a `reg` field's `"class"` takes only those, holding the low bits of the register's number (RISC-V's `x8`-`x15` in 3 bits); another register is an error naming the class. `--dump-forms` gives a field's `class`. RV32I's `c` uses them. (0.3:E20.T29)
- **`same` and `nonzero` in machine files**: an instruction with its own encoding may say which instruction it means (`"same": "ADDI rd, rd, imm"`) and takes its semantics from it; `nonzero` lists operand fields that must not be 0; `hint` lists those that, at 0, make it a HINT. An `imm` field's `"unsigned": true` refuses a negative number, and `"signedFrom": 20` takes a 20-bit number equal to the field's sign-extended value (`c.lui`). (0.3:E20.T29)
- **A generated Renode CPU model**: `ptsim renode -m MACHINE -o DIR [--name NAME]` writes a machine file's CPU as a Renode target: tlib's `arch/<name>/` files, `insns.decode` and the CPU's C# class (`<Name>.cs`; registers `R0` to `R31` and `PC`); `register_renode.py` (installed beside `register_qemu.py`) puts it into a Renode source tree and builds its library. For 32-bit CPUs with no delay slot; interrupts and a full platform come later. `ptsim-renode-run` runs `count.asm` on the generated RV32I and on Renode's own `RiscV32` with the same result. USERS_GUIDE: "Running the target in Renode". (0.3:E19.T25)

- **`ptbsp` writes a Renode platform**: `ptbsp --board riscv-virt -o DIR` also writes `board.repl`, the board's memory, devices, interrupts and CPU (Renode's `RiscV32`, or the class `--renode-cpu NAME` names) as a Renode platform, from new `renode` entries in `devices.json` (and its schema); the stop device is a Python peripheral that logs `ptbsp exit status N`. `ptbsp-renode-riscv-virt` runs the RV32I board programs in Renode with it, each ending as under QEMU; the new `RV32I-hello.asm` prints a line through the UART under both (`ptbsp-run-rv32i-hello`). USERS_GUIDE: "Running a board in Renode". (0.3:E19.T86)

- **Debugging the generated Renode CPU**: its class gives Renode's GDB server the machine file's `debug.gdb` feature (the QEMU model's register names, order, widths and types, the registers' ABI names included), so LLDB and GDB break by line, step, backtrace and read registers by name through `machine StartGdbServer`; a breakpoint inside a block now stops at its address. `debug-lldb-renode-model`, `debug-gdb-renode-model` and their `backtrace` runs (`debug_session.py --renode-cpu`) debug it, using the library `ptsim-renode-build` made. USERS_GUIDE: "Running the target in Renode". (0.3:E19.T26)

- **The Renode model checked against the stock models**: `ptsim-renode-stock` (`tests/ptsim/renode_model.py`) runs every RV32I program of QEMU's check on the generated `riscva`, Renode's stock `RiscV32` and `ptsim`'s QEMU model, each stopped at the program's last PC and read through its GDB server, and compares the registers and the bytes stored. The library is built from the `riscv-virt` board's model, `virt`, so M is checked too. This needed a fix: `ptsim renode` wrote MULHSU with `tcg_gen_mulsu2_i32`, which tlib doesn't have, so a model with M didn't build; it now uses `mulu2` and corrects the high half. Every program agrees on the generated CPU and the QEMU model; the stock CPU differs on two: `exceptions.asm`, in `mtval` after an ECALL from supervisor or user mode (it keeps the last illegal instruction's bits, where the others give 0, as the spec says), and `misa.asm` (its `misa` can be written, which the spec allows). (0.3:E19.T87)

- **Sail as RV32I's fourth reference**: `ptsim-sail` (`tests/semantics/sail_check.py`) runs every RV32I semantics program on Sail, RISC-V's formal specification, and compares the registers, the PC and the stored bytes with the semantics tester's; all agree. `ptsim-sail-plant` checks that a wrong `SLL` rule is caught. Needs Sail 0.17.1, downloaded, never part of ptasm; without it (`PTASM_SAIL_RISCV`) both tests are left out. (0.3:E20.T110)

### Changed
- **The exported tree is built with the CI's compiler before each snapshot and release**: `packaging/ci-compiler-build.sh EXPORT_DIR` builds the `test` preset in `ubuntu:24.04` (pinned by digest; GCC 13.3, the CI runner's), warnings as errors, in a container of 2 CPUs and 4G, so a warning only that compiler gives is caught before the export is public; it exits 1 on the compiler's errors and prints them. (0.3:E21.T95)
- **The Linux build is tested unpacked at release**: `scripts/test-archive.py ARCHIVE --reference BUILD_DIR` unpacks the archive in a clean container (`almalinux:8`, `ubuntu:22.04`, `ubuntu:24.04`, digests printed), compares what its tools make with the reference build's, runs the 23 `ptbsp-run-*` programs on the archive's `ptasm` and `ptbsp` with a cleared environment, and fails on any difference or any build-machine path in the binaries. (0.3:E21.T81)
- **The Linux build runs on glibc 2.28 or later** (RHEL 8, Debian 10, Ubuntu 20.04 and later), where 0.3.3's needed glibc 2.38: `packaging/build-linux.sh EXPORT_DIR OUT_DIR` builds the archive in the `manylinux_2_28` image (GCC 14, pinned by digest) with the C++ and GCC runtimes linked in; checked on `almalinux:8`, `ubuntu:22.04` and `ubuntu:24.04`. (0.3:E21.T80)
- **The Linux build says how to use it**: the install holds `share/doc/ptasm/README-linux.md` (what is in the archive, the system it needs, `PATH`, the man pages, the `*.start.asm` and `*.trap.asm` templates, `register_qemu.py`'s arguments, where the documentation is; every link absolute to the release's tag) and two examples, `share/ptasm/examples/SAP-1.asm` and `RV32I.asm`. `install-finds-machines` checks the README and assembles both examples. (0.3:E21.T77)
- **A tree without git names its release**: a build from an exported source (no `.git`) reads the release from its `RELEASE` file, so its objects' identity names it, where a repository build names its commit. (0.3:E21.T79)
- **No build path in the released binaries**: a release build no longer
  looks a bare `-m` name up in the source tree's `machines/`, a path the
  binaries carried from the build machine; a development build still
  does. A release-tier test, `install-no-build-paths`, fails on any path
  of the build machine in the installed binaries. (0.3:E21.T76)
- **OpenSSF Scorecard's results are published**, and the README shows
  its badge: `scorecard.yml` publishes each run to the public Scorecard
  API (7.3 at 0.3.3's push). (0.3:E21.T82)
- **Checking a download needs only the Release**: `SECURITY.md` and
  `docs/GETTING_STARTED.md` name no release's files, fetch
  `allowed_signers` from the signed tag's raw URL, and say `ssh-keygen`
  comes with OpenSSH's client. (0.3:E21.T84)
- **No developers' machine files in the install**: the installed
  `machines/` leaves out the developers' `my-cpu.json`, and `TESTCPU-0`'s
  description names no file a user doesn't have. (0.3:E21.T78)

### Fixed
- **The board's own model runs, and is applied, everywhere** (0.3:E19.T124): `ptbsp`'s `board.repl` names `c` when the board's model has it, so Renode runs `riscv-virt`'s compressed code; `ptsim qemu -m RV32I --board riscv-virt` applies the board's model, `virt`, where it took the file's default.
- **`register_renode.py` builds a target written again with another model** into the same folder: it took a decoder left by the earlier run for the new target's. (0.3:E19.T124)
- **`ptbsp --renode-cpu` takes only a class name**, and `--dump-forms` gives a field's `unsigned`. (0.3:E19.T124)
- **`register_qemu.py` and `register_renode.py` write over no files but `ptsim`'s** (KD-14): a target named as one of QEMU's or Renode's own (`riscv`, or `riscv64`, which has no folder of its name) replaced that CPU's files; now the script stops, naming the file, with nothing changed. (0.3:E19.T109)
- **A target's name is checked** (KD-15): `ptsim`'s `--name`, or the default from `cpuName`, must be a letter, then letters, digits or `_`; `9x` or `a-b` gave C that doesn't compile. (0.3:E19.T109)
- **`ptbsp --renode-cpu` writes a platform Renode loads**: the CPU has a `cpuType` alone, the others being the stock class's; `ptbsp-renode-riscva` runs two of the board's programs on the generated CPU. The stock CPU's `cpuType` names `m` when the board's model has it. (0.3:E19.T109)
- **`ptsim` refuses what it would get wrong**: a form with `nonzero` fields, which its decoder ignored, and, for `ptsim renode`, a big-endian CPU. `--dump-forms` lists a form's `nonzero` fields. (0.3:E19.T109)
- **`ptbsp`'s Renode platform names privileged spec 1.12**: `board.repl` gives the CPU `PrivilegedArchitecture.Priv1_12` (it gave `Priv1_10`), so in Renode MRET and SRET to a lower mode clear `mstatus.MPRV`, as under QEMU. (0.3:E19.T97)

## [0.3.3] -- 2026-12-23

### Added
- **Signed release files**: each file of a GitHub Release, from 0.3.1,
  has a `.sig` beside it, made with the release key; `SECURITY.md` says
  how to check a download, and `allowed_signers` allows the key for
  files. (0.3:E26.T53)
- **Dependabot** keeps the workflows' pinned actions current, weekly;
  `docs/PROCESS.md` says how its pull requests are reviewed.
  (0.3:E26.T52)
- **`tests/golden/README.md`**: what the golden files are and how each is
  regenerated; the ELF one is a test fixture, never run. (0.3:E26.T55)
- **CodeQL** analyses ptasm's C++ on each push to `main`, each pull
  request and weekly, with the `security-extended` queries; its findings
  are in the repository's code scanning. (0.3:E26.T54)
- **Two kinds of reserved bit** in a machine file's formats: `zeros`
  (must be 0) and `ignored` (don't care), for a decoder; both encode as
  0, so output is unchanged. `unused` still loads, as `zeros`. OR1K's
  reserved ranges are `ignored`, as QEMU and LLVM decode them; MSP430's
  are `zeros`. (0.3:E18.T20)
- **No OR1K or RV32I instruction is written as fixed bytes**: bare `l.nop`,
  `l.rfe`, `ECALL`, `EBREAK`, `FENCE`, `MRET`, `SRET`, `WFI` and `FENCE.I`
  are forms with fields, so their reserved bits are marked; OR1K's `alu_op`
  leaves out the bits QEMU's decoder ignores. Output is unchanged.
  (0.3:E18.T57)
- **`ptsim`**, a third tool beside `ptasm` and `ptbsp`: `ptsim qemu -m CPU
  -o DIR` writes the CPU's decoder for QEMU, `insns.decode`, from the
  machine file (`docs/SPEC-ptsim.md`). OR1K's matches QEMU's own decoder on
  every instruction of the examples. (0.3:E18.T57)
- **`ptsim` writes the whole QEMU target**: besides the decoder, the
  translator (`translate.c`, each instruction's semantics as TCG), the CPU
  state from the register list (`cpu.h`, `cpu.c`), its helpers and QEMU's
  build files for the folder; `--name` names the target (OR1K's is
  `or1ka`). (0.3:E18.T58)
- **`or1ka` builds in QEMU**: with `--board`, `ptsim` writes the board
  from its board file, with QEMU's own devices, and QEMU's configuration;
  `register_qemu.py` adds the target beside `or1k`. The
  three-way check, `ctest -L qemu-model` (at release, or with
  `-DPTASM_QEMU_MODEL=ON`), runs the OR1K semantics programs and GCC's
  output on the semantics tester, QEMU's `or1k` and `or1ka`.
  (0.3:E18.T60)
- **`or1ka` takes exceptions as OR1K's system file says**: the saved PC,
  status and address, the entry state, the delay-slot flag and the
  vector; reset values; read-only and fixed bits; SPR access by mode;
  misaligned loads and stores trap. A new semantics program,
  `privilege.asm`, runs on the tester and both QEMUs. (0.3:E18.T59)
- **QEMU's departures from the OR1K manual are tested**: a program each
  for `l.sub`'s overflow, a refused SPR access and a misaligned access
  (`tests/semantics/or1k-known/`); `or1ka` gives the manual's results,
  and the three-way check requires QEMU's `or1k` to depart in exactly the
  listed registers. (0.3:E18.T19)
- **`riscv32a`, RV32I as QEMU's TCG**: `ptsim` writes RV32I whole, with
  its system file (a vector in `mtvec`, ECALL's cause by the mode, CSR
  access from the address, MRET and SRET, fields of `mstatus`) and the
  `riscv-virt` board; it builds beside QEMU's `riscv32`. The three-way
  check runs the RV32I semantics programs on the tester, `riscv32` and
  `riscv32a` too, and QEMU's RISC-V CPU in the semantics checks is now
  the bare RV32I with only what `RV32I.system.json` describes (Zicsr,
  Zifencei, S and U modes, PMP, privileged spec 1.12). (0.3:E18.T24)
- **A debugger sees the generated CPUs as QEMU's own**: the machine file's
  new `debug.gdb` gives GDB's feature, register order and architecture
  (`OR1K.json` and `RV32I.json` have it); `ptsim` writes the target
  description from it, and a stock GDB for OpenRISC 1000 and LLDB debug
  `or1ka` and `riscv32a` as they do QEMU's `or1k` and `riscv32`, checked
  in the three-way check. (0.3:E18.T18)
- **Interrupts in the generated targets**: the system file's interrupt
  inputs become the CPU's inputs, taken by priority as their enables and
  the new `privilege.interruptEnable` allow; OR1K's tick timer, from the
  new `timer` key; the registers' effects (`jump`, `levelStatus`, `warl`,
  the new `previousPc`, and a block ending after a register write); and,
  for `riscv-virt`, a CLINT and a PLIC of `ptsim`'s own. Each board's
  devices are connected; a timer, a UART and RISC-V's software interrupt
  reach their handlers on `or1ka` and `riscv32a` as on QEMU's own. The
  semantics tester follows `jump`, `levelStatus` and `warl`.
  (0.3:E18.T63)
- **A board may give the CPU's reset address**, `"reset"` (a region's
  name or an address), where the system file gives none, as RISC-V
  leaves it to the implementation; `riscv-virt` resets at `ram`, and
  `riscv32a` starts there as QEMU's own `virt` reaches it. The kit's
  layout check finds `_start` there. (0.3:E18.T64)
- **Man pages for `ptbsp` and `ptsim`**, `ptbsp.1` and `ptsim.1`,
  generated from their specifications' command lines as `ptasm.1` is,
  and installed beside it; `register_qemu.py`, which puts `ptsim`'s
  target into a QEMU source tree, installed in `share/ptasm/`.
  (0.3:E18.T69)

### Changed
- **The compilers ptasm needs are named and checked** (0.3:E25.T72): GCC 13
  or newer, or Clang 17 or newer, for `std::format`; an older one stops at
  configure, saying so, instead of failing midway through the build.
- **Built with the compiler's warnings on** (0.3:E26.T66): ptasm's own
  targets build with `-Wall -Wextra -Wpedantic`, with no warning, and the
  `test` preset makes them errors (`PTASM_WERROR`); generated and fetched
  code is left out.
- **GDB is checked on RISC-V too** (0.3:E18.T62): with a GDB that takes
  RISC-V (`gdb-multiarch`, found as `PTASM_GDB`), ptasm's `-g` RV32I
  program is debugged in GDB beside LLDB, under QEMU and Renode, and the
  three-way check runs a GDB session on `riscv32a` and `riscv32`.
- **`ptbsp` refuses a board that resets away from `_start`** (0.3:E18.T62):
  where the vectors are read from a register, `_start` is at the load
  region's base, and a reset address anywhere else is an error at the
  board file, where it was a layout that didn't run.
- **`ptsim` reports each problem at its own file** (0.3:E18.T62): a
  system file's, board's or device catalogue's entry it can't write is
  reported there, not at the machine file.
- **`ptsim` checks its own templates** (0.3:E18.T62): each `@KEY@` is
  filled in one pass, so a value is never filled in turn, and a key made
  twice, a file made twice, or a marker left unfilled is an error, where
  before the first value silently won and the marker was written out.
- **One way to name a board, and the same diagnostics options, in every
  tool** (0.3:E18.T62): `ptbsp --board BOARD -o DIR`, not a bare `BOARD`;
  `ptsim qemu --board BOARD` without `-m`, the board naming its machine;
  `--diagnostics-format` and `--fatal-warnings` in `ptbsp` and `ptsim`,
  as in `ptasm`. `ptasm`'s `--arch`, a second name for `-m`, is gone.
- **"Machine file" is its one name** (0.3:E18.T62): the messages, the
  help, the docs and the man page no longer say "cpu file" or
  "cpu.json", and its schema is `machines/machine_schema.json`, as the
  others are `system_`, `board_`, `devices_` and `settings_schema.json`.
  A machine file's `"$schema"` names the new file.
- **Every format file is at schema version 2** (0.3:E18.T62): `"kind"`
  (`"machine"`, `"system"`, `"board"`, `"devices"`, `"settings"`) and
  `"schemaVersion": 2` replace `"format": 1`, and the names agree across
  the formats:
  - the system file's `"cpu"` and the board's `"processor"` are
    `"machine"`, as in the settings file;
  - a system field is `{"bits": width, "lsb": lowest}`, as a machine
    file's is, not `{"bits": [hi, lo]}`;
  - a system register or field's `"readOnly": true` is `"access": "r"`,
    as in the device catalogue, and a register's lowest modes,
    `"access": {"read", "write"}`, are `"privilege"`;
  - a board device's `"irq"` is `"interrupts"`, and `"props"` is
    `"properties"` in the board and the catalogue.

  A version-1 file is refused, naming each renamed key. `ptasm
  --tidy-machine FILE` prints it at version 2, and the new
  `--tidy-system FILE` and `--tidy-board FILE` do the same for the
  other formats. The settings file ptasm writes is at version 2.
- **`ptbsp` writes hex in lower case** (`. = 0xc00;`, `.EQU PTBSP_STOP_MASK, 0xff`),
  as `ptsim` does: the helpers every tool shares are now written once.
  (0.3:E18.T62)
- **`scripts/verify.sh` runs the cheapest checks first**: the
  repository's file checks (`ctest -L static`), then clang-tidy on the
  C++ changed against `HEAD` (`--base REV`), before any build of the
  tests, so a lint finding fails in under a minute. `--asan-label LABEL`
  runs only that label's `asan` tests (`--release` runs them all);
  `--times FILE` records each step's time. (0.3:E25.T50)
- **`SECURITY.md` links its two channels**: the issue tracker and
  private vulnerability reporting, now turned on. (0.3:E26.T51)
- **`SECURITY.md` says a report is acknowledged within 14 days.**
  (0.3:E26.T61)

## [0.3.2] -- 2026-12-11

The plan and its checks; ptasm itself is unchanged.

### Output changes
- None.

### Changed
- **`scripts/verify.sh` builds the API documentation when a public
  header changed** (or with `--docs`), so a declaration left undocumented
  fails the change, not the release. (0.3:E9.A1)
- **The plan's Epic and Ticket numbers are unique in the project**: the
  open items moved off repeated numbers (0.3:E1 QEMU is now E18, its
  system layer E18.T44), each keeping its old ID in a `**Was:**` line,
  which the change record (`scripts/records.py`) resolves; Epics carry a
  track and releases a process level (`ROADMAP.md`, Numbering).
- **A plan item waiting on the user says so** in a `**Waits on:**` line,
  and a new test names the Ticket it verifies (`E18.T44`), so test
  results trace to the plan (`docs/GETTING_STARTED.md`). (0.3:E25.T49)
- **clang-tidy checks every C++ target**, the CLI, diagnostics and
  instruction-set tests and `ptbsp` included, and `scripts/verify.sh
  --tidy` shows a failed clang-tidy build's log. (0.3:E25.T48)

## [0.3.1] -- 2026-12-07

### Output changes
- **RV32I's and OR1K's machine hash differs**: their machine files gained
  `syntaxes.intel.extensions`, part of the machine as loaded, so the
  identity's `sha256:` differs; the bytes and relocations don't.
  (0.3:E7.A4); and `spaces`, with their CSR and SPR semantics (0.3:E1.T1).

### Changed
- **`ptbsp`'s tool requirement split in three**: REQ-20 (the linker script),
  REQ-21 (the start-up code) and REQ-22 (the trap entry), each traced to its
  own SPEC requirements; a tool requirement's "Refined by" may now name
  single SPEC requirements as well as areas (`docs/qualification/TRACE.md`).
  (0.3:E6.T4)
- **Register spaces are declared** (SPEC-MF-96): a machine file whose
  register or form names a space (`spr`, `csr`) gives it in a top-level
  `"spaces": { "spr": { "bits": 16 } }`; an undeclared one is an error,
  so a misspelt name can't make a new space. (0.3:E1.T1)
- **No silent target** (SPEC §1.1): a run without `-m` no longer
  assembles for `my-cpu`, nor without `-f` for `bin`. Each is an error,
  unless the settings file gives a default; a command line that names
  its machine and format is unchanged. (0.3:E7.T1)
- **Messages name their level as GCC does** (SPEC §9.1): a fatal
  problem (a machine file that can't be read, an output file that can't
  be written) is `fatal error:`; JSON's `severity` is `fatal`, and every
  JSON message and SARIF result carries its RFC 5424 number, `syslog`
  (2 fatal, 3 error, 4 warning, 5 notice). An instruction's accepted
  forms moved out of the error into a note after it. (0.3:E7.A3)
- **An option given twice is an error** (`--pic --pic`, `-f bin -f elf`;
  CLI11 took the last), and so is an option with its opposite;
  `--defsym` and `--include-dir` are repeated to build their lists.
  (0.3:E7.T1)

### Added
- **A public check**: GitHub Actions builds ptasm and runs its tests on
  Ubuntu for every push to a branch, every pull request and every release
  tag (`.github/workflows/ci.yml`); and OpenSSF Scorecard on `main`, its
  results not yet published (`.github/workflows/scorecard.yml`). (0.3:E9.T1)
- **`CITATION.cff`**: how to cite ptasm, which GitHub shows as "Cite this
  repository"; `citation-version` checks it names the version built.
  (0.3:E9.T1)
- **The validation kit checks boards**: `scripts/validate.py --board
  BOARD[,LINKER]` writes `ptbsp`'s files twice and compares them, links
  them with the kit's own program and checks the layout against the
  board, and runs the program on QEMU for a board it models; the
  report's safety evaluation gains UC5. (0.3:E6.T4)
- **`ptbsp` in the qualification documents**: the tool classification's
  malfunctions B1-B6 and use case UC5, `ptbsp`'s files in the item; the
  safety manual's assumptions of use for them, AoU-15 (kept as written)
  and AoU-16 (tested on the target from reset); and `ptbsp` in TOOLS,
  VERIFICATION, COMPLIANCE and KNOWN_DEFECTS. (0.3:E6.T4)
- **`ptbsp` writes a trap entry**, appended to `start.asm` from the
  processor's `<CPU>.trap.asm`: a weak `<name>_handler` for each of the
  system file's exceptions, called through a table by number with a pointer
  to the saved registers, PC and status (`PTBSP_FRAME_*`, laid out from the
  machine file's ABI); a weak `default_handler` exits with 128 plus the
  number. OR1K: a slot at each vector, placed by `link.ld`, and a tick
  interrupt reaching its handler on QEMU. RV32I: one entry, set in `mtvec`
  by `_start` first of all, and a machine timer interrupt reaching its
  handler on QEMU. `ptbsp` also writes `board.inc`, every `PTBSP_*`
  constant, which `start.asm` includes and a program may too (assembled with
  `--include-dir`). On QEMU, both CPUs: an unhandled illegal instruction exits
  128 plus its number, a syscall handler's change to the frame comes back,
  and so does a handler in C (SPEC-BSP-4, SPEC-BSP-7, SPEC-BSP-8,
  SPEC-BSP-9, SPEC-BSP-10). (0.3:E6.T3)
- **`start.asm`'s header gives every board device's address**:
  `PTBSP_<DEVICE>_BASE` and `PTBSP_<DEVICE>_<REGISTER>` for each register in
  the catalogue (`PTBSP_CLINT_MTIMECMP`), so a program finds its devices
  from the same board file as the linker script (SPEC-BSP-7). (0.3:E6.T3)
- **The settings file**, `ptasm-settings.json` in a machines folder: a
  default for each option a run without `-m` leaves out, each one used
  a warning at that file. `--<option>-default VALUE` and
  `--<option>-default-clear` change it, `--show-defaults` shows it,
  `--no-settings` ignores it; `-m` always ignores it. An opposite for
  each yes/no option (`--no-pic`, `--no-pad`, `-g0`, `--ident`,
  `--no-warn`, `--no-verbose`, `--no-MD`) and an unset form for the rest
  (`--no-org`, `--syntax auto`, `--model default`, `--no-defsym`,
  `--no-include-dir`). (0.3:E7.T1)
- **`--fatal-warnings`**, GNU as's: every warning is an error, so
  nothing is written; `--no-fatal-warnings` undoes its default; with
  `-w` it is an error. (0.3:E7.A3)
- **Notes** (GCC's `note:`) after the message they explain: where a
  label or constant defined again was first defined, an instruction's
  accepted forms, and the `.include` chain that led to a line in an
  included file. (0.3:E7.A3)
- **A machine file's format version**: an optional top-level
  `"format": 1`. A file in a later format than this ptasm reads is
  refused with one message, that it needs a later ptasm, before any of
  its keys are checked. The machine as loaded, and so its hash in the
  identity, doesn't include it. (0.3:E7.A1)
- **`.option push` and `.option pop`** (SPEC-DIR-47), as GNU as and
  llvm-mc read them: `.option pic`/`nopic`'s state saved and restored, so
  a block can be position-independent and the code after it not. A `pop`
  with nothing pushed is an error. (0.3:E7.A2)
- **`reg(space, address)` and `number(field)` in the semantics**
  (SPEC-SEM-28, SPEC-SEM-29): a register reached by an address computed
  when the instruction runs, and the number of the register a field
  names. OR1K's `l.mfspr`/`l.mtspr` and RV32I's six Zicsr instructions
  use them in place of helpers; `--dump-forms` gives the `spaces`.
  (0.3:E1.T1)
- **A machine file's source extensions** (SPEC-MF-95):
  `syntaxes.<syntax>.extensions` lists the files read in that syntax
  without `-s`. RV32I's and OR1K's list `s` and `asm` under Intel, so
  GCC's `.s` output for them no longer needs `-s intel`. `-s` and the
  settings file's `syntax` still win. (0.3:E7.A4)
- **The system file**, `<CPU>.system.json` beside the machine file
  (SPEC §6.12): what an emulator needs beyond the instruction set, its
  registers' fields, access and reset values, its exceptions, how one is
  taken, privilege and misaligned access. `--check-system` checks it
  against the machine file; `machines/system_schema.json` gives its
  structure. OR1K has one. (0.3:E1.T1)
- **The semantics tester takes exceptions** from the system file
  (SPEC-SEM-30): reset values, `trap(name)`, illegal words, misaligned
  access and privilege, taken precisely, with the entry it describes.
  OR1K's `l.sys` and `l.rfe` now run, checked against QEMU. (0.3:E1.T1)
- **RV32I has a system file**: machine, supervisor and user modes; its
  exceptions, `ecall`'s cause by mode, a vector read from `mtvec`, and
  entry as the privileged spec gives it. Its `MRET` now has semantics. For
  it, a cpu file's register may be `"hidden"` (state with no name in the
  assembler, `priv`), the semantics name a register's field
  (`mstatus.MIE`), and an instruction says the lowest mode that may run
  it, `"privileged"`, given by `--dump-forms` (SPEC-SEM-31, SPEC-SYS-8).
  (0.3:E1.T1)
- **`"flow": "eret"`**, a return from an exception, written on an
  instruction whose semantics read as a jump: OR1K's `l.rfe`, RV32I's
  `MRET` and `SRET`. `flow` may now be written, as `target` is. RV32I's
  `SRET` has semantics, and `MRET` clears `mstatus.MPRV` (SPEC-SEM-32).
  (0.3:E1.T2)
- **The system file's `interrupts`**: the CPU's interrupt inputs by
  name, the names a board file wires devices to: the exception each
  raises, its enable and pending bits, and, for RISC-V, its own number
  and priority. RV32I's six (machine and supervisor software, timer and
  external) with `mie` and `mip`'s fields, `mcause.Interrupt` saved as
  `"interrupt"`; OR1K's `tick` and `external` (the PIC's 32 lines), with
  `PICMR`, `PICSR`, `TTMR` and `TTCR` (SPEC-SYS-9). (0.3:E1.T3)
- **Board files and the device catalogue**: `<board>.board.json` names
  its processor and gives its memory map, its devices, where each
  interrupt goes, and its console, stop device and load region;
  `devices.json` gives each type of device as facts (its devicetree
  `compatible`, size, registers, interrupt outputs and lines, property
  defaults), with `ns16550a`, `sifive_test`, `clint` and `plic`.
  `--check-board BOARD` checks a board against its processor's machine
  and system files and the catalogue (SPEC §6.13, SPEC-CLI-44).
  (0.3:E1.T3)
- **Two boards**, QEMU's `virt` machines in part: `riscv-virt` (RV32I's
  `bare-metal` model; RAM at 0x80000000, the test device, CLINT, PLIC
  and a 16550 on PLIC line 10) and `or1k-virt` (RAM at 0, a 16550 on the
  PIC's line 2, the test device at 0x96000000). (0.3:E1.T3)
- **`.weak`**, as GNU as has it: `.weak name, ...` makes each name an ELF
  `STB_WEAK` symbol, defined or not (an undefined one even if nothing
  refers to it, as llvm-mc writes it); with `.globl`, in either order, the
  name is weak; with `.local`, an error (SPEC-DIR-48, SPEC-ELF-30).
  (0.3:E6.T2)
- **Names may hold `$`** after their first character, as GNU as's do
  (`__global_pointer$`, RISC-V's linker symbol), in both syntaxes and in
  `--defsym`; AT&T's `$a$b` is the address of `a$b`. A name starting with
  `$`, which GNU as's RISC-V names may, is an error that says so
  (SPEC-SRC-9). (0.3:E6.T2)
- **`ptbsp` writes start-up code**, `start.asm`: a header of the board's
  constants (the stop device's address, its pass and fail values, where an
  exit status goes), then the processor's template, `<CPU>.start.asm`
  beside its machine file. Templates for OR1K (the reset entry at 0x100,
  `r0` cleared) and RV32I (`_start` at the load region's base, `gp` set):
  `_start` sets the stack, copies `.data`, clears `.bss` and calls
  `main`; a weak `_exit` ends a QEMU run with `main`'s status, 255 for one
  that doesn't fit an exit status's 8 bits, so a failure never reads as a
  pass (SPEC-BSP-7, SPEC-BSP-8). Checked on QEMU from reset with a `main` in assembly and one
  in C (clang for RV32I, GCC for OR1K). (0.3:E6.T2)
- **`ptbsp`'s linker script places the reset entry** so reset reaches
  `_start`: `.vectors.reset` at the reset address where the vectors are
  fixed (OR1K), `.text.start` first in the load region where a register
  holds them (RISC-V's `mtvec`); it also provides `__data_size` and
  `__bss_size`, as picolibc's start-up code reads them (SPEC-BSP-4,
  SPEC-BSP-5). A device register may give `"exitCode": {"shift": N}`, the
  bit an exit status is written at (`sifive_test`'s finisher: 16)
  (SPEC-BRD-7). (0.3:E6.T2)
- **`ptbsp`**, a second tool beside `ptasm`, sharing its library:
  `ptbsp BOARD -o DIR` checks a board as `ptasm --check-board` does and
  will write, into DIR, what a program needs to start on it; its
  specification is `docs/SPEC-ptbsp.md` (SPEC-BSP-1, SPEC-BSP-2). Finding
  machine and board files by bare name moved into the library, shared by
  both. (0.3:E6.T1)
- **`ptbsp` writes the board's linker script**, `link.ld`, for GNU ld and
  ld.lld: the board's regions; the vectors, code and data in its `load`
  region, the vectors where the system file puts them (OR1K's at 0x100,
  code after them); code and data in segments of their own; picolibc's
  symbol names (`__stack`, `__data_start`, `__bss_end`, `__heap_end`, ...)
  and, on RISC-V, its small data and `__global_pointer$` (SPEC-BSP-3 to
  SPEC-BSP-6). (0.3:E6.T1)
- **The QEMU semantics check reads its board file**: it runs each
  program on `riscv-virt` or `or1k-virt`, at its `load` region's base;
  OR1K's programs moved from QEMU's `or1k-sim` to its `virt`, at 0, the
  PC now set through GDB. Every program still agrees (SPEC-SEM-18).
  (0.3:E1.T3)

### Fixed
- **The tests under CMake 3.x** (KD-13): every script `ctest` runs with
  `cmake -P` now sets its policy version, so `ident-*` and
  `example-checks-*` pass on CMake 3.24 and later, not only on 4. (0.3:E9.T1)

## [0.2.5] -- 2026-12-03

### Output changes
- **ptasm's identity in the output** (SPEC §8): `ptasm 0.2.5 (g<commit>);
  machine RV32I (model bare-metal) sha256:<hash>`, the commit ptasm was built
  from and the hash of the machine as loaded. In ELF's `.comment`, after
  the source's `.ident` lines (an object had none without `.ident`), and
  as `-g`'s DWARF producer (it was `ptasm <version>`); in the S-record
  `S0` header (it was empty); as the listing's first line. Not in `bin`
  or `hex`. `--no-ident` leaves it out of all of them. (0.2:E13.A5,
  0.2:E14.A6)
- **RV32I's default model is `bare-metal`** (it was `zicsr`): the
  identity names it, and the machine's hash differs, since the model
  adds instructions. `--model zicsr` gives 0.2.4's instruction set.
  (0.2:E3.A14)
- **GNU as's `.equ N, v` defining `N` again** now assembles, the later
  value from that line on, as GNU as and llvm-mc read it; 0.2.4 reported
  the second definition as an error and wrote nothing. `N .EQU v` still
  can't be redefined. (0.2:E14.T6)

### Added
- **RV32I's privileged instructions and Zifencei**: `mret`, `sret`, `wfi`
  (the `priv` model) and `fence.i` (`zifencei`), applied by default with
  Zicsr through the new `bare-metal` model, each checked against GNU as
  and, from this release, llvm-mc (`isa-rv32i-llvm-mc`). A bare-metal
  kernel's own sources assemble (plan 0.2:E3.A14).
- **The validation kit's report as a Tool Verification Report**, in the
  shape of Eclipse S-CORE's template: a header and safety and security
  evaluations pre-filled for the integrator, then the requirements, the
  user's programs and the known defects the version validated still has
  (plan 0.2:E14.A8). `ctest` also checks every `AoU-n` and `KD-n` cited
  is defined (E14.A7).
- **Test labels for a user's minimum check**: `ctest -L standalone` (the
  tests that need nothing beyond the build) and one label per CPU
  (`ctest -L rv32i`, ...), which the safety manual's AoU-2 names (plan
  0.2:E14.T6). The safety manual gains AoU-14 (every run's command line
  recorded) and rewrites AoU-2, -3, -6, -8, -10 and -12 after its review.
- **GNU as's `.equ` redefines**: a name its comma form defines more than
  once is a redefinable constant, as GNU as and llvm-mc read it; `N .EQU v`
  stays fixed (plan 0.2:E14.T6).
- **A warning for an ELF object with no machine number**: `-f elf` for a
  machine file with no `eMachine` warns that GNU ld and objdump won't take
  its EM_NONE objects.
- **API documentation** for `libptasm`, the library the other tools link
  (plan 0.2:E13.A8): every declaration of `include/ptasm/cpu/` and
  `Diagnostics.h` documented, generated by the `docs` preset with Doxygen,
  which fails on an undocumented one; `verify.sh --release` builds it.
- **`docs/KNOWN_DEFECTS.md`** (plan 0.2:E13.A1): every defect found in
  a published release, by kind (wrong output, listing, diagnostic,
  undefined behaviour, build), with the versions it affects, how to
  tell whether a program met it, and a workaround. A fix of one adds
  its entry from now on.
- **`docs/qualification/TOOLS.md`** (plan 0.2:E13.A2): every tool and
  component ptasm is built and checked with, its version and use,
  whether an error in it could reach the output and how it would be
  caught; which reference each shipped CPU is checked against.
- **`docs/SAFETY_MANUAL.md`** (plan 0.2:E13.T1): ptasm's intended use
  and thirteen assumptions of use (`AoU-1`...), for a tool
  classification to cite: the version and its build, the machine file,
  the command line (`-w` never), the independent output check, and
  where error detection comes from for a custom CPU.
- **`docs/qualification/TCL-ANALYSIS.md`** (plan 0.2:E13.A3): a tool
  classification to start from: ptasm's malfunctions, four use cases
  with their tool impact and error detection, and what ptasm provides
  toward each qualification method.
- **Reviewing a machine file for a custom CPU** (plan 0.2:E13.T4), in
  `docs/USERS_GUIDE.md`: what to check, field by field, and how `-I`,
  `--dump-forms`, `--semantics`, the semantics tester and
  `isa_random.py` help; where error detection comes from without an
  independent disassembler.
- **`ptasm <version>` in every ELF object's `.comment`** (plan
  0.2:E13.A5), so the version that made an object can be read from it
  (`readelf -p .comment`); `--no-ident` leaves it out, for comparing
  objects with GNU as's and llvm-mc's.
- **Requirement IDs in SPEC, traced to the tests** (plan 0.2:E13.T2):
  every statement a test can check opens with `[SPEC-<AREA>-<n>]`, 325
  in all; tests cite the IDs they check, and `scripts/trace.py` writes
  `docs/qualification/TRACE.md` (321 tested, 4 by inspection). `ctest`
  checks the trace (`spec-trace`). New tests for the statements that
  had none.
- **The validation kit**, `scripts/validate.py` (plan 0.2:E13.T3): in a
  user's own setup, the tools' versions, each SPEC requirement passed or
  failed by its tests, and the user's own programs checked: determinism,
  then the whole object against the CPU's reference assembler (AMD64,
  RV32I, OR1K), or a round trip through an independent disassembler
  (I386, MSP430). Tested by `validate-kit`.
- **Signed release tags** (plan 0.2:E13.A4), from 0.2.5: SSH-signed,
  checked with `docs/qualification/allowed_signers`; how to verify one
  and how to build the same ptasm again, in `docs/GETTING_STARTED.md`.
- **`SECURITY.md`** (plan 0.2:E13.A7): how to report a defect (a GitHub
  issue, with what to include) or a vulnerability (GitHub's private
  vulnerability reporting).
- **"Output changes" in every release** (plan 0.2:E13.A6), back-filled
  to 0.1.2: what can make the same input give different output than
  the version before.
- **A software bill of materials**, `docs/qualification/sbom.cdx.json`
  (CycloneDX 1.6), generated from the build files by
  `scripts/gen-sbom.py`; `ctest` checks it is current (`sbom-in-sync`).

### Fixed
- **`-w` exits 2 when it left something out**: a line or a machine-file
  entry it downgraded to a warning; it exited 0, so a build could take
  the output as a success (plan 0.2:E14.T6).
- **GCC's `-g` line directives** (`.file 1 "a.c"`, `.loc`) are a clear
  error naming them, in place of the parser's "no viable alternative".
- **`--MD` and `--MF` are refused**: they worked, undocumented, as other
  spellings of GCC's `-MD` and `-MF`; now each is an unknown option that
  names GCC's spelling (plan 0.2:E14.T6).
- **`.ADDR` checks every value against the address range** (`KD-12`):
  on a CPU with 1-byte address slots, a `.ADDR` of constants only was
  written as `.BYTE` is, so a value outside the addresses (`.ADDR 16`
  with 4-bit addresses, `.ADDR -1`) was accepted. It is now the error
  "16 doesn't fit a 4-bit address".

## [0.2.4] -- 2026-12-01

### Output changes
- Lines before any section directive, then `.text`: one section, as
  GNU as makes it; it was two (`KD-11`; 0.2:E2.A5).
- An empty source: a valid empty ELF object; it was 0 bytes (`KD-10`; 0.2:E4.A13).
- RV32I: `A - B` in data, A and B in different sections, is
  `R_RISCV_ADD<n>`/`R_RISCV_SUB<n>`; GCC's `-mcmodel=medany` jump
  tables were one `R_RISCV_32_PCREL`. It links the same. (0.2:E3.A12)

### Added
- **`--tidy-machine FILE`** (plan 0.2:E5.A8): prints a machine file
  with every operand pattern in its standard spelling and the JSON laid
  out one way (one line when it fits 100 columns), to stdout; the
  untidy-spelling warning now points at it.
- **A wrapped register display** (plan 0.2:E1.A1): `-I`'s registers
  wrap at 80 columns, and each register space has lines of its own,
  by index in hex (`Space csr: 0x001(fflags), ...`).
- **`--model NAME`** (plan 0.2:E5.A2): applies the machine file's model
  `NAME` in place of its `defaultModel`, or its `cpuName` for the
  globals alone; an instruction from another model is then unknown, as
  with `-mcpu`. `ptasm -m RV32I --model RV32I` leaves out Zicsr.
- **Registers outside the general ones, by name** (plan 0.2:E1.A5): a
  form's word may be a register space's name, a number written as one
  of its registers (`"reg, reg, imm|spr"`). OR1K's `l.mfspr r3, r0, SR`
  and `l.mtspr`; RISC-V's `csrr a0, mstatus`. Such names aren't
  reserved: elsewhere they are ordinary symbols (a label `time:`), as
  in GNU as and llvm-mc.
- **RV32I's Zicsr**, a `zicsr` model applied by default: `CSRRW`,
  `CSRRS`, `CSRRC` and their immediate forms, `csrr`, `csrw`, `csrs`,
  `csrc`, `csrwi`, `csrsi`, `csrci` and `rdcycle`/`rdtime`/`rdinstret`
  (and their `h` halves), with the 442 CSR names GNU as and llvm-mc
  both take; checked against GNU as (`isa-rv32i`, `isa-rv32i-random`).
- **Position-independent code through the GOT** (plan 0.2:E2.A5):
  - AMD64: `call`/`jmp` through memory (`call *8(%rax)`, `jmp *x(%rip)`),
    and `-fno-plt`'s `call *x@GOTPCREL(%rip)` as `R_X86_64_GOTPCRELX`;
    clang's `-fPIC` and `-fPIC -fno-plt` output for the survey matches
    llvm-mc's object (`compiler-pic-*`, `compiler-noplt-*`), and runs
    as a shared library a PIE loads (`link-shared-amd64`).
  - OR1K: GCC's `-fPIC` parts, `gotpchi`, `gotpclo`, `got`, `gotoffhi`,
    `gotoffha`, `gotofflo` and `plt`, each its own relocation type, and
    `l.jal 8` as the distance it is to OR1K's GNU as; GCC's `-fPIC` output
    for the survey matches GNU as's object (`gcc-pic-or1k-*`).
  - RV32I: `auipc rd, %got_pcrel_hi(x)` (`R_RISCV_GOT_HI20`) and its
    `%pcrel_lo`, as clang's `-fPIC` writes them; `.option pic` /
    `.option nopic` and `--pic`, after which `la` goes through the GOT,
    as GNU as and llvm-mc write it; `call f@plt`/`tail f@plt`. GCC's
    `-fPIC` output for the survey matches GNU as (`gcc-pic-rv32i-*`), and
    runs under QEMU, as does OR1K's (`link-pic-rv32i`, `link-pic-or1k`).
  - A pseudo-instruction's `when` may be `isPic()`, and an operand
    pattern's list may mix plain words and parts
    (`imm|local|reloc|@plt(local|reloc)`).
  - The machine file: `parts` on a `pcrel` field too; `pairedWith` may
    list several parts; a `pcrel` field's `distance`; and
    `elf.gotRelocations`, the types that go through the GOT: always
    relocated, against the symbol itself, even a local label
    (`.Lx@GOTPCREL` is against `.Lx`, not `.text`), as GNU as and llvm-mc
    write them.
- **`e_flags` from the machine file** (plan 0.2:E4.A11): `elf.flags`,
  each flag's value and the directive or model that sets it; OR1K's
  `.nodelay` sets `EF_OR1K_NODELAY`, as GNU as does. `compare_elf.py` compares
  `e_machine` and `e_flags` too.
- **Label differences in data as RISC-V's ADD/SUB pairs** (plan
  0.2:E3.A12): `A - B` in a data item, A and B in different sections or
  either undefined, is `R_RISCV_ADD<n>` against A and `R_RISCV_SUB<n>`
  against B, as GNU as and llvm-mc write it, for 8- to 64-bit slots
  (`elf.relocations`' `add<n>`/`sub<n>`). GCC's `-mcmodel=medany` jump
  tables were one `R_RISCV_32_PCREL`, which linked the same; `.half f -
  t` and a difference across two other sections were errors. Within one
  section it is still a constant, as llvm-mc writes it.
- **`.dword`**, where the machine file gives its width
  (`syntaxes.gas.dword`): RV32I's 64 bits, as RISC-V's GNU as and llvm-mc
  read it; `.dword sym` is `R_RISCV_64`. Elsewhere it is still an unknown
  directive, as in x86's assemblers.

### Changed
- Lines before any section directive are `.text`'s, as GNU as and
  llvm-mc read them: a later `.text` resumes that first section instead
  of starting a second one (`ORG_0` and `.text` before).
- `gcc-medany-rv32i-*` compares the objects with GNU as's too, not only
  the linked executables (but `calls`, whose `-O0` `lla` of a function
  in its own section GNU as relocates and ptasm, as llvm-mc, resolves).

### Fixed
- **An empty source writes a valid empty object** (plan 0.2:E4.A13), as
  GNU as and llvm-mc do: `-f elf` wrote a 0-byte file for a source with
  nothing in it (or only `.text`, or only `.nodelay`).
- **The LLDB debug tests no longer time out now and then**: they run
  LLDB without `DEBUGINFOD_URLS`, whose server lookup could outlast the
  session's 30 s.

## [0.2.3] -- 2026-11-24

### Output changes
- `[pc + constant]`: the constant is the displacement (`KD-7`; 0.2:E1.T2).
- Labels without `.type` are `STT_NOTYPE`; they were `STT_FUNC` (`KD-8`; 0.2:E2.T1).
- AT&T `*%reg` as a jump's or call's target is the register (`KD-9`; 0.2:E2.T1).
- A relocation against a local label names its section's symbol, with
  the label's offset in the addend. It links the same. (0.2:E2.T1)
- AMD64: the machine file is new (generated from clang's census), so
  AMD64 objects change: the shortest forms, as GNU as and llvm-mc
  choose them (`cmp $1` with an 8-bit immediate), and jumps relaxed.
  (0.2:E1.T2, 0.2:E3.T2)
- Listing only: the labels ptasm places itself aren't shown; a dotted
  label's section is named right. (0.2:E3.T1)

### Changed
- **`[pc + imm]` with a constant is the displacement itself**
  (`5(%rip)` as GNU as and llvm-mc read it); a label is still its
  distance. It was the address 5.
- **AMD64.json is x86-64's integer instructions as clang writes them**,
  generated by `scripts/gen-amd64.py`: sixteen registers in four widths,
  the REX prefix, every ModRM/SIB memory shape, 8/32/64-bit forms of
  the census's instructions. Every form is checked against llvm-mc's
  bytes (`compiler-forms-amd64`). `examples/AMD64.asm` now writes clang's
  `qword ptr`; its object takes the shorter forms GAS would (`cmp $1`
  with an 8-bit immediate, `mov $14, %rdx` with 32 bits). The AMD64
  disassembler round trip gives way to that comparison.
- **A label without `.type` is `STT_NOTYPE`**, as GAS and llvm-mc write
  it (it was `STT_FUNC`). AMD64's golden object changed accordingly.
- **`*%reg` is the register's value** as a jump's or call's target (it
  was read as `[reg]`), as GAS and llvm-mc read it.
- **A name used but never defined is external**, as GAS and llvm-mc
  make it: an undefined global symbol in `-f elf`, for the linker, and
  an error in `bin`, `hex` and `srec` ("undefined symbol 'x'; only -f
  elf can leave it for a linker"). Compilers never write `.extern`. An
  undefined `.L` name, or one in `.EQU`/`.ORG`/`.ALIGN`/`.SPACE`/`.size`,
  is still an error at once.
- **A relocation against a local label names its section's symbol**,
  the label's offset in the addend, as GAS and llvm-mc write it (in a
  mergeable section with an addend, the label's own symbol stays).
  AMD64's golden object changed accordingly; the linked programs are
  the same.
- **About 6 times faster on source with pseudo-instructions**: 400
  blocks of the scaling test's code take 0.57 s, from 3.61 s in 0.2.2,
  the output identical. The two changes below give 3.5 times and a
  further 1.8 times.
- **The source parses about 3.5 times faster**: ANTLR's fast SLL
  prediction first, its full LL only after a syntax error, so messages
  are unchanged.
- **`becomes` is compiled into macros when the machine file loads**:
  each expansion's instructions are checked against every form of the
  pseudo-instruction then, not when a source first uses one, and a
  pseudo-instruction line is no longer parsed again. Together, 400
  blocks of the scaling test's code assemble in 0.57 s, from 3.61 s.
  `-I --semantics` and `--dump-forms` show each step's real form and
  what fills its fields. An operand inside an expansion's brackets is
  now a register or a number in every form of the pseudo-instruction
  (a memory operand can only be used whole); a depth-0 sum
  (`value + 4`) was never supported and still isn't.

### Added
- **RISC-V thread-local variables** (plan 0.2:E3.A11): GCC's
  local-exec TLS code assembles to GNU as's object (`gcc-tls-rv32i`):
  `%tprel_hi`, `%tprel_lo` and the `%tprel_add` marker on `add` (a new
  field kind, `"marker": true`, relocated with no bits); `.tbss` and
  `.tdata` (`SHF_TLS`, the `T` flag); `STT_TLS` symbols, relocated
  against by their own symbol.
- **A man page, `ptasm.1`** (plan 0.2:E4.A8), installed with the binary:
  written by `scripts/gen-man.py` from SPEC §1, the one place an option
  is described; a test keeps the two the same.
- **`.include "file"`** (plan 0.2:E2.A7), found as GNU as and llvm-mc
  find it: from the current directory, then each `--include-dir DIR`
  (GNU as's `-I`; ptasm's `-I` is `--isa`). Messages name the included
  file and its own line; `-g`'s line table and `-MD` name it too.
- **Relocation sections are flagged `SHF_INFO_LINK`** (plan 0.2:E4.A12),
  as GNU as and llvm-mc flag them; `compare_elf.py` checks it.
  `AMD64.elf.expected` changed accordingly (two flag bytes).
- **`.space size, fill`** (plan 0.2:E2.A9): the fill's low byte, as GNU
  as and llvm-mc write it; ignored in `.bss`, as both ignore it.
- **RISC-V's `lla` and `la`, and loads and stores of a symbol**
  (`lw a5,counter`, `sw a5,counter,a4`), as `%pcrel_hi`/`%pcrel_lo`
  pairs (plan 0.2:E3.T1): what GCC writes for `-mcmodel=medany`. Its
  output for the survey files, linked by GNU ld, makes GNU as's
  executables (`gcc-medany-rv32i-*`); the code is llvm-mc's byte for
  byte, which resolves a pair to a label in the same section where GNU
  as relocates it.
  - **`lla` of a constant** is `li`'s instructions, as both write it
    (plan 0.2:E3.A13): a `becomes` alternative may test
    `constant(name)`, and one with a `when` needs instructions only for
    the forms where its operand is a number.
  - **Numbered labels** in the source, as GNU as writes them: `1:`,
    named `1b` and `1f`; and in a `becomes` expansion, where each
    expansion's label is its own.
  - **A field's `parts`**: an address part's own relocation type and the
    part it pairs with (`"%pcrel_lo": {"relocation": 24, "pairedWith":
    "%pcrel_hi"}`). A `%pcrel_lo` whose `%pcrel_hi` was relocated names
    the `auipc`'s label itself, kept in `.symtab` as llvm-mc names its
    own (`.Ltmp0`), as GNU ld requires; a `pcrel` field may `round`.
- **E2.T2 completed**: GCC's RV32I and OR1K unwind information
  assembles and verifies (`gcc-unwind-*`), and LLDB backtraces through a
  ptasm-assembled RV32I call chain under QEMU (`debug-lldb-backtrace-qemu`).
- **RISC-V's `call` and `tail`** (plan 0.2:E3.T1): a pseudo-instruction's
  alternative may name one relocation for its whole expansion
  (`"relocation": {"type": "sequence:call", "of": "target"}`), so they
  are `AUIPC` + `JALR` under one `R_RISCV_CALL_PLT`, as GNU as writes them.
  GCC's RV32I output for the survey now matches GNU as's objects too
  (`gcc-survey-rv32i-*`, with `compare_elf.py --local-as-section` for the
  documented deviation).
- **GCC's OR1K output matches GNU as's object** (plan 0.2:E2.T2), all
  four survey files at -O0 and -O2 (`gcc-survey-or1k-*`): `l.mul`, and
  the machine file's `elf.padSections` and `elf.defaultSections`. For
  RISC-V, `elf.mappingSymbols` (`$xrv32i2p1`), and `jalr rs` through a
  form written as another instruction (a form-level `becomes`); its
  local-symbol relocations stay a documented deviation from GNU as.
  A semantics temporary named like a register (RISC-V's `t0`) is now an
  error.
- **GNU as's syntax for RISC-V and OR1K, as GCC writes it** (plan
  0.2:E2.T2, steps 1 and 3): `disp(reg)` and `part(sym)(reg)` operands
  in Intel syntax for every CPU; RISC-V's `x` and ABI register names;
  `.` as the current address; `.string`, `.half`, `.zero`;
  `.section .text` and names with `-`; `syntaxes.gas` for `.word`'s
  width and `.align`'s meaning (RISC-V's power of two); `.attribute`
  written as `.riscv.attributes` as GNU as writes it (`elf.attributes`);
  `.option nopic`; GCC's `.set .LANCHOR0, . + 0` anchors; RISC-V's
  `bgt`/`ble`/`bgtu`/`bleu`. A `.local` common is `STT_OBJECT`, as both
  assemblers make it. **RV32I's `.ALIGN n` now means 2 to the power n**,
  and RV32I's and OR1K's `.WORD` is 4 bytes; their examples changed to
  match (`.ALIGN 2`, `.HALF`/`.SHORT`).
- **Formulas** (plan 0.2:E2.A1): expressions are GNU as's -- parentheses,
  `* / % << >> | & ^ !`, the comparisons, `&& ||`, unary `- + ~ !`, with
  GNU as's precedence, as GNU as and llvm-mc agree. A sum of names and
  numbers is an operand's terms as before; any other part is a formula,
  a constant worked out once its names are known (labels only in
  differences, followed through relaxation). Intel addresses take them
  too (`[rbp - 2*4]`). Checked against llvm-mc in both syntaxes
  (`compiler-formulas-amd64`, `compiler-formulas-intel-amd64`). `- -16`
  is now 16, as GNU as reads it; it was an error.
- **Unwind information** (plan 0.2:E4.T3): the `.cfi_*` directives
  compilers write (`startproc`, `endproc`, `def_cfa`, `def_cfa_offset`,
  `def_cfa_register`, `offset`, `restore`, `remember_state`,
  `restore_state`, `sections`) are written as `.eh_frame`, and as
  `.debug_frame` where `.cfi_sections` asks, laid out as llvm-mc writes
  them; clang's AMD64 output now matches llvm-mc's object whole. The
  CIE comes from the machine file's `abi`: a new `unwind` group names
  its facts, each worked out when left out. Register entries take a
  `dwarf` number (default: a whole register's number). Another
  `.cfi_*` is now an error; they were all ignored.
- **Forms by operand width and value range** (plan 0.2:E1.T2): a
  pattern word may carry a width (`reg32`, `imm8`) and a memory operand
  one after its brackets (`[reg + imm8]:32`); a machine file's
  `syntaxes` give AT&T's suffixes and aliases and Intel's `dword ptr`
  words. A line takes the smallest encoding whose widths and value
  ranges fit, as GNU as and llvm-mc do; checked byte for byte against
  llvm-mc on a test machine (`tests/fixtures/widths-cpu.json`).
- **Values known only later** (plan 0.2:E2.A2): a `.equ` (and GAS's
  `.equ name, expr` / `.set name, expr` spelling) may name what is
  defined later, and one naming labels follows the layout; a `.space`
  may take a size defined later; a constant not known in pass 1 starts
  at its smallest form and grows, as llvm-mc's do. Checked against
  llvm-mc (`compiler-deferred-amd64`).
- **A value word, `imm=N`**: a form taking one constant only, ranked as
  a named register; AMD64's shifts by 1 take `D1`, as GNU as and llvm-mc
  write them.
- **Branch relaxation** (plan 0.2:E3.T2): a jump whose short form can't
  reach its target takes the long one, until the layout settles -- the
  smallest layout, as GNU as and llvm-mc find; also a jump to a name
  found external after pass 1. For machine files naming widths (AMD64).
  Checked against llvm-mc (`compiler-relaxation-amd64`).
- **clang's AMD64 output assembles unmodified and matches llvm-mc's
  object** (plan 0.2:E2.T1's goal; `.eh_frame` too, since E4.T3): four C
  files at `-O0` and `-O2 -fno-vectorize -fno-slp-vectorize`, AT&T and
  Intel, compiled by the tests each run (`compiler-survey-*`).
- **Address parts after the symbol**: `sym@PLT`, `sym@GOTPCREL(%rip)`,
  Intel `[rip + sym@GOTPCREL]`, with their own relocation types
  (`"pcrel32:@plt"`; AMD64: `R_X86_64_PLT32`, `R_X86_64_REX_GOTPCRELX`).
- **A jump table's label differences**: `.long .LBB2_1-.LJTI2_0` is a
  PC-relative relocation against the target, as GNU as and llvm-mc
  write it.
- **NOPs as code padding** (plan 0.2:E2.A3): a machine file's `"nops"`;
  `.p2align` with no fill pads code with them, as llvm-mc does.
- **Zeros in `.bss`** (`.quad 0`) are reserved space, as GNU as and
  llvm-mc take them.
- **Scaled indexes without a displacement or scale**: AT&T's
  `(%rdi,%rcx,4)` and `(%rdi,%rcx)`, the mode `[reg + reg * imm]`; Intel's
  `[rdi + rcx*4 + 8]`, `[rdi + 4*rcx]`, `[rdi + rcx]`.
- **An optional byte** (plan 0.2:E1.T2): a `con` field marked
  `"optional"` drops its byte when the rest of it would be 0, unless a
  register `"requires"` it -- x86's REX prefix, checked byte for byte
  against llvm-mc (`tests/fixtures/rex-cpu.json`).
- **A register named in a pattern** (plan 0.2:E1.A2): `"reg64, cl"`,
  `"[rsp + imm8]:32, imm8"`; such a form beats the general ones for that
  register. A form may be `{"error": "message"}`, reported at a line
  that takes it. Checked against llvm-mc's bytes for x86's accumulator
  and `%rsp` forms.
- **GAS's directives, as compilers write them** (plan 0.2:E2.T1, the
  first step): `.section` with a quoted name, flags, type and entry
  size; `.p2align` and `.balign` with a fill and a most; `.type`,
  `.size` (after layout, so `.Lfunc_end0 - main`), `.local`, `.comm`,
  `.file`, `.ident` (a `.comment` section), `.short`; `.intel_syntax
  noprefix`, `.cfi_*` and `.addrsig` accepted. Dotted labels
  (`.LBB0_2:`), left out of `.symtab` as GAS does. GAS's string escapes
  (`\"`, octal, hex). `.BYTE` takes decimal numbers and labels. The ELF
  object writes symbol types and sizes, a FILE symbol, common symbols,
  and the sections' own flags; a test checks ptasm's object against
  llvm-mc's for the same source (`tests/compiler/`).
- **`-I` lists the pseudo-instructions**, each form marked, with its
  alternatives' sizes: `LI reg, imm  -> becomes: 4, 4 or 8 bytes`.
- **The randomized tests compare pseudo-instructions with GNU as**:
  RV32I's `LI` (at the 12-bit and `%lo` = 0 edges and random 32-bit
  values), `MV`, `J`, `JR`, `NOP` and `RET`, byte for byte.

### Fixed
- The listing no longer shows the labels ptasm places itself (`.`'s
  `.Lhere@1`).
- A form's address part may have `_` in its name (`%pcrel_lo`); it was
  read as two words.
- A compiled Python file, committed by mistake with the scaling test,
  is removed.
- A listing named a dotted label's section after the label itself.
- A failing GNU as comparison names the first differing word in under
  a second; on megabytes of output it took minutes.

## [0.2.2] -- 2026-11-20

### Output changes
- None.

### Added
- **Instruction semantics** in the machine file: `sem` on an
  instruction, a form or a mode set, in micro-ops
  (`set(rd, add(rs1, rs2)); if(setcc(rs1, rs2, eq), set(PC, b_off))`);
  shared ones in `semSets`, filled from `semArgs`; flags on the
  register list (`"flags": {"C": 0, "Z": 1}`); `helpers` for what the
  micro-ops can't express. ptasm checks them when it loads the file
  (each operation, every name, the writes) and keeps them with each
  form; the assembler's output doesn't change.
- **The `abi` block**: the calling convention a compiler and a debugger
  need (stack, link and frame registers, argument and return
  registers with their pair, variadic and aggregate rules, struct
  return, callee-saved registers, C types, the breakpoint instruction),
  checked when the file loads. RV32I and OR1K have one, checked
  against GCC (ctest label `abi`).
- **`delaySlot`** on a mode set or an instruction; OR1K's jumps and
  branches have 1.
- **RV32I's semantics**, for every instruction, and `x0` in its
  register list, reading as 0.
- **OR1K's semantics**, for every instruction, with its delay slots;
  its register list (`r0` reading as 0; `SR` with the flags `F`, `CY`,
  `OV`; `EPCR`, `ESR`), the helpers for `l.mfspr`/`l.mtspr`, and
  `l.trap`, its breakpoint.
- **MSP430's register list**: `SP`, and `SR` with its flags.
- A register-list entry may be named `R<n>` when it describes register
  n itself (`"r0": {"number": 0, "const": 0}`).
- **`--dump-forms`**: every instruction form as ptasm expanded it, as
  JSON, with its worked-out facts.
- **Facts worked out from the semantics**: registers and flags read and
  written, operand roles, control flow, loads and stores, side effects,
  commutativity, moves, each pc-relative field's call or jump; shown by
  `-I --semantics`. An instruction may write `target`, `commutes` or
  `sideEffects`, agreeing, or override them in `replace`.

- **Pseudo-instructions, `becomes`**: an instruction written as the
  real instructions it is assembled as, in assembly text, with
  alternatives by `fits`/`fitsu` chosen in pass 1. RV32I's `MV`, `LI`,
  `J`, `JR`, `NOP` and `RET` are now written so, with the same bytes;
  `LI` also takes any 32-bit value as GNU as assembles it: `ADDI`,
  `LUI` alone (`fitsu(%lo(value), 0)`), or both. A named operand may
  sit inside a memory operand (`[rs + off]`).
- **`$n` and `ea(n)`**: an operand's value and address, whatever its
  addressing mode, so one `sem` serves every form; the plain modes are
  worked out, others written in `operandSemantics`. TESTCPU-0 gains
  `ZMV`, `ZST`, `ZLEA`, `ZHALT` and the pseudo-instructions `ZPEEK` and
  `ZPOKE` to test them, and `description.regBits`.

- **A scaling test** (release tier, `perf-scaling-rv32i`): 4N blocks
  of code must cost about 4 times N blocks, by callgrind's instruction
  count, so an accidentally quadratic pass is caught.

### Changed
- **A pc-relative field's `target` is each form's**: worked out from
  its semantics where it has them, else the instruction's `target`,
  else the field's. RV32I's `j_off` and `b_off` and OR1K's `n26` no
  longer write it; `JAL` and `l.jal` are now calls. Output is
  unchanged: their fields name their relocation types.
- **The semantics tester** (`tests/semantics/ptsem.py`, ctest label
  `semantics`): programs run from a machine file's micro-ops, decoded
  from ptasm's own forms, checked against their `; expect:` lines; and
  cross-checked under QEMU (`qemu_check.py`, label `qemu`): RV32I's and
  OR1K's programs end in the same state in both.

## [0.2.1] -- 2026-11-18

### Output changes
- OR1K and RV32I: a jump or call to a `.GLOBAL` label in its own
  section is relocated; it was resolved (`KD-5`; 0.2:E4.T2).

### Added
- **Machine files that build on others**: `include` lists the files a
  machine file builds on (an instruction set and its extensions), merged
  first; `replace` changes what they give, `null` removing a key. A
  change to an inherited value outside `replace` is an error, as are
  conflicting values from two includes; a file with no `cpuName` is a
  fragment, only included. A problem in an included file is reported at
  that file, and `-MD`'s make rule names every file read.
- **Models**: named variants of a CPU in one machine file, each a
  container of the instructions (and fields, formats...) it adds, its
  own `replace`, and the models it builds on (`base`); `defaultModel`
  names the one applied.
- **`-I --origins`**: each instruction with the file and model that
  defined it, and every file that changed or removed it.
- **`--dump-machine`**: the machine file as ptasm loaded it, includes
  merged and its model applied, as JSON.
- **A register list** in the machine file (`registers`, and
  `description.regBits`): names for the registers, with their numbers,
  widths, roles, constants, parts of other registers (`parent`, `lsb`,
  `writes`), aliases, and registers outside the general ones (`space`,
  `index`); shown by `-I`, and by `-I --origins` with where each came
  from.
- **Register names in source**: `MOV RBX, RDI`, `[RIP + msg]`, `%rax`,
  in any case, from the CPU's register list; `R<n>` and `PC` keep
  working on every CPU. Inside brackets the terms may come in any order
  (`[4 + RBX]`). AMD64 names its registers (`RAX`...`RDI`, `RIP`).
  A register's name can't be a label, a constant or a symbol, and a
  register isn't a value.
- **A grammar for the machine file's strings** (`ptasmMachine.g4`):
  operand patterns are parsed by it, so spacing no longer matters; an
  untidily spaced pattern is a warning, and is read in the standard
  spelling. The same grammar reads semantics, conditions and `becomes`
  text, for what 0.2 builds next.

### Changed
- **`RIP` is AMD64's name**, from its register list, no longer a keyword
  on every CPU; `PC` still is. `TESTCPU-0.s` now writes `%PC`.

### Fixed
- **A plain `cmake -B build`** configures again; the unused `install`
  preset (a CMake package export of ptasm's internal library) is gone.
- **A jump or call to a `.GLOBAL` label in its own section** is
  relocated on OR1K and RV32I, as their GNU assemblers do, so the linker
  can bind the label elsewhere; before, only x86's rule (jumps resolved)
  was applied, to every target, and OR1K's and RV32I's calls weren't
  relocated either. The new `elf.globalJumps` (`"relocate"`, the
  default, or `"resolve"`) says which; AMD64, I386 and, for now, MSP430
  resolve.

## [0.1.3] -- 2026-11-17

### Output changes
- Listing only: long data wraps in rows of 16 bytes. (0.2:E4.A2)

### Added
- **`--defsym NAME=value`**: define a constant from the command line, as
  GAS's `--defsym` does.
- **`-MD` and `-MF`**: write a make rule of the files a run read (the
  source and the machine file), as GCC's flags of the same names.
- **`-g`**: DWARF 5 source-line debug information in `-f elf` objects
  (compile unit, line table, address ranges), with the same rows as GNU
  as `-g`, so a debugger can break on and step through source lines.
  MSP430's machine file gains `"addr32": 1` for it.
- **`-` as stdout** for `-o`, `-l` and `-MF`, as GNU tools take it,
  instead of a file named `-`.
- **`--list-machines`**: the machine files a bare `-m` name can find,
  folder by folder in lookup order, each with its CPU's name.
- **`--diagnostics-format=text|json|sarif`**: warnings and errors as
  JSON (one object per line) or a SARIF 2.1.0 log, for IDEs and CI
  annotations, as GCC's `-fdiagnostics-format`.
- **Debugging, end to end**: a `-g` RV32I program debugged in LLDB
  under QEMU and Renode (break on a source line, read registers, step),
  as ctest's `debug` label when the tools are found.
- **Test depth**: randomized encoder tests against GNU as (RV32I, OR1K),
  and round trips through `objdump`/`llvm-objdump` for RV32I, OR1K,
  AMD64, I386 and MSP430.

### Changed
- **Listing**: long data wraps in rows of 16 bytes, as four-byte words,
  instead of rows as wide as the longest instruction.
- **clang-tidy finds nothing**: the baseline
  (`scripts/clang-tidy-baseline.txt`) is empty, so `scripts/verify.sh
  --tidy` fails on any new warning.

## [0.1.2] -- 2026-11-16

### Output changes
- None.

### Added
- **Installing**: `cmake --install <build> --component ptasm` installs
  `bin/ptasm`, the machine files (`share/ptasm/machines`) and the
  licenses. A bare `-m` name is looked up in `$PTASM_MACHINES`, then the
  installed folder, then the source tree's `machines/`.
- **`$schema` in machine files**, so editors check and complete them
  against `machines/cpu_schema.json`; every shipped machine file names it.
- **Fuzzing**: two libFuzzer harnesses (source text, and cpu.json text)
  in `tests/fuzz/`, with replay tests of each finding and the seeds;
  `scripts/fuzz.sh` (which also builds and refreshes a local corpus),
  and part of `scripts/verify.sh --release`.
- **A private CPU overlay**: a git-ignored `prototype/` folder of machine
  files, examples and golden files that the build tests.
- `docs/DESIGN.md` and `docs/ARCHITECTURE.md`; `CONTRIBUTING.md`; this
  change log.

### Fixed
- Source that isn't valid UTF-8 is a syntax error at the first bad
  byte's line and column, instead of a message with no position.
- A number too large for a double in a cpu.json (`1e400`) is reported
  as invalid JSON in that file, instead of a message without the file.
- The `default` preset (built without tests) configures again.
- A cpu.json field whose bits can't be placed (a negative `lsb`, say) is
  reported and left out, instead of being written out of bounds while
  the file loads.

### Changed
- Every document checked against the code and rewritten where it had
  drifted.

## [0.1.1] -- 2026-11-10

The first public release.

- A table-driven assembler: each CPU is a JSON machine file
  (`machines/<CPU>.json`) of fields, formats, operand modes and
  encodings, checked completely when it loads.
- Intel and AT&T syntax; GAS-style directives, sections and symbols,
  `.EQU` and `.SET` constants, `.GLOBAL` and `.EXTERN`.
- Output: a flat binary, Intel HEX and Motorola S-records (32-bit
  addresses), ELF relocatable objects (32- and 64-bit, either byte
  order, REL or RELA), and a MASM-style listing.
- No silent errors: a value, address or encoding that doesn't fit is an
  error with its line, and a run with any error writes nothing.
- Targets: AMD64, i386, MSP430, RV32I and OpenRISC 1000, checked against
  GNU or LLVM tools, and linked and run where possible; SAP-1; TESTCPU-0.
