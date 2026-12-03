# 0.2:E3: Encoding reach

**Status:** Assigned

## Goal

Encode what today's format can't: relaxed branches, small non-linear encodings, variable-length opcodes, and whole real instruction sets.

## Addenda

### A1: Branch relaxation

**Status:** Dropped (2026-11-20) -- promoted to E3.T2.

Choosing a jump's size from a label distance known only after layout.

### A2: A lookup-table build kind

**Status:** Assigned

A field whose value maps through a small table, for non-linear encodings (x86's SIB scale is a hand-coded case today).

### A3: Variable-length opcodes

**Status:** Assigned

Formatted writes wider than a word.

### A4: Literals wider than 64 bits

**Status:** Dropped (2026-11-23) -- moved to the wish list

Recommended against: nothing needs it, and it would redo how every value is stored.

### A5: A survey of other CPUs

**Status:** Assigned

Generic ways to handle what E7 of 0.1 solved for RV32I and OR1K alone: address parts, `round`, a field's own `relocation`.

### A6: A PC CPU's full instruction set

**Status:** Assigned -- after 0.2.3

A complete host instruction set, so assembled programs run on the host.

**Where it stands (2026-11-23).** AMD64.json is the census of clang's
survey output: 30 mnemonics, every ModRM/SIB shape, 8/32/64-bit forms
(`scripts/gen-amd64.py`); a linked program runs on the host
(`link-pie-amd64`). Most of the rest is generator data, but the format
lacks, for ptasm to assemble it (from the survey of existing CPUs'
i386 notes, checked against AMD64.json):
- legacy prefixes: `0x66` operand size (no 16-bit forms today), segment
  overrides chosen by a memory operand's segment (`%fs:`, x86-64 TLS),
  `lock`, `rep`/`repne` (string instructions);
- VEX (and EVEX) prefixes for SSE/AVX: register bits stored inverted
  (`~R`, `~vvvv`), and a 2- or 3-byte form chosen by value;
- register files beyond the general ones: `xmm`/`ymm`/`zmm`, mask
  registers, x87's `st(i)` stack, segment, control and debug registers
  (the last in the system layer, E5.T2);
- x86-64 TLS's suffix parts (`@tpoff`, `@gottpoff`, `@tlsgd`), data
  only, as `@plt` is.

The emulators' and LLVM's writers need more (tied and implicit
operands, PF/AF and undefined flags, floating point in the semantics,
segments, I/O space, interrupt gates, paging, a byte-wise decoder):
those come with 0.3 and 0.4 and E1.A6.

### A7: Must-be-zero and don't-care bits

**Status:** Dropped (2026-11-23) -- moved to 0.3:E1.A6, where its writer is.

`unused` bits today encode as 0 and say nothing more. Split them into
`zeros` (must be zero: a decoder rejects an encoding with them set) and
`ignored` (don't care: any value decodes the same), as QEMU's decoder
and a disassembler need. Both encode as 0 and count toward bit
coverage; `unused` stays, read as `zeros`, so the 0.1 files load.

### A8: Suffixed variants of a family

**Status:** Assigned (from the survey of existing CPUs, 2026-11-17)

One family entry for several mnemonics that differ by a suffix and a
field or two (`l.add`/`l.addc`, SPARC's `add`/`addcc`/`addx`):
`variants` lists the suffixes and their field values, each expanding to
a mnemonic of its own. Field values combine in increasing precedence:
family, pattern, instruction, variant.

### A9: Address parts as data

**Status:** Unassigned (from the survey of existing CPUs, 2026-11-17)

ptasm's address parts (`%hi`, `%lo`, OR1K's `hi`, `ha`, `lo`) are built
in (`docs/SPEC.md` §3.1). The survey describes them as machine-file data
instead: each part's shift, rounding and width, and the relocation for
each part and field shape, so a new CPU's parts need no code. To
discuss: is the built-in set enough, or does a target need parts of its
own?

### A10: Paired and marker relocations

**Status:** Dropped (2026-11-20) -- promoted to E3.T1.

A relocation that refers to another instruction's (RISC-V's
`%pcrel_lo(1b)`, pointing at the `AUIPC` labelled `1`), and marker
relocations that only annotate (`R_RISCV_RELAX`, which lets the linker
shorten a sequence). E2.T1 needs the first for `CALL`.

### A11: Marker relocations for TLS

**Status:** Completed (0.2.3), 2026-11-23 -- moved from E3.T1, which closed without it

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** gcc-tls-rv32i
- **Released in:** 0.2.3

**Done:** GCC's local-exec TLS code (`tests/compiler/tls.c`, -O0 and
-O2) assembles to GNU as's object, strictly (`gcc-tls-rv32i`), and links
to its executable. What both GNU as and llvm-mc do, followed:
`%tprel_hi`/`%tprel_lo` are address parts with their own types (the
fields' `parts`, 29, 30, 31); a relocation against a symbol in a TLS
section names the symbol even when local (`buffer`), never the section;
every label there is `STT_TLS`; `.tbss*`/`.tdata*` are TLS by name and
`.section`'s `T` flag sets `SHF_TLS`. The marker is a field kind,
`"marker": true` (an `addr` field with a `relocation` and no bits),
taken by an explicit `ADD` form, `reg, reg, reg, %tprel_add(local|reloc)`
-- only `add` takes it, as GNU as allows it; `maxOperands` 4. The other
TLS models (initial-exec, the dynamic ones) aren't built.

A relocation with no field, written as an extra operand: RISC-V's
`%tprel_add(sym)` on `add` (`add a5, a5, tp, %tprel_add(x)`), and
SPARC's TLS markers on its register-register formats. GCC writes them
only for thread-local (`__thread`) variables, in local-exec TLS code
(`lui %tprel_hi` / `add %tprel_add` / `addi %tprel_lo`). The marker
names the symbol so a relaxing linker can find the sequence; with
`-mno-relax` it is still written. Needs: a part that fills no field
(the research's `marker` parts, E3.T1's Scope), restricted to the
instructions that take it (`on: [ADD]`), and a GCC TLS test file
compared with GNU as. `R_RISCV_RELAX` stays with E12 (E3.T1, decision 3).

### A12: Label differences in data as ADD/SUB pairs

**Status:** Completed (0.2.4), 2026-11-24 -- for 0.2.4; found during E3.T1, 2026-11-22

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_elf
- **Released in:** 0.2.4

**Done:** `elf.relocations`' `add<n>`/`sub<n>` (RV32I: ADD8..64 33-36,
SUB8..64 37-40, and `addr64` 2 for `.dword sym`): a data item's `A - B`,
A and B in different sections or either undefined, is `add` against A
(the constants its addend) then `sub` against B (addend 0) at the slot,
before the jump-table `pcrel` form; within one section it stays a
constant, as llvm-mc writes it. Rejected with `"relocationFormat":
"rel"`. Checked against both tools' relocations for the same source
(`test_elf.cpp`); `gcc-medany-rv32i-*` now compares the objects too, but
`calls`, whose `-O0` `lla` of a function in its own section GNU as
relocates (E3.T1's known difference). SPEC §4.2, §6.2, §6.5, §8.4 and
§11; the User's Guide; the RV32I notes; `docs/BOM.md`.

**Decided:**
- `SymbolRef` carries B as `std::optional<std::string> subtracted`
  (a `Bom` change, asked before building).
- `.dword` only where the machine file gives its width,
  `syntaxes.gas.dword` (16, 32 or 64; RV32I's 64), read with the other
  dotted directives, so the grammar is unchanged; without it `.dword`
  is an unknown directive, as both x86 assemblers have it, where a
  dword is 4 bytes.

A label difference in data (`.word .L4-.L3`, GCC's `-mcmodel=medany`
jump tables, `.L3` the table's own label): GNU as and llvm-mc both
write RISC-V's `R_RISCV_ADD32` against `.L4` and `R_RISCV_SUB32`
against `.L3`, at the same offset. ptasm writes one `R_RISCV_32_PCREL`,
the jump-table form it uses for AMD64 (`.long .LBB2_1-.LJTI2_0`, E2.T1);
both link to the same bytes (`gcc-medany-rv32i-*` links them).

The pairs also cover what ptasm can't do today, where both tools agree:
- `.word t - f` with `f` in another section (an error in ptasm `-f elf`);
- `.half f - t` (ADD16/SUB16; ptasm: "no type for 'pcrel16'");
- `.dword f - t` (ADD64/SUB64), and `.dword` itself, an unknown
  directive in ptasm.

Inside one section (`g - f`, both in `.text`), GNU as still writes a
pair, for its relaxing linker; llvm-mc (`-mattr=-relax`) and ptasm
resolve it, so ptasm keeps llvm-mc's way there. To build: a machine-file
way to say a difference is a pair (for example `elf.relocations` keys
`"add32"`, `"sub32"`, ...), RISC-V's, with AMD64 keeping its single
relocation as llvm-mc writes it; `.dword` as GNU as reads it; and
`compare_elf.py` comparing the objects of `gcc-medany-rv32i-*` too, not
only the linked executables.

### A13: `lla` of a constant

**Status:** Completed (0.2.3), 2026-11-22 -- found during E3.T1

- **Type:** change
- **Requirements:** not recorded (closed before requirement IDs, 0.2.5)
- **Verified by:** test_elf
- **Released in:** 0.2.3

**Done:** `"when": "constant(sym)"`; an alternative with a `when`
applies only to the forms where its operand is `imm` (`appliesTo`: the
loader, `-I`'s sizes and the expansion skip it elsewhere), since a test
passes only on a known constant. `LLA`/`LA` are `imm|local|reloc` with
`LI`'s three alternatives first. Checked against GNU as and llvm-mc,
which agree: `lla a0, 5` is `addi`, `0x1000` `lui` alone, `0x1234` both,
and a constant defined later the `auipc` pair (`test_elf.cpp`, llvm-mc's
bytes).

GNU as and llvm-mc both take `lla a0, 0x1234` (an `.equ` constant too),
writing `lui` + `addi` as `li` does, where ptasm's `LLA` had no `imm`
form. A `becomes` alternative couldn't tell a constant from a label:
`when` tested only a value's size. Needs a `when` for "the operand is a
constant", and `LLA`/`LA` taking `imm` with `LI`'s alternatives.

### A14: Privileged instructions for RV32I

**Status:** Completed (2026-12-02) -- for 0.2.5; the default model is now `bare-metal`, naming `zicsr`, `zifencei` and `priv` as its bases

- **Type:** change
- **Requirements:** none: RV32I's machine file, no behaviour of ptasm (docs/cpus/RV32I.md)
- **Verified by:** isa-rv32i; isa-rv32i-llvm-mc; isa-rv32i-random; ident-rv32i
- **Released in:** 0.2.5

`mret`, `wfi` and `sret` in a `priv` model, and `fence.i` in a
`zifencei` model, both on by default, each checked against GNU as and
llvm-mc. Today `ptasm -I -m RV32I` has none of them, and clang writes
`mret` for an interrupt handler, so a bare-metal kernel's own sources
can't be assembled. Their semantics name what they do to the machine
(`eret`, a privilege change) only once the system layer exists
(0.3:E1.T2); until then the semantics are a helper each.
