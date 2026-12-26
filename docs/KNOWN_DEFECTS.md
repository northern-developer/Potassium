# Known defects

Every defect found in a published release of ptasm, with the versions
it affects, what it does, how to tell whether a program met it, and how
to avoid it. A tool-qualification analysis (ISO 26262-8 clause 11) reads
this list with the version in use; see `docs/SPEC.md` for what ptasm is
meant to do.

Every fix of a defect that reached a release adds an entry here, in the
same commit as the fix. Problems found and fixed before a release
published them aren't listed. The list covers `ptbsp` too, from its
first release, 0.3.1: none of its defects has been published yet.

## The kinds

- **Wrong output**: an object, binary, HEX or S-record file whose bytes,
  relocations, symbols or section headers differ from what the source
  and the machine file say. The most serious kind: nothing reports it.
- **Listing**: the listing (`-l`) only; the object is right.
- **Diagnostic**: a message that is missing, wrong or without its place;
  nothing is written, or what is written is right.
- **Undefined behaviour**: a memory error while ptasm runs. It can crash
  ptasm or, in principle, change its output.
- **Build**: building ptasm itself; its output is unaffected.
- **Script**: a script installed with ptasm does harm outside ptasm's own
  files; ptasm's output is unaffected.

## Summary

| ID | Kind | Affects | Fixed in | Defect |
|---|---|---|---|---|
| KD-15 | Diagnostic | 0.3.3 | 0.3.4 | `ptsim qemu` took a target name C can't use |
| KD-14 | Script | 0.3.3 | 0.3.4 | `register_qemu.py` replaced a QEMU target of the same name |
| KD-13 | Build | 0.1.1 - 0.2.5 | 0.3.1 | Tests failed under CMake 3.x, though ptasm asks only for 3.24 |
| KD-12 | Wrong output | 0.2.3 - 0.2.4 | 0.2.5 | `.ADDR` of a constant outside the address range, on a CPU with 1-byte address slots |
| KD-11 | Wrong output | 0.1.1 - 0.2.3 | 0.2.4 | Code before any section directive, then `.text`, made two sections |
| KD-10 | Wrong output | 0.1.1 - 0.2.3 | 0.2.4 | An empty source wrote a 0-byte ELF file |
| KD-9 | Wrong output | 0.1.1 - 0.2.2 | 0.2.3 | AT&T `*%reg` as a jump's target was read as `(%reg)` |
| KD-8 | Wrong output | 0.1.1 - 0.2.2 | 0.2.3 | Every label was `STT_FUNC` |
| KD-7 | Wrong output | 0.1.1 - 0.2.2 | 0.2.3 | `[pc + constant]` was the address, not the displacement |
| KD-6 | Build | 0.1.2 - 0.1.3 | 0.2.1 | A plain `cmake -B build` failed to configure |
| KD-5 | Wrong output | 0.1.1 - 0.1.3 | 0.2.1 | OR1K and RV32I: jumps and calls to a `.GLOBAL` label weren't relocated |
| KD-4 | Undefined behaviour | 0.1.1 | 0.1.2 | A machine-file field with a negative `lsb` was written out of bounds |
| KD-3 | Build | 0.1.1 | 0.1.2 | The `default` preset failed to configure |
| KD-2 | Diagnostic | 0.1.1 | 0.1.2 | A machine-file number too large for a double: no file named |
| KD-1 | Diagnostic | 0.1.1 | 0.1.2 | Source that isn't valid UTF-8: no line or column |

## The defects

### KD-15: `ptsim qemu` took a target name C can't use

- **Kind**: diagnostic.
- **Affects**: 0.3.3. **Fixed in**: 0.3.4.
- **What happened**: `--name 9x` or `a-b`, or a default from a `cpuName` with
  such a character, wrote files whose C names aren't names: QEMU's build failed.
- **Workaround**: `--name` with a letter first, then letters, digits or `_`.

### KD-14: `register_qemu.py` replaced a QEMU target of the same name

- **Kind**: script.
- **Affects**: 0.3.3. **Fixed in**: 0.3.4.
- **What happened**: with a NAME that is a folder of QEMU's `target/` or `hw/`
  (`riscv`, `arm`), the script wrote ptsim's files over it and removed the rest.
  With one that only names other files of QEMU's (`riscv64`, `x86_64`), it
  replaced their `configs/` files; with `power`, a file of `gdbstub/gdb-xml/`.
- **How to tell**: `git status` in the QEMU tree shows changed or deleted files.
- **Workaround**: a NAME QEMU doesn't use; restore the tree with
  `git checkout target hw configs gdbstub`.

### KD-13: Tests failed under CMake 3.x, though ptasm asks only for 3.24

- **Kind**: build (its tests).
- **Affects**: 0.1.1 to 0.2.5. **Fixed in**: 0.3.1.
- **What happened**: the scripts `ctest` runs with `cmake -P` set no
  policy version, so CMake 3.24 to 3.31 ran them with old behaviours:
  `if()` read a quoted word as a variable's name, and `IN_LIST` was
  unknown. `ident-*` and `example-checks-*` failed, with ptasm's output
  right; CMake 4 passed them.
- **Workaround**: run the tests with CMake 4.0 or later.

### KD-12: `.ADDR` of a constant outside the address range, on a CPU with 1-byte address slots

- **Kind**: wrong output (data).
- **Affects**: 0.2.3 and 0.2.4. **Fixed in**: 0.2.5.
- **What happened**: on a CPU whose addresses fit in a byte
  (`description.addressBits` of 8 or less, as SAP-1's 4), `.ADDR` of
  constants only was written as `.BYTE` is: a value from -128 to 255 was
  accepted even when it isn't an address (`.ADDR 16` with 4-bit
  addresses, `.ADDR -1`), and a larger one was reported as a `.BYTE`
  value. A `.ADDR` naming a label, and any CPU with wider addresses,
  were checked as SPEC §4.2 says.
- **How to tell**: on such a CPU, a `.ADDR` whose value is negative or
  at least 2 to the power `addressBits`.
- **Workaround**: keep `.ADDR` values within the address range.

### KD-11: Code before any section directive, then `.text`, made two sections

- **Kind**: wrong output (`-f elf`).
- **Affects**: 0.1.1 to 0.2.3. **Fixed in**: 0.2.4.
- **What happened**: lines before the first section directive went into
  a section of their own (`ORG_0`), and a later `.text` started a
  second section. GNU as and llvm-mc put those lines in `.text`, which a
  later `.text` continues.
- **How to tell**: the object has a section named `ORG_0` beside
  `.text` (`readelf -S`).
- **Workaround**: begin the source with `.text` (compilers do).

### KD-10: An empty source wrote a 0-byte ELF file

- **Kind**: wrong output (`-f elf`).
- **Affects**: 0.1.1 to 0.2.3. **Fixed in**: 0.2.4.
- **What happened**: a source with nothing to assemble (empty, or only
  `.text`) gave a file of 0 bytes, not a valid object with no contents.
  A linker rejects it.
- **How to tell**: the object's size is 0.
- **Workaround**: don't assemble an empty source.

### KD-9: AT&T `*%reg` as a jump's target was read as `(%reg)`

- **Kind**: wrong output (AT&T syntax).
- **Affects**: 0.1.1 to 0.2.2. **Fixed in**: 0.2.3.
- **What happened**: `jmp *%rax` and `call *%rax` mean the register's
  value; ptasm read them as the memory the register points to. With a
  machine file that has a `[reg]` form for the instruction, that form
  was encoded; without one, it was an error.
- **How to tell**: disassemble the object: the jump or call goes
  through memory (`jmp *(%rax)`).
- **Workaround**: Intel syntax (`jmp rax`), where the machine file has
  the register form.

### KD-8: Every label was `STT_FUNC`

- **Kind**: wrong output (`-f elf` symbols).
- **Affects**: 0.1.1 to 0.2.2. **Fixed in**: 0.2.3.
- **What happened**: every label's symbol had type `STT_FUNC`, data
  labels too. GNU as and llvm-mc write `STT_NOTYPE` unless `.type`
  says otherwise. Linking is unaffected; debuggers and tools that read
  symbol types treat data as code.
- **How to tell**: `readelf -s` shows `FUNC` for a data label.
- **Workaround**: none in those versions (`.type` came in 0.2.3).

### KD-7: `[pc + constant]` was the address, not the displacement

- **Kind**: wrong output (bytes).
- **Affects**: 0.1.1 to 0.2.2. **Fixed in**: 0.2.3.
- **What happened**: in a PC-relative operand with a constant, such as
  `[rip + 5]` or `5(%rip)`, ptasm took 5 as an address and encoded its
  distance from the instruction. GNU as and llvm-mc take it as the
  displacement itself. With a label (`[rip + x]`) it was right.
- **How to tell**: disassemble the object: the displacement isn't the
  constant written.
- **Workaround**: use a label in PC-relative operands.

### KD-6: A plain `cmake -B build` failed to configure

- **Kind**: build.
- **Affects**: 0.1.2 and 0.1.3. **Fixed in**: 0.2.1.
- **What happened**: configuring without a preset, or with the
  `install` preset, stopped with "cpp-library: Non-namespaced
  dependency 'ptasm-asm-generated' cannot be automatically resolved".
- **Workaround**: configure with a preset (`cmake --preset default`).

### KD-5: OR1K and RV32I: jumps and calls to a `.GLOBAL` label weren't relocated

- **Kind**: wrong output (relocations).
- **Affects**: 0.1.1 to 0.1.3. **Fixed in**: 0.2.1.
- **What happened**: a jump or call to a `.GLOBAL` label in its own
  section was resolved when assembling, as x86's assemblers do. GNU as
  for OpenRISC 1000 and RISC-V leaves a relocation, so that the linker
  binds the name; with the jump resolved, the linker can't send it
  elsewhere (to another definition the link prefers, say). Where the
  label is the one the linker would pick, the program is the same.
- **How to tell**: `readelf -r` shows no relocation for the jump or call.
- **Workaround**: none in those versions; for a call that must stay
  bindable, put the callee in another section.

### KD-4: A machine-file field with a negative `lsb` was written out of bounds

- **Kind**: undefined behaviour.
- **Affects**: 0.1.1. **Fixed in**: 0.1.2.
- **What happened**: a field whose bits can't be placed (a negative
  `lsb`, say) was written outside its buffer while the machine file
  loaded, instead of being reported.
- **How to tell**: check the machine file: every field's bits lie
  within its instruction.
- **Workaround**: fix the machine file.

### KD-3: The `default` preset failed to configure

- **Kind**: build.
- **Affects**: 0.1.1. **Fixed in**: 0.1.2.
- **Workaround**: configure with the `test` preset.

### KD-2: A machine-file number too large for a double: no file named

- **Kind**: diagnostic.
- **Affects**: 0.1.1. **Fixed in**: 0.1.2.
- **What happened**: a number such as `1e400` in a machine file gave an
  error without the file's name. Nothing was written.

### KD-1: Source that isn't valid UTF-8: no line or column

- **Kind**: diagnostic.
- **Affects**: 0.1.1. **Fixed in**: 0.1.2.
- **What happened**: the error didn't say where the bad byte was.
  Nothing was written.
- **Workaround**: `iconv -f UTF-8 -t UTF-8 file.s > /dev/null` names the
  first bad byte's position.
