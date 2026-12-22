#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// What a machine file says the CPU is, apart from how its instructions are
// encoded: "cpuName", the "description" block and the optional "elf"
// block, each a struct of the same name. Validated once by loadCpu
// (Cpu.h); the Bom owns it.

enum class ByteOrder : std::uint8_t { little, big };
/// Where a pcrel field's distance is measured from: the instruction's own
/// address, or the next instruction's. `none` for a CPU with no pcrel field.
enum class RelOffset : std::uint8_t { none, before, after };
/// SHT_RELA (addends in the entries) or SHT_REL (addends in the relocated
/// fields).
enum class RelocationFormat : std::uint8_t { rela, rel };
enum class GlobalJumps : std::uint8_t { relocate, resolve };
enum class ElfClass : std::uint8_t { elf32, elf64 };

/// The "description" block: the CPU itself.
struct Description {
	int regCount{}; ///< registers R0 to R<regCount-1> exist
	int regBits{}; ///< the general registers' width; 0 when not given
	int addressBits{}; ///< an address's width in bits
	ByteOrder byteOrder = ByteOrder::little; ///< the order a number's bytes are stored in
	RelOffset relOffset = RelOffset::none; ///< where a pcrel field's distance counts from
};

/// The "elf" block: what -f elf needs. Present only when the machine file
/// has one.
struct Elf {
	int eMachine{}; ///< e_machine; 0 when not given
	ElfClass elfClass = ElfClass::elf64; ///< ELFCLASS32 or ELFCLASS64
	RelocationFormat relocationFormat = RelocationFormat::rela; ///< SHT_RELA or SHT_REL

	/// A jump or branch to a .GLOBAL label in its own section: relocated,
	/// so the linker can bind the label elsewhere, or resolved here, as
	/// GAS does for x86. Calls and data references to it always relocate.
	GlobalJumps globalJumps = GlobalJumps::relocate;
	/// Relocation type by field kind and width: "addr32", "addr32:signed",
	/// "pcrel32", "pcrel32:call"/"pcrel32:jump" (by the field's target).
	std::map<std::string, int> relocations;
	/// GNU as's build attributes (.attribute, plan 0.2:E2.T2): the section
	/// (RISC-V's ".riscv.attributes", type SHT_RISCV_ATTRIBUTES), its
	/// vendor name, and each tag by the name .attribute writes.
	struct Attributes {
		std::string section; ///< the section's name (".riscv.attributes")
		int type{}; ///< its ELF section type
		std::string vendor; ///< the vendor name written in it ("riscv")
		std::map<std::string, int> tags; ///< each tag's number, by the name .attribute writes
	};
	std::optional<Attributes> attributes; ///< present only when the machine file names an attributes section

	/// GNU as port behaviors (plan 0.2:E2.T2): each section's size padded
	/// to its alignment (OR1K's), and an empty .text, .data and .bss
	/// written when the source has none (GNU as's; llvm-mc writes neither).
	bool padSections = false;
	bool defaultSections = false; ///< an empty .text, .data and .bss written when the source has none

	/// A local symbol where each code section's instructions start (RISC-V's
	/// GNU as's $x), and the .attribute whose string it appends ("arch":
	/// $xrv32i2p1); empty for none.
	std::string mappingCode;
	std::string mappingSuffixAttribute; ///< the .attribute whose string the mapping symbol appends; empty for none

	/// e_flags (plan 0.2:E4.A11): each flag by name, its value, and what
	/// sets it: a source directive (OR1K's ".nodelay"), a model being
	/// applied (RISC-V's "c"), either, or, with neither, always. `eFlags`
	/// is the value written: the always-set and model flags when loaded, a
	/// directive's flag added as the source is assembled.
	struct Flag {
		uint64_t value{}; ///< the bits it sets in e_flags
		std::string directive; ///< the source directive that sets it; empty for none
		std::string model; ///< the model whose being applied sets it; empty for none
	};
	std::map<std::string, Flag> flags; ///< every flag, by name
	uint64_t eFlags{}; ///< the value written: always-set and model flags, then directives' as assembled

	/// Relocation types through the GOT (plan 0.2:E2.A5): the linker's
	/// always, even to a label in the same section, and against the
	/// symbol itself, never its section's (R_X86_64_REX_GOTPCRELX,
	/// R_RISCV_GOT_HI20), as GNU as and llvm-mc write them.
	std::set<int> gotRelocations;
};

/// How writing a part of a register treats the rest of it.
enum class Writes : std::uint8_t { none, merge, zeroExtend };

/// A register space ("spaces", plan 0.3:E1.T1): an address space of
/// registers outside the general ones, reached by name or by number.
struct Space {
	int bits{}; ///< its addresses' width
};

/// One name in the register list ("registers"): a register, a part of
/// one, or another name for one (plan 0.2:E1.T1).
struct Register {
	std::string name; ///< as the file spells it; names are case-insensitive
	std::optional<int> number; ///< a general register's number; none for the pc or one in a space
	int bits{}; ///< its width; 0 for regBits
	std::string role; ///< "pc", "sp", "link" or "flags"; empty for none
	std::optional<int64_t> constant; ///< reads as this value (RISC-V's x0)
	std::string space; ///< outside the general registers: its space ("spr") and index there
	int index{}; ///< its index in its space
	std::string parent; ///< a part of another register: that register, and where it sits
	int lsb{}; ///< where its lowest bit sits in its parent
	Writes writes = Writes::none; ///< what writing it does to the rest of its parent
	std::string alias; ///< another name for this register; its other values are copied from it
	std::map<std::string, int> flags; ///< a flags register's flags, each by its bit (plan 0.2:E5.T1)
	/** State with no assembler name and no address: only the semantics and
	    the system file reach it (RISC-V's privilege mode, plan 0.3:E1.T1). */
	bool hidden = false;

	/// An optional field an instruction keeps whenever this register is an
	/// operand (plan 0.2:E1.T2): x86's %sil needs REX even with no bit set.
	std::string required; ///< machine file "requires"

	/// Its DWARF register number, as LLVM numbers it (plan 0.2:E4.T3): as
	/// written, else its number when it is a whole general register; none
	/// for a part of one (x86's eax) or one in a space, unless written.
	std::optional<int> dwarf; ///< as LLVM numbers it; none for a part of a register or one in a space, unless written
};

/// A helper the semantics call (plan 0.2:E5.T1): an operation the
/// vocabulary can't express, written by hand in each writer, declared
/// with what it reads and writes so the instructions calling it stay
/// decidable.
struct Helper {
	std::vector<std::string> uses; ///< fields, registers or flags it reads
	std::vector<std::string> defs; ///< and writes
	bool sideEffects = false; ///< it does more than its writes say (a trap, I/O)
};

/// What each source syntax says about operand widths (plan 0.2:E1.T2):
/// "syntaxes" in the machine file. AT&T's mnemonic suffixes and its names
/// for instructions Intel names otherwise; Intel's `dword ptr` words.
struct SyntaxTables {
	/// An AT&T name for an instruction the machine file names otherwise.
	struct Alias {
		std::string as; ///< the instruction's name in the machine file
		int memory = 0; ///< a memory operand's width, when the name gives one (movsbl: 8)
	};
	std::map<std::string, int> attSuffixes; ///< "l" -> 32
	std::map<std::string, Alias> attAliases; ///< "movslq" -> MOVSXD, memory 32 (keys lower case)
	std::map<std::string, int> intelWidths; ///< "dword" -> 32 (keys lower case)
	/** A source file's extension, without the dot, and the syntax ("att" or
	    "intel") it is read in when -s doesn't say (plan 0.3:E7.A4): "s" -> "intel". */
	std::map<std::string, std::string> extensions;

	// GNU as's directives whose meaning is the target's (plan 0.2:E2.T2):
	// .word's width (RISC-V's and OR1K's 32 bits), and whether .align
	// counts bytes or, as on RISC-V, takes a power of two; .dword's width
	// (RISC-V's 64 bits), 0 where the target's tools have no .dword.
	static constexpr int kDefaultGasWord = 16; ///< .word's width when the machine file doesn't give one
	int gasWord = kDefaultGasWord; ///< .word's width in bits
	bool gasAlignPower = false; ///< .align takes a power of two, not a byte count
	int gasDword = 0; ///< .dword's width in bits; 0 where the target's tools have no .dword
};

/// One register in GDB's order (plan 0.3:E18.T18): the name GDB knows it by,
/// and the register it reads, the same name unless written apart.
struct GdbRegister {
	std::string name; ///< GDB's name for it ("npc")
	std::string reg; ///< a register-list name, "pc", or a register the system file knows ("PC")
};

/// "debug": what debuggers need (plan 0.3:E18.T18).
struct DebugInfo {
	std::string feature; ///< "gdb"'s target-description feature ("org.gnu.gdb.or1k.group0")
	std::vector<GdbRegister> registers; ///< "gdb"'s registers, in GDB's order
	std::string architecture; ///< "gdb"'s architecture, as GDB names it ("riscv:rv32"); empty for none
};

/// What a machine file says the CPU is, apart from how its instructions are encoded.
struct Machine {
	/// the machine file's "cpuName"
	std::string cpuName = "(unnamed)";
	SyntaxTables syntaxes; ///< what each source syntax says about operand widths

	/// "nops": a NOP of each length, from 1 byte up (plan 0.2:E2.A3);
	/// alignment padding in code takes the longest that fits, repeatedly.
	std::vector<std::vector<std::uint8_t>> nops;
	Description description; ///< the "description" block
	std::optional<Elf> elf; ///< the "elf" block; none without one
	std::vector<Register> registers; ///< in name order; empty when the file has no list
	std::map<std::string, Space> spaces; ///< the declared register spaces, by name
	std::map<std::string, Helper> helpers; ///< the declared helpers, by name

	/// The "abi" block, checked (plan 0.2:E5.T1); null when the file has none.
	nlohmann::json abi;

	/// The "debug" block's "gdb" (plan 0.3:E18.T18); none without one.
	std::optional<DebugInfo> gdb;
};

/// The name every display shows, with the ELF machine number, so an
/// invented CPU's placeholder number stays visible: "TESTCPU-0 eMachine:0".
inline std::string displayName(const Machine& machine) {
	return machine.cpuName + " eMachine:" + std::to_string(machine.elf ? machine.elf->eMachine : 0);
}
