# 0.2:E4: Outputs and installation

**Status:** Assigned

**Track:** core

## Goal

Make ptasm installable and its outputs richer.

## Tickets

- T1: Source-line debug information (`-g`) -- Completed (0.1.3), 2026-11-17.
- T2: Jumps to a `.GLOBAL` label, relocated as each target's assembler does -- Completed (0.2.1), 2026-11-17.

## Addenda

### A2: Wider listing rows for data and strings

**Status:** Completed (0.1.3), 2026-11-17: long data wraps in rows of 16 bytes as four-byte words (`005C  64 6F 6E 65  0A`); the most words, a power of two, that fit 80 columns beside the address. Reopened as polish 2026-11-23, and closed as done by the user 2026-12-01.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.1.3

Show data as sets of words, up to what fits an 80-column page.

### A3: An install-time machine file location

**Status:** Completed (0.1.2), 2026-11-12: `cmake --install --component ptasm` installs `ptasm`, `machines/` (`share/ptasm/machines`) and the licenses; a bare `-m` name is looked up in `$PTASM_MACHINES`, the installed folder, then the source tree's (`install-finds-machines`)

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** install-finds-machines
- **Released in:** 0.1.2

Today `-m`'s bare names resolve to a path compiled in from the source tree; an installed ptasm needs an install folder, a prefix-relative default and an override.

### A4: A ptasm linker

**Status:** Dropped (2026-11-17) -- moved to the wish list, then to
E12.A4, the linking Epic.

### A5: `--list-machines`

**Status:** Completed (0.1.3), 2026-11-16: each folder with "(not found)" if missing; files without a `cpuName` (`cpu_schema.json`) are left out

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.1.3

List the machine files a bare `-m` name can find, with each CPU's name; useful once ptasm is installed. Each folder in lookup order (`$PTASM_MACHINES`, the installed folder, the source tree's), then its machine files with their `cpuName`; a name hidden by the same name in an earlier folder is marked "(shadowed)".

### A6: Dependency output (`-MD`)

**Status:** Completed (0.1.3), 2026-11-16: as GCC, the default file is the output's path with its extension replaced by `.d` (`prog.o` -> `prog.d`); written only when the output is (`cli-errors-block-output`). GCC's one-dash spellings are mapped to CLI11's `--MD`/`--MF` before parsing

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** cli-errors-block-output
- **Released in:** 0.1.3

Write the files a run read (source, includes, the machine file) as a make rule, for build systems. As GCC's flags: `-MD` writes `<output>.d`, and `-MF file` names it; in 0.1.3 the rule lists the source and the machine file (`.INCLUDE` adds its files in 0.2).

### A7: Machine-readable diagnostics

**Status:** Completed (0.1.3), 2026-11-17: `--diagnostics-format=text|json|sarif`; JSON Lines (file, line, column, severity, message; absent fields left out); one SARIF 2.1.0 log at the end of the run, valid against OASIS's `sarif-schema-2.1.0.json` (checked by hand, the schema isn't vendored); no text summary in either

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.1.3

Messages as JSON or SARIF, for IDEs and CI annotations, beside today's GCC-style text. Both, as `--diagnostics-format=text|json|sarif`, after GCC's `-fdiagnostics-format`: JSON as one object per diagnostic (file, line, column, severity, message); SARIF 2.1.0 for CI annotations; text stays the default.

### A8: A man page

**Status:** Completed (0.2.3), 2026-11-22 -- at the end of 0.2, once the
command line settled.

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** man-page-generated; man-page-lint
- **Released in:** 0.2.3

`ptasm.1`, generated from `docs/SPEC.md`'s option table and installed with the binary.

**Done:** `scripts/gen-man.py` writes `docs/ptasm.1` from SPEC §1 --
the synopsis, each option row (its default after its meaning) and the
paragraph after the table as EXIT STATUS -- with NAME, DESCRIPTION,
ENVIRONMENT, FILES and SEE ALSO of its own. It names no version, so a
release doesn't make it stale. Installed to `share/man/man1`. Tests:
`man-page-generated` (`--check`: the page follows the SPEC) and
`man-page-lint` (`groff -man -ww -z`, no warning).

### A9: Unwind information (`.cfi_*` directives)

**Status:** Dropped (2026-11-20) -- promoted to E4.T3.

`.cfi_startproc`, `.cfi_def_cfa`, `.cfi_offset` and the rest, written
as `.debug_frame` (or `.eh_frame`), so a debugger can backtrace
through hand-written assembly. With T1's `.debug_line`, this makes a
ptasm object debuggable at the source level under QEMU and Renode
(`ROADMAP.md`'s Goals); RV32I under stock GDB is the first check of
the whole chain. DWARF register numbers come from the register list
(see E1.T1's forward-compatibility notes).

### A10: `-` as stdout

**Status:** Completed (0.1.3), 2026-11-17: `-o -`, `-l -` (the same as a bare `-l`) and `-MF -`; several on stdout come out as the object, the listing, then the rule; `-MD` with `-o -` needs `-MF` (no path to name the rule after); checked against the same outputs written to files (`cli-errors-block-output`)

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** cli-errors-block-output
- **Released in:** 0.1.3

A listing written with `-l -` landed in a file named `-`, committed by
mistake with A2 and removed before the 0.1.3 release. GNU tools read `-` as stdout; ptasm now does too.

### A11: ELF header flags

**Status:** Completed (0.2.4), 2026-11-24 -- for 0.2.4; from the survey of existing CPUs, 2026-11-17

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_elf; test_machine_file
- **Released in:** 0.2.4

`e_flags` from the machine file, by name and value
(`"flags": { "EF_OR1K_NODELAY": 1 }`), set when the model they
describe applies (OR1K without delay slots). Today `e_flags` is always
0.

**Tested first (2026-11-24).** What sets `e_flags` in the reference
tools: OR1K's GNU as (its only reference) writes 0, and
`EF_OR1K_NODELAY` (1) for its `.nodelay` directive, wherever in the
file and however often; `or1k-elf-gcc` 14.2 has no no-delay option.
RISC-V's GNU as takes the flags from `-march`/`-mabi` (RVC 0x1, the
float ABI 0x2/0x4, RVE 0x8), and `.option rvc` or `.attribute arch,
"rv32ic"` adds RVC; llvm-mc sets RVC from `-mattr=+c` only, not from
either directive. They disagree, so ptasm follows llvm-mc: nothing from
the source, and RV32I (no C extension, ilp32 soft-float) writes 0 as
both do for it. AMD64, i386 and MSP430 (llvm-mc): 0.

**Done:** `elf.flags`, each flag's value and the directive that sets it
(`Elf::Flag`); one with neither a directive nor a model (below) is
always set. The header's
`e_flags` is `Elf::eFlags`: the always-set flags when loaded, a
directive's added as the source is assembled (`directive::ElfFlag`),
so no Bom field. OR1K.json: `"EF_OR1K_NODELAY": {"value": 1,
"directive": ".nodelay"}`; its objects match GNU as's with and without
it. `compare_elf.py` now compares `e_machine` and `e_flags`, so every
reference comparison checks them. SPEC §4.3, §6.2, §8.4;
`test_elf.cpp`.

**A flag set by a model** (the user, 2026-11-24, option (b) of three:
leave flags to directives; a flag naming its model; a model carrying
its own `elf.flags`): the flag names the model that sets it,
`"EF_RISCV_RVC": {"value": 1, "model": "c"}`, set when that model is
applied, as a base or itself. The flag stays in the file's `elf`, so
SPEC §6.1's rule (E5.T2: a model never changes the ELF settings)
stands; the file says which models imply which flags. A model the file
doesn't have is an error. No shipped target uses it yet: RV32I has no
`c` model. `MachineFile::applied` lists the models applied;
`test_machine_file.cpp`. SPEC §6.1, §6.2; the User's Guide.

### A12: `SHF_INFO_LINK` on relocation sections

**Status:** Completed (0.2.3), 2026-11-22 -- found during E4.T3

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** not recorded (closed before 0.2.5)
- **Released in:** 0.2.3

**Done:** set on every `.rela.*`/`.rel.*` section (checked: GNU as and
llvm-mc set it for i386's REL too). `compare_elf.py` now compares each
relocation section's type, flags and entry size; every compiler and GCC
comparison passes with it. `AMD64.elf.expected` regenerated: its two
`.rela` headers' flags are the only change. SPEC §8.4.

GNU as and llvm-mc both set `SHF_INFO_LINK` (readelf's `I`) on each
`.rela.*`/`.rel.*` section, whose `sh_info` names the section it
relocates; ptasm sets no flag there. Linkers don't need it, but where
the two assemblers agree ptasm follows them (the user's rule): set it,
document it in SPEC §8.4, and have `tests/compiler/compare_elf.py`
compare section flags, so a difference like this is caught.

### A13: An empty source writes a valid empty object

**Status:** Completed (0.2.4), 2026-11-24 -- the user, 2026-11-24 (an Addendum to E4, "follow gcc/llvm, write a valid empty elf file"); found during E4.A11

- **Type:** problem
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_elf
- **Released in:** 0.2.4

`ptasm -f elf` on a source with nothing in it (or only `.text`, or only
`.nodelay`) exited 0 and wrote a 0-byte file, which isn't an ELF object
(`readelf`: "Failed to read file's magic number"): `ElfWriter::write`
returned early when the Bom had no sections.

**Tested first (2026-11-24).** For an empty source and for `.text`
alone, llvm-mc (RISC-V, x86-64, i386, MSP430) writes an empty `.text`,
a `.symtab` holding only the null symbol, and `.strtab`; GNU as (RISC-V,
OR1K) writes `.text`, `.data` and `.bss`, their section symbols, and
the tables.

**Done:** no early return; `elf.defaultSections` gives GNU as's three
sections, as for any source, and without it a source with no section
at all gets llvm-mc's empty `.text`. Checked with `compare_elf.py`
against both: OR1K (GNU as), AMD64 and I386 (llvm-mc) match. RV32I and
MSP430 match but for the attributes section the tool writes by default
(`.riscv.attributes`, `.MSP430.attributes`), which ptasm writes only for
an `.attribute` in the source -- as for any source, not only an empty
one (a one-`nop` RV32I source shows it too), so not this Addendum's.
`test_elf.cpp`; SPEC §6.2, §8.4.
