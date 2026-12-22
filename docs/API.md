# libptasm

libptasm is what ptasm's three tools share: it reads and checks a machine file, its
system file, a board and its device catalogue, and reports every problem at the file
and key it is in. `ptasm` assembles with it, `ptbsp` writes a board's start-up code
and linker script from it, and `ptsim` writes an emulator's target from it. It is
linked statically; this is the reference for its headers. What the files themselves
hold is in the user's guide and the specification (`docs/USERS_GUIDE.md`,
`docs/SPEC.md`).

## Where to start

- **A machine file:** `loadCpuFile()` (`ptasm/cpu/Cpu.h`) reads one, with its includes
  and an optional model, into a `LoadedCpu`: the `Cpu` (its instruction set,
  `ptasm::InstructionSet`) and the `Machine` (its description, registers, spaces and
  the rest). `ptasm::resolveMachinePath()` (`ptasm/cpu/MachineFiles.h`) finds a file
  by a bare name as `-m` does.
- **Its system file:** `ptasm::loadSystemFile()` (`ptasm/cpu/SystemFile.h`) gives a
  `ptasm::System`: registers and their fields, exceptions, privilege, interrupts.
- **A board:** `ptasm::loadBoardFiles()` (`ptasm/cpu/BoardFile.h`) reads a board and
  everything it names, its machine and system files and `devices.json`, into a
  `ptasm::BoardFiles`.
- **Problems:** each loader reports to a `Diagnostics` (`ptasm/assembler/Diagnostics.h`),
  which prints them once, as text, JSON or SARIF; while a file is read they gather in
  `Problems`, each stamped with where it was found.
- **File formats:** `ptasm/cpu/FileKind.h` says which kind a file is and whether its
  schema version is readable; `ptasm::tidyFile()` (`ptasm/cpu/TidyMachine.h`) rewrites
  one in the current version.
- **Shared helpers:** `ptasm/util/` (text, bits, files, the diagnostics options every
  tool takes) and `ptasm/writers/Labels.h` (which labels are the assembler's own).
